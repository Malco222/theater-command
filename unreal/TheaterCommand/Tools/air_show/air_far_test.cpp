// The painted aircraft past 300 m (Battle/AirFar.h, the row "flyFarPaint", AIR-SCENE.md item 190a; Brian, 25 December 2026:
// "find ways to make the graphics in the game better but also removing waste"). tools/plane-skins/far.py takes each painted
// aircraft's skin down to three levels, Content/Models/Hull/Far/<Kind>.hull; this lays each as the game does, a star on each side
// of each wing with it:
//   F1 every painted aircraft has one, read whole by the game's reader, each level coarser than the one before and the first
//      finer than nothing drawn close to;
//   F2 no level reaches less far than she does by two pixels, nor farther by a quarter of one, from where it is drawn;
//   F3 her panes are painted, dark and plain (alpha 0), where she has any; her sheets' alpha is her place across, as close to;
//   F4 a star on one side of a wing is laid on that side alone, whole, over her skin and not in it, of few triangles;
//   F5 a type of one sheet is one part and what is laid over it another, the new B-17 two and two;
//   F6 the level by distance: no change back and forth, and none missing;
//   F7 no look is worn further than the sheets are painted (M_AirHullFar has no bound on chips for one that is);
//   F8 the scene asks in these words, and the row stands in each place a row must (from the source).
//
//   air_far_test <Content> <Source/TheaterCommand>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "Battle/AirFar.h"
#include "Battle/AirHullKinds.h"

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
		char Text[500];
		va_list Args;
		va_start(Args, Format);
		std::vsnprintf(Text, sizeof(Text), Format, Args);
		va_end(Args);
		return Text;
	}

	std::string ReadAll(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Buf;
		Buf << In.rdbuf();
		return Buf.str();
	}

	bool PackAt(const std::string& Path, AirHullPack::Hull& Into)
	{
		std::string Why;
		const std::string File = ReadAll(Path);
		return !File.empty() && AirHullPack::Read(reinterpret_cast<const uint8_t*>(File.data()), File.size(), Into, Why);
	}

	using AirHullPack::V3;

	size_t Triangles(const AirHullPack::Group& G, int Level)
	{
		size_t Sum = 0;
		for (int Kind = 0; Kind < AirHullPack::Kinds; ++Kind) Sum += G.Of[Level][Kind].Corners.size() / 3;
		return Sum;
	}

	/** The highest of her skin (the lowest, where Up is -1) over a place seen from above; false where there is none. */
	bool HeightAt(const AirHullPack::Piece& P, double X, double Y, double Up, double& Z)
	{
		bool bAny = false;
		for (size_t T = 0; T + 2 < P.Corners.size(); T += 3)
		{
			const float* A = &P.At[P.Corners[T] * 3];
			const float* C = &P.At[P.Corners[T + 1] * 3];
			const float* D = &P.At[P.Corners[T + 2] * 3];
			if (std::min({ A[1], C[1], D[1] }) > Y || std::max({ A[1], C[1], D[1] }) < Y) continue;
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

	/** A round marking on the skin of one of her sheets, a slab 2 cm thick standing 1 cm off her skin close to, as a star does, on one side of a wing at so much of
	 * her span; and which way it faces, and its size. */
	bool StarOn(const AirHullPack::Group& Near, int Sheet, const AirHullPack::Skin& Skin, double Share, double Up, std::vector<AirHullPack::Painted>& Into, V3& Out, double& Disc)
	{
		const AirHullPack::Piece& P = Near.Of[0][Sheet];
		const double Y = Share * (Share < 0.0 ? -Near.Low[1] : Near.High[1]);
		double From = 0.0, Long = 0.0, Began = 0.0, Z = 0.0;
		bool bIn = false;
		for (double X = Near.Low[0]; X <= Near.High[0] + 0.1; X += 0.1)
		{
			const bool bHere = HeightAt(P, X, Y, 1.0, Z);
			if (bHere && !bIn) Began = X;
			if (!bHere && bIn && X - Began > Long)
			{
				Long = X - Began;
				From = Began;
			}
			bIn = bHere;
		}
		const double X = From + Long * 0.55, R = std::min(0.45, Long * 0.25);
		AirHullPack::Skin::Place At;
		if (Long < 0.5 || !HeightAt(P, X, Y, Up, Z) || !Skin.On({ X, Y, Z }, { 0.0, 0.0, Up }, 0.1, At)) return false;
		Out = At.Out;
		const V3 Way = At.Along, Across = Out.Cross(Way);
		constexpr int Rim = 24;
		const auto Lay = [&Into](const V3& A, const V3& B, const V3& C, const V3& Facing)
		{
			const V3 Face = (B - A).Cross(C - A).Unit({});
			for (const V3& Corner : { A, B, C })
			{
				AirHullPack::Painted Each;
				Each.At = Corner;
				Each.Out = Face * (Face.Dot(Facing) < 0.0 ? -1.0 : 1.0);
				Into.push_back(Each);
			}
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
		Disc = 0.5 * Rim * std::sin(6.283185307179586 / Rim) * R * R;
		return true;
	}

	void One(const std::string& Hulls, const std::string& Kind)
	{
		AirHullPack::Hull Near, Far;
		if (!PackAt(Hulls + "/" + Kind + ".hull", Near) || !PackAt(Hulls + "/Far/" + Kind + ".hull", Far))
		{
			Check(false, Kind + ": F1 both her packs read whole");
			return;
		}
		const AirHullPack::Group& Close = *Near.Find("body");
		const bool bOne = Far.Groups.size() == 1 && Far.Find("body");
		const AirHullPack::Group Body = bOne ? *Far.Find("body") : AirHullPack::Group();
		size_t Whole = 0;
		double Box[2][3] = { { 1e9, 1e9, 1e9 }, { -1e9, -1e9, -1e9 } };
		for (const AirHullPack::Group& Each : Near.Groups)
		{
			Whole += Triangles(Each, AirHullPack::Levels - 1);
			for (int A = 0; A < 3; ++A)
			{
				Box[0][A] = std::min(Box[0][A], static_cast<double>(Each.Low[A]));
				Box[1][A] = std::max(Box[1][A], static_cast<double>(Each.High[A]));
			}
		}
		const size_t Many[3] = { Triangles(Body, 0), Triangles(Body, 1), Triangles(Body, 2) };
		Check(bOne && Many[2] >= 80 && Many[1] > Many[2] && Many[0] > Many[1] && Many[0] < Whole, Kind + ": F1 three levels, each coarser than the one before",
			Said("%zu, %zu, %zu triangles; %zu at the last level close to", Many[0], Many[1], Many[2], Whole));

		const bool bTwo = Kind == "B17New";
		const double Half = bTwo ? 24.0 : AirHullKinds::HalfOf(Close.Low, Close.High);
		AirHullPack::Skin Skin;
		Skin.Make(Near);
		int Laid = 0;
		size_t Most = 0;
		for (int Level = 0; Level < AirFar::Levels; ++Level)
		{
			AirFar::Surface Bare[AirFar::Parts];
			AirFar::Make(Far, Level, Half, bTwo, {}, {}, {}, Bare);
			// F2: her box, over all her parts as they hang close to
			double Low[3] = { 1e9, 1e9, 1e9 }, High[3] = { -1e9, -1e9, -1e9 };
			size_t Points = 0, Placed = 0, Panes = 0, Dark = 0;
			for (int Part = 0; Part < AirFar::Parts; ++Part)
			{
				const AirFar::Surface& S = Bare[Part];
				for (size_t K = 0; K < S.At.size(); ++K)
				{
					const double At[3] = { S.At[K].X, S.At[K].Y, S.At[K].Z };
					for (int A = 0; A < 3; ++A)
					{
						Low[A] = std::min(Low[A], At[A]);
						High[A] = std::max(High[A], At[A]);
					}
					const uint8_t* C = &S.Colour[K * 4];
					if (Part < AirFar::InkA)
					{
						++Points;
						Placed += C[3] == AirHullOwn::Across(At[0], At[1], Half) ? 1 : 0;
					}
					else
					{
						++Panes;
						Dark += C[3] == 0 && C[0] == 43 && C[1] == 66 && C[2] == 84 ? 1 : 0;
					}
				}
			}
			constexpr double Pixel[AirFar::Levels] = { 0.145, 0.34, 0.73 };
			for (int A = 0; A < 3; ++A)
			{
				const double Lost = std::max(Low[A] - Box[0][A], Box[1][A] - High[A]), Grown = std::max(Box[0][A] - Low[A], High[A] - Box[1][A]);
				if (Lost > Pixel[Level] * 1.7 || Grown > Pixel[Level] * 0.2)
					Check(false, Kind + Said(": F2 level %d reaches as far as she does", Level), Said("along %c: %.2f m lost, %.2f m more", 'X' + A, Lost, Grown));
			}
			bool bGlass = false;
			for (const AirHullPack::Group& Each : Near.Groups) bGlass = bGlass || !Each.Of[0][AirHullPack::Glass].Corners.empty();
			if (Placed != Points || Dark != Panes || (bGlass && Level == 0 && Panes == 0))
				Check(false, Kind + Said(": F3 level %d: her place across on her sheets, her panes dark and plain", Level), Said("%zu of %zu, %zu of %zu", Placed, Points, Dark, Panes));
			if ((!bTwo && !Bare[AirFar::SheetB].Corners.empty()) || !Bare[AirFar::InkB].Corners.empty() || (bTwo && Bare[AirFar::SheetB].Corners.empty()))
				Check(false, Kind + ": F5 her parts by her sheets");

			// F4: a star on each side of each wing, each laid by itself
			double Kept = 1e9, Ghost = 0.0, Sunk = 0.0;
			for (const double Share : { -0.72, -0.5, 0.5, 0.72 })
			{
				for (const double Up : { 1.0, -1.0 })
				{
					std::vector<AirHullPack::Painted> Star;
					V3 Out;
					double Disc = 1.0;
					if (!StarOn(Close, bTwo ? 1 : 0, Skin, Share, Up, Star, Out, Disc)) continue;
					AirHullPack::WaysOf(Star);
					AirFar::Surface With[AirFar::Parts];
					AirFar::Make(Far, Level, Half, bTwo, {}, Star, AirHullPack::CoatsUnder(Star), With);
					AirHullPack::Hull Only;
					Only.SquaresU = Far.SquaresU;
					Only.SquaresV = Far.SquaresV;
					Only.Groups.push_back(Body);
					for (int K = 0; K < AirHullPack::Kinds; ++K) Only.Groups[0].Of[0][K] = Body.Of[Level][K];
					AirHullPack::Skin Below;
					Below.Make(Only);
					double Right = 0.0, Wrong = 0.0, In = 0.0;
					size_t Count = 0;
					for (int Part = AirFar::InkA; Part <= AirFar::InkB; ++Part)
					{
						const AirFar::Surface& S = With[Part];
						for (size_t T = 0; T + 2 < S.Corners.size(); T += 3)
						{
							if (S.Colour[S.Corners[T] * 4 + 3] != 255) continue; // (a pane)
							++Count;
							const V3 P = S.At[S.Corners[T]], Q = S.At[S.Corners[T + 1]], R = S.At[S.Corners[T + 2]];
							const double Area = 0.5 * (Q - P).Cross(R - P).Size();
							(S.Out[S.Corners[T]].Dot(Out) > 0.0 ? Right : Wrong) += Area;
							const V3 Mid = (P + Q + R) * (1.0 / 3.0);
							AirHullPack::Skin::Place At;
							if (Below.On(Mid, Out, 0.3, At) && (Mid - At.At).Dot(At.Face) < 0.0) In += Area;
						}
					}
					Kept = std::min(Kept, Right / Disc);
					Ghost = std::max(Ghost, Wrong / Disc);
					Sunk = std::max(Sunk, In / Disc);
					Most = std::max(Most, Count);
					++Laid;
				}
			}
			// (past 1,500 m a star 90 cm across is a pixel, and her wing one sheet of a few triangles)
			constexpr double Least[AirFar::Levels] = { 0.8, 0.55, 0.5 }, Other[AirFar::Levels] = { 0.03, 0.03, 0.3 }, Under[AirFar::Levels] = { 0.1, 0.1, 0.55 };
			if (Kept < Least[Level] || Ghost > Other[Level] || Sunk > Under[Level])
				Check(false, Kind + Said(": F4 level %d: a star on one side of a wing is laid on that side alone, whole and over her skin", Level),
					Said("at the worst %.0f%% of it on its own side, %.0f%% on the other, %.0f%% under her skin", Kept * 100.0, Ghost * 100.0, Sunk * 100.0));
		}
		Check(Laid >= 18 && Most <= 300, Kind + ": F4 stars laid on both sides of both wings, of few triangles", Said("%d laid, at most %zu triangles", Laid, Most));
	}

	void Levels()
	{
		bool bRight = true;
		for (double Away = 1.0; Away < 6000.0; Away += 1.0)
		{
			const int Fresh = AirFar::LevelAt(Away, -1);
			bRight = bRight && Fresh == (Away > 1500.0 ? 2 : Away > 700.0 ? 1 : 0);
			// (drawn there again at the same distance, or a little nearer or farther, she stays as she is)
			for (int Was = 0; Was < AirFar::Levels; ++Was)
			{
				const int Now = AirFar::LevelAt(Away, Was);
				bRight = bRight && AirFar::LevelAt(Away, Now) == Now && Now >= Fresh;
				if (Now > Fresh) bRight = bRight && Was >= Now && Away > AirFar::FromM[Now] * 0.9;
			}
		}
		Check(bRight, "F6 the level by distance, kept a tenth nearer than it began");
		bool bWorn = true;
		for (const AirHullOwn::Dirt& Each : AirHullOwn::DirtOf) bWorn = bWorn && Each.Worn + Each.Lean <= 0.0f;
		const AirFar::Own Own = AirFar::OwnOf(AirHullOwn::DirtOf[2]);
		Check(bWorn && Own.Of[0] == -0.34f && Own.Of[1] == 0.18f && Own.Of[2] == 0.60f && Own.Of[3] == 0.95f && std::fabs(Own.Of[4] * 0.68f - 0.71f) < 1e-6f && Own.Of[5] == 0.82f,
			"F7 none worn further than painted, and what goes with her copy is what her inks have close to");
	}

	size_t Count(const std::string& Text, const std::string& What)
	{
		size_t Many = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + What.size())) ++Many;
		return Many;
	}

	void Asked(const std::string& Source)
	{
		const std::string Battle = ReadAll(Source + "/Battle/AirBattle.cpp"), Far = ReadAll(Source + "/Battle/AirBattleFar.inl"), Near = ReadAll(Source + "/Battle/AirBattleHull.inl"),
			Hull = ReadAll(Source + "/Battle/AirHull.cpp"), State = ReadAll(Source + "/Battle/AirBattleState.h"), Card = ReadAll(Source + "/Battle/LandLive.cpp"),
			Ship = ReadAll(Source + "/Release2Ship.cpp"), Notes = ReadAll(Source + "/Battle/AIR-SCENE.md"), Content = ReadAll(Source + "/../../Tools/build_content.py");
		Check(Count(Card, "{ TEXT(\"flyFarPaint\"), TEXT(\"Paint on distant aircraft\"), ") == 1 && Count(Card, "TEXT(\"TheaterAirNoFarPaint\"), false, TEXT(\"TheaterAirFarPaint\") }") == 1
				&& Count(Ship, "{ TEXT(\"flyFarPaint\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyFarPaint\"), ") == 1 && Count(Notes, "\n190a. **Distant aircraft keep their paint**") == 1,
			"F8 the row on the card, in the ship list and in the scene's notes");
		Check(Count(State, "int FarPaintOn = 0;") == 1 && Count(Far, "if (!FLandLive::RuleNow(TEXT(\"flyFarPaint\")))") == 1 && Far.find("State->FarPaintOn = 0;") < Far.find("RuleNow(TEXT(\"flyFarPaint\"))")
				&& Far.find("RuleNow(TEXT(\"flyFarPaint\"))") < Far.find("State->FarPaintOn = 1;") && Count(Far, "if (!State || State->FarPaintOn != 1)") == 2
				&& Battle.find("\tB17NewRead(); ") < Battle.find("\tPlaneSkinsRead(); ") && Battle.find("\tPlaneSkinsRead(); ") < Battle.find("\tFarPaintRead(); ") && Count(Battle, "\tFarPaintRead(); ") == 1,
			"F8 off: no far skin opened, no paint laid; read after the two rows it needs one of");
		Check(Count(Battle, "Made.Far = FarPaint(Made.Shape);") == 1 && Count(Battle, "const bool bFarPainted = FarPaint(ShapeKey).IsValid();") == 1 && Count(Battle, "\tFarTick(); ") == 1 && Count(Battle, "FarDraw(*Lit, Mesh, P, Now, Away / Enlarged, bFeatheredFar)") == 1
				&& Battle.find("FarDraw(*Lit") < Battle.find("const bool bLightWanted = ") && Count(Battle, "const double FarSeen = S.FarPaintOn == 1 ? Away / Enlarged : Away * Enlarged;") == 1,
			"F8 her paint begun with her mesh and under the opening's black, made a mesh a frame, and drawn before the copies in plain paint are asked for");
		Check(Count(Battle, "Lit->bNear || FarStruck(*Lit, P.Key)") == 1 && Count(Near, "Made->bNear || FarStruck(*Made, P.Key)") == 1,
			"F8 one that shows its strikes stays close to by the same words in both places that ask");
		Check(Count(Hull, "const TCHAR* const FarSlots[AirFar::Parts] = { TEXT(\"SheetA\"), TEXT(\"SheetB\"), TEXT(\"InkA\"), TEXT(\"InkB\") };") == 1
				&& Count(Far, "TEXT(\"AirPlaneFar0\"), TEXT(\"AirPlaneFar1\"), TEXT(\"AirPlaneFar2\")") == 1 && Count(Far, "TEXT(\"AirPlaneFarHaze\")") == 1,
			"F8 her mesh's slots in the order of her parts, and her copies' names for the bills");
		Check(Count(Far, "TEXT(\"M_AirHullFar\")") == 2 && Count(Far, "TEXT(\"M_AirHullFarInk\")") == 2 && Count(Content, "\"M_AirHullFar\"") >= 1 && Count(Content, "\"M_AirHullFarInk\"") >= 1, "F8 on the two materials Tools/build_content.py makes");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc != 3)
	{
		std::printf("usage: air_far_test <Content> <Source/TheaterCommand>\n");
		return 2;
	}
	const std::string Hulls = std::string(Argv[1]) + "/Models/Hull";
	std::vector<std::string> Kinds;
	std::error_code Ec;
	for (const auto& Entry : std::filesystem::directory_iterator(Hulls, Ec))
	{
		if (Entry.path().extension() == ".hull") Kinds.push_back(Entry.path().stem().string());
	}
	std::sort(Kinds.begin(), Kinds.end());
	Check(Kinds.size() >= 38, "the painted aircraft's packs are found", Said("%zu", Kinds.size()));
	for (const std::string& Kind : Kinds) One(Hulls, Kind);
	Levels();
	Asked(Argv[2]);
	std::printf("%s: %d failed\n", Bad == 0 ? "PASS" : "FAIL", Bad);
	return Bad == 0 ? 0 : 1;
}
