#pragma once
// The air battle's moments (release 2, the row flyNextMoment; Brian, 24 December 2026 12:37Z: "making sure the gameplay
// during the battles is easy and fun yet realistic like I'm watching a World War II movie"): the key N of the land battle,
// in the air. A big raid is a sky of dots, and what decides it happens out of the picture: in the raid on the Rhineland
// that the Mac flew on 25 December, eight of his ten fighter squadrons were on one beaten enemy formation while three
// fresh ones, a hundred fighters, came round at his bombers and nobody was in their way. Nothing on the screen said so.
//
// So a plate under the top band says the thing that matters most now, and N takes the eye there. Like the officer beside
// the table with the raid on it, who taps the one marker the general has not looked at.
//
// And where the fight is won early there is nothing to see at all: with that same raid's defenders beaten, it flew on for five
// and a half real minutes at x1 with nobody fighting, and four and a half over Oahu. There the plate says ALL QUIET, as the
// land battle's does, and N passes the stretch over in the blink that leads from the opening film into the fight
// (AirDesk::TimeCut). CalmFor says how long nothing can happen, at the least, so that no fight is ever passed over. It ends
// where the target's guns open too, for that is a thing to see; N again passes the flak over, as far as the bomb run, and
// once more the run itself, as far as the bomb doors (at x1 the run is a minute and a quarter of the same formation under
// the same flak, and nothing was offered there: the air battle tester, 26 December 2026).
//
// By night (the row flyNight) the first fighter comes late, often only over the target: from the red target flares to him
// there were six and a half real minutes at x1, the circle for the green among them. So there the quiet counts from the
// target's lights on (AirDesk::Desk::AtTheLights), and it ends before the green flares fall (FlaresIn), for he is to see that.
//
// It tells only what his side sees (the show holds nothing else), gives no order and leaves the hand as it is. No engine
// code: Tools/air_screen/moments.sh builds and tries it anywhere.

#include "Battle/AirShow.h"

#include <map>
#include <string>
#include <vector>

namespace AirMoments
{
	/** What there is to go to, the weightiest first. */
	enum class Kind
	{
		/** Enemy fighters are firing at his bombers. */
		AtBombers,
		/** The enemy's bombers are on their bomb run (he defends). */
		TheirRun,
		/** Enemy fighters come at his bombers, near, and none of his fighters is on them. */
		Coming,
		/** The enemy's bombers fly in, none of his fighters is on them or making for them, and one of his is free (he
		 * defends). */
		Loose,
		/** One of his squadrons wavers. */
		Wavering,
		/** His bombers are on their bomb run. */
		OurRun,
		/** The hardest of his fights: the plate does not tell of it, but N finds it when nothing else is there. */
		Fight
	};

	struct Moment
	{
		Kind What = Kind::Fight;
		/** The squadron the eye goes to, his or the enemy's. */
		int Group = -1;
		/** How many squadrons it tells of, and the enemy's aircraft in them where it tells of theirs. */
		int Count = 1;
		int Planes = 0;
		/** It asks for something of his. */
		bool bTrouble = false;
	};

	/** Enemy fighters this near his bombers are coming at them (metres): some 20 battle seconds before they fire. */
	constexpr double NearM = 25000.0;
	/** The defender's own word that nobody goes for a raider ("NO ONE IS ATTACKING THEM") waits until it is this near to a
	 * fighter of his that is free, or to its target: before that his squadrons are still on their way to all of them. */
	constexpr double LooseM = 40000.0;

	/** Whether most of a bomber squadron have let their bombs go: the rules keep it flying in until it leaves the board. */
	bool BombsGone(const std::vector<AirShow::PlaneOut>& Planes, int Id);

	struct Field;

	/** All there is now, the weightiest first. Side is his (0 the raider, 1 the defender). Target: for a raid on a
	 * town: the views tell of a bomb run only for dive bombers, torpedo bombers and strikes on ships (Group::Run), so that a
	 * defender was never told that the enemy's level bombers were on theirs. */
	std::vector<Moment> Now(const std::map<int, AirShow::Group>& Groups, const std::vector<AirShow::PlaneOut>& Planes, int Side, const Field* Target = nullptr);

	/** The plate's words, in capitals; Name the squadron's, short, for those that tell of one of his. Aircraft in tens, as
	 * the plotters told them ("30+"), so that the words stand still while they fall. */
	std::string Says(const Moment& M, const std::string& Name);

	/** The raid's target, its middle, its ring and its guns' (metres), and the air seconds in a battle second: the board's. */
	struct Field
	{
		double X = 50000.0, Y = 70000.0, Ring = 6000.0, Guns = 12000.0, Scale = 2.0;
		/** (A raid by night) Battle seconds until the next target flares fall (FlaresIn); -1: none to come that is known. */
		double Flares = -1.0;
		/** (By night) How far up the board the red and the green target flares lie (metres; -1: not down), and whether the
		 * green are the nearer to the target: a run is counted from the flares a formation goes for (AirShow::Show::NightRun). */
		double RedY = -1.0, GreenY = -1.0;
		bool bGreenBetter = false;
		/** The flares down (AirShow::Show::Markers). */
		void Mark(const std::vector<AirShow::Show::Marker>& Down);
	};

	/** The run of a level bomber formation over the target's ring, as the show flies it (air seconds): 45 to its bombs, the
	 * doors open 10 before that (AirShow::BayLead). */
	constexpr double RunS = 45.0, DoorsS = RunS - 10.0;

	/** How many battle seconds a level bomber formation has flown inside the target's ring, by its course and pace; -1: it is
	 * outside. */
	double InRing(const AirShow::Group& G, const Field& At);

	/** The first of the raid's level bombers are inside the target's ring with their bombs aboard. */
	bool OnRun(const std::map<int, AirShow::Group>& Groups, const std::vector<AirShow::PlaneOut>& Planes, const Field& At);

	/** The rules' fastest (book.ts SKY, metres an air second) and the distance at which two groups are at each other. */
	constexpr double FighterMs = 120.0, BomberMs = 85.0, MeetM = 3000.0;

	/** The rules' night (data/battle/air-night.json): the green target flares fall this long after the red (air seconds), and
	 * the circle a formation flies that waits for them (metres round). */
	constexpr double GreenAfter = 120.0, CircleM = 2.0 * 3.14159265358979 * 1200.0;

	/** A raid by night: battle seconds until the green target flares fall. RedAt: when the red fell (-1 not yet: they fall as
	 * the first bombers come under the guns, where a quiet stretch ends anyway); GreenAt: when the green do, where it is known
	 * (the views run a second ahead of the picture), -1 where not. -1: not known, or none to come. */
	double FlaresIn(double RedAt, double GreenAt, double Battle, double Scale);
	/** They are to come (Flares, by FlaresIn), and every bomber formation still on its way in waits for them: they come before the target. */
	bool GreenNext(const std::map<int, AirShow::Group>& Groups, double Flares);

	/**
	 * For how many battle seconds nothing can happen, at the least. None while anybody fights or a bomb run is on; else the
	 * soonest that a fighter which presses could be at an enemy, both flying straight at each other as fast as they can, or
	 * that a bomber with its bombs aboard could be under the target's guns, and once one is, at the target's ring, and once
	 * one is there, that the first open their bomb doors. (Each is a thing to see the first time: of a stream of twenty
	 * formations the others come to the guns and the ring one after another.) CalmMost where none of it can be. One that circles for the green flares (Group::Dark) cannot bomb until it has been round; and
	 * no stretch goes on over the fall of the next flares (Field::Flares). (Whether a target has guns at all the board does
	 * not say: where it has none, the stretch ends at their ring all the same, and N passes the rest from a kilometre inside it.)
	 */
	double CalmFor(const std::map<int, AirShow::Group>& Groups, const std::vector<AirShow::PlaneOut>& Planes, const Field& At);

	/** Whether the target's guns are at any bomber that is still flying in. */
	bool UnderFlak(const std::map<int, AirShow::Group>& Groups);

	/** A quiet stretch is offered from so many battle seconds of it on (at x1 one is four real seconds), and given back with
	 * so many left, for he is to see what comes and have time for a word. */
	constexpr double CalmMost = 600.0, CalmWorth = 9.0, CalmLeft = 2.5;

	/** What he has been told and shown. */
	class Book
	{
	public:
		/** Every frame: what there is at a battle time, and the squadron his eye follows (-1 none). */
		void Read(std::vector<Moment> There, double Battle, int Watched);
		/** The one to offer: the weightiest he has not been to of late. Null where there is none. */
		const Moment* Offered() const { return Offer >= 0 ? &All[static_cast<size_t>(Offer)] : nullptr; }
		/** N: the squadron to go to; where nothing is offered, the next of all there is, round and round. -1 none. */
		int Take(double Battle);
		/** Every frame, after Read: for how long nothing can happen (CalmFor; 0 where the clock may not be moved), and whether
		 * the guns are at the bombers (UnderFlak). By night too: bNight, and whether the green flares come next (GreenNext).
		 * bRun: the first are on their bomb run (OnRun). */
		void Rest(double Calm, bool bFlak, double Battle, bool bNight = false, bool bGreen = false, bool bRun = false);
		/** All is quiet, and has been long enough to say so: N passes it over, where nothing is offered to go to. */
		bool Quiet() const { return bQuiet && Offer < 0; }
		/** The plate's words then. */
		const char* QuietSays() const;
		/** Quiet but for the target's guns. */
		bool OnlyFlak() const { return bGuns; }
		void Clear() { *this = Book(); }

		/** One he has been to is told again after this many battle seconds, if it still stands; one told of stays told for at
		 * least so many, so that the plate can be read. */
		static constexpr double Again = 40.0, Stays = 2.0;
		/** All quiet is said after so many battle seconds of it, and no longer with so many fewer than CalmWorth left. */
		static constexpr double QuietIn = 0.5, QuietOut = 3.0;

	private:
		struct Been
		{
			double At = 0.0;
			int Count = 0;
		};
		std::vector<Moment> All;
		int Offer = -1;
		double OfferedAt = -1.0e9;
		Moment Last;
		std::map<std::pair<int, int>, Been> Seen;
		std::pair<int, int> Went{ -1, -1 };
		double QuietFrom = -1.0;
		bool bQuiet = false, bGuns = false, bDark = false, bToGreen = false, bOnRun = false;

		bool IsNews(const Moment& M, double Battle) const;
	};

	/**
	 * The key N that presses itself while he only watches (the row `quietpass`, ScreenRest::QuietPass), where the target's
	 * guns are at the bombers. "Quiet but for the flak" is quiet only to one with orders to give: to one who watches, a
	 * bomber caught in the searchlights and shot out of the sky is what he came for. The air tester flew 186 battles as one
	 * who touches nothing (26 December 2026): by night 70 aircraft fell unseen in the stretches passed over, over the fleets
	 * 77. So by night it never presses itself under fire; a new loss begins the wait anew; and one that falls while it
	 * passes the quiet over gives him the battle back to see it. (N pressed by his own hand goes on: he asked for it.)
	 */
	class ByItself
	{
	public:
		/** Every frame, with what both sides have lost so far: whether this one counts towards pressing it. */
		bool Counts(int LostNow, bool bGuns, bool bNight)
		{
			const bool bNew = LostNow > Lost;
			Lost = LostNow;
			return !bNew && !(bGuns && bNight);
		}
		/** It has pressed itself. */
		void Begins() { From = Lost; }
		/** It is over, or he pressed the key himself. */
		void Ends() { From = -1; }
		/** One has fallen since it pressed itself. */
		bool Breaks(int LostNow) const { return From >= 0 && LostNow > From; }

	private:
		int Lost = 0, From = -1;
	};
}
