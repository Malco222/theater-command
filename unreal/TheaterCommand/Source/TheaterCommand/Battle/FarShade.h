#pragma once

// tc.Speed.FarShade: a far vehicle's shadow thrown by a coarse copy of her far piece. No engine in this file: the cloud
// test (Tools/far_shade) builds it with the game's own models.
//
// Why. Past the hand-over a vehicle is drawn as instances of her model's far pieces (LandCrowd, TK1), and a piece has one
// level of detail: 5,000 to 8,000 triangles a hull. From the general's view she stands 14 lines long, and while she
// drives the virtual shadow map draws her again every frame, every triangle of her, into each level of pages she
// touches: about 130 pieces a frame in Vinnitsa's fight, a million triangles for shadows a few texels across (the warm
// Mac, 24 December 2026: shadows 4.3 ms a frame in that view during the fight, under 0.6 before the shooting with the
// same vehicles standing still).
//
// The switch's levels (Shape): 1 the careful shape (Coarse with a give of 0.05 m: about half the piece's triangles, her
// shadow's outline within 0.10 m of the piece's own from any sun, which the cloud test holds every model to); 2 a bolder
// one (a give of 0.10 m: a third of the triangles, the outline within 0.15 m: for the Mac's measure of what triangles
// cost, not held to the test's limit); 9 the piece's bounding box (twelve triangles: a measuring level only, which
// prices the shadow pages apart from the triangles drawn into them). A piece of under 1,200 triangles keeps her own
// shadow at levels 1 and 2: a machine gun's legs, a mortar's tube have little to give and show what they lose.
//
// What. The piece's shape with fewer triangles, for the shadow alone (no paint, no normals: nobody sees it). Points at
// one place are made one; then, the cheapest first, an edge is closed by moving one of its ends onto the other, while
// the moved point stays within Give metres of every face it has stood for (each point keeps the planes of its faces,
// and of every point moved onto it: the sum of its squared distances to them is what a move costs, and no move costing
// more than Give squared is made). A point never leaves the piece's own points, so the shape does not shrink; an open
// sheet's rim is held by a plane through each rim edge, square to its face (a mudguard laid as two faces back to back
// has such a rim too); a move that would turn a face over, or lean it more than 40 degrees, is not made, so a rod
// keeps three sides at least. And the other way round: a point taken away, and every point taken away onto it before,
// must lie within Give of the faces left where it stood, or the move is not made. The planes alone do not see a thin
// tapering end (a mudguard's tip, a wedge): its point slides up between two faces that nearly lie on one another at no
// cost to either, and the end is gone. A plate thinner than Give may close up into a sheet.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <queue>
#include <unordered_map>
#include <vector>

namespace FarShade
{
	/**
	 * Points (x, y, z a point, metres) and Triangles (three point numbers a triangle) made coarse, no point moved
	 * further than about Give metres off the faces it stood for: OutPoints and OutTriangles, only the points a triangle
	 * uses, each triangle wound as it was. False (and both left empty) where there is nothing to work on, a number is not
	 * one, a triangle names a point that is not there, or fewer than four triangles are left: the caller then keeps the
	 * piece's own shadow.
	 */
	inline bool Coarse(const std::vector<float>& Points, const std::vector<uint32_t>& Triangles, double Give, std::vector<float>& OutPoints,
		std::vector<uint32_t>& OutTriangles)
	{
		OutPoints.clear();
		OutTriangles.clear();
		const size_t Count = Points.size() / 3;
		if (Count < 3 || Points.size() != Count * 3 || Triangles.size() < 3 || !(Give > 1e-5))
		{
			return false;
		}
		using FAt = std::array<double, 3>;
		// (a plane's ten numbers: the squares and products of its a, b, c, d, summed over planes)
		struct FPlanes
		{
			double N[10] = { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
			void Add(double A, double B, double C, double D)
			{
				N[0] += A * A;
				N[1] += A * B;
				N[2] += A * C;
				N[3] += A * D;
				N[4] += B * B;
				N[5] += B * C;
				N[6] += B * D;
				N[7] += C * C;
				N[8] += C * D;
				N[9] += D * D;
			}
			void Add(const FPlanes& Other)
			{
				for (int K = 0; K < 10; ++K)
				{
					N[K] += Other.N[K];
				}
			}
			/** The sum of the squared distances from P to the planes. */
			double Off(const FAt& P) const
			{
				const double X = P[0], Y = P[1], Z = P[2];
				return N[0] * X * X + 2.0 * N[1] * X * Y + 2.0 * N[2] * X * Z + 2.0 * N[3] * X + N[4] * Y * Y + 2.0 * N[5] * Y * Z + 2.0 * N[6] * Y + N[7] * Z * Z
					+ 2.0 * N[8] * Z + N[9];
			}
		};
		const auto Cross = [](const FAt& A, const FAt& B) { return FAt{ A[1] * B[2] - A[2] * B[1], A[2] * B[0] - A[0] * B[2], A[0] * B[1] - A[1] * B[0] }; };
		const auto Minus = [](const FAt& A, const FAt& B) { return FAt{ A[0] - B[0], A[1] - B[1], A[2] - B[2] }; };
		const auto Dot = [](const FAt& A, const FAt& B) { return A[0] * B[0] + A[1] * B[1] + A[2] * B[2]; };
		// (how far P lies from the triangle A B C, squared: from the nearest of its inside, its edges and its corners)
		const auto Off2 = [&Minus, &Dot](const FAt& P, const FAt& A, const FAt& B, const FAt& C)
		{
			const FAt AB = Minus(B, A), AC = Minus(C, A), AP = Minus(P, A);
			const double D1 = Dot(AB, AP), D2 = Dot(AC, AP);
			if (D1 <= 0.0 && D2 <= 0.0)
			{
				return Dot(AP, AP);
			}
			const FAt BP = Minus(P, B);
			const double D3 = Dot(AB, BP), D4 = Dot(AC, BP);
			if (D3 >= 0.0 && D4 <= D3)
			{
				return Dot(BP, BP);
			}
			const double Vc = D1 * D4 - D3 * D2;
			if (Vc <= 0.0 && D1 >= 0.0 && D3 <= 0.0)
			{
				const double V = D1 / (D1 - D3);
				const FAt Q = { AP[0] - V * AB[0], AP[1] - V * AB[1], AP[2] - V * AB[2] };
				return Dot(Q, Q);
			}
			const FAt CP = Minus(P, C);
			const double D5 = Dot(AB, CP), D6 = Dot(AC, CP);
			if (D6 >= 0.0 && D5 <= D6)
			{
				return Dot(CP, CP);
			}
			const double Vb = D5 * D2 - D1 * D6;
			if (Vb <= 0.0 && D2 >= 0.0 && D6 <= 0.0)
			{
				const double W = D2 / (D2 - D6);
				const FAt Q = { AP[0] - W * AC[0], AP[1] - W * AC[1], AP[2] - W * AC[2] };
				return Dot(Q, Q);
			}
			const double Va = D3 * D6 - D5 * D4;
			if (Va <= 0.0 && (D4 - D3) >= 0.0 && (D5 - D6) >= 0.0)
			{
				const double W = (D4 - D3) / ((D4 - D3) + (D5 - D6));
				const FAt BC = Minus(C, B);
				const FAt Q = { BP[0] - W * BC[0], BP[1] - W * BC[1], BP[2] - W * BC[2] };
				return Dot(Q, Q);
			}
			const double Sum = Va + Vb + Vc;
			if (!(std::fabs(Sum) > 1e-300))
			{
				return Dot(AP, AP);
			}
			const double V = Vb / Sum, W = Vc / Sum;
			const FAt Q = { AP[0] - V * AB[0] - W * AC[0], AP[1] - V * AB[1] - W * AC[1], AP[2] - V * AB[2] - W * AC[2] };
			return Dot(Q, Q);
		};

		// ---- Points at one place (to half a millimetre) made one.
		std::vector<FAt> At;
		std::vector<uint32_t> PointOf(Count, 0);
		{
			std::unordered_map<uint64_t, uint32_t> ByPlace;
			ByPlace.reserve(Count);
			for (size_t K = 0; K < Count; ++K)
			{
				uint64_t Key = 0;
				for (size_t Axis = 0; Axis < 3; ++Axis)
				{
					const double Value = static_cast<double>(Points[K * 3 + Axis]);
					// (a piece is a vehicle's: within half a kilometre of its pivot, or it is no piece)
					if (!std::isfinite(Value) || std::fabs(Value) > 500.0)
					{
						return false;
					}
					Key = (Key << 21) | (static_cast<uint64_t>(std::llround(Value * 2000.0) + 1000000) & 0x1FFFFFu);
				}
				const auto Found = ByPlace.find(Key);
				if (Found == ByPlace.end())
				{
					PointOf[K] = static_cast<uint32_t>(At.size());
					ByPlace.emplace(Key, PointOf[K]);
					At.push_back({ static_cast<double>(Points[K * 3]), static_cast<double>(Points[K * 3 + 1]), static_cast<double>(Points[K * 3 + 2]) });
				}
				else
				{
					PointOf[K] = Found->second;
				}
			}
		}
		const size_t Welded = At.size();

		// ---- The triangles on the welded points (none where two corners are one), and which stand at each point.
		std::vector<std::array<uint32_t, 3>> Faces;
		Faces.reserve(Triangles.size() / 3);
		for (size_t T = 0; T + 2 < Triangles.size(); T += 3)
		{
			if (Triangles[T] >= Count || Triangles[T + 1] >= Count || Triangles[T + 2] >= Count)
			{
				return false;
			}
			const uint32_t A = PointOf[Triangles[T]], B = PointOf[Triangles[T + 1]], C = PointOf[Triangles[T + 2]];
			if (A != B && B != C && A != C)
			{
				Faces.push_back({ A, B, C });
			}
		}
		if (Faces.size() < 4)
		{
			return false;
		}
		std::vector<uint8_t> FaceLives(Faces.size(), 1);
		std::vector<std::vector<uint32_t>> FacesAt(Welded);
		for (size_t F = 0; F < Faces.size(); ++F)
		{
			for (const uint32_t Corner : Faces[F])
			{
				FacesAt[Corner].push_back(static_cast<uint32_t>(F));
			}
		}

		// ---- Each point's planes: its faces', and for a rim edge (an edge of one face, or of faces that are all the same
		// three points: a sheet laid back to back) a plane through the edge, square to the face.
		std::vector<FPlanes> Planes(Welded);
		{
			// (by edge: the first face met there, and whether another face of other points was met)
			struct FEdge
			{
				uint32_t Face = 0;
				bool bShared = false;
			};
			std::unordered_map<uint64_t, FEdge> Edges;
			Edges.reserve(Faces.size() * 3);
			const auto Same = [&Faces](uint32_t F, uint32_t G)
			{
				std::array<uint32_t, 3> A = Faces[F], B = Faces[G];
				std::sort(A.begin(), A.end());
				std::sort(B.begin(), B.end());
				return A == B;
			};
			for (size_t F = 0; F < Faces.size(); ++F)
			{
				const FAt& A = At[Faces[F][0]];
				FAt Normal = Cross(Minus(At[Faces[F][1]], A), Minus(At[Faces[F][2]], A));
				const double Size = std::sqrt(Dot(Normal, Normal));
				if (Size > 1e-12)
				{
					Normal = { Normal[0] / Size, Normal[1] / Size, Normal[2] / Size };
					const double D = -Dot(Normal, A);
					for (const uint32_t Corner : Faces[F])
					{
						Planes[Corner].Add(Normal[0], Normal[1], Normal[2], D);
					}
				}
				for (int E = 0; E < 3; ++E)
				{
					const uint32_t P = Faces[F][static_cast<size_t>(E)], Q = Faces[F][static_cast<size_t>((E + 1) % 3)];
					const uint64_t Key = (static_cast<uint64_t>(std::min(P, Q)) << 32) | std::max(P, Q);
					const auto Found = Edges.find(Key);
					if (Found == Edges.end())
					{
						FEdge First;
						First.Face = static_cast<uint32_t>(F);
						Edges.emplace(Key, First);
					}
					else if (!Same(Found->second.Face, static_cast<uint32_t>(F)))
					{
						Found->second.bShared = true;
					}
				}
			}
			for (const auto& Each : Edges)
			{
				if (Each.second.bShared)
				{
					continue;
				}
				const uint32_t P = static_cast<uint32_t>(Each.first >> 32), Q = static_cast<uint32_t>(Each.first & 0xFFFFFFFFu);
				const std::array<uint32_t, 3>& Of = Faces[Each.second.Face];
				const FAt Normal = Cross(Minus(At[Of[1]], At[Of[0]]), Minus(At[Of[2]], At[Of[0]]));
				FAt Wall = Cross(Minus(At[Q], At[P]), Normal);
				const double Size = std::sqrt(Dot(Wall, Wall));
				if (Size > 1e-12)
				{
					Wall = { Wall[0] / Size, Wall[1] / Size, Wall[2] / Size };
					const double D = -Dot(Wall, At[P]);
					Planes[P].Add(Wall[0], Wall[1], Wall[2], D);
					Planes[Q].Add(Wall[0], Wall[1], Wall[2], D);
				}
			}
		}

		// ---- The moves, the cheapest first: From onto To, at what it costs (the squared distances of To's place to the
		// planes of both). A point's Turn goes up whenever another is moved onto it: a move asked before is then stale.
		struct FMove
		{
			double Cost = 0.0;
			uint32_t From = 0, To = 0, FromTurn = 0, ToTurn = 0;
			bool operator>(const FMove& Other) const { return Cost > Other.Cost; }
		};
		std::priority_queue<FMove, std::vector<FMove>, std::greater<FMove>> Moves;
		std::vector<uint32_t> Turn(Welded, 0);
		std::vector<uint8_t> Lives(Welded, 1);
		// (the points taken away onto each: they stand where they stood, since no point is ever moved)
		std::vector<std::vector<uint32_t>> Stood(Welded);
		const double Most = Give * Give;
		const auto Ask = [&](uint32_t From, uint32_t To)
		{
			FPlanes Both = Planes[From];
			Both.Add(Planes[To]);
			FMove Move;
			Move.Cost = std::max(Both.Off(At[To]), 0.0);
			if (Move.Cost <= Most)
			{
				Move.From = From;
				Move.To = To;
				Move.FromTurn = Turn[From];
				Move.ToTurn = Turn[To];
				Moves.push(Move);
			}
		};
		for (const std::array<uint32_t, 3>& Face : Faces)
		{
			for (int E = 0; E < 3; ++E)
			{
				// (each edge both ways, since which end goes matters; an edge of two faces is asked twice, and the second
				// asking is found stale or done)
				const uint32_t P = Face[static_cast<size_t>(E)], Q = Face[static_cast<size_t>((E + 1) % 3)];
				Ask(P, Q);
				Ask(Q, P);
			}
		}
		size_t Left = Faces.size();
		while (!Moves.empty() && Left > 4)
		{
			const FMove Move = Moves.top();
			Moves.pop();
			if (!Lives[Move.From] || !Lives[Move.To] || Turn[Move.From] != Move.FromTurn || Turn[Move.To] != Move.ToTurn)
			{
				continue;
			}
			// (no face of From's, but those the move closes, may turn over or lose its area)
			bool bTurns = false, bJoined = false;
			for (const uint32_t F : FacesAt[Move.From])
			{
				if (!FaceLives[F])
				{
					continue;
				}
				const std::array<uint32_t, 3>& Face = Faces[F];
				if (Face[0] == Move.To || Face[1] == Move.To || Face[2] == Move.To)
				{
					bJoined = true;
					continue;
				}
				FAt Corner[3];
				for (size_t K = 0; K < 3; ++K)
				{
					Corner[K] = At[Face[K]];
				}
				const FAt Before = Cross(Minus(Corner[1], Corner[0]), Minus(Corner[2], Corner[0]));
				for (size_t K = 0; K < 3; ++K)
				{
					if (Face[K] == Move.From)
					{
						Corner[K] = At[Move.To];
					}
				}
				const FAt After = Cross(Minus(Corner[1], Corner[0]), Minus(Corner[2], Corner[0]));
				// (a face with no area to begin with has no side to turn from: it does not hold the move back. One that
				// would lean more than 40 degrees from where it faces does: without that a thin rod, an aerial or a
				// mortar's leg, closes up into a ribbon that throws no shadow from a sun along it)
				const double Was = Dot(Before, Before), Now = Dot(After, After), Both = Dot(Before, After);
				if (Was > 1e-18 && (Both <= 0.0 || Both * Both < 0.5868 * Was * Now))
				{
					bTurns = true;
					break;
				}
			}
			if (bTurns || !bJoined)
			{
				continue;
			}
			// (From, and each point she stands for, within Give of a face left at To: hers as they will lie, or To's own)
			bool bLeft = false;
			for (size_t K = 0; K <= Stood[Move.From].size() && !bLeft; ++K)
			{
				const FAt& P = At[K == 0 ? Move.From : Stood[Move.From][K - 1]];
				double Near = Dot(Minus(P, At[Move.To]), Minus(P, At[Move.To]));
				for (int Whose = 0; Whose < 2 && Near > Most; ++Whose)
				{
					for (const uint32_t F : FacesAt[Whose == 0 ? Move.From : Move.To])
					{
						if (!FaceLives[F])
						{
							continue;
						}
						const std::array<uint32_t, 3>& Face = Faces[F];
						if (Whose == 0 && (Face[0] == Move.To || Face[1] == Move.To || Face[2] == Move.To))
						{
							continue;
						}
						const auto Place = [&](size_t Corner) -> const FAt& { return At[Face[Corner] == Move.From ? Move.To : Face[Corner]]; };
						Near = std::min(Near, Off2(P, Place(0), Place(1), Place(2)));
						if (Near <= Most)
						{
							break;
						}
					}
				}
				bLeft = Near > Most;
			}
			if (bLeft)
			{
				continue;
			}
			// The move: From's faces go to To; those with both close.
			for (const uint32_t F : FacesAt[Move.From])
			{
				if (!FaceLives[F])
				{
					continue;
				}
				std::array<uint32_t, 3>& Face = Faces[F];
				if (Face[0] == Move.To || Face[1] == Move.To || Face[2] == Move.To)
				{
					FaceLives[F] = 0;
					--Left;
					continue;
				}
				for (size_t K = 0; K < 3; ++K)
				{
					if (Face[K] == Move.From)
					{
						Face[K] = Move.To;
					}
				}
				FacesAt[Move.To].push_back(F);
			}
			FacesAt[Move.From].clear();
			Lives[Move.From] = 0;
			Stood[Move.To].push_back(Move.From);
			Stood[Move.To].insert(Stood[Move.To].end(), Stood[Move.From].begin(), Stood[Move.From].end());
			std::vector<uint32_t>().swap(Stood[Move.From]);
			Planes[Move.To].Add(Planes[Move.From]);
			++Turn[Move.To];
			// (To's list thinned of closed faces, and every edge at To asked again)
			std::vector<uint32_t>& Mine = FacesAt[Move.To];
			Mine.erase(std::remove_if(Mine.begin(), Mine.end(), [&FaceLives](uint32_t F) { return !FaceLives[F]; }), Mine.end());
			for (const uint32_t F : Mine)
			{
				for (const uint32_t Corner : Faces[F])
				{
					if (Corner != Move.To)
					{
						Ask(Corner, Move.To);
						Ask(Move.To, Corner);
					}
				}
			}
		}

		// ---- What is left: each face once (the same three points in the same winding are one), its points numbered anew.
		std::vector<std::array<uint32_t, 3>> Kept;
		Kept.reserve(Left);
		for (size_t F = 0; F < Faces.size(); ++F)
		{
			if (!FaceLives[F])
			{
				continue;
			}
			const std::array<uint32_t, 3>& Face = Faces[F];
			if (Face[0] < Face[1] && Face[0] < Face[2])
			{
				Kept.push_back({ Face[0], Face[1], Face[2] });
			}
			else if (Face[1] < Face[0] && Face[1] < Face[2])
			{
				Kept.push_back({ Face[1], Face[2], Face[0] });
			}
			else
			{
				Kept.push_back({ Face[2], Face[0], Face[1] });
			}
		}
		std::sort(Kept.begin(), Kept.end());
		Kept.erase(std::unique(Kept.begin(), Kept.end()), Kept.end());
		if (Kept.size() < 4)
		{
			return false;
		}
		std::vector<uint32_t> Number(Welded, UINT32_MAX);
		OutTriangles.reserve(Kept.size() * 3);
		for (const std::array<uint32_t, 3>& Each : Kept)
		{
			for (const uint32_t Corner : Each)
			{
				if (Number[Corner] == UINT32_MAX)
				{
					Number[Corner] = static_cast<uint32_t>(OutPoints.size() / 3);
					for (size_t Axis = 0; Axis < 3; ++Axis)
					{
						OutPoints.push_back(static_cast<float>(At[Corner][Axis]));
					}
				}
				OutTriangles.push_back(Number[Corner]);
			}
		}
		return true;
	}

	/** The box about Points (x, y, z a point), each face wound to front outward as the pieces' own are laid (see
	 * LandCrowdParts::PieceMesh: the last two corners swapped there): the measuring level. False where there is no point or
	 * the box has no size. */
	inline bool Box(const std::vector<float>& Points, std::vector<float>& OutPoints, std::vector<uint32_t>& OutTriangles)
	{
		OutPoints.clear();
		OutTriangles.clear();
		if (Points.size() < 9)
		{
			return false;
		}
		float Least[3] = { Points[0], Points[1], Points[2] }, Most[3] = { Points[0], Points[1], Points[2] };
		for (size_t K = 0; K + 2 < Points.size(); K += 3)
		{
			for (size_t Axis = 0; Axis < 3; ++Axis)
			{
				if (!std::isfinite(Points[K + Axis]))
				{
					return false;
				}
				Least[Axis] = std::min(Least[Axis], Points[K + Axis]);
				Most[Axis] = std::max(Most[Axis], Points[K + Axis]);
			}
		}
		if (!(Most[0] - Least[0] > 1e-3f) || !(Most[1] - Least[1] > 1e-3f) || !(Most[2] - Least[2] > 1e-3f))
		{
			return false;
		}
		// (corner K: its bit 0 the far end in x, bit 1 in y, bit 2 in z)
		for (uint32_t K = 0; K < 8; ++K)
		{
			OutPoints.push_back((K & 1u) ? Most[0] : Least[0]);
			OutPoints.push_back((K & 2u) ? Most[1] : Least[1]);
			OutPoints.push_back((K & 4u) ? Most[2] : Least[2]);
		}
		// (each face both ways round, as the general's stick is laid: it throws its shadow whichever way a front is taken)
		static const uint32_t Faces[6][4] = { { 0, 2, 6, 4 }, { 1, 5, 7, 3 }, { 0, 4, 5, 1 }, { 2, 3, 7, 6 }, { 0, 1, 3, 2 }, { 4, 6, 7, 5 } };
		for (const uint32_t* Face : Faces)
		{
			const uint32_t Both[12] = { Face[0], Face[1], Face[2], Face[0], Face[2], Face[3], Face[0], Face[2], Face[1], Face[0], Face[3], Face[2] };
			OutTriangles.insert(OutTriangles.end(), Both, Both + 12);
		}
		return true;
	}

	/** The gives of levels 1 and 2 (metres), the least piece they are made for (triangles), and the measuring level. */
	constexpr double Careful = 0.05;
	constexpr double Bold = 0.10;
	constexpr size_t LeastPiece = 1200;
	constexpr int BoxLevel = 9;

	/**
	 * The shadow shape of a far piece at the switch's level (see the head): false, and both left empty, where the piece
	 * keeps her own shadow (level 0 or one not known; a piece under LeastPiece triangles; a shape that could not be made,
	 * or that saved less than a fifth of her triangles).
	 */
	inline bool Shape(const std::vector<float>& Points, const std::vector<uint32_t>& Triangles, int Level, std::vector<float>& OutPoints,
		std::vector<uint32_t>& OutTriangles)
	{
		OutPoints.clear();
		OutTriangles.clear();
		if (Level == BoxLevel)
		{
			return Box(Points, OutPoints, OutTriangles);
		}
		if ((Level != 1 && Level != 2) || Triangles.size() / 3 < LeastPiece)
		{
			return false;
		}
		if (!Coarse(Points, Triangles, Level == 1 ? Careful : Bold, OutPoints, OutTriangles) || OutTriangles.size() * 5 > Triangles.size() * 4)
		{
			OutPoints.clear();
			OutTriangles.clear();
			return false;
		}
		return true;
	}
}
