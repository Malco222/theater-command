#include "Battle/ShipCrewCore.h"

#include "Battle/LandJson.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <map>

namespace ShipCrew
{
	namespace
	{
		constexpr double Pi = 3.14159265358979;
		/** Men on one ladder keep this far apart, his shoes over the next man's cap; and so long a man waits for one at the most. */
		constexpr double LadderGap = 1.65, LadderWait = 20.0;
		constexpr double Degree = Pi / 180.0;
		/** Down a ship's side (Man::Is::OnSide): how far it has to face up before a man goes that way (the sine of her roll: 27 degrees), and
		 * when he is off her rail and when he sits on her plates, seconds after he took hold of it. */
		constexpr double SlopeFrom = 0.45, OffRailAt = 0.68, OnPlatesAt = 1.15;
		/** A step he takes in his stride; how far he climbs up over something in his way; how far down he takes a ladder. */
		constexpr float Stride = 0.35f, UpMost = 1.3f, DownMost = 3.6f;

		uint32_t Stir(uint32_t X)
		{
			X ^= X >> 16;
			X *= 0x7FEB352Du;
			X ^= X >> 15;
			X *= 0x846CA68Bu;
			return X ^ X >> 16;
		}
		/** A number of a man's own, 0 to 1: the Kth. */
		double Own(uint32_t Seed, uint32_t K) { return static_cast<double>(Stir(Seed + K * 0x9E3779B9u) >> 8) / 16777216.0; }
		double Turned(double A)
		{
			while (A > Pi) A -= 2.0 * Pi;
			while (A < -Pi) A += 2.0 * Pi;
			return A;
		}
		double Flat(const Place& A, const Place& B) { return std::hypot(A.X - B.X, A.Y - B.Y); }

		/** From everywhere to the nearest of some cells: what it costs, and the next cell on the way. */
		struct Field
		{
			std::vector<float> Cost;
			std::vector<int> Next;
			mutable std::vector<uint8_t> Hop; // how many cells on from one the next corner lies, for all who come by it (Trace; 0: not asked yet)
		};
		void Spread(const Floor& F, const std::vector<std::pair<int, float>>& Goals, float Most, Field& Out)
		{
			const size_t N = F.Up.size();
			Out.Cost.assign(N, 1.0e9f);
			Out.Next.assign(N, -1);
			Out.Hop.assign(N, 0);
			// (the cheapest first, and of two alike the lower cell: both in one number, for no cost is below nought)
			std::vector<uint64_t> Open;
			Open.reserve(4096);
			auto Push = [&Open](float Cost, int Cell)
			{
				Open.push_back(static_cast<uint64_t>(std::bit_cast<uint32_t>(Cost)) << 32 | static_cast<uint32_t>(Cell));
				std::push_heap(Open.begin(), Open.end(), std::greater<uint64_t>());
			};
			for (const auto& G : Goals)
			{
				if (!F.Stands(G.first) || Out.Cost[static_cast<size_t>(G.first)] <= G.second) continue;
				Out.Cost[static_cast<size_t>(G.first)] = G.second;
				Push(G.second, G.first);
			}
			while (!Open.empty())
			{
				const uint64_t First = Open.front();
				std::pop_heap(Open.begin(), Open.end(), std::greater<uint64_t>());
				Open.pop_back();
				const float Spent = std::bit_cast<float>(static_cast<uint32_t>(First >> 32));
				const int Cell = static_cast<int>(static_cast<uint32_t>(First));
				const size_t Here = static_cast<size_t>(Cell);
				if (Spent > Out.Cost[Here] || Spent > Most) continue;
				const int C = Cell % F.Cols, R = Cell / F.Cols;
				// (round a gun's shield and the gear on her deck, not through it, wherever there is a way round)
				const float Round = F.Open(Cell) ? 0.f : 2.5f;
				for (int K = 0; K < 8; ++K)
				{
					constexpr int Dc[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, Dr[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
					const int C2 = C + Dc[K], R2 = R + Dr[K];
					if (C2 < 0 || R2 < 0 || C2 >= F.Cols || R2 >= F.Rows) continue;
					const int To = R2 * F.Cols + C2;
					float Step = (K < 4 ? 0.5f : 0.7071f) + Round;
					// (most are reached as cheaply already: no more to ask of those)
					if (!(Spent + Step < Out.Cost[static_cast<size_t>(To)]) || !F.Stands(To)) continue;
					// (a man goes from there to here)
					const float Rise = F.Up[Here] - F.Up[static_cast<size_t>(To)];
					if (std::fabs(Rise) > Stride)
					{
						if (K >= 4 || Rise > UpMost || Rise < -DownMost) continue;
						// (nobody climbs over a thing he can walk round)
						Step += Rise > 0.f ? 10.f + 5.f * Rise : 3.f - 3.f * Rise;
					}
					else if (K >= 4)
					{
						const int A = R * F.Cols + C2, B = R2 * F.Cols + C;
						if (!F.Stands(A) || !F.Stands(B) || std::fabs(F.Up[static_cast<size_t>(A)] - F.Up[Here]) > Stride || std::fabs(F.Up[static_cast<size_t>(B)] - F.Up[Here]) > Stride) continue;
					}
					const float Cost = Spent + Step;
					if (Cost < Out.Cost[static_cast<size_t>(To)])
					{
						Out.Cost[static_cast<size_t>(To)] = Cost;
						Out.Next[static_cast<size_t>(To)] = Cell;
						Push(Cost, To);
					}
				}
			}
		}
		/** The cell a man stands on: his own, or the nearest within two metres he could step to (a post may stand by a gun). */
		int Under(const Floor& F, const Place& At)
		{
			int Best = -1;
			double Least = 1e9;
			int Columns[9], Rows[9];
			for (int D = -4; D <= 4; ++D)
			{
				Columns[D + 4] = F.Column(At.X - D * F.Cell);
				Rows[D + 4] = F.RowOf(At.Y - D * F.Cell);
			}
			for (const int R : Rows)
			{
				if (R < 0 || R >= F.Rows) continue;
				for (const int Co : Columns)
				{
					const int C = Co < 0 || Co >= F.Cols ? -1 : R * F.Cols + Co;
					if (!F.Stands(C)) continue;
					const double Off = std::fabs(static_cast<double>(F.Up[static_cast<size_t>(C)]) - At.Z);
					if (Off >= 1.5 || 3.0 * Off >= Least) continue;
					const Place M = F.Middle(C);
					const double D = Flat(M, At) + 3.0 * std::fabs(M.Z - At.Z);
					if (D < Least)
					{
						Least = D;
						Best = C;
					}
				}
			}
			return Best;
		}
		/** The way from a place down a field, its needless corners left out. False: no way there. */
		bool Trace(const Floor& F, const Field& Down, const Place& From, Way& Out)
		{
			Out.clear();
			const int Under0 = Under(F, From);
			int C = Under0;
			if (C < 0 || Down.Cost[static_cast<size_t>(C)] > 1.0e8f) return false;
			Way Cells { From };
			for (int K = 0; C >= 0 && K < 4000; ++K)
			{
				Cells.push_back(F.Middle(C));
				C = Down.Next[static_cast<size_t>(C)];
			}
			// (straight on past every corner he can see past; a ladder keeps both its ends. From one cell on all go the same way:
			// where the next corner lies is asked once for all of them, unless his way was cut short)
			const bool bWhole = C < 0;
			C = Under0;
			Out.push_back(Cells.front());
			size_t K = 0;
			while (K + 1 < Cells.size())
			{
				size_t Far = K + 1;
				uint8_t* const Known = K > 0 && bWhole ? &Down.Hop[static_cast<size_t>(C)] : nullptr;
				if (Known && *Known > 0) Far = K + *Known;
				else if (K > 0)
				{
					for (size_t Q = std::min(Cells.size() - 1, K + 24); Q > K + 1; --Q)
					{
						if (F.Clear(Cells[K], Cells[Q]) && F.Open(Cells[K], Cells[Q]))
						{
							Far = Q;
							break;
						}
					}
				}
				if (Known) *Known = static_cast<uint8_t>(Far - K);
				Out.push_back(Cells[Far]);
				for (size_t Q = std::max<size_t>(K, 1); Q < Far; ++Q) C = Down.Next[static_cast<size_t>(C)];
				K = Far;
			}
			return true;
		}
	}

	// ---- The floor.

	namespace
	{
		/** The floor nearest to a cell, on its level, with nobody on it (Full), nor right beside it unless bClose, and marks that.
		 * -1: none near. */
		int Behind(const Floor& F, int From, bool bClose, std::vector<uint8_t>& Full)
		{
			if (!F.Stands(From)) return -1;
			std::vector<int> Open { From };
			std::vector<uint8_t> Seen(F.Up.size(), 0);
			Seen[static_cast<size_t>(From)] = 1;
			for (size_t K = 0; K < Open.size() && Open.size() < 900; ++K)
			{
				const int C = Open[K], Co = C % F.Cols, Ro = C / F.Cols;
				const int Next[4] = { Co > 0 ? C - 1 : -1, Co + 1 < F.Cols ? C + 1 : -1, Ro > 0 ? C - F.Cols : -1, Ro + 1 < F.Rows ? C + F.Cols : -1 };
				bool bFree = Full[static_cast<size_t>(C)] == 0;
				for (const int N : Next) bFree = bFree && (bClose || N < 0 || Full[static_cast<size_t>(N)] == 0);
				if (bFree && F.Clear(F.Middle(From), F.Middle(C), true))
				{
					Full[static_cast<size_t>(C)] = 1;
					return C;
				}
				for (const int N : Next)
				{
					if (N < 0 || !F.Stands(N) || Seen[static_cast<size_t>(N)] || std::fabs(F.Up[static_cast<size_t>(N)] - F.Up[static_cast<size_t>(C)]) > Stride) continue;
					Seen[static_cast<size_t>(N)] = 1;
					Open.push_back(N);
				}
			}
			return -1;
		}
	}

	int Floor::At(double X, double Y) const
	{
		const int C = Column(X), R = RowOf(Y);
		return C < 0 || R < 0 || C >= Cols || R >= Rows ? -1 : R * Cols + C;
	}
	Place Floor::Middle(int C) const
	{
		return { Ahead0 - (C % Cols) * Cell, Side0 - (C / Cols) * Cell, static_cast<double>(Up[static_cast<size_t>(C)]) };
	}
	bool Floor::Clear(const Place& A, const Place& B, bool bNarrow) const
	{
		const double Far = Flat(A, B);
		const int Steps = std::max(1, static_cast<int>(std::ceil(Far / (0.5 * Cell))));
		// (a place close under a deck house may lie in the cell of its roof: no way to that along the roof)
		if (const int End = At(B.X, B.Y); Stands(End) && std::fabs(static_cast<double>(Up[static_cast<size_t>(End)]) - B.Z) > 1.0) return false;
		// (his shoulders too: a hand's breadth to each side of the line)
		const double Sx = Far > 1e-6 ? -(B.Y - A.Y) / Far * 0.22 : 0.0, Sy = Far > 1e-6 ? (B.X - A.X) / Far * 0.22 : 0.0;
		double Was = A.Z;
		for (int K = 0; K <= Steps; ++K)
		{
			const double W = static_cast<double>(K) / Steps, X = A.X + (B.X - A.X) * W, Y = A.Y + (B.Y - A.Y) * W;
			const int C = At(X, Y);
			if (!Stands(C) || std::fabs(static_cast<double>(Up[static_cast<size_t>(C)]) - Was) > static_cast<double>(Stride)) return false;
			Was = static_cast<double>(Up[static_cast<size_t>(C)]);
			if (bNarrow) continue;
			for (const double S : { -1.0, 1.0 })
			{
				const int E = At(X + S * Sx, Y + S * Sy);
				if (!Stands(E) || std::fabs(static_cast<double>(Up[static_cast<size_t>(E)]) - Was) > static_cast<double>(Stride)) return false;
			}
		}
		return true;
	}

	bool Floor::Open(const Place& A, const Place& B) const
	{
		if (Tight.empty()) return true;
		const double Far = Flat(A, B);
		const int Steps = std::max(1, static_cast<int>(std::ceil(Far / (0.5 * Cell))));
		const double Sx = Far > 1e-6 ? -(B.Y - A.Y) / Far * 0.22 : 0.0, Sy = Far > 1e-6 ? (B.X - A.X) / Far * 0.22 : 0.0;
		for (int K = 0; K <= Steps; ++K)
		{
			const double W = static_cast<double>(K) / Steps, X = A.X + (B.X - A.X) * W, Y = A.Y + (B.Y - A.Y) * W;
			for (const double S : { -1.0, 0.0, 1.0 })
			{
				if (!Open(At(X + S * Sx, Y + S * Sy))) return false;
			}
		}
		return true;
	}

	bool Floor::Ledge(int Which, int Side) const
	{
		const int In = Which + (Side > 0 ? Cols : -Cols);
		return In < 0 || In >= Cols * Rows || !Stands(In) || std::fabs(Up[static_cast<size_t>(In)] - Up[static_cast<size_t>(Which)]) > Stride;
	}

	bool Floor::Falls(const Place& From, int Side, bool* OutSheer) const
	{
		// He steps up over the rail and leaps as the slowest of them do (Fleet::Drop, SeaShow's Jump); where a deck lies under his
		// way out his soles are to be clear of the rail that stands on it (a ledge has none, and a cell is as high as its highest
		// point). A deck level with his own ends within a metre of him.
		constexpr double Out = 2.0, Rise = 1.2, Clears = 0.9, Brushes = -0.15, Own0 = 1.0;
		bool bSheer = true, bFalls = true;
		for (double Off = 0.5 * Cell; Off < Rows * Cell; Off += 0.5 * Cell)
		{
			for (const double Aside : { -0.3, 0.0, 0.3 })
			{
				const int C = At(From.X + Aside, From.Y + Side * Off);
				if (!Stands(C)) continue;
				const double Z = static_cast<double>(Up[static_cast<size_t>(C)]), T = Off / Out;
				const bool bHis = std::fabs(Z - From.Z) <= static_cast<double>(Stride);
				if (bHis && Off <= Own0) continue;
				bSheer = false;
				if (bHis || Z > From.Z || From.Z + Rise * T - 0.5 * 9.81 * T * T < Z + (Ledge(C, Side) ? Brushes : Clears)) bFalls = false;
			}
		}
		if (OutSheer) *OutSheer = bSheer && bFalls;
		return bFalls;
	}

	// ---- The plan.

	namespace
	{
		void LayFloor(const ShipDecks::Grid& G, Floor& F)
		{
			F = Floor();
			if (!G.Good()) return;
			F.Cols = G.Cols;
			F.Rows = G.Rows;
			F.Cell = G.Cell;
			F.Ahead0 = -(G.X0 + 0.5 * G.Cell);
			F.Side0 = -(G.Y0 + 0.5 * G.Cell);
			F.Up = G.Deck;
			// (what lies awash is no deck)
			for (float& Z : F.Up) Z = Z > 0.8f ? Z : Floor::Nothing;
			F.Room.assign(F.Up.size(), -1);
			std::vector<int> Open;
			for (size_t K = 0; K < F.Up.size(); ++K)
			{
				if (F.Room[K] >= 0 || !F.Stands(static_cast<int>(K))) continue;
				const int Mine = static_cast<int>(F.Rooms.size());
				F.Rooms.push_back(0);
				Open.assign(1, static_cast<int>(K));
				F.Room[K] = Mine;
				while (!Open.empty())
				{
					const int C = Open.back();
					Open.pop_back();
					++F.Rooms[static_cast<size_t>(Mine)];
					const int Co = C % F.Cols, Ro = C / F.Cols;
					const int Next[4] = { Co > 0 ? C - 1 : -1, Co + 1 < F.Cols ? C + 1 : -1, Ro > 0 ? C - F.Cols : -1, Ro + 1 < F.Rows ? C + F.Cols : -1 };
					for (const int N : Next)
					{
						if (N < 0 || !F.Stands(N) || F.Room[static_cast<size_t>(N)] >= 0 || std::fabs(F.Up[static_cast<size_t>(N)] - F.Up[static_cast<size_t>(C)]) > Stride) continue;
						F.Room[static_cast<size_t>(N)] = Mine;
						Open.push_back(N);
					}
				}
			}
		}

		/** A man at her side at X, his chest Y out from her middle, and up to two more behind him, where there is floor for them. */
		void Stands(const Floor& F, int Side, double X, double Y, double Z, double Edge, bool bWire, std::vector<RailPlace>& Out)
		{
			const uint32_t Seed = Stir(static_cast<uint32_t>(static_cast<int>(X * 64.0) + 65536) * 2u + (Side > 0 ? 1u : 0u));
			const int Column = Out.empty() ? 0 : Out.back().Column + 1;
			bool bSheer = false;
			for (int Row = 0; Row < 3; ++Row)
			{
				RailPlace P;
				P.At = { X + (Row > 0 ? 0.5 * (Own(Seed, static_cast<uint32_t>(Row)) - 0.5) + 0.3 * (Row % 2) : 0.0), Side * (Y - Row * (0.62 + 0.16 * Own(Seed, static_cast<uint32_t>(Row) + 3))), Z };
				// (the floor under him; right at her edge, that of the cell within)
				int C = F.At(P.At.X, P.At.Y);
				if (!F.Stands(C) || std::fabs(static_cast<double>(F.Up[static_cast<size_t>(C)]) - Z) > static_cast<double>(Stride)) C = F.At(P.At.X, P.At.Y - 0.4 * Side);
				if (!F.Stands(C) || std::fabs(static_cast<double>(F.Up[static_cast<size_t>(C)]) - Z) > static_cast<double>(Stride)) break;
				P.At.Z = static_cast<double>(F.Up[static_cast<size_t>(C)]);
				// (a rail with a deck of hers outside it, on a boat deck or a bridge: nobody goes over that)
				if (Row == 0 && !F.Falls(P.At, Side, &bSheer)) return;
				P.Row = Row;
				P.Column = Column;
				P.Edge = Edge;
				P.bSheer = bSheer;
				P.bWire = bWire;
				Out.push_back(P);
			}
		}

		/** Her plates under a place at the rail, for whoever slides down them (RailPlace::Plates). */
		void Plated(const ShipDecks::Grid& Decks, int Side, RailPlace& R)
		{
			// (from under the deck's edge down: what stands out there, a rubbing strake or a boat's davit, is evened out)
			std::vector<float> Raw;
			for (int K = 0; K < 60; ++K)
			{
				ShipDecks::Place P;
				if (!ShipDecks::Plating(Decks, -R.At.X, R.At.Z - 0.25 - K * PlatesEvery, -Side, P)) break;
				const float Out = static_cast<float>(-Side * P.Y);
				// (a step in under him, as below a flight deck: her side ends there for him)
				if (Out < 0.3f || (!Raw.empty() && Out < Raw.back() - 1.3f)) break;
				Raw.push_back(Out);
			}
			// (they have to begin at his rail, not in under an edge like a flight deck's nor out beyond a gangway, and to go down to the
			// water, or they are no way down)
			R.Plates.clear();
			const int Many = static_cast<int>(Raw.size());
			const double Begins = Many > 0 ? Raw.front() - R.At.Y * Side : 0.0;
			if (Many < 6 || Begins < -0.8 || Begins > 1.2 || R.At.Z - 0.25 - (Many - 1) * PlatesEvery > 0.6) return;
			for (int K = 0; K < Many; ++K)
			{
				float Sum = 0.f, Of = 0.f;
				const int Near = std::min({ 3, K + 1, Many - 1 - K });
				for (int D = -Near; D <= Near; ++D)
				{
					const float W = 4.f - static_cast<float>(std::abs(D));
					Sum += W * Raw[static_cast<size_t>(std::clamp(K + D, 0, Many - 1))];
					Of += W;
				}
				R.Plates.push_back(Sum / Of);
			}
		}

		/** The places at her side: along her guard rails (Wire: places of the top wire, from forward aft), their hands on it;
		 * where a deck has none, along the edge of her outermost floor or behind its bulwark. (Not in the tubs of her guns: their
		 * men come down to the deck. A carrier's hang at her side, and their men go from there.) */
		void LayRail(const Floor& F, const ShipDecks::Grid& Decks, int Side, double Long, bool bCarrier, const std::vector<Place>& Wire, std::vector<RailPlace>& Out)
		{
			Out.clear();
			// (how far out her side is there, a hand's breadth under the deck)
			auto EdgeAt = [&](double X, double Z, double Least)
			{
				const int C = std::clamp(static_cast<int>(std::floor((-X - Decks.X0) / Decks.Cell)), 0, std::max(0, Decks.Cols - 1)), T = std::clamp(static_cast<int>(std::floor((Z - 0.3 - Decks.Z0) / Decks.Cell)), 0, std::max(0, Decks.Tall - 1));
				const std::vector<float>& Hers = Decks.Side[Side > 0 ? 1 : 0];
				const size_t K = static_cast<size_t>(T) * static_cast<size_t>(Decks.Cols) + static_cast<size_t>(C);
				const double Y = K < Hers.size() ? std::fabs(static_cast<double>(Hers[K])) : 0.0;
				return Y > Least - 0.1 && Y < Least + 2.5 ? Y : Least + 0.15;
			};
			// (a rail well within her, along a catwalk or a bridge wing, is not at her side)
			auto AtSide = [&](double X, double Y)
			{
				const int C = std::clamp(static_cast<int>(std::floor((-X - Decks.X0) / Decks.Cell)), 0, std::max(0, Decks.Cols - 1));
				const std::vector<float>& Hers = Decks.Side[Side > 0 ? 1 : 0];
				double Most = 0.0;
				for (size_t K = static_cast<size_t>(C); K < Hers.size(); K += static_cast<size_t>(Decks.Cols))
				{
					if (std::fabs(Hers[K]) < 100.f) Most = std::max(Most, std::fabs(static_cast<double>(Hers[K])));
				}
				return Y > 0.6 * Most && Y > 1.0;
			};
			// (her steel at a man's hip there, from a little within Y on out: he stands behind a bulwark, out to its nearest. No
			// room for him where it ends or bends in beside him, as at the round of a tub)
			auto Behind = [&](double X, double Y, double Z)
			{
				const std::vector<float>& Hers = Decks.Side[Side > 0 ? 1 : 0];
				double Least = 1e9;
				int Walls = 0;
				for (const double Along : { -0.6, -0.3, 0.0, 0.3, 0.6 })
				{
					const int C = static_cast<int>(std::floor((-X - Along - Decks.X0) / Decks.Cell)), T = static_cast<int>(std::floor((Z + 0.8 - Decks.Z0) / Decks.Cell));
					if (C < 0 || C >= Decks.Cols || T < 0 || T >= Decks.Tall) continue;
					const double Has = std::fabs(static_cast<double>(Hers[static_cast<size_t>(T) * static_cast<size_t>(Decks.Cols) + static_cast<size_t>(C)]));
					if (Has < Y - 0.4 || Has > Y + 1.5) continue;
					Least = std::min(Least, Has);
					++Walls;
				}
				return Walls == 0 ? Y : Walls == 5 ? std::min(Y, Least - 0.34) : -1.0;
			};
			// (her wires, each from one of its places to its next: the places of two rails one over the other come mixed, and one
			// that runs on under a gun's tub has none for some metres there)
			struct Span { Place A, B; };
			std::vector<Span> Wires;
			for (size_t K = 0; Wire.size() >= 8 && K < Wire.size(); ++K)
			{
				for (size_t N = K + 1; N < Wire.size() && Wire[K].X - Wire[N].X < 10.0; ++N)
				{
					const double Far = std::max(0.0, Wire[K].X - Wire[N].X - 3.2);
					if (std::fabs(Wire[K].Z - Wire[N].Z) > 0.35 + 0.03 * Far || std::fabs(Wire[K].Y - Wire[N].Y) > 0.8) continue;
					Wires.push_back({ Wire[K], Wire[N] });
					break;
				}
			}
			auto On = [](const Span& W, double X)
			{
				const double T = std::clamp((W.A.X - X) / std::max(1e-6, W.A.X - W.B.X), 0.0, 1.0);
				return Place{ X, std::fabs(W.A.Y + (W.B.Y - W.A.Y) * T), W.A.Z + (W.B.Z - W.A.Z) * T };
			};
			// (a guard rail that runs past outside of there, or on the deck below: the men go from that)
			auto Railed = [&](double X, double Y, double Z)
			{
				return std::any_of(Wires.begin(), Wires.end(), [&](const Span& W)
				{
					if (W.A.X < X - 0.3 || W.B.X > X + 0.3) return false;
					const Place P = On(W, X);
					return P.Y > Y + 0.1 || (!bCarrier && P.Y > Y - 1.2 && P.Z < Z);
				});
			};
			double Last = 1e9;
			std::vector<Place> Here;
			for (double X = Wires.empty() ? -1e9 : Wires.front().A.X; !Wires.empty() && X > Wire.back().X; X -= 0.62 + 0.30 * Own(Stir(static_cast<uint32_t>(static_cast<int>(X * 64.0) + 65536)), 7))
			{
				if (std::fabs(X) >= 0.46 * Long) continue;
				Here.clear();
				for (const Span& W : Wires)
				{
					if (W.A.X >= X && W.B.X < X) Here.push_back(On(W, X));
				}
				// (the outermost that a man can go from)
				std::sort(Here.begin(), Here.end(), [](const Place& A, const Place& B) { return A.Y > B.Y; });
				const size_t Were = Out.size();
				for (size_t K = 0; K < Here.size() && Out.size() == Were; ++K)
				{
					const Place& P = Here[K];
					if (AtSide(X, P.Y)) Stands(F, Side, X, P.Y - 0.34, P.Z - 1.05, EdgeAt(X, P.Z - 1.05, P.Y), true, Out);
				}
			}
			// (where no wire runs along her side, by a gun's bay or a boat's, and in a carrier's galleries: the edge itself)
			const int Room = bCarrier ? 8 : 160;
			std::vector<RailPlace> More;
			for (int C = 0; C < F.Cols; ++C)
			{
				const double X = F.Ahead0 - C * F.Cell;
				if (std::fabs(X) > 0.44 * Long || Last - X < 0.74) continue;
				// (rows run to port: starboard's outermost is the first)
				int Edge = -1;
				for (int K = 0; K < F.Rows; ++K)
				{
					const int R = Side > 0 ? K : F.Rows - 1 - K;
					const int Cell = R * F.Cols + C;
					if (!F.Stands(Cell) || F.Ledge(Cell, Side)) continue;
					if (F.Rooms[static_cast<size_t>(F.Room[static_cast<size_t>(Cell)])] >= Room) Edge = Cell;
					break;
				}
				if (Edge < 0) continue;
				const Place At = F.Middle(Edge);
				const double Y = Behind(X, At.Y * Side - 0.05, At.Z);
				if (Y < 0.0 || Railed(X, Y, At.Z)) continue;
				if (std::any_of(Out.begin(), Out.end(), [&](const RailPlace& R) { return std::fabs(R.At.X - X) < 0.8 && Y - R.At.Y * Side < 0.9; })) continue;
				const size_t Were = More.size();
				Stands(F, Side, X, Y, At.Z, At.Y * Side + 0.3, false, More);
				if (More.size() > Were) Last = X;
			}
			const int From = Out.empty() ? 0 : Out.back().Column + 1;
			for (RailPlace& R : More) R.Column += From;
			Out.insert(Out.end(), More.begin(), More.end());
			std::stable_sort(Out.begin(), Out.end(), [](const RailPlace& A, const RailPlace& B) { return A.Column != B.Column ? A.Column < B.Column : A.Row < B.Row; });
		}
	}

	bool ReadPlan(const std::string& Json, const ShipDecks::Grid& Decks, Plan& Out, std::string& OutError)
	{
		Out = Plan();
		LandJson::Json File;
		if (!LandJson::Parse(Json, File, OutError)) return false;
		Out.Name = File["name"].Str();
		Out.NearPoints = static_cast<uint32_t>(File["near_points"].Num());
		LayFloor(Decks, Out.Deck);
		const Floor& F = Out.Deck;
		if (!F.Good())
		{
			OutError = "no decks";
			return false;
		}
		Out.Long = F.Cols * F.Cell;
		Out.Beam = F.Rows * F.Cell;
		// (a carrier: one level stretch over most of her)
		int Widest = 0;
		float Flight = 0.f;
		for (size_t K = 0; K < F.Rooms.size(); ++K)
		{
			if (F.Rooms[K] <= Widest) continue;
			Widest = F.Rooms[K];
			for (size_t C = 0; C < F.Room.size(); ++C)
			{
				if (F.Room[C] != static_cast<int>(K)) continue;
				Flight = F.Up[C];
				break;
			}
		}
		size_t Floored = 0;
		for (const float Z : F.Up) Floored += Z > Floor::Nothing ? 1 : 0;
		Out.bCarrier = Flight > 9.f && Widest > 0.55 * static_cast<double>(Floored) && Out.Long > 120.0;

		for (const LandJson::Json& M : File["mounts"].Items)
		{
			if (M.Items.size() == 4) Out.Turning.push_back({ static_cast<int>(M.Items[0].Num()), M.Items[1].Num(), M.Items[2].Num(), M.Items[3].Num() });
		}
		uint32_t N = 0;
		for (const LandJson::Json& M : File["men"].Items)
		{
			if (M["at"].Items.size() != 3 || M["points"].Items.size() != 2)
			{
				OutError = "a man without a place or his points";
				return false;
			}
			Post P;
			P.At = { M["at"].Items[0].Num(), M["at"].Items[1].Num(), M["at"].Items[2].Num() };
			P.Facing = M["yaw"].Num() * Pi / 180.0;
			P.Group = static_cast<int>(M["group"].Num());
			P.Gun = static_cast<int>(M["gun"].Num());
			P.FirstPoint = static_cast<uint32_t>(M["points"].Items[0].Num());
			P.Points = static_cast<uint32_t>(M["points"].Items[1].Num());
			const std::string Does = M["does"].Str(), Holds = M["holds"].Str(), Wears = M["wears"].Str();
			const uint32_t Seed = Stir(++N * 7919u);
			P.Does = Does == "sit" ? Move::Sit : Does == "gun" ? Move::Aim : Does == "look" ? Move::Look : Does == "point" ? Move::Point : Does == "rail" ? Move::Rail : Does == "ease" ? Move::Ease
				: Does == "haul" ? Move::Pass : Holds == "drum" ? Move::Drum : Does == "reach" ? Move::Reach : Does == "load" ? (Holds.empty() ? Move::Pass : Move::Load) : Move::Stand;
			const bool bGun = P.Does == Move::Sit || P.Does == Move::Aim || P.Does == Move::Load || P.Does == Move::Reach || P.Does == Move::Drum || P.Does == Move::Pass;
			P.For = bGun ? Job::Gunner : P.Does == Move::Look ? Job::Lookout : Wears != "helmet" ? Job::Officer : P.Does == Move::Point ? (Own(Seed, 1) < 0.5 ? Job::Officer : Job::Gunner)
				: Own(Seed, 2) < 0.45 ? Job::Gunner : Job::Hand;
			if (Out.bCarrier && !bGun && std::fabs(P.At.Z - static_cast<double>(Flight)) < 0.6) P.For = Job::Deck;
			if (P.Gun > 0 && P.Gun <= 512)
			{
				if (Out.AtGuns.size() <= static_cast<size_t>(P.Gun)) Out.AtGuns.resize(static_cast<size_t>(P.Gun) + 1, 0);
				++Out.AtGuns[static_cast<size_t>(P.Gun)];
			}
			else P.Gun = 0;
			const std::string Goes = M["goes"].Str();
			for (size_t K = 0; K < Out.Turning.size() && !Goes.empty(); ++K)
			{
				if (Out.Turning[K].N == P.Gun) P.Turns = static_cast<int>(K);
			}
			P.bOn = Goes == "with";
			if (P.Turns >= 0 && !P.bOn && Goes.size() != P.Room.size())
			{
				OutError = "a man's way round his gun";
				return false;
			}
			if (const std::vector<LandJson::Json>& Ducks = M["ducks"].Items; Ducks.size() >= 3)
			{
				P.bDucks = Ducks.size() == 3;
				P.DuckX = Ducks[0].Num();
				P.DuckY = Ducks[1].Num();
				P.DuckTurn = Ducks[2].Num() * Pi / 180.0;
			}
			for (size_t K = 0; K < Goes.size() && Goes.size() == P.Room.size(); ++K) P.Room[K] = static_cast<int8_t>(Goes[K] >= '0' && Goes[K] <= '9' ? Goes[K] - '0' : -1);
			Out.Posts.push_back(P);
		}

		for (const int S : { 0, 1 })
		{
			std::vector<Place> Wire;
			for (const LandJson::Json& P : File["rails"][S == 1 ? "starboard" : "port"].Items)
			{
				if (P.Items.size() == 3) Wire.push_back({ P.Items[0].Num(), P.Items[1].Num(), P.Items[2].Num() });
			}
			LayRail(F, Decks, S == 1 ? 1 : -1, Out.Long, Out.bCarrier, Wire, Out.Rails[S]);
			// (the half-metre cells do not know a thin wall: where her steel would go through a man, her file has him stand a
			// little aside, or nobody there)
			std::vector<RailPlace>& Rail = Out.Rails[S];
			for (const LandJson::Json& P : File["aside"][S == 1 ? "starboard" : "port"].Items)
			{
				if (P.Items.size() != 2 && P.Items.size() != 5) continue;
				const auto Found = std::find_if(Rail.begin(), Rail.end(), [&P](const RailPlace& R) { return std::fabs(R.At.X - P.Items[0].Num()) < 0.011 && std::fabs(R.At.Y - P.Items[1].Num()) < 0.011; });
				if (Found == Rail.end()) continue;
				if (P.Items.size() == 2)
				{
					Rail.erase(Found);
					continue;
				}
				Found->At = { P.Items[2].Num(), P.Items[3].Num(), P.Items[4].Num() };
				if (Found->Row == 0) F.Falls(Found->At, S == 1 ? 1 : -1, &Found->bSheer);
			}
			// (more than a deck's height over the lowest of them near by: as she rolls over he would come sailing out of the sky,
			// eight metres across her to the sea. From a carrier's flight deck they do go)
			for (RailPlace& R : Rail)
			{
				double Low = R.At.Z;
				for (const RailPlace& Q : Rail)
				{
					if (std::fabs(Q.At.X - R.At.X) < 15.0) Low = std::min(Low, Q.At.Z);
				}
				R.bHigh = R.At.Z > Low + 3.5 && !(Out.bCarrier && R.At.Z < Flight + 0.6);
				// (a carrier's stand on galleries and a flight deck that reach out past her side: nothing under them to slide on)
				if (R.Row == 0 && R.bSheer && !R.bHigh && !Out.bCarrier) Plated(Decks, S == 1 ? 1 : -1, R);
			}
		}
		Out.Deck.Tight.assign(F.Up.size(), 0);
		if (static_cast<size_t>(File["tight"]["of"].Num()) == F.Up.size())
		{
			// (runs of cells: how many are free, how many are not, and so on)
			size_t C = 0;
			uint8_t Is = 0;
			for (const LandJson::Json& Many : File["tight"]["runs"].Items)
			{
				for (size_t K = static_cast<size_t>(std::max(0.0, Many.Num())); K > 0 && C < Out.Deck.Tight.size(); --K) Out.Deck.Tight[C++] = Is;
				Is ^= 1;
			}
		}

		// Where men come up from below: floor with a bulkhead at its side.
		for (int C = 0; C < F.Cols * F.Rows; ++C)
		{
			if (!F.Stands(C) || F.Rooms[static_cast<size_t>(F.Room[static_cast<size_t>(C)])] < 60) continue;
			const int R = C / F.Cols, Co = C % F.Cols;
			const int Beside[2] = { R > 0 ? C - F.Cols : -1, R + 1 < F.Rows ? C + F.Cols : -1 };
			bool bDoor = false;
			for (const int B : Beside) bDoor = bDoor || (F.Stands(B) && F.Up[static_cast<size_t>(B)] > F.Up[static_cast<size_t>(C)] + 1.9f);
			if (bDoor && Co % 7 == 3) Out.Doors.push_back(C);
		}

		// The beats her deck hands walk: between two places on the same stretch, clear of the men at their posts and of all that
		// stands about on her deck.
		Floor Free = F;
		for (size_t C = 0; C < Free.Up.size(); ++C)
		{
			if (Free.Tight[C] != 0) Free.Up[C] = Floor::Nothing;
		}
		for (const Post& P : Out.Posts)
		{
			for (int Dr = -1; Dr <= 1; ++Dr)
			{
				for (int Dc = -1; Dc <= 1; ++Dc)
				{
					const int C = Free.At(P.At.X + Dc * 0.4, P.At.Y + Dr * 0.4);
					if (Free.Stands(C) && std::fabs(static_cast<double>(Free.Up[static_cast<size_t>(C)]) - P.At.Z) < 0.8) Free.Up[static_cast<size_t>(C)] = Floor::Nothing;
				}
			}
		}
		// (a flight deck's middle is the aircraft's: her deck hands have the last metres to its edge)
		double Middle = 0.0;
		if (Out.bCarrier)
		{
			std::vector<double> Off;
			for (int C = 0; C < F.Cols * F.Rows; ++C)
			{
				if (F.Stands(C) && std::fabs(F.Up[static_cast<size_t>(C)] - Flight) < 0.5f) Off.push_back(std::fabs(F.Middle(C).Y));
			}
			std::sort(Off.begin(), Off.end());
			Middle = std::min(0.30 * Out.Beam, Off[Off.size() * 97 / 100] - 2.7);
		}
		std::vector<int> Walks;
		for (int C = 0; C < F.Cols * F.Rows; ++C)
		{
			if (!Free.Stands(C) || F.Rooms[static_cast<size_t>(F.Room[static_cast<size_t>(C)])] < 160) continue;
			if (Out.bCarrier && F.Up[static_cast<size_t>(C)] > Flight - 0.5f && std::fabs(F.Middle(C).Y) < Middle) continue;
			Walks.push_back(C);
		}
		const int Want = Out.Long < 80.0 ? 2 : static_cast<int>(Out.Long / (Out.bCarrier ? 7.0 : 10.0));
		Field Down;
		for (uint32_t Try = 0; Try < 200 && !Walks.empty() && static_cast<int>(Out.Beats.size()) < Want; ++Try)
		{
			const int From = Walks[static_cast<size_t>(Own(Stir(4001u), Try * 2) * static_cast<double>(Walks.size()))];
			Spread(Free, { { From, 0.f } }, 46.f, Down);
			std::vector<int> Ends;
			for (const int C : Walks)
			{
				if (Down.Cost[static_cast<size_t>(C)] > 12.f && Down.Cost[static_cast<size_t>(C)] < 44.f && std::fabs(F.Up[static_cast<size_t>(C)] - F.Up[static_cast<size_t>(From)]) < 1.2f) Ends.push_back(C);
			}
			if (Ends.empty()) continue;
			Way W;
			if (!Trace(Free, Down, F.Middle(Ends[static_cast<size_t>(Own(Stir(4001u), Try * 2 + 1) * static_cast<double>(Ends.size()))]), W) || W.size() < 2) continue;
			// (no ladders on a beat)
			bool bLevel = true;
			for (size_t K = 1; K < W.size(); ++K) bLevel = bLevel && std::fabs(W[K].Z - W[K - 1].Z) < 0.6;
			if (bLevel) Out.Beats.push_back(std::move(W));
		}
		return true;
	}

	// ---- The crew.

	void Keep(Plan& Her, const std::vector<uint8_t>& Stays)
	{
		size_t Many = 0;
		for (size_t K = 0; K < Her.Posts.size(); ++K)
		{
			if (Stays[K]) Her.Posts[Many++] = Her.Posts[K];
		}
		if (Many == Her.Posts.size()) return;
		Her.Posts.resize(Many);
		if (Her.Gong.Good()) Her.Gong.Keep(Stays);
	}

	Place Tucked(const Man& Of, const Place& At, double& Facing)
	{
		if (Of.Tuck <= 0.0) return At;
		const double Share = Of.Tuck * Of.Tuck * (3.0 - 2.0 * Of.Tuck), C = Share * std::cos(Facing), S = Share * std::sin(Facing);
		Facing += Share * Of.TuckTurn;
		return { At.X + Of.TuckX * C - Of.TuckY * S, At.Y + Of.TuckX * S + Of.TuckY * C, At.Z };
	}

	void Shown(const Man& Of, int& OutA, int& OutB, float& OutShare)
	{
		// (at a gun that turns: between standing and crouched, at the same moment of his step)
		if (Of.Now == Move::Sidle && Of.Over >= 1.0 && Of.Low > 0.0)
		{
			PosesAt(Move::Sidle, Of.Time, OutA, OutB, OutShare);
			const int Down = FirstPose(Move::SidleLow) - FirstPose(Move::Sidle);
			if (Of.Low >= 1.0)
			{
				OutA += Down;
				OutB += Down;
				return;
			}
			OutA = OutShare < 0.5f ? OutA : OutB;
			OutB = OutA + Down;
			OutShare = static_cast<float>(Of.Low);
			return;
		}
		if (Of.Over < 1.0)
		{
			int A = 0, B = 0;
			float W = 0.f;
			PosesAt(Of.Was == Move::Sidle && Of.Low > 0.5 ? Move::SidleLow : Of.Was, Of.WasTime, A, B, W);
			OutA = W < 0.5f ? A : B;
			PosesAt(Of.Now == Move::Sidle && Of.Low > 0.5 ? Move::SidleLow : Of.Now, Of.Time, A, B, W);
			OutB = W < 0.5f ? A : B;
			const double E = std::clamp(Of.Over, 0.0, 1.0);
			OutShare = static_cast<float>(E * E * (3.0 - 2.0 * E));
			return;
		}
		PosesAt(Of.Now, Of.Time, OutA, OutB, OutShare);
	}

	double Crew::Roll()
	{
		Dice = Stir(Dice + 0x9E3779B9u);
		return static_cast<double>(Dice >> 8) / 16777216.0;
	}

	void Crew::Do(Man& M, Move What, double From)
	{
		if (M.Now == What) return;
		M.Was = M.Now;
		M.WasTime = M.Time;
		M.Now = What;
		M.Time = From >= 0.0 ? From : Roll() * ShipCrew::LongOf(What);
		M.Over = 0.0;
		if (What == Move::Duck || What == Move::Hunch) Shelters(M);
	}

	void Crew::Shelters(Man& M) const
	{
		// (down again before he had come back from it: there once more)
		if (M.Tuck > 0.0) return;
		M.TuckX = M.TuckY = M.TuckTurn = 0.0;
		const Post* P = StandsAt(M);
		if (!P) return;
		// (it is told from how he faces at his post, and he may be looking elsewhere)
		const double Off = Turned(P->Facing + M.Round * Degree - M.Facing), C = std::cos(Off), S = std::sin(Off);
		M.TuckX = P->DuckX * C - P->DuckY * S;
		M.TuckY = P->DuckX * S + P->DuckY * C;
		M.TuckTurn = Turned(P->DuckTurn + Off);
	}

	const Post* Crew::StandsAt(const Man& M) const
	{
		if (M.Post < 0 || M.bCalled || M.bLadder) return nullptr;
		const Post& P = Her->Posts[static_cast<size_t>(M.Post)];
		const Place At = P.Turns >= 0 ? Stood(P, M.Round, M.Low) : P.At;
		return Flat(M.At, At) < 0.3 && std::fabs(M.At.Z - At.Z) < 0.5 ? &P : nullptr;
	}

	void Crew::Ducks(Man& M, double From)
	{
		const Post* P = StandsAt(M);
		if (P && !P->bDucks) Do(M, P->Does == Move::Sit ? Move::Sit : Move::Hunch, -1.0);
		else Do(M, Move::Duck, From);
	}

	void Crew::Fall(Man& M)
	{
		// Back or on his face, whichever way there is deck for him to lie on; where there is none, in a gun's tub or on a
		// ladder's head, he goes down where he is.
		const double C = std::cos(M.Facing), S = std::sin(M.Facing);
		auto Room = [this, &M, C, S](double Far) { return Her->Deck.Clear(M.At, { M.At.X + Far * C, M.At.Y + Far * S, M.At.Z }); };
		const bool bFloor = M.Group == 0 && !M.bLadder && !M.bAboard, bBack = bFloor && Room(-1.9), bAhead = bFloor && Room(1.9);
		// (on a ladder to his gun: down it)
		const bool bHangs = M.bCalled && M.bLadder && M.Berth >= 0 && M.Stage > 0;
		M.Path.clear();
		if (bHangs)
		{
			bool bUp = false;
			const int Which = Holds(M, bUp);
			const bool bOut = Which >= 0 && M.At.Z < Her->Gong.Ladders[static_cast<size_t>(Which)].Head - 0.3;
			M.Path.push_back(bOut ? Her->Gong.Ladders[static_cast<size_t>(Which)].Foot : Her->Gong.Berths[static_cast<size_t>(M.Berth)].Way[M.Stage - 1].To);
		}
		M.State = Man::Is::Dead;
		Do(M, bHangs ? Move::FallBack : !bBack && !bAhead ? Move::Duck : bBack && (!bAhead || Roll() < 0.5) ? Move::FallBack : Move::FallAhead);
	}

	void Crew::Begin(const Plan& Of, uint32_t Seed, double Now, bool bCruising)
	{
		*this = Crew();
		Her = &Of;
		Clock = Now;
		Dice = Stir(Seed | 1u);
		AtGuns = Of.AtGuns;
		Lies.assign(Of.Turning.size(), Bearing());
		bLaid = false;
		Taken[0].assign(Of.Rails[0].size(), 0);
		Taken[1].assign(Of.Rails[1].size(), 0);
		uint32_t N = 0;
		auto Add = [this, Seed, &N](Job For)
		{
			Man M;
			M.Seed = Stir(Seed * 31u + ++N);
			M.For = For;
			M.Tall = static_cast<float>(0.955 + 0.09 * Own(M.Seed, 1));
			M.Pace = 0.90 + 0.2 * Own(M.Seed, 2);
			All.push_back(M);
		};
		for (size_t K = 0; K < Of.Posts.size(); ++K)
		{
			const Post& P = Of.Posts[K];
			Add(P.For);
			Man& M = All.back();
			M.Post = static_cast<int>(K);
			M.At = P.At;
			M.Facing = P.Facing;
			M.Group = P.Group;
			M.bAboard = P.bOn && P.Turns >= 0;
			M.Now = M.Was = P.Does;
			M.Time = Own(M.Seed, 3) * ShipCrew::LongOf(P.Does);
			M.Next = Now + 14.0 * Own(M.Seed, 4);
		}
		for (size_t K = 0; K < Of.Beats.size(); ++K)
		{
			Add(Of.bCarrier ? Job::Deck : Job::Hand);
			Man& M = All.back();
			M.State = M.After = Man::Is::OnBeat;
			M.Beat = static_cast<int>(K);
			M.Path = Of.Beats[K];
			// (already somewhere along it)
			M.Leg = 1 + static_cast<size_t>(Own(M.Seed, 5) * static_cast<double>(M.Path.size() - 1));
			const Place &A = M.Path[M.Leg - 1], &B = M.Path[M.Leg];
			const double W = Own(M.Seed, 6);
			M.At = { A.X + (B.X - A.X) * W, A.Y + (B.Y - A.Y) * W, A.Z };
			M.Facing = std::atan2(B.Y - A.Y, B.X - A.X);
			M.Now = M.Was = Move::Walk;
			M.Time = Own(M.Seed, 3) * ShipCrew::LongOf(Move::Walk);
		}
		if (bCruising && Of.Gong.Good()) Cruise(Seed);
	}

	void Crew::Cruise(uint32_t Seed)
	{
		bCruises = true;
		const Stations& S = Her->Gong;
		Doors.assign(S.Doors.size(), Doorman());
		std::map<int, std::vector<Man*>> Together; // the men on deck, by who is there together
		const auto Rest = [&S](Man& M, int Which, bool bDeck)
		{
			M.Berth = Which;
			const Berth& B = S.Berths[static_cast<size_t>(Which)];
			M.At = B.At;
			M.Facing = B.Facing;
			M.Group = 0;
			M.bAboard = false;
			M.bCap = true;
			M.bBelow = !bDeck;
			M.State = M.After = bDeck ? Man::Is::AtEase : Man::Is::Away;
			M.Now = M.Was = B.How == Berth::Is::Sits ? Move::SitDeck : B.How == Berth::Is::Rail ? Move::Rail : Own(M.Seed, 22) < 0.5 ? Move::Stand : Move::Ease;
			M.Time = Own(M.Seed, 3) * ShipCrew::LongOf(M.Now);
		};
		for (Man& M : All)
		{
			if (M.Post < 0) continue;
			const Post& P = Her->Posts[static_cast<size_t>(M.Post)];
			const std::array<int, 2>& Has = S.Of[static_cast<size_t>(M.Post)];
			// (the watch: her lookouts and officers, about one light gun in three with all her men, one in four of the others; and
			// whoever has no way to his post but the one he came by)
			if ((Has[0] < 0 && Has[1] < 0) || P.For == Job::Lookout || P.For == Job::Officer) continue;
			if (P.Gun > 0 ? Own(Seed, 1000u + static_cast<uint32_t>(P.Gun)) < 0.30 : Own(M.Seed, 21) < 0.25) continue;
			// (those who sit together are there together)
			const bool bDeck = Has[1] < 0 || (Has[0] >= 0 && Own(Seed, 5000u + static_cast<uint32_t>(S.Berths[static_cast<size_t>(Has[0])].With)) < 0.62);
			Rest(M, Has[bDeck ? 0 : 1], bDeck);
			if (bDeck) Together[S.Berths[static_cast<size_t>(M.Berth)].With].push_back(&M);
		}
		// (nobody talks to himself: whose friends are all on watch is below, where he has a way up from there)
		for (const auto& Each : Together)
		{
			Man& M = *Each.second.front();
			const int Under = S.Of[static_cast<size_t>(M.Post)][1];
			const Berth& B = S.Berths[static_cast<size_t>(M.Berth)];
			if (Each.second.size() > 1 || Under < 0 || B.How == Berth::Is::Rail) continue;
			if (std::count_if(S.Berths.begin(), S.Berths.end(), [&B](const Berth& O) { return O.How != Berth::Is::Below && O.With == B.With; }) > 1) Rest(M, Under, false);
		}
		Count();
	}

	void Crew::Call()
	{
		if (!Her || !bCruises) return;
		bCruises = false;
		bRuns = true;
		RungAt = Clock;
		// (out of a door one after another, the first of them once they have come up to it)
		std::vector<double> Next(Doors.size(), 0.0);
		for (Man& M : All)
		{
			if (M.Berth < 0 || M.State == Man::Is::Dead) continue;
			M.bCalled = true;
			M.Stage = 0;
			M.Clears = -1.0;
			M.Path.clear();
			if (M.bBelow)
			{
				const size_t D = static_cast<size_t>(Her->Gong.Berths[static_cast<size_t>(M.Berth)].With);
				double& Free = Next[D];
				if (Free <= 0.0) Free = Clock + 1.6 + 2.2 * Roll();
				M.Until = Free;
				Free += 0.80 + 0.5 * Roll();
				Doors[D].From = Doors[D].Until <= 0.0 ? M.Until : std::min(Doors[D].From, M.Until);
				Doors[D].Until = std::max(Doors[D].Until, M.Until);
				continue;
			}
			// (he looks up, takes it in, and is off)
			M.Until = Clock + 0.25 + 1.5 * Roll() * (M.Now == Move::SitDeck ? 0.6 : 1.0);
			if (M.State == Man::Is::AtEase) M.State = Man::Is::Called;
			M.After = Man::Is::Called;
		}
	}

	bool Crew::StepsOut(Man& M)
	{
		const Berth& B = Her->Gong.Berths[static_cast<size_t>(M.Berth)];
		Doorman& D = Doors[static_cast<size_t>(B.With)];
		const auto Stands = [this, &B](int K)
		{
			const Man& O = All[static_cast<size_t>(K)];
			return !O.bLadder && (Flat(O.At, B.At) < 0.6 || Flat(O.At, B.Way.front().To) < 0.6) && std::fabs(O.At.Z - B.At.Z) < 1.0;
		};
		if (Clock >= D.Next && (Clock > M.Until + LadderWait || std::none_of(Abroad.begin(), Abroad.end(), Stands)))
		{
			D.Next = Clock + 0.4;
			return true;
		}
		D.Until = std::max(D.Until, Clock);
		return false;
	}

	void Crew::Rests(Man& M, double Dt)
	{
		const Berth& B = Her->Gong.Berths[static_cast<size_t>(M.Berth)];
		M.Facing += std::clamp(Turned(B.Facing - M.Facing), -2.0 * Dt, 2.0 * Dt);
		if (Clock < M.Next || B.How == Berth::Is::Sits) return;
		const double R = Roll();
		if (B.How == Berth::Is::Rail) Do(M, R < 0.65 ? Move::Rail : R < 0.85 ? Move::Stand : Move::Ease, -1.0);
		else Do(M, R < 0.5 ? Move::Stand : R < 0.85 ? Move::Ease : Move::Point, -1.0);
		M.Next = Clock + 5.0 + 12.0 * Roll();
	}

	int Crew::Next(const Man& M) const
	{
		if (M.Berth < 0) return -1;
		const std::vector<Stretch>& His = Her->Gong.Berths[static_cast<size_t>(M.Berth)].Way;
		for (size_t K = M.Stage; K < His.size(); ++K)
		{
			if (His[K].How == Stretch::By::Rungs) return Her->Gong.Ladders[static_cast<size_t>(His[K].Ladder)].Beside;
		}
		return -1;
	}

	double Crew::Yields(const Man& M, double Heading, double& OutAside, bool& bOutQueues) const
	{
		OutAside = 0.0;
		bOutQueues = false;
		double Share = 1.0;
		const int Mine = Next(M);
		const double C = std::cos(Heading), S = std::sin(Heading);
		// (Abroad is in the order of their X)
		auto From = std::lower_bound(Abroad.begin(), Abroad.end(), M.At.X - 2.6, [this](int K, double X) { return All[static_cast<size_t>(K)].At.X < X; });
		for (; From != Abroad.end(); ++From)
		{
			const Man& O = All[static_cast<size_t>(*From)];
			if (O.At.X > M.At.X + 2.6) break;
			if (&O == &M || std::fabs(O.At.Z - M.At.Z) > 1.0 || O.State != Man::Is::Called) continue;
			const double Dx = O.At.X - M.At.X, Dy = O.At.Y - M.At.Y, Ahead = Dx * C + Dy * S, Beside = Dy * C - Dx * S;
			if (Ahead <= 0.0 || std::fabs(Beside) > 0.55) continue;
			// (before a ladder they wait for one another, whichever way a man looks who is about to climb down it)
			const bool bBefore = Mine >= 0 && Ahead < 0.95 && Next(O) == Mine && Flat(O.At, Her->Gong.Ladders[static_cast<size_t>(Mine)].Foot) < Flat(M.At, Her->Gong.Ladders[static_cast<size_t>(Mine)].Foot);
			const double With = bBefore ? 1.0 : std::cos(O.Facing - Heading);
			// (each a step to his own right as they meet)
			if (With < -0.4 && Ahead < 2.6 && !O.bLadder) OutAside = 0.27;
			// (of two who come to one place at once, the one who came up first goes first)
			else if (With >= -0.4 && Ahead < 0.95 && std::fabs(Beside) < 0.42 && (With > 0.7 || &O < &M))
			{
				Share = std::min(Share, std::clamp((Ahead - 0.45) / 0.5, 0.0, 1.0));
				bOutQueues = bOutQueues || bBefore;
			}
		}
		return Share;
	}

	namespace
	{
		/** What stands in a man's way, or a ledge he has to get up onto or down off: the stretches of his way that are one movement. */
		struct Hurdle
		{
			size_t End = 0;    // the first stretch behind it
			Place To;
			double Rise = 0.0, Fall = 0.0;
			double Edge = 0.5; // the share of the level way before the wall, or before the ledge's edge
			Move How = Move::Vault;
			bool bLow = false; // no higher than his knee: he takes it in his run
		};
		Hurdle HurdleAt(const std::vector<Stretch>& Way, size_t Stage, const Place& From)
		{
			Hurdle H;
			double Up = From.Z, Was = From.Z;
			bool bAcross = false;
			for (H.End = Stage; H.End < Way.size(); ++H.End)
			{
				const Stretch& S = Way[H.End];
				if (S.How != Stretch::By::Hands && S.How != Stretch::By::Over) break;
				if (bAcross && (S.How == Stretch::By::Over || S.To.Z > Was)) break;
				bAcross = bAcross || S.How == Stretch::By::Over;
				if (S.Edge > 0.0) H.Edge = S.Edge;
				Up = std::max(Up, S.To.Z);
				Was = S.To.Z;
				H.To = S.To;
			}
			H.Rise = Up - From.Z;
			H.Fall = Up - H.To.Z;
			H.bLow = std::max(H.Rise, H.Fall) < WallLeast;
			H.How = H.Rise < 0.35 ? Move::Hop : H.Fall < 0.60 ? Move::Mantle : Move::Vault;
			return H;
		}

		/** A ladder's head on his way: how he goes off it, or onto it from there. */
		struct Head
		{
			const Ladder* Of = nullptr; // none: he goes by it as he is
			bool bUp = true;
			Move How = Move::Crest;     // onto a deck, or Board: over a rim
			Place Top, Off;             // where he hangs at the head, and where he stands once he is off it
			double Rise = CrestRise, Fall = 0.0;
			size_t End = 0;             // the first stretch behind it
		};
		/** Stage: the ladder itself, on his way up it; else what lies before the ladder he goes down by, From where he began that. */
		Head HeadAt(const Stations& Gong, const std::vector<Stretch>& Way, size_t Stage, const Place& From)
		{
			Head H;
			H.bUp = Way[Stage].How == Stretch::By::Rungs;
			const size_t First = H.bUp ? Stage + 1 : Stage;
			if (H.bUp && (Way[Stage].To.Z <= From.Z || First >= Way.size() || Way[First].How != Stretch::By::Over)) return H;
			const Hurdle Off = HurdleAt(Way, First, H.bUp ? Way[Stage].To : From);
			if (!H.bUp && (Off.End >= Way.size() || Way[Off.End].How != Stretch::By::Rungs || Way[Off.End].To.Z >= Off.To.Z)) return H;
			const Ladder& L = Gong.Ladders[static_cast<size_t>(Way[H.bUp ? Stage : Off.End].Ladder)];
			H.Top = H.bUp ? Way[Stage].To : Off.To;
			H.Off = H.bUp ? Off.To : From;
			// (the deck or the wall lies straight behind the rungs, but for a few of a mast's)
			const double Dx = H.Off.X - H.Top.X, Dy = H.Off.Y - H.Top.Y, In = -(Dx * L.OutX + Dy * L.OutY);
			if (In < 0.15 || std::fabs(Dx * L.OutY - Dy * L.OutX) > 0.2) return H;
			H.Of = &L;
			H.End = Off.End;
			H.Fall = H.Top.Z - H.Off.Z;
			if (H.Fall >= WallLeast)
			{
				H.How = Move::Board;
				H.Rise = BoardRise;
				return H;
			}
			// (no farther than it sets him down: the rest of it on his feet)
			const double Far = std::hypot(Dx, Dy), Share = std::min(1.0, CrestRun / Far);
			const bool bAll = Far < CrestRun + 0.03 && std::fabs(H.Fall) < 0.05;
			if (!bAll) H.Off = { H.Top.X + Dx * Share, H.Top.Y + Dy * Share, H.Top.Z };
			H.Fall = 0.0;
			H.End = bAll ? Off.End : H.bUp ? Stage + 1 : Off.End - 1;
			return H;
		}
	}

	int Crew::Holds(const Man& M, bool& bOutUp) const
	{
		if (!M.bLadder || M.Berth < 0) return -1;
		const Berth& His = Her->Gong.Berths[static_cast<size_t>(M.Berth)];
		size_t K = M.Stage;
		// (on his way out onto it)
		while ((M.Now == Move::Crest || M.Now == Move::Board) && K < His.Way.size() && His.Way[K].How != Stretch::By::Rungs) ++K;
		if (K >= His.Way.size() || His.Way[K].How != Stretch::By::Rungs) return -1;
		bOutUp = His.Way[K].To.Z > (K > 0 ? His.Way[K - 1].To : His.At).Z;
		return His.Way[K].Ladder;
	}

	bool Crew::Free(const Man& M, int Which, bool bUp, double Z, bool bOn) const
	{
		for (const int K : Abroad)
		{
			const Man& O = All[static_cast<size_t>(K)];
			bool bHisUp = false;
			if (&O == &M || O.State != Man::Is::Called) continue;
			const int His = Holds(O, bHisUp);
			if (His < 0 || Her->Gong.Ladders[static_cast<size_t>(His)].Beside != Her->Gong.Ladders[static_cast<size_t>(Which)].Beside) continue;
			const double Gap = bUp ? O.At.Z - Z : Z - O.At.Z;
			if (bHisUp != bUp ? !bOn : Gap >= 0.0 ? Gap < LadderGap && (Gap > 0.0 || &O < &M) : !bOn) return false;
		}
		return true;
	}

	bool Crew::Heads(Man& M, double& Left, const Place& Top, const Place& Off, Move How, double Rise, double Fall, bool bUp, int Which)
	{
		const Ladder& L = Her->Gong.Ladders[static_cast<size_t>(Which)];
		const double Long = ShipCrew::LongOf(How) / M.Pace, Turn = Turned(std::atan2(-L.OutY, -L.OutX) - M.Facing);
		if (M.Clears < 0.0)
		{
			M.Took = M.At;
			// (down it: his back to the drop first)
			const bool bTurned = bUp || std::fabs(Turn) < 0.4;
			if (!bTurned || (M.Waits < LadderWait && !Free(M, Which, bUp, bUp ? M.At.Z : Top.Z, bUp)))
			{
				if (bTurned) M.Waits += Left;
				M.bLadder = bUp && M.At.Z > L.Foot.Z + 0.05;
				if (!M.bLadder) Do(M, Move::Stand, -1.0);
				M.Facing += std::clamp(Turn, -8.0 * Left, 8.0 * Left);
				Left = 0.0;
				return false;
			}
			M.Clears = 0.0;
		}
		// (a low ladder: he is part of the way through it at its foot)
		const double Foot = Top.Z - Rise, Low = bUp ? M.Took.Z : L.Foot.Z;
		double From = 0.0;
		if (Low > Foot + 1e-6)
		{
			double Most = 0.42;
			for (int K = 0; K < 24; ++K) (Foot + HighAt(How, 0.5 * (From + Most), Rise, Fall) < Low ? From : Most) = 0.5 * (From + Most);
		}
		const double Spent = std::min(Left, (1.0 - From) * Long - M.Clears);
		M.Clears += Spent;
		Left -= Spent;
		const double U = std::clamp(bUp ? From + M.Clears / Long : 1.0 - M.Clears / Long, From, 1.0), Across = AcrossAt(How, U);
		M.Facing += std::clamp(Turn, -8.0 * Spent, 8.0 * Spent);
		M.At = { Top.X + (Off.X - Top.X) * Across, Top.Y + (Off.Y - Top.Y) * Across, Foot + HighAt(How, U, Rise, Fall) };
		M.bLadder = true;
		// (his poses on the rungs run into these)
		const bool bOn = M.Now == Move::Rungs;
		Do(M, How, 0.0);
		if (bOn) M.Over = 1.0;
		M.Time = std::min(U, 0.999) * ShipCrew::LongOf(How);
		if (M.Clears < (1.0 - From) * Long - 1e-9) return false;
		M.At = bUp ? Off : Place { Top.X, Top.Y, std::max(Foot, L.Foot.Z) };
		M.Clears = -1.0;
		return true;
	}

	bool Crew::Clears(Man& M, double& Left, double Slow, Move Gait)
	{
		const std::vector<Stretch>& His = Her->Gong.Berths[static_cast<size_t>(M.Berth)].Way;
		if (M.Clears < 0.0) M.Took = M.At;
		Hurdle H = HurdleAt(His, M.Stage, M.Took);
		if (const Head Down = HeadAt(Her->Gong, His, M.Stage, M.Took); Down.Of)
		{
			if (Down.End == H.End)
			{
				if (!Heads(M, Left, Down.Top, Down.Off, Down.How, Down.Rise, Down.Fall, false, His[H.End].Ladder)) return false;
				M.Stage = Down.End;
				return true;
			}
			// (on his feet as far as he turns round before it)
			H.To = Down.Off;
			H.End = Down.End;
		}
		const double Far = Flat(M.Took, H.To), Long = H.bLow ? std::max(0.25, Far / (PaceOf(Gait) * M.Pace * Slow)) : ShipCrew::LongOf(H.How) / M.Pace;
		const double Off = Far > 0.05 ? Turned(std::atan2(H.To.Y - M.Took.Y, H.To.X - M.Took.X) - M.Facing) : 0.0;
		if (M.Clears < 0.0)
		{
			// (one after the other: the next when the one before him is off the rim; and his face to it first)
			bool bFree = H.bLow || std::fabs(Off) < 0.9;
			for (const int K : Abroad)
			{
				const Man& O = All[static_cast<size_t>(K)];
				if (&O == &M || H.bLow || O.State != Man::Is::Called || O.Clears < 0.0 || Flat(O.Took, M.At) > 0.5 || std::fabs(O.Took.Z - M.At.Z) > 0.5) continue;
				bFree = bFree && O.Clears > (H.How == Move::Hop ? 0.62 : 0.80) * ShipCrew::LongOf(H.How);
			}
			if (!bFree && M.Waits < 5.0)
			{
				M.Waits += Left;
				Do(M, Move::Stand, -1.0);
				M.Facing += std::clamp(Off, -8.0 * Left, 8.0 * Left);
				Left = 0.0;
				return false;
			}
			M.Clears = 0.0;
		}
		const double Spent = std::min(Left, Long - M.Clears);
		M.Clears += Spent;
		Left -= Spent;
		const double U = std::clamp(M.Clears / Long, 0.0, 1.0);
		M.Facing += std::clamp(Off, -8.0 * Spent, 8.0 * Spent);
		const double Across = H.bLow ? U : AcrossAt(H.How, U, std::max(0.1, Far), H.Edge * std::max(0.1, Far));
		const double Low = H.Rise * std::clamp(U / 0.35, 0.0, 1.0) - H.Fall * std::clamp((U - 0.65) / 0.35, 0.0, 1.0);
		M.At = { M.Took.X + (H.To.X - M.Took.X) * Across, M.Took.Y + (H.To.Y - M.Took.Y) * Across, M.Took.Z + (H.bLow ? Low : HighAt(H.How, U, H.Rise, H.Fall)) };
		if (H.bLow) Do(M, Gait, -1.0);
		else
		{
			M.bLadder = true;
			Do(M, H.How, 0.0);
			M.Time = std::min(U, 0.999) * ShipCrew::LongOf(H.How);
		}
		if (U < 1.0) return false;
		M.At = H.To;
		M.Clears = -1.0;
		M.Stage = H.End;
		return true;
	}

	bool Crew::Runs(Man& M, double Dt, double Slow, Move Gait)
	{
		const std::vector<Stretch>& His = Her->Gong.Berths[static_cast<size_t>(M.Berth)].Way;
		M.At.X -= M.AsideX;
		M.At.Y -= M.AsideY;
		double Left = Dt, Aside = 0.0;
		M.bLadder = false;
		while (M.Stage < His.size() && Left > 1e-9)
		{
			const Stretch& S = His[M.Stage];
			if (S.How == Stretch::By::Over || S.How == Stretch::By::Hands)
			{
				if (!Clears(M, Left, Slow, Gait)) break;
				continue;
			}
			Place Goal = S.To;
			if (S.How == Stretch::By::Rungs)
			{
				const Head Up = HeadAt(Her->Gong, His, M.Stage, M.Clears < 0.0 ? M.At : M.Took);
				if (Up.Of && (M.Clears >= 0.0 || M.At.Z >= Up.Top.Z - Up.Rise - 1e-6))
				{
					if (!Heads(M, Left, Up.Top, Up.Off, Up.How, Up.Rise, Up.Fall, true, S.Ladder)) break;
					M.Stage = Up.End;
					continue;
				}
				if (Up.Of) Goal.Z = Up.Top.Z - Up.Rise;
			}
			const double Dx = Goal.X - M.At.X, Dy = Goal.Y - M.At.Y, Dz = Goal.Z - M.At.Z, Far = std::sqrt(Dx * Dx + Dy * Dy + Dz * Dz);
			if (Far < 0.004)
			{
				if (Goal.Z < S.To.Z) M.At = Goal;
				else ++M.Stage;
				continue;
			}
			// Where he looks: on his feet a man's length on along his way, not at every small corner of it.
			double Look = M.Facing;
			if (S.How == Stretch::By::Rungs)
			{
				const Ladder& L = Her->Gong.Ladders[static_cast<size_t>(S.Ladder)];
				Look = std::atan2(-L.OutY, -L.OutX);
			}
			else
			{
				Place To = S.To;
				for (size_t K = M.Stage; K < His.size() && Flat(M.At, To) < 0.7 && His[K].How != Stretch::By::Rungs; ++K) To = His[K].To;
				if (Flat(M.At, To) > 0.05) Look = std::atan2(To.Y - M.At.Y, To.X - M.At.X);
			}
			const double Off = Turned(Look - M.Facing);
			double Speed = 0.0;
			switch (S.How)
			{
			case Stretch::By::Foot: Speed = PaceOf(Gait) * M.Pace * Slow; break;
			case Stretch::By::Stairs: Speed = 1.35 * M.Pace * Slow; break;
			default: Speed = (Dz > 0.0 ? 1.25 : 1.75) * M.Pace; break;
			}
			if (S.How == Stretch::By::Rungs)
			{
				// Nobody waits for ever.
				const bool bOn = M.Stage > 0 && std::fabs(M.At.Z - His[M.Stage - 1].To.Z) > 0.02;
				const bool bFree = Free(M, S.Ladder, Dz > 0.0, M.At.Z, bOn);
				if (!bFree && M.Waits < LadderWait)
				{
					M.Waits += Left;
					M.bLadder = bOn;
					if (!bOn) Do(M, Move::Stand, -1.0);
					M.Facing += std::clamp(Off, -7.0 * Left, 7.0 * Left);
					break;
				}
				if (bFree) M.Waits = 0.0;
				M.bLadder = true;
				const bool bFrom = M.Now == Move::Crest || M.Now == Move::Board;
				Do(M, Move::Rungs, 0.0);
				if (bFrom) M.Over = 1.0;
				if (std::fabs(Off) > 0.8) Speed *= 0.3;
			}
			else
			{
				double Step = 0.0;
				bool bQueues = false;
				const double Share = M.Waits < 3.0 ? Yields(M, Look, Step, bQueues) : 1.0;
				if (S.How == Stretch::By::Foot) Aside = Step;
				if (Share < 0.15)
				{
					M.Waits += bQueues ? 3.0 / LadderWait * Left : Left;
					Do(M, Move::Stand, -1.0);
					M.Facing += std::clamp(Off, -7.0 * Left, 7.0 * Left);
					break;
				}
				M.Waits = std::max(0.0, M.Waits - 0.5 * Left);
				Speed *= Share;
				Do(M, S.How == Stretch::By::Stairs ? (Dz > 0.0 ? Move::Mount : Move::Descend) : Speed < 1.6 ? Move::Walk : Gait, -1.0);
			}
			const double Go = std::min(Speed * Left, Far), Spent = Go / Speed;
			M.Facing += std::clamp(Off, -8.0 * Spent, 8.0 * Spent);
			M.At = { M.At.X + Dx / Far * Go, M.At.Y + Dy / Far * Go, M.At.Z + Dz / Far * Go };
			if (S.How == Stretch::By::Stairs && M.Stage > 0)
			{
				// (a tread to a foot, wherever on the flight he is)
				const double High = std::fabs(S.To.Z - His[M.Stage - 1].To.Z), Many = std::max(1.0, std::round(High / TreadRise));
				const double Done = std::fabs(M.At.Z - His[M.Stage - 1].To.Z) / std::max(0.01, High) * Many + (M.Seed & 1u);
				M.Time = 0.5 * Done - std::floor(0.5 * Done);
			}
			else if (S.How == Stretch::By::Rungs) M.Time = RungsAt(Her->Gong.Ladders[static_cast<size_t>(S.Ladder)].Head - M.At.Z);
			Left -= Spent;
			if (Go >= Far - 1e-9 && Goal.Z >= S.To.Z - 1e-9) ++M.Stage;
		}
		// (what he steps aside for another, and back again)
		const double Wx = -std::sin(M.Facing) * Aside - M.AsideX, Wy = std::cos(M.Facing) * Aside - M.AsideY, Far = std::hypot(Wx, Wy);
		const double By = Far > 1.1 * Dt ? 1.1 * Dt / Far : 1.0;
		M.AsideX += Wx * By;
		M.AsideY += Wy * By;
		M.At.X += M.AsideX;
		M.At.Y += M.AsideY;
		return M.Stage >= His.size();
	}

	void Crew::Takes(Man& M)
	{
		const Post& P = Her->Posts[static_cast<size_t>(M.Post)];
		M.State = Man::Is::AtPost;
		M.bRounds = true;
		M.bAboard = P.bOn && P.Turns >= 0;
		M.bCalled = M.bCap = M.bLadder = false;
		M.Clears = -1.0;
		M.AsideX = M.AsideY = 0.0;
	}

	bool Crew::Walk(Man& M, double Dt, double Speed, Move Gait)
	{
		double Left = Speed * Dt;
		M.bLadder = false;
		while (M.Leg < M.Path.size() && Left > 0.0)
		{
			const Place& To = M.Path[M.Leg];
			const double Far = Flat(M.At, To), Rise = To.Z - M.At.Z;
			const bool bLadder = M.Leg > 0 && std::fabs(To.Z - M.Path[M.Leg - 1].Z) > static_cast<double>(Stride) + 0.02 && Flat(To, M.Path[M.Leg - 1]) < 1.6;
			if (bLadder && std::fabs(Rise) > 0.04)
			{
				// Down a ladder his face to it, his feet a hand's breadth clear of the plating; up it the same way.
				M.bLadder = true;
				const Place& From = M.Path[M.Leg - 1];
				const bool bDown = To.Z < From.Z;
				const Place& Foot = bDown ? To : From;
				const Place& Head = bDown ? From : To;
				const double Face = std::atan2(Head.Y - Foot.Y, Head.X - Foot.X);
				const Place On { Foot.X + 0.05 * std::cos(Face), Foot.Y + 0.05 * std::sin(Face), 0.0 };
				M.At.X += std::clamp((On.X - M.At.X) * std::min(1.0, 7.0 * Dt), -2.2 * Dt, 2.2 * Dt);
				M.At.Y += std::clamp((On.Y - M.At.Y) * std::min(1.0, 7.0 * Dt), -2.2 * Dt, 2.2 * Dt);
				M.At.Z += std::clamp(Rise, -1.7 * Dt, 1.1 * Dt);
				M.Facing += Turned(Face - M.Facing) * std::min(1.0, 9.0 * Dt);
				Do(M, Move::Climb);
				return false;
			}
			Do(M, Gait, -1.0);
			if (Far < 0.05)
			{
				M.At.Z += std::clamp(Rise, -2.5 * Dt, 2.5 * Dt);
				if (std::fabs(To.Z - M.At.Z) > 0.03) return false;
				++M.Leg;
				continue;
			}
			const double Go = std::min(Left, Far);
			const double Want = std::atan2(To.Y - M.At.Y, To.X - M.At.X), Off = Turned(Want - M.Facing);
			M.Facing += std::clamp(Off, -7.0 * Dt, 7.0 * Dt);
			M.At.X += (To.X - M.At.X) / Far * Go;
			M.At.Y += (To.Y - M.At.Y) / Far * Go;
			const int C = Her->Deck.At(M.At.X, M.At.Y);
			const double Floor = Her->Deck.Stands(C) && std::fabs(static_cast<double>(Her->Deck.Up[static_cast<size_t>(C)]) - M.At.Z) < 0.8 ? static_cast<double>(Her->Deck.Up[static_cast<size_t>(C)]) : To.Z;
			// (off a ladder his height is the ladder's end's, whatever the cell he is over says)
			M.At.Z += std::clamp((bLadder ? To.Z : Floor) - M.At.Z, -2.5 * Dt, 2.5 * Dt);
			Left -= Go;
			if (Go >= Far - 1e-9) ++M.Leg;
		}
		return M.Leg >= M.Path.size();
	}

	namespace
	{
		/** How much nearer to his gun a man has to step so far round from his post, metres. */
		double Nearer(const Post& P, double Round)
		{
			const double At = Round / 10.0 - 36.0 * std::floor(Round / 360.0);
			const size_t A = static_cast<size_t>(At) % 36, B = (A + 1) % 36;
			const double W = At - std::floor(At);
			return 0.15 * (std::max(0, static_cast<int>(P.Room[A])) * (1.0 - W) + std::max(0, static_cast<int>(P.Room[B])) * W);
		}
		/** The way from Round to where he is to stand for a gun turned to Turn, degrees: the shorter way round, or, where he has not
		 * room all the way, the one he can go, as far as he can go it. */
		double WayRound(const Post& P, double Round, double Turn)
		{
			const double Short = Turned((Turn - Round) * Degree) / Degree;
			if (P.bOn || std::find(P.Room.begin(), P.Room.end(), static_cast<int8_t>(-1)) == P.Room.end()) return Short;
			int Ahead = 0, Back = 0;
			while (Ahead < 35 && P.Room[static_cast<size_t>(Ahead) + 1] >= 0) ++Ahead;
			while (Back < 35 && P.Room[static_cast<size_t>(35 - Back)] >= 0) ++Back;
			// (Round is from -Back to Ahead, in tens of degrees: whichever of the ways she can have come there is nearest to those)
			double Best = 0.0, Least = 1e9;
			for (const double To : { Turned(Turn * Degree) / Degree - 360.0, Turned(Turn * Degree) / Degree, Turned(Turn * Degree) / Degree + 360.0 })
			{
				const double Stops = std::clamp(To, -10.0 * Back, 10.0 * Ahead), Off = 1000.0 * std::fabs(To - Stops) + std::fabs(Stops - Round);
				if (Off < Least)
				{
					Least = Off;
					Best = Stops;
				}
			}
			return Best - Round;
		}
		/** How far down the man at her shoulder rests is, 0 to 1: as she points up her grips come down to his belt, and he under her. */
		double UnderHer(const Turner& Gun, double Raise)
		{
			return std::clamp((Gun.Lift + Raise - 26.0) / 34.0, 0.0, 1.0);
		}
		/** Where a man at a gun that turns stands, so far round her from his post. */
		Place About(const Turner& Gun, const Post& P, double Round, double Low)
		{
			const double X = P.At.X - Gun.X, Y = P.At.Y - Gun.Y, Off = std::max(1e-3, std::hypot(X, Y));
			double By = P.bOn ? 1.0 : 1.0 - Nearer(P, Round) / Off;
			// (at her shoulder rests: these come in toward her as she points up)
			if (Low > 0.0) By = std::min(By, std::max(By - 0.18 * Low / Off, 0.62 / Off));
			const double C = By * std::cos(Round * Degree), S = By * std::sin(Round * Degree);
			return { Gun.X + X * C - Y * S, Gun.Y + X * S + Y * C, P.At.Z };
		}
	}

	Beside StoodBy(const Plan& Her, const Post& P, const Laid& Lies)
	{
		const Turner& Gun = Her.Turning[static_cast<size_t>(P.Turns)];
		const double Round = WayRound(P, 0.0, Lies.Turn);
		Beside Out;
		Out.Left = Turned((Lies.Turn - Round) * Degree) / Degree;
		Out.Low = !P.bOn && P.Does == Move::Aim ? UnderHer(Gun, Lies.Raise) : 0.0;
		Out.At = About(Gun, P, Round, Out.Low);
		return Out;
	}

	void Crew::Lay(const std::vector<Laid>& Guns)
	{
		for (Bearing& B : Lies)
		{
			B.Turn = B.Raise = 0.0;
			B.bTold = false;
		}
		for (const Laid& G : Guns)
		{
			for (size_t K = 0; K < Lies.size(); ++K)
			{
				if (Her->Turning[K].N != G.N) continue;
				Lies[K].Turn = G.Turn;
				Lies[K].Raise = G.Raise;
				Lies[K].bTold = true;
			}
		}
		const double Most = bLaid ? 20.0 * Degree : 0.0;
		bLaid = true;
		for (Man& M : All)
		{
			const int Turns = M.Post < 0 || (M.State != Man::Is::AtPost && !M.bAboard) ? -1 : Her->Posts[static_cast<size_t>(M.Post)].Turns;
			if (Turns < 0 || std::fabs(Turned((Lies[static_cast<size_t>(Turns)].Turn - Lies[static_cast<size_t>(Turns)].Was) * Degree)) <= Most) continue;
			if (M.bAboard) Carried(M);
			if (M.State != Man::Is::AtPost) continue;
			const Post& P = Her->Posts[static_cast<size_t>(M.Post)];
			M.Round += WayRound(P, M.Round, Lies[static_cast<size_t>(Turns)].Turn);
			M.At = Stood(P, M.Round, M.Low);
			M.Facing = P.Facing + M.Round * Degree;
			M.Owes = 0.0;
			M.bRounds = false;
		}
		for (Bearing& B : Lies)
		{
			if (std::fabs(Turned((B.Turn - B.Was) * Degree)) > Most) B.Was = B.Turn;
		}
	}

	Place Crew::Stood(const Post& P, double Round, double Low) const
	{
		return About(Her->Turning[static_cast<size_t>(P.Turns)], P, Round, Low);
	}

	void Crew::Sidles(Man& M, double Dt)
	{
		if (M.Now != Move::Sidle)
		{
			Do(M, Move::Sidle);
			M.Owes = 0.0;
			return;
		}
		// (his time is how far he is through a step, -1 to 1, to his left below 0. A foot goes out once she has taken him half a step
		// from where they stand, and a step once begun is made to its end)
		double At = M.Time - Dt;
		const double To = At > 1e-6 ? 1.0 : At < -1e-6 ? -1.0 : M.Owes > 0.55 * SidleStep ? 1.0 : M.Owes < -0.55 * SidleStep ? -1.0 : 0.0;
		At += To * std::clamp(3.0 * std::fabs(M.Owes) / SidleStep, 1.6, 3.5) * Dt;
		if (At * To >= 1.0)
		{
			M.Owes -= To * SidleStep;
			At = M.Owes * To > 0.55 * SidleStep ? At - To : 0.0;
		}
		M.Time = To == 0.0 ? 0.0 : At;
	}

	void Crew::Around(Man& M)
	{
		if (M.Post < 0 || M.Path.empty()) return;
		const Post& P = Her->Posts[static_cast<size_t>(M.Post)];
		if (P.Turns < 0 || std::fabs(M.Round - M.Since) < 5.0) return;
		const double Back = P.bOn ? Turned((M.Since - M.Round) * Degree) / Degree : M.Since - M.Round;
		const int Steps = static_cast<int>(std::ceil(std::fabs(Back) / 20.0));
		Way First;
		for (int K = 0; K < Steps; ++K) First.push_back(Stood(P, M.Round + Back * K / Steps));
		M.Path.insert(M.Path.begin(), First.begin(), First.end());
		M.Since = M.Round;
	}

	void Crew::Carried(Man& M)
	{
		const int Turns = Her->Posts[static_cast<size_t>(M.Post)].Turns;
		const Turner& Gun = Her->Turning[static_cast<size_t>(Turns)];
		const double By = Turned((Lies[static_cast<size_t>(Turns)].Turn - Lies[static_cast<size_t>(Turns)].Was) * Degree);
		const double X = M.At.X - Gun.X, Y = M.At.Y - Gun.Y, C = std::cos(By), S = std::sin(By);
		M.At.X = Gun.X + X * C - Y * S;
		M.At.Y = Gun.Y + X * S + Y * C;
		M.Facing += By;
		M.Round += By / Degree;
	}

	bool Crew::GoesRound(Man& M, double Dt)
	{
		const Post& P = Her->Posts[static_cast<size_t>(M.Post)];
		if (P.Turns < 0 || (!M.bAboard && Flat(M.At, Stood(P, M.Round, M.Low)) > 0.6)) return true;
		const Turner& Gun = Her->Turning[static_cast<size_t>(P.Turns)];
		const Bearing& Lie = Lies[static_cast<size_t>(P.Turns)];
		const bool bRests = P.Does == Move::Aim && !P.bOn;
		const double Off = std::max(0.3, Flat(M.At, { Gun.X, Gun.Y, 0.0 }));
		const double Left = WayRound(P, M.Round, Lie.Turn), Arc = std::fabs(Left) * Degree * Off;
		if (!P.bOn && !bRests && !M.bRounds)
		{
			// (whoever stands about her stays where he is until she has gone some way round from him; not with a round half in)
			const bool bIdle = P.Does == Move::Stand || P.Does == Move::Ease || P.Does == Move::Rail || P.Does == Move::Point || P.Does == Move::Look;
			const double Lets = bIdle ? 0.45 + 0.35 * Own(M.Seed, 14) : 0.25 + 0.20 * Own(M.Seed, 14);
			M.bRounds = Arc > Lets && (!M.bBusy || Arc > Lets + 0.3);
		}
		// (she has gone through where he has no room, and he can only come to her from the other side)
		if (bRests && std::fabs(Left) > 20.0) M.bRounds = true;
		if (M.bRounds)
		{
			const Move Gait = Arc > (M.Now == Move::Run ? 0.5 : 1.3) ? Move::Run : P.Does == Move::Load || P.Does == Move::Reach ? Move::Carry : Move::Walk;
			const double Most = PaceOf(Gait) * M.Pace * Dt / Off / Degree;
			M.bRounds = std::fabs(Left) > Most + 0.06 / Off / Degree;
			M.Round += std::clamp(Left, -Most, Most);
			if (M.bRounds)
			{
				Do(M, Gait, -1.0);
				const double Goes = std::atan2(M.At.Y - Gun.Y, M.At.X - Gun.X) + (Left > 0.0 ? 0.5 : -0.5) * Pi;
				M.Facing += std::clamp(Turned(Goes - M.Facing), -7.0 * Dt, 7.0 * Dt);
				M.bBusy = false;
			}
			else if (!bRests) Do(M, P.Does, P.For == Job::Gunner ? 0.0 : -1.0);
		}
		else if (bRests)
		{
			// (his shoulders are in her rests: he goes as she goes)
			M.Round += Left;
			M.Facing += Left * Degree;
			M.Owes += Left * Degree * Off;
		}
		const double Under = bRests && !M.bRounds && Lie.bTold ? UnderHer(Gun, Lie.Raise) : 0.0;
		M.Low += std::clamp(Under - M.Low, -2.0 * Dt, 2.0 * Dt);
		// (no faster than a man can: he may come back to his post from beside it, or have to step in past a locker)
		const Place At = Stood(P, M.Round, M.Low);
		const double Far = Flat(M.At, At), By = M.bAboard || Far <= 6.0 * Dt ? 1.0 : 6.0 * Dt / Far;
		M.At = { M.At.X + (At.X - M.At.X) * By, M.At.Y + (At.Y - M.At.Y) * By, M.At.Z + std::clamp(At.Z - M.At.Z, -2.5 * Dt, 2.5 * Dt) };
		return !M.bRounds;
	}

	void Crew::Works(Man& M, double Dt, bool bFights, const std::vector<double>* Guns)
	{
		const Post& P = Her->Posts[static_cast<size_t>(M.Post)];
		if (Guns && P.Gun > 0) bFights = !bLost && static_cast<size_t>(P.Gun) < Guns->size() && (*Guns)[static_cast<size_t>(P.Gun)] > Clock;
		if (!GoesRound(M, Dt)) return;
		// (she has gone where he has no room to follow: he waits with it in his hands)
		if (P.Turns >= 0 && !P.bOn && bFights) bFights = std::fabs(Turned((Lies[static_cast<size_t>(P.Turns)].Turn - M.Round) * Degree)) * Flat(M.At, { Her->Turning[static_cast<size_t>(P.Turns)].X, Her->Turning[static_cast<size_t>(P.Turns)].Y, 0.0 }) < 1.1;
		const double Off = Turned(P.Facing + M.Round * Degree - M.Facing);
		M.Facing += std::clamp(Off, -4.0 * Dt, 4.0 * Dt);
		M.Group = P.Group;
		const bool bLoads = P.Does == Move::Load || P.Does == Move::Reach || P.Does == Move::Drum || P.Does == Move::Pass;
		if (P.Does == Move::Aim)
		{
			// (bursts of a second or two)
			if (Clock >= M.Next)
			{
				M.bBusy = bFights && !M.bBusy;
				M.Next = Clock + (M.bBusy ? 0.8 + 1.8 * Roll() : 0.7 + 2.5 * Roll());
			}
			if (P.Turns < 0 || P.bOn || !Lies[static_cast<size_t>(P.Turns)].bTold)
			{
				M.Kick = 0.0;
				Do(M, M.bBusy ? Move::Fire : Move::Aim);
				return;
			}
			// (she turns: he goes round with her step by step, or, where steel shuts his way, lets her go on without him)
			const bool bWith = std::fabs(Turned((Lies[static_cast<size_t>(P.Turns)].Turn - M.Round) * Degree)) < ServesWithin * Degree;
			M.Kick = M.bBusy && bWith ? 0.018 * std::sin(10.0 * Pi * Clock + 6.0 * Own(M.Seed, 15)) : 0.0;
			if (bWith) Sidles(M, Dt);
			else Do(M, Move::Stand, -1.0);
			return;
		}
		if (bLoads)
		{
			// (one clip after another while she fires; else he stands with it ready, and now and then goes through the motions)
			Do(M, P.Does);
			const double Whole = ShipCrew::LongOf(P.Does), Ready = 0.28 * Whole;
			// (his gun has opened fire: at it within a second or so)
			if (bFights) M.Next = std::min(M.Next, Clock + 0.3 + 1.2 * Own(M.Seed, 12));
			if (M.bBusy)
			{
				if (M.Time >= Whole)
				{
					M.Time -= Whole;
					if (!bFights || Roll() < 0.12)
					{
						M.bBusy = false;
						M.Next = Clock + (bFights ? 1.0 + 3.0 * Roll() : 9.0 + 26.0 * Roll());
					}
				}
			}
			else if (Clock >= M.Next && M.Time < Ready) M.bBusy = true;
			else if (M.Time > Ready && M.Time < Whole) M.Time = std::max(0.0, Ready - (M.Time - Ready));
			else if (M.Time >= Whole) M.Time = 0.0;
			// (held: his clock runs to and fro over the first of it)
			if (!M.bBusy)
			{
				const double To = 0.5 * Ready * (1.0 + std::sin(Clock * 0.9 + 6.0 * Own(M.Seed, 9)));
				M.Time += std::clamp(To - M.Time, -0.6 * Dt, 0.6 * Dt) - Dt;
			}
			return;
		}
		if (P.Does == Move::Stand || P.Does == Move::Ease || P.Does == Move::Rail || P.Does == Move::Point || P.Does == Move::Look)
		{
			if (Clock >= M.Next)
			{
				const double R = Roll();
				const Move Turn = R < 0.6 ? P.Does : R < 0.75 ? Move::Stand : R < 0.88 ? (P.Does == Move::Rail ? Move::Look : Move::Ease) : P.Does == Move::Ease || P.Does == Move::Stand ? Move::Point : P.Does;
				Do(M, Turn, -1.0);
				M.Next = Clock + 5.0 + 12.0 * Roll();
			}
			return;
		}
		Do(M, P.Does, -1.0);
	}

	void Crew::Muster(const Place& Fire, int Many)
	{
		const Floor& F = Her->Deck;
		// Floor from six to ten metres from it, in sight of it, and near a bulkhead's hydrant by the way there.
		const int Seat = Under(F, Fire);
		if (Seat < 0) return;
		Field Down;
		Spread(F, { { Seat, 0.f } }, 40.f, Down);
		std::vector<std::pair<double, int>> Worths;
		for (size_t C = 0; C < F.Up.size(); ++C)
		{
			if (Down.Cost[C] > 40.f) continue;
			const Place At = F.Middle(static_cast<int>(C));
			const double Far = Flat(At, Fire);
			if (Far < 5.5 || Far > 10.0 || std::fabs(At.Z - Fire.Z) > 2.0 || (F.Room[C] != F.Room[static_cast<size_t>(Seat)] && F.Rooms[static_cast<size_t>(F.Room[C])] < 160)) continue;
			double Worth = std::fabs(Far - 7.0) + 2.0 * std::fabs(At.Z - Fire.Z) + 0.04 * static_cast<double>(Down.Cost[C]) + 3.0 * Roll();
			for (const Party& P : Parties) Worth += P.Stand.empty() || Flat(P.Stand.front(), At) > 7.0 ? 0.0 : 12.0;
			Worths.push_back({ Worth, static_cast<int>(C) });
		}
		// The men on the hose stand away from the fire, one behind the other, where there is floor for them: of the best dozen
		// places the one with the longest run of deck behind it.
		const size_t Few = std::min<size_t>(12, Worths.size());
		std::partial_sort(Worths.begin(), Worths.begin() + static_cast<std::ptrdiff_t>(Few), Worths.end());
		int Best = -1, Room = 0;
		double Way0 = 0.0, Most = -1e9;
		for (size_t Q = 0; Q < Few; ++Q)
		{
			const Place Front = F.Middle(Worths[Q].second);
			const double Out = std::atan2(Front.Y - Fire.Y, Front.X - Fire.X);
			for (int K = -6; K <= 6; ++K)
			{
				// (not walked where even the longest run could not better the best so far)
				if (1.5 * 6 + 0.2 * 10 - 0.3 * std::abs(K) - Worths[Q].first <= Most) continue;
				const double A = Out + K * 0.22;
				int Run = 0;
				while (Run < 10 && F.Clear(Front, { Front.X + (Run + 1) * std::cos(A), Front.Y + (Run + 1) * std::sin(A), Front.Z })) ++Run;
				const double Good = 1.5 * std::min(Run, 6) + 0.2 * Run - 0.3 * std::abs(K) - Worths[Q].first;
				if (Good > Most)
				{
					Most = Good;
					Way0 = A;
					Room = Run;
					Best = Worths[Q].second;
				}
			}
		}
		if (Best < 0) return;
		for (const Party& O : Parties)
		{
			if (!O.Stand.empty() && Flat(O.Stand.front(), F.Middle(Best)) < 4.0) return;
		}
		Party P;
		P.Fire = Fire;
		const Place Front = F.Middle(Best);
		const int Team = std::min(Many, 1 + Room);
		for (int K = 0; K < Team; ++K) P.Stand.push_back({ Front.X + K * 1.15 * std::cos(Way0), Front.Y + K * 1.15 * std::sin(Way0), Front.Z });
		P.Tap = { Front.X + Room * std::cos(Way0), Front.Y + Room * std::sin(Way0), Front.Z };
		P.Since = Clock;
		P.Until = Clock + 70.0 + 50.0 * Roll();
		// Who goes: those with the least to leave, the nearest first.
		Field To;
		Spread(F, { { Best, 0.f } }, 85.f, To);
		std::vector<std::pair<double, int>> Near;
		for (size_t K = 0; K < All.size(); ++K)
		{
			const Man& M = All[K];
			if (M.State == Man::Is::Dead || M.State == Man::Is::Away || M.Team >= 0 || M.Group != 0 || (M.bCalled && M.bLadder)) continue;
			const int C = Under(F, M.At);
			if (C < 0 || To.Cost[static_cast<size_t>(C)] > 85.f) continue;
			const double Leaves = M.Beat >= 0 ? 0.0 : M.For == Job::Hand || M.For == Job::Deck ? 6.0 : M.For == Job::Gunner ? 30.0 : 45.0;
			Near.push_back({ static_cast<double>(To.Cost[static_cast<size_t>(C)]) + Leaves, static_cast<int>(K) });
		}
		std::sort(Near.begin(), Near.end());
		for (const auto& N : Near)
		{
			if (static_cast<int>(P.Members.size()) >= static_cast<int>(P.Stand.size())) break;
			Man& M = All[static_cast<size_t>(N.second)];
			Way W;
			if (!Trace(F, To, M.At, W)) continue;
			W.push_back(P.Stand[P.Members.size()]);
			M.Path = std::move(W);
			M.Since = M.Round;
			M.Leg = 1;
			M.Team = static_cast<int>(Parties.size());
			M.InTeam = static_cast<int>(P.Members.size());
			M.After = Man::Is::Going;
			M.Until = std::max(M.Until, Clock) + 0.8 + 1.6 * Roll();
			if (M.State != Man::Is::Down)
			{
				M.State = Man::Is::Down;
				Ducks(M);
			}
			P.Members.push_back(N.second);
		}
		if (!P.Members.empty()) Parties.push_back(P);
	}

	Place Crew::FloorBy(const Place& At) const
	{
		const Floor& F = Her->Deck;
		int Best = -1;
		double Least = 1e9;
		for (int C = 0; C < F.Cols * F.Rows; ++C)
		{
			if (!F.Stands(C) || F.Rooms[static_cast<size_t>(F.Room[static_cast<size_t>(C)])] < 40) continue;
			const Place M = F.Middle(C);
			if (std::fabs(M.X - At.X) > Least) continue;
			const double D = Flat(M, At) + (F.Rooms[static_cast<size_t>(F.Room[static_cast<size_t>(C)])] < 160 ? 6.0 : 0.0);
			if (D < Least)
			{
				Least = D;
				Best = C;
			}
		}
		return Best >= 0 ? F.Middle(Best) : At;
	}

	void Crew::Strike(double Along, int Side, double Hard)
	{
		if (!Her) return;
		Call();
		// Where it burst: on the floor nearest to where it struck.
		const Place At = FloorBy({ Along * Her->Long, Side * 0.22 * Her->Beam, 0.0 });
		Bursts(At, At, -1, At, Hard);
	}

	void Crew::StrikeRoof(int House, const Place& On, const Place& Own, double Hard)
	{
		if (!Her) return;
		Call();
		Bursts(On, Own, House, FloorBy(On), Hard);
	}

	void Crew::Bursts(const Place& At, const Place& Own, int House, const Place& Deck, double Hard)
	{
		const double Kills = Hard >= 4.0 ? 2.0 : 1.4 + 1.1 * Hard, Shakes = 14.0 + 16.0 * Hard;
		BlowAt = At;
		BlowWhen = Clock;
		BlowHard = Hard;
		for (Man& M : All)
		{
			if (M.State == Man::Is::Dead || M.State == Man::Is::Away || M.State == Man::Is::OnRope || M.State == Man::Is::OnSide) continue;
			const Place& By = House >= 0 && M.Group > 0 && (M.Group - 1) / 2 == House ? Own : At;
			const double Far = std::hypot(Flat(M.At, By), 1.5 * (M.At.Z - By.Z));
			// (who stands beside a shell that bursts on a turret's roof has nothing between him and it)
			if (Far < Kills && ((House >= 0 && Far < 0.5 * Kills) || Roll() < 0.8))
			{
				Fall(M);
				continue;
			}
			if (Far < 1.8 * Kills && Roll() < 0.3)
			{
				Fall(M);
				continue;
			}
			// (in a gun's seat or at her sights he only stops; the rest go down, the nearer the likelier)
			const double Shy = (M.Now == Move::Sit || M.Now == Move::Aim || M.Now == Move::Fire ? 0.35 : 1.0) * (Far < 0.5 * Shakes ? 1.0 : Far < Shakes ? 0.65 : 0.15);
			if (Roll() > Shy || M.bLadder) continue;
			if (M.State != Man::Is::Down) M.After = M.State;
			M.State = Man::Is::Down;
			M.Until = Clock + 1.4 + 2.6 * Roll();
			M.Next = Clock + 0.15 + 0.25 * Roll() + Far / 340.0;
		}
		if (Hard >= 2.0 && Burns.size() < 8) Burns.push_back(Deck);
		if (!bLost && Hard < 4.0 && Parties.size() < 3)
		{
			Muster(Deck, Hard >= 3.0 ? 4 : 3);
			if (Hard >= 3.0) Muster(Deck, 3);
		}
	}

	void Crew::Water(const Place& Foot, double High, double Falls, double Speed)
	{
		// (a crew that leaves her has other cares)
		if (!Her || bLost || !(High > 0.0) || !(Falls > 0.0)) return;
		const double Reach = 0.7 * High, Start = 1.5 * High; // (as far as it throws water worth the name: SeaDeluge::ReachOf; and as far as it makes a man start)
		for (Man& M : All)
		{
			if (M.State == Man::Is::Dead || M.State == Man::Is::Away || M.State == Man::Is::OnRope || M.State == Man::Is::OnSide || M.bLadder) continue;
			// (its foot goes by him)
			const double Past = std::clamp(M.At.X, Foot.X - 0.6 * std::max(Speed, 0.0) * Falls, Foot.X), Far = std::hypot(M.At.X - Past, M.At.Y - Foot.Y);
			if (!(Far < Start)) continue;
			// (whom its water will not reach hunches for a moment all the same, with a wall of it going up beside him)
			const bool bWet = Far < Reach;
			const double Takes = bWet ? std::min(1.0, 0.5 + 1.1 * (1.0 - Far / Reach)) : 0.95 * std::sqrt((Start - Far) / (Start - Reach));
			// (in a gun's seat he stays, at her sights mostly, and one who runs mostly runs on)
			if (M.Now == Move::Sit) continue;
			const bool bServes = M.Now == Move::Aim || M.Now == Move::Fire;
			const bool bGoes = M.State != Man::Is::AtPost && M.State != Man::Is::AtEase && M.State != Man::Is::AtFire && M.State != Man::Is::Down;
			if (Roll() > (bServes ? 0.25 : M.State == Man::Is::OnBeat ? 0.85 : bGoes ? 0.5 : 1.0) * Takes) continue;
			const double Till = Clock + (bWet ? Falls * (0.75 + 0.3 * Roll()) : 0.4 * Falls) + 0.3 + 0.9 * Roll();
			if (M.State == Man::Is::Down)
			{
				M.Until = std::max(M.Until, Till);
				continue;
			}
			M.After = M.State;
			M.State = Man::Is::Down;
			M.Until = Till;
			// (one is quick, another looks up at it first)
			M.Next = Clock + (bGoes ? 0.05 + 0.1 * Roll() : 0.15 + 0.9 * Roll() * Roll());
		}
	}

	void Crew::FiresOut()
	{
		for (Party& P : Parties) P.Until = std::min(P.Until, Clock + 2.0);
		Burns.clear();
	}

	void Crew::BlowUp(double Along)
	{
		if (!Her) return;
		for (Man& M : All)
		{
			if (M.State == Man::Is::Dead || M.State == Man::Is::Away) continue;
			const double Far = std::fabs(M.At.X - Along * Her->Long);
			if (Far < 0.20 * Her->Long) M.State = Man::Is::Away;
			else if (Roll() < 0.55) Fall(M);
		}
	}

	void Crew::Leave(Man& M)
	{
		// (called once her field is laid: his way to the rail, and a place there)
		M.State = Man::Is::Leaving;
		M.Group = 0;
		M.Team = -1;
		Around(M);
		M.bAboard = false;
		M.Kick = M.Low = 0.0;
		M.bCalled = false;
		M.AsideX = M.AsideY = 0.0;
		M.Leg = 1;
	}

	void Crew::Lose(int Side, bool bQuick)
	{
		if (!Her || bLost) return;
		Call();
		bLost = true;
		bHurry = bQuick;
		GoesTo = Side >= 0 ? 1 : -1;
		LostAt = Clock;
		NextUp = Clock + (bQuick ? 1.5 : 6.0);
		Parties.clear();
		Lines.clear();
		// Every man's way to the rail: to the nearest place at it, drawn on toward her waist and her quarter, where the ropes
		// are. In a ship that goes in a minute there is no such choice: over whichever side is near.
		const Floor& F = Her->Deck;
		// (nobody stands about where she burns)
		auto Hot = [this](const Place& At) { return std::any_of(Burns.begin(), Burns.end(), [&At](const Place& B) { return Flat(B, At) < 7.0; }); };
		std::vector<std::pair<int, float>> Goals;
		for (const int S : { 0, 1 })
		{
			if (!bQuick && (S == 1) != (GoesTo > 0)) continue;
			for (const RailPlace& R : Her->Rails[S])
			{
				if (R.Row != 0 || Hot(R.At)) continue;
				double Off = 1e9;
				for (const double At : { -0.30, -0.04, 0.20 }) Off = std::min(Off, std::fabs(R.At.X - At * Her->Long));
				Goals.push_back({ F.At(R.At.X, R.At.Y), bQuick ? 0.f : static_cast<float>(0.45 * std::max(0.0, Off - 5.0)) });
			}
		}
		Field Down;
		Spread(F, Goals, 1.0e6f, Down);
		std::vector<uint8_t> Full = Her->Deck.Tight;
		std::vector<std::pair<double, int>> Near;
		for (Man& M : All)
		{
			// (who has not come up yet comes up to leave her)
			Below += M.bBelow ? 1 : 0;
			M.bBelow = false;
			if (M.State == Man::Is::Dead || M.State == Man::Is::Away) continue;
			Way W;
			if (!Trace(F, Down, M.At, W))
			{
				M.After = M.bCalled ? Man::Is::Called : Man::Is::AtPost;
				M.Path.clear();
				continue;
			}
			const Place End = W.back();
			const int S = End.Y > 0.0 ? 1 : 0;
			// (the nearest free place to where he comes to it, the first row before the second)
			int Best = -1;
			const std::vector<RailPlace>& Rail = Her->Rails[S];
			Near.clear();
			for (size_t K = 0; K < Rail.size(); ++K)
			{
				const double D = std::fabs(Rail[K].At.X - End.X) + 2.2 * Rail[K].Row;
				if (D < 18.0 && !Taken[S][K] && std::fabs(Rail[K].At.Z - End.Z) <= 0.5 && !Hot(Rail[K].At)) Near.push_back({ D, static_cast<int>(K) });
			}
			std::sort(Near.begin(), Near.end());
			for (size_t K = 0; Best < 0 && K < Near.size(); ++K)
			{
				if (F.Clear(End, Rail[static_cast<size_t>(Near[K].second)].At, true)) Best = Near[K].second;
			}
			if (Best >= 0)
			{
				Taken[S][static_cast<size_t>(Best)] = 1;
				if (const int On = F.At(Rail[static_cast<size_t>(Best)].At.X, Rail[static_cast<size_t>(Best)].At.Y); On >= 0) Full[static_cast<size_t>(On)] = 1;
				W.push_back(Rail[static_cast<size_t>(Best)].At);
			}
			else
			{
				// (no place left there: he stops behind the others, where nobody stands)
				// (all of it full: farther back on his way)
				int Stood = -1;
				size_t Upto = W.size() - 1;
				for (; Upto > 0; --Upto)
				{
					const int There = F.At(W[Upto].X, W[Upto].Y);
					Stood = Behind(F, There, false, Full);
					if (Stood < 0) Stood = Behind(F, There, true, Full);
					if (Stood >= 0) break;
				}
				if (Stood >= 0)
				{
					Place At = F.Middle(Stood);
					At.X += 0.2 * (Own(M.Seed, 12) - 0.5);
					At.Y += 0.2 * (Own(M.Seed, 13) - 0.5);
					W.resize(Upto + 1);
					if (F.Clear(W[Upto - 1], At, true)) W.back() = At;
					else W.push_back(At);
				}
			}
			M.Rail = Best;
			M.Side = S == 1 ? 1 : -1;
			M.Path = std::move(W);
			M.Since = M.Round;
			M.Leg = 1;
			M.After = Man::Is::Leaving;
			// (the word goes round: her deck hands first, her gun crews last)
			const double Word = M.bCalled ? 0.2 + 1.3 * Roll() : bQuick ? 0.2 + 2.0 * Roll() : (M.For == Job::Gunner ? 5.0 : M.For == Job::Officer ? 12.0 : 1.5) + 9.0 * Roll();
			if (M.State == Man::Is::Down) M.Until = std::max(M.Until, Clock + 0.5 * Word);
			else M.Until = Clock + Word;
		}
		if (bQuick) return;
		// The ropes: over the rail near her waist and her quarter.
		const std::vector<RailPlace>& Rail = Her->Rails[GoesTo > 0 ? 1 : 0];
		for (const double At : { -0.34, -0.28, -0.07, -0.01, 0.17, 0.23 })
		{
			const RailPlace* Best = nullptr;
			for (const RailPlace& R : Rail)
			{
				if (R.Row != 0 || !R.bSheer) continue;
				bool bFree = std::fabs(R.At.X - At * Her->Long) < 0.03 * Her->Long && !Hot(R.At);
				for (const Rope& O : Over) bFree = bFree && std::fabs(O.Top.X - R.At.X) > 3.0;
				if (bFree && (!Best || std::fabs(R.At.X - At * Her->Long) < std::fabs(Best->At.X - At * Her->Long))) Best = &R;
			}
			if (Best) Over.push_back({ { Best->At.X + 0.37, Best->At.Y + GoesTo * 0.34, Best->At.Z + 1.03 }, { Best->At.X + 0.37, GoesTo * (Best->Edge + 0.05), Best->At.Z }, GoesTo });
		}
		NextRope = Clock + 14.0;
	}

	void Crew::MoveUp(Man& M)
	{
		const size_t S = M.Side > 0 ? 1 : 0;
		const std::vector<RailPlace>& Rail = Her->Rails[S];
		const RailPlace* His = M.Rail >= 0 ? &Rail[static_cast<size_t>(M.Rail)] : nullptr;
		int Best = -1;
		if (His && M.Rail >= 1 && !Taken[S][static_cast<size_t>(M.Rail) - 1] && Rail[static_cast<size_t>(M.Rail) - 1].Column == His->Column) Best = M.Rail - 1;
		// (none straight before him: along the rail a little way, farther where he has no place at all)
		double Least = Best >= 0 ? 0.0 : His ? 5.0 : 11.0;
		for (size_t K = 0; K < Rail.size(); ++K)
		{
			const RailPlace& R = Rail[K];
			if (R.Row != 0 || Taken[S][K] || std::fabs(R.At.X - M.At.X) >= Least || std::fabs(R.At.Z - M.At.Z) > 1.2) continue;
			const double Far = Flat(R.At, M.At);
			if (Far >= Least || std::any_of(Burns.begin(), Burns.end(), [&R](const Place& B) { return Flat(B, R.At) < 7.0; }) || !Her->Deck.Clear(M.At, R.At, true)) continue;
			Least = Far;
			Best = static_cast<int>(K);
		}
		if (Best < 0) return;
		if (M.Rail >= 0) Taken[S][static_cast<size_t>(M.Rail)] = 0;
		Taken[S][static_cast<size_t>(Best)] = 1;
		M.Rail = Best;
		M.Path = { M.At, Rail[static_cast<size_t>(Best)].At };
		M.Leg = 1;
		M.State = Man::Is::Leaving;
	}

	void Crew::Gone(size_t Which)
	{
		if (!Her || Which >= All.size()) return;
		Man& M = All[Which];
		const size_t S = M.Side > 0 ? 1 : 0;
		if (M.Rail >= 0 && static_cast<size_t>(M.Rail) < Taken[S].size()) Taken[S][static_cast<size_t>(M.Rail)] = 0;
		M.Rail = -1;
		M.State = Man::Is::Away;
	}

	bool Crew::PlatesAt(int Side, double X, double Z, double& OutY, Place& OutFaces) const
	{
		// (between the two places at the rail that have him between them)
		const RailPlace *Fore = nullptr, *Aft = nullptr;
		for (const RailPlace& R : Her->Rails[Side > 0 ? 1 : 0])
		{
			if (R.Plates.empty()) continue;
			if (R.At.X >= X && (!Fore || R.At.X < Fore->At.X)) Fore = &R;
			if (R.At.X < X && (!Aft || R.At.X > Aft->At.X)) Aft = &R;
		}
		if (Fore && Aft && Fore->At.X - Aft->At.X > 8.0) (Fore->At.X - X < X - Aft->At.X ? Aft : Fore) = nullptr;
		if (!Fore && !Aft) return false;
		if (!Fore) Fore = Aft;
		if (!Aft) Aft = Fore;
		if (std::min(std::fabs(Fore->At.X - X), std::fabs(Aft->At.X - X)) > 4.0) return false;
		// (they end where those of either do: under her stern, at the turn of her bilge)
		auto Ends = [](const RailPlace& R) { return R.At.Z - 0.25 - PlatesEvery * static_cast<double>(R.Plates.size() - 1); };
		if (Z < std::max(Ends(*Fore), Ends(*Aft))) return false;
		auto Out = [](const RailPlace& R, double AtZ, double& OutLeans)
		{
			const int Last = static_cast<int>(R.Plates.size()) - 1;
			const double K = std::clamp((R.At.Z - 0.25 - AtZ) / PlatesEvery, 0.0, static_cast<double>(Last) - 0.001);
			const size_t I = static_cast<size_t>(K);
			const double A = R.Plates[I], B = R.Plates[I + 1];
			// (which way they lean, evened over two metres of them: no kink from one stretch to the next)
			const size_t Lo = static_cast<size_t>(std::max(0, static_cast<int>(I) - 1)), Hi = static_cast<size_t>(std::min(Last, static_cast<int>(I) + 2));
			OutLeans = (R.Plates[Lo] - R.Plates[Hi]) / (PlatesEvery * static_cast<double>(Hi - Lo));
			return A + (B - A) * (K - static_cast<double>(I));
		};
		double LeansF = 0.0, LeansA = 0.0;
		const double F = Out(*Fore, Z, LeansF), A = Out(*Aft, Z, LeansA), Apart = Fore->At.X - Aft->At.X;
		const double W = Apart > 0.05 ? std::clamp((X - Aft->At.X) / Apart, 0.0, 1.0) : 0.0;
		OutY = Side * (A + (F - A) * W);
		const double AlongHer = Apart > 0.8 ? std::clamp((F - A) / Apart, -1.0, 1.0) : 0.0, Leans = std::clamp(LeansA + (LeansF - LeansA) * W, -1.5, 1.5);
		const double L = std::sqrt(1.0 + AlongHer * AlongHer + Leans * Leans);
		OutFaces = { -AlongHer / L, Side / L, -Leans / L };
		return true;
	}

	bool Crew::OverSide(size_t Which)
	{
		if (!Her || Which >= All.size()) return false;
		Man& M = All[Which];
		if (M.Rail < 0 || M.State != Man::Is::AtRail) return false;
		const size_t S = M.Side > 0 ? 1 : 0;
		const RailPlace& His = Her->Rails[S][static_cast<size_t>(M.Rail)];
		if (His.Plates.empty() || Flat(M.At, His.At) > 0.5 || std::fabs(M.At.Z - His.At.Z) > 0.3) return false;
		double Y = 0.0;
		Place Faces;
		if (!PlatesAt(M.Side, M.At.X, M.At.Z - 0.6, Y, Faces)) return false;
		if (Faces.X * Vertical.X + Faces.Y * Vertical.Y + Faces.Z * Vertical.Z < SlopeFrom) return false;
		Taken[S][static_cast<size_t>(M.Rail)] = 0;
		M.Rail = -1;
		M.State = Man::Is::OnSide;
		M.Path = { M.At };
		M.Next = 0.0;
		M.Slips = 0.0;
		M.Steel = Faces;
		M.bScenes = false;
		Do(M, Move::Vault);
		return true;
	}

	void Crew::Slides(Man& M, double Dt, double (*SeaAt)(const void*, const Place&), const void* With)
	{
		// Over the rail as over any wall as high, until he sits on it; from there onto her plates, a foot under the deck's edge.
		const Place From = M.Path.front();
		const double Was = M.Next;
		M.Next += Dt;
		M.Facing += std::clamp(Turned(M.Side * 0.5 * Pi - M.Facing), -6.0 * Dt, 6.0 * Dt);
		double Y = 0.0;
		if (Was < OnPlatesAt)
		{
			const Place Foot { From.X, From.Y, From.Z - 0.45 };
			if (!PlatesAt(M.Side, Foot.X, Foot.Z, Y, M.Steel)) Y = From.Y + 0.3 * M.Side;
			const double U = std::min(M.Next, OffRailAt) / ShipCrew::LongOf(Move::Vault), Wide = M.Side * (Y - From.Y);
			Place At { From.X, From.Y + M.Side * Wide * AcrossAt(Move::Vault, U, std::max(0.1, Wide), 0.5 * std::max(0.1, Wide)), From.Z + HighAt(Move::Vault, U, 1.05, 1.05) };
			const double W = std::clamp((M.Next - OffRailAt) / (OnPlatesAt - OffRailAt), 0.0, 1.0), E = W * W * (3.0 - 2.0 * W);
			M.At = { At.X, At.Y + (Y - At.Y) * E, At.Z + (Foot.Z - At.Z) * E };
			if (Was < OffRailAt && M.Next >= OffRailAt) Do(M, Move::Slip, 0.8 * Own(M.Seed, 41));
			return;
		}
		// Down them: his weight along the slope, less what cloth and hands on wet paint hold him by.
		if (!PlatesAt(M.Side, M.At.X, M.At.Z, Y, M.Steel))
		{
			Slid.push_back({ M.Seed, M.Tall, M.At, {}, M.Steel, M.bScenes });
			M.State = Man::Is::Away;
			return;
		}
		const Place& N = M.Steel;
		const double Rests = Vertical.X * N.X + Vertical.Y * N.Y + Vertical.Z * N.Z;
		Place Falls { Rests * N.X - Vertical.X, Rests * N.Y - Vertical.Y, Rests * N.Z - Vertical.Z }; // (down the slope, as long as it is steep)
		const double Steep = std::sqrt(Falls.X * Falls.X + Falls.Y * Falls.Y + Falls.Z * Falls.Z);
		const double Holds = (0.34 + 0.16 * Own(M.Seed, 42)) * std::max(0.0, Rests);
		M.Slips = std::clamp(M.Slips + 9.81 * (Steep - Holds) * Dt - 0.35 * M.Slips * Dt, 0.0, 6.0);
		if (Steep > 1e-4)
		{
			M.At.X += Falls.X / Steep * M.Slips * Dt;
			M.At.Z += Falls.Z / Steep * M.Slips * Dt;
		}
		double NewY = Y;
		Place Faces;
		const bool bMore = PlatesAt(M.Side, M.At.X, M.At.Z, NewY, Faces);
		if (bMore) M.At.Y = NewY;
		// (the sea has him, her plates end, or she has rolled back from under him)
		const bool bWet = SeaAt && Vertical.Z > 0.05 && (SeaAt(With, M.At) - M.At.Z) * Vertical.Z > -0.15;
		if (bWet || !bMore || Rests < 0.08)
		{
			const double Has = Steep > 1e-4 ? M.Slips / Steep : 0.0;
			Slid.push_back({ M.Seed, M.Tall, M.At, { Falls.X * Has, Falls.Y * Has, Falls.Z * Has }, M.Steel, M.bScenes });
			M.State = Man::Is::Away;
		}
	}

	bool Crew::TakeOver(double Along, int Side, double Reach, Place& OutAt, uint32_t& OutSeed, bool* OutSlides)
	{
		if (OutSlides) *OutSlides = false;
		int Best = -1;
		double Least = Reach;
		for (size_t K = 0; K < All.size(); ++K)
		{
			const Man& M = All[K];
			if (M.Side != Side || M.Rail < 0 || (M.State != Man::Is::AtRail && M.State != Man::Is::Leaving)) continue;
			const RailPlace& His = Her->Rails[Side > 0 ? 1 : 0][static_cast<size_t>(M.Rail)];
			if (His.Row != 0 || His.bHigh || Flat(M.At, His.At) > 0.5 || std::fabs(M.At.Z - His.At.Z) > 0.3) continue;
			const double Far = std::fabs(M.At.X - Along);
			if (Far < Least)
			{
				Least = Far;
				Best = static_cast<int>(K);
			}
		}
		if (Best < 0) return false;
		Man& M = All[static_cast<size_t>(Best)];
		OutAt = M.At;
		OutSeed = M.Seed;
		if (OutSlides && OverSide(static_cast<size_t>(Best)))
		{
			M.bScenes = *OutSlides = true;
			return true;
		}
		if (M.Rail >= 0) Taken[Side > 0 ? 1 : 0][static_cast<size_t>(M.Rail)] = 0;
		M.State = Man::Is::Away;
		return true;
	}

	void Crew::Count()
	{
		std::fill(AtGuns.begin(), AtGuns.end(), 0);
		for (const Man& M : All)
		{
			const int Gun = !bLost && M.State == Man::Is::AtPost && M.Post >= 0 ? Her->Posts[static_cast<size_t>(M.Post)].Gun : 0;
			if (Gun > 0) ++AtGuns[static_cast<size_t>(Gun)];
		}
		// (one whose gunner cannot follow her where she points, or has not come round to her yet, fires at nobody)
		for (const Man& M : All)
		{
			if (bLost || M.State != Man::Is::AtPost || M.Post < 0) continue;
			const Post& P = Her->Posts[static_cast<size_t>(M.Post)];
			if (P.Turns < 0 || P.bOn || P.Does != Move::Aim || !Lies[static_cast<size_t>(P.Turns)].bTold) continue;
			if (std::fabs(Turned((Lies[static_cast<size_t>(P.Turns)].Turn - M.Round) * Degree)) > ServesWithin * Degree) AtGuns[static_cast<size_t>(P.Gun)] = 0;
		}
	}

	void Crew::Step(double Now, bool bFights, const Place& Up, double (*SeaAt)(const void*, const Place&), const void* With, const std::vector<double>* Guns)
	{
		if (!Her) return;
		const double Dt = std::clamp(Now - Clock, 0.0, 0.25);
		Clock = Now;
		Vertical = Up;
		if (Dt <= 0.0) return;
		const double Lean = std::hypot(Up.X, Up.Y) / std::max(0.05, Up.Z);
		const double Slow = std::clamp(1.15 - 0.9 * Lean, 0.35, 1.0);
		if (bCruises && (bFights || (Guns && std::any_of(Guns->begin(), Guns->end(), [Now](double Until) { return Until > Now; })))) Call();
		if (bRuns)
		{
			// Who runs to his post now, and her doors for those who come up.
			Abroad.clear();
			bRuns = false;
			for (size_t K = 0; K < All.size(); ++K)
			{
				const Man& M = All[K];
				bRuns = bRuns || M.bBelow || (M.bCalled && M.State != Man::Is::Dead && M.State != Man::Is::Away);
				if (M.State == Man::Is::Called && Clock >= M.Until && M.Stage < Her->Gong.Berths[static_cast<size_t>(M.Berth)].Way.size()) Abroad.push_back(static_cast<int>(K));
			}
			std::sort(Abroad.begin(), Abroad.end(), [this](int A, int B) { return All[static_cast<size_t>(A)].At.X < All[static_cast<size_t>(B)].At.X; });
		}
		for (Doorman& D : Doors)
		{
			const bool bOpen = D.Until > 0.0 && Clock > D.From - 0.6 && (Clock < D.Until + 3.0 || bLost);
			D.Open = std::clamp(D.Open + (bOpen ? 2.2 : -1.4) * Dt, 0.0, 1.0);
		}

		// Down the ropes, one man after another; and up from below, while there are places at the rail.
		if (bLost && !Over.empty() && Clock >= NextRope)
		{
			NextRope = Clock + 0.7 + 1.4 * Roll();
			const Rope& R = Over[static_cast<size_t>(Roll() * static_cast<double>(Over.size()))];
			bool bFree = true;
			for (const Man& M : All) bFree = bFree && !(M.State == Man::Is::OnRope && std::fabs(M.At.X - R.Edge.X) < 0.5 && std::fabs(M.At.Z - R.Edge.Z) < 2.4);
			int Best = -1;
			double Least = 2.4;
			for (size_t K = 0; bFree && K < All.size(); ++K)
			{
				const Man& M = All[K];
				if (M.State != Man::Is::AtRail || M.Side != R.Side || Flat(M.At, R.Edge) >= Least || std::fabs(M.At.Z - R.Edge.Z) > 0.6) continue;
				Least = Flat(M.At, R.Edge);
				Best = static_cast<int>(K);
			}
			if (Best >= 0)
			{
				Man& M = All[static_cast<size_t>(Best)];
				if (M.Rail >= 0) Taken[M.Side > 0 ? 1 : 0][static_cast<size_t>(M.Rail)] = 0;
				M.Rail = -1;
				M.State = Man::Is::OnRope;
				M.Path = { M.At, R.Edge };
				M.Next = 0.0;
				Do(M, Move::Slide, -1.0);
			}
		}
		// (in haste they pour out, three or four a second and to either rail, until her deck stands too steep to come up on)
		if (bLost && Below > 0 && !Her->Doors.empty() && Clock >= NextUp && (!bHurry || Up.Z > 0.7))
		{
			NextUp = Clock + (bHurry ? 0.15 + 0.25 * Roll() : 0.5 + 1.2 * Roll());
			const int To = bHurry && Roll() < 0.3 ? -GoesTo : GoesTo, S = To > 0 ? 1 : 0;
			const std::vector<RailPlace>& Rail = Her->Rails[S];
			auto Wet = [SeaAt, With](const Place& At) { return SeaAt && SeaAt(With, At) > At.Z - 0.3; };
			for (int Try = 0; Try < 6; ++Try)
			{
				const size_t K = static_cast<size_t>(Roll() * static_cast<double>(Rail.size()));
				if (Rail.empty() || Taken[S][K] || Wet(Rail[K].At) || std::any_of(Burns.begin(), Burns.end(), [&](const Place& B) { return Flat(B, Rail[K].At) < 7.0; })) continue;
				// (the nearest door he can walk straight from; none the sea is in already)
				int Door = -1;
				double Least = 26.0;
				for (const int D : Her->Doors)
				{
					const Place P = Her->Deck.Middle(D);
					if (Flat(P, Rail[K].At) < Least && !Wet(P) && Her->Deck.Clear(P, Rail[K].At))
					{
						Least = Flat(P, Rail[K].At);
						Door = D;
					}
				}
				if (Door < 0) continue;
				Man M;
				M.Seed = Stir(Dice + 77u);
				M.For = Job::Hand;
				M.Tall = static_cast<float>(0.955 + 0.09 * Own(M.Seed, 1));
				M.Pace = 0.90 + 0.2 * Own(M.Seed, 2);
				M.At = Her->Deck.Middle(Door);
				M.Side = To;
				M.Rail = static_cast<int>(K);
				M.Path = { M.At, Rail[K].At };
				M.Leg = 1;
				M.Facing = std::atan2(Rail[K].At.Y - M.At.Y, Rail[K].At.X - M.At.X);
				M.State = Man::Is::Leaving;
				M.Now = M.Was = Move::Run;
				M.Time = Roll();
				Taken[S][K] = 1;
				// (a place of one who is gone, so the list stays short)
				const auto Gone = std::find_if(All.begin(), All.end(), [](const Man& O) { return O.State == Man::Is::Away; });
				if (Gone != All.end()) *Gone = M;
				else All.push_back(M);
				--Below;
				break;
			}
		}

		for (size_t Index = 0; Index < All.size(); ++Index)
		{
			Man& M = All[Index];
			if (M.bBelow && M.bCalled && Clock >= M.Until && StepsOut(M))
			{
				M.bBelow = false;
				M.State = M.After = Man::Is::Called;
				M.Now = M.Was = Move::Run;
				M.Over = 1.0;
			}
			if (M.State == Man::Is::Away) continue;
			M.Time += Dt;
			if (M.Was != Move::Sidle) M.WasTime += Dt;
			// (a step to where he has room to go down, the longer the farther round he turns, and back)
			M.Tuck = std::clamp(M.Tuck + (M.Now == Move::Duck || M.Now == Move::Hunch ? Dt : -Dt) / (0.22 + 0.10 * std::fabs(M.TuckTurn)), 0.0, 1.0);
			if (M.Over < 1.0) M.Over = std::min(1.0, M.Over + Dt / (M.Now == Move::FallBack || M.Now == Move::FallAhead ? 0.14 : M.Now == Move::Duck || M.Now == Move::Hunch ? 0.22 : 0.28));
			const Move Gait = Own(M.Seed, 8) < 0.4 ? Move::Run : Own(M.Seed, 8) < 0.6 ? Move::RunB : Own(M.Seed, 8) < 0.8 ? Move::RunC : Move::RunD;
			// (the sea has reached him: SeaShow's from here on)
			if (SeaAt && M.State != Man::Is::OnRope && M.State != Man::Is::OnSide && M.At.Z < SeaAt(With, M.At) - 0.9)
			{
				M.State = Man::Is::Away;
				continue;
			}
			// (at a fire, or on his way there or back, as the word comes to leave her: he drops it and goes with the rest)
			if (bLost && (M.State == Man::Is::Going || M.State == Man::Is::AtFire || M.State == Man::Is::Coming))
			{
				M.Team = -1;
				if (M.Path.empty()) M.State = M.bCalled ? Man::Is::Called : Man::Is::AtPost;
				else if (Clock >= M.Until) Leave(M);
				if (M.State != Man::Is::Leaving) Do(M, Move::Stand);
				continue;
			}
			if (M.bAboard) Carried(M);
			switch (M.State)
			{
			case Man::Is::AtPost:
				if (bLost && Clock >= M.Until && !M.Path.empty())
				{
					Leave(M);
					break;
				}
				if (M.Post >= 0) Works(M, Dt, bFights && !bLost, Guns);
				break;
			case Man::Is::OnBeat:
				if (bLost && Clock >= M.Until)
				{
					if (M.Path.empty()) M.State = Man::Is::AtPost;
					else Leave(M);
					break;
				}
				if (bLost)
				{
					Do(M, Move::Stand, -1.0);
					break;
				}
				if (Clock < M.Next) break;
				{
					// (men stand to a hose across his way: he turns back)
					const Place Before { M.At.X + 1.1 * std::cos(M.Facing), M.At.Y + 1.1 * std::sin(M.Facing), M.At.Z };
					bool bBarred = false;
					for (const Party& P : Parties)
					{
						for (size_t K = 0; Clock < P.Until && K < P.Members.size(); ++K) bBarred = bBarred || (Flat(P.Stand[K], Before) < 0.9 && std::fabs(P.Stand[K].Z - M.At.Z) < 1.0);
					}
					if (bBarred && Clock >= M.Until)
					{
						std::reverse(M.Path.begin(), M.Path.end());
						M.Leg = std::clamp<size_t>(M.Path.size() - M.Leg, 1, M.Path.size() - 1);
						M.Until = Clock + 2.0;
					}
					const bool bHaste = Own(M.Seed, 10) < 0.25 || (RungAt > 0.0 && Clock < RungAt + 22.0 + 10.0 * Own(M.Seed, 23));
					const Move Way0 = bHaste ? Gait : Own(M.Seed, 10) < 0.45 ? Move::Carry : Move::Walk;
					if (Walk(M, Dt, PaceOf(Way0) * M.Pace * Slow, Way0))
					{
						std::reverse(M.Path.begin(), M.Path.end());
						M.Leg = 1;
						M.Next = Clock + 3.0 + 14.0 * Roll();
						Do(M, Roll() < 0.5 ? Move::Stand : Roll() < 0.5 ? Move::Ease : Move::Point, -1.0);
					}
				}
				break;
			case Man::Is::Down:
				if (Clock >= M.Next) Ducks(M, -1.0);
				// (whoever is on his feet at a gun has let go of her)
				M.bRounds = true;
				M.Kick = 0.0;
				if (Clock >= M.Until)
				{
					M.State = M.After;
					if (bLost && M.State != Man::Is::AtRail)
					{
						if (M.Path.empty()) M.State = M.bCalled ? Man::Is::Called : Man::Is::AtPost;
						else Leave(M);
					}
					else if (M.State == Man::Is::Going)
					{
						M.Group = 0;
						Around(M);
						M.bAboard = false;
						M.Low = 0.0;
					}
				}
				break;
			case Man::Is::Going:
				if (Walk(M, Dt, PaceOf(M.InTeam == 0 ? Move::Drag : Gait) * M.Pace * Slow, M.InTeam == 0 ? Move::Drag : Gait)) M.State = Man::Is::AtFire;
				break;
			case Man::Is::AtFire:
			{
				if (M.Team < 0 || static_cast<size_t>(M.Team) >= Parties.size() || Clock > Parties[static_cast<size_t>(M.Team)].Until)
				{
					// (back by the way he came)
					std::reverse(M.Path.begin(), M.Path.end());
					M.Leg = 1;
					M.State = Man::Is::Coming;
					break;
				}
				const Party& P = Parties[static_cast<size_t>(M.Team)];
				M.Facing += std::clamp(Turned(std::atan2(P.Fire.Y - M.At.Y, P.Fire.X - M.At.X) + (M.InTeam == 0 ? 0.10 * std::sin(Clock * 0.8) : 0.0) - M.Facing), -4.0 * Dt, 4.0 * Dt);
				Do(M, M.InTeam == 0 ? Move::Hose : M.InTeam < 3 ? Move::Hold : Move::Beckon);
				break;
			}
			case Man::Is::Coming:
				if (Walk(M, Dt, PaceOf(Move::Walk) * M.Pace * Slow, Move::Walk))
				{
					M.Team = -1;
					if (M.bCalled)
					{
						// (he was on his way to his post: on with it)
						M.State = M.After = Man::Is::Called;
						break;
					}
					M.State = M.Beat >= 0 ? Man::Is::OnBeat : Man::Is::AtPost;
					M.bRounds = true;
					M.bAboard = M.Post >= 0 && Her->Posts[static_cast<size_t>(M.Post)].bOn && Her->Posts[static_cast<size_t>(M.Post)].Turns >= 0;
					if (M.Beat >= 0)
					{
						M.Path = Her->Beats[static_cast<size_t>(M.Beat)];
						M.Leg = M.Path.size();
						for (size_t K = 1; K < M.Path.size(); ++K)
						{
							if (Flat(M.Path[K - 1], M.At) < 6.0) M.Leg = std::min(M.Leg, K);
						}
						if (M.Leg == M.Path.size()) M.Leg = 1;
					}
				}
				break;
			case Man::Is::Leaving:
				if (Walk(M, Dt, PaceOf(Gait) * M.Pace * Slow, Gait))
				{
					M.State = Man::Is::AtRail;
					M.Next = Clock;
				}
				break;
			case Man::Is::AtRail:
			{
				const int Row = M.Rail >= 0 ? Her->Rails[M.Side > 0 ? 1 : 0][static_cast<size_t>(M.Rail)].Row : 2;
				const double Out = M.Side * 0.5 * Pi + 1.1 * (Own(M.Seed, 11) - 0.5);
				M.Facing += std::clamp(Turned(Out - M.Facing), -5.0 * Dt, 5.0 * Dt);
				if (Clock >= M.Next)
				{
					const double R = Roll();
					Do(M, Row == 0 ? (R < 0.50 ? (Her->Rails[M.Side > 0 ? 1 : 0][static_cast<size_t>(M.Rail)].bWire ? Move::Rail : Move::Look) : R < 0.62 ? Move::Stand : R < 0.74 ? Move::Beckon : R < 0.86 ? Move::Point : Move::Ease) : R < 0.42 ? Move::Stand : R < 0.6 ? Move::Ease : R < 0.8 ? Move::Beckon : Move::Point, -1.0);
					M.Next = Clock + 2.0 + 5.0 * Roll();
				}
				if (Row > 0 && Roll() < 0.6 * Dt) MoveUp(M);
				// (her side has come up under this rail as she rolls over: one after another they climb out onto it)
				else if (Row == 0 && bLost && Up.Y * M.Side > SlopeFrom && Roll() < (0.15 + 1.5 * (Up.Y * M.Side - SlopeFrom)) * Dt) OverSide(Index);
				break;
			}
			case Man::Is::OnSide: Slides(M, Dt, SeaAt, With); break;
			case Man::Is::OnRope:
			{
				// Out over the rail to the rope, his face to her side, then down it along the world's own vertical.
				const Place Top = M.Path.back();
				M.Facing += std::clamp(Turned(-M.Side * 0.5 * Pi - M.Facing), -6.0 * Dt, 6.0 * Dt);
				M.Next += Dt;
				const double Takes = std::max(0.9, Flat(M.Path[0], Top) / 2.0);
				if (M.Next < Takes)
				{
					const double W = std::min(1.0, M.Next / Takes);
					M.At = { M.Path[0].X + (Top.X - M.Path[0].X) * W, M.Path[0].Y + (Top.Y + 0.19 * M.Side - M.Path[0].Y) * W, M.Path[0].Z + (Top.Z - M.Path[0].Z) * W + 0.9 * std::sin(Pi * W) - 0.5 * W };
					break;
				}
				const double Speed = 2.6 * M.Pace;
				const Place Way0 = Hangs(Up, M.Side);
				M.At = { M.At.X + Way0.X * Speed * Dt, M.At.Y + Way0.Y * Speed * Dt, M.At.Z + Way0.Z * Speed * Dt };
				if (M.At.Z < (SeaAt ? SeaAt(With, M.At) : 0.0) - 1.9) M.State = Man::Is::Away;
				break;
			}
			case Man::Is::AtEase: Rests(M, Dt); break;
			case Man::Is::Called:
				if (bLost && !M.Path.empty())
				{
					if (Clock >= M.Until) Leave(M);
					else if (!M.bLadder) Do(M, Move::Stand, -1.0);
					break;
				}
				if (Clock < M.Until) break;
				if (M.Now == Move::SitDeck)
				{
					Do(M, Move::Rise);
					M.Until = Clock + 0.8 * ShipCrew::LongOf(Move::Rise);
					break;
				}
				if (Runs(M, Dt, Slow, Gait))
				{
					// At his post: his helmet on, and to work.
					const Post& P = Her->Posts[static_cast<size_t>(M.Post)];
					M.Facing += std::clamp(Turned(P.Facing - M.Facing), -5.0 * Dt, 5.0 * Dt);
					Do(M, Move::Don);
					M.bCap = M.Time < 0.45 * ShipCrew::LongOf(Move::Don);
					if (M.Time >= ShipCrew::LongOf(Move::Don)) Takes(M);
				}
				break;
			case Man::Is::Dead:
				// (off a ladder: to its foot)
				if (!M.Path.empty() && M.At.Z > M.Path.back().Z) M.At.Z = std::max(M.Path.back().Z, M.At.Z - 5.0 * Dt);
				break;
			default: break;
			}
		}

		for (Bearing& B : Lies) B.Was = B.Turn;
		Count();

		// The hoses: from the hydrant by the men who hold them to the nozzle, and the water once its man stands to it.
		Lines.clear();
		for (const Party& P : Parties)
		{
			if (bLost || P.Members.empty() || Clock > P.Until + 1.0) continue;
			const Man& First = All[static_cast<size_t>(P.Members.front())];
			if (First.Team < 0 || First.State == Man::Is::Dead) continue;
			const bool bRun = First.State == Man::Is::Going, bStands = First.State == Man::Is::AtFire;
			if (!bRun && !bStands) continue;
			if (bRun && Flat(First.At, P.Stand.front()) > Flat(P.Tap, P.Stand.front()) + 1.0) continue;
			Hose H;
			auto Add = [&H](double X, double Y, double Deck, double Above, bool bHeld)
			{
				H.Line.push_back({ X, Y, Deck + Above });
				H.Held.push_back(bHeld ? Above : 0.0);
			};
			// (what a man holds, by where he stands and how he faces: metres ahead of him, to his right and over the deck, on a man of the
			// middle size)
			auto By = [](const Man& M, double Ahead, double Right) { return Place { M.At.X + M.Tall * (Ahead * std::cos(M.Facing) - Right * std::sin(M.Facing)), M.At.Y + M.Tall * (Ahead * std::sin(M.Facing) + Right * std::cos(M.Facing)), M.At.Z }; };
			auto Hands = [&](const Man& M, double Ahead, double Right, double Above)
			{
				const Place At = By(M, Ahead, Right);
				Add(At.X, At.Y, At.Z, M.Tall * Above, true);
			};
			Add(P.Tap.X, P.Tap.Y, P.Tap.Z, 0.5, false);
			Add(P.Tap.X + 0.3 * std::cos(First.Facing + 0.9), P.Tap.Y + 0.3 * std::sin(First.Facing + 0.9), P.Tap.Z, 0.05, false);
			const Place& End = P.Stand[std::min(P.Stand.size(), P.Members.size()) - 1];
			// (slack, lying in bends on the deck)
			for (int K = 1; K <= 6 && bStands; ++K)
			{
				const double W = K / 7.0, Bend = 0.55 * std::sin(W * 3.0 * Pi) * (1.0 - W);
				const double A = std::atan2(End.Y - P.Tap.Y, End.X - P.Tap.X);
				Add(P.Tap.X + (End.X - P.Tap.X) * W - Bend * std::sin(A), P.Tap.Y + (End.Y - P.Tap.Y) * W + Bend * std::cos(A), P.Tap.Z, 0.05, false);
			}
			for (size_t K = P.Members.size(); K-- > 1;)
			{
				const Man& M = All[static_cast<size_t>(P.Members[K])];
				if (M.State != Man::Is::AtFire || M.InTeam >= 3) continue;
				Hands(M, 0.12, 0.11, 0.93);
				Hands(M, 0.42, 0.12, 0.97);
			}
			if (bRun) Hands(First, -0.10, 0.04, 1.30);
			else Hands(First, -0.10, 0.04, 0.90);
			// (the mouth of the nozzle as he holds it: Move::Hose, ship_crew_test holds the two together)
			H.Nozzle = By(First, NozzleAhead, NozzleRight);
			H.NozzleHeld = First.Tall * NozzleOver;
			H.Nozzle.Z += H.NozzleHeld;
			const double C = std::cos(First.Facing), S = std::sin(First.Facing);
			H.Onto = { P.Fire.X + 1.2 * std::sin(Clock * 0.8 + P.Since) * -S, P.Fire.Y + 1.2 * std::sin(Clock * 0.8 + P.Since) * C, P.Fire.Z + 0.6 };
			H.Water = bStands ? std::clamp((First.Time - 0.8) / 1.2, 0.0, 1.0) * std::clamp((P.Until - Clock) / 1.5, 0.0, 1.0) : 0.0;
			Lines.push_back(std::move(H));
		}
	}

	void Crew::Fights(std::vector<Fight>& Out) const
	{
		Out.clear();
		for (const Party& P : Parties)
		{
			if (bLost || P.Members.empty() || Clock > P.Until) continue;
			const Man& First = All[static_cast<size_t>(P.Members.front())];
			if (First.Team < 0 || First.State == Man::Is::Dead) continue;
			Fight One;
			One.Fire = P.Fire;
			One.Front = P.Stand.front();
			One.Back = P.Tap;
			for (const int Who : P.Members) One.Hands += All[static_cast<size_t>(Who)].State == Man::Is::Dead ? 0 : 1;
			One.Since = P.Since;
			One.Until = P.Until;
			// (as its hose has it, above)
			One.Water = First.State == Man::Is::AtFire ? std::clamp((First.Time - 0.8) / 1.2, 0.0, 1.0) * std::clamp((P.Until - Clock) / 1.5, 0.0, 1.0) : 0.0;
			Out.push_back(One);
		}
	}

	Place Hangs(const Place& Up, int Side)
	{
		// (her side is under a rope on the side that has come up: it lies down her plates there)
		const double Out = std::max(-Up.Y * Side, 0.02), Along = -Up.X;
		const double L = std::sqrt(Out * Out + Along * Along + Up.Z * Up.Z);
		return { Along / L, Out * Side / L, -Up.Z / L };
	}

	Place Carried(const Place& P, double Over, const Place& Up)
	{
		if (Over <= 0.0) return P;
		const Place His = Upright(Man(), Up);
		return { P.X + Over * His.X, P.Y + Over * His.Y, P.Z + Over * (His.Z - 1.0) };
	}

	Place Upright(const Man& Of, const Place& Up)
	{
		if (Of.State == Man::Is::Dead) return { 0.0, 0.0, 1.0 };
		if (Of.State == Man::Is::OnRope)
		{
			const Place Down = Hangs(Up, Of.Side);
			return { -Down.X, -Down.Y, -Down.Z };
		}
		// (over the rail as he stood at it, and then his seat on her plates)
		const double On = Of.State == Man::Is::OnSide ? std::clamp((Of.Next - 0.5 * OffRailAt) / (OnPlatesAt - 0.5 * OffRailAt), 0.0, 1.0) : 0.0, Sits = On * On * (3.0 - 2.0 * On);
		const double W = Of.Now == Move::Sit || Of.Now == Move::SitDeck || Of.bLadder ? 0.0 : 0.88;
		const Place Stands { Up.X * W, Up.Y * W, Up.Z * W + (1.0 - W) };
		const Place U { Stands.X + (Of.Steel.X - Stands.X) * Sits, Stands.Y + (Of.Steel.Y - Stands.Y) * Sits, Stands.Z + (Of.Steel.Z - Stands.Z) * Sits };
		const double L = std::sqrt(U.X * U.X + U.Y * U.Y + U.Z * U.Z);
		return L > 1e-6 ? Place { U.X / L, U.Y / L, U.Z / L } : Place { 0.0, 0.0, 1.0 };
	}

	Flight FlightOf(const Hose& From)
	{
		const double X = From.Onto.X - From.Nozzle.X, Y = From.Onto.Y - From.Nozzle.Y, Reach = std::max(0.1, std::hypot(X, Y)), Far = std::max(0.5, Reach * From.Water);
		const double Falls = (From.Onto.Z - From.Nozzle.Z) * From.Water;
		// Out along the nozzle, or as much more steeply as it takes to come over what is higher; and no faster than a hose throws
		// it: how high the arc goes over the straight way there says how long it is in the air.
		const double Bows = std::clamp(NozzleRise * Far - Falls, 0.10 * Far, 5.0);
		Flight F;
		F.From = From.Nozzle;
		F.Lasts = std::max(std::sqrt(2.0 * Bows / 9.81), Far / 16.0);
		F.Falls = 2.0 * Bows / (F.Lasts * F.Lasts);
		F.Goes = { X / Reach * Far / F.Lasts, Y / Reach * Far / F.Lasts, (Bows + Falls) / F.Lasts };
		return F;
	}

	void Stream(const Hose& From, double Clock, double Least, std::vector<Jet>& Out, bool bFilmed)
	{
		if (From.Water <= 0.02) return;
		const Flight Flies = FlightOf(From);
		const double Far = std::hypot(Flies.Goes.X, Flies.Goes.Y) * Flies.Lasts, C = Flies.Goes.X * Flies.Lasts / Far, S = Flies.Goes.Y * Flies.Lasts / Far;
		const double Rate = 1.0 / Flies.Lasts; // (a share of the way a second)
		auto On = [&](double W) { return Flies.At(W * Flies.Lasts); };
		auto Goes = [&](double W) { return Flies.Way(W * Flies.Lasts); };
		auto Add = [&](const Place& A, const Place& B, double Thick, const Place& Runs) { Out.push_back({ A, B, std::max(Least, Thick), Runs }); };
		// It wavers as the men are pushed about.
		auto Middle = [&](double W)
		{
			const Place P = On(W);
			const double Right = 0.10 * W * std::sin(5.1 * Clock - 9.0 * W);
			return Place { P.X - S * Right, P.Y + C * Right, P.Z + 0.07 * W * std::sin(6.7 * Clock - 11.0 * W + 1.0) };
		};
		// Whole from the nozzle, a little thinner as it gathers way.
		constexpr int Whole = 5;
		for (int K = 0; K < Whole; ++K) Add(Middle(0.28 * K / Whole), Middle(0.28 * (K + 1) / Whole), 0.016 - 0.0016 * K, {});
		// Threads that part and break up: each goes its own way out from the middle, most of them near it, and what runs along
		// it is shorter and thinner the farther it has come. (Seen from far off a few stand for them all.)
		// (each goes round every Round seconds, longer than any flight, and is in the air for the first of them: so nothing in it
		// jumps as the stream swings and its way gets longer)
		constexpr double Round = 1.3;
		const uint32_t Threads = bFilmed ? 7 : Least < 0.006 ? 22 : Least < 0.012 ? 11 : 6, Lumps = Least < 0.012 ? 22 : 13;
		for (uint32_t T = 0; T < Threads; ++T)
		{
			const double A = 2.399 * T + 0.8 * Own(T, 51), Share = 0.08 + 0.92 * std::pow(Own(T, 52), 1.5);
			for (uint32_t K = 0; K < Lumps; ++K)
			{
				const uint32_t One = T * 37 + K;
				const double W = Rate * std::fmod(Round * (K + 0.95 * Own(One, 53)) / Lumps + Clock * (0.94 + 0.12 * Own(T, 50)), Round);
				// (filmed, it is spray and no solid lumps from the top of its way on: against the light those are black needles)
				if (W < 0.08 || W >= (bFilmed ? 0.45 : 1.0)) continue;
				const double Wide = Share * (0.010 + 0.36 * std::pow(W, 1.6)), Sinks = (0.10 + 0.25 * Own(One, 49)) * Share * W * W;
				const double To = std::min(1.0, W + (0.62 - 0.52 * W) * (0.35 + 0.9 * Own(One, 54)) / Far), Turns = A + 0.9 * (Own(One, 48) - 0.5);
				const Place M = Middle(W), N = Middle(To);
				const double R = std::cos(Turns) * Wide, U = std::sin(Turns) * Wide - Sinks, Opens = 1.0 + 0.10 * W;
				Add({ M.X - S * R, M.Y + C * R, M.Z + U }, { N.X - S * R * Opens, N.Y + C * R * Opens, N.Z + U * Opens - 0.02 * W }, (0.0105 - 0.0065 * W) * (0.45 + 0.9 * Own(One, 55)) * (bFilmed ? 1.1 - 2.0 * W : 1.0), Goes(W));
			}
		}
		// Where it lands: drops that leap up and out, each again and again on its own beat.
		if (From.Water < 0.9 || bFilmed) return;
		const Place Lands = On(1.0);
		for (uint32_t K = 0; K < 2 * Threads; ++K)
		{
			const double Lasts = 0.38 + 0.30 * Own(K, 56), Beat = Clock / Lasts + Own(K, 57);
			const uint32_t Turn = K * 131u + static_cast<uint32_t>(static_cast<int64_t>(std::floor(Beat)) & 0xffff);
			const double Age = (Beat - std::floor(Beat)) * Lasts, A = 2.0 * Pi * Own(Turn, 58), Outward = 0.4 + 1.5 * Own(Turn, 59), Upward = 1.0 + 1.9 * Own(Turn, 60);
			const double Z = Upward * Age - 4.9 * Age * Age;
			if (Z < 0.0) continue;
			const Place Leaps { Outward * std::cos(A) + 0.9 * C, Outward * std::sin(A) + 0.9 * S, Upward - 9.81 * Age };
			const Place P { Lands.X + Leaps.X * Age + 0.24 * (Own(Turn, 61) - 0.5), Lands.Y + Leaps.Y * Age + 0.24 * (Own(Turn, 62) - 0.5), Lands.Z + Z };
			Add(P, { P.X + 0.018 * Leaps.X, P.Y + 0.018 * Leaps.Y, P.Z + 0.018 * Leaps.Z }, 0.004 + 0.004 * Own(Turn, 63), Leaps);
		}
	}
}
