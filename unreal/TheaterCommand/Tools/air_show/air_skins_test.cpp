// Painted sheets for the aircraft other than the new B-17 (AIR-SCENE.md item 125; Brian, 23 December 2026: "make sure all
// the planes have the same level of detail and glass cockpits"). tools/plane-skins/skin.py lays an aircraft file's own
// near shape flat, paints her skin on three sheets and writes her close mesh as Content/Models/Hull/<Kind>.hull. This
// reads every such pack with the game's own reader (Battle/AirHullPack.h) beside the file it was made from:
//   S1 it reads whole, and was written with that file's shapes (the game flies no pack of another export);
//   S2 "body" first, since only the new B-17 comes apart in pieces, then a group for each part of the file that the game turns
//      by name (a gun on a free mounting with its gunner's hands, a turret, a bay door), about that part's own pivot;
//   S3 three levels, each with skin and with plain fittings, each coarser than the one before;
//   S4 skin lies on the sheet and never in the corner of squares; what is plain reads a square's middle; glass reads none;
//   S5 corners run so that their cross faces out, facings and the sheet's right are a unit long and square to each other;
//   S6 her box holds her, lies inside her file's, and is as wide as her file's (nothing of her skin left out);
//   S7 a file with panes and a cockpit has glass at every level;
//   S8 her three sheets are there, square, a power of two a side and alike, and the squares are the tool's row of eight.
//   S9 a marking on one side of a wing is laid on that side alone: a star is a thin slab, and its inner face must not
//      find the far side of a wing thinner than MarkReach (the Mac, 24 December 2026: a ghost star on a Mustang's right wing).
//
//   air_skins_test <Content>            every pack in Content/Models/Hull but the new B-17's
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Battle/AirHullPack.h"

namespace
{
	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Got = "")
	{
		if (!bOk) ++Bad;
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Got.empty() ? "" : ": ", Got.c_str());
	}

	std::string Said(const char* Format, ...)
	{
		char Text[400];
		va_list Args;
		va_start(Args, Format);
		std::vsnprintf(Text, sizeof(Text), Format, Args);
		va_end(Args);
		return Text;
	}

	bool ReadAll(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Buf;
		Buf << In.rdbuf();
		Out = Buf.str();
		return true;
	}

	/** The numbers of the first list called Name after From. */
	std::vector<double> ListAt(const std::string& Text, const std::string& Name, size_t From)
	{
		std::vector<double> Out;
		size_t At = Text.find("\"" + Name + "\"", From);
		At = At == std::string::npos ? At : Text.find('[', At);
		if (At == std::string::npos) return Out;
		const char* P = Text.c_str() + At + 1;
		while (*P && *P != ']')
		{
			char* End = nullptr;
			const double V = std::strtod(P, &End);
			if (End == P)
			{
				++P;
				continue;
			}
			Out.push_back(V);
			P = End;
		}
		return Out;
	}

	/** A picture file's side lengths, from its head (a PNG's IHDR); false if it is not one. */
	bool SheetSize(const std::string& Path, uint32_t& Wide, uint32_t& High)
	{
		std::string File;
		if (!ReadAll(Path, File) || File.size() < 24 || std::memcmp(File.data(), "\x89PNG\r\n\x1a\n", 8) != 0 || std::memcmp(File.data() + 12, "IHDR", 4) != 0) return false;
		const auto Big = [&File](size_t At) { return (static_cast<uint32_t>(static_cast<uint8_t>(File[At])) << 24) | (static_cast<uint32_t>(static_cast<uint8_t>(File[At + 1])) << 16) | (static_cast<uint32_t>(static_cast<uint8_t>(File[At + 2])) << 8) | static_cast<uint32_t>(static_cast<uint8_t>(File[At + 3])); };
		Wide = Big(16);
		High = Big(20);
		return true;
	}

	using AirHullPack::V3;

	/** The triangles of her skin that a line across her at Y meets. */
	std::vector<size_t> SkinAt(const AirHullPack::Piece& P, double Y)
	{
		std::vector<size_t> Out;
		for (size_t T = 0; T + 2 < P.Corners.size(); T += 3)
		{
			const float A = P.At[P.Corners[T] * 3 + 1], C = P.At[P.Corners[T + 1] * 3 + 1], D = P.At[P.Corners[T + 2] * 3 + 1];
			if (std::min({ A, C, D }) <= Y && std::max({ A, C, D }) >= Y) Out.push_back(T);
		}
		return Out;
	}

	/** The highest of those triangles (the lowest, where Up is -1) over a place seen from above; false where there is none. */
	bool HeightAt(const AirHullPack::Piece& P, const std::vector<size_t>& Among, double X, double Y, double Up, double& Z)
	{
		bool bAny = false;
		for (const size_t T : Among)
		{
			const float* A = &P.At[P.Corners[T] * 3];
			const float* C = &P.At[P.Corners[T + 1] * 3];
			const float* D = &P.At[P.Corners[T + 2] * 3];
			const double Whole = (C[0] - A[0]) * (D[1] - A[1]) - (D[0] - A[0]) * (C[1] - A[1]);
			if (std::fabs(Whole) < 1e-10) continue;
			const double Sc = ((X - A[0]) * (D[1] - A[1]) - (D[0] - A[0]) * (Y - A[1])) / Whole;
			const double Sd = ((C[0] - A[0]) * (Y - A[1]) - (X - A[0]) * (C[1] - A[1])) / Whole;
			if (Sc < 0.0 || Sd < 0.0 || Sc + Sd > 1.0) continue;
			const double Here = A[2] + Sc * (C[2] - A[2]) + Sd * (D[2] - A[2]);
			if (!bAny || (Here - Z) * Up > 0.0) Z = Here;
			bAny = true;
		}
		return bAny;
	}

	/** A round marking, a slab 2 cm thick standing 1 cm off her skin as a star does, laid on each side of each wing in turn:
	 * how much of what it covers is painted on that side at the worst, and how much of it on the other. */
	void MarksOnWings(const AirHullPack::Hull& H, const AirHullPack::Group& B, double& Kept, double& Ghost, int& Laid)
	{
		AirHullPack::Skin Skin;
		Skin.Make(H);
		Kept = 1e9;
		Ghost = 0.0;
		Laid = 0;
		for (const double Share : { -0.72, -0.5, 0.5, 0.72 })
		{
			const double Y = Share * (Share < 0.0 ? -B.Low[1] : B.High[1]);
			const std::vector<size_t> Among = SkinAt(B.Of[0][0], Y);
			// (her wing there: the longest run of skin along her)
			double From = 0.0, Long = 0.0, Began = 0.0;
			bool bIn = false;
			for (double X = B.Low[0]; X <= B.High[0] + 0.05; X += 0.05)
			{
				double Z = 0.0;
				const bool bHere = HeightAt(B.Of[0][0], Among, X, Y, 1.0, Z);
				if (bHere && !bIn) Began = X;
				if (!bHere && bIn && X - Began > Long)
				{
					Long = X - Began;
					From = Began;
				}
				bIn = bHere;
			}
			const double X = From + Long * 0.55, R = std::min(0.45, Long * 0.25);
			for (const double Up : { 1.0, -1.0 })
			{
				double Z = 0.0;
				AirHullPack::Skin::Place At;
				if (Long < 0.5 || !HeightAt(B.Of[0][0], Among, X, Y, Up, Z) || !Skin.On({ X, Y, Z }, { 0.0, 0.0, Up }, 0.1, At)) continue;
				const V3 Out = At.Out, Way = At.Along, Across = Out.Cross(Way);
				constexpr int Rim = 24;
				AirHullPack::Ink Ink;
				AirHullPack::Layer Brush(H, Skin, Ink);
				const auto Lay = [&Brush](const V3& P, const V3& Q, const V3& S, const V3& Facing)
				{
					const V3 Face = (Q - P).Cross(S - P).Unit({});
					const V3 Turned = Face * (Face.Dot(Facing) < 0.0 ? -1.0 : 1.0);
					const auto Put = [&Turned](const V3& C) { AirHullPack::Painted Each; Each.At = C; Each.Out = Turned; return Each; };
					Brush.LayMark(Put(P), Put(Q), Put(S), 0);
				};
				const V3 Low = At.At + Out * 0.01, High = At.At + Out * 0.03;
				for (int K = 0; K < Rim; ++K)
				{
					const double A0 = 6.283185307179586 * K / Rim, A1 = 6.283185307179586 * (K + 1) / Rim;
					const V3 E0 = Way * (R * std::cos(A0)) + Across * (R * std::sin(A0)), E1 = Way * (R * std::cos(A1)) + Across * (R * std::sin(A1));
					Lay(High, High + E0, High + E1, Out);
					Lay(Low, Low + E0, Low + E1, Out * -1.0);
					Lay(Low + E0, Low + E1, High + E1, E0 + E1);
					Lay(Low + E0, High + E1, High + E0, E0 + E1);
				}
				double Right = 0.0, Wrong = 0.0;
				for (const AirHullPack::Ink::Laid& L : Ink.Of)
				{
					for (size_t T = 0; T + 2 < L.Corners.size(); T += 3)
					{
						const V3 P = L.At[L.Corners[T]], Q = L.At[L.Corners[T + 1]], S = L.At[L.Corners[T + 2]];
						(L.Out[L.Corners[T]].Dot(Out) > 0.0 ? Right : Wrong) += 0.5 * (Q - P).Cross(S - P).Size();
					}
				}
				const double Disc = 0.5 * Rim * std::sin(6.283185307179586 / Rim) * R * R;
				Kept = std::min(Kept, Right / Disc);
				Ghost = std::max(Ghost, Wrong / Disc);
				++Laid;
			}
		}
	}

	void One(const std::string& Models, const std::string& Kind)
	{
		std::printf("%s\n", Kind.c_str());
		std::string File, Text, Why;
		AirHullPack::Hull H;
		const bool bRead = ReadAll(Models + "/Hull/" + Kind + ".hull", File) && AirHullPack::Read(reinterpret_cast<const uint8_t*>(File.data()), File.size(), H, Why);
		const bool bText = ReadAll(Models + "/" + Kind + ".json", Text);
		Check(bRead && bText, "S1 her pack reads whole, and her file is beside it", bRead ? (bText ? "" : "no " + Kind + ".json") : Why);
		if (!bRead || !bText) return;
		const size_t NearAt = Text.find("\"near\""), FarAt = Text.find("\"far\"");
		const std::vector<double> Near = ListAt(Text, "points", NearAt), Far = ListAt(Text, "points", FarAt);
		Check(NearAt != std::string::npos && FarAt != std::string::npos && H.NearPoints == Near.size() / 3 && H.FarPoints == Far.size() / 3, "S1 written with that file's shapes",
			Said("%zu near and %zu far, the file's %zu and %zu", H.NearPoints, H.FarPoints, Near.size() / 3, Far.size() / 3));
		std::string Turns;
		size_t Astray = 0;
		for (size_t G = 1; G < H.Groups.size(); ++G)
		{
			const AirHullPack::Group& Each = H.Groups[G];
			const size_t PartAt = Text.find("{\"name\":\"" + Each.Name + "\"");
			const std::vector<double> Pivot = PartAt == std::string::npos ? std::vector<double>() : ListAt(Text, "pivot", PartAt);
			const bool bTurns = Each.Name.rfind("flexgun.", 0) == 0 || Each.Name.rfind("turret.", 0) == 0 || Each.Name.rfind("bay.", 0) == 0;
			bool bHere = bTurns && Pivot.size() == 3;
			for (int A = 0; bHere && A < 3; ++A) bHere = std::fabs(Pivot[A] - Each.Pivot[A]) < 1e-4 && Each.High[A] > Each.Low[A];
			for (int L = 0; L < AirHullPack::Levels; ++L) bHere = bHere && Each.Of[L][0].Corners.size() + Each.Of[L][1].Corners.size() >= (L == 0 ? 36u : L == 1 ? 12u : 6u); // (a thin barrel from 24 and 75 m on)
			Astray += bHere ? 0 : 1;
			Turns += ", " + Each.Name;
		}
		size_t Owed = 0;
		for (const char* Name : { "flexgun.1", "flexgun.2", "flexgun.3", "flexgun.4", "turret.1", "turret.2", "turret.3" })
		{
			if (Text.find(std::string("{\"name\":\"") + Name + "\",\"parent\"") != std::string::npos && !H.Find(Name)) ++Owed;
		}
		Check(!H.Groups.empty() && H.Groups[0].Name == "body" && Astray == 0 && Owed == 0, "S2 her body, and each part of her file that turns by itself",
			Said("%zu groups: body%s; %zu not as the file has them, %zu missing", H.Groups.size(), Turns.c_str(), Astray, Owed));
		const AirHullPack::Group& B = *H.Find("body");

		size_t Triangles[AirHullPack::Levels] = {};
		bool bEach = true;
		for (int L = 0; L < AirHullPack::Levels; ++L)
		{
			for (int K = 0; K < AirHullPack::Kinds; ++K) Triangles[L] += B.Of[L][K].Corners.size() / 3;
			bEach = bEach && !B.Of[L][0].Corners.empty() && !B.Of[L][1].Corners.empty();
		}
		Check(bEach && Triangles[0] > Triangles[1] && Triangles[1] > Triangles[2] && Triangles[2] >= 800, "S3 three levels, each with skin and fittings, each coarser",
			Said("%zu, %zu and %zu triangles", Triangles[0], Triangles[1], Triangles[2]));

		const bool bCorner = H.SquaresU > 0.f && H.SquaresU < 0.5f && H.SquaresV > 0.f && H.SquaresV < 0.5f && H.White[0] > 0.f && H.White[0] < H.SquaresU && H.White[1] > 0.f && H.White[1] < H.SquaresV;
		size_t SkinOff = 0, SkinIn = 0, PlainOut = 0, GlassOn = 0, Turned = 0, Faces = 0, Long = 0, Askew = 0, Points = 0, Outside = 0;
		for (const AirHullPack::Group& G : H.Groups)
		{
			for (int L = 0; L < AirHullPack::Levels; ++L)
			{
				for (int K = 0; K < AirHullPack::Kinds; ++K)
				{
					const AirHullPack::Piece& P = G.Of[L][K];
					for (size_t I = 0; I < P.Points(); ++I)
					{
						const float U = P.Uv[I * 2], V = P.Uv[I * 2 + 1];
						const bool bIn = U < H.SquaresU && V < H.SquaresV;
						if (K == 0 && (U < 0.f || U > 1.f || V < 0.f || V > 1.f)) ++SkinOff;
						if (K == 0 && bIn) ++SkinIn;
						if (K == 1 && !bIn) ++PlainOut;
						if (K == AirHullPack::Glass && (U != 0.f || V != 0.f)) ++GlassOn;
						double Out[3], Along[3], OutLong = 0.0, AlongLong = 0.0, Dot = 0.0;
						for (int A = 0; A < 3; ++A)
						{
							Out[A] = P.Out[I * 4 + A] / 32767.0;
							Along[A] = P.Along[I * 4 + A] / 32767.0;
							OutLong += Out[A] * Out[A];
							AlongLong += Along[A] * Along[A];
							Dot += Out[A] * Along[A];
							if (L == 0 && (P.At[I * 3 + A] < G.Low[A] - 1e-3f || P.At[I * 3 + A] > G.High[A] + 1e-3f)) ++Outside;
						}
						++Points;
						if (std::fabs(std::sqrt(OutLong) - 1.0) > 0.02 || std::fabs(std::sqrt(AlongLong) - 1.0) > 0.02 || std::abs(P.Along[I * 4 + 3]) != 32767) ++Long;
						if (K == 0 && std::fabs(Dot) > 0.05) ++Askew;
					}
					if (L != 0) continue;
					for (size_t T = 0; T + 2 < P.Corners.size(); T += 3)
					{
						const uint32_t C[3] = { P.Corners[T], P.Corners[T + 1], P.Corners[T + 2] };
						double E1[3], E2[3], N[3] = { 0.0, 0.0, 0.0 };
						for (int A = 0; A < 3; ++A)
						{
							E1[A] = static_cast<double>(P.At[C[1] * 3 + A]) - P.At[C[0] * 3 + A];
							E2[A] = static_cast<double>(P.At[C[2] * 3 + A]) - P.At[C[0] * 3 + A];
							for (const uint32_t Corner : C) N[A] += P.Out[Corner * 4 + A];
						}
						const double X[3] = { E1[1] * E2[2] - E1[2] * E2[1], E1[2] * E2[0] - E1[0] * E2[2], E1[0] * E2[1] - E1[1] * E2[0] };
						const double Area = std::sqrt(X[0] * X[0] + X[1] * X[1] + X[2] * X[2]);
						if (Area < 1e-10) continue;
						++Faces;
						if (X[0] * N[0] + X[1] * N[1] + X[2] * N[2] < 0.0) ++Turned;
					}
				}
			}
		}
		Check(bCorner && SkinOff == 0 && SkinIn == 0 && PlainOut == 0 && GlassOn == 0, "S4 skin on the sheet and never in the squares, what is plain on a square, glass on none",
			Said("%zu skin points off the sheet, %zu in the squares, %zu plain ones outside them, %zu glass ones placed", SkinOff, SkinIn, PlainOut, GlassOn));
		Check(Faces > 5000 && Turned * 1000 <= Faces && Long == 0 && Askew * 200 <= Points, "S5 corners run so their cross faces out; facings and the sheet's right a unit long and square",
			Said("%zu of %zu faces turned, %zu points not a unit long, %zu askew", Turned, Faces, Long, Askew));

		double Low[3] = { 1e9, 1e9, 1e9 }, High[3] = { -1e9, -1e9, -1e9 };
		for (size_t I = 0; I + 2 < Near.size(); I += 3)
		{
			for (int A = 0; A < 3; ++A)
			{
				Low[A] = std::min(Low[A], Near[I + A]);
				High[A] = std::max(High[A], Near[I + A]);
			}
		}
		bool bInside = Outside == 0;
		for (int A = 0; A < 3; ++A) bInside = bInside && B.Low[A] >= Low[A] - 0.02 && B.High[A] <= High[A] + 0.02;
		// (as long as her file's with what turns: a turret in her nose or tail is a group of its own)
		double Ahead = B.High[0], Astern = B.Low[0];
		for (const AirHullPack::Group& Each : H.Groups)
		{
			Ahead = std::max(Ahead, static_cast<double>(Each.High[0]));
			Astern = std::min(Astern, static_cast<double>(Each.Low[0]));
		}
		const double Wide = B.High[1] - B.Low[1], FileWide = High[1] - Low[1], LongOf = Ahead - Astern, FileLong = High[0] - Low[0];
		Check(bInside && std::fabs(Wide - FileWide) < 0.05 && LongOf > 0.93 * FileLong, "S6 her box holds her, lies inside her file's and is as wide",
			Said("%.2f m wide and %.2f long, her file %.2f and %.2f", Wide, LongOf, FileWide, FileLong));

		const bool bPanes = Text.find("\"glass\"") != std::string::npos && (Text.find("\"inside\"") != std::string::npos || Text.find("\"room\"") != std::string::npos);
		bool bGlass = true;
		for (int L = 0; L < AirHullPack::Levels; ++L) bGlass = bGlass && !B.Of[L][AirHullPack::Glass].Corners.empty();
		Check(!bPanes || bGlass, "S7 a file with panes and a cockpit has glass at every level", Said("%zu panes close up", B.Of[0][AirHullPack::Glass].Corners.size() / 3));

		uint32_t Side[3][2] = {};
		bool bSheets = true;
		const char* Names[3] = { "Colour", "Normal", "Finish" };
		for (int S = 0; S < 3; ++S) bSheets = bSheets && SheetSize(Models + "/Hull/" + Kind + "_A_" + Names[S] + ".png", Side[S][0], Side[S][1]);
		const uint32_t W = Side[0][0];
		const bool bAlike = bSheets && W >= 512 && (W & (W - 1)) == 0 && Side[0][1] == W && Side[1][0] == W && Side[1][1] == W && Side[2][0] == W && Side[2][1] == W;
		Check(bAlike && std::fabs(H.SquaresU * W - 256.0) < 0.01 && std::fabs(H.SquaresV * W - 32.0) < 0.01 && std::fabs(H.White[0] * W - 16.0) < 0.01 && std::fabs(H.White[1] * W - 16.0) < 0.01,
			"S8 three sheets, square and alike, and a row of eight squares 32 texels a side", bSheets ? Said("%u by %u", W, Side[0][1]) : "a sheet is missing");

		double Kept = 0.0, Ghost = 0.0;
		int Laid = 0;
		MarksOnWings(H, B, Kept, Ghost, Laid);
		Check(Laid >= 6 && Kept > 0.8 && Ghost < 0.02, "S9 a marking on one side of a wing is laid on that side alone",
			Said("%d laid; at the worst %.0f%% of it on its own side and %.0f%% on the other", Laid, Kept * 100.0, Ghost * 100.0));
	}
}

int main(int Argc, char** Argv)
{
	if (Argc != 2)
	{
		std::printf("usage: air_skins_test <Content>\n");
		return 2;
	}
	const std::string Models = std::string(Argv[1]) + "/Models";
	std::vector<std::string> Kinds;
	std::error_code Ec;
	for (const auto& Entry : std::filesystem::directory_iterator(Models + "/Hull", Ec))
	{
		const std::filesystem::path P = Entry.path();
		if (P.extension() == ".hull" && P.stem().string() != "B17New") Kinds.push_back(P.stem().string());
	}
	std::sort(Kinds.begin(), Kinds.end());
	Check(!Kinds.empty(), "an aircraft other than the new B-17 wears painted sheets", Said("%zu packs", Kinds.size()));
	for (const std::string& Kind : Kinds) One(Models, Kind);
	std::printf("%s: %d failed\n", Bad == 0 ? "PASS" : "FAIL", Bad);
	return Bad == 0 ? 0 : 1;
}
