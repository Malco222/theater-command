// A beet field's folded leaves only near the eye, its switch: tc.Speed.LeavesNear, 0 as it comes. The thread "Continue
// cutting waste from the graphics", 26 December 2026, for Brian's "i dont want to compromise the graphics but finding ways
// to make it run smoother"; built with the yes of the thread "Fix the land battle bugs", whose beet and carpet these are.
// What is left out, what was seen and what it costs: Battle/LandLeavesNear.h (plain C++, which Tools/land_leaves_near checks
// in the cloud). Where it is made: ALandBattle::LayThings in Battle/LandBattle.cpp, beside the paddy's rice
// (tc.Speed.BladesNear); where it is turned: ALandBattle::LayClutter.
//
// Three values, as the threads that price such switches ask, so that one launch prices the drawing alone:
//   0 (as it comes)  nothing is made and nothing is asked: the beet's meshes, the carpet's lines and the log are as before;
//   1                a kind of clutter that is folded leaves and stalks and nothing else (the beet's row) is laid whole only
//                    in the squares within 20 m of the eye, and past them in a lean mesh, each leaf one flat sheet;
//   2                made as with 1, and every row laid in the whole mesh: today's picture and today's triangles.
// Read as the field is made (0 or not) and once a frame in LayClutter: a launch begun with 1 or 2 can be turned between
// the two under a placed eye, and the squares held are laid again within a second. A launch begun with 0 stays as it is.
// Looks: none meant. Nothing the rules count reads any of it.

#include "Battle/LandLeavesNear.h"

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"

namespace LandLeavesNear
{
	static TAutoConsoleVariable<int32> CVarLeavesNear(
		TEXT("tc.Speed.LeavesNear"), 0,
		TEXT("0 (as it comes): a land battle's beet is laid with all its folded leaves as far as it is drawn, as before, and nothing is made. 1: a kind of clutter that is nothing but folded leaves and stalks (the beet's row: 471 triangles a metre) keeps them only in the carpet's squares within 20 m of the eye; past them each leaf is one flat sheet with the same outline, without its stalk (192). 2: made as with 1, every row held whole (for pricing the drawing alone). Live between 1 and 2; read as the field is made."),
		ECVF_Default);

	int Asked()
	{
		const int32 Value = CVarLeavesNear.GetValueOnGameThread();
		return Value <= 0 ? 0 : Value >= 2 ? 2 : 1;
	}
}
