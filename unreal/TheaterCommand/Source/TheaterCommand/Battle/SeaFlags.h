#pragma once

// The flag each ship of a fleet action flies, moving in the wind over her (-TheaterSeaFlags=1, off by default; the owner,
// 23 December 2026: "should there be a flag of the country waving in the wind?"). Where she hoists it, how big it is, and
// the cloth's points each frame. The pictures on them are the campaign table's own (Campaign/CampaignFlags).
//
// Plain C++20, engine-free: the stage (AAirStage::ShowFlags) lays and draws it, and Tools/sea_flags holds it over every
// ship in the game. Metres and seconds; the world's Z up; every [EST] a number set by eye.

#include <cstdint>
#include <string>

namespace ShipDecks
{
	struct Grid;
}

namespace SeaFlags
{
	struct P3
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};

	/** The cloth's points: Along steps out along its fly, Down steps down its hoist. */
	inline constexpr int Along = 14, Down = 5;
	inline constexpr int Points = (Along + 1) * (Down + 1), Corners = Along * Down * 6;

	/** Which flag she flies: Nation's own as the campaign's table has it ("JPN" is JAP there and "GBR" UK), but for
	 * Britain's ships at sea, which never wore the Union Flag there: "UK.navy", the White Ensign, for a warship and
	 * "UK.trade", the Red Ensign, for a merchant ("mv"), the Union in the corner of both. */
	std::string FlagOf(const std::string& Nation, const std::string& Class);
	/** Whether a ship of Class flies one: every surface ship. A submarine hauls hers down before she dives. */
	bool Flies(const std::string& Class);

	struct Spot
	{
		P3 Head;              // her flag's upper corner at the hoist, in her own frame (Battle/ShipDecks')
		double Hoist = 0.0;   // how deep the cloth is, and how long
		double Fly = 0.0;
		bool bMasthead = false; // at the very head of her mast
		bool bMast = false;     // or on it lower down, found on her model
	};
	/** Where she hoists it: a warship on her mainmast at the height of her model's "ensign" socket, or, where her model has only the
	 * staff on her stern, at her masthead, as a small ship does going into action; a merchant from the staff on her stern.
	 * Long: her length. Decks: where her masts stand; null, and it is the socket whatever it is. */
	Spot HoistOf(const std::string& Class, double Long, const P3& Ensign, const ShipDecks::Grid* Decks);

	/** One flag's motion, kept from frame to frame. */
	struct Cloth
	{
		uint32_t Seed = 1;
		bool bSet = false;
		double Age = 0.0;               // seconds it has flown
		double Yaw = 0.0, Speed = 0.0;  // the way it streams (radians, the world's) and the air it streams in (m/s)
		double Wave = 0.0, Ripple = 0.0; // how far its two waves have run (radians)
	};
	/** Dt seconds on in air moving (AirX, AirY) metres a second over her: the wind less her own way. The flag swings after it. */
	void Step(Cloth& Of, double AirX, double AirY, double Fly, double Dt);

	/** The cloth now, Points points row by row from the head: Head and Up (her own up, of length 1) in the world, metres;
	 * three numbers a point into At and into Facing (the side its triangles show), and into Shade how light the cloth is
	 * there, 0 to 1: its folds, its grime, and the soot of a ship that has been hit. Torn, 0 to 1: how much of its fly end
	 * is shot and blown away. */
	void Lay(const Cloth& Of, const P3& Head, const P3& Up, double Hoist, double Fly, double Torn, float* At, float* Facing, float* Shade);
	/** Point (I along, J down)'s place on the picture: across from the hoist, and down. */
	void Picture(const Cloth& Of, double Torn, int I, int J, float& OutU, float& OutV);
	/** The triangles, Corners corners, wound as the engine wants them for Facing. */
	void Triangles(uint32_t First, uint32_t* Into);
}
