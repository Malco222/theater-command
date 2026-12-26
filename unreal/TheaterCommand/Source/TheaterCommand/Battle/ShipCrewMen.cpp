#include "Battle/ShipCrewMen.h"

#include "Battle/LandHands.h"
#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ShipCrew
{
	using LandMen::Vec3;
	using LandMen::Work;
	using LandMen::Xform;

	namespace
	{
		constexpr float Tau = 6.28318531f;

		struct MoveRow
		{
			const char* Name;
			const char* Clip;   // the sailor files' clip under it
			float From, Long;   // seconds of the clip: where it starts; how long the move takes (0: the clip's own)
			bool bLoops;
			int Poses;
			float Pace;
		};
		const MoveRow Rows[Moves] = {
			{ "stand", "idle", 0.f, 3.47f, true, 20, 0.f },
			{ "ease", "idle", 0.f, 3.47f, true, 16, 0.f },
			{ "walk", "walk", 0.f, 1.133f, true, 14, 1.255f },
			{ "carry", "walk", 0.f, 1.133f, true, 14, 1.255f },
			{ "run", "run", 0.f, 0.8f, true, 12, 3.05f },
			{ "run_b", "run_b", 0.f, 0.733f, true, 12, 3.46f },
			{ "run_c", "run_c", 0.f, 0.8f, true, 12, 2.55f },
			{ "run_d", "run_d", 0.f, 0.767f, true, 12, 3.27f },
			{ "look", "idle", 0.f, 9.f, true, 24, 0.f },
			{ "aim", "idle", 0.f, 5.f, true, 16, 0.f },
			{ "fire", "idle", 0.f, 0.4f, true, 6, 0.f },
			{ "sit", "row", 0.f, 2.4f, true, 16, 0.f },
			{ "load", "idle", 0.f, 3.2f, true, 24, 0.f },
			{ "reach", "idle", 0.f, 3.2f, true, 24, 0.f },
			{ "drum", "idle", 0.f, 5.f, true, 24, 0.f },
			{ "pass", "idle", 0.f, 2.6f, true, 20, 0.f },
			{ "point", "idle", 0.f, 7.f, true, 20, 0.f },
			{ "rail", "idle", 0.f, 5.f, true, 16, 0.f },
			{ "duck", "cower", 0.f, 2.8f, true, 20, 0.f },
			{ "hose", "idle", 0.f, 2.f, true, 10, 0.f },
			{ "hold", "idle", 0.f, 2.4f, true, 10, 0.f },
			{ "drag", "run_c", 0.f, 0.8f, true, 12, 2.55f },
			{ "beckon", "idle", 0.f, 1.2f, true, 12, 0.f },
			{ "climb", "climb_net", 0.f, 1.6f, true, 14, 0.f },
			{ "slide", "fall_loop", 0.f, 0.8f, true, 8, 0.f },
			{ "fall_back", "die_back", 0.f, 1.97f, false, 14, 0.f },
			{ "fall_ahead", "die_forward", 0.f, 1.3f, false, 12, 0.f },
			{ "drop", "fall_loop", 0.f, 0.8f, true, 8, 0.f },
			{ "plunge", "enter_water", 0.f, 1.467f, false, 14, 0.f },
			{ "swim", "swim_breast", 0.f, 1.4f, true, 14, 0.8f },
			{ "tread", "tread", 0.f, 2.f, true, 12, 0.f },
			{ "sidle", "idle", 0.f, 1.f, true, 16, 0.f },
			{ "sidle_low", "idle", 0.f, 1.f, true, 16, 0.f },
			{ "sit_deck", "sit_raft", 0.f, 6.f, true, 16, 0.f },
			{ "rise", "idle", 0.f, 1.f, false, 12, 0.f },
			{ "don", "idle", 0.f, 1.8f, false, 18, 0.f },
			{ "mount", "idle", 0.f, 1.f, true, 16, 0.f },
			{ "descend", "idle", 0.f, 1.f, true, 16, 0.f },
			{ "vault", "idle", 0.f, 1.50f, false, 30, 0.f },
			{ "mantle", "idle", 0.f, 1.10f, false, 18, 0.f },
			{ "hop", "idle", 0.f, 0.75f, false, 12, 0.f },
			{ "rungs", "idle", 0.f, 0.48f, true, 16, 0.f },
			{ "crest", "idle", 0.f, 1.15f, false, 24, 0.f },
			{ "board", "idle", 0.f, 1.45f, false, 28, 0.f },
			{ "slip", "sit_raft", 0.f, 1.3f, true, 12, 0.f },
			{ "hunch", "idle", 0.f, 2.8f, true, 12, 0.f },
		};
		const MoveRow& RowOf(Move What) { return Rows[static_cast<size_t>(What)]; }

		/** What a man's poses take the wall and the ledge to be that he goes over (every ship's is a little higher or lower): so far
		 * from where he leaves the deck to where he comes down on it, and so high. */
		constexpr float WallWide = 0.60f, WallHigh = 1.05f;
		/** On a wall's rim (Vault): so far under it his soles would hang if he stood up straight, his seat on it. */
		constexpr double SeatUnder = 0.74;

		float Ease(float X) { X = std::clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
		float Mix(float A, float B, float W) { return A + (B - A) * W; }
		Vec3 Mix(const Vec3& A, const Vec3& B, float W) { return { Mix(A.X, B.X, W), Mix(A.Y, B.Y, W), Mix(A.Z, B.Z, W) }; }

		/** What a man may hold, a part each. */
		enum Thing { Clip, Drum, Glasses, Nozzle, Things };

		/** A place on a path of places, each reached at its share of the move. */
		struct Stop
		{
			float When;
			Vec3 At;
		};
		Vec3 Along(const Stop* Stops, int Many, float U)
		{
			for (int K = 0; K + 1 < Many; ++K)
			{
				if (U <= Stops[K + 1].When) return Mix(Stops[K].At, Stops[K + 1].At, Ease((U - Stops[K].When) / std::max(1e-4f, Stops[K + 1].When - Stops[K].When)));
			}
			return Stops[Many - 1].At;
		}

		// ---- On a ladder: places from its head, x ahead of its rungs' line, z over where he steps off, y (Out) to a limb's own side.

		/** So far under its head he is at share U of a round of Rungs. */
		float UnderAt(float U) { return static_cast<float>(CrestRise + 2.0 * RungRise * (1.0 - U)); }
		/** Where he is himself, U of the time through leaving it: x and z. */
		Vec3 RootAt(Move What, float U)
		{
			if (What == Move::Rungs) return { static_cast<float>(-RungOff), 0.f, -UnderAt(U) };
			const double Rise = What == Move::Crest ? CrestRise : BoardRise, Run = What == Move::Crest ? CrestRun : static_cast<double>(WallWide);
			return { static_cast<float>(Run * AcrossAt(What, U) - RungOff), 0.f, static_cast<float>(HighAt(What, U, Rise, What == Move::Crest ? 0.0 : static_cast<double>(WallHigh)) - Rise) };
		}
		/** A foot or a hand that takes every other rung or as much of the bar, one of its holds at First: how high it is with him so far
		 * Under the head. It lets go once the hold is only Least over his soles; Air: how far it has come from there to the next. */
		float HoldAt(float Under, float First, float Least, float& Air)
		{
			constexpr float Two = static_cast<float>(2.0 * RungRise), Goes = 0.21f;
			const float Hold = First - Two * std::floor((First + Under - Least + Goes) / Two);
			Air = std::clamp((Least - Hold - Under) / Goes, 0.f, 1.f);
			return Hold + Two * Ease(Air);
		}
		/** The ankle of a foot on a rung: so far before the rungs' line. */
		constexpr float Ankled = -0.11f;
		Vec3 FootOnLadder(Move What, int Side, float U)
		{
			if (What == Move::Rungs)
			{
				float Air = 0.f;
				const float Z = HoldAt(UnderAt(U), Side ? -0.60f : -0.30f, 0.02f, Air);
				return { Ankled - 0.07f * std::sin(0.5f * Tau * Air), 0.f, Z };
			}
			// (onto the deck: from the rungs over its edge, the right foot first)
			static const Stop Crests[2][6] = {
				{ { 0.f, { -0.13f, 0.f, -0.883f } }, { 0.11f, { Ankled, 0.f, -0.30f } }, { 0.46f, { Ankled, 0.f, -0.30f } }, { 0.60f, { -0.19f, 0.f, -0.02f } }, { 0.74f, { 0.03f, 0.f, 0.09f } }, { 1.f, { 0.47f, 0.f, 0.02f } } },
				{ { 0.f, { Ankled, 0.f, -0.60f } }, { 0.20f, { Ankled, 0.f, -0.60f } }, { 0.34f, { -0.17f, 0.f, -0.12f } }, { 0.42f, { 0.02f, 0.f, 0.08f } }, { 0.50f, { 0.20f, 0.f, 0.f } }, { 1.f, { 0.20f, 0.f, 0.f } } },
			};
			// (over the rim: two more steps up, then one leg over it and the other)
			static const Stop Boards[2][10] = {
				{ { 0.f, { -0.178f, 0.f, -1.136f } }, { 0.05f, { Ankled, 0.f, -0.90f } }, { 0.22f, { Ankled, 0.f, -0.90f } }, { 0.35f, { Ankled, 0.f, -0.30f } }, { 0.60f, { Ankled, 0.f, -0.30f } }, { 0.70f, { -0.06f, 0.18f, -0.02f } }, { 0.76f, { 0.10f, 0.28f, 0.08f } }, { 0.86f, { 0.28f, 0.14f, -0.50f } }, { 0.98f, { 0.24f, 0.f, -WallHigh } }, { 1.f, { 0.24f, 0.f, -WallHigh } } },
				{ { 0.f, { Ankled, 0.f, -1.20f } }, { 0.11f, { Ankled, 0.f, -1.20f } }, { 0.24f, { Ankled, 0.f, -0.60f } }, { 0.40f, { Ankled, 0.f, -0.60f } }, { 0.50f, { -0.10f, 0.16f, -0.12f } }, { 0.57f, { 0.10f, 0.28f, 0.08f } }, { 0.67f, { 0.34f, 0.14f, -0.35f } }, { 0.90f, { 0.40f, 0.f, -WallHigh } }, { 1.f, { 0.40f, 0.f, -WallHigh } }, { 1.f, { 0.40f, 0.f, -WallHigh } } },
			};
			return What == Move::Crest ? Along(Crests[Side], 6, U) : Along(Boards[Side], 10, U);
		}
		/** The same of a fist, and OutOver: from 0, his palm at a bar from its side, to 1, on the top rung from above. */
		Vec3 FistOnLadder(Move What, int Side, float U, float& OutOver)
		{
			OutOver = 0.f;
			if (What == Move::Rungs)
			{
				float Air = 0.f;
				const float Z = HoldAt(UnderAt(U), Side ? 0.24f : 0.54f, 1.05f, Air);
				return { -0.05f * std::sin(0.5f * Tau * Air), 0.215f, Z };
			}
			static const Stop Crests[2][4] = {
				{ { 0.f, { 0.f, 0.225f, 0.54f } }, { 0.34f, { 0.f, 0.245f, 0.54f } }, { 0.50f, { 0.f, 0.25f, 0.86f } }, { 1.f, { 0.f, 0.25f, 0.86f } } },
				{ { 0.f, { 0.f, 0.225f, 0.24f } }, { 0.07f, { 0.f, 0.235f, 0.24f } }, { 0.24f, { 0.f, 0.25f, 0.84f } }, { 1.f, { 0.f, 0.25f, 0.84f } } },
			};
			static const Stop Boards[2][4] = {
				{ { 0.f, { 0.f, 0.215f, -0.06f } }, { 0.12f, { 0.f, 0.215f, -0.06f } }, { 0.24f, { 0.f, 0.15f, 0.02f } }, { 1.f, { 0.f, 0.15f, 0.02f } } },
				{ { 0.f, { 0.f, 0.215f, -0.355f } }, { 0.12f, { 0.f, 0.15f, 0.02f } }, { 1.f, { 0.f, 0.15f, 0.02f } }, { 1.f, { 0.f, 0.15f, 0.02f } } },
			};
			if (What == Move::Crest) return Along(Crests[Side], 4, U);
			OutOver = Side ? Ease(U / 0.12f) : Ease((U - 0.12f) / 0.12f);
			return Along(Boards[Side], 4, U);
		}

		/** What his hands and his eyes do at share U of a move; what they hold (Shown) and how it lies (its nose's way). */
		struct Doing
		{
			Work Do;
			bool Shown[Things] = {};
			Vec3 Nose { 1.f, 0.f, 0.f };
			float Lift = 0.f;    // his root over his soles
			bool bHands = false;
		};
		void Both(Doing& D, const Vec3& Mid, float Apart, const Vec3& PalmL, const Vec3& PalmR)
		{
			D.bHands = true;
			D.Do.Left = { { Mid.X, Mid.Y - Apart, Mid.Z }, PalmL, 1.f, Work::Body };
			D.Do.Right = { { Mid.X, Mid.Y + Apart, Mid.Z }, PalmR, 1.f, Work::Body };
		}
		Doing DoingAt(Move What, float U)
		{
			Doing D;
			const float Round = U * Tau;
			auto LookAt = [&D](float Bearing, float Up)
			{
				D.bHands = true;
				D.Do.Look = { 20.f * std::cos(Bearing), 20.f * std::sin(Bearing), 1.65f + 20.f * std::tan(Up) };
				D.Do.LookW = 1.f;
			};
			switch (What)
			{
			case Move::Ease:
				Both(D, { -0.19f, 0.f, 0.97f }, 0.045f, { -1.f, 0.f, 0.f }, { -1.f, 0.f, 0.f });
				LookAt(0.35f * std::sin(Round), 0.02f);
				break;
			case Move::Carry:
				Both(D, { 0.35f, 0.f, 1.10f }, 0.13f, { 0.f, 0.f, 1.f }, { 0.f, 0.f, 1.f });
				D.Shown[Clip] = true;
				D.Nose = { 0.f, 1.f, 0.f };
				break;
			case Move::Look:
				D.bHands = true;
				D.Do.Left = { { 0.165f, -0.06f, 0.035f }, { 0.f, 1.f, 0.f }, 1.f, Work::Helmet };
				D.Do.Right = { { 0.165f, 0.06f, 0.035f }, { 0.f, -1.f, 0.f }, 1.f, Work::Helmet };
				D.Shown[Glasses] = true;
				LookAt(0.62f * std::sin(Round), 0.03f + 0.03f * std::sin(2.f * Round));
				break;
			case Move::Aim:
			case Move::Fire:
			{
				const float Kick = What == Move::Fire ? 0.018f * std::sin(Round * 2.f) : 0.f;
				const float Sway = What == Move::Aim ? 0.05f * std::sin(Round) : 0.f;
				Both(D, { 0.43f + Kick, Sway, 1.27f + 0.5f * Kick }, 0.17f, { 0.f, 1.f, 0.f }, { 0.f, -1.f, 0.f });
				D.Do.Bow = 0.16f + Kick;
				LookAt(Sway * 1.5f, 0.12f);
				break;
			}
			case Move::Sidle:
			case Move::SidleLow:
				// (as Aim's; under a gun that points up her grips are lower and nearer the deck, and so is he)
				Both(D, { What == Move::Sidle ? 0.43f : 0.45f, 0.f, What == Move::Sidle ? 1.24f : 0.95f }, 0.17f, { 0.f, 1.f, 0.f }, { 0.f, -1.f, 0.f });
				D.Do.Bow = What == Move::Sidle ? 0.16f : 0.f;
				LookAt(0.f, What == Move::Sidle ? 0.12f : 0.80f);
				break;
			case Move::Sit:
				// (his feet on the footrest under the seat: the clip's thwart is 0.35 m over its boards)
				D.Lift = 0.35f;
				D.bHands = true;
				D.Do.Left = { { 0.43f + 0.07f * std::cos(Round), -0.17f, 0.52f + 0.07f * std::sin(Round) }, { 0.f, 1.f, 0.f }, 1.f, Work::Body };
				D.Do.Right = { { 0.43f - 0.07f * std::cos(Round), 0.17f, 0.52f - 0.07f * std::sin(Round) }, { 0.f, -1.f, 0.f }, 1.f, Work::Body };
				LookAt(0.f, 0.15f);
				break;
			case Move::Load:
			case Move::Reach:
			{
				const float High = What == Move::Load ? 1.38f : 1.93f, Out = What == Move::Load ? 0.52f : 0.36f;
				const Stop Path[] = { { 0.f, { 0.29f, 0.f, 1.16f } }, { 0.36f, { 0.29f, 0.f, 1.18f } }, { 0.50f, { Out, 0.f, High } }, { 0.58f, { Out, 0.f, High - 0.06f } }, { 0.76f, { 0.24f, 0.36f, 0.98f } },
					{ 0.84f, { 0.24f, 0.36f, 0.98f } }, { 1.f, { 0.29f, 0.f, 1.16f } } };
				Both(D, Along(Path, 7, U), 0.12f, { 0.f, 1.f, 0.f }, { 0.f, -1.f, 0.f });
				D.Shown[Clip] = U < 0.55f || U > 0.80f;
				D.Nose = { 0.94f, 0.f, 0.34f };
				LookAt(U > 0.62f && U < 0.9f ? 0.5f : 0.f, U > 0.36f && U < 0.62f ? (What == Move::Load ? 0.f : 0.35f) : -0.1f);
				break;
			}
			case Move::Drum:
			{
				const Stop Path[] = { { 0.f, { 0.28f, 0.f, 1.12f } }, { 0.30f, { 0.28f, 0.f, 1.14f } }, { 0.46f, { 0.46f, 0.f, 1.58f } }, { 0.56f, { 0.46f, 0.f, 1.54f } }, { 0.74f, { 0.26f, -0.32f, 0.92f } },
					{ 0.84f, { 0.26f, -0.32f, 0.92f } }, { 1.f, { 0.28f, 0.f, 1.12f } } };
				Both(D, Along(Path, 7, U), 0.17f, { 0.f, 1.f, 0.f }, { 0.f, -1.f, 0.f });
				D.Shown[Drum] = U < 0.54f || U > 0.80f;
				D.Nose = { 0.f, 0.f, 1.f };
				break;
			}
			case Move::Pass:
			{
				const Stop Path[] = { { 0.f, { 0.30f, -0.40f, 0.96f } }, { 0.12f, { 0.30f, -0.40f, 0.98f } }, { 0.50f, { 0.30f, 0.42f, 1.12f } }, { 0.60f, { 0.30f, 0.42f, 1.12f } }, { 1.f, { 0.30f, -0.40f, 0.96f } } };
				Both(D, Along(Path, 5, U), 0.10f, { 0.f, 1.f, 0.f }, { 0.f, -1.f, 0.f });
				D.Do.Bow = 0.10f;
				D.Shown[Clip] = U > 0.06f && U < 0.55f;
				D.Nose = { 0.8f, 0.f, 0.6f };
				LookAt(U < 0.5f ? -0.5f + 2.f * U : 0.5f - 2.f * (U - 0.5f), -0.25f);
				break;
			}
			case Move::Point:
			{
				const float W = Ease(U / 0.1f) * (1.f - Ease((U - 0.62f) / 0.12f));
				const float Swing = 0.16f * std::sin(Round);
				D.bHands = true;
				D.Do.Left = { { 0.03f, -0.10f, 0.03f }, { 0.f, 1.f, 0.f }, 1.f, Work::Helmet };
				D.Do.Right = { { 0.60f * std::cos(Swing + 0.25f), 0.12f + 0.60f * std::sin(Swing + 0.25f), 1.46f }, { 0.f, -1.f, 0.f }, W, Work::Body };
				LookAt(Swing + 0.2f, 0.04f);
				break;
			}
			case Move::Rail:
				Both(D, { 0.40f, 0.f, 1.07f }, 0.25f, { 0.f, 0.f, -1.f }, { 0.f, 0.f, -1.f });
				D.Do.Bow = 0.16f + 0.05f * std::sin(Round);
				LookAt(0.55f * std::sin(Round), -0.28f + 0.2f * std::sin(2.f * Round));
				break;
			case Move::Duck:
			case Move::Hunch:
			{
				// (his arms over his head and his face to the deck, and once a round he looks out from under them)
				const float Peeps = Ease((U - 0.50f) / 0.10f) * (1.f - Ease((U - 0.72f) / 0.10f));
				D.bHands = true;
				D.Do.Left = { { -0.03f, -0.080f, 0.185f - 0.015f * Peeps }, { 0.f, 0.35f, -1.f }, 1.f, Work::Helmet };
				D.Do.Right = { { 0.05f - 0.02f * Peeps, 0.090f, 0.175f - 0.015f * Peeps }, { 0.f, -0.35f, -1.f }, 1.f, Work::Helmet };
				const bool bDown = What == Move::Duck;
				D.Do.Bow = bDown ? 0.62f - 0.10f * Peeps : 0.24f - 0.08f * Peeps;
				LookAt(0.3f * Peeps, bDown ? -0.75f + 0.65f * Peeps : -0.60f + 0.50f * Peeps);
				break;
			}
			case Move::Hose:
				D.bHands = true;
				// (his hands along one line, as the water leaves it: ShipCrewCore.h, NozzleAhead)
				D.Do.Left = { { 0.26f, 0.05f, 1.06f + 0.005f * std::sin(Round) }, { 0.f, 1.f, 0.3f }, 1.f, Work::Body };
				D.Do.Right = { { 0.52f, 0.09f, 1.13f + 0.01f * std::sin(Round) }, { 0.f, -1.f, 0.3f }, 1.f, Work::Body };
				D.Do.Bow = 0.24f;
				D.Shown[Nozzle] = true;
				LookAt(0.f, 0.05f);
				break;
			case Move::Hold:
				D.bHands = true;
				D.Do.Left = { { 0.24f, 0.08f, 0.97f }, { 0.f, 1.f, 0.f }, 1.f, Work::Body };
				D.Do.Right = { { 0.48f, 0.12f, 1.00f + 0.02f * std::sin(Round) }, { 0.f, -1.f, 0.f }, 1.f, Work::Body };
				D.Do.Bow = 0.20f;
				LookAt(0.1f * std::sin(Round), 0.f);
				break;
			case Move::Drag:
				D.bHands = true;
				D.Do.Right = { { 0.25f, 0.16f, 1.41f }, { 0.f, 0.f, 1.f }, 1.f, Work::Body };
				D.Do.Bow = 0.16f;
				break;
			case Move::Beckon:
				D.bHands = true;
				D.Do.Right = { { 0.16f + 0.26f * std::cos(Round), 0.30f + 0.10f * std::sin(Round), 1.93f - 0.10f * std::cos(Round) }, { 1.f, 0.f, 0.f }, 1.f, Work::Body };
				D.Do.Left = { { 0.10f, -0.34f, 0.92f }, { 0.f, 1.f, 0.f }, 1.f, Work::Body };
				LookAt(-0.6f, 0.f);
				break;
			case Move::Don:
			{
				// (up from before his chest with it, onto his head, a tug at the rim; then the strap under his chin)
				const Stop Path[] = { { 0.f, { 0.27f, 0.13f, -0.34f } }, { 0.16f, { 0.27f, 0.13f, -0.30f } }, { 0.38f, { 0.05f, 0.17f, 0.19f } }, { 0.48f, { 0.03f, 0.155f, 0.075f } }, { 0.56f, { 0.03f, 0.155f, 0.06f } },
					{ 0.68f, { 0.095f, 0.03f, -0.125f } }, { 0.88f, { 0.095f, 0.03f, -0.12f } }, { 1.f, { 0.20f, 0.12f, -0.30f } } };
				const Vec3 At = Along(Path, 8, U);
				const float W = Ease(U / 0.14f) * (1.f - Ease((U - 0.86f) / 0.14f));
				D.bHands = true;
				D.Do.Left = { { At.X, -At.Y, At.Z }, { 0.f, 1.f, 0.f }, W, Work::Helmet };
				D.Do.Right = { { At.X, At.Y, At.Z }, { 0.f, -1.f, 0.f }, W, Work::Helmet };
				D.Do.Bow = 0.10f * W;
				break;
			}
			case Move::Mount:
			case Move::Descend:
			{
				// (one hand after the other along the rails, which stand 0.3 m to each side of him and as steep as the flight)
				const bool bUp = What == Move::Mount;
				constexpr float Steep = static_cast<float>(TreadRise / TreadRun);
				auto On = [bUp, Round](float Side)
				{
					const float X = (bUp ? 0.50f : 0.20f) + 0.08f * std::sin(Round) * Side;
					return Vec3 { X, 0.29f * Side, 0.92f + (bUp ? Steep : -Steep) * X };
				};
				D.bHands = true;
				D.Do.Left = { On(-1.f), { 0.f, 0.83f, -0.55f }, 1.f, Work::Body };
				D.Do.Right = { On(1.f), { 0.f, -0.83f, -0.55f }, 1.f, Work::Body };
				D.Do.Bow = bUp ? 0.20f : 0.06f;
				LookAt(0.f, bUp ? 0.30f : -0.45f);
				break;
			}
			case Move::Vault:
			{
				// (both hands on the rim before him; once his right leg is over, that hand goes round it and holds him while the left leg
				// comes, and the left one is off it by then)
				const float X = 0.5f * WallWide - WallWide * static_cast<float>(AcrossAt(What, U)), Up = static_cast<float>(HighAt(What, U, WallHigh, WallHigh));
				// (a higher wall's rim is farther up before he is on his hands: they come down on it, never up through it)
				const float Z = WallHigh + 0.04f - Up + 0.26f * (1.f - Ease((U - 0.03f) / 0.21f)), Short = 0.16f * (1.f - Ease((U - 0.05f) / 0.09f));
				static const Stop Right[] = { { 0.f, { 0.f, 0.13f, 0.f } }, { 0.36f, { 0.f, 0.13f, 0.f } }, { 0.42f, { -0.03f, 0.33f, 0.32f } }, { 0.50f, { 0.f, 0.40f, 0.f } }, { 1.f, { 0.f, 0.40f, 0.f } } };
				const Vec3 R = Along(Right, 5, U);
				const float On = Ease(U / 0.12f);
				D.bHands = true;
				D.Do.Left = { { X - Short, -0.14f, Z }, { 0.f, 0.f, -1.f }, On * (1.f - Ease((U - 0.50f) / 0.09f)), Work::Body };
				D.Do.Right = { { X - Short + R.X, R.Y, Z + R.Z }, { 0.f, 0.f, -1.f }, On * (1.f - Ease((U - 0.70f) / 0.10f)), Work::Body };
				D.Do.Bow = 0.30f * Ease((U - 0.14f) / 0.16f) * (1.f - Ease((U - 0.72f) / 0.20f));
				LookAt(0.f, -0.35f);
				break;
			}
			case Move::Mantle:
			{
				// (his hands on the top of it till he is over: his back bends as far as they need)
				const float X = 0.40f - WallWide * static_cast<float>(AcrossAt(What, U));
				const float Z = WallHigh + 0.03f - static_cast<float>(HighAt(What, U, WallHigh, 0.f));
				const float W = Ease(U / 0.12f) * (1.f - Ease((U - 0.50f) / 0.16f));
				D.bHands = true;
				D.Do.Left = { { X, -0.24f, Z }, { 0.f, 0.f, -1.f }, W, Work::Body };
				D.Do.Right = { { X, 0.24f, Z }, { 0.f, 0.f, -1.f }, W, Work::Body };
				LookAt(0.f, -0.35f);
				break;
			}
			case Move::Rungs:
			case Move::Crest:
			case Move::Board:
			{
				// (his fists stay where they hold while he goes by them)
				const Vec3 Root = RootAt(What, U);
				const float From = What == Move::Crest ? 0.80f : 0.66f, W = What == Move::Rungs ? 1.f : 1.f - Ease((U - From) / 0.18f);
				auto On = [What, U, &Root, W](int Side)
				{
					float Over = 0.f;
					const Vec3 At = FistOnLadder(What, Side, U, Over);
					return Work::Hand { { At.X - Root.X, Side ? At.Y : -At.Y, At.Z - Root.Z }, { 0.f, Side ? Over - 1.f : 1.f - Over, -Over }, W, Work::Body };
				};
				D.bHands = true;
				D.Do.Left = On(0);
				D.Do.Right = On(1);
				D.Do.Bow = What == Move::Crest ? 0.10f + 0.12f * std::sin(0.5f * Tau * U) : 0.10f;
				LookAt(0.f, What == Move::Rungs ? 0.40f : What == Move::Crest ? 0.40f * (1.f - Ease(U / 0.6f)) : 0.40f - 0.65f * Ease(U / 0.4f));
				break;
			}
			case Move::Slide:
				D.bHands = true;
				D.Do.Left = { { 0.22f, 0.f, 1.90f }, { 0.f, 1.f, 0.f }, 1.f, Work::Body };
				D.Do.Right = { { 0.22f, 0.01f, 1.72f }, { 0.f, -1.f, 0.f }, 1.f, Work::Body };
				LookAt(0.4f, -0.6f);
				break;
			case Move::Slip:
			{
				// (his hands behind him on the steel, now the one and now the other lifted off it to steer by)
				const float L = 0.10f * std::max(0.f, std::sin(Round)), R = 0.10f * std::max(0.f, -std::sin(Round));
				D.bHands = true;
				D.Do.Left = { { -0.46f + L, -0.36f - 0.5f * L, 0.05f + L }, { 0.f, 0.f, -1.f }, 1.f, Work::Body };
				D.Do.Right = { { -0.46f + R, 0.36f + 0.5f * R, 0.05f + R }, { 0.f, 0.f, -1.f }, 1.f, Work::Body };
				D.Do.Bow = -0.75f + 0.05f * std::sin(2.f * Round);
				LookAt(0.18f * std::sin(Round), 0.15f);
				break;
			}
			default: break;
			}
			return D;
		}

		/** A move's bones at share U, and the frames of what he holds. */
		struct Posed
		{
			Xform Bones[LandMen::MaxBones];
			bool Shown[Things] = {};
			Xform Held[Things];
			float Lift = 0.f;
		};
		Xform Frame(const Vec3& At, Vec3 Ahead)
		{
			const float L = std::sqrt(Ahead.X * Ahead.X + Ahead.Y * Ahead.Y + Ahead.Z * Ahead.Z);
			Ahead = L > 1e-5f ? Vec3 { Ahead.X / L, Ahead.Y / L, Ahead.Z / L } : Vec3 { 1.f, 0.f, 0.f };
			// (right: level, across Ahead, as his own right is across his way ahead; up: the third)
			Vec3 Right { -Ahead.Y, Ahead.X, 0.f };
			const float R = std::hypot(Right.X, Right.Y);
			Right = R > 1e-3f ? Vec3 { Right.X / R, Right.Y / R, 0.f } : Vec3 { 0.f, 1.f, 0.f };
			const Vec3 Up { Ahead.Y * Right.Z - Ahead.Z * Right.Y, Ahead.Z * Right.X - Ahead.X * Right.Z, Ahead.X * Right.Y - Ahead.Y * Right.X };
			Xform F;
			const float Rows3[9] = { Ahead.X, Right.X, Up.X, Ahead.Y, Right.Y, Up.Y, Ahead.Z, Right.Z, Up.Z };
			std::memcpy(F.R, Rows3, sizeof(Rows3));
			F.T[0] = At.X;
			F.T[1] = At.Y;
			F.T[2] = At.Z;
			return F;
		}
		/** His arms carried a little out from his sides: the clips are a man's in a tunic, and his life jacket is thicker. Each arm
		 * turned about its shoulder, round the way his chest faces. */
		void ArmsOut(const LandMen::Soldier& S, Xform* Bones, float By)
		{
			const Vec3 Ahead = Bones[S.Reach.Chest].Turn({ 1.f, 0.f, 0.f });
			for (const int Side : { 0, 1 })
			{
				const int Arm = S.Reach.Arms[Side].Upper;
				const Vec3 At = Bones[Arm].Point(S.Bones[static_cast<size_t>(Arm)].Head);
				const float A = Side ? By : -By, C = std::cos(A), Sn = std::sin(A), D = 1.f - C;
				Xform Turn;
				const float About[9] = { C + Ahead.X * Ahead.X * D, Ahead.X * Ahead.Y * D - Ahead.Z * Sn, Ahead.X * Ahead.Z * D + Ahead.Y * Sn,
					Ahead.Y * Ahead.X * D + Ahead.Z * Sn, C + Ahead.Y * Ahead.Y * D, Ahead.Y * Ahead.Z * D - Ahead.X * Sn,
					Ahead.Z * Ahead.X * D - Ahead.Y * Sn, Ahead.Z * Ahead.Y * D + Ahead.X * Sn, C + Ahead.Z * Ahead.Z * D };
				std::memcpy(Turn.R, About, sizeof(About));
				const Vec3 Now = Turn.Turn(At);
				Turn.T[0] = At.X - Now.X;
				Turn.T[1] = At.Y - Now.Y;
				Turn.T[2] = At.Z - Now.Z;
				// (a bone's parent stands before it in the file)
				bool bHis[LandMen::MaxBones] = {};
				for (size_t B = 0; B < S.Bones.size(); ++B)
				{
					const int Up = S.Bones[B].Parent;
					bHis[B] = static_cast<int>(B) == Arm || (Up >= 0 && bHis[Up]);
					if (bHis[B]) Bones[B] = LandMen::Compose(Turn, Bones[B]);
				}
			}
		}
		/** A turn about the place At that brings the way From onto the way To, both of length 1. */
		Xform Swing(const Vec3& At, const Vec3& From, const Vec3& To)
		{
			const Vec3 X { From.Y * To.Z - From.Z * To.Y, From.Z * To.X - From.X * To.Z, From.X * To.Y - From.Y * To.X };
			const float C = From.X * To.X + From.Y * To.Y + From.Z * To.Z, K = 1.f / std::max(1e-4f, 1.f + C);
			Xform F;
			const float About[9] = { C + X.X * X.X * K, X.X * X.Y * K - X.Z, X.X * X.Z * K + X.Y, X.Y * X.X * K + X.Z, C + X.Y * X.Y * K, X.Y * X.Z * K - X.X, X.Z * X.X * K - X.Y, X.Z * X.Y * K + X.X, C + X.Z * X.Z * K };
			std::memcpy(F.R, About, sizeof(About));
			const Vec3 Now = F.Turn(At);
			F.T[0] = At.X - Now.X;
			F.T[1] = At.Y - Now.Y;
			F.T[2] = At.Z - Now.Z;
			return F;
		}
		float Far(const Vec3& A, const Vec3& B) { return std::sqrt((A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y) + (A.Z - B.Z) * (A.Z - B.Z)); }
		Vec3 Way(const Vec3& A, const Vec3& B)
		{
			const float L = std::max(1e-5f, Far(A, B));
			return { (B.X - A.X) / L, (B.Y - A.Y) / L, (B.Z - A.Z) / L };
		}
		/** His legs and what hangs on them. */
		struct Leg
		{
			int Thigh, Shin, Foot;
			Leg(const LandMen::Soldier& S, int Side) : Thigh(S.BoneIndex(Side ? "thigh_r" : "thigh_l")), Shin(S.BoneIndex(Side ? "calf_r" : "calf_l")), Foot(S.BoneIndex(Side ? "foot_r" : "foot_l")) {}
			bool Whole() const { return Thigh >= 0 && Shin >= 0 && Foot >= 0; }
		};
		/** One leg from a hip Down lower than it stands to an ankle at To (where it was is Ankle), the knee out the way Bend (what of it
		 * is square to the line of the leg), the foot flat, or turned with his shin by the share Follows. */
		void ReachesBy(const LandMen::Soldier& S, Xform* Bones, int Side, const Vec3& To, float Down, Vec3 Bend, float Follows = 0.f)
		{
			const Leg Of(S, Side);
			auto At = [&S, Bones](int Bone) { return Bones[Bone].Point(S.Bones[static_cast<size_t>(Bone)].Head); };
			Vec3 Hip = At(Of.Thigh);
			const Vec3 Knee = At(Of.Shin), Ankle = At(Of.Foot);
			const float Upper = Far(Hip, Knee), Lower = Far(Knee, Ankle);
			Hip.Z -= Down;
			const float Reach = std::min(Far(Hip, To), 0.999f * (Upper + Lower));
			const Vec3 Line = Way(Hip, To);
			const float Along = (Upper * Upper - Lower * Lower + Reach * Reach) / (2.f * Reach), Out = std::sqrt(std::max(0.f, Upper * Upper - Along * Along));
			const float On = Bend.X * Line.X + Bend.Y * Line.Y + Bend.Z * Line.Z;
			Bend = Way({ 0.f, 0.f, 0.f }, { Bend.X - Line.X * On, Bend.Y - Line.Y * On, Bend.Z - Line.Z * On });
			const Vec3 Bent { Hip.X + Line.X * Along + Bend.X * Out, Hip.Y + Line.Y * Along + Bend.Y * Out, Hip.Z + Line.Z * Along + Bend.Z * Out };
			const Vec3 Heel { Hip.X + Line.X * Reach, Hip.Y + Line.Y * Reach, Hip.Z + Line.Z * Reach };
			auto Lay = [](Xform& Bone, const Xform& Turn, const Vec3& By)
			{
				Bone = LandMen::Compose(Turn, Bone);
				Bone.T[0] += By.X;
				Bone.T[1] += By.Y;
				Bone.T[2] += By.Z;
			};
			const Vec3 Was { Hip.X, Hip.Y, Hip.Z + Down };
			Lay(Bones[Of.Thigh], Swing(Was, Way(Was, Knee), Way(Hip, Bent)), { 0.f, 0.f, -Down });
			Lay(Bones[Of.Shin], Swing(Knee, Way(Knee, Ankle), Way(Bent, Heel)), { Bent.X - Knee.X, Bent.Y - Knee.Y, Bent.Z - Knee.Z });
			// (his foot, and whatever hangs on it)
			const Vec3 Was2 = Way(Knee, Ankle), Is = Way(Bent, Heel);
			const Xform Foot = Follows > 0.f ? Swing(Ankle, Was2, Way({ 0.f, 0.f, 0.f }, Mix(Was2, Is, Follows))) : Xform();
			bool bHis[LandMen::MaxBones] = {};
			for (size_t B = static_cast<size_t>(Of.Foot); B < S.Bones.size(); ++B)
			{
				const int Up = S.Bones[B].Parent;
				bHis[B] = static_cast<int>(B) == Of.Foot || (Up >= 0 && bHis[Up]);
				if (bHis[B]) Lay(Bones[B], Foot, { Heel.X - Ankle.X, Heel.Y - Ankle.Y, Heel.Z - Ankle.Z });
			}
		}
		/** The same, his knee out over his toes: ahead and a little to its own side (Splay: and so much farther out to it). */
		void Reaches(const LandMen::Soldier& S, Xform* Bones, int Side, const Vec3& To, float Down, float Splay = 0.f)
		{
			ReachesBy(S, Bones, Side, To, Down, { 1.f, Side ? 0.25f + Splay : -0.25f - Splay, 0.f });
		}
		/** The rest of him comes down with his hips. */
		void Sinks(const LandMen::Soldier& S, Xform* Bones, float Down)
		{
			const int Left = Leg(S, 0).Thigh, Right = Leg(S, 1).Thigh;
			bool bLegs[LandMen::MaxBones] = {};
			for (size_t B = 0; B < S.Bones.size(); ++B)
			{
				const int Up = S.Bones[B].Parent;
				bLegs[B] = static_cast<int>(B) == Left || static_cast<int>(B) == Right || (Up >= 0 && bLegs[Up]);
				if (!bLegs[B]) Bones[B].T[2] -= Down;
			}
		}
		/** A step to his right, U of the way through it: his hips Down lower than he stands, his feet Wide farther apart, first the
		 * right one out, then the left one after it, while he goes on at an even pace. */
		void Sidles(const LandMen::Soldier& S, Xform* Bones, float U, float Down, float Wide)
		{
			constexpr float Step = static_cast<float>(SidleStep), Lifts = 0.07f;
			if (!Leg(S, 0).Whole() || !Leg(S, 1).Whole()) return;
			for (const int Side : { 0, 1 })
			{
				const int Foot = Leg(S, Side).Foot;
				const Vec3 Ankle = Bones[Foot].Point(S.Bones[static_cast<size_t>(Foot)].Head);
				// (the share of the step this foot has been in the air, and where it is beside where it stands)
				const float Air = std::clamp(Side ? U * 2.f : U * 2.f - 1.f, 0.f, 1.f);
				Reaches(S, Bones, Side, { Ankle.X, Ankle.Y + (Side ? Wide : -Wide) + Step * (Ease(Air) - U), Ankle.Z + Lifts * std::sin(0.5f * Tau * Air) }, Down);
			}
			Sinks(S, Bones, Down);
		}
		/** Down on bent knees, one foot a little before the other, his hips so far back over his heels; he gives a little all the
		 * while. */
		void Crouches(const LandMen::Soldier& S, Xform* Bones, float U, float Low, float Back)
		{
			if (!Leg(S, 0).Whole() || !Leg(S, 1).Whole()) return;
			const float Down = Low + 0.015f * std::sin(2.f * Tau * U), Apart = 0.085f * Low / 0.36f + 0.025f;
			for (const int Side : { 0, 1 })
			{
				const int Foot = Leg(S, Side).Foot;
				const Vec3 Ankle = Bones[Foot].Point(S.Bones[static_cast<size_t>(Foot)].Head);
				// (the leg is laid from hips that have gone back already: its ankle so much farther ahead)
				Reaches(S, Bones, Side, { Ankle.X + Back + (Side ? -Apart + 0.01f : Apart + 0.01f), Ankle.Y + (Side ? 0.03f : -0.03f), Ankle.Z }, Down, -0.10f);
			}
			Sinks(S, Bones, Down);
			for (size_t B = 0; B < S.Bones.size(); ++B) Bones[B].T[0] -= Back;
		}
		/** On his seat down a ship's side: his legs lie out along her plates before him, first the one knee and then the other coming up as
		 * he feels for a hold with his heels. (His seat clip has him on a raft's tube, his shins hanging down from it: on her side
		 * he sat on a chair that was not there.) */
		void Slips(const LandMen::Soldier& S, Xform* Bones, float U)
		{
			if (!Leg(S, 0).Whole() || !Leg(S, 1).Whole()) return;
			for (const int Side : { 0, 1 })
			{
				const int Thigh = Leg(S, Side).Thigh;
				const Vec3 Hip = Bones[Thigh].Point(S.Bones[static_cast<size_t>(Thigh)].Head);
				const float Drawn = std::max(0.f, std::sin(Tau * U + (Side ? 0.5f * Tau : 0.f) + 0.6f)), Out = Side ? 1.f : -1.f;
				ReachesBy(S, Bones, Side, { Hip.X + 0.80f - 0.27f * Drawn, Hip.Y + Out * (0.10f + 0.05f * Drawn), 0.09f }, 0.f, { 0.25f, 0.30f * Out, 1.f }, 0.9f);
			}
		}
		/** Two treads of a flight, U of the way over them, his root on the line of the treads: each foot stands on every other one, from
		 * a little before he comes over it to a little after. */
		void Treads(const LandMen::Soldier& S, Xform* Bones, float U, bool bUp)
		{
			constexpr float Rise = static_cast<float>(TreadRise), Run = static_cast<float>(TreadRun);
			// (in treads: how far ahead of him a foot comes down, and how long it stands)
			const float Ahead = bUp ? 0.75f : 0.50f, Stands = 1.30f, Down = bUp ? 0.13f : 0.16f;
			if (!Leg(S, 0).Whole() || !Leg(S, 1).Whole()) return;
			for (const int Side : { 0, 1 })
			{
				const int Foot = Leg(S, Side).Foot;
				const Vec3 Ankle = Bones[Foot].Point(S.Bones[static_cast<size_t>(Foot)].Head);
				float Since = 2.f * U + Ahead + static_cast<float>(Side);
				Since -= 2.f * std::floor(0.5f * Since);
				const float Air = std::clamp((Since - Stands) / (2.f - Stands), 0.f, 1.f);
				// (up: first off the tread, then over the next; down: out over it, then down)
				const float Out = 2.f * Ease(bUp ? (Air - 0.12f) / 0.88f : Air / 0.80f), Over = 2.f * Ease(bUp ? Air / 0.80f : (Air - 0.15f) / 0.85f);
				const float X = Ahead - Since + Out, Z = Ahead - Since + Over;
				Reaches(S, Bones, Side, { Ankle.X + X * Run - 0.05f, 0.75f * Ankle.Y, Ankle.Z + (bUp ? Z : -Z) * Rise + 0.05f * std::sin(0.5f * Tau * Air) }, Down);
			}
			Sinks(S, Bones, Down);
		}
		/** Up onto a ledge or down off one, U of the time through it. Where his feet are, first the right one: x ahead of
		 * where he began, z over it. */
		void Clambers(const LandMen::Soldier& S, Xform* Bones, Move What, float U)
		{
			if (!Leg(S, 0).Whole() || !Leg(S, 1).Whole()) return;
			constexpr float Top = WallHigh + 0.07f, End = WallWide;
			static const Stop OntoLedge[2][8] = {
				{ { 0.f, { 0.f, 0.f, 0.f } }, { 0.24f, { 0.f, 0.f, 0.f } }, { 0.44f, { -0.02f, 0.02f, 0.36f } }, { 0.60f, { 0.08f, 0.10f, 0.86f } }, { 0.74f, { 0.42f, 0.08f, Top + 0.02f } }, { 0.88f, { End + 0.10f, 0.f, WallHigh } }, { 0.94f, { End + 0.10f, 0.f, WallHigh } }, { 1.f, { End + 0.08f, 0.f, WallHigh } } },
				{ { 0.f, { 0.f, 0.f, 0.f } }, { 0.10f, { 0.f, 0.f, 0.f } }, { 0.25f, { 0.05f, 0.14f, 0.64f } }, { 0.37f, { 0.34f, 0.26f, Top + 0.02f } }, { 0.44f, { 0.38f, 0.22f, WallHigh } }, { 0.62f, { 0.38f, 0.16f, WallHigh } }, { 0.90f, { 0.40f, 0.02f, WallHigh } }, { 1.f, { End - 0.08f, 0.f, WallHigh } } },
			};
			static const Stop OffLedge[2][5] = {
				{ { 0.f, { 0.f, 0.f, 0.f } }, { 0.30f, { -0.12f, 0.02f, 0.05f } }, { 0.50f, { -0.12f, 0.03f, 0.16f } }, { 0.72f, { -0.06f, 0.02f, 0.f } }, { 1.f, { -0.03f, 0.f, 0.f } } },
				{ { 0.f, { 0.f, 0.f, 0.f } }, { 0.22f, { 0.16f, 0.02f, 0.06f } }, { 0.50f, { 0.12f, 0.03f, 0.05f } }, { 0.70f, { 0.08f, 0.02f, 0.f } }, { 1.f, { 0.04f, 0.f, 0.f } } },
			};
			// (his knees give as he leaves the deck and as he comes down on it)
			static const Stop Gives[] = { { 0.f, { 0.f, 0.f, 0.f } }, { 0.08f, { 0.f, 0.f, 0.10f } }, { 0.22f, { 0.f, 0.f, 0.02f } }, { 0.70f, { 0.f, 0.f, 0.06f } }, { 0.84f, { 0.f, 0.f, 0.20f } }, { 1.f, { 0.f, 0.f, 0.02f } } };
			const float Down = Along(Gives, 6, U).Z;
			const bool bOff = What == Move::Hop;
			const float X = bOff ? 0.f : WallWide * static_cast<float>(AcrossAt(What, U));
			const float Z = bOff ? 0.f : static_cast<float>(HighAt(What, U, WallHigh, 0.f));
			for (const int Side : { 0, 1 })
			{
				const int Foot = Leg(S, Side).Foot;
				const Vec3 Ankle = Bones[Foot].Point(S.Bones[static_cast<size_t>(Foot)].Head);
				const Vec3 At = bOff ? Along(OffLedge[Side], 5, U) : Along(OntoLedge[Side], 8, U);
				Reaches(S, Bones, Side, { Ankle.X + At.X - X, Ankle.Y + (Side ? At.Y : -At.Y), Ankle.Z + At.Z - Z }, Down, 4.f * At.Y);
			}
			Sinks(S, Bones, Down);
		}
		/** Over a wall, U of the time through it: up onto his hands, one leg over with the knee out to its side, a moment on the rim with
		 * the one leg in and the other out, then the other leg over beside him, and only then down behind it. No limb goes through the
		 * wall: a foot passes its line over the rim, and his seat stays as high till the second one is in. */
		void Vaults(const LandMen::Soldier& S, Xform* Bones, float U)
		{
			if (!Leg(S, 0).Whole() || !Leg(S, 1).Whole()) return;
			// (an ankle: x behind the wall's line, y out to its own side, z over the rim; and which way his knee is out)
			struct Over
			{
				float When;
				Vec3 At, Knee;
			};
			static const Over Legs[2][11] = {
				{ { 0.f, { -0.41f, 0.20f, -0.96f }, { 1.f, 0.25f, 0.f } }, { 0.12f, { -0.41f, 0.20f, -0.96f }, { 1.f, 0.25f, 0.f } }, { 0.27f, { -0.36f, 0.22f, -0.58f }, { 0.7f, 0.5f, 0.f } }, { 0.42f, { -0.33f, 0.24f, -0.56f }, { 0.5f, 0.7f, 0.f } }, { 0.50f, { -0.40f, 0.52f, -0.20f }, { 0.1f, 1.f, 0.4f } }, { 0.57f, { -0.24f, 0.68f, 0.10f }, { 0.4f, 1.f, 0.6f } }, { 0.64f, { 0.02f, 0.68f, 0.18f }, { 1.f, 0.6f, 0.6f } }, { 0.71f, { 0.30f, 0.46f, 0.02f }, { 1.f, 0.3f, 0.4f } }, { 0.80f, { 0.34f, 0.26f, -0.55f }, { 1.f, 0.25f, 0.f } }, { 0.89f, { 0.24f, 0.21f, -0.96f }, { 1.f, 0.25f, 0.f } }, { 1.f, { 0.19f, 0.20f, -0.96f }, { 1.f, 0.25f, 0.f } } },
				{ { 0.f, { -0.41f, 0.18f, -0.96f }, { 1.f, 0.25f, 0.f } }, { 0.08f, { -0.41f, 0.18f, -0.96f }, { 1.f, 0.25f, 0.f } }, { 0.20f, { -0.42f, 0.42f, -0.50f }, { 0.1f, 1.f, 0.3f } }, { 0.27f, { -0.26f, 0.62f, 0.f }, { 0.3f, 1.f, 0.6f } }, { 0.34f, { 0.02f, 0.64f, 0.20f }, { 1.f, 0.6f, 0.6f } }, { 0.42f, { 0.30f, 0.46f, 0.04f }, { 1.f, 0.3f, 0.5f } }, { 0.52f, { 0.36f, 0.26f, -0.46f }, { 1.f, 0.25f, 0.f } }, { 0.70f, { 0.36f, 0.22f, -0.50f }, { 1.f, 0.25f, 0.f } }, { 0.88f, { 0.28f, 0.18f, -0.96f }, { 1.f, 0.25f, 0.f } }, { 1.f, { 0.25f, 0.18f, -0.96f }, { 1.f, 0.25f, 0.f } }, { 1.f, { 0.25f, 0.18f, -0.96f }, { 1.f, 0.25f, 0.f } } },
			};
			// (his knees give as he leaves the deck and as he comes down on it)
			static const Stop Gives[] = { { 0.f, { 0.f, 0.f, 0.f } }, { 0.07f, { 0.f, 0.f, 0.10f } }, { 0.18f, { 0.f, 0.f, 0.f } }, { 0.80f, { 0.f, 0.f, 0.f } }, { 0.91f, { 0.f, 0.f, 0.16f } }, { 1.f, { 0.f, 0.f, 0.02f } } };
			const float Down = Along(Gives, 6, U).Z, X = WallWide * static_cast<float>(AcrossAt(Move::Vault, U)) - 0.5f * WallWide, Z = static_cast<float>(HighAt(Move::Vault, U, WallHigh, WallHigh)) - WallHigh;
			for (const int Side : { 0, 1 })
			{
				int K = 0;
				while (K + 2 < 11 && U > Legs[Side][K + 1].When) ++K;
				const Over &A = Legs[Side][K], &B = Legs[Side][K + 1];
				const float W = Ease((U - A.When) / std::max(1e-4f, B.When - A.When));
				const Vec3 At = Mix(A.At, B.At, W), Knee = Mix(A.Knee, B.Knee, W);
				// (his toes hang as his shin swings up behind him)
				const float Hangs = Ease((At.Z + 0.80f) / 0.40f);
				ReachesBy(S, Bones, Side, { At.X - X, Side ? At.Y : -At.Y, At.Z - Z }, Down, { Knee.X, Side ? Knee.Y : -Knee.Y, Knee.Z }, 0.6f * Hangs);
			}
			Sinks(S, Bones, Down);
		}
		/** On a ladder and off its head: each foot on the rung, the deck or in the air where FootOnLadder has it. */
		void Climbs(const LandMen::Soldier& S, Xform* Bones, Move What, float U)
		{
			if (!Leg(S, 0).Whole() || !Leg(S, 1).Whole()) return;
			// (he hangs a little back from the bars, his knees out to either side of them; upright again once he is off)
			const float Hangs = What == Move::Rungs ? 1.f : 1.f - Ease((U - 0.5f) / 0.5f), Down = 0.02f + 0.05f * Hangs, Back = 0.05f * Hangs;
			const Vec3 Root = RootAt(What, U);
			Vec3 Ankles[2];
			for (const int Side : { 0, 1 }) Ankles[Side] = Bones[Leg(S, Side).Foot].Point(S.Bones[static_cast<size_t>(Leg(S, Side).Foot)].Head);
			for (size_t B = 0; B < S.Bones.size(); ++B) Bones[B].T[0] -= Back;
			for (const int Side : { 0, 1 })
			{
				const Vec3 At = FootOnLadder(What, Side, U);
				const float Wide = Mix(Ankles[Side].Y, Side ? 0.12f : -0.12f, Hangs) + (Side ? At.Y : -At.Y);
				Reaches(S, Bones, Side, { At.X - Root.X, Wide, Ankles[Side].Z + At.Z - Root.Z }, Down, 0.9f * Hangs + 4.f * At.Y);
			}
			Sinks(S, Bones, Down);
		}
		void PoseOf(const LandMen::Soldier& S, Move What, float U, Posed& Out)
		{
			const MoveRow& Row = RowOf(What);
			LandMen::Pose P;
			LandMen::RestPose(P);
			const int C = S.ClipIndex(Row.Clip);
			if (C >= 0)
			{
				const LandMen::Clip& Of = S.Clips[static_cast<size_t>(C)];
				// (a seat has one moment of the oarsman's stroke, his back upright; else the clip once through, or as often as it
				// fits nearest)
				const float Turns = Row.bLoops ? std::max(1.f, std::round(Row.Long / std::max(0.1f, Of.Long))) : 1.f;
				const bool bSteps = What == Move::Sidle || What == Move::SidleLow || What == Move::Mount || What == Move::Descend || What == Move::Vault || What == Move::Mantle || What == Move::Hop || What == Move::Rungs || What == Move::Crest || What == Move::Board;
				const float Time = What == Move::Sit ? 0.30f * Of.Long : What == Move::Fire || bSteps ? 0.f : U * Turns * Of.Long;
				LandMen::Sample(Of, Time, P);
			}
			if (const int Sits = What == Move::Rise ? S.ClipIndex(RowOf(Move::SitDeck).Clip) : -1; Sits >= 0)
			{
				LandMen::Pose Down, Up = P;
				LandMen::Sample(S.Clips[static_cast<size_t>(Sits)], 0.f, Down);
				LandMen::Blend(Down, Up, Ease(U), P);
			}
			LandMen::BoneFrames(S, P, Out.Bones);
			const bool bHangs = What != Move::Sit && What != Move::Climb && What != Move::Slide && What != Move::Plunge && What != Move::Swim && What != Move::Tread && What != Move::SitDeck && What != Move::Slip && What != Move::Rise;
			if (bHangs) ArmsOut(S, Out.Bones, What == Move::Hop ? 0.12f + 0.55f * std::sin(0.5f * Tau * U) : 0.12f);
			if (What == Move::Sidle) Sidles(S, Out.Bones, U, 0.06f, 0.f);
			else if (What == Move::SidleLow) Sidles(S, Out.Bones, U, 0.36f, 0.07f);
			else if (What == Move::Duck) Crouches(S, Out.Bones, U, 0.36f, 0.13f);
			else if (What == Move::Hunch) Crouches(S, Out.Bones, U, 0.09f, -0.06f);
			else if (What == Move::Slip) Slips(S, Out.Bones, U);
			else if (What == Move::Mount || What == Move::Descend) Treads(S, Out.Bones, U, What == Move::Mount);
			else if (What == Move::Vault) Vaults(S, Out.Bones, U);
			else if (What == Move::Mantle || What == Move::Hop) Clambers(S, Out.Bones, What, U);
			else if (What == Move::Rungs || What == Move::Crest || What == Move::Board) Climbs(S, Out.Bones, What, U);
			const Doing D = DoingAt(What, U);
			if (D.bHands) LandHands::Put(S, Out.Bones, Xform(), D.Do);
			Out.Lift = D.Lift;
			const Vec3 L = LandHands::FistOf(S, Out.Bones, 0), R = LandHands::FistOf(S, Out.Bones, 1);
			const Vec3 Mid = Mix(L, R, 0.5f);
			for (int T = 0; T < Things; ++T) Out.Shown[T] = D.Shown[T];
			Out.Held[Clip] = Frame(Mid, D.Nose);
			Out.Held[Drum] = Frame({ Mid.X, Mid.Y, Mid.Z }, { 1.f, 0.f, 0.f });
			Out.Held[Nozzle] = Frame(R, { R.X - L.X, R.Y - L.Y, R.Z - L.Z });
			const Vec3 Face = Out.Bones[S.Reach.Head].Turn({ 1.f, 0.f, 0.f });
			Out.Held[Glasses] = Frame(Mid, Face);
		}

		// ---- What he holds, in its own frame (x its nose, y right, z up).

		struct Solid
		{
			std::vector<Vec3> At, Facing;
			std::vector<uint8_t> Paint;
			std::vector<uint32_t> Triangles;

			/** A round bar of Sides sides along x from X0 to X1 at (Y, Z), wound as the sailor files' triangles are. */
			void Bar(float X0, float X1, float Y, float Z, float R0, float R1, int Sides, uint8_t Paint0, bool bEnds)
			{
				const uint32_t First = static_cast<uint32_t>(At.size());
				for (int End = 0; End < 2; ++End)
				{
					for (int K = 0; K < Sides; ++K)
					{
						const float A = Tau * static_cast<float>(K) / static_cast<float>(Sides), R = End ? R1 : R0;
						At.push_back({ End ? X1 : X0, Y + R * std::cos(A), Z + R * std::sin(A) });
						Facing.push_back({ 0.f, std::cos(A), std::sin(A) });
						Paint.push_back(Paint0);
					}
				}
				const uint32_t N = static_cast<uint32_t>(Sides);
				for (uint32_t K = 0; K < N; ++K)
				{
					const uint32_t A = First + K, B = First + (K + 1) % N;
					Triangles.insert(Triangles.end(), { A, A + N, B, B, A + N, B + N });
				}
				if (!bEnds) return;
				for (int End = 0; End < 2; ++End)
				{
					for (uint32_t K = 1; K + 1 < N; ++K)
					{
						const uint32_t O = First + (End ? N : 0);
						if (End) Triangles.insert(Triangles.end(), { O, O + K + 1, O + K });
						else Triangles.insert(Triangles.end(), { O, O + K, O + K + 1 });
					}
				}
			}
		};
		Solid ThingOf(int T, Size How)
		{
			Solid S;
			const int Sides = How == Size::Near ? 7 : 4;
			constexpr uint8_t Brass = HeldPaint, Shell = HeldPaint + 1, Black = HeldPaint + 2, Grey = HeldPaint + 3;
			switch (T)
			{
			case Clip:
				// (four rounds in their clip, side by side: two bars stand for them farther off)
				for (int K = 0; K < (How == Size::Near ? 3 : 1); ++K)
				{
					const float Y = How == Size::Near ? (static_cast<float>(K) - 1.f) * 0.068f : 0.f, R = How == Size::Near ? 0.031f : 0.055f;
					S.Bar(-0.24f, 0.08f, Y, 0.f, R, R, Sides, Brass, true);
					S.Bar(0.08f, 0.22f, Y, 0.f, R * 0.7f, 0.008f, Sides, Shell, false);
				}
				break;
			case Drum:
				S.Bar(-0.15f, 0.15f, 0.f, 0.05f, 0.11f, 0.11f, How == Size::Near ? 10 : 5, Grey, true);
				break;
			case Glasses:
				if (How == Size::Near)
				{
					S.Bar(-0.07f, 0.09f, -0.035f, 0.02f, 0.020f, 0.028f, 6, Black, true);
					S.Bar(-0.07f, 0.09f, 0.035f, 0.02f, 0.020f, 0.028f, 6, Black, true);
				}
				else S.Bar(-0.06f, 0.09f, 0.f, 0.02f, 0.05f, 0.05f, 4, Black, true);
				break;
			case Nozzle:
				S.Bar(-0.62f, 0.02f, 0.f, 0.f, 0.036f, 0.036f, Sides, HeldPaint + 4, false);
				S.Bar(0.02f, 0.40f, 0.f, 0.f, 0.034f, 0.016f, Sides, Brass, true);
				break;
			default: break;
			}
			return S;
		}

		// ---- A man a few pixels tall: a box for his trunk and his head, two for each leg and arm.

		struct Speck
		{
			std::vector<Vec3> At, Facing;
			std::vector<uint8_t> Bone, Paint;
			std::vector<Part> Of;
			std::vector<uint32_t> Triangles;

			struct Ring { Vec3 Mid; float X, Y; int Bone; uint8_t Paint; };
			void Post(const std::vector<Ring>& Rings, Part What, bool bTop)
			{
				const uint32_t First = static_cast<uint32_t>(At.size());
				for (const Ring& R : Rings)
				{
					for (int K = 0; K < 4; ++K)
					{
						const float Sx = K == 0 || K == 3 ? 1.f : -1.f, Sy = K < 2 ? 1.f : -1.f;
						At.push_back({ R.Mid.X + Sx * R.X, R.Mid.Y + Sy * R.Y, R.Mid.Z });
						Facing.push_back({ Sx * 0.7071f, Sy * 0.7071f, 0.f });
						Bone.push_back(static_cast<uint8_t>(R.Bone));
						Paint.push_back(R.Paint);
						Of.push_back(What);
					}
				}
				for (uint32_t R = 0; R + 1 < Rings.size(); ++R)
				{
					for (uint32_t K = 0; K < 4; ++K)
					{
						// (rings from the top down; round from ahead right by the back)
						const uint32_t A = First + R * 4 + K, B = First + R * 4 + (K + 1) % 4;
						Triangles.insert(Triangles.end(), { A, B, A + 4, B, B + 4, A + 4 });
					}
				}
				if (bTop) Triangles.insert(Triangles.end(), { First, First + 2, First + 1, First, First + 3, First + 2 });
			}
		};
		Speck SpeckOf(const LandMen::Soldier& S)
		{
			auto B = [&S](const char* Name) { return S.BoneIndex(Name); };
			auto At = [&S](int Bone) { return S.Bones[static_cast<size_t>(std::max(0, Bone))].Head; };
			Speck O;
			const int Head = B("head"), Chest = B("chest"), Hips = B("pelvis");
			const Vec3 H = At(Head);
			O.Post({ { { H.X + 0.02f, 0.f, H.Z + 0.17f }, 0.07f, 0.06f, Head, SeaSailors::Hat }, { { H.X + 0.02f, 0.f, H.Z + 0.07f }, 0.11f, 0.10f, Head, SeaSailors::Hat } }, Part::Cap, true);
			O.Post({ { { H.X + 0.02f, 0.f, H.Z + 0.16f }, 0.08f, 0.07f, Head, HelmetPaint }, { { H.X + 0.02f, 0.f, H.Z + 0.03f }, 0.15f, 0.13f, Head, HelmetPaint } }, Part::Helmet, true);
			O.Post({ { { H.X + 0.03f, 0.f, H.Z + 0.10f }, 0.08f, 0.07f, Head, SeaSailors::Skin }, { { H.X + 0.02f, 0.f, H.Z - 0.06f }, 0.06f, 0.06f, Head, SeaSailors::Skin } }, Part::Body, false);
			const Vec3 C = At(Chest), P = At(Hips);
			O.Post({ { { C.X, 0.f, H.Z - 0.08f }, 0.10f, 0.17f, Chest, SeaSailors::Kapok }, { { C.X + 0.02f, 0.f, C.Z }, 0.15f, 0.20f, Chest, SeaSailors::Kapok }, { { P.X, 0.f, P.Z - 0.05f }, 0.12f, 0.17f, Hips, SeaSailors::Kapok } }, Part::Body, true);
			for (const char* Side : { "l", "r" })
			{
				const std::string E = std::string("_") + Side;
				const int Up = B(("upperarm" + E).c_str()), Low = B(("lowerarm" + E).c_str()), Hand = B(("hand" + E).c_str());
				const Vec3 U = At(Up), L = At(Low), W = At(Hand);
				// (his arms hang or stand out at rest: rings across the line of the arm would lie flat, so they are square to the vertical
				// all the same, and wide enough to be seen)
				const Vec3 Tip { W.X + (W.X - L.X) * 0.35f, W.Y + (W.Y - L.Y) * 0.35f, W.Z + (W.Z - L.Z) * 0.35f };
				O.Post({ { U, 0.06f, 0.06f, Up, SeaSailors::Shirt }, { L, 0.055f, 0.055f, Low, SeaSailors::Shirt }, { W, 0.05f, 0.05f, Low, SeaSailors::Shirt }, { Tip, 0.045f, 0.04f, Hand, SeaSailors::Skin } }, Part::Body, false);
				const int Thigh = B(("thigh" + E).c_str()), Shin = B(("calf" + E).c_str()), Foot = B(("foot" + E).c_str());
				const Vec3 T = At(Thigh), K = At(Shin), F = At(Foot);
				O.Post({ { T, 0.10f, 0.085f, Thigh, SeaSailors::Trousers }, { K, 0.07f, 0.07f, Shin, SeaSailors::Trousers }, { { F.X, F.Y, 0.10f }, 0.06f, 0.055f, Shin, SeaSailors::Trousers }, { { F.X + 0.05f, F.Y, 0.f }, 0.13f, 0.05f, Foot, SeaSailors::Boots } }, Part::Body, false);
			}
			return O;
		}

		void Push(std::vector<float>& Into, const Vec3& V)
		{
			Into.push_back(V.X);
			Into.push_back(V.Y);
			Into.push_back(V.Z);
		}
		uint32_t Darker(uint32_t Rgb, float By)
		{
			auto One = [By](uint32_t V) { return static_cast<uint32_t>(std::clamp(static_cast<float>(V) * By, 0.f, 255.f)); };
			return One(Rgb >> 16 & 255u) << 16 | One(Rgb >> 8 & 255u) << 8 | One(Rgb & 255u);
		}
	}

	const char* NameOf(Move What) { return RowOf(What).Name; }
	double LongOf(Move What) { return static_cast<double>(RowOf(What).Long); }
	bool Loops(Move What) { return RowOf(What).bLoops; }
	double PaceOf(Move What) { return static_cast<double>(RowOf(What).Pace); }
	namespace
	{
		/** From 0 at U = From to 1 a Long later, slowly off and slowly in. */
		double Share(double U, double From, double Long)
		{
			const double X = std::clamp((U - From) / Long, 0.0, 1.0);
			return X * X * (3.0 - 2.0 * X);
		}
	}
	double RungsAt(double Under)
	{
		const double Rounds = (CrestRise - Under) / (2.0 * RungRise);
		return (Rounds - std::floor(Rounds)) * ShipCrew::LongOf(Move::Rungs);
	}
	double AcrossAt(Move What, double U, double Far, double Edge)
	{
		switch (What)
		{
		case Move::Vault:
		{
			// (so far before the wall he hangs on his hands while his first leg goes over, and so near it while the second does: the
			// same before every wall, however far he steps to it and from it)
			const double On = Edge - 0.17 * (1.0 - 0.9 * Share(U, 0.40, 0.20));
			return (On * Share(U, 0.09, 0.21) + (Far - On) * Share(U, 0.62, 0.26)) / Far;
		}
		case Move::Mantle:
		{
			const double On = Edge - 0.5 * static_cast<double>(WallWide);
			return (On * Share(U, 0.04, 0.24) + (Far - On) * Share(U, 0.30, 0.56)) / Far;
		}
		case Move::Crest:
		{
			// (from hanging straight to a man's walk)
			const double X = std::clamp((U - 0.30) / 0.70, 0.0, 1.0);
			return X * X;
		}
		case Move::Board: return Share(U, 0.36, 0.50);
		default: return Share(U, 0.0, 0.52);
		}
	}
	double HighAt(Move What, double U, double Rise, double Fall)
	{
		switch (What)
		{
		case Move::Vault:
		{
			// (his seat as high over the rim of every wall till his second leg is in, and he falls from there)
			const double Top = std::max(0.0, Rise - SeatUnder), Falls = std::clamp((U - 0.69) / 0.20, 0.0, 1.0);
			const double On = Top * Share(U, 0.06, 0.22) + 0.05 * Share(U, 0.46, 0.12);
			return On + (Rise - Fall - On) * Falls * Falls;
		}
		case Move::Crest:
		{
			// (on at the pace he climbs at, and still by the time his second foot is over the edge)
			const double X = std::clamp(U / 0.80, 0.0, 1.0);
			return Rise * (((-0.72 * X + 0.44) * X + 1.28) * X) - Fall * Share(U, 0.60, 0.40);
		}
		case Move::Board:
		{
			// (his hips no more than a hand over the rim as he goes across it)
			const double X = std::clamp(U / 0.42, 0.0, 1.0);
			return (Rise - 0.65) * (((-X + 1.0) * X + 1.0) * X) + (0.65 - Fall) * Share(U, 0.56, 0.36);
		}
		case Move::Mantle:
		{
			// (one foot on the ledge, as far over his soles as every ledge, and up from there)
			const double On = std::max(0.0, Rise - 0.70 * static_cast<double>(WallHigh));
			return On * Share(U, 0.02, 0.32) + (Rise - On) * Share(U, 0.44, 0.46) - Fall * Share(U, 0.60, 0.30);
		}
		default:
		{
			const double Falls = std::clamp((U - 0.24) / 0.46, 0.0, 1.0);
			return Rise * Share(U, 0.0, 0.20) - Fall * Falls * Falls;
		}
		}
	}
	int PosesOf(Move What) { return RowOf(What).Poses; }
	int FirstPose(Move What)
	{
		int N = 0;
		for (int K = 0; K < static_cast<int>(What); ++K) N += Rows[K].Poses;
		return N;
	}
	int AllPoses() { return FirstPose(Move::Count); }

	void PosesAt(Move What, double Time, int& OutA, int& OutB, float& OutShare)
	{
		const MoveRow& Row = RowOf(What);
		const int First = FirstPose(What);
		if (Row.bLoops)
		{
			double At = Time / static_cast<double>(Row.Long);
			At = (At - std::floor(At)) * Row.Poses;
			const int A = std::min(Row.Poses - 1, static_cast<int>(At));
			OutA = First + A;
			OutB = First + (A + 1) % Row.Poses;
			OutShare = static_cast<float>(At - A);
			return;
		}
		const double At = std::clamp(Time / static_cast<double>(Row.Long), 0.0, 1.0) * (Row.Poses - 1);
		const int A = std::min(Row.Poses - 1, static_cast<int>(At));
		OutA = First + A;
		OutB = First + std::min(Row.Poses - 1, A + 1);
		OutShare = static_cast<float>(At - A);
	}

	const char* FileOf(const std::string& Nation)
	{
		const std::string Army = Nation == "FRA" ? "FRA" : SeaSailors::ArmyOf(Nation);
		return Army == "GBR" || Army == "FRA" ? "UK" : Army == "JAP" ? "JAP" : Army == "GER" ? "GER" : Army == "ITA" ? "ITA" : Army == "SOV" ? "SOV" : "USA";
	}
	const char* HelmetOf(const std::string& Nation)
	{
		// (the French Navy's crested helmet has no file: the Italian dome is the nearest to it)
		return Nation == "FRA" ? "ITA" : FileOf(Nation);
	}

	std::vector<LookRow> LooksOf(const std::string& Nation, bool bCarrier, bool bWhites)
	{
		using namespace SeaSailors;
		const std::string Army = Nation == "FRA" ? "FRA" : ArmyOf(Nation);
		std::vector<LookRow> Out;
		auto Add = [&Out](const char* Name, Job For, int Share, uint32_t OnShirt, uint32_t OnLegs, uint32_t OnHat, uint32_t OnVest, uint32_t OnHelmet)
		{
			LookRow R;
			R.Name = Name;
			R.For = For;
			R.Share = Share;
			R.Helmet = OnHelmet;
			R.Colours.Put(Shirt, OnShirt);
			R.Colours.Put(Trousers, OnLegs);
			R.Colours.Put(Hat, OnHat);
			R.Colours.Put(Kapok, OnVest);
			R.Colours.Put(Ties, Darker(OnVest, 0.7f));
			Out.push_back(R);
		};
		if (Army == "JAP")
		{
			// (working whites in the warm seas, the grey-green work dress otherwise; the kapok vest in its brown cotton)
			const uint32_t Cloth = bWhites ? 0xCFCABBu : 0x77785Eu, Legs = bWhites ? 0xC4BFB0u : 0x6C6E56u;
			Add("gun crew", Job::Gunner, 3, Cloth, Legs, 0xDAD6C9u, 0x8F7C58u, 0x62614Eu);
			Add("gun crew, green", Job::Gunner, 2, 0x6E7058u, 0x666850u, 0xDAD6C9u, 0x7D7050u, 0x57584Au);
			Add("hand at quarters", Job::Hand, 3, Cloth, Legs, 0xDAD6C9u, 0x8F7C58u, 0x62614Eu);
			Add("hand", Job::Hand, 1, Cloth, Legs, 0xDAD6C9u, 0x9A8862u, 0u);
			Add("lookout", Job::Lookout, 1, 0x3A3F4Eu, 0x343846u, 0x262A38u, 0x877650u, 0x5C5C4Cu);
			Add("officer", Job::Officer, 1, 0x3A3F4Eu, 0x343846u, 0x20242Eu, 0x3A3F4Eu, 0u);
			if (bCarrier) Add("deck crew", Job::Deck, 1, 0xCFCABBu, 0xC4BFB0u, 0xE2DED2u, 0xC9C3B2u, 0u);
			Add("fire party", Job::Fire, 1, 0x84846Au, 0x74745Cu, 0xDAD6C9u, 0x8F7C58u, 0x6B6A55u);
		}
		else if (Army == "GBR")
		{
			Add("gun crew", Job::Gunner, 3, 0x2E374Cu, 0x272E40u, 0x1D2231u, 0x4C5563u, 0x4E5550u);
			Add("gun crew, duffel coat", Job::Gunner, 2, 0xA08C66u, 0x272E40u, 0x1D2231u, 0x9A8661u, 0x596059u);
			Add("hand at quarters", Job::Hand, 3, 0x35405Au, 0x2A3246u, bWhites ? 0xE0DCD0u : 0x1D2231u, 0x4C5563u, 0x4E5550u);
			Add("hand", Job::Hand, 1, 0x35405Au, 0x2A3246u, bWhites ? 0xE0DCD0u : 0x1D2231u, 0x55606Eu, 0u);
			Add("lookout", Job::Lookout, 1, 0xA9946Cu, 0x272E40u, 0x1D2231u, 0xA9946Cu, 0u);
			Add("officer", Job::Officer, 1, bWhites ? 0xD8D4C8u : 0x232A3Bu, bWhites ? 0xD0CCC0u : 0x20273Au, bWhites ? 0xE4E1D8u : 0x181C28u, bWhites ? 0xD8D4C8u : 0x232A3Bu, 0u);
			if (bCarrier) Add("deck crew", Job::Deck, 1, 0xB9AE8Eu, 0x2A3246u, 0xB64A2Cu, 0xB0A17Au, 0u);
			Add("fire party", Job::Fire, 1, 0x3C4762u, 0x2A3246u, 0x1D2231u, 0x6A6E62u, 0x5B625Cu);
		}
		else if (Army == "FRA")
		{
			Add("gun crew", Job::Gunner, 3, 0x3A4A6Au, 0x303C56u, 0xE2DED2u, 0x5B6474u, 0x5C6A7Cu);
			Add("gun crew, canvas", Job::Gunner, 2, 0xB9B4A2u, 0xAFAA98u, 0xE2DED2u, 0x8E8A78u, 0x54616Fu);
			Add("hand at quarters", Job::Hand, 3, 0x35446Au, 0x2C385Au, 0xE2DED2u, 0x5B6474u, 0x5C6A7Cu);
			Add("hand", Job::Hand, 1, 0x35446Au, 0x2C385Au, 0xE2DED2u, 0x4C5872u, 0u);
			Add("lookout", Job::Lookout, 1, 0x28324Cu, 0x242C42u, 0x1E2434u, 0x2E3850u, 0x5C6A7Cu);
			Add("officer", Job::Officer, 1, 0x222A40u, 0x20283Cu, 0x1A2030u, 0x222A40u, 0u);
			if (bCarrier) Add("deck crew", Job::Deck, 1, 0xB9B4A2u, 0x303C56u, 0xE2DED2u, 0xA8A390u, 0u);
			Add("fire party", Job::Fire, 1, 0xAFA994u, 0x9F9A88u, 0xE2DED2u, 0x7E7A6Au, 0x5C6A7Cu);
		}
		else if (Army == "GER")
		{
			const uint32_t Cloth = bWhites ? 0xCFCABCu : 0x5E6157u;
			Add("gun crew", Job::Gunner, 3, Cloth, bWhites ? 0xC4BFB0u : 0x585B52u, 0x1A1F2Cu, 0x6F725Eu, 0x525A5Eu);
			Add("gun crew, blue", Job::Gunner, 2, 0x2A3247u, 0x272E42u, 0x1A1F2Cu, 0x62665Au, 0x4A5256u);
			Add("hand at quarters", Job::Hand, 3, 0x2A3247u, 0x272E42u, 0x1A1F2Cu, 0x6F725Eu, 0x525A5Eu);
			Add("hand", Job::Hand, 1, 0x2A3247u, 0x272E42u, 0x1A1F2Cu, 0x6F725Eu, 0u);
			Add("lookout", Job::Lookout, 1, 0x4A5048u, 0x424840u, 0x1A1F2Cu, 0x4A5048u, 0u);
			Add("officer", Job::Officer, 1, 0x1F2535u, 0x1D2230u, bWhites ? 0xDCD8CBu : 0x161A24u, 0x1F2535u, 0u);
			Add("fire party", Job::Fire, 1, 0x72746Au, 0x64665Eu, 0x1A1F2Cu, 0x777A66u, 0x5C6468u);
		}
		else if (Army == "ITA")
		{
			Add("gun crew", Job::Gunner, 3, 0x7E8FA6u, 0x5A677Eu, 0x1C2232u, 0xA89D82u, 0x5C6052u);
			Add("gun crew, white", Job::Gunner, 2, bWhites ? 0xD2CDBFu : 0x4A586Eu, bWhites ? 0xC8C3B5u : 0x3E495Eu, 0x1C2232u, 0xB4A98Du, 0x666A5Au);
			Add("hand at quarters", Job::Hand, 3, bWhites ? 0xD2CDBFu : 0x2C364Cu, bWhites ? 0xC8C3B5u : 0x283046u, bWhites ? 0xDCD8CCu : 0x1C2232u, 0xA89D82u, 0x5C6052u);
			Add("hand", Job::Hand, 1, bWhites ? 0xD2CDBFu : 0x2C364Cu, bWhites ? 0xC8C3B5u : 0x283046u, bWhites ? 0xDCD8CCu : 0x1C2232u, 0xAFA48Au, 0u);
			Add("lookout", Job::Lookout, 1, 0x34405Au, 0x2C364Eu, 0x1C2232u, 0x34405Au, 0x5C6052u);
			Add("officer", Job::Officer, 1, bWhites ? 0xD8D4C8u : 0x222A3Cu, bWhites ? 0xD0CCC0u : 0x1E2536u, bWhites ? 0xE0DDD3u : 0x181E2Cu, bWhites ? 0xD8D4C8u : 0x222A3Cu, 0u);
			Add("fire party", Job::Fire, 1, 0x8C98A8u, 0x66728Au, 0x1C2232u, 0x9C927Au, 0x6A6E5Eu);
		}
		else if (Army == "SOV")
		{
			Add("gun crew", Job::Gunner, 3, 0x2A3146u, 0x20222Au, 0x15161Bu, 0x7C735Au, 0x4E5446u);
			Add("gun crew, canvas", Job::Gunner, 2, 0x9A947Eu, 0x8C8672u, 0x15161Bu, 0x857B60u, 0x575D4Eu);
			Add("hand at quarters", Job::Hand, 3, bWhites ? 0xD6D3C8u : 0x2A3146u, 0x20222Au, 0x15161Bu, 0x7C735Au, 0x4E5446u);
			Add("hand", Job::Hand, 1, bWhites ? 0xD6D3C8u : 0x2A3146u, 0x20222Au, 0x15161Bu, 0x8F8466u, 0u);
			Add("lookout", Job::Lookout, 1, 0x1E2026u, 0x1C1D22u, 0x15161Bu, 0x1E2026u, 0u);
			Add("officer", Job::Officer, 1, 0x202638u, 0x17181Du, 0x15161Bu, 0x202638u, 0u);
			Add("fire party", Job::Fire, 1, 0x8C8672u, 0x7C7664u, 0x15161Bu, 0x7C735Au, 0x5C6252u);
		}
		else
		{
			Add("gun crew", Job::Gunner, 3, 0x7E95B0u, 0x34405Au, 0xE6E3DAu, 0x8A8466u, 0x59646Cu);
			Add("gun crew, life belt", Job::Gunner, 2, 0x6C829Eu, 0x3A4662u, 0xE6E3DAu, 0x68778Au, 0x4E5962u);
			Add("hand at quarters", Job::Hand, 3, 0x86A0BEu, 0x323E58u, 0xE6E3DAu, 0x8A8466u, 0x59646Cu);
			Add("hand", Job::Hand, 1, 0x86A0BEu, 0x323E58u, 0xE6E3DAu, 0x86A0BEu, 0u);
			Add("lookout", Job::Lookout, 1, 0x4A5668u, 0x34405Au, 0x2A3040u, 0x4A5668u, 0u);
			Add("officer", Job::Officer, 1, 0x94875Fu, 0x82764Fu, 0x978A64u, 0x94875Fu, 0u);
			if (bCarrier)
			{
				// (the flight deck's own: a jersey and a cloth helmet in the colour of his work)
				Add("plane handlers", Job::Deck, 3, 0x465A80u, 0x34405Au, 0x465A80u, 0x465A80u, 0u);
				Add("plane directors", Job::Deck, 1, 0xAE9750u, 0x34405Au, 0xAE9750u, 0xAE9750u, 0u);
				Add("armourers", Job::Deck, 2, 0x86443Au, 0x34405Au, 0x86443Au, 0x86443Au, 0u);
				Add("plane captains", Job::Deck, 2, 0x64503Eu, 0x34405Au, 0x64503Eu, 0x64503Eu, 0u);
			}
			Add("fire party", Job::Fire, 1, 0x8296AEu, 0x3A4662u, 0xE6E3DAu, 0x9A9270u, 0x8C2F26u);
		}
		return Out;
	}

	bool BonesOf(const LandMen::Soldier& S, int Pose, LandMen::Xform* OutBones)
	{
		int What = 0;
		while (What + 1 < Moves && Pose >= FirstPose(static_cast<Move>(What + 1))) ++What;
		const MoveRow& Row = Rows[What];
		const int K = std::clamp(Pose - FirstPose(static_cast<Move>(What)), 0, Row.Poses - 1);
		Posed P;
		PoseOf(S, static_cast<Move>(What), static_cast<float>(K) / static_cast<float>(Row.bLoops ? Row.Poses : Row.Poses - 1), P);
		for (size_t B = 0; B < S.Bones.size(); ++B)
		{
			OutBones[B] = P.Bones[B];
			OutBones[B].T[2] += P.Lift;
		}
		return std::any_of(P.Shown, P.Shown + Things, [](bool bShown) { return bShown; });
	}

	bool Body::Make(const LandMen::Soldier& S, const std::string& Helmets, const std::string& HelmetName, std::string& OutError)
	{
		if (!S.Reach.bAll)
		{
			OutError = "the sailor file has not the bones of a man who can reach";
			return false;
		}
		for (const MoveRow& Row : Rows)
		{
			if (S.ClipIndex(Row.Clip) < 0)
			{
				OutError = std::string("the sailor file has no clip ") + Row.Clip;
				return false;
			}
		}
		LandJson::Json File;
		if (!LandJson::Parse(Helmets, File, OutError)) return false;
		const LandJson::Json& Pot = File[HelmetName.c_str()];
		const char* PotSizes[2] = { "mid", "far" };
		if (Pot["mid"]["at"].Items.empty() || Pot["far"]["at"].Items.empty())
		{
			OutError = "no helmet of " + HelmetName;
			return false;
		}
		const int HeadBone = S.Reach.Head;
		struct Set
		{
			const LandMen::Mesh* Skin = nullptr;
			std::vector<Vec3> PotAt, PotFacing;
			Solid Held[Things];
			Speck Small;
		} Sets[Sizes];
		for (int Z = 0; Z < Sizes; ++Z)
		{
			Shape& Sh = Shapes[Z];
			Sh = Shape();
			Set& T = Sets[Z];
			if (Z == static_cast<int>(Size::Speck))
			{
				T.Small = SpeckOf(S);
				Sh.Paint = T.Small.Paint;
				Sh.Of = T.Small.Of;
				Sh.Triangles = T.Small.Triangles;
				Sh.Shade.assign(Sh.Paint.size(), 1.f);
			}
			else
			{
				T.Skin = &S.Meshes[Z == 0 ? LandMen::Mid : LandMen::Far];
				const LandMen::Mesh& M = *T.Skin;
				Sh.Paint = M.Paint;
				Sh.Shade = M.Shade.empty() ? std::vector<float>(static_cast<size_t>(M.Points), 1.f) : M.Shade;
				for (int P = 0; P < M.Points; ++P) Sh.Of.push_back(M.Paint[static_cast<size_t>(P)] == SeaSailors::Hat ? Part::Cap : Part::Body);
				Sh.Triangles = M.Triangles;
				const LandJson::Json& H = Pot[PotSizes[Z]];
				const uint32_t First = static_cast<uint32_t>(Sh.Paint.size());
				for (size_t K = 0; K + 2 < H["at"].Items.size(); K += 3)
				{
					T.PotAt.push_back({ static_cast<float>(H["at"].Items[K].Num()), static_cast<float>(H["at"].Items[K + 1].Num()), static_cast<float>(H["at"].Items[K + 2].Num()) });
					T.PotFacing.push_back({ static_cast<float>(H["facing"].Items[K].Num()), static_cast<float>(H["facing"].Items[K + 1].Num()), static_cast<float>(H["facing"].Items[K + 2].Num()) });
					Sh.Paint.push_back(HelmetPaint);
					Sh.Of.push_back(Part::Helmet);
					Sh.Shade.push_back(1.f);
				}
				for (const LandJson::Json& I : H["triangles"].Items) Sh.Triangles.push_back(First + static_cast<uint32_t>(I.Num()));
				for (int K = 0; K < Things; ++K)
				{
					T.Held[K] = ThingOf(K, static_cast<Size>(Z));
					const uint32_t From = static_cast<uint32_t>(Sh.Paint.size());
					Sh.Paint.insert(Sh.Paint.end(), T.Held[K].Paint.begin(), T.Held[K].Paint.end());
					Sh.Of.insert(Sh.Of.end(), T.Held[K].Paint.size(), Part::Held);
					Sh.Shade.insert(Sh.Shade.end(), T.Held[K].Paint.size(), 1.f);
					for (const uint32_t I : T.Held[K].Triangles) Sh.Triangles.push_back(From + I);
				}
			}
			Sh.Points = static_cast<int>(Sh.Paint.size());
			for (const uint32_t I : Sh.Triangles)
			{
				if (I >= static_cast<uint32_t>(Sh.Points))
				{
					OutError = "a corner past the points";
					return false;
				}
			}
			Places[Z].clear();
			Facings[Z].clear();
			Places[Z].reserve(static_cast<size_t>(Sh.Points) * 3 * static_cast<size_t>(AllPoses()));
			Facings[Z].reserve(Places[Z].capacity());
		}
		std::vector<float> SkinAt, SkinFacing;
		for (int W = 0; W < Moves; ++W)
		{
			const MoveRow& Row = Rows[W];
			for (int K = 0; K < Row.Poses; ++K)
			{
				Posed P;
				PoseOf(S, static_cast<Move>(W), static_cast<float>(K) / static_cast<float>(Row.bLoops ? Row.Poses : Row.Poses - 1), P);
				for (int Z = 0; Z < Sizes; ++Z)
				{
					std::vector<float>& At = Places[Z];
					std::vector<float>& Way = Facings[Z];
					const size_t From = At.size();
					const Set& T = Sets[Z];
					const Vec3 Within = P.Bones[S.Reach.Chest].Point(S.Bones[static_cast<size_t>(S.Reach.Chest)].Head);
					if (Z == static_cast<int>(Size::Speck))
					{
						for (size_t I = 0; I < T.Small.At.size(); ++I)
						{
							const Xform& B = P.Bones[T.Small.Bone[I]];
							Push(At, B.Point(T.Small.At[I]));
							Push(Way, B.Turn(T.Small.Facing[I]));
						}
					}
					else
					{
						const LandMen::Mesh& M = *T.Skin;
						SkinAt.resize(static_cast<size_t>(M.Points) * 3);
						SkinFacing.resize(SkinAt.size());
						LandMen::SkinMesh(M, P.Bones, SkinAt.data(), SkinFacing.data());
						At.insert(At.end(), SkinAt.begin(), SkinAt.end());
						Way.insert(Way.end(), SkinFacing.begin(), SkinFacing.end());
						for (size_t I = 0; I < T.PotAt.size(); ++I)
						{
							Push(At, P.Bones[HeadBone].Point(T.PotAt[I]));
							Push(Way, P.Bones[HeadBone].Turn(T.PotFacing[I]));
						}
						for (int Q = 0; Q < Things; ++Q)
						{
							for (size_t I = 0; I < T.Held[Q].At.size(); ++I)
							{
								Push(At, P.Shown[Q] ? P.Held[Q].Point(T.Held[Q].At[I]) : Within);
								Push(Way, P.Shown[Q] ? P.Held[Q].Turn(T.Held[Q].Facing[I]) : Vec3 { 0.f, 0.f, 1.f });
							}
						}
					}
					for (size_t I = From + 2; I < At.size(); I += 3) At[I] += P.Lift;
				}
			}
		}
		return true;
	}

	void Body::Forget()
	{
		for (int Z = 0; Z < Sizes; ++Z)
		{
			std::vector<float>().swap(Places[Z]);
			std::vector<float>().swap(Facings[Z]);
		}
	}

	void Body::HeldOnly(Size How, std::vector<uint32_t>& OutTriangles, std::vector<uint8_t>& OutRgb) const
	{
		const Shape& Sh = Of(How);
		std::vector<uint32_t> All;
		Dressed(How, LookRow(), All, OutRgb);
		OutTriangles.clear();
		for (size_t K = 0; K + 2 < All.size(); K += 3)
		{
			if (Sh.Of[All[K]] == Part::Held) OutTriangles.insert(OutTriangles.end(), { All[K], All[K + 1], All[K + 2] });
		}
	}

	void Body::Dressed(Size How, const LookRow& Look, std::vector<uint32_t>& OutTriangles, std::vector<uint8_t>& OutRgb) const
	{
		const Shape& Sh = Of(How);
		OutTriangles.clear();
		const Part Without = Look.Helmet != 0 ? Part::Cap : Part::Helmet;
		for (size_t K = 0; K + 2 < Sh.Triangles.size(); K += 3)
		{
			// (a triangle of his cap's edge has a corner on his head: gone with the cap only where all three are the cap's)
			const bool bGone = Sh.Of[Sh.Triangles[K]] == Without && Sh.Of[Sh.Triangles[K + 1]] == Without && Sh.Of[Sh.Triangles[K + 2]] == Without;
			if (!bGone) OutTriangles.insert(OutTriangles.end(), { Sh.Triangles[K], Sh.Triangles[K + 1], Sh.Triangles[K + 2] });
		}
		OutRgb.resize(static_cast<size_t>(Sh.Points) * 3);
		for (int P = 0; P < Sh.Points; ++P)
		{
			const int N = Sh.Paint[static_cast<size_t>(P)];
			uint32_t Rgb = 0x808080u;
			if (N == HelmetPaint) Rgb = Look.Helmet;
			else if (N >= HeldPaint)
			{
				const uint32_t Held[5] = { 0xA8842Eu, 0x4E5238u, 0x1C1D1Fu, 0x3C4144u, 0x9C9684u };
				Rgb = Held[std::min(4, N - HeldPaint)];
			}
			else if (N < 64 && Look.Colours.bSet[N]) Rgb = Look.Colours.Paint[N];
			else if (N == SeaSailors::Skin) Rgb = 0xB08C74u;
			else if (N == SeaSailors::Boots) Rgb = 0x3A2C22u;
			else if (N == SeaSailors::Soles) Rgb = 0x231D19u;
			Rgb = Darker(Rgb, Sh.Shade[static_cast<size_t>(P)]);
			OutRgb[static_cast<size_t>(P) * 3] = static_cast<uint8_t>(Rgb >> 16 & 255u);
			OutRgb[static_cast<size_t>(P) * 3 + 1] = static_cast<uint8_t>(Rgb >> 8 & 255u);
			OutRgb[static_cast<size_t>(P) * 3 + 2] = static_cast<uint8_t>(Rgb & 255u);
		}
	}
}
