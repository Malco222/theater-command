// The dressed men's test (release 2, the row "clothmen": LandMen::Crowd::SetCloth, Battle/LandClothPack.h and
// Battle/LandClothChip.inl). Plays a recorded ground battle twice at 60 frames a second with the eye among the thickest
// knot of men (as the pose bank's test does), once with every army that has a dressed file dressed and once as before,
// thrift on in both as the scene has it, and checks
//   - the battle is the same: every shot, throw and fall at its own time, every man where he was;
//   - who the men are: no two neighbours the same man (build, kit, wear, face), kit by the file's own shares;
//   - how they move: which gaits they go by, how far a planted foot slides beside the plain men's;
//   - the bones handed to the chip: finite, near, and a point bent by the chip's own text where LandMen's bones put it,
//     its place a frame before the place it was sent the frame before;
//   - a man a shell takes an arm or a leg off (his file's gore twin) stays dressed: the same man, his own set's heads, each
//     limb drawn whole or torn as its bones lie, never both and never neither;
//   - the cost: Update, the bones' packing, the lines and runs sent a frame, and the triangles in the picture at Brian's
//     window (1,436 lines).
// Usage: land_cloth_test <recording.json> <soldiers folder> <armies.json> [USA=JAP,GER=CHN]
// (the last: the same recording fought by other armies, so that each of the nine is seen in a battle)
// LAND_SHOW_LIFE=x (2 by default), LAND_CLOTH_SECONDS=s plays only the first s seconds.
#include "land_json.h"
#include "land_cloth_chip.h"
#include "Battle/LandClothPack.h"
#include "Battle/LandMen.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

using namespace LandMen;
namespace Chip = LandClothChipCpp;

namespace
{
	std::string ReadFile(const std::string& Path)
	{
		std::ifstream F(Path, std::ios::binary);
		std::stringstream S;
		S << F.rdbuf();
		return S.str();
	}
	/** A recording with other armies in the place of its own: Swaps as "USA=JAP,GER=CHN". */
	std::string FoughtBy(std::string Text, const std::string& Swaps)
	{
		std::map<std::string, std::string> To;
		std::stringstream List(Swaps);
		for (std::string One; std::getline(List, One, ',');)
		{
			const size_t Eq = One.find('=');
			if (Eq != std::string::npos) To["\"" + One.substr(0, Eq) + "\""] = "\"" + One.substr(Eq + 1) + "\"";
		}
		// (by way of a mark of its own, so that USA=GER,GER=USA changes places)
		int Mark = 0;
		for (int Pass = 0; Pass < 2; ++Pass)
		{
			Mark = 0;
			for (const auto& KV : To)
			{
				const std::string Between = "\"@" + std::to_string(Mark++) + "\"";
				const std::string& From = Pass ? Between : KV.first;
				const std::string& Into = Pass ? KV.second : Between;
				for (size_t P = Text.find(From); P != std::string::npos; P = Text.find(From, P + Into.size())) Text.replace(P, From.size(), Into);
			}
		}
		return Text;
	}
	/** The armies and special men with a dressed file, by name. */
	std::vector<std::string> DressedArmies(const std::string& Folder)
	{
		std::vector<std::string> Out;
		std::error_code None;
		for (const auto& F : std::filesystem::directory_iterator(Folder, None))
		{
			const std::string Name = F.path().filename().string();
			// (a gore twin's is its army's, read with it; a sailor's has no far level: Tools/ship_crew/ship_crew_cloth_test.cpp)
			if (Name.find("_gore.") != std::string::npos || Name.find("_sailor.") != std::string::npos) continue;
			if (Name.rfind("soldier_", 0) == 0 && F.path().extension() == ".json") Out.push_back(Name.substr(8, Name.size() - 13));
		}
		std::sort(Out.begin(), Out.end());
		return Out;
	}
	double Ms(std::chrono::steady_clock::time_point A, std::chrono::steady_clock::time_point B) { return std::chrono::duration<double, std::milli>(B - A).count(); }

	/** The recording's ground (as the men's cloud test reads it). */
	struct Field
	{
		int Cols = 1, Rows = 1;
		double Cell = 25.0;
		std::vector<float> H;
		double At(int C, int R) const
		{
			C = std::max(0, std::min(Cols - 1, C));
			R = std::max(0, std::min(Rows - 1, R));
			return static_cast<double>(H[static_cast<size_t>(R) * static_cast<size_t>(Cols) + static_cast<size_t>(C)]);
		}
		Ground operator()(double X, double Y) const
		{
			const double FX = X / Cell - 0.5, FY = Y / Cell - 0.5;
			const int C0 = static_cast<int>(std::floor(FX)), R0 = static_cast<int>(std::floor(FY));
			const double U = FX - C0, V = FY - R0;
			const double H00 = At(C0, R0), H10 = At(C0 + 1, R0), H01 = At(C0, R0 + 1), H11 = At(C0 + 1, R0 + 1);
			Ground G;
			G.Height = static_cast<float>(H00 * (1 - U) * (1 - V) + H10 * U * (1 - V) + H01 * (1 - U) * V + H11 * U * V);
			const double DX = ((H10 - H00) * (1 - V) + (H11 - H01) * V) / Cell;
			const double DY = ((H01 - H00) * (1 - U) + (H11 - H10) * U) / Cell;
			const double L = std::sqrt(DX * DX + DY * DY + 1.0);
			G.Normal = { static_cast<float>(-DX / L), static_cast<float>(-DY / L), static_cast<float>(1.0 / L) };
			return G;
		}
	};

	double Quantile(std::vector<double> V, double Q)
	{
		if (V.empty()) return 0.0;
		std::sort(V.begin(), V.end());
		return V[std::min(V.size() - 1, static_cast<size_t>(Q * static_cast<double>(V.size() - 1) + 0.5))];
	}
	double Mean(const std::vector<double>& V)
	{
		double S = 0.0;
		for (const double X : V) S += X;
		return V.empty() ? 0.0 : S / static_cast<double>(V.size());
	}

	/** A shot, a throw or a fall: what may not move with a man's looks. (His footfalls are his own gait's.) */
	bool Fought(const Event& E) { return E.Fx == "muzzle_flash" || E.Fx == "mortar" || E.Fx == "grenade_release" || E.Fx == "slump" || E.Fx == "body_fall"; }

	/** Where his feet are on the field, as he is drawn: a dressed man (Line given) between his two poses, a plain one in
	 * his pose. */
	bool Foot(const Crowd& C, int Man, const int Bones[2], const Vec3 Soles[2], const LandClothPack::Gone* At, const float* Line, double Out[2][3])
	{
		const Xform* M = C.ModelOf(Man);
		if (!M) return false;
		const Xform& W = C.WorldFrame(Man);
		for (int F = 0; F < 2; ++F)
		{
			const Vec3 P = W.Point((Line ? LandClothPack::Shown(*At, Line, Bones[F]) : M[Bones[F]]).Point(Soles[F]));
			Out[F][0] = static_cast<double>(P.X);
			Out[F][1] = static_cast<double>(P.Y);
			Out[F][2] = static_cast<double>(P.Z);
		}
		return true;
	}

	/** The chip's glue (Tools/build_content.py, build_land_cloth), over a line of the bones' picture. */
	Chip::float3 Bent(const ClothLevel& L, int P, const float* Line, int Half, float Gone, bool bFar, bool* bOutWorn, float Kit)
	{
		Chip::FLandCloth Cloth;
		Cloth.Pad = 0.f;
		const size_t K = static_cast<size_t>(P);
		const auto Load = [Line](int X) { const float* T = Line + X * 4; return Chip::float4(T[0], T[1], T[2], T[3]); };
		const int To = Half * LandClothPack::BonesWide, From = LandClothPack::BonesWide - To;
		const int A = L.Part[K] * 3, B = bFar ? A : L.Part2[K] * 3;
		const float Share = bFar ? 0.f : L.W2[K];
		Chip::float4 R[3];
		for (int I = 0; I < 3; ++I) R[I] = Cloth.Row(Load(From + A + I), Load(From + B + I), Load(To + A + I), Load(To + B + I), Share, Gone);
		if (bOutWorn) *bOutWorn = Cloth.Worn(static_cast<float>(L.Kit[K]), Kit) > 0.5f;
		return Cloth.Bend(Chip::float3(L.At[K * 3], L.At[K * 3 + 1], L.At[K * 3 + 2]), Chip::float3(L.Facing[K * 3], L.Facing[K * 3 + 1], L.Facing[K * 3 + 2]), R[0], R[1], R[2]).At;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::fprintf(stderr, "usage: land_cloth_test <recording.json> <soldiers folder> <armies.json> [USA=JAP,GER=CHN]\n");
		return 2;
	}
	int Fails = 0;
	auto Fail = [&](const char* Fmt, auto... Args) {
		++Fails;
		if (Fails <= 40)
		{
			std::printf("  FAIL: ");
			if constexpr (sizeof...(Args) == 0) std::fputs(Fmt, stdout);
			else std::printf(Fmt, Args...);
			std::printf("\n");
		}
	};

	// The chip's small sums by themselves.
	{
		Chip::FLandCloth C;
		C.Pad = 0.f;
		for (int Kit = 0; Kit < 24; ++Kit)
		{
			for (const uint32_t Mask : { 0u, 1u << Kit, 0xFFFFFFu, 0xFFFFFFu & ~(1u << Kit), 0x5A5A5Au })
			{
				if ((C.Worn(static_cast<float>(Kit), static_cast<float>(Mask)) > 0.5f) != ((Mask >> Kit & 1u) != 0u)) Fail("kit %d of mask %06x read wrong", Kit, Mask);
			}
		}
		if (C.Worn(255.f, 0.f) < 0.5f) Fail("what is always worn is not");
		const float T[3] = { 0.913f, 1.f, 1.207f };
		const Chip::float3 Back = C.Tone(LandClothPack::PackTone(T));
		if (std::fabs(Back.x - T[0]) > 0.005f || std::fabs(Back.y - T[1]) > 0.005f || std::fabs(Back.z - T[2]) > 0.005f) Fail("a tone came back %.3f %.3f %.3f", static_cast<double>(Back.x), static_cast<double>(Back.y), static_cast<double>(Back.z));
		// (a flat piece leaning a tenth toward the picture's right: its facing leans that way in the world, whichever way
		// round the pixels and the picture lie)
		for (const float Turn : { 1.f, -1.f })
		{
			for (const float Down : { 1.f, -1.f })
			{
				const Chip::float3 N = C.Relief(Chip::float3(0, 0, 1), Chip::float3(0.01f, 0, 0), Chip::float3(0, 0.01f * Down, 0), Chip::float2(0.02f * Turn, 0), Chip::float2(0, 0.02f), Chip::float2(0.1f, 0.05f));
				if (std::fabs(N.x - 0.1f * Turn) > 0.01f || std::fabs(N.y - 0.05f * Down) > 0.01f || N.z < 0.9f) Fail("the relief leans %.3f %.3f %.3f", static_cast<double>(N.x), static_cast<double>(N.y), static_cast<double>(N.z));
			}
		}
		std::set<int> Seen;
		for (int M = 0; M < 2400; ++M) Seen.insert(LandClothPack::LineOf(M));
		if (Seen.size() != 2400u || *Seen.begin() != 0 || *Seen.rbegin() != 2399) Fail("the lines of 2,400 men are not 2,400 lines");
		int L = 0;
		for (const double Px : { 1000.0, 470.0, 455.0, 440.0, 430.0, 160.0, 145.0, 140.0, 49.0, 47.0, 51.0, 53.0 }) L = LandClothPack::LevelOf(Px, L);
		if (L != 2) Fail("the levels with their give end at %d", L);
	}

	const std::string RecText = FoughtBy(ReadFile(Argv[1]), Argc > 4 ? Argv[4] : "");
	LandJson::Value Rec;
	std::string Err;
	if (RecText.empty() || !LandJson::Parse(RecText, Rec)) { std::printf("cannot read %s\n", Argv[1]); return 1; }
	std::map<std::string, std::shared_ptr<Soldier>> Plain, Cloths;
	std::map<std::string, std::pair<Soldier, Soldier>> Twins; // (as before, and dressed)
	int DressedFiles = 0;
	for (const std::string& Army : DressedArmies(std::string(Argv[2]) + "/Cloth"))
	{
		const std::string Name = "/soldier_" + Army + ".json";
		const std::string Text = ReadFile(Argv[2] + Name);
		if (Text.empty()) continue;
		auto S = std::make_shared<Soldier>(), D = std::make_shared<Soldier>();
		if (!S->Load(Text, Err) || !D->Load(Text, Err)) { std::printf("cannot read %s: %s\n", Name.c_str(), Err.c_str()); return 1; }
		const std::string Cloth = ReadFile(std::string(Argv[2]) + "/Cloth" + Name);
		if (!Cloth.empty())
		{
			std::string No;
			const size_t Clips = D->Clips.size();
			if (D->Dress("{\"levels\": {}}", No) || D->Dressed || D->Clips.size() != Clips) Fail("an empty dressed file was taken");
			const auto A = std::chrono::steady_clock::now();
			if (!D->Dress(Cloth, Err)) { std::printf("cannot dress %s: %s\n", Army.c_str(), Err.c_str()); return 1; }
			std::printf("%s dressed in %.0f ms: %zu clips (%zu before); points %d, %d, %d, %d; %zu faces\n", Army.c_str(), Ms(A, std::chrono::steady_clock::now()), D->Clips.size(), Clips,
				D->Dressed->Body[0].Points, D->Dressed->Body[1].Points, D->Dressed->Body[2].Points, D->Dressed->Body[3].Points, D->Dressed->Heads[0].size());
			if (static_cast<int>(D->Bones.size()) > LandClothPack::MostBones) Fail("%s has %d bones, more than a line holds", Army.c_str(), static_cast<int>(D->Bones.size()));
			++DressedFiles;
			// His gore twin.
			const std::string Gore = "/soldier_" + Army + "_gore.json", GoreText = ReadFile(Argv[2] + Gore);
			if (!GoreText.empty())
			{
				auto& [Before, Twin] = Twins[Army];
				if (!Before.Load(GoreText, Err) || !Twin.Load(GoreText, Err)) { std::printf("cannot read %s: %s\n", Gore.c_str(), Err.c_str()); return 1; }
				if (Twin.DressTorn(*D, "{\"levels\": {}}", No) || Twin.Dressed) Fail("an empty torn file was taken");
				if (!Twin.DressTorn(*D, ReadFile(std::string(Argv[2]) + "/Cloth" + Gore), Err)) { std::printf("cannot dress %s's gore twin: %s\n", Army.c_str(), Err.c_str()); return 1; }
				const LandMen::Cloth& Torn = *Twin.Dressed;
				if (Torn.Limbs.size() != 4) Fail("%s's twin has %d limbs", Army.c_str(), static_cast<int>(Torn.Limbs.size()));
				for (int Lv = 0; Lv < LandMen::Cloth::Levels; ++Lv)
				{
					const ClothLevel& B = Torn.Body[Lv];
					const size_t P = static_cast<size_t>(B.Points);
					bool bWhole = B.At.size() == P * 3 && B.Facing.size() == P * 3 && B.Uv.size() == (Lv < 3 ? P * 2 : 0) && B.Part.size() == P && B.Part2.size() == P && B.W2.size() == P && B.Paint.size() == P && B.Kit.size() == P
						&& B.Kind.size() == P && B.Tint.size() == P * 3 && (B.Mul.empty() || B.Mul.size() == P * 4);
					for (const uint32_t T : B.Triangles) bWhole = bWhole && T < P;
					for (const uint8_t K : B.Kit) bWhole = bWhole && (K == 255 || K < Torn.Kits.size());
					if (!bWhole) Fail("%s's twin at level %d is not whole", Army.c_str(), Lv);
				}
			}
		}
		Plain[Army] = S;
		Cloths[Army] = D;
	}
	Field Fd;
	{
		const LandJson::Value& F = Rec["field"];
		Fd.Cols = F["cols"].Int(120);
		Fd.Rows = F["rows"].Int(80);
		Fd.Cell = F["cell"].Num(25.0);
		for (size_t I = 0; I < F["height"].Count(); ++I) Fd.H.push_back(static_cast<float>(F["height"].At(I).Num()));
		if (Fd.H.size() != static_cast<size_t>(Fd.Cols) * static_cast<size_t>(Fd.Rows)) { std::printf("field heights do not fit its cells\n"); return 1; }
	}
	const GroundFn GroundAt = [&Fd](double X, double Y) { return Fd(X, Y); };
	const char* LifeEnv = std::getenv("LAND_SHOW_LIFE");
	const double Life = LifeEnv ? std::atof(LifeEnv) : 2.0;

	Crowd C, L; // dressed, and as before
	for (int K = 0; K < 2; ++K)
	{
		Crowd& One = K ? L : C;
		One.SetLife(Life);
		for (const auto& KV : K ? Plain : Cloths) One.AddSoldier(KV.first, KV.second);
		for (const auto& KV : Twins)
		{
			std::string Why;
			if (!One.AddGore(KV.first, K ? KV.second.first : KV.second.second, Why)) Fail("%s's gore twin was not taken: %s", KV.first.c_str(), Why.c_str());
		}
		One.SetGore(true);
		if (!One.ReadArmies(ReadFile(Argv[3]), Err)) { std::printf("cannot read %s: %s\n", Argv[3], Err.c_str()); return 1; }
		One.SetRunStyles(true);
		if (K == 0) One.SetCloth(true);
		if (!One.Build(RecText, GroundAt, Err)) { std::printf("cannot build the crowd: %s\n", Err.c_str()); return 1; }
		One.SetThrift(true);
	}
	const int N = C.Count();
	int DressedMen = 0;
	for (int I = 0; I < N; ++I) DressedMen += C.Dressed(I);
	std::printf("%s%s%s: %d men, %d of them dressed, %d sets\n", Argv[1], Argc > 4 ? " fought by " : "", Argc > 4 ? Argv[4] : "", N, DressedMen, C.ClothSets());
	if (DressedFiles == 0 || DressedMen == 0)
	{
		std::printf("land cloth: nobody to dress here\n");
		return Fails ? 1 : 0;
	}

	// Who they are.
	{
		std::set<std::tuple<uint32_t, int, int, int, int, int>> Unlike;
		std::map<std::string, int> Carried;
		std::map<int, int> Faces, Hats;
		double Tall[2] = { 9.0, 0.0 }, Wide[2] = { 9.0, 0.0 };
		int LikeNext = 0, Pairs = 0;
		int Last = -1;
		for (int I = 0; I < N; ++I)
		{
			if (!C.Dressed(I)) continue;
			const Crowd::ClothMan& M = C.ClothOf(I);
			const Cloth& File = *C.ClothSetFile(C.ClothSet(I))->Dressed;
			for (size_t K = 0; K < File.Kits.size(); ++K) Carried[File.Kits[K]] += (M.Kit >> K & 1u) != 0u;
			++Faces[M.Face];
			++Hats[M.Finish];
			Unlike.insert({ M.Kit, M.Face, M.Finish, static_cast<int>(M.Bleach * 10.f), static_cast<int>(M.Dirt * 10.f), static_cast<int>(M.Size[2] * 100.f) });
			Tall[0] = std::min(Tall[0], static_cast<double>(M.Size[2]));
			Tall[1] = std::max(Tall[1], static_cast<double>(M.Size[2]));
			Wide[0] = std::min(Wide[0], static_cast<double>(M.Size[1]));
			Wide[1] = std::max(Wide[1], static_cast<double>(M.Size[1]));
			if (Last >= 0)
			{
				const Crowd::ClothMan& B = C.ClothOf(Last);
				++Pairs;
				LikeNext += M.Kit == B.Kit && M.Face == B.Face && M.Finish == B.Finish && std::fabs(M.Size[2] - B.Size[2]) < 0.01f;
			}
			Last = I;
		}
		std::printf("who they are: %zu of %d unlike every other; height %.2f to %.2f of the file's, breadth %.2f to %.2f; %zu faces; %d of %d neighbours alike\n  carried:", Unlike.size(), DressedMen,
			Tall[0], Tall[1], Wide[0], Wide[1], Faces.size(), LikeNext, Pairs);
		for (const auto& KV : Carried) std::printf(" %s %.0f%%", KV.first.c_str(), 100.0 * KV.second / DressedMen);
		std::printf("\n  another helmet:");
		for (const auto& KV : Hats) std::printf(" %d: %d,", KV.first, KV.second);
		std::printf("\n");
		if (LikeNext * 20 > Pairs) Fail("%d of %d neighbours are the same man", LikeNext, Pairs);
		if (Tall[1] - Tall[0] < 0.05) Fail("they are all one height");
	}

	// The feet to read, by file: the balls of the feet, their soles at rest.
	int Feet[2] = { -1, -1 };
	Vec3 Soles[2];
	{
		const Soldier& S = *C.ClothSetFile(0);
		const char* Names[2] = { "ball_l", "ball_r" };
		for (int F = 0; F < 2; ++F)
		{
			Feet[F] = S.BoneIndex(Names[F]);
			if (Feet[F] < 0) { std::printf("no %s\n", Names[F]); return 1; }
			Soles[F] = S.Bones[static_cast<size_t>(Feet[F])].Head;
			Soles[F].Z = 0.f;
		}
	}

	const double Dt = 1.0 / 60.0;
	double End = Rec["end"].Num(270.0) + 12.0;
	if (const char* Secs = std::getenv("LAND_CLOTH_SECONDS")) End = std::min(End, std::atof(Secs));
	const int Frames = static_cast<int>(std::ceil(End / Dt)) + 1;
	const size_t LineFloats = static_cast<size_t>(LandClothPack::Wide) * 4;
	std::vector<float> Cells(static_cast<size_t>(LandClothPack::LinesFor(N)) * LineFloats, 0.f);
	std::vector<uint8_t> Marked(static_cast<size_t>(LandClothPack::LinesFor(N)), 0);
	std::vector<LandClothPack::Gone> At(static_cast<size_t>(N));
	std::vector<int> Level(static_cast<size_t>(N), -1);
	std::vector<std::pair<int, int>> ToSend;
	std::vector<double> UpdC, UpdL, Pack, LinesSent, RunsSent, Tris, NearMen;
	std::map<std::string, long> GaitTime;
	std::map<std::string, std::vector<double>> Beat;
	std::vector<double> SlipC, SlipL;
	struct Trod { bool bHave = false; double P[2][3] = {}; double X = 0, Y = 0; };
	std::vector<Trod> TrodC(static_cast<size_t>(N)), TrodL(static_cast<size_t>(N));
	// (a point of a few men's followed a frame: the place it is said to have had against the place it had)
	std::vector<Chip::float3> Followed(static_cast<size_t>(N));
	std::vector<uint8_t> HaveFollowed(static_cast<size_t>(N), 0);
	std::vector<int> FollowedSet(static_cast<size_t>(N), -1);
	double BentWorst = 0.0, ThenWorst = 0.0, FarWorst = 0.0, Reach = 0.0, PlaceWorst = 0.0;
	const int SetsAtFirst = C.ClothSets();
	std::map<int, int> GoredMen; // (a gored man, and his limbs off)
	double Thrown = 0.0;
	long BentPoints = 0, EventsC = 0, EventsOff = 0, Held = 0, Posed = 0, LeftUnkit = 0;
	double EyeX = 0, EyeY = 0, EyeF = 0;
	std::vector<Event> Fc, Fl;
	for (int Fr = 0; Fr < Frames; ++Fr)
	{
		const double T = Fr * Dt;
		if (Fr % 60 == 0)
		{
			int Best = -1, BestN = -1;
			std::vector<double> X(static_cast<size_t>(N)), Y(static_cast<size_t>(N));
			for (int I = 0; I < N; ++I)
			{
				double Z;
				float F;
				L.PlaceOf(I, X[static_cast<size_t>(I)], Y[static_cast<size_t>(I)], Z, F);
			}
			for (int I = 0; I < N; ++I)
			{
				if (!L.Visible(I) || !C.Dressed(I)) continue;
				int Near25 = 0;
				for (int K = 0; K < N; ++K)
				{
					const double DX = X[static_cast<size_t>(K)] - X[static_cast<size_t>(I)], DY = Y[static_cast<size_t>(K)] - Y[static_cast<size_t>(I)];
					Near25 += DX * DX + DY * DY < 625.0;
				}
				if (Near25 > BestN) { BestN = Near25; Best = I; }
			}
			if (Best >= 0)
			{
				double X0, Y0, Z0;
				float F;
				L.PlaceOf(Best, X0, Y0, Z0, F);
				EyeF = static_cast<double>(F);
				EyeX = X0 - 6.0 * std::sin(EyeF);
				EyeY = Y0 - 6.0 * std::cos(EyeF);
			}
		}
		const double EyeZ = static_cast<double>(Fd(EyeX, EyeY).Height) + 1.7;
		C.SetEye(EyeX, EyeY, EyeZ);
		L.SetEye(EyeX, EyeY, EyeZ);
		const auto T0 = std::chrono::steady_clock::now();
		C.Update(T);
		const auto T1 = std::chrono::steady_clock::now();
		L.Update(T);
		const auto T2 = std::chrono::steady_clock::now();
		UpdC.push_back(Ms(T0, T1));
		UpdL.push_back(Ms(T1, T2));

		// The same battle.
		Fc.clear();
		Fl.clear();
		for (const Event& E : C.Events()) if (Fought(E)) Fc.push_back(E);
		for (const Event& E : L.Events()) if (Fought(E)) Fl.push_back(E);
		EventsC += static_cast<long>(Fc.size());
		bool bOff = Fc.size() != Fl.size();
		for (size_t K = 0; !bOff && K < Fc.size(); ++K) bOff = Fc[K].Man != Fl[K].Man || Fc[K].Fx != Fl[K].Fx || std::fabs(Fc[K].T - Fl[K].T) > 1e-9;
		if (bOff && ++EventsOff <= 3)
		{
			std::printf("  unlike at %.2f s:", T);
			for (const Event& E : Fc) std::printf(" [%d %s %.3f]", E.Man, E.Fx.c_str(), E.T);
			std::printf(" against");
			for (const Event& E : Fl) std::printf(" [%d %s %.3f]", E.Man, E.Fx.c_str(), E.T);
			std::printf("\n");
		}
		double Drawn = 0.0, Close = 0.0;
		double PackMs = 0.0;
		for (int I = 0; I < N; ++I)
		{
			const size_t Iz = static_cast<size_t>(I);
			if (C.Visible(I) != L.Visible(I)) { Fail("man %d seen in one and not the other at %.2f s", I, T); continue; }
			if (C.Visible(I) && !C.Dressed(I) && C.ClothSet(I) < 0 && Twins.count(C.Info(I).FileArmy)) Fail("man %d is undressed at %.2f s", I, T);
			if (!C.Visible(I) || !C.Dressed(I)) { At[Iz].bLive = false; HaveFollowed[Iz] = 0; TrodC[Iz].bHave = TrodL[Iz].bHave = false; Level[Iz] = -1; continue; }
			double X, Y, Z, X2, Y2, Z2;
			float F, F2;
			C.PlaceOf(I, X, Y, Z, F);
			L.PlaceOf(I, X2, Y2, Z2, F2);
			PlaceWorst = std::max(PlaceWorst, std::hypot(X - X2, Y - Y2));

			const Xform* M = C.ModelOf(I);
			const Soldier& S = *C.ClothSetFile(C.ClothSet(I));
			const Cloth& File = *S.Dressed;
			const int NB = static_cast<int>(S.Bones.size());
			const size_t HeadSet = static_cast<size_t>(C.ClothHeadSet(C.ClothSet(I)));
			const std::vector<ClothLevel>* Heads = C.ClothSetFile(static_cast<int>(HeadSet))->Dressed->Heads;
			if (Heads[0].empty()) Fail("man %d has no head", I);
			// Struck by a shell: each limb whole or torn, as its bones lie.
			if (!File.Limbs.empty())
			{
				int Off = 0;
				for (const Cloth::Limb& Limb : File.Limbs)
				{
					uint32_t Want = Limb.Whole, All = Limb.Whole;
					for (const auto& [Bone, Bit] : Limb.Off)
					{
						All |= Bit;
						const LandMen::Bone& B = S.Bones[static_cast<size_t>(Bone)];
						const Vec3 P = M[Bone].Point(B.Head), Q = M[B.Parent].Point(B.Head);
						if (Want == Limb.Whole && std::hypot(P.X - Q.X, P.Y - Q.Y, P.Z - Q.Z) > 0.01f) Want = Bit;
					}
					Off += Want != Limb.Whole;
					if ((C.ClothOf(I).Kit & All) != Want) Fail("man %d's limb is drawn wrong at %.2f s: %06x of %06x, not %06x", I, T, C.ClothOf(I).Kit & All, All, Want);
				}
				int& Most = GoredMen[I];
				Most = std::max(Most, Off);
			}
			const uint32_t Before = At[Iz].PoseNo;
			const bool bLive = At[Iz].bLive;
			const auto P0 = std::chrono::steady_clock::now();
			float* Line = Cells.data() + static_cast<size_t>(LandClothPack::LineOf(I)) * LineFloats;
			if (LandClothPack::Step(At[Iz], M, NB, C.PoseNo(I), C.HeldFor(I), Line)) Marked[static_cast<size_t>(LandClothPack::LineOf(I))] = 1;
			PackMs += Ms(P0, std::chrono::steady_clock::now());
			if (bLive && Before == C.PoseNo(I)) ++Held; else ++Posed;

			const double Seen = std::max(0.25, static_cast<double>(C.SeenDistance(I)));
			const double Pixels = 1.8 * 1436.0 / (2.0 * std::tan(25.0 * 3.14159265358979 / 180.0)) / Seen;
			Level[Iz] = LandClothPack::LevelOf(Pixels, Level[Iz]);
			const size_t Lv = static_cast<size_t>(Level[Iz]);
			// (in the picture: within 37 degrees of the way the eye looks, the width of his window's)
			{
				const double DX = X - EyeX, DY = Y - EyeY, D = std::max(0.1, std::hypot(DX, DY));
				if ((DX * std::sin(EyeF) + DY * std::cos(EyeF)) / D > 0.7986)
				{
					Drawn += static_cast<double>(File.Body[Lv].Triangles.size() / 3 + (Heads[Lv].empty() ? 0 : Heads[Lv][0].Triangles.size() / 3));
					Close += Lv < 2;
				}
			}

			// His gait, and his feet on the ground while he is near and posed every frame.
			const Playing P = C.PlayingOf(I);
			if (P.bGait && P.Speed > 0.5f)
			{
				++GaitTime[P.Clip];
				const int Ci = S.ClipIndex(P.Clip);
				if (Ci >= 0 && Fr % 6 == 0) Beat[P.Clip].push_back(static_cast<double>(P.Rate) / Life);
			}
			for (int K = 0; K < 2; ++K)
			{
				const Crowd& One = K ? L : C;
				Trod& Was = K ? TrodL[Iz] : TrodC[Iz];
				Trod Now;
				const Playing Pl = One.PlayingOf(I);
				if (!Pl.bGait || Pl.bBlending || Pl.Speed < 2.f || Seen > 25.0 || !Foot(One, I, Feet, Soles, &At[Iz], K ? nullptr : Line, Now.P)) { Was.bHave = false; continue; }
				Now.X = X;
				Now.Y = Y;
				Now.bHave = true;
				if (Was.bHave)
				{
					const double Went = std::hypot(Now.X - Was.X, Now.Y - Was.Y);
					const int Low = Now.P[0][2] < Now.P[1][2] ? 0 : 1;
					const double Up = Now.P[Low][2] - static_cast<double>(Fd(Now.P[Low][0], Now.P[Low][1]).Height);
					if (Went > 0.01 && Up < 0.03) (K ? SlipL : SlipC).push_back(std::hypot(Now.P[Low][0] - Was.P[Low][0], Now.P[Low][1] - Was.P[Low][1]) / Went);
				}
				Was = Now;
			}

			// The bones finite and about him.
			for (int B = 0; B < NB; ++B)
			{
				double Sum = 0.0;
				for (const float R : M[B].R) Sum += static_cast<double>(R) * static_cast<double>(R);
				const Vec3 Hd = M[B].Point(S.Bones[static_cast<size_t>(B)].Head);
				const double Far = std::sqrt(static_cast<double>(Hd.X * Hd.X + Hd.Y * Hd.Y + Hd.Z * Hd.Z));
				// (a man thrown by a shell flies metres from where he stood)
				const bool bFell = C.Info(I).Dead >= 0.0 && T >= C.Info(I).Dead;
				if (!bFell) Reach = std::max(Reach, Far);
				else if (!File.Limbs.empty()) Thrown = std::max(Thrown, Far);
				// (the radio man's whip stands well over his head)
				const double Most = bFell ? 14.0 : S.Bones[static_cast<size_t>(B)].Name.rfind("whip", 0) == 0 ? 4.6 : 3.5;
				if (!(Sum > 2.4 && Sum < 3.7) || !(Far < Most)) { Fail("man %d's bone %d is wild at %.2f s (%s): %.3f, %.2f m", I, B, T, P.Clip.c_str(), Sum, Far); break; }
			}

			// A point of his: where the chip puts it now, and a frame before.
			const LandClothPack::Gone& G = At[Iz];
			const bool bFar = Lv == 3;
			const ClothLevel& Lod = File.Body[Lv];
			{
				const ClothLevel& Same = File.Body[1];
				const int Pt = static_cast<int>((static_cast<unsigned>(I) * 7919u) % static_cast<unsigned>(Same.Points));
				const Chip::float3 Then = Bent(Same, Pt, Line, G.Half, G.Before, false, nullptr, 0.f);
				const Chip::float3 Now = Bent(Same, Pt, Line, G.Half, G.W, false, nullptr, 0.f);
				// (a man a shell strikes goes on in his gore twin's points, another list)
				if (HaveFollowed[Iz] && FollowedSet[Iz] == C.ClothSet(I))
				{
					const Chip::float3& Was = Followed[Iz];
					ThenWorst = std::max(ThenWorst, static_cast<double>(std::sqrt((Then.x - Was.x) * (Then.x - Was.x) + (Then.y - Was.y) * (Then.y - Was.y) + (Then.z - Was.z) * (Then.z - Was.z))));
				}
				Followed[Iz] = Now;
				HaveFollowed[Iz] = 1;
				FollowedSet[Iz] = C.ClothSet(I);
			}
			if ((Fr + I) % 30 == 0 && G.W >= 1.f)
			{
				const Crowd::ClothMan& Who = C.ClothOf(I);
				for (int Pt = (Fr * 13 + I) % 17; Pt < Lod.Points; Pt += 17)
				{
					const size_t K = static_cast<size_t>(Pt);
					bool bWorn = false;
					const Chip::float3 Got = Bent(Lod, Pt, Line, G.Half, G.W, bFar, &bWorn, static_cast<float>(Who.Kit));
					if (bWorn != (Lod.Kit[K] == 255 || (Who.Kit >> Lod.Kit[K] & 1u) != 0u)) Fail("man %d's kit %d drawn wrong", I, static_cast<int>(Lod.Kit[K]));
					LeftUnkit += !bWorn;
					const Vec3 Rest{ Lod.At[K * 3], Lod.At[K * 3 + 1], Lod.At[K * 3 + 2] };
					const Vec3 One = M[Lod.Part[K]].Point(Rest), Two = M[Lod.Part2[K]].Point(Rest);
					const float W = Lod.W2[K];
					const double Dx = static_cast<double>(One.X + (Two.X - One.X) * W - Got.x), Dy = static_cast<double>(One.Y + (Two.Y - One.Y) * W - Got.y), Dz = static_cast<double>(One.Z + (Two.Z - One.Z) * W - Got.z);
					double& Worst = bFar ? FarWorst : BentWorst;
					Worst = std::max(Worst, std::sqrt(Dx * Dx + Dy * Dy + Dz * Dz));
					++BentPoints;
				}
			}
		}
		Pack.push_back(PackMs);
		LandClothPack::Runs(Marked, ToSend);
		double Rows = 0.0;
		for (const auto& Run : ToSend) Rows += Run.second;
		LinesSent.push_back(Rows);
		RunsSent.push_back(static_cast<double>(ToSend.size()));
		Tris.push_back(Drawn);
		NearMen.push_back(Close);
	}
	std::printf("the same battle: %ld shots, throws and falls, %ld frames with unlike ones; no man over %.4f m from his place\n", EventsC, EventsOff, PlaceWorst);
	if (EventsOff) Fail("%ld frames' shots, throws or falls differ", EventsOff);
	if (PlaceWorst > 1e-6) Fail("a man is %.3f m from his place", PlaceWorst);
	if (EventsC == 0) Fail("no shot was fired");
	int LimbsOff = 0;
	for (const auto& KV : GoredMen)
	{
		LimbsOff += KV.second;
		if (KV.second == 0) Fail("man %d fell by his gore twin with every limb on", KV.first);
	}
	std::printf("struck by shells: %d men fell with a limb off (%d by the crowd's count, %d as before), %d limbs, all in their own uniforms; none of them over %.1f m from where he was\n", static_cast<int>(GoredMen.size()), C.Gored(), L.Gored(), LimbsOff, Thrown);
	std::printf("  they fell at (battle seconds, for -TheaterLandShotFall):");
	for (const auto& KV : GoredMen) std::printf(" %.2f", C.Info(KV.first).Dead);
	std::printf("\n");
	if (C.Gored() != L.Gored() || static_cast<int>(GoredMen.size()) != C.Gored()) Fail("not the same men lost a limb, or one of them was undressed");
	if (C.ClothSets() != SetsAtFirst) Fail("%d sets of men were made while they fought", C.ClothSets() - SetsAtFirst);
	long AllGait = 0;
	for (const auto& KV : GaitTime) AllGait += KV.second;
	std::printf("their gaits (share of the time on the move; how fast each is played against its own pace, p5 to p95):\n ");
	for (const auto& KV : GaitTime)
	{
		std::printf(" %s %.1f%% (%.2f to %.2f)", KV.first.c_str(), 100.0 * static_cast<double>(KV.second) / static_cast<double>(std::max(1L, AllGait)), Quantile(Beat[KV.first], 0.05), Quantile(Beat[KV.first], 0.95));
	}
	std::printf("\n");
	std::printf("a planted foot's slide, of the man's way (median, p90): dressed %.2f, %.2f (%zu); as before %.2f, %.2f (%zu)\n", Quantile(SlipC, 0.5), Quantile(SlipC, 0.9), SlipC.size(),
		Quantile(SlipL, 0.5), Quantile(SlipL, 0.9), SlipL.size());
	if (GaitTime.size() < 6) Fail("only %zu gaits on the field", GaitTime.size());
	for (const auto& KV : GaitTime) if (KV.second * 5 > AllGait * 2 && AllGait > 20000) Fail("two men in five go alike (%s)", KV.first.c_str());
	if (SlipC.size() > 200 && Quantile(SlipC, 0.5) > Quantile(SlipL, 0.5) + 0.05) Fail("the dressed men's feet slide more");
	std::printf("the chip: %ld points, the worst %.4f mm off (the far men's one bone %.1f mm); a frame before, the worst %.4f mm off; %ld points of kit left off; no living man's bone over %.2f m from him\n", BentPoints,
		BentWorst * 1000.0, FarWorst * 1000.0, ThenWorst * 1000.0, LeftUnkit, Reach);
	if (BentWorst > 1e-4) Fail("the chip's points are %.3f mm off", BentWorst * 1000.0);
	if (ThenWorst > 1e-4) Fail("a point's place a frame before is %.3f mm off", ThenWorst * 1000.0);
	if (LeftUnkit == 0) Fail("nobody leaves any kit off");
	std::printf("the cost: Update %.2f ms a frame (p95 %.2f), as before %.2f (%.2f); packing %.3f ms; %.0f lines of bones in %.1f runs a frame (%.2f MB), %.0f%% of men's frames held\n", Mean(UpdC), Quantile(UpdC, 0.95),
		Mean(UpdL), Quantile(UpdL, 0.95), Mean(Pack), Mean(LinesSent), Mean(RunsSent), Mean(LinesSent) * static_cast<double>(LineFloats) * 4.0 / 1048576.0, 100.0 * static_cast<double>(Held) / static_cast<double>(std::max(1L, Held + Posed)));
	std::printf("the picture at 1,436 lines: %.0f thousand triangles of dressed men a frame (p95 %.0f, most %.0f), %.0f men at the two finer sizes (most %.0f)\n", Mean(Tris) / 1000.0, Quantile(Tris, 0.95) / 1000.0,
		Quantile(Tris, 1.0) / 1000.0, Mean(NearMen), Quantile(NearMen, 1.0));
	std::printf("land cloth %s (%d failures)\n", Fails ? "FAILED" : "ok", Fails);
	return Fails ? 1 : 0;
}
