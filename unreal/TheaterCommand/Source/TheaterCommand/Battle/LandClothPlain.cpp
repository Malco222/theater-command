// The far dressed men's plainer body, its switch: tc.Speed.PlainMen, 0 as it comes. The thread "Improve graphics while
// cutting waste", 25 December 2026, for Brian's "i dont want to compromise the graphics but finding ways to make it run
// smoother". What the body is and how it is made: Battle/LandClothPlain.h (plain C++, which Tools/land_cloth_plain checks
// in the cloud). Where it is made and worn: Battle/LandCloth.cpp (MakeSet, Place).
//
// Three values, as the thread "Keep big battles smooth" asked for, so that one launch prices the drawing alone:
//   0 (as it comes)  nothing is made and nothing is asked: the men, their parts and the log are the same to the bit;
//   1                the body is made as a set of men is first dressed (one more mesh and two more parts a set: about
//                    4 ms a mesh on the Mac by the dressing's own clock), and a man of the farthest size under
//                    LandClothPlain::Mark of the window's lines tall wears it;
//   2                made as with 1, worn by no one.
// Read where the men's sets are made (FLandCloth::Grow) and once a frame after the men are placed (FLandCloth::Send): a
// launch begun with 2 can be turned to 1 and back under a placed eye, and the men change bodies in the next frame the
// battle runs (a paused land battle does not tick, so a turn shows only while it runs). A launch begun with 0 and turned
// later gives the body only to sets of men first dressed after the turn.
// Looks: none meant (the proof is Tools/land_cloth_plain: 60,480 pictures, no dot well inside a man left open). Nothing
// the rules count reads any of it.

#include "Battle/LandClothPlain.h"

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"

namespace LandClothPlain
{
	static TAutoConsoleVariable<int32> CVarPlainMen(
		TEXT("tc.Speed.PlainMen"), 0,
		TEXT("0 (as it comes): the far dressed men of a land battle are drawn as before, and nothing is made. 1: a plainer far body is made as each set of men is first dressed (0.63 of the points, 0.83 of the triangles) and worn by men under 26 of the window's lines tall, the same picture. 2: made, worn by no one. Live between 1 and 2."),
		ECVF_Default);

	int Asked()
	{
		const int32 Value = CVarPlainMen.GetValueOnGameThread();
		return Value <= 0 ? 0 : Value >= 2 ? 2 : 1;
	}
}
