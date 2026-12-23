#pragma once

#include "Battle/LandMen.h"

/**
 * Men under fire, drawn as men take cover (release 2, the trial word "crouch"; Brian's Mac pictures of 22 December:
 * soldiers at Tula folding in half at the waist in the open).
 *
 * The rules' pose "cower" (a man pinned, ducking or running from the fight) plays each soldier file's own clip of that
 * name: a squat with the thighs level, the trunk folded over them and the rifle on end, which reads as a man bent in
 * two, and it is played wherever he is, so a man lying at his rifle in an open field sits up into it when he is shot at.
 *
 * CrouchLow makes the two poses such a man takes from clips the file already has, so every army's file, its gore twin
 * and its far men's baked poses have them alike:
 *
 *   cower        behind something: down on his right knee, sitting back on that heel, his back rounded, his head down
 *                behind the cover and his rifle low across him (kneel_down's legs and arms, brought lower);
 *   cower_flat   in the open: flat behind his rifle, his face in the ground (fire_prone, his head let down).
 *
 * Both breathe, and duck once in their three seconds. The crowd lies a man down who has nothing to crouch behind only
 * where his file has cower_flat (LandMen.cpp, StanceOf), so with the switch off every man is drawn as before.
 *
 * No Unreal types. Tools/land_crouch/run.sh checks it in the cloud on every soldier file.
 */
namespace LandMen
{
	/** Give a loaded file the two poses. False, and the file as it was, where it lacks the clips or bones they are made
	 * from (the sailors, who have a crouch of their own and no kneeling). Call it before the file joins a crowd. */
	bool CrouchLow(Soldier& S);
}
