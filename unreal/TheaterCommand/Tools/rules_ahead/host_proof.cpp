// tc.Speed.RulesAhead, the host's half (Rules/RulesHost.cpp: TellAhead, AskAgain, AllTaken), for Tools/rules_ahead/run.sh.
// The game's own file is built on the stand-ins of Tools/rules_ahead/shim and talks down real pipes to a real helper,
// Tools/rules_ahead/jsc_stand_in.cjs, which runs the game's own doorway and writes down every line it is told.
//   host_proof <a folder to work in>
// It prints "as it should  <name>" or "FAULT  <name>: <what>" for each thing asked, and ends 0 where there was no fault.
#include "CoreMinimal.h"
#include "Campaign/TheaterSpeed.h"
#include "Rules/RulesHost.h"
#include <csignal>
#include <fstream>
#include <functional>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>

namespace
{
	int Faults = 0, Asked = 0;
	std::string Work;

	void Say(const char* Name, bool bGood, const std::string& What = std::string())
	{
		++Asked;
		if (bGood)
		{
			std::printf("as it should  %s\n", Name);
		}
		else
		{
			++Faults;
			std::printf("FAULT  %s: %s\n", Name, What.c_str());
		}
	}

	std::string Slurp(const std::string& Path)
	{
		std::ifstream File(Path, std::ios::binary);
		std::stringstream All;
		All << File.rdbuf();
		return All.str();
	}

	void Spill(const std::string& Path, const std::string& Text)
	{
		std::ofstream(Path, std::ios::binary) << Text;
	}

	/** What the helper with that process id was told, line for line (its own record, written as it read). */
	std::string Heard(int32 Pid)
	{
		return Slurp(Work + "/heard/" + std::to_string(Pid) + ".heard");
	}

	bool Runs(int32 Pid)
	{
		return ::kill(Pid, 0) == 0;
	}

	/** One thing told to the rules: 'E' a text, 'L' a file, 'C' a function with its arguments after a tab. */
	struct FThing
	{
		char Kind;
		std::string Text;
	};

	/** Tells one thing; what came back ("=<answer>" or "!<error>"). */
	std::string Tell(FRulesHost& Host, const FThing& Thing)
	{
		FString Answer, Error;
		bool bGood = false;
		if (Thing.Kind == 'E')
		{
			bGood = Host.Evaluate(FString(Thing.Text), TEXT("a text"), Error);
		}
		else if (Thing.Kind == 'L')
		{
			bGood = Host.LoadScript(FString(Thing.Text), Error);
		}
		else
		{
			const size_t Tab = Thing.Text.find('\t');
			bGood = Host.Call(FString(Thing.Text.substr(0, Tab)), FString(Tab == std::string::npos ? std::string() : Thing.Text.substr(Tab + 1)), Answer, Error);
		}
		return bGood ? "=" + Answer.S : "!" + Error.S;
	}

	std::vector<std::string> TellAll(FRulesHost& Host, const std::vector<FThing>& Things)
	{
		std::vector<std::string> Out;
		for (const FThing& Thing : Things)
		{
			Out.push_back(Tell(Host, Thing));
		}
		return Out;
	}

	std::string Joined(const std::vector<std::string>& Lines)
	{
		std::string Out;
		for (const std::string& Line : Lines)
		{
			Out += Line.substr(0, 160) + " | ";
		}
		return Out;
	}

	/** A host begun now and told Things: its answers, and what its helper heard (read once the host has gone). */
	struct FRun
	{
		std::vector<std::string> Answers;
		std::string Heard;
		int32 Pid = 0;
	};

	FRun Fresh(const std::vector<FThing>& Things)
	{
		FRun Run;
		{
			FRulesHost Host;
			Run.Pid = GHelpersRunning.empty() ? 0 : GHelpersRunning.back();
			Run.Answers = TellAll(Host, Things);
		}
		Run.Heard = Heard(Run.Pid);
		return Run;
	}

	/**
	 * A host told Then ahead, and Now once the answers are wanted. Says what the telling ahead came back with, how long
	 * it took, how many things went, and whether all were taken in the end.
	 */
	struct FAheadRun : FRun
	{
		std::vector<std::string> Said;
		std::string Fault;
		double TellSeconds = 0.0;
		int32 Told = 0;
		bool bCould = false, bAllTaken = false;
	};

	FAheadRun Ahead(const std::vector<FThing>& Then, const std::vector<FThing>& Now, const std::function<void(int32)>& Between = nullptr, const std::function<void(int32)>& Late = nullptr)
	{
		FAheadRun Run;
		{
			FRulesHost Host;
			Run.Pid = GHelpersRunning.empty() ? 0 : GHelpersRunning.back();
			Run.bCould = Host.TellAhead();
			const double Began = FPlatformTime::Seconds();
			Run.Said = TellAll(Host, Then);
			Run.TellSeconds = FPlatformTime::Seconds() - Began;
			Run.Told = Host.ToldAheadCount();
			if (Between)
			{
				Between(Run.Pid);
			}
			Host.AskAgain();
			if (Late)
			{
				Late(Run.Pid);
			}
			Run.Answers = TellAll(Host, Now);
			Run.bAllTaken = Host.AllTaken();
			Run.Fault = Host.AheadFault().S;
		}
		Run.Heard = Heard(Run.Pid);
		return Run;
	}
}

int main(int Count, char** Words)
{
	if (Count < 2)
	{
		std::fprintf(stderr, "host_proof <a folder to work in>\n");
		return 2;
	}
	std::signal(SIGPIPE, SIG_IGN); // (the game sets its pipe so that a helper that has gone is an error and no signal; Linux has no such setting)
	Work = Words[1];
	GProjectDir = Work + "/game";
	GCommandLine = "-game";
	::setenv("RULES_PROOF_HEARD", (Work + "/heard").c_str(), 1);

	// A small book of rules: it keeps what it is told, so that an answer shows everything that reached it, in its order.
	const std::string Book = Work + "/book.js", Broken = Work + "/broken.js";
	Spill(Book,
		"var TC = { sum: 0,\n"
		"  said: function () { return { far: typeof TC_FAR === 'undefined' ? null : TC_FAR, small: typeof tc_far === 'undefined' ? null : tc_far, door: typeof TC_DOOR === 'undefined' ? null : TC_DOOR, sum: TC.sum }; },\n"
		"  add: function (n) { TC.sum += n; console.log('added', n); return TC.sum; },\n"
		"  wide: function (text) { return text.length; } };\n"
		"console.log('hello from the book');\n");
	Spill(Broken, "var TC = {};\nthrow new Error('the book is torn');\n");
	const FThing Far{ 'E', "globalThis.TC_FAR = 1;" }, Door{ 'E', "globalThis.TC_DOOR = 1;" }, Read{ 'L', Book }, Said{ 'C', "said" }, Add{ 'C', "add\t[5]" };
	const std::vector<FThing> Start{ Far, Door, Read, Said, Add };
	::setenv("RULES_PROOF_SLOW_LOAD", "400", 1); // (the book takes 0.4 s to read here, as a big one does)

	// ---- 1. Begun now and waited for, as the game always did: what the rest is set against
	const FRun Plain = Fresh(Start);
	Say("plain-start-answers", Plain.Answers == std::vector<std::string>{ "=", "=", "=", "={\"far\":1,\"small\":null,\"door\":1,\"sum\":0}", "=5" }, Joined(Plain.Answers));
	Say("plain-start-heard", Plain.Heard.find("E\"globalThis.TC_FAR = 1;\"\nE\"globalThis.TC_DOOR = 1;\"\nL\"") != std::string::npos && Plain.Heard.find("Csaid\t\nCadd\t[5]\n(the line to it ended)\n") != std::string::npos, Plain.Heard);

	// ---- 2. Told ahead, then the same again: nothing waited for then, the same answers now, the same heard
	{
		const FAheadRun Run = Ahead(Start, Start);
		Say("ahead-could", Run.bCould && Run.Told == 5, "told " + std::to_string(Run.Told));
		Say("ahead-says-null-at-once", Run.Said == std::vector<std::string>{ "=", "=", "=", "=null", "=null" }, Joined(Run.Said));
		Say("ahead-waits-for-nothing", Run.TellSeconds < 0.1, std::to_string(Run.TellSeconds) + " s for a book of 0.4 s");
		Say("ahead-same-answers", Run.Answers == Plain.Answers, Joined(Run.Answers));
		Say("ahead-all-taken", Run.bAllTaken && Run.Fault.empty(), Run.Fault);
		Say("ahead-same-heard", Run.Heard == Plain.Heard, Run.Heard);
	}

	// ---- 3. Told ahead and gone on with: once all is taken the host is as any other
	{
		const std::vector<FThing> Then{ Far, Door, Read }, Now{ Far, Door, Read, Said, Add };
		const FAheadRun Run = Ahead(Then, Now);
		Say("more-now-than-then-answers", Run.Answers == Plain.Answers && Run.bAllTaken, Joined(Run.Answers));
		Say("more-now-than-then-heard", Run.Heard == Plain.Heard, Run.Heard);
	}

	// ---- 4. Anything told otherwise: that thing fails, and everything after it
	{
		const FThing Small{ 'E', "globalThis.tc_far = 1;" }; // (TC_FAR in small letters: another variable to the rules, the same text to FString's ==)
		const FAheadRun Run = Ahead({ Far, Door, Read }, { Small, Door, Read, Said });
		Say("capitals-count", Run.Answers.size() == 4 && Run.Answers[0].rfind("!a text: told otherwise than ahead: line 1 of the 3", 0) == 0 && !Run.bAllTaken, Joined(Run.Answers));
		Say("after-otherwise-nothing", Run.Answers.size() == 4 && Run.Answers[1].rfind("!a text: the rules begun ahead are of no use any more (a text: told otherwise than ahead: line 1", 0) == 0 && Run.Answers[2][0] == '!' && Run.Answers[3][0] == '!', Joined(Run.Answers));
		Say("otherwise-says-why", Run.Fault == "a text: told otherwise than ahead: line 1 of the 3 told then was not this one", Run.Fault);
		Say("otherwise-never-reached-the-helper", Run.Heard.find("tc_far") == std::string::npos && Run.Heard.find("Csaid") == std::string::npos, Run.Heard);
	}
	{
		const FAheadRun Run = Ahead({ Far, Door, Read }, { Far, Read, Said }); // (one thing less now, in the middle)
		Say("one-left-out", Run.Answers.size() == 3 && Run.Answers[0] == "=" && Run.Answers[1].find("told otherwise than ahead: line 2 of the 3") != std::string::npos && Run.Answers[2][0] == '!' && !Run.bAllTaken, Joined(Run.Answers));
	}
	{
		const FAheadRun Run = Ahead({ Far, Door, Read }, { Door, Far, Read }); // (the same things in another order)
		Say("another-order", Run.Answers[0].find("told otherwise than ahead: line 1 of the 3") != std::string::npos && !Run.bAllTaken, Joined(Run.Answers));
	}
	{
		const FAheadRun Run = Ahead({ Far, Door, Read, Said }, { Far, Door, Read }); // (less now, at the end: all good, and not all taken)
		Say("less-now-than-then", Run.Answers == std::vector<std::string>{ "=", "=", "=" } && !Run.bAllTaken && Run.Fault == "only 3 of the 4 lines told then were told again", Joined(Run.Answers) + Run.Fault);
	}
	{
		const FAheadRun Run = Ahead({ Far, Read }, { Far, Said }); // (a question before the book was taken)
		Say("question-out-of-turn", Run.Answers[1].find("said: told otherwise than ahead: line 2 of the 2") != std::string::npos && !Run.bAllTaken && Run.Fault.rfind("said: told otherwise", 0) == 0, Joined(Run.Answers));
	}

	// ---- 5. A failure among what was told ahead shows when its answer is taken, in the helper's own words
	{
		const FThing Torn{ 'E', "nonsense(" };
		const FRun Before = Fresh({ Far, Torn });
		const FAheadRun Run = Ahead({ Far, Torn, Read }, { Far, Torn, Read });
		Say("failure-said-fine-ahead", Run.Said == std::vector<std::string>{ "=", "=", "=" }, Joined(Run.Said));
		Say("failure-shows-when-taken", Run.Answers.size() == 3 && Run.Answers[0] == "=" && Run.Answers[1] == Before.Answers[1] && Run.Answers[1].rfind("!a text: SyntaxError", 0) == 0, Joined(Run.Answers));
		Say("failure-ends-the-host", Run.Answers[2].find("of no use") != std::string::npos && !Run.bAllTaken, Joined(Run.Answers));
	}
	{
		const FThing ReadTorn{ 'L', Broken };
		const FRun Before = Fresh({ Far, ReadTorn });
		const FAheadRun Run = Ahead({ Far, ReadTorn, Said }, { Far, ReadTorn, Said });
		Say("torn-book-same-words", Run.Answers[1] == Before.Answers[1] && Run.Answers[1].rfind("!broken.js: Error: the book is torn", 0) == 0 && !Run.bAllTaken && "!" + Run.Fault == Run.Answers[1], Joined(Run.Answers) + " against " + Joined(Before.Answers));
	}

	// ---- 6. A line too long to go without waiting ends the telling: it and all after it are asked when wanted
	{
		const FThing Wide{ 'C', "wide\t[\"" + std::string(9000, 'x') + "\"]" };
		const std::vector<FThing> All{ Far, Read, Wide, Door, Said };
		const FRun Before = Fresh(All);
		const FAheadRun Run = Ahead(All, All);
		Say("long-line-ends-the-telling", Run.Told == 2 && Run.Said == std::vector<std::string>{ "=", "=", "=null", "=", "=null" }, "told " + std::to_string(Run.Told) + ": " + Joined(Run.Said));
		Say("long-line-asked-when-wanted", Run.Answers == Before.Answers && Run.Answers[2] == "=9000" && Run.bAllTaken, Joined(Run.Answers));
		Say("long-line-same-heard", Run.Heard == Before.Heard, std::to_string(Run.Heard.size()) + " bytes heard against " + std::to_string(Before.Heard.size()));
	}
	{
		// Under the limit everything goes, to the last byte of it, and still nothing is waited for (the helper is at its book and reads none of it).
		std::vector<FThing> Many{ Far, Read };
		for (int I = 0; I < 38; ++I)
		{
			Many.push_back(FThing{ 'C', "wide\t[\"" + std::string(180, static_cast<char>('a' + I % 26)) + "\"]" });
		}
		const FRun Before = Fresh(Many);
		const FAheadRun Run = Ahead(Many, Many);
		Say("near-the-limit-all-goes", Run.Told == 40 && Run.TellSeconds < 0.1, "told " + std::to_string(Run.Told) + " in " + std::to_string(Run.TellSeconds) + " s");
		Say("near-the-limit-same", Run.Answers == Before.Answers && Run.Heard == Before.Heard && Run.bAllTaken, Joined(Run.Answers));
	}

	// ---- 7. A helper that has gone meanwhile is never taken, whatever it left in the pipe: a failure said at once, never a wait
	{
		const double Began = FPlatformTime::Seconds();
		const FAheadRun Run = Ahead({ Far, Read }, { Far, Read, Said }, [](int32 Pid) { ::kill(Pid, SIGKILL); ::usleep(100000); });
		Say("helper-gone-is-a-failure", Run.Answers[0].find("of no use any more (the helper begun ahead has ended since)") != std::string::npos && Run.Answers[1][0] == '!' && Run.Answers[2][0] == '!' && !Run.bAllTaken
			&& Run.Fault == "the helper begun ahead has ended since", Joined(Run.Answers));
		Say("helper-gone-no-wait", FPlatformTime::Seconds() - Began < 1.0, std::to_string(FPlatformTime::Seconds() - Began) + " s");
	}
	{
		// (its answers all in the pipe, and gone: taken whole it would fail the first thing asked after)
		::setenv("RULES_PROOF_SLOW_LOAD", "0", 1);
		const FAheadRun Run = Ahead({ Far, Read, Said }, { Far, Read, Said }, [](int32 Pid) { ::usleep(300000); ::kill(Pid, SIGKILL); ::usleep(100000); });
		::setenv("RULES_PROOF_SLOW_LOAD", "400", 1);
		Say("helper-gone-after-answering", Run.Answers[0][0] == '!' && !Run.bAllTaken && Run.Fault == "the helper begun ahead has ended since", Joined(Run.Answers));
	}
	{
		// (ended while its answers are being taken: the one it was at fails in the pipe's own words)
		// (whichever answer it was at when it went: that one fails in the pipe's own words, and none after it is taken)
		const FAheadRun Run = Ahead({ Far, Read }, { Far, Read, Said }, nullptr, [](int32 Pid) { ::usleep(150000); ::kill(Pid, SIGKILL); });
		size_t First = 0;
		while (First < Run.Answers.size() && Run.Answers[First][0] != '!')
		{
			++First;
		}
		bool bRestFail = First < 2;
		for (size_t At = First; At < Run.Answers.size(); ++At)
		{
			bRestFail = bRestFail && Run.Answers[At][0] == '!';
		}
		Say("helper-gone-while-taken", bRestFail && Run.Answers[First].find("The rules' helper has stopped") != std::string::npos && !Run.bAllTaken
			&& "!" + Run.Fault == Run.Answers[First], Joined(Run.Answers) + " | " + Run.Fault);
	}

	// ---- 8. Told ahead and never wanted: the helper ends with the host, whatever it was at
	{
		int32 Pid = 0;
		{
			FRulesHost Host;
			Pid = GHelpersRunning.back();
			Host.TellAhead();
			TellAll(Host, Start);
		}
		Say("never-wanted-helper-ends", !Runs(Pid) && GHelpersRunning.empty(), "process " + std::to_string(Pid) + (Runs(Pid) ? " still runs" : " has gone") + ", " + std::to_string(GHelpersRunning.size()) + " still noted");
	}

	// ---- 9. Where it cannot be: asked twice, or no helper at all
	{
		FRulesHost Host;
		const bool bOnce = Host.TellAhead(), bTwice = Host.TellAhead();
		Say("asked-twice", bOnce && !bTwice);
	}
	{
		::unsetenv("RULES_PROOF_JSC");
		FRulesHost Host;
		Say("no-helper-nothing-ahead", !Host.TellAhead() && Host.AllTaken() && Host.ToldAheadCount() == 0);
	}

	// ---- 10. What the book says while it is read ahead reaches the log when its answer is taken (seen in the proof's own log by run.sh)
	std::printf("%d things asked of the host, %d faults\n", Asked, Faults);
	return Faults == 0 ? 0 : 1;
}
