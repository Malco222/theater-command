#pragma once

#include "Battle/AirBail.h"
#include "Battle/AirFlakField.h"
#include "Battle/AirMarks.h"
#include "Battle/AirTurret.h"
#include "Battle/NationKit.h"
#include "Battle/ShipGuns.h"
#include "Effects/TheaterFxCore.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <utility>
#include <set>
#include <string>
#include <vector>

/**
 * The air battle acted out, in plain C++: how every aircraft of a formation flies, in formation and in the fight, and
 * what it does that the effects kit and the sound show (its guns, a hit, a fall, a straggler's smoke, flak round a box,
 * a stick of bombs). The same code runs in the game (AAirBattle hands it the battle's views and draws what it says)
 * and in the cloud, where tools/air-show plays a recorded battle through it and checks the flight (ruling 238, the air
 * battles thread's 3D handoff, sections 2, 9 and 10).
 *
 * The battle (src/battle/air) decides everything that counts: where each group is, its height, who it fights, who is
 * lost and how. Nothing here changes that. What is decided here is only what the battle leaves open: which model of a
 * formation falls when the group loses an aircraft, the line each fighter flies on its pass, the second its guns fire.
 *
 * Every aircraft flies as an aircraft does (Brian, 19 November: "the german plane outside not moving normal"; the
 * handoff's section 10): its nose along its path, no sliding sideways; banked into every turn as the turn needs
 * (bank = atan(v squared / (g r))); no turn tighter than 210 m; no more than 6 g, nor 160 degrees a second of roll;
 * speed lost in a climb and gained in a dive; never hovering, an escort at its bombers' speed weaving beside them.
 * Its passes are the historian's: the pass the contact names, three breaks in four a half-roll and dive beneath the box,
 * the climb back ahead for another pass, bursts of one to two seconds.
 *
 * Places are in board metres (X east, Y north, Z up: the battle's own board, the sea at 0). Headings are radians
 * clockwise from north, as the battle's own. Time: the battle's clock for the views and their events; the air clock
 * (the battle's times its scale, SKY.scale) for flight, guns and smoke, as the effects kit wants it.
 */
namespace AirShow
{
	using Vec = TheaterFx::Vec;
	using Dice = TheaterFx::Dice;

	enum class Act { Idle, March, Fight, Rout, Down };

	/** One gun of a loadout (src/battle/air/guns.ts): its kit row, mount, sockets and arc. */
	struct Gun
	{
		std::string Kind = "rifle";   // the effects kit's air_guns row: rifle, hmg, cannon20
		std::string Mount = "fixed";  // fixed, turret, hand
		std::vector<std::string> At;  // the model's sockets ("gun.nose", "gun.1", "turret.3")
		int N = 1;
		double Rate = 0.0;            // rounds a minute, each gun
		double Mv = 800.0;            // metres a second
		bool bArc = false;            // a gunner's arc: yaw [from, to] clockwise from the nose, degrees; pitch [low, high]
		double Yaw0 = 0.0, Yaw1 = 360.0, Pitch0 = -90.0, Pitch1 = 90.0;
	};

	struct Loadout
	{
		std::vector<Gun> Guns;
		double Conv = 0.0;                // where the wing guns cross, metres (0: none)
		std::vector<std::string> Silent;  // muzzles dark that month
		double ReachRifle = 370.0, ReachHeavy = 550.0; // how far a gunner fires
	};

	/** A bomber fallen out of its box (extra.strag). */
	struct Strag
	{
		int Id = 0;
		std::vector<int> Eng;  // its dead engines, from 1
		bool bFeather = true;  // its dead airscrew feathered, or windmilling
		bool bFire = false;    // its dead engine burning
		int Cover = -1;        // the escort group over it
		double Back = 0.0, Down = 0.0; // metres behind and below its box, along the box's heading
		bool bShown = true;    // shown as a model fallen out of its box (the view's model 1; AR1); else counted, never shown
	};

	/** Whom a fighter group is firing at this tick, and how hard (extra.fire). */
	struct Fire
	{
		int On = -1;
		double Rate = 0.0;
		std::string Pass;
		/** The beat of the passes on a box (the rules' beat; the defenders' fighters): going in, or standing off to form
		 * up again, and the air seconds of it left. -1: not said (an older recording, or no beat on this enemy). */
		double Go = -1.0, Wait = -1.0;
	};

	/**
	 * What a bomber group does in the dark, on a night raid the player flies himself (release 2, the row flyNight; the
	 * view's extra.flares, been, round, screw, rest and lit, src/battle/air/night.ts). bTold false: any other battle.
	 */
	struct InDark
	{
		bool bTold = false;
		bool bGreen = false;  // told to go round again for the green flares, or it has been; else it bombs on the red
		bool bBeen = false;   // it has been round
		double Round = -1.0;  // how much of its circle is flown, 0 to 1; -1: it is on none
		double Screw = 0.0;   // what is left of its corkscrew, 1 to 0
		double Rest = 0.0;    // how long until it can be ordered again, 1 to 0
		int Lit = -1;         // the searchlights' hold on it, a number that rises with each; -1: none
	};

	/** One air group as a view gives it. */
	struct Group
	{
		int Id = 0;
		int Side = 0; // 0 the raider, 1 the defender
		bool bFighter = true;
		std::string Name, Model, Nation, State, Form, Style, Box, Role, Strike, Job;
		std::string Cool;     // its engines: liquid or radial (the rules' extra.cool; empty in an older recording)
		/** The view named no model: the place's main one of its kind stands in until a view names it. */
		bool bModelGuessed = false;
		double X = 0.0, Y = 0.0, Alt = 0.0, Face = 0.0, W = 400.0, D = 300.0, Speed = 0.0;
		/** Alt is the height drawn (the view's extra.drawAlt where it gives one, and the show's own let-down for a
		 * torpedo group, Show::Heights); CountAlt the battle's own height band (extra.alt), which nothing drawn reads. */
		double CountAlt = 0.0;
		/** Metres a level bomber box's high squadrons (TightSlotOf's flights stepped up on the lead's right) fly over their
		 * places in it: a raid with some of its bombers higher than the rest (AirHeights::Level::Mixed). 0: the box as it is. */
		double StepUp = 0.0;
		bool bAbreast = false; // a torpedo group on its approach: low abreast, each on its own line to the ships
		double Ammo = 1.0, Run = 0.0;
		/** The pilots' brief (shown, never counted; -1 where an older recording does not say): the enemy group a fighter
		 * group is making for, the bomber group an escort guards, and its pilots' skill, 0 to 1. */
		int Quarry = -1, With = -1;
		double Skill = -1.0;
		int Figures = 0, Per = 1, N = 0;
		/** Its figures as the battle began (the view's figures0; its figures now where an older recording does not say):
		 * SlotOf lays a bomber box as wide as these fill it, so that it does not draw in as it loses them. */
		int Figures0 = 0;
		/** The boxes its models fly in, in trail (the view's extra.boxes, AR2: a bomber box of 24 models, SlotOf's eight
		 * vics of three; a fighter one of 20, five fours); 0 where an older recording does not say. SlotOf lays every
		 * model's box from its slot alone, so this is a reading only. */
		int Boxes = 0;
		/** Its corps (the view's extra.corps; -1 where the battle does not name it): which group of the board's
		 * place.bombers it flies with, for its nose art (Battle/AirNoseArt). The rules do not send it yet (sim.ts shown,
		 * the bridge's unitOut), and nothing else says which group is which corps, so until they do every group's
		 * paintings are dealt. A reading only. */
		int Corps = -1;
		Act Doing = Act::March;
		int Engaged = -1;
		std::vector<Fire> Firing;
		std::vector<Strag> Strags;
		std::vector<std::string> Flak;
		// A named ace in this group's lead (the rules' extra.ace, on the group's first unit only; Brian's named aces,
		// release 2): his title and name as the news gives them, his victories, and how many were each nation's (for
		// his marks, in the victims' symbols). Empty, 0 and empty when the group has none, or in an older recording.
		std::string AceName;
		int AceKills = 0;
		std::map<std::string, int> AceBy;
		// (The rules' tactical units and veteran crews, release 2: the rules helper's items 19 and 22 of Brian's list of
		// 11 December 2026; the rules send them only with their switches on, the Battle rules card's rows flyRealUnits
		// and flyAces.) A fighter group's squadrons (extra.squad): the models in each, for SlotOf to lay them as squadrons
		// of their own, echeloned and stepped up, instead of boxes of 20, and their names as its air force wrote them
		// ("4./JG 1"). A bomber box's veteran crews (extra.vets), for its tag. 0 and empty in an older recording or with
		// the switches off, and then nothing here moves a model.
		int SquadOf = 0;
		std::vector<std::string> SquadNames;
		int Vets = 0;
		InDark Dark; // (a bomber group of a night raid he flies himself)
	};

	/** One event of a view, with what the show needs of its extra. */
	struct Event
	{
		double T = 0.0;
		std::string What, Cue, Text, ChuteCue;
		int Unit = -1, Side = -1;
		double X = 0.0, Y = 0.0;
		bool bAt = false;
		std::string Kind;     // air:lost: explode, burn, spin
		int Chutes = 0;
		double Alt = -1.0;
		int By = -1;          // the group that brought it down; -1 flak or none
		bool bByFlak = false;
		int Strag = -1;       // a straggler's id (air:lost, air:straggle, air:limped)
		std::vector<int> Eng;
		int With = -1;        // contact: the other group
		std::string Pass;     // contact: the pass flown
		int Ship = -1;        // air:ship-hit, air:ship-sunk
		std::string How, Strike;   // air:lost: the way down (explode ... collide); air:ship-sunk: how she goes
		bool bBig = false;
		double After = 0.0;   // (the show's own, SetShipStruck) a torpedo's hit or end: air seconds after its strike's first
		std::string Name;
		// air:lost's way down (the air rules decide it, Brian 11-20 14:23Z: "many different ways a plan can go down"):
		int Fid = -1;              // this loss's own number; With, for struck and collide, the other's
		std::string Cause;         // struck, collide: debris, falling or ram
		int Hand = 0;              // the wing, tail or spin's side: -1 port, +1 starboard, 0 not said
		int Roll = 0;              // +1 or -1: which way it rolls or spins
		int Look = 0;              // 0 to 3: which of its way's looks
		double EngineAt = -1.0;    // which engine, 0 (port) to 1 (starboard)
		double FireAt = -1.0, Boom = -1.0, Dur = -1.0; // air seconds from the hit: the fire shows, it blows apart, it strikes
		bool bDitch = false;       // a glide onto the sea under control
		int Out = 0;               // crew seen climbing out after a ditching or crash-landing
		std::vector<double> ChuteAt; // air seconds from the hit when each parachute opens
		// air:hit (a hit survived): what shows, for how long, on which model of the formation
		std::string Mark;          // holes, smoke, pieces or fireout
		double For = 0.0;
		int Slot = -1;
		bool bFire = false;        // air:straggle: it falls out burning
		bool bFeather = false;     // air:straggle, air:fireout, air:regain, air:hit fireout: its dead airscrew feathered
		int GunBox = -1;           // air:lost, air:hit, a fighter: the box whose gunners brought it down or hit it (-1: not gunners)
		int GunSeat = -1;          // (and that bomber's seat in its group, as the battle numbers them; -1: not said)
		// air:lost, air:straggle: the bomber by name it is (extra.bomber, a group whose bombers the battle knows one by
		// one; the dispatch "That was <name>" names her): her nose art's number on the air thread's list, 0 a bare nose;
		// -1 not said. Shown only: the model that falls, or falls out of her box, for it wears that bomber's painting
		// (Battle/AirNoseArt; the review's R2, 25 November). Nothing in the show reads it.
		int BomberArt = -1;
		// air:lost (release 2, the rules' aces, the Battle rules card's row flyAces): the ace of its group this loss is,
		// by name (extra.aceDown), for PickToFall to bring down the aircraft his name and victories are painted on;
		// empty for any other loss, in every older recording and with the row off.
		std::string AceDown;
		std::string Part;          // air:lost: where it was hit, as the battle says (engine, wing, tail, cockpit, fuselage)
		/** The models it moves in the picture (AR1, a model falls only for its share of the losses): air:lost, how many
		 * fall (0 none: told, never shown; the last loss, the rest of the group); air:straggle, 1 a model falls out of
		 * its box, 0 none. 1 where an older recording does not say, as every loss was a fall. */
		int Models = 1;
		/** (Release 2, a raid on troops; the every-kind contract's section 4) air:mark-hit: the piece struck (its id in
		 * place.marks, -1 none), the men it cost a block (Strike says bomb or strafe, How burn, wreck, blast, scatter or
		 * near). air:strafe: the lane its pass goes down, from (FromX, FromY) to (ToX, ToY), Width across (bLane: the
		 * event gave one); Dur, its battle seconds. */
		int Piece = -1;
		int Men = 0;
		std::string PieceWhat;  // (air:mark-hit: what it struck, where the ticket sent only counts and names no piece)
		bool bLane = false;
		double FromX = 0.0, FromY = 0.0, ToX = 0.0, ToY = 0.0, Width = 0.0;
		// air:lost (release 2, the rules' crashes, the Battle rules card's row flyCrashes; Brian, 25 December 2026): the box
		// one of whose bombers this aircraft runs into on its way down, -1 none, and how many air seconds after the hit
		// (her own loss follows, How struck, With this one's Fid); and whether what struck her was an enemy going down.
		int StrikesBox = -1;
		double StrikesAt = 0.0;
		bool bFoe = false;
		/** (Release 2, a night raid) air:flares: which flares fell (red, green) at (X, Y), metres from the aiming point, and
		 * How well (good, fair, poor). air:lit, air:unlit: the searchlights' hold, its number, and the air seconds of it left. */
		std::string Colour;
		double Off = 0.0, Left = 0.0;
		int Light = -1;
	};

	/** A ship under attack, as the view's ships give it. */
	struct Ship
	{
		int Id = 0;
		Vec At;
		double Face = 0.0;
		std::string Class;
		bool bSunk = false;
		/** Whose she is (the recording's nation), her name, her side (0 the raiders', 1 the defenders'), her length and
		 * beam (metres), and the share of her guns manned (the view's ships.guns: Pearl's crews reach theirs as the
		 * attack goes on). Her anti-aircraft guns fire by them (ShipGuns, Show::ShipFire). */
		std::string Nation, Name;
		int Side = 1;
		double Long = 180.0, Beam = 20.0;
		double Manned = 1.0;
	};

	/** What the show asks of the effects kit, the stage and the sound this frame (all on the air clock). */
	enum class FxKind
	{
		Gun,        // a gun firing this frame: Key, At (muzzle), Aim, Vel (the shooter's), What (kind), Text (mount), Rate, Mv;
		            //   Tof and Reach over 0 when this frame's rounds end short of their life (see Fx)
		GunStop,    // Key
		Hit,        // rounds striking: At, Normal, Vel (the aircraft's), What (the gun's kind); Key the aircraft struck
		            //   (0: the ground or the sea), Text "air", "ground" or "water"; on an aircraft, Aim the place in its own
		            //   frame, Id the burst, Nth which strike of it, Part what the rounds found there; on the ground or
		            //   the sea (one Hit a round, where it comes down and when), Aim the rounds' way as they land.
		            //   Text "flak" and What "flak": no round but a splinter of a shell burst close by (the Flak effect
		            //   of the same frame) going into an aircraft that flies on: Key, Aim, Nth and Part as for a round,
		            //   Normal toward the burst, Id 0 (no burst of guns)
		TrailStart, // Key, At, Vel, What: smoke, fire, glycol; Size the burning aircraft's span (or the piece's size);
		            //   Text "piece" for a piece of a blown-apart aircraft, else the aircraft's own trail
		TrailMove,  // Key, At, Vel
		TrailStop,  // Key
		Flak,       // At, What: light, medium, heavy
		Blast,      // an aircraft blowing apart: Key (the aircraft), At, Vel, Size (its span)
		Fall,       // an aircraft lost, for its debris (the effects kit's AirFall): Key (the aircraft), At, Vel,
		            //   What (explode, burn, spin), Size (its span), Deck (metres: where its pieces leave sight)
		FallMove,   // a burning or spinning fall, every frame: Key, At, Vel; Deck -1 once, where it passes under the
		            //   deck through a hole, its debris row having been told the deck (the row stops shedding there)
		FallStop,   // the fall over, the model gone: Key
		Splash,     // something into the sea: At, Size (metres across)
		Crash,      // something into the land: At, Size
		BombHit,    // a bomb landing: At, What ("water" or "land"), Size (kg class: 250 or 500), Text "stick" for the
		            //   first of a stick of two or more (heard as the stick), "one" for a bomb alone, else empty
		Sound,      // a one-shot: What (the sound director's name), At
		Dispatch,   // an event's words, when it is shown: What (the event), Text, Side, Key (its unit)
		ShipHit,    // the stage's Hit: Key (ship), What (strike)
		ShipSunk,   // the stage's Sink: Key (ship), What (how), Size (1 the biggest blast), Text (the line)
		Smoke,      // a bombed target's column (air:rail, air:ruin): At
		ShipGun,    // a ship's heavy anti-aircraft gun firing: Key (the ship), At (its muzzle), Aim (where it is laid), What
		            //   (the gun, as ShipGuns names it), Size (its calibre, mm); its shell's burst follows as Flak (or a
		            //   Splash ahead of a torpedo plane) when it gets there
		// (Release 2, a raid on troops: Brian, 24 November, "if a bomber group is bombing troops instead of a factory or
		// town and they get intercepted than i want that playable"; only where the sky has marks)
		MarkHit,    // a hit the rules counted on a piece of the column, as the drawn bomb or rounds arrive (as ShipHit waits
		            //   for the bombs): Key (the piece's id), At (the piece, on the ground), What (the strike: bomb or
		            //   strafe), Text (how: burn, wreck, blast, scatter, near), Size (the men it cost a block), Id (the bomb's
		            //   own number, as its BombHit's Id; 0 for rounds, or none drawn), Part ("big" where the event says
		            //   it was a big one: extra.big). Its dispatch and its sound (the event's text and cue) come with it,
		            //   in the same frame, never before (the reviewer, 25 November: they had gone out as the event came)
		MarkGun,    // the column's light flak firing back (drawn only; it never decides a loss), every frame it fires: Key
		            //   (MarkGunBase plus the piece's id), At (its muzzle), Aim (where it is laid: short of the lead), Vel
		            //   (none: it stands), What (the kit's air_guns row, cannon20), Rate (rounds a minute), Mv; a GunStop with
		            //   its Key when the burst ends
		GunLay,     // (SetGunLays) a ship's light gun's crew on an aircraft and not firing, or waiting for one: Key (its stream),
		            //   At (its muzzle), Aim (the aircraft)
		Tear,       // (Show::SetCrashes) two aircraft tearing at one another, some times a second while they do: Key (the one
		            //   struck), At (where they touch), Normal (off her, toward the one that struck her), Vel (the two of them
		            //   in the mean), Size (metres across, what is torn there), Text "wing" or "body" (what of hers it is)
	};
	/** The column's light flak streams' keys (MarkGun): above every aircraft's guns' (a craft's key times 64) and below
	 * the ships' streams (ShipGuns::StreamBase, 1 << 27), so a MarkGun key is never a ship's (ShipGuns::IsStream). */
	constexpr int MarkGunBase = 1 << 26;

	struct Fx
	{
		FxKind Kind = FxKind::Sound;
		int Key = 0;
		Vec At, Aim, Vel, Normal;
		std::string What, Text;
		double Rate = 0.0, Mv = 0.0, Size = 0.0;
		double Deck = 0.0;
		int Side = -1;
		/** A Gun whose rounds of this frame end short of their life: the seconds and the metres of their flight from the
		 * muzzle to where they end, so the kit ends each tracer there and none is drawn on through an aircraft. They
		 * end where they strike (an aircraft the battle counted hit, the ground, the sea: Hit effects tell each strike),
		 * or a stream laid to miss burns out short of an aircraft farther on. 0: they fly out their life, clear of
		 * every airframe. */
		double Tof = 0.0, Reach = 0.0;
		/** A Hit on an aircraft: the burst it belongs to (Show::Moment::Id), which strike of that burst it is (from 0),
		 * and what the rounds found there: "skin", "fuel", "oil" or "coolant". */
		int Id = 0, Nth = 0;
		std::string Part;
	};

	/**
	 * The effects kit's room for falling debris (its AirFall, kit head 44af184). A fall's pieces hold places among
	 * the kit's puffs until they sink into the deck, up to 240 s for the light plates; a bomber blown apart holds about
	 * 100, a fighter about 50, a burning aircraft up to 10 over its fall, a spinning one up to 5. A fall is given its
	 * debris only while the pieces already falling leave room under Most, so the trails and the flak always keep
	 * theirs (the kit drops the farthest puffs first when it is full; a trail holds about 240). A burning or spinning
	 * fall leaves Keep of it for the next aircraft blown apart, whose debris row is the one the eye reads. Past that a
	 * blown-apart aircraft keeps the older torn flame and its few big pieces, and a burning or spinning one its trail.
	 * Times are the core's AirNow.
	 */
	struct DebrisRoom
	{
		int Most = 700, Keep = 100;
		int Peak = 0, Given = 0, Refused = 0, RefusedBlasts = 0;
		/** Puffs the falls given so far still hold at T. */
		int Holding(double T);
		/** A Fall effect: true if it is given its debris (and its puffs are counted from T). */
		bool Take(double T, const Fx& Fall);

	private:
		struct Lot
		{
			double Until = 0.0;
			int Puffs = 0;
		};
		std::vector<Lot> Lots;
	};

	/**
	 * The scene's room for smoke trails (the pre-check, 06:08Z). A trail lit holds about 240 of the effects kit's
	 * puffs; the kit from 1295edc keeps every flame on a full screen and sheds the farthest smoke first, so the scene
	 * lights up to 24 at once on that kit, 10 on an older one. A burning aircraft's own trail comes first: with the
	 * room full it takes the place of the oldest piece's trail (that piece's smoke stops and hangs), so no aircraft
	 * the dispatch says goes down burning falls without its flame. Plain C++, played by the cloud test too.
	 */
	struct TrailRoom
	{
		int Most = 10;
		int Peak = 0, Refused = 0, RefusedOwn = 0, PutOut = 0;
		/** A TrailStart. True if it is lit (or was already); OutPutOut: the key of a piece's trail put out to make room
		 * for it (to stop in the kit), else 0. bPiece: a trail that gives way to an aircraft's own when the room is
		 * full (a piece's, or a dead engine's thin "streak", which never clears); a lit trail's follows its newest kind. */
		bool Start(int Key, bool bPiece, int& OutPutOut);
		bool On(int Key) const;
		/** A TrailStop: true if it was lit. */
		bool Stop(int Key);
		int Count() const { return static_cast<int>(Lit.size()); }

	private:
		struct One
		{
			int Key = 0;
			bool bPiece = false;
		};
		std::vector<One> Lit; // in the order they were lit
	};

	/** One aircraft as it is to be drawn. */
	/** The parts an aircraft comes apart into; a wreck's piece may be several of them still in one. */
	enum PartOf : int { PartBody = 1, PartStarboard = 2, PartPort = 4, PartTail = 8 };

	struct PlaneOut
	{
		int Key = 0;
		int Group = 0;
		int Side = 0;
		bool bFighter = true;
		std::string Model, Nation;
		Vec At;
		/** Degrees: heading clockwise from north, pitch nose up, bank right wing down. */
		double Heading = 0.0, Pitch = 0.0, Bank = 0.0;
		double Span = 12.0;
		bool bShown = true;
		bool bOnGround = false;
		bool bFalling = false;
		bool bFiring = false;  // a fighter: its guns firing this frame
		int Target = -1;       // a fighter in the fight: the plane it is after
		/** A fighter: what its pilot is about, for the ride cameras to pick the moment by. "" in formation with nothing
		 * in hand; "closing" on the enemy it is making for; "escorting" by its bombers; in a fight "attacking" (a pass
		 * or a tail chase), "breaking" (away after a pass), "evading" (an enemy on its tail), "covering" (after the enemy
		 * on its partner's tail, or an escort chasing an attacker off its box), "positioning" (climbing back, or waiting
		 * its turn to go in), "going home" (hit, or its guns empty). */
		std::string Task;
		/** A fighter flying another's wing: his leader's key (-1: he leads, or flies alone). */
		int Leader = -1;
		double Speed = 0.0;    // metres a second along its path
		/** Its vapour trail, 0 to 1 (the audit's 4.12): 0 under the day's trail height (Show::TrailM), building to 1 over
		 * the 600 m above it; 0 when it is falling or its engines are dead. For the effects kit's vapour trail, one
		 * strip an engine (the plan's effects item 1; the kit has no such trail kind yet): how thick it streams. */
		double Vapour = 0.0;
		/** Its dead engines (from 1, as the model's engine.N), their airscrews feathered (stopped) or windmilling, and
		 * how far the soot behind them has built, 0 to 1 over about 30 s from when the engine died (the art director:
		 * it builds over 20 to 40 s and stays, after a fire is out and back in the box too). */
		std::vector<int> DeadEngines;
		bool bFeathered = false;
		double Soot = 0.0;
		/** She flies on with an engine burning. For the battle's last picture (Battle/AirLastShot): the show never reads it. */
		bool bBurning = false;
		/** And where on her, in her own frame (metres: X forward, Y right, Z up). For the first attack's film (Battle/AirClashFilm). */
		Vec Burns;
		/** (SetEngineOut) Each dead engine's airscrew as it runs down to its stop, one for each of DeadEngines in its
		 * order: under 0 while it still turns too fast for its blades to be seen (the scene draws its disc as a live
		 * one's); from 0 up, the degrees its blades have turned since they first showed, slowing, and the same number
		 * from then on once they stand. Read only where bFeathered. Empty with the row off, and for an aircraft with
		 * no dead engine: the scene stops a feathered airscrew at once where it stands, as before. */
		std::vector<double> DeadTurned;
		/** (SetEngineSpent) Its dead airscrew was never feathered: it windmilled until its engine seized, and now stands
		 * still or runs down to it. bFeathered is told true with it, since it is drawn the same way. */
		bool bSeized = false;
		/** A bomber's bay doors, 0 shut to 1 open (the model's bay.port and bay.starboard turned that share of their
		 * travel): opened on the last seconds of the bomb run, held open while the stick falls away, then shut. */
		double Bay = 0.0;
		/** Its stick's last bomb has left the bay: the load the model racks there is gone (kept in place until then, so
		 * that each bomb seems to come out of it; a bomber shot down before it dropped takes hers with it). */
		bool bBombsGone = false;
		/** How many of her stick have left her so far: the row "flyBombLook" draws the rest still hanging. */
		int StickAway = 0;
		/** The bursts that have struck it so far (each a run of Hit effects along it), for marks on the model. */
		int Struck = 0;
		/** A bomber the battle has named (Event::BomberArt): the nose art's number of the bomber by name the loss she fell
		 * for, or her falling out of her box, says she is (0 a bare nose); -1 where none has named her, or the loss she
		 * fell for named none. For her nose art only (Battle/AirNoseArt): the show never reads it. */
		int NamedArt = -1;
		/** (the row "flyGunsTurn", Show::SetGunsTurn; empty with it off, and for a fighter) Her gunners with a fighter in their
		 * sights this frame, or watching one come in, for the guns drawn on her to follow (Battle/AirTurret): the key of the mount's first Gun effect and
		 * how many guns it has; where they are, and the way they are laid, or fired this frame, in her own frame (X forward, Y
		 * right, Z up). */
		struct GunLine
		{
			int Key = 0, Of = 1;
			Vec At, Way;
			bool bFiring = false;
		};
		std::vector<GunLine> GunLines;
		/** What of it has torn away on its way down (PartOf; 0 whole), and how far out a wing parted, as a share of the span
		 * from its middle. The piece that falls says the same of itself (Thing::Part). For the drawing of it only. */
		int Gone = 0;
		double GoneAt = 0.0;
	};

	/** The small things drawn in one mesh: a parachute, a piece of a wreck, a bomb or a torpedo. */
	enum class ThingKind { Chute, Piece, Bomb };
	struct Thing
	{
		ThingKind Kind = ThingKind::Piece;
		int Key = 0; // its trail, for a piece
		Vec At, Vel;
		double Spin = 0.0, Size = 1.0, Age = 0.0, Heading = 0.0;
		bool bOpen = false;
		bool bTorpedo = false;
		/** A bomb: on the first of its stick, the stick's size (0 on the rest: the first's landing is heard as the
		 * stick's); and whether its fall's last moment has been weighed for its rush (mix impacts.incoming.bomb). */
		int Lead = 0;
		bool bRushed = false;
		/** A piece that flutters down slowly, as a torn wing or panel does, at about this many metres a second (0: it
		 * falls as a stone does); and how long it lives, air seconds. */
		double Flutter = 0.0, Life = 400.0;
		bool bTrail = false; // it trails fire or smoke (its Key the trail's)
		bool bMeeting = false; // (Show::SetCrashes) a piece on its way to the bomber it strikes
		/** 1 while it may still pass into the deck, and passes out of sight in any drawn tile it falls into (under one
		 * tile's foot it may yet fall into a lower tile beside it); 0 once it is under the deck's laid base, or there is
		 * no deck, and it falls on to the ground or the sea. */
		double Deck = 0.0;
		/** (A raid on troops; only where the sky has marks) A bomb: its group, its own number (its BombHit's Id), where it
		 * is to come down (bWant: steered there, a few metres a second across its fall, so that a counted hit lands on
		 * its piece and every other bomb clear of every piece: AirMarks), and the hit it carries (Show's held hits, -1
		 * none). */
		int Group = -1;
		int Serial = 0;
		bool bWant = false;
		double WantX = 0.0, WantY = 0.0;
		int Carries = -1;
		/** (and the air seconds of fall it had left at (WantX, WantY) as it was last steered: kept, so that a hit waiting
		 * for a bomb is weighed against each bomb without working its fall out again every frame) */
		double LandLeft = 0.0;
		/** (A bomb or a torpedo, for the eye only: nothing the fight counts reads these.) Which real one it is, its place
		 * in Battle/AirBombs.h's Kinds (-1: none named), by the aircraft that let it go; its own number for the way it
		 * rocks as the air takes its fins; and whether it was stowed nose up and leaves tail first (the He 111's and the
		 * SM.79's). Drawn so with the row "flyBombLook" on. */
		int Sort = -1;
		double Sway = 0.0;
		bool bTailFirst = false;
		/** A piece: which of its aircraft's parts it is (PartOf; 0 a panel or a scrap), and where a wing of it parted, as
		 * PlaneOut::GoneAt. Its aircraft's key is an eighth of its own. For the drawing of it only. */
		int Part = 0;
		double PartAt = 0.0;
		/** (SetShipStruck) A dive or a level bomber's bomb: the ship it was aimed at (-1 none), and whether it is one that
		 * strikes her (it carries a hit the battle counted) or one that falls beside her. */
		int Ship = -1;
		bool bStrikes = false;
		/** (SetShipStruck) A level bomber's: when it is next steered for where it is to come down (a box lets hundreds go). */
		bool bLevel = false;
		double SteerAt = 0.0;
		/** (SetBail) A parachute: the man himself, from the moment he climbs out (Man.bOn; bOpen from when his canopy is
		 * full). Which aircraft he left: Man.From, her key. */
		AirBail::Man Man;
	};

	/** An aircraft's size and where its engines and gun stations are, in its own frame (X forward, Y right, Z up). */
	struct Shape
	{
		double Span = 11.0, Long = 9.0;
		double Body = 1.3;                       // its fuselage's depth, metres
		std::vector<Vec> Engines;                // engine.1 (port outer) onward
		std::map<std::string, Vec> Stations;     // nose, chin, top, ball, waistL, waistR, tail, radio
		bool bDive = false;                      // a dive bomber: brakes, a 5 g pull-out
		// (the row "flyGunTrue", LayTrueGuns; empty, 0 and false with it off)
		std::map<std::string, Vec> Guns;         // her file's gunners' muzzles by socket ("turret.3"), about the middle of her box
		double HullZ = 0.0;                      // how high her fuselage's middle lies from the middle of her box
		bool bRearGun = false;                   // one gunner alone, at her back seat (window "top"), firing aft
	};
	/** The built-in shape of a model, by name, until the model files carry their sockets. */
	Shape ShapeOf(const std::string& Model, bool bFighter);
	/** "Gunners' fire true to their guns" (Show::SetGunTrue): a bomber's shape with every gunner's window at his own gun in
	 * the file she is drawn from, and no window on an aircraft with a rear gunner alone but his. */
	void LayTrueGuns(Shape& S, const std::string& Model);
	/** Whether a bomber's one gunner is at her back seat: the carrier aircraft, the Stuka, the Sturmovik. */
	bool RearGunOnly(const std::string& Model);
	/**
	 * The finer B-17 (the Battle rules card's "Finer B-17", row b17Fine, release 2): whether this battle draws the B-17 from
	 * the modeller's newer file, set once as an air battle begins (AAirBattle::B17FineRead) and read by ShapeOf, whose
	 * B-17 then has her engines where that file's sockets put them (her span, length and gunners' stations are the same).
	 * Off unless set: the B-17 as she always was.
	 */
	void SetFineB17(bool bOn);
	bool FineB17();
	/** The new B-17 in the finer one's place (the Battle rules card's row "flyB17New", with the Finer B-17 on; AIR-SCENE.md
	 * item 120): set once as an air battle begins (AAirBattle::B17NewRead), read by FileOf and ShapeOf. Off unless set. */
	void SetNewB17(bool bOn);
	bool NewB17();
	/** The model file a sculpted model is read from (Content/Models/<it>.json): "B17Fine" for "B17" when bFine ("Hull/B17New"
	 * with NewB17), else its own name. AAirBattle::ModelFor names its shapes by it, so every reader and every kept shape follows. */
	std::string FileOf(const std::string& Kind, bool bFine);
	/**
	 * The finer bombers and attack aircraft (the Battle rules card's "Finer bombers and attack aircraft", row flyPlanesFine):
	 * whether this battle draws the He 111, the Stuka, the Sturmovik, the plain twin-engined bomber and (22 December)
	 * the Lancaster, the Dauntless, the Kate and the Val from the modeller's
	 * newer files, set once as an air battle begins (AAirBattle::PlanesFineRead) and read by ShapeOf, whose He 111, Stuka,
	 * plain bomber and Lancaster then have their engines where those files' sockets put them (spans, lengths and gunners' stations
	 * the same), and by LayTrueGuns, whose Dauntless then has her finer file's guns and their travel. Off unless set.
	 */
	void SetFinePlanes(bool bOn);
	bool FinePlanes();
	/** The model file of the eight when bFine: "He111Fine", "StukaFine", "SturmovikFine", "LancasterFine", "DauntlessFine", "KateFine", "ValFine", and "BomberFine" for "Bomber" or a
	 * nation's stand-in "Bomber:<nation>"; any other name, or bFine false, its own. (Apart from FileOf, which is the B-17's.) */
	std::string FinePlaneFileOf(const std::string& Kind, bool bFine);
	/**
	 * The countries' own machines (Battle/NationKit.h, the row "ownmachines"): whether this battle draws a nation's plain
	 * fighter or bomber ("Fighter:GRE", "Bomber:GRE") as a type it had, and the years its designers have reached; set once as
	 * an air battle begins, off unless set. Looks only: the rules go on by the name they gave.
	 */
	void SetOwnMachines(bool bOn, const NationKit::Reach& By);
	/** The type a plain machine is drawn as ("P24" for "Fighter:GRE", or for "Fighter" and "GRE"); empty for any other name,
	 * and for all of them with the row off. ShapeOf and LayTrueGuns, asked by the plain name, answer with that type's. */
	std::string OwnMachineOf(const std::string& Model, const std::string& Nation = std::string());
	/** Whether a shape's name ("He111Fine:GER") is one of the eight finer files' (their close-up copies are counted). */
	bool IsFinePlaneShape(const std::string& ShapeKey);
	/** Where a slot of a group's formation lies (the flyover frames its lead three by it). */
	Vec SlotOf(const Group& G, int Slot);
	/**
	 * A bomber's place in the stream, on a night raid the player flies himself (SlotOf gives it to any group the night has
	 * told of, Group::Dark). By night no box was flown: each crew flew its own course and hardly saw another. StreamWide
	 * abreast and as deep as it takes, StreamAcross and StreamDeep metres apart and no two neighbours at one height, each off
	 * its even place by a throw of its own that is the same every time: room for each to corkscrew in (Show::Corkscrew).
	 */
	constexpr int StreamWide = 5;
	constexpr double StreamAcross = 340.0, StreamDeep = 320.0, StreamHigh = 130.0;
	Vec StreamSlotOf(const Group& G, int Slot);
	/**
	 * Where a slot of a day bomber box lies at the real spacing of the 8th Air Force's combat box (Show::SetTightBox;
	 * Brian, 27 November 2026 01:22:39Z, with a picture of the Bremen raid: "why are all the bombers skattered like
	 * this? was this normal?"). SlotOf's eight vics of three in the same order (the lead; the high flight to the right
	 * and the low to the left; the low-low behind them; then the flights outboard of those), each flight at a height
	 * of its own, and spaced as
	 * the B-17 Pilot Training Manual (Headquarters AAF, 1943) and the 303rd Bomb Group's own SOP (15 October 1944) fly
	 * them, from the model's span and length, never from the rules' w and d:
	 * - a wingman level with his leader (the manual: "on the level of the lead airplane"), TightClearM (50 feet) clear of
	 *   his wingtip across and of his tail behind;
	 * - each flight's leader TightClearM outboard of the wingman of the flight beside it, stepped TightStepM / 2 (75
	 *   feet, the 303rd's high and low flights) up or down; the next row of flights TightRowM (100 feet, the manual's
	 *   high and low squadrons "100 feet behind") behind; a whole stack, TightStepM (150 feet, the manual's squadrons
	 *   "150 feet above" and below the lead);
	 * - a second box of 24 in trail TightClearM behind the last of the first, four stacks under it (a combat wing's
	 *   low group).
	 * A box the rules have shaken (extra.box "loose": the group wavering) opens to the 1942 spacing, TightLooseM (100
	 * feet) clear where the tight box keeps TightClearM; one come apart ("broken": routing, or the group in a rout)
	 * spreads twice as wide and a third higher, as the early 1942 group stood ("nearly 2,500 ft across", "600 ft high":
	 * Freeman, The Mighty Eighth War Manual, p. 42), each aircraft off her place as SlotOf has a broken box. A level
	 * box only: a torpedo or dive bombers' group is laid as SlotOf lays it. Never two within 50 feet of each other's height closer
	 * than 1.2 spans level (Tools/air_show/air_tight_box_test --slots).
	 */
	Vec TightSlotOf(const Group& G, int Slot);
	/** How far behind the lead's place a tight box's last row is, and a straggler's two lengths and 50 feet more. */
	double TightTailOf(const Group& G, double Long);
	constexpr double TightClearM = 50.0 * 0.3048, TightLooseM = 100.0 * 0.3048, TightRowM = 100.0 * 0.3048, TightStepM = 150.0 * 0.3048;
	/** In a box that tight a fighter's dive after his pass, or his way past, can lie through a bomber of a lower
	 * flight: he looks ClearAheadT air seconds ahead and passes ClearMissM over or under her (Show::ClearOfBox). */
	constexpr double ClearAheadT = 1.5, ClearMissM = 12.0;
	/** Whether a point of an aircraft's own frame lies in its airframe (the fuselage, the wing, the tailplane, the
	 * fin), grown by Grow metres all round: what a round strikes, and what a stream laid to miss is kept clear of. */
	bool InAirframe(const Shape& S, const Vec& Point, double Grow = 0.0);
	/** Whether a round of her own gunner's is in her: her fuselage, wing and tail at their height in her file (LayTrueGuns;
	 * InAirframe's where they are not laid, "Gunners' fire true to their guns" off). */
	bool InOwnAirframe(const Shape& S, const Vec& Point);
	/** A round's place Age seconds after it left the muzzle at Vel (its gun's speed along its aim and the aircraft's
	 * own velocity): the effects kit's own flight for an air gun's round, slowing by Drag a second and falling. */
	Vec RoundAt(const Vec& Muzzle, const Vec& Vel, double Age, double Drag = 0.36, double Drop = 9.81);

	/** The flight's own checks, kept as the show runs (the cloud test reads them). */
	struct Checks
	{
		double MostSlip = 0.0;        // degrees between the nose and the path, outside a spin (by construction 0)
		double LeastRadius = 1e9;     // metres, of any turn, outside a fall
		double MostG = 0.0;           // outside a fall
		double MostRoll = 0.0;        // degrees a second
		double LeastFightSpeed = 1e9, MostFightSpeed = 0.0; // a fighter on a pass or in a turning fight, m/s
		double MostJump = 0.0;        // metres an aircraft moved in a frame beyond its speed (a pop)
		int Falls = 0, Chutes = 0, GunFrames = 0, Hits = 0, FlakBursts = 0, Bombs = 0, Passes = 0, UnderBreaks = 0, OverBreaks = 0;
		int MostGunsAtOnce = 0, SharedWindows = 0;
		/** Sticks let go and their bombs; bombs that left a bay whose doors were not yet open (a model with no bay
		 * draws none, so it counts only the core's own doors); bays still open 8 s after their stick was gone. */
		int Sticks = 0, StickBombs = 0, BombsThroughShutDoors = 0, BaysLeftOpen = 0;
		/** Drop on the lead (Brian, 22 November 04:11Z: "the lead plane always drops the bombs first and the rest
		 * follow"): first bombs let go after the box's lead's, and before it (none, by construction); the least and the
		 * most air seconds after his. The rally (04:11Z: "after the bombers drop their bombs they close the bomb bay
		 * doors and start turning back home"): boxes that turned for home on their lead; steps a bomber in its place
		 * in a turning box banked more than 5 degrees against the lead's way round, of all such steps; the most bank in
		 * a rally turn, degrees. */
		int DropsOnLead = 0, DropsBeforeLead = 0;
		double OnLeadLeast = 1e9, OnLeadMost = 0.0;
		int Rallies = 0;
		long RallySteps = 0, RallyAgainst = 0;
		double RallyBankSeen = 0.0;
		/** Each box's rally over, its air time, by group; and the farthest from the box's lead (metres) a model was made
		 * to close up a box flying on him after its bombs (RallyFrame). */
		std::map<int, double> RallyOver;
		double RallyMadeFar = 0.0;
		/** The bombers out of their box's shape this frame, by key: a straggler fallen out of it, or a model made still
		 * closing up to its slot (neither is in the box's turn, nor its spread). */
		std::set<int> NotInBox;
		/** The bombers flying their place in a box this frame (not closing up, not straggling), by key: how far each is
		 * from her own slot's place as the battle lays it (metres, level; a slide's place is not her slot's). */
		std::map<int, double> SlotGap;
		int Rushes = 0; // falling bombs' rushes given (bomb_release, ending at the landing, within 400 m of the eye)
		std::map<std::string, int> FallsBy;  // falls begun, by the way down they play
		int FallsOnTime = 0, FallsOffTime = 0; // falls that struck the sea or ground within a quarter of the battle's dur, or not
		double MostOffTime = 0.0;            // air seconds, the worst of those
		int ChutesOffTime = 0;               // parachutes not opened when the battle said
		// (SetBail) men seen leaving their aircraft; let out sooner than their canopies' time allows, since she was near
		// the ground; not shown at all, since she was in it or a moment from it; and come down, on land and in the sea
		int BailsOut = 0, BailsLow = 0, BailsNone = 0, BailsDown = 0, BailsAtSea = 0;
		int HitsShown = 0, FiresOut = 0, Regained = 0, Ditched = 0;
		// The fighter pilots (the pilots' section of AirShow.cpp):
		int Fights = 0;                    // fighter groups that came to blows
		int Waves = 0;                     // passes the battle's beat opened on a box
		double BeatIn = 0.0, BeatOut = 0.0; // air seconds of fighters' fire on a box with a beat: in the pass (or within 3 s after it), standing off
		int Threats = 0, Evasions = 0, SplitS = 0, Reversals = 0, Covers = 0, YoYos = 0; // an enemy seen on a tail; what was done about it
		int Scissors = 0, ScissorTurns = 0, ScissorWins = 0; // scissors begun; the times a pilot in one rolled back into the other; those won (one came out behind the other)
		double LongestScissors = 0.0;      // air seconds, the longest of them
		int GuardChases = 0, GuardReturns = 0; // an escort kept by its box going after an attacker, and coming back
		int Hurt = 0, Dry = 0;             // fighters that left the fight hit, or with their guns empty
		int FallsByFighters = 0, FallsUnderFire = 0; // aircraft a fighter group brought down; those with its guns on them as they fell (or within 25 s before)
		int FallsHeld = 0;                 // of those, held a few seconds for the guns to bear
		double WingSum = 0.0;              // metres from wingman to leader, summed over the steps a wingman flew his wing
		long WingSamples = 0, WingFar = 0; // those steps, and those of them over 500 m from his leader
		double LongestWait = 0.0;          // air seconds the longest any leader went between passes on a box
		double LowestFight = 1e9;          // metres over the ground or the sea, the lowest a fighter flew in a fight (not a strafing run)
		double LowestChase = 1e9;          // (and the lowest one flew after a torpedo plane at wave-top, over the sea: not counted above)
		/** The torpedo planes (the audit's 4.5): the lowest one flew over the sea or the ground, not falling; how many
		 * torpedoes went and the least, middle and most height and speed of the plane as each left; falls begun low
		 * (under LowFallM over the ground or the sea, or too low for the battle's time at 8 m/s), which strike sooner
		 * than the battle's time for the fall. */
		double TorpedoLowest = 1e9;
		std::vector<double> TorpedoDropAt, TorpedoDropSpeed;
		std::vector<std::string> TorpedoDropModel;
		int FallsLow = 0;
		int FallsTrue = 0;                 // falls from a height drawn over the battle's band, as long as an aeroplane takes from there
		/** Losses told with no model falling, stragglers counted but not shown falling out (AR1: Event::Models 0). */
		int LostUnshown = 0, StragUnshown = 0;
		/** Dive bombers after their pull-out and torpedo planes after their drop: the highest one flew over the ground or the sea
		 * (they leave low and never climb back). */
		double LeftLowMost = 0.0;
		// The gunnery (AirShow.cpp, "The gunnery"): only a hit the battle counted is drawn striking.
		int Bursts = 0, BurstsOn = 0;      // fighters' bursts; those of them that struck an aircraft
		int BurstsAsked = 0;               // of the bursts, those a pilot opened because a hit the battle had counted was his to make
		long AimSteps = 0;                 // steps a pilot flew his sight on to an aircraft the battle had counted his to hit
		int GunnerBursts = 0, GunnerBurstsOn = 0; // bomber gunners' bursts; those that struck a fighter
		/** By the gunner's window (nose, chin, top, radio, ball, waistL, waistR, tail): the steps a fighter was in his arc
		 * (the nearest to his bomber, or the one the battle gave him), and the bursts he fired. */
		std::map<std::string, long> GunnerSees, GunnerFires;
		int Strikes = 0, GroundStrikes = 0; // Hit effects on aircraft; on the ground or the sea
		int ToGuns = 0;                    // aircraft the battle lost to guns (a fighter group's, or a box's gunners')
		int ToGunsStruck = 0;              // of those, falling as the stream that brought them down struck them
		int ToGunsLate = 0;                // falling from a burst that struck them some seconds before
		int ToGunsUnseen = 0;              // falling with no strike on them (no gun came to bear in time)
		int GunnerKills = 0, GunnerKillsSeen = 0; // fighters lost to a box's gunners; those a gunner's stream was seen to strike first
		int HitsToGuns = 0, HitsStruck = 0, HitsLate = 0, HitsUnseen = 0; // hits survived and bombers shot out of their box, to guns: as for the losses
		long StreamSteps = 0, HeldSteps = 0; // a stream's frames wanted; those not fired, no line clear of every airframe being open
		long WideSteps = 0, ShortSteps = 0; // those laid off their aim to pass clear of an aircraft; those ended short of one farther on
		long GroundSteps = 0;              // those ending on the ground or the sea
		/** (Release 2) Gunners hold fire with a friend in the line (Show::SetGunLine; all 0 with it off): a gunner's
		 * stream steps held for a friend in his line (in HeldSteps too), and of them those carrying a burst the battle
		 * counted; the mounts passed over in giving one, their line to the fighter crossed by a friend; the bursts the
		 * battle counted whose gunner held for one, and the losses among them; those handed back for another window, and
		 * the losses among them. */
		long GunLineSteps = 0, GunLineCarrying = 0, GunLineSkips = 0;
		/** (SetGunTrue; 0 with it off) Stream steps held because the sidestep past a fighter's edge would have swung a
		 * gunner's line faster than he lays it (in HeldSteps too). */
		long SwingHolds = 0;
		/** (SetGunsTurn; 0 with it off) Stream steps held because his gun was not yet laid on the line (in HeldSteps too). */
		long BearHolds = 0;
		int GunLineBursts = 0, GunLineKills = 0, GunLineHanded = 0, GunLineKillsHanded = 0;
		/** (and the losses held on past their time for a window's line to clear; those the battle named a bomber for that
		 * went to another of her box, every window of hers that bore having a friend in its line) */
		int GunLineHeldOn = 0, GunLineNamedElsewhere = 0;
		/** (and of the gunners' losses a friend in a line held, those then seen struck by a gunner's burst, and those shown
		 * with no burst, their time up: the hold's own losses, which the row is to have none of) */
		int GunLineKillsStruck = 0, GunLineKillsUnstruck = 0;
		/** (and, for the gun line test's timing rows, air_gun_line_test: each frame a gunner carrying a burst the battle
		 * counted held for a friend in his line, 'h'; each frame, once one had held him, that his line was clear and he
		 * fired on, 'c'; the burst handed back, 'g'. Each with the burst, the air time and his true aim, OnAt. Written only
		 * with the row on and read by nothing in the show: empty with it off) */
		struct LineMark
		{
			int Id = 0;
			char What = 'h';
			double T = 0.0, OnAt = 0.0;
		};
		std::vector<LineMark> GunLineMarks;
		double MostLay = 0.0;              // degrees, the most a fighter's fixed guns were laid off his nose
		int StrikesDropped = 0;            // strikes not drawn, an aircraft already going down being in the way
		int StrikesWide = 0;               // strikes not drawn, the aircraft having turned out of the rounds' way while they flew
		int StrikesOthers = 0;             // strikes drawn for a burst's slower or faster rounds, landing apart from any other
		int HitsToFlak = 0, FlakStrikes = 0; // hits survived and bombers put out of their box by flak; the splinters drawn on them
		int HitsUnderShips = 0;              // (SetShipFlak) of those, hits with a ship's light guns laid on the plane as it is struck
		int FlakKillsShown = 0;              // (SetFlakHits) losses to flak whose shell was drawn hitting: the burst off the part, its splinters
		int FlakFalls = 0, FlakFallsToShips = 0; // falls begun that the battle gave to flak; those a ship's guns were seen to bring down
		int HitsToNobody = 0;              // hits survived that nothing was firing to make: the mark shows, no strike is drawn
		// (Release 2) A raid on troops (AirMarks; only where the sky has marks):
		int MarkHitsTold = 0;              // air:mark-hit events played
		int MarkHitsShown = 0;             // MarkHit effects given (one each)
		int MarkHitsUnseen = 0;            // of those, given with no bomb or rounds of their group drawn arriving on the piece
		int MarkBombsLaid = 0;             // drawn bombs laid on a piece for a counted hit
		int MarkBombsCleared = 0;          // drawn bombs moved clear of every piece (they would have come down within a blast of one)
		double MarkMostMove = 0.0;         // metres, the most a bomb's landing was moved (laid on its piece or cleared)
		int MarkChangesRefused = 0;        // a view's word to change a piece that is out: refused (it never changes again)
		int StrafePasses = 0;              // aircraft that flew a strafing pass
		long StrafeSteps = 0;              // their steps on the pass (lined up, diving, pulling out, climbing away)
		double StrafeMostG = 0.0, StrafeLeastRadius = 1e9, StrafeMostRoll = 0.0; // the flight's limits on the pass (g, metres, degrees a second)
		double StrafeLowest = 1e9;         // metres over the ground, the lowest a strafing aircraft flew
		int StrafeRounds = 0;              // rounds of the passes landed (Hit effects on the ground)
		int StrafeOnPieces = 0;            // of those, on a piece with no hit counted (none, by construction)
		int MarkGunFrames = 0;             // frames the column's light flak fired
		// (release 2, the air formation thread of 11 December 2026: Show::SetBoxClose, SetStragFall, SetEscortOver)
		int BoxMoves = 0;                  // bombers sent up from the rear of a tight box into a gap ahead (SetBoxClose)
		int DeputyMoves = 0;               // the box's lead's place taken by the deputy, a flight leader of the second row
		int LeadToJoiner = 0;              // the box's lead's place given to one still joining it while one of it flew her place
		long CloseHeldSteps = 0;           // Reconcile's steps a gap waited for a straggler near the box, one joining or a run
		int Sagging = 0;                   // bombers flying their place with an engine out, sagging back in it (SetStragFall)
		// (release 2, 24 December 2026: Show::SetShipStruck)
		int ShipBombs = 0;                 // dive bombs aimed at a ship
		int LevelBombs = 0;                // level bombs laid over a fleet
		double LevelMove = 0.0;            // and the farthest one was moved from where it would have come down, metres
		int BlowsCarried = 0;              // hits on ships shown as the bomb that carries them lands
		int BlowsLoose = 0;                // and shown with none left to carry them
		int BlowsHanded = 0;               // and handed to a stick of another box than its own
		double ShipBombMove = 0.0;         // the farthest a dive bomb was moved from where it would have come down, metres
		int WingDrops = 0;                 // engines that died with a wing dropped toward them (SetEngineOut)
		int Staggers = 0;                  // bombers that fell out of a box and lost way at once (SetEngineOut)
		int BurntOff = 0;                  // dead engines that did with smoking, their trail thinned out and stopped (SetEngineSpent)
		int StragsOut = 0;                 // stragglers that went out to their dead engine's side behind a tight box before going down
		long SweepStationSteps = 0;        // a sweeping escort's pilots' steps flown on station over its bombers (SetEscortOver)
		int EscortsMadeOnStation = 0;      // escorts made at their station over their bombers as the battle opened
		std::map<int, int> Gaps;           // each tight box's gaps now, by group: places none holds ahead of the last one held
		// (release 2, pass 2 of 11 December 2026: Show::SetBoxApart)
		long FallAsideSteps = 0;           // a falling bomber's steps eased out of the way of one still flying (FallAside)
		int FallsCapped = 0;               // falls begun still flying whose speed the height lost held down, at least one step
		int FallsSteepened = 0;            // of those, burning ones who steepened to come down in the battle's time
		long FlyAsideSteps = 0;            // a bomber off her place, flying, her way given aside of another's (FlyAside)
		// (release 2, 25 December 2026: Show::SetCrashes)
		int Meetings = 0;                  // ways down laid to run into a bomber the battle says was struck
		int MeetingsMet = 0;               // and seen to: the two airframes touching as she is lost
		int MeetingsByFighters = 0;        // of those met, by a fighter going down
		/** Each of those met: how fast the one came past the other, metres a second; what they had between them to tear with,
		 * megajoules; where they first touched (metres ahead and right of her middle); how far each part of hers was torn as her
		 * loss was shown (starboard wing, port wing, fuselage behind the wing, at it, ahead of it; 1 all the way); what she lost
		 * ("wing", "cut", "body"), and on which side. */
		struct Blow
		{
			int By = 0, Her = 0;
			bool bFighter = false, bPiece = false;
			double Speed = 0.0, Has = 0.0, X = 0.0, Y = 0.0, Torn[5] = {}, Side = 0.0, After = 0.0;
			std::string Lost;
		};
		std::vector<Blow> Blows;
		int StruckUnmet = 0;               // bombers the battle says were struck, lost with nothing seen to touch them
		double MeetApart = 0.0;            // the farthest apart two airframes were as they met, metres (skin to skin)
		double MeetPull = 0.0;             // the hardest a way down was bent to meet one, m/s2
		double MeetLate = 0.0;             // the longest a struck bomber's loss waited to be seen, air seconds
		int Dodges = 0;                    // bombers that broke away from one going down
		int DodgesLate = 0;                // and were struck all the same
		double DodgeMost = 0.0;            // the farthest one moved from her place, metres
		double DodgeBank = 0.0;            // the steepest she banked for it, degrees
		std::vector<std::pair<int, int>> MetBy; // who struck whom, the falling one's key first
	};

	/** The cloud deck as drawn over a board point (Show::DeckAt): its tile's foot and the height where it hides what
	 * falls into it, metres; Hide 0 where no tile of it is drawn. */
	struct DeckSpan
	{
		double Foot = 0.0, Hide = 0.0;
	};

	struct Hulk; // (AirShowCrash.inl: an aircraft as what another tears through)

	class Show
	{
	public:
		explicit Show(uint64_t Seed = 238);

		/** The board's target (board metres), the flak ring, and air seconds to a battle second (SKY.scale). */
		void SetBoard(double InTargetX, double InTargetY, double InFlakR, double InScale);
		void SetLoadout(const std::string& Nation, bool bFighter, const Loadout& Guns);
		/** The ground's height under a board point, metres (the sea 0). Left unset: the sea everywhere. */
		std::function<double(double, double)> Ground;
		/** The top of the cloud deck below the bombers as laid, metres (0: none). */
		double CloudTop = 0.0;
		/** The deck as drawn over a board point: the foot of the tile drawn over it and the height where it hides what
		 * falls into it (its top puff's middle), metres; Hide 0 where no tile of it is drawn (a hole, the ships'
		 * clearing). Something falling into a drawn tile ends 150 m under where it hides (or halfway to its foot, in
		 * a thin tile), so nothing pops from view; through a hole, or under the foot of the tile over it (begun under
		 * the deck, as a torpedo bomber or a low fight, or come down a hole), it goes on down to the sea or the
		 * ground, unless it falls into another tile on the way.
		 * Unset: the deck is everywhere, from 500 m under CloudTop to CloudTop. */
		std::function<DeckSpan(double, double)> DeckAt;
		/** How far from the eye the deck is drawn (metres; 0: everywhere): past it, as in a hole. */
		double DeckReach = 0.0;
		/** The deck's laid base (metres; 0: unknown): no tile's foot is lower (a tile is only ever lifted), so
		 * something under it is under the deck for good. */
		double DeckBase = 0.0;
		/** Where the camera is (board metres): the guns nearest it are the ones fired when there are too many. */
		Vec Eye;
		/** The most guns fired at once (the effects kit's budget: about 17 puffs a machine gun, 3,000 in all). */
		int MostGuns = 150;
		/** The battle's year and month, 1 to 12 (SKY's date): which anti-aircraft guns each ship has (ShipGuns::BatteryOf). */
		int Year = 1942, Month = 6;
		/** The ships' light guns' streams drawn at once (the nearest the eye first), and the heavy guns' rounds shown in
		 * an air second (each a burst of about a dozen of the kit's puffs, hanging 9 s), the nearest ships' first. */
		int MostShipGuns = 64;
		double ShipRoundsMost = 4.0;
		/** A bomber's bay doors open this many air seconds before its group's run is done (BOOK run: 45 s), and its
		 * stick's bombs leave the bay this far apart. */
		double BayLead = 10.0, StickGap = 0.15;
		/** Air seconds the doors take to open and to shut, eased at both ends (the art director, 06:48Z: motors or
		 * hydraulics, never a snap); and how high a bomber lifts as her load goes (metres, over about a second, trimmed
		 * out over the next six; the battle models' bombs_away clip). */
		double BayOpenS = 2.5, BayShutS = 2.5, StickLift = 0.4;
		/**
		 * The bomb run held steady (the coordinator on the Mac film of release 1's bays: the B-17 banked 50 to 60 degrees
		 * as her first bomb left, so most of the stick fell from a plane on her side; the art director's figures, 14:01Z).
		 * A level bomber flies wings level (within RunBankMost degrees) from her doors opening, holds her heading from her
		 * doors full open (the Mac film of release 2: chasing her place in the box, she flicked 2 degrees of bank a moment
		 * before her first bomb) until StickSteady air seconds after her last bomb, and then rolls into her box's rally turn;
		 * her doors start to shut as her last bomb leaves and are shut BayShutS later. A bomber of two engines or more (or 20 m of span) banks no more than RallyBankMost degrees in
		 * her place in a box, rolling no faster than HeavyRollMost degrees a second, and no more than HeavyBankMost out of
		 * it (straggling, covering, going home); falling, she goes as she falls.
		 */
		/** The day's vapour-trail height, metres over the sea (0: none that day); AirFeed::Apply sets it from the place
		 * and month (AirFeed::TrailHeight), never a draw of its own. */
		double TrailM = 0.0;
		/** And how far over it, metres, a trail is whole. */
		double TrailWholeM = 600.0;
		/** Torpedo planes: wave-top over the sea (metres), the height they break away at, and that past a ship's masts. */
		double TorpedoLowM = 18.0, TorpedoAwayM = 30.0, TorpedoHopM = 55.0;
		/** (AIR-SCENE.md item 219, a strike on a harbour) How high what stands in the harbour beside its ships goes at a board
		 * place, metres over the sea, 0 where nothing does: its breakwaters, piers, cranes and sheds. Given one, a torpedo
		 * plane flies on after the battle has called the drop, over the breakwater or the quay, and lets hers go in the
		 * harbour's own water: HarbourInsideM short of the middle of the ships, or later, where the water ahead is open for
		 * HarbourOpenM; her group's hits come as much later. And she clears whatever stands ahead of her. None: the drop at
		 * the battle's call, as over the open sea. */
		std::function<double(double, double)> Works;
		double HarbourInsideM = 850.0, HarbourOpenM = 300.0, HarbourLastM = 250.0, HarbourClearM = 14.0;
		/** The metres from the target at which the battle calls a strike's drop. */
		double CalledAtM = 2200.0;
		/** A fall begun lower than this over the ground or the sea strikes as soon as it can (the loss is the battle's;
		 * only its time down is shorter than the battle's figure for a fall from the band). */
		double LowFallM = 400.0;
		/**
		 * A burning bomber's nose is never put down further than this many degrees to meet the battle's time (with
		 * SetBoxApart, whose speed gathered by the height lost made the shallow ones late: PilotFall), short of the
		 * vertical: as steep as her pilots being hit puts her (60 to 84, FallHow::Pilot).
		 */
		static constexpr double FallSteepest = 80.0;
		double StickSteady = 1.5, RunBankMost = 2.0, RallyBankMost = 20.0, HeavyBankMost = 30.0, HeavyRollMost = 5.0;
		/**
		 * The bomb run, its doors shut once the bay is clear (FLandLive's row flyBombRun; Brian, 27 November 2026, 01:18:42Z
		 * "how about opening bomb bay doors and dropping bombs?", 01:18:50Z "the lead plane should always be the one to
		 * drop first", 01:18:58Z "then they close the bomb bay doors"). On, a level bomber's doors stay open StickSteady
		 * air seconds after her last bomb, while her bombardier sees that all her bombs have gone, and only then start
		 * to shut, as she rolls into her box's rally turn (AIR-SCENE.md item 8 has it so): "the bomb bay is checked to
		 * see that all bombs have gone and then the doors are closed" (b17flyingfortress.de, the bombing mission); after
		 * "Bombs Away" the bombardier "will take down his necessary data and close his doors" (the 303rd Bomb Group's
		 * bombardiers' SOP, 15 October 1944). Off, they start to shut as her last bomb leaves (Tools/air_show/
		 * air_bomb_run_test: 0.03 air s after it over Bremen), as before, to the byte. The rest of what Brian asked was
		 * there before, and stays as it was either way (AIR-SCENE.md item 83): the box's doors open together on the run,
		 * the lead's stick first and each of the others DropOnLeadLeast to DropOnLeadMost after it, each bomb leaving
		 * level and nosing down as it falls. On, too, the one who drops first is the bomber at the head of the box as the
		 * bombs are called (BoxHead): his lead, or when he is down the one in his place; off, the first in her place by
		 * slot (BoxLead), as before, who with box keep on (SetBoxKeep) can still be on her way up to his place while
		 * another is at the head (Bremen and Oahu, both leads shot down before the drop: AIR-SCENE.md item 88).
		 */
		void SetBombRun(bool bOn) { bBombRun = bOn; }
		bool BombRun() const { return bBombRun; }
		/**
		 * Smooth flying (Brian, 24 November, on the film of a raid flown from the campaign: "why is the plane shaking in
		 * the test video?", "i want the flying to be smooth and very realistic"). Measured (Tools/air_show/
		 * air_smooth_probe): every fighter in formation kicked its wings up to 2 degrees in one frame, five times a
		 * second. A live raid's views come every rules step (a tenth of a battle second) with places rounded to 10 cm,
		 * a formation's velocity was read off the one hop between two views, so its direction jumped a third of a degree
		 * at every view; the pilot's turn toward it asks 12 degrees of bank for a degree of heading; and the roll had a
		 * most but no inertia, so a frame's ask was a frame's snap. With this on (the default):
		 * - a formation's velocity is its travel over PathSpan battle seconds each way about now (GroupVelocity), all of
		 *   it in views already in hand, never the hop between two views;
		 * - an aircraft's roll rate eases toward what her pilot asks of her ailerons and eases off again (Craft::RollTime,
		 *   the type's roll time: a fighter's wings take about an eighth of a second to pick the roll up, a heavy
		 *   bomber's nearer a quarter), and her pilot asks by how far her wings are from where he wants
		 *   them: all his aileron only for a large change, a little for a small one. No snap, in any feed.
		 * And the bombers (Brian, 25 November 13:27Z: "the bomber is shaking in the video too like the fighter").
		 * Measured (air_smooth_probe --shake, the Hampshire raid's minute): every loss renumbered every bomber behind it,
		 * so each was given a place 155 to 964 m from her own in one step and flew a weave to it, banked to 20 degrees
		 * (RallyBankMost) and back, about once a bomber's air minute, a rock on the screen at x4 and a shake at x10; and a
		 * single-engined bomber (the Kate, the Val, the Dauntless, the Devastator) flew those weaves as a fighter rolls,
		 * banked to 61 to 75 degrees in her place. With this on:
		 * - each bomber keeps her slot as the box loses others, and only its gaps are closed up: the box's places given
		 *   again so that their moves, each from her own place to her new one, cost the least in all by their squares, a
		 *   move across or up four times one ahead (LeastCost; filled from the tail, one was sent 960 m across the box);
		 *   on a torpedo box's approach, abreast, the line is closed up in the order its aircraft fly across it;
		 * - the place she flies goes on to her slot's when that moves, no faster than SlotAheadMost metres an air second
		 *   ahead or back and SlotCloseMost across or up (TorpedoLineMost across a torpedo box abreast for its run), its
		 *   speed changing by no more than SlotAheadPull and SlotPull a second, and comes to rest on it (PlaceWant), its
		 *   own speed added to hers; one coming back to her place flies it at once;
		 * - every bomber in her place in a box banks no more than RallyBankMost; a twin rolls at HeavyRollMost, and out
		 *   of it (on her run, on her way home, falling out) no faster than SlotRollMost, eased; a
		 *   single-engined one rolls her own way, eased, no faster than SlotRollMost, and no faster than HeavyRollMost
		 *   once her wings are within RallyBankMost and two degrees of level and she rolls no faster than that (she
		 *   rolls out of a dive's pull-out as she rolls, her roll rate never cut in a step);
		 * - a straggler drops back and down from where she fell out of her box, as far as the battle has her behind
		 *   and below it, her place going there no faster than StragAheadMost ahead or back and SlotCloseMost across,
		 *   from her own speed about her box in its turning frame (BoxTurnRate, no faster than BoxTurnMost), and moving
		 *   between views as her box's does; a place under wave-top is held up there, level; she rolls no faster than
		 *   SlotRollMost, eased.
		 * Off: the flying as releases 1.5 and before had it.
		 */
		void SetSmooth(bool bOn) { bSmooth = bOn; }
		bool Smooth() const { return bSmooth; }
		/**
		 * The bombers' part of the above (each keeps her slot as the box loses others, her place eased on to her slot's,
		 * PlaceWant; every bomber in her box banked no more than RallyBankMost and rolled eased; a straggler eased back
		 * from where she fell out), flown only flying smooth and with this on as well. On here; the air battle sets it
		 * from the Battle rules card's "Each bomber keeps her place in her box" (FLandLive's rule "flyBoxKeep", off until
		 * the Mac and the art director pass it). Off: the bombers fly as 30899121 flew them, smooth flying's rolls and
		 * velocities as they were, to the byte.
		 */
		void SetBoxKeep(bool bOn) { bBoxKeep = bOn; }
		bool BoxKeep() const { return bBoxKeep; }
		/**
		 * The tight combat box (Brian, 27 November 2026 01:22:39Z, with a picture of the Bremen B-17 raid: "why are all
		 * the bombers skattered like this? was this normal?"): a day bomber box laid at the real spacing (TightSlotOf)
		 * instead of from the rules' w and d (SlotOf, which stood a box of 24 B-17s 3,550 ft wide, each wingman 195 ft
		 * off his leader's wingtip, where the 8th Air Force flew 50; 1,170 ft across for a box of 27 in 1945). A night
		 * raid (bNight: a bomber stream flew no box) keeps SlotOf's. Every place a bomber is asked to be goes through
		 * SlotPlace, so the box keeping her place (SetBoxKeep), the replacements closing up, the drop on the lead and
		 * the rally all fly it. Off here; the air battle sets it from the Battle rules card's "Bombers fly a tight
		 * combat box" (FLandLive's rule "flyTightBox", off until the Mac and the art director pass it). Off: every box
		 * laid as before, to the byte. Looks only: nothing the rules count reads it.
		 */
		void SetTightBox(bool bOn) { bTightBox = bOn; }
		bool TightBox() const { return bTightBox; }
		/**
		 * The box closes up after a loss (Brian, 11 December 2026: "when bombers get shot down, the formation should
		 * tighten back up to remain that box coverage to protect each other"). In the tight combat box (SetTightBox,
		 * with SetBoxKeep and smooth flying), whose gaps stayed open as a box shot about flew on with its holes:
		 * - "aircraft move up from the rear to fill the vacancies" (the 303rd Bomb Group's formation SOP of 15 October
		 *   1944): BoxCloseWait air seconds after a gap opens, the bomber flying the rearmost place of the box moves up
		 *   into the foremost gap, one at a time, by the way one joining the box comes (TightJoin: back level behind its
		 *   last row, across to the gap's lane there, and up it; each lane is one place's alone, at its own flight's
		 *   height), her place eased as ever (PlaceWant): never through another's place;
		 * - the box's lead lost and his own flight with him, "the Leader of the High Section takes over the Lead of the
		 *   group" (the same SOP): the high flight's leader, else the low flight's, moves into the lead's place, the
		 *   deputy, and never one still joining the box (with the tight box off, the least-cost places of SetBoxKeep give
		 *   the lead's place to one joining only when no other can take it);
		 * - no move up while a straggler of the box is still in it or behind it within its width and above its lowest
		 *   flight (StragNear), or a wingman flies to lead her flight (LaneLeft): one coming up a lane would meet her
		 *   there; nor while the box is on its run or rallying, or the rules have it broken; and a straggler out behind
		 *   the box gives her place up (Craft::bSlotGiven), taken back she takes the first free one. A replacement the
		 *   battle still has for the box (Reconcile) waits only for its own lane (LaneBusy), with the tight box whether
		 *   this is on or off: it takes the first free place whose lane is clear.
		 * Off here; the air battle sets it from the Battle rules card's "The box closes up after a loss" (FLandLive's rule
		 * "flyBoxClose"). Off: the box's gaps as before, to the byte. Looks only: nothing the rules count reads it.
		 */
		void SetBoxClose(bool bOn) { bBoxClose = bOn; }
		bool BoxClose() const { return bBoxClose; }
		double BoxCloseWait = 4.0;
		/**
		 * A bomber with an engine out loses her place (Brian, 11 December 2026: "if an engine goes out, they start
		 * slowing down and losing their spot in the formation, which makes it easier to be picked off"). Who falls out of
		 * a box, how far back and down and when she is lost are the battle's (its stragglers, sim.ts straggle(), and the
		 * oldest seen of them its box's next loss, nextDown); with this on the scene shows it so:
		 * - one the battle keeps in her box with a dead engine (a fire put out, its airscrew feathered: the battle's hit
		 *   survived) labours in her place: she sags SagBackM back along her own lane and SagDownM down, eased, as a
		 *   B-17 held on three engines with the others' power up (Air Force Magazine, October 1963, "The Forts Come
		 *   Home": "For twenty minutes, adding power to the other three engines, Christensen managed to keep 741 within
		 *   the protecting firepower");
		 * - one falling out of a tight box drops back level through it as before (her flight's height is hers alone;
		 *   the next is 75 feet under her, and the manual's 50 feet the least between two level), and once behind its
		 *   last row goes out to her own side of it, past its widest place and StragClearM more, no faster across than
		 *   StragOutMost, before she goes down: out of every lane a bomber joining it or moving up in it comes by;
		 * - the enemy fighters going in on a box pick a bomber with an engine out a little sooner (MarkBomber), as they
		 *   did the cripples (the stragglers were already their first mark).
		 * Off here; the air battle sets it from the card's "A bomber with an engine out loses her place" (FLandLive's rule
		 * "flyStragFall"). Off: as before, to the byte.
		 */
		void SetStragFall(bool bOn) { bStragFall = bOn; }
		bool StragFall() const { return bStragFall; }
		double SagBackM = 25.0, SagDownM = 3.0, StragClearM = 60.0, StragOutMost = 8.0, StragOutPull = 0.25, StragApartSpans = 2.5;
		/**
		 * An engine dies where it can be seen (Brian, 23 December 2026: "i want it to feel like a movie and realistic
		 * with engines being show out an bombers being slowed"). Measured at his own pace on 21 recordings before this,
		 * every bomber type alike: the smoke began at once, but one falling out of her box was 14 to 20 real seconds
		 * losing a single length on it, one her box kept was 10 seconds sagging three metres, no wing moved, and the
		 * airscrew stood still from one frame to the next. Who loses an engine, when, and how far behind her box the
		 * battle has her are the battle's, as before; with this on the scene marks the moment:
		 * - her wing drops toward the engine that died, EngineDropDeg for the outer engine of four (less for an inner
		 *   one, more for one of two; none for one on her centre line), over EngineDropIn air seconds, and her pilot
		 *   brings it back over EngineDropOut and holds the dead side EngineHoldDeg high, as an aircraft is flown on
		 *   the engines it has left. Drawn, and where her guns, her smoke and the rounds that strike her are laid
		 *   (BankOf); the way she flies does not turn with it, so no place in a box moves for it. On her bomb run her
		 *   wings are the bombsight's: brought level from EngineLevelS before her doors open and held so until they
		 *   shut, whatever engine is dead or dies there, and the bank she may fly brought down to her run's over the
		 *   same seconds (Fly); with her own bank it is never past HeavyBankMost;
		 * - one falling out of her box loses way at once: StaggerLongs of her own length back over StaggerIn air
		 *   seconds, her place going there no harder than StaggerPull, besides what the battle has her behind it,
		 *   and her heading taken from her box's own way on, not from her place's as it runs back from her;
		 * - one her box keeps (SetStragFall's sag) comes to her place no harder than SagPull, where SlotAheadPull was
		 *   18 air seconds over it;
		 * - and for StaggerFor air seconds from the engine's death her speed comes to what her place asks in StaggerLag
		 *   (Cmd::Lag), not the four seconds a pilot's hand on four throttles takes: the thrust is gone, not eased off;
		 * - each dead engine's feathered airscrew runs down to its stop over ScrewRunDown air seconds, its blades seen
		 *   turning from ScrewSeenUnder of its speed, at ScrewSeenTurns turns an air second and slowing
		 *   (PlaneOut::DeadTurned, ScrewTurned).
		 * Off here; the air battle sets it from the card's "An engine dies where you can see it" (FLandLive's rule
		 * "flyEngineOut"). Off: as before, to the byte.
		 */
		void SetEngineOut(bool bOn) { bEngineOut = bOn; }
		bool EngineOut() const { return bEngineOut; }
		/**
		 * A dead engine burns off its oil and is done (AIR-SCENE.md item 175; Brian, 25 December 2026: "once an engine is
		 * out an done shouldnt it eventually stop smoking?", "the propeller will stop"). Until then its thin dark streak
		 * never cleared, and one that windmilled poured heavy smoke all the way home with its airscrew turning. With this
		 * on, on an aircraft of two engines or more, by the air clock (his x1 is half an air second a real second):
		 * - its oil smoke is heavy for SpentOil (SpentWind where it windmills: the airscrew drives its pump on), or its
		 *   coolant blows off for SpentCoolant; then the trail is the kit's "spent", which thins to nothing over SpentThin,
		 *   and it is stopped. A fire put out goes over to "spent" from the extinguisher's puff;
		 * - an airscrew that windmills seizes SeizeAfter after its engine died, dry of oil, and runs down to its stop over
		 *   SeizeRunDown (PlaneOut::bSeized; only with SetEngineOut, which tells of airscrews running down);
		 * - a fire nobody puts out burns on, and a single engine that is only hit, and still turns, smokes on as before;
		 * - an engine that died stays dead: a bomber that got back into her box on three engines and was knocked out of it
		 *   again by a second hit had the first one running once more (Craft::DeadBefore).
		 * One whose smoke has stopped still counts as trailing where a hit looks for somebody to light (Smoked), so every
		 * hit is shown on the same aircraft as before. Looks only. Off here; the air battle has it on
		 * (-TheaterAirSmokeForever: off). Off: as before, to the byte.
		 */
		void SetEngineSpent(bool bOn) { bEngineSpent = bOn; }
		bool EngineSpent() const { return bEngineSpent; }
		double SpentOil = 9.0, SpentWind = 15.0, SpentCoolant = 14.0, SpentThin = 14.0, SeizeAfter = 24.0, SeizeRunDown = 2.2;
		/**
		 * Crews who bail out (AIR-SCENE.md item 176; Brian, 25 December 2026: "remember parachutes and realistic graphics if
		 * they can bail out"). The battle says how many get out of an aircraft and when each canopy opens (Event::Chutes,
		 * ChuteAt), and that is kept to the frame. Before, a canopy was put into the air under her at that moment, dropped
		 * 1.6 s unopened, and was gone as it touched the ground. With this on each is a man (AirBail.h): he leaves by his own
		 * hatch or over the side, OpenS and a free fall of 0.4 to 2.4 s before that moment, at her speed; his canopy is full
		 * on it; he drifts with the smoke's wind and swings; and he is seen for AirBail::DownS once he is down. The sound is
		 * where he is as his canopy fills. A man who could not be under an open canopy 30 m up is let out sooner, or, from
		 * lower than 100 m, not shown (nobody is ever shown to come to harm). The dice the show throws are thrown as before,
		 * so all else goes as it did. Off here; the air battle has it on (-TheaterAirOldChutes: off). Off: as before, to the
		 * byte.
		 */
		void SetBail(bool bOn, const Vec& Wind = Vec(3.0, -2.0, 0.0)) { bBail = bOn; BailWind = Wind; }
		bool Bail() const { return bBail; }
		const Vec& BailsIn() const { return BailWind; }
		/**
		 * A ship is struck when the bombs come down (AIR-SCENE.md item 148, 24 December 2026). The battle counts a dive
		 * strike's hits in the moment its bombers are over the ships, and the show held each a fixed 30 air s; but a dive
		 * from 4,400 m takes 35 to 50 air s to its bomb, one from 7,100 m up to 80. So at Midway the Haruna blew up 13
		 * real seconds before the first bomb was let go, over an American fleet of 1944 a minute and a half, and the bombs
		 * then came down round ships nothing had been wrong with. With this on, which ships are hit, how often and how they
		 * end stay the battle's, and:
		 * - the divers are sent at the ships the battle has hit first (DiveMarks), two at each at least where there are
		 *   enough, the rest at the nearest; one whose ship lies too far for a dive flies on level until she is under her
		 *   (never more than DiveRunInMost);
		 * - each aims off for the way her bomb falls behind her line of sight (DiveAim), and her bomb comes down where the
		 *   battle has it (LayOnShip): on the ship if it carries a hit, else in the sea beside her, clear of every hull. The
		 *   first at a ship misses where others are still to come;
		 * - the hit, and the end that goes with it, is shown as its bomb lands (ShowBlow). One that no drawn bomb is left to
		 *   carry (its diver shot down, or more hits than divers) comes ShipLooseGap after the last, once the strike's first
		 *   bomb is down; none waits past DiveWaitMost.
		 * Level bombers the same way (26 December 2026: a ship blew up 12 to 19 air seconds before a box's first bomb was
		 * down, 3 to 5 km from the nearest): a box's sticks are laid as they fall, in the pattern they have, across the ship
		 * it is after (LayOnFleet): the largest it hits within LevelReach of where they would come down, else its quarry, else
		 * the nearest; where it hits others too, a bomber or two lay theirs on each. The bomb nearest her carries the hit, the
		 * rest fall in the sea clear of every hull, and the hit shows as it lands. One on a ship out of reach comes as a dive
		 * strike's that no bomb is left to carry.
		 * Torpedoes keep their fixed wait: it agrees with what is drawn. Off here; the air battle sets it
		 * from the card's "Ships are struck as the bombs land" (FLandLive's rule "flyShipStruck"). Off: as before, to the
		 * byte.
		 */
		void SetShipStruck(bool bOn) { bShipStruck = bOn; }
		bool ShipStruck() const { return bShipStruck; }
		/** How far the picture has come with what the raid's bombs do, for the words on the screen (AirDesk::Desk::Landed):
		 * the battle counts it all as the bombs are let go, 13 to 60 air seconds before one lands. Bombs: of those let go
		 * so far and those about to be, the share that is down (1 where there are none); the ships whose hit, and whose
		 * end, has been shown. */
		struct Fallen
		{
			double Bombs = 1.0;
			bool bComing = false; // a bomb or a torpedo on its way, a plane going in with hers, or a hit still to be seen (StrikeOn)
			std::set<int> Hit, Sunk;
		};
		Fallen Landed() const;
		double DiveRunInMost = 45.0, DiveReachDeg = 62.0, DiveWaitMost = 150.0, ShipLooseGap = 2.0, DiveMissLeast = 14.0, DiveMissMore = 40.0;
		/** (SetShipStruck) How far a box of level bombers has its sticks moved to fall across a ship, metres at the most (some
		 * 25 m a second across a fall of half a minute), and one bomber hers for another ship; and how near her side a bomb
		 * falls to be the one that strikes her. */
		double LevelReach = 900.0, LevelStickReach = 1500.0, LevelCarryM = 30.0;
		/** (SetShipStruck) A hit no stick of its own box can reach goes to the stick of another that falls nearest that ship,
		 * moved over to her at no more than this many metres a second in the fall it has left (at least HandLeastS). */
		double HandMps = 25.0, HandLeastS = 3.0;
		/** (SetShipStruck) A railway cut or a factory wrecked waits for half the raid's bombs, between these, air seconds. */
		double FallWaitLeast = 5.0, FallWaitMost = 90.0;
		/** (For the film of these attacks, Battle/AirShipFilm, AIR-SCENE.md item 149; reading them changes nothing.) The ships
		 * as the last view that named them has them. */
		const std::vector<Ship>& Ships() const { return ShipsNow; }
		/** The hits and the ends of a strike's ships still to be shown, one for each hit (or an end alone), those of the views
		 * ahead with them: whose they are, when a torpedo's is shown (air time; a dive bomber's as her bomb lands: 0), and
		 * how many of a dive strike's bombers have still to let go at that ship. A level strike's are left out. */
		struct ShipBlow
		{
			int Group = 0, Ship = 0, Divers = 0;
			bool bTorpedo = false, bEnds = false, bBig = false;
			double At = 0.0;
		};
		std::vector<ShipBlow> BlowsToCome() const;
		/** Every bomb and torpedo in the air (or the water) that will strike a ship: whose (Plane: the bomber that let it go, -1
		 * for a torpedo), which ship, in how many air seconds, and what the battle has it do to her (the hit it carries, and
		 * the end that goes with it). */
		struct StrikeDue
		{
			int Group = 0, Ship = 0, Plane = -1;
			bool bTorpedo = false, bEnds = false, bBig = false;
			double In = 0.0;
		};
		std::vector<StrikeDue> StrikesDue() const;
		/** Air seconds a torpedo group flies on from the battle's call to its drop: 0 but over a harbour's works (Works). */
		double RunOnOf(int GroupId) const;
		/** Air seconds from a torpedo group's drop to its hits being shown. */
		static constexpr double TorpedoWait = 14.0;
		/** (SetShipStruck) A torpedo strike's ships are struck one after another, the ends first and the larger first of two:
		 * air seconds from one to the next (so long that the film can go from each to the next, AirShipFilm::HeldEndS), for all of
		 * them at the most, and between two torpedoes in one ship. */
		static constexpr double TorpedoEach = 3.0, TorpedoAll = 12.0, TorpedoAgain = 0.5;
		/** The dive bombers on their way down with their bombs still in them (SetShipStruck): the ship each is after, whether
		 * hers is a bomb that strikes, and where it is to come down. */
		struct Diver
		{
			int Plane = 0, Group = 0, Ship = 0;
			bool bStrikes = false;
			Vec Down;
		};
		std::vector<Diver> DiversDown() const;
		double EngineDropDeg = 8.0, EngineHoldDeg = 2.0, EngineDropIn = 1.4, EngineDropOut = 3.2, EngineLevelS = 3.0;
		double StaggerLongs = 1.0, StaggerIn = 3.5, StaggerPull = 10.0, StaggerFor = 8.0, StaggerLag = 0.8, SagPull = 6.0;
		double ScrewRunDown = 3.0, ScrewSeenTurns = 4.0, ScrewSeenUnder = 0.35;
		/** (SetEngineOut) A feathered airscrew Since air seconds after it began to stop: under 0 while its blades still
		 * turn too fast to be seen, then the degrees they have turned since they showed (PlaneOut::DeadTurned). */
		static double ScrewTurned(double Since, double RunDown, double SeenTurns, double SeenUnder);
		/**
		 * Escorts fly over their bombers (Brian, 11 December 2026: "the fighters that were covering the bombers were way
		 * out ahead, which seems not realistic. The fighters should be flying above the bombers to protect them in a
		 * realistic manner, not way out in advance"). The battle's escort roles are its own (doctrine.ts escortRoles):
		 * close and top cover are flown at their stations over the box (EscortStation); a free sweep, which the battle
		 * places 7 km ahead of its box from the first second (book.ts SKY.escort.ahead), flew there in the scene too.
		 * With this on:
		 * - every escort of a box is made at its station as the battle opens, not at the battle's place for its group
		 *   (close escort's 1,500 m out level beside the box, climbing to its station);
		 * - a sweeping escort flies over its box and a little ahead, SweepOverM over it and SweepAheadM ahead (Brian's
		 *   "above the bombers ..., not way out in advance"; the 8th's fighters of 1943 and early 1944 flew "directly over
		 *   the top" and beside their boxes, Caidin's Black Thursday has it, and only a squadron "well out in front"), its
		 *   fours spread across it and weaving (SweepOutM, SweepSwingM, SweepLegS), while the enemy's nearest fighters are more than
		 *   SweepOutFrom metres from the box; as they come within it, it goes out to the battle's place for it, all the
		 *   way there with them SweepOutTo off: ahead to meet them, as the sweeps of 1944 did ("they would fly ahead, look
		 *   for German fighters, and attack them where they found them": Doolittle, as Air & Space Forces Magazine,
		 *   March 2018, "Targeting the Luftwaffe", has it). In a fight, as before.
		 * Off here; the air battle sets it from the card's "Escorts fly over their bombers" (FLandLive's rule
		 * "flyEscortOver"). Off: as before, to the byte. Looks only: the battle's roles and its counts are untouched.
		 */
		void SetEscortOver(bool bOn) { bEscortOver = bOn; }
		bool EscortOver() const { return bEscortOver; }
		double SweepAheadM = 1000.0, SweepOverM = 1500.0, SweepOutM = 1200.0, SweepSwingM = 700.0, SweepLegS = 40.0, SweepOutFrom = 30000.0, SweepOutTo = 12000.0;
		/** (the tight combat box, LaneBusy) How near her lane's height (a little under half a stack: the next flight is
		 * half a stack off) and how near level one out of her place holds back the next made for it. */
		double LaneBusyM = TightStepM * 0.45, LaneBusyNear = 400.0;
		/** (the tight combat box) One joining it closes on her place at most JoinCloseMost m/s over its way, and no faster
		 * than she could ease off from at JoinEase m/s a second by the time she is in it. */
		double JoinCloseMost = 8.0, JoinEase = 0.5;
		/** The raid is flown by night (the place's night; AirFeed::Apply sets it): the bombers fly no tight box. */
		bool bNight = false;
		/**
		 * A night raid the player flies himself (release 2, the row flyNight; a group the night has told of, Group::Dark):
		 * its bombers fly as a stream (StreamSlotOf), corkscrew when it is ordered (Corkscrew), and each lets her bombs go
		 * for herself, on the flares (NightDrop). The rules have the odds of all three; this is how they look.
		 *
		 * The corkscrew: a swing of ScrewWide metres to each side and ScrewHigh up and down, once round in ScrewRound air
		 * seconds, brought in and taken out over ScrewEase; banked ScrewBankMost degrees at the most, rolled ScrewRollMost a
		 * second. Each aircraft at a moment of her own, a little after the one beside her.
		 */
		double ScrewWide = 125.0, ScrewHigh = 55.0, ScrewRound = 26.0, ScrewEase = 5.0, ScrewBankMost = 48.0, ScrewRollMost = 24.0;
		/** Going round again: the rules' circle (src/battle/air/night.ts, NIGHT.round.r), metres, each crew her own. */
		double CircleM = 1200.0;
		/** Two of the stream that would pass within StreamClearM metres of each other in the next StreamClearT air seconds:
		 * the higher goes over, the lower under, by up to StreamClearGam (radians of climb). */
		double StreamClearM = 90.0, StreamClearT = 6.0, StreamClearGam = 0.13;
		/** The bombs: round the flares, scattered FlareScatterM (one sigma, metres) by each crew's own throw. Along her way
		 * she waits for her moment, at most StreamDropMost air seconds after her group's; across it a bomb is given at most
		 * FlareDriftMost metres a second, as a wind would. */
		double FlareScatterM = 380.0, StreamDropMost = 35.0, FlareDriftMost = 14.0;
		/** The target flares that have fallen (air:flares): where, and which. */
		struct Marker
		{
			double X = 0.0, Y = 0.0, Off = 0.0, At = 0.0; // At: air seconds
			bool bGreen = false;
			std::string How; // good, fair or poor
		};
		const std::vector<Marker>& Markers() const { return FlaresDown; }
		/** The flares a group bombs on now, as the rules have it (night.ts best): the red, or for one that has been round the
		 * nearer of the two. Null before any has fallen. */
		const Marker* MarkerOf(const Group& G) const;
		/**
		 * Hit and run (Brian, 11 December 2026: "the fighters fly around aimlessly and don't have direct aggressive
		 * strafing runs at the bombers, and then peel off. They seem to just go around in circles"). A fighter's passes
		 * at a bomber box in the air are flown as the record has them (AirShowHitRun.inl, FlyHitRun): from a perch out
		 * of its gunners' reach, by the pass the battle names (head-on from 2.6 km ahead on its flank, turning in; high
		 * astern from 1.1 km behind and 550 m over; the front quarter, the beam, below), in at full throttle, a short
		 * burst opened and held by how fast he closes, a break at the last moment under the box or over it, away
		 * until he is clear of its gunners, then back round its flank outside their reach to his perch, never circling
		 * on it, for the next pass; his wingman's guns with his, each on his own bomber; nobody flown through another
		 * aircraft. Off here, so every test and probe plays as before unless it asks; the air battle sets it from
		 * FLandLive's rule "flyHitRun" (on in release 2). Off: the passes as before, to the byte.
		 */
		void SetHitRun(bool bOn) { bHitRun = bOn; }
		bool HitRun() const { return bHitRun; }
		/** (SetHitRun) Whether a fighter's passes at this group are hit and run: a box of level bombers in the air. Torpedo
		 * and dive bombers flew no box (each went down to the sea or into her dive on her own), and the Zeros at Midway
		 * caught them low in long chases from astern, so they keep the passes they had; fighters and unknown groups too. */
		bool HitRunAt(int GroupId) const
		{
			if (!bHitRun) return false;
			const auto It = Now.find(GroupId);
			return It != Now.end() && !It->second.bFighter && It->second.Strike != "torpedo" && It->second.Strike != "dive";
		}
		/**
		 * Going home (Brian, 11 December 2026: "When a fighter is out of ammo, or fuel they should leave the battle and
		 * go home"). A pair whose guns are empty forms up, the wingman on his leader, and flies home out of the fight in
		 * a straight line, climbing or letting down gently, until it is out of sight (AirShowHitRun.inl, FlyHomeward);
		 * every pilot's guns run dry by his own share of the group's ammunition, from a third of it left to the
		 * last of it, so a group spent by the battle thins out pair by pair rather than all at once. Each such pair is
		 * gone from the fight for good: no model is made to take its place (while half the group's models are still
		 * shown, Reconcile). Off here; the air battle sets it from FLandLive's rule "flyGoHome" (on in release 2). Off:
		 * as before (the dry stand off the fight, round and round), to the byte.
		 */
		void SetGoHome(bool bOn) { bGoHome = bOn; }
		bool GoHome() const { return bGoHome; }
		/**
		 * Fighters press their attacks (release 2 pass 4, 22 December 2026; AIR-SCENE.md item 113). The battle turns a raid
		 * for home on the spot, the moment it has bombed; the bombers drawn fly on, turn as a box can on their lead (Rally),
		 * and are up to 13 km from the battle's own place for them for five minutes. Their escort out of a fight flew by
		 * them as drawn (RallyFrame); every fighter in a fight flew his passes, his perch, his guard and his duels about
		 * the battle's empty place, and the bombers' losses came due with nobody near them. On, a fighter in a fight flies
		 * about the box as it is drawn (LayFlown, AsFlown), and the next of a group coming into such a fight comes in behind
		 * it. Who is lost and when stay the battle's. Off here (every test and probe as it was, to the byte); the air battle
		 * sets it from the Battle rules card's row "flyPressOn".
		 */
		void SetPressOn(bool bOn) { bPressOn = bOn; Flown.clear(); }
		bool PressesOn() const { return bPressOn; }
		/**
		 * Fighters fire on every pass (release 2, 26 December 2026; AIR-SCENE.md item 220). They flew their passes to a hundred
		 * metres of a bomber, their sights on her, and turned away without a round: over London in half of them. Three causes.
		 * The one marked to go down, so that no gun fires by it as it does, kept the mark for the rest of the battle where
		 * another went down for it or no model stood for the one lost: nobody fired by it again, nor did its own gunners. The
		 * battle deals a raid's losses and, those dealt, holds its squadrons in the fight without dealing more: their pilots
		 * had no leave to fire. And one called to another box in the middle of a pass turned away from it, and one who began
		 * his from two kilometres off ran out of time half a kilometre short. On, the mark comes off; a fighter with rounds
		 * left fires on every pass at a box of level bombers his group is in a fight with, his rounds going by her where the
		 * battle deals nothing; and he goes in until he has fired. Who is hit and who is lost, and when, stay the battle's. Off
		 * here (every test and probe as it was, to the byte); the air battle sets it from the Battle rules card's row
		 * "flyPassFire".
		 */
		void SetPassFire(bool bOn) { bPassFire = bOn; }
		bool PassFire() const { return bPassFire; }
		/** (SetPressOn) An escort's fight is about its bombers while they are no farther than this from the middle of the
		 * two groups fighting; farther off, as a sweep's is, about that middle. */
		double EscortFightM = 3000.0;
		/** (SetPressOn) Bombers this much lower than the highest a fighter group is after are another fight: its leaders
		 * part, some down after the low ones, the rest up with the high (PartLevels), and none goes to and fro. */
		double PartM = 2500.0;
		/** (SetPressOn) The bank a fighter comes round at, back to dive or torpedo bombers behind him, degrees. */
		double HardRoundBank = 71.0;
		/**
		 * Varied shoot-downs (the Battle rules card's "Varied shoot-downs", FLandLive's rule "flyFallLooks"; Brian, 11
		 * December 2026: "I don't want every air battle to be the same"). On, each Fall effect carries what the effects
		 * kit needs to draw the way down the battle ruled rather than one of three: Nth its look (0 to 3, the battle's
		 * own) and Part where it was hit ("bay": blown up with its bombs aboard). No dice are thrown for it and nothing
		 * flies differently. Off (here, until the scene sets it): the Fall effect as before, to the byte.
		 */
		void SetFallLooks(bool bOn) { bFallLooks = bOn; }
		bool FallLooks() const { return bFallLooks; }
		/**
		 * Flak that hits (the Battle rules card's "Flak that hits", FLandLive's rule "flyFlakHits"; Brian,
		 * 11 December 2026: "i never saw flak shoot down a plane or do any damage"). On, a loss the battle gives to flak
		 * is seen to be flak's: the battery's salvo bursts about it, the shell that hits bursts off the part the battle
		 * names (the engine that then burns, the wing that comes off, the tail; under the bay of one blown apart) and its
		 * splinters strike the skin there; and its dispatch begins "Flak:". All on its own dice (FlakDice), so nothing
		 * else in the show moves. Off (here, until the scene sets it): one heavy burst at the airframe's middle, as before.
		 */
		void SetFlakHits(bool bOn) { bFlakHits = bOn; }
		bool FlakHitsOn() const { return bFlakHits; }
		/**
		 * (11 December 2026, Brian's item 14: "The planes were skipping around as well too"; the camera helper) A fighter
		 * on his firing run whose target has gone (shot down by another, or out of the box) with none other before his
		 * nose breaks off; as it was, that step set the break and flew nothing, so he stood still in the air for one frame
		 * and went on from there (the smooth probe: 4 to 6 times a set piece, Bremen's Fw 190s, Midway's Zeros, Pearl
		 * Harbor's Warhawks, every one of them that path), a hitch seen most in the chase view riding him. On, he flies
		 * that step on as he was flying (his last command) and breaks from the next. Off here (every test and probe as it
		 * was, to the byte); the air battle sets it from the Battle rules card's "No fighter stops in the air" (FLandLive's
		 * rule "flyNoStall").
		 */
		void SetNoStall(bool bOn) { bNoStall = bOn; }
		bool NoStall() const { return bNoStall; }
		/**
		 * Bombers never drawn through one another (Brian's Mac pictures of 11 December 2026, pass 2: on Bremen's bomb run
		 * "two B-17s drawn inside each other", the lead and a second one wings and tails through each other).
		 * Tools/air_show/air_box_apart_test plays a battle as the game does, every row as shipped, and measures each two
		 * bombers' airframes skin to skin (the far meshes, each at her attitude). Over Bremen's 30 show seeds at a Mac's
		 * frames, 20 had a falling bomber come within 25 feet of one still flying, most of them through it, and 2 had two
		 * stragglers within 25 feet for 10 seconds and more. The causes, and with this on:
		 * - A bomber the battle loses that goes down still flying after a fashion (burning, gliding on dead engines, her
		 *   pilots hit, a flamer, a heavy's tail gone) was given the speed her way down asked of her height left
		 *   (PilotFall: the drop over the sine of her nose); while her nose was still coming down from level that was her
		 *   top speed and more, and she ran up from the box's 85 m/s to 120 to 141 in two or three seconds at the box's
		 *   own height, through the bombers ahead of her (seed 1: through the lead on the bomb run). Now she is never
		 *   faster than her speed as she fell out with what the height she has lost since gives (v squared = v0 squared
		 *   + 2 g h): a bomber going down has no power to spare.
		 * - Falling from a tight box, 23 m over the next flight and a span across, she still met those under her as her
		 *   nose went down and her fall turned (FallAside): she is eased out of the way of each bomber of the battle she
		 *   would come within ApartM (40 ft) of in ApartLookS, her sink growing and her turn going on as they do now,
		 *   the ellipsoid round the two airframes her span, length and height at her attitude; the most pressing first,
		 *   no faster than ApartMost in all. Never another's way down: a collision is the battle's ("collide", "struck").
		 * - Two stragglers dropping back to where the battle has each behind and below her box came to one place there,
		 *   or crossed in height through each other on the way (StragAside, StragGiveWay): her place and the place she
		 *   is eased to are kept StragApartM (60 ft) clear of every bomber of her side in her place and of every
		 *   straggler who fell out before her, given way before she comes to it, never up (a straggler on her dead
		 *   engines could not climb to it), no faster than StragAsideMost; letting her bombs go, her heading so.
		 * - A torpedo box going abreast for its run kept the places its box had before it let down, and over Oahu its
		 *   Kates crossed the line to theirs through the others' places: its places are given across the line in the
		 *   order its aircraft fly, as a gap in it had them already.
		 * - Over Oahu and Midway (every one of their first ten show seeds), torpedo aircraft turning for home after
		 *   their drops each turned for a place now behind her by the nearer way round, so two side by side in the
		 *   line could turn into each other; and dive bombers joining their box, or moving up in it, went for places
		 *   that were changing as they came, through the others: once all of a torpedo box is off its run its places
		 *   are given again across it in the order its aircraft now fly (the box's Band::bHomeLaid), and the whole
		 *   box goes round for home the one way most of its places ask (Band::HomeWay); and a bomber flying off her
		 *   place (joining, moving up, a place still moving, a straggler, on her dive or torpedo run or away from it,
		 *   going home) has her way given aside of every other bomber she would come within AsideApartM (50 ft) of
		 *   in AsideLookS (8 s), each flying on her turn as she is turning now, no faster than AsideMost (8 m/s) in
		 *   all, never down within AsideFloorM of the ground nor a straggler up, and never a bomber the battle holds
		 *   to the rounds it counted, one shot at, one told to fall, one on her bomb run or one in her place in the
		 *   box (FlyAside).
		 * 25 feet skin to skin is the probe's gate: half the 50 feet of wingtip and tail clearance the B-17 pilot was
		 * taught to keep wherever he had less than 50 feet over or under (Pilot Training Manual for the Flying Fortress,
		 * HQ AAF 1943), with the flights 75 feet over and under (303rd BG SOP, 15 October 1944), as the tight box lays
		 * them: the box itself stays as tight as it was. Looks only: when and where each strikes stay the battle's (the
		 * cap binds only on a fall's first few hundred metres). Off here (every test and probe as it was, to the byte);
		 * the air battle sets it from the Battle rules card's "Bombers never drawn through one another" (FLandLive's rule
		 * "flyBoxApart").
		 */
		void SetBoxApart(bool bOn) { bBoxApart = bOn; }
		bool BoxApart() const { return bBoxApart; }
		/**
		 * "Falling planes can hit others" (release 2; the Battle rules card's row "flyCrashes"; Brian, 25 December 2026: "if a
		 * plane is spiring out of of formation and going down it can hit and take down another plane", "have the other
		 * planes aware and try to avoid if possible", "but have the physics be real that they can hit each other", "enemy
		 * planes going down can take out bombers to if they cant control it"). Whether one is struck is the rules' to say
		 * (src/battle/air/crash.ts: the way down flown through the box); the show makes it seen (AirShowCrash.inl):
		 * - the way down is bent, no harder than MeetPullMost, to meet the bomber of that box it comes nearest to, and she is
		 *   lost as the two airframes touch and where they touch: a wing torn off, the tail gone, cut in two; a fighter
		 *   breaks up on her, a bomber goes on down with more of it gone, and each gives the other some of its way;
		 * - a bomber one is falling at sees it, after the time a pilot takes, banks and pulls or pushes out of its way, no
		 *   harder than a bomber can (DodgePull, DodgeRoll), clear of her neighbors, and slides back into her place; the
		 *   one who is struck tries too, too late;
		 * - so a way down is eased aside of the rest (SetBoxApart) by less, and a fighter's too.
		 * Off, not a throw of the show's dice or a metre of anyone's way is changed.
		 */
		void SetCrashes(bool bOn) { bCrashes = bOn; }
		bool Crashes() const { return bCrashes; }
		/** (For the film of one, Battle/AirCrashFilm, AIR-SCENE.md item 202; reading them changes nothing.) The meetings laid
		 * and not yet seen to: who comes down on whom, and when they are to meet (air time, a little either way). */
		struct Collision
		{
			int Faller = 0, Victim = 0;
			double At = 0.0, In = 0.0; // (In: how long before that it was laid)
		};
		std::vector<Collision> CrashesToCome() const;
		/** (For the films of the air battle, AIR-SCENE.md items 185 and 201; reading them changes nothing.) The bombers going
		 * down whose crews have yet to leave them: whose, how many men get out, and air seconds until the first of them goes. */
		struct Leaving
		{
			int Plane = 0, Men = 0;
			double In = 0.0;
		};
		std::vector<Leaving> CrewsToLeave() const;
		/**
		 * "Ships throw up a wall of anti-aircraft fire" (release 2, pass 3 of 15 December 2026; Brian: "when the torpedo or
		 * dive bombers are going after a ship have tons of anti aircraft gun flak like real like"). On, while a dive bomber or
		 * a torpedo plane is on its run at a ship (Role::Dive, its Target a ship), the ships' guns show what their bearing
		 * batteries really fire (ShipGuns::Gunnery::bWall: bounded by its WallRoundsMost rounds a second, WallBurstsMost
		 * bursts hanging, WallStreamsMost streams, the most attacked and nearest ships first, the rest thinned evenly); a
		 * burst farther than ShipFlakFarM from the eye is laid as the kit's cheaper far burst ("heavy_far", the same burst in
		 * fewer lobes; the kit bursts it as "heavy" without the row's overlay); the splash wall ahead of a torpedo plane rises
		 * as a 5-inch shell's column (Splash "wall"), spent rounds pock the sea about the ships (Splash "pock", Size 1), and a
		 * hit the battle gives the ships' guns has the nearest ship's streams laid on the plane as it is struck
		 * (Gunnery::Hurt). Looks only: the ships' gunnery has its own dice, so who falls, when and where, and every other
		 * effect stay the battle's and the show's as they were. Off here (every test and probe as it was, to the byte); the air
		 * battle sets it from the Battle rules card's row "flyShipFlak".
		 */
		void SetShipFlak(bool bOn) { bShipFlak = bOn; }
		bool ShipFlak() const { return bShipFlak; }
		/**
		 * The guns round a target on land (24 December 2026, AIR-SCENE.md item 169; AirFlakField.h). Once the battle has told
		 * heavy flak on a box of level bombers, and there are no ships below, the batteries fire on it until it is out of
		 * the ring: salvos of four about the box and a barrage in the air ahead of it, up to some six bursts an air second,
		 * no more than FlakFieldMost hanging, each clear of every aircraft and of the eye, told as the ships' bursts are by
		 * how far they are from the eye. So it needs SetShipFlak, whose far bursts are cheap ones. Looks only, on dice of
		 * its own: every loss, hit and flight stays as it was. Off here; the air battle sets it for a raid by day.
		 */
		void SetFlakField(bool bOn) { bFlakField = bOn; }
		bool FlakFieldOn() const { return bFlakField; }
		/** The bursts of it that hang at once at most, and how long the kit hangs one (air seconds). */
		static constexpr int FlakFieldMost = 320;
		static constexpr double FlakFieldHangS = 50.0;
		static constexpr double FieldEyeM = 45.0; // (none bursts nearer the eye: its smoke would fill the picture)
		static constexpr double FieldFullM = 1200.0; // (a burst laid nearer the eye than this is a whole one, farther off one of fewer pieces)
		/** For the tests and the log: the bursts it has laid, and the most that hung at once. */
		int FlakFieldLaid() const { return FieldLaid; }
		int FlakFieldHung() const { return FieldHung; }
		/**
		 * (development only: the air battle's -TheaterAirShipFlakMost=rounds,bursts,streams,splashes) The wall's bounds, for
		 * judging on the Mac how much fire the frame carries: the heavy rounds shown a second, the bursts hanging at once,
		 * the light streams, the splashes of the splash wall standing. One not above nought keeps the shipped bound; each
		 * is held under a ceiling (60 a second, 1200 hanging, 256 streams, 160 splashes). Looks only, as the row is.
		 */
		void SetShipWallMost(double RoundsASecond, int BurstsHanging, int StreamsAtOnce, int SplashesStanding)
		{
			if (RoundsASecond > 0.0) Gunners.WallRoundsMost = std::min(RoundsASecond, 60.0);
			if (BurstsHanging > 0) Gunners.WallBurstsMost = std::min(BurstsHanging, 1200);
			if (StreamsAtOnce > 0) Gunners.WallStreamsMost = std::min(StreamsAtOnce, 256);
			if (SplashesStanding > 0) Gunners.WallSplashMost = std::min(SplashesStanding, 160);
		}
		double ShipWallRoundsMost() const { return Gunners.WallRoundsMost; }
		int ShipWallBurstsMost() const { return Gunners.WallBurstsMost; }
		int ShipWallStreamsMost() const { return Gunners.WallStreamsMost; }
		int ShipWallSplashMost() const { return Gunners.WallSplashMost; }
		double ShipWallPockMost() const { return Gunners.WallPockMost; }
		double ShipFlakFarM = 2500.0;
		double ShipFlakSpeckM = 5000.0; // (and past this as the kit's "ship_speck": one round puff, a speck against the sky; within ShipFlakFarM "ship_heavy". 22 December 2026: each of the three is seen to its own air_flak.<kind>.beyond_m, 14 km, where the air battle draws nothing else past 4)
		double ApartM = 40.0 * 0.3048, ApartMost = 40.0, ApartLookS = 3.0, StragLookS = 8.0, StragAsideMost = 8.0, StragApartM = 60.0 * 0.3048;
		/** (SetCrashes) How hard a way down is bent to meet the bomber it strikes, metres a second squared (a bomber, a
		 * fighter); how far ahead a bomber sees one coming down at her, air seconds, how close it may come before she
		 * moves, metres skin to skin; how hard she pulls, how fast she rolls into it, degrees a second, how steep she
		 * banks, degrees, and how far she goes, metres; and how clear of the others a way down is still eased, metres (ApartM without it). */
		double MeetPullMost = 12.0, MeetPullFtr = 28.0;
		double DodgeLookS = 3.5, DodgeM = 14.0, DodgePull = 6.0, DodgeRoll = 32.0, DodgeBankMost = 38.0, DodgeFarM = 24.0, CrashApartM = 29.0 * 0.3048, CrashClearM = 21.0 * 0.3048;
		double AsideLookS = 8.0, AsideMost = 8.0, AsideFloorM = 60.0, AsideApartM = 50.0 * 0.3048;
		double PathSpan = 0.5, RollDamping = 0.7;
		double SlotCloseMost = 4.0, SlotPull = 0.08, SlotAheadMost = 8.0, SlotAheadPull = 0.3, StragAheadMost = 60.0, StragAheadPull = 2.0;
		double SlotRollMost = 20.0, TorpedoLineMost = 5.0, BoxTurnMost = 3.0;
		/**
		 * Gunners hold fire with a friend in the line (the Battle rules card's "Gunners hold fire with a friend in the
		 * line", FLandLive's rule "flyGunLine", AIR-SCENE.md item 82; Brian, 27 November 2026 01:17:18Z: "make sure the
		 * bomber gunners dont shoot at the other bombers when trying to hit a fighter"). The coordinator: real turrets had
		 * interrupter cams and fire-cut zones for their own aircraft, and gunners held fire when a friendly plane was in
		 * the line. Measured with it off (Tools/air_show/air_gun_line_test, three plays): on the escorted Bremen raid one
		 * gunner's stream in six (1212 of 7195) passed within 5 m of the reach of another bomber or an escort, 6.9% of
		 * the gunners' stream frames, and 2843 rounds went by a friend's airframe within 3 m (none through her, none
		 * striking her); with it on, 21 streams did for a frame or two, none within 3 m, and no round within 3 m.
		 * With this on, a bomber's gunner fires no stream whose rounds pass within GunLineM metres of a friend's reach
		 * (half her span or length, the larger; any aircraft of his own side but his own, flying, falling or an escort),
		 * from his muzzle out to where his rounds end (on the fighter, short of an aircraft farther on, or their
		 * tracer's life): he holds (FriendInLine). A burst the battle counted is never dropped by it: it is given only to
		 * a window whose line to the fighter is clear of friends (GiveGunners); a gunner carrying one whose line a friend
		 * crosses holds for it to clear, and after GunLineWait air seconds with no round of it struck or on its way he
		 * hands it back, to be taken up by another window with a clear line, all within the hold the battle's count
		 * already has (Unbook; the battle's end, the bomb run's limits and the 30 s most are untouched). Looks only:
		 * who falls, when the battle has it, and every hit are the battle's. On by default, for everyone, with no row
		 * of the Battle rules card (the design director's ruling, 28 November 2026 02:14Z: a fault mended, not a choice;
		 * the air formation thread of 11 December carried it into the game): AAirBattle never sets it. Off (a test's
		 * SetGunLine(false) only): the gunners fire as they did before it, to the byte.
		 */
		void SetGunLine(bool bOn) { bGunLine = bOn; }
		/**
		 * "Gunners' fire true to their guns" (release 2 pass 4, 22 December 2026; AIR-SCENE.md item 111). On, every bomber's
		 * gunner fires from where her file has his gun (LayTrueGuns: his sockets, each muzzle its own), not from a window laid
		 * by one rule for every bomber; a carrier aircraft's one gunner is at her back seat and fires aft, and she has no nose,
		 * belly or waist gun she never had; and a burst meant to miss is not fired where stepping it past the fighter's edge
		 * would swing his gun faster than he lays it. Looks only: who is lost and when stay the battle's. Set before the first
		 * view is taken: an aircraft has the guns she was made with. Off here (every test and probe as it was, to the byte);
		 * the air battle sets it from the Battle rules card's row "flyGunTrue".
		 */
		void SetGunTrue(bool bOn) { bGunTrue = bOn; MountsKept.clear(); }
		bool GunTrue() const { return bGunTrue; }
		/**
		 * "Guns and turrets follow their fire" (release 2 pass 4, 22 December 2026; AIR-SCENE.md item 115). On, each bomber's
		 * PlaneOut::GunLines tells which way every gunner with a fighter in his sights has his gun, for the scene to turn the gun
		 * it draws; and no stream leaves a gun that is not laid on it. The show keeps how each gun stands by the law the scene
		 * draws it by (AirTurret::Step, the travels of AirTurretLaws.h): a gunner follows a fighter in from GunWatchM, swings his
		 * gun on to the one he is given no faster than he lays it, and fires while it is within GunBearsDeg of the line his rounds
		 * leave by; one past his gun's travel is not his. So his streams start later than with it off, and some are another
		 * gunner's; which aircraft the battle has lost, and how many, stay the battle's. What is flown does not ask where the eye
		 * is, but for MostGuns as ever. It needs SetGunTrue, whose guns stand where the file has them. Off here; the air battle
		 * sets it from the row "flyGunsTurn".
		 */
		void SetGunsTurn(bool bOn) { bGunsTurn = bOn; MountsKept.clear(); }
		bool GunsTurn() const { return bGunsTurn; }
		/** (SetGunsTurn) How far off a gunner with nobody in reach follows a fighter coming at his box with his gun, so that it is
		 * on him when he opens fire (GunWatchEyeM: for a gun her file has not, only for a bomber this near the eye, and told only). */
		double GunWatchM = 2000.0, GunWatchEyeM = 600.0;
		/** (SetGunsTurn) How far, degrees, his rounds' line may be from the way his gun is laid for him to fire: about what the eye
		 * can tell between a barrel and its tracers. And how near his aim his sight must be before he opens (15 with it off). */
		double GunBearsDeg = 3.0, GunOpensDeg = 10.0;
		/** (SetGunsTurn) How far past his gun's travel a fighter may be, degrees, for him to fire on it as near as the gun goes. */
		double GunStopsDeg = 7.0;
		bool GunLine() const { return bGunLine; }
		double GunLineM = 5.0, GunLineWait = 0.75;
		/** (SetGunLine) Whether a loss whose time is up still waits for a window's line to clear (Advance): GiveGunners
		 * marked it at the air time Marked (its Held's LineWaitAt, -1: never) in a frame's FireGuns, a window bearing on
		 * its fighter with a friend in his line, and Advance reads the mark at Now, the next frame, its clock Step on. The
		 * mark of the frame before, and a tenth of a second more, at whatever pace the clock runs: x4 at a low frame rate,
		 * or the x10 run home. */
		static bool LineWaits(double Marked, double Now, double Step) { return Marked >= 0.0 && Marked >= Now - Step - 0.1; }
		/**
		 * Drop on the lead and the rally (Brian, 22 November 04:11Z). A level bombing box lets its bombs go on its lead:
		 * his stick first, and each of the others as her bombardier sees his bombs leave, DropOnLeadLeast to
		 * DropOnLeadMost air seconds after his first (each craft its own, from its key, the same every run). Her doors
		 * shut after her stick; then the box turns for home on its lead: he picks the way round once and banks
		 * RallyLeadBank degrees, the rest fly their places on him (the box's frame turning with his heading, not jumping
		 * to the battle's reversed one), every wing down his way round, none rolling against him, and they keep on him
		 * until he has his heading for home and is within RallyCloseM metres of his own place. A model made to close up
		 * the box meanwhile joins it in his frame too.
		 */
		double DropOnLeadLeast = 0.6, DropOnLeadMost = 1.8, DropOnLeadLateS = 0.07, RallyLeadBank = 12.0, RallyCloseM = 300.0;
		/**
		 * A bomber's bay as her model has it, by the battle's model name (the scene sets it from the shape it draws, the
		 * cloud test from the same model file): the load racked there from Fore to Aft (metres ahead of the point she is
		 * drawn about), its middle Up over that point (below it, minus), and Half, how far either side of her keel its
		 * two rows hang. Her stick's bombs leave from their stations along it, the first forward, a row to each side in
		 * turn (the Mac film of release 2: from her middle point they fell out of solid belly 3 m aft of the doors). A
		 * model with no bay here lets them go from under her middle point, as before.
		 */
		struct BayPlace
		{
			double Fore = 0.0, Aft = 0.0, Up = -1.2, Half = 0.25;
		};
		std::map<std::string, BayPlace> BaysOf;
		/** Where each bomb of a model's load hangs, in the order they leave, in her own frame (forward, right, up; metres),
		 * as the scene hung them (the row "flyBombLook", Battle/AirBombRacks.h): each leaves from its own place, not
		 * BaysOf's two rows. By HungKey: her torpedo's place apart from her bombs'. Empty with the row off: as before. */
		std::map<std::string, std::vector<Vec>> HungOf;
		static std::string HungKey(const std::string& Model, bool bTorpedo) { return bTorpedo ? Model + "|torpedo" : Model; }
		/** Where a stick's bomb K of Size leaves her, in her own frame (forward, right, up), by HungOf, else BaysOf. */
		Vec BombStation(const std::string& Model, int K, int Size, bool bTorpedo = false) const;
		/** The target ring's radius (BOOK target.r): a land raid's view carries no run, so a box's run is timed from
		 * when it comes inside the ring (the rules' run is held there 45 air s). */
		double TargetR = 6000.0;
		/** How many bombs a bomber carries, by its model (a usual war load; unknown models by span). */
		static int BombsOf(const std::string& Model, double Span, bool bFighter);
		/** A round's flight as the effects kit draws it, by its air_guns row (rifle, hmg, cannon20; any other flies as
		 * hmg): the drag, a second; gravity; a tracer's life, seconds. The gunnery lays every stream by them, so set
		 * them if the kit's recipe says otherwise (the kit's rows of 21 November are built in). */
		struct Flight
		{
			double Drag = 0.36, Drop = 9.81, Life = 1.2;
		};
		std::map<std::string, Flight> Rounds;

		/**
		 * A hit the battle counted, as it is being shown: the guns, the aircraft, and when. For the cameras: a gunner's
		 * kill is told when he opens on the fighter he will bring down, a second or more before his rounds strike, so
		 * a shot can be on his window as he fires, hold the fighter as it is struck, and follow it down.
		 */
		struct Moment
		{
			/** "gunner-kill" (a bomber's gunner brings a fighter down), "gunner-hit" (he hits one that flies on),
			 * "kill" and "hit" (a fighter's fixed guns). */
			std::string Kind;
			int Shooter = 0;        // the aircraft whose guns they are
			int Gun = -1;           // a gunner's mount (the key of its first gun's Gun effects), -1 a fighter's fixed guns
			std::string Station;    // a gunner's window: nose, chin, top, radio, ball, waistL, waistR, tail
			Vec StationAt;          // its place in the shooter's own frame (X forward, Y right, Z up)
			int Seat = -1;          // a gunner's kill the battle gave a named bomber: her seat in her group (-1: not said)
			int Victim = 0;
			/** Air times: he opens on it; his rounds first strike it (expected until they have, then as it was); the
			 * damage begins (the fall, or the mark), -1 until it has; it ended (the damage begun, or lost), -1 until then. */
			double OpenAt = 0.0, StrikeAt = 0.0, FallAt = -1.0, Ended = -1.0;
			/** 0 firing, the strike to come; 1 struck; 2 the damage begun; -1 he lost it and nothing came of it. */
			int Stage = 0;
			int Id = 0;                // the burst's own number (a Hit effect's Id)
		};
		/** The hits being shown now, and those of the last few seconds (a Moment stays 8 s after its end). */
		const std::vector<Moment>& Moments() const { return Seen; }

		/** A view: its battle time, its groups, its events and its ships (and, on a raid on troops, its marks: view.marks).
		 * Kept for the picture between views. */
		void Take(double T, const std::vector<Group>& InGroups, const std::vector<Event>& InEvents, const std::vector<Ship>& InShips,
			const AirMarks::View* InMarks = nullptr);
		/**
		 * (The row "flyLastShot", AIR-SCENE.md item 214) The battle is over and no view comes any more: views of its own up to this
		 * battle time, a battle second apart, in which every formation still up flies straight on as it last flew, and nobody fights
		 * or fires. Drawn only: what the rules booked is booked. Never called with the row off: nothing is flown past the last view.
		 */
		void FlyOn(double Till);
		/**
		 * (Release 2) A raid on troops: what stands on the ground (place.marks; AirFeed::Apply hands it over). With it, a
		 * stick's bombs come down by AirMarks (each counted hit on its piece as its bomb arrives, every other bomb clear of
		 * every piece), a fighter group's air:strafe flies a strafing pass down its lane, the column's light flak fires
		 * back (MarkGun), and each air:mark-hit gives one MarkHit as its bomb or rounds land. Without it (every other
		 * raid) none of this runs, and the show plays exactly as before.
		 */
		void SetMarks(const AirMarks::Column& InMarks);
		/** The pieces as shown now (their state and the men left), for the scene to draw. */
		const AirMarks::Column& Marks() const { return Column; }
		/** (Release 2) The organisation the raid has cut from the column so far (view.marks.cut), as shown: a view's
		 * figure is let out only once every hit told up to its time has been shown on its piece, so the screen's words
		 * never tell of a hit before its bomb or rounds land (AirDesk::Desk::Struck). */
		double MarksCut() const { return CutShown; }
		/** The battle time shown now (never past the latest view), and the air clock with it. */
		void Advance(double T);

		double Shown() const { return ShownT; }
		double AirNow() const { return AirT; }
		double Latest() const { return Views.empty() ? 0.0 : Views.back().T; }
		const std::vector<PlaneOut>& Planes() const { return Out; }
		const std::vector<Thing>& Things() const { return Small; }
		/** What has happened since it was last emptied: the caller plays it and clears it. */
		std::vector<Fx> Effects;
		/** A group's middle as shown now, at its height; false where there is no such group. */
		bool Middle(int GroupId, Vec& OutAt, double& OutFace) const;
		/** The key of a group's first aircraft, whose others' run on from it (-1: no such group): only read, for what each
		 * wears of her own (Battle/AirHullOwn.h). */
		int FirstKey(int GroupId) const
		{
			const auto First = FirstOf.find(GroupId);
			return First == FirstOf.end() ? -1 : First->second;
		}
		/** The groups as shown now (interpolated), for labels and the camera. */
		const std::map<int, Group>& Groups() const { return Now; }
		const Checks& Checked() const { return Check; }
		/** Each group's losses the battle has told that are still held for the guns to bear, the models yet to fall
		 * (its held losses and the further models of a held loss of several), by group; a group with none is left out.
		 * For a window of a battle cut before its end (Tools/air_show/air_real_pace_test): a loss told in its last
		 * seconds may be drawn falling before the cut at one pace and held a moment past it at another. */
		std::map<int, int> LossesHeld() const;
		/** A level bombing box's bomber who leads its drop (the bomb run watched, AirDesk::BombEye): once its bombs are
		 * called, the one who let go first, while she flies; before that, the one who will (BoxHead with the bomb run's
		 * row on, BoxLead off), or the next in her place when she is down. -1: none in their places. A read only. */
		int RunLead(int GroupId) const;
		/** (Release 2, the crew radio, Battle/AirRadio) A bomber's own moment to let her stick go on her box's lead's
		 * (DropOnLead), air time, as it is set when the bombs are called; -1 where none is due. A read only: her
		 * bombardier says "the lead's dropping" only where it ends before his own "bombs away". */
		double DropDueOf(int Key) const;
		/** The ships' guns' own count (the cloud test reads it). */
		const ShipGuns::Tally& ShipTally() const { return Gunners.Tallied(); }
		/** The ships on whose models the scene turns the light guns: it is told whom each of those follows while it does not fire
		 * (GunLay; ShipGuns::Gunnery::LaysOn). None by default, and nothing else changes with it. */
		void SetGunLays(const std::vector<int>& Of) { Gunners.LaysOn = Of; }
		/** One line an aircraft: its role, its phase (a falling one's way down), its quarry (a debug overlay; the cloud
		 * test's trace); and a last line, "# strike on" or "# strike off", with what holds it. */
		std::string Describe() const;
		/**
		 * The strike is on (the realism audit's 4.2, for the scene's clock and sound): true from the first bay door
		 * opening on a bomb run, the first dive bomber peeling off, or the torpedo planes turning in, for as long as a
		 * bomb or a torpedo is in the air, a stick is still to go, a dive is under way (over, down or pulling out) or a
		 * hit on a ship is still to be shown; off the frame the last has struck and the last dive bomber has levelled
		 * out. The scene holds its clock at the battle's own pace while it is on, and for 5 real seconds after, before
		 * it eases into the fast run home. Nothing in the count reads it.
		 */
		bool StrikeOn() const { return bStrikeOn; }

	private:
		struct View
		{
			double T = 0.0;
			std::map<int, Group> Groups;
		};
		enum class Role { Ground, Slot, Fight, Straggle, Cover, Fall, Home, Dive, Gone };
		enum class Phase { None, Setup, Run, Break, Climb, Turn, Peel, Plunge, Pull, Egress, Hold, Zoom, Evade, Station, Chase, Away, Wing, Scissor };
		enum class FallHow { None, Explode, Burn, Spin, Flamer, Wing, Tail, Pilot, Glide, Breakup, Struck };

		/** What a pilot asks of his aircraft: a heading, a climb, a speed; or a bank of his own (a half-roll). */
		struct Cmd
		{
			double Hdg = 0.0, Gam = 0.0, Spd = 100.0;
			bool bBank = false;
			double Bank = 0.0;
			double Lag = 4.0; // air seconds for her speed to come most of the way to Spd (SetEngineOut: StaggerLag as an engine dies)
		};

		struct Craft
		{
			int Key = 0, Group = 0, Side = 0;
			bool bFighter = true;
			std::string Model, Nation;
			Shape Form;
			Vec P;
			double Spd = 100.0, Hdg = 0.0, Gam = 0.0, Bank = 0.0;
			double VMin = 80.0, VMax = 153.0, VTop = 200.0, RMin = 210.0, GMax = 6.0, RollMax = 2.79;
			double RollTime = 0.12;  // air seconds for her roll rate to come most of the way to what her ailerons ask (SetSmooth)
			Role Doing = Role::Slot;
			Phase Step = Phase::None;
			double StepT = 0.0;      // air seconds into the phase
			int Slot = 0;
			int Target = -1;         // a plane's key (a fight) or a ship's id (a dive)
			double RunIn = 0.0;      // (SetShipStruck) air seconds flown on level for a ship too far off to dive on yet
			bool bOver = false;      // (and over on a wing at last)
			int TargetGroup = -1;
			double Repick = 0.0;     // the air time after which it may pick its quarry again
			std::string Pass;
			bool bUnder = true;      // this break: under the box (three in four) or over it
			double Hand = 1.0;       // which side its passes come from
			double Burst = 0.0;      // air seconds of trigger left
			double Rest = 0.0;       // air seconds before the next burst may start
			bool bFiring = false;
			int StragId = -1;
			double StragAt = -1.0;   // the air time it fell out of its box
			int NamedArt = -1;       // the bomber by name its fall, or its falling out of its box, was for (PlaneOut::NamedArt)
			FallHow Falling = FallHow::None;
			double FallT = 0.0;
			double FallHigh = 0.0;   // metres over the ground or the sea as its fall began
			double FallDeck = 0.0;   // 1 while its fall may still pass into the deck (as Thing::Deck), else 0
			bool bDebrisToDeck = false; // its debris row was told the deck (it began over a drawn tile's foot)
			double DebrisDeck = 0.0; // the height its debris row was told, where its pieces leave sight
			int ChutesLeft = 0;
			double ChuteAt = 0.0;
			std::string ChuteCue;
			int TrailKey = 0;        // its running trail, 0 for none
			// A dead engine's trail (Brian 15:29Z: "if a engine is out there should be a lot more dark smoke strains
			// from that engine"): where on it the trail runs from, a second dead engine's own trail, what both lay now.
			Vec TrailAt;             // its own frame; engine 1's place unless a dead or burning engine's
			int TrailKey2 = 0;
			Vec TrailAt2;
			std::string TrailKind;   // fire, oil, streak, glycol or smoke, as last laid by LayTrail
			bool bFireOut = false;   // its dead engine's fire put out (the streak stays from then)
			bool bBurntOff = false;  // (SetEngineSpent) its dead engine has done smoking
			std::vector<int> DeadBefore; // (SetEngineSpent) engines that died before those of DeadEngines did, their airscrews stopped
			bool bLiquid = false;    // liquid-cooled engines: white glycol first
			std::vector<int> DeadEngines;
			bool bFeathered = false;
			double SootAt = -1.0;    // the air time its dead engine's soot began to build
			// (SetEngineOut; all as made with the row off)
			std::vector<std::pair<int, double>> DeadAt; // each dead engine and the air time it died (EnginesNow)
			double FeatherAt = -1.0;  // the air time its dead engines' airscrews were feathered
			double LurchAt = -1.0;    // the air time the last of them died: her wing drops from then (BankOf)
			double LurchFrom = 0.0, LurchDrop = 0.0, LurchHold = 0.0; // radians, + starboard wing down: as it was then, the drop, and what her pilot holds after
			double LurchLevel = 0.0;  // 0 to 1: her wings brought level for her bomb run, whatever engine is dead (Bays)
			// The way it falls, as the battle named it (AirShow.cpp, StartFall):
			std::string FallName;    // the event's how (struck and collide play as another way, kept here as named)
			int Look = 0;
			double Turn = 1.0;       // +1 or -1: the way it rolls, spins or banks away
			int Gone = 0;            // what has torn away (PartOf), and how far out: PlaneOut's
			double GoneAt = 0.0;
			double FireAt = -1.0, BoomAt = -1.0, Dur = 60.0; // fall seconds: its fire shows, it blows apart, it strikes
			bool bDitch = false;
			bool bLit = false;       // its fire showing
			bool bHeavy = false;     // a bomber: slower rolls and spins, long curves
			Vec FallV;               // a tumbling or spinning fall's own velocity (its nose no longer its way)
			double FallZ0 = 0.0, FallV0 = 0.0; // (SetBoxApart) her height and speed as her fall began
			bool bFallOpen = false;            // (SetBoxApart) no cloud deck under her as her fall began
			double FallSteep = 0.0;            // (SetBoxApart) the nose this far down at least, radians: a burning bomber who would come down late
			Vec AsideV;               // (SetBoxApart) her way the step before, for how fast her sink is growing (FallAside)
			bool bAsideV = false;
			bool bFallCapped = false;          // (SetBoxApart) her speed held down by the height she has lost, once at least
			Vec Axis;                // a spin's middle line, where it is now
			double Spin = 0.0;       // a spin's or a tumble's angle (radians)
			double Ended = -1.0;     // fall seconds when it struck the sea or ground (a ditching floats a while)
			std::vector<double> ChuteTimes; // fall seconds when each parachute opens, as the battle said
			int ChuteNext = 0;
			// (SetBail) when each of her crew leaves her and when his canopy is full (fall seconds), and which is next to go
			std::vector<double> BailAt, BailFull;
			int BailNext = 0;
			std::vector<std::pair<double, std::string>> TrailPlan; // air times its trail changes kind ("" stops it)
			bool bShown = true;
			bool bJoining = false;   // a replacement still closing up to its slot
			// A bomber's place in her box as her pilot flies it, flying smooth (SetSmooth; PlaceWant): ahead, right and
			// up of the box's middle along its heading (X, Y, Z), how fast it moves there (metres an air second), the
			// pilots' step she flew it in (Show::PilotSteps; any step she did not, she has left it and it is
			// forgotten), whether it was her slot's or a straggler's, and a straggler's own slot's place as she fell out.
			Vec PlaceAt, PlaceVel, StragFrom;
			long PlaceStep = -1;
			bool bPlaceStrag = false;
			double StragBack = 0.0, StragDown = 0.0; // a straggler's distance behind and below, as her box's view last had it
			bool bStragOut = false;  // (the tight combat box: a straggler dropped back behind its last row, to go down from there)
			bool bSlotGiven = false; // (SetBoxClose: a straggler out behind her tight box has given her place up)
			bool bMoving = false;    // (SetBoxClose: sent up from the rear of her box into a gap ahead, still on her way)
			bool bStragClear = false; // (SetStragFall: a straggler behind her tight box gone out clear of its width, to go down)
			// The fighter pilots (AirShow.cpp, the pilots' section):
			int Lead = 0;            // the leader he flies on; his own key: he leads his pair (or his vic). 0: not yet paired
			int Wing = 0;            // a leader's (first) wingman, 0: none
			int Boss = 0;            // the leader of a four's second pair: the four's leader, 0: none
			int Flight = 0;          // his four (or vic), as first formed
			int Seat = -1;           // in a four: 0 its leader, 1 his wingman, 2 the second pair's leader, 3 his wingman (-1: not yet paired)
			double Skill = 0.5;      // 0 to 1: how fast he sees a threat, how close he presses, how tight he holds a wing
			double Thrift = 0.1;     // the share of the group's ammunition left at which his own guns are empty
			int Threat = -1;         // the enemy fighter on his tail
			int Foe = -1;            // the one he is breaking away from
			double ThreatSeen = 0.0; // the air time he will have seen it and may act
			double Scan = 0.0;       // the air time he next looks behind him
			double ShotAt = -1e9;    // the last air time an enemy fighter's guns bore on him
			int ShotBy = -1;         // that fighter's group
			bool bHurt = false;      // hit and out of the fight
			bool bDry = false;       // a leader whose pair's guns are empty: out of the fight
			bool bGuard = false;     // an escort leader kept by his box
			bool bCover = false;     // his chase is after the enemy on his partner's tail
			bool bAnswer = false;    // his chase is after one of a group the battle has counted a loss on, yet to be shown
			bool bPress = false;     // his pass is at a box whose gunners the battle has counted one of his group lost to, yet to be shown
			bool bScored = false;    // this burst has brought one down already: one burst, one aircraft
			bool bRejoin = false;    // a wingman parted from his leader, coming back to him flat out
			int OwnMark = -1;        // a wingman going in on a box with his leader: the bomber beside his leader's that he fires on
			int OwnMarkBy = -1;      // (and the leader's bomber it was picked beside)
			bool bReversed = false;  // his chase is after the enemy that slid past him as he broke
			double ScissAxis = 0.0;  // in a scissors: the line of it (the attacker's heading as it began)
			double ScissUntil = 0.0; // the air time it is given up, nobody having won it
			double ScissNext = 0.0;  // the air time he may next be drawn into one
			double ScissTurn = 0.0;  // the way he is turning in it, +1 right of its line (he rolls back when his enemy has crossed him)
			int ScissLegs = 0;       // the times he has rolled back so far
			bool bScissWin = false;  // the one of the two who comes out behind the other
			bool bScissIn = false;   // the attacker, still coming through fast: the overshoot that begins it
			bool bStrafing = false;  // his pass is at an aircraft on the ground
			bool bLowChase = false;  // (the checks: he followed a torpedo plane down to wave-top and has not yet climbed back over 60 m)
			bool bLowChaseUp = false;  // (and has begun to climb back)
			double LowChaseFrom = 0.0, LowChaseGive = 0.0;  // (the height the chase left him at, and the sink he carried out of it, m)
			bool bFleeing = false;   // half-rolled and diving away from an enemy on his tail
			bool bOpened = false;    // has made his first pass of this fight
			bool bAnywhere = false;  // waiting to go in from where he is (the fight's opening), not from his perch
			bool bLow = false;       // far below the box after a dive: his next pass comes up at it from low astern
			bool bBlind = false;     // has not seen the enemy on his tail, and will not: a loss the battle has counted and the scene has yet to show
			int WingOf = 0;          // a wingman: the leader whose wing he is on now, and the air time he took it
			double WingAt = 0.0;
			double Since = 0.0;      // the air time his present chase began (an escort's leash)
			double PassAt = -1.0;    // the air time his last pass on a box began
			double YoYo = 0.0;       // air seconds left of a pull up and over, to stay behind a turning enemy
			double YoYoNext = 0.0;
			// (hit and run, SetHitRun: after his break, 0 diving away from the box, 1 round its flank to his perch; this
			// pass's break chosen, and the metres under (minus) or over the bomber his aim passes it by)
			int HitLeg = 0;
			bool bHitChosen = false;
			double HitBy = 0.0;
			// (going home, SetGoHome: the air time he turned for home, -1 not yet, and his heading home)
			double HomeAt = -1.0, HomeHdg = 0.0;
			// (SetPressOn: a leader whose group is after bombers high up and bombers low down at once: up with the high
			// ones, 1, or gone down after the low ones, -1; 0, no such parting. And that he has begun his way down)
			int Level = 0;
			bool bStooping = false;
			const char* Task = "";
			double Weave = 0.0;      // its own phase in an escort's weave
			double Screw = 0.0, ScrewRate = 0.0; // a night raid's bomber: how much of a corkscrew she flies now, 0 to 1, and how fast that grows (DarkEased)
			double Circle = 0.0;     // and how much of her circle's turn she is let bank for, 0 to 1 (going round again)
			bool bHomeward = false;  // and she has bombed and turned for home by herself (NightHome)
			bool bDropped = false;   // its bombs gone
			/** Its stick: bombs still in the bay to go, when the next leaves, and whether it is a torpedo. Its bay doors:
			 * 0 shut to 1 open, as they stand; when the last bomb of the stick left (-1: none yet). */
			int StickLeft = 0, StickSize = 0;
			int StickAway = 0;       // (how many have left her: PlaneOut's)
			double StickNext = 0.0;
			bool bStickTorpedo = false, bStickBay = false; // (bStickBay: a level bomber's stick, let go through her doors)
			double Bay = 0.0;        // (the doors' travel, even in time: the picture's opening is this eased)
			double StickDone = -1.0;
			double StickBegan = -1.0; // (when the first bomb of a bay's stick left: her lift)
			double RunHdg = 0.0;      // (her heading as she dropped: held, wings level, until her stick has gone)
			bool bRunHeld = false;    // (her doors full open on her run: her heading held from then, as her bombardier flew her)
			double DropDue = -1.0;    // (the air time she lets her stick go on her lead's: -1, none due)
			bool bRunDone = false;    // (a torpedo plane: her run in, her drop and her break-away flown; back in her place)
			double LetGoIn = -1.0;    // (Works: the metres a torpedo plane has still to fly to her drop; -1, not called yet)
			double LetGoBy = -1.0;    // (and the air time she lets go at the latest)
			Vec LastP;
			bool bHasLast = false;
			// The gunnery (AirShow.cpp, "The gunnery"):
			Vec GunP, GunV, GunA;    // its place, velocity and acceleration as last measured, for where a round will find it
			Vec GunJ;                // (and how that acceleration is swinging round, in a turn held)
			double GunT = -1.0;      // (the air time of that; -1: not yet)
			Vec PastP, PastV, PastA, PastJ; // (as it was a third of a second or so ago, to judge how well that told where it now is)
			double PastT = -1.0;
			double GunErr = 9.0;     // metres its place was lately out, a third of a second on, from where its flight then told (9: not known yet)
			double StruckAt = -1e9;  // the last air time rounds struck it
			double OtherAt = -1e9;   // (and the last time one of a burst's other rounds was drawn on it: LandOthers)
			int StruckBy = -1;       // (the group whose guns they were)
			int Struck = 0;          // the bursts that have struck it
			int ShotOn = 0;          // the burst now bringing it down (a Shot's Id), 0: none
			double BurstAt = -1e9;   // the air time his present burst began
			int Ready = -1;          // a fighter: the aircraft his pilot has in his sights this frame, his thumb off the button (-1: none)
			Cmd Flown;               // the command Fly last flew it by, and the most its throttle was then let push
			double FlownPush = 3.0;
			double HeldTo = -1e9;    // rounds the battle counted are on their way to it: until this air time it flies on as it was flying (Fly)
			double FallDue = 1e18;   // the air time its fall is to begin, the burst that brings it down being on its way (1e18: none told)
			double ReadyRange = 0.0; // (the range he opens at, as the pass or the chase he is flying has it)
			int Marker = -1;         // a fighter: the enemy coming for him whom he has not seen and will not (Brief), -1: none
			int SightOn = -1;        // the aircraft he holds his sight on for a burst that carries a hit (KeepsSight), -1: none
			int SightBack = -1;      // (the one he was after before it: he goes back to it when he is done)
			double SightUntil = 0.0; // (and the air time he lets it go at the latest)
			double TurnNow = 0.0, PullNow = 0.0; // the turn and the pull Fly last gave it, radians a second
			double RollNow = 0.0;    // (and the roll)
			// (Release 2, a raid on troops) A strafing pass (Role Dive, Phase Setup, Run, Plunge, Pull, Egress; PilotStrafe):
			// its pass (Show::Lanes, -1 none) and its place in it, one behind another; where its guns' walk down the lane
			// begins (metres from the lane's start) and how far right of the lane's middle line it aims; the held hit it
			// carries (Show::MarkHolds, -1 none); its guns firing this frame.
			bool bLaneRun = false;
			int LaneOf = -1, LaneK = 0;
			double LaneU0 = 0.0, LaneSide = 0.0;
			int LaneHold = -1;
			bool bLaneGuns = false;
			// (SetCrashes) Her way out of the path of one coming down at her, right of and over her place (X, Y: metres,
			// metres a second), the bank and the climb she shows for it, radians; whom she breaks from, when she acts, the
			// way she goes and how far, and until when.
			double DodgeX = 0.0, DodgeZ = 0.0, DodgeVx = 0.0, DodgeVz = 0.0, DodgeAz = 0.0, DodgeBank = 0.0;
			Vec DodgeWorn; // (and as it is worn, WearDodge: metres, and the heading, the climb and the bank it gives her)
			double DodgeHdg = 0.0, DodgeGam = 0.0, DodgeWornBank = 0.0;
			int DodgeFrom = 0;
			double DodgeSee = 1e18, DodgeUntil = -1.0, DodgeToX = 0.0, DodgeToZ = 0.0;
			bool bDodging = false;
			// (and falling, the way it is pushed about besides: bent to meet another, or given by one it met; and whom it
			// met last, and when: the two are not kept apart as they part)
			Vec Shove;
			bool bCarry = false; // (one that is to strike another: its own way carries it on until it has)
			Vec CarryA;          // (and a fighter's turn with it, dying away: how it was turning as it was hit, m/s2)
			int MetWith = 0;
			double MetAt = -1e9;
			// (and how she was struck, for StartFall: what is torn off her, how far out, her look)
			std::string HitHow;
			double HitSide = 0.0, HitOut = 0.0;
		};

		/** (SetCrashes) A way down laid to run into a bomber of a box: the two of them, when they meet (air time), where on
		 * her (her own frame); a piece of one blown apart in its stead (its key, 0: the aircraft itself). */
		struct Meeting
		{
			int Faller = 0, Victim = 0, Box = -1, Piece = 0;
			double At = 0.0, In = 0.0, Pull = 0.0; // (when, air time; how long after it was laid; how hard its way is bent)
			double Across = 0.0;                   // (how fast it would cut across her fuselage then, metres a second)
			bool bClean = false;                   // (a fighter's: its way ends in her fuselage, nothing of her wing before it)
			double Clock = 0.0;                    // (how long since it was laid, by its own steps)
			Vec Aim;
			std::vector<Vec> Way; // (its way down as it was laid, WayStep apart)
			bool bOver = false;
			bool bClear = false; // (its way there goes near no other bomber)
			// (where the two were a step ago, for a blow between two steps)
			Vec WasF, WasV;
			bool bWas = false;
			// (touching, Grind: one going through the other; for how long, and how long since they last touched or drew nearer; how far through
			// each part of either is torn, by AirShowCrash.inl's zones, the falling one's first, 1 all the way; which have gone; what
			// she has been given of the other's way; and the nearest they came, for a blow that tears nothing)
			bool bIn = false;
			double InT = 0.0, Out = 0.0, Gap = 1e9, Torn[2][5] = {};
			int Off[2] = { 0, 0 };
			Vec Blow, NearWhere, First; // (First: where, about her middle, her own axes)
			double Hard = 0.0, Has = 0.0; // (as they touched: how fast, m/s, and with how much, joules)
			double Nearest = 1e9, NearAt = 0.25;
			double Told = -1e9; // (how long touching when its tearing was last told, FxKind::Tear)
			int NearZone = 4;
			// (a piece: how far it has been moved over from the way it was laid on, and how fast it goes over)
			Vec Over, OverVel;
		};

		/** The beat of a fighter group's passes on one box, as the battle gives it (Fire::Go, Fire::Wait). */
		struct Wave
		{
			bool bKnown = false, bGo = true;
			double Left = 0.0;       // air seconds of the pass, or of the standing off, left
			double Ended = -1e9;     // the air time the last pass ended
			double Last = -1e9;      // the air time a four of the group last went in
		};

		struct Band
		{
			std::map<int, Wave> Waves;         // a fighter group: the beat of its passes on each box
			double RunOn = -1.0;               // (Works) a torpedo group: air seconds from its call to its drop (-1: not called yet)
			double FightAt = -1.0;             // a fighter group: the air time its fight began (-1: in none)
			double ShareAt = -1e9;             // a fighter group: the air time its pairs may next be shared out again
			std::set<int> Soon;                // (SetPressOn) boxes a fighter group is among and has not yet been given to fire on: half its leaders' (ShareOut)
			std::set<int> HadFire;             // (and those it has fired on in this fight)
			int LowBox = -1;                   // (SetPressOn) a fighter group closing on a raid: the low box its lower half is going down after (-1: none)
			double LowIn = 0.0;                // (and the air seconds until it is among them)
			int Pending = 0;                   // losses of the group held for the guns to bear (Held::bForShot)
			int Extra = 0;                     // the further models still to fall with a held loss of several (Event::Models)
			std::map<int, std::string> Pass;   // the pass its contact named against each group
			std::map<std::string, double> FlakNext;
			std::deque<double> Owed;           // air times of models fallen before the group's figures dropped
			int LastFigures = -1;
			bool bSeen = false;
			bool bDropped = false;
			/** A level bombing box: the air time its lead's first bomb leaves (-1: not yet). Its rally: the air time
			 * it began (-1: not begun), the way round (+1 to the right), and whether it is over (the box on its own
			 * places again). */
			double LeadBombAt = -1.0;
			int LeadKey = -1;         // (and the bomber who let go first, its lead or the one in his place: RunLead)
			double RallyAt = -1.0, RallyWay = 0.0;
			bool bRallied = false;
			bool bTurnDone = false;   // (its lead rolled out on his heading for home: the turn is over, he closes on his place)
			double CloseAt = -1.0;    // (SetBoxClose: the air time the bomber at the rear of the box moves up into a gap; -1: none open)
			/** (the tight combat box in its rally, BoxFrame) Its frame as it last had a lead to fly it on: the place its
			 * lead's slot has, its heading and way, and the air time (-1: none yet). */
			Vec KeepZero, KeepVel;
			double KeepFace = 0.0, KeepT = -1.0;
			/** (SetGoHome) A fighter group: the models gone home from its fight with their guns empty, never made again,
			 * and of them the leaders; whether the dispatch that part of it has turned for home has been sent. */
			int WentHome = 0, HomeLeaders = 0;
			bool bHomeSaid = false;
			/** (SetBoxApart) A torpedo box's places given again across it by where its aircraft are, once all of it is off
			 * its run, and the way it goes round for home (+1 to the right). */
			bool bHomeLaid = false;
			double HomeWay = 1.0;
		};

		struct Held
		{
			Event E;
			double At = 0.0;
			/** A loss to fighters, held until the guns of the group that brought it down bear on one of its group (at
			 * most until At), so that what falls is what was shot at. */
			bool bForShot = false;
			/** Held a little longer once, a fighter of that group being about to fire. */
			bool bMore = false;
			/** The air time it was first held (a hit survived is given up sooner than a loss). */
			double Since = 0.0;
			/** A loss with no burst to bring it down, its aircraft chosen: that aircraft, its own guns given a frame to
			 * stop before it goes (Release). */
			int Fell = -1;
			/** (SetGunLine) The air time a gunner's window last bore on a fighter it waits for, his line to it crossed
			 * by a friend (GiveGunners): it waits on for that line to clear, never more than 30 s in all (-1: never). */
			double LineWaitAt = -1.0;
			bool bLineHeldOn = false;
			/** (SetGunLine) A gunner held for a friend in his line with it, or a window was passed over for one. */
			bool bLineEvent = false;
			/** (SetShipStruck) A hit on a ship, or her end, held for a dive or a level bomber's bomb to land (ShowBlow). */
			bool bForBomb = false;
			/** (SetShipStruck) The railway cut or the factory wrecked, held until half the raid's bombs are down (Landed). */
			bool bForFall = false;
			/** (SetCrashes) A bomber struck by one going down: that loss's Fid, until the two are seen to meet (-1: none). */
			int Crash = -1;
		};

		/** A hit the battle counted, being shown: the burst that carries it (see "The gunnery" in AirShow.cpp). */
		struct Shot
		{
			int Id = 0;
			Event E;                 // the loss (air:lost), the hit survived (air:hit) or the bomber shot out of its box (air:straggle)
			double HeldUntil = 0.0;  // (its Held's time, should it go back to be held)
			double HeldSince = 0.0;
			bool bMore = false;
			int Shooter = 0;         // the fighter, or the bomber whose gunner it is
			int Mount = -1;          // a gunner's mount key, -1 a fighter's fixed guns
			int By = -1;             // the group whose guns they are
			int Victim = 0;
			Vec Spot;                // where on the victim the battle has it hit (its own frame)
			Vec From;                // where on it the first rounds land: the run of strikes walks from here to Spot
			std::string Part;        // what the rounds find there: skin, fuel, oil, coolant
			double Booked = 0.0;     // the air time it was taken up
			double OnAt = 0.0;       // a gunner: the air time he lays true (he ranges on it until then)
			double OnSince = -1.0;   // the air time the first true rounds left
			double NextStrike = 0.0; // the air time the next strike may be sent
			double First = -1.0;     // the air time the first strike landed
			double ReleaseAt = -1.0; // the air time the damage begins
			double Plan = -1.0;      // (as planned when its first true rounds left: no round is fired that would land after it)
			double LastLand = -1e9;  // the air time the last of its true rounds lands
			int Sent = 0, Landed = 0;
			bool bDone = false;
			/** (SetGunLine) The air time his line was first crossed by a friend, of the frames it has been crossed since
			 * he last fired (-1: clear); and whether it ever has been. */
			double LineSince = -1.0;
			double LineLast = -1.0; // (the air time a friend in his line last held him: -1, never)
			bool bLineWaited = false;
			bool bLineEvent = false; // (its Held's bLineEvent, kept while it is booked)
		};
		/** Rounds on their way to an aircraft: when they land, and where on it. */
		struct Landing
		{
			double At = 0.0;
			int Shot = 0, Victim = 0, By = -1, Nth = 0;
			Vec World;               // where the rounds end, in the world: there they strike, if the aircraft is there
			Vec Spot;                // (a little scatter about it, the victim's own frame)
			Vec In;                  // the way back to the gun, in the world
			std::string Kind, Part;
			bool bOther = false;     // (LandOthers) one of a burst's slower or faster rounds: drawn where it lands, and nothing follows from it
		};
		/** One of a bomber's gun mounts: its row, the window its gunner stands at, the key of its first gun. */
		struct MountAt
		{
			const Gun* Row = nullptr;
			std::string Window;
			Vec Station;
			int Index = 32;
			std::vector<Vec> Barrels; // (SetGunTrue) each of its guns' muzzles from Station; empty: side by side in it
			const AirTurret::Mount* Law = nullptr; // (SetGunsTurn) how the gun her file has there turns; none: she has none there
			bool bHeld = false;                    // (SetGunsTurn) the gun her file has there is shut in (AirTurret::HeldIn): no law, and no line told
		};
		/** A gun as the gunnery sees it: where its rounds leave, what carries them, how they fly, whose it is. */
		struct Barrel
		{
			Vec At, Carry;
			double Mv = 800.0;
			Flight Fl;
			int Own = 0;
		};
		/** A round's nearest pass by an aircraft (PassOf): when; from the aircraft's middle to the round then; the
		 * round's way and speed past it; how far the round has flown. */
		struct Nearest
		{
			double T = 0.0, Speed = 0.0, Flown = 0.0;
			Vec Off, Dir;
			Vec Acc; // (how the round's way past it bends: its own slowing and fall, less the aircraft's turn)
		};
		/** An aircraft at a frame's end: its place and its own axes (forward, right, up). */
		struct Pose
		{
			Vec P, F, R, U;
		};
		/** The flight ahead of an aircraft rounds are sent to, frame by frame, flying on as it is flying (CourseOf):
		 * At[0] as it is now, At[K] K frames on, Step air seconds apart; Low the least it clears the ground by on the
		 * way. */
		struct Course
		{
			double Step = 0.0, Low = 1e9, High = 0.0; // (High: what it clears the ground by now)
			std::vector<Pose> At;
		};
		/** The first aircraft a round comes to (Meets): Key 0 for none. */
		struct Met
		{
			int Key = 0;
			double Tof = 0.0;      // seconds from the muzzle to where it comes within the margin of it
			bool bThrough = false; // it passes through the airframe itself
			double Strike = 0.0;   // (then: seconds to where it enters it)
			double Short = 0.0;    // seconds to where rounds ended for it stand a few metres short of that margin
		};

		Dice Roll;
		double Scale = 2.0, TargetX = 50000.0, TargetY = 70000.0, FlakR = 12000.0;
		std::map<std::string, Loadout> Loadouts; // "<nation>:ftr" / "<nation>:bmr"
		std::deque<View> Views;
		std::deque<Event> Queue;             // events not yet shown
		std::vector<Held> Later;             // ship news held until the bombs reach the ships
		std::vector<Ship> ShipsNow;
		std::map<int, Group> Now;            // the groups as shown
		std::map<int, Band> Bands;
		std::map<int, Craft> Crafts;
		/** Each group's crafts' keys, rising (as Crafts has them): made in Make, dropped where Crafts drops them. */
		std::map<int, std::vector<int>> Members;
		/** (Release 2, the rules' aces, row flyAces) Each group's first craft's key (made in Make, never dropped), the one
		 * the scene paints its ace's name and victories on (AAirBattle AceLead, its lowest key); the name of the ace first
		 * shown for it (the views' extra.ace), the one painted there; and the groups whose painted ace has gone down, with
		 * the aircraft his loss took (-1: none was left to take). Empty where no view names an ace: PickToFall is then as
		 * before. */
		std::map<int, int> FirstOf;
		std::map<int, std::string> PaintedAce;
		std::map<int, int> AceGone;
		/** The group's keys, rising: a walk of them finds its crafts in the order a walk of Crafts does. Nothing that
		 * makes or drops a craft may run inside one. */
		const std::vector<int>& MembersOf(int GroupId) const
		{
			static const std::vector<int> None;
			const auto M = Members.find(GroupId);
			return M == Members.end() ? None : M->second;
		}
		std::vector<Thing> Small;
		std::vector<PlaneOut> Out;
		std::set<int> Firing;
		/** Each bomber gunner's gun as he has it laid (its way in the world, and when), by his mount's key. */
		struct Lay
		{
			Vec Way;
			double T = -1.0;
			double Fired = -1e9;    // the last air time he fired
			double HoldUntil = 0.0; // no clean line: his finger off the trigger until then
			Vec Push;               // the side of the fighter his stream last went wide by (the fighter's own frame)
			double PushAt = -1e9;
			Vec Shown;              // (SetGunTrue) his line as his last round left it, sidestep and all, and when
			double ShownAt = -1.0;
		};
		std::map<int, Lay> Lays;
		/** (SetGunsTurn) How each gunner's gun stands in her own frame, by his mount's key; the air time it was last swung; the
		 * fighter he is watching come in (0 none), and when he looks round again. */
		struct GunStand
		{
			AirTurret::Laid Gun;
			double T = -1.0;
			int Watch = 0;
			double Look = -1e9;
			double OnSince = -1.0, OnLast = -1e9; // (since when, and when last, he had the fighter he lays on in his sights)
		};
		std::map<int, GunStand> Stands;
		/** (SetGunsTurn) Swings his gun toward Way (in the world; null: nobody to follow) for Dt, once a frame; how far off it
		 * stands from it then, radians. */
		double SwingGun(int Mount, const Craft& C, const MountAt& M, const Vec* Way, double Dt);
		/** Whether he is in a burst, or between two. */
		bool BurstOn(int Mount, bool bAlone) const;
		/** The way his gun stands now, in the world; and the seconds he needs to swing it on to Way. */
		Vec GunStands(int Mount, const Craft& C, const MountAt& M) const;
		double SwingTime(int Mount, const Craft& C, const MountAt& M, const Vec& Way) const;
		/** The gunners of every bomber who laid no gun this frame: each follows the nearest fighter coming at his box that his
		 * gun can reach, or nearly, or puts it back to rest. */
		void WatchFor(const std::map<int, std::vector<Craft*>>& OnBox, double Dt);
		/** The gunnery's own dice: nothing it draws moves the pilots' or the weaves'. */
		Dice Shots;
		std::vector<Shot> Booked;
		std::vector<Landing> InFlight;
		/** The rounds of a fighter's slower or faster guns that end on it apart from the strike of the frame they left in. */
		std::vector<Landing> Others;
		/** Those landing now with no strike near them in time: each has its own (LandStrikes). */
		void LandOthers();
		static constexpr double OthersApartS = 0.19;
		std::vector<Moment> Seen;
		int NextShot = 1;
		/** By gun, a stream that comes down on the ground or the sea: the rounds owed their strike there, and where its
		 * last strike was sent. */
		struct Trod
		{
			double Owing = 1.0;
			Vec Last;
			bool bSent = false;
		};
		std::map<int, Trod> GroundDue;
		double GunDt = 0.0;                  // the air seconds of the frame the guns are fired in
		double FiredT = -1e9;                // the air time of the last frame they were fired in
		/** Rounds on their way down to the ground or the sea: when they land, where, their way as they land, and the
		 * kind of gun. */
		struct Spurt
		{
			double At = 0.0;
			Vec Where, In;
			std::string Kind;
		};
		std::vector<Spurt> Spurts;
		/** A flak shell that hit an aircraft which flies on: where it burst and where its splinters went in, both in the
		 * aircraft's own frame, kept until the aircraft have flown the frame, so the burst, the strikes and the skin
		 * are drawn in one place. */
		struct FlakHit
		{
			int Victim = 0;
			Vec Burst;
			std::vector<Vec> Spots;
			std::string Size;        // the Flak effect's kind: light, medium, heavy
			std::string Part;        // what the splinters find there: skin, fuel, oil, coolant
			bool bKill = false;      // (SetFlakHits) the shell that brought it down: drawn though it is now falling
		};
		std::vector<FlakHit> FlakHits;
		double ShownT = 0.0, AirT = 0.0;
		double ViewT = 0.0;                  // the battle time of the view the groups shown now are read from
		bool bSmooth = true;                 // (SetSmooth)
		bool bBoxKeep = true;                // (SetBoxKeep)
		bool bTightBox = false;              // (SetTightBox)
		bool bBoxClose = false;              // (SetBoxClose)
		bool bStragFall = false;             // (SetStragFall)
		bool bEngineOut = false;             // (SetEngineOut)
		bool bEngineSpent = false;           // (SetEngineSpent)
		bool bBail = false;                  // (SetBail)
		Vec BailWind = Vec(3.0, -2.0, 0.0);
		bool bShipStruck = false;            // (SetShipStruck)
		/** (SetShipStruck) A dive strike on ships, by its group: how many of its bombs have been let go at each ship, the
		 * air time its first came down (-1: none yet) and that a hit no bomb was left to carry was last shown. */
		struct DiveStrike
		{
			std::map<int, int> Gone;
			double FirstDown = -1.0, LooseAt = -1e9;
		};
		std::map<int, DiveStrike> DiveStrikes;
		/** (SetShipStruck) A box of level bombers over ships: the ship each of its aircraft lays her stick on, and how far
		 * from where it would come down (none: the box's own). */
		struct LevelAim
		{
			int Ship = -1;
			Vec Move;
		};
		struct LevelStrike
		{
			LevelAim Box;
			std::map<int, LevelAim> Own;
		};
		std::map<int, LevelStrike> LevelStrikes;
		/** (SetShipStruck) A torpedo strike's ships, by its group: each one's turn to be struck, and the hits it has had. */
		std::map<int, std::map<int, std::pair<int, int>>> TorpedoTurns;
		int LeadLets = -1;                   // the box whose lead is letting his stick go now, the others' moments not yet given
		bool bEscortOver = false;            // (SetEscortOver)
		bool bHitRun = false;                // (SetHitRun)
		bool bGoHome = false;                // (SetGoHome)
		bool bFallLooks = false;             // (SetFallLooks)
		bool bFlakHits = false;              // (SetFlakHits)
		bool bNoStall = false;               // (SetNoStall)
		bool bBoxApart = false;             // (SetBoxApart)
		bool bCrashes = false;              // (SetCrashes)
		bool bPassFire = false;             // (SetPassFire)
		std::map<int, Meeting> Meetings;    // (by the falling one's Fid)
		/** (SetCrashes, SetBail) One of the crew of a bomber cut in two: still in what is left of her till she has fallen clear
		 * of the fire (LetClear). */
		struct Aboard
		{
			Thing Him;
			double Since = 0.0, When = 0.0; // (air time: when he would have been thrown out of her, and when he is out)
		};
		std::vector<Aboard> Aboards;
		mutable bool bGhost = false;        // (FallPath: a copy flown on, nothing of it seen or counted)
		mutable std::map<std::pair<int, int>, std::pair<double, double>> StrikeEase; // (StrikesEasily: by loss and aircraft, when asked and what it takes)
		struct FallWay { double T = -1e9; std::vector<Vec> Way; };
		std::map<int, FallWay> FallWays;    // (WatchFallers: each one going down, its way from T, WatchStep apart)
		double WatchedAt = -1e9;            // (and when it last looked)
		bool bGunTrue = false;              // (SetGunTrue)
		bool bPressOn = false;              // (SetPressOn)
		/** (SetPressOn) A box flown away from the battle's own place for it: the group as drawn (its place, height and
		 * heading), its way, and how far that place is from the battle's. Laid once a frame, only for boxes on their lead
		 * after their bombs: empty with the row off, and before any box has bombed. */
		struct FlownBox
		{
			Group As;
			Vec Vel, Off;
		};
		std::map<int, FlownBox> Flown;
		bool bGunsTurn = false;             // (SetGunsTurn)
		void TellGunLines(const Craft& C, PlaneOut& P) const;
		bool bShipFlak = false;             // (SetShipFlak)
		bool bFlakField = false;            // (SetFlakField)
		std::map<int, AirFlakField::Guns> FieldGuns; // (by box, from the first heavy flak the battle tells on it)
		std::deque<double> FieldHangs;      // when each burst that still hangs was laid (AirT)
		int FieldLaid = 0, FieldHung = 0;
		long PilotSteps = 0;                 // the pilots' steps flown so far (Craft::PlaceStep)
		bool bGunLine = true;                // (SetGunLine: on for everyone, a fault mended; off only in a test)
		/** (SetGunLine) The bursts a gunner handed back, a friend in his line: their Moments, ended so, do not keep the
		 * fighter from his box's other windows as a fighter lost lately does (GiveGunners). Empty with the row off. */
		std::set<int> LineHanded;
		bool bBombRun = false;               // (SetBombRun)
		/** How far ahead of the battle time shown the formations' velocities are read (GroupVelocity): PathSpan where
		 * the views in hand reach that far (a live raid's always do: its rules run a battle second ahead), less where a
		 * recording's next view has yet to come, and never moved faster than the clock, so that a view's coming is
		 * never a jump. */
		double PathLead = 0.0;
		bool PathAt(int GroupId, double T, Vec& OutAt, double& OutT) const;
		/** The strike (StrikeOn), and what holds it this frame: bombs and torpedoes in the air, bombers with doors open on
		 * their run or a stick still to go, dive bombers over, down or pulling out, torpedo planes on their run in, ship
		 * hits still to be shown. */
		bool bStrikeOn = false;
		int StrikeBombs = 0, StrikeBays = 0, StrikeDives = 0, StrikeTorpedo = 0, StrikeHits = 0;
		void StrikeNow();
		bool bEnded = false;                 // the battle's end has been told: nothing is held back any longer
		bool bFlownOn = false;               // (FlyOn) past the rules' last view: they fly home, and nobody fires any more
		/** The fighter pilots' picture, made once a frame (Brief): the fighters after each group, and after each
		 * aircraft; how many of each group are in the air, and how many it still has. */
		std::map<int, std::vector<int>> Hunters, Chasers;
		/** Losses the battle has counted and the scene has yet to show, by (the group that lost one, the group whose
		 * guns brought it down): the pilots of that group answer them (the nearest goes in now; see Brief). */
		std::map<std::pair<int, int>, int> Due;
		std::set<std::pair<int, int>> DueStrag; // (and the stragglers among them: the group, the straggler's id)
		/** All that fighters' guns did which the scene has yet to show, losses, hits survived and bombers shot out of
		 * their box alike, by (the group it was done to, the group whose guns did it). */
		std::map<std::pair<int, int>, int> DueAll;
		std::map<int, int> Aloft, Alive;
		bool bStarted = false;
		int NextKey = 1;
		Checks Check;

		void Interpolate();
		void Play(const Event& E);
		void Release(const Event& E, int Victim = -1, const Vec* Spot = nullptr, bool bMayWait = true);
		/** (SetPassFire) One marked to fall that was not the one that fell: its mark comes off, and guns fire about it again. */
		void Spared(int Key);
		void Reconcile(const Group& G, Band& B);
		Craft& Make(const Group& G, const Vec& At, double Hdg, double Spd, Role Doing);
		Vec SlotPlace(const Group& G, int Slot) const;
		// (a night raid: AirShowNight.inl)
		void DarkEased(Craft& C, const Group* G, double Dt);
		void NightPlace(const Craft& C, const Group& G, Cmd& K) const;
		double NightClear(const Craft& C) const;
		void Corkscrew(const Craft& C, const Group& G, Vec& To, Vec& ToVel) const;
		void NightDrop(const Group& G, const std::vector<int>& Keys);
		bool NightHome(Craft& C, const Group& G, Band& B, double Dt);
		void DriftToFlares(Thing& Bomb, const Craft& C) const;
		double NightRun(const Group& G) const;
		std::vector<Marker> FlaresDown;
		/** The tight combat box (SetTightBox) keeps this group's bombers each in her own place (Reconcile); and the first
		 * place none of its flying holds (Asking's own not counted). */
		bool TightKept(const Group& G) const;
		int FreeSlot(int GroupId, const Craft* Asking = nullptr, int From = 0) const;
		/** One of the group's bombers falling out of her tight box still drops back through it level (Craft::bStragOut). */
		bool StragInBox(int GroupId) const;
		/** (SetBoxClose) One of the group's stragglers still where a bomber joining its tight box or moving up in it comes:
		 * in it, or behind it within its width and not yet a stack under its lowest flight. */
		bool StragNear(const Group& G, bool bInBox = true) const;
		/** (the tight combat box) One of the group's bombers flying her place out of its lane (across or in height), on
		 * her way to it: a wingman moved up to lead her flight. */
		bool LaneLeft(const Group& G) const;
		/** (the tight combat box) One of the group's bombers out of her place, joining it or falling out of it, at the
		 * height of the lane of its place Slot (within LaneBusyM) and within LaneBusyNear metres level of where one made
		 * for it would come up: no other is made for it yet. Each flight's height is its own, so one joining comes up her
		 * lane level only with her own flight. */
		bool LaneBusy(const Group& G, int Slot, double Behind = 250.0) const;
		/** (SetBoxClose) The tight box's gaps closed up (Reconcile, after its places are kept): the deputy into the lead's
		 * place, and the rearmost into the foremost gap, one at a time. */
		void CloseUp(const Group& G, Band& B, bool bAirborne);
		/** (SetEscortOver) A sweeping escort's place over and ahead of its box, going out to the battle's own place for it
		 * as the enemy's fighters come near (false: not a sweep, or no box). */
		bool SweepStation(const Craft& C, const Group& G, Vec& To, Vec& ToVel) const;
		/** Where one joining a tight box (SetTightBox) makes for: her own place once she is in her lane behind it, else
		 * back behind its last row first, and there while bHold (its rally turn); bInLane says which. Off, or not
		 * joining, Place. */
		Vec TightJoin(const Craft& C, const Group& G, const Vec& Place, bool& bInLane, bool bHold = false) const;
		/** A bomber's place in her box this step, flying smooth (SetSmooth): Want's, ahead, right and up of the box's
		 * middle (Mid) along its heading (Face), or on her way to it when it has moved, its own velocity added to ToVel.
		 * Ahead is how fast it may go ahead or back (metres an air second) and AheadPull how quickly it may change
		 * that speed (a second); Across and AcrossPull the same across; up, SlotCloseMost and SlotPull. */
		Vec PlaceWant(Craft& C, const Vec& Mid, double Face, const Vec& Want, bool bStrag, double Ahead, double AheadPull, double Across, double AcrossPull, double Dt, Vec& ToVel);
		Vec GroupVelocity(int GroupId) const;
		Vec PathVelocity(int GroupId) const; // (as the views have it, the battle's own height with it)
		Cmd Steer(const Craft& C, const Vec& To, const Vec& ToVel, double Gain, double SpeedLow, double SpeedHigh) const;
		Cmd Toward(const Craft& C, const Vec& To, double Speed) const;
		double ClimbMost(const Craft& C) const;
		void Fly(Craft& C, const Cmd& K, double Dt, bool bCheck);
		/** The tight combat box (SetTightBox): a fighter on a line through a bomber of one, within ClearAheadT, pulls
		 * his nose over or under her by ClearMissM (Fly). Off, never called. */
		void ClearOfBox(const Craft& C, Cmd& K) const;
		void Pilot(Craft& C, double Dt);
		void FlyPlace(Craft& C, double Dt); // (one step of her own pilot's; Pilot, before SetCrashes)
		bool Fights(const Group& G, int Id) const;
		/** (SetPassFire) He is on a pass at a box, or breaking from it: he flies it out, whatever box his group is on now. */
		bool FliesOut(const Craft& C) const;
		// The fighter pilots (AirShow.cpp, the pilots' section).
		/** Once a frame, before the pilots fly: pairs made up, the beat read, each pair given its enemy group, the
		 * escorts' guards and the pairs with empty guns named. */
		void Brief();
		/** A group's pairs (or vics) as they stand: who leads, who flies whose wing, which pair leads its four. */
		void PairUp(const Group& G);
		/** Each pair its enemy group, by how hard the group fires on each. */
		void ShareOut(const Group& G, Band& B);
		/** An enemy group a fighter group's leaders are shared out to: how hard the group fires on it, the leaders wanted
		 * on it and those it has. */
		struct SharedFoe
		{
			int Id = -1;
			double Rate = 0.0;
			int Want = 0, Have = 0;
		};
		void ShareAmong(std::vector<SharedFoe>& Marks, const std::vector<Craft*>& Leaders);
		/** (SetPressOn) The enemy's bombers a fighter group has about it within so many metres over the ground, its marks
		 * among them or not: each with the height it is drawn at. */
		std::vector<std::pair<int, double>> BoxesBy(const Group& G, double Within) const;
		/** (SetPressOn) Its leaders parted between bombers far apart in height, for good: LowWant of them down. */
		void PartLevels(const std::vector<Craft*>& Leaders, int LowWant, double LowAlt);
		/** (SetPressOn) A patrol closing on a raid with bombers far below it: half of it starts down before they meet. */
		void PartEarly(const Group& G, Band& B);
		/** An escort's pairs kept by its box. */
		void SetGuards(const Group& G);
		/** The pairs whose guns are empty. */
		void SetSpent(const Group& G);
		void StandDown(Craft& C);
		/** A fighter in his group's fight, this step. False: he has nobody to fight here, and flies his place in the
		 * formation. */
		bool PilotFight(Craft& C, const Group& G, double Dt);
		void LookBehind(Craft& C);
		bool Evading(Craft& C, const Group& G, double Dt);
		/** In a scissors with the enemy who overshot him (or whom he overshot), this step. */
		bool Scissoring(Craft& C, const Group& G, double Dt);
		/** Breaking from an enemy or in a scissors with one: not to be taken off it, and no threat to anyone else. */
		static bool Dodging(const Craft& C) { return C.Step == Phase::Evade || C.Step == Phase::Scissor; }
		bool Covering(Craft& C, const Group& G, Craft* Mate, double Dt);
		/** Going in on a box whose gunners the battle has counted one of his group lost to, yet to be shown. */
		bool Pressing(Craft& C, const Group& G);
		void PressOn(Craft& C, const Group& G, const Group& E);
		/** The fighters of a group going in on a box now: all (Within 0), or those to be at its gunners' reach within so many seconds. */
		int GoingIn(int GroupId, int Box, double Within) const;
		/** The next of a fighter group coming into its fight: on a box whose gunners are owed one of them, if there is one. */
		void ComeIn(Craft& C, const Group& G);
		bool Answering(Craft& C, const Group& G, double Dt);
		void FlyAway(Craft& C, const Group& G, Craft* Follow, double Dt);
		void FlyWing(Craft& C, Craft& L, const Group& G, double Dt);
		void WingOn(Craft& C, const Craft& L, double Back, double Wide, double Dt);
		bool FlyGuard(Craft& C, const Group& G, double Dt);
		void FlyPass(Craft& C, const Group& G, const Group& E, double Dt);
		/** (SetHitRun) A pass at a box of bombers in the air, hit and run (AirShowHitRun.inl): perch, run, break, away,
		 * round the flank and back to the perch. */
		void FlyHitRun(Craft& C, const Group& G, const Group& E, double Dt);
		/** Where his aim passes a bomber by, from her lead (AirShowHitRun.inl). */
		Vec PassBy(const Craft& C, const Craft& T, double Dist) const;
		/** Where a hit-and-run pass is flown from about the box, out of its gunners' reach. */
		Vec HitPerch(const Craft& C, const std::string& Pass, const Vec& Box, const Vec& Fb, const Vec& Rb) const;
		/** Not through another aircraft: his command pushed down or pulled up past any of the box or of its hunters that
		 * his way would bring within their half spans and 15 m in the next 2.5 s. True: it did. */
		bool HitClear(const Craft& C, Cmd& K, int Box) const;
		/** (SetGoHome) A pair with its guns empty on its way home, out of the fight and out of sight. */
		void FlyHomeward(Craft& C, const Group& G, Craft* Follow, double Dt);
		bool FlyDuel(Craft& C, const Group& G, const Group& E, double Dt);
		void TailChase(Craft& C, Craft& T, const Group& G, double Dt);
		void BoomZoom(Craft& C, Craft& T, const Group& G, double Dt);
		void StartRun(Craft& C, const Group& G, const Group& E, const std::string& Pass);
		bool MayGo(const Craft& C, const Wave& W, const Craft* FourLead, double Eta) const;
		int MarkBomber(const Craft& C, const Group& E, const std::string& Pass);
		Craft* PickFoe(Craft& C, const Group& G, const Group& E, const Vec& Middle);
		std::string PassOn(const Group& G, int Box);
		Vec PerchOf(const Craft& C, const std::string& Pass, const Vec& Box, const Vec& Fb, const Vec& Rb) const;
		double EtaTo(const Craft& C, const Vec& To, const Vec& ToVel, double Range) const;
		/** His guns: a burst when his nose is on the lead inside Range, within Most of it. */
		void Squeeze(Craft& C, Craft& T, const Group& G, double Range, double Most, double Lo, double Hi, double Dt);
		/** Not into the ground: a command eased level, or up, by how low he is and how fast he is coming down. */
		void MindGround(const Craft& C, Cmd& K, double Least = 220.0) const;
		/** A fighter after a torpedo plane flying under 300 m over the sea: her height over it (0: not so). */
		double Chasing(const Craft& C) const;
		/** The highest ground or sea under an aircraft and on its way over the next 3 s (high ground coming up). */
		double FloorAhead(const Craft& C) const;
		/** An escort's station by its role, as the record has it (the raids answer's Part 3.4; the audit's 4.6), drawn from
		 * its bombers' place (the battle's own place for the escort is kept for the fight's reckoning): close, 600 to
		 * 1,200 m over them, its fours split over both flanks about 900 m out, S-turns either side of their track in legs
		 * of 25 to 30 s; top, 1,500 to 3,000 m over, a little behind, legs of 40 to 60 s. False for a sweep (flown where
		 * the battle has it, ahead) and a group with no role or no bombers. */
		bool EscortStation(const Craft& C, const Group& G, Vec& To, Vec& ToVel) const;
		/** The close escort's and top cover's numbers: metres over the bombers and out on a flank, the weave's swing
		 * either side and the air seconds of a leg. */
		double CloseOverM = 900.0, CloseOutM = 900.0, CloseSwingM = 550.0, CloseLegS = 27.5;
		double TopOverM = 2000.0, TopOutM = 600.0, TopSwingM = 900.0, TopLegS = 50.0;
		void Ease(const Craft& C, Cmd& K, double Most) const;
		/** A command sharpened for the last of a firing pass: his nose on to the aim as hard as his aircraft turns. */
		void Bear(const Craft& C, Cmd& K) const;
		void FightSpeed(const Craft& C);
		/** A fighter of that group is on his run at one of them and about to fire. */
		bool Inbound(const Event& E) const;
		/** A fighter the battle gave a box's gunners, its wait run out, with one of its group coming into their reach. */
		bool AwaitsGunners(const Held& H) const;
		int DueOn(int Victim, int By) const;
		int DueAllOn(int Victim, int By) const;
		int RunsOn(int Box, int By) const;
		void PilotDive(Craft& C, const Group& G, double Dt);
		/** A torpedo plane's run in at wave-top, her drop at her type's own speed, and her break-away low and straight on
		 * past the ships (the audit's 4.5). */
		void PilotTorpedo(Craft& C, const Group& G, double Dt);
		/** The heights drawn (the audit's 4.5 and 4.12; the design director's ruling of 22 November, 05:00Z): a
		 * torpedo group let down by its distance from the target, about 450 m by the time its fight starts (or 25 km
		 * out), 150 m at 10 km and wave-top, TorpedoLowM, from 3 km; a level or dive group at its kind's true height
		 * (TrueBand); dive and torpedo groups low after their attack and never back up; an escort kept on its bombers'
		 * as the battle has it. Each frame, after Interpolate, on the groups shown. */
		void Heights();
		/** A bomber group's true height by its kind, metres over the sea, as the record has it (the design director's
		 * table): In, the height it comes in at; From, the height a dive bomber goes over from (0: the battle's own
		 * band is kept). The Kate's level bombing at Pearl Harbor about 3,000 m; the Val in at about 4,000 m and over
		 * from it; the Dauntless in at 4,900 to 6,400 m (5,600) and over from about 4,500 m. The B-17's 7,900 to 8,700 m
		 * waits on the flak: the battle names Bremen's guns by kind (place.flakGuns), and no heavy gun the count has
		 * reaches that high, so her band is kept until the design director rules (NOTES.md). */
		static void TrueBand(const Group& G, double& In, double& From);
		std::map<int, double> DrawnOver; // a torpedo group's height drawn over the ground or the sea
		std::map<int, double> DrawnRate; // and how fast it is changing, metres an air second (GroupVelocity)
		std::set<int> Fought;          // torpedo groups whose fight has begun
		std::map<int, double> DroppedAt; // the air time a torpedo group's drop began
		double DrawnAt = -1.0;
		/** The type's own speed at the drop, metres a second: the Devastator's Mark 13 at about 100 knots, the Kate's
		 * Type 91 at about 140 (the plan's 45 to 57 and 51 to 82). */
		static double TorpedoSpeed(const std::string& Model);
		const Ship* NearestShip(double X, double Y) const;
		void PilotFall(Craft& C, double Dt);
		/** (SetBoxApart) A falling bomber eased out of the way of every bomber still flying that her fall, as she is
		 * moving now (V), would bring her within ApartM of in the next ApartLookS air seconds. */
		void FallAside(Craft& C, const Vec& V, double Dt);
		// (SetCrashes; AirShowCrash.inl)
		/** Where one falling will be each Step from now, N of them and where it is: PilotFall's own laws flown on a copy of
		 * it, without what pushes it aside, down to 40 m over the ground. */
		std::vector<Vec> FallPath(const Craft& F, double Step, int N) const;
		/** The bomber of box Box that F, on Way (FallPath, WayStep apart) from now, comes nearest to meeting no sooner than
		 * Soonest air seconds on: laid in M, and how hard its way must be bent for it (m/s2; 1e9 none).
		 * bLay: M is to be flown; a fighter's then is laid where it comes at her fuselage before her wing, if one is. */
		double EasiestMeeting(const Craft& F, const std::vector<Vec>& Way, int Box, double Soonest, Meeting& M, bool bLay = false) const;
		/** C as it would be were the loss E its own, for EasiestMeeting before anyone is picked to fall. */
		Craft AsFalling(const Craft& C, const Event& E) const;
		/** How hard C's way would have to be bent, were it to go down by loss E Lead air seconds on, for it to meet a bomber of
		 * the box it strikes (m/s2; kept a quarter of a second), and the most that may be. */
		double StrikesEasily(const Event& E, const Craft& C, double Lead) const;
		double PullMost(const Craft& C) const { return C.bFighter ? MeetPullFtr : MeetPullMost; }
		/** And the most that is still flown, once it falls. */
		double BendMost(const Craft& C) const { return (C.bFighter ? 1.6 : 2.1) * PullMost(C); }
		/** How C was turning a moment ago, m/s2 (CarryA). */
		static Vec CarryOf(const Craft& C);
		/** Whether an event is the loss of one that is to strike a bomber on its way down, and she is to be seen struck. */
		bool Strikes(const Event& E) const;
		/** Whether a loss of Unit's waits to be shown that is to strike a bomber of Box. */
		bool StrikesOwed(int Unit, int Box) const;
		/** Whether any of its group could now. */
		bool AnyStrikes(const Event& E) const;
		/** The air seconds from now until the bomber E strikes is lost, as the battle has it. */
		double StruckIn(const Event& E) const { return (E.T - ShownT) * Scale + E.StrikesAt + 0.6; }
		/** C has just begun to fall by loss E: its way laid to the bomber it strikes, if it can meet one. */
		void LayMeeting(Craft& C, const Event& E);
		/** (SetBail) Nobody is seen to jump into a collision: he whose aircraft comes down at another is out before they meet, or
		 * stays till well after; the crew of one that is struck stay till she has fallen clear, those of one cut in two too. */
		void JumpBefore(const Meeting& M);
		void JumpAfter(Craft& C);
		void LetClear(double Dt);
		/** Its way down bent to its meeting for Dt, and what a blow gave it dying away. */
		void BendToMeet(Craft& C, double Dt);
		/** After each step: the biggest piece of one blown apart bent to its meeting, and whoever touches, met. */
		void MeetNow(double Dt);
		/** Two that touch going through one another for Dt: what gives on each, by what they weigh, how fast the one goes past
		 * the other and how strong the parts are that meet; her loss shown as the first of hers goes. */
		void Grind(int Fid, Meeting& M, double Dt);
		/** The biggest piece of one blown apart strikes her: the same sum at once. */
		void MeetPiece(int Fid, Meeting& M, const Thing& P, const Vec& Where);
		/** Her loss shown: by which part of her went (a wing, parting at a share At of her span; her fuselage; nothing). */
		bool LoseHer(int Fid, Meeting& M, int Zone_, double At, const Vec& Where, const Vec& Blow);
		/** A wing or the tail torn off one that is going down. */
		void TearOff(Craft& C, int Zone_, double At, const Vec& V, const Vec& Where);
		void Scraps(const Craft& Of, const Vec& Where, const Vec& Way, int N);
		/** How one going down moves, with what pushes it about. */
		Vec FallVelocity(const Craft& C) const;
		Hulk HulkAs(const Craft& C) const;
		/** Another bomber of the box found for one whose own is gone; false where there is none. */
		bool LayAgain(Meeting& M, const Craft& C);
		static constexpr double WayStep = 0.1, WatchStep = 0.25;
		/** A meeting over without the two having met, or with no bomber left to strike: her loss shown as it can be. */
		void ReleaseUnmet(const Held& H);
		/** Whether C is the one laid to be struck, and by which. */
		const Meeting* StruckNext(int Key) const;
		/** How far apart two airframes are, metres: the nearest of each one's fuselage and wing to the other's, less
		 * their thickness; and where between them. */
		static double AirframesApart(const Craft& A, const Vec& Pa, const Craft& B, const Vec& Pb, Vec& Between);
		/** Who sees one coming down at her, once a frame; the way she goes from it; and flying it, on top of her place. */
		void WatchFallers();
		void PickDodge(Craft& C, const Craft& F, const std::vector<Vec>& Way, double Since);
		void FlyDodge(Craft& C, double Dt);
		/** Her way aside on her as she is drawn (Way 1), or taken off again for her own pilot to fly her place (-1). */
		static void WearDodge(Craft& C, double Way);
		/** (SetBoxApart) How far an aircraft's airframe reaches from her middle along E (a metre long, the board's axes),
		 * from her attitude: half her length, span and height along it. */
		static double ApartReach(const Craft& Q, const Vec& E);
		/** (SetBoxApart) A straggler's place To kept out of the way of every bomber of her side flying (her place, or
		 * closing up to it) and of every straggler who fell out before her. */
		Vec StragAside(const Craft& C, const Vec& To) const;
		/** (SetBoxApart) A straggler's eased place (Place, going at PlaceVel) given way to those StragAside keeps her
		 * place from, before she comes within StragApartM of one in StragLookS: the speed to add to her place. */
		Vec StragGiveWay(const Craft& C, const Vec& Place, const Vec& PlaceVel) const;
		/** (SetBoxApart) A bomber flying off her place (joining her box or moving up in it, on her dive or her torpedo run
		 * and away from it, going home) her way K given aside of every bomber she would come within AsideApartM of in
		 * AsideLookS, as the two are going now. */
		void FlyAside(Craft& C, Cmd& K, double Dt);
		void PilotGround(Craft& C, const Group& G, double Dt);
		void FireGuns(double Dt);
		// The gunnery (AirShow.cpp, "The gunnery").
		/** Each aircraft's velocity and acceleration measured, once a frame. */
		void TrackAll();
		/** Where Q's middle will be T seconds on, flying as it is now. */
		Vec PlaceIn(const Craft& Q, double T) const;
		/** A world vector in Q's own frame (X forward, Y right, Z up), and back. */
		Vec ToOwn(const Craft& Q, const Vec& W) const;
		Vec FromOwn(const Craft& Q, const Vec& L) const;
		Flight FlightOf(const std::string& Kind) const;
		/** The way a round must leave B to meet Spot of Q's own frame, Q flying on as it is; false if it cannot within
		 * a tracer's life. */
		bool Solve(const Barrel& B, const Craft& Q, const Vec& Spot, Vec& Way, double& Tof) const;
		/** A round's nearest pass by Q, leaving B along Way. */
		Nearest PassOf(const Barrel& B, const Vec& Way, const Craft& Q) const;
		/** The same by a thing now At, moving at Vel, that changing by Acc a second and that by Jerk. */
		Nearest PassBy(const Barrel& B, const Vec& Way, const Vec& At, const Vec& Vel, const Vec& Acc, const Vec& Jerk) const;
		/** How far an aircraft's middle may be, T seconds on, from where its flight now tells: little for a bomber in
		 * her box, most for a fighter in a fight, who may break any way at any moment. */
		double DriftOf(const Craft& Q, double T) const;
		/** How far over it may have rolled by then from how it lies now (the sine of the angle): its wing tips sweep up
		 * and down by that share of their distance out. */
		double RollOf(const Craft& Q, double T) const;
		/** One going down: where its middle is and how that moves (a spin's middle line, which comes down steadily
		 * while the aircraft winds round it), and how far from there it may be found. */
		void FallOf(const Craft& Q, Vec& At, Vec& Vel, Vec& Acc, double& Room) const;
		/** The first aircraft a round leaving B along Way comes within Margin (and Spread a metre flown) of, But left
		 * out of the reckoning (the one the rounds are for: its own course tells where they come to it). Unsure: the
		 * share of what each aircraft may yet do (DriftOf, RollOf) kept clear of as well: none for rounds laid true,
		 * all of it for a miss, which must be sure to miss. One going down, or due to before the rounds are by, is a ball
		 * kept clear of: there is no telling how it will lie. */
		Met Meets(const Barrel& B, const Vec& Way, double Margin, double Spread, int But = 0, double Unsure = 0.0) const;
		/** Whether an aircraft going down will be passing so close to a place T seconds on that no strike could be
		 * drawn there (Masked, then); But: the one the strike is for. */
		bool Shadowed(const Vec& Place, double T, int But) const;
		/** Some gun's rounds drawn in the last few air seconds have yet to pass within Room metres of an aircraft made
		 * now at Place, flying on at Vel (RoundsOut, each round's straight way from its muzzle). A model is never made
		 * there (Reconcile): rounds already on their way would be drawn through it. */
		bool InStream(const Vec& Place, const Vec& Vel, double Room, bool bSlowed = false) const;
		/** Each Gun effect sent, for InStream: the air time, the muzzle, the rounds' velocity (the muzzle's and the
		 * aircraft's) and their life; kept 3 air s. With bSlowed (the tight combat box's replacements), each round as the kit
		 * flies it instead: its drag and gravity (Drag, Drop) to where it ends or burns out (Flies). */
		struct RoundOut
		{
			double T = 0.0;
			Vec From, Vel;
			double Life = 0.0;
			double Drag = 0.36, Drop = 9.81, Flies = 1.2;
		};
		std::deque<RoundOut> RoundsOut;
		/** What a bomber is drawn lifted by at an air time, her load just gone (Advance): rounds are sent to where
		 * she is drawn. */
		double LiftAt(const Craft& C, double At) const;
		/** The flight ahead of an aircraft rounds are to be sent to: flying on by the command it last flew, frame by
		 * frame of FrameDt air seconds, For seconds on. Fly holds it to that until the rounds have landed (HeldTo). */
		Course CourseOf(const Craft& Q, double FrameDt, double For);
		/** A world place in the own frame of the aircraft on a course, T seconds on: as the picture will have it,
		 * standing between two frames' places with the later frame's axes. */
		Vec OwnOn(const Course& Co, double T, const Vec& World) const;
		/** The way a round must leave B to meet Spot of the own frame of the aircraft on a course; false if it cannot
		 * within a tracer's life. */
		bool SolveOn(const Barrel& B, const Course& Co, const Vec& Spot, Vec& Way, double& Tof) const;
		/** Seconds to where a round leaving B along Way first comes into the airframe of the aircraft on a course,
		 * looked for about About seconds on (under 0: it passes it by). */
		double EntryOf(const Barrel& B, const Vec& Way, const Course& Co, const Shape& S, double About) const;
		/** A stream to miss Q: where in Q's own frame to lay it instead, if along Way it would pass within Keep of
		 * Q's airframe: the nearest way out, past the airframe's edge on the side it already errs to. False: it is
		 * clear of Q as it is. Rolled: the share of what Q may yet roll (RollOf) its wings are given room for. */
		bool WideOf(const Barrel& B, const Vec& Way, const Craft& Q, double Keep, double Rolled, Vec& Spot) const;
		/** Seconds of flight to where a round meets the ground or the sea (0: it does not, in its life). */
		double ToGround(const Barrel& B, const Vec& Way) const;
		/** Where on an aircraft the battle has a loss or a hit strike it (its own frame), where the run of strikes
		 * begins, and what the rounds find there. */
		void SpotOf(const Craft& V, const Event& E, Vec& Spot, Vec& From, std::string& Part) const;
		/** The box whose gunners an event is laid to (-1: a fighter group's guns, or none). */
		int BoxOf(const Event& E) const;
		/** Whether an event is one a burst must carry: a loss, a hit or a straggler made by a fighter group's guns or a
		 * box's gunners. */
		bool ForGuns(const Event& E) const;
		/** A held event that a burst from By (a fighter group; Box: a bomber box's gunners) on V would show: its place
		 * in Later, or -1. */
		int Wanted(int By, int Box, const Craft& V) const;
		/** That held event taken up by a burst: out of Later, into Booked. */
		int Book(int LaterAt, Craft& Shooter, Craft& Victim, int Mount, const std::string& Station, const Vec& StationAt);
		Shot* ShotOf(int Id);
		/** The burst a fighter (Mount -1) or a gunner's mount is carrying now. */
		Shot* Carrying(int Shooter, int Mount);
		/** A strike sent while a burst is on: it lands a time of flight later. */
		void SendStrike(Shot& S, double Tof, const std::string& Kind, const Vec& In, const Vec& World);
		bool Sure(const Craft& Q, double Tof) const;
		bool NoseGun(const Craft& C, Barrel& B) const;
		/** The aircraft a fighter's guns can be laid on now, of those a hit the battle counted at his group's guns is
		 * waiting to be shown on: of Unit inside Range; with bAny, of any other unit too, inside the range he would
		 * open at on its kind. Within: how far off his nose the lay may be. */
		Craft* Mark(const Craft& C, const Barrel& B, int Unit, double Range, double Within, bool bAny, int& LaterAt, Vec& Way, double& Tof);
		/** Which of the waiting events a fighter's burst on that aircraft carries: the one wanted (At), or a hit
		 * survived that goes before a loss. */
		int HitFirst(int By, const Craft& V, int At) const;
		/** He holds his sight on the aircraft his burst carries a hit on, and for the burst after it that brings it down. */
		bool KeepsSight(Craft& C, double Dt);
		void FineAim(Craft& C, const Vec& Way, double Dt);
		/** Where on the victim the strike sent now lands: the run walks from the first place to the battle's. */
		Vec WalkOf(const Shot& S) const;
		/** The strikes that land this frame. */
		void LandStrikes();
		/** Whether a strike there would be drawn on, or by, an aircraft already going down. */
		bool Masked(const Vec& At) const;
		bool MaskedBut(const Vec& At, int Own) const;
		/** The damage of the bursts that have struck: the fall, the mark, the bomber out of its box. */
		void BeginDamage();
		void Unbook(Shot& S, bool bHoldAgain);
		Moment* MomentOf(int Id);
		/** A bomber's mounts, one gunner to an opening (worked out once for each loadout and model: MountsKept). */
		const std::vector<MountAt>& MountsOf(const Craft& C, const Loadout& L) const;
		/** MountsOf's answers, by loadout and model (an aircraft's shape is its model's, Fit); SetLoadout empties it. */
		mutable std::map<std::pair<const Loadout*, std::pair<std::string, bool>>, std::vector<MountAt>> MountsKept;
		/** What the battle laid to a box's gunners, yet to be shown: each given to the gunner who is to carry it, as the
		 * fighter comes in. */
		void GiveGunners();
		/** Whether a mount bears on Foe: inside its arc and its reach, the line clear of its own aircraft. */
		bool Bears(const Craft& C, const MountAt& M, const Loadout& L, const Craft& Foe, double Past = 0.0) const;
		/** Bears, but for how far off: whether what lies Rel of her is in the mount's arc, and his line there clear of her. */
		bool InArc(const Craft& C, const MountAt& M, const Vec& Rel, double Past = 0.0) const;
		/** Whether a line out of a window (its own frame) clears its own fuselage, fin and wings; with Dt, as she will
		 * lie that many seconds on as well, rolling and turning as she is. */
		static bool OwnClear(const Craft& C, const Vec& Station, const Vec& Way, double Dt = 0.0);
		/** (SetGunLine) The first friend of C's (an aircraft of her side, any but her) that a round leaving B along Way
		 * passes within GunLineM metres of the reach of (half her span or her length, the larger; one going down, with
		 * the room its fall may take), in its first For seconds of flight, each flying on as it flies: its key, 0 for
		 * none. */
		int FriendInLine(const Craft& C, const Barrel& B, const Vec& Way, double For) const;
		/** A held event shown without its burst (no gun came to bear in time): on one a burst of those guns struck a
		 * little while ago, if there is one. */
		void ReleaseUnstruck(const Held& H);
		/** A flak shell bursts close by an aircraft and its splinters go into it where the battle has it hit (a hit
		 * survived, or a bomber's engine knocked out): told to LandStray, which draws them. */
		void FlakOn(const Craft& C, const Event& E);
		/** The strikes no booked burst makes, once the aircraft have flown the frame: the rounds that come down on the
		 * ground or the sea this frame, and flak's splinters on the aircraft it hit. */
		void LandStray();
		void FlakRound(double Dt);
		/** (SetFlakField) The batteries round a target on land, this frame. */
		void FlakField(double Dt);
		/** The ships' anti-aircraft guns this frame (ShipGuns.cpp): the light guns' streams at the raiders in their reach,
		 * the heavy guns' rounds bursting where the raiders were going to be, a few rounds striking home. With no air
		 * time passing (Dt 0), every stream stopped. */
		void ShipFire(double Dt);
		/** A plane the battle says flak brought down: under the nearest ship's light guns, their streams on it and its
		 * hits seen as it goes; else the one heavy burst laid on it, as before. */
		void FlakKill(const Craft& C, const Event& E);
		/** The ships' gun crews and their directors (ShipGuns::Gunnery), with their own dice, so the rest of the show
		 * plays as it did. */
		ShipGuns::Gunnery Gunners;
		std::set<int> ShipsAfloat, ShipsDown; // ships seen afloat; ships whose sinking has been shown
		std::set<int> ShipsHit;               // (Landed) ships a hit has been shown on
		int BombsDown = 0;                    // (Landed) bombs that have come down
		std::set<std::pair<int, int>> StragsUnshown; // (group, straggler) counted but never shown falling out (AR1)
		std::vector<ShipGuns::Hull> Hulls() const;
		ShipGuns::Plane PlaneOf(const Craft& C) const;
		void ShotsOut(const std::vector<ShipGuns::Shot>& Fired);
		void SmallThings(double Dt);
		/** (SetBail) When each of a falling aircraft's crew leaves her; those whose moment it is let out, and those climbing
		 * out moved along with her (Moved: the way she goes now; bAll: she is coming apart, whoever is left goes now). */
		void PlanBail(Craft& C, const Event& E);
		void LetOut(Craft& C, const Vec& Moved, double Dt, bool bAll);
		/** (SetBail) How long till a man's canopy is full, let go High over the ground and falling so fast, asked for in Left:
		 * from 30 m up at the least; near the ground he pulls at once. */
		double PullsIn(double High, double Falls, double Left);
		/** (SetBail) Dt of a man's way; false once he is to be seen no more. */
		bool FlyMan(Thing& T, double Dt);
		void StartFall(Craft& C, const Event& E);
		/** A falling aircraft blown apart: the flash, the pieces, the model gone (explode, or a burning one's boom). */
		void BlowApart(Craft& C, bool bFireball, int Most = 6);
		/** A piece of a lost aircraft, falling or fluttering on its own, its trail if it has one. */
		void Piece(const Craft& C, int Slot, const Vec& At, const Vec& Vel, double Size, double Flutter, const char* Trail, double Life = 400.0);
		/** A hit survived (air:hit), and a straggler's fire put out (air:fireout). */
		void HitSurvived(const Event& E, int Victim = -1, const Vec* Spot = nullptr);
		/** Its own trail (and a second dead engine's) laid as Kind from now: TrailStart again on the same key, so the
		 * kit ramps the new kind into the same ribbon with no break in the smoke. */
		void LayTrail(Craft& C, const std::string& Kind);
		/** A dead engine's trail as its state has it: burning, put out (the thin dark streak that stays), or out and
		 * running oil smoke (white glycol first on a liquid-cooled type; a feathered one thinning to the streak). */
		void DeadEngineTrail(Craft& C, bool bFire);
		/** (SetEngineSpent) Its dead engine's trail from From air seconds on: the kit's "spent", thinning to nothing, and
		 * then none. False where a dead engine smokes on as before: the row off, or its only engine, which still turns. */
		bool SpentFrom(Craft& C, double From) const;
		/** Whether it trails smoke, or did until its dead engine had burnt off: a hit that lights a trail goes to another. */
		static bool Smoked(const Craft& C) { return C.TrailKey != 0 || C.bBurntOff; }
		/** (SetEngineSpent) When its windmilling airscrew seizes, air time; 0 or under for one that never does. */
		std::vector<int> DeadSeen(const Craft& C) const;
		double SeizesAt(const Craft& C) const;
		/** (SetEngineOut) Told each time an aircraft's dead engines or their feathering change: when each died, and the
		 * wing drop the newest gives. Nothing with the row off. */
		void EnginesNow(Craft& C);
		/** (SetShipStruck) The ships a dive strike's bombers go at, one for each in the order they go over: those the battle
		 * has it hit first (its events come in the same view, still queued behind its bombs), then the nearest the aim. */
		std::vector<int> DiveMarks(const Event& Bombs, const Vec& Aim, const std::vector<int>& Keys) const;
		/** (SetShipStruck) The held blows of a group on a ship: each hit with the end that follows it, or an end alone. */
		int BlowsHeld(int Unit, int Ship) const;
		/** (SetShipStruck) Bombs of a group in the air that will strike a ship, and divers of it still to let go at her. */
		int BlowsFalling(int Unit, int Ship) const;
		int DiversAt(int Unit, int Ship) const;
		/** (SetShipStruck) Where a dive bomber points to have her bomb come down at To, at the angle she is going down at. */
		Vec DiveAim(const Craft& C, const Vec& To) const;
		/** (SetShipStruck) The ship a dive bomber is after (none: null); whether hers is one of the bombs that strike her, by
		 * the hits still held and her place among those diving on the same ship; and where it comes down, on her or in the
		 * sea beside her. */
		const Ship* DivesOn(const Craft& C) const;
		bool WillStrike(const Craft& C) const;
		Vec ShipPlace(const Craft& C, const Ship& Her, bool bStrikes) const;
		/** (SetShipStruck) A dive bomber's bomb just let go: laid where it is to come down. */
		void LayOnShip(Thing& B, const Craft& C);
		/** (SetShipStruck) A level bomber's bomb just let go over ships: laid where it is to come down (LevelAims, made with
		 * the first of her box's). SticksAt: the bombs of a box still in its bays, at one ship, or at any (-1). */
		void LayOnFleet(Thing& B, const Craft& C);
		void AimLevel(int Unit);
		int SticksAt(int Unit, int Ship) const;
		int StickAboard(const Craft& C) const;
		/** (SetShipStruck) How far P is from a ship's hull (0 on her), and the place on her deck nearest it; P moved out past
		 * the sides of every hull it is on or close beside (Share, 0 to 1: how far out). */
		static double OffHull(const Ship& S, const Vec& P, Vec* Deck = nullptr);
		void ClearOfHulls(Vec& P, double Share) const;
		/** (SetShipStruck) The next blow of a box on a ship handed to another box's stick that can still reach her (HandMps). */
		bool HandBlow(int Unit, int Ship);
		/** (SetShipStruck) The moments of a torpedo strike's hits and ends, one ship after another (Event::After). */
		void SpaceTorpedoes(std::vector<Event>& Events);
		/** (SetShipStruck) The next blow of a group on a ship shown: her hit, and the end that goes with it. */
		bool ShowBlow(int Unit, int Ship);
		/** (SetShipStruck) Each frame: the blows no drawn bomb is left to carry. */
		void LooseBlows();
		/** Her bank as she is drawn, radians: the bank she flies at and, with SetEngineOut, the wing her dead engine
		 * has dropped or her pilot holds up (never while she falls: StartFall takes it into her bank). */
		double BankOf(const Craft& C) const { return BankOf(C, AirT); }
		double BankOf(const Craft& C, double At) const;
		void StopTrails(Craft& C);
		/** Engine N's place (from 1, as the model's engine.N) in its own frame. */
		static Vec EngineOf(const Craft& C, int N);
		/** Where a bomber's gunner wants his gun, from his window at From (the world) on Foe, Near metres off: his own
		 * lead, short of the full one, and his own slow wander about it, wider for a hand-held gun than a power
		 * turret. Mount names the gunner (his aircraft's key * 64 + the mount's first gun), so a twin's guns lie
		 * together. */
		Vec GunWant(const Craft& C, const Vec& From, const Craft& Foe, double Near, const Gun& Row, int Mount) const;
		/** His gun following Want this frame: a little behind it (Lag seconds; 0: held on it) and swinging no faster
		 * than a man or a turret lays one. Way is where it points now; true when he is on it (within 15 degrees) and
		 * can fire. */
		bool LayGun(int Mount, const Vec& Want, const Gun& Row, double Lag, Vec& Way);
		/** The model, its shape and its limits, from its group (as made, or when a view first names its model). */
		void Fit(Craft& C, const Group& G);
		int PickToFall(const Event& E, int Victim = -1);
		void Drop(Craft& C, bool bTorpedo);
		/** The bays and the sticks this frame: doors toward open or shut, and each bomb due out of its bay let go. */
		double RushAt = -1e9; // air seconds: the last falling bomb's rush given
		std::map<int, double> RingT; // air seconds each raiding bomber group has held inside the target ring
		void Bays(double Dt);
		/** Each craft whose stick is due on her lead's lets it go (before Bays, each frame). */
		void DropOnLead();
		/** A level bombing box's lead: its first craft in its place, by slot (null: none in their places). */
		const Craft* BoxLead(int GroupId) const;
		/** With the bomb run's row on (SetBombRun), the bomber at the head of a level box as its bombs are called: of
		 * those in their places (as BoxLead), the one nearest the lead's place, where the battle has the box (SlotPlace's
		 * slot 0), one still closing up to her place too, the lower slot on a tie. His lead when he is flying; when he is
		 * down, the deputy at the head of the box in his place, though the slot he leaves may not yet have gone to her
		 * (null: none in their places). */
		const Craft* BoxHead(int GroupId) const;
		/** A bomber in her place after her box has bombed: its rally turn for home on its lead. False when the box is
		 * not rallying (she keeps her place in the battle's formation as before). */
		bool Rally(Craft& C, const Group& G, Band& B, double Dt);
		/** While a box turns for home on its lead (and keeps on him after): his place, heading and way, for a bomber
		 * falling back behind it; false otherwise (the box's own, as the battle has it). */
		bool RallyFrame(int GroupId, Vec& At, double& Face, Vec& Vel) const;
		/** The tight combat box's own frame: the place its lead's slot (0) has, and its heading. While it turns for home
		 * (RallyFrame) that is the place slot 0 would have on its lead as he flies, wherever in the box he is: RallyFrame's
		 * own is the lead's, and with the box's lead lost he may be a wingman's place 47 m across and 38 m back. Off the
		 * rally, the group's own; the same then as before. In the rally with none of it left flying her place to lead it
		 * (the last fallen out), the frame it last had flown on at its way (Band::KeepZero), never the battle's own,
		 * kilometres off and already turned for home. */
		bool BoxFrame(const Group& G, Vec& Zero, double& Face, Vec& Vel) const;
		/** (SetPressOn) The boxes flown away from the battle's place for them, laid for this frame. */
		void LayFlown();
		/** (SetPressOn) Dive or torpedo bombers after their attack, strewn from the ships home: the most of them together
		 * (within StrewnM of one of them), their middle, heading and way. */
		bool StrewnFrame(const Group& G, Vec& Zero, double& Face, Vec& Vel) const;
		static constexpr double StrewnM = 1500.0;
		/** (SetPressOn) A group as it is drawn, for a fighter flying about it: the group itself with the row off, and
		 * wherever the two are one place. And its velocity so. */
		const Group& AsFlown(const Group& G) const;
		Vec FlownVelocity(int GroupId) const;
		/** (SetPressOn) The box a fighter group's fight is about, where that is drawn away from the battle's place for it:
		 * the box it guards, else the box it is fighting, else the box its enemy guards. Null with the row off, and wherever
		 * the two are one place. And how far the fight is drawn from the battle's place for it. */
		const FlownBox* FlownAbout(const Group& G) const;
		Vec FlownOff(const Group& G) const { const FlownBox* B = FlownAbout(G); return B ? B->Off : Vec(); }
		/** How fast a box's frame turns now (radians an air second): its lead's turn while it turns for home
		 * (RallyFrame), else its heading's between the views either side of now. */
		double BoxTurnRate(int GroupId) const;
		void Leave(Craft& C);
		Vec Local(const Craft& C, const Vec& L) const;
		/** How far a bomber is drawn above her place: her load just gone, she lifts a little. */
		double Lifted(const Craft& C) const;
		Vec Velocity(const Craft& C) const;
		double GroundAt(double X, double Y) const;
		/** The highest of a harbour's works within Far metres ahead of a place (Works). */
		double WorksAhead(const Vec& From, double Hdg, double Far) const;
		/** The metres a torpedo plane flies on from a place to her drop in the harbour's water. */
		double RunOnFrom(const Vec& From, double Hdg) const;
		Fx& Emit(FxKind Kind, const Vec& At, const std::string& What = std::string(), int Key = 0);
		/** Whether something coming out at a point may pass into the deck (1) or is under it for good, under the
		 * deck's laid base (0; none: 0). */
		double DeckFor(const Vec& At) const;
		/** The deck as drawn over a board point (Hide 0: none drawn there, or past its reach from the eye). */
		DeckSpan DeckHere(double X, double Y) const;
		/** For something that may pass into the deck (Deck 1): true once it is inside a drawn tile, 150 m under where
		 * it hides (halfway to its foot in a thin tile). In a hole or under the foot of the tile over it, it goes on
		 * down, still asked each time (a lower tile beside it may take it); under the deck's laid base, for good
		 * (Deck to 0). */
		bool IntoDeck(double& Deck, const Vec& At) const;
		Craft* Find(int Key);
		const Craft* Find(int Key) const;
		bool Live(const Craft& C) const;
		std::vector<int> LiveOf(int GroupId) const;

		// ---------------------------------------------------------------------------------------------------------------
		// (Release 2) A raid on troops (Battle/AirShowTroops.cpp; Brian, 24 November: "if a bomber group is bombing troops
		// instead of a factory or town and they get intercepted than i want that playable"). Nothing here runs where the
		// sky has no marks (SetMarks never called): every hook in AirShow.cpp asks Column.Has() or a bomb's bWant first.
		/** What stands on the ground, as shown now: the pieces' states as the hits shown and the views' words have them. */
		AirMarks::Column Column;
		/** An air:mark-hit, held until the drawn bomb or rounds that carry it arrive on its piece (as Later holds a ship's
		 * hit for its bombs). */
		struct MarkHold
		{
			Event E;
			int Index = -1;          // its piece's place in Column.Pieces
			double Since = 0.0;      // the air time it was played
			int Bomb = 0;            // the drawn bomb carrying it (its Serial; 0: none yet)
			int Claimed = 0;         // a strafe: the aircraft whose pass carries it (its key; 0: none yet)
			double Due = -1.0;       // a strafe: the air time its rounds land on the piece (-1: none on their way yet)
			bool bDone = false;
		};
		std::vector<MarkHold> MarkHolds;
		/** A view's word on a piece (view.marks.pieces), kept until its battle time is shown and any hit on that piece
		 * still held has been shown. */
		struct MarkWord
		{
			double At = 0.0;
			AirMarks::Change C;
		};
		std::vector<MarkWord> MarkWords;
		/** A view's organisation cut (view.marks.cut), kept until its battle time is shown and every hit told up to that
		 * time has been shown on its piece (MarksCut); and the highest let out so far. */
		struct MarkCut
		{
			double At = 0.0;
			double Cut = 0.0;
		};
		std::vector<MarkCut> MarkCuts;
		double CutShown = 0.0;
		/** A strafing pass (air:strafe): its lane, how its machine flies it, its group, when it was told, its aircraft. */
		struct StrafeRun
		{
			AirMarks::Lane L;
			AirMarks::Pass P;
			int Unit = -1;
			double At = 0.0;
			std::vector<int> Keys;
		};
		std::vector<StrafeRun> Lanes;
		/** The strafers' guns and the column's light flak firing now (their keys), and the rounds each strafer's gun owes
		 * the ground (as GroundDue does a stream's). Kept, with the frame's own lists, from frame to frame, so that no
		 * frame makes them afresh (the reviewer, 25 November). */
		std::vector<int> StrafeFiring, MarkFiring, KeysNow;
		std::vector<size_t> FlakNow;
		std::map<int, double> StrafeOwing;
		int BombSerial = 0;
		uint32_t MarkSalt = 0;   // (each strafe round's own scatter: a hash of it, no draw on the show's dice)
		double MarkFire = 1.0;   // the share of the column's guns firing back (view.marks.fire)
		void TakeMarks(double T, const AirMarks::View& V);
		/** An air:mark-hit (Play): held for its bomb or its rounds, and told (Release: its dispatch and its sound) only as
		 * it is shown on its piece (ShowMark). */
		void PlayMark(const Event& E);
		/** An air:strafe (Release): its group's four (at most) go down the lane, one behind another. */
		void StrafeBegin(const Event& E);
		/** A bomb let go (Bays): its number, and where it comes down: clear of every piece by more than its blast. */
		void LayBomb(Thing& B);
		/** A bomb's way across the ground set, each frame of its fall, for where it is to come down (SmallThings). */
		void SteerBomb(Thing& B) const;
		/** Air seconds of fall left for a bomb to the ground under a board point, by the drag SmallThings flies it by. */
		double FallLeft(const Thing& B, double X, double Y) const;
		/** Where a bomb comes down, falling on as it is; its air seconds of fall left. */
		double LandsAt(const Thing& B, double& X, double& Y) const;
		/** Where a bomb crossed the ground in the frame just flown (SmallThings: a bomb laid on a lorry lands on it). */
		Vec Crossing(const Thing& B, double Dt) const;
		/** A bomb down: the hit it carries shown on its piece. */
		void BombDown(const Thing& B);
		/** A held bomb hit given to a bomb in the air (its group's first) with time enough left to be laid on its piece. */
		bool BindBomb(MarkHold& H, int At);
		/** A strafer's pass, this step (PilotDive hands it on). */
		void PilotStrafe(Craft& C, double Dt);
		/** A strafer done (or its pass gone): back to its place in the group. */
		void EndStrafe(Craft& C);
		/** A strafer no longer on its pass that did not end it (shot down, gone home, taken into a fight): its pass and
		 * its guns let go where it is, and a hit it had claimed but not yet carried given back to its group's others. */
		void DropStrafe(Craft& C);
		/** What of the column's held hits keeps the strike on this frame (StrikeNow): a bomb hit whose bomb is in the air,
		 * and a strafe hit while the strafer carrying it dives on its piece or its rounds are on their way. */
		int MarkStrikes() const;
		/** The strafers' guns this frame: their streams down the lane, each round's strike off every piece but one whose
		 * counted hit the pass carries. */
		void StrafeGuns(double Dt);
		/** The column's light flak this frame (drawn only). */
		void MarkGuns();
		/** Once a frame, after the strays have landed: the held hits bound, shown when due or given up; the views' words
		 * on the pieces; the strafers' guns and the column's. With no air time passing, every stream stopped. */
		void TroopsFrame(double Dt);
		/** A held hit shown: its MarkHit, and the piece as the hit leaves it (bSeen: its bomb or rounds arrived). */
		void ShowMark(MarkHold& H, int Bomb, bool bSeen);
	};
}
