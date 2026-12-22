// The door a tip sends the player to, as the game in hand names it.
//
// (Release 2, tc.UI.BuildDoor; Brian, 16 December 2026: "i still dont find an easy place to build units?" The campaign
// playtest of 22 December 2026 then found the to-do tips, the airfield pages and lesson 10 still saying "Open the
// ARSENAL" and "Open THE HOME FRONT", two doors the one BUILD door hides.)
//
// The 3D game sets globalThis.TC_BUILD_DOOR before the rules load where it shows one BUILD door on the top bar in place
// of ARSENAL, TROOPS, BUILD and HOME FRONT (CampaignSession.cpp, beside TC_HOME_FRONT). Where it is not set, every
// sentence reads as it did: the browser game and the 3D game without the switch never see a word of this.

/** True where the game in hand shows the one BUILD door. */
export const buildDoorOn = (): boolean => !!(globalThis as { TC_BUILD_DOOR?: unknown }).TC_BUILD_DOOR;

/** Where orders are placed, for the middle of a sentence: "BUILD" behind the one door, else "the ARSENAL". */
export const orderDoor = (): string => (buildDoorOn() ? 'BUILD' : 'the ARSENAL');

/** The board of the towns, for the middle of a sentence: "BUILD" behind the one door, else "THE HOME FRONT". */
export const townsDoor = (): string => (buildDoorOn() ? 'BUILD' : 'THE HOME FRONT');
