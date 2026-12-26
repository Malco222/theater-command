// The vehicles' worn skin and strapped-on kit, checked without the engine (release 2, the row "armourskin":
// Battle/LandArmourSkin, Battle/LandGear, LandKit's LaySkin), and the far shapes' own sheets (the row "farworn", Battle/
// LandFarSkin). Usage: land_armour_test [--far=folder of unpacked .far files] Content/Models/Battle [Name ...]
//   1. a model read with her .skin is the same shape to the bit as without it: every triangle's corners, normals and
//      burning, near and far; only her points are more and her coat clean;
//   2. her places lie on her sheet, and what the chip is told of each point is finite and in its range;
//   3. her far mesh, dirtied, is neither black nor white, and two fields do not leave her the same;
//   4. no two of a troop have been used alike, and each is the same the next time;
//   5. what is strapped on stands on her, off her hatches and clear of itself, is wound as the kit winds, and differs
//      from tank to tank; a gun and a motorcycle carry none;
//   6. the chip stays in its range over what it can be given, a burnt one is as dark as her soot, a wet one darker;
//   7. (--far) a model read with her .far too is the same near, to the bit, and the same shape far; every far point that lies
//      on her sheet lies on spots that are somebody's; each instanced piece is told of point for point; the sheet's paint is
//      her near coat's (as pale over all, and as uneven where she is camouflaged); its smaller copies are whole.
#include "Battle/LandArmourChip.h"
#include "Battle/LandArmourSkin.h"
#include "Battle/LandGear.h"
#include "Battle/LandKit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Checks = 0, Failed = 0;
	std::string FarFolder; // (--far)
	double FarPainted = 0.0; // (their pictures on the chip, bytes)

	void Check(bool bOk, const std::string& What)
	{
		++Checks;
		if (!bOk)
		{
			++Failed;
			std::printf("FAIL %s\n", What.c_str());
		}
	}

	bool Read(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream All;
		All << In.rdbuf();
		Out = All.str();
		return In.good() || !Out.empty();
	}

	bool SameShape(const LandKit::Mesh& A, const LandKit::Mesh& B)
	{
		if (A.Triangles.size() != B.Triangles.size())
		{
			return false;
		}
		for (size_t K = 0; K < A.Triangles.size(); ++K)
		{
			const size_t I = A.Triangles[K], J = B.Triangles[K];
			for (size_t W = 0; W < 3; ++W)
			{
				if (A.Points[I * 3 + W] != B.Points[J * 3 + W] || A.Normals[I * 3 + W] != B.Normals[J * 3 + W])
				{
					return false;
				}
			}
			if (A.Soot[I] != B.Soot[J])
			{
				return false;
			}
		}
		return true;
	}

	double Mean(const LandKit::Model& M)
	{
		double Sum = 0.0, N = 0.0;
		for (const LandKit::Body& B : M.Bodies)
		{
			for (size_t K = 0; K < B.Far.Count(); ++K)
			{
				Sum += B.Far.Colours[K * 4] + B.Far.Colours[K * 4 + 1] + B.Far.Colours[K * 4 + 2];
				N += 3.0;
			}
		}
		return N > 0.0 ? Sum / N : 0.0;
	}

	/** Her clean coat over all her near points that a file's paint covers, weighed by the ground each stands for: how pale it
	 * is over all and how uneven (0 to 255). */
	struct Tone
	{
		double Weight = 0.0, Sum = 0.0, Squares = 0.0;
		void Add(double Value, double By)
		{
			Weight += By;
			Sum += Value * By;
			Squares += Value * Value * By;
		}
		double Middle() const { return Weight > 0.0 ? Sum / Weight : 0.0; }
		double Uneven() const { return Weight > 0.0 ? std::sqrt(std::max(0.0, Squares / Weight - Middle() * Middle())) : 0.0; }
	};
	double Pale(const uint8_t* Of) { return 0.3 * Of[0] + 0.59 * Of[1] + 0.11 * Of[2]; }
	double Ground(const LandKit::Mesh& M, size_t First)
	{
		double E[2][3];
		for (size_t K = 0; K < 2; ++K)
		{
			for (size_t W = 0; W < 3; ++W)
			{
				E[K][W] = M.Points[M.Triangles[First + 1 + K] * 3 + W] - M.Points[M.Triangles[First] * 3 + W];
			}
		}
		const double X = E[0][1] * E[1][2] - E[0][2] * E[1][1], Y = E[0][2] * E[1][0] - E[0][0] * E[1][2], Z = E[0][0] * E[1][1] - E[0][1] * E[1][0];
		return 0.5 * std::sqrt(X * X + Y * Y + Z * Z);
	}

	/** The seventh: her far shape's own sheet. Worn: her, read without it, not yet dirtied. */
	void CheckFar(const std::string& Name, const std::string& Text, const std::string& Skin, const LandKit::Dress& D, const LandKit::Model& Worn)
	{
		std::string Far, Why;
		LandFarSkin::Told Told;
		if (!Read(FarFolder + "/" + Name + ".far.raw", Far) || !LandFarSkin::Read(Far, Told))
		{
			Check(false, Name + ": her far sheet is not there, or is none (run Tools/land_armour/far.py " + Name + ")");
			return;
		}
		LandKit::Model M;
		if (!M.Load(Text, D, Why, &Skin, &Far) || M.Flat.Empty())
		{
			Check(false, Name + ": her far sheet does not fit her far mesh (run Tools/land_armour/far.py " + Name + ") " + Why);
			return;
		}
		const size_t Wide = static_cast<size_t>(M.Flat.Size);
		Check(M.Flat.Paint.size() == Wide * Wide * 4 && M.Flat.Dirt.size() == Wide * Wide * 4 && M.Flat.Lean.size() == Wide * Wide * 4, Name + ": her far sheet's three pictures are whole");
		bool bNear = true, bFar = true, bLies = true;
		for (size_t B = 0; B < M.Bodies.size(); ++B)
		{
			const LandKit::Mesh &A = M.Bodies[B].Near, &Was = Worn.Bodies[B].Near, &F = M.Bodies[B].Far;
			bNear = bNear && A.Points == Was.Points && A.Normals == Was.Normals && A.Colours == Was.Colours && A.Spots == Was.Spots && A.Triangles == Was.Triangles && A.Soot == Was.Soot;
			bFar = bFar && SameShape(Worn.Bodies[B].Far, F) && F.Spots.size() == F.Count() * 2 && F.Smoke.size() == F.Count();
		}
		Check(bNear, Name + ": near she is the same with her far sheet as without");
		Check(bFar, Name + ": far she is the same shape");
		// (whose the spots are, from the bodies as they are drawn: a spot under a triangle's middle must have been painted, so
		// it is as pale as something of hers, and what stuff it is, is one of hers)
		Tone Near, Sheet;
		for (const LandKit::Body& Body : M.Bodies)
		{
			const LandKit::Mesh &A = Body.Near, &F = Body.Far;
			for (size_t K = 0; K + 2 < A.Triangles.size() && bNear; K += 3)
			{
				const double Of = Ground(A, K);
				for (size_t C = 0; C < 3; ++C)
				{
					if (A.Triangles[K + C] < A.Paints.size())
					{
						Near.Add(Pale(&A.Colours[A.Triangles[K + C] * 4]), Of / 3.0);
					}
				}
			}
			for (size_t K = 0; K + 2 < F.Triangles.size() && bFar; K += 3)
			{
				double X = 0.0, Y = 0.0;
				bool bOn = true;
				for (size_t C = 0; C < 3; ++C)
				{
					const float U = F.Spots[F.Triangles[K + C] * 2], V = F.Spots[F.Triangles[K + C] * 2 + 1];
					bLies = bLies && U >= 0.0f && U <= 1.0f && V >= 0.0f && V <= 1.0f;
					bOn = bOn && (U > 0.0f || V > 0.0f) && F.Triangles[K + C] < F.Paints.size();
					X += U / 3.0;
					Y += V / 3.0;
				}
				if (bOn && bLies)
				{
					const size_t At = std::min(static_cast<size_t>(Y * static_cast<double>(Wide)), Wide - 1) * Wide + std::min(static_cast<size_t>(X * static_cast<double>(Wide)), Wide - 1);
					bLies = bLies && M.Flat.Lean[At * 4 + 3] < M.PaintNames.size();
					Sheet.Add(Pale(&M.Flat.Paint[At * 4]), Ground(F, K));
				}
			}
		}
		Check(bLies, Name + ": her far points lie on her far sheet, on paints of hers");
		Check(std::fabs(Sheet.Middle() - Near.Middle()) < 14.0, Name + ": her far sheet is as pale as her near coat (" + std::to_string(Sheet.Middle()) + " against " + std::to_string(Near.Middle()) + ")");
		Check(Sheet.Uneven() > 0.5 * Near.Uneven(), Name + ": and as uneven (" + std::to_string(Sheet.Uneven()) + " against " + std::to_string(Near.Uneven()) + ")");

		// What the chip is given: the pictures with their copies, and the instanced pieces' points.
		std::vector<std::vector<uint8_t>> Copies[3];
		LandArmour::FarPictures(M, Copies);
		bool bCopies = true;
		for (const std::vector<std::vector<uint8_t>>& Each : Copies)
		{
			size_t Side = Wide;
			for (const std::vector<uint8_t>& Copy : Each)
			{
				bCopies = bCopies && Side > 0 && Copy.size() == Side * Side * 4;
				Side = Side == 1 ? 0 : Side / 2;
			}
			bCopies = bCopies && Side == 0;
		}
		for (const std::vector<uint8_t>& Copy : Copies[2])
		{
			for (size_t K = 3; K < Copy.size(); K += 4)
			{
				bCopies = bCopies && Copy[K] <= 7;
			}
		}
		Check(bCopies, Name + ": her far pictures' smaller copies are whole, and name stuffs there are");
		LandArmour::DirtFar(M, LandArmour::Field());
		LandKit::FarSplit Split;
		LandKit::SplitFar(M, Split);
		bool bPieces = !Split.Empty();
		double On = 0.0, All = 0.0;
		for (const LandKit::FarPiece& Piece : Split.Pieces)
		{
			if (Piece.Empty())
			{
				continue;
			}
			LandArmour::Points P;
			std::vector<uint8_t> Colours;
			LandArmour::PointsOf(M, Split, Piece, P, Colours);
			const size_t N = Piece.Merged.Count();
			bPieces = bPieces && Colours.size() == N * 4 && Colours.size() == Piece.Merged.Colours.size();
			for (const std::vector<float>& Pair : P.Pair)
			{
				bPieces = bPieces && Pair.size() == N * 2;
			}
			for (size_t K = 0; K < N && bPieces; ++K)
			{
				// (the merged piece is moved, not turned, against her own axes: the same way from its first point to each)
				const double Dx = (Piece.Merged.Points[K * 3] - Piece.Merged.Points[0]) - (P.Pair[1][K * 2] - P.Pair[1][0]);
				const double Dy = (Piece.Merged.Points[K * 3 + 1] - Piece.Merged.Points[1]) - (P.Pair[1][K * 2 + 1] - P.Pair[1][1]);
				const double Dz = (Piece.Merged.Points[K * 3 + 2] - Piece.Merged.Points[2]) - (P.Pair[2][K * 2] - P.Pair[2][0]);
				bPieces = bPieces && std::fabs(Dx) < 0.002 && std::fabs(Dy) < 0.002 && std::fabs(Dz) < 0.002;
				const bool bOnSheet = Colours[K * 4 + 3] == 255;
				bPieces = bPieces && (bOnSheet || Colours[K * 4 + 3] < 128) && std::fabs(P.Pair[0][K * 2]) <= 1.0f && std::fabs(P.Pair[0][K * 2 + 1]) <= 1.0f;
				On += bOnSheet ? 1.0 : 0.0;
				All += 1.0;
			}
		}
		Check(bPieces, Name + ": each far piece is told of point for point");
		Check(On > 0.5 * All, Name + ": most of her far points wear the sheet (" + std::to_string(100.0 * On / std::max(All, 1.0)) + " %)");
		FarPainted += static_cast<double>(Wide * Wide) * 12.0 * 4.0 / 3.0;
	}

	void CheckModel(const std::string& Folder, const std::string& Name)
	{
		std::string Text, Skin, Why;
		if (!Read(Folder + "/" + Name + ".json", Text) || !Read(Folder + "/Skin/" + Name + ".skin", Skin))
		{
			Check(false, Name + ": her file or her skin is not there");
			return;
		}
		LandKit::Dress D;
		D.bMarks = true;
		LandKit::Model Plain, Worn;
		if (!Plain.Load(Text, D, Why) || !Worn.Load(Text, D, Why, &Skin))
		{
			Check(false, Name + " would not load: " + Why);
			return;
		}
		Check(Worn.bSkin && !Plain.bSkin, Name + ": the skin fits her mesh");
		Check(std::filesystem::exists(Folder + "/Skin/T_Armour_" + Name + ".png"), Name + ": her sheet is there");
		if (!Worn.bSkin || Plain.Bodies.size() != Worn.Bodies.size())
		{
			Check(Plain.Bodies.size() == Worn.Bodies.size(), Name + ": the same bodies");
			return;
		}
		bool bSame = true, bPlaces = true, bTold = true, bLinks = true;
		for (size_t B = 0; B < Worn.Bodies.size(); ++B)
		{
			const LandKit::Body& Body = Worn.Bodies[B];
			bSame = bSame && SameShape(Plain.Bodies[B].Near, Body.Near) && SameShape(Plain.Bodies[B].Far, Body.Far);
			bLinks = bLinks && Plain.Bodies[B].Near.LinkFirst.size() == Body.Near.LinkFirst.size();
			size_t InLinks = 0;
			for (const uint32_t C : Body.Near.LinkCount)
			{
				InLinks += C;
			}
			bLinks = bLinks && (Body.Near.LinkCount.empty() || InLinks == Body.Near.Count());
			bPlaces = bPlaces && Body.Near.Spots.size() == Body.Near.Count() * 2;
			for (const float V : Body.Near.Spots)
			{
				bPlaces = bPlaces && V >= 0.0f && V <= 1.0f;
			}
			LandArmour::Points P;
			LandArmour::PointsOf(Worn, Body, Body.Near, P);
			for (size_t K = 0; K < Body.Near.Count(); ++K)
			{
				const float Stuff = P.Pair[2][K * 2 + 1], Smoke = P.Pair[3][K * 2];
				bTold = bTold && std::fabs(P.Pair[0][K * 2]) <= 1.0f && std::fabs(P.Pair[0][K * 2 + 1]) <= 1.0f && Stuff >= 0.0f && Stuff <= 8.0f && Smoke >= 0.0f && Smoke <= 1.0f
					&& std::fabs(P.Pair[1][K * 2]) < 14.0f && std::fabs(P.Pair[1][K * 2 + 1]) < 5.0f && std::isfinite(P.Pair[2][K * 2]) && std::isfinite(P.Pair[3][K * 2 + 1]);
			}
		}
		Check(bSame, Name + ": the same shape with her skin as without");
		Check(bPlaces, Name + ": every near point has its place on her sheet");
		Check(bLinks, Name + ": her track's links whole");
		Check(bTold, Name + ": what the chip is told is in its range");

		if (!FarFolder.empty())
		{
			CheckFar(Name, Text, Skin, D, Worn);
		}

		LandKit::Model Sandy = Worn;
		const double Clean = Mean(Worn);
		LandArmour::Field Earth, Sand;
		Sand.bDesert = true;
		Sand.Soil[0] = 0.42;
		Sand.Soil[1] = 0.31;
		Sand.Soil[2] = 0.19;
		LandArmour::DirtFar(Worn, Earth);
		LandArmour::DirtFar(Sandy, Sand);
		const double Dirty = Mean(Worn), Dusted = Mean(Sandy);
		Check(Clean <= 0.0 || (Dirty > 25.0 && Dirty < 150.0), Name + ": her far mesh is neither black nor white (" + std::to_string(Dirty) + " of 255, clean " + std::to_string(Clean) + ")");
		Check(Clean <= 0.0 || Dusted > Dirty + 2.0, Name + ": the desert's dust shows on her far mesh (" + std::to_string(Dusted) + " against " + std::to_string(Dirty) + ")");

		// What is strapped on her.
		const LandGear::Rack Rack(Worn);
		std::set<std::string> Loads;
		size_t Most = 0, None = 0;
		bool bStands = true, bWound = true, bApart = true, bAgain = true;
		constexpr uint32_t Tries = 24;
		for (uint32_t Seed = 0; Seed < Tries; ++Seed)
		{
			std::vector<LandGear::Load> Out, Again;
			std::vector<LandGear::Thing> Things;
			Rack.Pack(Seed * 2654435761u + 17u, "USA", Out, &Things);
			Rack.Pack(Seed * 2654435761u + 17u, "USA", Again);
			bAgain = bAgain && Out.size() == Again.size();
			std::string Word;
			for (const LandGear::Thing& T : Things)
			{
				char Line[64];
				std::snprintf(Line, sizeof(Line), "%d %.2f %.2f;", static_cast<int>(T.What), T.At.X, T.At.Y);
				Word += Line;
				bStands = bStands && std::fabs(T.At.X) < 0.5 * Worn.Long + 0.6 && std::fabs(T.At.Y) < 0.5 * Worn.Wide + 0.6 && T.At.Z > 0.3 && T.At.Z < Worn.High + 0.8;
			}
			// (no two on one another: middles further apart than half the lesser's least side)
			for (size_t A = 0; A < Things.size(); ++A)
			{
				for (size_t B = A + 1; B < Things.size(); ++B)
				{
					const double Dx = Things[A].At.X - Things[B].At.X, Dy = Things[A].At.Y - Things[B].At.Y, Dz = Things[A].At.Z - Things[B].At.Z;
					const double Least = std::min(std::min(Things[A].Wide, Things[A].High), std::min(Things[B].Wide, Things[B].High));
					bApart = bApart && std::sqrt(Dx * Dx + Dy * Dy + Dz * Dz) > 0.5 * Least;
				}
			}
			for (size_t L = 0; L < Out.size(); ++L)
			{
				const LandKit::Mesh& M = Out[L].Mesh;
				bAgain = bAgain && L < Again.size() && M.Points == Again[L].Mesh.Points && M.Colours == Again[L].Mesh.Colours;
				bStands = bStands && Out[L].Body >= 0 && static_cast<size_t>(Out[L].Body) < Worn.Bodies.size() && !Worn.Bodies[static_cast<size_t>(Out[L].Body)].Near.Triangles.empty()
					&& M.Points.size() == M.Count() * 3 && M.Normals.size() == M.Count() * 3 && M.Colours.size() == M.Count() * 4 && Out[L].Stuff.size() == M.Count();
				// (wound as the kit winds: a triangle's own facing on the side its points' normals are)
				size_t Good = 0, Bad = 0;
				for (size_t K = 0; K + 2 < M.Triangles.size(); K += 3)
				{
					const size_t I[3] = { M.Triangles[K], M.Triangles[K + 1], M.Triangles[K + 2] };
					bStands = bStands && I[0] < M.Count() && I[1] < M.Count() && I[2] < M.Count();
					double E1[3], E2[3], N[3];
					for (size_t W = 0; W < 3; ++W)
					{
						E1[W] = M.Points[I[1] * 3 + W] - M.Points[I[0] * 3 + W];
						E2[W] = M.Points[I[2] * 3 + W] - M.Points[I[0] * 3 + W];
						N[W] = M.Normals[I[0] * 3 + W] + M.Normals[I[1] * 3 + W] + M.Normals[I[2] * 3 + W];
					}
					const double Turn = (E1[1] * E2[2] - E1[2] * E2[1]) * N[0] + (E1[2] * E2[0] - E1[0] * E2[2]) * N[1] + (E1[0] * E2[1] - E1[1] * E2[0]) * N[2];
					++(Turn >= -1e-7 ? Good : Bad); // (a sliver of the rounding is let be)
				}
				bWound = bWound && Bad == 0 && Good > 0;
			}
			Most = std::max(Most, Things.size());
			None += Things.empty() ? 1 : 0;
			Loads.insert(Word);
		}
		Check(bStands, Name + ": what is strapped on stands on her");
		Check(bWound, Name + ": and is wound as the kit winds");
		Check(bApart, Name + ": and no two things lie in one another");
		Check(bAgain, Name + ": and is the same each time");
		if (Worn.Kind == "gun" || Worn.Kind == "bike")
		{
			Check(None == Tries, Name + ": a " + Worn.Kind + " carries nothing");
		}
		else if (Worn.Kind == "tank")
		{
			Check(Loads.size() >= Tries / 2, Name + ": the troop's loads differ (" + std::to_string(Loads.size()) + " of " + std::to_string(Tries) + ")");
		}
		std::printf("%-16s %-8s far %3.0f (clean %3.0f, sand %3.0f), at most %zu things on her, %zu loads in %u\n", Name.c_str(), Worn.Kind.c_str(), Dirty, Clean, Dusted, Most, Loads.size(), Tries);
	}

	void CheckOwn()
	{
		const LandArmour::Field On;
		std::vector<LandArmour::Own> All;
		for (uint32_t Seed = 1; Seed <= 40; ++Seed)
		{
			All.push_back(LandArmour::OwnOf(Seed * 40503u, "tank", On));
		}
		bool bAlike = false, bAgain = true;
		for (size_t A = 0; A < All.size(); ++A)
		{
			const LandArmour::Own Same = LandArmour::OwnOf(static_cast<uint32_t>(A + 1) * 40503u, "tank", On);
			for (int K = 0; K < 4; ++K)
			{
				bAgain = bAgain && Same.Mine[K] == All[A].Mine[K] && Same.Also[K] == All[A].Also[K] && Same.Shift[K] == All[A].Shift[K];
			}
			for (size_t B = A + 1; B < All.size(); ++B)
			{
				double Apart = 0.0;
				for (int K = 0; K < 4; ++K)
				{
					Apart += std::fabs(All[A].Mine[K] - All[B].Mine[K]) + std::fabs(All[A].Also[K] - All[B].Also[K]);
				}
				bAlike = bAlike || Apart < 0.05;
			}
		}
		Check(!bAlike, "no two of forty tanks have been used alike");
		Check(bAgain, "a tank is the same the next time");
		const auto Spread = [&All](auto Get)
		{
			float Lo = 1e9f, Hi = -1e9f;
			for (const LandArmour::Own& O : All)
			{
				Lo = std::min(Lo, Get(O));
				Hi = std::max(Hi, Get(O));
			}
			return Hi - Lo;
		};
		Check(Spread([](const LandArmour::Own& O) { return O.Mine[1]; }) > 0.20f, "the mud goes from less to more over forty tanks");
		Check(Spread([](const LandArmour::Own& O) { return O.Also[3]; }) < 0.14f, "and one army's paint stays one paint");
		Check(Spread([](const LandArmour::Own& O) { return O.Mine[2]; }) > 0.35f, "and the dust");
		Check(Spread([](const LandArmour::Own& O) { return O.Also[0]; }) > 0.22f, "and the rust");
		// (with up to twice as much a third of them came out red brown from end to end, 26 December 2026)
		Check(std::all_of(All.begin(), All.end(), [](const LandArmour::Own& O) { return O.Also[0] < 0.4f; }), "a tank in use is muddy: none is rusty from end to end");
	}

	/** The row "whitewash": by the snow on the ground alone, told beside her tone in one number, worn, off her marks. */
	void CheckWhitewash()
	{
		using namespace LandArmourChipCpp;
		bool bTold = true;
		for (int K = 0; K <= 7; ++K)
		{
			for (const double Tone : { 0.44, 0.88, 1.0, 1.6 })
			{
				const float Is = LandArmour::Told(Tone, K / 7.0);
				bTold = bTold && std::fabs(LandArmour::ToneOf(Is) - Tone) < 1e-5 && std::fabs(LandArmour::WhitewashOf(Is) - K / 7.0) < 1e-9;
			}
		}
		Check(bTold, "her tone and her whitewash come apart again");
		Check(LandArmour::WhiteOf(0.0) == 0.0 && LandArmour::WhiteOf(0.25) == 0.0 && LandArmour::WhiteOf(0.7) == 1.0, "no whitewash on a dusting of snow, all of it on deep snow");
		LandArmour::Field Bare, Snowed;
		Snowed.White = 1.0;
		int Tanks = 0, Lorries = 0, Fresh = 0;
		bool bElse = true;
		constexpr int Many = 400;
		for (uint32_t Seed = 1; Seed <= Many; ++Seed)
		{
			const LandArmour::Own A = LandArmour::OwnOf(Seed * 40503u, "tank", Snowed), B = LandArmour::OwnOf(Seed * 40503u, "tank", Bare);
			Tanks += LandArmour::WhitewashOf(A.Also[3]) > 0.0 ? 1 : 0;
			Fresh += LandArmour::WhitewashOf(A.Also[3]) > 0.8 ? 1 : 0;
			Lorries += LandArmour::WhitewashOf(LandArmour::OwnOf(Seed * 40503u, "lorry", Snowed).Also[3]) > 0.0 ? 1 : 0;
			bElse = bElse && std::fabs(LandArmour::ToneOf(A.Also[3]) - B.Also[3]) < 1e-5 && LandArmour::WhitewashOf(B.Also[3]) == 0.0;
			for (int K = 0; K < 4; ++K)
			{
				// (but her dust: where a crew limes its tank for the snow nothing dries to dust)
				bElse = bElse && (K == 2 ? A.Mine[K] < 0.12f * B.Mine[K] + 1e-5f : A.Mine[K] == B.Mine[K]) && (K == 3 || A.Also[K] == B.Also[K]);
			}
		}
		Check(Tanks > Many * 0.86 && Tanks < Many * 0.98 && Lorries > Many * 0.45 && Lorries < Many * 0.65, "on snow nine tanks in ten are washed white and half the lorries (" + std::to_string(Tanks) + " and " + std::to_string(Lorries) + " of 400)");
		Check(Fresh < Many / 3, "and few of them lately");
		Check(bElse, "and nothing else of her is changed by it but the summer's dust, which is gone");
		// The chip: a dark coat gets much paler on her flanks, her marks, tracks and canvas not at all, her roofs from high up hardly.
		std::mt19937 Dice(1943);
		std::uniform_real_distribution<float> One(0.0f, 1.0f);
		const auto Four = [&]() { const float A = One(Dice), B = One(Dice), C = One(Dice), D = One(Dice); return float4(A, B, C, D); };
		FLandArmour Chip;
		Chip.Pad = 0.0f;
		double Flank[2] = { 0.0, 0.0 }, Roof[2] = { 0.0, 0.0 };
		bool bClear = true;
		for (int K = 0; K < 60000; ++K)
		{
			const float3 Coat(0.06f, 0.065f, 0.07f), Soil(0.105f, 0.080f, 0.050f), Lean(0.0f, 0.0f, 0.0f);
			const float4 Sheet = Four() * 0.6f, Steel = Four(), Mud = Four(), Mine(1.0f, 0.6f, 0.2f, 0.6f);
			const float Streak = One(Dice), Scrape = One(Dice), Broad = One(Dice), Which = static_cast<float>(1 + Dice() % 8);
			const auto Ask = [&](float Kind, float High, float Up, float White, float Away) { return Chip.Skin(Coat, Kind, High, Up, Sheet, Steel, Lean, Mud, Lean, Streak, Scrape, Broad, Mine, float4(0.3f, 0.7f, 0.4f, LandArmour::Told(0.94, White)), Soil, 0.0f, 0.1f, 0.3f, 0.0f, Away).Colour.y; };
			for (int W = 0; W < 2; ++W)
			{
				Flank[W] += Ask(0.0f, 1.7f, 0.1f, W * 0.7f, 0.0f) / 60000.0;
				Roof[W] += Ask(0.0f, 2.2f, 1.0f, W * 0.7f, 1.0f) / 60000.0;
			}
			bClear = bClear && std::fabs(Ask(Which, 1.7f, 0.1f, 0.0f, 0.0f) - Ask(Which, 1.7f, 0.1f, 1.0f, 0.0f)) < 1e-6f;
		}
		Check(Flank[1] > Flank[0] * 2.5 && Flank[1] < 0.36, "a washed flank is far paler, and still no snow (" + std::to_string(Flank[0]) + " to " + std::to_string(Flank[1]) + ")");
		Check(Roof[1] - Roof[0] < 0.55 * (Flank[1] - Flank[0]), "from high up her back stays dark enough to be found (" + std::to_string(Roof[0]) + " to " + std::to_string(Roof[1]) + ")");
		Check(bClear, "her marks, tracks, rubber, canvas, glass and wood take none");
	}

	void CheckChip()
	{
		using namespace LandArmourChipCpp;
		std::mt19937 Dice(1944);
		std::uniform_real_distribution<float> One(0.0f, 1.0f);
		const auto Four = [&]() { const float A = One(Dice), B = One(Dice), C = One(Dice), D = One(Dice); return float4(A, B, C, D); };
		FLandArmour Chip;
		Chip.Pad = 0.0f;
		bool bRange = true;
		double Dry = 0.0, Wet = 0.0, Burnt = 0.0, Paint = 0.0, Roof = 0.0, RoofFar = 0.0;
		bool bSame = true;
		for (int K = 0; K < 200000; ++K)
		{
			const float3 Coat(One(Dice) * 0.6f, One(Dice) * 0.6f, One(Dice) * 0.6f);
			const float Kind = static_cast<float>(Dice() % 8), High = One(Dice) * 3.0f, Up = One(Dice) * 2.0f - 1.0f;
			const float4 Sheet = Four(), Steel = Four(), Mud = Four(), Mine(One(Dice) * 1.4f, One(Dice), One(Dice), One(Dice)), Also(One(Dice), One(Dice), One(Dice), 0.7f + 0.3f * One(Dice));
			const float3 Lean(One(Dice) - 0.5f, One(Dice) - 0.5f, One(Dice) - 0.5f), Soil(0.105f, 0.080f, 0.050f);
			const float Streak = One(Dice), Scrape = One(Dice), Broad = One(Dice), Soot = One(Dice) * One(Dice);
			const auto Ask = [&](float Rain, float Snow, float Fire, float Away = 0.0f) { return Chip.Skin(Coat, Kind, High, Up, Sheet, Steel, Lean, Mud, Lean, Streak, Scrape, Broad, Mine, Also, Soil, Soot, Rain, Snow, Fire, Away); };
			for (const FLandArmourSpot& S : { Ask(0.0f, 0.0f, 0.0f), Ask(0.8f, 0.0f, 0.0f), Ask(0.1f, 1.0f, 0.0f), Ask(0.0f, 0.0f, 1.0f) })
			{
				for (const float V : { S.Colour.x, S.Colour.y, S.Colour.z })
				{
					bRange = bRange && V >= 0.0f && V <= 1.0f;
				}
				bRange = bRange && S.Rough >= 0.2f && S.Rough <= 1.0f && S.Metal >= 0.0f && S.Metal <= 1.0f && S.Shine >= 0.0f && S.Shine <= 1.0f && S.Shade >= 0.0f && S.Shade <= 1.0f
					&& std::isfinite(S.Slope.x) && std::isfinite(S.Slope.y) && std::isfinite(S.Slope.z);
			}
			const FLandArmourSpot A = Ask(0.0f, 0.0f, 0.0f), B = Ask(0.8f, 0.0f, 0.0f), C = Ask(0.0f, 0.0f, 1.0f);
			// From the general's height her roofs are lifted, and nothing else is: not her sides, not on sand; and on snow, where
			// the dark is what she is found by, what lies on her only thins.
			const FLandArmourSpot D = Ask(0.0f, 0.0f, 0.0f, 1.0f), E = Ask(0.0f, 1.0f, 0.0f), F = Ask(0.0f, 1.0f, 0.0f, 1.0f);
			const float3 Sand(0.42f, 0.31f, 0.18f);
			const auto OnSand = [&](float Away) { return Chip.Skin(Coat, Kind, High, Up, Sheet, Steel, Lean, Mud, Lean, Streak, Scrape, Broad, Mine, Also, Sand, Soot, 0.0f, 0.0f, 0.0f, Away).Colour.y; };
			bSame = bSame && (Up > 0.35f || D.Colour.y == A.Colour.y) && F.Colour.y <= E.Colour.y + 1.0e-6f && (Up > 0.6f || F.Colour.y == E.Colour.y) && OnSand(0.0f) == OnSand(1.0f);
			if (Up > 0.85f)
			{
				Roof += A.Colour.y;
				RoofFar += D.Colour.y;
			}
			Dry += A.Colour.y;
			Wet += B.Colour.y;
			Burnt += C.Colour.y;
			Paint += Coat.y;
		}
		Check(bRange, "the chip stays in its range");
		Check(Wet < Dry * 0.95, "rain darkens her");
		Check(RoofFar > Roof * 1.5 && RoofFar < Roof * 2.1, "her roofs are paler for an eye high over the field");
		Check(bSame, "and only they: not her sides, nothing on sand, and on snow she only gets darker");
		Check(Chip.AwayOf(29.0f) == 0.0f && Chip.AwayOf(60.0f) > 0.4f && Chip.AwayOf(60.0f) < 0.6f && Chip.AwayOf(91.0f) == 1.0f, "close to her she is as she is");
		Check(Burnt < Paint * 1.15, "a burnt one is no paler than her burnt paint");
		Check(Dry < Paint * 0.85, "a used one is darker than her clean coat");
		std::printf("the chip over 200000 spots: clean coat %.3f, used %.3f, in rain %.3f, burnt %.3f (linear green)\n", Paint / 2e5, Dry / 2e5, Wet / 2e5, Burnt / 2e5);
	}
}

int main(int Count, char** Words)
{
	if (Count > 1 && std::string(Words[1]).rfind("--far=", 0) == 0)
	{
		FarFolder = std::string(Words[1]).substr(6);
		++Words;
		--Count;
	}
	if (Count < 2)
	{
		std::printf("land_armour_test [--far=folder] Content/Models/Battle [Name ...]\n");
		return 2;
	}
	const std::string Folder = Words[1];
	std::vector<std::string> Names(Words + 2, Words + Count);
	if (Names.empty())
	{
		for (const auto& Each : std::filesystem::directory_iterator(Folder + "/Skin"))
		{
			if (Each.path().extension() == ".skin")
			{
				Names.push_back(Each.path().stem().string());
			}
		}
		std::sort(Names.begin(), Names.end());
	}
	CheckOwn();
	CheckWhitewash();
	CheckChip();
	for (const std::string& Name : Names)
	{
		CheckModel(Folder, Name);
	}
	if (!FarFolder.empty())
	{
		std::printf("the far sheets of %zu models: %.1f MB on the chip, were all in one battle\n", Names.size(), FarPainted / 1048576.0);
	}
	std::printf("land armour: %d checks, %d failed, %zu models\n", Checks, Failed, Names.size());
	return Failed ? 1 : 0;
}
