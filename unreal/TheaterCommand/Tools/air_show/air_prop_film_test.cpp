// Close airscrews as film shows them (the Battle rules card's row flyPropFilm; pass 2 of Brian's air fixes, 11 December
// 2026: his Mac's stills of the Play build 88bb25bd7, "close airscrews look frozen"; Battle/AirLooks.h). Usage:
//   air_prop_film_test <Source/TheaterCommand> <Content> [picture folder]
// Checks:
//   F1 The blades' cover: every aircraft model's airscrew in Content/Models (and Old), its blades rastered square on, ring
//      by ring: AirLooks::BladeCover is what they cover (Tools/build_plane.py's one blade, made to each model's radius).
//   F2 The film disc (AirLooks::MakeFilmDisc): the near disc's layout (rings, both faces, the front ones first), its veil
//      as dark on average as the blades cover through film's contrast, never over FilmMost, its sweeps without an edge
//      (the most a point differs from the next round its ring, against flyPropSoft's arcs' sharp edge), the tips in their
//      own paint (linear, as the airscrews' ink takes it).
//   F3 What is drawn each frame at the Mac's 30, 40 and 48 frames a second (and its lows, 27): the true airscrew at a
//      B-17's cruise, 1,000 to 1,300 turns a minute, turns 125 to 260 degrees a frame, which against the 120 degrees
//      between its blades strobes (seen still, jittering or going backwards), and any blade drawn sharp at its true angle
//      is a still blade in every picture; the film disc is turned ScrewTurns a second (AirBattle.h's 1.9), a quarter of
//      the blades' spacing a frame at most, so its sweeps are seen to turn forward; and over a bright overcast, the blue
//      sky and the sea the disc is seen in a still (levels off the sky, the Mac's estimate beside the painter's) but never
//      dark, and seen to turn from one frame to the next.
//   F4 A stopped engine's feathered blades (AirLooks::MakeFeathered): the still blades of AirBattle.cpp (AirParts::BladesOf)
//      point for point on their outline, opaque, still, the tips in their paint from FeatherTipFrom.
//   F5 The game's side read from its source (it cannot be built here): the row's key, card line and launch words, shipped
//      ON, read once a battle into the state, the near disc and the feathered blades made from AirLooks behind it, and with
//      it off every line of before still there (flyPropSoft's disc, DiscOf, the tips' arcs, the still blades).
// With a picture folder: PPM pictures (Tools/air_show/air_prop_film_pictures.py makes the sheets): the discs frame by
// frame at 30, 40 and 48 fps, the finer B-17 from behind and above her left wing with her engine 2 feathered as in Brian's
// still (her own near mesh, the cloud painter's light; not an Unreal render), before and after, and angles.csv.
#include "Battle/AirLooks.h"
#include "Battle/AirScrew.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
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

	std::string Fmt(const char* F, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Buf[256];
		std::snprintf(Buf, sizeof Buf, F, A, B, C, D);
		return Buf;
	}

	/** The numbers of the array Key in a model file's part ("near" or "far"), as air_prop_spin_test reads them. */
	std::vector<double> PartNumbers(const std::string& Text, const char* Part, const char* Key)
	{
		std::vector<double> Out;
		size_t At = Text.find(std::string("\"") + Part + "\":{");
		if (At == std::string::npos) At = Text.find(std::string("\"") + Part + "\": {");
		const size_t Found = At == std::string::npos ? std::string::npos : Text.find(std::string("\"") + Key + "\"", At);
		const size_t Open = Found == std::string::npos ? std::string::npos : Text.find('[', Found);
		const size_t Close = Open == std::string::npos ? std::string::npos : Text.find(']', Open);
		if (Close == std::string::npos) return Out;
		const char* P = Text.c_str() + Open + 1;
		const char* End = Text.c_str() + Close;
		while (P < End)
		{
			char* Next = nullptr;
			const double V = std::strtod(P, &Next);
			if (Next == P) { ++P; continue; }
			Out.push_back(V);
			P = Next;
		}
		return Out;
	}

	/** The strings of a top-level array (paint_names, colours), in order. */
	std::vector<std::string> TopStrings(const std::string& Text, const char* Key)
	{
		std::vector<std::string> Out;
		const size_t At = Text.find(std::string("\"") + Key + "\"");
		const size_t Open = At == std::string::npos ? At : Text.find('[', At);
		const size_t Close = Open == std::string::npos ? Open : Text.find(']', Open);
		if (Close == std::string::npos) return Out;
		for (size_t Q = Text.find('"', Open); Q != std::string::npos && Q < Close;)
		{
			const size_t E = Text.find('"', Q + 1);
			if (E == std::string::npos || E > Close) break;
			Out.push_back(Text.substr(Q + 1, E - Q - 1));
			Q = Text.find('"', E + 1);
		}
		return Out;
	}

	struct Model
	{
		std::string Name;
		std::vector<AirScrew::Vec3> Points, Facings;
		std::vector<int> Paints, Triangles;
		std::vector<std::string> Colours, Names;
		AirScrew::PaintsAre Are;
		AirScrew::Found Screws;
	};

	bool ReadModel(const std::string& Path, Model& M)
	{
		std::string Text;
		if (!ReadText(Path, Text)) return false;
		if (Text.find("\"kind\": \"aircraft\"") == std::string::npos && Text.find("\"kind\":\"aircraft\"") == std::string::npos) return false;
		M.Name = std::filesystem::path(Path).stem().string();
		const std::vector<double> Flat = PartNumbers(Text, "near", "points"), Faces = PartNumbers(Text, "near", "facings");
		for (size_t K = 0; K + 2 < Flat.size(); K += 3) M.Points.push_back({ Flat[K], Flat[K + 1], Flat[K + 2] });
		for (size_t K = 0; K + 2 < Faces.size(); K += 3) M.Facings.push_back({ Faces[K], Faces[K + 1], Faces[K + 2] });
		for (const double V : PartNumbers(Text, "near", "triangles")) M.Triangles.push_back(static_cast<int>(V));
		M.Paints = AirScrew::NearPaints(Text);
		M.Are = AirScrew::PaintKinds(Text);
		M.Colours = TopStrings(Text, "colours");
		M.Names = TopStrings(Text, "paint_names");
		std::vector<bool> Blade(M.Points.size(), false);
		for (size_t K = 0; K < Blade.size() && K < M.Paints.size(); ++K) Blade[K] = M.Are.IsBlade(M.Paints[K]);
		M.Screws = AirScrew::Find(M.Points, Blade, M.Triangles);
		return true;
	}

	/** The share of each tenth of the radius (0.05 to 0.1, ... 0.95 to 1.0: AirLooks::CoverRings' middles) a screw's
	 * blades cover seen square on: each blade triangle sampled finely onto a grid of 720 by 20 about its hub. */
	std::vector<double> CoverOf(const Model& M, int Screw)
	{
		const AirScrew::Screw& S = M.Screws.Screws[static_cast<size_t>(Screw)];
		const int Round = 720, Rings = 20;
		std::vector<char> Hit(static_cast<size_t>(Round * Rings), 0);
		// (the disc's plane: two ways square to the shaft)
		const AirScrew::Vec3 A = S.Axis;
		AirScrew::Vec3 U = std::fabs(A.Z) < 0.9 ? AirScrew::Vec3{ -A.Y, A.X, 0.0 } : AirScrew::Vec3{ 0.0, -A.Z, A.Y };
		const double UL = std::sqrt(U.X * U.X + U.Y * U.Y + U.Z * U.Z);
		U = { U.X / UL, U.Y / UL, U.Z / UL };
		const AirScrew::Vec3 V{ A.Y * U.Z - A.Z * U.Y, A.Z * U.X - A.X * U.Z, A.X * U.Y - A.Y * U.X };
		for (size_t T = 0; T < M.Screws.ScrewOfTriangle.size(); ++T)
		{
			if (M.Screws.ScrewOfTriangle[T] != Screw) continue;
			double Y[3], Z[3];
			for (int C = 0; C < 3; ++C)
			{
				const AirScrew::Vec3& P = M.Points[static_cast<size_t>(M.Triangles[T * 3 + static_cast<size_t>(C)])];
				const AirScrew::Vec3 D{ P.X - S.Hub.X, P.Y - S.Hub.Y, P.Z - S.Hub.Z };
				Y[C] = D.X * U.X + D.Y * U.Y + D.Z * U.Z;
				Z[C] = D.X * V.X + D.Y * V.Y + D.Z * V.Z;
			}
			for (int I = 0; I <= 40; ++I)
				for (int J = 0; I + J <= 40; ++J)
				{
					const double Su = I / 40.0, Sv = J / 40.0;
					const double Yy = Y[0] + (Y[1] - Y[0]) * Su + (Y[2] - Y[0]) * Sv, Zz = Z[0] + (Z[1] - Z[0]) * Su + (Z[2] - Z[0]) * Sv;
					const double R = std::hypot(Yy, Zz) / S.Radius;
					if (R >= 1.0) continue;
					const int Ia = static_cast<int>((std::atan2(Yy, Zz) + Pi) / (2.0 * Pi) * Round) % Round;
					Hit[static_cast<size_t>(static_cast<int>(R * Rings) * Round + Ia)] = 1;
				}
		}
		std::vector<double> Out;
		for (int Ring = 1; Ring < Rings; Ring += 2)
		{
			int N = 0;
			for (int K = 0; K < Round; ++K) N += Hit[static_cast<size_t>(Ring * Round + K)];
			Out.push_back(N / static_cast<double>(Round));
		}
		return Out;
	}

	// ---- the painter: coloured triangles over a background, light (linear) inside, sRGB out ----
	struct Picture
	{
		int W = 0, H = 0;
		std::vector<double> Rgb;  // light, 0 to 1
		std::vector<double> Deep; // the nearest opaque thing's depth (the B-17's pictures)
		Picture(int InW, int InH, const double Sky[3]) : W(InW), H(InH), Rgb(static_cast<size_t>(InW * InH * 3)), Deep(static_cast<size_t>(InW * InH), std::numeric_limits<double>::max())
		{
			for (int K = 0; K < W * H; ++K)
				for (int C = 0; C < 3; ++C) Rgb[static_cast<size_t>(K) * 3 + static_cast<size_t>(C)] = Sky[C];
		}
		/** A triangle in pixels (X, Y, its depth Z), each corner's light and alpha; opaque ones keep the nearest, see-through
		 * ones are laid over what is nearer than them only where they are nearer. */
		void Lay(const double X[3], const double Y[3], const double Z[3], const double C[3][3], const double Al[3], bool bOpaque)
		{
			const int X0 = std::max(0, static_cast<int>(std::floor(std::min({ X[0], X[1], X[2] })))), X1 = std::min(W - 1, static_cast<int>(std::ceil(std::max({ X[0], X[1], X[2] }))));
			const int Y0 = std::max(0, static_cast<int>(std::floor(std::min({ Y[0], Y[1], Y[2] })))), Y1 = std::min(H - 1, static_cast<int>(std::ceil(std::max({ Y[0], Y[1], Y[2] }))));
			const double D = (Y[1] - Y[2]) * (X[0] - X[2]) + (X[2] - X[1]) * (Y[0] - Y[2]);
			if (std::fabs(D) < 1e-12) return;
			for (int Py = Y0; Py <= Y1; ++Py)
				for (int Px = X0; Px <= X1; ++Px)
				{
					// (the pixel's middle a hair off, so that one lying on an edge two triangles share falls in one of them only,
					// as the graphics chip's fill rule has it: no seam drawn twice)
					const double Cx = Px + 0.5 + 1.3e-6, Cy = Py + 0.5 + 0.7e-6;
					const double L0 = ((Y[1] - Y[2]) * (Cx - X[2]) + (X[2] - X[1]) * (Cy - Y[2])) / D;
					const double L1 = ((Y[2] - Y[0]) * (Cx - X[2]) + (X[0] - X[2]) * (Cy - Y[2])) / D;
					const double L2 = 1.0 - L0 - L1;
					if (L0 < 0.0 || L1 < 0.0 || L2 < 0.0) continue;
					const size_t At = static_cast<size_t>(Py) * static_cast<size_t>(W) + static_cast<size_t>(Px);
					const double Zz = L0 * Z[0] + L1 * Z[1] + L2 * Z[2];
					if (Zz >= Deep[At]) continue;
					if (bOpaque) Deep[At] = Zz;
					const double A = bOpaque ? 1.0 : L0 * Al[0] + L1 * Al[1] + L2 * Al[2];
					for (int K = 0; K < 3; ++K)
					{
						double& Into = Rgb[At * 3 + static_cast<size_t>(K)];
						Into = Into * (1.0 - A) + (L0 * C[0][K] + L1 * C[1][K] + L2 * C[2][K]) * A;
					}
				}
		}
		double Level(int Px, int Py, int K) const
		{
			return 255.0 * std::pow(std::clamp(Rgb[(static_cast<size_t>(Py) * static_cast<size_t>(W) + static_cast<size_t>(Px)) * 3 + static_cast<size_t>(K)], 0.0, 1.0), 1.0 / 2.2);
		}
		double Grey(int Px, int Py) const { return (Level(Px, Py, 0) + Level(Px, Py, 1) + Level(Px, Py, 2)) / 3.0; }
		void Save(const std::string& Path) const
		{
			std::ofstream Out(Path, std::ios::binary);
			Out << "P6\n" << W << " " << H << "\n255\n";
			for (int Py = 0; Py < H; ++Py)
				for (int Px = 0; Px < W; ++Px)
					for (int K = 0; K < 3; ++K) Out.put(static_cast<char>(static_cast<unsigned char>(std::lround(Level(Px, Py, K)))));
		}
		/** Another picture pasted in at (Ox, Oy). */
		void Paste(const Picture& P, int Ox, int Oy)
		{
			for (int Py = 0; Py < P.H; ++Py)
				for (int Px = 0; Px < P.W; ++Px)
				{
					if (Ox + Px < 0 || Ox + Px >= W || Oy + Py < 0 || Oy + Py >= H) continue;
					for (int K = 0; K < 3; ++K)
						Rgb[(static_cast<size_t>(Oy + Py) * static_cast<size_t>(W) + static_cast<size_t>(Ox + Px)) * 3 + static_cast<size_t>(K)] =
							P.Rgb[(static_cast<size_t>(Py) * static_cast<size_t>(P.W) + static_cast<size_t>(Px)) * 3 + static_cast<size_t>(K)];
				}
		}
	};

	double Lin(double Srgb) { return std::pow(Srgb / 255.0, 2.2); }

	/** A disc seen square on, Scale pixels a metre about (Cx, Cy), turned Turn radians; its colour bytes taken as light as
	 * the airscrews' ink takes them (M_Highlight: unmade). */
	void LayFlat(Picture& P, const AirScrew::DiscMade& D, double Cx, double Cy, double Scale, double Turn)
	{
		for (size_t T = 0; T + 2 < D.Front; T += 3)
		{
			double X[3], Y[3], Z[3] = { 1.0, 1.0, 1.0 }, C[3][3], Al[3];
			for (int K = 0; K < 3; ++K)
			{
				const size_t I = static_cast<size_t>(D.Triangles[T + static_cast<size_t>(K)]);
				const double Ya = D.Points[I].Y, Za = D.Points[I].Z;
				X[K] = Cx + Scale * (Ya * std::cos(Turn) - Za * std::sin(Turn));
				Y[K] = Cy - Scale * (Ya * std::sin(Turn) + Za * std::cos(Turn));
				C[K][0] = D.Red[I] / 255.0;
				C[K][1] = D.Green[I] / 255.0;
				C[K][2] = D.Blue[I] / 255.0;
				Al[K] = D.Alpha[I] / 255.0;
			}
			P.Lay(X, Y, Z, C, Al, false);
		}
	}

	/** Blades as AirLooks::Coloured (sRGB, the aircraft's lit ink) seen square on, lit flat (Lit times their light). */
	void LayBladesFlat(Picture& P, const AirLooks::Coloured& B, double Cx, double Cy, double Scale, double Turn, double Lit)
	{
		for (size_t T = 0; T + 2 < B.Triangles.size(); T += 3)
		{
			double X[3], Y[3], Z[3] = { 0.5, 0.5, 0.5 }, C[3][3], Al[3] = { 1.0, 1.0, 1.0 };
			for (int K = 0; K < 3; ++K)
			{
				const size_t I = static_cast<size_t>(B.Triangles[T + static_cast<size_t>(K)]);
				const double Ya = B.Points[I * 3 + 1], Za = B.Points[I * 3 + 2];
				X[K] = Cx + Scale * (Ya * std::cos(Turn) - Za * std::sin(Turn));
				Y[K] = Cy - Scale * (Ya * std::sin(Turn) + Za * std::cos(Turn));
				for (int J = 0; J < 3; ++J) C[K][J] = Lin(B.Rgb[I * 3 + static_cast<size_t>(J)]) * Lit;
			}
			P.Lay(X, Y, Z, C, Al, true);
		}
	}

	/** Battle/AirBattle.cpp's AirParts::BladesOf, the feathered blades as they are drawn with the row off (F5 holds its
	 * numbers to the source): a Coloured for the painter. */
	AirLooks::Coloured BladesOfCopy(double Radius, int Blades)
	{
		AirLooks::Coloured Out;
		const double Steps[4] = { 0.12, 0.45, 0.8, 1.0 };
		const double Chords[4] = { 0.15, 0.16, 0.12, 0.07 };
		for (int Blade = 0; Blade < Blades; ++Blade)
		{
			const double A = 2.0 * Pi * Blade / std::max(1, Blades);
			const double Along[3] = { 0.0, std::sin(A), std::cos(A) }, Across[3] = { 0.0, std::cos(A), -std::sin(A) };
			for (int Face = 0; Face < 2; ++Face)
			{
				const double Wide[3] = { Face == 0 ? 1.0 : 0.0, Face == 0 ? 0.0 : Across[1] * 0.3, Face == 0 ? 0.0 : Across[2] * 0.3 };
				const double Facing[3] = { Face == 0 ? Across[0] : 1.0, Face == 0 ? Across[1] : 0.0, Face == 0 ? Across[2] : 0.0 };
				const int First = Out.Count();
				for (int K = 0; K < 4; ++K)
					for (int Side = 0; Side < 2; ++Side)
					{
						for (int J = 0; J < 3; ++J) Out.Points.push_back(Along[J] * Radius * Steps[K] + Wide[J] * Radius * Chords[K] * (Side == 0 ? -0.5 : 0.5));
						Out.Normals.insert(Out.Normals.end(), { Facing[0], Facing[1], Facing[2] });
						Out.Rgb.insert(Out.Rgb.end(), { 38, 38, 40 });
					}
				for (int K = 0; K < 3; ++K)
				{
					const int P0 = First + K * 2, P1 = P0 + 1, P2 = P0 + 2, P3 = P0 + 3;
					Out.Triangles.insert(Out.Triangles.end(), { P0, P1, P3, P0, P3, P2 });
					Out.Triangles.insert(Out.Triangles.end(), { P0, P3, P1, P0, P2, P3 });
				}
			}
		}
		return Out;
	}

	/** How the disc band (between Inner and Outer of the radius) differs from the sky in a picture of it over Sky: the
	 * mean of the levels it moves (red, green and blue each, averaged: over a blue sky the grey veil shows as much by its
	 * colour as by its light), the darkest and lightest it goes (grey), and the share of its pixels moved 4 levels or
	 * more in any of the three. */
	struct Seen
	{
		double Mean = 0.0, Darkest = 255.0, Lightest = 0.0, Moved4 = 0.0;
	};
	Seen SeenOf(const Picture& P, const double Sky[3], double Cx, double Cy, double Scale, double Radius, double Inner, double Outer)
	{
		Seen S;
		double SkyLevel[3];
		for (int K = 0; K < 3; ++K) SkyLevel[K] = 255.0 * std::pow(Sky[K], 1.0 / 2.2);
		int N = 0, M4 = 0;
		for (int Py = 0; Py < P.H; ++Py)
			for (int Px = 0; Px < P.W; ++Px)
			{
				const double R = std::hypot(Px + 0.5 - Cx, Py + 0.5 - Cy) / Scale / Radius;
				if (R < Inner || R > Outer) continue;
				double Sum = 0.0, Most = 0.0;
				for (int K = 0; K < 3; ++K)
				{
					const double D = std::fabs(P.Level(Px, Py, K) - SkyLevel[K]);
					Sum += D / 3.0;
					Most = std::max(Most, D);
				}
				S.Mean += Sum;
				S.Darkest = std::min(S.Darkest, P.Grey(Px, Py));
				S.Lightest = std::max(S.Lightest, P.Grey(Px, Py));
				M4 += Most >= 4.0 ? 1 : 0;
				++N;
			}
		S.Mean /= std::max(1, N);
		S.Moved4 = M4 / static_cast<double>(std::max(1, N));
		return S;
	}

	/** The mean change of the band's pixels from one picture to the next (grey levels). */
	double ChangeOf(const Picture& A, const Picture& B, double Cx, double Cy, double Scale, double Radius, double Inner, double Outer)
	{
		double Sum = 0.0;
		int N = 0;
		for (int Py = 0; Py < A.H; ++Py)
			for (int Px = 0; Px < A.W; ++Px)
			{
				const double R = std::hypot(Px + 0.5 - Cx, Py + 0.5 - Cy) / Scale / Radius;
				if (R < Inner || R > Outer) continue;
				Sum += std::fabs(A.Grey(Px, Py) - B.Grey(Px, Py));
				++N;
			}
		return Sum / std::max(1, N);
	}

	/** The step a true airscrew's blades seem to make from one frame to the next: its turn in a frame, less whole
	 * spacings of its blades, between minus half a spacing and half (degrees). */
	double SeemingStep(double Rpm, int Blades, double Fps)
	{
		const double Spacing = 360.0 / Blades;
		const double Step = Rpm * 6.0 / Fps; // (degrees a frame)
		double Seem = std::fmod(Step, Spacing);
		if (Seem > Spacing * 0.5) Seem -= Spacing;
		return Seem;
	}

	/** The Mac's bright sky against the painter's: the art of measuring one of Brian's stills (bremen-b17-02-the-meeting,
	 * the soft disc's arcs over the overcast moved 12 to 20 levels where this painter moves them 21 to 27). */
	constexpr double MacShare = 0.6;

	// The backgrounds of Brian's stills (sRGB): the overcast over Bremen, the blue sky of the bomb run, the sea at Midway.
	const double Overcast[3] = { Lin(212), Lin(215), Lin(219) };
	const double BlueSky[3] = { Lin(104), Lin(142), Lin(196) };
	const double Sea[3] = { Lin(46), Lin(70), Lin(82) };
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::fprintf(stderr, "usage: air_prop_film_test <Source/TheaterCommand> <Content> [picture folder]\n");
		return 2;
	}
	const std::string Source = Argv[1], Content = Argv[2];
	const std::string Shots = Argc > 3 ? Argv[3] : "";
	const double B17Radius = 1.76; // (her Hamilton Standard airscrew, 11 ft 7 in across)
	const unsigned char Yellow[3] = { 0xC9, 0xA0, 0x30 }; // (the finer B-17's blade_tip paint)

	// ---- F1 ----
	std::printf("F1 the blades' cover, every aircraft model's airscrew\n");
	{
		// (four of the small countries' fighters have blades of their own, a round shank and a slim blade
		// (tools/battle-models/small-planes/outside.py, BLADE), all four the one blade, measured here ring by ring; their
		// discs are drawn by BladeCover like every other's, a little denser than these)
		const std::set<std::string> Slim = { "D21", "Gladiator", "MS406", "P24" };
		constexpr double SlimOfThree[10] = { 0.0, 0.215, 0.154, 0.138, 0.125, 0.108, 0.092, 0.075, 0.058, 0.033 };
		int Models = 0, Held = 0, Slims = 0;
		double Worst = 0.0, Denser = 0.0;
		std::string WorstAt;
		std::vector<std::string> Files;
		for (const char* Dir : { "/Models", "/Models/Old" })
		{
			std::error_code Err;
			for (const auto& E : std::filesystem::directory_iterator(Content + Dir, Err))
				if (E.path().extension() == ".json") Files.push_back(E.path().string());
		}
		std::sort(Files.begin(), Files.end());
		for (const std::string& F : Files)
		{
			Model M;
			if (!ReadModel(F, M) || M.Screws.Screws.empty()) continue;
			++Models;
			bool bHeld = true;
			const bool bSlim = Slim.count(M.Name) > 0;
			Slims += bSlim ? 1 : 0;
			for (size_t Screw = 0; Screw < M.Screws.Screws.size(); ++Screw)
			{
				const std::vector<double> Got = CoverOf(M, static_cast<int>(Screw));
				for (size_t K = 1; K < Got.size(); ++K)
				{
					const double Law = AirLooks::BladeCover(AirLooks::CoverRings[K], M.Screws.Screws[Screw].Blades);
					const double Want = bSlim ? SlimOfThree[K] : Law;
					if (bSlim)
					{
						auto Veil = [](double Cover) { return std::min(AirLooks::FilmMost, 1.0 - std::pow(1.0 - Cover, AirLooks::FilmGamma)); };
						Denser = std::max(Denser, Veil(Law) - Veil(Got[K]));
					}
					const double Off = std::fabs(Got[K] - Want);
					if (Off > Worst) { Worst = Off; WorstAt = M.Name + Fmt(" at %.3f of its radius: %.3f against %.3f", AirLooks::CoverRings[K], Got[K], Want); }
					bHeld = bHeld && Off <= 0.02;
				}
			}
			Held += bHeld ? 1 : 0;
		}
		Check(Models >= 20 && Held == Models, "every model's blades cover their disc as BladeCover says, ring by ring, within 0.02 (the four slim ones as measured)",
			Fmt("%.0f of %.0f models; the worst ", Held, Models) + WorstAt);
		Check(Slims == static_cast<int>(Slim.size()) && Denser > 0.0 && Denser <= 0.15, "the four slim-bladed fighters' discs, drawn by BladeCover too, hide at most 0.15 more of the sky than their own blades would",
			Fmt("%.0f models, %.3f more of it at most", static_cast<double>(Slims), Denser));
		Check(std::fabs(AirLooks::BladeCover(0.5, 3) - 0.166) < 0.01 && std::fabs(AirLooks::BladeCover(0.5, 4) - 0.222) < 0.01 && AirLooks::BladeCover(1.0, 3) == 0.0,
			"three blades cover a sixth of the ring half way out, four a third more, none past the tips",
			Fmt("%.3f, %.3f", AirLooks::BladeCover(0.5, 3), AirLooks::BladeCover(0.5, 4)));
	}

	// ---- F2 ----
	std::printf("F2 the film disc\n");
	const AirScrew::DiscMade Film = AirLooks::MakeFilmDisc(B17Radius, 3, Yellow), FilmGrey = AirLooks::MakeFilmDisc(B17Radius, 3, nullptr);
	const AirScrew::DiscMade Soft = AirLooks::MakeSoftDisc(B17Radius, 3);
	{
		const int Round = AirLooks::FilmRound;
		const size_t Rings = 7 + 3;
		Check(Film.Points.size() == Rings * static_cast<size_t>(Round) && Film.Triangles.size() == 2 * Film.Front && Film.Front == static_cast<size_t>(8 * Round * 6),
			"rings at FilmRings and FilmTipRings, FilmRound points about each, both faces, the front ones first",
			Fmt("%.0f points, %.0f triangles a face", static_cast<double>(Film.Points.size()), static_cast<double>(Film.Front / 3)));
		int Most = 0;
		for (const unsigned char A : Film.Alpha) Most = std::max(Most, static_cast<int>(A));
		Check(Most <= static_cast<int>(std::lround(255.0 * AirLooks::FilmMost)) && Most >= 60, "never hides more of the sky than FilmMost (a veil, never a disc)", Fmt("most %.2f", Most / 255.0));
		// (its veil ring by ring as dark on average as the blades cover there through film's contrast)
		std::string Line;
		bool bVeil = true;
		for (int Ring = 1; Ring < 7; ++Ring)
		{
			double Sum = 0.0;
			for (int K = 0; K < Round; ++K) Sum += Film.Alpha[static_cast<size_t>(Ring * Round + K)] / 255.0;
			const double R = AirLooks::FilmRings[Ring];
			const double Cover = AirLooks::BladeCover(R, 3);
			const double Want = std::min(AirLooks::FilmMost, 1.0 - std::pow(1.0 - Cover, AirLooks::FilmGamma));
			Line += Fmt(" %.2f: %.3f (cover %.3f)", R, Sum / Round, Cover);
			bVeil = bVeil && std::fabs(Sum / Round - Want) <= 0.035 && Sum / Round >= Cover;
		}
		Check(bVeil, "the veil as dark as the blades cover the ring, a little darker for film's contrast (FilmGamma)", Line);
		double SweepMean = 0.0;
		for (int K = 0; K < 1200; ++K) SweepMean += AirLooks::FilmSweep(K / 1200.0) / 1200.0;
		Check(std::fabs(SweepMean - 1.0) < 0.005 && std::fabs(AirLooks::FilmSweep(0.0) - AirLooks::FilmSweepHigh) < 1e-9 && std::fabs(AirLooks::FilmSweep(0.5) - AirLooks::FilmSweepLow) < 1e-9,
			"the sweeps: twice as dark at a sweep's middle as between (the two blades' smears in one frame and the one), the veil's mean kept", Fmt("mean %.4f", SweepMean));
		// (no edge: the most a point's alpha differs from the next round its ring, the film disc against the soft disc's)
		auto Edge = [](const AirScrew::DiscMade& D, int About, int FirstRing, int LastRing) {
			int Most2 = 0;
			for (int Ring = FirstRing; Ring <= LastRing; ++Ring)
				for (int K = 0; K < About; ++K)
					Most2 = std::max(Most2, std::abs(static_cast<int>(D.Alpha[static_cast<size_t>(Ring * About + K)]) - static_cast<int>(D.Alpha[static_cast<size_t>(Ring * About + (K + 1) % About)])));
			return Most2 / 255.0;
		};
		const double FilmStep = Edge(Film, Round, 1, 9), SoftStep = Edge(Soft, AirScrew::NearRound, 1, 2);
		Check(FilmStep <= 0.06 && SoftStep >= 3.0 * FilmStep,
			"no edge anywhere round the disc, no blade drawn at speed: no step of over 0.06 between neighbouring points, 6 degrees apart (flyPropSoft's arcs end in an edge: their step in one 7.5 degrees)",
			Fmt("at most %.3f (flyPropSoft's %.3f)", FilmStep, SoftStep));
		bool bTip = true, bGrey = true;
		for (size_t K = 0; K < Film.Points.size(); ++K)
		{
			const bool bTipRing = K >= static_cast<size_t>(7 * Round);
			const unsigned char R = Film.Red[K], G = Film.Green[K], B = Film.Blue[K];
			if (bTipRing) bTip = bTip && R == static_cast<unsigned char>(std::lround(255.0 * std::pow(0xC9 / 255.0, 2.2))) && G > B;
			else bGrey = bGrey && R == AirLooks::FilmRgb[0] && G == AirLooks::FilmRgb[1] && B == AirLooks::FilmRgb[2];
			if (bTipRing) bGrey = bGrey && FilmGrey.Red[K] == AirLooks::FilmRgb[0];
		}
		Check(bGrey && bTip, "the veil mid grey as the airscrews' ink takes it; the tips in their own paint made linear (none painted: grey)",
			Fmt("tips %.0f %.0f %.0f", Film.Red[7 * static_cast<size_t>(Round)], Film.Green[7 * static_cast<size_t>(Round)], Film.Blue[7 * static_cast<size_t>(Round)]));
		Check(AirLooks::MakeFilmDisc(1.7, 4, nullptr).Points.size() == Film.Points.size() && Film.Alpha[0] == 0 && Film.Alpha[Film.Alpha.size() - 1] == 0,
			"soft at the boss and at the tips' edge; any blades, any radius");
		// (the development word's strength: 1 the look measured here, byte for byte; more or less darkens or lightens every
		// point alike, the shape of it kept, never past FilmStrongMost; 0 nothing)
		{
			const AirScrew::DiscMade One = AirLooks::MakeFilmDisc(B17Radius, 3, Yellow, 1.0), Twice = AirLooks::MakeFilmDisc(B17Radius, 3, Yellow, 2.0),
				Half = AirLooks::MakeFilmDisc(B17Radius, 3, Yellow, 0.5), Nothing = AirLooks::MakeFilmDisc(B17Radius, 3, Yellow, 0.0);
			bool bSame = One.Alpha == Film.Alpha && One.Red == Film.Red && One.Triangles == Film.Triangles, bScaled = true, bNone = true;
			int MostTwice = 0;
			for (size_t K = 0; K < One.Alpha.size(); ++K)
			{
				const double Want2 = std::min(AirLooks::FilmStrongMost * 255.0, 2.0 * One.Alpha[K]), WantHalf = 0.5 * One.Alpha[K];
				bScaled = bScaled && std::fabs(Twice.Alpha[K] - Want2) <= 1.5 && std::fabs(Half.Alpha[K] - WantHalf) <= 1.0;
				bNone = bNone && Nothing.Alpha[K] == 0;
				MostTwice = std::max(MostTwice, static_cast<int>(Twice.Alpha[K]));
			}
			Check(bSame && bScaled && bNone && MostTwice <= std::lround(255.0 * AirLooks::FilmStrongMost),
				"its strength (the development word -TheaterAirPropFilmStrength=): 1 the look measured here to the byte, 2 and a half twice and half as dark, 0 nothing",
				Fmt("at 2 the darkest %.2f", MostTwice / 255.0));
		}
	}

	// ---- F3 ----
	std::printf("F3 what is drawn each frame at 30, 40 and 48 frames a second\n");
	std::string BattleH;
	ReadText(Source + "/Battle/AirBattle.h", BattleH);
	const bool bTurns = Count(BattleH, "double ScrewTurns = 1.9;") == 1;
	Check(bTurns, "the scene turns a near airscrew's disc ScrewTurns, 1.9 a second (AirBattle.h)");
	const double Turns = 1.9;
	{
		// (a B-17's Wright R-1820-97 at cruise, 2,000 to 2,300 turns a minute, geared 0.5625 to her airscrew: 1,125 to 1,294;
		// the range 1,000 to 1,300 for any of the battle's airscrews at cruise)
		for (const double Fps : { 27.0, 30.0, 40.0, 48.0 })
		{
			int Still = 0, Jitter = 0, N = 0;
			double Least = 999.0, MostTurn = 0.0;
			for (double Rpm = 1000.0; Rpm <= 1300.0 + 1e-9; Rpm += 5.0)
			{
				const double Seem = SeemingStep(Rpm, 3, Fps);
				Still += std::fabs(Seem) < 8.0 ? 1 : 0;
				Jitter += std::fabs(Seem) > 30.0 ? 1 : 0;
				Least = std::min(Least, Rpm * 6.0 / Fps);
				MostTurn = std::max(MostTurn, Rpm * 6.0 / Fps);
				++N;
			}
			const double Drawn = Turns * 360.0 / Fps;
			std::printf("  at %2.0f fps the true airscrew turns %3.0f to %3.0f degrees a frame: seen still (under 8 degrees a frame) at %2.0f%% of cruise speeds, "
			            "either way at once (over 30) at %2.0f%%, as a sharp blade frozen in every still; the film disc's sweeps turn %.1f degrees a frame\n",
			            Fps, Least, MostTurn, 100.0 * Still / N, 100.0 * Jitter / N, Drawn);
			Check(Least > 120.0 && Drawn <= 30.0 && Drawn >= 8.0,
				Fmt("at %.0f fps: the true turn a frame passes a blade's spacing (strobes); the film disc's sweeps step %.1f degrees, a quarter of the spacing or less, seen to turn", Fps, Drawn));
		}
		// (what the eye sees: the disc over the overcast, the blue sky and the sea, square on at 50 m on the Mac's 55-degree
		// lens across 1,441 pixels, 1,383 pixels a radian: 49 pixels across the disc's radius)
		const double Scale = 1383.0 / 50.0;
		const int Size = 110;
		const double C0 = Size / 2.0;
		// (WantMac: the least the Mac should show, MacShare being measured over the overcast, where the filmic curve's shoulder
		// flattens most; over the blue sky the veil is near the sky's own brightness and shows chiefly as a greyer, less blue
		// disc, so 4 levels there, and half as much again as the soft disc that Brian's bomb-run stills show only faintly.
		// WantOver: the film disc against the soft one, which over the sea at Midway already reads.)
		struct Back { const char* Name; const double* Sky; double WantMac; double WantOver; };
		const Back Backs[] = { { "the overcast", Overcast, 8.0, 1.5 }, { "the blue sky", BlueSky, 4.0, 1.5 }, { "the sea", Sea, 3.0, 1.0 } };
		for (const Back& Bk : Backs)
		{
			Picture Before(Size, Size, Bk.Sky), After(Size, Size, Bk.Sky);
			LayFlat(Before, Soft, C0, C0, Scale, 0.0);
			LayFlat(After, Film, C0, C0, Scale, 0.0);
			const Seen Was = SeenOf(Before, Bk.Sky, C0, C0, Scale, B17Radius, 0.3, 0.98), Now = SeenOf(After, Bk.Sky, C0, C0, Scale, B17Radius, 0.3, 0.98);
			std::printf("  over %s: the soft disc %.1f levels off it on average (the Mac's about %.1f), %.0f%% of it 4 levels or more; the film disc %.1f (about %.1f), %.0f%%; darkest %.0f, lightest %.0f\n",
			            Bk.Name, Was.Mean, Was.Mean * MacShare, 100.0 * Was.Moved4, Now.Mean, Now.Mean * MacShare, 100.0 * Now.Moved4, Now.Darkest, Now.Lightest);
			Check(Now.Mean * MacShare >= Bk.WantMac && Now.Mean >= Bk.WantOver * Was.Mean && Now.Moved4 >= 0.8,
				std::string("in a still over ") + Bk.Name + Fmt(": the whole disc seen (%.0f levels or more on the Mac, %.1f times the soft disc's or more, most of it 4 or more)", Bk.WantMac, Bk.WantOver),
				Fmt("%.1f levels (the soft disc's %.1f), %.0f%% of it", Now.Mean * MacShare, Was.Mean * MacShare, 100.0 * Now.Moved4));
			if (Bk.Sky == Overcast)
			{
				Check(Now.Darkest >= 165.0, "over the overcast never dark: no pixel under sRGB 165 (the sky 215; the smear of flyPropSpin went to near black)", Fmt("darkest %.0f", Now.Darkest));
			}
		}
		// (frame by frame at 30, 40 and 48 fps over the overcast: its turn seen, each frame a still with no blade)
		for (const double Fps : { 30.0, 40.0, 48.0 })
		{
			const double Step = 2.0 * Pi * Turns / Fps;
			double Change = 0.0, Least = 1e9;
			Picture Was(Size, Size, Overcast);
			LayFlat(Was, Film, C0, C0, Scale, 0.0);
			for (int F = 1; F <= 8; ++F)
			{
				Picture Now(Size, Size, Overcast);
				LayFlat(Now, Film, C0, C0, Scale, Step * F);
				const double C = ChangeOf(Was, Now, C0, C0, Scale, B17Radius, 0.3, 0.98);
				Change += C / 8.0;
				Least = std::min(Least, C);
				Was = Now;
			}
			Check(Least * MacShare >= 1.0 && Change * MacShare <= 12.0, Fmt("at %.0f fps its sweeps seen to move every frame over the overcast (1 level or more on the Mac, not a flicker)", Fps),
				Fmt("%.1f levels a frame on average (the Mac's about %.1f), the least %.1f", Change, Change * MacShare, Least));
		}
	}

	// ---- F4 ----
	std::printf("F4 a stopped engine's feathered blades\n");
	{
		const AirLooks::Coloured Old = BladesOfCopy(B17Radius, 3), New = AirLooks::MakeFeathered(B17Radius, 3, Yellow), Plain = AirLooks::MakeFeathered(B17Radius, 3, nullptr);
		// (every point of the old blades a point of the new; every new point on the old outline: between two old points of
		// its face and side, on the straight edge)
		auto Has = [](const AirLooks::Coloured& C, const double P[3]) {
			for (int K = 0; K < C.Count(); ++K)
				if (std::fabs(C.Points[static_cast<size_t>(K) * 3] - P[0]) < 1e-9 && std::fabs(C.Points[static_cast<size_t>(K) * 3 + 1] - P[1]) < 1e-9 && std::fabs(C.Points[static_cast<size_t>(K) * 3 + 2] - P[2]) < 1e-9) return true;
			return false;
		};
		bool bKept = true;
		for (int K = 0; K < Old.Count(); ++K) bKept = bKept && Has(New, &Old.Points[static_cast<size_t>(K) * 3]);
		Check(bKept && New.Count() == Old.Count() + 3 * 2 * 4 && New.Triangles.size() == Old.Triangles.size() + 3 * 2 * 12,
			"the still blades of before point for point, cut once more where the tips' paint begins (one more step of each face)",
			Fmt("%.0f points against %.0f", New.Count(), Old.Count()));
		bool bTip = true, bBody = true;
		for (int K = 0; K < New.Count(); ++K)
		{
			const double Y = New.Points[static_cast<size_t>(K) * 3 + 1], Z = New.Points[static_cast<size_t>(K) * 3 + 2];
			const double R = std::hypot(Y, Z) / B17Radius;
			const bool bYellow = New.Rgb[static_cast<size_t>(K) * 3] == 0xC9;
			if (R > AirLooks::FeatherTipFrom + 0.01) bTip = bTip && bYellow;
			if (R < AirLooks::FeatherTipFrom - 0.01) bBody = bBody && !bYellow && New.Rgb[static_cast<size_t>(K) * 3] == AirLooks::FeatherRgb[0];
			bBody = bBody && Plain.Rgb[static_cast<size_t>(K) * 3] == AirLooks::FeatherRgb[0];
		}
		Check(bTip && bBody, "the tips in their paint from FeatherTipFrom out (the finer B-17's yellow, 0.934 to 1.0 of the radius), the blade in its grey; unpainted tips grey");
		std::string Battle;
		ReadText(Source + "/Battle/AirBattle.cpp", Battle);
		// (item 122, flyEngineOut: the same line with the run down before the stop. With nothing told of a run down, the
		// row off, RunDown is 0: still at once at its own angle, as the line of before had it; a dead engine not
		// feathered windmills, as before.)
		Check(Count(Battle, "const double RunDown = bDead && DeadNth < P.DeadTurned.size() ? P.DeadTurned[DeadNth] : 0.0;") == 1
			&& Count(Battle, "const bool bStill = bDead && P.bFeathered && RunDown >= 0.0;") == 1
			&& Count(Battle, "const double Own = bStill ? (RunDown > 0.0 ? FMath::Fmod(Turning->Phase + RunDown, 360.0) : Turning->Phase)") == 1
			&& Count(Battle, ": bDead && !P.bFeathered ? FMath::Fmod(RealT * Turns * 0.45 * 360.0 + Turning->Phase, 360.0) : Angle;") == 1,
			"a feathered engine's blades stand still at its own angle every frame, its turning disc hidden (the scene's own line)");
	}

	// ---- F5 ----
	std::printf("F5 the game's side, read from its source\n");
	{
		std::string Live, Ship, State, Battle, Head;
		const bool bRead = ReadText(Source + "/Battle/LandLive.cpp", Live) && ReadText(Source + "/Release2Ship.cpp", Ship) && ReadText(Source + "/Battle/AirBattleState.h", State)
			&& ReadText(Source + "/Battle/AirBattle.cpp", Battle) && ReadText(Source + "/Battle/AirBattle.h", Head);
		Check(bRead, "the source read");
		Check(Count(Live, "{ TEXT(\"flyPropFilm\"), TEXT(\"") == 1 && Count(Live, "TEXT(\"TheaterAirNoPropFilm\"), false, TEXT(\"TheaterAirPropFilm\") },") == 1
				&& Count(Live, "RuleKey.StartsWith(TEXT(\"fly\")") == 1,
			"its row on the Battle rules card, off unless shipped, its two launch words; never sent to the land rules (its key begins \"fly\")");
		Check(Count(Ship, "{ TEXT(\"flyPropFilm\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyPropFilm\"), true,") == 1, "shipped ON (Release2Ship.cpp)");
		Check(Count(State, "int PropFilmOn = -1;") == 1 && Count(Head, "bool PropFilmOn();") == 1 && Count(Battle, "FLandLive::RuleNow(TEXT(\"flyPropFilm\"))") == 1
				&& Count(Battle, "State->PropFilmOn = DiscInk && FLandLive::RuleNow(TEXT(\"flyPropFilm\")) ? 1 : 0;") == 1,
			"read once a battle into the battle's own state (needs the airscrews' ink, as flyPropSoft)");
		Check(Count(State, "double PropFilmStrength = 1.0;") == 1 && Count(Battle, "FParse::Value(FCommandLine::Get(), TEXT(\"TheaterAirPropFilmStrength=\"), FilmStrength);") == 1
				&& Count(Battle, "State->PropFilmStrength = FMath::Clamp(static_cast<double>(FilmStrength), 0.0, AirLooks::FilmStrengthMost);") == 1,
			"its strength 1 unless the development word gives another, read with the row");
		Check(Count(Battle, "const bool bFilm = PropFilmOn();") == 1
				&& Count(Battle, "AirParts::LayDisc(AirLooks::MakeFilmDisc(Screw.Radius, Screw.Blades, Screw.Tip.A > 0 ? FilmTip : nullptr, State->PropFilmStrength), FVector::ZeroVector, Points, Triangles, Normals, Colours);") == 1
				&& Count(Battle, "const AirLooks::Coloured Feathered = AirLooks::MakeFeathered(Screw.Radius, Screw.Blades, Screw.Tip.A > 0 ? Tip : nullptr);") == 1
				&& Count(Battle, "AirParts::StoppedScrew(Screw, bFilm, Points, Triangles, Normals, Colours);") == 1,
			"on: the near disc laid as film shows it, the feathered blades with their tips");
		// (off: every line of before still there, each once, so the scene draws what it drew)
		Check(Count(Battle, "AirParts::LayDisc(AirLooks::MakeSoftDisc(Screw.Radius, Screw.Blades), FVector::ZeroVector, Points, Triangles, Normals, Colours);") == 1
				&& Count(Battle, "AirParts::DiscOf(Screw.Radius, Screw.Blades, Points, Triangles, Normals, Colours, bSmear);") == 1
				&& Count(Battle, "AirParts::LayDisc(AirScrew::MakeTipArcs(Screw.Radius, Screw.Blades, Tip), FVector::ZeroVector, Points, Triangles, Normals, Colours);") == 1
				&& Count(Battle, "\t\t\tBladesOf(Screw.Radius, Screw.Blades, Points, Triangles, Normals, Colours);") == 1
				&& Count(Battle, "if (bTips && !bFilm)") == 1 && Count(Battle, "else if (bSoft)") == 1,
			"off: flyPropSoft's disc, DiscOf, the tips' arcs and the still blades as before (the tips' arcs not laid over the film disc)");
		Check(Count(Battle, "const double Steps[4] = { 0.12, 0.45, 0.8, 1.0 };") == 1 && Count(Battle, "const double Chords[4] = { 0.15, 0.16, 0.12, 0.07 };") == 1
				&& Count(Battle, "Colours.Add(FColor(38, 38, 40, 255));") == 1,
			"F4's copy of the still blades is the source's (steps, chords, grey)");
		Check(Count(Battle, "if (bSmear || bSoft || bFilm || (State && State->PropBlurOn == 1))") == 1 && Count(Battle, "else if (State && State->PropFilmOn == 1)") == 1,
			"sorted against the clouds as the other airscrews are, its own row on alone too");
	}

	// ---- pictures ----
	if (!Shots.empty())
	{
		std::filesystem::create_directories(Shots);
		// Frame by frame: six frames a row. The soft disc at 40 fps; the film disc at 30, 40 and 48 fps; over the sea; and a
		// sharp blade drawn at its true angle at 1,250 turns a minute and 40 fps, as a still airscrew's blades are.
		const double Scale = 1383.0 / 50.0;
		const int Cell = 104;
		const int Rows = 6, Cols = 6;
		const double White[3] = { Lin(250), Lin(248), Lin(242) };
		Picture Sheet(Cols * Cell, Rows * Cell, White);
		for (int Row = 0; Row < Rows; ++Row)
		{
			const double Fps = Row == 1 ? 30.0 : Row == 3 ? 48.0 : 40.0;
			for (int Col = 0; Col < Cols; ++Col)
			{
				Picture P(Cell - 4, Cell - 4, Row == 4 ? Sea : Overcast);
				const double C0 = (Cell - 4) / 2.0;
				if (Row == 5)
				{
					const double Turn = 2.0 * Pi * 1250.0 / 60.0 / Fps * Col;
					LayBladesFlat(P, BladesOfCopy(B17Radius, 3), C0, C0, Scale, Turn, 1.5);
				}
				else
				{
					LayFlat(P, Row == 0 ? Soft : Film, C0, C0, Scale, 2.0 * Pi * Turns / Fps * Col);
				}
				Sheet.Paste(P, Col * Cell + 2, Row * Cell + 2);
			}
		}
		Sheet.Save(Shots + "/film-frames.ppm");
		// The angle each frame: the true airscrew's seeming step by its speed, at 30, 40 and 48 fps, and the film disc's.
		{
			std::ofstream Csv(Shots + "/angles.csv");
			Csv << "rpm,fps30,fps40,fps48\n";
			for (double Rpm = 900.0; Rpm <= 1400.0 + 1e-9; Rpm += 2.0)
				Csv << Rpm << "," << SeemingStep(Rpm, 3, 30.0) << "," << SeemingStep(Rpm, 3, 40.0) << "," << SeemingStep(Rpm, 3, 48.0) << "\n";
			Csv << "drawn," << Turns * 360.0 / 30.0 << "," << Turns * 360.0 / 40.0 << "," << Turns * 360.0 / 48.0 << "\n";
		}
		// The finer B-17 from behind and above her left wing, about 45 m off, her engine 2 stopped and feathered, as in
		// Brian's dead engine still (bremen-b17-10): her own near mesh, blades and blur disc taken out as TakeScrews takes
		// them, each airscrew's disc at its hub. Before: the soft disc (flyPropSoft) and the still blades of before; after:
		// the film disc and the feathered blades with their tips. Two frames each at 40 fps.
		Model B17;
		if (ReadModel(Content + "/Models/B17Fine.json", B17) && B17.Screws.Screws.size() == 4)
		{
			// (the model's own frame: her nose toward +X, her port wing toward -Y, up +Z; her box's middle as the scene's)
			double Lo[3] = { 1e9, 1e9, 1e9 }, Hi[3] = { -1e9, -1e9, -1e9 };
			for (const AirScrew::Vec3& P : B17.Points)
			{
				Lo[0] = std::min(Lo[0], P.X); Lo[1] = std::min(Lo[1], P.Y); Lo[2] = std::min(Lo[2], P.Z);
				Hi[0] = std::max(Hi[0], P.X); Hi[1] = std::max(Hi[1], P.Y); Hi[2] = std::max(Hi[2], P.Z);
			}
			const double Mid[3] = { (Lo[0] + Hi[0]) / 2.0, (Lo[1] + Hi[1]) / 2.0, (Lo[2] + Hi[2]) / 2.0 };
			const std::vector<bool> Marks = AirScrew::BladeDecals(B17.Points, B17.Paints, B17.Are, B17.Triangles, B17.Screws.Screws);
			auto IsBlur = [&](int P) { return P >= 0 && static_cast<size_t>(P) < B17.Paints.size() && B17.Are.IsBlur(B17.Paints[static_cast<size_t>(P)]); };
			std::vector<double> PaintLight;
			for (const std::string& Hex : B17.Colours)
			{
				const unsigned long V = std::strtoul(Hex.c_str(), nullptr, 16);
				PaintLight.insert(PaintLight.end(), { Lin((V >> 16) & 0xFF), Lin((V >> 8) & 0xFF), Lin(V & 0xFF) });
			}
			// (the eye: behind, to her left and above, looking at her inner engines; the Mac's 55-degree lens)
			const int W = 960, H = 600;
			const double Eye[3] = { Mid[0] - 40.0, Mid[1] - 13.0, Mid[2] + 9.0 }, At[3] = { Mid[0] + 5.0, Mid[1] - 1.0, Mid[2] };
			double F[3] = { At[0] - Eye[0], At[1] - Eye[1], At[2] - Eye[2] };
			const double FL = std::sqrt(F[0] * F[0] + F[1] * F[1] + F[2] * F[2]);
			for (double& V : F) V /= FL;
			double Rt[3] = { -F[1], F[0], 0.0 }; // (up x forward: her right on the right)
			const double RL = std::sqrt(Rt[0] * Rt[0] + Rt[1] * Rt[1]);
			Rt[0] /= RL; Rt[1] /= RL;
			const double Up[3] = { F[1] * Rt[2] - F[2] * Rt[1], F[2] * Rt[0] - F[0] * Rt[2], F[0] * Rt[1] - F[1] * Rt[0] };
			const double Focal = W / 2.0 / std::tan(27.5 * Pi / 180.0);
			auto Project = [&](const double P[3], double& X, double& Y, double& Z) {
				const double D[3] = { P[0] - Eye[0], P[1] - Eye[1], P[2] - Eye[2] };
				Z = D[0] * F[0] + D[1] * F[1] + D[2] * F[2];
				X = W / 2.0 + Focal * (D[0] * Rt[0] + D[1] * Rt[1] + D[2] * Rt[2]) / Z;
				Y = H / 2.0 - Focal * (D[0] * Up[0] + D[1] * Up[1] + D[2] * Up[2]) / Z;
			};
			const double Sun[3] = { 0.25, 0.3, 0.92 };
			auto LightOf = [&](const AirScrew::Vec3& N) {
				const double L = std::sqrt(N.X * N.X + N.Y * N.Y + N.Z * N.Z);
				const double D = L > 1e-9 ? std::max(0.0, (N.X * Sun[0] + N.Y * Sun[1] + N.Z * Sun[2]) / L) : 0.5;
				return 2.0 * (0.45 + 0.55 * D);
			};
			// (which airscrew is engine 2's: her sockets' engine.2 is her port inner, at -3.06 m across)
			int Dead = 0;
			for (size_t K = 0; K < B17.Screws.Screws.size(); ++K)
				if (std::fabs(B17.Screws.Screws[K].Hub.Y + 3.06) < std::fabs(B17.Screws.Screws[static_cast<size_t>(Dead)].Hub.Y + 3.06)) Dead = static_cast<int>(K);
			for (int Pass = 0; Pass < 4; ++Pass)
			{
				const bool bAfter = Pass >= 2;
				const double Turn = 2.0 * Pi * Turns / 40.0 * (Pass % 2) + 0.4;
				const double SkyTop[3] = { Lin(226), Lin(228), Lin(232) };
				Picture P(W, H, SkyTop);
				for (int Py = 0; Py < H; ++Py)
					for (int Px = 0; Px < W; ++Px)
					{
						const double T = Py / static_cast<double>(H);
						const double Lv[3] = { 226.0 - 16.0 * T, 228.0 - 15.0 * T, 232.0 - 14.0 * T };
						for (int K = 0; K < 3; ++K) P.Rgb[(static_cast<size_t>(Py) * W + static_cast<size_t>(Px)) * 3 + static_cast<size_t>(K)] = Lin(Lv[K]);
					}
				for (size_t T = 0; T + 2 < B17.Triangles.size(); T += 3)
				{
					const size_t Tri = T / 3;
					const int A = B17.Triangles[T], B = B17.Triangles[T + 1], C = B17.Triangles[T + 2];
					if (B17.Screws.BladeTriangle[Tri] || (IsBlur(A) && IsBlur(B) && IsBlur(C)) || (!Marks.empty() && Marks[Tri])) continue;
					double X[3], Y[3], Z[3], Col[3][3], Al[3] = { 1.0, 1.0, 1.0 };
					const int Corner[3] = { A, B, C };
					bool bBehind = false;
					for (int K = 0; K < 3; ++K)
					{
						const AirScrew::Vec3& Q = B17.Points[static_cast<size_t>(Corner[K])];
						const double Pt[3] = { Q.X, Q.Y, Q.Z };
						Project(Pt, X[K], Y[K], Z[K]);
						bBehind = bBehind || Z[K] < 1.0;
						const int Paint = static_cast<size_t>(Corner[K]) < B17.Paints.size() ? B17.Paints[static_cast<size_t>(Corner[K])] : 0;
						const double Lit = static_cast<size_t>(Corner[K]) < B17.Facings.size() ? LightOf(B17.Facings[static_cast<size_t>(Corner[K])]) : 1.0;
						for (int J = 0; J < 3; ++J)
							Col[K][J] = (static_cast<size_t>(Paint) * 3 + static_cast<size_t>(J) < PaintLight.size() ? PaintLight[static_cast<size_t>(Paint) * 3 + static_cast<size_t>(J)] : 0.1) * Lit;
					}
					if (!bBehind) P.Lay(X, Y, Z, Col, Al, true);
				}
				// (each airscrew at its hub, square to its shaft: the dead one's blades standing, feathered)
				for (size_t Screw = 0; Screw < B17.Screws.Screws.size(); ++Screw)
				{
					const AirScrew::Screw& S = B17.Screws.Screws[Screw];
					auto Place = [&](double Ya, double Za, double Xa, double Spin, double& X, double& Y, double& Z) {
						const double Yr = Ya * std::cos(Spin) - Za * std::sin(Spin), Zr = Ya * std::sin(Spin) + Za * std::cos(Spin);
						const double Pt[3] = { S.Hub.X + Xa, S.Hub.Y + Yr, S.Hub.Z + Zr };
						Project(Pt, X, Y, Z);
					};
					if (static_cast<int>(Screw) == Dead)
					{
						const AirLooks::Coloured Bl = bAfter ? AirLooks::MakeFeathered(S.Radius, S.Blades, Yellow) : BladesOfCopy(S.Radius, S.Blades);
						for (size_t T = 0; T + 2 < Bl.Triangles.size(); T += 3)
						{
							double X[3], Y[3], Z[3], Col[3][3], Al[3] = { 1.0, 1.0, 1.0 };
							for (int K = 0; K < 3; ++K)
							{
								const size_t I = static_cast<size_t>(Bl.Triangles[T + static_cast<size_t>(K)]);
								Place(Bl.Points[I * 3 + 1], Bl.Points[I * 3 + 2], Bl.Points[I * 3], 0.35, X[K], Y[K], Z[K]);
								const AirScrew::Vec3 N{ Bl.Normals[I * 3], Bl.Normals[I * 3 + 1], Bl.Normals[I * 3 + 2] };
								for (int J = 0; J < 3; ++J) Col[K][J] = Lin(Bl.Rgb[I * 3 + static_cast<size_t>(J)]) * LightOf(N);
							}
							P.Lay(X, Y, Z, Col, Al, true);
						}
						continue;
					}
					const AirScrew::DiscMade& D = bAfter ? Film : Soft;
					std::vector<AirScrew::DiscMade> Arcs;
					if (!bAfter) Arcs.push_back(AirScrew::MakeTipArcs(S.Radius, S.Blades, Yellow)); // (flyPropBlur's tips' arcs, laid over the soft disc)
					std::vector<const AirScrew::DiscMade*> Layers = { &D };
					for (const AirScrew::DiscMade& Arc : Arcs) Layers.push_back(&Arc);
					for (const AirScrew::DiscMade* L : Layers)
						for (size_t T = 0; T + 2 < L->Front; T += 3)
						{
							double X[3], Y[3], Z[3], Col[3][3], Al[3];
							for (int K = 0; K < 3; ++K)
							{
								const size_t I = static_cast<size_t>(L->Triangles[T + static_cast<size_t>(K)]);
								Place(L->Points[I].Y * S.Radius / B17Radius, L->Points[I].Z * S.Radius / B17Radius, 0.0, Turn + 0.9 * static_cast<double>(Screw), X[K], Y[K], Z[K]);
								Col[K][0] = L->Red[I] / 255.0;
								Col[K][1] = L->Green[I] / 255.0;
								Col[K][2] = L->Blue[I] / 255.0;
								Al[K] = L->Alpha[I] / 255.0;
							}
							P.Lay(X, Y, Z, Col, Al, false);
						}
				}
				P.Save(Shots + std::string("/b17-dead-engine-") + (bAfter ? "after" : "before") + (Pass % 2 ? "-frame2" : "-frame1") + ".ppm");
			}
			std::printf("  pictures: %s (film-frames.ppm, angles.csv, b17-dead-engine-*.ppm; engine 2 is her airscrew %d)\n", Shots.c_str(), Dead);
		}
		else
		{
			Check(false, "B17Fine.json read for her pictures");
		}
	}

	std::printf("air_prop_film_test: %d failed\n", Bad);
	return Bad == 0 ? 0 : 1;
}
