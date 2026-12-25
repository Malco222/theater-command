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
// It tells only what his side sees (the show holds nothing else), gives no order, moves no clock and leaves the hand as it
// is. No engine code: Tools/air_screen/moments.sh builds and tries it anywhere.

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

	/** Whether most of a bomber squadron have let their bombs go: the rules keep it flying in until it leaves the board. */
	bool BombsGone(const std::vector<AirShow::PlaneOut>& Planes, int Id);

	/** All there is now, the weightiest first. Side is his (0 the raider, 1 the defender). */
	std::vector<Moment> Now(const std::map<int, AirShow::Group>& Groups, const std::vector<AirShow::PlaneOut>& Planes, int Side);

	/** The plate's words, in capitals; Name the squadron's, short, for those that tell of one of his. Aircraft in tens, as
	 * the plotters told them ("30+"), so that the words stand still while they fall. */
	std::string Says(const Moment& M, const std::string& Name);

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
		void Clear() { *this = Book(); }

		/** One he has been to is told again after this many battle seconds, if it still stands; one told of stays told for at
		 * least so many, so that the plate can be read. */
		static constexpr double Again = 40.0, Stays = 2.0;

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

		bool IsNews(const Moment& M, double Battle) const;
	};
}
