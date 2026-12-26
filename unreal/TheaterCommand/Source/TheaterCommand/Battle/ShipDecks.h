#pragma once

// Where a ship's decks, roofs and sides really stand, read off the model she is drawn with, so that what burns on her
// burns on her. Until 23 December 2026 every fire, leak and burst was put at a third of her height above the water, at
// most 9 m, on every ship: right on a battleship, but 5 m over a destroyer's deck (the owner, of a destroyer struck
// amidships: "the fire on the ship is floating in the air") and inside a carrier's hangar, under her flight deck.
//
// Plain C++20, engine-free: the stage (AAirStage) and the hits' looks (FShipLooks) call it, and Tools/ship_decks holds it
// over every ship in the game. All in metres, in the model's own frame as the game has it: her bow toward -X, her right
// hand at -Y, Z up from her waterline.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ShipDecks
{
	/** A mast or a staff: something thin that stands up by itself, from its foot (or where it comes clear of what stands
	 * round it) to its head. */
	struct Pole
	{
		float X[2] = {}, Y[2] = {}, Z[2] = {}; // foot and head

		/** Where it stands at height Up. */
		void At(double Up, double& OutX, double& OutY) const;
	};

	/** The heights of one ship: made once from her model's triangles, then only read. */
	struct Grid
	{
		static constexpr float Nothing = -1.0e6f; // (no part of her there)

		double X0 = 0.0, Y0 = 0.0, Z0 = 0.0; // the grid's low corner
		double Cell = 0.5;                   // a cell's side
		int Cols = 0, Rows = 0, Tall = 0;    // along her, across her, up
		std::vector<float> Top;              // Cols x Rows: her topmost surface over each cell
		std::vector<float> Deck;             // Cols x Rows: the deck or roof there to stand on (Top without wires, rails and masts)
		std::vector<float> Side[2];          // Cols x Tall: how far out she stands at that height, to +Y and to -Y
		std::vector<Pole> Poles;             // her masts (a cell is wider than most of them), and whatever else stands so

		bool Good() const { return Cols > 0 && Rows > 0 && !Top.empty(); }
	};

	/** Reads a model: At three numbers a point, Index three a triangle (a corner past the points is passed over). An empty
	 * grid for a model with nothing in it or with a number that is none. */
	Grid Of(const float* At, size_t Points, const uint32_t* Index, size_t Corners);

	/** The deck or roof at (X, Y): what a burst there bursts on. False where she has none. */
	bool DeckAt(const Grid& Of, double X, double Y, double& OutZ);
	/** The same with what stands about on her decks and is too narrow for Deck, which passes over it: a ventilator, a locker, a
	 * davit, the stalk of a director. It is what an eye down among it cannot look past. Rails, and wires and yards overhead, are left out. */
	bool BulkAt(const Grid& Of, double X, double Y, double& OutZ);

	struct Place
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};

	/**
	 * The seat of a fire (or anything else that stands on her) Across metres wide, asked for at (X, Y): the nearest place
	 * with a level deck or roof under most of it, no farther than Reach along her and never over her side; its Z the deck's
	 * own, so that its foot is on the plating and whatever stands higher stands in it. False if she has nothing there.
	 */
	bool Seat(const Grid& Of, double X, double Y, double Across, double Reach, Place& Out);

	/** What a hit's look has on her: a fire on her deck; a fire out of her side under the deck's edge (a carrier's hangar
	 * openings); a burst, or steam from a vent, on whatever stands there; steam or a glancing shot at her side. */
	enum class Look { Fire, SideFire, OnDeck, AtSide };
	/** The place for it Across metres wide, asked for X along her on one hand (Seat, Flank): false where she has none. */
	bool For(const Grid& Of, Look What, double X, double Across, double Reach, double Hand, Place& Out);

	/** How far out her side stands at X and Z on one hand (Hand over 0: her +Y; else her -Y): Out's Y, a hand's breadth
	 * outside the plating. False where she has no side at that height. */
	bool Flank(const Grid& Of, double X, double Z, double Hand, Place& Out);

	/** Her plating itself at X and Z on one hand, for a mark that lies on it (Battle/ShipScarCore): Out's Y no farther out than
	 * the steel of that half metre, or, where that has none, of the nearest within a metre. False where she has none there. */
	bool Plating(const Grid& Of, double X, double Z, double Hand, Place& Out);
}
