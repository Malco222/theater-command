#pragma once

#include "CoreMinimal.h"
#include "Containers/Queue.h"
#include "HAL/CriticalSection.h"
#include "HAL/Runnable.h"

#include <atomic>
#include <string>

class FEvent;
class FRulesHost;
class FRunnableThread;

/**
 * The live ground battle's rules, on a thread of their own (release 2; Brian, 22 November 2026: "i want the ground
 * battles to be playable. im the general who controls their deployment and who to attack and move on a map with
 * tactics"; "i also want the game play to be smooth, fun, and realistic").
 *
 * The land rules (Content/Rules/land-rules.js, bundled by Tools/build_land_rules.sh from src/battle/land/live.ts and
 * Rules/land-bridge.ts) run in a rules engine of their own, apart from the campaign's (whose rules, release 1's, are
 * not touched and never wait on a battle). This thread loads them and opens the battle, then keeps it fought a little
 * ahead of what the screen shows, and hands each piece fought (a delta: JSON in the recording's own shapes) to the
 * game thread, which grows its recording from it (LandFeed::AppendDelta) and its cores with it. The player's orders go
 * the other way, in the order given, between the rules' steps.
 *
 * Like a newspaper's presses running a page ahead of the reader: the screen reads what has been printed, never the
 * page still on the press. If the rules ever fall behind, the battle's clock holds at what has been fought until they
 * catch up (ALandBattle's cap), so nothing is shown that the rules have not decided.
 */
class FLandLive : public FRunnable
{
public:
	/** The rules' answer to one of the player's orders, placings or the battle's begin, in the order asked. */
	struct FAnswer
	{
		/** "order", "place", "drawup" or "begin", and what was asked (the order's JSON, the block's id, the formation's word). */
		FString Kind, Asked;
		bool bOk = false;
		/** Why not, in the rules' plain words, where they said (a placing refused); for an order taken, the rules' word
		 * on it where they gave one (a block held in close combat, AI-8). */
		FString Why;
		/** A word the rules add to a yes (a draw-up that left some units where they are dug in, or stood them a way off). */
		FString Note;
	};

	/**
	 * A battle rule the player may switch off (Brian, 22 November 17:33Z: "make it where we can toggle it off if someone
	 * doesnt want it"): the rules' switch (Key, as TC.landStart's options name it), its words for the switch on the
	 * practice card, and the command line's own way to turn it off for one run (-TheaterLandNo...). Each is on unless the
	 * player switched it off, kept between games in his settings (GameUserSettings.ini, [TheaterCommand.LandRules]), and
	 * read when a battle opens.
	 */
	struct FRule
	{
		const TCHAR* Key;
		const TCHAR* Label;
		const TCHAR* Tip;
		const TCHAR* OffFlag;
		/** On until he switches it off (most), or off until he switches it on, with OnFlag for one run on the command line. */
		bool bOnAtFirst;
		const TCHAR* OnFlag;
	};
	/** Whether the rule named Key is on for the next battle: as he left it on the Battle rules card, or for one run on the command line. */
	static bool RuleNow(const TCHAR* Key);
	static int32 RuleCount();
	/** Whether the row is drawn on the Battle rules card on this build. A row wired with nothing behind it, or an early
	 * copy of its piece, is not drawn and reaches the land rules as off, until its piece lands (the design director,
	 * 27 November 2026, 04:52Z and 05:04Z: an Options switch ships only with its piece's code). */
	static bool RuleDrawn(int32 Index);
	static const FRule& RuleAt(int32 Index);
	/** Whether the player has it on (his settings; on when never set). The command line's off is not counted here. */
	static bool RuleOn(int32 Index);
	static void SetRule(int32 Index, bool bOn);
	/** A click on the rule's switch on the Battle rules card: it turns over, is saved, and the log says what it now reads.
	 * "-TheaterRulesFlip=phones,bearers,patrol" clicks the named switches once when the card is first drawn, for the
	 * Mac's click-through, which cannot point at the opening screen. */
	static void FlipRule(int32 Index);
	static void FlipFromCommandLine();

	FLandLive();
	virtual ~FLandLive() override;
	FLandLive(const FLandLive&) = delete;
	FLandLive& operator=(const FLandLive&) = delete;

	/**
	 * Starts the thread, which loads the land rules and opens the set piece Key (its seed, or its first when 0) with the
	 * player on side Me ("att", "def", or "" for a film), his deployment first when bSetup. False if the thread could
	 * not start. HeaderReady() says when the battle is open.
	 */
	bool Start(const FString& Key, int32 Seed, const FString& Me, bool bSetup);
	/**
	 * A campaign battle (release 2, the production lead's (a)): opens the battle the campaign priced from its ticket, as
	 * Start does a set piece. LookJson is the campaign's TC.battleLook answer as it stands ({ "ticket": .., "live": { fog,
	 * seen, designYears, sky } }) or a bare FieldTicket; TC.landStartTicket reads either.
	 */
	bool StartTicket(const FString& LookJson, const FString& Me, bool bSetup);
	/** The recording's header (nothing fought yet, as UTF-8 text) once the battle is open: true once, handing it over. */
	bool TakeHeader(std::string& OutHeader);
	/** True (and why) if the rules could not be loaded or the battle not opened. */
	bool Failed(FString& OutWhy) const;

	/** Game thread, each frame: the battle time shown and how far ahead of it the rules are to be kept (battle
	 * seconds: the camera's lead, more at a higher speed). */
	void Want(double Shown, double Ahead);
	/** Game thread, each frame (tc.Speed.WideStride): the real milliseconds a battle second lasts at the speed asked, for
	 * the drawn men to be moved on every other step only while the rules are short of time (LandLivePace::Stride); 0: every
	 * step, as ever. bAlways: every other step whatever the rules take (to measure). */
	void Room(double RoomMs, bool bAlways)
	{
		RoomT.store(RoomMs);
		bWideAlways.store(bAlways);
	}
	/** The next delta fought (UTF-8 text, as LandFeed::AppendDelta reads it), in order: false when none waits. */
	bool TakeOne(std::string& OutDelta);
	/**
	 * The way past a quiet stretch with nobody drawn (release 2, row `quickpass`; LandMoments::Skip's quick way). A scout, a
	 * copy of the battle with no men in it, is sent on ahead (TC.landScout) while the battle itself stands; he is called home,
	 * or the rules are told to fight on to a battle time with the men left out (TC.landPass), and from there as ever.
	 */
	void ScoutOut();
	void ScoutHome();
	/** The battle time he set out from, everything fought before it handed over already (TakeOne); below 0 until he has. */
	double ScoutFrom() const;
	/** The next piece of his report, a delta of events and views alone: false when none waits. bOutHalt: he can see no further. */
	bool TakeScouted(std::string& OutDelta, bool& bOutHalt);
	void PassTo(double T);
	/** One of the player's orders: TC.landOrder's command, as JSON ({ "do": "move", "units": [..], ... }). */
	void Order(const FString& CommandJson);
	/** What an attack would cost, asked for the words by his pointer (release 2, row `odds`): TC.landOutlook's arguments,
	 * "[[ids],target]", as LandOdds::Desk writes them. The answer comes back as kind "outlook" with them, its note the
	 * rules' reading. It changes nothing in the battle. */
	void Outlook(const FString& ArgumentsJson);
	/**
	 * The player's chief of staff (release 2, row `opening`): while told to, he looks for an opening in the rules' thread's
	 * spare time, in pieces of some 25 ms with a rest after each, on copies of the fight (TC.landCounsel); the battle itself is
	 * as it would be without him. TakeOpening: his newest word, as LandOpening::Parse reads it, "" where he takes the last one
	 * back; false when there is no new one.
	 */
	void Think(bool bOn);
	bool TakeOpening(std::string& OutNote);
	/** A block placed in the setup step, facing Face (radians, 0 north, clockwise). */
	void Place(int32 Id, double X, double Y, double Face);
	/** Several blocks placed as one act in the setup step, all of them or none (release 2, drawing up): TC.landPlaceMany's
	 * list, "[[id,x,y,face],...]", as LandCommand::General::PlaceMany writes it. A refusal names the block. */
	void PlaceMany(const FString& ListJson);
	/** His blocks drawn up in a formation in the setup step (release 2): TC.landDrawUp's arguments, "[\"line\",[ids]]",
	 * as LandCommand::General::DrawUp writes them, and the formation's word for the log. */
	void DrawUp(const FString& ArgumentsJson, const FString& Kind);
	/** The setup step ends: the clock may run. */
	void Begin();
	/** The 3D field is laid: its hedge lines and gateways (TC.landHedges' JSON arrays; "[]" where none), handed to the
	 * rules before the clock runs (the historian's check, 22 November: a block on a hedge line hides as in woods). The
	 * clock waits for it, or 20 s after the header. With them the houses' and stone walls' boxes (LandField::SolidBox,
	 * as JSON: [{ x, y, yaw, long, deep, wall? }]), for the drawn men only: they stand and walk clear of them; and the
	 * bridges' decks (LandField::Deck, as JSON: [{ ax, ay, bx, by, half, blown? }]), for the drawn vehicles only: they
	 * cross the river on them and nowhere else. And its trees' trunks (four numbers each: x, y, the radius at the foot and at
	 * chest height; empty: none), for the drawn vehicles only: they go round those too thick to push over (the look "bigtrees").
	 * And the places in its trenches (four numbers each: x, y, what it is in, which trench; empty: none), for the men of a
	 * block dug in there: they stand at them and fire over the bank (the look "trenches"). */
	void Field(const FString& HedgesJson, const FString& GatesJson, const FString& SolidsJson = TEXT("[]"), const FString& DecksJson = TEXT("[]"), const FString& TrunksJson = FString(),
		const FString& DigsJson = FString());
	/** The rules' answers since the last call, in the order asked. */
	void Answers(TArray<FAnswer>& Out);

	/** Battle time the rules have reached (what the deltas taken so far go up to, or beyond). */
	double Fought() const { return FoughtT.load(); }
	bool IsOver() const { return bOver.load(); }
	/** The battle's result once it is over (TC.landResult's answer, { "over": the FieldResult }: what the campaign's
	 * TC.battleSettleLand takes), or false before. Set before the last delta is handed over. */
	bool Result(FString& OutJson) const;
	/** Milliseconds the rules took for their last piece, and the most so far (for the log). */
	double LastMs() const { return LastStepMs.load(); }
	double MostMs() const { return MostStepMs.load(); }
	/** Milliseconds the rules take over a battle second now, and how many steps at a time the drawn men are moved on (for the log). */
	double SecondMs() const { return SecondStepMs.load(); }
	int32 StrideNow() const { return StrideT.load(); }

	/** Stops the thread (after the call under way) and lets the battle and its engine go. */
	void Close();
	/** (SCREEN-4) True where the rules' thread has been inside one call to the rules longer than Secs real seconds: a
	 * step that does not come back. Close() would wait on it for good; the scene lets such a thread go instead. */
	bool Stuck(double Secs) const;

	// FRunnable
	virtual uint32 Run() override;
	virtual void Stop() override;

private:
	struct FRequest
	{
		FString Kind, Function, Arguments, Asked;
	};

	FRunnableThread* Thread = nullptr;
	FEvent* Wake = nullptr;
	FString Key, Me;
	int32 Seed = 0;
	bool bSetup = false;
	/** A campaign battle's look (StartTicket), or empty for a set piece. */
	FString Ticket;
	/** The player's battle rules for TC.landStart's options (",\"cutters\":true,..."), read on the game thread at Start. */
	FString Switches;

	/** (made UTF-8 here, on the rules' thread: some 70 KB a piece the game thread need not turn) */
	TQueue<std::string, EQueueMode::Spsc> Deltas;
	/** The scout's pieces, each with the scout it is from: those of one called home are not looked at. */
	struct FScouted
	{
		int32 Scout = 0;
		bool bHalt = false;
		std::string Delta;
	};
	TQueue<FScouted, EQueueMode::Spsc> Scouted;
	/** Scouts sent so far (the game thread's); the one that is out (0: none); the last that has set out, and from when. */
	int32 Scouts = 0;
	std::atomic<int32> ScoutOn { 0 }, ScoutSet { 0 };
	std::atomic<double> ScoutAt { -1.0 };
	/** The battle time the rules are to fight on to with nobody drawn, -1 none. */
	std::atomic<double> PassT { -1.0 };
	/** The chief of staff is to look for an opening; his words, each once. */
	std::atomic<bool> bThink { false };
	TQueue<std::string, EQueueMode::Spsc> Openings;
	TQueue<FRequest, EQueueMode::Spsc> Requests;
	TQueue<FAnswer, EQueueMode::Spsc> Replies;

	mutable FCriticalSection HeaderGate;
	std::string HeaderText;
	FString Why;
	/** The result, once the last delta is fought (under HeaderGate). */
	FString ResultJson;
	bool bHeaderReady = false, bHeaderTaken = false, bFailed = false;

	std::atomic<double> WantT { 0.0 }, AheadT { 2.5 }, FoughtT { 0.0 };
	std::atomic<double> LastStepMs { 0.0 }, MostStepMs { 0.0 };
	/** (tc.Speed.WideStride) What Room gave, and for the log what the rules take over a battle second and the stride. */
	std::atomic<double> RoomT { 0.0 }, SecondStepMs { 0.0 };
	std::atomic<bool> bWideAlways { false };
	std::atomic<int32> StrideT { 1 };
	std::atomic<bool> bStopping { false }, bOver { false };
	/** (SCREEN-4) FPlatformTime::Seconds() when the call to the rules under way began, 0 while none is. */
	std::atomic<double> CallFrom { 0.0 };
	/** The field's hedges are in the rules (or there were none to give): the clock may run. */
	std::atomic<bool> bFieldIn { false };

	/** The battle time a delta opens with ({"t":12.3,...), whether it is the last ({"t":..,"end":..), and whether the player who won is asked how to go on ({"t":..,"ask":true,..: `pursue`). bOutHalt: a scout's word that he can see no further ({"t":..,"halt":true,..). */
	static double TimeOf(const std::string& Delta, bool& bOutLast, bool& bOutAsk, bool* bOutHalt = nullptr);
	void Fail(const FString& InWhy);
};
