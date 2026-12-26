// Whole battles he commands, opened on the film of his men running to their guns (Battle/SeaOpening, the row "seaopening";
// Tools/sea_aboard/run.sh): the game's own rules, desk, show and camera, and the living crews of both fleets, frame by frame as
// ASeaBattle plays them. The card stands, he presses BEGIN, a second later the gong rings; and what comes after the film is held to
// what he was promised: the view is his at once, and the first gun no later than without it.
//
//   battle_test <serve.mjs> <rules.js> <Content/Models/Ships> <place> <size> <att|def> <seed> <his> <theirs> [film|key|hand|off] [night]
//       film: it runs to its end; key: Space ends it at its sixth second; hand: he turns the camera; off: without the row;
//       night: a night action (the row "seanights"): nobody of theirs is made out while the film runs
#include "../sea_live/stage.h"
#include "ships.h"

#include "Battle/SeaGrand.h"
#include "Battle/SeaOpening.h"

#include <algorithm>
#include <cstring>
#include <set>

using AboardBench::Dot;
using FreeEye::Vec;

namespace
{
	int Checks = 0, Failed = 0;
	void Is(bool bOk, const std::string& What)
	{
		++Checks;
		if (bOk) return;
		++Failed;
		std::printf("  FAILED %s\n", What.c_str());
	}
	std::string Said(const char* Form, double A, double B = 0.0)
	{
		char S[200];
		std::snprintf(S, sizeof(S), Form, A, B);
		return S;
	}
	ShipCrew::Place Of(const Vec& V) { return { V.X, V.Y, V.Z }; }

	/** The ships' crews as the stage has them (AAirStage::LayCrew, StageCrews, CrewStations, CrewClock). */
	struct Crews
	{
		explicit Crews(const std::string& InShips) : Ships(InShips), Yard(InShips) { Fleet.bStations = true; }

		const AboardBench::Hull* HullOf(const SeaShow::ShipOut& Ship)
		{
			const AboardBench::Hull* Hull = Yard.Of(Ship.Class, Ship.Nation, Ship.Key);
			return Hull && !Hull->Men.Posts.empty() ? Hull : nullptr;
		}
		const ShipCrew::Plan* PlanOf(const AboardBench::Hull& Hull)
		{
			std::shared_ptr<const ShipCrew::Plan>& Plan = Plans[Hull.Name];
			if (!Plan)
			{
				std::string Why;
				const std::shared_ptr<ShipCrew::Plan> Made = std::make_shared<ShipCrew::Plan>(Hull.Men);
				if (!ShipCrew::ReadStations(AboardBench::Text(Ships + "/Stations/" + Hull.Name + ".json"), Made->NearPoints, Made->Posts.size(), Made->Gong, Why)) Is(false, Hull.Name + ": " + Why);
				Plan = Made;
			}
			return Plan.get();
		}
		void Lay(const SeaShow::Show& Show)
		{
			for (const SeaShow::ShipOut& Ship : Show.Ships())
				if (const AboardBench::Hull* Hull = HullOf(Ship))
				{
					PlanOf(*Hull);
					Fleet.Lay(Ship.Key, Plans[Hull->Name], Fleet.KindOf(Ship.Nation, Hull->Men.bCarrier, false), static_cast<uint32_t>(Ship.Key) * 2654435761u);
					Laid.insert(Ship.Key);
				}
		}
		static SeaDirector::Aboard::Frame Lies(const SeaShow::ShipOut& Ship)
		{
			const double Deg = 3.14159265358979 / 180.0, H = Ship.Heading * Deg, L = Ship.Heel * Deg, B = Ship.Pitch * Deg;
			const Vec Fore{ std::sin(H), std::cos(H), 0.0 }, Right{ std::cos(H), -std::sin(H), 0.0 }, Top{ 0.0, 0.0, 1.0 }, Keel = Top * std::cos(B) - Fore * std::sin(B);
			SeaDirector::Aboard::Frame Out;
			Out.At = Vec{ Ship.At.X, Ship.At.Y, Ship.At.Z + Ship.Heave };
			Out.Ahead = Fore * std::cos(B) + Top * std::sin(B);
			Out.Starboard = Right * std::cos(L) - Keel * std::sin(L);
			Out.Up = Keel * std::cos(L) + Right * std::sin(L);
			return Out;
		}
		void Step(const LiveBench::Stage& S, double Watched)
		{
			const double Went = At < 0.0 ? 0.0 : S.T - At;
			At = S.T;
			Behind += std::max(0.0, Went - 1.25 * Watched);
			ShipCrew::Eye Eye;
			Eye.At = Of(S.Seen.Eye);
			Eye.Ahead = Of((S.Seen.Look - S.Seen.Eye).Unit());
			const double Half = std::tan(0.5 * S.Seen.Lens * 3.14159265358979 / 180.0);
			Eye.PerMetre = S.Wide / (2.0 * Half);
			Eye.Wide = std::atan(Half * std::hypot(1.0, S.High / S.Wide)) + 0.05;
			Fleet.Begin(At - Behind, Eye);
			for (const SeaShow::ShipOut& Ship : S.Show->Ships())
			{
				if (!Laid.count(Ship.Key) || !Ship.bShown || !Fleet.Sees(Ship.Key, { Ship.At.X, Ship.At.Y, Ship.Heave })) continue;
				const SeaDirector::Aboard::Frame F = Lies(Ship);
				ShipCrew::Lying How;
				How.Rest.At = Of(F.At);
				How.Rest.Ahead = Of(F.Ahead);
				How.Rest.Starboard = Of(F.Starboard);
				How.Rest.Up = Of(F.Up);
				How.Fore = How.Rest;
				Fleet.Lies(Ship.Key, How);
			}
			ShipCrew::Picture None;
			Fleet.End(None);
		}
		void Ring()
		{
			if (bRung) return;
			bRung = true;
			ShipCrew::Happening Gong;
			Gong.What = ShipCrew::Happening::Is::Stations;
			Gong.At = At - Behind;
			for (const int Key : Laid) Fleet.Tell(Key, Gong);
		}

		std::string Ships;
		AboardBench::Yard Yard;
		std::map<std::string, std::shared_ptr<const ShipCrew::Plan>> Plans;
		ShipCrew::Fleet Fleet;
		std::set<int> Laid;
		double At = -1.0, Behind = 0.0;
		bool bRung = false;
	};
}

int main(int Argc, char** Argv)
{
	if (Argc < 10) return 2;
	const std::string Ships = Argv[3], Manner = Argc > 10 ? Argv[10] : "film";
	const bool bNight = Argc > 11 && std::string(Argv[11]) == "night";
	const bool bRow = Manner != "off";
	LiveBench::Pipe Rules(Argv[1], Argv[2]);
	std::string Spec, Error, Wrong;
	if (!Rules.Ask("~spec", std::string("[") + Argv[4] + "," + Argv[5] + ",\"" + Argv[6] + "\"," + Argv[7] + ",\"" + Argv[8] + "\",\"" + Argv[9] + (bNight ? "\",true]" : "\"]"), Spec, Error)) throw std::runtime_error(Error);
	LiveBench::Stage S([&](const std::string& Function, const std::string& Arguments, std::string& Reply, std::string& Why) { return Rules.Ask(Function, Arguments, Reply, Why); });
	if (!S.Open("customSeaStart", "[" + Spec + "]")) throw std::runtime_error(S.Why);
	SeaAdmiral::Desk& D = S.Live.Desk();
	D.OpensOnFilm(bRow);
	S.Seen = S.Camera.Frame(S.Looking(0.0), D, S.Hands, nullptr);

	std::map<std::string, SeaAboard::Faces> Faces;
	std::map<std::string, SeaRush::Hers> Rush;
	Is(SeaAboard::ReadFaces(AboardBench::Text(Ships + "/../../Data/SeaAboard.json"), Faces, Wrong), "Content/Data/SeaAboard.json reads: " + Wrong);
	Is(SeaRush::Read(AboardBench::Text(Ships + "/../../Data/SeaRush.json"), Rush, Wrong), "Content/Data/SeaRush.json reads: " + Wrong);
	Crews Men(Ships);
	Men.Lay(*S.Show);

	// ASeaBattle::BoardShips and OpensOn.
	SeaOpening::Film Film;
	Film.Of = [&](int Key, SeaAboard::Her& Out)
	{
		const SeaShow::ShipOut* Ship = S.Show->Ship(Key);
		const AboardBench::Hull* Hull = Ship && Ship->bShown && Ship->How != "break" ? Men.HullOf(*Ship) : nullptr;
		if (!Hull) return false;
		Out.Decks = &Hull->Decks;
		Out.Men = Men.PlanOf(*Hull);
		Out.Guns = &Hull->Guns;
		if (const auto Known = Faces.find(Hull->Name); Known != Faces.end()) Out.Seen = &Known->second;
		if (const auto Known = Rush.find(Hull->Name); Known != Rush.end()) Out.Rush = &Known->second;
		Out.Foresee = [&Men, Key](double Every, int Many, double GongIn, SeaRush::Crew& Then) { return Men.Fleet.Foresee(Key, Every, Many, GongIn, Then); };
		Out.Lies = Crews::Lies(*Ship);
		return true;
	};
	Film.bSun = true;
	Film.SunFrom = 37.0 * std::atoi(Argv[7]);
	Film.SunUp = 24.0;
	double Real = 0.0, BeganAt = -1.0, Dt = 1.0 / 30.0, OverAt = -1.0;
	int Flag = -1;
	bool bNothing = false;
	S.Opens = [&](double Step, SeaLiveEye::Shot& Out)
	{
		if (!bRow || (!D.Waiting() && !D.Opening()))
		{
			Film.Leave();
			return false;
		}
		const SeaShow::ShipOut* Ship = SeaLiveEye::FlagshipOf(*S.Show, S.Side, [&](int Key) { return Men.Laid.count(Key) != 0; });
		Flag = D.Opening() && Film.Rolling() ? Film.On() : Ship ? Ship->Key : -1;
		if (D.Waiting())
		{
			Film.Waits(Flag, Step);
			return false;
		}
		if (!Film.Rolling() && !Film.Begin(Flag)) bNothing = true;
		if (Film.Frame(Step, Out)) return true;
		D.OpeningDone();
		OverAt = Real;
		return false;
	};
	S.OpeningEnds = [&](double Step) { return Film.Ends(Step); };
	S.Stroll = SeaGrand::Stroll;

	const double Card = 4.0, Pressed = 6.0;
	double WasT = S.T, ContactReal = -1.0, RungAt = -1.0, Leapt = 0.0, Fastest = 0.0, Least = 1.0e9, Highest = 0.0, Room = 1.0e9;
	int Pictures = 0, Moments = 0, Bare = 0, Seen = 0, Runs = 0;
	bool bRolled = false, bAfter = false, bCutAfter = false, bAtFleet = false;
	double AfterFrom = 0.0, AfterUp = 0.0, UpThen = 0.0;
	AboardBench::Steel Steel;
	std::string Called;
	double Next = 0.0;
	while (!S.Live.Over() && Real < 600.0 && (ContactReal < 0.0 || Real < BeganAt + 40.0))
	{
		// (now and then a frame that takes a tenth of a second)
		Dt = static_cast<int>(Real * 30.0) % 97 == 50 ? 0.1 : 1.0 / 30.0;
		Real += Dt;
		if (D.Waiting() && Real > Card) D.Press("begin");
		if (BeganAt < 0.0 && !D.Waiting()) BeganAt = Real - Dt;
		if (Manner == "key" && D.Opening() && Real > BeganAt + Pressed)
		{
			D.Key("Space", true, false, false, false);
			OverAt = Real;
		}
		if (Manner == "hand") S.Hands.Wheel = D.Opening() && Real > BeganAt + Pressed ? 1.0 : 0.0;
		const bool bRan = Film.Rolling(), bWas = bRolled;
		S.Frame(Dt);
		if (Manner == "hand" && bRan && !D.Opening() && OverAt < 0.0) OverAt = Real;
		const double Went = S.T - WasT;
		WasT = S.T;
		const bool bContact = S.Show->ContactAt() >= 0.0 && S.T >= S.Show->ContactAt();
		if (bContact && ContactReal < 0.0) ContactReal = Real;
		Men.Step(S, Dt);
		if ((bRow ? BeganAt >= 0.0 && Real >= BeganAt + 1.0 : Real >= 1.0) || bContact)
		{
			if (!Men.bRung) RungAt = Real - std::max(BeganAt, 0.0);
			Men.Ring();
		}
		if (bRan && Went > 1.0) Leapt = std::max(Leapt, Went);
		const bool bShows = D.Opening() && Film.Rolling();
		if (bShows)
		{
			bRolled = true;
			if (bWas && Went < 1.0) Fastest = std::max(Fastest, Went / Dt);
			if (!bWas) Is(S.Seen.bCut, "it opens with a cut");
			Pictures += S.Seen.bCut ? 1 : 0;
			const SeaShow::ShipOut* Ship = S.Show->Ship(Film.On());
			if (Steel.All.empty())
			{
				const AboardBench::Hull* Hull = Men.HullOf(*Ship);
				Called = Hull->Name;
				Is(Steel.Read(Ships, *Hull), "her finest form reads");
			}
			const SeaDirector::Aboard::Frame Lies = Crews::Lies(*Ship);
			const Vec Off = S.Seen.Eye - Lies.At, Hers{ Dot(Off, Lies.Ahead), Dot(Off, Lies.Starboard), Dot(Off, Lies.Up) };
			Is(std::fabs(Hers.X) < 0.55 * Ship->Long && std::fabs(Hers.Y) < 0.8 * Ship->Beam, "the eye is aboard her");
			Least = std::min(Least, S.Seen.Eye.Z);
			Highest = std::max(Highest, S.Seen.Eye.Z);
			if (Real >= Next)
			{
				Next = Real + 0.25;
				Room = std::min(Room, Steel.Room(Hers));
				SeaRush::Crew Are;
				if (Men.Fleet.Foresee(Film.On(), 0.5, 0, -1.0, Are))
				{
					int Whom = 0;
					for (const ShipCrew::Foreseen& Man : Are[0])
					{
						const Vec Chest = Lies.Point(Vec{ Man.Feet.X, Man.Feet.Y, Man.Feet.Z + 0.7 * static_cast<double>(Man.High) }), To = Chest - S.Seen.Eye;
						double X = 0.0, Y = 0.0;
						if (To.Length() > 22.0 || To.Length() < 0.8 || !S.OnScreen(Chest.X, Chest.Y, Chest.Z, X, Y)) continue;
						const Vec At{ Man.Feet.X, Man.Feet.Y, Man.Feet.Z + 0.7 * static_cast<double>(Man.High) };
						const Vec Head = Vec{ At.X, At.Y, Man.Feet.Z + 0.94 * static_cast<double>(Man.High) } - Hers;
						if (Steel.Hit(Hers, (At - Hers).Unit(), To.Length()) < To.Length() - 0.5 && Steel.Hit(Hers, Head.Unit(), Head.Length()) < Head.Length() - 0.5) continue;
						++Whom;
						Runs += Man.bRuns || Man.bLadder ? 1 : 0;
					}
					++Moments;
					Seen += Whom;
					Bare += Whom == 0 ? 1 : 0;
				}
			}
		}
		else if (bRolled && !bAfter)
		{
			bAfter = true;
			bCutAfter = S.Seen.bCut;
			const SeaShow::ShipOut* Ship = S.Show->Ship(Flag);
			AfterFrom = Ship ? std::hypot(S.Seen.Eye.X - Ship->At.X, S.Seen.Eye.Y - Ship->At.Y) / Ship->Long : 99.0;
			AfterUp = S.Seen.Eye.Z;
			bAtFleet = D.Looking() == SeaAdmiral::View::Fleet && !D.TakeArrival() && !D.TakeCommand();
		}
		if (bAfter && OverAt > 0.0 && UpThen == 0.0 && Real > OverAt + 12.0) UpThen = S.Seen.Eye.Z;
	}
	const double Film1 = bRolled ? OverAt - BeganAt : 0.0;
	std::printf("  %s/%s %s seed %s %s-%s %s%s: aboard %s, %d pictures in %.1f s, gong at %.1f s; %.1f men in the picture, %.1f of them on the run, nobody in %d of %d; the eye %.1f to %.1f m up; %.0f s leapt after it; first shot %.1f s after BEGIN, %.0f s into the battle\n", Argv[4],
		Argv[5], Argv[6], Argv[7], Argv[8], Argv[9], Manner.c_str(), bNight ? " night" : "", Called.empty() ? "nobody" : Called.c_str(), Pictures, Film1, RungAt, static_cast<double>(Seen) / std::max(Moments, 1), static_cast<double>(Runs) / std::max(Moments, 1), Bare, Moments, Least, Highest, Leapt,
		ContactReal < 0.0 ? -1.0 : ContactReal - BeganAt, ContactReal < 0.0 ? -1.0 : S.Show->ContactAt());
	Is(BeganAt > 0.0, "he begins it");
	if (!bRow) Is(!bRolled && Pictures == 0, "without its row there is no opening film");
	else if (Manner == "film" || Manner == "key" || Manner == "hand")
	{
		Is(bRolled && !bNothing, "the battle opens on the film");
		Is(std::fabs(RungAt - 1.0) < 0.15, Said("the gong rings a second after BEGIN (%.2f)", RungAt));
		Is(Fastest < 1.05, Said("everything at its own pace while it runs (%.2f)", Fastest));
		Is(Room > 0.2 && Least > 2.0, Said("the camera stands in the open (%.2f m), over the sea (%.1f m)", Room, Least));
		Is(Bare * 4 <= Moments && Runs > 0, Said("her men are in the picture (nobody in %.0f of %.0f)", Bare, Moments));
		Is(bAfter && bCutAfter && bAtFleet, "the view is his again by a cut, told once");
		Is(Leapt < 95.0, Said("no more than a minute and a half is run on by at once (%.0f s)", Leapt));
	}
	if (Manner == "film")
	{
		Is(Pictures == 3 || ContactReal < OverAt + 0.5, Said("all three pictures (%.0f)", Pictures));
		Is(Film1 < 15.2, Said("a quarter of a minute and no longer (%.1f s)", Film1));
		Is(AfterFrom < 1.6 && AfterUp < 30.0, Said("then as any battle opens, low beside his flagship (%.1f of her length off, %.0f m up)", AfterFrom, AfterUp));
		Is(UpThen > 100.0 || ContactReal > 0.0, Said("and up over his fleet (%.0f m)", UpThen));
	}
	if (Manner == "key" || Manner == "hand")
	{
		Is(Film1 < Pressed + 0.3, Said("a key ends it at once (%.1f s)", Film1));
		Is(AfterUp > 100.0, Said("he stands over his fleet, not where the film stood (%.0f m up)", AfterUp));
	}
	std::printf("battle_test: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
