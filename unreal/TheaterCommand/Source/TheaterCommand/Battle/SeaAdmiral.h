#pragma once

#include "Battle/SeaAdmiralPaint.h"
#include "Battle/SeaFeed.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

/**
 * The admiral's desk (release 2, the row "seacommand"; Battle/SEA-LIVE.md): his hands on a live sea battle and what he
 * reads. It takes the rules' views, keeps which ships he has in hand, turns his clicks, drags and keys into the rules' own
 * orders (TC.battleOrder's commands, JSON), says how fast the battle runs, writes every word and lays out the whole screen
 * (SeaAdmiralPaint's list). It decides nothing of the battle: an order shows as given only once a view says so.
 *
 * Like the captain of the fleet beside his admiral: he hears a word and a pointed finger, makes the signal, and reports
 * what the ships did.
 *
 * Plain C++, no engine: Tools/sea_admiral plays whole battles through it and draws its screen as pictures.
 *
 * The frame's order, for the scene: Take (when a view came), See, then Paint (the screen does that), then TakeOrders,
 * TakeLook and TakeSounds; Pace() for the next frame's battle seconds. Places on the board are metres (x east, y north),
 * places on the screen its own units from the top left, headings degrees clockwise from north.
 */
namespace SeaAdmiral
{
	using Json = SeaFeed::Json;

	/** A piece's leading ship as drawn. */
	struct Stand
	{
		int Piece = -1;
		double X = 0.0, Y = 0.0;
		/** Degrees clockwise from north. */
		double Face = 0.0;
		/** Her drawn length, metres. */
		double Long = 0.0;
		/** She is drawn (afloat, or going down). A piece not shown has no tag. */
		bool bShown = false;
		/** The other side's aircraft are going in on her or hers: a raid is watched at the battle's own pace, not rushed by. */
		bool bRaided = false;
		/** Flames stand on her in the picture (her tag says ON FIRE); left out, her tag says only how badly she is hit. */
		bool bAfire = false;
		/** The colours in which the shells of the piece's ships that miss throw up the water (SeaDye), as far as those have
		 * fired; empty: white. */
		std::vector<std::string> Dyes;
	};

	/** The picture as drawn, for tags and pointing. Either may be left empty: then nothing is laid on the sea. The desk keeps
	 * both until the next See, and asks them as he points and clicks. */
	struct Lens
	{
		/** Where a board point Up metres over the water stands in the picture: shares 0 to 1 from the top left (outside them
		 * off the picture), Deep metres from the eye; false behind the eye. */
		std::function<bool(double X, double Y, double Up, double& U, double& V, double& Deep)> OnScreen;
		/** The board point under a point of the picture; false in the sky. */
		std::function<bool(double U, double V, double& X, double& Y)> SeaUnder;
	};

	/** Which eye the scene shows: his own over the fleet, the film, or riding with a ship. */
	enum class View : uint8_t { Fleet, Film, Ride };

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
		/** TC.seaStart's or TC.customSeaStart's answer: { field, head, view }. Everything of a battle before it is dropped. */
		void Begin(const Json& Opened);
		/** Every TC.battleTick's answer (and TC.battleView's). */
		void Take(const Json& View);
		/** TC.battleEnd's answer: the card stands until CONTINUE. */
		void Ended(const Json& End);
		/** The rules failed: the card says so, and CONTINUE still hands back. */
		void Failed();
		/** The battle is over by the last view (its "over"): the scene asks TC.battleEnd and gives the answer to Ended. */
		bool Over() const;
		/** From then on, the end's card up or not yet. */
		bool Closing() const;
		/** PURSUE or END THE BATTLE has stood unanswered this many real seconds (a battle left to play by itself answers it). */
		bool AsksChase(double For) const;

		// ---- Each frame ---------------------------------------------------------------------------------------------------
		/** The ships as drawn, the picture, and the screen's size and DPI scale (Wide or High 0 or less: as the screen last
		 * said, Room; the scene passes 0, for the screen says it as it paints). RealSeconds: real seconds since the last. */
		void See(double BattleT, double RealSeconds, const std::vector<Stand>& Ships, const Lens& Through, double Wide, double High, double Scale);
		/** The screen's own size, as it is about to be painted. */
		void Room(double Wide, double High, double Scale);
		/** How wide words are (the screen's own font measure, at the scale last said by Room). */
		void SetMeasure(Measure How);
		/** No measure was given yet, or the scale has changed since: the screen gives it (again) before Paint. */
		bool NeedsMeasure() const;
		/** The whole screen, laid out for the last See. The list is the desk's: good until the next Paint. */
		const Sheet& Paint();

		// ---- His hands (true: the desk took it; false: the camera's or nobody's) --------------------------------------------
		/** Keys by plain name: "A" to "Z", "0" to "9", "Space", "Minus", "Plus", "Tab", "Esc", "Enter", "Up", "Down", "Left",
		 * "Right". bChord: Control, Command or Option held. */
		bool Key(const std::string& Name, bool bDown, bool bShift, bool bChord, bool bRepeat);
		/** Buttons: 0 left, 1 right, 2 middle (the middle is always the camera's: false). */
		bool Down(int Button, double X, double Y, bool bShift, bool bChord);
		void Move(double X, double Y);
		bool Up(int Button, double X, double Y);
		/** A double click, in place of its second Down (Slate's own order: Down, Up, Double, Up). */
		bool Double(int Button, double X, double Y);
		bool Wheel(double X, double Y, double Notches);
		/** The pointer left the window, or the screen lost the mouse: drags are dropped, no hover stands. */
		void Leave();
		/** A button by its name, as a click on it; false where there is no such button or it cannot be pressed now.
		 * "begin", "pause", "speed:1|2|4", "slower", "faster", "nextmoment" (N: the quiet passed over; once a fleet has broken off, the rest of the battle), "pick:<piece>", "hold", "breakoff", "allbreak", "full",
		 * "broadside" and "evade" (both only where the rules have them: the field's `admiral`), "main", "strike", "engage", "lock", "film", "ride", "low", "back", "plot", "fold", "staff", "yes", "no", "clear",
		 * "next", "prev", "tip", "tray:more", "tray:less", "group:<kind>" (a large fleet's: 0 battleships, 1 carriers, 2 cruisers, 3 destroyers), "news:<n>", "look:<piece>", "continue". */
		bool Press(const std::string& Button);

		// ---- What the scene takes from him ------------------------------------------------------------------------------------
		/** The rules' commands since last asked, in order, each a JSON object for TC.battleOrder. */
		std::vector<std::string> TakeOrders();
		/** The answer to the oldest of them not yet answered: TC.battleOrder's ok. Call it once for each, in order. */
		void Answered(bool bOk);
		/** Battle seconds a real second now: 0 held; with the approach's and the chase's rush. */
		double Pace() const;
		/** The quiet minutes before the first shot are run by faster than he set (Pace() above x4): nothing is asked of him. */
		bool Hurries() const;
		/** And so is what follows once a fleet has broken off, until he takes the pace in hand (CHASE THEM does it for him): the
		 * way home of a beaten fleet, with the winner after it. Ships are still lost in it. */
		bool Chases() const;
		View Looking() const;
		/** The piece he rides with, -1 none. */
		int RideOn() const;
		/** The piece the camera follows, -1 none. */
		int Locked() const;
		/** The scene could not hold it (she was lost to sight, or his hands moved the view off her): the desk lets go too. */
		void LetGo();
		/** His camera is close beside a ship's deck, among her men (or no more): the quiet runs at his own pace meanwhile, for
		 * at eight times it her sea would race past them. */
		void Beside(bool bIs);
		/** Once: he asked to be taken to a place on the board. */
		bool TakeLook(double& X, double& Y);
		/** Once: the quiet water has been passed over (N), and his own view stands where it stood: the scene shows him his
		 * fleet anew, as at the opening. */
		bool TakeArrival();
		/** Once: I, the look from deck height (or back up, when the view is low already: the scene knows). Piece: whose deck,
		 * -1 wherever his view stands. */
		bool TakeLow(int& Piece);
		/** CONTINUE was pressed: the scene hands back. */
		bool Closed() const;
		/** CampaignSounds' names: "click", "stamp", "bell", "tick". */
		std::vector<std::string> TakeSounds();
		/** The opening card is up: he has not begun yet. */
		bool Waiting() const;

		// ---- The opening, filmed (the row "seaopening") ----------------------------------------------------------------------
		/** Said after Begin: this battle opens on the film. BEGIN gives the picture to it, the desk gone but for one line at the
		 * foot, and any key or click of his ends it: he has the command. So do the first gun, a ship made out in the dark,
		 * aircraft over a fleet, and OpeningMost. N passes the quiet over as ever, and there is no film. */
		void OpensOnFilm(bool bDoes);
		/** That film has the picture. */
		bool Opening() const;
		// ---- He sits back and watches (the row "stepback") --------------------------------------------------------------------
		/** Said after Begin: in his own view over the fleet too the desk fades once he has touched nothing for a while and the
		 * battle runs, the names over the ships and the pointer with it (ScreenRest.h), and is back at once with whatever he
		 * touches; a click then does nothing else. Torpedoes at his ships, the great words and the line N answers stay. */
		void StepsAside(bool bDoes);
		/** He has moved his camera with his own hands (its keys, the wheel and the trackpad are not the desk's). */
		void Touched();
		/** (A convoy's night, whose orders are given on a desk of their own, Battle/ConvoyDesk: this one keeps the camera's part
		 * alone.) He asked there to be taken to a place on the board: his own view over it, off the film and off any ship. */
		void Visit(double X, double Y);
		/** How far the desk is away because he only watches, 0 to 1. */
		double Away() const;
		// ---- The film of a convoy's night (SeaLiveEye::NightFilm) --------------------------------------------------------------
		/** Real seconds since he last touched anything: the pointer, a key, his camera. */
		double StillFor() const;
		/** The film takes the picture by itself, with no sound: from his own view alone, and while nothing of his is open or half
		 * done (a question, an order that waits for its target, a drag, the large plot). True: it has it. */
		bool Rolls();
		/** It has come to its end by itself (or found nothing to show): the scene shows him his fleet as at any opening
		 * (TakeArrival). */
		void OpeningDone();
		/** Once: he, or the battle, broke it off: he stands over his fleet at once, no camera on its way there. */
		bool TakeCommand();
		/** Real seconds after which it is over whatever it still shows. */
		static constexpr double OpeningMost = 34.0;

		// ---- First battles' tips -----------------------------------------------------------------------------------------------
		/** The tips he has learnt in earlier battles (names as TakeLearnt gives them); all of them: none is shown. */
		void Knows(const std::vector<std::string>& Tips);
		/** Those learnt since last asked, for the scene to keep. */
		std::vector<std::string> TakeLearnt();

		// ---- For the scene's looks and the tests ---------------------------------------------------------------------------------
		/** His ships in hand, in the order picked. */
		std::vector<int> InHand() const;
		/** The enemy he has marked or points at, -1 none. */
		int EnemyInMind() const;
		/** 0 the attacker, 1 the defender. */
		int Side() const;

		/** The desk's own insides (SeaAdmiral.cpp, SeaAdmiralPaint.cpp). */
		struct Inner;

	private:
		std::unique_ptr<Inner> In;
	};
}
