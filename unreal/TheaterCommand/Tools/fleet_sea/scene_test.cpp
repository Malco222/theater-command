// The real water's scene, from the sea battle's own code: ASeaBattle::LayRealSea and LightRealSea (and, for the flat sea's
// torn foam, row "seafoam", GatherWakes and LayFoam, and the oil on it, row "seaoil", LayOil), cut out of Battle/SeaBattle.cpp as it stands (scene_cut.py), play over a recorded battle at 30 frames a second, and what they hand
// to the water is held to its rules: every ship making way has her wake, its points in the order of time and joined to her
// stern; nothing is handed over that is not a number, or lies off the sea; the oil and the fires stand where the battle has
// them. The torn foam's sheet is laid from every other of those moments, by the game's LayFoam: its every point a number on
// the board, its shares shares, no triangle of a wake folded over. So is the oil's: behind each holed ship making way, over each slick, nowhere without either,
// steady from one picture to the next, and foam only ever thinner in it. With a time and a place to look from, that moment is written out for look.cpp ("scene=FILE") to draw.
// With hull=1 the ships are carried by waves (row "hullsea", Battle/HullSeaRide) and the water at their sides goes into the wakes
// too: every rule above holds for that as well.
// Usage: scene_test recording.json [hull=1 out=FILE at=SECONDS ship=N away=METRES round=DEGREES up=METRES lens=DEGREES fire=1]
//        (from=SECONDS: nothing is laid before that moment, for a second look at one that failed)
#include "marks_shim.h"

#include "../fx_lamps/fx_lamps_recipe.h"
#include "Battle/FleetSeaCore.h"
#include "Battle/FleetWake.h"
#include "Battle/HullSeaRide.h"
#include "Battle/SeaFeed.h"
#include "Battle/SeaFoam.h"
#include "Battle/SeaMarksPool.h"
#include "Battle/SeaOil.h"
#include "Battle/SeaShow.h"
#include "Battle/SeaSplashRows.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>

namespace SeaParts
{
#include "marks_parts.inc"
}

struct FSeaBattleState
{
	explicit FSeaBattleState(uint64 Seed) : Show(Seed) {}
	SeaShow::Show Show;
	double BattleT = 0.0, EndT = 0.0;
};

/** The engine's side of the water (Battle/FleetSea.h), as much of it as the two functions use. */
class FFleetSeaSheet
{
public:
	using FFire = FleetSea::Fire;
	/** (the flat sea's marks ask, ASeaBattle::DrawMarks: here it is never in their place) */
	bool IsShown() const { return false; }
	FleetWake::Scene& Scene() { return Laying; }
	void SetFires(const TArray<FFire>& Given) { Fires = Given; }
	using FHull = FleetSea::Hull;
	void SetHulls(const TArray<FHull>& Given) { Hulls = Given; }
	FleetWake::Scene Laying;
	TArray<FFire> Fires;
	TArray<FHull> Hulls;
};

/** The stage (Battle/AirStage.h), as the fires ask it: here every ship but a submarine burns on the water as she goes down
 * (the stage keeps eight), and Hurt burns on her deck. */
class AAirStage
{
public:
	bool OilBurns(int32 Id) const { return Burning.count(Id) > 0; }
	int32 FiresOn(int32 Id, double) const { return Id == Hurt ? 3 : 0; }
	/** (no ship burns from bow to stern here: row "seastruck" has a test of its own, Tools/sea_fire) */
	bool BurnsWhole(int32) const { return false; }
	/** (nor does her oil burn beside her: that is the row "seaepic", and Tools/sea_director's) */
	bool OilBeside(int32, FVector&) const { return false; }
	/** (nor does the sea close white over her: the row "sinkfoam", Tools/hull_sea/closing_test) */
	void TellClosing(FleetWake::Scene& Out) const { Out.Closings.clear(); }
	bool ClosesOver(int32) const { return false; }
	FVector TowardSun() const { return FVector(0.62, 0.35, 0.70); }
	std::map<int32, bool> Burning;
	int32 Hurt = -1;
};

/** The effects kit (Effects/BattleEffects.h), as the burning oil asks it where its flames stand: an oval turned by its
 * number, told only from the third time it is asked on (as while the kit is still drawing). And the foam that shells leave in
 * the sea, told by the kit itself (Effects/TheaterFxCore) out of the game's recipe. */
class FBattleEffects
{
public:
	struct FFoamLeft
	{
		FVector At = FVector::ZeroVector;
		double Born = 0.0, Reach = 0.0, Down = 0.0, Lasts = 0.0;
		bool bBoil = false;
	};
	bool Begin(const std::string& Folder)
	{
		for (const std::string& Name : { std::string("battle-fx.json"), std::string(SeaSplashRows::SplashesFile) })
		{
			std::ifstream File(Folder + Name);
			std::stringstream Text;
			Text << File.rdbuf();
			LandJson::Json Parsed;
			std::string Error;
			if (!LandJson::Parse(Text.str(), Parsed, Error)) return false;
			Book.Walk(Parsed, "");
		}
		Core.Setup(&Book, [](void*, double, double) { return 0.0; }, nullptr, 23);
		Core.SetFilm(true, true);
		Core.SetFilmWater(true);
		return true;
	}
	void SetSeaTakesFoam(bool bOn) { Core.SetSeaTakesFoam(bOn); }
	/** A shell in the sea, World in the game's units: its foam, and how far that reaches (0: none was told). */
	double Shell(double T, const FVector& World, const char* Row)
	{
		const size_t Had = Left.size();
		Core.Shell(T, TheaterFx::Vec(World.X / 100.0, World.Y / 100.0, 0.0), Row, "water");
		Core.TakeSeaFoam(Left);
		if (++Fell % 128 == 0) Core.Clear(); // (none of their columns is drawn here)
		return Left.size() > Had ? Left.back().Reach : 0.0;
	}
	bool TakeSeaFoam(TArray<FFoamLeft>& Into)
	{
		Into.Reset();
		for (const TheaterFx::Battle::SeaFoamLeft& Is : Left) Into.Add(FFoamLeft{ FVector(Is.At.X, Is.At.Y, Is.At.Z) * 100.0, Is.Born, Is.Reach, Is.Down, Is.Lasts, Is.bBoil });
		Left.clear();
		return Into.Num() > 0;
	}
	std::vector<TheaterFx::Battle::SeaFoamLeft> Left;
	int Fell = 0;
	TheaterFx::Battle Core;
	FxLamps::JsonRecipe Book;
	bool OilSlick(int32 Id, FVector2D& Long, FVector2D& Wide) const
	{
		if (++Asked[Id] < 3) return false;
		const double Way = 0.7 * Id;
		Long = FVector2D(35.0 * std::cos(Way), 35.0 * std::sin(Way));
		Wide = FVector2D(-14.0 * std::sin(Way), 14.0 * std::cos(Way));
		return true;
	}
	mutable std::map<int32, int> Asked;
};

/** The sea against the ships (Battle/HullSeaScene.h), as much of it as GatherWakes asks: the plain part, as it is in the game. */
class FHullSeaScene
{
public:
	HullSea::Riders Riders;
	void Tell(int32 Key, FleetWake::Ship& Her) const { Riders.Tell(Key, Her); }
};

class ASeaBattle
{
public:
#include "marks_structs.inc"

	TSharedPtr<FSeaBattleState> State;
	std::unique_ptr<FFleetSeaSheet> RealSea = std::make_unique<FFleetSeaSheet>();
	std::unique_ptr<FHullSeaScene> ShipsSea;
	double UnitsPerMetre = 100.0, WakeStrength = 1.0, RealT = 0.0;
	TMap<int32, double> DrawnLong, DrawnRake;
	TMap<int32, FBreakUp> Breaks;
	TMap<int32, TArray<FWakePoint>> Wakes;
	TMap<int32, FTrackLine> Tracks;
	TMap<int32, FSeaFire> SeaFires;
	static constexpr int32 StageOil = 238000;
	AAirStage* Stage = nullptr;
	std::unique_ptr<FBattleEffects> Effects = std::make_unique<FBattleEffects>();
	TSet<int32> MenJumping;
	TMap<int32, double> MenLanded;
	TMap<int32, FVector> MenAside;
	FVector EyeAt = FVector::ZeroVector;
	/** Which way the eye looks, as its lamp points (FRotator's, as much of it as LayFoam asks). */
	struct FFacing
	{
		FVector Ahead = FVector(1.0, 0.0, 0.0);
		FVector Vector() const { return Ahead; }
	};
	FFacing EyeFacing;
	double EyeLens = 50.0;

	void LayWakes();
	void SeeMenLand();
	bool bFieldDay = false;
	FVector DayKeyWay() const { return FVector(0.62, 0.35, 0.70); }
	FleetWake::Scene FoamScene;
	SeaFoam::Sheet FoamSheet;
	bool bSeaOil = false;
	SeaOil::Sheet OilNet;
	SeaOil::Trails OilTrails;
	SeaMarksPool::Shape OilShape;
	UProceduralMeshComponent* OilSheet = nullptr;
	UMaterialInterface* OilInk = nullptr;
	/** What the oil's mesh was handed last (PoolMarks sends it to the engine). */
	TArray<FVector> OilPlaces;
	TArray<FColor> OilColours;
	TArray<int32> OilCorners;
	void PoolMarks(SeaMarksPool::Shape&, UProceduralMeshComponent*, const TArray<FVector>& V, const TArray<int32>& T, const TArray<FVector>& N, const TArray<FVector2D>&, const TArray<FColor>& C, UMaterialInterface*)
	{
		OilPlaces = V;
		OilCorners = T;
		OilColours = C;
		bOilStrip = N.Num() == V.Num() && C.Num() == V.Num();
	}
	bool bOilStrip = true;

	SeaOil::Wind OilWind() const;
	void LayOil();
	void GatherWakes(FleetWake::Scene& Into);
	void LayFoam(TArray<FVector>& V, TArray<FVector>& N, TArray<FVector2D>& U, TArray<FColor>& C, TArray<int32>& T);
#ifdef LEAN_FOAM_TEST
#include "lean_foam_members.h" // (Tools/lean_foam builds this file's battle with the foam's lean way too, tc.Speed.LeanFoam)
	const TArray<FVector2D>* AsidesTold() const { return nullptr; } // (it looks at what the mesh itself was sent)
#else
	/** (the foam the lean way, tc.Speed.LeanFoam: never here, Tools/lean_foam plays it) */
	bool LayFoamLean(const SeaFoam::Look&) { return false; }
	/** (USeaFoamMesh, as far as LayFoam asks it: how far aside of itself each point's foam lies) */
	struct FFoamMesh
	{
		TArray<FVector2D> Asides;
		void Spread(TArray<FVector2D>&& In) { Asides = In; }
	} FoamHere;
	FFoamMesh* Foam = &FoamHere;
	const TArray<FVector2D>* AsidesTold() const { return &FoamHere.Asides; }
#endif
	std::vector<FleetWake::Scar> SeaScars;
	int32 SeaScarsTold = 0;
	static constexpr size_t MostSeaScars = 256;
	static constexpr double LeastSeaScar = 1.5;
	void TakeSeaScars(bool bPaints);
	void LayRealSea();
	void LightRealSea();
	FVector World(double X, double Y, double Z) const;
	FVector BoardOf(const FVector& WorldAt) const;
};

#include "marks_bodies.inc"

namespace
{
	int Checks = 0, Failed = 0;
	void Check(const char* What, bool bOk, const std::string& Got)
	{
		++Checks;
		Failed += bOk ? 0 : 1;
		std::printf("  %s  %s: %s\n", bOk ? "ok  " : "FAIL", What, Got.c_str());
	}
	/** A rule every frame is held to: how often it broke, and where first. */
	struct Rule
	{
		const char* What;
		explicit Rule(const char* Said) : What(Said) {}
		long long Held = 0, Broke = 0;
		std::string First;
		void Ask(bool bOk, double T, int Key)
		{
			++Held;
			if (!bOk && Broke++ == 0) First = "at " + std::to_string(T) + " s, " + std::to_string(Key);
		}
	};
	bool Fine(std::initializer_list<double> All)
	{
		for (const double V : All)
		{
			if (!std::isfinite(V)) return false;
		}
		return true;
	}

	/** Single ships under way in today's sea, at several speeds, seen from off the bow and from beside (the Mac's pictures of 24 to 25
	 * December 2026 showed the bow wave as one solid white strip, cut off square ahead of the ship, with her dark side under it). */
	void BowWaves(Rule& Begins, Rule& Broken, Rule& Clad)
	{
		struct Kind { double Long, Beam, Rake; };
		int Key = 0;
		double White = 0.0, Solid = 0.0;
		for (const Kind& Of : { Kind{ 215.0, 30.0, 6.0 }, Kind{ 114.0, 11.0, 4.5 }, Kind{ 204.0, 20.7, 11.0 }, Kind{ 134.0, 17.4, 1.6 }, Kind{ 263.0, 38.9, -1.0 } })
		{
			for (const double Speed : { 7.0, 10.0, 13.0, 16.0 })
			{
				for (const double Off : { 0.5, 1.4 })
				{
					FleetWake::Scene Sea;
					Sea.Now = 100.0;
					FleetWake::Ship& Her = Sea.Ships.emplace_back();
					Her.Key = ++Key;
					Her.Long = Of.Long;
					Her.Beam = Of.Beam;
					Her.Rake = Of.Rake;
					Her.Speed = Speed;
					Her.Made = 1.0;
					for (double S = 900.0; S >= 0.0; S -= 15.0) Her.Path.push_back({ 0.0, -0.48 * Of.Long - S, 100.0 - S / Speed, 2000.0 - S, 1.0, Speed });
					SeaFoam::Look By;
					By.EyeX = 200.0 * std::sin(Off);
					By.EyeY = 0.5 * Of.Long + 200.0 * std::cos(Off);
					By.EyeZ = 12.0;
					By.WayX = -std::sin(Off);
					By.WayY = -std::cos(Off);
					SeaFoam::Sheet Foam;
					SeaFoam::Lay(Sea, By, Foam);
					const double Stem = 0.5 * Of.Long - FleetWake::StemAft(Her);
					double Face = 0.0, Bare = 0.0;
					for (size_t K = 0; K + 2 < Foam.Index.size(); K += 3)
					{
						const SeaFoam::Point &A = Foam.Points[static_cast<size_t>(Foam.Index[K])], &B = Foam.Points[static_cast<size_t>(Foam.Index[K + 1])], &C = Foam.Points[static_cast<size_t>(Foam.Index[K + 2])];
						const double X = (A.X + B.X + C.X) / 3.0, Y = (A.Y + B.Y + C.Y) / 3.0, Fresh = (A.Fresh + B.Fresh + C.Fresh) / 3.0, Old = (A.Old + B.Old + C.Old) / 3.0;
						const double Size = 0.5 * std::fabs((B.X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (B.Y - A.Y)), Aft = Stem - Y;
						Begins.Ask(Y < Stem + 1.0 || std::max(Fresh, Old) < 0.02, Speed, Key);
						if (Speed > 9.0 && X > 0.0 && Aft > 0.10 * Of.Long && Aft < 0.40 * Of.Long)
						{
							White += Fresh > 0.30 ? Size : 0.0;
							Solid += Fresh > 0.80 ? Size : 0.0;
						}
						// (the wave's outer side: what falls outward, as much of it as stands up in the picture)
						const double High = std::max({ A.Z, B.Z, C.Z }) - std::min({ A.Z, B.Z, C.Z });
						const SeaFoam::Point& Top = A.Z >= B.Z && A.Z >= C.Z ? A : B.Z >= C.Z ? B : C;
						if (X > FleetWake::BowCrest(Of.Long, Of.Beam, Aft) - 0.1 && X > Top.X + 0.05 && Aft > 0.02 * Of.Long && Aft < 0.12 * Of.Long && High > 0.15)
						{
							Face += High;
							Bare += std::max(Fresh, Old) < 0.30 ? High : 0.0;
						}
					}
					Clad.Ask(Speed < 9.0 || (Face > 0.0 && Bare < 0.15 * Face), Speed, Key);
				}
			}
		}
		Broken.Ask(White > 100.0 && Solid < 0.10 * White, 0.0, static_cast<int>(1000.0 * Solid / std::max(White, 1.0)));
	}

	/** The wakes as the game draws them, the long part astern from pictures kept for up to half a second (FleetWake::Rota),
	 * beside the same picture drawn whole: a second and a half of the battle every 22, from an eye that glides past a ship and turns
	 * after her. What the two differ by, and what each of them changes by from one picture to the next. */
	struct Keeping
	{
		FleetWake::Window Whole{ 512 }, Over{ 512 }, WholeWas{ 512 }, OverWas{ 512 };
		std::unique_ptr<FleetWake::Rota> Turns;
		std::shared_ptr<FleetWake::Rota::Job> Job;
		int Key = 0, Late = 0, Run = 0;
		double Until = -1.0e9, Began = 0.0, Away = 300.0, High = 30.0, Glide = 20.0;
		long long Pictures = 0, Shared = 0, Drawn = 0, Points = 0, OffUp = 0, OffMarks = 0, WholeSteps = 0, OverSteps = 0, Stepped = 0;
		double MostUp = 0.0, SumUp = 0.0, TookWhole = 0.0, TookOver = 0.0, TookKept = 0.0;
		std::string Worst, Where;
		long long Climbs = 0, Cliffs = 0;
		double Highest = 0.0;

		/** Under a ship's hull, where nobody sees the sea (a cell and a half at the most outside it). */
		bool Within(const FleetWake::Ship& Her, double X, double Y) const
		{
			const double Dx = X - Her.X, Dy = Y - Her.Y, Aft = 0.5 * Her.Long - FleetWake::StemAft(Her) - (Dx * Her.AheadX + Dy * Her.AheadY), Side = std::fabs(Dx * Her.AheadY - Dy * Her.AheadX), Cell = 1.5 * Whole.Size() / 512.0;
			return Aft > 0.0 && Aft < Her.Long && Side < FleetWake::HullHalf(Her.Long, Her.Beam, Aft) - 1.2 + Cell;
		}
		static float Half(uint16_t H)
		{
			const int E = (H >> 10) & 31, M = H & 1023;
			const float V = E ? std::ldexp(1.0f + static_cast<float>(M) / 1024.0f, E - 15) : std::ldexp(static_cast<float>(M) / 1024.0f, -14);
			return (H & 0x8000) ? -V : V;
		}
		void Begin(const FleetWake::Ship& About, double T)
		{
			static constexpr double Aways[4] = { 160.0, 420.0, 900.0, 260.0 }, Highs[4] = { 14.0, 60.0, 300.0, 120.0 }, Glides[4] = { 25.0, -40.0, 90.0, 0.0 };
			const int K = Run++ % 4;
			Key = About.Key;
			Away = Aways[K];
			High = Highs[K];
			Glide = Glides[K];
			Began = T;
			Until = T + 1.6;
			Turns = std::make_unique<FleetWake::Rota>(512);
			Job.reset();
		}
		void Take(const FleetWake::Scene& Of, double T)
		{
			using Clock = std::chrono::steady_clock;
			auto Ms = [](Clock::time_point From) { return std::chrono::duration<double, std::milli>(Clock::now() - From).count(); };
			const FleetWake::Ship* About = nullptr;
			for (const FleetWake::Ship& One : Of.Ships) About = One.Key == Key ? &One : About;
			if (!About || T > Until) return;
			const double On = T - Began, Round = 0.9 + 0.7 * Run + 0.12 * On;
			const double EyeX = About->X + Away * std::cos(Round) + Glide * On, EyeY = About->Y + Away * std::sin(Round), Off = std::hypot(About->X - EyeX, About->Y - EyeY);
			const double Facing = std::atan2(About->Y - EyeY, About->X - EyeX), Pitch = -std::atan2(High - 6.0, Off), Lens = 0.35;
			FleetSea::Window Wins[2];
			FleetSea::WindowsFor(EyeX, EyeY, High, Facing, Pitch, Lens, Off, Wins);
			const FleetSea::Window& W = Wins[0];
			// (a kept picture comes back two pictures after it was asked for, as from a busy machine)
			if (Job && ++Late >= 2)
			{
				Turns->Done(Job);
				Job.reset();
			}
			if (!Job)
			{
				Late = 0;
				Job = Turns->Next(T, 1.0, W.X, W.Y, W.Size, Glide, 0.0, Of);
				if (Job)
				{
					const auto Start = Clock::now();
					Job->Draw();
					TookKept += Ms(Start);
					Drawn += Job->Into[1] ? 2 : 1;
				}
			}
			++Pictures;
			auto Start = Clock::now();
			Whole.Draw(Of, W.X, W.Y, W.Size);
			const double Took = Ms(Start);
			// (far from the ships the sea has no cliffs: from one point to the next it climbs no more than a wave does)
			for (int Iy = 0; Iy + 1 < 512; ++Iy)
			{
				for (int Ix = 0; Ix + 1 < 512; ++Ix)
				{
					const size_t I = static_cast<size_t>(Iy) * 512 + static_cast<size_t>(Ix);
					const float A = Half(Whole.Shapes()[4 * I + 2]);
					const double Step = std::max(std::fabs(A - Half(Whole.Shapes()[4 * I + 6])), std::fabs(A - Half(Whole.Shapes()[4 * (I + 512) + 2])));
					++Climbs;
					if (Step < 0.12 + 0.2 * W.Size / 512.0) continue;
					const double X = Whole.MiddleX() + ((Ix + 0.5) / 512.0 - 0.5) * W.Size, Y = Whole.MiddleY() + ((Iy + 0.5) / 512.0 - 0.5) * W.Size;
					bool bNear = false;
					for (const FleetWake::Ship& One : Of.Ships) bNear = bNear || (One.bUnderWay && std::hypot(One.X - X, One.Y - Y) < 1.2 * One.Long + 60.0) || Within(One, X, Y);
					Cliffs += bNear ? 0 : 1;
					if (!bNear && Step > Highest)
					{
						Highest = Step;
						Where = "at " + std::to_string(T) + " s, by ship " + std::to_string(Key) + ", point " + std::to_string(Ix) + " " + std::to_string(Iy) + " of " + std::to_string(W.Size) + " m";
					}
				}
			}
			const FleetWake::Rota::Pair Pair = Turns->For(T, W.X, W.Y, W.Size);
			const bool bBefore = WholeWas.Any() && std::fabs(WholeWas.Size() - W.Size) < 1e-9 && On > 0.01;
			if (Pair.Any())
			{
				Start = Clock::now();
				const FleetWake::Parting By = Pair.Shared();
				FleetWake::Window::Strip All;
				Over.Begin(W.X, W.Y, W.Size);
				Over.Lay(Of, 0, Over.Side(), All, &By);
				Over.LayKept(*Pair.First, *Pair.Second, Pair.Share, All);
				Over.Finish(&All, 1);
				TookOver += Ms(Start);
				TookWhole += Took;
				++Shared;
				for (size_t I = 0; I < 512u * 512u; ++I)
				{
					const float A = Half(Whole.Shapes()[4 * I + 2]), B = Half(Over.Shapes()[4 * I + 2]);
					int Mark = 0;
					for (size_t C = 0; C < 4; ++C) Mark = std::max(Mark, std::abs(static_cast<int>(Whole.Marks()[4 * I + C]) - static_cast<int>(Over.Marks()[4 * I + C])));
					if (A == 0.0f && B == 0.0f && Mark == 0) continue;
					const double Up = std::fabs(A - B);
					++Points;
					SumUp += Up;
					OffUp += Up > 0.05 ? 1 : 0;
					OffMarks += Mark > 25 ? 1 : 0;
					if (Up > MostUp)
					{
						MostUp = Up;
						Worst = "at " + std::to_string(T) + " s, by ship " + std::to_string(Key) + ", point " + std::to_string(I % 512) + " " + std::to_string(I / 512) + " of " + std::to_string(W.Size) + " m, " + std::to_string(A) + " and " + std::to_string(B);
					}
				}
			}
			else
			{
				Over.Draw(Of, W.X, W.Y, W.Size);
			}
			// (what jumps from one picture to the next, at the same places of the sea)
			if (bBefore && OverWas.Any() && std::fabs(OverWas.Size() - W.Size) < 1e-9)
			{
				for (int K = 0; K < 160 * 160; ++K)
				{
					const double X = Whole.MiddleX() + ((K % 160) / 160.0 - 0.5) * W.Size * 0.9, Y = Whole.MiddleY() + ((K / 160) / 160.0 - 0.5) * W.Size * 0.9;
					const double A = Whole.UpAt(X, Y), B = WholeWas.UpAt(X, Y), C = Over.UpAt(X, Y), D = OverWas.UpAt(X, Y);
					if (A == 0.0 || B == 0.0 || C == 0.0 || D == 0.0) continue;
					bool bNear = false;
					for (const FleetWake::Ship& One : Of.Ships) bNear = bNear || (One.bUnderWay && std::hypot(One.X - X, One.Y - Y) < 1.2 * One.Long + 60.0) || Within(One, X, Y);
					if (bNear) continue; // (by a ship the water does move)
					++Stepped;
					WholeSteps += std::fabs(A - B) > 0.1 ? 1 : 0;
					OverSteps += std::fabs(C - D) > 0.1 ? 1 : 0;
				}
			}
			std::swap(Whole, WholeWas);
			std::swap(Over, OverWas);
		}
	};

	void WriteOut(const std::string& Path, ASeaBattle& G, const SeaFeed::Recording& Rec, const SeaShow::Vec& Eye, double Lens, const SeaShow::Vec& At)
	{
		std::ofstream F(Path);
		F.precision(12);
		const FleetWake::Scene& S = G.RealSea->Laying;
		const SeaShow::Vec Blow = G.State->Show.Wind();
		const double Dx = At.X - Eye.X, Dy = At.Y - Eye.Y, Off = std::hypot(Dx, Dy);
		F << "now " << S.Now << "\nwind " << G.State->Show.WindSpeed() << ' ' << std::atan2(Blow.Y, Blow.X) << '\n';
		F << "eye " << Eye.X << ' ' << Eye.Y << ' ' << Eye.Z << ' ' << std::atan2(Dy, Dx) << ' ' << std::atan2(At.Z - Eye.Z, Off) << ' ' << Lens << ' ' << Off << '\n';
		for (const FleetWake::Ship& Ship : S.Ships)
		{
			F << "ship " << Ship.Key << ' ' << Ship.X << ' ' << Ship.Y << ' ' << Ship.AheadX << ' ' << Ship.AheadY << ' ' << Ship.Long << ' ' << Ship.Beam << ' ' << Ship.Speed << ' ' << Ship.Made << ' ' << Ship.bUnderWay << ' ' << Ship.Path.size();
			for (const FleetWake::Step& P : Ship.Path) F << ' ' << P.X << ' ' << P.Y << ' ' << P.T << ' ' << P.Along << ' ' << P.Made << ' ' << P.Speed;
			F << '\n';
		}
		for (const FleetWake::Track& T : S.Tracks) F << "track " << T.HeadX << ' ' << T.HeadY << ' ' << T.WayX << ' ' << T.WayY << ' ' << T.Run << ' ' << T.Strong << ' ' << T.Along << '\n';
		for (const FleetWake::Patch& P : S.Patches) F << "patch " << P.X << ' ' << P.Y << ' ' << P.WayX << ' ' << P.WayY << ' ' << P.A << ' ' << P.B << ' ' << P.Fresh << ' ' << P.Old << ' ' << P.Smooth << ' ' << P.Oil << ' ' << P.Up << ' ' << P.Hollow << ' ' << P.Ragged << ' ' << P.Seed << '\n';
		for (const FleetWake::Scar& P : S.Scars) F << "scar " << P.X << ' ' << P.Y << ' ' << P.T << ' ' << P.Reach << ' ' << P.Down << ' ' << P.Lasts << ' ' << P.bBoil << ' ' << P.Seed << '\n';
		for (const FleetWake::OilPoint& P : S.Oil.Points) F << "oilat " << P.X << ' ' << P.Y << ' ' << P.Thick << ' ' << P.Thin << ' ' << P.Old << '\n';
		for (size_t K = 0; K + 2 < S.Oil.Index.size(); K += 3) F << "oilof " << S.Oil.Index[K] << ' ' << S.Oil.Index[K + 1] << ' ' << S.Oil.Index[K + 2] << '\n';
		for (const FFleetSeaSheet::FFire& One : G.RealSea->Fires) F << "fire " << One.X << ' ' << One.Y << ' ' << One.High << ' ' << One.Ax << ' ' << One.Ay << ' ' << One.Bx << ' ' << One.By << ' ' << One.Bright << '\n';
		for (const SeaShow::ShipOut& Ship : G.State->Show.Ships())
		{
			if (Ship.bShown && Ship.Dived < 3.0) F << "hull " << Ship.At.X << ' ' << Ship.At.Y << ' ' << Ship.At.Z + Ship.Heave << ' ' << Ship.Heading << ' ' << Ship.Heel << ' ' << Ship.Pitch << ' ' << Ship.Long << ' ' << Ship.Class << ' ' << (Ship.Nation.empty() ? "-" : Ship.Nation) << '\n';
		}
		(void)Rec;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::printf("scene_test recording.json [out=FILE at=SECONDS ship=N away= round= up= lens= hurt=N fire=K list=1 from=SECONDS]\n");
		return 2;
	}
	std::map<std::string, std::string> Ask;
	for (int K = 2; K < Argc; ++K)
	{
		const std::string Word = Argv[K];
		Ask[Word.substr(0, Word.find('='))] = Word.substr(Word.find('=') + 1);
	}
	auto Num = [&Ask](const char* Name, double Else) { const auto It = Ask.find(Name); return It == Ask.end() ? Else : std::atof(It->second.c_str()); };
	std::ifstream In(Argv[1], std::ios::binary);
	std::stringstream Text;
	Text << In.rdbuf();
	SeaFeed::Recording Rec;
	std::string Error;
	if (!SeaFeed::ReadRecording(Text.str(), Rec, Error) || Rec.Views.empty())
	{
		std::printf("cannot read %s: %s\n", Argv[1], Error.c_str());
		return 1;
	}
	std::printf("%s\n", Argv[1]);
	ASeaBattle G;
	G.State = std::make_shared<FSeaBattleState>(Rec.Seed ? Rec.Seed : 239);
	AAirStage Stage;
	Stage.Hurt = static_cast<int32>(Num("hurt", -1.0));
	G.Stage = &Stage;
	// (the recipe lies beside the battles: Content/Data/SeaBattles, Content/Effects; the stand-ins lie in Tools/sea_show/stand-ins)
	const std::string Battles = std::string(Argv[1]).substr(0, std::string(Argv[1]).find_last_of('/') + 1);
	if (!G.Effects->Begin(Battles + "../../Effects/") && !G.Effects->Begin(Battles + "../../../Content/Effects/"))
	{
		std::printf("cannot read the effects kit's recipe\n");
		return 1;
	}
	G.State->EndT = Rec.Views.back().Head.T;
	SeaShow::Show& Show = G.State->Show;
	Show.SetField(Rec.Board);
	Show.SetMine(SeaFeed::SideOf(Rec.Views.front().Head.Me));
	size_t Taken = 0;
	auto TakeNext = [&]()
	{
		const SeaFeed::Frame& F = Rec.Views[Taken++];
		Show.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact);
	};
	TakeNext();
	if (Num("hull", 0.0) > 0.0)
	{
		G.ShipsSea = std::make_unique<FHullSeaScene>();
		G.ShipsSea->Riders.Begin(std::max(Show.WindSpeed(), 0.5), std::atan2(Show.Wind().Y, Show.Wind().X), Rec.Seed ? Rec.Seed : 239, nullptr);
		Show.SetRider(&G.ShipsSea->Riders);
	}
	const double BeginT = Rec.Views.front().Head.T, EndT = Ask.count("at") ? Num("at", 0.0) : Rec.Views.back().Head.T;
	const int Frames = static_cast<int>(std::floor((EndT - BeginT) * 30.0)) + 1;

	Rule Numbers{ "every number handed to the water is one" }, OnBoard{ "nothing lies further off than the sea is broad" }, Unit{ "every way is of length 1" }, Order{ "a wake's points run on in time, and on along her path" },
		Joined{ "a ship making way has her wake up to her stern" }, WayMade{ "every ship shown making way is there, once" }, Oiled{ "the oil in the water is the net that the flat sea has, point for point" }, OilDrawn{ "drawn, the oil lies where its net has it, and as thick" }, Shares{ "every share lies from 0 to 1" }, Drawn{ "drawn, the water stands nowhere higher or deeper than eight metres, and is a number everywhere" },
		FoamPoints{ "torn foam: every point a number, on the board, near the sea's level, its shares and its light within their bounds" }, FoamCorners{ "torn foam: every triangle's corners among this frame's points" }, FoamFlat{ "torn foam: no wake folded over itself where its foam shows (the folded part under a thousandth of all the foam)" }, FoamEach{ "torn foam: nor any one ship's, seen near (under three thousandths of hers, or of her deck where she has less foam than that)" },
		FoamRuled{ "torn foam: the white beside a ship among waves ends nowhere abaft her bows in a line along her (in a twentieth of her rows at the most)" },
		FoamStrip{ "torn foam: a point on the mesh for each of the sheet's, laid after what was there" },
		OilPoints{ "oil: every point a number, on the board, its shares within 0 and 1" }, OilCornered{ "oil: every triangle's corners among this frame's points, and a point on the mesh for each of the net's" },
		OilNone{ "oil: none where no ship is holed and none went down" }, OilBehind{ "oil: at the stern of every ship holed ten seconds ago and making way" }, OilLies{ "oil: over the middle of every slick" },
		BowBegins{ "torn foam: none of a ship's lies ahead of where her stem meets the water" }, BowBroken{ "torn foam: a bow wave is no solid strip from a tenth of her length on (under a tenth of its white is)" }, BowClad{ "torn foam: its outer side is foam from the crest down (under a sixth of it bare)" },
		Scarred{ "a shell that falls in the sea leaves its foam there, from that moment on" }, ScarsWhole{ "every such foam is a number, on the board, once, and gone when its time is up" }, ScarsFew{ "never more of them than the sea is given room for" },
		OilSteady{ "oil: no place of a trail goes from bare to black between two pictures" }, OilThins{ "oil: the torn foam lies where it did without it, and is nowhere thicker" };
	BowWaves(BowBegins, BowBroken, BowClad);
	size_t MostScars = 0;
	long long SidesTold = 0;
	long long ShellsFell = 0;
	std::map<int32, double> Churned;
	std::unique_ptr<FleetWake::Scene> ScarsMost; // (the moment with the most of them, to be drawn at the end)
	size_t MostOil = 0;
	double OilTook = 0.0, OilLongest = 0.0, OilFoldedMost = 0.0;
	long long OilLaid = 0, OilHeld = 0, FoamOvers = 0;
	double FoamOverOil = 0.0;
	size_t MostLeaks = 0;
	std::vector<std::array<double, 3>> OilWas; // (places of the trails, and how thick oil lay there at the last picture)
	double OilWasT = -1.0;
	size_t MostFoam = 0, MostCorners = 0, SumFoam = 0;
	double FoamTook = 0.0, FoamLongest = 0.0, FoldedMost = 0.0, FoldedEach = 0.0;
	long long FoamLaid = 0;
	SeaFoam::Sheet Alone, Rows;
	// (of all the foam a sheet shows, how much lies on triangles that are turned over; Least: square metres it is held to at the least)
	auto FoldOf = [](const SeaFoam::Sheet& Of, double Least)
	{
		double Over = 0.0, All = 0.0;
		for (size_t K = 0; K + 2 < Of.Index.size(); K += 3)
		{
			const SeaFoam::Point &A = Of.Points[static_cast<size_t>(Of.Index[K])], &B = Of.Points[static_cast<size_t>(Of.Index[K + 1])], &C = Of.Points[static_cast<size_t>(Of.Index[K + 2])];
			const double Area = 0.5 * ((B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X)), Shows = (A.Fresh + A.Old + A.Water + B.Fresh + B.Old + B.Water + C.Fresh + C.Old + C.Water) / 3.0;
			(Area < 0.0 ? Over : All) += std::fabs(Area) * Shows;
		}
		return std::min(Over, All) / std::max(Over + All, Least);
	};
	FleetWake::Window NearPane(512), BroadPane(512);
	double DrawAt = -1.0e9;
	size_t Drew = 0;
	Keeping Kept;
	size_t MostShips = 0, MostTracks = 0, MostPatches = 0, MostSteps = 0;
	int32 MostFires = 0, MostHulls = 0;
	double Took = 0.0, Longest = 0.0;
	long long Laid = 0;
	SeaShow::Vec Eye(0.0, -3000.0, 900.0);
	for (int Fr = 0; Fr < Frames; ++Fr)
	{
		const double T = BeginT + Fr / 30.0;
		while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
		// (the eye goes from ship to ship, a minute at each, close over the water, so that the men's rings are asked for too)
		if (!Show.Ships().empty())
		{
			const SeaShow::ShipOut& By = Show.Ships()[static_cast<size_t>(T / 60.0) % Show.Ships().size()];
			Eye = SeaShow::Vec(By.At.X + 180.0, By.At.Y + 60.0, 20.0);
		}
		G.EyeAt = G.World(Eye.X, Eye.Y, Eye.Z);
		{
			const FVector Ahead = G.World(Eye.X - 180.0, Eye.Y - 60.0, Eye.Z - 14.0) - G.EyeAt;
			G.EyeFacing.Ahead = Ahead * (1.0 / std::sqrt(Ahead.X * Ahead.X + Ahead.Y * Ahead.Y + Ahead.Z * Ahead.Z));
		}
		Show.Eye = Eye;
		if (G.ShipsSea)
		{
			G.ShipsSea->Riders.Step(T, Eye.X, Eye.Y, -1);
		}
		Show.Advance(T);
		G.State->BattleT = T;
		G.RealT = T;
		G.LayWakes();
		for (const SeaShow::Fx& E : Show.Effects)
		{
			// (PlayEffects' own lines, as Tools/sea_waves/marks_pool_test.cpp pins them)
			if (E.Kind == SeaShow::FxKind::TrackStart)
			{
				ASeaBattle::FTrackLine& Line = G.Tracks.FindOrAdd(E.Key);
				Line.From = Line.Head = FVector2D(E.At.X, E.At.Y);
				Line.StopT = -1.0;
			}
			else if (E.Kind == SeaShow::FxKind::TrackMove || E.Kind == SeaShow::FxKind::TrackStop)
			{
				if (ASeaBattle::FTrackLine* Line = G.Tracks.Find(E.Key))
				{
					Line->Head = FVector2D(E.At.X, E.At.Y);
					if (E.Kind == SeaShow::FxKind::TrackStop) Line->StopT = T;
				}
			}
			else if (E.Kind == SeaShow::FxKind::OilFire && E.What != "sunk")
			{
				G.SeaFires.Add(SeaParts::OilIds + E.Key, ASeaBattle::FSeaFire{ FVector2D(E.At.X, E.At.Y), E.Size, T - E.Since, E.Until });
			}
			else if (E.Kind == SeaShow::FxKind::Splash || E.Kind == SeaShow::FxKind::NearMiss)
			{
				const char* const Row = E.Kind == SeaShow::FxKind::Splash ? SeaSplashRows::Shell(E.What, E.Size, true) : SeaSplashRows::NearMiss(E.What, true);
				ShellsFell += G.Effects->Shell(T, G.World(E.At.X, E.At.Y, 0.0), Row) >= ASeaBattle::LeastSeaScar ? 1 : 0;
			}
		}
		Show.Effects.clear(); // (each is played once, as ASeaBattle::PlayEffects does)
		// (and the water that heaves along a ship going down: AAirStage::MoveShip's churn, every five seconds or so)
		for (const SeaShow::ShipOut& Ship : Show.Ships())
		{
			if (Ship.Doing != SeaShow::Fate::Sinking || Ship.Class == "ss" || (Churned.count(Ship.Key) && T < Churned[Ship.Key] + 5.0) || Ship.Down > 0.8) continue;
			Churned[Ship.Key] = T;
			const FVector2D Bow = SeaParts::Ahead(Ship.Heading);
			for (int K = -1; K <= 1; ++K) ShellsFell += G.Effects->Shell(T, G.World(Ship.At.X + Bow.X * 0.3 * K * Ship.Long, Ship.At.Y + Bow.Y * 0.3 * K * Ship.Long, 0.0), "churn") >= ASeaBattle::LeastSeaScar ? 1 : 0;
		}
		{
			const int32 Before = G.SeaScarsTold;
			const std::vector<TheaterFx::Battle::SeaFoamLeft> Told = G.Effects->Left;
			G.TakeSeaScars(true);
			int32 Kept2 = 0;
			for (const TheaterFx::Battle::SeaFoamLeft& Is : Told)
			{
				if (Is.Reach < ASeaBattle::LeastSeaScar) continue;
				++Kept2;
				const FVector At = G.BoardOf(FVector(Is.At.X, Is.At.Y, 0.0) * 100.0);
				bool bThere = false;
				for (const FleetWake::Scar& Made : G.SeaScars) bThere = bThere || (std::hypot(Made.X - At.X, Made.Y - At.Y) < 0.01 && Made.T == Is.Born && Made.Reach == Is.Reach);
				Scarred.Ask(bThere && std::fabs(Is.Born - T) < 1.0, T, Before);
			}
			Scarred.Ask(G.SeaScarsTold == Before + Kept2, T, Before);
			ScarsFew.Ask(G.SeaScars.size() <= ASeaBattle::MostSeaScars, T, static_cast<int>(G.SeaScars.size()));
			int Last = -1;
			for (const FleetWake::Scar& Is : G.SeaScars)
			{
				ScarsWhole.Ask(Fine({ Is.X, Is.Y, Is.T, Is.Reach, Is.Down, Is.Lasts }) && std::fabs(Is.X) < 4.0 * Rec.Board.Size + 100000.0 && std::fabs(Is.Y) < 4.0 * Rec.Board.Size + 100000.0 && Is.Ends() > T && Is.Reach < 80.0 && Is.Down > 0.0 && Is.Lasts > 0.0 && Is.Seed > Last, T, Is.Seed);
				Last = Is.Seed;
			}
		}
		for (const SeaShow::ShipOut& Ship : Show.Ships())
		{
			if (Ship.Doing != SeaShow::Fate::Sinking || G.Breaks.Contains(Ship.Key) || Ship.How != "break") continue;
			ASeaBattle::FBreakUp& Made = G.Breaks.Add(Ship.Key);
			Made.At = FVector2D(Ship.At.X, Ship.At.Y);
			Made.T = T;
			Made.Heading = Ship.Heading;
			Made.Long = Ship.Long;
			Made.Beam = Ship.Beam;
		}
		for (const SeaShow::ShipOut& Ship : Show.Ships())
		{
			if (Ship.Doing == SeaShow::Fate::Sinking && Ship.Class != "ss" && Stage.Burning.size() < 8) Stage.Burning[Ship.Key] = true;
		}
		G.SeeMenLand();
		if ((Fr % 2 != 0 || T < Num("from", -1.0e9)) && Fr + 1 != Frames) continue;
		// (with the oil's row on, as the game is; the foam below is laid without it first)
		G.bSeaOil = true;
		const auto Began = std::chrono::steady_clock::now();
		G.LayRealSea();
		G.LightRealSea();
		if (G.ShipsSea)
		{
			for (const FleetWake::Ship& Ship : G.RealSea->Laying.Ships) SidesTold += Ship.Wash.empty() ? 0 : 1;
		}
		const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
		Took += Ms;
		Longest = std::max(Longest, Ms);
		++Laid;
		G.bSeaOil = false;

		{
			TArray<FVector> FV, FN;
			TArray<FVector2D> FU;
			TArray<FColor> FC;
			TArray<int32> FT;
			FV.Add(FVector::ZeroVector);
			FN.Add(FVector::ZeroVector);
			FU.Add(FVector2D(0.0, 0.0));
			FC.Add(FColor(0, 0, 0, 0));
			const auto Start = std::chrono::steady_clock::now();
			G.LayFoam(FV, FN, FU, FC, FT);
			const double Whole = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
			FoamTook += Whole;
			FoamLongest = std::max(FoamLongest, Whole);
			++FoamLaid;
			const SeaFoam::Sheet& Sheet = G.FoamSheet;
			const size_t Count = Sheet.Points.size(), Corners = Sheet.Index.size();
			MostFoam = std::max(MostFoam, Count);
			SumFoam += Count;
			MostCorners = std::max(MostCorners, Corners);
			FoamStrip.Ask(FV.Num() == static_cast<int32>(Count) + 1 && FN.Num() == FV.Num() && FU.Num() == FV.Num() && FC.Num() == FV.Num() && (!G.AsidesTold() || G.AsidesTold()->Num() == FV.Num()) && FT.Num() == static_cast<int32>(Corners) && Corners % 3 == 0, T, static_cast<int>(Count));
			const double Reach = 4.0 * Rec.Board.Size + 100000.0;
			for (const SeaFoam::Point& P : Sheet.Points)
			{
				const bool bShares = P.Fresh >= 0.0f && P.Fresh <= 1.0f && P.Old >= 0.0f && P.Old <= 1.0f && P.Water >= 0.0f && P.Water <= 1.0f && P.Sky >= 0.0f && P.Sky <= 1.01f && P.Lit >= 0.39f && P.Lit <= 1.36f;
				FoamPoints.Ask(bShares && Fine({ P.X, P.Y, P.Z }) && std::fabs(P.X) < Reach && std::fabs(P.Y) < Reach && P.Z > -0.5f && P.Z < 9.0f && std::hypot(P.AsideX, P.AsideY) < 9.0f && (!G.AsidesTold() || (*G.AsidesTold())[static_cast<int32>(&P - Sheet.Points.data()) + 1] == FVector2D(P.AsideX, P.AsideY)), T, static_cast<int>(&P - Sheet.Points.data()));
			}
			for (const int32 K : FT) FoamCorners.Ask(K >= 1 && K <= static_cast<int32>(Count), T, K);
			const double Fold = FoldOf(Sheet, 1.0);
			FoldedMost = std::max(FoldedMost, Fold);
			FoamFlat.Ask(Fold < 1.0e-3, T, static_cast<int>(1.0e6 * Fold));
			if (Laid % 40 == 0)
			{
				for (const FleetWake::Ship& Ship : G.FoamScene.Ships)
				{
					FleetWake::Scene One;
					One.Now = T;
					One.Ships.push_back(Ship);
					SeaFoam::Look By;
					By.EyeX = Ship.X;
					By.EyeY = Ship.Y;
					By.EyeZ = 60.0;
					SeaFoam::Lay(One, By, Alone);
					const double Hers = FoldOf(Alone, Ship.Long * Ship.Beam);
					FoldedEach = std::max(FoldedEach, Hers);
					FoamEach.Ask(Hers < 3.0e-3, T, Ship.Key);
					// (two points side by side at the same place, one white and one bare: row after row of that is a ruled line in the sea)
					if (Ship.Wash.empty()) continue;
					Rows.bNets = true;
					SeaFoam::Lay(One, By, Rows);
					int Asked = 0, Ruled = 0;
					for (const SeaFoam::Net& Net : Rows.Nets)
					{
						for (int32_t K = 0; K < Net.Down * Net.Over; ++K)
						{
							const SeaFoam::Point &A = Rows.Points[static_cast<size_t>(Net.First + K)], &B = Rows.Points[static_cast<size_t>(Net.First + K + (K % Net.Over + 1 < Net.Over ? 1 : 0))];
							// (by her bows all of a row lies within a few hands of her plates, under what is thrown up there)
							if ((A.X - Ship.X) * Ship.AheadX + (A.Y - Ship.Y) * Ship.AheadY > 0.25 * Ship.Long) continue;
							Asked += K % Net.Over == 0 ? 1 : 0;
							Ruled += std::hypot(A.X - B.X, A.Y - B.Y) < 0.05 && (std::fabs(A.Old - B.Old) > 0.2f || std::fabs(A.Fresh - B.Fresh) > 0.2f) ? 1 : 0;
						}
					}
					FoamRuled.Ask(20 * Ruled <= Asked, T, 1000 * Ship.Key + 1000 * Ruled / std::max(Asked, 1));
				}
			}
		}
		// (the oil: laid by the game's LayOil at the same moments, and the foam once more over it)
		{
			TArray<FVector> FV, FN;
			TArray<FVector2D> FU;
			TArray<FColor> FC;
			TArray<int32> FT;
			const std::vector<SeaFoam::Point> Bare = G.FoamSheet.Points;
			TArray<FColor> BareColours;
			if (Laid % 10 == 0) G.LayFoam(FV, FN, FU, BareColours, FT);
			G.bSeaOil = true;
			const auto Start = std::chrono::steady_clock::now();
			G.LayOil();
			const double Whole = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
			OilTook += Whole;
			OilLongest = std::max(OilLongest, Whole);
			++OilLaid;
			const SeaOil::Sheet& Net = G.OilNet;
			MostOil = std::max(MostOil, Net.Points.size());
			OilHeld += Net.Points.empty() ? 0 : 1;
			const double Reach = 4.0 * Rec.Board.Size + 100000.0;
			for (const SeaOil::Point& P : Net.Points)
			{
				OilPoints.Ask(Fine({ P.X, P.Y }) && std::fabs(P.X) < Reach && std::fabs(P.Y) < Reach && P.Thick >= 0.0f && P.Thick <= 1.0f && P.Thin >= 0.0f && P.Thin <= 1.0f && P.Old >= 0.0f && P.Old <= 1.0f, T, static_cast<int>(&P - Net.Points.data()));
			}
			OilCornered.Ask(G.bOilStrip && G.OilPlaces.Num() == static_cast<int32>(Net.Points.size()) && G.OilCorners.Num() == static_cast<int32>(Net.Index.size()) && Net.Index.size() % 3 == 0, T, G.OilPlaces.Num());
			double Over = 0.0, All = 0.0;
			for (size_t K = 0; K + 2 < Net.Index.size(); K += 3)
			{
				const int32_t Ka = Net.Index[K], Kb = Net.Index[K + 1], Kc = Net.Index[K + 2], Of = static_cast<int32_t>(Net.Points.size());
				const bool bAmong = Ka >= 0 && Kb >= 0 && Kc >= 0 && Ka < Of && Kb < Of && Kc < Of;
				OilCornered.Ask(bAmong, T, static_cast<int>(K));
				if (!bAmong) continue;
				const SeaOil::Point &A = Net.Points[static_cast<size_t>(Ka)], &B = Net.Points[static_cast<size_t>(Kb)], &C = Net.Points[static_cast<size_t>(Kc)];
				const double Area = 0.5 * ((B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X)), Shows = (A.Thick + A.Thin + B.Thick + B.Thin + C.Thick + C.Thin) / 3.0;
				(Area > 0.0 ? Over : All) += std::fabs(Area) * Shows;
			}
			const double Turned = std::min(Over, All);
			if (Over + All > 1000.0) OilFoldedMost = std::max(OilFoldedMost, Turned / (Over + All));
			const std::vector<SeaShow::OilLeak>& Leaks = Show.OilLeaks();
			MostLeaks = std::max(MostLeaks, Leaks.size());
			if (Leaks.empty() && Show.Slicks().empty()) OilNone.Ask(Net.Points.empty(), T, static_cast<int>(Net.Points.size()));
			for (const FleetWake::Ship& Her : G.FoamScene.Ships)
			{
				double Runs = 0.0;
				for (const SeaShow::OilLeak& L : Leaks) Runs += L.Ship == Her.Key && L.From < T - 10.0 ? L.RateAt(T) : 0.0;
				if (Runs < 0.05 || !Her.bUnderWay || Her.Speed < 2.0) continue;
				double Most = 0.0;
				for (int K = -40; K <= 40; ++K)
				{
					Most = std::max(Most, G.OilTrails.ThickAt(Her.X - 0.55 * Her.AheadX * Her.Long + K * 0.04 * Her.Beam * Her.AheadY, Her.Y - 0.55 * Her.AheadY * Her.Long - K * 0.04 * Her.Beam * Her.AheadX));
				}
				OilBehind.Ask(Most > 0.15, T, Her.Key);
			}
			for (const SeaShow::SlickOut& Oil : Show.Slicks())
			{
				if (Oil.Dark <= 0.02 || Oil.Long < 2.0) continue;
				double Nearest = 1.0e9;
				float Thick = 0.0f;
				for (const SeaOil::Point& P : Net.Points)
				{
					const double Off = std::hypot(P.X - Oil.At.X, P.Y - Oil.At.Y);
					if (Off < Nearest - 1.0e-6) { Nearest = Off; Thick = P.Thick; }
					else if (Off < Nearest + 1.0e-6) Thick = std::max(Thick, P.Thick);
				}
				OilLies.Ask(Nearest < 0.5 && Thick > 0.0f, T, Oil.Key);
			}
			if (OilWasT > T - 0.2)
			{
				for (const std::array<double, 3>& Was : OilWas) OilSteady.Ask(std::fabs(G.OilTrails.ThickAt(Was[0], Was[1]) - Was[2]) < 0.35, T, static_cast<int>(&Was - OilWas.data()));
			}
			OilWas.clear();
			for (size_t K = 0; K < Net.Points.size(); K += 97)
			{
				OilWas.push_back({ Net.Points[K].X, Net.Points[K].Y, G.OilTrails.ThickAt(Net.Points[K].X, Net.Points[K].Y) });
			}
			OilWasT = T;
			if (Laid % 10 == 0)
			{
				FV.Reset();
				FN.Reset();
				FU.Reset();
				FT.Reset();
				const auto Again = std::chrono::steady_clock::now();
				G.LayFoam(FV, FN, FU, FC, FT);
				FoamOverOil += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Again).count();
				++FoamOvers;
				OilThins.Ask(FC.Num() == BareColours.Num() && G.FoamSheet.Points.size() == Bare.size(), T, FC.Num());
				for (int32 K = 0; K < std::min(FC.Num(), BareColours.Num()); ++K)
				{
					OilThins.Ask(FC[K].R <= BareColours[K].R && FC[K].G <= BareColours[K].G && FC[K].B <= BareColours[K].B, T, K);
				}
			}
			G.bSeaOil = false;
		}
		const FleetWake::Scene& S = G.RealSea->Laying;
		const double Far = 4.0 * Rec.Board.Size + 100000.0;
		auto Near = [Far](double X, double Y) { return std::fabs(X) < Far && std::fabs(Y) < Far; };
		auto One = [](double X, double Y) { return std::fabs(std::hypot(X, Y) - 1.0) < 1e-6; };
		auto Whole = [](double V) { return V >= 0.0 && V <= 1.0 + 1e-9; };
		std::map<int, int> Ways;
		size_t Steps = 0;
		for (const FleetWake::Ship& Ship : S.Ships)
		{
			Numbers.Ask(Fine({ Ship.X, Ship.Y, Ship.AheadX, Ship.AheadY, Ship.Long, Ship.Beam, Ship.Speed, Ship.Made }), T, Ship.Key);
			OnBoard.Ask(Near(Ship.X, Ship.Y), T, Ship.Key);
			Unit.Ask(One(Ship.AheadX, Ship.AheadY), T, Ship.Key);
			Shares.Ask(Whole(Ship.Made), T, Ship.Key);
			Steps += Ship.Path.size();
			for (size_t K = 0; K < Ship.Path.size(); ++K)
			{
				const FleetWake::Step& P = Ship.Path[K];
				Numbers.Ask(Fine({ P.X, P.Y, P.T, P.Along, P.Made, P.Speed }), T, Ship.Key);
				Shares.Ask(Whole(P.Made), T, Ship.Key);
				if (K > 0) Order.Ask(P.T >= Ship.Path[K - 1].T && P.Along >= Ship.Path[K - 1].Along - 1e-6 && P.T - Ship.Path[K - 1].T <= 6.0 + 1e-6, T, Ship.Key);
			}
			if (Ship.bUnderWay)
			{
				++Ways[Ship.Key];
				const bool bHas = !Ship.Path.empty();
				const double Sx = Ship.X - Ship.AheadX * 0.48 * Ship.Long, Sy = Ship.Y - Ship.AheadY * 0.48 * Ship.Long;
				Joined.Ask(bHas && std::hypot(Ship.Path.back().X - Sx, Ship.Path.back().Y - Sy) < 1.0 && std::fabs(Ship.Path.back().T - T) < 1e-6, T, Ship.Key);
			}
		}
		Kept.Take(S, T);
		// (now and then the scene is drawn as the game draws it, near one of the ships and over the whole action)
		if (T >= DrawAt && !S.Ships.empty())
		{
			DrawAt = T + 11.0;
			const FleetWake::Ship& About = S.Ships[Drew++ % S.Ships.size()];
			if (Drew % 2 == 1) Kept.Begin(About, T);
			for (FleetWake::Window* Pane : { &NearPane, &BroadPane })
			{
				const double Size = Pane == &NearPane ? 340.0 : 4000.0;
				Pane->Draw(S, About.X, About.Y, Size);
				for (int K = 0; K < 128 * 128; ++K)
				{
					const double Up = Pane->UpAt(About.X + ((K % 128) / 128.0 - 0.5) * Size * 0.96, About.Y + ((K / 128) / 128.0 - 0.5) * Size * 0.96);
					Drawn.Ask(std::fabs(Up) < 8.0, T, About.Key); // (not a number is not under eight either)
				}
				// (and the oil lies in the picture where the net has it: in the middle of each of its larger triangles at least as thick)
				for (size_t K = 0; K + 2 < S.Oil.Index.size(); K += 3)
				{
					const FleetWake::OilPoint* Of[3];
					for (size_t C = 0; C < 3; ++C) Of[C] = &S.Oil.Points[static_cast<size_t>(S.Oil.Index[K + C])];
					const double Cell = Size / Pane->Side(), Mx = (Of[0]->X + Of[1]->X + Of[2]->X) / 3.0, My = (Of[0]->Y + Of[1]->Y + Of[2]->Y) / 3.0;
					const double Twice = std::fabs((Of[1]->X - Of[0]->X) * (Of[2]->Y - Of[0]->Y) - (Of[1]->Y - Of[0]->Y) * (Of[2]->X - Of[0]->X));
					const double Side = std::max({ std::hypot(Of[1]->X - Of[0]->X, Of[1]->Y - Of[0]->Y), std::hypot(Of[2]->X - Of[1]->X, Of[2]->Y - Of[1]->Y), std::hypot(Of[0]->X - Of[2]->X, Of[0]->Y - Of[2]->Y) });
					const int Ix = static_cast<int>(std::floor((Mx - Pane->MiddleX()) / Cell)) + Pane->Side() / 2, Iy = static_cast<int>(std::floor((My - Pane->MiddleY()) / Cell)) + Pane->Side() / 2;
					// (its middle a point's breadth clear of its sides)
					if (Ix < 0 || Iy < 0 || Ix >= Pane->Side() || Iy >= Pane->Side() || Twice / std::max(Side, 1.0e-6) < 5.0 * Cell) continue;
					const double Thick = (Of[0]->Thick + Of[1]->Thick + Of[2]->Thick) / 3.0, Lies = Pane->Marks()[4 * (static_cast<size_t>(Iy) * static_cast<size_t>(Pane->Side()) + static_cast<size_t>(Ix)) + 3] / 255.0;
					OilDrawn.Ask(Lies > Thick - 0.10, T, static_cast<int>(K / 3));
				}
			}
		}
		for (const SeaShow::ShipOut& Ship : Show.Ships())
		{
			const bool bWay = Ship.bShown && Ship.Wake > 0.2 && Ship.Dived < 1.5 && (Ship.Doing != SeaShow::Fate::Sinking || Ship.Down < 0.35);
			if (bWay && T > BeginT + 5.0) WayMade.Ask(Ways[Ship.Key] == 1, T, Ship.Key);
		}
		for (const FleetWake::Track& Track : S.Tracks)
		{
			Numbers.Ask(Fine({ Track.HeadX, Track.HeadY, Track.WayX, Track.WayY, Track.Run, Track.Strong, Track.Along }), T, -1);
			Unit.Ask(One(Track.WayX, Track.WayY), T, -1);
			Shares.Ask(Whole(Track.Strong), T, -1);
		}
		for (const FleetWake::Patch& P : S.Patches)
		{
			Numbers.Ask(Fine({ P.X, P.Y, P.WayX, P.WayY, P.A, P.B, P.Fresh, P.Old, P.Smooth, P.Oil, P.Up, P.Hollow, P.Ragged }), T, P.Seed);
			OnBoard.Ask(Near(P.X, P.Y) && P.A > 0.0 && P.B > 0.0 && P.A < 5000.0, T, P.Seed);
			Unit.Ask(One(P.WayX, P.WayY), T, P.Seed);
			Shares.Ask(Whole(P.Fresh) && Whole(P.Old) && Whole(P.Smooth) && Whole(P.Oil) && Whole(P.Hollow) && Whole(P.Ragged), T, P.Seed);
		}
		// (the oil on it is the very net that LayOil has just laid on the flat sea, and that is held to its rules above)
		{
			const SeaOil::Sheet& Net = G.OilNet;
			bool bSame = S.Oil.Points.size() == Net.Points.size() && S.Oil.Index == Net.Index;
			for (size_t K = 0; bSame && K < Net.Points.size(); ++K)
			{
				const SeaOil::Point &A = S.Oil.Points[K], &B = Net.Points[K];
				bSame = A.X == B.X && A.Y == B.Y && A.Thick == B.Thick && A.Thin == B.Thin;
			}
			Oiled.Ask(bSame, T, static_cast<int>(S.Oil.Points.size()));
		}
		for (const FFleetSeaSheet::FFire& Fire : G.RealSea->Fires)
		{
			Numbers.Ask(Fine({ Fire.X, Fire.Y, Fire.High, Fire.Ax, Fire.Ay, Fire.Bx, Fire.By, Fire.Bright }), T, -2);
			Shares.Ask(Whole(Fire.Bright), T, -2);
		}
		// (the ships it mirrors stand where the show has them, none taller than a battleship's bridge)
		for (const FFleetSeaSheet::FHull& Hull : G.RealSea->Hulls)
		{
			Numbers.Ask(Fine({ Hull.X, Hull.Y, Hull.AheadX, Hull.AheadY, Hull.Long, Hull.Beam, Hull.High }) && Hull.High <= 32.0 && std::fabs(std::hypot(Hull.AheadX, Hull.AheadY) - 1.0) < 1e-6, T, -3);
		}
		MostHulls = std::max(MostHulls, G.RealSea->Hulls.Num());
		MostShips = std::max(MostShips, S.Ships.size());
		MostTracks = std::max(MostTracks, S.Tracks.size());
		MostPatches = std::max(MostPatches, S.Patches.size());
		Scarred.Ask(S.Scars.size() == G.SeaScars.size(), T, static_cast<int>(S.Scars.size()));
		if (S.Scars.size() > MostScars)
		{
			MostScars = S.Scars.size();
			ScarsMost = std::make_unique<FleetWake::Scene>(S);
		}
		MostSteps = std::max(MostSteps, Steps);
		MostFires = std::max(MostFires, G.RealSea->Fires.Num());
	}
	for (const Rule* R : { &Numbers, &OnBoard, &Unit, &Order, &Joined, &WayMade, &Oiled, &OilDrawn, &Shares, &Drawn, &Scarred, &ScarsWhole, &ScarsFew, &FoamPoints, &FoamCorners, &FoamFlat, &FoamEach, &FoamRuled, &BowBegins, &BowBroken, &BowClad, &FoamStrip,
			 &OilPoints, &OilCornered, &OilNone, &OilBehind, &OilLies, &OilSteady, &OilThins })
	{
		Check(R->What, R->Broke == 0, std::to_string(R->Held) + " asked, " + std::to_string(R->Broke) + " broke it" + (R->First.empty() ? "" : ", first " + R->First));
	}
	std::printf("  note  at the most %zu ships, %zu points of their wakes, %zu tracks, %zu patches, %d fires, %d ships mirrored; %.3f ms to lay (longest %.2f)\n", MostShips, MostSteps, MostTracks, MostPatches, MostFires, MostHulls, Took / static_cast<double>(std::max<long long>(1, Laid)), Longest);
	if (G.ShipsSea)
	{
		Check("the water at the nearest ships' sides goes into the wakes (one ship's at the least, on the mean)", SidesTold >= Laid, std::to_string(SidesTold) + " ships' in " + std::to_string(Laid) + " pictures");
	}
	if (ScarsMost)
	{
		// (what they cost where they lie closest together, as the near window and the broad one draw them)
		double X = 0.0, Y = 0.0, Tooks[2][2] = {};
		int Most = 0;
		for (const FleetWake::Scar& A : ScarsMost->Scars)
		{
			int Near = 0;
			for (const FleetWake::Scar& B : ScarsMost->Scars) Near += std::hypot(A.X - B.X, A.Y - B.Y) < 200.0 ? 1 : 0;
			if (Near > Most) { Most = Near; X = A.X; Y = A.Y; }
		}
		FleetWake::Scene Bare = *ScarsMost;
		Bare.Scars.clear();
		for (int K = 0; K < 2; ++K)
		{
			for (int Turn = 0; Turn < 5; ++Turn)
			{
				for (int With = 0; With < 2; ++With)
				{
					const auto Start = std::chrono::steady_clock::now();
					(K ? BroadPane : NearPane).Draw(With ? *ScarsMost : Bare, X, Y, K ? 4000.0 : 400.0);
					const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
					Tooks[K][With] = Turn ? std::min(Tooks[K][With], Ms) : Ms;
				}
			}
		}
		std::printf("  note  shells' foam: %lld shells left some, at the most %zu lie at once at %.0f s, %d of them within 200 m; the near picture there %.2f ms, %.2f with them, the broad one %.2f and %.2f\n", ShellsFell, MostScars, ScarsMost->Now, Most, Tooks[0][0], Tooks[0][1], Tooks[1][0], Tooks[1][1]);
	}
	std::printf("  note  the oil: %zu holes it runs out of, oil on the sea in %.0f%% of the pictures, at the most %zu points; %.3f ms to lay (longest %.2f), the foam over it %.3f; at the most %.4f of it folded over where she turned\n", MostLeaks, 100.0 * static_cast<double>(OilHeld) / static_cast<double>(std::max(1LL, OilLaid)), MostOil, OilTook / static_cast<double>(std::max(1LL, OilLaid)), OilLongest, FoamOverOil / static_cast<double>(std::max(1LL, FoamOvers)), OilFoldedMost);
	std::printf("  note  the torn foam: at the most %zu points (%zu on the whole) and %zu triangles; %.3f ms to lay (longest %.2f); at the most %.6f of all of it folded, %.6f of one ship's\n", MostFoam, SumFoam / static_cast<size_t>(std::max<long long>(1, FoamLaid)), MostCorners / 3, FoamTook / static_cast<double>(std::max<long long>(1, FoamLaid)), FoamLongest, FoldedMost, FoldedEach);
	{
		const double Pts = static_cast<double>(std::max(1LL, Kept.Points)), Over = static_cast<double>(std::max(1LL, Kept.Shared)), Places = static_cast<double>(std::max(1LL, Kept.Stepped));
		const double Up = 100.0 * static_cast<double>(Kept.OffUp) / Pts, Marks = 100.0 * static_cast<double>(Kept.OffMarks) / Pts, Steps = 100.0 * static_cast<double>(Kept.OverSteps) / Places, Before = 100.0 * static_cast<double>(Kept.WholeSteps) / Places;
		char Said[600];
		std::snprintf(Said, sizeof(Said), "%.4f m on the mean, %.3f at the most (%s), %.4f%% of points over 0.05 m, %.4f%% of the foam a tenth off", Kept.SumUp / Pts, Kept.MostUp, Kept.Worst.c_str(), Up, Marks);
		Check("kept wakes: a picture over them is the one drawn whole (under 0.15 m at any point, under 0.05 m at all but one in a thousand and a tenth of the foam at all but two)", Kept.MostUp < 0.15 && Up < 0.1 && Marks < 0.2, Said);
		std::snprintf(Said, sizeof(Said), "away from the ships %.4f%% of places move over 0.1 m from one to the next, drawn whole %.4f%%", Steps, Before);
		Check("kept wakes: no more of the sea jumps between two pictures than drawn whole", Steps <= 1.05 * Before + 0.002, Said);
		std::snprintf(Said, sizeof(Said), "%lld points of %lld, the highest %.3f m (%s)", Kept.Cliffs, Kept.Climbs, Kept.Highest, Kept.Where.c_str());
		Check("wakes: no cliffs in the sea away from the ships", Kept.Cliffs == 0, Said);
		std::snprintf(Said, sizeof(Said), "%lld of %lld", Kept.Shared, Kept.Pictures);
		Check("kept wakes: at least half the pictures have some to be drawn over", Kept.Pictures == 0 || 2 * Kept.Shared >= Kept.Pictures, Said);
		std::printf("  note  kept wakes: %.1f ms a picture over them against %.1f drawn whole (one hand), and %.1f for each kept one\n", Kept.TookOver / Over, Kept.TookWhole / Over, Kept.TookKept / static_cast<double>(std::max(1LL, Kept.Drawn)));
	}
	if (Ask.count("list"))
	{
		for (const SeaShow::ShipOut& Ship : Show.Ships()) std::printf("  ship %d %s %s at %.0f %.0f heading %.0f, %.1f m/s, wake %.2f%s%s\n", Ship.Key, Ship.Class.c_str(), Ship.Nation.c_str(), Ship.At.X, Ship.At.Y, Ship.Heading, Ship.Speed, Ship.Wake, Ship.bBurning ? ", burning" : "", Ship.Doing == SeaShow::Fate::Sinking ? ", sinking" : "");
		for (const FFleetSeaSheet::FFire& Fire : G.RealSea->Fires) std::printf("  fire at %.0f %.0f, %.0f high, on %.0f by %.0f, %.2f\n", Fire.X, Fire.Y, Fire.High, std::hypot(Fire.Ax, Fire.Ay), std::hypot(Fire.Bx, Fire.By), Fire.Bright);
	}
	if (Ask.count("out"))
	{
		SeaShow::Vec At;
		if (Ask.count("fire") && G.RealSea->Fires.Num() > 0)
		{
			const FFleetSeaSheet::FFire& Fire = G.RealSea->Fires[std::min(static_cast<int32>(Num("fire", 0.0)), G.RealSea->Fires.Num() - 1)];
			At = SeaShow::Vec(Fire.X, Fire.Y, 0.0);
		}
		else if (const SeaShow::ShipOut* Ship = Show.Ship(static_cast<int>(Num("ship", Show.Ships().empty() ? 0 : Show.Ships().front().Key))))
		{
			At = Ship->At;
		}
		const double Round = Num("round", 40.0) * UE_DOUBLE_PI / 180.0, Away = Num("away", 400.0);
		const SeaShow::Vec From(At.X + std::sin(Round) * Away, At.Y + std::cos(Round) * Away, Num("up", 14.0));
		At.Z = Num("look", 6.0);
		WriteOut(Ask["out"], G, Rec, From, Num("lens", 40.0), At);
	}
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
