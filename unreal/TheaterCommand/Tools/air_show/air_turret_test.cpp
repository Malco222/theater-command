// Guns and turrets that follow their fire (release 2 pass 4, 22 December 2026; the Battle rules card's row flyGunsTurn,
// Battle/AirTurret, AIR-SCENE.md item 115). Usage:
//   air_turret_test <Content/Models> <Source/TheaterCommand> [recording.json ...]
//   T1 every aircraft file with gunners: every turret and hand gun it names is read; no triangle has corners in two parts;
//      the pivot lies in the piece's own box grown a little; swept over its travel, no muzzle is ever inside her fuselage;
//      turned to any line within its travel, its guns point within 3 degrees of it, and past it, never past its limits;
//   T2 the laying: plus trains to the right and lifts; no faster than its gunner; the short way round; held, then home;
//   T3 each recording flown with the row off and on. A gunner opens when his gun bears, so his streams are not the same on as
//      off, nor what follows from them (a fighter flying on for the rounds on their way to it; the gunnery's dice, thrown for a
//      round that comes down on the ground or for a burst the battle counted; one newly drawn put clear of the rounds in the
//      air). What holds: every aircraft where it was, to the
//      last bit, until the first of those; the same losses of the same groups to the end; no gun's line told with it off; each
//      line told belongs to a mount of the file she is drawn from; no stream leaves a gun that is not drawn laid on it; the sky
//      no quieter than four fifths of what it was (a throw under that is flown four times more each way with other dice, and
//      the five judged together: one throw's gunfire is a matter of chance); and none of it asks how near the eye is;
//   T3a the show's own table of the guns' travels (Battle/AirTurretLaws.h) is the files';
//   T4 the Unreal side read from its source: shipped OFF, read once, nothing keyed, lifted or turned with it off.
//   air_turret_test --table <Content/Models>    the pieces of every file
//   air_turret_test --laws <Content/Models>     the rows of Battle/AirTurretLaws.h, made from the files
//   air_turret_test --measure <Content/Models> <recording.json ...>   the row off and on, a table: no checks
#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"
#include "Battle/AirTurret.h"
#include "Battle/AirTurretLaws.h"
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
			{ "SM79", "SM79" }, { "SM.79", "SM79" }, { "B5N", "KateFine" }, { "D3A", "ValFine" }, { "SBD", "DauntlessFine" }, { "TBD", "Devastator" } };
		const auto Its = Named.find(Model);
		return Its == Named.end() ? "BomberFine" : Its->second;
	}

	/** What a player would see of a raid's gunners. */
	struct Flown
	{
		long Lines = 0, Lost = 0, Fired = 0, Wide = 0, Lag3 = 0, Lag10 = 0, Lag30 = 0, Frames = 0, Most = 0, Redrawn = 0;
		double Worst = 0.0;               // degrees, the farthest a firing gun was drawn off its own stream
		long Streams = 0;                 // gunners' streams drawn, a gun a frame
		long Given = 0, Struck = 0;       // hits the battle counted given to a gunner; of them seen to strike
		std::vector<double> Opens;        // air seconds from being given a fighter to his first round
		long Never = 0;                   // given one, and never fired on it
		long Jumps = 0;                   // frames a stream drawn swung faster than 55 degrees a second
		AirShow::Checks Is;
		std::map<std::string, long> LostOf;
		std::map<std::string, std::pair<long, long>> WideOf; // (fired, of them past its travel)
		/** A frame's aircraft, bombers and fighters apart, to the last bit; and what a gunner's fire has done to them by then. */
		struct Still
		{
			unsigned long long Bombers = 1469598103934665603ull, Fighters = 1469598103934665603ull;
			long Gone = 0;                // hits a gunner has struck with so far
			long Given = 0, Ground = 0;   // hits given to a gunner so far; stream steps that ended on the ground or the sea
			bool bNew = false;            // an aircraft is drawn that was not before
			std::set<int> Down;           // those falling
			std::set<int> Firing;         // the bombers a gun of whose own had a stream drawn
		};
		std::vector<Still> Film;
		std::map<int, int> Fell;          // the aircraft that went down, by its group: how many
		long Lawful = 0;                  // gun positions of the bombers flown that the show lays by a law (not AirTurret::HeldIn)
	};

	void Mix(unsigned long long& Sum, double V)
	{
		unsigned long long Bits = 0;
		std::memcpy(&Bits, &V, sizeof Bits);
		Sum = (Sum ^ Bits) * 1099511628211ull;
	}

	/** The raid flown as the game ships it, with the row or without it; every bomber's guns turned as a near one's are, by the
	 * files' own law, and held against the streams drawn (the Gun effects), not against what the show says of its guns. */
	Flown Fly(const AirFeed::Recording& Rec, bool bTurn, const std::map<std::string, const Craft*>& Files, double EyeBack = 6000.0, double WatchEye = 1e9, int Throw = 0)
	{
		Flown Out;
		// (Throw: the same raid with other dice for the show, FewQuiet below; 0 the recording's own, as the game flies it)
		AirShow::Show Show((Rec.Seed ? Rec.Seed : 238) + 1000ull * static_cast<unsigned long long>(Throw));
		AirFeed::Apply(Rec.Board, Show);
		Show.SetGunTrue(true);
		Show.SetGunsTurn(bTurn);
		Show.GunWatchEyeM = WatchEye; // (every bomber as one near the eye)
		Show.SetHitRun(true);
		Show.SetGoHome(true);
		Show.SetTightBox(true);
		Show.SetBoxClose(true);
		Show.SetStragFall(true);
		Show.SetEscortOver(true);
		Show.SetBombRun(true);
		Show.SetBoxApart(true);
		Show.SetPressOn(true);
		Show.SetPassFire(true);
		Show.SetFlakHits(true);
		Show.SetFallLooks(true);
		Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - EyeBack, 5000.0);
		size_t Taken = 0;
		auto Next = [&]() { const AirFeed::Frame& F = Rec.Views[Taken++]; Show.Take(F.Head.T, F.Groups, F.Events, F.Ships); };
		Next();
		if (Taken < Rec.Views.size()) Next();
		double T = Rec.Views.front().Head.T, Was = -1.0;
		const double End = Rec.Views.back().Head.T;
		std::map<int, std::vector<AirTurret::Laid>> Stand;
		std::map<int, std::pair<int, double>> Told;    // each burst given to a gunner: his mount, when; when he fired, his mount -1
		std::set<int> Hit, Known;
		std::map<int, std::pair<Vec, double>> LastWay; // each gun's stream as last drawn, and when
		while (T < End - 1e-9)
		{
			T = std::min(End, T + 1.0 / 60.0);
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) Next();
			Show.Advance(T);
			++Out.Frames;
			const double Air = Show.AirNow(), Dt = Was < 0.0 ? 0.0 : Air - Was;
			Was = Air;
			std::map<int, Vec> Streams;
			std::set<int> Bombers; // (a ship's guns and a fighter's have keys too)
			for (const AirShow::PlaneOut& P : Show.Planes()) if (!P.bFighter) Bombers.insert(P.Key);
			std::set<int> FiringNow; // (any gun of her own: as the show's Firing, by which Show::Release holds a fall a frame)
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind == AirShow::FxKind::Gun && Bombers.count(E.Key / 64)) FiringNow.insert(E.Key / 64);
				if (E.Kind != AirShow::FxKind::Gun || E.Key % 64 < 32 || !Bombers.count(E.Key / 64)) continue;
				Streams[E.Key] = (E.Aim - E.At).Unit();
				++Out.Streams;
				const auto Last = LastWay.find(E.Key);
				if (Last != LastWay.end() && Air > Last->second.second && Air - Last->second.second < 0.06 && Between(Last->second.first, Streams[E.Key]) > 60.0 * (Air - Last->second.second) + 0.2) ++Out.Jumps;
				LastWay[E.Key] = { Streams[E.Key], Air };
			}
			for (const auto& M : Show.Moments())
			{
				if (M.Gun < 0) continue;
				const auto New = Told.try_emplace(M.Id, M.Gun, Air);
				if (New.second) ++Out.Given;
				if (New.first->second.first >= 0 && Streams.count(M.Gun)) { Out.Opens.push_back(Air - New.first->second.second); New.first->second.first = -1; }
				if (M.Stage >= 1 && Hit.insert(M.Id).second) ++Out.Struck;
			}
			Flown::Still Now;
			Now.Gone = Out.Struck;
			Now.Given = Out.Given;
			Now.Ground = Show.Checked().GroundSteps;
			Now.Firing = FiringNow;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				for (const double V : { static_cast<double>(P.Key), P.At.X, P.At.Y, P.At.Z, P.Heading, P.Pitch, P.Bank, P.Speed }) Mix(P.bFighter ? Now.Fighters : Now.Bombers, V);
				if (P.bFalling) Now.Down.insert(P.Key);
				const bool bFirst = Known.insert(P.Key).second;
				Now.bNew = bFirst || Now.bNew;
				if (bFirst && !P.bFighter)
				{
					const auto Hers = Files.find(FileFor(P.Model));
					if (Hers != Files.end()) for (const AirTurret::Mount& M : Hers->second->Is.Mounts) Out.Lawful += AirTurret::HeldIn(M) ? 0 : 1;
				}
				if (P.bFalling && (Out.Film.empty() || !Out.Film.back().Down.count(P.Key))) ++Out.Fell[P.Group];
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
				// (her own frame: as the scene turns her)
				const double H = P.Heading / 57.29577951308232, U = P.Pitch / 57.29577951308232, B = P.Bank / 57.29577951308232;
				const Vec F(std::sin(H) * std::cos(U), std::cos(H) * std::cos(U), std::sin(U)), Ra(std::cos(H), -std::sin(H), 0.0), Ua = Ra.Cross(F);
				const Vec R = Ra * std::cos(B) - Ua * std::sin(B), Up = Ua * std::cos(B) + Ra * std::sin(B);
				for (size_t M = 0; M < Guns.size(); ++M)
				{
					AirTurret::Step(Guns[M], C.Is.Mounts[M], On[M] ? &On[M]->Way : nullptr, Dt);
					if (Guns[M].Due()) { Guns[M].Drawn = Guns[M].Is; ++Out.Redrawn; }
					const auto Its_ = On[M] ? Streams.find(On[M]->Key) : Streams.end();
					if (Its_ == Streams.end()) continue;
					const Vec Way(Its_->second.Dot(F), Its_->second.Dot(R), Its_->second.Dot(Up));
					++Out.Fired;
					const double Off = Between(AirTurret::WayOf(C.Is.Mounts[M], Guns[M].Is), Way);
					const bool bWide = Between(AirTurret::WayOf(C.Is.Mounts[M], AirTurret::Aim(C.Is.Mounts[M], Way, Guns[M].Is.Train)), Way) > 3.0;
					Out.Worst = std::max(Out.Worst, Off);
					Out.Wide += bWide ? 1 : 0;
					Out.Lag3 += Off > 3.0 ? 1 : 0;
					Out.Lag10 += Off > 10.0 ? 1 : 0;
					Out.Lag30 += Off > 30.0 ? 1 : 0;
					std::pair<long, long>& Of = Out.WideOf[C.Name + " " + C.Is.Mounts[M].Name];
					++Of.first;
					Of.second += bWide ? 1 : 0;
				}
			}
			Out.Film.push_back(Now);
			Show.Effects.clear();
		}
		for (const auto& Each : Told) Out.Never += Each.second.first >= 0 ? 1 : 0;
		std::sort(Out.Opens.begin(), Out.Opens.end());
		Out.Is = Show.Checked();
		return Out;
	}

	/** Frames until the first in which an aircraft of that sort is anywhere else, row off against on; -1 none. */
	long Apart(const Flown& A, const Flown& B, bool bBombers)
	{
		for (size_t K = 0; K < std::min(A.Film.size(), B.Film.size()); ++K)
			if (bBombers ? A.Film[K].Bombers != B.Film[K].Bombers : A.Film[K].Fighters != B.Film[K].Fighters) return static_cast<long>(K);
		return -1;
	}

	/** The first parting told by Show::Release's own rule and nothing else: an aircraft lost with no burst to bring it down
	 * falls a frame later where a gun of her own fired in the frame just drawn, so that none of her rounds is about her as
	 * she goes over. The gunners' fire is not the same on as off, so one flight may have her firing then and the other
	 * not. True when, in that frame, those falling differ only by aircraft that begin to fall in it in the one flight,
	 * no gun of theirs having fired the frame before, and one frame later in the other, where one had. */
	bool LateFall(const Flown& A, const Flown& B, long At)
	{
		if (At < 1 || static_cast<size_t>(At) + 1 >= std::min(A.Film.size(), B.Film.size())) return false;
		const size_t K = static_cast<size_t>(At);
		int Late = 0;
		for (const Flown* Early : { &A, &B })
		{
			const Flown* Other = Early == &A ? &B : &A;
			for (const int Key : Early->Film[K].Down)
			{
				if (Other->Film[K].Down.count(Key)) continue;
				if (Early->Film[K - 1].Down.count(Key) || Early->Film[K - 1].Firing.count(Key)) return false;
				if (!Other->Film[K - 1].Firing.count(Key) || !Other->Film[K + 1].Down.count(Key)) return false;
				++Late;
			}
		}
		return Late > 0;
	}

	void Measure(int Argc, char** Argv, const std::map<std::string, const Craft*>& Files)
	{
		std::printf("recording | row | gun frames | over 3 | over 10 | over 30 | past travel | worst | gunners' streams | bursts | given | struck | never fired | opens middle, worst | gunners' kills seen of | bursts on | hits+losses to guns seen | jumps | bombers, fighters apart from frame (of), struck by then\n");
		for (int K = 3; K < Argc; ++K)
		{
			std::string Text, Why;
			AirFeed::Recording Rec;
			if (!ReadText(Argv[K], Text) || !AirFeed::ReadRecording(Text, Rec, Why)) { std::printf("%s does not read\n", Argv[K]); continue; }
			const Flown Off = Fly(Rec, false, Files), On = Fly(Rec, true, Files);
			for (const Flown* F : { &Off, &On })
			{
				const double N = std::max(1.0, static_cast<double>(F->Fired)) / 100.0;
				const long B = Apart(Off, On, true), Fi = Apart(Off, On, false);
				std::printf("%s | %s | %ld | %.2f | %.2f | %.2f | %.2f | %.1f | %ld | %d | %ld | %ld | %ld | %.2f, %.2f | %d of %d | %d | %d of %d | %ld | %ld, %ld (%ld), %ld\n", std::filesystem::path(Argv[K]).stem().string().c_str(), F == &On ? "on" : "off", F->Fired,
					static_cast<double>(F->Lag3) / N, static_cast<double>(F->Lag10) / N, static_cast<double>(F->Lag30) / N, static_cast<double>(F->Wide) / N, F->Worst, F->Streams, F->Is.GunnerBursts, F->Given, F->Struck, F->Never,
					F->Opens.empty() ? 0.0 : F->Opens[F->Opens.size() / 2], F->Opens.empty() ? 0.0 : F->Opens.back(), F->Is.GunnerKillsSeen, F->Is.GunnerKills, F->Is.GunnerBurstsOn,
					F->Is.ToGunsStruck + F->Is.HitsStruck, F->Is.ToGuns + F->Is.HitsToGuns, F->Jumps, B, Fi, F->Frames, Fi < 0 ? -1L : On.Film[static_cast<size_t>(Fi)].Gone);
				std::fflush(stdout);
			}
		}
	}

	/** The name AirTurretLaws.h keeps a file's laws by: its own less "Fine", but its whole name where the older file has guns
	 * of its own as well (the Dauntless, the Kate, the Val: today's flown with the row flyPlanesFine off, the finer with it on). */
	std::string LawNameOf(const std::string& File, const std::vector<Craft>& Every)
	{
		if (File.size() <= 4 || File.compare(File.size() - 4, 4, "Fine") != 0) return File;
		const std::string Less = File.substr(0, File.size() - 4);
		for (const Craft& C : Every) if (C.Name == Less) return File;
		return Less;
	}

	/** Battle/AirTurretLaws.h, made from the files: each gun position's law as the show keeps it. */
	void Laws(const std::vector<Craft>& Every)
	{
		for (const Craft& C : Every)
		{
			const std::string Name = LawNameOf(C.Name, Every);
			for (const AirTurret::Mount& M : C.Is.Mounts)
			{
				const Vec At = M.Middle - C.Middle;
				std::printf("\t\t\t\t{ \"%s\", \"%s\", %d, %d, { %.4f, %.4f, %.4f }, { %.3f, %.3f, %.3f }, %.2f, %.2f, %.2f, %.2f, {", Name.c_str(), M.Name.c_str(), M.Free() ? 1 : 0, M.bRound ? 1 : 0, M.Rest.X, M.Rest.Y, M.Rest.Z, At.X, At.Y, At.Z, M.TrainLo, M.TrainHi, M.LiftLo, M.LiftHi);
				for (size_t K = 0; K < M.Low.size();)
				{
					size_t To = K;
					while (To < M.Low.size() && std::fabs(M.Low[To] - M.Low[K]) < 0.005 && std::fabs(M.High[To] - M.High[K]) < 0.005) ++To;
					std::printf("%s { %zu, %.2f, %.2f }", K ? "," : "", To - K, M.Low[K], M.High[K]);
					K = To;
				}
				std::printf(" } },\n");
			}
		}
	}

	void Travels(const std::map<std::string, const Craft*>& Files, const std::vector<Craft>& Every)
	{
		std::printf("T3a the show's table of travels\n");
		int Mounts = 0, Off = 0;
		std::string First;
		for (const auto& Each : Files)
		{
			const std::string Name = LawNameOf(Each.first, Every);
			const std::vector<AirTurret::Placed>* const Has = AirTurret::LawsOf(Name);
			const std::vector<AirTurret::Mount>& Is = Each.second->Is.Mounts;
			bool bSame = Has && Has->size() == Is.size();
			for (size_t K = 0; bSame && K < Is.size(); ++K)
			{
				const AirTurret::Mount &A = Is[K], &B = (*Has)[K].Is;
				++Mounts;
				bSame = A.Name == B.Name && A.Free() == B.Free() && A.bRound == B.bRound && Between(A.Rest, B.Rest) < 0.02 && ((*Has)[K].At - (A.Middle - Each.second->Middle)).Length() < 0.002
					&& (A.LiftAxis - B.LiftAxis).Length() < 0.001 && (A.TrainAxis - B.TrainAxis).Length() < 0.001 && A.Low.size() == B.Low.size() && std::fabs(A.TrainLo - B.TrainLo) + std::fabs(A.TrainHi - B.TrainHi) < 0.02;
				for (size_t S = 0; bSame && S < A.Low.size(); ++S) bSame = std::fabs(A.Low[S] - B.Low[S]) < 0.02 && std::fabs(A.High[S] - B.High[S]) < 0.02;
			}
			if (!bSame && !Off++) First = Each.first;
		}
		Check(Off == 0 && Mounts == 50, "every gun position's travel in Battle/AirTurretLaws.h is its file's (else make it again: --laws)", std::to_string(Mounts) + " mounts" + (Off ? "; not " + First : ""));
		// (the hand guns their files shut in, AirTurret::HeldIn: the show gives them no law, so their gunners fire as with the
		// row off and they are drawn as modelled. By the files and by the table alike; a file that opens a canopy changes this
		// line, and is to)
		std::string Held, HeldTable;
		for (const auto& Each : Files)
		{
			const std::string Name = LawNameOf(Each.first, Every);
			for (const AirTurret::Mount& M : Each.second->Is.Mounts) if (AirTurret::HeldIn(M)) Held += (Held.empty() ? "" : ", ") + Name + " " + M.Name;
			if (const std::vector<AirTurret::Placed>* const Has = AirTurret::LawsOf(Name))
				for (const AirTurret::Placed& P : *Has) if (AirTurret::HeldIn(P.Is)) HeldTable += (HeldTable.empty() ? "" : ", ") + Name + " " + P.Is.Name;
		}
		Check(Held == "Kate flexgun.1, KateFine flexgun.1, Pe2 flexgun.1, Stuka flexgun.1, Val flexgun.1, ValFine flexgun.1" && HeldTable == Held, "the hand guns shut in by a canopy modelled closed, left as they are with the row off: a Kate's, a Pe-2's, a Stuka's and a Val's rear gun, by today's files and the finer alike, and no other", Held + (HeldTable == Held ? "" : "; by the table " + HeldTable));
	}

	void Flights(int Argc, char** Argv, const std::map<std::string, const Craft*>& Files)
	{
		std::printf("T3 the recordings\n");
		for (int K = 3; K < Argc; ++K)
		{
			std::string Text, Why;
			AirFeed::Recording Rec;
			if (!ReadText(Argv[K], Text) || !AirFeed::ReadRecording(Text, Rec, Why)) { Check(false, std::string(Argv[K]) + " reads", Why); continue; }
			// (a raid of carrier aircraft with the row flyPlanesFine on, as it ships: the Dauntless, the Kate and the Val have guns in
			// today's files and in the finer, each with its own law. The others with it off, as they always were here. With it on,
			// lancaster-day's own throw is under "the sky is no quieter" below, 31,454 gun-frames to 46,252 (found 22 December):
			// by chance, not by her finer file. Six throws each way gave 46,000 to 88,000 with the row flyGunsTurn off and 31,000
			// to 88,000 with it on, 94 in 100 on the average (82 in 100 over the five the check below flies); and with today's
			// file one throw in six was under the bar as well)
			const bool bCarrier = Text.find("\"SBD\"") != std::string::npos || Text.find("\"B5N\"") != std::string::npos || Text.find("\"D3A\"") != std::string::npos;
			AirShow::SetFinePlanes(bCarrier);
			std::printf("  %s, flown with the row flyPlanesFine %s\n", Rec.Key.c_str(), bCarrier ? "on" : "off");
			const Flown Off = Fly(Rec, false, Files), On = Fly(Rec, true, Files);
			char Said[640];
			// (the first frame in which a gunner's fire could move anything: a burst given him, or a round of his on the ground; and
			// an aircraft newly drawn into its box is put where no round on its way comes through it, Show::InStream: Bremen's first)
			long May = -1;
			for (size_t F = 0; F < std::min(Off.Film.size(), On.Film.size()) && May < 0; ++F)
				if (Off.Film[F].Given > 0 || On.Film[F].Given > 0 || Off.Film[F].Ground != On.Film[F].Ground) May = static_cast<long>(F);
			const long B = Apart(Off, On, true), Fi = Apart(Off, On, false), Parts = B < 0 ? Fi : Fi < 0 ? B : std::min(B, Fi);
			const bool bNew = Parts >= 0 && (Off.Film[static_cast<size_t>(Parts)].bNew || On.Film[static_cast<size_t>(Parts)].bNew);
			// (and a bomber lost with no burst to bring her down goes a frame later where her own gun had just fired, Show::Release:
			// fleet-us-1944's first, an SB2C whose gunner was firing with the row off and waiting for his gun to bear with it on)
			const bool bLate = Parts >= 0 && !bNew && !(May >= 0 && Parts >= May) && LateFall(Off, On, Parts);
			std::snprintf(Said, sizeof Said, "%ld frames; a gunner's burst or a round of his on the ground could first move one in %ld; the first anywhere else in %ld (-1: none)%s%s", Off.Frames, May, Parts, bNew ? ", one newly drawn then" : "",
				bLate ? ", one falling a frame later there for her own gun's fire" : "");
			Check(Off.Film.size() == On.Film.size() && (Parts < 0 || bNew || bLate || (May >= 0 && Parts >= May)), Rec.Key + ": every aircraft flies the same to the last bit on as off, until a gunner's burst, his rounds on the ground, one newly drawn clear of his rounds, or one whose fall waits a frame for her own gun", Said);
			Check(Off.Fell == On.Fell, Rec.Key + ": the same losses of the same groups, on as off", std::to_string(Off.Film.back().Down.size()) + " and " + std::to_string(On.Film.back().Down.size()) + " falling at the end");
			// (a raid all of whose gun positions are shut in by their canopies, AirTurret::HeldIn, has none told: Oahu's Kates and Vals)
			Check(Off.Lines == 0 && (On.Lines > 0) == (On.Lawful > 0), Rec.Key + ": no gun's line told with the row off; with it on, for every raid with a gun the show lays by a law", std::to_string(On.Lines) + " told with it on, " + std::to_string(On.Lawful) + " such gun positions flown");
			std::string Lost;
			long Else = 0;
			for (const auto& Each : On.LostOf) { Lost += " " + Each.first + " " + std::to_string(Each.second); if (Each.first != "He111") Else += Each.second; }
			Check(Else == 0, Rec.Key + ": every line belongs to a gun of the file she is drawn from (but the He 111's beam guns, which it has not)", std::to_string(On.Lost) + " without one" + Lost);
			const double N = std::max(1.0, static_cast<double>(On.Fired)) / 100.0;
			std::snprintf(Said, sizeof Said, "%ld mount-frames firing; the gun drawn over 3 degrees off its stream in %.2f in 100, over 10 in %.2f, over 30 in %.2f, the worst %.1f; the stream past its travel in %.2f; at most %ld gunners on one aircraft", On.Fired,
				static_cast<double>(On.Lag3) / N, static_cast<double>(On.Lag10) / N, static_cast<double>(On.Lag30) / N, On.Worst, static_cast<double>(On.Wide) / N, On.Most);
			// (bars set before the flight they judge: 2 in 100 over 10 degrees, none over 30, none past the travel, 22 December; then
			// drawn in to what was reached. Before a gunner waited for his gun: 11 to 67 in 100 over 10, 7 to 20 over 30)
			Check(On.Lag10 == 0 && On.Lag30 == 0 && On.Wide == 0 && static_cast<double>(On.Lag3) < 0.1 * N, Rec.Key + ": no stream leaves a gun not laid on it (over 3 degrees off in under 1 in 1,000, over 10 never, past its travel never)", Said);
			std::snprintf(Said, sizeof Said, "%ld gun-frames of gunners' streams, %ld with it off; %d bursts, %d; %d of %d losses to gunners seen struck by one, %d of %d", On.Streams, Off.Streams, On.Is.GunnerBursts, Off.Is.GunnerBursts, On.Is.GunnerKillsSeen, On.Is.GunnerKills, Off.Is.GunnerKillsSeen, Off.Is.GunnerKills);
			// (how much the gunners fire in one throw is chance: a fighter brought down a second sooner, and those behind him fly
			// other passes. The same raid with other dice for the show swings between a half and twice a throw, on as off. So a
			// throw under the bar is no verdict: it is flown four times more each way, and the five are judged together)
			long OnAll = On.Streams, OffAll = Off.Streams;
			if (5 * On.Streams < 4 * Off.Streams)
			{
				for (int Throw = 1; Throw <= 4; ++Throw)
				{
					OffAll += Fly(Rec, false, Files, 6000.0, 1e9, Throw).Streams;
					OnAll += Fly(Rec, true, Files, 6000.0, 1e9, Throw).Streams;
				}
				const std::string First = Said;
				std::snprintf(Said, sizeof Said, "%s; under four fifths in its own throw, so four more each way with other dice: %ld gun-frames in the five, %ld with it off", First.c_str(), OnAll, OffAll);
			}
			Check(5 * OnAll >= 4 * OffAll && On.Is.GunnerKillsSeen + 1 >= Off.Is.GunnerKillsSeen, Rec.Key + ": the sky is no quieter (four fifths of the streams at the least, in its own throw or else in five; and at most one gunners' kill fewer seen struck)", Said);
			if (K == 3)
			{
				// (nothing flown asks where the eye is, but the nearest guns the kit can draw, MostGuns, as ever: here not reached)
				const Flown Near = Fly(Rec, true, Files, 6000.0, 600.0);
				Check(Apart(On, Near, true) < 0 && Apart(On, Near, false) < 0 && Near.Streams == On.Streams && Near.Lines == On.Lines, Rec.Key + ": and none of it asks how near the eye is that watches (GunWatchEyeM)");
			}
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
		Check(Count(Battle, "S.GunsTurnOn == 1") == 2 && Count(Battle, "State->GunsTurnOn == 1") == 1 && Count(Battle, "if (bGuns)\n") == 2 && Count(Battle, "AirParts::TakeGuns(") == 1 && Count(Battle, "ShapeKey += TEXT(\"|guns\");") == 1, "off, no shape is keyed and none has its guns lifted out");
		Check(Count(Battle, "Made->bGuns = Near->Guns.Num() > 0;") == 1 && Count(Battle, "Gunned->bGuns && Gunned->bNear)") == 1 && Count(Battle, "\tTurnGuns(*Gunned") == 1 && Count(Battle, "GunSwung.Add(") == 1,
			"no section, no turning and no muzzle moved for a shape without them");
	}
}

int main(int Argc, char** Argv)
{
	const std::string First = Argc >= 3 ? Argv[1] : "";
	const bool bTable = First == "--table", bLaws = First == "--laws", bMeasure = First == "--measure";
	if (Argc < 3) return 2;
	const std::string Models = bTable || bLaws || bMeasure ? Argv[2] : Argv[1];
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
	std::map<std::string, const Craft*> ByName;
	for (const Craft& C : Every) ByName[C.Name] = &C;
	if (bLaws) { Laws(Every); return 0; }
	if (bMeasure) { Measure(Argc, Argv, ByName); return 0; }
	Files(Every);
	Check(Every.size() == 20 && ByName.count("B17Fine") && ByName.count("LancasterFine"), "twenty aircraft files with gunners (seventeen aircraft; the Dauntless, the Kate and the Val by today's file and the finer)", std::to_string(Every.size()));
	if (ByName.count("B17Fine") && ByName.count("LancasterFine")) Laying(*ByName["B17Fine"], *ByName["LancasterFine"]);
	Travels(ByName, Every);
	Flights(Argc, Argv, ByName);
	Scene(Argv[2]);
	std::printf("%d failed\n", Bad);
	return Bad ? 1 : 0;
}
