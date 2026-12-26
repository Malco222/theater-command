// The attacks on ships, filmed (AIR-SCENE.md item 149, the row flyShipFilm; Battle/AirShipFilm says when, and from where).
// 24 December 2026, the Mac's own pictures of Midway: the torpedo planes and the dive bombers the battle turns on were never
// on the screen; the strategy camera held a formation, and a carrier burned somewhere under it.
//  - ShipLook, each frame before the effects are played: the watch is told how long his hand has been off the camera and
//    whether anything else has it. Its shot is laid by BombEyeAim, as the bomb run's own eye is, and given up the same way;
//    while it is on the clock keeps the player's pace and says what is seen (Tick, ShipFilmTag).
//  - ShipTracks, in the same place: the torpedoes' white tracks on the sea, the ground kit's trail of the kind "torpedo_track"
//    (air_trails in Content/Effects/battle-fx.json), one at a ship for each torpedo that strikes her and two that miss.
//  - ShipStruckSide, as a torpedo's hit is played: the side of her its track came from, for her column of water and her list.
// It needs "Ships are struck as the bombs land" (flyShipStruck). Looks only: nothing the rules count reads any of it. Off
// (-TheaterAirNoShipFilm), nothing here runs.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirShipFilm.h"
#include "Battle/AirStage.h"
#include "Battle/LandLive.h"
#include "Effects/BattleEffects.h"
#include "TheaterCommand.h"

static bool ShipFilmOn()
{
	return FLandLive::RuleNow(TEXT("flyShipFilm"));
}

void AAirBattle::ShipFilmRead()
{
	FAirBattleState& S = *State;
	S.bShipFilm = ShipFilmOn() && S.Show.ShipStruck();
	S.ShipFilm = AirShipFilm();
	S.Torpedoes = AirTorpedoTracks();
	S.TracksLaid = 0;
	S.TracksOn.clear();
	S.FilmQuiet = 0.0;
	if (S.bShipFilm)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"The attacks on ships, filmed\" (flyShipFilm) on: the camera goes in with a torpedo plane once, and down with a dive bomber twice at the most; torpedoes leave their tracks on the sea."));
	}
	else if (ShipFilmOn())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"The attacks on ships, filmed\" (flyShipFilm) is asked for, but not \"Ships are struck as the bombs land\" (flyShipStruck), which it needs: left out."));
	}
}

const char* AAirBattle::ShipFilmTag() const
{
	switch (State->ShipFilm.Of())
	{
	case AirShipFilm::Take::Torpedoes:
		return "THE TORPEDO PLANES GO IN";
	case AirShipFilm::Take::Dive:
		return "THE DIVE BOMBERS GO DOWN";
	case AirShipFilm::Take::Ship:
		return "THE BOMBS COME DOWN";
	default:
		return "";
	}
}

void AAirBattle::ShipTracks()
{
	FAirBattleState& S = *State;
	const double Now = S.Show.AirNow();
	S.Torpedoes.Watch(S.Show);
	FBattleEffects* Kit = GroundKit();
	if (!Kit)
	{
		return;
	}
	const std::vector<AirTorpedoTracks::Track>& Tracks = S.Torpedoes.All;
	for (; S.TracksLaid < Tracks.size(); ++S.TracksLaid)
	{
		S.TracksOn.push_back(S.TracksLaid);
	}
	for (size_t K = 0; K < S.TracksOn.size();)
	{
		const AirTorpedoTracks::Track& Track = Tracks[S.TracksOn[K]];
		// (its own numbers, clear of the aircraft's, the ships' and the city's fires: 144000 and up)
		const int32 Id = 144000 + Track.Number;
		if (Now < Track.Began)
		{
			++K;
			continue;
		}
		const AirShow::Vec Head = Track.At(Now), Way = Track.Way();
		const FVector At = World(Head.X, Head.Y, 0.4), Velocity = WorldVector(Way.X, Way.Y, 0.0);
		if (Now >= Track.Ends)
		{
			Kit->TrailMove(Now, Id, At, Velocity);
			Kit->TrailStop(Id);
			S.TracksOn.erase(S.TracksOn.begin() + static_cast<std::ptrdiff_t>(K));
			continue;
		}
		// (a start of one already running changes nothing)
		Kit->TrailStart(Now, Id, At, Velocity, TEXT("torpedo_track"));
		Kit->TrailMove(Now, Id, At, Velocity);
		++K;
	}
}

double AAirBattle::ShipStruckSide(int32 Ship, const FString& Strike) const
{
	const FAirBattleState& S = *State;
	if (!S.bShipFilm || !Stage || Strike != TEXT("torpedo"))
	{
		return 0.0;
	}
	const AirShow::Vec Back = S.Torpedoes.Whence(Ship);
	return Back.X == 0.0 && Back.Y == 0.0 ? 0.0 : Stage->SideOf(Ship, WorldVector(Back.X, Back.Y, 0.0));
}

void AAirBattle::ShipLook(double Real, bool bRunning)
{
	FAirBattleState& S = *State;
	if (!S.bShipFilm)
	{
		return;
	}
	ShipTracks();
	if (S.ShipFilm.Over())
	{
		return;
	}
	// (his hand on the camera: a drag, the wheel, another squadron picked or followed)
	const FVector Asked(Distance, Yaw, Pitch);
	const bool bTouched = S.ZoomWant >= 0.0 || S.Hand != S.FilmHand || !Asked.Equals(S.FilmAsked, 1e-3);
	S.FilmQuiet = bTouched ? 0.0 : S.FilmQuiet + Real;
	S.FilmAsked = Asked;
	S.FilmHand = S.Hand;
	const AirShipFilm::Take Was = S.ShipFilm.Of();
	const size_t Takes = S.ShipFilm.All.size();
	AirShipFilm::Told Told;
	Told.Real = bRunning ? Real : 0.0;
	Told.QuietFor = S.FilmQuiet;
	// (only the strategy camera's, as the last look back's: AirBattleCity.cpp)
	Told.bFree = !S.bClose && !S.bFlying && !S.bWarming && S.LockKey < 0 && !S.LookBack.On() && !S.BailFilm.On() && !S.ClashFilm.On() && !S.CrashFilm.On()
		&& !(S.bTimeCut && S.Cut.Cover() > 0.0) && ShotFolder.IsEmpty() && TimeEyeKey < 0 && (S.ShipFilm.On() || !S.Clock.bQuestion);
	Told.bLends = S.BombEye.Lends();
	Told.bBombs = !Told.bLends && S.BombEye.Now().What != AirDesk::BombEye::Part::None;
	const FVector Sun = TowardSun(); // (the scene's X is the board's Y, its Y the board's X: World)
	Told.Sun = AirShow::Vec(Sun.Y, Sun.X, Sun.Z);
	Told.Seen = [&S](const AirShow::Vec& From, const AirShow::Vec& To) { return S.SeenPast(From, To); };
	S.ShipFilm.Watch(S.Show, Told);
	S.BombEye.Lend(S.ShipFilm.On());
	const AirShipFilm::Take Is = S.ShipFilm.Of();
	if (S.ShipFilm.All.size() != Takes || (Is != Was && Is == AirShipFilm::Take::Ship))
	{
		const AirShipFilm::Taken& Take = S.ShipFilm.All.back();
		UE_LOG(LogTheater, Display, TEXT("Air battle: the attacks on ships, filmed: %s begins at air %.1f s (aircraft %d, ship %d)."),
			Is == AirShipFilm::Take::Torpedoes ? TEXT("the torpedo run") : Is == AirShipFilm::Take::Dive ? TEXT("the dive") : TEXT("the ship"), S.Show.AirNow(), Take.Plane, Take.Ship);
	}
	else if (Is != Was)
	{
		const AirShipFilm::Taken& Take = S.ShipFilm.All.back();
		UE_LOG(LogTheater, Display, TEXT("Air battle: the attacks on ships, filmed: over at air %.1f s, %.1f air seconds, the ship %s."),
			S.Show.AirNow(), Take.Till - Take.From, Take.StruckAt >= 0.0 ? TEXT("struck in it") : TEXT("not struck in it"));
	}
}
