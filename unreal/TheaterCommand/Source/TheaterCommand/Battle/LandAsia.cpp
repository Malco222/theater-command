#include "Battle/LandScape.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <vector>

/**
 * Rice country: central and southern China, Korea, Japan south of Hokkaido and the Ryukyus (Shanghai and Nanking 1937,
 * Wuhan 1938, Changsha 1939 to 1944, Ichi-Go 1944, Okinawa 1945, an invasion of Japan). Brian, 23 November 2026: "do 1
 * and 3" (1: the three missing battlefields, rice country first; the art director's monsoon set,
 * battle-models/asia/sets/monsoon.json, is its brief).
 *
 *   - paddies in plots of some 14 to 24 m behind low grassed bunds, each plot at its own stage of the rice year: flooded
 *     and pale with the sky in April and May, the seedlings in rows over the water in June, a deep yellow-green from July,
 *     gold in late September, stubble and straw stacks after the harvest, drained grey-brown mud, winter wheat and in the
 *     south the rape's yellow in the dry fields between;
 *   - terraces where the rules' rough ground climbs, the paddies stepping up the slope along its contours;
 *   - vegetable strips in the dry fields round the villages; grave mounds in their family groups on the open ground and
 *     at the paddies' corners; willows along the tracks and the water;
 *   - the hills' woods of pine, bamboo groves in their folds and round every village;
 *   - villages close-packed, their brick houses under grey tile all facing south, a walled farmyard or two at the edge,
 *     a mud house under thatch for the poor, a pagoda on a rise, straw stacks after the harvest; the tracks raised earth,
 *     red in the south.
 *
 * Its kit is the Asia thread's battle models (Content/Models/Asia, from battle-models/asia/models): HillPine, Bamboo,
 * Willow, ChinaHouse, Farmyard, ThatchHouse, TieredTower, GraveMound, StrawStack, RockOutcrop, Boulder. The rice, the
 * stubble, the bunds, the grass and the dry fields' crops round the eye it builds itself.
 */
namespace LandScape
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

		enum Crop : int
		{
			Paddy = 0,   // rice behind bunds
			Garden = 1,  // the dry fields: vegetables in strips, sweet potatoes, beans; winter wheat and rape
			Grass = 2,   // the open ground: grazing, the graves' ground
			Terrace = 3, // paddies stepping up a slope along its contours
			Hill = 4     // the hills' rough grass and scrub
		};

		enum Slot : int
		{
			KPine = 0,
			KBamboo = 1,
			KWillow = 2,
			KHouse = 3,
			KYardHouse = 4,
			KThatch = 5,
			KTower = 6,
			KGrave = 7,
			KStack = 8,
			KOutcrop = 9,
			KBoulder = 10,
			// (built here in KitPlain: no file to read or to miss)
			KBundLine = 11, // a bund's ridge 16 m long, laid along the lines between the blocks of plots: the grid seen from afar
			KBundShort = 12, // the same 6 m long, at a line's ends
			// (grown by LandTree alone, "filmtrees": the groves' own trees and what stands under them)
			KCamphor = 13,
			KMasson = 14,
			KShrub = 15
		};
		constexpr double BundLong = 16.0, BundShort = 6.0;
		// (a bund's width where the water meets it, how far apart its lengths' middles lie, and where the rice begins, metres from
		// its middle)
		constexpr double BankWide = 0.5, BankPitch = 2.4, RiceFrom = 0.55;

		enum Clut : int
		{
			CRice = 0,    // a patch of rice hills in their rows
			CStubble = 1, // the cut hills after the harvest
			CBund = 2,    // a length of a paddy's bund, grassed
			CGrass = 3,   // a grass tuft
			CCrop = 4,    // the dry fields' crop: a leafy clump (wheat, rape, vegetables by its tint)
			CReed = 5     // reeds in the marsh and the ditches
		};

		/** A paddy plot's stage of the rice year. */
		enum Stage : int
		{
			SWater = 0,    // flooded for the planting: the sky in it
			SSeedling = 1, // the seedlings just planted out in rows, the water between
			SYoung = 2,    // the rice a hand or two high, the water still showing
			SGreen = 3,    // the rice grown, a deep yellow-green
			SRipe = 4,     // ripe, gold (or the winter wheat's harvest in May)
			SStubble = 5,  // cut: stubble and straw
			SMud = 6,      // drained and ploughed: grey-brown mud
			SWinter = 7,   // winter wheat on the drained paddy: a thin green
			SRape = 8      // the rape in flower in the south's April: yellow
		};

		LandField::Base KitOf(int K) { return static_cast<LandField::Base>(static_cast<int>(LandField::Base::Kit0) + K); }
		LandField::Base ClutOf(int K) { return static_cast<LandField::Base>(static_cast<int>(LandField::Base::Clut0) + K); }

		// (sRGB as painted, the art director's to check: the set's paddy_mud 675E4A, laterite_grass 6E7849, hill_grass
		// 5F6E3D, laterite 985F41; the flooded plots' sky the Pacific thread's passed paddy, a little bluer)
		// (a flooded plot's water from above: a darker grey-green, the muddy water and the sky's dim in it, not the sky's
		// own pale: the art director's new-grounds carry, 23 November; the Mac read it 207, 216, 208)
		const Tone Water = Rgb(100, 112, 102);
		const Tone RiceGreen = Rgb(84, 116, 44);
		const Tone RiceYoung = Rgb(92, 122, 56);
		const Tone RiceGold = Rgb(178, 150, 74);
		const Tone StubbleC = Rgb(150, 130, 92);
		const Tone Mud = Rgb(103, 94, 74);
		const Tone WheatGreen = Rgb(100, 124, 62);
		const Tone RapeYellow = Rgb(176, 164, 74);
		const Tone BundGrass = Rgb(94, 112, 58);
		const Tone OpenGrass = Rgb(86, 114, 50);
		const Tone HillGrass = Rgb(95, 110, 61);
		const Tone RedEarth = Rgb(139, 98, 72);
		const Tone GreyEarth = Rgb(140, 126, 100);
		const Tone Needles = Rgb(104, 90, 64);
		const Tone PineCanopy = Rgb(56, 72, 42);
		const Tone GroveCanopy = Rgb(64, 84, 42);
		const Tone Litter = Rgb(82, 72, 46);
		const Tone Moss = Rgb(60, 76, 36);

		/** Points from First on lit as the sky lights the ground (normals up, leaning a little out). */
		void LitUp(LandField::Mesh& M, size_t First)
		{
			for (size_t P = First; P < M.Points(); ++P)
			{
				const double X = M.Positions[3 * P], Y = M.Positions[3 * P + 1], L = std::hypot(X, Y);
				const double NX = L > 1e-6 ? 0.25 * X / L : 0.0, NY = L > 1e-6 ? 0.25 * Y / L : 0.0, N = std::sqrt(NX * NX + NY * NY + 1.0);
				M.Normals[3 * P] = static_cast<float>(NX / N);
				M.Normals[3 * P + 1] = static_cast<float>(NY / N);
				M.Normals[3 * P + 2] = static_cast<float>(1.0 / N);
			}
		}

		/** A tuft of Blades blades from a foot Spread across at (CX, CY), High to High + Extra tall, leaning out Lean. */
		void Tuft(Writer& W, double CX, double CY, int Blades, double Spread, double High, double Extra, double Lean, double Width, uint64_t S, const Tone& Foot, const Tone& Tip)
		{
			for (int B = 0; B < Blades; ++B)
			{
				const double A = 2.0 * Pi * (B + 0.6 * Unit(Hash(S, 1, B))) / Blades;
				const double Out = Lean * (0.5 + Unit(Hash(S, 2, B))), Tall = High + Extra * Unit(Hash(S, 3, B));
				const double FX = CX + Spread * std::cos(A) * Unit(Hash(S, 4, B)), FY = CY + Spread * std::sin(A) * Unit(Hash(S, 4, B));
				W.Blade(FX, FY, 0.0, FX + Out * std::cos(A), FY + Out * std::sin(A), Tall, Width, Foot, Tip);
			}
		}

		/**
		 * A length of a paddy's bank along x from -Half to Half: earth heaped and trodden by hand, its crown never level nor its
		 * sides even, wet and dark at the water's edge; its ends sunk, so that lengths laid end to end run on into one another.
		 * A ring of points every Step metres; bFull six points to a ring, else four.
		 */
		void Bank(Writer& W, double Half, double Step, double High, double Wide, uint64_t S, const Tone& Crest, const Tone& Flank, const Tone& Foot, bool bFull)
		{
			const int Rings = std::max(3, static_cast<int>(std::lround(2.0 * Half / Step))) + 1;
			struct Pt
			{
				double X, Y, Z;
				Tone C;
			};
			const int Many = bFull ? 6 : 4;
			// (across: from one foot over the crown to the other)
			static const double Full[6][2] = { { -1.0, -0.10 }, { -0.74, 0.50 }, { -0.34, 0.95 }, { 0.30, 1.0 }, { 0.72, 0.54 }, { 1.0, -0.10 } };
			static const double Spare[4][2] = { { -1.0, -0.10 }, { -0.42, 0.93 }, { 0.38, 0.97 }, { 1.0, -0.10 } };
			std::vector<Pt> P;
			for (int R = 0; R < Rings; ++R)
			{
				const double T = 2.0 * R / (Rings - 1) - 1.0;
				const bool bEnd = R == 0 || R == Rings - 1;
				const double Up = bEnd ? 0.25 : 0.78 + 0.36 * Unit(Hash(S, 0x81, static_cast<uint64_t>(R))), Off = bEnd ? 0.0 : 0.16 * Wide * (Unit(Hash(S, 0x82, static_cast<uint64_t>(R))) - 0.5);
				for (int K = 0; K < Many; ++K)
				{
					const double* Of = bFull ? Full[K] : Spare[K];
					const uint64_t H = Hash(S, 0x83, static_cast<uint64_t>(R * 8 + K));
					const double Shares = std::clamp(Of[1], 0.0, 1.0), Out = bEnd ? 0.8 : 0.86 + 0.3 * Unit(Hash(H, 1)), Lift = bEnd ? 1.0 : 0.88 + 0.24 * Unit(Hash(H, 2));
					const Tone C = Shares < 0.05 ? Foot : Shares < 0.7 ? Mixed(Flank, Foot, 0.35 * Unit(Hash(H, 3))) : Mixed(Crest, Flank, 0.6 * Unit(Hash(H, 3)));
					P.push_back({ T * Half + (bEnd ? 0.0 : 0.3 * Step * (Unit(Hash(H, 4)) - 0.5)), 0.5 * Wide * Of[0] * Out + Off, High * (Of[1] > 0.0 ? Of[1] * Up * Lift : Of[1]) - (bEnd ? 0.06 : 0.0), Varied(C, 0.88 + 0.24 * Unit(Hash(H, 5)), 0.0) });
				}
			}
			auto At = [&](int R, int K) -> const Pt& { return P[static_cast<size_t>(std::clamp(R, 0, Rings - 1) * Many + std::clamp(K, 0, Many - 1))]; };
			std::vector<uint32_t> V;
			for (int R = 0; R < Rings; ++R)
				for (int K = 0; K < Many; ++K)
				{
					// (its facing from its neighbours)
					const Pt &A = At(R - 1, K), &B = At(R + 1, K), &C = At(R, K - 1), &D = At(R, K + 1);
					const double UX = B.X - A.X, UY = B.Y - A.Y, UZ = B.Z - A.Z, VX = D.X - C.X, VY = D.Y - C.Y, VZ = D.Z - C.Z;
					double NX = UY * VZ - UZ * VY, NY = UZ * VX - UX * VZ, NZ = UX * VY - UY * VX;
					const double N = std::max(1e-9, std::sqrt(NX * NX + NY * NY + NZ * NZ)) * (NZ < 0.0 ? -1.0 : 1.0);
					const Pt& Q = At(R, K);
					V.push_back(W.Vert(Q.X, Q.Y, Q.Z, NX / N, NY / N, NZ / N, Q.C));
				}
			for (int R = 0; R + 1 < Rings; ++R)
				for (int K = 0; K + 1 < Many; ++K)
				{
					const uint32_t A = V[static_cast<size_t>(R * Many + K)], B = V[static_cast<size_t>((R + 1) * Many + K)], C = V[static_cast<size_t>((R + 1) * Many + K + 1)], D = V[static_cast<size_t>(R * Many + K + 1)];
					W.Tri(A, B, C);
					W.Tri(A, C, D);
				}
		}

		class Asia final : public Region
		{
		public:
			Asia(const LandField::Field& F, uint64_t S) : Region(F, S)
			{
				const int M = F.Month >= 1 && F.Month <= 12 ? F.SeasonMonth() : 7;
				Month = M;
				bWinter = M <= 2 || M == 12;
				// (the grass's year: green from April to October, straw in the winter)
				Green = (M >= 5 && M <= 9) ? 1.0 : (M == 4 || M == 10) ? 0.6 : M == 11 || M == 3 ? 0.3 : 0.1;
				// (the red earth of the south, Hunan, Kiangsi and Kwangtung; the Yangtze's delta, Korea and Japan grey-brown)
				Red = Smooth(30.5, 27.0, F.Lat) * (F.Lon > 118.5 && F.Lat > 29.0 ? 0.0 : 1.0) * (F.Lon > 123.0 ? 0.3 : 1.0);
				// (the rape in flower in April south of the Huai; Korea's and Japan's paddies a fortnight later)
				bRape = F.Lat < 34.0 && F.Lon < 123.0;
				bLate = F.Lat > 35.0;
				// (hills round the plain, as round most of rice country; the delta about Shanghai flat to the sea)
				bDelta = F.Lon > 119.0 && F.Lon < 122.5 && F.Lat > 30.0 && F.Lat < 33.5;
				// (the snow lying, as LandField will lay it: under it no bunds, no crop and no green blade show)
				SnowLying = SnowOf(F, Look::Rice);
				bGroves = F.FilmTrees();
				double Sum = 0.0;
				for (const double H : F.Height) Sum += H;
				MeanZ = F.Height.empty() ? 0.0 : Sum / static_cast<double>(F.Height.size());
			}
			Look Which() const override { return Look::Rice; }

			// ---------------------------------------------------------------- the year

			/** A paddy plot's stage this month: the plots in blocks at one stage, as a village plants in waves; an odd plot
			 * a step on or behind (the art director, 06:57Z: blocks of some 4 to 12 neighbouring plots). */
			int StageOf(uint64_t Parcel, uint64_t Block, uint64_t Plot) const
			{
				struct Share
				{
					int Stage;
					double Part;
				};
				static const Share Year[12][4] = {
					{ { SStubble, 0.45 }, { SMud, 0.25 }, { SWinter, 0.2 }, { SWater, 0.1 } },     // January
					{ { SStubble, 0.35 }, { SMud, 0.3 }, { SWinter, 0.25 }, { SWater, 0.1 } },     // February
					{ { SMud, 0.35 }, { SWinter, 0.3 }, { SWater, 0.25 }, { SStubble, 0.1 } },     // March
					{ { SWater, 0.45 }, { SRape, 0.2 }, { SWinter, 0.15 }, { SMud, 0.2 } },        // April
					{ { SWater, 0.35 }, { SSeedling, 0.35 }, { SRipe, 0.15 }, { SMud, 0.15 } },    // May
					{ { SYoung, 0.5 }, { SGreen, 0.25 }, { SSeedling, 0.15 }, { SWater, 0.1 } },   // June (the early rice well up by now about Changsha: three plots in four green rows over the water, a few just flooded or just planted)
					{ { SYoung, 0.25 }, { SGreen, 0.75 }, { SGreen, 0.0 }, { SGreen, 0.0 } },      // July
					{ { SGreen, 1.0 }, { SGreen, 0.0 }, { SGreen, 0.0 }, { SGreen, 0.0 } },        // August
					{ { SGreen, 0.45 }, { SRipe, 0.55 }, { SRipe, 0.0 }, { SRipe, 0.0 } },         // September
					{ { SRipe, 0.4 }, { SStubble, 0.45 }, { SMud, 0.15 }, { SMud, 0.0 } },         // October
					{ { SStubble, 0.55 }, { SMud, 0.3 }, { SWinter, 0.15 }, { SWinter, 0.0 } },    // November
					{ { SStubble, 0.5 }, { SMud, 0.3 }, { SWinter, 0.2 }, { SWinter, 0.0 } }       // December
				};
				// (the north's year a fortnight behind: half its plots a month back)
				int M = Month;
				if (bLate && Unit(Hash(Parcel, 0x1A7E)) < 0.5) M = M == 1 ? 12 : M - 1;
				// (a block's plots at one stage, the parcel's blocks near each other in the year; one plot in ten its own:
				// the patchwork reads as crisp blocks of rectangles from above, not as blotches)
				const bool bOdd = Unit(Hash(Plot, 0x0DD5)) < 0.1;
				const double U = bOdd ? Unit(Hash(Plot, 0x57A7)) : 0.15 * Unit(Hash(Parcel, 0x57A6)) + 0.85 * Unit(Hash(Block, 0x57A8));
				double Run = 0.0;
				for (const Share& S : Year[M - 1])
				{
					Run += S.Part;
					if (U < Run) return S.Stage == SRape && !bRape ? SWinter : S.Stage;
				}
				return Year[M - 1][0].Stage;
			}

			/** A stage's colour, Plot's own shade of it; under the snow the flooded plots and some drained ones frozen, dark
			 * grey ice (LandSnow lays only a dusting over a ground this dark in rice country). */
			Tone StageColour(int St, uint64_t Plot) const
			{
				const double U = Unit(Hash(Plot, 0xC01));
				if (SnowLying > 0.25 && (St == SWater || (St == SMud && Unit(Hash(Plot, 0xF20)) < 0.45))) return Varied(Rgb(44, 50, 54), 0.92 + 0.16 * U, 0.0);
				// (each plot its own light and dark, so the patchwork reads from above where the bunds are too fine to)
				const double L = 0.87 + 0.26 * Unit(Hash(Plot, 0xC03));
				return Varied(Painted(St, Plot, U), L, 0.0);
			}
			static Tone Painted(int St, uint64_t Plot, double U)
			{
				switch (St)
				{
				case SWater: return Varied(Mixed(Water, Mud, 0.12 + 0.25 * U), 0.96 + 0.1 * Unit(Hash(Plot, 0xC02)), -0.01);
				// (the transplanted rows stand in water: the plot's floor the flooded plot's, the sky in it, the seedlings
				// poking through it round the eye; the young rice a green haze over the water from afar)
				case SSeedling: return Mixed(Mixed(Water, Mud, 0.15 + 0.1 * U), RiceYoung, 0.05);
				case SYoung: return Mixed(Mixed(Water, Mud, 0.2), RiceYoung, 0.45 + 0.15 * U); // (the rows filling in: the green over the water)
				case SGreen: return Varied(RiceGreen, 0.95 + 0.1 * U, 0.02 * U);
				case SRipe: return Varied(Mixed(RiceGold, RiceGreen, 0.25 * U), 0.95 + 0.08 * U, 0.0);
				case SStubble: return Varied(Mixed(Varied(Mud, 0.86, 0.0), StubbleC, 0.3 + 0.15 * U), 0.95 + 0.08 * U, 0.0); // (cut rows on darker drained mud)
				case SMud: return Varied(Mud, 0.92 + 0.14 * U, 0.01);
				case SWinter: return Mixed(Varied(Mud, 1.06, 0.01), WheatGreen, 0.2 + 0.12 * U); // (drilled brown earth, the green in its rows)
				case SRape: return Mixed(RiceYoung, RapeYellow, 0.65 + 0.3 * U);
				default: return Mud;
				}
			}

			// ---------------------------------------------------------------- the plots

			struct PlotAt
			{
				uint64_t Key = 0;
				int Stage = SMud;
				double Bund = 99.0; // metres to the nearest bund's middle
				double Way = 0.0;   // the bund's line (radians from east)
				// (in the paddies' lattice: the plot's middle in its parcel's frame, and its size from bund's middle to bund's middle)
				double Along = 0.0, Across = 0.0, Long = 0.0, Wide = 0.0;
			};

			/** A parcel's paddy lattice: its plots L along its grain and W across it, the lattice's offsets, and its blocks
			 * BA plots along and BB across (some 4 to 12 plots to a block). */
			struct Lattice
			{
				double L = 20.0, W = 13.0, OffA = 0.0, OffB = 0.0;
				int BA = 2, BB = 2;
			};
			static Lattice LatticeOf(uint64_t Parcel)
			{
				Lattice Lt;
				// (some 18 to 30 m along and a little over half that across: the delta's plots of a tenth of a hectare and
				// less, large enough that the ground's points, some 4 m apart, keep their rectangles)
				Lt.L = 18.0 + 12.0 * Unit(Hash(Parcel, 0xBADD));
				Lt.W = Lt.L * (0.55 + 0.25 * Unit(Hash(Parcel, 0xBADE)));
				Lt.OffA = Unit(Hash(Parcel, 0xBADF));
				Lt.OffB = Unit(Hash(Parcel, 0xBAE0));
				Lt.BA = 2 + static_cast<int>(2.0 * Unit(Hash(Parcel, 0xB10A)));
				Lt.BB = 2 + static_cast<int>(3.0 * Unit(Hash(Parcel, 0xB10B)));
				return Lt;
			}

			/** The rules' heights at a place (their cells' middles, between them straight), for the terraces' contours. */
			double RulesZ(double X, double Y) const
			{
				if (Fd.Cols < 1 || Fd.Rows < 1 || Fd.Height.size() < static_cast<size_t>(Fd.Cols) * static_cast<size_t>(Fd.Rows)) return MeanZ;
				const double U = std::clamp(X / Fd.Cell - 0.5, 0.0, Fd.Cols - 1.0), V = std::clamp(Y / Fd.Cell - 0.5, 0.0, Fd.Rows - 1.0);
				const int I = std::min(static_cast<int>(U), std::max(0, Fd.Cols - 2)), J = std::min(static_cast<int>(V), std::max(0, Fd.Rows - 2));
				const int I1 = std::min(I + 1, Fd.Cols - 1), J1 = std::min(J + 1, Fd.Rows - 1);
				const double FU = U - I, FV = V - J;
				auto H = [this](int A, int B) { return Fd.Height[static_cast<size_t>(B) * static_cast<size_t>(Fd.Cols) + static_cast<size_t>(A)]; };
				const double Lo = H(I, J) + (H(I1, J) - H(I, J)) * FU, Hi = H(I, J1) + (H(I1, J1) - H(I, J1)) * FU;
				return Lo + (Hi - Lo) * FV;
			}

			/** The paddy plot at a place: plots some 14 to 24 m along the parcel's grain and a little over half that across
			 * (each parcel its own), bunds between them; on the terraces a plot to each step of the slope. */
			PlotAt PlotOf(const Spot& S) const
			{
				PlotAt P;
				if (S.Crop == Terrace)
				{
					const double Step = 1.3 + 1.1 * Unit(Hash(S.Key, 0x7E77));
					const double T = (RulesZ(S.X, S.Y) + 0.17 * Fbm(S.X, S.Y, 40.0, 1, Seed ^ 0x7E78)) / Step;
					const double F = T - std::floor(T);
					P.Key = Hash(S.Key, static_cast<uint64_t>(std::floor(T) + 4096.0));
					P.Bund = 6.0 * std::min(F, 1.0 - F); // (a riser's metres across, as near as the contours allow)
					P.Stage = StageOf(S.Key, Hash(S.Key, static_cast<uint64_t>(std::floor((std::floor(T) + 4096.0) / 3.0)), 0xB10C), P.Key);
					return P;
				}
				const Lattice Lt = LatticeOf(S.Key);
				const double L = Lt.L, W = Lt.W;
				const double A = S.Along / L + Lt.OffA, B = S.Across / W + Lt.OffB;
				const double FA = A - std::floor(A), FB = B - std::floor(B);
				const double DA = std::min(FA, 1.0 - FA) * L, DB = std::min(FB, 1.0 - FB) * W;
				const int64_t KA = static_cast<int64_t>(std::floor(A)) + 512, KB = static_cast<int64_t>(std::floor(B)) + 512;
				P.Key = Hash(S.Key, static_cast<uint64_t>(KA), static_cast<uint64_t>(KB));
				P.Stage = StageOf(S.Key, Hash(S.Key, static_cast<uint64_t>(KA / Lt.BA), static_cast<uint64_t>(KB / Lt.BB) ^ 0xB10C), P.Key);
				// (the nearer bund: one across the grain, or one along it)
				P.Bund = std::min(DA, DB);
				P.Way = DA < DB ? S.Angle + 0.5 * Pi : S.Angle;
				P.Along = (std::floor(A) + 0.5 - Lt.OffA) * L;
				P.Across = (std::floor(B) + 0.5 - Lt.OffB) * W;
				P.Long = L;
				P.Wide = W;
				return P;
			}

			// ---------------------------------------------------------------- the fields as the ground's own surface has them

			/** Each plot lies its own way (Ground::MapFields): its rows, its colour and its edge are asked at every place. */
			bool LiesInStrips(int C) const override { return C == Paddy || C == Terrace; }
			LandField::Lies LiesAt(const Spot& S, double& Angle) const override
			{
				using LandField::Lies;
				if (S.Crop == Terrace)
				{
					// (along the step, as the slope lies)
					const double GX = RulesZ(S.X + 4.0, S.Y) - RulesZ(S.X - 4.0, S.Y), GY = RulesZ(S.X, S.Y + 4.0) - RulesZ(S.X, S.Y - 4.0);
					if (std::hypot(GX, GY) > 1e-6) Angle = std::atan2(GX, -GY);
				}
				switch (PlotOf(S).Stage)
				{
				case SSeedling:
				case SYoung: return Lies::Planted;
				// (hills a foot apart, set by hand, close over the plot: no drill's rows, as the other grain has them. From above they
				// lay as pale stripes five times too broad, with the red earth between)
				case SGreen:
				case SRipe: return Lies::None;
				case SRape: return Lies::Standing;
				case SStubble:
				case SWinter: return Lies::Planted;
				case SMud: return Lies::Ploughed;
				default: return Lies::None;
				}
			}
			/** The rank grass on the common land between the paddies: buffalo keep it short, so that it stands in a few
			 * places only, and never as dark as on a moor. */
			double OverAt(const Spot& S) const override
			{
				if (S.Crop == Garden) return 0.0;
				return std::min(0.42, 0.6 * Region::OverAt(S));
			}
			double StripEdge(const Spot& S) const override { return PlotOf(S).Bund; }

			/** The plots under water: flooded for the planting, planted out, and the young rice until it hides the water. */
			bool BasinAt(const Spot& S, Basin& Out) const override
			{
				if (S.Crop != Paddy || (S.Kind != KField && S.Kind != KOpen)) return false;
				const PlotAt P = PlotOf(S);
				if (P.Stage != SWater && P.Stage != SSeedling && P.Stage != SYoung && P.Stage != SGreen) return false;
				const double Ca = std::cos(S.Angle), Sa = std::sin(S.Angle), DA = P.Along - S.Along, DB = P.Across - S.Across, U = Unit(Hash(P.Key, 0xF100));
				Out.Key = P.Key;
				Out.X = S.X + DA * Ca - DB * Sa;
				Out.Y = S.Y + DA * Sa + DB * Ca;
				Out.Way = S.Angle;
				Out.Long = P.Long - BankWide;
				Out.Wide = P.Wide - BankWide;
				Out.Leaf = P.Stage == SWater ? 0.0 : P.Stage == SSeedling ? 0.10 + 0.12 * U : P.Stage == SYoung ? 0.55 + 0.7 * U : 1.5 + 0.35 * U;
				Out.Shade = (P.Stage == SGreen ? 0.8 : 0.86) + 0.28 * Unit(Hash(P.Key, 0xF101));
				return true;
			}

			// ---------------------------------------------------------------- what is laid by the line

			bool LaysLines() const override { return true; }
			/** The banks, a length every PitchOf metres along each of the lattice's lines, and in each plot its hills of rice (or
			 * their stubble, or the winter wheat), patch by patch in one set of rows from bank to bank. */
			void InLines(const Spot& S, double MX, double MY, double Half, std::vector<Lined>& Out) const override
			{
				if (S.Crop != Paddy || (S.Kind != KField && S.Kind != KOpen)) return;
				const Lattice Lt = LatticeOf(S.Key);
				const double Ca = std::cos(S.Angle), Sa = std::sin(S.Angle);
				// (the square's middle in the parcel's frame, and how far the square reaches in it)
				const double MA = S.Along + (MX - S.X) * Ca + (MY - S.Y) * Sa, MB = S.Across - (MX - S.X) * Sa + (MY - S.Y) * Ca;
				const double Reach = Half * (std::fabs(Ca) + std::fabs(Sa));
				auto Put = [&](LandField::Base Kind, double A, double B, double Yaw, uint64_t Key, bool bBound = false) {
					const double DA = A - S.Along, DB = B - S.Across;
					Out.push_back({ Kind, S.X + DA * Ca - DB * Sa, S.Y + DA * Sa + DB * Ca, Yaw, Key, bBound });
				};
				const int A0 = static_cast<int>(std::floor((MA - Reach) / Lt.L + Lt.OffA)), A1 = static_cast<int>(std::floor((MA + Reach) / Lt.L + Lt.OffA));
				const int B0 = static_cast<int>(std::floor((MB - Reach) / Lt.W + Lt.OffB)), B1 = static_cast<int>(std::floor((MB + Reach) / Lt.W + Lt.OffB));
				for (int A = A0; A <= A1; ++A)
					for (int B = B0; B <= B1; ++B)
					{
						const double Left = (A - Lt.OffA) * Lt.L, Low = (B - Lt.OffB) * Lt.W;
						const uint64_t Key = Hash(S.Key, static_cast<uint64_t>(static_cast<int64_t>(A) + 512), static_cast<uint64_t>(static_cast<int64_t>(B) + 512));
						// (each plot has the banks along its first two sides; the other two are its neighbours')
						for (const bool bAcross : { false, true })
						{
							const double Side = bAcross ? Lt.W : Lt.L;
							const int Many = std::max(1, static_cast<int>(std::lround(Side / BankPitch)));
							for (int K = 0; K < Many; ++K)
							{
								const double Go = (K + 0.5) * Side / Many, A2 = Left + (bAcross ? 0.0 : Go), B2 = Low + (bAcross ? Go : 0.0);
								if (std::fabs(A2 - MA) > Reach || std::fabs(B2 - MB) > Reach) continue;
								const uint64_t H = Hash(Key, 0xBA4C, static_cast<uint64_t>(2 * K + (bAcross ? 1 : 0)));
								Put(ClutOf(CBund), A2, B2, S.Angle + (bAcross ? 0.5 * Pi : 0.0) + (Unit(Hash(H, 9)) < 0.5 ? 0.0 : Pi), H, true);
							}
						}
						const int Stage = StageOf(S.Key, Hash(S.Key, static_cast<uint64_t>((static_cast<int64_t>(A) + 512) / Lt.BA), static_cast<uint64_t>((static_cast<int64_t>(B) + 512) / Lt.BB) ^ 0xB10C), Key);
						const bool bRice = Stage == SSeedling || Stage == SYoung || Stage == SGreen || Stage == SRipe;
						if (!bRice && Stage != SStubble && Stage != SWinter) continue;
						if (SnowLying > 0.25 && Stage != SStubble) continue;
						// (a patch of the clutter's is four rows of four hills, 1.2 m square)
						const double InA = Lt.L - 2.0 * RiceFrom, InB = Lt.W - 2.0 * RiceFrom;
						const int NA = std::max(1, static_cast<int>(InA / 1.2)), NB = std::max(1, static_cast<int>(InB / 1.2));
						const double SA = InA / NA, SB = InB / NB;
						const int K0 = std::max(0, static_cast<int>((MA - Reach - Left - RiceFrom) / SA - 0.5)), K1 = std::min(NA - 1, static_cast<int>((MA + Reach - Left - RiceFrom) / SA));
						const int R0 = std::max(0, static_cast<int>((MB - Reach - Low - RiceFrom) / SB - 0.5)), R1 = std::min(NB - 1, static_cast<int>((MB + Reach - Low - RiceFrom) / SB));
						for (int R = R0; R <= R1; ++R)
							for (int K = K0; K <= K1; ++K)
							{
								const uint64_t H = Hash(Key, 0x21CE, static_cast<uint64_t>(R * 64 + K));
								if (Unit(Hash(H, 8)) < 0.012) continue; // (a corner here and there has failed)
								Put(ClutOf(bRice ? CRice : CStubble), Left + RiceFrom + (K + 0.5) * SA, Low + RiceFrom + (R + 0.5) * SB, S.Angle + (Unit(Hash(H, 9)) < 0.5 ? 0.0 : Pi), H);
							}
					}
			}

			// ---------------------------------------------------------------- the land

			double Outside(double X, double Y) const
			{
				const double Dx = std::max({ 0.0, -X, X - Fd.Width() }), Dy = std::max({ 0.0, -Y, Y - Fd.Depth() });
				return std::sqrt(Dx * Dx + Dy * Dy);
			}
			/** The hills round the plain, 0 to 1 of their height: a kilometre or more out, wooded above the terraces. */
			double HillAt(double X, double Y) const
			{
				if (bDelta) return 0.0;
				const double H = std::max(0.0, Fbm(X, Y, 1500.0, 3, Seed ^ 0xA51) + 0.05);
				return Smooth(250.0, 900.0, Outside(X, Y)) * Smooth(0.0, 0.5, H) * (0.6 + 0.4 * Fbm(X, Y, 500.0, 2, Seed ^ 0xA52));
			}
			double Rolling(double X, double Y, double InMeanZ) const override
			{
				// (the paddies' plain as level as water; the hills standing up out of it some 60 to 120 m)
				const double Plain = InMeanZ + 3.0 * Fbm(X, Y, 2600.0, 2, Seed ^ 0xB1);
				return Plain + 110.0 * HillAt(X, Y);
			}
			double Rises() const override { return 0.0; } // (the paddies' water lies level)
			double LaneDepth(double /*X*/, double /*Y*/) const override { return 0.0; }
			double LaneHalf(bool bVillage, double U) const override { return (bVillage ? 2.6 : 1.9) + 0.6 * U; }
			double PlotMin() const override { return 20000.0; }
			double PlotMax() const override { return 45000.0; }
			double FarTilled() const override { return 0.75; }
			double WoodsEdge() const override { return 0.35; }

			int CropOf(int Kind, double U) const override
			{
				if (Kind == KField) return U < 0.82 ? Paddy : Garden;
				if (Kind == KRough) return U < 0.5 ? Terrace : Hill;
				// (the level open ground is paddy too, six parcels in seven: rice country leaves little to graze)
				return U < 0.86 ? Paddy : Grass;
			}
			const char* CropWord(int C) const override
			{
				switch (C)
				{
				case Paddy: return "paddy";
				case Garden: return "dry field";
				case Grass: return "grass";
				case Terrace: return "terraces";
				case Hill: return "hill grass";
				default: return "";
				}
			}
			bool IsCorn(int C) const override
			{
				// (the rice grown and ripe stands knee to waist high; a tank lays it flat)
				return C == Paddy && (Month >= 7 && Month <= 10);
			}

			// ---------------------------------------------------------------- the paint

			Tone Soil() const { return Mixed(GreyEarth, RedEarth, Red); }
			Tone GrassAt(const Spot& S, const Tone& Base) const
			{
				Tone T = Mixed(Mixed(Base, Rgb(150, 138, 96), 1.0 - Green), Rgb(136, 128, 90), 0.15 * Smooth(0.0, 0.6, S.N1));
				T = Mixed(T, Base, 0.2 * Smooth(0.0, -0.6, S.N1) * Green);
				return Varied(T, 0.96 + 0.06 * S.N2 + 0.03 * S.Broad, 0.0);
			}
			Tone PaddyColour(const Spot& S) const
			{
				const PlotAt P = PlotOf(S);
				Tone T = StageColour(P.Stage, P.Key);
				// (the bunds: a hint at the ground's own spacing; the bund itself is the clutter's round the eye)
				T = Mixed(T, GrassAt(S, BundGrass), 0.35 * Smooth(1.6, 0.2, P.Bund) + 0.5 * Smooth(1.2, 0.0, S.Edge));
				return T;
			}
			Tone GardenColour(const Spot& S) const
			{
				// strips some 3 to 6 m wide across the grain, each its own crop: greens of several kinds and bare earth; the
				// winter's wheat and the south's April rape
				const double W = 2.5 + 2.0 * Unit(Hash(S.Key, 0x6A2));
				const double B = S.Across / W;
				const uint64_t Strip = Hash(S.Key, static_cast<uint64_t>(std::floor(B) + 512.0));
				const double U = Unit(Strip);
				Tone T;
				if (bWinter || Month == 3) T = U < 0.55 ? Mixed(Varied(Mud, 1.06, 0.01), WheatGreen, 0.28) : U < 0.8 ? Varied(Mud, 1.05, 0.02) : Mixed(Mud, Rgb(88, 110, 58), 0.6);
				else if (Month == 4 && bRape && U < 0.35) T = RapeYellow;
				else T = U < 0.3 ? Rgb(92, 112, 56) : U < 0.5 ? Rgb(84, 102, 54) : U < 0.7 ? Rgb(104, 118, 62) : U < 0.85 ? Mixed(Varied(Mixed(Mud, Soil(), 0.4), 1.04, 0.0), Rgb(98, 112, 60), 0.35) : Rgb(110, 120, 66);
				return Varied(Mixed(T, GrassAt(S, BundGrass), 0.5 * Smooth(1.0, 0.0, S.Edge)), 0.96 + 0.06 * S.N2, 0.0);
			}
			Tone Open(const Spot& S) const
			{
				switch (S.Crop)
				{
				case Paddy:
				case Terrace: return PaddyColour(S);
				case Garden: return GardenColour(S);
				case Hill:
				{
					Tone T = GrassAt(S, HillGrass);
					T = Mixed(T, Rgb(78, 90, 52), 0.3 * Smooth(0.1, 0.6, S.N1)); // (scrub in its patches)
					return Mixed(T, Varied(Soil(), 0.9, 0.0), 0.2 * Smooth(0.3, 0.8, S.N2));
				}
				default:
				{
					Tone T = GrassAt(S, OpenGrass);
					// (worn to the earth along the paths the villagers take, and round the graves)
					return Mixed(T, Soil(), 0.18 * Smooth(0.4, 0.9, S.N2) + 0.1 * Smooth(0.5, 0.9, S.N1));
				}
				}
			}

			Tone Colour(const Spot& S) const override
			{
				switch (S.Kind)
				{
				case KLane:
				{
					// a raised earth track between the paddies: its floor beaten bare, red in the south, the wheels' two ruts
					// darker, a grassed verge at its edges
					const double Off = std::fabs(S.Lane + S.LaneHalf);
					const double Rut = std::exp(-std::pow((Off - 0.8) / 0.25, 2.0));
					// (carts grind the red out of a road: dust and the silt of the plots lie on it)
					const Tone Dust = Mixed(Soil(), GreyEarth, 0.5);
					Tone T = Varied(Dust, 0.96 + 0.05 * S.N2, 0.0);
					T = Mixed(T, Varied(Dust, 0.8, 0.0), 0.5 * Rut);
					return Mixed(T, GrassAt(S, BundGrass), Smooth(S.LaneHalf - 0.6, S.LaneHalf + 0.6, Off));
				}
				case KVillage: return Mixed(GrassAt(S, OpenGrass), Varied(Soil(), 1.04, 0.0), 0.2 + 0.35 * Smooth(0.0, 0.6, S.N1)); // (grass between the houses, beaten to earth in patches)
				case KYard: return Mixed(GrassAt(S, OpenGrass), Varied(Mixed(Soil(), Rgb(160, 150, 128), 0.35), 1.0, 0.0), 0.3 + 0.3 * Smooth(-0.3, 0.5, S.N1)); // (the farmyards' ground: grass worn to beaten earth in patches)
				case KWoods:
					// (under a closed canopy no lawn: fallen leaves, moss and thin shade grass)
					if (bGroves) return Varied(Mixed(Mixed(GrassAt(S, HillGrass), Moss, 0.65), Litter, 0.25 + 0.35 * Smooth(-0.5, 0.6, S.N2 + 0.5 * S.N1)), 0.94 + 0.08 * S.N1, 0.0);
					return Mixed(GrassAt(S, HillGrass), Needles, 0.45 + 0.2 * S.N1);
				case KWater: return Rgb(92, 104, 100);
				case KMarsh: return Mixed(GrassAt(S, Rgb(98, 112, 64)), Water, 0.25 * Smooth(0.0, 0.7, S.N1));
				case KWorks: return Mixed(GrassAt(S, OpenGrass), Varied(Soil(), 0.85, 0.0), 0.6);
				default: break;
				}
				return Open(S);
			}

			Tone Far(const Spot& S, bool bWoods, double /*Gap*/) const override
			{
				// (out in the ring a parcel is one plot's stage, read from its seed; the woods a dark pine canopy; the hills
				// wooded above their terraces)
				Tone T;
				if (bWoods) T = Varied(bGroves ? GroveCanopy : PineCanopy, 0.95 + 0.1 * S.Broad, 0.0);
				else if (S.Crop == Paddy || S.Crop == Terrace || (S.Crop < 0 && S.Kind == KField)) T = StageColour(StageOf(S.Key, S.Key, S.Key), S.Key);
				else if (S.Crop == Garden) T = Mixed(Rgb(92, 116, 56), Mud, bWinter ? 0.5 : 0.2);
				else T = Open(S);
				const double Hl = HillAt(S.X, S.Y);
				if (Hl > 0.05)
				{
					const Tone Wood = Varied(Mixed(bGroves ? GroveCanopy : PineCanopy, HillGrass, 0.25 + 0.3 * Smooth(0.2, 0.8, Fbm(S.X, S.Y, 300.0, 2, Seed ^ 0xA53))), 0.95 + 0.1 * S.Broad, 0.0);
					T = Mixed(T, Wood, Smooth(0.08, 0.3, Hl));
				}
				return T;
			}

			// ---------------------------------------------------------------- round the eye

			/** (on trial, "thickgrass": which of its clutter is grass or corn) */
			LandGrass::Slab SlabOf(int Slot) const override
			{
				using LandGrass::Slab;
				return Slot == CGrass || Slot == CCrop ? Slab::Tuft : Slot == CRice ? Slab::Rows : Slot == CReed ? Slab::Tall : Slot == CBund ? Slab::Bank : Slab::None;
			}

			Grown Grow(const Spot& S, double Pick) const override
			{
				if (S.Kind == KWater || S.Drawn == 9 /*floor*/ || S.Drawn == 10 /*wall*/) return Grown{};
				if (SnowLying > 0.25)
				{
					// under the snow: the bunds' low ridges, the stubble's rows over whole plots, dead grass and reeds here and
					// there, nothing green (the art director, 06:57Z: plain white is an empty screen)
					if (S.Kind == KMarsh) return Grown{ ClutOf(CReed), 0.4 };
					if ((S.Crop == Paddy || S.Crop == Terrace) && S.Kind != KWoods && S.Kind != KLane && S.Kind != KVillage && S.Kind != KYard)
					{
						const PlotAt P = PlotOf(S);
						// (the paddies' bunds and stubble: InLines)
						return P.Stage == SStubble && S.Crop == Terrace ? Grown{ ClutOf(CStubble), 0.95 } : Grown{};
					}
					return Pick < 0.4 ? Grown{ ClutOf(CGrass), 0.25 } : Grown{};
				}
				if (S.Kind == KLane) return S.Lane > -0.4 ? Grown{ ClutOf(CGrass), 0.5 } : Grown{};
				if (S.Kind == KVillage) return Pick < 0.75 ? Grown{ ClutOf(CGrass), 0.9 * Smooth(0.6, 0.0, S.N1) + 0.1 } : Grown{ ClutOf(CCrop), 0.5 * Smooth(-0.6, 0.0, -S.N1) }; // (and the kitchen gardens' greens in their patches)
				if (S.Kind == KYard) return Pick < 0.7 ? Grown{ ClutOf(CGrass), 0.4 } : Grown{ ClutOf(CStubble), 0.1 };
				if (S.Kind == KWorks) return Grown{ ClutOf(CGrass), 0.15 };
				if (S.Kind == KMarsh) return Pick < 0.6 ? Grown{ ClutOf(CReed), 0.7 } : Grown{ ClutOf(CGrass), 1.0 };
				if (S.Kind == KWoods) return bGroves ? (Pick < 0.45 ? Grown{ LandField::Base::Fern, 0.8 } : Grown{ ClutOf(CGrass), 0.9 }) : Grown{ ClutOf(CGrass), 0.6 };
				switch (S.Crop)
				{
				case Paddy:
				case Terrace:
				{
					const PlotAt P = PlotOf(S);
					if (S.Edge < 1.4) return Grown{ ClutOf(CGrass), 2.0 };
					// (the paddies' bunds and what stands in rows between them: InLines)
					if (S.Crop == Paddy && P.Stage != SMud && P.Stage != SRape) return Grown{};
					switch (P.Stage)
					{
					case SSeedling: return Grown{ ClutOf(CRice), 0.55 };
					case SYoung:
					case SGreen:
					case SRipe: return Grown{ ClutOf(CRice), 0.6 };
					case SStubble: return Grown{ ClutOf(CStubble), 0.95 }; // (hand-cut rows over the whole plot)
					case SMud: return Pick < 0.15 ? Grown{ ClutOf(CStubble), 0.2 } : Grown{};
					case SWinter: return Grown{ ClutOf(CStubble), 0.7 }; // (the winter wheat's short green rows: the stubble's mesh, green)
					case SRape: return Grown{ ClutOf(CCrop), 1.4 };
					default: return Grown{};
					}
				}
				case Garden:
					if (S.Edge < 0.6) return Grown{ ClutOf(CGrass), 1.0 };
					if (bWinter || Month == 3) return Grown{ ClutOf(CStubble), 0.7 };
					return Grown{ ClutOf(CCrop), Month == 4 && bRape ? 1.2 : 0.9 };
				case Hill: return Grown{ ClutOf(CGrass), 1.5 };
				default: return Pick < 0.9 ? Grown{ ClutOf(CGrass), 1.4 } : Grown{ ClutOf(CCrop), 0.3 };
				}
			}

			bool Dress(LandField::Placed& P, const Spot& S, double U4, double U5, double U6, double U7) const override
			{
				const int K = static_cast<int>(P.Kind) - static_cast<int>(LandField::Base::Clut0);
				const bool bPaddy = S.Crop == Paddy || S.Crop == Terrace;
				switch (K)
				{
				case CRice:
				case CStubble:
				{
					// (the hills in their rows: the rows along the grain, a row every 0.3 m across it; on the terraces along
					// the slope as it falls)
					// (a thing stays where it is laid: the boxes round the eye that overlap must lay the same things)
					const PlotAt Pl = bPaddy ? PlotOf(S) : PlotAt{};
					P.Scale = 1.0f;
					if (K == CStubble && (Pl.Stage == SWinter || S.Crop == Garden))
					{
						// (the winter wheat a hand high in its rows)
						P.ScaleZ = static_cast<float>(0.9 + 0.5 * U5);
						P.Tint = Tint(0.6, 1.2 + 0.08 * U6, 0.6);
						return true;
					}
					if (K == CStubble)
					{
						P.ScaleZ = static_cast<float>(0.8 + 0.4 * U5);
						P.Tint = bWinter ? Tint(0.95 + 0.06 * U6, 0.92 + 0.05 * U6, 0.9) : Tint(1.0 + 0.06 * U6, 1.0, 0.95);
						return true;
					}
					// (no two plots of one green: a plot well dunged stands deep and bluish, a hungry one yellow; and in the plot a
					// taller, darker patch where the water lies deepest)
					const double Rich = Unit(Hash(Pl.Key, 0x61C)), Lush = Smooth(-0.4, 0.5, S.N2 + 0.5 * S.N1), Pale = 1.0 - 0.7 * Rich;
					const double L = (0.94 + 0.12 * U6) * (0.8 + 0.12 * Pale - 0.08 * Lush);
					const float Taller = static_cast<float>(0.92 + 0.16 * Lush);
					switch (Pl.Stage)
					{
					case SSeedling:
						P.ScaleZ = static_cast<float>(0.4 + 0.12 * U5);
						P.Tint = Tint((0.58 + 0.1 * Pale) * L, 1.0 * L, (0.76 - 0.08 * Pale) * L);
						break;
					case SYoung:
						P.ScaleZ = static_cast<float>(0.6 + 0.18 * U5);
						P.ScaleZ *= Taller;
						P.Tint = Tint((0.51 + 0.12 * Pale) * L, 0.94 * L, (0.74 - 0.1 * Pale) * L);
						break;
					case SRipe:
						P.ScaleZ = static_cast<float>(0.95 + 0.15 * U5);
						P.Tint = Tint((1.3 + 0.12 * Pale) * L * 1.14, 1.02 * L * 1.14, 0.72 * L * 1.14); // (the tips some 178, 158, 62: gold; the tint is on the linear colour)
						break;
					default:
						P.ScaleZ = static_cast<float>(0.9 + 0.2 * U5);
						P.ScaleZ *= Taller;
						P.Tint = Tint((0.48 + 0.13 * Pale) * L, 0.92 * L, (0.72 - 0.1 * Pale) * L);
						break;
					}
					return true;
				}
				case CBund:
				{
					P.Scale = static_cast<float>(0.97 + 0.1 * U4);
					P.ScaleZ = static_cast<float>(0.8 + 0.35 * U5);
					P.Tint = Green > 0.5 ? Tint(0.92 + 0.08 * U6, 0.98 + 0.06 * U6, 0.9) : Tint(1.1 + 0.06 * U6, 1.02, 0.9);
					return true;
				}
				case CGrass:
					P.Scale = static_cast<float>(0.6 + 0.7 * U4);
					P.ScaleZ = static_cast<float>(0.6 + 0.7 * U5);
					P.Tint = Green > 0.5 ? Tint(0.96 + 0.08 * U7, 1.0 + 0.04 * U6, 0.92) : Tint(1.12 + 0.06 * U7, 1.04, 0.88);
					return true;
				case CCrop:
				{
					P.Scale = static_cast<float>(0.8 + 0.4 * U4);
					const PlotAt Pl = bPaddy ? PlotOf(S) : PlotAt{};
					const bool bRapeStrip = !bPaddy && Month == 4 && bRape && Unit(Hash(S.Key, static_cast<uint64_t>(std::floor(S.Across / (2.5 + 2.0 * Unit(Hash(S.Key, 0x6A2)))) + 512.0))) < 0.35;
					if ((bPaddy && Pl.Stage == SRape) || bRapeStrip)
					{
						P.ScaleZ = static_cast<float>(1.1 + 0.3 * U5);
						P.Tint = Tint(1.99, 1.6, 0.4); // (its flowers some 204, 173, 36; the tint is on the linear colour)
					}
					else if (bPaddy || bWinter || Month == 3)
					{
						// (winter wheat, a hand high)
						P.ScaleZ = static_cast<float>(0.4 + 0.2 * U5);
						P.Tint = Tint(0.75, 1.0 + 0.06 * U6, 0.8);
					}
					else
					{
						// (the vegetables, each strip its own green)
						const double U = Unit(Hash(Hash(S.Key, static_cast<uint64_t>(std::floor(S.Across / (2.5 + 2.0 * Unit(Hash(S.Key, 0x6A2)))) + 512.0)), 0x7E6));
						P.ScaleZ = static_cast<float>(0.6 + 0.5 * U5);
						P.Tint = U < 0.4 ? Tint(0.75, 1.05, 0.8) : U < 0.7 ? Tint(0.62, 0.9, 0.72) : Tint(0.9, 1.06, 0.8);
					}
					return true;
				}
				case CReed:
					P.Scale = static_cast<float>(0.8 + 0.5 * U4);
					P.ScaleZ = static_cast<float>(0.7 + 0.6 * U5);
					P.Tint = Green > 0.5 ? Tint(0.96, 1.0, 0.94) : Tint(1.12, 1.02, 0.86);
					return true;
				default: return false;
				}
			}

			void ClutterMesh(int K, LandField::BaseMesh& M) const override
			{
				M.Near = LandField::Mesh();
				Writer W(M.Near);
				switch (K)
				{
				case CRice:
					// a patch of rice 1.2 m square: four rows 0.3 m apart along its x, four hills to a row, each hill a
					// sheaf of blades fanning up and out (as grown: 0.75 m; the seedlings and the young rice by their
					// height); the rows' hills a little out of line, as hands plant them
					for (int R = 0; R < 4; ++R)
						for (int H = 0; H < 4; ++H)
						{
							const uint64_t Hs = Hash(0x51CE, static_cast<uint64_t>(R * 4 + H));
							const double X = -0.45 + 0.3 * H + 0.05 * (Unit(Hash(Hs, 1)) - 0.5), Y = -0.45 + 0.3 * R + 0.03 * (Unit(Hash(Hs, 2)) - 0.5);
							Tuft(W, X, Y, 5, 0.03, 0.55, 0.25, 0.14, 0.016, Hs, Rgb(86, 100, 44), Rgb(150, 160, 72)); // (between the green and the gold: its tint makes either)
						}
					LitUp(M.Near, 0);
					M.Paint = 2;
					M.FarFrom = 40.0f;
					break;
				case CStubble:
					// the cut hills: short straw stubs in the same rows, a little loose straw lying between
					for (int R = 0; R < 4; ++R)
						for (int H = 0; H < 4; ++H)
						{
							const uint64_t Hs = Hash(0x57BB, static_cast<uint64_t>(R * 4 + H));
							const double X = -0.45 + 0.3 * H + 0.05 * (Unit(Hash(Hs, 1)) - 0.5), Y = -0.45 + 0.3 * R + 0.03 * (Unit(Hash(Hs, 2)) - 0.5);
							Tuft(W, X, Y, 4, 0.025, 0.1, 0.06, 0.03, 0.014, Hs, Rgb(128, 112, 78), Rgb(178, 160, 112));
						}
					for (int B = 0; B < 5; ++B)
					{
						const double X = 1.0 * (Unit(Hash(0x57BC, B)) - 0.5), Y = 1.0 * (Unit(Hash(0x57BD, B)) - 0.5), A = 2.0 * Pi * Unit(Hash(0x57BE, B));
						W.Blade(X, Y, 0.01, X + 0.3 * std::cos(A), Y + 0.3 * std::sin(A), 0.03, 0.02, Rgb(170, 150, 104), Rgb(186, 168, 120));
					}
					LitUp(M.Near, 0);
					M.Paint = 2;
					M.FarFrom = 35.0f;
					break;
				case CBund:
				{
					// a length of a paddy's bank, 3 m along its x and some 0.3 m high: heaped earth, never level, dark where the
					// water laps it, grass thick along its crown and hanging down its sides (the art director, 06:57Z: not flat
					// dark boards). Under the snow: its flanks drifted white, its crown blown bare, dark dead grass and earth.
					const bool bSnow = SnowLying > 0.25;
					const Tone Dry = Mixed(Varied(Mud, 1.05, 0.0), Soil(), 0.5 + 0.4 * Red);
					// (in the green half of the year a bank is turf from its foot to its crown, a line trodden bare along its top: bare
					// red earth on its flanks read as rust between the plots)
					const Tone Crest = bSnow ? Rgb(98, 90, 72) : Mixed(Dry, Green > 0.5 ? Rgb(88, 104, 54) : Rgb(124, 120, 82), Green > 0.5 ? 0.62 : 0.5);
					const Tone Flank = bSnow ? Rgb(224, 228, 234) : Green > 0.5 ? Mixed(Dry, Rgb(74, 92, 46), 0.88) : Varied(Mixed(Dry, Rgb(116, 106, 84), 0.45), 0.86, 0.0);
					const Tone Foot = bSnow ? Rgb(230, 234, 240) : Green > 0.5 ? Varied(Mixed(Mud, Rgb(70, 84, 44), 0.72), 0.82, 0.0) : Varied(Dry, 0.62, 0.0);
					Bank(W, 1.55, 0.34, 0.27, 0.68, 0xB04D, Crest, Flank, Foot, true);
					const size_t Grass = M.Near.Points();
					// (so low a bank is lit by the whole sky: its side away from the sun is not the black of a cellar)
					for (size_t P = 0; P < Grass; ++P)
					{
						float* N = &M.Near.Normals[3 * P];
						const float Up = N[2] + 1.1f, Size = std::sqrt(N[0] * N[0] + N[1] * N[1] + Up * Up);
						N[0] /= Size;
						N[1] /= Size;
						N[2] = Up / Size;
					}
					const Tone TuftFoot = bSnow ? Rgb(112, 100, 78) : Rgb(70, 88, 42), TuftTip = bSnow ? Rgb(160, 146, 112) : Green > 0.5 ? Rgb(118, 136, 70) : Rgb(158, 150, 102);
					for (int T = 0; T < 18; ++T)
					{
						const uint64_t H = Hash(0xB0D, T);
						const double Across = 0.5 * (Unit(Hash(H, 21)) - 0.5), Lies = 0.25 * std::max(0.0, 1.0 - 9.0 * Across * Across);
						const size_t First = M.Near.Points();
						Tuft(W, -1.42 + 0.165 * T + 0.1 * Unit(Hash(H, 22)), Across, bSnow ? 3 : 7, 0.1, 0.14, 0.2, 0.15, 0.022, H, TuftFoot, TuftTip);
						for (size_t P = First; P < M.Near.Points(); ++P) M.Near.Positions[3 * P + 2] += static_cast<float>(Lies);
					}
					LitUp(M.Near, Grass);
					M.Paint = 2;
					M.FarFrom = 80.0f;
					break;
				}
				case CGrass:
					// a clump of sward: thirty-odd blades over some 0.6 m, a hand or two high
					Tuft(W, 0.0, 0.0, 34, 0.3, 0.08, 0.16, 0.08, 0.016, 0x6A55, Rgb(76, 92, 46), Rgb(122, 138, 74));
					LitUp(M.Near, 0);
					M.Paint = 2;
					M.FarFrom = 45.0f;
					break;
				case CCrop:
					// a crop's clump over some 0.4 m: two dozen narrow leaves (winter wheat, the vegetables' rows, the rape:
					// by its tint and height), a few seed heads standing over them
					Tuft(W, 0.0, 0.0, 24, 0.18, 0.22, 0.16, 0.1, 0.022, 0xC40B, Rgb(72, 96, 46), Rgb(124, 146, 74));
					for (int B = 0; B < 5; ++B)
					{
						const double A = 2.0 * Pi * Unit(Hash(0xC40C, B)), D = 0.12 * Unit(Hash(0xC40D, B));
						W.Bead(D * std::cos(A), D * std::sin(A), 0.36 + 0.08 * Unit(Hash(0xC40E, B)), 0.03, 0.05, Rgb(150, 140, 60), Rgb(112, 112, 56)); // (an ear, or the rape's flowers, by the tint)
					}
					LitUp(M.Near, 0);
					M.Paint = 2;
					M.FarFrom = 40.0f;
					break;
				case CReed:
					Tuft(W, 0.0, 0.0, 28, 0.22, 1.2, 0.8, 0.16, 0.02, 0x2EED, Rgb(86, 100, 58), Rgb(170, 160, 108));
					LitUp(M.Near, 0);
					M.Paint = 2;
					M.FarFrom = 60.0f;
					break;
				default: break;
				}
			}

			// ---------------------------------------------------------------- the kit

			const char* Folder() const override { return "Asia"; }
			const char* KitName(int K) const override
			{
				switch (K)
				{
				case KPine: return "HillPine";
				case KBamboo: return "Bamboo";
				case KWillow: return "Willow";
				case KHouse: return "ChinaHouse";
				case KYardHouse: return "Farmyard";
				case KThatch: return "ThatchHouse";
				case KTower: return "TieredTower";
				case KGrave: return "GraveMound";
				case KStack: return "StrawStack";
				case KOutcrop: return "RockOutcrop";
				case KBoulder: return "Boulder";
				case KBundLine: return SnowLying > 0.25 ? "BundSnow" : "BundLine";
				case KBundShort: return SnowLying > 0.25 ? "BundSnowShort" : "BundShort";
				case KCamphor: return bGroves ? "CamphorTree" : nullptr;
				case KMasson: return bGroves ? "MassonPine" : nullptr;
				case KShrub: return bGroves ? "HillShrub" : nullptr;
				default: return nullptr;
				}
			}
			bool KitBuilt(int K) const override { return K == KBundLine || K == KBundShort || (bGroves && K >= KCamphor && K <= KShrub); }
			void KitPlain(int K, LandField::BaseMesh& M) const override
			{
				if (K >= KCamphor && K <= KShrub) return; // (LandTree grows all of it)
				if (K != KBundLine && K != KBundShort)
				{
					Region::KitPlain(K, M);
					return;
				}
				// the bund's ridge as the grid seen from afar (the art director, 06:57Z: thin lines, as Normandy's hedge
				// lines, so the ground's points do not blur the plots' edges): near, rounded, a little inside the near
				// clutter's bunds laid over it; far, a plain ridge. Under the snow its flanks white, its crown dark.
				const bool bSnow = SnowLying > 0.25;
				const Tone Crest = bSnow ? Rgb(98, 90, 72) : Green > 0.5 ? Rgb(94, 112, 56) : Rgb(124, 120, 82);
				const Tone Flank = bSnow ? Rgb(224, 228, 234) : Green > 0.5 ? Rgb(84, 98, 52) : Rgb(112, 107, 76);
				const Tone Foot = bSnow ? Rgb(230, 234, 240) : Rgb(80, 74, 56);
				const double Half = 0.5 * (K == KBundLine ? BundLong : BundShort);
				M.Near = LandField::Mesh();
				M.Far = LandField::Mesh();
				{
					Writer W(M.Near);
					Bank(W, Half + 0.5, 0.8, 0.22, 0.46, 0xB04E, Crest, Flank, Foot, false);
					LitUp(M.Near, 0); // (grass from top to foot, which the sky lights on every side)
				}
				{
					Writer W(M.Far);
					Bank(W, Half + 0.4, 4.0, 0.32, 0.66, 0xB04F, Crest, Flank, Foot, false);
					LitUp(M.Far, 0);
				}
				M.FarFrom = 50.0f;
				M.Radius = static_cast<float>(Half);
				M.Height = 0.3f;
			}
			void KitLook(int K, LandField::BaseMesh& M) const override
			{
				auto Sight = [&M](float Mid, float Half, float Across, float Trunk) {
					M.bSight = true;
					M.SightMid = Mid;
					M.SightHalf = Half;
					M.SightAcross = Across;
					M.SightTrunk = Trunk;
				};
				switch (K)
				{
				case KPine:
					M.bTree = true;
					M.Paint = 1;
					M.FarFrom = 90.0f;
					Sight(0.72f, 0.28f, 0.7f, 0.35f);
					break;
				case KBamboo:
				{
					// (a clump is a fountain, not a spire: the art director, 06:57Z. Its upper culms bent out and down as they
					// arch, the head as wide as the clump's widest and feathery, the height kept)
					float Top = 0.1f;
					for (size_t P = 2; P < M.Near.Positions.size(); P += 3) Top = std::max(Top, M.Near.Positions[P]);
					for (LandField::Mesh* Each : { &M.Near, &M.Mid, &M.Far, &M.Cards, &M.Sprigs })
						for (size_t P = 0; P + 2 < Each->Positions.size(); P += 3)
						{
							const double X = Each->Positions[P], Y = Each->Positions[P + 1], Z = Each->Positions[P + 2];
							const double Up = std::clamp(Z / Top, 0.0, 1.2);
							const double Out = 1.0 + 0.9 * Smooth(0.45, 1.0, Up);
							const double R = std::hypot(X, Y) * Out;
							Each->Positions[P] = static_cast<float>(X * Out);
							Each->Positions[P + 1] = static_cast<float>(Y * Out);
							Each->Positions[P + 2] = static_cast<float>(Z - 0.16 * Top * Smooth(0.6, 1.0, Up) * Smooth(2.0, 9.0, R));
						}
					M.bTree = true;
					M.Paint = 1;
					M.FarFrom = 80.0f;
					Sight(0.55f, 0.45f, 0.9f, 0.2f);
					break;
				}
				case KBundLine:
				case KBundShort:
					M.FarFrom = 50.0f;
					break;
				case KCamphor:
					M.bTree = true;
					M.Paint = 1;
					M.FarFrom = 90.0f;
					Sight(0.58f, 0.42f, 0.85f, 0.35f);
					break;
				case KMasson:
					M.bTree = true;
					M.Paint = 1;
					M.FarFrom = 90.0f;
					Sight(0.68f, 0.32f, 0.7f, 0.3f);
					break;
				case KShrub:
					M.Paint = 1;
					M.FarFrom = 60.0f;
					break;
				case KWillow:
					M.bTree = true;
					M.Paint = 1;
					M.FarFrom = 70.0f;
					Sight(0.6f, 0.4f, 0.8f, 0.3f);
					break;
				case KHouse:
				case KYardHouse:
				case KThatch:
					M.FarFrom = 200.0f;
					Sight(0.5f, 0.5f, 0.85f, 0.0f);
					break;
				case KTower:
					M.FarFrom = 400.0f;
					Sight(0.5f, 0.5f, 0.6f, 0.0f);
					break;
				case KGrave:
					M.FarFrom = 120.0f;
					Sight(0.5f, 0.5f, 0.8f, 0.0f);
					break;
				case KStack:
					M.FarFrom = 120.0f;
					Sight(0.5f, 0.5f, 0.85f, 0.0f);
					break;
				case KOutcrop:
					M.FarFrom = 250.0f;
					Sight(0.5f, 0.5f, 0.8f, 0.0f);
					break;
				case KBoulder:
					M.FarFrom = 150.0f;
					Sight(0.5f, 0.5f, 0.85f, 0.0f);
					break;
				default: M.FarFrom = 90.0f; break;
				}
			}

			// ---------------------------------------------------------------- what stands on it

			void Sites(Host& H) override
			{
				double TX = 0.0, TY = 0.0, TR = 0.0;
				if (!H.Town(TX, TY, TR)) return;
				Rng R(H.Seed() ^ 0xA51A);
				int Built = 0, Yards = 0;
				// The village: houses close-packed in rows, every one facing south (the village turned a little as its
				// ground lies), a lane's width between the rows; one in six a mud house under thatch.
				const double Turn = R.Range(-0.18, 0.18), Ct = std::cos(Turn), St = std::sin(Turn);
				const double Reach = 0.85 * TR;
				for (double V = -Reach; V <= Reach; V += 12.5)
					for (double U = -Reach; U <= Reach; U += 13.6)
					{
						const double JU = R.Range(-1.2, 1.2), JV = R.Range(-1.0, 1.0), Gap = R.Next(), Kind = R.Next(), Yaw = R.Range(-0.06, 0.06);
						const double PU = U + JU, PV = V + JV;
						// (the village's edge ragged, its houses thinning out)
						const double Out = std::hypot(PU, PV) / Reach;
						if (Out > 1.0 || Gap < 0.12 + 0.55 * Smooth(0.55, 1.0, Out)) continue;
						const double X = TX + PU * Ct - PV * St, Y = TY + PU * St + PV * Ct;
						const bool bThatch = Kind < 0.16;
						if (H.House(KitOf(bThatch ? KThatch : KHouse), X, Y, Turn + Yaw, bThatch ? 10.2 : 12.2, bThatch ? 7.2 : 7.6)) ++Built;
					}
				// A walled farmyard or two at its edge: the house across the yard's north side, the yard to the south.
				// (where the rules lay farmyards, first: one to each yard's ground it fits)
				for (int K = 0; K < 240 && Yards < 5; ++K)
				{
					const double A = R.Range(0.0, 2.0 * Pi), D = R.Range(0.6 * TR, TR + 160.0), Yaw = R.Range(-0.08, 0.08);
					const double X = TX + D * std::cos(A), Y = TY + D * std::sin(A);
					const bool bYard = H.At(X, Y).Kind == KYard;
					if ((bYard || (K >= 160 && D < TR + 60.0)) && H.House(KitOf(KYardHouse), X, Y, Turn + Yaw, 21.4, 23.4)) ++Yards;
				}
				// The pagoda: on the highest free ground near the village, one village in two.
				if (R.Next() < 0.5)
				{
					double BestX = 0.0, BestY = 0.0, BestZ = -1e9;
					for (int K = 0; K < 60; ++K)
					{
						const double A = R.Range(0.0, 2.0 * Pi), D = R.Range(TR, TR + 220.0);
						const double X = TX + D * std::cos(A), Y = TY + D * std::sin(A);
						if (!H.Free(X, Y, 8.0)) continue;
						const double Z = H.Land(X, Y);
						if (Z > BestZ)
						{
							BestZ = Z;
							BestX = X;
							BestY = Y;
						}
					}
					if (BestZ > -1e8 && H.House(KitOf(KTower), BestX, BestY, Turn, 11.0, 11.0)) ++Built;
				}
				H.Tally(Built + Yards, 0, Yards);
			}

			static void Put(Host& H, LandField::Base B, double X, double Y, double Room, double Yaw, double Scale, double ScaleZ, LandField::Rgb8 Tn)
			{
				if (H.Free(X, Y, Room)) H.Plant(B, X, Y, Yaw, Scale, ScaleZ, Tn);
			}

			void Plants(Host& H) override
			{
				const double Bd = H.Band();
				constexpr double Cell = 8.0;
				const int NI = static_cast<int>(std::ceil((H.Width() + 2.0 * Bd) / Cell)), NJ = static_cast<int>(std::ceil((H.Depth() + 2.0 * Bd) / Cell));
				const uint64_t Key0 = H.Seed() ^ 0xA5A7;
				double TX = 0.0, TY = 0.0, TR = 0.0;
				const bool bTown = H.Town(TX, TY, TR);
				const bool bStacks = Month >= 9 || Month <= 3;
				for (int J = 0; J < NJ; ++J)
					for (int I = 0; I < NI; ++I)
					{
						Rng R(Hash(Key0, static_cast<uint64_t>(I), static_cast<uint64_t>(J)));
						const double X0 = -Bd + I * Cell, Y0 = -Bd + J * Cell;
						const double JX = R.Next(), JY = R.Next();
						const double X = X0 + JX * Cell, Y = Y0 + JY * Cell;
						const Spot S = H.At(X, Y);
						if (S.Kind == KWater || S.Kind == KLane) continue;
						// (every draw in a statement of its own, in a set order: g++ and clang take a call's arguments in
						// different orders)
						const double Keep = R.Next(), Yaw = R.Range(0.0, 2.0 * Pi), Sc = R.Range(0.8, 1.2), Sz = R.Range(0.85, 1.15), Lf = R.Range(0.9, 1.1);
						const LandField::Rgb8 Leaf = Tint(Lf, Lf, Lf);
						// (bamboo round the villages: a grove in every lee)
						const double Village = bTown ? Smooth(TR + 260.0, TR + 40.0, std::hypot(X - TX, Y - TY)) : 0.0;
						// a bamboo grove: three to six clumps close together, never one alone
						auto Grove = [&](double GX, double GY) {
							const int Clumps = 3 + R.Below(4);
							for (int C = 0; C < Clumps; ++C)
							{
								// (the clumps touching, one soft mound beside the village: the art director, 06:57Z)
								const double A = R.Range(0.0, 2.0 * Pi), D = R.Range(0.0, 3.5), GYaw = R.Range(0.0, 2.0 * Pi), GS = R.Range(0.6, 0.8), GZ = R.Range(0.8, 1.05);
								Put(H, KitOf(KBamboo), GX + D * std::cos(A), GY + D * std::sin(A), 2.5, GYaw, GS, GZ, Leaf);
							}
						};
						// under the trees and out over their edge: scrub from knee to head high, more of it where the light comes in
						auto Scrub = [&](double Share, int Most) {
							for (int C = 0; C < Most; ++C)
							{
								const double On = R.Next(), GX = X0 + R.Next() * Cell, GY = Y0 + R.Next() * Cell, GYaw = R.Range(0.0, 2.0 * Pi), GS = R.Range(0.55, 1.25), GZ = GS * R.Range(0.6, 1.0), GL = R.Range(0.84, 1.1);
								if (On < Share && H.At(GX, GY).Kind == S.Kind) Put(H, KitOf(KShrub), GX, GY, 0.8, GYaw, GS, GZ, Tint(GL, GL, GL));
							}
						};
						// a grove tree: the broadleaves of every age, the pines in stands of their own
						auto Wood = [&](double Pines, double Room) {
							const double Own = R.Next(), Age = R.Next();
							if (Own < Pines) Put(H, KitOf(KMasson), X, Y, Room, Yaw, 0.72 + 0.4 * Age, (0.72 + 0.4 * Age) * Sz, Leaf);
							else Put(H, KitOf(KCamphor), X, Y, Room, Yaw, 0.5 + 0.62 * Age, (0.5 + 0.62 * Age) * Sz, Tint(Lf, Lf * R.Range(0.96, 1.04), Lf));
						};
						if (bGroves && (S.Kind == KWoods || (S.Kind == KRough && S.Crop == Hill) || S.Kind == KVillage || S.Kind == KYard))
						{
							if (S.Kind == KWoods)
							{
								const double Stand = Fbm(X, Y, 170.0, 2, Seed ^ 0xA54);
								int Rim = 0;
								for (int D = 0; D < 4; ++D) Rim += H.At(X + (D == 0 ? 11.0 : D == 1 ? -11.0 : 0.0), Y + (D == 2 ? 11.0 : D == 3 ? -11.0 : 0.0)).Kind != KWoods ? 1 : 0;
								if (Rim > 0 && Keep < 0.05 + 0.1 * Village) Grove(X, Y);
								else if (Keep < 0.72) Wood(Smooth(0.0, 0.22, Stand) * (1.0 - Village), 1.6);
								Scrub(Rim > 0 ? 0.8 : 0.42, Rim > 0 ? 3 : 2);
							}
							else if (S.Kind == KRough)
							{
								if (Keep < 0.07) Wood(0.7, 1.6);
								else if (Keep < 0.085) Put(H, KitOf(KOutcrop), X, Y, 4.0, Yaw, 0.6 + 0.6 * (Sc - 0.8), Sz, Tint(1.0, 1.0, 1.0));
								else if (Keep < 0.11) Put(H, KitOf(KBoulder), X, Y, 1.5, Yaw, Sc, Sz, Tint(1.0, 1.0, 1.0));
								Scrub(0.3, 1);
							}
							else if (Keep < 0.012) Grove(X, Y);
							else if (Keep < 0.03) Put(H, KitOf(KWillow), X, Y, 1.5, Yaw, Sc, Sz, Leaf);
							else if (Keep < 0.06) Wood(0.0, 2.2);
							else if (bStacks && Keep < 0.2) Put(H, KitOf(KStack), X, Y, 1.6, Yaw, Sc, Sz, Tint(1.0, 1.0, 1.0));
							continue;
						}
						switch (S.Kind)
						{
						case KWoods:
							if (Keep < 0.34 - 0.2 * Village) Put(H, KitOf(KPine), X, Y, 1.5, Yaw, Sc, Sz, Leaf);
							else if (Keep < 0.34 - 0.2 * Village + 0.03 * Village) Grove(X, Y);
							break;
						case KRough:
							if (S.Crop == Hill)
							{
								if (Keep < 0.06) Put(H, KitOf(KPine), X, Y, 1.5, Yaw, Sc, Sz, Leaf);
								else if (Keep < 0.075) Put(H, KitOf(KOutcrop), X, Y, 4.0, Yaw, 0.6 + 0.6 * (Sc - 0.8), Sz, Tint(1.0, 1.0, 1.0));
								else if (Keep < 0.1) Put(H, KitOf(KBoulder), X, Y, 1.5, Yaw, Sc, Sz, Tint(1.0, 1.0, 1.0));
							}
							else if (Keep < 0.006) Put(H, KitOf(KGrave), X, Y, 1.8, Yaw, Sc, Sz, Tint(1.0, 1.0, 1.0));
							break;
						case KVillage:
						case KYard:
							if (Keep < 0.012) Grove(X, Y);
							else if (Keep < 0.06) Put(H, KitOf(KWillow), X, Y, 1.5, Yaw, Sc, Sz, Leaf);
							else if (bStacks && Keep < 0.2) Put(H, KitOf(KStack), X, Y, 1.6, Yaw, Sc, Sz, Tint(1.0, 1.0, 1.0));
							break;
						case KMarsh:
							if (Keep < 0.03) Put(H, KitOf(KWillow), X, Y, 1.5, Yaw, Sc, Sz, Leaf);
							break;
						default:
						{
							// the open ground and the fields: graves in their family groups, willows along the tracks, bamboo near
							// the village, straw stacks on the paddies' edges after the harvest
							const bool bOpen = S.Kind == KOpen;
							if (Keep < (bOpen ? 0.004 : 0.0012))
							{
								const int Graves = 2 + R.Below(4);
								for (int G = 0; G < Graves; ++G)
								{
									const double A = R.Range(0.0, 2.0 * Pi), D = R.Range(0.0, 5.0), GS = R.Range(0.8, 1.25), GY = R.Range(-0.3, 0.3);
									Put(H, KitOf(KGrave), X + D * std::cos(A), Y + D * std::sin(A), 1.6, GY, GS, GS, Tint(1.0, 1.0, 1.0));
								}
							}
							else if (Keep < 0.006 + 0.03 * Smooth(8.0, 3.0, S.Lane)) Put(H, KitOf(KWillow), X, Y, 1.5, Yaw, Sc, Sz, Leaf);
							else if (bOpen && Keep < 0.0065 + 0.006 * Village) Grove(X, Y);
							else if (bStacks && S.Crop == Paddy && S.Edge < 3.0 && Keep < 0.09) Put(H, KitOf(KStack), X, Y, 1.6, Yaw, Sc, Sz, Tint(1.0, 1.0, 1.0));
							break;
						}
						}
					}
				Bunds(H);
			}

			/**
			 * The bunds as ridges in their lines over the whole field, so the grid reads from afar where the clutter's bunds
			 * (round the eye) are not laid: each paddy parcel's lattice walked out from its middle along each of its lines, a
			 * 16 m length where the whole of it lies in the parcel, a 6 m one at the ends.
			 */
			void Bunds(Host& H)
			{
				std::unordered_set<uint64_t> Seen;
				const double Bd = H.Band();
				const LandField::Rgb8 Plain = Tint(1.0, 1.0, 1.0);
				for (double Y0 = -Bd + 10.0; Y0 < H.Depth() + Bd; Y0 += 20.0)
					for (double X0 = -Bd + 10.0; X0 < H.Width() + Bd; X0 += 20.0)
					{
						const Spot S = H.At(X0, Y0);
						if (S.Crop != Paddy || (S.Kind != KField && S.Kind != KOpen) || !Seen.insert(S.Key).second) continue;
						const Lattice Lt = LatticeOf(S.Key);
						const double Ca = std::cos(S.Angle), Sa = std::sin(S.Angle);
						const double MX = X0 - S.Along * Ca + S.Across * Sa, MY = Y0 - S.Along * Sa - S.Across * Ca;
						const double Reach = 1.6 * std::sqrt(std::max(S.Area, 400.0));
						const uint64_t Parcel = S.Key;
						auto In = [&H, Parcel](double X, double Y) {
							const Spot Q = H.At(X, Y);
							return Q.Key == Parcel && Q.Crop == Paddy && Q.Kind != KLane && Q.Edge > 0.6;
						};
						// (one line: At its place across the lines' direction, bAcross where it runs across the grain)
						auto Line = [&](bool bAcross, double At) {
							const double DX = bAcross ? -Sa : Ca, DY = bAcross ? Ca : Sa;
							const double OX = MX + (bAcross ? At * Ca : -At * Sa), OY = MY + (bAcross ? At * Sa : At * Ca);
							const double Yaw = std::atan2(DY, DX);
							for (const double Dir : { 1.0, -1.0 })
							{
								int Miss = 0;
								for (double T = Dir > 0.0 ? 0.0 : -BundLong; std::fabs(T) < Reach && Miss < 2; T += Dir * BundLong)
								{
									const double CX = OX + DX * T, CY = OY + DY * T;
									const bool bMid = In(CX, CY);
									const bool bA = In(CX - DX * 0.5 * BundLong, CY - DY * 0.5 * BundLong), bB = In(CX + DX * 0.5 * BundLong, CY + DY * 0.5 * BundLong);
									if (!bMid && !bA && !bB)
									{
										++Miss;
										continue;
									}
									Miss = 0;
									if (bMid && bA && bB)
									{
										if (H.Free(CX, CY, 0.4, true)) H.Plant(KitOf(KBundLine), CX, CY, Yaw, 1.0, 1.0, Plain);
										continue;
									}
									// (a line's end: the 6 m lengths that lie in the parcel)
									for (const double Off : { -5.0, 0.0, 5.0 })
									{
										const double SX = CX + DX * Off, SY = CY + DY * Off;
										if (In(SX - DX * 0.5 * BundShort, SY - DY * 0.5 * BundShort) && In(SX + DX * 0.5 * BundShort, SY + DY * 0.5 * BundShort) && H.Free(SX, SY, 0.4, true))
											H.Plant(KitOf(KBundShort), SX, SY, Yaw, 1.0, 1.0, Plain);
									}
								}
							}
						};
						for (int K = static_cast<int>(std::ceil(-Reach / Lt.L + Lt.OffA)); K <= static_cast<int>(std::floor(Reach / Lt.L + Lt.OffA)); ++K)
							Line(true, (K - Lt.OffA) * Lt.L);
						for (int K = static_cast<int>(std::ceil(-Reach / Lt.W + Lt.OffB)); K <= static_cast<int>(std::floor(Reach / Lt.W + Lt.OffB)); ++K)
							Line(false, (K - Lt.OffB) * Lt.W);
					}
			}

			int Fx(const std::string& Ground, int Else) const override
			{
				// (a shell in a flooded or a wet paddy throws up water and mud)
				if ((Ground == "field" || Ground == "fields" || Ground == "paddy") && Month >= 4 && Month <= 9) return 4;
				if (Ground == "rough" || Ground == "rock") return 7;
				return Else;
			}
			const char* Earth() const override { return Red > 0.5 ? "laterite" : "loam"; }

		private:
			int Month = 7;
			bool bGroves = false; // its woods as they grow there ("filmtrees"): camphor and pine, bamboo and scrub, not pines alone
			bool bWinter = false, bRape = false, bLate = false, bDelta = false;
			double Green = 1.0, Red = 0.0, MeanZ = 0.0, SnowLying = 0.0;
		};
	}

	std::unique_ptr<Region> MakeAsia(const LandField::Field& F, uint64_t S) { return std::make_unique<Asia>(F, S); }
}
