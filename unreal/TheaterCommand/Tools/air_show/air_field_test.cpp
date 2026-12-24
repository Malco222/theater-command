// The home field under the opening's take-off (the row flyHomeField, "An airfield under the take-off"; AIR-SCENE.md item
// 121): the very field the scene shows (Battle/AirField), built off each recording whose defence scrambles and for each
// nation, and judged: its pictures lie where the shot looks and in one another, every face is wound the way its normal
// points, a mesh cut in pieces loses nothing, its fighters stand on hard ground clear of one another and of the runway,
// the squadron climbs out over the runway, it keeps its budget; the gap in the deck's shade over it (AirSky::OpenOver);
// the country's own pictures meeting at one step (AirLand's Rim); and the row and its hooks in the scene's code.
// air_field_test <Source/TheaterCommand> <towns.json> <recording.json>...

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirField.h"
#include "Battle/AirGround.h"
#include "Battle/AirSky.h"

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
}

int main(int Argc, char** Argv)
{
	if (Argc < 4) return 2;
	const std::string Source = Argv[1], Plans = Read(Argv[2]);
	int Scrambles = 0, Nations = 0;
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
		++Scrambles;
		const double From = AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong, Long = AirDesk::Flyover::ClimbLong;
		Check(!Fly.HomeSeen(From - 0.01) && Fly.HomeSeen(From) && Fly.HomeSeen(From + Long - 0.01) && !Fly.HomeSeen(From + Long), Name + ": seen in its own shot only");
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
			// ---- Its fighters ----
			int Rolling = 0, Soft = 0, OnRunway = 0, Close = 0, Outside = 0;
			for (size_t A = 0; A < Made.Fighters.size(); ++A)
			{
				const AirField::Stand& F = Made.Fighters[A];
				Rolling += F.bRolls ? 1 : 0;
				for (double Into = 0.0; Into <= (F.bRolls ? Long + 2.5 : 0.0); Into += 0.5)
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
			Check(Made.Fighters.size() == 15 && Rolling == 4, Which + ": fifteen fighters, four of them rolling (" + std::to_string(Made.Fighters.size()) + ", " + std::to_string(Rolling) + ")");
			Check(Soft == 0 && Outside == 0, Which + ": every fighter on the field's hard ground, all through the shot (" + std::to_string(Soft) + " on grass, " + std::to_string(Outside) + " outside)");
			Check(OnRunway == 0, Which + ": the runway clear of them");
			Check(Close == 0, Which + ": none within a wing's width of another (" + std::to_string(Close) + ")");
			Check(!Made.Wheels.Triangles.empty(), Which + ": wheels under the rolling ones");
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
		// (what a bomb strikes, AIR-SCENE.md item 140: the painter's answers 0 to 6 as the effects kit's grounds, and the scene
		// asking it for every bomb on land)
		const char* Grounds[] = { "water", "earth", "woods", "water", "town", "town", "town" };
		int Struck = 0;
		for (int What = 0; What < 7; ++What) Struck += std::string(AirLand::BurstsOn(What)) == Grounds[What] ? 1 : 0;
		Check(Struck == 7 && std::string(AirLand::BurstsOn(-1)) == "earth", "a bomb's burst by the ground it strikes: sea and river water, fields earth, woods, and a town's streets");
		Check(Count(Battle, "const FString Struck = E.What == \"water\" ? FString(TEXT(\"water\")) : BombGround(E.At.X, E.At.Y);") == 1
			&& Count(Battle, "return UTF8_TO_TCHAR(AirLand::BurstsOn(LandMade->Painter->What(X, Y)));") == 1 && Count(Battle, "if (Struck != TEXT(\"water\"))") == 1,
			"every bomb on land asks the painted country what it strikes, and leaves no crater in a river");
		Check(Count(HomeCode, "if (!S.bHomeField || ") == 1 && Count(HomeCode, "!State->bHomeField || ") == 1, "off, nothing is painted and no gap opened");
	}
	Check(Scrambles >= 3 && Nations >= 9, "at least three recordings with a scramble, and seven nations (" + std::to_string(Scrambles) + ", " + std::to_string(Nations) + ")");
	std::printf("%d recordings with a scramble; %d checks, %d failed\n", Scrambles, Passed + Failed, Failed);
	return Failed ? 1 : 0;
}
