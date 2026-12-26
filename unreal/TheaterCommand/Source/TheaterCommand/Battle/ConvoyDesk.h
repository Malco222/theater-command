#pragma once

#include "Battle/AirFeed.h"
#include "Battle/SeaAdmiralPaint.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

/**
 * The order desk of a convoy's night (release 2; Brian, 26 December 2026: "Is there a submarine battles and views of
 * submarines underwater attacking as well as deaf charges? I feel like we have totally skipped the submarine aspect and
 * I want that added to the game", and of every side: "I want them to all play our smart and logically"): his hands on a
 * live night as the wolf pack or as the escorts, and what he reads of it. It takes the rules' answers
 * (Rules/convoy-bridge.ts: TC.convoyNightStart's or TC.convoyMeetingStart's, then every TC.battleTick's), keeps which
 * boats or escorts he has in hand, turns his clicks and keys into the rules' own orders (JSON for TC.convoyOrder), says
 * how fast the clock runs, and lays out the whole screen as the admiral's desk does (SeaAdmiralPaint's list), so the
 * same kind of screen draws it and a cloud tool draws the very same list as a picture (Tools/convoy_desk).
 *
 * It decides nothing of the night and has no words of its own for the plan or the orders: every button's label, its
 * tip and its command come from the rules (the opening's look.desk), and each piece's sentence, what cannot be pressed
 * now and why, from each view (view.convoy). An order shows as given only once a view says so.
 *
 * Like a signalman beside the escort commander: he is handed the code book, makes the hoist he is told to, and reads
 * back what the ships answer.
 *
 * What stands on the screen: the head (his side, the dark left, the score), the clock (pause, x1 x2 x4, the night's own
 * pace in words), his plan on the left, the orders of what he has in hand on the right, his boats or escorts as cards
 * along the foot, the last news, and the plot: the night from above, north up, the convoy in the middle, his own pieces
 * and what his side knows of the enemy, at a range that follows the fight. The plot needs no picture, so it and the cards
 * work under water too; a piece or a target can be picked on it as on the sea.
 *
 * An order that needs a target (the deck gun, a hunt) waits for a click on one; an order that may have one (an attack)
 * goes at once and takes a ship clicked within twelve seconds as its target. The right button on a ship, a boat or the
 * open sea gives what he has in hand the plain order for it.
 *
 * Its keys are Space (pause), 1 2 4 (the clock), Tab (the next piece), Enter (the card's button) and Escape (lets go);
 * every other key is the scene's (U dives the camera).
 *
 * Plain C++, no engine. The frame's order for the scene, as SeaAdmiral::Desk's: Take (when a view came), See, then
 * Paint (the screen does that), then TakeOrders (each to TC.convoyOrder, its ok to Answered), TakeSpeed (to
 * TC.battleSpeed), TakeLook and TakeSounds; when Over, TC.battleEnd once and its answer to Ended (none: Failed), and no
 * call of the clock after that. Places on the board are the scene's field (metres, x east, y north), places on the
 * screen its own units from the top left. Checked without the engine by Tools/convoy_desk/run.sh, which also draws it.
 */
namespace ConvoyDesk
{
	using Json = AirFeed::Json;

	/** The picture as drawn, for the names over the sea and for pointing. Either may be left empty: then nothing is laid
	 * on the sea, and he points with the cards alone. The desk keeps both until the next See. */
	struct Lens
	{
		/** Where a board point Up metres over the water stands in the picture: shares 0 to 1 from the top left (outside them
		 * off the picture), Deep metres from the eye; false behind the eye. */
		std::function<bool(double X, double Y, double Up, double& U, double& V, double& Deep)> OnScreen;
		/** The board point under a point of the picture; false in the sky. */
		std::function<bool(double U, double V, double& X, double& Y)> SeaUnder;
	};

	class Desk
	{
	public:
		Desk();
		~Desk();
		Desk(Desk&&) noexcept;
		Desk& operator=(Desk&&) noexcept;
		Desk(const Desk&) = delete;
		Desk& operator=(const Desk&) = delete;

		// ---- What the rules say -----------------------------------------------------------------------------------------
		/** TC.convoyNightStart's or TC.convoyMeetingStart's answer: { field, head, look, view }. Everything of a night
		 * before it is dropped. */
		void Begin(const Json& Opened);
		/** Every TC.battleTick's answer (and TC.battleView's). */
		void Take(const Json& View);
		/** TC.battleEnd's answer: the card stands until CONTINUE. */
		void Ended(const Json& End);
		/** The rules failed: the card says so, and CONTINUE still hands back. */
		void Failed();
		/** The night is over by the last view (its "over", set once the after card can be made) and its card is not up
		 * yet: the scene asks TC.battleEnd once and gives the answer to Ended (no answer: Failed). */
		bool Over() const;
		/** From the night's end on, its card up or not yet: the scene ticks the rules no more. */
		bool Closing() const;
		/** CONTINUE was pressed: the scene hands back. */
		bool Closed() const;
		/** The opening card is up: he has not begun yet. */
		bool Waiting() const;

		// ---- Each frame ---------------------------------------------------------------------------------------------------
		/** The picture, and the screen's size and DPI scale (Wide or High 0 or less: as the screen last said, Room).
		 * RealSeconds: real seconds since the last. */
		void See(double RealSeconds, const Lens& Through, double Wide, double High, double Scale);
		/** The screen's own size, as it is about to be painted. */
		void Room(double Wide, double High, double Scale);
		/** How wide words are (the screen's own font measure, at the scale last said by Room). */
		void SetMeasure(SeaAdmiral::Measure How);
		/** No measure was given yet, or the scale has changed since: the screen gives it (again) before Paint. */
		bool NeedsMeasure() const;
		/** The whole screen, laid out for the last See. The list is the desk's: good until the next Paint. */
		const SeaAdmiral::Sheet& Paint();

		// ---- His hands (true: the desk took it; false: the camera's or nobody's) --------------------------------------------
		/** Keys by plain name, as SeaAdmiral::Desk's: "Space" holds the clock or lets it run, "1", "2" and "4" set its
		 * speed, "Tab" takes his next boat or escort in hand, "Esc" drops what he is pointing for, then what he has in
		 * hand, "Enter" answers a card. */
		bool Key(const std::string& Name, bool bDown, bool bShift, bool bChord, bool bRepeat);
		/** Buttons: 0 left, 1 right, 2 middle (the middle is always the camera's: false). */
		bool Down(int Button, double X, double Y, bool bShift, bool bChord);
		void Move(double X, double Y);
		bool Up(int Button, double X, double Y);
		bool Wheel(double X, double Y, double Notches);
		/** The pointer left the window, or the screen lost the mouse: no hover stands. */
		void Leave();
		/** A button by its name, as a click on it; false where there is no such button or it cannot be pressed now.
		 * "begin", "pause", "speed:1|2|4", "plan:<row>:<choice>" (the rules' own keys: "plan:pack:together"), "go", "staff",
		 * "hand" (asks first: "yes", "no"), "pick:<piece>", "also:<piece>" (with those in hand), "none", "next",
		 * "order:<key>" (the rules' own: "order:dive"; one that needs a ship, a boat, a wreck or a spot waits for his
		 * click on it, or for "aim:<piece>"), "continue". */
		bool Press(const std::string& Button);

		// ---- What the scene takes from him ------------------------------------------------------------------------------------
		/** The rules' commands since last asked, in order, each a JSON object for TC.convoyOrder. */
		std::vector<std::string> TakeOrders();
		/** The answer to the oldest of them not yet answered: TC.convoyOrder's ok. Call it once for each, in order. */
		void Answered(bool bOk);
		/** The shared clock's speed as he has set it: 0 held (and under a card), else 1, 2 or 4. The night's own tempo
		 * multiplies it inside the rules. */
		double Speed() const;
		/** Once after it changed: the speed to give TC.battleSpeed. Never after Ended or Failed: the rules have closed the
		 * night by then, and take no call for it. */
		bool TakeSpeed(double& To);
		/** His boats or escorts in hand, in the order picked. */
		std::vector<int> InHand() const;
		/** Once: he asked to be taken to a place on the board (a card clicked twice, or Tab). */
		bool TakeLook(double& X, double& Y);
		/** CampaignSounds' names: "click", "stamp", "tick". */
		std::vector<std::string> TakeSounds();
		/** 0 the wolf pack, 1 the escorts. */
		int Side() const;

		/** The desk's own insides (ConvoyDesk.cpp). */
		struct Inner;

	private:
		std::unique_ptr<Inner> In;
	};
}
