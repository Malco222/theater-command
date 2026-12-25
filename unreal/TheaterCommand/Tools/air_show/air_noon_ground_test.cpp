// A target on land as the bombers see it at a winter noon (AIR-SCENE.md item 168): the light the flat country gets from a low sun
// (Battle/AirGroundLight.h, AAirBattle::LandNormal), and the scraps of cloud left in the break over it (AirSky::Lay), which are
// torn rags and no longer balls of cotton.
// Usage: air_noon_ground_test --source <Source/TheaterCommand>
#include "Battle/AirGroundLight.h"
#include "Battle/AirSky.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

namespace
{
	bool bFailed = false;
	constexpr double Pi = 3.14159265358979323846;

	void Check(bool bGood, const std::string& Says)
	{
		std::printf("  %s: %s\n", bGood ? "pass" : "FAIL", Says.c_str());
		bFailed = bFailed || !bGood;
	}

	/** A sun Up degrees high on a bearing, one long. */
	AirGroundLight::Way SunAt(double Up, double Bearing)
	{
		const double E = Up * Pi / 180.0, B = Bearing * Pi / 180.0;
		return { std::cos(E) * std::cos(B), std::cos(E) * std::sin(B), std::sin(E) };
	}

	double Dot(const AirGroundLight::Way& A, const AirGroundLight::Way& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }

	void TheLight()
	{
		using AirGroundLight::Facing, AirGroundLight::Least, AirGroundLight::Way;
		bool bEnough = true, bUnit = true, bUpward = true, bInLine = true, bHighAsItWas = true;
		for (double Up = 4.0; Up <= 90.0; Up += 1.0)
		{
			for (double Bearing = 0.0; Bearing < 360.0; Bearing += 15.0)
			{
				const Way Sun = SunAt(Up, Bearing), Face = Facing(Sun.X, Sun.Y, Sun.Z);
				const double Flat = Sun.Z, Gets = Dot(Sun, Face);
				bEnough = bEnough && std::fabs(Gets - std::max(Flat, Least)) < 1e-9;
				bUnit = bUnit && std::fabs(Dot(Face, Face) - 1.0) < 1e-9;
				bUpward = bUpward && Face.Z > 0.6;
				bInLine = bInLine && std::fabs(Face.X * Sun.Y - Face.Y * Sun.X) < 1e-9 && Face.X * Sun.X + Face.Y * Sun.Y >= -1e-12;
				bHighAsItWas = bHighAsItWas && (Flat < Least || Face.Z == 1.0);
			}
		}
		Check(bEnough, "from a sun 4 to 90 degrees up the ground gets four fifths of its light, or what its height gives where that is more");
		Check(bUnit && bUpward, "it faces upward, one long");
		Check(bInLine, "it leans straight toward the sun and to neither side");
		Check(bHighAsItWas, "under a high sun it lies flat, as it did");
		const Way None = Facing(0.0, 0.0, 0.0), Over = Facing(0.0, 0.0, 1.0), Set = Facing(0.9, 0.1, -0.2), Long = Facing(3.0, 0.0, 0.7);
		Check(None.Z == 1.0 && Over.Z == 1.0 && Set.Z == 1.0, "flat with no sun given, one overhead or one that has set");
		Check(std::fabs((Long.X * 3.0 + Long.Z * 0.7) / std::hypot(3.0, 0.7) - Least) < 1e-9, "the way to the sun need not be one long");

		// What the Mac's picture of Bremen at noon in December shows (24 December, 2:26 pm; the sun 13 degrees up), read back through the
		// game's film curve: of the light the painted colour gives back, 0.11 from the sky and 0.20 from the sun, and 0.032 of haze over
		// it. The old town's mean colour gives back 0.048 of what falls on it, a field of stubble 0.112.
		const Way Noon = SunAt(13.0, 200.0), Face = Facing(Noon.X, Noon.Y, Noon.Z);
		const double SunWhole = 0.20 / Noon.Z, Was = 0.11 + 0.20, Now = 0.11 + SunWhole * Dot(Noon, Face);
		std::printf("  Bremen at noon in December: %.2f of the painted light, %.2f before; the old town %.3f of white, %.3f before; stubble %.3f, %.3f before\n",
			Now, Was, 0.048 * Now + 0.032, 0.048 * Was + 0.032, 0.112 * Now + 0.032, 0.112 * Was + 0.032);
		Check(Now > 2.4 * Was, "Bremen at a December noon gets over twice the light it had");
		Check(Now < 1.0, "and is no brighter than it is painted");
		// (the shade of a whole cloud, a sixth of the sun, is still shade)
		Check(0.11 + 0.16 * SunWhole * Dot(Noon, Face) < 0.35 * Now, "the ground under a cloud is under a third as bright as the ground beside it");
	}

	/** How long a cloud's puffs lie over how broad, seen from above: the spread of their middles and their own lengths. */
	double LongOverBroad(const AirSky::Field& F, const AirSky::Cloud& C)
	{
		double Sum = 0.0, MX = 0.0, MY = 0.0, XX = 0.0, XY = 0.0, YY = 0.0;
		for (int K = C.First; K < C.First + C.Count; ++K)
		{
			const AirSky::Puff& P = F.Puffs[static_cast<size_t>(K)];
			const double W = P.R * P.R * P.Long * P.Alpha;
			Sum += W; MX += W * P.At.X; MY += W * P.At.Y;
		}
		MX /= Sum; MY /= Sum;
		for (int K = C.First; K < C.First + C.Count; ++K)
		{
			const AirSky::Puff& P = F.Puffs[static_cast<size_t>(K)];
			const double W = P.R * P.R * P.Long * P.Alpha / Sum, X = P.At.X - MX, Y = P.At.Y - MY, A = std::cos(P.LongWay), B = std::sin(P.LongWay);
			const double L = 0.25 * P.R * P.R * P.Long * P.Long, S = 0.25 * P.R * P.R;
			XX += W * (X * X + L * A * A + S * B * B); YY += W * (Y * Y + L * B * B + S * A * A); XY += W * (X * Y + (L - S) * A * B);
		}
		const double Mean = 0.5 * (XX + YY), Off = std::sqrt(0.25 * (XX - YY) * (XX - YY) + XY * XY);
		return std::sqrt((Mean + Off) / std::max(1e-9, Mean - Off));
	}

	void TheScraps()
	{
		int Scraps = 0, Round = 0, Heavy = 0, Hidden = 0, Moved = 0, Near = 0, Loose = 0, OldScraps = 0, Other = 0;
		double Shape = 0.0, OldShape = 0.0, Dense = 0.0, Densest = 0.0;
		for (uint64_t Seed = 1; Seed <= 40; ++Seed)
		{
			AirSky::Day Day;
			Day.bGiven = true;
			Day.bDeck = true;
			Day.Base = 900.0;
			Day.Top = 2000.0;
			AirSky::Placing At;
			At.Seed = Seed;
			At.TargetX = 50000.0;
			At.TargetY = 70000.0;
			At.bBreak = true;
			const AirSky::Field Old = AirSky::Lay(Day, At);
			At.bFilm = true;
			const AirSky::Field Now = AirSky::Lay(Day, At);
			Other += Old.Clouds.size() != Now.Clouds.size();
			for (size_t K = 0; K < std::min(Old.Clouds.size(), Now.Clouds.size()); ++K)
			{
				const AirSky::Cloud &A = Old.Clouds[K], &B = Now.Clouds[K];
				Moved += A.At.X != B.At.X || A.At.Y != B.At.Y || A.At.Z != B.At.Z || A.W != B.W || A.H != B.H || A.bScrap != B.bScrap;
				if (A.bScrap)
				{
					++OldScraps;
					Other += A.bTorn || A.Count < 2 || A.Count > 3;
					OldShape += LongOverBroad(Old, A);
				}
				if (!B.bScrap)
				{
					Other += B.bTorn;
					continue;
				}
				++Scraps;
				const double Is = LongOverBroad(Now, B);
				Shape += Is;
				Round += Is < 1.35;
				Loose += !B.bTorn || B.Count < 9;
				double Clear = 1.0; // (what shows through all of its sheets, one behind the other: seen along the wind)
				for (int J = B.First; J < B.First + B.Count; ++J)
				{
					const AirSky::Puff& P = Now.Puffs[static_cast<size_t>(J)];
					Heavy += P.Alpha > 0.15;
					Clear *= 1.0 - P.Alpha;
					Hidden += P.Lod != 2;
					Near += std::hypot(P.At.X - At.TargetX, P.At.Y - At.TargetY) - P.R * P.Long < 2000.0;
					Loose += P.At.Z > Now.Top || P.At.Z < B.At.Z;
				}
				Dense += 1.0 - Clear;
				Densest = std::max(Densest, 1.0 - Clear);
			}
		}
		std::printf("  %d scraps over 40 skies: %.2f times as long as broad, %.2f before\n", Scraps, Shape / std::max(1, Scraps), OldShape / std::max(1, OldScraps));
		std::printf("  all of one's sheets in a line hide %.2f of what is behind them, %.2f at most\n", Dense / std::max(1, Scraps), Densest);
		Check(Scraps > 80 && Scraps == OldScraps && Moved == 0, "the scraps hang where they did, and every other cloud with them");
		Check(Round == 0 && Shape / std::max(1, Scraps) > 1.8, "each is a rag drawn out, none a ball");
		Check(Heavy == 0, "the ground shows through them");
		Check(Densest < 0.7 && Dense / std::max(1, Scraps) < 0.55, "and through all of one's sheets in a line, along the wind: no column of cotton wool");
		Check(Hidden == 0, "all of a rag is drawn from any distance, not its first lump alone");
		Check(Loose == 0, "each of the deck's own make, nine sheets, at the deck's top");
		Check(Near == 0, "none over the bombs' ground, 2 km round the aim");
		Check(Other == 0, "without the real-looking clouds' sheet they are as they were, and no tile of the deck is a rag");
	}

	/** The small heaps between the big ones of a fair day at sea (item 194). */
	void TheSmallOnes()
	{
		int Small = 0, Pressed = 0, Plates = 0, Wide = 0, WideOld = 0, Moved = 0, Big = 0;
		for (uint64_t Seed = 1; Seed <= 20; ++Seed)
		{
			AirSky::Day Day;
			Day.bGiven = true;
			Day.Base = 700.0;
			Day.Top = 2200.0;
			AirSky::Placing At;
			At.Seed = Seed;
			const AirSky::Field Old = AirSky::Lay(Day, At);
			At.bFilm = true;
			const AirSky::Field Now = AirSky::Lay(Day, At);
			Moved += Old.Clouds.size() != Now.Clouds.size();
			for (size_t K = 0; K < std::min(Old.Clouds.size(), Now.Clouds.size()); ++K)
			{
				const AirSky::Cloud &A = Old.Clouds[K], &B = Now.Clouds[K];
				Moved += A.At.X != B.At.X || A.At.Y != B.At.Y || A.W != B.W || A.H != B.H || A.Count != B.Count;
				if (B.W >= 600.0 || B.Count < 3 || A.Count != B.Count)
				{
					Big += B.W >= 600.0;
					continue;
				}
				++Small;
				double Foot = 0.0, Body = 0.0, OldFoot = 0.0, OldBody = 0.0;
				for (int J = 0; J < B.Count; ++J)
				{
					const AirSky::Puff &Was = Old.Puffs[static_cast<size_t>(A.First + J)], &Is = Now.Puffs[static_cast<size_t>(B.First + J)];
					if (Is.bFlatFoot)
					{
						Foot = std::max(Foot, Is.R);
						OldFoot = std::max(OldFoot, Was.R);
						Plates += Is.Alpha > 0.55 || Is.R >= Was.R;
					}
					else if (Is.Lod < 2)
					{
						Body = std::max(Body, Is.R);
						OldBody = std::max(OldBody, Was.R);
						Pressed += Is.Flat < 0.85 || Is.Flat <= Was.Flat;
					}
				}
				Wide += Foot > Body;
				WideOld += OldFoot > OldBody;
			}
		}
		std::printf("  %d small clouds and %d big ones over 20 skies; the foot wider than the body under %d of the small ones, %d before\n", Small, Big, Wide, WideOld);
		Check(Small > 400 && Big > 100 && Moved == 0, "every cloud stands where it did, as wide and as tall, of as many lumps");
		Check(Pressed == 0, "a small one's body is domed, no saucer");
		Check(Plates == 0 && Wide * 20 < Small, "and its foot narrower than it was and half see-through, hardly ever wider than its body: no plate under it");
	}

	/** The deck's hills and valleys (item 197): the same tiles on swells, the sun on the swells' near sides. */
	void TheHills()
	{
		int Moved = 0, Out = 0, Skies = 0, Other = 0, Tiles = 0, Lit = 0, Dark = 0, MostDrawn = 0, MostFlat = 0, Untold = 0;
		// (how alike the heights of two neighbours are: 1 the same, 0 nothing to do with each other)
		struct Alike
		{
			double N = 0.0, A = 0.0, B = 0.0, AA = 0.0, BB = 0.0, AB = 0.0;
			void Add(double X, double Y)
			{
				N += 1.0;
				A += X;
				B += Y;
				AA += X * X;
				BB += Y * Y;
				AB += X * Y;
			}
			double Is() const { return (AB / N - A / N * (B / N)) / std::sqrt(std::max(1e-9, (AA / N - A / N * (A / N)) * (BB / N - B / N * (B / N)))); }
		} Seam, Within;
		double Sunny = 0.0, Shady = 0.0, High = 0.0, Low = 0.0, HighAll = 0.0, Mean = 0.0;
		long SunnyN = 0, ShadyN = 0;
		for (uint64_t Seed = 1; Seed <= 12; ++Seed)
		{
			for (const double Thick : { 1100.0, 600.0, 320.0 })
			{
				AirSky::Day Day;
				Day.bGiven = true;
				Day.bDeck = true;
				Day.Base = 900.0;
				Day.Top = 900.0 + Thick;
				AirSky::Placing At;
				At.Seed = Seed;
				At.TargetX = 50000.0;
				At.TargetY = 70000.0;
				At.bBreak = true;
				At.bFilm = true;
				const double Bearing = 0.7 * static_cast<double>(Seed);
				const AirGroundLight::Way Winter = SunAt(13.0, Bearing * 180.0 / Pi), Summer = SunAt(60.0, Bearing * 180.0 / Pi);
				At.Sun = AirSky::Vec(Winter.X, Winter.Y, Winter.Z);
				const AirSky::Field Flat = AirSky::Lay(Day, At);
				At.bHills = true;
				const AirSky::Field Now = AirSky::Lay(Day, At);
				At.Sun = AirSky::Vec(Summer.X, Summer.Y, Summer.Z);
				const AirSky::Field Noon = AirSky::Lay(Day, At);
				++Skies;
				Untold += Flat.bHills || !Now.bHills || Flat.HillsMean.G != 1.0f || !(Now.HillsMean.G > 0.66f && Now.HillsMean.G < 0.95f) || Noon.HillsMean.G < Now.HillsMean.G - 0.02f;
				Mean += static_cast<double>(Now.HillsMean.G);
				Moved += Flat.Clouds.size() != Now.Clouds.size();
				double Deepest = 1e9, Tallest = -1e9;
				for (size_t K = 0; K < std::min(Flat.Clouds.size(), Now.Clouds.size()); ++K)
				{
					const AirSky::Cloud &A = Flat.Clouds[K], &B = Now.Clouds[K];
					Moved += A.At.X != B.At.X || A.At.Y != B.At.Y || A.At.Z != B.At.Z || A.W != B.W || A.H != B.H || A.Fate != B.Fate || A.bScrap != B.bScrap;
					if (B.bScrap)
					{
						continue;
					}
					++Tiles;
					const AirSky::Puff &Top = Now.Puffs[static_cast<size_t>(B.First)], &Lid = Flat.Puffs[static_cast<size_t>(A.First)];
					const double Foot = std::min(Now.Base, Lid.At.Z - 0.55 * Lid.R * Lid.Flat); // (the thinnest decks' flat tiles hang 20 m under)
					for (int J = B.First; J < B.First + B.Count; ++J)
					{
						const AirSky::Puff& P = Now.Puffs[static_cast<size_t>(J)];
						if (!P.bFlatFoot)
						{
							Out += P.At.Z + 0.55 * P.R * P.Flat > Now.Top + 20.0 || P.At.Z - 0.55 * P.R * P.Flat < Foot - 1.0;
						}
						Other += P.Lit < -0.46 || P.Lit > 1.41;
					}
					Deepest = std::min(Deepest, Top.At.Z + 0.55 * Top.R * Top.Flat);
					Tallest = std::max(Tallest, Top.At.Z + 0.55 * Top.R * Top.Flat);
					Lit += Top.Lit > 0.7;
					Dark += Top.Lit < 0.1;
				}
				if (Thick > 1000.0)
				{
					High += Tallest - Deepest;
					HighAll += 1.0;
				}
				Low = std::max(Low, (Tallest - Deepest) / Thick);
				// (a tile that has a higher one sunward of it is in shade more often than one that has a lower one there)
				for (size_t K = 0; Thick > 1000.0 && K < Now.Clouds.size(); K += 5)
				{
					const AirSky::Cloud& C = Now.Clouds[K];
					if (C.bScrap)
					{
						continue;
					}
					double Near = 1e18, NextZ = 0.0;
					for (const AirSky::Cloud& O : Now.Clouds)
					{
						const double D = std::hypot(O.At.X - C.At.X - 1000.0 * std::cos(Bearing), O.At.Y - C.At.Y - 1000.0 * std::sin(Bearing));
						if (!O.bScrap && D < Near)
						{
							Near = D;
							NextZ = Now.Puffs[static_cast<size_t>(O.First)].At.Z;
						}
					}
					const AirSky::Puff& Mine = Now.Puffs[static_cast<size_t>(C.First)];
					if (Near < 500.0 && std::fabs(NextZ - Mine.At.Z) > 40.0)
					{
						(NextZ > Mine.At.Z ? Shady : Sunny) += Mine.Lit;
						++(NextZ > Mine.At.Z ? ShadyN : SunnyN);
					}
				}
				// (across the laid square's edge, where its copy stands: no step in the hills there)
				if (Thick > 1000.0)
				{
					for (const AirSky::Cloud& C : Now.Clouds)
					{
						if (C.bScrap || C.At.X - Now.Origin.X > 900.0)
						{
							continue;
						}
						const double Mine = Now.Puffs[static_cast<size_t>(C.First)].At.Z;
						for (const AirSky::Cloud& O : Now.Clouds)
						{
							if (!O.bScrap && std::hypot(O.At.X - AirSky::Period - C.At.X, O.At.Y - C.At.Y) < 900.0)
							{
								Seam.Add(Mine, Now.Puffs[static_cast<size_t>(O.First)].At.Z);
							}
							else if (!O.bScrap && O.At.X - C.At.X > 0.0 && std::hypot(O.At.X - C.At.X, O.At.Y - C.At.Y) < 900.0)
							{
								Within.Add(Mine, Now.Puffs[static_cast<size_t>(O.First)].At.Z);
							}
						}
					}
				}
				if (Seed <= 3)
				{
					AirSky::Painter Before, After;
					std::vector<AirSky::Vec> Points;
					std::vector<uint8_t> Paints;
					for (const double Up : { 2300.0, 4600.0 })
					{
						const AirSky::Vec Eye(At.TargetX - 6000.0, At.TargetY - 14000.0, Up);
						Before.Paint(Flat, Eye, AirSky::Vec(), At.Sun, AirSky::Rgb(1.0f, 1.0f, 1.0f), Points, Paints);
						After.Paint(Now, Eye, AirSky::Vec(), At.Sun, AirSky::Rgb(1.0f, 1.0f, 1.0f), Points, Paints);
						MostFlat = std::max(MostFlat, Before.Drawn());
						MostDrawn = std::max(MostDrawn, After.Drawn());
					}
				}
			}
		}
		AirSky::Day Fair;
		Fair.bGiven = true;
		AirSky::Placing At;
		At.bFilm = true;
		const AirSky::Field Heaps = AirSky::Lay(Fair, At);
		At.bHills = true;
		const AirSky::Field Still = AirSky::Lay(Fair, At);
		bool bSame = !Still.bHills && Heaps.Puffs.size() == Still.Puffs.size();
		for (size_t K = 0; bSame && K < Heaps.Puffs.size(); ++K)
		{
			bSame = Heaps.Puffs[K].At.Z == Still.Puffs[K].At.Z && Heaps.Puffs[K].Lit == Still.Puffs[K].Lit;
		}
		std::printf("  %d tiles in %d skies, %.0f m from the lowest top to the highest in a deck 1,100 m thick; %.0f in 100 in full sun, %.0f in shade\n", Tiles, Skies, High / std::max(1.0, HighAll),
			100.0 * Lit / std::max(1, Tiles), 100.0 * Dark / std::max(1, Tiles));
		std::printf("  %.2f lit where the ground of cloud falls toward the sun, %.2f where it rises; the whole %.2f as bright as a flat lid; %d lumps drawn at most, %d before\n", Sunny / static_cast<double>(std::max(1L, SunnyN)),
			Shady / static_cast<double>(std::max(1L, ShadyN)), Mean / std::max(1, Skies), MostDrawn, MostFlat);
		Check(Moved == 0, "every tile lies where it did, as wide, as thick and as soon cleared: the same gaps over the target");
		Check(Out == 0 && Low < 0.55, "every tile's body stays inside the deck, thick or thin");
		Check(High > 170.0 * HighAll, "hills and valleys: 170 m or more between them");
		Check(Lit * 4 > Tiles && Dark * 8 > Tiles && Dark * 2 < Tiles, "a quarter or more in full sun, an eighth or more in shade, never half");
		Check(SunnyN > 200 && ShadyN > 200 && Sunny / static_cast<double>(SunnyN) > Shady / static_cast<double>(ShadyN) + 0.35, "the slopes toward the sun are bright, those behind a hill in shade");
		Check(Untold == 0 && Other == 0, "the whole is up to a third less bright, which the far sheet is told, and no less so under a high sun");
		std::printf("  neighbours' heights %.2f alike across the laid square's edge, %.2f within it\n", Seam.Is(), Within.Is());
		Check(Seam.N > 100.0 && Seam.Is() > 0.35 && Seam.Is() > Within.Is() - 0.15, "no step where the laid square repeats");
		Check(MostDrawn < 1.3 * MostFlat, "for at most three lumps in ten more to draw");
		Check(bSame, "a day of single clouds has none of it");
	}

	std::string Read(const std::string& Path)
	{
		std::ifstream In(Path);
		std::stringstream All;
		All << In.rdbuf();
		return All.str();
	}

	bool Has(const std::string& Text, const char* What) { return Text.find(What) != std::string::npos; }

	void TheScene(const std::string& Source)
	{
		const std::string Main = Read(Source + "/Battle/AirBattle.cpp"), Town = Read(Source + "/Battle/AirBattleTown.cpp"), Home = Read(Source + "/Battle/AirBattleHome.cpp"), Sky = Read(Source + "/Battle/AirSky.cpp");
		const size_t From = Main.find("FVector AAirBattle::LandNormal() const"), To = Main.find("\n}\n", From);
		const std::string Asks = From == std::string::npos ? "" : Main.substr(From, To - From);
		Check(Has(Asks, "AirGroundLight::Facing(") && Has(Asks, "TowardSun()"), "the scene asks AirGroundLight for the way its ground faces, by the battle's own sun");
		Check(Has(Asks, "Board.bNight") && Has(Asks, "IsRaised()") && Has(Asks, "TheaterAirOldGroundLight"), "not by night, not on a stage's own land, not with -TheaterAirOldGroundLight");
		Check(Has(Main, "const FVector Faces = LandNormal();") && Has(Main, "Normals.Init(Faces, Points.Num());"), "the country's sheets and its rim face that way");
		Check(Has(Town, "Normals.Add(Faces);") && !Has(Town, "Normals.Add(FVector::UpVector)"), "the target seen close with them, so that no square shows");
		Check(Has(Home, "Normals.Init(LandNormal(), V.Num());"), "and the take-off's field");
		size_t Lids = 0;
		for (size_t K = Sky.find("(!Cl.bScrap || Cl.bTorn)"); K != std::string::npos; K = Sky.find("(!Cl.bScrap || Cl.bTorn)", K + 1)) ++Lids;
		Check(Lids == 2, "a rag is drawn from the deck's own shapes by the painter and on the graphics chip alike");
		const size_t Asked = Main.find("S.SkyPlace.bHills = "), Laid = Main.find("S.Sky = AirSky::Lay(S.Board.Cloud, S.SkyPlace);");
		const std::string Hills = Asked == std::string::npos ? "" : Main.substr(Asked, Main.find(";", Asked) - Asked);
		Check(Asked < Laid && Has(Hills, "S.SkyPlace.bFilm &&") && Has(Hills, "!S.Board.bNight") && Has(Hills, "TheaterAirFlatDeck"), "a deck by day gets its hills before it is laid, with the real-looking clouds alone and not with -TheaterAirFlatDeck");
		const size_t Sheet = Main.find("void AAirBattle::LayDeckSheet()"), Ends = Main.find("\n}\n", Sheet);
		const std::string Far = Sheet == std::string::npos ? "" : Main.substr(Sheet, Ends - Sheet);
		Check(Has(Far, "Byte(Sky.HillsMean.R)") && Has(Far, "FColor(Red, Green, Blue, Share)"), "the sheet that carries it on to the horizon is as bright as its tiles taken together");
	}
}

int main(int Argc, char** Argv)
{
	std::printf("The light of a low sun on the country\n");
	TheLight();
	std::printf("The scraps of cloud in the break over the target\n");
	TheScraps();
	std::printf("The small clouds at sea\n");
	TheSmallOnes();
	std::printf("The deck's hills and valleys\n");
	TheHills();
	if (Argc > 2 && std::string(Argv[1]) == "--source")
	{
		std::printf("The scene\n");
		TheScene(Argv[2]);
	}
	std::printf("%s\n", bFailed ? "FAILED" : "all passed");
	return bFailed ? 1 : 0;
}
