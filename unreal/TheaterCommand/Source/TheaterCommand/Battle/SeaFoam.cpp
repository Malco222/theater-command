#include "Battle/SeaFoam.h"

#include <algorithm>
#include <cmath>

namespace SeaFoam
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846, G = 9.81;
		/** How high the sheet lies over the still sea where no wave lifts it (metres). */
		constexpr double Level = 0.2;

		double Ease(double A, double B, double X)
		{
			const double T = std::clamp((X - A) / (B - A), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}
		double Mix(double A, double B, double T)
		{
			return A + (B - A) * T;
		}
		/** A number from 0 to 1 that wanders smoothly along a line, the same each time. */
		double Stray(double X, int Seed)
		{
			auto Dealt = [Seed](long long I)
			{
				uint32_t H = static_cast<uint32_t>(I) * 374761393u + static_cast<uint32_t>(Seed) * 2246822519u + 668265263u;
				H = (H ^ (H >> 13)) * 1274126177u;
				H ^= H >> 16;
				return static_cast<double>(H & 0xFFFFFFu) / 16777215.0;
			};
			const double F = std::floor(X), T = X - F;
			return Mix(Dealt(static_cast<long long>(F)), Dealt(static_cast<long long>(F) + 1), T * T * (3.0 - 2.0 * T));
		}

		/** One line across a ship's way: where it crosses it, which way starboard is, and what holds there. */
		struct Row
		{
			double X = 0.0, Y = 0.0, Ox = 1.0, Oy = 0.0; // on her line; the unit way to starboard
			double Back = 0.0, Age = 0.0, Made = 1.0, Speed = 0.0, Along = 0.0;
			double Least = 1.0e9, Bend = 0.0;            // how far out the line may go within a bend, and to which side that is (its sign)
		};
		/** One place across a row, on one side of her. */
		struct Place
		{
			double Y = 0.0, Z = 0.0, Fresh = 0.0, Old = 0.0, Water = 0.0;
		};
		constexpr int Across = 12;

		/** [EST] Where the water her bows throw up is drawn on her plating, the wave she makes herself grows no more than a fifth as fast
		 * over this height (metres): at 39 knots it stood 4 m high beside her stem, a smooth white wedge like folded paper. */
		constexpr double LowRise = 1.1;

		/** Less than this of anything is nothing: a point's shares go to the chip in 255 steps. */
		constexpr double Nothing = 0.0019;
		double Told(double Share)
		{
			return Share > Nothing ? std::min(Share, 1.0) : 0.0;
		}

		/** What holds for a row on both her sides alike, reckoned once for the two: how her bow wave, the thread it leaves, the wash
		 * beside her and her screws' water stand so far behind her stem. Tail: how far behind her stem her stern is; Step: how far
		 * apart the rows lie, for nothing finer than that is put into them. */
		struct Abreast
		{
			double X = 0.0, V = 0.0, M = 0.0, Quick = 0.0, Aft = 0.0, Rise = 0.0, Fine = 0.0, Finest = 0.0, Leapt = 0.0, Bitten = 0.0, Behind = 0.0; // (Fine to Bitten: how much of what is so many metres long the rows can show)
			double AtStem = 0.0, Comes = 0.0, Stem = 0.0, Rags = 0.0, Piled = 0.0, Froths = 0.0, Swells = 0.0, Leaves = 0.0, Opens = 0.0, In = 0.0, Runs = 0.0, Wash = 0.0;
			double Hull = 0.0, Line = 0.0, Swings = 0.0;
			double Boil = 0.0, Net = 0.0, Rim = 0.0, Half = 0.0, Heap = 0.0;
			bool bLow = false;  // (what her bows throw up is drawn on her plating: her own wave lies low)
			bool bWave = false; // (whether anything is left there of her bow wave and what it leaves)
		};
		Abreast AbreastOf(double L, double B, double Tail, const Row& R, double Step, double Life, bool bLow)
		{
			Abreast Is;
			const double X = Is.X = R.Back, V = Is.V = std::max(R.Speed, 0.5), M = Is.M = std::clamp(R.Made, 0.0, 1.0), Quick = Is.Quick = std::clamp(V / 13.0, 0.0, 1.25);
			const double White = Quick * (Quick < 1.0 ? 1.7 - 0.7 * Quick : 1.0); // (her bow wave is lower at 20 knots than at 26, but as white)
			const double Astern = std::max(X - Tail, 0.0), Aft = Is.Aft = std::max(X, 0.0), Whole = FleetWake::BowRise(V, M), Rise = Is.Rise = bLow ? std::min(Whole, LowRise + 0.22 * (Whole - LowRise)) : Whole, Wave = 2.0 * Pi * V * V / G;
			Is.bLow = bLow;
			Is.Fine = Ease(9.0, 4.0, Step);
			Is.Finest = Ease(5.0, 2.2, Step);
			Is.Leapt = Ease(2.6, 1.3, Step);
			Is.Bitten = Ease(2.4, 1.2, Step);
			Is.Behind = Ease(Tail - 0.03 * L, Tail + 0.02 * L, X);
			// Her bow wave: whole only where her stem throws it up, then torn ever more and falling to pieces; and what it leaves lying
			// where it broke. (At its start it is no wider than she is there, and comes to its breadth with the way it has run.)
			const double Lasts = std::exp(-std::max(X - 0.12 * L, 0.0) / (0.32 * L)), Leaves = 0.62 * M * Quick * Ease(0.10 * L, 0.45 * L, X) * Ease(3.0 * L, 1.4 * L, X);
			Is.AtStem = std::exp(-Aft / (0.05 * L));
			Is.Comes = Ease(-0.3, 0.055 * L, X);
			Is.Stem = std::exp(-Aft / (0.035 * L)) * Ease(-1.0, 0.0, X);
			Is.Rags = Ease(0.02 * L, 0.24 * L, X);
			Is.Piled = 0.75 * Rise * Ease(-1.0, 0.014 * L, X) * Is.AtStem; // (the water stands heaped against her stem)
			Is.Froths = 1.02 * M * White * std::max({ Is.Comes, Is.Stem, bLow ? Ease(-1.0, 0.012 * L, X) : 0.0 }) * Lasts; // (as white between her stem and where it breaks as at both)
			Is.Swells = Rise * Is.Comes * Lasts;
			Is.Leaves = Leaves > 0.0 ? Leaves * std::exp(-Astern / (V * 9.0)) : 0.0;
			Is.Wash = 0.62 * M * Quick * Is.Comes * std::exp(-Aft / (0.8 * L));
			Is.bWave = Is.Behind < 1.0 || 1.25 * Is.Froths > Nothing || 1.3 * Is.Leaves > Nothing || 0.3 * Is.Wash > 3.0 * Nothing;
			if (Is.bWave)
			{
				Is.Opens = Ease(-0.3, 0.07 * L, X);
				Is.In = Mix(0.30, 1.0, Is.Opens) + 0.055 * Aft;
				Is.Runs = std::min(FleetWake::BowCrest(L, B, X), FleetWake::BowCrest(L, B, 0.8 * L) + 0.04 * std::max(X - 0.8 * L, 0.0)) - 0.34 * (1.0 - Is.Opens); // (at her stem right on her)
			}
			if (Is.Behind < 1.0)
			{
				Is.Hull = FleetWake::HullHalf(L, B, X);
				Is.Line = std::min(M * std::min(Quick + 0.15, 1.0), 1.0) * Ease(-0.3, 1.0, X);
				Is.Swings = 0.30 * Rise * std::cos(2.0 * Pi * (X - 0.02 * L) / Wave) * Ease(0.0, 0.12 * L, X);
			}
			if (Is.Behind > 0.0)
			{
				// Her screws' water: white and heaped by her stern, breaking into threads as it ages, thickest along its two edges.
				const double Start = Ease(Tail - 0.04 * L, Tail + 0.03 * L, X), Old = std::max(R.Age, 0.0), Goes = Ease(1.0, 0.62, std::max(Old / Life, Astern / RunOf(L))) * M * Start;
				const double Off = (Astern - 0.09 * Wave - 2.0) / (0.075 * Wave + 2.0);
				Is.Boil = std::exp(-Old / 3.6) * Goes;
				Is.Net = std::exp(-Old / 26.0) * Goes;
				Is.Rim = std::exp(-Old / 45.0) * Goes;
				Is.Half = 0.44 * B + 0.62 * std::sqrt(Astern) * std::min(B / 11.0, 1.5);
				Is.Heap = Off * Off < 12.0 ? 0.55 * Rise * std::exp(-Off * Off) * Start : 0.0;
			}
			return Is;
		}

		/** The water across one side of a ship, from her side (or the middle of her wake) outward: her own white line, the wash
		 * beside her, her bow wave's crest, its outer face down to the sea and the thread it leaves; astern her screws' water. */
		void AcrossHer(double L, double B, double Tail, const Row& R, const Abreast& Is, int Hand, const FleetWake::SideWash* Against, double Washes, Place (&Out)[Across])
		{
			const double X = Is.X, M = Is.M, Quick = Is.Quick, Aft = Is.Aft, Fine = Is.Fine, Finest = Is.Finest, AtStem = Is.AtStem, Comes = Is.Comes, Opens = Is.Opens, Wash = Is.Wash, Behind = Is.Behind, In = Is.In;
			// (how uneven it is over so many metres along her; where the rows lie too far apart to show that, it is not asked for)
			auto Uneven = [&R, Hand](double Metres, int Seed, double Shows) { return Shows > 0.0 ? 0.5 + (Stray(R.Along / Metres, Hand + Seed) - 0.5) * Shows : 0.5; };
			const double Ragged = Uneven(13.0, 11, Fine), Longer = Stray(R.Along / 41.0, Hand + 71), Broader = Stray(R.Along / 23.0, Hand + 31), Torn = Uneven(5.5, 131, Finest), Bits = Uneven(1.6, 191, Is.Bitten);
			const double Crest = Is.Runs + (0.055 * (Longer - 0.5) + 0.020 * (Torn - 0.5)) * Aft + (Torn - 0.5) * std::min(0.07 * Aft, 0.5) + (Bits - 0.5) * std::min(0.06 * Aft, 0.35);
			Place Side[6], Wake[6];
			if (Behind > 0.0)
			{
				const double Boil = Is.Boil, Net = Is.Net, Rims = Is.Rim * (0.4 + 1.0 * Longer), Half = Is.Half * (0.76 + 0.34 * Broader + 0.16 * Ragged), Soft = 0.20 * Half + 0.5;
				auto Stands = [&Is, B](double Y) { return Is.Heap > 0.0 ? Is.Heap * std::exp(-(Y / (0.62 * B)) * (Y / (0.62 * B))) : 0.0; };
				Wake[0] = { 0.0, Is.Heap, 0.74 * Boil + 0.06 * Net, 0.50 * Net, 0.45 * Net };
				Wake[1] = { 0.45 * Half, Stands(0.45 * Half), 0.86 * Boil + 0.08 * Net, 0.54 * Net, 0.45 * Net };
				Wake[2] = { 0.80 * Half, Stands(0.80 * Half), 0.78 * Boil + 0.05 * Net, 0.52 * Net + 0.34 * Rims, 0.40 * Net };
				Wake[3] = { Half, 0.5 * Stands(Half), 0.36 * Boil, 0.30 * Net + 0.30 * Rims, 0.22 * Net };
				Wake[4] = { Half + 1.8 * Soft, 0.0, 0.0, 0.0, 0.0 };
				Wake[5] = { std::max(Crest - 1.7 * In, Wake[4].Y), 0.0, 0.0, 0.0, 0.0 };
			}
			// (in order outward, none over the one before it, and none past where the lines across a bend meet)
			const double Most = (Hand & 1 ? 1.0 : -1.0) * R.Bend > 0.0 ? R.Least : 1.0e9;
			if (!Is.bWave)
			{
				// (her screws' water alone: what is left of the row is folded up at its edge, clear, and paints nothing)
				double Held = 0.0;
				for (int K = 0; K < Across; ++K)
				{
					Place& P = Out[K];
					P = K < 5 ? Wake[K] : Place{ Held, 0.0, 0.0, 0.0, 0.0 };
					P.Y = Held = std::min(std::max(P.Y, Held + (K > 0 ? 0.02 : 0.0)), Most);
					P.Water = Told(std::max(P.Water, 0.62 * Ease(0.06, 0.60, P.Z)));
					P.Fresh = Told(P.Fresh);
					P.Old = Told(P.Old);
				}
				return;
			}
			const double Cuts = AtStem * Ease(-1.0, 0.04 * L, X); // (what her stem throws ends in tongues)
			// (by her stem the water leaps and falls back, no two metres of it alike: heaped to one height it had a top like a ruler)
			const double Leaps = 0.35 + 1.30 * Uneven(2.2, 171, Is.Leapt);
			// (it breaks at one place and has fallen in at the next: as high all along, it stood on both her bows as two stiff wings)
			const double Humps = Fine > 0.0 && Is.Rags > 0.0 ? 1.0 + (0.56 * (Stray(R.Along / 7.5, Hand + 231) - 0.5) + 0.46 * (Stray(R.Along / 17.0, Hand + 251) - 0.5)) * Fine : 1.0;
			// (where the sea is thrown up her bows, what that falls back into is white right through: a gap in it stood under the thrown water as a dark hole)
			double Whole = 0.0;
			if (Against && Behind < 1.0)
			{
				const double P = std::clamp(X / Tail, 0.0, 1.0) * (FleetWake::SidePlaces - 1);
				const int I = std::min(static_cast<int>(P), FleetWake::SidePlaces - 2);
				Whole = Ease(0.26 * L, 0.12 * L, X) * Ease(0.10, 0.45, Mix(Against->Fresh[I], Against->Fresh[I + 1], P - I));
			}
			const double Holds = std::max(0.80 * Whole, Mix(1.0, std::clamp(0.36 + 0.82 * Ragged + 0.80 * (Torn - 0.5) + 0.30 * (Longer - 0.5), 0.0, 1.25), Is.Rags));
			const double Pile = Is.Piled * Leaps, Froth = std::min(Is.Froths * Holds * (1.0 + 0.5 * Whole), 0.92), Left = Is.Leaves * (0.15 + 1.15 * Longer);
			const double Swell = std::max(Is.Swells * (0.68 + 0.26 * Ragged + 0.38 * Torn) * Mix(1.0, Leaps, AtStem) * Mix(1.0, Humps, Is.Rags), 0.9 * Pile); // (leaping by her stem alone: all along her it stood in peaks)
			const double Wide = (Mix(0.20, 0.5, Opens) + 0.018 * Aft) * Mix(1.0, 0.45 + 1.1 * Bits, Finest);
			if (Behind < 1.0)
			{
				// Along her side: a broken white line, and her own wave's crest by her bow and her stern.
				const double Hull = Is.Hull, Line = Is.Line * (0.22 + 0.55 * Ragged + 0.35 * Torn), Up = 0.10 * M + std::max(Is.Swings, Pile);
				const double Climbs = std::min(0.80 * M * Quick, 0.85) * Is.Stem * (0.65 + 0.7 * Torn); // (and white where it climbs her)
				const double Meets = std::max(Line, Climbs) * Mix(1.0, 0.10 + 0.45 * Torn, AtStem); // (in rags against her plates as well: whole, it ended on them in a ruled line)
				Side[0] = { Hull - 1.3, Up, Meets, Wash, 0.0 };
				Side[1] = { Hull + 0.01 + 0.09 * Opens, Up, Meets, Wash, 0.0 };
				Side[2] = { Hull + 0.03 + 0.12 * Opens + (0.30 + 0.65 * Quick) * Opens, std::max(0.7 * Up, 0.92 * Pile), std::max(0.30 * Line, 0.9 * Climbs) * Mix(1.0, 0.20 + 0.50 * Torn, AtStem), 0.95 * Wash, 0.0 };
				const double From = Side[2].Y, To = std::max(Crest - 1.7 * In, From);
				Side[3] = { Mix(From, To, 0.35), std::max(0.4 * Up, 0.85 * Pile), std::max(0.10 * Line, 0.6 * Climbs), 0.80 * Wash, 0.0 };
				Side[4] = { Mix(From, To, 0.70), std::max(0.15 * Up, 0.80 * Pile), std::max(0.06 * Line, 0.5 * Climbs), 0.70 * Wash, 0.0 };
				Side[5] = { To, std::max(0.05 * Swell, 0.75 * Pile), std::max(0.16 * Froth, 0.4 * Climbs), std::max(0.75 * Wash, 0.25 * Left), 0.0 };
			}
			for (int K = 0; K < 6; ++K)
			{
				const Place& A = Behind < 1.0 ? Side[K] : Wake[K];
				const Place& C = Behind > 0.0 ? Wake[K] : Side[K];
				Out[K] = { Mix(A.Y, C.Y, Behind), Mix(A.Z, C.Z, Behind), Mix(A.Fresh, C.Fresh, Behind), Mix(A.Old, C.Old, Behind), Mix(A.Water, C.Water, Behind) };
			}
			// The crest, and its outer face, where the foam runs down in streaks to a ragged foot: seen from the side that face is
			// all there is of the wave, and left bare it let her dark side show between the white and the sea.
			const double Spills = std::min(Froth * std::max(0.95 * Whole, Mix(0.62 + 0.62 * Torn, 0.34 + 0.95 * Torn, Is.Rags * Finest)), 0.92), Foot = Froth * Mix(0.10 + 0.85 * (1.0 - Torn) * Ragged, 0.74 + 0.26 * Torn, std::exp(-Aft / (0.11 * L))), Streaks = std::clamp(0.85 * Froth + 0.30 * Wash, 0.0, 0.85);
			const double Over = Mix(1.0, 0.04 + 0.60 * Torn, std::max(AtStem, 0.7 * Finest));
			Out[6] = { Crest - 0.6 * In, Mix(0.84, 0.70, AtStem) * Swell, Mix(0.48, 0.10, AtStem) * Froth, std::max(0.6 * Left, 0.55 * Streaks * Over), 0.0 };
			Out[7] = { Crest, Swell, Froth * Over, std::max(Left, Streaks * Over), 0.0 }; // (by her stem its top goes over in rags)
			Out[8] = { Crest + 0.9 * Wide, Mix(0.86, 0.72 + 0.34 * Bits, AtStem) * Swell, Spills, std::max(0.6 * Left, Streaks), 0.0 };
			// (along her bows its foot stands on the sea, for this sheet lies a little over that: under a foot that hung there, or was
			// clear, her black forefoot showed in a ruled strip and, as they lift, her red bottom. White comes down to it in rags, with
			// the wave's own dark water between them)
			const double Bows = Finest * Ease(0.24 * L, 0.12 * L, X), Down = -0.85 * Level * Bows, Lace = Uneven(1.1, 211, Finest);
			const double FootY = Crest + (2.6 + 1.6 * Torn) * Wide + 0.8 * Bits * Cuts, FootZ = Mix(0.03, 0.16 * Bits - 0.05, AtStem) * Swell, FootF = Foot * Mix(1.0, 0.15 + 0.95 * Bits, AtStem);
			const double Rim = Crest + (3.6 + 2.6 * Torn) * Wide + (0.2 + 2.0 * Bits) * Cuts, Tongue = FootY + 0.30 * Lace * Comes + (0.3 + 2.9 * Lace * Lace + 1.2 * Torn) * Opens * Opens, Frays = Froth * std::max(0.95 * Whole, 0.22 + 0.45 * Bits + 0.50 * Lace + 0.12 * AtStem);
			Out[9] = { Mix(Crest + 1.9 * Wide, FootY, Bows), Mix(Mix(0.22, 0.10 + 0.55 * Bits, AtStem) * Swell, 0.02 * Swell + Down, Bows), Mix(Mix(0.62, 0.55 + 0.55 * Bits, AtStem) * Spills, Frays, Bows), std::max(0.3 * Left, 0.85 * Streaks), 0.92 * Bows };
			Out[10] = { Mix(FootY, Tongue, Bows), Mix(FootZ, Down, Bows), Mix(FootF, Mix(0.75, 0.20 + 0.60 * Bits, AtStem) * Frays, Bows), Mix(0.55, 0.95, Bows) * Streaks, 0.0 };
			Out[11] = { Mix(Rim, Tongue + 0.25 + (0.35 + 0.8 * Lace) * Comes + (0.6 + 2.4 * Bits) * Opens * Opens, Bows), Down, 0.0, 0.0, 0.0 };
			// The sea against her side (Battle/HullSea): a wave that runs along her heaped up on her plating, and what it leaves white.
			// Round about, this sea is drawn level, so only what stands over that is seen.
			if (Against && Behind < 1.0)
			{
				const double P = std::clamp(X / Tail, 0.0, 1.0) * (FleetWake::SidePlaces - 1), Hull = Is.Hull, Reach = FleetWake::WashOut(B), Mine = (1.0 - Behind) * Ease(-0.3, 0.5, X);
				const int I = std::min(static_cast<int>(P), FleetWake::SidePlaces - 2);
				auto Read = [I, F = P - I](const float (&Of)[FleetWake::SidePlaces]) { return Of[I] + (Of[I + 1] - Of[I]) * F; };
				const double Up = std::max(Read(Against->Up), 0.0) * Mine, New = Read(Against->Fresh) * Mine, Stays = Read(Against->Old) * Mine;
				const double Heaped = Ease(-0.3, 0.05 * L, X); // (by her stem it only begins to heap: at its full height there it stood beyond her bow as a dark fin)
				// (the net reaches as far out as the foam does: at her stem and her quarters her own wave leaves it a hand wide)
				// (and it opens from her stem as a furrow does: thrown full out at once, it stood across her bow as a pointed flap)
				const double Falls = std::max((1.4 + 3.6 * Torn) * (1.0 + 0.6 * New) * Ease(0.03, 0.25, New), (4.0 + 6.0 * Longer) * Ease(0.03, 0.25, Stays)) * Ease(-1.0, 0.065 * L, X);
				// (her own wave stays where it stands: only what lies outside its crest is drawn out, and has there what that wave has
				// there. Pushed out with its height it stood beside her as peaks of bare glass)
				Place Hers[Across];
				std::copy(std::begin(Out), std::end(Out), std::begin(Hers));
				// (along her bows they hold that wave's face, its foot and what is torn off that: drawn out with the rest they let her red bottom show under it)
				const double Stands[3] = { Out[8].Y, Out[9].Y, Out[10].Y };
				for (int K = 8, From = 7; K < Across; ++K)
				{
					const double Drawn = Hull + Falls * (K - 7) / static_cast<double>(Across - 8), Wants = K < Across - 1 ? Mix(std::max(Out[K].Y, Drawn), Stands[K - 8], Bows) : std::max(Out[K].Y, Drawn);
					while (From < Across - 1 && Hers[From + 1].Y < Wants)
					{
						++From;
					}
					const Place &Q = Hers[From], &Q2 = Hers[std::min(From + 1, Across - 1)];
					const double T = std::clamp((Wants - Q.Y) / std::max(Q2.Y - Q.Y, 1.0e-3), 0.0, 1.0);
					Out[K] = { Wants, Mix(Q.Z, Q2.Z, T), Mix(Q.Fresh, Q2.Fresh, T), Mix(Q.Old, Q2.Old, T), Mix(Q.Water, Q2.Water, T) };
				}
				// (the water her plating drags along with it is white too: a hem of torn lace on the sea, a hand wide by her bows and a few
				// metres by her quarters. Without it what is thrown up her side ended on bare water in a ruled line)
				const double Frills = Uneven(2.7, 231, Finest), Hem = Washes * std::min(1.1 * Quick, 1.0) * Ease(0.05 * L, 0.22 * L, X) * Mine;
				const double Trims = (0.40 + 2.4 * Frills * (0.4 + 1.2 * Torn)) * (0.7 + 1.3 * Aft / L);
				Out[2].Y = Mix(Out[2].Y, Hull + std::max(Trims, 0.2), Hem);
				Out[1].Fresh = std::max(Out[1].Fresh, Hem * (0.60 + 0.40 * Frills));
				Out[2].Fresh = std::max(Out[2].Fresh, Hem * (0.12 + 0.62 * Frills));
				Out[2].Old = std::max(Out[2].Old, 0.55 * Hem);
				Out[3].Y = std::max(Out[3].Y, Out[2].Y + (0.5 + 1.4 * Torn) * Hem);
				// (what lies between that and her wave lies apart as well, and has the foam of where it lies: left at her side and only then
				// pushed out over the hem, it carried her side's white along, and that began out there in a ruled line)
				for (int K = 4; K < 6; ++K)
				{
					Out[K].Y = std::max(Out[K].Y, Out[3].Y + Hem * std::max(Out[6].Y - Out[3].Y, 0.0) * (K - 3) / 3.0);
				}
				for (int K = 0; K < Across; ++K)
				{
					Place& P2 = Out[K];
					const double Off = std::max(P2.Y - Hull, 0.0), Far = Off / Reach;
					P2.Z += Up * std::exp(-Far * Far) * std::min(0.5 * (Across - 1 - K), 1.0) * Heaped * (K > 8 ? 1.0 - Bows : 1.0); // (its rim lies on the sea: lifted with the rest it showed as a dark edge)
					P2.Fresh = std::max(P2.Fresh, 0.95 * New * Ease((1.4 + 3.6 * Torn) * (1.0 + 0.6 * New), 0.4, Off) * (0.60 + 0.6 * Ragged)); // (thrown up, it falls back out here)
					P2.Old = std::max(P2.Old, 0.85 * Stays * Ease(4.0 + 6.0 * Longer, 0.5, Off) * (0.5 + 0.7 * Broader));
				}
			}
			const double Glass = Is.bLow ? Ease(0.0, 0.06 * L, X) : Ease(0.0, 0.015 * L, X); // (but not where her stem parts it: from ahead that stood beside her bow as a fin of dark glass)
			double Held = 0.0;
			for (int K = 0; K < Across; ++K)
			{
				Place& P = Out[K];
				P.Y = std::min(std::max(P.Y, Held + (K > 0 ? 0.02 : 0.0)), Most);
				Held = P.Y;
				// (what stands up out of the sea is water under its foam)
				P.Water = std::max(P.Water, K > 6 ? Mix(0.62 * Ease(0.06, 0.60, P.Z), 0.95 * Ease(0.01, 0.22, P.Z), std::min(1.0, 1.8 * Froth)) : 0.62 * Ease(0.06, 0.60, P.Z));
				P.Water *= Glass;
				P.Fresh = Told(P.Fresh);
				P.Old = Told(P.Old);
				P.Water = Told(P.Water);
			}
		}

		/** The foam's pattern is read by the place on the sea, and on the steep faces of her bow wave a metre of sea is several of
		 * water: read so, its bubbles were drawn out there into white bristles, like a brush. So along each row, from the rim inward,
		 * the pattern is moved toward her by as much as the water's own way up and down is longer than the sea's under it. Behind her
		 * the two sides are one, and it lies as the sea does. Down rows (Rows) of twice Half points from First on. */
		void Spread(Sheet& Out, size_t First, const std::vector<Row>& Rows, int Half, double Stern)
		{
			const int Over = 2 * Half;
			int Down = 0; // (the rows go aft: how many of them lie beside her)
			while (Down < static_cast<int>(Rows.size()) && Rows[static_cast<size_t>(Down)].Back < 1.02 * Stern)
			{
				++Down;
			}
			if (Down == 0)
			{
				return;
			}
			Down = std::min(Down + 1, static_cast<int>(Rows.size()));
			std::vector<float> More(static_cast<size_t>(Down * Over), 0.0f);
			for (int K = 0; K < Down; ++K)
			{
				const Row& R = Rows[static_cast<size_t>(K)];
				const float Hers = static_cast<float>(Ease(1.02 * Stern, 0.80 * Stern, R.Back));
				for (int Side = 0; Side < 2; ++Side)
				{
					float Longer = 0.0f;
					for (int C = 1; C < Half; ++C)
					{
						// (from the rim, the side's last point, inward)
						const int Here = Side == 0 ? C : Over - 1 - C, From = Side == 0 ? Here - 1 : Here + 1;
						const Point &A = Out.Points[First + static_cast<size_t>(K * Over + From)], &B = Out.Points[First + static_cast<size_t>(K * Over + Here)];
						const float Fx = static_cast<float>(B.X - A.X), Fy = static_cast<float>(B.Y - A.Y), Flat = std::sqrt(Fx * Fx + Fy * Fy), Tall = B.Z - A.Z;
						Longer += std::sqrt(Flat * Flat + Tall * Tall) - Flat;
						More[static_cast<size_t>(K * Over + Here)] = Longer * Hers;
					}
				}
			}
			for (int K = 0; K < Down; ++K)
			{
				const Row& R = Rows[static_cast<size_t>(K)];
				for (int C = 0; C < Over; ++C)
				{
					// (evened out along her: no two rows are of one height, and each moved by its own would pull the pattern askew)
					auto At = [&](int Row2) { return More[static_cast<size_t>(std::clamp(Row2, 0, Down - 1) * Over + C)]; };
					const float Mean = 0.25f * At(K - 1) + 0.5f * At(K) + 0.25f * At(K + 1), Way = C < Half ? Mean : -Mean;
					Point& P = Out.Points[First + static_cast<size_t>(K * Over + C)];
					P.AsideX = static_cast<float>(R.Ox) * Way;
					P.AsideY = static_cast<float>(R.Oy) * Way;
				}
			}
		}

		/** The way she has come, from her stern back, eased so that a turn is a curve. */
		struct Way
		{
			struct Node
			{
				double X, Y, S, T, Made, Speed, Along, Ix, Iy;
			};
			std::vector<Node> Nodes;
			double End = 0.0;

			void Take(const FleetWake::Ship& Of, double Most)
			{
				Nodes.clear();
				End = 0.0;
				for (size_t K = Of.Path.size(); K-- > 0;)
				{
					const FleetWake::Step& P = Of.Path[K];
					if (Nodes.empty())
					{
						Nodes.push_back({ P.X, P.Y, 0.0, P.T, P.Made, P.Speed, P.Along, 0.0, 0.0 });
						continue;
					}
					Node& Last = Nodes.back();
					const double Gap = std::hypot(P.X - Last.X, P.Y - Last.Y);
					if (Gap < 0.5) // (she lay still: the older of the two holds, for what she made there has aged since)
					{
						Last.T = std::min(Last.T, P.T);
						continue;
					}
					End = Last.S + Gap;
					Nodes.push_back({ P.X, P.Y, End, P.T, P.Made, P.Speed, P.Along, Last.Ix + 0.5 * (P.X + Last.X) * Gap, Last.Iy + 0.5 * (P.Y + Last.Y) * Gap });
					if (End > Most)
					{
						break;
					}
				}
				End = std::min(End, Most);
			}
			size_t Before(double S) const
			{
				size_t Lo = 0, Hi = Nodes.size() - 1;
				while (Hi - Lo > 1)
				{
					const size_t Mid = (Lo + Hi) / 2;
					(Nodes[Mid].S <= S ? Lo : Hi) = Mid;
				}
				return Lo;
			}
			struct At
			{
				double X, Y, Ix, Iy, Wx, Wy, T, Made, Speed, Along;
			};
			At Read(double S) const
			{
				const size_t I = Before(S);
				const Node& A = Nodes[I];
				const Node& B = Nodes[I + 1];
				const double Run = B.S - A.S, D = S - A.S, F = D / Run;
				const double X = Mix(A.X, B.X, F), Y = Mix(A.Y, B.Y, F);
				return { X, Y, A.Ix + 0.5 * (A.X + X) * D, A.Iy + 0.5 * (A.Y + Y) * D, (A.X - B.X) / Run, (A.Y - B.Y) / Run, Mix(A.T, B.T, F), Mix(A.Made, B.Made, F), Mix(A.Speed, B.Speed, F), Mix(A.Along, B.Along, F) };
			}
			/** The mean place over W metres either way, the way she went there, and how sharply it bends (1 / metres, to starboard positive). */
			void Eased(double S, double W, double& X, double& Y, double& Wx, double& Wy, double& Bend) const
			{
				if (W < 0.05)
				{
					const At Here = Read(S);
					X = Here.X;
					Y = Here.Y;
					Wx = Here.Wx;
					Wy = Here.Wy;
					Bend = 0.0;
					return;
				}
				const At A = Read(S - W), B = Read(S + W);
				X = (B.Ix - A.Ix) / (2.0 * W);
				Y = (B.Iy - A.Iy) / (2.0 * W);
				Wx = (A.X - B.X) / (2.0 * W);
				Wy = (A.Y - B.Y) / (2.0 * W);
				const double Cx = (A.Wx - B.Wx) / (2.0 * W), Cy = (A.Wy - B.Wy) / (2.0 * W), Len = std::max(std::hypot(Wx, Wy), 0.05);
				Bend = (Wy * Cx - Wx * Cy) / (Len * Len * Len);
				Wx /= Len;
				Wy /= Len;
			}
		};

		/** How near the eye a ship and her wake come where it looks, as through a lens 50 degrees wide (metres; 1.0e6 where it does
		 * not look at any of her). What lies about the eye counts wherever it looks. */
		double NearOf(const FleetWake::Ship& Of, const Look& By)
		{
			constexpr double About = 60.0;
			const double Wide = std::min(1.25 * By.HalfWide + 0.10, Pi), Least = std::cos(Wide), Lens = By.HalfWide < 1.2 ? std::tan(By.HalfWide) / 0.4663 : 1.0;
			double Near = 1.0e6;
			auto Ask = [&](double X, double Y, double Round)
			{
				const double Dx = X - By.EyeX, Dy = Y - By.EyeY, Flat = std::max(std::hypot(Dx, Dy) - Round, 0.0), Off = std::max(std::hypot(Flat, By.EyeZ), 1.0);
				if (Flat < About || (Dx * By.WayX + Dy * By.WayY - By.EyeZ * By.WayZ) >= Least * std::sqrt(Dx * Dx + Dy * Dy + By.EyeZ * By.EyeZ))
				{
					Near = std::min(Near, Off * Lens);
				}
			};
			Ask(Of.X, Of.Y, 0.5 * Of.Long);
			for (size_t K = 0; K < Of.Path.size(); K += 4)
			{
				Ask(Of.Path[K].X, Of.Path[K].Y, 0.0);
			}
			return Near;
		}

		/** What a face of water gives back of the sky at the eye (the stage's sea has the same sums, build_stage_sea's "sky on the
		 * water"): N the face's own way out, V the way to the eye. */
		float SkyShare(double Nx, double Ny, double Nz, double Vx, double Vy, double Vz)
		{
			const double Low = std::max(Nx * Vx + Ny * Vy + Nz * Vz, 0.0), Tilt = std::max(0.124 - 0.1 * Low, 0.0);
			// (the sine by its first terms, true to a ten-millionth as far as 1.5)
			const double Lean = std::min(Low + Tilt, 1.5), Q = Lean * Lean, Sine = Lean * (1.0 + Q * (-1.0 / 6.0 + Q * (1.0 / 120.0 + Q * (-1.0 / 5040.0 + Q * (1.0 / 362880.0 - Q / 39916800.0)))));
			const double One = 1.0 - Sine, Fifth = One * One * One * One * One, Mirror = 0.02 + 0.98 * Fifth;
			const double Bend = (std::max(Vz, 0.0) + 2.0 * Tilt + 2.0 * std::max(1.0 - Nz, 0.0)) / 0.105, Open = 1.0 / (1.0 + Bend * Bend);
			return static_cast<float>(Mirror * (0.17 + 0.83 * Open));
		}

		/** What the eye sees of a point of the sheet that faces (Nx, Ny, Nz: a unit vector): the sun on its foam, the sky in its water (where
		 * there is any), and how much of both. */
		void Face(Point& P, double Nx, double Ny, double Nz, const Look& By, bool bWater = true)
		{
			const double Vx = By.EyeX - P.X, Vy = By.EyeY - P.Y, Vz = By.EyeZ - P.Z, Off = std::max(std::sqrt(Vx * Vx + Vy * Vy + Vz * Vz), 0.1);
			if (bWater)
			{
				P.Sky = SkyShare(Nx, Ny, Nz, Vx / Off, Vy / Off, Vz / Off);
			}
			// (foam is a cloud of bubbles: light goes round into its shaded side)
			const double Sun = (Nx * By.SunX + Ny * By.SunY + Nz * By.SunZ + 0.35) / (std::max(By.SunZ, 0.1) + 0.35);
			P.Lit = static_cast<float>(std::clamp(0.45 + 0.55 * Sun, 0.4, 1.35));
			// (a slope turned from the eye stands behind the crest it falls from: it is left clear, or it would show through)
			const float Shows = static_cast<float>(Ease(-0.22, -0.04, (Nx * Vx + Ny * Vy + Nz * Vz) / Off));
			P.Fresh *= Shows;
			P.Old *= Shows;
			// (looked down into, a wave shows the sea's own colour, which lies under this sheet: only low over the water is
			// its face a mirror of its own; laid on from above it was a dark blot beside her)
			P.Water *= Shows * static_cast<float>(Ease(0.45, 0.10, Vz / Off));
		}

		/** The points of a net Down rows by Over columns from First on: how each faces, and with it the sun on its foam and the sky in
		 * its water. A point with nothing on it, and nothing on any beside it, is no corner of anything seen: it is left as it is. */
		void Shade(Sheet& Of, size_t First, int Down, int Over, const Look& By)
		{
			const int Wide = Down > 60 ? 2 : 1; // (a net this fine is judged over two rows: over one, each hump of it showed its spurs, like a snowy hill)
			Point* const Net = Of.Points.data() + First;
			// (which of a row's points, or of those beside them, have anything on them, a bit each; and in the upper half, which have water)
			auto Bears = [Net, Over, Down](int R)
			{
				uint64_t Bits = 0;
				for (int C = 0; R < Down && C < Over; ++C)
				{
					const Point& P = Net[R * Over + C];
					Bits |= (static_cast<uint64_t>(P.Fresh + P.Old + P.Water > 0.0f) | static_cast<uint64_t>(P.Water > 0.0f) << 32) << C;
				}
				return Bits | (Bits << 1) | (Bits >> 1);
			};
			uint64_t Before = 0, Here = Bears(0), After = 0;
			for (int R = 0; R < Down; ++R, Before = Here, Here = After)
			{
				After = Bears(R + 1);
				const uint64_t Seen = Before | Here | After;
				const Point *Row = Net + R * Over, *Ahead = Net + std::max(R - Wide, 0) * Over, *Astern = Net + std::min(R + Wide, Down - 1) * Over;
				for (int C = 0; C < Over; ++C)
				{
					if (!(Seen >> C & 1))
					{
						continue;
					}
					double Nx = 0.0, Ny = 0.0, Nz = 1.0;
					const Point &A = Ahead[C], &B = Astern[C], &D = Row[std::max(C - 1, 0)], &E = Row[std::min(C + 1, Over - 1)];
					if (A.Z != B.Z || D.Z != E.Z)
					{
						const double U[3] = { B.X - A.X, B.Y - A.Y, static_cast<double>(B.Z - A.Z) }, W[3] = { E.X - D.X, E.Y - D.Y, static_cast<double>(E.Z - D.Z) };
						Nx = U[1] * W[2] - U[2] * W[1];
						Ny = U[2] * W[0] - U[0] * W[2];
						Nz = U[0] * W[1] - U[1] * W[0];
						const double Len = std::sqrt(Nx * Nx + Ny * Ny + Nz * Nz) * (Nz < 0.0 ? -1.0 : 1.0);
						if (std::fabs(Len) < 1.0e-9)
						{
							Nx = Ny = 0.0;
							Nz = 1.0;
						}
						else
						{
							Nx /= Len;
							Ny /= Len;
							Nz /= Len;
						}
					}
					Face(Net[R * Over + C], Nx, Ny, Nz, By, (Seen >> (C + 32) & 1) != 0);
				}
			}
		}

		/** Such a net told: its triangles, the further ones first, or itself where the sheet is a piece's. (Rows are laid row after
		 * row where the eye looks along them, column after column where it looks across.) */
		void Weave(Sheet& Of, size_t First, int Down, int Over, bool bDown, bool bOver, bool bRows)
		{
			const Net Made{ static_cast<int32_t>(First), Down, Over, bDown, bOver, bRows };
			if (Of.bNets)
			{
				Of.Nets.push_back(Made);
				return;
			}
			const size_t Had = Of.Index.size();
			Of.Index.resize(Had + Made.Corners());
			Corners(Made, Of.Index.data() + Had);
		}

		void LayShip(const FleetWake::Ship& Of, double Now, const Look& By, double Near, Way& Line, std::vector<Row>& Rows, Sheet& Out)
		{
			const double L = Of.Long, B = Of.Beam;
			Line.Take(Of, RunOf(L));
			const bool bAstern = Line.Nodes.size() >= 2 && Line.End > 2.0;
			if (!Of.bUnderWay && !bAstern)
			{
				return;
			}
			const int Size = Near < 260.0 ? 0 : Near < 1300.0 ? 1 : Near < 4200.0 ? 2 : 3;
			static constexpr int Beside[4] = { 56, 18, 8, 4 }, Behind[4] = { 46, 25, 12, 8 };
			// (far off, of the twelve places on either side only those that hold its shape)
			static constexpr int All[Across] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, Some[9] = { 0, 1, 2, 4, 5, 6, 7, 9, 11 }, Few[6] = { 0, 2, 4, 5, 7, 11 };
			const int Half = Size == 0 ? Across : Size == 1 ? 9 : 6;
			const int* Which = Size == 0 ? All : Size == 1 ? Some : Few;
			Rows.clear();
			const double Rx = Of.AheadY, Ry = -Of.AheadX; // (starboard)
			const double Came = Line.Nodes.empty() ? 0.0 : Line.Nodes.front().Along;
			// (her stem where it meets the water, and how far behind that her stern is)
			const double Fore = 0.5 * L - FleetWake::StemAft(Of), Stern = 0.48 * L + Fore;
			if (Of.bUnderWay)
			{
				// (closer together by her stem, where the wave rises)
				const int Count = Beside[Size];
				for (int K = 0; K < Count; ++K)
				{
					const double F = static_cast<double>(K) / Count, X = Size == 0 ? -1.0 + (Stern + 1.0) * F * (0.10 + F * (0.25 + 0.65 * F)) : -0.3 + (Stern + 0.3) * (0.18 * F + 0.82 * F * F);
					Row& R = Rows.emplace_back();
					R.X = Of.X + Of.AheadX * (Fore - X);
					R.Y = Of.Y + Of.AheadY * (Fore - X);
					R.Ox = Rx;
					R.Oy = Ry;
					R.Back = X;
					R.Made = Of.Made;
					R.Speed = Of.Speed;
					R.Along = Came + Stern - X;
				}
			}
			if (bAstern)
			{
				const int Count = Behind[Size];
				const double Firsts = std::min(L / 32.0 * (Size == 0 ? 1.0 : Size == 1 ? 1.8 : 4.4), Line.End / Count);
				// (each step longer than the last by the same share, so that they reach its end)
				double Grow = 1.0;
				for (double Step = 0.25; Step > 1.0e-4; Step *= 0.5)
				{
					const double Try = Grow + Step, Reach = Firsts * (std::pow(Try, Count) - 1.0) / (Try - 1.0);
					Grow = Reach < Line.End ? Try : Grow;
				}
				double S = 0.0, Step = Firsts;
				for (int K = 0; K <= Count; ++K)
				{
					const double Here = K == Count ? Line.End : std::min(S, Line.End);
					const Way::At Is = Line.Read(Here);
					Row& R = Rows.emplace_back();
					double Wx = 0.0, Wy = 0.0;
					Line.Eased(Here, std::min({ 0.5 * Here, 34.0, Line.End - Here }), R.X, R.Y, Wx, Wy, R.Bend);
					if (Of.bUnderWay)
					{
						// (across her stern it is her own way across, eased into her path's)
						const double Hers = Ease(0.45 * L, 0.0, Here);
						Wx = Mix(Wx, Of.AheadX, Hers);
						Wy = Mix(Wy, Of.AheadY, Hers);
						const double Len = std::max(std::hypot(Wx, Wy), 1.0e-3);
						Wx /= Len;
						Wy /= Len;
					}
					R.Ox = Wy;
					R.Oy = -Wx;
					R.Least = 0.8 / std::max(std::fabs(R.Bend), 1.0e-6);
					R.Back = Stern + Here;
					R.Age = std::max(Now - Is.T, 0.0);
					R.Made = Is.Made;
					R.Speed = Is.Speed;
					R.Along = Is.Along;
					S += Step;
					Step *= Grow;
				}
			}
			const int Over = 2 * Half, Down = static_cast<int>(Rows.size());
			const size_t First = Out.Points.size();
			Out.Points.resize(First + static_cast<size_t>(Down * Over));
			Place Port[Across], Star[Across];
			for (int K = 0; K < Down; ++K)
			{
				const Row& R = Rows[static_cast<size_t>(K)];
				const double Step = K > 0 ? R.Back - Rows[static_cast<size_t>(K - 1)].Back : Down > 1 ? Rows[1].Back - R.Back : 5.0;
				const bool bWash = Of.Wash.size() == 2 && Size < 2;
				const Abreast Is = AbreastOf(L, B, Stern, R, Step, By.Life, Of.bLow && Size < 2);
				AcrossHer(L, B, Stern, R, Is, (Of.Key * 2) & 62, bWash ? &Of.Wash[0] : nullptr, Of.Washes, Port);
				AcrossHer(L, B, Stern, R, Is, ((Of.Key * 2) & 62) + 1, bWash ? &Of.Wash[1] : nullptr, Of.Washes, Star);
				for (int C = 0; C < Over; ++C)
				{
					const Place& P = C < Half ? Port[Which[Half - 1 - C]] : Star[Which[C - Half]];
					const double Off = C < Half ? -P.Y : P.Y;
					Point& Made = Out.Points[First + static_cast<size_t>(K * Over + C)];
					Made.X = R.X + R.Ox * Off;
					Made.Y = R.Y + R.Oy * Off;
					Made.Z = static_cast<float>(Level + P.Z);
					Made.Fresh = static_cast<float>(P.Fresh);
					Made.Old = static_cast<float>(P.Old);
					Made.Water = static_cast<float>(P.Water);
				}
			}
			Spread(Out, First, Rows, Half, Stern);
			// (the last row fades into the sea)
			for (int C = 0; C < Over; ++C)
			{
				Point& P = Out.Points[First + static_cast<size_t>((Down - 1) * Over + C)];
				P.Fresh = P.Old = P.Water = 0.0f;
			}
			Shade(Out, First, Down, Over, By);
			const Row& Head = Rows.front();
			const Row& Tail = Rows.back();
			const bool bDown = std::hypot(Tail.X - By.EyeX, Tail.Y - By.EyeY) > std::hypot(Head.X - By.EyeX, Head.Y - By.EyeY);
			const bool bStar = (By.EyeX - Of.X) * Rx + (By.EyeY - Of.Y) * Ry > 0.0; // (the eye lies to starboard: port first)
			const double Aside = std::fabs((By.EyeX - Of.X) * Rx + (By.EyeY - Of.Y) * Ry), Along = std::fabs((By.EyeX - Of.X) * Of.AheadX + (By.EyeY - Of.Y) * Of.AheadY);
			Weave(Out, First, Down, Over, bDown, !bStar, Along > std::max(Aside, 0.5 * L));

			// The arms of her wave: its crests stand one behind another on a line some 19 degrees out from her way, each at 55
			// degrees to it (Kelvin's), and the first of them break along their tops.
			// They lie where she made them, along the way she came: laid out straight behind her as she heads now, they stuck out of
			// a turn like needles. And from high up, where a thin crest is a line and no more, there are none.
			const double V = Of.Speed, Apart = 0.67 * 2.0 * Pi * V * V / G, Rise = FleetWake::BowRise(V, Of.Made), Seen = Ease(620.0, 300.0, Near);
			if (!Of.bUnderWay || Seen <= 0.0 || Rise < 0.5 || Apart < 20.0)
			{
				return;
			}
			for (int Arm = 0; Arm < 6; ++Arm)
			{
				const int K = Arm / 2;
				const double Hand = Arm & 1 ? 1.0 : -1.0, X = 0.42 * L + (K + 0.35) * Apart, Yc = 0.335 * X + 0.4 * B, Fades = std::exp(-X / (1.1 * L));
				if (X > 2.2 * L)
				{
					continue;
				}
				static constexpr int Stations = 7, Sides = 4;
				const double Reach = std::min(0.24 * Apart, 0.6 * Yc) * (0.8 + 0.4 * Stray(K + 3.7 * Arm, Of.Key & 63));
				// (each crest stands whole on her way as it was there, so none folds over itself in a hard turn)
				double MidX = Of.X + Of.AheadX * (Fore - X), MidY = Of.Y + Of.AheadY * (Fore - X), Wx = Of.AheadX, Wy = Of.AheadY;
				if (bAstern && X > Stern)
				{
					const double Back = std::min(X - Stern, Line.End), Hers = Ease(0.45 * L, 0.0, Back);
					const Way::At Is = Line.Read(Back);
					MidX = Is.X;
					MidY = Is.Y;
					Wx = Mix(Is.Wx, Wx, Hers);
					Wy = Mix(Is.Wy, Wy, Hers);
					const double Len = std::max(std::hypot(Wx, Wy), 1.0e-3);
					Wx /= Len;
					Wy /= Len;
				}
				const size_t FirstArm = Out.Points.size();
				for (int S = 0; S < Stations; ++S)
				{
					const double T = 2.0 * S / (Stations - 1) - 1.0, Full = 1.0 - T * T, Bow = 0.10 * Reach * T * T;
					// (outward along the crest is aft too; it bows a little)
					const double Xs = X + 0.57 * Reach * T + Bow, Ys = Yc + 0.82 * Reach * T;
					const double High = 0.16 * Rise * Fades * Full, Wide = 0.7 + 0.9 * Full, Broken = Seen * Ease(0.30, 0.75, Stray(1.7 * S + 11.0 * Arm + 0.9 * Now, Of.Key & 63)); // (it breaks here and there along its top)
					const double Tops[Sides] = { -2.6, -0.7, 0.0, 1.5 };
					for (int C = 0; C < Sides; ++C)
					{
						// (its own way across: the way it runs, forward and outward)
						const int Side = Hand > 0.0 ? C : Sides - 1 - C; // (either arm's triangles turned the same way)
						const double Px = Xs - 0.82 * Tops[Side] * Wide, Py = Ys + 0.57 * Tops[Side] * Wide;
						Point& Made = Out.Points.emplace_back();
						Made.X = MidX - Wx * (Px - X) + Wy * Hand * Py;
						Made.Y = MidY - Wy * (Px - X) - Wx * Hand * Py;
						Made.Z = static_cast<float>(Level + High * (Side == 2 ? 1.0 : Side == 1 ? 0.65 : 0.0));
						Made.Fresh = static_cast<float>(std::clamp(0.75 * Broken * Of.Made * Fades * Full * (Side == 2 ? 1.0 : Side == 1 ? 0.45 : 0.0), 0.0, 1.0));
						Made.Old = static_cast<float>(std::clamp(0.80 * Broken * Of.Made * Fades * Full * (Side == 1 ? 1.0 : Side == 2 ? 0.9 : 0.0), 0.0, 1.0));
					}
				}
				Shade(Out, FirstArm, Stations, Sides, By);
				Weave(Out, FirstArm, Stations, Sides, false, false, false);
			}
		}

		/** A torpedo's bubbles: they come up some way behind it, spread three times as wide and thin out. */
		void LayTrack(const FleetWake::Track& Of, const Look& By, Sheet& Out)
		{
			static constexpr int Steps = 14, Sides = 5;
			if (Of.Run < 5.0 || Of.Strong <= 0.0)
			{
				return;
			}
			const size_t First = Out.Points.size();
			for (int K = 0; K < Steps; ++K)
			{
				const double F = static_cast<double>(K) / (Steps - 1), Share = F * (0.4 + 0.6 * F), Back = Of.Run * Share;
				const double Peak = Ease(0.0, 9.0, Back) * std::pow(std::max(0.0, 1.0 - Share), 1.2), Half = (0.75 + 2.1 * Share) * (0.8 + 0.4 * Stray((Of.Along - Back) / 9.0, 51));
				for (int C = 0; C < Sides; ++C)
				{
					static constexpr double Offs[Sides] = { -1.5, -0.7, 0.0, 0.7, 1.5 };
					Point& Made = Out.Points.emplace_back();
					Made.X = Of.HeadX - Of.WayX * Back + Of.WayY * Offs[C] * Half;
					Made.Y = Of.HeadY - Of.WayY * Back - Of.WayX * Offs[C] * Half;
					Made.Z = static_cast<float>(Level);
					const double In = C == 0 || C == 4 ? 0.0 : C == 2 ? 1.0 : 0.8;
					Made.Fresh = static_cast<float>(std::clamp(0.50 * Of.Strong * Peak * Peak * In, 0.0, 1.0));
					Made.Old = static_cast<float>(std::clamp(0.80 * Of.Strong * Peak * In, 0.0, 1.0));
				}
			}
			Shade(Out, First, Steps, Sides, By);
			Weave(Out, First, Steps, Sides, false, false, true);
		}

		/** The torn water where the sea closes over a ship going down (Battle/SeaClosing), in blocks of its net: only those in which any
		 * of it lies, or its whole breadth would be painted for nothing. */
		/** 0 to 1, wandering smoothly along a line. */
		float Wander(float X, uint32_t Seed)
		{
			auto At = [Seed](int32_t I)
			{
				uint32_t H = static_cast<uint32_t>(I) * 374761393u + Seed * 2246822519u;
				H = (H ^ (H >> 13)) * 1274126177u;
				return static_cast<float>((H ^ (H >> 16)) & 0xFFFFu) / 65535.0f;
			};
			const float F = std::floor(X), U = X - F;
			const int32_t I = static_cast<int32_t>(F);
			return At(I) + (At(I + 1) - At(I)) * U * U * (3.0f - 2.0f * U);
		}
		/** The water that stands up at the edge of a ship going down: from low on the sea its foam alone is a line, seen edge-on. Each
		 * is a small torn sheet that stands upright and turns to the eye; the lace on it is that of the sea before it, tipped up. */
		void LayLeaps(const FleetWake::Closing& Of, const Look& By, double Off, Sheet& Out)
		{
			const float Near = static_cast<float>(Ease(900.0, 550.0, Off)); // (further off they are under a point of the picture high)
			if (Of.Leaps.empty() || Near <= 0.0f)
			{
				return;
			}
			std::vector<std::pair<double, size_t>> Order;
			for (size_t K = 0; K < Of.Leaps.size(); ++K)
			{
				if (Of.Leaps[K].Up < 0.12f || Of.Leaps[K].White < 0.05f)
				{
					continue; // (just begun or all but over)
				}
				Order.push_back({ -std::hypot(Of.Leaps[K].X - By.EyeX, Of.Leaps[K].Y - By.EyeY), K });
			}
			std::sort(Order.begin(), Order.end()); // (the furthest first)
			// (from near the foot of each fades into the foam it stands in: a row more; from afar that is under a point of the picture)
			const bool bFoot = Off < 260.0;
			const int Rows = bFoot ? 4 : 3, Columns = bFoot ? 9 : 7;
			for (const auto& [Back, K] : Order)
			{
				const FleetWake::Closing::Leap& One = Of.Leaps[K];
				const double Far = std::max(-Back, 0.1), Fx = (One.X - By.EyeX) / Far, Fy = (One.Y - By.EyeY) / Far;
				// (they are for an eye low over the sea: one that looks down on the foam sees it lie there, and an upright sheet a few
				// metres off shows as one, a square with a ruled foot and a straight side where it goes into her plates)
				const float Low = static_cast<float>(Ease(0.26, 0.12, By.EyeZ / Far) * Ease(9.0, 28.0, Far));
				if (Low <= 0.0f)
				{
					continue;
				}
				const size_t First = Out.Points.size();
				for (int R = 0; R < Rows; ++R)
				{
					for (int C = 0; C < Columns; ++C)
					{
						const float U = 2.0f * static_cast<float>(C) / static_cast<float>(Columns - 1) - 1.0f, V = bFoot && R == 2 ? 0.22f : R >= 2 ? 0.0f : 1.0f - 0.5f * static_cast<float>(R);
						const float Round = 1.0f - U * U, Top = One.Up * std::pow(Round, 0.75f) * (0.20f + 0.70f * Wander(1.7f * U + 9.0f, One.Seed) + 0.45f * Wander(3.9f * U + 9.0f, One.Seed + 1u)), Up = Top * V;
						const double Aside = 0.5 * One.Wide * (U * (1.0 + 0.25 * V) + (Wander(4.5f, One.Seed + 2u) - 0.5) * V); // (it leans, one this way, one that)
						Point& P = Out.Points.emplace_back();
						// (a step before her side, so that it stands on the sea and not in her plates)
						P.X = One.X - 0.8 * Fx - Fy * Aside;
						P.Y = One.Y - 0.8 * Fy + Fx * Aside;
						P.Z = static_cast<float>(Level) + Up;
						P.AsideX = static_cast<float>(Fx) * Up;
						P.AsideY = static_cast<float>(Fy) * Up;
						const float White = Near * Low * One.White * std::min(1.6f * Round, 1.0f) * (bFoot && R == 3 ? 0.0f : 1.0f);
						P.Fresh = White * (1.0f - V * V);
						P.Old = 0.75f * White * (1.0f - V * V * V);
						Face(P, 0.0, 0.0, 1.0, By); // (as white as the foam it stands in: duller it would be smoke)
						P.Lit = std::clamp(P.Lit * (0.95f + 0.22f * V), 0.4f, 1.35f);
					}
				}
				Weave(Out, First, Rows, Columns, false, false, true);
			}
		}
		void LayClosing(const FleetWake::Closing& Of, const Look& By, Sheet& Out)
		{
			const double Off = std::max(std::hypot(Of.X + (0.5 * Of.Down * Of.WayX + 0.5 * Of.Over * Of.WayY) * Of.Cell - By.EyeX, Of.Y + (0.5 * Of.Down * Of.WayY - 0.5 * Of.Over * Of.WayX) * Of.Cell - By.EyeY, By.EyeZ), 1.0);
			const int Side = 8, Every = Off < 700.0 ? 1 : 2; // (far off every second point of it)
			auto At = [&Of](const std::vector<float>& Is, int R, int C) { return Is[static_cast<size_t>(std::clamp(R, 0, Of.Down - 1) * Of.Over + std::clamp(C, 0, Of.Over - 1))]; };
			for (int R0 = 0; R0 + 1 < Of.Down; R0 += Side)
			{
				for (int C0 = 0; C0 + 1 < Of.Over; C0 += Side)
				{
					float Most = 0.0f;
					for (int R = R0; R <= R0 + Side; ++R)
					{
						for (int C = C0; C <= C0 + Side; ++C)
						{
							Most = std::max({ Most, At(Of.Fresh, R, C), At(Of.Old, R, C) });
						}
					}
					if (Most < 0.012f)
					{
						continue;
					}
					const size_t First = Out.Points.size();
					const int Many = Side / Every + 1;
					for (int I = 0; I < Many; ++I)
					{
						for (int J = 0; J < Many; ++J)
						{
							const int R = std::min(R0 + Side - I * Every, Of.Down - 1), C = std::min(C0 + J * Every, Of.Over - 1);
							Point& P = Out.Points.emplace_back();
							P.X = Of.X + (Of.WayX * R + Of.WayY * C) * Of.Cell;
							P.Y = Of.Y + (Of.WayY * R - Of.WayX * C) * Of.Cell;
							const float Up = At(Of.Up, R, C);
							P.Z = static_cast<float>(Level) + Up;
							P.Fresh = At(Of.Fresh, R, C);
							P.Old = At(Of.Old, R, C);
							P.Water = static_cast<float>(0.85 * Ease(0.04, 0.35, Up));
							const double Along = (At(Of.Up, R + 1, C) - At(Of.Up, R - 1, C)) / (2.0 * Of.Cell), Beam = (At(Of.Up, R, C + 1) - At(Of.Up, R, C - 1)) / (2.0 * Of.Cell);
							const double Len = std::sqrt(1.0 + Along * Along + Beam * Beam);
							Face(P, -(Along * Of.WayX + Beam * Of.WayY) / Len, -(Along * Of.WayY - Beam * Of.WayX) / Len, 1.0 / Len, By);
						}
					}
					Weave(Out, First, Many, Many, false, false, true);
				}
			}
			LayLeaps(Of, By, Off, Out);
		}
	}

	double RunOf(double Long)
	{
		return std::clamp(5.0 * Long, 420.0, 1100.0);
	}

	void Corners(const Net& Of, int32_t* To)
	{
		const int Outer = Of.bRows ? Of.Down - 1 : Of.Over - 1, Inner = Of.bRows ? Of.Over - 1 : Of.Down - 1;
		for (int I = 0; I < Outer; ++I)
		{
			for (int J = 0; J < Inner; ++J)
			{
				const int R0 = Of.bRows ? I : J, C0 = Of.bRows ? J : I, R = Of.bDown ? Of.Down - 2 - R0 : R0, C = Of.bOver ? Of.Over - 2 - C0 : C0;
				const int32_t A = Of.First + R * Of.Over + C, B = A + 1, D = A + Of.Over, E = D + 1;
				for (const int32_t Corner : { A, D, E, A, E, B })
				{
					*To++ = Corner;
				}
			}
		}
	}

	namespace
	{
		/** The scene's ships, each with how near the eye she comes, in the order they are laid: the furthest first, for the sheets
		 * are laid over one another as they come. */
		std::vector<std::pair<double, size_t>> OrderOf(const FleetWake::Scene& Of, const Look& By)
		{
			std::vector<std::pair<double, size_t>> Order;
			for (size_t K = 0; K < Of.Ships.size(); ++K)
			{
				Order.push_back({ NearOf(Of.Ships[K], By), K });
			}
			std::sort(Order.begin(), Order.end(), [](const auto& A, const auto& B) { return A.first > B.first || (A.first == B.first && A.second < B.second); });
			return Order;
		}
	}

	void Lay(const FleetWake::Scene& Of, const Look& By, Sheet& Out)
	{
		Out.Clear();
		for (const FleetWake::Track& One : Of.Tracks)
		{
			LayTrack(One, By, Out);
		}
		for (const FleetWake::Closing& One : Of.Closings)
		{
			LayClosing(One, By, Out);
		}
		Way Line;
		std::vector<Row> Rows;
		for (const auto& [Near, K] : OrderOf(Of, By))
		{
			LayShip(Of.Ships[K], Of.Now, By, Near, Line, Rows, Out);
		}
	}

	void Pieces::Lay(const FleetWake::Scene& Of, const Look& By, const Hands& Run)
	{
		const std::vector<std::pair<double, size_t>> Order = OrderOf(Of, By);
		Used = static_cast<int>(Order.size()) + 1;
		if (Laid.size() < Order.size() + 1)
		{
			Laid.resize(Order.size() + 1);
		}
		Run(Used, [&](int Job)
		{
			// (the last piece first: the nearest ships have the most points, and none is left over to wait for at the end)
			const size_t Piece = Order.size() - static_cast<size_t>(Job);
			Sheet& Mine = Laid[Piece];
			Mine.bNets = true;
			Mine.Clear();
			if (Piece == 0)
			{
				for (const FleetWake::Track& One : Of.Tracks)
				{
					LayTrack(One, By, Mine);
				}
				for (const FleetWake::Closing& One : Of.Closings)
				{
					LayClosing(One, By, Mine);
				}
				return;
			}
			Way Line;
			std::vector<Row> Rows;
			LayShip(Of.Ships[Order[Piece - 1].second], Of.Now, By, Order[Piece - 1].first, Line, Rows, Mine);
		});
		Firsts.assign(1, 0);
		All.clear();
		for (size_t Piece = 0; Piece <= Order.size(); ++Piece)
		{
			for (Net One : Laid[Piece].Nets)
			{
				One.First += Firsts.back();
				All.push_back(One);
			}
			Firsts.push_back(Firsts.back() + static_cast<int32_t>(Laid[Piece].Points.size()));
		}
	}
}
