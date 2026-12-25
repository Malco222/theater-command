// The replay map's cloud test (Tools/replay_map/run.sh): the shipped battles' recordings read as the game reads them
// (LandFeed::ReadRecording) and laid as the map (LandReplay::Build); a live battle's views made by hand, his side's and
// the enemy's before and after they are met; the 20 seconds played at 30 frames a second; and the screen's words, keys
// and the ship list's row read from their files.

#include "Battle/LandFeed.h"
#include "Battle/LandReplay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Failed = 0, Passed = 0;

	void Check(bool bOk, const std::string& What)
	{
		if (bOk)
		{
			++Passed;
		}
		else
		{
			++Failed;
			std::printf("FAIL: %s\n", What.c_str());
		}
	}

	bool Near(double A, double B, double Room = 1.0e-6)
	{
		return std::fabs(A - B) <= Room;
	}

	std::string ReadFile(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream S;
		S << In.rdbuf();
		return S.str();
	}

	/** Whether a point lies in a shape (even-odd over all its rings). */
	bool InShape(const LandReplay::Shape& S, double X, double Y)
	{
		bool bIn = false;
		for (const std::vector<std::pair<double, double>>& Ring : S.Rings)
		{
			for (size_t K = 0, J = Ring.size() - 1; K < Ring.size(); J = K++)
			{
				const std::pair<double, double>& A = Ring[K];
				const std::pair<double, double>& B = Ring[J];
				if ((A.second > Y) != (B.second > Y) && X < (B.first - A.first) * (Y - A.second) / (B.second - A.second) + A.first)
				{
					bIn = !bIn;
				}
			}
		}
		return bIn;
	}

	/** How many of the map's shapes of a look (-1: of any) hold a point. */
	int ShapesAt(const LandReplay::Map& M, double X, double Y, int Look)
	{
		int Count = 0;
		for (const LandReplay::Shape& S : M.Shapes)
		{
			if ((Look < 0 || static_cast<int>(S.Kind) == Look) && InShape(S, X, Y))
			{
				++Count;
			}
		}
		return Count;
	}

	/** The sharpest turn along any ring of the map's shapes (degrees); the count of level-then-upright corners (a cell's
	 * step: two stretches each level or upright, meeting square); and the count of turns sharper than 46 degrees where a
	 * stretch is longer than Short metres (a corner the eye would see). */
	void Turns(const LandReplay::Map& M, double Short, double& OutSharpest, size_t& OutSquare, size_t& OutSeen)
	{
		OutSharpest = 0.0;
		OutSquare = 0;
		OutSeen = 0;
		for (const LandReplay::Shape& S : M.Shapes)
		{
			// (fieldworks are dug square: their corners are the cells' own, checked as such in Shipped)
			if (S.Kind == LandReplay::Look::Works)
			{
				continue;
			}
			for (const std::vector<std::pair<double, double>>& Ring : S.Rings)
			{
				const size_t N = Ring.size();
				for (size_t K = 0; K < N; ++K)
				{
					const std::pair<double, double>& A = Ring[(K + N - 1) % N];
					const std::pair<double, double>& B = Ring[K];
					const std::pair<double, double>& C = Ring[(K + 1) % N];
					const double Ux = B.first - A.first, Uy = B.second - A.second, Vx = C.first - B.first, Vy = C.second - B.second;
					const double Lu = std::hypot(Ux, Uy), Lv = std::hypot(Vx, Vy);
					if (Lu < 1.0e-9 || Lv < 1.0e-9)
					{
						continue;
					}
					const double Turn = std::acos(std::clamp((Ux * Vx + Uy * Vy) / (Lu * Lv), -1.0, 1.0)) * 180.0 / 3.14159265358979323846;
					OutSharpest = std::max(OutSharpest, Turn);
					if (Turn > 46.0 && std::max(Lu, Lv) > Short)
					{
						++OutSeen;
					}
					const bool bLevelU = std::fabs(Uy) < 1.0e-9 || std::fabs(Ux) < 1.0e-9, bLevelV = std::fabs(Vy) < 1.0e-9 || std::fabs(Vx) < 1.0e-9;
					if (bLevelU && bLevelV && std::fabs(Turn - 90.0) < 1.0e-6)
					{
						++OutSquare;
					}
				}
			}
		}
	}

	/** A shipped battle's recording, laid as the map, and checked against the recording itself. */
	void Shipped(const std::string& Path)
	{
		const std::string Name = Path.substr(Path.find_last_of('/') + 1);
		LandFeed::Recording Rec;
		std::string Why;
		const bool bRead = LandFeed::ReadRecording(ReadFile(Path), Rec, Why);
		Check(bRead, Name + ": the recording reads (" + Why + ")");
		if (!bRead)
		{
			return;
		}
		LandReplay::Map M;
		const bool bBuilt = LandReplay::Build(Rec, M, Why);
		Check(bBuilt, Name + ": the map is laid (" + Why + ")");
		Check(!M.bUnfound, Name + ": a film's map shows every block, so its key has no NOT YET FOUND");
		if (!bBuilt)
		{
			return;
		}
		Check(Near(M.W, Rec.Ground.W) && Near(M.H, Rec.Ground.H), Name + ": the map is the field's size");
		Check(Near(M.T0, Rec.Views.front().T) && Near(M.T1, Rec.Views.back().T), Name + ": the replay spans the first view to the last");
		Check(M.Me == -1, Name + ": a film's map is nobody's (both sides seen)");

		// Every unit of every view is a piece, with a mark for each view it is in, at the place the view has it.
		size_t Units = 0, Marks = 0, Wrong = 0;
		for (const LandFeed::View& V : Rec.Views)
		{
			for (const LandFeed::Unit& U : V.Units)
			{
				++Units;
				const LandReplay::Piece* P = nullptr;
				for (const LandReplay::Piece& Each : M.Pieces)
				{
					if (Each.Id == U.Id)
					{
						P = &Each;
					}
				}
				if (!P)
				{
					++Wrong;
					continue;
				}
				const LandReplay::Pose At = LandReplay::PoseAt(*P, V.T);
				if (!At.bThere || !Near(At.X, U.X, 1.0e-6) || !Near(At.Y, U.Y, 1.0e-6) || !At.bSeen)
				{
					++Wrong;
				}
			}
		}
		for (const LandReplay::Piece& P : M.Pieces)
		{
			Marks += P.Marks.size();
		}
		Check(Units > 0 && Wrong == 0, Name + ": every unit of every view stands on the map where the view has it (" + std::to_string(Wrong) + " wrong of " + std::to_string(Units) + ")");
		Check(Marks == Units, Name + ": a mark for each unit of each view (" + std::to_string(Marks) + " of " + std::to_string(Units) + ")");

		// Its sizes are its block's.
		size_t SizeWrong = 0;
		for (const LandReplay::Piece& P : M.Pieces)
		{
			for (const LandFeed::Block& B : Rec.Blocks)
			{
				if (B.Id == P.Id && B.W > 0.0 && (!Near(P.W, B.W) || !Near(P.D, B.D) || P.Kind != B.Kind))
				{
					++SizeWrong;
				}
			}
		}
		Check(SizeWrong == 0, Name + ": each piece has its block's frontage, depth and kind");

		// Halfway between two views a block stands halfway between its two places.
		const LandReplay::Piece& First = M.Pieces.front();
		if (First.Marks.size() >= 3)
		{
			size_t K = First.Marks.size() / 2;
			const LandReplay::Mark& A = First.Marks[K];
			const LandReplay::Mark& B = First.Marks[K + 1];
			const LandReplay::Pose Mid = LandReplay::PoseAt(First, (A.T + B.T) * 0.5);
			Check(Near(Mid.X, (A.X + B.X) * 0.5, 1.0e-6) && Near(Mid.Y, (A.Y + B.Y) * 0.5, 1.0e-6), Name + ": between two views, the place in proportion");
		}

		// The ground, traced and smoothed (LandReplay::Shape): read at four points a cell across and up, no point in two
		// shapes of one look; the middle of every cell whose eight neighbours share its look in a shape of that look, and
		// of every cell whose eight have none of a look in no shape of it; nothing shaded farther than the next cell from a
		// cell of its look; each look's area near its cells'; every ring smooth (no turn of a right angle, none over
		// 46 but between stretches under a third of a cell, no cell's square step); and its bands for the screen (a screen unit of 2.8 m, as on his screen) inside the field, never
		// over one another, their area the shapes'.
		const LandFeed::Field& F = Rec.Ground;
		auto LookAt = [&](int C, int R) -> int
		{
			C = std::clamp(C, 0, F.Cols - 1);
			R = std::clamp(R, 0, F.Rows - 1);
			const size_t G = F.Ground[static_cast<size_t>(R) * static_cast<size_t>(F.Cols) + static_cast<size_t>(C)];
			LandReplay::Look L = LandReplay::Look::Woods;
			return G < F.Grounds.size() && LandReplay::LookOf(F.Grounds[G], L) ? static_cast<int>(L) : -1;
		};
		size_t Twice = 0, Missed = 0, Spilled = 0, Stray = 0, Cells = 0, Samples = 0;
		double Area[LandReplay::Looks] = {}, CellArea[LandReplay::Looks] = {};
		const double Quarter = F.Cell / 4.0;
		for (int R = 0; R < F.Rows; ++R)
		{
			for (int C = 0; C < F.Cols; ++C)
			{
				const int L = LookAt(C, R);
				bool bAllSame = true, bNoneOf[LandReplay::Looks] = { true, true, true, true };
				for (int Dr = -1; Dr <= 1; ++Dr)
				{
					for (int Dc = -1; Dc <= 1; ++Dc)
					{
						const int N = LookAt(C + Dc, R + Dr);
						bAllSame = bAllSame && N == L;
						if (N >= 0)
						{
							bNoneOf[N] = false;
						}
					}
				}
				const double Mx = (C + 0.5) * F.Cell, My = (R + 0.5) * F.Cell;
				if (L >= 0)
				{
					++Cells;
					CellArea[L] += (std::min(F.W, (C + 1) * F.Cell) - C * F.Cell) * (std::min(F.H, (R + 1) * F.Cell) - R * F.Cell);
					if (bAllSame && ShapesAt(M, Mx, My, L) != 1)
					{
						++Missed;
					}
				}
				for (int K = 0; K < LandReplay::Looks; ++K)
				{
					if (bNoneOf[K] && ShapesAt(M, Mx, My, K) > 0)
					{
						++Spilled;
					}
				}
				for (int J = 0; J < 4; ++J)
				{
					for (int I = 0; I < 4; ++I)
					{
						const double X = C * F.Cell + (I + 0.5) * Quarter, Y = R * F.Cell + (J + 0.5) * Quarter;
						if (X > F.W || Y > F.H)
						{
							continue;
						}
						++Samples;
						for (int K = 0; K < LandReplay::Looks; ++K)
						{
							const int Holding = ShapesAt(M, X, Y, K);
							if (Holding > 1)
							{
								++Twice;
							}
							if (Holding > 0)
							{
								Area[K] += Quarter * Quarter;
								bool bNear = false;
								for (int Dr = -1; Dr <= 1 && !bNear; ++Dr)
								{
									for (int Dc = -1; Dc <= 1 && !bNear; ++Dc)
									{
										bNear = LookAt(C + Dc, R + Dr) == K;
									}
								}
								if (!bNear)
								{
									++Stray;
								}
							}
						}
					}
				}
			}
		}
		bool bAreas = true;
		std::string Areas;
		for (int L = 0; L < LandReplay::Looks; ++L)
		{
			if (CellArea[L] > 0.0)
			{
				const double Ratio = Area[L] / CellArea[L];
				bAreas = bAreas && Ratio > 0.8 && Ratio < 1.2;
				Areas += (Areas.empty() ? "" : ", ") + std::to_string(static_cast<int>(std::lround(Ratio * 100.0))) + "%";
			}
			else
			{
				bAreas = bAreas && Area[L] == 0.0;
			}
		}
		double Sharpest = 0.0;
		size_t Square = 0, Seen = 0, Points = 0, Rings = 0;
		Turns(M, 0.3 * F.Cell, Sharpest, Square, Seen);
		for (const LandReplay::Shape& S : M.Shapes)
		{
			Rings += S.Rings.size();
			for (const std::vector<std::pair<double, double>>& Ring : S.Rings)
			{
				Points += Ring.size();
			}
		}
		Check(Cells > 0 && !M.Shapes.empty(), Name + ": the field has woods, town or wet ground, traced as shapes");
		Check(Twice == 0, Name + ": no point lies in two shapes of one look (" + std::to_string(Twice) + " of " + std::to_string(Samples) + ")");
		Check(Missed == 0, Name + ": the middle of every cell amid its own look lies in one shape of that look (" + std::to_string(Missed) + " not)");
		Check(Spilled == 0, Name + ": the middle of a cell with none of a look round it lies in no shape of that look (" + std::to_string(Spilled) + " do)");
		Check(Stray == 0, Name + ": nothing shaded farther than the next cell from a cell of its look (" + std::to_string(Stray) + " points)");
		Check(bAreas, Name + ": each look's shaded area is within a fifth of its cells' (" + Areas + ")");
		Check(Sharpest <= 90.0 && Square == 0 && Seen == 0, Name + ": every edge smooth: no turn of a right angle or more, even at the tip of a spur a cell wide (" + std::to_string(static_cast<int>(std::lround(Sharpest))) + "), none over 46 but on stretches under a third of a cell (" + std::to_string(Seen) + "), no square step (" + std::to_string(Square) + ")");
		// Fieldworks (DUG IN): dug square as the rules dig them, so each ring runs on the cells' own corners and turns
		// only square; the key's DUG IN stands where the field has some.
		size_t WorksRings = 0, OffGrid = 0, Slanted = 0;
		for (const LandReplay::Shape& S : M.Shapes)
		{
			if (S.Kind != LandReplay::Look::Works)
			{
				continue;
			}
			for (const std::vector<std::pair<double, double>>& Ring : S.Rings)
			{
				++WorksRings;
				const size_t N = Ring.size();
				for (size_t K = 0; K < N; ++K)
				{
					const double Gx = Ring[K].first / F.Cell, Gy = Ring[K].second / F.Cell;
					if (std::fabs(Gx - std::round(Gx)) > 1.0e-6 || std::fabs(Gy - std::round(Gy)) > 1.0e-6)
					{
						++OffGrid;
					}
					const std::pair<double, double>& B = Ring[(K + 1) % N];
					if (std::fabs(B.first - Ring[K].first) > 1.0e-6 && std::fabs(B.second - Ring[K].second) > 1.0e-6)
					{
						++Slanted;
					}
				}
			}
		}
		Check(M.bWorks == (CellArea[static_cast<int>(LandReplay::Look::Works)] > 0.0) && (M.bWorks == (WorksRings > 0)), Name + ": DUG IN stands in the key just where the field has fieldworks (" + std::to_string(WorksRings) + " rings)");
		Check(OffGrid == 0 && Slanted == 0, Name + ": the fieldworks are dug square, on the cells' own corners (" + std::to_string(OffGrid) + " off them, " + std::to_string(Slanted) + " slanting)");
		const double Step = 2.8;
		const std::vector<LandReplay::Patch>& Bands = LandReplay::BandsOf(M, Step);
		size_t BandsOut = 0, BandsOver = 0;
		double BandArea[LandReplay::Looks] = {};
		for (size_t K = 0; K < Bands.size(); ++K)
		{
			const LandReplay::Patch& P = Bands[K];
			if (P.X0 < -1.0e-6 || P.Y0 < -1.0e-6 || P.X1 > F.W + 1.0e-6 || P.Y1 > F.H + 1.0e-6 || P.X1 <= P.X0 || P.Y1 <= P.Y0)
			{
				++BandsOut;
			}
			BandArea[static_cast<int>(P.Kind)] += (P.X1 - P.X0) * (P.Y1 - P.Y0);
		}
		// (bands of one look over one another: each band's middle in no other band of its look)
		for (size_t K = 0; K < Bands.size(); ++K)
		{
			const double X = 0.5 * (Bands[K].X0 + Bands[K].X1), Y = 0.5 * (Bands[K].Y0 + Bands[K].Y1);
			for (size_t J = 0; J < Bands.size(); ++J)
			{
				if (J != K && Bands[J].Kind == Bands[K].Kind && X > Bands[J].X0 && X < Bands[J].X1 && Y > Bands[J].Y0 && Y < Bands[J].Y1)
				{
					++BandsOver;
				}
			}
		}
		bool bBandAreas = true;
		for (int L = 0; L < LandReplay::Looks; ++L)
		{
			bBandAreas = bBandAreas && std::fabs(BandArea[L] - Area[L]) <= 0.05 * std::max(Area[L], 1.0) + 1.0;
		}
		Check(BandsOut == 0 && BandsOver == 0, Name + ": the bands lie inside the field, never over one another (" + std::to_string(BandsOut) + " out, " + std::to_string(BandsOver) + " over)");
		Check(bBandAreas, Name + ": the bands cover what the shapes do, within a twentieth");
		Check(&LandReplay::BandsOf(M, Step * 1.005) == &Bands && Bands.size() == LandReplay::BandsOf(M, Step).size(), Name + ": the bands are laid once for a size of map");
		Check(Bands.size() < 6000, Name + ": a few thousand bands at most to fill (" + std::to_string(Bands.size()) + ")");
		const size_t Squares = Samples;

		// The ways: from the first mark to the last, each kept point at least a step from the one before, never longer
		// than the marks' own path, never shorter than the straight line.
		size_t WayWrong = 0, Movers = 0;
		for (const LandReplay::Piece& P : M.Pieces)
		{
			const std::vector<std::pair<double, double>> Way = LandReplay::WayTo(P, M.T1);
			double Walked = 0.0;
			for (size_t K = 1; K < P.Marks.size(); ++K)
			{
				Walked += std::hypot(P.Marks[K].X - P.Marks[K - 1].X, P.Marks[K].Y - P.Marks[K - 1].Y);
			}
			const double Straight = std::hypot(P.Marks.back().X - P.Marks.front().X, P.Marks.back().Y - P.Marks.front().Y);
			const double Long = LandReplay::Length(Way);
			if (Way.empty() || !Near(Way.front().first, P.Marks.front().X) || !Near(Way.back().first, P.Marks.back().X) || !Near(Way.back().second, P.Marks.back().Y)
				|| Long > Walked + 1.0e-6 || Long < Straight - 1.0e-6)
			{
				++WayWrong;
			}
			for (size_t K = 1; K + 1 < P.Way.size(); ++K)
			{
				if (std::hypot(P.Way[K].X - P.Way[K - 1].X, P.Way[K].Y - P.Way[K - 1].Y) < LandReplay::WayStep - 1.0e-6)
				{
					++WayWrong;
				}
			}
			if (Long >= LandReplay::LeastMove)
			{
				++Movers;
			}
		}
		Check(WayWrong == 0, Name + ": every way runs from the first mark to the last, a step apart, between the path and the straight line");
		Check(Movers > 0, Name + ": some blocks moved far enough to leave a trace (" + std::to_string(Movers) + " of " + std::to_string(M.Pieces.size()) + ")");
		std::printf("  %s: %zu pieces, %zu marks, %zu shapes (%zu rings, %zu points) for %zu cells (%zu points read; areas %s of the cells'), %zu bands at %.1f m, sharpest turn %.0f degrees, %zu traces, %.1f s of battle\n", Name.c_str(), M.Pieces.size(), Marks,
			M.Shapes.size(), Rings, Points, Cells, Squares, Areas.c_str(), Bands.size(), Step, Sharpest, Movers, M.T1 - M.T0);
	}

	/** A live battle's views made by hand: his side 0, the enemy met at 20 s. */
	void Live()
	{
		LandFeed::Recording Rec;
		Rec.bLive = true;
		Rec.Me = 0;
		Rec.Ground.W = 1000.0;
		Rec.Ground.H = 800.0;
		Rec.Title = "A test field";
		Rec.Sides[0].Adj = "British";
		Rec.Sides[1].Adj = "German";
		LandFeed::Block Mine, Theirs;
		Mine.Id = 1;
		Mine.Side = 0;
		Mine.Kind = "arm";
		Mine.W = 130.0;
		Mine.D = 60.0;
		Theirs.Id = 2;
		Theirs.Side = 1;
		Theirs.Kind = "inf";
		Theirs.W = 150.0;
		Theirs.D = 40.0;
		Rec.Blocks = { Mine, Theirs };
		for (int T = 0; T <= 40; ++T)
		{
			LandFeed::View V;
			V.T = T;
			LandFeed::Unit A, B;
			A.Id = 1;
			A.Side = 0;
			A.X = 100.0 + 10.0 * T;
			A.Y = 100.0;
			A.Face = 1.5707963267948966;
			A.State = T >= 35 ? "routing" : "steady";
			B.Id = 2;
			B.Side = 1;
			B.X = 700.0;
			B.Y = 600.0 - 5.0 * T;
			B.State = T >= 38 ? "gone" : "steady";
			B.bKnown = T >= 20;
			V.Units = { A, B };
			Rec.Views.push_back(V);
		}
		// (a view twice at one time: the later stands)
		LandFeed::View Again = Rec.Views.back();
		Again.Units[0].X = 520.0;
		Rec.Views.push_back(Again);
		LandReplay::Map M;
		std::string Why;
		Check(LandReplay::Build(Rec, M, Why), "live: the map is laid (" + Why + ")");
		Check(M.Me == 0, "live: the map is his side's");
		Check(M.bUnfound, "live: the enemy stood on the map before it was found, so the key says NOT YET FOUND");
		Check(M.bFled && !M.bFellBack, "live: the enemy ran off the field (gone): the key says FLED, and no FELL BACK");
		Check(M.Pieces.size() == 2, "live: two pieces");
		if (M.Pieces.size() != 2)
		{
			return;
		}
		const LandReplay::Piece& A = M.Pieces[0];
		const LandReplay::Piece& B = M.Pieces[1];
		Check(A.Marks.size() == 41 && B.Marks.size() == 41, "live: a view twice at one time is one mark");
		Check(Near(LandReplay::PoseAt(A, 40.0).X, 520.0), "live: the later of two views at one time stands");
		Check(A.Kind == "arm" && Near(A.W, 130.0) && Near(A.D, 60.0), "live: his own block's kind and size from its block");
		Check(B.Kind == "inf", "live: the enemy's kind once met");
		Check(LandReplay::PoseAt(A, 5.0).bSeen, "live: his own always seen");
		Check(!LandReplay::PoseAt(B, 5.0).bSeen && !LandReplay::PoseAt(B, 19.5).bSeen, "live: the enemy not seen before it is met");
		Check(LandReplay::PoseAt(B, 20.0).bSeen && LandReplay::PoseAt(B, 30.0).bSeen, "live: the enemy seen once met");
		Check(LandReplay::PoseAt(A, 36.0).bRouting && !LandReplay::PoseAt(A, 34.0).bRouting, "live: running from the view that says so");
		Check(LandReplay::PoseAt(B, 39.0).bGone && !LandReplay::PoseAt(B, 37.0).bGone, "live: gone from the view that says so");
		Check(!LandReplay::PoseAt(A, -0.5).bThere, "live: nothing on the field before its first view");
		Check(LandReplay::PoseAt(A, -1.0e-7).bThere && Near(LandReplay::PoseAt(A, -1.0e-7).X, 100.0), "live: a hair before its first view, at it");
		Check(Near(LandReplay::PoseAt(A, 12.5).X, 225.0), "live: between views, the place in proportion");
		const std::vector<std::pair<double, double>> Half = LandReplay::WayTo(A, 12.5);
		Check(!Half.empty() && Near(Half.back().first, 225.0) && Near(Half.front().first, 100.0), "live: the way so far ends where it stands now");
		Check(Near(LandReplay::Length(Half), 125.0), "live: the way so far is as long as it went (" + std::to_string(LandReplay::Length(Half)) + ")");
		Check(LandReplay::Length(LandReplay::WayTo(A, 5.0)) < LandReplay::LeastMove, "live: 50 m leaves no trace yet");
		Check(LandReplay::Length(LandReplay::WayTo(A, 10.0)) >= LandReplay::LeastMove, "live: 100 m leaves a trace");
		Check(LandReplay::WayTo(A, -1.0).empty(), "live: no way before it is there");

		// The way a map shown while the battle is fought may draw: from a battle time on, the enemy's only where it is known.
		const std::vector<std::pair<double, double>> Since = LandReplay::WayKnown(A, 5.0, 12.5), Met = LandReplay::WayKnown(B, 10.0, 30.0);
		Check(!Since.empty() && Near(Since.front().first, 150.0) && Near(Since.back().first, 225.0) && Near(LandReplay::Length(Since), 75.0), "live: his own way since a battle time, from where it stood then");
		Check(LandReplay::WayKnown(B, 10.0, 15.0).empty(), "live: no way of an enemy not met yet");
		Check(!Met.empty() && Near(Met.front().second, 500.0) && Near(Met.back().second, 450.0), "live: one met since: its way from where it was found, nothing of how it came there");

		// The same battle laid half way and brought up as it is fought: the map of the whole of it.
		LandFeed::Recording Part = Rec;
		Part.Views.resize(20);
		LandReplay::Map Grown;
		Check(LandReplay::Build(Part, Grown, Why) && Grown.Pieces.size() == 2 && !LandReplay::PoseAt(Grown.Pieces[1], 19.0).bSeen, "live: laid while it is fought, the enemy not known yet");
		Part.Views = Rec.Views;
		LandReplay::Refresh(Part, Grown);
		bool bSame = Grown.Pieces.size() == M.Pieces.size() && Grown.bUnfound == M.bUnfound && Grown.bFled == M.bFled && Grown.bFellBack == M.bFellBack && Near(Grown.T0, M.T0) && Near(Grown.T1, M.T1)
			&& Grown.Nations[0] == M.Nations[0] && Grown.Nations[1] == M.Nations[1] && Grown.Shapes.size() == M.Shapes.size();
		for (size_t K = 0; bSame && K < M.Pieces.size(); ++K)
		{
			for (double T = 0.0; T <= 41.0; T += 0.7)
			{
				const LandReplay::Pose One = LandReplay::PoseAt(M.Pieces[K], T), Two = LandReplay::PoseAt(Grown.Pieces[K], T);
				bSame = bSame && Near(One.X, Two.X) && Near(One.Y, Two.Y) && One.bThere == Two.bThere && One.bSeen == Two.bSeen && One.Ended == Two.Ended;
			}
		}
		Check(bSame, "live: brought up to its last view it is the map laid of the whole battle");

		// The corners: facing east (pi/2), the front is east of the middle, the frontage runs north and south.
		const LandReplay::Pose P = LandReplay::PoseAt(A, 0.0);
		const std::vector<std::pair<double, double>> C = LandReplay::Corners(A, P);
		Check(C.size() == 4, "corners: four");
		if (C.size() == 4)
		{
			const double Mx = (C[0].first + C[1].first + C[2].first + C[3].first) / 4.0, My = (C[0].second + C[1].second + C[2].second + C[3].second) / 4.0;
			Check(Near(Mx, P.X, 1.0e-6) && Near(My, P.Y, 1.0e-6), "corners: their middle is the block's place");
			Check(Near(std::hypot(C[1].first - C[0].first, C[1].second - C[0].second), 130.0, 1.0e-6), "corners: the front is the frontage long");
			Check(Near(std::hypot(C[2].first - C[1].first, C[2].second - C[1].second), 60.0, 1.0e-6), "corners: the side is the depth long");
			Check(C[0].first > P.X && C[1].first > P.X && C[2].first < P.X, "corners: facing east, the front is east of the middle");
			Check(C[0].second > C[1].second, "corners: facing east, the front's left end is the north one");
		}

		Check(LandReplay::PoseAt(B, 39.0).Ended == LandReplay::End::Fled && LandReplay::PoseAt(B, 37.0).Ended == LandReplay::End::None
				&& LandReplay::PoseAt(A, 39.0).Ended == LandReplay::End::None,
			"ends: the enemy fled from the view that says gone; his block, routing, is still in the fight");

		// Each end the recording knows, and the battle's last view, which knows every block.
		{
			LandFeed::Recording E = Rec;
			E.Views.clear();
			LandFeed::Block More = Rec.Blocks[1];
			for (int Id = 3; Id <= 6; ++Id)
			{
				More.Id = Id;
				E.Blocks.push_back(More);
			}
			for (int T = 0; T <= 30; ++T)
			{
				LandFeed::View V;
				V.T = T == 30 ? 29.2 : T;
				V.bOver = T == 30;
				LandFeed::Unit U;
				U.Side = 1;
				U.Y = 500.0;
				// (3: its men all gone at 10 s, still moving after; 4: fell back at 12 s; 5: in no view after 15 s; 6: never
				// found until the last view, the battle's end; 2: found at 5 s)
				U.Id = 3;
				U.X = 100.0 + 5.0 * T;
				U.Str = T >= 10 ? 0.0 : 0.5;
				U.State = T >= 10 ? "routing" : "steady";
				V.Units.push_back(U);
				U.Id = 4;
				U.X = 300.0;
				U.Str = 0.6;
				U.State = T >= 12 ? "withdrawn" : "steady";
				V.Units.push_back(U);
				if (T <= 15)
				{
					U.Id = 5;
					U.X = 500.0;
					U.State = "steady";
					V.Units.push_back(U);
				}
				U.Id = 6;
				U.X = 700.0;
				U.bKnown = T == 30;
				V.Units.push_back(U);
				U.Id = 2;
				U.X = 900.0;
				U.bKnown = T >= 5;
				V.Units.push_back(U);
				E.Views.push_back(V);
			}
			LandReplay::Map N;
			Check(LandReplay::Build(E, N, Why) && N.Pieces.size() == 5, "ends: the map is laid (" + Why + ")");
			auto PieceOf = [&](int Id) -> const LandReplay::Piece&
			{
				for (const LandReplay::Piece& Each : N.Pieces)
				{
					if (Each.Id == Id)
					{
						return Each;
					}
				}
				return N.Pieces.front();
			};
			const LandReplay::Pose Wiped = LandReplay::PoseAt(PieceOf(3), N.T1);
			Check(Wiped.Ended == LandReplay::End::Destroyed && Near(Wiped.X, 150.0) && LandReplay::PoseAt(PieceOf(3), 9.5).Ended == LandReplay::End::None,
				"ends: a block whose men are all gone is destroyed from that view, held where it stood (" + std::to_string(Wiped.X) + ")");
			Check(LandReplay::PoseAt(PieceOf(4), N.T1).Ended == LandReplay::End::FellBack && LandReplay::PoseAt(PieceOf(4), 11.0).Ended == LandReplay::End::None, "ends: withdrawn is FELL BACK, from the view that says so");
			Check(LandReplay::PoseAt(PieceOf(5), 15.5).Ended == LandReplay::End::None && LandReplay::PoseAt(PieceOf(5), 16.0).Ended == LandReplay::End::Gone && LandReplay::PoseAt(PieceOf(5), N.T1).Ended == LandReplay::End::Gone,
				"ends: a block in no later view is GONE from the first view without it");
			Check(N.bDestroyed && N.bFellBack && N.bGone && !N.bFled, "ends: the key has each end this map has, and only those");
			Check(!LandReplay::PoseAt(PieceOf(6), N.T1).bSeen && LandReplay::PoseAt(PieceOf(2), N.T1).bSeen,
				"last second: the battle's last view knows every block, but the map's last frame shows what his side knew the view before");
			Check(N.Found == 3 && N.Enemies == 4 && Near(N.PlayEnd, 29.0), "last second: found 3 of the 4 enemy blocks in its view at 0:29, the last second of play (" + std::to_string(N.Found) + " of " + std::to_string(N.Enemies) + ")");
			LandFeed::Recording Film = E;
			Film.bLive = false;
			LandReplay::Map Seen;
			Check(LandReplay::Build(Film, Seen, Why) && Seen.Found == -1 && LandReplay::PoseAt(Seen.Pieces.back(), Seen.T1).bSeen, "last second: a film sees every block, and counts no finds");
		}

		// Where the map draws a block at the field's edge: a block past it at the edge; one that fled wholly inside it.
		{
			LandReplay::Pose Past = LandReplay::PoseAt(B, 30.0);
			Past.X = 500.0;
			Past.Y = 830.0;
			Past.Face = 0.0;
			const LandReplay::Pose Running = LandReplay::Drawn(M, B, Past);
			Check(Near(Running.X, 500.0) && Near(Running.Y, 800.0), "edge: a block past the field's edge is drawn at it");
			Past.Ended = LandReplay::End::Fled;
			const LandReplay::Pose Ran = LandReplay::Drawn(M, B, Past);
			Check(Near(Ran.X, 500.0) && Near(Ran.Y, 780.0), "edge: one that fled lies wholly inside it, half its 40 m depth in (" + std::to_string(Ran.Y) + ")");
			Past.X = -4.0;
			Past.Y = 400.0;
			const LandReplay::Pose West = LandReplay::Drawn(M, B, Past);
			Check(Near(West.X, 75.0) && Near(West.Y, 400.0), "edge: over a side edge, half its 150 m front in");
		}

		// Errors.
		LandFeed::Recording Empty;
		Empty.Ground.W = 100.0;
		Empty.Ground.H = 100.0;
		LandReplay::Map None;
		Check(!LandReplay::Build(Empty, None, Why) && !Why.empty(), "no views: no map, and why (" + Why + ")");
		LandFeed::Recording NoField = Rec;
		NoField.Ground.W = 0.0;
		Check(!LandReplay::Build(NoField, None, Why) && !Why.empty(), "no field: no map, and why (" + Why + ")");
	}

	/** A field made by hand: a wood of four cells, its corners cut round and its sides where the cells' are; and the
	 * ground's lines added to a map: cut at the field's edge, a new line where one comes back in, thinned. */
	void Smooth()
	{
		LandFeed::Recording Rec;
		Rec.Ground.W = 150.0;
		Rec.Ground.H = 150.0;
		Rec.Ground.Cell = 25.0;
		Rec.Ground.Cols = 6;
		Rec.Ground.Rows = 6;
		Rec.Ground.Grounds = { "open", "woods" };
		Rec.Ground.Ground.assign(36, 0);
		for (int R = 2; R <= 3; ++R)
		{
			for (int C = 2; C <= 3; ++C)
			{
				Rec.Ground.Ground[static_cast<size_t>(R * 6 + C)] = 1;
			}
		}
		for (int T = 0; T <= 2; ++T)
		{
			LandFeed::View V;
			V.T = T;
			LandFeed::Unit U;
			U.Id = 1;
			U.Side = 0;
			U.X = 20.0;
			U.Y = 20.0;
			U.State = T == 2 ? "withdrawn" : "steady";
			V.Units = { U };
			Rec.Views.push_back(V);
		}
		LandReplay::Map M;
		std::string Why;
		const bool bLaid = LandReplay::Build(Rec, M, Why);
		Check(bLaid, "smooth: a hand-made field is laid (" + Why + ")");
		Check(M.bFellBack && !M.bFled && !M.bUnfound, "smooth: a block that fell back (withdrawn): the key says FELL BACK, not FLED");
		auto Shaded = [&](const LandReplay::Map& Of, double X, double Y) { return ShapesAt(Of, X, Y, static_cast<int>(LandReplay::Look::Woods)) == 1; };
		double Area = 0.0;
		for (int J = 0; J < 600; ++J)
		{
			for (int I = 0; I < 600; ++I)
			{
				Area += Shaded(M, (I + 0.5) * 0.25, (J + 0.5) * 0.25) ? 0.0625 : 0.0;
			}
		}
		// (the wood is 50 to 100 m each way)
		Check(M.Shapes.size() == 1 && M.Shapes[0].Rings.size() == 1, "smooth: four cells of wood are one shape, one ring");
		Check(Shaded(M, 75.0, 75.0) && Shaded(M, 62.5, 62.5) && Shaded(M, 87.5, 87.5) && Shaded(M, 62.5, 87.5), "smooth: the wood's middle and the middles of its cells are shaded");
		Check(Shaded(M, 75.0, 52.0) && Shaded(M, 52.0, 75.0) && !Shaded(M, 75.0, 47.0) && !Shaded(M, 47.0, 75.0), "smooth: the middle of each side lies where the cells' edge does");
		Check(!Shaded(M, 53.0, 53.0) && !Shaded(M, 97.0, 97.0) && !Shaded(M, 53.0, 97.0) && !Shaded(M, 97.0, 53.0), "smooth: the wood's corners are cut round");
		Check(Area > 0.75 * 2500.0 && Area < 2500.0, "smooth: a little less than the four cells' area (" + std::to_string(static_cast<int>(Area)) + " of 2500 square metres)");

		// A wood with a clearing, two woods meeting only at a corner, a slanting edge, a wood running off the field.
		{
			LandFeed::Recording G = Rec;
			G.Ground.W = 400.0;
			G.Ground.H = 400.0;
			G.Ground.Cols = 16;
			G.Ground.Rows = 16;
			G.Ground.Ground.assign(256, 0);
			auto Wood = [&](int C, int R) { G.Ground.Ground[static_cast<size_t>(R * 16 + C)] = 1; };
			// (a ring of wood 5 cells across round a clearing of one, at columns 1 to 5, rows 1 to 5)
			for (int R = 1; R <= 5; ++R)
			{
				for (int C = 1; C <= 5; ++C)
				{
					if (!(R == 3 && C == 3))
					{
						Wood(C, R);
					}
				}
			}
			// (two cells meeting at a corner: columns 8 and 9, rows 2 and 3)
			Wood(8, 2);
			Wood(9, 3);
			// (a wood whose east edge slants, a cell a row: rows 8 to 13, from column 1 to 2 + the row's step)
			for (int R = 8; R <= 13; ++R)
			{
				for (int C = 1; C <= R - 6; ++C)
				{
					Wood(C, R);
				}
			}
			// (a wood running off the field's east edge: columns 13 to 15, rows 9 to 12)
			for (int R = 9; R <= 12; ++R)
			{
				for (int C = 13; C <= 15; ++C)
				{
					Wood(C, R);
				}
			}
			LandReplay::Map W;
			Check(LandReplay::Build(G, W, Why), "shapes: a hand-made field is laid (" + Why + ")");
			size_t WithClearing = 0;
			for (const LandReplay::Shape& S : W.Shapes)
			{
				WithClearing += S.Rings.size() == 2 ? 1 : 0;
			}
			Check(W.Shapes.size() == 4 && WithClearing == 1, "shapes: four woods, one with a clearing as its own ring (" + std::to_string(W.Shapes.size()) + " shapes)");
			Check(Shaded(W, 62.5, 37.5) && Shaded(W, 87.5, 62.5) && Shaded(W, 112.5, 87.5) && Shaded(W, 87.5, 112.5) && Shaded(W, 62.5, 87.5), "shapes: the ring of wood round the clearing is shaded");
			Check(!Shaded(W, 87.5, 87.5), "shapes: the clearing's middle is not shaded");
			Check(Shaded(W, 212.5, 62.5) && Shaded(W, 237.5, 87.5) && Shaded(W, 225.0, 75.0) && ShapesAt(W, 225.0, 75.0, 0) == 1, "shapes: two cells meeting only at a corner are one wood, joined across the corner");
			// (the slanting edge: its points between rows 9 and 12 lie within a quarter cell of one straight line)
			double Worst = 0.0;
			for (const LandReplay::Shape& S : W.Shapes)
			{
				for (const std::pair<double, double>& P : S.Rings.front())
				{
					if (P.second > 9.5 * 25.0 && P.second < 12.5 * 25.0 && P.first > 2.0 * 25.0 && P.first < 9.0 * 25.0)
					{
						// (the cells' edge runs from the middle of the east side of row 8's last cell, x = 3 cells at y = 8.5,
						// one cell east a row: x - y = -5.5 cells)
						Worst = std::max(Worst, std::fabs((P.first - P.second) / 25.0 + 5.5) / std::sqrt(2.0));
					}
				}
			}
			Check(Worst < 0.25, "shapes: an edge that steps a cell a row is drawn straight, at a slant (" + std::to_string(Worst) + " of a cell off the line at most)");
			Check(Shaded(W, 399.0, 262.5) && Shaded(W, 360.0, 230.0) && !Shaded(W, 399.0, 215.0), "shapes: a wood running off the field is cut by its edge, not rounded");
			// (the woods but the thin join across a corner, whose ends are its width's half cell round)
			LandReplay::Map Broad = W;
			Broad.Shapes.erase(std::remove_if(Broad.Shapes.begin(), Broad.Shapes.end(), [](const LandReplay::Shape& S) { return InShape(S, 225.0, 75.0); }), Broad.Shapes.end());
			double Sharpest = 0.0;
			size_t Square = 0, Seen = 0;
			Turns(Broad, 0.3 * 25.0, Sharpest, Square, Seen);
			Check(Broad.Shapes.size() == 3 && Sharpest <= 80.0 && Square == 0, "shapes: no square step; the sharpest turn the slanting wood's tip, a corner of 45 degrees rounded to " + std::to_string(static_cast<int>(std::lround(Sharpest))));
			// (Across: the clearing's row, west to east: the wood, the clearing, the wood again)
			for (const LandReplay::Shape& S : W.Shapes)
			{
				if (S.Rings.size() == 2)
				{
					const std::vector<std::pair<double, double>> Runs = LandReplay::Across(S, 87.5);
					Check(Runs.size() == 2 && Runs[0].second < 87.5 && Runs[1].first > 87.5 && Runs[0].first < 37.5 && Runs[1].second > 137.5, "shapes: across the clearing's row, two runs of wood either side of it");
				}
			}
			const std::vector<LandReplay::Patch> Banded = LandReplay::Bands(W.Shapes.front(), 1.0, W.W, W.H);
			bool bIn = !Banded.empty();
			for (const LandReplay::Patch& P : Banded)
			{
				bIn = bIn && P.X0 >= 0.0 && P.X1 <= W.W && P.Y0 >= 0.0 && P.Y1 <= W.H && Shaded(W, 0.5 * (P.X0 + P.X1), 0.5 * (P.Y0 + P.Y1));
			}
			Check(bIn, "shapes: each band lies inside the field and in its shape");
			const std::vector<std::vector<std::pair<double, double>>> Cut = LandReplay::Clip({ { -10.0, 10.0 }, { 50.0, 10.0 }, { 50.0, 50.0 }, { -10.0, 50.0 } }, true, 100.0, 100.0);
			Check(Cut.size() == 1 && Cut[0].size() == 4 && Near(Cut[0].front().first, 0.0) && Near(Cut[0].back().first, 0.0), "shapes: a ring running off the field's edge is drawn as one path, cut at the edge");
			const std::vector<std::vector<std::pair<double, double>>> Whole = LandReplay::Clip({ { 10.0, 10.0 }, { 50.0, 10.0 }, { 50.0, 50.0 } }, true, 100.0, 100.0);
			Check(Whole.size() == 1 && Whole[0].size() == 4 && Near(Whole[0].back().first, 10.0) && Near(Whole[0].back().second, 10.0), "shapes: a ring wholly inside is drawn shut");
		}

		// The ground's lines.
		LandReplay::Map L;
		L.W = 100.0;
		L.H = 80.0;
		std::vector<std::pair<double, double>> Dense;
		for (int K = 0; K <= 100; ++K)
		{
			Dense.emplace_back(10.0 + 0.5 * K, 10.0);
		}
		LandReplay::AddLine(L, Dense, LandReplay::Edge::Hedge);
		bool bStep = L.Lines.size() == 1;
		if (bStep)
		{
			const std::vector<std::pair<double, double>>& P = L.Lines[0].Points;
			bStep = P.size() >= 2 && Near(P.front().first, 10.0) && Near(P.back().first, 60.0) && L.Lines[0].Kind == LandReplay::Edge::Hedge;
			for (size_t K = 1; K < P.size() && bStep; ++K)
			{
				bStep = std::hypot(P[K].first - P[K - 1].first, P[K].second - P[K - 1].second) >= LandReplay::LineStep - 1.0e-9;
			}
		}
		Check(bStep, "lines: a hedge drawn densely is kept a step apart, from its first point to its last");
		LandReplay::AddLine(L, { { 10.0, 40.0 }, { 120.0, 40.0 }, { 120.0, 60.0 }, { 50.0, 60.0 } }, LandReplay::Edge::Wall);
		bool bCut = L.Lines.size() == 3;
		if (bCut)
		{
			const std::vector<std::pair<double, double>>& Out = L.Lines[1].Points;
			const std::vector<std::pair<double, double>>& Back = L.Lines[2].Points;
			bCut = Out.size() >= 2 && Near(Out.front().first, 10.0) && Near(Out.back().first, 100.0) && Near(Out.back().second, 40.0)
				&& Back.size() >= 2 && Near(Back.front().first, 100.0) && Near(Back.front().second, 60.0) && Near(Back.back().first, 50.0)
				&& L.Lines[2].Kind == LandReplay::Edge::Wall;
		}
		Check(bCut, "lines: a wall that runs off the field and comes back is two lines, each cut at the edge");
		const size_t Before = L.Lines.size();
		LandReplay::AddLine(L, { { -50.0, -10.0 }, { 150.0, -10.0 } }, LandReplay::Edge::Lane);
		LandReplay::AddLine(L, { { 30.0, 30.0 } }, LandReplay::Edge::Lane);
		Check(L.Lines.size() == Before, "lines: nothing for a lane wholly off the field, or one point");
		LandReplay::AddLine(L, { { -20.0, 20.0 }, { 40.0, 20.0 } }, LandReplay::Edge::Lane);
		Check(L.Lines.size() == Before + 1 && Near(L.Lines.back().Points.front().first, 0.0) && Near(L.Lines.back().Points.back().first, 40.0),
			"lines: a lane coming in from beyond starts at the field's edge");
		// A farmyard's wall (12 to 16 m a side) keeps its corners: its points 3 m apart, not a hedge's 10.
		std::vector<std::pair<double, double>> Yard;
		for (int K = 0; K <= 14; ++K)
		{
			Yard.emplace_back(70.0 + K, 70.0);
		}
		for (int K = 1; K <= 14; ++K)
		{
			Yard.emplace_back(84.0, 70.0 - K);
		}
		const size_t Walls = L.Lines.size();
		LandReplay::AddLine(L, Yard, LandReplay::Edge::Wall);
		bool bCorner = L.Lines.size() == Walls + 1;
		if (bCorner)
		{
			const std::vector<std::pair<double, double>>& P = L.Lines.back().Points;
			bool bAt = false;
			size_t Close = 0;
			for (size_t K = 0; K < P.size(); ++K)
			{
				bAt = bAt || (Near(P[K].first, 84.0) && Near(P[K].second, 70.0));
				if (K > 0 && std::hypot(P[K].first - P[K - 1].first, P[K].second - P[K - 1].second) < LandReplay::WallStep - 1.0e-9)
				{
					++Close;
				}
			}
			// (only the corner and the end may stand nearer than a step to the point before)
			bCorner = bAt && Close <= 2 && P.size() >= 8 && P.size() < Yard.size() && Near(P.back().first, 84.0) && Near(P.back().second, 56.0);
		}
		Check(bCorner, "lines: a farmyard's wall keeps its corner where it falls, its other points a wall's step apart");

		// The buildings: kept where the middle lies on the field and the building has a size.
		LandReplay::AddBuilding(L, 50.0, 30.0, 0.5, 12.0, 7.0);
		LandReplay::AddBuilding(L, -5.0, 30.0, 0.0, 12.0, 7.0);
		LandReplay::AddBuilding(L, 20.0, 20.0, 0.0, 0.0, 7.0);
		Check(L.Buildings.size() == 1 && Near(L.Buildings[0].X, 50.0) && Near(L.Buildings[0].Yaw, 0.5) && Near(L.Buildings[0].Long, 12.0) && Near(L.Buildings[0].Deep, 7.0),
			"buildings: a building on the field is kept as laid; none off it, none without a size");
	}

	/** The key's nations, read from each block's nation and the recording's adjectives. */
	void Named(const std::string& NormandyPath)
	{
		Check(LandReplay::Listed({}).empty() && LandReplay::Listed({ "American" }) == "American" && LandReplay::Listed({ "American", "British" }) == "American and British"
				&& LandReplay::Listed({ "American", "British", "Canadian" }) == "American, British and Canadian",
			"nations: one by itself, two joined by and, three with a comma between the first two");
		const std::string Text = ReadFile(NormandyPath);
		LandFeed::Recording Rec;
		std::string Why;
		Check(LandFeed::ReadRecording(Text, Rec, Why) && Rec.Nations.empty(), "nations: an old recording has no nations' map, and still reads (" + Why + ")");
		LandReplay::Map M;
		Check(LandReplay::Build(Rec, M, Why) && LandReplay::Listed(M.Nations[0]) == "American" && LandReplay::Listed(M.Nations[1]) == "German",
			"nations: an old recording's key names the two sides' own adjectives (" + LandReplay::Listed(M.Nations[0]) + "; " + LandReplay::Listed(M.Nations[1]) + ")");

		// The header as live.ts writes it where a side has more nations than one.
		const std::string Sides = "\"sides\":{";
		const size_t At = Text.find(Sides);
		LandFeed::Recording Joint;
		const bool bJoint = At != std::string::npos
			&& LandFeed::ReadRecording(Text.substr(0, At) + "\"nations\":{\"UK\":\"British\",\"CAN\":\"Canadian\",\"ITA\":\"Italian\",\"USA\":\"American\",\"GER\":\"German\"}," + Text.substr(At), Joint, Why);
		Check(bJoint && Joint.Nations.size() == 5 && Joint.Nations[0].first == "UK" && Joint.Nations[0].second == "British", "nations: the header's nations read, code and adjective (" + Why + ")");
		if (!bJoint)
		{
			return;
		}
		// (as his own fight: his side attacks; the defender's blocks not found until each is said to be)
		Joint.bLive = true;
		Joint.Me = 0;
		auto Give = [](LandFeed::Recording& To, int Side, const std::string& Nat, size_t Nth) -> int
		{
			size_t K = 0;
			for (LandFeed::Block& B : To.Blocks)
			{
				if (B.Side == Side && K++ == Nth)
				{
					B.Nat = Nat;
					return B.Id;
				}
			}
			return 0;
		};
		auto Know = [](LandFeed::Recording& To, int Id, size_t From)
		{
			for (size_t V = 0; V < To.Views.size(); ++V)
			{
				for (LandFeed::Unit& U : To.Views[V].Units)
				{
					if (U.Side == 1 && (Id < 0 || U.Id == Id))
					{
						U.bKnown = V >= From;
					}
				}
			}
		};
		const size_t Never = Joint.Views.size();
		auto Key = [&Why](const LandFeed::Recording& Of) -> std::string
		{
			LandReplay::Map N;
			return LandReplay::Build(Of, N, Why) ? LandReplay::Listed(N.Nations[0]) + "; " + LandReplay::Listed(N.Nations[1]) : "no map: " + Why;
		};
		LandFeed::Recording Two = Joint;
		Give(Two, 0, "UK", 0);
		Check(Key(Two) == "American and British; German", "nations: his allies' bars are named with his own, his lead nation first though theirs came first (" + Key(Two) + ")");
		LandFeed::Recording Three = Two;
		Give(Three, 0, "CAN", 1);
		Give(Three, 0, "UK", 2);
		Check(Key(Three) == "American, British and Canadian; German", "nations: three, each named once however many blocks it has (" + Key(Three) + ")");
		const int Italian = Give(Three, 1, "ITA", 1);
		Know(Three, -1, 0);
		Know(Three, Italian, Never);
		Check(Italian > 0 && Key(Three) == "American, British and Canadian; German", "nations: an enemy nation he never found is not named (" + Key(Three) + ")");
		LandFeed::Recording Last = Three;
		Last.Views.back().bOver = true;
		Know(Last, Italian, Never - 1);
		Check(Key(Last) == "American, British and Canadian; German", "nations: nor for the battle's last view, which knows every block (" + Key(Last) + ")");
		LandFeed::Recording Met = Three;
		Know(Met, Italian, Never / 2);
		Check(Key(Met) == "American, British and Canadian; German and Italian", "nations: and named once found, half way (" + Key(Met) + ")");
		LandFeed::Recording Blind = Three;
		Know(Blind, -1, Never);
		Check(Key(Blind) == "American, British and Canadian; German", "nations: nobody found at all, the slate bars are the lead nation he knew he was fighting (" + Key(Blind) + ")");
		LandFeed::Recording Defends = Met;
		Defends.Me = 1;
		Check(Key(Defends) == "German and Italian; American, British and Canadian", "nations: the brass bars are his side's when he defends too (" + Key(Defends) + ")");
		LandFeed::Recording Unsaid = Two;
		Unsaid.Nations.clear();
		Check(Key(Unsaid) == "American and UK; German", "nations: a nation the recording gives no word for is named by its code, never left out (" + Key(Unsaid) + ")");
		LandFeed::Recording Drill = Rec;
		Drill.Sides[0].Nat = "RED";
		Drill.Sides[0].Adj = "Your";
		Drill.Sides[1].Nat = "BLU";
		Drill.Sides[1].Adj = "Enemy";
		for (LandFeed::Block& B : Drill.Blocks)
		{
			B.Nat = B.Side == 0 ? "RED" : "BLU";
		}
		Check(Key(Drill) == "Your army; Enemy army", "nations: the practice field's two armies are no nation's, and read as armies (" + Key(Drill) + ")");
	}

	/** Fieldworks (DUG IN) in his own fight: an outline till found, filled from then on. */
	void Works()
	{
		LandFeed::Recording Rec;
		Rec.bLive = true;
		Rec.Me = 0;
		LandFeed::Field& F = Rec.Ground;
		F.W = 1000.0;
		F.H = 1000.0;
		F.Cell = 25.0;
		F.Cols = 40;
		F.Rows = 40;
		F.Grounds = { "open", "works", "bunker", "woods" };
		F.Ground.assign(1600, 0);
		const double Att[4] = { 100.0, 50.0, 900.0, 250.0 }, Def[4] = { 100.0, 700.0, 900.0, 950.0 };
		std::copy(Att, Att + 4, F.ZoneAtt);
		std::copy(Def, Def + 4, F.ZoneDef);
		auto Dig = [&](int C0, int C1, int R0, int R1, uint8_t G)
		{
			for (int R = R0; R <= R1; ++R)
			{
				for (int C = C0; C <= C1; ++C)
				{
					F.Ground[static_cast<size_t>(R * 40 + C)] = G;
				}
			}
		};
		// (each 150 by 50 m or so: his own; the enemy's he meets at 10 s; one nobody he found stood in, that his own
		// block walks into at 20 s; one he never found out about, an unfound enemy in it; a bunker with nobody near; a wood)
		Dig(8, 13, 4, 5, 1);
		Dig(8, 13, 32, 33, 1);
		Dig(18, 23, 20, 21, 1);
		Dig(28, 33, 32, 33, 1);
		Dig(1, 3, 28, 29, 2);
		Dig(30, 35, 10, 14, 3);
		auto Stand = [&](int Id, int Side)
		{
			LandFeed::Block B;
			B.Id = Id;
			B.Side = Side;
			B.Kind = "inf";
			B.W = 120.0;
			B.D = 30.0;
			Rec.Blocks.push_back(B);
		};
		Stand(1, 0);
		Stand(2, 1);
		Stand(3, 0);
		Stand(4, 1);
		for (int T = 0; T <= 30; ++T)
		{
			LandFeed::View V;
			V.T = T;
			auto Put = [&](int Id, int Side, double X, double Y, bool bKnown)
			{
				LandFeed::Unit U;
				U.Id = Id;
				U.Side = Side;
				U.X = X;
				U.Y = Y;
				U.State = "steady";
				U.bKnown = bKnown;
				V.Units.push_back(U);
			};
			Put(1, 0, 275.0, 125.0, true);
			Put(2, 1, 275.0, 825.0, T >= 10);
			// (north from 200 m at 15 m a second: its front, 15 m ahead, comes to the work's edge at 500 m at 19 s)
			Put(3, 0, 525.0, 200.0 + 15.0 * T, true);
			Put(4, 1, 775.0, 825.0, false);
			Rec.Views.push_back(V);
		}
		LandReplay::Map M;
		std::string Why;
		Check(LandReplay::Build(Rec, M, Why), "works: the map is laid (" + Why + ")");
		auto At = [&](const LandReplay::Map& Of, double X, double Y) -> const LandReplay::Shape*
		{
			for (const LandReplay::Shape& S : Of.Shapes)
			{
				if (InShape(S, X, Y))
				{
					return &S;
				}
			}
			return nullptr;
		};
		const LandReplay::Shape* Own = At(M, 275.0, 125.0);
		const LandReplay::Shape* Met = At(M, 275.0, 825.0);
		const LandReplay::Shape* Walked = At(M, 525.0, 525.0);
		const LandReplay::Shape* Unmet = At(M, 775.0, 825.0);
		const LandReplay::Shape* Bunker = At(M, 62.5, 720.0);
		const LandReplay::Shape* Wood = At(M, 825.0, 312.0);
		const bool bAll = Own && Met && Walked && Unmet && Bunker && Wood;
		Check(bAll && M.bWorks && M.Shapes.size() == 6, "works: five fieldworks and a wood, each its own shape; DUG IN in the key");
		if (!bAll)
		{
			return;
		}
		Check(Own->bFound && LandReplay::Filled(*Own, 0.0), "works: his own side's are filled from the first view");
		Check(!LandReplay::Filled(*Met, 0.0) && !LandReplay::Filled(*Met, 9.9) && LandReplay::Filled(*Met, 10.0) && LandReplay::Filled(*Met, 30.0), "works: the enemy's an outline until the unit in them is found, and filled from then on");
		Check(!LandReplay::Filled(*Walked, 18.0) && LandReplay::Filled(*Walked, 19.0) && LandReplay::Filled(*Walked, 30.0), "works: found when a block of his own comes into them (from " + std::to_string(Walked->FoundAt) + " s)");
		Check(!Unmet->bFound && !LandReplay::Filled(*Unmet, 30.0) && !LandReplay::Filled(*Bunker, 30.0), "works: an outline to the end where he found nobody in them");
		Check(LandReplay::Filled(*Wood, 0.0), "works: woods are filled from the first view, found or not");
		// (the bands the screen fills say which shape each is of, so an outline's are left out)
		size_t Lost = 0;
		for (const LandReplay::Patch& P : LandReplay::BandsOf(M, 2.0))
		{
			const bool bOf = P.Of >= 0 && static_cast<size_t>(P.Of) < M.Shapes.size();
			Lost += bOf && M.Shapes[static_cast<size_t>(P.Of)].Kind == P.Kind && InShape(M.Shapes[static_cast<size_t>(P.Of)], 0.5 * (P.X0 + P.X1), 0.5 * (P.Y0 + P.Y1)) ? 0 : 1;
		}
		Check(Lost == 0, "works: each band names the shape it fills (" + std::to_string(Lost) + " not)");
		LandFeed::Recording Other = Rec;
		Other.Me = 1;
		LandReplay::Map N;
		Check(LandReplay::Build(Other, N, Why) && LandReplay::Filled(*At(N, 775.0, 825.0), 0.0) && LandReplay::Filled(*At(N, 275.0, 825.0), 0.0) && !LandReplay::Filled(*At(N, 62.5, 720.0), 0.0),
			"works: where he defends, the works in the defenders' ground are his own (the one outside it an outline)");
		LandFeed::Recording Film = Rec;
		Film.bLive = false;
		Film.Me = -1;
		LandReplay::Map Shown;
		bool bFilm = LandReplay::Build(Film, Shown, Why);
		for (const LandReplay::Shape& S : Shown.Shapes)
		{
			bFilm = bFilm && LandReplay::Filled(S, 0.0);
		}
		Check(bFilm, "works: a film hides nothing, so all its works are filled");
		LandFeed::Recording Bare = Rec;
		std::fill(Bare.Ground.Ground.begin(), Bare.Ground.Ground.end(), static_cast<uint8_t>(0));
		LandReplay::Map None;
		Check(LandReplay::Build(Bare, None, Why) && !None.bWorks, "works: none on the field, no DUG IN in the key");
	}

	void Fitting()
	{
		LandReplay::Fit F;
		F.Into(3000.0, 2000.0, 100.0, 50.0, 900.0, 900.0);
		Check(Near(F.Scale, 0.3), "fit: the field's width fills the box's width");
		const std::pair<double, double> SouthWest = F.On(0.0, 0.0), NorthEast = F.On(3000.0, 2000.0);
		Check(Near(SouthWest.first, 100.0) && Near(NorthEast.first, 1000.0), "fit: west on the left, east on the right");
		Check(SouthWest.second > NorthEast.second, "fit: north up");
		Check(Near(NorthEast.second, 50.0 + (900.0 - 600.0) * 0.5) && Near(SouthWest.second - NorthEast.second, 600.0), "fit: centred top to bottom, the field's shape kept");
		LandReplay::Fit Round = F;
		Round.bTurned = true;
		const std::pair<double, double> Place = F.On(700.0, 300.0), Turned = Round.On(3000.0 - 700.0, 2000.0 - 300.0);
		Check(Near(Place.first, Turned.first) && Near(Place.second, Turned.second) && Near(Round.On(0.0, 0.0).second, NorthEast.second), "fit: turned half round, the field's north lies at the foot");
		F.Into(1000.0, 2000.0, 0.0, 0.0, 800.0, 500.0);
		Check(Near(F.Scale, 0.25) && Near(F.On(0.0, 2000.0).first, 275.0), "fit: a tall field fills the height, centred side to side");
	}

	void Playing()
	{
		LandReplay::Map M;
		M.T0 = 10.0;
		M.T1 = 280.0;
		LandReplay::Player P;
		Check(!P.IsOpen(), "player: shut until opened");
		P.Tick(5.0);
		Check(Near(P.Played(), 0.0), "player: shut, no time passes");
		P.Open();
		Check(P.IsOpen() && Near(P.BattleAt(M), 10.0), "player: opens on the first view");
		auto Frames = [&](double Seconds)
		{
			const int Count = static_cast<int>(Seconds * 30.0 + 0.5);
			for (int K = 0; K < Count; ++K)
			{
				P.Tick(1.0 / 30.0);
			}
		};
		Frames(0.9);
		Check(Near(P.BattleAt(M), 10.0), "player: the first view held a second");
		Frames(9.6);
		Check(Near(P.BattleAt(M), 145.0, 0.5), "player: half way through the 20 s, half way through the battle (" + std::to_string(P.BattleAt(M)) + ")");
		Frames(9.5);
		Check(P.IsDone() && Near(P.BattleAt(M), 280.0), "player: at 20 s, the last view");
		Frames(5.0);
		Check(P.IsDone() && Near(P.Played(), LandReplay::Player::Length) && Near(P.BattleAt(M), 280.0), "player: the last view holds");
		P.Again();
		Check(!P.IsDone() && Near(P.BattleAt(M), 10.0), "player: AGAIN from the first view");
		P.Close();
		Check(!P.IsOpen(), "player: CLOSE shuts it");
		Check(LandReplay::Clock(0.0) == "0:00" && LandReplay::Clock(65.4) == "1:05" && LandReplay::Clock(274.7) == "4:34" && LandReplay::Clock(-3.0) == "0:00",
			"clock: minutes and seconds, whole seconds down");
	}

	/** The words between two marks in a file, or empty where either is missing. */
	std::string Between(const std::string& Text, const std::string& From, const std::string& To)
	{
		const size_t A = Text.find(From);
		if (A == std::string::npos)
		{
			return "";
		}
		const size_t B = Text.find(To, A + From.size());
		return B == std::string::npos ? "" : Text.substr(A, B - A);
	}

	/** The screen: the after card's REPLAY MAP and its key, the map's buttons and their keys; the ship list's row off. */
	void Screen(const std::string& ScreenPath, const std::string& ShipPath, const std::string& ScenePath)
	{
		const std::string Text = ReadFile(ScreenPath);
		const std::string Keys = Between(Text, "FReply SLandBattleScreen::OnKeyDown(", "\tif (S->General.bOn && !S->bCard)");
		Check(!Keys.empty(), "screen: OnKeyDown read to the general's keys");
		const std::string Open = Between(Keys, "// (the replay map open", "return FReply::Handled();\n\t}");
		Check(!Open.empty(), "screen: OnKeyDown has the open replay map's keys before CONTINUE's Enter");
		Check(Open.find("EKeys::SpaceBar") != std::string::npos && Open.find("replay:again") != std::string::npos, "screen: SPACE plays the map again");
		Check(Open.find("EKeys::Escape") != std::string::npos && Open.find("replay:close") != std::string::npos, "screen: ESC closes the map");
		Check(Keys.find("Key == EKeys::M && S->bCard") != std::string::npos && Keys.find("replay:open") != std::string::npos, "screen: M opens the map from the after card");
		Check(Keys.find("// (the replay map open") < Keys.find("if (Key == EKeys::Enter && S->bCard)"), "screen: the map's keys come before the after card's Enter");
		// (the ground and the blocks are painted by PaintStaffMap, which the quiet passed over in a live battle has too)
		const std::string Staff = Between(Text, "void SLandBattleScreen::PaintStaffMap(", "\n}\n"), Replay = Between(Text, "void SLandBattleScreen::PaintReplay(", "\n}\n");
		Check(!Staff.empty() && !Replay.empty() && Replay.find("PaintStaffMap(") != std::string::npos, "screen: PaintReplay drawn, its ground and blocks by PaintStaffMap");
		const std::string Paint = Staff + Replay;
		for (const char* Word : { "TEXT(\"REPLAY MAP\")", "TEXT(\"AGAIN\")", "TEXT(\"SPACE\")", "TEXT(\"CLOSE\")", "TEXT(\"ESC\")", "TEXT(\"NOT YET FOUND\")", "TEXT(\"FLED\")", "TEXT(\"FELL BACK\")",
				 "TEXT(\"DESTROYED\")", "TEXT(\"GONE\")",
				 "\"replay:again\"", "\"replay:close\"" })
		{
			Check(Paint.find(Word) != std::string::npos, std::string("screen: the map shows ") + Word);
		}
		const std::string Card = Between(Text, "// ---- The after card:", "return LayerId + 36;");
		Check(Card.find("TEXT(\"REPLAY MAP\")") != std::string::npos && Card.find("\"replay:open\"") != std::string::npos && Card.find("TEXT(\"M\")") != std::string::npos,
			"screen: the after card offers REPLAY MAP with its key M");
		Check(Card.find("ReplayShown()") != std::string::npos, "screen: the after card offers it only where the map is on and laid");
		auto Guarded = [&](const char* Flag, const char* Word)
		{
			const size_t If = Paint.find(std::string("if (M.") + Flag + ")"), Said = Paint.find(Word);
			return If != std::string::npos && Said != std::string::npos && If < Said && Said - If < 160;
		};
		// (DUG IN: where the field has fieldworks, after the nations and before the ends)
		Check(Guarded("bWorks", "TEXT(\"DUG IN\")") && Paint.find("Swatch(Swatched::Dug, DeskInk, TEXT(\"DUG IN\"))") != std::string::npos, "screen: DUG IN is in the key only where the field has fieldworks, by its own swatch");
		const size_t BrassKey = Paint.find("Swatch(Swatched::Bar, Brass, Wide(LandReplay::Listed(M.Nations[0])).ToUpper());"), SlateKey = Paint.find("Swatch(Swatched::Bar, Slate, Wide(LandReplay::Listed(M.Nations[1])).ToUpper());");
		const size_t DugKey = Paint.find("TEXT(\"DUG IN\")"), EndKey = Paint.find("TEXT(\"DESTROYED\")");
		Check(BrassKey != std::string::npos && SlateKey != std::string::npos && BrassKey < SlateKey && SlateKey < DugKey && DugKey < EndKey, "screen: the key names the brass nations, the slate nations, DUG IN, then the ends");
		Check(Paint.find("\"YOURS\"") == std::string::npos && Paint.find("\"THE ENEMY\"") == std::string::npos, "screen: never YOURS or THE ENEMY in the key");
		Check(Paint.find("!LandReplay::Filled(M.Shapes[static_cast<size_t>(P.Of)], T)") != std::string::npos && Paint.find("Lines(Path(Inside), WorksLine, 1.25f, 25);") != std::string::npos,
			"screen: fieldworks are filled only once found, their outline drawn from the first frame");
		Check(Paint.find("for (const LandReplay::Building& B : M.Buildings)") != std::string::npos && Paint.find("for (const LandReplay::Building& B : M.Buildings)") < Paint.find("for (const LandReplay::Piece& P : M.Pieces)"),
			"screen: the buildings are drawn, under the blocks");
		Check(Guarded("bUnfound", "TEXT(\"NOT YET FOUND\")") && Guarded("bFled", "TEXT(\"FLED\")") && Guarded("bFellBack", "TEXT(\"FELL BACK\")")
				&& Guarded("bDestroyed", "TEXT(\"DESTROYED\")") && Guarded("bGone", "TEXT(\"GONE\")"),
			"screen: NOT YET FOUND, DESTROYED, FLED, FELL BACK and GONE are in the key only where the map has one");
		Check(Paint.find("TEXT(\"NOT YET FOUND\")") > Paint.find("TEXT(\"GONE\")") && Paint.find("TEXT(\"GONE\")") > Paint.find("TEXT(\"FLED\")"), "screen: the ends after the nations, NOT YET FOUND last");
		Check(Paint.find("Heading") == std::string::npos && Paint.find("End::Fled") != std::string::npos, "screen: no head at a trace's end (the bar is where it went); a head only on FLED's stroke out across the edge");
		Check(Paint.find("bBrass ? 0.7f : 1.0f") != std::string::npos, "screen: the enemy's traces in the bars' own slate, at full");
		Check(Paint.find("const int32 Low = bEnded ? 0 : 3;") != std::string::npos, "screen: a block whose part ended lies under every bar still in the fight, its cross too");
		Check(Paint.find("LandReplay::Drawn(M, P, At)") != std::string::npos && Paint.find("if (At.bSeen && !bEnded)") != std::string::npos && Paint.find("EndedEdge, 1.0f, 30 + Low") != std::string::npos,
			"screen: a block whose part ended is faded with a thin edge, no dark plate under it; one that fled just inside the edge it crossed, its stroke out past it");
		Check(Paint.find("const FLinearColor Ink = Look == Press::Plain ? Cream : DeskInk;") != std::string::npos && Paint.find("Fill(X, Y, Wd, Ht, Brass, 31);") != std::string::npos,
			"screen: AGAIN while the map plays keeps its brass edge and its words at full strength, only its fill off");
		Check(Paint.find("NameW + 4.0") != std::string::npos && Paint.find("Fit.Y0 + MapH - 0.5") != std::string::npos, "screen: the town's plate fits its words; the scale's plate runs down to the frame");
		Check(Paint.find("LandReplay::BandsOf(M,") != std::string::npos && Paint.find("LandReplay::Clip(Ring, true, M.W, M.H)") != std::string::npos, "screen: the ground filled from its shapes' bands, each shape's edge drawn smooth over them");
		const std::string Scene = ReadFile(ScenePath);
		Check(Scene.find("LandReplay::AddBuilding(") != std::string::npos && Scene.find("LandReplay::AddLine(") != std::string::npos, "scene: the ground's lines and buildings are added to the map");
		for (const char* Word : { "\"open\"", "\"again\"", "\"close\"" })
		{
			Check(Between(Scene, "void ALandBattle::ReplayDo(", "\n}\n").find(Word) != std::string::npos, std::string("scene: ReplayDo takes ") + Word);
		}
		const std::string Ship = ReadFile(ShipPath);
		const std::string Row = Between(Ship, "{ TEXT(\"replaymap\")", "\n");
		Check(Row.find("TEXT(\"-TheaterReplayMap\"), true,") != std::string::npos, "ship list: the replaymap row, -TheaterReplayMap, ON");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 6)
	{
		std::printf("usage: replay_map_test <normandy.json> <prokhorovka.json> <LandBattleScreen.cpp> <Release2Ship.cpp> <LandBattleReplay.cpp>\n");
		return 2;
	}
	Shipped(Argv[1]);
	Shipped(Argv[2]);
	Live();
	Named(Argv[1]);
	Works();
	Smooth();
	Fitting();
	Playing();
	Screen(Argv[3], Argv[4], Argv[5]);
	std::printf("replay map: %d passed, %d failed\n", Passed, Failed);
	return Failed == 0 ? 0 : 1;
}
