// The cloud's test of what falls off an aircraft that breaks up (Battle/AirWreck.h, the row "flyRealWreck", AIR-SCENE.md item
// 128): over every aircraft file, near shape and far, her wings, tail and fuselage and every scrap are cut as the game cuts
// them. Usage: air_wreck_test <Source/TheaterCommand> <Content/Models>; with --lay <file.json> <mask or -1-kind> <share or
// variant> <out.bin> it writes one piece for a picture. Then over every painted aircraft's file (Content/Models/Hull, item 133),
// close to and further off: the same cuts keep her sheets, her stars and her airscrews; --lay takes one of those files too.

#include "Battle/AirHullPack.h"
#include "Battle/AirWreck.h"
#include "Battle/LandJson.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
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

	/** A painted aircraft's file as the scene cuts it: her skin at a level, and a round mark laid on the top of each wing as her
	 * stars are; StarAt, how far out they are. */
	bool LoadHull(const std::string& Path, int Level, AirWreck::Mesh& Out, double& StarAt)
	{
		std::ifstream File(Path, std::ios::binary);
		const std::vector<uint8_t> Data((std::istreambuf_iterator<char>(File)), {});
		AirHullPack::Hull Hull;
		std::string Why;
		if (Data.empty() || !AirHullPack::Read(Data.data(), Data.size(), Hull, Why)) return false;
		Out = AirWreck::Mesh();
		AirWreck::TakeHull(Out, Hull, Level, AirWreck::Vec());
		const AirWreck::Size Of = AirWreck::SizeOf(Out);
		StarAt = 0.36 * Of.Span;
		AirHullPack::Skin On;
		On.Make(Hull);
		AirHullPack::Ink Laid;
		AirHullPack::Layer Layer = Level == 0 ? AirHullPack::Layer(Hull, On, Laid) : AirHullPack::Layer(Hull, On, Laid, AirHullPack::FarInkBend, AirHullPack::FarInkEdge);
		for (const double Side : { 1.0, -1.0 })
		{
			// (the middle of her wing there, from above: her faces over that line)
			double Fore = -1e9, Aft = 1e9;
			std::map<int, double> Tops;
			for (size_t K = 0; K < Out.Points.size(); K += 3)
			{
				if (std::fabs(Out.Points[K + 1] - Side * StarAt) > 0.35) continue;
				Fore = std::max(Fore, static_cast<double>(Out.Points[K]));
				Aft = std::min(Aft, static_cast<double>(Out.Points[K]));
			}
			const double Mid = 0.5 * (Fore + Aft), Wide = std::min(0.45, 0.25 * (Fore - Aft));
			const auto Top = [&Out](double X, double Y)
			{
				double Best = -1e9;
				for (size_t T = 0; T + 2 < Out.Triangles.size(); T += 3)
				{
					double P[3][3];
					for (size_t K = 0; K < 3; ++K) for (size_t Q = 0; Q < 3; ++Q) P[K][Q] = Out.Points[static_cast<size_t>(Out.Triangles[T + K]) * 3 + Q];
					const double D = (P[1][1] - P[2][1]) * (P[0][0] - P[2][0]) + (P[2][0] - P[1][0]) * (P[0][1] - P[2][1]);
					if (std::fabs(D) < 1e-9) continue;
					const double A = ((P[1][1] - P[2][1]) * (X - P[2][0]) + (P[2][0] - P[1][0]) * (Y - P[2][1])) / D, B = ((P[2][1] - P[0][1]) * (X - P[2][0]) + (P[0][0] - P[2][0]) * (Y - P[2][1])) / D;
					if (A >= 0.0 && B >= 0.0 && A + B <= 1.0) Best = std::max(Best, A * P[0][2] + B * P[1][2] + (1.0 - A - B) * P[2][2]);
				}
				return Best;
			};
			const auto Put = [&](double Angle, double R)
			{
				AirHullPack::Painted P;
				P.At = { Mid + R * std::cos(Angle), Side * StarAt + R * std::sin(Angle), 0.0 };
				P.At.Z = Top(P.At.X, P.At.Y);
				P.Out = { 0.0, 0.0, 1.0 };
				P.Rgb[0] = 30; P.Rgb[1] = 40; P.Rgb[2] = 90;
				return P;
			};
			const AirHullPack::Painted Centre = Put(0.0, 0.0);
			for (int K = 0; K < 12; ++K) Layer.LayMark(Centre, Put(K * 0.5235988, Wide), Put((K + 1) * 0.5235988, Wide), 0);
		}
		AirWreck::TakeInk(Out, Laid, Level, AirWreck::Vec());
		return Out.Count() > 0 && Laid.Triangles() > 20;
	}

	/** What is wrong with how it wears sheets: points with no place on one or none in it, or no unit way along it; faces of no ink. */
	int OddSheets(const AirWreck::Mesh& M)
	{
		int Odd = M.Sheet.size() == M.Count() * 2 && M.Along.size() == M.Count() * 4 && M.Inks.size() == M.Triangles.size() / 3 ? 0 : 1000000;
		for (const float X : M.Sheet) Odd += std::isfinite(X) && X > -0.001f && X < 1.001f ? 0 : 1;
		for (size_t K = 0; K + 3 < M.Along.size(); K += 4)
		{
			const double L = std::sqrt(M.Along[K] * M.Along[K] + M.Along[K + 1] * M.Along[K + 1] + M.Along[K + 2] * M.Along[K + 2]);
			Odd += std::fabs(L - 1.0) < 0.02 && std::fabs(M.Along[K + 3]) == 1.f ? 0 : 1;
		}
		for (const uint8_t In : M.Inks) Odd += In < AirWreck::InksAll ? 0 : 1;
		return Odd;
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
		const std::string File = Argv[2];
		double Star = 0.0;
		const bool bPack = File.size() > 5 && File.compare(File.size() - 5, 5, ".hull") == 0;
		if (!(bPack ? LoadHull(File, 0, Whole, Star) : Load(File, "near", Whole))) return 1;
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
		std::fwrite(Made.Sheet.data(), 4, Made.Sheet.size(), Out);
		std::fwrite(Made.Inks.data(), 1, Made.Inks.size(), Out);
		std::fclose(Out);
		std::printf("%d points, %d faces, heart %.2f %.2f %.2f\n", Head[0], Head[1], Heart.X, Heart.Y, Heart.Z);
		return 0;
	}
	if (Argc != 3) return 2;
	const std::string Source = Argv[1], Models = Argv[2];
	const char* const Kinds[] = { "B17", "B17Fine", "Hull/B17New", "Betty", "Bf109", "Bomber", "BomberFine", "C202", "CarrierFighter", "D520", "Dauntless", "DauntlessFine", "Devastator", "Fighter", "Fw190",
		"He111", "He111Fine", "Hellcat", "Hurricane", "Kate", "KateFine", "Lancaster", "LancasterFine", "LeO451", "Me262", "Mustang", "MustangBare", "Nell", "Pe2", "SM79", "Spitfire", "Stuka", "StukaFine",
		"Sturmovik", "SturmovikFine", "Thunderbolt", "Val", "ValFine", "Warhawk", "Wellington", "Wildcat", "Yak", "Zero" };
	int Files = 0, MostFaces = 0, OneWay = 0;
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
			OneWay += Way > 0.0 ? 1 : -1;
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
	Check(std::abs(OneWay) == Files, "every model file wound one way");
	Check(Files >= 70, "at least 35 aircraft files, near and far (" + std::to_string(Files) + ")");
	// Those that wear painted sheets, cut out of the mesh that wears them (item 133).
	int Packs = 0;
	double SlowPack = 0.0;
	std::string SlowPackWas, Sizes;
	std::vector<std::filesystem::path> Hulls;
	for (const auto& Each : std::filesystem::directory_iterator(Models + "/Hull"))
	{
		if (Each.path().extension() == ".hull") Hulls.push_back(Each.path());
	}
	std::sort(Hulls.begin(), Hulls.end());
	for (const std::filesystem::path& File : Hulls)
	{
		for (const int Level : { 0, 1 })
		{
			if (Level == 0 && File.stem() == "B17New") continue; // (never cut out of that one: WreckPaint)
			AirWreck::Mesh Whole;
			double StarAt = 0.0;
			const std::string Name = File.stem().string() + " painted " + std::to_string(Level);
			const bool bRead = LoadHull(File.string(), Level, Whole, StarAt);
			Check(bRead, Name + ": read, and a mark laid on her wings");
			if (!bRead) continue;
			++Packs;
			Sizes += Name + ": " + std::to_string(Whole.Triangles.size() / 3) + " faces\n";
			const AirWreck::Size Of = AirWreck::SizeOf(Whole);
			Seen Hers = Look(Whole, 1.0);
			const double Way = Hers.Turned * 2 > Hers.Faces ? -1.0 : 1.0;
			Hers = Look(Whole, Way);
			Check(Way * OneWay < 0.0, Name + ": wound for the scene, which turns the model files' own shapes round as it reads them");
			Check(Hers.Turned * 12 < Hers.Faces, Name + ": her own faces all wind one way (" + std::to_string(Hers.Turned) + " of " + std::to_string(Hers.Faces) + " not)");
			Check(OddSheets(Whole) == 0 && Hers.Odd == 0, Name + ": every point of her on a sheet (" + std::to_string(OddSheets(Whole)) + " not)");
			// (where each of her points is on her sheets, by its place on her)
			std::map<std::array<float, 3>, std::set<std::array<float, 2>>> Places;
			for (size_t K = 0; K < Whole.Count(); ++K) Places[{ Whole.Points[K * 3], Whole.Points[K * 3 + 1], Whole.Points[K * 3 + 2] }].insert({ Whole.Sheet[K * 2], Whole.Sheet[K * 2 + 1] });
			// (four airscrews: two on her wings, one on her nose, one behind her tail's break)
			std::vector<AirWreck::Screw> Screws;
			const double Break = AirWreck::WingBreak(Of, 0.2), Aft = AirWreck::TailBreak(Of);
			for (const AirWreck::Vec& Hub : { AirWreck::Vec{ 0.0, Break + 0.5, 0.0 }, AirWreck::Vec{ 0.0, -Break - 0.5, 0.0 }, AirWreck::Vec{ Of.Ahead, 0.0, 0.0 }, AirWreck::Vec{ Aft - 0.5, 0.0, 0.0 } })
			{
				AirWreck::Screw& Each = Screws.emplace_back();
				Each.Hub = Hub;
				for (int K = 0; K < 3; ++K)
				{
					for (const double X : { Hub.X, Hub.Y + (K == 1 ? 0.4 : 0.0), Hub.Z + (K == 2 ? 0.4 : 0.0) }) Each.Blades.Points.push_back(static_cast<float>(X));
					Each.Blades.Normals.insert(Each.Blades.Normals.end(), { 1.f, 0.f, 0.f });
					Each.Blades.Colours.insert(Each.Blades.Colours.end(), { 1, 2, 3 });
					Each.Blades.Triangles.push_back(K);
				}
			}
			for (const int Mask : { static_cast<int>(AirWreck::Starboard), static_cast<int>(AirWreck::Port), static_cast<int>(AirWreck::Tail), static_cast<int>(AirWreck::Body), AirWreck::Body | AirWreck::Port | AirWreck::Tail, -1, -2, -3 })
			{
				const std::string This = Name + " " + std::to_string(Mask);
				AirWreck::Vec Heart;
				const auto From = std::chrono::steady_clock::now();
				const AirWreck::Mesh Made = Mask > 0 ? AirWreck::CutPart(Whole, Mask, 0.2, Heart, Screws) : AirWreck::CutScrap(Whole, -1 - Mask, 1, Heart);
				const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count();
				if (Ms > SlowPack) { SlowPack = Ms; SlowPackWas = This; }
				const Seen S = Look(Made, Way);
				Check(S.Faces > 60 && S.Faces < Hers.Faces + 55000 && S.Odd == 0, This + ": something of her cut, every point finite (" + std::to_string(S.Faces) + " faces, " + std::to_string(S.Odd) + " odd)");
				Check(S.Turned * 10 < S.Faces, This + ": wound as hers are (" + std::to_string(S.Turned) + " of " + std::to_string(S.Faces) + " not)");
				Check(OddSheets(Made) == 0, This + ": every point on a sheet (" + std::to_string(OddSheets(Made)) + " not)");
				// (a point of hers taken as it was is where it was on her sheet; and her stars go with the part they are on)
				size_t Moved = 0, Kept = 0, Torn = 0, Stars[2] = { 0, 0 }, Blades = 0;
				for (size_t K = 0; K < Made.Count(); ++K)
				{
					const std::array<float, 2> At{ Made.Sheet[K * 2], Made.Sheet[K * 2 + 1] };
					Blades += Made.Colours[K * 3] == 1 && Made.Colours[K * 3 + 1] == 2 && Made.Colours[K * 3 + 2] == 3 ? 1 : 0;
					if (At[0] == Whole.Plain[0] && At[1] == Whole.Plain[1]) { ++Torn; continue; }
					const auto Known = Places.find({ Made.Points[K * 3], Made.Points[K * 3 + 1], Made.Points[K * 3 + 2] });
					if (Known == Places.end()) continue;
					++Kept;
					bool bThere = false;
					for (const std::array<float, 2>& Each : Known->second) bThere = bThere || std::fabs(Each[0] - At[0]) + std::fabs(Each[1] - At[1]) < 0.002f;
					Moved += bThere ? 0 : 1;
				}
				for (size_t T = 0; T < Made.Inks.size(); ++T)
				{
					if (Made.Inks[T] >= AirWreck::LaidA) ++Stars[Made.Points[static_cast<size_t>(Made.Triangles[T * 3]) * 3 + 1] > 0.f ? 0 : 1];
				}
				Check(Moved == 0 && (Mask < 0 || Kept > 100), This + ": her skin where it was on her sheets (" + std::to_string(Moved) + " of " + std::to_string(Kept) + " not)");
				Check(Torn > 30, This + ": what is torn open in plain paint (" + std::to_string(Torn) + " points)");
				if (Mask > 0)
				{
					Check((Stars[0] > 0) == ((Mask & AirWreck::Starboard) != 0) && (Stars[1] > 0) == ((Mask & AirWreck::Port) != 0), This + ": her stars on the wings that have them");
					const size_t Many = ((Mask & AirWreck::Starboard) != 0 ? 1u : 0u) + ((Mask & AirWreck::Port) != 0 ? 1u : 0u) + ((Mask & AirWreck::Body) != 0 ? 1u : 0u) + ((Mask & AirWreck::Tail) != 0 ? 1u : 0u);
					Check(Blades == Many * 3, This + ": the airscrews of that part of her, whole (" + std::to_string(Blades) + " points)");
					AirWreck::Vec Bare;
					Check(AirWreck::CutPart(Whole, Mask, 0.2, Bare).Count() + Many * 3 == Made.Count(), This + ": and none where none are given");
				}
				const std::vector<AirWreck::Mesh> Inks = AirWreck::ByInk(Made);
				double Area = 0.0;
				size_t Faces = 0, Strange = 0;
				for (size_t In = 0; In < Inks.size(); ++In)
				{
					const Seen One = Look(Inks[In], Way);
					Area += One.Area;
					Faces += Inks[In].Inks.size();
					Strange += static_cast<size_t>(One.Odd) + (Inks[In].Count() > 0 ? static_cast<size_t>(OddSheets(Inks[In])) : 0);
					for (const uint8_t Each : Inks[In].Inks) Strange += Each == In ? 0 : 1;
				}
				Check(Inks.size() == static_cast<size_t>(AirWreck::InksAll) && Faces == Made.Inks.size() && Strange == 0 && std::fabs(Area - S.Area) < 1e-3 * S.Area, This + ": all of it in its inks, a mesh each");
			}
		}
	}
	Check(Packs >= 58, "at least 29 painted aircraft, close to and further off (" + std::to_string(Packs) + ")");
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
	Check(Count(Battle, "if (bTornHeld && WreckRest(*Lit, Mesh, P, Away))") == 1 && Count(Battle, "if (!bTornHeld && bCopiesOn") == 2, "one that has lost a wing drawn as what is left of her, never as a copy of her whole");
	Check(Count(Battle, "WreckRead();") == 1 && Count(Battle, "WreckTick();") == 1, "read as a battle opens, and tidied each frame");
	Check(Count(Scene, "State->RealWreckOn") >= 1, "the row read by the scene's side");
	Check(Count(Show, "enum PartOf : int { PartBody = 1, PartStarboard = 2, PartPort = 4, PartTail = 8 };") == 1, "her parts' bits as the flight core names them");
	Check(Count(Scene, "AirWreck::TakeHull(Mesh, Pack->Hull, Level, Middle);") == 1 && Count(Scene, "AirWreck::TakeInk(Mesh, Level == 0 ? Laid->Ink : Laid->Far, Level, Middle);") == 1, "a painted one read out of the mesh she wears, her stars with it");
	Check(Count(Scene, "bRest ? AirWreck::CutPart(Of, Mask, PartsAt, Heart) : AirWreck::CutPart(Of, Mask, PartsAt, Heart, Whole->Screws)") == 1, "what falls takes its airscrews along; what is left of her has discs that turn");
	Check(Count(Scene, "WreckPaint(Fresh, ") == 2 && Count(Scene, "Made.Skin->Worn[From + K]") == 1 && Count(Scene, "HullDirts[From + K]") == 1, "each piece in the inks of the aircraft it fell from");
	Check(Count(Scene, "AirWreck::TakeInk(Numbered, Whole->Level == 0 ? Own->Ink : Own->Far, Whole->Level, Whole->Middle);") == 1 && Count(Scene, "(Piece.Mask & (AirWreck::Body | AirWreck::Tail)) != 0)") == 1
			&& Count(Scene, "Key += FString::Printf(TEXT(\"|of %d\"), Piece.Of);") == 1, "a part with her side on it wears her own number, and is no other's");
	Check(Count(Scene, "Piece.Level = Made.Skin.IsValid() && Away < AirHull::LevelFromM[1] ? 0 : 1;") == 1, "the new B-17 never cut at her finest");
	const std::string Skins = Read("Battle/AirBattleSkins.inl"), HullSide = Read("Battle/AirBattleHull.inl");
	Check(Count(Skins, "if (!State || State->RealWreckOn != 1)") == 1 && Count(HullSide, "RealWreckOn != 1") >= 1, "what is laid on her kept for the cutter while the row is on");
	Check(Count(HullSide, "if (!bPainted || State->RealWreckOn != 1)") == 1, "and her own number with it");
	std::printf("%s", Sizes.c_str());
	std::printf("air_wreck_test: %d painted shapes, the slowest cut %.1f ms (%s)\n", Packs, SlowPack, SlowPackWas.c_str());
	std::printf("air_wreck_test: %d checks, %d failed; %d shapes; the slowest cut %.1f ms (%s), the most faces %d (%s)\n", Checks, Failed, Files, Slowest, SlowestWas.c_str(), MostFaces, MostWas.c_str());
	return Failed ? 1 : 0;
}
