#include "Battle/BattleAtmosphere.h"

#include "Battle/BattleScoreOgg.h"
#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>

namespace BattleAtmosphere
{
	const char* const BedName[Beds] = { "men_far", "guns_far", "armour_far", "wind_deep", "sea_heavy", "ship_under_way", "naval_guns_far", "slipstream", "formation_far", "flak_far", "fighters_far" };

	bool Rules::Read(const std::string& JsonText, std::string& OutError)
	{
		LandJson::Json Told;
		if (!LandJson::Parse(JsonText, Told, OutError)) return false;
		const LandJson::Json& Air = Told["air"];
		for (int B = 0; B < Beds; ++B) FullDb[B] = Air["fullDb"][BedName[B]].Num(FullDb[B]);
		const auto Take = [&Air](const char* Name, double& Into) { Into = Air[Name].Num(Into); };
		Take("windInFightDb", WindInFight);
		Take("gunsInFightDb", GunsInFight);
		Take("menFrom", MenFrom);
		Take("menWhole", MenWhole);
		Take("low", Low);
		Take("high", High);
		Take("shipNear", ShipNear);
		Take("shipFar", ShipFar);
		Take("planeNear", PlaneNear);
		Take("planeFar", PlaneFar);
		return true;
	}

	namespace
	{
		double Share(double X, double From, double To) { return std::clamp((X - From) / std::max(1e-6, To - From), 0.0, 1.0); }

		/** A level by a share of itself: whole at 1, 6 dB down at a half, silent at 0. */
		double By(double Db, double Part) { return Part <= 0.001 ? Off : Db + 20.0 * std::log10(std::min(1.0, Part)); }

		/** How much of a thing Far metres off is heard: whole within Near, none past Out, even steps a doubling between. */
		double Within(double Far, double Near, double Out)
		{
			if (Far <= Near) return 1.0;
			if (Far >= Out) return 0.0;
			return 1.0 - std::log(Far / Near) / std::log(Out / Near);
		}
	}

	void Levels(const Around& A, const Rules& R, double (&OutDb)[Beds])
	{
		std::fill(std::begin(OutDb), std::end(OutDb), Off);
		if (A.bOver) return;
		const double Meter = std::clamp(A.Meter, 0.0, 1.0);
		switch (A.Where)
		{
		case Scene::Land:
		{
			// (the loudest things of the wait are the barrage beyond the hills, the tanks coming up and the wind; once the
			// lines meet the men are heard over them)
			const double Down = Within(A.Far, R.Low, R.High);
			OutDb[Guns] = R.FullDb[Guns] + (A.bMet ? R.GunsInFight * Meter : 0.0);
			OutDb[Wind] = R.FullDb[Wind] + R.WindInFight * (A.bMet ? std::max(0.5, Meter) : 0.5 * Meter);
			OutDb[Armour] = By(R.FullDb[Armour], std::sqrt(std::clamp(A.Column, 0.0, 1.0)) * (0.35 + 0.65 * Down));
			if (A.bMet) OutDb[Men] = By(R.FullDb[Men], std::sqrt(std::clamp(A.Crowd, 0.0, 1.0)) * Share(Meter, R.MenFrom, R.MenWhole) * Down);
			break;
		}
		case Scene::Sea:
		{
			const double Aboard = Within(A.Far, R.ShipNear, R.ShipFar);
			OutDb[Sea] = R.FullDb[Sea];
			OutDb[Ship] = By(R.FullDb[Ship], Aboard);
			OutDb[NavalGuns] = R.FullDb[NavalGuns] + (A.bMet ? R.GunsInFight * Meter : 0.0);
			OutDb[Wind] = R.FullDb[Wind] + R.WindInFight * (A.bMet ? 1.0 : 0.6);
			// (men are heard on a ship that burns, close to)
			OutDb[Men] = By(R.FullDb[Men] - 5.0, std::clamp(A.Crowd, 0.0, 1.0) * Aboard);
			break;
		}
		case Scene::Air:
		{
			OutDb[Formation] = By(R.FullDb[Formation], std::sqrt(std::clamp(A.Stream, 0.0, 1.0)));
			OutDb[Slipstream] = By(R.FullDb[Slipstream], 0.12 + 0.88 * Within(A.Far, R.PlaneNear, R.PlaneFar));
			OutDb[Flak] = By(R.FullDb[Flak], std::clamp(A.Bursts, 0.0, 1.0));
			if (A.bMet) OutDb[Fighters] = By(R.FullDb[Fighters], Share(Meter, 0.02, 0.5));
			break;
		}
		}
	}

	// The mixer

	namespace
	{
		constexpr int StepFrames = 64;
		/** A loop comes and goes over about this long, as the battles' other beds do. */
		constexpr float RideSeconds = 1.2f;
	}

	struct Mixer::State
	{
		BattleScore::Recording Loop[Beds];
		/** Each loop starts elsewhere in itself, so that the same second of two of them never meets twice. */
		int64_t At[Beds] = {};
		float Level[Beds] = {};
		float Whole = -1.0f;
		float Piece[StepFrames * 2], Made[StepFrames * 2];
		int Left = 0;
	};

	Mixer::Mixer() : S(std::make_unique<State>())
	{
		for (int B = 0; B < Beds; ++B)
		{
			Want[B].store(0.0f, std::memory_order_relaxed);
			Shown[B].store(0.0f, std::memory_order_relaxed);
		}
	}
	Mixer::~Mixer() = default;

	bool Mixer::SetBed(Bed Which, std::vector<uint8_t> Ogg, std::string& OutError)
	{
		if (!S->Loop[Which].Open(std::make_shared<const std::vector<uint8_t>>(std::move(Ogg)), OutError)) return false;
		S->At[Which] = S->Loop[Which].Length() / Beds * Which / StepFrames * StepFrames;
		return true;
	}

	void Mixer::Tell(const Around& A)
	{
		double Db[Beds];
		Levels(A, R, Db);
		for (int B = 0; B < Beds; ++B) Want[B].store(Db[B] <= Off ? 0.0f : static_cast<float>(std::pow(10.0, Db[B] / 20.0)), std::memory_order_relaxed);
	}

	void Mixer::SetLevel(float Gain, float Seconds)
	{
		LevelSeconds.store(Seconds, std::memory_order_relaxed);
		WantLevel.store(std::max(0.0f, Gain), std::memory_order_relaxed);
	}

	void Mixer::Render(float* Out, int Frames)
	{
		State& T = *S;
		for (int Done = 0; Done < Frames;)
		{
			if (T.Left == 0)
			{
				Step(T.Made);
				T.Left = StepFrames;
			}
			const int Now = std::min(T.Left, Frames - Done);
			std::copy_n(T.Made + (StepFrames - T.Left) * 2, Now * 2, Out + Done * 2);
			T.Left -= Now;
			Done += Now;
		}
	}

	void Mixer::Step(float* To)
	{
		State& T = *S;
		std::fill(To, To + StepFrames * 2, 0.0f);
		constexpr float StepSeconds = static_cast<float>(StepFrames) / 48000.0f;
		const float Ride = 1.0f - std::exp(-StepSeconds / (RideSeconds / 3.0f));
		for (int B = 0; B < Beds; ++B)
		{
			if (!T.Loop[B].IsOpen()) continue;
			const float Was = T.Level[B], Aim = Want[B].load(std::memory_order_relaxed);
			float Is = Was + (Aim - Was) * Ride;
			if (Aim == 0.0f && Is < 0.0003f) Is = 0.0f;
			T.Level[B] = Is;
			Shown[B].store(Is, std::memory_order_relaxed);
			if (Was > 0.0f || Is > 0.0f)
			{
				// (a loop's length need not be a whole number of steps: its end and its beginning in one step)
				const int First = static_cast<int>(std::min<int64_t>(StepFrames, T.Loop[B].Length() - T.At[B]));
				T.Loop[B].Read(T.At[B], T.Piece, First);
				if (First < StepFrames) T.Loop[B].Read(0, T.Piece + First * 2, StepFrames - First);
				const float Slope = (Is - Was) / StepFrames;
				for (int F = 0; F < StepFrames; ++F)
				{
					const float G = Was + Slope * static_cast<float>(F + 1);
					To[F * 2] += T.Piece[F * 2] * G;
					To[F * 2 + 1] += T.Piece[F * 2 + 1] * G;
				}
			}
			T.At[B] = (T.At[B] + StepFrames) % T.Loop[B].Length();
		}
		const float WholeWant = WantLevel.load(std::memory_order_relaxed);
		if (T.Whole < 0.0f) T.Whole = WholeWant;
		const float Was = T.Whole, Move = std::min(1.0f, StepSeconds / std::max(0.001f, LevelSeconds.load(std::memory_order_relaxed) / 3.0f));
		T.Whole += (WholeWant - T.Whole) * Move;
		const float Slope = (T.Whole - Was) / StepFrames;
		for (int F = 0; F < StepFrames; ++F)
		{
			const float G = Was + Slope * static_cast<float>(F + 1);
			To[F * 2] *= G;
			To[F * 2 + 1] *= G;
		}
	}
}
