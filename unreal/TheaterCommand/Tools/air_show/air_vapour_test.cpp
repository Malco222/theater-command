// The high bombers' trails (Battle/AirVapour, AirVapourChip.inl; AIR-SCENE.md item 181, the Battle rules card's row
// "flyGrandTrails") and the height a raid is drawn at (Battle/AirHeights, AirFeed::RaiseTo; item 182, "flyHighRaid"). Brian,
// 25 December 2026: "how about vapor trails for bombers at high levels", "make it realistic and cinimatic feeling".
//
// The trails: made-up aircraft flown along known lines, so that each thing a trail does can be measured (clear air behind the
// engines, four lines drawn into two and two into one, how long it hangs in dry air and in damp, a fighter's turns left where
// he flew, nothing over the lens, the same trail however the frames fall); the sheet and the chip's arithmetic. The heights:
// what is raised, by how much, that what was level stays level and nobody's order changes. Then every recording given: who
// trails, with the raise and without, the counts the player reads untouched, and the cost of a frame's mesh. With --source,
// the scene's hooks and the rows.
//
// Usage: air_vapour_test --laws
//        air_vapour_test <recording.json> ...
//        air_vapour_test --source <TheaterCommand, the project's folder>
// Exit 1 on a failure.

#include "Battle/AirFeed.h"
#include "Battle/AirHeights.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"
#include "Battle/AirVapour.h"
#include "air_vapour_chip.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double Pi = 3.14159265358979323846;
	int Failed = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s: %s%s%s%s\n", bOk ? "pass" : "FAIL", What.c_str(), Detail.empty() ? "" : " (", Detail.c_str(), Detail.empty() ? "" : ")");
		Failed += bOk ? 0 : 1;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Text;
		Text << In.rdbuf();
		Out = Text.str();
		return true;
	}

	std::string Said(const char* How, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Line[260];
		std::snprintf(Line, sizeof Line, How, A, B, C, D);
		return Line;
	}

	/** A B-17's four engines, forward, right and up of her middle, metres. */
	const Vec Four[4] = { Vec(4.0, -8.6, 0.0), Vec(5.0, -3.9, -0.3), Vec(5.0, 3.9, -0.3), Vec(4.0, 8.6, 0.0) };
	const Vec One[1] = { Vec(3.0, 0.0, 0.0) };
	constexpr double Pace = 78.0; // metres an air second

	AirVapour::Eye EyeAt(const Vec& At, const Vec& Look)
	{
		AirVapour::Eye E;
		E.At = At;
		E.Forward = (Look - At).Unit();
		E.Right = E.Forward.Cross(Vec(0.0, 0.0, 1.0)).Unit();
		E.Up = E.Right.Cross(E.Forward);
		E.HalfAcross = std::tan(27.5 * Pi / 180.0);
		E.HalfUp = E.HalfAcross * 9.0 / 16.0;
		return E;
	}

	/** One bomber north along the line x 0 at 7,900 m for so long, a step at a time. */
	void Straight(AirVapour::Trails& T, double Until, double Step, bool bEnRoute = false, double From = 0.0)
	{
		for (double Now = From; Now <= Until + 1e-9; Now += Step)
		{
			T.Fly(7, Now, Vec(0.0, Pace * Now, 7900.0), 0.0, 0.0, 0.0, Pace, 31.6, Four, 4, 1.0, false, bEnRoute && Now == From);
			T.Step(Now);
		}
	}

	/** The trail's lines where they cross a plane across it so far behind her: their middles' places to her right, those with more in them than Least. */
	std::vector<double> Across(const AirVapour::Trails& T, double Y, double Least = 0.01)
	{
		std::vector<double> Out;
		const std::vector<AirVapour::Corner>& C = T.Corners();
		for (size_t Q = 0; Q + 3 < C.size(); Q += 4)
		{
			const Vec Old = (C[Q].At + C[Q + 1].At) * 0.5, New = (C[Q + 2].At + C[Q + 3].At) * 0.5;
			if ((Old.Y - Y) * (New.Y - Y) > 0.0) continue;
			const double S = std::fabs(New.Y - Old.Y) > 1e-6 ? (Y - Old.Y) / (New.Y - Old.Y) : 0.0;
			const double Thick = C[Q].Thick + (C[Q + 2].Thick - C[Q].Thick) * S;
			if (Thick < Least) continue;
			const double X = Old.X + (New.X - Old.X) * S;
			if (std::none_of(Out.begin(), Out.end(), [&](double Was) { return std::fabs(Was - X) < 0.5; })) Out.push_back(X);
		}
		std::sort(Out.begin(), Out.end());
		return Out;
	}

	std::string Listed(const std::vector<double>& V)
	{
		std::string Out;
		for (double X : V) Out += Said(Out.empty() ? "%.1f" : ", %.1f", X);
		return Out.empty() ? "none" : Out + " m";
	}

	void Lines()
	{
		AirVapour::Trails T;
		T.Begin(0.7, Vec());
		const double Damp = T.Life();
		Straight(T, 100.0, 1.0 / 30.0);
		const double Her = Pace * 100.0;
		Check(T.Count() == 1, "one bomber, one trail", "");
		// (seen from above her, near enough to tell her engines' lines apart)
		T.Build(100.0, EyeAt(Vec(3.0, Her - 180.0, 8350.0), Vec(0.0, Her - 180.0, 7900.0)));
		const std::vector<double> Clear = Across(T, Her - 40.0, 0.0005), Apart = Across(T, Her - 130.0), Two = Across(T, Her - 400.0);
		Check(Clear.empty(), "clear air behind the engines", Listed(Clear));
		Check(Apart.size() == 4, "a line from each of her four engines", Listed(Apart));
		// (on each side the pair of lines drawn into the tip's vortex, which is where the wing's one line runs)
		const double Tip = T.Is.VortexOut * 31.6;
		Check(!Two.empty() && std::all_of(Two.begin(), Two.end(), [&](double X) { return std::fabs(std::fabs(X) - Tip) < 2.5; }) && Two.front() < 0.0 && Two.back() > 0.0,
			"four hundred metres on, two lines, one from each wing", Listed(Two));
		T.Build(100.0, EyeAt(Vec(3.0, Her - 1800.0, 12000.0), Vec(0.0, Her - 1800.0, 7900.0)));
		const std::vector<double> Band = Across(T, Her - 1800.0);
		Check(Band.size() == 1, "two kilometres on, one band", Listed(Band));
		double Low = 1e9;
		for (const AirVapour::Corner& C : T.Corners()) Low = std::min(Low, C.At.Z);
		Check(Low < 7880.0 && Low > 7600.0, "it sinks slowly", Said("its lowest %.0f m under where it was flown", 7900.0 - Low));

		// She is shot down, or comes home: it hangs, and is gone at its life's end.
		for (double Now = 100.1; Now < 100.0 + Damp - 5.0; Now += 5.0) T.Step(Now);
		const int Hangs = T.Count();
		for (double Now = 100.0 + Damp; Now < 112.0 + Damp; Now += 5.0) T.Step(Now);
		Check(Hangs == 1 && T.Count() == 0, "it hangs after she has gone, and then it is gone", Said("%.0f air s in damp air", Damp));
		AirVapour::Trails Dry;
		Dry.Begin(0.1, Vec());
		Check(Dry.Life() < 0.5 * Damp, "in dry air it does not last", Said("%.0f air s", Dry.Life()));

		// The same trail however the frames fall: the Mac's, a slow one's, and the minutes a black cut passes over (0.8 battle s a step).
		const auto Laid = [](double Step) {
			AirVapour::Trails Any;
			Any.Begin(0.7, Vec(8.0, 3.0, 0.0));
			for (double Now = 0.0; Now <= 120.0 + 1e-9; Now += Step)
			{
				// (a slow weave, so that there is a shape to keep)
				const double Way = 12.0 * std::sin(Now * 0.12);
				Any.Fly(3, Now, Vec(-Pace * 0.2094 / 0.12 * std::cos(Now * 0.12), Pace * Now, 7900.0), Way, 0.0, 0.0, Pace, 31.6, Four, 4, 1.0, false, false);
				Any.Step(Now);
			}
			Any.Build(120.0, EyeAt(Vec(-4000.0, Pace * 95.0, 9500.0), Vec(0.0, Pace * 95.0, 7900.0)));
			return Any;
		};
		const AirVapour::Trails Fine = Laid(1.0 / 60.0), Coarse = Laid(1.6);
		double Worst = 0.0;
		for (const AirVapour::Corner& C : Coarse.Corners())
		{
			if (C.Thick < 0.009 || std::fabs(C.At.Y - Pace * 95.0) > 1900.0) continue; // (what the eye's picture holds of it)
			double Best = 1e9;
			for (size_t Q = 0; Q + 3 < Fine.Corners().size(); Q += 4)
				for (const size_t Edge : { size_t(0), size_t(1) }) // (its two long edges: 0 to 3, 1 to 2)
				{
					const Vec A = Fine.Corners()[Q + Edge].At, Run = Fine.Corners()[Q + 3 - Edge].At - A;
					const double Along = std::clamp((C.At - A).Dot(Run) / std::max(Run.Dot(Run), 1e-9), 0.0, 1.0);
					Best = std::min(Best, (A + Run * Along - C.At).Length());
				}
			Worst = std::max(Worst, Best);
		}
		Check(Worst < 60.0, "the same trail at sixty frames a second and in steps of 1.6 s", Said("no corner farther than %.0f m from the other's, over 4 km of it", Worst));

		// A raid met on its way has its trail behind it.
		AirVapour::Trails Met;
		Met.Begin(0.7, Vec());
		Straight(Met, 0.1, 1.0 / 30.0, true);
		Met.Build(0.1, EyeAt(Vec(6000.0, 0.0, 12000.0), Vec(0.0, -3000.0, 7900.0)));
		double Behind = 0.0;
		for (const AirVapour::Corner& C : Met.Corners()) Behind = std::min(Behind, C.At.Y);
		Check(Behind < -4000.0, "a raid met on its way has its trail behind it already", Said("%.1f km of it", -Behind / 1000.0));

		// A fighter's trail stays where he flew: a loop flat round, 400 m across its middle.
		AirVapour::Trails Curl;
		Curl.Begin(0.7, Vec());
		const double Round = 200.0, Fast = 130.0;
		for (double Now = 0.0; Now < 20.0; Now += 1.0 / 30.0)
		{
			const double A = Now * Fast / Round;
			Curl.Fly(9, Now, Vec(Round * std::cos(A), Round * std::sin(A), 8200.0), -A * 180.0 / Pi, 0.0, 60.0, Fast, 10.5, One, 1, 1.0, true, false);
			Curl.Step(Now);
		}
		const int Quads = Curl.Build(20.0, EyeAt(Vec(0.0, 0.0, 9600.0), Vec(1.0, 0.0, 8200.0)));
		double Off = 0.0;
		for (size_t Q = 0; Q + 1 < Curl.Corners().size(); Q += 4)
		{
			const Vec Mid = (Curl.Corners()[Q].At + Curl.Corners()[Q + 1].At) * 0.5;
			Off = std::max(Off, std::fabs(std::hypot(Mid.X, Mid.Y) - Round));
		}
		Check(Quads > 10 && Off < 14.0, "a fighter's turns stand in the sky as he flew them", Said("a circle 400 m across kept to %.1f m, in %.0f quads", Off, Quads));

		// Nothing of a trail is a sheet over the lens: an eye in the middle of one.
		AirVapour::Trails Near;
		Near.Begin(0.7, Vec());
		Straight(Near, 60.0, 1.0 / 30.0);
		const Vec In(0.0, Pace * 60.0 - 1500.0, 7885.0);
		Near.Build(60.0, EyeAt(In, Vec(0.0, Pace * 60.0, 7900.0)));
		double Over = 0.0;
		bool bFinite = true;
		for (const AirVapour::Corner& C : Near.Corners())
		{
			bFinite = bFinite && std::isfinite(C.At.X + C.At.Y + C.At.Z + C.Thick + C.U + C.V + C.Old);
			// (its middle's distance, not its edge's)
			if ((C.At - In).Length() < 14.0) Over = std::max(Over, static_cast<double>(C.Thick));
		}
		Check(bFinite && Over < 0.012, "none of it is a sheet over the lens", Said("the thickest within 14 m of the eye %.3f", Over));

		// (Brian, 25 December 2026, of the first ones: "cool but kinda distracting") A raid's trails never bury its aircraft: what
		// each has goes down as they grow in number, no trail is a solid white, and a raid of any size has clear air round it.
		const auto Raid = [&](int Bombers, double& Thickest, double& Beside) {
			AirVapour::Trails Many;
			Many.Begin(0.7, Vec());
			for (double Now = 0.0; Now <= 60.0 + 1e-9; Now += 0.25)
			{
				for (int K = 0; K < Bombers; ++K)
					Many.Fly(K, Now, Vec(60.0 * (K % 8), Pace * Now - 90.0 * (K / 8), 7900.0 + 25.0 * (K % 3)), 0.0, 0.0, 0.0, Pace, 31.6, Four, 4, 1.0, false, Now == 0.0);
				Many.Step(Now);
			}
			Many.Build(60.0, EyeAt(Vec(-2500.0, Pace * 60.0 - 500.0, 8300.0), Vec(0.0, Pace * 60.0 - 500.0, 7900.0)));
			Thickest = Beside = 0.0;
			for (const AirVapour::Corner& C : Many.Corners())
			{
				Thickest = std::max(Thickest, static_cast<double>(C.Thick));
				if (Bombers == 1 && C.At.Y > Pace * 60.0 - 100.0) Beside = std::max(Beside, static_cast<double>(C.Thick));
			}
			return Many.Share();
		};
		double Lone = 0.0, Close = 0.0, Whole = 0.0, None = 0.0;
		const double ShareOne = Raid(1, Lone, Close), ShareMany = Raid(48, Whole, None);
		Check(ShareOne == 1.0 && std::fabs(ShareMany - 0.5) < 0.01 && Whole < 0.7 * Lone, "a raid of 48 shares the white of a dozen", Said("each has %.0f%% of a lone one's, %.2f at the thickest against %.2f", 100.0 * ShareMany, Whole, Lone));
		Check(Lone < 0.3 && Close < 0.03, "no trail is solid, and the hundred metres behind an aircraft are as good as clear", Said("%.2f at the thickest, %.3f there", Lone, Close));

		// The clock gone back (a recording begun again), or an aircraft put somewhere else: no line drawn between the two.
		AirVapour::Trails Jump;
		Jump.Begin(0.7, Vec());
		Straight(Jump, 30.0, 1.0 / 30.0);
		Jump.Fly(7, 30.1, Vec(30000.0, 0.0, 7900.0), 0.0, 0.0, 0.0, Pace, 31.6, Four, 4, 1.0, false, false);
		Jump.Step(30.1);
		for (double Now = 30.2; Now < 34.0; Now += 0.1)
		{
			Jump.Fly(7, Now, Vec(30000.0, Pace * (Now - 30.1), 7900.0), 0.0, 0.0, 0.0, Pace, 31.6, Four, 4, 1.0, false, false);
			Jump.Step(Now);
		}
		Jump.Build(34.0, EyeAt(Vec(15000.0, -9000.0, 9000.0), Vec(15000.0, 0.0, 7900.0)));
		double Between = 0.0;
		for (const AirVapour::Corner& C : Jump.Corners()) if (C.At.X > 500.0 && C.At.X < 29500.0) Between += 1.0;
		Check(Jump.Count() == 2 && Between == 0.0, "an aircraft put somewhere else begins a new trail", "");
	}

	void Sheet()
	{
		std::vector<uint8_t> A, B;
		AirVapour::MakeSheet(A);
		AirVapour::MakeSheet(B);
		const int W = AirVapour::SheetWide, H = AirVapour::SheetLong;
		Check(A.size() == static_cast<size_t>(W) * H * 4 && A == B, "the sheet, the same each time it is made", "");
		if (A.size() != static_cast<size_t>(W) * H * 4) return;
		const auto At = [&](int X, int Y, int C) { return static_cast<int>(A[(static_cast<size_t>((Y + H) % H) * W + (X + W) % W) * 4 + C]); };
		// (its seams no harder than any other line of it)
		double Inside[2] = {}, Seam[2] = {};
		for (int Y = 0; Y < H; ++Y)
			for (int X = 0; X < W; ++X)
			{
				const double Dx = std::abs(At(X + 1, Y, 0) - At(X, Y, 0)), Dy = std::abs(At(X, Y + 1, 0) - At(X, Y, 0));
				(X == W - 1 ? Seam[0] : Inside[0]) += X == W - 1 ? Dx / H : Dx / ((W - 1.0) * H);
				(Y == H - 1 ? Seam[1] : Inside[1]) += Y == H - 1 ? Dy / W : Dy / ((H - 1.0) * W);
			}
		Check(Seam[0] < 1.6 * Inside[0] && Seam[1] < 1.6 * Inside[1], "it runs on without a seam, across and along", Said("a step at the seam %.1f and %.1f, inside %.1f and %.1f", Seam[0], Seam[1], Inside[0], Inside[1]));
		int Least = 255, Most = 0;
		for (size_t K = 0; K < A.size(); K += 4) { Least = std::min<int>(Least, A[K]); Most = std::max<int>(Most, A[K]); }
		Check(Least == 0 && Most == 255, "its lumps use all of its range", "");
	}

	void Chip()
	{
		using namespace AirVapourChipCpp;
		FVapourChip Chip;
		Chip.Pad = 0.0f;
		const float3 SunInk(1.0f, 0.9f, 0.8f), SkyInk(0.2f, 0.25f, 0.35f);
		const float4 Flat(0.6f, 0.5f, 0.5f, 0.5f);
		const auto Look = [&](float X, float Thick, float Old, float SunSide, float4 Lumps) {
			return Chip.Look(float4(X, 0.2f, Thick, Old), float4(SunSide, 0.3f, 0.0f, 0.0f), Lumps, Lumps, SunInk, SkyInk);
		};
		bool bFinite = true, bEdge = true;
		for (float X = -1.0f; X <= 1.0f; X += 0.05f)
			for (float Thick : { 0.0f, 0.2f, 1.0f, 3.0f })
				for (float Old : { 0.0f, 0.3f, 1.0f })
					for (float Lump : { 0.0f, 0.5f, 1.0f })
					{
						const FVapourLook L = Look(X, Thick, Old, 0.7f, float4(Lump, Lump, 1.0f - Lump, Lump));
						bFinite = bFinite && std::isfinite(L.Alpha + L.Colour.x + L.Colour.y + L.Colour.z) && L.Alpha >= 0.0f && L.Alpha < 1.0001f && L.Colour.x >= 0.0f && L.Colour.x < 6.0f;
						if (std::fabs(X) > 0.999f || Thick == 0.0f) bEdge = bEdge && L.Alpha < 0.004f;
					}
		Check(bFinite, "every dot of it a colour and a share", "");
		Check(bEdge, "nothing at its edges: no hard border to the ribbon", "");
		const FVapourLook Fresh = Look(0.0f, 1.0f, 0.0f, 0.7f, Flat);
		Check(Fresh.Alpha > 0.7f, "fresh, its middle is nearly solid", Said("%.2f", Fresh.Alpha));
		const FVapourLook Sunny = Look(0.6f, 1.0f, 0.2f, 0.8f, Flat), Shade = Look(-0.6f, 1.0f, 0.2f, 0.8f, Flat);
		Check(Sunny.Colour.x > 1.25f * Shade.Colour.x && Shade.Colour.x > 0.2f, "round: bright on the side of the sun, never black on the other", Said("%.2f and %.2f", Sunny.Colour.x, Shade.Colour.x));
		const auto Whole = [&](float Old, float Lump) {
			double Sum = 0.0;
			for (float X = -1.0f; X <= 1.0f; X += 0.02f) Sum += Look(X, 1.0f, Old, 0.7f, float4(Lump, 0.5f, 0.5f, 0.5f)).Alpha;
			return Sum;
		};
		Check(Whole(0.0f, 0.3f) / Whole(0.0f, 0.9f) > Whole(1.0f, 0.3f) / Whole(1.0f, 0.9f) + 0.1, "torn by its lumps the more the older it is",
			Said("a hollow holds %.0f%% of what a lump does when fresh, %.0f%% when old", 100.0 * Whole(0.0f, 0.3f) / Whole(0.0f, 0.9f), 100.0 * Whole(1.0f, 0.3f) / Whole(1.0f, 0.9f)));
		// The numbers a corner carries: the place along the sheet never far from nothing, so that half precision holds it.
		AirVapour::Trails T;
		T.Begin(0.7, Vec());
		Straight(T, 200.0, 0.1);
		const AirVapour::Eye E = EyeAt(Vec(700.0, Pace * 200.0, 8100.0), Vec(0.0, Pace * 190.0, 7900.0));
		T.Build(200.0, E);
		double Most = 0.0;
		for (size_t Q = 0; Q + 3 < T.Corners().size(); Q += 4)
		{
			const double Base = AirVapour::BaseOf(T.Corners()[Q]);
			for (size_t K = 0; K < 4; ++K)
			{
				float N[8];
				AirVapour::Numbers(T.Corners()[Q + K], Base, E.At, Vec(-0.6, -0.6, 0.5).Unit(), N);
				Most = std::max(Most, static_cast<double>(std::fabs(N[1])));
			}
		}
		Check(Most < 16.0, "the place along the sheet stays small enough for the chip's half precision", Said("%.2f lengths at most", Most));
	}

	void Heights()
	{
		using namespace AirHeights;
		const double Winter = AirFeed::TrailHeight("northwest Europe", 11, 53.0), Summer = AirFeed::TrailHeight("northwest Europe", 6, 53.0), Tropic = AirFeed::TrailHeight("tropical", 6, -5.0);
		const auto Of = [&](const char* Kind, bool bNight, const char* Bomber) { return For(Kind, bNight, Bomber, Winter, 0.0); };
		const Raise B17 = Of("bomb", false, "B17"), Lanc = Of("bomb", false, "Lancaster"), None;
		Check(B17.Is() && std::fabs(B17.Of(RaidBand) - 7900.0) < 1e-9 && B17.Kind == Level::High, "a high mission of B-17s on a city is drawn at 7,900 m", Said("%.0f", B17.Of(RaidBand)));
		Check(!None.Is() && None.Of(4500.0) == 4500.0 && None.Of(123.4) == 123.4 && None.TrailFrom(4600.0) == 4600.0 && None.TrailWhole() == 600.0 && None.StepUp == 0.0, "off, every height is the rules' own, and the day's for trails", "");
		Check(!Of("fleet", false, "B17").Is() && !Of("harbour", false, "B17").Is() && !Of("bomb", true, "B17").Is(), "a strike on ships and a night raid keep the rules' heights", "");
		Check(Of("fleet", false, "B17").TrailFrom(Winter) == 0.0 && Of("ground", false, "B17").TrailFrom(Winter) == 0.0 && Of("bomb", false, "Ju88").TrailFrom(Winter) == 0.0, "and nobody trails over one, nor over a raid of light bombers", "");
		// The three kinds, over many raids: each battle its own, always the same.
		int Kinds[4] = {}, Again = 0, Warm = 0, Sweeps[4] = {};
		const int Raids = 4000;
		for (int K = 0; K < Raids; ++K)
		{
			const std::string Named = "Raid on Bremen|" + std::to_string(1 + K % 28) + " December 194" + std::to_string(K % 6) + "|" + std::to_string(K);
			const double Number = NumberOf(Named);
			const Raise R = For("bomb", false, "B17", Winter, Number);
			++Kinds[static_cast<int>(R.Kind)];
			Again += For("bomb", false, "B17", Winter, NumberOf(Named)).Kind == R.Kind;
			Warm += For("bomb", false, "B17", Tropic, Number).Floor > 0.0 || For("bomb", false, "Lancaster", Summer, Number).Floor > 0.0;
			++Sweeps[static_cast<int>(For("superiority", false, "", Winter, Number).Kind)];
		}
		Check(std::fabs(Kinds[3] / double(Raids) - HighShare) < 0.03 && std::fabs(Kinds[2] / double(Raids) - MixedShare) < 0.03 && Kinds[0] == 0,
			"of B-17 raids in cold air about one in four trails, and in about three of ten the high squadrons only", Said("%.0f, %.0f and %.0f of 4,000 (ordinary the last)", Kinds[3], Kinds[2], Kinds[1]));
		Check(Again == Raids, "the same battle is the same kind of raid every time", "");
		Check(Warm == 0, "none in a warm sky, where the day's height for trails is over the raid", "");
		Check(Sweeps[2] == 0 && Sweeps[3] > 0 && Sweeps[1] > Sweeps[3], "a fight for the sky alone has no high squadrons of bombers", "");
		const Raise Plain = For("bomb", false, "B17", Winter, 0.99), Mixed = For("bomb", false, "B17", Winter, HighShare + 0.01);
		Check(Plain.Kind == Level::Ordinary && Plain.Raid > RaidBand && Plain.Raid < 7900.0 && Plain.TrailFrom(Winter) == 0.0, "an ordinary raid flies lower, and nobody trails", Said("%.0f m", Plain.Raid));
		Check(Mixed.Kind == Level::Mixed && Mixed.Raid == 7900.0 && Mixed.Floor > Mixed.Raid && Mixed.Raid + Mixed.StepUp > Mixed.Floor + Mixed.TrailWhole(), "a mixed raid's lead flies under the air that keeps a trail, its high squadrons well up in it", Said("%.0f m, trails from %.0f, the high ones at %.0f", Mixed.Raid, Mixed.Floor, Mixed.Raid + Mixed.StepUp));
		bool bRises = true, bGround = B17.Of(0.0) == 0.0 && Lanc.Of(0.0) == 0.0, bRoof = true, bNever = true;
		double Was = -1.0;
		for (double Alt = 0.0; Alt <= 9000.0; Alt += 10.0)
		{
			const double Now = B17.Of(Alt);
			bRises = bRises && Now >= Was;
			bRoof = bRoof && Now <= Roof;
			bNever = bNever && Now >= Alt - 1e-9;
			Was = Now;
		}
		Check(bRises && bGround && bRoof && bNever, "one rising curve from the ground: nobody passes above or below another by it", Said("to %.0f m at the most", Was));
	}

	/** Plays a recording and says who trailed, of the seconds its aircraft were up. */
	struct Trailed
	{
		double Bombers = 0.0, BombersUp = 0.0, Fighters = 0.0, FightersUp = 0.0, Lowest = 1e9, Build = 0.0, BuildMost = 0.0, Dive = 0.0;
		double Wrong = 0.0; // (a mixed raid: a bomber of a high squadron in her place that does not trail, or another that does)
		int Quads = 0;
		std::string Counts, Clouds;
	};

	Trailed Fly(AirFeed::Recording Rec, bool bHigh, bool bBuild, AirHeights::Level Asked = AirHeights::Level::Rules)
	{
		Trailed Out;
		AirFeed::RaiseTo(Rec.Board, bHigh, Asked);
		AirFeed::RaiseViews(Rec.Board, Rec.Views);
		for (const AirFeed::Frame& F : Rec.Views)
			for (const AirShow::Group& G : F.Groups) Out.Counts += Said("%.0f/%.1f/%.0f;", G.Id, G.CountAlt, G.N);
		const AirSky::Placing Place = AirFeed::PlacingOf(Rec.Board, Rec.Views.front().Groups, Rec.Seed);
		Out.Clouds = Said("%.6f/%.6f/%.6f/%.6f", Place.Band, Place.LowBand, Place.TargetX, Place.TargetY);
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		Show.SetSmooth(true);
		Show.SetBoxKeep(true);
		Show.SetTightBox(true);
		Show.SetBoxClose(true);
		Show.SetEscortOver(true);
		Show.SetBombRun(true);
		AirFeed::Apply(Rec.Board, Show);
		AirVapour::Trails T;
		T.Begin(Rec.Board.Cloud.Cover, AirSky::Wind);
		std::map<std::string, std::vector<Vec>> Engines;
		size_t Taken = 0;
		const double Step = 0.1;
		int N = 0, Built = 0;
		for (double Now = Rec.Views.front().Head.T; Now < Rec.Views.back().Head.T; Now += Step, ++N)
		{
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= Now + 1.0)
			{
				const AirFeed::Frame& F = Rec.Views[Taken++];
				Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			}
			Show.Advance(Now);
			Show.Effects.clear();
			Vec Mid;
			int Many = 0;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (!P.bShown || P.bFalling || P.bOnGround) continue;
				(P.bFighter ? Out.FightersUp : Out.BombersUp) += Step;
				if (!P.bFighter && P.Side == 0) { Mid = Mid + P.At; ++Many; }
				if (Rec.Board.High.Kind == AirHeights::Level::Mixed && !P.bFighter && P.Side == 0 && Show.Checked().SlotGap.count(P.Key) && Show.Groups().count(P.Group))
				{
					const AirShow::Group& G = Show.Groups().at(P.Group);
					const bool bOver = P.At.Z > G.Alt + 0.5 * G.StepUp;
					if (bOver != (P.Vapour > 0.5)) Out.Wrong += Step;
				}
				if (P.Vapour <= 0.0) continue;
				(P.bFighter ? Out.Fighters : Out.Bombers) += Step;
				Out.Lowest = std::min(Out.Lowest, P.At.Z);
				auto It = Engines.find(P.Model);
				if (It == Engines.end()) It = Engines.emplace(P.Model, AirShow::ShapeOf(P.Model, P.bFighter).Engines).first;
				T.Fly(P.Key, Show.AirNow(), P.At, P.Heading, P.Pitch, P.Bank, P.Speed, P.Span, It->second.data(), static_cast<int>(std::min<size_t>(4, It->second.size())), P.Vapour, P.bFighter, N == 0);
			}
			T.Step(Show.AirNow());
			if (!bBuild || N % 40 || !Many) continue;
			Mid = Mid * (1.0 / Many);
			const auto Begun = std::chrono::steady_clock::now();
			const int Quads = T.Build(Show.AirNow(), EyeAt(Mid + Vec(700.0, -500.0, 350.0), Mid));
			const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Begun).count();
			Out.Quads = std::max(Out.Quads, Quads);
			Out.Build += Ms;
			Out.BuildMost = std::max(Out.BuildMost, Ms);
			++Built;
		}
		Out.Build /= std::max(Built, 1);
		return Out;
	}

	void Play(const std::string& File)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(File, Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, File, "cannot be read: " + Error);
			return;
		}
		const std::string Name = File.substr(File.find_last_of('/') + 1);
		using AirHeights::Level;
		const Trailed Low = Fly(Rec, false, false), High = Fly(Rec, true, true, Level::High), Mixed = Fly(Rec, true, true, Level::Mixed), Plain = Fly(Rec, true, false, Level::Ordinary);
		const auto Of = [](double Part, double All) { return 100.0 * Part / std::max(All, 1e-9); };
		const double Share = Of(High.Bombers, High.BombersUp), Before = Of(Low.Bombers, Low.BombersUp), Some = Of(Mixed.Bombers, Mixed.BombersUp);
		AirFeed::Sky Board = Rec.Board;
		AirFeed::RaiseTo(Board, true, Level::High);
		const bool bHigh = Board.High.Is(), bBombers = bHigh && Board.PlaceKind == "bomb";
		for (const Trailed* T : { &High, &Mixed, &Plain })
		{
			Check(Low.Counts == T->Counts, Name + ": every height and count the player reads is the rules' own", "");
			Check(Low.Clouds == T->Clouds, Name + ": the clouds lie where they lay", "");
		}
		Check(Plain.Bombers + Plain.Fighters == 0.0, Name + ": as an ordinary raid nobody trails", "");
		if (bBombers)
		{
			Check(Share > 90.0 && Before < 1.0, Name + ": as a high mission its bombers trail, at the rules' height none", Said("%.0f%% of their time in the air, %.0f%% before; its fighters %.0f%%", Share, Before, Of(High.Fighters, High.FightersUp)));
			Check(Some > 10.0 && Some < 60.0 && Mixed.Wrong < 0.02 * Mixed.BombersUp, Name + ": as a mixed raid only its high squadrons trail", Said("%.0f%% of the bombers' time, %.0f%% of the fighters', %.1f%% of the bombers' time not as it should be", Some, Of(Mixed.Fighters, Mixed.FightersUp), Of(Mixed.Wrong, Mixed.BombersUp)));
		}
		else if (!bHigh) Check(High.Bombers + High.Fighters + Mixed.Bombers + Mixed.Fighters == 0.0, Name + ": no high mission, so nobody trails", "");
		AirFeed::RaiseTo(Board, true);
		std::printf("       %s: by its own number %s\n", Name.c_str(), Board.High.Kind == Level::High ? "a high mission" : Board.High.Kind == Level::Mixed ? "a mixed raid" : "an ordinary raid");
		Check(High.Quads <= AirVapour::Look().MostQuads, Name + ": the whole sky's trails in one mesh", Said("%.0f quads at the most, %.2f ms to lay on the average, %.2f at the most", High.Quads, High.Build, High.BuildMost));
	}

	size_t Count(const std::string& In, const std::string& What)
	{
		size_t N = 0;
		for (size_t At = In.find(What); At != std::string::npos; At = In.find(What, At + What.size())) ++N;
		return N;
	}

	void Source(const std::string& Root)
	{
		const std::string From = Root + "/Source/TheaterCommand";
		std::string Air, Hud, Trails, Rules, Ship, Content;
		if (!ReadText(From + "/Battle/AirBattle.cpp", Air) || !ReadText(From + "/Battle/AirBattleHud.cpp", Hud) || !ReadText(From + "/Battle/AirBattleVapour.cpp", Trails) || !ReadText(From + "/Battle/LandLive.cpp", Rules)
			|| !ReadText(From + "/Release2Ship.cpp", Ship) || !ReadText(Root + "/Tools/build_content.py", Content))
		{
			Check(false, "the scene's sources", "cannot be read under " + Root);
			return;
		}
		for (const char* Row : { "GrandTrails", "HighRaid" })
			Check(Count(Rules, std::string("{ TEXT(\"fly") + Row + "\"), TEXT(") == 1 && Count(Rules, std::string("TEXT(\"TheaterAirNo") + Row + "\"), false, TEXT(\"TheaterAir" + Row + "\") }") == 1
				&& Count(Ship, std::string("{ TEXT(\"fly") + Row + "\"), EKind::LandRule") == 1, std::string("the row fly") + Row + " stands on the Battle rules card, off there, and in the ship list", "");
		// The heights: before the first view is read, live and recorded.
		const size_t Sky = Air.find("AirFeed::ReadSky(Opened[\"sky\"], S.Board)"), Raised = Air.find("Raised(S.Board)"), View = Air.find("AirFeed::ReadView(Opened[\"view\"], S.Board, First)");
		Check(Sky < Raised && Raised < View && View != std::string::npos && Count(Air, "AirFeed::RaiseViews(S.Recording.Board, S.Recording.Views);") == 1, "the heights are set before the battle's first view is read, a recording's with it", "");
		// The trails: read as the battle opens, told after each step of the show, built beside the frame's other work, laid at its end.
		const size_t Advance = Air.find("S.Show.Advance(LastFlown(Real, S.BattleT));"), Told = Air.find("TrailsFly();"), Build = Air.find("TrailsBuild();"), Draw = Air.find("\tDraw(Real);", Build == std::string::npos ? 0 : Build), Shown = Air.find("TrailsShow();");
		Check(Count(Air, "TrailsRead();") == 1 && Advance < Told && Told < Build && Build < Draw && Draw < Shown && Shown != std::string::npos, "the scene's four calls, each once and in their order", "");
		// (and in the row flyStraightIn's own loop, which flies minutes out of sight inside one frame)
		const size_t Hidden = Hud.find("S.Show.Advance(S.BattleT);"), Laid = Hud.find("TrailsFly();", Hidden == std::string::npos ? 0 : Hidden), Flown = Hud.find("S.Cut.Flew(");
		Check(Hidden != std::string::npos && Hidden < Laid && Laid < Flown && Flown != std::string::npos, "and after each step that is flown out of sight", "");
		Check(Count(Air, "S.VapourOn == 1 && S.GrandTrailsOn != 1 && Effects") == 1, "the kit's own trails are not drawn as well", "");
		Check(Count(Trails, "S.VapourOn != 1") + Count(Trails, "S.VapourOn == 1") >= 1 && Count(Trails, "RuleNow(TEXT(\"flyGrandTrails\"))") == 1, "with its row off, or the vapour trails' own, nothing of it runs", "");
		Check(Count(Content, "(\"M_AirVapour\", ") == 1 && Count(Content, "_battle_text(\"AirVapourChip.inl\")") == 1, "the material is made from the same text as tested here", "");
	}
}

int main(int ArgCount, char** Args)
{
	if (ArgCount == 3 && std::strcmp(Args[1], "--source") == 0)
	{
		Source(Args[2]);
	}
	else if (ArgCount == 2 && std::strcmp(Args[1], "--laws") == 0)
	{
		Lines();
		Sheet();
		Chip();
		Heights();
	}
	else if (ArgCount > 1)
	{
		for (int K = 1; K < ArgCount; ++K) Play(Args[K]);
	}
	else
	{
		std::printf("usage: air_vapour_test --laws | <recording.json> ... | --source <the project's folder>\n");
		return 2;
	}
	std::printf("%s\n", Failed ? "FAILED" : "all pass");
	return Failed ? 1 : 0;
}
