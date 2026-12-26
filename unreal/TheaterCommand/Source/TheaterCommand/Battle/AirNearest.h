#pragma once

#include <algorithm>
#include <vector>

/**
 * Which of a raid's bombers are drawn close to, where only so many may be at once, and whose own letters are laid next
 * (AIR-SCENE.md item 136).
 *
 * The finer B-17 kept a near shape of her own, 31 to 37 MB of it, so a battle made so many and no more: the first to come
 * near had one for good and every other flew by on her far shape, however near. The new B-17, and every painted type of
 * the finer eight, draws her type's own meshes, so what a near one costs is her draws, and only while she is near: the
 * bound is on how many are near at once, and it goes to the nearest.
 *
 * Engine-free: Tools/air_show/air_nearest_test.cpp.
 */
namespace AirNearest
{
	/** Drawn close to from this far of the eye, and until this far once she is, metres. */
	constexpr double FromM = 300.0, UntilM = 450.0;

	/** Whether she is to be drawn close to, were there room for all. Open: her bay is (her far shape has none, so she stays). */
	constexpr bool Wanted(bool bNear, bool bOpen, double Away) { return Away < (bNear ? UntilM : FromM) || (bNear && bOpen); }

	/** How far off she looks through the eye's lens, metres. Enlarged is 1 through the battle's own 55 degrees and grows as
	 * the lens narrows. A film shot through a long lens shows a bomber 320 m off as large as one at 180 m, but she was still
	 * on her far shape, which has her group's triangle and not the letter on it (the Mac's test flight of 25 December 2026,
	 * the look back at Bremen). LensMost bounds it: past 600 m none is worth her parts' draws. A wider lens changes nothing. */
	constexpr double LensMost = 2.0;
	constexpr double Seen(double Away, double Enlarged) { return Away / std::clamp(Enlarged, 1.0, LensMost); }

	struct Ask
	{
		int Key = 0;
		double Away = 0.0;
		bool bNear = false; // (drawn close to the frame before)
		bool bMade = true;  // (her near shape is hung: it is once she has been near, and stays)
	};

	/** Another takes the place of one drawn close to only where she is nearer than this share of its distance: two as far as
	 * each other would change places every frame. */
	constexpr double Hold = 0.85;

	/** At most this many have theirs hung in one frame, the nearest first: 0.8 ms each on the Mac, and a cut into the middle
	 * of a box asks for two dozen at once. The others' turn comes in the frames after. */
	constexpr int HungAtOnce = 6;

	/** The Most nearest of these, their keys added to Keys. Of is put in order. */
	inline void Take(std::vector<Ask>& Of, int Most, std::vector<int>& Keys)
	{
		const auto As = [](const Ask& A) { return A.bNear ? A.Away * Hold : A.Away; };
		std::sort(Of.begin(), Of.end(), [&As](const Ask& A, const Ask& B) { return As(A) != As(B) ? As(A) < As(B) : A.Key < B.Key; });
		int Hung = 0;
		for (size_t K = 0; K < Of.size() && K < static_cast<size_t>(std::max(0, Most)); ++K)
		{
			if (Of[K].bMade || ++Hung <= HungAtOnce)
			{
				Keys.push_back(Of[K].Key);
			}
		}
	}

	/** Whose letters are laid first: those of one close to the eye, the nearest of them; then, ahead of need, those of the
	 * nearest of the others. */
	constexpr bool Before(bool bAheadA, double AwayA, bool bAheadB, double AwayB) { return bAheadA != bAheadB ? bAheadB : AwayA < AwayB; }

	/** Whether another's may be begun with so many being laid: ahead of need one at a time and no more. */
	constexpr bool MayBegin(bool bAhead, int Laying, int AtOnce) { return Laying < (bAhead ? 1 : AtOnce); }
}
