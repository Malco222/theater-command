#include "Battle/AirShore.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace AirShore
{
	Land::Land(const std::vector<std::vector<Pt>>& Rings)
	{
		for (const std::vector<Pt>& Ring : Rings)
		{
			// (a ring of under three points, or with a point that is no number, is left out whole, as BoardLand leaves it out)
			if (Ring.size() < 3 || std::any_of(Ring.begin(), Ring.end(), [](const Pt& P) { return !std::isfinite(P.first) || !std::isfinite(P.second); }))
			{
				continue;
			}
			const int32_t Of = static_cast<int32_t>(Kept.size());
			for (size_t K = 0; K < Ring.size(); ++K)
			{
				const Pt& A = Ring[K];
				const Pt& B = Ring[(K + 1) % Ring.size()];
				if (A.second != B.second)
				{
					Edges.push_back({ A.first, A.second, B.first, B.second, Of });
				}
			}
			Kept.push_back(Ring);
		}
	}

	static double Crossing(double X0, double Y0, double X1, double Y1, double Y)
	{
		return X0 + (Y - Y0) / (Y1 - Y0) * (X1 - X0);
	}

	void Land::Runs(const std::vector<int32_t>& Among, double Y, std::vector<Run>& Out) const
	{
		struct Hit
		{
			int32_t Ring = 0;
			double X = 0.0;
			int32_t Side = 0;
		};
		std::vector<Hit> Hits;
		for (const int32_t K : Among)
		{
			const Side& E = Edges[static_cast<size_t>(K)];
			if ((E.Y0 > Y) != (E.Y1 > Y))
			{
				Hits.push_back({ E.Ring, Crossing(E.X0, E.Y0, E.X1, E.Y1, Y), K });
			}
		}
		std::sort(Hits.begin(), Hits.end(), [](const Hit& A, const Hit& B) { return A.Ring != B.Ring ? A.Ring < B.Ring : A.X != B.X ? A.X < B.X : A.Side < B.Side; });
		std::vector<Run> All;
		for (size_t K = 0; K + 1 < Hits.size(); K += 2) // (a closed ring crosses a level line an even number of times)
		{
			All.push_back({ Hits[K].X, Hits[K + 1].X, Hits[K].Side, Hits[K + 1].Side });
		}
		std::sort(All.begin(), All.end(), [](const Run& A, const Run& B) { return A.From < B.From; });
		Out.clear();
		for (const Run& R : All)
		{
			if (!Out.empty() && R.From <= Out.back().To)
			{
				if (R.To > Out.back().To)
				{
					Out.back().To = R.To;
					Out.back().Right = R.Right;
				}
				continue;
			}
			Out.push_back(R);
		}
	}

	Sheet Land::Lay(const Box& Whole, const Box* Hole, double Cell) const
	{
		Sheet Out;
		const int NX = std::max(1, static_cast<int>(std::lround((Whole.X1 - Whole.X0) / Cell))), NY = std::max(1, static_cast<int>(std::lround((Whole.Y1 - Whole.Y0) / Cell)));
		auto XAt = [&](int I) { return I == NX ? Whole.X1 : Whole.X0 + (Whole.X1 - Whole.X0) * I / NX; };
		auto YAt = [&](int J) { return J == NY ? Whole.Y1 : Whole.Y0 + (Whole.Y1 - Whole.Y0) * J / NY; };
		auto Point = [&Out](double X, double Y)
		{
			Out.At.emplace_back(X, Y);
			return static_cast<int32_t>(Out.At.size() - 1);
		};
		// (from the south-west, south-east, north-east, north-west; a side of no length gives one triangle)
		auto Four = [&](double AX, double BX, double Y0, double CX, double DX, double Y1)
		{
			const bool bLow = BX - AX > 1.0e-6, bHigh = CX - DX > 1.0e-6;
			if ((!bLow && !bHigh) || Y1 - Y0 <= 1.0e-6)
			{
				return;
			}
			const int32_t A = Point(AX, Y0), B = bLow ? Point(BX, Y0) : A, C = Point(CX, Y1), D = bHigh ? Point(DX, Y1) : C;
			if (bLow)
			{
				Out.Tris.insert(Out.Tris.end(), { A, B, C });
			}
			if (bHigh)
			{
				Out.Tris.insert(Out.Tris.end(), { A, C, D });
			}
		};
		std::vector<int32_t> Row, Here;
		std::vector<double> Cuts;
		std::vector<Run> Along;
		for (int J = 0; J < NY; ++J)
		{
			const double Y0 = YAt(J), Y1 = YAt(J + 1);
			Row.clear();
			for (size_t K = 0; K < Edges.size(); ++K)
			{
				const Side& E = Edges[K];
				if (std::min(E.Y0, E.Y1) < Y1 && std::max(E.Y0, E.Y1) > Y0)
				{
					Row.push_back(static_cast<int32_t>(K));
				}
			}
			std::vector<Run> Middle;
			Runs(Row, (Y0 + Y1) * 0.5, Middle);
			for (int I = 0; I < NX; ++I)
			{
				const double X0 = XAt(I), X1 = XAt(I + 1), MX = (X0 + X1) * 0.5, MY = (Y0 + Y1) * 0.5;
				if (Hole && MX >= Hole->X0 && MX <= Hole->X1 && MY >= Hole->Y0 && MY <= Hole->Y1)
				{
					continue;
				}
				// The sides that come into this square: none, and it is land or water whole.
				Here.clear();
				Cuts.assign({ Y0, Y1 });
				for (const int32_t K : Row)
				{
					const Side& E = Edges[static_cast<size_t>(K)];
					if (std::max(E.X0, E.X1) <= X0 || std::min(E.X0, E.X1) >= X1)
					{
						continue;
					}
					Here.push_back(K);
					// (where it begins and ends, and where it goes in and out at the square's west and east)
					for (const double Y : { E.Y0, E.Y1 })
					{
						if (Y > Y0 && Y < Y1)
						{
							Cuts.push_back(Y);
						}
					}
					for (const double X : { X0, X1 })
					{
						if ((E.X0 > X) != (E.X1 > X))
						{
							const double Y = E.Y0 + (X - E.X0) / (E.X1 - E.X0) * (E.Y1 - E.Y0);
							if (Y > Y0 && Y < Y1)
							{
								Cuts.push_back(Y);
							}
						}
					}
				}
				if (Here.empty())
				{
					if (std::any_of(Middle.begin(), Middle.end(), [MX](const Run& R) { return R.From <= MX && R.To >= MX; }))
					{
						Four(X0, X1, Y0, X1, X0, Y1);
					}
					continue;
				}
				// In level slices, no side beginning or ending within one: each stretch of land in it a trapezium.
				std::sort(Cuts.begin(), Cuts.end());
				for (size_t S = 0; S + 1 < Cuts.size(); ++S)
				{
					const double Low = Cuts[S], High = Cuts[S + 1];
					if (High - Low <= 1.0e-6)
					{
						continue;
					}
					Runs(Row, (Low + High) * 0.5, Along);
					for (const Run& R : Along)
					{
						if (R.To <= X0 || R.From >= X1)
						{
							continue;
						}
						auto At = [&](int32_t Which, double Y)
						{
							const Side& E = Edges[static_cast<size_t>(Which)];
							return std::clamp(Crossing(E.X0, E.Y0, E.X1, E.Y1, Y), X0, X1);
						};
						// (a stretch that comes in from the next square, or goes on into it, does so all through the slice)
						const bool bIn = R.From <= X0, bOn = R.To >= X1;
						const double L0 = bIn ? X0 : At(R.Left, Low), L1 = bIn ? X0 : At(R.Left, High);
						const double R0 = bOn ? X1 : At(R.Right, Low), R1 = bOn ? X1 : At(R.Right, High);
						Four(L0, std::max(L0, R0), Low, std::max(L1, R1), L1, High);
					}
				}
			}
		}
		return Out;
	}

	Edge Land::Shore(double X, double Y, double Reach, double Beach, const Pt Quay[2], double Near) const
	{
		Edge Out;
		const double QX = Quay[1].first - Quay[0].first, QY = Quay[1].second - Quay[0].second, QL = std::hypot(QX, QY);
		auto OnQuay = [&](const Pt& A, const Pt& B)
		{
			if (QL <= 0.0)
			{
				return false;
			}
			for (const Pt& P : { A, B })
			{
				const double DX = P.first - Quay[0].first, DY = P.second - Quay[0].second;
				const double T = (DX * QX + DY * QY) / QL, Off = std::fabs(DX * QY - DY * QX) / QL;
				if (Off > Near || T < -Near || T > QL + Near)
				{
					return false;
				}
			}
			return true;
		};
		for (size_t R = 0; R < Kept.size(); ++R)
		{
			const std::vector<Pt>& Ring = Kept[R];
			const size_t N = Ring.size();
			double Area = 0.0;
			for (size_t K = 0; K < N; ++K)
			{
				Area += Ring[K].first * Ring[(K + 1) % N].second - Ring[(K + 1) % N].first * Ring[K].second;
			}
			// (an anticlockwise ring has its land on the left of the way round, so the water is on the right)
			const double Way = Area >= 0.0 ? 1.0 : -1.0;
			auto AwayOf = [&](size_t K)
			{
				const Pt& A = Ring[K % N];
				const Pt& B = Ring[(K + 1) % N];
				const double DX = B.first - A.first, DY = B.second - A.second, L = std::hypot(DX, DY);
				return L > 0.0 ? Pt(Way * DY / L, -Way * DX / L) : Pt(0.0, 0.0);
			};
			for (size_t K = 0; K < N; ++K)
			{
				const Pt& A = Ring[K];
				const Pt& B = Ring[(K + 1) % N];
				const double DX = B.first - A.first, DY = B.second - A.second, L2 = DX * DX + DY * DY;
				if (L2 <= 0.0)
				{
					continue;
				}
				const double T = std::clamp(((X - A.first) * DX + (Y - A.second) * DY) / L2, 0.0, 1.0);
				if (std::hypot(A.first + DX * T - X, A.second + DY * T - Y) > Reach)
				{
					continue;
				}
				// (a side is a face of its own: its foot leans half way to its neighbours' at either end, so that a bay's many
				// short sides make one round beach, and a wall's corner stays a corner)
				const bool bWall = OnQuay(A, B);
				const Pt Mine = AwayOf(K);
				for (int End = 0; End < 2; ++End)
				{
					const Pt& P = End ? B : A;
					const Pt Next = End ? AwayOf(K + 1) : AwayOf(K + N - 1);
					Pt Lean(Mine.first + Next.first, Mine.second + Next.second);
					const double Long = std::hypot(Lean.first, Lean.second);
					Lean = Long > 0.6 ? Pt(Lean.first / Long, Lean.second / Long) : Mine;
					const Pt& Off = bWall ? Mine : Lean;
					Out.Top.push_back(P);
					Out.Foot.emplace_back(P.first + Off.first * (bWall ? 0.0 : Beach), P.second + Off.second * (bWall ? 0.0 : Beach));
					Out.Away.push_back(Off);
					Out.bJoined.push_back(End == 0 ? 1 : 0);
					Out.bQuay.push_back(bWall ? 1 : 0);
				}
			}
		}
		return Out;
	}

	std::vector<uint8_t> Land::Squares(double X0, double Y0, double Cell, int Cols, int Rows) const
	{
		std::vector<uint8_t> Out(static_cast<size_t>(std::max(Cols, 0)) * static_cast<size_t>(std::max(Rows, 0)), 0);
		std::vector<int32_t> Among;
		std::vector<Run> Along;
		for (size_t K = 0; K < Edges.size(); ++K)
		{
			if (std::min(Edges[K].Y0, Edges[K].Y1) < Y0 + Cell * Rows && std::max(Edges[K].Y0, Edges[K].Y1) > Y0)
			{
				Among.push_back(static_cast<int32_t>(K));
			}
		}
		for (int J = 0; J < Rows; ++J)
		{
			Runs(Among, Y0 + (J + 0.5) * Cell, Along);
			for (const Run& R : Along)
			{
				const int First = static_cast<int>(std::ceil(std::max(0.0, (R.From - X0) / Cell - 0.5))), Last = static_cast<int>(std::floor(std::min(Cols - 1.0, (R.To - X0) / Cell - 0.5)));
				for (int I = First; I <= Last; ++I)
				{
					Out[static_cast<size_t>(J) * static_cast<size_t>(Cols) + static_cast<size_t>(I)] = 1;
				}
			}
		}
		return Out;
	}

	std::vector<Load> OnTheQuay(const std::vector<std::vector<double>>& Yard)
	{
		constexpr int Shed = 0, Dock = 1, Apron = 2, Pier = 4, Crane = 6; // (harbours.ts KIND)
		constexpr uint32_t Bed = 0x4A453D, RailStrip = 0x3E3C38;
		static const uint32_t Wagons[] = { 0x4E3F34, 0x43474A, 0x5B5348, 0x3F4238 };
		static const uint32_t Goods[] = { 0x6A5B44, 0x5C4E3A, 0x4B5140, 0x55564C, 0x7A6648, 0x3C4344, 0x26241F };
		std::vector<Load> Out;
		for (const std::vector<double>& On : Yard)
		{
			const int Kind = On.size() < 8 ? -1 : static_cast<int>(On[7]);
			if (Kind != Apron && Kind != Pier)
			{
				continue;
			}
			const double Turn = On[6] * 3.14159265358979323846 / 180.0, AlongX = std::sin(Turn), AlongY = std::cos(Turn), RightX = AlongY, RightY = -AlongX;
			const double Half = On[3] * 0.5, Side = On[4] * 0.5, Deck = Kind == Apron ? On[2] + 0.3 : On[2] + On[5];
			// (its own dice, thrown in the order written: the same on every machine)
			uint32_t Seed = static_cast<uint32_t>(static_cast<int64_t>(std::llround(On[0] * 3.0 + On[1] * 7.0))) * 2654435761u + 12345u;
			auto Dice = [&Seed](double From, double To)
			{
				Seed = Seed * 1664525u + 1013904223u;
				return From + (To - From) * static_cast<double>(Seed >> 8) / 16777216.0;
			};
			// What stands here already, in this quay's own metres: along it and to its right.
			struct Taken
			{
				double From = 0.0, To = 0.0, Left = 0.0, Right = 0.0;
			};
			std::vector<Taken> Full;
			for (const std::vector<double>& By : Yard)
			{
				const int Other = By.size() < 8 ? -1 : static_cast<int>(By[7]);
				if (&By == &On || (Other != Shed && Other != Dock && Other != Crane && Other != Pier))
				{
					continue;
				}
				const double Off = (By[6] - On[6]) * 3.14159265358979323846 / 180.0, Clear = Other == Pier ? 4.0 : 1.5;
				const double Reach = (std::fabs(std::cos(Off)) * By[3] + std::fabs(std::sin(Off)) * By[4]) * 0.5 + Clear;
				const double Across = (std::fabs(std::sin(Off)) * By[3] + std::fabs(std::cos(Off)) * By[4]) * 0.5 + Clear;
				const double DX = By[0] - On[0], DY = By[1] - On[1], A = DX * AlongX + DY * AlongY, C = DX * RightX + DY * RightY;
				Full.push_back({ A - Reach, A + Reach, C - Across, C + Across });
			}
			auto Free = [&Full](double From, double To, double Left, double Right)
			{
				return std::none_of(Full.begin(), Full.end(), [&](const Taken& T) { return From < T.To && To > T.From && Left < T.Right && Right > T.Left; });
			};
			auto Put = [&](double Ahead, double Aside, double Long, double Wide, double Low, double Top, uint32_t Paint)
			{
				Out.push_back({ On[0] + AlongX * Ahead + RightX * Aside, On[1] + AlongY * Ahead + RightY * Aside, Long, Wide, Deck + Low, Deck + Top, On[6], Paint });
			};
			const bool bApron = Kind == Apron;
			// The rails: the cranes' own (their legs stand 7 m either side of 12 m from the water), and the railway's.
			std::vector<double> Tracks;
			if (bApron)
			{
				Put(0.0, -Side + 6.0, On[3] - 8.0, 1.1, 0.0, 0.05, RailStrip);
				Put(0.0, -Side + 20.0, On[3] - 8.0, 1.1, 0.0, 0.05, RailStrip);
				Tracks = { -Side + 25.5, -Side + 31.0 };
			}
			else
			{
				Tracks = { 10.4 };
			}
			for (const double Aside : Tracks)
			{
				Put(0.0, Aside, On[3] - (bApron ? 8.0 : 16.0), 3.2, 0.0, 0.05, Bed);
				// (strings of three to nine wagons, one kind mostly to a string)
				for (double A = -Half + 20.0; A < Half - 30.0; A += Dice(25.0, bApron ? 170.0 : 90.0))
				{
					const int Count = static_cast<int>(Dice(3.0, 9.99));
					const uint32_t Mostly = Wagons[static_cast<int>(Dice(0.0, 3.99))];
					for (int K = 0; K < Count && A < Half - 20.0; ++K, A += 10.2)
					{
						const uint32_t Own = Dice(0.0, 1.0) < 0.75 ? Mostly : Wagons[static_cast<int>(Dice(0.0, 3.99))];
						const double High = Dice(0.0, 1.0) < 0.55 ? 3.5 : 2.1; // (a van or an open truck)
						if (Free(A - 4.5, A + 4.5, Aside - 1.4, Aside + 1.4))
						{
							Put(A, Aside, 9.0, 2.7, 0.9, High, Own);
						}
					}
				}
			}
			// The goods: stacks of a few heaps each, in the rows left free.
			struct Row
			{
				double Middle = 0.0, Wide = 0.0, Every = 0.0;
			};
			std::vector<Row> Rows;
			if (bApron)
			{
				Rows = { { -Side + 13.0, 7.0, 46.0 }, { Side - 6.5, 9.0, 34.0 } };
			}
			else
			{
				Rows = { { -Side + 4.8, 5.0, 30.0 }, { Side - 4.4, 5.0, 30.0 } };
			}
			for (const Row& In : Rows)
			{
				for (double A = -Half + Dice(12.0, 12.0 + In.Every); A < Half - 14.0; A += In.Every * Dice(0.5, 1.6))
				{
					const uint32_t Kept = Goods[static_cast<int>(Dice(0.0, 6.99))];
					const int Heaps = static_cast<int>(Dice(1.0, 4.99));
					for (int K = 0; K < Heaps; ++K)
					{
						const double Long = Dice(2.4, 7.0), Wide = Dice(2.0, In.Wide * 0.62), Tall = Dice(1.1, 3.2);
						const double Ahead = A + K * 7.6 + Dice(-0.3, 0.3), Aside = In.Middle + Dice(-0.5, 0.5) * (In.Wide - Wide);
						if (Ahead + Long * 0.5 < Half - 3.0 && Free(Ahead - Long * 0.5, Ahead + Long * 0.5, Aside - Wide * 0.5, Aside + Wide * 0.5))
						{
							Put(Ahead, Aside, Long, Wide, 0.0, Tall, Kept);
						}
					}
				}
			}
		}
		return Out;
	}

	std::vector<Stone> Tipped(const std::vector<double>& Row)
	{
		constexpr int Mole = 5; // (harbours.ts KIND)
		std::vector<Stone> Out;
		if (Row.size() < 8 || static_cast<int>(Row[7]) != Mole || Row[3] < 1.0)
		{
			return Out;
		}
		const double Pi = 3.14159265358979323846, Turn = Row[6] * Pi / 180.0, AlongX = std::sin(Turn), AlongY = std::cos(Turn);
		const double Half = Row[3] * 0.5, Side = Row[4] * 0.5, High = std::max(Row[5], 1.0), Top = Row[2] + High, Slope = High * 1.7;
		// (its own dice, thrown in the order written: the same on every machine)
		uint32_t Seed = static_cast<uint32_t>(static_cast<int64_t>(std::llround(Row[0] * 5.0 + Row[1] * 11.0))) * 2654435761u + 12345u;
		auto Dice = [&Seed](double From, double To)
		{
			Seed = Seed * 1664525u + 1013904223u;
			return From + (To - From) * static_cast<double>(Seed >> 8) / 16777216.0;
		};
		struct Spot
		{
			double Ahead = 0.0, Aside = 0.0, Up = 0.0;
		};
		auto Lay = [&](const Spot& A, const Spot& B, const Spot& C, double Red, double Green, double Blue)
		{
			Stone S;
			const Spot* const Corner[3] = { &A, &B, &C };
			for (int K = 0; K < 3; ++K)
			{
				S.At[K][0] = Row[0] + AlongX * Corner[K]->Ahead + AlongY * Corner[K]->Aside;
				S.At[K][1] = Row[1] + AlongY * Corner[K]->Ahead - AlongX * Corner[K]->Aside;
				S.At[K][2] = Corner[K]->Up;
			}
			auto Byte = [](double V) { return static_cast<uint32_t>(std::clamp(std::lround(V), 0L, 255L)); };
			S.Paint = Byte(Red) << 16 | Byte(Green) << 8 | Byte(Blue);
			Out.push_back(S);
		};
		auto Rock = [&](const Spot& A, const Spot& B, const Spot& C)
		{
			// Dry stone pale and warm; what the waves wet, up to a metre and a half over the sea, dark, with weed at the foot.
			const double Up = (A.Up + B.Up + C.Up) / 3.0, Wet = std::clamp((Row[2] + 1.9 - Up) / 1.2, 0.0, 1.0);
			const double Shade = Dice(0.62, 1.12), Warm = Dice(-6.0, 6.0);
			const double Red = (118.0 + Warm) * (1.0 - Wet) + 52.0 * Wet, Green = 112.0 * (1.0 - Wet) + 56.0 * Wet, Blue = (102.0 - Warm) * (1.0 - Wet) + 46.0 * Wet;
			Lay(A, B, C, Red * Shade, Green * Shade, Blue * Shade);
		};
		constexpr int Rows = 4; // (the edge of the roadway, two rows of stones, and one under water)
		static const double Down[Rows] = { 0.0, 0.32, 0.66, 1.0 };
		// Row R of a line of stones down the slope, Aside and Ahead being where the slope starts and OutX, OutY its way.
		auto Stones = [&](double Ahead, double Aside, double OutAhead, double OutAside)
		{
			std::array<Spot, Rows> Line;
			for (int R = 0; R < Rows; ++R)
			{
				const double Far = Slope * Down[R] + (R > 0 ? Dice(-0.8, 0.8) : 0.0), Off = R > 0 ? Dice(-1.2, 1.2) : 0.0;
				Line[static_cast<size_t>(R)] = { Ahead + OutAhead * Far + OutAside * Off, Aside + OutAside * Far - OutAhead * Off,
					R == 0 ? Top : R == Rows - 1 ? Row[2] - 1.2 : Top - (High + 1.0) * Down[R] + Dice(-0.55, 0.75) };
			}
			return Line;
		};
		// Round the whole of it: one long side, an end, the other side, the other end, and back to the first.
		std::vector<std::array<Spot, Rows>> Round;
		const int Steps = std::max(2, static_cast<int>(std::lround(Row[3] / 4.5)));
		constexpr int Fan = 6;
		for (const double Way : { 1.0, -1.0 })
		{
			for (int K = 0; K <= Steps; ++K)
			{
				Round.push_back(Stones(Way * Half * (2.0 * K / Steps - 1.0), Way * Side, 0.0, Way));
			}
			for (int K = 1; K < Fan; ++K)
			{
				// (across the end, the slope turning with it)
				const double Part = static_cast<double>(K) / Fan, Angle = Part * Pi;
				Round.push_back(Stones(Way * Half, Way * Side * (1.0 - 2.0 * Part), Way * std::sin(Angle), Way * std::cos(Angle)));
			}
		}
		Round.push_back(Round.front());
		for (size_t K = 0; K + 1 < Round.size(); ++K)
		{
			for (size_t R = 0; R + 1 < static_cast<size_t>(Rows); ++R)
			{
				const Spot &A = Round[K][R], &B = Round[K + 1][R], &C = Round[K + 1][R + 1], &D = Round[K][R + 1];
				// (the seam runs either way, so no pattern shows)
				if (Dice(0.0, 1.0) < 0.5)
				{
					Rock(A, B, C);
					Rock(A, C, D);
				}
				else
				{
					Rock(A, B, D);
					Rock(B, C, D);
				}
			}
		}
		// The roadway, cast in lengths of twelve metres or so, each its own shade of old concrete.
		const int Casts = std::max(1, static_cast<int>(std::lround(Row[3] / 12.0)));
		for (int K = 0; K < Casts; ++K)
		{
			const double From = Half * (2.0 * K / Casts - 1.0), To = Half * (2.0 * (K + 1) / Casts - 1.0), Shade = Dice(0.88, 1.06);
			const Spot A = { From, -Side, Top }, B = { To, -Side, Top }, C = { To, Side, Top }, D = { From, Side, Top };
			Lay(A, B, C, 108.0 * Shade, 107.0 * Shade, 102.0 * Shade);
			Lay(A, C, D, 108.0 * Shade, 107.0 * Shade, 102.0 * Shade);
		}
		return Out;
	}

	Standing::Standing(const std::vector<std::vector<double>>& Yard, const std::vector<std::vector<double>>& Tanks)
	{
		constexpr int Apron = 2, Mole = 5, Crane = 6, Light = 7; // (harbours.ts KIND)
		for (const std::vector<double>& Row : Yard)
		{
			if (Row.size() < 8 || static_cast<int>(Row[7]) == Apron)
			{
				continue;
			}
			const int Kind = static_cast<int>(Row[7]);
			const double Turn = Row[6] * 3.14159265358979323846 / 180.0;
			// (a crane's jib reaches three quarters of her height out; a breakwater's rock runs out either side of its top)
			const double Out = Kind == Crane ? Row[5] * 0.75 : Kind == Mole ? Row[5] * 2.2 : Kind == Light ? 0.0 : 1.0;
			Block B;
			B.X = Row[0];
			B.Y = Row[1];
			B.AlongX = std::sin(Turn);
			B.AlongY = std::cos(Turn);
			B.HalfLong = Row[3] * 0.5 + Out;
			B.HalfWide = Row[4] * 0.5 + Out;
			B.Reach = std::hypot(B.HalfLong, B.HalfWide);
			B.Top = Row[2] + Row[5];
			Blocks.push_back(B);
		}
		for (const std::vector<double>& Tank : Tanks)
		{
			if (Tank.size() >= 5)
			{
				Blocks.push_back({ Tank[0], Tank[1], 0.0, 1.0, Tank[3], Tank[3], Tank[3] * 1.4143, Tank[2] + Tank[4] });
			}
		}
	}

	double Standing::At(double X, double Y) const
	{
		double Top = 0.0;
		for (const Block& B : Blocks)
		{
			const double DX = X - B.X, DY = Y - B.Y;
			if (B.Top <= Top || DX > B.Reach || DX < -B.Reach || DY > B.Reach || DY < -B.Reach)
			{
				continue;
			}
			if (std::fabs(DX * B.AlongX + DY * B.AlongY) <= B.HalfLong && std::fabs(DX * B.AlongY - DY * B.AlongX) <= B.HalfWide)
			{
				Top = B.Top;
			}
		}
		return Top;
	}
}
