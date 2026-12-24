#include "Battle/LandMenTrench.h"

#include "Battle/LandMenPose.h"

namespace LandMen
{
	namespace TrenchParts
	{
		using namespace PoseParts;

		/** His arms, beside the joints every made pose needs. */
		struct Arms
		{
			int ClavL = -1, UpperL = -1, ForeL = -1, HandL = -1, ClavR = -1, UpperR = -1, ForeR = -1;

			bool Find(const Soldier& S)
			{
				ClavL = S.BoneIndex("clavicle_l"); UpperL = S.BoneIndex("upperarm_l"); ForeL = S.BoneIndex("lowerarm_l"); HandL = S.BoneIndex("hand_l");
				ClavR = S.BoneIndex("clavicle_r"); UpperR = S.BoneIndex("upperarm_r"); ForeR = S.BoneIndex("lowerarm_r");
				return ClavL >= 0 && UpperL >= 0 && ForeL >= 0 && HandL >= 0 && ClavR >= 0 && UpperR >= 0 && ForeR >= 0;
			}
		};

		static size_t Ix(int B) { return static_cast<size_t>(B); }

		/** Whether a bone hangs on another (or is it). */
		static bool On(const Soldier& S, int Bone, int Above)
		{
			while (Bone >= 0 && Bone != Above) Bone = S.Bones[Ix(Bone)].Parent;
			return Bone >= 0;
		}

		/** Where the middle joint of a limb goes that reaches from From to To, bent toward Hint. */
		static Vec Middle(const Vec& From, const Vec& To, double Upper, double Lower, const Vec& Hint)
		{
			const Vec Reach = Less(To, From);
			const double Far = std::clamp(Size(Reach), std::fabs(Upper - Lower) + 1e-3, (Upper + Lower) * 0.9995);
			const Vec Way = Times(Reach, 1.0 / std::max(Size(Reach), 1e-9));
			Vec Out = Less(Hint, From);
			Out = Less(Out, Times(Way, Along(Out, Way)));
			Out = Times(Out, 1.0 / std::max(Size(Out), 1e-9));
			const double Cos = std::clamp((Upper * Upper + Far * Far - Lower * Lower) / (2.0 * Upper * Far), -1.0, 1.0);
			return Plus(From, Plus(Times(Way, Upper * Cos), Times(Out, Upper * std::sqrt(1.0 - Cos * Cos))));
		}

		/**
		 * His back and legs under a chest already placed (Out's, with all above it): fire_stand's own back leant forward by so
		 * many degrees more, its hips where that brings them, and each leg from there to where its boot stands: his left a
		 * little nearer the wall, his right behind him.
		 */
		static void Under(const Soldier& S, const Joints& J, const Body& Stood, double Lean, Body& Out)
		{
			constexpr double LeftBack = 0.14, RightBack = 0.2;
			const Mat Leant = Bow(Lean);
			const Vec Chest = Out.X[Ix(J.Chest)], Was = Stood.X[Ix(J.Chest)];
			for (size_t I = 0; I < S.Bones.size(); ++I)
			{
				const int B = static_cast<int>(I);
				if (!On(S, B, J.Pelvis) || On(S, B, J.Chest)) continue;
				Out.G[I] = Then(Leant, Stood.G[I]);
				Out.X[I] = Plus(Chest, Turned(Leant, Less(Stood.X[I], Was)));
			}
			const int Legs[2][4] = { { J.ThighL, J.CalfL, J.FootL, J.BallL }, { J.ThighR, J.CalfR, J.FootR, J.BallR } };
			for (int Side = 0; Side < 2; ++Side)
			{
				const size_t Thigh = Ix(Legs[Side][0]), Calf = Ix(Legs[Side][1]), Foot = Ix(Legs[Side][2]), Ball = Ix(Legs[Side][3]);
				const Vec Hip = Out.X[Thigh];
				const double Upper = Size(Less(Stood.X[Calf], Stood.X[Thigh])), Lower = Size(Less(Stood.X[Foot], Stood.X[Calf]));
				Vec Sole = Less(Stood.X[Foot], { Side == 0 ? LeftBack : RightBack, 0.0, 0.0 });
				// (his heel comes up off the floor where his leg falls short: his toes stay)
				double Heel = 0.0;
				const Vec Toe = Less(Stood.X[Ball], Stood.X[Foot]);
				Mat Flexed = Still();
				const Vec Toes = Plus(Sole, Toe);
				for (int Pass = 0; Pass < 12 && Size(Less(Sole, Hip)) > (Upper + Lower) * 0.997; ++Pass)
				{
					Heel += 4.0;
					const Vec Across0 = Across({ 0.0, 0.0, 1.0 }, Toe);
					Flexed = About(Across0, Heel * 3.14159265358979 / 180.0);
					Sole = Less(Toes, Turned(Flexed, Toe));
				}
				const Vec Hint = Plus(Hip, Plus(Less(Stood.X[Calf], Stood.X[Thigh]), { 0.25, 0.0, 0.0 }));
				const Vec Knee = Middle(Hip, Sole, Upper, Lower, Hint);
				const Vec Ankle = Plus(Knee, Times(Less(Sole, Knee), Lower / std::max(Size(Less(Sole, Knee)), 1e-9)));
				Out.G[Thigh] = Then(Onto(Less(Stood.X[Calf], Stood.X[Thigh]), Less(Knee, Hip)), Stood.G[Thigh]);
				Out.X[Calf] = Knee;
				Out.G[Calf] = Then(Onto(Less(Stood.X[Foot], Stood.X[Calf]), Less(Ankle, Knee)), Stood.G[Calf]);
				Out.X[Foot] = Ankle;
				Out.G[Foot] = Then(Flexed, Stood.G[Foot]);
				Out.X[Ball] = Plus(Ankle, Turned(Flexed, Toe));
				Out.G[Ball] = Stood.G[Ball];
			}
		}

		/** A rifleman at the front wall: all he aims with as fire_stand has it, further in and lower. */
		static Body Rifle(const Soldier& S, const Joints& J, const Body& Stood)
		{
			constexpr double In = 0.18, Down = 0.08, Lean = 15.0;
			Body Out = Stood;
			for (size_t I = 0; I < S.Bones.size(); ++I)
			{
				const int B = static_cast<int>(I);
				if (On(S, B, J.Chest) || S.OnWeapon(B)) Out.X[I] = Plus(Out.X[I], { In, 0.0, -Down });
			}
			Under(S, J, Stood, Lean, Out);
			return Out;
		}

		/** A gunner at the front wall: her and his hold of her as lmg_burst has them, raised onto the bank; his chest let up
		 * about the shoulder that has the butt; his left arm from where its shoulder comes; his head as he lay. */
		static Body Gunner(const Soldier& S, const Joints& J, const Arms& A, const Body& Stood, const Body& Lay)
		{
			constexpr double Up = 28.0, HipsAt = 0.9, ElbowsAt = 0.56;
			Body Out = Lay;
			const double In = ElbowsAt - 0.5 * (Lay.X[Ix(A.ForeL)].X + Lay.X[Ix(A.ForeR)].X);
			for (size_t I = 0; I < S.Bones.size(); ++I)
			{
				const int B = static_cast<int>(I);
				if (On(S, B, J.Chest) || S.OnWeapon(B)) Out.X[I] = Plus(Lay.X[I], { In, 0.0, TrenchGunRest });
			}
			// (his chest and what lies on it about his right shoulder)
			const Mat Raised = Bow(-Up);
			const Vec Butt = Out.X[Ix(A.UpperR)];
			for (const int B : { J.Chest, J.Neck, A.ClavL, A.ClavR, A.UpperL })
			{
				Out.X[Ix(B)] = Plus(Butt, Turned(Raised, Less(Out.X[Ix(B)], Butt)));
				if (B == J.Chest || B == A.ClavL || B == A.ClavR) Out.G[Ix(B)] = Then(Raised, Lay.G[Ix(B)]);
			}
			Out.G[Ix(J.Neck)] = Then(Bow(-Up * 0.5), Lay.G[Ix(J.Neck)]);
			Out.X[Ix(J.Head)] = Plus(Out.X[Ix(J.Neck)], Turned(Out.G[Ix(J.Neck)], Turned(Back(Lay.G[Ix(J.Neck)]), Less(Lay.X[Ix(J.Head)], Lay.X[Ix(J.Neck)]))));
			// (his left arm, its hand where it was on her)
			const size_t Arm = Ix(A.UpperL), Fore = Ix(A.ForeL), Hand = Ix(A.HandL);
			const Vec Elbow = Middle(Out.X[Arm], Out.X[Hand], Size(Less(Lay.X[Fore], Lay.X[Arm])), Size(Less(Lay.X[Hand], Lay.X[Fore])), Out.X[Fore]);
			Out.G[Arm] = Then(Onto(Less(Lay.X[Fore], Lay.X[Arm]), Less(Elbow, Out.X[Arm])), Lay.G[Arm]);
			Out.G[Fore] = Then(Onto(Less(Lay.X[Hand], Lay.X[Fore]), Less(Out.X[Hand], Elbow)), Lay.G[Fore]);
			Out.X[Fore] = Elbow;
			// (his back leant so far that his hips come where his legs carry them)
			const Vec Hips = Times(Plus(Stood.X[Ix(J.ThighL)], Stood.X[Ix(J.ThighR)]), 0.5), Off = Less(Hips, Stood.X[Ix(J.Chest)]);
			double Lean = 0.0;
			while (Lean < 60.0 && Out.X[Ix(J.Chest)].Z + Turned(Bow(Lean), Off).Z < HipsAt) Lean += 0.25;
			Under(S, J, Stood, Lean, Out);
			return Out;
		}

		/** The clip a pose of the file becomes: each of its moments made anew, its events and its shot kept. */
		template <typename MakeFn>
		static Clip Made(const Soldier& S, const Clip& From, const char* Name, MakeFn&& Make)
		{
			Clip Out = Blank(S, Name, From.Long, From.bLoop);
			std::vector<float> Times;
			for (const std::vector<Keys>* Set : { &From.Rots, &From.Moves })
			{
				for (const Keys& K : *Set) Times.insert(Times.end(), K.T.begin(), K.T.end());
			}
			Times.push_back(0.f);
			std::sort(Times.begin(), Times.end());
			Times.erase(std::unique(Times.begin(), Times.end(), [](float A, float B) { return B - A < 1e-4f; }), Times.end());
			for (const float T : Times)
			{
				if (T <= From.Long + 1e-4f) Key(S, Make(At(S, From, T)), T, Out);
			}
			Trim(Out);
			Out.Weapon = From.Weapon;
			Out.Events = From.Events;
			Out.FlashT = From.FlashT;
			Out.ReleaseT = From.ReleaseT;
			Out.LeftFoot = From.LeftFoot;
			return Out;
		}
	}

	int StandTo(Soldier& S)
	{
		using namespace TrenchParts;
		const int StandIx = S.ClipIndex("fire_stand"), BurstIx = S.ClipIndex("lmg_burst");
		Joints J;
		Arms A;
		if (StandIx < 0 || S.ClipIndex("fire_prone") < 0 || S.ClipIndex("trench_fire") >= 0 || S.ClipIndex("trench_gun") >= 0 || S.Bones.size() > static_cast<size_t>(MaxBones) || !J.Find(S) || !A.Find(S)) return 0;
		const Clip Standing = S.Clips[static_cast<size_t>(StandIx)];
		if (S.Weapon != "lmg")
		{
			S.Clips.push_back(Made(S, Standing, "trench_fire", [&](const Body& B) { return Rifle(S, J, B); }));
			S.Clips.back().StyleOf = "fire_stand";
		}
		else
		{
			if (BurstIx < 0) return 0;
			const Clip Burst = S.Clips[static_cast<size_t>(BurstIx)];
			const Body Stood = At(S, Standing, 0.f);
			S.Clips.push_back(Made(S, Burst, "trench_gun", [&](const Body& B) { return Gunner(S, J, A, Stood, B); }));
			S.Clips.back().StyleOf = "fire_stand";
		}
		S.Styles.resize(S.Clips.size());
		return 1;
	}
}
