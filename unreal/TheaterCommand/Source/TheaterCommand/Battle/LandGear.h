#pragma once

#include "Battle/LandKit.h"

#include <cstdint>
#include <string>
#include <vector>

/**
 * What the crews strap on (release 2, the row "armourskin"; Brian, 23 December 2026: "can we make the tanks and vechicles
 * upleveled in graphics now too?", and of the planes the same day "i dont want them all to look exactly the same"):
 * rolled tarpaulins and bedding, packs, crates, fuel cans and spare track links, each vehicle her own load by her number
 * in the battle and her army's habit (the Americans and the British heaped, the rest sparer), some with nothing.
 *
 * Nothing is placed by hand. A model is looked at from above, from the front, from behind and from both sides as she
 * stands in this battle's fit (her swaps chosen), and a thing goes where there is a plate that takes it: flat enough, wide
 * enough, clear of her hatches, her marks, her exhausts and the sweep of her turret and gun, never down in an open
 * fighting room. Where there is none, it is left behind. The pieces are plain shapes of our own, added to the near hull's
 * and turret's meshes (no draw more), and never past them: from 140 m they are a pixel or two.
 *
 * Plain C++, no engine: Tools/land_armour draws it and runs its test on the same code.
 */
namespace LandGear
{
	/** One thing on her, for the log and the test. */
	struct Thing
	{
		enum Sort { Roll, Pack, Crate, Can, Links };
		Sort What = Roll;
		int Body = -1;
		LandKit::V3 At;                // its middle, model axes at rest
		double Long = 0.0, Wide = 0.0, High = 0.0;
	};

	/** What is added to one body: model axes, metres from the body's pivot, wound as the model files are; its paint and
	 * its share of the burning a point; and what stuff each point is (LandArmour::Stuff). */
	struct Load
	{
		int Body = -1;
		LandKit::Mesh Mesh;
		std::vector<uint8_t> Stuff;
	};

	/** The plates of a model that will take a load (the search is made once a model: some tens of milliseconds). */
	class Rack
	{
	public:
		explicit Rack(const LandKit::Model& M);
		/** What vehicle Seed carries: into Out, one entry a body that has something; and the things, where asked. */
		void Pack(uint32_t Seed, const std::string& Nation, std::vector<Load>& Out, std::vector<Thing>* Things = nullptr) const;

	private:
		/** A view of a body along one way: how far out its nearest skin lies, cell by cell. */
		struct View
		{
			LandKit::V3 Right, Up, Out; // the picture's two ways and the way to the eye (unit, model axes)
			double Lo[2] = { 0.0, 0.0 };
			int Cols = 0, Rows = 0;
			std::vector<float> Far;     // how far out along Out the skin is (model origin 0); none: -1e9
			std::vector<uint8_t> Shut;  // nothing may lie here
			int Body = -1;
		};
		struct Plate
		{
			LandKit::V3 At, Right, Up, Out; // where a load's foot stands and its frame
			bool bOk = false;
		};
		static constexpr double Cell = 0.04;
		static constexpr float Nothing = -1e9f;

		void Look(View& V, const std::vector<int>& From, const LandKit::V3& Right, const LandKit::V3& Up, const LandKit::V3& Out) const;
		void Shut(View& V, const LandKit::V3& Middle, double Radius) const;
		/** A plate for a load half by half (along Right and Up, turned if bTurned), its foot's middle at (U, W); Rough: how
		 * uneven it may be; bPit: whether a hollow is let be. */
		Plate Fit(const View& V, const std::vector<uint8_t>& Taken, double U, double W, double HalfU, double HalfW, double Rough, double High) const;
		static void Take(const View& V, std::vector<uint8_t>& Taken, double U, double W, double HalfU, double HalfW);

		const LandKit::Model* Model = nullptr;
		View Deck, Nose, Tail, Back, SideL, SideR; // the hull's top, front and rear; the turret's rear and sides
		double Swing = 0.0;     // how far out her turret (not her gun) reaches from its pivot
		double GunLow = 1e9;    // the lowest her barrel hangs over her own deck, metres up
		double DeckUnder = 0.0; // the highest the hull stands just outside the turret
		double LinkWide = 0.4;
		LandKit::V3 Pivot;
		int HullBody = -1, TurretBody = -1;
	};
}
