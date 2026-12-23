#include "Battle/LandGear.h"

#include "Battle/LandArmourSkin.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace LandGear
{
	using LandKit::V3;

	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

		uint32_t Stir(uint32_t H)
		{
			H ^= H >> 16;
			H *= 0x85EBCA6Bu;
			H ^= H >> 13;
			H *= 0xC2B2AE35u;
			H ^= H >> 16;
			return H;
		}

		/** Chance after chance from one number. */
		struct Dice
		{
			uint32_t State;
			explicit Dice(uint32_t Seed) : State(Stir(Seed * 0x9E3779B1u + 0x2545F491u)) {}
			double One()
			{
				State += 0x9E3779B9u;
				return Stir(State) / 4294967296.0;
			}
			double In(double A, double B) { return A + (B - A) * One(); }
			int Of(int Many) { return std::min(Many - 1, static_cast<int>(One() * Many)); }
		};

		V3 UnitOf(const V3& A)
		{
			const double L = A.Length();
			return L > 1e-12 ? A * (1.0 / L) : V3(0.0, 0.0, 1.0);
		}

		/** Bumps over a round thing: a few waves, none of them a whole fraction of another. */
		double Waves(double U, double W, double Off)
		{
			return 0.5 * std::sin(U * 2.1 + W * 3.0 + Off) + 0.3 * std::sin(U * 4.7 - W * 2.0 + Off * 1.7) + 0.2 * std::sin(U * 9.3 + W * 5.0 + Off * 2.9);
		}

		struct Rgb
		{
			double R, G, B;
			Rgb By(double S) const { return { R * S, G * S, B * S }; }
		};

		/** A thing being made: points in its own frame (x along, y across, z out from the plate), sheet by smooth sheet. */
		class Maker
		{
		public:
			std::vector<V3> P, N;
			std::vector<Rgb> C;
			std::vector<uint8_t> Stuff;
			std::vector<uint32_t> T;

			uint32_t Add(const V3& At, const Rgb& Paint, int What)
			{
				P.push_back(At);
				C.push_back(Paint);
				Stuff.push_back(static_cast<uint8_t>(What));
				return static_cast<uint32_t>(P.size() - 1);
			}
			/** A sheet of points, Across by Down of them, its faces turned to Outward's side; its corners rounded together. */
			template <typename At>
			void Sheet(int Across, int Down, At Where, const V3& Middle)
			{
				const uint32_t First = static_cast<uint32_t>(P.size());
				for (int J = 0; J < Down; ++J)
				{
					for (int I = 0; I < Across; ++I)
					{
						Where(I, J);
					}
				}
				const size_t From = T.size();
				for (int J = 0; J + 1 < Down; ++J)
				{
					for (int I = 0; I + 1 < Across; ++I)
					{
						const uint32_t A = First + static_cast<uint32_t>(J * Across + I), B = A + 1, D = A + static_cast<uint32_t>(Across), E = D + 1;
						T.insert(T.end(), { A, B, E, A, E, D });
					}
				}
				Close(First, From, Middle);
			}
			/** The normals of the points from First on by their triangles from From on, all turned away from Middle. */
			void Close(uint32_t First, size_t From, const V3& Middle)
			{
				N.resize(P.size());
				double Way = 0.0;
				for (size_t I = From; I < T.size(); I += 3)
				{
					const V3 F = (P[T[I + 1]] - P[T[I]]).Cross(P[T[I + 2]] - P[T[I]]);
					Way += F.Dot((P[T[I]] + P[T[I + 1]] + P[T[I + 2]]) * (1.0 / 3.0) - Middle);
				}
				for (size_t I = From; I < T.size(); I += 3)
				{
					if (Way < 0.0)
					{
						std::swap(T[I + 1], T[I + 2]);
					}
					const V3 F = (P[T[I + 1]] - P[T[I]]).Cross(P[T[I + 2]] - P[T[I]]);
					for (size_t K = 0; K < 3; ++K)
					{
						N[T[I + K]] += F;
					}
				}
				for (size_t I = First; I < P.size(); ++I)
				{
					N[I] = UnitOf(N[I]);
				}
			}
			/** The edge of a round sheet met with itself: the two rows of points at its seam share their facing. */
			void Seam(uint32_t First, int Across, int Down)
			{
				for (int I = 0; I < Across; ++I)
				{
					const size_t A = First + static_cast<size_t>(I), B = A + static_cast<size_t>(Across) * static_cast<size_t>(Down - 1);
					N[A] = N[B] = UnitOf(N[A] + N[B]);
				}
			}
			void Box(const V3& Middle, const V3& Half, const Rgb& Paint, int What)
			{
				for (int F = 0; F < 6; ++F)
				{
					const int Ax = F / 2, U = (Ax + 1) % 3, W = (Ax + 2) % 3;
					const double Side = F % 2 ? 1.0 : -1.0;
					Sheet(2, 2, [&](int I, int J)
					{
						double Q[3];
						Q[Ax] = Side;
						Q[U] = I ? 1.0 : -1.0;
						Q[W] = J ? 1.0 : -1.0;
						Add(Middle + V3(Q[0] * Half.X, Q[1] * Half.Y, Q[2] * Half.Z), Paint, What);
					}, Middle);
				}
			}
			/** A box with its edges rounded to Round, Fine steps a side; Shape moves a point (its place from -1 to 1 on the side). */
			template <typename Move>
			void Rounded(const V3& Middle, const V3& Half, double Round, int Fine, const Rgb& Paint, int What, Move Shape)
			{
				const double H[3] = { Half.X, Half.Y, Half.Z };
				for (int F = 0; F < 6; ++F)
				{
					const int Ax = F / 2, U = (Ax + 1) % 3, W = (Ax + 2) % 3;
					const double Side = F % 2 ? 1.0 : -1.0;
					Sheet(Fine + 1, Fine + 1, [&](int I, int J)
					{
						double Q[3], Core[3], Out = 0.0;
						const double A = 2.0 * I / Fine - 1.0, B = 2.0 * J / Fine - 1.0;
						Q[Ax] = Side * H[Ax];
						Q[U] = A * H[U];
						Q[W] = B * H[W];
						for (int K = 0; K < 3; ++K)
						{
							Core[K] = std::clamp(Q[K], -(H[K] - Round), H[K] - Round);
							Out += (Q[K] - Core[K]) * (Q[K] - Core[K]);
						}
						Out = std::sqrt(std::max(Out, 1e-12));
						V3 At(Core[0] + (Q[0] - Core[0]) / Out * Round, Core[1] + (Q[1] - Core[1]) / Out * Round, Core[2] + (Q[2] - Core[2]) / Out * Round);
						Rgb Own = Paint;
						Shape(Ax, A, B, At, Own);
						Add(Middle + At, Own, What);
					}, Middle);
				}
				// (the six sides' edges share their points' places, and so their facings: found by place)
				const size_t First = P.size() - static_cast<size_t>(6 * (Fine + 1) * (Fine + 1));
				std::vector<size_t> Order;
				for (size_t K = First; K < P.size(); ++K)
				{
					Order.push_back(K);
				}
				const auto Key = [this](size_t K) { return std::array<long, 3>{ std::lround(P[K].X * 5000.0), std::lround(P[K].Y * 5000.0), std::lround(P[K].Z * 5000.0) }; };
				std::sort(Order.begin(), Order.end(), [&Key](size_t A, size_t B) { return Key(A) < Key(B); });
				for (size_t I = 0; I < Order.size();)
				{
					size_t E = I + 1;
					V3 Sum = N[Order[I]];
					while (E < Order.size() && Key(Order[E]) == Key(Order[I]))
					{
						Sum += N[Order[E++]];
					}
					for (size_t K = I; K < E; ++K)
					{
						N[Order[K]] = UnitOf(Sum);
					}
					I = E;
				}
			}
		};

		/** An army's cloth, wood and cans (8-bit, as a picture file keeps it). */
		struct Habit
		{
			std::vector<Rgb> Cloth;
			Rgb Strap, Can;
			int Least, Most;      // things, where there is room
			double Crates, Links; // how likely one of the things is a crate; and how likely she carries spare links
		};

		Habit HabitOf(const std::string& Nation)
		{
			if (Nation == "USA" || Nation == "FRA")
			{
				return { { { 82, 72, 48 }, { 94, 82, 56 }, { 71, 64, 43 }, { 78, 64, 45 } }, { 98, 90, 64 }, { 72, 74, 52 }, 2, 7, 0.30, 0.45 };
			}
			if (Nation == "GER")
			{
				return { { { 78, 73, 58 }, { 89, 76, 50 }, { 67, 64, 46 }, { 104, 84, 56 } }, { 58, 44, 32 }, { 96, 88, 62 }, 1, 5, 0.22, 0.75 };
			}
			if (Nation == "SOV")
			{
				return { { { 91, 78, 53 }, { 78, 69, 46 }, { 69, 60, 43 } }, { 72, 60, 42 }, { 62, 74, 50 }, 0, 4, 0.20, 0.45 };
			}
			if (Nation == "UK" || Nation == "CAN" || Nation == "AUS" || Nation == "IND" || Nation == "POL")
			{
				return { { { 91, 77, 51 }, { 82, 72, 48 }, { 100, 84, 59 }, { 74, 62, 45 } }, { 110, 101, 74 }, { 78, 78, 54 }, 2, 6, 0.32, 0.40 };
			}
			return { { { 99, 83, 54 }, { 86, 73, 50 }, { 76, 67, 46 } }, { 70, 56, 40 }, { 84, 80, 56 }, 0, 4, 0.25, 0.40 };
		}

		Rgb Near(const Rgb& C, Dice& D, double By)
		{
			const double All = D.In(1.0 - By, 1.0 + By);
			return { std::clamp(C.R * All * D.In(0.98, 1.02), 8.0, 235.0), std::clamp(C.G * All, 8.0, 235.0), std::clamp(C.B * All * D.In(0.96, 1.04), 8.0, 235.0) };
		}

		/** A tarpaulin or a man's bedding rolled and strapped: Long along x, resting on z 0. */
		void MakeRoll(Maker& M, double Long, double R, const Rgb& Cloth, const Rgb& Strap, Dice& D)
		{
			const int Along = 30, Round = 20;
			const double Off = D.In(0.0, 20.0), Sag = D.In(0.0, 0.10) * R;
			const int Straps = Long > 0.9 ? 3 : 2;
			std::vector<double> At;
			for (int S = 0; S < Straps; ++S)
			{
				At.push_back((-0.5 + (S + 0.5) / Straps + D.In(-0.04, 0.04)) * Long);
			}
			const auto Size = [&](double X, double A)
			{
				double Out = R * (1.0 + 0.045 * Waves(X * 7.0 / R * 0.12, A, Off));
				for (const double S : At)
				{
					const double Far = (X - S) / 0.045;
					Out -= 0.10 * R * std::exp(-Far * Far);
				}
				// (its lap: where the cloth's last turn ends)
				const double Lap = std::fmod(A + 0.4 + 2.0 * Pi, 2.0 * Pi);
				Out += 0.05 * R * (Lap / (2.0 * Pi));
				const double End = (0.5 * Long - std::fabs(X)) / (0.35 * R);
				return Out * (End < 1.0 ? 0.90 + 0.10 * std::sqrt(std::max(0.0, End * (2.0 - End))) : 1.0);
			};
			const auto Place = [&](double X, double A, double Rr)
			{
				const double Droop = Sag * std::cos(X / Long * 2.0 * Pi);
				return V3(X, std::cos(A) * Rr, std::max(std::sin(A) * Rr, -0.90 * R) + 0.90 * R + Droop * 0.3);
			};
			const V3 Middle(0.0, 0.0, 0.9 * R);
			const uint32_t First = static_cast<uint32_t>(M.P.size());
			M.Sheet(Along + 1, Round + 1, [&](int I, int J)
			{
				const double X = (static_cast<double>(I) / Along - 0.5) * Long, A = 2.0 * Pi * (J % Round) / Round + 0.0;
				// (dark under it, where it lies on the plate)
				const double Low = std::clamp(0.5 + 0.5 * std::sin(A), 0.0, 1.0);
				M.Add(Place(X, A, Size(X, A)), Cloth.By((0.55 + 0.45 * std::sqrt(Low)) * (1.0 + 0.10 * Waves(X * 9.0, A * 2.0, Off + 3.0))), LandArmour::Cloth);
			}, Middle);
			M.Seam(First, Along + 1, Round + 1);
			// (its ends: the turns of the cloth, seen as rings)
			for (const double Side : { -1.0, 1.0 })
			{
				const int Rings = 7;
				M.Sheet(Round + 1, Rings, [&](int I, int J)
				{
					const double A = 2.0 * Pi * (I % Round) / Round, Share = 1.0 - static_cast<double>(J) / (Rings - 1);
					const double Turn = J % 2 ? -1.0 : 0.0;
					const V3 Rim = Place(Side * Long * 0.5, A, Size(Side * Long * 0.5, A));
					const V3 Hub(Side * Long * 0.5, 0.0, 0.9 * R);
					V3 Q = Hub + (Rim - Hub) * std::max(Share, 0.02);
					Q.X += Side * (Turn * 0.012 + (1.0 - Share) * 0.010);
					M.Add(Q, Cloth.By(Turn < 0.0 ? 0.42 : 0.86), LandArmour::Cloth);
				}, V3(0.0, 0.0, 0.9 * R));
			}
			for (const double S : At)
			{
				const uint32_t From = static_cast<uint32_t>(M.P.size());
				M.Sheet(4, Round + 1, [&](int I, int J)
				{
					const double A = 2.0 * Pi * (J % Round) / Round;
					const double X = S + (I < 2 ? -0.017 : 0.017);
					const double Rr = Size(X, A) + (I == 0 || I == 3 ? -0.004 : 0.006);
					M.Add(Place(X, A, Rr), Strap.By(0.6 + 0.4 * std::clamp(0.5 + 0.5 * std::sin(A), 0.0, 1.0)), LandArmour::Cloth);
				}, Middle);
				M.Seam(From, 4, Round + 1);
			}
		}

		void MakePack(Maker& M, const V3& Half, const Rgb& Cloth, const Rgb& Strap, Dice& D)
		{
			const double Off = D.In(0.0, 20.0);
			const V3 Middle(0.0, 0.0, Half.Z);
			const double Round = 0.42 * std::min({ Half.X, Half.Y, Half.Z });
			M.Rounded(Middle, Half, Round, 8, Cloth, LandArmour::Cloth, [&](int, double, double, V3& At, Rgb& Own)
			{
				const double Low = std::clamp((At.Z / Half.Z + 1.0) * 0.5, 0.0, 1.0);
				const double Bulge = 1.0 + 0.10 * Waves(At.X * 14.0, At.Y * 13.0 + At.Z * 9.0, Off);
				At = V3(At.X * Bulge * (1.06 - 0.12 * Low), At.Y * Bulge * (1.06 - 0.12 * Low), At.Z);
				Own = Own.By((0.55 + 0.45 * std::sqrt(Low)) * (1.0 + 0.08 * Waves(At.X * 20.0, At.Y * 17.0, Off + 5.0)));
			});
			for (const double S : { -0.45, 0.45 })
			{
				M.Rounded(V3(S * Half.X, 0.0, Half.Z), V3(0.015, Half.Y * 1.07, Half.Z * 1.02), 0.012, 3, Strap, LandArmour::Cloth, [](int, double, double, V3&, Rgb&) {});
			}
			// (its flap's roll on top)
			M.Rounded(V3(0.0, Half.Y * 0.2, Half.Z * 1.98), V3(Half.X * 0.86, Half.Y * 0.36, 0.035), 0.030, 5, Cloth.By(0.92), LandArmour::Cloth, [](int, double, double, V3&, Rgb&) {});
		}

		void MakeCrate(Maker& M, const V3& Half, const Rgb& Wood, Dice& D)
		{
			const double Thick = 0.011, Gap = 0.004;
			const auto Plank = [&](const V3& At, const V3& H)
			{
				M.Box(At, H, Wood.By(D.In(0.78, 1.14)), LandArmour::Wood);
			};
			// (dark inside, seen between the planks)
			M.Box(V3(0.0, 0.0, Half.Z), V3(Half.X - 2.0 * Thick, Half.Y - 2.0 * Thick, Half.Z - Thick), { 22, 18, 14 }, LandArmour::Wood);
			const int High = std::max(2, static_cast<int>(std::lround(Half.Z * 2.0 / 0.11))), Over = std::max(3, static_cast<int>(std::lround(Half.Y * 2.0 / 0.11)));
			const double Hz = Half.Z / High, Hy = Half.Y / Over;
			for (int K = 0; K < High; ++K)
			{
				const double Z = Hz * (2 * K + 1);
				for (const double S : { -1.0, 1.0 })
				{
					Plank(V3(0.0, S * (Half.Y - Thick), Z), V3(Half.X, Thick, Hz - Gap));
					Plank(V3(S * (Half.X - Thick), 0.0, Z), V3(Thick, Half.Y - 2.0 * Thick, Hz - Gap));
				}
			}
			for (int K = 0; K < Over; ++K)
			{
				Plank(V3(0.0, -Half.Y + Hy * (2 * K + 1), 2.0 * Half.Z - Thick * 0.2), V3(Half.X, Hy - Gap, Thick));
			}
			for (const double S : { -1.0, 1.0 })
			{
				for (const double Y : { -1.0, 1.0 })
				{
					Plank(V3(S * (Half.X + Thick), Y * (Half.Y - 0.035), Half.Z), V3(Thick, 0.030, Half.Z * 0.98));
				}
				Plank(V3(S * (Half.X + Thick), 0.0, Half.Z * 1.25), V3(Thick * 1.2, Half.Y * 0.45, 0.022));
				Plank(V3(S * Half.X * 0.62, 0.0, 2.0 * Half.Z + Thick), V3(0.035, Half.Y, Thick));
			}
		}

		/** A 20 litre fuel can on its foot: x its thin way. */
		void MakeCan(Maker& M, const Rgb& Paint)
		{
			const V3 Half(0.082, 0.172, 0.222);
			M.Rounded(V3(0.0, 0.0, Half.Z), Half, 0.030, 14, Paint, LandArmour::Coat, [&](int Ax, double A, double B, V3& At, Rgb& Own)
			{
				// (the cross pressed into its two flat sides)
				if (Ax == 0 && std::fabs(A) < 0.78 && std::fabs(B) < 0.78)
				{
					const double Off = std::min(std::fabs(A - B), std::fabs(A + B));
					if (Off < 0.20)
					{
						At.X *= 0.89;
						Own = Own.By(0.80);
					}
				}
				Own = Own.By(0.62 + 0.38 * std::sqrt(std::clamp((At.Z / Half.Z + 1.0) * 0.5, 0.0, 1.0)));
			});
			for (const double X : { -0.045, 0.0, 0.045 })
			{
				M.Box(V3(X, 0.035, 2.0 * Half.Z + 0.030), V3(0.009, 0.085, 0.009), Paint.By(0.9), LandArmour::Coat);
			}
			for (const double Y : { -0.045, 0.115 })
			{
				M.Box(V3(0.0, Y, 2.0 * Half.Z + 0.014), V3(0.054, 0.009, 0.020), Paint.By(0.85), LandArmour::Coat);
			}
			M.Rounded(V3(0.0, -0.115, 2.0 * Half.Z + 0.018), V3(0.030, 0.034, 0.024), 0.012, 4, Paint.By(0.8), LandArmour::Coat, [](int, double, double, V3&, Rgb&) {});
		}

		/** Spare links of a track, a run of them along x, each Wide across y. */
		void MakeLinks(Maker& M, int Many, double Pitch, double Wide, Dice& D)
		{
			const Rgb Steel{ 62, 54, 47 };
			for (int K = 0; K < Many; ++K)
			{
				const double X = (K - (Many - 1) * 0.5) * Pitch;
				const Rgb Own = Near(Steel, D, 0.14);
				const double Hx = Pitch * 0.5 - 0.008, Hy = Wide * 0.5;
				M.Box(V3(X, 0.0, 0.018), V3(Hx, Hy, 0.014), Own, LandArmour::Track);
				// (the bars that bite the ground, the pin's knuckles and the horn that runs between the wheels)
				M.Box(V3(X, 0.0, 0.040), V3(0.012, Hy * 0.96, 0.012), Own.By(1.05), LandArmour::Track);
				M.Box(V3(X - Hx * 0.72, 0.0, 0.036), V3(0.009, Hy * 0.92, 0.008), Own.By(0.95), LandArmour::Track);
				for (int J = -2; J <= 2; ++J)
				{
					M.Box(V3(X + Hx + 0.004, J * Wide * 0.2 + (K % 2 ? 0.0 : 0.02), 0.020), V3(0.013, Wide * 0.07, 0.015), Own.By(0.88), LandArmour::Track);
				}
				M.Box(V3(X, Hy * 0.36, 0.062), V3(0.030, 0.014, 0.030), Own.By(0.9), LandArmour::Track);
				M.Box(V3(X, -Hy * 0.36, 0.062), V3(0.030, 0.014, 0.030), Own.By(0.9), LandArmour::Track);
			}
			M.Box(V3(0.0, Wide * 0.18, 0.058), V3(Many * Pitch * 0.5 + 0.02, 0.012, 0.005), Steel.By(0.8), LandArmour::Track);
		}
	}

	void Rack::Look(View& V, const std::vector<int>& From, const V3& Right, const V3& Up, const V3& Out) const
	{
		V.Right = Right;
		V.Up = Up;
		V.Out = Out;
		double Hi[2] = { -1e9, -1e9 };
		V.Lo[0] = V.Lo[1] = 1e9;
		for (const int B : From)
		{
			const LandKit::Body& Bo = Model->Bodies[static_cast<size_t>(B)];
			for (size_t K = 0; K < Bo.Near.Count(); ++K)
			{
				const V3 P = V3(Bo.Near.Points[K * 3], Bo.Near.Points[K * 3 + 1], Bo.Near.Points[K * 3 + 2]) + Bo.Pivot;
				const double Q[2] = { P.Dot(Right), P.Dot(Up) };
				for (int I = 0; I < 2; ++I)
				{
					V.Lo[I] = std::min(V.Lo[I], Q[I]);
					Hi[I] = std::max(Hi[I], Q[I]);
				}
			}
		}
		if (V.Lo[0] > Hi[0])
		{
			V.Cols = V.Rows = 0;
			return;
		}
		V.Cols = std::min(400, static_cast<int>((Hi[0] - V.Lo[0]) / Cell) + 1);
		V.Rows = std::min(400, static_cast<int>((Hi[1] - V.Lo[1]) / Cell) + 1);
		V.Far.assign(static_cast<size_t>(V.Cols) * static_cast<size_t>(V.Rows), Nothing);
		V.Shut.assign(V.Far.size(), 0);
		const auto Put = [&V](int C, int R, double Z)
		{
			if (C >= 0 && R >= 0 && C < V.Cols && R < V.Rows)
			{
				float& F = V.Far[static_cast<size_t>(R) * static_cast<size_t>(V.Cols) + static_cast<size_t>(C)];
				F = std::max(F, static_cast<float>(Z));
			}
		};
		for (const int B : From)
		{
			const LandKit::Body& Bo = Model->Bodies[static_cast<size_t>(B)];
			for (size_t T = 0; T + 2 < Bo.Near.Triangles.size(); T += 3)
			{
				double U[3], W[3], Z[3];
				for (size_t I = 0; I < 3; ++I)
				{
					const size_t K = Bo.Near.Triangles[T + I];
					const V3 P = V3(Bo.Near.Points[K * 3], Bo.Near.Points[K * 3 + 1], Bo.Near.Points[K * 3 + 2]) + Bo.Pivot;
					U[I] = (P.Dot(Right) - V.Lo[0]) / Cell;
					W[I] = (P.Dot(Up) - V.Lo[1]) / Cell;
					Z[I] = P.Dot(Out);
					Put(static_cast<int>(U[I]), static_cast<int>(W[I]), Z[I]);
				}
				const double Det = (U[1] - U[0]) * (W[2] - W[0]) - (U[2] - U[0]) * (W[1] - W[0]);
				if (std::fabs(Det) < 1e-9)
				{
					continue;
				}
				const int C0 = static_cast<int>(std::floor(std::min({ U[0], U[1], U[2] }))), C1 = static_cast<int>(std::ceil(std::max({ U[0], U[1], U[2] })));
				const int R0 = static_cast<int>(std::floor(std::min({ W[0], W[1], W[2] }))), R1 = static_cast<int>(std::ceil(std::max({ W[0], W[1], W[2] })));
				for (int R = R0; R <= R1; ++R)
				{
					for (int C = C0; C <= C1; ++C)
					{
						const double X = C + 0.5, Y = R + 0.5;
						const double A = ((X - U[0]) * (W[2] - W[0]) - (U[2] - U[0]) * (Y - W[0])) / Det;
						const double E = ((U[1] - U[0]) * (Y - W[0]) - (X - U[0]) * (W[1] - W[0])) / Det;
						if (A >= -1e-6 && E >= -1e-6 && A + E <= 1.0 + 1e-6)
						{
							Put(C, R, Z[0] + (Z[1] - Z[0]) * A + (Z[2] - Z[0]) * E);
						}
					}
				}
			}
		}
	}

	void Rack::Shut(View& V, const V3& Middle, double Radius) const
	{
		const double U = (Middle.Dot(V.Right) - V.Lo[0]) / Cell, W = (Middle.Dot(V.Up) - V.Lo[1]) / Cell, R = Radius / Cell;
		for (int J = std::max(0, static_cast<int>(W - R)); J < std::min(V.Rows, static_cast<int>(W + R) + 2); ++J)
		{
			for (int I = std::max(0, static_cast<int>(U - R)); I < std::min(V.Cols, static_cast<int>(U + R) + 2); ++I)
			{
				if ((I + 0.5 - U) * (I + 0.5 - U) + (J + 0.5 - W) * (J + 0.5 - W) <= R * R)
				{
					V.Shut[static_cast<size_t>(J) * static_cast<size_t>(V.Cols) + static_cast<size_t>(I)] = 1;
				}
			}
		}
	}

	Rack::Rack(const LandKit::Model& M) : Model(&M)
	{
		if (M.Kind == "gun" || M.Kind == "bike" || M.Kind == "prop")
		{
			return;
		}
		for (size_t B = 0; B < M.Bodies.size(); ++B)
		{
			const LandKit::Body& Bo = M.Bodies[B];
			if (Bo.Name == "hull" || (M.Hull >= 0 && Bo.Part == M.Hull))
			{
				HullBody = static_cast<int>(B);
			}
			if (M.Turret >= 0 && Bo.Part == M.Turret && Bo.Name == "turret")
			{
				TurretBody = static_cast<int>(B);
			}
		}
		if (HullBody < 0)
		{
			return;
		}
		// Whose each body is: the turret's and what hangs on it, or the hull's.
		std::vector<int> OnHull, OnTurret, Guns;
		const auto Hangs = [&M](int B, int On)
		{
			for (int K = B, Deep = 0; K >= 0 && Deep < 32; K = M.Bodies[static_cast<size_t>(K)].Parent, ++Deep)
			{
				if (K == On)
				{
					return true;
				}
			}
			return false;
		};
		for (size_t B = 0; B < M.Bodies.size(); ++B)
		{
			const LandKit::Body& Bo = M.Bodies[B];
			const int I = static_cast<int>(B);
			if (Bo.Near.Triangles.empty() || Bo.Name == "aerial")
			{
				continue;
			}
			const bool bGun = Bo.Part == M.Gun || Bo.Part == M.Barrel || Bo.Name == "gun" || Bo.Name == "barrel";
			if (TurretBody >= 0 && Hangs(I, TurretBody))
			{
				(bGun ? Guns : OnTurret).push_back(I);
			}
			else if (bGun)
			{
				Guns.push_back(I);
			}
			else if (!Bo.bTrack && std::find(M.Wheels.begin(), M.Wheels.end(), Bo.Part) == M.Wheels.end())
			{
				OnHull.push_back(I);
			}
			if (Bo.bTrack)
			{
				double Lo = 1e9, Hi = -1e9;
				for (size_t K = 0; K < Bo.Near.Count(); ++K)
				{
					Lo = std::min(Lo, static_cast<double>(Bo.Near.Points[K * 3 + 1]));
					Hi = std::max(Hi, static_cast<double>(Bo.Near.Points[K * 3 + 1]));
				}
				LinkWide = std::clamp(Hi - Lo, 0.24, 0.58);
			}
		}
		const V3 X(1.0, 0.0, 0.0), Y(0.0, 1.0, 0.0), Z(0.0, 0.0, 1.0);
		Look(Deck, OnHull, X, Y, Z);
		Look(Nose, OnHull, Y, Z, X);
		Look(Tail, OnHull, Y, Z, X * -1.0);
		Deck.Body = Nose.Body = Tail.Body = HullBody;
		if (TurretBody >= 0)
		{
			Look(Back, OnTurret, Y, Z, X * -1.0);
			Look(SideL, OnTurret, X, Z, Y * -1.0);
			Look(SideR, OnTurret, X, Z, Y);
			Back.Body = SideL.Body = SideR.Body = TurretBody;
			Pivot = M.Bodies[static_cast<size_t>(TurretBody)].Pivot;
			for (const int B : OnTurret)
			{
				const LandKit::Body& Bo = M.Bodies[static_cast<size_t>(B)];
				for (size_t K = 0; K < Bo.Near.Count(); ++K)
				{
					const double Px = Bo.Near.Points[K * 3] + Bo.Pivot.X - Pivot.X, Py = Bo.Near.Points[K * 3 + 1] + Bo.Pivot.Y - Pivot.Y;
					Swing = std::max(Swing, std::sqrt(Px * Px + Py * Py));
				}
			}
			// (only the part of her barrel that comes over her own deck when she lays it over her tail)
			const double Reach = Pivot.X - Deck.Lo[0] + 0.25;
			for (const int B : Guns)
			{
				const LandKit::Body& Bo = M.Bodies[static_cast<size_t>(B)];
				for (size_t K = 0; K < Bo.Near.Count(); ++K)
				{
					const double Px = Bo.Near.Points[K * 3] + Bo.Pivot.X - Pivot.X;
					if (Px > Swing && Px < Reach)
					{
						GunLow = std::min(GunLow, static_cast<double>(Bo.Near.Points[K * 3 + 2]) + Bo.Pivot.Z);
					}
				}
			}
			for (int J = 0; J < Deck.Rows; ++J)
			{
				for (int I = 0; I < Deck.Cols; ++I)
				{
					const double Px = Deck.Lo[0] + (I + 0.5) * Cell - Pivot.X, Py = Deck.Lo[1] + (J + 0.5) * Cell - Pivot.Y, R = std::sqrt(Px * Px + Py * Py);
					if (R > Swing - 0.05 && R < Swing + 0.35)
					{
						DeckUnder = std::max(DeckUnder, static_cast<double>(Deck.Far[static_cast<size_t>(J) * static_cast<size_t>(Deck.Cols) + static_cast<size_t>(I)]));
					}
				}
			}
			Shut(Deck, Pivot, Swing + 0.05);
		}
		// Her hatches (each may swing open), her marks and what her exhaust blackens stay clear.
		for (const int Part : M.Hatches)
		{
			for (const LandKit::Body& Bo : M.Bodies)
			{
				if (Bo.Part != Part)
				{
					continue;
				}
				V3 Middle;
				double R = 0.0;
				for (size_t K = 0; K < Bo.Near.Count(); ++K)
				{
					Middle += V3(Bo.Near.Points[K * 3], Bo.Near.Points[K * 3 + 1], Bo.Near.Points[K * 3 + 2]) * (1.0 / static_cast<double>(Bo.Near.Count()));
				}
				for (size_t K = 0; K < Bo.Near.Count(); ++K)
				{
					R = std::max(R, (V3(Bo.Near.Points[K * 3], Bo.Near.Points[K * 3 + 1], Bo.Near.Points[K * 3 + 2]) - Middle).Length());
				}
				for (View* V : { &Deck, &Nose, &SideL, &SideR })
				{
					Shut(*V, Middle + Bo.Pivot, std::min(R, 0.6) + 0.10);
				}
			}
		}
		for (const std::vector<LandKit::Mark>* List : { &M.Marks, &M.Painted })
		{
			for (const LandKit::Mark& K : *List)
			{
				for (View* V : { &Deck, &Nose, &Tail, &Back, &SideL, &SideR })
				{
					if (K.Facing.Dot(V->Out) > 0.6)
					{
						Shut(*V, K.At, K.Radius + 0.06);
					}
				}
			}
		}
		const LandKit::Body& Hull = M.Bodies[static_cast<size_t>(HullBody)];
		for (size_t K = 0; K < Hull.Near.Smoke.size(); K += 3)
		{
			if (Hull.Near.Smoke[K] > 110)
			{
				const V3 P = V3(Hull.Near.Points[K * 3], Hull.Near.Points[K * 3 + 1], Hull.Near.Points[K * 3 + 2]) + Hull.Pivot;
				Shut(Deck, P, 0.07);
				Shut(Tail, P, 0.07);
			}
		}
	}

	Rack::Plate Rack::Fit(const View& V, const std::vector<uint8_t>& Taken, double U, double W, double HalfU, double HalfW, double Rough, double High) const
	{
		Plate Out;
		const int C0 = static_cast<int>(std::floor((U - HalfU - V.Lo[0]) / Cell)), C1 = static_cast<int>(std::floor((U + HalfU - V.Lo[0]) / Cell));
		const int R0 = static_cast<int>(std::floor((W - HalfW - V.Lo[1]) / Cell)), R1 = static_cast<int>(std::floor((W + HalfW - V.Lo[1]) / Cell));
		if (V.Cols == 0 || C0 < 0 || R0 < 0 || C1 >= V.Cols || R1 >= V.Rows)
		{
			return Out;
		}
		// The plane through what lies under it (least squares), then how far its cells stray from that.
		double S = 0, Su = 0, Sw = 0, Suu = 0, Sww = 0, Suw = 0, Sz = 0, Suz = 0, Swz = 0;
		int Cells = 0;
		const auto At = [&V](int C, int R) { return static_cast<size_t>(R) * static_cast<size_t>(V.Cols) + static_cast<size_t>(C); };
		for (int R = R0; R <= R1; ++R)
		{
			for (int C = C0; C <= C1; ++C)
			{
				++Cells;
				const size_t K = At(C, R);
				if (Taken[K] || V.Shut[K])
				{
					return Out;
				}
				if (V.Far[K] <= Nothing * 0.5f)
				{
					continue;
				}
				const double A = V.Lo[0] + (C + 0.5) * Cell - U, B = V.Lo[1] + (R + 0.5) * Cell - W, Z = V.Far[K];
				S += 1; Su += A; Sw += B; Suu += A * A; Sww += B * B; Suw += A * B; Sz += Z; Suz += A * Z; Swz += B * Z;
			}
		}
		if (S < 0.97 * Cells || S < 6)
		{
			return Out;
		}
		const double D = S * (Suu * Sww - Suw * Suw) - Su * (Su * Sww - Suw * Sw) + Sw * (Su * Suw - Suu * Sw);
		if (std::fabs(D) < 1e-12)
		{
			return Out;
		}
		const double Z0 = (Sz * (Suu * Sww - Suw * Suw) - Su * (Suz * Sww - Suw * Swz) + Sw * (Suz * Suw - Suu * Swz)) / D;
		const double Gu = (S * (Suz * Sww - Swz * Suw) - Sz * (Su * Sww - Suw * Sw) + Sw * (Su * Swz - Suz * Sw)) / D;
		const double Gw = (S * (Suu * Swz - Suw * Suz) - Su * (Su * Swz - Suz * Sw) + Sz * (Su * Suw - Suu * Sw)) / D;
		double Most = -1e9;
		int Off = 0;
		for (int R = R0; R <= R1; ++R)
		{
			for (int C = C0; C <= C1; ++C)
			{
				const size_t K = At(C, R);
				if (V.Far[K] <= Nothing * 0.5f)
				{
					continue;
				}
				const double E = V.Far[K] - (Z0 + Gu * (V.Lo[0] + (C + 0.5) * Cell - U) + Gw * (V.Lo[1] + (R + 0.5) * Cell - W));
				Most = std::max(Most, E);
				Off += std::fabs(E) > Rough * 0.5 ? 1 : 0;
			}
		}
		if (Most > Rough || Off > Cells / 6)
		{
			return Out;
		}
		// Not down in a hole, nor shut in: what stands round it is no higher than it, on three sides of four at least.
		int Round = 0, Over = 0;
		const auto Ring = [&](int C, int R)
		{
			++Round;
			if (C >= 0 && R >= 0 && C < V.Cols && R < V.Rows && V.Far[At(C, R)] > Z0 + std::max(0.6 * High, 0.12))
			{
				++Over;
			}
		};
		for (int C = C0 - 3; C <= C1 + 3; ++C)
		{
			Ring(C, R0 - 3);
			Ring(C, R1 + 3);
		}
		for (int R = R0 - 3; R <= R1 + 3; ++R)
		{
			Ring(C0 - 3, R);
			Ring(C1 + 3, R);
		}
		if (Over * 100 > Round * 34)
		{
			return Out;
		}
		const V3 N = UnitOf(V.Out - V.Right * Gu - V.Up * Gw);
		Out.Out = N;
		Out.Right = UnitOf(V.Right + V.Out * Gu);
		Out.Up = N.Cross(Out.Right);
		if (Out.Up.Dot(V.Up) < 0.0)
		{
			Out.Up = Out.Up * -1.0;
		}
		Out.At = V.Right * U + V.Up * W + V.Out * Z0 + N * std::max(0.0, Most * 0.8);
		Out.bOk = true;
		return Out;
	}

	void Rack::Take(const View& V, std::vector<uint8_t>& Taken, double U, double W, double HalfU, double HalfW)
	{
		const int C0 = std::max(0, static_cast<int>((U - HalfU - V.Lo[0]) / Cell) - 1), C1 = std::min(V.Cols - 1, static_cast<int>((U + HalfU - V.Lo[0]) / Cell) + 1);
		const int R0 = std::max(0, static_cast<int>((W - HalfW - V.Lo[1]) / Cell) - 1), R1 = std::min(V.Rows - 1, static_cast<int>((W + HalfW - V.Lo[1]) / Cell) + 1);
		for (int R = R0; R <= R1; ++R)
		{
			for (int C = C0; C <= C1; ++C)
			{
				Taken[static_cast<size_t>(R) * static_cast<size_t>(V.Cols) + static_cast<size_t>(C)] = 1;
			}
		}
	}

	void Rack::Pack(uint32_t Seed, const std::string& Nation, std::vector<Load>& Out, std::vector<Thing>* Things) const
	{
		Out.clear();
		if (HullBody < 0)
		{
			return;
		}
		const LandKit::Model& M = *Model;
		const Habit H = HabitOf(Nation);
		Dice D(Seed ^ 0x6E624EB7u);
		const bool bTank = M.Kind == "tank";
		std::vector<uint8_t> OnDeck(Deck.Far.size(), 0), OnNose(Nose.Far.size(), 0), OnTail(Tail.Far.size(), 0), OnBack(Back.Far.size(), 0), OnL(SideL.Far.size(), 0), OnR(SideR.Far.size(), 0);

		const auto Lay = [&](const Maker& Made, const View& V, const Plate& P, const V3& Along, const V3& Across, Thing What)
		{
			Load* To = nullptr;
			for (Load& L : Out)
			{
				To = L.Body == V.Body ? &L : To;
			}
			if (!To)
			{
				Out.emplace_back();
				To = &Out.back();
				To->Body = V.Body;
			}
			const V3 From = P.At - M.Bodies[static_cast<size_t>(V.Body)].Pivot;
			const uint32_t First = static_cast<uint32_t>(To->Mesh.Soot.size());
			const bool bTurned = Along.Cross(Across).Dot(P.Out) < 0.0; // (a frame of the other hand: its faces wound the other way)
			for (size_t K = 0; K < Made.P.size(); ++K)
			{
				const V3 At = From + Along * Made.P[K].X + Across * Made.P[K].Y + P.Out * Made.P[K].Z;
				const V3 N = Along * Made.N[K].X + Across * Made.N[K].Y + P.Out * Made.N[K].Z;
				To->Mesh.Points.insert(To->Mesh.Points.end(), { static_cast<float>(At.X), static_cast<float>(At.Y), static_cast<float>(At.Z) });
				To->Mesh.Normals.insert(To->Mesh.Normals.end(), { static_cast<float>(N.X), static_cast<float>(N.Y), static_cast<float>(N.Z) });
				const auto Byte = [](double C) { return static_cast<uint8_t>(std::clamp(C, 0.0, 255.0) + 0.5); };
				To->Mesh.Colours.insert(To->Mesh.Colours.end(), { Byte(Made.C[K].R), Byte(Made.C[K].G), Byte(Made.C[K].B), 255 });
				To->Mesh.Soot.push_back(Made.Stuff[K] == LandArmour::Track ? 0.55f : 0.95f);
				To->Stuff.push_back(Made.Stuff[K]);
			}
			for (size_t K = 0; K + 2 < Made.T.size(); K += 3)
			{
				To->Mesh.Triangles.insert(To->Mesh.Triangles.end(), { First + Made.T[K], First + Made.T[K + (bTurned ? 2 : 1)], First + Made.T[K + (bTurned ? 1 : 2)] });
			}
			if (Things)
			{
				What.Body = V.Body;
				What.At = P.At + P.Out * (What.High * 0.5);
				Things->push_back(What);
			}
		};
		/** A thing Long by Wide by High somewhere in a window of a view, along its Right or (bTurn) its Up: true, laid. */
		const auto Try = [&](const View& V, std::vector<uint8_t>& Taken, const double (&Window)[4], int Goes, double Long, double Wide, double High, double Rough, bool bTurn,
			const Maker& Made, Thing::Sort What, double TopMost, double Reach, double Shy)
		{
			for (int G = 0; G < Goes; ++G)
			{
				const double U = D.In(Window[0], Window[1]), W = D.In(Window[2], Window[3]);
				const double Hu = 0.5 * (bTurn ? Wide : Long), Hw = 0.5 * (bTurn ? Long : Wide);
				const Plate P = Fit(V, Taken, U, W, Hu, Hw, Rough, High);
				if (!P.bOk || P.Out.Dot(V.Out) < Shy)
				{
					continue;
				}
				const V3 Top = P.At + P.Out * High;
				if (Top.Z > TopMost)
				{
					continue;
				}
				if (Reach > 0.0 && V.Body == TurretBody)
				{
					// (on the turret it swings with her: clear of what the hull stands up just outside her)
					const double Low = std::min(P.At.Z, Top.Z) - (std::fabs(P.Up.Z) * Hw + std::fabs(P.Right.Z) * Hu);
					if (Low < DeckUnder + 0.03 && std::sqrt((Top.X - Pivot.X) * (Top.X - Pivot.X) + (Top.Y - Pivot.Y) * (Top.Y - Pivot.Y)) > Swing - 0.05)
					{
						continue;
					}
				}
				const V3 Along = bTurn ? P.Up : P.Right, Across = bTurn ? P.Right : P.Up;
				Thing T;
				T.What = What;
				T.Long = Long;
				T.Wide = Wide;
				T.High = High;
				Lay(Made, V, P, Along, Across, T);
				Take(V, Taken, U, W, Hu, Hw);
				return true;
			}
			return false;
		};
		const auto Cloth = [&]() { return Near(H.Cloth[static_cast<size_t>(D.Of(static_cast<int>(H.Cloth.size())))], D, 0.16); };
		const auto Span = [](const View& V, double A, double B, double C, double E, double (&To)[4])
		{
			const double Wide = V.Cols * Cell, Tall = V.Rows * Cell;
			To[0] = V.Lo[0] + Wide * A;
			To[1] = V.Lo[0] + Wide * B;
			To[2] = V.Lo[1] + Tall * C;
			To[3] = V.Lo[1] + Tall * E;
		};
		double Window[4];

		if (!bTank)
		{
			// A lorry, a carrier or a car: at most two things, a roll on a wing or over the tail, a can or a pack behind.
			const int Many = D.Of(4) - 1;
			for (int K = 0; K < Many; ++K)
			{
				Maker Made;
				if (D.One() < 0.6)
				{
					const double Long = D.In(0.55, 0.85), R = D.In(0.075, 0.10);
					MakeRoll(Made, Long, R, Cloth(), H.Strap, D);
					Span(Deck, 0.60, 0.95, 0.0, 1.0, Window);
					Try(Deck, OnDeck, Window, 160, Long, 2.0 * R, 1.8 * R, 0.05, false, Made, Thing::Roll, 1.35, 0.0, 0.9);
				}
				else
				{
					MakeCan(Made, Near(H.Can, D, 0.10));
					Span(Deck, 0.0, 0.95, 0.0, 1.0, Window);
					Try(Deck, OnDeck, Window, 160, 0.17, 0.35, 0.47, 0.03, D.One() < 0.5, Made, Thing::Can, 1.45, 0.0, 0.96);
				}
			}
			return;
		}

		// How loaded this one is.
		const double Heap = std::pow(D.One(), 0.8);
		int Left = H.Least + static_cast<int>(std::lround((H.Most - H.Least) * Heap));

		// Spare links on the nose, the turret's sides or the glacis: more iron in front, and somewhere to keep them.
		if (D.One() < H.Links)
		{
			const double Pitch = std::clamp(LinkWide * 0.32, 0.10, 0.155);
			for (int Side = 0; Side < 3; ++Side)
			{
				if (Side > 0 && D.One() < 0.55)
				{
					continue;
				}
				const View& V = Side == 0 ? Nose : Side == 1 ? SideL : SideR;
				std::vector<uint8_t>& Taken = Side == 0 ? OnNose : Side == 1 ? OnL : OnR;
				if (V.Cols == 0)
				{
					continue;
				}
				for (int Many = 3 + D.Of(4); Many >= 2; --Many)
				{
					Maker Made;
					MakeLinks(Made, Many, Pitch, LinkWide, D);
					Span(V, 0.15, 0.85, 0.05, 0.95, Window);
					if (Try(V, Taken, Window, 60, Many * Pitch + 0.03, LinkWide, 0.09, 0.03, false, Made, Thing::Links, 1e9, 0.4, 0.34))
					{
						break;
					}
				}
			}
		}
		// The big tarpaulin: across the back of the turret, or over the engine.
		// (under her gun, should she lay it over her tail; a gun in a casemate never comes round, so nothing there is in its way)
		const double Clear = Swing < 0.8 ? 1e6 : std::min(GunLow - 0.05, 1e6);
		if (Left > 0 && D.One() < 0.8)
		{
			bool bLaid = false;
			for (double Long = D.In(1.0, 1.7); Long > 0.6 && !bLaid; Long *= 0.84)
			{
				const double R = D.In(0.085, 0.135);
				Maker Made;
				MakeRoll(Made, Long, R, Cloth(), H.Strap, D);
				if (Back.Cols > 0 && D.One() < 0.7)
				{
					Span(Back, 0.3, 0.7, 0.2, 0.9, Window);
					bLaid = Try(Back, OnBack, Window, 60, Long, 2.0 * R, 1.8 * R, 0.05, false, Made, Thing::Roll, 1e9, 0.4, 0.5);
				}
				if (!bLaid)
				{
					Span(Deck, 0.02, 0.55, 0.0, 1.0, Window);
					bLaid = Try(Deck, OnDeck, Window, 90, Long, 2.0 * R, 1.8 * R, 0.06, D.One() < 0.8, Made, Thing::Roll, Clear, 0.0, 0.85);
				}
			}
			Left -= bLaid ? 1 : 0;
		}
		for (; Left > 0; --Left)
		{
			Maker Made;
			const double Which = D.One();
			const bool bTurn = D.One() < 0.7;
			// (behind her drivers: nothing in front of their eyes, nor down on the curve of her nose)
			Span(Deck, 0.02, 0.62, 0.0, 1.0, Window);
			if (Which < H.Crates)
			{
				const V3 Half(D.In(0.22, 0.34), D.In(0.14, 0.20), D.In(0.09, 0.15));
				MakeCrate(Made, Half, Near({ 104, 86, 60 }, D, 0.16), D);
				Try(Deck, OnDeck, Window, 120, 2.0 * Half.X + 0.05, 2.0 * Half.Y, 2.0 * Half.Z + 0.03, 0.035, bTurn, Made, Thing::Crate, Clear, 0.0, 0.94);
			}
			else if (Which < H.Crates + 0.20)
			{
				const Rgb Paint = Near(H.Can, D, 0.14);
				MakeCan(Made, Paint);
				Try(Deck, OnDeck, Window, 120, 0.17, 0.35, 0.47, 0.03, bTurn, Made, Thing::Can, Clear, 0.0, 0.96);
			}
			else if (Which < H.Crates + 0.45)
			{
				const V3 Half(D.In(0.15, 0.21), D.In(0.11, 0.15), D.In(0.10, 0.15));
				MakePack(Made, Half, Cloth(), H.Strap, D);
				bool bLaid = false;
				if (Back.Cols > 0 && D.One() < 0.35)
				{
					double On[4];
					Span(Back, 0.1, 0.9, 0.15, 0.95, On);
					bLaid = Try(Back, OnBack, On, 40, 2.0 * Half.X, 2.0 * Half.Y, 2.0 * Half.Z, 0.05, false, Made, Thing::Pack, 1e9, 0.4, 0.6);
				}
				if (!bLaid)
				{
					Try(Deck, OnDeck, Window, 120, 2.0 * Half.X, 2.0 * Half.Y, 2.0 * Half.Z, 0.05, bTurn, Made, Thing::Pack, Clear, 0.0, 0.88);
				}
			}
			else
			{
				const double Long = D.In(0.50, 0.95), R = D.In(0.07, 0.105);
				MakeRoll(Made, Long, R, Cloth(), H.Strap, D);
				Try(Deck, OnDeck, Window, 120, Long, 2.0 * R, 1.8 * R, 0.05, bTurn, Made, Thing::Roll, Clear, 0.0, 0.85);
			}
		}
	}
}
