#pragma once

#include "Battle/LandKit.h"
#include "Battle/LandMen.h"

#include <cstdint>
#include <string>
#include <vector>

/**
 * A gun's crew for the campaign's cards (release 2, Quick building; Brian, 24 December 2026: "are you able to build
 * specific infantry units, machine gun crews, mortar crews and anti-tank cannons?"): an army's own machine gun, mortar or
 * anti-tank gun as the land battle draws it, set up on the ground, and the army's own men at it as the land battle's crews
 * serve one (Battle/LandHands): the gunner's hands on her grips and his number two at the belt, a bomb held over the
 * mortar's muzzle, the layer at his wheels and the loader with his round.
 *
 * One still figure, a mesh of points, for the studio that takes the cards' pictures (Campaign/CampaignBattlePortraits). No
 * Unreal types; made aside on any thread. Tools/crew_pictures/run.sh makes every army's in the cloud and paints them.
 */
namespace LandCrewPicture
{
	struct Picture
	{
		// The weapon's own axes: x the way she fires, y her right, z up; metres, the ground at 0. Three floats a point, four
		// bytes (sRGB, and the alpha a man's look gives his points), three points a triangle, wound as LandMen winds a man's.
		std::vector<float> Points, Facings;
		std::vector<uint8_t> Colours;
		std::vector<uint32_t> Triangles;
		int Men = 0;
		std::string Title; // what the weapon's file calls her

		/** Turned clockwise from above, its middle brought over the root and the whole made smaller until no point lies
		 * farther than Reach from it, over the ground. */
		void Settle(float TurnDegrees, float Reach);
	};

	/**
	 * Crowd: built, its armies read and the men's file added under FileArmy; the crew are added to it as riders, painted by
	 * Row and each his own by Seed. WeaponText: her battle model's file. False, and why, where a file lacks what a crew holds.
	 */
	bool Make(LandMen::Crowd& Crowd, const LandMen::Soldier& Men, const std::string& FileArmy, const std::string& Row, uint64_t Seed, const std::string& WeaponText,
		const LandKit::Dress& Dress, Picture& Out, std::string& OutWhy);
}
