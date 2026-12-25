// The streets of a town under an air raid (AIR-SCENE.md item 172). The painter of the ground (Battle/AirLand) used to draw a
// town as patterns that run on for ever: parallel rows of the same house for a kilometre, squares of the same courtyard as far
// as the quarter reached. From a bomber it was corduroy, not a city. A real town is a net of streets that was cut finer and
// finer as it grew, and the blocks between them are what one sees from the air: long ones and short ones, a school in one, a
// square with its church in another, a yard full of sheds in the next.
//
// So this lays the net itself, once, before a point is painted. The town is parted into quarters (the painter's own cells,
// some 600 m across, whose edges are its through streets), and every quarter is cut in two by a street, and each half again,
// until what is left is as large as a block of its kind is: narrow and long where there are rows of houses, deep in the
// newer town, small in the old one, wide where there are works. Every cut lies a little off the middle and a little askew.
// A point then finds its block by asking each cut on which side it lies, five or six questions, and measures how far it is
// from that block's streets.
//
// Plain C++, header only (AirLand.cpp is built by name in many tests' lines). Metres east and north of the aim by the compass.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

namespace AirTownPlan
{
	/** What stands on a block. */
	enum class Use : uint8_t
	{
		Old,     // the old town's narrow houses round small yards
		Dense,   // tall houses wall to wall round the block, wings and sheds in its yard
		Terrace, // rows of small houses, a strip of garden behind each
		Villa,   // houses standing free in gardens
		Works,   // halls, yards, chimneys
		Allot,   // allotments
		Green,   // a small park
		Square,  // a square: setts, trees round it, often a church on it
		School,  // a school, a hospital or a barracks: long bars round a pale yard
		Sports,  // a sports ground with its track
		Empty,   // not built on yet
		Out      // the country: the town ends before it
	};

	/** How a kind of block is cut out of the town: how long and how deep one may be, how far askew a cut may lie (radians), and
	 * half the width of its through streets and its side streets (metres). */
	struct Cutting
	{
		double Long = 160.0, Deep = 100.0, Askew = 0.08, Main = 7.0, Side = 5.0;
	};
	inline Cutting CuttingOf(Use What)
	{
		switch (What)
		{
		case Use::Old: return { 92.0, 58.0, 0.5, 4.6, 2.7 };
		case Use::Dense: return { 165.0, 100.0, 0.16, 8.0, 5.6 };
		case Use::Terrace: return { 215.0, 78.0, 0.12, 6.5, 4.6 };
		case Use::Villa: return { 210.0, 112.0, 0.24, 6.5, 4.4 };
		case Use::Works: return { 330.0, 190.0, 0.08, 7.0, 5.0 };
		case Use::Allot: return { 260.0, 150.0, 0.2, 4.0, 2.2 };
		default: return { 200.0, 130.0, 0.2, 6.0, 4.4 };
		}
	}

	/** A side of a block: a point P lies NE * E + NN * N - C metres in from the middle of its street, which is Half wide each way. */
	struct Side
	{
		double NE = 1.0, NN = 0.0, C = 0.0;
		float Half = 5.0f;
	};

	struct Block
	{
		int First = 0, Sides = 0;           // on Net::AllSides, the widest street's first
		double E = 0.0, N = 0.0;            // its middle
		double AlongE = 1.0, AlongN = 0.0;  // its long way
		double Long = 0.0, Deep = 0.0;      // how long and how deep it is, metres, streets and all
		double Room = 0.0;                  // the middle's way to the nearest street's edge
		Use What = Use::Dense;
		uint64_t H = 0;
	};

	inline uint64_t Mix(uint64_t X)
	{
		X ^= X >> 30;
		X *= 0xbf58476d1ce4e5b9ull;
		X ^= X >> 27;
		X *= 0x94d049bb133111ebull;
		X ^= X >> 31;
		return X;
	}
	/** The Kth throw, 0 to 1, of what the number H stands for. */
	inline double Throw(uint64_t H, int K) { return static_cast<double>(Mix(H + static_cast<uint64_t>(K) * 0x9E3779B97F4A7C15ull) >> 11) * (1.0 / 9007199254740992.0); }

	class Net
	{
	public:
		/** What stands at a place: first for the size of the blocks there (the hash 0), then for the block whose hash it is, so long
		 * and so deep. */
		using Picking = std::function<Use(double E, double N, uint64_t H, double Long, double Deep)>;

		std::vector<Side> AllSides;
		std::vector<Block> Blocks;

		void Begin(int InI0, int InJ0, int InNI, int InNJ)
		{
			I0 = InI0;
			J0 = InJ0;
			NI = InNI;
			NJ = InNJ;
			Roots.assign(static_cast<size_t>(std::max(0, NI)) * static_cast<size_t>(std::max(0, NJ)), Nothing);
			AllSides.clear();
			Blocks.clear();
			Cuts.clear();
		}

		/** A quarter of the town, cell (I, J): the sides of its many-cornered shape (each one's normal points into it), the lie of
		 * its streets (radians from east toward north), its own hash. Cuts it into blocks. */
		void Quarter(int I, int J, const std::vector<Side>& Round, double MiddleE, double MiddleN, double Reach, double Angle, uint64_t H, const Picking& Pick)
		{
			if (I < I0 || J < J0 || I >= I0 + NI || J >= J0 + NJ)
			{
				return;
			}
			Shape Whole;
			// (a square well past the quarter's reach, cut down by each of its sides)
			const double R = Reach;
			const Side Box[4] = { { 1.0, 0.0, MiddleE - R, 0.0f }, { 0.0, 1.0, MiddleN - R, 0.0f }, { -1.0, 0.0, -(MiddleE + R), 0.0f }, { 0.0, -1.0, -(MiddleN + R), 0.0f } };
			Whole.Corners = { { MiddleE - R, MiddleN + R }, { MiddleE - R, MiddleN - R }, { MiddleE + R, MiddleN - R }, { MiddleE + R, MiddleN + R } };
			Whole.Sides.assign(Box, Box + 4);
			for (const Side& S : Round)
			{
				Shape In;
				Part(Whole, S, In);
				Whole = In;
				if (Whole.Corners.size() < 3)
				{
					return;
				}
			}
			Roots[static_cast<size_t>(J - J0) * static_cast<size_t>(NI) + static_cast<size_t>(I - I0)] = Grow(Whole, Angle, 0, Mix(H ^ 0x57ull), Pick);
		}

		/** The block of the quarter (I, J) that holds a place; none where the town has no quarter there. */
		const Block* At(int64_t I, int64_t J, double E, double N) const
		{
			if (I < I0 || J < J0 || I >= I0 + NI || J >= J0 + NJ)
			{
				return nullptr;
			}
			int Here = Roots[static_cast<size_t>(J - J0) * static_cast<size_t>(NI) + static_cast<size_t>(I - I0)];
			if (Here == Nothing)
			{
				return nullptr;
			}
			while (Here >= 0)
			{
				const Cut& C = Cuts[static_cast<size_t>(Here)];
				Here = C.NE * E + C.NN * N >= C.C ? C.Over : C.Under;
			}
			return &Blocks[static_cast<size_t>(~Here)];
		}

	private:
		struct Corner
		{
			double E = 0.0, N = 0.0;
		};
		/** A shape without a dent: side K runs from corner K to the next. */
		struct Shape
		{
			std::vector<Corner> Corners;
			std::vector<Side> Sides;
		};
		struct Cut
		{
			double NE = 1.0, NN = 0.0, C = 0.0;
			int Over = 0, Under = 0; // a cut, or, below nought, the block ~it
		};
		static constexpr int Nothing = 0x7FFFFFFF;

		std::vector<Cut> Cuts;
		std::vector<int> Roots;
		int I0 = 0, J0 = 0, NI = 0, NJ = 0;

		/** What of a shape lies on the side a line's normal points to, the line its new side. */
		static void Part(const Shape& From, const Side& By, Shape& Out)
		{
			const size_t Many = From.Corners.size();
			Out.Corners.clear();
			Out.Sides.clear();
			for (size_t K = 0; K < Many; ++K)
			{
				const Corner& A = From.Corners[K];
				const Corner& B = From.Corners[(K + 1) % Many];
				const double DA = By.NE * A.E + By.NN * A.N - By.C, DB = By.NE * B.E + By.NN * B.N - By.C;
				if (DA >= 0.0)
				{
					Out.Corners.push_back(A);
					Out.Sides.push_back(From.Sides[K]);
				}
				if ((DA >= 0.0) != (DB >= 0.0))
				{
					const double T = DA / (DA - DB);
					Out.Corners.push_back({ A.E + (B.E - A.E) * T, A.N + (B.N - A.N) * T });
					// (leaving: the new side runs from here; coming in: the old one goes on from here)
					Out.Sides.push_back(DA >= 0.0 ? By : From.Sides[K]);
				}
			}
		}

		int Grow(const Shape& Of, double Angle, int Level, uint64_t H, const Picking& Pick)
		{
			const double CA = std::cos(Angle), SA = std::sin(Angle);
			double E = 0.0, N = 0.0, U0 = 1.0e18, U1 = -1.0e18, V0 = 1.0e18, V1 = -1.0e18;
			for (const Corner& C : Of.Corners)
			{
				E += C.E;
				N += C.N;
				const double U = C.E * CA + C.N * SA, V = -C.E * SA + C.N * CA;
				U0 = std::min(U0, U);
				U1 = std::max(U1, U);
				V0 = std::min(V0, V);
				V1 = std::max(V1, V);
			}
			const double Many = static_cast<double>(std::max<size_t>(1, Of.Corners.size()));
			E /= Many;
			N /= Many;
			const Cutting Way = CuttingOf(Pick(E, N, 0, 0.0, 0.0));
			const bool bLongU = U1 - U0 >= V1 - V0;
			const double Long = std::max(U1 - U0, V1 - V0), Deep = std::min(U1 - U0, V1 - V0);
			const double LongMost = Way.Long * (0.75 + 0.5 * Throw(H, 1)), DeepMost = Way.Deep * (0.85 + 0.4 * Throw(H, 2));
			const bool bAcross = Long > LongMost;
			if (Level < 12 && (bAcross || Deep > DeepMost))
			{
				// (the street runs across the long way, or, where the block is short enough and still too deep, along it)
				const bool bCutU = bAcross == bLongU;
				const double Lo = bCutU ? U0 : V0, Hi = bCutU ? U1 : V1;
				const double Turn = Angle + (bCutU ? 0.0 : 1.57079632679489662) + (Throw(H, 3) - 0.5) * Way.Askew;
				Side By;
				By.NE = std::cos(Turn);
				By.NN = std::sin(Turn);
				const double Off = (Throw(H, 4) - 0.5) * 0.26 * (Hi - Lo);
				By.C = By.NE * E + By.NN * N + Off;
				By.Half = static_cast<float>((Level < 2 ? Way.Main : Way.Side) * (0.85 + 0.35 * Throw(H, 5)));
				const Side Back{ -By.NE, -By.NN, -By.C, By.Half };
				Shape Over, Under;
				Part(Of, By, Over);
				Part(Of, Back, Under);
				if (Over.Corners.size() >= 3 && Under.Corners.size() >= 3)
				{
					const int Here = static_cast<int>(Cuts.size());
					Cuts.push_back({ By.NE, By.NN, By.C, 0, 0 });
					// (a half goes on by its own lie, a little off the other's)
					const double Lean = 0.5 * Way.Askew;
					const int A = Grow(Over, Angle + Lean * (Throw(H, 6) - 0.5), Level + 1, Mix(H ^ 0xA5ull), Pick);
					const int B = Grow(Under, Angle + Lean * (Throw(H, 7) - 0.5), Level + 1, Mix(H ^ 0x5Aull), Pick);
					Cuts[static_cast<size_t>(Here)].Over = A;
					Cuts[static_cast<size_t>(Here)].Under = B;
					return Here;
				}
			}
			Block B;
			B.First = static_cast<int>(AllSides.size());
			B.Sides = static_cast<int>(Of.Sides.size());
			AllSides.insert(AllSides.end(), Of.Sides.begin(), Of.Sides.end());
			std::stable_sort(AllSides.begin() + B.First, AllSides.end(), [](const Side& L, const Side& R) { return L.Half > R.Half; });
			B.E = E;
			B.N = N;
			B.AlongE = bLongU ? CA : -SA;
			B.AlongN = bLongU ? SA : CA;
			B.Long = Long;
			B.Deep = Deep;
			B.Room = 1.0e18;
			for (const Side& S : Of.Sides)
			{
				B.Room = std::min(B.Room, S.NE * E + S.NN * N - S.C - static_cast<double>(S.Half));
			}
			B.H = Mix(H ^ 0xB10Cull);
			B.What = Pick(E, N, B.H, Long, Deep);
			Blocks.push_back(B);
			return ~static_cast<int>(Blocks.size() - 1);
		}
	};
}
