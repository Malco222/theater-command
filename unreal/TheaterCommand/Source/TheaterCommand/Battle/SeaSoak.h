#pragma once

#include "Battle/SeaDirector.h"
#include "Battle/SeaRush.h"

#include <functional>
#include <vector>

/**
 * Where the film camera stands aboard a ship as the water of a shell that missed comes down on her (release 2, the row
 * "seadrench" over "seaaboard"; Battle/SEA-GRAND.md, "Water over the bow"; the owner, 25 December 2026: "Make the water missed
 * shots dramatic", "With water splashing out everywhere"). The shell goes in close beside her, and the cut is to her deck in that
 * very moment: past her men the column shoots up, higher than her masts, hangs, and its water breaks on her planks two to four
 * seconds later. Where it will fall is known by then (Battle/SeaDeluge).
 *
 * The places are those that were tried on her finest model for the men's run to their guns (SeaRush::Stand, each with how far off
 * her steel is every way it can look), so nothing is baked for this. Here is the choice among them: the column in the open, the
 * water coming down before the glass and not on it, and men between.
 *
 * Her own frame, as the crews have it: x ahead of amidships, y to starboard, z up from her waterline, metres. Plain C++, no engine.
 */
namespace SeaSoak
{
	using FreeEye::Vec;
	using Water = SeaDirector::Aboard::Water;

	/** The picture's width, degrees; the seconds it stands, how long it looks at the column before it turns to where the water comes
	 * down, and how long it takes to turn. */
	inline constexpr double Lens = 62.0, Stands = 7.0, Holds = 0.7, Turns = 3.0;
	/** 0 to 1: how far it has turned, so many seconds after the cut. */
	double Turned(double Seconds);
	/** Her men every so many seconds, so often after now (ShipCrew::Fleet::Foresee). */
	inline constexpr double Every = 0.5;
	inline constexpr int Many = 10;
	/** Nearer than this no water may come down: it would be the whole picture. Metres. */
	inline constexpr double Dry = 4.0;
	/** A picture worth less is not cut to. */
	inline constexpr double Least = 0.45;

	/** One of her great guns as it lies now: its muzzle, the way it points (of length 1) and how much of it stands out of its
	 * house. Nobody has a camera beside it, nor before it while she fights. */
	struct Barrel
	{
		Vec Muzzle, Way;
		double Long = 10.0;
		// (where its house stands, and the way it points when stowed: degrees from her bow toward starboard)
		Vec Pivot;
		double Rest = 0.0;
	};

	/** A fire that burns aboard her: where on her deck, and how wide it is, metres. */
	struct Fire
	{
		Vec At;
		double Across = 6.0;
	};
	/** What her own fires do to a picture made on her deck: how much of it their flames fill, how much of it their smoke hides
	 * (both 0 to 1), and whether whoever holds the camera would be burnt there. */
	struct Blaze
	{
		double Flames = 0.0, Smoke = 0.0;
		bool bBurnt = false;
	};
	/** From Eye along Yaw and Up, Wide degrees across. Air: the wind over her deck as she goes, metres a second, in her own frame. */
	Blaze Burns(const Vec& Eye, double Yaw, double Up, double Wide, const std::vector<Fire>& Fires, const Vec& Air);

	/** Her deck's or a roof's height at a place of hers (the sea's where she has none): what stands between a place and the sun. */
	using Floor = std::function<double(double X, double Y)>;
	/** 1 where the sun reaches a place of hers, 0 in her own shade. Sun: the way to it in her frame. */
	double SunAt(const Vec& At, const Vec& Sun, const Floor& Her);

	struct Shot
	{
		Vec Eye;
		double Yaw0 = 0.0, Yaw1 = 0.0, Up0 = 0.0, Up1 = 0.0; // degrees, as SeaRush::Shot
		double Worth = 0.0;                                  // 0 to 1; 0: none
		double Column = 0.0, Falls = 0.0, Men = 0.0;         // how much of the column is seen, how many falls, how many men at a time
		double Steel = 0.0, Lit = 0.0;                       // how much of the picture is her, and how much of that the sun is on
		double White = 0.0;                                  // how much of it the water she is under fills, while it hangs there
		double Barred = 0.0;                                 // how much of its middle is a boat, a mast or a seaplane of hers close by
		double Burning = 0.0;                                // how much of it the flames and the smoke of her own fires take
	};
	/** The best picture from that stand. W: the falls' Z is the deck there. Sun as SeaRush::Judge has it; Her: empty, her own shade is
	 * not asked for. Fires, Air: what burns aboard her, and the wind over her deck, as Burns has them. */
	Shot Judge(const SeaRush::Stand& From, const SeaRush::Crew& Then, const Water& W, const std::vector<Barrel>& Guns, const Vec& Sun, const Floor& Her = Floor(), const std::vector<Fire>& Fires = {},
		const Vec& Air = Vec());
}
