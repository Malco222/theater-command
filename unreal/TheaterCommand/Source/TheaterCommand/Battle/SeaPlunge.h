#pragma once

#include "Battle/SeaShow.h"

#include <functional>
#include <map>
#include <vector>

/**
 * When a ship's bow goes into the next sea (release 2, the row "seadrench" over "seagrand"; Battle/SEA-GRAND.md, "Water over
 * the bow"; the owner, 25 December 2026: "Make the waves dynamic hitting the hull", "So it just isn't gliding"). The film camera
 * (SeaDirector) wants to be there two seconds before her stem comes down and throws its sheet of water, and nobody tells it
 * beforehand: the sheet is thrown at the moment she strikes (FleetSpray).
 *
 * So it does as a man would who holds a camera in a boat beside her: he watches her rise and fall a while and knows when she
 * comes down next. Each ship's stem is watched for the last quarter of a minute, a rule is fitted that gives its next height
 * from the last few (her ride is a handful of swells, whoever carries her: the show's own table or the waves that are drawn),
 * and that rule is run on a few seconds. FleetSpray's own BowSea then says at which moment of it she throws, and how high.
 *
 * It only looks. Plain C++, no engine: Tools/sea_director holds its word against the sheets of whole battles.
 */
namespace SeaPlunge
{
	/** The next sheet her bow throws: the battle's time, how high it stands over the water (metres), and how many looks running
	 * have said so (the short seas that carry her now can call up one that never comes: such a word does not last). */
	struct Sheet
	{
		double At = 0.0, Top = 0.0;
		int Said = 0;
	};

	class Watch
	{
	public:
		/** Seconds of the battle between two looks at a stem, how many are kept, how many it takes before it says anything, how many
		 * of them give the next, how many seconds on it looks, and how far apart two looks may put one sheet. */
		static constexpr double Every = 0.25, Ahead = 4.75, Same = 0.6;
		static constexpr size_t Kept = 60, Least = 27, From = 8;
		/** The least height of a sheet, metres, for which she is said to have struck a sea. */
		static constexpr double Hard = 4.0;

		/** Every frame of the film. LongOf: each ship's length as she is drawn. */
		void Take(const SeaShow::Show& Show, double BattleT, const std::function<double(const SeaShow::ShipOut&)>& LongOf);
		/** False: none within Ahead seconds, or she has not been watched for long enough. */
		bool Next(int Key, Sheet& Out) const;
		/** When her bow last went into a sea hard enough to throw one, the battle's time (-1e9: not since she is watched). */
		double Struck(int Key) const;

	private:
		struct Stem
		{
			std::vector<double> Height; // her stem over the water there, metres, every Every seconds, the newest last
			double Was = 0.0;           // at the frame before
			double Seen = -1.0e9;
			bool bNext = false;
			Sheet Will;
			bool bIn = false;           // her bow is in it at this look
			double Struck = -1.0e9;
		};
		void Foretell(Stem& Hers, const SeaShow::ShipOut& Ship, double Long, const SeaShow::Show& Show) const;
		std::map<int, Stem> Stems;
		double LastT = -1.0e9, LookAt = 0.0;
	};
}
