// The convoy night's order desk, tested against the game's own bridge (live.ts): every button and key on a real night
// as the wolf pack and as the escorts, whole nights fought through the desk by a hand that only clicks and presses keys,
// hands that do anything at all, and answers of the rules that are broken.
//   convoy_desk_test hands <live.mjs>
//   convoy_desk_test play  <live.mjs> <night> <seed> <att|def> [wide high]
//   convoy_desk_test fuzz  <live.mjs> <night> <seed> <att|def>
//   convoy_desk_test junk  <live.mjs> <rounds> <seed>
#include "bench.h"

#include <cstring>
#include <random>
#include <set>

using namespace Bench;

namespace
{
	int Fails = 0;
	void Check(bool bOk, const char* What, int Line)
	{
		if (bOk) return;
		++Fails;
		std::printf("FAIL line %d: %s\n", Line, What);
	}
#define CHECK(X) Check((X), #X, __LINE__)

	bool Starts(const std::string& S, const std::string& With) { return S.rfind(With, 0) == 0; }

	/** The page's faults, said once each. */
	void Page(const Sheet& P, const char* Where)
	{
		static std::set<std::string> Said;
		for (const std::string& F : { Fault(P), SlateFault(P, true) })
			if (!F.empty() && Said.insert(F).second)
			{
				++Fails;
				std::printf("FAIL page (%s, %.0f x %.0f): %s\n", Where, P.Wide, P.High, F.c_str());
			}
	}

	/** A button of the page as last painted, by its name; the last of that name (the topmost). */
	const SeaAdmiral::Spot* Find(const Sheet& P, const std::string& Name)
	{
		for (size_t K = P.Spots.size(); K-- > 0;)
			if (P.Book->Text(P.Spots[K].Name) == Name) return &P.Spots[K];
		return nullptr;
	}
	std::vector<std::string> Named(const Sheet& P, const char* Prefix, bool bOn = true)
	{
		std::vector<std::string> Out;
		for (const auto& S : P.Spots)
			if (Starts(P.Book->Text(S.Name), Prefix) && (!bOn || !S.bOff)) Out.push_back(P.Book->Text(S.Name));
		return Out;
	}
	/** The page's words hold this, in one line or over the end of one into the next. */
	bool Says(const Sheet& P, const std::string& Part)
	{
		std::string All;
		for (const Item& I : P.Items)
			if (I.What == Shape::Words) All += P.WordOf(I) + " ";
		return All.find(Part) != std::string::npos;
	}
	/** A click with the mouse in the middle of a button; false: no such button on the page, or the desk did not take it. */
	bool Click(Scene& S, const std::string& Name, int Button = 0, bool bShift = false)
	{
		const Sheet& P = S.Look(0.0);
		const SeaAdmiral::Spot* At = Find(P, Name);
		if (!At) return false;
		const double X = At->X + At->W * 0.5, Y = At->Y + At->H * 0.5;
		S.D.Move(X, Y);
		const bool bTook = S.D.Down(Button, X, Y, bShift, false);
		S.D.Up(Button, X, Y);
		return bTook;
	}
	bool Key(Scene& S, const char* Name)
	{
		const bool bTook = S.D.Key(Name, true, false, false, false);
		S.D.Key(Name, false, false, false, false);
		return bTook;
	}
	/** His orders handed to the rules; how many they took. */
	int Hand(Scene& S, Rules& R, std::vector<std::string>* Sent = nullptr)
	{
		int Ok = 0;
		for (const std::string& O : S.D.TakeOrders())
		{
			const bool bOk = R.Ask("{\"order\":" + O + "}")["ok"].Truth();
			S.D.Answered(bOk);
			Ok += bOk;
			S.Orders += bOk;
			if (!bOk) std::printf("  refused: %s\n", O.c_str());
			if (Sent) Sent->push_back(O);
		}
		return Ok;
	}
	/** On through the night until Until says so, at four times the clock; false: it never did. */
	template <class F> bool Till(Scene& S, Rules& R, F Until, int Most = 6000)
	{
		for (int K = 0; K < Most; ++K)
		{
			if (Until()) return true;
			S.Frame(R, 0.25);
		}
		return Until();
	}
	std::vector<const Json*> Pieces(const Scene& S, bool bMine, const char* Kind, bool bLive = true)
	{
		std::vector<const Json*> Out;
		const Json& U = S.Last["units"];
		for (size_t K = 0; K < U.Count(); ++K)
		{
			const Json& Q = U.At(K);
			const std::string State = Q["state"].Str("");
			if ((Q["side"].Str("") == S.Last["me"].Str("")) == bMine && Q["kind"].Str("") == Kind && (!bLive || (State != "gone" && State != "withdrawn"))) Out.push_back(&Q);
		}
		return Out;
	}

	// ---- Every button and key --------------------------------------------------------------------------------------------

	void HandsPack(const std::string& Script)
	{
		Rules R(Script, 1, 7, true);
		Scene S;
		S.Open(R.Opened);
		CHECK(S.D.Side() == 0);
		// The opening card, at five sizes of the window.
		for (const auto& Wh : { std::pair{ 1440.0, 900.0 }, std::pair{ 1280.0, 720.0 }, std::pair{ 1920.0, 1080.0 }, std::pair{ 2560.0, 1664.0 }, std::pair{ 1024.0, 768.0 } })
		{
			S.Window(Wh.first, Wh.second);
			const Sheet& P = S.Look(0.0);
			Page(P, "opening");
			CHECK(Find(P, "begin") != nullptr);
			CHECK(Says(P, "YOU COMMAND THE WOLF PACK"));
			CHECK(Says(P, "Radar on the escorts"));
		}
		S.Window(1440.0, 900.0);
		CHECK(S.D.Waiting());
		CHECK(S.D.Speed() == 0.0);
		CHECK(!S.D.Press("pause"));
		CHECK(!S.D.Press("plan:pack:together"));
		// (under a card every click and key is the desk's, and nothing is ordered)
		CHECK(S.D.Down(0, 30.0, 30.0, false, false));
		S.D.Up(0, 30.0, 30.0);
		CHECK(S.D.Wheel(30.0, 30.0, 1.0));
		CHECK(S.D.TakeOrders().empty());
		double To = -1.0;
		CHECK(S.D.TakeSpeed(To) && To == 0.0);
		CHECK(Click(S, "begin"));
		CHECK(!S.D.Waiting());
		CHECK(S.D.TakeSpeed(To) && To == 1.0);
		CHECK(!S.D.TakeSpeed(To));

		// The clock.
		CHECK(Key(S, "Space") && S.D.Speed() == 0.0);
		CHECK(Says(S.Look(0.0), "The clock is held."));
		CHECK(Key(S, "Space") && S.D.Speed() == 1.0);
		CHECK(Key(S, "2") && S.D.Speed() == 2.0);
		CHECK(Key(S, "4") && S.D.Speed() == 4.0);
		CHECK(Click(S, "speed:1") && S.D.Speed() == 1.0);
		CHECK(Click(S, "pause") && S.D.Speed() == 0.0);
		CHECK(Click(S, "speed:4") && S.D.Speed() == 4.0);
		CHECK(!Key(S, "U"));
		CHECK(!S.D.Key("Space", true, false, true, false));
		CHECK(!S.D.Down(2, 700.0, 400.0, false, false));
		CHECK(!S.D.Wheel(700.0, 400.0, 1.0));
		// (the open sea is the camera's)
		CHECK(!S.D.Down(0, S.Wide() * 0.5, S.High() * 0.5, false, false));
		CHECK(!S.D.Up(0, S.Wide() * 0.5, S.High() * 0.5));

		// The plan: a click on a choice is the rules' own order, and the next view says it stands.
		{
			const Sheet& P = S.Look(0.0);
			Page(P, "plan");
			CHECK(Says(P, "YOUR PLAN") && Says(P, "set by your staff"));
			CHECK(Find(P, "plan:pack:will") && Find(P, "plan:pack:together") && Find(P, "plan:pack:hold"));
			CHECK(Find(P, "plan:depth:captain") && Find(P, "plan:depth:surface") && Find(P, "plan:depth:under"));
			CHECK(Find(P, "hand") != nullptr);
		}
		std::vector<std::string> Sent;
		CHECK(Click(S, "plan:pack:together"));
		CHECK(Hand(S, R, &Sent) == 1);
		CHECK(Sent.size() == 1 && Sent[0] == "{\"do\":\"convoy:plan\",\"pack\":\"together\"}");
		S.Frame(R, 0.25);
		CHECK(S.Last["convoy"]["plan"]["picked"]["pack"].Str("") == "together");
		CHECK(S.Last["convoy"]["plan"]["by"].Str("") == "player");
		CHECK(Says(S.Look(0.0), "your own"));
		CHECK(Find(S.Look(0.0), "staff") != nullptr);
		CHECK(Click(S, "plan:depth:under") && Hand(S, R) == 1);
		CHECK(Click(S, "staff") && Hand(S, R, &Sent) == 1 && Sent.back() == "{\"do\":\"convoy:plan\",\"staff\":true}");
		S.Frame(R, 0.25);
		CHECK(S.Last["convoy"]["plan"]["by"].Str("") == "staff");
		CHECK(Click(S, "plan:pack:hold") && Hand(S, R) == 1);

		// A boat comes up: her card, taken in hand, her orders.
		CHECK(Till(S, R, [&] { return !Pieces(S, true, "ss").empty(); }));
		const int Boat = Pieces(S, true, "ss")[0]->operator[]("id").Int(-1);
		const std::string Card = "pick:" + std::to_string(Boat);
		{
			const Sheet& P = S.Look(0.0);
			Page(P, "a boat");
			CHECK(Find(P, Card) != nullptr);
			CHECK(Says(P, "Click one of your boats below"));
			CHECK(Named(P, "order:", false).empty());
		}
		CHECK(Click(S, Card));
		CHECK(S.D.InHand() == std::vector<int>{ Boat });
		{
			const Sheet& P = S.Look(0.0);
			Page(P, "a boat in hand");
			for (const char* O : { "order:attack", "order:under", "order:dive", "order:deep", "order:surface", "order:evade", "order:gun", "order:leave", "order:free" }) CHECK(Find(P, O) != nullptr);
			// (her captain fights her already: that one cannot be pressed, and its tip says why)
			CHECK(Find(P, "order:free")->bOff);
			CHECK(Says(P, "her captain's own"));
		}
		CHECK(Click(S, "order:free") && S.D.TakeOrders().empty());
		CHECK(Says(S.Look(0.0), "Her captain fights her already."));
		Sent.clear();
		CHECK(Click(S, "order:dive") && Hand(S, R, &Sent) == 1);
		CHECK(Sent.size() == 1 && Sent[0] == "{\"do\":\"convoy:dive\",\"units\":[" + std::to_string(Boat) + "]}");
		S.Frame(R, 0.25);
		CHECK(!S.Last["convoy"]["pieces"][std::to_string(Boat)]["order"].Str("").empty());
		CHECK(!Find(S.Look(0.0), "order:free")->bOff);
		// An order that needs a ship waits for the click; Esc drops it, then the boat.
		CHECK(Click(S, "order:gun") || true);
		if (!Find(S.Look(0.0), "order:gun")->bOff)
		{
			CHECK(S.D.TakeOrders().empty());
			CHECK(S.Look(0.0).Pointer == 2);
			CHECK(Says(S.Look(0.0), "Now click a ship of the convoy."));
			CHECK(Key(S, "Esc") && S.Look(0.0).Pointer != 2 && S.D.InHand().size() == 1);
		}
		// One that may name a ship is given as pressed, and a ship clicked next names the target.
		Sent.clear();
		CHECK(Click(S, "order:attack") && Hand(S, R, &Sent) == 1);
		CHECK(Sent.size() == 1 && Sent[0] == "{\"do\":\"convoy:attack\",\"under\":false,\"units\":[" + std::to_string(Boat) + "]}");
		CHECK(Says(S.Look(0.0), "Order given."));
		{
			const std::vector<std::string> Aims = Named(S.Look(0.0), "aim:");
			CHECK(!Aims.empty());
			if (!Aims.empty())
			{
				CHECK(Click(S, Aims[Aims.size() / 2]) && Hand(S, R, &Sent) == 1);
				CHECK(Sent.back() == "{\"do\":\"convoy:attack\",\"under\":false,\"units\":[" + std::to_string(Boat) + "],\"target\":" + Aims[Aims.size() / 2].substr(4) + "}");
				CHECK(!Says(S.Look(0.0), "Order given."));
			}
		}
		// The right button on a ship of the convoy: attack her, her own depth kept.
		{
			const std::vector<const Json*> Ships = Pieces(S, false, "mv");
			double U = 0.0, V = 0.0, Deep = 0.0;
			bool bDone = false;
			for (const Json* Q : Ships)
			{
				if (bDone || !S.Cam.On((*Q)["x"].Num(), (*Q)["y"].Num(), 0.0, U, V, Deep) || U < 0.3 || U > 0.7 || V < 0.2 || V > 0.7) continue;
				CHECK(S.D.Down(1, U * S.Wide(), V * S.High(), false, false));
				S.D.Up(1, U * S.Wide(), V * S.High());
				Sent.clear();
				CHECK(Hand(S, R, &Sent) == 1 && Starts(Sent.empty() ? std::string() : Sent[0], "{\"do\":\"convoy:attack\",\"units\":["));
				bDone = true;
			}
			CHECK(bDone);
		}
		CHECK(Key(S, "Tab") && S.D.InHand().size() == 1);
		double Lx = 0.0, Ly = 0.0;
		CHECK(Key(S, "Esc") && S.D.InHand().empty());
		CHECK(!Key(S, "Esc"));
		(void)Lx;
		(void)Ly;

		// With no picture given (the camera is under water): nothing on the sea, the cards still work.
		S.bLens = false;
		{
			const Sheet& P = S.Look(0.0);
			Page(P, "no lens");
			CHECK(Named(P, "aim:", false).empty());
			int OnSea = 0;
			for (const Item& I : P.Items) OnSea += I.Layer < 10;
			CHECK(OnSea == 0);
			CHECK(Click(S, Card) && S.D.InHand().size() == 1);
		}
		S.bLens = true;

		// The night handed to the staff: asked first.
		CHECK(Click(S, "hand") && S.D.TakeOrders().empty());
		CHECK(Says(S.Look(0.0), "Hand the rest of the night to your staff?"));
		Page(S.Look(0.0), "asks");
		CHECK(Click(S, "no") && !Says(S.Look(0.0), "Hand the rest of the night"));
		CHECK(Click(S, "hand") && Click(S, "yes"));
		Sent.clear();
		CHECK(Hand(S, R, &Sent) == 1 && Sent[0] == "{\"do\":\"dice\"}");
		S.Frame(R, 0.25);
		CHECK(S.Last["convoy"]["end"].Str("") != "run");
		if (S.Last["convoy"]["end"].Str("") == "hand")
		{
			const Sheet& P = S.Look(0.0);
			Page(P, "handed");
			CHECK(!S.Last["convoy"]["endWords"].Str("").empty() && Says(P, S.Last["convoy"]["endWords"].Str("").substr(0, 12)));
			// (nothing more can be ordered)
			CHECK(!S.D.Press("plan:pack:will") && !S.D.Press("order:dive"));
		}
		CHECK(Till(S, R, [&] { return S.D.Closing() && !S.D.Over(); }, 4000));
		{
			const Sheet& P = S.Look(0.0);
			Page(P, "after");
			CHECK(Find(P, "continue") != nullptr);
			CHECK(S.D.Speed() == 0.0);
			CHECK(!S.D.Closed());
			for (const auto& Wh : { std::pair{ 1280.0, 720.0 }, std::pair{ 2560.0, 1664.0 }, std::pair{ 1024.0, 768.0 } })
			{
				S.Window(Wh.first, Wh.second);
				Page(S.Look(0.0), "after");
			}
		}
		CHECK(Key(S, "Enter"));
		CHECK(S.D.Closed());
		CHECK(!S.D.Press("continue"));
		std::printf("hands, the pack: %d orders taken by the rules\n", S.Orders);
	}

	void HandsEscorts(const std::string& Script)
	{
		Rules R(Script, 1, 7, false);
		Scene S;
		S.Open(R.Opened);
		CHECK(S.D.Side() == 1);
		CHECK(Says(S.Look(0.0), "YOU COMMAND THE ESCORTS"));
		CHECK(Key(S, "Enter") && !S.D.Waiting());
		CHECK(Key(S, "4"));
		S.Frame(R, 0.25);
		std::vector<std::string> Sent;
		{
			const Sheet& P = S.Look(0.0);
			Page(P, "escorts");
			CHECK(Find(P, "plan:screen:close") && Find(P, "plan:screen:balanced") && Find(P, "plan:screen:hard"));
			// (each escort's card along the foot, and its name over the sea where the picture shows it)
			const std::vector<std::string> Picks = Named(P, "pick:");
			CHECK(std::set<std::string>(Picks.begin(), Picks.end()).size() == 6);
		}
		CHECK(Click(S, "plan:screen:hard") && Hand(S, R, &Sent) == 1 && Sent[0] == "{\"do\":\"convoy:plan\",\"screen\":\"hard\"}");
		const int Escort = Pieces(S, true, "dd")[0]->operator[]("id").Int(-1), Second = Pieces(S, true, "dd")[1]->operator[]("id").Int(-1);
		CHECK(Click(S, "pick:" + std::to_string(Escort)));
		// (with Shift: one more in hand, and off again)
		CHECK(Click(S, "pick:" + std::to_string(Second), 0, true) && S.D.InHand() == (std::vector<int>{ Escort, Second }));
		CHECK(Says(S.Look(0.0), "2 escorts in hand"));
		Page(S.Look(0.0), "two escorts");
		CHECK(Click(S, "pick:" + std::to_string(Second), 0, true) && S.D.InHand() == std::vector<int>{ Escort });
		// An order that needs a place on the sea.
		CHECK(Click(S, "order:move") && S.D.TakeOrders().empty() && S.Look(0.0).Pointer == 2);
		CHECK(Says(S.Look(0.0), "Now click a place on the sea."));
		CHECK(S.D.Down(0, S.Wide() * 0.5, S.High() * 0.55, false, false));
		S.D.Up(0, S.Wide() * 0.5, S.High() * 0.55);
		Sent.clear();
		CHECK(Hand(S, R, &Sent) == 1 && Starts(Sent[0], "{\"do\":\"move\",\"units\":[" + std::to_string(Escort) + "],\"x\":"));
		S.Frame(R, 0.25);
		CHECK(!S.Last["convoy"]["pieces"][std::to_string(Escort)]["order"].Str("").empty());
		// The right button on the open sea: go there.
		CHECK(S.D.Down(1, S.Wide() * 0.45, S.High() * 0.5, false, false));
		S.D.Up(1, S.Wide() * 0.45, S.High() * 0.5);
		Sent.clear();
		CHECK(Hand(S, R, &Sent) == 1 && Starts(Sent[0], "{\"do\":\"move\","));
		CHECK(Click(S, "order:starshell") && S.Look(0.0).Pointer == 2);
		CHECK(S.D.Down(1, 700.0, 400.0, false, false) && S.Look(0.0).Pointer != 2);
		S.D.Up(1, 700.0, 400.0);
		CHECK(Click(S, "order:free") && Hand(S, R) == 1);
		// A boat found: the hunt, by pointing at her.
		CHECK(Till(S, R, [&] { return !Pieces(S, false, "ss").empty(); }, 12000));
		if (!Pieces(S, false, "ss").empty())
		{
			const Json& Boat = *Pieces(S, false, "ss")[0];
			S.bFollow = false;
			S.Cam.Over(Boat["x"].Num(), Boat["y"].Num(), 0.0, 4000.0, 1800.0, 22.0);
			if (S.D.InHand().empty()) Key(S, "Tab");
			S.Cam.Over(Boat["x"].Num(), Boat["y"].Num(), 0.0, 4000.0, 1800.0, 22.0);
			Page(S.Look(0.0), "a boat found");
			CHECK(Click(S, "order:hunt") && S.Look(0.0).Pointer == 2);
			CHECK(Says(S.Look(0.0), "Now click a boat"));
			const std::string Aim = "aim:" + std::to_string(Boat["id"].Int(-1));
			CHECK(Find(S.Look(0.0), Aim) != nullptr);
			Sent.clear();
			CHECK(Click(S, Aim) && Hand(S, R, &Sent) == 1 && Starts(Sent.empty() ? std::string() : Sent[0], "{\"do\":\"convoy:hunt\",\"units\":["));
			S.bFollow = true;
		}
		// To the very end at four times the clock: dawn, the staff's count, the card.
		CHECK(Key(S, "Esc") || true);
		std::set<std::string> Ends;
		CHECK(Till(S, R, [&] { Ends.insert(S.Last["convoy"]["end"].Str("")); return S.D.Closing() && !S.D.Over(); }, 30000));
		CHECK(Ends.count("run") && Ends.count("over"));
		Page(S.Look(0.0), "after, escorts");
		CHECK(Click(S, "continue") && S.D.Closed());
		std::printf("hands, the escorts: %d orders taken by the rules, %d refused, %d pictures\n", S.Orders, S.Refused, S.Ticks);
	}

	// ---- Whole nights by a hand that only clicks and presses keys -------------------------------------------------------

	int Play(const std::string& Script, int Night, int Seed, bool bPack, double Pw, double Ph, bool bAnything)
	{
		Rules R(Script, Night, Seed, bPack);
		Scene S;
		S.Window(Pw, Ph);
		S.Open(R.Opened);
		std::mt19937 Rng(static_cast<unsigned>(Seed * 7919 + Night * 31 + (bPack ? 1 : 0)));
		auto Roll = [&Rng](int N) { return static_cast<int>(Rng() % static_cast<unsigned>(std::max(1, N))); };
		const char* Keys[] = { "Space", "Enter", "Esc", "Tab", "1", "2", "4", "U", "X", "Left" };
		const std::pair<double, double> Sizes[] = { { 1440, 900 }, { 1280, 720 }, { 1920, 1080 }, { 2560, 1664 }, { 1024, 768 }, { 3024, 1964 } };
		int Frames = 0, Given = 0;
		const int Most = bAnything ? 5000 : 40000;
		if (!bAnything) { Click(S, "begin"); Key(S, "4"); }
		for (; Frames < Most && !S.D.Closed(); ++Frames)
		{
			const Sheet& P = S.Frame(R, 0.25);
			if (bAnything || Frames % 10 == 0) Page(P, bAnything ? "fuzz" : "play");
			if (bAnything)
			{
				const int What = Roll(100);
				if (What < 34 && !P.Spots.empty())
				{
					// (the staff is not handed the night too early by a blind hand, or little of the desk is tried)
					const SeaAdmiral::Spot& At = P.Spots[static_cast<size_t>(Roll(static_cast<int>(P.Spots.size())))];
					const std::string Name = P.Book->Text(At.Name);
					if ((Name == "yes" || Name == "hand") && Frames < 1500 + Seed % 3 * 1200) continue;
					const double X = At.X + At.W * (0.1 + 0.8 * Roll(100) / 100.0), Y = At.Y + At.H * (0.1 + 0.8 * Roll(100) / 100.0);
					const int Button = Roll(5) == 0 ? 1 : 0;
					S.D.Move(X, Y);
					S.D.Down(Button, X, Y, Roll(4) == 0, false);
					S.D.Up(Button, X, Y);
				}
				else if (What < 52)
				{
					const double X = S.Wide() * (Roll(120) - 10) / 100.0, Y = S.High() * (Roll(120) - 10) / 100.0;
					const int Button = Roll(3);
					S.D.Down(Button, X, Y, Roll(4) == 0, Roll(9) == 0);
					if (Roll(5)) S.D.Up(Button, X, Y);
				}
				else if (What < 68) S.D.Key(Keys[Roll(10)], Roll(6) != 0, Roll(5) == 0, Roll(12) == 0, Roll(9) == 0);
				else if (What < 78) S.D.Move(S.Wide() * Roll(100) / 100.0, S.High() * Roll(100) / 100.0);
				else if (What < 80) S.D.Leave();
				else if (What < 83) S.D.Wheel(S.Wide() * Roll(100) / 100.0, S.High() * Roll(100) / 100.0, Roll(3) - 1.0);
				else if (What < 85) { const auto& Wh = Sizes[Roll(6)]; S.Window(Wh.first, Wh.second); }
				else if (What < 87) S.bLens = Roll(3) != 0;
				else if (What < 89) S.D.Press(Roll(2) ? "none" : "next");
				continue;
			}
			// The eager hand: his own plan at once, then every so often a boat or an escort taken in hand and given an order
			// its buttons offer; where the order wants a ship, a boat or a place, he clicks one.
			if (S.D.Closing()) { if (Find(P, "continue")) Click(S, "continue"); continue; }
			if (Frames == 2) Given += Click(S, bPack ? "plan:pack:together" : "plan:screen:hard");
			if (Frames == 6 && bPack) Given += Click(S, "plan:depth:captain");
			if (Find(P, "go") && !Find(P, "go")->bOff && Roll(8) == 0) Given += Click(S, "go");
			if (Frames % 24 != 12) continue;
			Key(S, "Tab");
			const std::vector<std::string> Can = Named(S.Look(0.0), "order:");
			if (Can.empty()) continue;
			const std::string Order = Can[static_cast<size_t>(Roll(static_cast<int>(Can.size())))];
			// (he never sends a boat home or hands a piece back at once: the night is to be fought)
			if (Order == "order:leave") continue;
			if (!Click(S, Order)) continue;
			++Given;
			if (S.Look(0.0).Pointer == 2)
			{
				const std::vector<std::string> Aims = Named(S.Look(0.0), "aim:");
				if (!Aims.empty()) Click(S, Aims[static_cast<size_t>(Roll(static_cast<int>(Aims.size())))]);
				else
				{
					const double X = S.Wide() * (30 + Roll(40)) / 100.0, Y = S.High() * (35 + Roll(30)) / 100.0;
					S.D.Down(0, X, Y, false, false);
					S.D.Up(0, X, Y);
				}
				Key(S, "Esc");
			}
			Key(S, "Esc");
		}
		if (!S.D.Closed())
		{
			// (the blind hand's night is ended for it: the staff takes it, and the card is answered)
			if (S.D.Waiting()) S.D.Press("begin");
			for (int K = 0; K < 40000 && !S.D.Closed(); ++K)
			{
				if (S.D.Closing()) { if (!S.D.Over()) S.D.Press("continue"); }
				else if (S.D.Speed() == 0.0) S.D.Press("pause");
				else if (K % 50 == 0 && S.Last["convoy"]["end"].Str("") == "run") { S.D.Press("hand"); S.D.Press("yes"); }
				Page(S.Frame(R, 0.25), "the end");
				++Frames;
			}
		}
		CHECK(S.D.Closed());
		const Json& Sc = S.Last["convoy"]["score"];
		std::printf("%s night %d seed %d as %s at %.0f x %.0f: %d pictures (%.1f minutes at four times the clock), %d orders, %d refused, sunk %d of %d, boats lost %d of %d, escorts lost %d of %d%s\n",
			bAnything ? "fuzz" : "play", Night, Seed, bPack ? "the pack" : "the escorts", Pw, Ph, Frames, Frames * 0.25 / 60.0, S.Orders, S.Refused, Sc["sunk"].Int(), Sc["ships"].Int(), Sc["boatsLost"].Int(), Sc["boats"].Int(),
			Sc["escortsLost"].Int(), Sc["escorts"].Int(), S.LastRefused.empty() ? "" : (" (last refused: " + S.LastRefused + ": " + S.LastWhy + ")").c_str());
		// (what the desk offers, the rules take: an order from a button that could be pressed is never refused as it stands.
		// One that names a ship or a place can be: only the rules know a gun's reach, and they say why on his page.)
		if (!bAnything) { CHECK(S.RefusedPlain == 0); CHECK(S.Refused == 0 || !S.LastWhy.empty()); CHECK(Given > 10); }
		return Fails;
	}

	// ---- Broken answers of the rules ---------------------------------------------------------------------------------------

	void Spoil(Json& J, std::mt19937& Rng, int Depth = 0)
	{
		const unsigned Pick = Rng() % 100;
		const bool bHere = Pick < 14u + static_cast<unsigned>(Depth) * 6u || (J.Items.empty() && J.Values.empty());
		if (bHere)
		{
			switch (Rng() % 9)
			{
			case 0: J = Json(); break;
			case 1: J = Json(); J.Kind = Json::Type::Number; J.Value = (Rng() % 5 == 0) ? 1e300 : static_cast<double>(static_cast<int>(Rng() % 2001) - 1000); break;
			case 2: J = Json(); J.Kind = Json::Type::String; J.Text = Rng() % 2 ? "" : std::string(Rng() % 400, 'W'); break;
			case 3: J = Json(); J.Kind = Json::Type::Bool; J.Flag = Rng() % 2; break;
			case 4: J = Json(); J.Kind = Json::Type::Array; break;
			case 5: J = Json(); J.Kind = Json::Type::Object; break;
			case 6: if (!J.Items.empty()) J.Items.resize(Rng() % J.Items.size()); break;
			case 7: if (!J.Items.empty()) { const Json Copy = J.Items[Rng() % J.Items.size()]; for (int K = 0; K < 60; ++K) J.Items.push_back(Copy); } break;
			default: if (!J.Values.empty()) { const size_t At = Rng() % J.Values.size(); J.Keys.erase(J.Keys.begin() + static_cast<std::ptrdiff_t>(At)); J.Values.erase(J.Values.begin() + static_cast<std::ptrdiff_t>(At)); } break;
			}
			return;
		}
		if (!J.Items.empty()) Spoil(J.Items[Rng() % J.Items.size()], Rng, Depth + 1);
		else Spoil(J.Values[Rng() % J.Values.size()], Rng, Depth + 1);
	}

	void Junk(const std::string& Script, int Rounds, int Seed)
	{
		std::vector<Json> Views;
		Json Opened, End;
		{
			Rules R(Script, 0, 3, true);
			Opened = R.Opened;
			R.Ask("{\"speed\":4}");
			R.Ask("{\"order\":{\"do\":\"convoy:plan\",\"pack\":\"will\"}}");
			for (int K = 0; K < 3000; ++K)
			{
				Json V = R.Ask("{\"tick\":0.25}");
				const bool bOver = !V["over"].IsNull();
				if (K % 150 == 20 || V["events"].Count() > 2 || bOver) Views.push_back(V);
				if (K == 1500) R.Ask("{\"order\":{\"do\":\"dice\"}}");
				if (bOver) { End = R.Ask("{\"end\":1}"); break; }
			}
		}
		CHECK(!Views.empty() && End["after"].IsObject());
		std::mt19937 Rng(static_cast<unsigned>(Seed));
		const char* Buttons[] = { "begin", "pause", "speed:2", "plan:pack:together", "go", "staff", "hand", "yes", "no", "next", "none", "order:dive", "order:attack", "order:gun", "aim:3", "pick:51", "also:52", "continue", "order:", "plan::", "pick:x", "" };
		for (int Round = 0; Round < Rounds; ++Round)
		{
			Scene S;
			Json Open = Opened;
			const int Spoils = static_cast<int>(Rng() % 4);
			for (int K = 0; K < Spoils; ++K) Spoil(Open, Rng);
			S.Window(Rng() % 2 ? 1440.0 : 1024.0, Rng() % 2 ? 900.0 : 768.0);
			S.Open(Open);
			S.Look(0.1);
			for (int Step = 0; Step < 14; ++Step)
			{
				Json V = Views[Rng() % Views.size()];
				const int More = static_cast<int>(Rng() % 3);
				for (int K = 0; K < More; ++K) Spoil(V, Rng);
				S.Give(V);
				const Sheet& P = S.Look(0.1);
				// (whatever the rules sent, the page is a page: its layers in order, its points in the list, its numbers numbers)
				int Layer = 0;
				for (const Item& I : P.Items)
				{
					CHECK(I.Layer >= Layer);
					Layer = I.Layer;
					CHECK(std::isfinite(I.X + I.Y + I.W + I.H));
					CHECK(I.What != Shape::Words || (I.Word >= 0 && static_cast<size_t>(I.Word) < P.Book->Size()));
					CHECK((I.What != Shape::Line && I.What != Shape::Triangle) || (I.First >= 0 && static_cast<size_t>(I.First + I.Count) <= P.Points.size()));
				}
				S.D.Press(Buttons[Rng() % 22]);
				if (!P.Spots.empty())
				{
					const SeaAdmiral::Spot& At = P.Spots[Rng() % P.Spots.size()];
					S.D.Move(At.X + 2.0, At.Y + 2.0);
					S.D.Down(static_cast<int>(Rng() % 2), At.X + 2.0, At.Y + 2.0, Rng() % 3 == 0, false);
					S.D.Up(0, At.X + 2.0, At.Y + 2.0);
				}
				for (const std::string& O : S.D.TakeOrders())
				{
					// (and every order it makes of them is still JSON)
					Json Back;
					std::string Why;
					CHECK(AirFeed::Parse(O, Back, Why) && Back.IsObject());
					S.D.Answered(Rng() % 2);
				}
				double To = 0.0;
				S.D.TakeSpeed(To);
				if (Step == 10)
				{
					Json E = End;
					if (Rng() % 2) Spoil(E, Rng);
					if (Rng() % 5 == 0) S.D.Failed();
					else S.D.Ended(E);
				}
			}
		}
		std::printf("junk: %d rounds of broken answers, no fault\n", Rounds);
	}
}

int main(int Argc, char** Argv)
{
	try
	{
		const std::string Mode = Argc > 1 ? Argv[1] : "";
		if (Mode == "hands" && Argc > 2) { HandsPack(Argv[2]); HandsEscorts(Argv[2]); }
		else if ((Mode == "play" || Mode == "fuzz") && Argc > 5)
			Play(Argv[2], std::atoi(Argv[3]), std::atoi(Argv[4]), std::strcmp(Argv[5], "def") != 0, Argc > 7 ? std::atof(Argv[6]) : 1440.0, Argc > 7 ? std::atof(Argv[7]) : 900.0, Mode == "fuzz");
		else if (Mode == "junk" && Argc > 4) Junk(Argv[2], std::atoi(Argv[3]), std::atoi(Argv[4]));
		else { std::puts("usage: convoy_desk_test hands|play|fuzz|junk ..."); return 2; }
	}
	catch (const std::exception& E)
	{
		std::printf("FAIL: %s\n", E.what());
		return 1;
	}
	if (Fails) std::printf("%d failed\n", Fails);
	return Fails ? 1 : 0;
}
