#pragma once

#include "CoreMinimal.h"
#include "Battle/PlainSea.h" // (the sea's blocks, tc.Speed.PlainSea)
#include "Battle/ShipDecks.h"
#include "Battle/ShipLooks.h"
#include "Battle/ShipIce.h" // S6 hook (ship ice)
#include "Battle/SeaFlags.h"
#include "Battle/ShipEnd.h"
#include "Battle/ShipFineCore.h" // (the finer ships, 22 December)
#include "Battle/ShipGunPlaces.h"
#include "Battle/ShipPaintCore.h" // (the ship detail plan, round 1)
#include "Battle/ShipRock.h"
#include "Battle/ShipScarCore.h"
#include "Effects/BattleEffects.h"

#include <functional>
#include <memory>
#include "GameFramework/Actor.h"
#include "AirStage.generated.h"

class ACameraActor;
class FJsonObject;
class FShipCrews;
class FShipFineShape;
class FShipFineStore;
struct FStageClosing;
struct FStageHull;
struct FStageWakes;
namespace FleetWake { struct Scene; }
class UDirectionalLightComponent;
class UMeshComponent;
class UShipFineComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;
class UProceduralMeshComponent;
class UTheaterStillMesh;
namespace ShipCrew
{
	struct DoorNow;
	struct Foreseen;
	struct GunHand;
	struct Plan;
	struct Runner;
}
namespace AirGround
{
	struct Drawn;
}
namespace SeaDeckEye
{
	struct Shape;
}
namespace ShipTurrets
{
	struct Battery;
}

/** One ship of a set piece, as the air battle's view gives it (view.ships.pieces, src/battle/air/ships.ts). */
struct FStageShip
{
	int32 Id = 0;
	FString Class;   // "bb", "cv", "ca", "dd", "ss" (the stage test also lays "ag", the old battleship Utah)
	FString Nation;  // the navy's tag: "USA", "JAP", "UK"...
	FString Name;    // the record's name in the record's month, else empty (ruling 238(4))
	FVector2D At = FVector2D::ZeroVector; // on the board, in metres
	double Face = 0.0; // the bow's heading on the board, radians, 0 up the board and clockwise (the sim's own)
	bool bDock = false; // in a dry dock, on the stage's land
};

/** A ship that another's side guns may fire at (AAirStage::SideGunsOn): the show's number, and her waterline amidships (world). */
struct FStageFoe
{
	int32 Key = 0;
	FVector At = FVector::ZeroVector;
	bool bSmall = false; // a destroyer
};

/** A round one of a ship's side guns has just fired (AAirStage::TakeSideShots): whose, at whom, its calibre and how far she is
 * (metres), and the gun's muzzle and the way it points (world, of length 1). */
struct FStageSideShot
{
	int32 Ship = 0, On = 0;
	double Mm = 0.0, Range = 0.0;
	FVector Muzzle = FVector::ZeroVector, Bore = FVector::ForwardVector;
};

/** One of a ship's turrets as her finer model has it (AAirStage::SetFineShips): the name TrainGun knows it by, where it lies
 * stowed (degrees off her bow, clockwise from above) and how far it turns either way from there. */
struct FStageTurret
{
	FString Mount;
	double Rest = 0.0, Least = -140.0, Most = 140.0;
	double LiftLeast = -5.0; // how low its guns go, degrees
	double Fore = 0.0, Right = 0.0, Up = 0.0; // where it stands, metres: toward her bow and her starboard from amidships, its roof over the water
};

/** One of a stage's runways, as its file gives it. */
struct FStageRunway
{
	FString Name;
	FVector2D At = FVector2D::ZeroVector; // its middle: stage metres, or the board's (RunwaysOnBoard)
	double Heading = 0.0;                 // radians clockwise from north: the compass's, or the board's
	double Long = 0.0;                    // metres
};

/**
 * The ground of a set-piece air battle (ruling 238): Pearl Harbor on Oahu, 7 December 1941, and Midway, 4 June 1942.
 * The island with its hills, the shallows, reef and lagoon, the piers, oil tanks, airfields and palms, built from
 * Content/Data/Stages/<key>.json (tools/stages on the rules branch makes it from open map data); the ships of the
 * battle at their berths or at sea; and what happens to them: a bomb or torpedo striking, and each way of going down
 * (settling on the bottom, going down at sea, rolling over, blowing up, burning, breaking in two).
 *
 * The stage knows nothing of the air battle. The battle's scene raises it under the formations with Raise, lays the
 * ships with SetShips (or SetShipsFromView), and passes on the battle's events: air:ship-hit to Hit, air:ship-sunk to
 * Sink. It ticks it once a frame on the battle's own clock.
 *
 * Everything is in the actor's own frame: X is up the board (the board's y), Y across it (the board's x), Z up from
 * the sea, UnitsPerMetre to a metre. A stage point (metres east and north of the stage's origin) lies on the board at
 * Target + turn(p - Aim), as the battle's ticket turns the map (stages.ts onBoard).
 *
 * "-TheaterStage=oahu" (or "midway", or "midway-fleet") on the command line raises the stage alone, plays a strike on
 * the record's ships, takes pictures into "-TheaterStageShots=<folder>" if given, and quits: frames for the art
 * director before the air battle's scene exists. With "-TheaterStageReel" too (oahu or midway-fleet) it plays instead
 * each look a ship can show when she survives a hit (Battle/ShipLooks), one every 44 s on Nevada or Hiryu, the
 * effects cleared before each, two pictures each aimed at the hit (1.5 s and 40 s in, late enough for a slow list,
 * trim or settle to show).
 */
UCLASS()
class THEATERCOMMAND_API AAirStage : public AActor
{
	GENERATED_BODY()

public:
	AAirStage();

	/**
	 * Builds the stage. Key: "oahu" or "midway", or "sea" (SetOpenSun). Aim: the raid's aim in stage metres (stages.ts aim). Turn: the
	 * ticket's turn, radians counter-clockwise. Target: the board's target in board metres. Effects: the scene's
	 * battle effects, for the hits and the fires (not owned; null for none). False, with a warning, if the stage's
	 * file is missing or unreadable. Raised again (another battle), it first takes down the stage and ships it put up.
	 * In a packaged build, Content/Data/Stages must be staged with the game, as Content/Effects is.
	 */
	bool Raise(const FString& Key, const FVector2D& Aim, double Turn, const FVector2D& Target, double InUnitsPerMetre, FBattleEffects* InEffects);

	/**
	 * (AIR-SCENE.md item 215) The sun over the open sea that Raise puts up for the key "sea": an air battle's strike on a
	 * fleet wherever the campaign has it, Midway's sea with no island and no stage file. Before Raise; in degrees, its
	 * bearing clockwise from the board's north and its height.
	 */
	void SetOpenSun(double Bearing, double Height);
	/**
	 * The open sea alone, for a fleet action (ASeaBattle): no stage file and no land, the sea's grid round Middle (board
	 * metres), the sun where the scene puts it (degrees: its bearing clockwise from north, and its height). The board
	 * is the stage's own, unturned, so a ship is laid at her board point as it is. Seed: the battle's, for the ships'
	 * looks. Raised again, it first takes down what it put up, as Raise does.
	 */
	bool RaiseSea(const FVector2D& Middle, double InSunAzimuth, double InSunElevation, double InUnitsPerMetre, FBattleEffects* InEffects, uint64 Seed);
	/**
	 * The fleet action's own sea, before RaiseSea (Brian, 21 November 23:37Z: "make the water more realistic"): the wind
	 * the waves run with (Downwind, radians: the board's heading it blows toward; Speed, metres a second at 10 m), so the
	 * moving sea's waves, chop, whitecaps and their foam are the wind's own (the art director's fleet water targets,
	 * 23:44Z), and the sky's colour at the horizon (linear), which the sea mirrors when looked at low across it; and the
	 * red and blue gains of the grade the camera shows it through (the battle grade's own, 1.08 and 0.87, as made), so
	 * the water's paint keeps its colour on the screen under another.
	 */
	void SetSeaWind(double Downwind, double Speed, const FLinearColor& SkyAtHorizon, const FVector2D& GradeRedBlue = FVector2D(1.08, 0.87));
	/** (tc.Speed.PlainSea.) Where an air battle's eye stands in this very picture (world), its lens (degrees) and its window (wide over
	 * high): the sea's blocks that lie past the whitecaps' fade from there take the paint without them. Told each frame, once
	 * nothing moves the eye any more; never told, as by the sea battles and the stage's own test: no block does. */
	void SeaSeenFrom(const FVector& Eye, double LensDegrees, double Aspect);
	/** The open sea's sheet drawn or not: the sea battle draws its own water in its place (Battle/FleetSea, row "realsea"),
	 * but for the eye under the water, which sees this one from below. */
	void ShowSea(bool bShown);
	/** The whitecaps near the eye torn into bubbles and threads by the ships' foam's own picture (the sea battle's, after
	 * RaiseSea, on the row "seafoam"; Battle/SeaFoamInk.inl in M_StageSea). An air battle comes to it through AirWaves,
	 * below. Never called, as by Pearl Harbor and Midway, or with a sea made before it: the whitecaps as ever. */
	void TearCaps(UTexture2D* Lace);
	/** The sea battle's own breaking waves, after TearCaps (Battle/SeaCaps.h): a picture torn from the first in place of the smooth
	 * ovals drawn for the view from high over Pearl Harbor, which stood round the ships like scraps of paper. Nothing where
	 * TearCaps could do nothing. Never called by the air battles, Pearl Harbor and Midway: theirs as they are. */
	void RoughCaps();
	/** What lies on this sea told how it moves and what it mirrors (the sea battle's oil, Battle/SeaOilInk.inl): the picture of its
	 * ripples, the six vectors it is read by, how the waves fold far off and the sky in them, by the names M_StageSea has for them.
	 * False, and To as it was, where the sea lies still. */
	bool SameWaves(UMaterialInstanceDynamic* To) const;
	/** The breaking waves as an air battle's eye sees them, from the wave tops to a few kilometres up (the air scene's, after Raise;
	 * Battle/AirCaps.h, AIR-SCENE.md item 159): many sizes, fewer, and torn into foam as TearCaps does it, with a lace of the
	 * stage's own. With a sea made before that, fewer and of many sizes, but whole. bBreakers: each painted as a wave breaks, a
	 * crest with its foam behind it (Battle/AirBreakers.h, item 178), hardly torn. Nothing where the sea lies still. */
	void AirWaves(bool bBreakers = false);
	/** The sun on the sea as an air battle's eye sees it, fine sparkle that thins out softly (the air scene's, after Raise;
	 * Battle/AirShine.h, AIR-SCENE.md item 167). Never called, as by Pearl Harbor, Midway and the sea battles: the sea as made. Nothing
	 * where it lies still. */
	void AirShine();
	/** S6 hook (ship ice; the sea battle's, before its ships are laid, under -TheaterSeaIce=1): the frost each hull is glazed by
	 * as LayShip lays her (Battle/ShipIce). Never set, as in every air battle, Pearl Harbor and Midway: none, the hulls as made. */
	void SetFrost(const ShipIce::Frost& Given) { Frost = Given; }
	/** The ship detail plan's round 1 (the sea battle's, after RaiseSea and before its ships are laid, under its own
	 * switches): how the battle modeller's ships are painted point by point as LayShip lays them, and her halves if she
	 * breaks (Battle/ShipPaintCore: the files' shade, the rust ramp, the wooden deck held); on this stage's own steel ink,
	 * as ShipPaintCore::SteelOf gives it and nothing more, the ships' top light (Given.TopLight above 0, with or without the
	 * first look; none with the first look alone) and M_MapSurface's own Wear (FirstLookWear above 0: its two-size blot
	 * mottle, laid out in metres, R1.4's first look; with the light alone, a Wear too small to show a mottle, so the top
	 * light can show), with its chips held off. Never called by the air scene, Pearl Harbor or Midway: their ships are
	 * painted, and their steel inked, as made. */
	void SetShipPaint(const ShipPaintCore::Options& Given, float FirstLookWear);
	/**
	 * The finer ships (the sea battle's, after RaiseSea, SetFrost and SetShipPaint and before its ships are laid, under
	 * -TheaterSeaFineShips=1; Battle/ShipFineMesh): each ship laid from here on is drawn, where the game has one for her, with
	 * the battle modeller's finished model in three forms, by how long she stands in the picture, her turrets each on its own
	 * so that they train (TrainGun). NearMost: how many at once in the nearest form (a battleship's 250,000 triangles). bAtOnce:
	 * the nearest form read in the frame that wants it, not on a thread beside it (a picture run, whose stills must not catch
	 * her before it is in hand). bWorn: their steel worn by the sea (under -TheaterSeaShipGrit=1; Battle/ShipGritInk.inl in
	 * M_ShipSteel: plates, rust, grime, salt, planks), each ship in her own way. bScarred: each hit leaves its hole and its
	 * soot on her (under -TheaterSeaShipScars=1; Battle/ShipScarCore), by the same material, worn or not. bPlated: their clean
	 * paint lies on plating, with laps, rivets or welds and dished plates (under -TheaterSeaShipPlates=1; Battle/ShipPlateInk.inl
	 * in the same material), and not where they are worn, since that ink lays plates of its own. Without that material, none of
	 * the three. Off, or never called, as by the air scene, Pearl Harbor and Midway: the ships as ever.
	 */
	void SetFineShips(bool bOn, int32 NearMost = 2, bool bAtOnce = false, bool bWorn = false, bool bScarred = false, bool bPlated = false);
	/** The finer ships' decks as the air battles' lens can show them, no longer burnt out to cream (AIR-SCENE.md item 208;
	 * ShipFineCore::Paints::ForTheAir). Right after SetFineShips, before the ships are laid. Never called at sea. False where
	 * there are no finer ships. */
	bool PaintDecksForTheAir();
	/** Whether the finer ships laid now are worn by the sea, whether their hits scar them, and whether their paint lies on
	 * plating (each asked for, and the material there). */
	bool WornSteel() const { return bWornSteel && WornInk != nullptr; }
	bool ScarredSteel() const { return bScarredSteel && WornInk != nullptr; }
	bool PlatedSteel() const { return bPlatedSteel && !bWornSteel && WornInk != nullptr; }
	/**
	 * The sea's light on the finer ships' steel (before SetFineShips, under -TheaterSeaShipSeaLight=1; Battle/ShipSeaInk.inl in
	 * M_ShipSteel): the sun off the waves wandering over their sides, and those sides wet along the waterline. SeaLitBy, each
	 * frame before Advance: the lamp that is the battle's sun, by which that light goes, brighter and duller with the day's
	 * clouds. Off, or never called, as at Pearl Harbor and Midway: none. With it, for a side that is lit is looked at closely,
	 * the near forms' baked shade is kept in their corners (ShipFineCore::EvenShade).
	 */
	void SetSeaLight(bool bOn) { bSeaLitSteel = bOn; }
	bool SeaLitSteel() const { return bSeaLitSteel && WornInk != nullptr; }
	void SeaLitBy(const UDirectionalLightComponent* Sun);
	/**
	 * A flag on every ship (the sea battle's, after RaiseSea and SetSeaWind, under -TheaterSeaFlags=1; Battle/SeaFlags): each
	 * surface ship flies her nation's, moving in the wind over her as Advance goes. Off, or never called: none. The air
	 * battles' ships fly them too (AIR-SCENE.md item 209): Breeze is the way the wind blows over them (metres a second, this
	 * actor's X and Y), for a stage whose sea was given no wind; and a ship that stands still for the water to go by (SetWakes)
	 * has her flag stream as if she went.
	 */
	void SetFlags(bool bOn, const FVector2D& Breeze = FVector2D::ZeroVector);
	/**
	 * How a ship lost to fire burns from here on (the air battle's, before SetShips, with the filmed fire on: the row
	 * "flyGroundFire"; AIR-SCENE.md item 152; and the fleet action's, row "seastruck", where she takes it with her until her way
	 * is off her). On: her whole length burns, along her deck and out of her sides, under one
	 * wall of black smoke that grows from the first moment, with her fuel and her bombs going up along her as it takes
	 * hold, and leaves a finer ship's deck burnt. Off, or never called: five fires on her deck and a grown column over them, as
	 * ever. bSteel (the fleet action's): and every burst on a ship is one on her steel, also those in her bow or down in her,
	 * which the looks otherwise lay as a shell in the ground under her.
	 */
	void SetWholeFires(bool bOn, bool bSteel = false) { bWholeFires = bOn; bSteelHits = bSteel; }
	/**
	 * Every ship that nobody steers rocks when she is struck, and rides the swell on the open sea (AIR-SCENE.md item 171;
	 * Battle/ShipRock.h). Off as it comes: she lies as still as a pier, as she did. A ship under way (Steer) is moved by
	 * whoever steers her, with it or without. bUnderWayToo (the fleet action's, row "searock"): a blow rocks her as well, on
	 * top of how she is steered, whose own ride on the sea is left alone.
	 */
	void SetRocking(bool bOn, bool bUnderWayToo = false) { bRocking = bOn; bRockUnderWay = bOn && bUnderWayToo; }
	/**
	 * Every ship on the open sea that nobody steers makes way through the water (the air battle's; AIR-SCENE.md item 196): a wave
	 * at her bow, white water along her and a wake behind her, that she loses with her speed when she is struck or lost
	 * (Battle/AirWakes.h, drawn by Battle/SeaFoam.h with the sea battles' M_SeaFoam). She stays where the battle has her; the
	 * water goes by. False, and all as before, where that material has not been built.
	 */
	bool SetWakes(bool bOn);
	/**
	 * And the sea strikes them (the row flyHullSea; AIR-SCENE.md item 213; Battle/AirHullSea.h): near the eye the waves carry each
	 * ship on the open sea in place of SetRocking's table, climb her sides and run off, and leave foam beside her. After
	 * SetRocking and SetWakes, which it needs; false, and all as before, without them or where M_HullWash has not been built.
	 * Breeze: the way the wind blows over the sea (the world's X and Y), as SetFlags takes it; how strong, the drawn sea says.
	 */
	bool SetHullSea(bool bOn, const FVector2D& Breeze = FVector2D::ZeroVector);
	/**
	 * Torn white water where the sea closes over a ship going down, along the line it cuts her in, whole or in two (the fleet
	 * action's row "sinkfoam", and with SetHullSea the air battle's; Battle/SeaClosing.h): on the open sea, for the few such ships
	 * near the eye. TellClosing: that water as it lies now, put with the ships' wakes by whoever draws them (LayWakes does); none
	 * without SetClosing. ClosesOver: whether ship Id has it now.
	 */
	void SetClosing(bool bOn);
	void TellClosing(FleetWake::Scene& Out) const;
	bool ClosesOver(int32 Id) const;
	/** The day's light on that water, as shares of a clear day's: the sun's and the sky's. */
	void LightWakes(double Sun, double Sky);
	/** A bomb of Kilos in the sea at WorldAt: a ship it falls close beside is shaken by it, and leans away (SetRocking). */
	void NearMiss(const FVector& WorldAt, double Kilos, double Now);
	/** Ship Id's turrets, from her bow aft, where she is drawn with a finer model that has them; false (and none) otherwise. */
	bool Turrets(int32 Id, TArray<FStageTurret>& Out) const;
	/** The muzzles of ship Id's turret Mount where they lie now (world), as TrainGun has laid it, and the way its bores
	 * point (world, of length 1); bOutNear: whether she is drawn in her nearest form now. False where she has no such turret,
	 * or is going down, gone or out of the player's sight. */
	bool TurretMuzzles(int32 Id, const FString& Mount, TArray<FVector>& OutWorld, FVector& OutBore, bool& bOutNear) const;
	/**
	 * A ship under way (the fleet action's, each frame): where she is on the board (metres), her heading (radians
	 * clockwise from north, the board's), her heel (degrees, plus: her starboard side down) and her pitch on the swell
	 * (degrees, plus: her bow up). Her looks' list, trim and settle, and her end once she goes down, are laid over it
	 * by Advance. A ship never steered lies where she was laid, as before.
	 */
	void Steer(int32 Id, const FVector2D& At, double Face, double Heel, double Pitch, double Heave = 0.0);
	/**
	 * Whether the player sees ship Id (the fleet action's, each frame: an enemy boat not yet found is hidden, SeaShow's
	 * SetMine). Hidden, her hull (and her bow's half) is not drawn, she gives no deck to stand a burst on and no funnel
	 * tops; she is still steered, so found she is where she should be, and what her looks lit before rides on with her
	 * (it goes under with her, as on any boat dived). The air scene never hides a ship.
	 */
	void SetShown(int32 Id, bool bShown);

	/** The ships of the battle, as they lie at the start. A ship already laid is moved, not made again. */
	void SetShips(const TArray<FStageShip>& Ships);
	/** The same from the view's JSON: view.ships = { guns, pieces: [{ id, cls, nat, name, x, y, face, dock }] }. */
	void SetShipsFromView(const TSharedPtr<FJsonObject>& ShipsView);

	/**
	 * The effects kit's size rows a scene names for the columns of water thrown up beside a ship (the dramatic
	 * splashes of 25 November), by the strike Hit is given ("torpedo", "dive", "level", "bomb",
	 * "shell_heavy", "shell_medium", "shell_light"), and "magazine" for the sea thrown up beside an exploding magazine
	 * (Blast). With the ship looks table a named row is the column a hit's look throws, in place of the table's; without
	 * it, a torpedo's column. A strike the scene leaves out keeps the table's row (or the kit's "torpedo", or "bomb500"
	 * beside a magazine), as before. The fleet action names its naval rows once at its start; the air scene names only
	 * the torpedo's, "sea_torpedo", so Pearl Harbor and Midway show the new torpedo column too.
	 */
	void SetColumnRows(const TMap<FString, FString>& Rows);
	/** air:ship-hit: a bomb or torpedo strikes ship Id. Strike: "torpedo", "dive", "level" or "bomb" (and the fleet
	 * action's "shell_heavy", "shell_medium", "shell_light"). ColumnRow: this hit's own row for its column of water (a
	 * shell's by its calibre), over the scene's row for the strike (SetColumnRows); empty, that row. Side, where given
	 * (the sea scene's -TheaterSeaTrueSide=1, SideOf), the side she was struck on: her look is drawn as before, then
	 * turned so she lists, and a torpedo's column rises, on that side (Battle/ShipTrueSide). 0, the air scene's: as
	 * before, the side her look rolled. */
	void Hit(int32 Id, const FString& Strike, double Now, const FString& ColumnRow = FString(), double Side = 0.0);
	/** The side of ship Id that a way in the world (WorldWay, a direction; its height not counted) points to, in the
	 * frame she is drawn in: +1 her model's +Y side, the side a list plus lowers (her port side), -1 her starboard, 0 a
	 * way along her, or a ship not laid or gone. For Hit's Side (the sea scene's). */
	double SideOf(int32 Id, const FVector& WorldWay) const;
	/** A ship leaving the line (the sea scene's -TheaterSeaLimpLooks=1, SeaShow's LeaveLine): her look for a ship out of
	 * the fight, drawn like a hit's but from its own picker (FShipLooks::Out: limping, burning, down by the bow, losing
	 * steam), toward the side her looks have her on already (none yet: as it draws). Strike: the last blow she took
	 * ("torpedo", "shell", ...). Nothing for a ship gone, going down, or without the looks. */
	void Out(int32 Id, const FString& Strike, double Now);
	/** air:ship-sunk: ship Id goes down. How: "settle", "sink", "capsize", "explode", "burn" or "break". bBig: the
	 * first battleship or carrier to blow up (the biggest blast of the battle: 238(5)). End, where given ("bow",
	 * "stern"), the way she goes over her look's (the sea scene's boat her crew scuttled after she struck: by the stern);
	 * none, her look's, as before. */
	void Sink(int32 Id, const FString& How, bool bBig, double Now, const FString& End = FString());
	/**
	 * A bomb burst on the land at WorldAt: an oil tank it lands on or beside (inside its wall or within 6 m of it) goes
	 * up, once: the effects kit's fuel ball off its roof (its width, 15 to 25 m) and the fire that burns on after it
	 * (30 minutes), as Midway's tanks on Sand Island burned on 4 June 1942. Each ball's place (world) and width
	 * (metres) is added to OutBalls, for the camera's rule 13. Returns how many tanks went up.
	 */
	int32 BombOnOil(const FVector& WorldAt, TArray<TPair<FVector, float>>& OutBalls);

	/** Once a frame, on the battle's clock (seconds). */
	void Advance(double Now);

	/** The ground's height (world units) under a world point: the land's, or the sea's. */
	double GroundZ(const FVector& Where) const;
	/**
	 * The ground's height (metres) under a board point, as GroundZ gives it, for any thread: a copy of the grid and of
	 * the frames it is read through, made here, so that it reads nothing of this actor (the clouds' painter on the
	 * engine's pool of threads; the pre-check on round 11: a weak pointer's IsValid can answer false there while the
	 * engine sweeps). 0 everywhere while the stage is not raised.
	 */
	std::function<double(double, double)> GroundAside() const;
	/**
	 * (AIR-SCENE.md item 216) What the stage "harbour" is raised from, before Raise: a harbour anywhere, whose land is the
	 * board's painted country, laid by the scene. The stage's metres are the board's. Land: the board's rings, for the
	 * calm water behind the shore and for what lies on dry ground. Yard and Tanks: a stage file's own rows.
	 */
	void SetHarbour(const std::vector<std::vector<std::pair<double, double>>>& InLand, const std::vector<std::vector<double>>& InYard, const std::vector<std::vector<double>>& InTanks);
	/** Whether the stage brings its own ground: the set pieces do; the open sea and a harbour have none to lay. */
	bool HasGround() const { return bRaised && StageKey != TEXT("harbour"); }
	/** The stage's runways on the board (metres; headings 0 up the board and clockwise): a squadron that takes off from one
	 * of them runs along it (AirDesk::Flyover::SetStrips). */
	TArray<FStageRunway> RunwaysOnBoard() const;
	/** The stage's land as it is drawn, stage metres, never changed once made: for the painter of the take-off's field, on
	 * any thread (AirStageLand; AIR-SCENE.md item 142). None where no land is drawn, as on the open sea (RaiseSea). */
	std::shared_ptr<const AirGround::Drawn> LandDrawn() const { return StageKey == TEXT("sea") || StageKey == TEXT("harbour") ? nullptr : Land; }
	/** The stage's own runway by a board point, a bare strip, drawn or not: left out while the take-off's field, runway and
	 * all, lies over it. */
	void ShowRunwayBy(double X, double Y, bool bShown);
	/** Where ship Id lies now (world), at her waterline amidships; false if there is no such ship. */
	bool ShipAt(int32 Id, FVector& Out) const;
	/** Ship Id's length (metres), the level way her bow points (world), and whether she lies in harbour (land within
	 * two kilometres); false if there is no such ship. */
	bool ShipLie(int32 Id, double& OutLong, FVector& OutBow, bool& bOutHarbour) const;
	/** How ship Id lies as she is drawn now: leaning, rocking, settled, or in two parts (FShipLooks::InWorld puts a place of
	 * hers into the world from it, on whichever part it stands). False if there is no such ship. */
	bool LieNow(int32 Id, FShipLie& Out) const;
	/** The model ship Id is drawn with: the battle modeller's file ("Ships/Submarine_GER"; empty: the kit's code-built
	 * miniature) and the stretch fitting it took (along, across, up). False for a ship not laid. */
	bool ShipModel(int32 Id, FString& OutFile, FVector& OutStretch) const;
	/** The deck under a world point where it lies over a ship of the stage (her waterline where she lies now, settled,
	 * and her deck's height above it, as her looks lay a burst): the effects kit's ground there, so a hit not on armour
	 * bursts on her deck, not at the sea inside her hull. False off every ship, and over a ship going down.
	 * Across over 0: for what stands that many metres wide on her (water that breaks aboard): the nearest place with a level
	 * deck or roof under most of it, a metre along her and four across at the most (ShipDecks::Seat). Laid at the one point
	 * under it, one fall of water in ten stood on a funnel's rim or a lamp's roof with the rest of its foot in the air. */
	bool DeckUnder(const FVector& WorldAt, FVector& OutDeck, double Across = 0.0) const;
	/** Ship Id's funnels, bow to stern, where her model has them: each the middle of its top where she lies now (world,
	 * X Y Z) and its width there in metres (W), for the effects kit's funnel smoke. False if her model has none the stage
	 * can find (it finds them by their dark caps), or she is going down or gone. */
	bool FunnelTops(int32 Id, TArray<FVector4>& Out) const;
	/** Where a fire on ship Id's deck stands, Across metres wide, a little forward of amidships, as she lies now (world): on
	 * her real plating, leaning and settling with her. Asked each frame; found once. False for a ship gone or not laid. */
	bool FireSeat(int32 Id, double Across, FVector& OutWorld);
	/** Ship Id's model socket Name ("muzzle.turret.A.1": her forward gun's muzzle) where she lies now (world: her hull as
	 * it is drawn, heeled, trimmed and on the swell), and the way out of it (world, of length 1): for the muzzle of a gun
	 * the stage draws trained (TrainGun), its barrel's end as it is laid and run back now and the way its bore points;
	 * for any other socket, its place on her model and the way along her keel from her middle toward that end of her.
	 * False for a ship drawn with the kit's code-built miniature (no model file), a model without the socket, or a ship
	 * going down, gone or out of the player's sight. */
	bool SocketAt(int32 Id, const FString& Name, FVector& OutWorld, FVector& OutWay) const;
	/** Where ship Id's own searchlight on that side stands as she is drawn now (world; Battle/ShipLamps). False for a ship not
	 * drawn with a finer model, one that carries none, or one gone, out of sight or in two. */
	bool SearchlightAt(int32 Id, bool bStarboard, FVector& OutWorld) const;
	/** One of ship Id's light guns fires (ShipGuns' streams; Stream, the key's part under 64: a mount's two are 2 M and 2 M + 1) at
	 * Aim (world): InOutMuzzle, where ShipGuns' even rows have it, becomes the muzzle of a real gun on her model that looks that
	 * way (its sockets "aa.1" and on; Battle/ShipGunPlaces says which, and it keeps it through the burst), where she lies this
	 * frame, leaning, trimmed and on the swell. The gun's number there; 0, and the muzzle left as it was, for a ship drawn with
	 * the code-built miniature, a model without light guns, or a ship going down, gone or out of sight. One of those that turn
	 * (SetGunsTurn) follows Aim from here on: while its barrels are only coming onto it InOutAim becomes where they point, so
	 * that the stream walks onto the plane, and OutHolds says true while they are too far off to fire at all. */
	int32 LightGunAt(int32 Id, int32 Stream, double Now, FVector& InOutAim, FVector& InOutMuzzle, bool& OutHolds);

	/**
	 * Guns that are hit are out for the rest of the battle (rows seagunsout and flyShipGunsOut; the owner, 26 December 2026: "if a
	 * gun is hit it is then out of commission and cant keep shooting"; Battle/AirStageGunsOut.cpp). On: a shell or a bomb that
	 * bursts on a finer ship's deck puts out the light guns it reaches, whose streams end (LightGunAt: OutHolds) and which stand
	 * knocked aside from then on, and one that strikes a main turret is told to the scene (TakeTurretsStruck). Off, as made:
	 * nothing of it. Ask after SetFineShips.
	 */
	void SetGunsOut(bool bOn);
	/** Ship Id's main turret Mount ("turret.A": FStageTurret) is put out now by a shell of Strike ("shell_heavy"; "burst": a burst the
	 * stage has already drawn on her; empty: by nothing seen). Its burst, what that tears off, a hole's soot, and the smoke and
	 * fire that come out of it; Side as Hit's. She has taken a hit by it, as by Hit. False: she has no such turret as she is
	 * drawn, and nothing is done. The scene trains it no more. */
	bool GunOut(int32 Id, const FString& Mount, const FString& Strike, double Now, double Side = 0.0);
	/** Whether a gun of ship Id is out: "turret.A", "aa.7" for one of her light guns, or "sec.P1" for
	 * one along her side. */
	bool IsGunOut(int32 Id, const FString& Gun) const;
	/** The main turrets the stage's own bursts have struck since this was last asked: the ship's id and the turret's place in
	 * Turrets' list. Empty without SetGunsOut. */
	TArray<TPair<int32, int32>> TakeTurretsStruck() { return MoveTemp(TurretsStruck); }
	/** Its crew follows Aim without firing (the shows' GunLay; Muzzle where ShipGuns' rows have it): it is swung round and
	 * lifted, where it is one of those that turn. */
	void LightGunFollows(int32 Id, int32 Stream, double Now, const FVector& Aim, const FVector& Muzzle);
	/**
	 * "How about the machine gun fire from the ships" (the owner, 25 December 2026; Battle/ShipGunMounts, Battle/
	 * AirStageGuns.cpp): the light guns nearest the eye on the finer ships' models turn and lift after the aircraft they fire
	 * at, their shields and their crews' seats with them, and are swung home when there is nothing left to follow. Said after
	 * SetFineShips and before the ships are laid; off, and on a ship without a measured file, they stand as built.
	 */
	void SetGunsTurn(bool bOn);
	/** The ships whose guns may turn this frame (their numbers), for the show to tell whom those follow (SetGunLays). */
	void GunsMayTurnOn(std::vector<int>& Out) const;
	/**
	 * "Make sure all cannons can move around and shoot in a realistic range of motion" (the owner, 26 December 2026; Battle/
	 * AirStageSideGuns.cpp, Battle/ShipSideGuns): the 4- to 8-inch guns along the finer ships' sides turn, as far as each can on
	 * her own model, and fire at the ships on their own side of her; and a heavy gun's round at an aircraft leaves a gun that is
	 * laid on it. Said after SetGunsTurn, which it needs, and before the ships are laid; off, they stand as built.
	 */
	void SetSideGuns(bool bOn);
	/** The ships near enough now for their side guns to be served (their numbers), for the scene to say at whom (SideGunsOn). */
	void SideGunsMayFire(TArray<int32>& Out) const;
	/** The enemy ships in reach of ship Id's side guns, said each frame before Advance; none: they are swung home. */
	void SideGunsOn(int32 Id, const TArray<FStageFoe>& About);
	/** The rounds they have fired since this was last asked. */
	TArray<FStageSideShot> TakeSideShots() { return MoveTemp(SideShots); }
	/**
	 * A heavy gun of ship Id's, Mm its calibre, fires a round at an aircraft at Aim (world; the shows' ShipGun): the gun that
	 * can be laid on it follows it from here on, InOutMuzzle becomes its muzzle and OutBore the way it points; one of her side
	 * guns, or, a destroyer's or a battleship's main battery, a main turret. OutHolds: it is not laid on it yet, or none of
	 * hers can point there: nothing leaves it. False (and nothing changed) where her guns are not told apart.
	 */
	bool HeavyRound(int32 Id, double Mm, const FVector& Aim, double Now, FVector& InOutMuzzle, FVector& OutBore, bool& OutHolds);
	/** While ship Id's main guns fire at an aircraft (HeavyRound): where they should point, degrees off her bow and up. */
	bool MainAimOf(int32 Id, double Now, double& OutBearing, double& OutLift) const;
	/** Trains the main turrets that fire at aircraft, for a scene that trains none itself; each frame before Advance. */
	void TrainOnPlanes(double Now);
	/** What turns of ship Id's light guns, while they can (she is whole, in sight, and her nearest form is drawn or in hand); null:
	 * they stand as built. Hers as long as she is laid. */
	const ShipGunMounts::File* GunMountsOf(int32 Id) const;
	/**
	 * The camera has cut since Advance, which showed the ships as they are to be seen from where it was: the form of each, her crew
	 * and the guns that turn, for Eye now (world; looking Ahead, Lens its width in degrees). Without it the first picture after a
	 * cut to a ship from near is of her plain form, and nobody aboard. Aims: where it is guns of ship Id the camera goes to, their
	 * numbers, the filmed one first, and what each is on (world): they have been on their planes all along, and lie so from this
	 * picture on. One that turns already goes on as it does.
	 */
	void CutTo(const FVector& Eye, const FVector& Ahead, double Lens, double Now, int32 Id, const TArray<TPair<int32, FVector>>& Aims);
	/** How ship Id's light gun N ("aa.N") stands this frame: Turn degrees round to her starboard from the way it was built and
	 * Raise up from it, about Axis (metres fore of her middle and right of her keel) and its trunnions Trunnions (fore, right,
	 * up). False for one that stands as built. For whoever serves it (Battle/ShipCrew). */
	bool LightGunPose(int32 Id, int32 N, double& OutTurn, double& OutRaise, FVector2D& OutAxis, FVector& OutTrunnions) const;
	/**
	 * A gun of ship Id's model that trains (a boat's deck gun, a merchant's bow or stern gun: Mount, the model's
	 * "turret.A" or "turret.Y"), laid as the show lays it: Bearing degrees off her bow (clockwise, 0 ahead, 180 astern),
	 * the barrel's Elevation (degrees up), and Back, how far it has run back firing (0 run out, 1 its whole slide). Its
	 * mount turns no further than the model's limits from where it lies stowed. Drawn only where she is drawn with the
	 * battle modeller's model and it has the mount; else nothing.
	 */
	void TrainGun(int32 Id, const FString& Mount, double Bearing, double Elevation, double Back);
	/**
	 * A place on ship Id's deck by her gun's mount (Mount as TrainGun's): Fore metres toward her bow and Right toward her
	 * starboard side from the mount's middle, Up metres over her waterline, where she lies now (world: her hull as it is
	 * drawn), and her turn there (world: X along her bow, Y to her starboard, Z up). False where TrainGun draws no such
	 * gun, or she is going down, gone or out of the player's sight.
	 */
	bool GunDeck(int32 Id, const FString& Mount, double Fore, double Right, double Up, FVector& OutWorld, FQuat& OutHer) const;
	/** Ship Id gone under and not lost (a boat dived, each frame she is told down or under): what her hits' looks had still
	 * to come gives way and their fires go out under the sea (FShipLooks::PutOut); her pose stays. */
	void PutOut(int32 Id, double Now);
	/** Where ship Id broke in two: the sea's face over her cut where she lies now (world) and when her end came (the
	 * scene's seconds, as Sink was given them); false unless she has broken in two. */
	bool BreakOf(int32 Id, FVector& OutWorld, double& OutAt) const;
	/** Where the longer part of a ship her magazine tore in two goes into the sea (world, a metre over it): what burns inside
	 * her comes out there. False for any other ship, and once that part is under. */
	bool TornMouth(int32 Id, double Now, FVector& OutWorld) const;
	/** Whether a ship's oil burns on the water where she went down (or round her, ablaze from end to end): one of the
	 * stage's own black columns. For the real water, which mirrors it (row "realsea"). */
	bool OilBurns(int32 Id) const { return OilLit.Contains(Id); }
	/** Whether that is a ship ablaze along her whole length (SetWholeFires), whose fire goes where she goes. */
	bool BurnsWhole(int32 Id) const { const FShip* Ship = Ships.Find(Id); return Ship && Ship->Booms >= 0 && OilLit.Contains(Id); }
	/** A ship that went down under way (Steer) lies still now, or near enough: her oil, which waited, is set burning on the
	 * water where she lies (Sink lights a ship's that lay still at once). Nothing for any other ship, or a second time. */
	void LightOil(int32 Id, double Now);
	/** How a ship goes down (Battle/ShipEnd.h), for the film camera, which waits for the moment she rears up or rolls over: what the
	 * stage lays her by, the seconds since her end began at her end's own pace, and that pace. False: she is afloat, or gone. */
	bool GoesDown(int32 Id, double Now, ShipEnd::Hers& Out, double& OutT, double& OutPace) const;
	/** Whether a ship that the sea closes over sends up her last air in one great boil (the recipe's churn_last, which
	 * battle-fx-sea-end.json has: lay that over first). Off unless said. */
	void LastBreath(bool bOn) { bLastBreath = bOn; }
	/** With LastBreath a ship's burning oil lies beside her, down the wind (ShipEnd::OilSide), so that a camera close by sees her go and
	 * not a wall of flames: the middle of ship Id's (world). False: hers burns where she lies, or there is none. */
	bool OilBeside(int32 Id, FVector& Out) const;
	/** Fires burning on a ship's deck now. */
	int32 FiresOn(int32 Id, double Now) const { return Looks.FiresOn(Id, Now); }
	/** Where they burn, as AboardOf has her: metres ahead of amidships, to starboard and up from her waterline, and W how wide. */
	void FiresAboard(int32 Id, double Now, TArray<FVector4>& Out) const;
	/**
	 * Her living crew on the deck of every ship drawn with a finer model (Battle/ShipCrew, Battle/DECK-CREW.md; the rows
	 * "deckcrew" at sea and "flyDeckCrew" in the air battles): her men at her guns and rails in place of the model's still
	 * figures, who duck when she is struck, fight her fires, and leave her over her high side when she is lost. Off as it comes.
	 * Said once SetFineShips has been, before the ships are laid. bAir: an air battle's, where nobody else shows her men in the
	 * water (they jump and swim of themselves) nor at a merchant's deck gun. bWhites: summer in warm water. bAtOnce: all made
	 * in the frame that first asks for it (a picture run). bStations: battle stations (the rows "crewstations" and
	 * "flyCrewStations"; Battle/ShipCrewStations): only the watch is at its posts, the rest are off duty about her decks or below,
	 * until CrewStations says the gong rings.
	 */
	void SetCrews(bool bOn, bool bAir, bool bWhites, bool bAtOnce, bool bStations = false);
	/** The gong rings on ship Id: her men run to their posts. INDEX_NONE: on all of them, those laid later too. Said as often as
	 * one likes, heard once. Without bStations nothing. */
	void CrewStations(int32 Id, double Now);
	/** A shell that missed went into the sea off ship Id, Off metres (east, north) from her middle as she lies, heading Heading
	 * (radians clockwise from north) at Speed metres a second, and threw up a column High metres high: her men near it hunch until
	 * its water is down (ShipCrew::Crew::Water). */
	void CrewSplashed(int32 Id, const FVector2D& Off, double Heading, double Speed, double High, double Now);
	/** Her men on their way to their posts now, in her own frame, with how far each still has to go: for a camera that would film
	 * them. False: not known. */
	bool CrewRuns(int32 Id, std::vector<ShipCrew::Runner>& Out) const;
	/** Her steel doors that open for them, as they stand now, in her own frame: for whoever hears them. False: not known. */
	bool CrewDoors(int32 Id, std::vector<ShipCrew::DoorNow>& Out) const;
	/** Where her men on deck will be, now and every Every seconds from now on, Many times more; GongIn: the gong rings so many
	 * seconds from now, if it has not yet (below 0: it does not). For a camera that has to choose now where to stand then
	 * (ShipCrew::Fleet::Foresee). False: she has no living crew, or is lost. */
	bool CrewForesees(int32 Id, double Every, int32 Many, double GongIn, std::vector<std::vector<ShipCrew::Foreseen>>& Out) const;
	/** The same for a ship that was hit, and besides where the last blow burst on her and where her fire parties will stand; Every 0:
	 * only that, as it is now. Her own frame, as her men have it: ahead of amidships, to starboard, up. */
	bool CrewSuffers(int32 Id, double Every, int32 Many, std::vector<std::vector<ShipCrew::Foreseen>>& Out, ShipCrew::Hurt& OutHurt) const;
	/** Whether ship Id has a living crew. */
	bool HasCrew(int32 Id) const;
	/** Ship Id's finest form is kept at hand, however small she is in the picture: a film is about to go aboard her (AboardOf).
	 * INDEX_NONE: nobody's but those the picture asks for. */
	void KeepAtHand(int32 Id) { AtHand = Id; }
	/** What the film camera needs of a ship to stand among her men (Battle/SeaAboard.h): where her decks stand, her men's posts and
	 * rails, her light guns (null until one has fired), the finer model she is drawn with, and how she lies as she is drawn now:
	 * amidships at her waterline and a metre from there ahead, to starboard and up (world). Good till the stage next moves on. */
	struct FAboard
	{
		const ShipDecks::Grid* Decks = nullptr;
		const ShipCrew::Plan* Men = nullptr;
		const std::vector<ShipGunPlaces::Place>* Guns = nullptr;
		std::vector<double> Burns; // where she was struck hard, metres ahead of amidships
		FString Model;
		FVector At = FVector::ZeroVector, Ahead = FVector::ZeroVector, Starboard = FVector::ZeroVector, Up = FVector::ZeroVector;
	};
	/** False where her men cannot be filmed from near: she has no living crew, is not at hand in her finest form, is gone or out
	 * of sight, or lies in two. */
	bool AboardOf(int32 Id, FAboard& Out) const;
	/** What a camera has to know of ship Id to go close beside her deck (Battle/SeaDeckEye). Null: she has no living crew. */
	const SeaDeckEye::Shape* BesideShip(int32 Id) const;
	/** Her light guns fire until then (the battle's clock): their crews serve them as in a fight. */
	void CrewFires(int32 Id, double Until);
	/** Her light gun Gun (N of her model's "aa.N") fires now (LightGunAt says so of each round): its own men serve it, those at
	 * her other guns stand ready. */
	void CrewGunFires(int32 Id, int32 Gun);
	/** How many living men stand at it: 0 where they are hit, at a fire or leaving her. 1 on a ship without a living crew. */
	int32 CrewAtGun(int32 Id, int32 Gun) const;
	/** Where they stand and which way they face now, in her own frame: only those who are at that gun. False: not known. */
	bool CrewStandsAtGun(int32 Id, int32 Gun, std::vector<ShipCrew::GunHand>& Out) const;
	/** Where her men stand at her rail on Side (1 starboard, -1 port) now, metres ahead of amidships. False: not known. */
	bool CrewAtRail(int32 Id, int32 Side, std::vector<double>& Out) const;
	/** Her men leave her from now; bQuick: she has not a minute. Over: how many the scene will send over her side in all; those
	 * who are more than stand on her deck come up from below. Returns the side they go over, her high one: 1 her starboard,
	 * -1 her port; 0 where she has no crew. A ship that goes down says it of herself
	 * (Sink) in an air battle at once, and at sea a second after, if nobody has. */
	int32 CrewLeaves(int32 Id, double Now, bool bQuick, int32 Over);
	/** The scene shows a man of hers going over the side at WorldAt: the one of her crew who stands nearest at that rail is his,
	 * and goes from it. Where he stood (world); false where none stood within some twelve metres, or her men are not shown. */
	bool CrewGoesOver(int32 Id, const FVector& WorldAt, FVector& OutWorld, bool& bOutSlides, uint32& OutWhose);
	/** (bOutSlides) His ship has rolled so far that he does not leap but climbs over the rail and slides down her side, and her crew
	 * draws him until he is in the sea: true while he is on his way, OutWorld where he is; false once he is in it, OutWorld where he went
	 * in (untouched where nobody knows, her men not having been shown). */
	bool CrewSlides(int32 Id, uint32 Whose, FVector& OutWorld) const;
	/** Whether a man who goes into the sea at WorldAt is near enough to the eye, as of the last frame, for his splash to show. */
	bool ShowsCrewSplash(const FVector& WorldAt) const;
	/** (An air battle's.) Where men have gone into the sea since this was last asked, those near enough to show: the scene's
	 * effects throw up the water. */
	void TakeCrewSplashes(TArray<FVector>& OutWorld);
	/** Her crew is the scene's own from now (a boat's hands on their casing, DeckCrewCore). */
	void CrewOff(int32 Id);
	/** The way toward the sun at the hour of the record's attack, in world axes. */
	FVector TowardSun() const;
	/**
	 * Where smoke may stand (world, at the waterline): every ship struck or sunk, and any ship within Near metres of ship
	 * Id (her neighbours, which may burn before a picture of her ends). The eye keeps clear of the columns over them.
	 */
	void SmokeFeet(int32 Id, double Near, TArray<FVector>& Out) const;

	bool IsRaised() const { return bRaised; }

	/** -TheaterStage=<key> on the command line. */
	static bool WantsTest(FString& OutKey);
	/** The stage alone, a strike played on it, pictures taken: see the class's note. */
	void BeginTest(const FString& Key);

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	struct FMeshPart
	{
		FString Name;
		TArray<FVector> Points; // stage metres
		TArray<int32> Paints;
		TArray<int32> Triangles;
	};
	struct FGunsTurn; // (SetGunsTurn; Battle/AirStageGuns.cpp) a ship's light guns as they are laid
	struct FShip
	{
		FStageShip Given;
		TObjectPtr<UProceduralMeshComponent> Hull = nullptr;
		TObjectPtr<UProceduralMeshComponent> Fore = nullptr; // the bow's half, once she has broken in two
		bool bTorn = false;      // (and it was her magazine that tore her: ShipTorn has how her two parts lie)
		FVector Base = FVector::ZeroVector; // local, at her waterline amidships
		double Yaw = 0.0;                   // degrees: her model's bow (-X) put along her heading
		double Long = 100.0, Beam = 12.0, High = 20.0; // metres
		bool bHarbour = true;
		bool bDocked = false; // on a dock's floor (DockFloor): she may burn or roll there, and goes no lower
		FString How;
		double SunkAt = -1.0;
		int32 Hits = 0;
		double FirstHitAt = -1.0; // the battle's time of her first hit (-1: none yet): how long a ship ablaze has burned
		bool bGone = false;
		// Her end's details, from her look (FShipLooks::Sink; the numbers' How kept): the side she rolls or lists to (0:
		// by her id, as before), her end's pace (its times multiplied by it), "bow", "stern", "even", "fore" or "aft",
		// her roll as she settles (degrees, below 0: the stage's own), where she breaks (a share of her length from
		// amidships, minus toward the bow).
		double Side = 0.0, Pace = 1.0, Roll = -1.0, Cut = 0.0;
		FString End;
		// Under way (Steer): her heel and pitch as the model takes them (degrees: a list plus lowers her model's +Y
		// side, her port side once turned; a trim plus puts her bow down), laid over her looks' and her end's.
		bool bUnderWay = false;
		double WayList = 0.0, WayTrim = 0.0;
		double WayHeave = 0.0; // metres the swell lifts her from her waterline (minus: lets her fall)
		FVector Goes = FVector::ZeroVector; // how fast she goes, in the world, units a second (Advance), from where she was at GoesAt
		FVector GoesFrom = FVector::ZeroVector;
		double GoesAt = -1.0;
		double NextChurn = -1.0; // when the sea next boils round her as she goes (MoveShip)
		double BreathesAt = -1.0, BreathesOver = 0.0; // (LastBreath: ShipEnd::LastAir; below 0, not worked out yet)
		bool bBreathed = false;
		bool bOilOwed = false;   // her oil waits to burn until she lies still (LightOil)
		bool bOilBeside = false; // it burns beside her (OilBeside), here (world)
		FVector OilAt = FVector::ZeroVector;
		int32 Booms = -1;        // (SetWholeFires) how many of the explosions along her have gone off; under 0: she has none
		ShipRock::Rock Rocks;     // (SetRocking) the blows she still moves from
		ShipRock::Lean Lay;       // (SetRocking) and how she was last laid for them
		double BurnsSince = -1.0; // (BurnWhole) the battle's time her fire broke out, to run along her; under 0: it does not run
		double BurnsFrom = 0.0;   // and where: a share of half her length from the fire's own middle, her bow plus (ShipFireRun)
		double BurnsDeck = 0.0;   // the deck it burns on, over her waterline (metres, in her own frame)
		bool bBurnsGoing = false; // a ship under way takes it with her (RideWhole)
		struct FMouth
		{
			int32 Id = 0;
			FVector Mine = FVector::ZeroVector, Way = FVector::UpVector; // in her own frame, metres
		};
		TArray<FMouth> BurnsOut;  // (OpenWhole) her own openings it smokes out of
		// The battle modeller's model she is drawn with ("Ships/Destroyer_GER"; empty: the kit's code-built one), the
		// stretch fitting it took, and whether her hull holds its far model too (section 1) and which is shown.
		FString File;
		FVector Stretch = FVector::OneVector;
		bool bTwoMeshes = false;
		bool bNearShown = true;
		// Which of her model's light guns each of her mounts fires (LightGunAt), from her first round on.
		TSharedPtr<ShipGunPlaces::Ship> LightGuns;
		// (HeavyRound) What her main turrets fire at in the air (world) and since when; how they are laid (TrainOnPlanes).
		FVector MainAim = FVector::ZeroVector;
		double MainAimAt = -1.0, MainLift = 0.0;
		int32 MainRounds = 0;
		TSharedPtr<ShipTurrets::Battery> MainLay;
		TSharedPtr<FGunsTurn> GunsTurn; // (SetGunsTurn) and those of them that turn; null: none is measured, or none may
		bool bHidden = false; // out of the player's sight (SetShown)
		// Her guns that train (TrainGun): each mount of her model (its "turret.A", a merchant's "turret.Y" too) and its
		// barrel cut out of her hull's meshes and drawn on their own, the mount on her hull at its pivot and the barrel on the
		// mount at its own, near and far as she is (bFar: each has the far model's too). Kept alive by ShipMeshes.
		struct FGun
		{
			FString Part;
			TObjectPtr<UMeshComponent> Mount = nullptr;  // (a procedural mesh; a finer ship's, a UShipFineComponent)
			TObjectPtr<UMeshComponent> Barrel = nullptr;
			FVector BarrelAt = FVector::ZeroVector;                   // the barrel's pivot on the mount (units)
			FVector TurnAxis = FVector::UpVector, LiftAxis = FVector::RightVector, Slide = FVector::ZeroVector; // the model's
			double Rest = 0.0, Least = -180.0, Most = 180.0;          // degrees off her bow, and the mount's turn either way
			double LiftLeast = -5.0, LiftMost = 35.0, SlideMost = 0.0; // degrees; metres
			FVector Muzzle = FVector::ZeroVector, Bore = FVector::ForwardVector; // on the barrel (units), and the way it points
			bool bMuzzle = false, bFar = false;
			TArray<FVector> Muzzles; // a finer ship's: every barrel's (on the barrels, units; Muzzle the first of them)
			double OutAt = -1.0;     // (GunOut) when it was hit and put out for good; under 0: it works
		};
		TArray<FGun> Guns;
		// The finer model she is drawn with (SetFineShips; empty: none), the form shown, and her hull in it: Hull is then an
		// empty mesh that is moved as ever and carries it. Her guns are hers in that form (Mount and Barrel), but in the far
		// form, where a turret and its guns are one piece, the barrels' own are not shown.
		FString FineName;
		TObjectPtr<UShipFineComponent> FineHull = nullptr;
		ShipFineCore::Form FineForm = ShipFineCore::Form::Mid;
		ShipScarCore::Scars Scars; // (LayScars; empty without -TheaterSeaShipScars=1)
		// Where the fire of a ship limping out of the fight stands on her (FireSeat; metres, her own frame), once asked.
		FVector LimpSeat = FVector::ZeroVector;
		bool bLimpSeat = false;
		// The flag she flies (SetFlags): which, where on her (none where Fly is 0), its cloth, and her own way over the sea
		// (metres a second), from where she was a frame ago.
		FString Flag;
		SeaFlags::Spot FlagAt;
		SeaFlags::Cloth FlagCloth;
		bool bFlagSought = false;
		FVector FlagWas = FVector::ZeroVector, FlagWay = FVector::ZeroVector;
		// Where her decks stand (DecksOf), once asked: shared by every ship drawn with her model.
		mutable TSharedPtr<ShipDecks::Grid, ESPMode::ThreadSafe> Decks;
		// Her living crew (SetCrews): whether she has one, until when her light guns fire, and whether a fire burns on her.
		bool bCrew = false, bCrewFire = false, bCrewRung = false;
		double CrewFiresUntil = -1.0;
	};

	/** How far from the raid's aim a stage's land may lie and be drawn (metres); past it, land and ground are left out. */
	static constexpr double LandReach = 25000.0;

	FString StageKey;
	struct FHarbour
	{
		std::vector<std::vector<std::pair<double, double>>> Land;
		TArray<TArray<double>> Yard, Tanks;
	};
	FHarbour Harbour; // (SetHarbour)
	void ReadHarbour();
	FVector2D StageAim = FVector2D::ZeroVector;
	double StageTurn = 0.0;
	FVector2D BoardTarget = FVector2D::ZeroVector;
	double UnitsPerMetre = 100.0;
	bool bRaised = false;
	double Clock = 0.0;

	TArray<FColor> Palette;
	TArray<FString> PaletteNames; // (the ground pass finds its paints by name: AirGround)
	TArray<FMeshPart> Parts;
	TArray<TArray<double>> Tanks, Hangars, Palms, Yard; // as the file gives them (the yard: the historian's 1941 blocks)
	TArray<FStageRunway> Runways; // stage metres, the compass's headings
	/** The land as drawn (LandDrawn), and each runway's own mesh, by its place in Runways (ShowRunwayBy): BuildGround's. */
	std::shared_ptr<const AirGround::Drawn> Land;
	TArray<TWeakObjectPtr<UTheaterStillMesh>> RunwayMeshes;
	double SunAzimuth = 120.0, SunElevation = 25.0;
	// The ground's height on a coarse grid, in whole metres (stage metres east and north).
	double GridE0 = 0.0, GridN0 = 0.0, GridCell = 100.0;
	int32 GridCols = 0, GridRows = 0;
	TArray<int16> GridZ;
	TSharedPtr<FJsonObject> TestBook;

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;
	UPROPERTY()
	TArray<TObjectPtr<UTheaterStillMesh>> StillMeshes;
	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> ShipMeshes;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GroundInk;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> WaterInk; // (the shallows and reef: the ground's ink without its grain)
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SeaInk;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SteelInk;
	/** The moving sea's slopes (CampaignTextures::MakeWaterBumps), made once, for M_StageSea. */
	UPROPERTY()
	TObjectPtr<UTexture2D> SeaRipples;
	/** Its gusts and the surf's sets (CampaignTextures::MakeWaves: the swell, red, and the slow unevenness, alpha). */
	UPROPERTY()
	TObjectPtr<UTexture2D> SeaWaves;
	/** Its whitecaps (SeaFace::MakeFoam), made once. */
	UPROPERTY()
	TObjectPtr<UTexture2D> SeaFoam;
	/** What tears the whitecaps under an air battle (FleetSwell::MakeLace), made once, AirWaves. */
	UPROPERTY()
	TObjectPtr<UTexture2D> SeaLace;
	/** The breaking waves under an air battle (AirBreakers::Paint), made once, AirWaves. */
	UPROPERTY()
	TObjectPtr<UTexture2D> SeaBreakers;
	/** The sea battle's breaking waves' picture (RoughCaps), once it is wanted. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> SeaRough;
	/** Its shore: where the water lies calm, in a lee, open to the ocean, and how far from the edge (SeaFace::MakeShore),
	 * made from this stage's land, reef and works when it is raised. */
	UPROPERTY()
	TObjectPtr<UTexture2D> SeaShore;
	/** Where the shore picture lies on the stage (metres: its west and south edges and its side), as SeaFace::MakeShore
	 * laid it; the sea and the shallows carry where each of their points falls on it as their first texture
	 * coordinate (ShoreAt). */
	double ShoreWest = -1.0, ShoreSouth = -1.0, ShoreSpan = 2.0;
	/** The sea's wind (SetSeaWind; Raise keeps Pearl's trade wind): the true heading its waves and long patches run
	 * toward (degrees), its speed (metres a second; 0, the sea as made for the trade wind), how far the open sea's long
	 * patches tilt its face (60 as made: a low eye squeezed their tilt into stripes), and the sky it mirrors. */
	double SeaDownwind = 250.0, SeaWind = 0.0, SeaPatchTilt = 60.0;
	FLinearColor SeaSky = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);
	FVector2D SeaGrade = FVector2D(1.08, 0.87);
	/** S6 hook (ship ice): the frost the sea battle set (SetFrost); none by default. */
	ShipIce::Frost Frost;
	/** The ships' paint the sea battle asked for (SetShipPaint); today's by default. */
	ShipPaintCore::Options ShipPaint;
	/** The finer ships' meshes and their parts (SetFineShips); none by default. */
	TSharedPtr<FShipFineStore> FineShips;
	UPROPERTY()
	TArray<TObjectPtr<UShipFineComponent>> FineParts;
	ShipFineCore::Limits FineLimits;
	bool bFineAtOnce = false;
	int32 AtHand = INDEX_NONE; // (KeepAtHand)
	/** The living crews (SetCrews; Battle/AirStageCrew.cpp), and what they are drawn with. None by default. */
	TSharedPtr<FShipCrews> Crews;
	bool bCrewsOfAir = false;
	/** (SetCrews with bStations.) When the gong rang on every ship, by the crews' own clock; none yet: below 0. */
	bool bCrewStations = false;
	double CrewsRungAt = -1.0;
	/** The crews' own clock (CrewClock): how far it lies behind the battle's, whether it still falls back, and when it was last
	 * read. */
	double CrewsBehind = 0.0, CrewsReadAt = -1.0;
	bool bCrewsEase = false;
	uint64 CrewsFrame = 0;
	/** What time it is for them. A battle's quiet minutes, before anyone has fired, run at many times their pace and leap at a
	 * film's cuts; ships can be seen so, men running to their guns cannot. So until the first shot no more goes by for them than
	 * for whoever watches; from then on as much as for the battle. Only with bStations. */
	double CrewClock(double Now);
	/** Somebody fires or is struck: the quiet is over. */
	void CrewsFight() { bCrewsEase = false; }
	UPROPERTY()
	TArray<TObjectPtr<UObject>> CrewKept;
	/** (LayFine.) A ship just laid gets her crew, and her model's still figures are left out. */
	void LayCrew(FShip& Ship);
	/** (Hit, Sink.) What befell her, told to her crew. Strike as Hit's; Side as Hit's (plus her port side). */
	void CrewStruck(const FShip& Ship, const FString& Strike, double Side, double Now, int32 Roof = INDEX_NONE, const FVector& Mine = FVector::ZeroVector);
	void CrewSinks(const FShip& Ship, double Now);
	/** (Advance.) Every crew in sight, as its ship lies now. */
	void ShowCrews(double Now);
	/** The side of her that stands high as she goes, or is going to: 1 her starboard, -1 her port. */
	int32 HighSideOf(const FShip& Ship) const;
	void DropCrews();
	/** (SetGunsTurn; Battle/AirStageGuns.cpp.) Whether they turn, and the pieces they are drawn with, which go from gun to gun
	 * as the eye does. */
	bool bGunsTurn = false;
	double GunsTurnedAt = -1.0, GunsChosenAt = -1.0; // the battle's clock, and the wall's
	UPROPERTY()
	TArray<TObjectPtr<UShipFineComponent>> GunPieces;
	TArray<UShipFineComponent*> GunPiecesFree;
	/** (SetSideGuns; Battle/AirStageSideGuns.cpp.) */
	bool bSideGuns = false;
	TArray<FStageSideShot> SideShots;
	/** (TurnGuns.) Gun K of hers, one along her side, looks for a ship to fire at and follows her. True: it fires now. */
	bool ServeSideGun(FShip& Ship, int32 K, double Now);
	/** (TurnGuns.) And has fired: told to the scene. */
	void SideGunFires(FShip& Ship, int32 K);
	void SideMuzzle(const FShip& Ship, int32 K, FVector& OutMuzzle, FVector& OutBore) const;
	/** (HeavyRound.) The same of one of her main turrets. */
	bool MainGunRound(FShip& Ship, const FVector& Aim, double Now, FVector& InOutMuzzle, FVector& OutBore, bool& OutHolds);
	/** (GunsStruckBy.) Those along her side that a burst at Mine reaches are out: Reach, as far as it puts out a light gun. */
	void SideGunsStruckBy(FShip& Ship, const FVector& Mine, double Reach);
	/** (LayFine.) A ship just laid: her measured guns, before her near form is asked for. */
	void LayTurningGuns(FShip& Ship);
	/** Her light guns' places on her model, read once. */
	ShipGunPlaces::Ship& LightGunsOf(FShip& Ship) const;
	/** (Advance.) Which guns may turn, and all that do moved on and laid on their ships. */
	void TurnGuns(double Now);
	/** CutTo's, for the guns. */
	void GunsAreOn(int32 Id, const TArray<TPair<int32, FVector>>& Aims, double Now);
	/** Whether she lies so that her guns can turn. */
	bool GunsCanTurn(const FShip& Ship) const;
	/** Gun K of hers (GunsTurn's) drawn as two pieces of its own from now on; laid as it lies; and her hull drawn without those that
	 * have pieces. */
	void PartGun(FShip& Ship, int32 K);
	void LayGun(FShip& Ship, int32 K);
	void LeaveGuns(FShip& Ship);
	/** Takes back the pieces a ship's guns are drawn with, and her hull is whole again. */
	void FoldGuns(FShip& Ship);
	/** Lets go of every piece there is. */
	void DropGunPieces();
	/** The gun of Ship's that Stream fires at Aim or (bFires false) follows it with: its muzzle in the world, where its rounds go,
	 * and whether it holds its fire (LightGunAt). */
	int32 PickLightGun(int32 Id, FShip& Ship, int32 Stream, double Now, bool bFires, FVector& InOutAim, FVector& InOutMuzzle, bool& OutHolds);
	/** M_ShipSteel, where the finer ships' steel is worn, scarred, plated or lit by the sea (SetFineShips); none by default. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> WornInk = nullptr;
	bool bWornSteel = false, bScarredSteel = false, bPlatedSteel = false, bSeaLitSteel = false;
	/** (SeaLitBy.) The way to the battle's sun and its light at the water by colour, as the ships' inks were last told them. */
	FVector SeaSun = FVector::UpVector;
	FLinearColor SeaKey = FLinearColor::Black;
	void TellSeaLight(UMaterialInstanceDynamic& Hers, const FString& Name) const;
	/** (Advance.) The marks the hits' looks have left since the last frame laid on the ships they struck, and each ship's own
	 * ink told of what is new on her, or of a fire's soot that has spread. */
	void LayScars(double Now);
	/** (LayScars, SetGunsOut.) What a burst of that size row at Mine on her (her own frame, metres) does to her guns: Turret, the
	 * main one it fell on, or none. */
	void GunsStruckBy(FShip& Ship, const FString& Row, const FVector& Mine, int32 Turret);
	/** (GunsStruckBy.) Her light gun of that place (ShipGunPlaces) is out. */
	void LightGunOut(FShip& Ship, int32 Place);
	void LightGunStands(FShip& Ship, int32 Place);
	bool bGunsOut = false;
	TArray<TPair<int32, int32>> TurretsStruck;
	/** (SetFineShips.) The ink a finer ship is drawn with: her own of the worn steel, or the stage's one steel. Name and Long:
	 * her finer model's name and its length in metres, by which her plates are laid. */
	UMaterialInterface* FineInk(int32 Id, const FString& Name, double Long);
	/** The flags (SetFlags): one mesh for all the ships that fly the same one, its cloth's points laid afresh each frame. */
	UPROPERTY()
	TMap<FString, TObjectPtr<UProceduralMeshComponent>> FlagMeshes;
	bool bFlags = false;
	FVector2D FlagBreeze = FVector2D::ZeroVector;
	double FlagsAt = -1.0; // the clock when they were last laid

	TMap<int32, FShip> Ships;
	/** How each hit on a ship looks, and the details of her end (Battle/Fates). */
	FShipLooks Looks;
	bool bWholeFires = false; // (SetWholeFires)
	bool bSteelHits = false;
	bool bRocking = false;    // (SetRocking)
	bool bRockUnderWay = false;
	/** (SetRocking.) What a blow is to ShipRock, and the ship it struck told of it; and every such ship laid as she lies now. */
	void Jolt(FShip& Ship, ShipRock::Blow What, double Side, double Along, double Now, double Share = 1.0);
	void RockShips(double Now);
	/** (SetWakes.) The ships' ways through the water, and the one sheet all of their foam is laid in, afresh as often as the
	 * nearest of them wants it. */
	void LayWakes(double Now);
	/** A shell has struck ship Id: she loses some of her way, as her wake tells. */
	void WakeStruck(int32 Id, const FString& Strike);
	TSharedPtr<FStageWakes> Wakes;
	/** (SetHullSea.) The waves gone on to Now, for that eye; how a ship lies on them, so far from it (Keeps: how much of the sea's
	 * ride she still has; Speed and Came: AirWakes'; Table: how SetRocking has her lie); what they do at the ships' sides, for the
	 * foam; and the water on their plating, once they are laid. */
	void StepHull(double Now, const FVector& EyeWorld);
	ShipRock::Lean RideWaves(const FShip& Ship, double Now, double Off, double Keeps, double Speed, double Came, const ShipRock::Lean& Table);
	void TellHull(FleetWake::Scene& Out) const;
	bool HullAtSides() const;
	void DrawHull();
	void LightHull(double Brightness, const FLinearColor& Sky);
	TSharedPtr<FStageHull> HullWaves;
	/** (SetClosing.) That water gone on to Now, the ships lying as MoveShip has just laid them. */
	void StepClosing(double Now);
	TSharedPtr<FStageClosing> Closing;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> WakeMesh;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> WakeInk;
	/** The lace the sea's foam is torn by (FleetSwell::MakeLace), made the first time it is asked for. */
	UTexture2D* LaceOfSea();
	static ShipRock::Body BodyOf(const FShip& Ship);
	/** (SetWholeFires.) Ship lit from end to end: her fire, and what it leaves on a finer ship's deck. Shift: how far toward her
	 * bow it lies, a share of half her length, her own. It breaks out where she was last struck and runs from there to both ends
	 * of her (-TheaterShipFireAtOnce: all of her at once, as it was). */
	void BurnWhole(FShip& Ship, double Now);
	/** (BurnWhole.) And out of her sides, by her own openings (Battle/ShipFireMouths), in place of the fire's flames at places
	 * of its own on them. Nothing without the kit's row "hull_smoke", or on a ship with no openings known. */
	void OpenWhole(FShip& Ship, const FShipLie& Lie, bool bAtOnce);
	/** (Advance.) The fire of one that still moves, laid where she is now; and what comes out of her openings, wherever she lies. */
	void RideWhole(FShip& Ship);
	static double WholeShift(int32 Id);
	/** (Advance.) What goes off along a ship as her fire reaches it. */
	void Explosions(FShip& Ship, double Now);
	/** The columns of water by strike a scene named (SetColumnRows): none, the table's and the kit's own, as ever. */
	TMap<FString, FString> ColumnRows;
	/** The oil columns burning, by ship: how much each matters (StageParts::OilRank). */
	TMap<int32, int32> OilLit;
	static constexpr int32 MostOilFires = 8;
	/** The oil tanks (Tanks' rows) a bomb has set alight (BombOnOil): each goes up once. */
	TSet<int32> TanksAlight;
	FBattleEffects* Effects = nullptr;
	TUniquePtr<FBattleEffects> OwnEffects; // the stage test's own
	FRandomStream Shown = FRandomStream(238);
	/** Each ship's funnel tops on her fitted model (her hull's own frame, in units; W the width in metres), bow to stern. */
	TMap<int32, TArray<FVector4>> FunnelsOf;
	/** Where the older ships' decks stand (Battle/ShipDecks), read off each model the first time one is asked for; a finer
	 * ship's are kept with her mesh. */
	mutable TMap<FString, TSharedPtr<ShipDecks::Grid, ESPMode::ThreadSafe>> OlderDecks;

	/** The open sea (BuildSea): the one sheet it is laid in, or the blocks an air battle's is with tc.Speed.PlainSea at 2
	 * (Battle/PlainSea.h). For ShowSea, and for DressSea. */
	struct FSeaSheet
	{
		TWeakObjectPtr<UTheaterStillMesh> Mesh;
		PlainSea::Piece Lies; // (a block's; the one sheet's says nothing)
		bool bFar = false;    // it has the paint without whitecaps
	};
	TArray<FSeaSheet> SeaSheets;
	bool bSeaInBlocks = false;
	FVector SeaMiddle = FVector::ZeroVector; // (the blocks' middle, in this actor's frame)
	/** The painted shallows and reef over it, which have its paint. */
	TArray<TWeakObjectPtr<UTheaterStillMesh>> SeaShallows;

	/** (tc.Speed.PlainSea.) The sea without the paint that never shows in it. What the sheets are dressed for: the switch as
	 * the last frame saw it, 0 with SeaInk on all of them as they were laid. */
	int32 SeaPlainNow = 0;
	bool bSeaInkTold = true; // SeaInk was told new numbers since the plainer inks were copied from it
	double SeaFadeEnd = 0.0; // (PlainSea::FadeEnd, by the ink's numbers, in the world's units)
	/** The plainer inks, copies of SeaInk's numbers on another form of its paint. Null: that form does not fit this sea, or
	 * has not been made (Tools/build_content.sh). */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SeaPlainInk;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SeaPlainFarInk;
	/** The eye SeaSeenFrom told of. */
	bool bSeaEye = false;
	FVector SeaEyeAt = FVector::ZeroVector;
	double SeaEyeLens = 55.0, SeaEyeAspect = 1.6;
	/** Each sheet given the ink that the switch, the sea and the eye ask for, where it has another. */
	void DressSea();
	/** The plainer inks made of SeaInk, on the forms that fit this sea, with every number it has now. */
	void CopySeaInk();
	/** Whether SeaInk is the moving sea's (M_StageSea), and mirrors no sky, as in every air battle. */
	bool SeaMoves() const;
	bool SeaMirrors() const;

	/** Where ship's decks, roofs and sides stand, in metres in her own frame; null if they are not known (or with
	 * "-TheaterShipFiresAsWere", every fire at the old set heights, to compare). */
	const ShipDecks::Grid* DecksOf(const FShip& Ship) const;
	/** Where she lies now, as her looks take it (Battle/ShipLooks). */
	void LieOf(const FShip& Ship, FShipLie& Lie) const;
	bool ReadStage(const FString& Key);
	void BuildGround();
	void BuildWorks();
	void BuildSea();
	/** The moving sea (M_StageSea) for the sea and the shallows, its waves laid along the trade wind, gusts and
	 * whitecaps over it, calm where the shore shuts it in (bShore: the stage's land is drawn, so its shore is worked
	 * out; else the open sea everywhere); null where the material has not been built yet (Tools/build_content.sh), or
	 * with -TheaterFlatSea. */
	UMaterialInstanceDynamic* MovingSea(bool bShore);
	/** Where a stage point (metres east, north) falls on the shore picture: M_StageSea reads the picture there, from the
	 * mesh's own first texture coordinate (the Mac's release 2 check: placed from the world's position on the GPU, the
	 * picture missed Pearl Harbor, and the lochs drew whitecaps and no green). */
	FVector2D ShoreAt(double East, double North) const;
	void LayShip(const FStageShip& Given);
	void MoveShip(FShip& Ship, double Now);
	/** The side she lists to as she goes down (1: her port side down), and all that lays her then. */
	static double EndSideOf(const FShip& Ship);
	static ShipEnd::Hers EndOf(const FShip& Ship);
	bool bLastBreath = false;
	void Breathe(FShip& Ship, const FVector& At, double T); // (LastBreath)
	void BurnOil(FShip& Ship, double Now); // her oil set burning on the water where she is now
	/** Each ship's near or far model by how far the camera is from her (Advance). */
	void ShowNearOrFar();
	/** Where the player sees from, for what is shown nearer or farther: the camera as the last frame left it, or CutTo's. False
	 * while there is none. */
	struct FEyeSeen
	{
		FVector At = FVector::ZeroVector, Ahead = FVector::ForwardVector; // world
		double Lens = 60.0; // degrees across
		int32 Wide = 0, Tall = 0; // the view, in pixels
	};
	bool EyeNow(FEyeSeen& Out) const;
	const FEyeSeen* EyeCut = nullptr; // (only within CutTo)
	/** (SetFineShips.) Lays a ship with her finer model, her Hull made and her turrets on it; false, with nothing made, where
	 * the game has none for her, and she is laid as ever. */
	bool LayFine(FShip& Ship);
	/** (SetFineShips.) Each finer ship's form by how long she stands in the picture, and what of her is shown (Advance). */
	void ShowFine();
	/** (SetFlags.) Every flag moved on to the clock and laid where its ship is now. */
	void ShowFlags();
	/** (SetFineShips.) A finer ship's parts drawn in a form: false where its mesh is not in hand. */
	bool DrawFine(FShip& Ship, ShipFineCore::Form Which);
	void Blast(FShip& Ship, bool bBig, double Now);
	/** Her model cut in two at her Cut: her hull keeps what is abaft it, her Fore takes what is forward of it. */
	void PartHull(FShip& Ship);

	FVector2D StageToBoard(const FVector2D& Stage) const;
	FVector2D BoardToStage(const FVector2D& Board) const;
	FVector BoardToLocal(const FVector2D& Board, double ZMetres) const;
	FVector StageToLocal(const FVector& Stage) const;
	FVector StageToWorld(const FVector& Stage) const;
	double StageHeight(double East, double North) const;
	/** The floor a ship lies on at a stage point if it is inside a dock's basin (metres up from the sea), else 0. */
	double DockFloor(const FVector2D& Stage) const;
	double HeadingToYaw(double BoardHeading) const;

	// The stage test.
	struct FTestShot
	{
		FString Name;
		double At = 0.0;
		FVector Eye = FVector::ZeroVector, Look = FVector::ZeroVector; // stage metres
		double Lens = 50.0;
	};
	struct FTestBeat
	{
		double At = 0.0;
		int32 Ship = 0;
		FString What, How;
		bool bBig = false;
	};
	bool bTest = false;
	FString PendingTest;
	FString TestFolder;
	double TestStart = -1.0;
	TArray<FTestShot> TestShots;
	TArray<FTestBeat> TestBeats;
	int32 NextShot = 0, NextBeat = 0;
	double ShotTakenAt = -1.0;
	UPROPERTY()
	TObjectPtr<ACameraActor> TestCamera;
	void StartTest(const FString& Key);
	void TestPlan();
	void TestTick();
	/** A picture run that cannot go on (no stage file, no camera): says why and quits rather than hang. */
	void QuitTest(const FString& Why);
};
