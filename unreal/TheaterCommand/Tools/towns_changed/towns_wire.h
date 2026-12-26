#pragma once
// What passes between the proof's two halves (see run.sh): the map's half, built on the stand-ins the campaign map's other proofs
// use, and the towns' half, the game's own Township built on the stand-ins of Tools/true_land as Tools/true_towns builds it. The
// two sets of stand-ins name the same things differently made, so each half is a program part of its own and only plain numbers
// cross: a town's site field for field, and the lists a model holds.
#include <cstdint>

struct FTownWire // (FMiniatureMesh::FTownSite, field for field: cut.py stops if the game's has one this has not)
{
	double CentreX, CentreY, Radius, Unit, MapUnit;
	int32_t Tier, Factories, Ruined, Seed, Look, Landmark;
	bool bQuay;
	double QuayX, QuayY, SeaBearing;
	int32_t Berths; // (these three and Sea: only where the sources have the quays along the shore, HAS_QUAYS; else as a site comes)
	bool bQuayLow;
	double QuayBack;
	bool bPlots;
	double PlotsNear, PlotsTurn;
	bool bPacked;
	const double* Arms;
	int32_t ArmsNum;
	bool bFar, bGrand, bGrandFar;
	void* Asked;
	void (*Ground)(void* Asked, double X, double Y, double Lift, double* Out);
	bool (*Dry)(void* Asked, double X, double Y);
	bool (*Sea)(void* Asked, double X, double Y); // (null: the site was given none)
};

struct FTownLists // (a model's lists as they stand: places and facings three numbers each, a tree four, a colour four bytes B G R A)
{
	const double *Vertices, *Normals, *Trim, *TrimPlots, *TrimTrees, *Windows;
	const int32_t* Triangles;
	const uint8_t* Colors;
	int32_t VerticesNum, NormalsNum, TrimNum, TrimPlotsNum, TrimTreesNum, WindowsNum, TrianglesNum, ColorsNum;
};

struct FTownGiven // (what one town's building gives back beside its model)
{
	const double *Chimneys, *Quarters, *Avenues;
	int32_t ChimneysNum, QuartersNum, AvenuesNum;
	double Beacon[3], LandmarkTop[3];
};

void* TownSideNew();
void TownSideFree(void* Model);
/** Wanted: 1 its chimneys, 2 its quarters, 4 its beacon, 8 its landmark's top, 16 its avenues (the lists BuildTowns hands Township, or not). */
void TownSideTownship(void* Model, bool bTrim, bool bTrimTrees, bool bWindows, const FTownWire& Site, int Wanted, FTownGiven& Out);
void TownSidePillar(void* Model, bool bTrim, const double* Base, double Foot, double Top, double Height, const float* Colour, int32_t Sides);
void TownSideBox(void* Model, bool bTrim, const double* Centre, const double* Size, const float* Colour);
void TownSideLists(void* Model, FTownLists& Out);
