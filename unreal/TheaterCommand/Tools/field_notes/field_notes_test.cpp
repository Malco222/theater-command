// Field notes' cloud test (Tools/field_notes/run.sh): a new general's first battle played through the desk, frame by
// frame at 30 frames a second, as ALandBattle fills its facts.

#include "Battle/FieldNotes.h"
#include "Battle/LandJson.h"
#include "Battle/StaffWhisper.h"

#include <cctype>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Failed = 0, Passed = 0;

	void Check(bool bOk, const std::string& What)
	{
		if (bOk)
		{
			++Passed;
		}
		else
		{
			++Failed;
			std::printf("FAIL: %s\n", What.c_str());
		}
	}

	/** The battle as the test plays it: the facts, the desk, the notebook as last saved, real time. */
	struct Play
	{
		FieldNotes::Desk Desk;
		FieldNotes::Facts F;
		FieldNotes::Book Saved;
		int Saves = 0;

		void Frames(double Seconds)
		{
			const int Count = static_cast<int>(Seconds * 30.0 + 0.5);
			for (int K = 0; K < Count; ++K)
			{
				F.Real += 1.0 / 30.0;
				if (F.SpeedNow > 0.0)
				{
					F.Battle += F.SpeedNow / 30.0 / 2.0;
				}
				if (Desk.Tick(F))
				{
					Saved = Desk.TheBook();
					++Saves;
				}
			}
		}

		std::string Up() const
		{
			const FieldNotes::Note* N = Desk.Current();
			return N ? N->Id : std::string("-");
		}
	};

	// ---- The keys a note names, against his screen's own bindings (the design director 28 November 2026 23:58Z: a
	// test that fails if a note names a key bound to another deed) ----

	std::vector<std::string> LinesOf(const std::string& Text)
	{
		std::vector<std::string> Out;
		size_t From = 0;
		while (From <= Text.size())
		{
			const size_t To = Text.find('\n', From);
			Out.push_back(Text.substr(From, To == std::string::npos ? std::string::npos : To - From));
			if (To == std::string::npos)
			{
				break;
			}
			From = To + 1;
		}
		return Out;
	}

	/** His keys: OnKeyDown's branch for the general's screen, from its head to the watcher's fallback (the film's keys);
	 * the after card's and the replay map's keys before it are not his screen's. */
	std::vector<std::string> GeneralKeys(const std::vector<std::string>& All)
	{
		size_t Head = All.size();
		for (size_t K = 0; K < All.size(); ++K)
		{
			if (All[K].rfind("FReply SLandBattleScreen::OnKeyDown(", 0) == 0)
			{
				Head = K;
				break;
			}
		}
		for (size_t K = Head; K < All.size(); ++K)
		{
			if (All[K] == "\tif (S->General.bOn && !S->bCard)")
			{
				Head = K;
				break;
			}
		}
		std::vector<std::string> Out;
		for (size_t K = Head; K < All.size(); ++K)
		{
			if (All[K] == "\tif (Key == EKeys::SpaceBar)")
			{
				return Out;
			}
			Out.push_back(All[K]);
		}
		return std::vector<std::string>();
	}

	bool WordChar(char C)
	{
		return std::isalnum(static_cast<unsigned char>(C)) != 0 || C == '_';
	}

	/** Where `Lead` + the key stands whole in the line (EKeys::E is not EKeys::Escape), npos where it does not. */
	size_t Whole(const std::string& Line, const std::string& Lead, size_t From = 0)
	{
		for (size_t At = Line.find(Lead, From); At != std::string::npos; At = Line.find(Lead, At + 1))
		{
			const size_t End = At + Lead.size();
			if (End >= Line.size() || !WordChar(Line[End]))
			{
				return At;
			}
		}
		return std::string::npos;
	}

	/** The lines that bind the key plainly (`Key == EKeys::K`; Alt's kept views aside, a modifier's own; the film's paces,
	 * SCREEN-5's FilmPace: the same three paces, only while FILM has the camera and no note is up; and the groups' own
	 * numbers and pace keys, GroupKey and PaceStep, which are there only with the row "groups" on). */
	std::vector<size_t> Bound(const std::vector<std::string>& G, const std::string& Key)
	{
		std::vector<size_t> Out;
		for (size_t K = 0; K < G.size(); ++K)
		{
			if (G[K].find("IsAltDown") == std::string::npos && G[K].find("FilmPace") == std::string::npos && G[K].find("GroupKey") == std::string::npos
				&& G[K].find("PaceStep") == std::string::npos && Whole(G[K], "Key == EKeys::" + Key) != std::string::npos)
			{
				Out.push_back(K);
			}
		}
		return Out;
	}

	/** What the key does on his screen, read as the table names it: view:N (the view's bit), pace:N, pause, do:word; with
	 * the ship list's row "groups" slower and faster (the pace's step, and the numbers no pace of their own any more), with
	 * "freeview" free:word (the hill view, the lock-on), with "nextmoment" moment (the key N). */
	bool DoesIt(const std::vector<std::string>& G, const std::string& Key, const std::string& Does, std::string& Why, const std::string& Row = "")
	{
		if (Does == "slower" || Does == "faster")
		{
			Why = "not the pace's step with the groups on";
			for (const std::string& Line : G)
			{
				const size_t At = Line.find("PaceStep = !FLandLive::RuleNow(TEXT(\"groups\")) ? 0 : ") == std::string::npos ? std::string::npos : Whole(Line, "Key == EKeys::" + Key);
				const size_t Step = At == std::string::npos ? At : Line.find(" ? ", At);
				if (Step != std::string::npos)
				{
					return Row == "groups" && Line.compare(Step, 5, Does == "slower" ? " ? -1" : " ? 1 ") == 0;
				}
			}
			return false;
		}
		if (Does.rfind("free:", 0) == 0)
		{
			Why = "not the free view's " + Does.substr(5);
			for (const std::string& Line : G)
			{
				if (Row == "freeview" && (Line.find("Key == EKeys::" + Key + " ? TEXT(\"" + Does.substr(5) + "\")") != std::string::npos))
				{
					return true;
				}
			}
			return false;
		}
		if (Does == "moment")
		{
			// (the key N of the row "nextmoment": there only while the scene has moments to show, and his GeneralDo's "moment")
			Why = "not the key to what is happening";
			for (size_t K = 0; K < G.size(); ++K)
			{
				if ((Row == "nextmoment" || Row == "quietpass") && G[K].find("if (Key == EKeys::" + Key + " && Scene->MomentsShown())") != std::string::npos)
				{
					for (size_t Under = K; Under < G.size() && Under < K + 6; ++Under)
					{
						if (G[Under].find("Scene->GeneralDo(TEXT(\"moment\"))") != std::string::npos)
						{
							return true;
						}
					}
				}
			}
			return false;
		}
		if (Row == "groups" && Does.rfind("pace:", 0) == 0)
		{
			Why = "with the groups on the numbers pick units, not the pace";
			return false;
		}
		const std::vector<size_t> On = Bound(G, Key);
		if (On.size() != 1)
		{
			Why = std::to_string(On.size()) + " plain bindings on his screen (one wanted)";
			return false;
		}
		const std::string& Line = G[On[0]];
		if (Does.rfind("view:", 0) == 0)
		{
			size_t After = Whole(Line, "Key == EKeys::" + Key) + std::string("Key == EKeys::").size() + Key.size();
			const std::string Or = " || Key == EKeys::";
			if (Line.compare(After, Or.size(), Or) == 0)
			{
				After += Or.size();
				while (After < Line.size() && WordChar(Line[After]))
				{
					++After;
				}
			}
			const std::string Want = " ? " + Does.substr(5) + "u";
			Why = "not the view's bit " + Does.substr(5);
			return Line.compare(After, Want.size(), Want) == 0;
		}
		if (Line.find("else if (Key == EKeys::" + Key) == std::string::npos && Does.rfind("bar:", 0) != 0)
		{
			Why = "bound in a shared line, not a key of its own";
			return false;
		}
		if (Does.rfind("pace:", 0) == 0)
		{
			Why = "not Pace(" + Does.substr(5) + ")";
			const std::string Want = "Pace(" + Does.substr(5);
			const size_t At = Line.find(Want);
			return At != std::string::npos && At + Want.size() < Line.size() && (Line[At + Want.size()] == '.' || Line[At + Want.size()] == ')');
		}
		if (Does == "pause")
		{
			Why = "no SetSpeed(0.0) under it";
			for (size_t K = On[0]; K < G.size() && K < On[0] + 15; ++K)
			{
				if (G[K].find("SetSpeed(0.0)") != std::string::npos)
				{
					return true;
				}
			}
			return false;
		}
		if (Does.rfind("bar:", 0) == 0)
		{
			// (the orders bar's keys: one shared line, each key's button named right after it)
			Why = "not the orders bar's " + Does.substr(4);
			return Line.find("Key == EKeys::" + Key + " ? TEXT(\"" + Does.substr(4) + "\")") != std::string::npos;
		}
		if (Does.rfind("do:", 0) == 0)
		{
			Why = "not his GeneralDo(\"" + Does.substr(3) + "\")";
			return Line.find("GeneralDo(") != std::string::npos && Line.find("TEXT(\"" + Does.substr(3) + "\")") != std::string::npos;
		}
		Why = "a deed this test does not know";
		return false;
	}

	std::string Bare(std::string Word)
	{
		while (!Word.empty() && !WordChar(Word.back()))
		{
			Word.pop_back();
		}
		while (!Word.empty() && !WordChar(Word.front()))
		{
			Word.erase(Word.begin());
		}
		return Word;
	}

	std::vector<std::string> WordsOf(const std::string& Text)
	{
		std::vector<std::string> Out;
		std::string Now;
		for (const char C : Text + " ")
		{
			if (C == ' ')
			{
				if (!Now.empty())
				{
					Out.push_back(Now);
				}
				Now.clear();
			}
			else
			{
				Now += C;
			}
		}
		return Out;
	}

	bool Caps(const std::string& Word)
	{
		if (Word.size() < 2)
		{
			return false;
		}
		for (const char C : Word)
		{
			if (!std::isupper(static_cast<unsigned char>(C)))
			{
				return false;
			}
		}
		return true;
	}

	/** The keys a player reads in the words: SPACE, TAB, a lone digit, a lone capital (A and I only where the next word is
	 * not a lowercase one: "A unit" is a word, "W, A, S" a key; or right after "Press"), minus and plus. As EKeys names
	 * them. */
	std::vector<std::string> KeysNamed(const std::string& Text)
	{
		static const char* const Digits[] = { "Zero", "One", "Two", "Three", "Four", "Five", "Six", "Seven", "Eight", "Nine" };
		const std::vector<std::string> Words = WordsOf(Text);
		std::vector<std::string> Out;
		for (size_t K = 0; K < Words.size(); ++K)
		{
			const std::string W = Bare(Words[K]);
			const std::string Next = K + 1 < Words.size() ? Bare(Words[K + 1]) : std::string();
			if (W == "SPACE") { Out.push_back("SpaceBar"); }
			else if (W == "TAB") { Out.push_back("Tab"); }
			else if (W == "ENTER") { Out.push_back("Enter"); }
			else if (W == "ESC") { Out.push_back("Escape"); }
			else if (W == "minus") { Out.push_back("Hyphen"); }
			else if (W == "plus") { Out.push_back("Equals"); }
			else if (W.size() == 1 && std::isdigit(static_cast<unsigned char>(W[0]))) { Out.push_back(Digits[W[0] - '0']); }
			else if (W.size() == 1 && std::isupper(static_cast<unsigned char>(W[0])))
			{
				const bool bPressed = K > 0 && (Words[K - 1] == "Press" || Words[K - 1] == "press");
				const bool bWord = !bPressed && (W == "A" || W == "I") && !Next.empty() && std::islower(static_cast<unsigned char>(Next[0]));
				if (!bWord)
				{
					Out.push_back(W);
				}
			}
		}
		return Out;
	}

	/** The screen's own words a player reads in the words: each run of capitals (keys aside), "HOW NEAR TO BREAKING OFF". */
	std::vector<std::string> NamesShown(const std::string& Text)
	{
		std::vector<std::string> Out;
		std::string Run;
		for (const std::string& Raw : WordsOf(Text + " ."))
		{
			const std::string W = Bare(Raw);
			const bool bKey = W == "SPACE" || W == "TAB" || W == "ENTER" || W == "ESC";
			if (Caps(W) && !bKey)
			{
				Run += (Run.empty() ? "" : " ") + W;
			}
			if (!Caps(W) || bKey || (!Raw.empty() && !WordChar(Raw.back())))
			{
				if (!Run.empty())
				{
					Out.push_back(Run);
				}
				Run.clear();
			}
		}
		return Out;
	}

	bool Has(const std::vector<std::string>& List, const std::string& Item)
	{
		for (const std::string& Each : List)
		{
			if (Each == Item)
			{
				return true;
			}
		}
		return false;
	}

	/** One note's keys and names against the screen: every key it names is in its table and does that deed, alone, on his
	 * screen; every table row is named; every screen word it names is drawn there. */
	void CheckKeys(const LandJson::Json& N, const std::vector<std::string>& G, const std::string& Screen, const std::string& Of = "")
	{
		const std::string Row = N["row"].Str("");
		const std::string Id = Of.empty() ? N["id"].Str("closing") : Of + " with " + Row;
		if (N["text"].Str("").empty())
		{
			Check(false, Id + ": no words to check");
			return;
		}
		const std::string Text = N["text"].Str("") + " " + N["deed"].Str("");
		const std::vector<std::string> Named = KeysNamed(Text);
		const LandJson::Json& Keys = N["keys"];
		std::vector<std::string> Table;
		for (size_t K = 0; K < Keys.Count(); ++K)
		{
			const std::string Key = Keys.At(K).At(0).Str(""), Does = Keys.At(K).At(1).Str("");
			Table.push_back(Key);
			std::string Why;
			const bool bDoes = DoesIt(G, Key, Does, Why, Row);
			Check(bDoes, Id + ": " + Key + " does " + Does + " on his screen (" + (bDoes ? std::string("yes") : Why) + ")");
			Check(Has(Named, Key), Id + ": its table's key " + Key + " is named in its words");
		}
		for (const std::string& Key : Named)
		{
			Check(Has(Table, Key), Id + ": the key " + Key + " it names is in its table (what does it do?)");
		}
		const LandJson::Json& Shows = N["shows"];
		std::vector<std::string> Listed;
		for (size_t K = 0; K < Shows.Count(); ++K)
		{
			const std::string Shown = Shows.At(K).Str("");
			Listed.push_back(Shown);
			Check(Screen.find("TEXT(\"" + Shown + "\")") != std::string::npos, Id + ": \"" + Shown + "\" is drawn on his screen");
		}
		for (const std::string& Name : NamesShown(Text))
		{
			Check(Has(Listed, Name), Id + ": \"" + Name + "\" it names is in its shows");
		}
		// (its words with each of the controls that change them on: checked as a note of their own)
		const LandJson::Json& With = N["with"];
		for (size_t K = 0; K < With.Count(); ++K)
		{
			CheckKeys(With.At(K), G, Screen, Id);
		}
	}

	FieldNotes::Words Shipped(const char* Path)
	{
		std::string Text, Why;
		FieldNotes::Words W;
		Check(LandJson::ReadFile(Path, Text), std::string("the words file reads: ") + Path);
		Check(FieldNotes::ReadWords(Text, W, Why), "the words parse (" + Why + ")");
		return W;
	}
}

int main(int Argc, char** Argv)
{
	const char* Path = Argc > 1 ? Argv[1] : "Content/Data/Battle/field-notes.json";
	const FieldNotes::Words W = Shipped(Path);

	// ---- Every key and screen word a note names, against LandBattleScreen.cpp as it stands ----
	{
		const char* ScreenPath = Argc > 2 ? Argv[2] : "Source/TheaterCommand/Battle/LandBattleScreen.cpp";
		std::string Screen, Words;
		Check(LandJson::ReadFile(ScreenPath, Screen), std::string("his screen's source reads: ") + ScreenPath);
		const std::vector<std::string> G = GeneralKeys(LinesOf(Screen));
		Check(G.size() > 50, "his keys found in OnKeyDown (" + std::to_string(G.size()) + " lines)");
		LandJson::Json Root;
		std::string Why;
		Check(LandJson::ReadFile(Path, Words) && LandJson::Parse(Words, Root, Why), "the words read for their keys");
		const LandJson::Json& Notes = Root["notes"];
		for (size_t K = 0; K < Notes.Count(); ++K)
		{
			CheckKeys(Notes.At(K), G, Screen);
		}
		CheckKeys(Root["closing"], G, Screen);
		// (the test itself: a key bound to another deed fails, a key not in the table fails, a word not drawn fails)
		std::string Wrong;
		Check(!DoesIt(G, "H", "do:fallback", Wrong), "the test catches H named for R's deed");
		Check(!DoesIt(G, "One", "pace:4", Wrong), "the test catches 1 named for 3's pace");
		Check(!DoesIt(G, "E", "view:16", Wrong), "the test catches E named for Q's turn");
		Check(!DoesIt(G, "One", "pace:1", Wrong, "groups"), "the test catches 1 named for a pace with the groups on");
		Check(!DoesIt(G, "Hyphen", "faster", Wrong, "groups") && !DoesIt(G, "Hyphen", "slower", Wrong), "the test catches minus named for faster, and with the groups off");
		Check(!DoesIt(G, "J", "free:hillview", Wrong, "freeview"), "the test catches J named for the hill view");
		Check(!DoesIt(G, "M", "moment", Wrong, "nextmoment") && !DoesIt(G, "N", "moment", Wrong), "the test catches M named for the skip, and N with its row off");
		Check(KeysNamed("A unit set down. W, A, S and D move. Press 2.") == std::vector<std::string>({ "W", "A", "S", "D", "Two" }), "the keys read out of words");
		Check(NamesShown("Press BEGIN THE BATTLE, or SPACE. FILM watches.") == std::vector<std::string>({ "BEGIN THE BATTLE", "FILM" }), "the screen's words read out of words");
		Check(!DoesIt(G, "X", "bar:general:smoke", Wrong), "the test catches X named for K's smoke");

		// ---- The chief of staff's whisper: its words, each line's keys against his screen, and its desk ----
		// ---- The practice battle with the staff notes (the front door's card): its line, its press, its row off ----
		{
			std::string Hud, Ship;
			const bool bHud = LandJson::ReadFile(Argc > 4 ? Argv[4] : "Source/TheaterCommand/Campaign/CampaignHUD.cpp", Hud);
			const bool bShip = LandJson::ReadFile(Argc > 5 ? Argv[5] : "Source/TheaterCommand/Release2Ship.cpp", Ship);
			Check(bHud && bShip, "the front door's code and the ship list read");
			const size_t Card = Hud.find("TSharedRef<SWidget> MakePractice()"), End = Hud.find("BattleRuleParts()", Card);
			const std::string Practice = Card != std::string::npos && End != std::string::npos && End > Card ? Hud.substr(Card, End - Card) : std::string();
			Check(!Practice.empty(), "the practice card read");
			const size_t Made = Practice.find("const TSharedRef<SWidget> Card = SNew(SButton)"), Guard = Practice.find("if (!FieldNotesStore::PracticeOn())\n\t\t\t{\n\t\t\t\treturn Card;"),
				Press = Practice.find("TEXT(\"STAFF NOTES FROM THE FIRST\")");
			Check(Guard != std::string::npos && Press != std::string::npos && Guard < Press, "STAFF NOTES FROM THE FIRST only with its row on");
			Check(Made != std::string::npos && Made < Guard && Practice.find("Body\n\t\t\t\t];", Made) < Guard,
				"the card's own button is shut before the line and the press, so they are never a button inside its button");
			// (the card's two states, by whether a staff note was ever given: before, the one line and no second press; after,
			// the line that they can start again and the press. The UI director's words, 28 November 02:16Z.)
			Check(Practice.find("FieldNotesStore::GivenOne() ? TEXT(\"Your staff notes can start again from the first, one short note at a time.\")\n\t\t\t\t\t\t\t\t: TEXT(\"Your staff notes come with it, one short note at a time.\")") != std::string::npos
				&& Practice.find("They come back on the campaign map too") == std::string::npos,
				"the practice line's two sayings: they come with it till one was given, they can start again once one was");
			const size_t Shown = Practice.rfind(".Visibility_Lambda([]() { return FieldNotesStore::GivenOne() ? EVisibility::Visible : EVisibility::Collapsed; })", Press);
			Check(Shown != std::string::npos && Shown > Guard && Practice.find("SNew(SButton)", Shown) > Press, "STAFF NOTES FROM THE FIRST stands only once a staff note was given, asked each frame");
			Check(Practice.find(".Visibility_Lambda([]() { return FieldNotesStore::GivenOne() || FieldNotesStore::Shown() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })") != std::string::npos,
				"the line is never false: with the notes off and none ever given, it is not said");
			// (one bright press: the card's own begin, brass edged and in bright brass; the second an outline in full cream; no
			// key cap on either, for no key opens them)
			const size_t Lit = Practice.find("const bool bLit = FieldNotesStore::PracticeOn();"), Begin = Practice.find("TEXT(\"FIGHT THE BATTLE\")");
			Check(Lit != std::string::npos && Lit < Made && Practice.find("ButtonStyle(bLit ? &PickedCard : &PlainButton)", Made) < Guard, "the card is brass edged with its row on, and plain, as it was, with it off");
			Check(Begin != std::string::npos && Begin > Practice.find("if (bLit)", Lit) && Begin < Made && Practice.substr(Begin, Practice.find('\n', Begin) - Begin).find("ColorAndOpacity(BrightBrass)") != std::string::npos,
				"its begin is in bright brass at the card's foot, only with its row on");
			Check(Press != std::string::npos && Practice.substr(Press, Practice.find('\n', Press) - Press).find("ColorAndOpacity(Cream)") != std::string::npos && Practice.rfind("ButtonStyle(&PlainButton)", Press) > Guard,
				"STAFF NOTES FROM THE FIRST is the second press: an outline, its words in full cream");
			Check(Practice.find("KeyCap(") == std::string::npos, "no key cap on the card: no key opens it");
			Check(Practice.find("Open(true)") != std::string::npos && Practice.find("Open(false)") != std::string::npos, "the press opens the battle with the notes over, the card as before without");
			const size_t Over = Practice.find("FieldNotesStore::StartOver()"), Spawn = Practice.find("SpawnActor<ALandBattle>");
			Check(Over != std::string::npos && Spawn != std::string::npos && Over < Spawn && Practice.find("TActorIterator<ALandBattle>(World)") < Over,
				"the notes start over once nothing is opening, before the battle is made (it reads the notebook as it begins)");
			// (first on HISTORICAL SCENARIOS, above every scenario; the rules of his battles keep the page's foot)
			const size_t Page = Hud.find("TEXT(\"Scenarios.Intro\")"), PageHead = Hud.find("ListHead(TEXT(\"PRACTICE BATTLE: YOU COMMAND\"))"),
				Groups = Hud.find("GroupIndex < Opening.Groups.Num()", Page), Rules = Hud.find("Cells.Add(MakeBattleRules(");
			Check(Page != std::string::npos && PageHead != std::string::npos && Groups != std::string::npos && Rules != std::string::npos && PageHead < Page && Page < Groups && Groups < Rules,
				"the practice battle stands first on its page, above the scenarios, the rules at its foot");
			const size_t Row = Ship.find("{ TEXT(\"practicenotes\")");
			const std::string RowLine = Row == std::string::npos ? std::string() : Ship.substr(Row, Ship.find('\n', Row) - Row);
			Check(RowLine.find("TEXT(\"-TheaterPracticeNotes\"), true,") != std::string::npos, "the ship list: practicenotes, -TheaterPracticeNotes, ON");
			const size_t Whisper = Ship.find("{ TEXT(\"whisper\")");
			Check(Whisper != std::string::npos && Ship.substr(Whisper, Ship.find('\n', Whisper) - Whisper).find("TEXT(\"-TheaterStaffWhisper\"), true,") != std::string::npos,
				"the ship list: whisper, -TheaterStaffWhisper, ON");
		}

		const char* WhisperPath = Argc > 3 ? Argv[3] : "Content/Data/Battle/staff-whispers.json";
		std::string WText, WWhy;
		StaffWhisper::Words SW;
		Check(LandJson::ReadFile(WhisperPath, WText) && StaffWhisper::ReadWords(WText, SW, WWhy), "the whisper's words read (" + WWhy + ")");
		Check(SW.Label == "CHIEF OF STAFF" && SW.Lines.size() == 6, "the whisper: its tag and six lines");
		LandJson::Json WRoot;
		Check(LandJson::Parse(WText, WRoot, WWhy), "the whisper's words read for their keys");
		for (size_t K = 0; K < WRoot["lines"].Count(); ++K)
		{
			CheckKeys(WRoot["lines"].At(K), G, Screen);
		}
		for (const StaffWhisper::Line& L : SW.Lines)
		{
			Check(FieldNotes::CountWords(L.Text) <= 20, L.Id + ": 20 words at most (" + std::to_string(FieldNotes::CountWords(L.Text)) + ")");
		}
		// (R's one deed in one wording: the wavering whisper's and the closing note's; the design director, 28 November)
		bool bWaver = false;
		for (const StaffWhisper::Line& L : SW.Lines)
		{
			bWaver = bWaver || (L.Id == "wavering" && L.Text.find("R sends them back to your edge and out of the battle") != std::string::npos);
		}
		Check(bWaver && W.Closing.Text.find("R sends it back to your edge and out of the battle") != std::string::npos,
			"R says one thing: \"sends it back to your edge and out of the battle\" in the wavering whisper and the closing note");
		StaffWhisper::Words Bad;
		Check(!StaffWhisper::ReadWords("{\"lines\":[{\"id\":\"a\",\"when\":\"luck\",\"text\":\"t\"}]}", Bad, WWhy), "a whisper for a moment the desk does not know is refused");

		// A battle: a unit hidden in the woods picked up in the setup step, then a tank with cutters, an order on the air,
		// a gun, QUIET.
		StaffWhisper::Desk D;
		D.Begin(SW, true);
		StaffWhisper::Facts F;
		F.bGeneral = true;
		F.bDeploying = true;
		auto Run = [&](double Seconds)
		{
			for (int K = 0; K < static_cast<int>(Seconds * 30.0 + 0.5); ++K)
			{
				F.Real += 1.0 / 30.0;
				D.Tick(F);
			}
		};
		auto Up = [&]() { const StaffWhisper::Line* L = D.Current(); return L ? L->Id : std::string("-"); };
		Run(1.0);
		Check(Up() == "-", "nothing in hand: the staff says nothing");
		F.Block = 4;
		F.Kind = "inf";
		F.bHidden = true;
		Run(0.3);
		Check(Up() == "-", "a quick click past a unit says nothing");
		Run(0.5);
		Check(Up() == "hidden", "a unit hidden in cover, in hand a moment: the hidden line (" + Up() + ")");
		// (the Mac's pictures of 24 December 2026: a line stood under a staff note for as long as the note did)
		F.bNoteUp = true;
		Run(0.1);
		Check(Up() == "-", "a staff note comes: the line goes at once, never the two together");
		Run(10.0);
		Check(Up() == "-", "and none comes while the note is up");
		F.bNoteUp = false;
		Run(0.1);
		Check(Up() == "hidden", "taken away before it could be read, it has not been said: it comes again after the note");
		F.bBusy = true;
		Run(10.0);
		Check(Up() == "hidden" && D.Now().bHeld, "under a question or the after card it holds, not drawn, its time not counted");
		F.bBusy = false;
		Run(5.0);
		Check(Up() == "hidden" && !D.Now().bHeld, "and stands again after it");
		F.bNoteUp = true;
		Run(0.1);
		F.bNoteUp = false;
		Run(20.0);
		Check(Up() == "-", "taken away by a note once he has read it: said, and not said again");
		F.Block = 7;
		F.Kind = "arm";
		F.bHidden = true;
		F.bCutter = true;
		Run(12.0);
		Check(Up() == "-", "the hidden line is said once a battle; cutters wait for the clock");
		F.bDeploying = false;
		Run(1.0);
		Check(Up() == "cutters", "the clock running: the cutters' line (" + Up() + ")");
		F.Block = -1;
		Run(0.1);
		Check(Up() == "-", "his hand emptied: the line goes at once");
		F.Block = 7;
		F.OrderIn = 12.4;
		Run(10.5);
		Check(Up() == "radio" && D.Now().Text.find("about 12 seconds") != std::string::npos, "an order on the air: when it lands (" + D.Now().Text + ")");
		F.OrderIn = 3.0;
		Run(1.0);
		Check(D.Now().Text.find("about 12 seconds") != std::string::npos, "its seconds as first said, not counting down under his eyes");
		// (the Mac's pictures of 24 December 2026: "in about 1 seconds of battle", there 46 seconds after it had landed)
		F.OrderIn = -1.0;
		Run(2.0);
		Check(Up() == "radio", "the order landed: he still has time to read the line");
		Run(1.6);
		Check(Up() == "-", "and then it goes, before its own time is up");
		F.Block = 8;
		F.bCutter = false;
		F.bHidden = false;
		F.OrderIn = 2.4;
		Run(12.0);
		Check(Up() == "-", "an order about to land is not worth a line: never \"about 1 seconds\"");
		bool bEnglish = true;
		for (double In = 0.0; In < 40.0; In += 0.1)
		{
			StaffWhisper::Facts One = F;
			One.OrderIn = In;
			for (const StaffWhisper::Line& L : SW.Lines)
			{
				bEnglish = bEnglish && (!StaffWhisper::Holds(L, One) || (StaffWhisper::Said(L, One).find("about 1 ") == std::string::npos && StaffWhisper::Said(L, One).find("about 0 ") == std::string::npos));
			}
		}
		Check(bEnglish, "whatever the wait, no line says \"about 1 seconds\"");
		F.OrderIn = -1.0;
		F.Block = 9;
		F.Kind = "art";
		F.bAllGuns = true;
		F.bCutter = false;
		F.bHidden = false;
		F.State = "wavering";
		Run(2.0);
		Check(Up() == "wavering", "a wavering unit's warning before the guns' lesson (" + Up() + ")");
		Run(18.0);
		Check(Up() == "guns", "then the guns' (" + Up() + ")");
		D.Quiet();
		F.Block = 11;
		F.State = "wavering";
		Run(20.0);
		Check(Up() == "-" && !D.Showing(), "QUIET: none more this battle");
		StaffWhisper::Desk Off;
		Off.Begin(SW, false);
		F.Block = 3;
		F.bHidden = true;
		for (int K = 0; K < 60; ++K)
		{
			F.Real += 1.0 / 30.0;
			Off.Tick(F);
		}
		Check(!Off.Now().bShown, "switched off (the row, a run, or the staff notes off): none");
		StaffWhisper::Facts Snp;
		Snp.Block = 2;
		Snp.bHidden = true;
		Snp.Team = "snp";
		Check(!StaffWhisper::Holds(SW.Lines[2], Snp), "a sniper team, found only by odds, has no hidden line");
	}

	// ---- The words: ruling 147's rule (30 words at most a note), one short deed line, the tip and the closing note ----
	Check(W.Notes.size() == 7, "seven notes");
	Check(W.Label == "STAFF NOTE", "the head row's word, as FIRST COMMAND's");
	// The deed inside the paper (the Mac's pictures of 24 December 2026: notes 1 and 7 ran over its right edge and DONE was
	// stamped on the words). The painter folds it and stamps in the foot; here, that every deed takes two lines at most in the
	// 280 beside its box, a Courier Prime character 0.6 of the face's 11 points, rounded up to a whole pixel as drawn: 9.
	{
		std::string Screen;
		Check(LandJson::ReadFile(Argc > 2 ? Argv[2] : "Source/TheaterCommand/Battle/LandBattleScreen.cpp", Screen), "the screen's code read for its painter");
		const size_t Paints = Screen.find("void SLandBattleScreen::PaintFieldNote("), PaintsEnd = Screen.find("void SLandBattleScreen::PaintReplay(");
		const std::string Painter = Paints != std::string::npos && PaintsEnd != std::string::npos ? Screen.substr(Paints, PaintsEnd - Paints) : std::string();
		Check(Painter.find("DeedFace = Typed(11.0f)") != std::string::npos && Painter.find("Wrap(Wide(N->Deed), DeedFace, Inner - DeedIn)") != std::string::npos
			&& Painter.find("Write(Wide(N->Deed)") == std::string::npos, "the painter folds the deed to the room beside its box");
		const size_t LastDeed = Painter.find("Y += DeedLineH;"), Stamp = Painter.find("SY = Y + 2.0 - Grow * 0.5");
		Check(LastDeed != std::string::npos && Stamp != std::string::npos && LastDeed < Stamp, "DONE is stamped under the deed's last line, never on it");
		// (the plate's own note frames the plate, a button drawn before the note is)
		const size_t Plate = Screen.find("Buttons.Add({ MomentBox, TEXT(\"general:moment\") });");
		Check(Painter.find("N->Aim == \"moment\"") != std::string::npos && Painter.find("FString(TEXT(\"general:moment\"))") != std::string::npos
			&& Plate != std::string::npos && Plate < Screen.find("PaintFieldNote(Geometry, OutDrawElements, LayerId, BarH);"), "the skip's note frames the plate with its key N");
		std::string All, AllWhy;
		FieldNotes::Words Whole8;
		Check(LandJson::ReadFile(Path, All) && FieldNotes::ReadWords(All, Whole8, AllWhy, { "groups", "freeview", "clearhud", "nextmoment" }), "the words read with every row on (" + AllWhy + ")");
		for (const FieldNotes::Note& Each : Whole8.Notes)
		{
			const size_t Room = 280 / 9;
			size_t Lines = 1, Wide = 0;
			std::istringstream Words(Each.Deed);
			for (std::string Word; Words >> Word;)
			{
				Check(Word.size() <= Room, Each.Id + ": no word of its deed is wider than the paper");
				if (Wide > 0 && Wide + 1 + Word.size() > Room)
				{
					++Lines;
					Wide = 0;
				}
				Wide += (Wide > 0 ? 1 : 0) + Word.size();
			}
			Check(Lines <= 2, Each.Id + ": its deed takes two lines at most (" + std::to_string(Lines) + ")");
		}
	}
	Check(!W.OffLine.empty() && FieldNotes::CountWords(W.OffLine) <= 30, "NOTES OFF says where they come back");
	{
		std::string Ids;
		for (const FieldNotes::Note& N : W.Notes)
		{
			Ids += (Ids.empty() ? "" : " ") + N.Id;
		}
		Check(Ids == "ground look clock pick order decides break", "the notes' order: the pace before the first unit in hand (" + Ids + ")");
	}
	// (with the battle controls of 24 December 2026 on: the pace on minus and plus, the hill view, what wins at the top;
	// the same notes in the same order, their words as those screens stand, 30 at most)
	{
		std::string Text, Why;
		FieldNotes::Words New;
		Check(LandJson::ReadFile(Path, Text) && FieldNotes::ReadWords(Text, New, Why, { "groups", "freeview", "clearhud" }), "the words read with the new controls on (" + Why + ")");
		Check(New.Notes.size() == W.Notes.size(), "as many notes");
		int Changed = 0;
		for (size_t K = 0; K < New.Notes.size() && K < W.Notes.size(); ++K)
		{
			Check(New.Notes[K].Id == W.Notes[K].Id && New.Notes[K].When == W.Notes[K].When, New.Notes[K].Id + ": the same note at the same moment");
			Check(FieldNotes::CountWords(New.Notes[K].Text) <= 30, New.Notes[K].Id + " with the new controls: 30 words at most (" + std::to_string(FieldNotes::CountWords(New.Notes[K].Text)) + ")");
			Changed += New.Notes[K].Text != W.Notes[K].Text ? 1 : 0;
		}
		Check(Changed == 4 && New.Closing.Text != W.Closing.Text && FieldNotes::CountWords(New.Closing.Text) <= 30, "the view's, the pace's, the units in hand's, the bar's and the closing note have new words (" + std::to_string(Changed) + ")");
		Check(New.Notes[2].Text.find("minus and plus") != std::string::npos && New.Notes[2].Text.find("1, 2 and 3") == std::string::npos, "the pace is taught on the keys it is on");
		FieldNotes::Words One;
		Check(FieldNotes::ReadWords(Text, One, Why, { "clearhud" }) && One.Notes[2].Text == W.Notes[2].Text && One.Notes[6].Text == New.Notes[6].Text, "one control on: only its own notes change");
	}
	// (with the key N of 25 December 2026, "Add the skip key": a note of its own, there only while its row is on, after the
	// first order, when the armies still have their way to go)
	FieldNotes::Words WithKey;
	{
		std::string Text, Why, Ids;
		Check(LandJson::ReadFile(Path, Text) && FieldNotes::ReadWords(Text, WithKey, Why, { "nextmoment" }), "the words read with the skip's key on (" + Why + ")");
		for (const FieldNotes::Note& N : WithKey.Notes)
		{
			Ids += (Ids.empty() ? "" : " ") + N.Id;
			for (const FieldNotes::Note& Plain : W.Notes)
			{
				Check(Plain.Id != N.Id || (Plain.Text == N.Text && Plain.Deed == N.Deed), N.Id + ": the same words with the skip's key on");
			}
		}
		Check(Ids == "ground look clock pick order quiet decides break", "the skip's note after the order's, only with its row on (" + Ids + ")");
	}
	// (with quiet stretches that skip themselves, 26 December 2026: the note says so, and watching one is its deed too)
	{
		std::string Text, Why;
		FieldNotes::Words Itself;
		Check(LandJson::ReadFile(Path, Text) && FieldNotes::ReadWords(Text, Itself, Why, { "nextmoment", "quietpass" }) && Itself.Notes.size() == WithKey.Notes.size(), "the words read with the quiet skipping itself (" + Why + ")");
		for (size_t K = 0; K < Itself.Notes.size() && K < WithKey.Notes.size(); ++K)
		{
			const FieldNotes::Note& N = Itself.Notes[K];
			Check(N.Id == WithKey.Notes[K].Id && ((N.Id == "quiet") == (N.Text != WithKey.Notes[K].Text)), N.Id + ": only the skip's note has new words");
			Check(FieldNotes::CountWords(N.Text) <= 30 && FieldNotes::CountWords(N.Deed) <= 7, N.Id + ": 30 words at most with the quiet skipping itself (" + std::to_string(FieldNotes::CountWords(N.Text)) + ")");
		}
	}
	for (const FieldNotes::Note& N : WithKey.Notes)
	{
		Check(FieldNotes::CountWords(N.Text) <= 30, N.Id + ": 30 words at most (" + std::to_string(FieldNotes::CountWords(N.Text)) + ")");
		Check(FieldNotes::CountWords(N.Deed) <= 7, N.Id + ": its deed line short");
		Check(N.When == "setup" || N.When == "fight" || N.When == "quiet" || N.When == "any", N.Id + ": a known moment");
		Check(N.Aim == "begin" || N.Aim == "pause" || N.Aim == "tag" || N.Aim == "bar" || N.Aim == "moment" || N.Aim == "none", N.Id + ": a known aim");
	}
	Check(FieldNotes::CountWords(W.Closing.Text) <= 30 && !W.Closing.Heading.empty(), "the closing note (" + std::to_string(FieldNotes::CountWords(W.Closing.Text)) + " words, a key such as H or R one of them)");
	Check(FieldNotes::CountWords("H holds it and R sends it") == 7, "a key such as H or R counts as a word");
	Check(!W.FightTip.empty() && FieldNotes::CountWords(W.FightTip) <= 30, "the attack card's tip");
	{
		FieldNotes::Words Bad;
		std::string Why;
		Check(!FieldNotes::ReadWords("{\"notes\":[{\"id\":\"a\",\"heading\":\"h\",\"text\":\"t\"}]}", Bad, Why), "a note with no deed is refused");
		Check(!FieldNotes::ReadWords("{\"notes\":[]}", Bad, Why), "no notes is refused");
		Check(!FieldNotes::ReadWords("{", Bad, Why), "broken text is refused");
	}

	// ---- The notebook: written and read back; a new player's from nothing ----
	{
		FieldNotes::Book B = FieldNotes::ReadBook("");
		Check(B.bOn && B.Done.empty() && !B.bClosed, "a new player's notebook: on, nothing done");
		B.MarkDone("look");
		B.MarkDone("look");
		B.MarkSeen("fight");
		const FieldNotes::Book Again = FieldNotes::ReadBook(FieldNotes::WriteBook(B));
		Check(Again.Done.size() == 1 && Again.IsDone("look") && Again.HasSeen("fight") && Again.bOn, "the notebook read back as written");
		Check(FieldNotes::ReadBook("not json").bOn, "an unreadable notebook: a new player's");
		FieldNotes::Book Off;
		Off.bOn = false;
		Check(!FieldNotes::ReadBook(FieldNotes::WriteBook(Off)).bOn, "NOTES OFF kept");
		Off.bMapOffOwed = true;
		Check(FieldNotes::ReadBook(FieldNotes::WriteBook(Off)).bMapOffOwed, "the map's staff notes still owed off, kept across a quit");
		Check(!FieldNotes::ReadBook(FieldNotes::WriteBook(FieldNotes::Book())).bMapOffOwed && FieldNotes::WriteBook(FieldNotes::Book()).find("mapOff") == std::string::npos, "none owed: the notebook as before");

		// (the practice battle's STAFF NOTES FROM THE FIRST: on, none done, the closing note to come, the map owed on in
		// place of off, the tips seen kept)
		FieldNotes::Book Over = Off;
		for (const FieldNotes::Note& N : W.Notes)
		{
			Over.MarkDone(N.Id);
		}
		Over.bClosed = true;
		Over.MarkSeen("fight");
		Over.StartOver();
		Check(Over.bOn && Over.Done.empty() && !Over.bClosed, "from the first: on, none done, the closing note to come");
		Check(Over.bMapOnOwed && !Over.bMapOffOwed, "from the first: the map's owed on, its off no longer");
		Check(Over.HasSeen("fight"), "from the first: the attack card's tip stays seen");
		const FieldNotes::Book OverRead = FieldNotes::ReadBook(FieldNotes::WriteBook(Over));
		Check(OverRead.bMapOnOwed && OverRead.bOn && OverRead.Done.empty(), "the map's owed on, kept across a quit");
		Check(FieldNotes::WriteBook(FieldNotes::Book()).find("mapOn") == std::string::npos, "none owed on: the notebook as before");
		Check(!FieldNotes::ReadBook("{\"on\":false,\"mapOff\":true,\"mapOn\":true}").bMapOnOwed, "owed both ways (a hand-made notebook): the off stands");

		// (given: written the first time a note is put in front of him, done or not; kept through the notes begun again and
		// armed again; read back; a notebook from before it was kept says so by a note done or the closing note shown)
		Check(!FieldNotes::Book().bGiven && !FieldNotes::ReadBook("").bGiven && !FieldNotes::ReadBook("{\"on\":true}").bGiven, "given: a new player's notebook has been given none");
		Check(FieldNotes::WriteBook(FieldNotes::Book()).find("given") == std::string::npos, "given: none given, the notebook as before");
		FieldNotes::Book Given;
		Given.bGiven = true;
		Check(FieldNotes::ReadBook(FieldNotes::WriteBook(Given)).bGiven, "given: read back as written, though no note was done");
		Given.StartOver();
		Check(Given.bGiven && FieldNotes::ReadBook(FieldNotes::WriteBook(Given)).bGiven, "given: kept through STAFF NOTES FROM THE FIRST");
		for (const FieldNotes::Note& N : W.Notes)
		{
			Given.MarkDone(N.Id);
		}
		Given.ArmAgain(W);
		Check(Given.Done.empty() && Given.bGiven, "given: kept when FIRST COMMAND arms them all again");
		Check(FieldNotes::ReadBook("{\"on\":true,\"done\":[\"look\"],\"seen\":[],\"closed\":false}").bGiven, "given: an old notebook with a note done was given one");
		Check(FieldNotes::ReadBook("{\"on\":true,\"done\":[],\"seen\":[],\"closed\":true}").bGiven, "given: an old notebook whose closing note was shown was given one");
		Check(!FieldNotes::ReadBook("{\"on\":false,\"done\":[],\"seen\":[\"fight\"],\"closed\":false}").bGiven, "given: an old notebook with only the attack card's tip seen was not");
		FieldNotes::Desk Again2;
		Again2.Begin(W, Over, true);
		FieldNotes::Facts First;
		First.bGeneral = true;
		First.bDeploying = true;
		First.Real = 1.0;
		Again2.Tick(First);
		Check(Again2.Current() && Again2.Current()->Id == "ground", "from the first: the next battle's first note is the ground's again");
	}

	// ---- A first battle with a setup step, every deed done in turn ----
	{
		Play P;
		P.Desk.Begin(W, FieldNotes::Book(), true);
		P.F.bGeneral = true;
		P.F.bDeploying = true;
		P.F.SpeedNow = 0.0;
		P.F.Speed = 1.0;
		P.Frames(0.5);
		Check(P.Up() == "ground", "setting out: the first note is the ground's (" + P.Up() + ")");
		Check(P.Desk.Now().Number == 1 && P.Desk.Now().Of == 7, "1 OF 7");
		Check(P.Saved.bGiven && P.Saved.Done.empty() && P.Saves == 1, "given: the first note ever put in front of him is written down as it goes up");
		P.F.Placed = 1;
		P.Frames(0.2);
		Check(!P.Desk.Now().bStamped, "a deed done in the note's first second does not stamp it yet");
		P.Frames(1.0);
		Check(P.Desk.Now().bStamped && P.Saved.IsDone("ground") && P.Saves == 2, "a unit set down: stamped DONE and saved");
		P.Frames(2.0);
		Check(P.Up() == "-", "the stamp goes in two seconds at most, then a quiet");
		P.Frames(1.5);
		Check(P.Up() == "look", "the view's note next, while he still sets out (" + P.Up() + ")");
		Check(P.Saves == 2, "given: written once, not with every note");
		P.F.LookX += 10.0;
		P.Frames(2.0);
		Check(!P.Desk.Now().bStamped, "10 m is not a look round");
		P.F.LookX += 20.0;
		P.Frames(0.1);
		Check(P.Desk.Now().bStamped, "30 m is");
		P.Frames(3.5);
		Check(P.Up() == "-", "the fight's notes wait for the clock to run (" + P.Up() + ")");
		P.F.bDeploying = false;
		P.F.SpeedNow = 4.0;
		P.F.Speed = 4.0;
		P.Frames(0.2);
		Check(P.Up() == "clock", "the clock running: the pace first, before any unit is in hand (" + P.Up() + ")");
		P.Frames(2.0);
		Check(!P.Desk.Now().bStamped, "the scene's own pace is not his");
		P.F.Speed = 0.0;
		P.F.SpeedNow = 0.0;
		P.F.bOwnSpeed = false;
		P.Frames(1.0);
		Check(P.Desk.Now().bStamped, "PAUSE: stamped");
		P.Frames(3.5);
		Check(P.Up() == "pick", "then pick up a unit, the clock still held (" + P.Up() + ")");
		P.F.InHand = 1;
		P.Frames(1.0);
		Check(P.Desk.Now().bStamped, "one in hand: stamped");
		P.Frames(3.5);
		Check(P.Up() == "order", "then the order (" + P.Up() + ")");
		P.F.Orders = 1;
		P.Frames(1.2);
		Check(P.Desk.Now().bStamped, "an order: stamped");
		P.F.Speed = P.F.SpeedNow = 1.0;
		P.Frames(3.5);
		Check(P.Up() == "decides", "then what decides it (" + P.Up() + ")");
		P.F.Hover = 3;
		P.Frames(1.2);
		Check(P.Desk.Now().bStamped, "a unit pointed at: stamped");
		P.F.Hover = -1;
		P.Frames(3.5);
		Check(P.Up() == "break", "then breaking off (" + P.Up() + ")");
		P.Frames(100.0);
		Check(!P.Desk.Now().bStamped, "a minute of real time at life is half a minute fought");
		P.Frames(25.0);
		Check(P.Up() == "-" || P.Up() == "yours", "a minute fought: done");
		Check(P.Saved.AllDone(W), "all seven done in the notebook");
		P.Frames(3.0);
		Check(P.Up() == "yours" && P.Desk.Now().Number == 0, "the closing note, with no count");
		Check(P.Saved.bClosed, "the closing note marked shown");
		P.Desk.Close();
		Check(P.Up() == "-", "a click sends the closing note");
		P.Frames(30.0);
		Check(P.Up() == "-", "nothing more");

		// The next battle with that notebook: no notes at all.
		Play Next;
		Next.Desk.Begin(W, P.Saved, true);
		Next.F.bGeneral = true;
		Next.Frames(10.0);
		Check(Next.Up() == "-", "a general who has done them all sees none");
		// FIRST COMMAND arms them again.
		FieldNotes::Book Armed = P.Saved;
		Armed.ArmAgain(W);
		Check(Armed.Done.empty() && Armed.bOn && !Armed.bClosed, "FIRST COMMAND arms all seven again once all were done");
		FieldNotes::Book Half;
		Half.bOn = false;
		Half.MarkDone("look");
		Half.ArmAgain(W);
		Check(Half.bOn && Half.IsDone("look"), "with some still to do, FIRST COMMAND turns them on and keeps the done ones");
	}

	// ---- The key N (the row nextmoment): its note when all is quiet, stamped once he is back from the skip ----
	{
		FieldNotes::Book Ordered;
		for (const char* Id : { "ground", "look", "clock", "pick" })
		{
			Ordered.MarkDone(Id);
		}
		Play P;
		P.Desk.Begin(WithKey, Ordered, true);
		P.F.bGeneral = true;
		P.F.bQuiet = true;
		P.Frames(0.5);
		Check(P.Up() == "order", "quiet from the start: the order's note still comes first (" + P.Up() + ")");
		P.F.Orders = 1;
		P.Frames(1.2);
		P.Frames(3.5);
		Check(P.Up() == "quiet" && P.Desk.Now().Number == 6 && P.Desk.Now().Of == 8, "then, all still quiet, the skip's (" + P.Up() + ")");
		P.Frames(5.0);
		Check(!P.Desk.Now().bStamped, "not done till he presses the key");
		P.F.bQuiet = false;
		P.Frames(0.5);
		Check(P.Up() == "quiet", "something happens while he reads: the note stays, for the key goes there too");
		P.F.bQuiet = true;
		P.F.Moments = 1;
		P.F.bBusy = true;
		P.Frames(5.0);
		Check(!P.Desk.Now().bStamped && !P.Saved.IsDone("quiet"), "under the map of the skip: held, not stamped out of his sight");
		P.F.bBusy = false;
		P.F.bQuiet = false;
		P.Frames(0.1);
		Check(P.Desk.Now().bStamped && P.Desk.Now().StampAge < 0.1 && P.Saved.IsDone("quiet"), "back in the battle: DONE, before his eyes");
		P.Frames(3.5);
		Check(P.Up() == "decides", "then what decides it (" + P.Up() + ")");

		// (no quiet yet: the next note does not wait for it)
		Ordered.MarkDone("order");
		Play Busy;
		Busy.Desk.Begin(WithKey, Ordered, true);
		Busy.F.bGeneral = true;
		Busy.Frames(0.5);
		Check(Busy.Up() == "decides", "the fight on already: what decides it comes, the skip's waits for a quiet (" + Busy.Up() + ")");
		Busy.F.Hover = 2;
		Busy.F.bQuiet = true;
		Busy.Frames(4.8);
		Check(Busy.Up() == "quiet", "and comes with the first quiet (" + Busy.Up() + ")");
		Busy.F.bDeploying = true;
		Check(Busy.Desk.Now().bShown, "a note up is not taken away");

		// (a general who had done all seven before the key was there: that one note, and no second closing note)
		FieldNotes::Book Old;
		for (const FieldNotes::Note& N : W.Notes)
		{
			Old.MarkDone(N.Id);
		}
		Old.bClosed = true;
		Play Known;
		Known.Desk.Begin(WithKey, Old, true);
		Known.F.bGeneral = true;
		Known.F.bDeploying = true;
		Known.F.bQuiet = true;
		Known.Frames(5.0);
		Check(Known.Up() == "-", "an old hand setting out his army: none");
		Known.F.bDeploying = false;
		Known.Frames(0.5);
		Check(Known.Up() == "quiet", "an old hand, all quiet: the new key's note alone (" + Known.Up() + ")");
		Known.F.Moments = 1;
		Known.Frames(1.2);
		Known.Frames(40.0);
		Check(Known.Up() == "-" && Known.Saved.AllDone(WithKey) && Known.Saved.AllDone(W), "and nothing after it, with the row on or off again");
	}

	// ---- The battle's first shot (the rows grandopen and openshot): no note under it, and its moves are no deed of his ----
	{
		// (grandopen: BEGIN THE BATTLE, and in that very frame his screen is away and his view stands at the shot's end)
		const auto Begin = [](Play& P)
		{
			P.F.bDeploying = false;
			P.F.bBusy = P.F.bLed = true;
			P.F.LookY += 400.0;
			P.F.Heading += 0.6;
			P.F.Zoom *= 0.5;
		};
		Play First;
		First.Desk.Begin(W, FieldNotes::Book(), true);
		First.F.bGeneral = First.F.bDeploying = true;
		First.Frames(4.0);
		Check(First.Up() == "ground", "setting out his army: the ground's note (" + First.Up() + ")");
		Begin(First);
		First.Frames(10.0);
		Check(!First.Desk.Now().bStamped && !First.Saved.IsDone("ground"), "ten seconds of the first shot: held, not stamped out of his sight");
		First.F.bBusy = First.F.bLed = false;
		First.Frames(0.1);
		Check(First.Desk.Now().bStamped && First.Desk.Now().StampAge < 0.1 && First.Saved.IsDone("ground"), "his screen back: DONE, before his eyes");
		First.Frames(3.5);
		Check(First.Up() == "look" && First.Desk.Now().Age < 0.5, "and only then the view's note, new (" + First.Up() + ")");

		Play Second;
		Second.Desk.Begin(W, FieldNotes::Book(), true);
		Second.F.bGeneral = Second.F.bDeploying = true;
		Second.Frames(2.0);
		Second.F.Placed = 1;
		Second.Frames(5.0);
		Check(Second.Up() == "look" && !Second.Desk.Now().bStamped, "a unit set down: the view's note, still in the setup step (" + Second.Up() + ")");
		Begin(Second);
		Second.Frames(10.0);
		Second.F.bBusy = Second.F.bLed = false;
		Second.Frames(4.0);
		Check(Second.Up() == "look" && !Second.Desk.Now().bStamped && !Second.Saved.IsDone("look"), "the shot moved his view, not he: the note still waits for him");
		Second.F.LookX += 30.0;
		Second.Frames(0.1);
		Check(Second.Desk.Now().bStamped && Second.Saved.IsDone("look"), "he looks round himself: DONE");

		// (nothing left to teach but later notes, and none up as he begins: the next comes with his screen, not before)
		FieldNotes::Book Knows;
		Knows.MarkDone("ground");
		Knows.MarkDone("look");
		Play Third;
		Third.Desk.Begin(W, Knows, true);
		Third.F.bGeneral = Third.F.bDeploying = true;
		Third.Frames(2.0);
		Begin(Third);
		Third.Frames(10.0);
		Check(Third.Up() == "-", "none goes up while his screen is away (" + Third.Up() + ")");
		Third.F.bBusy = Third.F.bLed = false;
		Third.Frames(0.1);
		Check(Third.Up() == "clock", "the clock's as it is back (" + Third.Up() + ")");

		// (openshot: his screen stays up while the view comes down)
		Play Down;
		Down.Desk.Begin(W, FieldNotes::Book(), true);
		Down.F.bGeneral = Down.F.bDeploying = true;
		Down.Frames(2.0);
		Down.F.Placed = 1;
		Down.Frames(5.0);
		Down.F.bDeploying = false;
		Down.F.bLed = true;
		for (int K = 0; K < 60; ++K)
		{
			Down.F.LookY += 6.0;
			Down.F.Zoom *= 0.98;
			Down.Frames(0.1);
		}
		Check(Down.Up() == "look" && !Down.Desk.Now().bStamped, "the crane's shot comes down with the note up: no deed of his");
		Down.F.bLed = false;
		Down.F.bTopView = true;
		Down.Frames(0.1);
		Check(Down.Desk.Now().bStamped, "his own top view after it is");

		// (keepup: the view goes along with the fighting by itself, for minutes; the wheel is his)
		Play Along;
		Along.Desk.Begin(W, FieldNotes::Book(), true);
		Along.F.bGeneral = true;
		Along.Frames(0.5);
		Along.F.bCarried = true;
		for (int K = 0; K < 300; ++K)
		{
			Along.F.LookX += 3.0;
			Along.Frames(0.1);
		}
		Check(Along.Up() == "look" && !Along.Desk.Now().bStamped && !Along.Saved.IsDone("look"), "carried 900 m along with the fighting: no looking round of his");
		Play Turned = Along;
		Along.F.Zoom *= 0.5;
		Along.Frames(0.1);
		Check(Along.Desk.Now().bStamped, "the wheel while it carries him is");
		Turned.F.bCarried = false;
		Turned.Frames(1.0);
		Check(!Turned.Desk.Now().bStamped, "let go of, and standing still: not yet");
		Turned.F.LookX += 30.0;
		Turned.Frames(0.1);
		Check(Turned.Desk.Now().bStamped, "moved by his own hand: DONE");
	}

	// ---- A battle with no setup step: the ground's note waits for one; the closing note waits for all ----
	{
		Play P;
		P.Desk.Begin(W, FieldNotes::Book(), true);
		P.F.bGeneral = true;
		P.Frames(0.5);
		Check(P.Up() == "look", "no setup step: the view's note first (" + P.Up() + ")");
	}

	// ---- Held behind the after card or a question; the film; LATER; NOTES OFF; not shown at all ----
	{
		Play P;
		P.Desk.Begin(W, FieldNotes::Book(), true);
		P.F.bGeneral = true;
		P.Frames(0.5);
		P.F.bBusy = true;
		P.F.LookX = 100.0;
		P.Frames(3.0);
		Check(!P.Desk.Now().bStamped && P.Desk.Now().bShown, "behind a question: held, no deed read");
		P.F.bBusy = false;
		P.Frames(0.1);
		Check(!P.Desk.Now().bStamped, "time behind the question is not reading time");
		P.Frames(1.0);
		Check(P.Desk.Now().bStamped, "out again: its deed counts");
		P.Frames(3.5);
		Check(P.Up() == "clock", "next (" + P.Up() + ")");
		P.F.bGeneral = false;
		P.F.SpeedNow = 0.0;
		P.Frames(3.0);
		Check(!P.Desk.Now().bStamped, "under the film: held");
		P.F.bGeneral = true;
		P.F.SpeedNow = 1.0;
		P.Desk.Later();
		Check(P.Up() == "-", "LATER puts it away");
		P.Frames(2.0);
		Check(P.Up() == "pick", "and the next comes in its place (" + P.Up() + ")");
		Check(P.Desk.Off(), "NOTES OFF changes the notebook");
		P.Frames(5.0);
		Check(P.Up() == "-" && !P.Desk.TheBook().bOn, "NOTES OFF: none");
		Play Next;
		Next.Desk.Begin(W, P.Desk.TheBook(), true);
		Next.F.bGeneral = true;
		Next.Frames(5.0);
		Check(Next.Up() == "-", "NOTES OFF holds in the next battle");
		Play Hidden;
		Hidden.Desk.Begin(W, FieldNotes::Book(), false);
		Hidden.F.bGeneral = true;
		Hidden.Frames(5.0);
		Check(Hidden.Up() == "-", "switched off (the ship list's row, or a run): none");
		// The later note comes back in the next battle.
		FieldNotes::Book Later = FieldNotes::Book();
		Later.MarkDone("look");
		Play Again;
		Again.Desk.Begin(W, Later, true);
		Again.F.bGeneral = true;
		Again.Frames(0.5);
		Check(Again.Up() == "clock", "a note put away with LATER comes in the next battle (" + Again.Up() + ")");
	}

	// ---- The view's other moves: a turn, a zoom, the top view ----
	{
		for (int Way = 0; Way < 3; ++Way)
		{
			Play P;
			P.Desk.Begin(W, FieldNotes::Book(), true);
			P.F.bGeneral = true;
			P.F.Heading = 6.2;
			P.Frames(1.5);
			if (Way == 0)
			{
				P.F.Heading = 0.3; // (across north: 0.38 rad the short way)
			}
			else if (Way == 1)
			{
				P.F.Zoom = 1.3;
			}
			else
			{
				P.F.bTopView = true;
			}
			P.Frames(0.1);
			Check(P.Desk.Now().bStamped, "the view's deed by " + std::string(Way == 0 ? "a turn" : Way == 1 ? "a zoom" : "the top view"));
		}
	}

	std::printf("field notes: %d passed, %d failed\n", Passed, Failed);
	return Failed == 0 ? 0 : 1;
}
