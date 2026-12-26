#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include <atomic>

/**
 * Runs the game's rules.
 *
 * The rules of the campaign were worked out and tested in the browser
 * prototype, in TypeScript. They are not rewritten for Unreal: the very same
 * code is bundled into one JavaScript file and run here, inside the game, by a
 * JavaScript engine. So there is one set of rules, one set of tests, and the
 * 3D game cannot drift away from them.
 *
 * Everything crosses this boundary as JSON text: the game asks a question or
 * gives an order by name, with its arguments as JSON, and gets JSON back. That
 * keeps the two sides independent, and it means the engine underneath can be
 * swapped (the Mac's own JavaScriptCore today; a portable one for Windows
 * later) without anything else changing.
 */
class FRulesHost
{
public:
	FRulesHost();
	~FRulesHost();

	FRulesHost(const FRulesHost&) = delete;
	FRulesHost& operator=(const FRulesHost&) = delete;

	/** True when this build has a JavaScript engine to run the rules on. */
	bool IsAvailable() const;

	/**
	 * (Loading, 25 December 2026: tc.Speed.RulesAhead.) The rules told before they are wanted, while the game does
	 * something else. From TellAhead on nothing told to the helper is waited for: LoadScript, Evaluate and Call send
	 * their line, say that it went well and answer "null", and the helper works through the lines by itself. A line
	 * that could not be sent without waiting ends the telling: it and all after it are not sent at all. False, and
	 * nothing changed, where the rules run inside the game.
	 *
	 * AskAgain is the other half, once the answers are wanted. From then on each thing told that is, letter for
	 * letter, the next one told ahead takes the answer the helper gave it then (waiting where it is not there yet).
	 * When all have been taken the host is as any other. Anything else told meanwhile, or one of those answers being
	 * a failure, fails, and so does everything after it: that host is to be thrown away and the rules begun again
	 * from nothing. So is one whose helper has ended meanwhile. AllTaken says that everything told ahead has been
	 * taken since, and so that the helper has been told what one begun now would have been told, in the same order,
	 * no less and no more.
	 */
	bool TellAhead();
	void AskAgain();
	bool AllTaken() const;
	/** For the log: how many lines were told ahead; the seconds their answers were waited for since AskAgain; and, where not all were taken, why (empty where they were). */
	int32 ToldAheadCount() const;
	double WaitedForAhead() const;
	FString AheadFault() const;

	/**
	 * (Loading, 25 December 2026: tc.Speed.ContinueAhead.) How many things this host has been told since it began:
	 * LoadScript, Evaluate and Call, each counted as its turn comes, whatever becomes of it. Whoever keeps an answer for
	 * later knows by it whether anything has been told since (FCampaignSession::BeginSaveAhead). It waits for nobody:
	 * something being told at this moment is counted already.
	 */
	int64 Told() const { return ToldCount.load(std::memory_order_acquire); }
	/**
	 * (tc.Speed.ContinueAhead.) Whether the helper process the rules run in has ended since it was begun, by itself or
	 * by someone else's hand: an answer kept from before then is of rules that are there no more. Asked without
	 * waiting. Always false where the rules run inside the game.
	 */
	bool HelperGone() const;

	/** Runs a script file. The rules bundle defines a global object called TC whose functions are the game's rules. */
	bool LoadScript(const FString& Path, FString& OutError);

	/** Runs a piece of script text. Used to hand data to the rules before they start. */
	bool Evaluate(const FString& Source, const FString& SourceName, FString& OutError);

	/**
	 * Calls TC.<Function>(...Arguments) and returns what it returned, as JSON text.
	 * ArgumentsJson is a JSON array, e.g. TEXT("[12, \"Warsaw\"]"), or empty for no arguments.
	 */
	bool Call(const FString& Function, const FString& ArgumentsJson, FString& OutResultJson, FString& OutError);

	/**
	 * (Release 2, tc.UI.WorldMoves.) How many of the other countries have had their month, of how many, while the rules
	 * play it (TC.endMonth, on the rules' thread), and about how much of the wait that is, 0 to 1 (a great power's month
	 * takes longer than a small country's). The rules tell it between two countries, through __moved, a function the host
	 * keeps for them. Read from any thread, waiting for nobody. False while none has been told since ForgetMonthProgress:
	 * rules that tell nothing, or that were not asked to.
	 */
	static bool GetMonthProgress(int32& OutMoved, int32& OutOf, float& OutShare);
	static void ForgetMonthProgress();

private:
	struct FImpl;
	TUniquePtr<FImpl> Impl;
	/**
	 * (Speed, b414 mark 1.) The campaign may give an order to the rules on a thread of its own (FCampaignSession::
	 * MoveAside): one question or order at a time, from whichever thread asks.
	 */
	FCriticalSection Gate;
	/** (tc.Speed.ContinueAhead) What Told gives: counted under the gate, read without it. */
	std::atomic<int64> ToldCount{ 0 };
};
