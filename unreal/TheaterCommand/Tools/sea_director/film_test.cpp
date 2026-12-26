// The film camera's cloud test (Tools/sea_director/run.sh): Battle/SeaDirector films whole live battles, fought by the game's
// own rules, from the first minute to the last.
//
//   film_test <serve.mjs> <rules.js> <place> <size> <att|def> <seed> <his> <theirs> <pace 1|2|4|0 as the battle has it> [frames.txt] [grand [skip|crew|guns|epic|all|wet|every|rides|struck]]
//       grand: with the grand shots (Director::bGrand, the row "seagrand") and a low sun
//       skip: N is pressed in the filmed quiet; crew: with the shots among her men (Director::Men, the row "seaaboard")
//       epic: with a ship's last moments, the long glasses and the opening sweep (Director::bEpic, the row "seaepic")
//       all: with her men and her end both
//       wet: with her men, a bow that goes into a sea and a deck under the water of a near miss (bPlunge and bDrench, the row
//       "seadrench"), held against the very sheets and falls the scene would draw; every: all of it in one film; rides: that,
//       with the ships carried by the waves (the row "hullsea")
//       struck: rides, and the hits and the fire parties seen from the deck they are on (Film.bDamage, the row "seadamage"): her
//       crew lives on through the battle and is told of every blow
//       guns: and with her light guns that turn after the planes (the row "seagunsturn", Battle/ShipGunMounts)
//       frames.txt: the shots written out, a line each, and what the drawing program needs of the middle of each

#include "../sea_aboard/ships.h"
#include "../sea_live/stage.h"
#include "doom.h"

#include "Battle/FleetSpray.h"
#include "Battle/HullSeaRide.h"
#include "Battle/SeaDeluge.h"
#include "Battle/SeaDirector.h"
#include "Battle/SeaGrand.h"
#include "Battle/SeaSoak.h"
#include "Battle/SeaSplashRows.h"
#include "Battle/SeaVeils.h"
#include "Battle/ShipCrewStations.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <map>
#include <set>

using FreeEye::Vec;
using SeaShow::FxKind;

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

	std::string Said(const char* Form, double A, double B = 0.0, double C = 0.0)
	{
		char S[240];
		std::snprintf(S, sizeof(S), Form, A, B, C);
		return S;
	}

	struct Taken
	{
		SeaDirector::Kind What;
		int On = -1, With = -1;
		std::string Whom, Sort; // (and with her length: a sister of hers looks the same)
		double At = 0.0, For = 0.0, Lost = 0.0, Kick = 0.0, Share = 0.0, Shake = 0.0;
		int Frames = 0, Fired = 0, Splashes = 0, Hits = 0;
		int Way = -1; // (the first sweep: which of its four ways it goes)
		double Turned = 0.0, Clear = 180.0, Manned = 0.0, Muzzle = 0.0; // (at a gun: how far round it is when the picture opens; the least its barrel points past the camera, degrees; seconds its men, and its muzzle, are in the picture)
		double Black = 0.0; // (seconds of it with the light behind her)
		double Bear = 0.0, Off = 0.0; // (a second into it: how far round from her bow it sees her, radians, and from how many of her lengths off)
		double Due = -1.0;  // (when her guns are to fire, as the shot opens; seconds of it after that was called off)
		double Idle = 0.0;
		double Dark = 0.0;  // (in light that only grazes her, or none)
		double Shade = 0.0; // (and with her side in the shade toward us)
		double Took = 0.0, Rose = 0.0, Lay = 0.0, Sank = 0.0; // (a ship's last: her end's own seconds as the picture opens and as it closes; the most she stands up or lies over in it, degrees; how deep she is at its end, metres)
		std::string How;
		int Sheets = 0, SheetsIn = 0, Water = 0, WaterIn = 0; // (water: the sheets her bow throws while she is shown, and those whose foot and top are in the picture; the falls on her deck of the shell it opens on, and those in the picture)
		double Burst = 0.0, Teamed = 0.0, Pass = 99.0; // (a hit from her deck: seconds of its first with the burst in the picture; seconds with the hose, its water playing, and a fire both in it; how near a man comes to the glass)
		double White = 0.0, Hung = 0.0; // (how much of the picture's width the water of the miss it opens on takes, while that hangs beside her; seconds of that)
		double Sheet1 = -1.0, Top = 0.0, Column = 0.0, Risen = 0.0, Crowd = 0.0, Wet = 1e9, Bore = 1e9; // (when the first of the sheets goes up in it, and the highest; seconds the column is in the picture, and how long it has risen as that opens; men in the picture, for each frame; the nearest a fall, and one of her great guns, comes to the camera, metres)
		double Rounds = 0.0, Heads = 0.0, High = 0.0; // (among her men: seconds the gun beside it fires; men on their way over her side near the camera, for each frame; the least over the sea)
		double Steel[2] = {}, Lit[2] = {}; // (on deck under the water: how much of the picture is she, and how much of that the sun is on, a second into it and as the water falls)
		double Bars[2] = {}; // (and how much of the picture's middle half is something that stands up off her deck, or hangs over it, no farther than 16 metres off)
		double Flames = 0.0, Smoke = 0.0;  // (on deck: the most of it that her own fires' flames fill and their smoke hides, a second into it and as the water falls)
		double Shone = 1.0;                // (at a gun: how many of its men the sun reaches as the picture opens, a share)
		double Veil = 0.0;                 // (behind a torpedo or an aircraft: the most that smoke hides of the ship it goes at, a second into it and two, a share)
	};

	/** The waves that carry the ships (the row "hullsea"), as ASeaBattle tells them of each step. */
	struct Waves final : SeaShow::Rider
	{
		HullSea::Riders Carry;
		std::function<void(double)> Before;
		double At = -1e9;
		void Ride(double T, double Turn, SeaShow::ShipOut& Her) override
		{
			if (T != At) Before(T);
			At = T;
			Carry.Ride(T, Turn, Her);
		}
	};

	/** How much of a picture from aboard her is she herself, no farther than 34 metres off, and how much of that the sun is on: by her
	 * decks' and roofs' heights. And how much of its middle half is a boat, a mast or a seaplane of hers close by. */
	void Shines(const SeaAboard::Her& Ship, const SeaLiveEye::Shot& P, const Vec& Sun, double& OutSteel, double& OutLit, double& OutBars)
	{
		const auto Under = [&Ship](double X, double Y) { double Z = 0.0; return SeaAboard::DeckUnder(*Ship.Decks, X, Y, Z) ? Z : 0.0; };
		const auto Hers = [&Ship](const Vec& V) { return Vec{ AboardBench::Dot(V, Ship.Lies.Ahead), AboardBench::Dot(V, Ship.Lies.Starboard), AboardBench::Dot(V, Ship.Lies.Up) }; };
		const Vec Eye = Hers(P.Eye - Ship.Lies.At), Way = Hers((P.Look - P.Eye).Unit()), Right = Vec{ -Way.Y, Way.X, 0.0 }.Unit(), Up{ -Way.Z * Right.Y, Way.Z * Right.X, Way.X * Right.Y - Way.Y * Right.X };
		const double Wide = std::tan(0.5 * P.Lens * 3.14159265 / 180.0);
		int Rays = 0, On = 0, In = 0, Middle = 0, Bars = 0;
		for (int I = -8; I <= 8; ++I)
			for (int J = -5; J <= 5; ++J)
			{
				const Vec D = (Way + Right * (Wide * I / 8.5) + Up * (Wide / 1.78 * J / 5.5)).Unit();
				++Rays;
				Middle += std::abs(I) <= 4 ? 1 : 0;
				bool bOut = false; // (what lies over the camera itself is not in its way)
				for (double S = 0.5; S < 34.0; S += 0.3)
				{
					const Vec At = Eye + D * S;
					const bool bIn = At.Z < Under(At.X, At.Y) && Under(At.X, At.Y) > 1.0;
					if (bIn && bOut)
					{
						++On;
						In += SeaSoak::SunAt(Eye + D * (S - 0.3), Sun, Under) > 0.5 ? 1 : 0;
						const Vec To = Eye + D * (S - 0.8), Past = Eye + D * (S + 0.3);
						Bars += std::abs(I) <= 4 && S < 16.0 && std::max(std::fabs(Under(To.X, To.Y) - At.Z), std::fabs(Under(Past.X, Past.Y) - At.Z)) > 0.8 ? 1 : 0;
						break;
					}
					bOut = bOut || !bIn;
				}
			}
		OutSteel = static_cast<double>(On) / Rays;
		OutLit = On > 0 ? static_cast<double>(In) / On : 0.0;
		OutBars = static_cast<double>(Bars) / Middle;
	}

	bool OnDeck(SeaDirector::Kind What) { return What == SeaDirector::Kind::GunCrew || What == SeaDirector::Kind::OverSide || What == SeaDirector::Kind::Drench || What == SeaDirector::Kind::Blow || What == SeaDirector::Kind::Hoses; }

}

int main(int Argc, char** Argv)
{
	if (Argc < 10) return 2;
	LiveBench::Pipe Rules(Argv[1], Argv[2]);
	std::string Spec, Error;
	if (!Rules.Ask("~spec", std::string("[") + Argv[3] + "," + Argv[4] + ",\"" + Argv[5] + "\"," + Argv[6] + ",\"" + Argv[7] + "\",\"" + Argv[8] + "\"]", Spec, Error)) throw std::runtime_error(Error);
	const int Speed = std::atoi(Argv[9]);
	LiveBench::Stage S([&](const std::string& Function, const std::string& Arguments, std::string& Reply, std::string& Why) { return Rules.Ask(Function, Arguments, Reply, Why); });
	if (!S.Open("customSeaStart", "[" + Spec + "]")) throw std::runtime_error(S.Why);
	SeaAdmiral::Desk& D = S.Live.Desk();
	SeaDirector::Director Film;
	const bool bGrand = Argc > 11 && !std::strcmp(Argv[11], "grand");
	const bool bSkip = Argc > 12 && !std::strcmp(Argv[12], "skip"); // (N is pressed in the filmed quiet)
	const bool bStruck = Argc > 12 && !std::strcmp(Argv[12], "struck"); // ("rides", and the hits and the fire parties seen from her deck)
	const bool bRides = bStruck || (Argc > 12 && !std::strcmp(Argv[12], "rides")), bEvery = bRides || (Argc > 12 && !std::strcmp(Argv[12], "every")), bWet = bEvery || (Argc > 12 && !std::strcmp(Argv[12], "wet"));
	const bool bAll = bEvery || (Argc > 12 && !std::strcmp(Argv[12], "all")); // (her men and her end, as the game will have them)
	const bool bEpic = bAll || (Argc > 12 && !std::strcmp(Argv[12], "epic"));
	DirectorBench::Doom Dying;
	Film.bGrand = bGrand;
	Film.bEpic = bEpic;
	if (bEpic) Film.Dying = &Dying;
	Film.bPlunge = Film.bDrench = bWet;
	Film.bDamage = bStruck;
	if (bGrand)
	{
		Film.bSun = true;
		Film.SunFrom = 250.0;
		Film.SunUp = 9.0;
	}
	// Among her men: every ship as the scene has it, her finest model, her living crew and her light guns (as if each were near).
	const bool bTurn = Argc > 12 && !std::strcmp(Argv[12], "guns"), bCrew = bTurn || bAll || bWet || (Argc > 12 && !std::strcmp(Argv[12], "crew"));
	std::map<std::pair<int, int>, ShipGunMounts::Lay> Lays; // (the guns that turn, near the eye: AAirStage::TurnGuns)
	AboardBench::Yard Yard(Argc > 13 ? Argv[13] : "");
	std::map<std::string, SeaAboard::Faces> Faces;
	std::map<int, ShipGunPlaces::Ship> LightGuns;
	std::map<std::pair<int, int>, double> FiredAt; // (ship and gun: its last round)
	SeaAboard::Men Aboard;
	// (the men of the ships whose decks are filmed under water: at their stations, two minutes after the gong)
	std::map<std::string, SeaRush::Hers> Rush;
	std::map<int, std::unique_ptr<ShipCrew::Fleet>> Living;
	// (and with the hits: their own clock, which runs with the battle, and the blows not yet told them)
	struct Blows
	{
		double Clock = 220.0, Real = -1.0;
		std::vector<ShipCrew::Happening> Told;
	};
	std::map<int, Blows> Hurts;
	int Landed = 0;
	double Mustered = 0.0; // (what it took to set them there and to keep them at it, milliseconds: the game has them there already)
	const auto HullOf = [&](const SeaShow::ShipOut& Ship) { return Yard.Of(Ship.Class, Ship.Nation, Ship.Key); };
	// (where the great turrets on her middle line stand: AAirStage::Turrets)
	const std::function<bool(int, std::vector<double>&)> TurretsOf = [&](int Key, std::vector<double>& Ahead)
	{
		const SeaShow::ShipOut* Ship = S.Show->Ship(Key);
		const AboardBench::Hull* Hull = bCrew && Ship ? HullOf(*Ship) : nullptr;
		if (!Hull) return false;
		for (const AboardBench::BigGun& Gun : Hull->Turrets)
			if (std::fabs(Gun.Pivot.Y) < 1.0) Ahead.push_back(Gun.Pivot.X);
		return !Ahead.empty();
	};
	const auto Lives = [](ShipCrew::Fleet& Hers, double Clock)
	{
		Hers.Begin(Clock, ShipCrew::Eye());
		if (Hers.Sees(1, { 0.0, 0.0, 5.0 })) Hers.Lies(1, ShipCrew::Lying());
		ShipCrew::Picture None;
		Hers.End(None);
	};
	const auto CrewOf = [&](int Key, const AboardBench::Hull* Hull) -> ShipCrew::Fleet&
	{
		std::unique_ptr<ShipCrew::Fleet>& Hers = Living[Key];
		if (!Hers)
		{
			const auto Began = std::chrono::steady_clock::now();
			ShipCrew::Plan Men = Hull->Men;
			std::string Wrong;
			if (!ShipCrew::ReadStations(AboardBench::Text(std::string(Argv[13]) + "/Stations/" + Hull->Name + ".json"), Men.NearPoints, Men.Posts.size(), Men.Gong, Wrong)) throw std::runtime_error(Wrong);
			Hers = std::make_unique<ShipCrew::Fleet>();
			Hers->bStations = true;
			Hers->Lay(1, std::make_shared<const ShipCrew::Plan>(Men), Hers->KindOf("USA", Men.bCarrier, false), 77u + static_cast<uint32_t>(Key));
			double Clock = 100.0;
			Hers->Begin(Clock, ShipCrew::Eye());
			ShipCrew::Happening Gong;
			Gong.What = ShipCrew::Happening::Is::Stations;
			Gong.At = Clock;
			Hers->Tell(1, Gong);
			for (; Clock < 220.0; Clock += 0.1)
			{
				Hers->Begin(Clock, ShipCrew::Eye());
				if (Hers->Sees(1, { 0.0, 0.0, 5.0 })) Hers->Lies(1, ShipCrew::Lying());
				ShipCrew::Picture None;
				Hers->End(None);
			}
			Mustered += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
		}
		if (const auto Is = Hurts.find(Key); Is != Hurts.end())
		{
			Blows& Of = Is->second;
			const auto Began = std::chrono::steady_clock::now();
			if (Of.Real < 0.0) Of.Real = Of.Told.empty() ? S.T : Of.Told.front().At;
			for (ShipCrew::Happening& One : Of.Told)
			{
				One.At = Of.Clock + std::max(One.At - Of.Real, 0.0);
				Hers->Tell(1, One);
			}
			// (told at the start of a step, she knows it at its end)
			if (!Of.Told.empty()) Lives(*Hers, Of.Clock += 0.01);
			Of.Told.clear();
			while (S.T - Of.Real > 1.0e-6)
			{
				const double Dt = std::min(S.T - Of.Real, 0.25);
				Of.Real += Dt;
				Lives(*Hers, Of.Clock += Dt);
			}
			// (the game's own crews live whether they are filmed or not)
			Mustered += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
		}
		return *Hers;
	};
	std::vector<SeaShow::Show::Leaver> Going;
	// (what the hits leave burning on her deck, as often and as wide as her looks have it: ShipLooks)
	struct Blazes { int Key = -1; SeaSoak::Fire Is; double From = 0.0, Until = 0.0; };
	std::vector<Blazes> Blazing;
	int Bridges = 0, Abreast = 0; // (pictures from a bridge of a ship with two forward turrets, and of those he stands level with the second)
	if (bCrew)
	{
		std::string Why;
		if (!SeaAboard::ReadFaces(AboardBench::Text(std::string(Argv[13]) + "/../../Data/SeaAboard.json"), Faces, Why)) throw std::runtime_error(Why);
		if (bWet && !SeaRush::Read(AboardBench::Text(std::string(Argv[13]) + "/../../Data/SeaRush.json"), Rush, Why)) throw std::runtime_error(Why);
		Blazing.reserve(256);
		Aboard.Of = [&](int Key, SeaAboard::Her& Out)
		{
			const SeaShow::ShipOut* Ship = S.Show->Ship(Key);
			const AboardBench::Hull* Hull = Ship && Ship->bShown && Ship->How != "break" ? HullOf(*Ship) : nullptr;
			if (!Hull || Hull->Men.Posts.empty()) return false;
			// (a ship in two, or gone under, has no deck to stand on: AAirStage::AboardOf. One that is going lies as her end has it)
			ShipEnd::Hers Ending;
			ShipEnd::Pose Goes;
			if (double Since = 0.0, Its = 1.0; Dying.All.count(Key))
			{
				if (!Dying.Goes(Key, S.T, Ending, Since, Its) || Ending.bTorn || Ending.How == "break") return false;
				Goes = ShipEnd::Lies(Ending, Since);
			}
			Out.Decks = &Hull->Decks;
			Out.Men = &Hull->Men;
			Out.Guns = &Hull->Guns;
			if (bWet)
				Out.Barrels = [&S, Hull, Ship](std::vector<SeaSoak::Barrel>& Great)
				{
					const SeaShow::ShipOut* Foe = Ship->Aim >= 0 ? S.Show->Ship(Ship->Aim) : nullptr;
					AboardBench::Barrels(*Hull, Foe ? std::atan2(Foe->At.X - Ship->At.X, Foe->At.Y - Ship->At.Y) * 180.0 / 3.14159265 - Ship->Heading : 0.0, Foe != nullptr, Great);
				};
			if (bTurn)
			{
				Out.Mounts = &Hull->Mounts;
				Out.Lay = [&Lays, Key](int Gun, SeaAboard::Laid& Is)
				{
					const auto Found = Lays.find({ Key, Gun });
					if (Found == Lays.end()) return false;
					Is = { Found->second.Turn, Found->second.Raise };
					return true;
				};
			}
			const auto Known = Faces.find(Hull->Name);
			Out.Seen = Known == Faces.end() ? nullptr : &Known->second;
			if (const auto Places = Rush.find(Hull->Name); Places != Rush.end())
			{
				Out.Rush = &Places->second;
				Out.Foresee = [&, Key, Hull](double Every, int Many, double GongIn, SeaRush::Crew& Then) { return CrewOf(Key, Hull).Foresee(1, Every, Many, GongIn, Then); };
				if (bStruck)
				{
					Out.Suffers = [&, Key, Hull](double Every, int Many, SeaRush::Crew& Then, ShipCrew::Hurt& Hurt)
					{
						if (!Hurts.count(Key)) return false;
						ShipCrew::Fleet& Hers = CrewOf(Key, Hull);
						return Every > 0.0 ? Hers.Foresee(1, Every, Many, -1.0, Then, &Hurt) : Hers.HurtNow(1, Hurt);
					};
				}
			}
			const double H = Ship->Heading * 3.14159265 / 180.0, L = (Ship->Heel - Goes.Roll) * 3.14159265 / 180.0, B = (Ship->Pitch - Goes.Pitch) * 3.14159265 / 180.0;
			const Vec Fore{ std::sin(H), std::cos(H), 0.0 }, Right{ std::cos(H), -std::sin(H), 0.0 }, Top{ 0.0, 0.0, 1.0 };
			Out.Lies.Ahead = Fore * std::cos(B) + Top * std::sin(B);
			const Vec Keel = Top * std::cos(B) - Fore * std::sin(B);
			Out.Lies.Starboard = Right * std::cos(L) - Keel * std::sin(L);
			Out.Lies.Up = Keel * std::cos(L) + Right * std::sin(L);
			Out.Lies.At = Vec{ Ship->At.X, Ship->At.Y, Ship->At.Z + Ship->Heave - Goes.Depth };
			if (bWet)
			{
				for (const Blazes& One : Blazing)
					if (One.Key == Key && S.T < One.Until) Out.Fires.push_back(One.Is);
				const Vec Over{ S.Show->Wind().X - Fore.X * Ship->Speed, S.Show->Wind().Y - Fore.Y * Ship->Speed, 0.0 };
				Out.Air = Vec{ AboardBench::Dot(Over, Out.Lies.Ahead), AboardBench::Dot(Over, Out.Lies.Starboard), 0.0 };
			}
			return true;
		};
		Film.Men = &Aboard;
	}
	std::vector<Taken> Shots;
	double Spent = 0.0, Worst = 0.0;
	int Frames = 0, Big = 0, BigSeen = 0, Down = 0, DownSeen = 0;
	double RailAt = 0.0, RailStood = 0.0; // (seconds in which somebody could stand at a rail as her men go over it)
	int RailShows = -1;
	double RailFrom = 0.0; // (since when the picture is of the ship that goes down, in battle seconds)
	std::vector<std::pair<double, Vec>> Moments; // (a big blow, until it is seen or a second and a half has gone)
	std::vector<bool> Sinks;
	std::set<int> Gone, GoneShown; // (the ships that went down, and those of them given a shot of it)
	double Real = 0.0;

	Waves Sea;
	if (bRides)
	{
		Sea.Carry.Begin(std::max(S.Show->WindSpeed(), 0.5), std::atan2(S.Show->Wind().Y, S.Show->Wind().X), 239, nullptr);
		Sea.Before = [&](double T) { Sea.Carry.Step(T, S.Seen.Eye.X, S.Seen.Eye.Y, Film.On()); };
		for (const SeaShow::ShipOut& Ship : S.Show->Ships())
			if (Ship.Class != "ss") Sea.Carry.Shape(Ship.Key, Ship.Long, -1.0);
		S.Show->SetRider(&Sea);
	}
	SeaGrand::Body Body; // (the man behind the camera, whom the guns shake)
	SeaVeils::Air Haze;  // (the smoke that stands over the battle)
	std::vector<SeaVeils::Puff> Puffs;
	double MostJolt = 0.0, Shaken = 0.0, Filmed = 0.0;
	int MostBlows = 0;
	std::map<int, double> BlewUp, BlewAt; // (magazines: when, and in the film's own seconds)
	struct Slick { double X = 0.0, Y = 0.0, Heading = 0.0, A = 1.0, B = 1.0; };
	std::map<int, Slick> Oil;
	std::vector<std::pair<Slick, double>> Lit; // (the oil the show itself sets alight astern of a struck ship, and until when it burns)
	double OilSeen = 0.0, OilHides = 0.0; // (seconds of film of a ship going down with her oil burning, and of those with it before her)
	double LitSeen = 0.0, LitHides = 0.0; // (and the same with oil near her that the show has lit)
	double Against = 0.0, InLight = 0.0; // (seconds of film with the light behind the ship it shows, and of all that are pictures of her)
	double Dark = 0.0;                   // (and of those in which next to no sun falls on what one sees of her)
	double Shaded = 0.0;                 // (and of those that show the side of her that the sun is not on)
	// (the water of the row "seadrench" as the scene draws it: FHeavyWeather's sheets, thrown by the ships nearest the eye, and the
	// water of every miss that comes down aboard)
	FleetSpray::Settings Sprays;
	Sprays.bSprayRow = true;
	FleetSpray::Spray Spray(Sprays);
	std::vector<FleetSpray::Hull> Bows;
	std::vector<FleetSpray::Call> Calls;
	struct Comes
	{
		int Key = 0;
		double T = 0.0, X = 0.0, Y = 0.0, High = 0.0, Speed = 0.0;
		std::vector<SeaDirector::Aboard::Water::Fall> Falls; // (in her own frame)
		double In = 0.0; // (seconds its column is in the picture)
	};
	std::vector<Comes> Misses;
	int Deluged = 0; // (great ones that came down on a ship's deck, three falls or more)
	S.OnEffects = [&](const std::vector<SeaShow::Fx>& Effects)
	{
		Film.Note(Effects, S.T);
		Haze.Note(Effects, S.T);
		for (const SeaShow::Fx& E : Effects)
			if (E.Kind == FxKind::OilFire && E.What != "sunk") Lit.push_back({ { E.At.X, E.At.Y, 0.0, 0.35 * E.Size, 0.35 * E.Size }, E.Until });
		if (bWet && !bStruck)
			for (const SeaShow::Fx& E : Effects)
			{
				const SeaShow::ShipOut* Struck = E.Kind == FxKind::ShellHit ? S.Show->Ship(E.Key) : nullptr;
				const AboardBench::Hull* On = Struck ? HullOf(*Struck) : nullptr;
				if (!On) continue;
				const double H = Struck->Heading * 3.14159265358979 / 180.0, Roll = std::fmod(E.Key * 0.7548776662 + S.T * 0.5698402910, 1.0);
				const double Along = std::clamp((E.At.X - Struck->At.X) * std::sin(H) + (E.At.Y - Struck->At.Y) * std::cos(H), -0.4 * Struck->Long, 0.38 * Struck->Long), Across = (std::fmod(Roll * 17.0, 1.0) - 0.5) * 0.4 * Struck->Beam;
				double Z = 5.0;
				if (Roll > (E.What == "shell_heavy" ? 0.75 : E.What == "shell_medium" ? 0.45 : 0.18) || std::count_if(Blazing.begin(), Blazing.end(), [&](const Blazes& Of) { return Of.Key == E.Key && S.T < Of.Until; }) > 3) continue;
				SeaAboard::DeckUnder(On->Decks, Along, Across, Z);
				Blazing.push_back({ E.Key, { Vec{ Along, Across, Z }, Struck->Beam * (0.28 + 0.35 * std::fmod(Roll * 31.0, 1.0)) }, S.T, S.T + 70.0 + 120.0 * std::fmod(Roll * 53.0, 1.0) });
			}
		if (bWet)
			for (const SeaShow::Fx& E : Effects)
			{
				if (E.Kind != FxKind::Splash && E.Kind != FxKind::NearMiss) continue;
				const double High = SeaDeluge::HighOf(E.Kind == FxKind::Splash ? SeaSplashRows::Shell(E.What, E.Size, true) : SeaSplashRows::NearMiss(E.What, true));
				for (const SeaShow::ShipOut& Ship : S.Show->Ships())
				{
					if (!Ship.bShown || Ship.Dived > 0.5 || Ship.Doing == SeaShow::Fate::Sinking || Ship.Doing == SeaShow::Fate::Gone) continue;
					const double H = Ship.Heading * 3.14159265358979 / 180.0;
					const uint64_t Seed = static_cast<uint64_t>(static_cast<int64_t>(E.At.X * 16.0)) * 73856093ull ^ static_cast<uint64_t>(static_cast<int64_t>(E.At.Y * 16.0)) * 19349663ull ^ static_cast<uint64_t>(Ship.Key);
					Comes One;
					for (const SeaDeluge::Fall& F : SeaDeluge::Over(E.At.X, E.At.Y, High, { Ship.At.X, Ship.At.Y, H, Ship.Speed, Ship.Long, Ship.Beam }, Seed))
					{
						const double Dx = F.X - Ship.At.X, Dy = F.Y - Ship.At.Y;
						double Z = 0.0;
						const Vec Hers{ Dx * std::sin(H) + Dy * std::cos(H), Dx * std::cos(H) - Dy * std::sin(H), 0.0 };
						const AboardBench::Hull* Hull = HullOf(Ship);
						if (Hull && SeaAboard::DeckUnder(Hull->Decks, Hers.X, Hers.Y, Z)) One.Falls.push_back({ Vec{ Hers.X, Hers.Y, Z }, F.After, F.High });
					}
					if (One.Falls.empty()) continue;
					Deluged += High > 30.0 && One.Falls.size() > 2 ? 1 : 0;
					One.Key = Ship.Key;
					One.T = S.T;
					One.X = E.At.X;
					One.Y = E.At.Y;
					One.High = High;
					One.Speed = Ship.Speed;
					Misses.push_back(One);
				}
			}
		if (bStruck)
			for (const SeaShow::Fx& E : Effects)
			{
				// (ASeaBattle: AAirStage::Hit, and her crew told of it, before the film camera looks)
				const SeaShow::ShipOut* Ship = E.Kind == FxKind::ShellHit || E.Kind == FxKind::BombHit ? S.Show->Ship(E.Key) : nullptr;
				const AboardBench::Hull* Hull = Ship && Ship->bShown && Ship->Class != "ss" && Ship->Doing != SeaShow::Fate::Sinking ? HullOf(*Ship) : nullptr;
				if (!Hull || Hull->Men.Posts.empty() || !Rush.count(Hull->Name)) continue;
				const double H = Ship->Heading * 3.14159265358979 / 180.0, Dx = E.At.X - Ship->At.X, Dy = E.At.Y - Ship->At.Y;
				ShipCrew::Happening Blow;
				Blow.What = ShipCrew::Happening::Is::Strike;
				Blow.At = S.T;
				Blow.Along = std::clamp((Dx * std::sin(H) + Dy * std::cos(H)) / Ship->Long, -0.4, 0.4);
				Blow.Side = E.Normal.X * std::cos(H) - E.Normal.Y * std::sin(H) > 0.0 ? 1 : -1;
				Blow.Hard = E.Kind == FxKind::BombHit || E.What == "shell_heavy" ? 3.0 : E.What == "shell_medium" ? 2.0 : 1.0;
				Hurts[E.Key].Told.push_back(Blow);
				++Landed;
				// (what a hit leaves burning, and how often: ShipLooks.json's shares, in short)
				const double Dice = std::fmod(E.Key * 0.7548776662 + S.T * 0.5698402910, 1.0);
				ShipCrew::Hurt Hurt;
				if (Dice < (Blow.Hard > 2.5 ? 0.75 : Blow.Hard > 1.5 ? 0.45 : 0.18) && CrewOf(E.Key, Hull).HurtNow(1, Hurt) && Hurt.bStruck)
					Blazing.push_back({ E.Key, { Vec{ Hurt.Burst.X, Hurt.Burst.Y, Hurt.Burst.Z }, Ship->Beam * (0.28 + 0.35 * std::fmod(Dice * 31.0, 1.0)) }, S.T, S.T + 70.0 + 120.0 * std::fmod(Dice * 53.0, 1.0) });
			}
		if (bEpic)
			for (const SeaShow::Fx& E : Effects)
				if (const SeaShow::ShipOut* Her = E.Kind == FxKind::Sink ? S.Show->Ship(E.Key) : nullptr; Her && Her->Class != "ss")
				{
					Dying.Sink(*Her, E.What, S.T);
					// (the show is told when her hull is under, as the scene tells it: ASeaBattle, FxKind::Sink)
					const auto& Told = Dying.All.at(Her->Key);
					if (const double HullFor = ShipEnd::Under(Told.Is, Her->Long); HullFor < 1.0e8) S.Show->HullUnder(E.Key, HullFor * Told.Pace, Told.Is.Down, ShipEnd::Stands(Told.Is) * Told.Pace);
					if (E.What == "explode") { BlewUp[E.Key] = S.T; BlewAt[E.Key] = Real; }
				}
		// (her men go over the side that stands higher, as the game has it: ASeaBattle, AAirStage::CrewLeaves)
		Going.clear();
		if (bEpic) S.Show->Leavers(Going);
		for (const SeaShow::Show::Leaver& Her : Going)
			if (const auto Ends = Dying.All.find(Her.Ship); Ends != Dying.All.end()) S.Show->OverSide(Her.Ship, Ends->second.Is.Side);
		const double RailLast = std::exchange(RailAt, S.T);
		// (is there a rail to stand at beside men who leave a ship? In one that breaks in two, or has the sea at her rail, there is none)
		// (and for as long as a picture of it takes: four seconds)
		const auto Dry = [&Dying, &S](int Key, const auto& Lies, const Vec& At)
		{
			ShipEnd::Hers Is;
			double T = 0.0, Hers = 1.0;
			if (!Dying.Goes(Key, S.T, Is, T, Hers)) return true;
			const ShipEnd::Pose Has = ShipEnd::Lies(Is, T), Will = ShipEnd::Lies(Is, T + 4.0 / std::max(Hers, 0.01));
			const double Turn = 3.14159265 / 180.0;
			return Lies.Point(At).Z - (Will.Depth - Has.Depth) - At.X * (std::sin(Will.Pitch * Turn) - std::sin(Has.Pitch * Turn)) + At.Y * (std::sin(Will.Roll * Turn) - std::sin(Has.Roll * Turn)) > 1.0;
		};
		if (bCrew)
			for (const SeaShow::Show::Leaver& Her : Going)
			{
				SeaAboard::Her Ship;
				SeaDirector::Aboard::Rail Rail;
				// (and while somebody goes over it: before the first of them jumps there is nothing to see there. Nor while another ship's
				// end is the picture, or she is seen going down from a way off for as long as that takes, or in her last seconds)
				const bool bJump = std::any_of(S.Show->Men().begin(), S.Show->Men().end(), [&Her](const SeaShow::ManOut& Man) { return Man.Ship == Her.Ship && Man.Doing == SeaShow::Swim::Jump; });
				const SeaDirector::Kind Shows = Film.Showing();
				if (const int Is = Shows == SeaDirector::Kind::Sinking ? Film.On() : -1; Is != RailShows)
				{
					RailShows = Is;
					RailFrom = S.T;
				}
				const bool bElse = Shows == SeaDirector::Kind::LastOf || (Film.On() == Her.Ship ? Shows == SeaDirector::Kind::Sinking && S.T - RailFrom < 7.0 : Shows == SeaDirector::Kind::Sinking || Shows == SeaDirector::Kind::Blast);
				if (bJump && !bElse && S.T > Her.Start + 2.0 && S.T < Her.End && Aboard.Of(Her.Ship, Ship) && ((SeaAboard::ByRail(Ship, 1, Vec(), 0u, Rail) && Dry(Her.Ship, Ship.Lies, Rail.At)) || (SeaAboard::ByRail(Ship, -1, Vec(), 0u, Rail) && Dry(Her.Ship, Ship.Lies, Rail.At)))) RailStood += std::min(S.T - RailLast, 0.5);
			}
		for (const SeaShow::Fx& E : Effects)
		{
			if (!bCrew || E.Kind != FxKind::Gun) continue;
			const int Key = (E.Key - ShipGuns::StreamBase) / 64;
			const SeaShow::ShipOut* Ship = S.Show->Ship(Key);
			const AboardBench::Hull* Hull = Ship ? HullOf(*Ship) : nullptr;
			if (!Hull) continue;
			ShipGunPlaces::Ship& Hers = LightGuns.try_emplace(Key, Hull->Guns).first->second;
			const double H = Ship->Heading * 3.14159265 / 180.0, Dx = E.At.X - Ship->At.X, Dy = E.At.Y - Ship->At.Y, Ax = E.Aim.X - E.At.X, Ay = E.Aim.Y - E.At.Y;
			const int Gun = Hers.Of((E.Key & 63) / 2, Dx * std::sin(H) + Dy * std::cos(H), Dx * std::cos(H) - Dy * std::sin(H), Ax * std::sin(H) + Ay * std::cos(H), Ax * std::cos(H) - Ay * std::sin(H), S.T);
			if (Gun < 0) continue;
			const int N = Hers.Places()[static_cast<size_t>(Gun)].N;
			if (const auto Lies = Lays.find({ Key, N }); Lies != Lays.end())
			{
				const auto Of = std::find_if(Hull->Mounts.Mounts.begin(), Hull->Mounts.Mounts.end(), [N](const ShipGunMounts::Mount& M) { return M.N == N; });
				ShipGunMounts::Follow(Lies->second, *Of, Ax * std::sin(H) + Ay * std::cos(H), Ax * std::cos(H) - Ay * std::sin(H), E.Aim.Z - E.At.Z, S.T);
				if (!ShipGunMounts::Fires(Lies->second, *Of)) continue;
			}
			Aboard.Fires(Key, N, S.T, Vec{ E.Aim.X, E.Aim.Y, E.Aim.Z });
			FiredAt[{ Key, N }] = S.T;
		}
		if (bGrand) Body.Hear(Effects, S.T);
		if (Shots.empty() || D.Looking() != SeaAdmiral::View::Film) return;
		Taken& Now = Shots.back();
		for (const SeaShow::Fx& E : Effects)
		{
			if (E.Kind == FxKind::Salvo && E.Key == Film.On()) ++Now.Fired;
			const SeaShow::ShipOut* On = S.Show->Ship(Film.On());
			if (E.Kind == FxKind::Splash && On && std::hypot(E.At.X - On->At.X, E.At.Y - On->At.Y) < 500.0) ++Now.Splashes;
			const bool bBlow = E.Kind == FxKind::TorpedoHit || E.Kind == FxKind::BombHit || (E.Kind == FxKind::ShellHit && E.Size >= 180.0) || E.Kind == FxKind::Sink;
			if (!bBlow) continue;
			if (E.Key == Film.On()) ++Now.Hits;
			++Big;
			Down += E.Kind == FxKind::Sink ? 1 : 0;
			if (E.Kind == FxKind::Sink) Gone.insert(E.Key);
			const SeaShow::ShipOut* Hers = S.Show->Ship(E.Key);
			Moments.emplace_back(Real, Hers ? Vec{ Hers->At.X, Hers->At.Y, 8.0 } : Vec{ E.At.X, E.At.Y, 8.0 });
			Sinks.push_back(E.Kind == FxKind::Sink);
		}
	};
	S.Show->Columns.Filmed(); // (as the game with the row "seafling")
	S.Film = [&](double Dt)
	{
		const double Was = Mustered;
		const auto Began = std::chrono::steady_clock::now();
		// (one in two of the ships that sink is set alight as she goes, as AAirStage::Sink does it)
		SeaLiveEye::Seen In = S.Looking(Dt);
		In.Alight.Of = [](const void*, int Key) { return (Key / 64 + Key) % 2 == 0; };
		In.Great = { [](const void* Of, int Key, std::vector<double>& Ahead) { return (*static_cast<const std::function<bool(int, std::vector<double>&)>*>(Of))(Key, Ahead); }, &TurretsOf };
		const SeaLiveEye::Shot P = Film.Frame(In, S.T);
		if (std::vector<double> Ahead; P.bCut && bGrand && Film.Showing() == SeaDirector::Kind::Bridge && TurretsOf(Film.On(), Ahead) && Ahead.size() > 1)
		{
			const SeaShow::ShipOut& Ship = *S.Show->Ship(Film.On());
			const double H = Ship.Heading * 3.14159265 / 180.0, Stands = (P.Eye.X - Ship.At.X) * std::sin(H) + (P.Eye.Y - Ship.At.Y) * std::cos(H);
			std::sort(Ahead.begin(), Ahead.end(), std::greater<>());
			if (Ahead[1] > 0.0 && Ahead[1] > Ahead[0] - 0.13 * Ship.Long)
			{
				++Bridges;
				Abreast += Stands > Ahead[1] - 0.07 * Ship.Long ? 1 : 0;
			}
		}
		S.Show->Columns.Kept = Film.KeepsColumns();
		S.Show->Columns.KeptWithin = Film.KeepsWithin();
		const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count() - (Mustered - Was);
		Spent += Ms;
		Worst = std::max(Worst, Ms);
		++Frames;
		return P;
	};

	// (the quiet minutes at the ships' own pace, the time made good at the cuts: ASeaBattle::StepLive with the row "seagrand")
	double EndRuns = 0.0, Quiet = 0.0, QuietFrom = -1.0, QuietTo = 0.0, Fastest = 0.0, Leapt = 0.0, WasT = S.T;
	int Leaps = 0, OffCut = 0;
	// (and the same of the chase, once a fleet has broken off: the ships lost in it, and those a leap went past)
	double Chase = 0.0, ChaseFrom = -1.0, ChaseTo = 0.0, ChaseFastest = 0.0, ChaseLeapt = 0.0;
	int ChaseLeaps = 0, ChaseOffCut = 0, Losses = 0, Passed = 0;
	size_t Told = 0;
	if (bGrand)
	{
		S.Stroll = SeaGrand::Stroll;
		S.Rolling = [&]() { return Film.Rolling(); };
		S.Ends = [&](double Dt) { return Film.Ends(Dt, S.Live.Desk().Chases()); };
		S.Leave = [&]() { Film.Leave(); };
		if (bEpic) S.Holds = [&]() { return Film.Holds(); };
		if (bEpic) S.Awaits = [&]() { return Film.Awaits(); };
		S.OnRunOn = S.OnEffects;
	}

	std::FILE* Out = Argc > 10 ? std::fopen(Argv[10], "w") : nullptr;
	const double Dt = 1.0 / 30.0;
	Vec WasWay, WasTurn;
	double WasPace = -1.0, LeastUp = 1e9;
	double SkipAt = -1.0, SkipFrom = 0.0, SkipTo = 0.0, BackAt = -1.0;
	size_t ShotsBefore = 0;
	double NearestWater = 1e9, MostRoll = 0.0;
	std::string RolledIn;
	int Steady = 0, Bad = 0, Inside = 0, BadAt = 0;
	double NextOrder = 3.0;
	bool bPictured = false;
	while (!S.Live.Over() && Real < 1500.0)
	{
		Real += Dt;
		if (D.Waiting()) { D.Press("begin"); continue; }
		if (Real > NextOrder && NextOrder > 0.0)
		{
			// (the staff's fight: every ship at the enemy's nearest, once; then he sits back and watches)
			for (const SeaShow::ShipOut& Ship : S.Show->Ships())
				if (Ship.Side == S.Side && Ship.Slot == 0) { D.Press("pick:" + std::to_string(Ship.Piece)); break; }
			D.Press("clear");
			D.Press("film");
			NextOrder = -1.0;
		}
		if (D.AsksChase(0.5)) D.Press("no");
		if (Speed && D.Pace() > 0.0 && D.Pace() < 8.0 && D.Pace() != Speed) D.Press("speed:" + std::to_string(Speed));
		// (N in the middle of a filmed quiet minute: out of the film, over the rest of it, and back into the film at the first gun)
		if (bSkip && SkipAt < 0.0 && Real > 14.0 && D.Hurries() && Film.Rolling())
		{
			Is(D.Press("nextmoment"), "N is taken while the film rolls");
			SkipAt = Real;
			SkipFrom = S.T;
			ShotsBefore = Shots.size();
		}
		else if (SkipAt >= 0.0 && BackAt < 0.0 && Real > SkipAt + 0.1 && Shots.size() > ShotsBefore)
		{
			BackAt = Real;
			SkipTo = Shots.back().At;
		}
		const bool bHurries = D.Hurries(), bChases = D.Chases();
		S.Frame(Dt);
		if (bTurn)
		{
			// (as the stage turns them: at a cut to a gun those of hers that fire are on their planes at once, and swing on from there;
			// away from her they stand as they were built)
			if (S.Seen.bCut)
			{
				Lays.clear();
				std::vector<std::pair<int, Vec>> On;
				SeaAboard::Her Ship;
				if (Film.AtGun() > 0) Aboard.Aims(Film.On(), Film.AtGun(), S.T, On);
				if (!On.empty() && Aboard.Of(Film.On(), Ship))
					for (const auto& [Gun, Aim] : On)
						if (const ShipGunMounts::Mount* Of = SeaAboard::MountOf(Ship, Gun))
						{
							ShipGunMounts::Lay& Lies = Lays[{ Film.On(), Gun }];
							const Vec To = Aim - Ship.Lies.At;
							ShipGunMounts::Follow(Lies, *Of, AboardBench::Dot(To, Ship.Lies.Ahead) - Of->Fore, AboardBench::Dot(To, Ship.Lies.Starboard) - Of->Right, AboardBench::Dot(To, Ship.Lies.Up) - Of->Up, S.T);
							ShipGunMounts::Settle(Lies, *Of);
						}
			}
			else if (SeaAboard::Her Ship; !Lays.empty() && Aboard.Of(Lays.begin()->first.first, Ship))
				for (auto& [Whose, Lies] : Lays) ShipGunMounts::Move(Lies, *SeaAboard::MountOf(Ship, Whose.second), S.T - WasT, S.T);
		}
		const double Went = S.T - WasT;
		WasT = S.T;
		if (bGrand && bHurries && Film.Rolling() && D.Looking() == SeaAdmiral::View::Film)
		{
			if (QuietFrom < 0.0) QuietFrom = S.T;
			Quiet += Dt;
			QuietTo = S.T;
			if (Went > 1.0)
			{
				++Leaps;
				Leapt = std::max(Leapt, Went);
				OffCut += S.Seen.bCut ? 0 : 1;
			}
			// (a leap of less than a second, at a cut, is one too)
			else if (Quiet > 0.2 && !S.Seen.bCut) Fastest = std::max(Fastest, Went / Dt);
		}
		const bool bChased = bGrand && bChases && Film.Rolling() && D.Looking() == SeaAdmiral::View::Film;
		if (bChased)
		{
			if (ChaseFrom < 0.0) ChaseFrom = S.T;
			Chase += Dt;
			ChaseTo = S.T;
			if (Went > 1.0)
			{
				++ChaseLeaps;
				ChaseLeapt = std::max(ChaseLeapt, Went);
				ChaseOffCut += S.Seen.bCut ? 0 : 1;
			}
			else if (Chase > 0.2 && !S.Seen.bCut) ChaseFastest = std::max(ChaseFastest, Went / Dt);
		}
		for (; Told < S.Rec.Views.size() && S.Rec.Views[Told].Head.T <= S.T + 1e-9; ++Told)
			for (const SeaShow::Event& E : S.Rec.Views[Told].Events)
				if (bChased && (E.What == "sea:sunk" || E.What == "sea:burning"))
				{
					++Losses;
					Passed += Went > 1.0 ? 1 : 0;
				}
		// (a ship's end at the pace such things have, whatever the battle runs at)
		if (Film.Holds() > 0.0 && Film.Age() > 0.1) EndRuns = std::max(EndRuns, Went / Dt);
		if (D.Looking() != SeaAdmiral::View::Film || !Film.Rolling()) { Steady = 0; continue; }
		const SeaLiveEye::Shot& P = S.Seen;
		const Vec Way = (P.Look - P.Eye).Unit();
		const SeaShow::ShipOut* On = S.Show->Ship(Film.On());
		if (P.bCut || Shots.empty())
		{
			Taken New;
			New.What = Film.Showing();
			New.On = Film.On();
			New.With = Film.With();
			New.Whom = On ? On->Nation + " " + On->Class : "?";
			New.At = S.T;
			New.Due = On ? On->NextSalvo : -1.0;
			New.Way = New.What == SeaDirector::Kind::Sweep ? Film.SweepsBy() : -1;
			Shots.push_back(New);
			Steady = 0;
			bPictured = false;
		}
		Taken& Now = Shots.back();
		if (Now.What == SeaDirector::Kind::Sinking || Now.What == SeaDirector::Kind::Blast || Now.What == SeaDirector::Kind::LastOf) GoneShown.insert(Now.On);
		if (Now.What == SeaDirector::Kind::LastOf)
		{
			ShipEnd::Hers Is;
			double T = 0.0, Its = 1.0;
			if (Dying.Goes(Now.On, S.T, Is, T, Its))
			{
				const ShipEnd::Pose Lies = ShipEnd::Lies(Is, T);
				if (Now.Frames == 0) Now.Took = T;
				Now.How = Is.How;
				Now.Sank = T;
				Now.Rose = std::max(Now.Rose, Is.bTorn ? ShipTorn::Lies(T, true, 0.25 * 200.0, Is.High).Rise : std::max(std::fabs(Lies.Pitch), Lies.Break));
				Now.Lay = std::max(Now.Lay, std::fabs(Lies.Roll));
			}
		}
		Now.For += Dt;
		++Now.Frames;
		if (On && Now.Due >= 0.0 && Now.Fired == 0 && (Now.Idle > 0.0 || (S.T < Now.Due - 0.1 && (On->NextSalvo < 0.0 || On->NextSalvo > Now.Due + 2.0)))) Now.Idle += Dt;
		if ((Now.What == SeaDirector::Kind::Strike || Now.What == SeaDirector::Kind::Torpedo) && On)
			for (const double When : { 1.0, 2.0 })
				if (Now.For >= When && Now.For - Dt < When)
				{
					Haze.Settle(*S.Show, S.T, [](int Which) { return (Which / 64 + Which) % 2 == 0; });
					Haze.Stands(*S.Show, S.T, 0.0, Puffs);
					const double H = On->Heading * 3.14159265 / 180.0;
					double Sum = 0.0;
					for (const double Ahead : { -0.4, -0.2, 0.0, 0.2, 0.4 }) Sum += SeaVeils::Air::Hides(Puffs, P.Eye, Vec{ On->At.X + Ahead * On->Long * std::sin(H), On->At.Y + Ahead * On->Long * std::cos(H), 0.05 * On->Long });
					Now.Veil = std::max(Now.Veil, Sum / 5.0);
				}
		if (!P.Eye.Finite() || !P.Look.Finite() || !(P.Lens > 5.0) || P.Lens > 90.0) { ++Bad; BadAt = static_cast<int>(Shots.size()); }
		LeastUp = std::min(LeastUp, P.Eye.Z);
		int Key = -1;
		const double Off = SeaLiveEye::NearestHull(S.Looking(Dt), P.Eye.X, P.Eye.Y, &Key);
		const SeaShow::ShipOut* Near = S.Show->Ship(Key);
		if (OnDeck(Now.What))
		{
			const auto Round = FiredAt.find({ Now.On, Film.AtGun() });
			Now.Rounds += Round != FiredAt.end() && S.T - Round->second < 0.35 ? Dt : 0.0;
			for (const SeaShow::ManOut& Man : S.Show->Men()) Now.Heads += Man.Ship == Now.On && Man.Doing == SeaShow::Swim::Jump && std::hypot(Man.At.X - P.Eye.X, Man.At.Y - P.Eye.Y) < 45.0 ? 1.0 : 0.0;
			Now.High = Now.Frames == 1 ? P.Eye.Z : std::min(Now.High, P.Eye.Z);
			SeaAboard::Her Ship;
			SeaAboard::Crew Men;
			SeaAboard::Laid Lies;
			// (the way to the sun, as she lies now)
			const auto SunOn = [&Film](const SeaAboard::Her& Hers)
			{
				const double From = Film.SunFrom * 3.14159265 / 180.0, High = Film.SunUp * 3.14159265 / 180.0;
				const Vec To{ std::sin(From) * std::cos(High), std::cos(From) * std::cos(High), std::sin(High) };
				return Vec{ AboardBench::Dot(To, Hers.Lies.Ahead), AboardBench::Dot(To, Hers.Lies.Starboard), AboardBench::Dot(To, Hers.Lies.Up) };
			};
			if (Now.What == SeaDirector::Kind::Drench || Now.What == SeaDirector::Kind::Blow || Now.What == SeaDirector::Kind::Hoses)
				for (int K = 0; K < 2; ++K)
					if (const double When = K == 0 ? 1.0 : 3.6; Now.For >= When && Now.For - Dt < When && Aboard.Of(Now.On, Ship))
					{
						Shines(Ship, P, SunOn(Ship), Now.Steel[K], Now.Lit[K], Now.Bars[K]);
						// (those that burned before it opened: a shell may come in while it stands)
						Ship.Fires.clear();
						for (const Blazes& One : Blazing)
							if (One.Key == Now.On && S.T < One.Until && One.From < Now.At - 0.1) Ship.Fires.push_back(One.Is);
						const auto Hers = [&Ship](const Vec& V) { return Vec{ AboardBench::Dot(V, Ship.Lies.Ahead), AboardBench::Dot(V, Ship.Lies.Starboard), AboardBench::Dot(V, Ship.Lies.Up) }; };
						const Vec Looks = Hers(Way);
						const SeaSoak::Blaze Is = SeaSoak::Burns(Hers(P.Eye - Ship.Lies.At), std::atan2(Looks.Y, Looks.X) * 180.0 / 3.14159265, std::asin(std::clamp(Looks.Z, -1.0, 1.0)) * 180.0 / 3.14159265, P.Lens, Ship.Fires, Ship.Air);
						Now.Flames = std::max(Now.Flames, Is.bBurnt ? 1.0 : Is.Flames);
						Now.Smoke = std::max(Now.Smoke, Is.Smoke);
					}
			if (Film.AtGun() > 0 && Aboard.Of(Now.On, Ship))
			{
				if (Ship.Lay) Ship.Lay(Film.AtGun(), Lies);
				if (Now.Frames == 1) Now.Turned = Lies.Turn;
				SeaAboard::CrewOf(Ship, Film.AtGun(), Men, Lies);
				const Vec Off3 = P.Eye - Ship.Lies.At;
				Now.Clear = std::min(Now.Clear, SeaAboard::ClearOf(Men, { AboardBench::Dot(Off3, Ship.Lies.Ahead), AboardBench::Dot(Off3, Ship.Lies.Starboard), AboardBench::Dot(Off3, Ship.Lies.Up) }));
				const auto In = [&](const Vec& Hers)
				{
					double Across = 0.0, Up = 0.0;
					const Vec At = Ship.Lies.Point(Hers);
					return S.OnScreen(At.X, At.Y, At.Z, Across, Up);
				};
				Now.Manned += std::all_of(Men.Heads.begin(), Men.Heads.end(), In) ? Dt : 0.0;
				Now.Muzzle += In(Men.Muzzle) ? Dt : 0.0;
				if (Now.Frames == 1 && !Men.Heads.empty())
				{
					Now.Shone = 0.0;
					for (const Vec& Head : Men.Heads) Now.Shone += SeaSoak::SunAt(Head - Vec{ 0.0, 0.0, 0.25 }, SunOn(Ship), [&Ship](double Hx, double Hy) { double Z = 0.0; return SeaAboard::DeckUnder(*Ship.Decks, Hx, Hy, Z) ? Z : 0.0; });
					Now.Shone /= static_cast<double>(Men.Heads.size());
				}
			}
		}
		else if (Near && Off < 2.0 && P.Eye.Z < std::clamp(0.155 * Near->Long, 8.0, 42.0) && Near->Down < 0.3) ++Inside;
		double X = 0.0, Y = 0.0;
		// (whom it shows is in the picture; behind a torpedo or an aircraft she is only where it goes)
		// (and from her own bridge it is her forward guns that are)
		const bool bAboard = Now.What == SeaDirector::Kind::Bridge || Now.What == SeaDirector::Kind::Watch;
		// (a boat that lies under her bow sees that go by, and then the wall of her side)
		const bool bUnder = bGrand && Now.What == SeaDirector::Kind::Bow;
		// (and where her bow goes into a sea it is that)
		const bool bDips = Now.What == SeaDirector::Kind::Plunge;
		const double Fore = On ? (bAboard ? 0.27 : bUnder ? 0.2 : bDips ? 0.35 : 0.0) * On->Long : 0.0, OnHead = On ? On->Heading * 3.14159265 / 180.0 : 0.0;
		// (the sweep comes to rest beside her bridge: over her forward guns)
		const auto There = [&](double Ahead, double Up) { return S.OnScreen(On->At.X + Ahead * std::sin(OnHead), On->At.Y + Ahead * std::cos(OnHead), Up, X, Y); };
		// (of a ship in her last act both ends of what still stands over the sea, and then the place where her last air comes up)
		ShipEnd::Hers Ending;
		double EndT = 0.0, EndPace = 1.0;
		const bool bActs = On && Now.What == SeaDirector::Kind::LastOf && Dying.Goes(Now.On, S.T, Ending, EndT, EndPace);
		// (her oil burns where the stage lays it, AAirStage::BurnOil, from when she lies still: between the camera and her it would hide her)
		if (bEpic)
			for (const SeaShow::ShipOut& One : S.Show->Ships())
				if (One.Doing == SeaShow::Fate::Sinking && One.bLies && One.Class != "ss" && !Oil.count(One.Key))
				{
					const double Head = One.Heading * 3.14159265 / 180.0, Aside = ShipEnd::OilSide(Head, S.Show->WindFrom()) * ShipEnd::OilOff(One.Beam, One.Long, 0.12 * One.Long);
					Oil[One.Key] = { One.At.X + Aside * std::cos(Head), One.At.Y - Aside * std::sin(Head), Head, 0.3 * One.Long, 0.12 * One.Long };
				}
		if (On && (Now.What == SeaDirector::Kind::LastOf || Now.What == SeaDirector::Kind::Sinking))
		{
			auto Through = [&](const Slick& Lies)
			{
				bool bThrough = false;
				for (double K = 0.02; K < 1.0; K += 0.02)
				{
					const double Dx = std::lerp(P.Eye.X, On->At.X, K) - Lies.X, Dy = std::lerp(P.Eye.Y, On->At.Y, K) - Lies.Y;
					bThrough = bThrough || std::hypot((Dx * std::sin(Lies.Heading) + Dy * std::cos(Lies.Heading)) / Lies.A, (Dx * std::cos(Lies.Heading) - Dy * std::sin(Lies.Heading)) / Lies.B) < 1.0;
				}
				return bThrough;
			};
			if (const auto Hers = Oil.find(Now.On); Hers != Oil.end())
			{
				OilSeen += Dt;
				OilHides += Through(Hers->second) ? Dt : 0.0;
			}
			if (std::any_of(Lit.begin(), Lit.end(), [&](const auto& One) { return S.T < One.second && std::hypot(One.first.X - On->At.X, One.first.Y - On->At.Y) < 400.0; }))
			{
				LitSeen += Dt;
				LitHides += std::any_of(Lit.begin(), Lit.end(), [&](const auto& One) { return S.T < One.second && Through(One.first); }) ? Dt : 0.0;
			}
		}
		if (bActs)
		{
			double Aft = ShipEnd::LastAir(Ending, On->Long).Where * On->Long, Rest = Aft;
			ShipEnd::Shows(Ending, EndT, On->Long, Aft, Rest);
			if (!There(Aft, 2.0) || !There(Rest, 2.0)) Now.Lost += Dt;
		}
		else if (On && bGrand && Now.What == SeaDirector::Kind::Column)
		{
			// (a line of battle is looked at past the ship at its head, if more of them show so: two of hers are in it, whichever they are)
			int Hers = 0;
			for (const SeaShow::ShipOut& One : S.Show->Ships()) Hers += One.Side == On->Side && One.Down < 0.3 && One.Class != "ss" && S.OnScreen(One.At.X, One.At.Y, 6.0, X, Y) ? 1 : 0;
			if (Hers < 2) Now.Lost += Dt;
		}
		else if (On && !OnDeck(Now.What) && On->Doing != SeaShow::Fate::Gone && !There(Fore, bAboard ? 10.0 : 6.0) && !(Now.What == SeaDirector::Kind::Sweep && There(0.27 * On->Long, 10.0))) Now.Lost += Dt;
		if (On && !OnDeck(Now.What) && Now.What != SeaDirector::Kind::LowSide && Now.What != SeaDirector::Kind::Column && !bAboard)
		{
			// (the first sweep stands on the side the enemy is not on, or on the sun's: it is told and not counted)
			const double Counts = Now.What == SeaDirector::Kind::Sweep ? 0.0 : Dt;
			// (she is a black shape where the sun stands behind her)
			const double Behind = std::fabs(std::remainder(std::atan2(P.Eye.X - On->At.X, P.Eye.Y - On->At.Y) - Film.SunFrom * 3.14159265 / 180.0, 2.0 * 3.14159265));
			InLight += Counts;
			Against += Behind > 2.3 ? Counts : 0.0;
			const double Lies = On->Heading * 3.14159265 / 180.0, Shown = std::sin(std::atan2(P.Eye.X - On->At.X, P.Eye.Y - On->At.Y) - Lies);
			const bool bShaded = Shown * std::sin(Film.SunFrom * 3.14159265 / 180.0 - Lies) < 0.0;
			// (nor does it help her much that the sun grazes that side: how squarely it falls on the side and on the end that he sees)
			const double Sun_ = Film.SunFrom * 3.14159265 / 180.0 - Lies, View = std::cos(std::atan2(P.Eye.X - On->At.X, P.Eye.Y - On->At.Y) - Lies), Side_ = std::fabs(Shown), End_ = 0.3 * std::fabs(View);
			const double Falls = (Side_ * std::max(Shown > 0.0 ? std::sin(Sun_) : -std::sin(Sun_), 0.0) + End_ * std::max(View > 0.0 ? std::cos(Sun_) : -std::cos(Sun_), 0.0)) / (Side_ + End_);
			Dark += Falls < 0.2 ? Counts : 0.0;
			Now.Dark += Falls < 0.2 ? Dt : 0.0;
			Shaded += bShaded ? Counts : 0.0;
			Now.Shade += bShaded ? Dt : 0.0;
			Now.Black += Behind > 2.3 ? Dt : 0.0;
		}
		if (std::fabs(P.Roll) > MostRoll)
		{
			MostRoll = std::fabs(P.Roll);
			RolledIn = std::string(SeaDirector::NameOf(Now.What)) + ", " + Now.Whom + ", " + std::to_string(static_cast<int>(S.T)) + " s";
		}
		if (bGrand)
		{
			const SeaGrand::Jolt J = Body.Feel(P.Eye, S.T, Dt, P.Lens, 1.0);
			const double Off2 = std::max(std::fabs(J.Pitch), std::fabs(J.Yaw)) / P.Lens; // (a share of the picture)
			MostJolt = std::max(MostJolt, Off2);
			Shaken += Off2 > 0.004 ? Dt : 0.0;
			Filmed += Dt;
			Now.Shake = std::max(Now.Shake, Off2);
			MostBlows = std::max(MostBlows, Body.Count());
		}
		if (Now.What == SeaDirector::Kind::Bow || Now.What == SeaDirector::Kind::Plunge || Now.What == SeaDirector::Kind::LowSide || Now.What == SeaDirector::Kind::NearMiss || Now.What == SeaDirector::Kind::Blast || Now.What == SeaDirector::Kind::LastOf)
		{
			const double Under = std::atan(std::tan(0.5 * P.Lens * 3.14159265 / 180.0) / (16.0 / 9.0)) - std::asin(std::clamp(Way.Z, -1.0, 1.0));
			if (Under > 0.0) NearestWater = std::min(NearestWater, P.Eye.Z / std::tan(Under));
		}
		if (On && Now.Frames == 30)
		{
			Now.Bear = std::remainder(std::atan2(P.Eye.X - On->At.X, P.Eye.Y - On->At.Y) - On->Heading * 3.14159265 / 180.0, 2.0 * 3.14159265);
			Now.Off = std::hypot(P.Eye.X - On->At.X, P.Eye.Y - On->At.Y) / On->Long;
			Now.Sort = Now.Whom + std::to_string(std::lround(On->Long));
		}
		if (On && Now.Frames == 30) Now.Share = 2.0 * std::atan(0.5 * On->Long / std::max((Vec{ On->At.X, On->At.Y, 0.0 } - P.Eye).Length(), 1.0)) * 180.0 / 3.14159265 / P.Lens;
		for (size_t K = 0; K < Moments.size();)
		{
			const bool bSeen = (Moments[K].second - P.Eye).Length() < 3000.0 && S.OnScreen(Moments[K].second.X, Moments[K].second.Y, Moments[K].second.Z, X, Y);
			if (!bSeen && Real - Moments[K].first < 1.5) { ++K; continue; }
			BigSeen += bSeen ? 1 : 0;
			DownSeen += bSeen && Sinks[K] ? 1 : 0;
			Moments.erase(Moments.begin() + static_cast<long>(K));
			Sinks.erase(Sinks.begin() + static_cast<long>(K));
		}
		const Vec Turn = (Way - WasWay) * (1.0 / Dt);
		Steady = P.bCut || S.Live.Pace() != WasPace ? 0 : Steady + 1;
		if (bWet)
		{
			Bows.clear();
			for (const SeaShow::ShipOut& Ship : S.Show->Ships())
			{
				FleetSpray::Hull& One = Bows.emplace_back();
				One.Key = Ship.Key;
				One.Class = Ship.Class;
				One.Long = Ship.Long;
				One.Beam = Ship.Beam;
				One.X = Ship.At.X;
				One.Y = Ship.At.Y;
				One.Heading = Ship.Heading * 3.14159265358979 / 180.0;
				One.Speed = Ship.Speed;
				One.Heave = Ship.Heave - Ship.Dived;
				One.Pitch = Ship.SeaPitch;
				One.WaterAtStem = Ship.StemSea;
				One.bTableRide = !S.Show->Ridden() || Ship.Class == "ss";
				One.bThrows = Ship.bShown && (Ship.Doing == SeaShow::Fate::Line || Ship.Doing == SeaShow::Fate::Limping) && (Ship.Class != "ss" || Ship.Dive.empty() || Ship.Dive == "surfaced");
			}
			FleetSpray::Wind Blows;
			Blows.U = S.Show->WindSpeed();
			Blows.From = S.Show->WindFrom();
			Spray.Step(S.T, Bows, P.Eye.X, P.Eye.Y, Blows, false, Calls);
			// (a sheet is a call for either side of her)
			int WasKey = -1;
			for (const FleetSpray::Call& C : Calls)
			{
				if (C.Key != Now.On || C.Key == WasKey) continue;
				WasKey = C.Key;
				++Now.Sheets;
				Now.Top = std::max(Now.Top, C.Top);
				const bool bIn = S.OnScreen(C.X, C.Y, 1.0, X, Y) && S.OnScreen(C.X, C.Y, 0.8 * C.Top, X, Y);
				Now.SheetsIn += bIn ? 1 : 0;
				if (bIn && Now.Sheet1 < 0.0) Now.Sheet1 = Now.For;
			}
			if (Now.What == SeaDirector::Kind::Blow || Now.What == SeaDirector::Kind::Hoses)
			{
				SeaAboard::Her Ship;
				SeaRush::Crew Are;
				ShipCrew::Hurt Hurt;
				if (Aboard.Of(Now.On, Ship) && Ship.Suffers && Ship.Suffers(0.0, 0, Are, Hurt))
				{
					const auto In = [&](const ShipCrew::Place& Hers, double Up)
					{
						const Vec At = Ship.Lies.Point(Vec{ Hers.X, Hers.Y, Hers.Z + Up });
						return S.OnScreen(At.X, At.Y, At.Z, X, Y);
					};
					if (Now.What == SeaDirector::Kind::Blow)
					{
						if (Now.Frames == 1) Now.Risen = Hurt.Ago;
						Now.Burst += Now.For < 1.0 && Hurt.bStruck && (In(Hurt.Burst, 1.5) || In(Hurt.Burst, 4.0)) ? Dt : 0.0;
						const Vec To = Ship.Lies.Point(Vec{ Hurt.Burst.X, Hurt.Burst.Y, Hurt.Burst.Z + 1.0 });
						if (Now.Frames == 1) Now.Wet = (To - P.Eye).Length();
					}
					else
					{
						bool bTeam = false, bFire = false;
						for (const ShipCrew::Hurt::Party& Team : Hurt.Parties)
							if (Team.Plays >= 0.0 && Team.Plays < 0.6 && In(Team.Front, 1.4)) bTeam = true;
						for (const SeaSoak::Fire& One : Ship.Fires) bFire = bFire || In({ One.At.X, One.At.Y, One.At.Z }, 0.8);
						Now.Teamed += bTeam && bFire ? Dt : 0.0;
					}
					std::vector<SeaSoak::Barrel> Great;
					Ship.Barrels(Great);
					for (const SeaSoak::Barrel& G : Great)
					{
						const Vec From = P.Eye - Ship.Lies.Point(G.Muzzle), Along = Ship.Lies.Point(G.Muzzle) - Ship.Lies.Point(G.Muzzle - G.Way);
						Now.Bore = std::min(Now.Bore, (From - Along * std::clamp(From.X * Along.X + From.Y * Along.Y + From.Z * Along.Z, -G.Long, 0.0)).Length());
					}
					if (Now.Frames % 5 == 1 && Ship.Foresee(0.5, 0, -1.0, Are))
						for (const ShipCrew::Foreseen& Man : Are.front())
						{
							const Vec Feet = Ship.Lies.Point(Vec{ Man.Feet.X, Man.Feet.Y, Man.Feet.Z }), Up = Ship.Lies.Up * static_cast<double>(Man.High), Off3 = P.Eye - Feet;
							const double Along = std::clamp((Off3.X * Up.X + Off3.Y * Up.Y + Off3.Z * Up.Z) / std::max(Up.X * Up.X + Up.Y * Up.Y + Up.Z * Up.Z, 0.01), 0.0, 1.0);
							Now.Pass = std::min(Now.Pass, (Off3 - Up * Along).Length());
							const Vec At = Feet + Up * 0.8;
							Now.Crowd += (At - P.Eye).Length() < 30.0 && S.OnScreen(At.X, At.Y, At.Z, X, Y) ? 5.0 : 0.0;
						}
				}
			}
			if (Now.What == SeaDirector::Kind::Drench)
			{
				SeaAboard::Her Ship;
				if (Aboard.Of(Now.On, Ship))
				{
					// (the shells of one salvo go in together: the one filmed is one of them)
					Now.Water = 0;
					double White = 0.0;
					for (Comes& One : Misses)
					{
						if (One.Key != Now.On || One.T < Now.At - 0.6 || One.T > Now.At + 0.02) continue;
						// (its foot, or as much of it as goes up over the rail and past the picture's upper edge)
						const bool bStands = S.OnScreen(One.X, One.Y, 6.0, X, Y) || S.OnScreen(One.X, One.Y, 0.3 * One.High, X, Y) || S.OnScreen(One.X, One.Y, 0.6 * One.High, X, Y);
						One.In += S.T - One.T < 4.0 && bStands ? Dt : 0.0;
						if (Now.Frames == 1 || One.In > Now.Column) Now.Risen = Now.At - One.T;
						Now.Column = std::max(Now.Column, One.In);
						Now.Water += static_cast<int>(One.Falls.size());
						if (S.T - One.T > 1.4 && S.T - One.T < 3.4)
						{
							const double Dx = One.X - P.Eye.X, Dy = One.Y - P.Eye.Y, Half = 0.5 * P.Lens * 3.14159265 / 180.0, Wide = std::atan(0.45 * One.High / std::max(std::hypot(Dx, Dy), 1.0));
							const double Aside = std::fabs(std::remainder(std::atan2(Dx, Dy) - std::atan2(P.Look.X - P.Eye.X, P.Look.Y - P.Eye.Y), 2.0 * 3.14159265));
							White = std::max(White, std::max(0.0, std::min(Aside + Wide, Half) - std::max(Aside - Wide, -Half)) / (2.0 * Half));
						}
						for (const SeaDirector::Aboard::Water::Fall& F : One.Falls)
						{
							if (S.T - One.T < F.After || S.T - Went - One.T >= F.After) continue;
							const Vec At = Ship.Lies.Point(F.At + Vec{ 0.0, 0.0, 0.35 * F.High });
							Now.Wet = std::min(Now.Wet, std::hypot(At.X - P.Eye.X, At.Y - P.Eye.Y));
							Now.WaterIn += S.OnScreen(At.X, At.Y, At.Z, X, Y) ? 1 : 0;
						}
					}
					Now.White += White * Dt;
					Now.Hung += White > 0.0 ? Dt : 0.0;
					std::vector<SeaSoak::Barrel> Great;
					if (Ship.Barrels) Ship.Barrels(Great);
					for (const SeaSoak::Barrel& G : Great)
					{
						const Vec From = P.Eye - Ship.Lies.Point(G.Muzzle), Along = Ship.Lies.Point(G.Muzzle) - Ship.Lies.Point(G.Muzzle - G.Way);
						Now.Bore = std::min(Now.Bore, (From - Along * std::clamp(From.X * Along.X + From.Y * Along.Y + From.Z * Along.Z, -G.Long, 0.0)).Length());
					}
					if (SeaRush::Crew Are; Now.Frames % 10 == 1 && Ship.Foresee && Ship.Foresee(0.5, 0, -1.0, Are))
						for (const ShipCrew::Foreseen& Man : Are.front())
						{
							const Vec At = Ship.Lies.Point(Vec{ Man.Feet.X, Man.Feet.Y, Man.Feet.Z + 0.8 * static_cast<double>(Man.High) });
							Now.Crowd += (At - P.Eye).Length() < 30.0 && S.OnScreen(At.X, At.Y, At.Z, X, Y) ? 10.0 : 0.0;
						}
				}
			}
		}
		if (Steady > 3)
		{
			const double Kick = (Turn - WasTurn).Length() / Dt * 180.0 / 3.14159265 / (P.Lens / 45.0);
			Now.Kick = std::max(Now.Kick, Kick);
		}
		WasWay = Way;
		WasTurn = Turn;
		WasPace = S.Live.Pace();
		if (Out && !bPictured && Now.For > (bGrand && Now.What == SeaDirector::Kind::Rise ? 8.0 : 2.6)) // (a rise over the fleets, near its end)
		{
			bPictured = true;
			std::fprintf(Out, "shot %zu %s | %s | battle %.0f\neye %.2f %.2f %.2f look %.2f %.2f %.2f lens %.2f\nwind %.4f %.4f\n", Shots.size(), SeaDirector::NameOf(Now.What), Now.Whom.c_str(), S.T, P.Eye.X, P.Eye.Y, P.Eye.Z,
				P.Look.X, P.Look.Y, P.Look.Z, P.Lens, S.Show->Wind().X, S.Show->Wind().Y);
			for (const SeaShow::ShipOut& Ship : S.Show->Ships())
				if (Ship.bShown && Ship.Doing != SeaShow::Fate::Gone)
					std::fprintf(Out, "ship %d %.2f %.2f %.2f %.3f %.3f %.3f %.2f %.2f %.2f %s %s %d %.3f %d\n", Ship.Key, Ship.At.X, Ship.At.Y, Ship.Heave, Ship.Heading, Ship.Heel, Ship.Pitch, Ship.Long, Ship.Beam, Ship.Speed, Ship.Class.c_str(),
						Ship.Nation.c_str(), Ship.bBurning ? 1 : 0, Ship.Down, Ship.Side);
			std::fprintf(Out, "end\n");
		}
	}
	if (Out) std::fclose(Out);

	std::map<std::string, int> Kinds;
	std::set<int> Whom;
	double Total = 0.0, Kick = 0.0, Lost = 0.0;
	int Hits = 0, HitsSeen = 0, Parties = 0, PartiesSeen = 0, HitsFouled = 0, HitsDim = 0, Brief = 0;
	int Plunges = 0, Threw = 0, Drenches = 0, Drenched = 0, Fouled = 0;
	int Decked = 0, GunShots = 0, Still = 0, Empty = 0, Glared = 0, Cropped = 0, Dim = 0, Dull = 0, Blank = 0, Barred = 0, Scorched = 0;
	int Short = 0, Long = 0, Twice = 0, Again = 0, Wide = 0, WideHit = 0, Under = 0, UnderHit = 0, CalledOff = 0, Lingers = 0;
	std::string KickIn;
	for (size_t I = 0; I < Shots.size(); ++I)
	{
		const Taken& T = Shots[I];
		++Kinds[SeaDirector::NameOf(T.What)];
		Whom.insert(T.On);
		Total += T.For;
		if (T.What != SeaDirector::Kind::Torpedo && T.What != SeaDirector::Kind::Strike) Lost += T.Lost;
		Short += T.For < 2.9 && I + 1 < Shots.size() ? 1 : 0;
		Long += T.For > (T.What == SeaDirector::Kind::LastOf ? 15.7 : T.What == SeaDirector::Kind::Sweep ? 14.4 : 13.4) ? 1 : 0;
		if (T.What == SeaDirector::Kind::LastOf)
			std::printf("    her last: a %s that goes by \"%s\", from her %.0fth second to her %.0fth, %.1f s of film: stands up %.0f degrees, lies over %.0f\n", T.Whom.c_str(), T.How.c_str(), T.Took, T.Sank, T.For, T.Rose, T.Lay);
		if (I > 0 && Shots[I - 1].What == T.What && Shots[I - 1].On == T.On) ++Twice;
		// (the same picture as an earlier one: the same sort of shot of the same sort of ship, from within 25 degrees of there and as near)
		Again += !T.Sort.empty() && std::any_of(Shots.begin(), Shots.begin() + static_cast<std::ptrdiff_t>(I), [&T](const Taken& Of)
			{ return Of.What == T.What && Of.Sort == T.Sort && std::fabs(std::remainder(Of.Bear - T.Bear, 2.0 * 3.14159265)) < 25.0 * 3.14159265 / 180.0 && Of.Off < 1.4 * T.Off && T.Off < 1.4 * Of.Off; }) ? 1 : 0;
		// (the last picture may be cut short by the battle's end)
		const bool bCutShort = bEpic && &T == &Shots.back() && T.For < 2.9;
		if (!bCutShort && (T.What == SeaDirector::Kind::Broadside || T.What == SeaDirector::Kind::Bridge || T.What == SeaDirector::Kind::LowSide || T.What == SeaDirector::Kind::Shoulder))
		{
			// (a salvo that the battle calls off is no fault of the film's, if it goes on to something else)
			const bool bCalledOff = bGrand && T.Fired == 0 && T.Idle > 0.0;
			++(bCalledOff ? CalledOff : Wide);
			WideHit += T.Fired > 0;
			// (its three seconds, and one more where the next thing worth a look is that near)
			Lingers += bCalledOff && T.Idle > 4.3 ? 1 : 0;
		}
		if (T.What == SeaDirector::Kind::UnderFire || T.What == SeaDirector::Kind::NearMiss || T.What == SeaDirector::Kind::Bracket) { ++Under; UnderHit += T.Splashes + T.Hits > 0; }
		if (T.Kick > Kick) { Kick = T.Kick; KickIn = std::string(SeaDirector::NameOf(T.What)) + " (shot " + std::to_string(I + 1) + ")"; }
		if (std::getenv("SEA_DIRECTOR_WORDS"))
			std::printf("    %3zu %-14s %-7s battle %5.0f, %4.1f s, fills %.2f, off the picture %.1f s, fired %d, splashes %d, hits %d, kick %.0f, shaken %.1f%%, against the light %.1f s, her shaded side %.1f s, dark %.1f s\n", I + 1, SeaDirector::NameOf(T.What), T.Whom.c_str(), T.At, T.For, T.Share, T.Lost, T.Fired,
				T.Splashes, T.Hits, T.Kick, 100.0 * T.Shake, T.Black, T.Shade, T.Dark);
		if (T.What == SeaDirector::Kind::Plunge)
		{
			++Plunges;
			// (the first sea may go by under her: he waits for the next, and she is seen to throw that)
			Threw += T.SheetsIn > 0 && (T.Sheet1 < 4.0 || (T.Sheet1 < 6.0 && T.For - T.Sheet1 > 2.0)) ? 1 : 0;
			std::printf("    into a sea: a %s, %.0f s into the battle, for %.1f s: %d sheets, %d of them in the picture, the first %.1f s after it opens, %.0f m high at most; she fills %.2f of it, kick %.0f\n", T.Whom.c_str(), T.At, T.For, T.Sheets,
				T.SheetsIn, T.Sheet1, T.Top, T.Share, T.Kick);
		}
		if (T.What == SeaDirector::Kind::Drench)
		{
			// (one that the battle's own end cuts off before the water can come down is not counted)
			const bool bCutOff = &T == &Shots.back() && T.For < 3.0;
			Drenches += bCutOff ? 0 : 1;
			Drenched += !bCutOff && T.WaterIn > 0 && T.Column > 1.0 ? 1 : 0;
			Fouled += T.Bore < 1.0 ? 1 : 0;
			std::printf("    drenched: a %s, %.0f s into the battle, for %.1f s: the column %.2f s old as it opens, and in the picture for %.1f s; %d of %d falls in the picture, none nearer than %.0f m; her great guns %.1f m off at least; %.1f men in it, %.1f m over the sea at least, kick %.0f; she fills %.2f and then %.2f of it, the sun on %.2f and %.2f of that; the water %.2f of its width; a boat or a mast %.2f and then %.2f of its middle; her own flames %.2f of it, their smoke %.2f\n",
				T.Whom.c_str(), T.At, T.For, T.Risen, T.Column, T.WaterIn, T.Water, T.Wet, std::min(T.Bore, 99.0), T.Crowd / std::max(T.Frames, 1), T.High, T.Kick, T.Steel[0], T.Steel[1], T.Lit[0], T.Lit[1], T.White / std::max(T.Hung, 0.01), T.Bars[0], T.Bars[1], T.Flames, T.Smoke);
			Blank += T.White > 0.65 * T.Hung ? 1 : 0;
			Barred += T.Bars[0] + T.Bars[1] > 0.5 ? 1 : 0;
			Scorched += T.Flames > 0.25 || T.Smoke > 0.7 ? 1 : 0;
			Dim += T.Steel[0] * T.Lit[0] + T.Steel[1] * T.Lit[1] < 0.15 * (T.Steel[0] + T.Steel[1]) ? 1 : 0;
		}
		else if (T.What == SeaDirector::Kind::Blow || T.What == SeaDirector::Kind::Hoses)
		{
			const bool bBlow = T.What == SeaDirector::Kind::Blow, bCutOff = &T == &Shots.back() && T.For < 3.0;
			(bBlow ? Hits : Parties) += bCutOff ? 0 : 1;
			HitsSeen += bBlow && !bCutOff && T.Burst > 0.75 * std::min(T.For, 1.0) && T.Risen < 0.35 ? 1 : 0;
			PartiesSeen += !bBlow && !bCutOff && T.Teamed > 0.6 * T.For ? 1 : 0;
			// (she breaks in two under them, or another blows up: that is the greater picture)
			const SeaDirector::Kind Next = &T != &Shots.back() ? (&T)[1].What : T.What;
			const bool bToAnEnd = Next == SeaDirector::Kind::Sinking || Next == SeaDirector::Kind::LastOf || Next == SeaDirector::Kind::Blast;
			Brief += !bCutOff && !bToAnEnd && T.For < 2.9 ? 1 : 0;
			HitsFouled += T.Bore < 1.0 || T.Pass < 0.45 ? 1 : 0;
			// (men on a hose may stand black before their fire, that is a picture; a burst over a black deck is none)
			HitsDim += bBlow && T.Steel[0] * T.Lit[0] + T.Steel[1] * T.Lit[1] < 0.1 * (T.Steel[0] + T.Steel[1]) ? 1 : 0;
			std::printf("    %s: a %s, %.0f s into the battle, for %.1f s: %s %.1f s; %.1f men in it, the nearest %.1f m from the glass; her great guns %.1f m off at least; %.1f m over the sea, kick %.0f; she fills %.2f and %.2f of it, the sun on %.2f and %.2f of that\n",
				SeaDirector::NameOf(T.What), T.Whom.c_str(), T.At, T.For, bBlow ? Said("the burst %.0f m off and %.2f s old, in the picture for", T.Wet, T.Risen).c_str() : "hose and fire in the picture for", bBlow ? T.Burst : T.Teamed,
				T.Crowd / std::max(T.Frames, 1), T.Pass, std::min(T.Bore, 99.0), T.High, T.Kick, T.Steel[0], T.Steel[1], T.Lit[0], T.Lit[1]);
		}
		else if (OnDeck(T.What))
		{
			++Decked;
			std::printf("    among them: %s of a %s, %.0f s into the battle, for %.1f s: the gun fires for %.1f s of it, %.1f men going over near it, %.1f m over the sea at least, kick %.0f\n", SeaDirector::NameOf(T.What), T.Whom.c_str(), T.At, T.For,
				T.Rounds, T.Heads / std::max(T.Frames, 1), T.High, T.Kick);
			if (T.What == SeaDirector::Kind::GunCrew)
			{
				std::printf("      turned %.0f degrees as it opens; the barrel points %.0f past the camera at least; the men in the picture for %.1f s, the muzzle for %.1f; the sun on %.2f of them\n", T.Turned, T.Clear, T.Manned, T.Muzzle, T.Shone);
				Dull += T.Shone < 0.3 ? 1 : 0;
				Glared += T.Clear < 15.0 ? 1 : 0;
				Cropped += T.Manned < 0.85 * T.For ? 1 : 0;
			}
			GunShots += T.What == SeaDirector::Kind::GunCrew ? 1 : 0;
			// (how long its burst lasts nobody can foretell, but he doesn't linger beside a silent one, nor open on it)
			Still += T.What == SeaDirector::Kind::GunCrew && (T.Rounds < 0.1 || (T.Rounds < 0.35 * T.For && T.For > 4.3)) ? 1 : 0;
			Empty += T.What == SeaDirector::Kind::OverSide && T.Heads < 0.6 * T.Frames ? 1 : 0;
		}
	}
	std::printf("  %s/%s %s seed %s %s-%s pace %s: %.0f battle s, %zu shots of %.1f s, %zu ships;", Argv[3], Argv[4], Argv[5], Argv[6], Argv[7], Argv[8], Argv[9], S.T, Shots.size(), Total / std::max(static_cast<double>(Shots.size()), 1.0), Whom.size());
	for (const auto& [Name, N] : Kinds) std::printf(" %s %d,", Name.c_str(), N);
	std::printf(" guns seen %d of %d, falls %d of %d, blows %d of %d, sinkings %d of %d, least %.1f m up, kick %.0f, %.3f ms a frame, worst %.2f\n", WideHit, Wide, UnderHit, Under, BigSeen, Big, DownSeen, Down, LeastUp, Kick,
		Spent / std::max(Frames, 1), Worst);
	Is(Shots.size() > 10, "it films the battle");
	Is(Bad == 0, Said("every picture is a picture: %.0f are not (shot %.0f)", Bad, BadAt));
	Is(LeastUp > 2.0 && Inside == 0, Said("the camera never under 2 m (%.1f) nor in a ship (%.0f frames)", LeastUp, Inside));
	if (bGrand)
	{
		// (it goes down at her with a dive bomber, out of the smoke of others or into her own: black pictures, until 26 December 2026)
		double Veil = 0.0;
		int Runs = 0;
		for (const Taken& T : Shots)
			if (T.What == SeaDirector::Kind::Strike || T.What == SeaDirector::Kind::Torpedo)
			{
				++Runs;
				// (over the sea with a torpedo the guns she fires in that very moment are a sight, and their smoke with them; and one
				// that is left at once, as something greater happens elsewhere, is no picture yet)
				if (T.For > 2.5 && (T.What == SeaDirector::Kind::Strike || T.Fired == 0)) Veil = std::max(Veil, T.Veil);
			}
		Is(Veil < 0.6, Said("behind a torpedo or an aircraft one sees the ship it goes at: smoke hides %.2f of her at the most", Veil));
		if (Runs > 0) std::printf("  behind a torpedo or an aircraft: %d shots, smoke hides %.2f of the ship at the most\n", Runs, Veil);
	}
	Is(Lost < 0.03 * Total, Said("whom it shows is in the picture: lost %.1f of %.0f s", Lost, Total));
	Is(Short <= static_cast<int>(Shots.size()) / 12 && Long == 0, Said("no shot too short (%.0f under 2.9 s) or too long (%.0f)", Short, Long));
	Is(Kick < 900.0, Said("no jolt: %.0f degrees a second squared, ", Kick) + KickIn);
	Is(Kinds.size() >= 5, Said("%.0f kinds of shot", static_cast<double>(Kinds.size())));
	Is(Twice <= static_cast<int>(Shots.size()) / 12, Said("hardly ever the same shot of the same ship twice running: %.0f", Twice));
	if (bGrand) Is(Again * 11 <= static_cast<int>(Shots.size()) * 3, Said("a ship is seldom shown again as she was shown before: %.0f of %.0f", Again, static_cast<double>(Shots.size())));
	// (one may be missed in any battle: a ship told to hold her fire, her enemy lost in the smoke, when the camera stands there)
	Is(WideHit * 10 >= Wide * 9 || Wide - WideHit <= 1, Said("a broadside shot has its broadside: %.0f of %.0f", WideHit, Wide));
	Is(UnderHit * 4 >= Under * 3, Said("a ship under fire has shells falling round her: %.0f of %.0f", UnderHit, Under));
	if (bGrand)
	{
		Is(Lingers == 0, Said("a ship whose salvo is called off is left: %.0f of %.0f are not", Lingers, CalledOff));
		Is(Abreast == 0, Said("from her bridge he sees both her forward turrets before him: %.0f of %.0f", Bridges - Abreast, Bridges));
		Is(NearestWater > 20.0, Said("down on the water no sea nearer than 20 m is in the picture: %.1f m", NearestWater));
		// (a destroyer rocks hard as she is struck, and he who stands aboard with her)
		Is(MostRoll > 0.3 && MostRoll < (bStruck ? 15.0 : 12.0), Said("the picture leans with the boat and the ship: %.1f degrees at most", MostRoll) + " (" + RolledIn + ")");
		// (felt when something goes off near, and still between: a picture that never stands still says nothing)
		std::printf("  shaken: %.1f%% of the picture at most, more than 0.4%% of it for %.0f of %.0f s, %d blows at once at most\n", 100.0 * MostJolt, Shaken, Filmed, MostBlows);
		Is(MostJolt > 0.005 && MostJolt < 0.026, Said("the guns shake the camera, and never throw it off: %.1f%% of the picture", 100.0 * MostJolt));
		Is(Shaken < 0.35 * Filmed, Said("it stands still between: shaken %.0f of %.0f s", Shaken, Filmed));
		if (Quiet > 10.0)
		{
			std::printf("  the quiet: %.0f battle s in %.1f s, %d leaps of %.0f s at most\n", QuietTo - QuietFrom, Quiet, Leaps, Leapt);
			Is(Fastest < 1.01, Said("the ships keep their own pace before the first shot: %.2f times", Fastest));
			Is(Leaps > 0 && OffCut == 0 && Leapt < 100.0, Said("time leaps at the cuts alone: %.0f times, %.0f off them", Leaps, OffCut));
			// (a last shot begun just before the first contact is let run its time)
			Is(Quiet < (QuietTo - QuietFrom) / 8.0 + 9.0, Said("and nobody waits longer for it than at eight times the pace: %.1f s for %.0f", Quiet, QuietTo - QuietFrom));
		}
		if (Chase > 5.0)
		{
			std::printf("  the chase: %.0f battle s in %.1f s, %d leaps of %.0f s at most, %d ships lost\n", ChaseTo - ChaseFrom, Chase, ChaseLeaps, ChaseLeapt, Losses);
			Is(ChaseFastest < 1.01, Said("the ships keep their own pace in the chase too: %.2f times", ChaseFastest));
			Is(ChaseOffCut == 0 && ChaseLeapt < 100.0, Said("time leaps at the cuts alone there: %.0f times, %.0f off them", ChaseLeaps, ChaseOffCut));
			Is(Passed == 0, Said("and never past a ship that is lost: %.0f of %.0f", Passed, Losses));
		}
		const int Grand = Kinds["into a sea"] + Kinds["drenched"] + Kinds["under her bow"] + Kinds["from her bridge"] + Kinds["low broadside"] + Kinds["near miss"] + Kinds["blowing up"] + Kinds["going under"] + Kinds["past her guns"] + Kinds["bracketed"];
		Is(Grand * 6 >= static_cast<int>(Shots.size()), Said("the grand shots are there: %.0f of %.0f", Grand, static_cast<double>(Shots.size())));
	}
	else Is(MostRoll == 0.0 && NearestWater == 1e9, "nothing of the grand shots without their row");
	if (bCrew)
	{
		// (a battle whose light guns never fire, and whose ships leave no rail to stand at, has no such place)
		if (!FiredAt.empty() || RailStood > 4.0) Is(Decked + Kinds["drenched"] > 0, Said("her men are filmed from among them: %.1f s at a rail to be had", RailStood));
		// (it is left as soon as it falls silent: one such shot is no fault, also in a battle that has only two)
		Is(Still * 3 <= std::max(GunShots, 3), Said("the gun filmed is one that fires: %.0f of %.0f stand still", Still, GunShots));
		// (now and then no crew that fires has the sun on it)
		Is(Dull * 3 <= std::max(GunShots, 3), Said("the crew filmed stands in the sun: %.0f of %.0f do not", Dull, GunShots));
		Is(Glared == 0, Said("no barrel points into the camera: %.0f of %.0f do", Glared, GunShots));
		Is(Cropped * 5 <= GunShots, Said("the men who serve it stay in the picture: not in %.0f of %.0f", Cropped, GunShots));
		// (no crew tells this film where at her rail men stand, as the game's does (Her::Rail; sea_aboard's test holds that), so now and
		// then it looks at a place where few go: one such shot is no fault, also in a battle that has only the one)
		Is(Empty * 3 <= std::max(Decked - GunShots, 3), Said("men go over while her rail is filmed: %.0f of %.0f without", Empty, Decked - GunShots));
		Is(Decked * 6 <= static_cast<int>(Shots.size()), Said("a few of the shots, no more: %.0f of %.0f", Decked, static_cast<double>(Shots.size())));
	}
	else Is(Decked == 0, "nobody is filmed from her deck without the row");
	if (bWet)
	{
		const int Force = FleetSpray::BeaufortOf(S.Show->WindSpeed(), false);
		std::printf("  water over the bow: force %d; %d of %d shots of a bow with its sheet, %d of %d of a deck with its water; %d great misses came down on a deck; the crews set to their stations in %.0f ms\n", Force, Threw, Plunges, Drenched, Drenches, Deluged,
			Mustered);
		Is(Threw * 8 >= Plunges * 7 || Plunges - Threw <= 1, Said("a bow is filmed as it throws a sheet: %.0f of %.0f", Threw, Plunges));
		Is(Drenched * 8 >= Drenches * 7 || Drenches - Drenched <= 1, Said("a deck is filmed as the water comes down on it: %.0f of %.0f", Drenched, Drenches));
		// (now and then every place that shows the water lies in her shade)
		Is(Dim * 4 <= std::max(Drenches, 4), Said("a deck is filmed where the sun is on her: %.0f of %.0f are dark", Dim, Drenches));
		// (a salvo may stand all round her)
		Is(Blank * 3 <= std::max(Drenches, 3), Said("the water stands beside something, and is not the whole picture: %.0f of %.0f are white", Blank, Drenches));
		Is(Barred * 6 <= std::max(Drenches, 6), Said("no lifeboat, mast or seaplane of hers stands in its middle: %.0f of %.0f", Barred, Drenches));
		Is(Scorched * 6 <= std::max(Drenches, 5), Said("nor do her own fires' flames or their smoke: %.0f of %.0f", Scorched, Drenches));
		Is(Fouled == 0, Said("none of her great guns swings against the camera: %.0f times", Fouled));
	}
	else Is(Plunges + Drenches == 0, "nothing of the row \"seadrench\" without it");
	if (bStruck)
	{
		std::printf("  struck: %d hits on ships of the battle, %d of them seen from the deck; %d of %d fire parties with their fire\n", Landed, Hits, PartiesSeen, Parties);
		Is(HitsSeen * 8 >= Hits * 7 || Hits - HitsSeen <= 1, Said("a hit is cut to as it bursts, and the burst is in the picture: %.0f of %.0f", HitsSeen, Hits));
		Is(PartiesSeen * 8 >= Parties * 7 || Parties - PartiesSeen <= 1, Said("a fire party is filmed with its water on the fire: %.0f of %.0f", PartiesSeen, Parties));
		Is(HitsFouled == 0, Said("nobody walks through the camera, and no great gun swings against it: %.0f times", HitsFouled));
		Is(HitsDim * 3 <= std::max(Hits, 3), Said("nor is she a black deck: %.0f of %.0f", HitsDim, Hits));
		Is(Brief * 4 <= std::max(Hits + Parties, 4), Said("they stand long enough to be understood: %.0f of %.0f do not", Brief, Hits + Parties));
		Is((Hits + Parties) * 5 <= static_cast<int>(Shots.size()) + 5, Said("a few of the shots, no more: %.0f of %.0f", Hits + Parties, static_cast<double>(Shots.size())));
		Is(Landed < 25 || Hits + Parties > 0, Said("a battle with %.0f hits has one seen from the deck", Landed));
	}
	else Is(Kinds["struck aboard"] + Kinds["fire party"] == 0, "nothing of the row \"seadamage\" without it");
	const int Epic = Kinds["blowing up"] + Kinds["going under"] + Kinds["past her guns"] + Kinds["bracketed"] + Kinds["sweeping in"];
	if (bEpic)
	{
		Is(!Shots.empty() && Shots.front().What == SeaDirector::Kind::Sweep && Kinds["sweeping in"] == 1, "the film opens with the sweep along his flagship, and has it once");
		// (run.sh reads this line: the films of many battles do not all begin alike)
		if (Shots.size() > 3) std::printf("  the opening: way %d, then %s, %s, %s\n", Shots.front().Way, SeaDirector::NameOf(Shots[1].What), SeaDirector::NameOf(Shots[2].What), SeaDirector::NameOf(Shots[3].What));
		int Seen = 0, Ends = 0, Lasts = 0;
		for (const auto& [Key, When] : BlewUp)
			for (const Taken& T : Shots)
				if (T.What == SeaDirector::Kind::Blast && T.On == Key) { ++Seen; Is(T.At - When < 16.0 && T.For > 2.0, Said("a magazine is seen at once: %.1f s after", T.At - When)); break; }
		// (one that goes up as the battle ends has nobody left to see her)
		for (const auto& [Key, When] : BlewAt)
			if (Real - When < 2.0) BlewUp.erase(Key);
		// (one may go while another does: of two that go up within moments of each other he can look at one)
		std::vector<double> Goes;
		for (const auto& [Key, When] : BlewUp) Goes.push_back(When);
		std::sort(Goes.begin(), Goes.end());
		int Chances = 0;
		for (double Before = -1.0e9; const double When : Goes)
			if (When - Before > 8.0)
			{
				++Chances;
				Before = When;
			}
		Is(Chances < 2 ? Seen >= Chances : 3 * Seen >= 2 * Chances, Said("a ship that blows up is seen whole: %.0f of %.0f", Seen, static_cast<double>(BlewUp.size())));
		for (const Taken& T : Shots)
			if (T.What == SeaDirector::Kind::LastOf) { ++Lasts; Ends += T.Rose > 9.0 || T.Lay > 40.0 || T.How == "sink"; }
		Is(Ends == Lasts, Said("a ship's last is filmed as she stands up, rolls over or slides under: %.0f of %.0f", Ends, Lasts));
		// (it is lit in the moment her way is off her, to leeward of how she lies then: a wind along her decks, or a hull that swings as
		// she stops, lays it on the camera's side now and then, and the camera is gone from there within three seconds)
		Is(OilHides < 0.1 * OilSeen + 3.1, Said("the oil that burns beside her does not hide her: %.1f of %.1f s", OilHides, OilSeen));
		Is(LitHides < 0.1 * LitSeen + 3.1, Said("nor does the oil that burns on the way she came: %.1f of %.1f s", LitHides, LitSeen));
		Is(EndRuns < 1.01, Said("a ship goes down at her own pace: %.2f times", EndRuns));
		Is(Epic >= 3, Said("the shots of the row are there: %.0f of %.0f", Epic, static_cast<double>(Shots.size())));
		// (more of it where the wind blows toward the sun: a ship that goes down burns to leeward, so the camera stands to windward of her)
		const double Apart = std::fabs(std::remainder(S.Show->WindFrom() - Film.SunFrom * 3.14159265 / 180.0, 2.0 * 3.14159265));
		Is(Against < (Apart > 1.9 ? 0.25 : 0.2) * InLight, Said("the light is seldom behind the ship it shows: %.0f of %.0f s", Against, InLight));
		// (a black hull on grey: twelve battles had 16 parts of 100 of it before how squarely the sun falls was weighed, 9 since)
		if (Film.SunUp > 6.0 && InLight > 60.0) Is(Dark < 0.3 * InLight, Said("nor does it show her for long where next to no sun falls on her: %.0f of %.0f s", Dark, InLight));
		std::printf("  epic: %d of %zu shots; %zu blew up, %d seen; %d of a ship's last; against the light %.0f, her shaded side %.0f of %.0f s, dark %.0f; behind burning oil %.1f of %.1f s, and on her way %.1f of %.1f s\n", Epic, Shots.size(), BlewUp.size(), Seen, Lasts, Against, Shaded, InLight, Dark,
			OilHides, OilSeen, LitHides, LitSeen);
	}
	else Is(Epic == 0, "nothing of the row \"seaepic\" without it");
	if (bSkip) Is(BackAt > 0.0 && BackAt - SkipAt < 6.0 && SkipTo > SkipFrom + 60.0, Said("N passes the filmed quiet over, and the film is back: %.1f s for %.0f of the battle's", BackAt - SkipAt, SkipTo - SkipFrom));
	int Shown = 0;
	for (const int Key : Gone) Shown += GoneShown.count(Key) ? 1 : 0;
	// (at x4 there are half as many shots to give)
	Is((Speed == 4 ? 3 : 2) * Shown >= static_cast<int>(Gone.size()), Said("%.0f of %.0f ships that went down are shown going down", Shown, static_cast<double>(Gone.size())));
	Is(Spent / std::max(Frames, 1) < 0.25, Said("it costs little: %.3f ms a frame", Spent / std::max(Frames, 1)));
	std::printf("film: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
