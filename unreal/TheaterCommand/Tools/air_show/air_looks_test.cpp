// The aircraft's looks of 11 December 2026 (Brian's raid of 10 December on his Play build; Battle/AirLooks.h), each
// behind its row of the Battle rules card. Usage:
//   air_looks_test <Source/TheaterCommand> <Content> [picture folder] [painting.rgba width height]
// Checks:
//   L1 "Airscrews a soft blur close to" (flyPropSoft): the near disc is MakeDisc's near disc point for point, mid grey
//      (never the smear's near black), never hides more than SoftMost of what is behind it, its arcs strongest just
//      behind each blade and its turn seen from one frame to the next (ScrewTurns 1.9 a second, 60 frames); the far
//      meshes' blur triangles (BlurOnly) are all among those the far strip drops (StripScrews), and the finer B-17's
//      near and far meshes have them (her four solid discs of 10 December).
//   L2 "Nose art painted on the skin" (flyNoseArtSkin): every panel of panels.json and panels-fine.json painted from a
//      picture half clear: its cells about NoseArtCellM across, each facing out as its panel's triangle does, the clear
//      half left out, the painted half the picture's colour, and the cells' count bounded.
//   L3 "Bullet holes on every aircraft near you" (flyHitSkin): each kind of strike laid over a skin, its soot darker than
//      the paint and drawn out toward the tail, its torn metal bright, its hole near black, every point over the skin.
//   L4 "Wing marks lie on the skin" (flyMarkFit): every flat mark of every aircraft in Content/Models laid on its skin:
//      before, how far its rim stood off the skin (the Spitfire's upper roundel 6 cm at the leading edge); after, every
//      point that has skin under it within MaxLiftM and its layer of the skin, and how many have none (an overhang).
//   L4c A number stands clear of the star, cross or roundel beside it on every aircraft in Content/Models, the star with its
//      bars, for every number to 99 (the Wildcat's stood in her star's bar: AIR-SCENE.md item 137).
//   L5 The game's side read from its source (it cannot be built here): each row's key, card line and launch words, its
//      ship line ON, read once a battle into the state, and the lines that draw it behind the row; and the plain bug fix
//      for Sweden's crowns (the battle wears the close marks, the crowns edged in black, under the wings before 1945).
// With a picture folder: PPM pictures of the discs, the strikes and a painted panel (Tools/air_show/air_looks_pictures.py
// turns them into the before and after sheets).
#include "Battle/AirLooks.h"
#include "Battle/AirNoseArt.h"
#include "Battle/AirScrew.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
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

	std::string Fmt(const char* F, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Buf[256];
		std::snprintf(Buf, sizeof(Buf), F, A, B, C, D);
		return Buf;
	}

	int Count(const std::string& Text, const std::string& What)
	{
		int N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + What.size())) ++N;
		return N;
	}

	// ---- a small JSON reader, enough for the models' files ----
	struct Json
	{
		enum Kind { Null, Bool, Number, String, Array, Object } Is = Null;
		double N = 0.0;
		bool B = false;
		std::string S;
		std::vector<Json> A;
		std::vector<std::string> Keys; // (an object's keys and their values side by side: a pair cannot hold Json yet)
		std::vector<Json> Values;
		const Json* Get(const std::string& Key) const
		{
			for (size_t K = 0; K < Keys.size(); ++K) if (Keys[K] == Key) return &Values[K];
			return nullptr;
		}
	};
	struct Reader
	{
		const char* P;
		const char* End;
		void Space() { while (P < End && (*P == ' ' || *P == '\n' || *P == '\r' || *P == '\t')) ++P; }
		bool Value(Json& Out)
		{
			Space();
			if (P >= End) return false;
			if (*P == '{')
			{
				Out.Is = Json::Object;
				++P;
				Space();
				if (P < End && *P == '}') { ++P; return true; }
				for (;;)
				{
					Json Key;
					if (!Value(Key) || Key.Is != Json::String) return false;
					Space();
					if (P >= End || *P != ':') return false;
					++P;
					Json Item;
					if (!Value(Item)) return false;
					Out.Keys.push_back(Key.S);
					Out.Values.push_back(std::move(Item));
					Space();
					if (P < End && *P == ',') { ++P; continue; }
					if (P < End && *P == '}') { ++P; return true; }
					return false;
				}
			}
			if (*P == '[')
			{
				Out.Is = Json::Array;
				++P;
				Space();
				if (P < End && *P == ']') { ++P; return true; }
				for (;;)
				{
					Json Item;
					if (!Value(Item)) return false;
					Out.A.push_back(std::move(Item));
					Space();
					if (P < End && *P == ',') { ++P; continue; }
					if (P < End && *P == ']') { ++P; return true; }
					return false;
				}
			}
			if (*P == '"')
			{
				Out.Is = Json::String;
				++P;
				while (P < End && *P != '"')
				{
					if (*P == '\\' && P + 1 < End) { Out.S.push_back(P[1]); P += 2; continue; }
					Out.S.push_back(*P++);
				}
				++P;
				return true;
			}
			if (End - P >= 4 && std::string(P, 4) == "true") { Out.Is = Json::Bool; Out.B = true; P += 4; return true; }
			if (End - P >= 5 && std::string(P, 5) == "false") { Out.Is = Json::Bool; P += 5; return true; }
			if (End - P >= 4 && std::string(P, 4) == "null") { P += 4; return true; }
			char* Next = nullptr;
			Out.N = std::strtod(P, &Next);
			if (Next == P) return false;
			Out.Is = Json::Number;
			P = Next;
			return true;
		}
	};
	bool Parse(const std::string& Text, Json& Out)
	{
		Reader R{ Text.data(), Text.data() + Text.size() };
		return R.Value(Out);
	}
	std::vector<double> Numbers(const Json* J)
	{
		std::vector<double> Out;
		if (J) for (const Json& E : J->A) Out.push_back(E.N);
		return Out;
	}

	using AirLooks::Vec3;
	Vec3 Sub(const Vec3& A, const Vec3& B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
	Vec3 Add(const Vec3& A, const Vec3& B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
	Vec3 Mul(const Vec3& A, double K) { return { A.X * K, A.Y * K, A.Z * K }; }
	double Dot(const Vec3& A, const Vec3& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	Vec3 Cross(const Vec3& A, const Vec3& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
	double Len(const Vec3& A) { return std::sqrt(Dot(A, A)); }
	Vec3 Unit(const Vec3& A) { const double L = Len(A); return L > 1e-12 ? Mul(A, 1.0 / L) : Vec3{ 0.0, 0.0, 1.0 }; }

	/** How far P stands off the skin along Out (its nearest face along the line within Reach, facing its way); false none. */
	bool OffSkin(const Vec3& P, const Vec3& Out, const std::vector<Vec3>& Skin, const std::vector<Vec3>& Facings, const std::vector<int>& Tris, const std::vector<int>& Near,
	             double Reach, double& Off)
	{
		bool bFound = false;
		double Best = Reach;
		for (const int T : Near)
		{
			const Vec3 &A = Skin[static_cast<size_t>(Tris[static_cast<size_t>(T)])], &B = Skin[static_cast<size_t>(Tris[static_cast<size_t>(T) + 1])],
			           &C = Skin[static_cast<size_t>(Tris[static_cast<size_t>(T) + 2])];
			const Vec3 F = Add(Facings[static_cast<size_t>(Tris[static_cast<size_t>(T)])], Add(Facings[static_cast<size_t>(Tris[static_cast<size_t>(T) + 1])], Facings[static_cast<size_t>(Tris[static_cast<size_t>(T) + 2])]));
			if (Dot(F, Out) <= 0.0) continue;
			const Vec3 E1 = Sub(B, A), E2 = Sub(C, A), Q0 = Cross(Out, E2);
			const double Det = Dot(E1, Q0);
			if (std::fabs(Det) < 1e-14) continue;
			const Vec3 S = Sub(P, A);
			const double U = Dot(S, Q0) / Det;
			if (U < 0.0 || U > 1.0) continue;
			const Vec3 Q = Cross(S, E1);
			const double V = Dot(Out, Q) / Det;
			if (V < 0.0 || U + V > 1.0) continue;
			const double H = Dot(E2, Q) / Det;
			if (std::fabs(H) < Best) { Best = std::fabs(H); Off = -H; bFound = true; }
		}
		return bFound;
	}

	// ---- pictures: a small painter of coloured triangles over a background, PPM out ----
	struct Picture
	{
		int W = 0, H = 0;
		std::vector<double> Rgb; // light (linear), 0 to 1
		Picture(int InW, int InH, double R, double G, double B) : W(InW), H(InH), Rgb(static_cast<size_t>(InW * InH * 3))
		{
			for (int K = 0; K < W * H; ++K) { Rgb[static_cast<size_t>(K) * 3] = R; Rgb[static_cast<size_t>(K) * 3 + 1] = G; Rgb[static_cast<size_t>(K) * 3 + 2] = B; }
		}
		/** A triangle in pixels, its corners' colours as light and alphas, laid over what is there. */
		void Lay(const double X[3], const double Y[3], const double C[3][3], const double Al[3])
		{
			const int X0 = std::max(0, static_cast<int>(std::floor(std::min({ X[0], X[1], X[2] })))), X1 = std::min(W - 1, static_cast<int>(std::ceil(std::max({ X[0], X[1], X[2] }))));
			const int Y0 = std::max(0, static_cast<int>(std::floor(std::min({ Y[0], Y[1], Y[2] })))), Y1 = std::min(H - 1, static_cast<int>(std::ceil(std::max({ Y[0], Y[1], Y[2] }))));
			const double D = (Y[1] - Y[2]) * (X[0] - X[2]) + (X[2] - X[1]) * (Y[0] - Y[2]);
			if (std::fabs(D) < 1e-12) return;
			for (int Py = Y0; Py <= Y1; ++Py)
				for (int Px = X0; Px <= X1; ++Px)
				{
					const double Cx = Px + 0.5, Cy = Py + 0.5;
					const double L0 = ((Y[1] - Y[2]) * (Cx - X[2]) + (X[2] - X[1]) * (Cy - Y[2])) / D;
					const double L1 = ((Y[2] - Y[0]) * (Cx - X[2]) + (X[0] - X[2]) * (Cy - Y[2])) / D;
					const double L2 = 1.0 - L0 - L1;
					if (L0 < 0.0 || L1 < 0.0 || L2 < 0.0) continue;
					const double A = L0 * Al[0] + L1 * Al[1] + L2 * Al[2];
					for (int K = 0; K < 3; ++K)
					{
						double& Into = Rgb[(static_cast<size_t>(Py) * static_cast<size_t>(W) + static_cast<size_t>(Px)) * 3 + static_cast<size_t>(K)];
						const double Col = L0 * C[0][K] + L1 * C[1][K] + L2 * C[2][K];
						Into = Into * (1.0 - A) + Col * A;
					}
				}
		}
		double Level(int Px, int Py, int K) const // (sRGB 0 to 255)
		{
			return 255.0 * std::pow(std::clamp(Rgb[(static_cast<size_t>(Py) * static_cast<size_t>(W) + static_cast<size_t>(Px)) * 3 + static_cast<size_t>(K)], 0.0, 1.0), 1.0 / 2.2);
		}
		void Save(const std::string& Path) const
		{
			std::ofstream Out(Path, std::ios::binary);
			Out << "P6\n" << W << " " << H << "\n255\n";
			for (int Py = 0; Py < H; ++Py)
				for (int Px = 0; Px < W; ++Px)
					for (int K = 0; K < 3; ++K) Out.put(static_cast<char>(static_cast<unsigned char>(std::lround(Level(Px, Py, K)))));
		}
	};

	/** A disc (DiscMade) seen square on, Scale pixels a metre about (Cx, Cy), turned Turn radians; its colour bytes taken
	 * as light as the airscrews' ink takes them (M_Highlight: unmade) or made linear (bPaint: the aircraft's own ink). */
	void LayDisc(Picture& P, const AirScrew::DiscMade& D, double Cx, double Cy, double Scale, double Turn, bool bPaint, bool bOpaque)
	{
		for (size_t T = 0; T + 2 < D.Front; T += 3)
		{
			double X[3], Y[3], C[3][3], Al[3];
			for (int K = 0; K < 3; ++K)
			{
				const size_t I = static_cast<size_t>(D.Triangles[T + static_cast<size_t>(K)]);
				const double Ya = D.Points[I].Y, Za = D.Points[I].Z;
				X[K] = Cx + Scale * (Ya * std::cos(Turn) - Za * std::sin(Turn));
				Y[K] = Cy - Scale * (Ya * std::sin(Turn) + Za * std::cos(Turn));
				const unsigned char Bytes[3] = { D.Red[I], D.Green[I], D.Blue[I] };
				for (int J = 0; J < 3; ++J) C[K][J] = bPaint ? std::pow(Bytes[J] / 255.0, 2.2) : Bytes[J] / 255.0;
				Al[K] = bOpaque ? 1.0 : D.Alpha[I] / 255.0;
			}
			P.Lay(X, Y, C, Al);
		}
	}

	const double SkyLight = std::pow(214.0 / 255.0, 2.2), SkyLight2 = std::pow(220.0 / 255.0, 2.2), SkyLight3 = std::pow(228.0 / 255.0, 2.2);
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::fprintf(stderr, "usage: air_looks_test <Source/TheaterCommand> <Content> [picture folder] [painting.rgba width height]\n");
		return 2;
	}
	const std::string Source = Argv[1], Content = Argv[2];
	const std::string Shots = Argc > 3 ? Argv[3] : "";

	// ---- L1 ----
	std::printf("L1 airscrews a soft blur close to (flyPropSoft)\n");
	{
		const AirScrew::DiscMade Old = AirScrew::MakeDisc(1.76, 3, false), Soft = AirLooks::MakeSoftDisc(1.76, 3);
		Check(Old.Points.size() == Soft.Points.size() && Old.Triangles == Soft.Triangles && Old.Front == Soft.Front, "the soft disc is the near disc point for point, triangle for triangle",
			Fmt("%.0f points, %.0f triangles", static_cast<double>(Soft.Points.size()), static_cast<double>(Soft.Triangles.size() / 3)));
		int Most = 0, OldMost = 0;
		double Sum = 0.0, OldSum = 0.0;
		int Inner = 0;
		bool bGrey = true;
		for (size_t K = 0; K < Soft.Points.size(); ++K)
		{
			Most = std::max(Most, static_cast<int>(Soft.Alpha[K]));
			OldMost = std::max(OldMost, static_cast<int>(Old.Alpha[K]));
			bGrey = bGrey && Soft.Red[K] >= 40 && Soft.Red[K] == Soft.Green[K] && std::abs(static_cast<int>(Soft.Blue[K]) - Soft.Red[K]) <= 3;
			const size_t Ring = K / static_cast<size_t>(AirScrew::NearRound);
			if (Ring == 1 || Ring == 2) { Sum += Soft.Alpha[K]; OldSum += Old.Alpha[K]; ++Inner; }
		}
		Check(bGrey, "mid grey as the airscrews' ink lights it, never the smear's near black", Fmt("%.0f against the smear's %.0f", Soft.Red[60], Old.Red[60]));
		Check(Most <= static_cast<int>(std::lround(255.0 * AirLooks::SoftMost)), "never hides more than SoftMost of what is behind it",
			Fmt("most %.2f (the smear's %.2f)", Most / 255.0, OldMost / 255.0));
		Check(Sum / Inner / 255.0 >= 0.10 && Sum / Inner / 255.0 <= 0.22, "on average a light veil (0.10 to 0.22)", Fmt("%.3f (the smear's %.3f)", Sum / Inner / 255.0, OldSum / Inner / 255.0));
		// (just behind a blade against before the next one, at half the radius)
		const double Behind = AirLooks::SoftAlpha(0.98, 1), Before = AirLooks::SoftAlpha(0.5, 1);
		Check(Behind > Before * 2.0, "its arc strongest just behind each blade", Fmt("%.2f there, %.2f half way round", Behind, Before));
		// (its turn seen: a frame at 60 a second, 1.9 turns a second, over the sky, square on, 3 m disc at 150 m on 1,008 px a radian)
		{
			const double Scale = 1008.0 / 50.0; // (seen at 50 m: about 71 px across)
			double Change = 0.0, OldChange = 0.0;
			int Pixels = 0;
			Picture A(100, 100, SkyLight, SkyLight2, SkyLight3), B(100, 100, SkyLight, SkyLight2, SkyLight3), OA(100, 100, SkyLight, SkyLight2, SkyLight3), OB(100, 100, SkyLight, SkyLight2, SkyLight3);
			const double Step = 2.0 * Pi * 1.9 / 60.0;
			LayDisc(A, Soft, 50, 50, Scale, 0.0, false, false);
			LayDisc(B, Soft, 50, 50, Scale, Step, false, false);
			LayDisc(OA, Old, 50, 50, Scale, 0.0, false, false);
			LayDisc(OB, Old, 50, 50, Scale, Step, false, false);
			double Darkest = 255.0, OldDarkest = 255.0;
			for (int Py = 0; Py < 100; ++Py)
				for (int Px = 0; Px < 100; ++Px)
				{
					const double Rr = std::hypot(Px + 0.5 - 50, Py + 0.5 - 50) / Scale;
					if (Rr < 0.3 || Rr > 1.6) continue;
					Change += std::fabs(A.Level(Px, Py, 1) - B.Level(Px, Py, 1));
					OldChange += std::fabs(OA.Level(Px, Py, 1) - OB.Level(Px, Py, 1));
					Darkest = std::min(Darkest, A.Level(Px, Py, 1));
					OldDarkest = std::min(OldDarkest, OA.Level(Px, Py, 1));
					++Pixels;
				}
			Check(Change / Pixels >= 3.0, "its turn shows from one frame to the next over the sky (3 levels of 255 or more on average)",
				Fmt("%.1f levels (the smear's %.1f)", Change / Pixels, OldChange / Pixels));
			Check(Darkest >= 120.0, "over the sky never darker than sRGB 120 (the smear's went to near black)", Fmt("darkest %.0f (the smear's %.0f)", Darkest, OldDarkest));
			if (!Shots.empty())
			{
				// The sheet: the modeller's blur disc as the copies' solid ink drew it (Brian's four discs), the smear, the soft disc.
				Picture Sheet(330, 110, SkyLight, SkyLight2, SkyLight3);
				AirScrew::DiscMade Solid = AirScrew::MakeDisc(1.76, 3, true);
				for (size_t K = 0; K < Solid.Points.size(); ++K)
				{
					const size_t Ring = K / static_cast<size_t>(AirScrew::HazeRound);
					const bool bRim = Ring >= 3;
					Solid.Red[K] = bRim ? 0xD9 : 0x3A;
					Solid.Green[K] = bRim ? 0xB2 : 0x3A;
					Solid.Blue[K] = bRim ? 0x24 : 0x36;
				}
				// (the solid disc: the blur paint 3A3A36 with its tips' ring D9B224, lit from under as Brian's were, half)
				AirScrew::DiscMade Dim = Solid;
				for (size_t K = 0; K < Dim.Points.size(); ++K) { Dim.Red[K] = static_cast<unsigned char>(Dim.Red[K] / 3); Dim.Green[K] = static_cast<unsigned char>(Dim.Green[K] / 3); Dim.Blue[K] = static_cast<unsigned char>(Dim.Blue[K] / 3); }
				LayDisc(Sheet, Dim, 55, 55, Scale * 0.75, 0.0, true, true);
				LayDisc(Sheet, Old, 165, 55, Scale * 0.75, 0.0, false, false);
				LayDisc(Sheet, Soft, 275, 55, Scale * 0.75, 0.0, false, false);
				Sheet.Save(Shots + "/props-near-before-after.ppm");
				// Far: the solid disc against the far blur (flyPropBlur) at 300 m, enlarged 8 times.
				Picture Far(220, 110, SkyLight, SkyLight2, SkyLight3);
				LayDisc(Far, Dim, 55, 55, 1008.0 / 300.0 * 8.0, 0.0, true, true);
				LayDisc(Far, AirScrew::MakeBlurDisc(1.76, 3), 165, 55, 1008.0 / 300.0 * 8.0, 0.0, false, false);
				Far.Save(Shots + "/props-far-before-after.ppm");
			}
		}
		// The far meshes' blur triangles: all among those the far strip drops; the finer B-17's there near and far.
		const char* Models[] = { "B17Fine", "B17", "Wellington", "Mustang", "Zero", "Bf109", "Fw190", "Spitfire", "Hurricane", "Lancaster", "Dauntless", "Devastator", "LeO451", "Pe2", "SM79" };
		int Checked = 0, BlurFar = 0, FineNear = 0, FineFar = 0;
		bool bInside = true;
		for (const char* Name : Models)
		{
			std::string Text;
			if (!ReadText(Content + "/Models/" + Name + ".json", Text)) continue;
			Json File;
			if (!Parse(Text, File)) { Check(false, std::string(Name) + " parsed"); continue; }
			const AirScrew::PaintsAre Are = AirScrew::PaintKinds(Text);
			for (const char* Part : { "near", "far" })
			{
				const Json* Mesh = File.Get(Part);
				if (!Mesh) continue;
				const std::vector<double> Flat = Numbers(Mesh->Get("points"));
				std::vector<int> Tris;
				for (const double V : Numbers(Mesh->Get("triangles"))) Tris.push_back(static_cast<int>(V));
				std::vector<int> Paints;
				for (const double V : Numbers(Mesh->Get("paints"))) Paints.push_back(static_cast<int>(V));
				const std::vector<bool> Blur = AirLooks::BlurOnly(Paints, Are, Tris);
				const int N = static_cast<int>(std::count(Blur.begin(), Blur.end(), true));
				if (std::string(Name) == "B17Fine") (std::string(Part) == "near" ? FineNear : FineFar) = N;
				if (std::string(Part) == "far")
				{
					std::vector<AirScrew::Vec3> Pts;
					for (size_t K = 0; K + 2 < Flat.size(); K += 3) Pts.push_back({ Flat[K], Flat[K + 1], Flat[K + 2] });
					const AirScrew::Stripped Cut = AirScrew::StripScrews(Pts, Paints, Are, Tris);
					for (size_t T = 0; T < Blur.size(); ++T) bInside = bInside && (!Blur[T] || (T < Cut.Drop.size() && Cut.Drop[T]));
					BlurFar += N;
				}
			}
			++Checked;
		}
		Check(Checked >= 10 && bInside, "every far blur triangle is one the far strip drops too (BlurOnly within StripScrews)", Fmt("%.0f models, %.0f far blur triangles", Checked, BlurFar));
		Check(FineNear > 0 && FineFar > 0, "the finer B-17's modeller's blur disc found near and far (what drew solid)", Fmt("near %.0f, far %.0f triangles", FineNear, FineFar));
	}

	// ---- L2 ----
	std::printf("L2 nose art painted on the skin (flyNoseArtSkin)\n");
	{
		// (a picture of the panel's size, its left half clear and its right half red)
		const int W = 352, H = 216;
		std::vector<unsigned char> Half(static_cast<size_t>(W * H * 4), 0);
		for (int Y = 0; Y < H; ++Y)
			for (int X = W / 2; X < W; ++X)
			{
				unsigned char* Px = &Half[(static_cast<size_t>(Y) * W + static_cast<size_t>(X)) * 4];
				Px[0] = 200; Px[1] = 30; Px[2] = 20; Px[3] = 255;
			}
		int Panels = 0;
		for (const char* File : { "panels.json", "panels-fine.json" })
		{
			std::string Text;
			if (!ReadText(Content + "/Data/NoseArt/" + File, Text)) { Check(false, std::string(File) + " read"); continue; }
			for (const char* Kind : { "B17", "B17Fine", "Lancaster", "He111", "Wellington" })
			{
				AirNoseArt::Panel Panel;
				std::string Why;
				if (!AirNoseArt::ReadPanel(Text, Kind, Panel, Why)) continue;
				++Panels;
				for (const AirNoseArt::Side* Side : { &Panel.Port, &Panel.Starboard })
				{
					const AirLooks::Coloured Cells = AirLooks::PaintPanel(*Side, Half.data(), W, H, 0.02);
					// (the panel's own area, and the cells' area and how they face)
					double PanelArea = 0.0, CellArea = 0.0, Longest = 0.0;
					bool bOut = true, bRed = true;
					for (size_t T = 0; T + 2 < Side->Triangles.size(); T += 3)
					{
						const AirNoseArt::Point &A = Side->Points[static_cast<size_t>(Side->Triangles[T])], &B = Side->Points[static_cast<size_t>(Side->Triangles[T + 1])],
						                        &C = Side->Points[static_cast<size_t>(Side->Triangles[T + 2])];
						PanelArea += 0.5 * Len(Cross(Sub({ B.At[0], B.At[1], B.At[2] }, { A.At[0], A.At[1], A.At[2] }), Sub({ C.At[0], C.At[1], C.At[2] }, { A.At[0], A.At[1], A.At[2] })));
					}
					for (size_t T = 0; T + 2 < Cells.Triangles.size(); T += 3)
					{
						Vec3 P[3];
						for (int K = 0; K < 3; ++K)
						{
							const size_t I = static_cast<size_t>(Cells.Triangles[T + static_cast<size_t>(K)]) * 3;
							P[K] = { Cells.Points[I], Cells.Points[I + 1], Cells.Points[I + 2] };
						}
						const size_t I0 = static_cast<size_t>(Cells.Triangles[T]) * 3;
						const Vec3 Facing{ Cells.Normals[I0], Cells.Normals[I0 + 1], Cells.Normals[I0 + 2] };
						// (the engine's face, as AirNoseArt::FacingOf has it: Cross(B - C, A - C))
						bOut = bOut && Dot(Cross(Sub(P[1], P[2]), Sub(P[0], P[2])), Facing) > 0.0;
						CellArea += 0.5 * Len(Cross(Sub(P[1], P[0]), Sub(P[2], P[0])));
						Longest = std::max({ Longest, Len(Sub(P[1], P[0])), Len(Sub(P[2], P[1])), Len(Sub(P[0], P[2])) });
						bRed = bRed && Cells.Rgb[I0] > 180 && Cells.Rgb[I0 + 1] < 60;
					}
					const std::string Label = std::string(File) + " " + Kind + (Side == &Panel.Port ? " port" : " starboard");
					Check(Cells.Triangles.size() > 0 && bOut, Label + ": every cell faces out as its panel does", Fmt("%.0f cells", static_cast<double>(Cells.Triangles.size() / 3)));
					Check(CellArea > 0.38 * PanelArea && CellArea < 0.62 * PanelArea && bRed, Label + ": the clear half left out, the painted half the picture's red",
						Fmt("%.2f of %.2f m2", CellArea, PanelArea));
					// (2 cm cells where that makes at most PaintMostCells; a larger panel's cut coarser, never past 5 cm)
					const double Most = PanelArea < 1.0 ? 0.02 * 1.6 : 0.05;
					Check(Longest <= Most && static_cast<int>(Cells.Triangles.size() / 3) <= AirLooks::PaintMostCells,
						Label + ": cells at most " + Fmt("%.1f", Most * 100.0) + " cm across, at most PaintMostCells a side (all cut, the clear ones too)",
						Fmt("longest %.1f cm, %.0f cells drawn", Longest * 100.0, static_cast<double>(Cells.Triangles.size() / 3)));
				}
			}
		}
		Check(Panels >= 2, "the B-17's and the finer B-17's panels read", Fmt("%.0f panels", Panels));
		// A real painting, where given (raw RGBA): its panel on the finer B-17 painted, for the picture sheet.
		if (Argc > 6 && !Shots.empty())
		{
			std::string Raw;
			const int PW = std::atoi(Argv[5]), PH = std::atoi(Argv[6]);
			std::string Text;
			AirNoseArt::Panel Panel;
			std::string Why;
			if (ReadText(Argv[4], Raw) && static_cast<int>(Raw.size()) == PW * PH * 4 && ReadText(Content + "/Data/NoseArt/panels.json", Text) && AirNoseArt::ReadPanel(Text, "B17", Panel, Why))
			{
				const AirLooks::Coloured Cells = AirLooks::PaintPanel(Panel.Port, reinterpret_cast<const unsigned char*>(Raw.data()), PW, PH, 0.02);
				// (seen square on: the panel's right and up, 300 px a metre, over her olive)
				const Vec3 Mid{ Panel.Port.Middle[0], Panel.Port.Middle[1], Panel.Port.Middle[2] }, Right{ Panel.Port.Right[0], Panel.Port.Right[1], Panel.Port.Right[2] },
				           Up{ Panel.Port.Up[0], Panel.Port.Up[1], Panel.Port.Up[2] };
				const unsigned Skin = Panel.Skin;
				Picture Sheet(720, 440, std::pow(((Skin >> 16) & 255) / 255.0, 2.2), std::pow(((Skin >> 8) & 255) / 255.0, 2.2), std::pow((Skin & 255) / 255.0, 2.2));
				for (size_t T = 0; T + 2 < Cells.Triangles.size(); T += 3)
				{
					double X[3], Y[3], C[3][3], Al[3] = { 1.0, 1.0, 1.0 };
					for (int K = 0; K < 3; ++K)
					{
						const size_t I = static_cast<size_t>(Cells.Triangles[T + static_cast<size_t>(K)]) * 3;
						const Vec3 P = Sub({ Cells.Points[I], Cells.Points[I + 1], Cells.Points[I + 2] }, Mid);
						X[K] = 360 + 300.0 * Dot(P, Right);
						Y[K] = 220 - 300.0 * Dot(P, Up);
						for (int J = 0; J < 3; ++J) C[K][J] = std::pow(Cells.Rgb[I + static_cast<size_t>(J)] / 255.0, 2.2);
					}
					Sheet.Lay(X, Y, C, Al);
				}
				Sheet.Save(Shots + "/noseart-painted.ppm");
				Check(true, "a real painting painted on the B-17's port panel for the picture sheet", Fmt("%.0f cells", static_cast<double>(Cells.Triangles.size() / 3)));
			}
		}
	}

	// ---- L3 ----
	std::printf("L3 bullet holes on every aircraft near you (flyHitSkin)\n");
	{
		// (AirBattleMarks.cpp's MarkLooks: Soot, Hole, Dark, Ragged, Star)
		const double Looks[3][5] = { { 0.06, 0.55, 0.35, 0.20, 0.0 }, { 0.20, 0.30, 0.80, 0.35, 0.55 }, { 0.32, 0.35, 0.90, 0.50, 0.35 } };
		const double U = 100.0;
		Picture Sheet(900, 260, std::pow(0x55 / 255.0, 2.2), std::pow(0x5A / 255.0, 2.2), std::pow(0x3C / 255.0, 2.2));
		for (int Kind = 0; Kind < 3; ++Kind)
		{
			AirLooks::Strike S;
			S.At[0] = 0.0; S.At[1] = 0.0; S.At[2] = 0.0;
			S.Out[0] = 0.0; S.Out[1] = 0.0; S.Out[2] = 1.0;
			S.Soot = Looks[Kind][0]; S.Hole = Looks[Kind][1]; S.Dark = Looks[Kind][2]; S.Ragged = Looks[Kind][3]; S.Star = Looks[Kind][4];
			S.Kind = Kind; S.Turn = 37 * (Kind + 1);
			S.Skin[0] = 0x55; S.Skin[1] = 0x5A; S.Skin[2] = 0x3C;
			AirLooks::Coloured Out;
			const int Tris = AirLooks::LayStrike(S, U, Out);
			double MostOff = 0.0, LeastUp = 1e9, AftReach = 0.0, AheadReach = 0.0;
			int Soot = 0, Metal = 0, Hole = 0;
			for (int K = 0; K < Out.Count(); ++K)
			{
				const double X = Out.Points[static_cast<size_t>(K) * 3], Y = Out.Points[static_cast<size_t>(K) * 3 + 1], Z = Out.Points[static_cast<size_t>(K) * 3 + 2];
				MostOff = std::max(MostOff, std::hypot(X, Y) / U);
				LeastUp = std::min(LeastUp, Z / U);
				AftReach = std::max(AftReach, X / U);
				AheadReach = std::max(AheadReach, -X / U);
				const unsigned char* C = &Out.Rgb[static_cast<size_t>(K) * 3];
				if (C[0] < 30) ++Hole; else if (C[0] > 180) ++Metal; else if (C[0] < 0x55) ++Soot;
			}
			const char* Name = Kind == 0 ? "a machine-gun round's" : Kind == 1 ? "a 20 mm shell's" : "a heavy shell's";
			Check(Tris > 0 && Soot > 0 && Metal > 0 && Hole > 0, std::string(Name) + " mark: soot darker than her paint, bright torn metal, a near black hole", Fmt("%.0f triangles", Tris));
			Check(LeastUp >= AirLooks::StrikeLiftM - 1e-9 && MostOff <= S.Soot * 2.5, std::string(Name) + " mark: over the skin, within 2.5 times its half width",
				Fmt("lift %.1f mm, reach %.0f cm (half width %.0f cm)", LeastUp * 1000.0, MostOff * 100.0, S.Soot * 100.0));
			Check(AftReach > AheadReach * 1.3, std::string(Name) + " mark: its soot drawn out toward the tail", Fmt("%.0f cm aft, %.0f cm ahead", AftReach * 100.0, AheadReach * 100.0));
			if (!Shots.empty())
			{
				// (seen square on, 250 px a metre: the sheet 3.6 m by 1 m, the air running left to right)
				for (size_t T = 0; T + 2 < Out.Triangles.size(); T += 6)
				{
					double X[3], Y[3], C[3][3], Al[3] = { 1.0, 1.0, 1.0 };
					for (int K = 0; K < 3; ++K)
					{
						const size_t I = static_cast<size_t>(Out.Triangles[T + static_cast<size_t>(K)]) * 3;
						X[K] = (Kind == 0 ? 120 : Kind == 1 ? 360 : 640) + Out.Points[I] / U * 250.0;
						Y[K] = 130 + Out.Points[I + 1] / U * 250.0;
						for (int J = 0; J < 3; ++J) C[K][J] = std::pow(Out.Rgb[I + static_cast<size_t>(J)] / 255.0, 2.2);
					}
					Sheet.Lay(X, Y, C, Al);
				}
			}
		}
		if (!Shots.empty()) Sheet.Save(Shots + "/strikes.ppm");
		// (no even ring of metal, no two alike: how the metal's rim varies round one round's hole, over forty of them)
		double LeastVaried = 1e9;
		std::vector<double> Last;
		bool bAlike = false;
		for (int Shot = 0; Shot < 40; ++Shot)
		{
			AirLooks::Strike S;
			S.Out[2] = 1.0; S.Soot = Looks[0][0]; S.Hole = Looks[0][1]; S.Dark = Looks[0][2]; S.Ragged = Looks[0][3]; S.Turn = 9 * Shot;
			AirLooks::Coloured Out;
			AirLooks::LayStrike(S, U, Out);
			std::vector<double> Rim;
			for (int K = 0; K < Out.Count(); ++K)
			{
				const size_t I = static_cast<size_t>(K) * 3;
				if (Out.Rgb[I] == AirLooks::MetalRgb[0]) Rim.push_back(std::hypot(Out.Points[I], Out.Points[I + 1]));
			}
			const auto Ends = std::minmax_element(Rim.begin(), Rim.end());
			LeastVaried = std::min(LeastVaried, Rim.empty() ? 0.0 : *Ends.second / *Ends.first);
			bAlike = bAlike || Rim == Last;
			Last = Rim;
		}
		Check(LeastVaried > 1.4 && !bAlike, "a round's bared metal: never an even ring, and no two running alike", Fmt("its widest at least %.2f times its narrowest", LeastVaried));
	}

	// ---- L3b ----
	std::printf("L3b a strike on clear glass stars it: no soot, no bare metal, nothing past the pane (flyGlass, flyB17New)\n");
	{
		// (a canopy's side: a pane 0.8 m long bent round a quarter of a barrel of 0.4 m, in 16 strips, her skin below its sill;
		// the engine's units, a metre 100)
		const double U = 100.0, R = 0.4 * U, HalfLong = 0.4 * U;
		std::vector<AirLooks::Vec3> Panes;
		for (int K = 0; K < 16; ++K)
		{
			const double A = 0.5 * 3.14159265358979 * K / 16.0, B = 0.5 * 3.14159265358979 * (K + 1) / 16.0;
			const AirLooks::Vec3 P[4] = { { -HalfLong, std::cos(A) * R, std::sin(A) * R }, { HalfLong, std::cos(A) * R, std::sin(A) * R },
				{ HalfLong, std::cos(B) * R, std::sin(B) * R }, { -HalfLong, std::cos(B) * R, std::sin(B) * R } };
			// (wound either way, as files are)
			if (K % 2 == 0) Panes.insert(Panes.end(), { P[0], P[1], P[2], P[0], P[2], P[3] });
			else Panes.insert(Panes.end(), { P[0], P[2], P[1], P[0], P[3], P[2] });
		}
		const AirLooks::Vec3 Mid{ 0.0, std::cos(0.7) * R * 1.05, std::sin(0.7) * R * 1.05 }, Up{ 0.0, std::cos(0.7), std::sin(0.7) };
		const AirLooks::Vec3 Sill{ 0.0, R, -1.0 }, Low{ 0.0, R, -0.5 * U };
		const AirLooks::Pane On = AirLooks::PaneStruck(Mid, Sill, Up, 0.08 * U, Panes);
		Check(On.bOn && std::fabs(std::hypot(On.At.Y, On.At.Z) - R) < 0.01 * U && On.Out.Y * Up.Y + On.Out.Z * Up.Z > 0.98,
			"a strike nearer a pane than the skin it was laid on: on the pane, facing out whichever way its triangles are wound", Fmt("%.1f mm off the barrel", std::fabs(std::hypot(On.At.Y, On.At.Z) - R) * 10.0));
		const AirLooks::Pane Beside = AirLooks::PaneStruck(Sill, Sill, { 0.0, 1.0, 0.0 }, 0.08 * U, Panes);
		Check(Beside.bOn && Beside.Away <= 1.0 + 1e-6, "a strike on the sill whose soot would lie over a pane: on the pane", Fmt("%.0f mm from it", Beside.Away * 10.0));
		Check(!AirLooks::PaneStruck(Low, Low, { 0.0, 1.0, 0.0 }, 0.32 * 1.3 * U, Panes).bOn && !AirLooks::PaneStruck(Mid, Sill, Up, 0.08 * U, {}).bOn,
			"a strike on her side half a metre below it, and one on an aircraft with no clear pane: on her skin as before", "");
		for (int Kind = 0; Kind < 3; ++Kind)
		{
			const double Wide[3] = { 0.06, 0.20, 0.32 };
			AirLooks::Strike S;
			S.At[0] = 0.30 * U; S.At[1] = On.At.Y; S.At[2] = On.At.Z;
			S.Out[0] = 0.0; S.Out[1] = On.Out.Y; S.Out[2] = On.Out.Z;
			S.Soot = Wide[Kind]; S.Kind = Kind; S.Turn = 41 * (Kind + 1);
			AirLooks::Coloured Out, Again;
			const int Tris = AirLooks::LayCrack(S, U, Panes, Out);
			AirLooks::LayCrack(S, U, Panes, Again);
			double Off = 0.0, Past = 0.0, Far = 0.0;
			int Dark = 0, Pale = 0, Other = 0;
			for (int K = 0; K < Out.Count(); ++K)
			{
				const AirLooks::Vec3 P{ Out.Points[static_cast<size_t>(K) * 3], Out.Points[static_cast<size_t>(K) * 3 + 1], Out.Points[static_cast<size_t>(K) * 3 + 2] };
				const AirLooks::Pane There = AirLooks::NearestPane(P, Up, Panes);
				Off = std::max(Off, There.Away);
				Past = std::max(Past, std::fabs(P.X) - HalfLong);
				Far = std::max(Far, std::sqrt((P.X - S.At[0]) * (P.X - S.At[0]) + (P.Y - S.At[1]) * (P.Y - S.At[1]) + (P.Z - S.At[2]) * (P.Z - S.At[2])));
				const unsigned char* C = &Out.Rgb[static_cast<size_t>(K) * 3];
				if (C[0] == AirLooks::HoleRgb[0]) ++Dark; else if (C[0] == AirLooks::CrazedRgb[0]) ++Pale; else ++Other;
			}
			const char* Name = Kind == 0 ? "a machine-gun round's" : Kind == 1 ? "a 20 mm shell's" : "a heavy shell's";
			Check(Tris > 0 && Tris < 400 && Dark > 0 && Pale > 4 * Dark / 2 && Other == 0, std::string(Name) + " star: a small dark hole and pale cracks, no soot and no bare metal", Fmt("%.0f triangles", Tris));
			Check(Off < 0.012 * U && Past < 0.005 * U && Far < S.Soot * AirLooks::StrikeReach * 1.1 * U + 0.01 * U,
				std::string(Name) + " star: along the bent pane, ending at its edge, no wider than its mark on the skin", Fmt("%.1f mm off the pane at most, %.1f mm past its edge, %.0f cm out", Off * 10.0, std::max(0.0, Past) * 10.0, Far));
			Check(Out.Points == Again.Points && Out.Triangles == Again.Triangles, std::string(Name) + " star: the same strike always the same star", "");
			if (!Shots.empty())
			{
				std::ofstream Obj(Shots + "/crack-" + std::to_string(Kind) + ".obj");
				for (int K = 0; K < Out.Count(); ++K)
				{
					const size_t I = static_cast<size_t>(K) * 3;
					Obj << "v " << Out.Points[I] / U << ' ' << Out.Points[I + 1] / U << ' ' << Out.Points[I + 2] / U << ' ' << Out.Rgb[I] / 255.0 << ' ' << Out.Rgb[I + 1] / 255.0 << ' ' << Out.Rgb[I + 2] / 255.0 << '\n';
				}
				for (size_t K = 0; K + 2 < Out.Triangles.size(); K += 6) Obj << "f " << Out.Triangles[K] + 1 << ' ' << Out.Triangles[K + 1] + 1 << ' ' << Out.Triangles[K + 2] + 1 << '\n';
			}
		}
	}

	// ---- L3c ----
	std::printf("L3c a mark is bent along her skin and ends at its edge (flyHitSkin)\n");
	{
		// (a barrel of a fuselage of 0.5 m, 6 m long, in 24 flats; and a wing's upper side, its trailing edge at X 0 with the
		// lower side coming up to it; the engine's units)
		const double U = 100.0, R = 0.5 * U;
		std::vector<AirLooks::Vec3> Barrel, Wing;
		for (int K = 0; K < 24; ++K)
		{
			const double A = 6.28318530717958647692 * K / 24.0, B = 6.28318530717958647692 * (K + 1) / 24.0;
			const AirLooks::Vec3 P[4] = { { -3.0 * U, std::cos(A) * R, std::sin(A) * R }, { 3.0 * U, std::cos(A) * R, std::sin(A) * R }, { 3.0 * U, std::cos(B) * R, std::sin(B) * R }, { -3.0 * U, std::cos(B) * R, std::sin(B) * R } };
			Barrel.insert(Barrel.end(), { P[0], P[1], P[2], P[0], P[2], P[3] });
		}
		for (const double Side : { 1.0, -1.0 })
		{
			const AirLooks::Vec3 P[4] = { { -1.5 * U, -2.0 * U, Side * 0.12 * U }, { 0.0, -2.0 * U, 0.0 }, { 0.0, 2.0 * U, 0.0 }, { -1.5 * U, 2.0 * U, Side * 0.12 * U } };
			Wing.insert(Wing.end(), { P[0], P[1], P[2], P[0], P[2], P[3] });
		}
		const double Looks[3][5] = { { 0.06, 0.55, 0.35, 0.20, 0.0 }, { 0.20, 0.30, 0.80, 0.35, 0.55 }, { 0.32, 0.35, 0.90, 0.50, 0.35 } };
		for (int Kind = 0; Kind < 3; ++Kind)
		{
			const char* Name = Kind == 0 ? "a machine-gun round's" : Kind == 1 ? "a 20 mm shell's" : "a heavy shell's";
			AirLooks::Strike S;
			S.Soot = Looks[Kind][0]; S.Hole = Looks[Kind][1]; S.Dark = Looks[Kind][2]; S.Ragged = Looks[Kind][3]; S.Star = Looks[Kind][4];
			S.Kind = Kind; S.Turn = 29 * (Kind + 1);
			auto Most = [&](const std::vector<AirLooks::Vec3>& On, double& Off, double& Aft, double& Wide) {
				AirLooks::Coloured Out;
				const int Tris = AirLooks::LayStrike(S, U, Out, &On);
				Off = 0.0; Aft = -1e9; Wide = 0.0;
				const AirLooks::Vec3 Up{ S.Out[0], S.Out[1], S.Out[2] };
				for (int K = 0; K < Out.Count(); ++K)
				{
					const AirLooks::Vec3 P{ Out.Points[static_cast<size_t>(K) * 3], Out.Points[static_cast<size_t>(K) * 3 + 1], Out.Points[static_cast<size_t>(K) * 3 + 2] };
					Off = std::max(Off, AirLooks::NearestPane(P, Up, On).Away);
					Aft = std::max(Aft, P.X);
					Wide = std::max(Wide, std::fabs(P.Y - S.At[1]));
				}
				return Tris;
			};
			double Off = 0.0, Aft = 0.0, Wide = 0.0;
			// (high on the barrel's side)
			S.At[0] = 0.0; S.At[1] = std::cos(0.13) * R * 0.9914; S.At[2] = std::sin(0.13) * R * 0.9914; S.Out[0] = 0.0; S.Out[1] = std::cos(0.13); S.Out[2] = std::sin(0.13);
			int Tris = Most(Barrel, Off, Aft, Wide);
			Check(Tris > 0 && Off < 0.013 * U && Aft > S.Soot * 1.2 * U, std::string(Name) + " mark on a round fuselage: along it, its soot still blown aft", Fmt("%.1f mm off it at most, %.0f triangles", Off * 10.0, Tris));
			// (5 cm ahead of the trailing edge: her soot would hang behind it)
			S.At[0] = -0.05 * U; S.At[1] = 0.0; S.At[2] = 0.004 * U; S.Out[0] = 0.08; S.Out[1] = 0.0; S.Out[2] = 0.9968;
			Tris = Most(Wing, Off, Aft, Wide);
			Check(Tris > 0 && Aft < 0.012 * U && Off < 0.013 * U && Wide > S.Soot * 0.6 * U, std::string(Name) + " mark by a trailing edge: ends at the edge", Fmt("%.1f mm past it, %.1f mm off the skin, %.0f cm along it", std::max(0.0, Aft) * 10.0, Off * 10.0, Wide));
			// (as high over the skin as its place: the new B-17's 24 mm; and with no skin about it, flat as it was)
			S.At[0] = -0.7 * U; S.At[2] = (0.056 + 0.024) * U;
			Most(Wing, Off, Aft, Wide);
			Check(Off > 0.026 * U && Off < 0.038 * U, std::string(Name) + " mark given 24 mm over her skin: that much higher", Fmt("%.1f mm", Off * 10.0));
			AirLooks::Coloured Flat, None;
			const std::vector<AirLooks::Vec3> Bare;
			AirLooks::LayStrike(S, U, Flat);
			AirLooks::LayStrike(S, U, None, &Bare);
			Check(Flat.Points == None.Points && Flat.Triangles == None.Triangles, std::string(Name) + " mark with no skin about it: flat, as it was", "");
		}
	}

	// ---- L3d ----
	std::printf("L3d a strike on what is inside her cockpit comes out to the glass, one on an edge in beside it (flyHitSkin)\n");
	{
		const double U = 100.0;
		using AirLooks::Vec3;
		auto Quad = [](std::vector<Vec3>& Into, const Vec3& A, const Vec3& B, const Vec3& C, const Vec3& D) { Into.insert(Into.end(), { A, B, C, A, C, D }); };
		// (a cockpit: a box of skin a metre each way and 0.6 m deep, open on top; over it a roof of glass at 0.5 m on four glass
		// walls, a bar of frame 5 cm wide across the roof; in it a head, a small plate looking ahead at 0.2 m)
		std::vector<Vec3> Skin, Panes;
		const double H = 0.5 * U, Low = -0.6 * U, Top = 0.5 * U;
		const Vec3 Round[4] = { { -H, -H, 0.0 }, { H, -H, 0.0 }, { H, H, 0.0 }, { -H, H, 0.0 } };
		for (int K = 0; K < 4; ++K)
		{
			const Vec3 &A = Round[K], &B = Round[(K + 1) % 4];
			Quad(Skin, { A.X, A.Y, Low }, { B.X, B.Y, Low }, B, A);
			Quad(Panes, A, B, { B.X, B.Y, Top }, { A.X, A.Y, Top });
		}
		Quad(Skin, { -H, -H, Low }, { -H, H, Low }, { H, H, Low }, { H, -H, Low });
		Quad(Panes, { -H, -H, Top }, { -0.025 * U, -H, Top }, { -0.025 * U, H, Top }, { -H, H, Top });
		Quad(Panes, { 0.025 * U, -H, Top }, { H, -H, Top }, { H, H, Top }, { 0.025 * U, H, Top });
		Quad(Skin, { -0.025 * U, -H, Top }, { 0.025 * U, -H, Top }, { 0.025 * U, H, Top }, { -0.025 * U, H, Top });
		Quad(Skin, { 0.0, -0.1 * U, 0.1 * U }, { 0.0, 0.1 * U, 0.1 * U }, { 0.0, 0.1 * U, 0.3 * U }, { 0.0, -0.1 * U, 0.3 * U });
		const double Reach = 0.06 * AirLooks::StrikeReach * U;
		const Vec3 Face{ 0.0, 0.0, 0.2 * U }, Ahead{ 1.0, 0.0, 0.0 };
		AirLooks::Brought Out = AirLooks::BringOut(Face, Ahead, { 0.6, 0.0, 0.8 }, Reach, U, Panes, Skin);
		Check(Out.bInside && Out.On.bOn && std::fabs(Out.On.At.Z - Top) < 1e-6 && Out.On.Out.Z > 0.99, "a strike on the pilot's face: on the glass over it, looking out", Fmt("%.1f cm up", Out.On.At.Z));
		Out = AirLooks::BringOut(Face, Ahead, { 0.0, 0.0, 1.0 }, Reach, U, Panes, Skin);
		Check(Out.bInside && Out.On.bOn && std::fabs(Out.On.At.Z - Top) < 1e-6 && std::fabs(Out.On.At.X) > 0.024 * U, "one behind a bar of the frame: on the pane beside the bar", Fmt("%.1f cm aside", std::fabs(Out.On.At.X)));
		Out = AirLooks::BringOut({ 0.0, 0.0, Low + 0.01 }, { 0.0, 0.0, 1.0 }, { 0.0, 0.9, 0.436 }, Reach, U, Panes, Skin);
		Check(Out.bInside && !Out.On.bOn && std::fabs(Out.Outside.At.Y - H) < 1e-6 && Out.Outside.Out.Y > 0.99, "one on the floor by the side: on her side's skin, looking out", Fmt("%.1f cm out", Out.Outside.At.Y));
		Out = AirLooks::BringOut({ H, 0.0, -0.1 * U }, Ahead, Ahead, Reach, U, Panes, Skin);
		Check(!Out.bInside, "one on her side under the glass: outside, left where it lies", "");
		Out = AirLooks::BringOut({ 0.0, 0.0, Top }, { 0.0, 0.0, 1.0 }, { 0.0, 0.0, 1.0 }, Reach, U, Panes, Skin);
		Check(!Out.bInside, "one on the frame's own outer face: outside, left where it lies", "");

		// (a wing 1.5 m deep whose trailing edge at X 0 is a face 8 mm thick, a round come by 10 cm behind it and 3 cm over it)
		std::vector<Vec3> Wing;
		const double Y = 2.0 * U, Thin = 0.004 * U, Thick = 0.12 * U;
		Quad(Wing, { -1.5 * U, -Y, Thick }, { 0.0, -Y, Thin }, { 0.0, Y, Thin }, { -1.5 * U, Y, Thick });
		Quad(Wing, { -1.5 * U, Y, -Thick }, { 0.0, Y, -Thin }, { 0.0, -Y, -Thin }, { -1.5 * U, -Y, -Thick });
		Quad(Wing, { 0.0, -Y, -Thin }, { 0.0, Y, -Thin }, { 0.0, Y, Thin }, { 0.0, -Y, Thin });
		const double Ring = 0.06 * 0.55 * 1.7 * U;
		for (const double Side : { 1.0, -1.0 })
		{
			const Vec3 Struck{ 0.1 * U, 0.0, Side * 0.03 * U };
			const AirLooks::Pane Edge = AirLooks::NearestPane(Struck, Ahead, Wing);
			const AirLooks::Pane Seat = AirLooks::SeatOn(Edge.At, Edge.Out, Struck, Ring, U, Wing);
			Check(Seat.bOn && Seat.At.X < -Ring && Seat.At.X > -2.5 * Ring && Seat.At.Z * Side > 0.0 && Seat.Out.Z * Side > 0.9,
				std::string("a mark on a thin trailing edge: moved in, whole on the wing's ") + (Side > 0.0 ? "upper" : "lower") + " side, looking out of it", Fmt("%.1f cm in, facing %.2f", -Seat.At.X, Seat.Out.Z));
			AirLooks::Strike S;
			S.Soot = 0.06; S.Hole = 0.55; S.Dark = 0.35; S.Ragged = 0.2; S.Turn = 40;
			S.At[0] = Seat.At.X; S.At[1] = Seat.At.Y; S.At[2] = Seat.At.Z; S.Out[0] = Seat.Out.X; S.Out[1] = Seat.Out.Y; S.Out[2] = Seat.Out.Z;
			AirLooks::Coloured Laid;
			AirLooks::LayStrike(S, U, Laid, &Wing);
			double Past = -1e9;
			for (size_t K = 0; K < Laid.Points.size(); K += 3) Past = std::max(Past, Laid.Points[K]);
			Check(Past < 0.012 * U, "and nothing of it hangs behind the wing", Fmt("%.1f mm past the edge", Past * 10.0));
		}
		const Vec3 Mid{ -0.7 * U, 0.0, Thin + (Thick - Thin) * 0.7 / 1.5 };
		const AirLooks::Pane Stay = AirLooks::SeatOn(Mid, { 0.08, 0.0, 0.9968 }, { -0.7 * U, 0.0, 0.3 * U }, Ring, U, Wing);
		Check(Stay.At.X == Mid.X && Stay.At.Y == Mid.Y && Stay.At.Z == Mid.Z, "a mark in the middle of the wing: left where it lies", "");
	}

	// ---- L4 ----
	std::printf("L4 wing marks lie on the skin (flyMarkFit)\n");
	{
		const char* Models[] = { "Spitfire", "Hurricane", "Lancaster", "Wellington", "B17", "B17Fine", "Mustang", "Hellcat", "Warhawk", "Wildcat", "Dauntless", "Devastator",
			"Bf109", "Fw190", "He111", "Me262", "Stuka", "Zero", "Val", "Kate", "Nell", "Betty", "Pe2", "Yak", "Sturmovik", "D520", "LeO451", "C202", "SM79",
			"Fighter", "Bomber", "CarrierFighter" };
		std::FILE* Csv = Shots.empty() ? nullptr : std::fopen((Shots + "/spitfire-roundel-drape.csv").c_str(), "w");
		int Marks = 0, Overhung = 0;
		double MostBefore = 0.0, MostAfter = 0.0;
		std::string Worst;
		for (const char* Name : Models)
		{
			std::string Text;
			if (!ReadText(Content + "/Models/" + Name + ".json", Text)) continue;
			Json File;
			if (!Parse(Text, File) || !File.Get("near") || !File.Get("marks")) continue;
			for (const char* Part : { "near", "far" })
			{
				const Json* Mesh = File.Get(Part);
				if (!Mesh) continue;
				const std::vector<double> Flat = Numbers(Mesh->Get("points")), FlatF = Numbers(Mesh->Get("facings"));
				std::vector<Vec3> Skin, Facings;
				for (size_t K = 0; K + 2 < Flat.size(); K += 3) Skin.push_back({ Flat[K], Flat[K + 1], Flat[K + 2] });
				for (size_t K = 0; K + 2 < FlatF.size(); K += 3) Facings.push_back({ FlatF[K], FlatF[K + 1], FlatF[K + 2] });
				std::vector<int> Tris;
				for (const double V : Numbers(Mesh->Get("triangles"))) Tris.push_back(static_cast<int>(V));
				for (const Json& M : File.Get("marks")->A)
				{
					const Json* Tag = M.Get("tag");
					const double Curve = M.Get("curve") ? M.Get("curve")->N : 0.0;
					if (!Tag || Tag->S == "#" || Curve > 0.0 || Tag->S.find("FIN") != std::string::npos || Tag->S == "ITA-CROSS") continue;
					const std::vector<double> At = Numbers(M.Get("at")), Face = Numbers(M.Get("facing"));
					const double R = M.Get("radius") ? M.Get("radius")->N : 0.0;
					if (At.size() != 3 || Face.size() != 3 || R <= 0.0) continue;
					for (const double Hand : { 1.0, -1.0 })
					{
						const bool bBoth = M.Get("both") && M.Get("both")->B;
						if (Hand < 0.0 && !bBoth) continue;
						const Vec3 Mid{ At[0], Hand * At[1], At[2] };
						const Vec3 Out = Unit({ Face[0], Hand * Face[1], Face[2] });
						// (laid as Marking lays it: its top toward the nose on a wing, toward the sky on a side; two layers a hair apart)
						const Vec3 Sky = std::fabs(Out.Z) > 0.8 ? Vec3{ 1.0, 0.0, 0.0 } : Vec3{ 0.0, 0.0, 1.0 };
						const Vec3 Top = Unit(Sub(Sky, Mul(Out, Dot(Sky, Out)))), Side = Cross(Top, Out);
						// (a star and bar is half again as wide as its disc each way; a roundel, a cross or a star within it)
						const bool bBar = Tag->S.find("BAR") != std::string::npos;
						std::vector<Vec3> Flat2;
						const double Hair = R * 0.012;
						for (int Layer = 1; Layer <= 2; ++Layer)
						{
							const double Reach = Layer == 1 ? 1.0 : 0.6;
							Flat2.push_back(Add(Mid, Mul(Out, Hair * Layer)));
							for (int K = 0; K < 48; ++K)
							{
								const double A = 2.0 * Pi * K / 48;
								Flat2.push_back(Add(Mid, Add(Mul(Out, Hair * Layer), Add(Mul(Top, std::cos(A) * R * Reach), Mul(Side, std::sin(A) * R * Reach)))));
							}
							if (bBar && Layer == 1)
								for (int K = 0; K <= 8; ++K)
									for (const double S : { -1.0, 1.0 })
										for (const double Tt : { -0.25, 0.25 })
											Flat2.push_back(Add(Mid, Add(Mul(Out, Hair), Add(Mul(Side, S * R * (1.0 + K / 8.0)), Mul(Top, Tt * R)))));
						}
						// (how far each point stood off the skin, then after)
						std::vector<int> Near;
						const double Box = R * 1.3 + std::max(0.12, R * 0.45);
						for (size_t T = 0; T + 2 < Tris.size(); T += 3)
						{
							bool bIn = false;
							for (int C = 0; C < 3 && !bIn; ++C)
							{
								const Vec3& P = Skin[static_cast<size_t>(Tris[T + static_cast<size_t>(C)])];
								bIn = std::fabs(P.X - Mid.X) < Box * 2.2 && std::fabs(P.Y - Mid.Y) < Box * 2.2 && std::fabs(P.Z - Mid.Z) < Box * 2.2;
							}
							if (bIn) Near.push_back(static_cast<int>(T));
						}
						double Before = 0.0;
						std::vector<double> Was(Flat2.size(), 0.0);
						for (size_t K = 0; K < Flat2.size(); ++K)
						{
							double Off = 0.0;
							if (OffSkin(Flat2[K], Out, Skin, Facings, Tris, Near, 0.5, Off)) { Before = std::max(Before, Off - Dot(Sub(Flat2[K], Mid), Out)); Was[K] = Off; }
						}
						std::vector<Vec3> Laid = Flat2;
						const AirLooks::Draped D = AirLooks::Drape(Laid, 0, Mid, Out, R * (bBar ? 2.0 : 1.0), Skin, Tris, &Facings);
						double After = 0.0;
						for (size_t K = 0; K < Laid.size(); ++K)
						{
							double Off = 0.0;
							if (OffSkin(Laid[K], Out, Skin, Facings, Tris, Near, 0.5, Off)) After = std::max(After, std::fabs(Off - Dot(Sub(Flat2[K], Mid), Out)) - std::fabs(D.MiddleOffM));
						}
						++Marks;
						if (D.Overhang > 0) ++Overhung;
						MostBefore = std::max(MostBefore, Before);
						if (After > MostAfter) { MostAfter = After; Worst = std::string(Name) + " " + Part + " " + Tag->S; }
						if (std::string(Part) == "near")
						{
							std::printf("    %-10s %-4s %-7s r %.2f m: stood off up to %4.1f cm; laid on, within %4.1f cm of its middle's height; %d of %d points with no skin under them\n",
								Name, Part, Tag->S.c_str(), R, Before * 100.0, After * 100.0, D.Overhang, static_cast<int>(Laid.size()));
						}
						if (Csv && std::string(Name) == "Spitfire" && std::string(Part) == "near" && Tag->S == "UK-B" && Hand > 0.0 && At[1] > 0.0)
						{
							for (size_t K = 0; K < Laid.size(); ++K)
								std::fprintf(Csv, "mark,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n", Flat2[K].X, Flat2[K].Y, Flat2[K].Z, Laid[K].X, Laid[K].Y, Laid[K].Z);
							for (const int T : Near)
								for (int C = 0; C < 3; ++C)
								{
									const Vec3& P = Skin[static_cast<size_t>(Tris[static_cast<size_t>(T) + static_cast<size_t>(C)])];
									if (std::fabs(P.Y - At[1]) < 0.06) std::fprintf(Csv, "skin,%.4f,%.4f,%.4f,0,0,0\n", P.X, P.Y, P.Z);
								}
						}
					}
				}
			}
		}
		if (Csv) std::fclose(Csv);
		Check(Marks >= 40, "every flat national mark of every aircraft laid on its skin, near and far", Fmt("%.0f marks; %.0f with a point past an edge", Marks, Overhung));
		Check(MostBefore > 0.05, "before: a flat mark's rim stood off a cambered wing", Fmt("up to %.1f cm", MostBefore * 100.0));
		Check(MostAfter <= AirLooks::MaxLiftM + 0.01, "after: every point with skin under it lies within a centimetre of its middle's own height off the skin", Fmt("worst %.1f cm", MostAfter * 100.0) + " (" + Worst + ")");
	}

	// ---- L4c ----
	std::printf("L4c a number stands clear of the mark beside it\n");
	{
		int Numbered = 0;
		double Least = 1e9;
		std::string LeastOf, Touch;
		for (const auto& Entry : std::filesystem::directory_iterator(Content + "/Models"))
		{
			std::string Text;
			Json File;
			if (Entry.path().extension() != ".json" || !ReadText(Entry.path().string(), Text) || Text.find("\"tag\":\"#\"") == std::string::npos
				|| !Parse(Text, File) || !File.Get("marks")) continue;
			++Numbered;
			for (const Json& No : File.Get("marks")->A)
			{
				if (!No.Get("tag") || No.Get("tag")->S != "#") continue;
				const std::vector<double> At = Numbers(No.Get("at"));
				const double High = No.Get("radius")->N, Half = 0.7 * High; // (two of PaintedNumerals' figures, 1.4 as wide as high)
				for (const Json& M : File.Get("marks")->A)
				{
					const std::vector<double> By = Numbers(M.Get("at")), Face = Numbers(M.Get("facing"));
					const double R = M.Get("radius") ? M.Get("radius")->N : 0.0;
					if (!M.Get("tag") || M.Get("tag")->S == "#" || By.size() != 3 || Face.size() != 3 || std::fabs(Face[1]) < 0.6 || R <= 0.0) continue;
					// (a star wears its bars whatever the file's own tag: "mark_months")
					const bool bStar = M.Get("tag")->S.find("USA") == 0;
					const double X = std::fabs(At[0] - By[0]) - Half, Z = std::fabs(At[2] - By[2]) - High * 0.5;
					const double Disc = std::max(X, Z) - R, Bars = bStar ? std::max(X - 2.05 * R, Z - 0.3 * R) : Disc;
					if (std::min(Disc, Bars) < Least)
					{
						Least = std::min(Disc, Bars);
						LeastOf = Entry.path().stem().string();
					}
					if (std::min(Disc, Bars) < 0.02) Touch += " " + Entry.path().stem().string();
				}
			}
		}
		Check(Numbered >= 29 && Touch.empty(), "every aircraft's number stands clear of its star, cross or roundel",
			std::to_string(Numbered) + " files; the closest " + std::to_string(static_cast<int>(std::lround(Least * 100.0))) + " cm (" + LeastOf + ")" + (Touch.empty() ? "" : "; touching:" + Touch));
	}

	// ---- L5 ----
	std::printf("L5 the game's side, read from its source\n");
	{
		std::string Live, Ship, State, Battle, Marks, Nose, Minis, Table, Head;
		const bool bRead = ReadText(Source + "/Battle/LandLive.cpp", Live) && ReadText(Source + "/Release2Ship.cpp", Ship) && ReadText(Source + "/Battle/AirBattleState.h", State)
			&& ReadText(Source + "/Battle/AirBattle.cpp", Battle) && ReadText(Source + "/Battle/AirBattleMarks.cpp", Marks) && ReadText(Source + "/Battle/AirBattleNoseArt.cpp", Nose)
			&& ReadText(Source + "/Campaign/CampaignMiniatures.cpp", Minis) && ReadText(Content + "/Data/Campaign/unit-table.json", Table) && ReadText(Source + "/Battle/AirBattle.h", Head);
		Check(bRead, "the source read");
		const char* Rows[][3] = { { "flyPropSoft", "TheaterAirNoPropSoft", "TheaterAirPropSoft" }, { "flyNoseArtSkin", "TheaterAirNoNoseArtSkin", "TheaterAirNoseArtSkin" },
			{ "flyHitSkin", "TheaterAirNoHitSkin", "TheaterAirHitSkin" }, { "flyMarkFit", "TheaterAirNoMarkFit", "TheaterAirMarkFit" } };
		for (const auto& Row : Rows)
		{
			const std::string Key = Row[0];
			Check(Count(Live, "{ TEXT(\"" + Key + "\"), TEXT(\"") == 1 && Live.find("TEXT(\"" + std::string(Row[1]) + "\"), false, TEXT(\"" + Row[2] + "\") },") != std::string::npos,
				Key + ": its row on the Battle rules card, off unless shipped, its two launch words");
			Check(Ship.find("{ TEXT(\"" + Key + "\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"" + Key + "\"), true,") != std::string::npos, Key + ": shipped ON (Release2Ship.cpp)");
			Check(Battle.find("FLandLive::RuleNow(TEXT(\"" + Key + "\"))") != std::string::npos, Key + ": read once a battle");
		}
		for (const char* Key : { "flyPropBlur", "flyOilFilm", "flyVapour", "noseArt" })
			Check(Ship.find("{ TEXT(\"" + std::string(Key) + "\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"" + Key + "\"), true,") != std::string::npos, std::string(Key) + ": shipped ON");
		for (const char* Field : { "int PropSoftOn = -1;", "int NoseArtSkinOn = -1;", "int HitSkinOn = -1;", "int MarkFitOn = -1;" })
			Check(State.find(Field) != std::string::npos, std::string("the state's ") + Field);
		Check(Battle.find("+ (bSoft ? TEXT(\"|soft\") : TEXT(\"\")) + (bFit ? TEXT(\"|fit\") : TEXT(\"\"))") != std::string::npos, "flyPropSoft, flyMarkFit: a shape of their own (the shapes are kept for the run)");
		Check(Battle.find("if (bSoft && Near.Screws.Num() == 0 && AirParts::TakeBlurOnly(Near, Made, Kind, false))") != std::string::npos
			&& Battle.find("if (bSoft && !bFarTaken && AirParts::TakeBlurOnly(Away, Far, Kind, true))") != std::string::npos, "flyPropSoft: no blur disc kept solid, near or far");
		Check(Battle.find("AirParts::LayDisc(AirLooks::MakeSoftDisc(Screw.Radius, Screw.Blades), FVector::ZeroVector, Points, Triangles, Normals, Colours);") != std::string::npos,
			"flyPropSoft: the near disc laid soft");
		Check(Battle.find("const bool bStruckHeld = S.HitSkinOn == 1 && MarkHeld.Contains(P.Key);") != std::string::npos
			&& Battle.find("!bFeatheredFar && !bStruckHeld)") != std::string::npos, "flyHitSkin: a struck aircraft near the eye kept off the copies");
		Check(Marks.find("const bool bSkinMarks = S.HitSkinOn == 1 && PlaneInk;") != std::string::npos && Marks.find("AirLooks::LayStrike(One, U, *Mark.Laid, &Skin);") != std::string::npos
			&& Marks.find("if (!bMarkInksTried && !bSkinMarks)") != std::string::npos, "flyHitSkin: strikes laid on her own ink, M_HitMark not looked for");
		Check(Marks.find("AirLooks::BringOut(") != std::string::npos && Marks.find("AirLooks::SeatOn(") != std::string::npos, "flyHitSkin: a strike inside her cockpit brought out, one on an edge moved in");
		Check(Marks.find("if (bSkinMarks && Made.StrikeSkinShape >= 0 && Made.StrikeSkinShape != DrawnShape)") != std::string::npos
			&& Marks.find("Made.StrikeSkinShape = DrawnShape;") != std::string::npos, "flyHitSkin: her strikes laid again on her near shape's skin when she comes close (and on her far one's going away)");
		Check(Marks.find("LayFresh(Made, Mesh, Fresh, Struck, bSkinMarks);") != std::string::npos && Marks.find("AirLooks::LayCrack(One, U, Panes, *Mark.Laid);\n\t\t\tcontinue;") != std::string::npos
			&& Marks.find("if (!Mark.bOnSkin || Mark.bPane || Mark.Decal.IsValid()") != std::string::npos && Marks.find("if (!Kept[K])") != std::string::npos,
			"a strike on a pane starred, never the skin's mark nor a decal; the rest bent along the skin that is there");
		Check(Nose.find("const bool bSkin = S.NoseArtSkinOn == 1 && PlaneInk;") != std::string::npos && Nose.find("Art->SetMaterial(Section, SkinInk());") != std::string::npos
			&& Nose.find("if (S.NoseArtSkinOn != 1 && !NoseArtReady())") != std::string::npos && Nose.find("if (bShow && S.NoseArtSkinOn != 1)") != std::string::npos,
			"flyNoseArtSkin: painted on her own ink, no M_TallyMark needed, her ink's strength never set");
		Check(Minis.find("if (bMarkFit && Mark.Curve <= 0.0)") != std::string::npos && Minis.find("+ (bMarkFit && Raw->bAircraft ? TEXT(\"|fit\") : TEXT(\"\"))") != std::string::npos
			&& Battle.find("FMiniatureMesh::bMarkFit = bFit;") != std::string::npos, "flyMarkFit: the marks laid on the skin only while the battle builds with the row on, kept apart");
		// Sweden (a plain fix, for everyone): the battle wears the close marks; the crowns edged; the upper wings by date.
		Check(Battle.find("::UnitTable::SetCloseMarks(true);") != std::string::npos && Battle.find("::UnitTable::SetCloseMarks(bCloseBefore);") != std::string::npos,
			"Sweden: the battle's aircraft wear their country's own close mark (her three crowns), put back after");
		Check(Minis.find("if (What == Tag && Mark.Facing.Z > 0.7 && SwedenUnderOnly(Tag, Raw->bAircraft))") != std::string::npos
			&& Minis.find("UnitTable::CloseMarks() && !UnitTable::OneLook() && UnitTable::Month() < 1944 * 12 + 11") != std::string::npos,
			"Sweden: under the wings and on the fuselage before December 1944 (close marks only)");
		{
			Json T;
			int Black = 0, Yellow = 0, Rings = 0;
			if (Parse(Table, T) && T.Get("countries") && T.Get("countries")->Get("SWE"))
			{
				const Json* Ins = T.Get("countries")->Get("SWE")->Get("insignia");
				for (const Json& L : Ins ? Ins->A : std::vector<Json>())
				{
					const Json* C = L.Get("c");
					if (L.Get("ring")) ++Rings;
					if (L.Get("rect") && C && C->S == "14161A") ++Black;
					if (L.Get("rect") && C && C->S == "F2C200") ++Yellow;
				}
			}
			Check(Rings == 2 && Black == Yellow && Yellow == 24, "Sweden: a yellow ring, the blue disc, three yellow crowns each with a narrow black edge under it",
				Fmt("%.0f rings, %.0f crown pieces, %.0f edges", Rings, Yellow, Black));
		}
		Check(Count(Battle, "constexpr double VapourHoldM = 150.0;") == 1 && Battle.find("(P.Vapour > 0.0 || bVapourHeld)") != std::string::npos, "flyVapour: a trail held 150 m under the trail height once begun");
	}
	std::printf("air_looks_test: %d failed\n", Bad);
	return Bad == 0 ? 0 : 1;
}
