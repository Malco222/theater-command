#include "Battle/LandMenCrouch.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace LandMen
{
	namespace CrouchParts
	{
		// ---------------------------------------------------------------------------------------------------------
		// Small arithmetic: the files' axes (x forward, y to his right, z up), turns as 3 by 3 rows.
		// ---------------------------------------------------------------------------------------------------------
		struct Vec
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
		};

		using Mat = std::array<double, 9>;

		static Vec Of(const Vec3& V) { return { static_cast<double>(V.X), static_cast<double>(V.Y), static_cast<double>(V.Z) }; }
		static Vec Plus(const Vec& A, const Vec& B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
		static Vec Less(const Vec& A, const Vec& B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
		static Vec Times(const Vec& A, double K) { return { A.X * K, A.Y * K, A.Z * K }; }
		static double Along(const Vec& A, const Vec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		static double Size(const Vec& A) { return std::sqrt(Along(A, A)); }
		static Vec Across(const Vec& A, const Vec& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }

		static Mat Still() { return { 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0 }; }

		static Mat Then(const Mat& A, const Mat& B)
		{
			Mat Out{};
			for (size_t R = 0; R < 3; ++R)
			{
				for (size_t C = 0; C < 3; ++C) Out[R * 3 + C] = A[R * 3] * B[C] + A[R * 3 + 1] * B[3 + C] + A[R * 3 + 2] * B[6 + C];
			}
			return Out;
		}

		static Mat Back(const Mat& A) { return { A[0], A[3], A[6], A[1], A[4], A[7], A[2], A[5], A[8] }; }

		static Vec Turned(const Mat& A, const Vec& V)
		{
			return { A[0] * V.X + A[1] * V.Y + A[2] * V.Z, A[3] * V.X + A[4] * V.Y + A[5] * V.Z, A[6] * V.X + A[7] * V.Y + A[8] * V.Z };
		}

		/** A turn of Angle radians about Axis (any length), right-handed. */
		static Mat About(const Vec& Axis, double Angle)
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
		static Mat Bow(double Degrees) { return About({ 0.0, 1.0, 0.0 }, Degrees * 3.14159265358979 / 180.0); }

		/** The smallest turn that brings A's way onto B's. */
		static Mat Onto(const Vec& A, const Vec& B)
		{
			const Vec V = Across(A, B);
			return About(V, std::atan2(Size(V), Along(A, B)));
		}

		static Quat QuatOf(const Mat& R)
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

		static Body At(const Soldier& S, const Clip& C, float T)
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

		/** The bones a crouch is made of, by the files' names. */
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

		/** How far a moment of the loop bows his chest, neck and head past the pose itself, degrees: a breath, and the one
		 * duck, sharp down and slow up. */
		struct Moment
		{
			float T;
			double Chest, Neck, Head;
		};

		static constexpr float Loop = 3.f;
		static const std::vector<Moment>& Moments()
		{
			static const std::vector<Moment> Out = {
				{ 0.f, 0.0, 0.0, 0.0 }, { 0.5f, -1.0, -1.0, 1.0 }, { 1.f, 0.0, 0.0, 0.0 }, { 1.2f, 3.0, 7.0, 5.0 },
				{ 1.5f, 3.0, 6.0, 5.0 }, { 2.1f, 0.5, 1.0, 1.0 }, { 2.6f, -1.0, -1.0, 0.0 }, { Loop, 0.0, 0.0, 0.0 } };
			return Out;
		}

		/**
		 * Down on one knee and low: his right knee where kneel_down ends, his hips swung back over it onto his heel, his
		 * back rounded over his left thigh, his head down, his rifle carried with his chest where kneel_down's first
		 * moments hold it. His right boot stands on its toes behind him; his left foot stays flat, a little nearer.
		 */
		static Body Low(const Soldier& S, const Joints& J, const Body& Knelt, const Body& Going, const Moment& M)
		{
			constexpr double Sit = 42.0, Hips = 10.0, Spine = 9.0, Chest = 5.0, Neck = 10.0, Head = 8.0;
			constexpr double HeelUp = 0.07, FootBack = 0.14;
			const size_t N = S.Bones.size();
			const auto Rest = [&S](int B) { return Of(S.Bones[static_cast<size_t>(B)].Head); };
			const auto Ix = [](int B) { return static_cast<size_t>(B); };
			Body Out;
			Out.G.assign(N, Still());
			Out.X.assign(N, Vec());
			std::vector<bool> Placed(N, false);
			// (his bones come parents first in every file; the rifle, on the root, after his chest)
			for (size_t I = 0; I < N; ++I)
			{
				const int B = static_cast<int>(I), Pa = S.Bones[I].Parent;
				if (Pa < 0)
				{
					Out.G[I] = Knelt.G[I];
					Out.X[I] = Knelt.X[I];
					Placed[I] = true;
					continue;
				}
				const size_t P = static_cast<size_t>(Pa);
				if (B == J.Pelvis)
				{
					const Vec Knee = Knelt.X[Ix(J.CalfR)];
					const Vec Hip = Plus(Knee, Turned(Bow(-Sit), Less(Knelt.X[Ix(J.ThighR)], Knee)));
					Out.G[I] = Then(Bow(Hips), Knelt.G[I]);
					Out.X[I] = Less(Hip, Turned(Out.G[I], Less(Rest(J.ThighR), Rest(B))));
					Placed[I] = true;
					continue;
				}
				if (!Placed[P] || S.Bones[P].Parent < 0) continue;
				Out.X[I] = Plus(Out.X[P], Turned(Out.G[P], Less(Rest(B), Rest(Pa))));
				Placed[I] = true;
				if (B == J.ThighR)
				{
					Out.G[I] = Then(Onto(Less(Knelt.X[Ix(J.CalfR)], Knelt.X[I]), Less(Knelt.X[Ix(J.CalfR)], Out.X[I])), Knelt.G[I]);
				}
				else if (B == J.CalfR)
				{
					const Vec Shin = Less(Knelt.X[Ix(J.FootR)], Knelt.X[I]);
					Out.G[I] = Then(Onto(Shin, Plus(Shin, { 0.0, 0.0, HeelUp })), Knelt.G[I]);
				}
				else if (B == J.BallR)
				{
					Out.G[I] = About({ 0.0, 0.0, 1.0 }, 12.0 * 3.14159265358979 / 180.0); // (his toes flat, turned out a little)
				}
				else if (B == J.FootR || B == J.FootL || B == J.BallL)
				{
					Out.G[I] = Knelt.G[I];
				}
				else if (B == J.ThighL)
				{
					// (his left leg: from his hip to the foot's place, bent at the knee the way it was)
					const Vec Foot = Less(Knelt.X[Ix(J.FootL)], { FootBack, 0.0, 0.0 });
					const double Upper = Size(Less(Rest(J.CalfL), Rest(J.ThighL))), Lower = Size(Less(Rest(J.FootL), Rest(J.CalfL)));
					const Vec Reach = Less(Foot, Out.X[I]);
					const Vec Way = Times(Reach, 1.0 / std::max(Size(Reach), 1e-9));
					const double Far = std::min(Size(Reach), (Upper + Lower) * 0.999);
					Vec Out0 = Less(Knelt.X[Ix(J.CalfL)], Out.X[I]);
					Out0 = Less(Out0, Times(Way, Along(Out0, Way)));
					Out0 = Times(Out0, 1.0 / std::max(Size(Out0), 1e-9));
					const double Cos = std::clamp((Upper * Upper + Far * Far - Lower * Lower) / (2.0 * Upper * Far), -1.0, 1.0);
					const Vec Knee = Plus(Times(Way, Upper * Cos), Times(Out0, Upper * std::sqrt(1.0 - Cos * Cos)));
					Out.G[I] = Then(Onto(Less(Knelt.X[Ix(J.CalfL)], Knelt.X[I]), Knee), Knelt.G[I]);
				}
				else if (B == J.CalfL)
				{
					const Vec Foot = Less(Knelt.X[Ix(J.FootL)], { FootBack, 0.0, 0.0 });
					Out.G[I] = Then(Onto(Less(Knelt.X[Ix(J.FootL)], Knelt.X[I]), Less(Foot, Out.X[I])), Knelt.G[I]);
				}
				else
				{
					// (his back, head and arms: as kneel_down's first moments hold them on the bone before, bowed further)
					const double Down = B == J.Low || B == J.Mid ? Spine : B == J.Chest ? Chest + M.Chest : B == J.Neck ? Neck + M.Neck : B == J.Head ? Head + M.Head : 0.0;
					const Mat On = Then(Out.G[P], Then(Back(Going.G[P]), Going.G[I]));
					Out.G[I] = Down != 0.0 ? Then(Bow(Down), On) : On;
				}
			}
			const Mat Carried = Then(Out.G[Ix(J.Chest)], Back(Going.G[Ix(J.Chest)]));
			for (size_t I = 0; I < N; ++I)
			{
				if (Placed[I]) continue;
				// (the rifle and what is on it, rigid with his chest and so in his hands)
				Out.G[I] = Then(Carried, Going.G[I]);
				Out.X[I] = Plus(Out.X[Ix(J.Chest)], Turned(Carried, Less(Going.X[I], Going.X[Ix(J.Chest)])));
			}
			return Out;
		}

		/** Flat behind his rifle: fire_prone, his head let down till his face is in the ground. */
		static Body Flat(const Soldier& S, const Joints& J, const Body& Aimed, const Moment& M)
		{
			constexpr double Neck = 28.0, Head = 32.0;
			Body Out = Aimed;
			const auto Rest = [&S](size_t B) { return Of(S.Bones[B].Head); };
			std::vector<bool> Moved(S.Bones.size(), false);
			for (size_t I = 0; I < S.Bones.size(); ++I)
			{
				const int B = static_cast<int>(I), Pa = S.Bones[I].Parent;
				const bool bBent = B == J.Neck || B == J.Head;
				if (Pa < 0 || !(bBent || Moved[static_cast<size_t>(Pa)])) continue;
				const size_t P = static_cast<size_t>(Pa);
				Moved[I] = true;
				Out.X[I] = Plus(Out.X[P], Turned(Out.G[P], Less(Rest(I), Rest(P))));
				const Mat On = Then(Out.G[P], Then(Back(Aimed.G[P]), Aimed.G[I]));
				Out.G[I] = bBent ? Then(Bow(B == J.Neck ? Neck + M.Neck * 0.5 : Head + M.Head * 0.5), On) : On;
			}
			return Out;
		}

		/** A moment's body written as the files key one: each bone's turn on its parent, and the moves of those that leave
		 * their rest place on it (his hips and his rifle). */
		static void Key(const Soldier& S, const Body& B, float T, Clip& Into)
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
		static Clip Blank(const Soldier& S, const char* Name)
		{
			Clip C;
			C.Name = Name;
			C.Weapon = S.Weapon;
			C.Long = Loop;
			C.bLoop = true;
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
		static void Trim(Clip& C)
		{
			for (size_t I = 0; I < C.Moves.size(); ++I)
			{
				bool bStays = true;
				for (const Vec3& V : C.Moves[I].Move) bStays = bStays && std::fabs(V.X) < 1e-4f && std::fabs(V.Y) < 1e-4f && std::fabs(V.Z) < 1e-4f;
				if (bStays) C.MoveOf[I] = -1;
			}
		}
	}

	bool CrouchLow(Soldier& S)
	{
		using namespace CrouchParts;
		const int CowerIx = S.ClipIndex("cower"), KneelIx = S.ClipIndex("kneel_down"), LieIx = S.ClipIndex("fire_prone");
		Joints J;
		if (CowerIx < 0 || KneelIx < 0 || LieIx < 0 || S.ClipIndex("cower_flat") >= 0 || S.Bones.size() > static_cast<size_t>(MaxBones) || !J.Find(S)) return false;
		const Clip& Kneeling = S.Clips[static_cast<size_t>(KneelIx)];
		const Body Knelt = At(S, Kneeling, Kneeling.Long), Going = At(S, Kneeling, std::min(0.1f, Kneeling.Long));
		const Body Aimed = At(S, S.Clips[static_cast<size_t>(LieIx)], 0.f);
		Clip Behind = Blank(S, "cower"), Open = Blank(S, "cower_flat");
		for (const Moment& M : Moments())
		{
			Key(S, Low(S, J, Knelt, Going, M), M.T, Behind);
			Key(S, Flat(S, J, Aimed, M), M.T, Open);
		}
		Trim(Behind);
		Trim(Open);
		// (its events, should a file give it any, and how it counts itself; the far men's baked poses find it by its name)
		const Clip& Was = S.Clips[static_cast<size_t>(CowerIx)];
		Behind.Weapon = Was.Weapon;
		Behind.Events = Was.Events;
		// (the far men lie as fire_prone's baked poses: PoseBank finds them by the clip this one is a take of)
		Open.StyleOf = "fire_prone";
		S.Clips[static_cast<size_t>(CowerIx)] = std::move(Behind);
		S.Clips.push_back(std::move(Open));
		S.Styles.resize(S.Clips.size());
		return true;
	}
}
