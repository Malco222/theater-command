#include "Battle/LandMenCrouch.h"

#include "Battle/LandMenPose.h"

namespace LandMen
{
	namespace CrouchParts
	{
		using namespace PoseParts;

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
		Clip Behind = Blank(S, "cower", Loop, true), Open = Blank(S, "cower_flat", Loop, true);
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
