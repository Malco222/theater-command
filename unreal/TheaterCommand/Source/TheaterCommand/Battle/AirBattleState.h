#pragma once

#include "CoreMinimal.h"
#include "Battle/AirBailFilm.h"
#include "Battle/AirCityBlaze.h"
#include "Battle/AirCityFire.h"
#include "Battle/AirCityHouses.h"
#include "Battle/AirClashFilm.h"
#include "Battle/AirCrashFilm.h"
#include "Battle/AirLastShot.h"
#include "Battle/AirRoam.h"
#include "Battle/AirDesk.h"
#include "Battle/AirDiesShot.h"
#include "Battle/AirFeed.h"
#include "Battle/AirFirstOrders.h"
#include "Battle/AirGrit.h"
#include "Battle/AirHold.h"
#include "Battle/AirLookBack.h"
#include "Battle/AirMoments.h"
#include "Battle/AirNextTime.h"
#include "Battle/AirNight.h"
#include "Battle/AirNoseArt.h"
#include "Battle/AirRadio.h"
#include "Battle/AirShipFilm.h"
#include "Battle/AirShore.h"
#include "Battle/AirShow.h"
#include "Battle/AirUnitColours.h"
#include "Battle/AirRough.h"
#include "Battle/AirView.h"
#include "Battle/ArmsSound.h"
#include "Battle/DeepSound.h"
#include "Battle/ScreenRest.h"
#include "Battle/ShipAlarm.h"
#include "Battle/AirTips.h"
#include "Battle/AirVapour.h"
#include "Battle/SeaNightDome.h"
#include "Battle/ShipGunSound.h"
#include "Battle/FreeEye.h"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

/**
 * The air battle scene's plain state (the flight core, the feed and the screen's words), kept out of AAirBattle's
 * header so that the reflection tool never reads the standard library's types. AAirBattle owns it; the battle screen
 * reads it to draw. Places are in board metres (X east, Y north, Z up), as the flight core's.
 */
struct FAirBattleState
{
	FAirBattleState() : Show(238) {}

	AirFeed::Sky Board;
	AirShow::Show Show;
	/** The picture of an engine dying (the picture run's "10b-engine-dies", Battle/AirDiesShot.h): every aircraft's
	 * engines as the run last saw them, and the bomber it found. */
	AirDiesShot::Watch DiesWatch;
	AirDiesShot::Found DiesOf;
	AirDesk::Desk Desk;
	AirDesk::Clock Clock;
	AirDesk::Words Words;
	AirDesk::Card Card;
	/** The effects kit's room for falling debris (the kit's AirFall), and the scene's room for smoke trails. */
	AirShow::DebrisRoom Debris;
	AirShow::TrailRoom Trails;
	/** The day's sky (AirSky): where it is laid from, the clouds as laid, and their painter's work. */
	AirSky::Placing SkyPlace;
	AirSky::Field Sky;
	/** The clouds in two rooms: the near clouds turned as the eye moves, the far ones when it has moved far enough to
	 * show, with their shadows (AirSky::Rooms; the Mac's Midway stutter, 19 November). */
	AirSky::Rooms SkyRooms;
	/** The field as laid, the painter's own copy: a turn painted aside reads only this, so it shares nothing with the
	 * frame (a deck keeps a memo of its tiles' lifts, which the flight core's falls ask every frame). */
	AirSky::Field SkyAside;
	/** GS6: the clouds turned on the graphics chip (AAirBattle::LaySky; none when the rooms turn them, as with
	 * "-TheaterSkyChip=0"): their table, laid on the game's thread from SkyAside, and the painter of their shadows
	 * alone, which lays them in SkyRooms's Shadows as the far room would. */
	std::shared_ptr<AirSky::Chip> SkyChip;
	AirSky::Painter SkyShade;

	/** A recorded battle (Content/Data/AirBattles/<key>.json), played back: no orders are taken. */
	bool bReplay = true;
	/** (Release 2, the scramble offer) An enemy raid he meets himself (TC.scrambleStart): a failed end says his staff
	 * meets it, as the month then does, not that FLY THE RAID still sends his crews. */
	bool bScramble = false;
	AirFeed::Recording Recording;
	size_t NextView = 0;
	/** The battle time the show has been asked for, and the latest view the feed has handed it. */
	double BattleT = 0.0;
	double FedT = 0.0;
	std::string ClockTag;
	bool bOver = false;       // the battle's over line has been shown
	bool bCard = false;       // the after card is up
	double OverRealT = -1.0;  // real seconds since the over line was shown

	/** The groups in hand (his own), by id. */
	std::vector<int> Hand;
	/** The question standing: 0 none, 1 HAND IT TO THE STAFF, 2 BREAK OFF ALL. */
	int Question = 0;
	/** Each tag's place on the screen this frame, in the viewport's pixels; off the screen or behind the eye: absent. */
	std::map<int, FVector2D> TagAt;
	/** In the close view, the box the ridden aircraft fills on the screen this frame, in the viewport's pixels (no tag
	 * and no dispatch covers it); bRiddenOn false when there is none. */
	FVector2D RiddenMin = FVector2D::ZeroVector, RiddenMax = FVector2D::ZeroVector;
	bool bRiddenOn = false;
	/** The tags as the screen last drew them, in the viewport's pixels: a click inside one takes its group. A block of
	 * tags that touched shows two and a line for the rest; that line is its first tag's. */
	struct FTagBox
	{
		int Id = -1;
		FVector2D Min = FVector2D::ZeroVector;
		FVector2D Max = FVector2D::ZeroVector;
		/** (Release 2, the row flyWingCards) The other squadrons of its formation under the same name: taken with it. */
		std::vector<int> With;
	};
	mutable std::vector<FTagBox> TagBoxes;
	FVector2D ViewportPixels = FVector2D(1600.0, 1000.0);
	/** A line the screen shows for a moment (an order the battle would not take). */
	std::string Note;
	double NoteAge = 0.0;
	/** The close view is on (C), and what it rides. */
	bool bClose = false;
	AirDesk::Subject Subject;
	/** The chase view: the squadron he chose to ride (a double click on its tag, a click on one in the close view, or a
	 * step), which the view keeps to, stepping on to the next of its aircraft as one goes down; -1 while the close view
	 * picks its own (the group in hand, else the fight). */
	int RideGroup = -1;
	/** The squadron of the aircraft ridden now, -1 when none. */
	int RiddenGroup() const
	{
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.Key == Subject.Plane) return P.Group;
		}
		return -1;
	}
	/**
	 * The flyover before the battle (Brian's, approved 19 November 2026): its shots, the real seconds into them, then
	 * the glide into the strategy view. While it is on the battle runs at x1 and the screen stands in a film's frame,
	 * black above and below, which draws back over the glide (FlyBars, 1 to 0).
	 */
	AirDesk::Flyover Fly;
	/** The strategy camera's look and framing, flying smooth (AirShow::Show::SetSmooth; AAirBattle::AimEye). */
	AirDesk::Overview Over;
	/** The Battle rules card's "The raid camera holds steady" (FLandLive's rule "flySteadyEye", off until the Mac and the
	 * art director pass it), read once as the battle opens: on, and flying smooth, the strategy camera is Over's;
	 * off, AimEye's as it was (30899121's), to the byte. */
	bool bSteadyEye = false;
	/** (Release 2) The Battle rules card's "The camera watches the bomb run" (FLandLive's rule "flyBombEye"), read once as
	 * the battle opens, and the watch (AirDesk::BombEye: AAirBattle::Tick, BombEyeAim, Draw). Off, nothing of it runs. */
	bool bBombEye = false;
	AirDesk::BombEye BombEye;
	std::vector<int> BombEyeHand; // (the groups in his hand as the watch's eye was last on: a pick since gives it up)
	/** The lens opened under a deck (AAirBattle::Iris): on now, and the bias it had, and whether it had one. */
	bool bIris = false, bIrisHad = false;
	float IrisWas = 0.0f;
	/** (Release 2) The Battle rules card's "The city burns after the bombs" (FLandLive's rule "flyCityBurns"), read once as
	 * the battle opens: the raid's fires, how many are lit, and the last look back at them (AirBattleCity.cpp). Off,
	 * nothing of it runs. */
	bool bCityBurns = false;
	AirCityFire::City City;
	size_t CityLit = 0;
	/** And with "flyGroundFire" on as well, the fires go from house to house (AIR-SCENE.md item 153): what of the painted
	 * city they burn, begun with the first of them. */
	bool bCityBlocks = false, bCityBlaze = false;
	AirCityFire::Blaze CityBlaze;
	/** The Battle rules card's "The target seen close" (FLandLive's rule "flySharpTown"), read once as the battle opens: the
	 * target's quarter painted finer (AirBattleTown.cpp), what of its houses the fires burn, and the bombs that fell on it
	 * before it lay. Off, nothing of it runs. */
	bool bSharpTown = false, bCityHouses = false, bTownGone = false;
	AirCityFire::Houses CityHouses;
	TArray<FVector> TownStruck; // (x, y, kilograms)
	/** A harbour's land, for its sheets to be cut along (AirBattleHarbour.cpp); none in any other battle. */
	std::shared_ptr<const AirShore::Land> Coast;
	AirLookBack LookBack;
	double LookQuiet = 0.0; // (real seconds since his hand was last on the camera, by what it was a frame ago)
	FVector LookAsked = FVector::ZeroVector;
	std::vector<int> LookHand;
	/** (Release 2) The Battle rules card's "The attacks on ships, filmed" (FLandLive's rule "flyShipFilm"), read once as
	 * the battle opens: the shots, how long his hand has been off the camera, and the torpedoes' tracks: how many have been
	 * taken up, and those not yet run out (AirBattleShipFilm.cpp). Off, nothing of it runs. */
	bool bShipFilm = false;
	AirShipFilm ShipFilm;
	double FilmQuiet = 0.0;
	FVector FilmAsked = FVector::ZeroVector;
	std::vector<int> FilmHand;
	AirTorpedoTracks Torpedoes;
	size_t TracksLaid = 0;
	std::vector<size_t> TracksOn;
	/** (Release 2) The Battle rules card's "A crew bails out, filmed" (FLandLive's rule "flyBailFilm"), read once as the
	 * battle opens: the shot, and how long his hand has been off the camera (AirBattleBailFilm.cpp). Off, nothing of it runs. */
	bool bBailFilm = false;
	AirBailFilm BailFilm;
	double BailQuiet = 0.0;
	FVector BailAsked = FVector::ZeroVector;
	std::vector<int> BailHand;
	/** (Release 2) The Battle rules card's "The first attack, filmed" (FLandLive's rule "flyClashFilm"): the same of the enemy
	 * fighters' first going in at the bombers (AirBattleClashFilm.cpp). Off, nothing of it runs. */
	bool bClashFilm = false;
	AirClashFilm ClashFilm;
	double ClashQuiet = 0.0;
	FVector ClashAsked = FVector::ZeroVector;
	std::vector<int> ClashHand;
	/** (Release 2) The Battle rules card's "A collision, filmed" (FLandLive's rule "flyCrashFilm"): the same of a plane going
	 * down that strikes another (AirBattleCrashFilm.cpp). Off, nothing of it runs. */
	bool bCrashFilm = false;
	AirCrashFilm CrashFilm;
	double CrashQuiet = 0.0;
	FVector CrashAsked = FVector::ZeroVector;
	std::vector<int> CrashHand;
	/** (Release 2) The Battle rules card's "The camera goes about the battle" (FLandLive's rule "flyRoam"), read once as the
	 * battle opens: the shots it goes to while his hands are off, how long they have been off everything, whether one has
	 * moved since the last frame (HandMoved), and whether he has been told of it in this battle (AirBattleRoam.cpp). Off,
	 * nothing of it runs. */
	bool bRoam = false;
	AirRoam Roam;
	double RoamQuiet = 0.0;
	FVector RoamAsked = FVector::ZeroVector;
	std::vector<int> RoamHeld;
	bool bRoamHand = false, bRoamSaid = false;
	/** (The same row) For how long the picture has stood since it was last cut, whoever has it, whether his own went over to
	 * another formation last frame, and whether another shot is to have it within a few seconds (PictureStands): no picture
	 * stands for a blink between two others. The last look back that waits for that holds the clock as it does when it is on. */
	AirRoam::Stands Stood;
	bool bHeldCut = false, bShotNear = false, bLookWaits = false;
	/** (Release 2) The Battle rules card's "The survivors fly home" (FLandLive's rule "flyLastShot"), read once as the battle opens: the
	 * last shot, the battle time the aircraft are drawn at once the battle is over (-1 before), and for how many real seconds
	 * they have been flown on (AirBattleLast.cpp). Off, nothing of it runs, and the picture stands as the battle ends. */
	bool bLastShot = false;
	AirLastShot LastShot;
	double FlownT = -1.0, FlownFor = 0.0;
	/** And the smoke of those that burn, by the trail's key: laid whole behind them once a hurried stretch is flown (SmokeWhole). */
	std::map<int, AirLastShot::Smoke> Smokes;
	/** Whether one point is seen from another past the day's deck: by where the line crosses the deck's middle (the board's
	 * metres). */
	bool SeenPast(const AirShow::Vec& From, const AirShow::Vec& To) const
	{
		const double Middle = 0.5 * (Sky.Base + Sky.Top);
		if (Sky.DeckTop <= 0.0 || (From.Z - Middle) * (To.Z - Middle) >= 0.0)
		{
			return true;
		}
		const AirShow::Vec Cross = From + (To - From) * ((From.Z - Middle) / (From.Z - To.Z));
		return Sky.DeckAt(Cross.X, Cross.Y) <= 0.0;
	}
	/** (Release 2) The Battle rules card's "The camera keeps to the fight" (FLandLive's rule "flyHoldFight"), read once as
	 * the battle opens: what the strategy camera holds with nothing chosen, the aircraft as it hands them to Over, and how
	 * long his hand has been off the camera (AirBattleHold.cpp). Off, nothing of it runs. */
	bool bHoldFight = false;
	AirHold Hold;
	std::vector<AirShow::PlaneOut> HoldSeen;
	double HoldQuiet = 0.0;
	FVector HoldAsked = FVector::ZeroVector;
	/** (Release 2) The Battle rules card's "The camera looks into the fight" (FLandLive's rule "flyFightView"), read once as
	 * the battle opens: from which side the strategy camera looks at a fighter it holds (HeldPlane; -1: a formation, or
	 * nothing), what it lays over his own turn and tilt just now, and whether his hand has turned the camera since the last
	 * frame (AirBattleView.cpp). Off, nothing of it runs. */
	bool bFightView = false;
	AirView View;
	AirView::Turn ViewTurn;
	int HeldPlane = -1;
	/** (The row "flyRoam", item 212) What the camera holds of its own choice is a formation, nothing followed: it may be begun
	 * on from the side with the most of the fight about it (AirView::Told::bBox). */
	bool bHeldBox = false;
	bool bViewHand = false;
	/** (Release 2) The Battle rules card's "Rough air and close bursts rock the planes" (FLandLive's rule "flyRoughAir"), read
	 * once as the battle opens: what is laid over each aircraft as she is drawn (AirBattleRough.cpp). Off, nothing of it runs. */
	bool bRoughAir = false;
	AirRough Rough;
	/** The Battle rules card's rows that change only the effects kits' recipe (AAirBattle's ShowRowsRead, read once as the
	 * battle opens; each laid over both kits in Open before they begin): "Flak by its size" (flyFlakLook,
	 * battle-fx-air-flak.json), "Gun smoke trails" (flyGunSmoke, battle-fx-air-guns.json), "Falling cases"
	 * (flyGunCases, battle-fx-air-cases.json). Off, the kits' recipe as it was, to the byte. ("Varied shoot-downs" and
	 * "Flak that hits" are the flight core's: Show.FallLooks(), Show.FlakHitsOn().) */
	bool bFlakLook = false, bGunSmoke = false, bGunCases = false;
	/** "Tracers as thin sparks" (flyTracerLook, battle-fx-air-tracers.json; Brian's item 27 of 11 December 2026, pass 2):
	 * read and laid as those three are. Off, the kits' recipe as it was, to the byte. */
	bool bTracerLook = false;
	/** "Ships throw up a wall of anti-aircraft fire" (flyShipFlak, battle-fx-air-shipflak.json and the flight core's
	 * Show::SetShipFlak; Brian, 15 December 2026, pass 3): read in ShipFlakRead as a battle opens, laid in Open after the
	 * rows above. Off, the kits' recipe and the flight core as they were, to the byte. */
	bool bShipFlak = false;
	/** With it on, where the player's wheel or trackpad has asked his zoom to go (AAirBattle::Zoom; -1 nowhere, the zoom
	 * at rest) and the speed of its logarithm a second on its way there (AirDesk::Overview::ZoomEase, in AimEye). */
	double ZoomWant = -1.0, ZoomVel = 0.0;
	/** With it on, the strategy camera's jumps of the picture over 20 px since the log's last 5 s sky line (AimEye,
	 * SteadyEyeSky), and what they are judged from: its eye and look the last two frames, the last frame's real seconds,
	 * the engine's frame and the fuel ball cuts when last measured, and how many frames in a row it has measured. */
	int32 OverJumps = 0;
	FVector JumpEye[2] = { FVector::ZeroVector, FVector::ZeroVector }, JumpLook[2] = { FVector::ZeroVector, FVector::ZeroVector };
	double JumpDt = 0.0;
	uint64 JumpFrame = 0;
	int32 JumpBallCuts = 0, JumpRun = 0;
	/** With it on, in a picture run (-TheaterAirBattleShots): the pictures asked for as last seen (AAirBattle::Tick; -1
	 * not yet), and how many frames more have their step held to a sixtieth of a second after one. */
	int32 ShotsSeen = -1, ShotHold = 0;
	bool bFlying = false;
	bool bFlyTried = false;     // looked for once, when the battle's first groups stand
	double FlyT = 0.0;
	double FlyWaited = 0.0;     // real seconds the target's shot has stood for the take-off's field (Flyover::Clock)
	double GlideT = -1.0;       // real seconds into the glide; -1 before it
	double GlideLong = 2.5;     // 0.8 when a click or a key cut the shots short
	double FlyBars = 0.0;
	double FlyEndRealT = -1.0;  // the scene's real clock when it ended
	/**
	 * (1.5.1, the opening held: the Mac's cold Rhineland raids, 24 November) The raid's first frames, while the draw
	 * thread takes in the scene just made (about a second a frame for two frames, every raid), are drawn behind a black
	 * frame with the raid's title, the clock held; it lifts once the frames come quick again (AAirBattle::WarmTick).
	 * Curtain 1 is all black, easing to 0 as the flyover begins.
	 */
	bool bWarming = false;
	double Curtain = 0.0;
	double FlyWide = 0.0;       // (the grand opening: its last picture's lens, by which its cuts are told)
	int FlyPictures = 0;        // (the picture run: the flyover's shots taken, one bit each)
	FVector GlideEye = FVector::ZeroVector;
	FRotator GlideFacing = FRotator::ZeroRotator;

	/** The Battle rules card's "Finer B-17" (rule "b17Fine", release 2), read as the battle began (AAirBattle::B17FineRead):
	 * -1 not yet read, 0 off (the older B-17, Content/Models/B17.json), 1 on (B17Fine.json). */
	int B17FineOn = -1;

	/** The Battle rules card's "New B-17" (rule "flyB17New"), read with it (AAirBattle::B17NewRead): -1 not yet read, 0 off
	 * (B17FineOn's B-17), 1 on (Content/Models/Hull/B17New: her own meshes and painted sheets close to). */
	int B17NewOn = -1;
	/** The Battle rules card's "Wings and tails that tear off" (rule "flyTornOff"), read with it: 1 only with the new B-17 on. */
	int TornOffOn = -1;
	/** "Wreckage cut from the aircraft" (flyRealWreck, 23 December 2026): what falls off any other aircraft is her own wing, tail,
	 * body and torn skin (AirBattleWreck.inl): 0 off (a flat box a piece, as before), 1 on. */
	int RealWreckOn = -1;

	/** The Battle rules card's "Painted aircraft" (rule "flyPlaneSkins"): painted sheets and clear glass for any other aircraft
	 * that has them (AirBattleSkins.inl, Battle/AirHullKinds.h; read with it, AAirBattle::PlaneSkinsRead): 0 off (every one of them in its file's own paint, as before), 1 on. */
	int PlaneSkinsOn = 0;
	/** (the types drawn so this battle: a group's colours on their near shapes, which are laid on the painted skin, take none
	 * of the row flyPlaneGrit's dirt, for the sheets carry it: UnitColoursLay) */
	std::set<std::string> PlaneSkinned;

	/** The Battle rules card's "Paint on distant aircraft" (rule "flyFarPaint", 25 December 2026), read with those two, which it needs one
	 * of (AAirBattle::FarPaintRead): 0 off (past 300 m a painted aircraft is her file's far shape in plain paint, as before), 1 on. */
	int FarPaintOn = 0;

	/** The Battle rules card's "Finer bombers and attack aircraft" (rule "flyPlanesFine"), read as the battle began
	 * (AAirBattle::PlanesFineRead): -1 not yet read, 0 off (today's He111, Stuka, Sturmovik, Bomber, Lancaster, Dauntless, Kate and Val files), 1 on. */
	int PlanesFineOn = -1;

	/** The Battle rules card's "Turning airscrews" (rule "flyPropSpin", release 2), read when the battle's first shape is
	 * made (AAirBattle::PropSpinOn): -1 not yet read, 0 off, 1 on. Looks only: nothing the rules count reads it. */
	int PropSpinOn = -1;

	/** The Battle rules card's "Far airscrews a faint blur" (rule "flyPropBlur", release 2), read with PropSpinOn
	 * (AAirBattle::PropBlurOn): -1 not yet read, 0 off, 1 on. Looks only: nothing the rules count reads it. */
	int PropBlurOn = -1;

	/** The bombers' nose art (AirBattleNoseArt.cpp, release 2): its switch as read when the battle's first frame was drawn
	 * (-1 not yet read, 0 off, 1 on); the list and the panels' text (Content/Data/NoseArt), read then; each model's panel
	 * once asked for (Cols 0: none); whether each model the battle names has one; and which painting each aircraft wears. */
	int NoseArtOn = -1;
	bool bNoseArtRead = false;
	AirNoseArt::Index NoseArtList;
	std::string NoseArtPanelsText;
	/** (the finer B-17's own panel, Content/Data/NoseArt/panels-fine.json, read with the rest only while B17FineOn; with
	 * B17NewOn the new one's, panels-new.json, in its place) */
	std::string NoseArtFinePanelsText;
	std::map<std::string, AirNoseArt::Panel> NoseArtPanels;
	std::map<std::string, bool> NoseArtModels;
	AirNoseArt::Book NoseArt;

	/** The groups' earned colours (AirBattleUnitColours.cpp, release 2): its switch as read when the battle's first
	 * aircraft was made (-1 not yet read, 0 off, 1 on); the art director's palette (Content/Data/Air/unit-colours.json),
	 * read then; each model's file and the regions found on it, read when a group first wears colours on it (a model whose
	 * file does not read is kept empty, and flies plain); the look being laid; and how many looks were written to the log. */
	int UnitColoursOn = -1;
	AirUnitColours::Palette UnitColoursPalette;
	struct FUnitColoursModel
	{
		bool bRead = false;
		AirUnitColours::Model Model;
		AirUnitColours::Found Found;
	};
	std::map<std::string, FUnitColoursModel> UnitColoursModels;
	AirUnitColours::Look UnitColoursLook;
	std::string UnitColoursKind;
	std::set<std::string> UnitColoursLogged;

	/** The effects kit's air parts of 26 November (Brian: more of a film's dramatic detail in the battles), each behind its
	 * row on the Battle rules card, read once as the battle opens, before its kits begin (AirBattle.cpp's AirRowsRead): -1 not
	 * yet read, 0 off (every frame as before), 1 on. OilFilmOn, the row "flyOilFilm": a strike's Part (fuel, oil, coolant)
	 * handed to the kit's AirHit, and battle-fx-air-spurt.json laid on both kits. Looks only. */
	int OilFilmOn = -1;
	/** VapourOn, the row "flyVapour": the kit's contrails (VapourMove, VapourStop) for every aircraft over the day's trail
	 * height, near shapes and far copies alike, and battle-fx-air-vapour.json laid on both kits (AAirBattle::Draw).
	 * VapourKeys: the aircraft the kit was told trail on the last frame drawn (sorted), rebuilt every frame from that frame
	 * alone (VapourWas the frame before, kept only to spare an allocation), so a clock sought back or a battle closed leaves
	 * nothing stale: a key that trails no longer is stopped once. VapourEngines: each model's engines in its own frame
	 * (AirShow::ShapeOf), asked once a battle (its B-17 follows the row b17Fine, read as the battle began). */
	int VapourOn = -1;
	/** GroundFireOn, the row "flyGroundFire": the ground kit's fires (a burning city, a ship's deck, burning oil) from the
	 * sea battles' filmed sheet (FBattleEffects::SetFilm, M_SeaFire); a build without that sheet burns as before. */
	int GroundFireOn = -1;
	/** ShipGunsOn, the row "flyShipGuns": ships' light guns fire out of the guns on their models (AAirStage::LightGunAt), with
	 * battle-fx-ship-guns.json laid on both kits. Looks only. */
	int ShipGunsOn = -1;
	/** ShipGunsTurnOn, the row "flyShipGunsTurn": those guns turn and lift after the aircraft they fire at
	 * (AAirStage::SetGunsTurn, Battle/ShipGunMounts), where the finer ships are on (flyFineShips). Looks only. */
	int ShipGunsTurnOn = -1;
	/** ShipSideGunsOn, the row "flyShipSideGuns": their heavy rounds at aircraft leave the guns along their sides, or a destroyer's
	 * main turrets, that are laid on them (AAirStage::SetSideGuns, HeavyRound), where those above turn. Looks only. */
	int ShipSideGunsOn = -1;
	/** ShipGunsOutOn, the row "flyShipGunsOut": a ship's gun that a bomb or a shell reaches fires no more (AAirStage::SetGunsOut,
	 * Battle/ShipGunReach). Looks only: what the ships' fire does to the aircraft stays the battle's own. */
	int ShipGunsOutOn = -1;
	/** The row "flyCrewStations" (with flyDeckCrew): the men of the ships below are off duty until the aircraft come near, then run
	 * to their posts (AAirBattle::CrewsToStations; Battle/ShipCrewStations.h); and the ships on which the gong has rung. */
	bool bCrewStations = false;
	TSet<int32> CrewsRung;
	/** With GroundFireOn, and where the sea battles have their filmed columns of water (the row "splashfilm",
	 * -TheaterSeaSplashFilm=1): this battle's torpedoes, bombs, shells and aircraft in the sea throw the same columns, by
	 * the sea battles' own rows (Battle/SeaSplashRows.h; battle-fx-air-splash.json has how far off they are seen).
	 * -TheaterAirOldSplash: as before. Said anew as each battle opens. */
	bool bFilmWater = false;
	bool bRiverMud = false; // (the ground kit holds the row of a bomb in a river: AIR-SCENE.md item 163)
	/** An aircraft that crashes goes up in her petrol and lies burning (AIR-SCENE.md item 191; -TheaterAirOldCrash: as before);
	 * how many whole heavies have, and how many fighters and pieces, for the numbers of their fires (AAirBattle::WreckBurns). */
	bool bRealCrash = false;
	int WrecksBig = 0, WrecksSmall = 0;
	std::vector<int> VapourKeys;
	std::vector<int> VapourWas;
	std::map<std::pair<std::string, bool>, std::vector<AirShow::Vec>> VapourEngines;
	/** (Release 2, the row "flyGrandTrails", AirBattleVapour.cpp; AIR-SCENE.md item 181) GrandTrailsOn: -1 not yet read, 0 the
	 * kit's contrails as above, 1 the ribbons of Battle/AirVapour in their place. Ribbons: every trail in the sky; RibbonKeys:
	 * who trailed on the last step, sorted; RibbonSeen: every aircraft there has been to see; RibbonAt: that step's clock. */
	int GrandTrailsOn = -1;
	AirVapour::Trails Ribbons;
	std::vector<int> RibbonKeys;
	std::set<int> RibbonSeen;
	double RibbonAt = -1.0;
	/** (Release 2, the row "flyTipVapor", AirBattleTips.cpp; AIR-SCENE.md item 216) The wisps off the wingtips, laid after those
	 * ribbons in the same mesh, and where the wings of each shape drawn end (port, starboard; metres in its own frame). */
	bool bTipVapor = false;
	AirTips::Wisps Wisps;
	std::map<std::string, std::pair<AirShow::Vec, AirShow::Vec>> WingTips;

	/** The aircraft's looks of 11 December 2026 (Brian's raid of 10 December; Battle/AirLooks.h), each behind its row on
	 * the Battle rules card: -1 not yet read, 0 off (as before, to the byte), 1 on. Looks only: nothing the rules count
	 * reads them. PropSoftOn, the row "flyPropSoft", read with PropSpinOn as the first shape is made
	 * (AAirBattle::PropSoftOn); the others with the kit's rows as the battle opens (AirRowsRead): NoseArtSkinOn
	 * ("flyNoseArtSkin"), HitSkinOn ("flyHitSkin"), MarkFitOn ("flyMarkFit"). */
	int PropSoftOn = -1;
	int NoseArtSkinOn = -1;
	int HitSkinOn = -1;
	int MarkFitOn = -1;
	// ---- Close airscrews as film shows them (15 December 2026, Brian's pass 2 item 3, "close airscrews look frozen";
	// Battle/AirLooks.h's flyPropFilm). ----
	/** The row "flyPropFilm", read once a battle as the first near airscrew is made (AAirBattle::PropFilmOn, needs
	 * DiscInk): -1 not yet read, 0 off (as before, to the byte), 1 on. Looks only: nothing the rules count reads it. */
	int PropFilmOn = -1;
	/** Its veil's strength (AirLooks::MakeFilmDisc's Strength): 1, or the development word -TheaterAirPropFilmStrength=. */
	double PropFilmStrength = 1.0;
	// ---- Running airscrews seen over bright cloud (15 December 2026, pass 3: the Mac's stills, the film veil lost over a
	// white cloud deck at strength 1.0 and 1.4; Battle/AirLooks.h's flyPropOverCloud). ----
	/** The row "flyPropOverCloud", read once a battle as the first near airscrew or far blur disc is made
	 * (AAirBattle::PropCloudOn, needs DiscInk): -1 not yet read, 0 off (as before, to the byte), 1 on. Looks only. */
	int PropCloudOn = -1;
	/** Its law (AirLooks::CloudLaw): AirLooks::CloudLawShipped, or the development word
	 * -TheaterAirPropCloud=gain,most,floor,tipgain. Set when the row is read on. */
	double PropCloudGain = 0.0, PropCloudMost = 0.0, PropCloudTipGain = 0.0, PropCloudFloor = 0.0;
	// ---- The aircraft's paint shaded and worn (15 December 2026, Brian: "use blender of whatever you need to help
	// improving the graphics to make it look even more realistic"; Battle/AirLooks.h's flyPlaneShade and flyPlaneWorn).
	// Each row read once as the battle opens (AirRowsRead): -1 not yet read, 0 off (as before, to the byte), 1 on. Looks
	// only: nothing the rules count reads them. ----
	int PlaneShadeOn = -1;
	/** The baked shade's strength (AirLooks::ShadeKept's): 1, or the development word -TheaterAirPlaneShadeStrength=. */
	double PlaneShadeStrength = 1.0;
	int PlaneWornOn = -1;
	// ---- Aircraft that look flown (23 December 2026, Brian: "remember i want it to be gritty and dark not pristine unless
	// they are hit"; Battle/AirGrit.h, the row flyPlaneGrit, AIR-SCENE.md item 124). Read once as the battle opens
	// (AirRowsRead): -1 not yet read, 0 off (as before, to the byte), 1 on. Looks only: nothing the rules count reads it. ----
	int PlaneGritOn = -1;
	/** How strongly each part of the dirt is laid: as the row ships it (AirGrit::Shipped, a step under the dirt as built),
	 * or the development word -TheaterAirPlaneGritLook=. */
	AirGrit::Law PlaneGritLaw = AirGrit::Shipped();
	/** How many shares of that dirt the battle's aircraft fly with, each by her number (AirGrit::OwnOf; Brian, 23 December
	 * 2026: "dont have all the planes the same levels of dirty. i dont want them all to look exactly the same"):
	 * AirGrit::OwnShipped, or the development word -TheaterAirPlaneGritOwn= (1: every aircraft of a type the same dirt, as
	 * before there were shares). */
	int PlaneGritOwns = AirGrit::OwnShipped;
	/** The share of the aircraft whose earned colours are being laid (UnitColoursFor sets it, UnitColoursLay reads it). */
	int UnitColoursOwn = 0;
	// ---- The aircraft's own finish and the sky's light on them (15 December 2026, Brian's pass 3; AIR-SCENE.md items 101
	// and 102, Battle/AirSheen.h). The rows "flyB17Sheen" and "flyMustangMetal" read once as the battle begins
	// (AAirBattle::B17SheenRead, MustangMetalRead), "flySkyFill" as it opens (AirRowsRead): -1 not yet read, 0 off (as
	// before, to the byte), 1 on. Looks only: nothing the rules count reads them. ----
	int B17SheenOn = -1;
	int MustangMetalOn = -1;
	int SkyFillOn = -1;
	// ---- The bombs and torpedoes as the real ones were (22 December 2026; Brian, with a wartime photograph of a B-17
	// letting go her stick: "make the bombs look realistic"; AIR-SCENE.md item 103, Battle/AirBombs.h). The row
	// "flyBombLook" read once as the battle opens (AirRowsRead): -1 not yet read, 0 off (every bomb the plain grey rod,
	// to the byte), 1 on. Looks only: nothing the rules count reads it. ----
	int BombLookOn = -1;
	// ---- Aircraft glass seen through (22 December 2026; Brian's Mac of 16 December shows the B-17's nose a solid blue cone
	// with her crew modelled behind it; AIR-SCENE.md item 112, Battle/AirGlass.h). The row "flyGlass" read once as the
	// battle opens (AirRowsRead): -1 not yet read, 0 off (glass painted solid, as before) or its material not in the
	// build, 1 on. Looks only: nothing the rules count reads it. ----
	int GlassOn = -1;
	// (the types whose glass stays painted for this run, beside AirGlass::StillPainted: -TheaterAirGlassNot=Betty,Nell)
	std::string GlassNot;
	// ---- Guns and turrets follow their fire (22 December 2026; the B-17's top turret fired aft with its barrels drawn ahead;
	// AIR-SCENE.md item 115, Battle/AirTurret.h). The row "flyGunsTurn" read once as the battle opens (GunsTurnRead): 0 off
	// (every gun as modelled, as before), 1 on. Looks only: nothing the rules count reads it. ----
	int GunsTurnOn = 0;
	// ---- The camera (11 December 2026, Brian's items 13, 14, 15 and 25 after his play of a 3D air battle; the camera
	// helper, AirBattleCamera.cpp). Each row of the Battle rules card read once as the battle opens
	// (AAirBattle::CameraRowsRead); off, nothing here is set and the scene is as it was. ----
	/** "The clock eases between its speeds" (flyPaceEase, item 14): the clock's pace eased (AirDesk::PaceEase, Tick). */
	bool bPaceEase = false;
	AirDesk::PaceEase Pace;
	/** "Long flights are cut, not fast-forwarded" (flyTimeCut, AIR-SCENE.md item 116; Brian, 22 December 2026: "the bombers
	 * are still flying to fast past the clouds"): the clock's own fast run flown behind a black (AirDesk::TimeCut, Tick;
	 * drawn by SAirBattleScreen). Read once as a battle begins (AAirBattle::RealPaceRead). */
	bool bTimeCut = false;
	AirDesk::TimeCut Cut;
	/** "Straight into the fight" (flyStraightIn; Brian, 25 December 2026: "i dont like the minute later count down before the
	 * battle"): that cut as a blink with no words, from the opening film's last frame, or from the moment he ends it
	 * (bFilmCut), to the formations meeting (AirBattleHud.cpp FilmCuts, FilmStep, StraightOn). Read with the one above. */
	bool bStraightIn = false;
	bool bFilmCut = false;
	/** "Orders before the formations meet" (flyFirstOrders; Brian, 24 December 2026: "easy and fun"): the opening film asks
	 * whether his fighters climb above the enemy first (SAirBattleScreen::PaintFirstWord), and his word is carried out as
	 * each squadron flies (AirBattleHud.cpp FirstWordStep). Read once as a battle begins, with the one above. */
	bool bFirstOrders = false;
	AirFirstOrders::FirstWord First;
	/** "Go to what matters" (flyNextMoment, 25 December 2026): what there is to go to, and what he has seen of it. */
	bool bNextMoment = false;
	AirMoments::Book Moments;
	/** He passes a quiet stretch over (N; AAirBattle::PassGoesOn), and the battle second he began at. */
	bool bPassing = false;
	double PassFrom = 0.0;
	/** One passed over for him while he touches nothing (the row quietpass; AAirBattle::Watches). */
	ScreenRest::QuietPass QuietPass;
	AirMoments::ByItself ByItself;
	/** "Say what an order does" (flyOrderWords, 25 December 2026): the order last given to squadrons in hand, by its action
	 * word, and when (real seconds); its sentence stands over the orders for a moment (SAirBattleScreen::PaintFoot). */
	bool bOrderWords = false;
	/** He has given an order in this battle (AAirBattle::Order). */
	bool bOrderGiven = false;
	FString Ordered;
	double OrderedAt = -1.0e9;
	/** (The same row) What he ordered and how the height went, and the one line the result's card draws from it after a
	 * day that went badly (AAirBattle::TipFor); empty, none. */
	AirNextTime::Ledger Ledger;
	std::string NextTime;
	/** "A squadron you follow stays followed" (flyFollowKeep, item 13): the chase view keeps to the squadron chosen
	 * (AirDesk::KeepRide, AimEye), a click takes a squadron only on its tag, and the strategy camera keeps to the
	 * squadron last clicked, his or the enemy's (Watch: -1 none, the fight), until he clicks another or presses Esc,
	 * or it has none left in the air (then the nearest of the same side and kind, said on the screen). */
	bool bFollowKeep = false;
	int Watch = -1;
	/** "The defence climbs in the opening" (flyClimbShot, item 15): the flyover's climb (AirDesk::Flyover::BeginClimb). */
	bool bClimbShot = false;
	/** "An airfield under the take-off" (flyHomeField, 23 December 2026): the scramble's field built under that shot, with
	 * the sun let through the deck to it (AirBattleHome.cpp). */
	bool bHomeField = false;
	/** "Click an aircraft to fly with it" (flyLockOn, item 25): the aircraft clicked (LockKey, -1 none) and the eye on a
	 * boom about it (Battle/FreeEye: drag to turn round it, the wheel to zoom); the player's drag and wheel since the
	 * last frame; the real seconds it has been falling or down (-1 flying: held LockFallS, then let go); its label and
	 * where it is drawn (viewport pixels, under the aircraft; X -1 none); and the glide back to the strategy view after a
	 * let go (LockGlideT -1 none). */
	bool bLockOn = false;
	FreeEye::Eye Lock;
	int LockKey = -1;
	bool bLockBegun = false;
	double LockTurn = 0.0, LockTilt = 0.0, LockZoom = 0.0;
	double LockFallT = -1.0;
	std::string LockLabel;
	FVector2D LockLabelAt = FVector2D(-1.0, -1.0);
	double LockGlideT = -1.0;
	FVector LockGlideEye = FVector::ZeroVector;
	FRotator LockGlideFacing = FRotator::ZeroRotator;
	// ---- The crew radio (15 December 2026, release 2, Battle/AirRadio.h's flyCrewRadio). ----
	/** "Crew radio chatter" (flyCrewRadio): the director that picks which of the recorded crews' lines (Content/Data/
	 * Radio/crew-radio.json) the aircraft the eye is close to says, and when (AAirBattle::RadioRead builds it as the
	 * battle opens; Tick steps it after the show). Null with the row off: then nothing is read or loaded and the battle
	 * is as it was, to the byte. It only listens: nothing the rules count reads it. */
	std::unique_ptr<AirRadio::Director> Radio;
	/** Whether it has been told the way toward the sun (the stage's or the place's, on its first frame: AAirBattle::RadioTick). */
	bool bRadioSun = false;

	/** His side's own groups of one kind, as shown now. */
	std::vector<int> MineOf(bool bFighter) const
	{
		std::vector<int> Out;
		for (const AirDesk::Tag& T : Words.Tags)
		{
			if (T.bMine && !T.bGone && T.bFighter == bFighter) Out.push_back(T.Id);
		}
		return Out;
	}
	const AirDesk::Tag* TagOf(int Id) const
	{
		for (const AirDesk::Tag& T : Words.Tags)
		{
			if (T.Id == Id) return &T;
		}
		return nullptr;
	}
	bool HandHas(bool bFighter) const
	{
		for (int Id : Hand)
		{
			const AirDesk::Tag* T = TagOf(Id);
			if (T && T->bFighter == bFighter) return true;
		}
		return false;
	}
	/** (Row "deepsound": Battle/AirBattleDeep.cpp.) The deep mix's rows for the air; bOn false, and nothing in it, with the
	 * row off. And when each ship was last heard struck, real seconds. */
	DeepSound::Kit Deep;
	std::map<int, double> DeepHitAt;
	/** (Row "shipalarm".) Which ship sounds her alarm, and when; bOn false, and nothing in it, with the row off. */
	ShipAlarm::Watch Alarm;
	/** (Row "deepsound", shipLightGuns.) The light guns of the ships below, each size with takes of its own. */
	ShipGunSound::Guns LightGuns;
	/** (Row "armsound", Battle/ArmsSound.h.) The aircraft's guns' takes in turn, and the crash of two aircraft. */
	ArmsSound::Air Arms;
	std::set<int> AlarmSinking; // (the ships shown going down)
	/** (Release 2, a raid by night he flies himself, the row flyNight: Battle/AirBattleNight.cpp.) Whether this battle is
	 * drawn by night; false, and nothing below is used, in any other. The night's own light and lens, its searchlights,
	 * flares and fire bombs, and the real stars with the moon, laid at the eye's first frame and at each cut. */
	bool bNightLit = false;
	AirNight::Rig NightRig;
	double NightInX = 0.0, NightInY = 1.0; // (the raid's way in: the moon stands by it)
	AirNight::Scene Night;
	FSeaNightDome NightDome;
	float NightLens = -1.0f; // (the lens it was laid for; under 0: not laid yet)
	int32 NightStarts = 0;
};
