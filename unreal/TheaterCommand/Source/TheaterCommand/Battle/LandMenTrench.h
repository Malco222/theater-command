#pragma once

#include "Battle/LandMen.h"

/**
 * Men who fight from a trench (release 2, the trial word "trenches"; Battle/LandTrench digs it, the drill puts each man at
 * his place at its front wall, src/battle/land/digs.ts). The soldier files have him firing on his feet in the open, on one
 * knee and on his face: none of the three is a man at a parapet. StandTo makes the two poses he needs from clips the file
 * already has, so that every army's file, its gore twin and its far men's baked poses have them alike:
 *
 *   trench_fire   a rifleman: fire_stand, leant in on the front wall, his rifle laid low over the bank;
 *   trench_gun    a machine gunner (a file that carries the gun): lmg_burst's gun on her bipod, his shoulder to the butt and
 *                 his hands on her as they are there, his elbows on the ground's edge, and under them his own back and legs
 *                 on his feet on the trench's floor.
 *
 * Both keep the clip's own moments: the shot's kick, the bolt, the flash. The crowd stands a man so whose cover is the
 * drill's 'trench', where his file has the clips (LandMen.cpp, StanceOf); no other man is touched.
 *
 * No Unreal types. Tools/land_trench_men/run.sh checks it in the cloud on every soldier file.
 */
namespace LandMen
{
	/** From the floor under a gunner's boots up to what her bipod stands on (LandTrench::GunRest, which is cut so). */
	constexpr double TrenchGunRest = 1.07;

	/** Give a loaded file the poses it can have. How many: 0, and the file as it was, where it lacks the clips or bones they
	 * are made from (the sailors). Call it before the file joins a crowd. */
	int StandTo(Soldier& S);
}
