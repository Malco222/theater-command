#include "Battle/LandHands.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace LandHands
{
	using LandMen::Compose;
	using LandMen::Quat;
	using LandMen::Soldier;

	namespace HandParts
	{
		// ---------------------------------------------------------------------------------------------------------
		// Small arithmetic: a man's own axes (x forward, y to his right, z up), turns as 3 by 3 rows.
		// ---------------------------------------------------------------------------------------------------------
		static Vec3 Plus(const Vec3& A, const Vec3& B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
		static Vec3 Less(const Vec3& A, const Vec3& B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
		static Vec3 Times(const Vec3& A, float K) { return { A.X * K, A.Y * K, A.Z * K }; }
		static float Along(const Vec3& A, const Vec3& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		static Vec3 Across(const Vec3& A, const Vec3& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
		static float Size(const Vec3& A) { return std::sqrt(Along(A, A)); }
		static Vec3 Mixed(const Vec3& A, const Vec3& B, float W) { return Plus(A, Times(Less(B, A), W)); }
		static Vec3 UnitOr(const Vec3& A, const Vec3& Else)
		{
			const float L = Size(A);
			return L > 1e-6f ? Times(A, 1.f / L) : Else;
		}
		static float Clamp(float X, float Lo, float Hi) { return X < Lo ? Lo : X > Hi ? Hi : X; }
		static float Ease(float X)
		{
			X = Clamp(X, 0.f, 1.f);
			return X * X * (3.f - 2.f * X);
		}
		/** What is left of A square to the unit way U. */
		static Vec3 Square(const Vec3& A, const Vec3& U) { return Less(A, Times(U, Along(A, U))); }

		/** A turn by Angle about Axis (unit), about the point At: for a frame's left. */
		static Xform About(const Vec3& At, const Vec3& Axis, float Angle)
		{
			const float C = std::cos(Angle), S = std::sin(Angle), K = 1.f - C;
			Xform X;
			X.R[0] = C + Axis.X * Axis.X * K;          X.R[1] = Axis.X * Axis.Y * K - Axis.Z * S; X.R[2] = Axis.X * Axis.Z * K + Axis.Y * S;
			X.R[3] = Axis.Y * Axis.X * K + Axis.Z * S; X.R[4] = C + Axis.Y * Axis.Y * K;          X.R[5] = Axis.Y * Axis.Z * K - Axis.X * S;
			X.R[6] = Axis.Z * Axis.X * K - Axis.Y * S; X.R[7] = Axis.Z * Axis.Y * K + Axis.X * S; X.R[8] = C + Axis.Z * Axis.Z * K;
			const Vec3 Turned = X.Turn(At);
			X.T[0] = At.X - Turned.X;
			X.T[1] = At.Y - Turned.Y;
			X.T[2] = At.Z - Turned.Z;
			return X;
		}

		/** The least turn about At that brings the way A onto B. */
		static Xform Onto(const Vec3& At, const Vec3& A, const Vec3& B)
		{
			const Vec3 K = Across(A, B);
			const float L = Size(K);
			if (L < 1e-9f) return Xform();
			return About(At, Times(K, 1.f / L), std::atan2(L, Along(A, B)));
		}

		static Vec3 Back(const Xform& X, const Vec3& V)
		{
			return { X.R[0] * V.X + X.R[3] * V.Y + X.R[6] * V.Z, X.R[1] * V.X + X.R[4] * V.Y + X.R[7] * V.Z, X.R[2] * V.X + X.R[5] * V.Y + X.R[8] * V.Z };
		}
		static Vec3 BackPoint(const Xform& X, const Vec3& P) { return Back(X, { P.X - X.T[0], P.Y - X.T[1], P.Z - X.T[2] }); }

		/** The frame with X's turn (and size) that puts the rest point Rest at At. */
		static void Hang(Xform& X, const Vec3& Rest, const Vec3& At)
		{
			const Vec3 Turned = X.Turn(Rest);
			X.T[0] = At.X - Turned.X;
			X.T[1] = At.Y - Turned.Y;
			X.T[2] = At.Z - Turned.Z;
		}

		static Quat QuatOf(const float* R)
		{
			Quat Q;
			const float Tr = R[0] + R[4] + R[8];
			if (Tr > 0.f)
			{
				const float S = std::sqrt(Tr + 1.f) * 2.f;
				Q = { 0.25f * S, (R[7] - R[5]) / S, (R[2] - R[6]) / S, (R[3] - R[1]) / S };
			}
			else if (R[0] > R[4] && R[0] > R[8])
			{
				const float S = std::sqrt(std::max(1e-9f, 1.f + R[0] - R[4] - R[8])) * 2.f;
				Q = { (R[7] - R[5]) / S, 0.25f * S, (R[1] + R[3]) / S, (R[2] + R[6]) / S };
			}
			else if (R[4] > R[8])
			{
				const float S = std::sqrt(std::max(1e-9f, 1.f + R[4] - R[0] - R[8])) * 2.f;
				Q = { (R[2] - R[6]) / S, (R[1] + R[3]) / S, 0.25f * S, (R[5] + R[7]) / S };
			}
			else
			{
				const float S = std::sqrt(std::max(1e-9f, 1.f + R[8] - R[0] - R[4])) * 2.f;
				Q = { (R[3] - R[1]) / S, (R[2] + R[6]) / S, (R[5] + R[7]) / S, 0.25f * S };
			}
			return Q;
		}

		/** How big a frame's turn draws a man (his own build, Crowd::ClothMan::Size: a few parts in a hundred each way). */
		static Vec3 SizeOf(const Xform& X)
		{
			return { std::sqrt(X.R[0] * X.R[0] + X.R[3] * X.R[3] + X.R[6] * X.R[6]), std::sqrt(X.R[1] * X.R[1] + X.R[4] * X.R[4] + X.R[7] * X.R[7]),
				std::sqrt(X.R[2] * X.R[2] + X.R[5] * X.R[5] + X.R[8] * X.R[8]) };
		}

		/** The turn W of the way from A's to B's, at A's size; its place is left to Hang. */
		static Xform Between(const Xform& A, const Xform& B, float W)
		{
			if (W <= 0.f) return A;
			const Vec3 Sa = SizeOf(A), Sb = SizeOf(B);
			float Ra[9], Rb[9];
			for (int R = 0; R < 3; ++R)
			{
				Ra[R * 3] = A.R[R * 3] / std::max(1e-6f, Sa.X);
				Ra[R * 3 + 1] = A.R[R * 3 + 1] / std::max(1e-6f, Sa.Y);
				Ra[R * 3 + 2] = A.R[R * 3 + 2] / std::max(1e-6f, Sa.Z);
				Rb[R * 3] = B.R[R * 3] / std::max(1e-6f, Sb.X);
				Rb[R * 3 + 1] = B.R[R * 3 + 1] / std::max(1e-6f, Sb.Y);
				Rb[R * 3 + 2] = B.R[R * 3 + 2] / std::max(1e-6f, Sb.Z);
			}
			const Quat P = QuatOf(Ra);
			Quat Q = QuatOf(Rb);
			float Dot = P.W * Q.W + P.X * Q.X + P.Y * Q.Y + P.Z * Q.Z;
			if (Dot < 0.f)
			{
				Q = { -Q.W, -Q.X, -Q.Y, -Q.Z };
				Dot = -Dot;
			}
			float Wa = 1.f - W, Wb = W;
			if (Dot < 0.9995f)
			{
				const float Angle = std::acos(std::min(1.f, Dot)), S = std::sin(Angle);
				Wa = std::sin((1.f - W) * Angle) / S;
				Wb = std::sin(W * Angle) / S;
			}
			Quat M { P.W * Wa + Q.W * Wb, P.X * Wa + Q.X * Wb, P.Y * Wa + Q.Y * Wb, P.Z * Wa + Q.Z * Wb };
			const float L = std::sqrt(M.W * M.W + M.X * M.X + M.Y * M.Y + M.Z * M.Z);
			M = { M.W / L, M.X / L, M.Y / L, M.Z / L };
			Xform Out;
			Out.R[0] = (1.f - 2.f * (M.Y * M.Y + M.Z * M.Z)) * Sa.X; Out.R[1] = 2.f * (M.X * M.Y - M.W * M.Z) * Sa.Y;         Out.R[2] = 2.f * (M.X * M.Z + M.W * M.Y) * Sa.Z;
			Out.R[3] = 2.f * (M.X * M.Y + M.W * M.Z) * Sa.X;         Out.R[4] = (1.f - 2.f * (M.X * M.X + M.Z * M.Z)) * Sa.Y; Out.R[5] = 2.f * (M.Y * M.Z - M.W * M.X) * Sa.Z;
			Out.R[6] = 2.f * (M.X * M.Z - M.W * M.Y) * Sa.X;         Out.R[7] = 2.f * (M.Y * M.Z + M.W * M.X) * Sa.Y;         Out.R[8] = (1.f - 2.f * (M.X * M.X + M.Y * M.Y)) * Sa.Z;
			return Out;
		}

		/** A man's bones as they are bent. */
		struct Body
		{
			const Soldier& S;
			Xform* F;

			const Vec3& Rest(int Bone) const { return S.Bones[static_cast<size_t>(Bone)].Head; }
			Vec3 Joint(int Bone) const { return F[Bone].Point(Rest(Bone)); }
			void Move(uint64_t Which, const Xform& By) const
			{
				for (size_t B = 0; B < S.Bones.size(); ++B)
				{
					if (Which & (1ull << B)) F[B] = Compose(By, F[B]);
				}
			}
			/** His back turned by Angle about Axis, spread from his loins to his shoulders. */
			void Bend(const Vec3& Axis, float Angle) const
			{
				if (std::fabs(Angle) < 1e-5f) return;
				Move(S.Reach.OnLow, About(Joint(S.Reach.Low), Axis, Angle * 0.4f));
				Move(S.Reach.OnMid, About(Joint(S.Reach.Mid), Axis, Angle * 0.3f));
				Move(S.Reach.OnChest, About(Joint(S.Reach.Chest), Axis, Angle * 0.3f));
			}
		};

		/** From his wrist to the middle of his closed fist, along his hand. */
		constexpr float Fist = 0.08f;

		/** One hand's work in his own axes. */
		struct Aim
		{
			Vec3 At, Palm;
			float W = 0.f;
		};

		/** 0 a man whose chest is upright, 1 one lying; between, as he goes down or gets up. */
		static float LiesOf(const Xform& Chest) { return Ease((0.65f - Chest.Turn({ 0.f, 0.f, 1.f }).Z) / 0.4f); }

		/** One arm put to it: Side 0 the left, 1 the right. */
		static void Reach(const Body& B, int Side, const Aim& To)
		{
			const Soldier::ReachBones::Arm& Arm = B.S.Reach.Arms[Side];
			Xform* F = B.F;
			float W = To.W;
			// (at rest: the way his hand points, and the way his palm faces: his thumb is on its edge)
			const Vec3& Hand = B.Rest(Arm.Hand);
			const Vec3 Points = UnitOr(Less(B.Rest(Arm.Fingers), Hand), { 0.f, Side == 0 ? -1.f : 1.f, 0.f });
			const Vec3 Thumb = UnitOr(Square(Less(B.Rest(Arm.Thumb), Hand), Points), { 1.f, 0.f, 0.f });
			const Vec3 Palm = Times(Across(Points, Thumb), Side == 0 ? -1.f : 1.f);
			const Vec3 Shut = Plus(Hand, Times(Points, Fist));

			const Vec3 Shoulder = B.Joint(Arm.Upper), Elbow = B.Joint(Arm.Fore), Wrist = B.Joint(Arm.Hand);
			const float Upper = Size(Less(Elbow, Shoulder)), Fore = Size(Less(Wrist, Elbow)) + Fist;
			const Vec3 Now = F[Arm.Hand].Point(Shut);
			// (from where his clip has it over to its work, a little out before his chest where the straight way goes close by
			// his shoulder, or ahead of him along the ground where he lies, and never under the ground; and a thing that comes
			// to lie behind his back as he lets go of it is let go sooner)
			const Vec3 FromWay = Less(Now, Shoulder), ToWay = Less(To.At, Shoulder);
			const Vec3 Front = F[B.S.Reach.Chest].Turn({ 1.f, 0.f, 0.f });
			const float Before = Ease((Along(Front, UnitOr(ToWay, { 1.f, 0.f, 0.f })) + 0.75f) / 0.5f);
			W *= 1.f - (1.f - Before) * (1.f - W);
			if (W <= 0.f) return;
			const Vec3 Line0 = UnitOr(Less(ToWay, FromWay), { 0.f, 0.f, 1.f });
			const float Apart = std::atan2(Size(Across(FromWay, ToWay)), Along(FromWay, ToWay));
			const Vec3 Out = Mixed(Front, F[B.S.Reach.Chest].Turn({ 0.f, 0.f, 1.f }), LiesOf(F[B.S.Reach.Chest]));
			Vec3 Way = Plus(Mixed(FromWay, ToWay, W), Times(Less(Out, Times(Line0, Along(Out, Line0))), 1.2f * W * (1.f - W) * Ease((Apart - 0.8f) / 1.2f)));
			const float Floor = std::min(0.1f, To.At.Z);
			if (Shoulder.Z + Way.Z < Floor) Way.Z += (Floor - Shoulder.Z - Way.Z) * std::min(1.f, W * 4.f);
			Vec3 Goal;
			const float Far = Size(Way);
			const float Most = (Upper + Fore) * 0.995f, Least = std::fabs(Upper - Fore) + 0.06f;
			const Vec3 U = UnitOr(Way, { 1.f, 0.f, 0.f });
			const float D = Clamp(Far, Least, Most);
			Goal = Plus(Shoulder, Times(U, D));

			// His elbow: below and outside the line from his shoulder to his fist as his chest has it, from where his clip
			// holds it; off the ground where he lies.
			const Xform& Chest = F[B.S.Reach.Chest];
			const Vec3 Loose = Chest.Turn({ -0.25f, Side == 0 ? -0.55f : 0.55f, -0.8f });
			const Vec3 Held = UnitOr(Square(Less(Elbow, Shoulder), U), { 0.f, 0.f, -1.f });
			const float Cos = Clamp((Upper * Upper + D * D - Fore * Fore) / (2.f * Upper * D), -1.f, 1.f), Sin = std::sqrt(1.f - Cos * Cos);
			Vec3 Pole = UnitOr(Square(Mixed(Held, UnitOr(Square(Loose, U), Held), W), U), Held);
			Vec3 Bent = Plus(Shoulder, Plus(Times(U, Upper * Cos), Times(Pole, Upper * Sin)));
			for (int Try = 0; Try < 5 && Bent.Z < 0.06f; ++Try)
			{
				Pole = UnitOr(Square(Plus(Pole, { 0.f, 0.f, 0.45f }), U), Pole);
				Bent = Plus(Shoulder, Plus(Times(U, Upper * Cos), Times(Pole, Upper * Sin)));
			}

			const Xform First = Onto(Shoulder, Less(Elbow, Shoulder), Less(Bent, Shoulder));
			F[Arm.Upper] = Compose(First, F[Arm.Upper]);
			const Xform Carried = Compose(First, F[Arm.Fore]);
			const Vec3 Axis = UnitOr(Less(Goal, Bent), U);
			// (his forearm turned till his fist is on its way, his wrist bent as his clip has it at none and straight at full work)
			const Xform Aimed = Onto(Bent, Less(First.Point(Now), Bent), Axis);
			const Vec3 WristNow = Aimed.Point(First.Point(Wrist));
			const Vec3 Straight = Plus(Bent, Times(Axis, Fore - Fist));
			const Vec3 Bend = Mixed(Less(WristNow, Bent), Less(Straight, Bent), W);
			const Xform Second = Compose(Onto(Bent, Less(WristNow, Bent), Bend), Aimed);
			Xform ForeTo = Compose(Second, Carried);
			Xform HandTo = Compose(Second, Compose(First, F[Arm.Hand]));

			// His palm: the hand turned about the forearm's line, the forearm half of the way with it.
			float Roll = 0.f;
			const Vec3 Line = UnitOr(Bend, Axis);
			const Vec3 Want = Square(To.Palm, Line);
			const float Clear = Size(Want);
			if (Clear > 0.2f)
			{
				const Vec3 Faces = Square(ForeTo.Turn(Palm), Line);
				Roll = Clamp(std::atan2(Along(Line, Across(Faces, Want)), Along(Faces, Want)), -2.5f, 2.5f) * W * Ease((Clear - 0.2f) / 0.3f);
			}
			const Vec3 WristTo = ForeTo.Point(Hand);
			const Xform Flat = Compose(About(WristTo, Line, Roll), ForeTo);
			F[Arm.Fore] = Compose(About(Bent, Line, Roll * 0.5f), ForeTo);
			Xform Turned = Between(HandTo, Flat, W);
			Hang(Turned, Hand, WristTo);

			// His fingers closed on it.
			const Xform Fingers0 = Compose(Second, Compose(First, F[Arm.Fingers])), Thumb0 = Compose(Second, Compose(First, F[Arm.Thumb]));
			F[Arm.Hand] = Turned;
			const Xform Closed = Compose(Turned, About(B.Rest(Arm.Fingers), UnitOr(Across(Points, Palm), { 0.f, 0.f, 1.f }), 1.15f));
			const Xform Over = Compose(Turned, About(B.Rest(Arm.Thumb), UnitOr(Across(Thumb, Palm), { 0.f, 0.f, 1.f }), 0.6f));
			F[Arm.Fingers] = Between(Fingers0, Closed, W);
			Hang(F[Arm.Fingers], B.Rest(Arm.Fingers), Turned.Point(B.Rest(Arm.Fingers)));
			F[Arm.Thumb] = Between(Thumb0, Over, W);
			Hang(F[Arm.Thumb], B.Rest(Arm.Thumb), Turned.Point(B.Rest(Arm.Thumb)));
		}
	}

	using namespace HandParts;

	Vec3 FistOf(const Soldier& S, const Xform* Model, int Side)
	{
		if (!S.Reach.bAll) return {};
		const Soldier::ReachBones::Arm& Arm = S.Reach.Arms[Side == 0 ? 0 : 1];
		const Vec3& Hand = S.Bones[static_cast<size_t>(Arm.Hand)].Head;
		const Vec3 Points = UnitOr(Less(S.Bones[static_cast<size_t>(Arm.Fingers)].Head, Hand), { 0.f, Side == 0 ? -1.f : 1.f, 0.f });
		return Model[Arm.Hand].Point(Plus(Hand, Times(Points, Fist)));
	}

	void Put(const Soldier& S, Xform* Model, const Xform& World, const Work& Do)
	{
		if (!S.Reach.bAll) return;
		const Body B { S, Model };
		const Work::Hand* Hands[2] = { &Do.Left, &Do.Right };
		Aim To[2];
		for (int Side = 0; Side < 2; ++Side)
		{
			const Work::Hand& H = *Hands[Side];
			To[Side].W = Clamp(H.W, 0.f, 1.f);
			To[Side].At = H.On == Work::Field ? BackPoint(World, H.At) : H.At;
			To[Side].Palm = H.On == Work::Field ? Back(World, H.Palm) : H.Palm;
		}

		// Bent as he is told, turned toward his hands' work, and bent on toward it as far as his arms fall short.
		if (Do.Bow != 0.f) B.Bend({ 0.f, 1.f, 0.f }, Do.Bow);
		{
			// (a man who lies turns and bends little)
			const float Lies = LiesOf(Model[S.Reach.Chest]);
			Vec3 Mean;
			float Sum = 0.f, Most = 0.f;
			for (int Side = 0; Side < 2; ++Side)
			{
				if (Hands[Side]->On == Work::Helmet || To[Side].W <= 0.f) continue;
				Mean = Plus(Mean, Times(To[Side].At, To[Side].W));
				Sum += To[Side].W;
				Most = std::max(Most, To[Side].W);
			}
			if (Sum > 0.f)
			{
				const Vec3 From = B.Joint(S.Reach.Chest);
				const Vec3 Ahead = Model[S.Reach.Chest].Turn({ 1.f, 0.f, 0.f });
				const Vec3 Toward = Less(Times(Mean, 1.f / Sum), From);
				const float Turns = (1.f - Lies) * Ease((std::hypot(Toward.X, Toward.Y) - 0.06f) / 0.1f) * Ease((std::hypot(Ahead.X, Ahead.Y) - 0.15f) / 0.3f);
				if (Turns > 0.f)
				{
					const float Off = std::atan2(Ahead.X * Toward.Y - Ahead.Y * Toward.X, Ahead.X * Toward.X + Ahead.Y * Toward.Y);
					B.Bend({ 0.f, 0.f, 1.f }, Clamp(Off * 0.45f, -0.6f, 0.6f) * Most * Turns);
				}
				float Left = 0.95f - 0.77f * Lies;
				for (int Pass = 0; Pass < 6 && Left > 0.01f; ++Pass)
				{
					Vec3 Pull;
					float Short = 0.f;
					for (int Side = 0; Side < 2; ++Side)
					{
						if (Hands[Side]->On == Work::Helmet || To[Side].W <= 0.f) continue;
						const Soldier::ReachBones::Arm& Arm = S.Reach.Arms[Side];
						const Vec3 Shoulder = B.Joint(Arm.Upper), Elbow = B.Joint(Arm.Fore), Wrist = B.Joint(Arm.Hand);
						const float Long = Size(Less(Elbow, Shoulder)) + Size(Less(Wrist, Elbow)) + Fist;
						const Vec3 Way = Less(To[Side].At, Shoulder);
						const float Lacks = std::max(0.f, Size(Way) - Long * 0.9f) * To[Side].W;
						Pull = Plus(Pull, Times(UnitOr(Way, { 1.f, 0.f, 0.f }), Lacks));
						Short = std::max(Short, Lacks);
					}
					if (Short < 0.005f) break;
					const Vec3 Hip = B.Joint(S.Reach.Low);
					const Vec3 Spine = Less(B.Joint(S.Reach.Neck), Hip);
					const Vec3 Axis = Across(Spine, Pull);
					const float Lever = Size(Spine);
					if (Size(Axis) < 1e-5f || Lever < 0.05f) break;
					const float By = std::min(Left, Short / Lever);
					B.Bend(UnitOr(Axis, { 0.f, 1.f, 0.f }), By);
					Left -= By;
				}
			}
		}

		// His eyes on it: his neck part of the way, his head the rest, as far as a neck turns.
		if (Do.LookW > 0.f)
		{
			const Vec3 At = BackPoint(World, Do.Look);
			for (int Part = 0; Part < 2; ++Part)
			{
				const Vec3 Face = Model[S.Reach.Head].Turn({ 1.f, 0.f, 0.f });
				const Vec3 Way = Less(At, B.Joint(S.Reach.Head));
				const Vec3 K = Across(Face, Way);
				const float L = Size(K);
				if (L < 1e-5f) break;
				const float Angle = std::min(Part == 0 ? 0.45f : 0.6f, std::atan2(L, Along(Face, Way)) * (Part == 0 ? 0.4f : 1.f)) * Clamp(Do.LookW, 0.f, 1.f);
				const int Bone = Part == 0 ? S.Reach.Neck : S.Reach.Head;
				B.Move(Part == 0 ? S.Reach.OnNeck : S.Reach.OnHead, About(B.Joint(Bone), Times(K, 1.f / L), Angle));
			}
		}

		for (int Side = 0; Side < 2; ++Side)
		{
			if (To[Side].W <= 0.f) continue;
			if (Hands[Side]->On == Work::Helmet)
			{
				const Xform& Head = Model[S.Reach.Head];
				To[Side].At = Plus(B.Joint(S.Reach.Head), Head.Turn(Hands[Side]->At));
				To[Side].Palm = Head.Turn(Hands[Side]->Palm);
			}
			Reach(B, Side, To[Side]);
		}

		// His rifle on his back.
		const int Gun = S.WeaponBone();
		if (Do.Sling > 0.f && S.bSlung && Gun >= 0)
		{
			// (its upper end on his shoulder blade, its butt on his loins however his back is bent)
			const Xform& Chest = Model[S.Reach.Chest];
			const Vec3 High = Chest.Point(S.SlungHigh);
			const Xform Slung = Compose(HandParts::Onto(High, Less(Chest.Point(S.SlungLow), High), Less(Model[S.Reach.Low].Point(S.SlungLow), High)), Compose(Chest, S.Slung));
			const Vec3& Grip = B.Rest(Gun);
			const Vec3 From = Model[Gun].Point(Grip), Onto = Slung.Point(Grip);
			const float W = Clamp(Do.Sling, 0.f, 1.f);
			const Xform Old = Model[Gun];
			Xform Now = Between(Old, Slung, W);
			Hang(Now, Grip, Mixed(From, Onto, W));
			// (the bolt and the bipod ride on it as they did)
			for (size_t K = 0; K < S.Bones.size(); ++K)
			{
				if (!S.OnWeapon(static_cast<int>(K)) || static_cast<int>(K) == Gun) continue;
				const Vec3 Pin = BackPoint(Old, Model[K].Point(S.Bones[K].Head));
				const Vec3 Sz = SizeOf(Old);
				const Vec3 At = Now.Point({ Pin.X / (Sz.X * Sz.X), Pin.Y / (Sz.Y * Sz.Y), Pin.Z / (Sz.Z * Sz.Z) });
				// (its turn from the gun's, kept)
				Xform Rel;
				for (int R = 0; R < 3; ++R)
				{
					for (int C = 0; C < 3; ++C)
					{
						const float Along0 = Old.R[R] * Model[K].R[C] + Old.R[3 + R] * Model[K].R[3 + C] + Old.R[6 + R] * Model[K].R[6 + C];
						Rel.R[R * 3 + C] = Along0 / (R == 0 ? Sz.X * Sz.X : R == 1 ? Sz.Y * Sz.Y : Sz.Z * Sz.Z);
					}
				}
				Xform Turned = Now;
				Turned.T[0] = Turned.T[1] = Turned.T[2] = 0.f;
				Turned = Compose(Turned, Rel);
				Hang(Turned, S.Bones[K].Head, At);
				Model[K] = Turned;
			}
			Model[Gun] = Now;
		}
	}

	// -------------------------------------------------------------------------------------------------------------
	// A field gun's crew.
	// -------------------------------------------------------------------------------------------------------------
	namespace HandParts
	{
		constexpr float Pi = 3.14159265f;
		constexpr float Afar = 2.5f; // farther from a man than this nothing in his hands ever is, metres

		/** The drill's places for a gun's crew in her own axes (drill.ts, GUN_CREW: metres ahead of her and to her right):
		 * a man is at the gun when the rules have him by his. */
		constexpr float Places[4][2] = { { -1.6f, -1.4f }, { -1.9f, 1.4f }, { -3.4f, -0.9f }, { -3.8f, 1.0f } };

		static float Wrapped(float A)
		{
			while (A > Pi) A -= 2.f * Pi;
			while (A < -Pi) A += 2.f * Pi;
			return A;
		}
		static float Step(float From, float To, float Most) { return From + Clamp(To - From, -Most, Most); }
		static Vec3 Step(const Vec3& From, const Vec3& To, float Most)
		{
			const Vec3 D = Less(To, From);
			const float L = Size(D);
			return L <= Most || L < 1e-6f ? To : Plus(From, Times(D, Most / L));
		}

		/** A gun's own axes on level ground at her place. */
		struct Yard
		{
			double X = 0.0, Y = 0.0;
			float Sin = 0.f, Cos = 1.f;

			Vec3 Way(float Ahead, float Right, float Up) const { return { Ahead * Sin + Right * Cos, Ahead * Cos - Right * Sin, Up }; }
			Vec3 At(float Ahead, float Right, float Up, const HeightFn& Height) const
			{
				const Vec3 W = Way(Ahead, Right, 0.f);
				const double Px = X + static_cast<double>(W.X), Py = Y + static_cast<double>(W.Y);
				return { static_cast<float>(Px), static_cast<float>(Py), static_cast<float>(Height(Px, Py)) + Up };
			}
		};
	}

	bool GunPlan::Read(const LandKit::Model& M)
	{
		const int L = M.SocketIndex("grip.layer.l"), R = M.SocketIndex("grip.layer.r"), B = M.SocketIndex("breech");
		if (L < 0 || R < 0 || B < 0) return false;
		const auto At = [&M](int Socket)
		{
			const LandKit::V3& P = M.Sockets[static_cast<size_t>(Socket)].At;
			return Vec3 { static_cast<float>(P.X), static_cast<float>(P.Y), static_cast<float>(P.Z) };
		};
		const Vec3 WheelL = At(L), WheelR = At(R), Breech = At(B);
		// Between her trails: the layer on her left behind his wheels, the loader on her right a step behind her breech and
		// turned to it, so that it recoils past him, the ammunition man behind him turned the same way, her commander behind
		// the layer. The round passes from one man to the next at the height of their belts.
		Wheels = Times(Plus(WheelL, WheelR), 0.5f);
		// (nearer to high wheels: his shoulders are 0.85 m up as he kneels)
		const float Rise = std::max(0.f, std::max(WheelL.Z, WheelR.Z) - 0.85f);
		Layer = { (WheelL.X + WheelR.X) * 0.5f - std::min(0.43f, std::sqrt(std::max(0.06f, 0.25f - Rise * Rise))), (WheelL.Y + WheelR.Y) * 0.5f - 0.13f, 0.f };
		// (closer in under a high breech)
		Loader = { Breech.X - 0.6f, 0.46f - 0.4f * Clamp(Breech.Z - 0.95f, 0.f, 0.25f), -1.25f };
		Bearer = { Loader.X - 0.86f, Loader.Y + 0.16f, -1.57f };
		Chief = { Loader.X - 0.9f, -0.95f, 0.15f };
		Hand = { Loader.X - 0.4f, Loader.Y - 0.28f, 0.64f };
		Pile = { Bearer.X - 0.36f, Bearer.Y - 0.42f, 0.f };
		// Her round by her calibre: a long gun's case is long, a howitzer's short and stout.
		struct Size { const char* Name; float Long, Thick; };
		constexpr Size Sizes[] = { { "Pak40", 0.97f, 0.1f }, { "ZiS3", 0.86f, 0.09f }, { "AntiTankGun", 0.66f, 0.08f }, { "Gun75", 0.65f, 0.09f },
			{ "Howitzer105", 0.75f, 0.115f }, { "leFH18", 0.75f, 0.115f } };
		for (const Size& S : Sizes)
		{
			if (M.Name.rfind(S.Name, 0) != 0) continue;
			Long = S.Long;
			Thick = S.Thick;
		}
		return true;
	}

	bool ReadGun(const LandKit::Vehicle& V, double T, double Life, GunNow& Out)
	{
		LandKit::V3 L, R, Breech, Muzzle, Way, Bore;
		if (!V.SocketNow("grip.layer.l", L, Way) || !V.SocketNow("grip.layer.r", R, Way) || !V.SocketNow("breech", Breech, Way) || !V.SocketNow("muzzle", Muzzle, Bore)) return false;
		const auto Of = [](const LandKit::V3& P) { return Vec3 { static_cast<float>(P.X), static_cast<float>(P.Y), static_cast<float>(P.Z) }; };
		Out.X = V.Root.At.X;
		Out.Y = V.Root.At.Y;
		Out.Facing = V.Heading;
		Out.WheelL = Of(L);
		Out.WheelR = Of(R);
		Out.Breech = Of(Breech);
		Out.Bore = Of(Bore);
		const double Till = V.TillShot(T);
		Out.Since = V.SinceShot(T) * Life;
		Out.Till = Till < 0.0 ? -1.0 : Till * Life;
		return true;
	}

	namespace HandParts
	{
		/** Turned on a lathe: how far along (0 its base, 1 its nose), how thick there, and what it is made of from there on. */
		struct Ring
		{
			float Along, Wide;
			int Paint;
		};
		struct Turnery
		{
			float Long, Thick;
			const uint8_t (*Paints)[3];
			std::vector<float>& Points;
			std::vector<float>& Facings;
			std::vector<uint8_t>& Rgb;
			std::vector<uint32_t>& Triangles;

			uint32_t Corner(const Vec3& At, const Vec3& Facing, int Paint)
			{
				Points.insert(Points.end(), { At.X, At.Y, At.Z });
				Facings.insert(Facings.end(), { Facing.X, Facing.Y, Facing.Z });
				Rgb.insert(Rgb.end(), { Paints[Paint][0], Paints[Paint][1], Paints[Paint][2] });
				return static_cast<uint32_t>(Points.size() / 3 - 1);
			}
			void Lathe(const Ring* Rings, size_t Count, int Round)
			{
				Points.clear();
				Facings.clear();
				Rgb.clear();
				Triangles.clear();
				for (size_t R = 0; R + 1 < Count; ++R)
				{
					const Ring &A = Rings[R], &B = Rings[R + 1];
					const float Dx = (B.Along - A.Along) * Long, Dr = (B.Wide - A.Wide) * Thick * 0.5f, L = std::max(1e-6f, std::sqrt(Dx * Dx + Dr * Dr));
					const uint32_t First = static_cast<uint32_t>(Points.size() / 3);
					for (int K = 0; K <= Round; ++K)
					{
						const float Turn = 2.f * Pi * static_cast<float>(K) / static_cast<float>(Round), C = std::cos(Turn), S = std::sin(Turn);
						for (const Ring* On : { &A, &B })
						{
							const float Wide = On->Wide * Thick * 0.5f;
							Corner({ (On->Along - 0.5f) * Long, Wide * C, Wide * S }, { -Dr / L, Dx / L * C, Dx / L * S }, A.Paint);
						}
					}
					for (uint32_t K = 0; K < static_cast<uint32_t>(Round); ++K)
					{
						const uint32_t P = First + K * 2;
						if (A.Wide > 0.f) Triangles.insert(Triangles.end(), { P, P + 1, P + 2 });
						if (B.Wide > 0.f) Triangles.insert(Triangles.end(), { P + 2, P + 1, P + 3 });
					}
				}
			}
		};
	}

	void ShellMesh(float Long, float Thick, std::vector<float>& OutPoints, std::vector<float>& OutFacings, std::vector<uint8_t>& OutRgb, std::vector<uint32_t>& OutTriangles)
	{
		constexpr Ring Rings[] = { { 0.f, 0.f, 0 }, { 0.f, 1.f, 0 }, { 0.012f, 1.f, 0 }, { 0.02f, 0.93f, 0 }, { 0.5f, 0.88f, 0 }, { 0.57f, 0.74f, 0 },
			{ 0.62f, 0.73f, 1 }, { 0.8f, 0.72f, 1 }, { 0.9f, 0.5f, 1 }, { 0.96f, 0.28f, 1 }, { 1.f, 0.1f, 1 }, { 1.f, 0.f, 1 } };
		constexpr uint8_t Paints[2][3] = { { 158, 124, 62 }, { 62, 64, 56 } };
		Turnery { Long, Thick, Paints, OutPoints, OutFacings, OutRgb, OutTriangles }.Lathe(Rings, sizeof(Rings) / sizeof(Rings[0]), 12);
	}

	void BombMesh(float Long, float Thick, std::vector<float>& OutPoints, std::vector<float>& OutFacings, std::vector<uint8_t>& OutRgb, std::vector<uint32_t>& OutTriangles)
	{
		// A drop of iron on a tail tube with six fins, a brass fuze at its nose.
		constexpr Ring Rings[] = { { 0.f, 0.f, 0 }, { 0.f, 0.3f, 0 }, { 0.3f, 0.3f, 1 }, { 0.42f, 0.62f, 1 }, { 0.55f, 0.92f, 1 }, { 0.64f, 1.f, 1 }, { 0.72f, 0.97f, 1 },
			{ 0.82f, 0.78f, 1 }, { 0.9f, 0.48f, 2 }, { 0.96f, 0.34f, 2 }, { 1.f, 0.2f, 2 }, { 1.f, 0.f, 2 } };
		constexpr uint8_t Paints[3][3] = { { 92, 92, 88 }, { 78, 80, 62 }, { 150, 122, 70 } };
		Turnery On { Long, Thick, Paints, OutPoints, OutFacings, OutRgb, OutTriangles };
		On.Lathe(Rings, sizeof(Rings) / sizeof(Rings[0]), 10);
		for (int K = 0; K < 6; ++K)
		{
			const float Turn = Pi * static_cast<float>(K) / 3.f, C = std::cos(Turn), S = std::sin(Turn);
			const float In = 0.14f * Thick, Rim = 0.47f * Thick, X0 = -0.5f * Long, X1 = -0.3f * Long, X2 = -0.22f * Long;
			for (const float Way : { 1.f, -1.f })
			{
				const Vec3 N { 0.f, -S * Way, C * Way }, Lift = Times(N, 0.001f);
				const uint32_t A = On.Corner(Plus({ X0, In * C, In * S }, Lift), N, 0), B = On.Corner(Plus({ X0, Rim * C, Rim * S }, Lift), N, 0);
				const uint32_t D = On.Corner(Plus({ X1, Rim * C, Rim * S }, Lift), N, 0), E = On.Corner(Plus({ X2, In * C, In * S }, Lift), N, 0);
				// (wound as the lathe's own faces are, their outside to the left-handed axes' eye)
				if (Way > 0.f) OutTriangles.insert(OutTriangles.end(), { A, D, B, A, E, D });
				else OutTriangles.insert(OutTriangles.end(), { A, B, D, A, D, E });
			}
		}
	}

	Xform RoundFrame(const RoundNow& R)
	{
		const Vec3 X = UnitOr(R.Way, { 1.f, 0.f, 0.f });
		const Vec3 Y = UnitOr(Across({ 0.f, 0.f, 1.f }, X), { 0.f, 1.f, 0.f });
		const Vec3 Z = Across(X, Y);
		Xform F;
		F.R[0] = X.X; F.R[1] = Y.X; F.R[2] = Z.X;
		F.R[3] = X.Y; F.R[4] = Y.Y; F.R[5] = Z.Y;
		F.R[6] = X.Z; F.R[7] = Y.Z; F.R[8] = Z.Z;
		F.T[0] = R.At.X;
		F.T[1] = R.At.Y;
		F.T[2] = R.At.Z;
		return F;
	}

	Worker Worker::Of(const CrewNow& C, const std::vector<Worker>& Old, bool bJump)
	{
		Worker M;
		for (const Worker& Was : Old)
		{
			if (Was.Man == C.Man && !bJump && std::hypot(C.X - Was.RulesX, C.Y - Was.RulesY) < 3.0) M = Was;
		}
		M.Man = C.Man;
		M.RulesX = C.X;
		M.RulesY = C.Y;
		return M;
	}

	bool Worker::Stand(const CrewNow& C, double PostX, double PostY, float PostF, float Near, double Loose, float Dt)
	{
		// (once at it he keeps where he kneels while she is laid a few degrees over and back, and shuffles after her only
		// when his work has moved off from him)
		const double Strays = std::hypot(PostX - KeptX, PostY - KeptY);
		if (!bKept || bNew || Strays > (bShifts ? 0.01 : Loose))
		{
			KeptX = PostX;
			KeptY = PostY;
		}
		if (!bKept || bNew || std::fabs(Wrapped(PostF - KeptF)) > 0.2f) KeptF = PostF;
		bKept = Near > 0.99f;
		const double WantX = (KeptX - C.X) * static_cast<double>(Near), WantY = (KeptY - C.Y) * static_cast<double>(Near);
		const bool bAt = C.bWorks || C.bDucks;
		const float WantTurn = bAt ? Wrapped(KeptF - static_cast<float>(C.Facing)) * Near : 0.f;
		if (bNew)
		{
			OffX = WantX;
			OffY = WantY;
			Turn = WantTurn;
		}
		else
		{
			const double Dx = WantX - OffX, Dy = WantY - OffY, L = std::hypot(Dx, Dy);
			bShifts = L > 0.02;
			const double K = L > 1e-6 ? std::min(1.0, 1.2 * static_cast<double>(Dt) / L) : 1.0;
			OffX += Dx * K;
			OffY += Dy * K;
			Turn = Wrapped(Turn + Clamp(Wrapped(WantTurn - Turn), -2.6f * Dt, 2.6f * Dt));
		}
		Settled = bNew ? 1.f : C.bFree ? Settled + Dt : 0.f;
		// (once he is there and all but turned to it, and down at it, not on his way down or up)
		return C.bWorks && Settled > 0.05f && std::hypot(PostX - C.X - OffX, PostY - C.Y - OffY) < 0.35 && std::fabs(Wrapped(PostF - static_cast<float>(C.Facing) - Turn)) < 0.7f;
	}

	void Worker::Follow(const CrewNow& C, const Ask& Asked, float Dt, const HeightFn& Height, Doing& Out)
	{
		const auto Hand = [&](Arm& A, const Work::Hand& To)
		{
			// (his hands go up to his helmet at once, and to his work as a man reaches out)
			const float Rate = Dt / (To.On == Work::Helmet || A.On == Work::Helmet ? 0.24f : 0.45f);
			if (A.On == Work::Field && A.W > 0.f && (To.W <= 0.f || To.On != Work::Field) && !bNew)
			{
				// (let go, it is left where it is, and his hand comes back to him from there)
				const float F = static_cast<float>(C.Facing) + Turn, Sin = std::sin(F), Cos = std::cos(F);
				const double X = C.X + OffX, Y = C.Y + OffY;
				const auto Own = [&](const Vec3& V) { return Vec3 { V.X * Sin + V.Y * Cos, V.X * Cos - V.Y * Sin, V.Z }; };
				A.At = Own({ static_cast<float>(static_cast<double>(A.At.X) - X), static_cast<float>(static_cast<double>(A.At.Y) - Y), A.At.Z - static_cast<float>(Height(X, Y)) });
				A.Palm = Own(A.Palm);
				A.On = Work::Body;
			}
			const bool bOther = A.W > 0.f && (To.W <= 0.f || A.On != To.On);
			if (bNew)
			{
				A = { To.At, To.Palm, To.W, To.On };
				return;
			}
			if (bOther)
			{
				// (off what it held before it takes up something held another way)
				A.W = std::max(0.f, A.W - Rate);
				return;
			}
			if (To.W <= 0.f) return;
			if (A.W <= 0.f) A = { To.At, To.Palm, 0.f, To.On };
			const bool bArc = To.On == Work::Body;
			A.At = HandParts::Step(A.At, To.At, (bArc ? 3.6f : 3.2f) * Dt);
			// (on the thing itself once there: a wheel that turns, a round on its way)
			if (!bArc && Size(Less(A.At, To.At)) < 0.05f) A.At = To.At;
			A.Palm = UnitOr(HandParts::Step(A.Palm, To.Palm, 6.f * Dt), To.Palm);
			A.W = std::min(1.f, A.W + Rate);
		};
		Hand(Left, Asked.Left);
		Hand(Right, Asked.Right);
		if (bNew)
		{
			LookW = Asked.LookW;
			Look = Asked.Look;
			Sling = Asked.Sling;
		}
		if (Asked.LookW > 0.f) Look = LookW <= 0.f ? Asked.Look : HandParts::Step(Look, Asked.Look, std::max(4.f, Size(Less(Asked.Look, Look)) * 5.f) * Dt);
		LookW = HandParts::Step(LookW, Asked.LookW, Dt / 0.4f);
		Sling = HandParts::Step(Sling, Asked.Sling, Dt / 0.25f);
		Bow = Asked.Bow;
		bNew = false;
		if (!Asked.bPosted)
		{
			// (no post at her, or no longer: back to the rules' place)
			const double L2 = std::hypot(OffX, OffY), K = L2 > 1e-6 ? std::max(0.0, 1.0 - 1.2 * static_cast<double>(Dt) / L2) : 0.0;
			OffX *= K;
			OffY *= K;
			Turn = HandParts::Step(Turn, 0.f, 2.6f * Dt);
		}

		Out.bHas = Left.W > 0.f || Right.W > 0.f || LookW > 0.f || Sling > 0.f || Bow != 0.f || OffX != 0.0 || OffY != 0.0 || Turn != 0.f;
		Out.Do.Left = { Left.At, Left.Palm, Ease(Left.W), Left.On };
		Out.Do.Right = { Right.At, Right.Palm, Ease(Right.W), Right.On };
		Out.Do.Look = Look;
		Out.Do.LookW = Ease(LookW);
		Out.Do.Bow = Bow;
		Out.Do.Sling = Ease(Sling);
		Out.Do.OffX = OffX;
		Out.Do.OffY = OffY;
		Out.Do.Turn = Turn;
	}

	void GunCrew::Step(const GunPlan& Plan, const GunNow& Gun, const std::vector<CrewNow>& Crew, double LifeDt, const HeightFn& Height)
	{
		Shown.clear();
		Outs.assign(Crew.size(), Doing());
		Yard Hers;
		Hers.X = Gun.X;
		Hers.Y = Gun.Y;
		Hers.Sin = static_cast<float>(std::sin(Gun.Facing));
		Hers.Cos = static_cast<float>(std::cos(Gun.Facing));
		const bool bFired = Gun.Since + 1e-6 < Was;
		// (a jump in time, or a gun moved: each straight to his work, nothing carried over the field)
		const bool bJump = !bBegun || LifeDt < 0.0 || LifeDt > 1.0 || std::hypot(Gun.X - LastX, Gun.Y - LastY) > 1.0;
		Was = Gun.Since;
		LastX = Gun.X;
		LastY = Gun.Y;
		bBegun = true;
		const float Dt = static_cast<float>(Clamp(static_cast<float>(LifeDt), 0.f, 1.f));

		// Who does what: the first four able men at the gun, in the crew's order, are her layer, her loader, her commander and
		// the ammunition man, as the drill gives them their places.
		std::vector<Worker> Kept;
		Kept.reserve(Crew.size());
		int By[4] = { -1, -1, -1, -1 };
		int Rank = 0;
		for (size_t I = 0; I < Crew.size(); ++I)
		{
			Kept.push_back(Worker::Of(Crew[I], Mates, bJump));
			// (limbered, moved or knocked out she needs nobody: each lets go of what he holds and is the rules' again)
			if (!Crew[I].bAble || !Gun.bWorked) continue;
			if (Rank < 4) By[Rank] = static_cast<int>(I);
			++Rank;
		}
		Mates.swap(Kept);
		const GunPlan::Post* Posts[4] = { &Plan.Layer, &Plan.Loader, &Plan.Chief, &Plan.Bearer };

		// Where each is drawn, and whether he is there with his hands free.
		constexpr double Reach = 0.56; // to a round on the ground from where he kneels: as far as its place in the plan
		bool bThere[4] = { false, false, false, false };
		Vec3 Foot[4], Ahead[4], Right[4];
		// (her breech swung aside as she is laid without her trails being shifted: her loader goes over with it)
		const Vec3 Across = Hers.Way(0.f, 1.f, 0.f), Bared = Less(Gun.Breech, Times(Gun.Bore, Plan.Long * 0.5f));
		const float Swung = Clamp((static_cast<float>(static_cast<double>(Bared.X) - Gun.X)) * Across.X + (static_cast<float>(static_cast<double>(Bared.Y) - Gun.Y)) * Across.Y, -0.36f, 0.36f);
		for (int R = 0; R < 4; ++R)
		{
			if (By[R] < 0) continue;
			const CrewNow& C = Crew[static_cast<size_t>(By[R])];
			Worker& M = Mates[static_cast<size_t>(By[R])];
			const Vec3 Drill = Hers.Way(Places[R][0], Places[R][1], 0.f);
			const float Off = static_cast<float>(std::hypot(Gun.X + static_cast<double>(Drill.X) - C.X, Gun.Y + static_cast<double>(Drill.Y) - C.Y));
			// (coming up to his place he bears toward his work: all of it within a metre, none from three and a half)
			const float Near = Clamp((3.5f - Off) / 2.5f, 0.f, 1.f);
			Vec3 To = Hers.Way(Posts[R]->X, Posts[R]->Y, 0.f);
			if (R == 0)
			{
				const Vec3 Rest = Hers.Way(Plan.Wheels.X, Plan.Wheels.Y, 0.f), Now = Times(Plus(Gun.WheelL, Gun.WheelR), 0.5f);
				To = Plus(To, { static_cast<float>(static_cast<double>(Now.X) - Gun.X) - Rest.X, static_cast<float>(static_cast<double>(Now.Y) - Gun.Y) - Rest.Y, 0.f });
			}
			if (R == 1) To = Plus(To, Times(Across, Swung));
			double PostX = Gun.X + static_cast<double>(To.X), PostY = Gun.Y + static_cast<double>(To.Y);
			const float PostF = static_cast<float>(Gun.Facing) + Posts[R]->Turn;
			if (R == 3 && Bearers.bHere && !Bearers.bHeld)
			{
				// (his next lies where it was laid, and she has been turned since: he shuffles over to where he reaches it)
				const double Dx = static_cast<double>(Bearers.Now.At.X) - PostX, Dy = static_cast<double>(Bearers.Now.At.Y) - PostY, L = std::hypot(Dx, Dy);
				if (L > Reach && L < 1.6)
				{
					PostX += Dx * (1.0 - Reach / L);
					PostY += Dy * (1.0 - Reach / L);
				}
			}
			// (his hands free once he is there and all but turned to it, and up from the ground if he came crawling)
			bThere[R] = M.Stand(C, PostX, PostY, PostF, Near, R == 0 ? 0.08 : 0.16, Dt);
			const double X = C.X + M.OffX, Y = C.Y + M.OffY;
			Foot[R] = { static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Height(X, Y)) };
			const float F = static_cast<float>(C.Facing) + M.Turn;
			Ahead[R] = { std::sin(F), std::cos(F), 0.f };
			Right[R] = { std::cos(F), -std::sin(F), 0.f };
		}

		// ---- The rounds -------------------------------------------------------------------------------------------
		const Vec3 Level = Hers.Way(1.f, 0.f, 0.f);
		const float Half = Plan.Long * 0.5f, Lies = Plan.Thick * 0.5f;
		const auto Lap = [&](int R, float Up) { return Plus(Foot[R], Plus(Times(Ahead[R], 0.33f), { 0.f, 0.f, Up })); };
		const Vec3 HandOver = Hers.At(Plan.Hand.X, Plan.Hand.Y + 0.5f * Swung, Plan.Hand.Z, Height);
		// (laid on the ground beside him once, and again only where she has been turned or moved far from it)
		const Vec3 Beside0 = Hers.At(Plan.Pile.X, Plan.Pile.Y, 0.f, Height);
		if (bJump || !Gun.bWorked || std::hypot(Beside0.X - PileAt.X, Beside0.Y - PileAt.Y) > 0.6f)
		{
			PileAt = Beside0;
			PileWay = Level;
			PileSide = Hers.Way(0.f, -0.13f, 0.f);
		}
		const auto Piled = [&](int N)
		{
			const Vec3 P = Plus(PileAt, Times(PileSide, static_cast<float>(N)));
			return Vec3 { P.X, P.Y, static_cast<float>(Height(static_cast<double>(P.X), static_cast<double>(P.Y))) + Lies };
		};
		const Vec3 Behind = Less(Gun.Breech, Times(Gun.Bore, Half + 0.05f)), Home = Plus(Gun.Breech, Times(Gun.Bore, Half - 0.02f));
		const float S = static_cast<float>(std::min(Gun.Since, 1e6));
		// (a man has the round once both his hands are on it)
		const auto Has = [&](int R, const Round& Rd, float Wide)
		{
			if (By[R] < 0 || !bThere[R]) return false;
			const Worker& M = Mates[static_cast<size_t>(By[R])];
			if (M.Left.W < 0.9f || M.Right.W < 0.9f || M.Left.On != Work::Field || M.Right.On != Work::Field) return false;
			const Vec3 Mid = Times(Plus(M.Left.At, M.Right.At), 0.5f);
			return Size(Less(Mid, Rd.Now.At)) < Wide;
		};
		const auto Bring = [&](Round& Rd, const Vec3& At, const Vec3& Way, float Speed)
		{
			Rd.Now.At = HandParts::Step(Rd.Now.At, At, Speed * Dt);
			Rd.Now.Way = UnitOr(HandParts::Step(Rd.Now.Way, Way, 5.f * Dt), Way);
		};
		const auto Drop = [&](Round& Rd)
		{
			const Vec3 Under { Rd.Now.At.X, Rd.Now.At.Y, static_cast<float>(Height(static_cast<double>(Rd.Now.At.X), static_cast<double>(Rd.Now.At.Y))) + Lies };
			Bring(Rd, Under, UnitOr({ Rd.Now.Way.X, Rd.Now.Way.Y, 0.f }, Level), 3.f);
		};
		if (bJump)
		{
			Loaders = Bearers = Round();
			bLoads = false;
			if (bThere[1]) Loaders = { { Lap(1, 0.66f), Level, true }, true, true };
			if (bThere[3]) Bearers = { { Lap(3, 0.6f), Level, true }, true, true };
		}
		if (!Gun.bWorked)
		{
			// (her rounds go with her)
			Loaders = Bearers = Round();
			bLoads = false;
		}
		// (one dropped too far off to be taken up again is left out of it)
		const auto Lost = [&](int R, const Round& Rd) { return Rd.bHere && !Rd.bHeld && By[R] >= 0 && Size(Less(Rd.Now.At, Foot[R])) > 1.f; };
		if (Lost(1, Loaders)) Loaders = Round();
		if (Lost(3, Bearers)) Bearers = Round();
		// (nor is one carried over the field to a man who was somewhere else a moment ago)
		const auto Left = [&](int R, const Round& Rd) { return Rd.bHere && Rd.bHeld && bThere[R] && Size(Less(Rd.Now.At, Foot[R])) > Afar; };
		if (Left(1, Loaders)) Loaders = { { Lap(1, 0.66f), Level, true }, true, true };
		if (Left(3, Bearers)) Bearers = { { Lap(3, 0.6f), Level, true }, true, true };
		if (bFired && Loaders.bHeld && bThere[1]) bLoads = true;
		if (!bThere[1]) bLoads = false;
		const bool bAsks = bThere[1] && !Loaders.bHere;
		bool bSwings = false, bPushes = false;
		if (Loaders.bHere)
		{
			if (!Loaders.bHeld) Loaders.bHeld = Has(1, Loaders, 0.12f);
			if (!bThere[1]) Loaders.bHeld = false;
			if (!Loaders.bHeld) Drop(Loaders);
			else if (bLoads && S >= 1.12f)
			{
				bSwings = true;
				bPushes = S >= 1.44f && Size(Less(Loaders.Now.At, Behind)) < Plan.Long;
				if (bPushes) Bring(Loaders, Mixed(Behind, Home, Clamp((S - 1.44f) / 0.32f, 0.f, 1.f)), Gun.Bore, 4.5f);
				else Bring(Loaders, Behind, Gun.Bore, 2.6f);
				if (S >= 1.76f && Size(Less(Loaders.Now.At, Home)) < 0.12f)
				{
					Loaders = Round();
					bLoads = false;
					++Fed;
				}
				else if (S > 2.6f) bLoads = false;
			}
			else Bring(Loaders, Lap(1, 0.66f), Level, 1.8f);
		}
		if (Bearers.bHere)
		{
			if (!Bearers.bHeld) Bearers.bHeld = Has(3, Bearers, 0.12f);
			if (!bThere[3]) Bearers.bHeld = false;
			if (!Bearers.bHeld) Drop(Bearers);
			else if (bAsks) Bring(Bearers, HandOver, Level, 1.7f);
			else Bring(Bearers, Lap(3, 0.6f), Level, 1.7f);
			if (bAsks && Bearers.bHeld && Size(Less(Bearers.Now.At, HandOver)) < 0.05f && Has(1, Bearers, 0.14f))
			{
				Loaders = Bearers;
				Bearers = Round();
			}
		}
		else if (By[3] >= 0)
		{
			// (his next lies on the pile till he takes it up)
			Bearers = { { Piled(0), PileWay, false }, true, false };
		}
		// (no ammunition man: the loader takes his own up from the ground beside him)
		const bool bAlone = By[3] < 0;
		const Vec3 Beside = Hers.At(Plan.Hand.X, Plan.Hand.Y, Lies, Height);
		if (bAsks && !Loaders.bHere && bAlone && S > 1.f)
		{
			Loaders = { { Beside, Level, false }, true, false };
		}

		// ---- The hands --------------------------------------------------------------------------------------------
		const float Kick = S < 0.06f ? S / 0.06f : std::max(0.f, 1.f - (S - 0.06f) / 0.45f);
		for (size_t I = 0; I < Mates.size(); ++I)
		{
			Worker& M = Mates[I];
			const CrewNow& C = Crew[I];
			if (!C.bAble)
			{
				// (hit: the crowd lets go of what he was doing as he falls)
				M = Worker();
				M.Man = C.Man;
				continue;
			}
			int R = -1;
			for (int K = 0; K < 4; ++K)
			{
				if (By[K] == static_cast<int>(I)) R = K;
			}
			Worker::Ask To;
			Work::Hand& L = To.Left;
			Work::Hand& Rt = To.Right;
			Vec3& Look = To.Look;
			float& LookW = To.LookW;
			To.bPosted = R >= 0;
			To.Sling = Gun.bWorked && (C.bWorks || C.bDucks) ? 1.f : 0.f;
			// (a round in his hands: the hand on his nose's side ahead on it, the other behind, both under it)
			const auto Carry = [&](const RoundNow& Rd, float Fore, float Aft)
			{
				// (taken up from the ground by its top, then under it)
				const float Off = Rd.At.Z - Lies - static_cast<float>(Height(static_cast<double>(Rd.At.X), static_cast<double>(Rd.At.Y)));
				const float Under = Ease((Off - 0.06f) / 0.2f) * 2.f - 1.f;
				const Vec3 Low { 0.f, 0.f, -(Lies + 0.02f) * Under };
				const Vec3 A = Plus(Rd.At, Plus(Times(Rd.Way, Fore * Plan.Long), Low)), B = Plus(Rd.At, Plus(Times(Rd.Way, -Aft * Plan.Long), Low));
				const bool bRightAhead = Along(Rd.Way, Right[R]) >= 0.f;
				L.At = bRightAhead ? B : A;
				Rt.At = bRightAhead ? A : B;
				L.Palm = Rt.Palm = { 0.f, 0.f, Under < 0.f ? -1.f : 1.f };
				L.W = Rt.W = 1.f;
			};
			if (C.bDucks && Gun.bWorked)
			{
				// Head down behind the shield, both hands on his helmet.
				L.On = Rt.On = Work::Helmet;
				L.At = { -0.01f, -0.13f, 0.2f };
				Rt.At = { -0.01f, 0.13f, 0.2f };
				L.Palm = { 0.f, 0.75f, -0.66f };
				Rt.Palm = { 0.f, -0.75f, -0.66f };
				L.W = Rt.W = 1.f;
			}
			else if (R == 0 && bThere[0])
			{
				// Her layer: his left hand on her traverse, his right on her elevation, his eye at the sight between them.
				L.At = Gun.WheelL;
				Rt.At = Gun.WheelR;
				L.W = Rt.W = 1.f;
				Look = Plus(Gun.WheelL, Plus(Hers.Way(0.5f, 0.12f, 0.f), { 0.f, 0.f, 0.3f }));
				LookW = 0.8f;
			}
			else if (R == 1 && bThere[1])
			{
				if (bSwings)
				{
					// Her loader thrusts it home: the hand on the muzzle's side holds its case and goes in with it as far as her
					// breech, so that at the last his fist is behind its base; the other keeps its base up as far as he reaches.
					Carry(Loaders.Now, 0.06f, 0.36f);
					if (bPushes)
					{
						const bool bRightAhead = Along(Loaders.Now.Way, Right[R]) >= 0.f;
						Work::Hand& Rear = bRightAhead ? L : Rt;
						Work::Hand& Front = bRightAhead ? Rt : L;
						const auto Before = [&](Work::Hand& H, float Most)
						{
							const float Past = Along(Less(H.At, Gun.Breech), Gun.Bore) + Most;
							if (Past > 0.f) H.At = Less(H.At, Times(Gun.Bore, Past));
						};
						Before(Front, 0.05f);
						Before(Rear, 0.42f);
						Front.Palm = Rear.Palm = Loaders.Now.Way;
					}
					Look = Gun.Breech;
				}
				else if (Loaders.bHere)
				{
					Carry(Loaders.Now, 0.18f, 0.2f);
					Look = Loaders.bHeld ? Gun.Breech : Loaders.Now.At;
				}
				else
				{
					// Empty hands held out for the next.
					Carry({ HandOver, Level, false }, 0.1f, 0.12f);
					Look = Bearers.bHere ? Bearers.Now.At : HandOver;
				}
				LookW = 0.8f;
			}
			else if (R == 3 && bThere[3] && Bearers.bHere)
			{
				Carry(Bearers.Now, 0.3f, 0.34f);
				Look = Bearers.bHeld ? (bAsks ? HandOver : Gun.Breech) : Bearers.Now.At;
				LookW = 0.7f;
			}
			else if (R == 2 && bThere[2])
			{
				// Her commander: his right arm up as she is made ready, down as she fires; else his hands on his thigh.
				L.On = Rt.On = Work::Body;
				L.At = { 0.27f, -0.17f, 0.62f };
				L.Palm = { 0.f, 0.f, -1.f };
				L.W = 1.f;
				const float T = static_cast<float>(Gun.Till);
				const bool bUp = T >= 0.f && T < 1.5f, bCut = S < 0.55f;
				if (bUp && !bCut)
				{
					Rt.At = { 0.12f, 0.34f, 1.4f };
					Rt.Palm = { 1.f, 0.f, 0.f };
				}
				else if (bCut)
				{
					Rt.At = { 0.5f, 0.3f, 0.72f };
					Rt.Palm = { 0.f, -1.f, 0.f };
				}
				else
				{
					Rt.At = { 0.16f, 0.2f, 0.58f };
					Rt.Palm = { 0.f, 0.f, -1.f };
				}
				Rt.W = 1.f;
				Look = Plus(Gun.Breech, Hers.Way(40.f, 0.f, 0.f));
				LookW = 0.7f;
			}
			if (C.bWorks) To.Bow = 0.09f * Kick * (R == 0 ? 0.6f : 1.f);

			M.Follow(C, To, Dt, Height, Outs[I]);
		}

		if (Loaders.bHere) Shown.push_back({ Loaders.Now.At, Loaders.Now.Way, Loaders.bHeld });
		if (Bearers.bHere) Shown.push_back({ Bearers.Now.At, Bearers.Now.Way, Bearers.bHeld });
		if (By[3] >= 0 || By[1] >= 0)
		{
			for (int N = By[3] >= 0 ? 1 : 0; N < 4; ++N) Shown.push_back({ Piled(N), PileWay, false });
		}
	}

	bool TeamPlan::Read(const LandTeamGun::Kind& K, const LandKit::Model& M)
	{
		const auto At = [&](const char* Name, Vec3& Out)
		{
			const int I = M.SocketIndex(Name);
			if (I < 0) return false;
			const LandKit::V3& V = M.Sockets[static_cast<size_t>(I)].At;
			Out = { static_cast<float>(V.X), static_cast<float>(V.Y), static_cast<float>(V.Z) };
			return true;
		};
		const auto Own = [](const LandKit::V3& V) { return Vec3 { static_cast<float>(V.X), static_cast<float>(V.Y), static_cast<float>(V.Z) }; };
		bMortar = K.bMortar;
		bKneels = K.bKneels;
		Muzzle = Own(K.Muzzle);
		Bore = Own(K.Bore);
		Pin = Own(K.Pivot);
		const Vec3 Seat = Own(K.Seat);
		if (bMortar)
		{
			Side = 1.f;
			if (!At("sight", GripL) || !At("grip.traverse", GripR)) return false;
			// (her gunner turned toward her sight; her number two across from him, close by her muzzle and turned to it, the
			// bombs at his right hand: his chest is a little turned to that side already)
			Gunner = { Seat.X, Seat.Y, 0.5f };
			Two = { Muzzle.X - 0.12f, 0.39f, -1.5f };
			Pile = { Two.X + 0.34f, Two.Y + 0.1f, 0.f };
			return true;
		}
		if (!At("grip.gunner.l", GripL) || !At("grip.gunner.r", GripR) || !At("feed", Feed) || !At("box", Box)) return false;
		Side = K.FeedSide > 0 ? 1.f : -1.f;
		bStrip = K.Swung.empty();
		Gunner = { Seat.X, Seat.Y, 0.f };
		// (a tall one's grips are over the head of a man who lies: he kneels close behind them, as at the Vickers)
		if (!bKneels && 0.5f * (GripL.Z + GripR.Z) > 0.44f)
		{
			bKneels = true;
			Gunner.X = 0.5f * (GripL.X + GripR.X) - 0.35f;
		}
		// (lying, his shoulders are half a metre ahead of his belt buckle, so he lies back from what he feeds; kneeling he is
		// close by, turned in to her)
		if (bKneels) Two = { Feed.X - 0.16f, Feed.Y + Side * 0.52f, -Side * 1.f };
		else Two = { Feed.X - 0.74f, Feed.Y + Side * (bStrip ? 0.5f : 0.7f), -Side * 0.08f };
		return true;
	}

	void ReadTeam(const LandTeamGun::Kind& K, const LandTeamGun::Gun& G, TeamNow& Out)
	{
		using State = LandTeamGun::Gun::State;
		Out.X = G.X;
		Out.Y = G.Y;
		Out.Facing = G.Facing;
		Out.Swing = static_cast<float>(G.Traverse) * Pi / 180.f;
		Out.bSet = G.Is == State::SetUp;
		Out.bCarried = G.Is == State::Carried;
		Out.bFires = G.bFiring;
		Out.Turned = G.TurnedFrame(K);
		Out.Swung = G.SwungFrame(K);
	}

	void TeamCrew::Step(const TeamPlan& Plan, const TeamNow& Gun, const std::vector<CrewNow>& Crew, double LifeDt, const HeightFn& Height)
	{
		Shown.clear();
		Outs.assign(Crew.size(), Doing());
		Yard Hers;
		Hers.X = Gun.X;
		Hers.Y = Gun.Y;
		Hers.Sin = static_cast<float>(std::sin(Gun.Facing));
		Hers.Cos = static_cast<float>(std::cos(Gun.Facing));
		const bool bFired = Gun.Since + 1e-6 < Was;
		// (a jump in time: each straight to his work. She goes over the field on her gunner's shoulder, so a move is none.)
		const bool bJump = !bBegun || LifeDt < 0.0 || LifeDt > 1.0;
		const bool bMoved = bJump || std::hypot(Gun.X - LastX, Gun.Y - LastY) > 1.0;
		Was = Gun.Since;
		LastX = Gun.X;
		LastY = Gun.Y;
		bBegun = true;
		const float Dt = Clamp(static_cast<float>(LifeDt), 0.f, 1.f);

		std::vector<Worker> Kept;
		Kept.reserve(Crew.size());
		Second = -1;
		for (size_t I = 0; I < Crew.size(); ++I)
		{
			Kept.push_back(Worker::Of(Crew[I], Mates, bJump));
			if (I > 0 && Second < 0 && Crew[I].bAble) Second = static_cast<int>(I);
		}
		Mates.swap(Kept);

		// Where the two are drawn: each goes round with her as she is swung on her pin.
		const int By[2] = { !Crew.empty() && Crew[0].bAble ? 0 : -1, Second };
		bool bPosted[2] = { false, false }, bThere[2] = { false, false };
		Vec3 Foot, Ahead, Right;
		const float Cs = std::cos(Gun.Swing), Sn = std::sin(Gun.Swing);
		for (int R = 0; R < 2; ++R)
		{
			if (By[R] < 0 || !Gun.bSet) continue;
			const CrewNow& C = Crew[static_cast<size_t>(By[R])];
			Worker& M = Mates[static_cast<size_t>(By[R])];
			const GunPlan::Post& P = R == 0 ? Plan.Gunner : Plan.Two;
			const float Dx = P.X - Plan.Pin.X, Dy = P.Y - Plan.Pin.Y;
			const Vec3 To = Hers.Way(Plan.Pin.X + Dx * Cs - Dy * Sn, Plan.Pin.Y + Dx * Sn + Dy * Cs, 0.f);
			const double PostX = Gun.X + static_cast<double>(To.X), PostY = Gun.Y + static_cast<double>(To.Y);
			// (coming up he bears toward it: all of the way within a metre and a quarter, none from two and a half)
			const float Near = Clamp((2.5f - static_cast<float>(std::hypot(PostX - C.X, PostY - C.Y))) / 1.25f, 0.f, 1.f);
			bPosted[R] = Near > 0.f && (C.bWorks || C.bDucks);
			if (R == 1 && !M.bKept && !M.bNew)
			{
				// (one who comes up on her other side goes round with the rules' man first, not through her gunner)
				const double Over = (C.X - Gun.X) * static_cast<double>(Hers.Cos) - (C.Y - Gun.Y) * static_cast<double>(Hers.Sin);
				if (Over * static_cast<double>(Plan.Side) < 0.15) bPosted[R] = false;
			}
			if (!bPosted[R]) continue;
			bThere[R] = M.Stand(C, PostX, PostY, static_cast<float>(Gun.Facing) + Gun.Swing + P.Turn, Near, 0.1, Dt);
			if (R == 1)
			{
				const double X = C.X + M.OffX, Y = C.Y + M.OffY;
				const float F = static_cast<float>(C.Facing) + M.Turn;
				Foot = { static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Height(X, Y)) };
				Ahead = { std::sin(F), std::cos(F), 0.f };
				Right = { std::cos(F), -std::sin(F), 0.f };
			}
		}

		// ---- The bombs --------------------------------------------------------------------------------------------
		const float S = static_cast<float>(std::min(Gun.Since, 1e6)), Till = static_cast<float>(Gun.Till);
		const Vec3 Bore = Gun.Turned.Turn(Plan.Bore), Mouth = Gun.Turned.Point(Plan.Muzzle);
		const Vec3 Over = Plus(Mouth, Times(Bore, Plan.Long * 0.5f - 0.06f));
		// (they stand on their fins, nose up, as they came out of their boxes)
		const float Lies = Plan.Long * 0.5f;
		const auto Piled = [&](int N)
		{
			const Vec3 P = Plus(PileAt, Times(PileSide, static_cast<float>(N)));
			return Vec3 { P.X, P.Y, static_cast<float>(Height(static_cast<double>(P.X), static_cast<double>(P.Y))) + Lies };
		};
		constexpr float EarsFor = 0.55f;
		bool bEars = false;
		if (!Plan.bMortar || !Gun.bSet) bBomb = bFalls = false;
		else
		{
			const Vec3 Beside = Hers.At(Plan.Pile.X, Plan.Pile.Y, 0.f, Height);
			if (bMoved || std::hypot(Beside.X - PileAt.X, Beside.Y - PileAt.Y) > 0.5f)
			{
				PileAt = Beside;
				PileWay = { 0.f, 0.f, 1.f };
				PileSide = Hers.Way(0.f, 0.1f, 0.f);
				if (!Bomb.bHeld) bBomb = false;
			}
			const auto Bring = [&](const Vec3& At, const Vec3& Way, float Speed)
			{
				Bomb.At = HandParts::Step(Bomb.At, At, Speed * Dt);
				Bomb.Way = UnitOr(HandParts::Step(Bomb.Way, Way, 5.f * Dt), Way);
			};
			const Vec3 Lap = Plus(Foot, Plus(Plus(Times(Ahead, 0.34f), Times(Right, 0.1f)), { 0.f, 0.f, 0.78f }));
			// (nor is one carried over the field to a man who was somewhere else a moment ago)
			if (bThere[1] && (bJump || (bBomb && Bomb.bHeld && Size(Less(Bomb.At, Foot)) > Afar)))
			{
				Bomb = { Lap, Bore, true };
				bBomb = true;
			}
			if (bFired && bBomb && (bFalls || (Bomb.bHeld && Size(Less(Bomb.At, Over)) < 0.25f)))
			{
				// (gone up the tube)
				if (!bFalls) ++Fed;
				bBomb = bFalls = false;
			}
			if (!bThere[1] && !bFalls) Bomb.bHeld = false;
			if (bBomb && bFalls)
			{
				// (down the tube to the striker: out of sight once its nose is in)
				Bomb.At = Less(Bomb.At, Times(Bore, 3.f * Dt));
			}
			else if (bBomb && Bomb.bHeld)
			{
				const bool bNext = Till >= 0.f && Till < 1.6f;
				Bring(bNext ? Over : Lap, Bore, 1.5f);
				if (bNext && Till < 0.3f && Size(Less(Bomb.At, Over)) < 0.03f)
				{
					Bomb.bHeld = false;
					bFalls = true;
					++Fed;
				}
			}
			else if (bBomb)
			{
				// (with the others, or set down where he was)
				const Vec3 Under { Bomb.At.X, Bomb.At.Y, static_cast<float>(Height(static_cast<double>(Bomb.At.X), static_cast<double>(Bomb.At.Y))) + Lies };
				Bring(Under, PileWay, 3.f);
				if (bPosted[1] && Size(Less(Bomb.At, Foot)) > 1.f) bBomb = false;
				if (bThere[1])
				{
					const Worker& M = Mates[static_cast<size_t>(By[1])];
					Bomb.bHeld = M.Left.W > 0.9f && M.Right.W > 0.9f && M.Left.On == Work::Field && M.Right.On == Work::Field
						&& Size(Less(Times(Plus(M.Left.At, M.Right.At), 0.5f), Bomb.At)) < 0.1f;
				}
			}
			else if (By[1] >= 0 && S > EarsFor) Bomb = { Piled(0), PileWay, false }, bBomb = true;
			bEars = bFalls || S < EarsFor;
		}

		// ---- The hands --------------------------------------------------------------------------------------------
		for (size_t I = 0; I < Mates.size(); ++I)
		{
			Worker& M = Mates[I];
			const CrewNow& C = Crew[I];
			if (!C.bAble)
			{
				M = Worker();
				M.Man = C.Man;
				continue;
			}
			const int R = By[0] == static_cast<int>(I) ? 0 : By[1] == static_cast<int>(I) ? 1 : -1;
			Worker::Ask To;
			Work::Hand& L = To.Left;
			Work::Hand& Rt = To.Right;
			To.bPosted = R >= 0 && bPosted[R];
			To.Sling = To.bPosted || (R == 0 && Gun.bCarried) ? 1.f : 0.f;
			const auto Ears = [&](float Out, float Up)
			{
				L.On = Rt.On = Work::Helmet;
				L.At = { 0.f, -Out, Up };
				Rt.At = { 0.f, Out, Up };
				L.Palm = { 0.f, 1.f, 0.f };
				Rt.Palm = { 0.f, -1.f, 0.f };
				L.W = Rt.W = 1.f;
			};
			if (R == 0 && Gun.bCarried)
			{
				// Her weapon on his shoulder: his right hand up on it, his left across at its strap.
				L.On = Rt.On = Work::Body;
				Rt.At = { 0.27f, 0.2f, 1.5f };
				Rt.Palm = { 0.f, 0.f, 1.f };
				L.At = { 0.2f, 0.04f, 1.3f };
				L.Palm = { -1.f, 0.f, 0.f };
				L.W = Rt.W = 1.f;
			}
			else if (To.bPosted && C.bDucks)
			{
				Ears(0.13f, 0.19f);
				L.Palm = { 0.f, 0.75f, -0.66f };
				Rt.Palm = { 0.f, -0.75f, -0.66f };
			}
			else if (R >= 0 && bThere[R] && Plan.bMortar)
			{
				const bool bCovers = R == 0 ? S < EarsFor || (Till >= 0.f && Till < 0.4f) : bEars;
				if (bCovers)
				{
					Ears(0.115f, 0.08f);
					To.Bow = R == 1 ? 0.3f : 0.12f;
				}
				else if (R == 0)
				{
					L.At = Gun.Turned.Point(Plan.GripL);
					Rt.At = Gun.Turned.Point(Plan.GripR);
					L.W = Rt.W = 1.f;
					To.Look = L.At;
					To.LookW = 0.8f;
				}
				else if (bBomb)
				{
					// (his hands on either side of its body, low on it as it goes over her muzzle)
					const Vec3 Body = Less(Bomb.At, Times(Bomb.Way, Plan.Long * 0.1f)), Wide = Times(Right, 0.055f);
					L.At = Less(Body, Wide);
					Rt.At = Plus(Body, Wide);
					L.Palm = Right;
					Rt.Palm = Times(Right, -1.f);
					L.W = Rt.W = 1.f;
					To.Look = Bomb.bHeld ? Mouth : Bomb.At;
					To.LookW = 0.7f;
				}
			}
			else if (R == 0 && bThere[0])
			{
				L.At = Gun.Turned.Point(Plan.GripL);
				Rt.At = Gun.Turned.Point(Plan.GripR);
				L.W = Rt.W = 1.f;
				To.Look = Gun.Turned.Point({ Plan.Muzzle.X + 12.f, 0.f, Plan.Muzzle.Z + 0.1f });
				To.LookW = 0.5f;
			}
			else if (R == 1 && bThere[1])
			{
				// The hand on her side at her belt, drawing it in as she fires and back for the next length; the other at its box.
				const float Cycle = static_cast<float>(std::fmod(std::max(0.0, Gun.Clock), 0.6) / 0.6);
				const float Drawn = !Gun.bFires ? 0.5f : Cycle < 0.6f ? Ease(Cycle / 0.6f) : 1.f - Ease((Cycle - 0.6f) / 0.4f);
				const float From = Plan.bStrip ? 0.08f : 0.2f, Last = Plan.bStrip ? 0.02f : 0.09f;
				const Vec3 Belt = Gun.Turned.Point(Plus(Plan.Feed, { 0.f, Plan.Side * (From + (Last - From) * Drawn), -0.03f - 0.03f * (1.f - Drawn) }));
				const Vec3 Lid = Gun.Swung.Point(Plus(Plan.Box, { 0.f, Plan.Side * 0.1f, 0.1f }));
				Work::Hand& Feeds = Plan.Side < 0.f ? Rt : L;
				Work::Hand& Holds = Plan.Side < 0.f ? L : Rt;
				Feeds.At = Belt;
				Feeds.Palm = { 0.f, 0.f, 1.f };
				Holds.At = Lid;
				Holds.Palm = { 0.f, 0.f, -1.f };
				L.W = Rt.W = 1.f;
				To.Look = Gun.bFires ? Belt : Gun.Turned.Point({ Plan.Muzzle.X + 12.f, 0.f, Plan.Muzzle.Z });
				To.LookW = 0.7f;
			}
			M.Follow(C, To, Dt, Height, Outs[I]);
		}

		if (Plan.bMortar && Gun.bSet)
		{
			if (bBomb && !(bFalls && Along(Less(Bomb.At, Mouth), Bore) < -Plan.Long * 0.5f)) Shown.push_back(Bomb);
			if (By[1] >= 0)
			{
				for (int N = 1; N < 5; ++N) Shown.push_back({ Piled(N), PileWay, false });
			}
		}
	}

	// ---- As the scene steps them ----------------------------------------------------------------------------------

	namespace
	{
		/** How far ahead a shot is known, battle seconds: as far as a live battle's pieces are sent ahead of its clock
		 * (LandBattleLive's LiveLead), so that one played from a recording is served the same. */
		constexpr double Foreseen = 2.5;
	}

	void Roll::Meet(const LandFeed::Recording& Rec, const LandMen::Crowd& Crowd, int Block, int K, int First, const char* Role)
	{
		for (Next = std::max(Next, First);; ++Next)
		{
			const int Man = Crowd.Find(Block, K, Next);
			if (Man < 0) return;
			const int Track = Rec.TrackIndexOf(Block, K, Next);
			if (Track < 0) return;
			if (*Role && Rec.Tracks[static_cast<size_t>(Track)].Role != Role) continue;
			Men.push_back(Man);
			Tracks.push_back(Track);
		}
	}

	void Roll::Muster(const LandFeed::Recording& Rec, const LandMen::Crowd& Crowd, double T, std::vector<CrewNow>& Out) const
	{
		Out.assign(Men.size(), CrewNow());
		for (size_t I = 0; I < Men.size(); ++I)
		{
			CrewNow& C = Out[I];
			float F = 0.f;
			C.Man = Men[I];
			Crowd.RulesPlaceOf(C.Man, C.X, C.Y, F);
			C.Facing = static_cast<double>(F);
			C.bAble = Crowd.Able(C.Man) && Crowd.Visible(C.Man);
			const size_t Track = static_cast<size_t>(Tracks[I]);
			const LandFeed::Change* Does = Track < Rec.Tracks.size() ? LandFeed::ChangeAt(Rec.Tracks[Track], T) : nullptr;
			C.bWorks = Does && (Does->Pose == "fire" || Does->Pose == "deployed" || Does->Pose == "wait");
			C.bDucks = Does && (Does->Pose == "cower" || Does->Pose == "hide");
			C.bFree = Crowd.HandsFree(C.Man);
		}
	}

	void Roll::Tell(LandMen::Crowd& Crowd, const std::vector<Doing>& Works) const
	{
		for (size_t I = 0; I < Men.size() && I < Works.size(); ++I)
		{
			if (Works[I].bHas) Crowd.SetWork(Men[I], Works[I].Do);
			else Crowd.EndWork(Men[I]);
		}
	}

	bool ServedGun::Step(const LandKit::Vehicle& V, int Track, const LandFeed::Recording& Rec, LandMen::Crowd& Crowd, const Moment& M, const HeightFn& Height)
	{
		if (Read < 0) Read = Plan.Read(V.Look()) ? 1 : 0;
		if (Read == 0 || Track < 0 || static_cast<size_t>(Track) >= Rec.Tracks.size()) return false;
		Hers.Meet(Rec, Crowd, V.Words().Block, V.Words().K, 1, "crew");
		// (each told that he serves her as he is met: his rifle on his back, kneeling at her with his hands free)
		for (; Told < Hers.Men.size(); ++Told) Crowd.Serve(Hers.Men[Told], 4);
		if (Hers.Men.empty() || !ReadGun(V, M.T, M.Life, Now)) return false;
		if (Now.Till > Foreseen * M.Life) Now.Till = -1.0;
		const LandFeed::Change* Pose = LandFeed::ChangeAt(Rec.Tracks[static_cast<size_t>(Track)], M.T);
		Now.bWorked = (V.Died < 0.0 || M.T < V.Died) && Pose && (Pose->Pose == "deployed" || Pose->Pose == "fire");
		Hers.Muster(Rec, Crowd, M.T, Seen);
		Crew.Step(Plan, Now, Seen, M.LifeDt, Height);
		Hers.Tell(Crowd, Crew.Works());
		return true;
	}

	bool ServedTeam::Step(const TeamPlan& Plan, const LandTeamGun::Kind& Kind, const LandTeamGun::Gun& G, int Track, const LandFeed::Recording& Rec, LandMen::Crowd& Crowd, const Moment& M, const HeightFn& Height)
	{
		if (Track < 0 || static_cast<size_t>(Track) >= Rec.Tracks.size()) return false;
		const LandFeed::Track& Tr = Rec.Tracks[static_cast<size_t>(Track)];
		Hers.Meet(Rec, Crowd, Tr.Block, Tr.K, 0, "");
		// (her gunner's hands are at her, and her number two's; the others lie or kneel by with their rifles, as before)
		const int Works = Plan.bKneels ? 4 : 3, Lies = Plan.bKneels ? 2 : 1;
		for (; Told < Hers.Men.size(); ++Told) Crowd.Serve(Hers.Men[Told], Told == 0 ? Works : Lies);
		if (Hers.Men.empty()) return false;
		ReadTeam(Kind, G, Now);
		const auto Next = std::upper_bound(Tr.Shots.begin(), Tr.Shots.end(), M.T);
		Now.Since = Next == Tr.Shots.begin() ? 1e9 : (M.T - *std::prev(Next)) * M.Life;
		Now.Till = Next == Tr.Shots.end() || *Next - M.T > Foreseen ? -1.0 : (*Next - M.T) * M.Life;
		Now.Clock = M.T * M.Life;
		Hers.Muster(Rec, Crowd, M.T, Seen);
		Crew.Step(Plan, Now, Seen, M.LifeDt, Height);
		if (Crew.Two() != Second)
		{
			if (Second > 0) Crowd.Serve(Hers.Men[static_cast<size_t>(Second)], Lies);
			Second = Crew.Two();
			if (Second > 0) Crowd.Serve(Hers.Men[static_cast<size_t>(Second)], Works);
		}
		Hers.Tell(Crowd, Crew.Works());
		return true;
	}
}
