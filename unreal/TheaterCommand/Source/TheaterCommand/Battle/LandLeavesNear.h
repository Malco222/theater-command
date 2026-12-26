#pragma once

#include "Battle/LandField.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * A beet field's folded leaves only near the eye. The thread "Continue cutting waste from the graphics", 26 December 2026,
 * for Brian's "i dont want to compromise the graphics but finding ways to make it run smoother".
 *
 * tc.Speed.LeavesNear, 0 as it comes (Battle/LandLeavesNear.cpp). Built with the yes of the thread "Fix the land battle
 * bugs", whose beet and carpet these are, beside the paddy's rice (Battle/LandBladesNear.h) and in the same way.
 *
 * What was found. A metre of a beet row (the row "beetrows") is three plants of seven leaves, each leaf two folded upper
 * halves, an underside and a stalk: 471 triangles on 744 points, drawn whole to 46 m with no far level. All round a
 * soldier in one of Normandy's beet fields that is 4.6 million triangles, the heaviest clutter counted anywhere (the
 * rice at its thickest was 3.5); some 3 million at Kharkov in June, and in Vinnitsa's strips of beet.
 *
 * What cannot be seen. At 20 m a leaf is a few dots wide and its stalk, 24 mm, less than one. Drawn both ways with the land
 * thread's picture maker (four eyes in Normandy, as recorded and as farmland in July, 1.7 to 8 m up, 1600 by 900 dots):
 * with the far leaves flat 0.2 to 1.9 % of the dots differ by more than 8 of 255 and at the picture's own size nothing is
 * seen; from 8 m up, enlarged three times, the middle distance is a little calmer. From 16 m on that calm shows, so the
 * line is 20.
 *
 * What is done. A flat leaf (Lean) is one sheet from edge to edge with every section of the whole leaf's outline, each
 * edge lit as its half was and its paint halfway to the pale rib's; beneath it the underside in three sections; no stalk.
 * 192 triangles on 276 points. Fewer sections in the sheet made the leaves jagged from above; the crease kept with three
 * sections cost the same and showed more.
 *
 * How. The carpet's squares, a line and a twin, as for the rice: the kind's own mesh is the lean one, and its twin the mesh
 * it has today, laid in the squares whose nearest point is within To of the eye (whole from 16 m as the eye comes, lean
 * from 24 m as it leaves: the carpet's sway).
 *
 * What it saves and costs. All round a man walking through a beet field 2.95 of 4.62 million triangles and 4.5 of 7.3
 * million points (Tools/land_leaves_near). It costs a twin for each of the beet's up to nine shades, so up to nine more
 * draws a pass, and 285 more places changed a metre he walks (482 for 197: a square that crosses the line moves its
 * rows from one mesh to the other). Which weighs more on the MacBook Air only its flights say.
 *
 * Plain C++ (no engine): Tools/land_leaves_near checks it in the cloud.
 */
namespace LandLeavesNear
{
	/** How near the eye a row keeps its folded leaves, metres, by its square's nearest point (LandCarpet's ShadowTo). */
	constexpr double To = 20.0;
	/** A kind is worth a lean mesh and a twin from this many triangles on. */
	constexpr size_t Least = 300;
	/** A strip of two sections no broader than this is a stalk, metres (the beet's are 24 mm; its leaves 130 and more). */
	constexpr double Slim = 0.03;

	/** The switch as asked: 0 off, 1 lean past To, 2 made and every row held whole. (The engine's half,
	 * Battle/LandLeavesNear.cpp; the cloud test does not link it.) */
	int Asked();

	/** A ribbon of a mesh: points laid in pairs, one either side, section after section, and the triangles between
	 * them (LandField's Strip and Folded lay them so). */
	struct Ribbon
	{
		size_t Point0 = 0, Sections = 0, Tri0 = 0, Tris = 0;
	};

	/** The whole mesh as ribbons, one after the other. False where it is not made of nothing but such. */
	inline bool Ribbons(const LandField::Mesh& M, std::vector<Ribbon>& Out)
	{
		Out.clear();
		size_t First = 0;
		for (size_t T = 0; T < M.Tris();)
		{
			// (a ribbon's triangles hang together by their points; the next one's all lie past them)
			const size_t From = T;
			size_t Top = First;
			for (; T < M.Tris(); ++T)
			{
				const uint32_t* P = &M.Triangles[3 * T];
				const size_t Low = std::min({ P[0], P[1], P[2] }), High = std::max({ P[0], P[1], P[2] });
				if (Low < First || High >= M.Points())
				{
					return false;
				}
				if (T > From && Low >= Top)
				{
					break;
				}
				Top = std::max(Top, High + 1);
			}
			// (a pointed tip has its two points on one place and may use only the one)
			const size_t Sections = (Top - First + 1) / 2;
			for (size_t K = From; K < T; ++K)
			{
				const uint32_t* P = &M.Triangles[3 * K];
				const size_t Low = std::min({ P[0], P[1], P[2] }) - First, High = std::max({ P[0], P[1], P[2] }) - First;
				if (High / 2 != Low / 2 + 1)
				{
					return false;
				}
			}
			Out.push_back({ First, Sections, From, T - From });
			First += 2 * Sections;
		}
		return !Out.empty() && First == M.Points();
	}

	/** How broad a ribbon is at its broadest section, metres. */
	inline double Breadth(const LandField::Mesh& M, const Ribbon& R)
	{
		double Most = 0.0;
		for (size_t K = 0; K < R.Sections; ++K)
		{
			const float* A = &M.Positions[3 * (R.Point0 + 2 * K)];
			Most = std::max(Most, std::hypot(static_cast<double>(A[3]) - A[0], static_cast<double>(A[4]) - A[1], static_cast<double>(A[5]) - A[2]));
		}
		return Most;
	}

	/** A plant's parts: its stalks, and its leaves of three ribbons each, a half, the other half (both from the midrib
	 * out, so their first points lie on the same places) and the underside from edge to edge. */
	struct Leaf
	{
		Ribbon Left, Right, Under;
	};

	/** The leaves of a mesh that is nothing but stalks and such leaves; none where it is anything else. */
	inline std::vector<Leaf> LeavesOf(const LandField::Mesh& M)
	{
		std::vector<Ribbon> All;
		std::vector<Leaf> Out;
		if (M.Normals.size() != 3 * M.Points() || M.Colours.size() != M.Points() || !Ribbons(M, All))
		{
			return Out;
		}
		for (size_t K = 0; K < All.size();)
		{
			if (All[K].Sections == 2 && Breadth(M, All[K]) <= Slim)
			{
				++K;
				continue;
			}
			bool bLeaf = K + 2 < All.size() && All[K].Sections >= 3 && All[K + 1].Sections == All[K].Sections && All[K + 2].Sections == All[K].Sections;
			for (size_t S = 0; bLeaf && S < All[K].Sections; ++S)
			{
				const size_t A = 3 * (All[K].Point0 + 2 * S), B = 3 * (All[K + 1].Point0 + 2 * S);
				bLeaf = M.Positions[A] == M.Positions[B] && M.Positions[A + 1] == M.Positions[B + 1] && M.Positions[A + 2] == M.Positions[B + 2];
			}
			if (!bLeaf)
			{
				return {};
			}
			Out.push_back({ All[K], All[K + 1], All[K + 2] });
			K += 3;
		}
		return Out;
	}

	/** Whether a base is worth a lean mesh and a twin: solid folded leaves and stalks and nothing else, many of them, with
	 * no far level of its own. (The beet row; not the potatoes, whose tops are cards, nor the cabbages, whose cupped heads
	 * lose their shape when they are made flat.) */
	inline bool Leafy(const LandField::BaseMesh& M)
	{
		return !M.bGrass && M.Cards.Empty() && M.Far.Empty() && M.Mid.Empty() && M.Near.Tris() >= Least && !LeavesOf(M.Near).empty();
	}

	/** A mesh of folded leaves made flat (above, "What is done"). The mesh itself where it is not made of them. */
	inline LandField::Mesh Flat(const LandField::Mesh& M)
	{
		const std::vector<Leaf> Leaves = LeavesOf(M);
		if (Leaves.empty())
		{
			return M;
		}
		LandField::Mesh Out;
		// (a point as it was, its paint halfway to another's, its place given or its own)
		const auto Lay = [&M, &Out](size_t P, size_t Toward, const float* At)
		{
			for (size_t C = 0; C < 3; ++C)
			{
				Out.Positions.push_back(At ? At[C] : M.Positions[3 * P + C]);
				Out.Normals.push_back(M.Normals[3 * P + C]);
			}
			LandField::Rgb8 Paint = M.Colours[P];
			const LandField::Rgb8& Other = M.Colours[Toward];
			Paint.R = static_cast<uint8_t>((Paint.R + Other.R + 1) / 2);
			Paint.G = static_cast<uint8_t>((Paint.G + Other.G + 1) / 2);
			Paint.B = static_cast<uint8_t>((Paint.B + Other.B + 1) / 2);
			Out.Colours.push_back(Paint);
			if (M.Uvs.size() == 2 * M.Points())
			{
				Out.Uvs.push_back(M.Uvs[2 * P]);
				Out.Uvs.push_back(M.Uvs[2 * P + 1]);
			}
			if (M.Marks.size() == M.Points())
			{
				Out.Marks.push_back(M.Marks[P]);
			}
		};
		// (the pairs of points from From on joined to a sheet with a pointed tip, its triangles all turned one way along it:
		// as the first of the ribbon Of, which lies where the sheet's first does)
		const auto Join = [&M, &Out](uint32_t From, size_t Sections, const Ribbon& Of)
		{
			const auto Way = [](const LandField::Mesh& In, uint32_t A, uint32_t B, uint32_t C, double (&W)[3])
			{
				double U[3], V[3];
				for (size_t K = 0; K < 3; ++K)
				{
					U[K] = static_cast<double>(In.Positions[3 * B + K]) - In.Positions[3 * A + K];
					V[K] = static_cast<double>(In.Positions[3 * C + K]) - In.Positions[3 * A + K];
				}
				W[0] = U[1] * V[2] - U[2] * V[1];
				W[1] = U[2] * V[0] - U[0] * V[2];
				W[2] = U[0] * V[1] - U[1] * V[0];
			};
			double Was[3], Is[3];
			const uint32_t* T = &M.Triangles[3 * Of.Tri0];
			Way(M, T[0], T[1], T[2], Was);
			Way(Out, From, From + 1, From + 3, Is);
			const bool bOther = Was[0] * Is[0] + Was[1] * Is[1] + Was[2] * Is[2] < 0.0;
			const auto Add = [&Out, bOther](uint32_t A, uint32_t B, uint32_t C)
			{
				Out.Triangles.push_back(A);
				Out.Triangles.push_back(bOther ? C : B);
				Out.Triangles.push_back(bOther ? B : C);
			};
			const uint32_t Tip = From + 2 * static_cast<uint32_t>(Sections - 1);
			for (uint32_t A = From; A + 2 < Tip; A += 2)
			{
				Add(A, A + 1, A + 3);
				Add(A, A + 3, A + 2);
			}
			Add(Tip - 2, Tip - 1, Tip);
		};
		for (const Leaf& L : Leaves)
		{
			const size_t N = L.Left.Sections;
			const uint32_t Sheet = static_cast<uint32_t>(Out.Points());
			for (size_t S = 0; S < N; ++S)
			{
				const size_t A = L.Left.Point0 + 2 * S, B = L.Right.Point0 + 2 * S;
				Lay(A + 1, A, nullptr);
				if (S + 1 < N)
				{
					Lay(B + 1, B, nullptr);
				}
			}
			Join(Sheet, N, L.Left);
			// (the underside: its foot, its tip and one section between them, set where the three lie nearest to all there
			// were, the places between two sections worked out on the straight line from one to the other)
			const uint32_t Under = static_cast<uint32_t>(Out.Points());
			const size_t Middle = (N - 1) / 2, P0 = L.Under.Point0, Tip = P0 + 2 * (N - 1);
			Lay(P0, P0, nullptr);
			Lay(P0 + 1, P0 + 1, nullptr);
			for (size_t E = 0; E < 2; ++E)
			{
				float At[3];
				for (size_t C = 0; C < 3; ++C)
				{
					const double Foot = M.Positions[3 * (P0 + E) + C], End = M.Positions[3 * (Tip + E) + C];
					double Sum = 0.0, Weight = 0.0;
					for (size_t S = 1; S + 1 < N; ++S)
					{
						const double Share = S <= Middle ? static_cast<double>(S) / static_cast<double>(Middle) : static_cast<double>(N - 1 - S) / static_cast<double>(N - 1 - Middle);
						Sum += Share * (M.Positions[3 * (P0 + 2 * S + E) + C] - (1.0 - Share) * (S <= Middle ? Foot : End));
						Weight += Share * Share;
					}
					At[C] = static_cast<float>(Sum / Weight);
				}
				Lay(P0 + 2 * Middle + E, P0 + 2 * Middle + E, At);
			}
			Lay(Tip, Tip, nullptr);
			Join(Under, 3, L.Under);
		}
		return Out;
	}

	/** A leafy base's lean form: the same thing with its leaves flat. */
	inline LandField::BaseMesh Lean(const LandField::BaseMesh& M)
	{
		LandField::BaseMesh Out = M;
		Out.Near = Flat(M.Near);
		return Out;
	}
}
