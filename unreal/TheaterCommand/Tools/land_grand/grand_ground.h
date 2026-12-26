#pragma once
// The ground the grand cameras are tried on (Tools/land_grand): a recorded or a live-fought battle read, its field laid
// as the scene lays it, the men and vehicles placed on it from the recording at any battle second, and the camera's
// world over all of that, as Tools/land_play/land_play_test.cpp sets it up. And a small grey picture of what a camera
// sees of it, ray by ray, to look at a framing with no engine.

#include "Battle/LandEye.h"
#include "Battle/LandFeed.h"
#include "Battle/LandField.h"
#include "Battle/LandGrassFire.h"
#include "Battle/LandJson.h"
#include "Battle/LandSight.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace Grand
{
	using LandPlay::Vec;
	inline constexpr double Pi = 3.14159265358979323846, Deg = Pi / 180.0;

	struct Ground
	{
		LandFeed::Recording Rec;
		std::unique_ptr<LandField::Ground> Field;
		LandSight::Room Sight;
		LandEye::World World;
		double PlacedAt = -1e9;

		bool Read(const std::string& Path)
		{
			std::string Text, Error;
			// (a folder: a live battle as Tools/land_live/deltas.ts writes it, its header now and its pieces as Grow asks)
			const bool bFolder = Path.size() < 5 || Path.compare(Path.size() - 5, 5, ".json") != 0;
			if (!LandJson::ReadFile(bFolder ? Path + "/header.json" : Path, Text)) { std::printf("cannot read %s\n", Path.c_str()); return false; }
			if (bFolder)
			{
				std::ifstream In(Path + "/deltas.jsonl");
				for (std::string Line; std::getline(In, Line);)
					if (!Line.empty()) Pieces.push_back(Line);
			}
			else LandFeed::AddPatrolMen(Text);
			if (!LandFeed::ReadRecording(Text, Rec, Error)) { std::printf("cannot read the recording: %s\n", Error.c_str()); return false; }
			LandField::Field F = LandSight::FieldOf(Rec);
			if (const char* V = std::getenv("LAND_FIELD_TRIAL")) F.Trial = V; // (the looks on trial, as the film maker takes them)
			Field = std::make_unique<LandField::Ground>(F);
			Sight.Lay(Field.get());
			World.Height = [this](double X, double Y) { return Field->HeightAt(X, Y); };
			// (the scene's own words for where the eye may stand and what it sees over: LandBattle.cpp, EyeWorld)
			World.Free = [this](const Vec& At)
			{
				LandField::Drawn What = LandField::Drawn::Pasture;
				const double Z = Field->HeightAt(At.X, At.Y, &What);
				if (What == LandField::Drawn::Floor || What == LandField::Drawn::Wall) return false;
				return !(What == LandField::Drawn::Bank && At.Z < Z + 3.2);
			};
			World.Open = [this](const Vec& From, const Vec& To)
			{
				const Vec Way = To - From;
				const double Long = Way.Length();
				const int Steps = std::clamp(static_cast<int>(Long / 2.0), 2, 200);
				for (int K = 1; K < Steps; ++K)
				{
					const double Share = static_cast<double>(K) / Steps;
					if (Share * Long < 1.5 || (1.0 - Share) * Long < 2.5) continue;
					const Vec At = From + Way * Share;
					LandField::Drawn What = LandField::Drawn::Pasture;
					double Top = Field->HeightAt(At.X, At.Y, &What);
					switch (What)
					{
					case LandField::Drawn::Bank: Top += 3.0; break;
					case LandField::Drawn::Wall: Top += 2.0; break;
					case LandField::Drawn::Floor: Top += Field->HouseTopAt(At.X, At.Y); break;
					case LandField::Drawn::Woods: Top += 14.0; break;
					default: break;
					}
					if (At.Z < Top) return false;
				}
				return true;
			};
			World.Crop = [this](double X, double Y)
			{
				std::vector<LandField::Placed> Near;
				Field->Clutter(X - 0.7, Y - 0.7, X + 0.7, Y + 0.7, Near);
				const double Z = Field->HeightAt(X, Y);
				double Top = 0.0;
				for (const LandField::Placed& One : Near)
				{
					if (One.Kind != LandField::Base::Wheat && One.Kind != LandField::Base::TallGrass) continue;
					Top = std::max(Top, static_cast<double>(One.Z) + static_cast<double>(Field->BaseOf(One.Kind).Height) * static_cast<double>(One.ScaleZ) - Z);
				}
				return Top;
			};
			World.Growth = [this](double X, double Y) { return Field->GrowthAt(X, Y); };
			World.Solid = [this](const Vec& At, int Except) { return static_cast<int>(Sight.At(At, Except)); };
			if (("," + F.Trial + ",").find(",fieldfires,") != std::string::npos)
			{
				LandGrassFire::Settings S;
				S.Wide = Rec.Ground.W;
				S.Deep = Rec.Ground.H;
				S.WindX = Rec.Weather.bWind ? Rec.Weather.WindX : 2.6;
				S.WindY = Rec.Weather.bWind ? Rec.Weather.WindY : 1.2;
				S.Seed = static_cast<uint32_t>(Rec.Seed);
				S.Grows = LandGrassFire::GrowsOn(*Field, Rec.WeatherWord == "rain");
				S.Ground = [this](double X, double Y) { return Field->DrawnZ(X, Y); };
				S.Shown = [this](double X, double Y) { return Field->ShownAt(X, Y); };
				Fires = std::make_unique<LandGrassFire::Fires>();
				Fires->Begin(S);
				World.Blazes = [this](std::vector<LandEye::World::Blaze>& Out)
				{
					Out.clear();
					std::vector<LandGrassFire::Fires::Foot> Feet;
					Fires->Smokes(Feet);
					for (const LandGrassFire::Fires::Foot& At : Feet) Out.push_back({ At.X, At.Y, At.Wide, std::min(At.Strong, At.Flames) });
				};
			}
			return true;
		}

		/** The corn and grass that burn (the row "fieldfires", where the words on trial hold it), about as the game lights
		 * them: by the shells the recording has, and by three tanks in five of those knocked out, the game's own burning
		 * tanks being its kit's to say. Life, the seconds of life since the last call. */
		std::unique_ptr<LandGrassFire::Fires> Fires;
		std::vector<uint8_t> LitBy;
		size_t Burst = 0;
		void Burn(double T, double Life)
		{
			if (!Fires) return;
			std::vector<LandGrassFire::Spot> Men;
			LitBy.resize(Rec.Tracks.size(), 0);
			for (size_t K = 0; K < Rec.Tracks.size(); ++K)
			{
				const LandFeed::Track& Tr = Rec.Tracks[K];
				if (Tr.bTwin || Tr.At.empty() || Tr.Start() > T || (Tr.Out >= 0.0 && T > Tr.Out)) continue;
				const LandFeed::Spot S = LandFeed::SpotAt(Tr, T);
				if (!Tr.IsVehicle()) Men.push_back({ S.X, S.Y });
				else if (!LitBy[K] && Tr.Role == "tank" && K % 5 < 3 && Tr.Fell >= 0.0 && T > Tr.Fell + LandGrassFire::Fires::WreckAfter(static_cast<int>(K)))
					LitBy[K] = Fires->FromWreck(S.X, S.Y, 6.4) || T > Tr.Fell + LandGrassFire::Fires::WreckTries;
			}
			Fires->Keep(Men);
			for (; Burst < Rec.Rounds.size() && Rec.Rounds[Burst].T <= T; ++Burst)
			{
				const LandFeed::Round& Rd = Rec.Rounds[Burst];
				if (!Rd.bMate && (Rd.W == "gun" || Rd.W == "mortar")) Fires->FromShell(Rd.X, Rd.Y, Rd.W == "gun" ? 105.0 : 81.0, false);
			}
			Fires->Step(Life);
		}

		/** A live battle's pieces, and how many are read: the rules fought Lead battle seconds ahead of the picture, as the
		 * game has it (LandLive). Nothing to do for a battle read whole. */
		std::vector<std::string> Pieces;
		size_t Grown = 0;
		void Grow(double Battle, double Lead = 2.5)
		{
			while (Grown < Pieces.size() && !Rec.bOver && Rec.Fought < Battle + Lead)
			{
				LandFeed::Grown G;
				std::string Error;
				if (!LandFeed::AppendDelta(Pieces[Grown++], Rec, G, Error)) { std::printf("a piece not read: %s\n", Error.c_str()); return; }
			}
		}
		/** When the battle is over for the picture: a recording's end, or the last piece's. */
		bool Over(double Battle) const { return Pieces.empty() ? Battle > Rec.End : Grown >= Pieces.size() && Battle > Rec.End; }

		/** The men and vehicles where the recording has them at a battle second (the game asks its own posed ones). */
		void Place(double T)
		{
			if (std::abs(T - PlacedAt) < 1e-9) return;
			PlacedAt = T;
			Sight.ClearMovers();
			for (size_t K = 0; K < Rec.Tracks.size(); ++K)
			{
				const LandFeed::Track& Tr = Rec.Tracks[K];
				if (Tr.bTwin || Tr.Start() > T || (Tr.Out >= 0.0 && T > Tr.Out + 1.0)) continue;
				const LandFeed::Spot S = LandFeed::SpotAt(Tr, T);
				const Vec Feet(S.X, S.Y, World.Height(S.X, S.Y));
				const LandFeed::Change* const C = LandFeed::ChangeAt(Tr, T);
				if (Tr.IsVehicle())
				{
					double Turret = S.F;
					if (C && C->bAim) Turret = LandFeed::FacingTo(S.X, S.Y, C->AimX, C->AimY);
					const int Of = static_cast<int>(K);
					if (Tr.Role == "tank") Sight.Add(LandSight::Machine::Plain(Of, Feet, S.F, Turret, 6.4, 3.4, 2.8, true));
					else if (Tr.Role == "gun") Sight.Add(LandSight::Machine::Plain(Of, Feet, S.F, S.F, 5.5, 2.0, 1.6, false));
					else Sight.Add(LandSight::Machine::Plain(Of, Feet, S.F, S.F, 6.0, 2.3, 2.8, false));
					continue;
				}
				LandSight::Man M;
				M.Track = static_cast<int>(K);
				M.Feet = Feet + Vec(0.0, 0.0, 0.3);
				const std::string Pose = C ? C->Pose : std::string("idle");
				const bool bFallen = Tr.Fell >= 0.0 && Tr.Fell <= T;
				const bool bDown = Pose == "fire_prone" || Pose == "hide" || Pose == "observe" || Pose == "crawl" || Pose == "cower" || Pose == "lmg_burst";
				if (bFallen || bDown) M.Top = Feet + Vec(std::sin(S.F) * 1.4, std::cos(S.F) * 1.4, 0.3);
				else M.Top = Feet + Vec(0.0, 0.0, Pose == "fire_kneel" || Pose == "wait" ? 1.1 : 1.6);
				Sight.Add(M);
			}
		}
	};

	/** The picture's axes for a pose (a vertical lens, 16 to 9). */
	struct Axes
	{
		Vec Fwd, Right, Up;
		double TanV = 0.0, TanH = 0.0;
		explicit Axes(const LandEye::Pose& P, double Aspect = 16.0 / 9.0)
		{
			Fwd = (P.Look - P.Eye).Unit();
			Right = Vec(Fwd.Y, -Fwd.X, 0.0);
			Right = Right.Length() < 1e-6 ? Vec(1.0, 0.0, 0.0) : Right.Unit();
			Up = Vec(Right.Y * Fwd.Z - Right.Z * Fwd.Y, Right.Z * Fwd.X - Right.X * Fwd.Z, Right.X * Fwd.Y - Right.Y * Fwd.X);
			TanV = std::tan(0.5 * P.Fov * Deg);
			TanH = TanV * Aspect;
		}
	};

	/** What the camera sees, in greys: the ground by its slope and how far, the things dark, the men white, the vehicles
	 * light with a dark line. A PGM of Wide by High. */
	inline void Picture(Ground& G, const LandEye::Pose& P, double T, const std::string& Path, int Wide = 480, int High = 270)
	{
		G.Place(T);
		// (the movers alone are asked as rods and boxes near each ray: the room answers "a man" and "a thing"; a thing is a
		// vehicle where one stands near)
		std::vector<Vec> Machines;
		for (const LandFeed::Track& Tr : G.Rec.Tracks)
			if (Tr.IsVehicle() && !Tr.bTwin && Tr.Start() <= T)
			{
				const LandFeed::Spot S = LandFeed::SpotAt(Tr, T);
				if (std::hypot(S.X - P.Eye.X, S.Y - P.Eye.Y) < 900.0) Machines.push_back(Vec(S.X, S.Y, 0.0));
			}
		const Axes A(P);
		std::vector<uint8_t> Out(static_cast<size_t>(Wide * High), 0);
		for (int J = 0; J < High; ++J)
			for (int I = 0; I < Wide; ++I)
			{
				const double Sx = (I + 0.5) / Wide * 2.0 - 1.0, Sy = 1.0 - (J + 0.5) / High * 2.0;
				const Vec D = (A.Fwd + A.Right * (Sx * A.TanH) + A.Up * (Sy * A.TanV)).Unit();
				double Grey = 235.0 - 40.0 * std::max(0.0, D.Z);
				const double Pixel = 2.0 * A.TanV / High;
				for (double R = 0.3; R < 1500.0; R += std::clamp(R * std::max(0.007, Pixel * 1.2), 0.1, 7.0))
				{
					const Vec At = P.Eye + D * R;
					const double Z = G.World.Height(At.X, At.Y);
					if (At.Z <= Z)
					{
						const double Slope = G.World.Height(At.X + 1.0, At.Y) - Z, SlopeY = G.World.Height(At.X, At.Y + 1.0) - Z;
						const double Base = 120.0 - 160.0 * Slope + 90.0 * SlopeY + ((static_cast<int>(std::floor(At.X / 10.0)) + static_cast<int>(std::floor(At.Y / 10.0))) & 1 ? 9.0 : 0.0);
						Grey = Base + (200.0 - Base) * (1.0 - std::exp(-R / 900.0));
						break;
					}
					if (At.Z > Z + 35.0) continue;
					const int What = G.World.Solid(At, -1);
					if (What == 1) { Grey = 255.0; break; }
					if (What == 2)
					{
						bool bMachine = false;
						for (const Vec& M : Machines) bMachine = bMachine || (std::abs(M.X - At.X) < 7.0 && std::abs(M.Y - At.Y) < 7.0 && At.Z < Z + 3.6);
						const double Base = bMachine ? 15.0 : 62.0 + 10.0 * (At.Z - Z) / 6.0;
						Grey = Base + (190.0 - Base) * (1.0 - std::exp(-R / 1400.0));
						break;
					}
				}
				Out[static_cast<size_t>(J * Wide + I)] = static_cast<uint8_t>(std::clamp(Grey, 0.0, 255.0));
			}
		if (std::FILE* F = std::fopen(Path.c_str(), "wb"))
		{
			std::fprintf(F, "P5\n%d %d\n255\n", Wide, High);
			std::fwrite(Out.data(), 1, Out.size(), F);
			std::fclose(F);
		}
	}
}
