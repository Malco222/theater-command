// A film maker for the land battles in the cloud: replays a recorded fight with the game's own code (the men, the
// vehicles, the rounds, the effects kit) and paints it frame by frame with the field painter's own arithmetic, along a
// camera path of one's own. No engine, no graphics chip. See run.sh for how to use it.

#include "../land_field/land_field_picture.cpp"

#include "Battle/LandCarpet.h"
#include "Battle/LandCrater.h"
#include "Battle/LandGrass.h"
#include "Battle/LandMenCrouch.h"
#include "Battle/LandMenTrench.h"
#include "Battle/LandScape.h"

#include <array>
#include <memory>
#include <set>
#include <tuple>
#include <unordered_map>

#include "film_base.h"
#include "film_cards.h"
#include "film_raster.h"
#include "film_units.h"
#include "film_fight.h"
#include "film_paint.h"

namespace
{
	using namespace LandFilm;

	bool SavePicture(const std::string& Path, int W, int H, const std::vector<uint8_t>& Rgb)
	{
		const std::string Ppm = Path + ".ppm";
		FILE* F = std::fopen(Ppm.c_str(), "wb");
		if (!F) return false;
		std::fprintf(F, "P6\n%d %d\n255\n", W, H);
		std::fwrite(Rgb.data(), 1, Rgb.size(), F);
		std::fclose(F);
		const bool bOk = std::system(("convert '" + Ppm + "' -quality 94 '" + Path + "' && rm -f '" + Ppm + "'").c_str()) == 0;
		if (!bOk) std::fprintf(stderr, "land film: could not write %s\n", Path.c_str());
		return bOk;
	}

	/** The shutter's moments each look a part of a pixel aside, so that together they smooth the edges too. */
	double Jit(int Part, int Way, int Of)
	{
		double At = 0.0, By = 1.0;
		const int Base = Way == 0 ? 2 : 3;
		for (int K = Part + 1; K > 0; K /= Base) At += (By /= Base) * (K % Base);
		return Of > 1 ? At - 0.5 : 0.0;
	}

	/** On from A toward C (or, where there is no next, on as it came from Before). */
	Shot Between(const Shot& A, const Shot& C, const Shot& Before, double On)
	{
		Shot Out = A;
		const auto Go = [&](double Shot::* Is) { Out.*Is = A.*Is + On * (C.*Is - A.*Is + A.*Is - Before.*Is); };
		Go(&Shot::T);
		Go(&Shot::Fov);
		Go(&Shot::Roll);
		Go(&Shot::Haze);
		for (int K = 0; K < 3; ++K)
		{
			Out.Eye[K] = A.Eye[K] + On * (C.Eye[K] - A.Eye[K] + A.Eye[K] - Before.Eye[K]);
			Out.Look[K] = A.Look[K] + On * (C.Look[K] - A.Look[K] + A.Look[K] - Before.Look[K]);
		}
		return Out;
	}

	int Usage()
	{
		std::fprintf(stderr,
			"land_film <recording.json> <shots.txt> [options]\n"
			"  --out film.mp4        the film (H.264); or --frames <folder>: a JPEG a frame\n"
			"  --still N[,N..]       only these frames (from 0), as pictures: --out names them (<out>-N.jpg)\n"
			"  --from N --to N       only these frames of the shot file\n"
			"  --every N             every Nth frame only\n"
			"  --size WxH            the picture, pixels (1280x544)\n"
			"  --samples N           spots across a pixel (2: four a pixel)\n"
			"  --blur N              motion blur: N moments of an open shutter laid over each other (1; 4 with --samples 1 costs\n"
			"                        about two plain frames);  --shutter X: open for this part of a frame's time (0.5)\n"
			"  --each                the ground worked out at every spot of a pixel, not once (slower, a little crisper)\n"
			"  --fps N               the film's frames a second (24)\n"
			"  --crf N               its quality, less is better (14)\n"
			"  --warm S              the last seconds of battle before the first frame are played finely (20)\n"
			"  --quick               one spot a pixel, coarse shadows, no near dark: for looking at a camera path\n"
			"  --no effects,cards,dark,spread   leave one out;  --grain X (0.25)   --haze X (1)\n"
			"  --clear M  --room M   no corn stalks (6), no small growth at all (0.9) within so many metres of the lens\n"
			"  --wind X              the wind in the grass and the trees, times the game's (1)\n"
			"  --sunlit X,Y          this place lies in the sun between the clouds' shadows (else as the game opens: the field's middle)\n"
			"  --where               print where everybody is at the asked frames, paint nothing\n"
			"  --what                print the fight's time table (its events, each vehicle's end), paint nothing\n");
		return 2;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3) return Usage();
	const std::string RecPath = Argv[1], ShotPath = Argv[2];
	Look Is;
	std::string Out, Frames;
	std::vector<int> Stills;
	int From = 0, To = 1 << 30, Every = 1, Crf = 14;
	double Fps = 24.0, Warm = 20.0, HazeBy = 1.0;
	int Blur = 1;
	double Shutter = 0.5;
	bool bQuick = false, bWhere = false, bWhat = false;
	for (int K = 3; K < Argc; ++K)
	{
		const std::string A = Argv[K];
		const auto Next = [&]() { return std::string(K + 1 < Argc ? Argv[++K] : ""); };
		if (A == "--out") Out = Next();
		else if (A == "--frames") Frames = Next();
		else if (A == "--still")
		{
			std::istringstream In(Next());
			std::string One;
			while (std::getline(In, One, ',')) Stills.push_back(std::atoi(One.c_str()));
		}
		else if (A == "--from") From = std::atoi(Next().c_str());
		else if (A == "--to") To = std::atoi(Next().c_str());
		else if (A == "--every") Every = std::max(1, std::atoi(Next().c_str()));
		else if (A == "--size")
		{
			const std::string S = Next();
			if (std::sscanf(S.c_str(), "%dx%d", &Is.Wide, &Is.High) != 2) return Usage();
		}
		else if (A == "--samples") Is.S = std::clamp(std::atoi(Next().c_str()), 1, 4);
		else if (A == "--fps") Fps = std::atof(Next().c_str());
		else if (A == "--crf") Crf = std::atoi(Next().c_str());
		else if (A == "--warm") Warm = std::atof(Next().c_str());
		else if (A == "--grain") Is.Grain = std::atof(Next().c_str());
		else if (A == "--clear") Is.Clear = std::atof(Next().c_str());
		else if (A == "--room") Is.Room = std::atof(Next().c_str());
		else if (A == "--blur") Blur = std::clamp(std::atoi(Next().c_str()), 1, 16);
		else if (A == "--shutter") Shutter = std::atof(Next().c_str());
		else if (A == "--each") Is.bEach = true;
		else if (A == "--wind") Is.Sway = std::atof(Next().c_str());
		else if (A == "--sunlit")
		{
			const std::string S = Next();
			if (std::sscanf(S.c_str(), "%lf,%lf", &Is.Sunlit[0], &Is.Sunlit[1]) != 2) return Usage();
		}
		else if (A == "--haze") HazeBy = std::atof(Next().c_str());
		else if (A == "--quick") bQuick = true;
		else if (A == "--where") bWhere = true;
		else if (A == "--what") bWhat = true;
		else if (A == "--no")
		{
			const std::string W = "," + Next() + ",";
			Is.bEffects = W.find(",effects,") == std::string::npos;
			Is.bCards = W.find(",cards,") == std::string::npos;
			Is.bNearDark = W.find(",dark,") == std::string::npos;
			Is.bSpread = W.find(",spread,") == std::string::npos;
		}
		else return Usage();
	}
	if (bQuick)
	{
		Is.S = 1;
		Is.bNearDark = false;
	}
	std::setvbuf(stdout, nullptr, _IOLBF, 0);

	const char* Root = std::getenv("LAND_FILM_ROOT"); // (unreal/TheaterCommand)
	if (!Root)
	{
		std::fprintf(stderr, "land film: LAND_FILM_ROOT is not set; start it through run.sh\n");
		return 2;
	}
	static Fight B; // (big, and its places are held by its own hooks)
	B.Content = std::string(Root) + "/Content";
	B.Tools = std::string(Root) + "/Tools";
	B.Repo = std::filesystem::path(Root).parent_path().parent_path().string();
	std::string Why;
	const auto Began = Clock::now();
	if (!B.Load(RecPath, Why))
	{
		std::fprintf(stderr, "land film: %s\n", Why.c_str());
		return 1;
	}
	if (bWhat)
	{
		std::vector<std::pair<double, std::string>> Told;
		char Line[256];
		for (const LandFeed::Event& E : B.Rec.Events)
		{
			std::snprintf(Line, sizeof(Line), "%-10s %s (%.0f %.0f)", E.What.c_str(), E.Text.c_str(), E.X, E.Y);
			Told.emplace_back(E.T, Line);
		}
		// (as the game does: a tank whose army and model have no commander's figure goes with her lid down, LandBattle.cpp ShutEmptyLids)
		for (LandKit::Vehicle& Vh : B.Kit.Vehicles())
		{
			const std::string& Is = Vh.Look().Name;
			Vh.bShutLid = !((Vh.Nation == "USA" || Vh.Nation == "GER") && (Is.find("Sherman") != std::string::npos || Is.find("Panzer") != std::string::npos || Is.find("Tiger") != std::string::npos));
		}
		for (LandKit::Vehicle& Vh : B.Kit.Vehicles())
			if (Vh.Died >= 0.0)
			{
				Vh.Update(Vh.Died, nullptr);
				std::snprintf(Line, sizeof(Line), "%-10s %s %s at %.0f %.0f: %s%s", "lost", Vh.Nation.c_str(), Vh.Look().Name.c_str(), Vh.Root.At.X, Vh.Root.At.Y, Vh.FateKey.c_str(), Vh.BurnFrom >= 0.0 ? ", burns" : "");
				Told.emplace_back(Vh.Died, Line);
			}
		std::stable_sort(Told.begin(), Told.end(), [](const auto& A, const auto& C) { return A.first < C.first; });
		for (const auto& [T, Is] : Told) std::printf("T %6.1f  %s\n", T, Is.c_str());
		return 0;
	}
	Shots Path;
	if (!Path.Read(ShotPath, static_cast<double>(Is.Wide) / Is.High, [](double X, double Y) { return B.G->HeightAt(X, Y); }, Why))
	{
		std::fprintf(stderr, "land film: %s\n", Why.c_str());
		return 1;
	}
	if (!Stills.empty())
	{
		std::sort(Stills.begin(), Stills.end());
		for (int& S : Stills) S = std::clamp(S, 0, static_cast<int>(Path.Frames.size()) - 1);
		From = Stills.front();
		To = Stills.back();
	}
	To = std::min(To, static_cast<int>(Path.Frames.size()) - 1);
	From = std::clamp(From, 0, To);
	Painter Ps(B, Is, B.Tools);
	if (bQuick) Ps.Suns.Side = 2048;
	std::printf("loaded in %.1f s; %zu frames in the shot file, painting %d to %d, %dx%d, %dx%d spots a pixel\n", Since(Began), Path.Frames.size(), From, To, Is.Wide, Is.High, Is.S, Is.S);

	const auto Wanted = [&](int N) { return Stills.empty() ? (N - From) % Every == 0 : std::binary_search(Stills.begin(), Stills.end(), N); };
	// ---- the fight before the first frame, played without painting
	{
		const auto T0 = Clock::now();
		const View V = Ps.ViewOf(Path.Frames[static_cast<size_t>(From)]);
		const double Start = Path.Frames[static_cast<size_t>(From)].T;
		int Steps = 0;
		for (double T = 0.0; T < Start - 1e-9; ++Steps)
		{
			const double Dt = T < Start - Warm - 25.0 ? 0.25 : T < Start - Warm ? 0.1 : 1.0 / 24.0;
			T = std::min(Start, T + Dt);
			if (T >= Start) break;
			B.Step(T, V, Is.Wide);
		}
		std::printf("played to %.2f in %d steps, %.1f s: %zu bursts of fire, %zu shells, %d holes, %d pieces in the air\n", Start, Steps, Since(T0), B.Shot, B.Shells, B.Holes->Holes.Count(), B.Puffs);
	}
	FILE* Film = nullptr;
	if (Stills.empty() && !Out.empty() && !bWhere)
	{
		char Cmd[1024];
		std::snprintf(Cmd, sizeof(Cmd), "ffmpeg -y -loglevel error -f rawvideo -pix_fmt rgb24 -s %dx%d -r %g -i - -vf scale=out_color_matrix=bt709:out_range=tv -c:v libx264 -preset medium -crf %d -pix_fmt yuv420p -colorspace bt709 -color_primaries bt709 -color_trc bt709 -movflags +faststart '%s'",
			Is.Wide, Is.High, Fps / Every, Crf, Out.c_str());
		Film = popen(Cmd, "w");
	}
	if (!Frames.empty())
	{
		std::error_code None;
		std::filesystem::create_directories(Frames, None);
	}
	std::vector<uint8_t> Rgb;
	double Painted = 0.0;
	int Count = 0;
	for (int N = From; N <= To; ++N)
	{
		const Shot& S = Path.Frames[static_cast<size_t>(N)];
		const View V = Ps.ViewOf(S, Blur > 1 ? Jit(0, 0, Blur) : 0.0, Blur > 1 ? Jit(0, 1, Blur) : 0.0);
		const auto T0 = Clock::now();
		// (a leap in the time, at a cut: played through)
		while (B.Now >= 0.0 && S.T - B.Now > 1.0 / 12.0) B.Step(B.Now + std::min(1.0 / 24.0, S.T - B.Now), V, Is.Wide);
		B.Step(S.T, V, Is.Wide);
		double Stepped = Since(T0);
		if (!Wanted(N)) continue;
		if (bWhere)
		{
			std::printf("frame %d, T %.2f\n", N, S.T);
			for (const LandKit::Vehicle& Vh : B.Kit.Vehicles())
				if (Vh.Fade >= 0.5) std::printf("  %-22s %-4s at %6.0f %6.0f heading %4.0f %s%s\n", Vh.Look().Name.c_str(), Vh.Nation.c_str(), Vh.Root.At.X, Vh.Root.At.Y, std::fmod(Vh.Heading * 57.29578 + 720.0, 360.0), Vh.bMoving ? "moving" : "still", Vh.bDead ? ", dead" : "");
			for (size_t Bl = 0; Bl < B.Rec.Blocks.size(); ++Bl)
			{
				double X = 0.0, Y = 0.0, X0 = 1e9, X1 = -1e9, Y0 = 1e9, Y1 = -1e9;
				int Up = 0, Down = 0;
				for (size_t Tr = 0; Tr < B.Rec.Tracks.size(); ++Tr)
				{
					const LandFeed::Track& Who = B.Rec.Tracks[Tr];
					if (Who.Block != B.Rec.Blocks[Bl].Id || B.ManOf[Tr] < 0 || !B.Men->Visible(B.ManOf[Tr])) continue;
					if (Who.Fell >= 0.0 && Who.Fell <= S.T)
					{
						++Down;
						continue;
					}
					const LandMen::Xform& W = B.Men->WorldFrame(B.ManOf[Tr]);
					X += W.T[0];
					Y += W.T[1];
					X0 = std::min(X0, static_cast<double>(W.T[0]));
					X1 = std::max(X1, static_cast<double>(W.T[0]));
					Y0 = std::min(Y0, static_cast<double>(W.T[1]));
					Y1 = std::max(Y1, static_cast<double>(W.T[1]));
					++Up;
				}
				if (Up + Down) std::printf("  %-22s %-4s %3d men up, %d down; about %.0f %.0f (x %.0f to %.0f, y %.0f to %.0f)\n", B.Rec.Blocks[Bl].Short.c_str(), B.Rec.Blocks[Bl].Nat.c_str(), Up, Down, X / std::max(1, Up), Y / std::max(1, Up), X0, X1, Y0, Y1);
			}
			continue;
		}
		Ps.Paint(V, { S.Look[0], S.Look[1], S.Look[2] }, N, (N - From) / Fps, S.Haze * HazeBy, 0, Blur);
		if (Blur > 1)
		{
			// (the shutter's other moments, on the way to the next frame, or on from the one before at a cut and at the end)
			const bool bOn = N + 1 < static_cast<int>(Path.Frames.size()) && !Path.IsCut(N + 1);
			const Shot& To_ = bOn ? Path.Frames[static_cast<size_t>(N) + 1] : S;
			const Shot& Fr = !bOn && N > 0 && !Path.IsCut(N) ? Path.Frames[static_cast<size_t>(N) - 1] : S;
			for (int Part = 1; Part < Blur; ++Part)
			{
				const double On = Shutter * Part / Blur;
				const Shot Mid = Between(S, bOn ? To_ : S, bOn ? S : Fr, On);
				const View Vm = Ps.ViewOf(Mid, Jit(Part, 0, Blur), Jit(Part, 1, Blur));
				const auto T1 = Clock::now();
				B.Step(Mid.T, Vm, Is.Wide);
				Stepped += Since(T1);
				Ps.Paint(Vm, { Mid.Look[0], Mid.Look[1], Mid.Look[2] }, N, (N - From + On) / Fps, Mid.Haze * HazeBy, Part, Blur);
			}
		}
		Ps.Finish(N, Rgb);
		const Times& Tk = Ps.Took;
		Painted += Stepped + Tk.All;
		++Count;
		std::printf("frame %d T %.2f: %.2f s (fight %.2f, sun %.2f%s, field %.2f, men and vehicles %.2f, dark %.2f, light %.2f, air %.2f, tone %.2f); %.1fM + %.2fM faces, %zu bodies, %zu pieces, %zu cards\n", N, S.T, Stepped + Tk.All, Stepped, Tk.Suns,
			Ps.Suns.Relaid ? " laid anew" : "", Tk.Field, Tk.Units, Tk.Dark, Tk.Light, Tk.Effects, Tk.Tone, static_cast<double>(Tk.FieldTris) / 1e6, static_cast<double>(Tk.UnitTris) / 1e6, Tk.Things, Tk.Puffs, Tk.Cards);
		if (!Stills.empty())
		{
			const std::string Base = Out.empty() ? OutDir() + "/still" : std::filesystem::path(Out).replace_extension("").string();
			SavePicture(Base + "-" + std::to_string(N) + ".jpg", Is.Wide, Is.High, Rgb);
		}
		if (!Frames.empty())
		{
			char Name[32];
			std::snprintf(Name, sizeof(Name), "/%05d.jpg", N);
			SavePicture(Frames + Name, Is.Wide, Is.High, Rgb);
		}
		if (Film) std::fwrite(Rgb.data(), 1, Rgb.size(), Film);
	}
	if (Film && pclose(Film) != 0)
	{
		std::fprintf(stderr, "land film: ffmpeg failed\n");
		return 1;
	}
	if (Count) std::printf("%d frames, %.2f s each; %.0f s in all\n", Count, Painted / Count, Since(Began));
	return 0;
}
