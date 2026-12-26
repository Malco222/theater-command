// A far shell hole without its loose soil, its switch: tc.Speed.FarHolesBare, 0 as it comes. The thread "Improve graphics
// while cutting waste", 25 December 2026, for Brian's "i dont want to compromise the graphics but finding ways to make it
// run smoother"; built at the asking of the thread "Fix the land battle bugs". What is left out, why no dot can tell and
// how the level is made: Battle/LandCraterFar.h (plain C++, which Tools/land_crater_far checks in the cloud). Where it is
// made: ALandBattle::SettleTorn in Battle/LandBattle.cpp, as a settled piece of the holes is baked.
//
// Three values, as the thread "Keep big battles smooth" asks of such switches, so that one launch prices the drawing alone:
//   0 (as it comes)  nothing is made and nothing is asked: the holes, their meshes and the log are the same to the bit;
//   1                a settled piece's static mesh gets a second level without its clods, spray and lumps where those do not
//                    stand out from the soil they lie on (under snow and in a city's dust the dark clods stay), drawn from
//                    where its nearest point is 250 m off at the usual 50 degree lens (a long lens: further out by its zoom);
//   2                made as with 1, never drawn: every piece is held at its whole level.
// Read as each piece is baked and once a frame in SettleTorn: a launch begun with 1 or 2 can be turned between the two
// under a placed eye, and the pieces already baked change in that frame. A launch begun with 0 and turned later gives the
// level only to pieces baked after the turn (a piece is baked again when a new hole is laid in it).
// Looks: none meant. Nothing the rules count reads any of it.

#include "Battle/LandCraterFar.h"

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"

namespace LandCraterFar
{
	static TAutoConsoleVariable<int32> CVarFarHolesBare(
		TEXT("tc.Speed.FarHolesBare"), 0,
		TEXT("0 (as it comes): a land battle's shell holes are drawn whole at any distance, as before, and nothing is made. 1: a settled piece of the holes gets a far level without its clods, spray and loose lumps where they do not stand out from the soil they lie on (57 % of a hole's triangles and 70 % of its points; under snow and in a city's dust the lumps alone, 37 %), drawn from where its nearest point is 250 m off at the usual 50 degree lens. 2: made as with 1, never drawn (for pricing the drawing alone). Live between 1 and 2."),
		ECVF_Default);

	int Asked()
	{
		const int32 Value = CVarFarHolesBare.GetValueOnGameThread();
		return Value <= 0 ? 0 : Value >= 2 ? 2 : 1;
	}
}
