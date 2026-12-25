#pragma once

#include "Battle/FreeEye.h"
#include "Battle/ShipCrewCore.h"
#include "Battle/ShipDecks.h"

#include <vector>

/**
 * Close beside a ship's deck (release 2, the row "deckcrew"; Battle/SEA-LIVE.md, Battle/DECK-CREW.md). Brian, 25 December
 * 2026: "lets make the sailors look more detailed when up close". His camera in a sea battle he commands stops 40 m from
 * what it looks at; where that is a ship with a living crew, one more turn of the wheel brings it on to her men.
 *
 * Like a cameraman in a boat alongside: he keeps station on her, looks at one place on her side, and may go along her, up
 * her upper works, round that place and nearer. He never comes aboard and never inside her: everything of hers has a wall
 * round it, smooth enough to slide along, and he stays outside it.
 *
 * Her own frame here is the crew files': x ahead of amidships, y to starboard, z up from her waterline, metres. Plain C++,
 * no engine: Tools/sea_live flies it round every ship of the game.
 */
namespace SeaDeckEye
{
	using FreeEye::Vec;

	/** What one ship's model gives: how far out she stands, how high her rail is, and where her men are. Made once a model. */
	struct Shape
	{
		static constexpr double Cell = 1.0;
		/** Along her: the first column's middle (her stern) and the last's; between Aft and Fore he may look at her. */
		double From = 0.0, Aft = 0.0, Fore = 0.0;
		int Cols = 0, Tall = 0;
		/** [0] port, [1] starboard. Cols x Tall, from her stern and from the water: how far out from her middle anything of
		 * hers stands there or near there, never steeper than Steep (0: nothing). */
		std::vector<float> Wall[2];
		/** Cols: her deck at the rail, and how high above it there is something of hers to look at. */
		std::vector<float> Deck[2], High[2];
		/** Where her men stand, under their feet, by side. */
		std::vector<Vec> Men[2];

		bool Good() const { return Cols > 1 && Tall > 1 && Fore > Aft && (!Men[0].empty() || !Men[1].empty()); }
		/** How far out her wall stands (Hand 0 port, 1 starboard) at X along her and Z up. */
		double WallAt(int Hand, double X, double Z) const;
		double DeckAt(int Hand, double X) const;
		double HighAt(int Hand, double X) const;
		/** A place in her frame moved out of her, to the side it is on (Hand), no nearer to her wall than Clear. */
		Vec Outside(int Hand, const Vec& At) const;

		static constexpr double Steep = 1.0, Clear = 1.0, Feel = 0.9;

	private:
		double Of(const std::vector<float>& Row, double X) const;
	};

	/** From her crew's plan and her decks (ShipCrew::ReadPlan, ShipDecks::Of her model). Not Good: nobody of hers to look at. */
	Shape ShapeOf(const ShipCrew::Plan& Plan, const ShipDecks::Grid& Decks);

	/** How she lies in the water. */
	struct Lying
	{
		Vec At;              // her waterline amidships on the board: X east, Y north
		double Heading = 0.0, Heel = 0.0, Pitch = 0.0, Heave = 0.0; // radians, as SeaShow::ShipOut has them in degrees; metres
	};

	/** The view, once he is alongside. */
	class View
	{
	public:
		/** The nearest he comes to her side, where he begins, and from where one more turn outward leaves her, metres. */
		static constexpr double Nearest = 7.0, First = 20.0, Leaves = 27.0;
		/** How far round he may look along her, degrees off square to her side; and up and down. */
		static constexpr double Round = 74.0, TiltLeast = -12.0, TiltMost = 52.0;

		/** Alongside Her, on the side the eye is on, from a view with its eye there looking so (board: radians, clockwise
		 * from north): beside the men nearest to what he looked at. */
		void Begin(const Shape& Her, const Lying& Lies, const Vec& Eye, const Vec& Look, double Heading);
		/** One frame. Feed: his hands (SeaFreeEye::InputOf). */
		void Update(const Shape& Her, const Lying& Lies, const FreeEye::Input& Feed, double Dt);
		/** Whether he has turned the wheel outward past Leaves. */
		bool Left() const { return bLeft; }

		/** Eye and what it looks at, on the board. */
		Vec Eye() const { return EyeAt; }
		Vec Look() const { return LookAt; }
		double Heading() const { return HeadingNow; }
		double Tilt() const { return Down.X; }
		double Arm() const { return Off.X; }
		/** 0 port, 1 starboard. */
		int Hand() const { return Side; }

		/** A place on the board in her frame, and back, as she lies, her rocking eased as the view takes it. */
		Vec Mine(const Lying& Lies, const Vec& Board) const;
		Vec Board(const Lying& Lies, const Vec& Hers) const;

	private:
		/** A number on a soft spring: no jump in it or in its speed, never faster than it is allowed. */
		struct Spring
		{
			double X = 0.0, V = 0.0, Want = 0.0;
			void Set(double To) { X = Want = To; V = 0.0; }
			void Step(double Rate, double Fastest, double Dt);
		};
		void Place(const Shape& Her, const Lying& Lies);

		int Side = 1;
		/** Along her; above her deck's rail; round, radians (0 square to her side, plus clockwise from above); down, radians;
		 * how far off. */
		Spring Along, Above, Around, Down, Off;
		/** Her deck under what he looks at, eased along her. */
		Spring Rail;
		/** Her rocking at what he looks at, eased: up, and over to starboard. */
		double RockUp = 0.0, RockOver = 0.0;
		bool bLeft = false;
		Vec EyeAt, LookAt;
		double HeadingNow = 0.0;
	};
}
