#include "Battle/ShipDecks.h"

#include <algorithm>
#include <cmath>

namespace ShipDecks
{
	namespace
	{
		/** One plate laid on a grid of cells seen along one axis, keeping the greatest Most over each cell. (A, B: the two
		 * axes of the grid, in cells.) A plate no cell's middle falls in leaves its corners' cells alone: a wire, a rail. */
		void Lay(const double (&A)[3], const double (&B)[3], const double (&Most)[3], int Wide, int High, std::vector<float>& Into)
		{
			const double Area = (A[1] - A[0]) * (B[2] - B[0]) - (A[2] - A[0]) * (B[1] - B[0]);
			if (std::abs(Area) < 1.0e-9)
			{
				return; // (seen edge on)
			}
			const int FirstA = std::max(0, static_cast<int>(std::ceil(std::min({ A[0], A[1], A[2] }) - 0.5)));
			const int LastA = std::min(Wide - 1, static_cast<int>(std::floor(std::max({ A[0], A[1], A[2] }) - 0.5)));
			const int FirstB = std::max(0, static_cast<int>(std::ceil(std::min({ B[0], B[1], B[2] }) - 0.5)));
			const int LastB = std::min(High - 1, static_cast<int>(std::floor(std::max({ B[0], B[1], B[2] }) - 0.5)));
			for (int KB = FirstB; KB <= LastB; ++KB)
			{
				for (int KA = FirstA; KA <= LastA; ++KA)
				{
					const double PA = KA + 0.5, PB = KB + 0.5;
					const double W1 = ((PA - A[0]) * (B[2] - B[0]) - (A[2] - A[0]) * (PB - B[0])) / Area;
					const double W2 = ((A[1] - A[0]) * (PB - B[0]) - (PA - A[0]) * (B[1] - B[0])) / Area;
					if (W1 < -1.0e-9 || W2 < -1.0e-9 || W1 + W2 > 1.0 + 1.0e-9)
					{
						continue;
					}
					float& Has = Into[static_cast<size_t>(KB) * static_cast<size_t>(Wide) + static_cast<size_t>(KA)];
					Has = std::max(Has, static_cast<float>(Most[0] + W1 * (Most[1] - Most[0]) + W2 * (Most[2] - Most[0])));
				}
			}
		}

		/** The heights of the cells within Radius of (X, Y) into Found (cleared first), and how many cells lie there in all. */
		int Within(const Grid& Of, const std::vector<float>& Heights, double X, double Y, double Radius, std::vector<float>& Found)
		{
			Found.clear();
			int All = 0;
			const double CX = (X - Of.X0) / Of.Cell, CY = (Y - Of.Y0) / Of.Cell, R = Radius / Of.Cell;
			for (int KY = static_cast<int>(std::floor(CY - R)); KY <= static_cast<int>(std::ceil(CY + R)); ++KY)
			{
				for (int KX = static_cast<int>(std::floor(CX - R)); KX <= static_cast<int>(std::ceil(CX + R)); ++KX)
				{
					const double DX = KX + 0.5 - CX, DY = KY + 0.5 - CY;
					if (DX * DX + DY * DY > R * R)
					{
						continue;
					}
					++All;
					if (KX < 0 || KY < 0 || KX >= Of.Cols || KY >= Of.Rows)
					{
						continue;
					}
					const float Z = Heights[static_cast<size_t>(KY) * static_cast<size_t>(Of.Cols) + static_cast<size_t>(KX)];
					if (Z > Grid::Nothing)
					{
						Found.push_back(Z);
					}
				}
			}
			return All;
		}

		/** The height a share of them lie under. */
		float Under(std::vector<float>& Of, double Share)
		{
			const size_t K = std::min(Of.size() - 1, static_cast<size_t>(Share * static_cast<double>(Of.size())));
			std::nth_element(Of.begin(), Of.begin() + static_cast<std::ptrdiff_t>(K), Of.end());
			return Of[K];
		}

		constexpr double PoleStep = 0.5, PoleLow = 6.0; // metres: the levels her masts are looked for at, and the lowest

		/** Her masts: at each level what her triangles cut there, gathered into the pieces that hang together; a thin piece
		 * with one over it, and so on up, is a mast. A wire is thinner, a stay leans more, and a yard or a ladder across a
		 * mast hides it for a level or two only. */
		void FindPoles(const float* At, size_t Points, const uint32_t* Index, size_t Corners, Grid& Out)
		{
			struct Cut
			{
				float X, Y;
			};
			const double Top = Out.Z0 + Out.Tall * Out.Cell;
			const int Levels = static_cast<int>(std::floor((Top - PoleLow) / PoleStep)) + 1;
			if (Levels < 1)
			{
				return;
			}
			std::vector<std::vector<Cut>> Cuts(static_cast<size_t>(Levels));
			for (size_t K = 0; K + 2 < Corners; K += 3)
			{
				if (Index[K] >= Points || Index[K + 1] >= Points || Index[K + 2] >= Points)
				{
					continue;
				}
				const float* P[3] = { At + Index[K] * size_t{ 3 }, At + Index[K + 1] * size_t{ 3 }, At + Index[K + 2] * size_t{ 3 } };
				const double Least = std::min({ P[0][2], P[1][2], P[2][2] }), Most = std::max({ P[0][2], P[1][2], P[2][2] });
				const int First = std::max(0, static_cast<int>(std::ceil((Least - PoleLow) / PoleStep))), Last = std::min(Levels - 1, static_cast<int>(std::floor((Most - PoleLow) / PoleStep)));
				for (int L = First; L <= Last; ++L)
				{
					const double Z = PoleLow + L * PoleStep;
					Cut Ends[2] = {};
					int Found = 0;
					for (int E = 0; E < 3 && Found < 2; ++E)
					{
						const float *A = P[E], *B = P[(E + 1) % 3];
						if ((A[2] < Z) != (B[2] < Z))
						{
							const double Share = (Z - A[2]) / (static_cast<double>(B[2]) - A[2]);
							Ends[Found++] = { static_cast<float>(A[0] + Share * (B[0] - A[0])), static_cast<float>(A[1] + Share * (B[1] - A[1])) };
						}
					}
					if (Found == 2)
					{
						// (along the cut, so that a long plate's two ends hang together)
						const int Steps = std::min(200, static_cast<int>(std::ceil(std::hypot(Ends[1].X - Ends[0].X, Ends[1].Y - Ends[0].Y) / 0.2)));
						for (int S = 0; S <= Steps; ++S)
						{
							const float T = Steps > 0 ? static_cast<float>(S) / static_cast<float>(Steps) : 0.0f;
							Cuts[static_cast<size_t>(L)].push_back({ Ends[0].X + T * (Ends[1].X - Ends[0].X), Ends[0].Y + T * (Ends[1].Y - Ends[0].Y) });
						}
					}
				}
			}
			struct Rising
			{
				Pole Is;
				int Last = 0, Seen = 0; // the level it was last seen at, and how many it was seen at
			};
			std::vector<Rising> All;
			constexpr double Tile = 0.25;
			const int Wide = static_cast<int>(std::ceil(Out.Cols * Out.Cell / Tile)) + 2, Deep = static_cast<int>(std::ceil(Out.Rows * Out.Cell / Tile)) + 2;
			std::vector<int> Mark(static_cast<size_t>(Wide) * static_cast<size_t>(Deep), 0); // 0 none, 1 cut there, 2 gathered
			std::vector<int> Touched, Open;
			for (int L = 0; L < Levels; ++L)
			{
				const double Z = PoleLow + L * PoleStep;
				const std::vector<Cut>& Here = Cuts[static_cast<size_t>(L)];
				std::vector<std::vector<size_t>> InTile;
				Touched.clear();
				const auto TileOf = [&](const Cut& Of)
				{
					const int KX = std::clamp(static_cast<int>((Of.X - Out.X0) / Tile), 0, Wide - 1), KY = std::clamp(static_cast<int>((Of.Y - Out.Y0) / Tile), 0, Deep - 1);
					return KY * Wide + KX;
				};
				for (size_t C = 0; C < Here.size(); ++C)
				{
					const int T = TileOf(Here[C]);
					if (Mark[static_cast<size_t>(T)] == 0)
					{
						Touched.push_back(T);
						InTile.emplace_back();
						Mark[static_cast<size_t>(T)] = static_cast<int>(InTile.size());
					}
					InTile[static_cast<size_t>(Mark[static_cast<size_t>(T)] - 1)].push_back(C);
				}
				for (const int Start : Touched)
				{
					if (Mark[static_cast<size_t>(Start)] <= 0)
					{
						continue; // (gathered already)
					}
					float LowX = 1.0e9f, HighX = -1.0e9f, LowY = 1.0e9f, HighY = -1.0e9f;
					Open.assign(1, Start);
					while (!Open.empty())
					{
						const int T = Open.back();
						Open.pop_back();
						int& Is = Mark[static_cast<size_t>(T)];
						if (Is <= 0)
						{
							continue;
						}
						for (const size_t C : InTile[static_cast<size_t>(Is - 1)])
						{
							LowX = std::min(LowX, Here[C].X);
							HighX = std::max(HighX, Here[C].X);
							LowY = std::min(LowY, Here[C].Y);
							HighY = std::max(HighY, Here[C].Y);
						}
						Is = -Is;
						const int KX = T % Wide, KY = T / Wide;
						for (int DY = -1; DY <= 1; ++DY)
						{
							for (int DX = -1; DX <= 1; ++DX)
							{
								const int NX = KX + DX, NY = KY + DY;
								if (NX >= 0 && NY >= 0 && NX < Wide && NY < Deep && Mark[static_cast<size_t>(NY * Wide + NX)] > 0)
								{
									Open.push_back(NY * Wide + NX);
								}
							}
						}
					}
					const float Across = std::max(HighX - LowX, HighY - LowY);
					if (Across < 0.07f || Across > 1.3f)
					{
						continue;
					}
					const float X = 0.5f * (LowX + HighX), Y = 0.5f * (LowY + HighY);
					Rising* On = nullptr;
					double Nearest = 1.0e9;
					for (Rising& Try : All)
					{
						const int Gap = L - Try.Last;
						const double Off = std::hypot(X - Try.Is.X[1], Y - Try.Is.Y[1]);
						if (Gap >= 1 && Gap <= 6 && Off < 0.12 + 0.10 * Gap && Off < Nearest)
						{
							On = &Try;
							Nearest = Off;
						}
					}
					if (!On)
					{
						All.emplace_back();
						On = &All.back();
						On->Is.X[0] = X;
						On->Is.Y[0] = Y;
						On->Is.Z[0] = static_cast<float>(Z);
					}
					On->Is.X[1] = X;
					On->Is.Y[1] = Y;
					On->Is.Z[1] = static_cast<float>(Z);
					On->Last = L;
					++On->Seen;
				}
				for (const int T : Touched)
				{
					Mark[static_cast<size_t>(T)] = 0;
				}
			}
			for (const Rising& One : All)
			{
				if (One.Is.Z[1] - One.Is.Z[0] >= 3.0f && One.Seen >= 5)
				{
					Out.Poles.push_back(One.Is);
				}
			}
		}
	}

	void Pole::At(double Up, double& OutX, double& OutY) const
	{
		const double T = Z[1] > Z[0] ? std::clamp((Up - Z[0]) / (static_cast<double>(Z[1]) - Z[0]), 0.0, 1.0) : 0.0;
		OutX = X[0] + T * (static_cast<double>(X[1]) - X[0]);
		OutY = Y[0] + T * (static_cast<double>(Y[1]) - Y[0]);
	}

	Grid Of(const float* At, size_t Points, const uint32_t* Index, size_t Corners)
	{
		Grid Out;
		if (!At || !Index || Points == 0 || Corners < 3)
		{
			return Out;
		}
		double Least[3] = { 1.0e9, 1.0e9, 1.0e9 }, Most[3] = { -1.0e9, -1.0e9, -1.0e9 };
		for (size_t K = 0; K < Points * 3; ++K)
		{
			if (!std::isfinite(At[K]) || std::abs(At[K]) > 1000.0f)
			{
				return Out; // (no ship: 1,000 m from her own middle)
			}
			Least[K % 3] = std::min(Least[K % 3], static_cast<double>(At[K]));
			Most[K % 3] = std::max(Most[K % 3], static_cast<double>(At[K]));
		}
		Out.X0 = Least[0];
		Out.Y0 = Least[1];
		Out.Z0 = Least[2];
		Out.Cols = static_cast<int>(std::ceil((Most[0] - Least[0]) / Out.Cell)) + 1;
		Out.Rows = static_cast<int>(std::ceil((Most[1] - Least[1]) / Out.Cell)) + 1;
		Out.Tall = static_cast<int>(std::ceil((Most[2] - Least[2]) / Out.Cell)) + 1;
		const size_t Flat = static_cast<size_t>(Out.Cols) * static_cast<size_t>(Out.Rows), Up = static_cast<size_t>(Out.Cols) * static_cast<size_t>(Out.Tall);
		Out.Top.assign(Flat, Grid::Nothing);
		Out.Side[0].assign(Up, Grid::Nothing);
		Out.Side[1].assign(Up, Grid::Nothing);
		for (size_t K = 0; K + 2 < Corners; K += 3)
		{
			double X[3], Y[3], Z[3], CX[3], CY[3], CZ[3], Port[3];
			bool bGood = true;
			for (size_t C = 0; C < 3 && bGood; ++C)
			{
				const size_t P = Index[K + C];
				bGood = P < Points;
				if (bGood)
				{
					X[C] = At[P * 3];
					Y[C] = At[P * 3 + 1];
					Z[C] = At[P * 3 + 2];
					CX[C] = (X[C] - Out.X0) / Out.Cell;
					CY[C] = (Y[C] - Out.Y0) / Out.Cell;
					CZ[C] = (Z[C] - Out.Z0) / Out.Cell;
					Port[C] = -Y[C];
				}
			}
			if (!bGood)
			{
				continue;
			}
			Lay(CX, CY, Z, Out.Cols, Out.Rows, Out.Top);
			Lay(CX, CZ, Y, Out.Cols, Out.Tall, Out.Side[0]);
			Lay(CX, CZ, Port, Out.Cols, Out.Tall, Out.Side[1]);
		}
		FindPoles(At, Points, Index, Corners, Out);
		// (what a burst stands on: of the metre round it the height four in ten lie under, so a wire, a rail or a mast's
		// yard over the deck is not taken for it)
		Out.Deck.assign(Flat, Grid::Nothing);
		std::vector<float> Near;
		for (int KY = 0; KY < Out.Rows; ++KY)
		{
			for (int KX = 0; KX < Out.Cols; ++KX)
			{
				const size_t Slot = static_cast<size_t>(KY) * static_cast<size_t>(Out.Cols) + static_cast<size_t>(KX);
				if (Out.Top[Slot] > Grid::Nothing)
				{
					Within(Out, Out.Top, Out.X0 + (KX + 0.5) * Out.Cell, Out.Y0 + (KY + 0.5) * Out.Cell, 1.0, Near);
					Out.Deck[Slot] = Under(Near, 0.4);
				}
			}
		}
		return Out;
	}

	bool DeckAt(const Grid& Of, double X, double Y, double& OutZ)
	{
		const int KX = static_cast<int>(std::floor((X - Of.X0) / Of.Cell)), KY = static_cast<int>(std::floor((Y - Of.Y0) / Of.Cell));
		if (!Of.Good() || KX < 0 || KY < 0 || KX >= Of.Cols || KY >= Of.Rows)
		{
			return false;
		}
		const float Z = Of.Deck[static_cast<size_t>(KY) * static_cast<size_t>(Of.Cols) + static_cast<size_t>(KX)];
		if (!(Z > Grid::Nothing))
		{
			return false;
		}
		OutZ = Z;
		return true;
	}

	bool BulkAt(const Grid& Of, double X, double Y, double& OutZ)
	{
		if (!DeckAt(Of, X, Y, OutZ))
		{
			return false;
		}
		const int KX = static_cast<int>(std::floor((X - Of.X0) / Of.Cell)), KY = static_cast<int>(std::floor((Y - Of.Y0) / Of.Cell));
		const double Deck = OutZ;
		const auto TopAt = [&Of, Deck](int CX, int CY)
		{
			const bool bHers = CX >= 0 && CY >= 0 && CX < Of.Cols && CY < Of.Rows;
			return bHers ? static_cast<double>(Of.Top[static_cast<size_t>(CY) * static_cast<size_t>(Of.Cols) + static_cast<size_t>(CX)]) - Deck : -1.0;
		};
		// (over a rail and no higher than a deck is: a ventilator's cowl fills one cell, and a camera beside it sees nothing else)
		if (const double Own = TopAt(KX, KY); Own > 1.3 && Own < 4.5)
		{
			OutZ = Deck + Own;
		}
		// (else four cells in a square, this one of them: a wire or a yard crosses them and never fills them)
		for (const int DX : { -1, 0 })
			for (const int DY : { -1, 0 })
			{
				const double Least = std::min({ TopAt(KX + DX, KY + DY), TopAt(KX + DX + 1, KY + DY), TopAt(KX + DX, KY + DY + 1), TopAt(KX + DX + 1, KY + DY + 1) });
				if (Least > 0.7) OutZ = std::max(OutZ, Deck + Least);
			}
		return true;
	}

	bool Seat(const Grid& Of, double X, double Y, double Across, double Reach, Place& Out)
	{
		if (!Of.Good() || !std::isfinite(X) || !std::isfinite(Y))
		{
			return false;
		}
		const double Radius = std::clamp(Across * 0.5, 1.0, 12.0), Far = std::clamp(Reach, 0.0, 30.0);
		std::vector<float> Found;
		double Best = 1.0e9;
		// Along her a metre at a time, and across her to either side of where it was asked: where it was asked is the best but
		// for what the deck there takes from it.
		for (double OffX = -Far; OffX <= Far + 1.0e-6; OffX += 1.0)
		{
			for (double OffY = -4.0; OffY <= 4.0 + 1.0e-6; OffY += 1.0)
			{
				const double PX = X + OffX, PY = Y + OffY;
				const int All = Within(Of, Of.Deck, PX, PY, Radius, Found);
				if (All == 0 || Found.empty())
				{
					continue;
				}
				const double On = static_cast<double>(Found.size()) / All;
				const float Foot = Under(Found, 0.3);
				size_t Level = 0;
				for (const float Z : Found)
				{
					Level += std::abs(Z - Foot) <= 0.5f ? 1u : 0u;
				}
				// (a tenth of it over her side costs as much as 4 m; a tenth of it not level, as much as 1 m)
				const double Cost = std::sqrt(OffX * OffX + OffY * OffY) + (1.0 - On) * 40.0 + (1.0 - static_cast<double>(Level) / static_cast<double>(Found.size())) * 10.0;
				if (Cost < Best)
				{
					Best = Cost;
					Out.X = PX;
					Out.Y = PY;
					Out.Z = Foot;
				}
			}
		}
		return Best < 1.0e8;
	}

	bool For(const Grid& Of, Look What, double X, double Across, double Reach, double Hand, Place& Out)
	{
		if (What == Look::Fire)
		{
			return Seat(Of, X, 0.0, Across, Reach, Out);
		}
		if (!Seat(Of, X, 0.0, 2.0, std::min(Reach, 3.0), Out) && !Seat(Of, X, 0.0, 2.0, Reach, Out))
		{
			return false;
		}
		if (What == Look::OnDeck)
		{
			return true;
		}
		// (six tenths of the way up to her deck there, 1.5 to 10 m over the water: a carrier's hangar openings, any other ship's
		// plating; lower where she is open at that height, as under a flight deck's ends. A fire's foot is a little inside it, so
		// that it comes out of her and does not stand off her: so where she is narrower than that, at her very stem, she has no
		// side to burn out of)
		constexpr double FootIn = 0.7;
		const double X1 = Out.X;
		bool bFound = false;
		for (double Z = std::clamp(Out.Z * 0.6, 1.5, 10.0); Z >= 1.0 && !bFound; Z -= 0.5)
		{
			bFound = Flank(Of, X1, Z, Hand, Out) && std::abs(Out.Y) > FootIn + 0.05;
		}
		if (!bFound)
		{
			return false;
		}
		Out.Y -= What == Look::SideFire ? FootIn * (Hand > 0.0 ? 1.0 : -1.0) : 0.0;
		return true;
	}

	bool Flank(const Grid& Of, double X, double Z, double Hand, Place& Out)
	{
		const int KX = static_cast<int>(std::floor((X - Of.X0) / Of.Cell)), KZ = static_cast<int>(std::floor((Z - Of.Z0) / Of.Cell));
		if (!Of.Good() || KX < 0 || KX >= Of.Cols || KZ < 0 || KZ >= Of.Tall)
		{
			return false;
		}
		const std::vector<float>& Side = Of.Side[Hand > 0.0 ? 0 : 1];
		// (her plating there or within a metre up, down or along, the farthest out of it)
		float Most = Grid::Nothing;
		for (int DZ = -2; DZ <= 2; ++DZ)
		{
			for (int DX = -2; DX <= 2; ++DX)
			{
				const int AX = KX + DX, AZ = KZ + DZ;
				if (AX >= 0 && AX < Of.Cols && AZ >= 0 && AZ < Of.Tall)
				{
					Most = std::max(Most, Side[static_cast<size_t>(AZ) * static_cast<size_t>(Of.Cols) + static_cast<size_t>(AX)]);
				}
			}
		}
		if (!(Most > Grid::Nothing))
		{
			return false;
		}
		Out.X = X;
		Out.Y = (Most + 0.2) * (Hand > 0.0 ? 1.0 : -1.0);
		Out.Z = Z;
		return true;
	}

	bool Plating(const Grid& Of, double X, double Z, double Hand, Place& Out)
	{
		const int KX = static_cast<int>(std::floor((X - Of.X0) / Of.Cell)), KZ = static_cast<int>(std::floor((Z - Of.Z0) / Of.Cell));
		if (!Of.Good() || KX < 0 || KX >= Of.Cols || KZ < 0 || KZ >= Of.Tall)
		{
			return false;
		}
		const std::vector<float>& Side = Of.Side[Hand > 0.0 ? 0 : 1];
		float Best = Grid::Nothing;
		int Least = 1 << 20;
		for (int DZ = -2; DZ <= 2; ++DZ)
		{
			for (int DX = -2; DX <= 2; ++DX)
			{
				const int AX = KX + DX, AZ = KZ + DZ, Far = DX * DX + DZ * DZ;
				if (Far < Least && AX >= 0 && AX < Of.Cols && AZ >= 0 && AZ < Of.Tall)
				{
					const float Has = Side[static_cast<size_t>(AZ) * static_cast<size_t>(Of.Cols) + static_cast<size_t>(AX)];
					if (Has > Grid::Nothing)
					{
						Best = Has;
						Least = Far;
					}
				}
			}
		}
		if (!(Best > Grid::Nothing))
		{
			return false;
		}
		Out.X = X;
		Out.Y = Best * (Hand > 0.0 ? 1.0 : -1.0);
		Out.Z = Z;
		return true;
	}
}
