#pragma once

// The ground battle's plain C++ state, kept apart from the actor's header so that the cores' standard-library types
// never pass through Unreal's header tool. Only LandBattle.cpp and LandBattleScreen.cpp include it.

#include "Battle/LandAir.h"
#include "Battle/LandBail.h"
#include "Battle/LandBurn.h"
#include "Battle/LandCrater.h"
#include "Battle/LandDesk.h"
#include "Battle/LandEye.h"
#include "Battle/LandFares.h"
#include "Battle/LandFeed.h"
#include "Battle/LandField.h"
#include "Battle/FieldNotes.h"
#include "Battle/StaffWhisper.h"
#include "Battle/LandGeneral.h"
#include "Battle/LandGeneralEye.h"
#include "Battle/LandGrassFire.h"
#include "Battle/LandHands.h"
#include "Battle/LandHulk.h"
#include "Battle/LandKeepUp.h"
#include "Battle/LandKit.h"
#include "Battle/LandMen.h"
#include "Battle/LandNight.h"
#include "Battle/LandOpening.h"
#include "Battle/LandPlay.h"
#include "Battle/LandMoments.h"
#include "Battle/LandReplay.h"
#include "Battle/LandReveal.h"
#include "Battle/LandSight.h"
#include "Battle/LandSoldiers.h"
#include "Battle/LandSound.h"
#include "Battle/LandTeamGun.h"
#include "Battle/LandTopple.h"
#include "Battle/LandWalkPan.h"
#include "Battle/LandWeather.h"
#include "Battle/Fates.h"
#include "Battle/ScreenRest.h"
#include "Battle/StraightMesh.h"
#include "Async/Future.h"

#include <array>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

/** (Speed, tc.Speed.SettleAhead; ALandBattle::TornMadeAhead) A piece of torn ground that has settled, the buffers of its
 * static mesh being worked out on another core: a copy of what the worker reads, since the piece itself may be torn again
 * meanwhile, and what it fills. The worker holds it too, so a battle that ends first leaves it to finish. */
struct FLandTornAhead
{
	int64 PieceKey = 0;
	/** The piece's ChangedAt when it was copied: torn again since, this is let go. */
	double Of = 0.0;
	LandField::Mesh Whole, Bare;
	LandField::ThinPaint WholePaint, BarePaint;
	std::vector<uint8_t> Loose;
	/** Painted by its thin paint; and with a far level without its loose soil (tc.Speed.FarHolesBare). */
	bool bThin = false, bBare = false;
	StraightMesh::FFilled Filled;
	/** The worker's own time on it, ms. */
	double Took = 0.0;
	TFuture<void> Done;
};

struct FLandBattleState
{
	/** The recording, read once (LandFeed), and its text (the men's and the tanks' cores read it for themselves). */
	LandFeed::Recording Rec;
	std::string RecText;

	// The cores: the fire, the sound, the camera, the words; the ground, the men, the tanks.
	LandPlay::Replay Play;
	LandSound::Mixer Mix;
	LandEye::Director Eye;
	/** (Camera specials, release 2) -TheaterLandWhistle: the attack's officer blows his whistle as he steps off, the
	 * film opening on him (LandEye WhistleAt, WhistleMan); and whether it has sounded. */
	bool bWhistleOn = false, bWhistleBlown = false;
	/** The earned names by block id, for the film's card (-TheaterLandNickCard): empty strings where none. */
	TMap<int32, FString> NickOfBlock;
	/** The walk pan's plan once chosen (-TheaterLandWalkPan, the Mac recipe's look 7; it asks EyeWorld below). */
	LandWalkPan::Plan Pan;
	LandDesk::Desk Desk;
	std::unique_ptr<LandField::Ground> Field;
	/** (tc.Speed.QuickField 1) The men's files as the other cores read them, from Open until MakeMen takes them. */
	std::unique_ptr<LandSoldiers::FAhead> SoldiersAhead;
	/** What stands where, for the camera (LandSight): the field's trees, shrubs and houses laid once, the men and the
	 * vehicles placed again each frame before the camera asks. */
	LandSight::Room Sight;
	/** The soldier files' head and chest bones (-1: none), by file, for placing the men in Sight and following a fall. */
	std::vector<std::pair<const LandMen::Soldier*, std::pair<int, int>>> SightBones;
	/** Every man as the camera's questions see him, and whether he is there to be asked of, worked out over the cores
	 * before they go on the list (LandParts::PlaceMovers, tc.Speed.NewsCores). */
	std::vector<std::pair<bool, LandSight::Man>> SightMen;
	/** The shell holes made so far (LandCrater), kept the whole battle. */
	LandCrater::Field Holes;
	/** The tanks' and lorries' track marks so far, and the corn their tracks laid flat (LandCrater), kept the whole battle. */
	LandCrater::Ruts Ruts;
	/** The corn and grass that burn, and the ground they leave black (release 2, the trial word "fieldfires";
	 * LandBattleWar.cpp makes and runs them). None with the word off. */
	std::unique_ptr<LandGrassFire::Fires> Fires;
	/** Mud memory's old ways as LayOldRuts laid them (none where it laid none): the old wrecks keep off them. */
	std::vector<std::vector<std::pair<double, double>>> OldRutWays;
	/** Old wrecks (release 2, -TheaterLandOldWrecks; LandHulk): the burnt-out armour of the battles fought here before,
	 * laid as the battle opens (none where none is asked: the yard empty, and nothing asks it anything). */
	LandHulk::Yard OldWrecks;
	/** A live battle's guard over them (ALandBattle::GuardOldWrecks): how far each track has been read (Yard::Reached). */
	std::vector<size_t> OldWreckSeen;
	/** What the vehicles have knocked down (release 2, LandTopple; ALandBattle::KnockDown): not begun where it is off; and
	 * this frame's hulls and thuds, kept so they are not made again each frame. */
	LandTopple::Field Topple;
	std::vector<LandTopple::Hull> ToppleHulls;
	std::vector<LandTopple::Thud> ToppleThuds;
	/** (Row "deepsound", land.trees.) The trees that struck the ground this frame, for the sound (PlaySound empties it). */
	std::vector<LandTopple::Thud> TreesDown;
	/** The ground drawn, cut over the dug holes' bowls (a tile's near ground split into parts once dug in). */
	LandCrater::Dug Dug;
	/** What is torn or laid on the ground, in the colours M_LandFields takes ("fieldrows": ALandBattle::ThinOf), by its kind
	 * and place as TornPieces has them. */
	std::map<std::array<int32, 3>, LandField::ThinPaint> Thinned;
	/** (Speed, tc.Speed.SettleAhead) The settled pieces of it asked of the other cores and not laid yet, two at most. */
	TArray<TSharedPtr<FLandTornAhead, ESPMode::ThreadSafe>> TornAhead;
	/** The soil a shell throws out here (LandCrater::ThrownOn). */
	LandField::Rgb8 Thrown;
	std::unique_ptr<LandMen::Crowd> Men;
	std::unique_ptr<LandKit::Battle> Armour;
	/** Release 2, the look bible's G10: the battle's weather (LandWeather::Pick: what falls, how hard, and the day's
	 * changes for it), picked once the field is laid; none (Kind None) without -TheaterLandFalling. */
	LandWeather::Weather Weather;
	/** Release 2 (tc.Look.Worn): the field's mean paint (linear, water not counted) and its dirt (WholeLook::FieldDust),
	 * read once a battle the first time either is asked (LandBattle.cpp's FieldDustOf: the men's soil, then the vehicles'
	 * lower third), so boots, knees and hulls take one colour. Unread until then. */
	bool bFieldDustRead = false;
	FLinearColor FieldMean = FLinearColor(0.0f, 0.0f, 0.0f, 1.0f);
	FLinearColor FieldDust = FLinearColor(0.0f, 0.0f, 0.0f, 1.0f);
	/** Effects (R2): the wrecks' film fire, -TheaterLandFilmFire (LandBurn). */
	LandBurn::Director Burns;
	/** Effects (R2): the crews getting out of knocked-out tanks, -TheaterLandBailOut (LandBail). */
	LandBail::Book Bails;
	/** Effects (R2): the fighters on call over the field, -TheaterLandAirSupport (LandAir; the scene's FlyOver,
	 * Battle/LandBattleAir.cpp): the plan, and what the effects kit has been told of it. */
	struct FAirSupport
	{
		bool bAsked = false, bOn = false, bMade = false;
		LandAir::Sky Sky;
		size_t Built = 0;                // the recording's air notes the plan was made from
		double Told = -1.0;              // the battle time the kit was last told up to (under 0: not yet)
		std::vector<LandAir::Plane> Planes;
		std::vector<LandAir::Gunner> Guns;
		std::vector<LandAir::Happen> Happens;
		std::set<int> Firing, Gunning;   // the kit's guns firing now: the planes' (GunIdOf) and the ground's (GunnerIdOf)
		std::set<int> Falling, Hit, Struck; // planes by key: going down with a trail, hit, into the ground
		/** Effects (R2): the downed pilots (-TheaterLandChutes): each one now, by his plane's key the shape his mesh was
		 * last built to (his canopy's open share in the air; 2 and its slump once down; and how far over he had gone
		 * there, his chute's mesh drawing him, else less than nothing), and once down his man in the crowd and the clips
		 * he is blended between (each one's time and how fast it was going: the art director's notes, 24 November). */
		bool bChutes = false;
		std::vector<LandAir::Chute> ChutesNow;
		struct FChuteMan
		{
			double Shape = -1.0, Lying = -9.0;
			int Made = 0, Moved = 0;     // his mesh made, and moved in place (for the 45 fps reading; told once, bCounted)
			bool bCounted = false;
			// Down, his silk between makes (moved in place toward its next step's shape: LandAir::SilkStep), its points
			// as last drawn and its slump then; and for the 45 fps reading, the most its points moved in a frame
			// (metres), its makes' time (ms: the last, the longest, all of them) and how many
			LandAir::SilkStep Step;
			std::vector<LandAir::V3> Drawn;
			double SlumpDrawn = -1.0, MovedMost = 0.0, MakeMs = 0.0, MakeMsMost = 0.0, MakeMsAll = 0.0;
			int SilkMakes = 0;
			int Man = -1;
			/** Whether the crowd has drawn his man yet (the crowd draws a new man only when its frame's rebuilds allow:
			 * he is kept in his chute's mesh till then, at most LandAir::RiderHoldFrames frames), and those frames. */
			bool bRiderSeen = false;
			int HeldFrames = 0;
			std::string File, Clip, WasClip;
			double Switched = -1.0, WasTime = 0.0, NowTime = 0.0, WasRate = 1.0, NowRate = 1.0;
		};
		std::map<int, FChuteMan> ChuteMen;
		/** The release 2 sound check (25 Nov 2026), -TheaterLandAirSound beside -TheaterLandAirSupport: the fighters on call
		 * heard (ALandBattle::SoundOverhead); off, silent as before. By plane key: its pass or dive heard, its wing guns'
		 * next take due (real seconds); by the ground's gun, its next burst due; the hits and strikes already heard; the
		 * battle's clock when last heard (no new burst while it stands still: paused, held for the live front, the card). */
		bool bSoundAsked = false, bSound = false;
		double SoundBattleWas = -1.0;
		std::set<int> Passed, Dived, HeardHit, HeardStruck;
		std::map<int, double> GunDue, GunnerDue;
		int GunTakes = 0, Passes = 0, GroundBursts = 0;
	};
	FAirSupport AirSupport;
	/** The release 2 sound check: each vehicle's commander's hatch as last heard (0 shut, 1 open: set when Vehicle::HatchOpen
	 * reaches its rim or its stop; under 0 not yet seen), for the clang of it shutting on its rim or swinging open to its stop (land.bodyCues
	 * hatch_shut, hatch_open: silent until a real take passes Brian's ear). */
	std::vector<double> HatchWas;
	Fates::Table FatesTable;

	/** Each recording track's man in the crowd and vehicle in the armour (-1: none), and back. */
	std::vector<int> ManOf, VehicleOf;
	std::vector<int> TrackOfMan, TrackOfVehicle;

	/**
	 * The support teams' weapons (release 2, on trial "teamguns"; Battle/LandTeamGun): a machine gun on its mount or a
	 * mortar at each team's key man (role hmg or mortar), stepped each frame from where the crowd draws him
	 * (ALandBattle::MakeTeamGuns). The weapon files read so far; each weapon, with its copies in its file's three instanced
	 * meshes (her mount, what turns, and a belt-fed gun's box that swings with her; -1: none yet); each track's weapon (its row in TeamGuns, -1 none), which the fire reads for her muzzle
	 * (PlayWorld.Muzzle) and her burst (PlayWorld.GunLook); and the files asked for and not read, each said once.
	 */
	struct FTeamGun
	{
		int Track = -1, Kind = -1;
		LandTeamGun::Gun Gun;
		int32 MountCopy = -1, TurnedCopy = -1, SwungCopy = -1;
		bool bMountShown = false, bTurnedShown = false, bSwungShown = false;
		/** Her gunner has been told he serves her (LandMen::Crowd::Serve). */
		bool bServed = false;
		/** How many of her crew (followers 1, 2 ...) have been told that she stands drawn. */
		int Mates = 0;
		/** Her crew with their hands on her (bCrewHands): ALandBattle::WorkCrews. */
		LandHands::ServedTeam Served;
	};
	bool bTeamGuns = false;
	std::vector<LandTeamGun::Kind> TeamKinds;
	std::vector<FTeamGun> TeamGuns;
	std::vector<int> TeamGunOf;
	std::vector<std::string> TeamFilesBad;

	/**
	 * Crews whose hands do the work (release 2, the trial word "crewhands"; Battle/LandHands): each field gun's and
	 * anti-tank gun's crew, and each team's weapon's above (FTeamGun::Served), told every frame before the men are posed
	 * what their hands do (ALandBattle::WorkCrews). Where each weapon file's two work, beside TeamKinds, and whether it
	 * has what they hold (one that has not is served as it was); each gun by her vehicle, and how many of the vehicles
	 * have been looked at for one. Off: her crew kneel by her with their rifles, as before.
	 */
	struct FCrewGun
	{
		int Vehicle = -1;
		LandHands::ServedGun Served;
	};
	bool bCrewHands = false;
	std::vector<LandHands::TeamPlan> TeamPlans;
	std::vector<uint8_t> TeamPlanned;
	std::vector<FCrewGun> CrewGuns;
	size_t CrewGunsSeen = 0;

	/**
	 * The tank commanders up in their hatches (LandMen riders, the soldiers thread's tank crews): one an American or
	 * German tank whose model the crew file's clips have a place on (MakeRiders), seated on her commander socket each
	 * frame and posed by her hatch, her roof gun's bursts and his end (RideTanks).
	 */
	struct FRider
	{
		int Vehicle = -1, Man = -1;
		/** His clips: in the hatch with his glasses, at the roof gun, firing it, and his two ends. */
		enum Kind { Hatch, Roof, Burst, Slump, Drop, Kinds };
		int Clips[Kinds] = { -1, -1, -1, -1, -1 };
		/** Each clip's root on this model: the socket moved forward, right and up of its facing (the clip's places). */
		LandMen::Vec3 Offsets[Kinds];
		float Long[Kinds] = { 1.f, 1.f, 1.f, 1.f, 1.f };
		float DropHide = 0.85f;         // die_hatch_drop's hide: his head under the rim (life seconds into it)
		float Phase = 0.f;              // his own offset into the loops (life seconds), so no two look about as one
		/** Her roof gun's bursts (battle time, in order): he takes the gun before them and fires each one. */
		std::vector<double> Bursts;
		/** When he is killed up in the hatch (a round that struck him there, or her end while he was up), -1 never; and
		 * the clip he dies by (Slump or Drop), or Kinds: not seen to die (thrown with her turret: gone at once). */
		double Killed = -1.0;
		int Dies = Kinds;
		/** What he plays now, and what he is leaving (blended out over a third of a second). */
		int Now = -1, Was = -1;
		float NowTime = 0.f;            // how far into Now (life seconds), as last posed
		double SwitchedAt = -1e9;       // battle time the clip changed
		float WasTime = 0.f;            // the left clip's time when it changed (life seconds)
		float Rise = 0.f;               // how far up out of the hatch he stood when last alive (0 down inside, 1 up)
		/** His field glasses' copy (the scene's GlassCopies; -1 none made yet), and whether it is in his hands now. */
		int Glass = -1;
		bool bGlass = false;
	};
	std::vector<FRider> Riders;
	/** Each vehicle's roof gun manned now (the German MG 34 is drawn only while it is: the tank modeller's rule); true
	 * where she has no commander drawn. */
	std::vector<uint8_t> RoofManned;
	/**
	 * Men in lorries (the Battle rules card's row "trucks", a live battle's): on, the lorries are drawn with their tilts
	 * stowed and each man the rules seat in one is shown on her bench, and getting down, as a rider dressed as he is
	 * (RideLorries, LandBench); his rider by his number in the crowd (-1: none yet, made as he first rides near the eye).
	 */
	bool bTrucks = false;
	std::vector<int> LorryRider;

	/**
	 * The men who ride the light cars and motorcycles (release 2: the art director's rule, none moves empty): her driver,
	 * and the seats her kind fills (a car's front passenger, a jeep's gunner at her gun, a sidecar's gunner or rider, a
	 * pillion where the machine has no sidecar seat), each from his army's infantry file's seat clips (the soldiers
	 * thread's ride_clips: a clip whose places name her model and that socket). He sits his seat's loop and slumps by its
	 * death clip from the moment she is knocked out (SeatLight, RideLight).
	 */
	struct FSeated
	{
		int Vehicle = -1, Man = -1;
		std::string Socket;
		/** His seat's loop and his death in it (-1: none), and each one's root offset from the socket. */
		int Clip = -1, Death = -1;
		LandMen::Vec3 Offset, DeathOffset;
		float Phase = 0.f;              // his own offset into the loop (life seconds)
	};
	std::vector<FSeated> Seated;
	/** Each vehicle looked at for seats yet (her men seated, or none to seat). */
	std::vector<uint8_t> SeatedDone;

	/**
	 * The carriers' benches as they stand this frame (the lorries and half-tracks whose models have bench seats,
	 * rider.1 to rider.10: LandKit::BenchesNow), for the lorried men aboard (LandMen's SeatFn, LandKit::BenchFor; Brian,
	 * 23 November 14:10Z: "troops are stuck under the truck"). Made before the men are posed (SeatCarriers); read by the
	 * men's posing threads at once, never written then.
	 */
	std::vector<LandKit::Benches> Carriers;

	/** A live battle's general: his clipboard and what his screen draws this frame (LandBattleCommand.cpp). */
	FLandGeneralShown General;
	/**
	 * Field notes (release 2, -TheaterFieldNotes; FieldNotes.h): a new general's first battle taught on his screen, one
	 * note at a time (LandBattleNotes.cpp fills the desk's facts, SLandBattleScreen draws the note). Begun once his
	 * screen first comes up; the units he has set down and the orders he has given so far, counted where they go to the
	 * rules (PlaceLive, OrderLive), and his presses of the key N (NextMoment); the unit under his pointer, a tag or a card (the screen's, -1 none).
	 */
	FieldNotes::Desk FieldDesk;
	bool bFieldBegun = false;
	int FieldPlaced = 0, FieldOrders = 0, FieldMoments = 0, FieldHover = -1;
	/** The chief of staff's whisper (release 2, -TheaterStaffWhisper; StaffWhisper.h): one line about the unit in his
	 * hand, begun with his screen as the notes are (LandBattleNotes.cpp), drawn by SLandBattleScreen. */
	StaffWhisper::Desk WhisperDesk;
	bool bWhisperBegun = false;
	/** The replay map (release 2, -TheaterReplayMap; LandReplay.h): laid from the recording once the after card is up
	 * (LandBattleReplay.cpp; 1 laid, -1 it could not be, 0 not yet), and its 20 seconds, drawn by SLandBattleScreen. */
	LandReplay::Map ReplayMap;
	LandReplay::Player Replay;
	int ReplayLaid = 0;
	/** The battle's moments and the way past its quiet stretches (release 2, the rule row `nextmoment`; LandMoments.h,
	 * LandBattleMoments.cpp): what has happened and is about to; the skip under way; the moment his screen offers him now
	 * (-1 none), and for how many real seconds nothing has been happening; the map the quiet is passed on, laid at the first
	 * skip (1 laid, -1 it could not be, 0 not yet), and how many of the rules' views it has. */
	LandMoments::Book Moments;
	LandMoments::Skip Pass;
	/** The quick way past them (the row `quickpass`): the scout's report, whether one is out, and whether the clock went over
	 * the whole quiet in this one frame (nothing in between is played). */
	LandMoments::Scout PassScout;
	bool bScoutOut = false, bPassJump = false;
	int MomentHere = -1;
	double QuietFor = 0.0;
	/** How each of his fights is going (release 2, the rule row `fares`; LandFares.h): read each frame while the row is on,
	 * SLandBattleScreen writes its words. */
	LandFares::Book Fares;
	/** His screen says ALL QUIET from this many real seconds of it on. */
	static constexpr double QuietSaid = 1.5;
	/** The opening his chief of staff points out (release 2, the rule row `opening`; LandOpening.h, LandBattleOpening.cpp), and
	 * the last one the log has told of. */
	LandOpening::Desk Opening;
	int OpeningTold = 0;
	LandReplay::Map PassMap;
	int PassLaid = 0;
	size_t PassViews = 0;
	/** The camera's world as the film has it (Open), kept for the general's view. */
	LandEye::World EyeWorld;
	/** The general's view (LandGeneralEye, the camera thread's): his own camera over the field while the film is not
	 * asked for; what he does to it this frame (the screen fills it: keys held, slides, wheel, pinch, a double click),
	 * the turn keys and the tilt keys held (-1..1), whether it is begun, and the film and his view switched this frame
	 * (the picture cuts). */
	LandGeneralEye::Eye GeneralEye;
	LandGeneralEye::Input GeneralIn;
	double GeneralTurnHeld = 0.0, GeneralTiltHeld = 0.0;
	bool bGeneralEye = false, bEyeSwitched = false;
	/** The free view's row (`freeview`, release 2) as it stood when his view began: the hill view, the low look by
	 * his tilt keys and the lock-on are his for this battle. */
	bool bFreeView = false;
	/** The shot the battle opens on (release 2, the trial word "openshot") has had its moment: come down, or left out
	 * where he had a view of his own as the battle began. */
	bool bOpenShotDone = false;
	/** How far his screen is away while that shot is filmed, 0 (as it is) to 1 (only the top bar and one line at the foot);
	 * the camera sets it every frame. bScreenTaken: he has pressed a key or a button, and the shot is to end; the camera
	 * sets it too where the shot ends by itself, and clears it once ScreenAway is back at 0. */
	double ScreenAway = 0.0;
	bool bScreenTaken = false;
	/** While he only watches (release 2, LandBattleWatch.cpp). How long he has touched nothing and how far his screen has
	 * stepped aside for it (the rule row `stepback`), and whether he has touched something since the last frame (his screen
	 * says so). */
	ScreenRest::Rest Rest;
	bool bRestTouched = false;
	/** A quiet stretch passed over for him while he touches nothing (the rule row `quietpass`). */
	ScreenRest::QuietPass QuietPass;
	/** The place his view keeps up with by itself (the rule row `keepup`), that it is to begin once the opening shot is down,
	 * and that he has been told how to have it back. */
	LandKeepUp::Keeper KeepUp;
	bool bKeepUpDue = false, bKeepUpTold = false;
	/** The battle's grand opening (release 2, the trial word "grandopen"; LandReveal): from beside his foremost men up and
	 * back to where his own view stands behind his line. It is only drawn in place of his view: GeneralEye stands at its
	 * end from its first frame, so his view is his the moment it is over. */
	LandReveal::Runner Reveal;

	/** The camera's pose this frame and the words on the screen. */
	LandEye::Pose Pose;
	/** The film director's own pose this frame, kept while the general's view has the camera (the film in a corner,
	 * release 2). */
	LandEye::Pose FilmPose;
	LandDesk::Words Words;

	/** Battle seconds shown, and real seconds since the battle opened. */
	double Battle = 0.0, Real = 0.0;
	/**
	 * Life seconds a battle second: the rules' clock runs about twice as fast as life (a man rushing at 6 m/s, a tank
	 * across a field at 10, every arm alike: the drill thread, 22 November), so the fight is played at half the battle's
	 * clock and tanks crawl at 5 m/s, men rush at 3. The men's clips and the tanks' are timed in life's seconds by it.
	 * "-TheaterLandLife=1" plays it as before (the battle's clock taken for life's).
	 */
	double Life = 2.0;
	/** Life seconds played (real seconds times the speed asked for): the effects kit's clock, so a shell's burst, its smoke
	 * and a burst's tracers run at life's pace while the battle's clock runs at half of it. */
	double Lived = 0.0;
	/** The speed asked for, against life (0: held; 1, 2, 4), and whether the scene still sets it itself (four times life
	 * until the armies are about to meet, then life). */
	double Speed = 1.0;
	bool bOwnSpeed = true;
	/** The speed this frame ran at, against life (the battle's clock ran at SpeedNow / Life). */
	double SpeedNow = 1.0;

	/** The men's draw (the battle-scale plan's GS3): a man the lens draws under ~2 px tall (CullPx) is not drawn, past
	 * MenCullFrom metres of seen distance (the usual 50 deg lens's), except in the wide mass shot, where the far men stay
	 * as dots; and at most MenRebuildsMax men's meshes made again for a new level of detail a frame, the rest kept at
	 * their old level a frame or two longer (a remade mesh rebuilds its whole draw). */
	double MenCullFrom = 1e12;
	int MenRebuildsMax = 50;
	/** The picture's lines a man 1.8 m tall stands over at 1 m, at the usual 50 deg lens and 665 lines (GS3's measure:
	 * Lines / D at D metres), for the mass shot's least size. */
	double MenLines = 1283.5;

	/** The night before the attack (LandNight): its shots, and this frame's (while NightNow.bNight its shots play and the
	 * battle's clock waits at its start; Dark and Black the night's light and the dip to black, over the dawn too). */
	LandNight::Prelude Night;
	LandNight::Frame NightNow;

	/** (tc.Speed.BattleCard) The field is laid and stands behind the opening's title card: its clock and the screen's wait. */
	bool bOpening = false;

	/** The battle's end: the last line shown, then the after card a few seconds on. */
	bool bOver = false, bCard = false;
	double OverReal = 0.0;
	/**
	 * After the break (release 2, the battle rule `pursue`). AfterSent: the phase (Rec.After, 1 asked or 2 pursuing) in
	 * which he gave his answer or ended the pursuit, 3 where he skipped his whole army's falling back, 0 with none sent: while it is the recording's phase still, his press
	 * is on its way to the rules, the buttons are put away and nothing is sent twice. AfterSeen: the phase as last said in
	 * the log. AfterStills: the stills of it taken by a walk pressed in code. AfterUp: the real seconds the question PURSUE
	 * or END has stood on his screen, 0 while it is not up.
	 */
	int AfterSent = 0, AfterSeen = 0, AfterStills = 0;
	double AfterUp = 0.0;
	/** A short note in the middle of the screen (the camera held, a cut asked for), and how long it has shown. */
	std::string Note;
	double NoteAge = -1.0;
	/** (SCREEN-4) A live battle that has stopped coming through, and what the screen asks him: 0 it has not; 1 stopped
	 * (ENTER his staff finish it, ESC he leaves it, nothing booked); 2 the rules ended it but its end did not come through
	 * (ENTER or ESC back with its result); 3 stopped in a film he only watches (ESC back to the map). */
	int Stalled = 0;
	/** The middle note that stays 5 s, not a command's 2.5 (field notes' NOTES OFF line): only while that one is up. */
	std::string NoteLong;

	// What each frame hands on, kept to save the allocations.
	std::vector<LandPlay::Effect> Fx;
	std::vector<LandPlay::Noise> Noises;
	std::vector<LandPlay::Loss> Losses;
	std::vector<LandSound::Take> Takes;
	/** Takes held for later (flash to bang, the same take held 0.15 s): the real second each is due. */
	std::vector<std::pair<double, LandSound::Take>> Later;
	std::vector<LandSound::Bed> Beds;
	/** The one-shot takes' voices (land.voices: ALandBattle::VoicePlayers holds a player for each), and the cuts due
	 * this frame. */
	LandSound::Voices Voices;
	std::vector<int> VoiceFades;
	/** Each vehicle's engine loop's name, worked out when her cue changes (ALandBattle::EngineLoopNames). */
	LandSound::EngineNames EngineNames;
};
