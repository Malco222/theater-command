#pragma once

#include "CoreMinimal.h"

class FCampaignMapData;

/**
 * The relief of the campaign map: a grid of heights laid over the whole map,
 * worked out from the coastlines and from what kind of country each region is.
 *
 * It is the shape only. Colour, borders and everything drawn on top are the
 * map actor's business. Heights are in map units with the sea at zero.
 *
 * The relief is the real one: the land is modelled from NOAA's ETOPO 2022
 * elevation data (Content/Data/Campaign/elevation.bin, made by
 * Tools/make_elevation.mjs), with the heights exaggerated the way a relief
 * map's are. If that file is missing the relief is invented instead from each
 * region's kind of country, mountains where the data says mountains.
 */
class FCampaignTerrain
{
public:
	FCampaignTerrain() = default;
	// (Never copied: each may read the map's heights out of a list of its own, and a copy would go on reading the first one's.)
	FCampaignTerrain(const FCampaignTerrain&) = delete;
	FCampaignTerrain& operator=(const FCampaignTerrain&) = delete;
	// (It may be handed on whole: its list goes with it and lies where it lay, so Heights goes on pointing into it.)
	FCampaignTerrain(FCampaignTerrain&&) = default;
	FCampaignTerrain& operator=(FCampaignTerrain&&) = default;

	/**
	 * HeightsOnce (speed, 25 December 2026: the console's tc.Speed.HeightsOnce, 0 as it comes, which the map's actor
	 * reads on the game's own thread and hands in: a fine sheet is modelled on another). At 0 every terrain reads
	 * elevation.bin and keeps a list of its heights for itself, 5.1 MB, as before; otherwise they are read once and
	 * every terrain built so reads the one list. The heights are the same.
	 */
	void Build(const FCampaignMapData& Data, int32 HeightsOnce = 0);

	/**
	 * The same over any box of the world, with any size of cell (the whole-world map): the coarse sheet that
	 * carries the land beyond today's map. Where the map file draws no coast (everywhere outside its own box,
	 * until the world's file exists) the land is wherever NOAA's heights stand above the sea.
	 */
	void BuildOver(const FCampaignMapData& Data, double MinX, double MinY, double Wide, double High, double InCell, bool bLandFromHeights, int32 HeightsOnce = 0);

	/** The corner the grid starts from and the ground it covers, in map units. */
	double OriginX = 0.0, OriginY = 0.0, ExtentX = 0.0, ExtentY = 0.0;

	/** Where a grid point is on the map. */
	FVector2D PointAt(int32 I, int32 J) const { return FVector2D(OriginX + I * Cell, OriginY + J * Cell); }

	/** Works out how far every point is from a border between two nations. Run again when ground changes hands. */
	void MeasureFrontiers(const FCampaignMapData& Data);
	/**
	 * (Speed, 17 November 2026.) The same for one box of the grid, where ground has just changed hands: the field is
	 * measured again inside the box and left as it stands beyond it. The box must reach past the changed provinces by
	 * as far as the field is ever read (the band of stain along a frontier), so that what is stale beyond it is never used.
	 */
	void MeasureFrontiers(const FCampaignMapData& Data, int32 I0, int32 J0, int32 I1, int32 J1);
	/** (Speed, tc.Speed.PaintPatches.) The same for several boxes, their edges counted in: whose each province is, is looked up once for all of them. */
	void MeasureFrontiers(const FCampaignMapData& Data, const TArray<FIntRect>& Boxes);

	int32 Index(int32 I, int32 J) const { return J * NX + I; }

	/** Height at any point of the map, in map units. */
	float HeightAt(double X, double Y) const { return Sample(Height, X, Y); }

	/** How much of the ground here is land: 0 open sea, 0.5 the shoreline, 1 well inland. */
	float CoverageAt(double X, double Y) const { return Sample(Coverage, X, Y); }

	/** Distance to the shoreline in map units: positive on land, negative at sea. */
	float ShoreAt(double X, double Y) const { return Sample(ShoreDistance, X, Y); }

	/** True when the land was modelled from real elevation data. */
	bool HasElevation() const { return ElevationWidth > 0; }

	/** The real height of the ground or depth of the sea at a point, in metres. Zero when there is no elevation data. */
	float MetresAt(double X, double Y) const;

	/**
	 * (Speed, 25 December 2026: tc.Speed.SunMarch.) A height in metres that MetresAt(X, Y) is not above, answered
	 * without reading the heights round the place: from a number kept for each small block of the world's heights.
	 * Where MetresAt reads the map's own heights no such number is kept, and the answer is the largest float there
	 * is. For asking cheaply whether the ground at a place can stand above some line at all.
	 */
	float MetresAtMost(double X, double Y) const;

	/** The same asked once for every place of a box: a height in metres that MetresAt is above nowhere from (MinX, MinY) to (MaxX, MaxY), or the largest float there is. */
	float MetresAtMostOver(double MinX, double MinY, double MaxX, double MaxY) const;

	/**
	 * Makes what MetresAtMost answers from, here and now on the calling thread, if nobody has yet: called before
	 * many threads ask at once, so that none of them is the one to make it.
	 */
	void ReadyMetresAtMost() const;

	/**
	 * The height a fine sheet of the world gives ground at a place well inland, reckoned at the place itself and not
	 * read off a grid: for what is built once on ground whose fine sheet comes and goes (a town, a river, a railway).
	 */
	float FineLandHeightAt(double X, double Y) const;

	/** Slope of the ground at a grid point, as (dh/dx, dh/dy) in map units. */
	FVector2f GradientAt(int32 I, int32 J) const;

	static constexpr int16 Sea = -1;
	static constexpr int16 UnclaimedLand = -2;

	int32 NX = 0;
	int32 NY = 0;
	double Cell = 1.5;

	TArray<float> Height;
	TArray<float> Coverage;
	TArray<float> ShoreDistance; // map units to the shoreline: positive on land, negative at sea
	TArray<float> Roughness; // how mountainous: the relief amplitude at each point, in map units
	TArray<int16> Region; // region id at each grid point, or Sea / UnclaimedLand
	/**
	 * (Release 2, the whole world.) The provinces this sheet could not see at their own size and raised a wider mound
	 * for (BuildOver, step 3): the Pacific's islets and every other small island on the world's coarse sheet. A click
	 * anywhere on such a mound is a click on its island.
	 */
	TSet<int32> Raised;
	TArray<float> BorderDistance; // grid cells to the nearest border between two nations, capped

	/** Box blur with clamped edges, run Passes times. */
	static void Smooth(TArray<float>& Field, int32 Columns, int32 Rows, int32 Radius, int32 Passes);

private:
	/** Turns a field holding 0 at the starting points and a large number elsewhere into distances, in grid cells. */
	void SpreadDistance(TArray<float>& Field) const;

	float Sample(const TArray<float>& Field, double X, double Y) const;
	void LoadElevation(bool bShared);

	// Real heights in metres, one for every whole map unit: this terrain's own list of them, or empty where it reads the
	// one that is shared (HeightsOnce). MetresAt reads whichever it is through Heights, set as the terrain is built.
	TArray<int16> Elevation;
	const int16* Heights = nullptr;
	int32 ElevationWidth = 0;
	int32 ElevationHeight = 0;
	// Beyond those, the world's (Content/Data/Campaign/elevation-world.bin, made by Tools/make_elevation_world.mjs):
	// what to add to an x of this map to have the world file's, or a negative number where the world is not used.
	double WorldShiftX = -1.0;
};
