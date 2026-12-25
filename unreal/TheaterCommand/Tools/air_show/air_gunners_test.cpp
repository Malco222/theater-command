// The gunners of the aircraft the shipped recordings do not fly (release 2 pass 4, 22 December 2026; AIR-SCENE.md item
// 110): the three recordings of Content/Data/AirBattles fly B-17s and carrier aircraft only, and a campaign flies each
// country's own bombers.
//
// - Each gunner's window stands where the aircraft's file has his gun (its sockets less the middle of its near shape's
//   box), so his tracers leave his own gun: the Lancaster's mid-upper turret, the plain bomber's dorsal turret, the
//   Nell's two dorsal guns, the Betty's dorsal blister, the Wellington's beam windows, the Stuka's rear gun.
// - A turret that turns all the way round (its arc 0 to 360) bears on the fighters about it and fires: read as an arc of
//   nothing, the Lancaster's mid-upper and the Nell's dorsal turret never fired a round. Flown over a day raid by
//   Lancasters, with the rows as shipped, and over the same raid flown by Nells.
// - Dive bombers in a long line each take their dive down to 600 m before the bomb goes, and leave low: a strike by
//   Helldivers on carriers, one model to an aircraft (data/fleet-us-1944.json).
// - With the Battle rules card's "Gunners' fire true to their guns" on (flyGunTrue, AirShow::Show::SetGunTrue; item 111):
//   every gun of every bomber the scene knows stands where her file has it, and her fuselage at its height in the
//   file; in flight every tracer leaves a gun of the file, never a window; a carrier aircraft fires from her rear gun
//   alone, and aft; and no gunner swings his gun faster than he lays it. Off, as before.
//
//   air_gunners_test <Content/Models> <lancaster-day.json> <fleet-us-1944.json> [<recording.json> ...]
//   (each further recording: flown with the row on, its tracers and its gunners' lines measured as the two before are)
//   air_gunners_test --table <Content/Models>   the windows off and on against the files, as a table
//   air_gunners_test --swing <recording.json> ...   each flown with the row off and on: the gunners' lines, no checks

#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"
#include "Battle/ShipGuns.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace
{
	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s  %s: %s\n", bOk ? "ok  " : "FAIL", What.c_str(), Detail.c_str());
		if (!bOk) ++Bad;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		Out.assign(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
		return true;
	}

	struct Seat
	{
		const char* Model;  // as the battle names it
		const char* File;   // the file with the sockets
		const char* Window;
		std::vector<std::string> Sockets; // his guns: the window is their middle
	};

	/** A file's sockets' middle, less the middle of its near shape's box. */
	bool Middle(const AirFeed::Json& J, const std::vector<std::string>& Names, AirShow::Vec& Out)
	{
		const std::vector<AirFeed::Json>& P = J["near"]["points"].Items;
		if (P.size() < 3) return false;
		double Lo[3] = { 1e9, 1e9, 1e9 }, Hi[3] = { -1e9, -1e9, -1e9 };
		for (size_t K = 0; K < P.size(); ++K)
		{
			Lo[K % 3] = std::min(Lo[K % 3], P[K].Num());
			Hi[K % 3] = std::max(Hi[K % 3], P[K].Num());
		}
		double Sum[3] = { 0.0, 0.0, 0.0 };
		for (const std::string& Name : Names)
		{
			const AirFeed::Json* At = nullptr;
			for (const AirFeed::Json& Socket : J["sockets"].Items)
				if (Socket["name"].Str("") == Name) At = &Socket["at"];
			if (!At || At->Count() < 3) return false;
			for (size_t I = 0; I < 3; ++I) Sum[I] += At->At(I).Num() / static_cast<double>(Names.size());
		}
		Out = AirShow::Vec(Sum[0] - 0.5 * (Lo[0] + Hi[0]), Sum[1] - 0.5 * (Lo[1] + Hi[1]), Sum[2] - 0.5 * (Lo[2] + Hi[2]));
		return true;
	}

	/** What a flight's gunners' tracers did. */
	struct Fire
	{
		AirShow::Checks Is;
		long Streams = 0, Off = 0, Ahead = 0; // a gun's frames of fire; those leaving more than 0.1 m from every gun of her file; a rear gunner's going ahead of her beam
		long Wrong = 0;                       // a B-17's top turret firing down, her ball turret up, or her chin turret aft, by more than 15 degrees
		double Worst = 0.0;                   // the farthest one left from the nearest gun of her file, metres
		long Lines = 0, Fast = 0;             // a gun's turns from a frame to the next; those over 55 degrees a second
		double Swing99 = 0.0;
	};

	/** The raid flown as the game ships it: which windows had a fighter in their arc, and which fired; and where each
	 * tracer left from, in her own frame, against her file's guns, and how fast each gun's line turned. */
	Fire Fly(const AirFeed::Recording& Rec, bool bTrue)
	{
		Fire Out;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetGunTrue(bTrue);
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
		auto Next = [&]()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships);
		};
		Next();
		if (Taken < Rec.Views.size()) Next();
		double T = Rec.Views.front().Head.T;
		const double End = Rec.Views.back().Head.T;
		std::map<int, std::pair<double, AirShow::Vec>> Was;
		std::map<std::string, AirShow::Shape> Shapes;
		std::vector<double> Swings;
		while (T < End - 1e-9)
		{
			T = std::min(End, T + 1.0 / 60.0);
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) Next();
			Show.Advance(T);
			std::map<int, const AirShow::PlaneOut*> ByKey;
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind != AirShow::FxKind::Gun || E.Key % 64 < 32 || ShipGuns::IsStream(E.Key)) continue;
				if (ByKey.empty()) for (const AirShow::PlaneOut& P : Show.Planes()) ByKey[P.Key] = &P;
				const auto Its = ByKey.find(E.Key / 64);
				if (Its == ByKey.end() || Its->second->bFighter) continue;
				const AirShow::PlaneOut& P = *Its->second;
				const AirShow::Vec Way = (E.Aim - E.At).Unit();
				const double Now = Show.AirNow();
				const auto Had = Was.find(E.Key);
				if (Had != Was.end() && Now > Had->second.first && Now - Had->second.first < 0.1)
					Swings.push_back(std::acos(std::max(-1.0, std::min(1.0, Way.Dot(Had->second.second)))) * 57.29577951308232 / (Now - Had->second.first));
				Was[E.Key] = { Now, Way };
				auto Form = Shapes.find(P.Model);
				if (Form == Shapes.end())
				{
					Form = Shapes.emplace(P.Model, AirShow::ShapeOf(P.Model, false)).first;
					AirShow::LayTrueGuns(Form->second, P.Model);
				}
				// (into her own frame as she is drawn: forward, right, up)
				const double Rad = 3.14159265358979323846 / 180.0, H = P.Heading * Rad, G = P.Pitch * Rad, Bk = P.Bank * Rad;
				const AirShow::Vec Fore(std::sin(H) * std::cos(G), std::cos(H) * std::cos(G), std::sin(G)), R0(std::cos(H), -std::sin(H), 0.0), U0 = R0.Cross(Fore);
				const AirShow::Vec Right = R0 * std::cos(Bk) - U0 * std::sin(Bk), Up = U0 * std::cos(Bk) + R0 * std::sin(Bk), D = E.At - P.At;
				const AirShow::Vec Here(D.Dot(Fore), D.Dot(Right), D.Dot(Up));
				double Least = 1e9;
				std::string From;
				for (const auto& Gun : Form->second.Guns)
				{
					const double Away = (Gun.second - Here).Length();
					if (Away < Least) { Least = Away; From = Gun.first; }
				}
				if (P.Model == "B17" && Least < 0.1)
				{
					const double Rise = Way.Dot(Up);
					Out.Wrong += ((From == "turret.3" || From == "turret.4") && Rise < -0.26) || ((From == "turret.5" || From == "turret.6") && Rise > 0.26)
						|| ((From == "turret.1" || From == "turret.2") && Way.Dot(Fore) < -0.26) ? 1 : 0;
				}
				// (the He 111's beam guns are not in her file: at the glass in her sides)
				if (P.Model == "He111") for (const char* Side : { "waistL", "waistR" }) Least = std::min(Least, (Form->second.Stations.at(Side) - Here).Length());
				Out.Streams++;
				Out.Off += Least > 0.1 ? 1 : 0;
				Out.Worst = std::max(Out.Worst, Least);
				if (AirShow::RearGunOnly(P.Model) && Way.Dot(Fore) > 0.1) Out.Ahead++;
			}
			Show.Effects.clear();
		}
		std::sort(Swings.begin(), Swings.end());
		Out.Lines = static_cast<long>(Swings.size());
		Out.Fast = static_cast<long>(Swings.end() - std::upper_bound(Swings.begin(), Swings.end(), 55.0));
		if (!Swings.empty()) Out.Swing99 = Swings[std::min(Swings.size() - 1, static_cast<size_t>(0.99 * static_cast<double>(Swings.size())))];
		Out.Is = Show.Checked();
		return Out;
	}

	std::string Said(const Fire& F)
	{
		char Line[320];
		std::snprintf(Line, sizeof Line, "%ld of %ld lines over 55 deg/s (%.2f in 100), 99 in 100 at %.1f; %ld steps held for it; losses to guns of every kind %d, unseen %d", F.Fast, F.Lines,
			F.Lines ? 100.0 * static_cast<double>(F.Fast) / static_cast<double>(F.Lines) : 0.0, F.Swing99, F.Is.SwingHolds, F.Is.ToGuns, F.Is.ToGunsUnseen);
		return Line;
	}

	void TrueFire(const std::string& Who, const Fire& F)
	{
		char Line[200];
		std::snprintf(Line, sizeof Line, "%ld of %ld gun-frames off, the worst %.2f m", F.Off, F.Streams, F.Worst);
		Check(F.Streams > 0 && F.Off == 0, Who + ": with the row on, every tracer leaves a gun of her file (0.1 m)", Line);
		Check(F.Wrong == 0, Who + ": no B-17's turret fires where it cannot look (top down, ball up, chin aft)", std::to_string(F.Wrong) + " gun-frames");
		Check(F.Ahead == 0, Who + ": no rear gunner fires ahead of her beam", std::to_string(F.Ahead) + " gun-frames");
		Check(F.Lines > 0 && F.Fast * 200 <= F.Lines, Who + ": no gunner swings his gun faster than he lays it (at most 1 line in 200)", Said(F));
	}

	/** An aircraft of the battle, the file the scene draws her from, and the windows she mans with the row on, each with
	 * the sockets of the guns in it. */
	struct Armed
	{
		const char* Model;
		const char* File;
		std::vector<std::pair<const char*, std::vector<std::string>>> Windows;
	};
	const std::vector<Armed>& Arms()
	{
		static const std::vector<Armed> Every = {
			{ "B17", "B17Fine", { { "nose", { "turret.7" } }, { "chin", { "turret.8" } }, { "top", { "turret.3", "turret.4" } }, { "ball", { "turret.5", "turret.6" } }, { "radio", { "turret.11" } },
				{ "waistR", { "turret.9" } }, { "waistL", { "turret.10" } }, { "tail", { "turret.12", "turret.13" } } } },
			{ "Lancaster", "LancasterFine", { { "nose", { "turret.1", "turret.2" } }, { "top", { "turret.3", "turret.4" } }, { "tail", { "turret.5", "turret.6", "turret.7", "turret.8" } } } },
			{ "He111", "He111Fine", { { "nose", { "turret.1" } }, { "radio", { "turret.2" } }, { "ball", { "turret.3" } }, { "chin", { "turret.4" } } } },
			{ "Betty", "Betty", { { "nose", { "turret.1" } }, { "radio", { "turret.2" } }, { "waistR", { "turret.3" } }, { "waistL", { "turret.4" } }, { "tail", { "turret.5" } } } },
			{ "Nell", "Nell", { { "top", { "turret.1" } }, { "radio", { "turret.2" } }, { "waistR", { "turret.3" } }, { "waistL", { "turret.4" } } } },
			{ "Wellington", "Wellington", { { "nose", { "turret.1", "turret.2" } }, { "tail", { "turret.3", "turret.4" } }, { "waistR", { "turret.5" } }, { "waistL", { "turret.6" } } } },
			{ "Pe2", "Pe2", { { "radio", { "turret.1" } }, { "ball", { "turret.2" } } } },
			{ "LeO451", "LeO451", { { "radio", { "turret.1" } }, { "ball", { "turret.2" } } } },
			{ "Blenheim", "Blenheim", { { "top", { "turret.1", "turret.2" } } } },
			{ "SM79", "SM79", { { "radio", { "turret.2" } }, { "ball", { "turret.3" } }, { "waistR", { "turret.4" } }, { "waistL", { "turret.5" } } } },
			{ "B5N", "Kate", { { "top", { "turret.1" } } } },
			{ "D3A", "Val", { { "top", { "turret.1" } } } },
			{ "SBD", "Dauntless", { { "top", { "turret.1", "turret.2" } } } },
			// (and by their finer files, the row flyPlanesFine on)
			{ "B5N", "KateFine", { { "top", { "turret.1" } } } },
			{ "D3A", "ValFine", { { "top", { "turret.1" } } } },
			{ "SBD", "DauntlessFine", { { "top", { "turret.1", "turret.2" } } } },
			{ "TBD", "Devastator", { { "top", { "turret.1" } } } },
			{ "Stuka", "StukaFine", { { "top", { "turret.1" } } } },
			{ "Sturmovik", "SturmovikFine", { { "top", { "turret.1" } } } },
			{ "Bomber:POL", "BomberFine", { { "nose", { "turret.1" } }, { "top", { "turret.2" } } } },
			// (drawn from the plain bomber's file, to their own span)
			{ "TBF", "BomberFine", { { "top", { "turret.2" } } } },
			{ "SB2C", "BomberFine", { { "top", { "turret.2" } } } },
			{ "B6N", "BomberFine", { { "top", { "turret.2" } } } },
			{ "D4Y", "BomberFine", { { "top", { "turret.2" } } } },
			{ "Skua", "BomberFine", { { "top", { "turret.2" } } } },
			{ "Swordfish", "BomberFine", { { "top", { "turret.2" } } } },
			{ "Barracuda", "BomberFine", { { "top", { "turret.2" } } } },
			{ "Dive:ITA", "BomberFine", { { "top", { "turret.2" } } } },
			{ "Torpedo:ITA", "BomberFine", { { "top", { "turret.2" } } } },
		};
		return Every;
	}

	/** Her fuselage's middle height from the middle of her box, by her file: half way between its top and its keel, at the
	 * median of cuts across her from the tail of the wing to the nose. */
	double HullOf(const AirFeed::Json& J)
	{
		const std::vector<AirFeed::Json>& P = J["near"]["points"].Items;
		const std::vector<AirFeed::Json>& Tri = J["near"]["triangles"].Items;
		double Lo[3] = { 1e9, 1e9, 1e9 }, Hi[3] = { -1e9, -1e9, -1e9 };
		for (size_t K = 0; K < P.size(); ++K)
		{
			Lo[K % 3] = std::min(Lo[K % 3], P[K].Num());
			Hi[K % 3] = std::max(Hi[K % 3], P[K].Num());
		}
		std::vector<double> Mids;
		for (const double Cut : { -0.10, -0.05, 0.0, 0.05, 0.10, 0.15, 0.20 })
		{
			const double X = 0.5 * (Lo[0] + Hi[0]) + Cut * (Hi[0] - Lo[0]);
			double Low = 1e9, High = -1e9;
			for (size_t K = 0; K < Tri.size(); ++K)
			{
				const size_t A = static_cast<size_t>(Tri[K].Num()) * 3, B = static_cast<size_t>(Tri[K % 3 == 2 ? K - 2 : K + 1].Num()) * 3;
				const double Xa = P[A].Num() - X, Xb = P[B].Num() - X;
				if (Xa * Xb >= 0.0) continue;
				const double At = Xa / (Xa - Xb), Y = P[A + 1].Num() + (P[B + 1].Num() - P[A + 1].Num()) * At, Z = P[A + 2].Num() + (P[B + 2].Num() - P[A + 2].Num()) * At;
				if (std::fabs(Y) > 0.3) continue;
				Low = std::min(Low, Z);
				High = std::max(High, Z);
			}
			if (High > Low) Mids.push_back(0.5 * (Low + High) - 0.5 * (Lo[2] + Hi[2]));
		}
		if (Mids.empty()) return 1e9;
		std::sort(Mids.begin(), Mids.end());
		return Mids[Mids.size() / 2];
	}

	/** Every window of every aircraft against her file, the row off and on. */
	void Windows(const std::string& Models, bool bTable)
	{
		std::map<std::string, AirFeed::Json> Files;
		if (bTable) std::printf("aircraft | file | window | metres off, row off | row on\n");
		for (const Armed& Each : Arms())
		{
			if (!Files.count(Each.File))
			{
				std::string Text, Error;
				AirFeed::Json Read;
				if (!ReadText(Models + "/" + Each.File + ".json", Text) || !AirFeed::Parse(Text, Read, Error))
				{
					Check(false, std::string(Each.File) + ".json read", Error);
					continue;
				}
				Files[Each.File] = Read;
			}
			const AirFeed::Json& J = Files[Each.File];
			const std::string Whose = Each.File;
			AirShow::SetFinePlanes(Whose == "KateFine" || Whose == "ValFine" || Whose == "DauntlessFine");
			const AirShow::Shape Off = AirShow::ShapeOf(Each.Model, false);
			AirShow::Shape On = Off;
			AirShow::LayTrueGuns(On, Each.Model);
			AirShow::SetFinePlanes(false);
			const bool bOwn = std::string(Each.File) != "BomberFine" || std::string(Each.Model).rfind("Bomber", 0) == 0;
			const double Fit = bOwn ? 1.0 : Off.Span / 19.8; // (AAirBattle::ShapeFor: a stand-in to the battle's span)
			double Worst = 0.0, WorstOff = 0.0, WorstGun = 0.0;
			for (const auto& Window : Each.Windows)
			{
				AirShow::Vec Gun;
				const bool bSockets = Middle(J, Window.second, Gun);
				Gun = Gun * Fit;
				const auto Was = Off.Stations.find(Window.first);
				const auto Is = std::as_const(On).Stations.find(Window.first);
				const double From = bSockets && Was != Off.Stations.end() ? (Was->second - Gun).Length() : 1e9, To = bSockets && Is != On.Stations.end() ? (Is->second - Gun).Length() : 1e9;
				if (bTable) std::printf("%s | %s | %s | %.2f | %.2f\n", Each.Model, Each.File, Window.first, From, To);
				Worst = std::max(Worst, To);
				WorstOff = std::max(WorstOff, From);
				// (and each muzzle in it its own)
				for (const std::string& Socket : Window.second)
				{
					AirShow::Vec One;
					const auto Has = On.Guns.find(Socket);
					WorstGun = std::max(WorstGun, Middle(J, { Socket }, One) && Has != On.Guns.end() ? (Has->second - One * Fit).Length() : 1e9);
				}
			}
			// (an aircraft whose file has guns no window of hers takes: a gun with nobody to fire it, as a fixed one or a G's chin)
			char Line[200];
			std::snprintf(Line, sizeof Line, "%.2f m the farthest window, %.2f m the farthest muzzle (at most 0.02; %.2f m with the row off)", Worst, WorstGun, WorstOff);
			Check(Worst <= 0.02 && WorstGun <= 0.02, std::string(Each.Model) + " (" + Each.File + ".json), the row on", Line);
			const double Hull = HullOf(J) * Fit;
			std::snprintf(Line, sizeof Line, "%.2f m from the middle of her box; %.2f by her file (at most 0.15 apart)", On.HullZ, Hull);
			Check(std::fabs(On.HullZ - Hull) <= 0.15, std::string(Each.Model) + "'s fuselage where her file has it", Line);
			if (AirShow::RearGunOnly(Each.Model))
			{
				std::string Others;
				for (const auto& Pair : On.Stations) if (Pair.first != "top" && Pair.first != "cockpit") Others += " " + Pair.first;
				Check(Others.empty() && On.bRearGun, std::string(Each.Model) + " has her rear gunner alone", Others.empty() ? "no other window" : Others);
			}
		}
	}

	void Turrets(const std::string& Who, const AirShow::Checks& Is, const std::vector<std::string>& Want)
	{
		std::string Line;
		bool bAll = true;
		for (const std::string& Window : Want)
		{
			const auto Sees = Is.GunnerSees.find(Window);
			const auto Fires = Is.GunnerFires.find(Window);
			const long Bursts = Fires == Is.GunnerFires.end() ? 0 : Fires->second;
			Line += (Line.empty() ? "" : ", ") + Window + " " + std::to_string(Sees == Is.GunnerSees.end() ? 0 : Sees->second) + " steps with a fighter in his arc, " + std::to_string(Bursts) + " bursts";
			bAll = bAll && Bursts > 0;
		}
		Check(bAll, Who + ": every one of her gunners has fighters in his arc and fires", Line);
		std::string Others;
		for (const auto& Pair : Is.GunnerSees)
			if (std::find(Want.begin(), Want.end(), Pair.first) == Want.end()) Others += " " + Pair.first;
		Check(Others.empty(), Who + ": no gunner at a window she has not", Others.empty() ? "none" : Others);
	}
}

int main(int Argc, char** Argv)
{
	if (Argc >= 3 && std::string(Argv[1]) == "--table")
	{
		Windows(Argv[2], true);
		return Bad == 0 ? 0 : 1;
	}
	if (Argc >= 3 && std::string(Argv[1]) == "--swing")
	{
		for (int K = 2; K < Argc; ++K)
		{
			std::string Text, Error;
			AirFeed::Recording Rec;
			if (!ReadText(Argv[K], Text) || !AirFeed::ReadRecording(Text, Rec, Error)) return 1;
			for (const bool bTrue : { false, true })
			{
				const Fire F = Fly(Rec, bTrue);
				std::printf("%s row %s: %s; %ld of %ld gun-frames off her guns, worst %.2f m\n", Argv[K], bTrue ? "on" : "off", Said(F).c_str(), F.Off, F.Streams, F.Worst);
				std::printf("    %ld stream steps, %ld held (%ld for a friend in the line), %ld laid wide, %ld ended short\n", F.Is.StreamSteps, F.Is.HeldSteps, F.Is.GunLineSteps, F.Is.WideSteps, F.Is.ShortSteps);
				for (const auto& Pair : F.Is.GunnerSees)
				{
					const auto Fires = F.Is.GunnerFires.find(Pair.first);
					std::printf("    %s: %ld steps with a fighter in his arc, %ld bursts\n", Pair.first.c_str(), static_cast<long>(Pair.second), Fires == F.Is.GunnerFires.end() ? 0L : static_cast<long>(Fires->second));
				}
			}
		}
		return 0;
	}
	if (Argc < 4)
	{
		std::fprintf(stderr, "usage: air_gunners_test <Content/Models> <lancaster-day.json> <fleet-us-1944.json> [<recording.json> ...]\n       air_gunners_test --table <Content/Models>\n       air_gunners_test --swing <recording.json> ...\n");
		return 2;
	}
	const std::string Models = Argv[1];
	const std::vector<Seat> Seats = {
		{ "Lancaster", "LancasterFine", "top", { "turret.3", "turret.4" } },
		{ "Bomber:POL", "BomberFine", "top", { "turret.2" } },
		{ "Nell", "Nell", "top", { "turret.1" } },
		{ "Nell", "Nell", "radio", { "turret.2" } },
		{ "Betty", "Betty", "radio", { "turret.2" } },
		{ "Wellington", "Wellington", "waistR", { "turret.5" } },
		{ "Wellington", "Wellington", "waistL", { "turret.6" } },
		{ "Stuka", "StukaFine", "top", { "turret.1" } },
	};
	std::printf("Each gunner's window at his own gun\n");
	std::string Held;
	AirFeed::Json J;
	for (const Seat& Each : Seats)
	{
		std::string Text, Error;
		if (Held != Each.File)
		{
			J = AirFeed::Json();
			if (!ReadText(Models + "/" + Each.File + ".json", Text) || !AirFeed::Parse(Text, J, Error))
			{
				Check(false, std::string(Each.File) + ".json read", Error);
				continue;
			}
			Held = Each.File;
		}
		AirShow::Vec Gun;
		const bool bSockets = Middle(J, Each.Sockets, Gun);
		const AirShow::Shape Is = AirShow::ShapeOf(Each.Model, false);
		const auto At = Is.Stations.find(Each.Window);
		const double Off = bSockets && At != Is.Stations.end() ? (At->second - Gun).Length() : 1e9;
		char Line[96];
		std::snprintf(Line, sizeof Line, "%.2f m from his gun (at most 0.05)", Off);
		Check(Off <= 0.05, std::string(Each.Model) + "'s " + Each.Window, Line);
	}

	std::printf("With \"Gunners' fire true to their guns\" on, every gun where her file has it\n");
	Windows(Models, false);

	std::printf("Turrets that turn all the way round\n");
	std::string Text, Error;
	AirFeed::Recording Rec;
	if (!ReadText(Argv[2], Text) || !AirFeed::ReadRecording(Text, Rec, Error))
	{
		Check(false, "the Lancasters' raid read", Error);
		return 1;
	}
	// (the nose, the mid-upper and the tail: the windows her loadout of the recording mans)
	Turrets("Lancaster", Fly(Rec, false).Is, { "nose", "top", "tail" });
	const Fire LancasterOn = Fly(Rec, true);
	Turrets("Lancaster, the row on", LancasterOn.Is, { "nose", "top", "tail" });
	TrueFire("Lancaster", LancasterOn);

	// The same raid flown by Nells, with the G3M2's guns (src/battle/air/guns.ts): a 20 mm at the back of her dorsal, a
	// machine gun in the turret ahead of it that turns all the way round, and one at each side blister.
	auto Hand = [](const char* Kind, const char* Socket, double Rate, double Mv, double Yaw0, double Yaw1, double Pitch0, double Pitch1)
	{
		AirShow::Gun G;
		G.Kind = Kind;
		G.Mount = "hand";
		G.At = { Socket };
		G.Rate = Rate;
		G.Mv = Mv;
		G.bArc = true;
		G.Yaw0 = Yaw0;
		G.Yaw1 = Yaw1;
		G.Pitch0 = Pitch0;
		G.Pitch1 = Pitch1;
		return G;
	};
	AirFeed::Recording Nells = Rec;
	std::string Nation;
	for (AirFeed::Frame& F : Nells.Views)
		for (AirShow::Group& G : F.Groups)
			if (!G.bFighter)
			{
				G.Model = "Nell";
				Nation = G.Nation;
			}
	AirShow::Loadout Guns;
	Guns.Guns = { Hand("cannon20", "turret.2", 520.0, 600.0, 110.0, 250.0, 0.0, 70.0), Hand("rifle", "turret.1", 750.0, 745.0, 0.0, 360.0, 0.0, 70.0),
		Hand("rifle", "turret.3", 750.0, 745.0, 30.0, 150.0, -40.0, 50.0), Hand("rifle", "turret.4", 750.0, 745.0, 210.0, 330.0, -40.0, 50.0) };
	Nells.Board.Guns[Nation + ":bmr"] = Guns;
	Turrets("Nell", Fly(Nells, false).Is, { "radio", "top", "waistL", "waistR" });
	const Fire NellOn = Fly(Nells, true);
	Turrets("Nell, the row on", NellOn.Is, { "radio", "top", "waistL", "waistR" });
	TrueFire("Nell", NellOn);

	std::printf("Dive bombers in a long line\n");
	AirFeed::Recording Strike;
	if (!ReadText(Argv[3], Text) || !AirFeed::ReadRecording(Text, Strike, Error)) Check(false, "the Helldivers' strike read", Error);
	else
	{
		const double High = Fly(Strike, false).Is.LeftLowMost;
		char Line[96];
		std::snprintf(Line, sizeof Line, "%.0f m the highest one flew after her dive (at most 500; none 0)", High);
		Check(High > 0.0 && High <= 500.0, "each dives to 600 m before her bomb goes, and leaves low", Line);
		TrueFire("Helldivers and Avengers", Fly(Strike, true));
	}
	for (int K = 4; K < Argc; ++K)
	{
		const std::string File = Argv[K], Name = File.substr(File.find_last_of('/') + 1);
		AirFeed::Recording More;
		if (!ReadText(File, Text) || !AirFeed::ReadRecording(Text, More, Error)) Check(false, Name + " read", Error);
		else TrueFire(Name, Fly(More, true));
	}

	std::printf(Bad == 0 ? "ALL CHECKS PASSED\n" : "SOME CHECKS FAILED\n");
	return Bad == 0 ? 0 : 1;
}
