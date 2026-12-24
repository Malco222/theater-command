#pragma once

#include "Battle/LandMen.h"

#include <algorithm>
#include <array>
#include <cmath>

/**
 * What a pose made from a soldier file's own clips is made with (LandMenCrouch.cpp, LandMenTrench.cpp): turns and places of
 * his bones in his own axes as a clip has them at a moment, and a body so changed written back as a clip's keys. No
 * Unreal types.
 */
namespace LandMen
{
	namespace PoseParts
	{
		// ---------------------------------------------------------------------------------------------------------
		// Small arithmetic: the files' axes (x forward, y to his right, z up), turns as 3 by 3 rows.
		// ---------------------------------------------------------------------------------------------------------
		struct Vec
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
		};

		using Mat = std::array<double, 9>;

		inline Vec Of(const Vec3& V) { return { static_cast<double>(V.X), static_cast<double>(V.Y), static_cast<double>(V.Z) }; }
		inline Vec Plus(const Vec& A, const Vec& B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
		inline Vec Less(const Vec& A, const Vec& B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
		inline Vec Times(const Vec& A, double K) { return { A.X * K, A.Y * K, A.Z * K }; }
		inline double Along(const Vec& A, const Vec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		inline double Size(const Vec& A) { return std::sqrt(Along(A, A)); }
		inline Vec Across(const Vec& A, const Vec& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }

		inline Mat Still() { return { 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0 }; }

		inline Mat Then(const Mat& A, const Mat& B)
		{
			Mat Out{};
			for (size_t R = 0; R < 3; ++R)
			{
				for (size_t C = 0; C < 3; ++C) Out[R * 3 + C] = A[R * 3] * B[C] + A[R * 3 + 1] * B[3 + C] + A[R * 3 + 2] * B[6 + C];
			}
			return Out;
		}

		inline Mat Back(const Mat& A) { return { A[0], A[3], A[6], A[1], A[4], A[7], A[2], A[5], A[8] }; }

		inline Vec Turned(const Mat& A, const Vec& V)
		{
			return { A[0] * V.X + A[1] * V.Y + A[2] * V.Z, A[3] * V.X + A[4] * V.Y + A[5] * V.Z, A[6] * V.X + A[7] * V.Y + A[8] * V.Z };
		}

		/** A turn of Angle radians about Axis (any length), right-handed. */
		inline Mat About(const Vec& Axis, double Angle)
		{
			const double L = Size(Axis);
			if (L < 1e-12) return Still();
			const Vec U = Times(Axis, 1.0 / L);
			const double C = std::cos(Angle), S = std::sin(Angle), K = 1.0 - C;
			return { C + U.X * U.X * K, U.X * U.Y * K - U.Z * S, U.X * U.Z * K + U.Y * S,
				U.Y * U.X * K + U.Z * S, C + U.Y * U.Y * K, U.Y * U.Z * K - U.X * S,
				U.Z * U.X * K - U.Y * S, U.Z * U.Y * K + U.X * S, C + U.Z * U.Z * K };
		}

		/** Bowed forward by so many degrees (about his right-hand axis: his forward toward the ground). */
		inline Mat Bow(double Degrees) { return About({ 0.0, 1.0, 0.0 }, Degrees * 3.14159265358979 / 180.0); }

		/** The smallest turn that brings A's way onto B's. */
		inline Mat Onto(const Vec& A, const Vec& B)
		{
			const Vec V = Across(A, B);
			return About(V, std::atan2(Size(V), Along(A, B)));
		}

		inline Quat QuatOf(const Mat& R)
		{
			double W, X, Y, Z;
			const double Tr = R[0] + R[4] + R[8];
			if (Tr > 0.0)
			{
				const double S = std::sqrt(Tr + 1.0) * 2.0;
				W = 0.25 * S; X = (R[7] - R[5]) / S; Y = (R[2] - R[6]) / S; Z = (R[3] - R[1]) / S;
			}
			else if (R[0] > R[4] && R[0] > R[8])
			{
				const double S = std::sqrt(1.0 + R[0] - R[4] - R[8]) * 2.0;
				W = (R[7] - R[5]) / S; X = 0.25 * S; Y = (R[1] + R[3]) / S; Z = (R[2] + R[6]) / S;
			}
			else if (R[4] > R[8])
			{
				const double S = std::sqrt(1.0 + R[4] - R[0] - R[8]) * 2.0;
				W = (R[2] - R[6]) / S; X = (R[1] + R[3]) / S; Y = 0.25 * S; Z = (R[5] + R[7]) / S;
			}
			else
			{
				const double S = std::sqrt(1.0 + R[8] - R[0] - R[4]) * 2.0;
				W = (R[3] - R[1]) / S; X = (R[2] + R[6]) / S; Y = (R[5] + R[7]) / S; Z = 0.25 * S;
			}
			const double L = std::sqrt(W * W + X * X + Y * Y + Z * Z);
			return { static_cast<float>(W / L), static_cast<float>(X / L), static_cast<float>(Y / L), static_cast<float>(Z / L) };
		}

		/** Each bone's turn and joint in the man's own axes. */
		struct Body
		{
			std::vector<Mat> G;
			std::vector<Vec> X;
		};

		inline Body At(const Soldier& S, const Clip& C, float T)
		{
			Pose P;
			RestPose(P);
			Sample(C, T, P);
			Xform F[MaxBones];
			BoneFrames(S, P, F);
			Body B;
			for (size_t I = 0; I < S.Bones.size(); ++I)
			{
				Mat G{};
				for (size_t K = 0; K < 9; ++K) G[K] = static_cast<double>(F[I].R[K]);
				B.G.push_back(G);
				B.X.push_back(Of(F[I].Point(S.Bones[I].Head)));
			}
			return B;
		}

		/** The bones a pose is made of, by the files' names. */
		struct Joints
		{
			int Pelvis = -1, Low = -1, Mid = -1, Chest = -1, Neck = -1, Head = -1, Gun = -1;
			int ThighL = -1, CalfL = -1, FootL = -1, BallL = -1, ThighR = -1, CalfR = -1, FootR = -1, BallR = -1;

			bool Find(const Soldier& S)
			{
				Pelvis = S.BoneIndex("pelvis"); Low = S.BoneIndex("spine_01"); Mid = S.BoneIndex("spine_02");
				Chest = S.BoneIndex("chest"); Neck = S.BoneIndex("neck"); Head = S.BoneIndex("head"); Gun = S.WeaponBone();
				ThighL = S.BoneIndex("thigh_l"); CalfL = S.BoneIndex("calf_l"); FootL = S.BoneIndex("foot_l"); BallL = S.BoneIndex("ball_l");
				ThighR = S.BoneIndex("thigh_r"); CalfR = S.BoneIndex("calf_r"); FootR = S.BoneIndex("foot_r"); BallR = S.BoneIndex("ball_r");
				for (const int B : { Pelvis, Low, Mid, Chest, Neck, Head, Gun, ThighL, CalfL, FootL, BallL, ThighR, CalfR, FootR, BallR })
				{
					if (B < 0) return false;
				}
				return true;
			}
		};

		/** A moment's body written as the files key one: each bone's turn on its parent, and the moves of those that leave
		 * their rest place on it (his hips and his rifle). */
		inline void Key(const Soldier& S, const Body& B, float T, Clip& Into)
		{
			for (size_t I = 0; I < S.Bones.size(); ++I)
			{
				const int Pa = S.Bones[I].Parent;
				const Mat Own = Pa < 0 ? B.G[I] : Then(Back(B.G[static_cast<size_t>(Pa)]), B.G[I]);
				Keys& R = Into.Rots[I];
				R.T.push_back(T);
				R.Rot.push_back(QuatOf(Own));
				const Vec Rest = Pa < 0 ? Of(S.Bones[I].Head) : Less(Of(S.Bones[I].Head), Of(S.Bones[static_cast<size_t>(Pa)].Head));
				const Vec Now = Pa < 0 ? B.X[I] : Turned(Back(B.G[static_cast<size_t>(Pa)]), Less(B.X[I], B.X[static_cast<size_t>(Pa)]));
				const Vec Move = Less(Now, Rest);
				Keys& M = Into.Moves[I];
				M.T.push_back(T);
				M.Move.push_back({ static_cast<float>(Move.X), static_cast<float>(Move.Y), static_cast<float>(Move.Z) });
			}
		}

		/** The clip with room for every bone's keys. */
		inline Clip Blank(const Soldier& S, const char* Name, float Long, bool bLoop)
		{
			Clip C;
			C.Name = Name;
			C.Weapon = S.Weapon;
			C.Long = Long;
			C.bLoop = bLoop;
			C.LeftFoot = 0.f;
			const size_t N = S.Bones.size();
			C.Rots.assign(N, Keys());
			C.Moves.assign(N, Keys());
			for (size_t I = 0; I < N; ++I)
			{
				C.RotOf.push_back(static_cast<int>(I));
				C.MoveOf.push_back(static_cast<int>(I));
			}
			return C;
		}

		/** A bone that never leaves its place on its parent keeps no moves. */
		inline void Trim(Clip& C)
		{
			for (size_t I = 0; I < C.Moves.size(); ++I)
			{
				bool bStays = true;
				for (const Vec3& V : C.Moves[I].Move) bStays = bStays && std::fabs(V.X) < 1e-4f && std::fabs(V.Y) < 1e-4f && std::fabs(V.Z) < 1e-4f;
				if (bStays) C.MoveOf[I] = -1;
			}
		}
	}
}
