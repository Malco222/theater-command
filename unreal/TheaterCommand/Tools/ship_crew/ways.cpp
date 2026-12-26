// How each man of a ship comes to his post when the gong rings (the rows "crewstations" and "flyCrewStations";
// Battle/ShipCrewStations.h, Battle/DECK-CREW.md, "Battle stations"): where he is before it, sitting on the deck with others,
// leaning on the rail or below behind one of her doors, and his way from there, by her own ladders and stairs, over the
// shields of gun tubs that have no gap, forward along her starboard side and aft along her port side as a navy has it.
//
// Worked out here once and kept in Content/Models/Ships/Stations/<Name>.json, since the game knows her decks by half metres
// off her middle form only: no wall thinner than that, no guard rail, no deck under another. Here her near form's steel, its
// still figures left out, is laid into columns a fifth of a metre wide, and a man goes where there is floor under him, room for
// his shoulders and nothing before his chest. Her ladders and stairs are found by their rungs and treads, her doors by their
// paint. Where a post can be come to by none of hers, a ladder is thought of where the wall is right for one, few of them and
// each for as many men as can use it; the game draws those.
//
// Usage: ways FOLDER-OF-Fine FOLDER-OF-Crew FOLDER-OF-Stations [NAME ...]     (no names: every ship that has a crew file)
#include "Battle/LandJson.h"
#include "Battle/ShipCrewCore.h"
#include "Battle/ShipDecks.h"
#include "Battle/ShipFineCore.h"
#include "Battle/ShipGunMounts.h"

#include <zlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
	using ShipCrew::Place;

	constexpr double D = 0.2;          // a column's width
	constexpr float Steps = 0.32f;     // what he takes in his stride
	constexpr float Knee = 0.42f, Chest = 1.65f, Head = 1.75f; // what has to be free over the floor beside him and over him
	constexpr float VaultMost = 1.35f; // the highest thing he climbs over without a ladder
	constexpr float LadderMost = 6.0f;
	constexpr float HangsMost = 4.4f;  // the longest that has no wall behind it
	constexpr float Far = 115.f;       // the longest way, in metres run

	std::vector<uint8_t> Whole(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::vector<uint8_t>((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
	}
	std::string Text(const std::string& Path)
	{
		const std::vector<uint8_t> All = Whole(Path);
		return std::string(All.begin(), All.end());
	}
	bool Mesh(const std::string& Path, ShipFineCore::Mesh& Out)
	{
		const std::vector<uint8_t> Packed = Whole(Path);
		uint32_t Long = 0;
		const size_t At = Packed.empty() ? 0 : ShipFineCore::PackedHead(Packed.data(), Packed.size(), Long);
		if (At == 0) return false;
		std::vector<uint8_t> Raw(Long);
		uLongf Got = Long;
		return uncompress(Raw.data(), &Got, Packed.data() + At, Packed.size() - At) == Z_OK && ShipFineCore::Read(Raw.data(), Raw.size(), Out);
	}

	uint32_t Stir(uint32_t X)
	{
		X ^= X >> 16;
		X *= 0x7FEB352Du;
		X ^= X >> 15;
		X *= 0x846CA68Bu;
		return X ^ X >> 16;
	}
	double Own(uint32_t Seed, uint32_t K) { return static_cast<double>(Stir(Seed + K * 0x9E3779B9u) >> 8) / 16777216.0; }

	/** Her steel by columns: in each, from where to where it reaches, from below. */
	struct Columns
	{
		int Nx = 0, Ny = 0;
		double X0 = 0.0, Y0 = 0.0; // the first column's corner: x ahead, y to starboard
		std::vector<std::vector<std::pair<float, float>>> Spans;
		std::vector<std::vector<std::pair<float, float>>> Flats; // and what lies flat in it: how high, and how much of the column it covers

		void Lay(double LeastX, double MostX, double LeastY, double MostY)
		{
			X0 = LeastX - 2.0 * D;
			Y0 = LeastY - 2.0 * D;
			Nx = static_cast<int>(std::ceil((MostX - LeastX) / D)) + 4;
			Ny = static_cast<int>(std::ceil((MostY - LeastY) / D)) + 4;
			Spans.assign(static_cast<size_t>(Nx) * static_cast<size_t>(Ny), {});
			Flats.assign(Spans.size(), {});
		}
		int At(double X, double Y) const
		{
			const int I = static_cast<int>(std::floor((X - X0) / D)), J = static_cast<int>(std::floor((Y - Y0) / D));
			return I < 0 || J < 0 || I >= Nx || J >= Ny ? -1 : J * Nx + I;
		}
		Place Middle(int C) const { return { X0 + (C % Nx + 0.5) * D, Y0 + (C / Nx + 0.5) * D, 0.0 }; }

		/** One triangle: cut by the columns it lies over. */
		void Add(const Place& A, const Place& B, const Place& C)
		{
			std::vector<Place> Row, Rest { A, B, C }, One, Next;
			const int J0 = Cell(std::min({ A.Y, B.Y, C.Y }) - Y0, Ny), J1 = Cell(std::max({ A.Y, B.Y, C.Y }) - Y0, Ny);
			for (int J = J0; J <= J1; ++J)
			{
				Cut(Rest, Row, Next, Y0 + (J + 1) * D, &Place::Y);
				Rest.swap(Next);
				if (Row.size() < 3) continue;
				double Least = 1e9, Most = -1e9;
				for (const Place& P : Row)
				{
					Least = std::min(Least, P.X);
					Most = std::max(Most, P.X);
				}
				std::vector<Place> Strip = Row, After;
				for (int I = Cell(Least - X0, Nx); I <= Cell(Most - X0, Nx); ++I)
				{
					Cut(Strip, One, After, X0 + (I + 1) * D, &Place::X);
					Strip.swap(After);
					if (One.size() < 3) continue;
					float Low = 1e9f, High = -1e9f;
					for (const Place& P : One)
					{
						Low = std::min(Low, static_cast<float>(P.Z));
						High = std::max(High, static_cast<float>(P.Z));
					}
					const size_t Here = static_cast<size_t>(J) * static_cast<size_t>(Nx) + static_cast<size_t>(I);
					Spans[Here].emplace_back(Low - 0.005f, High + 0.005f);
					double Covers = 0.0;
					for (size_t K = 0; K < One.size(); ++K)
					{
						const Place &P = One[K], &Q = One[(K + 1) % One.size()];
						Covers += 0.5 * (P.X * Q.Y - Q.X * P.Y);
					}
					if (High - Low < 0.15f && std::fabs(Covers) > 1.0e-5) Flats[Here].emplace_back(High, static_cast<float>(std::fabs(Covers) / (D * D)));
				}
			}
		}
		void Settle()
		{
			for (auto& Each : Spans)
			{
				std::sort(Each.begin(), Each.end());
				size_t N = 0;
				for (size_t K = 0; K < Each.size(); ++K)
				{
					if (N > 0 && Each[K].first <= Each[N - 1].second + 0.03f) Each[N - 1].second = std::max(Each[N - 1].second, Each[K].second);
					else Each[N++] = Each[K];
				}
				Each.resize(N);
				Each.shrink_to_fit();
			}
		}
		/** The lowest a man's soles have to be, at Least or higher, for Tall over them to be free in that column; more than Most:
		 * 1e9. */
		float Passes(int C, float Least, float Tall, float Most) const
		{
			float H = Least;
			for (const auto& S : Spans[static_cast<size_t>(C)])
			{
				if (S.second > H + 0.02f && S.first < H + Tall) H = S.second;
				if (H > Most) return 1e9f;
			}
			return H;
		}
		/** How much of the nine columns round him what lies so high there covers: a deck, or only a wire, a spar, the edge of a
		 * frame. */
		float Firm(int C, float High) const
		{
			float Has = 0.f;
			for (int J = -1; J <= 1; ++J)
			{
				for (int I = -1; I <= 1; ++I)
				{
					float Here = 0.f;
					for (const auto& F : Flats[static_cast<size_t>(C + J * Nx + I)]) Here += std::fabs(F.first - High) < (I == 0 && J == 0 ? 0.05f : 0.13f) ? F.second : 0.f;
					Has += std::min(1.f, Here);
				}
			}
			return Has;
		}
		bool Free(int C, float From, float To) const
		{
			for (const auto& S : Spans[static_cast<size_t>(C)])
			{
				if (S.second > From && S.first < To) return false;
			}
			return true;
		}
		/** How much of the height from From to To is steel there. */
		float Filled(int C, float From, float To) const
		{
			float Has = 0.f;
			for (const auto& S : Spans[static_cast<size_t>(C)]) Has += std::max(0.f, std::min(To, S.second) - std::max(From, S.first));
			return Has;
		}

	private:
		static int Cell(double Off, int Many) { return std::clamp(static_cast<int>(std::floor(Off / D)), 0, Many - 1); }
		static void Cut(const std::vector<Place>& Of, std::vector<Place>& Below, std::vector<Place>& Above, double At, double Place::* By)
		{
			Below.clear();
			Above.clear();
			for (size_t K = 0; K < Of.size(); ++K)
			{
				const Place &A = Of[K], &B = Of[(K + 1) % Of.size()];
				const double Da = A.*By - At, Db = B.*By - At;
				if (Da <= 0.0) Below.push_back(A);
				if (Da >= 0.0) Above.push_back(A);
				if ((Da < 0.0 && Db > 0.0) || (Da > 0.0 && Db < 0.0))
				{
					const double W = Da / (Da - Db);
					const Place P { A.X + (B.X - A.X) * W, A.Y + (B.Y - A.Y) * W, A.Z + (B.Z - A.Z) * W };
					Below.push_back(P);
					Above.push_back(P);
				}
			}
		}
	};

	/** A way over something, up or down: a tub's shield, a step too high for his stride, a ladder, a flight of stairs. */
	struct Link
	{
		int A = 0, B = 0;         // nodes
		float Over = 0.f;         // how high his soles have to go
		float Cost = 0.f;
		int Ladder = -1;          // of Found (her own), or
		int Thought = -1;         // of Thoughts
		bool bStairs = false;
	};
	/** A ladder or a flight of stairs of hers. */
	struct Rungs
	{
		Place Foot, Top;          // the middles of its lowest and its highest rung
		double X = 1.0, Y = 0.0;  // along a rung
		int Many = 0;
		bool bStairs = false;
	};
	struct Door
	{
		Place At;                 // the middle of its foot
		double OutX = 0.0, OutY = 0.0;
		bool bOpen = false;
		int Node = -1;            // the floor before it
		double Wide = 0.7, High = 1.7, Proud = 0.0; // its leaf's size, and how far its face stands out from At
	};
	/** A piece of her that hangs together by its corners. */
	struct Piece
	{
		int Paint = 0;
		bool bTurns = false;      // of a turret
		Place Least { 1e9, 1e9, 1e9 }, Most { -1e9, -1e9, -1e9 };
		std::vector<Place> At;
		Place Facing;             // its triangles', each by its size
	};

	/** Where a man may be before the gong. */
	struct Berth
	{
		enum class Is { Sit, Stand, Rail, Door } How = Is::Stand;
		Place At;
		double Facing = 0.0;
		int Node = -1, Door = -1;
		bool bTaken = false;
	};

	struct Ship
	{
		std::string Name;
		Columns All, Fixed;       // her steel; and without the light guns' mountings, which their crews reach into
		Columns Turns;            // her turrets and those mountings: what is not where it was once she fights
		ShipCrew::Plan Her;
		// (the floor: nodes, by column)
		std::vector<int> First;   // of a column; one more at the end
		std::vector<int> Col;
		std::vector<float> Z;
		std::vector<uint8_t> Shy; // 1 the last step before an edge, 2 where men are
		std::vector<uint8_t> Thin; // 1 where he has to turn his shoulders
		std::vector<std::vector<int>> Links; // by node, into Ways
		std::vector<uint8_t> Perch;          // by node: too narrow to run on
		struct Tube
		{
			Place At;                         // its mouth
			double X = 0.0, Y = 0.0;          // which way it looks
		};
		std::vector<Tube> Tubes;              // her torpedoes on deck, which nobody runs over
		std::vector<Link> Ways;
		std::vector<Rungs> Found;
		std::vector<Door> Doors;
		std::vector<uint8_t> Used; // by Ways: a thought-of ladder that is there now
		float FlightAt = 0.f;      // a carrier's flight deck, 0 none
		std::vector<std::array<Place, 3>> Plates; // her steel itself, but for the light guns' mountings

		/** Between two places a step apart with something as high as Up between them: how many hundredths of the way it is to the
		 * wall (bWall: to its middle, or to a hand's breadth into a thicker thing), else to the edge of what he gets up on. 0: nothing
		 * found there. */
		int EdgeOn(const Place& A, const Place& B, double Up, bool bWall) const
		{
			const double Step = std::hypot(B.X - A.X, B.Y - A.Y);
			if (Step < 0.05) return 0;
			const double Ux = (B.X - A.X) / Step, Uy = (B.Y - A.Y) / Step;
			double Begins = 1e9, Ends = -1e9;
			for (const std::array<Place, 3>& T : Plates)
			{
				// (where the upright plane through the two cuts it, and of that what lies under the top of the thing)
				double On[3], Off[3];
				for (size_t K = 0; K < 3; ++K)
				{
					On[K] = (T[K].X - A.X) * Ux + (T[K].Y - A.Y) * Uy;
					Off[K] = (T[K].Y - A.Y) * Ux - (T[K].X - A.X) * Uy;
				}
				if (std::min({ Off[0], Off[1], Off[2] }) > 0.0 || std::max({ Off[0], Off[1], Off[2] }) <= 0.0) continue;
				if (std::max({ On[0], On[1], On[2] }) < 0.0 || std::min({ On[0], On[1], On[2] }) > Step) continue;
				if (std::max({ T[0].Z, T[1].Z, T[2].Z }) < Up - 0.35 || std::min({ T[0].Z, T[1].Z, T[2].Z }) > Up + 0.05) continue;
				double Cut[2][2];
				int Many = 0;
				for (size_t K = 0; K < 3 && Many < 2; ++K)
				{
					const size_t N = (K + 1) % 3;
					if ((Off[K] <= 0.0) == (Off[N] <= 0.0)) continue;
					const double W = Off[K] / (Off[K] - Off[N]);
					Cut[Many][0] = On[K] + (On[N] - On[K]) * W;
					Cut[Many++][1] = T[K].Z + (T[N].Z - T[K].Z) * W;
				}
				for (int Q = 0; Many == 2 && Q <= 20; ++Q)
				{
					const double W = 0.05 * Q, X = Cut[0][0] + (Cut[1][0] - Cut[0][0]) * W, High = Cut[0][1] + (Cut[1][1] - Cut[0][1]) * W;
					if (X < 0.02 || X > Step - 0.02 || High < Up - 0.35 || High > Up + 0.05) continue;
					Begins = std::min(Begins, X);
					Ends = std::max(Ends, X);
				}
			}
			if (Begins > Ends) return 0;
			return std::clamp(static_cast<int>(std::lround(100.0 * (bWall ? std::min(0.5 * (Begins + Ends), Begins + 0.10) : Begins) / Step)), 1, 99);
		}

		int NodeAt(int C, float Height, float Off) const
		{
			if (C < 0) return -1;
			int Best = -1;
			for (int N = First[static_cast<size_t>(C)]; N < First[static_cast<size_t>(C) + 1]; ++N)
			{
				const float Gap = std::fabs(Z[static_cast<size_t>(N)] - Height);
				if (Gap <= Off)
				{
					Off = Gap;
					Best = N;
				}
			}
			return Best;
		}
		Place Of(int N) const
		{
			Place P = All.Middle(Col[static_cast<size_t>(N)]);
			P.Z = static_cast<double>(Z[static_cast<size_t>(N)]);
			return P;
		}

		/** Whether that is a carrier's flight deck. */
		bool Flight(int N) const { return FlightAt > 0.f && std::fabs(Z[static_cast<size_t>(N)] - FlightAt) < 0.35f; }
		/** Whether there is level floor for so far round it, and nobody's post on it. */
		bool Open(int N, double Reach) const
		{
			const int G = static_cast<int>(Reach / D) + 1;
			const float H = Z[static_cast<size_t>(N)];
			const int C = Col[static_cast<size_t>(N)];
			for (int Di = -G; Di <= G; ++Di)
			{
				for (int Dj = -G; Dj <= G; ++Dj)
				{
					if (std::hypot(Di * D, Dj * D) > Reach) continue;
					const int I = C % All.Nx + Di, J = C / All.Nx + Dj;
					if (I < 1 || J < 1 || I + 1 >= All.Nx || J + 1 >= All.Ny) return false;
					const int M = NodeAt(J * All.Nx + I, H, 0.16f);
					if (M < 0 || Shy[static_cast<size_t>(M)] == 2 || Thin[static_cast<size_t>(M)]) return false;
				}
			}
			return true;
		}

		/** Whether that is the top of a torpedo tube, or of what stands on it. */
		bool OnTube(int C, float Height) const
		{
			const Place P = All.Middle(C);
			for (const Tube& T : Tubes)
			{
				const double X = P.X - T.At.X, Y = P.Y - T.At.Y, Along = X * T.X + Y * T.Y;
				if (Along < 0.4 && Along > -9.0 && std::fabs(Y * T.X - X * T.Y) < 0.5 && Height > T.At.Z - 0.3 && Height < T.At.Z + 0.7) return true;
			}
			return false;
		}

		void LayFloor()
		{
			const size_t Many = All.Spans.size();
			First.assign(Many + 1, 0);
			for (size_t C = 0; C < Many; ++C)
			{
				First[C] = static_cast<int>(Z.size());
				const int I = static_cast<int>(C) % All.Nx, J = static_cast<int>(C) / All.Nx;
				if (I == 0 || J == 0 || I + 1 >= All.Nx || J + 1 >= All.Ny) continue;
				const auto& Here = All.Spans[C];
				for (size_t K = 0; K < Here.size(); ++K)
				{
					const float T = Here[K].second;
					if (!Turns.Free(static_cast<int>(C), T - 0.08f, T + 0.02f)) continue;
					if (T < 0.8f || (K + 1 < Here.size() && Here[K + 1].first < T + Head)) continue;
					if (OnTube(static_cast<int>(C), T)) continue;
					if (All.Firm(static_cast<int>(C), T) < 3.4f) continue;
					bool bRoom = true;
					for (const int N : { static_cast<int>(C) - 1, static_cast<int>(C) + 1, static_cast<int>(C) - All.Nx, static_cast<int>(C) + All.Nx }) bRoom = bRoom && All.Free(N, T + Knee, T + Chest);
					if (!bRoom && !All.Free(static_cast<int>(C), T + Knee, T + Chest)) continue;
					Thin.push_back(bRoom ? 0 : 1);
					Z.push_back(T);
					Col.push_back(static_cast<int>(C));
				}
			}
			First[Many] = static_cast<int>(Z.size());
			Links.assign(Z.size(), {});
			Shy.assign(Z.size(), 0);
			if (Her.bCarrier)
			{
				std::map<int, int> Heights;
				for (const float H : Z) ++Heights[static_cast<int>(std::lround(H * 5.f))];
				int Most = 0;
				for (const auto& E : Heights)
				{
					if (E.first < 40 || E.second < Most) continue;
					Most = E.second;
					FlightAt = static_cast<float>(E.first) / 5.f;
				}
			}
			// (a torpedo tube, a pipe, the top of a wall: no broader than a man's foot is long, and lower on both sides of it)
			Perch.assign(Z.size(), 0);
			for (size_t N = 0; N < Z.size(); ++N)
			{
				for (const int Way : { 1, All.Nx, All.Nx + 1, All.Nx - 1 })
				{
					auto Low = [&](int Side)
					{
						for (int K = 1; K <= 2; ++K)
						{
							if (NodeAt(Col[N] + Side * Way * K, Z[N], 0.06f) < 0 && All.Free(Col[N] + Side * Way * K, Z[N] - 0.05f, Z[N] + 0.4f)) return true;
						}
						return false;
					};
					if (Low(1) && Low(-1)) Perch[N] = 1;
				}
			}
			// (an edge without a rail: nobody runs right along it)
			for (size_t N = 0; N < Z.size(); ++N)
			{
				for (const int Next : { Col[N] - 1, Col[N] + 1, Col[N] - All.Nx, Col[N] + All.Nx })
				{
					if (All.Free(Next, Z[N] - 0.7f, Z[N] + 0.1f)) Shy[N] = 1;
				}
			}
		}

		void Join(int A, int B, float Over, float Cost, int Ladder, int Thought, bool bStairs = false)
		{
			const int K = static_cast<int>(Ways.size());
			Ways.push_back({ A, B, Over, Cost, Ladder, Thought, bStairs });
			Links[static_cast<size_t>(A)].push_back(K);
			Links[static_cast<size_t>(B)].push_back(K);
		}

		/** Over what he cannot walk round: shields and steps; and where a ladder could stand. */
		void LayOver()
		{
			const int Side[4] = { 1, -1, All.Nx, -All.Nx };
			for (int A = 0; A < static_cast<int>(Z.size()); ++A)
			{
				const int C = Col[static_cast<size_t>(A)], I = C % All.Nx, J = C / All.Nx;
				const float Za = Z[static_cast<size_t>(A)];
				for (int W = 0; W < 4; ++W)
				{
					// (floor beside him that way: then there is nothing to climb but what juts out over it)
					const bool bFloor = NodeAt(C + Side[W], Za, Steps) >= 0;
					bool bVault = bFloor, bLadder = false;
					for (int K = 2; K <= 5; ++K)
					{
						const int I2 = I + (W < 2 ? Side[W] * K : 0), J2 = J + (W == 2 ? K : W == 3 ? -K : 0);
						if (I2 < 0 || J2 < 0 || I2 >= All.Nx || J2 >= All.Ny) break;
						const int To = J2 * All.Nx + I2;
						for (int B = First[static_cast<size_t>(To)]; B < First[static_cast<size_t>(To) + 1]; ++B)
						{
							const float Zb = Z[static_cast<size_t>(B)], Rise = Zb - Za;
							if (B < A && std::fabs(Rise) <= VaultMost) continue; // (once a pair)
							if (Rise < -VaultMost || Rise > LadderMost) continue;
							const bool bHigh = Rise > VaultMost;
							if ((bHigh && bLadder) || (!bHigh && bVault)) continue;
							float Over = std::max(Za, Zb);
							for (int Q = 0; Q <= K; ++Q) Over = std::max(Over, All.Passes(C + Side[W] * Q, Over, 1.3f, std::max(Za, Zb) + VaultMost));
							// (and once more: what the last column asks for has to pass in the first)
							for (int Q = 0; Q <= K; ++Q) Over = std::max(Over, All.Passes(C + Side[W] * Q, Over, 1.3f, std::max(Za, Zb) + VaultMost));
							if (Over > std::max(Za, Zb) + VaultMost) continue;
							if (!bHigh)
							{
								if (Over - std::min(Za, Zb) > VaultMost) continue;
								bVault = true;
								Join(A, B, Over, 7.f + 3.f * (2.f * Over - Za - Zb), -1, -1);
								continue;
							}
							if (K > 4) continue;
							// (air over his head all the way up, and a wall before him to fix it to; or a short one that stands on the
							// deck and holds on to the edge above, as they do under a tub that juts out)
							if (!All.Free(C, Za + 0.1f, Over + Head)) continue;
							const float Wall = std::max(All.Filled(C + Side[W], Za + 0.3f, Zb), All.Filled(C + Side[W] * 2, Za + 0.3f, Zb)) / (Rise - 0.3f);
							if (Wall < 0.35f && Rise > HangsMost) continue;
							bLadder = true;
							Join(A, B, Over, 3.f + 2.7f * (Over - Za) + 2.f * (Over - Zb) + 8.f * (1.f - std::min(1.f, Wall)) + (Wall < 0.35f ? 6.f : 0.f), -1, static_cast<int>(Ways.size()));
						}
					}
				}
			}
		}

		/** Her own ladders and stairs: from the floor at their feet to that at their heads. */
		void LayLadders()
		{
			for (size_t K = 0; K < Found.size(); ++K)
			{
				const Rungs& R = Found[K];
				auto Near = [this](const Place& At, float Low, float High, double Reach)
				{
					int Best = -1;
					double Least = 1e9;
					const int G = static_cast<int>(Reach / D) + 1;
					for (int Di = -G; Di <= G; ++Di)
					{
						for (int Dj = -G; Dj <= G; ++Dj)
						{
							const int C = All.At(At.X + Di * D, At.Y + Dj * D);
							if (C < 0) continue;
							for (int N = First[static_cast<size_t>(C)]; N < First[static_cast<size_t>(C) + 1]; ++N)
							{
								const float H = Z[static_cast<size_t>(N)];
								const double Off = std::hypot(Of(N).X - At.X, Of(N).Y - At.Y);
								if (H < Low || H > High || Off > Reach || Off >= Least) continue;
								Least = Off;
								Best = N;
							}
						}
					}
					return Best;
				};
				const float Low = static_cast<float>(R.Foot.Z), High = static_cast<float>(R.Top.Z);
				const int A = Near(R.Foot, Low - 0.75f, Low + 0.05f, 0.95), B = Near(R.Top, std::max(High - 1.25f, Low + 0.6f), High + 0.6f, 1.05);
				if (A < 0 || B < 0 || Z[static_cast<size_t>(B)] < Z[static_cast<size_t>(A)] + 0.6f) continue;
				const float Rise = Z[static_cast<size_t>(B)] - Z[static_cast<size_t>(A)];
				Join(A, B, Z[static_cast<size_t>(B)], R.bStairs ? 1.5f * Rise + 1.f : 2.7f * Rise + 3.f, static_cast<int>(K), -1, R.bStairs);
			}
		}

		struct Field
		{
			std::vector<float> Cost;
			std::vector<int> Next, By; // the next node on the way, and the link it is by, -1 on foot
		};
		/** From everywhere to a post: Goals its floor and what the last steps from there cost. */
		void Spread(const std::vector<std::pair<int, float>>& Goals, uint32_t Seed, Field& Out) const
		{
			Out.Cost.assign(Z.size(), 1.0e9f);
			Out.Next.assign(Z.size(), -1);
			Out.By.assign(Z.size(), -1);
			using Entry = std::pair<float, int>;
			std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> Open;
			for (const auto& G : Goals)
			{
				if (Out.Cost[static_cast<size_t>(G.first)] <= G.second) continue;
				Out.Cost[static_cast<size_t>(G.first)] = G.second;
				Open.push({ G.second, G.first });
			}
			// (no two men take quite the same line: each finds some two-metre squares of the deck longer than others)
			std::vector<float> Likes(static_cast<size_t>(All.Nx / 10 + 1) * static_cast<size_t>(All.Ny / 10 + 1));
			for (size_t K = 0; K < Likes.size(); ++K) Likes[K] = static_cast<float>(1.0 + 0.5 * Own(Seed, static_cast<uint32_t>(K) + 40u));
			auto Reach = [&](int From, int To, float Cost, int By)
			{
				if (Cost >= Out.Cost[static_cast<size_t>(From)]) return;
				Out.Cost[static_cast<size_t>(From)] = Cost;
				Out.Next[static_cast<size_t>(From)] = To;
				Out.By[static_cast<size_t>(From)] = By;
				Open.push({ Cost, From });
			};
			while (!Open.empty())
			{
				const Entry E = Open.top();
				Open.pop();
				const int Here = E.second;
				if (E.first > Out.Cost[static_cast<size_t>(Here)] || E.first > Far) continue;
				const int C = Col[static_cast<size_t>(Here)], I = C % All.Nx, J = C / All.Nx;
				const float H = Z[static_cast<size_t>(Here)];
				const double Y = All.Y0 + (J + 0.5) * D;
				const float Mine = Likes[static_cast<size_t>(J / 10) * static_cast<size_t>(All.Nx / 10 + 1) + static_cast<size_t>(I / 10)];
				bool bStraight[4] = {};
				for (int K = 0; K < 8; ++K)
				{
					constexpr int Di[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, Dj[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
					if (K >= 4 && (!bStraight[K < 6 ? 0 : 1] || !bStraight[K % 2 == 0 ? 2 : 3])) continue;
					const int N = NodeAt(C + Di[K] + Dj[K] * All.Nx, H, Steps);
					if (N < 0) continue;
					if (K < 4) bStraight[K] = true;
					// (a man goes from there to here: forward where Di is below 0. Forward on her port side or aft on her starboard, he
					// goes against the stream)
					const bool bAgainst = std::fabs(Y) > 1.0 && Di[K] != 0 && (Di[K] < 0) != (Y > 0.0);
					const float Rise = std::fabs(Z[static_cast<size_t>(N)] - H);
					const float Step = (K < 4 ? 0.2f : 0.2828f) * Mine * (bAgainst ? 1.7f : 1.f) * (Shy[static_cast<size_t>(N)] == 0 ? 1.f : Shy[static_cast<size_t>(N)] == 1 ? 1.6f : 4.f) * (Thin[static_cast<size_t>(N)] ? 2.6f : 1.f) * (Perch[static_cast<size_t>(N)] ? 12.f : 1.f) + 1.5f * (Rise > 0.05f ? Rise : 0.f);
					Reach(N, Here, E.first + Step, -1);
				}
				for (const int K : Links[static_cast<size_t>(Here)])
				{
					const Link& L = Ways[static_cast<size_t>(K)];
					const bool bPerch = Perch[static_cast<size_t>(L.A)] || Perch[static_cast<size_t>(L.B)];
					Reach(L.A == Here ? L.B : L.A, Here, E.first + L.Cost + (L.Thought >= 0 && !Used[static_cast<size_t>(K)] ? 32.f : 0.f) + (bPerch ? 24.f : 0.f), K);
				}
			}
		}

		/** Whether he may run straight from one node to another: floor all the way, as a line drawn from the one to the other has it. */
		bool Sees(int A, int B, bool bShy) const
		{
			const Place P = Of(A), Q = Of(B);
			const double Long = std::hypot(P.X - Q.X, P.Y - Q.Y);
			if (Long > 9.0) return false;
			const int Many = std::max(1, static_cast<int>(std::ceil(Long / 0.1)));
			for (int K = 1; K < Many; ++K)
			{
				const double W = static_cast<double>(K) / Many;
				const int N = NodeAt(All.At(P.X + (Q.X - P.X) * W, P.Y + (Q.Y - P.Y) * W), static_cast<float>(P.Z + (Q.Z - P.Z) * W), 0.09f);
				if (N < 0 || (bShy && (Shy[static_cast<size_t>(N)] == 2 || Thin[static_cast<size_t>(N)] || Perch[static_cast<size_t>(N)]))) return false;
			}
			return true;
		}
	};

	/** Whether the triangle that begins at that place of her index is of her hull, no turret's. */
	bool OnHull(const ShipFineCore::Mesh& M, size_t K)
	{
		return M.Groups.empty() || (K >= M.Groups[0].FirstIndex && K < static_cast<size_t>(M.Groups[0].FirstIndex) + M.Groups[0].Indices);
	}

	/** Her pieces of some paints, by the corners they share. */
	std::vector<Piece> PiecesOf(const ShipFineCore::Mesh& M)
	{
		// (points at one place are one)
		std::vector<uint32_t> Root(M.Points);
		std::unordered_map<uint64_t, uint32_t> Known;
		Known.reserve(M.Points);
		auto At = [&M](uint32_t I) { return Place { -static_cast<double>(M.At[I * 3]), -static_cast<double>(M.At[I * 3 + 1]), static_cast<double>(M.At[I * 3 + 2]) }; };
		for (uint32_t I = 0; I < M.Points; ++I)
		{
			const Place P = At(I);
			auto Q = [](double V) { return static_cast<uint64_t>(static_cast<int64_t>(std::llround(V * 500.0)) + (1 << 20)) & 0x1fffffu; };
			const uint64_t Key = Q(P.X) << 42 | Q(P.Y) << 21 | Q(P.Z);
			Root[I] = Known.emplace(Key, I).first->second;
		}
		std::function<uint32_t(uint32_t)> Up = [&Root](uint32_t I)
		{
			while (Root[I] != I)
			{
				Root[I] = Root[Root[I]];
				I = Root[I];
			}
			return I;
		};
		for (size_t K = 0; K + 2 < M.Index.size(); K += 3)
		{
			const uint32_t A = Up(M.Index[K]), B = Up(M.Index[K + 1]), C = Up(M.Index[K + 2]);
			Root[B] = A;
			Root[Up(C)] = A;
		}
		std::unordered_map<uint32_t, size_t> Which;
		std::vector<Piece> Out;
		std::vector<uint32_t> Size;
		for (size_t K = 0; K + 2 < M.Index.size(); K += 3)
		{
			const auto Row = Which.emplace(Up(M.Index[K]), Out.size());
			if (Row.second)
			{
				Out.emplace_back();
				Out.back().Paint = M.Paint[M.Index[K]];
			}
			Piece& P = Out[Row.first->second];
			const Place A = At(M.Index[K]), B = At(M.Index[K + 1]), C = At(M.Index[K + 2]);
			for (const Place& V : { A, B, C })
			{
				P.Least = { std::min(P.Least.X, V.X), std::min(P.Least.Y, V.Y), std::min(P.Least.Z, V.Z) };
				P.Most = { std::max(P.Most.X, V.X), std::max(P.Most.Y, V.Y), std::max(P.Most.Z, V.Z) };
				if (P.At.size() < 400) P.At.push_back(V);
			}
			// (the facing its points carry: which way round a triangle's corners run does not tell)
			const int8_t* F = &M.Facing[M.Index[K] * 3];
			const Place U { B.X - A.X, B.Y - A.Y, B.Z - A.Z }, V { C.X - A.X, C.Y - A.Y, C.Z - A.Z };
			const double Big = std::sqrt(std::pow(U.Y * V.Z - U.Z * V.Y, 2) + std::pow(U.Z * V.X - U.X * V.Z, 2) + std::pow(U.X * V.Y - U.Y * V.X, 2)) / 127.0;
			P.bTurns = P.bTurns || !OnHull(M, K);
			P.Facing = { P.Facing.X - F[0] * Big, P.Facing.Y - F[1] * Big, P.Facing.Z + F[2] * Big };
		}
		return Out;
	}

	/** The long level way of a thin piece, and how long it is. */
	double LongWay(const Piece& P, double& OutX, double& OutY)
	{
		double Most = 0.0;
		for (size_t A = 0; A < P.At.size(); ++A)
		{
			for (size_t B = A + 1; B < P.At.size(); ++B)
			{
				const double X = P.At[B].X - P.At[A].X, Y = P.At[B].Y - P.At[A].Y, L = std::hypot(X, Y);
				if (L <= Most) continue;
				Most = L;
				OutX = X / L;
				OutY = Y / L;
			}
		}
		return Most;
	}

	/** The way a rung or a tread lies: that across which it is narrowest (a tread's longest way is from corner to corner of it). */
	double Lies(const Piece& P, double& OutX, double& OutY, double& OutAcross)
	{
		double Long = 0.0;
		OutAcross = 1.0e9;
		for (int A = 0; A < 90; ++A)
		{
			const double X = std::cos(A * 0.0349066), Y = std::sin(A * 0.0349066);
			double Least = 1.0e9, Most = -1.0e9, From = 1.0e9, To = -1.0e9;
			for (const Place& V : P.At)
			{
				const double Along = V.X * X + V.Y * Y, Over = V.Y * X - V.X * Y;
				Least = std::min(Least, Over);
				Most = std::max(Most, Over);
				From = std::min(From, Along);
				To = std::max(To, Along);
			}
			if (Most - Least >= OutAcross) continue;
			OutAcross = Most - Least;
			Long = To - From;
			OutX = X;
			OutY = Y;
		}
		return Long;
	}

	/** Ladders and stairs: rungs and treads one over another, all as long and as far apart. */
	void FindLadders(const std::vector<Piece>& Pieces, std::vector<Rungs>& Out)
	{
		struct Rung
		{
			Place Mid;
			double Long = 0.0, X = 0.0, Y = 0.0;
			int Above = -1;
			bool bUnder = false;
		};
		std::vector<Rung> All;
		for (const Piece& P : Pieces)
		{
			if (P.Most.Z - P.Least.Z > 0.07 || P.At.size() > 200 || std::hypot(P.Most.X - P.Least.X, P.Most.Y - P.Least.Y) > 0.95) continue;
			Rung R;
			double Across = 0.0;
			R.Long = Lies(P, R.X, R.Y, Across);
			if (R.Long < 0.26 || R.Long > 0.85 || Across > 0.30 || Across > 0.7 * R.Long) continue;
			R.Mid = { 0.5 * (P.Least.X + P.Most.X), 0.5 * (P.Least.Y + P.Most.Y), 0.5 * (P.Least.Z + P.Most.Z) };
			All.push_back(R);
		}
		std::sort(All.begin(), All.end(), [](const Rung& A, const Rung& B) { return A.Mid.Z < B.Mid.Z; });
		for (size_t A = 0; A < All.size(); ++A)
		{
			double Least = 1e9;
			for (size_t B = A + 1; B < All.size() && All[B].Mid.Z < All[A].Mid.Z + 0.46; ++B)
			{
				const double Dz = All[B].Mid.Z - All[A].Mid.Z, Off = std::hypot(All[B].Mid.X - All[A].Mid.X, All[B].Mid.Y - All[A].Mid.Y);
				if (Dz < 0.14 || Off > 0.45 || std::fabs(All[B].Long - All[A].Long) > 0.06 || std::fabs(All[A].X * All[B].X + All[A].Y * All[B].Y) < 0.97) continue;
				// (a flight goes on straight ahead, not along its treads)
				if (std::fabs((All[B].Mid.X - All[A].Mid.X) * All[A].X + (All[B].Mid.Y - All[A].Mid.Y) * All[A].Y) > 0.06) continue;
				if (Off + Dz < Least)
				{
					Least = Off + Dz;
					All[A].Above = static_cast<int>(B);
				}
			}
			if (All[A].Above >= 0) All[static_cast<size_t>(All[A].Above)].bUnder = true;
		}
		for (size_t A = 0; A < All.size(); ++A)
		{
			if (All[A].bUnder || All[A].Above < 0) continue;
			Rungs R;
			R.Foot = R.Top = All[A].Mid;
			R.X = All[A].X;
			R.Y = All[A].Y;
			for (int K = static_cast<int>(A); K >= 0; K = All[static_cast<size_t>(K)].Above)
			{
				R.Top = All[static_cast<size_t>(K)].Mid;
				++R.Many;
			}
			const double Goes = std::hypot(R.Top.X - R.Foot.X, R.Top.Y - R.Foot.Y);
			R.bStairs = Goes > 0.35 * (R.Top.Z - R.Foot.Z);
			if (R.Many >= 4) Out.push_back(R);
		}
	}

	void FindDoors(const std::vector<Piece>& Pieces, int Leaf, int Dark, std::vector<Door>& Out)
	{
		std::vector<Door> Shut;
		for (const Piece& P : Pieces)
		{
			if ((P.Paint != Leaf && P.Paint != Dark) || P.bTurns) continue;
			const double High = P.Most.Z - P.Least.Z;
			double X = 0.0, Y = 0.0;
			if (High < 1.25 || High > 2.4) continue;
			// (a man's door, or a hangar's shutter)
			const double Wide = LongWay(P, X, Y);
			if (Wide < 0.42 || (Wide > 1.25 && (Wide < 3.0 || P.Paint == Dark))) continue;
			double Thick = 0.0;
			for (const Place& V : P.At) Thick = std::max(Thick, std::fabs(-(V.X - P.At[0].X) * Y + (V.Y - P.At[0].Y) * X));
			if (Thick > 0.42) continue;
			// (upright: a gun's embrasure in a sloping face is none)
			if (P.Paint == Dark && std::fabs(P.Facing.Z) > 0.12 * (std::hypot(P.Facing.X, P.Facing.Y) + 1.0e-6)) continue;
			Door E;
			E.At = { 0.5 * (P.Least.X + P.Most.X), 0.5 * (P.Least.Y + P.Most.Y), P.Least.Z };
			E.OutX = -Y;
			E.OutY = X;
			if (P.Facing.X * E.OutX + P.Facing.Y * E.OutY < 0.0)
			{
				E.OutX = -E.OutX;
				E.OutY = -E.OutY;
			}
			E.bOpen = P.Paint == Dark;
			for (const Place& V : P.At) E.Proud = std::max(E.Proud, std::fabs((V.X - E.At.X) * E.OutX + (V.Y - E.At.Y) * E.OutY));
			// (in a hangar's shutter a man's own door)
			E.Wide = Wide > 1.4 ? 0.75 : Wide;
			E.High = Wide > 1.4 ? 1.75 : High;
			(E.bOpen ? Out : Shut).push_back(E);
		}
		// (an opening has its leaf hooked back beside it, and that leaf is no door of its own)
		Out.erase(std::remove_if(Out.begin(), Out.end(), [&Shut](const Door& E)
		{
			for (const Door& L : Shut)
			{
				if (std::hypot(L.At.X - E.At.X, L.At.Y - E.At.Y) < 1.3 && std::fabs(L.At.Z - E.At.Z) < 0.6) return false;
			}
			return true;
		}), Out.end());
		const size_t Opens = Out.size();
		for (const Door& E : Shut)
		{
			bool bLeaf = false;
			for (size_t K = 0; K < Opens; ++K) bLeaf = bLeaf || (std::hypot(Out[K].At.X - E.At.X, Out[K].At.Y - E.At.Y) < 1.3 && std::fabs(Out[K].At.Z - E.At.Z) < 0.6);
			if (!bLeaf) Out.push_back(E);
		}
	}

	/** The floor about a post from which a man can take his last steps to it, and what they cost. */
	void LastSteps(const Ship& S, const ShipCrew::Post& P, std::vector<std::pair<int, float>>& Out)
	{
		Out.clear();
		for (int Di = -9; Di <= 9; ++Di)
		{
			for (int Dj = -9; Dj <= 9; ++Dj)
			{
				const int C = S.All.At(P.At.X + Di * D, P.At.Y + Dj * D);
				if (C < 0) continue;
				for (int N = S.First[static_cast<size_t>(C)]; N < S.First[static_cast<size_t>(C) + 1]; ++N)
				{
					const Place At = S.Of(N);
					const double Off = std::hypot(At.X - P.At.X, At.Y - P.At.Y), Rise = P.At.Z - At.Z;
					// (behind an open gun's shield, from the deck round it; up on a turret nobody climbs, she may have trained)
					if (Off > 1.7 || Rise < -0.8 || Rise > (P.Group != 0 ? 0.6 : 1.4)) continue;
					// (what of her, but for her guns, he has to get over)
					float Over = static_cast<float>(std::max(At.Z, P.At.Z));
					const int Many = std::max(1, static_cast<int>(Off / 0.1));
					for (int Q = 0; Q <= Many; ++Q)
					{
						const double W = static_cast<double>(Q) / Many;
						if (W >= 0.85) break; // (what he stands against at his post is in nobody's way)
						const int Here = S.Fixed.At(At.X + (P.At.X - At.X) * W, At.Y + (P.At.Y - At.Y) * W);
						Over = std::max(Over, S.Fixed.Passes(Here, static_cast<float>(At.Z + (P.At.Z - At.Z) * W) + 0.35f, 0.9f, 1.0e8f) - 0.35f);
					}
					if (Over > std::max(At.Z, P.At.Z) + 0.5) continue;
					Out.push_back({ N, static_cast<float>(2.0 * Off + 5.0 * std::fabs(Rise)) });
				}
			}
		}
	}

	/** The widest stretch of floor that hangs together on foot, a carrier's flight deck left out: by node, 1 for each of it. */
	std::vector<uint8_t> MainDeck(const Ship& S)
	{
		std::vector<int> Of(S.Z.size(), -1);
		std::vector<int> Size, Stack;
		for (size_t N = 0; N < Of.size(); ++N)
		{
			if (Of[N] >= 0) continue;
			const int Me = static_cast<int>(Size.size());
			Size.push_back(0);
			Of[N] = Me;
			Stack.push_back(static_cast<int>(N));
			while (!Stack.empty())
			{
				const int Here = Stack.back();
				Stack.pop_back();
				Size.back() += S.Flight(Here) ? 0 : 1;
				const int C = S.Col[static_cast<size_t>(Here)];
				for (const int Side : { 1, -1, S.All.Nx, -S.All.Nx })
				{
					const int Next = S.NodeAt(C + Side, S.Z[static_cast<size_t>(Here)], Steps);
					if (Next < 0 || Of[static_cast<size_t>(Next)] >= 0) continue;
					Of[static_cast<size_t>(Next)] = Me;
					Stack.push_back(Next);
				}
			}
		}
		std::vector<uint8_t> Out(Of.size(), 0);
		if (Size.empty()) return Out;
		const int Most = static_cast<int>(std::max_element(Size.begin(), Size.end()) - Size.begin());
		for (size_t N = 0; N < Of.size(); ++N) Out[N] = Of[N] == Most && !S.Flight(static_cast<int>(N)) ? 1 : 0;
		return Out;
	}

	/** A few men together: about a circle on the deck, or side by side at a rail. */
	struct Ring
	{
		std::vector<Berth> Seats;
		bool bRail = false;
	};
	/** A way as Spread found it: node by node, and the link each is left by, -1 on foot. */
	using Steps_ = std::vector<std::pair<int, int>>;
	struct Man
	{
		struct Reach
		{
			int Ring = 0;
			float Cost = 0.f;
			Steps_ Way;
		};
		std::vector<Reach> Rings;
		int Door = -1, Alone = -1;
		Steps_ FromDoor, FromAlone;
		// (settled)
		int Ring = -1, Seat = -1;
		Steps_ FromRing;
	};
	Steps_ Trail(const Ship::Field& Down, int From)
	{
		Steps_ Out;
		for (int N = From; N >= 0; N = Down.Next[static_cast<size_t>(N)]) Out.push_back({ N, Down.By[static_cast<size_t>(N)] });
		return Out;
	}

	/** Whether the men who walk about on her (Plan::Beats) come by so near: nobody sits in their way. */
	bool WalkedBy(const ShipCrew::Plan& Her, const Place& P, double Near)
	{
		for (const auto& Way : Her.Beats)
		{
			for (size_t K = 1; K < Way.size(); ++K)
			{
				const Place &A = Way[K - 1], &B = Way[K];
				const double X = B.X - A.X, Y = B.Y - A.Y, Long = X * X + Y * Y;
				const double W = Long > 0.0 ? std::clamp(((P.X - A.X) * X + (P.Y - A.Y) * Y) / Long, 0.0, 1.0) : 0.0;
				if (std::fabs(A.Z + (B.Z - A.Z) * W - P.Z) < 1.5 && std::hypot(A.X + X * W - P.X, A.Y + Y * W - P.Y) < Near) return true;
			}
		}
		return false;
	}

	std::vector<Ring> RingsOf(const Ship& S)
	{
		std::vector<Ring> Out;
		std::vector<Place> Taken;
		auto Away = [&S, &Taken](const Place& P, double FromPosts, double FromOthers)
		{
			for (const ShipCrew::Post& Q : S.Her.Posts)
			{
				if (std::fabs(Q.At.Z - P.Z) < 1.5 && std::hypot(Q.At.X - P.X, Q.At.Y - P.Y) < FromPosts) return false;
			}
			for (const Door& E : S.Doors)
			{
				if (E.Node >= 0 && std::fabs(E.At.Z - P.Z) < 1.5 && std::hypot(E.At.X - P.X, E.At.Y - P.Y) < 1.9) return false;
			}
			for (const Place& Q : Taken)
			{
				if (std::fabs(Q.Z - P.Z) < 1.5 && std::hypot(Q.X - P.X, Q.Y - P.Y) < FromOthers) return false;
			}
			return true;
		};
		// (at the rails first: there are fewer places for it)
		const size_t Wanted = S.Her.Posts.size();
		std::vector<std::pair<double, std::pair<int, size_t>>> Rails;
		for (int Side = 0; Side < 2; ++Side)
		{
			for (size_t K = 0; K < S.Her.Rails[Side].size(); ++K)
			{
				if (S.Her.Rails[Side][K].Row == 0 && S.Her.Rails[Side][K].bWire) Rails.push_back({ Own(static_cast<uint32_t>(K) * 3u + static_cast<uint32_t>(Side), 91u), { Side, K } });
			}
		}
		std::sort(Rails.begin(), Rails.end());
		for (const auto& Each : Rails)
		{
			if (Out.size() * 2 > Wanted / 3 + 2) break;
			const int Side = Each.second.first;
			const ShipCrew::RailPlace& R = S.Her.Rails[Side][Each.second.second];
			const int N = S.NodeAt(S.All.At(R.At.X, R.At.Y), static_cast<float>(R.At.Z), 0.4f);
			if (N < 0 || S.Flight(N) || !Away(R.At, 1.8, 6.0) || WalkedBy(S.Her, R.At, 0.62)) continue;
			Ring G;
			G.bRail = true;
			const int Many = 1 + static_cast<int>(Own(static_cast<uint32_t>(Each.second.second), 92u) * 2.6);
			for (const ShipCrew::RailPlace& Next : S.Her.Rails[Side])
			{
				const double Off = std::fabs(Next.At.X - R.At.X);
				if (static_cast<int>(G.Seats.size()) >= Many) break;
				if (Next.Row != 0 || !Next.bWire || Off > 1.5 || std::fabs(Next.At.Z - R.At.Z) > 0.3 || (!G.Seats.empty() && std::hypot(Next.At.X - G.Seats.back().At.X, Next.At.Y - G.Seats.back().At.Y) < 0.62) || !Away(Next.At, 1.4, 0.0) || WalkedBy(S.Her, Next.At, 0.62)) continue;
				Berth B;
				B.How = Berth::Is::Rail;
				B.At = Next.At;
				B.Facing = Side == 0 ? -1.5708 : 1.5708;
				B.Node = S.NodeAt(S.All.At(Next.At.X, Next.At.Y), static_cast<float>(Next.At.Z), 0.4f);
				if (B.Node < 0) continue;
				G.Seats.push_back(B);
			}
			if (G.Seats.empty()) continue;
			for (const Berth& B : G.Seats) Taken.push_back(B.At);
			Out.push_back(G);
		}
		std::vector<std::pair<double, int>> Middles;
		for (size_t N = 0; N < S.Z.size(); ++N)
		{
			const int C = S.Col[N];
			if (C % S.All.Nx % 3 != 0 || C / S.All.Nx % 3 != 0 || S.Shy[N] != 0 || S.Flight(static_cast<int>(N)) || std::fabs(S.Of(static_cast<int>(N)).X) > 0.43 * S.Her.Long) continue;
			Middles.push_back({ Own(static_cast<uint32_t>(N), 93u), static_cast<int>(N) });
		}
		std::sort(Middles.begin(), Middles.end());
		size_t Rings = 0;
		for (const auto& Each : Middles)
		{
			if (Rings > Wanted / 2 + 4) break;
			const int N = Each.second;
			const Place Mid = S.Of(N);
			if (!S.Open(N, 1.15) || !Away(Mid, 2.4, 3.6) || WalkedBy(S.Her, Mid, 1.6)) continue;
			const uint32_t Seed = static_cast<uint32_t>(N);
			const int Many = 3 + static_cast<int>(Own(Seed, 94u) * 2.4);
			const bool bSit = Own(Seed, 95u) < 0.55;
			const double Turn = Own(Seed, 96u) * 6.2831853, Wide = bSit ? 0.78 : 0.62;
			Ring G;
			for (int K = 0; K < Many; ++K)
			{
				const double A = Turn + 6.2831853 * (K + 0.35 * (Own(Seed, 97u + static_cast<uint32_t>(K)) - 0.5)) / (Many + 0.5);
				Berth B;
				B.At = { Mid.X + Wide * std::cos(A), Mid.Y + Wide * std::sin(A), Mid.Z };
				B.Node = S.NodeAt(S.All.At(B.At.X, B.At.Y), S.Z[static_cast<size_t>(N)], 0.16f);
				if (B.Node < 0 || !S.Open(B.Node, 0.42) || S.All.Firm(S.Col[static_cast<size_t>(B.Node)], S.Z[static_cast<size_t>(B.Node)]) < 6.f) continue;
				B.At.Z = static_cast<double>(S.Z[static_cast<size_t>(B.Node)]);
				B.Facing = std::atan2(Mid.Y - B.At.Y, Mid.X - B.At.X);
				B.How = bSit && !(K == 0 && Many > 3) ? Berth::Is::Sit : Berth::Is::Stand;
				G.Seats.push_back(B);
			}
			if (G.Seats.size() < 3) continue;
			Taken.push_back(Mid);
			Out.push_back(G);
			++Rings;
		}
		return Out;
	}

	/** Who comes from where: every ring is filled with men whose posts are some way off, or stays empty. */
	void Settle(const Ship& S, std::vector<Ring>& Rings, std::vector<Man>& Men)
	{
		std::vector<std::pair<double, size_t>> Order;
		for (size_t R = 0; R < Rings.size(); ++R) Order.push_back({ Own(static_cast<uint32_t>(R), 98u) + (Rings[R].bRail ? 0.0 : 0.3), R });
		std::sort(Order.begin(), Order.end());
		for (const auto& Each : Order)
		{
			Ring& G = Rings[Each.second];
			std::vector<std::pair<double, std::pair<size_t, const Man::Reach*>>> Fit;
			for (size_t K = 0; K < Men.size(); ++K)
			{
				if (Men[K].Ring >= 0) continue;
				for (const Man::Reach& To : Men[K].Rings)
				{
					if (To.Ring == static_cast<int>(Each.second)) Fit.push_back({ std::fabs(static_cast<double>(To.Cost) - 16.0 - 34.0 * Own(static_cast<uint32_t>(K), 99u + static_cast<uint32_t>(Each.second))), { K, &To } });
				}
			}
			std::sort(Fit.begin(), Fit.end(), [](const auto& A, const auto& B) { return A.first < B.first; });
			if (Fit.size() < (G.bRail ? 1u : 2u)) continue;
			for (size_t Q = 0; Q < std::min(Fit.size(), G.Seats.size()); ++Q)
			{
				Man& M = Men[Fit[Q].second.first];
				M.Ring = static_cast<int>(Each.second);
				M.Seat = static_cast<int>(Q);
				M.FromRing = Fit[Q].second.second->Way;
				G.Seats[Q].bTaken = true;
			}
		}
		// (a place by oneself: not on another's)
		std::vector<Place> Taken;
		for (const Ring& G : Rings)
		{
			for (const Berth& B : G.Seats)
			{
				if (B.bTaken) Taken.push_back(B.At);
			}
		}
		for (Man& M : Men)
		{
			if (M.Ring >= 0 || M.Alone < 0)
			{
				M.Alone = -1;
				continue;
			}
			const Place P = S.Of(M.Alone);
			for (const Place& Q : Taken)
			{
				if (std::fabs(Q.Z - P.Z) < 1.5 && std::hypot(Q.X - P.X, Q.Y - P.Y) < 1.0) M.Alone = -1;
			}
			if (M.Alone >= 0) Taken.push_back(P);
		}
	}

	/** One stretch of a man's way: where it ends and how he comes there. */
	struct Stretch
	{
		enum Is { Foot = 0, Rungs = 1, Stairs = 2, Over = 3, Hands = 4 };
		Place To;
		int How = Foot;
		int Ladder = -1; // of those written: whose rungs
		int Edge = 0;    // (Over) hundredths of it to the wall in between, or to the ledge's edge; 0 not known
	};
	/** A ladder as it is written: where a man climbs it, which way he has his back, whether the game has to draw it. */
	struct Written
	{
		Place At;        // on the rungs' own line, at its foot
		double OutX = 0.0, OutY = 0.0, Top = 0.0;
		bool bDraw = false;
	};

	/** From node to node to corners he runs between. */
	std::vector<Stretch> Corners(const Ship& S, const Steps_& Way, const Place& Post, std::map<int, int>& Known, std::vector<Written>& Ladders)
	{
		std::vector<Stretch> Out;
		size_t K = 0;
		while (K < Way.size())
		{
			// (on foot as far as that goes, by as few corners as the floor allows)
			size_t End = K;
			while (End + 1 < Way.size() && Way[End].second < 0) ++End;
			while (K < End)
			{
				size_t To = std::min(End, K + 60);
				while (To > K + 1 && !S.Sees(Way[K].first, Way[To].first, true) && !((S.Shy[static_cast<size_t>(Way[K].first)] == 2 || S.Thin[static_cast<size_t>(Way[K].first)]) && S.Sees(Way[K].first, Way[To].first, false))) --To;
				K = To;
				Out.push_back({ S.Of(Way[K].first), Stretch::Foot, -1 });
			}
			if (K + 1 >= Way.size() || Way[K].second < 0) break;
			const int By = Way[K].second;
			const Link& L = S.Ways[static_cast<size_t>(By)];
			const Place A = S.Of(Way[K].first), B = S.Of(Way[K + 1].first);
			const bool bUp = B.Z > A.Z;
			const Place &Low = bUp ? A : B, &High = bUp ? B : A;
			if (L.bStairs)
			{
				const Rungs& R = S.Found[static_cast<size_t>(L.Ladder)];
				// (the line of her treads, on to the floor at either end of it)
				const double Runs = 1.0 / (R.Top.Z - R.Foot.Z), Fx = (R.Top.X - R.Foot.X) * Runs, Fy = (R.Top.Y - R.Foot.Y) * Runs;
				const Place Foot { R.Foot.X - Fx * (R.Foot.Z - Low.Z), R.Foot.Y - Fy * (R.Foot.Z - Low.Z), Low.Z };
				const Place Top { R.Top.X + Fx * (High.Z - R.Top.Z), R.Top.Y + Fy * (High.Z - R.Top.Z), High.Z };
				Out.push_back({ bUp ? Foot : Top, Stretch::Foot, -1 });
				Out.push_back({ bUp ? Top : Foot, Stretch::Stairs, -1 });
				Out.push_back({ B, Stretch::Foot, -1 });
			}
			else if (L.Ladder >= 0 || L.Thought >= 0)
			{
				auto Row = Known.find(By);
				if (Row == Known.end())
				{
					Written W;
					if (L.Ladder >= 0)
					{
						const Rungs& R = S.Found[static_cast<size_t>(L.Ladder)];
						W.At = { R.Foot.X, R.Foot.Y, Low.Z };
						W.OutX = -R.Y;
						W.OutY = R.X;
						if ((Low.X - R.Foot.X) * W.OutX + (Low.Y - R.Foot.Y) * W.OutY < 0.0)
						{
							W.OutX = -W.OutX;
							W.OutY = -W.OutY;
						}
						W.Top = R.Top.Z;
					}
					else
					{
						// (the wall it is fixed to: the first column that way which is filled)
						const double Off = std::max(std::fabs(High.X - Low.X), std::fabs(High.Y - Low.Y));
						W.OutX = std::round((Low.X - High.X) / Off);
						W.OutY = std::round((Low.Y - High.Y) / Off);
						const int C = S.All.At(Low.X, Low.Y), Side = static_cast<int>(-W.OutX) - static_cast<int>(W.OutY) * S.All.Nx;
						const float Rise = static_cast<float>(High.Z - Low.Z) - 0.3f;
						const bool bNext = S.All.Filled(C + Side, static_cast<float>(Low.Z) + 0.3f, static_cast<float>(High.Z)) >= 0.35f * Rise;
						const double Wall = bNext ? 0.5 * D : 1.5 * D;
						W.At = { Low.X - W.OutX * (Wall - 0.07), Low.Y - W.OutY * (Wall - 0.07), Low.Z };
						W.Top = static_cast<double>(L.Over);
						W.bDraw = true;
					}
					Row = Known.emplace(By, static_cast<int>(Ladders.size())).first;
					Ladders.push_back(W);
				}
				const Written& W = Ladders[static_cast<size_t>(Row->second)];
				constexpr double Body = 0.27;
				const double Up = std::max(High.Z, static_cast<double>(L.Over));
				const Place Foot { W.At.X + W.OutX * Body, W.At.Y + W.OutY * Body, Low.Z }, Top { Foot.X, Foot.Y, Up };
				if (bUp)
				{
					Out.push_back({ Foot, Stretch::Foot, -1 });
					Out.push_back({ Top, Stretch::Rungs, Row->second });
					if (Up > High.Z + 0.15)
					{
						Out.push_back({ { B.X, B.Y, Up }, Stretch::Over, -1 });
						Out.push_back({ B, Stretch::Hands, -1 });
					}
					else Out.push_back({ B, Stretch::Over, -1 });
				}
				else
				{
					if (Up > High.Z + 0.15) Out.push_back({ { A.X, A.Y, Up }, Stretch::Hands, -1 });
					Out.push_back({ Top, Stretch::Over, -1 });
					Out.push_back({ Foot, Stretch::Rungs, Row->second });
				}
			}
			else
			{
				const double Up = static_cast<double>(L.Over);
				const bool bClimbs = Up > A.Z + 0.35, bDown = Up > B.Z + 0.35;
				const int Edge = bClimbs ? S.EdgeOn(A, B, Up, bDown) : 0;
				if (bClimbs) Out.push_back({ { A.X, A.Y, Up }, Stretch::Hands, -1 });
				if (bDown)
				{
					Out.push_back({ { B.X, B.Y, Up }, Stretch::Over, -1, Edge });
					Out.push_back({ B, Stretch::Hands, -1 });
				}
				else Out.push_back({ B, Stretch::Over, -1, Edge });
			}
			++K;
		}
		const Place Last = S.Of(Way.back().first);
		Out.push_back({ Post, std::fabs(Last.Z - Post.Z) > 0.34 ? Stretch::Over : Stretch::Foot, -1 });
		return Out;
	}

	int Cm(double V) { return static_cast<int>(std::lround(V * 100.0)); }

	bool Write(const Ship& S, uint32_t NearPoints, const std::vector<Ring>& Rings, const std::vector<Man>& Men, const std::string& Into)
	{
		std::map<int, int> Known;
		std::vector<Written> Ladders;
		std::string Ways, Doors;
		std::vector<double> Takes;
		std::map<int, int> DoorAs;
		int From[4] = {}, Watch = 0, Over = 0;
		auto Row = [&](size_t K, const char* Kind, const Place& At, double Facing, int Ring, int DoorIs, const Steps_& Way)
		{
			std::vector<Stretch> All = Corners(S, Way, S.Her.Posts[K].At, Known, Ladders);
			// (out through the middle of the door before he turns)
			if (DoorIs >= 0) All.insert(All.begin(), { S.Of(Way.front().first), Stretch::Foot, -1 });
			char Line[160];
			std::snprintf(Line, sizeof(Line), "%s\n{\"post\":%zu,\"from\":\"%s\",\"%s\":%d,\"at\":[%d,%d,%d],\"yaw\":%d,\"way\":[", Ways.empty() ? "" : ",", K, Kind, DoorIs >= 0 ? "door" : "ring", DoorIs >= 0 ? DoorIs : Ring, Cm(At.X), Cm(At.Y), Cm(At.Z), static_cast<int>(std::lround(Facing * 57.29578)));
			Ways += Line;
			Place Was = At;
			double Seconds = 0.0;
			bool bFirst = true;
			for (const Stretch& Each : All)
			{
				std::snprintf(Line, sizeof(Line), "%s%d,%d,%d,%d", bFirst ? "" : ",", Cm(Each.To.X), Cm(Each.To.Y), Cm(Each.To.Z), Each.How + 10 * (Each.How == Stretch::Over ? Each.Edge : Each.Ladder + 1));
				Ways += Line;
				bFirst = false;
				const double Long = std::sqrt(std::pow(Each.To.X - Was.X, 2) + std::pow(Each.To.Y - Was.Y, 2) + std::pow(Each.To.Z - Was.Z, 2));
				Seconds += Long / (Each.How == Stretch::Foot ? 3.1 : Each.How == Stretch::Stairs ? 1.8 : 1.2);
				Over += Each.How == Stretch::Hands ? 1 : 0;
				Was = Each.To;
			}
			Ways += "]}";
			Takes.push_back(Seconds);
		};
		for (size_t K = 0; K < Men.size(); ++K)
		{
			const Man& M = Men[K];
			if (M.Ring < 0 && M.Alone < 0 && M.Door < 0) ++Watch;
			if (M.Ring >= 0)
			{
				const Berth& B = Rings[static_cast<size_t>(M.Ring)].Seats[static_cast<size_t>(M.Seat)];
				Row(K, B.How == Berth::Is::Rail ? "rail" : B.How == Berth::Is::Sit ? "sit" : "stand", B.At, B.Facing, M.Ring, -1, M.FromRing);
				++From[B.How == Berth::Is::Rail ? 1 : 0];
			}
			if (M.Alone >= 0)
			{
				const Place P = S.Of(M.Alone);
				const bool bSit = Own(static_cast<uint32_t>(K), 101u) < 0.5;
				Row(K, bSit ? "sit" : "stand", P, (P.Y < 0.0 ? -1.5708 : 1.5708) + 1.6 * (Own(static_cast<uint32_t>(K), 102u) - 0.5), static_cast<int>(Rings.size() + K), -1, M.FromAlone);
				++From[2];
			}
			if (M.Door >= 0)
			{
				const Door& E = S.Doors[static_cast<size_t>(M.Door)];
				const auto As = DoorAs.emplace(M.Door, static_cast<int>(DoorAs.size()));
				if (As.second)
				{
					const double Sill = static_cast<double>(S.Z[static_cast<size_t>(E.Node)]);
					char Line[180];
					std::snprintf(Line, sizeof(Line), "%s{\"at\":[%d,%d,%d],\"out\":[%.3f,%.3f],\"open\":%d,\"leaf\":[%d,%d,%d,%d]}", Doors.empty() ? "" : ",", Cm(E.At.X), Cm(E.At.Y), Cm(Sill), E.OutX, E.OutY, E.bOpen ? 1 : 0, Cm(E.Wide), Cm(E.High), Cm(E.At.Z - Sill), Cm(E.Proud));
					Doors += Line;
				}
				const Place In { E.At.X - E.OutX * 0.45, E.At.Y - E.OutY * 0.45, static_cast<double>(S.Z[static_cast<size_t>(E.Node)]) };
				Steps_ Way = M.FromDoor;
				Row(K, "door", In, std::atan2(E.OutY, E.OutX), -1, As.first->second, Way);
				++From[3];
			}
		}
		std::string Out = "{\"name\":\"" + S.Name + "\",\"about\":\"Where her men are before the gong and their ways to their posts, centimetres: Tools/ship_crew/ways.cpp, Battle/ShipCrewStations.h. leaf: a door's width, height, its foot over the deck, how far it stands out. way: x, y, z and how he comes there (0 on foot, 1 by rungs, with ten times the number of the ladder from 1, 2 by stairs, 3 over something, with ten times the hundredths of that step to the wall in between or to the ledge's edge, 4 up or down it by his hands).\",\"near_points\":"
			+ std::to_string(NearPoints) + ",\"men\":" + std::to_string(Men.size()) + ",\n\"doors\":[" + Doors + "],\n\"ladders\":[";
		int Drawn = 0;
		for (size_t K = 0; K < Ladders.size(); ++K)
		{
			const Written& W = Ladders[K];
			char Line[160];
			std::snprintf(Line, sizeof(Line), "%s{\"at\":[%d,%d,%d],\"out\":[%.3f,%.3f],\"top\":%d,\"draw\":%d}", K == 0 ? "" : ",", Cm(W.At.X), Cm(W.At.Y), Cm(W.At.Z), W.OutX, W.OutY, Cm(W.Top), W.bDraw ? 1 : 0);
			Out += Line;
			Drawn += W.bDraw ? 1 : 0;
		}
		Out += "],\n\"ways\":[" + Ways + "]}\n";
		std::sort(Takes.begin(), Takes.end());
		std::printf("%-16s %3zu men: %3d in rings, %2d at rails, %3d alone, %3d by %zu of %zu doors, %3d always on watch; %zu ladders (%d to draw), %d vaults; %.0f s for half of them, %.0f s the longest; %zu KB\n", S.Name.c_str(), Men.size(), From[0], From[1], From[2], From[3], DoorAs.size(), S.Doors.size(), Watch, Ladders.size(), Drawn, Over / 2,
			Takes.empty() ? 0.0 : Takes[Takes.size() / 2], Takes.empty() ? 0.0 : Takes.back(), Out.size() / 1024);
		std::filesystem::create_directories(Into);
		std::ofstream File(Into + "/" + S.Name + ".json", std::ios::binary);
		File << Out;
		return static_cast<bool>(File);
	}

	bool One(const std::string& From, const std::string& Crews, const std::string& Into, const std::string& Name)
	{
		ShipFineCore::Mesh Near, Mid;
		LandJson::Json Told, CrewFile;
		std::string Error;
		const std::string Json = Text(Crews + "/" + Name + ".json");
		Ship S;
		S.Name = Name;
		if (!Mesh(From + "/" + Name + ".near.shp", Near) || !Mesh(From + "/" + Name + ".mid.shp", Mid) || !LandJson::Parse(Text(From + "/" + Name + ".json"), Told, Error)
			|| !ShipCrew::ReadPlan(Json, ShipDecks::Of(Mid.At.data(), Mid.At.size() / 3, Mid.Index.data(), Mid.Index.size()), S.Her, Error))
		{
			std::printf("%s: cannot be read %s\n", Name.c_str(), Error.c_str());
			return false;
		}
		ShipGunMounts::File Mounts;
		if (!ShipGunMounts::Read(Text(From + "/../Mounts/" + Name + ".json"), Mounts) || Mounts.Near != Near.Points)
		{
			std::printf("%s: no measure of her gun mounts, or of another model\n", Name.c_str());
			return false;
		}
		int Leaf = -1, Dark = -1;
		for (size_t K = 0; K < Told["paint_names"].Items.size(); ++K)
		{
			if (Told["paint_names"].Items[K].Str() == "door") Leaf = static_cast<int>(K);
			if (Told["paint_names"].Items[K].Str() == "black") Dark = static_cast<int>(K);
		}
		std::vector<std::pair<uint32_t, uint32_t>> Figures;
		for (const ShipCrew::Post& P : S.Her.Posts) Figures.emplace_back(P.FirstPoint, P.Points);
		std::sort(Figures.begin(), Figures.end());
		ShipFineCore::LeaveOut(Near, Figures);
		std::vector<uint8_t> OfGun(Near.Points, 0); // (2: the round plate at the bottom of what turns, which is the floor of many a tub)
		for (const ShipGunMounts::Mount& Of : Mounts.Mounts)
		{
			float Least = 1.0e9f;
			for (const std::pair<uint32_t, uint32_t>& Each : Of.Turns)
			{
				for (uint32_t I = Each.first; I < Each.first + Each.second; ++I) Least = std::min(Least, Near.At[I * 3 + 2]);
			}
			for (const ShipGunMounts::Runs* R : { &Of.Turns, &Of.Lifts })
			{
				for (const std::pair<uint32_t, uint32_t>& Each : *R)
				{
					for (uint32_t I = Each.first; I < Each.first + Each.second; ++I) OfGun[I] = Near.At[I * 3 + 2] < Least + 0.25f ? 2 : 1;
				}
			}
		}
		auto Corner = [&Near](uint32_t I) { return Place { -static_cast<double>(Near.At[I * 3]), -static_cast<double>(Near.At[I * 3 + 1]), static_cast<double>(Near.At[I * 3 + 2]) }; };
		S.All.Lay(-static_cast<double>(Near.Most[0]), -static_cast<double>(Near.Least[0]), -static_cast<double>(Near.Most[1]), -static_cast<double>(Near.Least[1]));
		S.Fixed.Lay(-static_cast<double>(Near.Most[0]), -static_cast<double>(Near.Least[0]), -static_cast<double>(Near.Most[1]), -static_cast<double>(Near.Least[1]));
		S.Turns.Lay(-static_cast<double>(Near.Most[0]), -static_cast<double>(Near.Least[0]), -static_cast<double>(Near.Most[1]), -static_cast<double>(Near.Least[1]));
		for (size_t K = 0; K + 2 < Near.Index.size(); K += 3)
		{
			const Place A = Corner(Near.Index[K]), B = Corner(Near.Index[K + 1]), C = Corner(Near.Index[K + 2]);
			if (std::max({ A.Z, B.Z, C.Z }) < 0.3) continue;
			S.All.Add(A, B, C);
			if (!OfGun[Near.Index[K]])
			{
				S.Fixed.Add(A, B, C);
				S.Plates.push_back({ A, B, C });
			}
			const bool bPlate = OfGun[Near.Index[K]] == 2 && OfGun[Near.Index[K + 1]] == 2 && OfGun[Near.Index[K + 2]] == 2;
			if ((OfGun[Near.Index[K]] && !bPlate) || !OnHull(Near, K)) S.Turns.Add(A, B, C);
		}
		for (const LandJson::Json& Each : Told["sockets"].Items)
		{
			if (Each["name"].Str().rfind("torpedo.tubes.", 0) != 0) continue;
			Ship::Tube T;
			T.At = { Each["at"].At(0).Num(), Each["at"].At(1).Num(), Each["at"].At(2).Num() };
			const double X = Each["facing"].At(0).Num(), Y = Each["facing"].At(1).Num(), Long = std::max(1.0e-6, std::hypot(X, Y));
			T.X = X / Long;
			T.Y = Y / Long;
			S.Tubes.push_back(T);
		}
		S.All.Settle();
		S.Fixed.Settle();
		S.Turns.Settle();
		S.LayFloor();
		const std::vector<Piece> Pieces = PiecesOf(Near);
		FindLadders(Pieces, S.Found);
		FindDoors(Pieces, Leaf, Dark, S.Doors);
		S.LayOver();
		S.LayLadders();
		S.Used.assign(S.Ways.size(), 0);

		// Her doors that open on a floor of hers.
		for (Door& E : S.Doors)
		{
			// (which way a leaf opens its box does not say: the way there is floor)
			for (int Way = 0; Way < (E.bOpen ? 1 : 2) && E.Node < 0; ++Way)
			{
				if (Way == 1)
				{
					E.OutX = -E.OutX;
					E.OutY = -E.OutY;
				}
				for (double Off = 0.35; Off < 1.15 && E.Node < 0; Off += 0.1) E.Node = S.NodeAt(S.All.At(E.At.X + E.OutX * Off, E.At.Y + E.OutY * Off), static_cast<float>(E.At.Z) - 0.15f, 0.55f);
			}
		}
		// Where men are at their posts, the others run round them.
		auto Round = [&S](const Place& At, double Reach, uint8_t As)
		{
			const int G = static_cast<int>(Reach / D) + 1;
			for (int Di = -G; Di <= G; ++Di)
			{
				for (int Dj = -G; Dj <= G; ++Dj)
				{
					if (std::hypot(Di * D, Dj * D) > Reach) continue;
					const int N = S.NodeAt(S.All.At(At.X + Di * D, At.Y + Dj * D), static_cast<float>(At.Z), 0.6f);
					if (N >= 0) S.Shy[static_cast<size_t>(N)] = As;
				}
			}
		};
		for (const ShipCrew::Post& P : S.Her.Posts) Round(P.At, 0.4, 2);

		std::vector<std::vector<std::pair<int, float>>> Goals(S.Her.Posts.size());
		for (size_t K = 0; K < S.Her.Posts.size(); ++K) LastSteps(S, S.Her.Posts[K], Goals[K]);
		const std::vector<uint8_t> Main = MainDeck(S);

		// First which ladders she lacks: each man's shortest way from a door or from her main deck, a ladder that another needs as
		// well being as good as her own.
		Ship::Field Down;
		for (size_t K = 0; K < S.Her.Posts.size(); ++K)
		{
			if (Goals[K].empty()) continue;
			S.Spread(Goals[K], static_cast<uint32_t>(K) * 977u, Down);
			int Best = -1;
			float Least = 1.0e8f;
			auto Try = [&](int N, float More)
			{
				if (N < 0 || Down.Cost[static_cast<size_t>(N)] + More >= Least) return;
				Least = Down.Cost[static_cast<size_t>(N)] + More;
				Best = N;
			};
			for (const Door& E : S.Doors) Try(E.Node, 0.f);
			for (size_t N = 0; N < Main.size(); ++N)
			{
				if (Main[N]) Try(static_cast<int>(N), 12.f);
			}
			for (int N = Best; N >= 0; N = Down.Next[static_cast<size_t>(N)])
			{
				const int By = Down.By[static_cast<size_t>(N)];
				if (By >= 0 && S.Ways[static_cast<size_t>(By)].Thought >= 0) S.Used[static_cast<size_t>(By)] = 1;
			}
		}

		// Where men sit, stand and lean, and what it costs each to come from there.
		std::vector<Ring> Rings = RingsOf(S);
		std::vector<Man> Men(S.Her.Posts.size());
		std::vector<uint8_t> Walked(S.Z.size(), 0);
		for (size_t N = 0; N < S.Z.size(); ++N) Walked[N] = WalkedBy(S.Her, S.Of(static_cast<int>(N)), 0.62) ? 1 : 0;
		for (size_t K = 0; K < S.Her.Posts.size(); ++K)
		{
			if (Goals[K].empty()) continue;
			const uint32_t Seed = static_cast<uint32_t>(K) * 977u;
			S.Spread(Goals[K], Seed, Down);
			Man& M = Men[K];
			for (size_t R = 0; R < Rings.size(); ++R)
			{
				const int N = Rings[R].Seats.front().Node;
				const float Cost = Down.Cost[static_cast<size_t>(N)];
				if (Cost < 9.f || Cost > 78.f) continue;
				M.Rings.push_back({ static_cast<int>(R), Cost, Trail(Down, N) });
			}
			// (one of the nearest doors, not always the same)
			int Best = -1;
			float Least = 1.0e8f;
			for (size_t E = 0; E < S.Doors.size(); ++E)
			{
				if (S.Doors[E].Node < 0) continue;
				const float Cost = Down.Cost[static_cast<size_t>(S.Doors[E].Node)];
				const float Weighs = Cost * static_cast<float>(0.7 + 0.9 * Own(Seed, 7u + static_cast<uint32_t>(E)));
				if (Cost < 5.f || Cost > 110.f || Weighs >= Least) continue;
				Least = Weighs;
				Best = static_cast<int>(E);
			}
			if (Best >= 0)
			{
				M.Door = Best;
				M.FromDoor = Trail(Down, S.Doors[static_cast<size_t>(Best)].Node);
			}
			// (and a place by himself not far off, for one who finds none among the others: with room about him, or in a gallery
			// what there is)
			for (int Pass = 0; Pass < 2 && M.Alone < 0; ++Pass)
			{
				int Seen = 0;
				for (size_t N = 0; N < S.Z.size(); ++N)
				{
					const float Cost = Down.Cost[N];
					if (Cost < (Pass == 0 ? 3.f : 2.f) || Cost > 18.f || Walked[N] != 0 || S.Shy[N] > Pass || !S.Open(static_cast<int>(N), Pass == 0 ? 0.45 : 0.2) || S.All.Firm(S.Col[N], S.Z[N]) < 6.f) continue;
					++Seen;
					if (Own(Seed + 5u, static_cast<uint32_t>(Seen)) * Seen < 1.0) M.Alone = static_cast<int>(N);
				}
			}
			if (M.Alone >= 0) M.FromAlone = Trail(Down, M.Alone);
		}
		Settle(S, Rings, Men);
		return Write(S, Near.Points, Rings, Men, Into);
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::printf("ways FOLDER-OF-Fine FOLDER-OF-Crew FOLDER-OF-Stations [NAME ...]\n");
		return 2;
	}
	std::vector<std::string> Names(Argv + 4, Argv + Argc);
	if (Names.empty())
	{
		for (const auto& E : std::filesystem::directory_iterator(Argv[2])) Names.push_back(E.path().stem().string());
		std::sort(Names.begin(), Names.end());
	}
	bool bGood = true;
	for (const std::string& N : Names) bGood = One(Argv[1], Argv[2], Argv[3], N) && bGood;
	return bGood ? 0 : 1;
}
