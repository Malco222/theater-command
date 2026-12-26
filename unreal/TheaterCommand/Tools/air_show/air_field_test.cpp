// The home field under the opening's take-off (the row flyHomeField, "An airfield under the take-off"; AIR-SCENE.md item
// 121): the very field the scene shows (Battle/AirField), built off each recording whose defence scrambles and for each
// nation, and judged: its pictures lie where the shot looks and in one another, every face is wound the way its normal
// points, a mesh cut in pieces loses nothing, its fighters stand on hard ground clear of one another and of the runway,
// the squadron climbs out over the runway, it keeps its budget; the gap in the deck's shade over it (AirSky::OpenOver);
// the country's own pictures meeting at one step (AirLand's Rim); and the row and its hooks in the scene's code.
// And over a stage (AIR-SCENE.md item 142: Oahu's Wheeler Field), the field on that stage's own land (Battle/AirStageLand):
// along the stage's own runway, its pictures on the land's own triangles, what stands there on the slopes, running out into
// the stage's own colours, the stage's bare strip taken out whole; and no field on a beach, an island's edge or a mountain.
// air_field_test <Source/TheaterCommand> <towns.json> <recording.json>... (the stages: <Source>/../../Content/Data/Stages)

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirField.h"
#include "Battle/AirGround.h"
#include "Battle/AirSky.h"
#include "Battle/AirStageLand.h"
#include "stage_ground.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
	int Failed = 0, Passed = 0;

	void Check(bool bGood, const std::string& What)
	{
		(bGood ? Passed : Failed) += 1;
		if (!bGood) std::printf("  FAIL  %s\n", What.c_str());
	}

	std::string Read(const std::string& Path)
	{
		std::ifstream File(Path);
		std::stringstream All;
		All << File.rdbuf();
		return All.str();
	}

	int Count(const std::string& In, const std::string& What)
	{
		int N = 0;
		for (size_t At = In.find(What); At != std::string::npos; At = In.find(What, At + What.size())) ++N;
		return N;
	}

	template <class Fn> void Bands(int Rows, Fn Each)
	{
		std::vector<std::thread> Threads;
		std::atomic<int> Next{ 0 };
		for (int T = 0; T < 4; ++T)
		{
			Threads.emplace_back([&]() { for (int B; (B = Next++) * 64 < Rows;) Each(B * 64, (B + 1) * 64); });
		}
		for (std::thread& T : Threads) T.join();
	}

	void Faces(const std::string& Which, const AirField::Mesh& M)
	{
		int Wrong = 0, Flat = 0, Odd = 0;
		const int Points = static_cast<int>(M.Count());
		Check(M.Points.size() == M.Normals.size() && M.Points.size() == M.Colours.size() && M.Triangles.size() % 3 == 0, Which + ": as many normals and colours as points");
		for (float P : M.Points) Odd += std::isfinite(P) ? 0 : 1;
		for (size_t T = 0; T + 2 < M.Triangles.size(); T += 3)
		{
			const int A = M.Triangles[T], B = M.Triangles[T + 1], C = M.Triangles[T + 2];
			if (A < 0 || B < 0 || C < 0 || A >= Points || B >= Points || C >= Points) { ++Odd; continue; }
			double BC[3], AC[3];
			for (size_t K = 0; K < 3; ++K)
			{
				BC[K] = M.Points[static_cast<size_t>(B) * 3 + K] - M.Points[static_cast<size_t>(C) * 3 + K];
				AC[K] = M.Points[static_cast<size_t>(A) * 3 + K] - M.Points[static_cast<size_t>(C) * 3 + K];
			}
			// (Unreal's procedural meshes: the front of A, B, C is the side (B - C) x (A - C) points to)
			const double N[3] = { BC[1] * AC[2] - BC[2] * AC[1], BC[2] * AC[0] - BC[0] * AC[2], BC[0] * AC[1] - BC[1] * AC[0] };
			const double Long = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
			if (Long < 1e-7) { ++Flat; continue; }
			double Dot = 0.0;
			for (size_t K = 0; K < 3; ++K) Dot += N[K] / Long * M.Normals[static_cast<size_t>(A) * 3 + K];
			// (a crown's undersides wear normals bent up to the sky, so that a tree is not black under its leaves: let be)
			Wrong += Dot < 0.0 && N[2] / Long > -0.2 ? 1 : 0;
		}
		Check(Odd == 0, Which + ": every point finite, every face's points its own (" + std::to_string(Odd) + " not)");
		Check(Wrong == 0, Which + ": every face wound the way its normal points (" + std::to_string(Wrong) + " of " + std::to_string(M.Triangles.size() / 3) + " not)");
		Check(Flat * 200 < static_cast<int>(M.Triangles.size() / 3) + 200, Which + ": hardly a face without area (" + std::to_string(Flat) + ")");
	}

	/** Its fighters: how many, on hard ground all through the shot, clear of the runway and of one another. */
	void Fighters(const std::string& Which, const AirField::Site& Site, const AirField::Made& Made, size_t Many, const char* InWords)
	{
		int Rolling = 0, Soft = 0, OnRunway = 0, Close = 0, Outside = 0;
		for (size_t A = 0; A < Made.Fighters.size(); ++A)
		{
			const AirField::Stand& F = Made.Fighters[A];
			Rolling += F.bRolls ? 1 : 0;
			for (double Into = 0.0; Into <= (F.bRolls ? AirDesk::Flyover::ClimbLong + 2.5 : 0.0); Into += 0.5)
			{
				const double At = F.Ahead - (F.bRolls ? AirField::RollSpeed * Into : 0.0);
				Soft += AirField::Hard(Site, At, F.Aside, 0.5) < 0.5 ? 1 : 0;
				Outside += AirField::Bounds(Site, At, F.Aside) >= 0.0 ? 1 : 0;
				OnRunway += std::fabs(F.Aside - AirField::RunwayAside) < (AirField::RunwayWide + Site.Span) * 0.5 ? 1 : 0;
				for (size_t B = 0; B < Made.Fighters.size(); ++B)
				{
					const AirField::Stand& G = Made.Fighters[B];
					const double Other = G.Ahead - (G.bRolls ? AirField::RollSpeed * Into : 0.0);
					Close += A != B && std::hypot(At - Other, F.Aside - G.Aside) < Site.Span * 1.05 ? 1 : 0;
				}
			}
		}
		Check(Made.Fighters.size() == Many && Rolling == 4, Which + ": " + InWords + " fighters, four of them rolling (" + std::to_string(Made.Fighters.size()) + ", " + std::to_string(Rolling) + ")");
		Check(Soft == 0 && Outside == 0, Which + ": every fighter on the field's hard ground, all through the shot (" + std::to_string(Soft) + " on grass, " + std::to_string(Outside) + " outside)");
		Check(OnRunway == 0, Which + ": the runway clear of them");
		Check(Close == 0, Which + ": none within a wing's width of another (" + std::to_string(Close) + ")");
		Check(!Made.Wheels.Triangles.empty(), Which + ": wheels under the rolling ones");
	}

	/** A drawn part's face over a point, its height there and its colour, found by asking every face (AirStageLand's own
	 * search is what is judged). */
	bool Over(const AirGround::Drawn& D, double E, double N, double& Z, double Rgb[3])
	{
		for (size_t T = 0; T + 2 < D.Tris.size(); T += 3)
		{
			const size_t I[3] = { static_cast<size_t>(D.Tris[T]), static_cast<size_t>(D.Tris[T + 1]), static_cast<size_t>(D.Tris[T + 2]) };
			const double Whole = (D.X[I[1]] - D.X[I[0]]) * (D.Y[I[2]] - D.Y[I[0]]) - (D.Y[I[1]] - D.Y[I[0]]) * (D.X[I[2]] - D.X[I[0]]);
			if (std::fabs(Whole) < 1e-9) continue;
			const double B = ((E - D.X[I[0]]) * (D.Y[I[2]] - D.Y[I[0]]) - (N - D.Y[I[0]]) * (D.X[I[2]] - D.X[I[0]])) / Whole;
			const double C = ((D.X[I[1]] - D.X[I[0]]) * (N - D.Y[I[0]]) - (D.Y[I[1]] - D.Y[I[0]]) * (E - D.X[I[0]])) / Whole, A = 1.0 - B - C;
			if (A < 0.0 || B < 0.0 || C < 0.0) continue;
			Z = A * D.Z[I[0]] + B * D.Z[I[1]] + C * D.Z[I[2]];
			Rgb[0] = A * D.Colours[I[0]].R + B * D.Colours[I[1]].R + C * D.Colours[I[2]].R;
			Rgb[1] = A * D.Colours[I[0]].G + B * D.Colours[I[1]].G + C * D.Colours[I[2]].G;
			Rgb[2] = A * D.Colours[I[0]].B + B * D.Colours[I[1]].B + C * D.Colours[I[2]].B;
			return true;
		}
		return false;
	}

	/** A board point in the stage's own metres (AAirStage::BoardToStage). */
	void ToStage(const AirFeed::Sky& Board, double X, double Y, double& E, double& N)
	{
		const double DX = X - Board.TargetX, DY = Y - Board.TargetY, C = std::cos(Board.StageTurn), S = std::sin(Board.StageTurn);
		E = Board.StageAimX + DX * C + DY * S;
		N = Board.StageAimY - DX * S + DY * C;
	}

	/** The stage's runways, each taken out of its works into a part of its own (AirGround::TakePaint). */
	void Strips(const std::string& Name, const StageGround::Stage& Stage)
	{
		const AirGround::Drawn* Works = StageGround::PartOf(Stage, "works");
		const auto Named = std::find(Stage.Names.begin(), Stage.Names.end(), std::string("runway"));
		Check(Works && Named != Stage.Names.end(), Name + ": a stage with works and a runway's paint");
		if (!Works || Named == Stage.Names.end()) return;
		const AirGround::Rgb8 Paint = Stage.Palette[static_cast<size_t>(Named - Stage.Names.begin())];
		std::vector<std::pair<double, double>> Middles;
		for (const StageGround::Strip& R : Stage.Runways) Middles.emplace_back(R.E, R.N);
		AirGround::Drawn Left = *Works;
		const std::vector<AirGround::Drawn> Taken = AirGround::TakePaint(Left, Paint, "runway", Middles);
		auto Flat = [](const AirGround::Drawn& D)
		{
			double Sum = 0.0;
			for (size_t T = 0; T + 2 < D.Tris.size(); T += 3)
			{
				const size_t A = static_cast<size_t>(D.Tris[T]), B = static_cast<size_t>(D.Tris[T + 1]), C = static_cast<size_t>(D.Tris[T + 2]);
				Sum += std::fabs((D.X[B] - D.X[A]) * (D.Y[C] - D.Y[A]) - (D.Y[B] - D.Y[A]) * (D.X[C] - D.X[A])) * 0.5;
			}
			return Sum;
		};
		size_t Faces = Left.Tris.size(), Bare = 0;
		double Area = Flat(Left), Off = 0.0;
		for (size_t K = 0; K < Taken.size(); ++K)
		{
			Faces += Taken[K].Tris.size();
			Area += Flat(Taken[K]);
			Bare += Taken[K].Tris.empty() ? 1 : 0;
			for (size_t P = 0; P < Taken[K].X.size(); ++P) Off = std::max(Off, std::hypot(Taken[K].X[P] - Middles[K].first, Taken[K].Y[P] - Middles[K].second) - Stage.Runways[K].Long * 0.5);
		}
		int Still = 0;
		for (const int I : Left.Tris)
		{
			const AirGround::Rgb8& C = Left.Colours[static_cast<size_t>(I)];
			Still += C.R == Paint.R && C.G == Paint.G && C.B == Paint.B ? 1 : 0;
		}
		Check(Taken.size() == Stage.Runways.size() && Bare == 0 && Off < 60.0, Name + ": a strip of its own for each of its " + std::to_string(Stage.Runways.size()) + " runways, where that runway lies (" + std::to_string(Off) + " m past its end at most)");
		Check(Faces == Works->Tris.size() && std::fabs(Area - Flat(*Works)) < 1.0 && Still == 0 && Left.X.size() == Works->X.size(), Name + ": no face of the works lost, and none of a runway's paint left there");
		AirGround::Drawn Same = *Works;
		Check(AirGround::TakePaint(Same, Paint, "runway", {}).empty() && Same.Tris == Works->Tris, Name + ": no runways, nothing taken");
	}

	/** The field of a battle fought over a stage (AIR-SCENE.md item 142), on the stage's own land. */
	void OnStage(const std::string& Name, const std::string& File, const AirFeed::Recording& Rec, const AirShow::Show& Show)
	{
		const AirFeed::Sky& Board = Rec.Board;
		StageGround::Stage Stage;
		const bool bRead = StageGround::Read(File, Board.StageAimX, Board.StageAimY, Stage);
		Check(bRead && StageGround::PartOf(Stage, "land"), Name + ": its stage's land (" + File + ")");
		if (!bRead || !StageGround::PartOf(Stage, "land")) return;
		Strips(Name, Stage);
		const AirGround::Drawn& Land = *StageGround::PartOf(Stage, "land");
		AirStageLand::Given Given;
		Given.Land = std::make_shared<const AirGround::Drawn>(Land);
		Given.Stage = Board.StageKey;
		Given.AimX = Board.StageAimX;
		Given.AimY = Board.StageAimY;
		Given.Turn = Board.StageTurn;
		Given.TargetX = Board.TargetX;
		Given.TargetY = Board.TargetY;
		Given.Seed = Rec.Seed ? Rec.Seed : 238;
		const double SunWay = Stage.SunAzimuth - Board.StageTurn;
		Given.SunX = std::sin(SunWay) * std::cos(Stage.SunElevation);
		Given.SunY = std::cos(SunWay) * std::cos(Stage.SunElevation);
		Given.SunZ = std::sin(Stage.SunElevation);
		auto Near = [&Given](double X, double Y)
		{
			AirStageLand::Given Here = Given;
			Here.X = X;
			Here.Y = Y;
			return std::make_unique<const AirStageLand::Near>(Here);
		};
		// ---- Along the stage's own runway ----
		std::vector<AirDesk::Flyover::Strip> Runways;
		for (const StageGround::Strip& R : Stage.Runways)
		{
			AirDesk::Flyover::Strip Strip;
			StageGround::ToBoard(Board, R.E, R.N, Strip.X, Strip.Y);
			Strip.Heading = R.Heading - Board.StageTurn;
			Strip.Long = R.Long;
			Runways.push_back(Strip);
		}
		AirDesk::Flyover Plain, Fly;
		AirDesk::Flyover::Field Was, Home;
		Plain.Begin(Show.Groups(), Board.TargetX, Board.TargetY, Board.PlaceKind == "harbour");
		Fly.Begin(Show.Groups(), Board.TargetX, Board.TargetY, Board.PlaceKind == "harbour");
		Fly.SetStrips(Runways);
		const bool bBoth = Plain.BeginClimb(Board, Show.Groups(), Show.Ground) && Plain.Home(Was) && Fly.BeginClimb(Board, Show.Groups(), Show.Ground) && Fly.Home(Home);
		Check(bBoth, Name + ": a scramble with the stage's runways known, as without");
		if (!bBoth) return;
		size_t On = 0;
		double Off = 1e9;
		for (size_t K = 0; K < Runways.size(); ++K)
		{
			const double Far = std::hypot(Runways[K].X - Home.At.X, Runways[K].Y - Home.At.Y);
			if (Far < Off) { Off = Far; On = K; }
		}
		Check(Off < AirDesk::Flyover::OnStrip && std::fabs(std::fabs(std::cos(Home.Heading - Runways[On].Heading)) - 1.0) < 1e-6 && std::cos(Home.Heading - Was.Heading) >= 0.0,
			Name + ": it takes off along " + Stage.Runways[On].Name + ", by the end nearer the way it meant to go");
		Check(std::fabs(Home.At.X - Was.At.X) < 1e-6 && std::fabs(Home.At.Y - Was.At.Y) < 1e-6, Name + ": from where it stood, as before");
		// ---- Where a field can lie, and where not ----
		AirField::Site Site;
		Site.X = Home.At.X;
		Site.Y = Home.At.Y;
		Site.Heading = Home.Heading;
		Site.EyeX = Home.Eye.X;
		Site.EyeY = Home.Eye.Y;
		Site.Look = std::atan2(Home.Look.X - Home.Eye.X, Home.Look.Y - Home.Eye.Y);
		Site.Nation = Home.Nation;
		Site.Span = Home.Span;
		Site.Seed = Given.Seed;
		Site.bUntouched = true;
		Site.bPalms = true;
		const std::unique_ptr<const AirStageLand::Near> Country = Near(Site.X, Site.Y);
		Check(Country->Carries(Site), Name + ": the land carries a field at " + Stage.Runways[On].Name);
		for (const char* Not : { "Haleiwa", "Ford Island", "Bellows Field" })
		{
			for (size_t K = 0; K < Runways.size(); ++K)
			{
				if (Stage.Runways[K].Name != Not) continue;
				AirField::Site There = Site;
				There.X = Runways[K].X;
				There.Y = Runways[K].Y;
				There.Heading = Runways[K].Heading;
				Check(!Near(There.X, There.Y)->Carries(There), Name + ": none at " + Not + ", at the water's edge");
			}
		}
		const size_t Top = static_cast<size_t>(std::max_element(Land.Z.begin(), Land.Z.end()) - Land.Z.begin());
		AirField::Site Peak = Site;
		StageGround::ToBoard(Board, Land.X[Top], Land.Y[Top], Peak.X, Peak.Y);
		Check(!Near(Peak.X, Peak.Y)->Carries(Peak), Name + ": none on its highest mountain");
		// ---- Its pictures on the land's own triangles ----
		const std::vector<AirLand::Frame> Frames = AirField::Frames(Site);
		double Worst = 0.0, E = 0.0, N = 0.0, Z = 0.0, Rgb[3] = {};
		int Missed = 0;
		for (int K = 0; K < 60; ++K)
		{
			// (points strewn over the middle picture, the field's own among them)
			const double X = Frames[1].X0 + (Frames[1].X1() - Frames[1].X0) * std::fmod(0.5 + K * 0.7548776662, 1.0), Y = Frames[1].Y0 + (Frames[1].Y1() - Frames[1].Y0) * std::fmod(0.5 + K * 0.5698402910, 1.0);
			ToStage(Board, X, Y, E, N);
			if (!Over(Land, E, N, Z, Rgb)) { ++Missed; continue; }
			Worst = std::max(Worst, std::fabs(Country->Height(X, Y) - Z));
		}
		Check(Missed == 0 && Worst < 0.01, Name + ": the land's height as the stage draws it, to a centimetre (" + std::to_string(Worst) + " m off at most)");
		for (size_t F = 0; F < Frames.size(); ++F)
		{
			const AirStageLand::Sheet Sheet = Country->Under(Frames[F]);
			double Area = 0.0, High = 0.0;
			int Out = 0, Tilted = 0;
			for (size_t P = 0; P < Sheet.Points.size(); P += 3)
			{
				const double X = Sheet.Points[P], Y = Sheet.Points[P + 1];
				Out += X < Frames[F].X0 - 0.01 || X > Frames[F].X1() + 0.01 || Y < Frames[F].Y0 - 0.01 || Y > Frames[F].Y1() + 0.01 ? 1 : 0;
				High = std::max(High, std::fabs(Country->Height(std::clamp(X, Frames[F].X0 + 1e-3, Frames[F].X1() - 1e-3), std::clamp(Y, Frames[F].Y0 + 1e-3, Frames[F].Y1() - 1e-3)) - Sheet.Points[P + 2]));
				const double Long = std::sqrt(Sheet.Normals[P] * Sheet.Normals[P] + Sheet.Normals[P + 1] * Sheet.Normals[P + 1] + Sheet.Normals[P + 2] * Sheet.Normals[P + 2]);
				Tilted += std::fabs(Long - 1.0) > 0.01 || Sheet.Normals[P + 2] <= 0.0 ? 1 : 0;
			}
			for (size_t T = 0; T + 2 < Sheet.Triangles.size(); T += 3)
			{
				const double* A = &Sheet.Points[static_cast<size_t>(Sheet.Triangles[T]) * 3];
				const double* B = &Sheet.Points[static_cast<size_t>(Sheet.Triangles[T + 1]) * 3];
				const double* C = &Sheet.Points[static_cast<size_t>(Sheet.Triangles[T + 2]) * 3];
				Area += std::fabs((B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0])) * 0.5;
			}
			const double Whole = (Frames[F].X1() - Frames[F].X0) * (Frames[F].Y1() - Frames[F].Y0), Reach = AirStageLand::Near::Reach;
			// (the farthest picture may run past the shore or past what is kept of the land: no more of it than that)
			Check(F + 1 < Frames.size() ? std::fabs(Area / Whole - 1.0) < 1e-3 : Area / Whole < 1.001 && Area / Whole > 0.80, Name + ": picture " + std::to_string(F) + "'s sheet covers it, " + std::to_string(Area / Whole * 100.0) + "%");
			Check(Out == 0 && High < 0.05 && Tilted == 0, Name + ": picture " + std::to_string(F) + "'s sheet lies on the land and in the picture (" + std::to_string(Out) + " points out, " + std::to_string(High) + " m off, " + std::to_string(Tilted) + " odd normals)");
			Check(Frames[F].X0 >= Site.X - Reach && Frames[F].X1() <= Site.X + Reach && Frames[F].Y0 >= Site.Y - Reach && Frames[F].Y1() <= Site.Y + Reach, Name + ": picture " + std::to_string(F) + " within the land that is kept");
		}
		// ---- What it all runs out into: the stage's own colours at the last picture's edge ----
		const AirLand::Frame& Last = Frames.back();
		double Apart = 0.0;
		int Edges = 0;
		std::vector<uint8_t> Whole(static_cast<size_t>(Last.W) * static_cast<size_t>(Last.H) * 4);
		for (int K = 0; K < 80; ++K)
		{
			const int Along = (K / 4 * 2 + 1) * (K % 4 < 2 ? Last.W : Last.H) / 40;
			const int Col = K % 4 < 2 ? Along : K % 4 == 2 ? 0 : Last.W - 1, Row = K % 4 >= 2 ? Along : K % 4 == 0 ? 0 : Last.H - 1;
			Country->PaintSpan(Last, Row, Col, Col + 1, Whole.data(), nullptr);
			ToStage(Board, Last.X0 + (Col + 0.5) * Last.Step, Last.Y0 + (Last.H - Row - 0.5) * Last.Step, E, N);
			if (!Over(Land, E, N, Z, Rgb)) continue;
			++Edges;
			const uint8_t* Px = &Whole[(static_cast<size_t>(Row) * static_cast<size_t>(Last.W) + static_cast<size_t>(Col)) * 4];
			for (size_t C = 0; C < 3; ++C) Apart = std::max(Apart, std::fabs(Px[C] - Rgb[C]));
		}
		Check(Edges >= 40 && Apart < 3.0, Name + ": at the last picture's edge the stage's own colours (" + std::to_string(Edges) + " points, " + std::to_string(Apart) + " of 255 apart at most)");
		// ---- The field itself ----
		const AirLand::Frame& Middle = Frames[1];
		std::vector<uint8_t> Rgba(static_cast<size_t>(Middle.W) * static_cast<size_t>(Middle.H) * 4, 7);
		std::vector<float> Heights(static_cast<size_t>(Middle.W) * static_cast<size_t>(Middle.H));
		Bands(Middle.H, [&](int A, int B) { AirField::Paint(Site, *Country, Middle, A, B, Rgba.data(), Heights.data()); });
		AirField::Made Made = AirField::Build(Site, *Country, Middle, Rgba.data(), Heights.data());
		const std::vector<float> Level = Made.Works.Points;
		AirStageLand::Drape(Made.Works, Site, *Country);
		AirStageLand::Drape(Made.Wheels, Site, *Country);
		Faces(Name + ": what stands on its slopes", Made.Works);
		Faces(Name + ": the rolling wheels", Made.Wheels);
		double Sunk = 0.0;
		for (size_t P = 0; P < Level.size(); P += 3)
		{
			double X = 0.0, Y = 0.0;
			AirField::ToBoard(Site, Made.Works.Points[P], Made.Works.Points[P + 1], X, Y);
			Sunk = std::max(Sunk, std::fabs((Made.Works.Points[P + 2] + Country->Height(Site.X, Site.Y) - Country->Height(X, Y)) - Level[P + 2]));
		}
		Check(Sunk < 0.01, Name + ": all that stands there as high over the slope as over level ground (" + std::to_string(Sunk) + " m off at most)");
		const size_t All = Made.Works.Triangles.size() / 3, Pieces = AirField::Cut(Made.Works, 30000).size();
		Check(All > 15000 && All < 420000 && Pieces <= 24, Name + ": 15,000 to 420,000 faces in 24 pieces at most (" + std::to_string(All) + " in " + std::to_string(Pieces) + ")");
		Fighters(Name + ", untouched", Site, Made, 20, "twenty");
		// (those that roll keep one height among them, their wheels being one mesh: none far off the ground for it)
		double Slip = 0.0;
		for (double Into = 0.0; Into <= AirDesk::Flyover::ClimbLong + 2.5; Into += 0.5)
		{
			std::vector<double> Rise;
			for (const AirField::Stand& F : Made.Fighters)
			{
				if (!F.bRolls) continue;
				double X0 = 0.0, Y0 = 0.0, X = 0.0, Y = 0.0;
				AirField::ToBoard(Site, F.Ahead, F.Aside, X0, Y0);
				AirField::ToBoard(Site, F.Ahead - AirField::RollSpeed * Into, F.Aside, X, Y);
				Rise.push_back(Country->Height(X, Y) - Country->Height(X0, Y0));
			}
			double Mean = 0.0;
			for (const double R : Rise) Mean += R / static_cast<double>(Rise.size());
			for (const double R : Rise) Slip = std::max(Slip, std::fabs(R - Mean));
		}
		Check(Slip < 0.25, Name + ": the rolling ones' wheels on the ground, to a hand's breadth or two (" + std::to_string(Slip) + " m)");
		double Light = 0.0;
		size_t Bare = 0;
		for (size_t I = 0; I + 3 < Rgba.size(); I += 4) { Light += (Rgba[I] + Rgba[I + 1] + Rgba[I + 2]) / 3.0; Bare += Rgba[I] == 7 && Rgba[I + 1] == 7 && Rgba[I + 2] == 7 ? 1 : 0; }
		Light /= static_cast<double>(Rgba.size() / 4);
		Check(Bare < 40 && Light > 45.0 && Light < 190.0, Name + ": every point painted, " + std::to_string(static_cast<int>(Light)) + " of 255 on the whole");
		Check(Country->Plots() > 200, Name + ": its cane and pineapple in fields (" + std::to_string(Country->Plots()) + ")");
		std::printf("%-22s %-5s %6zu faces, %2zu pieces, %5d trees, %3d houses, ground %3.0f of 255, on the stage's own land\n", Name.c_str(), Site.Nation.c_str(), All, Pieces, Made.Trees, Made.Houses, Light);
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4) return 2;
	const std::string Source = Argv[1], Plans = Read(Argv[2]);
	int Scrambles = 0, Nations = 0, Stages = 0;
	for (int K = 3; K < Argc; ++K)
	{
		const std::string Path = Argv[K], Name = Path.substr(Path.find_last_of('/') + 1);
		AirFeed::Recording Rec;
		std::string Why;
		if (!AirFeed::ReadRecording(Read(Path), Rec, Why) || Rec.Views.size() < 2) continue;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		const auto Land = std::make_shared<const AirGround::BoardLand>(Rec.Board.Land);
		if (!Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		for (size_t V = 0; V < 2; ++V) Show.Take(Rec.Views[V].Head.T, Rec.Views[V].Groups, Rec.Views[V].Events, Rec.Views[V].Ships);
		Show.Advance(Rec.Views[0].Head.T);
		AirDesk::Flyover Fly;
		AirDesk::Flyover::Field Home;
		if (!Fly.Begin(Show.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, Rec.Board.PlaceKind == "harbour")) continue;
		Check(!Fly.Home(Home), Name + ": no field before a scramble is staged");
		const bool bClimb = Fly.BeginClimb(Rec.Board, Show.Groups(), Show.Ground);
		Check(Fly.Home(Home) == (bClimb && Fly.Scrambling()), Name + ": a field where the third shot is a scramble, and only there");
		if (!bClimb || !Fly.Scrambling()) continue;
		if (!Rec.Board.StageKey.empty())
		{
			++Stages;
			OnStage(Name, Source + "/../../Content/Data/Stages/" + Rec.Board.StageKey + ".json", Rec, Show);
		}
		++Scrambles;
		const double From = AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong, Long = AirDesk::Flyover::ClimbLong;
		Check(!Fly.HomeSeen(From - 0.01) && Fly.HomeSeen(From) && Fly.HomeSeen(From + Long - 0.01) && !Fly.HomeSeen(From + Long), Name + ": seen in its own shot only");
		// (the shot waits for a field still being made, FieldWait at most, on the target's last picture; for one that is
		// made, or never asked for, not at all: AIR-SCENE.md item 143)
		{
			const auto Begins = [&](double MadeAt, double Frame, double& Waited, double& Still)
			{
				double T = 0.0, Real = 0.0, Last = 0.0;
				Waited = Still = 0.0;
				const std::vector<AirShow::PlaneOut> Now = Show.Planes();
				AirShow::Vec Eye;
				while (T < From && Real < 60.0)
				{
					Last = T;
					Real += Frame;
					T = Fly.Clock(T, Frame, Real < MadeAt, Waited);
					const AirDesk::Flyover::Shot At = Fly.At(T, Show.Groups(), Now);
					if (T < From && Last > From - 0.01) Still = std::max(Still, (At.Eye - Eye).Length());
					Eye = At.Eye;
				}
				return Real;
			};
			double Waited = 0.0, Still = 0.0;
			const double Plain = Begins(0.0, 1.0 / 60.0, Waited, Still);
			Check(Waited == 0.0 && std::fabs(Plain - From) < 0.02, Name + ": a field made in time leaves the opening's clock as it was");
			const double Late = Begins(From + 1.2, 1.0 / 60.0, Waited, Still);
			Check(std::fabs(Late - From - 1.2) < 0.04 && std::fabs(Waited - 1.2) < 0.04 && Still < 0.05, Name + ": one made 1.2 s late has its shot 1.2 s later, the eye at rest meanwhile");
			const double Never = Begins(1e9, 1.0 / 60.0, Waited, Still);
			Check(Never > From + AirDesk::Flyover::FieldWait && Never < From + AirDesk::Flyover::FieldWait + 0.3, Name + ": one that is never made holds the shot 3 s and no more");
			const double Slow = Begins(1e9, 0.9, Waited, Still);
			Check(Slow < From + AirDesk::Flyover::FieldWait + 2.0, Name + ": nor on a machine that draws a picture a second");
			double None = 0.0;
			Check(Fly.Clock(From, 0.1, true, None) == From + 0.1 && None == 0.0, Name + ": once the shot is on nothing holds it");
		}
		Check(Fly.Climbers(From + Long + 1.0).empty() && Fly.Climbers(From + Long + 1.0, 2.5).size() == Fly.Climbers(From).size() && Fly.Climbers(From + Long + 2.5, 2.5).empty(),
			Name + ": the squadron climbs on through the glide where it is asked to");
		AirField::Site Site;
		Site.X = Home.At.X;
		Site.Y = Home.At.Y;
		Site.Heading = Home.Heading;
		Site.EyeX = Home.Eye.X;
		Site.EyeY = Home.Eye.Y;
		Site.Look = std::atan2(Home.Look.X - Home.Eye.X, Home.Look.Y - Home.Eye.Y);
		Site.Nation = Home.Nation;
		Site.Span = Home.Span;
		Site.Seed = Rec.Seed ? Rec.Seed : 238;
		// ---- The way there and back, and the pictures under the shot ----
		double Ahead = 0.0, Aside = 0.0, X = 0.0, Y = 0.0;
		AirField::ToBoard(Site, 321.0, -87.0, X, Y);
		AirField::ToField(Site, X, Y, Ahead, Aside);
		Check(std::fabs(Ahead - 321.0) < 1e-6 && std::fabs(Aside + 87.0) < 1e-6, Name + ": a point of the field to the board and back");
		const std::vector<AirLand::Frame> Frames = AirField::Frames(Site);
		Check(Frames.size() == 3 && Frames[0].Step < Frames[1].Step && Frames[1].Step < Frames[2].Step, Name + ": three pictures, the finest first");
		if (Frames.size() != 3) continue;
		for (size_t F = 0; F < 2; ++F)
		{
			const AirLand::Frame &In = Frames[F], &Out = Frames[F + 1];
			Check(In.X0 >= Out.X0 && In.Y0 >= Out.Y0 && In.X1() <= Out.X1() && In.Y1() <= Out.Y1(), Name + ": each picture inside the next");
		}
		// (the ground under the middle of the shot, and under its lower corners: on the finest or the middle picture)
		int Off = 0, Coarse = 0;
		for (double T = From; T < From + Long; T += 0.25)
		{
			const AirDesk::Flyover::Shot Shot = Fly.At(T, Show.Groups(), Show.Planes());
			const double Way = std::atan2(Shot.Look.X - Shot.Eye.X, Shot.Look.Y - Shot.Eye.Y);
			for (const double Turn : { -0.45, -0.2, 0.0, 0.2, 0.45 })
			{
				for (const double Out : { 130.0, 300.0, 700.0 })
				{
					const double GX = Shot.Eye.X + std::sin(Way + Turn) * Out, GY = Shot.Eye.Y + std::cos(Way + Turn) * Out;
					Coarse += !Frames[0].Holds(GX, GY) && Out < 200.0 ? 1 : 0;
					Off += !Frames[1].Holds(GX, GY) ? 1 : 0;
				}
			}
		}
		Check(Off == 0, Name + ": the near ground of the shot on the middle picture (" + std::to_string(Off) + " points off it)");
		Check(Coarse == 0, Name + ": the nearest ground on the finest picture (" + std::to_string(Coarse) + " points off it)");
		// ---- The squadron climbs out over the runway ----
		int Beside = 0;
		for (const AirShow::PlaneOut& P : Fly.Climbers(From))
		{
			AirField::ToField(Site, P.At.X, P.At.Y, Ahead, Aside);
			Beside += std::fabs(Aside - AirField::RunwayAside) > AirField::RunwayWide * 0.5 + 45.0 || Ahead < AirField::RunwayFrom || Ahead > AirField::RunwayTo + 200.0 ? 1 : 0;
		}
		Check(Beside == 0, Name + ": the squadron over its runway as the shot begins (" + std::to_string(Beside) + " beside it)");
		// ---- The field itself, its own nation's and every other's ----
		AirLand::Place Place;
		Place.AimX = Rec.Board.TargetX;
		Place.AimY = Rec.Board.TargetY;
		Place.NorthX = Rec.Board.NorthX;
		Place.NorthY = Rec.Board.NorthY;
		if (!Rec.Board.Terrain.empty()) Place.Terrain = Rec.Board.Terrain;
		Place.Name = Rec.Board.PlaceName;
		Place.Month = Rec.Board.Month + 1;
		Place.Seed = Site.Seed;
		Place.Land = Rec.Board.Land;
		Place.Rivers = Rec.Board.Rivers;
		AirLand::SunAt(std::isfinite(Rec.Board.Latitude) ? Rec.Board.Latitude : 50.0, Place.Month, 12.5, Place.NorthX, Place.NorthY, Place.SunX, Place.SunY, Place.SunZ);
		const AirLand::Painter Country(Place, Plans);
		const AirLand::Frame& Middle = Frames[1];
		std::vector<std::string> Whose = { Site.Nation };
		if (Scrambles == 1) Whose = { "GER", "UK", "USA", "JAP", "USSR", "ITA", "FIN" }; // (the first recording's place, for all of them)
		for (const std::string& Nation : Whose)
		{
			++Nations;
			const std::string Which = Name + ", " + Nation;
			Site.Nation = Nation;
			std::vector<uint8_t> Rgba(static_cast<size_t>(Middle.W) * static_cast<size_t>(Middle.H) * 4, 7);
			std::vector<float> Heights(static_cast<size_t>(Middle.W) * static_cast<size_t>(Middle.H));
			Bands(Middle.H, [&](int A, int B) { AirField::Paint(Site, Country, Middle, A, B, Rgba.data(), Heights.data()); });
			const AirField::Made Made = AirField::Build(Site, Country, Middle, Rgba.data(), Heights.data());
			Faces(Which + ": what stands there", Made.Works);
			Faces(Which + ": the rolling wheels", Made.Wheels);
			const size_t All = Made.Works.Triangles.size() / 3;
			Check(All > 15000 && All < 420000, Which + ": 15,000 to 420,000 faces (" + std::to_string(All) + ")");
			const std::vector<AirField::Mesh> Pieces = AirField::Cut(Made.Works, 30000);
			size_t FacesCut = 0, Most = 0;
			double Sum = 0.0, SumCut = 0.0;
			auto Weigh = [](const AirField::Mesh& M) { double S = 0.0; for (int I : M.Triangles) for (size_t C = 0; C < 3; ++C) S += M.Points[static_cast<size_t>(I) * 3 + C] * (1.0 + static_cast<double>(C)); return S; };
			Sum = Weigh(Made.Works);
			for (const AirField::Mesh& Piece : Pieces) { FacesCut += Piece.Triangles.size() / 3; Most = std::max(Most, Piece.Count()); SumCut += Weigh(Piece); }
			Check(FacesCut == All && Most <= 30000 && std::fabs(Sum - SumCut) <= 1e-6 * std::fabs(Sum) + 1.0, Which + ": cut in " + std::to_string(Pieces.size()) + " pieces of 30,000 points at most, no face lost");
			Check(Pieces.size() <= 24, Which + ": no more than 24 pieces, one a frame (" + std::to_string(Pieces.size()) + ")");
			Fighters(Which, Site, Made, 15, "fifteen");
			// (painted, not left as it was handed in; and not black: the Mac's picture was)
			double Light = 0.0;
			size_t Bare = 0;
			for (size_t I = 0; I + 3 < Rgba.size(); I += 4) { Light += (Rgba[I] + Rgba[I + 1] + Rgba[I + 2]) / 3.0; Bare += Rgba[I] == 7 && Rgba[I + 1] == 7 && Rgba[I + 2] == 7 ? 1 : 0; }
			Light /= static_cast<double>(Rgba.size() / 4);
			Check(Bare < 40 && Light > 45.0 && Light < 190.0, Which + ": every point painted, " + std::to_string(static_cast<int>(Light)) + " of 255 on the whole");
			std::printf("%-22s %-5s %6zu faces, %2zu pieces, %5d trees, %3d houses, ground %3.0f of 255\n", Name.c_str(), Nation.c_str(), All, Pieces.size(), Made.Trees, Made.Houses, Light);
		}
		Site.Nation = Home.Nation;
		// ---- The sun let through the deck to it: a deck whose every tile leaves a sixth, the day's own sun ----
		const AirSky::Vec Sun(Place.SunX, Place.SunY, Place.SunZ);
		AirSky::DeckShade Shade;
		Shade.Side = 256;
		Shade.Period = 44000.0;
		Shade.Origin = AirSky::Vec(-21000.0, -23000.0, 0.0);
		Shade.Z = 1900.0;
		Shade.Top = 2600.0;
		Shade.Through = 0.16;
		Shade.Light.assign(256u * 256u, 41);
		const std::vector<uint8_t> Before = Shade.Light;
		AirField::ToBoard(Site, 650.0, -120.0, X, Y);
		AirSky::OpenOver(Shade, AirSky::Vec(X, Y, 2.0), Sun, 1300.0, 1500.0);
		double Least = 1.0, Most = 0.0;
		for (const double A : { -200.0, 300.0, 700.0, 1100.0, 1500.0 })
		{
			for (const double B : { -700.0, -300.0, 0.0, 300.0 })
			{
				AirField::ToBoard(Site, A, B, X, Y);
				Least = std::min(Least, Shade.At(AirSky::Vec(X, Y, 2.0), Sun));
			}
		}
		for (int K8 = 0; K8 < 24; ++K8)
		{
			AirField::ToBoard(Site, 650.0 + 6000.0 * std::cos(K8 * 0.2618), -120.0 + 6000.0 * std::sin(K8 * 0.2618), X, Y);
			Most = std::max(Most, Shade.At(AirSky::Vec(X, Y, 2.0), Sun));
		}
		int Darker = 0;
		for (size_t I = 0; I < Before.size(); ++I) Darker += Shade.Light[I] < Before[I] ? 1 : 0;
		Check(Least > 0.95 && Most < 0.17 && Darker == 0, Name + ": all the sun on the field (" + std::to_string(Least) + "), the deck's own shade 6 km off (" + std::to_string(Most) + ")");
		// ---- The country's own pictures: where one ends its paint is as coarse as the next one's, so no line is seen ----
		const std::vector<AirLand::Frame> Lands = AirLand::Frames(Place);
		for (size_t F = 0; F + 1 < Lands.size(); ++F)
		{
			const AirLand::Frame& In = Lands[F];
			const double MX = (In.X0 + In.X1()) * 0.5, MY = (In.Y0 + In.Y1()) * 0.5;
			double Jump = 0.0, Last = 0.0;
			for (double EX = MX; EX < In.X1(); EX += In.Step)
			{
				const double Now = In.StepAt(EX, MY);
				if (Last > 0.0) Jump = std::max(Jump, std::fabs(std::log(Now / Last)));
				Last = Now;
			}
			Check(std::fabs(In.StepAt(MX, MY) - In.Step) < 1e-9 && std::fabs(In.StepAt(In.X1() - 0.01, MY) - Lands[F + 1].Step) < 0.05 * Lands[F + 1].Step && Jump < 0.02,
				Name + ": the " + std::to_string(static_cast<int>(In.Step)) + " m picture painted ever coarser to its neighbour's step at its edge");
		}
	}
	// ---- The scene's code: the row, and where the scene asks for the field (what no cloud test can run) ----
	{
		const std::string Battle = Read(Source + "/Battle/AirBattle.cpp"), HomeCode = Read(Source + "/Battle/AirBattleHome.cpp"), Camera = Read(Source + "/Battle/AirBattleCamera.cpp");
		const std::string Rules = Read(Source + "/Battle/LandLive.cpp"), Ship = Read(Source + "/Release2Ship.cpp");
		Check(Count(Rules, "{ TEXT(\"flyHomeField\"), TEXT(\"An airfield under the take-off\"), ") == 1 && Count(Ship, "{ TEXT(\"flyHomeField\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyHomeField\"), true, ") == 1,
			"the row flyHomeField on the card and on the ship list, on");
		Check(Count(Camera, "S.bHomeField = S.bClimbShot && FLandLive::RuleNow(TEXT(\"flyHomeField\"));") == 1, "the row read with the camera's, under flyClimbShot");
		Check(Count(Battle, "HomeStep();") == 1 && Count(Battle, "HomeDrawn(WithClimb);") == 1 && Count(Battle, "HomeSun();") == 1, "the scene's three places for the field, once each");
		Check(Battle.find("\tAimEye(Real);") < Battle.find("HomeStep();") && Battle.find("HomeStep();") < Battle.find("\tDraw(Real);"), "the field stepped after the eye is aimed and before the aircraft are drawn");
		Check(Count(Battle, "S.FlyT = S.Fly.Clock(S.FlyT, Real, HomeMaking(), S.FlyWaited);") == 1 && Count(Battle, "S.FlyT += Real;") == 0 && Count(Battle, "S.FlyWaited = 0.0;") == 1,
			"the opening's clock waits for a field being made");
		// (what a bomb strikes, AIR-SCENE.md item 140: the painter's answers 0 to 6 as the effects kit's grounds, and the scene
		// asking it for every bomb on land)
		const char* Grounds[] = { "water", "earth", "woods", "water", "town", "town", "town" };
		int Struck = 0;
		for (int What = 0; What < 7; ++What) Struck += std::string(AirLand::BurstsOn(What)) == Grounds[What] ? 1 : 0;
		Check(Struck == 7 && std::string(AirLand::BurstsOn(-1)) == "earth", "a bomb's burst by the ground it strikes: sea and river water, fields earth, woods, and a town's streets");
		Check(Count(Battle, "const FString Struck = E.What == \"water\" ? FString(TEXT(\"water\")) : BombGround(E.At.X, E.At.Y);") == 1
			&& Count(Battle, "return UTF8_TO_TCHAR(AirLand::BurstsOn(LandMade->Painter->What(X, Y)));") == 1 && Count(Battle, "if (Struck != TEXT(\"water\"))") == 1,
			"every bomb on land asks the painted country what it strikes, and leaves no crater in a river");
		const std::string StageCode = Read(Source + "/Battle/AirStage.cpp");
		const size_t Given = Battle.find("S.Fly.SetStrips(Strips);"), Begun = Battle.find("if (S.bClimbShot && S.Fly.BeginClimb(");
		Check(Count(Battle, "S.Fly.SetStrips(Strips);") == 1 && Given < Begun && Battle.find("if (S.bHomeField && Stage && Stage->HasGround())") < Given, "a raised stage's runways given before the take-off is staged, with the row on");
		Check(Count(HomeCode, "AirStageLand::Drape(") == 2 && Count(HomeCode, "Site.Y, false);") == 1 && Count(HomeCode, "Site.Y, true);") == 1 && Count(HomeCode, "Stage->ShowRunwayBy(") == 2, "on a stage the field's works and wheels on its slopes, and the stage's own strip left out while it shows, no longer");
		Check(Count(StageCode, "AirGround::TakePaint(Part, ") == 1 && Count(StageCode, "Land = std::make_shared<const AirGround::Drawn>(Part);") == 1, "a stage's runways in meshes of their own, and its land kept as drawn");
		Check(Count(HomeCode, "if (!S.bHomeField || ") == 1 && Count(HomeCode, "!State->bHomeField || ") == 1, "off, nothing is painted and no gap opened");
	}
	Check(Stages >= 1, "at least one of them over a stage");
	Check(Scrambles >= 3 && Nations >= 9, "at least three recordings with a scramble, and seven nations (" + std::to_string(Scrambles) + ", " + std::to_string(Nations) + ")");
	std::printf("%d recordings with a scramble; %d checks, %d failed\n", Scrambles, Passed + Failed, Failed);
	return Failed ? 1 : 0;
}
