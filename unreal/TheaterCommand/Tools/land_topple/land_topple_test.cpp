// The knock-down's cloud test (release 2; Brian, 22 December: "when a tank or vechicle goes through a hedge row or tree
// knock it down"): Battle/LandTopple, the game's own code, driven by a recorded battle's vehicles over the field as a
// battle played by hand lays it, knowing none of their ways: every hedge whole. Checks that whatever a moving vehicle
// drives through is down, that nothing she does not touch is, that a tree starts upright, moves without a jump, comes
// to rest on the ground clear of her way and stays; that the same battle gives the same falls, at any frame rate; and
// counts what the scene must carry. Paints the same place before, during and after.
#include "Battle/Fates.h"
#include "Battle/LandCrater.h"
#include "Battle/LandFeed.h"
#include "Battle/LandField.h"
#include "Battle/LandKit.h"
#include "Battle/LandScape.h"
#include "Battle/LandSight.h"
#include "Battle/LandTopple.h"
#include "land_topple_picture.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>

namespace
{
	using LandField::Base;
	using LandKit::V3;

	int Faults = 0;
	void Fault(const std::string& What)
	{
		++Faults;
		if (Faults < 40)
		{
			std::printf("FAULT: %s\n", What.c_str());
		}
	}

	bool ReadText(const std::filesystem::path& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In)
		{
			return false;
		}
		std::ostringstream All;
		All << In.rdbuf();
		Out = All.str();
		return true;
	}

	double Since(std::chrono::steady_clock::time_point T0) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T0).count(); }

	const char* WayWord(LandTopple::How H)
	{
		switch (H)
		{
		case LandTopple::How::Tree: return "tree";
		case LandTopple::How::Pole: return "pole";
		case LandTopple::How::Bush: return "bush";
		case LandTopple::How::Fence: return "fence";
		default: return "stays";
		}
	}

	/** The kit's files a field asks for, as the scene reads them. */
	void ReadKits(const std::filesystem::path& Content, LandField::Field& Words)
	{
		if (Words.Steppe.bOn)
		{
			for (const char* Kit : { "Khata", "BurntChimney", "TelegraphPole", "WattleFence", "WellSweep", "Haystack", "Birch" })
			{
				std::string Text;
				if (ReadText(Content / "Models/East" / (std::string(Kit) + ".json"), Text))
				{
					Words.Steppe.Kit[Kit] = Text;
				}
			}
			return;
		}
		std::string Folder;
		std::vector<std::string> Names;
		for (int Part = 0; LandScape::KitWanted(Words, Folder, Names, Part); ++Part)
		{
			for (const std::string& Kit : Names)
			{
				std::string Text;
				if (ReadText(Content / "Models" / Folder / (Kit + ".json"), Text))
				{
					Words.Kit[Kit] = Text;
				}
			}
		}
	}

	/** What each base of a field is taken for. */
	void Tell(const LandField::Ground& G)
	{
		std::string Line;
		for (int B = 0; B <= static_cast<int>(Base::Haycock); ++B)
		{
			const Base Kind = static_cast<Base>(B);
			const size_t N = G.Instances(Kind).size();
			if (N == 0)
			{
				continue;
			}
			const LandField::BaseMesh& M = G.BaseOf(Kind);
			const LandTopple::Make K = LandTopple::MakeOf(Kind, M);
			char Text[200];
			std::snprintf(Text, sizeof(Text), "  %-22s %5zu  %-5s high %.1f round %.1f trunk %.2f crown %.1f/%.1f along %.1f..%.1f\n", M.Name.c_str(), N, WayWord(K.Goes), K.High, K.Round, K.Trunk,
				K.CrownAt, K.CrownRound, K.Along0, K.Along1);
			Line += Text;
		}
		std::printf("%s", Line.c_str());
	}

	/** One battle fought over a field, with the holes the torn banks leave. */
	struct Run
	{
		LandTopple::Field Down;
		LandCrater::Field Holes;
		LandCrater::Dug Dug;
		int MostAFrame = 0, MostKinds = 0, Frames = 0, Thuds = 0;
		double Spent = 0.0, WorstMs = 0.0;
		/** Vehicles' places where they moved with a standing thing under them. */
		int Under = 0, Through = 0;
	};

	struct Track
	{
		double Fore = 3.0, Aft = 3.0, Half = 1.4;
		bool bLight = false;
		double Push = 1e9;
		std::vector<LandTopple::Hull> At; // (by step)
		std::vector<uint8_t> On;
	};

	void Begin(Run& R, const LandField::Ground& G, double Life)
	{
		const LandField::Ground* Gp = &G;
		R.Holes.Begin([Gp](double X, double Y) { return Gp->HeightAt(X, Y); }, 77, [Gp](double X, double Y) { return Gp->ColourAt(X, Y); });
		R.Holes.Lit = [Gp](double X, double Y, double& Nx, double& Ny, double& Nz) { Gp->DrawnUp(X, Y, Nx, Ny, Nz); };
		R.Holes.Drawn = [Gp](double X, double Y) { return Gp->DrawnZ(X, Y); };
		R.Holes.SetEarth(G.EarthWord());
		R.Dug.Begin(&G.Tiles());
		R.Down.Begin(G, Life);
	}

	LandTopple::Scene SceneOf(Run& R, const LandField::Ground& G)
	{
		const LandField::Ground* Gp = &G;
		LandCrater::Field* Hp = &R.Holes;
		LandTopple::Scene S;
		S.Under = [Gp, Hp](double X, double Y)
		{
			double Z = Gp->HeightAt(X, Y), Top = 0.0;
			return Hp->TopAt(X, Y, Top) && (Top > Z || Hp->InCut(X, Y)) ? Top : Z;
		};
		S.Torn = [Hp](double X, double Y)
		{
			double Z = 0.0;
			return Hp->BreachFloor(X, Y, Z);
		};
		S.Tear = [Gp, Hp](const LandTopple::Gap& A)
		{
			LandCrater::Breach B;
			B.X = A.X;
			B.Y = A.Y;
			B.Yaw = A.Yaw;
			B.Half = A.Half;
			B.Foot = A.Foot;
			B.Through = A.Through;
			B.bOver = true;
			return Hp->AddBreach(B, [Gp](double X, double Y) { return Gp->BankRise(X, Y); }, "earth");
		};
		return S;
	}

	/** Fights the tracks up to step Last, every Every'th step a frame. */
	void Fight(Run& R, const LandField::Ground& G, const std::vector<Track>& All, double Dt, int Last, int Every)
	{
		const LandTopple::Scene S = SceneOf(R, G);
		std::vector<LandTopple::Hull> Now;
		std::vector<LandTopple::Thud> Thuds;
		for (int K = 0; K <= Last; K += Every)
		{
			Now.clear();
			for (const Track& T : All)
			{
				if (T.On[static_cast<size_t>(K)])
				{
					Now.push_back(T.At[static_cast<size_t>(K)]);
				}
			}
			const size_t Was = R.Down.Falls().size();
			const auto T0 = std::chrono::steady_clock::now();
			R.Down.Step(K * Dt, Now, S);
			const double Ms = Since(T0);
			R.Spent += Ms;
			R.WorstMs = std::max(R.WorstMs, Ms);
			++R.Frames;
			const int New = static_cast<int>(R.Down.Falls().size() - Was);
			R.MostAFrame = std::max(R.MostAFrame, New);
			std::set<int> Kinds;
			for (size_t F = Was; F < R.Down.Falls().size(); ++F)
			{
				Kinds.insert(static_cast<int>(R.Down.Falls()[F].Kind));
			}
			R.MostKinds = std::max(R.MostKinds, static_cast<int>(Kinds.size()));
			Thuds.clear();
			R.Down.TakeThuds(K * Dt, Thuds);
			R.Thuds += static_cast<int>(Thuds.size());
		}
		for (const std::vector<double>& Cut : R.Holes.TakeCuts())
		{
			R.Dug.Cut(Cut);
		}
	}

	using DownSet = std::set<std::pair<int, uint32_t>>;
	DownSet SetOf(const Run& R)
	{
		DownSet Out;
		for (const LandTopple::Fall& F : R.Down.Falls())
		{
			if (!Out.insert({ static_cast<int>(F.Kind), F.Index }).second)
			{
				Fault("a thing knocked down twice");
			}
		}
		return Out;
	}

	/** A mesh as it lies by a pose. */
	LandField::Mesh Posed(const LandField::Mesh& M, const LandTopple::Pose& P, LandField::Rgb8 Tint)
	{
		LandField::Mesh Out = M;
		for (size_t K = 0; K + 2 < M.Positions.size(); K += 3)
		{
			double At[3], Way[3];
			P.Point(&M.Positions[K], At);
			P.Way(&M.Normals[K], Way);
			for (size_t A = 0; A < 3; ++A)
			{
				Out.Positions[K + A] = static_cast<float>(At[A]);
				Out.Normals[K + A] = static_cast<float>(Way[A]);
			}
		}
		const auto One = [](uint8_t C, uint8_t By) { return static_cast<uint8_t>(std::min(255, C * By / 128)); };
		for (LandField::Rgb8& C : Out.Colours)
		{
			C = { One(C.R, Tint.R), One(C.G, Tint.G), One(C.B, Tint.B) };
		}
		return Out;
	}

	/** The fallen things near a place, as they are at battle time T. */
	void AddFallen(const Run& R, const LandField::Ground& G, double T, double X, double Y, double Reach, const LandField::Mesh& Plate, LandTopplePicture::Laid& Out)
	{
		for (const LandTopple::Fall& F : R.Down.Falls())
		{
			if (std::hypot(F.X - X, F.Y - Y) > Reach)
			{
				continue;
			}
			const LandField::BaseMesh& M = G.BaseOf(F.Kind);
			const LandField::Rgb8 Tint = G.Instances(F.Kind)[F.Index].Tint;
			const LandTopple::Pose P = LandTopple::PoseAt(F, T, R.Down.Life());
			const bool bLeafy = F.Goes == LandTopple::How::Bush || F.Goes == LandTopple::How::Tree;
			Out.Pieces.push_back({ Posed(M.Near, P, Tint), M.Paint == 2 ? 2 : bLeafy ? 1 : 0, false });
			const LandField::Mesh& Leaves = LandTopplePicture::Cards() && !M.Cards.Empty() ? M.Cards : M.Sprigs;
			if (!Leaves.Empty())
			{
				Out.Pieces.push_back({ Posed(Leaves, P, Tint), 1, &Leaves == &M.Cards });
			}
			if (F.Plate > 0.0 && P.Tilt > 0.02)
			{
				Out.Pieces.push_back({ Posed(Plate, LandTopple::PlateAt(F, T, R.Down.Life()), { 128, 128, 128 }), 0, false });
			}
		}
	}

	void AddVehicle(const LandKit::Vehicle& V, LandTopplePicture::Laid& Out)
	{
		const LandKit::Model& M = V.Look();
		for (size_t B = 0; B < M.Bodies.size(); ++B)
		{
			const LandKit::Mesh& Me = M.Bodies[B].Near;
			const LandKit::Place& Pl = V.Bodies()[B];
			LandTopplePicture::Piece P;
			for (size_t I = 0; I < Me.Count(); ++I)
			{
				const V3 At = Pl.Point(V3(Me.Points[I * 3], Me.Points[I * 3 + 1], Me.Points[I * 3 + 2])), Nm = Pl.Way(V3(Me.Normals[I * 3], Me.Normals[I * 3 + 1], Me.Normals[I * 3 + 2]));
				P.Mesh.Positions.insert(P.Mesh.Positions.end(), { static_cast<float>(At.X), static_cast<float>(At.Y), static_cast<float>(At.Z) });
				P.Mesh.Normals.insert(P.Mesh.Normals.end(), { static_cast<float>(Nm.X), static_cast<float>(Nm.Y), static_cast<float>(Nm.Z) });
				// (this painter's light is set for the fields; the game's own lamps keep her paint as dark as this)
				const auto Dark = [&Me, I](size_t C) { return static_cast<uint8_t>(Me.Colours[I * 4 + C] * 7 / 10); };
				P.Mesh.Colours.push_back({ Dark(0), Dark(1), Dark(2) });
			}
			for (size_t T = 0; T + 2 < Me.Triangles.size(); T += 3)
			{
				// (both faces: the kit's winding is its own)
				const uint32_t A = Me.Triangles[T], C = Me.Triangles[T + 1], D = Me.Triangles[T + 2];
				P.Mesh.Triangles.insert(P.Mesh.Triangles.end(), { A, C, D, A, D, C });
			}
			Out.Pieces.push_back(std::move(P));
		}
	}

	/** Every fall's own checks: upright at its start, no jump, at rest on the ground, clear of the way it was struck on. */
	void CheckFalls(const Run& R, const LandField::Ground& G, const LandTopple::Scene& S)
	{
		const double Life = R.Down.Life();
		double WorstStep = 0.0, Sunk = 0.0, Hung = 0.0, LongDown = 0.0, ShortDown = 1e9, LeastRest = 10.0;
		int Trees = 0, SunkN = 0, HungN = 0;
		for (const LandTopple::Fall& F : R.Down.Falls())
		{
			const LandField::Placed& P = G.Instances(F.Kind)[F.Index];
			const LandField::BaseMesh& M = G.BaseOf(F.Kind);
			const LandTopple::Pose At0 = LandTopple::PoseAt(F, F.T0 - 1.0, Life), Same = LandTopple::PoseAt(F, F.T0, Life);
			if (At0.X != P.X || At0.Y != P.Y || At0.Z != P.Z || At0.Tilt != 0.0 || At0.ScaleZ != P.ScaleZ || Same.Tilt != 0.0 || Same.X != P.X)
			{
				Fault(M.Name + ": not standing as it was laid before it is struck");
			}
			// (its top's way, a sixtieth of a life second at a time)
			const float Top[3] = { 0.0f, 0.0f, M.Height };
			double Was[3];
			At0.Point(Top, Was);
			for (double T = 0.0; T < F.Still + 1.0; T += 1.0 / 60.0)
			{
				double Now[3];
				LandTopple::PoseAt(F, F.T0 + T / Life, Life).Point(Top, Now);
				const double Step = std::sqrt((Now[0] - Was[0]) * (Now[0] - Was[0]) + (Now[1] - Was[1]) * (Now[1] - Was[1]) + (Now[2] - Was[2]) * (Now[2] - Was[2]));
				WorstStep = std::max(WorstStep, Step / std::max(3.0, F.High));
				if (!std::isfinite(Step))
				{
					Fault(M.Name + ": a pose that is not a number");
					break;
				}
				std::copy(Now, Now + 3, Was);
			}
			const double End = F.T0 + (F.Still + 0.5) / Life;
			if (!LandTopple::StillAt(F, End, Life))
			{
				Fault(M.Name + ": not still after its time");
			}
			const LandTopple::Pose Lies = LandTopple::PoseAt(F, End, Life), Later = LandTopple::PoseAt(F, End + 500.0, Life);
			if (Lies.X != Later.X || Lies.Z != Later.Z || Lies.Tilt != Later.Tilt)
			{
				Fault(M.Name + ": moves after it lies still");
			}
			if (F.Goes != LandTopple::How::Tree)
			{
				continue;
			}
			++Trees;
			LongDown = std::max(LongDown, F.Down);
			ShortDown = std::min(ShortDown, F.Down);
			LeastRest = std::min(LeastRest, F.Rest);
			// (its trunk's middle and its crown's middle over the ground there)
			const float Mid[3] = { 0.0f, 0.0f, static_cast<float>(F.CrownAt / P.ScaleZ) };
			double C[3];
			Lies.Point(Mid, C);
			const double Over = C[2] - S.Under(C[0], C[1]);
			Sunk = std::min(Sunk, Over);
			Hung = std::max(Hung, Over - 0.32 * F.CrownRound);
			SunkN += Over < 0.0 ? 1 : 0;
			HungN += Over > 0.32 * F.CrownRound + 1.0 ? 1 : 0;
		}
		std::printf("  falls: a top moves at most %.2f of its height in a sixtieth of a second; %d trees, down in %.1f to %.1f s, over by at least %.0f degrees; %d with the crown's middle under the ground (worst %.1f m), %d hung over 1 m up (worst %.1f m)\n",
			WorstStep, Trees, Trees ? ShortDown : 0.0, LongDown, LeastRest * 57.2958, SunkN, Sunk, HungN, Hung);
		if (WorstStep > 0.12)
		{
			Fault("a thing jumps as it falls");
		}
		if (Trees && (SunkN > 0 || HungN * 20 > Trees))
		{
			Fault("fallen trees not lying on the ground");
		}
	}

	/** A tank driven at a dozen of the field's poles, each from another side: each goes down, and none of its wires ends
	 * up in the air. */
	void CheckPoles(const LandField::Ground& G, double Wide, double Deep, double Life)
	{
		int Driven = 0, Down = 0;
		double High = 0.0;
		for (int B = 0; B <= static_cast<int>(Base::Haycock); ++B)
		{
			const Base Kind = static_cast<Base>(B);
			const LandField::BaseMesh& M = G.BaseOf(Kind);
			const std::vector<LandField::Placed>& Them = G.Instances(Kind);
			if (Them.empty() || LandTopple::MakeOf(Kind, M).Goes != LandTopple::How::Pole)
			{
				continue;
			}
			for (size_t N = 0; N < 12; ++N)
			{
				const size_t K = N * Them.size() / 12;
				const LandField::Placed& P = Them[K];
				Run R;
				Begin(R, G, Life);
				const LandTopple::Scene S = SceneOf(R, G);
				const double Head = 0.55 * static_cast<double>(N), Sn = std::sin(Head), Cs = std::cos(Head);
				for (int Q = 0; Q <= 60; ++Q)
				{
					LandTopple::Hull H;
					H.Id = 1;
					H.Heading = Head;
					H.X = P.X + Sn * (0.25 * Q - 9.0);
					H.Y = P.Y + Cs * (0.25 * Q - 9.0);
					R.Down.Step(Q / 30.0, { H }, S);
				}
				++Driven;
				for (const LandTopple::Fall& F : R.Down.Falls())
				{
					if (F.Kind != Kind || F.Index != K)
					{
						continue;
					}
					++Down;
					const LandTopple::Pose Lies = LandTopple::PoseAt(F, 1000.0, Life);
					for (size_t I = 0; I + 2 < M.Near.Positions.size(); I += 3)
					{
						double At[3];
						Lies.Point(&M.Near.Positions[I], At);
						if (At[0] > 0.0 && At[1] > 0.0 && At[0] < Wide && At[1] < Deep)
						{
							High = std::max(High, At[2] - S.Under(At[0], At[1]));
						}
					}
				}
			}
		}
		if (Driven > 0)
		{
			std::printf("  poles driven at: %d, down %d, no part of one left more than %.1f m up\n", Driven, Down, High);
			if (Down < Driven || High > 6.0)
			{
				Fault("a pole driven at stands, or its wires hang in the air");
			}
		}
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::printf("usage: land_topple_test <Content> <out dir> <recording.json ...>\n");
		return 2;
	}
	const std::filesystem::path Content = Argv[1];
	const std::string OutDir = Argv[2];
	Fates::Table Table;
	std::string Text, Error;
	if (!ReadText(Content / "Data/Battle/fates.json", Text) || !Table.Load(Text, Error))
	{
		std::printf("FAIL: fates.json not read (%s)\n", Error.c_str());
		return 1;
	}
	const LandKit::Battle::ReadFn ReadModel = [&Content](const std::string& Name, std::string& Out) { return ReadText(Content / "Models/Battle" / Name, Out); };
	LandField::Mesh Plate;
	LandTopple::PlateMesh(Plate, { 104, 82, 60 });
	std::printf("the root plate: %zu points, %zu triangles\n", Plate.Points(), Plate.Tris());
	for (size_t T = 0; T + 2 < Plate.Triangles.size(); T += 3)
	{
		// (each triangle faces the way its points' normals do)
		double P[3][3], N[3] = { 0, 0, 0 };
		for (size_t K = 0; K < 3; ++K)
		{
			for (size_t A = 0; A < 3; ++A)
			{
				P[K][A] = Plate.Positions[Plate.Triangles[T + K] * 3 + A];
				N[A] += Plate.Normals[Plate.Triangles[T + K] * 3 + A];
			}
		}
		const double U[3] = { P[1][0] - P[0][0], P[1][1] - P[0][1], P[1][2] - P[0][2] }, V[3] = { P[2][0] - P[0][0], P[2][1] - P[0][1], P[2][2] - P[0][2] };
		if ((U[1] * V[2] - U[2] * V[1]) * N[0] + (U[2] * V[0] - U[0] * V[2]) * N[1] + (U[0] * V[1] - U[1] * V[0]) * N[2] < 0.0)
		{
			Fault("the root plate: a triangle faces in");
		}
	}

	for (int A = 3; A < Argc; ++A)
	{
		const std::filesystem::path Path = Argv[A];
		const std::string Name = Path.stem().string();
		LandFeed::Recording Rec;
		if (!ReadText(Path, Text) || !LandFeed::ReadRecording(Text, Rec, Error))
		{
			Fault(Name + ": not read: " + Error);
			continue;
		}
		// The field as a battle played by hand lays it: none of the vehicles' or the men's ways known.
		LandFeed::Recording Blind = Rec;
		Blind.Tracks.clear();
		Blind.Cuts.clear();
		LandField::Field Words = LandSight::FieldOf(Blind);
		// (LAND_TOPPLE_LOOK="jungle 5 145 6": the same battle on another country's ground, its place and month)
		if (const char* Asked = std::getenv("LAND_TOPPLE_LOOK"))
		{
			std::istringstream In(Asked);
			In >> Words.Look >> Words.Lat >> Words.Lon >> Words.Month;
			Words.Trial = "climate,city,builtcells,rivers,rice,america,plain";
		}
		// (LAND_TOPPLE_BIG=1: the look "bigtrees": young trees in the woods, and the trees too thick for a vehicle stand. A
		// recording's vehicles know no trees and drive at them blind, so this is its hardest case: whatever one is well into
		// still goes over)
		const bool bBig = std::getenv("LAND_TOPPLE_BIG") != nullptr;
		if (bBig)
		{
			Words.Trial += std::string(Words.Trial.empty() ? "" : ",") + "knockdown,bigtrees,leaftrees";
		}
		ReadKits(Content, Words);
		const LandField::Ground G(Words);
		std::printf("\n== %s: %s, %s\n", Name.c_str(), Rec.Title.c_str(), G.LookWord());
		Tell(G);
		// (LAND_TOPPLE_TRUNKS=<folder>: the field's trunks as the game hands them to the rules, <recording>.trunks.json there;
		// Tools/land_record takes them (LAND_RECORD_TRUNKS), so a battle can be recorded with its vehicles going round them)
		if (const char* Folder = std::getenv("LAND_TOPPLE_TRUNKS"))
		{
			std::vector<LandTopple::Trunk> Trunks;
			LandTopple::TrunksOf(G, Rec.Ground.W, Rec.Ground.H, 20.0, Trunks);
			std::ofstream To(std::filesystem::path(Folder) / (Name + ".trunks.json"));
			To << '[';
			char Line[96];
			for (size_t K = 0; K < Trunks.size(); ++K)
			{
				std::snprintf(Line, sizeof(Line), "%s%.2f,%.2f,%.2f,%.3f", K ? "," : "", Trunks[K].X, Trunks[K].Y, Trunks[K].Foot, Trunks[K].Chest);
				To << Line;
			}
			To << "]\n";
		}

		const double Life = 2.0, Dt = 1.0 / 60.0; // (a frame of the game at 30 a second)
		const LandField::Ground* Gp = &G;
		Run Main;
		Begin(Main, G, Life);
		LandCrater::Field* HolesPtr = &Main.Holes;
		const LandKit::GroundFn GroundAt = [Gp, HolesPtr](double X, double Y, double& OutZ, V3& OutNormal)
		{
			const LandField::Surface Here = Gp->At(X, Y);
			OutZ = Here.Z;
			OutNormal = V3(Here.NX, Here.NY, Here.NZ);
			double Floor = 0.0;
			if (HolesPtr->BreachFloor(X, Y, Floor))
			{
				OutZ = Floor;
				OutNormal = V3(0.0, 0.0, 1.0);
			}
		};
		LandKit::Battle Armour;
		Armour.Life = Life;
		if (!Armour.Load(Text, ReadModel, GroundAt, &Table, Rec.Seed ? Rec.Seed : 1, Error))
		{
			Fault(Name + ": the armour not loaded: " + Error);
			continue;
		}
		const int Steps = static_cast<int>(Armour.End / Dt);
		std::vector<Track> All(Armour.Vehicles().size());
		std::map<std::string, int> Kinds;
		for (size_t K = 0; K < All.size(); ++K)
		{
			const LandKit::Vehicle& V = Armour.Vehicles()[K];
			Track& T = All[K];
			T.Fore = V.Look().HullHi.X;
			T.Aft = -V.Look().HullLo.X;
			T.Half = 0.5 * (V.Look().HullHi.Y - V.Look().HullLo.Y);
			T.bLight = V.Look().Kind == "gun";
			if (bBig)
			{
				bool bTracks = false;
				for (const auto& B : V.Look().Bodies)
				{
					bTracks = bTracks || B.bTrack;
				}
				T.Push = LandTopple::PushesOver(bTracks, T.Fore + T.Aft, 2.0 * T.Half);
			}
			T.At.resize(static_cast<size_t>(Steps) + 1);
			T.On.resize(static_cast<size_t>(Steps) + 1);
			++Kinds[V.Words().Role];
		}
		for (int K = 0; K <= Steps; ++K)
		{
			Armour.Update(K * Dt);
			for (size_t I = 0; I < All.size(); ++I)
			{
				const LandKit::Vehicle& V = Armour.Vehicles()[I];
				LandTopple::Hull& H = All[I].At[static_cast<size_t>(K)];
				H.Id = static_cast<int>(I);
				H.X = V.Root.At.X;
				H.Y = V.Root.At.Y;
				H.Heading = V.Heading;
				H.Speed = V.Speed;
				H.Fore = All[I].Fore;
				H.Aft = All[I].Aft;
				H.Half = All[I].Half;
				H.bLight = All[I].bLight;
				H.Push = All[I].Push;
				All[I].On[static_cast<size_t>(K)] = V.Fade > 0.0 && !V.bDead ? 1 : 0;
			}
		}
		std::printf("  %zu vehicles (", All.size());
		for (const auto& K : Kinds)
		{
			std::printf(" %d %s", K.second, K.first.c_str());
		}
		std::printf(" ), %.0f battle seconds\n", Armour.End);

		Fight(Main, G, All, Dt, Steps, 1);
		int Of[5] = { 0, 0, 0, 0, 0 }, Leaning = 0;
		for (const LandTopple::Fall& F : Main.Down.Falls())
		{
			++Of[static_cast<int>(F.Goes)];
			Leaning += F.bLeans ? 1 : 0;
		}
		std::printf("  knocked down: %d trees, %d poles, %d bushes (%d of them left leaning), %d fences and gates; %zu banks torn; of %zu things\n", Of[1], Of[2], Of[3], Leaning, Of[4],
			Main.Down.Gaps().size(), Main.Down.Things());
		if (bBig)
		{
			// (how thick the felled trees were: those a vehicle could push over, and those she was well into or whose earth went)
			int Thin = 0, Thick = 0;
			for (const LandTopple::Fall& F : Main.Down.Falls())
			{
				if (F.Goes == LandTopple::How::Tree)
				{
					const double Chest = LandTopple::MakeOf(F.Kind, G.BaseOf(F.Kind)).ChestOf(F.Scale, F.ScaleZ);
					++(Chest <= All[static_cast<size_t>(F.By)].Push ? Thin : Thick);
				}
			}
			std::printf("  of the trees: %d thin enough for the vehicle that struck them, %d thicker (driven well into, or their earth torn away)\n", Thin, Thick);
		}
		std::printf("  the most in one frame: %d, of %d kinds; the sweep %.4f ms a frame, the worst %.2f ms; %d told down\n", Main.MostAFrame, Main.MostKinds, Main.Spent / Main.Frames, Main.WorstMs, Main.Thuds);
		// (what the scene draws them with: a mesh of copies for each kind, a third of its shades, in each 160 m square)
		std::set<std::pair<int, std::pair<int, int>>> Squares;
		std::set<int> Meshes;
		size_t Tris = 0;
		for (const LandTopple::Fall& F : Main.Down.Falls())
		{
			Squares.insert({ static_cast<int>(F.Kind), { static_cast<int>(F.X / 160.0), static_cast<int>(F.Y / 160.0) } });
			Meshes.insert(static_cast<int>(F.Kind));
			Tris += G.BaseOf(F.Kind).Near.Tris() + G.BaseOf(F.Kind).Cards.Tris();
		}
		std::printf("  drawn by: %zu kinds over %zu kinds' squares of 160 m; all of them near, %zu triangles\n", Meshes.size(), Squares.size(), Tris);
		const LandTopple::Scene S = SceneOf(Main, G);
		CheckFalls(Main, G, S);
		CheckPoles(G, Words.Width(), Words.Depth(), Life);
		const DownSet Set = SetOf(Main);

		// What a moving vehicle has under her once the battle is fought: nothing standing. And what no vehicle came near:
		// all standing.
		{
			std::map<std::pair<int, int>, std::vector<std::pair<const Track*, int>>> Seen; // (4 m squares of where hulls were)
			for (const Track& T : All)
			{
				double Lx = 1e9, Ly = 1e9;
				for (int K = 0; K <= Steps; ++K)
				{
					const LandTopple::Hull& H = T.At[static_cast<size_t>(K)];
					if (!T.On[static_cast<size_t>(K)] || std::fabs(H.Speed) < 0.2 || std::hypot(H.X - Lx, H.Y - Ly) < 0.3)
					{
						continue;
					}
					Lx = H.X;
					Ly = H.Y;
					Seen[{ static_cast<int>(std::floor(H.X / 8.0)), static_cast<int>(std::floor(H.Y / 8.0)) }].push_back({ &T, K });
				}
			}
			int Standing = 0, Wrong = 0, Trunks = 0;
			std::map<std::string, int> Who;
			for (int B = 0; B <= static_cast<int>(Base::Haycock); ++B)
			{
				const Base Kind = static_cast<Base>(B);
				const LandTopple::Make M = LandTopple::MakeOf(Kind, G.BaseOf(Kind));
				if (M.Goes == LandTopple::How::Stays)
				{
					continue;
				}
				const std::vector<LandField::Placed>& Them = G.Instances(Kind);
				for (size_t K = 0; K < Them.size(); ++K)
				{
					const LandField::Placed& P = Them[K];
					const bool bDown = Set.count({ B, static_cast<uint32_t>(K) }) > 0;
					double Nearest = 1e9;
					bool bMet = false;
					const int Ci = static_cast<int>(std::floor(P.X / 8.0)), Cj = static_cast<int>(std::floor(P.Y / 8.0));
					for (int J = Cj - 2; J <= Cj + 2; ++J)
					{
						for (int I = Ci - 2; I <= Ci + 2; ++I)
						{
							const auto Found = Seen.find({ I, J });
							if (Found == Seen.end())
							{
								continue;
							}
							for (const auto& One : Found->second)
							{
								const LandTopple::Hull& H = One.first->At[static_cast<size_t>(One.second)];
								const double Dx = P.X - H.X, Dy = P.Y - H.Y, Sn = std::sin(H.Heading), Cs = std::cos(H.Heading);
								const double Along = Dx * Sn + Dy * Cs, Aside = std::fabs(Dx * Cs - Dy * Sn);
								Nearest = std::min(Nearest, std::hypot(Dx, Dy));
								// (its foot well inside her outline: not one she stood in when she set off, or left behind her tail)
								if (Aside < H.Half - 0.15 && std::fabs(Along) < 0.6 * std::min(H.Fore, H.Aft) && !(One.first->bLight && (M.Goes == LandTopple::How::Tree || M.Goes == LandTopple::How::Pole)))
								{
									bMet = true;
								}
							}
						}
					}
					if (bMet && !bDown)
					{
						if (M.Goes == LandTopple::How::Tree)
						{
							std::printf("    %s still stands at %.1f %.1f, trunk %.2f m, its foot %.1f m from the nearest place\n", G.BaseOf(Kind).Name.c_str(), P.X, P.Y, M.Trunk * P.Scale, Nearest);
						}
						++Standing;
						++Who[G.BaseOf(Kind).Name];
						Trunks += M.Goes == LandTopple::How::Tree ? 1 : 0;
					}
					if (bDown && Nearest > 11.0)
					{
						std::printf("    %s down at %.1f %.1f, %.1f m from the nearest place\n", G.BaseOf(Kind).Name.c_str(), P.X, P.Y, Nearest);
						++Wrong;
					}
				}
			}
			// (what still stands where its earth is gone)
			int Floating = 0;
			double WorstUp = 0.0;
			for (int B = 0; B <= static_cast<int>(Base::Haycock); ++B)
			{
				const std::vector<LandField::Placed>& Them = G.Instances(static_cast<Base>(B));
				for (size_t K = 0; K < Them.size(); ++K)
				{
					double Floor = 0.0;
					if (!Set.count({ B, static_cast<uint32_t>(K) }) && Main.Holes.BreachFloor(Them[K].X, Them[K].Y, Floor) && Them[K].Z - Floor > 0.35)
					{
						++Floating;
						if (Them[K].Z - Floor > WorstUp)
						{
							WorstUp = Them[K].Z - Floor;
							std::printf("    %s hangs %.1f m over a gap at %.1f %.1f\n", G.BaseOf(static_cast<Base>(B)).Name.c_str(), WorstUp, Them[K].X, Them[K].Y);
						}
					}
				}
			}
			std::printf("  standing over earth that is gone: %d\n", Floating);
			if (Floating > 0)
			{
				Fault(Name + ": things left standing in the air over a gap");
			}
			std::printf("  under a moving hull and still standing: %d (%d trees)", Standing, Trunks);
			for (const auto& W : Who)
			{
				std::printf(", %d %s", W.second, W.first.c_str());
			}
			std::printf("; down with no vehicle near: %d\n", Wrong);
			if (Trunks > 0 || Standing * 50 > static_cast<int>(Set.size()) + 50)
			{
				Fault(Name + ": things left standing where a vehicle drove");
			}
			if (Wrong > 0)
			{
				Fault(Name + ": things down where no vehicle came");
			}
		}
		// The banks a vehicle crossed: how high her middle still climbs over them.
		{
			int Climbs = 0, Crossed = 0;
			for (const Track& T : All)
			{
				bool bWas = false;
				for (int K = 1; K <= Steps; ++K)
				{
					const LandTopple::Hull& H = T.At[static_cast<size_t>(K)];
					if (!T.On[static_cast<size_t>(K)] || std::fabs(H.Speed) < 0.2 || T.bLight)
					{
						continue;
					}
					const bool bUp = G.BankRise(H.X, H.Y) > 0.6;
					if (bUp && !bWas)
					{
						LandField::BankPlace By;
						if (G.NearestBank(H.X, H.Y, 3.0, By) && std::fabs(-std::sin(By.Yaw) * std::sin(H.Heading) + std::cos(By.Yaw) * std::cos(H.Heading)) > 0.4)
						{
							double Z = 0.0;
							++Crossed;
							Climbs += Main.Holes.BreachFloor(H.X, H.Y, Z) ? 0 : 1;
						}
					}
					bWas = bUp;
				}
			}
			std::printf("  banks crossed: %d times, %d of them over a bank still whole\n", Crossed, Climbs);
			if (Climbs * 20 > Crossed + 20)
			{
				Fault(Name + ": banks still whole where a vehicle drove through them");
			}
		}
		// The same again, and at a third of the frame rate.
		{
			Run Again, Slow;
			Begin(Again, G, Life);
			Fight(Again, G, All, Dt, Steps, 1);
			if (SetOf(Again) != Set || Again.Down.Gaps().size() != Main.Down.Gaps().size())
			{
				Fault(Name + ": the same battle knocked down other things");
			}
			Begin(Slow, G, Life);
			Fight(Slow, G, All, Dt, Steps, 3);
			const DownSet Few = SetOf(Slow);
			size_t Both = 0;
			for (const auto& One : Few)
			{
				Both += Set.count(One);
			}
			const double Share = static_cast<double>(Both) / std::max(1.0, static_cast<double>(std::max(Set.size(), Few.size())));
			std::printf("  the same twice; at a third of the frame rate %.1f in a hundred the same (%zu against %zu)\n", 100.0 * Share, Few.size(), Set.size());
			if (Share < 0.95)
			{
				Fault(Name + ": what goes down hangs on the frame rate");
			}
		}
		// The first few places where a tree fell, for the eye.
		int Shown = 0;
		for (size_t K = 0; K < Main.Down.Falls().size() && Shown < 12; ++K)
		{
			const LandTopple::Fall& F = Main.Down.Falls()[K];
			if (F.Goes == LandTopple::How::Tree)
			{
				++Shown;
				std::printf("    tree at %.0f, %.0f, %.1f s: %s %.0f m high, pushed %.1f s, down at %.1f s, over %.0f degrees, by vehicle %d at %.1f m/s\n", F.X, F.Y, F.T0, G.BaseOf(F.Kind).Name.c_str(), F.High, F.Push,
					F.Down, F.Rest * 57.2958, F.By, F.Pace);
			}
		}
		// (the gaps with the most trees and shrubs down round them)
		{
			std::vector<std::pair<int, size_t>> Best;
			for (size_t K = 0; K < Main.Down.Gaps().size(); ++K)
			{
				const LandTopple::Gap& B = Main.Down.Gaps()[K];
				int Worth = 0;
				for (const LandTopple::Fall& F : Main.Down.Falls())
				{
					if (F.By == B.Id && std::hypot(F.X - B.X, F.Y - B.Y) < 7.0)
					{
						Worth += F.Goes == LandTopple::How::Tree && F.High > 8.0 ? 8 : 1;
					}
				}
				Best.push_back({ -Worth, K });
			}
			std::sort(Best.begin(), Best.end());
			for (size_t K = 0; K < std::min<size_t>(8, Best.size()); ++K)
			{
				const LandTopple::Gap& B = Main.Down.Gaps()[Best[K].second];
				std::printf("    gap at %.0f %.0f, battle %.1f s, %.1f m wide, %s driving %.0f degrees from east (worth %d)\n", B.X, B.Y, B.T, 2.0 * B.Half, Armour.Vehicles()[static_cast<size_t>(B.Id)].Look().Name.c_str(),
					std::atan2(B.WayY, B.WayX) * 57.2958, -Best[K].first);
			}
		}

		// Pictures: LAND_TOPPLE_SHOT="x y t bearing distance up" (the eye that far from the place, looking at it).
		const char* Shot = std::getenv("LAND_TOPPLE_SHOT");
		if (Shot)
		{
			double X = 0, Y = 0, At = 0, Bearing = 0, Far = 18, Up = 3.5;
			if (std::sscanf(Shot, "%lf %lf %lf %lf %lf %lf", &X, &Y, &At, &Bearing, &Far, &Up) >= 4)
			{
				LandFieldPicture::Sky Sky;
				LandTopplePicture::Eye Eye;
				const double B = Bearing * 3.14159265 / 180.0;
				Eye.X = X - std::cos(B) * Far;
				Eye.Y = Y - std::sin(B) * Far;
				Eye.Z = G.At(Eye.X, Eye.Y).Z + Up;
				Eye.Yaw = B;
				if (const char* Size = std::getenv("LAND_TOPPLE_SIZE"))
				{
					Eye.W = std::max(320, std::atoi(Size));
					Eye.H = Eye.W * 9 / 16;
				}
				Eye.Pitch = std::atan2(G.At(X, Y).Z + 1.6 - Eye.Z, Far);
				const int Frames = 4;
				const double Ats[Frames] = { At - 1.0, At, At + 0.8, At + 5.0 };
				for (int K = -1; K < Frames; ++K)
				{
					if (K >= 0 && std::getenv("LAND_TOPPLE_ONLY") && std::atoi(std::getenv("LAND_TOPPLE_ONLY")) != K)
					{
						continue;
					}
					if (K < 0 && std::getenv("LAND_TOPPLE_ONLY"))
					{
						continue;
					}
					// (-1: today's game at the last moment, nothing knocked down)
					const double T = K < 0 ? Ats[Frames - 1] : Ats[K];
					auto Now = std::make_unique<Run>();
					Begin(*Now, G, Life);
					if (K >= 0)
					{
						Fight(*Now, G, All, Dt, std::clamp(static_cast<int>(T / Dt), 0, Steps), 1);
					}
					const DownSet Gone = SetOf(*Now);
					LandTopplePicture::Laid What;
					What.Gone = [&Gone](Base Kind, uint32_t Index) { return Gone.count({ static_cast<int>(Kind), Index }) > 0; };
					const LandCrater::Field* Hp = &Now->Holes;
					What.Bare = [Hp](double Px, double Py) { return Hp->Bare(Px, Py); };
					What.Ground = &Now->Dug;
					What.Holes = &Now->Holes;
					AddFallen(*Now, G, T, X, Y, 150.0, Plate, What);
					// (the vehicles where they are, on the ground as it is then)
					std::swap(Now->Holes, Main.Holes);
					LandKit::Battle Then;
					Then.Life = Life;
					if (Then.Load(Text, ReadModel, GroundAt, &Table, Rec.Seed ? Rec.Seed : 1, Error))
					{
						Then.Update(T);
						for (const LandKit::Vehicle& V : Then.Vehicles())
						{
							if (V.Fade > 0.0 && std::hypot(V.Root.At.X - X, V.Root.At.Y - Y) < 150.0)
							{
								AddVehicle(V, What);
							}
						}
					}
					std::swap(Now->Holes, Main.Holes);
					LandTopplePicture::Paint(G, Words, Sky, Eye, What, OutDir + "/" + Name + (K < 0 ? "-today" : "-" + std::to_string(K)) + ".png");
				}
			}
		}
	}
	std::printf("\n%s: %d faults\n", Faults ? "FAIL" : "PASS", Faults);
	return Faults ? 1 : 0;
}
