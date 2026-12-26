#pragma once

#include "Battle/LandField.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

/**
 * A battlefield's rivers as water (release 2, the trial word "riverwater"; Brian, 24 December 2026: "improving the
 * graphics for all Lancy and air battles ... realistic like I'm watching a World War II movie", and of all graphics "Make
 * it look great"). The rules mark a river in squares 25 m across, and the scene painted those squares blue: a carpet
 * that climbed its own banks, as wide as a square here and three there, and ended where the field does. Here the river is
 * dug: its edge a smooth line through the squares, its banks a cut face of raw earth in one place and a trodden beach in
 * another, its bed falling away under a level sheet of water, and it runs on out of the field into the country beyond.
 *
 * Plain C++, no engine. LandField asks it for the ground's shape near the water (Cut) and which places are wet (Off), and
 * the sheet itself (Sheet) with the two pictures its paint reads (Shore, Round: how far out from the bank and which way it
 * runs, and what stands round it to be mirrored in it). The paint is M_LandRiver, whose text is Battle/LandRiverInk.inl.
 *
 * Looks only: the fight knows its squares as it did. Off, nothing here is asked and the field is laid as before.
 */
namespace LandRiver
{
	/** What the rules marked: their squares, row by row from the field's south-west corner. */
	struct Plan
	{
		int Cols = 0, Rows = 0;
		double Cell = 25.0;
		/** 1 for a square of water, a bridge's and a blown bridge's among them. */
		std::vector<uint8_t> Wet;
		/** 1 for a square with houses on it (may be left empty): there the bank is a wall of stone, and the ground behind it
		 * stays as it was, for the houses stand on it. */
		std::vector<uint8_t> Built;
		/** How far past the field's edges the near ground reaches, metres, and the raster's pixel. */
		double Band = 250.0, Res = 2.0;
		uint64_t Seed = 1;
	};

	class Water
	{
	public:
		/** How far from the water's edge a bank reaches: past it the ground is as it was. */
		static constexpr double Reach = 18.0;
		/** How far beyond the band the river is drawn on into the country, metres, before it is lost behind the land. */
		static constexpr double RunsOn = 1700.0;
		/** What Off answers where no water is near. */
		static constexpr double None = 1000.0;

		/** Lays the water. Height: the squares' heights, the wet ones' (which lie down in the bed) lifted here to the land's
		 * on either side, since the bed is dug by Cut. Nothing if no square is wet. */
		void Lay(const Plan& P, std::vector<double>& Height);
		/** Lays the river on beyond the band. Land: the country's height out there without the river. */
		void RunOn(const std::function<double(double X, double Y)>& Land);
		bool Empty() const { return D.empty(); }

		/** Metres from the water's edge: over 0 on the bank, under 0 in the water; None where none is near. */
		double Off(double X, double Y) const;
		/** The water's level at a place in it or near it. */
		double Level(double X, double Y) const;
		/** The ground's height there with the bank cut and the bed dug. Z: the land's as it lay. */
		double Cut(double X, double Y, double Z) const;
		/** 0 where the bank is a gentle beach, 1 where it is a cut face. */
		double Steep(double X, double Y) const;
		/** 1 where the bank is a town's, walled with stone, 0 in the open. */
		double Quay(double X, double Y) const;
		/** Which way it runs at a place in it (a unit way). */
		void Runs(double X, double Y, double& OutX, double& OutY) const;

		/** The sheet of water: level, a little wider than the river, so that its edge lies under the bank. Its colours:
		 * R and G which way it runs (128 none), B how deep (255 at 2.5 m), and it is lit from above. */
		LandField::Mesh Sheet(const std::function<double(double X, double Y)>& Bed) const;

		/** Which part of the field its pictures cover: their first pixel's outer corner, and a pixel's metres. */
		struct Place
		{
			int W = 0, H = 0;
			double X0 = 0.0, Y0 = 0.0, Metre = 2.0;
		};
		/** The part of the field a picture must cover: the water and Round metres about it. */
		Place PlaceOf(double Round, double Metre) const;
		/** The rows of the river that leave the band: for the tests and the notes. */
		struct Arm
		{
			/** 0 out to the west, 1 east, 2 south, 3 north; At the middle of it along that edge; Half its half width. */
			int Side = 0;
			double At = 0.0, Half = 0.0;
			std::vector<double> High; // its level every ArmStep metres out from the band's edge
			bool bWide = false;       // a lake's or a great river's whole edge: it does not taper
		};
		const std::vector<Arm>& Arms() const { return Out; }
		static constexpr double ArmStep = 50.0;

	private:
		Plan Of;
		double FW = 0.0, FH = 0.0;
		// its own raster over the part of the field near the water: metres off the edge, and which way the water runs
		int NX = 0, NY = 0;
		double RX0 = 0.0, RY0 = 0.0;
		std::vector<float> D, RunX, RunY;
		std::vector<double> High; // the water's level, one a square, spread to the dry squares about it
		std::vector<uint8_t> Close; // squares 25 m across over the raster: whether the water's edge or the water is in reach
		int CX = 0, CY = 0;
		std::vector<Arm> Out;
		double Slope[4] = { 0.0, 0.0, 0.0, 0.0 };

		void Flow();
		double Bilinear(const std::vector<float>& R, double X, double Y) const;
		double LevelIn(double X, double Y) const;
		bool Inside(double X, double Y) const { return X >= RX0 && Y >= RY0 && X < RX0 + NX * Of.Res && Y < RY0 + NY * Of.Res; }
		/** How far a river leaving by a side has wandered sideways, Far metres out of the field. */
		double Strays(int Side, double Far) const;
		/** Out past which side a place lies, and how far; false in the field. */
		bool Beyond(double X, double Y, int& Side, double& Far) const;
		double ArmOff(const Arm& A, double X, double Y, double Far) const;
		const Arm* Nearest(double X, double Y, double& Off, double& Far) const;
	};

	/** The ripples' picture, Side by Side points (a power of two), four bytes a point, that goes on past its own edges: R and
	 * G the slope of slow water, east and north, B and A that of small quick ripples, 128 level, a quarter of the way to its end in the mean (RippleMean).
	 * Waves of many lengths and ways laid over each other, none longer than a third of it, so that it repeats unseen. */
	std::vector<uint8_t> Ripples(int Side);
	/** The slopes' root mean square in it, for either pair. */
	constexpr double RippleMean = 0.25;

	/** Says in the picture of a river's banks (LandField's MapRiver: Lies, W by H points of Metre metres) how far one can look from
	 * where nothing stands before anything can be met: in B wherever G is 0, 2 a metre, 0 close to what stands, so that the water's
	 * paint does not look for something to mirror where there is nothing (LandRiverInk.inl's Clear). Never too far. Gives back how
	 * high the tallest thing reaches over the water, metres. */
	double SayClear(int W, int H, double Metre, std::vector<uint8_t>& Lies);
}
