// The release 2 ocean plan, step 0 (measure first; nothing on screen changes): the cloud test of the two engine-free
// pieces the sea battle's end-of-battle lines are made of, Battle/SeaFrames (the frames by thread) and
// Battle/SeaLookSwitches (the "Sea look:" line), and of the game's own lines that feed them, read in SeaBattle.cpp.
// It writes the lines it made, with the numbers they hold, to OUT/measure_lines.txt, which bench_table.py's self-test
// reads back, so the bench's reader is held to the game's own writer.
// Usage: measure_test SRC OUT   (SRC: Source/TheaterCommand; OUT: a folder to write in)

#include "Battle/SeaFrames.h"
#include "Battle/SeaLookSwitches.h"
#include "Battle/SeaSplashRows.h"
#include "Battle/ShipPaintCore.h" // (its named numbers only: the ships' top light the light switch takes)

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Checks = 0, Failed = 0;

	void Check(const std::string& What, bool bOk, const std::string& Got)
	{
		++Checks;
		Failed += bOk ? 0 : 1;
		std::printf("  %s  %s: %s\n", bOk ? "ok  " : "FAIL", What.c_str(), Got.c_str());
	}

	std::string Num(double X, int Places = 2)
	{
		char Text[64];
		std::snprintf(Text, sizeof(Text), "%.*f", Places, X);
		return Text;
	}

	std::string ReadAll(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Buf;
		Buf << In.rdbuf();
		return Buf.str();
	}

	std::string Lower(std::string Text)
	{
		std::transform(Text.begin(), Text.end(), Text.begin(), [](unsigned char C) { return static_cast<char>(std::tolower(C)); });
		return Text;
	}

	bool Has(const std::string& Text, const std::string& Part) { return Text.find(Part) != std::string::npos; }

	/** The frame-time line's own rule, written out as the game writes it (SayFrameTimes): FloorToInt32 of Share x (N - 1)
	 * + 0.5, clamped into the sorted list. */
	double Reference(const std::vector<float>& Sorted, double Share)
	{
		const int N = static_cast<int>(Sorted.size());
		const int Place = static_cast<int>(std::floor(Share * (N - 1) + 0.5));
		return Sorted[static_cast<std::size_t>(std::clamp(Place, 0, N - 1))];
	}

	/** A seeded stream of its own (a frame-time-like spread: mostly near 9 ms, a tail to 40). */
	struct Stream
	{
		std::uint64_t S;
		double Next()
		{
			S = S * 6364136223846793005ULL + 1442695040888963407ULL;
			return static_cast<double>(S >> 11) / 9007199254740992.0;
		}
	};

	/** What a threads line holds, read back by its own words (what bench_table.py reads, held here to the writer): the
	 * frames, the play left out, the battle's clock at the first and last frame counted, the mean, 95th and 99th of the
	 * game, render, RHI, chip, the most of the three and the whole frame (V, in that order), the frames over their slowest
	 * thread and their share, and the ground asks' mean, 95th and most. */
	struct ThreadsRead
	{
		int N = 0, Over = 0;
		double From = 0.0, First = 0.0, Last = 0.0, Share = 0.0, OverMs = 0.0;
		double V[18] = {};
		double A[3] = {};
	};

	bool ReadThreads(const std::string& Line, ThreadsRead& R)
	{
		// (the RHI's note, where it is said, comes between its numbers and the chip's: read in two halves)
		const std::size_t Chip = Line.find(", graphics chip ");
		if (Chip == std::string::npos)
		{
			return false;
		}
		const bool bFirst = std::sscanf(Line.c_str(),
			"Sea battle: threads over %d frames from %lf s of play (the battle's %lf to %lf s): game %lf/%lf/%lf ms, "
			"render %lf/%lf/%lf ms, RHI %lf/%lf/%lf ms",
			&R.N, &R.From, &R.First, &R.Last, &R.V[0], &R.V[1], &R.V[2], &R.V[3], &R.V[4], &R.V[5], &R.V[6], &R.V[7], &R.V[8]) == 13;
		const bool bSecond = std::sscanf(Line.c_str() + Chip,
			", graphics chip %lf/%lf/%lf ms, the most of the three (game, render, chip) %lf/%lf/%lf ms, the whole frame "
			"%lf/%lf/%lf ms (mean/95th/99th in the hundred); %d frames (%lf%%) more than %lf ms over their slowest thread; "
			"the kit's ground asked %lf times a frame on the mean, %lf at the 95th, %lf at most",
			&R.V[9], &R.V[10], &R.V[11], &R.V[12], &R.V[13], &R.V[14], &R.V[15], &R.V[16], &R.V[17], &R.Over, &R.Share, &R.OverMs,
			&R.A[0], &R.A[1], &R.A[2]) == 15;
		return bFirst && bSecond;
	}

	/** The numbers a threads line holds, written as the line writes them, for bench_table.py's self-test to hold its
	 * reading to: in the line's order, every number of it. */
	std::string Numbers(const SeaFrames::Record& Rec, double From)
	{
		const SeaFrames::Spread S[6] = { SeaFrames::Of(Rec.Game), SeaFrames::Of(Rec.Render), SeaFrames::Of(Rec.Rhi), SeaFrames::Of(Rec.Chip), SeaFrames::Of(Rec.Most), SeaFrames::Of(Rec.Whole) };
		const SeaFrames::Spread A = SeaFrames::Of(Rec.Ground);
		std::string Out = std::to_string(Rec.Num()) + ' ' + Num(From, 0) + ' ' + Num(Rec.FirstT, 0) + ' ' + Num(Rec.LastT, 0);
		for (const SeaFrames::Spread& One : S)
		{
			Out += ' ' + Num(One.Mean) + ' ' + Num(One.P95) + ' ' + Num(One.P99);
		}
		Out += ' ' + std::to_string(Rec.Over) + ' ' + Num(100.0 * Rec.Over / static_cast<double>(Rec.Num()), 1) + ' ' + Num(SeaFrames::Record::OverMs, 0);
		return Out + ' ' + Num(A.Mean, 0) + ' ' + Num(A.P95, 0) + ' ' + Num(A.Worst, 0);
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::fprintf(stderr, "usage: measure_test SRC OUT\n");
		return 2;
	}
	const std::string Src = Argv[1], Out = Argv[2];
	std::ofstream Lines(Out + "/measure_lines.txt");
	Lines << "# measure_test: lines the game's own writers (Battle/SeaFrames, Battle/SeaLookSwitches) made, each after what it holds\n";
	std::vector<std::string> Said;

	std::printf("The frames by thread (Battle/SeaFrames)\n");
	{
		// 1 to 100 out of order: the mean 50.5, the 95th 95, the 99th 99, the worst 100 by the frame-time line's rule
		std::vector<float> Hundred;
		for (int K = 0; K < 100; ++K)
		{
			Hundred.push_back(static_cast<float>(1 + (K * 37) % 100));
		}
		const SeaFrames::Spread S = SeaFrames::Of(Hundred);
		Check("1 to 100 out of order: 100 frames, mean 50.5, 95th 95, 99th 99, worst 100", S.N == 100 && S.Mean == 50.5 && S.P95 == 95.0 && S.P99 == 99.0 && S.Worst == 100.0,
			std::to_string(S.N) + ", " + Num(S.Mean) + ", " + Num(S.P95) + ", " + Num(S.P99) + ", " + Num(S.Worst));
		const SeaFrames::Spread None = SeaFrames::Of({});
		Check("no frames: nothing, and no fault", None.N == 0 && None.Mean == 0.0 && None.P99 == 0.0 && SeaFrames::ShareOf({}, 0.95) == 0.0, "0");
		const SeaFrames::Spread One = SeaFrames::Of({ 7.25f });
		Check("one frame: every measure is it", One.N == 1 && One.Mean == 7.25 && One.P95 == 7.25 && One.P99 == 7.25 && One.Worst == 7.25, Num(One.P99));
		// a battle's worth of frames, odd and even counts, against the rule as SayFrameTimes writes it
		Stream R{ 20261124 };
		bool bSame = true;
		std::string Where = "every share agrees";
		for (const int N : { 2, 3, 99, 100, 101, 1000, 10007, 36001 })
		{
			std::vector<float> V;
			for (int K = 0; K < N; ++K)
			{
				const double U = R.Next();
				V.push_back(static_cast<float>(U < 0.97 ? 8.0 + 3.0 * U : 12.0 + 900.0 * (U - 0.97)));
			}
			const SeaFrames::Spread Got = SeaFrames::Of(V);
			std::sort(V.begin(), V.end());
			double Sum = 0.0;
			for (const float X : V)
			{
				Sum += X;
			}
			for (const double Share : { 0.0, 0.5, 0.95, 0.99, 1.0 })
			{
				if (SeaFrames::ShareOf(V, Share) != Reference(V, Share))
				{
					bSame = false;
					Where = std::to_string(N) + " frames at " + Num(Share);
				}
			}
			if (Got.P95 != Reference(V, 0.95) || Got.P99 != Reference(V, 0.99) || Got.Worst != V.back() || std::fabs(Got.Mean - Sum / N) > 1e-9 * Sum)
			{
				bSame = false;
				Where = std::to_string(N) + " frames, the spread";
			}
		}
		Check("the 95th and 99th by the frame-time line's own rule (the value at the share of N - 1, rounded), 2 to 36,001 frames", bSame, Where);

		SeaFrames::Record Rec;
		Rec.Add(3.0, 5.0, 1.0, 4.0, 5.5, 7, 250.0);
		Rec.Add(9.0, 1.0, 40.0, 2.0, 41.0, 0, 250.1);
		Rec.Add(1.0, 2.0, 0.5, 30.0, 34.5, 12, 250.2);
		Check("the most of the three is each frame's slowest of game, render and chip; the RHI thread said beside them, not in them",
			Rec.Num() == 3 && Rec.Most[0] == 5.0f && Rec.Most[1] == 9.0f && Rec.Most[2] == 30.0f && Rec.Rhi[1] == 40.0f,
			Num(Rec.Most[0]) + ", " + Num(Rec.Most[1]) + ", " + Num(Rec.Most[2]));
		Check("the kit's ground asks kept a frame", Rec.Ground[0] == 7.0f && Rec.Ground[1] == 0.0f && Rec.Ground[2] == 12.0f, "7, 0, 12");
		Check("the whole frame kept a frame, and the battle's clock at the first and the last frame counted",
			Rec.Whole[0] == 5.5f && Rec.Whole[2] == 34.5f && Rec.FirstT == 250.0 && Rec.LastT == 250.2, Num(Rec.FirstT, 1) + " to " + Num(Rec.LastT, 1));
		Check("a frame more than 2 ms over its slowest thread of the four counted (only the third: the second's RHI was its slowest)", Rec.Over == 1, std::to_string(Rec.Over));

		SeaFrames::Record Full;
		for (std::size_t K = 0; K < SeaFrames::Record::MostFrames + 5; ++K)
		{
			Full.Add(1.0, 1.0, 1.0, 1.0, 1.0, 1, static_cast<double>(K));
		}
		Check("at most a million frames, as the frame-time line keeps", Full.Num() == SeaFrames::Record::MostFrames && Full.Most.size() == Full.Num() && Full.Ground.size() == Full.Num() &&
				Full.Rhi.size() == Full.Num() && Full.Whole.size() == Full.Num() && Full.LastT == static_cast<double>(SeaFrames::Record::MostFrames - 1),
			std::to_string(Full.Num()));
	}

	std::printf("The threads' line\n");
	{
		// a run made to known numbers: game 4..6, render 2..3, RHI 1..3, chip 7..11, the whole frame 9..15 (now and then
		// over its slowest thread), ground 0..40, from the battle's 250 s on
		SeaFrames::Record Rec;
		Stream R{ 7 };
		for (int K = 0; K < 3600; ++K)
		{
			const double U = R.Next(), W = R.Next(), Z = R.Next(), Q = R.Next();
			Rec.Add(4.0 + 2.0 * U, 2.0 + W, 1.0 + 2.0 * Q, 7.0 + 4.0 * Z, 7.0 + 4.0 * Z + 4.0 * Q, static_cast<int>(40.0 * U), 250.0 + K / 60.0);
		}
		const SeaFrames::Spread G = SeaFrames::Of(Rec.Game), D = SeaFrames::Of(Rec.Render), H = SeaFrames::Of(Rec.Rhi), C = SeaFrames::Of(Rec.Chip), M = SeaFrames::Of(Rec.Most),
								W = SeaFrames::Of(Rec.Whole), A = SeaFrames::Of(Rec.Ground);
		const std::string Line = SeaFrames::Line(Rec, 60.0);
		ThreadsRead Got;
		const bool bRead = ReadThreads(Line, Got);
		const double Want[18] = { G.Mean, G.P95, G.P99, D.Mean, D.P95, D.P99, H.Mean, H.P95, H.P99, C.Mean, C.P95, C.P99, M.Mean, M.P95, M.P99, W.Mean, W.P95, W.P99 };
		bool bNear = bRead && Got.N == 3600 && Got.From == 60.0 && Got.First == 250.0 && std::fabs(Got.Last - Rec.LastT) <= 0.5 && Got.Over == Rec.Over && Got.Over > 0 &&
					 Got.Over < 3600 && std::fabs(Got.Share - 100.0 * Rec.Over / 3600.0) <= 0.05 && Got.OverMs == 2.0 && std::fabs(Got.A[0] - A.Mean) <= 0.5 &&
					 std::fabs(Got.A[1] - A.P95) <= 0.5 && std::fabs(Got.A[2] - A.Worst) <= 0.5;
		for (int K = 0; K < 18; ++K)
		{
			bNear = bNear && std::fabs(Got.V[K] - Want[K]) <= 0.005;
		}
		Check("the line read back by its own words gives the frames, the play left out, the battle's span, every mean, 95th and 99th, and the frames over their slowest thread",
			bNear, Line);
		Check("the line ends whole, and says nothing of a graphics chip not timed, or an RHI thread at 0, when they were", !Line.empty() && Line.back() == '.' && !Has(Line, "not timed") && !Has(Line, "read 0"),
			std::to_string(Line.size()) + " characters");
		Lines << "threads\t" << Numbers(Rec, 60.0) << '\t' << Line << '\n';
		Said.push_back(Line);

		SeaFrames::Record Untimed;
		Untimed.Add(5.0, 3.0, 0.0, 0.0, 9.0, 2, 1.5);
		Untimed.Add(6.0, 3.5, 0.0, 0.0, 6.5, 4, 1.6);
		const std::string Blind = SeaFrames::Line(Untimed, 1.0);
		Check("a graphics chip that read 0 every frame is said to be not timed on this machine, and an RHI thread at 0 to be in the render thread's",
			Has(Blind, ", RHI 0.00/0.00/0.00 ms (the RHI thread read 0 every frame: its work is in the render thread's), graphics chip 0.00/0.00/0.00 ms,") &&
				Has(Blind, "(the graphics chip read 0 every frame: not timed on this machine).") && ReadThreads(Blind, Got) && Got.Over == 1,
			Blind);
		Lines << "threads\t" << Numbers(Untimed, 1.0) << '\t' << Blind << '\n';
		Said.push_back(Blind);

		SeaFrames::Record Huge;
		Huge.Add(1.0e9, 1.0e9, 1.0e9, 1.0e9, 1.0e9, 2000000000, 1.0e9);
		const std::string Big = SeaFrames::Line(Huge, 1.0e6);
		Check("the line fits its room with every number at its widest (a frame of a million seconds)", Big.size() < 1000 && Big.back() == '.' && ReadThreads(Big, Got), std::to_string(Big.size()) + " of 1,023 characters");

		const std::string Empty = SeaFrames::Line(SeaFrames::Record(), 60.0);
		Check("no frames counted: said so", Empty == "Sea battle: threads: no frames counted from 60 s of play.", Empty);
		Lines << "nothreads\t60\t" << Empty << '\n';
		Said.push_back(Empty);
	}

	std::printf("The sea's switches and the \"Sea look:\" line (Battle/SeaLookSwitches)\n");
	{
		using namespace SeaLookSwitches;
		Check("the plan's section 3: 90 switches of the release 2 sea (step 6 adds -TheaterSeaIce=, step 11 -TheaterSeaStars= and -TheaterSeaNightFight=, the ship detail plan's round 1 the ships' three and the reel's two, the shore guns plan its nine, the sea free eye its three, the dramatic splashes their two, the dramatic moments' sea part three, the finer ships their two and their worn steel's one and its scars' one and their plating's one, the owner's tracers, flags and fire of 23 December three, the big guns' blast its one, the filmed columns of water their one and what they fling out its one, the ships struck their one, a magazine that goes up its one and how they take it two, their light guns their two, their living crews their one and those men's battle stations one, the real water its one, the flat sea's torn foam its one, the oil its one, the sea against the hulls its one, the sea closing over a ship its one, the battle filmed grand its one, its men on deck filmed close their one, a ship filmed to her very end its one, the alarm that opens the battle its one, the sea over a bow and down on a deck filmed its one, the sea's light on the ships its one, the guns along the ships' sides their one, the dye in the big guns' shells its one, the view under the water as a film shows it its one, the ships' funnel smoke of the filmed fires' its one)", Count == 90, std::to_string(Count));
		std::set<std::string> Names;
		bool bNamed = true, bFilled = true, bOnAt = true;
		const std::set<std::string> OnAts = { "1", "2", "3", "tier", "own", "with Swell", "with Day", "with Shore", "with FreeEye", "with FineShips", "with Fire", "with SplashFilm", "with Struck", "with Guns", "with GunsTurn", "with DeckCrew", "with Grand", "with Aboard", "with Splashes", "review", "extra", "none" };
		for (const Switch& One : All)
		{
			const std::string Name = One.Name;
			Names.insert(Lower(Name));
			bNamed = bNamed && Name.rfind("TheaterSea", 0) == 0 && Name.find(' ') == std::string::npos && Name.find('=') == (TakesValue(One) ? Name.size() - 1 : std::string::npos);
			bFilled = bFilled && std::string(One.Today).size() > 0 && std::string(One.Step).size() > 0;
			bOnAt = bOnAt && OnAts.count(One.OnAt) == 1;
		}
		Check("every name its own (whatever the case), each starting TheaterSea, a value's ending in its one '='", bNamed && static_cast<int>(Names.size()) == Count, std::to_string(Names.size()) + " names");
		Check("every switch has today's value and the step that builds it", bFilled, "33");
		Check("every switch turned on by a tier, the tier itself, its own, another switch, review pictures, one at a time or nothing", bOnAt, "33");
		// (a switch counted only with another names that other, a switch of the table; and one that is built counts only
		// with a switch that is built too: -TheaterSeaDay='s two, the free eye's two; the swell's and the shore's five, unbuilt, with theirs; the finer ships' plating the twentieth, the sea's light on them the twenty-fourth)
		int WithWrong = 0, WithRows = 0;
		std::string WithWhich;
		for (const Switch& One : All)
		{
			const std::string OnAt = One.OnAt;
			if (OnAt.rfind("with ", 0) != 0)
			{
				continue;
			}
			++WithRows;
			const Switch* Other = nullptr;
			for (const Switch& Two : All)
			{
				const std::string Name = Two.Name;
				Other = (Name == "TheaterSea" + OnAt.substr(5) || Name == "TheaterSea" + OnAt.substr(5) + "=") && &Two != &One ? &Two : Other;
			}
			const bool bRight = Other && (!One.bBuilt || Other->bBuilt);
			WithWrong += bRight ? 0 : 1;
			WithWhich = !bRight && WithWhich.empty() ? std::string(One.Name) + " " + OnAt : WithWhich;
		}
		Check("every switch counted only with another names a switch of the table, built whenever it is built", WithWrong == 0 && WithRows == 34,
			std::to_string(WithRows) + " such rows" + (WithWhich.empty() ? "" : "; " + WithWhich));
		int Collide = 0;
		std::string Which;
		for (const Switch& A : All)
		{
			for (const Switch& B : All)
			{
				// (the engine's value reader finds a value's name with its '=' anywhere on the line; a flag only as a whole word)
				if (&A != &B && TakesValue(A) && Has("-" + Lower(B.Name) + "1", Lower(A.Name)))
				{
					++Collide;
					Which = std::string(A.Name) + " in " + B.Name;
				}
			}
		}
		Check("no name with its '=' inside another's, as the engine's value reader would find it", Collide == 0, Collide ? Which : "none");
		std::string Built;
		for (const Switch& One : All)
		{
			Built += One.bBuilt ? (Built.empty() ? "" : ", ") + std::string(One.Name) : "";
		}
		Check("built so far: step 1(a)'s -TheaterSeaMarksPool=, step 11's -TheaterSeaDay=, -TheaterSeaVisContrast= and -TheaterSeaStars=, step 6's -TheaterSeaSpray= and -TheaterSeaIce=, step 11's -TheaterSeaNightFight=, step 13's five weather switches, the shore guns plan's R1 -TheaterSeaShore=, the sea free eye's three, the ship detail plan's round 1 five, the dramatic splashes' two, the dramatic moments' three, the real water, the finer ships' two and their worn steel's, the tracers', the flags', the fire's, the big guns' blast's and step 16's -TheaterSeaTurrets= (each lands with its step; step 1(b)'s -TheaterSeaFarEdge= not yet)",
			Built == "TheaterSeaMarksPool=, TheaterSeaDay=, TheaterSeaVisContrast=, TheaterSeaStars=, TheaterSeaSpray=, TheaterSeaIce=, TheaterSeaNightFight=, TheaterSeaClouds=, TheaterSeaCloudShade=, TheaterSeaRain=, TheaterSeaSkyStandIn=, TheaterSeaWeather=, TheaterSeaTurrets=, "
					 "TheaterSeaShore=, TheaterSeaFreeEye=, TheaterSeaFreeEyeRide=, TheaterSeaFreeEyeDrive=, TheaterSeaTrueSide=, TheaterSeaGunSmoke=, TheaterSeaLimpLooks=, TheaterSeaRealWater=, TheaterSeaFoam=, TheaterSeaOil=, TheaterSeaHull=, TheaterSeaSinkFoam=, TheaterSeaSplashes=, TheaterSeaTorpedoColumn=, TheaterSeaFineShips=, TheaterSeaFineNear=, TheaterSeaShipGrit=, TheaterSeaShipScars=, TheaterSeaShipPlates=, TheaterSeaShipSeaLight=, TheaterSeaTracers=, TheaterSeaFlags=, TheaterSeaFire=, TheaterSeaBroadside=, TheaterSeaSplashFilm=, TheaterSeaFling=, TheaterSeaFunnelFilm=, TheaterSeaStruck=, TheaterSeaMagazine=, TheaterSeaRock=, TheaterSeaWreckage=, TheaterSeaGrand=, TheaterSeaGuns=, TheaterSeaGunsTurn=, TheaterSeaSideGuns=, TheaterSeaDeckCrew=, TheaterSeaCrewStations=, TheaterSeaAboard=, TheaterSeaEpic=, TheaterSeaOpening=, TheaterSeaDrench=, TheaterSeaDye=, TheaterSeaUnderFilm=, TheaterSeaShipLight=, TheaterSeaShipSkin=, TheaterSeaShipShade=, TheaterSeaReel=, TheaterSeaRideStrip=",
			Built.empty() ? "none" : Built);

		const std::string Plain = Line(0, {});
		Check("the line with nothing asked: tier 0, release 1.5's sea as made, every switch at today's value",
			Plain == "Sea look: tier 0 (release 1.5's sea, as made); 61 of the release 2 sea's 90 switches built, in force: -TheaterSeaMarksPool=0, -TheaterSeaDay=seed, -TheaterSeaVisContrast=0.05, -TheaterSeaStars=0, -TheaterSeaSpray=0, -TheaterSeaIce=0, -TheaterSeaNightFight=0, -TheaterSeaClouds=0, -TheaterSeaCloudShade=0, -TheaterSeaRain=0, -TheaterSeaSkyStandIn=0, -TheaterSeaWeather=none, -TheaterSeaTurrets=0, -TheaterSeaShore=0, -TheaterSeaFreeEye=0, -TheaterSeaFreeEyeRide=0, -TheaterSeaFreeEyeDrive=off, -TheaterSeaTrueSide=0, -TheaterSeaGunSmoke=0, -TheaterSeaLimpLooks=0, -TheaterSeaRealWater=0, -TheaterSeaFoam=0, -TheaterSeaOil=0, -TheaterSeaHull=0, -TheaterSeaSinkFoam=0, -TheaterSeaSplashes=0, -TheaterSeaTorpedoColumn=0, -TheaterSeaFineShips=0, -TheaterSeaFineNear=2, -TheaterSeaShipGrit=0, -TheaterSeaShipScars=0, -TheaterSeaShipPlates=0, -TheaterSeaShipSeaLight=0, -TheaterSeaTracers=0, -TheaterSeaFlags=0, -TheaterSeaFire=0, -TheaterSeaBroadside=0, -TheaterSeaSplashFilm=0, -TheaterSeaFling=0, -TheaterSeaFunnelFilm=0, -TheaterSeaStruck=0, -TheaterSeaMagazine=0, -TheaterSeaRock=0, -TheaterSeaWreckage=0, -TheaterSeaGrand=0, -TheaterSeaGuns=0, -TheaterSeaGunsTurn=0, -TheaterSeaSideGuns=0, -TheaterSeaDeckCrew=0, -TheaterSeaCrewStations=0, -TheaterSeaAboard=0, -TheaterSeaEpic=0, -TheaterSeaOpening=0, -TheaterSeaDrench=0, -TheaterSeaDye=0, -TheaterSeaUnderFilm=0, -TheaterSeaShipLight=0, -TheaterSeaShipSkin=0, -TheaterSeaShipShade=0, -TheaterSeaReel=off, -TheaterSeaRideStrip=off.", Plain);
		Lines << "look\t0||\t" << Plain << '\n';
		Said.push_back(Plain);

		// asked out of the table's order: said in the table's order, as asked for and not built
		std::vector<Asked> Given(2);
		for (int K = 0; K < Count; ++K)
		{
			Given[0].Index = std::string(All[K].Name) == "TheaterSeaProbe" ? K : Given[0].Index;
			Given[1].Index = std::string(All[K].Name) == "TheaterSeaLook=" ? K : Given[1].Index;
		}
		Given[1].Value = "2";
		const std::string AskedLine = Line(0, Given);
		Check("switches asked for before their step lands: said, in the table's order, to change nothing",
			AskedLine == "Sea look: tier 0 (release 1.5's sea, as made); 61 of the release 2 sea's 90 switches built, in force: -TheaterSeaMarksPool=0, -TheaterSeaDay=seed, -TheaterSeaVisContrast=0.05, -TheaterSeaStars=0, -TheaterSeaSpray=0, -TheaterSeaIce=0, -TheaterSeaNightFight=0, -TheaterSeaClouds=0, -TheaterSeaCloudShade=0, -TheaterSeaRain=0, -TheaterSeaSkyStandIn=0, -TheaterSeaWeather=none, -TheaterSeaTurrets=0, -TheaterSeaShore=0, -TheaterSeaFreeEye=0, -TheaterSeaFreeEyeRide=0, -TheaterSeaFreeEyeDrive=off, -TheaterSeaTrueSide=0, -TheaterSeaGunSmoke=0, -TheaterSeaLimpLooks=0, -TheaterSeaRealWater=0, -TheaterSeaFoam=0, -TheaterSeaOil=0, -TheaterSeaHull=0, -TheaterSeaSinkFoam=0, -TheaterSeaSplashes=0, -TheaterSeaTorpedoColumn=0, -TheaterSeaFineShips=0, -TheaterSeaFineNear=2, -TheaterSeaShipGrit=0, -TheaterSeaShipScars=0, -TheaterSeaShipPlates=0, -TheaterSeaShipSeaLight=0, -TheaterSeaTracers=0, -TheaterSeaFlags=0, -TheaterSeaFire=0, -TheaterSeaBroadside=0, -TheaterSeaSplashFilm=0, -TheaterSeaFling=0, -TheaterSeaFunnelFilm=0, -TheaterSeaStruck=0, -TheaterSeaMagazine=0, -TheaterSeaRock=0, -TheaterSeaWreckage=0, -TheaterSeaGrand=0, -TheaterSeaGuns=0, -TheaterSeaGunsTurn=0, -TheaterSeaSideGuns=0, -TheaterSeaDeckCrew=0, -TheaterSeaCrewStations=0, -TheaterSeaAboard=0, -TheaterSeaEpic=0, -TheaterSeaOpening=0, -TheaterSeaDrench=0, -TheaterSeaDye=0, -TheaterSeaUnderFilm=0, -TheaterSeaShipLight=0, -TheaterSeaShipSkin=0, -TheaterSeaShipShade=0, -TheaterSeaReel=off, -TheaterSeaRideStrip=off; "
						 "asked for but not built yet, so nothing changes: -TheaterSeaLook=2, -TheaterSeaProbe.", AskedLine);
		Lines << "look\t0|-TheaterSeaLook=2, -TheaterSeaProbe|\t" << AskedLine << '\n';
		Said.push_back(AskedLine);
		std::vector<Asked> Bench(1);
		for (int K = 0; K < Count; ++K)
		{
			Bench[0].Index = std::string(All[K].Name) == "TheaterSeaLook=" ? K : Bench[0].Index;
		}
		Bench[0].Value = "1";
		const std::string BenchLine = Line(0, Bench);
		Lines << "look\t0|-TheaterSeaLook=1|\t" << BenchLine << '\n';
		Said.push_back(BenchLine);

		// step 1(a)'s switch as the scene takes it (OpenOn, TakeOnOff): on only when asked for as 1, its value in force
		// written back, so the line says what was applied (the bench's A/B of the marks' meshes reads it)
		auto PoolAsked = [](const char* Value)
		{
			Look Asks;
			for (int K = 0; K < Count; ++K)
			{
				if (std::string(All[K].Name) == "TheaterSeaMarksPool=")
				{
					Asks.Given.push_back(Asked{ K, Value });
				}
			}
			return Asks;
		};
		Look On = PoolAsked("1"), Junk = PoolAsked("yes"), None;
		const bool bOn = TakeOnOff(On, "TheaterSeaMarksPool="), bJunk = TakeOnOff(Junk, "TheaterSeaMarksPool="), bNone = TakeOnOff(None, "TheaterSeaMarksPool=");
		const std::string PoolLine = Line(On), JunkLine = Line(Junk);
		Check("-TheaterSeaMarksPool=1 keeps the marks' meshes and says so; anything else asked is today's, said as 0; not asked, today's and said as today's",
			bOn && !bJunk && !bNone
				&& PoolLine == "Sea look: tier 0 (release 1.5's sea, as made); 61 of the release 2 sea's 90 switches built, in force: -TheaterSeaMarksPool=1 (asked), -TheaterSeaDay=seed, -TheaterSeaVisContrast=0.05, -TheaterSeaStars=0, -TheaterSeaSpray=0, -TheaterSeaIce=0, -TheaterSeaNightFight=0, -TheaterSeaClouds=0, -TheaterSeaCloudShade=0, -TheaterSeaRain=0, -TheaterSeaSkyStandIn=0, -TheaterSeaWeather=none, -TheaterSeaTurrets=0, -TheaterSeaShore=0, -TheaterSeaFreeEye=0, -TheaterSeaFreeEyeRide=0, -TheaterSeaFreeEyeDrive=off, -TheaterSeaTrueSide=0, -TheaterSeaGunSmoke=0, -TheaterSeaLimpLooks=0, -TheaterSeaRealWater=0, -TheaterSeaFoam=0, -TheaterSeaOil=0, -TheaterSeaHull=0, -TheaterSeaSinkFoam=0, -TheaterSeaSplashes=0, -TheaterSeaTorpedoColumn=0, -TheaterSeaFineShips=0, -TheaterSeaFineNear=2, -TheaterSeaShipGrit=0, -TheaterSeaShipScars=0, -TheaterSeaShipPlates=0, -TheaterSeaShipSeaLight=0, -TheaterSeaTracers=0, -TheaterSeaFlags=0, -TheaterSeaFire=0, -TheaterSeaBroadside=0, -TheaterSeaSplashFilm=0, -TheaterSeaFling=0, -TheaterSeaFunnelFilm=0, -TheaterSeaStruck=0, -TheaterSeaMagazine=0, -TheaterSeaRock=0, -TheaterSeaWreckage=0, -TheaterSeaGrand=0, -TheaterSeaGuns=0, -TheaterSeaGunsTurn=0, -TheaterSeaSideGuns=0, -TheaterSeaDeckCrew=0, -TheaterSeaCrewStations=0, -TheaterSeaAboard=0, -TheaterSeaEpic=0, -TheaterSeaOpening=0, -TheaterSeaDrench=0, -TheaterSeaDye=0, -TheaterSeaUnderFilm=0, -TheaterSeaShipLight=0, -TheaterSeaShipSkin=0, -TheaterSeaShipShade=0, -TheaterSeaReel=off, -TheaterSeaRideStrip=off."
				&& JunkLine == "Sea look: tier 0 (release 1.5's sea, as made); 61 of the release 2 sea's 90 switches built, in force: -TheaterSeaMarksPool=0 (asked), -TheaterSeaDay=seed, -TheaterSeaVisContrast=0.05, -TheaterSeaStars=0, -TheaterSeaSpray=0, -TheaterSeaIce=0, -TheaterSeaNightFight=0, -TheaterSeaClouds=0, -TheaterSeaCloudShade=0, -TheaterSeaRain=0, -TheaterSeaSkyStandIn=0, -TheaterSeaWeather=none, -TheaterSeaTurrets=0, -TheaterSeaShore=0, -TheaterSeaFreeEye=0, -TheaterSeaFreeEyeRide=0, -TheaterSeaFreeEyeDrive=off, -TheaterSeaTrueSide=0, -TheaterSeaGunSmoke=0, -TheaterSeaLimpLooks=0, -TheaterSeaRealWater=0, -TheaterSeaFoam=0, -TheaterSeaOil=0, -TheaterSeaHull=0, -TheaterSeaSinkFoam=0, -TheaterSeaSplashes=0, -TheaterSeaTorpedoColumn=0, -TheaterSeaFineShips=0, -TheaterSeaFineNear=2, -TheaterSeaShipGrit=0, -TheaterSeaShipScars=0, -TheaterSeaShipPlates=0, -TheaterSeaShipSeaLight=0, -TheaterSeaTracers=0, -TheaterSeaFlags=0, -TheaterSeaFire=0, -TheaterSeaBroadside=0, -TheaterSeaSplashFilm=0, -TheaterSeaFling=0, -TheaterSeaFunnelFilm=0, -TheaterSeaStruck=0, -TheaterSeaMagazine=0, -TheaterSeaRock=0, -TheaterSeaWreckage=0, -TheaterSeaGrand=0, -TheaterSeaGuns=0, -TheaterSeaGunsTurn=0, -TheaterSeaSideGuns=0, -TheaterSeaDeckCrew=0, -TheaterSeaCrewStations=0, -TheaterSeaAboard=0, -TheaterSeaEpic=0, -TheaterSeaOpening=0, -TheaterSeaDrench=0, -TheaterSeaDye=0, -TheaterSeaUnderFilm=0, -TheaterSeaShipLight=0, -TheaterSeaShipSkin=0, -TheaterSeaShipShade=0, -TheaterSeaReel=off, -TheaterSeaRideStrip=off."
				&& Line(None) == Plain,
			PoolLine);
		Lines << "look\t0||-TheaterSeaMarksPool=1 (asked)\t" << PoolLine << '\n';
		Said.push_back(PoolLine);

		// (the dramatic moments' three, the sea's part, each a 0 or 1 of its own as the scene takes it (OpenOn): the true side and
		// the limp looks as TakeOnOff takes them; the gun smoke only where the kit can draw it (TakeOnOffWhere, the kit's sea
		// lamps): elsewhere off, refused when asked as 1, and said as 0)
		{
			auto AskedOne = [](const char* Name, const char* Value)
			{
				Look Asks;
				for (int K = 0; K < Count; ++K)
				{
					if (std::string(All[K].Name) == Name)
					{
						Asks.Given.push_back(Asked{ K, Value });
					}
				}
				return Asks;
			};
			Look SmokeCan = AskedOne("TheaterSeaGunSmoke=", "1"), SmokeCannot = AskedOne("TheaterSeaGunSmoke=", "1"), SmokeZero = AskedOne("TheaterSeaGunSmoke=", "0"), SmokeUnasked;
			bool bRefusedCan = true, bRefusedCannot = false, bRefusedZero = true, bRefusedUnasked = true;
			const bool bSmokeCan = TakeOnOffWhere(SmokeCan, "TheaterSeaGunSmoke=", true, &bRefusedCan);
			const bool bSmokeCannot = TakeOnOffWhere(SmokeCannot, "TheaterSeaGunSmoke=", false, &bRefusedCannot);
			const bool bSmokeZero = TakeOnOffWhere(SmokeZero, "TheaterSeaGunSmoke=", false, &bRefusedZero);
			const bool bSmokeUnasked = TakeOnOffWhere(SmokeUnasked, "TheaterSeaGunSmoke=", false, &bRefusedUnasked);
			Look SideOn = AskedOne("TheaterSeaTrueSide=", "1"), LimpJunk = AskedOne("TheaterSeaLimpLooks=", "yes"), LimpOn = AskedOne("TheaterSeaLimpLooks=", "1");
			const bool bSideOn = TakeOnOff(SideOn, "TheaterSeaTrueSide="), bLimpJunk = TakeOnOff(LimpJunk, "TheaterSeaLimpLooks="), bLimpOn = TakeOnOff(LimpOn, "TheaterSeaLimpLooks=");
			const std::string Refused = Line(SmokeCannot);
			Check("the dramatic moments' three: -TheaterSeaTrueSide=1 and -TheaterSeaLimpLooks=1 on only when asked as 1; -TheaterSeaGunSmoke=1 on only where the kit can draw it, elsewhere refused and said as 0; none asked, today's line",
				bSmokeCan && !bRefusedCan && Has(Line(SmokeCan), "-TheaterSeaGunSmoke=1 (asked)") && !bSmokeCannot && bRefusedCannot && Has(Refused, "-TheaterSeaGunSmoke=0 (asked)") &&
					!bSmokeZero && !bRefusedZero && !bSmokeUnasked && !bRefusedUnasked && Line(SmokeUnasked) == Plain && bSideOn && Has(Line(SideOn), "-TheaterSeaTrueSide=1 (asked)") &&
					!bLimpJunk && Has(Line(LimpJunk), "-TheaterSeaLimpLooks=0 (asked)") && bLimpOn && Has(Line(LimpOn), "-TheaterSeaLimpLooks=1 (asked)"),
				Refused.find("-TheaterSeaTrueSide") == std::string::npos ? Refused : Refused.substr(Refused.find("-TheaterSeaTrueSide")));
		}

		// the ship detail plan's light switch, a review switch that takes a number (OpenOn, TakeReviewNumber): off or 0, none;
		// 1 or on, the art director's 0.10; a number in plain digits from 0.0 to 0.30, to at most four places after the point,
		// that top light; anything else refused and taken as off (a light too fine for the line to say, as 0.0000000001, among
		// it); in the month's sea scene, off whatever was asked. The line says the value in force, and says back exactly
		// every value it takes: each of the 3,000 from 0.0001 to 0.3000.
		{
			struct LightCase
			{
				const char* Typed;
				bool bReview;
				float Want;
				bool bRefused;
				const char* Said;
			};
			const LightCase Cases[] = {
				{ "1", true, ShipPaintCore::SeaTopLight, false, "0.10" }, { "on", true, ShipPaintCore::SeaTopLight, false, "0.10" },
				{ "On", true, ShipPaintCore::SeaTopLight, false, "0.10" }, { "0.10", true, 0.10f, false, "0.10" }, { ".1", true, 0.10f, false, "0.10" },
				{ "0.08", true, 0.08f, false, "0.08" }, { "0.12", true, 0.12f, false, "0.12" }, { "0.26", true, 0.26f, false, "0.26" },
				{ "0.3", true, 0.30f, false, "0.30" }, { "0.125", true, 0.125f, false, "0.125" }, { "0", true, 0.0f, false, "0" },
				{ "0.0", true, 0.0f, false, "0" }, { "off", true, 0.0f, false, "0" }, { "OFF", true, 0.0f, false, "0" },
				{ "0.31", true, 0.0f, true, "0" }, { "0.30001", true, 0.0f, true, "0" }, { "1.0", true, 0.0f, true, "0" }, { "2", true, 0.0f, true, "0" },
				{ "-0.1", true, 0.0f, true, "0" }, { "1e-1", true, 0.0f, true, "0" }, { "0x0.1", true, 0.0f, true, "0" }, { "0.1.2", true, 0.0f, true, "0" },
				{ "", true, 0.0f, true, "0" }, { ".", true, 0.0f, true, "0" }, { "nan", true, 0.0f, true, "0" }, { " 0.1", true, 0.0f, true, "0" },
				{ "0.1x", true, 0.0f, true, "0" }, { "yes", true, 0.0f, true, "0" },
				{ "0.0000000001", true, 0.0f, true, "0" }, { "0.00000000001", true, 0.0f, true, "0" }, { "0.000000001", true, 0.0f, true, "0" },
				{ "0.00001", true, 0.0f, true, "0" }, { "0.12345", true, 0.0f, true, "0" }, { "0.0001", true, 0.0001f, false, "0.0001" },
				{ "0.0825", true, 0.0825f, false, "0.0825" }, { "0.10000", true, 0.10f, false, "0.10" }, { "0.0000", true, 0.0f, false, "0" },
				{ "1", false, 0.0f, false, "0" }, { "0.12", false, 0.0f, false, "0" }, { "junk", false, 0.0f, false, "0" },
			};
			int LightAt = -1;
			for (int K = 0; K < Count; ++K)
			{
				LightAt = std::string(All[K].Name) == "TheaterSeaShipLight=" ? K : LightAt;
			}
			int Wrong = 0;
			std::string FirstWrong;
			for (const LightCase& Case : Cases)
			{
				Look Asks;
				Asks.Given.push_back(Asked{ LightAt, Case.Typed });
				const SeaLookSwitches::Number Took = TakeReviewNumber(Asks, "TheaterSeaShipLight=", Case.bReview, ShipPaintCore::SeaTopLight, ShipPaintCore::SeaTopLightMost);
				const bool bRight = Took.Value == Case.Want && Took.bRefused == Case.bRefused && Took.Typed == Case.Typed && Asks.Given[0].Value == Case.Said &&
									Has(Line(Asks), std::string("-TheaterSeaShipLight=") + Case.Said + " (asked)");
				Wrong += bRight ? 0 : 1;
				FirstWrong = !bRight && FirstWrong.empty() ? std::string("\"") + Case.Typed + "\" took " + std::to_string(Took.Value) + ", said " + Asks.Given[0].Value : FirstWrong;
			}
			// (every value it takes, 0.0001 to 0.3000: on, and said back as the very number in force, never as 0)
			int SweepWrong = 0;
			std::string FirstSweepWrong;
			for (int K = 1; K <= 3000; ++K)
			{
				char Typed[16] = {};
				std::snprintf(Typed, sizeof(Typed), "0.%04d", K);
				Look Asks;
				Asks.Given.push_back(Asked{ LightAt, Typed });
				const SeaLookSwitches::Number Took = TakeReviewNumber(Asks, "TheaterSeaShipLight=", true, ShipPaintCore::SeaTopLight, ShipPaintCore::SeaTopLightMost);
				float Back = -1.0f;
				const bool bRight = Took.Value > 0.0f && !Took.bRefused && SeaLookSwitches::PlainNumber(Asks.Given[0].Value, Back) && Back == Took.Value &&
									Has(Line(Asks), "-TheaterSeaShipLight=" + Asks.Given[0].Value + " (asked)");
				SweepWrong += bRight ? 0 : 1;
				FirstSweepWrong = !bRight && FirstSweepWrong.empty() ? std::string("\"") + Typed + "\" took " + std::to_string(Took.Value) + ", said " + Asks.Given[0].Value : FirstSweepWrong;
			}
			Look Twelve, Unasked;
			Twelve.Given.push_back(Asked{ LightAt, "0.12" });
			const SeaLookSwitches::Number Took = TakeReviewNumber(Twelve, "TheaterSeaShipLight=", true, ShipPaintCore::SeaTopLight, ShipPaintCore::SeaTopLightMost);
			const SeaLookSwitches::Number NotAsked = TakeReviewNumber(Unasked, "TheaterSeaShipLight=", true, ShipPaintCore::SeaTopLight, ShipPaintCore::SeaTopLightMost);
			const std::string LightLine = Line(Twelve);
			Check("-TheaterSeaShipLight= takes off or 0 (none), 1 or on (0.10), or a top light from 0.0 to 0.30 to four places; anything else refused and taken as off; never in the month's scene; said as in force",
				LightAt >= 0 && Wrong == 0 && SweepWrong == 0 && Took.Value == 0.12f && NotAsked.Value == 0.0f && !NotAsked.bRefused && Line(Unasked) == Plain && ShipPaintCore::SeaTopLightMost == 0.30f &&
					LightLine == "Sea look: tier 0 (release 1.5's sea, as made); 61 of the release 2 sea's 90 switches built, in force: -TheaterSeaMarksPool=0, -TheaterSeaDay=seed, -TheaterSeaVisContrast=0.05, -TheaterSeaStars=0, -TheaterSeaSpray=0, -TheaterSeaIce=0, -TheaterSeaNightFight=0, -TheaterSeaClouds=0, -TheaterSeaCloudShade=0, -TheaterSeaRain=0, -TheaterSeaSkyStandIn=0, -TheaterSeaWeather=none, -TheaterSeaTurrets=0, -TheaterSeaShore=0, -TheaterSeaFreeEye=0, -TheaterSeaFreeEyeRide=0, -TheaterSeaFreeEyeDrive=off, -TheaterSeaTrueSide=0, -TheaterSeaGunSmoke=0, -TheaterSeaLimpLooks=0, -TheaterSeaRealWater=0, -TheaterSeaFoam=0, -TheaterSeaOil=0, -TheaterSeaHull=0, -TheaterSeaSinkFoam=0, -TheaterSeaSplashes=0, -TheaterSeaTorpedoColumn=0, -TheaterSeaFineShips=0, -TheaterSeaFineNear=2, -TheaterSeaShipGrit=0, -TheaterSeaShipScars=0, -TheaterSeaShipPlates=0, -TheaterSeaShipSeaLight=0, -TheaterSeaTracers=0, -TheaterSeaFlags=0, -TheaterSeaFire=0, -TheaterSeaBroadside=0, -TheaterSeaSplashFilm=0, -TheaterSeaFling=0, -TheaterSeaFunnelFilm=0, -TheaterSeaStruck=0, -TheaterSeaMagazine=0, -TheaterSeaRock=0, -TheaterSeaWreckage=0, -TheaterSeaGrand=0, -TheaterSeaGuns=0, -TheaterSeaGunsTurn=0, -TheaterSeaSideGuns=0, -TheaterSeaDeckCrew=0, -TheaterSeaCrewStations=0, -TheaterSeaAboard=0, -TheaterSeaEpic=0, -TheaterSeaOpening=0, -TheaterSeaDrench=0, -TheaterSeaDye=0, -TheaterSeaUnderFilm=0, -TheaterSeaShipLight=0.12 (asked), -TheaterSeaShipSkin=0, -TheaterSeaShipShade=0, -TheaterSeaReel=off, -TheaterSeaRideStrip=off.",
				std::to_string(std::size(Cases) - Wrong) + " of " + std::to_string(std::size(Cases)) + " values as ruled" + (FirstWrong.empty() ? "" : "; " + FirstWrong) + "; " +
					std::to_string(3000 - SweepWrong) + " of 3000 from 0.0001 to 0.3000 said back exactly" + (FirstSweepWrong.empty() ? "" : "; " + FirstSweepWrong) + "; " + LightLine);
		}

		// a table of the test's own, some built: what a later step's line says
		const Switch Mine[] = {
			{ "TheaterSeaA=", "5", "1", "1", true },
			{ "TheaterSeaB", "off", "extra", "14", true },
			{ "TheaterSeaC=", "0", "2", "11", false },
			{ "TheaterSeaD=", "none", "own", "3", true },
		};
		std::vector<Asked> Some(2);
		Some[0].Index = 0;
		Some[0].Value = "7";
		Some[1].Index = 2;
		Some[1].Value = "1";
		const std::string Later = LineOf(Mine, 4, 1, Some);
		Check("built switches said with their value in force, asked or today's, and a flag's off",
			Later == "Sea look: tier 1; 3 of the release 2 sea's 4 switches built, in force: -TheaterSeaA=7 (asked), -TheaterSeaB off, -TheaterSeaD=none; "
					 "asked for but not built yet, so nothing changes: -TheaterSeaC=1.", Later);
		Lines << "look\t1|-TheaterSeaC=1|-TheaterSeaA=7 (asked), -TheaterSeaB off, -TheaterSeaD=none\t" << Later << '\n';
		Said.push_back(Later);
		std::vector<Asked> Flag(1);
		Flag[0].Index = 1;
		const std::string Flagged = LineOf(Mine, 4, 3, Flag);
		Check("a built flag asked for: said asked", Has(Flagged, "Sea look: tier 3; 3 of the release 2 sea's 4 switches built, in force: -TheaterSeaA=5, -TheaterSeaB (asked), -TheaterSeaD=none.") && !Has(Flagged, "not built"), Flagged);
		Lines << "look\t3||-TheaterSeaA=5, -TheaterSeaB (asked), -TheaterSeaD=none\t" << Flagged << '\n';
		Said.push_back(Flagged);
		Check("a value spelled as on the command line, a flag's after a space",
			Spelled(Mine[0], "7") == "-TheaterSeaA=7" && Spelled(Mine[1], "") == "-TheaterSeaB" && Spelled(Mine[1], "off") == "-TheaterSeaB off", Spelled(Mine[1], "off"));

		// the look read once as the scene opens (OpenOn), from whatever asks: here a list standing for the command line
		const std::vector<std::pair<std::string, std::string>> CommandLine = { { "TheaterSeaD=", "dusk" }, { "TheaterSeaB", "stray" }, { "TheaterSeaA=", "7" } };
		int Asks = 0;
		const Look Opened = ReadOf(Mine, 4, [&CommandLine, &Asks](const Switch& One, std::string& Value)
			{
				++Asks;
				for (const auto& Typed : CommandLine)
				{
					if (Typed.first == One.Name)
					{
						Value = Typed.second;
						return true;
					}
				}
				return false;
			});
		Check("the look read once: every switch asked about once, those given kept in the table's order, a flag with no value, the tier 0",
			Asks == 4 && Opened.Tier == 0 && Opened.Given.size() == 3 && Opened.Given[0].Index == 0 && Opened.Given[0].Value == "7" && Opened.Given[1].Index == 1 &&
				Opened.Given[1].Value.empty() && Opened.Given[2].Index == 3 && Opened.Given[2].Value == "dusk",
			std::to_string(Opened.Given.size()) + " given");
		Look Stepped = Opened;
		Stepped.Tier = 2;
		Check("the line said from the look as applied (a tier stepped down, say), not from the command line again",
			LineOf(Mine, 4, Stepped.Tier, Stepped.Given) == "Sea look: tier 2; 3 of the release 2 sea's 4 switches built, in force: -TheaterSeaA=7 (asked), -TheaterSeaB (asked), -TheaterSeaD=dusk (asked).",
			LineOf(Mine, 4, Stepped.Tier, Stepped.Given));
		const Look Bare = Read([](const Switch&, std::string&) { return false; });
		Check("nothing asked: the release 2 sea's line as release 1.5's sea, as made", Line(Bare) == Plain && Bare.Tier == 0, Line(Bare));
	}

	std::printf("The game's own lines that feed them (Battle/SeaBattle.cpp, .h)\n");
	{
		const std::string Cpp = ReadAll(Src + "/Battle/SeaBattle.cpp"), H = ReadAll(Src + "/Battle/SeaBattle.h");
		Check("the sea battle's source read", Cpp.size() > 100000 && H.size() > 1000, std::to_string(Cpp.size()) + " bytes");
		const std::size_t Kit = Cpp.find("if (!Effects->Begin(Root, UnitsPerMetre, [this](const FVector& Point)");
		const std::size_t Deck = Kit == std::string::npos ? std::string::npos : Cpp.find("FVector Deck;", Kit);
		const std::size_t Ask = Kit == std::string::npos ? std::string::npos : Cpp.find("++GroundAsks;", Kit);
		Check("the kit's ground counts each ask, first thing in it", Kit != std::string::npos && Ask != std::string::npos && Ask < Deck && Deck - Kit < 400, Kit == std::string::npos ? "the kit's ground not found" : "found");
		const std::size_t Frame = Cpp.find("FrameTimes.Add(static_cast<float>(Took));");
		const std::size_t Add = Cpp.find("Threads.Add(FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), "
										 "FPlatformTime::ToMilliseconds(GRHIThreadTime),\n\t\t\t\tFPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), 1000.0 * Took, GroundAsks, S.BattleT);");
		const std::size_t From = Cpp.find("if (RealT >= ThreadsFrom)", Frame == std::string::npos ? 0 : Frame);
		const std::size_t Reset = Add == std::string::npos ? std::string::npos : Cpp.find("GroundAsks = 0;", Add);
		const std::size_t Next = Cpp.find("RealT += Dt;", Frame == std::string::npos ? 0 : Frame);
		Check("each counted frame's game, render, RHI and chip times kept with its whole frame, its ground asks and the battle's clock, from the play the bench leaves out, the asks then cleared",
			Frame != std::string::npos && From != std::string::npos && Add != std::string::npos && From < Add && Add - Frame < 600 && Reset != std::string::npos && Reset < Next, "Tick");
		const std::size_t Say = Cpp.find("void ASeaBattle::SayFrameTimes()");
		const std::size_t Times = Cpp.find("Sea battle: frame times over %d frames", Say == std::string::npos ? 0 : Say);
		const std::size_t Then = Cpp.find("SayThreadsAndLook(); // (the release 2 ocean plan, step 0)", Say == std::string::npos ? 0 : Say);
		const std::size_t UnderToo = Cpp.find("Under->SayFrameTimes();", Say == std::string::npos ? 0 : Say);
		Check("the threads' line and the \"Sea look:\" line said once a battle, after the frame-time line (the month scene's too: its EndPlay says it)",
			Say != std::string::npos && Times != std::string::npos && Then != std::string::npos && Times < Then && Then < UnderToo && Has(Cpp, "void ASeaBattle::EndPlay(const EEndPlayReason::Type Reason)\n{\n\tconst FString Answer = LiveAnswer();\n\tSayFrameTimes();"),
			"SayFrameTimes");
		const std::size_t Body = Cpp.find("void ASeaBattle::SayThreadsAndLook() const");
		const std::string Rest = Body == std::string::npos ? "" : Cpp.substr(Body, 1500);
		const std::size_t Open = Cpp.find("bool ASeaBattle::OpenOn(const FString& Text, const FString& InKey, const FString& Where)\n{");
		const std::string Opening = Open == std::string::npos ? "" : Cpp.substr(Open, 1200);
		Check("the switches read once as the scene opens, as the engine reads them, a value to the next space, a flag whole; the line said from what was read",
			Has(Rest, "SeaFrames::Line(Threads, ThreadsFrom)") && Has(Rest, "SeaLookSwitches::Line(SeaLook)") && !Has(Rest, "FCommandLine") &&
				Has(Opening, "SeaLook = SeaLookSwitches::Read(") &&
				Has(Opening, "SeaLookSwitches::TakesValue(One) ? FParse::Value(FCommandLine::Get(), *Name, Got, false) : FParse::Param(FCommandLine::Get(), *Name)") &&
				Opening.find("SeaLook = ") < Opening.find("SeaFeed::Recording Rec;") && Has(H, "SeaLookSwitches::Look SeaLook;") && Has(H, "#include \"Battle/SeaLookSwitches.h\""),
			Body == std::string::npos || Open == std::string::npos ? "SayThreadsAndLook or OpenOn not found" : "OpenOn, SayThreadsAndLook");
		// (the dramatic moments' three, read once as the scene opens, before the battle is read, each off by default; the salvo's
		// row, the hits' side and the limp looks each behind its own)
		{
			const std::size_t Read = Open == std::string::npos ? std::string::npos : Cpp.find("SeaFeed::Recording Rec;", Open);
			const std::string OpenBody = Read == std::string::npos ? "" : Cpp.substr(Open, Read - Open);
			Check("the dramatic moments' three taken as the scene opens (-TheaterSeaTrueSide=, -TheaterSeaGunSmoke= where the kit has its sea lamps, -TheaterSeaLimpLooks=), each behind its own and off by default",
				Has(OpenBody, "bTrueSide = SeaLookSwitches::TakeOnOff(SeaLook, \"TheaterSeaTrueSide=\");") &&
					Has(OpenBody, "bGunSmoke = SeaLookSwitches::TakeOnOffWhere(SeaLook, \"TheaterSeaGunSmoke=\", SeaParts::HasSeaLamps<FBattleEffects>(), &bRefused);") &&
					Has(OpenBody, "bLimpLooks = SeaLookSwitches::TakeOnOff(SeaLook, \"TheaterSeaLimpLooks=\");") &&
					Has(Cpp, "const TCHAR* Gun = (bFieldDay && SeaParts::HasSeaLamps<FBattleEffects>()) || bGunSmoke || bBroadside ? SeaParts::NavalRow(E.Size, E.What) :\n\t\t\t\t\tE.Size >= 180.0 ? TEXT(\"howitzer\") : TEXT(\"tank_gun\");") &&
					Has(Cpp, "bSplashRows)) : FString(), bTrueSide ? StruckSide(E) : 0.0);") && Has(Cpp, "Stage->Hit(E.Key, TEXT(\"torpedo\"), Now, FString(), bTrueSide ? StruckSide(E) : 0.0);") &&
					Has(Cpp, "if (bLimpLooks)\n\t\t\t{\n\t\t\t\tconst FString* Last = LastStrike.Find(E.Key);\n\t\t\t\tStage->Out(E.Key, Last ? *Last : FString(), Now);") &&
					Has(H, "bool bTrueSide = false;") && Has(H, "bool bGunSmoke = false;") && Has(H, "bool bLimpLooks = false;"),
				OpenBody.empty() ? "OpenOn not found" : "OpenOn, PlayEffects");
			Check("the real water taken as the scene opens (-TheaterSeaRealWater=), off by default; without it, or without its material, the stage's sea stays",
				Has(OpenBody, "bRealWater = SeaLookSwitches::TakeOnOff(SeaLook, \"TheaterSeaRealWater=\");") && Has(H, "bool bRealWater = false;") &&
					Has(Cpp, "if (!bRealWater || !Stage || !State.IsValid())\n\t{\n\t\treturn;\n\t}") &&
					Has(Cpp, "if (!RealSea->Begin(Room))\n\t{\n\t\tRealSea.Reset();\n\t\treturn;\n\t}\n\tStage->ShowSea(false);"),
				OpenBody.empty() ? "OpenOn not found" : "OpenOn, OpenRealSea");
			Check("the flat sea's torn foam taken as the scene opens (-TheaterSeaFoam=), off by default; without it, or without its material, today's wake ink and today's strips",
				Has(OpenBody, "bTornFoam = SeaLookSwitches::TakeOnOff(SeaLook, \"TheaterSeaFoam=\");") && Has(H, "bool bTornFoam = false;") &&
					Has(Cpp, "bTornFoam = bTornFoam && OpenFoam();"),
				OpenBody.empty() ? "OpenOn not found" : "OpenOn, OpenFoam");
		}
		Check("the bench's run: counted from its drop, over at its span or the battle's end (\"drop,end\"), read only from the command line",
			Has(Cpp, "FParse::Value(FCommandLine::Get(), TEXT(\"TheaterSeaBench=\"), Bench, false)") && Has(Cpp, "Quit(TEXT(\"the bench run is over\"));") &&
				Has(Cpp, "BenchUntil = BenchSpan > 0.0 ? ThreadsFrom + FMath::Max(10.0, BenchSpan) : 1.0e12;") &&
				Has(Cpp, "if (BenchUntil > 0.0 && (RealT >= BenchUntil || S.BattleT >= S.EndT + 12.0))") && Has(H, "double ThreadsFrom = 1.0;") && Has(H, "double BenchUntil = -1.0;"),
			"-TheaterSeaBench=");
		const std::size_t Failed = Cpp.find("if (!BeginReplay(Asked))");
		const std::string Failing = Failed == std::string::npos ? "" : Cpp.substr(Failed, 700);
		Check("a bench run whose recorded action cannot be played quits at once, not left to the bench's watchdog",
			Has(Failing, "else if (BenchUntil > 0.0)") && Has(Failing, "Quit(TEXT(\"the bench's recorded action could not be played\"));") &&
				Failing.find("Quit(TEXT(\"the bench's recorded action") < Failing.find("SetActorTickEnabled(false);"),
			Failed == std::string::npos ? "BeginReplay's failure not found" : "Tick");
		Check("the threads' times read as the engine's own speed log reads them (milliseconds from the cycle counts)",
			Has(Cpp, "#include \"RenderTimer.h\"") && Has(Cpp, "#include \"RHI.h\"") && Has(H, "#include \"Battle/SeaFrames.h\""), "includes");
	}

	std::printf("The dramatic splashes (Battle/SeaSplashRows.h, two switches, each off by default)\n");
	{
		const std::string Fx = Src + "/../../Content/Effects/";
		const std::string Kit = ReadAll(Fx + "battle-fx.json"), Splashes = ReadAll(Fx + SeaSplashRows::SplashesFile), Torpedo = ReadAll(Fx + SeaSplashRows::TorpedoFile);
		Check("the recipe and its two overlays read", Kit.size() > 100000 && Splashes.size() > 1000 && Torpedo.size() > 500, std::to_string(Splashes.size()) + " and " + std::to_string(Torpedo.size()) + " bytes");
		const auto HasRow = [](const std::string& File, const std::string& Row) { return Has(File, "\"" + Row + "\": {"); };
		// (off: the names the scene passed before these rows were made, whatever the bore)
		bool bOff = SeaSplashRows::Columns(false, false).empty();
		for (double Bore : { 0.0, 40.0, 76.0, 127.0, 152.0, 203.0, 280.0, 381.0, 460.0 })
		{
			bOff = bOff && std::string(SeaSplashRows::Shell("heavy", Bore, false)) == "bomb500" && std::string(SeaSplashRows::Shell("medium", Bore, false)) == "bomb250" &&
				   std::string(SeaSplashRows::Shell("light", Bore, false)) == "how150" && std::string(SeaSplashRows::Shell("small", Bore, false)) == "how105" &&
				   SeaSplashRows::HitColumn("shell_heavy", Bore, false).empty();
		}
		bOff = bOff && std::string(SeaSplashRows::NearMiss("bomb250", false)) == "bomb250" && std::string(SeaSplashRows::NearMiss("bomb60", false)) == "how105" &&
			   std::string(SeaSplashRows::NearMiss("torpedo", false)) == "how105";
		Check("off: the scene's own rows as before, no column named for a hit, none set on the stage", bOff, "shells, near misses, hits");
		// (on: a taller column for a bigger gun, and every row named is one of the overlay's or the kit's own light shell's)
		int Wrong = 0;
		std::string Names;
		const std::vector<std::string> Weights = { "heavy", "medium", "light", "small", "" };
		for (const std::string& Weight : Weights)
		{
			for (double Bore = 0.0; Bore <= 500.0; Bore += 1.0)
			{
				const std::string Row = SeaSplashRows::Shell(Weight, Bore, true);
				Wrong += Row == "light" ? (HasRow(Kit, Row) && Bore > 0.0 && Bore < 60.0 ? 0 : 1) : HasRow(Splashes, Row) ? 0 : 1;
				Wrong += SeaSplashRows::HitColumn("shell_" + Weight, Bore, true) == Row ? 0 : 1;
				Names += Has(Names, "|" + Row + "|") ? "" : "|" + Row + "|";
			}
		}
		for (const auto& Row : SeaSplashRows::Columns(true, false))
		{
			Wrong += HasRow(Splashes, Row.second) && Row.first != "torpedo" ? 0 : 1;
		}
		Wrong += SeaSplashRows::HitColumn("torpedo", 0.0, true).empty() && SeaSplashRows::HitColumn("dive", 0.0, true).empty() ? 0 : 1;
		Wrong += HasRow(Splashes, SeaSplashRows::NearMiss("bomb250", true)) && HasRow(Splashes, SeaSplashRows::NearMiss("bomb60", true)) && HasRow(Kit, SeaSplashRows::NearMiss("torpedo", true)) ? 0 : 1;
		Check("the splashes on: every row a shell, a near miss, a hit or a magazine names is in the overlay, at every bore", Wrong == 0, std::to_string(Wrong) + " wrong; " + Names);
		Check("by the gun: a 4 inch small, a 6 inch light, an 8 inch medium, an 11 inch, a 15 inch heavy and an 18 inch its own",
			std::string(SeaSplashRows::Shell("light", 102.0, true)) == "sea_small" && std::string(SeaSplashRows::Shell("light", 152.0, true)) == "sea_light" && std::string(SeaSplashRows::Shell("medium", 203.0, true)) == "sea_medium" &&
				std::string(SeaSplashRows::Shell("heavy", 280.0, true)) == "sea_heavy11" && std::string(SeaSplashRows::Shell("heavy", 381.0, true)) == "sea_heavy" && std::string(SeaSplashRows::Shell("heavy", 460.0, true)) == "sea_heavy18", "six bores");
		const auto OnlyTorpedo = SeaSplashRows::Columns(false, true), Both = SeaSplashRows::Columns(true, true);
		Check("the torpedo's column on alone: a torpedo's and no other; its row in its own file, not in the splashes'; both on, both",
			OnlyTorpedo.size() == 1 && OnlyTorpedo[0].first == "torpedo" && HasRow(Torpedo, OnlyTorpedo[0].second) && !HasRow(Splashes, OnlyTorpedo[0].second) && Both.size() == SeaSplashRows::Columns(true, false).size() + 1,
			std::to_string(Both.size()) + " strikes");
		bool bNew = true;
		for (const char* Row : { "sea_heavy18", "sea_heavy", "sea_heavy11", "sea_medium", "sea_light", "sea_small", "sea_bomb250", "sea_torpedo" })
		{
			bNew = bNew && !HasRow(Kit, Row);
		}
		Check("the kit's own recipe holds none of the naval rows: with both switches off nothing can ask for one", bNew, "8 rows");
		const std::string Cpp = ReadAll(Src + "/Battle/SeaBattle.cpp"), Air = ReadAll(Src + "/Battle/AirBattle.cpp"), Ship = ReadAll(Src + "/Release2Ship.cpp");
		Check("the fleet action reads both, and lays each file only under its own",
			Has(Cpp, "bSplashRows = SeaLookSwitches::TakeOnOff(SeaLook, \"TheaterSeaSplashes=\");") && Has(Cpp, "bTorpedoColumn = SeaLookSwitches::TakeOnOff(SeaLook, \"TheaterSeaTorpedoColumn=\");") &&
				Has(Cpp, "\tif (bSplashRows)\n\t{\n\t\tEffects->LayOver(UTF8_TO_TCHAR(SeaSplashRows::SplashesFile));") && Has(Cpp, "\tif (bTorpedoColumn)\n\t{\n\t\tEffects->LayOver(UTF8_TO_TCHAR(SeaSplashRows::TorpedoFile));") &&
				Cpp.find("LayOver(UTF8_TO_TCHAR(SeaSplashRows::TorpedoFile));") < Cpp.find("if (!Effects->Begin(Root, UnitsPerMetre, [this](const FVector& Point)"),
			"SeaBattle.cpp");
		// (since 24 December 2026 the air scene lays both files, and names every row, with the filmed columns of water: AIR-SCENE.md item 160)
		Check("the air scene (Pearl Harbor, Midway) reads the torpedo's, which only \"1\" turns on, and the rest with the filmed columns alone",
			Has(Air, "FParse::Value(FCommandLine::Get(), TEXT(\"TheaterSeaTorpedoColumn=\"), Column, false) && Column == TEXT(\"1\");") && Has(Air, "\t\tif (bTorpedoColumn || S.bFilmWater)\n\t\t{\n\t\t\tKit.LayOver(UTF8_TO_TCHAR(SeaSplashRows::TorpedoFile));") &&
				Has(Air, "\t\tif (S.bFilmWater)\n\t\t{\n\t\t\tKit.LayOver(UTF8_TO_TCHAR(SeaSplashRows::SplashesFile));") &&
				Has(Air, "SeaSplashRows::Columns(S.bFilmWater, bTorpedoColumn || S.bFilmWater)") && !Has(Air, "TheaterSeaSplashes") && !Has(Air, "TEXT(\"sea_torpedo\")"),
			"AirBattle.cpp");
		bool bRows = true;
		for (const char* Asks : { "TEXT(\"-TheaterSeaSplashes=1\"), true,", "TEXT(\"-TheaterSeaTorpedoColumn=1\"), true," })
		{
			bRows = bRows && Has(Ship, Asks);
		}
		Check("both on the release 2 list, on (the owner's yes of 22 December 2026)", bRows, "Release2Ship.cpp");
	}

	std::printf("The finer ships and their turrets (-TheaterSeaFineShips=, -TheaterSeaFineNear=, -TheaterSeaTurrets=)\n");
	{
		using namespace SeaLookSwitches;
		const std::string Cpp = ReadAll(Src + "/Battle/SeaBattle.cpp"), Stage = ReadAll(Src + "/Battle/AirStage.cpp"), Air = ReadAll(Src + "/Battle/AirBattle.cpp"), Ship = ReadAll(Src + "/Release2Ship.cpp");
		auto Taken = [](const std::map<std::string, std::string>& Line, bool& bShips, bool& bGuns, bool& bRefused, float& Near)
		{
			Look Of = Read([&Line](const Switch& One, std::string& Value)
			{
				const auto Found = Line.find(One.Name);
				Value = Found == Line.end() ? std::string() : Found->second;
				return Found != Line.end();
			});
			bShips = TakeOnOff(Of, "TheaterSeaFineShips=");
			Near = TakeReviewNumber(Of, "TheaterSeaFineNear=", bShips, 1.0f, 8.0f).Value;
			bGuns = TakeOnOffWhere(Of, "TheaterSeaTurrets=", bShips, &bRefused);
		};
		bool bShips = true, bGuns = true, bRefused = true;
		float Near = 1.0f;
		Taken({}, bShips, bGuns, bRefused, Near);
		Check("none asked: the ships and their turrets as today, nothing refused", !bShips && !bGuns && !bRefused && Near == 0.0f, "off");
		Taken({ { "TheaterSeaTurrets=", "1" }, { "TheaterSeaFineNear=", "4" } }, bShips, bGuns, bRefused, Near);
		Check("the turrets asked without the finer ships: refused, off", !bShips && !bGuns && bRefused && Near == 0.0f, "refused");
		Taken({ { "TheaterSeaTurrets=", "1" }, { "TheaterSeaFineShips=", "1" }, { "TheaterSeaFineNear=", "4" } }, bShips, bGuns, bRefused, Near);
		Check("both asked: both on, and four at once in the nearest form", bShips && bGuns && !bRefused && Near == 4.0f, "on");
		Check("the fleet action reads the three, and sets the finer ships on its stage only under their own, after the paint",
			Has(Cpp, "const bool bFineShips = SeaLookSwitches::TakeOnOff(SeaLook, \"TheaterSeaFineShips=\");") && Has(Cpp, "TakeReviewNumber(SeaLook, \"TheaterSeaFineNear=\", bFineShips, 1.0f, 8.0f);") &&
				Has(Cpp, "bTurrets = SeaLookSwitches::TakeOnOffWhere(SeaLook, \"TheaterSeaTurrets=\", bFineShips, &bRefused);") && Has(Cpp, "\tif (bFineShips)\n\t{\n") &&
				Cpp.find("Stage->SetFineShips(") != std::string::npos && Cpp.find("Stage->SetFineShips(") == Cpp.rfind("Stage->SetFineShips(") && Cpp.find("Stage->SetShipPaint(") < Cpp.find("Stage->SetFineShips("),
			"SeaBattle.cpp");
		Check("the turrets are stepped and flash only under theirs", Has(Cpp, "\t\tif (bTurrets)\n\t\t{\n\t\t\tTrainTurrets(Ship);\n\t\t}") && Has(Cpp, "\tif (bTurrets && !bSkip)\n\t{\n\t\tFlashTurrets();\n\t}"), "SeaBattle.cpp");
		Check("the stage lays, shows and forgets them only when it was told to; the air scene tells it once, under its own row",
			Has(Stage, "\tif (!Ship.Hull && FineShips.IsValid())\n\t{\n\t\tLayFine(Ship);") && Has(Stage, "\tif (FineShips.IsValid())\n\t{\n\t\tShowFine();\n\t}") && Has(Air, "if (FLandLive::RuleNow(TEXT(\"flyFineShips\")))\n") &&
				Air.find("flyFineShips\")))") < Air.find("SetFineShips(") && Air.find("SetFineShips(") == Air.rfind("SetFineShips("),
			"AirStage.cpp");
		Check("both on the release 2 list, on (the owner's yes of 22 December 2026)", Has(Ship, "TEXT(\"-TheaterSeaFineShips=1\"), true,") && Has(Ship, "TEXT(\"-TheaterSeaTurrets=1\"), true,"), "Release2Ship.cpp");
	}

	std::printf("Words\n");
	{
		int Dice = 0;
		for (const std::string& One : Said)
		{
			Dice += Has(Lower(One), "dice") ? 1 : 0;
		}
		Check("no line says dice", Dice == 0, std::to_string(Said.size()) + " lines");
	}

	std::printf("%d checks, %d failed\n%s\n", Checks, Failed, Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
