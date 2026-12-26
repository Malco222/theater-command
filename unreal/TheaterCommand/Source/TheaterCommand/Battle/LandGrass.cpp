#include "Battle/LandGrass.h"

#include "Battle/LandGrassCuts.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace LandGrass
{
	namespace
	{
		using LandField::Base;
		using LandField::BaseMesh;
		using LandField::Mesh;
		using LandField::Rgb8;

		constexpr double GrassPi = 3.14159265358979323846;

		uint64_t Stir(uint64_t H)
		{
			H ^= H >> 33;
			H *= 0xFF51AFD7ED558CCDull;
			H ^= H >> 33;
			H *= 0xC4CEB9FE1A85EC53ull;
			H ^= H >> 33;
			return H;
		}

		/** A stream of numbers from a seed: the same clump every time. */
		struct Dice
		{
			uint64_t State;
			explicit Dice(uint64_t Seed) : State(Stir(Seed + 0x6A55ull)) {}
			double Next()
			{
				State += 0x9E3779B97F4A7C15ull;
				return static_cast<double>(Stir(State) >> 11) / 9007199254740992.0;
			}
			double Range(double Lo, double Hi) { return Lo + (Hi - Lo) * Next(); }
		};

		struct Vec
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
			Vec operator+(const Vec& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; }
			Vec operator-(const Vec& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; }
			Vec operator*(double S) const { return { X * S, Y * S, Z * S }; }
		};
		double Dot(const Vec& A, const Vec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		Vec Cross(const Vec& A, const Vec& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
		Vec Way(const Vec& A, const Vec& Else)
		{
			const double L = std::sqrt(Dot(A, A));
			return L > 1e-9 ? A * (1.0 / L) : Else;
		}

		/** A colour as painted (sRGB, 0 to 255). */
		struct Paint
		{
			double R = 0.0, G = 0.0, B = 0.0;
		};
		Paint Times(const Paint& C, double K) { return { C.R * K, C.G * K, C.B * K }; }
		Paint Blend(const Paint& A, const Paint& B, double T) { return { A.R + (B.R - A.R) * T, A.G + (B.G - A.G) * T, A.B + (B.B - A.B) * T }; }
		Rgb8 Bytes(const Paint& C)
		{
			auto Byte = [](double V) { return static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(V)), 0, 255)); };
			return Rgb8{ Byte(C.R), Byte(C.G), Byte(C.B) };
		}

		uint32_t Put(Mesh& M, const Vec& P, const Vec& N, const Paint& C)
		{
			M.Positions.insert(M.Positions.end(), { static_cast<float>(P.X), static_cast<float>(P.Y), static_cast<float>(P.Z) });
			M.Normals.insert(M.Normals.end(), { static_cast<float>(N.X), static_cast<float>(N.Y), static_cast<float>(N.Z) });
			M.Colours.push_back(Bytes(C));
			return static_cast<uint32_t>(M.Colours.size() - 1);
		}
		Vec PointOf(const Mesh& M, uint32_t K) { return { M.Positions[3 * K], M.Positions[3 * K + 1], M.Positions[3 * K + 2] }; }
		/** A triangle turned to face Out. */
		void Facing(Mesh& M, uint32_t A, uint32_t B, uint32_t C, const Vec& Out)
		{
			const Vec Pa = PointOf(M, A);
			const bool bTurned = Dot(Cross(PointOf(M, B) - Pa, PointOf(M, C) - Pa), Out) < 0.0;
			M.Triangles.insert(M.Triangles.end(), { A, bTurned ? C : B, bTurned ? B : C });
		}

		// ------------------------------------------------------------------ the picture

		/** A cell of the grass's picture: its place (px of 2,048), the empty px over its blades and its metres across. As
		 * make_grass_textures.py's CELLS: keep the two alike. */
		struct Cell
		{
			double Left, Top, Wide, High, Across;
			double Tall() const { return High * Across / Wide; }
		};
		constexpr double PictureSide = 2048.0;
		constexpr Cell CornA{ 0, 0, 1024, 768, 1.40 }, CornB{ 1024, 0, 1024, 768, 1.40 };
		constexpr Cell TallA{ 0, 768, 512, 512, 1.00 }, TallB{ 512, 768, 512, 512, 1.00 };
		constexpr Cell Feather{ 1024, 768, 512, 512, 0.90 }, Weeds{ 1536, 768, 512, 512, 1.00 };
		constexpr Cell ShortA{ 0, 1280, 1024, 384, 1.15 }, ShortB{ 1024, 1280, 1024, 384, 1.15 };
		constexpr Cell SwardA{ 0, 1664, 1024, 192, 0.85 }, SwardB{ 0, 1856, 1024, 192, 0.85 };
		constexpr Cell Flowers{ 1024, 1664, 1024, 384, 1.15 };
		/** A hill of rice, the sheaf of blades that fans up out of one root: the middle of either tall clump. */
		constexpr Cell HillA{ 132, 866, 252, 414, 0.42 }, HillB{ 640, 866, 252, 414, 0.42 };
		/** The paint of a card that carries the flowers' cell, whose picture holds their colours. */
		constexpr Paint FlowerPaint{ 186, 186, 186 };
		/** The corn's cells are darker numbers than the rest (the ears would clip): their paint is this much the brighter. */
		constexpr double CornLift = 1.17;

		/**
		 * A slab of the field: a standing card with a cell's picture, its roots Sunk under the ground at (X, Y), turned
		 * Yaw, W and H times its size, its top leaning Lean metres out of its plane (bent over in its upper half where
		 * Bends is 2). Its middle stands Bow metres out of the line between its ends, so that its foot is no ruler's edge
		 * on the ground. Drawn from both sides, each side lit from the sky and a little from where it faces.
		 */
		void Card(Mesh& M, const Cell& C, double X, double Y, double Yaw, double W, double H, double Lean, int Bends, const Paint& Colour, bool bFlip, double Bow = 0.0)
		{
			const Vec Along{ std::cos(Yaw), std::sin(Yaw), 0 }, Face{ -std::sin(Yaw), std::cos(Yaw), 0 };
			// (no deeper than the first few roots: the picture's clump has a ragged lower edge, and a card sunk past it stands
			// on the ground's own line, as straight as a ruler)
			const double Half = 0.5 * C.Across * W, Tall = C.Tall() * H, Sunk = std::clamp(0.06 * Tall, 0.01, 0.035);
			// (a pixel in from the cell's edges, so that no neighbour shows along a card's side)
			const double U0 = (C.Left + 1.5) / PictureSide, U1 = (C.Left + C.Wide - 1.5) / PictureSide;
			const double V0 = (C.Top + 1.5) / PictureSide, V1 = (C.Top + C.High - 1.5) / PictureSide;
			const int Folds = Bow != 0.0 ? 2 : 1, Row = Folds + 1;
			for (int Side = 0; Side < 2; ++Side)
			{
				const Vec Out = Side == 0 ? Face : Face * -1.0;
				const uint32_t First = static_cast<uint32_t>(M.Points());
				for (int K = 0; K <= Bends; ++K)
				{
					const double T = static_cast<double>(K) / Bends;
					const Vec Mid = Vec{ X, Y, 0 } + Face * (Lean * T * T) + Vec{ 0, 0, Tall * T - Sunk };
					for (int End = 0; End <= Folds; ++End)
					{
						const double Way1 = 2.0 * End / Folds - 1.0, Off = Bow * (0.5 - std::abs(Way1));
						const Vec N = Way(Vec{ 0, 0, 1 } + (Out + Along * (Way1 * (Side == 0 ? Bow : -Bow) / Half)) * 0.45, { 0, 0, 1 });
						Put(M, Mid + Along * (Way1 * Half) + Face * Off, N, Colour);
						const double U = 0.5 * (U0 + U1) + (bFlip ? -0.5 : 0.5) * (U1 - U0) * Way1;
						M.Uvs.push_back(static_cast<float>(U));
						M.Uvs.push_back(static_cast<float>(V1 + (V0 - V1) * T));
					}
				}
				for (int K = 0; K < Bends; ++K)
				{
					for (int End = 0; End < Folds; ++End)
					{
						const uint32_t A = First + static_cast<uint32_t>(Row * K + End), B = A + static_cast<uint32_t>(Row);
						Facing(M, A, A + 1, B + 1, Out);
						Facing(M, A, B + 1, B, Out);
					}
				}
			}
		}

		// ------------------------------------------------------------------ the solid blades

		/** A blade, a stalk or a row of spikelets: a strip through Spine, Half wide either side of it along Across; both
		 * its faces, lit as LandField's Strip lights them. */
		void Ribbon(Mesh& M, const std::vector<Vec>& Spine, const std::vector<double>& Half, const Vec& Across, const Paint& Foot, const Paint& Tip)
		{
			const Vec Face = Way(Cross(Across, Spine.back() - Spine.front()), { 1, 0, 0 });
			for (int Side = 0; Side < 2; ++Side)
			{
				const Vec Out = Side == 0 ? Face : Face * -1.0;
				const Vec N = Way(Out + Vec{ 0, 0, 1.2 }, { 0, 0, 1 });
				const uint32_t First = static_cast<uint32_t>(M.Points());
				for (size_t K = 0; K < Spine.size(); ++K)
				{
					const Paint C = Blend(Foot, Tip, static_cast<double>(K) / static_cast<double>(Spine.size() - 1));
					Put(M, Spine[K] - Across * Half[K], N, C);
					Put(M, Spine[K] + Across * Half[K], N, C);
				}
				for (size_t K = 0; K + 1 < Spine.size(); ++K)
				{
					const uint32_t A = First + 2 * static_cast<uint32_t>(K);
					Facing(M, A, A + 1, A + 3, Out);
					if (Half[K + 1] > 1e-4) Facing(M, A, A + 3, A + 2, Out);
				}
			}
		}

		/** A few solid blades that arch out from the clump's middle, Count of them, Lo to Hi metres long; bShort: the turf's,
		 * a bend fewer. */
		void Arching(Mesh& M, Dice& R, int Count, double Spread, double Lo, double Hi, double Half, const Paint& Foot, const Paint& Tip, bool bShort = false)
		{
			for (int K = 0; K < Count; ++K)
			{
				const double A = 2.0 * GrassPi * (K + R.Range(0.1, 0.9)) / Count, Off = Spread * std::sqrt(R.Next()), Long = R.Range(Lo, Hi);
				const Vec Out{ std::cos(A), std::sin(A), 0 };
				const Vec Root = Out * Off + Vec{ 0, 0, -0.01 };
				const double Fall = R.Range(0.35, 0.7);
				const double L = R.Range(0.88, 1.12);
				if (bShort)
				{
					Ribbon(M, { Root, Root + Out * (0.25 * Long) + Vec{ 0, 0, 0.65 * Long }, Root + Out * (0.7 * Long) + Vec{ 0, 0, (0.95 - 0.4 * Fall) * Long } }, { Half, 0.8 * Half, 0.0 }, { -Out.Y, Out.X, 0 }, Times(Foot, L),
						Times(Tip, L));
					continue;
				}
				Ribbon(M, { Root, Root + Out * (0.12 * Long) + Vec{ 0, 0, 0.5 * Long }, Root + Out * (0.38 * Long) + Vec{ 0, 0, 0.82 * Long }, Root + Out * (0.75 * Long) + Vec{ 0, 0, (0.95 - 0.4 * Fall) * Long } },
					   { Half, 0.9 * Half, 0.6 * Half, 0.0 }, { -Out.Y, Out.X, 0 }, Times(Foot, L), Times(Tip, L));
			}
		}

		/**
		 * An ear of ripe wheat from its Neck, Long metres, nodding over toward Nod by as much as Bow (0 upright, 1 hanging
		 * level): two rows of plump spikelets set alternately either side of it, each a kite that stands a little out from
		 * the ear, pale at its tip and dark where it is tucked in, the rows turned a quarter round from one another now and
		 * then so that it has a body from any side; a few short awns at its end.
		 */
		void Ear(Mesh& M, Dice& R, const Vec& Neck, const Vec& Nod, double Long, double Bow, const Paint& Of, int Spikelets)
		{
			const Vec Side0{ -Nod.Y, Nod.X, 0 };
			Vec At = Neck, Dir{ 0, 0, 1 };
			const double Step = Long / Spikelets, Turn = R.Range(0.0, GrassPi);
			for (int K = 0; K < Spikelets; ++K)
			{
				const double T = (K + 0.5) / Spikelets;
				const double Over = Bow * GrassPi * 0.5 * (0.35 + 0.65 * T);
				Dir = Nod * std::sin(Over) + Vec{ 0, 0, std::cos(Over) };
				const Vec Front = Way(Cross(Dir, Side0), Nod);
				// (the two rows, and every third spikelet out of the ear's face)
				const double Way0 = Turn + (K % 2 == 0 ? 0.0 : GrassPi) + (K % 3 == 2 ? 0.5 * GrassPi : 0.0);
				const Vec Off = Side0 * std::cos(Way0) + Front * std::sin(Way0);
				const Vec Across = Way(Cross(Dir, Off), Side0);
				const double Fat = 0.8 + 0.35 * std::sin(GrassPi * std::min(1.0, 0.12 + T)), L = R.Range(0.94, 1.06);
				const Vec Foot = At + Off * 0.0006, Belly = At + Off * (0.0042 * Fat) + Dir * (0.9 * Step), Tip = At + Off * (0.0048 * Fat) + Dir * (1.9 * Step);
				// (broad side out, and seen from its side too: the kite lies between the ear's face and its flank)
				const Vec Broad = Way(Across + Off * 0.75, Across);
				Ribbon(M, { Foot, Belly, Tip }, { 0.0016, 0.0042 * Fat, 0.0 }, Broad, Times(Of, 0.62 * L), Times(Of, 1.2 * L));
				At = At + Dir * Step;
			}
			for (int K = 0; K < 3; ++K)
			{
				const Vec Awn = Way(Dir + Side0 * (0.28 * (K - 1)) + Vec{ 0, 0, R.Range(-0.1, 0.25) }, Dir);
				Ribbon(M, { At, At + Awn * R.Range(0.02, 0.032) }, { 0.0009, 0.0 }, Side0, Of, Times(Of, 1.1));
			}
		}

		void Stalk(Mesh& M, Dice& R, const Vec& Root, double High, const Vec& Lean, double Half, const Paint& Soil, const Paint& Green, const Paint& Straw, double Bow, int Spikelets)
		{
			const double A = R.Range(0.0, 2.0 * GrassPi);
			const Vec Across{ std::cos(A), std::sin(A), 0 };
			const Vec Mid = Root + Lean * 0.3 + Vec{ 0, 0, 0.5 * High }, Neck = Root + Lean + Vec{ 0, 0, High };
			Ribbon(M, { Root, Root + Lean * 0.08 + Vec{ 0, 0, 0.25 * High }, Mid }, { Half, 0.95 * Half, 0.9 * Half }, Across, Soil, Green);
			Ribbon(M, { Mid, Root + Lean * 0.65 + Vec{ 0, 0, 0.78 * High }, Neck }, { 0.9 * Half, 0.85 * Half, 0.8 * Half }, Across, Green, Straw);
			// (the ears of a field nod much one way, with the wind it ripened in, each a little its own)
			const double Turn = std::atan2(Lean.Y, Lean.X) + R.Range(-1.0, 1.0);
			Ear(M, R, Neck, { std::cos(Turn), std::sin(Turn), 0 }, R.Range(0.075, 0.1), Bow, Times(Straw, 1.06), Spikelets);
		}

		/** How far a grass card's middle stands out of line: about Off metres, either way. */
		double Bowed(Dice& R, double Off)
		{
			const double By = Off * R.Range(0.7, 1.3);
			return R.Next() < 0.5 ? By : -By;
		}

		/** Where the cards of a clump stand: round its middle, each turned some way of its own off the round, so that from
		 * above a clump is neither a star nor a pen. */
		template <class Lay>
		void Round(Dice& R, int Count, double Off, Lay&& One)
		{
			const double Turn = R.Range(0.0, 2.0 * GrassPi);
			for (int K = 0; K < Count; ++K)
			{
				const double A = Turn + 2.0 * GrassPi * K / Count + R.Range(-0.35, 0.35), D = Off * R.Range(0.7, 1.3);
				One(K, D * std::cos(A), D * std::sin(A), A + 0.5 * GrassPi + R.Range(-0.8, 0.8));
			}
		}

		// ------------------------------------------------------------------ the kinds

		constexpr Paint DeadStraw{ 150, 138, 104 };

		/** What stands out of the snow: one bunch of dead blades from one foot, fine and mostly upright, a third of them
		 * broken over, High metres tall. No slabs: a meadow's lie across one another in the open, and a lone clump of them
		 * on white ground is a cross of straw. */
		void Winter(Mesh& M, Dice& R, double High, const Paint& Of, int Count = 30)
		{
			for (int K = 0; K < Count; ++K)
			{
				const double A = 2.0 * GrassPi * (K * 0.382 + R.Range(0.0, 0.2)), Off = (0.04 + 0.13 * High) * std::sqrt(R.Next()), Long = High * R.Range(0.62, 1.0);
				const bool bBroken = K % 3 == 2;
				const Vec Lean{ std::cos(A), std::sin(A), 0 };
				const double Reach = Long * (bBroken ? R.Range(0.45, 0.7) : R.Range(0.08, 0.38)), Rise = Long * (bBroken ? R.Range(0.5, 0.7) : 0.97);
				const Vec Root = Lean * Off + Vec{ 0, 0, -0.01 };
				const double Turn = A + R.Range(-1.2, 1.2), Half = 0.0032 + 0.002 * High, L = R.Range(0.82, 1.14);
				Ribbon(M, { Root, Root + Lean * (0.3 * Reach) + Vec{ 0, 0, 0.6 * Long }, Root + Lean * Reach + Vec{ 0, 0, Rise } }, { Half, 0.85 * Half, 0.0 }, { -std::sin(Turn), std::cos(Turn), 0 }, Times(Of, 0.6 * L), Times(Of, 1.08 * L));
			}
		}

		void MakeTuft(BaseMesh& Out, Dice& R, const Where& Here)
		{
			if (Here.bSnow) return Winter(Out.Near, R, 0.42, DeadStraw);
			const Paint Of = Here.bSteppe ? Paint{ 122, 120, 72 } : Paint{ 100, 112, 62 };
			Arching(Out.Near, R, 4, 0.22, 0.2, 0.36, 0.005, Times(Of, 0.62), Times(Of, 1.12));
			Round(R, 4, 0.2, [&](int K, double X, double Y, double Yaw) {
				Card(Out.Cards, K % 2 == 0 ? ShortA : ShortB, X, Y, Yaw, R.Range(0.65, 0.95), R.Range(0.8, 1.0), R.Range(0.03, 0.1), 1, Times(Of, R.Range(0.92, 1.08)), R.Next() < 0.5, Bowed(R, 0.13));
			});
		}

		void MakeTall(BaseMesh& Out, Dice& R, const Where& Here)
		{
			if (Here.bSnow) return Winter(Out.Near, R, 0.9, DeadStraw);
			const Paint Green{ 108, 118, 66 }, Buff{ 146, 136, 88 };
			const Paint Of = Here.bSteppe ? Buff : Green;
			Arching(Out.Near, R, 4, 0.25, 0.45, 0.75, 0.0055, Times(Of, 0.6), Times(Of, 1.1));
			Round(R, 3, 0.24, [&](int K, double X, double Y, double Yaw) {
				const Cell& C = Here.bSteppe ? (K == 2 ? TallB : Feather) : K == 0 ? TallA : K == 1 ? TallB : Weeds;
				const Paint Own = Here.bSteppe && K == 2 ? Blend(Buff, Green, 0.4) : Of;
				Card(Out.Cards, C, X, Y, Yaw, R.Range(0.95, 1.15), R.Range(0.86, 1.0), R.Range(0.06, 0.2), 2, Times(Own, R.Range(0.92, 1.08)), R.Next() < 0.5, Bowed(R, 0.13));
			});
		}

		/** (painted warm, as the field's corn is: the grade drains it) */
		constexpr Paint Ripe{ 196, 150, 60 }, RipeFoot{ 139, 118, 44 };

		void MakeWheat(BaseMesh& Out, Dice& R)
		{
			// (a few dry leaves among the slabs, for the lens above it; the stalks with their ears in the round are MakeStalks')
			Arching(Out.Near, R, 5, 0.45, 0.5, 0.78, 0.0045, Times(RipeFoot, 0.8), Times(Ripe, 0.95));
			// (slabs that reach past one another every way, not round a middle: from above a bundle shows no edge of its own,
			// where a ring of them stood on the field like a cushion)
			const double Turn = R.Range(0.0, 2.0 * GrassPi);
			for (int K = 0; K < 3; ++K)
			{
				const double A = Turn + 2.0 * GrassPi * K / 3.0 + R.Range(-0.35, 0.35), D = R.Range(0.3, 0.55);
				Card(Out.Cards, K % 2 == 0 ? CornA : CornB, D * std::cos(A), D * std::sin(A), A + R.Range(-0.5, 0.5), R.Range(1.0, 1.2), R.Range(0.92, 1.0), R.Range(0.05, 0.14), 2,
					Times(Ripe, CornLift * R.Range(0.93, 1.06)), R.Next() < 0.5);
			}
		}

		/** The same corn stalk by stalk, for the lens down among it. */
		void MakeStalks(BaseMesh& Out, Dice& R)
		{
			const Vec Wind{ 0.07, 0.025, 0 };
			Mesh& M = Out.Near;
			for (int K = 0; K < 40; ++K)
			{
				const double A = R.Range(0.0, 2.0 * GrassPi), D = 0.42 * std::sqrt(R.Next()), L = R.Range(0.86, 1.12), High = R.Range(0.84, 1.0);
				const Vec Root{ D * std::cos(A), D * std::sin(A), 0 };
				const Vec Lean = Wind + Vec{ R.Range(-0.05, 0.05), R.Range(-0.05, 0.05), 0 };
				Stalk(M, R, Root, High, Lean, 0.0018, Times(RipeFoot, 0.45 * L), Times(RipeFoot, 1.05 * L), Times(Ripe, L), R.Range(0.3, 0.85), 13);
				// (its dry leaves from the nodes, out and drooping, the lower ones darker)
				const int Leaves = R.Next() < 0.5 ? 1 : 2;
				for (int Lf = 0; Lf < Leaves; ++Lf)
				{
					const double NodeH = (0.24 + 0.24 * Lf + R.Range(-0.05, 0.05)) * High, Long = R.Range(0.15, 0.26), Wide = R.Range(0.0035, 0.0055);
					const double Turn = A + R.Range(0.6, 2.6) * (Lf % 2 == 0 ? 1.0 : -1.0);
					const Vec Way0{ std::cos(Turn), std::sin(Turn), 0 };
					const Vec Node = Root + Lean * (NodeH / High) + Vec{ 0, 0, NodeH };
					const double Dark = (0.45 + 0.55 * NodeH / High) * L;
					const Paint Leaf = Blend({ 126, 118, 50 }, { 188, 150, 70 }, R.Range(0.2, 0.9));
					Ribbon(M, { Node, Node + Way0 * (0.35 * Long) + Vec{ 0, 0, 0.2 * Long }, Node + Way0 * (0.75 * Long) + Vec{ 0, 0, 0.14 * Long }, Node + Way0 * Long - Vec{ 0, 0, 0.12 * Long } },
						   { 0.25 * Wide, Wide, 0.75 * Wide, 0.0 }, { -Way0.Y, Way0.X, 0 }, Times(Leaf, 0.9 * Dark), Times(Leaf, Dark));
				}
			}
		}

		void MakeFlowers(BaseMesh& Out, Dice& R, const Where& Here)
		{
			const Paint Of = Here.bSteppe ? Paint{ 122, 120, 72 } : Paint{ 100, 112, 62 };
			Arching(Out.Near, R, 3, 0.2, 0.2, 0.34, 0.005, Times(Of, 0.62), Times(Of, 1.1));
			Round(R, 3, 0.18, [&](int K, double X, double Y, double Yaw) {
				if (K < 2) Card(Out.Cards, Flowers, X, Y, Yaw, R.Range(0.85, 1.0), R.Range(0.9, 1.1), R.Range(0.03, 0.1), 1, Times(FlowerPaint, R.Range(0.94, 1.05)), K == 1, Bowed(R, 0.13));
				else Card(Out.Cards, ShortB, X, Y, Yaw, 0.95, R.Range(0.8, 1.0), R.Range(0.03, 0.1), 1, Times(Of, R.Range(0.92, 1.08)), false, Bowed(R, 0.13));
			});
		}

		void MakeSward(BaseMesh& Out, Dice& R)
		{
			// (built near grey: its tint, the ground's own colour where it grows, is its colour; a little under it, since
			// what stands up takes more of the light than the ground it stands on)
			const Paint Of{ 90, 97, 72 };
			Arching(Out.Near, R, 4, 0.35, 0.06, 0.13, 0.004, Times(Of, 0.75), Times(Of, 1.12), true);
			Round(R, 5, 0.27, [&](int K, double X, double Y, double Yaw) {
				Card(Out.Cards, K % 2 == 0 ? SwardA : SwardB, X, Y, Yaw, R.Range(0.65, 0.9), R.Range(0.75, 1.05), R.Range(0.02, 0.05), 1, Times(Of, R.Range(0.92, 1.08)), R.Next() < 0.5, Bowed(R, 0.1));
			});
		}
	}

	bool Retuft(Slab What, BaseMesh& M, uint64_t Seed, bool bSnow)
	{
		if (What == Slab::None || M.Near.Empty()) return false;
		if (What == Slab::Bank)
		{
			// (the earth stays; the grass takes the colour of the blades that stood on it, all that lies over its crown)
			double Half = 0.5, Top = 0.05;
			for (size_t K = 0; K < M.Near.Points(); ++K)
			{
				Half = std::max(Half, std::fabs(static_cast<double>(M.Near.Positions[3 * K])));
				Top = std::max(Top, static_cast<double>(M.Near.Positions[3 * K + 2]));
			}
			Paint Blade;
			double Of = 0.0;
			for (size_t K = 0; K < M.Near.Points(); ++K)
			{
				if (M.Near.Positions[3 * K + 2] < 0.72 * Top) continue;
				const Rgb8& C = M.Near.Colours[K];
				Blade = { Blade.R + C.R, Blade.G + C.G, Blade.B + C.B };
				Of += 1.0;
			}
			if (Of < 1.0) return false;
			Blade = Times(Blade, 1.0 / Of);
			if (bSnow) return true;
			// (how high the earth stands at a spot of the bank: a card is rooted in it and not under it)
			auto Stands = [&M](double X, double Y) -> double
			{
				double Best = 0.0;
				for (size_t T = 0; T + 2 < M.Near.Triangles.size(); T += 3)
				{
					const float* A = &M.Near.Positions[3 * static_cast<size_t>(M.Near.Triangles[T])];
					const float* B = &M.Near.Positions[3 * static_cast<size_t>(M.Near.Triangles[T + 1])];
					const float* C = &M.Near.Positions[3 * static_cast<size_t>(M.Near.Triangles[T + 2])];
					const double Area = static_cast<double>(B[0] - A[0]) * (C[1] - A[1]) - static_cast<double>(C[0] - A[0]) * (B[1] - A[1]);
					// (a blade of grass is no earth)
					if (std::abs(Area) < 0.02) continue;
					const double U = ((X - A[0]) * (C[1] - A[1]) - (C[0] - A[0]) * (Y - A[1])) / Area, V = ((B[0] - A[0]) * (Y - A[1]) - (X - A[0]) * (B[1] - A[1])) / Area;
					if (U < 0.0 || V < 0.0 || U + V > 1.0) continue;
					Best = std::max(Best, A[2] + U * (B[2] - A[2]) + V * (C[2] - A[2]));
				}
				return Best;
			};
			Dice R(Seed ^ 0xBA4Cull);
			Mesh Cards;
			// (six rows along it: two on the crown, on either side one at its shoulder and one low down, the outer the more hanging
			// out over the water)
			static const double Rows[6][3] = { { 0.06, 0.26, 0.02 }, { 0.16, 0.24, -0.09 }, { -0.16, 0.24, -0.09 }, { 0.27, 0.2, -0.13 }, { -0.27, 0.2, -0.13 }, { -0.06, 0.2, 0.02 } };
			const int Many = static_cast<int>(std::lround(2.0 * Half / 0.62));
			for (int Row = 0; Row < 6; ++Row)
				for (int K = 0; K < Many; ++K)
				{
					const Cell& C = R.Next() < 0.4 ? SwardA : R.Next() < 0.4 ? SwardB : R.Next() < 0.5 ? ShortA : ShortB;
					const double X = std::clamp(-Half + 2.0 * Half * (K + 0.5 + 0.35 * (R.Next() - 0.5) + (Row % 2 == 1 ? 0.2 : -0.1)) / Many, 0.22 - Half, Half - 0.22), Y = Rows[Row][0] + R.Range(-0.04, 0.04);
					const double Tall = Rows[Row][1] * R.Range(0.65, 1.35);
					const size_t First = Cards.Points();
					Card(Cards, C, X, Y, (Row == 0 || Row == 5 ? R.Range(-1.6, 1.6) : R.Range(-0.7, 0.7)) + (Rows[Row][0] < 0.0 ? 3.14159265 : 0.0), R.Range(0.75, 1.05), Tall / C.Tall(), Rows[Row][2] * R.Range(0.6, 1.5), 1, Times(Blade, R.Range(0.84, 1.1) * (Row == 3 || Row == 4 ? 0.9 : 1.0)), R.Next() < 0.5, Bowed(R, 0.05));
					const float Up = static_cast<float>(Stands(X, Y));
					for (size_t P = First; P < Cards.Points(); ++P) Cards.Positions[3 * P + 2] += Up;
				}
			M.Cards = std::move(Cards);
			M.bGrass = true;
			return true;
		}
		// How tall the region's own stood and what colour it was, its tips the more (they are what is seen).
		double High = 0.05, Share = 0.0;
		for (size_t K = 0; K < M.Near.Points(); ++K) High = std::max(High, static_cast<double>(M.Near.Positions[3 * K + 2]));
		Paint Of;
		for (size_t K = 0; K < M.Near.Points(); ++K)
		{
			const double W = 0.25 + std::clamp(M.Near.Positions[3 * K + 2] / High, 0.0, 1.0);
			const Rgb8& C = M.Near.Colours[K];
			Of = { Of.R + W * C.R, Of.G + W * C.G, Of.B + W * C.B };
			Share += W;
		}
		Of = Times(Of, 1.0 / Share);
		BaseMesh Out;
		Dice R(Seed ^ (0x5AB5ull * (static_cast<uint64_t>(What) + 1)));
		// (a cell's picture drawn as tall as this grows, and wider with it, by the half as much)
		const auto Lay = [&](int Count, double Off, int Bends, double Lean, auto&& Pick) {
			Round(R, Count, Off, [&](int K, double X, double Y, double Yaw) {
				const Cell& C = Pick(K);
				const double H = High / C.Tall(), W = std::clamp(std::sqrt(H), 0.75, 1.3);
				Card(Out.Cards, C, X, Y, Yaw, W * R.Range(0.85, 1.1), H * R.Range(0.85, 1.05), High * Lean * R.Range(0.5, 1.5), Bends, Times(Of, R.Range(0.92, 1.08)), R.Next() < 0.5, What == Slab::Corn ? 0.0 : Bowed(R, 0.12 * W));
			});
		};
		const auto Blades = [&](int Count, double Spread) { Arching(Out.Near, R, Count, Spread, 0.55 * High, 0.95 * High, 0.004 + 0.003 * High, Times(Of, 0.66), Times(Of, 1.1), High < 0.25); };
		// (the same at a spot of the slab: a thing with no solid blade at all is laid out by neither the game nor the painter)
		const auto Sprig = [&](double X, double Y, int Count, double Spread) {
			const size_t First = Out.Near.Points();
			Blades(Count, Spread);
			for (size_t P = First; P < Out.Near.Points(); ++P)
			{
				Out.Near.Positions[3 * P] += static_cast<float>(X);
				Out.Near.Positions[3 * P + 1] += static_cast<float>(Y);
			}
		};
		if (bSnow && What == Slab::Turf)
		{
			// (a sward's slabs lie round a clump, and of five in a ring only the tips stand out of the snow: hoops of straw all
			// over a white steppe. Its blades come through one by one, in wisps)
			for (int K = 0; K < 4; ++K)
			{
				const double A = 2.0 * GrassPi * (K * 0.382 + R.Range(0.0, 0.2)), Off = 0.45 * std::sqrt((K + 0.5) / 4.0) * R.Range(0.8, 1.2);
				const size_t First = Out.Near.Points();
				Winter(Out.Near, R, High * R.Range(1.0, 1.5), Times(Of, R.Range(0.9, 1.1)), 7);
				for (size_t P = First; P < Out.Near.Points(); ++P)
				{
					Out.Near.Positions[3 * P] += static_cast<float>(Off * std::cos(A));
					Out.Near.Positions[3 * P + 1] += static_cast<float>(Off * std::sin(A));
				}
			}
			M.Near = std::move(Out.Near);
			M.Cards = M.Mid = M.Far = Mesh();
			return true;
		}
		if (bSnow && (What == Slab::Tuft || What == Slab::Feather || What == Slab::Tall || What == Slab::Weeds))
		{
			Winter(Out.Near, R, High, Of);
			M.Near = std::move(Out.Near);
			M.Cards = M.Mid = M.Far = Mesh();
			return true;
		}
		switch (What)
		{
		case Slab::Turf:
			Blades(4, 0.35);
			Lay(5, 0.27, 1, 0.15, [](int K) -> const Cell& { return K % 2 == 0 ? SwardA : SwardB; });
			break;
		case Slab::Tuft:
			Blades(4, 0.22);
			Lay(4, 0.2, 1, 0.15, [](int K) -> const Cell& { return K % 2 == 0 ? ShortA : ShortB; });
			break;
		case Slab::Tall:
			Blades(5, 0.3);
			Lay(3, 0.26, 2, 0.15, [](int K) -> const Cell& { return K % 2 == 0 ? TallA : TallB; });
			break;
		case Slab::Feather:
			Blades(4, 0.2);
			Lay(3, 0.22, 2, 0.25, [](int) -> const Cell& { return Feather; });
			break;
		case Slab::Weeds:
			Blades(3, 0.2);
			Lay(2, 0.12, 2, 0.1, [](int) -> const Cell& { return Weeds; });
			break;
		case Slab::Corn:
			Blades(4, 0.4);
			Lay(3, 0.4, 2, 0.1, [](int K) -> const Cell& { return K % 2 == 0 ? CornA : CornB; });
			for (Rgb8& C : Out.Cards.Colours) C = Bytes(Times({ static_cast<double>(C.R), static_cast<double>(C.G), static_cast<double>(C.B) }, CornLift));
			break;
		case Slab::Row:
			for (int K = 0; K < 2; ++K)
			{
				const Cell& C = K == 0 ? SwardA : SwardB;
				Card(Out.Cards, C, R.Range(-0.1, 0.1), K == 0 ? -0.03 : 0.03, R.Range(-0.05, 0.05), 1.45, High / C.Tall() * R.Range(0.95, 1.1), 0.0, 1, Times(Of, R.Range(0.94, 1.06)), K == 1);
			}
			for (int K = 0; K < 5; ++K) Sprig(-0.6 + 0.3 * K, 0.0, 1, 0.02);
			break;
		case Slab::Rows:
			// (hill by hill, as hands set them out, a hand's breadth out of line at most: water shows between them until the
			// leaves close over it)
			for (int K = 0; K < 16; ++K)
			{
				const Cell& C = K % 2 == 0 ? HillA : HillB;
				const double X = 0.3 * (K % 4 - 1.5) + R.Range(-0.03, 0.03), Y = 0.3 * (K / 4 - 1.5) + R.Range(-0.02, 0.02);
				Card(Out.Cards, C, X, Y, R.Range(0.0, GrassPi), R.Range(0.66, 0.9), High / C.Tall() * R.Range(0.85, 1.06), High * R.Range(-0.1, 0.1), 1, Times(Of, R.Range(0.9, 1.08)), R.Next() < 0.5);
				Sprig(X, Y, 2, 0.02);
			}
			break;
		default: return false;
		}
		M.Near = std::move(Out.Near);
		M.Cards = std::move(Out.Cards);
		M.Mid = Mesh();
		M.Far = Mesh();
		M.bGrass = true;
		return true;
	}

	bool Regrow(Base B, BaseMesh& M, uint64_t Seed, const Where& Here)
	{
		BaseMesh Out;
		Dice R(Seed ^ (0x7B1C6ull * (static_cast<uint64_t>(B) + 1)));
		switch (B)
		{
		case Base::Tuft: MakeTuft(Out, R, Here); break;
		case Base::TallGrass: MakeTall(Out, R, Here); break;
		case Base::Wheat: MakeWheat(Out, R); break;
		case Base::Stalks: MakeStalks(Out, R); break;
		case Base::Flowers: MakeFlowers(Out, R, Here); break;
		case Base::Sward: MakeSward(Out, R); break;
		default: return false;
		}
		M.Near = std::move(Out.Near);
		M.Cards = std::move(Out.Cards);
		M.Far = Mesh();
		M.Sprigs = Mesh();
		M.bGrass = !M.Cards.Empty();
		// (a card of it is a few triangles, so the turf is seen a little further than its three dozen blades were)
		if (B == Base::Sward) M.FarFrom = 30.0f;
		return true;
	}

	void Lay(Mesh& M, const Wisp& W, int Which, bool bFlip, bool bBoth, const Rgb8& Root, const Rgb8& End)
	{
		// (the thick of the tall clumps: at its edges a clump is a few lone blades)
		constexpr Cell Thick[2] = { { 116, 876, 288, 400, 0.56 }, { 624, 876, 288, 400, 0.56 } };
		const Cell& C = Thick[Which % 2 == 0 ? 0 : 1];
		const auto V = [](const std::array<double, 3>& P) { return Vec{ P[0], P[1], P[2] }; };
		const Paint From{ static_cast<double>(Root.R), static_cast<double>(Root.G), static_cast<double>(Root.B) };
		const Paint To{ static_cast<double>(End.R), static_cast<double>(End.G), static_cast<double>(End.B) };
		for (int Side = 0; Side < (bBoth ? 2 : 1); ++Side)
		{
			const uint32_t First = static_cast<uint32_t>(M.Points());
			for (size_t K = 0; K < 9; ++K)
			{
				const double Down = static_cast<double>(K / 3) * 0.5, Over = static_cast<double>(K % 3) * 0.5;
				Put(M, V(W.At[K]), Way(V(W.Out[K]), { 0, 0, 1 }), Blend(From, To, Down));
				M.Uvs.push_back(static_cast<float>((C.Left + C.Wide * (bFlip ? 1.0 - Over : Over)) / PictureSide));
				M.Uvs.push_back(static_cast<float>((C.Top + C.High * (1.0 - Down)) / PictureSide));
			}
			for (uint32_t Row = 0; Row < 2; ++Row)
				for (uint32_t Col = 0; Col < 2; ++Col)
				{
					const uint32_t A = First + 3 * Row + Col;
					const Vec Out = V(W.Out[4]) * (Side == 0 ? 1.0 : -1.0);
					Facing(M, A, A + 1, A + 4, Out);
					Facing(M, A, A + 4, A + 3, Out);
				}
		}
	}

	void DrawIn(Mesh& Cards)
	{
		const size_t Points = Cards.Points();
		if (Points == 0 || Cards.Uvs.size() != 2 * Points || Cards.Normals.size() != 3 * Points) return;
		const Mesh Was = Cards;
		const auto Same = [](float A, float B) { return std::abs(A - B) < 0.25 / PictureSide; };
		const auto U = [&Was](size_t P) { return Was.Uvs[2 * P]; };
		const auto V = [&Was](size_t P) { return Was.Uvs[2 * P + 1]; };
		for (size_t First = 0; First < Points;)
		{
			// (one side of a card, as Card lays it: a row of two or three points along its foot, and a row or two over it)
			size_t Row = 1, Rows = 1;
			while (First + Row < Points && Same(V(First + Row), V(First))) ++Row;
			const float Step = First + Row < Points ? V(First) - V(First + Row) : 0.0f;
			while (Step > 0.0f && First + (Rows + 1) * Row <= Points && Same(V(First + (Rows - 1) * Row) - V(First + Rows * Row), Step)) ++Rows;
			const size_t Last = First + Row * Rows - 1;
			const Cut* Its = nullptr;
			const bool bTurned = U(First) > U(Last);
			for (const Cut& One : Cuts)
				if (static_cast<size_t>(One.Folds) + 1 == Row && static_cast<size_t>(One.Bends) + 1 == Rows && Same(std::min(U(First), U(Last)), static_cast<float>((One.Left + 1.5) / PictureSide)) &&
					Same(V(Last), static_cast<float>((One.Top + 1.5) / PictureSide)))
					Its = &One;
			if (Its != nullptr)
				for (size_t K = 0; K < Rows; ++K)
					for (size_t End = 0; End < Row; ++End)
					{
						// (a card turned round has its cell's left side on its right)
						const float* At = Its->At[Row * K + (bTurned ? Row - 1 - End : End)];
						const double Along = (bTurned ? 1.0 - At[0] : At[0]) * (Row - 1), Up = At[1] * (Rows - 1);
						const size_t E = std::min(static_cast<size_t>(Along), Row - 2), B = std::min(static_cast<size_t>(Up), Rows - 2);
						const double X = Along - static_cast<double>(E), Y = Up - static_cast<double>(B);
						const size_t Four[4] = { First + Row * B + E, First + Row * B + E + 1, First + Row * (B + 1) + E, First + Row * (B + 1) + E + 1 };
						const double Of[4] = { (1.0 - X) * (1.0 - Y), X * (1.0 - Y), (1.0 - X) * Y, X * Y };
						const auto Between = [&Four, &Of](const std::vector<float>& From, size_t Wide, size_t Axis) {
							double Sum = 0.0;
							for (size_t Q = 0; Q < 4; ++Q) Sum += Of[Q] * From[Wide * Four[Q] + Axis];
							return Sum;
						};
						const size_t P = First + Row * K + End;
						for (size_t Axis = 0; Axis < 3; ++Axis) Cards.Positions[3 * P + Axis] = static_cast<float>(Between(Was.Positions, 3, Axis));
						for (size_t Axis = 0; Axis < 2; ++Axis) Cards.Uvs[2 * P + Axis] = static_cast<float>(Between(Was.Uvs, 2, Axis));
						const Vec N = Way({ Between(Was.Normals, 3, 0), Between(Was.Normals, 3, 1), Between(Was.Normals, 3, 2) }, { 0, 0, 1 });
						Cards.Normals[3 * P] = static_cast<float>(N.X);
						Cards.Normals[3 * P + 1] = static_cast<float>(N.Y);
						Cards.Normals[3 * P + 2] = static_cast<float>(N.Z);
						if (Was.Colours.size() == Points)
						{
							Paint Mean;
							for (size_t Q = 0; Q < 4; ++Q)
							{
								const Rgb8& C = Was.Colours[Four[Q]];
								Mean = { Mean.R + Of[Q] * C.R, Mean.G + Of[Q] * C.G, Mean.B + Of[Q] * C.B };
							}
							Cards.Colours[P] = Bytes(Mean);
						}
					}
			First += Row * Rows;
		}
	}
}
