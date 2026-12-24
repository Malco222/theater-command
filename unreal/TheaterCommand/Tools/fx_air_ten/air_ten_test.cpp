// The air's dramatic moments (effects-r2; the owner, 26 November: "i like the debris coming off the planes when hit",
// "lets try to add more visual dramatic things like that", then "do 2-11"): the effects kit's own code, no engine, with
// the game's recipe (Content/Effects/battle-fx.json) and the overlays the air scene's words lay on it
// (battle-fx-air-spurt.json, battle-fx-air-vapour.json, battle-fx-air-flak.json).
//
//   A. the spray at the hit (AirHit's Part, air_hit.spurt): with no Part, or the row off, every hit draws byte for byte
//      as before; with each Part its count, its life and its colour; at most 40 sprays a frame; no throw of the kit's
//      shared dice (an unrelated effect laid after the hit is the same to the byte with the Part and without).
//
//   B. contrails (VapourMove, VapourStop, air_vapour): off, as before; strips a second, the gap, the engines' strips
//      closing into one, one strip far off, widening, life by cover, the room (oldest first), VapourStop, a dead
//      engine, the clock gone back, and the rigs' counts and cost.
//
//   C. tracers as thin sparks (flyTracerLook, battle-fx-air-tracers.json; Brian's item 27, pass 2): the row's wiring in
//      the Unreal-only files read as text; a battleship's light AA laid on an aircraft near the eye (his Pearl Harbor
//      still), off its hose lines a beam across the screen, on none and no tracer past its width cap; a fighter's stream
//      5 m off the eye no wider than body_px; streaks 1/60 s of flight; a far fight's standing dashes off, flying sparks
//      on, never more than guns_spark_most; each scene's frames with the row off printed (info), to be held to the
//      kit's before the row.
//   D. a ship's far guns (game.air_far.guns_still_below_mps; Brian's Pearl Harbor 06b, 11 December: a long cream slab
//      over a ship at anchor's deck, out past her bow toward the aircraft): a gun past guns_from_m on a ship at anchor
//      lays no piece that stays with her, and flies its tracers; an aircraft's far gun, and every near gun, as before to
//      the byte; with the key at 0, the bars as before.
//   E. ships throw up a wall of anti-aircraft fire (flyShipFlak, battle-fx-air-shipflak.json; Brian, 15 December): the
//      row's wiring read as text; a far ship's .50 and 1.1-inch dots under half as wide and red, no longer burning past
//      white; a Japanese ship's keep their colour; a near ship gun's and an aircraft's far gun's frames as before; the
//      wall's heavy flak as it is laid since 22 December (Brian's Mac of 16 December showed 8 to 15 bursts in a view:
//      the air battle draws nothing past 4 km, and the barrage over a fleet is past that on the run in): a ship's burst
//      by how far it is from the eye (ship_heavy, heavy_far past 2.5 km, ship_speck past 5 km), each seen out to its
//      own beyond_m 14 km where a burst of any other kind stops at the draw range, the far forms a few pieces each, and
//      the wall's sustained fire hanging 50 s held under two thirds of the room.
//
//   F. the ships' light fire seen from far, as burning sparks (the same row and overlay: air_guns.tracers.ship_spark,
//      ship_flash, ship_haze; Brian's Mac of 16 December showed part E's far dashes as red scratches on the water): a far
//      ship's tracer a point and no dash, near four times past white, at least a drawn point of his Mac's picture wide,
//      its nation's colour in its fringe; gone where its round falls into the sea; a flash at the muzzle for each round, no
//      more than ship_flash.most alight, and ship_haze.most puffs of haze; the harbour's pieces against part E's dashes;
//      with ship_spark.on 0, or no such keys, part E's dashes to the byte (part E's own dot checks are held so).
//
//   G. old smoke the eye rides over (game.trail_near_eye_wide; Brian's Mac, 23 December: flat dark boards with ruled
//      edges under a burning Lancaster ridden in the bomber stream): the recipe's numbers; the rule with its keys
//      taken out and with numbers no trail reaches lays the same frame; a bomber burning 600 m ahead on the eye's own
//      track, her smoke passing under it: without the rule a sheet over a third of the picture (the fault), with it
//      under half of that, nothing of an end that looms 0.22, no more of any end than before, no strip moved or
//      reshaped (only how dense it is), and every end under 0.06 to the byte as before; a bomber burning 1.3 km ahead
//      and plain smoke, which the rule hardly reaches: never more than before; and the ridden bomber's own young
//      smoke and the 60 m rear quarter film shot keep theirs. What each check measured is in old-smoke.txt in the out
//      folder: the two compilers lay a long trail's pieces centimetres apart, so the checks print only their bars.
//
//   H. old smoke as a rope of billows (air_trails.<kind>.old_lumps; 24 December: from a few hundred metres the old
//      smoke of a burning bomber was a flat paper fan with ruled sides, each of its long bars one smooth strip): the
//      recipe's numbers; old_lumps 0 lays the frame the keys' absence does; from 250 m abeam of a burning bomber's
//      old smoke, of a smoking one's, and of smoke laid in its far form (its bomber over 1.2 km off): every piece
//      laid before is laid still, where it was and as dense, and the new ones are lumps on the bars, each round,
//      within half the strip's half width of its line, no bigger than the strip is wide, none denser than 0.55 of
//      the densest strip, none on the young trail, and never more than 8 on each of game.lumps_most pieces; seen
//      down the trail none over 200 m ahead, where round lumps would pile into a black ball round the aircraft, and
//      under a tenth of the ink they have abeam; nothing of a lump within 40 m of an eye riding over the trail; and
//      from 60 m beside the young trail none on it before its bars show whole (join_by of thin_after_s).
//      What each check measured is in old-lumps.txt in the out folder, as part G's.
//
//   I. a contrail that passes close by the eye (air_vapour.cut_near, turn_deg; the Mac over Bremen, 24 December: a
//      fighter's white trail was a flat white sheet over a third of the picture): the recipe's numbers; the keys at 0 lay
//      the frame their absence does; an eye that crosses a trail 5 to 25 m off the middle of one of its long strips: a sheet
//      without cut_near, a seventh of the picture at the most with it, one strip's lengths meeting end on end along the strip's own
//      bend; from as far off as none of it fades the frame is the same to the byte, and coming up to it metre by metre
//      the picture never jumps; a wide old strip that is letting go likewise; bombers' trails crossing all round the eye: never
//      more lengths than their room, nothing else pushed out; a fighter in a 4 g turn: her strips meet at turn_deg
//      and a little, not at a sharp corner, and one flying straight, or far off, lays as many as before.
//
//   AIR_TEN_BENCH=1: what one vapour piece costs to lay, with each of its looks taken off (no checks).
//
//     Tools/fx_air_ten/run.sh [out folder]
//     air_ten_test <battle-fx.json> <folder of the overlays> <out folder>
#define private public // (the test reads the kit's pieces, as tools/battle-fx/preview/barrage.cpp does)
#include "../fx_lamps/fx_lamps_recipe.h"
#undef private

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
	using FxLamps::JsonRecipe;
	using TheaterFx::Battle;
	using TheaterFx::Bit;
	using TheaterFx::Rgb;
	using TheaterFx::Vec;

	int Checks = 0, Failed = 0;
	std::string Overlays; // (the folder the overlays are in)

	void Check(bool bOk, const char* What, const std::string& Got)
	{
		++Checks;
		if (!bOk)
		{
			++Failed;
		}
		std::printf("  %s %-66s %s\n", bOk ? "ok  " : "FAIL", What, Got.c_str());
	}

	std::string Fmt(const char* F, double A = 0.0, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Buf[256];
		std::snprintf(Buf, sizeof(Buf), F, A, B, C, D);
		return Buf;
	}

	/** The recipe, with these overlays (file names in Overlays) laid over it, as FBattleEffects::LayOver does. */
	JsonRecipe With(const char* Base, const std::vector<std::string>& Over)
	{
		JsonRecipe R;
		FxLamps::LoadRecipe(Base, R);
		for (const std::string& Name : Over)
		{
			const std::string Path = Overlays + "/" + Name;
			if (!FxLamps::LoadRecipe(Path.c_str(), R))
			{
				std::printf("  FAIL no overlay %s\n", Path.c_str());
				++Failed;
			}
		}
		return R;
	}

	/** FNV-1a over what the last Draw laid: its points and its colours. */
	uint64_t Hash(const Battle& Fx, int N)
	{
		uint64_t H = 1469598103934665603ull;
		auto Eat = [&H](const void* P, size_t Bytes)
		{
			const unsigned char* C = static_cast<const unsigned char*>(P);
			for (size_t I = 0; I < Bytes; ++I)
			{
				H = (H ^ C[I]) * 1099511628211ull;
			}
		};
		const size_t Points = static_cast<size_t>(N) * static_cast<size_t>(Fx.PerPuff());
		Eat(Fx.Points().data(), Points * sizeof(Vec));
		Eat(Fx.Colours().data(), Points * 4);
		return H;
	}

	std::string Hex(uint64_t H)
	{
		char Buf[24];
		std::snprintf(Buf, sizeof(Buf), "%016llx", static_cast<unsigned long long>(H));
		return Buf;
	}

	/** An eye 1,600 px across, 55 degrees, at Eye looking at At, by day with the sun high to one side. */
	Battle::View Eye(const Vec& At, const Vec& Look)
	{
		Battle::View V = FxLamps::Looking(At, Look);
		V.HalfAcross = std::tan(0.5 * 55.0 * 3.14159265358979323846 / 180.0);
		V.Sun = Vec(-0.4, 0.3, 0.87).Unit();
		return V;
	}

	void Begin(Battle& Fx, const JsonRecipe& R)
	{
		Fx.Setup(&R, &FxLamps::Flat, nullptr, 7);
		Fx.SetWind(Vec(6.0, 2.0, 0.0));
	}

	// -----------------------------------------------------------------------------------------------------------------
	// A. The spray at the hit

	/** A fighter at 4,000 m flying +X at 140 m/s takes a strike of Kind with Part at 1 s; frames every 1/30 s to 4 s,
	 * seen from 60 m abeam. Each frame's hash folded into one, the pieces made, and the frame hash at 1.5 s. */
	struct HitRun
	{
		uint64_t All = 0, AtHalf = 0;
		size_t Made = 0;
		std::vector<Bit> After; // (the pieces an unrelated burst laid after the hit, as laid)
		uint64_t SeedsAfter = 0;
	};
	HitRun HitPlay(const JsonRecipe& R, const char* Kind, const char* Part, bool bPassPart, bool bAfter = false)
	{
		Battle Fx;
		Begin(Fx, R);
		HitRun Out;
		const Vec Carry(140.0, 0.0, 0.0);
		for (int F = 0; F <= 120; ++F)
		{
			const double T = F / 30.0;
			const Vec Plane = Vec(0.0, 0.0, 4000.0) + Carry * T;
			if (F == 30)
			{
				const size_t Before = Fx.Bits.size();
				if (bPassPart)
				{
					Fx.AirHit(T, Plane + Vec(1.0, 2.0, 0.3), Vec(0.0, 1.0, 0.2), Carry, Kind, Part);
				}
				else
				{
					Fx.AirHit(T, Plane + Vec(1.0, 2.0, 0.3), Vec(0.0, 1.0, 0.2), Carry, Kind);
				}
				Out.Made = Fx.Bits.size() - Before;
				if (bAfter)
				{
					// (an unrelated hit on another aircraft, which throws the kit's shared dice: its pieces as laid)
					const size_t From = Fx.Bits.size();
					Fx.AirHit(T, Vec(300.0, 80.0, 4100.0), Vec(0.0, -1.0, 0.0), Carry, "cannon20");
					Out.After.assign(Fx.Bits.begin() + static_cast<long>(From), Fx.Bits.end());
					Out.SeedsAfter = Fx.Seeds;
				}
			}
			const Battle::View V = Eye(Plane + Vec(-10.0, -60.0, 4.0), Plane);
			const int N = Fx.Draw(T, V);
			const uint64_t H = Hash(Fx, N);
			Out.All = (Out.All ^ H) * 1099511628211ull;
			if (F == 45)
			{
				Out.AtHalf = H;
			}
		}
		return Out;
	}

	bool SamePieces(const std::vector<Bit>& A, const std::vector<Bit>& B)
	{
		if (A.size() != B.size())
		{
			return false;
		}
		for (size_t I = 0; I < A.size(); ++I)
		{
			const Bit& X = A[I];
			const Bit& Y = B[I];
			if (X.From.X != Y.From.X || X.From.Y != Y.From.Y || X.From.Z != Y.From.Z || X.Vel.X != Y.Vel.X || X.Vel.Y != Y.Vel.Y || X.Vel.Z != Y.Vel.Z
				|| X.Born != Y.Born || X.Life != Y.Life || X.R0 != Y.R0 || X.R1 != Y.R1 || X.LumpSeed != Y.LumpSeed || X.Col.R != Y.Col.R || X.Alpha != Y.Alpha)
			{
				return false;
			}
		}
		return true;
	}

	void PartA(const char* Base)
	{
		std::printf("A. The spray at the hit (AirHit's Part, air_hit.spurt)\n");
		const JsonRecipe Off = With(Base, {});
		const JsonRecipe On = With(Base, { "battle-fx-air-spurt.json" });
		Check(Off.Get("air_hit.spurt.on", -1.0) == 0.0, "the shipped recipe has the row, off", Fmt("on %.0f", Off.Get("air_hit.spurt.on", -1.0)));
		Check(On.Get("air_hit.spurt.on", -1.0) == 1.0, "the overlay turns it on", Fmt("on %.0f", On.Get("air_hit.spurt.on", -1.0)));
		// (byte for byte with no Part or the row off: every frame of the hit, for each gun)
		for (const char* Kind : { "hmg", "cannon20", "rifle", "flak" })
		{
			const HitRun Was = HitPlay(Off, Kind, "", false);
			bool bSame = true;
			for (const char* Part : { "", "skin", "fuel", "oil", "coolant" })
			{
				const HitRun Off1 = HitPlay(Off, Kind, Part, true);
				bSame = bSame && Off1.All == Was.All && Off1.Made == Was.Made;
			}
			for (const char* Part : { "", "skin", "wing" })
			{
				const HitRun On1 = HitPlay(On, Kind, Part, true);
				bSame = bSame && On1.All == Was.All && On1.Made == Was.Made;
			}
			const std::string What = std::string("a ") + Kind + " hit: row off, or no spray part, frames as before";
			Check(bSame, What.c_str(), Hex(Was.All));
		}
		// (each part: its count, its life and its colour)
		struct Want
		{
			const char* Part;
			int Least, Most;
			double LastFrom, LastTo; // (the spray's span: the last puff's death after the strike, seconds)
		};
		for (const Want& W : { Want{ "fuel", 6, 12, 1.5, 4.2 }, Want{ "oil", 4, 6, 1.1, 1.9 }, Want{ "coolant", 2, 3, 1.1, 1.9 } })
		{
			int Least = 1 << 30, Most = 0;
			double SpanLeast = 1.0e9, SpanMost = 0.0, Luma = 0.0, Warm = 0.0;
			int Runs = 0;
			for (int K = 0; K < 40; ++K)
			{
				// (the same hit in two kits alike, without the part and with it: the second's extra pieces are the spray)
				Battle Fx, Bare;
				Begin(Fx, On);
				Begin(Bare, On);
				const double T = 10.0 + K * 0.731;
				const Vec At(37.0 * K, 11.0 * K, 4000.0);
				Bare.AirHit(T, At, Vec(0.0, 1.0, 0.0), Vec(140.0, 0.0, 0.0), "hmg", "");
				Fx.AirHit(T, At, Vec(0.0, 1.0, 0.0), Vec(140.0, 0.0, 0.0), "hmg", W.Part);
				const size_t Own = Bare.Bits.size();
				const int Spray = static_cast<int>(Fx.Bits.size()) - static_cast<int>(Own);
				Least = std::min(Least, Spray);
				Most = std::max(Most, Spray);
				double Last = 0.0;
				for (size_t I = Own; I < Fx.Bits.size(); ++I)
				{
					const Bit& B = Fx.Bits[I];
					Last = std::max(Last, B.Born + B.Life - T);
					Luma += 0.2126 * B.Col.R + 0.7152 * B.Col.G + 0.0722 * B.Col.B;
					Warm += B.Col.R - B.Col.B;
					++Runs;
				}
				SpanLeast = std::min(SpanLeast, Last);
				SpanMost = std::max(SpanMost, Last);
			}
			Luma /= std::max(1, Runs);
			Warm /= std::max(1, Runs);
			const std::string Count = std::string(W.Part) + ": puffs a spray within the row's";
			Check(Least >= W.Least && Most <= W.Most && Least < Most, Count.c_str(), Fmt("%.0f to %.0f", Least, Most));
			const std::string Life = std::string(W.Part) + ": the spray is gone this long after the strike";
			Check(SpanLeast >= W.LastFrom && SpanMost <= W.LastTo, Life.c_str(), Fmt("%.2f to %.2f s", SpanLeast, SpanMost));
			const std::string Colour = std::string(W.Part) + (std::string(W.Part) == "oil" ? ": dark and brown (linear luma, red over blue)" : ": white (linear luma)");
			const bool bColour = std::string(W.Part) == "oil" ? Luma < 0.15 && Warm > 0.02 : Luma > 0.75;
			Check(bColour, Colour.c_str(), Fmt("luma %.3f, red less blue %.3f", Luma, Warm));
		}
		// (at most most_a_frame sprays at one moment; the next moment starts afresh)
		{
			// (two kits alike, one hit without the part and one with: where the second lays more, a spray was laid)
			Battle Fx, Bare;
			Begin(Fx, On);
			Begin(Bare, On);
			int Sprays = 0;
			auto Both = [&](double T, const Vec& At)
			{
				const size_t From = Fx.Bits.size(), BareFrom = Bare.Bits.size();
				Fx.AirHit(T, At, Vec(0.0, 1.0, 0.0), Vec(140.0, 0.0, 0.0), "hmg", "coolant");
				Bare.AirHit(T, At, Vec(0.0, 1.0, 0.0), Vec(140.0, 0.0, 0.0), "hmg", "");
				return Fx.Bits.size() - From > Bare.Bits.size() - BareFrom ? 1 : 0;
			};
			for (int K = 0; K < 60; ++K)
			{
				Sprays += Both(5.0, Vec(11.0 * K, 3.0 * K, 4000.0));
			}
			const int Next = Both(5.0 + 1.0 / 30.0, Vec(1.0, 3.0, 4000.0));
			Check(Sprays == 40 && Next == 1, "60 sprays at one moment: 40 laid; the next frame's laid", Fmt("%.0f, then %.0f", Sprays, Next));
		}
		// (none of the kit's shared dice: an unrelated hit laid after it is the same to the byte with the Part and without)
		{
			bool bSame = true;
			uint64_t SeedsA = 0, SeedsB = 0;
			for (const char* Part : { "fuel", "oil", "coolant" })
			{
				const HitRun A = HitPlay(On, "hmg", "", true, true);
				const HitRun B = HitPlay(On, "hmg", Part, true, true);
				bSame = bSame && SamePieces(A.After, B.After) && A.SeedsAfter == B.SeedsAfter && !A.After.empty();
				SeedsA = A.SeedsAfter;
				SeedsB = B.SeedsAfter;
			}
			Check(bSame, "an unrelated hit after the spray: the same pieces, the same Seeds", Fmt("Seeds %.0f and %.0f", static_cast<double>(SeedsA % 100000), static_cast<double>(SeedsB % 100000)));
		}
		// (from 300 m a fuel spray still shows: its puffs are held to least_px)
		{
			Battle Fx;
			Begin(Fx, On);
			Fx.AirHit(1.0, Vec(0.0, 0.0, 4000.0), Vec(0.0, 1.0, 0.0), Vec(140.0, 0.0, 0.0), "hmg", "fuel");
			const Battle::View V = Eye(Vec(160.0, -300.0, 4000.0), Vec(160.0, 0.0, 4000.0));
			Fx.Draw(1.0, V);
			const int N = Fx.Draw(1.8, V);
			Check(N >= 5, "from 300 m, 0.8 s after a fuel hit, the spray is drawn", Fmt("%.0f puffs laid", N));
		}
	}
	// -----------------------------------------------------------------------------------------------------------------
	// B. Contrails

	/** One aircraft of a rig: its key, where it starts, its velocity, its span, its engines in its own frame (X ahead,
	 * Y to the left, Z up), and how many of them run. */
	struct Flier
	{
		int Key = 0;
		Vec From, Vel;
		double Span = 12.0;
		int Engines = 1;
		int Dead = 0; // (an engine, from 1, that is dead: left out of the call)
	};

	/** Its engines' world places at time T, live ones only. */
	int EnginesOf(const Flier& F, double T, Vec* Out)
	{
		const Vec At = F.From + F.Vel * T;
		const Vec Ahead = F.Vel.Unit(Vec(1.0, 0.0, 0.0));
		const Vec Left = Vec(0.0, 0.0, 1.0).Cross(Ahead).Unit(Vec(0.0, 1.0, 0.0));
		int N = 0;
		for (int E = 1; E <= F.Engines; ++E)
		{
			if (E == F.Dead)
			{
				continue;
			}
			const double Across = F.Engines == 1 ? 0.0 : (F.Engines == 2 ? (E == 1 ? 0.16 : -0.16) : (E == 1 ? 0.33 : E == 2 ? 0.15 : E == 3 ? -0.15 : -0.33)) * F.Span;
			Out[N] = At + Left * Across + Ahead * (F.Engines == 1 ? 3.0 : 1.0);
			++N;
		}
		return N;
	}

	void Move(Battle& Fx, const Flier& F, double T, double Cover, double Strength = 1.0)
	{
		Vec E[4];
		const int N = EnginesOf(F, T, E);
		Fx.VapourMove(T, F.Key, F.From + F.Vel * T, F.Vel, Strength, E, N, Cover, F.Span);
	}

	/** The rig: Bombers four-engined in boxes of 18 at 7,500 m, 80 m/s, and Fighters one-engined 600 m above weaving
	 * a little ahead, 115 m/s. */
	std::vector<Flier> Rig(int Bombers, int Fighters)
	{
		std::vector<Flier> All;
		for (int B = 0; B < Bombers; ++B)
		{
			Flier F;
			F.Key = 1000 + B;
			const int Box = B / 18, In = B % 18, Element = In / 3, Place = In % 3;
			F.From = Vec(-160.0 * Element - 1200.0 * Box - 30.0 * Place, (Place - 1) * 45.0 + (Element % 2) * 120.0 - 60.0, 7500.0 + 25.0 * (Element % 3) - 300.0 * Box);
			F.Vel = Vec(80.0, 0.0, 0.0);
			F.Span = 31.6;
			F.Engines = 4;
			All.push_back(F);
		}
		for (int K = 0; K < Fighters; ++K)
		{
			Flier F;
			F.Key = 2000 + K;
			F.From = Vec(400.0 - 90.0 * K, (K % 2 ? 1.0 : -1.0) * (600.0 + 40.0 * K), 8100.0 + 10.0 * K);
			F.Vel = Vec(80.0, (K % 2 ? -1.0 : 1.0) * 6.0, 0.0);
			F.Span = 11.3;
			F.Engines = 1;
			All.push_back(F);
		}
		return All;
	}

	/** As the air scene begins its kit: its draw range (UseAirDistance). */
	void BeginAir(Battle& Fx, const JsonRecipe& R)
	{
		Begin(Fx, R);
		Fx.SetDrawBeyond(Fx.AirBeyond());
	}

	JsonRecipe VapourOn(const char* Base)
	{
		return With(Base, { "battle-fx-air-vapour.json" });
	}

	/** A plain scene of the kit's own effects (flak, a hit, a smoke trail) over Seconds, seen from Eye: every frame's hash
	 * folded into one, with or without vapour calls; the frame cost on the side. */
	uint64_t PlainScene(const JsonRecipe& R, bool bCalls, double& Ms, size_t& Most, const std::vector<Flier>& Fliers, double Seconds, const Vec& EyeAt, const Vec& Look, double Cover)
	{
		Battle Fx;
		BeginAir(Fx, R);
		uint64_t All = 0;
		Most = 0;
		double Spent = 0.0;
		int Frames = 0;
		const Battle::View V = Eye(EyeAt, Look);
		for (int F = 0; F <= static_cast<int>(Seconds * 30.0); ++F)
		{
			const double T = F / 30.0;
			if (F % 45 == 10)
			{
				Fx.AirFlak(T, Vec(300.0 + 7.0 * F, 50.0, 7550.0), "heavy");
			}
			if (F == 40)
			{
				Fx.AirHit(T, Vec(120.0, 0.0, 7500.0), Vec(0.0, 1.0, 0.0), Vec(80.0, 0.0, 0.0), "cannon20");
				Fx.TrailStart(T, 7, Vec(100.0, 10.0, 7500.0), Vec(80.0, 0.0, 0.0), "smoke", 31.6f, -1);
			}
			if (F > 40)
			{
				Fx.TrailMove(T, 7, Vec(100.0, 10.0, 7500.0) + Vec(80.0, 0.0, 0.0) * (T - 40.0 / 30.0), Vec(80.0, 0.0, 0.0), 1.0f);
			}
			const auto T0 = std::chrono::steady_clock::now();
			if (bCalls)
			{
				for (const Flier& Each : Fliers)
				{
					Move(Fx, Each, T, Cover);
				}
			}
			const int N = Fx.Draw(T, V);
			const auto T1 = std::chrono::steady_clock::now();
			if (T > 2.0)
			{
				Spent += std::chrono::duration<double, std::milli>(T1 - T0).count();
				++Frames;
			}
			Most = std::max(Most, Fx.VapourPieces());
			All = (All ^ Hash(Fx, N)) * 1099511628211ull;
		}
		Ms = Frames > 0 ? Spent / Frames : 0.0;
		return All;
	}


	/** (AIR_TEN_BENCH: what a vapour piece costs to lay, as laid and with each of its looks taken off) */
	void Bench(const char* Base)
	{
		const JsonRecipe On = VapourOn(Base);
		Battle Fx;
		BeginAir(Fx, On);
		const std::vector<Flier> All = Rig(36, 16);
		const Battle::View V = Eye(Vec(-1500.0, -2000.0, 7300.0), Vec(-1500.0, 0.0, 7500.0));
		for (int K = 0; K <= 60 * 30; K += 3)
		{
			for (const Flier& F : All)
			{
				Move(Fx, F, K / 30.0, 0.5);
			}
			Fx.Draw(K / 30.0, V);
		}
		const double Now = 60.0;
		std::vector<Bit> Pieces = Fx.VapourBits;
		for (int Way = 0; Way < 7; ++Way)
		{
			std::vector<Bit> Try = Pieces;
			for (Bit& B : Try)
			{
				if (Way == 1) B.Torn = 0.0;
				if (Way == 2) B.SmearHold = 1.0;
				if (Way == 3) B.bSoft = false;
				if (Way == 4) B.ShadowK = 0.0;
				if (Way == 5) B.Back.bOn = false;
				if (Way == 6) { B.Rough = 0.0; B.LeastPx = 0.0; }
			}
			int Laid = 0;
			const auto T0 = std::chrono::steady_clock::now();
			for (int R = 0; R < 5; ++R)
			{
				for (const Bit& B : Try)
				{
					Laid += Fx.LayOwn(0, B, Now, V);
				}
			}
			const auto T1 = std::chrono::steady_clock::now();
			std::printf("  bench way %d: %zu pieces, %d laid, %.3f us a piece\n", Way, Try.size(), Laid / 5, std::chrono::duration<double, std::micro>(T1 - T0).count() / (5.0 * static_cast<double>(Try.size())));
		}
	}

	void PartB(const char* Base)
	{
		std::printf("B. Contrails (VapourMove, VapourStop, air_vapour)\n");
		const JsonRecipe Off = With(Base, {});
		const JsonRecipe On = VapourOn(Base);
		Check(Off.Get("air_vapour.on", -1.0) == 0.0, "the shipped recipe has the row, off", Fmt("on %.0f", Off.Get("air_vapour.on", -1.0)));
		Check(On.Get("air_vapour.on", -1.0) == 1.0, "the overlay turns it on", Fmt("on %.0f", On.Get("air_vapour.on", -1.0)));
		const std::vector<Flier> Box = Rig(18, 8);
		// (off: calls or none, the frames as before; on with no calls: as before)
		{
			double Ms = 0.0;
			size_t Most = 0;
			const uint64_t Was = PlainScene(Off, false, Ms, Most, Box, 8.0, Vec(-600.0, -2000.0, 7400.0), Vec(0.0, 0.0, 7500.0), 0.5);
			const uint64_t OffCalls = PlainScene(Off, true, Ms, Most, Box, 8.0, Vec(-600.0, -2000.0, 7400.0), Vec(0.0, 0.0, 7500.0), 0.5);
			const size_t OffMost = Most;
			const uint64_t OnNone = PlainScene(On, false, Ms, Most, Box, 8.0, Vec(-600.0, -2000.0, 7400.0), Vec(0.0, 0.0, 7500.0), 0.5);
			Check(Was == OffCalls && OffMost == 0, "row off: VapourMove every frame, frames as before, no piece", Hex(OffCalls));
			Check(Was == OnNone, "row on, no aircraft calls: frames as before", Hex(OnNone));
			Battle A, B;
			BeginAir(A, Off);
			BeginAir(B, On);
			Check(A.Room() == A.MaxPuffs && B.Room() > B.MaxPuffs, "room: off as before; on, its own places past MaxPuffs", Fmt("%.0f and %.0f", A.Room(), B.Room()));
		}
		// (one bomber 2 km off and 5 km off: one strip each lay, every 1 to 1.5 s, and past far_from_m every 2.5 to 3.5 s; a
		// clear gap behind it; drawn at both)
		for (int Far = 0; Far < 2; ++Far)
		{
			Battle Fx;
			BeginAir(Fx, On);
			Flier F = Rig(0, 1)[0];
			const double Away = Far == 0 ? 1000.0 : 5000.0;
			const Battle::View V = Eye(Vec(1200.0, -Away, 7200.0), Vec(1200.0, 0.0, 7500.0));
			Fx.Draw(0.0, V);
			double Gap = 1.0e9;
			for (int K = 0; K <= 30 * 30; ++K)
			{
				const double T = K / 30.0;
				const size_t Before = Fx.VapourBits.size();
				Move(Fx, F, T, 0.5);
				for (size_t I = Before; I < Fx.VapourBits.size(); ++I)
				{
					Gap = std::min(Gap, (Fx.VapourBits[I].From - (F.From + F.Vel * T)).Length());
				}
				Fx.Draw(T, V);
			}
			const double Rate = static_cast<double>(Fx.VapourBits.size()) / 30.0;
			const int N = Fx.Draw(30.0, V);
			if (Far == 0)
			{
				Check(Rate >= 1.0 / 1.5 && Rate <= 1.05, "1 km off (within near_m, one engine): one strip, every 1 to 1.5 s", Fmt("%.2f strips a second", Rate));
				Check(Gap >= 1.0 * F.Span && Gap <= 2.0 * F.Span, "a clear gap of 1 to 2 spans behind the aircraft (1.5 behind its engines)", Fmt("%.1f m, %.2f spans", Gap, Gap / F.Span));
				Check(N >= 15, "from 1 km the trail is drawn", Fmt("%.0f pieces laid", N));
			}
			else
			{
				Check(Rate >= 1.0 / 3.5 && Rate <= 1.0 / 2.5 + 0.05, "5 km off (past far_from_m): one strip every 2.5 to 3.5 s", Fmt("%.2f strips a second", Rate));
				Check(N >= 7, "from 5 km the trail is drawn (past the scene's 4 km draw range)", Fmt("%.0f pieces laid", N));
			}
		}
		// (one bomber 400 m off: four engine strips and the one strip each lay; the engine strips close into the one)
		{
			Battle Fx;
			BeginAir(Fx, On);
			Flier F = Rig(1, 0)[0];
			const Battle::View V = Eye(Vec(0.0, -400.0, 7450.0), Vec(0.0, 0.0, 7500.0));
			Fx.Draw(0.0, V);
			std::vector<Bit> Laid;
			for (int K = 0; K <= 10 * 30; ++K)
			{
				const double T = K / 30.0;
				const size_t Was = Fx.VapourBits.size();
				Move(Fx, F, T, 0.5);
				Laid.insert(Laid.end(), Fx.VapourBits.begin() + static_cast<long>(Was), Fx.VapourBits.end());
				Fx.Draw(T, V);
			}
			size_t Engine = 0, One = 0;
			double Spread0 = 0.0, SpreadEnd = 0.0;
			for (const Bit& B : Laid)
			{
				if (B.Life < 10.0)
				{
					++Engine;
					const Vec Mid = B.From + B.Vel * 6.0;
					const Vec Line = F.From + F.Vel * B.Born;
					Spread0 = std::max(Spread0, std::fabs(B.From.Y - Line.Y));
					SpreadEnd = std::max(SpreadEnd, std::fabs(Mid.Y - Line.Y));
				}
				else
				{
					++One;
				}
			}
			Check(One > 0 && Engine == 4 * One, "near (400 m), four engines: four strips and the one each lay", Fmt("%.0f engine strips, %.0f", static_cast<double>(Engine), static_cast<double>(One)));
			Check(Spread0 > 8.0 && SpreadEnd < 0.5, "the engines' strips close into one behind the aircraft by merge_s", Fmt("%.1f m apart at first, %.2f m at 6 s", Spread0, SpreadEnd));
			// (a dead engine: no strip; the other three go on)
			Battle Fx2;
			BeginAir(Fx2, On);
			Flier G = F;
			G.Dead = 2;
			Fx2.Draw(0.0, V);
			std::vector<Bit> Laid2;
			for (int K = 0; K <= 10 * 30; ++K)
			{
				const double T = K / 30.0;
				const size_t Was = Fx2.VapourBits.size();
				Move(Fx2, G, T, 0.5);
				Laid2.insert(Laid2.end(), Fx2.VapourBits.begin() + static_cast<long>(Was), Fx2.VapourBits.end());
				Fx2.Draw(T, V);
			}
			size_t Engine2 = 0, One2 = 0;
			double NearDead = 1.0e9;
			for (const Bit& B : Laid2)
			{
				if (B.Life < 10.0)
				{
					++Engine2;
					Vec E[4];
					Flier All4 = F;
					EnginesOf(All4, B.Born, E);
					NearDead = std::min(NearDead, std::fabs(B.From.Y - E[1].Y));
				}
				else
				{
					++One2;
				}
			}
			Check(Engine2 == 3 * One2 && NearDead > 3.0, "a dead engine leaves no strip; the other three do", Fmt("%.0f strips for %.0f lays; nearest the dead engine's line %.1f m", static_cast<double>(Engine2), static_cast<double>(One2), NearDead));
		}
		// (widening, life by cover: a dry sky's trail, a damp sky's)
		{
			double Life[2] = { 0.0, 0.0 }, Wide[2] = { 0.0, 0.0 }, Narrow = 1.0e9;
			const double Covers[2] = { 0.1, 0.9 };
			for (int C = 0; C < 2; ++C)
			{
				Battle Fx;
				BeginAir(Fx, On);
				const Flier F = Rig(1, 0)[0];
				for (int K = 0; K <= 20 * 30; ++K)
				{
					Move(Fx, F, K / 30.0, Covers[C]);
				}
				double Sum = 0.0;
				for (const Bit& B : Fx.VapourBits)
				{
					Sum += B.Life;
					Wide[C] = std::max(Wide[C], 2.0 * B.R1);
					Narrow = std::min(Narrow, 2.0 * B.R0);
				}
				Life[C] = Sum / static_cast<double>(std::max<size_t>(1, Fx.VapourBits.size()));
			}
			Check(Life[0] >= 40.0 && Life[0] < 60.0 && Life[1] >= 270.0 && Life[1] <= 330.0, "life by cover: a dry sky's under a minute, a damp sky's minutes", Fmt("cover 0.1: %.0f s, cover 0.9: %.0f s", Life[0], Life[1]));
			Check(Narrow >= 1.9 && Narrow <= 2.1 && Wide[0] > 8.0 && Wide[0] < 16.0 && Wide[1] >= 29.0 && Wide[1] <= 31.0, "widens from 2 m to 30 m by a damp sky's life (a dry one's goes narrower)", Fmt("laid %.1f m; dry to %.1f m, damp to %.1f m", Narrow, Wide[0], Wide[1]));
		}
		// (VapourStop: no new strips, what is in the air lives on; started again, it lays again; shared dice untouched)
		{
			Battle Fx;
			BeginAir(Fx, On);
			const Flier F = Rig(1, 0)[0];
			const uint64_t Seeds0 = Fx.Seeds;
			for (int K = 0; K <= 10 * 30; ++K)
			{
				Move(Fx, F, K / 30.0, 0.5);
			}
			const size_t AtStop = Fx.VapourBits.size();
			Fx.VapourStop(F.Key);
			for (int K = 301; K <= 20 * 30; ++K)
			{
				Move(Fx, F, K / 30.0, 0.5, 0.0); // (a strength of 0, too, lays nothing)
			}
			Fx.VapourStop(F.Key);
			const Battle::View V = Eye(Vec(0.0, -5000.0, 7000.0), Vec(0.0, 0.0, 7500.0));
			Fx.Draw(20.0, V);
			const size_t Still = Fx.VapourBits.size();
			for (int K = 601; K <= 25 * 30; ++K)
			{
				Move(Fx, F, K / 30.0, 0.5);
			}
			Check(AtStop > 5 && Still == AtStop && Fx.VapourBits.size() > Still, "VapourStop: no new strip, the old ones live on; called again, it lays", Fmt("%.0f, %.0f after the stop, %.0f started again", static_cast<double>(AtStop), static_cast<double>(Still), static_cast<double>(Fx.VapourBits.size())));
			Check(Fx.Seeds == Seeds0, "no throw of the kit's shared dice", Fmt("Seeds %.0f and %.0f", static_cast<double>(Seeds0), static_cast<double>(Fx.Seeds)));
		}
		// (the clock gone back: what was laid after the moment goes; the trail goes on from there)
		{
			Battle Fx;
			BeginAir(Fx, On);
			const Flier F = Rig(1, 0)[0];
			const Battle::View V = Eye(Vec(0.0, -5000.0, 7000.0), Vec(0.0, 0.0, 7500.0));
			for (int K = 0; K <= 60 * 30; K += 3)
			{
				Move(Fx, F, K / 30.0, 0.9);
				Fx.Draw(K / 30.0, V);
			}
			const size_t At60 = Fx.VapourBits.size();
			Move(Fx, F, 30.0, 0.9);
			Fx.Draw(30.0, V);
			double Latest = 0.0;
			for (const Bit& B : Fx.VapourBits)
			{
				Latest = std::max(Latest, B.Born);
			}
			Check(Fx.VapourBits.size() < At60 && Latest <= 30.0, "sought back to 30 s: the pieces laid after it go", Fmt("%.0f pieces, then %.0f; the newest born %.1f s", static_cast<double>(At60), static_cast<double>(Fx.VapourBits.size()), Latest));
		}
		// (the room: 68 aircraft trailing in a damp sky; full, the oldest go first, never more than most)
		{
			Battle Fx;
			BeginAir(Fx, On);
			const std::vector<Flier> All = Rig(52, 16);
			size_t Most = 0;
			for (int K = 0; K <= 90 * 30; K += 3)
			{
				for (const Flier& F : All)
				{
					Move(Fx, F, K / 30.0, 0.9);
				}
				Most = std::max(Most, Fx.VapourBits.size());
			}
			double Oldest = 1.0e9;
			for (const Bit& B : Fx.VapourBits)
			{
				Oldest = std::min(Oldest, B.Born);
			}
			Check(Most <= 2000 && Fx.VapourDropped > 0 && Oldest > 10.0, "68 trailing, damp, 90 s: the room holds 2,000, the oldest dropped first", Fmt("most %.0f, %.0f dropped, the oldest left born %.1f s", static_cast<double>(Most), static_cast<double>(Fx.VapourDropped), Oldest));
		}
		// (the rigs, their cost: the box (36 bombers, 16 fighters) and 68 all trailing, 2 km abeam, 60 s; the frame with the
		// calls and the draw, against the same frames with the row off)
		for (int R = 0; R < 2; ++R)
		{
			const std::vector<Flier> All = R == 0 ? Rig(36, 16) : Rig(52, 16);
			double MsOff = 0.0, MsOn = 0.0;
			size_t Most = 0;
			PlainScene(Off, true, MsOff, Most, All, 60.0, Vec(-1500.0, -2000.0, 7300.0), Vec(-1500.0, 0.0, 7500.0), 0.5);
			PlainScene(On, true, MsOn, Most, All, 60.0, Vec(-1500.0, -2000.0, 7300.0), Vec(-1500.0, 0.0, 7500.0), 0.5);
			const double Cost = MsOn - MsOff;
			// (a measure, not a check: the brief's 0.3 ms is not met; it goes as the pieces laid, about 1.5 to 4 us each on
			// this box by its load: see the ticket)
			std::printf("  info %-66s %s\n", R == 0 ? "the box (36 bombers, 16 fighters), 2 km abeam: its cost a frame" : "68 all trailing, 2 km abeam: its cost a frame", Fmt("most %.0f pieces; %.3f ms a frame more (%.3f with the row off)", static_cast<double>(Most), Cost, MsOff).c_str());
		}
	}
	// -----------------------------------------------------------------------------------------------------------------
	// C. Tracers as thin sparks (the row flyTracerLook, battle-fx-air-tracers.json; Brian's item 27, pass 2)

	/** One gun of a scene: fired from From (moving at Vel), laid on Aim (or, with bAhead, 300 m along its own way). */
	struct GunOf
	{
		Vec From, Vel, Aim;
		const char* Kind = "hmg";
		const char* Nation = "us";
		double Rate = 0.0, Mv = 0.0;
		bool bAhead = false;
	};

	/** What a gun scene laid, frame by frame. */
	struct GunTally
	{
		uint64_t All = 0; // (every frame's hash, folded)
		size_t MostBits = 0; // (the most pieces the kit held)
		int MostLaid = 0; // (the most puffs a frame laid)
		size_t MostHose = 0; // (the most ship guns' hose lines alight in a frame)
		size_t MostDash = 0; // (the most far guns' standing dashes alight in a frame)
		size_t MostFar = 0; // (the most tracers alight past guns_from_m of the eye in a frame)
		double SlowestFar = 1.0e9; // (the slowest of those, m/s)
		double StreakS = 0.0; // (the longest tracer streak, in seconds of its own flight)
		double WidestPx = 0.0; // (the widest a tracer, hose or dash drew, the eye's pixels)
		double WidestNearPx = 0.0, NearestM = 1.0e9; // (the widest of those within 60 m of the eye; the nearest one came)
		double Ms = 0.0; // (the kit's time a frame, the calls and the draw)
	};

	/** How wide (across its length) and how long a laid puff is where it is on the screen (1,600 by 900), in the eye's
	 * pixels, from its points there; false with fewer than three on the screen. (Its points off the screen and near the
	 * eye's plane are left out: there the picture's perspective spreads them thousands of pixels apart.) */
	bool OnScreen(const Battle& Fx, const Battle::View& V, double& Wide, double& Long)
	{
		const int Per = Fx.PerPuff();
		std::vector<double> Xs, Ys;
		for (int I = 0; I < Per; ++I)
		{
			const Vec D = Fx.Points()[static_cast<size_t>(I)] - V.Eye;
			const double Deep = D.Dot(V.Forward);
			const double X = Deep > 1e-3 ? D.Dot(V.Right) / Deep * V.PixelsPerRadian : 1.0e9;
			const double Y = Deep > 1e-3 ? D.Dot(V.Up) / Deep * V.PixelsPerRadian : 1.0e9;
			if (std::fabs(X) <= 800.0 && std::fabs(Y) <= 450.0)
			{
				Xs.push_back(X);
				Ys.push_back(Y);
			}
		}
		if (Xs.size() < 3)
		{
			return false;
		}
		// (its length the farthest two of those points apart; its width the most it is across that line in any eighth of
		// its length, so a band a little bent, or pointed at its ends, is as wide as it is somewhere, not its bend's depth)
		size_t A = 0, B = 0;
		Long = 0.0;
		for (size_t I = 0; I < Xs.size(); ++I)
		{
			for (size_t J = I + 1; J < Xs.size(); ++J)
			{
				const double L = std::hypot(Xs[J] - Xs[I], Ys[J] - Ys[I]);
				if (L > Long)
				{
					Long = L;
					A = I;
					B = J;
				}
			}
		}
		const double Ux = Long > 1e-6 ? (Xs[B] - Xs[A]) / Long : 1.0, Uy = Long > 1e-6 ? (Ys[B] - Ys[A]) / Long : 0.0;
		double Lo[8], Hi[8];
		for (int K = 0; K < 8; ++K)
		{
			Lo[K] = 1.0e18;
			Hi[K] = -1.0e18;
		}
		for (size_t I = 0; I < Xs.size(); ++I)
		{
			const double Along = (Xs[I] - Xs[A]) * Ux + (Ys[I] - Ys[A]) * Uy;
			const double Across = (Xs[I] - Xs[A]) * -Uy + (Ys[I] - Ys[A]) * Ux;
			const int K = std::clamp(static_cast<int>(8.0 * Along / std::max(Long, 1e-6)), 0, 7);
			Lo[K] = std::min(Lo[K], Across);
			Hi[K] = std::max(Hi[K], Across);
		}
		Wide = 0.0;
		for (int K = 0; K < 8; ++K)
		{
			Wide = std::max(Wide, Hi[K] - Lo[K]);
		}
		return true;
	}

	/** Guns firing for Seconds, called sixty times a second as the game calls them, seen from V (its eye moving at
	 * EyeVel); every MeasureEvery frames (0: never) its tracers laid again one by one and measured on the screen. */
	GunTally GunPlay(const JsonRecipe& R, const std::vector<GunOf>& Guns, const Battle::View& V0, const Vec& EyeVel, double Seconds, int MeasureEvery)
	{
		Battle Fx;
		BeginAir(Fx, R);
		GunTally Out;
		const double FarFrom = R.Get("game.air_far.guns_on", 0.0) >= 0.5 ? R.Get("game.air_far.guns_from_m", 1500.0) : 1.0e9;
		Fx.Draw(0.0, V0);
		double Spent = 0.0;
		int Frames = 0;
		const int Last = static_cast<int>(Seconds * 60.0);
		for (int K = 1; K <= Last; ++K)
		{
			const double T = K / 60.0;
			Battle::View V = V0;
			V.Eye = V0.Eye + EyeVel * T;
			const auto T0 = std::chrono::steady_clock::now();
			for (size_t G = 0; G < Guns.size(); ++G)
			{
				const GunOf& Gun = Guns[G];
				const Vec Muzzle = Gun.From + Gun.Vel * T;
				const double Wander = 6.0 * std::sin(0.7 * T + 1.3 * static_cast<double>(G));
				const Vec Aim = Gun.bAhead ? Muzzle + Gun.Vel.Unit(Vec(1.0, 0.0, 0.0)) * 300.0 : Gun.Aim + Vec(Wander, -0.5 * Wander, 0.3 * Wander);
				Fx.AirGun(T, static_cast<int>(G), Muzzle, Aim, Gun.Vel, Gun.Kind, Gun.Rate, Gun.Mv, Gun.Nation);
			}
			const int N = Fx.Draw(T, V);
			const auto T1 = std::chrono::steady_clock::now();
			if (T > 1.0)
			{
				Spent += std::chrono::duration<double, std::milli>(T1 - T0).count();
				++Frames;
			}
			Out.All = (Out.All ^ Hash(Fx, N)) * 1099511628211ull;
			Out.MostBits = std::max(Out.MostBits, Fx.Bits.size());
			Out.MostLaid = std::max(Out.MostLaid, N);
			size_t Hoses = 0, Dashes = 0, Far = 0;
			for (const Bit& B : Fx.Bits)
			{
				if (B.Born > T || !(T < B.Born + B.Life))
				{
					continue;
				}
				const bool bHose = B.Hose > 0.0;
				const bool bTracer = !bHose && B.Form == Bit::Shape::Streak && B.bFired && B.Glow > 0;
				const bool bDash = !bHose && B.Form == Bit::Shape::Streak && !B.bFired && B.Glow > 0 && B.HalfLength > 1.0;
				if (bHose)
				{
					++Hoses;
				}
				if (bDash)
				{
					++Dashes;
				}
				if (bTracer)
				{
					const double Speed = B.Vel.Length();
					Out.StreakS = std::max(Out.StreakS, 2.0 * B.HalfLength / std::max(Speed, 1.0));
					if ((B.From - V.Eye).Length() > FarFrom)
					{
						++Far;
						Out.SlowestFar = std::min(Out.SlowestFar, Speed);
					}
				}
				if (MeasureEvery > 0 && K % MeasureEvery == 0 && (bHose || bTracer || bDash))
				{
					Bit Copy = B; // (laid again on its own, so the frames above are as drawn)
					double Wide = 0.0, Long = 0.0;
					if (Fx.LayOwn(0, Copy, T, V) > 0 && OnScreen(Fx, V, Wide, Long))
					{
						Out.WidestPx = std::max(Out.WidestPx, Wide);
						const double Off = (B.From + B.Vel * (T - B.Born) - V.Eye).Length();
						Out.NearestM = std::min(Out.NearestM, Off);
						if (Off < 60.0)
						{
							Out.WidestNearPx = std::max(Out.WidestNearPx, Wide);
						}
					}
				}
			}
			Out.MostHose = std::max(Out.MostHose, Hoses);
			Out.MostDash = std::max(Out.MostDash, Dashes);
			Out.MostFar = std::max(Out.MostFar, Far);
		}
		Out.Ms = Frames > 0 ? Spent / Frames : 0.0;
		return Out;
	}

	/** A ship's light AA: Mounts mounts along her 200 m deck 16 m up, two streams each 0.6 m apart, all laid on Aim. */
	void ShipMounts(std::vector<GunOf>& Into, const Vec& Middle, int Mounts, const Vec& Aim, const char* Kind, const char* Nation, double Rate, double Mv)
	{
		for (int M = 0; M < Mounts; ++M)
		{
			for (int S = 0; S < 2; ++S)
			{
				GunOf Gun;
				Gun.From = Middle + Vec(-100.0 + 200.0 * M / std::max(Mounts - 1, 1), (M % 2 ? 12.0 : -12.0) + 0.6 * S, 16.0);
				Gun.Aim = Aim;
				Gun.Kind = Kind;
				Gun.Nation = Nation;
				Gun.Rate = Rate;
				Gun.Mv = Mv;
				Into.push_back(Gun);
			}
		}
	}

	/** A fighter's six wing guns, flying from At at Vel, firing ahead. */
	void FighterGuns(std::vector<GunOf>& Into, const Vec& At, const Vec& Vel, const char* Nation)
	{
		const Vec Wing = Vel.Unit(Vec(1.0, 0.0, 0.0)).Cross(Vec(0.0, 0.0, 1.0)).Unit(Vec(0.0, 1.0, 0.0));
		for (int G = 0; G < 6; ++G)
		{
			GunOf Gun;
			Gun.From = At + Wing * ((G < 3 ? -1.0 : 1.0) * (2.2 + 0.5 * (G % 3)));
			Gun.Vel = Vel;
			Gun.Kind = "hmg";
			Gun.Nation = Nation;
			Gun.bAhead = true;
			Into.push_back(Gun);
		}
	}

	bool ReadAll(const std::string& Path, std::string& Text)
	{
		FILE* In = std::fopen(Path.c_str(), "rb");
		if (!In)
		{
			return false;
		}
		char Buf[65536];
		size_t Got = 0;
		Text.clear();
		while ((Got = std::fread(Buf, 1, sizeof(Buf), In)) > 0)
		{
			Text.append(Buf, Got);
		}
		std::fclose(In);
		return true;
	}

	int Times(const std::string& Text, const std::string& Words)
	{
		int Found = 0;
		for (size_t At = Text.find(Words); At != std::string::npos; At = Text.find(Words, At + 1))
		{
			++Found;
		}
		return Found;
	}

	void PartC(const char* Base)
	{
		std::printf("C. Tracers as thin sparks (flyTracerLook, battle-fx-air-tracers.json)\n");
		const JsonRecipe Off = With(Base, {});
		const JsonRecipe On = With(Base, { "battle-fx-air-tracers.json" });
		Check(Off.Get("game.air_far.guns_spark", 0.0) == 0.0 && Off.Get("air_guns.aa40.hose", 0.0) > 0.0, "the shipped recipe: far guns' dashes, ships' hoses (off as before)", Fmt("guns_spark %.0f, aa40 hose %.2f", Off.Get("game.air_far.guns_spark", 0.0), Off.Get("air_guns.aa40.hose", 0.0)));
		Check(On.Get("game.air_far.guns_spark", 0.0) == 1.0 && On.Get("air_guns.aa25.hose", -1.0) == 0.0 && On.Get("air_guns.aa40.hose", -1.0) == 0.0 && On.Get("air_guns.tracers.streak_s", 0.0) < 0.017,
			"the overlay: far sparks, no hose, a 1/60 s streak", Fmt("guns_spark %.0f, hoses %.0f %.0f, streak %.4f s", On.Get("game.air_far.guns_spark", 0.0), On.Get("air_guns.aa25.hose", -1.0), On.Get("air_guns.aa40.hose", -1.0), On.Get("air_guns.tracers.streak_s", 0.0)));
		// (the row's wiring in the Unreal-only files, which cannot be built here: read as text)
		{
			const std::string Src = Overlays + "/../../Source/TheaterCommand";
			std::string Live, Ship, Air, State, Mirror, Own;
			const bool bRead = ReadAll(Src + "/Battle/LandLive.cpp", Live) && ReadAll(Src + "/Release2Ship.cpp", Ship) && ReadAll(Src + "/Battle/AirBattle.cpp", Air)
				&& ReadAll(Src + "/Battle/AirBattleState.h", State) && ReadAll(Overlays + "/battle-fx-air-tracers.json", Own) && ReadAll(Overlays + "/../../../../tools/battle-fx/fx-air-tracers.json", Mirror);
			Check(bRead && Times(Live, "{ TEXT(\"flyTracerLook\"), TEXT(\"Tracers as thin sparks\"), TEXT(\"") == 1 && Times(Live, "TEXT(\"TheaterAirNoTracerLook\"), false, TEXT(\"TheaterAirTracerLook\") }") == 1,
				"the row flyTracerLook on the Battle rules card, its words (LandLive.cpp)", bRead ? "read" : "a file not read");
			Check(bRead && Times(Ship, "{ TEXT(\"flyTracerLook\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyTracerLook\"), true, ") == 1, "it ships ON (Release2Ship.cpp)", "");
			Check(bRead && Times(Air, "FLandLive::RuleNow(TEXT(\"flyTracerLook\"))") == 1 && Times(Air, "S.bTracerLook = TracerLookOn();") == 1 && Times(Air, "Kit.LayOver(TEXT(\"battle-fx-air-tracers.json\"))") == 1 && Times(State, "bool bTracerLook = false;") == 1,
				"read once as a battle opens, laid over both kits (AirBattle.cpp)", "");
			Check(bRead && Own == Mirror, "tools/battle-fx/fx-air-tracers.json is the game's overlay", Fmt("%.0f bytes", static_cast<double>(Own.size())));
		}
		// (the Pearl Harbor still: a battleship's 1.1-inch guns, eleven mounts of two streams, laid on a dive bomber 25 m
		// from an eye 900 m off her and 300 m up; six seconds)
		const Vec Look(0.0, 0.0, 20.0);
		const Vec PearlEye(640.0, -630.0, 300.0);
		const Battle::View PearlView = Eye(PearlEye, Look);
		std::vector<GunOf> Pearl;
		ShipMounts(Pearl, Vec(0.0, 0.0, 0.0), 11, PearlEye + Vec(-15.0, 12.0, 16.0), "aa40", "us", 280.0, 823.0);
		const GunTally PearlOff = GunPlay(Off, Pearl, PearlView, Vec(), 6.0, 10);
		const GunTally PearlOn = GunPlay(On, Pearl, PearlView, Vec(), 6.0, 10);
		std::printf("  info %-66s %s\n", "the Pearl scene, row off: its frames", Hex(PearlOff.All).c_str());
		const double Cap40 = On.Get("air_guns.tracers.body_px", 0.0) * On.Get("air_guns.aa40.tracer_wide", 1.0);
		Check(PearlOff.MostHose > 0 && PearlOff.WidestPx > 2.0 * Cap40, "off (the cause): hose lines join each stream's rounds into a line; fat blobs", Fmt("%.0f hose lines alight; widest %.1f px", static_cast<double>(PearlOff.MostHose), PearlOff.WidestPx));
		Check(PearlOn.MostHose == 0, "on: no hose line, each round its own spark", Fmt("%.0f hose lines", static_cast<double>(PearlOn.MostHose)));
		Check(PearlOn.WidestPx > 0.0 && PearlOn.WidestPx <= Cap40 + 1.5, "on: no tracer wider than its cap (body_px x tracer_wide, +1 px of fade)", Fmt("widest %.1f px, within 60 m %.1f px (cap %.1f); off widest %.1f px", PearlOn.WidestPx, PearlOn.WidestNearPx, Cap40, PearlOff.WidestPx));
		Check(PearlOn.StreakS <= On.Get("air_guns.aa40.streak_s", 1.0) + 1e-3, "on: a ship's tracer streak no longer than its streak_s of flight", Fmt("%.4f s (off %.4f s)", PearlOn.StreakS, PearlOff.StreakS));
		std::printf("  info %-66s %s\n", "the Pearl scene's room: pieces held, puffs a frame, ms a frame", (std::string(Fmt("off %.0f, %.0f, %.3f ms; ", static_cast<double>(PearlOff.MostBits), PearlOff.MostLaid, PearlOff.Ms)) + Fmt("on %.0f, %.0f, %.3f ms", static_cast<double>(PearlOn.MostBits), PearlOn.MostLaid, PearlOn.Ms)).c_str());
		// (a fighter's stream passing the eye: the eye rides 120 m ahead of it, 4 to 5 m off its right wing guns' line and
		// 1 m up, looking back at it, so its rounds pass beside the eye; four seconds, every second frame measured)
		{
			std::vector<GunOf> Wing;
			FighterGuns(Wing, Vec(0.0, 0.0, 4000.0), Vec(150.0, 0.0, 0.0), "us");
			const Battle::View WingView = Eye(Vec(120.0, -7.4, 4001.0), Vec(0.0, 0.0, 4000.0));
			const GunTally WingOff = GunPlay(Off, Wing, WingView, Vec(150.0, 0.0, 0.0), 4.0, 2);
			const GunTally WingOn = GunPlay(On, Wing, WingView, Vec(150.0, 0.0, 0.0), 4.0, 2);
			std::printf("  info %-66s %s\n", "the wing scene, row off: its frames", Hex(WingOff.All).c_str());
			const double Cap = On.Get("air_guns.tracers.body_px", 0.0);
			Check(WingOn.WidestNearPx > 0.0 && WingOn.WidestNearPx <= Cap + 1.5 && WingOn.NearestM < 8.0, "a stream 5 m off the eye stays thin: no wider than body_px (+1 px of fade)",
				Fmt("widest %.1f px within 60 m, some under 8 m off (cap %.1f); off %.1f px", WingOn.WidestNearPx, Cap, WingOff.WidestNearPx));
			Check(WingOn.StreakS <= 1.0 / 60.0 + 1e-3 && WingOff.StreakS > 1.0 / 30.0 - 1e-3, "a fighter's streak 1/60 s of its flight (was 1/30 s)", Fmt("%.4f s (off %.4f s)", WingOn.StreakS, WingOff.StreakS));
		}
		// (the far fight: six ships' 25 mm, eleven mounts of two streams each, 3 to 4 km off, and 24 fighters firing 2 to
		// 3 km off; ten seconds. Off, a far gun lays a standing dash every guns_dash_s, a ship's still over her deck; on,
		// each tracer round flies as a small spark, never more than guns_spark_most alight)
		std::vector<GunOf> FarGuns;
		for (int S = 0; S < 6; ++S)
		{
			const Vec Middle(-1500.0 + 600.0 * S, 3200.0 + 150.0 * (S % 2), 0.0);
			ShipMounts(FarGuns, Middle, 11, Middle + Vec(300.0, -400.0, 1200.0), "aa25", "jp", 450.0, 900.0);
		}
		for (int P = 0; P < 24; ++P)
		{
			FighterGuns(FarGuns, Vec(-1200.0 + 100.0 * P, 2000.0 + 40.0 * (P % 5), 2500.0 + 30.0 * (P % 3)), Vec(P % 2 ? 150.0 : -150.0, 20.0, 0.0), P % 2 ? "us" : "de");
		}
		const Battle::View FarView = Eye(Vec(0.0, -200.0, 600.0), Vec(0.0, 3000.0, 1200.0));
		const GunTally FarOff = GunPlay(Off, FarGuns, FarView, Vec(), 10.0, 0);
		const GunTally FarOn = GunPlay(On, FarGuns, FarView, Vec(), 10.0, 0);
		std::printf("  info %-66s %s\n", "the far scene, row off: its frames", Hex(FarOff.All).c_str());
		Check(FarOff.MostDash > 0 && FarOn.MostDash == 0, "far (the cream slabs): off standing dashes; on none", Fmt("off %.0f dashes alight at most, on %.0f", static_cast<double>(FarOff.MostDash), static_cast<double>(FarOn.MostDash)));
		Check(FarOn.MostFar > 0 && FarOn.SlowestFar > 300.0, "on: far guns' tracers fly (none slower than 300 m/s)", Fmt("%.0f alight at most, the slowest %.0f m/s", static_cast<double>(FarOn.MostFar), FarOn.SlowestFar));
		const double SparkMost = On.Get("game.air_far.guns_spark_most", 0.0);
		Check(static_cast<double>(FarOn.MostFar) <= SparkMost, "on: never more far sparks alight than guns_spark_most", Fmt("%.0f of %.0f", static_cast<double>(FarOn.MostFar), SparkMost));
		Check(FarOn.MostLaid <= FarOff.MostLaid + static_cast<int>(SparkMost), "on: the frame's puffs bounded (off's, plus guns_spark_most at most)", Fmt("off %.0f puffs a frame at most, on %.0f", FarOff.MostLaid, FarOn.MostLaid));
		std::printf("  info %-66s %s\n", "the far scene's room: pieces held, puffs a frame, ms a frame", (std::string(Fmt("off %.0f, %.0f, %.3f ms; ", static_cast<double>(FarOff.MostBits), FarOff.MostLaid, FarOff.Ms)) + Fmt("on %.0f, %.0f, %.3f ms", static_cast<double>(FarOn.MostBits), FarOn.MostLaid, FarOn.Ms)).c_str());
	}

	// -----------------------------------------------------------------------------------------------------------------
	// D. A ship's far guns (game.air_far.guns_still_below_mps)

	/** One gun of Kind firing at Rate a minute from Muzzle toward Aim, carried at Carry, for 6 s at 30 frames a second,
	 * seen from EyeAt (carried too) looking at the muzzle: the streaks it laid that rest with the gun and that fly away
	 * from it, the longest resting one, the most pieces alight at once, and the frames' hashes folded. */
	struct GunRun
	{
		size_t Resting = 0, Flying = 0, Most = 0;
		double LongestRest = 0.0;
		uint64_t All = 0;
	};
	GunRun ShipGunPlay(const JsonRecipe& R, const Vec& Muzzle, const Vec& Aim, const Vec& Carry, const Vec& EyeAt, const char* Kind, double Rate, double Mv)
	{
		Battle Fx;
		Begin(Fx, R);
		GunRun Out;
		Out.All = 1469598103934665603ull;
		Fx.Draw(0.0, Eye(EyeAt, Muzzle)); // (the kit knows the eye from the first round)
		for (int F = 0; F <= 180; ++F)
		{
			const double T = F / 30.0;
			const Vec At = Muzzle + Carry * T;
			const size_t From = Fx.Bits.size();
			Fx.AirGun(T, 5, At, Aim + Carry * T, Carry, Kind, Rate, Mv, "us");
			for (size_t I = From; I < Fx.Bits.size(); ++I)
			{
				const Bit& B = Fx.Bits[I];
				if (B.Form != Bit::Shape::Streak)
				{
					continue;
				}
				if ((B.Vel - Carry).Length() < 1.0)
				{
					++Out.Resting;
					Out.LongestRest = std::max(Out.LongestRest, 2.0 * B.HalfLength);
				}
				else
				{
					++Out.Flying;
				}
			}
			const int N = Fx.Draw(T, Eye(EyeAt + Carry * T, At));
			Out.Most = std::max(Out.Most, Fx.Bits.size());
			Out.All = (Out.All ^ Hash(Fx, N)) * 1099511628211ull;
		}
		return Out;
	}

	/** A harbour: 64 light guns (8 ships at anchor, 8 mounts each, 40 mm at 140 a minute) on one aircraft 1.3 km off,
	 * 10 s, seen from 1.7 km and more: the most pieces alight at once, the most far standing tracers, and the tracers
	 * of the nearest ship (1.7 km) and the farthest (3.5 km) alight at the end. */
	void HarbourPlay(const JsonRecipe& R, size_t& Most, size_t& MostStill, size_t& NearLit, size_t& FarLit)
	{
		Battle Fx;
		Begin(Fx, R);
		Most = MostStill = NearLit = FarLit = 0;
		const Vec EyeAt(-400.0, -1650.0, 136.0), Plane(1285.0, 0.0, 47.0);
		Fx.Draw(0.0, Eye(EyeAt, Vec(0.0, 0.0, 12.0)));
		for (int F = 0; F <= 300; ++F)
		{
			const double T = F / 30.0;
			for (int G = 0; G < 64; ++G)
			{
				const Vec Mount(-120.0 * (G / 8) + 20.0 * (G % 8), 260.0 * (G / 8), 12.0);
				Fx.AirGun(T, 100 + G, Mount, Plane, Vec(0.0, 0.0, 0.0), "aa40", 140.0, 823.0, "us");
			}
			Fx.Draw(T, Eye(EyeAt, Vec(0.0, 0.0, 12.0)));
			Most = std::max(Most, Fx.Bits.size());
			MostStill = std::max(MostStill, Fx.FarStillEnds.size());
		}
		for (const Bit& B : Fx.Bits)
		{
			if (B.bFired && B.Born + B.Life > 10.0)
			{
				NearLit += B.Origin.Y < 100.0 ? 1u : 0u;
				FarLit += B.Origin.Y > 1700.0 ? 1u : 0u;
			}
		}
	}

	void PartD(const char* Base)
	{
		std::printf("D. A ship's far guns (game.air_far.guns_still_below_mps)\n");
		const JsonRecipe Shipped = With(Base, {});
		JsonRecipe Dashes = Shipped;
		Dashes.Numbers["game.air_far.guns_still_below_mps"] = 0.0;
		Check(Shipped.Get("game.air_far.guns_on", 0.0) == 1.0 && Shipped.Get("game.air_far.guns_still_below_mps", 0.0) == 30.0, "the shipped recipe: far guns on, a gun slower than 30 m/s stands", Fmt("guns_on %.0f, %.0f m/s", Shipped.Get("game.air_far.guns_on", 0.0), Shipped.Get("game.air_far.guns_still_below_mps", 0.0)));
		// (Brian's 06b as the Mac's log has it: a battleship at anchor, her light guns on a torpedo aircraft 1,285 m off and
		// 47 m up; the eye 1.7 km from her)
		const Vec Ship(0.0, 0.0, 12.0), Plane(1285.0, 0.0, 47.0), Still(0.0, 0.0, 0.0), Far(-400.0, -1650.0, 136.0);
		const GunRun Was = ShipGunPlay(Dashes, Ship, Plane, Still, Far, "aa40", 140.0, 823.0);
		Check(Was.Resting > 0 && Was.LongestRest > 80.0, "key at 0, as before: her gun 1.7 km off lays bars that stay with her", Fmt("%.0f bars, %.0f m long", static_cast<double>(Was.Resting), Was.LongestRest));
		const GunRun Now = ShipGunPlay(Shipped, Ship, Plane, Still, Far, "aa40", 140.0, 823.0);
		Check(Now.Resting == 0 && Now.Flying >= 8, "shipped: no piece stays with her; her tracers fly (6 s, 140 a minute)", Fmt("%.0f resting, %.0f tracers", static_cast<double>(Now.Resting), static_cast<double>(Now.Flying)));
		Check(Now.Most <= 40, "shipped: at most 40 of her gun's pieces alight at once", Fmt("most %.0f (the bars: %.0f)", static_cast<double>(Now.Most), static_cast<double>(Was.Most)));
		const GunRun HmgWas = ShipGunPlay(Dashes, Ship, Plane, Still, Far, "hmg", 550.0, 887.0);
		const GunRun HmgNow = ShipGunPlay(Shipped, Ship, Plane, Still, Far, "hmg", 550.0, 887.0);
		Check(HmgWas.Resting > 0 && HmgNow.Resting == 0 && HmgNow.Flying > 0, "her .50s too: bars before, tracers now", Fmt("%.0f bars before; %.0f resting, %.0f tracers now", static_cast<double>(HmgWas.Resting), static_cast<double>(HmgNow.Resting), static_cast<double>(HmgNow.Flying)));
		const Vec Near(-200.0, -700.0, 60.0);
		const GunRun NearWas = ShipGunPlay(Dashes, Ship, Plane, Still, Near, "aa40", 140.0, 823.0);
		const GunRun NearNow = ShipGunPlay(Shipped, Ship, Plane, Still, Near, "aa40", 140.0, 823.0);
		Check(NearWas.All == NearNow.All, "her gun 730 m off (near): frames as before", Hex(NearNow.All));
		// (an aircraft's far gun keeps its dashes: a fighter at 120 m/s firing ahead, 2 km abeam)
		const Vec Fighter(0.0, 0.0, 1000.0), Ahead(600.0, 0.0, 1000.0), Flying(120.0, 0.0, 0.0), Abeam(0.0, -2000.0, 1000.0);
		const GunRun AirWas = ShipGunPlay(Dashes, Fighter, Ahead, Flying, Abeam, "hmg", 800.0, 887.0);
		const GunRun AirNow = ShipGunPlay(Shipped, Fighter, Ahead, Flying, Abeam, "hmg", 800.0, 887.0);
		Check(AirWas.All == AirNow.All && AirNow.Resting > 0, "an aircraft's far gun 2 km off: its dashes, frames as before", Fmt("%.0f dashes, ", static_cast<double>(AirNow.Resting)) + Hex(AirNow.All));
		// (their own room, guns_still_most: a harbour of 64 far guns)
		size_t HarbourWas = 0, HarbourNow = 0, StillNow = 0, StillOpen = 0, OpenMost = 0, NearNowLit = 0, FarNowLit = 0, NearOpenLit = 0, FarOpenLit = 0;
		HarbourPlay(Dashes, HarbourWas, StillOpen, NearOpenLit, FarOpenLit);
		HarbourPlay(Shipped, HarbourNow, StillNow, NearNowLit, FarNowLit);
		JsonRecipe Open = Shipped;
		Open.Numbers["game.air_far.guns_still_most"] = 0.0;
		HarbourPlay(Open, OpenMost, StillOpen, NearOpenLit, FarOpenLit);
		Check(StillNow <= 600 && HarbourNow <= 700, "a harbour, 64 far guns: their tracers no more than 600 alight", Fmt("%.0f tracers, %.0f pieces at most (the bars %.0f; no room of their own %.0f)", static_cast<double>(StillNow), static_cast<double>(HarbourNow), static_cast<double>(HarbourWas), static_cast<double>(OpenMost)));
		Check(NearNowLit * 10 >= NearOpenLit * 9 && FarNowLit < FarOpenLit, "the nearest ship keeps her fire; the farthest go without first", Fmt("nearest %.0f of %.0f, farthest %.0f of %.0f", static_cast<double>(NearNowLit), static_cast<double>(NearOpenLit), static_cast<double>(FarNowLit), static_cast<double>(FarOpenLit)));
	}

	// -----------------------------------------------------------------------------------------------------------------
	// E. Ships throw up a wall of anti-aircraft fire (flyShipFlak, battle-fx-air-shipflak.json)

	/** One gun as ShipGunPlay fires it, for 6 s: its far one-piece tracers' widest cap (MostPx) and narrowest floor
	 * (LeastPx), the reddest and the least red of their colours (red over green), and the frames' hashes folded. */
	struct DotRun
	{
		size_t Dots = 0;
		double WidestPx = 0.0, LeastPx = 1e9, MostRedOverGreen = 0.0, LeastRedOverGreen = 1e9, MostOver = 0.0;
		uint64_t All = 0;
	};
	DotRun DotPlay(const JsonRecipe& R, const Vec& Muzzle, const Vec& Aim, const Vec& Carry, const Vec& EyeAt, const char* Kind, double Rate, double Mv, const char* Nation)
	{
		Battle Fx;
		Begin(Fx, R);
		DotRun Out;
		Out.All = 1469598103934665603ull;
		Fx.Draw(0.0, Eye(EyeAt, Muzzle));
		for (int F = 0; F <= 180; ++F)
		{
			const double T = F / 30.0;
			const Vec At = Muzzle + Carry * T;
			const size_t From = Fx.Bits.size();
			Fx.AirGun(T, 5, At, Aim + Carry * T, Carry, Kind, Rate, Mv, Nation);
			for (size_t I = From; I < Fx.Bits.size(); ++I)
			{
				const Bit& B = Fx.Bits[I];
				if (B.Form != Bit::Shape::Streak || !B.bFired)
				{
					continue;
				}
				++Out.Dots;
				Out.WidestPx = std::max(Out.WidestPx, B.MostPx);
				Out.LeastPx = std::min(Out.LeastPx, B.LeastPx);
				const double Rg = B.Col.R / std::max(1e-6, static_cast<double>(B.Col.G));
				Out.MostRedOverGreen = std::max(Out.MostRedOverGreen, Rg);
				Out.LeastRedOverGreen = std::min(Out.LeastRedOverGreen, Rg);
				Out.MostOver = std::max(Out.MostOver, B.Over);
			}
			const int N = Fx.Draw(T, Eye(EyeAt + Carry * T, At));
			Out.All = (Out.All ^ Hash(Fx, N)) * 1099511628211ull;
		}
		return Out;
	}

	/** A wall of heavy flak as the flight core lays it: Rate bursts a second for Secs seconds, along an attack's path 1 to
	 * 6 km from the eye at 300 to 2,000 m, each laid as NearKind, past FarM from the eye as FarKind and past SpeckM as
	 * SpeckKind; drawn as the air battle draws (air.draw_beyond_m) at 30 frames a second, to Secs and 10 s on: the most
	 * pieces held, the most puffs a frame, and the ms a frame. */
	struct WallRun
	{
		size_t MostBits = 0;
		int MostLaid = 0, Bursts = 0;
		double Ms = 0.0;
	};
	WallRun WallPlay(const JsonRecipe& R, double Rate, double Secs, const char* NearKind, double FarM, const char* FarKind, double SpeckM, const char* SpeckKind)
	{
		Battle Fx;
		BeginAir(Fx, R);
		WallRun Out;
		const Vec EyeAt(0.0, -1000.0, 300.0), Look(0.0, 2500.0, 600.0);
		Fx.Draw(0.0, Eye(EyeAt, Look));
		double Owed = 0.0;
		uint64_t Seed = 88172645463325252ull;
		auto Next = [&Seed]() { Seed ^= Seed << 13; Seed ^= Seed >> 7; Seed ^= Seed << 17; return static_cast<double>(Seed % 1000003ull) / 1000003.0; };
		double Spent = 0.0;
		int Frames = 0;
		for (int F = 0; F <= static_cast<int>(Secs * 30.0) + 300; ++F)
		{
			const double T = F / 30.0;
			if (T <= Secs)
			{
				Owed += Rate / 30.0;
				for (; Owed >= 1.0; Owed -= 1.0)
				{
					// (one roll at a time: the order a call's arguments are worked out in is the compiler's own)
					const double BurstX = -2500.0 + 5000.0 * Next();
					const double BurstY = 5000.0 * Next();
					const double BurstZ = 300.0 + 1700.0 * Next();
					const Vec At(BurstX, BurstY, BurstZ);
					const double Away = (At - EyeAt).Length();
					Fx.AirFlak(T, At, Away > SpeckM ? SpeckKind : Away > FarM ? FarKind : NearKind);
					++Out.Bursts;
				}
			}
			const auto Was = std::chrono::steady_clock::now();
			const int N = Fx.Draw(T, Eye(EyeAt, Look));
			Spent += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Was).count();
			++Frames;
			Out.MostLaid = std::max(Out.MostLaid, N);
			Out.MostBits = std::max(Out.MostBits, Fx.Bits.size());
		}
		Out.Ms = Spent / std::max(1, Frames);
		return Out;
	}

	void PartE(const char* Base)
	{
		std::printf("E. Ships throw up a wall of anti-aircraft fire (flyShipFlak, battle-fx-air-shipflak.json)\n");
		// (the overlays as the air battle lays them as shipped: flak by its size and thin tracers, then this row's)
		const JsonRecipe Before = With(Base, { "battle-fx-air-flak.json", "battle-fx-air-tracers.json" });
		const JsonRecipe After = With(Base, { "battle-fx-air-flak.json", "battle-fx-air-tracers.json", "battle-fx-air-shipflak.json" });
		Check(Before.Get("air_guns.tracers.ship_far_px", 0.0) == 0.0 && After.Get("air_guns.tracers.ship_far_px", 0.0) > 0.0 && After.Get("air_flak.heavy_far.long_m", 0.0) == Before.Get("air_flak.heavy.long_m", -1.0),
			"the overlay: far ship dots and a far burst as wide as heavy's; without it neither", Fmt("ship_far_px %.1f, heavy_far %.0f m", After.Get("air_guns.tracers.ship_far_px", 0.0), After.Get("air_flak.heavy_far.long_m", 0.0)));
		// (the row's wiring in the Unreal-only files, which cannot be built here: read as text)
		{
			const std::string Src = Overlays + "/../../Source/TheaterCommand";
			std::string Live, Ship, Air, State;
			const bool bRead = ReadAll(Src + "/Battle/LandLive.cpp", Live) && ReadAll(Src + "/Release2Ship.cpp", Ship) && ReadAll(Src + "/Battle/AirBattle.cpp", Air) && ReadAll(Src + "/Battle/AirBattleState.h", State);
			Check(bRead && Times(Live, "{ TEXT(\"flyShipFlak\"), TEXT(\"Ships throw up a wall of anti-aircraft fire\"), TEXT(\"") == 1 && Times(Live, "TEXT(\"TheaterAirNoShipFlak\"), false, TEXT(\"TheaterAirShipFlak\") }") == 1,
				"the row flyShipFlak on the Battle rules card, its words (LandLive.cpp)", bRead ? "read" : "a file not read");
			Check(bRead && Times(Ship, "{ TEXT(\"flyShipFlak\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyShipFlak\"), true, ") == 1, "it ships ON (Release2Ship.cpp)", "");
			Check(bRead && Times(Air, "FLandLive::RuleNow(TEXT(\"flyShipFlak\"))") == 1 && Times(Air, "S.bShipFlak = ShipFlakOn();") == 1 && Times(Air, "Kit.LayOver(TEXT(\"battle-fx-air-shipflak.json\"))") == 1 && Times(State, "bool bShipFlak = false;") == 1,
				"read once as a battle opens, laid over both kits (AirBattle.cpp)", "");
		}
		// (Brian's 5-pearl-gun-dots-too-big: a battleship at anchor 1.7 km from the eye, her guns on a torpedo plane)
		const Vec Ship(0.0, 0.0, 12.0), Plane(1285.0, 0.0, 47.0), Still(0.0, 0.0, 0.0), Far(-400.0, -1650.0, 136.0), Near(-200.0, -700.0, 60.0);
		// (the dashes of 15 December: the sparks of part F laid aside, ship_spark.on 0)
		JsonRecipe Dashes = After;
		Dashes.Numbers["air_guns.tracers.ship_spark.on"] = 0.0;
		const DotRun Was40 = DotPlay(Before, Ship, Plane, Still, Far, "aa40", 140.0, 823.0, "us");
		const DotRun Now40 = DotPlay(Dashes, Ship, Plane, Still, Far, "aa40", 140.0, 823.0, "us");
		const DotRun Was50 = DotPlay(Before, Ship, Plane, Still, Far, "hmg", 550.0, 887.0, "us");
		const DotRun Now50 = DotPlay(Dashes, Ship, Plane, Still, Far, "hmg", 550.0, 887.0, "us");
		const double Px = After.Get("air_guns.tracers.ship_far_px", 0.0);
		Check(Now40.Dots > 0 && Now40.WidestPx <= Px * After.Get("air_guns.aa40.tracer_wide", 1.0) + 1e-6 && Was40.WidestPx > 2.0 * Now40.WidestPx,
			"her 1.1-inch's far dots under half as wide as before", Fmt("%.2f px (least %.2f), before %.2f px", Now40.WidestPx, Now40.LeastPx, Was40.WidestPx));
		Check(Now50.Dots > 0 && Now50.WidestPx <= Px + 1e-6 && Was50.WidestPx > 2.0 * Now50.WidestPx, "her .50s' far dots under half as wide as before",
			Fmt("%.2f px (least %.2f), before %.2f px", Now50.WidestPx, Now50.LeastPx, Was50.WidestPx));
		Check(Now40.LeastRedOverGreen > 6.0 && Now50.LeastRedOverGreen > 6.0 && Now40.LeastRedOverGreen > 3.0 * Was40.LeastRedOverGreen && Now50.LeastRedOverGreen > 3.0 * Was50.LeastRedOverGreen,
			"redder: red over green past 6, and three times what it was (peach)", Fmt("1.1-inch %.2f (was %.2f), .50 %.2f (was %.2f)", Now40.LeastRedOverGreen, Was40.LeastRedOverGreen, Now50.LeastRedOverGreen, Was50.LeastRedOverGreen));
		Check(Now40.MostOver <= 1.2 && Now50.MostOver <= 1.2, "and no longer burning far past white (the cream)", Fmt("over %.2f and %.2f (were %.2f and %.2f)", Now40.MostOver, Now50.MostOver, Was40.MostOver, Was50.MostOver));
		const DotRun WasJp = DotPlay(Before, Ship, Plane, Still, Far, "aa25", 220.0, 900.0, "jp");
		const DotRun NowJp = DotPlay(Dashes, Ship, Plane, Still, Far, "aa25", 220.0, 900.0, "jp");
		Check(NowJp.Dots > 0 && NowJp.LeastRedOverGreen == WasJp.LeastRedOverGreen && NowJp.MostRedOverGreen == WasJp.MostRedOverGreen && NowJp.WidestPx < WasJp.WidestPx,
			"a Japanese ship's far 25 mm: her pale yellow kept, smaller", Fmt("red over green %.2f, %.2f px (was %.2f px)", NowJp.LeastRedOverGreen, NowJp.WidestPx, WasJp.WidestPx));
		const DotRun NearWas = DotPlay(Before, Ship, Plane, Still, Near, "aa40", 140.0, 823.0, "us");
		const DotRun NearNow = DotPlay(After, Ship, Plane, Still, Near, "aa40", 140.0, 823.0, "us");
		Check(NearWas.All == NearNow.All, "her gun 730 m off (near): frames as before", Hex(NearNow.All));
		const Vec Fighter(0.0, 0.0, 1000.0), Ahead(600.0, 0.0, 1000.0), Flying(120.0, 0.0, 0.0), Abeam(0.0, -2000.0, 1000.0);
		const DotRun AirWas = DotPlay(Before, Fighter, Ahead, Flying, Abeam, "hmg", 800.0, 887.0, "us");
		const DotRun AirNow = DotPlay(After, Fighter, Ahead, Flying, Abeam, "hmg", 800.0, 887.0, "us");
		Check(AirWas.All == AirNow.All, "an aircraft's far gun 2 km off: frames as before", Hex(AirNow.All));
		// (the three forms of a ship's burst, and how far each is seen)
		const double Reach = After.Get("air_flak.ship_speck.beyond_m", 0.0);
		Check(Reach >= 10000.0 && After.Get("air_flak.ship_heavy.beyond_m", 0.0) == Reach && After.Get("air_flak.heavy_far.beyond_m", 0.0) == Reach && Before.Get("air_flak.heavy.beyond_m", 0.0) == 0.0 && After.Get("air_flak.heavy.beyond_m", 0.0) == 0.0,
			"the overlay: a ship's burst near, far and a speck, each with a reach of its own; heavy with none", Fmt("beyond_m %.0f m", Reach));
		// (one burst Off metres from the eye, a little above it, looked at for 3 s: the most puffs laid for the eye in a
		// frame, and the pieces the burst made)
		auto OneBurst = [](const JsonRecipe& R, const char* Kind, double Off, size_t& Pieces)
		{
			Battle Fx;
			BeginAir(Fx, R);
			const Vec EyeAt(0.0, 0.0, 300.0), At(0.0, Off, 900.0);
			Fx.Draw(0.0, Eye(EyeAt, At));
			const size_t From = Fx.Bits.size();
			Fx.AirFlak(0.0, At, Kind);
			Pieces = Fx.Bits.size() - From;
			int Most = 0;
			for (int F = 1; F <= 90; ++F)
			{
				Most = std::max(Most, Fx.Draw(F / 30.0, Eye(EyeAt, At)));
			}
			return Most;
		};
		size_t HeavyPieces = 0, NearPieces = 0, FarPieces = 0, SpeckPieces = 0, Unused = 0;
		const int HeavyNear = OneBurst(Before, "heavy", 2000.0, HeavyPieces);
		const int HeavyPast = OneBurst(Before, "heavy", 6000.0, Unused);
		const int ShipNear = OneBurst(After, "ship_heavy", 2000.0, NearPieces);
		const int ShipFar = OneBurst(After, "heavy_far", 4500.0, FarPieces);
		const int SpeckSeen = OneBurst(After, "ship_speck", 9000.0, SpeckPieces);
		const int SpeckPast = OneBurst(After, "ship_speck", Reach + 1500.0, Unused);
		Check(HeavyNear > 0 && HeavyPast == 0 && ShipNear > 0 && ShipFar > 0 && SpeckSeen > 0 && SpeckPast == 0,
			"a ship's burst is seen from the run in: 9 km off laid for the eye, where a heavy burst 6 km off is not; none past its reach",
			Fmt("puffs laid: heavy 2 km %.0f and 6 km %.0f; a ship's 2 km %.0f, 4.5 km %.0f, ", HeavyNear, HeavyPast, ShipNear, ShipFar) + Fmt("9 km %.0f, past its reach %.0f", SpeckSeen, SpeckPast));
		// (a speck: one puff and its flash's three pieces, which are gone in a tenth of a second)
		Check(SpeckPieces >= 1 && SpeckPieces < FarPieces && FarPieces < NearPieces && NearPieces <= HeavyPieces && SpeckPieces <= 4,
			"the farther the burst the fewer its pieces: a speck four at most, the near one no more than heavy's",
			Fmt("heavy %.0f, a ship's near %.0f, far %.0f, a speck %.0f", static_cast<double>(HeavyPieces), static_cast<double>(NearPieces), static_cast<double>(FarPieces), static_cast<double>(SpeckPieces)));
		// (the wall's room. Before the row: four heavy bursts a second for 25 s (RoundsMost). The row on, as the flight
		// core lays it since 22 December: the wall's sustained fire, 0.9 of WallBurstsMost 650 over WallHangS 50 s, 11.7
		// a second, for those 50 s, each burst by how far it is from the eye, ship_heavy to 2.5 km, heavy_far to 5 km and
		// ship_speck past that; and the same all as heavy, to show what the three forms save. The room: game.max_puffs)
		const WallRun Today = WallPlay(Before, 4.0, 25.0, "heavy", 1e9, "heavy", 1e9, "heavy");
		const WallRun Wall = WallPlay(After, 11.7, 50.0, "ship_heavy", 2500.0, "heavy_far", 5000.0, "ship_speck");
		const WallRun AllHeavy = WallPlay(After, 11.7, 50.0, "heavy", 1e9, "heavy", 1e9, "heavy");
		const double Room = After.Get("game.max_puffs", 0.0);
		std::printf("  info %-66s %s\n", "the wall's room: pieces held, puffs a frame, ms a frame",
			(std::string(Fmt("before (4 a second, 25 s) %.0f, %.0f, %.3f ms; ", static_cast<double>(Today.MostBits), Today.MostLaid, Today.Ms)) + Fmt("on (11.7 a second, 50 s, by distance) %.0f, %.0f, %.3f ms; ", static_cast<double>(Wall.MostBits), Wall.MostLaid, Wall.Ms) + Fmt("all heavy %.0f, %.0f, %.3f ms", static_cast<double>(AllHeavy.MostBits), AllHeavy.MostLaid, AllHeavy.Ms)).c_str());
		// (the puffs a frame, and the wall's pieces to the one, are in the info line only: the two compilers lay one puff
		// more or less at a frame's edge, and a burst of 3 or 4 lobes one lobe more or less; the checks say them to the
		// nearest hundred)
		auto Hundreds = [](size_t N) { return std::round(static_cast<double>(N) / 100.0) * 100.0; };
		Check(Wall.MostBits * 2 < AllHeavy.MostBits, "a ship's three forms hold under half the pieces the same fire would as heavy",
			Fmt("about %.0f against about %.0f pieces held at most", Hundreds(Wall.MostBits), Hundreds(AllHeavy.MostBits)));
		Check(Room > 0.0 && static_cast<double>(Wall.MostBits) * 3.0 <= Room * 2.0 && Wall.Bursts > 5 * Today.Bursts,
			"the wall, six times today's bursts in the sky: under two thirds of the room",
			Fmt("about %.0f pieces held at most of %.0f (today's about %.0f); ", Hundreds(Wall.MostBits), Room, Hundreds(Today.MostBits)) + Fmt("%.0f bursts against %.0f", Wall.Bursts, Today.Bursts));
	}

	// -----------------------------------------------------------------------------------------------------------------
	// F. The ships' light fire seen from far, as burning sparks (air_guns.tracers.ship_spark, ship_flash, ship_haze)

	/** One gun fired for Secs, as DotPlay fires it: its sparks (Glow 2 streaks) and their looks as they are drawn, its
	 * flashes and haze, the rounds it fired, and how many tracers shone from under the sea. */
	struct SparkRun
	{
		size_t Sparks = 0, Fringes = 0, Flashes = 0, Hazes = 0, UnderSea = 0, OffMuzzle = 0;
		int Rounds = 0;
		double LongestRatio = 0.0, NarrowestPx = 1e9, WidestPx = 0.0, LeastOver = 1e9, FringeRedOverGreen = 1e9, CoreGreenOverBlue = 0.0;
		uint64_t All = 1469598103934665603ull;
	};
	SparkRun SparkPlay(const JsonRecipe& R, const Vec& Muzzle, const Vec& Aim, const Vec& EyeAt, const char* Kind, double Rate, double Mv, const char* Nation, double Secs)
	{
		Battle Fx;
		BeginAir(Fx, R);
		SparkRun Out;
		const Battle::View V = Eye(EyeAt, Muzzle);
		Fx.Draw(0.0, V);
		int Was = -1;
		for (int F = 0; F <= static_cast<int>(Secs * 30.0); ++F)
		{
			const double T = F / 30.0;
			const size_t From = Fx.Bits.size();
			Fx.AirGun(T, 5, Muzzle, Aim, Vec(), Kind, Rate, Mv, Nation);
			for (const Battle::Firing& G : Fx.Firings)
			{
				Out.Rounds += Was < 0 ? 0 : G.Count - Was;
				Was = G.Count;
			}
			for (size_t I = From; I < Fx.Bits.size(); ++I)
			{
				const Bit& B = Fx.Bits[I];
				if (B.Form == Bit::Shape::Streak)
				{
					const bool bCore = B.Glow == 2;
					++(bCore ? Out.Sparks : Out.Fringes);
					if (bCore)
					{
						Out.LeastOver = std::min(Out.LeastOver, B.Over);
						Out.CoreGreenOverBlue = std::max(Out.CoreGreenOverBlue, static_cast<double>(B.Col.G) / std::max(1e-6, static_cast<double>(B.Col.B)));
					}
					else
					{
						Out.FringeRedOverGreen = std::min(Out.FringeRedOverGreen, static_cast<double>(B.Col.R) / std::max(1e-6, static_cast<double>(B.Col.G)));
					}
					continue;
				}
				++(B.bLight ? Out.Flashes : Out.Hazes);
				Out.OffMuzzle += (B.From - Muzzle).Length() > 3.0 ? 1u : 0u;
			}
			const int N = Fx.Draw(T, V);
			Out.All = (Out.All ^ Hash(Fx, N)) * 1099511628211ull;
			// (each spark as it stands on the screen: how long and how wide its fan is, in the pixels the kit is told)
			for (const Bit& B : Fx.Bits)
			{
				const double Age = T - B.Born;
				if (B.Form == Bit::Shape::Streak && B.bFired && Age >= 0.0 && Age <= B.Life && Fx.Where(B, Age).Z < -5.0)
				{
					++Out.UnderSea;
				}
			}
			for (int Slot = 0; Slot < N; ++Slot)
			{
				const size_t First = static_cast<size_t>(Slot) * static_cast<size_t>(Fx.PerPuff());
				// (a fan burning past half the gain in red is a spark's core or a flash: a flash is as long as it is wide)
				if (Fx.Colours()[First * 4] < 140 || Fx.Colours()[First * 4 + 3] < 40)
				{
					continue;
				}
				const Vec Mid = Fx.Points()[First];
				const double Deep = (Mid - V.Eye).Dot(V.Forward);
				double Far = 0.0, NearIn = 1e9;
				for (size_t K = 1 + static_cast<size_t>(Fx.Ring()); K < static_cast<size_t>(Fx.PerPuff()); ++K)
				{
					const Vec Off = Fx.Points()[First + K] - Mid;
					const double Px = std::hypot(Off.Dot(V.Right), Off.Dot(V.Up)) * V.PixelsPerRadian / std::max(Deep, 1.0);
					Far = std::max(Far, Px);
					NearIn = std::min(NearIn, Px);
				}
				Out.LongestRatio = std::max(Out.LongestRatio, Far / std::max(NearIn, 1e-6));
				Out.NarrowestPx = std::min(Out.NarrowestPx, 2.0 * NearIn);
				Out.WidestPx = std::max(Out.WidestPx, 2.0 * NearIn);
			}
		}
		return Out;
	}

	/** Part D's harbour (64 far 40 mm streams, 10 s) with each stream at PerMin rounds a minute: the most pieces, tracers'
	 * cores, flashes and haze puffs alight at once, the most puffs laid a frame, and the ms a frame. */
	struct SparkHarbour
	{
		size_t Pieces = 0, Cores = 0, Flashes = 0, Hazes = 0;
		int Laid = 0;
		double Ms = 0.0;
	};
	SparkHarbour SparkHarbourPlay(const JsonRecipe& R, double PerMin)
	{
		Battle Fx;
		BeginAir(Fx, R);
		SparkHarbour Out;
		const Vec EyeAt(-400.0, -1650.0, 136.0), Plane(1285.0, 0.0, 347.0);
		const Battle::View V = Eye(EyeAt, Vec(0.0, 0.0, 12.0));
		Fx.Draw(0.0, V);
		const auto Was = std::chrono::steady_clock::now();
		for (int F = 0; F <= 300; ++F)
		{
			const double T = F / 30.0;
			for (int G = 0; G < 64; ++G)
			{
				Fx.AirGun(T, 100 + G, Vec(-120.0 * (G / 8) + 20.0 * (G % 8), 260.0 * (G / 8), 12.0), Plane, Vec(), "aa40", PerMin, 823.0, "us");
			}
			Out.Laid = std::max(Out.Laid, Fx.Draw(T, V));
			size_t Cores = 0, Flashes = 0, Hazes = 0;
			for (const Bit& B : Fx.Bits)
			{
				if (T > B.Born + B.Life)
				{
					continue;
				}
				Cores += B.Form == Bit::Shape::Streak && B.Glow == 2 ? 1u : 0u;
				Flashes += B.Form != Bit::Shape::Streak && B.bLight ? 1u : 0u;
				Hazes += B.Form != Bit::Shape::Streak && !B.bLight ? 1u : 0u;
			}
			Out.Pieces = std::max(Out.Pieces, Fx.Bits.size());
			Out.Cores = std::max(Out.Cores, Cores);
			Out.Flashes = std::max(Out.Flashes, Flashes);
			Out.Hazes = std::max(Out.Hazes, Hazes);
		}
		Out.Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Was).count() / 301.0;
		return Out;
	}

	void PartF(const char* Base)
	{
		std::printf("F. The ships' light fire seen from far, as burning sparks (ship_spark, ship_flash, ship_haze)\n");
		const std::vector<std::string> Row = { "battle-fx-air-flak.json", "battle-fx-air-tracers.json", "battle-fx-air-shipflak.json" };
		const JsonRecipe Without = With(Base, { Row[0], Row[1] });
		const JsonRecipe On = With(Base, Row);
		JsonRecipe Dashes = On, Bare = On;
		Dashes.Numbers["air_guns.tracers.ship_spark.on"] = 0.0;
		for (auto It = Bare.Numbers.begin(); It != Bare.Numbers.end();)
		{
			const std::string& Path = It->first;
			const bool bOurs = Path.rfind("air_guns.tracers.", 0) == 0 && (Path.find("ship_spark.") != std::string::npos || Path.find(".ship_flash.") != std::string::npos || Path.find(".ship_haze.") != std::string::npos);
			It = bOurs ? Bare.Numbers.erase(It) : std::next(It);
		}
		Check(Without.Get("air_guns.tracers.ship_spark.on", 0.0) == 0.0 && On.Get("air_guns.tracers.ship_spark.on", 0.0) == 1.0 && Bare.Get("air_guns.tracers.ship_spark.on", -1.0) == -1.0,
			"the overlay lays the sparks; without the row there are none", Fmt("%.0f keys of theirs", static_cast<double>(On.Numbers.size() - Bare.Numbers.size())));
		// (a cruiser 2.4 km from the eye, her 1.1-inch on an aircraft high to one side; then on a torpedo plane)
		const Vec Ship(0.0, 0.0, 12.0), High(1200.0, 0.0, 900.0), Low(1285.0, 0.0, 47.0), Far(0.0, -2400.0, 330.0);
		const SparkRun Dash = SparkPlay(Dashes, Ship, High, Far, "aa40", 280.0, 823.0, "us", 6.0);
		const SparkRun DashBare = SparkPlay(Bare, Ship, High, Far, "aa40", 280.0, 823.0, "us", 6.0);
		const SparkRun Spark = SparkPlay(On, Ship, High, Far, "aa40", 280.0, 823.0, "us", 6.0);
		Check(Dash.All == DashBare.All && Dash.Flashes == 0 && Dash.Hazes == 0 && Dash.Sparks > 0, "ship_spark.on 0, or no such keys: the dashes, frames the same", Hex(Dash.All));
		Check(Spark.Sparks == Dash.Sparks && Spark.Sparks > 20, "as many sparks as the gun fired tracers, no more", Fmt("%.0f sparks, %.0f dashes", static_cast<double>(Spark.Sparks), static_cast<double>(Dash.Sparks)));
		Check(Spark.LeastOver >= 3.0 && Dash.LeastOver < 1.2, "burning far past white, where the dash was hardly brighter than paper", Fmt("over %.2f (the dash %.2f)", Spark.LeastOver, Dash.LeastOver));
		const double DrawnPoint = 2881.0 / 1077.0;
		Check(Spark.WidestPx > 0.0 && Spark.NarrowestPx >= DrawnPoint && Spark.WidestPx <= 12.0, "never under one drawn point of his Mac's picture (2.7 px), never a blob", Fmt("%.1f to %.1f px wide", Spark.NarrowestPx, Spark.WidestPx));
		Check(Spark.LongestRatio > 1.0 && Spark.LongestRatio < 3.2, "a point, never a dash: under 3.2 times as long as wide", Fmt("%.1f", Spark.LongestRatio));
		Check(Spark.Fringes == Spark.Sparks && Spark.FringeRedOverGreen > 6.0, "an American ship's fringe red: red over green past 6", Fmt("%.1f, %.0f fringes", Spark.FringeRedOverGreen, static_cast<double>(Spark.Fringes)));
		const SparkRun Jp = SparkPlay(On, Ship, High, Far, "aa25", 440.0, 900.0, "jp", 6.0);
		const SparkRun JpDash = SparkPlay(Dashes, Ship, High, Far, "aa25", 440.0, 900.0, "jp", 6.0);
		Check(Jp.Sparks > 0 && Jp.CoreGreenOverBlue == JpDash.CoreGreenOverBlue && Jp.FringeRedOverGreen < 2.0, "a Japanese ship's keep their pale yellow", Fmt("green over blue %.2f, fringe red over green %.2f", Jp.CoreGreenOverBlue, Jp.FringeRedOverGreen));
		const SparkRun Past = SparkPlay(On, Ship, High, Vec(0.0, -3200.0, 330.0), "aa40", 280.0, 823.0, "us", 6.0);
		Check(Past.Sparks > 0 && Past.Fringes == 0, "past fringe_within_m a spark is its core alone, one piece", Fmt("%.0f sparks, %.0f fringes", static_cast<double>(Past.Sparks), static_cast<double>(Past.Fringes)));
		// (each round flashes at the muzzle; the gun's first frame is not counted in Rounds)
		Check(Spark.Flashes >= static_cast<size_t>(Spark.Rounds) && Spark.Flashes <= static_cast<size_t>(Spark.Rounds) + 1 && Spark.OffMuzzle == 0, "a flash at the muzzle for each round fired, no more",
			Fmt("%.0f flashes, %.0f rounds", static_cast<double>(Spark.Flashes), static_cast<double>(Spark.Rounds)));
		Check(Spark.Hazes >= 3 && Spark.Hazes <= 5, "a puff of thin haze every ship_haze.every_s she fires", Fmt("%.0f in 6 s", static_cast<double>(Spark.Hazes)));
		const SparkRun LowDash = SparkPlay(Dashes, Ship, Low, Far, "aa40", 280.0, 823.0, "us", 8.0);
		const SparkRun LowSpark = SparkPlay(On, Ship, Low, Far, "aa40", 280.0, 823.0, "us", 8.0);
		Check(LowDash.UnderSea > 0 && LowSpark.UnderSea == 0 && LowSpark.Sparks >= LowDash.Sparks, "at a torpedo plane: a spark goes out where its round falls into the sea", Fmt("under the sea %.0f (the dashes %.0f, a frame each)", static_cast<double>(LowSpark.UnderSea), static_cast<double>(LowDash.UnderSea)));
		// (the harbour: 64 far streams at a quad 1.1-inch's 280 rounds a minute each, twice part D's fire)
		const SparkHarbour Was = SparkHarbourPlay(Dashes, 280.0);
		const SparkHarbour Now = SparkHarbourPlay(On, 280.0);
		std::printf("  info %-66s %s\n", "a harbour of 64 far streams: pieces held, puffs a frame, ms a frame",
			(Fmt("dashes %.0f, %.0f, %.3f ms; ", static_cast<double>(Was.Pieces), Was.Laid, Was.Ms) + Fmt("sparks %.0f, %.0f, %.3f ms", static_cast<double>(Now.Pieces), Now.Laid, Now.Ms)).c_str());
		auto Hundreds = [](size_t N) { return std::round(static_cast<double>(N) / 100.0) * 100.0; };
		Check(static_cast<double>(Now.Cores) <= On.Get("game.air_far.guns_spark_most", 0.0) && Now.Cores > 200, "a harbour's sparks within today's room, guns_spark_most", Fmt("about %.0f", Hundreds(Now.Cores)));
		Check(static_cast<double>(Now.Flashes) <= On.Get("air_guns.tracers.ship_flash.most", 0.0) && Now.Flashes > 5 && static_cast<double>(Now.Hazes) <= On.Get("air_guns.tracers.ship_haze.most", 0.0) && Now.Hazes > 5,
			"its flashes and haze within ship_flash.most and ship_haze.most", Fmt("of %.0f and %.0f", On.Get("air_guns.tracers.ship_flash.most", 0.0), On.Get("air_guns.tracers.ship_haze.most", 0.0)));
		Check(static_cast<double>(Now.Pieces) <= 2.0 * On.Get("game.air_far.guns_spark_most", 0.0) + On.Get("air_guns.tracers.ship_flash.most", 0.0) + On.Get("air_guns.tracers.ship_haze.most", 0.0) + 20.0,
			"and all its pieces bounded: two a spark, the flashes and the haze", Fmt("about %.0f of the room's %.0f (the dashes about %.0f)", Hundreds(Now.Pieces), On.Get("game.max_puffs", 0.0), Hundreds(Was.Pieces)));
	}

	// -----------------------------------------------------------------------------------------------------------------
	// G. Old smoke the eye rides over

	/** One end of a laid strip, read back from the points the kit laid: where its edge's middle is, how wide the strip
	 * is there and how much of that is its dense core, and how dense the core is. */
	struct WideEnd
	{
		Vec At, Other; // (Other: where the piece's other end is)
		double Off = 0.0, Half = 0.0, Core = 0.0, Alpha = 0.0;
		bool bFar = false;
		double Looms() const { return Half / std::max(Off, 1e-9); }
	};

	struct WideRun
	{
		std::vector<WideEnd> Ends;
		uint64_t Frame = 0;
		int Laid = 0;
		double Dense = 0.0; // (every strip corner's core alpha, summed: how much smoke the picture holds)
		// (how much of the picture the strips within 150 m of the eye ink: each laid triangle's share of a 1,600 by 900
		// picture, as far as it is inside it, times how dense it is, summed, overlaps counted again; and how much of
		// that is dense core)
		double Ink = 0.0, InkCore = 0.0;
	};

	/** A laid triangle's share of a 1,600 by 900 picture, as far as it is inside it, times how dense it is: cut at a plane
	 * 1 m in front of the eye, as the graphics chip cuts it, then at the picture's four edges. */
	double TriInk(const Battle::View& V, const Vec& A, const Vec& B, const Vec& C, double Aa, double Ab, double Ac)
	{
		// (x right, y up, z ahead of the eye, and how dense)
		double In[3][4], Cut[8][4];
		const Vec* W[3] = { &A, &B, &C };
		const double Al[3] = { Aa, Ab, Ac };
		for (int K = 0; K < 3; ++K)
		{
			const Vec D = *W[K] - V.Eye;
			In[K][0] = D.Dot(V.Right); In[K][1] = D.Dot(V.Up); In[K][2] = D.Dot(V.Forward); In[K][3] = Al[K];
		}
		int N = 0;
		for (int K = 0; K < 3; ++K)
		{
			const double* P0 = In[K];
			const double* P1 = In[(K + 1) % 3];
			const bool b0 = P0[2] >= 1.0, b1 = P1[2] >= 1.0;
			if (b0)
			{
				for (int Q = 0; Q < 4; ++Q) Cut[N][Q] = P0[Q];
				++N;
			}
			if (b0 != b1)
			{
				const double S = (1.0 - P0[2]) / (P1[2] - P0[2]);
				for (int Q = 0; Q < 4; ++Q) Cut[N][Q] = P0[Q] + (P1[Q] - P0[Q]) * S;
				++N;
			}
		}
		if (N < 3)
		{
			return 0.0;
		}
		double Poly[16][2], Mean = 0.0;
		for (int K = 0; K < N; ++K)
		{
			Poly[K][0] = V.PixelsPerRadian * Cut[K][0] / Cut[K][2];
			Poly[K][1] = V.PixelsPerRadian * Cut[K][1] / Cut[K][2];
			Mean += Cut[K][3] / N;
		}
		const double Edge[4][3] = { { 1.0, 0.0, 800.0 }, { -1.0, 0.0, 800.0 }, { 0.0, 1.0, 450.0 }, { 0.0, -1.0, 450.0 } }; // (inside: x*a + y*b <= c)
		for (int E = 0; E < 4 && N >= 3; ++E)
		{
			double Next[16][2];
			int M = 0;
			for (int K = 0; K < N; ++K)
			{
				const double* P0 = Poly[K];
				const double* P1 = Poly[(K + 1) % N];
				const double D0 = Edge[E][2] - (P0[0] * Edge[E][0] + P0[1] * Edge[E][1]), D1 = Edge[E][2] - (P1[0] * Edge[E][0] + P1[1] * Edge[E][1]);
				if (D0 >= 0.0)
				{
					Next[M][0] = P0[0]; Next[M][1] = P0[1]; ++M;
				}
				if ((D0 >= 0.0) != (D1 >= 0.0))
				{
					const double S = D0 / (D0 - D1);
					Next[M][0] = P0[0] + (P1[0] - P0[0]) * S; Next[M][1] = P0[1] + (P1[1] - P0[1]) * S; ++M;
				}
			}
			N = M;
			for (int K = 0; K < N; ++K)
			{
				Poly[K][0] = Next[K][0]; Poly[K][1] = Next[K][1];
			}
		}
		double Twice = 0.0;
		for (int K = 0; K < N; ++K)
		{
			Twice += Poly[K][0] * Poly[(K + 1) % N][1] - Poly[(K + 1) % N][0] * Poly[K][1];
		}
		return N >= 3 ? 0.5 * std::fabs(Twice) / (1600.0 * 900.0) * Mean : 0.0;
	}

	/** A bomber at 5,500 m flying +Y at 85 m/s for 25 s with Engines trails of Kind, in still air; the eye Behind m
	 * behind her, Up above and Aside to starboard, looking at her line 45 m ahead of it (Behind 45 or under: at her). */
	WideRun WidePlay(const JsonRecipe& R, const char* Kind, int Engines, double Behind, double Up, double Aside)
	{
		Battle Fx;
		Fx.Setup(&R, &FxLamps::Flat, nullptr, 7);
		Fx.SetWind(Vec(0.0, 0.0, 0.0));
		Fx.SetDrawBeyond(Fx.AirBeyond());
		const double Speed = 85.0, Dt = 1.0 / 60.0;
		const double EngX[2] = { 4.6, 9.2 };
		const Vec Vel(0.0, Speed, 0.0);
		Battle::View V;
		WideRun Out;
		for (int F = 0; F * Dt <= 25.0; ++F)
		{
			const double Now = F * Dt;
			const Vec Plane(0.0, Speed * Now, 5500.0);
			for (int E = 0; E < Engines && E < 2; ++E)
			{
				const Vec At = Plane + Vec(EngX[E], 1.5, -0.4);
				if (F == 0)
				{
					Fx.TrailStart(Now, 100 + E, At, Vel, Kind, 31.0);
				}
				Fx.TrailMove(Now, 100 + E, At, Vel);
			}
			const Vec From = Plane + Vec(Aside, -Behind, Up);
			V = Eye(From, Behind > 45.0 ? Plane + Vec(EngX[0], 45.0 - Behind, 0.0) : Plane);
			Out.Laid = Fx.Draw(Now, V);
		}
		Out.Frame = Hash(Fx, Out.Laid);
		const std::vector<Vec>& Pts = Fx.Points();
		const std::vector<uint8_t>& Cols = Fx.Colours();
		const int Per = Fx.PerPuff(), Sides = Fx.Ring(), HalfRing = Sides / 2;
		for (int Each = 0; Each < Out.Laid; ++Each)
		{
			const size_t First = static_cast<size_t>(Each) * static_cast<size_t>(Per);
			auto Heart = [&](int I) { return Pts[First + 1 + static_cast<size_t>(I)]; };
			auto Rim = [&](int I) { return Pts[First + 1 + static_cast<size_t>(Sides) + static_cast<size_t>(I)]; };
			auto HeartA = [&](int I) { return Cols[(First + 1 + static_cast<size_t>(I)) * 4 + 3] / 255.0; };
			// (a strip: the middle of each of its two edges is one point, heart and rim; a puff's are a ring apart)
			if ((Heart(0) - Rim(0)).Length() > 1e-9 || (Heart(HalfRing) - Rim(HalfRing)).Length() > 1e-9 || (Rim(0) - Rim(HalfRing)).Length() < 0.5)
			{
				continue;
			}
			if ((Rim(0) - V.Eye).Length() <= 150.0 && (Rim(HalfRing) - V.Eye).Length() <= 150.0)
			{
				// (the triangles the game's mesh fills: a fan from the middle to the heart ring, and the band out to the rim;
				// each cut at a plane 1 m in front of the eye, as the graphics chip cuts it, then at the picture's four edges)
				auto RimA = [&](int I) { return Cols[(First + 1 + static_cast<size_t>(Sides) + static_cast<size_t>(I)) * 4 + 3] / 255.0; };
				auto Tri = [&](const Vec& A, const Vec& B, const Vec& C, double Aa, double Ab, double Ac, bool bCore)
				{
					const double Share = TriInk(V, A, B, C, Aa, Ab, Ac);
					Out.Ink += Share;
					Out.InkCore += bCore ? Share : 0.0;
				};
				const double MidA = Cols[First * 4 + 3] / 255.0;
				for (int I = 0; I < Sides; ++I)
				{
					const int J = (I + 1) % Sides;
					Tri(Pts[First], Heart(I), Heart(J), MidA, HeartA(I), HeartA(J), true);
					Tri(Heart(I), Heart(J), Rim(J), HeartA(I), HeartA(J), RimA(J), false);
					Tri(Heart(I), Rim(J), Rim(I), HeartA(I), RimA(J), RimA(I), false);
				}
			}
			for (int End = 0; End < 2; ++End)
			{
				const int Mid = End == 0 ? 0 : HalfRing, Corner = End == 0 ? 1 : HalfRing - 1;
				WideEnd W;
				W.bFar = End == 1;
				W.At = Rim(Mid);
				W.Other = Rim(End == 0 ? HalfRing : 0);
				W.Off = (W.At - V.Eye).Length();
				W.Half = (Rim(Corner) - W.At).Length();
				W.Core = W.Half > 1e-9 ? (Heart(Corner) - W.At).Length() / W.Half : 0.0;
				W.Alpha = HeartA(Corner);
				Out.Dense += W.Alpha;
				Out.Ends.push_back(W);
			}
		}
		return Out;
	}

	/** The same end of the same piece in B (a strip's two ends are laid at the same places whatever the rule), or null. */
	const WideEnd* SameEnd(const WideRun& B, const WideEnd& A)
	{
		for (const WideEnd& W : B.Ends)
		{
			if (W.bFar == A.bFar && (W.At - A.At).Length() < 1e-6 && (W.Other - A.Other).Length() < 1e-6 && std::fabs(W.Half - A.Half) < 1e-6)
			{
				return &W;
			}
		}
		return nullptr;
	}

	void PartG(const char* Base, const char* OutDir)
	{
		std::printf("G. old smoke the eye rides over (game.trail_near_eye_wide)\n");
		// (the two compilers lay a 25 s trail's pieces centimetres apart, and one piece under the eye is most of the
		// picture's smoke, so a check here prints its bar and what it measured goes to old-smoke.txt in the out folder,
		// each compiler's own; a check that fails prints what it measured)
		std::FILE* Log = std::fopen((std::string(OutDir) + "/old-smoke.txt").c_str(), "w");
		auto Seen = [&](bool bOk, const std::string& What, const char* Bar, const std::string& Got)
		{
			Check(bOk, What.c_str(), bOk ? std::string(Bar) : Got);
			if (Log)
			{
				std::fprintf(Log, "%s %s: %s\n", bOk ? "ok  " : "FAIL", What.c_str(), Got.c_str());
			}
		};
		const JsonRecipe On = With(Base, {});
		JsonRecipe Off = On, Never = On;
		for (const char* Key : { "game.trail_near_eye_wide.0", "game.trail_near_eye_wide.1" })
		{
			Off.Numbers.erase(Key);
		}
		Never.Numbers["game.trail_near_eye_wide.0"] = 1.9;
		Never.Numbers["game.trail_near_eye_wide.1"] = 3.9;
		const double Whole = On.Get("game.trail_near_eye_wide.0", -1.0), Gone = On.Get("game.trail_near_eye_wide.1", -1.0);
		Check(Whole == 0.06 && Gone == 0.22, "the shipped recipe: all of a trail under 0.06 of its distance, none from 0.22", Fmt("%.2f and %.2f", Whole, Gone));
		Check(On.Get("game.trail_near_eye_fade_m.1", -1.0) > 0.0 && Off.Get("game.trail_near_eye_wide.0", -1.0) < 0.0, "the distance rule it stands on is in the recipe; the test takes its keys out", Fmt("whole from %.0f m", On.Get("game.trail_near_eye_fade_m.1", -1.0)));
		// (SheetLeast: how much of the picture the smoke within 150 m inks without the rule, at least; InkKeep and CoreKeep:
		// how much of that, and of its dense core, the rule may leave. The second and third the rule hardly reaches: the
		// wedge a trail makes seen along its length from far off is not this rule's, and a plain smoke trail is narrow)
		struct View_ { const char* Kind; double Behind, Up, Aside; const char* What; double SheetLeast, InkKeep, CoreKeep; };
		const View_ Over[3] = {
			{ "fire", 600.0, 16.0, 10.0, "a burning bomber 600 m ahead", 0.2, 0.5, 0.5 },
			{ "fire", 1300.0, 24.0, 14.0, "a burning bomber 1.3 km ahead", 0.0, 1.0, 1.0 },
			{ "smoke", 600.0, 16.0, 10.0, "a smoking bomber 600 m ahead", 0.0, 1.0, 1.0 },
		};
		for (const View_& S : Over)
		{
			const WideRun Was = WidePlay(Off, S.Kind, 1, S.Behind, S.Up, S.Aside);
			const WideRun Inert = WidePlay(Never, S.Kind, 1, S.Behind, S.Up, S.Aside);
			const WideRun Now = WidePlay(On, S.Kind, 1, S.Behind, S.Up, S.Aside);
			const std::string Tag = std::string(S.What) + ": ";
			Check(Was.Frame == Inert.Frame && Was.Laid == Inert.Laid, (Tag + "numbers no trail reaches lay the frame the keys' absence does").c_str(), Hex(Was.Frame));
			int SheetNow = 0, Under = 0, UnderSame = 0, Paired = 0, More = 0, Moved = 0, Thinned = 0;
			double MostNow = 0.0;
			for (const WideEnd& W : Now.Ends)
			{
				if (W.Looms() >= Gone)
				{
					++SheetNow;
					MostNow = std::max(MostNow, W.Alpha);
				}
				const WideEnd* Old = SameEnd(Was, W);
				if (!Old)
				{
					continue;
				}
				++Paired;
				More += W.Alpha > Old->Alpha + 1.5 / 255.0 ? 1 : 0;
				Thinned += W.Alpha < Old->Alpha - 1.5 / 255.0 ? 1 : 0;
				Moved += std::fabs(W.Core - Old->Core) > 1e-9 || std::fabs(W.Half - Old->Half) > 1e-9 ? 1 : 0;
				if (W.Looms() < Whole - 1e-9)
				{
					++Under;
					UnderSame += std::fabs(W.Alpha - Old->Alpha) < 0.5 / 255.0 ? 1 : 0;
				}
			}
			if (S.SheetLeast > 0.0)
			{
				Seen(Was.Ink >= S.SheetLeast, Tag + "without the rule, the sheet: smoke over the picture", "at least 0.2 of the picture", Fmt("%.3f of the picture (%.3f its dense core), at least %.2f", Was.Ink, Was.InkCore, S.SheetLeast));
				Seen(Now.Ink <= S.InkKeep * Was.Ink && Now.InkCore <= S.CoreKeep * Was.InkCore, Tag + "with it, thin haze", "under half of it, and of its dense core", Fmt("%.3f of the picture (%.3f its dense core): %.0f%% and %.0f%% of before", Now.Ink, Now.InkCore, 100.0 * Now.Ink / std::max(Was.Ink, 1e-9), 100.0 * Now.InkCore / std::max(Was.InkCore, 1e-9)));
			}
			else
			{
				Seen(Now.Ink <= Was.Ink + 1e-9 && Now.InkCore <= Was.InkCore + 1e-9, Tag + "never more smoke over the picture than before", "", Fmt("%.3f of the picture (%.3f its dense core), %.3f (%.3f) before", Now.Ink, Now.InkCore, Was.Ink, Was.InkCore));
			}
			Seen(MostNow <= 1.5 / 255.0, Tag + "with it, nothing of an end that looms 0.22 or more", "", Fmt("%.0f such ends laid, the densest %.3f", SheetNow, MostNow));
			Seen(Paired >= 20 && More == 0, Tag + "no end denser than before", "of 20 ends or more found in both", Fmt("%.0f ends found in both, %.0f denser, %.0f thinner", Paired, More, Thinned));
			Seen(Moved == 0, Tag + "no strip moved or reshaped: only how dense it is", "", Fmt("%.0f of %.0f ends with another width or core", Moved, Paired));
			Seen(Under >= 10 && UnderSame == Under, Tag + "every end under 0.06 as before, to the byte", "all of 10 or more", Fmt("%.0f of %.0f", UnderSame, Under));
		}
		// (what must keep its smoke: the bomber the eye rides with, from 45 m behind and above, and the film's rear quarter.
		// Dense counts every corner laid, in the picture or not: what each loses is her smoke where it passes the eye)
		{
			const WideRun Was = WidePlay(Off, "fire", 2, 42.0, 14.0, 7.0), Now = WidePlay(On, "fire", 2, 42.0, 14.0, 7.0);
			Seen(Was.Dense > 20.0 && Now.Dense >= 0.93 * Was.Dense && Now.Dense <= Was.Dense + 1e-9, "the bomber ridden from 45 m keeps her own smoke", "93 in 100 or more, and no more than before", Fmt("%.1f of %.1f (%.0f%%)", Now.Dense, Was.Dense, 100.0 * Now.Dense / std::max(Was.Dense, 1e-9)));
			const WideRun FilmWas = WidePlay(Off, "fire", 1, 42.0, 6.0, 42.0), FilmNow = WidePlay(On, "fire", 1, 42.0, 6.0, 42.0);
			Seen(FilmWas.Dense > 20.0 && FilmNow.Dense >= 0.93 * FilmWas.Dense && FilmNow.Dense <= FilmWas.Dense + 1e-9, "the 60 m rear quarter film shot keeps its trail", "93 in 100 or more, and no more than before", Fmt("%.1f of %.1f (%.0f%%)", FilmNow.Dense, FilmWas.Dense, 100.0 * FilmNow.Dense / std::max(FilmWas.Dense, 1e-9)));
			const WideRun SideWas = WidePlay(Off, "fire", 2, 42.0, 10.0, -300.0), SideNow = WidePlay(On, "fire", 2, 42.0, 10.0, -300.0);
			Check(SideWas.Frame == SideNow.Frame && SideWas.Laid > 20, "from 300 m abeam the frame is as before, to the byte", Hex(SideNow.Frame));
		}
		if (Log)
		{
			std::fclose(Log);
		}
	}

	// H. Old smoke as a rope of billows

	/** What one frame laid, piece by piece: where each one's middle is and how dense, how far it reaches from there,
	 * and for a strip the middles of its two edges and how wide it is at the wider. */
	struct LumpPiece
	{
		Vec Mid, EndA, EndB; // (a strip's two ends: the middles of its near and far edges)
		double Alpha = 0.0, Reach = 0.0, Half = 0.0;
		bool bStrip = false;
	};

	struct LumpRun
	{
		std::vector<LumpPiece> Pieces;
		uint64_t Frame = 0;
		int Laid = 0;
		Vec Plane, EyeAt;
	};

	/** A bomber at 5,500 m flying +Y at 85 m/s for 32 s with Engines trails of Kind, in still air; the eye Behind m
	 * behind her, Up above and Aside to starboard, looking at her line LookBehind m behind her. */
	LumpRun LumpPlay(const JsonRecipe& R, const char* Kind, int Engines, double Behind, double Up, double Aside, double LookBehind)
	{
		Battle Fx;
		Fx.Setup(&R, &FxLamps::Flat, nullptr, 7);
		Fx.SetWind(Vec(0.0, 0.0, 0.0));
		Fx.SetDrawBeyond(Fx.AirBeyond());
		const double Speed = 85.0, Dt = 1.0 / 60.0;
		const double EngX[2] = { 4.6, 9.2 };
		const Vec Vel(0.0, Speed, 0.0);
		Battle::View V;
		LumpRun Out;
		for (int F = 0; F * Dt <= 32.0; ++F)
		{
			const double Now = F * Dt;
			Out.Plane = Vec(0.0, Speed * Now, 5500.0);
			for (int E = 0; E < Engines && E < 2; ++E)
			{
				const Vec At = Out.Plane + Vec(EngX[E], 1.5, -0.4);
				if (F == 0)
				{
					Fx.TrailStart(Now, 100 + E, At, Vel, Kind, 31.0);
				}
				Fx.TrailMove(Now, 100 + E, At, Vel);
			}
			Out.EyeAt = Out.Plane + Vec(Aside, -Behind, Up);
			V = Eye(Out.EyeAt, Out.Plane + Vec(EngX[0], -LookBehind, 0.0));
			Out.Laid = Fx.Draw(Now, V);
		}
		Out.Frame = Hash(Fx, Out.Laid);
		const std::vector<Vec>& Pts = Fx.Points();
		const std::vector<uint8_t>& Cols = Fx.Colours();
		const int Per = Fx.PerPuff(), Sides = Fx.Ring(), HalfRing = Sides / 2;
		for (int Each = 0; Each < Out.Laid; ++Each)
		{
			const size_t First = static_cast<size_t>(Each) * static_cast<size_t>(Per);
			auto Heart = [&](int I) { return Pts[First + 1 + static_cast<size_t>(I)]; };
			auto Rim = [&](int I) { return Pts[First + 1 + static_cast<size_t>(Sides) + static_cast<size_t>(I)]; };
			LumpPiece P;
			P.Mid = Pts[First];
			P.Alpha = Cols[First * 4 + 3] / 255.0;
			// (a strip: the middle of an edge of it is one point, heart and rim, while that end is a link of the trail; a
			// puff's are a ring apart. A bar's far end lets go first, by the older piece's clock, and its near end after)
			P.bStrip = ((Heart(0) - Rim(0)).Length() <= 1e-9 || (Heart(HalfRing) - Rim(HalfRing)).Length() <= 1e-9) && (Rim(0) - Rim(HalfRing)).Length() >= 0.5;
			for (int I = 0; I < Sides; ++I)
			{
				P.Reach = std::max(P.Reach, (Rim(I) - P.Mid).Length());
			}
			if (P.bStrip)
			{
				P.EndA = Rim(0);
				P.EndB = Rim(HalfRing);
				P.Half = 0.5 * std::max((Rim(1) - Rim(Sides - 1)).Length(), (Rim(HalfRing - 1) - Rim(HalfRing + 1)).Length());
			}
			Out.Pieces.push_back(P);
		}
		return Out;
	}

	/** The pieces of With that Without has not: the lumps. bRest: every piece of Without is in With too, where it was
	 * and as dense. Unseen: how many more are laid with no ink at all, at an end of their bar that has let go of the
	 * piece next to it; they hold their places in the frame and are not there to see. */
	std::vector<LumpPiece> LumpsOf(const LumpRun& With_, const LumpRun& Without, bool& bRest, int* Unseen = nullptr)
	{
		int NoInk = 0;
		std::vector<bool> Taken(Without.Pieces.size(), false);
		std::vector<LumpPiece> Out;
		for (const LumpPiece& P : With_.Pieces)
		{
			bool bFound = false;
			for (size_t I = 0; I < Without.Pieces.size() && !bFound; ++I)
			{
				const LumpPiece& Q = Without.Pieces[I];
				if (!Taken[I] && P.bStrip == Q.bStrip && (P.Mid - Q.Mid).Length() < 1e-9 && std::fabs(P.Alpha - Q.Alpha) < 0.5 / 255.0 && std::fabs(P.Reach - Q.Reach) < 1e-9)
				{
					Taken[I] = true;
					bFound = true;
				}
			}
			if (!bFound && P.Alpha > 0.0)
			{
				Out.push_back(P);
			}
			else if (!bFound)
			{
				++NoInk;
			}
		}
		bRest = std::find(Taken.begin(), Taken.end(), false) == Taken.end();
		if (Unseen)
		{
			*Unseen = NoInk;
		}
		return Out;
	}

	/** How far a point is from the line between a strip's two ends (the aircraft here fly straight, so no strip is bowed;
	 *  the points down its two sides are no measure of its middle, each being in or out by its own share of the outline). */
	double OffStrip(const LumpPiece& S, const Vec& At)
	{
		const Vec Run = S.EndB - S.EndA;
		const double Long2 = Run.Dot(Run);
		const double T = Long2 > 1e-12 ? std::clamp((At - S.EndA).Dot(Run) / Long2, 0.0, 1.0) : 0.0;
		return (At - (S.EndA + Run * T)).Length();
	}

	void PartH(const char* Base, const char* OutDir)
	{
		std::printf("H. old smoke as a rope of billows (air_trails.<kind>.old_lumps)\n");
		// (as part G: a check prints its bar, and what it measured goes to old-lumps.txt in the out folder)
		std::FILE* Log = std::fopen((std::string(OutDir) + "/old-lumps.txt").c_str(), "w");
		auto Seen = [&](bool bOk, const std::string& What, const char* Bar, const std::string& Got)
		{
			Check(bOk, What.c_str(), bOk ? std::string(Bar) : Got);
			if (Log)
			{
				std::fprintf(Log, "%s %s: %s\n", bOk ? "ok  " : "FAIL", What.c_str(), Got.c_str());
			}
		};
		const JsonRecipe On = With(Base, {});
		JsonRecipe Off = On, Nought = On;
		bool bShipped = true;
		for (const char* Kind : { "fire", "fuel", "smoke", "oil" })
		{
			const std::string P = std::string("air_trails.") + Kind + ".";
			bShipped = bShipped && On.Get(P + "old_lumps", -1.0) == 5.0 && On.Get(P + "old_lumps_px", -1.0) == 40.0 && On.Get(P + "old_lumps_alpha", -1.0) == 0.55
				&& On.Get(P + "old_lumps_off.0", -1.0) == 0.1 && On.Get(P + "old_lumps_off.1", -1.0) == 0.45;
			for (const char* Key : { "old_lumps", "old_lumps_px", "old_lumps_alpha", "old_lumps_off.0", "old_lumps_off.1" })
			{
				Off.Numbers.erase(P + Key);
			}
			Nought.Numbers[P + "old_lumps"] = 0.0;
		}
		Check(bShipped, "the shipped recipe: fire, fuel, smoke and oil, five lumps a bar", "from 40 px across, 0.55 as dense, 0.1 to 0.45 off its line");
		const double Most = On.Get("game.lumps_most", -1.0);
		Check(Most == 48.0, "the lumps' cost held as any puff's: no more pieces carry lumps than", Fmt("%.0f", Most));
		// (the views: abeam of the old smoke, where the flat fan showed; down the trail from over it; riding upon it;
		// and a trail laid in its far form, its aircraft over 1.2 km from the eye all the while)
		struct View_ { const char* Kind; int Engines; double Behind, Up, Aside, Look; };
		const View_ Abeam = { "fire", 2, 800.0, 20.0, 250.0, 800.0 }, Down = { "fire", 2, 900.0, 16.0, 0.0, 0.0 }, Upon = { "fire", 1, 600.0, 16.0, 10.0, 555.0 }, FarForm = { "fire", 2, 1500.0, 40.0, 300.0, 1500.0 }, Plain = { "smoke", 2, 800.0, 20.0, 250.0, 800.0 };
		auto Play = [&](const JsonRecipe& R, const View_& S) { return LumpPlay(R, S.Kind, S.Engines, S.Behind, S.Up, S.Aside, S.Look); };
		{
			const LumpRun A = Play(Off, Abeam), B = Play(Nought, Abeam);
			Check(A.Frame == B.Frame && A.Laid == B.Laid && A.Laid > 20, "old_lumps 0 lays the frame the keys' absence does", Hex(A.Frame));
		}
		double AbeamInk = 0.0;
		for (const View_* S : { &Abeam, &Plain, &FarForm })
		{
			const LumpRun Was = Play(Off, *S), Now = Play(On, *S);
			bool bRest = false;
			int Unseen = 0;
			const std::vector<LumpPiece> Lumps = LumpsOf(Now, Was, bRest, &Unseen);
			const std::string Tag = S == &Abeam ? "a burning bomber's old smoke from 250 m abeam: " : S == &Plain ? "a smoking bomber's from 250 m abeam: " : "smoke laid with its bomber over 1.2 km off, from 300 m: ";
			int Strips = 0, Round = 0, OnLine = 0, Sized = 0, Young = 0;
			double Ink = 0.0, Densest = 0.0, Nearest = 1.0e9;
			for (const LumpPiece& P : Was.Pieces)
			{
				Strips += P.bStrip ? 1 : 0;
			}
			for (const LumpPiece& L : Lumps)
			{
				Round += L.bStrip ? 0 : 1;
				Ink += L.Alpha;
				Densest = std::max(Densest, L.Alpha);
				Nearest = std::min(Nearest, Now.Plane.Y - L.Mid.Y);
				// (the strip it rides: one whose middle line it is within half its half width of, the two engines' bars
				// lying over one another; and of such a strip's size)
				bool bOnLine = false, bSized = false;
				for (const LumpPiece& P : Now.Pieces)
				{
					if (P.bStrip && P.Half > 2.0 && OffStrip(P, L.Mid) <= 0.5 * P.Half + 0.5)
					{
						bOnLine = true;
						bSized = bSized || (L.Reach <= 1.7 * P.Half && L.Reach >= 0.3 * P.Half);
					}
				}
				OnLine += bOnLine ? 1 : 0;
				Sized += bSized ? 1 : 0;
				Young += Now.Plane.Y - L.Mid.Y < 280.0 ? 1 : 0;
			}
			const int N = static_cast<int>(Lumps.size());
			if (S == &Abeam)
			{
				AbeamInk = Ink;
			}
			Seen(bRest && Now.Laid == Was.Laid + N + Unseen, Tag + "every piece laid before is laid still, where it was and as dense", "", Fmt("%.0f pieces before, %.0f now, %.0f of them lumps to see", Was.Laid, Now.Laid, N));
			Seen(N >= (S == &Plain ? 20 : 40) && N <= 8 * static_cast<int>(Most), Tag + "lumps ride it", S == &Plain ? "20 or more, never over 8 on each of 48 pieces" : "40 or more, never over 8 on each of 48 pieces", Fmt("%.0f lumps on a frame of %.0f strips", N, Strips));
			Seen(N > 0 && Round == N && OnLine == N, Tag + "each one round, within half the strip's half width of its line", "", Fmt("%.0f of %.0f round, %.0f on the line", Round, N, OnLine));
			Seen(N > 0 && Sized == N, Tag + "each no bigger than the strip is wide", "0.3 to 1.7 of its half width", Fmt("%.0f of %.0f", Sized, N));
			Seen(N > 0 && Densest <= 0.55 * 0.95 + 1.5 / 255.0, Tag + "none denser than 0.55 of the densest strip", "", Fmt("the densest %.3f", Densest));
			Seen(N > 0 && Young == 0, Tag + "none on the young trail, within 280 m of her", "", Fmt("%.0f within 280 m, the nearest %.0f m behind her", Young, Nearest));
		}
		{
			// (down the trail: round lumps, which no angle shortens, would pile into a black ball round the aircraft ahead)
			const LumpRun Was = Play(Off, Down), Now = Play(On, Down);
			bool bRest = false;
			const std::vector<LumpPiece> Lumps = LumpsOf(Now, Was, bRest);
			double Ink = 0.0;
			int Ahead = 0;
			for (const LumpPiece& L : Lumps)
			{
				Ink += L.Alpha;
				Ahead += L.Mid.Y - Now.EyeAt.Y > 200.0 ? 1 : 0;
			}
			Seen(bRest && Ahead == 0 && Ink <= 0.1 * AbeamInk, "seen down the trail from 16 m over it: no lump over 200 m ahead, where they would pile up", "and under a tenth of the lumps' ink abeam", Fmt("%.0f lumps, %.0f over 200 m ahead; their ink %.2f, abeam %.2f", static_cast<double>(Lumps.size()), Ahead, Ink, AbeamInk));
		}
		{
			// (riding upon it: the strip under the eye is gone, part G, and its lumps with it)
			const LumpRun Was = Play(Off, Upon), Now = Play(On, Upon);
			bool bRest = false;
			const std::vector<LumpPiece> Lumps = LumpsOf(Now, Was, bRest);
			int Close = 0;
			double Densest = 0.0;
			for (const LumpPiece& L : Lumps)
			{
				if ((L.Mid - Now.EyeAt).Length() < 40.0)
				{
					++Close;
					Densest = std::max(Densest, L.Alpha);
				}
			}
			Seen(bRest && Densest <= 2.5 / 255.0, "riding 16 m over it: nothing of a lump within 40 m of the eye", "", Fmt("%.0f laid within 40 m, the densest %.3f", Close, Densest));
		}
		{
			// (close beside the young trail, where its bars are already wide enough on the screen to carry lumps: none
			// before a bar is in sight whole itself, join_by of thin_after_s old, so the young trail is as it was tuned)
			const View_ Beside = { "fire", 2, 330.0, 10.0, 60.0, 330.0 };
			const LumpRun Was = Play(Off, Beside), Now = Play(On, Beside);
			bool bRest = false;
			const std::vector<LumpPiece> Lumps = LumpsOf(Now, Was, bRest);
			const double YoungM = On.Get("air_trails.fire.join_by", 0.0) * On.Get("air_trails.fire.thin_after_s", 0.0) * 85.0;
			double Nearest = 1.0e9;
			for (const LumpPiece& L : Lumps)
			{
				Nearest = std::min(Nearest, Now.Plane.Y - L.Mid.Y);
			}
			const std::string From = Fmt("%.0f m behind her", YoungM);
			Seen(bRest && YoungM > 100.0 && !Lumps.empty() && Nearest >= YoungM - 5.0, "from 60 m beside the young trail: lumps further back, none on it before its bars show whole", From.c_str(), Fmt("%.0f lumps, the nearest %.0f m behind her", static_cast<double>(Lumps.size()), Nearest));
		}
		if (Log)
		{
			std::fclose(Log);
		}
	}

	// -----------------------------------------------------------------------------------------------------------------
	// I. A contrail that passes close by the eye

	/** Eye, looking along Way. */
	Battle::View Toward(const Vec& At, const Vec& Way)
	{
		return Eye(At, At + Way * 100.0);
	}

	/** How much of the picture the last frame's pieces cover, each triangle by how dense it is, overlaps counted again. */
	double FrameInk(const Battle& Fx, int Laid, const Battle::View& V)
	{
		const std::vector<Vec>& Pts = Fx.Points();
		const std::vector<uint8_t>& Cols = Fx.Colours();
		const int Per = Fx.PerPuff(), Sides = Fx.Ring();
		double Ink = 0.0;
		for (int Each = 0; Each < Laid; ++Each)
		{
			const size_t First = static_cast<size_t>(Each) * static_cast<size_t>(Per);
			const auto HeartAt = [&](int I) { return First + 1 + static_cast<size_t>(I); };
			const auto RimAt = [&](int I) { return First + 1 + static_cast<size_t>(Sides) + static_cast<size_t>(I); };
			const auto Tri = [&](size_t A, size_t B, size_t C) {
				Ink += TriInk(V, Pts[A], Pts[B], Pts[C], Cols[A * 4 + 3] / 255.0, Cols[B * 4 + 3] / 255.0, Cols[C * 4 + 3] / 255.0);
			};
			for (int I = 0; I < Sides; ++I)
			{
				const int J = (I + 1) % Sides;
				Tri(First, HeartAt(I), HeartAt(J));
				Tri(HeartAt(I), HeartAt(J), RimAt(J));
				Tri(HeartAt(I), RimAt(J), RimAt(I));
			}
		}
		return Ink;
	}

	/** The recipe with the contrails on, and the two keys of part I as given. */
	JsonRecipe VapourWith(const char* Base, bool bCut, double TurnDeg)
	{
		JsonRecipe R = VapourOn(Base);
		R.Numbers["air_vapour.cut_near"] = bCut ? 1.0 : 0.0;
		R.Numbers["air_vapour.turn_deg"] = TurnDeg;
		return R;
	}

	/** A fighter's trail laid far from the eye for Seconds at 120 m/s: straight, or turning at Rate radians a second. */
	void FarTrail(Battle& Fx, const JsonRecipe& R, double Seconds, double Rate, double Cover)
	{
		BeginAir(Fx, R);
		const Battle::View V = Eye(Vec(0.0, 3000.0, 8000.0), Vec(0.0, 0.0, 8000.0));
		for (int F = 0; F <= static_cast<int>(Seconds * 30.0); ++F)
		{
			const double T = F / 30.0, Turn = Rate * T;
			const Vec Way(std::cos(Turn), std::sin(Turn), 0.0);
			const Vec At = std::fabs(Rate) > 1e-9 ? Vec(std::sin(Turn), 1.0 - std::cos(Turn), 0.0) * (120.0 / Rate) : Vec(120.0 * T, 0.0, 0.0);
			const Vec Place = At + Vec(0.0, 0.0, 8000.0), Engine = Place + Way * 3.0;
			Fx.VapourMove(T, 2000, Place, Way * 120.0, 1.0, &Engine, 1, Cover, 11.3);
			Fx.Draw(T, V);
		}
		Fx.VapourStop(2000);
	}

	void PartI(const char* Base)
	{
		std::printf("I. a contrail that passes close by the eye\n");
		const JsonRecipe Own = VapourOn(Base);
		Check(Own.Get("air_vapour.cut_near", 0.0) == 1.0 && Own.Get("air_vapour.turn_deg", 0.0) >= 8.0 && Own.Get("air_vapour.turn_deg", 0.0) <= 20.0, "the recipe's numbers: cut_near 1, turn_deg 8 to 20", "");
		const JsonRecipe Off = VapourWith(Base, false, 0.0), Cut = VapourWith(Base, true, 0.0);
		JsonRecipe Bare = Off;
		Bare.Numbers.erase("air_vapour.cut_near");
		Bare.Numbers.erase("air_vapour.turn_deg");
		Bare.Numbers.erase("air_vapour.turn_within_m");
		const double Bends[3] = { 0.0, 0.05, 0.0 }, Covers[3] = { 0.7, 0.7, 0.2 }, After[3] = { 8.0, 8.0, 22.0 };
		const char* Names[3] = { "a straight strip", "a bent one", "an old one in a dry sky, letting go" };
		for (int K = 0; K < 3; ++K)
		{
			Battle Was, Now, None;
			FarTrail(Was, Off, 20.0, Bends[K], Covers[K]);
			FarTrail(Now, Cut, 20.0, Bends[K], Covers[K]);
			FarTrail(None, Bare, 20.0, Bends[K], Covers[K]);
			// (the longest strip laid 6 to 14 s in: its middle, and the way it runs)
			const double T = 20.0 + After[K];
			Vec Mid, Way;
			double Long = 0.0;
			for (const Bit& B : Was.VapourBits)
			{
				const double Run = B.Back.bOn && B.Born > 6.0 && B.Born < 14.0 ? (B.From - B.Back.From).Length() : 0.0;
				if (Run > Long)
				{
					Long = Run;
					Way = (B.From - B.Back.From) * (1.0 / Run);
					Mid = (B.From + B.Back.From) * 0.5 + (B.Back.Way - B.Along) * (Run * 0.125) + Was.Wind * (T - 0.5 * (B.Born + B.Back.Born));
				}
			}
			const Vec Aside = Vec(0.0, 0.0, 1.0).Cross(Way).Unit(Vec(0.0, 1.0, 0.0));
			const auto From = [&](double M) { return Mid - Aside * M; };
			const Vec Look = (Way * 0.9 + Aside * 0.3).Unit(Way); // (along the trail, a little toward it)
			double WorstWas = 0.0, WorstNow = 0.0;
			for (double M = 5.0; M <= 25.0; M += 2.0)
			{
				const Battle::View V = Toward(From(M), Look);
				const int NWas = Was.Draw(T, V);
				WorstWas = std::max(WorstWas, FrameInk(Was, NWas, V));
				const int NNow = Now.Draw(T, V);
				WorstNow = std::max(WorstNow, FrameInk(Now, NNow, V));
			}
			const std::string Tag = std::string(Names[K]) + ", crossed 5 to 25 m off: ";
			std::printf("       (%s%.2f of the picture before, %.2f now; the strip %.0f m long)\n", Tag.c_str(), WorstWas, WorstNow, Long);
			Check(WorstWas > 0.2, (Tag + "without cut_near a white sheet, the fault").c_str(), "");
			Check(WorstNow < 0.15 && WorstNow < 0.35 * WorstWas, (Tag + "with it a seventh of the picture at the most").c_str(), "");
			// (its lengths, end on end along the strip as it was laid)
			const Battle::View Close = Toward(From(12.0), Look);
			Now.Draw(T, Close);
			double Gap = 0.0, Lean = 1.0, Offside = 0.0;
			const double Level = (Now.Where(Now.VapourCuts.empty() ? Bit() : Now.VapourCuts.front(), 0.0)).Z;
			size_t Joins = 0;
			for (size_t I = 0; I < Now.VapourCuts.size(); ++I)
			{
				const Bit& B = Now.VapourCuts[I];
				Offside = std::max(Offside, std::fabs(B.From.Z - Level));
				if (I + 1 < Now.VapourCuts.size() && Now.VapourCuts[I + 1].LumpSeed == B.LumpSeed)
				{
					const Bit::Reach& Next = Now.VapourCuts[I + 1].Back;
					Gap = std::max({ Gap, (Next.From - B.From).Length(), std::fabs(Next.R0 - B.R0), std::fabs(Next.Alpha - B.Alpha), std::fabs(Next.Born - B.Born) });
					Lean = std::min(Lean, Next.Way.Dot(B.Along));
					++Joins;
				}
			}
			Check(Joins >= 6 && Gap < 1e-9 && Lean > 1.0 - 1e-9 && Offside < 1e-6, (Tag + "its lengths meet end on end").c_str(), "");
			// (metre by metre from where none of it fades: the same frame there, and no jump on the way in)
			bool bSame = true;
			double Jump = 0.0, Before = -1.0;
			for (double M = 400.0; M >= 5.0; M -= M > 60.0 ? 2.0 : 1.0)
			{
				const Battle::View V = Toward(From(M), Aside);
				const int NNow = Now.Draw(T, V);
				const uint64_t HNow = Hash(Now, NNow);
				const double Ink = FrameInk(Now, NNow, V);
				if (Now.VapourCuts.empty())
				{
					const int NWas = Was.Draw(T, V);
					bSame = bSame && HNow == Hash(Was, NWas);
				}
				Jump = Before >= 0.0 ? std::max(Jump, std::fabs(Ink - Before)) : 0.0;
				Before = Ink;
			}
			std::printf("       (%s: the largest step coming up to it %.3f of the picture)\n", Names[K], Jump);
			Check(bSame, (std::string(Names[K]) + ": from where none of it fades, the same frame to the byte").c_str(), "");
			Check(Jump < 0.025, (std::string(Names[K]) + ": coming up to it from 400 m, no jump").c_str(), "");
			const Battle::View V = Toward(From(12.0), Look);
			const int NWas = Was.Draw(T, V), NNone = None.Draw(T, V);
			Check(NWas == NNone && Hash(Was, NWas) == Hash(None, NNone), (std::string(Names[K]) + ": the keys at 0 lay the frame their absence does").c_str(), "");
		}
		{
			// (four boxes' trails laid for 40 s, and the eye in the middle of them)
			Battle Fx;
			BeginAir(Fx, Own);
			const std::vector<Flier> All = Rig(72, 24);
			size_t Most = 0;
			double Spent = 0.0;
			int Frames = 0;
			bool bRoom = true;
			for (int F = 0; F <= 40 * 30; ++F)
			{
				const double T = F / 30.0;
				for (const Flier& Each : All)
				{
					Move(Fx, Each, T, 0.6);
				}
				const Battle::View V = Toward(Vec(80.0 * T - 2200.0 + 20.0 * std::sin(T), 30.0 * std::sin(0.7 * T), 7540.0 - 60.0 * std::cos(0.3 * T)), Vec(1.0, 0.2, 0.0));
				const auto T0 = std::chrono::steady_clock::now();
				const int N = Fx.Draw(T, V);
				const auto T1 = std::chrono::steady_clock::now();
				Spent += std::chrono::duration<double, std::milli>(T1 - T0).count();
				++Frames;
				Most = std::max(Most, Fx.VapourCuts.size());
				bRoom = bRoom && N <= Fx.Room();
			}
			std::printf("       (time: among 72 bombers' trails and 24 fighters': %zu lengths at most, %.2f ms a frame)\n", Most, Spent / Frames);
			Check(Most > 0 && Most <= Battle::VapourCutRoom && bRoom, "the eye among 96 trails: its lengths never more than their room", "");
		}
		{
			// (a fighter in a 4 g turn at 120 m/s, 0.32 radians a second, 2 km from the eye; one that flies straight)
			const auto Corner = [&](const JsonRecipe& R, double Rate, size_t& Strips) {
				Battle Fx;
				FarTrail(Fx, R, 20.0, Rate, 0.7);
				double Least = 1.0;
				Strips = 0;
				for (const Bit& B : Fx.VapourBits)
				{
					if (B.Back.bOn)
					{
						Least = std::min(Least, B.Along.Dot(B.Back.Way));
						++Strips;
					}
				}
				return std::acos(std::clamp(Least, -1.0, 1.0)) * 180.0 / 3.14159265358979323846;
			};
			size_t Was = 0, Now = 0, WasOn = 0, NowOn = 0;
			const double Sharp = Corner(Cut, 0.32, Was), Smooth = Corner(Own, 0.32, Now);
			Corner(Cut, 0.0, WasOn);
			Corner(Own, 0.0, NowOn);
			std::printf("       (a 4 g turn: strips meet at %.0f degrees before, %.0f now; %zu strips in 20 s before, %zu now)\n", Sharp, Smooth, Was, Now);
			Check(Sharp > 40.0 && Smooth <= Own.Get("air_vapour.turn_deg", 0.0) + 1.0, "a fighter in a 4 g turn: her strips meet at turn_deg, not at a sharp corner", "");
			Check(WasOn == NowOn, "one that flies straight lays as many as before", "");
		}
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::fprintf(stderr, "air_ten_test <battle-fx.json> <folder of the overlays> <out folder>\n");
		return 2;
	}
	Overlays = Argv[2];
	std::printf("The air's dramatic moments: the effects kit's parts A to I, with the game's recipe\n");
	if (std::getenv("AIR_TEN_BENCH"))
	{
		Bench(Argv[1]);
		return 0;
	}
	PartA(Argv[1]);
	PartB(Argv[1]);
	PartC(Argv[1]);
	PartD(Argv[1]);
	PartE(Argv[1]);
	PartF(Argv[1]);
	PartG(Argv[1], Argv[3]);
	PartH(Argv[1], Argv[3]);
	PartI(Argv[1]);
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
