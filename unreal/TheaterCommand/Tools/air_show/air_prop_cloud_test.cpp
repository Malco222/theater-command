// Running airscrews seen over bright cloud (the Battle rules card's row flyPropOverCloud; pass 3 of Brian's air fixes,
// 15 December 2026: his Mac's stills, the close film disc of flyPropFilm not seen at all over a white cloud deck at
// strength 1.0 and 1.4, faintly there over blue sky and the sea; Battle/AirLooks.h). Usage:
//   air_prop_cloud_test <Source/TheaterCommand> [picture folder]
// The scene's chain, as the cloud test's own painter now draws it (ScreenOf): an airscrew's ink (M_Highlight, see-through,
// unlit) lays its colour over what is behind it in the scene's light, before anything else is done to the picture; then
// the engine's bloom adds a blurred share of the picture back (UE 5 defaults: intensity 0.675 times its six tints, 0.54
// of the light round about, every one of its blurs wider than a disc's ring, so none of it is darkened by the disc); then
// the battle's grade (Campaign/CampaignBattleLook.cpp BattleLook::Grade: exposure fixed, contrast 1.42 about 0.18) and
// the engine's filmic tone curve (TonemapCommon.ush FilmToneMap, UE 5 defaults: slope 0.88, toe 0.55, shoulder 0.26,
// black clip 0, white clip 0.04), then sRGB. Each background is a level measured in Brian's stills, worked back through
// the same chain to the scene's light. Four corners, since the Mac's true bloom and grade are not measured here: the
// grade's contrast 1.00 or 1.42, the bloom 0 or 0.54. The checks hold in all four, or in the corner named.
// Checks:
//   C1 Why the painter and the Mac disagree: the film disc's ring that the nacelle leaves seen from behind (0.38 to 0.93
//      of the radius), over the deck, the painter of air_prop_film_test (the screen's level taken as the scene's light,
//      a plain 2.2 gamma) against the chain, against Brian's stills (the dead-engine shot at strength 1.0 and 1.4,
//      measured here: the ring about engine 1's hub against the deck round it). The screen's levels for each unit of
//      the scene's log light at the deck, the chain against the painter: the shoulder.
//   C2 The disc with the row on (AirLooks::MakeCloudDisc): the film disc's points, triangles and tips' paint, point for
//      point; the veil in the blades' own grey; CloudShare's law; and with the row off the film disc and the far blur
//      disc to the byte as before (their bytes pinned).
//   C3 Seen over the deck: the ring the nacelle leaves, at strength 1, in every corner.
//   C4 Never a dark plate: in the corners that show a disc darkest, over the deck, blue sky and the sea; the tips' ring
//      over dark ground no glaring hoop.
//   C5 No edge anywhere, and the sweeps seen to turn over the deck at the Mac's 40 frames a second.
//   C6 The far copies' faint disc (AirLooks::MakeCloudBlurDisc) the same.
//   C7 The game's side read from its source: the row, shipped ON, read once with its development word, the near and
//      far discs behind it, and with it off every line of before still there.
// With a picture folder: cloud-veil-*.ppm, the B-17's disc square on behind a nacelle over the deck, blue sky and the sea,
// before and after, through the chain (Tools/air_show/air_prop_cloud_pictures.py makes the sheet).
#include "Battle/AirLooks.h"
#include "Battle/AirScrew.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Bad = 0;
	const double Pi = 3.14159265358979323846;

	void Check(bool bOk, const std::string& What, const std::string& Got = "")
	{
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Got.empty() ? "" : ": ", Got.c_str());
		if (!bOk) ++Bad;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Buf;
		Buf << In.rdbuf();
		Out = Buf.str();
		return true;
	}

	int Count(const std::string& Text, const std::string& What)
	{
		int N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + 1)) ++N;
		return N;
	}

	std::string Fmt(const char* F, double A, double B = 0.0, double C = 0.0, double D = 0.0, double E = 0.0, double G = 0.0)
	{
		char Buf[320];
		std::snprintf(Buf, sizeof Buf, F, A, B, C, D, E, G);
		return Buf;
	}

	// ---- the scene's chain ----------------------------------------------------------------------------------------

	struct Chain
	{
		const char* Name;
		double Contrast; // the battle's grade (BattleLook::Grade's ColorContrast)
		double Bloom;    // the share of the light round about that the bloom adds back
	};
	const Chain Corners[4] = { { "grade 1.00, no bloom", 1.0, 0.0 }, { "grade 1.42, no bloom", 1.42, 0.0 }, { "grade 1.00, bloom 0.54", 1.0, 0.54 }, { "grade 1.42, bloom 0.54", 1.42, 0.54 } };

	/** UE 5's filmic tone curve (TonemapCommon.ush FilmToneMap) on one channel, the engine's defaults. */
	double Filmic(double X)
	{
		const double Slope = 0.88, Toe = 0.55, Shoulder = 0.26, Black = 0.0, White = 0.04;
		const double ToeScale = 1.0 + Black - Toe, ShoulderScale = 1.0 + White - Shoulder;
		const double Bt = (0.18 + Black) / ToeScale - 1.0;
		const double ToeMatch = std::log10(0.18) - 0.5 * std::log((1.0 + Bt) / (1.0 - Bt)) * (ToeScale / Slope);
		const double StraightMatch = (1.0 - Toe) / Slope - ToeMatch;
		const double ShoulderMatch = Shoulder / Slope - StraightMatch;
		const double L = std::log10(std::max(X, 1e-10));
		const double Straight = Slope * (L + StraightMatch);
		double ToeC = -Black + (2.0 * ToeScale) / (1.0 + std::exp((-2.0 * Slope / ToeScale) * (L - ToeMatch)));
		double ShoulderC = (1.0 + White) - (2.0 * ShoulderScale) / (1.0 + std::exp((2.0 * Slope / ShoulderScale) * (L - ShoulderMatch)));
		ToeC = L < ToeMatch ? ToeC : Straight;
		ShoulderC = L > ShoulderMatch ? ShoulderC : Straight;
		double T = std::clamp((L - ToeMatch) / (ShoulderMatch - ToeMatch), 0.0, 1.0);
		T = ShoulderMatch < ToeMatch ? 1.0 - T : T;
		T = (3.0 - 2.0 * T) * T * T;
		return std::max(0.0, ToeC + (ShoulderC - ToeC) * T);
	}

	double Srgb(double V)
	{
		V = std::clamp(V, 0.0, 1.0);
		return 255.0 * (V <= 0.0031308 ? 12.92 * V : 1.055 * std::pow(V, 1.0 / 2.4) - 0.055);
	}

	/** The screen's level (0 to 255) for the light L where the picture is (bloom included), through the grade and curve. */
	double ScreenOf(double L, const Chain& C) { return Srgb(Filmic(0.18 * std::pow(std::max(L, 0.0) / 0.18, C.Contrast))); }

	/** The light where the picture shows Level (bloom included), worked back through the chain. */
	double LightOf(double Level, const Chain& C)
	{
		double Lo = 1e-5, Hi = 200.0;
		for (int K = 0; K < 200; ++K)
		{
			const double Mid = std::sqrt(Lo * Hi);
			(ScreenOf(Mid, C) < Level ? Lo : Hi) = Mid;
		}
		return std::sqrt(Lo * Hi);
	}

	/** What the screen shows where a see-through ink of colour Ink (as light) and share A lies over a background that
	 * shows Level: the scene's own light behind it taken down by A and given Ink A, the bloom's share added unchanged. */
	double Over(double Level, double A, double Ink, const Chain& C)
	{
		const double Here = LightOf(Level, C);
		const double Own = Here / (1.0 + C.Bloom);
		return ScreenOf(Own * (1.0 - A) + Ink * A + C.Bloom * Own, C);
	}

	/** The painter of air_prop_film_test: the screen's level taken as the scene's light, a plain 2.2 gamma. */
	double Painted(double Level, double A, double Ink)
	{
		const double Behind = std::pow(Level / 255.0, 2.2);
		return 255.0 * std::pow(std::clamp(Behind * (1.0 - A) + Ink * A, 0.0, 1.0), 1.0 / 2.2);
	}

	/** A background as Brian's stills show it (sRGB). */
	struct Ground
	{
		const char* Name;
		double Rgb[3];
	};
	// (the deck round the dead-engine shot's engine 1, 45 to 80 pixels out: 218; the sunlit tops of the deck in the
	// Mustang's chase view: 232; the bomb run's blue sky; Midway's sea; the dark fields under the Mustang's ring)
	const Ground Deck = { "the cloud deck", { 216.0, 218.0, 221.0 } };
	const Ground Tops = { "the deck's sunlit tops", { 230.0, 232.0, 235.0 } };
	const Ground BlueSky = { "blue sky", { 104.0, 142.0, 196.0 } };
	const Ground Sea = { "the sea", { 46.0, 70.0, 82.0 } };
	const Ground Fields = { "dark fields", { 125.0, 137.0, 153.0 } };

	/** The grey level (the mean of the three) the chain shows where a disc point (colour bytes as light, alpha) lies. */
	double GreyOver(const Ground& G, double A, const unsigned char* Rgb, const Chain& C)
	{
		double Sum = 0.0;
		for (int K = 0; K < 3; ++K) Sum += Over(G.Rgb[K], A, Rgb[K] / 255.0, C);
		return Sum / 3.0;
	}
	double GreyOf(const Ground& G) { return (G.Rgb[0] + G.Rgb[1] + G.Rgb[2]) / 3.0; }
	double GreyPainted(const Ground& G, double A, const unsigned char* Rgb)
	{
		double Sum = 0.0;
		for (int K = 0; K < 3; ++K) Sum += Painted(G.Rgb[K], A, Rgb[K] / 255.0);
		return Sum / 3.0;
	}

	// ---- a disc's rings --------------------------------------------------------------------------------------------

	const int BodyCount = static_cast<int>(sizeof(AirLooks::FilmRings) / sizeof(AirLooks::FilmRings[0]));
	const int TipCount = static_cast<int>(sizeof(AirLooks::FilmTipRings) / sizeof(AirLooks::FilmTipRings[0]));
	double RingR(int Ring) { return Ring < BodyCount ? AirLooks::FilmRings[Ring] : AirLooks::FilmTipRings[Ring - BodyCount]; }

	/** The mean level moved off the background over the rings From to To (their radii, the tips' rings counted where
	 * they fall), every point round each ring, through the chain (or the painter, C null). */
	double RingsMoved(const AirScrew::DiscMade& D, const Ground& G, double From, double To, const Chain* C)
	{
		double Sum = 0.0;
		int N = 0;
		for (int Ring = 0; Ring < BodyCount + TipCount; ++Ring)
		{
			const double R = RingR(Ring);
			if (R < From - 1e-9 || R > To + 1e-9) continue;
			for (int K = 0; K < AirLooks::FilmRound; ++K)
			{
				const size_t I = static_cast<size_t>(Ring * AirLooks::FilmRound + K);
				const unsigned char Rgb[3] = { D.Red[I], D.Green[I], D.Blue[I] };
				const double A = D.Alpha[I] / 255.0;
				Sum += GreyOf(G) - (C ? GreyOver(G, A, Rgb, *C) : GreyPainted(G, A, Rgb));
				++N;
			}
		}
		return N > 0 ? Sum / N : 0.0;
	}

	/** The darkest level any point of the disc from the radius From out shows over G through C. */
	double Darkest(const AirScrew::DiscMade& D, const Ground& G, const Chain& C, double From = 0.0)
	{
		double Least = 1e9;
		for (size_t I = 0; I < D.Alpha.size(); ++I)
		{
			if (RingR(static_cast<int>(I) / AirLooks::FilmRound) < From - 1e-9) continue;
			const unsigned char Rgb[3] = { D.Red[I], D.Green[I], D.Blue[I] };
			Least = std::min(Least, GreyOver(G, D.Alpha[I] / 255.0, Rgb, C));
		}
		return Least;
	}

	std::string HexOf(uint64_t V)
	{
		char Buf[32];
		std::snprintf(Buf, sizeof Buf, "%016llx", static_cast<unsigned long long>(V));
		return Buf;
	}

	uint64_t Hash(const AirScrew::DiscMade& D)
	{
		uint64_t H = 1469598103934665603ull;
		auto Mix = [&H](uint64_t V) { H = (H ^ V) * 1099511628211ull; };
		for (const AirScrew::Vec3& P : D.Points)
			for (double V : { P.X, P.Y, P.Z }) Mix(static_cast<uint64_t>(std::llround(V * 1e6)));
		for (int T : D.Triangles) Mix(static_cast<uint64_t>(T));
		for (const std::vector<unsigned char>* Bytes : { &D.Red, &D.Green, &D.Blue, &D.Alpha })
			for (unsigned char B : *Bytes) Mix(B);
		Mix(D.Front);
		return H;
	}

	// ---- pictures: the disc square on, a nacelle in front of its middle ------------------------------------------

	/** The disc's colour and share at (R, Angle) as the graphics chip spreads them between its points (between two
	 * rings and two points round them). */
	void Sample(const AirScrew::DiscMade& D, double R, double Angle, double Rgb[3], double& A)
	{
		A = 0.0;
		Rgb[0] = Rgb[1] = Rgb[2] = 0.0;
		const int Rings = BodyCount + TipCount;
		int Lo = -1;
		for (int Ring = 0; Ring + 1 < Rings; ++Ring)
			if (R >= RingR(Ring) && R <= RingR(Ring + 1) && !(Ring == BodyCount - 1)) { Lo = Ring; break; }
		if (Lo < 0) return;
		const double T = (R - RingR(Lo)) / std::max(1e-9, RingR(Lo + 1) - RingR(Lo));
		double Turn = Angle / (2.0 * Pi) * AirLooks::FilmRound;
		Turn -= std::floor(Turn / AirLooks::FilmRound) * AirLooks::FilmRound;
		const int K0 = static_cast<int>(std::floor(Turn)) % AirLooks::FilmRound, K1 = (K0 + 1) % AirLooks::FilmRound;
		const double U = Turn - std::floor(Turn);
		for (int Side = 0; Side < 2; ++Side)
			for (int Round = 0; Round < 2; ++Round)
			{
				const size_t I = static_cast<size_t>((Lo + Side) * AirLooks::FilmRound + (Round ? K1 : K0));
				const double W = (Side ? T : 1.0 - T) * (Round ? U : 1.0 - U);
				Rgb[0] += W * D.Red[I] / 255.0;
				Rgb[1] += W * D.Green[I] / 255.0;
				Rgb[2] += W * D.Blue[I] / 255.0;
				A += W * D.Alpha[I] / 255.0;
			}
	}

	void Picture(const std::string& Path, const AirScrew::DiscMade& D, const Ground& G, const Chain& C, double Turn)
	{
		const int Side = 220;
		const double Radius = 100.0, Nacelle = 0.38;
		std::ofstream Out(Path, std::ios::binary);
		Out << "P6\n" << Side << " " << Side << "\n255\n";
		double Behind[3];
		for (int K = 0; K < 3; ++K) Behind[K] = LightOf(G.Rgb[K], C) / (1.0 + C.Bloom);
		for (int Y = 0; Y < Side; ++Y)
			for (int X = 0; X < Side; ++X)
			{
				const double Dx = (X + 0.5 - Side / 2.0) / Radius, Dy = (Side / 2.0 - Y - 0.5) / Radius;
				const double R = std::sqrt(Dx * Dx + Dy * Dy);
				// (a little of the deck's own grain, so that a faint ring is judged against what the eye judges it on)
				const double Grain = G.Rgb[1] > 200.0 ? 1.0 + 0.03 * std::sin(X * 0.21 + 1.3 * std::sin(Y * 0.13)) * std::cos(Y * 0.17 + 0.7 * std::sin(X * 0.09)) : 1.0;
				for (int K = 0; K < 3; ++K)
				{
					double Level;
					if (R < Nacelle)
					{
						Level = 74.0 + 6.0 * K; // (the nacelle's olive, as near as it matters)
					}
					else
					{
						double Rgb[3], A;
						Sample(D, R, std::atan2(Dx, Dy) - Turn, Rgb, A);
						const double Own = Behind[K] * Grain;
						Level = ScreenOf(Own * (1.0 - A) + Rgb[K] * A + C.Bloom * Own, C);
					}
					Out.put(static_cast<char>(static_cast<unsigned char>(std::lround(std::clamp(Level, 0.0, 255.0)))));
				}
			}
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::fprintf(stderr, "usage: air_prop_cloud_test <Source/TheaterCommand> [picture folder]\n");
		return 2;
	}
	const std::string Source = Argv[1];
	const std::string Shots = Argc > 2 ? Argv[2] : "";
	const double Radius = 1.76; // (the B-17's Hamilton Standard airscrew, 11 ft 7 in across)
	const unsigned char Yellow[3] = { 0xC9, 0xA0, 0x30 }; // (the finer B-17's blade_tip paint)
	// (AIR_PROP_CLOUD_LAW=gain,most,floor,tipgain checks another law, as -TheaterAirPropCloud= draws it on the Mac: so a
	// figure tuned there can be checked here before it is shipped)
	AirLooks::CloudLaw Law = AirLooks::CloudLawShipped();
	if (const char* Asked = std::getenv("AIR_PROP_CLOUD_LAW"))
	{
		double Parts[4] = { Law.Gain, Law.Most, static_cast<double>(Law.Floor), Law.TipGain };
		std::stringstream In(Asked);
		std::string Part;
		for (int K = 0; K < 4 && std::getline(In, Part, ','); ++K)
			if (!Part.empty()) Parts[K] = std::atof(Part.c_str());
		Law.Gain = Parts[0];
		Law.Most = Parts[1];
		Law.Floor = static_cast<unsigned char>(std::clamp(std::lround(Parts[2]), 0l, 255l));
		Law.TipGain = Parts[3];
		std::printf("the law asked: gain %.2f, most %.2f, floor %d, tips' gain %.2f\n", Law.Gain, Law.Most, Law.Floor, Law.TipGain);
	}
	const AirScrew::DiscMade Film10 = AirLooks::MakeFilmDisc(Radius, 3, Yellow, 1.0), Film14 = AirLooks::MakeFilmDisc(Radius, 3, Yellow, 1.4);
	const AirScrew::DiscMade Cloud10 = AirLooks::MakeCloudDisc(Radius, 3, Yellow, 1.0, Law);
	// (the ring the nacelle leaves seen from behind, as in the dead-engine shot: her cowling is some 0.7 m of the 1.76)
	const double SeenFrom = 0.38, SeenTo = 0.93;
	// (Brian's stills, measured: the dead-engine shot's ring 24 to 42 pixels about engine 1's hub, over its top half,
	// against the deck 45 to 80 pixels out; at strength 1.0 (bremen) 1.1 darker, at 1.4 (bremen-film14) 3.8)
	const double Mac10 = 1.1, Mac14 = 3.8;
	const Chain& Mild = Corners[1];  // (the corner that shows a disc darkest: the most contrast, no bloom)
	const Chain& Hard = Corners[2];  // (the corner that shows it faintest)

	// ---- C1 ----
	std::printf("C1 why the painter and the Mac disagree over the deck\n");
	{
		const double Paint10 = RingsMoved(Film10, Deck, SeenFrom, SeenTo, nullptr), Paint14 = RingsMoved(Film14, Deck, SeenFrom, SeenTo, nullptr);
		Check(Paint10 >= 8.0, "the painter of air_prop_film_test (the screen's level as the scene's light) puts the film disc's ring, seen from behind, clearly over the deck",
			Fmt("%.1f levels at strength 1.0, %.1f at 1.4", Paint10, Paint14));
		double BestOff = 1e9;
		for (const Chain& C : Corners)
		{
			const double At10 = RingsMoved(Film10, Deck, SeenFrom, SeenTo, &C), At14 = RingsMoved(Film14, Deck, SeenFrom, SeenTo, &C);
			std::printf("    %-24s the film disc's ring %.1f levels at 1.0, %.1f at 1.4 (the Mac's stills: %.1f and %.1f)\n", C.Name, At10, At14, Mac10, Mac14);
			if (C.Bloom > 0.0) BestOff = std::min(BestOff, std::max(std::fabs(At10 - Mac10), std::fabs(At14 - Mac14)));
		}
		Check(BestOff <= 2.5 && std::fabs(Paint10 - Mac10) > 10.0, "the chain with the engine's bloom agrees with the Mac's stills within 2.5 levels at both strengths (each under the deck's own grain, about 7 either way); the painter is more than 10 off",
			Fmt("chain off by %.1f at most; painter %.1f against %.1f", BestOff, Paint10, Mac10));
		// (the cause: the screen's levels for each unit of the scene's log light at the deck, the chain against the painter)
		const double Level = GreyOf(Deck), PainterSlope = Level / 2.2;
		for (const Chain& C : Corners)
		{
			const double L = LightOf(Level, C), H = 1e-4;
			const double Slope = (ScreenOf(L * std::exp(H), C) - ScreenOf(L * std::exp(-H), C)) / (2.0 * H) / (1.0 + C.Bloom);
			std::printf("    %-24s the deck (%.0f) is light %.2f on the screen, the scene's own %.2f; %.1f levels a unit of log light (the painter %.1f, %.2f of it); the veil's grey 34 gives back %.2f of what it takes\n",
				C.Name, Level, L, L / (1.0 + C.Bloom), Slope, PainterSlope, Slope / PainterSlope, (34.0 / 255.0) / (L / (1.0 + C.Bloom)));
		}
		const double L2 = LightOf(Level, Corners[3]), H2 = 1e-4;
		const double SlopeHard = (ScreenOf(L2 * std::exp(H2), Corners[3]) - ScreenOf(L2 * std::exp(-H2), Corners[3])) / (2.0 * H2) / (1.0 + Corners[3].Bloom);
		Check(SlopeHard / PainterSlope < 0.55, "on the tone curve's shoulder, with the bloom round it, a share of the deck's light taken moves the screen about half as far as the painter says, or less",
			Fmt("%.2f of the painter's", SlopeHard / PainterSlope));
		// (and the film disc over blue sky and the sea, as the Mac saw them: faintly there)
		for (const Ground* G : { &BlueSky, &Sea })
		{
			const double Moved = RingsMoved(Film10, *G, SeenFrom, SeenTo, &Hard);
			std::printf("    the film disc's ring over %s: %+.1f levels (%s), the painter %+.1f\n", G->Name, -Moved, Hard.Name, -RingsMoved(Film10, *G, SeenFrom, SeenTo, nullptr));
		}
	}

	// ---- C2 ----
	std::printf("C2 the disc with the row on\n");
	{
		bool bSame = Cloud10.Points.size() == Film10.Points.size() && Cloud10.Triangles == Film10.Triangles && Cloud10.Front == Film10.Front && Cloud10.Alpha.size() == Film10.Alpha.size();
		for (size_t I = 0; bSame && I < Cloud10.Points.size(); ++I)
			bSame = Cloud10.Points[I].X == Film10.Points[I].X && Cloud10.Points[I].Y == Film10.Points[I].Y && Cloud10.Points[I].Z == Film10.Points[I].Z;
		Check(bSame, "the film disc's points and triangles, its front faces first, point for point", Fmt("%.0f points, %.0f triangles", static_cast<double>(Cloud10.Points.size()), static_cast<double>(Cloud10.Triangles.size() / 3)));
		bool bTips = true, bGrey = true;
		for (int Ring = 0; Ring < BodyCount + TipCount; ++Ring)
			for (int K = 0; K < AirLooks::FilmRound; ++K)
			{
				const size_t I = static_cast<size_t>(Ring * AirLooks::FilmRound + K);
				if (Ring >= BodyCount) bTips = bTips && Cloud10.Red[I] == Film10.Red[I] && Cloud10.Green[I] == Film10.Green[I] && Cloud10.Blue[I] == Film10.Blue[I];
				else bGrey = bGrey && Cloud10.Red[I] == Law.Floor && Cloud10.Green[I] == Law.Floor && Cloud10.Blue[I] == Law.Floor + 2;
			}
		const AirScrew::DiscMade Bare = AirLooks::MakeCloudDisc(Radius, 3, nullptr, 1.0, Law);
		bool bBareGrey = true;
		for (size_t I = 0; I < Bare.Red.size(); ++I) bBareGrey = bBareGrey && Bare.Red[I] == Law.Floor;
		Check(bTips && bGrey && bBareGrey, "the veil in the blades' own grey (the floor), the tips' ring in their paint as the film disc's; tips unpainted, grey to the tips",
			Fmt("floor %.0f (%.3f as light)", Law.Floor, Law.Floor / 255.0));
		bool bLaw = AirLooks::CloudShare(0.0, Law.Gain, Law.Most) == 0.0 && AirLooks::CloudShare(0.2, 0.0, Law.Most) == 0.0;
		double Was = 0.0;
		for (int K = 1; K <= 100; ++K)
		{
			const double S = AirLooks::CloudShare(K / 100.0, Law.Gain, Law.Most);
			bLaw = bLaw && S > Was && S < Law.Most && S <= Law.Gain * K / 100.0 + 1e-12;
			Was = S;
		}
		const double Small = AirLooks::CloudShare(1e-5, Law.Gain, Law.Most) / 1e-5;
		Check(bLaw && std::fabs(Small - Law.Gain) < 0.01, "CloudShare: none for none, rising, Gain times the film share while small, never past Most",
			Fmt("gain %.2f (%.3f measured), most %.2f", Law.Gain, Small, Law.Most));
		double Most = 0.0;
		for (unsigned char B : Cloud10.Alpha) Most = std::max(Most, B / 255.0);
		Check(Most <= AirLooks::CloudPeak + 0.003, "never more of the light behind taken than CloudPeak, a sweep's middle at the hub included", Fmt("%.3f at most", Most));
		// (with the row off: the film disc and the far blur disc as before, to the byte; pinned on the base fb268aacc)
		const uint64_t FilmHash = Hash(Film10), BlurHash = Hash(AirScrew::MakeBlurDisc(Radius, 3)), Film14Hash = Hash(Film14);
		Check(FilmHash == 0x0a4b167f352399f3ull && Film14Hash == 0x2dd668f9384373c9ull && BlurHash == 0x0683aaac6ad7ac61ull,
			"row off: MakeFilmDisc (strength 1.0 and 1.4) and MakeBlurDisc to the byte as before",
			HexOf(FilmHash) + " " + HexOf(Film14Hash) + " " + HexOf(BlurHash));
	}

	// ---- C3 ----
	std::printf("C3 seen over the deck\n");
	{
		bool bSeen = true, bMore = true, bRings = true;
		for (const Chain& C : Corners)
		{
			for (const Ground* G : { &Deck, &Tops })
			{
				const double Old = RingsMoved(Film10, *G, SeenFrom, SeenTo, &C), Now = RingsMoved(Cloud10, *G, SeenFrom, SeenTo, &C);
				const double At66 = RingsMoved(Cloud10, *G, 0.66, 0.66, &C), At80 = RingsMoved(Cloud10, *G, 0.80, 0.80, &C);
				std::printf("    %-24s over %-22s the ring seen from behind %.1f levels (the film disc %.1f, %.1f times); at 0.66 of the radius %.1f, at 0.80 %.1f\n",
					C.Name, G->Name, Now, Old, Now / std::max(0.01, Old), At66, At80);
				bSeen = bSeen && Now >= 6.0;
				bMore = bMore && Now >= 2.0 * Old;
				bRings = bRings && At66 >= 5.0 && At80 >= 4.0;
			}
		}
		Check(bSeen, "the ring a nacelle leaves seen from behind moves the deck by 6 levels or more on average, in every corner (the deck's own grain in the stills: about 7 either way, but no ring)");
		Check(bMore, "at least twice what the film disc moved, in every corner");
		Check(bRings, "and out at 0.66 and 0.80 of the radius by 5 and 4 or more");
	}

	// ---- C4 ----
	std::printf("C4 never a dark plate\n");
	{
		const double DeckLeast = std::min(Darkest(Cloud10, Deck, Corners[0]), Darkest(Cloud10, Deck, Mild));
		const double SkyLeast = std::min(Darkest(Cloud10, BlueSky, Corners[0]), Darkest(Cloud10, BlueSky, Mild));
		const double DeckLeastOut = std::min(Darkest(Cloud10, Deck, Corners[0], SeenFrom), Darkest(Cloud10, Deck, Mild, SeenFrom));
		Check(DeckLeast >= 172.0, "over the deck (218) no point under 172, a sweep's middle by the hub included, in the corners that show it darkest: a light grey, never a plate",
			Fmt("%.0f at the darkest, %.0f from 0.38 out", DeckLeast, DeckLeastOut));
		Check(SkyLeast >= 100.0, "over blue sky no point under 100 (the sky 147): a grey veil", Fmt("%.0f at the darkest", SkyLeast));
		double SkyMost = 0.0, SeaMost = 0.0, SeaLeast = 1e9, SeaWas = 0.0;
		for (const Chain& C : Corners)
		{
			SkyMost = std::max(SkyMost, RingsMoved(Cloud10, BlueSky, SeenFrom, SeenTo, &C));
			const double Sea1 = RingsMoved(Cloud10, Sea, SeenFrom, SeenTo, &C);
			SeaMost = std::max(SeaMost, std::fabs(Sea1));
			SeaLeast = std::min(SeaLeast, std::fabs(Sea1));
			SeaWas = std::max(SeaWas, std::fabs(RingsMoved(Film10, Sea, SeenFrom, SeenTo, &C)));
			std::printf("    %-24s the ring over blue sky %+.1f levels (the film disc %+.1f), over the sea %+.1f (the film disc %+.1f)\n", C.Name,
				-RingsMoved(Cloud10, BlueSky, SeenFrom, SeenTo, &C), -RingsMoved(Film10, BlueSky, SeenFrom, SeenTo, &C), -Sea1, -RingsMoved(Film10, Sea, SeenFrom, SeenTo, &C));
		}
		Check(SkyMost <= 26.0, "over blue sky the ring a grey veil, 26 levels or less on average", Fmt("%.1f at most", SkyMost));
		Check(SeaMost <= 1.25 * SeaWas && SeaLeast >= 3.0, "over the sea about as faint as before (paler than the sea, as the film disc is): 3 levels or more, no more than a quarter past the film disc's most",
			Fmt("%.1f to %.1f (the film disc's most %.1f)", SeaLeast, SeaMost, SeaWas));
		// (the tips' ring: over dark ground no glaring hoop; over the deck its yellow seen)
		double Glare = 0.0, GlareWas = 0.0, BlueDrop = 1e9, BlueDropWas = 1e9;
		for (const Chain& C : Corners)
		{
			for (int K = 0; K < AirLooks::FilmRound; ++K)
			{
				const size_t I = static_cast<size_t>((BodyCount + 1) * AirLooks::FilmRound + K); // (the tips' middle ring)
				const unsigned char Rgb[3] = { Cloud10.Red[I], Cloud10.Green[I], Cloud10.Blue[I] };
				Glare = std::max(Glare, GreyOver(Fields, Cloud10.Alpha[I] / 255.0, Rgb, C) - GreyOf(Fields));
				GlareWas = std::max(GlareWas, GreyOver(Fields, Film10.Alpha[I] / 255.0, Rgb, C) - GreyOf(Fields));
				BlueDrop = std::min(BlueDrop, Deck.Rgb[2] - Over(Deck.Rgb[2], Cloud10.Alpha[I] / 255.0, Rgb[2] / 255.0, C) - (Deck.Rgb[0] - Over(Deck.Rgb[0], Cloud10.Alpha[I] / 255.0, Rgb[0] / 255.0, C)));
				BlueDropWas = std::min(BlueDropWas, Deck.Rgb[2] - Over(Deck.Rgb[2], Film10.Alpha[I] / 255.0, Rgb[2] / 255.0, C) - (Deck.Rgb[0] - Over(Deck.Rgb[0], Film10.Alpha[I] / 255.0, Rgb[0] / 255.0, C)));
			}
		}
		Check(Glare <= 45.0, "the tips' ring over dark ground (125 to 153) no brighter than 45 levels over it (the Mac's Mustang showed the film disc's at about 30)",
			Fmt("%.1f at most (the film disc's %.1f)", Glare, GlareWas));
		Check(BlueDrop >= BlueDropWas + 1.0, "over the deck the tips' ring yellower than the film disc's (its blue taken down more than its red)", Fmt("%.1f levels at the least (the film disc's %.1f)", BlueDrop, BlueDropWas));
	}

	// ---- C5 ----
	std::printf("C5 no edge, and the sweeps seen to turn\n");
	{
		double Step = 0.0, StepWas = 0.0;
		for (int Ring = 1; Ring < BodyCount; ++Ring)
			for (int K = 0; K < AirLooks::FilmRound; ++K)
			{
				const size_t I = static_cast<size_t>(Ring * AirLooks::FilmRound + K), J = static_cast<size_t>(Ring * AirLooks::FilmRound + (K + 1) % AirLooks::FilmRound);
				Step = std::max(Step, std::fabs(Cloud10.Alpha[I] - Cloud10.Alpha[J]) / 255.0);
				StepWas = std::max(StepWas, std::fabs(Film10.Alpha[I] - Film10.Alpha[J]) / 255.0);
			}
		// (the film disc steps 0.055 at most; the soft disc's arcs 0.192: an edge)
		Check(Step <= 0.11, "the steepest step between neighbouring points 6 degrees apart well under the soft disc's arcs' edge (0.192)", Fmt("%.3f (the film disc's %.3f)", Step, StepWas));
		// (at 40 frames a second the disc turns 1.9 x 360 / 40 = 17.1 degrees a frame: a point on the deck behind the 0.66 ring)
		const double Frame = 2.0 * Pi * 1.9 / 40.0;
		double Moved = 0.0, MovedWas = 0.0;
		const int Ring66 = 4;
		for (int K = 0; K < 360; ++K)
		{
			const double A = 2.0 * Pi * K / 360.0;
			double Rgb0[3], Rgb1[3], A0, A1, W0[3], W1[3], Aw0, Aw1;
			Sample(Cloud10, RingR(Ring66), A, Rgb0, A0);
			Sample(Cloud10, RingR(Ring66), A - Frame, Rgb1, A1);
			Sample(Film10, RingR(Ring66), A, W0, Aw0);
			Sample(Film10, RingR(Ring66), A - Frame, W1, Aw1);
			Moved += std::fabs(Over(GreyOf(Deck), A0, Rgb0[1], Hard) - Over(GreyOf(Deck), A1, Rgb1[1], Hard)) / 360.0;
			MovedWas += std::fabs(Over(GreyOf(Deck), Aw0, W0[1], Hard) - Over(GreyOf(Deck), Aw1, W1[1], Hard)) / 360.0;
		}
		Check(Moved >= MovedWas && Moved <= 6.0, "over the deck the sweeps change a point more a frame at 40 fps than the film disc's did, and 6 levels or less: seen to turn, never a flicker",
			Fmt("%.2f levels (the film disc's %.2f), ", Moved, MovedWas) + Hard.Name);
		// (and the sweeps against the veil between them, round the 0.66 ring over the deck)
		double Hi = -1e9, Lo = 1e9, HiWas = -1e9, LoWas = 1e9;
		for (int K = 0; K < AirLooks::FilmRound; ++K)
		{
			const size_t I = static_cast<size_t>(Ring66 * AirLooks::FilmRound + K);
			const double Now = Over(GreyOf(Deck), Cloud10.Alpha[I] / 255.0, Cloud10.Green[I] / 255.0, Hard), Was = Over(GreyOf(Deck), Film10.Alpha[I] / 255.0, Film10.Green[I] / 255.0, Hard);
			Hi = std::max(Hi, Now);
			Lo = std::min(Lo, Now);
			HiWas = std::max(HiWas, Was);
			LoWas = std::min(LoWas, Was);
		}
		Check(Hi - Lo >= 1.5 * (HiWas - LoWas), "the sweeps stand out of the veil between them over the deck half as much again as the film disc's or more", Fmt("%.1f levels (the film disc's %.1f), ", Hi - Lo, HiWas - LoWas) + Hard.Name);
	}

	// ---- C6 ----
	std::printf("C6 the far copies' faint disc\n");
	{
		const AirScrew::DiscMade Blur = AirScrew::MakeBlurDisc(Radius, 3), Far = AirLooks::MakeCloudBlurDisc(Radius, 3, Law);
		bool bSame = Far.Points.size() == Blur.Points.size() && Far.Triangles == Blur.Triangles && Far.Front == Blur.Front;
		for (size_t I = 0; bSame && I < Far.Points.size(); ++I) bSame = Far.Points[I].X == Blur.Points[I].X && Far.Points[I].Y == Blur.Points[I].Y && Far.Points[I].Z == Blur.Points[I].Z;
		Check(bSame, "MakeBlurDisc's points and triangles, point for point");
		double Seen = 1e9, SeenWas = 1e9, SkyMost = 0.0;
		for (const Chain& C : Corners)
		{
			// (the faint disc's middle ring, its strongest; the copies' ink is the near one's look, M_ScrewHaze)
			const size_t I = static_cast<size_t>(2 * AirScrew::HazeRound);
			const unsigned char RgbNow[3] = { Far.Red[I], Far.Green[I], Far.Blue[I] }, RgbWas[3] = { Blur.Red[I], Blur.Green[I], Blur.Blue[I] };
			const double Now = GreyOf(Deck) - GreyOver(Deck, Far.Alpha[I] / 255.0, RgbNow, C), Was = GreyOf(Deck) - GreyOver(Deck, Blur.Alpha[I] / 255.0, RgbWas, C);
			const double Sky = GreyOf(BlueSky) - GreyOver(BlueSky, Far.Alpha[I] / 255.0, RgbNow, C);
			std::printf("    %-24s its ring at 0.9 over the deck %.1f levels (before %.1f), over blue sky %.1f\n", C.Name, Now, Was, Sky);
			Seen = std::min(Seen, Now);
			SeenWas = std::min(SeenWas, Was);
			SkyMost = std::max(SkyMost, Sky);
		}
		Check(Seen >= 6.0 && Seen >= 2.0 * SeenWas, "over the deck its strongest ring moves it 6 levels or more and at least twice as far as before, in every corner", Fmt("%.1f (before %.1f)", Seen, SeenWas));
		Check(SkyMost <= 30.0, "over blue sky a grey smudge, never a plate", Fmt("%.1f at most", SkyMost));
	}

	// ---- C7 ----
	std::printf("C7 the game's side, read from its source\n");
	{
		std::string Live, Ship, State, Battle, Head;
		const bool bRead = ReadText(Source + "/Battle/LandLive.cpp", Live) && ReadText(Source + "/Release2Ship.cpp", Ship) && ReadText(Source + "/Battle/AirBattleState.h", State)
			&& ReadText(Source + "/Battle/AirBattle.cpp", Battle) && ReadText(Source + "/Battle/AirBattle.h", Head);
		Check(bRead, "the source read");
		Check(Count(Live, "{ TEXT(\"flyPropOverCloud\"), TEXT(\"Running propellers seen over bright cloud\"),") == 1 && Count(Live, "TEXT(\"TheaterAirNoPropOverCloud\"), false, TEXT(\"TheaterAirPropOverCloud\") },") == 1
				&& Count(Live, "RuleKey.StartsWith(TEXT(\"fly\")") == 1,
			"its row on the Battle rules card, off unless shipped, its two launch words; never sent to the land rules (its key begins \"fly\")");
		Check(Count(Ship, "{ TEXT(\"flyPropOverCloud\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyPropOverCloud\"), true,") == 1, "shipped ON (Release2Ship.cpp)");
		Check(Count(State, "int PropCloudOn = -1;") == 1 && Count(Head, "bool PropCloudOn();") == 1 && Count(Battle, "FLandLive::RuleNow(TEXT(\"flyPropOverCloud\"))") == 1
				&& Count(Battle, "State->PropCloudOn = DiscInk && FLandLive::RuleNow(TEXT(\"flyPropOverCloud\")) ? 1 : 0;") == 1 && Count(Battle, "if (State->PropCloudOn < 0)") == 1,
			"read once a battle into the state, with the airscrews' ink");
		Check(Count(Battle, "FParse::Value(FCommandLine::Get(), TEXT(\"TheaterAirPropCloud=\"), CloudWords, false)") == 1 && Count(Battle, "State->PropCloudGain = FMath::Clamp(CloudAsked[0], 0.0, AirLooks::CloudGainMost);") == 1,
			"its development word -TheaterAirPropCloud=gain,most,floor,tipgain, each part clamped");
		Check(Count(Battle, "if (bFilm && PropCloudOn())") == 1
				&& Count(Battle, "AirParts::LayDisc(AirLooks::MakeCloudDisc(Screw.Radius, Screw.Blades, Screw.Tip.A > 0 ? FilmTip : nullptr, State->PropFilmStrength, CloudLawOf(*State)), FVector::ZeroVector, Points, Triangles, Normals, Colours);") == 1
				&& Count(Battle, "else if (bFilm)") == 1,
			"on: the near film disc is MakeCloudDisc, with the film disc's strength");
		Check(Count(Battle, "const bool bOverCloud = bBlur && PropCloudOn();") == 1 && Count(Battle, "+ (bOverCloud ? TEXT(\"|cloud\") : TEXT(\"\"))") == 1
				&& Count(Battle, "Away.bCloudVeil = bOverCloud;") == 1 && Count(Battle, "Shape.bCloudVeil ? AirLooks::MakeCloudBlurDisc(Screw.Radius, Screw.Blades, Shape.CloudVeil)") == 1
				&& Count(Battle, "Far->bCloudVeil ? AirLooks::MakeCloudBlurDisc(Far->Screws[K].Radius, Far->Screws[K].Blades, Far->CloudVeil)") == 1,
			"on with flyPropBlur: the far shape a shape of its own (|cloud), its faint disc MakeCloudBlurDisc on the copies and on its own mesh");
		Check(Count(Battle, "AirParts::LayDisc(AirLooks::MakeFilmDisc(Screw.Radius, Screw.Blades, Screw.Tip.A > 0 ? FilmTip : nullptr, State->PropFilmStrength), FVector::ZeroVector, Points, Triangles, Normals, Colours);") == 1
				&& Count(Battle, "AirScrew::MakeBlurDisc(") == 2 && Count(Battle, "Shape.bBlurDisc ? AirScrew::MakeBlurDisc(") == 1 && Count(Battle, "Far->bBlurDisc ? AirScrew::MakeBlurDisc(") == 1
				&& Count(Battle, "Away.bBlurDisc = bBlur;") == 1,
			"off: the film disc and the far blur disc drawn by the lines of before, each once");
	}

	if (!Shots.empty())
	{
		const AirScrew::DiscMade Film14Pic = AirLooks::MakeFilmDisc(Radius, 3, Yellow, 1.4);
		for (const Ground* G : { &Deck, &BlueSky, &Sea })
		{
			const std::string Name = G == &Deck ? "deck" : G == &BlueSky ? "sky" : "sea";
			for (int Corner : { 1, 3 })
			{
				const std::string Tag = Corner == 1 ? "mild" : "hard";
				Picture(Shots + "/cloud-veil-" + Name + "-" + Tag + "-film10.ppm", Film10, *G, Corners[Corner], 0.3);
				Picture(Shots + "/cloud-veil-" + Name + "-" + Tag + "-film14.ppm", Film14Pic, *G, Corners[Corner], 0.3);
				Picture(Shots + "/cloud-veil-" + Name + "-" + Tag + "-cloud.ppm", Cloud10, *G, Corners[Corner], 0.3);
			}
		}
		std::printf("  pictures: %s/cloud-veil-*.ppm\n", Shots.c_str());
	}

	std::printf("air_prop_cloud_test: %d failed\n", Bad);
	return Bad == 0 ? 0 : 1;
}
