// All of his fighters with one key (Battle/AirHand), held one by one: Tools/air_screen/all_fighters.sh runs it.

#include "Battle/AirHand.h"

#include <cstdio>
#include <string>

using namespace AirHand;

namespace
{
	int Failures = 0;

	void Check(bool bRight, const std::string& What)
	{
		if (bRight) return;
		++Failures;
		std::printf("FAIL %s\n", What.c_str());
	}

	AirShow::Group One(int Id, int Side, bool bFighter, const std::string& Job, AirShow::Act Doing = AirShow::Act::March)
	{
		AirShow::Group G;
		G.Id = Id;
		G.Side = Side;
		G.bFighter = bFighter;
		G.Job = Job;
		G.State = "steady";
		G.Figures = 12;
		G.Doing = Doing;
		return G;
	}

	using Sky = std::map<int, AirShow::Group>;
	using Ids = std::vector<int>;
}

int main()
{
	// ---- Whom it takes: his fighters that would take an order. ----
	Sky S = { { 1, One(1, 0, true, "escort") }, { 2, One(2, 0, false, "route") }, { 3, One(3, 0, true, "hunt", AirShow::Act::Fight) },
		{ 4, One(4, 0, true, "home") }, { 5, One(5, 0, true, "wait") }, { 6, One(6, 0, true, "escort", AirShow::Act::Rout) },
		{ 7, One(7, 0, true, "strafe") }, { 8, One(8, 1, true, "intercept") }, { 9, One(9, 0, true, "escort") }, { 10, One(10, 0, true, "patrol") } };
	S[9].Figures = 0;
	S[10].Engaged = 8;
	Check(Fighters(S, 0, false) == Ids({ 1, 3, 10 }), "the bombers, the enemy, the gone, the broken, those on the ground, going home or down on the road are not taken");
	Check(Fighters(S, 0, true) == Ids({ 1 }), "one in a fight, or with an enemy on it, is not free");
	Check(Fighters(S, 1, false) == Ids({ 8 }), "the defender's are his own");

	// ---- The key: all, then the free ones, then all again. ----
	Check(Next(S, 0, {}) == Ids({ 1, 3, 10 }), "with nothing in hand it takes all");
	Check(Next(S, 0, { 2 }) == Ids({ 1, 3, 10 }), "with another in hand it takes all");
	Check(Next(S, 0, { 10, 1, 3 }) == Ids({ 1 }), "pressed again it takes the free ones, in whatever order they were taken");
	Check(Next(S, 0, { 1 }) == Ids({ 1, 3, 10 }), "and again all");
	Check(Says(S, 0, { 1, 3, 10 }) == "All your fighters. Press 0 again for the 1 not in a fight.", "it says what the next press takes: " + Says(S, 0, { 1, 3, 10 }));
	Check(Says(S, 0, { 1 }) == "The one squadron not in a fight.", "and what it took: " + Says(S, 0, { 1 }));

	// ---- Where they are all alike there is nothing more to say or to take. ----
	S[1].Doing = AirShow::Act::Fight;
	Check(Next(S, 0, { 1, 3, 10 }) == Ids({ 1, 3, 10 }) && Says(S, 0, { 1, 3, 10 }).empty(), "all of them in a fight: they stay in hand");
	for (int Id : { 1, 3, 10 })
	{
		S[Id].Doing = AirShow::Act::March;
		S[Id].Engaged = -1;
	}
	Check(Next(S, 0, { 1, 3, 10 }) == Ids({ 1, 3, 10 }) && Says(S, 0, { 1, 3, 10 }).empty(), "none of them in a fight: the same");
	S[3].Doing = AirShow::Act::Fight;
	Check(Says(S, 0, { 1, 3, 10 }) == "All your fighters. Press 0 again for the 2 not in a fight.", "two free: " + Says(S, 0, { 1, 3, 10 }));

	// ---- Out of ammunition: on the way home to rearm, no order turns it back, and the screen says so in place of orders. ----
	S[4].Ammo = 0.0;
	Check(SpentSays(S, 0, { 4 }, true) == "Out of ammunition: it flies home to rearm. Press 0 for those who can still fight.", "one spent: " + SpentSays(S, 0, { 4 }, true));
	Check(SpentSays(S, 0, { 4 }, false) == "Out of ammunition: it flies home to rearm.", "without the key 0 it is not named");
	Check(SpentSays(S, 0, { 4, 1 }, true).empty() && SpentSays(S, 0, {}, true).empty(), "with another in hand, or none, the orders stand");
	S[4].Ammo = 0.4;
	Check(SpentSays(S, 0, { 4 }, true).empty(), "sent home with rounds left it can be called back");
	S[4].Ammo = 0.0;
	S[1].Ammo = 0.0;
	Check(SpentSays(S, 0, { 1 }, true).empty(), "still in the fight: not yet");
	Check(SpentSays({ { 4, S[4] } }, 0, { 4 }, true) == "Out of ammunition: it flies home to rearm.", "nobody left to press 0 for");

	// ---- Nobody left. ----
	Check(Next({}, 0, { 4 }).empty() && Says({}, 0, {}) == "None of your fighter squadrons can take an order now.", "nobody left to take");

	std::printf(Failures == 0 ? "all of it as it should be\n" : "%d failed\n", Failures);
	return Failures == 0 ? 0 : 1;
}
