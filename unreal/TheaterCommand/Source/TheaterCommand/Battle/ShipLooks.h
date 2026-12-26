#pragma once

#include "CoreMinimal.h"
#include "Battle/Fates.h"

class FBattleEffects;
namespace ShipDecks
{
	struct Grid;
}
namespace ShipOpenings
{
	class Table;
}

/** Where a ship lies when a step of her look plays (the scene's own frame: she may have moved since the hit). */
struct FShipLie
{
	FTransform World = FTransform::Identity; // the scene's frame to the world's
	FVector Base = FVector::ZeroVector;      // in the scene's frame: her waterline amidships, where she lies now
	double SeaZ = 0.0;                       // in the scene's frame: the sea's face (her waterline before she settled)
	double Yaw = 0.0;                        // degrees: her model's bow (-X) turned along her heading
	double Long = 100.0, Beam = 12.0, High = 20.0; // metres
	double UnitsPerMetre = 100.0;
	FVector Goes = FVector::ZeroVector;      // in the world: how fast she goes, units a second (none where she lies still)
	bool bSteel = false;                     // every burst on her is one on steel (AAirStage::SetWholeFires)
	// (from 23 December 2026, the owner: "the fire on the ship is floating in the air". Until then every fire, leak and burst
	// was put at a third of her height, at most 9 m, over her waterline whatever ship she was, and stayed upright over it
	// while she listed, rolled over and went down)
	double Pitch = 0.0, Roll = 0.0;             // degrees: how her hull is drawn leaning, as its own turn has them
	bool bBroken = false;                       // broken in two: what is forward of CutAt (metres along her) leans by ForePitch
	double CutAt = 0.0, ForePitch = 0.0;
	double ForeRoll = 0.0;                      // (and her fore part's roll: her own, but where a magazine tore her, ShipTorn)
	FVector ForeOff = FVector::ZeroVector, RestOff = FVector::ZeroVector; // (scene units, there: how far each part's middle has moved as it turned about its torn end)
	bool bAtSea = true;                         // else in harbour: she settles on the bottom, her upperworks out, and burns on
	const ShipDecks::Grid* Decks = nullptr;     // where her decks and sides stand; none: the old heights, never put out by the sea
	const FString* Model = nullptr;             // her finer model's name, by which Battle/ShipOpenings knows her; none: an older ship
	bool bFunnel = false;                       // her funnel's top nearest amidships, on her (metres, as Decks)
	FVector Funnel = FVector::ZeroVector;
};

/**
 * How the hits on a scene's ships look (Battle/Fates: Brian, 20 November, "i want this same thing for naval and ground
 * battles"): the set-piece air battle's stage now (AAirStage), the fleet action's scene when it comes.
 *
 * A hit she survives no longer looks the same each time: a fire her crew put out in a minute or two, a fire that
 * spreads, a torpedo's flooding that lists her toward the hit until her crew counter-flood, steam from an engine room,
 * a bomb bursting harmlessly on a battleship's armour, a carrier's deck park going up plane by plane. Her end stays
 * exactly the one the numbers name (the dispatch says it); only its details vary: which side she rolls to (the side she
 * was flooding on), bow or stern first, how fast, which magazine, where she breaks.
 *
 * Looks only, and its own dice: nothing the battle counts, records or says changes. The steps are played on the
 * effects kit; the kit's newer calls (Steam, CookOff, Burn with an id and BurnOut, Glance) are made only where the kit
 * has them, so this builds on the kit as it is today and after. Until then a step that has no call is left out, never
 * drawn with a stand-in (the effects artist, 20 November 14:39Z), apart from a deck park's pops, drawn as small bursts.
 * At most MostFires fires burn on one ship and MostFiresAll on the scene (the Pearl Harbor stage's room); at most
 * MostLeaks steam leaks and MostCookOffs cook-offs run at once on the scene (the pre-check's probe of the kit's room,
 * 20 November 17:44Z: all the new calls at once on six burning ships reached the room's edge).
 *
 * On a ship under way her fires, leaks and cook-offs ride with her (the kit's BurnMove, SteamMove, CookOffMove, where
 * the kit has them): Advance moves each once a frame from where she lies, and once more with no velocity when she
 * stops. A ship lying still, as at Pearl Harbor, is never moved.
 */
class FShipLooks
{
public:
	/** Reads Content/Data/Battle/fates.json; false, with a warning, if it cannot (the scene keeps its plain looks). */
	bool Begin(uint64 Seed);
	bool IsReady() const { return Picker.IsValid(); }
	void End();

	/** A hit she survives (air:ship-hit). Strike: the air battle's "torpedo", "dive", "level" or "bomb". Hurt: 0..1.
	 * ColumnRow: the effects kit's size row for a column of water the look throws beside her, in place of the table's
	 * (a scene's naval rows, AAirStage::SetColumnRows); empty, the table's, as ever.
	 * Side: the side she was struck on, as she is drawn (+1 her model's +Y, the side a list plus lowers; -1 her -Y:
	 * Battle/ShipTrueSide), her look turned to it after it is drawn, so nothing drawn changes; and kept as her side
	 * (SideOf), the side her end rolls to, whether her look names a side or not. 0 (the air battle's, and the sea scene's
	 * unless -TheaterSeaTrueSide=1), the side her look drew. */
	void Hit(int32 Id, const FString& Class, const FString& Strike, bool bHarbour, double Hurt, double Now, const FString& ColumnRow = FString(), double Side = 0.0);
	/** She leaves the fight (the sea scene's LeaveLine, under -TheaterSeaLimpLooks=1 only; the air scene never calls it): one
	 * of the table's looks for a ship out of the fight ("out": burning as she turns away, her bow stove in, steam), which no
	 * hit plays. Strike: the last that struck her (her family's look, as Hit's; empty, a bomb's). Side as Hit's: the stage
	 * gives SideOf, the side her looks have her on already. Drawn from a picker of its own (OutPicker), so every hit's and
	 * end's look, on every ship, is drawn as it would be without it. Nothing if her end has come. */
	void Out(int32 Id, const FString& Class, const FString& Strike, bool bHarbour, double Hurt, double Now, double Side = 0.0);
	/** Her end as the numbers name it (How). The look's dials, for the scene's own act of that end: side (-1 or 1),
	 * pace (her end's times multiplied by it), end ("bow", "stern", "even", "fore", "aft"), roll, cut. Null if none;
	 * read it at once (the next Sink may move it). */
	const Fates::Fate* Sink(int32 Id, const FString& Class, const FString& How, bool bHarbour, double Now);

	/** The test reel (-TheaterStageReel): every look a ship of Class that survives her hit can show, as "key|strike". */
	TArray<FString> ReelOf(const FString& Class, bool bHarbour) const;
	/** Plays one look of the reel on ship Id, alone (her pose and what was still to come cleared); its key, or empty. */
	FString Reel(int32 Id, const FString& Class, const FString& KeyAndStrike, bool bHarbour, double Now);
	/** The effects kit was cleared (FBattleEffects::Clear): what the looks had running on it is forgotten, and their
	 * steps still to come dropped. The ships' list, trim and settle stay. */
	void Cleared();
	/** For the looks reel's camera: where her last reel look acts, as a share of her length from amidships (minus toward
	 * the bow) and metres above her waterline, and the side it acts on (1 starboard, -1 port). */
	bool ReelAim(int32 Id, double High, double& OutAlong, double& OutUp, double& OutSide) const;

	/** Plays the steps now due, and moves what rides with a ship under way. Once a frame, before the kit's Tick. LieOf:
	 * where ship Id lies now (false: she is gone, her steps are dropped). */
	void Advance(double Now, FBattleEffects* Effects, TFunctionRef<bool(int32, FShipLie&)> LieOf);

	/** Ship Id gone under the sea and not lost (a boat dived): what her hits' looks had still to come gives way and their
	 * fires go out under the sea, as at an end at sea, the burst of a hit that has just landed still shown; her list, trim
	 * and settle stay. Called each frame she is down. */
	void PutOut(int32 Id, double Now);
	/** Her list (degrees, plus toward her +Y side), trim (degrees, plus down by the bow) and settle (metres) now. */
	bool Pose(int32 Id, double Now, double& OutList, double& OutTrim, double& OutSettle) const;
	/** What a step of a look leaves on her for good (the row "shipscars"): kept from KeepMarks(true) on, for the scene to take
	 * each frame after Advance and lay on her steel (Battle/ShipScarCore). Places in her own frame, metres, as FShipLie's. */
	struct FMark
	{
		enum class EWhat : uint8
		{
			Burst,  // where a shell or a bomb burst on her
			Side,   // where that shell went in at her side
			Fire,   // where a fire burns
			Torpedo // where a torpedo tore her open, at her waterline
		};
		int32 Ship = 0;
		EWhat What = EWhat::Burst;
		FVector Mine = FVector::ZeroVector;
		FString Row;           // (Burst, Side) the kit's size row it burst with
		double Across = 0.0;   // (Fire) metres
		bool bHolds = false;   // (Burst) on armour that held
		double Chance = 0.5;   // 0 to 1, its own: no two alike
	};
	void KeepMarks(bool bOn) { bMarks = bOn; Marks.Reset(); }
	TArray<FMark> TakeMarks() { return MoveTemp(Marks); }

	/** The side her looks have her flooding on (-1 or 1), or 0 if none yet. */
	double SideOf(int32 Id) const;
	/** Where along her the last blow landed that threw up a burst, a column or a fire: a share of her length from amidships,
	 * minus toward her bow. False: none yet. */
	bool StruckAt(int32 Id, double& OutShare) const;
	/** Fires burning on her now, her looks' and the scene's own; AddFire counts one of the scene's own. */
	int32 FiresOn(int32 Id, double Now) const;
	/** Those that ride with her: where each stands in her own frame, as FireSeat has it (metres), and W: how wide it is. */
	void FiresAt(int32 Id, double Now, TArray<FVector4>& Out) const;
	void AddFire(int32 Id, double Until);
	/** Lights a fire of the scene's own on her, Across metres wide, Share of her length from amidships (minus toward her bow):
	 * on her deck there as she lies, riding with her and going under with her like any her looks light. bCounts: one of the
	 * fires FiresOn counts (AddFire). */
	void Light(int32 Id, const FShipLie& Lie, double Share, double Across, double Seconds, double Now, FBattleEffects* Effects, bool bCounts);
	/** Where a fire Across metres wide stands on her, Share of her length from amidships: in her own frame (metres). */
	static FVector FireSeat(const FShipLie& Lie, double Share, double Across);
	/** A place (a way) in her own frame, metres, in the world where she lies: leaning, settled, or broken as she is drawn. */
	static FVector InWorld(const FShipLie& Lie, const FVector& Mine);
	/** What a blow of Kind tears off a ship that lies so, thrown up from WorldAt (the kit's ShipBits; a kit whose recipe has
	 * no row for it throws nothing). Outboard: the way out from her side where it came through that. */
	static void Bits(const FShipLie& Lie, FBattleEffects* Effects, const FVector& WorldAt, const FString& Kind, const FVector& Outboard);
	static FVector WayInWorld(const FShipLie& Lie, const FVector& Mine);
	/** One of her gun turrets put out for good (AAirStage::GunOut), at Mine on its roof, its guns pointing along Way: the shell's
	 * burst on its steel (Kind the kit's size row), what that tears off, and the smoke and fire that come out of the hole for
	 * Seconds (none: only the burst). Across: how wide the hole is, metres. */
	void TurretOut(int32 Id, const FShipLie& Lie, const FVector& Mine, const FVector& Way, const FString& Kind, double Across, double Seconds, double Now, FBattleEffects* Effects);
	/** Every finer ship's portholes, doors, shutters and lifts (Content/Data/Battle/ship-openings.json), read when it is first
	 * asked for and kept: Advance asks as soon as the kit can draw smoke out of them, so that no hit waits for it. Empty, with a
	 * warning, if the file cannot be read. */
	static const ShipOpenings::Table& Openings();
	/** How far over the sea's face a place on her stands now (metres; under 0, under it). */
	static double OverSea(const FShipLie& Lie, const FVector& Mine);

	static constexpr int32 MostFires = 5;
	static constexpr int32 MostFiresAll = 20;
	static constexpr int32 MostLeaks = 6;
	static constexpr int32 MostCookOffs = 3;
	static constexpr int32 MostHoles = 2, MostHolesAll = 10; // holes that smoke, on one ship and on the scene
	static constexpr int32 MostMouths = 7, MostMouthsAll = 21; // and her openings that do (Battle/ShipOpenings)
	/** How long a fire's smoke goes on after its flames, for it to ride with her that long: the kit's fire.column_s
	 * (600 s, its default; the pre-check, 21 November 13:44Z: dropped sooner, a moving ship's fire smoked on from open
	 * water up to 7 km astern) and a margin. */
	static constexpr double FireSmokeSeconds = 620.0;
	static constexpr int32 MostGlancesFrame = 2; // glancing shots begun in one frame; the rest wait a frame

private:
	struct FDue
	{
		double At = 0.0;
		int32 Ship = 0;
		Fates::Beat Step;
		uint32 Mix = 0; // (a number of the step's own, for where on the deck "deck" falls)
		bool bShell = false, bTorpedo = false, bHolds = false; // what struck her, and whether her armour held (FMark)
	};
	/** A hole in her side: where the shell of a burst on her came in, or a torpedo's at her waterline. */
	struct FTorn
	{
		bool bHas = false, bTorpedo = false;
		FVector Mine = FVector::ZeroVector; // on her plating, in her own frame
		double Hand = 1.0;                  // the side it is in
	};
	/** The one that goes with a burst (or a column) at Mine; none for what did not come through her side. */
	static FTorn TornOf(const FDue& Item, const FShipLie& Lie, const FVector& Mine, double Side);
	TUniquePtr<Fates::Table> Table;
	TUniquePtr<Fates::Director> Picker;
	TUniquePtr<Fates::Director> OutPicker; // (Out's own: its draws never move the hits' and ends' picker on)
	TArray<FDue> Due;
	TMap<int32, Fates::Hull> Hulls;
	TMap<int32, double> Sides;
	TMap<int32, double> StruckShares; // by ship: StruckAt
	TMap<int32, TArray<double>> Fires; // by ship: when each fire she has stops
	TMap<int32, Fates::Fate> Ends;
	TMap<int32, FString> ReelAt; // by ship: the place her last reel look acts at (Reel)
	TMap<int32, TArray<int32>> Burns; // by ship: the ids of the fires her looks lit, where the kit takes ids
	TMap<int32, TArray<int32>> Leaks; // by ship: the ids of her steam leaks, where the kit has steam
	TArray<double> LeakStops, CookStops; // on the scene: when each running leak and cook-off ends
	/** A fire, a leak or a cook-off her look lit with an id, riding with her while she is under way. */
	struct FRider
	{
		int32 Ship = 0;
		uint8 What = 0;                      // 0 a fire, 1 a leak, 2 a cook-off, 3 a hole that smokes, 4 an opening that does
		int32 Id = 0;                        // its id in the kit
		FVector Mine = FVector::ZeroVector;  // where on her, in her own frame (metres: along, plus astern; across,
		                                     // plus to starboard; up from her waterline)
		FVector Way = FVector::UpVector;     // the way out of it, in her own frame
		double Across = 0.0;                 // a fire: how wide, metres
		double Until = 0.0;                  // when it is over
		double Stops = 0.0;                  // a fire that Fires counts: when it counts it over
		FVector Last = FVector::ZeroVector;  // its world place at the last frame
		FVector LastWay = FVector::UpVector; // and its way out then
		double LastAt = 0.0;
		bool bMoving = false;                // the kit last heard it moving
	};
	TArray<FRider> Riders;
	int32 NextCook = 0;
	FBattleEffects* Kit = nullptr;    // the kit the last Advance played on (to stop her steam between plays)
	int32 NextBurn = 0;
	int32 NextHole = 0;
	int32 NextMouth = 0;
	bool bMarks = false;
	TArray<FMark> Marks;

	/** Weapon: the table's, what struck her ("shell_heavy", "torpedo"...); empty for a look no blow of its own plays. */
	void Queue(int32 Id, const Fates::Fate& Look, double Now, bool bBurstsOnly = false, const std::string& Weapon = std::string());
	/** Keeps the marks of the step just played (KeepMarks): Mine where it burst, Before where its look asked for it. */
	void Mark(const FDue& Item, const FShipLie& Lie, const FVector& Mine, const FVector& Before, double Side);
	static bool IsBurst(const Fates::Beat& Step);
	void GiveWay(int32 Id, bool bUnder, double Now, bool bKeepOuts = false);
	void StopLeaks(int32 Id);
	void Ride(int32 Ship, uint8 What, int32 Id, const FShipLie& Lie, const FVector& Mine, const FVector& Way, double Now, double Until, double Stops = 0.0, double Across = 0.0);
	/** The sea over a fire, a leak or a cook-off: put out, and left where it was last. */
	void Drown(const FRider& Rider, FBattleEffects* Effects);
	/** The hole a hit of Size (the kit's word for it) left at Mine on her smokes on, riding with her, where the kit's recipe has it;
	 * and so do the portholes, doors and shutters about it, each when the smoke has come to it (the owner, 25 December 2026:
	 * "Shouldn't smoke be coming out of the windows? It's not just coming out a random side of the ship"). Torn: the hole in her
	 * side it went in by, where it has one: that smokes too, out along her plating. Mix: the step's own chance. */
	void Smoke(int32 Id, const FShipLie& Lie, const FVector& Mine, const FString& Size, uint32 Mix, const FTorn& Torn, double Now, FBattleEffects* Effects);
	/** The oldest of what smokes of one kind goes out where another has no room, on ship Id or (no Id) on the scene. */
	void Room(uint8 What, int32 Id, int32 Most, FBattleEffects* Effects);
	void Play(const FDue& Step, const FShipLie& Lie, FBattleEffects* Effects, double Now);
	int32 FiresAll(double Now) const;
};
