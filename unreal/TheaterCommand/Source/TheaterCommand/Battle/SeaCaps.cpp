#include "Battle/SeaCaps.h"

#include <algorithm>
#include <cmath>

namespace SeaCaps
{
	namespace
	{
		/** A steady run of numbers from 0 to 1 (xorshift), the same on every machine. */
		struct Rolls
		{
			uint64_t State;
			double Next()
			{
				State ^= State >> 12;
				State ^= State << 25;
				State ^= State >> 27;
				return static_cast<double>((State * 2685821657736338717ull) >> 11) / 9007199254740992.0;
			}
		};

		double Eased(double X)
		{
			const double T = std::clamp(X, 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}

		/** A field of soft lumps, 0 to 1, Across by Down of them to the picture, repeating with it. */
		class Lumps
		{
		public:
			Lumps(int InAcross, int InDown, uint64_t Seed)
				: Across(std::max(InAcross, 2)), Down(std::max(InDown, 2)), Values(static_cast<size_t>(Across) * static_cast<size_t>(Down))
			{
				Rolls Roll{ Seed };
				for (float& Value : Values)
				{
					Value = static_cast<float>(Roll.Next());
				}
			}
			/** U and V from 0 to 1 over the picture (and past it). */
			double At(double U, double V) const
			{
				const double X = (U - std::floor(U)) * Across, Y = (V - std::floor(V)) * Down;
				const int X0 = std::min(static_cast<int>(X), Across - 1), Y0 = std::min(static_cast<int>(Y), Down - 1), X1 = (X0 + 1) % Across, Y1 = (Y0 + 1) % Down;
				const double Fx = Eased(X - X0), Fy = Eased(Y - Y0);
				return (Is(X0, Y0) * (1.0 - Fx) + Is(X1, Y0) * Fx) * (1.0 - Fy) + (Is(X0, Y1) * (1.0 - Fx) + Is(X1, Y1) * Fx) * Fy;
			}

		private:
			double Is(int X, int Y) const { return static_cast<double>(Values[static_cast<size_t>(Y) * static_cast<size_t>(Across) + static_cast<size_t>(X)]); }
			int Across, Down;
			std::vector<float> Values;
		};

		uint8_t Byte(double Value)
		{
			return static_cast<uint8_t>(std::lround(std::clamp(Value, 0.0, 1.0) * 255.0));
		}
	}

	std::vector<uint8_t> Make(int Size, double TileMetres, int Count)
	{
		Size = std::max(Size, 16);
		TileMetres = std::max(TileMetres, 1.0);
		const size_t Points = static_cast<size_t>(Size) * static_cast<size_t>(Size);
		const double PerMetre = Size / TileMetres;
		std::vector<float> Cover(Points, 0.0f), When(Points, 0.0f), Along(Points, 0.0f);
		// (whose each point is: 0 nobody's, or a wave's number, its bare surroundings too)
		std::vector<int> Whose(Points, 0);
		auto Cells = [TileMetres](double Metres) { return static_cast<int>(std::lround(TileMetres / Metres)); };
		// (the tearing: lumps of a metre and a half, of six tenths and of a quarter; the foam behind, drawn out down the wind)
		const Lumps Broad(Cells(1.6), Cells(1.4), 0x3A11ull), Fine(Cells(0.62), Cells(0.56), 0x3A12ull), Finest(Cells(0.3), Cells(0.27), 0x3A13ull);
		const Lumps Threads(Cells(4.2), Cells(0.7), 0x3A14ull), Strands(Cells(1.7), Cells(0.33), 0x3A15ull);
		Rolls Roll{ 0x5EACA950F0A3DC1ull };
		auto Point = [Size](int U, int V)
		{
			return static_cast<size_t>(((V % Size) + Size) % Size) * static_cast<size_t>(Size) + static_cast<size_t>(((U % Size) + Size) % Size);
		};
		const int Clear = std::max(2, static_cast<int>(std::lround(PerMetre)));
		std::vector<float> Foam;
		for (int Number = 1; Number <= Count; ++Number)
		{
			// How long its crest is across the wind (most of two to four metres, a few of ten to twelve), how deep the white
			// water on it, how far its foam trails; bent, its ends behind its middle, more to one side than to the other.
			const double Length = 1.6 + 11.0 * std::pow(Roll.Next(), 1.9), Deep = 0.3 + Length * (0.09 + 0.11 * Roll.Next()), Tail = 1.5 + Length * (0.7 + 1.4 * Roll.Next());
			const double Bend = Length * (0.10 + 0.34 * Roll.Next()), Slant = Length * 0.5 * (Roll.Next() - 0.5), Strong = 0.62 + 0.38 * Roll.Next(), Phase = Roll.Next();
			const double Long = Deep + Tail + Bend + std::fabs(Slant) * 0.5 + 0.8, Half = 0.62 * Length + 0.5;
			const int Back = static_cast<int>(std::ceil(Long * PerMetre)), Flank = static_cast<int>(std::ceil(Half * PerMetre)), Ahead = static_cast<int>(std::ceil(0.6 * PerMetre));
			const int Wide = Back + Ahead + 1, High = 2 * Flank + 1;
			for (int Try = 0; Try < 24; ++Try)
			{
				// (gathered in groups: a place is likelier where the broad swell of a slow pattern stands high)
				const double PlaceU = Roll.Next(), PlaceV = Roll.Next(), Swell = 0.5 + 0.25 * std::sin(6.283185307 * (3.0 * PlaceU + PlaceV)) + 0.25 * std::sin(6.283185307 * (2.0 * PlaceV - 5.0 * PlaceU) + 1.3);
				if (Roll.Next() > 0.25 + 0.75 * Swell)
				{
					continue;
				}
				const int U0 = static_cast<int>(PlaceU * Size), V0 = static_cast<int>(PlaceV * Size);
				bool bFree = true;
				for (int V = -Flank - Clear; V <= Flank + Clear && bFree; V += 2)
				{
					for (int U = -Back - Clear; U <= Ahead + Clear; U += 2)
					{
						if (Whose[Point(U0 + U, V0 + V)] != 0)
						{
							bFree = false;
							break;
						}
					}
				}
				if (!bFree)
				{
					continue;
				}
				Foam.assign(static_cast<size_t>(Wide) * static_cast<size_t>(High), 0.0f);
				for (int V = -Flank; V <= Flank; ++V)
				{
					for (int U = -Back; U <= Ahead; ++U)
					{
						const double PicU = static_cast<double>(U0 + U) / Size, PicV = static_cast<double>(V0 + V) / Size;
						const double Lump = Broad.At(PicU, PicV), Bubble = Fine.At(PicU, PicV), Grain = Finest.At(PicU, PicV);
						// (its own line wanders by a third of a metre and more, so neither its front nor its ends are ruled)
						const double Aside = V / PerMetre + 0.5 * (Lump - 0.5), Share = Aside / (0.5 * Length), Off = Share * Share;
						const double Front = -(Bend * Off + Slant * Share * 0.5) + 0.9 * (Bubble - 0.5) + 0.7 * (Lump - 0.5);
						const double Behind = Front - U / PerMetre; // (metres behind the crest's front)
						if (Behind < -0.3 || Off >= 1.35)
						{
							continue;
						}
						const double Taper = std::max(1.0 - Off, 0.0), Thick = Deep * (0.25 + 0.75 * Taper);
						const double Rises = Eased((Behind + 0.12) / 0.35), Crest = Rises * std::exp(-std::pow(std::max(Behind, 0.0) / Thick, 1.6)) * std::sqrt(Taper);
						// (the foam it leaves: threads down the wind, thinner the farther back and toward its sides)
						const double Away = Behind / Tail, Trails = Behind > 0.0 ? 0.78 * std::exp(-1.5 * Away) * Eased(1.35 - Off) * Eased((1.15 - Away) / 0.5) : 0.0;
						const double Holes = 0.45 * Lump + 0.35 * Bubble + 0.20 * Grain, Lines = 0.55 * Threads.At(PicU, PicV) + 0.45 * Strands.At(PicU, PicV);
						const double White = std::clamp((1.75 * Crest - Holes) / 0.42, 0.0, 1.0), Grey = 0.62 * std::clamp((1.30 * Trails - 0.75 * Lines - 0.25 * Holes) / 0.30 + 0.25 * Trails, 0.0, 1.0);
						Foam[static_cast<size_t>(V + Flank) * static_cast<size_t>(Wide) + static_cast<size_t>(U + Back)] = static_cast<float>(Strong * std::max(White, Grey));
					}
				}
				for (int V = -Flank - Clear; V <= Flank + Clear; ++V)
				{
					for (int U = -Back - Clear; U <= Ahead + Clear; ++U)
					{
						const size_t P = Point(U0 + U, V0 + V);
						Whose[P] = Number;
						When[P] = static_cast<float>(Phase);
						// (how far along it: the crest runs down the wind over it, its bent front all at once)
						const double Aside = V / PerMetre / (0.5 * Length), Behind = -(Bend * std::min(Aside * Aside, 1.5) + Slant * Aside * 0.5) - U / PerMetre;
						Along[P] = static_cast<float>(std::clamp(1.0 - Behind / (Deep + Tail), 0.0, 1.0));
						if (V >= -Flank && V <= Flank && U >= -Back && U <= Ahead)
						{
							Cover[P] = Foam[static_cast<size_t>(V + Flank) * static_cast<size_t>(Wide) + static_cast<size_t>(U + Back)];
						}
					}
				}
				break;
			}
		}
		std::vector<uint8_t> Out(Points * 4);
		for (int V = 0; V < Size; ++V)
		{
			for (int U = 0; U < Size; ++U)
			{
				const size_t P = static_cast<size_t>(V) * static_cast<size_t>(Size) + static_cast<size_t>(U);
				const double PicU = (U + 0.5) / Size, PicV = (V + 0.5) / Size;
				Out[P * 4 + 0] = Byte(static_cast<double>(Cover[P]));
				Out[P * 4 + 1] = Byte(static_cast<double>(When[P]));
				Out[P * 4 + 2] = Byte(static_cast<double>(Along[P]));
				Out[P * 4 + 3] = Byte((0.6 * Broad.At(PicU, PicV) + 0.4 * Fine.At(PicU, PicV) - 0.5) * 1.8 + 0.5);
			}
		}
		return Out;
	}
}
