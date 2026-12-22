// Guns and turrets that follow their fire (release 2 pass 4, 22 December 2026; the Battle rules card's row flyGunsTurn,
// Battle/AirTurret, AIR-SCENE.md item 115). Usage:
//   air_turret_test <Content/Models> <Source/TheaterCommand> [recording.json ...]
//   T1 every aircraft file with gunners: every turret and hand gun it names is read; no triangle has corners in two parts;
//      the pivot lies in the piece's own box grown a little; swept over its travel, no muzzle is ever inside her fuselage;
//      turned to any line within its travel, its guns point within 3 degrees of it, and past it, never past its limits;
//   T2 the laying: plus trains to the right and lifts; no faster than its gunner; the short way round; held, then home;
//   T3 each recording flown with the row off and on: the same flight and the same streams to the last bit; no gun's line told
//      with it off; each line told belongs to a mount of the file she is drawn from; how far a gun drawn is from its fire;
//   T4 the Unreal side read from its source: shipped OFF, read once, nothing keyed, lifted or turned with it off.
//   air_turret_test --table <Content/Models>    the pieces of every file
#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"
#include "Battle/AirTurret.h"
#include "Battle/LandJson.h"
#include "Battle/ShipGuns.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
	using AirTurret::Vec;
	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Got = "")
	{
		if (!bOk) ++Bad;
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Got.empty() ? "" : ": ", Got.c_str());
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		Out.assign(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
		return true;
	}

	double Between(const Vec& A, const Vec& B)
	{
		return std::acos(std::max(-1.0, std::min(1.0, A.Unit().Dot(B.Unit())))) * 57.29577951308232;
	}

	struct Craft
	{
		std::string Name;
		AirTurret::File Is;
		std::vector<Vec> Points;
		std::vector<int> Triangles, Paints, Whose;
		std::set<int> Glass;
		int Named = 0, Torn = 0;     // parts it names as turrets and hand guns; triangles with corners in two parts
		Vec Middle;
	};

	bool Load(const std::string& Path, const std::string& Name, Craft& Out)
	{
		std::string Text, Why;
		LandJson::Json J;
		if (!ReadText(Path, Text) || !LandJson::Parse(Text, J, Why)) return false;
		Out.Name = Name;
		Out.Is = AirTurret::Read(Text);
		const LandJson::Json& Near = J["near"];
		const std::vector<double> P = LandJson::Numbers(Near["points"]);
		Vec Lo(1e9, 1e9, 1e9), Hi(-1e9, -1e9, -1e9);
		for (size_t K = 0; K + 2 < P.size(); K += 3)
		{
			Out.Points.push_back(Vec(P[K], P[K + 1], P[K + 2]));
			Lo = Vec(std::min(Lo.X, P[K]), std::min(Lo.Y, P[K + 1]), std::min(Lo.Z, P[K + 2]));
			Hi = Vec(std::max(Hi.X, P[K]), std::max(Hi.Y, P[K + 1]), std::max(Hi.Z, P[K + 2]));
		}
		Out.Middle = (Lo + Hi) * 0.5;
		for (const double V : LandJson::Numbers(Near["triangles"])) Out.Triangles.push_back(static_cast<int>(V));
		for (const double V : LandJson::Numbers(Near["paints"])) Out.Paints.push_back(static_cast<int>(V));
		for (size_t K = 0; K < J["paint_names"].Count(); ++K)
			if (J["paint_names"].At(K).Str() == "glass" || J["paint_names"].At(K).Str() == "glint") Out.Glass.insert(static_cast<int>(K));
		for (size_t K = 0; K < J["parts"].Count(); ++K)
		{
			const std::string& Part = J["parts"].At(K)["name"].Str();
			if (Part.rfind("turret.", 0) == 0 || Part.rfind("flexgun.", 0) == 0) ++Out.Named;
		}
		const std::vector<double> Part = LandJson::Numbers(Near["part"]);
		if (Part.size() == Out.Points.size())
			for (size_t T = 0; T + 2 < Out.Triangles.size(); T += 3)
				if (Part[static_cast<size_t>(Out.Triangles[T])] != Part[static_cast<size_t>(Out.Triangles[T + 1])] || Part[static_cast<size_t>(Out.Triangles[T])] != Part[static_cast<size_t>(Out.Triangles[T + 2])]) ++Out.Torn;
		AirTurret::Clear(Out.Is, Out.Points, Out.Triangles);
		Out.Whose = AirTurret::Whose(Out.Is, Out.Triangles);
		return !Out.Points.empty() && !Out.Triangles.empty();
	}

	/** Whether At is inside the hull: her own skin (the pieces that never move) above it, below it, and on both sides, where
	 * a cut across her at At meets it (Of 2: above and below; 1: below). */
	bool Inside(const Craft& C, const Vec& At, int Of = 4)
	{
		bool bUp = false, bDown = false, bLeft = false, bRight = false;
		for (size_t T = 0; T < C.Whose.size(); ++T)
		{
			if (C.Whose[T] >= 0) continue;
			const Vec Three[3] = { C.Points[static_cast<size_t>(C.Triangles[T * 3])], C.Points[static_cast<size_t>(C.Triangles[T * 3 + 1])], C.Points[static_cast<size_t>(C.Triangles[T * 3 + 2])] };
			if ((Three[0].X < At.X && Three[1].X < At.X && Three[2].X < At.X) || (Three[0].X > At.X && Three[1].X > At.X && Three[2].X > At.X)) continue;
			Vec Ends[2];
			int N = 0;
			for (int K = 0; K < 3 && N < 2; ++K)
			{
				const Vec& A = Three[K];
				const Vec& B = Three[(K + 1) % 3];
				if ((A.X <= At.X) == (B.X <= At.X)) continue;
				Ends[N++] = A + (B - A) * ((At.X - A.X) / (B.X - A.X));
			}
			if (N < 2) continue;
			const Vec &A = Ends[0], &B = Ends[1];
			if ((A.Y <= At.Y) != (B.Y <= At.Y))
			{
				const double Z = A.Z + (B.Z - A.Z) * (At.Y - A.Y) / (B.Y - A.Y);
				(Z > At.Z ? bUp : bDown) = true;
			}
			if ((A.Z <= At.Z) != (B.Z <= At.Z))
			{
				const double Y = A.Y + (B.Y - A.Y) * (At.Z - A.Z) / (B.Z - A.Z);
				(Y > At.Y ? bRight : bLeft) = true;
			}
		}
		return bDown && (Of < 2 || bUp) && (Of < 4 || (bLeft && bRight));
	}

	void Table(const Craft& C)
	{
		for (size_t K = 0; K < C.Is.Mounts.size(); ++K)
		{
			const AirTurret::Mount& M = C.Is.Mounts[K];
			std::set<int> Points[2];
			int Tris = 0, Panes = 0;
			for (size_t T = 0; T < C.Whose.size(); ++T)
			{
				if (C.Whose[T] / 2 != static_cast<int>(K) || C.Whose[T] < 0) continue;
				++Tris;
				bool bPane = true;
				for (size_t I = 0; I < 3; ++I)
				{
					const int At = C.Triangles[T * 3 + I];
					Points[C.Whose[T] % 2].insert(At);
					bPane = bPane && C.Glass.count(C.Paints[static_cast<size_t>(At)]);
				}
				Panes += bPane ? 1 : 0;
			}
			double Least = 0.0, Most = 0.0;
			AirTurret::LiftsAt(M, 0.0, Least, Most);
			std::printf("(at rest %.0f to %.0f) | %s | %s | %.2f, %.2f, %.2f | %.0f to %.0f%s | %.0f to %.0f | %zu | %zu | %zu | %d | %d |\n", Least, Most, C.Name.c_str(), M.Name.c_str(), M.Pivot.X, M.Pivot.Y, M.Pivot.Z,
				M.TrainLo, M.TrainHi, M.bRound ? " (round)" : "", M.LiftLo, M.LiftHi, M.Muzzles.size(), Points[0].size(), Points[1].size(), Tris, Panes);
		}
	}

	void Files(const std::vector<Craft>& Every)
	{
		std::printf("T1 the files\n");
		for (const Craft& C : Every)
		{
			int Read = 0;
			for (const AirTurret::Mount& M : C.Is.Mounts) Read += M.Free() ? 1 : 2;
			Check(Read == C.Named && C.Is.Part.size() == C.Points.size(), C.Name + ": every turret and hand gun it names is read", std::to_string(C.Is.Mounts.size()) + " mounts, " + std::to_string(Read) + " of " + std::to_string(C.Named) + " parts");
			Check(C.Torn == 0, C.Name + ": no triangle has corners in two parts", std::to_string(C.Torn));
			for (size_t K = 0; K < C.Is.Mounts.size(); ++K)
			{
				const AirTurret::Mount& M = C.Is.Mounts[K];
				const std::string Who = C.Name + " " + M.Name;
				Vec Lo(1e9, 1e9, 1e9), Hi(-1e9, -1e9, -1e9);
				int Tris[2] = { 0, 0 };
				for (size_t T = 0; T < C.Whose.size(); ++T)
				{
					if (C.Whose[T] < 0 || C.Whose[T] / 2 != static_cast<int>(K)) continue;
					++Tris[C.Whose[T] % 2];
					for (size_t I = 0; I < 3; ++I)
					{
						const Vec& P = C.Points[static_cast<size_t>(C.Triangles[T * 3 + I])];
						Lo = Vec(std::min(Lo.X, P.X), std::min(Lo.Y, P.Y), std::min(Lo.Z, P.Z));
						Hi = Vec(std::max(Hi.X, P.X), std::max(Hi.Y, P.Y), std::max(Hi.Z, P.Z));
					}
				}
				auto Holds = [&](const Vec& P, double By) { return P.X >= Lo.X - By && P.X <= Hi.X + By && P.Y >= Lo.Y - By && P.Y <= Hi.Y + By && P.Z >= Lo.Z - By && P.Z <= Hi.Z + By; };
				bool bMuzzles = true;
				for (const Vec& P : M.Muzzles) bMuzzles = bMuzzles && Holds(P, 0.1);
				Check(Tris[1] > 0 && (M.Free() || Tris[0] > 0) && Holds(M.Pivot, 0.15) && bMuzzles, Who + ": its pivot and its muzzles lie in its own piece's box (0.15, 0.1 m)");
				int In = 0, Off = 0, Past = 0;
				double Worst = 0.0;
				std::string Where;
				for (double Train = M.TrainLo; Train <= M.TrainHi + 1e-9; Train += 3.0)
				{
					double Down = 0.0, Up = 0.0;
					AirTurret::LiftsAt(M, Train, Down, Up);
					for (double Lift = Down; Lift <= Up + 1e-9; Lift += 5.0)
					{
						const AirTurret::Angles At{ Train, Lift };
						for (const Vec& P : M.Muzzles)
						{
							if (!Inside(C, AirTurret::Turned(M, At, P, true))) continue;
							if (!In++) Where = std::to_string(static_cast<int>(Train)) + ", " + std::to_string(static_cast<int>(Lift));
						}
						// (the line its guns then point along, given back: the same angles, or others with the same line)
						const Vec Way = AirTurret::WayOf(M, At);
						const double Rise = std::atan2(M.Rest.Z, std::hypot(M.Rest.X, M.Rest.Y)) * 57.29577951308232 + Lift;
						if (Rise > 88.0 || Rise < -88.0) continue;
						const double Away = Between(AirTurret::WayOf(M, AirTurret::Aim(M, Way)), Way);
						Worst = std::max(Worst, Away);
						Off += Away > 3.0 ? 1 : 0;
					}
				}
				// (a hand gun's breech and its gunner's arms: a few points of what is behind the mount, inside her at rest)
				std::vector<Vec> Behind;
				for (size_t P = 0; M.Free() && P < C.Points.size(); ++P)
					if (C.Is.Part[P] == M.Guns && (C.Points[P] - M.Pivot).Dot(M.Rest) < -0.02) Behind.push_back(C.Points[P]);
				int Arms = 0, Asked = 0, Of = 2;
				for (const Vec& P : Behind)
					for (const double By : { -0.025, 0.0, 0.025 }) // (an open cockpit; the law cuts her every 5 cm)
						if (Of == 2 && Inside(C, P + Vec(By, 0.0, 0.0), 1) && !Inside(C, P + Vec(By, 0.0, 0.0), 2)) Of = 1;
				for (size_t P = 0; P < Behind.size(); P += 1 + Behind.size() / 17)
				{
					if (!Inside(C, Behind[P], Of)) continue;
					++Asked;
					for (double Train = M.TrainLo; Train <= M.TrainHi; Train += 7.0)
					{
						double Down = 0.0, Up = 0.0;
						AirTurret::LiftsAt(M, Train, Down, Up);
						for (const double Lift : { Down, 0.5 * (Down + Up), Up })
						{
							const Vec At = AirTurret::Turned(M, AirTurret::Angles{ Train, Lift }, Behind[P], true);
							auto In8 = [](double V, double To) { return V > To ? std::max(To, V - 0.08) : std::min(To, V + 0.08); };
							Arms += Inside(C, At, Of) || Inside(C, Vec(At.X, In8(At.Y, 0.0), In8(At.Z, M.Pivot.Z)), Of) ? 0 : 1;
						}
					}
				}
				if (M.Free()) Check(Arms == 0, Who + ": nothing behind its mount comes out through her side (0.08 m let by)", std::to_string(Arms) + " places, " + std::to_string(Asked) + " points inside her at rest" + (M.bShut ? "; it turns at its mount alone" : ""));
				for (double B = -180.0; B < 180.0; B += 7.0)
					for (double R = -90.0; R <= 90.0; R += 7.5)
					{
						const Vec Way(std::cos(R / 57.29577951308232) * std::cos(B / 57.29577951308232), std::cos(R / 57.29577951308232) * std::sin(B / 57.29577951308232), std::sin(R / 57.29577951308232));
						const AirTurret::Angles At = AirTurret::Aim(M, Way);
						double Down = 0.0, Up = 0.0;
						AirTurret::LiftsAt(M, At.Train, Down, Up);
						Past += At.Train < M.TrainLo - 1e-9 || At.Train > M.TrainHi + 1e-9 || At.Lift < Down - 1e-9 || At.Lift > Up + 1e-9 || Down < M.LiftLo - 1e-9 || Up > M.LiftHi + 1e-9 ? 1 : 0;
					}
				Check(In == 0, Who + ": swept over its travel, no muzzle is inside her fuselage", std::to_string(In) + (In ? " places, the first at train, lift " + Where : ""));
				char Said[64];
				std::snprintf(Said, sizeof Said, "worst %.3f degrees", Worst);
				Check(Off == 0 && Past == 0, Who + ": laid on every line in its travel, and never past its limits on any other", Said);
			}
		}
	}

	void Laying(const Craft& B17, const Craft& Lancaster)
	{
		std::printf("T2 the laying\n");
		const AirTurret::Mount &Top = B17.Is.Mounts.at(1), &Tail = Lancaster.Is.Mounts.at(2);
		const Vec Right = AirTurret::WayOf(Top, AirTurret::Angles{ 90.0, 0.0 }), Up = AirTurret::WayOf(Tail, AirTurret::Angles{ 0.0, 30.0 });
		Check(Top.Name == "turret.2" && Right.Y > 0.9 && Tail.Name == "turret.3" && Tail.Rest.X < -0.9 && Up.Z > 0.45 && Up.X < -0.8, "plus trains to her right, and lifts, guns that point ahead and guns that point aft");
		AirTurret::Laid L;
		const Vec Fore(0.97, 0.0, 0.24), Port(-0.17, -0.98, 0.1);
		AirTurret::Step(L, Top, &Fore, 1.0 / 60.0);
		Check(Between(AirTurret::WayOf(Top, L.Is), Fore) < 0.1, "come near while he follows a fighter, his gun is on it at once");
		double Fastest = 0.0, Took = 0.0, Farthest = 0.0;
		while (Between(AirTurret::WayOf(Top, L.Is), Port) > 0.1 && Took < 20.0)
		{
			const AirTurret::Angles Was = L.Is;
			AirTurret::Step(L, Top, &Port, 1.0 / 60.0);
			Took += 1.0 / 60.0;
			Fastest = std::max(Fastest, Between(AirTurret::WayOf(Top, L.Is), AirTurret::WayOf(Top, Was)) * 60.0);
			Farthest = std::max(Farthest, L.Is.Train);
		}
		Check(Fastest <= AirTurret::TurretSpeed * 1.05 && Took > 2.3 && Took < 2.7 && Farthest < 1.0, "a new line: laid no faster than 40 degrees a second, the short way round", std::to_string(Took) + " s for 100 degrees");
		const Vec AftRight(-0.98, 0.17, 0.1), AftLeft(-0.98, -0.17, 0.1);
		for (int K = 0; K < 600; ++K) AirTurret::Step(L, Top, &AftRight, 1.0 / 60.0);
		Took = 0.0;
		while (Between(AirTurret::WayOf(Top, L.Is), AftLeft) > 0.1 && Took < 20.0) { AirTurret::Step(L, Top, &AftLeft, 1.0 / 60.0); Took += 1.0 / 60.0; }
		Check(Took < 0.6, "a fighter crossing dead astern is followed across it, not all the way round", std::to_string(Took) + " s");
		const AirTurret::Angles Held = L.Is;
		for (int K = 0; K < 85; ++K) AirTurret::Step(L, Top, nullptr, 1.0 / 60.0);
		Check(L.Is.Train == Held.Train && L.Is.Lift == Held.Lift, "no fighter: held a second and a half");
		Took = 0.0;
		while ((L.Is.Train != 0.0 || L.Is.Lift != 0.0) && Took < 20.0) { AirTurret::Step(L, Top, nullptr, 1.0 / 60.0); Took += 1.0 / 60.0; }
		Check(Took > 3.5 && Took < 5.0, "then home to rest, as modelled, exactly", std::to_string(Took) + " s from dead astern");
		L.Drawn = AirTurret::Angles{ 0.2, 0.0 };
		const bool bLast = L.Due();
		L.Drawn = L.Is;
		const bool bStill = L.Due();
		L.Is.Train = 0.2;
		const bool bLittle = L.Due();
		L.Is.Train = 0.3;
		Check(bLast && !bStill && !bLittle && L.Due(), "drawn again only when moved more than a quarter of a degree, or come home");
		// (whole turns of a tail turret that cannot go round: from hard over to hard over, never through ahead)
		AirTurret::Laid T;
		const Vec One(-0.1, 0.99, 0.0), Two(-0.1, -0.99, 0.0);
		AirTurret::Step(T, Tail, &One, 1.0 / 60.0);
		double Ahead = -1.0;
		for (int K = 0; K < 400; ++K) { AirTurret::Step(T, Tail, &Two, 1.0 / 60.0); Ahead = std::max(Ahead, AirTurret::WayOf(Tail, T.Is).X); }
		Check(Ahead < 0.1 && Between(AirTurret::WayOf(Tail, T.Is), Two) < 0.1, "a tail turret goes from beam to beam through astern, never through her");
	}

	const char* FileFor(const std::string& Model)
	{
		// (as AAirBattle::ModelFor finds them; the rest are the plain bomber's, to their own span)
		static const std::map<std::string, const char*> Named = { { "B17", "B17Fine" }, { "Lancaster", "LancasterFine" }, { "He111", "He111Fine" }, { "Stuka", "StukaFine" }, { "Sturmovik", "SturmovikFine" },
			{ "G4M", "Betty" }, { "Betty", "Betty" }, { "G3M", "Nell" }, { "Nell", "Nell" }, { "Wellington", "Wellington" }, { "Pe2", "Pe2" }, { "Pe-2", "Pe2" }, { "LeO451", "LeO451" }, { "LeO 451", "LeO451" },
			{ "SM79", "SM79" }, { "SM.79", "SM79" }, { "B5N", "Kate" }, { "D3A", "Val" }, { "SBD", "Dauntless" }, { "TBD", "Devastator" } };
		const auto Its = Named.find(Model);
		return Its == Named.end() ? "BomberFine" : Its->second;
	}

	struct Flown
	{
		unsigned long long Sum = 1469598103934665603ull;
		long Lines = 0, Lost = 0, Fired = 0, Wide = 0, Lag10 = 0, Lag30 = 0, Frames = 0, Most = 0, Redrawn = 0;
		std::map<std::string, long> LostOf;
		std::map<std::string, std::pair<long, long>> WideOf; // (fired, of them past its travel)
	};

	void Mix(Flown& F, double V)
	{
		unsigned long long Bits = 0;
		std::memcpy(&Bits, &V, sizeof Bits);
		F.Sum = (F.Sum ^ Bits) * 1099511628211ull;
	}

	/** The raid flown as the game ships it, with the row or without it; every bomber's guns turned as a near one's are. */
	Flown Fly(const AirFeed::Recording& Rec, bool bTurn, const std::map<std::string, const Craft*>& Files)
	{
		Flown Out;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetGunTrue(true);
		Show.SetGunsTurn(bTurn);
		Show.GunWatchEyeM = 1e9; // (every bomber as one near the eye)
		Show.SetHitRun(true);
		Show.SetGoHome(true);
		Show.SetTightBox(true);
		Show.SetBoxClose(true);
		Show.SetStragFall(true);
		Show.SetEscortOver(true);
		Show.SetBombRun(true);
		Show.SetBoxApart(true);
		Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
		size_t Taken = 0;
		auto Next = [&]() { const AirFeed::Frame& F = Rec.Views[Taken++]; Show.Take(F.Head.T, F.Groups, F.Events, F.Ships); };
		Next();
		if (Taken < Rec.Views.size()) Next();
		double T = Rec.Views.front().Head.T, Was = -1.0;
		const double End = Rec.Views.back().Head.T;
		std::map<int, std::vector<AirTurret::Laid>> Stand;
		while (T < End - 1e-9)
		{
			T = std::min(End, T + 1.0 / 60.0);
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) Next();
			Show.Advance(T);
			++Out.Frames;
			const double Air = Show.AirNow(), Dt = Was < 0.0 ? 0.0 : Air - Was;
			Was = Air;
			for (const AirShow::Fx& E : Show.Effects)
			{
				for (const double V : { static_cast<double>(E.Kind), static_cast<double>(E.Key), E.At.X, E.At.Y, E.At.Z, E.Aim.X, E.Aim.Y, E.Aim.Z, E.Tof, E.Reach }) Mix(Out, V);
			}
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				for (const double V : { static_cast<double>(P.Key), P.At.X, P.At.Y, P.At.Z, P.Heading, P.Pitch, P.Bank, P.Speed }) Mix(Out, V);
				Out.Lines += static_cast<long>(P.GunLines.size());
				Out.Most = std::max(Out.Most, static_cast<long>(P.GunLines.size()));
				if (P.bFighter || (P.GunLines.empty() && !Stand.count(P.Key))) continue;
				const auto Its = Files.find(FileFor(P.Model));
				if (Its == Files.end()) continue;
				const Craft& C = *Its->second;
				std::vector<AirTurret::Laid>& Guns = Stand[P.Key];
				Guns.resize(C.Is.Mounts.size());
				const double Fit = std::string(FileFor(P.Model)) == "BomberFine" ? P.Span / 19.8 : 1.0;
				std::vector<const AirShow::PlaneOut::GunLine*> On(Guns.size(), nullptr);
				for (const AirShow::PlaneOut::GunLine& G : P.GunLines)
				{
					const int M = AirTurret::MountAt(C.Is, G.At, C.Middle, Fit);
					if (M < 0) { ++Out.Lost; ++Out.LostOf[P.Model]; continue; }
					if (!On[static_cast<size_t>(M)] || (G.bFiring && !On[static_cast<size_t>(M)]->bFiring)) On[static_cast<size_t>(M)] = &G;
				}
				for (size_t M = 0; M < Guns.size(); ++M)
				{
					AirTurret::Step(Guns[M], C.Is.Mounts[M], On[M] ? &On[M]->Way : nullptr, Dt);
					if (Guns[M].Due()) { Guns[M].Drawn = Guns[M].Is; ++Out.Redrawn; }
					if (!On[M] || !On[M]->bFiring) continue;
					++Out.Fired;
					const double Off = Between(AirTurret::WayOf(C.Is.Mounts[M], Guns[M].Is), On[M]->Way);
					const bool bWide = Between(AirTurret::WayOf(C.Is.Mounts[M], AirTurret::Aim(C.Is.Mounts[M], On[M]->Way, Guns[M].Is.Train)), On[M]->Way) > 3.0;
					Out.Wide += bWide ? 1 : 0;
					Out.Lag10 += Off > 10.0 ? 1 : 0;
					Out.Lag30 += Off > 30.0 ? 1 : 0;
					std::pair<long, long>& Of = Out.WideOf[C.Name + " " + C.Is.Mounts[M].Name];
					++Of.first;
					Of.second += bWide ? 1 : 0;
				}
			}
			Show.Effects.clear();
		}
		return Out;
	}

	void Flights(int Argc, char** Argv, const std::map<std::string, const Craft*>& Files)
	{
		std::printf("T3 the recordings\n");
		for (int K = 3; K < Argc; ++K)
		{
			std::string Text, Why;
			AirFeed::Recording Rec;
			if (!ReadText(Argv[K], Text) || !AirFeed::ReadRecording(Text, Rec, Why)) { Check(false, std::string(Argv[K]) + " reads", Why); continue; }
			const Flown Off = Fly(Rec, false, Files), On = Fly(Rec, true, Files);
			Check(Off.Sum == On.Sum && Off.Lines == 0 && On.Lines > 0, Rec.Key + ": the same flight and the same effects to the last bit, and no line told with the row off", std::to_string(On.Lines) + " lines told with it on");
			std::string Lost;
			long Else = 0;
			for (const auto& Each : On.LostOf) { Lost += " " + Each.first + " " + std::to_string(Each.second); if (Each.first != "He111") Else += Each.second; }
			Check(Else == 0, Rec.Key + ": every line belongs to a gun of the file she is drawn from (but the He 111's beam guns, which it has not)", std::to_string(On.Lost) + " without one" + Lost);
			char Said[260];
			const double N = std::max(1.0, static_cast<double>(On.Fired)) / 100.0;
			std::snprintf(Said, sizeof Said, "%ld mount-frames firing; the gun drawn over 10 degrees off its fire in %.1f in 100, over 30 in %.1f; the line past its travel in %.1f; at most %ld gunners on one aircraft", On.Fired, static_cast<double>(On.Lag10) / N, static_cast<double>(On.Lag30) / N, static_cast<double>(On.Wide) / N, On.Most);
			Check(static_cast<double>(On.Lag10) < 20.0 * N && static_cast<double>(On.Lag30) < 15.0 * N && static_cast<double>(On.Wide) < 5.0 * N, Rec.Key + ": the guns drawn follow their fire (over 10 degrees off it in under 20 in 100, over 30 in under 15, past their travel in under 5)", Said);
			for (const auto& Each : On.WideOf) if (Each.second.second) std::printf("      %s: %ld of %ld past its travel\n", Each.first.c_str(), Each.second.second, Each.second.first);
		}
	}

	int Count(const std::string& Text, const std::string& What)
	{
		int N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + 1)) ++N;
		return N;
	}

	void Scene(const std::string& Source)
	{
		std::printf("T4 the Unreal side, read from its source\n");
		std::string Battle, Ship, Card, State;
		const bool bRead = ReadText(Source + "/Battle/AirBattle.cpp", Battle) && ReadText(Source + "/Release2Ship.cpp", Ship) && ReadText(Source + "/Battle/LandLive.cpp", Card) && ReadText(Source + "/Battle/AirBattleState.h", State);
		Check(bRead, "the scene's source reads", Source);
		if (!bRead) return;
		Check(Count(Ship, "{ TEXT(\"flyGunsTurn\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyGunsTurn\"), false, TEXT(\"OFF: ") == 1, "the row ships OFF until its Mac pictures");
		Check(Count(Card, "{ TEXT(\"flyGunsTurn\"), TEXT(\"Guns and turrets follow their fire\")") == 1 && Count(Card, "TEXT(\"TheaterAirNoGunsTurn\"), false, TEXT(\"TheaterAirGunsTurn\") }") == 1, "one row on the card, off, with its two launch words");
		Check(Count(Battle, "RuleNow(TEXT(\"flyGunsTurn\"))") == 1 && Count(Battle, "\tGunsTurnRead(S);") == 2 && Count(State, "int GunsTurnOn = 0;") == 1, "read in one place, as a recording and as a live battle opens");
		Check(Count(Battle, "GunsTurnOn == 1") == 3 && Count(Battle, "if (bGuns)\n") == 2 && Count(Battle, "AirParts::TakeGuns(") == 1 && Count(Battle, "ShapeKey += TEXT(\"|guns\");") == 1, "off, no shape is keyed and none has its guns lifted out");
		Check(Count(Battle, "Made->bGuns = Near->Guns.Num() > 0;") == 1 && Count(Battle, "Gunned->bGuns && Gunned->bNear)") == 1 && Count(Battle, "\tTurnGuns(*Gunned") == 1 && Count(Battle, "GunSwung.Add(") == 1,
			"no section, no turning and no muzzle moved for a shape without them");
	}
}

int main(int Argc, char** Argv)
{
	const bool bTable = Argc >= 3 && std::string(Argv[1]) == "--table";
	if (!bTable && Argc < 3) return 2;
	const std::string Models = bTable ? Argv[2] : Argv[1];
	std::vector<Craft> Every;
	std::vector<std::string> Names;
	for (const auto& Entry : std::filesystem::directory_iterator(Models))
		if (Entry.path().extension() == ".json") Names.push_back(Entry.path().stem().string());
	std::sort(Names.begin(), Names.end());
	for (const std::string& Name : Names)
	{
		std::string Text;
		if (!ReadText(Models + "/" + Name + ".json", Text) || Text.find("\"kind\":\"aircraft\"") == std::string::npos) continue;
		if (Text.find("\"turret.1\"") == std::string::npos && Text.find("\"flexgun.1\"") == std::string::npos) continue;
		Craft C;
		if (!Load(Models + "/" + Name + ".json", Name, C)) { Check(false, Name + " reads"); continue; }
		Every.push_back(C);
	}
	if (bTable)
	{
		for (const Craft& C : Every) Table(C);
		return 0;
	}
	Files(Every);
	std::map<std::string, const Craft*> ByName;
	for (const Craft& C : Every) ByName[C.Name] = &C;
	Check(Every.size() == 16 && ByName.count("B17Fine") && ByName.count("LancasterFine"), "sixteen aircraft files with gunners", std::to_string(Every.size()));
	if (ByName.count("B17Fine") && ByName.count("LancasterFine")) Laying(*ByName["B17Fine"], *ByName["LancasterFine"]);
	Flights(Argc, Argv, ByName);
	Scene(Argv[2]);
	std::printf("%d failed\n", Bad);
	return Bad ? 1 : 0;
}
