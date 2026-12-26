// Whether a man who ducks (ShipCrewMen, Move::Duck) has room for it in a ship's own steel (steel.h): the crouch reaches half a
// metre ahead of his soles and a foot behind them, and in a gun's tub his head or his back came out through her wall. His body
// is held to her plating line by line, in all he goes through while he is down.
#pragma once

#include "Battle/LandMen.h"
#include "Battle/ShipCrewCore.h"
#include "Battle/ShipCrewMen.h"
#include "steel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace ShipCrewSteel
{
	class Crouched
	{
	public:
		/** Of a sailor's file and the helmets' (Content/Models/Soldiers): one body does for every navy. */
		bool Make(const std::string& Sailor, const std::string& Helmets, std::string& OutError)
		{
			LandMen::Soldier Plain;
			ShipCrew::Body Him;
			if (!Plain.Load(Sailor, OutError) || !Him.Make(Plain, Helmets, "USA", OutError)) return false;
			const ShipCrew::Shape& Shape = Him.Of(ShipCrew::Size::Far);
			const std::vector<float>& At = Him.At(ShipCrew::Size::Far);
			std::set<std::pair<uint32_t, uint32_t>> Lines;
			for (size_t T = 0; T < Shape.Triangles.size(); ++T)
			{
				const uint32_t A = Shape.Triangles[T], B = Shape.Triangles[T % 3 == 2 ? T - 2 : T + 1];
				if (Shape.Of[A] != ShipCrew::Part::Held && Shape.Of[B] != ShipCrew::Part::Held) Lines.insert({ std::min(A, B), std::max(A, B) });
			}
			constexpr int Many = 3;
			for (int K = 0; K < 3 * Many; ++K)
			{
				const ShipCrew::Move What = K < Many ? ShipCrew::Move::Duck : K < 2 * Many ? ShipCrew::Move::Hunch : ShipCrew::Move::Sit;
				const size_t First = static_cast<size_t>(ShipCrew::FirstPose(What) + K % Many * (ShipCrew::PosesOf(What) - 1) / (Many - 1)) * static_cast<size_t>(Shape.Points) * 3;
				Pose& P = (K < Many ? Ducks : K < 2 * Many ? Hunches : Sits).emplace_back();
				for (const auto& [A, B] : Lines)
				{
					const float *From = &At[First + A * 3], *To = &At[First + B * 3];
					// (his shoes are on the deck, and a little in it where it is not level)
					if (std::max(From[2], To[2]) < Shoes) continue;
					P.Lines.push_back({ Place { From[0], From[1], From[2] }, Place { To[0], To[1], To[2] } });
				}
				P.Fill();
				for (size_t T = 0; T + 2 < Shape.Triangles.size() && K == Many / 2; T += 3)
				{
					Piece Own;
					for (size_t C = 0; C < 3; ++C)
					{
						const float* Q = &At[First + Shape.Triangles[T + C] * 3];
						Own[C] = { Q[0], Q[1], Q[2] };
					}
					if (Shape.Of[Shape.Triangles[T]] != ShipCrew::Part::Held && std::max({ Own[0].Z, Own[1].Z, Own[2].Z }) > Shoes) Skin.push_back(Own);
				}
			}
			return true;
		}

		/** Her steel about a man at his post, in his own frame there (Steel::By), for Through: OutHers all but his gun's, at every
		 * way she may lie while he is at her; OutGun his gun's own, which goes round with him. */
		static void Steels(const ShipCrew::Plan& Her, const ShipCrew::Post& P, const Steel& Hers, std::vector<Piece>& OutHers, std::vector<Piece>& OutGun)
		{
			// (no point of him is farther from his post, whichever way he turns and steps)
			constexpr double Far = 1.05, High = 1.35;
			OutHers.clear();
			OutGun.clear();
			Hers.By(P.At, P.Facing, Far, Shoes, High, P.Gun, 0, OutHers);
			if (P.Gun > 0) Hers.By(P.At, P.Facing, Far, Shoes, High, 0, P.Gun, OutGun);
			for (int K = 3; K < 36 && P.Turns >= 0; K += 3)
			{
				const ShipCrew::Beside To = ShipCrew::StoodBy(Her, P, { P.Gun, K * 10.0, 0.0 });
				if (std::fabs(To.Left) < 1.0) Hers.By(To.At, P.Facing + K * 10.0 / 57.29577951308232, Far, Shoes, High, P.Gun, 0, OutHers);
			}
		}
		/** Adds another man who ducks there, facing that way, to what stands about one at Post (Steel::By). */
		void Beside(const Place& There, double Faces, const ShipCrew::Post& Post, std::vector<Piece>& Out) const
		{
			const double C = std::cos(Post.Facing), S = std::sin(Post.Facing), X = There.X - Post.At.X, Y = There.Y - Post.At.Y;
			const double Co = std::cos(Faces - Post.Facing), Si = std::sin(Faces - Post.Facing);
			for (const Piece& T : Skin)
			{
				Piece& Now = Out.emplace_back();
				for (size_t K = 0; K < 3; ++K) Now[K] = { X * C + Y * S + T[K].X * Co - T[K].Y * Si, Y * C - X * S + T[K].X * Si + T[K].Y * Co, There.Z - Post.At.Z + T[K].Z };
			}
		}

		/** How many of his body's lines go through that steel (Steel::By, about his post) in the worst of his poses as he ducks,
		 * once he has gone Ahead and Right of his post, metres, and turned by Turn, radians; no farther than one more than Most. */
		int Through(const std::vector<Piece>& Near, double Ahead, double Right, double Turn, int Most) const { return Through(Ducks, Near, Ahead, Right, Turn, Most); }
		/** The same as he only hunches. */
		int Hunched(const std::vector<Piece>& Near, double Ahead, double Right, double Turn, int Most) const { return Through(Hunches, Near, Ahead, Right, Turn, Most); }
		/** The same as he sits at his post. */
		int Seated(const std::vector<Piece>& Near, int Most) const { return Through(Sits, Near, 0.0, 0.0, 0.0, Most); }

	private:
		static constexpr double Shoes = 0.15, Cell = 0.09;
		struct Pose
		{
			std::vector<std::array<Place, 2>> Lines;
			std::array<double, 3> Low { 1e9, 1e9, 1e9 };
			std::array<int, 3> Cells { 0, 0, 0 };
			std::vector<std::vector<uint32_t>> In; // by cells: the lines that come through them

			static double Along(const Place& P, size_t Axis) { return Axis == 0 ? P.X : Axis == 1 ? P.Y : P.Z; }
			int CellOf(double At, size_t Axis) const { return std::clamp(static_cast<int>(std::floor((At - Low[Axis]) / Cell)), 0, Cells[Axis] - 1); }
			size_t Index(int X, int Y, int Z) const { return static_cast<size_t>((Z * Cells[1] + Y) * Cells[0] + X); }
			void Fill()
			{
				std::array<double, 3> High { -1e9, -1e9, -1e9 };
				for (const std::array<Place, 2>& L : Lines)
				{
					for (const Place& P : L)
					{
						for (size_t A = 0; A < 3; ++A)
						{
							Low[A] = std::min(Low[A], Along(P, A));
							High[A] = std::max(High[A], Along(P, A));
						}
					}
				}
				for (size_t A = 0; A < 3; ++A) Cells[A] = static_cast<int>((High[A] - Low[A]) / Cell) + 1;
				In.resize(static_cast<size_t>(Cells[0] * Cells[1] * Cells[2]));
				for (size_t K = 0; K < Lines.size(); ++K)
				{
					const Place &P = Lines[K][0], &Q = Lines[K][1];
					std::array<int, 3> From, To;
					for (size_t A = 0; A < 3; ++A)
					{
						From[A] = CellOf(std::min(Along(P, A), Along(Q, A)), A);
						To[A] = CellOf(std::max(Along(P, A), Along(Q, A)), A);
					}
					for (int Z = From[2]; Z <= To[2]; ++Z)
					{
						for (int Y = From[1]; Y <= To[1]; ++Y)
						{
							for (int X = From[0]; X <= To[0]; ++X) In[Index(X, Y, Z)].push_back(static_cast<uint32_t>(K));
						}
					}
				}
			}
			/** The lines a triangle cuts that nothing has cut yet, no more than one over Most. */
			int Cuts(const Piece& T, std::vector<uint8_t>& Cut, int Most) const
			{
				std::array<int, 3> From, To;
				for (size_t A = 0; A < 3; ++A)
				{
					const double L = std::min({ Along(T[0], A), Along(T[1], A), Along(T[2], A) }), H = std::max({ Along(T[0], A), Along(T[1], A), Along(T[2], A) });
					if (H < Low[A] || L > Low[A] + Cells[A] * Cell) return 0;
					From[A] = CellOf(L, A);
					To[A] = CellOf(H, A);
				}
				const Place U = Less(T[1], T[0]), V = Less(T[2], T[0]), Out = Cross(U, V);
				const double Long = std::sqrt(Dot(Out, Out)), Uu = Dot(U, U), Uv = Dot(U, V), Vv = Dot(V, V), By = Uv * Uv - Uu * Vv;
				if (Long < 1e-12 || std::fabs(By) < 1e-18) return 0;
				int Many = 0;
				for (int Z = From[2]; Z <= To[2]; ++Z)
				{
					for (int Y = From[1]; Y <= To[1]; ++Y)
					{
						for (int X = From[0]; X <= To[0]; ++X)
						{
							const std::vector<uint32_t>& Here = In[Index(X, Y, Z)];
							const Place Mid { Low[0] + (X + 0.5) * Cell, Low[1] + (Y + 0.5) * Cell, Low[2] + (Z + 0.5) * Cell };
							if (Here.empty() || std::fabs(Dot(Out, Less(Mid, T[0]))) > 0.8661 * Cell * Long) continue;
							for (const uint32_t K : Here)
							{
								if (Cut[K] != 0) continue;
								const Place &P = Lines[K][0], &Q = Lines[K][1];
								const double Dp = Dot(Out, Less(P, T[0])), Dq = Dot(Out, Less(Q, T[0]));
								if ((Dp < 0.0) == (Dq < 0.0)) continue;
								const double S = Dp / (Dp - Dq);
								const Place W { P.X + S * (Q.X - P.X) - T[0].X, P.Y + S * (Q.Y - P.Y) - T[0].Y, P.Z + S * (Q.Z - P.Z) - T[0].Z };
								const double Wu = Dot(W, U), Wv = Dot(W, V), A = (Uv * Wv - Vv * Wu) / By, B = (Uv * Wu - Uu * Wv) / By;
								if (A < 0.0 || B < 0.0 || A + B > 1.0) continue;
								Cut[K] = 1;
								if (++Many > Most) return Many;
							}
						}
					}
				}
				return Many;
			}
		};
		static int Through(const std::vector<Pose>& Poses, const std::vector<Piece>& Near, double Ahead, double Right, double Turn, int Most)
		{
			const double C = std::cos(Turn), S = std::sin(Turn);
			int Worst = 0;
			for (const Pose& P : Poses)
			{
				std::vector<uint8_t> Cut(P.Lines.size(), 0);
				int Many = 0;
				for (const Piece& T : Near)
				{
					// (the steel in his own frame, where his lines lie sorted)
					Piece Own;
					for (size_t K = 0; K < 3; ++K)
					{
						const double X = T[K].X - Ahead, Y = T[K].Y - Right;
						Own[K] = { X * C + Y * S, Y * C - X * S, T[K].Z };
					}
					Many += P.Cuts(Own, Cut, Most - Many);
					if (Many > Most) return Many;
				}
				Worst = std::max(Worst, Many);
			}
			return Worst;
		}

		std::vector<Pose> Ducks, Hunches, Sits;
		std::vector<Piece> Skin; // of the middle one as he ducks
	};
}
