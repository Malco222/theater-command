// A dead engine burns off its oil and is done (release 2, 25 December 2026; AirShow::Show::SetEngineSpent, AIR-SCENE.md
// item 175). Brian, 25 December: "once an engine is out an done shouldnt it eventually stop smoking?", "the propeller will
// stop". Before it a dead engine's thin dark streak never cleared, and one that windmilled poured heavy smoke all the way
// home with its airscrew turning. This flies raids at the player's pace with it off and on and holds:
//
// S1 off, a show never told of it and one told it is off are the same in every aircraft and effect, and nothing seizes;
// S2 on, every aircraft flies as before and dies as before, and every effect but the smoke of dead engines is the same:
//    the same hits on the same aircraft, the same falls and the same bombs;
// S3 on, a bomber of two engines or more with a dead one that does not burn smokes for a while, thins ("spent") and stops
//    in the seconds asked; off, she trails to the end;
// S4 a fire nobody has put out burns on, on as off;
// S5 an airscrew that windmills seizes when asked and not before: hidden, then its blades seen turning slower and slower,
//    then still; a feathered one runs down as it did;
//    an engine that died stays dead when a second one follows it;
// S6 an aircraft of one engine, only hit, smokes on as before;
// S7 the Unreal side's lines, read from their source.
//
//   air_engine_spent_test <Source/TheaterCommand> <recording.json> ...    the checks
//   air_engine_spent_test --table <recording.json> ...                    the figures, off and on, no checks

#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{
	/** The player's own pace (the row airRealPace), drawn at 30 frames a second. */
	const double Pace = 0.5, Fps = 30.0;

	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s  %s: %s\n", bOk ? "ok  " : "FAIL", What.c_str(), Detail.c_str());
		if (!bOk) ++Bad;
	}

	std::string Say(const char* Form, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Line[320];
		std::snprintf(Line, sizeof Line, Form, A, B, C, D);
		return Line;
	}

	bool ReadText(const std::string& Path, std::string& Text)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		Text.assign((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		return true;
	}

	size_t Count(const std::string& In, const std::string& What)
	{
		size_t N = 0;
		for (size_t At = In.find(What); At != std::string::npos; At = In.find(What, At + What.size())) ++N;
		return N;
	}

	struct Hash
	{
		std::uint64_t H = 1469598103934665603ull;
		void Take(double V)
		{
			unsigned char Bytes[sizeof V];
			std::memcpy(Bytes, &V, sizeof V);
			for (const unsigned char B : Bytes) H = (H ^ B) * 1099511628211ull;
		}
		void Take(const std::string& S) { for (const char C : S) H = (H ^ static_cast<unsigned char>(C)) * 1099511628211ull; }
	};

	/** One aircraft's dead engine from its death on, as it was drawn. */
	struct Engine
	{
		std::string Model;
		int Engines = 0;
		std::vector<int> Which;  // the dead ones, as last told
		double DiedAt = 0.0, SmokesFrom = 0.0, FireOutAt = -1.0, SpentAt = -1.0, StoppedAt = -1.0, SeizedAt = -1.0, LastAt = 0.0;
		bool bFire = false;      // it burns now
		bool bEverFire = false;
		bool bFell = false;
		bool bTrails = false;    // it has a trail now
		bool bWind = false;      // told as windmilling as it died
		bool bAgain = false;     // the second of hers to die: its airscrew is not judged
		double Turned = -2.0;    // its airscrew the frame before (PlaneOut::DeadTurned)
		bool bHid = false, bTurning = false, bBack = false;
		int Still = 0;
	};

	struct Flown
	{
		Hash Flight, Others, All;
		std::map<int, Engine> Dead;
		int Seized = 0, BurntOff = 0, SeizedTooSoon = 0;
		int CameBack = 0;                // dead engines that ran again
		int AllDead = 0;                 // frames an aircraft of two engines or more was told every one of them dead
	};

	enum class As { Untold, Off, On };

	Flown Fly(const AirFeed::Recording& Rec, As How)
	{
		Flown Out;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetBoxKeep(true);
		Show.SetNoStall(true);
		Show.SetGunTrue(true);
		Show.SetHitRun(true);
		Show.SetGoHome(true);
		Show.SetTightBox(true);
		Show.SetBoxClose(true);
		Show.SetStragFall(true);
		Show.SetEscortOver(true);
		Show.SetBombRun(true);
		Show.SetBoxApart(true);
		Show.SetFlakHits(true);
		Show.SetFallLooks(true);
		Show.SetShipFlak(true);
		Show.SetPressOn(true);
		Show.SetPassFire(true);
		Show.SetEngineOut(true);
		if (How != As::Untold) Show.SetEngineSpent(How == As::On);
		const std::shared_ptr<const AirGround::BoardLand> Land =
			Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
		size_t Taken = 0;
		auto Next = [&]()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
		};
		Next();
		const double Scale = std::max(0.1, Rec.Board.Scale), Real = 1.0 / Fps, Step = Real * Pace / Scale;
		double T = Rec.Views.front().Head.T;
		const double End = Rec.Views.back().Head.T;
		double FirstHit = 1e18;
		for (const AirFeed::Frame& F : Rec.Views)
			for (const auto& Ev : F.Events)
				if (Ev.What == "air:straggle" || Ev.What == "air:hit") FirstHit = std::min(FirstHit, F.Head.T);
		std::map<int, AirShow::Shape> Shapes;
		std::map<int, bool> HasDead;
		std::map<int, std::string> Laid; // each aircraft's own trail now, by its key
		while (T < End - 1e-9)
		{
			T = std::min(End, T + (T < FirstHit - 5.0 ? 10.0 * Real / Scale : Step));
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) Next();
			Show.Advance(T);
			const double Air = Show.AirNow();
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				for (const double V : { static_cast<double>(P.Key), P.At.X, P.At.Y, P.At.Z, P.Heading, P.Pitch, P.Bank, P.bFalling ? 1.0 : 0.0 }) Out.Flight.Take(V);
				if (!P.DeadEngines.empty()) HasDead[P.Key] = true; // (and when she is down: her trail is stopped then)
			}
			for (const AirShow::Fx& E : Show.Effects)
			{
				const bool bTrail = E.Kind == AirShow::FxKind::TrailStart || E.Kind == AirShow::FxKind::TrailMove || E.Kind == AirShow::FxKind::TrailStop;
				Hash One;
				for (const double V : { static_cast<double>(E.Kind), static_cast<double>(E.Key), E.At.X, E.At.Y, E.At.Z, E.Tof, E.Size }) One.Take(V);
				One.Take(E.What);
				Out.All.Take(static_cast<double>(One.H >> 12));
				const int Whose = E.Key / 8, Which = E.Key % 8;
				if (!(bTrail && (Which == 1 || Which == 7) && HasDead.count(Whose))) Out.Others.Take(static_cast<double>(One.H >> 12));
				if (bTrail && Which == 1)
				{
					if (E.Kind == AirShow::FxKind::TrailStart) Laid[Whose] = E.What;
					else if (E.Kind == AirShow::FxKind::TrailStop) Laid.erase(Whose);
				}
			}
			Show.Effects.clear();
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (P.bFighter || P.DeadEngines.empty()) continue;
				if (!Shapes.count(P.Key)) Shapes[P.Key] = AirShow::ShapeOf(P.Model, P.bFighter);
				auto Found = Out.Dead.find(P.Key);
				if (Found == Out.Dead.end())
				{
					Engine N;
					N.Model = P.Model;
					N.Engines = static_cast<int>(Shapes[P.Key].Engines.size());
					N.DiedAt = N.SmokesFrom = Air;
					N.bWind = !P.bFeathered;
					Found = Out.Dead.emplace(P.Key, N).first;
				}
				Engine& M = Found->second;
				for (const int Was : M.Which)
				{
					if (std::find(P.DeadEngines.begin(), P.DeadEngines.end(), Was) == P.DeadEngines.end()) ++Out.CameBack;
				}
				if (P.DeadEngines != M.Which && !M.Which.empty() && !(P.DeadEngines.size() == M.Which.size() && M.Engines < 2))
				{
					// (hit again: watched from this engine's death on)
					const std::string Model = M.Model;
					const int Engines = M.Engines;
					M = Engine();
					M.Model = Model;
					M.Engines = Engines;
					M.DiedAt = M.SmokesFrom = Air;
					M.bAgain = true;
				}
				M.Which = P.DeadEngines;
				if (M.Engines >= 2 && static_cast<int>(P.DeadEngines.size()) >= M.Engines) ++Out.AllDead;
				if (P.bFalling || P.bOnGround || !P.bShown) { M.bFell = true; continue; }
				if (M.bFell) continue;
				M.LastAt = Air;
				const auto Now = Laid.find(P.Key);
				const std::string Kind = Now != Laid.end() ? Now->second : std::string();
				M.bTrails = !Kind.empty();
				if (Kind == "fire") { M.bFire = M.bEverFire = true; M.FireOutAt = -1.0; }
				else if (M.bFire) { M.bFire = false; M.FireOutAt = Air; }
				if (Kind == "spent" && M.SpentAt < 0.0) M.SpentAt = Air;
				if (Kind.empty() && M.StoppedAt < 0.0) M.StoppedAt = Air;
				if (!Kind.empty() && Kind != "spent" && (M.SpentAt >= 0.0 || M.StoppedAt >= 0.0)) { M.StoppedAt = M.SpentAt = -1.0; M.SmokesFrom = Air; } // (hit there again: what is left in it smokes once more)
				if (P.bSeized && M.SeizedAt < 0.0)
				{
					M.SeizedAt = Air;
					++Out.Seized;
					if (Air - M.DiedAt < Show.SeizeAfter - 0.2) ++Out.SeizedTooSoon;
				}
				if (P.bSeized && !P.DeadTurned.empty())
				{
					const double Turn = P.DeadTurned.front();
					if (Turn < 0.0) M.bHid = true;
					else if (M.Turned >= 0.0 && Turn < M.Turned - 1e-9) M.bBack = true;
					else if (M.Turned >= 0.0 && Turn > M.Turned + 1e-9) { M.bTurning = true; M.Still = 0; }
					else if (M.Turned >= 0.0) ++M.Still;
					M.Turned = Turn;
				}
			}
		}
		Out.BurntOff = Show.Checked().BurntOff;
		return Out;
	}

	void Table(const std::string& Name, const Flown& F, const char* How)
	{
		std::printf("%s, %s: %d dead engines seen, %d burnt off, %d seized\n", Name.c_str(), How, static_cast<int>(F.Dead.size()), F.BurntOff, F.Seized);
		for (const auto& Pair : F.Dead)
		{
			const Engine& M = Pair.second;
			std::printf("    %-12s %d engines, %s%s: died %.0f, fire out %.0f, thins from %.0f, smoke gone %.0f, seized %.0f, watched to %.0f%s\n", M.Model.c_str(), M.Engines,
				M.bWind ? "windmilling" : "feathered", M.bFire ? ", burning" : M.bEverFire ? ", burnt" : "", M.DiedAt, M.FireOutAt >= 0.0 ? M.FireOutAt - M.DiedAt : -1.0,
				M.SpentAt >= 0.0 ? M.SpentAt - M.DiedAt : -1.0, M.StoppedAt >= 0.0 ? M.StoppedAt - M.DiedAt : -1.0, M.SeizedAt >= 0.0 ? M.SeizedAt - M.DiedAt : -1.0, M.LastAt - M.DiedAt, M.bFell ? ", then fell" : "");
		}
	}

	void Checks(const std::string& Name, const AirFeed::Recording& Rec, int& Judged, int& JudgedSeized, int& Single, int& Burning)
	{
		const AirShow::Show Asked(1);
		const Flown Untold = Fly(Rec, As::Untold), Off = Fly(Rec, As::Off), On = Fly(Rec, As::On);
		Check(Untold.All.H == Off.All.H && Untold.Flight.H == Off.Flight.H && Off.Seized == 0 && Off.BurntOff == 0, Name + ", S1: off, as a show never told of it", Say("%.0f seized", Off.Seized));
		Check(On.Flight.H == Off.Flight.H, Name + ", S2: every aircraft flies, and falls, as before", "the same places, frame for frame");
		Check(On.Others.H == Off.Others.H, Name + ", S2: every effect but a dead engine's smoke as before", "the same, one for one");
		int Late = 0, Early = 0, NoThin = 0, FireStopped = 0, OnesChanged = 0, OffStopped = 0, BadScrew = 0, NoSeize = 0;
		double Longest = 0.0;
		for (const auto& Pair : On.Dead)
		{
			const Engine& M = Pair.second;
			const auto WasIt = Off.Dead.find(Pair.first);
			if (M.Engines < 2)
			{
				++Single;
				if (WasIt == Off.Dead.end() || M.StoppedAt != WasIt->second.StoppedAt || M.SpentAt >= 0.0 || M.SeizedAt >= 0.0) ++OnesChanged;
				continue;
			}
			if (M.bFire)
			{
				++Burning;
				if (!M.bTrails) ++FireStopped;
				continue;
			}
			// (by the latest it may smoke: from its fire's end, or its death, windmilling)
			const double From = std::max(M.FireOutAt, M.SmokesFrom);
			const double Most = (M.FireOutAt >= M.SmokesFrom ? 2.0 : std::max(std::max(Asked.SpentWind, Asked.SpentOil), Asked.SpentCoolant)) + Asked.SpentThin + 0.3;
			if (M.LastAt - From > Most)
			{
				++Judged;
				if (M.StoppedAt < 0.0) ++Late;
				else
				{
					Longest = std::max(Longest, M.StoppedAt - From);
					if (M.StoppedAt - From > Most) ++Late;
					if (M.StoppedAt - From < 15.0) ++Early;
				}
				if (M.SpentAt < 0.0) ++NoThin;
				if (WasIt != Off.Dead.end() && WasIt->second.StoppedAt >= 0.0) ++OffStopped;
			}
			if (M.bWind && !M.bAgain && M.FireOutAt < 0.0 && !M.bEverFire && M.LastAt - M.DiedAt > Asked.SeizeAfter + Asked.SeizeRunDown + 0.5)
			{
				++JudgedSeized;
				if (M.SeizedAt < 0.0) ++NoSeize;
				else if (!M.bHid || !M.bTurning || M.bBack || M.Still < 5) ++BadScrew;
			}
		}
		Check(Late == 0 && Early == 0 && NoThin == 0, Name + ", S3: on, each dead engine's smoke thins and stops", Say("the longest %.1f air s; %.0f still smoking, %.0f stopped too soon, %.0f that never thinned", Longest, Late, Early, NoThin));
		Check(OffStopped == 0, Name + ", S3: off, those same ones trail to the end", Say("%.0f stopped", OffStopped));
		Check(FireStopped == 0, Name + ", S4: a fire nobody has put out burns on", Say("%.0f went out by themselves", FireStopped));
		Check(NoSeize == 0 && BadScrew == 0 && On.SeizedTooSoon == 0, Name + ", S5: a windmilling airscrew seizes, slows and stands", Say("%.0f seized; %.0f that did not, %.0f that did not run down to a stop, %.0f too soon", On.Seized, NoSeize, BadScrew, On.SeizedTooSoon));
		Check(On.CameBack == 0 && On.AllDead <= Off.AllDead, Name + ", S5: an engine that died stays dead", Say("%.0f ran again (off: %.0f)", On.CameBack, Off.CameBack));
		Check(OnesChanged == 0, Name + ", S6: an only engine, hit and still turning, smokes on as before", Say("%.0f changed", OnesChanged));
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::printf("usage: air_engine_spent_test <Source/TheaterCommand> <recording.json> ... | --table <recording.json> ...\n");
		return 2;
	}
	const bool bTable = std::string(Argv[1]) == "--table";
	int Judged = 0, JudgedSeized = 0, Single = 0, Burning = 0;
	for (int N = 2; N < Argc; ++N)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Argv[N], Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, Argv[N], "not read: " + Error);
			continue;
		}
		const std::string Path = Argv[N], Name = Path.substr(Path.rfind('/') == std::string::npos ? 0 : Path.rfind('/') + 1);
		if (bTable)
		{
			Table(Name, Fly(Rec, As::Off), "off");
			Table(Name, Fly(Rec, As::On), "on");
			continue;
		}
		std::printf("%s\n", Name.c_str());
		Checks(Name, Rec, Judged, JudgedSeized, Single, Burning);
	}
	if (bTable) return Bad ? 1 : 0;
	Check(Judged >= 5 && JudgedSeized >= 1 && Single >= 1 && Burning >= 1, "enough of each seen", Say("%.0f dead engines watched to the end of their smoke, %.0f windmilling airscrews, %.0f single engines, %.0f that burnt on", Judged, JudgedSeized, Single, Burning));

	std::printf("the Unreal side\n");
	std::string Scene, Radio;
	const std::string Src = Argv[1];
	const bool bRead = ReadText(Src + "/Battle/AirBattle.cpp", Scene) && ReadText(Src + "/Battle/AirRadio.cpp", Radio);
	Check(bRead, "S7: its files read", "AirBattle.cpp, AirRadio.cpp");
	Check(Count(Scene, "Show.SetEngineSpent(!FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirSmokeForever\")));") == 1, "S7: on in the air battle, one word to switch it off", "-TheaterAirSmokeForever");
	Check(Count(Scene, "const bool bStill = bDead && P.bFeathered && RunDown >= 0.0;") == 1, "S7: a seized airscrew is drawn as a feathered one is", "PlaneOut::bFeathered is told with it");
	Check(Count(Radio, "P.bFeathered && !P.bSeized && !M.bFeathered") == 1, "S7: nobody calls out a seized airscrew as feathered", "AirRadio");
	std::printf(Bad ? "%d FAILED\n" : "all passed (%d failed)\n", Bad);
	return Bad ? 1 : 0;
}
