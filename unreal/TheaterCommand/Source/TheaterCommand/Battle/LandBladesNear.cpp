// The paddy's single blades only near the eye, its switch: tc.Speed.BladesNear, 0 as it comes. The thread "Improve
// graphics while cutting waste", 25 December 2026, for Brian's "i dont want to compromise the graphics but finding ways to
// make it run smoother"; built at the asking of the thread "Fix the land battle bugs". What is left out, what was seen and
// what it costs: Battle/LandBladesNear.h (plain C++, which Tools/land_blades_near checks in the cloud). Where it is made:
// ALandBattle::MakeField in Battle/LandBattle.cpp, where a clutter kind's instanced meshes are made; where it is turned:
// ALandBattle::LayClutter.
//
// Three values, as the thread "Keep big battles smooth" asks of such switches, so that one launch prices the drawing alone:
//   0 (as it comes)  nothing is made and nothing is asked: the rice's meshes, the carpet's lines and the log are as before;
//   1                a kind of clutter that is cards and many thin solid blades (rice country's patch of rice) is laid in
//                    a lean mesh, its cards and one blade, and only in the squares within 25 m of the eye in its whole one;
//   2                made as with 1, and every patch laid in the whole mesh: today's picture and today's triangles.
// The corn too (the same day): a bundle of corn has its shadowed twin already, so with 1 its unshadowed meshes, the
// squares past the shadows' 25 m, are the lean ones (its cards and one blade of five), and with 2 the whole ones again.
// Read as the field is made (0 or not) and once a frame in LayClutter: a launch begun with 1 or 2 can be turned between
// the two under a placed eye, and the squares held are laid again within a second. A launch begun with 0 stays as it is.
// Looks: none meant. Nothing the rules count reads any of it.

#include "Battle/LandBladesNear.h"

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"

namespace LandBladesNear
{
	static TAutoConsoleVariable<int32> CVarBladesNear(
		TEXT("tc.Speed.BladesNear"), 0,
		TEXT("0 (as it comes): a land battle's rice is laid with all its single blades as far as its cards, as before, and nothing is made. 1: a kind of clutter that is cards and many thin solid blades (the paddy's rice: 320 triangles of blades to 64 of cards a patch) keeps its blades only in the carpet's squares within 25 m of the eye; past them a patch is its cards and one blade. 2: made as with 1, every patch held whole (for pricing the drawing alone). Live between 1 and 2; read as the field is made. The corn likewise: with 1 its unshadowed meshes, past the shadowed squares within 25 m of the eye, are its cards and one blade of five."),
		ECVF_Default);

	int Asked()
	{
		const int32 Value = CVarBladesNear.GetValueOnGameThread();
		return Value <= 0 ? 0 : Value >= 2 ? 2 : 1;
	}
}
