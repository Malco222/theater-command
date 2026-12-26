// The towns' half of the proof for tc.Speed.TownsChanged (see run.sh and towns_wire.h): the game's own Township, Civic and
// houses, cut out of CampaignMiniatures.cpp by Tools/true_towns/cut.py and built on the stand-ins of Tools/true_land/shim, as
// Tools/true_towns/town_test.cpp builds them. Those stand-ins and the map's half's name the same things, so everything here
// stands in a room of its own (namespace TownSide) and hands plain numbers over the wire.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <strings.h>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>
#include "Campaign/GrandCity.h"
#include "Campaign/MapTowns.h"
#include "Campaign/StreetLife.h"
#include "towns_wire.h"
#include "towns_has.inc"

namespace TownSide
{
#include "engine.h"
int32 Warned = 0;
#include "town_prelude.inc" // (the sums and the model's own lists, as town_test.cpp has them: cut.py takes them from there)
#include "town_functions.inc"

struct FKept
{
	FMiniatureMesh Model;
	TArray<FVector> Panes, Chimneys;
	TArray<FVector2D> Quarters, Avenues;
};
}

using namespace TownSide;

void* TownSideNew() { return new FKept; }
void TownSideFree(void* Model) { delete static_cast<FKept*>(Model); }

void TownSideTownship(void* Model, bool bTrim, bool bTrimTrees, bool bWindows, const FTownWire& W, int Wanted, FTownGiven& Out)
{
	FKept& Kept = *static_cast<FKept*>(Model);
	Kept.Model.bTrim = bTrim;
	Kept.Model.bTrimTrees = bTrimTrees;
	Kept.Model.Windows = bWindows ? &Kept.Panes : nullptr;
	FMiniatureMesh::FTownSite Site;
	Site.Centre = FVector2D(W.CentreX, W.CentreY);
	Site.Radius = W.Radius;
	Site.Unit = W.Unit;
	Site.MapUnit = W.MapUnit;
	Site.Tier = W.Tier;
	Site.Factories = W.Factories;
	Site.Ruined = W.Ruined;
	Site.Seed = W.Seed;
	Site.Look = W.Look;
	Site.Landmark = W.Landmark;
	Site.bQuay = W.bQuay;
	Site.Quay = FVector2D(W.QuayX, W.QuayY);
	Site.SeaBearing = W.SeaBearing;
#if defined(HAS_QUAYS)
	Site.Berths = W.Berths;
	Site.bQuayLow = W.bQuayLow;
	Site.QuayBack = W.QuayBack;
	if (W.Sea) { Site.Sea = [&W](double X, double Y) { return W.Sea(W.Asked, X, Y); }; }
#endif
	Site.bPlots = W.bPlots;
	Site.PlotsNear = W.PlotsNear;
	Site.PlotsTurn = W.PlotsTurn;
	Site.bPacked = W.bPacked;
	for (int32 K = 0; K < W.ArmsNum; ++K) { Site.Arms.Add(W.Arms[K]); }
	Site.bFar = W.bFar;
	Site.bGrand = W.bGrand;
	Site.bGrandFar = W.bGrandFar;
	Site.Ground = [&W](double X, double Y, double Lift) { double P[3]; W.Ground(W.Asked, X, Y, Lift, P); return FVector(P[0], P[1], P[2]); };
	Site.Dry = [&W](double X, double Y) { return W.Dry(W.Asked, X, Y); };
	Kept.Chimneys.clear();
	Kept.Quarters.clear();
	Kept.Avenues.clear();
	FVector Beacon = FVector::ZeroVector, LandmarkTop = FVector::ZeroVector;
	Kept.Model.Township(Site, (Wanted & 1) ? &Kept.Chimneys : nullptr, (Wanted & 2) ? &Kept.Quarters : nullptr, (Wanted & 4) ? &Beacon : nullptr, (Wanted & 8) ? &LandmarkTop : nullptr, (Wanted & 16) ? &Kept.Avenues : nullptr);
	Out.Chimneys = reinterpret_cast<const double*>(Kept.Chimneys.GetData());
	Out.ChimneysNum = Kept.Chimneys.Num();
	Out.Quarters = reinterpret_cast<const double*>(Kept.Quarters.GetData());
	Out.QuartersNum = Kept.Quarters.Num();
	Out.Avenues = reinterpret_cast<const double*>(Kept.Avenues.GetData());
	Out.AvenuesNum = Kept.Avenues.Num();
	Out.Beacon[0] = Beacon.X; Out.Beacon[1] = Beacon.Y; Out.Beacon[2] = Beacon.Z;
	Out.LandmarkTop[0] = LandmarkTop.X; Out.LandmarkTop[1] = LandmarkTop.Y; Out.LandmarkTop[2] = LandmarkTop.Z;
}

void TownSidePillar(void* Model, bool bTrim, const double* Base, double Foot, double Top, double Height, const float* Colour, int32_t Sides)
{
	FKept& Kept = *static_cast<FKept*>(Model);
	Kept.Model.bTrim = bTrim;
	Kept.Model.Pillar(FVector(Base[0], Base[1], Base[2]), Foot, Top, Height, FLinearColor(Colour[0], Colour[1], Colour[2], Colour[3]), Sides);
}

void TownSideBox(void* Model, bool bTrim, const double* Centre, const double* Size, const float* Colour)
{
	FKept& Kept = *static_cast<FKept*>(Model);
	Kept.Model.bTrim = bTrim;
	Kept.Model.Box(FVector(Centre[0], Centre[1], Centre[2]), FVector(Size[0], Size[1], Size[2]), FLinearColor(Colour[0], Colour[1], Colour[2], Colour[3]));
}

void TownSideLists(void* Model, FTownLists& Out)
{
	const FKept& Kept = *static_cast<const FKept*>(Model);
	const FMiniatureMesh& M = Kept.Model;
	static_assert(sizeof(FVector) == 24 && sizeof(FVector2D) == 16 && sizeof(FColor) == 4 && sizeof(FMiniatureMesh::FTrimTree) == 32, "the wire's sizes");
	Out.Vertices = reinterpret_cast<const double*>(M.Vertices.GetData()); Out.VerticesNum = M.Vertices.Num();
	Out.Normals = reinterpret_cast<const double*>(M.Normals.GetData()); Out.NormalsNum = M.Normals.Num();
	Out.Trim = reinterpret_cast<const double*>(M.Trim.GetData()); Out.TrimNum = M.Trim.Num();
	Out.TrimPlots = reinterpret_cast<const double*>(M.TrimPlots.GetData()); Out.TrimPlotsNum = M.TrimPlots.Num();
	Out.TrimTrees = reinterpret_cast<const double*>(M.TrimTrees.GetData()); Out.TrimTreesNum = M.TrimTrees.Num();
	Out.Windows = reinterpret_cast<const double*>(Kept.Panes.GetData()); Out.WindowsNum = Kept.Panes.Num();
	Out.Triangles = M.Triangles.GetData(); Out.TrianglesNum = M.Triangles.Num();
	Out.Colors = reinterpret_cast<const uint8_t*>(M.Colors.GetData()); Out.ColorsNum = M.Colors.Num();
}
