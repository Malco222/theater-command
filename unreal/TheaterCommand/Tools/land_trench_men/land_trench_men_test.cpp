// The cloud test of men in a trench (release 2, the trial word "trenches": Battle/LandMenTrench). Every soldier file but the
// sailors' must take its pose at the front wall, and all through the clip: his boots on the floor and between the two walls,
// nothing of him in the wall before him, his limbs their own length, his eyes over the bank and his rifle clear of it, or his
// machine gun's bipod on the ground cut for it and his hands on her as they were lying down; and the clip's shots as they
// were. Then a recorded battle is played with its field works taken for trenches: the men in them stand to and fire from
// there, duck down behind the wall under fire, and every other man is drawn to the last figure as before.
// Usage: land_trench_men_test <soldiers folder> <armies.json> <recording.json>
#include "Battle/LandMen.h"
#include "Battle/LandMenTrench.h"
#include "Battle/LandTrench.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

static_assert(LandMen::TrenchGunRest > LandTrench::GunRest - 1e-9 && LandMen::TrenchGunRest < LandTrench::GunRest + 1e-9, "the gunner's pose and the opening cut for his gun are of two heights");

namespace
{
	bool ReadFile(const std::string& Path, std::string& Out)
	{
		std::ifstream F(Path, std::ios::binary);
		if (!F) return false;
		std::stringstream S;
		S << F.rdbuf();
		Out = S.str();
		return true;
	}

	int Failures = 0;
	void Check(bool bOk, const std::string& What)
	{
		if (bOk) return;
		if (++Failures <= 25) std::printf("  FAIL: %s\n", What.c_str());
	}

	std::string Cm(double V)
	{
		char Buf[32];
		std::snprintf(Buf, sizeof(Buf), "%.1f cm", V * 100.0);
		return Buf;
	}

	double Apart(const LandMen::Vec3& A, const LandMen::Vec3& B) { return std::sqrt(static_cast<double>((A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y) + (A.Z - B.Z) * (A.Z - B.Z))); }

	/** A man posed: his bones' places, his mesh's points. */
	struct Posed
	{
		LandMen::Xform F[LandMen::MaxBones];
		std::vector<LandMen::Vec3> Pts;
		Posed(const LandMen::Soldier& S, int Clip, float T)
		{
			LandMen::Pose P;
			LandMen::RestPose(P);
			LandMen::Sample(S.Clips[static_cast<size_t>(Clip)], T, P);
			LandMen::BoneFrames(S, P, F);
			const LandMen::Mesh& M = S.Meshes[LandMen::Near];
			for (size_t I = 0; I < static_cast<size_t>(M.Points); ++I)
			{
				const LandMen::Vec3 R{ M.At[I * 3], M.At[I * 3 + 1], M.At[I * 3 + 2] };
				const LandMen::Vec3 A = F[M.Part[I]].Point(R), B = F[M.Part2[I]].Point(R);
				const float W = M.W2.empty() ? 0.f : M.W2[I];
				Pts.push_back({ A.X + (B.X - A.X) * W, A.Y + (B.Y - A.Y) * W, A.Z + (B.Z - A.Z) * W });
			}
		}
		LandMen::Vec3 Joint(const LandMen::Soldier& S, int I) const { return F[I].Point(S.Bones[static_cast<size_t>(I)].Head); }
	};

	/** The trench he stands in (LandTrench's fire trench, by its own numbers): the floor under him, its front wall's foot this
	 * far ahead of him, its top this far, and how far behind him the back wall's foot is. */
	constexpr double Foot = 0.26, Lip = 0.45, Deep = 1.05, Behind = -0.56;
	double WallAt(double Z) { return Foot + (Lip - Foot) * std::clamp(Z / Deep, 0.0, 1.0); }
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::printf("usage: land_trench_men_test <soldiers folder> <armies.json> <recording.json>\n");
		return 2;
	}
	const std::string Folder = Argv[1];
	std::string Armies, Recording, Error;
	if (!ReadFile(Argv[2], Armies) || !ReadFile(Argv[3], Recording))
	{
		std::printf("FAIL cannot read armies.json or the recording\n");
		return 2;
	}

	// ---- Every soldier file.
	std::vector<std::string> Names;
	for (const auto& E : std::filesystem::directory_iterator(Folder))
	{
		const std::string N = E.path().filename().string();
		if (N.rfind("soldier_", 0) == 0 && N.find("_gore") == std::string::npos && N.size() > 5 && N.substr(N.size() - 5) == ".json") Names.push_back(N.substr(8, N.size() - 13));
	}
	std::sort(Names.begin(), Names.end());
	std::vector<std::pair<std::string, std::shared_ptr<LandMen::Soldier>>> Plain, Dug;
	int Rifles = 0, Guns = 0, Sailors = 0;
	double Sunk = 0.0, Float = 0.0, InWall = 0.0, Back = 0.0, LowEyes = 1e9, HighTop = 0.0, Barrel = 1e9, RestLow = 1e9, RestHigh = -1e9, Limb = 0.0, Hold = 0.0;
	for (const std::string& N : Names)
	{
		std::string Text;
		auto A = std::make_shared<LandMen::Soldier>(), B = std::make_shared<LandMen::Soldier>();
		if (!ReadFile(Folder + "/soldier_" + N + ".json", Text) || !A->Load(Text, Error) || !B->Load(Text, Error))
		{
			Check(false, N + ": " + Error);
			continue;
		}
		const size_t ClipsWere = A->Clips.size();
		const int Made = LandMen::StandTo(*B);
		if (N.find("_sailor") != std::string::npos)
		{
			++Sailors;
			Check(Made == 0 && B->Clips.size() == ClipsWere, N + ": a sailor's file was changed");
			continue;
		}
		Check(Made == 1 && B->Clips.size() == ClipsWere + 1, N + ": the pose was not made");
		if (Made != 1) continue;
		Check(LandMen::StandTo(*B) == 0, N + ": made twice");
		Plain.push_back({ N, A });
		Dug.push_back({ N, B });
		const bool bGun = B->Weapon == "lmg";
		++(bGun ? Guns : Rifles);
		const int Ix = B->ClipIndex(bGun ? "trench_gun" : "trench_fire"), From = B->ClipIndex(bGun ? "lmg_burst" : "fire_stand");
		Check(Ix >= 0 && From >= 0, N + ": no such clip");
		if (Ix < 0 || From < 0) continue;
		const LandMen::Clip &C = B->Clips[static_cast<size_t>(Ix)], &O = B->Clips[static_cast<size_t>(From)];
		Check(C.Long == O.Long && C.Events.size() == O.Events.size() && C.FlashT == O.FlashT && C.Weapon == O.Weapon && C.bLoop == O.bLoop, N + ": its shots are not the clip's own");
		const LandMen::Mesh& M = B->Meshes[LandMen::Near];
		const int Head = B->BoneIndex("head");
		for (int K = 0; K <= 12; ++K)
		{
			const float T = C.Long * static_cast<float>(K) / 12.f;
			const Posed P(*B, Ix, T), Q(*B, From, T);
			double Low = 1e9, Most = 0.0, Rear = 1e9, Top = 0.0, Under = 1e9, Clear = 1e9;
			for (size_t I = 0; I < P.Pts.size(); ++I)
			{
				const LandMen::Vec3& V = P.Pts[I];
				const double X = static_cast<double>(V.X), Z = static_cast<double>(V.Z);
				if (B->OnWeapon(M.Part[I]))
				{
					if (X > 1.0) Under = std::min(Under, Z);
					if (X > 0.9) Clear = std::min(Clear, Z);
					continue;
				}
				Low = std::min(Low, Z);
				if (M.Part[I] == Head) Top = std::max(Top, Z);
				if (Z < Deep - 0.1) Most = std::max(Most, X - WallAt(Z));
				if (Z < 0.3) Rear = std::min(Rear, X);
			}
			// (a boot's sole a thumb into the trodden floor, a knee or a coat a hand into the soft earth he leans on)
			Check(Low > -0.045 && Low < 0.04, N + ": his boots are " + Cm(Low) + " over the floor");
			Check(Most < 0.10, N + ": " + Cm(Most) + " of him in the wall before him");
			Check(Rear > Behind - 0.06, N + ": his heel " + Cm(Behind - Rear) + " in the wall behind him");
			Sunk = std::min(Sunk, Low);
			Float = std::max(Float, Low);
			InWall = std::max(InWall, Most);
			Back = std::max(Back, Behind - Rear);
			const double Eyes = static_cast<double>(P.Joint(*B, Head).Z) + 0.1;
			Check(Eyes > Deep + 0.25, N + ": his eyes are not over the bank, " + Cm(Eyes));
			Check(Top < Deep + 0.75, N + ": he stands as high as in the open, " + Cm(Top));
			LowEyes = std::min(LowEyes, Eyes);
			HighTop = std::max(HighTop, Top);
			if (bGun)
			{
				Check(std::fabs(Under - LandTrench::GunRest) < 0.05, N + ": her bipod is " + Cm(Under - LandTrench::GunRest) + " over the ground cut for it");
				RestLow = std::min(RestLow, Under - LandTrench::GunRest);
				RestHigh = std::max(RestHigh, Under - LandTrench::GunRest);
			}
			else
			{
				Check(Clear > Deep + 0.25, N + ": his rifle is " + Cm(Clear - Deep) + " over the ground, the bank higher");
				Barrel = std::min(Barrel, Clear - Deep);
			}
			// Hands on the gun as they were, limbs their own length.
			const int Weapon = B->WeaponBone();
			for (const char* Hand : { "hand_l", "hand_r" })
			{
				const int H = B->BoneIndex(Hand);
				const double Off = std::fabs(Apart(P.Joint(*B, H), P.Joint(*B, Weapon)) - Apart(Q.Joint(*B, H), Q.Joint(*B, Weapon)));
				Check(Off < 0.01, N + ": " + Hand + " has slipped " + Cm(Off) + " on the gun");
				Hold = std::max(Hold, Off);
			}
			for (size_t I = 0; I < B->Bones.size(); ++I)
			{
				const int Pa = B->Bones[I].Parent;
				if (Pa <= 0 || B->OnWeapon(static_cast<int>(I))) continue;
				const double Off = std::fabs(Apart(P.Joint(*B, static_cast<int>(I)), P.Joint(*B, Pa)) - Apart(B->Bones[I].Head, B->Bones[static_cast<size_t>(Pa)].Head));
				Check(Off < 0.012, N + ": " + B->Bones[I].Name + " is " + Cm(Off) + " off its length");
				Limb = std::max(Limb, Off);
			}
		}
	}
	std::printf("  %d riflemen's files, %d gunners', %d sailors' left alone: soles %.1f to %.1f cm over the floor, %.1f cm into the front wall and %.1f into the back at the most, eyes from %.2f m, helmets to %.2f m\n", Rifles, Guns, Sailors,
		Sunk * 100.0, Float * 100.0, InWall * 100.0, Back * 100.0, LowEyes, HighTop);
	std::printf("  rifles %.0f cm and more over the ground, bipods %.1f to %.1f cm over theirs, limbs within %.1f cm, hands within %.1f\n", Barrel * 100.0, RestLow * 100.0, RestHigh * 100.0, Limb * 100.0, Hold * 100.0);
	Check(Rifles >= 9 && Guns >= 9, "soldier files are missing");

	// ---- A recorded battle, its field works taken for trenches, with the poses and without.
	size_t Works = 0;
	const std::string Is = "\"works\"", Becomes = "\"trench\"";
	std::string Trenched = Recording;
	for (size_t At = Trenched.find(Is); At != std::string::npos; At = Trenched.find(Is, At + Becomes.size()))
	{
		// (a man's cover, the third of a change of his: not the field's own ground)
		if (At < 2 || Trenched[At - 1] != ',' || Trenched[At - 2] != '"' || Trenched.compare(At + Is.size(), 1, ",") != 0) continue;
		Trenched.replace(At, Is.size(), Becomes);
		++Works;
	}
	LandMen::Crowd Was, Now;
	for (LandMen::Crowd* C : { &Was, &Now })
	{
		for (const auto& KV : C == &Was ? Plain : Dug) C->AddSoldier(KV.first, KV.second);
		C->SetThrift(false);
		if (!C->ReadArmies(Armies, Error) || !C->Build(C == &Was ? Recording : Trenched, [](double, double) { return LandMen::Ground(); }, Error))
		{
			std::printf("FAIL the men: %s\n", Error.c_str());
			return 1;
		}
		C->SetEye(0.0, 0.0, 0.0);
	}
	long long AtWall = 0, Shooting = 0, Ducked = 0, Same = 0, Other = 0;
	std::map<std::string, long long> Pairs;
	std::vector<double> Last(static_cast<size_t>(Was.Count()), -10.0);
	for (double T = 0.0; T < 240.0; T += 0.1)
	{
		Was.Update(T);
		Now.Update(T);
		for (int M = 0; M < Was.Count(); ++M)
		{
			const LandMen::Playing A = Was.PlayingOf(M), B = Now.PlayingOf(M);
			const bool bAt = B.Clip == "trench_fire" || B.Clip == "trench_gun";
			if (bAt)
			{
				++AtWall;
				Last[static_cast<size_t>(M)] = T;
				if (B.bShooting) ++Shooting;
			}
			// (down behind his wall, however long, and up again)
			else if ((B.Clip == "cower" || B.Clip == "kneel_down" || B.Clip == "stand_up") && T - Last[static_cast<size_t>(M)] < 5.0)
			{
				if (B.Clip == "cower") ++Ducked;
				Last[static_cast<size_t>(M)] = T;
			}
			if (T - Last[static_cast<size_t>(M)] < 5.0) continue;
			if (A.Clip == B.Clip || (A.Clip.rfind("die_", 0) == 0 && B.Clip.rfind("die_", 0) == 0)) ++Same;
			else { ++Other; ++Pairs[A.Clip + " " + B.Clip]; }
		}
	}
	std::printf("  %s: %zu stretches in the works; %lld man-moments at the wall, %lld of them firing, %lld ducked behind it; away from it %lld as before, %lld not\n", Argv[3], Works, AtWall, Shooting, Ducked, Same, Other);
	for (const auto& P : Pairs) if (P.second * 20 > Other) std::printf("    was and is: %s, %lld\n", P.first.c_str(), P.second);
	Check(AtWall > 0 && Shooting > 0, "nobody stood to");
	Check(Other * 200 < Same, "men who are in no trench are drawn otherwise");
	std::printf(Failures ? "%d FAILED\n" : "all passed\n", Failures);
	return Failures ? 1 : 0;
}
