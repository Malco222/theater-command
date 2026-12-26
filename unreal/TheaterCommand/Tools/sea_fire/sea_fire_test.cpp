// The sea battle's fires as moving pictures (Effects/TheaterFxCore's SetFilm; the owner, 23 December 2026: "the fire in
// the water doesnt look real"), on a scripted sea with the game's own recipe and the kit's own code, no engine.
//
//   - without SetFilm nothing of the kit changes: a scripted 40 seconds of burning oil, a burning ship under way, a fire
//     put out, guns and shells, seen from four eyes, laid to the byte as the kit laid it before (run.sh holds the printed
//     sum to golden-film-off.txt), and Films() is empty;
//   - with it, burning oil and a burning ship are laid of pictures only: no orange cone, no soft disc of smoke; every
//     number the material is told is in its range, every point is a number, a piece that shows no picture is told none;
//   - each flame stands on its fire's seat, each billow of smoke stands clear of the sea;
//   - a fire has flames at every moment from its first seconds to its end, never a gap, and none soon after it; put out,
//     they sink and are gone; and no flame comes or goes at a stroke (from one frame to the next);
//   - it takes no more places of the kit's room than the cones and discs did;
//   - seen from 5 km off, a burning ship's smoke is one trail that hangs together, never a row of dark balls (the Mac's first
//     pictures from far off, 24 December): of the places it darkens, how many are joined to its biggest part;
//   - a ship on fire at both ends that turns takes her smoke with her: over her keel, its foot on her deck;
//   - the picture's places on a puff: its corners on the rim, its foot the rim's lower edge, inside it everywhere else.
//
//     Tools/sea_fire/run.sh [out folder]
//     sea_fire_test <battle-fx.json>          (built with SEA_FIRE_BEFORE: the first line only, against a kit older than filmed fires)
#include "../fx_lamps/fx_lamps_recipe.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using TheaterFx::Battle;
	using TheaterFx::Vec;

	double Sea(void*, double, double)
	{
		return 0.0;
	}

	bool ReadRecipe(const char* Path, FxLamps::JsonRecipe& Out)
	{
		std::ifstream File(Path);
		std::stringstream Text;
		Text << File.rdbuf();
		LandJson::Json Parsed;
		std::string Error;
		if (!LandJson::Parse(Text.str(), Parsed, Error))
		{
			std::printf("%s: %s\n", Path, Error.c_str());
			return false;
		}
		Out.Walk(Parsed, "");
		return true;
	}

	Battle::View Looking(const Vec& Eye, const Vec& At)
	{
		Battle::View V;
		V.Eye = Eye;
		V.Forward = (At - Eye).Unit(Vec(1.0, 0.0, 0.0));
		V.Right = Vec(-V.Forward.Y, V.Forward.X, 0.0).Unit(Vec(0.0, 1.0, 0.0)); // (the engine's own hand: Y to the right of X)
		V.Up = V.Forward.Cross(V.Right);
		if (V.Up.Z < 0.0)
		{
			V.Up = V.Up * -1.0;
		}
		V.PixelsPerRadian = 1100.0;
		V.Sun = Vec(-0.3, 0.7, 0.65).Unit(Vec(0.0, 0.0, 1.0));
		return V;
	}

	const std::vector<Battle::View>& Eyes()
	{
		static const std::vector<Battle::View> All = {
			Looking(Vec(-330.0, 0.0, 25.0), Vec(0.0, 0.0, 20.0)), // from a ship's deck
			Looking(Vec(-90.0, 40.0, 12.0), Vec(0.0, 0.0, 10.0)), // close by
			Looking(Vec(200.0, -600.0, 450.0), Vec(0.0, 0.0, 0.0)), // from an aircraft
			Looking(Vec(6000.0, 0.0, 60.0), Vec(0.0, 0.0, 40.0)), // from over the horizon's edge
		};
		return All;
	}

	void Begin(Battle& Kit, const FxLamps::JsonRecipe& Recipe)
	{
		Kit.Setup(&Recipe, &Sea, nullptr, 23);
		Kit.SetSrgbBytes(true);
		Kit.UseSea();
		Kit.SetWind(Vec(6.0, 2.0, 0.0));
	}

	constexpr double Step = 1.0 / 30.0;
	const Vec Slick(0.0, 0.0, 0.0), Left(160.0, -140.0, 0.0), Deck(-20.0, 90.0, 9.0), Hosed(60.0, 260.0, 8.0); // (the hosed fire well clear of the ship's way)

	/** The script: oil burning from before the start and oil lit at 2 s, a ship on fire under way, a deck fire put out at 12 s. */
	void Script(Battle& Kit, double Was, double Now, bool bGuns)
	{
		auto Due = [&](double T) { return Was < T && Now >= T; };
		if (Was < 0.0)
		{
			Kit.OilFire(0.0, 7, Slick, 100.0, "sunk", 30.0, 60.0);
			Kit.Burn(0.0, Deck, 18.0, 1.0e6, 3, true);
			Kit.Burn(0.0, Hosed, 14.0, 1.0e6, 4, true);
		}
		if (Due(2.0))
		{
			Kit.OilFire(2.0, 8, Left, 60.0, "burning", 0.0, 0.0);
		}
		if (Due(12.0))
		{
			Kit.BurnOut(12.0, 4, 6.0, "water");
		}
		Kit.BurnMove(Now, 3, Deck + Vec(8.0 * Now, 0.0, 0.0), Vec(8.0, 0.0, 0.0));
		if (bGuns)
		{
			for (int Shot = 0; Shot < 8; ++Shot)
			{
				if (Due(1.0 + 4.0 * Shot))
				{
					Kit.SeaSplash(Now, Vec(40.0 + 30.0 * Shot, -60.0, 0.0), 356.0);
					Kit.Muzzle(Now, Vec(-60.0, 90.0, 12.0), Vec(0.0, 1.0, 0.2), "naval_heavy", "water");
				}
			}
		}
	}

	uint64_t Folded(uint64_t Sum, const void* From, size_t Bytes)
	{
		const unsigned char* At = static_cast<const unsigned char*>(From);
		for (size_t I = 0; I < Bytes; ++I)
		{
			Sum = (Sum ^ At[I]) * 1099511628211ull;
		}
		return Sum;
	}

	/** The script as the kit lays it with no filmed fires asked for: every point and colour of every frame, one sum. */
	void PrintPlainSum(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Kit;
		Begin(Kit, Recipe);
		uint64_t Sum = 14695981039346656037ull;
		long Laid = 0;
		double Was = -1.0;
		for (int Frame = 0; Frame < 1200; ++Frame)
		{
			const double Now = Frame * Step;
			Script(Kit, Was, Now, true);
			Was = Now;
			const int Puffs = Kit.Draw(Now, Eyes()[static_cast<size_t>(Frame) % Eyes().size()]);
			Laid += Puffs;
			const size_t Points = static_cast<size_t>(Puffs) * static_cast<size_t>(Kit.PerPuff());
			for (size_t I = 0; I < Points; ++I)
			{
				const Vec& P = Kit.Points()[I];
				const double Three[3] = { P.X, P.Y, P.Z };
				Sum = Folded(Sum, Three, sizeof(Three));
			}
			Sum = Folded(Sum, Kit.Colours().data(), Points * 4);
		}
		std::printf("without filmed fires: %ld pieces laid in 1200 frames, sum %016llx\n", Laid, static_cast<unsigned long long>(Sum));
	}
}

#ifndef SEA_FIRE_BEFORE
namespace
{
	int Checks = 0, Failed = 0;

	void Check(const char* What, bool bPassed, const std::string& Why = "")
	{
		++Checks;
		if (!bPassed)
		{
			++Failed;
		}
		std::printf("  %s %s%s%s\n", bPassed ? "ok  " : "FAIL", What, Why.empty() ? "" : ": ", Why.c_str());
	}

	constexpr int Told = Battle::FilmTold;

	/** One laid piece of a frame. */
	struct Piece
	{
		const Vec* Points;
		const uint8_t* Colours;
		const float* Film;
	};

	std::vector<Piece> Pieces(const Battle& Kit, int Puffs)
	{
		std::vector<Piece> All;
		const size_t Each = static_cast<size_t>(Kit.PerPuff());
		for (size_t I = 0; I < static_cast<size_t>(Puffs); ++I)
		{
			All.push_back({ &Kit.Points()[I * Each], &Kit.Colours()[I * Each * 4], &Kit.Films()[I * Told] });
		}
		return All;
	}

	/** The middle of a flame's foot: the picture's two lower corners. */
	Vec FootOf(const Battle& Kit, const Piece& P)
	{
		const int Ring = Kit.Ring();
		return (P.Points[1 + Ring] + P.Points[1 + Ring + Ring / 4]) * 0.5;
	}

	double LevelFar(const Vec& A, const Vec& B)
	{
		return std::hypot(A.X - B.X, A.Y - B.Y);
	}

	void CheckSpots(const Battle& Kit)
	{
		const int Ring = Kit.Ring();
		bool bInside = true, bRim = true, bFoot = true;
		int Corners = 0;
		for (int I = 0; I < Kit.PerPuff(); ++I)
		{
			double U = -1.0, V = -1.0;
			Kit.FilmSpot(I, U, V);
			const bool bOnRim = U == 0.0 || U == 1.0 || V == 0.0 || V == 1.0;
			bInside = bInside && U >= 0.0 && U <= 1.0 && V >= 0.0 && V <= 1.0;
			bRim = bRim && bOnRim == (I > Ring);
			Corners += (U == 0.0 || U == 1.0) && (V == 0.0 || V == 1.0) ? 1 : 0;
			if (I > Ring && I <= Ring + 1 + Ring / 4)
			{
				bFoot = bFoot && V == 1.0;
			}
		}
		Check("the rings divide by four, so the picture's corners fall on points", Ring % 4 == 0, std::to_string(Ring) + " a ring");
		Check("every point lies in the picture, the outer ring on its border and nothing else", bInside && bRim);
		Check("the border has its four corners, and its foot starts at the outer ring's first point", Corners == 4 && bFoot, std::to_string(Corners) + " corners");
	}

	void CheckFilmed(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Kit, Plain;
		Begin(Kit, Recipe);
		Begin(Plain, Recipe);
		Check("a kit not asked for filmed fires has none", !Kit.HasFilm() && Kit.Films().empty());
		Kit.SetFilm(true, true);
		CheckSpots(Kit);

		long Flames = 0, Smoke = 0, NoPicture = 0, Asked = 0, AskedPlain = 0;
		bool bRanges = true, bOneFilm = true, bNumbers = true, bSeated = true, bClear = true, bNoneTold = true;
		double Farthest = 0.0, Lowest = 1.0e9, Jump = 0.0;
		int LeastOnSlick = 1000, LeastOnShip = 1000, LeastOnLate = 1000, HosedLate = 0, SlickLate = 0;
		double Was = -1.0;
		std::vector<double> SeenBefore(Eyes().size(), -1.0);
		for (int Frame = 0; Frame < 1200; ++Frame)
		{
			const double Now = Frame * Step;
			Script(Kit, Was, Now, false);
			Script(Plain, Was, Now, false);
			Was = Now;
			const Vec Ship = Deck + Vec(8.0 * Now, 0.0, 0.0);
			for (size_t Eye = 0; Eye < Eyes().size(); ++Eye)
			{
				const Battle::View& View = Eyes()[Eye];
				const int Puffs = Kit.Draw(Now, View);
				Asked += static_cast<long>(Kit.PuffsAsked());
				Plain.Draw(Now, View);
				AskedPlain += static_cast<long>(Plain.PuffsAsked());
				int OnSlick = 0, OnShip = 0, OnLate = 0, OnHosed = 0;
				double Seen = 0.0;
				for (const Piece& P : Pieces(Kit, Puffs))
				{
					const float Kind = P.Film[0];
					for (int I = 0; I < Kit.PerPuff(); ++I)
					{
						const Vec& At = P.Points[I];
						bNumbers = bNumbers && std::isfinite(At.X) && std::isfinite(At.Y) && std::isfinite(At.Z);
					}
					if (Kind == 0.0f)
					{
						++NoPicture;
						for (int I = 1; I < Told; ++I)
						{
							bNoneTold = bNoneTold && P.Film[I] == 0.0f;
						}
						continue;
					}
					bRanges = bRanges && (Kind == 1.0f || Kind == 2.0f) && P.Film[1] >= 0.0f && P.Film[1] < Kind * Battle::FilmFrames;
					if (Kind == 1.0f)
					{
						++Flames;
						bRanges = bRanges && P.Film[2] >= 0.0f && P.Film[2] <= 1.0f && P.Film[3] == 0.0f && P.Film[4] == 0.0f && P.Film[5] == 0.0f;
						const Vec Foot = FootOf(Kit, P);
						const double ToSlick = LevelFar(Foot, Slick), ToShip = LevelFar(Foot, Ship), ToLate = LevelFar(Foot, Left), ToHosed = LevelFar(Foot, Hosed);
						const double Nearest = std::min({ ToSlick / 100.0, ToShip / 40.0, ToLate / 60.0, ToHosed / 14.0 });
						Farthest = std::max(Farthest, Nearest);
						const double Height = ToShip < 45.0 ? Deck.Z : ToHosed < 20.0 ? Hosed.Z : 0.0;
						bSeated = bSeated && std::fabs(Foot.Z - Height) < 0.02;
						if (P.Colours[3] > 20)
						{
							OnSlick += ToSlick < 100.0 && Height == 0.0 ? 1 : 0;
							OnLate += ToLate < 60.0 ? 1 : 0;
							OnShip += Height == Deck.Z ? 1 : 0;
							OnHosed += Height == Hosed.Z ? 1 : 0;
						}
						Seen += P.Colours[3];
					}
					else
					{
						++Smoke;
						// (one that showed the first film's last picture would blend into the other film's first)
						bOneFilm = bOneFilm && std::fmod(P.Film[1] + 0.01f, static_cast<float>(Battle::FilmFrames)) < Battle::FilmFrames - 1.0f;
						bRanges = bRanges && std::fabs(P.Film[2]) + P.Film[3] <= 1.0f && P.Film[3] >= 0.0f && P.Film[4] >= 0.0f && P.Film[4] < 1.0f && P.Film[5] >= 0.0f && P.Film[5] <= 1.0f;
						const double Half = 0.5 * (P.Points[1 + Kit.Ring()] - P.Points[1 + Kit.Ring() + Kit.Ring() / 4]).Length();
						Lowest = std::min(Lowest, P.Points[0].Z - 0.8 * Half);
						bClear = bClear && P.Points[0].Z >= 0.799 * Half;
					}
				}
				if (Eye == 0)
				{
					if (Now > 1.0 && Now < 30.0)
					{
						LeastOnSlick = std::min(LeastOnSlick, OnSlick);
					}
					if (Now > 5.0 && Now < 38.0)
					{
						LeastOnLate = std::min(LeastOnLate, OnLate);
					}
					SlickLate = Now > 38.0 ? std::max(SlickLate, OnSlick) : SlickLate;
				}
				if (Eye == 2)
				{
					LeastOnShip = Now > 3.0 && Now < 20.0 ? std::min(LeastOnShip, OnShip) : LeastOnShip;
					HosedLate = Now > 26.0 ? std::max(HosedLate, OnHosed) : HosedLate;
				}
				// (the flames' whole strength, frame to frame, once they all burn: a flame put in or taken out at a stroke would show here)
				if (Eye == 2 && Now > 5.0 && SeenBefore[Eye] > 0.0)
				{
					Jump = std::max(Jump, std::fabs(Seen - SeenBefore[Eye]) / 255.0);
				}
				SeenBefore[Eye] = Seen;
			}
		}
		std::printf("  %ld flames, %ld billows, %ld pieces with no picture in 1200 frames from %zu eyes; places asked %ld, %ld without\n", Flames, Smoke, NoPicture, Eyes().size(), Asked, AskedPlain);
		Check("there are flames and there is smoke", Flames > 0 && Smoke > 0);
		Check("the fires are laid of pictures: a plain piece is an ember or the hoses' steam, under one in eight", NoPicture * 8 < Flames + Smoke + NoPicture);
		Check("every number told of a picture is in its range", bRanges);
		Check("a piece of smoke stays in its own film, and never comes to that one's end", bOneFilm);
		Check("a piece with no picture is told none", bNoneTold);
		Check("every point is a number", bNumbers);
		Check("every flame stands at its fire's own height", bSeated);
		Check("and within its fire", Farthest <= 1.0, std::to_string(Farthest) + " of its reach at most");
		Check("no billow is cut by the sea", bClear, "the lowest " + std::to_string(Lowest) + " m clear");
		Check("the old slick is never without flames until its end", LeastOnSlick >= 5, "at least " + std::to_string(LeastOnSlick));
		Check("nor the one lit in the scene, from 3 s after it was lit", LeastOnLate >= 4, "at least " + std::to_string(LeastOnLate));
		Check("nor the ship under way", LeastOnShip >= 2, "at least " + std::to_string(LeastOnShip));
		Check("8 s after its end the slick has none", SlickLate == 0, std::to_string(SlickLate));
		Check("put out over 6 s, the deck fire has none 8 s on", HosedLate == 0, std::to_string(HosedLate));
		Check("no flame comes or goes at a stroke", Jump < 1.5, std::to_string(Jump) + " of one whole flame a frame at most, all fires together");
		Check("no more places asked of the kit's room than the cones and discs took", Asked <= AskedPlain);
	}

	/** What a fire's smoke covers of the picture from far off: the share of it that hangs together with its biggest part. */
	double HangsTogether(const Battle& Kit, int Puffs, const Battle::View& Eye, const Vec& Fire)
	{
		constexpr int Wide = 700, High = 160; // (10 m a place: 7 km along the wind, 1.6 km up)
		constexpr double Place = 10.0, Dark = 0.35; // (a place this dark is seen against the sky)
		std::vector<float> Clear(static_cast<size_t>(Wide * High), 1.0f);
		const int Ring = Kit.Ring(), Quarter = Ring / 4;
		for (const Piece& P : Pieces(Kit, Puffs))
		{
			if (P.Film[0] != 2.0f)
			{
				continue;
			}
			// (the smoke fills the middle three quarters of its picture, less as it is eaten from its edges in)
			const Vec Foot = P.Points[1 + Ring], Across = (P.Points[1 + Ring + Quarter] - Foot) * 0.5, Along = (P.Points[1 + 2 * Ring - Quarter] - Foot) * 0.5;
			const Vec Mid = P.Points[0] - Fire;
			const double Eaten = P.Film[4], Ink = P.Colours[3] / 255.0 * (1.0 - 0.5 * Eaten), Fills = 0.75 * (1.0 - 0.45 * Eaten);
			const double AX = Across.Dot(Eye.Right) * Fills, AY = Across.Dot(Eye.Up) * Fills, UX = Along.Dot(Eye.Right) * Fills, UY = Along.Dot(Eye.Up) * Fills;
			const double Turned = AX * UY - AY * UX;
			if (std::fabs(Turned) < 1.0)
			{
				continue;
			}
			const double X = Mid.Dot(Eye.Right) + 0.5 * Wide * Place, Y = Mid.Dot(Eye.Up) + 20.0 * Place;
			const double Reach = std::hypot(std::hypot(AX, AY), std::hypot(UX, UY));
			for (int J = std::max(0, static_cast<int>((Y - Reach) / Place)); J <= std::min(High - 1, static_cast<int>((Y + Reach) / Place)); ++J)
			{
				for (int I = std::max(0, static_cast<int>((X - Reach) / Place)); I <= std::min(Wide - 1, static_cast<int>((X + Reach) / Place)); ++I)
				{
					const double DX = (I + 0.5) * Place - X, DY = (J + 0.5) * Place - Y;
					const double S = (DX * UY - DY * UX) / Turned, T = (AX * DY - AY * DX) / Turned;
					if (S * S + T * T < 1.0)
					{
						Clear[static_cast<size_t>(J * Wide + I)] *= static_cast<float>(1.0 - Ink);
					}
				}
			}
		}
		// (2 where it is dark, 1 where there is any smoke to see: that joins two dark places, bare sky does not)
		std::vector<uint8_t> Dim(Clear.size());
		size_t All = 0, Most = 0;
		for (size_t I = 0; I < Clear.size(); ++I)
		{
			Dim[I] = Clear[I] < 1.0 - Dark ? 2 : Clear[I] < 1.0 - Dark * 0.4 ? 1 : 0;
			All += Dim[I] == 2 ? 1 : 0;
		}
		std::vector<int> Next;
		for (size_t From = 0; From < Dim.size(); ++From)
		{
			if (Dim[From] == 0)
			{
				continue;
			}
			size_t Held = Dim[From] == 2 ? 1 : 0;
			Dim[From] = 0;
			Next.assign(1, static_cast<int>(From));
			while (!Next.empty())
			{
				const int At = Next.back();
				Next.pop_back();
				for (int DY = -1; DY <= 1; ++DY)
				{
					for (int DX = -1; DX <= 1; ++DX)
					{
						const int X = At % Wide + DX, Y = At / Wide + DY;
						if (X >= 0 && X < Wide && Y >= 0 && Y < High && Dim[static_cast<size_t>(Y * Wide + X)] != 0)
						{
							Held += Dim[static_cast<size_t>(Y * Wide + X)] == 2 ? 1 : 0;
							Dim[static_cast<size_t>(Y * Wide + X)] = 0;
							Next.push_back(Y * Wide + X);
						}
					}
				}
			}
			Most = std::max(Most, Held);
		}
		return All > 0 ? static_cast<double>(Most) / static_cast<double>(All) : 0.0;
	}

	/** Burning oil laid along a heading (ShipFire with a row that has no "line": a sunk ship's, beside her) lies along it, as long and
	 * as broad as one that lies as it likes. */
	void CheckLies(const FxLamps::JsonRecipe& Recipe)
	{
		int Along = 0, Same = 0;
		for (int K = 0; K < 12; ++K)
		{
			Battle Kit;
			Begin(Kit, Recipe);
			Kit.SetFilm(true, true);
			const double Head = K * 2.0 * 3.14159265358979 / 12.0;
			const Vec Ahead(std::cos(Head), std::sin(Head), 0.0);
			Vec Long, Wide, LongAny, WideAny;
			Kit.ShipFire(0.0, 3, Vec(100.0, 50.0, 0.0), 120.0, "sunk", Ahead * 60.0, 0.0);
			Kit.OilFire(0.0, 4, Vec(100.0, 50.0, 0.0), 120.0, "sunk");
			if (!Kit.OilSlick(3, Long, Wide) || !Kit.OilSlick(4, LongAny, WideAny)) continue;
			Along += Long.Unit(Vec()).Dot(Ahead) > 0.9999 && std::fabs(Wide.Dot(Ahead)) < 1.0e-6 ? 1 : 0;
			Same += std::fabs(Long.Length() - LongAny.Length()) < 1.0e-6 && std::fabs(Wide.Length() - WideAny.Length()) < 1.0e-6 ? 1 : 0;
		}
		Check("burning oil laid along a heading lies along it", Along == 12, std::to_string(Along) + " of 12");
		Check("and is as long and as broad as any other", Same == 12, std::to_string(Same) + " of 12");
	}

	/** Seen from 5 km off, across the wind, a burning ship's smoke is one long trail, never a row of dark balls. */
	void CheckHolds(const FxLamps::JsonRecipe& Recipe)
	{
		const Vec Fire(0.0, 0.0, 0.0), OnDeck(0.0, 0.0, 9.0), Wind(6.0, 2.0, 0.0);
		const Vec Off = Vec(-Wind.Y, Wind.X, 0.0).Unit(Vec(1.0, 0.0, 0.0)) * 5000.0;
		struct Case
		{
			const char* Name;
			const char* Oil; // (or a fire on her deck)
			double Across;
			double Speed; // (under way, up the wind)
		};
		for (const Case& C : { Case{ "a sunk ship's oil", "sunk", 110.0, 0.0 }, Case{ "burning oil", "burning", 80.0, 0.0 }, Case{ "a fire 15 m across on a deck", nullptr, 15.0, 0.0 },
			Case{ "one 30 m across", nullptr, 30.0, 0.0 }, Case{ "one 50 m across", nullptr, 50.0, 0.0 }, Case{ "one on a ship under way", nullptr, 20.0, 12.0 } })
		{
			Battle Kit;
			Begin(Kit, Recipe);
			Kit.SetFilm(true, true);
			const Vec Way = Wind.Unit(Vec(1.0, 0.0, 0.0)) * -C.Speed;
			if (C.Oil != nullptr)
			{
				Kit.OilFire(0.0, 1, Fire, C.Across, C.Oil, 1.0e6, 60.0);
			}
			else
			{
				Kit.Burn(0.0, OnDeck, C.Across, 1.0e6, 1, true);
			}
			double Least = 1.0, Sum = 0.0;
			int Looks = 0;
			for (int Frame = 0; Frame <= 1500; ++Frame)
			{
				const double Now = 0.2 * Frame;
				const Vec At = Fire + Way * Now;
				if (C.Speed > 0.0)
				{
					Kit.BurnMove(Now, 1, OnDeck + Way * Now, Way);
				}
				const Battle::View Eye = Looking(At + Off + Vec(0.0, 0.0, 60.0), At + Vec(0.0, 0.0, 60.0));
				const int Puffs = Kit.Draw(Now, Eye);
				if (Now >= 180.0 && Frame % 50 == 0)
				{
					const double Holds = HangsTogether(Kit, Puffs, Eye, At);
					Least = std::min(Least, Holds);
					Sum += Holds;
					++Looks;
				}
			}
			Check((std::string("from 5 km off the smoke hangs together: ") + C.Name).c_str(), Least > 0.88 && Sum / Looks > 0.96,
				std::to_string(Sum / Looks) + " of it in one piece, " + std::to_string(Least) + " at the least");
		}
	}

	/** A big ship with a fire at each end comes about by a quarter circle, in still air, so her smoke lies along the way she came:
	 * the column off the two of them turns with her. What stands over her stands over her keel, off both her fires and never off
	 * the water beside her (the film of 26 December: 40 m abeam of a cruiser that had turned); and when her flames are down and she
	 * only smokes, the foot of it stays on her deck and does not hang down her side to the sea. */
	void CheckTurns(const FxLamps::JsonRecipe& Recipe)
	{
		constexpr double Speed = 15.0, Turns = 30.0, Over = 40.0, Flames = 130.0, Ends = 145.0, High = 9.0, Apart = 25.0;
		Battle Kit;
		Begin(Kit, Recipe);
		Kit.SetFilm(true, true);
		Kit.SetWind(Vec());
		Vec Middle;
		double Heading = 0.0, Abeam = 0.0, Lowest = 1.0e9;
		int OffHer[2] = { 0, 0 }, Looks = 0;
		const auto Bow = [&Heading]() { return Vec(std::cos(Heading), std::sin(Heading), 0.0); };
		for (int Frame = 0; Frame <= static_cast<int>(Ends * 30.0); ++Frame)
		{
			const double Now = Frame / 30.0;
			Middle = Middle + Bow() * (Speed / 30.0);
			Heading = 0.5 * 3.14159265358979 * std::clamp((Now - Turns) / Over, 0.0, 1.0);
			const Vec Ahead = Bow(), Aside(-Ahead.Y, Ahead.X, 0.0);
			for (int End = 0; End < 2; ++End)
			{
				const Vec At = Middle + Ahead * (End == 0 ? Apart : -Apart) + Vec(0.0, 0.0, High);
				if (Frame == 0)
				{
					Kit.Burn(0.0, At, 12.0, Flames, 1 + End, true);
				}
				Kit.BurnMove(Now, 1 + End, At, Ahead * Speed);
			}
			const int Puffs = Kit.Draw(Now, Looking(Middle + Aside * 400.0 + Vec(0.0, 0.0, 25.0), Middle + Vec(0.0, 0.0, 25.0)));
			if (Now < Turns + Over + 12.0)
			{
				continue; // (steady on her new course, her old smoke well astern)
			}
			++Looks;
			for (const Piece& P : Pieces(Kit, Puffs))
			{
				const Vec Off = P.Points[0] - Middle;
				const double Along = Off.Dot(Ahead);
				if (P.Film[0] != 2.0f || P.Colours[3] < 25 || Along < -Apart - 10.0)
				{
					continue;
				}
				Abeam = std::max(Abeam, std::fabs(Off.Dot(Aside)));
				double Half = 1.0e9;
				for (int I = 0; I < Kit.Ring(); ++I)
				{
					Half = std::min(Half, (P.Points[1 + Kit.Ring() + I] - P.Points[0]).Length());
				}
				Lowest = Now > Flames + 2.0 ? std::min(Lowest, P.Points[0].Z - Half) : Lowest;
				for (int End = 0; End < 2; ++End)
				{
					OffHer[End] += std::fabs(Along - (End == 0 ? Apart : -Apart)) < 15.0 ? 1 : 0;
				}
			}
		}
		Check("a ship that turns: her smoke stands over her", Abeam < 14.0, std::to_string(Abeam) + " m abeam at the most");
		Check("  off the fire at each end of her", OffHer[0] > Looks && OffHer[1] > Looks, std::to_string(OffHer[0]) + " and " + std::to_string(OffHer[1]) + " pieces in " + std::to_string(Looks) + " looks");
		Check("  its foot on her deck when her flames are down, not down her side to the sea", Lowest > 0.0, std::to_string(Lowest) + " m over the sea, her deck at " + std::to_string(High));
	}

	/** Burning oil with an end of its own (OilFire's Until) burns down over its last wane_s seconds: when the last of its smoke has
	 * left the water the column ends below in a thin wisp, and not in thick smoke cut off at a stroke, as that of the same fire put
	 * out at that moment (OilStop) does. Until its last seconds it burns as any other. */
	void CheckWanes(const FxLamps::JsonRecipe& Recipe)
	{
		constexpr double Ends = 200.0;
		const Vec Fire(0.0, 0.0, 0.0);
		const Battle::View Eye = Looking(Fire + Vec(0.0, 1500.0, 40.0), Fire + Vec(0.0, 0.0, 40.0));
		Battle Dies, Stopped;
		for (Battle* Kit : { &Dies, &Stopped })
		{
			Begin(*Kit, Recipe);
			Kit->SetFilm(true, true);
			Kit->OilFire(0.0, 1, Fire, 60.0, "burning", Kit == &Dies ? Ends : 0.0, 60.0);
		}
		// (how much of the sky its lowest pieces of smoke hide: the five that hang the lowest, each its room times its ink)
		auto Lowest = [&](const Battle& Kit, int Puffs)
		{
			std::vector<std::pair<double, double>> Hides;
			for (const Piece& P : Pieces(Kit, Puffs))
			{
				if (P.Film[0] != 2.0f) continue;
				const double Half = 0.5 * (P.Points[1 + Kit.Ring()] - P.Points[1 + Kit.Ring() + Kit.Ring() / 4]).Length();
				Hides.push_back({ P.Points[0].Z, Half * Half * P.Colours[3] / 255.0 * (1.0 - 0.5 * P.Film[4]) });
			}
			std::sort(Hides.begin(), Hides.end());
			double Sum = 0.0;
			for (size_t I = 0; I < std::min<size_t>(5, Hides.size()); ++I) Sum += Hides[I].second;
			return Sum;
		};
		bool bSame = true;
		double Wisp = 0.0, Cut = 0.0;
		for (int Frame = 0; Frame <= 2100; ++Frame)
		{
			const double Now = 0.1 * Frame;
			if (Frame == 2000)
			{
				Stopped.OilStop(Now, 1);
			}
			const int Puffs = Dies.Draw(Now, Eye), Others = Stopped.Draw(Now, Eye);
			if (Now < Ends - 46.0)
			{
				bSame = bSame && Puffs == Others && Dies.Colours() == Stopped.Colours();
			}
			if (Now > Ends + 7.0)
			{
				Wisp += Lowest(Dies, Puffs);
				Cut += Lowest(Stopped, Others);
			}
		}
		Check("burning oil with an end burns as any other until its last seconds", bSame);
		Check("and its smoke ends below in a wisp, not in a column cut off", Cut > 0.0 && Wisp < 0.15 * Cut, std::to_string(Wisp / std::max(Cut, 1.0e-9)) + " as thick there as that of a fire put out");
	}

	/** A deck fire the sea comes over as its ship goes down (BurnOut's "sea") leaves nothing afloat: no glow of embers on the water
	 * and, some seconds later, no smoke out of it. As one put out by her crew ("water") it glowed on there for a quarter of a minute. */
	void CheckDrowned(const FxLamps::JsonRecipe& Recipe)
	{
		const Vec Fire(0.0, 0.0, 1.0);
		const Battle::View Eye = Looking(Fire + Vec(0.0, 160.0, 12.0), Fire + Vec(0.0, 0.0, 8.0));
		Battle Drowned, PutOut;
		for (Battle* Kit : { &Drowned, &PutOut })
		{
			Begin(*Kit, Recipe);
			Kit->SetFilm(true, true);
			Kit->Burn(0.0, Fire, 8.0, 3600.0, 1, true);
			Kit->BurnMove(0.0, 1, Fire, Vec());
		}
		int Glows[2] = { 0, 0 }, Late = 0;
		bool bSame = true, bSteams = false;
		for (int Frame = 0; Frame <= 400; ++Frame)
		{
			const double Now = 0.1 * Frame;
			if (Frame == 120)
			{
				Drowned.BurnOut(Now, 1, 1.5, "sea");
				PutOut.BurnOut(Now, 1, 1.5, "water");
			}
			const int Puffs[2] = { Drowned.Draw(Now, Eye), PutOut.Draw(Now, Eye) };
			bSame = bSame && (Frame >= 120 || (Puffs[0] == Puffs[1] && Drowned.Colours() == PutOut.Colours()));
			for (int K = 0; K < 2 && Now > 14.0; ++K)
			{
				for (const Piece& P : Pieces(K == 0 ? Drowned : PutOut, Puffs[K]))
				{
					if (P.Colours[3] < 8 || (P.Points[0] - Fire).Length() > 8.0) continue;
					Glows[K] += P.Film[0] == 0.0f && P.Colours[0] > 2 * P.Colours[1] ? 1 : 0;
					bSteams = bSteams || (K == 0 && Now < 17.0 && P.Colours[2] > 100);
					Late += K == 0 && Now > 24.0 ? 1 : 0;
				}
			}
		}
		Check("a fire the sea comes over burns until then as any other", bSame);
		Check("steam bursts from it", bSteams);
		Check("no glow of it stays afloat, as of one her crew put out", Glows[0] == 0 && Glows[1] > 100, std::to_string(Glows[0]) + " and " + std::to_string(Glows[1]));
		Check("and 12 s on nothing rises there any more", Late == 0, std::to_string(Late));
	}

	/** And so it ends a fire whose flames are out by then, burnt down or put out by her crew, but which smokes on for minutes: until
	 * 26 December that smoke went on coming off the open water where the ship had gone down. */
	void CheckDrownedSmoke(const FxLamps::JsonRecipe& Recipe)
	{
		const Vec Fire(0.0, 0.0, 1.0);
		const Battle::View Eye = Looking(Fire + Vec(0.0, 200.0, 12.0), Fire + Vec(0.0, 0.0, 12.0));
		Battle Drowned, SmokesOn, PutOut;
		Battle* const Kits[3] = { &Drowned, &SmokesOn, &PutOut };
		for (Battle* Kit : Kits)
		{
			Begin(*Kit, Recipe);
			Kit->SetFilm(true, true);
			Kit->Burn(0.0, Fire, 12.0, Kit == &PutOut ? 3600.0 : 20.0, 1, true);
			Kit->BurnMove(0.0, 1, Fire, Vec());
		}
		int Before[3] = { 0, 0, 0 }, Late[3] = { 0, 0, 0 };
		for (int Frame = 0; Frame <= 420; ++Frame)
		{
			const double Now = 0.2 * Frame;
			if (Frame == 200) PutOut.BurnOut(Now, 1, 4.0, "water");
			if (Frame == 250)
			{
				Drowned.BurnOut(Now, 1, 1.5, "sea");
				PutOut.BurnOut(Now, 1, 1.5, "sea");
			}
			for (int K = 0; K < 3; ++K)
			{
				const int Puffs = Kits[K]->Draw(Now, Eye);
				if ((Now < 45.0 || Now > 49.9) && Now < 68.0) continue;
				for (const Piece& P : Pieces(*Kits[K], Puffs))
				{
					if (P.Colours[3] < 8 || (P.Points[0] - Fire).Length() > 14.0) continue;
					++(Now < 50.0 ? Before : Late)[K];
				}
			}
		}
		Check("a fire burnt down to its smoke smokes on, on a ship afloat", Before[0] > 40 && Before[0] == Before[1] && Late[1] > 100, std::to_string(Before[0]) + ", " + std::to_string(Late[1]));
		Check("and no more once the sea has come over it", Late[0] == 0, std::to_string(Late[0]));
		Check("nor one that her crew had put out before", Before[2] > 0 && Late[2] == 0, std::to_string(Before[2]) + ", then " + std::to_string(Late[2]));
	}

	void CheckOffAgain(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Kit, Plain;
		Begin(Kit, Recipe);
		Begin(Plain, Recipe);
		Kit.SetFilm(false, false);
		bool bSame = true;
		double Was = -1.0;
		for (int Frame = 0; Frame < 300; ++Frame)
		{
			const double Now = Frame * Step;
			Script(Kit, Was, Now, true);
			Script(Plain, Was, Now, true);
			Was = Now;
			const int Puffs = Kit.Draw(Now, Eyes()[0]);
			bSame = bSame && Puffs == Plain.Draw(Now, Eyes()[0]) && Kit.Films().empty() && Kit.Colours() == Plain.Colours();
		}
		Check("asked for and declined: as never asked", bSame);
	}

	/** On a sea that moves, burning oil's flames stand on the wave under them and a ship's stay on her deck. */
	void CheckRides(const FxLamps::JsonRecipe& Recipe)
	{
		auto Wave = [](double X, double Y) { return 1.6 * std::sin(X / 9.0) + 0.7 * std::cos(Y / 7.0); };
		Battle Still, Rides, Broken;
		for (Battle* Kit : { &Still, &Rides, &Broken })
		{
			Begin(*Kit, Recipe);
			Kit->SetFilm(true, true);
		}
		Rides.SetSeaUp(Wave);
		Broken.SetSeaUp([](double, double) { return std::nan(""); });
		long OnOil = 0, OnDeck = 0;
		double WorstOil = 0.0, WorstDeck = 0.0, Aside = 0.0;
		bool bSameCount = true, bBrokenStill = true;
		double Was = -1.0;
		for (int Frame = 0; Frame < 450; ++Frame)
		{
			const double Now = Frame * Step;
			for (Battle* Kit : { &Still, &Rides, &Broken })
			{
				Script(*Kit, Was, Now, false);
			}
			Was = Now;
			const int Puffs = Still.Draw(Now, Eyes()[0]);
			bSameCount = Rides.Draw(Now, Eyes()[0]) == Puffs && Broken.Draw(Now, Eyes()[0]) == Puffs && bSameCount;
			if (!bSameCount)
			{
				break;
			}
			const std::vector<Piece> Flat = Pieces(Still, Puffs), Moved = Pieces(Rides, Puffs);
			for (size_t I = 0; I < Flat.size(); ++I)
			{
				if (Flat[I].Film[0] != 1.0f)
				{
					continue;
				}
				const Vec Foot = FootOf(Still, Flat[I]), Now_ = FootOf(Rides, Moved[I]);
				Aside = std::max(Aside, LevelFar(Foot, Now_));
				const bool bOil = Foot.Z < 1.0;
				double& Worst = bOil ? WorstOil : WorstDeck;
				Worst = std::max(Worst, std::fabs(Now_.Z - Foot.Z - (bOil ? Wave(Foot.X, Foot.Y) : 0.0)));
				++(bOil ? OnOil : OnDeck);
			}
			const std::vector<Vec>& A = Still.Points();
			const std::vector<Vec>& B = Broken.Points();
			for (size_t I = 0; I < static_cast<size_t>(Puffs * Still.PerPuff()); ++I)
			{
				bBrokenStill = bBrokenStill && A[I].X == B[I].X && A[I].Y == B[I].Y && A[I].Z == B[I].Z;
			}
		}
		Check("a moving sea lays the same pieces as a still one", bSameCount);
		Check("burning oil's flames stand on the wave under them", OnOil > 1000 && WorstOil < 0.02, std::to_string(OnOil) + " flames, " + std::to_string(WorstOil) + " m off at most");
		Check("a burning ship's flames stay on her deck", OnDeck > 300 && WorstDeck < 1.0e-6, std::to_string(OnDeck) + " flames");
		Check("no flame is moved aside by the sea", Aside < 1.0e-6, std::to_string(Aside) + " m");
		Check("a sea that answers no number is a still one", bBrokenStill);
	}
}
#endif

int main(int Count, char** Words)
{
	FxLamps::JsonRecipe Recipe;
	if (Count < 2 || !ReadRecipe(Words[1], Recipe))
	{
		std::printf("usage: sea_fire_test <battle-fx.json>\n");
		return 2;
	}
	PrintPlainSum(Recipe);
#ifdef SEA_FIRE_BEFORE
	return 0;
#else
	CheckFilmed(Recipe);
	CheckOffAgain(Recipe);
	CheckRides(Recipe);
	CheckHolds(Recipe);
	CheckLies(Recipe);
	CheckTurns(Recipe);
	CheckWanes(Recipe);
	CheckDrowned(Recipe);
	CheckDrownedSmoke(Recipe);
	std::printf("sea_fire_test: %d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
#endif
}
