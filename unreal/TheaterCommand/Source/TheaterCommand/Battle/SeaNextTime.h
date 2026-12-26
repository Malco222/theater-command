#pragma once
// One thing to do better next time, on the card of a sea battle that was lost (release 2, part of the row seacommand; the owner,
// 24 December 2026 12:37Z: "making sure the gameplay during the battles is easy and fun"). The cards of land and air
// battles have had such a line since the plainer screen (LandHudWords, AirNextTime); the sea's only counted the ships and gave
// the staff's odds. One sentence or two, in the words that stand on the buttons, drawn from the orders the player's ships
// were under while the guns fired and from how many of their guns could bear. Each lesson is one that whole battles
// played by the hundred in the cloud bear out (Tip). No engine code: Tools/sea_admiral holds it.

#include <algorithm>
#include <string>

namespace SeaNextTime
{
	/** What a gun ship of his was doing in one view of the fight. */
	enum class Way : unsigned char { Free, Side, Held, Steered };

	/** How his ships were handled, kept as the views come in. */
	class Ledger
	{
	public:
		/** One of his gun ships in the fight, for so many seconds of it: what she was told, and the share of her guns that bore on
		 *  the enemy she fired at (below nought: at nobody). */
		void Ship(Way How, bool bBig, double Bears, double Seconds)
		{
			if (!(Seconds > 0.0)) return;
			double* const To = bBig ? Big : Small;
			To[static_cast<int>(How)] += Seconds;
			if (Bears >= 0.0) { Bore += std::min(Bears, 1.0) * Seconds; Fired += Seconds; }
		}
		/** B was pressed, so many seconds after the guns met (nought: before). */
		void Turned(double After) { if (TurnedAt < 0.0) TurnedAt = std::max(0.0, After); }
		/** By night every ship of his held her fire before the guns met. */
		void Hushed() { bHushed = true; }
		/** He gave the battle to the staff, or broke it off. */
		void Gave() { bGave = true; }

		bool Gone() const { return bGave; }
		bool Quiet() const { return bHushed; }
		double TurnedAfter() const { return TurnedAt; }
		/** Ship-seconds of the fight, and the share of them under one kind of order: of his big ships, his destroyers, or all. */
		double Fought() const { return Sum(Big) + Sum(Small); }
		double OfBig(Way How) const { return Part(Big[static_cast<int>(How)], Sum(Big)); }
		double OfSmall(Way How) const { return Part(Small[static_cast<int>(How)], Sum(Small)); }
		double OfAll(Way How) const { return Part(Big[static_cast<int>(How)] + Small[static_cast<int>(How)], Fought()); }
		bool AnyBig() const { return Sum(Big) > 0.0; }
		bool AnySmall() const { return Sum(Small) > 0.0; }
		/** The share of their guns that bore while they fired; 1 where none did. */
		double Bearing() const { return Fired > 0.0 ? Bore / Fired : 1.0; }

	private:
		static double Sum(const double (&Of)[4]) { return Of[0] + Of[1] + Of[2] + Of[3]; }
		static double Part(double Some, double All) { return All > 0.0 ? Some / All : 0.0; }
		double Big[4] = { 0.0, 0.0, 0.0, 0.0 }, Small[4] = { 0.0, 0.0, 0.0, 0.0 };
		double Bore = 0.0, Fired = 0.0, TurnedAt = -1.0;
		bool bHushed = false, bGave = false;
	};

	/** The battle as its card has it. */
	struct Day
	{
		bool bWon = false;
		/** The rules have the admiral's orders: without them there is no B. */
		bool bAdmiral = false;
		bool bNight = false;
		/** A battleship of his was in it. */
		bool bBattleship = false;
		/** The staff's chance for him before a shot, 0 to 1; below nought where it gave none. */
		double Chance = -1.0;
	};

	/**
	 * The line, or "" where the battle was won, or nothing he did or left undone is known to have cost him it. Won in 100 between
	 * equal fleets, 24 battles or more for each (26 December 2026): the whole fleet told to turn side-on 75, with no order 50 to 54, the big
	 * ships alone turned 54, holding their place with battleships 21, straight at the enemy 4, steered by hand 8 to 12. By
	 * night: with no order 54, holding fire until the enemy is near 67, straight at him 33. Against a fleet the staff gave him no chance
	 * against he lost 3.4 of 4.5 ships fighting on, and none by breaking off before the guns met.
	 */
	inline std::string Tip(const Day& Of, const Ledger& Book)
	{
		if (Of.bWon || Book.Gone() || Book.Fought() <= 0.0) return std::string();
		if (Of.Chance >= 0.0 && Of.Chance <= 0.1)
			return "They were far stronger than you. Press L before the guns meet: your whole fleet breaks off and comes home.";
		if (!Of.bAdmiral) return std::string();
		if (Of.bNight && !Book.Quiet())
			return "By night, press Z as the battle begins: dark and silent, your ships come close unseen and hit first.";
		// (what B is worth is known of fleets with a battleship or a cruiser in them: destroyers alone gain nothing by it)
		if (!Book.AnyBig() || Of.bNight) return std::string();
		const std::string Press = "your whole fleet turns side-on, and every gun can fire.";
		if (Book.Bearing() < 0.75) return "Your ships steamed straight at the enemy, so only your front guns could fire. Press B instead: " + Press;
		if (Book.OfAll(Way::Steered) >= 0.5) return "You steered your ships by hand while the guns fired. Press B instead: " + Press;
		if (Book.OfAll(Way::Held) >= 0.5) return Of.bBattleship ? "Your ships held their place and let them come. Press B instead of H: " + Press : std::string();
		if (Book.OfBig(Way::Side) >= 0.5)
			return Book.AnySmall() && Book.OfSmall(Way::Side) < 0.3 ? "Your big ships turned side-on without your destroyers. Press B with no ship picked: your whole fleet turns, and every gun can fire." : std::string();
		if (Book.TurnedAfter() > 45.0) return "You pressed B late, with the guns long firing. Press it as the battle begins: your fleet closes in and turns side-on, so that every gun can fire.";
		return Book.TurnedAfter() < 0.0 ? "Press B as the battle begins: your fleet closes in and turns side-on, so that every gun can fire." : std::string();
	}
}
