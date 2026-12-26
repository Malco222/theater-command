#pragma once

#include "AirLand.h"

#include <cstdint>
#include <string>
#include <vector>

/**
 * The home field under the opening's take-off (AIR-SCENE.md item 121, the row flyClimbShot; 23 December 2026, the Mac's
 * own pictures: "the take-off scene is nearly black, smeared ground, no airfield"). The flyover's third shot sees the
 * defence's first squadron off its field from some 65 m up, and there was no field: the country 15 to 40 km from the
 * target is a picture of 24 or 96 m a point, and nothing was built on it. This is that field, for that one shot:
 *  - its ground, in three pictures round where the shot looks, half a metre a point near to and 10 m far off, painted by
 *    the country's own painter (AirLand::Country: the same fields, woods and villages, only finer) with the field laid
 *    over it (Paint): the runway and its joints, tyre marks and mended craters, the taxiing track, the hard standings with
 *    their oil, the worn grass;
 *  - what stands on it (Build): hangars (one of them burnt out), the watch office, huts, earth-banked pens, lorries, a
 *    light flak posts, a wind sleeve, the ground crews; and the country's woods, hedges and houses raised off the picture;
 *  - its other fighters (Made::Fighters): in their pens, in a row before the hangars and a second flight taxiing out,
 *    drawn by the scene as any aircraft, on the wheels given here (their files have none).
 * Plain C++ with no Unreal types, so that the cloud's test builds and pictures the very field the scene shows
 * (Tools/air_show/air_field_test.cpp). Everything is set out in the field's own metres: Ahead along the take-off from
 * where the squadron stood, Aside to its right, Up from the ground.
 */
namespace AirField
{
	/** What the shot gives (AirDesk::Flyover::Home) and the raid's board. */
	struct Site
	{
		/** Where the squadron stood, board metres, and the way it takes off, radians clockwise from the board's north. */
		double X = 0.0, Y = 0.0, Heading = 0.0;
		/** Where the shot's eye is halfway through it, and the way it looks (as Heading). */
		double EyeX = 0.0, EyeY = 0.0, Look = 0.0;
		std::string Nation;
		/** Its fighters' span, metres. */
		double Span = 10.5;
		uint64_t Seed = 1;
		/** Never bombed yet (Wheeler Field on the morning of 7 December 1941): no hangar burnt out, no craters filled, no
		 * runway mended or sprayed over, no flak posts manned; its fighters in rows on the apron, wing to wing, as they stood
		 * that morning, and not each in its pen. */
		bool bUntouched = false;
		/** In the tropics: palms along its huts. */
		bool bPalms = false;
	};

	/** A point of the board in the field's own metres, and back. */
	void ToField(const Site& S, double X, double Y, double& Ahead, double& Aside);
	void ToBoard(const Site& S, double Ahead, double Aside, double& X, double& Y);

	/** The ground's three pictures, finest first: each lies over the next, not in a hole of it. */
	std::vector<AirLand::Frame> Frames(const Site& S);

	/**
	 * Paints rows [Row0, Row1) of a picture (RGBA bytes and heights, the whole picture's): the country's painter
	 * outside the field, and inside its bounds the field: the season's grass (Painter::GrassInk) worn and mown, all hard
	 * ground, and the heights of what Build stands on it, so that the painter's shadows (ShadeRows, after every row) are
	 * theirs too. Any thread, any rows.
	 */
	void Paint(const Site& S, const AirLand::Country& Country, const AirLand::Frame& F, int Row0, int Row1, uint8_t* Rgba, float* Heights);

	/** A mesh in metres (Ahead, Aside, Up: Unreal's X, Y, Z turned by the heading), flat shaded, a colour a point (sRGB). */
	struct Mesh
	{
		std::vector<float> Points, Normals;   // three numbers a point
		std::vector<uint8_t> Colours;         // red, green, blue a point
		std::vector<int> Triangles;           // three points a face, wound as Unreal's procedural meshes are
		size_t Count() const { return Points.size() / 3; }
	};

	/** A mesh in pieces of at most Most points each, whole faces: the scene lays one a frame, not all in one. */
	std::vector<Mesh> Cut(const Mesh& Whole, size_t Most);

	/** One of the field's other fighters: where it stands, the way it faces off the take-off's (degrees clockwise), its
	 * nose's lift as it sits on its tail wheel; bRolls: on its way down the taxiing track, against the take-off's way, at
	 * RollSpeed; else parked, its engine still. */
	struct Stand
	{
		double Ahead = 0.0, Aside = 0.0, Up = 2.0, Heading = 0.0, Pitch = 0.0;
		bool bRolls = false;
	};
	inline constexpr double RollSpeed = 6.0; // metres a second

	struct Made
	{
		/** What stands on the field and in the country round it, the parked fighters' wheels too. */
		Mesh Works;
		/** The wheels of those that roll, moved with them. */
		Mesh Wheels;
		std::vector<Stand> Fighters;
		int Trees = 0, Houses = 0;
	};

	/**
	 * Builds the field, and raises the country's trees and houses off the middle picture (Middle, its colours and
	 * heights as Paint left them, before ShadeRows).
	 */
	Made Build(const Site& S, const AirLand::Country& Country, const AirLand::Frame& Middle, const uint8_t* Rgba, const float* Heights);

	/** The field's bounds as a distance, metres: under 0 inside. */
	double Bounds(const Site& S, double Ahead, double Aside);
	/** Its hard ground's share of a point (0 grass, 1 hard) as it is painted at a picture's step T, for the test. */
	double Hard(const Site& S, double Ahead, double Aside, double T);

	/** The most faces the country's trees round a field may have: past it Build thins its far woods (deep forest). */
	inline constexpr size_t TreeFacesMost = 340000;

	/** The runway: from Ahead RunwayFrom to RunwayTo, RunwayWide across, its middle RunwayAside to the right. */
	inline constexpr double RunwayFrom = -500.0, RunwayTo = 1500.0, RunwayWide = 60.0, RunwayAside = 12.0;
}
