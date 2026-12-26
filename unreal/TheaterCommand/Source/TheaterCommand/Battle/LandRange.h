#pragma once

#include "Battle/LandScape.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace LandScape
{
	/**
	 * The mountains round a mountain province's battlefield (release 2, inside the trial "farhills"; the night of 26 December
	 * 2026). Tyrol, Savoy, the Carpathians, Norway, Bosnia and the Highlands were fought over on farmland whose skyline stood
	 * 60 to 120 m high: the Alps as a champaign's swells. Here a range stands beyond the field: wooded foothills from 350 m
	 * out, then ridges with their spurs and gullies, highest some 3.4 km out, where the haze lies in the valley and their
	 * tops stand clear of it (it halves every 100 m up). The valley opens along one line, so not every side is a wall, and
	 * the line lies more across the attack than along it: an army goes toward the mountains.
	 *
	 * Nothing here is under the men: it begins where no man fights and no rule looks. The ring's own points carry it, so it
	 * costs no triangle, no draw and no material. Its heights are read once onto a grid 25 m apart.
	 */
	class Range
	{
	public:
		/** What stands there. High: the main ridge over the valley's floor, metres. Sharp 0 (worn round) to 1 (horns and
		 * arêtes). TreeLine, SnowLine: metres over the valley's floor; no snow where SnowLine is over 3,000. */
		struct Kind
		{
			double High = 0.0, Sharp = 0.0, TreeLine = 400.0, SnowLine = 9999.0;
			/** How much readier its slopes are for a wood than the country round (1 as a northern range's, 0 none). */
			double Wooded = 1.0;
			Tone Rock = Rgb(114, 110, 102), Turf = Rgb(112, 116, 70);
		};

		/**
		 * The mountains of a mountain province by where it lies and the month; High 0 where the rules call the place anything
		 * else. (The snow line by month over the valley's floor, itself some hundreds of metres up; where snow lies in the
		 * valley too LandSnow whitens all of it.)
		 */
		static Kind KindOf(const LandField::Field& F)
		{
			Kind K;
			if (F.Terrain != "mountain") return K;
			const double Lat = F.Lat, Lon = F.Lon;
			const int M = std::clamp(F.Month, 1, 12) - 1;
			constexpr double No = 9999.0;
			static constexpr double AlpSnow[12] = { 150, 150, 200, 380, 600, 820, 1000, 1080, 940, 640, 330, 180 };
			static constexpr double FellSnow[12] = { 80, 80, 90, 160, 300, 430, 560, 700, 560, 330, 170, 100 };
			static constexpr double LowSnow[12] = { 180, 180, 260, 470, 720, No, No, No, No, 860, 450, 220 };
			static constexpr double SouthSnow[12] = { 380, 380, 480, 680, No, No, No, No, No, No, 680, 440 };
			if (Lat >= 57.8 && Lon >= 4.5)
			{
				// Scandinavia's fells, worn round; past the Arctic Circle the coast's horns; Finnmark's bare plateau
				const bool bHorns = Lat >= 65.5 && Lat < 69.4;
				K = Lat >= 69.4 ? Kind{ 360.0, 0.1, 70.0 } : bHorns ? Kind{ 760.0, 0.8, 190.0 } : Kind{ 620.0, 0.3, 290.0 };
				K.SnowLine = FellSnow[M] - (Lat >= 65.5 ? 40.0 : 0.0);
				K.Rock = Rgb(106, 106, 104);
				K.Turf = M >= 8 && M <= 9 ? Rgb(134, 104, 62) : Rgb(112, 114, 76);
			}
			else if (Lat >= 51.0 && Lon < 0.0)
			{
				// the Highlands and Snowdonia: heather and grass, hardly a tree
				K = Kind{ 430.0, 0.2, 80.0 };
				K.SnowLine = LowSnow[M];
				K.Rock = Rgb(102, 100, 96);
				K.Turf = M == 7 || M == 8 ? Rgb(116, 90, 88) : Rgb(108, 98, 66);
			}
			else if (Lat >= 44.4 && Lat < 48.2 && Lon >= 5.0 && Lon < 15.7)
			{
				// the Alps
				K = Kind{ 950.0, 1.0, 430.0, AlpSnow[M] };
				K.Rock = Lon >= 11.0 && Lat < 47.0 ? Rgb(136, 128, 116) : Rgb(112, 110, 106);
				K.Turf = Rgb(110, 122, 64);
			}
			else if (Lon >= 38.5 && Lon < 49.5 && Lat >= 40.8)
			{
				// the Caucasus
				K = Kind{ 1000.0, 0.9, 470.0, AlpSnow[M] + 90.0 };
				K.Rock = Rgb(110, 106, 100);
				K.Turf = Rgb(122, 124, 70);
			}
			else if (Lat >= 44.6 && Lon >= 15.7)
			{
				// the Carpathians: wooded nearly to their tops
				K = Kind{ 600.0, 0.35, 510.0, LowSnow[M] };
				K.Turf = Rgb(114, 118, 66);
			}
			else if (Lon >= 26.0 && Lat >= 28.0)
			{
				// Anatolia, Kurdistan, Persia, the Lebanon: bare and brown, white in the winter
				K = Kind{ 780.0, 0.55, 420.0, LowSnow[M] + 60.0 };
				K.Wooded = 0.12;
				K.Rock = Rgb(134, 118, 98);
				K.Turf = M >= 2 && M <= 4 ? Rgb(126, 124, 78) : Rgb(152, 138, 98);
			}
			else if (Lat < 37.2 && Lon < 11.6)
			{
				// the Atlas and the sierras' southern feet
				K = Kind{ 760.0, 0.5, 420.0, SouthSnow[M] };
				K.Wooded = 0.25;
				K.Rock = Lat < 33.0 ? Rgb(138, 104, 82) : Rgb(134, 122, 104);
				K.Turf = Rgb(138, 124, 86);
			}
			else
			{
				// the Apennines, the Dinaric Alps, Pindus, Spain's and the islands' sierras: pale limestone over woods and scrub
				K = Kind{ Lat >= 41.0 ? 700.0 : 640.0, 0.5, 420.0, Lat >= 41.0 ? LowSnow[M] + 60.0 : SouthSnow[M] };
				K.Wooded = Lat >= 41.0 ? 0.75 : 0.4;
				K.Rock = Rgb(138, 132, 118);
				K.Turf = Lat >= 41.0 ? Rgb(114, 114, 72) : Rgb(126, 120, 84);
			}
			return K;
		}

		bool Any() const { return Of.High > 0.0; }
		const Kind& What() const { return Of; }

		void Lay(const Kind& K, double Wide, double Deep, uint64_t InSeed)
		{
			Of = K;
			W = Wide;
			D = Deep;
			Seed = InSeed ^ 0x4A26E;
			if (!Any()) return;
			// (the valley's line: within 40 degrees of the front, the way the two armies stand along)
			const double Way = 0.7 * (2.0 * Unit(Hash(Seed, 1)) - 1.0);
			C = std::cos(Way);
			S = std::sin(Way);
			NX = static_cast<int>((W + 2.0 * Reach) / Step) + 2;
			NY = static_cast<int>((D + 2.0 * Reach) / Step) + 2;
			Up.resize(static_cast<size_t>(NX) * static_cast<size_t>(NY));
			for (int J = 0; J < NY; ++J)
				for (int I = 0; I < NX; ++I) Up[static_cast<size_t>(J) * NX + I] = static_cast<float>(Raise(-Reach + I * Step, -Reach + J * Step));
		}

		/** Metres over the valley's floor; and how steep it lies there (rise over run). */
		double At(double X, double Y, double* OutSlope = nullptr) const
		{
			if (OutSlope) *OutSlope = 0.0;
			if (!Any() || Outside(X, Y) <= From) return 0.0;
			const double U = std::clamp((X + Reach) / Step, 0.0, NX - 1.001), V = std::clamp((Y + Reach) / Step, 0.0, NY - 1.001);
			const int I = static_cast<int>(U), J = static_cast<int>(V);
			const double A = U - I, B = V - J;
			const float *Low = &Up[static_cast<size_t>(J) * NX + I], *Far = Low + NX;
			if (OutSlope) *OutSlope = std::hypot((Low[1] - Low[0]) * (1.0 - B) + (Far[1] - Far[0]) * B, (Far[0] - Low[0]) * (1.0 - A) + (Far[1] - Low[1]) * A) / Step;
			return (Low[0] * (1.0 - A) + Low[1] * A) * (1.0 - B) + (Far[0] * (1.0 - A) + Far[1] * A) * B;
		}

		/** How much readier a place is for a wood than the open country (LandField's woods stand where their noise is over
		 * WoodsEdge): the slopes are wooded, the woods thin out toward the tree line and none stands over it. */
		double Woods(double X, double Y) const
		{
			const double E = At(X, Y);
			if (E <= 12.0) return 0.0;
			const double Line = Of.TreeLine * (1.0 + 0.3 * Noise(X / 420.0, Y / 420.0, Seed ^ 0x71) + 0.2 * Noise(X / 150.0, Y / 150.0, Seed ^ 0x74));
			return 0.36 * Of.Wooded * Smooth(12.0, 90.0, E) * Smooth(1.0, 0.72, E / Line) - 2.5 * Smooth(0.8, 1.05, E / Line);
		}

		/** The ground there (Base: what the country lays on level land; N1 and Broad its noises): turf over the valley's
		 * fields (Turfed of it), bare rock where it is steep and high, old snow in the hollows and on the tops over the snow line. */
		Tone Paint(const Tone& Base, double X, double Y, double N1, double Broad, double Turfed = 1.0) const
		{
			double Slope = 0.0;
			const double E = At(X, Y, &Slope);
			if (E <= 8.0) return Base;
			const double Patch = Noise(X / 130.0, Y / 130.0, Seed ^ 0x72), Fine = Noise(X / 60.0, Y / 60.0, Seed ^ 0x73);
			Tone T = Mixed(Base, Varied(Of.Turf, 1.0 + 0.16 * Patch + 0.06 * N1, 0.03 * Broad), Turfed * Smooth(20.0, 90.0, E));
			// (screes and cliffs: the sharper the range, the sooner)
			const double Bare = Smooth(0.62 - 0.2 * Of.Sharp, 0.95 - 0.25 * Of.Sharp, Slope + 0.16 * Patch + 0.1 * Fine) * Smooth(60.0, 200.0, E);
			const double Top = (0.35 + 0.55 * Of.Sharp) * Smooth(1.05, 1.7, E / Of.TreeLine + 0.25 * Patch);
			T = Mixed(T, Varied(Of.Rock, 1.0 + 0.12 * Fine + 0.1 * Patch, 0.0), std::max(Bare, Top));
			if (Of.SnowLine < 3000.0)
			{
				const double Lies = Smooth(-70.0, 110.0, E - Of.SnowLine + 90.0 * Patch + 40.0 * Fine) * (1.0 - 0.75 * Smooth(0.7, 1.15, Slope));
				T = Mixed(T, Rgb(226, 230, 238), 0.94 * Lies);
			}
			return T;
		}

	private:
		static constexpr double From = 350.0, Reach = 5050.0, Step = 25.0;
		Kind Of;
		double W = 0.0, D = 0.0, C = 1.0, S = 0.0;
		uint64_t Seed = 1;
		int NX = 0, NY = 0;
		std::vector<float> Up;

		double Outside(double X, double Y) const { return std::hypot(std::max({ 0.0, -X, X - W }), std::max({ 0.0, -Y, Y - D })); }

		/** Ridges: 1 on a crest's line, falling to 0; an edge on a sharp range, worn round on an old one. */
		double Crest(double X, double Y, double Apart, uint64_t K) const
		{
			const double V = Noise(X / Apart, Y / Apart, K), Worn = 0.2 * (1.0 - Of.Sharp);
			const double N = 1.0 - std::min(1.0, 1.55 * (std::sqrt(V * V + Worn * Worn) - Worn));
			return N * (0.55 * N + 0.45);
		}

		double Raise(double X, double Y) const
		{
			const double Out = Outside(X, Y);
			if (Out <= From) return 0.0;
			// (bent, so no crest runs straight and no lattice shows)
			const double BX = X + 260.0 * Noise(X / 1300.0, Y / 1300.0, Seed ^ 1), BY = Y + 260.0 * Noise(X / 1300.0 + 5.3, Y / 1300.0 - 3.1, Seed ^ 2);
			// the valley's mouth: along its line the ranges stand apart, low hills between them
			const double MX = X - 0.5 * W, MY = Y - 0.5 * D, Along = std::fabs(MX * C + MY * S), Across = std::fabs(-MX * S + MY * C);
			const double Wall = 0.2 + 0.8 * Smooth(0.18, 0.62, Across / std::max(1.0, Along + 0.35 * Across));
			// foothills, then the range: up to its first ridge some 3.4 km out, behind it a little lower
			const double Foot = (18.0 + 0.09 * Of.High * Crest(BX, BY, 620.0, Seed ^ 3)) * Smooth(From, 1100.0, Out);
			const double Swing = Out + 420.0 * Noise(X / 1700.0, Y / 1700.0, Seed ^ 4);
			const double Rise = std::pow(Smooth(900.0, 3700.0, Swing), 1.25) * (1.0 - 0.3 * Smooth(3900.0, 5000.0, Swing));
			const double Big = Crest(BX, BY, 1500.0, Seed ^ 5), Spur = Crest(BX, BY, 640.0, Seed ^ 6), Gully = Crest(BX, BY, 270.0, Seed ^ 7);
			const double Body = 0.34 + 0.40 * Big + (0.17 + 0.05 * Of.Sharp) * Spur * (0.4 + 0.6 * Big) + (0.04 + 0.05 * Of.Sharp) * Gully;
			const double Peaks = 1.0 + (0.14 + 0.22 * Of.Sharp) * Noise(X / 1150.0, Y / 1150.0, Seed ^ 8);
			return Wall * (Foot + Of.High * Rise * Body * Peaks);
		}
	};
}
