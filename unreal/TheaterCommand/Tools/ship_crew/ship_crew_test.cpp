// The ships' crews without the engine (Battle/ShipCrewCore, Battle/ShipCrewMen; the row "deckcrew"): every ship's crew file
// against her model, and her men through a battle: at work, struck, at the fires, leaving her, and blown up. Holds that
// every man stands on a deck, that none leaps, flies, gets stuck or goes through a pose the bank has not, that whoever ducks has
// room for it beside her steel, and what a step costs.
//
// Usage: ship_crew_test Content/Models/Ships/Fine [NAME ...]
#include "Battle/ShipCrewCore.h"
#include "Battle/ShipFineCore.h"
#include "Battle/ShipGunMounts.h"
#include "ducks.h"
#include "steel.h"

#include <zlib.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace ShipCrew;

namespace
{
	int Wrong = 0, Asked = 0;
	std::map<std::string, int> Said;
	int DuckMen = 0, DuckWas = 0, DuckNow = 0, DuckAsides = 0, DuckHunch = 0; // over all ships (HasRoomToDuck, DucksInItsPlace)
	void Hold(bool bTrue, const std::string& Ship, const std::string& What)
	{
		++Asked;
		if (bTrue) return;
		++Wrong;
		if (Said[Ship + What.substr(0, 24)]++ < 2) std::printf("WRONG  %s: %s\n", Ship.c_str(), What.c_str());
	}

	std::string Text(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::string((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
	}
	bool Mesh(const std::string& Path, ShipFineCore::Mesh& Out)
	{
		const std::string Packed = Text(Path);
		uint32_t Long = 0;
		const size_t Head = Packed.empty() ? 0 : ShipFineCore::PackedHead(reinterpret_cast<const uint8_t*>(Packed.data()), Packed.size(), Long);
		if (Head == 0) return false;
		std::vector<uint8_t> Raw(Long);
		uLongf Got = Long;
		return uncompress(Raw.data(), &Got, reinterpret_cast<const uint8_t*>(Packed.data()) + Head, Packed.size() - Head) == Z_OK && ShipFineCore::Read(Raw.data(), Raw.size(), Out);
	}

	/** A loader at a light gun. */
	bool Loads(const Post& P) { return P.Gun > 0 && (P.Does == Move::Load || P.Does == Move::Reach || P.Does == Move::Drum || P.Does == Move::Pass); }

	/** She lists to starboard and settles: the world's up in her own frame, and the sea on her. */
	struct Lie
	{
		double List = 0.0, Sunk = 0.0;
		Place Up() const { return { 0.0, -std::sin(List), std::cos(List) }; }
	};
	double SeaAt(const void* With, const Place& P)
	{
		const Lie& L = *static_cast<const Lie*>(With);
		return (L.Sunk + P.Y * std::sin(L.List)) / std::cos(L.List);
	}

	/** A submarine's sides are the round of her tanks: a slope for a man already when she lists a little. */
	bool RoundSides(const std::string& Ship) { return Ship.rfind("Submarine", 0) == 0; }

	struct Watch
	{
		Place Was;
		Man::Is State = Man::Is::Away;
		double Since = 0.0;
		uint32_t Seed = 0;
	};

	const char* Names[] = { "at his post", "on his beat", "down", "on his way to the fire", "at the fire", "coming back", "leaving", "at the rail", "on a rope", "dead", "gone", "on her side", "at ease", "called" };

	void Look(const std::string& Ship, const Plan& P, const Crew& C, const Lie& L, double T, double Dt, std::vector<Watch>& Seen)
	{
		Seen.resize(std::max(Seen.size(), C.Men().size()));
		for (size_t K = 0; K < C.Men().size(); ++K)
		{
			const Man& M = C.Men()[K];
			Watch& W = Seen[K];
			if (M.State != W.State || M.Seed != W.Seed) W.Since = T;
			const std::string Who = std::string("a man ") + Names[static_cast<int>(M.State)];
			char Where[96];
			std::snprintf(Where, sizeof(Where), " (%zu at %.1f %.1f %.1f, %.1f s)", K, M.At.X, M.At.Y, M.At.Z, T);
			Hold(std::isfinite(M.At.X + M.At.Y + M.At.Z + M.Facing + M.Time + M.Over), Ship, "no number for " + Who + Where);
			if (M.State != Man::Is::Away)
			{
				int A = -1, B = -1;
				float S = -1.f;
				Shown(M, A, B, S);
				Hold(A >= 0 && B >= 0 && A < AllPoses() && B < AllPoses() && S >= 0.f && S <= 1.f, Ship, "no pose for " + Who + Where);
				const Place U = Upright(M, L.Up());
				Hold(std::fabs(U.X * U.X + U.Y * U.Y + U.Z * U.Z - 1.0) < 1e-6, Ship, "no way up for " + Who + Where);
				if (W.Seed == M.Seed && W.State != Man::Is::Away && Dt > 0.0)
				{
					const double Far = std::sqrt(std::pow(M.At.X - W.Was.X, 2) + std::pow(M.At.Y - W.Was.Y, 2) + std::pow(M.At.Z - W.Was.Z, 2));
					Hold(Far < (M.State == Man::Is::OnSide ? 9.5 : 7.5) * Dt + 0.02, Ship, "a leap of " + std::to_string(Far) + " m by " + Who + Where);
				}
			}
			const bool bWalks = M.State == Man::Is::Going || M.State == Man::Is::Coming || M.State == Man::Is::Leaving || M.State == Man::Is::OnBeat || M.State == Man::Is::AtFire || M.State == Man::Is::AtRail;
			// (his first steps may be along a gallery too narrow for the floor to know)
			if (bWalks && !M.bLadder && !(M.Post >= 0 && (M.Leg <= 1 || M.Path.size() <= 2)))
			{
				// (some floor within a foot of his soles, his own cell's or one beside it)
				double Least = 1e9;
				for (int Dr = -2; Dr <= 2; ++Dr)
				{
					for (int Dc = -2; Dc <= 2; ++Dc)
					{
						const int Cell = P.Deck.At(M.At.X + 0.35 * Dc, M.At.Y + 0.35 * Dr);
						if (P.Deck.Stands(Cell)) Least = std::min(Least, std::fabs(static_cast<double>(P.Deck.Up[static_cast<size_t>(Cell)]) - M.At.Z));
					}
				}
				// (a step from a ladder's end may take him a moment)
				Hold(Least < 0.75, Ship, "off the floor by " + std::to_string(Least) + ": " + Who + Where);
			}
			const double Long = T - W.Since;
			if (M.State == Man::Is::Going || M.State == Man::Is::Leaving) Hold(Long < 80.0, Ship, "stuck: " + Who + Where);
			if (M.State == Man::Is::Down) Hold(Long < 25.0, Ship, "never up again: " + Who + Where);
			if (M.State == Man::Is::OnRope) Hold(Long < 25.0, Ship, "stuck: " + Who + Where);
			if (M.State == Man::Is::OnSide) Hold(L.Up().Y * M.Side > (RoundSides(Ship) ? 0.1 : 0.3), Ship, "no slope under " + Who + Where);
			W.Was = M.At;
			W.State = M.State;
			W.Seed = M.Seed;
		}
		for (const Hose& H : C.Hoses())
		{
			Hold(H.Line.size() >= 3 && H.Water >= 0.0 && H.Water <= 1.0, Ship, "a hose of nothing");
			for (const Place& Q : H.Line) Hold(std::fabs(Q.X) < 0.6 * P.Long && std::fabs(Q.Y) < 0.7 * P.Beam && std::isfinite(Q.Z), Ship, "a hose off her");
		}
	}

	/** How deep a man who goes over from there comes under a deck of hers before he is past it: he leaps as the air battles' men
	 * do (Fleet::Drop), 3.4 m out by the time he is in the water, no slower than 1.8 m a second. The edge of the deck he stands
	 * on may lie up to 1.3 m out: its cells are half a metre wide, and the rail stands within it. The cell he stands in may be
	 * the deck house's beside him: her steel says that he has room there. */
	double Through(const Plan& P, const Place& From, int Side)
	{
		constexpr double Rise = 1.6, Pull = 9.81;
		const double High = std::max(0.3, From.Z), Fall = (Rise + std::sqrt(Rise * Rise + 2.0 * Pull * High)) / Pull, Speed = std::max(1.8, 3.4 / std::max(0.6, Fall));
		double Deep = 0.0;
		for (double Off = 0.05; Off < P.Beam; Off += 0.1)
		{
			const int Cell = P.Deck.At(From.X, From.Y + Side * Off);
			if (!P.Deck.Stands(Cell) || Cell == P.Deck.At(From.X, From.Y)) continue;
			const double Z = static_cast<double>(P.Deck.Up[static_cast<size_t>(Cell)]), T = Off / Speed;
			if (std::fabs(Z - From.Z) < 0.4 && Off < 1.3) continue;
			Deep = std::max(Deep, Z - (From.Z + Rise * T - 0.5 * Pull * T * T));
		}
		return Deep;
	}
	/** How many of her men wait at her side in the place of another. */
	int InAnother(const Crew& C)
	{
		int Out = 0;
		for (size_t K = 0; K < C.Men().size(); ++K)
		{
			const Man& M = C.Men()[K];
			for (size_t Q = 0; M.State == Man::Is::AtRail && Q < K; ++Q)
			{
				const Man& O = C.Men()[Q];
				if (O.State != Man::Is::AtRail || std::hypot(O.At.X - M.At.X, O.At.Y - M.At.Y) > 0.25 || std::fabs(O.At.Z - M.At.Z) > 1.0) continue;
				++Out;
				break;
			}
		}
		return Out;
	}

	/** Her light guns that turn, all at once: round and back as fast as the heavier ones can, up and down. */
	std::vector<Laid> LaidAt(const Plan& P, double T)
	{
		std::vector<Laid> Out;
		for (const Turner& Gun : P.Turning)
		{
			// (48 degrees a second there and back between -160 and 130, and nothing for a while at either end)
			const double Own = std::fmod(Gun.N * 0.618, 1.0) * 6.0, At = std::max(0.0, T - 2.0 - Own);
			double Turn = 0.0;
			if (At < 2.7) Turn = 48.0 * At;
			else if (At < 10.7) Turn = 129.6;
			else if (At < 16.7) Turn = 129.6 - 48.0 * (At - 10.7);
			else Turn = -158.4;
			Out.push_back({ Gun.N, Turn, std::clamp(4.0 * At, 0.0, 60.0 - std::min(50.0, Gun.Lift)) });
		}
		return Out;
	}
	/** Her crew at guns that turn: whoever is on one turns with it to the hand, the man at the shoulder rests keeps behind it,
	 * and the rest come after it on their feet, in nobody's steel. */
	void AtGunsThatTurn(const std::string& Ship, const Plan& P, const ShipCrewSteel::Steel& Hers)
	{
		constexpr double Deg = 3.14159265358979 / 180.0, Dt = 1.0 / 30.0;
		Crew C;
		C.Begin(P, 21u, 0.0);
		std::vector<Watch> Seen;
		const Lie Level;
		std::map<int, double> Counted;
		int Rides = 0, Rests = 0, Walks = 0, Shut = 0, Barred = 0, Stood = 0, Late = 0;
		auto Turned = [&P](const Post& Of, const Place& At, double By)
		{
			const Turner& Gun = P.Turning[static_cast<size_t>(Of.Turns)];
			const double X = At.X - Gun.X, Y = At.Y - Gun.Y, Co = std::cos(By * Deg), Si = std::sin(By * Deg);
			return Place { Gun.X + X * Co - Y * Si, Gun.Y + X * Si + Y * Co, At.Z };
		};
		auto Check = [&](double T, const std::vector<Laid>& Guns, bool bStill)
		{
			for (const Man& M : C.Men())
			{
				if (M.Post < 0 || M.State != Man::Is::AtPost) continue;
				const Post& Of = P.Posts[static_cast<size_t>(M.Post)];
				if (Of.Turns < 0) continue;
				const double Turn = Guns[static_cast<size_t>(Of.Turns)].Turn;
				const bool bFree = std::find(Of.Room.begin(), Of.Room.end(), static_cast<int8_t>(-1)) == Of.Room.end();
				char Where[96];
				std::snprintf(Where, sizeof(Where), " (gun %d turned %.0f, he %.0f, %.1f s)", Of.Gun, Turn, M.Round, T);
				if (Of.Does == Move::Aim && !Of.bOn)
				{
					// (a gun whose gunner has not come with her is told of as one that nobody serves)
					const double Behind = std::fabs(std::remainder(Turn - M.Round, 360.0));
					Hold(Behind > 12.0 ? C.At(Of.Gun) == 0 : C.At(Of.Gun) > 0, Ship, "a gun fires without her gunner, or not with him" + std::string(Where));
				}
				if (Of.bOn && !M.bRounds)
				{
					const Place To = Turned(Of, Of.At, Turn);
					++Rides;
					Hold(std::hypot(M.At.X - To.X, M.At.Y - To.Y) < 0.03, Ship, "a man on a gun is not where it has taken him" + std::string(Where));
				}
				else if (Of.Does == Move::Aim && bFree && !M.bRounds)
				{
					const Turner& Gun = P.Turning[static_cast<size_t>(Of.Turns)];
					const Place To = Turned(Of, Of.At, Turn);
					const double Off = std::hypot(Of.At.X - Gun.X, Of.At.Y - Gun.Y), Now = std::hypot(M.At.X - Gun.X, M.At.Y - Gun.Y);
					++Rests;
					Hold(std::fabs(std::remainder(std::atan2(M.At.Y - Gun.Y, M.At.X - Gun.X) - std::atan2(To.Y - Gun.Y, To.X - Gun.X), 360.0 * Deg)) < 1.5 * Deg && Now < Off + 0.02 && Now > std::min(Off, 0.62) - 0.02, Ship, "a gunner is not at his rests" + std::string(Where));
					Hold(std::fabs(std::remainder(M.Facing - (Of.Facing + Turn * Deg), 360.0 * Deg)) < 6.0 * Deg, Ship, "a gunner looks away from his gun" + std::string(Where));
				}
				else if (!Of.bOn && bStill)
				{
					++Walks;
					const double Arc = std::fabs(std::remainder(Turn - M.Round, 360.0)) * Deg * std::hypot(Of.At.X - P.Turning[static_cast<size_t>(Of.Turns)].X, Of.At.Y - P.Turning[static_cast<size_t>(Of.Turns)].Y);
					Late += bFree && (Arc > 1.15 || M.bRounds) ? 1 : 0;
				}
				// (some posts of her modeller's are in her steel themselves)
				double& Was = Counted[M.Post];
				if (!Of.bOn && std::fabs(M.Round) > 5.0 && std::fabs(M.Round - Was) > 0.5)
				{
					// (each place once, however long he stands there)
					double Z = 0.0;
					Was = M.Round;
					++Stood;
					Shut += Hers.Room(M.At, 1, false, Z, Of.Gun) ? 0 : 1;
					Barred += Hers.Touches(M.At, 0.12, Of.Gun) ? 1 : 0;
				}
			}
		};
		for (int K = 1; K <= 40 * 30; ++K)
		{
			const double T = K * Dt;
			const std::vector<Laid> Guns = LaidAt(P, T);
			if (K == 29 * 30) C.Strike(0.1, 1, 3.0);
			C.Lay(Guns);
			C.Step(T, T > 1.0, Level.Up(), &SeaAt, &Level);
			Look(Ship, P, C, Level, T, Dt, Seen);
			if (T < 29.0 && K % 6 == 0) Check(T, Guns, T > 28.5);
		}
		// (she is laid anew at a film's cut: no step of time, and they are about her)
		Crew At;
		At.Begin(P, 22u, 0.0);
		std::vector<Laid> Guns = LaidAt(P, 40.0);
		At.Lay(Guns);
		Check(40.0, Guns, true);
		At.Step(0.0, true, Level.Up(), &SeaAt, &Level);
		for (Laid& G : Guns) G.Turn += 170.0;
		At.Lay(Guns);
		for (const Man& M : At.Men()) Hold(!M.bRounds, Ship, "a man walks after a gun that has leapt");
		Hold(Rides + Rests + Walks > 0, Ship, "nobody at her guns that turn");
		Hold(Late <= Walks / 12, Ship, std::to_string(Late) + " of " + std::to_string(Walks) + " loaders have not come after their gun");
		Hold(Shut <= 2 + Stood / 25, Ship, std::to_string(Shut) + " of " + std::to_string(Stood) + " places beside a turned gun where a man stood are in her steel");
		Hold(Barred <= 2 + Stood / 25, Ship, std::to_string(Barred) + " of " + std::to_string(Stood) + " places beside a turned gun where a man stood are in a guard rail or outside it");
	}

	/** Her crew file's words on where each man ducks keep him out of her steel, but for a few who stand in it as she was built. */
	void HasRoomToDuck(const std::string& Ship, const Plan& P, const ShipCrewSteel::Steel& Hers, const ShipCrewSteel::Crouched& Down)
	{
		constexpr int Deep = 40; // lines of his body with steel through them: a shoulder, or his head
		std::vector<ShipCrewSteel::Piece> Near, Gun;
		int Now = 0, Without = 0;
		for (const Post& M : P.Posts)
		{
			ShipCrewSteel::Crouched::Steels(P, M, Hers, Near, Gun);
			Without += Down.Through(Near, 0.0, 0.0, 0.0, Deep) > Deep ? 1 : 0;
			Now += (M.bDucks ? Down.Through(Near, M.DuckX, M.DuckY, M.DuckTurn, Deep) : M.Does == Move::Sit ? Down.Seated(Near, Deep) : Down.Hunched(Near, M.DuckX, M.DuckY, M.DuckTurn, Deep)) > Deep ? 1 : 0;
			Hold(std::hypot(M.DuckX, M.DuckY) < 0.45, Ship, "a man goes too far to duck");
			++DuckMen;
		}
		DuckWas += Without;
		DuckNow += Now;
		Hold(Now <= Without && Now <= 2 + static_cast<int>(P.Posts.size()) / 7, Ship, std::to_string(Now) + " of " + std::to_string(P.Posts.size()) + " men duck into her steel (" + std::to_string(Without) + " where they stand)");
	}
	/** Water comes down on all of her, her light guns turned away from where they were built pointing: each man at his post goes
	 * down where her file has room for him, turned with his gun, in one movement, and stands as he did before once it is over. */
	void DucksInItsPlace(const std::string& Ship, const Plan& P)
	{
		constexpr double Dt = 1.0 / 30.0, Deg = 3.14159265358979 / 180.0;
		Crew C;
		C.Begin(P, 31u, 0.0);
		std::vector<Laid> Guns;
		for (const Turner& Gun : P.Turning) Guns.push_back({ Gun.N, 90.0, 0.0 });
		C.Lay(Guns);
		struct Drawn
		{
			uint32_t Seed = 0;
			Place At;
			double Facing = 0.0, Down = 0.0;
		};
		std::vector<Drawn> Was;
		int Asides = 0, Hunch = 0, Late = 0, Whole = 0;
		for (int K = 1; K <= 18 * 30; ++K)
		{
			const double T = K * Dt;
			if (K == 60) C.Water({ 0.0, 0.0, 0.0 }, 2.0 * P.Long, 5.0, 0.0);
			C.Lay(Guns);
			C.Step(T, false, { 0.0, 0.0, 1.0 });
			Was.resize(std::max(Was.size(), C.Men().size()));
			for (size_t N = 0; N < C.Men().size(); ++N)
			{
				const Man& M = C.Men()[N];
				if (M.State == Man::Is::Away) continue;
				Drawn Is { M.Seed, M.At, M.Facing, Was[N].Down };
				Is.At = Tucked(M, M.At, Is.Facing);
				Is.Down = M.State == Man::Is::Down && (M.Now == Move::Duck || M.Now == Move::Hunch) ? Is.Down + Dt : 0.0;
				char Where[96];
				std::snprintf(Where, sizeof(Where), " (%zu, post %d, %.1f s)", N, M.Post, T);
				if (Was[N].Seed == M.Seed)
				{
					const double Far = std::hypot(Is.At.X - Was[N].At.X, Is.At.Y - Was[N].At.Y);
					Hold(Far < 7.5 * Dt + 0.02, Ship, "a man who ducks leaps " + std::to_string(Far) + " m" + Where);
					if (M.Tuck > 0.0) Hold(std::fabs(std::remainder(Is.Facing - Was[N].Facing, 360.0 * Deg)) < 0.8, Ship, "a man who ducks spins" + std::string(Where));
				}
				Was[N] = Is;
				if (M.Post < 0 || M.State == Man::Is::Dead) continue;
				const Post& Of = P.Posts[static_cast<size_t>(M.Post)];
				if (M.State == Man::Is::AtPost && T > 14.0)
				{
					++Whole;
					Late += M.Tuck > 0.0 ? 1 : 0;
				}
				// (down for a second: wherever he stood at his post, his place for it is told from there)
				if (Is.Down < 1.0 || Is.Down >= 1.0 + Dt) continue;
				const Place Stands = Of.Turns >= 0 ? StoodBy(P, Of, { Of.Gun, M.Round, 0.0 }).At : Of.At;
				if (std::hypot(M.At.X - Stands.X, M.At.Y - Stands.Y) > 0.02) continue;
				const double Faces = Of.Facing + M.Round * Deg, Co = std::cos(Faces), Si = std::sin(Faces);
				const Place To { M.At.X + Of.DuckX * Co - Of.DuckY * Si, M.At.Y + Of.DuckX * Si + Of.DuckY * Co, M.At.Z };
				Hold(M.Tuck == 1.0 && std::hypot(Is.At.X - To.X, Is.At.Y - To.Y) < 0.005 && std::fabs(std::remainder(Is.Facing - Faces - Of.DuckTurn, 360.0 * Deg)) < 0.005, Ship, "a man has not ducked where he has room" + std::string(Where));
				Hold((M.Now == Move::Duck) == Of.bDucks, Ship, "a man without room goes down, or one with room does not" + std::string(Where));
				Asides += Of.DuckX != 0.0 || Of.DuckY != 0.0 || Of.DuckTurn != 0.0 ? 1 : 0;
				Hunch += M.Now == Move::Hunch ? 1 : 0;
			}
		}
		Hold(Late == 0 && Whole > 0, Ship, std::to_string(Late) + " of " + std::to_string(Whole) + " men at their posts still stand where they ducked");
		DuckAsides += Asides;
		DuckHunch += Hunch;
	}

	std::map<Man::Is, int> Count(const Crew& C)
	{
		std::map<Man::Is, int> Out;
		for (const Man& M : C.Men()) ++Out[M.State];
		return Out;
	}
}

namespace
{
	/** The brass a man at a hose holds is where Hose has its nozzle (ShipCrewCore's Nozzle numbers), on every navy's man in every
	 * pose of his: the water starts at its mouth and leaves it the way it points. */
	void Nozzles(const std::string& Men)
	{
		for (const char* Navy : { "USA", "UK", "JAP", "GER", "ITA", "SOV" })
		{
			LandMen::Soldier Man;
			Body His;
			std::string Error;
			const bool bMade = Man.Load(Text(Men + "soldier_" + Navy + "_sailor.json"), Error) && His.Make(Man, Text(Men + "sailor_helmets.json"), HelmetOf(Navy), Error);
			Hold(bMade, Navy, "no body: " + Error);
			if (!bMade) continue;
			const Shape& Of = His.Of(Size::Near);
			for (int K = 0; K < PosesOf(Move::Hose); ++K)
			{
				const float* At = &His.At(Size::Near)[static_cast<size_t>((FirstPose(Move::Hose) + K) * Of.Points * 3)];
				double Least = 9.0, Most = -9.0;
				for (int I = 0; I < Of.Points; ++I)
				{
					if (Of.Of[I] != Part::Held || Of.Paint[I] != HeldPaint) continue;
					if (At[I * 3] > 0.4f) Least = std::min(Least, static_cast<double>(At[I * 3])); // (what brass he has not in his hands lies folded behind them)
					Most = std::max(Most, static_cast<double>(At[I * 3]));
				}
				// (the middle of its points within three centimetres of an end)
				auto End = [&](double X)
				{
					Place Sum;
					int Many = 0;
					for (int I = 0; I < Of.Points; ++I)
					{
						if (Of.Of[I] != Part::Held || Of.Paint[I] != HeldPaint || std::fabs(At[I * 3] - X) > 0.03) continue;
						Sum.X += At[I * 3];
						Sum.Y += At[I * 3 + 1];
						Sum.Z += At[I * 3 + 2];
						++Many;
					}
					const double By = 1.0 / std::max(1, Many);
					return Place { Sum.X * By, Sum.Y * By, Sum.Z * By };
				};
				const Place Tip = End(Most), Foot = End(Least);
				const std::string Where = "the nozzle in pose " + std::to_string(K);
				Hold(std::fabs(Tip.X - NozzleAhead) < 0.03 && std::fabs(Tip.Y - NozzleRight) < 0.03 && std::fabs(Tip.Z - NozzleOver) < 0.03, Navy,
					Where + " ends at " + std::to_string(Tip.X) + " " + std::to_string(Tip.Y) + " " + std::to_string(Tip.Z));
				Hold(std::fabs((Tip.Z - Foot.Z) / (Tip.X - Foot.X) - NozzleRise) < 0.08, Navy, Where + " rises by " + std::to_string((Tip.Z - Foot.Z) / (Tip.X - Foot.X)));
			}
		}
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2) return 2;
	const std::string Folder = Argv[1];
	std::vector<std::string> Ships(Argv + 2, Argv + Argc);
	if (Ships.empty())
	{
		for (const auto& E : std::filesystem::directory_iterator(Folder))
		{
			const std::string File = E.path().filename().string(), Ends = ".near.shp";
			if (File.size() > Ends.size() && File.compare(File.size() - Ends.size(), Ends.size(), Ends) == 0) Ships.push_back(File.substr(0, File.size() - Ends.size()));
		}
		std::sort(Ships.begin(), Ships.end());
	}
	ShipCrewSteel::Crouched Ducker;
	{
		std::string Error;
		const std::string Men = Folder + "/../../Soldiers/";
		Hold(Ducker.Make(Text(Men + "soldier_USA_sailor.json"), Text(Men + "sailor_helmets.json"), Error), "a sailor", "no body: " + Error);
		Nozzles(Men);
	}
	double Worst = 0.0, All = 0.0;
	long Steps = 0;
	int Told1 = 0; // ships with a loader at a light gun
	for (const std::string& Name : Ships)
	{
		ShipFineCore::Mesh Her, Mid;
		Plan P;
		std::string Error;
		if (!Mesh(Folder + "/" + Name + ".near.shp", Her) || !Mesh(Folder + "/" + Name + ".mid.shp", Mid))
		{
			Hold(false, Name, "no model");
			continue;
		}
		// (her decks as the scene reads them, off her middle form)
		const ShipDecks::Grid Decks = ShipDecks::Of(Mid.At.data(), Mid.Points, Mid.Index.data(), Mid.Index.size());
		const bool bRead = ReadPlan(Text(Folder + "/../Crew/" + Name + ".json"), Decks, P, Error);
		Hold(bRead, Name, "her crew file: " + Error);
		if (!bRead) continue;
		const bool bBoat = RoundSides(Name);
		Hold(P.NearPoints == Her.Points, Name, "her crew file is another model's: run stations again");
		Hold(P.Posts.size() >= (bBoat ? 6u : 30u), Name, "too few men");
		uint32_t Last = 0;
		int AtGuns = 0;
		for (const Post& M : P.Posts)
		{
			Hold(M.FirstPoint >= Last && M.Points > 60 && M.FirstPoint + M.Points <= Her.Points, Name, "a figure's points are not hers");
			Last = M.FirstPoint + M.Points;
			Hold(std::fabs(M.At.X) < 0.56 * P.Long && std::fabs(M.At.Y) < 0.60 * P.Beam && M.At.Z > 0.5 && M.At.Z < 60.0, Name, "a post off her");
			AtGuns += M.Gun > 0 ? 1 : 0;
			Hold(M.Group >= 0 && static_cast<size_t>(M.Group) < std::max<size_t>(1, Her.Groups.size()), Name, "a post on a part she has not");
		}
		if (!bBoat) Hold(!P.Beats.empty(), Name, "no beats");
		Hold(P.Rails[0].size() > 40 && P.Rails[1].size() > 40, Name, "no rails");
		for (const std::vector<RailPlace>& R : P.Rails)
		{
			for (const RailPlace& Q : R) Hold(Q.Edge > std::fabs(Q.At.Y) - 0.05 && Q.Edge < std::fabs(Q.At.Y) + 5.0, Name, "a place at the rail " + std::to_string(std::fabs(Q.At.Y)) + " m out, her side " + std::to_string(Q.Edge));
			for (const RailPlace& Q : R)
			{
				const double Deep = Q.Row == 0 ? Through(P, Q.At, &R == &P.Rails[1] ? 1 : -1) : 0.0;
				Hold(Deep < 0.2, Name, "a rail inside her: " + std::to_string(Deep) + " m through a deck from " + std::to_string(Q.At.X) + " " + std::to_string(Q.At.Y) + " " + std::to_string(Q.At.Z));
				// (a guard rail stands on a deck; without one the place needs a metre of level deck, or it is a ledge of her side)
				auto Level = [&](double Y)
				{
					const int Cell = P.Deck.At(Q.At.X, Y);
					return P.Deck.Stands(Cell) && std::fabs(static_cast<double>(P.Deck.Up[static_cast<size_t>(Cell)]) - Q.At.Z) < 0.6;
				};
				if (Q.Row == 0 && !Q.bWire) Hold(Level(Q.At.Y - 0.5) || Level(Q.At.Y + 0.5), Name, "a place on a ledge at " + std::to_string(Q.At.X) + " " + std::to_string(Q.At.Y) + " " + std::to_string(Q.At.Z));
			}
		}
		{
			// Her own steel: nobody at a rail has it through him, nor nothing under his soles.
			std::vector<std::pair<uint32_t, uint32_t>> Figures;
			for (const Post& M : P.Posts) Figures.emplace_back(M.FirstPoint, M.Points);
			ShipFineCore::LeaveOut(Her, Figures);
			ShipGunMounts::File Mounts;
			const bool bMounts = ShipGunMounts::Read(Text(Folder + "/../Mounts/" + Name + ".json"), Mounts) && Mounts.Near == Her.Points;
			std::vector<int> Owner(Her.Points, 0);
			for (const ShipGunMounts::Mount& Of : Mounts.Mounts)
			{
				for (const ShipGunMounts::Runs* R : { &Of.Turns, &Of.Lifts })
				{
					for (const std::pair<uint32_t, uint32_t>& Each : *R) std::fill_n(Owner.begin() + Each.first, Each.second, Of.N);
				}
			}
			const ShipCrewSteel::Steel Hers(Her, Owner);
			Hold(bMounts, Name, "her light guns' file is another model's (Ships/Mounts)");
			for (const Turner& Gun : P.Turning)
			{
				Hold(std::any_of(Mounts.Mounts.begin(), Mounts.Mounts.end(), [&Gun](const ShipGunMounts::Mount& Of) { return Of.N == Gun.N && std::hypot(Of.AxisFore - Gun.X, Of.AxisRight - Gun.Y) < 0.01 && std::fabs(Of.Lift - Gun.Lift) < 0.6; }), Name, "a gun that turns about another place: run stations again");
			}
			if (!P.Turning.empty()) AtGunsThatTurn(Name, P, Hers);
			HasRoomToDuck(Name, P, Hers, Ducker);
			DucksInItsPlace(Name, P);
			double Z = 0.0;
			for (const int S : { 0, 1 })
			{
				for (const RailPlace& Q : P.Rails[S]) Hold(Hers.Room(Q.At, S == 1 ? 1 : -1, false, Z) && std::fabs(Z - Q.At.Z) < 0.12, Name, "no room for a man at " + std::to_string(Q.At.X) + " " + std::to_string(Q.At.Y) + " " + std::to_string(Q.At.Z) + ": run stations again");
				Crew C;
				C.Begin(P, 7u, 0.0);
				C.FromBelow(30);
				C.Lose(S == 1 ? 1 : -1, false);
				for (int K = 1; K <= 250; ++K) C.Step(K * 0.1, false, { 0.0, 0.0, 1.0 });
				int Stand = 0, Shut = 0;
				for (const Man& M : C.Men())
				{
					if (M.State != Man::Is::AtRail) continue;
					++Stand;
					Shut += Hers.Room(M.At, S == 1 ? 1 : -1, false, Z) ? 0 : 1;
				}
				Hold(Shut <= 2 + Stand / 25, Name, std::to_string(Shut) + " of " + std::to_string(Stand) + " men at her rail in her steel");
			}
		}

		const double Dt = 1.0 / 30.0;
		std::string Told;
		{
			// One light gun fires, and the scene says which: its own men serve it, those at the others stand ready.
			Crew C;
			C.Begin(P, 5u, 0.0);
			int Gun = 0;
			for (const Post& M : P.Posts) Gun = Gun == 0 && Loads(M) ? M.Gun : Gun;
			const int Crewed = static_cast<int>(P.AtGuns.size()) - 1;
			Hold(AtGuns > 0 && Crewed > 0, Name, "nobody at a light gun");
			for (int N = 1; N <= Crewed; ++N) Hold(C.At(N) == P.AtGuns[static_cast<size_t>(N)], Name, "a gun's crew miscounted at the start");
			std::vector<double> Guns(P.AtGuns.size(), -1.0);
			double Busy[2] = { 0.0, 0.0 }, Whole[2] = { 0.0, 0.0 };
			const Lie Level;
			for (int K = 1; K <= 480; ++K)
			{
				const double T = K * Dt;
				if (Gun > 0 && T > 2.0 && T < 14.0) Guns[static_cast<size_t>(Gun)] = T + 0.5;
				C.Step(T, true, Level.Up(), &SeaAt, &Level, &Guns);
				for (const Man& M : C.Men())
				{
					if (T < 4.0 || T > 14.0 || M.Post < 0 || !Loads(P.Posts[static_cast<size_t>(M.Post)])) continue;
					const int Which = P.Posts[static_cast<size_t>(M.Post)].Gun == Gun ? 0 : 1;
					Whole[Which] += 1.0;
					Busy[Which] += M.bBusy ? 1.0 : 0.0;
				}
			}
			if (Gun > 0)
			{
				Hold(Busy[0] > 0.6 * Whole[0], Name, "the firing gun's loaders work only " + std::to_string(Busy[0] / std::max(1.0, Whole[0])) + " of the time");
				Hold(Busy[1] < 0.5 * Whole[1] + 1.0, Name, "the other guns' loaders work " + std::to_string(Busy[1] / std::max(1.0, Whole[1])) + " of the time");
				++Told1;
			}
			C.Lose(1, true);
			C.Step(16.1, true, Level.Up(), &SeaAt, &Level, &Guns);
			for (int N = 1; N <= Crewed; ++N) Hold(C.At(N) == 0, Name, "a gun still served as she is left");
		}
		for (int Run = 0; Run < 3; ++Run)
		{
			// Run 0: struck twice, then lost and left in good order; run 1: lost quickly; run 2: her magazine.
			Crew C;
			C.Begin(P, 11u + static_cast<uint32_t>(Run), 0.0);
			C.FromBelow(30);
			std::vector<Watch> Seen;
			Lie L;
			const size_t Began = C.Men().size();
			const double LostAt = Run == 0 ? 90.0 : 25.0, Ends = Run == 0 ? 170.0 : 75.0;
			int Took = 0, Fought = 0;
			size_t Lines = 0, Ropes = 0, Down = 0;
			std::set<uint32_t> Whose; // (the men she began with; Came: those who have come up from below since)
			for (const Man& M : C.Men()) Whose.insert(M.Seed);
			std::set<uint32_t> Came;
			for (int K = 1; K * Dt < Ends; ++K)
			{
				const double T = K * Dt;
				if (Run < 2 && K == 300) C.Strike(0.12, 1, 3.0);
				if (Run == 0 && K == 1500) C.Strike(-0.25, -1, 4.0);
				if (std::fabs(T - LostAt) < 0.5 * Dt)
				{
					if (Run == 2) C.BlowUp(0.25);
					C.Lose(Run == 1 ? 1 : -1, Run > 0);
				}
				if (T > LostAt) L.List = std::min(0.35, 0.0045 * (T - LostAt)), L.Sunk = 0.01 * (T - LostAt);
				const auto Before = std::chrono::steady_clock::now();
				C.Step(T, T > 5.0 && T < LostAt, L.Up(), &SeaAt, &L);
				const double Took2 = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Before).count();
				All += Took2;
				++Steps;
				Worst = std::max(Worst, Took2);
				if (T > LostAt + (Run == 0 ? 14.0 : 3.0) && K % 24 == 0)
				{
					Place At;
					uint32_t Seed = 0;
					const int Over = Run == 1 && K % 48 == 0 ? 1 : -1;
					if (C.TakeOver(((K / 24 * 37) % 80 - 40) * 0.01 * P.Long, Over, 0.3 * P.Long, At, Seed))
					{
						++Took;
						const double Deep = Through(P, At, Over);
						Hold(Deep < 0.35, Name, "a man goes over from inside her, " + std::to_string(Deep) + " m through a deck, from " + std::to_string(At.X) + " " + std::to_string(At.Y) + " " + std::to_string(At.Z));
					}
				}
				Look(Name, P, C, L, T, Dt, Seen);
				if (Run == 1 && K % 10 == 0)
				{
					for (const Man& M : C.Men())
					{
						if (M.State != Man::Is::Away && !Whose.count(M.Seed)) Came.insert(M.Seed);
					}
				}
				Fought = std::max(Fought, Count(C)[Man::Is::AtFire]);
				Down = std::max(Down, static_cast<size_t>(Count(C)[Man::Is::Down]));
				Lines = std::max(Lines, C.Hoses().size());
				Ropes = std::max(Ropes, C.Ropes().size());
				if (Run == 0 && K == static_cast<int>((LostAt + 38.0) / Dt))
				{
					const int Twice = InAnother(C);
					Hold(Twice <= 1 + static_cast<int>(Began) / 25, Name, std::to_string(Twice) + " men at her rail stand in another");
				}
				if (Run == 0 && K == static_cast<int>((LostAt + 38.0) / Dt) && !bBoat)
				{
					std::map<Man::Is, int> N = Count(C);
					Hold(N[Man::Is::AtRail] + N[Man::Is::Leaving] + Took > static_cast<int>(Began) / 4, Name, "only " + std::to_string(N[Man::Is::AtRail]) + " of " + std::to_string(Began) + " men at her rail");
				}
			}
			// (lost in haste they pour out of her doors all the same)
			if (Run == 1 && !bBoat && P.Doors.size() > 3) Hold(Came.size() >= 15, Name, "only " + std::to_string(Came.size()) + " of 30 men come up from below as she goes");
			if (Run == 0)
			{
				if (!bBoat) Hold(Fought >= 2 && Lines >= 1, Name, "nobody fights her fire");
				if (!bBoat) Hold(Took > 10, Name, "only " + std::to_string(Took) + " men to take over the side");
				Hold(Down > Began / 4, Name, "nobody ducks");
				Told = std::to_string(Fought) + " at a fire, " + std::to_string(Ropes) + " ropes, " + std::to_string(Took) + " over the side";
			}
		}
		// She rolls over to starboard: the men at her port rail climb over it and slide down her plates into the sea. None on an even
		// keel, none on the side that goes under, and none for whoever does not ask.
		{
			Crew C;
			C.Begin(P, 23u, 0.0);
			C.FromBelow(30);
			std::vector<Watch> Seen;
			Lie L;
			int Asked2 = 0, Slid = 0, OfHers = 0, In = 0, Off = 0;
			double Fastest = 0.0, Farthest = 0.0, Through2 = 0.0, Highest = 0.0;
			std::set<uint32_t> On;
			for (int K = 1; K * Dt < 46.0; ++K)
			{
				const double T = K * Dt;
				if (std::fabs(T - 4.0) < 0.5 * Dt) C.Lose(-1, true);
				if (T > 12.0) L.List = std::min(1.3, 0.05 * (T - 12.0)), L.Sunk = 0.04 * (T - 12.0);
				C.Step(T, false, L.Up(), &SeaAt, &L);
				if (T > 8.0 && K % 12 == 0)
				{
					Place At;
					uint32_t Seed = 0;
					bool bSlides = false;
					const int Over = K % 36 == 0 ? 1 : -1;
					if (C.TakeOver(((K / 12 * 37) % 80 - 40) * 0.01 * P.Long, Over, 0.3 * P.Long, At, Seed, &bSlides))
					{
						++Asked2;
						Slid += bSlides;
						Hold(!bSlides || (Over < 0 && std::sin(L.List) > (RoundSides(Name) ? 0.1 : 0.4)), Name, "a man slides down a side that is no slope, she lists " + std::to_string(L.List));
					}
				}
				Look(Name, P, C, L, T, Dt, Seen);
				for (const Man& M : C.Men())
				{
					if (M.State != Man::Is::OnSide) continue;
					On.insert(M.Seed);
					Fastest = std::max(Fastest, M.Slips);
					Farthest = std::max(Farthest, M.Path.front().Z - M.At.Z);
					ShipDecks::Place Q, Above, Under;
					// (not where they end, at the turn of her bilge or under her stern)
					const auto At = [&](double Z, ShipDecks::Place& Of) { return ShipDecks::Plating(Decks, -M.At.X, Z, -M.Side, Of); };
					if (M.Next > 1.3 && At(M.At.Z, Q) && At(M.At.Z + 0.5, Above) && At(M.At.Z - 0.6, Under) && std::fabs(Above.Y - Under.Y) < 1.2) Through2 = std::max(Through2, std::fabs(std::fabs(Q.Y) - std::fabs(M.At.Y)));
				}
				for (const Went& W : C.TakeWent())
				{
					OfHers += !W.bScenes;
					const double Wet = (SeaAt(&L, W.At) - W.At.Z) * std::cos(L.List);
					// (from the end of her plates he drops: that is her bilge or her stern's overhang, never high on her side)
					Hold(On.count(W.Seed) == 1 && (Wet > -0.2 || W.At.Z < 1.2), Name, "a man off her side " + std::to_string(-Wet) + " m over the sea, " + std::to_string(W.At.Z) + " m above her waterline");
					Highest = std::max(Highest, -Wet);
					(Wet > -0.2 ? In : Off) += 1;
				}
			}
			size_t Places = 0;
			for (const RailPlace& R : P.Rails[0]) Places += !R.Plates.empty();
			if (Places >= 40) Hold(On.size() >= 4 && In + Off >= 4, Name, "only " + std::to_string(On.size()) + " men slide down her side as she rolls over, " + std::to_string(In + Off) + " to the end of it");
			Hold(Fastest < 6.01 && Through2 < 1.6, Name, "a man " + std::to_string(Through2) + " m off her plates, at " + std::to_string(Fastest) + " m a second");
			std::printf("  %-18s %3zu places of %3zu; %d asked, %d slid, %d of themselves, %zu in all: %d into the sea, %d off the end of her plates, %.1f m up at most; %.1f m down her, %.1f m a second, %.2f m off them\n",
				Name.c_str(), Places, P.Rails[0].size(), Asked2, Slid, OfHers, On.size(), In, Off, Highest, Farthest, Fastest, Through2);
		}
		std::printf("%-18s %3zu posts, %2zu beats, %3zu + %3zu at the rails, %3zu doors; %s\n", Name.c_str(), P.Posts.size(), P.Beats.size(), P.Rails[0].size(), P.Rails[1].size(), P.Doors.size(), Told.c_str());
	}
	std::printf("%d ships whose loaders serve the gun that fires\n", Told1);
	std::printf("%d men who duck: %d with a shoulder or a head in her steel, %d where they stand; %d go aside for it, %d stay on their feet\n", DuckMen, DuckNow, DuckWas, DuckAsides, DuckHunch);
	std::printf("a step of a ship's crew: %.3f ms, the longest %.2f ms\n", All / std::max(1L, Steps), Worst);
	std::printf("%d of %d held\n", Asked - Wrong, Asked);
	return Wrong == 0 && Asked > 0 ? 0 : 1;
}
