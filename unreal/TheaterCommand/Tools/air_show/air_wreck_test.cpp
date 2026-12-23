// The cloud's test of what falls off an aircraft that breaks up (Battle/AirWreck.h, the row "flyRealWreck", AIR-SCENE.md item
// 128): over every aircraft file, near shape and far, her wings, tail and fuselage and every scrap are cut as the game cuts
// them. Usage: air_wreck_test <Source/TheaterCommand> <Content/Models>; with --lay <file.json> <mask or -1-kind> <share or
// variant> <out.bin> it writes one piece for a picture.

#include "Battle/AirWreck.h"
#include "Battle/LandJson.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <set>
#include <string>
#include <vector>

namespace
{
	int Checks = 0, Failed = 0;
	void Check(bool bGood, const std::string& What)
	{
		++Checks;
		if (!bGood)
		{
			++Failed;
			std::printf("FAIL: %s\n", What.c_str());
		}
	}

	bool Load(const std::string& Path, const char* Which, AirWreck::Mesh& Out)
	{
		std::string Text, Error;
		LandJson::Json File;
		if (!LandJson::ReadFile(Path, Text) || !LandJson::Parse(Text, File, Error)) return false;
		const LandJson::Json& Level = File[Which];
		if (!Level.IsObject()) return false;
		std::vector<std::vector<int>> Paints;
		for (const LandJson::Json& C : File["colours"].Items)
		{
			std::vector<int> Rgb;
			if (C.IsArray()) for (size_t K = 0; K < 3; ++K) Rgb.push_back(C.At(K).Int());
			else
			{
				const long Whole = C.IsString() ? std::strtol(C.Str().c_str() + (C.Str().size() > 6 ? C.Str().size() - 6 : 0), nullptr, 16) : C.Int();
				Rgb = { static_cast<int>(Whole >> 16 & 255), static_cast<int>(Whole >> 8 & 255), static_cast<int>(Whole & 255) };
			}
			Paints.push_back(Rgb);
		}
		const std::vector<double> P = LandJson::Numbers(Level["points"]), N = LandJson::Numbers(Level["facings"]), T = LandJson::Numbers(Level["triangles"]), Which_ = LandJson::Numbers(Level["paints"]), S = LandJson::Numbers(Level["shade"]);
		std::vector<bool> bBlur;
		for (const LandJson::Json& Name : File["paint_names"].Items) bBlur.push_back(Name.Str().rfind("blur", 0) == 0 || Name.Str().rfind("blade", 0) == 0);
		Out = AirWreck::Mesh();
		for (const double X : P) Out.Points.push_back(static_cast<float>(X));
		for (const double X : N) Out.Normals.push_back(static_cast<float>(X));
		for (size_t K = 0; K < Which_.size(); ++K)
		{
			const std::vector<int>& C = Paints[static_cast<size_t>(Which_[K])];
			const double Shade = K < S.size() ? std::pow(S[K], 0.6) : 1.0;
			for (const int V : C) Out.Colours.push_back(static_cast<uint8_t>(std::clamp(V * Shade, 0.0, 255.0)));
		}
		for (size_t K = 0; K + 2 < T.size(); K += 3)
		{
			const size_t Paint = static_cast<size_t>(Which_[static_cast<size_t>(T[K])]);
			if (Paint < bBlur.size() && bBlur[Paint]) continue; // (her airscrews are taken out of her shape by the scene)
			for (size_t Q = 0; Q < 3; ++Q) Out.Triangles.push_back(static_cast<int>(T[K + Q]));
		}
		return Out.Count() > 0 && Out.Colours.size() == Out.Points.size();
	}

	struct Seen
	{
		double Area = 0.0, Least[3] = { 1e9, 1e9, 1e9 }, Most[3] = { -1e9, -1e9, -1e9 };
		int Faces = 0, Odd = 0, Turned = 0;
	};
	/** Its faces' whole area and bounds; how many points are not finite or of no unit facing, and how many faces wind against
	 * their own facing (Sign: which way hers do). */
	Seen Look(const AirWreck::Mesh& M, double Sign)
	{
		Seen S;
		for (size_t K = 0; K < M.Points.size(); ++K)
		{
			if (!std::isfinite(M.Points[K]) || !std::isfinite(M.Normals[K])) ++S.Odd;
			S.Least[K % 3] = std::min(S.Least[K % 3], static_cast<double>(M.Points[K]));
			S.Most[K % 3] = std::max(S.Most[K % 3], static_cast<double>(M.Points[K]));
		}
		for (size_t K = 0; K + 2 < M.Normals.size(); K += 3)
		{
			const double L = std::sqrt(M.Normals[K] * M.Normals[K] + M.Normals[K + 1] * M.Normals[K + 1] + M.Normals[K + 2] * M.Normals[K + 2]);
			if (std::fabs(L - 1.0) > 0.02) ++S.Odd;
		}
		for (size_t T = 0; T + 2 < M.Triangles.size(); T += 3)
		{
			double P[3][3], N[3] = { 0.0, 0.0, 0.0 };
			for (size_t K = 0; K < 3; ++K)
			{
				const size_t At = static_cast<size_t>(M.Triangles[T + K]) * 3;
				if (At + 2 >= M.Points.size()) { ++S.Odd; return S; }
				for (size_t Q = 0; Q < 3; ++Q) { P[K][Q] = M.Points[At + Q]; N[Q] += M.Normals[At + Q]; }
			}
			double A[3], B[3];
			for (size_t Q = 0; Q < 3; ++Q) { A[Q] = P[2][Q] - P[0][Q]; B[Q] = P[1][Q] - P[0][Q]; }
			const double C[3] = { A[1] * B[2] - A[2] * B[1], A[2] * B[0] - A[0] * B[2], A[0] * B[1] - A[1] * B[0] };
			const double Area = 0.5 * std::sqrt(C[0] * C[0] + C[1] * C[1] + C[2] * C[2]);
			S.Area += Area;
			S.Faces++;
			if (Area > 1e-6 && Sign * (C[0] * N[0] + C[1] * N[1] + C[2] * N[2]) < 0.0) S.Turned++;
		}
		return S;
	}

	size_t Count(const std::string& Text, const std::string& Of)
	{
		size_t Many = 0;
		for (size_t At = Text.find(Of); At != std::string::npos; At = Text.find(Of, At + Of.size())) ++Many;
		return Many;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 6 && !std::strcmp(Argv[1], "--lay"))
	{
		AirWreck::Mesh Whole;
		if (!Load(Argv[2], "near", Whole)) return 1;
		const int What = std::atoi(Argv[3]);
		AirWreck::Vec Heart;
		const AirWreck::Mesh Made = What == 0 ? Whole : What > 0 ? AirWreck::CutPart(Whole, What, std::atof(Argv[4]), Heart) : AirWreck::CutScrap(Whole, -1 - What, std::atoi(Argv[4]), Heart);
		std::FILE* Out = std::fopen(Argv[5], "wb");
		if (!Out) return 1;
		const int Head[2] = { static_cast<int>(Made.Count()), static_cast<int>(Made.Triangles.size() / 3) };
		const float Middle[3] = { static_cast<float>(Heart.X), static_cast<float>(Heart.Y), static_cast<float>(Heart.Z) };
		std::fwrite(Head, 4, 2, Out);
		std::fwrite(Middle, 4, 3, Out);
		std::fwrite(Made.Points.data(), 4, Made.Points.size(), Out);
		std::fwrite(Made.Normals.data(), 4, Made.Normals.size(), Out);
		std::fwrite(Made.Colours.data(), 1, Made.Colours.size(), Out);
		std::fwrite(Made.Triangles.data(), 4, Made.Triangles.size(), Out);
		std::fclose(Out);
		std::printf("%d points, %d faces, heart %.2f %.2f %.2f\n", Head[0], Head[1], Heart.X, Heart.Y, Heart.Z);
		return 0;
	}
	if (Argc != 3) return 2;
	const std::string Source = Argv[1], Models = Argv[2];
	const char* const Kinds[] = { "B17", "B17Fine", "Hull/B17New", "Betty", "Bf109", "Bomber", "BomberFine", "C202", "CarrierFighter", "D520", "Dauntless", "DauntlessFine", "Devastator", "Fighter", "Fw190",
		"He111", "He111Fine", "Hellcat", "Hurricane", "Kate", "KateFine", "Lancaster", "LancasterFine", "LeO451", "Me262", "Mustang", "MustangBare", "Nell", "Pe2", "SM79", "Spitfire", "Stuka", "StukaFine",
		"Sturmovik", "SturmovikFine", "Thunderbolt", "Val", "ValFine", "Warhawk", "Wellington", "Wildcat", "Yak", "Zero" };
	int Files = 0, MostFaces = 0;
	double Slowest = 0.0;
	std::string SlowestWas, MostWas;
	for (const char* const Kind : Kinds)
	{
		for (const char* const Which : { "near", "far" })
		{
			AirWreck::Mesh Whole;
			if (!Load(Models + "/" + Kind + ".json", Which, Whole)) continue;
			++Files;
			const std::string Name = std::string(Kind) + " " + Which;
			const AirWreck::Size Of = AirWreck::SizeOf(Whole);
			// (which way her own faces wind against their facings: the same in every file, and the pieces' must be)
			Seen Hers = Look(Whole, 1.0);
			const double Way = Hers.Turned * 2 > Hers.Faces ? -1.0 : 1.0;
			Hers = Look(Whole, Way);
			Check(Hers.Turned * 12 < Hers.Faces, Name + ": her own faces all wind one way (" + std::to_string(Hers.Turned) + " of " + std::to_string(Hers.Faces) + " not)");
			const auto Cut = [&](int Mask, double Share, AirWreck::Vec& Heart)
			{
				const auto From = std::chrono::steady_clock::now();
				const AirWreck::Mesh Made = Mask > 0 ? AirWreck::CutPart(Whole, Mask, Share, Heart) : AirWreck::CutScrap(Whole, -1 - Mask, static_cast<int>(Share), Heart);
				const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count();
				const std::string This = Name + " " + std::to_string(Mask) + " " + std::to_string(Share);
				if (Ms > Slowest) { Slowest = Ms; SlowestWas = This; }
				const Seen S = Look(Made, Way);
				if (S.Faces > MostFaces) { MostFaces = S.Faces; MostWas = This; }
				Check(S.Faces < Hers.Faces + 55000, This + ": no more than 55,000 faces over her own (" + std::to_string(S.Faces) + " of " + std::to_string(Hers.Faces) + ")");
				Check(S.Faces > 60, This + ": something of her cut (" + std::to_string(S.Faces) + " faces)");
				Check(S.Odd == 0 && Made.Colours.size() == Made.Points.size() && Made.Normals.size() == Made.Points.size(), This + ": every point finite, with a facing and a colour (" + std::to_string(S.Odd) + " odd)");
				Check(S.Turned * 10 < S.Faces, This + ": wound as hers are (" + std::to_string(S.Turned) + " of " + std::to_string(S.Faces) + " not)");
				Check(Heart.X >= S.Least[0] && Heart.X <= S.Most[0] && Heart.Y >= S.Least[1] && Heart.Y <= S.Most[1] && Heart.Z >= S.Least[2] && Heart.Z <= S.Most[2], This + ": its weight inside it");
				return S;
			};
			for (const double Share : { 0.2, 0.28, 0.35 })
			{
				AirWreck::Vec H;
				const double Out = AirWreck::WingBreak(Of, Share), Aft = AirWreck::TailBreak(Of);
				const Seen Star = Cut(AirWreck::Starboard, Share, H);
				Check(H.Y > Out && Star.Least[1] > Out - 1.1 && Star.Most[1] > 0.45 * Of.Span && Star.Least[0] > Aft - 1.1, Name + ": her starboard wing is that and no more");
				const Seen Left = Cut(AirWreck::Port, Share, H);
				Check(H.Y < -Out && Left.Most[1] < -Out + 1.1 && Left.Least[1] < -0.45 * Of.Span, Name + ": her port wing is that and no more");
				Check(std::fabs(Star.Area - Left.Area) < 0.12 * Star.Area, Name + ": one wing as big as the other");
				if (Share > 0.21) continue;
				const Seen Aft_ = Cut(AirWreck::Tail, Share, H);
				Check(H.X < Aft && Aft_.Most[0] < Aft + 1.3 && Aft_.Least[0] < Of.Astern + 0.1, Name + ": her tail is that and no more");
				const Seen Mid = Cut(AirWreck::Body, Share, H);
				Check(Mid.Most[0] > Of.Ahead - 0.1 && Mid.Most[1] < Out + 1.0 && Mid.Least[1] > -Out - 1.0 && Mid.Least[0] > Aft - 1.3, Name + ": her fuselage is that and no more");
				const double Sum = Star.Area + Left.Area + Aft_.Area + Mid.Area;
				Check(Sum > 0.97 * Hers.Area && Sum < 1.9 * Hers.Area + 12.0, Name + ": all of her in her four parts (" + std::to_string(Sum / Hers.Area) + " of her skin, with their insides)");
				const Seen Both = Cut(AirWreck::Body | AirWreck::Port, Share, H);
				Check(Both.Least[1] < -0.45 * Of.Span && Both.Most[1] < Out + 1.0, Name + ": her fuselage with a wing still on it");
				Cut(AirWreck::Body | AirWreck::Port | AirWreck::Starboard, Share, H);
				// (one that lost a wing and flies on: her tail is on her, with no tear and no burn where it joins)
				const Seen On = Cut(AirWreck::Body | AirWreck::Port | AirWreck::Tail, Share, H);
				Check(On.Least[1] < -0.45 * Of.Span && On.Most[1] < 0.3 * Of.Span && On.Least[0] < Of.Astern + 0.1 && On.Area > 0.6 * Hers.Area, Name + ": what is left of her when a wing has gone");
				AirWreck::Vec J;
				const AirWreck::Mesh Left_ = AirWreck::CutPart(Whole, AirWreck::Body | AirWreck::Port | AirWreck::Tail, Share, J);
				size_t New = 0;
				std::set<std::array<float, 3>> Own;
				for (size_t K = 0; K < Whole.Points.size(); K += 3) Own.insert({ Whole.Points[K], Whole.Points[K + 1], Whole.Points[K + 2] });
				for (size_t K = 0; K < Left_.Points.size(); K += 3)
				{
					New += Left_.Points[K + 1] < 0.0f && !Own.count({ Left_.Points[K], Left_.Points[K + 1], Left_.Points[K + 2] }) ? 1 : 0;
				}
				Check(New == 0, Name + ": nothing of her touched on the side she lost nothing from (" + std::to_string(New) + " new points)");
			}
			for (const int Kind_ : { AirWreck::Panel, AirWreck::Slab, AirWreck::Nose })
			{
				for (int V = 0; V < AirWreck::Variants; ++V)
				{
					AirWreck::Vec H;
					const Seen S = Cut(-1 - Kind_, V, H);
					const double Across = std::max({ S.Most[0] - S.Least[0], S.Most[1] - S.Least[1], S.Most[2] - S.Least[2] });
					Check(Across > 0.4 && Across < (Kind_ == AirWreck::Panel ? 2.4 : 0.45 * Of.Span + 3.0), Name + ": a scrap of kind " + std::to_string(Kind_) + " " + std::to_string(Across) + " m across");
				}
			}
		}
	}
	Check(Files >= 70, "at least 35 aircraft files, near and far (" + std::to_string(Files) + ")");
	// How it turns: nothing at first, and smoothly from there.
	for (const int Mask : { 0, 1, 2, 4, 8, 5 })
	{
		for (double Spin = 0.0; Spin <= 6.0; Spin += 0.5)
		{
			const AirWreck::Swing At0 = AirWreck::SwingOf(Mask, true, Spin, 0.0);
			Check(std::fabs(At0.Round) + std::fabs(At0.Roll) + std::fabs(At0.Over) < 1e-9, "a piece leaves her as it was on her");
			double Jump = 0.0;
			AirWreck::Swing Was = At0;
			for (double Age = 1.0 / 60.0; Age < 20.0; Age += 1.0 / 60.0)
			{
				const AirWreck::Swing Now = AirWreck::SwingOf(Mask, true, Spin, Age);
				Jump = std::max({ Jump, std::fabs(Now.Round - Was.Round), std::fabs(Now.Roll - Was.Roll), std::fabs(Now.Over - Was.Over) });
				Was = Now;
			}
			Check(Jump < 0.13, "a piece turns no faster than 7.5 radians a second (" + std::to_string(Jump * 60.0) + ")");
		}
	}
	Check(AirWreck::ScrapOf(0.05, 5) == AirWreck::Panel && AirWreck::ScrapOf(0.2, 5) == AirWreck::Nose && AirWreck::ScrapOf(0.2, 6) == AirWreck::Slab && AirWreck::ScrapOf(0.12, 2) == AirWreck::Slab, "the small ones panels, one of a blast's her nose, the rest slabs of wing");
	// The game's side, from its source.
	const auto Read = [&Source](const char* File)
	{
		std::string Text;
		LandJson::ReadFile(Source + "/" + File, Text);
		return Text;
	};
	const std::string Battle = Read("Battle/AirBattle.cpp"), Rules = Read("Battle/LandLive.cpp"), Ship = Read("Release2Ship.cpp"), Scene = Read("Battle/AirBattleWreck.inl"), Show = Read("Battle/AirShow.h");
	Check(Count(Rules, "{ TEXT(\"flyRealWreck\"), ") == 1 && Count(Ship, "{ TEXT(\"flyRealWreck\"), EKind::LandRule, ") == 1, "the row, and that it ships");
	const size_t OfHers = Battle.find("if (HullPiece(T, At))"), OfAny = Battle.find("if (WreckPiece(T, At, "), Boxed = Battle.find("Things.Box(At, FVector(Side * U");
	Check(OfHers < OfAny && OfAny < Boxed && Boxed != std::string::npos, "the new B-17's own breaks first, then these, and the box last");
	Check(Count(Battle, "if (bTornHeld && WreckRest(*Lit, Mesh, P, Away))") == 1 && Count(Battle, "if (!bTornHeld && bCopiesOn") == 1, "one that has lost a wing drawn as what is left of her, never as a copy of her whole");
	Check(Count(Battle, "WreckRead();") == 1 && Count(Battle, "WreckTick();") == 1, "read as a battle opens, and tidied each frame");
	Check(Count(Scene, "State->RealWreckOn") >= 1, "the row read by the scene's side");
	Check(Count(Show, "enum PartOf : int { PartBody = 1, PartStarboard = 2, PartPort = 4, PartTail = 8 };") == 1, "her parts' bits as the flight core names them");
	std::printf("air_wreck_test: %d checks, %d failed; %d shapes; the slowest cut %.1f ms (%s), the most faces %d (%s)\n", Checks, Failed, Files, Slowest, SlowestWas.c_str(), MostFaces, MostWas.c_str());
	return Failed ? 1 : 0;
}
