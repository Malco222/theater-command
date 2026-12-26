#pragma once

#include "CoreMinimal.h"

namespace ShipPaintCore { struct Options; }

/**
 * Small models for the army pieces, made in code: a rifleman, a tank, a field
 * gun, a lorry, a horseman, a mountain soldier by his rock, a bunker.
 *
 * They are the kind of figure a board game is sold with: simple, moulded in the
 * nation's colour, with the working parts picked out darker. Each is built from
 * boxes, cylinders and balls straight into one mesh, so a whole piece (its
 * counters, its figures, its pole) is drawn in one go however many figures
 * stand on it. Sculpted models can replace them later: everything that uses a
 * figure only asks for "the figure for this kind of corps".
 *
 * All sizes are in the caller's units, with the figure standing on z = 0 and
 * facing along -X (toward whoever is looking at the piece).
 */
struct FMiniatureMesh
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FColor> Colors;
	/** With the row flyPlaneGrit on, a dirtied aircraft's shine: the share each point keeps under its dirt (AirGrit::
	 * ShineKept), one a point, for the air battle's own finish on her (its SheenOnto). Empty for everything else. */
	TArray<float> GritShine;

	/**
	 * (fleets) The wake of ships under way: foam lying on the water, in a mesh of its own that is drawn see-through
	 * over the sea. A point's colour says how white the foam is (red), how whole it still is (green: 1 unbroken by
	 * the stern, falling as it breaks into streaks) and how much of it there is (alpha: nothing at a soft edge). Its
	 * texture coordinate runs astern and across, in ship's beams, so that the streaks are in scale with the ship.
	 */
	struct FWakeMesh
	{
		TArray<FVector> Vertices;
		TArray<int32> Triangles;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<FColor> Colors;
		TArray<float> Beams; // (torn foam only, bLaceWake: the beam of the ship each point is of, the measure of its UV)
		int32 Add(const FVector& At, const FVector2D& UV, double White, double Whole, double Much, bool bBand = false); // (a point of the pale band under the foam says so in its blue)
		void Quad(int32 A, int32 B, int32 C, int32 D);
	};
	/** Two wakes for a fleet at sea: on patrol, and on passage between seas (half as long again). */
	FWakeMesh Wake[2];

	/**
	 * (fleets; release 2, a fleet under way) Which part of the mesh each ship of a fleet is: her points and her
	 * triangles' corners, each a run of the arrays above; her middle on the water; the way her bows point (flat, a
	 * unit); her length and beam; and her class as Campaign/ShipRide.h counts them (0 battleship, 1 carrier,
	 * 2 cruiser, 3 destroyer, 4 submarine). So that a piece can give each ship a small mesh of her own, to heel in
	 * her turn and ride the swell. Filled by Fleet, empty for everything else.
	 */
	struct FShip
	{
		int32 FirstVertex = 0, VertexCount = 0, FirstIndex = 0, IndexCount = 0;
		FVector Middle = FVector::ZeroVector;
		FVector Ahead = FVector(0.0, 1.0, 0.0);
		double Long = 0.0, Beam = 0.0;
		int32 Class = 2;
		int32 FirstFunnel = 0, FunnelCount = 0; // (release 2, funnel smoke) which of FunnelTops are hers
	};
	TArray<FShip> Ships;
	/**
	 * (Release 2, funnel smoke: Campaign/ShipSmoke.h.) Where each funnel of a ship ends, at the middle of its top: noted
	 * by the ship builders as they build one (Campaign/CampaignShips.cpp) and carried by Stamp, for the campaign map's
	 * piece whose ships smoke. No point of any mesh is made or moved for it, and nothing else reads it.
	 */
	TArray<FVector> FunnelTops;

	/**
	 * (3D air battles, Battle/AirBattleSkins.inl; AIR-SCENE.md item 138.) Where a number stands on an aircraft's side: the run
	 * of the points above that it is drawn with, its middle, its height and the way it faces, for a battle to give each
	 * aircraft one of her own in that place. Noted by PaintedNumerals and carried by Stamp; nothing is drawn by it.
	 */
	struct FNumberAt
	{
		int32 First = 0, End = 0;
		FVector Where = FVector::ZeroVector, Facing = FVector::RightVector;
		double High = 0.0;
	};
	TArray<FNumberAt> Numbers;

	/** A box, given its middle, its size, and how far it is turned about the upright axis (degrees). */
	void Box(const FVector& Center, const FVector& Size, const FLinearColor& Colour, double Turn = 0.0, double Tip = 0.0);

	/** An upright cylinder or cone standing on Base: radius at the foot, radius at the top, height. */
	void Pillar(const FVector& Base, double FootRadius, double TopRadius, double Height, const FLinearColor& Colour, int32 Sides = 12);

	/** A rod from one point to another. */
	void Rod(const FVector& From, const FVector& To, double Radius, const FLinearColor& Colour, int32 Sides = 6);

	/** A rod that tapers from one end to the other: an arm, a leg, a rifle's stock. */
	void Limb(const FVector& From, const FVector& To, double FromRadius, double ToRadius, const FLinearColor& Colour, int32 Sides = 8, bool bEnds = true);

	/** A ball, or an egg if Size is not the same each way. */
	void Ball(const FVector& Center, const FVector& Size, const FLinearColor& Colour, int32 Rings = 6, int32 Sides = 10);

	/** A flat shape with upright sides: an outline (in the figure's own plan, x forward, y to its right) raised from Foot to Top. */
	void Slab(const FVector& Where, double Scale, double Turn, const TArray<FVector2D>& Outline, double Foot, double Top, const FLinearColor& Colour);

	// ---- Shapes for building real vehicles from their measurements. Each is set out from Where, turned by Turn,
	// with the vehicle's own x forward, y to its right and z up, in units of Scale (a metre of the real thing).

	/** A side view pushed through the vehicle's width: an outline in (forward, up), from Right0 to Right1 across. */
	void Profile(const FVector& Where, double Scale, double Turn, const TArray<FVector2D>& SideOutline, double Right0, double Right1, const FLinearColor& Colour);

	/** A shape that changes from one plan to another as it rises: two outlines of the same number of points, in (forward, right), at two heights. */
	void Loft(const FVector& Where, double Scale, double Turn, const TArray<FVector2D>& Foot, double FootHeight, const TArray<FVector2D>& Head, double HeadHeight, const FLinearColor& Colour);

	/**
	 * A shape built up in layers: a plan outline (forward, right) at each height, all of the same number of
	 * points. Flat-sided for welded plate; bSmooth rounds it into one skin, for cast armour.
	 */
	void Stack(const FVector& Where, double Scale, double Turn, const TArray<TArray<FVector2D>>& Plans, const TArray<double>& Heights, const FLinearColor& Colour, bool bSmooth);

	/** A flat disc facing the way given: the face of a wheel, the lens of a lamp. */
	void Disc(const FVector& Center, const FVector& Facing, double Radius, const FLinearColor& Colour, int32 Sides = 12);

	/**
	 * A national marking (as WingMarking) painted on a surface that faces the way given: the side of a hull, a
	 * turret roof. Curve wraps it round a surface that is rounded top to bottom, such as the side of a
	 * fuselage: it is the radius of that roundness.
	 */
	void Marking(const FVector& Where, double Radius, const FString& Tag, const FVector& Facing, double Curve = 0.0, bool bMirror = false);

	/**
	 * Marks where a finished vehicle (built nose toward -X, in metres) is knocked about, for the pieces' material:
	 * its nose, its track guards and its hatches take their alpha down from a half toward nothing, and there the
	 * paint chips most. With bAll every point is taken for painted metal; otherwise only those already marked so.
	 */
	void MarkWear(bool bAll, double Roof = 0.0);
	/** A number painted on a surface that faces the way given, as a marking is: plain white figures, read from outside. */
	void Numerals(const FVector& Where, double High, int32 Number, const FVector& Facing);
	/** A number painted with a brush, round where a figure is round: an aircraft's side number. */
	void PaintedNumerals(const FVector& Where, double High, int32 Number, const FVector& Facing, const FLinearColor& Ink);
	/** Copies a finished model into this mesh, at a place, to a size, turned. */
	void Stamp(const FMiniatureMesh& Model, const FVector& Where, double Scale, double Turn);

	/**
	 * A model sculpted outside the game by a script (art fix 12: "TrialTank", made by Tools/build_tank.py with
	 * Blender) and read from Content/Models: set down at a place, to the game's scale, in the nation's paint.
	 * bFar gives its plainer form for the far zoom. False if there is no such model on this machine.
	 */
	bool Sculpted(const FString& Name, const FString& Tag, const FVector& Where, double Metre, double Turn, bool bFar = false, const TArray<FLinearColor>* Kit = nullptr);
	/**
	 * Which of a sculpted aircraft's paints by date (its file's "schemes") stands in the painter's month: 0 for its own
	 * colours, else one more than the scheme's place in its file. Name as Vehicle() takes it, "Mustang" or
	 * "Mustang:USA". A model not read yet is read first (its far form). For a cache of shapes that must not hand out
	 * one painted for another month.
	 */
	static int32 SchemeOf(const FString& Name);
	/** Set from the command line ("-TheaterTrialTank"): armoured pieces show the trial tank in place of the nation's code-built one, to be judged beside it. */
	static bool bTrialTank;
	/** Set from the command line ("-TheaterOldPieces"): the pieces as they were before art fix 12 (plain bases, small figures in ranks, unweathered paint), to be photographed beside the new. */
	static bool bOldPieces;
	/** Set from the command line ("-TheaterCodeBuilt"): the vehicles built in code are shown even where a sculpted model of the same name exists. */
	static bool bCodeBuilt;
	/** Set by the air battle while it builds a torpedo group's aircraft: a model whose file carries both loads (its
	 * "loads", torpedo and bombs: the Kate, the Devastator, the Nell, the Betty) is drawn with its torpedo and without its
	 * bombs. Otherwise such a model is drawn with its bombs, as every aircraft on the campaign map is. */
	static bool bTorpedoLoad;
	/**
	 * (Speed, 26 December 2026.) Set while the campaign map builds the ships of a fleet, or one that is lost, with
	 * tc.Speed.DeckPlanes on: the aircraft on their decks are built in the form of the map's own formations and not in the
	 * cards' fine one. Never set for a card, a parade or a battle. DecksWanted is the switch, on the game's thread.
	 */
	static bool bDecksPlain;
	static bool DecksWanted();
	/**
	 * (Release 2, the row trueships; Campaign/CampaignTrueShips.cpp.) Set while a ship of the campaign map is painted for a navy
	 * that sails another's ships, or the plain ones: what the grey of her file's hull and of its upper works is multiplied by, to be
	 * the grey the map has always given that navy. Never set for a card or a battle.
	 */
	static bool bShipCoat;
	static FLinearColor ShipHullBy, ShipUpperBy;
	/** With it, what her decks' planks and her steel decks are painted: a deck of the map, weathered, in place of her file's fresh one. */
	static FLinearColor ShipPlanksAs, ShipDeckAs;
	/** The greys of a navy's hulls and upper works (Campaign/CampaignShips.cpp, LiveryOf). */
	static void NavyGreys(const FString& Tag, FLinearColor& OutHull, FLinearColor& OutUpper);
	/** Set by the air battle while it builds its aircraft with the Battle rules card's "Wing marks lie on the skin" on (row
	 * flyMarkFit, Battle/AirLooks.h): each of an aircraft's flat national marks is laid onto the curve of its skin
	 * (AirLooks::Drape), and the model so painted is kept apart. Otherwise the marks are flat discs, as before. */
	static bool bMarkFit;
	/** Set by the air battle while it builds the new B-17 for a group whose division painted its letter on a white triangle
	 * (AirHullOwn::OnTriangle): her file's mark USA-GROUP is laid as one, and the model so painted is kept apart. */
	static bool bGroupTriangle;
	/** Set by the air battle while it builds its aircraft with the Battle rules card's "Planes shaded in their corners" on
	 * (row flyPlaneShade; Brian, 15 December 2026: "use blender or whatever you need to help improving the graphics to make
	 * it look even more realistic"): each point of an aircraft is painted in its colour times its file's `shade`, 0 to 1,
	 * the light that cannot reach into its corners and the grime of service, baked by Blender (Tools/plane_shade.py); the
	 * model so painted is kept apart. PlaneShadeBy is how much of the file's shade is taken (1: all of it). Otherwise, and
	 * for a file with no shade, every aircraft is painted as before, to the byte, as every aircraft on the map is. */
	static bool bPlaneShade;
	static float PlaneShadeBy;
	/** Set by the sea battle's stage while it lays a ship (AAirStage::LayShip through its HullModel, from the sea battle's own
	 * switches; the ship detail plan's round 1): how a battle model's ship is painted point by point (Battle/ShipPaintCore:
	 * the file's shade, the rust ramp). As made, today's paint: the campaign map, Pearl Harbor, Midway and the air battles
	 * never set it, and a model painted under it is kept apart from today's (its cache key says so). */
	static ShipPaintCore::Options ShipPaint;
	/** Set by the air battle while it builds its aircraft with the Battle rules card's "Aircraft that look flown" on (row
	 * flyPlaneGrit; Brian, 23 December 2026: "remember i want it to be gritty and dark not pristine unless they are
	 * hit"): each point of an aircraft is painted with what a season's flying leaves on it (Battle/AirGrit.h: her file's
	 * own stains brought up to where they show, a streaked film of grime, dirt in her seams, her panels a little apart
	 * in tone), her markings with the dirt of the skin under them, and the model so painted is kept apart. PlaneGritBy
	 * is AirGrit::Law's five numbers in its order (the stains, the film, the lines, the tone, the markings; 1: as built).
	 * Otherwise every aircraft is painted as before, to the byte, as every aircraft on the map is. */
	static bool bPlaneGrit;
	static double PlaneGritBy[5];
	/** Which share of that dirt the aircraft being built flies with (AirGrit::Law's Own, 0 to AirGrit::OwnMany - 1; Brian,
	 * 23 December 2026: "dont have all the planes the same levels of dirty. i dont want them all to look exactly the
	 * same"): 0 the type's dirt as built, and each share a painted model kept apart, as each strength is. */
	static int32 PlaneGritOwn;

	/**
	 * A real vehicle, built from its measurements: "PanzerIV", "T34", "Sherman", "Matilda". Metre is the size
	 * of a real metre on the table, so everything set out with the same Metre is in scale with everything
	 * else. False if there is no model of that name.
	 */
	bool Vehicle(const FString& Name, const FVector& Where, double Metre, double Turn = 0.0, bool bFine = true);

	/** The tank a nation's armour is known by, or nothing if none is modelled yet for it. */
	static FString MainTankOf(const FString& Tag);
	/** The heavy tank a nation's heavy tank corps is known by in the campaign's year, or nothing: it then stands as the line tank. */
	static FString HeavyTankOf(const FString& Tag);

	/** The year the campaign has reached: an army's tanks are those its nation had by then (the Tiger from 1943). */
	static int32 Year;
	/** By nation, the year its own designers have reached for tanks (X), fighters (Y) and bombers (Z): research moves it. */
	static TMap<FString, FIntVector> DesignYears;
	/** The year that counts for a nation's models of one branch (0 tanks, 1 fighters, 2 bombers): its own designers' if it has any. */
	static int32 YearOf(const FString& Tag, int32 Branch);
	bool MainTank(const FVector& Where, double Metre, const FString& Tag, double Turn = 0.0, bool bFine = true);

	/** The field gun a nation's artillery is known by, and what its motorised troops ride in: names for Vehicle(). */
	static FString MainGunOf(const FString& Tag);
	static FString MainCarrierOf(const FString& Tag);
	/**
	 * (Release 2, Quick building) The weapon a nation's gun crews serve in the campaign's year, as the land battle gives
	 * it to them (LandTeamGun::FileFor; the rules' atGunOf): its file in Content/Models/Battle ("HmgMG34"). Kind: "mg" its
	 * heavy machine gun, "mor" its mortar, "at" its anti-tank gun.
	 */
	static FString CrewGunOf(const FString& Tag, const FString& Kind);

	/**
	 * A nation's infantryman, 1.75 m tall when Metre is a real metre: his helmet, uniform, boots, kit and rifle
	 * as his army wore them. Any nation can be asked for; one with nothing special drawn wears a plain kit in
	 * its own colour.
	 */
	void Soldier(const FString& Tag, const FVector& Where, double Metre, double Turn = 0.0, bool bFine = true);

	/** The same nation's cavalryman on his horse, and its pioneer with a shovel in place of a rifle. */
	void Rider(const FString& Tag, const FVector& Where, double Metre, double Turn = 0.0, bool bFine = true);
	void Pioneer(const FString& Tag, const FVector& Where, double Metre, double Turn = 0.0, bool bFine = true);
	void Figure(const FString& Tag, int32 Pose, const FVector& Where, double Metre, double Turn, bool bFine);

	/** Every vehicle there is a model of; and a line about one, with its real length and height. */
	static TArray<FString> VehicleNames();
	static FString VehicleTitle(const FString& Name);
	static FString VehicleNation(const FString& Name);
	static TArray<FString> AircraftNames();
	static TArray<FString> ShipNames(const FString& Tag);
	/** How much room a model needs in a row, in metres; and how high an aircraft is shown flying (0 for things on the ground). */
	static double VehicleRoom(const FString& Name);
	static double VehicleAloft(const FString& Name);

	/** What the coat of one of the countries' own aircraft (NationKit::ForMany; the row ownmachines) is multiplied by to be this
	 * country's: its painted sheets by it, and its plain paint by the same. White for any other, and for one not read yet. */
	static FLinearColor OwnTint(const FString& Name, const FString& Tag);

	/** The fighter and the bomber a nation's air force is known by: names for Vehicle(). Nothing if none is modelled. */
	static FString MainFighterOf(const FString& Tag);
	static FString MainBomberOf(const FString& Tag);

	/**
	 * (tc.Speed.ModelWarm.) Queues, by file, the models the tables could ask for: first those of the nations at the year and
	 * at the year after (as Year and DesignYears would stand), then the other nations', then the rest. They are read on a
	 * thread of their own and put in the table one a frame by PumpWarm. Game thread only; leaves Year and DesignYears as they were.
	 */
	static void WarmModels(const TArray<FString>& Nations, int32 CalendarYear, const TMap<FString, FIntVector>& Designs);
	/** One file read is put in the table, and the next begun, once a frame. Game thread only. */
	static void PumpWarm(float DeltaSeconds);
	/** (Release 2, tc.UI.WornCards.) Whether a model's file has been read, or need not be waited for (none of that name, or
	 * tc.Speed.ModelWarm at 0): Sculpted then has it without a late read. Else it is the next file the thread reads. Game thread. */
	static bool WarmFile(const FString& Name);
	/** Drops the queue and waits for the file in flight (a table's end of play), and for any ReadTogether still has. */
	static void StopWarm();
	/**
	 * The files of these models (Sculpted's names) read at once on a few threads of their own, each parsed once for both its
	 * forms, for a scene about to build them all in one frame (an air battle's opening: Battle/AirBattle.cpp ReadModels).
	 * Sculpted puts each in the table as it first asks for it, and waits for it where it is still being read. One already read,
	 * being read or with no file is passed over. bTorpedo: with their torpedo load, as bTorpedoLoad has it. Returns how many
	 * are read. Game thread only.
	 */
	static int32 ReadTogether(const TArray<FString>& Names, bool bTorpedo = false);
	/**
	 * Whether the plain forms of these models have been read, or need not be waited for (as WarmFile has it). What is not read yet
	 * is begun on threads of its own, its plain form alone: the fine one is most of a ship's memory. Asked again each frame until
	 * it says so. Game thread only.
	 */
	static bool ReadFar(const TArray<FString>& Names);
	/** Whether Content/Models has a file of that name. */
	static bool HasFile(const FString& Name);
	/** Every model name the tables give, the aircraft apart, with any ":Nation" left on. */
	static void AllModelNames(TArray<FString>& Aircraft, TArray<FString>& Others);

	/** Dust: anything added below DustTop is tinted toward Dust, most at DustFoot. Off while DustTop is not above DustFoot. */
	double DustFoot = 0.0, DustTop = 0.0;
	/** What the paint lies on (art fix 12), kept in each point's alpha for the pieces' material: 255 cloth, wood, earth and skin; 128 painted metal, which chips down to the bare metal. */
	uint8 Finish = 255;
	/** A mark painted on a land vehicle keeps inside its own disc: side bars are for aircraft (the art director, 19 November 2026). */
	bool bMarkInDisc = false;
	float DustAmount = 0.0f;
	FColor Dust = FColor(138, 122, 92);

	// ---- Ships and aircraft. A ship lies on the water at Where, bows along Turn; an aeroplane flies above its stand.

	void Battleship(const FVector& Where, double Length, const FLinearColor& Nation, double Turn = 0.0);
	void Cruiser(const FVector& Where, double Length, const FLinearColor& Nation, double Turn = 0.0);
	void Destroyer(const FVector& Where, double Length, const FLinearColor& Nation, double Turn = 0.0);
	void Carrier(const FVector& Where, double Length, const FLinearColor& Nation, double Turn = 0.0);
	void Submarine(const FVector& Where, double Length, const FLinearColor& Nation, double Turn = 0.0);
	void Aeroplane(const FVector& Where, double Span, bool bBomber, const FLinearColor& Nation, const FString& Tag, double Turn = 0.0);

	/**
	 * A nation's wartime aircraft marking, lying flat with its middle at Where: the RAF's roundel, the American
	 * star, the Soviet red star, the Japanese red disc, the German straight-armed cross, and the rest. A nation
	 * with no marking drawn here gets a plain pale disc.
	 */
	void WingMarking(const FVector& Where, double Radius, const FString& Tag, double Turn = 0.0);

	/** A fleet: up to three ships for the classes it has most worth showing, lying together. Unit is one map unit. (With bShips false only their wakes: tc.Speed.KeepShips, for a fleet whose ships stand already.) */
	void Fleet(int32 Battleships, int32 Carriers, int32 Cruisers, int32 Destroyers, int32 Submarines, double Unit, const FLinearColor& Nation, const FString& Tag, bool bUnderWay = false, bool bShips = true);
	/** (Speed, 25 December 2026: tc.Speed.KeepShips.) All that decides which ships Fleet shows and how they are built and painted: two fleets of which it says the same have the same ships to the point, however many they are of each class. */
	static FString FleetLook(int32 Battleships, int32 Carriers, int32 Cruisers, int32 Destroyers, int32 Submarines, const FString& Tag);
	/**
	 * (Release 2, the row trueships: tc.Map.TrueShips; Campaign/CampaignTrueShips.cpp.) The fleets of the campaign map in the sea
	 * battles' own ships, in their plain form, in place of those built in code. Metres, her bows toward -X, the water at nought.
	 */
	struct FTrueShip;
	/** One of them, kept from the first time she is asked for: Kind is "Battleship" and so on. Null where she has no file. bOutMade: set where she had to be made for it. */
	static const FTrueShip* TrueShip(const FString& Kind, const FString& Tag, bool* bOutMade = nullptr);
	/** Makes the first ship that such a fleet shows and that is not made yet, a hundredth of a second and more: false where all are. So the map can make one a frame. */
	static bool MakeTrueShip(int32 Battleships, int32 Carriers, int32 Cruisers, int32 Destroyers, int32 Submarines, const FString& Tag);
	static bool MakeTrueShip(const TArray<const TCHAR*>& Kinds, const FString& Tag);
	static bool TrueShipsWanted();
	/** Which part of her each point of a ship's plain form belongs to, what her file calls the parts ("turret.A", "turret.A.gun.1"), and where each is hung, as Sculpted lays her: false where she is not read, or her file does not say. */
	static bool ShipParts(const FString& Name, TArray<uint8>& OutOf, TArray<FString>& OutNames, TArray<FVector>& OutPivots);
	/** What a fleet's look says of them: nothing while hers are the ships built in code, for the switch is off or her files are still being read. */
	static FString TrueShipsSay(int32 Battleships, int32 Carriers, int32 Cruisers, int32 Destroyers, int32 Submarines, const FString& Tag);
	static FString TrueShipsSay(const TArray<const TCHAR*>& Kinds, const FString& Tag);
	/** The files such a ship is built from, added to Files; and whether these files are read (ReadFar; at once in a run that only takes pictures). */
	static void TrueShipFiles(const FString& Kind, const FString& Tag, TArray<FString>& Files);
	static bool TrueShipsRead(const TArray<FString>& Files);
	/** (Release 2, tc.Map.TrueSea and tc.Map.ShipRide, both.) Wakes are laid for the dark sea with a wind on it: more broken water at the bows and along the hull. The map says so as it takes the sea's paint, before any fleet is made. */
	static inline bool bWindSea = false;
	/** (With it, tc.Map.TrueShips.) The foam of a wake is torn into lace (M_WakeTrue), and lies in two lanes with smooth green water between. */
	static inline bool bLaceWake = false;
	/** One ship's wake laid on the water: the ribbon astern, the V from her bow and the curl at her stem. Reach is 1 on patrol and 1.5 on passage; the two rooms are how far the V may spread on each side (less than nothing: the open sea). */
	static void LayWake(FWakeMesh& Out, const FVector& Sea, const FVector& Ahead, const FVector& Abeam, double Long, double Beam, double Reach, double RoomPlus, double RoomMinus);

	/** An air fleet: a fighter and a bomber (whichever it has) over a patch of airfield. */
	void AirFleet(int32 Fighters, int32 Bombers, double Unit, const FLinearColor& Nation, const FString& Tag);

	// ---- Scenery for the table.

	/** A house: four walls and a pitched roof, its ridge along its length. */
	void House(const FVector& Where, double Length, double Width, double WallHeight, double RoofHeight, const FLinearColor& Wall, const FLinearColor& Roof, double Turn = 0.0);

	/** Where the windows of the houses built since this was set are noted, each as its place and the way it faces: for lighting them at night. Null to note none. */
	TArray<FVector>* Windows = nullptr;

	/**
	 * (Release 2, tc.Map.TrueTowns: Campaign/MapTowns.h.) The towns' sheet of house fronts and roofs. With bTrim, set before
	 * anything is built, each point is also told where on that sheet it lies (Trim, one for each point): a wall wears a row
	 * of windows for each of its storeys, a roof its tiles, a street its setts, by which way the face lies, how large it is
	 * and what it is said to be (TrimAs); its paint is dirtied, each house its own way, by where it stands and never by the
	 * dice; and a house has its chimneys. Off, the default, nothing is noted and every model is what it was.
	 */
	enum class ETrim : uint8 { Own, Stone, Works, Paving, Garden, Leaf };
	bool bTrim = false, bTrimStacks = false; // (the second: chimneys on the houses' ridges)
	ETrim TrimAs = ETrim::Own;
	double TrimUnit = 21.0; // the house-unit the town is built to
	TArray<FVector2D> Trim;
	TArray<FVector> TrimPlots; // where its houses and works stand on the table, and in Z how far each reaches: for the ground they dirty
	/** (bTrimTrees: the broad-leaved trees of its squares and gardens are not built but noted, for the woods' painted ones to be planted there.) */
	struct FTrimTree { FVector Foot; double High; };
	bool bTrimTrees = false;
	TArray<FTrimTree> TrimTrees;
	/** A paint that is the same in every town, stone, copper or gilding, with the soot on it: so much of its light is Left. As it is with bTrim off. */
	FLinearColor Sooted(const FLinearColor& Clean, float Left) const;

	/** A fir: a cone. A broad-leaved tree: a ball on a short trunk. */
	void Fir(const FVector& Where, double Height, double Radius, const FLinearColor& Leaf);
	void Broadleaf(const FVector& Where, double Height, double Radius, const FLinearColor& Leaf);

	/**
	 * A town standing on the table: a cluster of houses, more of them for a city, a great building with a dome
	 * for a capital, a church for a city, and a works with a chimney for each pair of factories.
	 */
	void Town(const FVector& Where, double Unit, int32 Houses, bool bCapital, bool bCity, int32 Works, int32 Seed, TArray<FVector>* OutChimneys = nullptr, bool bHarbour = false);

	/** What the map tells the builder of a town about the place it is to stand in (art fix 9: cities worth capturing). */
	struct FTownSite
	{
		FVector2D Centre = FVector2D::ZeroVector; // on the map
		double Radius = 5.0; // how far its roofs reach from its middle, in map units
		double Unit = 21.0; // the size its houses are built to, in the table's units: a house is under one of them long
		double MapUnit = 10.0; // the table's units to one unit of the map
		int32 Tier = 0; // 0 a small place, 1 a town, 2 a city, 3 a capital
		int32 Factories = 0;
		int32 Ruined = 0; // how many of its works are wrecks: bombed out, roofless, their stacks broken and cold
		int32 Seed = 0;
		// roofs and walls by region: 0 middle Europe, 1 the north-west, 2 the south, 3 the north and east, 4 the far south;
		// and beyond Europe (the art director's brief 3.4): 5 the New World north of Mexico, 6 the plaza town south of it;
		// (release 2, the far side) 7 the walled town, 8 the timber town, 9 thatch and tin, 10 the Indian town, 11 the railway town
		int32 Look = 0;
		int32 Landmark = 0; // a capital's own great building, by kind (see Township)
		bool bQuay = false; // it is a port, and its shore has been found:
		FVector2D Quay = FVector2D::ZeroVector; // where its quay stands on the map, at the water's edge
		double SeaBearing = 0.0; // and which way the open water lies from there, in degrees east of north
		int32 Berths = 3; // (release 2, tc.Map.TrueQuays) which of its two ships are there, 1 and 2: none lies on the beach
		bool bQuayLow = false; // (and it stands at a quay's own height over the water, its ships on the water and its sheds on the ground behind)
		double QuayBack = 0.0; // (where the ground behind a shore is not known yet, beyond Europe: how high it will lie there at least, in map units)
		bool bPlots = false; // ground is kept clear inside it for the buildings its owner will give it:
		double PlotsNear = 0.0, PlotsTurn = 0.0; // how far south of its middle that ground begins, and how far the whole quarter is turned (degrees)
		TFunction<FVector(double, double, double)> Ground; // a point of the map standing on the ground, lifted a little
		TFunction<bool(double, double)> Dry; // true where the town may be built: land, and its own province's
		TFunction<bool(double, double)> Sea; // (release 2, tc.Map.TrueSeats) true over the water and its surf: no floor, street or house reaches out over it. Not given: only their middles are looked at, as before
		bool bPacked = false; // a city or capital in a province too small for it: built tight and tall, with no parks, works or detached houses
		TArray<double> Arms; // the bearings (degrees east of north) of the roads and railways out of it: the town runs out along them
		bool bFar = false; // the same town as seen from high up: one piece for each block, no trees, streets or cranes (laid out exactly as the near one is)
		// (release 2, grander great cities: Campaign/GrandCity.h) a city or a capital with a fuller heart, turrets and small
		// domes over it, and a garden suburb at its edge: the same town, every house where it stood, and no dice thrown for it
		bool bGrand = false;
		// (and the same for the far side's own kits, looks 7 to 10, each in its own manner of building: "tc.Map.GrandCitiesFar")
		bool bGrandFar = false;
	};
	/**
	 * A town as a place with a plan. A small place: a chapel and a street. A town: a church, a main street and a
	 * cross street. A city: a grid of blocks, tall at its heart, a church and a town hall on its square, a station,
	 * and a factory quarter with a shed and a stack for its factories. A capital: the same, greater, round a great
	 * square with one landmark of its own that is known from the air. A port has its quay at the water's edge,
	 * with cranes, warehouses, ships alongside and a lighthouse. Roofs and walls are those of its part of Europe.
	 * OutQuarters takes the middles of its lit quarters, on the map, for its glow by night; OutBeacon the lantern
	 * of its lighthouse, on the table (left alone where it has none). (Release 2, street cars.) OutAvenues takes,
	 * for each arm of a city's or a capital's two avenues that a street car may work, two points of the map: her
	 * stop by the square and her terminus (Campaign/StreetLife.h); asking for them throws no dice and builds nothing.
	 */
	void Township(const FTownSite& Site, TArray<FVector>* OutChimneys = nullptr, TArray<FVector2D>* OutQuarters = nullptr, FVector* OutBeacon = nullptr, FVector* OutLandmarkTop = nullptr, TArray<FVector2D>* OutAvenues = nullptr);
	/**
	 * One of the buildings a town is given by its owner, standing at the town's edge: Line is 0 a market, 1 farms,
	 * 2 a school, 3 a drill ground, 4 a hospital, 5 a town hall. Each grows with its level (1 to 3); bGoing puts
	 * builders' scaffolding beside it (or alone, at level 0) while the next level goes up.
	 */
	void Civic(const FVector& Where, double Unit, int32 Line, int32 Level, bool bGoing, const FLinearColor& Nation);

	// ---- The figures. Each stands at Where, turned by Turn degrees, in the nation's colour.

	void Rifleman(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn = 0.0);
	void Tank(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn = 0.0);
	void Lorry(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn = 0.0);
	void Horseman(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn = 0.0);
	/** (Release 2, logistics.ts) A horse-drawn supply wagon: a horse in the shafts, a covered cart and its driver. Faces +X as the lorry does. */
	void Wagon(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn = 0.0);
	/** (Release 2, logistics.ts) A forward supply dump: stacks of crates (one to three high, as full as it is) and fuel drums under a tarpaulin; a bare pallet and one stack while it is still being brought up. */
	void SupplyDump(const FVector& Where, double Scale, const FLinearColor& Nation, int32 Full, bool bFilling, double Turn = 0.0);
	void Bunker(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn = 0.0);
	void FieldGun(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn = 0.0);
	void Crag(const FVector& Where, double Scale);

	/**
	 * The figures for a force of these kinds of corps (inf, arm, art, mot, cav, mtn, fort), set out on a round base
	 * of the radius given: armour to the fore, the foot behind and beside it. Top is the height of the base.
	 */
	void Force(const TArray<FString>& Kinds, double BaseRadius, double Top, double Unit, const FLinearColor& Nation, const FString& Tag);

	/**
	 * What a nation's soldiers wore and what its vehicles were painted in the war years: German field grey and
	 * tank grey, American olive drab, British khaki, and so on. A nation not listed wears a plain khaki.
	 */
	static FLinearColor UniformColour(const FString& Tag);
	static FLinearColor VehicleColour(const FString& Tag);
	/**
	 * (Release 2, tc.UI.BattlePortraits: Campaign/CampaignBattlePortraits.cpp) A nation's rifleman as the figures dress
	 * him (CampaignSoldiers.cpp's kit, the art director's table): the head he wears, "pot", "stahl", "brodie", "soviet",
	 * "adrian", "round", "eastern", "cap", "dome", "peaked", "sun" or "fieldcap"; and, into OutPaints where given, the
	 * seven colours of his tunic, trousers, boots, lower legs, straps, helmet and pack, in that order (the soldier files'
	 * first seven paints). Nothing is built.
	 */
	static FString FigureKit(const FString& Tag, TArray<FLinearColor>* OutPaints = nullptr);
	/** The file of the figure a nation's men stand as: Pose 0 a rifleman, 1 a rider, 2 a pioneer, by the nation's helmet. */
	static FString FigureFile(const FString& Tag, int32 Pose);

	// ---- The bare makings, for the files that build models.
	int32 Add(const FVector& Position, const FVector& Normal, const FColor& Colour);
	void Face(int32 A, int32 B, int32 C, const FVector& Outward);
	void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Outward, const FColor& Colour);

private:
	/** (tc.Map.TrueTowns) Lays the last four points, a face built by Quad, on the towns' sheet. */
	void TrimQuad(int32 First, const FVector& Normal, const FColor& Colour);
	/** (tc.Map.TrueTowns) A paint as it looks after a century of soot and rain, by where the thing stands. */
	FLinearColor Weathered(const FLinearColor& Colour, const FVector& Where, uint32 Which) const;
};

/** (tc.Map.TrueShips) A ship of the campaign map's fleets as the sea battles draw her: see FMiniatureMesh::TrueShip. */
struct FMiniatureMesh::FTrueShip
{
	FMiniatureMesh Model; // (with the aircraft on her deck, and her funnels' tops)
	double Long = 0.0, Beam = 0.0; // at the waterline
	int32 Faces = 0; // how many of the model's faces are her own: her aircraft's come after them
	/** One of her main turrets: the name her file has for it, where it stands, and whether it points astern at rest. */
	struct FTurret
	{
		FString Name;
		FVector Pivot = FVector::ZeroVector;
		bool bAft = false;
	};
	TArray<FTurret> Turrets;
	/** What of her turns: a turret's house, or a barrel, which its turret carries and which is raised at a pivot of its own. */
	struct FMover
	{
		int32 Turret = 0;
		bool bBarrel = false;
		FVector Pivot = FVector::ZeroVector;
	};
	TArray<FMover> Movers;
	TArray<uint8> Moves; // for each point of the model: 0 what stands still, else one more than its place among the Movers
	/** A gun's muzzle as she is built, its turret, and where its barrel is hung. */
	struct FMuzzle
	{
		FVector At = FVector::ZeroVector, Hung = FVector::ZeroVector;
		int32 Turret = 0;
	};
	TArray<FMuzzle> Muzzles;
	/** As far as a turret turns from where it rests, degrees to either side: what her files say of every one of them. */
	static constexpr double Swings = 145.0;

	/** (tc.Map.TrueFight) Her guns by themselves, and the rest of her without them: so only they are laid anew as they turn. Which: the Movers' numbers for the points of Guns. */
	void Part(FMiniatureMesh& Hull, FMiniatureMesh& Guns, TArray<uint8>& Which) const;
	/** The points of Guns (or of the whole of her, with Moves) with each turret so many degrees to the right of her bows, its barrels raised so many. */
	void Swing(const FMiniatureMesh& Of, const TArray<uint8>& Which, const TArray<double>& Bears, const TArray<double>& Raised, TArray<FVector>& OutVertices, TArray<FVector>& OutNormals) const;
	/** Where a muzzle is then, and the way its barrel points. */
	FVector MuzzleAt(int32 Which, double Bears, double Raised, FVector* OutWay = nullptr) const;
	/** (The destroyer off a beach, Campaign/CampaignLandings.cpp.) She with all her guns turned so many degrees to the right of her bows, and where their muzzles are then, one for each barrel. */
	void Train(double Bears, FMiniatureMesh& Out, TArray<FVector>& OutMuzzles) const;
};
