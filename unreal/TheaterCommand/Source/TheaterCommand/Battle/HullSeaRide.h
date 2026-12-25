#pragma once

#include "Battle/HullSea.h"
#include "Battle/SeaShow.h"

#include <cstdint>
#include <map>
#include <vector>

/**
 * THE SEA AGAINST A SHIP, for the ships of the sea battle's show (the row "hullsea"; Battle/HULL-SEA.md): who carries them on
 * the waves that are drawn, in place of the show's own table of swings, and tells the wakes what the water does at their sides.
 * Plain C++20 with no engine; Battle/HullSeaScene draws it, Tools/hull_sea and Tools/fleet_sea/scene_test play battles with it.
 */
namespace HullSea
{
	/** A sea that is drawn with waves of its own (the real water, Battle/FleetSea). */
	class DrawnWater : public Water
	{
	public:
		/** Whether it is the sea one sees now (under the sea's face the stage's level sheet is, and this one stands still). */
		virtual bool Shown() const = 0;
		/** From trough to crest of the highest third of its waves (metres). */
		virtual double Significant() const = 0;
	};

	class Riders final : public SeaShow::Rider
	{
	public:
		/** Wind in metres a second, Toward the way it blows (radians from east toward north); Real: the sea that is drawn, kept by the
		 * caller for as long as this (none: the stage's level one is, and the ships get waves made for them). */
		void Begin(double Wind, double Toward, uint64_t Seed, const DrawnWater* Real);
		void End();
		/** A ship as she is laid: her model's length, and how far behind the tip of her deck her stem meets the water (metres; below
		 * 0: her model does not tell). */
		void Shape(int Key, double Long, double Rake);
		/** Each frame before the show's step: the time it goes to, where the eye is on the board, the ship it looks at (-1 none). */
		void Step(double Now, double EyeX, double EyeY, int LookAt);
		void Ride(double T, double TurnHeel, SeaShow::ShipOut& Her) override;
		/** What the show was last told of her. */
		HullSea::Ride Told(int Key) const;
		/** What else she was drawn leaning by (her list, a hit's rocking, her guns'), for the water at her side in the next frame. */
		void More(int Key, const HullSea::Ride& Also);
		/** Her sides' water, for the wakes (FleetWake::Ship::Wash). */
		void Tell(int Key, FleetWake::Ship& Her) const;
		/** The waves that struck hard since this was last asked. */
		void TakeHits(std::vector<Hit>& Out) { All.TakeHits(Out); }
		/** Her ride and the water at her sides; none for a ship not carried. */
		const Ship* Of(int Key) const { return All.Of(Key); }
		/** The ships whose sides are worked out, the nearest first. */
		const std::vector<int>& Sided() const { return All.Sided(); }

	private:
		/** The waves they are on now. */
		struct Under final : Water
		{
			const DrawnWater* Real = nullptr; // (while it is shown)
			Swells Level;
			double At(double X, double Y) const override { return Real ? Real->At(X, Y) : Level.At(X, Y); }
			double Significant() const { return Real ? Real->Significant() : Level.Significant(); }
		};
		struct Known
		{
			double Long = 0.0, Rake = -1.0;
			HullSea::Ride Told, More;
		};
		Under Sea;
		Fleet All;
		std::map<int, Known> Ships;
		const DrawnWater* Drawn = nullptr;
		bool bOn = false;
	};
}
