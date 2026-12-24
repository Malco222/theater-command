// The far vehicles' coarse shadow shapes (Battle/FarShade.h, tc.Speed.FarShade), checked in the cloud.
//
// First on three shapes whose answer is known: a cube laid in small squares comes out as its twelve triangles; a thin
// rod keeps three sides at least (it must not close up into a ribbon that throws no shadow from a sun along it); a thin
// blade tapering to an edge keeps its length (its tip must not slide up between its two faces).
//
// Then on every model of Content/Models/Battle: each far piece as LandCrowd cuts it (LandKit::SplitFar, a manned roof
// gun's cradle kept out) given its shape at each of the switch's levels (FarShade::Shape), and at levels 1 and 2 its
// shadow on level ground set beside the piece's own from twelve suns. What must hold for a piece that gets a shape:
//   - no point outside the piece's own bounds, no triangle that names a point that is not there;
//   - level 1, the level the game may ship: from any sun, the ground that one shadow has and the other lacks is nowhere
//     thicker than 0.10 m (under a line of the picture at the 140 m where the far pieces take over, in the tightest shot
//     the film takes: a 30 degree lens on 659 lines, 8.8 lines a metre), and the two differ over a tenth of the piece's
//     shadow at most;
//   - level 2, the bolder one for the Mac's measure: nowhere thicker than 0.20 m, a quarter at most;
//   - level 9, the box: twelve triangles laid both ways round, the piece's own bounds.
// A piece that gets no shape keeps her own shadow (FarShade::LeastPiece), which is counted, not failed.
// Usage: far_shade_test <Content folder> [level]   (no level: 1, 2 and 9 in turn)
#include "Battle/FarShade.h"
#include "Battle/LandKit.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using namespace LandKit;

	bool ReadFile(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In)
		{
			return false;
		}
		std::ostringstream Buffer;
		Buffer << In.rdbuf();
		Out = Buffer.str();
		return true;
	}

	/** A shape's shadow on level ground (z 0) from a sun: each point slid along the light to the ground, each triangle
	 * filled whichever way it winds, on a grid of Step metres whose least corner is (LeastX, LeastY). */
	struct FShadow
	{
		int Wide = 0, High = 0;
		std::vector<uint8_t> Lit; // (1: in the shadow)
		size_t Area() const
		{
			size_t Sum = 0;
			for (const uint8_t Each : Lit)
			{
				Sum += Each;
			}
			return Sum;
		}
	};

	void Ground(const std::vector<float>& Points, const double Light[3], std::vector<double>& OutXY)
	{
		OutXY.resize(Points.size() / 3 * 2);
		for (size_t K = 0; K < Points.size() / 3; ++K)
		{
			const double Fall = static_cast<double>(Points[K * 3 + 2]) / Light[2];
			OutXY[K * 2] = static_cast<double>(Points[K * 3]) - Light[0] * Fall;
			OutXY[K * 2 + 1] = static_cast<double>(Points[K * 3 + 1]) - Light[1] * Fall;
		}
	}

	void Fill(const std::vector<double>& XY, const std::vector<uint32_t>& Triangles, double LeastX, double LeastY, double Step, FShadow& Into)
	{
		for (size_t T = 0; T + 2 < Triangles.size(); T += 3)
		{
			const double Ax = (XY[Triangles[T] * 2] - LeastX) / Step, Ay = (XY[Triangles[T] * 2 + 1] - LeastY) / Step;
			const double Bx = (XY[Triangles[T + 1] * 2] - LeastX) / Step, By = (XY[Triangles[T + 1] * 2 + 1] - LeastY) / Step;
			const double Cx = (XY[Triangles[T + 2] * 2] - LeastX) / Step, Cy = (XY[Triangles[T + 2] * 2 + 1] - LeastY) / Step;
			const double Twice = (Bx - Ax) * (Cy - Ay) - (By - Ay) * (Cx - Ax);
			if (std::fabs(Twice) < 1e-12)
			{
				continue;
			}
			const int X0 = std::max(0, static_cast<int>(std::floor(std::min(Ax, std::min(Bx, Cx)))));
			const int X1 = std::min(Into.Wide - 1, static_cast<int>(std::ceil(std::max(Ax, std::max(Bx, Cx)))));
			const int Y0 = std::max(0, static_cast<int>(std::floor(std::min(Ay, std::min(By, Cy)))));
			const int Y1 = std::min(Into.High - 1, static_cast<int>(std::ceil(std::max(Ay, std::max(By, Cy)))));
			for (int Y = Y0; Y <= Y1; ++Y)
			{
				for (int X = X0; X <= X1; ++X)
				{
					const double Px = X + 0.5, Py = Y + 0.5;
					const double W0 = ((Bx - Px) * (Cy - Py) - (By - Py) * (Cx - Px)) / Twice;
					const double W1 = ((Cx - Px) * (Ay - Py) - (Cy - Py) * (Ax - Px)) / Twice;
					const double W2 = 1.0 - W0 - W1;
					if (W0 >= 0.0 && W1 >= 0.0 && W2 >= 0.0)
					{
						Into.Lit[static_cast<size_t>(Y) * static_cast<size_t>(Into.Wide) + static_cast<size_t>(X)] = 1;
					}
				}
			}
		}
	}

	/** How thick (metres) the ground that one shadow has and the other lacks is at most: twice the furthest that any
	 * cell of it lies from ground where the two agree. A hair-thin difference along an edge, or an aerial's line that
	 * falls between the grid's cells in one of the two, measures little; a leg, a barrel or a corner gone measures its
	 * own width. Reach (cells) the furthest looked. */
	double Thick(const FShadow& A, const FShadow& B, double Step, int Reach)
	{
		double Worst = 0.0;
		for (int Y = 0; Y < A.High; ++Y)
		{
			for (int X = 0; X < A.Wide; ++X)
			{
				const size_t At = static_cast<size_t>(Y) * static_cast<size_t>(A.Wide) + static_cast<size_t>(X);
				if (A.Lit[At] == B.Lit[At])
				{
					continue;
				}
				double Near = static_cast<double>(Reach + 1);
				for (int Dy = -Reach; Dy <= Reach; ++Dy)
				{
					const int Ny = Y + Dy;
					for (int Dx = -Reach; Dx <= Reach; ++Dx)
					{
						const int Nx = X + Dx;
						const double Far = std::sqrt(static_cast<double>(Dx * Dx + Dy * Dy));
						if (Far >= Near)
						{
							continue;
						}
						// (beyond the grid both are unshadowed: they agree there)
						bool bAgree = true;
						if (Ny >= 0 && Ny < A.High && Nx >= 0 && Nx < A.Wide)
						{
							const size_t There = static_cast<size_t>(Ny) * static_cast<size_t>(A.Wide) + static_cast<size_t>(Nx);
							bAgree = A.Lit[There] == B.Lit[There];
						}
						if (bAgree)
						{
							Near = Far;
						}
					}
				}
				Worst = std::max(Worst, Near);
			}
		}
		return 2.0 * Worst * Step;
	}
}

namespace
{
	/** A closed tube of Sides sides about the z axis from z 0 to High, the radius RadiusLow at its foot and RadiusHigh
	 * at its top (0: it ends in a point... never asked), in Rings rings, with a fan over each end. */
	void Tube(int Sides, int Rings, double RadiusLow, double RadiusHigh, double High, std::vector<float>& Points, std::vector<uint32_t>& Triangles)
	{
		Points.clear();
		Triangles.clear();
		for (int R = 0; R <= Rings; ++R)
		{
			const double T = static_cast<double>(R) / Rings, Radius = RadiusLow + (RadiusHigh - RadiusLow) * T;
			for (int S = 0; S < Sides; ++S)
			{
				const double Angle = 6.283185307179586 * S / Sides;
				Points.push_back(static_cast<float>(Radius * std::cos(Angle)));
				Points.push_back(static_cast<float>(Radius * std::sin(Angle)));
				Points.push_back(static_cast<float>(High * T));
			}
		}
		const auto At = [Sides](int R, int S) { return static_cast<uint32_t>(R * Sides + (S % Sides)); };
		for (int R = 0; R < Rings; ++R)
		{
			for (int S = 0; S < Sides; ++S)
			{
				const uint32_t Four[6] = { At(R, S), At(R, S + 1), At(R + 1, S + 1), At(R, S), At(R + 1, S + 1), At(R + 1, S) };
				Triangles.insert(Triangles.end(), Four, Four + 6);
			}
		}
		for (int S = 1; S + 1 < Sides; ++S)
		{
			const uint32_t Low[3] = { At(0, 0), At(0, S + 1), At(0, S) }, Top[3] = { At(Rings, 0), At(Rings, S), At(Rings, S + 1) };
			Triangles.insert(Triangles.end(), Low, Low + 3);
			Triangles.insert(Triangles.end(), Top, Top + 3);
		}
	}

	void Bounds(const std::vector<float>& Points, float Least[3], float Most[3])
	{
		for (int Axis = 0; Axis < 3; ++Axis)
		{
			Least[Axis] = 1e9f;
			Most[Axis] = -1e9f;
		}
		for (size_t K = 0; K < Points.size(); ++K)
		{
			Least[K % 3] = std::min(Least[K % 3], Points[K]);
			Most[K % 3] = std::max(Most[K % 3], Points[K]);
		}
	}

	/** The three shapes whose answer is known. */
	int Known()
	{
		int Failures = 0;
		std::vector<float> Points, Out;
		std::vector<uint32_t> Triangles, OutTriangles;
		float Least[3], Most[3];
		// A cube a metre each way, each face laid in 4 by 4 squares, every face with points of its own (as the model
		// files lay a box): 192 triangles.
		for (int Axis = 0; Axis < 3; ++Axis)
		{
			for (int Side = 0; Side < 2; ++Side)
			{
				const uint32_t First = static_cast<uint32_t>(Points.size() / 3);
				for (int V = 0; V <= 4; ++V)
				{
					for (int W = 0; W <= 4; ++W)
					{
						float P[3];
						P[Axis] = static_cast<float>(Side);
						P[(Axis + 1) % 3] = 0.25f * static_cast<float>(V);
						P[(Axis + 2) % 3] = 0.25f * static_cast<float>(W);
						Points.insert(Points.end(), P, P + 3);
					}
				}
				for (int V = 0; V < 4; ++V)
				{
					for (int W = 0; W < 4; ++W)
					{
						const uint32_t A = First + static_cast<uint32_t>(V * 5 + W), B = A + 5, C = B + 1, D = A + 1;
						const uint32_t Out6[6] = { A, B, C, A, C, D }, In6[6] = { A, C, B, A, D, C };
						Triangles.insert(Triangles.end(), Side ? Out6 : In6, (Side ? Out6 : In6) + 6);
					}
				}
			}
		}
		bool bOk = FarShade::Coarse(Points, Triangles, 0.05, Out, OutTriangles);
		Bounds(Out, Least, Most);
		bOk = bOk && OutTriangles.size() / 3 == 12 && Out.size() / 3 == 8;
		for (int Axis = 0; Axis < 3; ++Axis)
		{
			bOk = bOk && std::fabs(Least[Axis]) < 1e-6f && std::fabs(Most[Axis] - 1.0f) < 1e-6f;
		}
		std::printf("  %s a cube of 192 triangles comes out as %zu on %zu points\n", bOk ? "ok  " : "FAIL", OutTriangles.size() / 3, Out.size() / 3);
		Failures += bOk ? 0 : 1;
		// A rod 2 cm thick and 1.5 m long, twelve sides, six rings: far thinner than the give, and still a rod after.
		Tube(12, 6, 0.01, 0.01, 1.5, Points, Triangles);
		bOk = FarShade::Coarse(Points, Triangles, 0.05, Out, OutTriangles);
		Bounds(Out, Least, Most);
		bOk = bOk && OutTriangles.size() < Triangles.size() && Most[0] - Least[0] > 0.012f && Most[1] - Least[1] > 0.012f && Most[2] - Least[2] > 1.49f;
		std::printf("  %s a rod of %zu triangles comes out as %zu, %.3f by %.3f m thick and %.2f m long\n", bOk ? "ok  " : "FAIL", Triangles.size() / 3, OutTriangles.size() / 3,
			Most[0] - Least[0], Most[1] - Least[1], Most[2] - Least[2]);
		Failures += bOk ? 0 : 1;
		// A blade: 0.6 m wide, 3 cm thick at its root and tapering over 0.4 m to an edge, in eight steps (a mudguard's
		// tip). Two faces that nearly lie on one another: the planes alone let its edge slide up between them.
		Points.clear();
		Triangles.clear();
		for (int R = 0; R <= 8; ++R)
		{
			const float Z = 0.05f * static_cast<float>(R), Half = 0.015f * static_cast<float>(R) / 8.0f;
			const float Ring[4][3] = { { 0.0f, -Half, Z }, { 0.6f, -Half, Z }, { 0.6f, Half, Z }, { 0.0f, Half, Z } };
			for (const float* P : Ring)
			{
				Points.insert(Points.end(), P, P + 3);
			}
		}
		for (uint32_t R = 0; R < 8; ++R)
		{
			for (uint32_t S = 0; S < 4; ++S)
			{
				const uint32_t A = R * 4 + S, B = R * 4 + (S + 1) % 4, C = B + 4, D = A + 4;
				const uint32_t Four[6] = { A, B, C, A, C, D };
				Triangles.insert(Triangles.end(), Four, Four + 6);
			}
		}
		const uint32_t Root[6] = { 32, 33, 34, 32, 34, 35 };
		Triangles.insert(Triangles.end(), Root, Root + 6);
		bOk = FarShade::Coarse(Points, Triangles, 0.05, Out, OutTriangles);
		Bounds(Out, Least, Most);
		bOk = bOk && OutTriangles.size() < Triangles.size() && Least[2] < 0.051f && Most[2] > 0.399f && Most[0] - Least[0] > 0.599f;
		std::printf("  %s a tapering blade of %zu triangles comes out as %zu, from z %.2f to %.2f m\n", bOk ? "ok  " : "FAIL", Triangles.size() / 3, OutTriangles.size() / 3, Least[2],
			Most[2]);
		Failures += bOk ? 0 : 1;
		return Failures;
	}

	/** Every model's far pieces at one level. */
	int Models(const std::string& Content, const std::vector<std::string>& Files, int Level)
	{
		const double Step = 0.025;
		const double MostThick = Level == 1 ? 0.10 : 0.20, MostShare = Level == 1 ? 0.10 : 0.25;
		int Failures = 0, Vehicles = 0, Pieces = 0, Shaped = 0, Kept = 0;
		size_t Before = 0, After = 0, All = 0;
		double WorstOff = 0.0, WorstShare = 0.0;
		std::string WorstOffOf, WorstShareOf;
		std::printf("LEVEL %d\n", Level);
		for (const std::string& File : Files)
		{
			std::string Text, Error;
			if (!ReadFile(Content + "/Models/Battle/" + File, Text))
			{
				std::printf("  FAIL cannot read %s\n", File.c_str());
				++Failures;
				continue;
			}
			Dress D;
			Model M;
			if (!M.Load(Text, D, Error))
			{
				// (a file that is no vehicle's, or wants another nation's dress: not this test's to judge)
				continue;
			}
			std::vector<uint8_t> KeepOut(M.Bodies.size(), 0);
			for (size_t B = 0; B < M.Bodies.size(); ++B)
			{
				KeepOut[B] = ShownWhileManned(M, M.Bodies[B]);
			}
			FarSplit Split;
			SplitFar(M, Split, &KeepOut);
			if (Split.Empty())
			{
				continue;
			}
			++Vehicles;
			const FarPiece* Each[3] = { &Split.Pieces[0], &Split.Pieces[1], &Split.Open };
			const char* Named[3] = { "hull", "turret", "lid up" };
			for (int P = 0; P < 3; ++P)
			{
				const Mesh& Own = Each[P]->Merged;
				if (Each[P]->Empty())
				{
					continue;
				}
				++Pieces;
				std::vector<float> Points;
				std::vector<uint32_t> Triangles;
				const size_t OwnTriangles = Own.Triangles.size() / 3;
				All += OwnTriangles;
				if (!FarShade::Shape(Own.Points, Own.Triangles, Level, Points, Triangles))
				{
					++Kept;
					if (Level == FarShade::BoxLevel || !Points.empty() || !Triangles.empty())
					{
						std::printf("  FAIL %-22s %-7s %5zu triangles: no box, or a refusal that left something behind\n", File.c_str(), Named[P], OwnTriangles);
						++Failures;
					}
					continue;
				}
				++Shaped;
				Before += OwnTriangles;
				After += Triangles.size() / 3;
				std::string Why;
				if (Level != FarShade::BoxLevel && Triangles.size() * 5 > Own.Triangles.size() * 4)
				{
					Why = "more than four fifths of her triangles left";
				}
				float Least[3], Most[3], CoarseLeast[3], CoarseMost[3];
				Bounds(Own.Points, Least, Most);
				Bounds(Points, CoarseLeast, CoarseMost);
				for (int Axis = 0; Axis < 3 && Why.empty(); ++Axis)
				{
					if (CoarseLeast[Axis] < Least[Axis] - 1e-4f || CoarseMost[Axis] > Most[Axis] + 1e-4f)
					{
						Why = "a point outside the piece's bounds";
					}
					if (Level == FarShade::BoxLevel && (CoarseLeast[Axis] != Least[Axis] || CoarseMost[Axis] != Most[Axis] || Triangles.size() != 72))
					{
						Why = "not the piece's box";
					}
				}
				for (const uint32_t Corner : Triangles)
				{
					if (Corner >= Points.size() / 3 && Why.empty())
					{
						Why = "a triangle names a point that is not there";
					}
				}
				if (Level == FarShade::BoxLevel)
				{
					if (!Why.empty())
					{
						std::printf("  FAIL %-22s %-7s %s\n", File.c_str(), Named[P], Why.c_str());
						++Failures;
					}
					continue;
				}
				// (the piece stood on level ground: its lowest point on it, as a vehicle's tracks or wheels are)
				std::vector<float> OwnUp = Own.Points, CoarseUp = Points;
				for (size_t K = 2; K < OwnUp.size(); K += 3)
				{
					OwnUp[K] -= Least[2];
				}
				for (size_t K = 2; K < CoarseUp.size(); K += 3)
				{
					CoarseUp[K] -= Least[2];
				}
				double PieceOff = 0.0, PieceShare = 0.0;
				for (int Sun = 0; Sun < 12 && Why.empty(); ++Sun)
				{
					const double High = (Sun % 3 == 0 ? 25.0 : Sun % 3 == 1 ? 45.0 : 70.0) * 3.14159265358979 / 180.0;
					const double Round = (15.0 + 90.0 * (Sun / 3) + 20.0 * (Sun % 3)) * 3.14159265358979 / 180.0;
					// (the way the light travels: down, and away from the sun)
					const double Light[3] = { -std::cos(High) * std::cos(Round), -std::cos(High) * std::sin(Round), -std::sin(High) };
					std::vector<double> OwnXY, CoarseXY;
					Ground(OwnUp, Light, OwnXY);
					Ground(CoarseUp, Light, CoarseXY);
					double LeastX = 1e9, LeastY = 1e9, MostX = -1e9, MostY = -1e9;
					for (size_t K = 0; K < OwnXY.size(); K += 2)
					{
						LeastX = std::min(LeastX, OwnXY[K]);
						MostX = std::max(MostX, OwnXY[K]);
						LeastY = std::min(LeastY, OwnXY[K + 1]);
						MostY = std::max(MostY, OwnXY[K + 1]);
					}
					LeastX -= 1.0;
					LeastY -= 1.0;
					FShadow OwnShadow, CoarseShadow;
					OwnShadow.Wide = CoarseShadow.Wide = static_cast<int>((MostX + 1.0 - LeastX) / Step) + 1;
					OwnShadow.High = CoarseShadow.High = static_cast<int>((MostY + 1.0 - LeastY) / Step) + 1;
					OwnShadow.Lit.assign(static_cast<size_t>(OwnShadow.Wide) * static_cast<size_t>(OwnShadow.High), 0);
					CoarseShadow.Lit = OwnShadow.Lit;
					Fill(OwnXY, Own.Triangles, LeastX, LeastY, Step, OwnShadow);
					Fill(CoarseXY, Triangles, LeastX, LeastY, Step, CoarseShadow);
					size_t Differ = 0;
					for (size_t K = 0; K < OwnShadow.Lit.size(); ++K)
					{
						Differ += OwnShadow.Lit[K] != CoarseShadow.Lit[K] ? 1 : 0;
					}
					const size_t Area = OwnShadow.Area();
					PieceShare = std::max(PieceShare, Area > 0 ? static_cast<double>(Differ) / static_cast<double>(Area) : 0.0);
					PieceOff = std::max(PieceOff, Thick(OwnShadow, CoarseShadow, Step, 5));
				}
				if (Why.empty() && PieceOff > MostThick + 1e-9)
				{
					Why = "her shadow differs from the piece's own by more than the level allows somewhere";
				}
				if (Why.empty() && PieceShare > MostShare)
				{
					Why = "her shadow differs from the piece's own over more of it than the level allows";
				}
				if (PieceOff > WorstOff)
				{
					WorstOff = PieceOff;
					WorstOffOf = File + " " + Named[P];
				}
				if (PieceShare > WorstShare)
				{
					WorstShare = PieceShare;
					WorstShareOf = File + " " + Named[P];
				}
				std::printf("  %s %-22s %-7s %5zu -> %4zu triangles  shadows differ by %.3f m at most, over %4.1f%%%s%s\n", Why.empty() ? "ok  " : "FAIL", File.c_str(), Named[P],
					OwnTriangles, Triangles.size() / 3, PieceOff, 100.0 * PieceShare, Why.empty() ? "" : "  ", Why.c_str());
				Failures += Why.empty() ? 0 : 1;
			}
		}
		std::printf("level %d: %d models with far pieces, %d pieces of %zu triangles: %d with a shape (%zu triangles for %zu), %d keep their own shadow; in all %zu triangles thrown for %zu (a %.1fth)\n",
			Level, Vehicles, Pieces, All, Shaped, After, Before, Kept, All - Before + After, All, All - Before + After > 0 ? static_cast<double>(All) / static_cast<double>(All - Before + After) : 0.0);
		if (Level != FarShade::BoxLevel)
		{
			std::printf("level %d: thickest difference of two shadows %.3f m (%s); worst share of a shadow that differs %.1f%% (%s)\n", Level, WorstOff, WorstOffOf.c_str(),
				100.0 * WorstShare, WorstShareOf.c_str());
		}
		if (Vehicles < 40 || Shaped < 40)
		{
			std::printf("  FAIL too few models read or shaped: the test is not looking at the game's vehicles\n");
			++Failures;
		}
		return Failures;
	}
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		std::printf("usage: far_shade_test <Content folder> [level]\n");
		return 2;
	}
	const std::string Content = argv[1];
	std::vector<std::string> Files;
	for (const auto& Entry : std::filesystem::directory_iterator(Content + "/Models/Battle"))
	{
		if (Entry.path().extension() == ".json")
		{
			Files.push_back(Entry.path().filename().string());
		}
	}
	std::sort(Files.begin(), Files.end());
	std::printf("THE FAR PIECES' COARSE SHADOW SHAPES (%zu model files)\n", Files.size());
	int Failures = Known();
	const int Levels[3] = { 1, 2, FarShade::BoxLevel };
	for (const int Level : Levels)
	{
		if (argc < 3 || std::atoi(argv[2]) == Level)
		{
			Failures += Models(Content, Files, Level);
		}
	}
	std::printf(Failures == 0 ? "FAR SHADE: all ok\n" : "FAR SHADE: %d FAILED\n", Failures);
	return Failures == 0 ? 0 : 1;
}
