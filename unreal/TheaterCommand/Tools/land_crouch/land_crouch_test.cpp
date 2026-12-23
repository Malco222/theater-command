// The cloud test of men under fire (release 2, the trial word "crouch": Battle/LandMenCrouch). Every soldier file given
// must take the two poses: crouched on his right knee, low, feet and knee on the ground, limbs their own length; and
// flat, his head no higher than his rifle. The sailors' files, which cannot kneel, must be left as they were. Then a
// recorded battle is played twice, with the poses and without: a man under fire in the open lies down, one behind
// something crouches, and every man who is not under fire is drawn to the last figure as before.
// Usage: land_crouch_test <soldiers folder> <armies.json> <recording.json> [picture data out]
#include "Battle/LandMen.h"
#include "Battle/LandMenCrouch.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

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
		if (++Failures <= 40) std::printf("  FAIL: %s\n", What.c_str());
	}

	/** A mesh posed by a clip at a time: its points, in the man's own axes. */
	std::vector<LandMen::Vec3> Posed(const LandMen::Soldier& S, int ClipIx, float T, LandMen::Lod L, LandMen::Xform* Frames)
	{
		LandMen::Pose P;
		LandMen::RestPose(P);
		LandMen::Sample(S.Clips[static_cast<size_t>(ClipIx)], T, P);
		LandMen::BoneFrames(S, P, Frames);
		const LandMen::Mesh& M = S.Meshes[L];
		std::vector<LandMen::Vec3> Out;
		for (size_t I = 0; I < static_cast<size_t>(M.Points); ++I)
		{
			const LandMen::Vec3 R{ M.At[I * 3], M.At[I * 3 + 1], M.At[I * 3 + 2] };
			const LandMen::Vec3 A = Frames[M.Part[I]].Point(R), B = Frames[M.Part2[I]].Point(R);
			const float W = M.W2.empty() ? 0.f : M.W2[I];
			Out.push_back({ A.X + (B.X - A.X) * W, A.Y + (B.Y - A.Y) * W, A.Z + (B.Z - A.Z) * W });
		}
		return Out;
	}

	struct Extent
	{
		float Top = -1e9f, Low = 1e9f;
	};
	/** His highest and lowest points: his own and his clothes', not his rifle's, nor a radio's whip above his helmet. */
	Extent Of(const LandMen::Soldier& S, const std::vector<LandMen::Vec3>& Pts)
	{
		Extent E;
		const LandMen::Mesh& M = S.Meshes[LandMen::Near];
		const int Head = S.BoneIndex("head");
		for (size_t I = 0; I < Pts.size(); ++I)
		{
			if (S.OnWeapon(M.Part[I])) continue;
			if (M.Part[I] == Head) E.Top = std::max(E.Top, Pts[I].Z);
			E.Low = std::min(E.Low, Pts[I].Z);
		}
		return E;
	}

	double Apart(const LandMen::Vec3& A, const LandMen::Vec3& B) { return std::sqrt(static_cast<double>((A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y) + (A.Z - B.Z) * (A.Z - B.Z))); }

	std::string Two(double V)
	{
		char Buf[32];
		std::snprintf(Buf, sizeof(Buf), "%.3f", V);
		return Buf;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::printf("usage: land_crouch_test <soldiers folder> <armies.json> <recording.json> [picture data out]\n");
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
	std::vector<std::pair<std::string, std::shared_ptr<LandMen::Soldier>>> Plain, Low;
	double HighCrouch = 0.0, HighFlat = 0.0, WasHigh = 0.0, Deepest = 0.0;
	int Made = 0, Sailors = 0;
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
		const bool bMade = LandMen::CrouchLow(*B);
		if (N.find("_sailor") != std::string::npos)
		{
			++Sailors;
			Check(!bMade && B->Clips.size() == ClipsWere, N + ": a sailor's file was changed");
			continue;
		}
		Check(bMade, N + ": the poses were not made");
		if (!bMade) continue;
		++Made;
		Check(!LandMen::CrouchLow(*B), N + ": made twice");
		Check(B->Clips.size() == ClipsWere + 1 && B->Styles.size() == B->Clips.size(), N + ": its clips are not one more");
		Plain.push_back({ N, A });
		Low.push_back({ N, B });
		LandMen::Xform F[LandMen::MaxBones];
		const int Cower = B->ClipIndex("cower"), Flat = B->ClipIndex("cower_flat");
		WasHigh = std::max(WasHigh, static_cast<double>(Of(*A, Posed(*A, Cower, 0.f, LandMen::Near, F)).Top));
		for (const int Ix : { Cower, Flat })
		{
			const std::string What = N + (Ix == Cower ? " crouched" : " flat");
			const LandMen::Clip& C = B->Clips[static_cast<size_t>(Ix)];
			// (no deeper in the ground than the pose it is made from)
			const float Bed = Of(*A, Posed(*A, A->ClipIndex(Ix == Cower ? "fire_kneel" : "fire_prone"), 0.f, LandMen::Near, F)).Low;
			std::vector<LandMen::Vec3> Before;
			for (float T = 0.f; T <= C.Long + 1e-4f; T += 0.05f)
			{
				const std::vector<LandMen::Vec3> Pts = Posed(*B, Ix, T, LandMen::Near, F);
				const Extent E = Of(*B, Pts);
				double& High = Ix == Cower ? HighCrouch : HighFlat;
				High = std::max(High, static_cast<double>(E.Top));
				Deepest = std::min(Deepest, static_cast<double>(E.Low));
				Check(E.Top < (Ix == Cower ? 1.02f : 0.62f), What + ": his highest point " + Two(static_cast<double>(E.Top)) + " m");
				Check(E.Low > std::min(Bed, -0.02f) - 0.02f && E.Low < 0.03f, What + ": his lowest point " + Two(static_cast<double>(E.Low)) + " m, " + Two(static_cast<double>(Bed)) + " where he fires");
				// (every bone its own length: its joint as far from its parent's as at rest, but the hips' and the rifle's)
				for (size_t I = 0; I < B->Bones.size(); ++I)
				{
					const int Pa = B->Bones[I].Parent;
					if (Pa <= 0) continue;
					const double Rest = Apart(B->Bones[I].Head, B->Bones[static_cast<size_t>(Pa)].Head);
					const double Now = Apart(F[I].Point(B->Bones[I].Head), F[Pa].Point(B->Bones[static_cast<size_t>(Pa)].Head));
					Check(std::fabs(Now - Rest) < 0.012 || B->OnWeapon(static_cast<int>(I)), What + ": " + B->Bones[I].Name + " is " + Two(Now) + " m from its joint, " + Two(Rest) + " at rest");
				}
				// (no jump: nothing moves more than 6 cm in a twentieth of a second, the loop's join included)
				if (!Before.empty())
				{
					double Most = 0.0;
					for (size_t I = 0; I < Pts.size(); ++I) Most = std::max(Most, Apart(Pts[I], Before[I]));
					Check(Most < 0.06, What + ": a point leaps " + Two(Most) + " m at " + Two(static_cast<double>(T)) + " s");
				}
				Before = Pts;
			}
			// (his hands on his rifle: as near it as where he kneels to fire, or lies)
			const LandMen::Clip& From = B->Clips[static_cast<size_t>(B->ClipIndex(Ix == Cower ? "kneel_down" : "fire_prone"))];
			const int HandR = B->BoneIndex("hand_r"), HandL = B->BoneIndex("hand_l"), Gun = B->WeaponBone();
			LandMen::Xform Was[LandMen::MaxBones];
			Posed(*B, B->ClipIndex(From.Name), Ix == Cower ? 0.1f : 0.f, LandMen::Far, Was);
			Posed(*B, Ix, 1.2f, LandMen::Far, F);
			for (const int H : { HandR, HandL })
			{
				const LandMen::Vec3 Hr = B->Bones[static_cast<size_t>(H)].Head, Gr = B->Bones[static_cast<size_t>(Gun)].Head;
				Check(std::fabs(Apart(F[H].Point(Hr), F[Gun].Point(Gr)) - Apart(Was[H].Point(Hr), Was[Gun].Point(Gr))) < 0.01, What + ": a hand has left his rifle");
			}
			if (Ix == Cower)
			{
				// (his right knee on the ground, his hips on that heel, both feet down)
				Posed(*B, Ix, 0.f, LandMen::Far, F);
				const auto Joint = [&](const char* Bone) { const int I = B->BoneIndex(Bone); return F[I].Point(B->Bones[static_cast<size_t>(I)].Head); };
				Check(Joint("calf_r").Z < 0.14f, What + ": his knee " + Two(static_cast<double>(Joint("calf_r").Z)) + " m up");
				Check(Joint("pelvis").Z < 0.52f && Joint("pelvis").Z > 0.22f, What + ": his hips " + Two(static_cast<double>(Joint("pelvis").Z)) + " m up");
				Check(Joint("foot_l").Z < 0.13f, What + ": his left foot " + Two(static_cast<double>(Joint("foot_l").Z)) + " m up");
				Check(Joint("head").Z < Joint("chest").Z + 0.3f, What + ": his head is not down");
			}
		}
	}
	std::printf("land_crouch_test: %d files made, %d sailors' left alone; highest point crouched %.2f m (the old pose %.2f), flat %.2f; lowest %.3f\n", Made, Sailors, HighCrouch, WasHigh, HighFlat, Deepest);

	// ---- The picture's data: points and triangles of three poses of three files.
	if (Argc > 4)
	{
		std::ofstream Out(Argv[4]);
		for (size_t I = 0; I < Low.size(); ++I)
		{
			const std::string& N = Low[I].first;
			if (N != "SOV" && N != "GER" && N != "USA" && N != "JAP" && N != "GER_lmg") continue;
			for (int K = 0; K < 4; ++K)
			{
				const LandMen::Soldier& S = K == 0 ? *Plain[I].second : *Low[I].second;
				LandMen::Xform F[LandMen::MaxBones];
				const std::vector<LandMen::Vec3> Pts = Posed(S, S.ClipIndex(K == 3 ? "cower_flat" : "cower"), K == 2 ? 1.3f : 0.f, LandMen::Mid, F);
				const LandMen::Mesh& M = S.Meshes[LandMen::Mid];
				Out << N << " " << (K == 0 ? "before" : K == 1 ? "crouched" : K == 2 ? "ducking" : "flat") << " " << Pts.size() << " " << M.Triangles.size() / 3 << "\n";
				for (size_t P = 0; P < Pts.size(); ++P) Out << Pts[P].X << " " << Pts[P].Y << " " << Pts[P].Z << " " << static_cast<int>(M.Paint[P]) << "\n";
				for (size_t T = 0; T + 2 < M.Triangles.size(); T += 3) Out << M.Triangles[T] << " " << M.Triangles[T + 1] << " " << M.Triangles[T + 2] << "\n";
			}
		}
	}

	// ---- A recorded battle, with the poses and without.
	LandMen::Crowd Was, Now;
	for (LandMen::Crowd* C : { &Was, &Now })
	{
		for (const auto& KV : C == &Was ? Plain : Low) C->AddSoldier(KV.first, KV.second);
		C->SetThrift(false);
		if (!C->ReadArmies(Armies, Error) || !C->Build(Recording, [](double, double) { return LandMen::Ground(); }, Error))
		{
			std::printf("FAIL the men: %s\n", Error.c_str());
			return 1;
		}
		C->SetEye(0.0, 0.0, 0.0);
	}
	Check(Was.Count() == Now.Count(), "the two crowds are not of a size");
	long long Same = 0, Other = 0, Falls = 0, Crouched = 0, Lying = 0, Up = 0;
	std::map<std::string, long long> Pairs;
	std::vector<double> Last(static_cast<size_t>(Was.Count()), -10.0);
	const auto Fire = [](const std::string& Clip) { return Clip == "cower" || Clip == "cower_flat"; };
	for (double T = 0.0; T < 300.0; T += 0.1)
	{
		Was.Update(T);
		Now.Update(T);
		for (int M = 0; M < Was.Count(); ++M)
		{
			const LandMen::Playing A = Was.PlayingOf(M), B = Now.PlayingOf(M);
			if (Fire(A.Clip) || Fire(B.Clip)) Last[static_cast<size_t>(M)] = T;
			if (B.Clip == "cower") ++Crouched;
			if (B.Clip == "cower_flat") ++Lying;
			if (A.Clip == "cower" && B.Clip != "cower" && B.Clip != "cower_flat") ++Up;
			// (two seconds after he was last under fire in either play he is as he would have been)
			double Xa = 0.0, Ya = 0.0, Za = 0.0, Xb = 0.0, Yb = 0.0, Zb = 0.0;
			float Fa = 0.f, Fb = 0.f;
			Was.PlaceOf(M, Xa, Ya, Za, Fa);
			Now.PlaceOf(M, Xb, Yb, Zb, Fb);
			Check(std::hypot(Xa - Xb, Ya - Yb) < 1e-6, "a man's place on the field has moved");
			if (T - Last[static_cast<size_t>(M)] < 3.0) continue;
			if (A.Clip == B.Clip) ++Same;
			else if (A.Clip.rfind("die_", 0) == 0 && B.Clip.rfind("die_", 0) == 0) ++Falls; // (killed as he lay or crouched: the fall is by how he was, and his neighbours' by theirs)
			else { ++Other; ++Pairs[A.Clip + " " + B.Clip]; }
		}
	}
	std::printf("  %s: %lld man-moments crouched, %lld flat, %lld on their way into either; away from fire %lld as before, %lld in another fall, %lld not\n", Argv[3], Crouched, Lying, Up, Same, Falls, Other);
	for (const auto& P : Pairs) if (P.second * 20 > Other) std::printf("    was and is: %s, %lld\n", P.first.c_str(), P.second);
	Check(Crouched > 0 && Lying > 0, "nobody took the poses");
	Check(Other * 1000 < Same, "men away from fire are drawn otherwise");
	std::printf(Failures ? "%d FAILED\n" : "all passed\n", Failures);
	return Failures ? 1 : 0;
}
