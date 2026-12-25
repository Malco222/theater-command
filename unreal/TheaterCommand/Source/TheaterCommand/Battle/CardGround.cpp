#include "Battle/CardGround.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace CardGround
{
	namespace
	{
		struct Ink
		{
			double R = 0.0, G = 0.0, B = 0.0;
			Ink operator*(double S) const { return { R * S, G * S, B * S }; }
			Ink Toward(const Ink& To, double Share) const { return { R + (To.R - R) * Share, G + (To.G - G) * Share, B + (To.B - B) * Share }; }
		};

		double Clamp01(double V) { return std::clamp(V, 0.0, 1.0); }
		double Smooth(double From, double To, double V)
		{
			const double T = Clamp01((V - From) / (To - From));
			return T * T * (3.0 - 2.0 * T);
		}

		// ------------------------------------------------------------------ chance, the same every time

		double Chance(int64_t X, int64_t Y, uint32_t Seed)
		{
			uint64_t H = static_cast<uint64_t>(X) * 0x9E3779B97F4A7C15ull ^ static_cast<uint64_t>(Y) * 0xC2B2AE3D27D4EB4Full ^ static_cast<uint64_t>(Seed) * 0x165667B19E3779F9ull;
			H ^= H >> 32;
			H *= 0xD6E8FEB86659FD93ull;
			H ^= H >> 32;
			H *= 0xD6E8FEB86659FD93ull;
			H ^= H >> 32;
			return static_cast<double>(H >> 11) * 0x1.0p-53;
		}

		/** Soft patches about one unit wide, 0 to 1. */
		double Patches(double X, double Y, uint32_t Seed)
		{
			const double FX = std::floor(X), FY = std::floor(Y);
			const int64_t IX = static_cast<int64_t>(FX), IY = static_cast<int64_t>(FY);
			const double U = Smooth(0.0, 1.0, X - FX), V = Smooth(0.0, 1.0, Y - FY);
			const double Low = Chance(IX, IY, Seed) * (1.0 - U) + Chance(IX + 1, IY, Seed) * U;
			const double High = Chance(IX, IY + 1, Seed) * (1.0 - U) + Chance(IX + 1, IY + 1, Seed) * U;
			return Low * (1.0 - V) + High * V;
		}

		/** The same with finer ones laid over them, each half as strong; about 0.5 in the mean. */
		double Cloudy(double X, double Y, int Layers, uint32_t Seed)
		{
			double Sum = 0.0, Weight = 0.0, Share = 1.0;
			for (int K = 0; K < Layers; ++K)
			{
				Sum += Share * Patches(X, Y, Seed + static_cast<uint32_t>(K) * 71u);
				Weight += Share;
				Share *= 0.5;
				// (each layer turned a little, so that no grid shows)
				const double Turned = X * 1.6 - Y * 1.2;
				Y = X * 1.2 + Y * 1.6;
				X = Turned;
			}
			return Sum / Weight;
		}

		// ------------------------------------------------------------------ the inks, as they are wanted on the screen

		const Ink Mud{ 101.0, 91.0, 73.0 }, WetMud{ 66.0, 59.0, 48.0 }, DryMud{ 128.0, 118.0, 97.0 }, Grass{ 92.0, 91.0, 66.0 };
		const Ink FieldHaze{ 160.0, 156.0, 146.0 }, FarWood{ 112.0, 114.0, 104.0 }, NearWood{ 88.0, 91.0, 78.0 };
		const Ink LowSky{ 178.0, 175.0, 167.0 }, GreySky{ 138.0, 142.0, 146.0 }, DarkSky{ 104.0, 109.0, 116.0 };

		const Ink Country{ 104.0, 111.0, 96.0 }, CountryDark{ 82.0, 92.0, 84.0 }, CountryPale{ 128.0, 127.0, 106.0 }, AirHaze{ 134.0, 146.0, 157.0 };
		const Ink CloudLit{ 190.0, 188.0, 183.0 }, CloudShade{ 132.0, 140.0, 150.0 };

		const Ink Water{ 72.0, 84.0, 87.0 }, WaterDark{ 48.0, 59.0, 63.0 }, WaterPale{ 112.0, 124.0, 126.0 }, Foam{ 186.0, 191.0, 188.0 };
		const Ink SeaHaze{ 156.0, 161.0, 162.0 }, SeaLowSky{ 174.0, 175.0, 172.0 }, SeaSky{ 134.0, 141.0, 147.0 }, SeaDarkSky{ 100.0, 107.0, 115.0 };

		// ------------------------------------------------------------------ the sheets

		// Everything is in the machine's own size. The cameras look down at a tank or a ship by 21 degrees through a lens of 20:
		// no true horizon is ever in their pictures. So the ground goes into its haze within FarEdge and a wall stands there,
		// painted with the far woods and the sky, which puts a horizon behind her upper works.
		constexpr double PatchEdge = 1.32;  // the round piece that turns with her
		constexpr double PlainFrom = 0.86, PlainTo = 1.24; // over which its broad patches fade, so that it can turn within the rest
		constexpr double FarEdge = 2.05, NearEdge = -1.9, SideEdge = 2.6;
		constexpr double WallTop = 1.7;

		void Add(Sheet& S, double X, double Y, double Z, const Ink& C, double Stops)
		{
			for (const double V : { X, Y, Z }) { S.At.push_back(static_cast<float>(V)); }
			const double Wanted[3] = { C.R, C.G, C.B };
			uint8_t Paint[4];
			PaintFor(Wanted, Stops, Paint);
			S.Colour.insert(S.Colour.end(), Paint, Paint + 4);
		}

		/** Triangles between Rows of Across points each, seen from the side that Way points to. */
		void Weave(Sheet& S, uint32_t First, uint32_t Rows, uint32_t Across, const double Way[3])
		{
			for (uint32_t R = 0; R + 1 < Rows; ++R)
			{
				for (uint32_t C = 0; C + 1 < Across; ++C)
				{
					const uint32_t A = First + R * Across + C, B = A + 1, D = A + Across, E = D + 1;
					for (const auto& T : { std::array<uint32_t, 3>{ A, B, D }, std::array<uint32_t, 3>{ B, E, D } })
					{
						const float *P = &S.At[T[0] * 3], *Q = &S.At[T[1] * 3], *O = &S.At[T[2] * 3];
						const double U[3] = { double(Q[0]) - P[0], double(Q[1]) - P[1], double(Q[2]) - P[2] }, V[3] = { double(O[0]) - P[0], double(O[1]) - P[1], double(O[2]) - P[2] };
						const double Seen = (U[1] * V[2] - U[2] * V[1]) * Way[0] + (U[2] * V[0] - U[0] * V[2]) * Way[1] + (U[0] * V[1] - U[1] * V[0]) * Way[2];
						S.Corners.insert(S.Corners.end(), { T[0], Seen >= 0.0 ? T[1] : T[2], Seen >= 0.0 ? T[2] : T[1] });
					}
				}
			}
		}

		/** The field's mud at a place; Broad: how much of its broad patches is left there. */
		Ink MudAt(double X, double Y, double Broad)
		{
			const double Wide = (Cloudy(X * 2.6, Y * 2.6, 3, 11u) - 0.5) * 2.0 * Broad;
			const double Fine = Cloudy(X * 13.0, Y * 13.0, 3, 23u) - 0.5;
			const double Turf = Smooth(0.10, 0.55, (Cloudy(X * 1.9 + 7.0, Y * 1.9, 4, 37u) - 0.5) * 2.4 * Broad + Fine * 0.5);
			Ink C = Wide > 0.0 ? Mud.Toward(DryMud, std::min(1.0, Wide * 1.5)) : Mud.Toward(WetMud, std::min(1.0, -Wide * 1.3));
			C = C.Toward(Grass, 0.65 * Turf);
			// (clods and stones: a pale top and its own shade beside it, which is what keeps mud from looking like smoke)
			const auto Clods = [](double PX, double PY) { return Cloudy(PX * 31.0, PY * 31.0, 2, 29u); };
			const double Clod = Clods(X, Y) - Clods(X - 0.012, Y - 0.010);
			return C * (1.0 + 0.55 * Fine + 1.1 * Clod + 0.12 * (Chance(static_cast<int64_t>(std::floor(X * 400.0)), static_cast<int64_t>(std::floor(Y * 400.0)), 5u) - 0.5));
		}

		/** The sea at a place, from a ship's deck an hour before rain: short steep waves across the wind, a few of them breaking. */
		Ink WaterAt(double X, double Y, double Broad)
		{
			// (the waves run across a line a little off her course; each is some six times as wide as it is long)
			const double Along = X * 0.80 + Y * 0.60, Side = -X * 0.60 + Y * 0.80;
			const double Bent = Along + 0.05 * Cloudy(X * 3.0, Y * 3.0, 2, 3u);
			// (where the piece that turns with her meets the rest they run no way at all, so that no seam shows as she turns)
			const double Any = 1.15 * (Cloudy(X * 14.0, Y * 14.0, 3, 47u) - 0.5);
			const double Wave = Any + (Cloudy(Bent * 17.0, Side * 4.0, 2, 41u) - 0.5 - Any) * Broad, Chop = Any + (Cloudy(Bent * 34.0, Side * 11.0, 2, 59u) - 0.5 - Any) * Broad;
			const double Swell = (Cloudy(X * 2.0, Y * 2.0, 2, 67u) - 0.5) * Broad;
			const double High = Wave * 1.5 + Chop * 0.9 + Swell * 0.6;
			Ink C = High > 0.0 ? Water.Toward(WaterPale, std::min(1.0, High * 1.5)) : Water.Toward(WaterDark, std::min(1.0, -High * 1.7));
			const double Breaks = Smooth(0.50, 0.72, Wave * 1.6 + Chop * 0.6) * Smooth(0.52, 0.70, Cloudy(X * 5.0, Y * 5.0, 2, 83u));
			return C.Toward(Foam, 0.75 * Breaks);
		}

		/** The far wall of a field or a sea: Side across the picture, Up over the ground. */
		Ink WallAt(Place Of, double Side, double Up)
		{
			const bool bSea = Of == Place::Sea;
			const Ink &Haze = bSea ? SeaHaze : FieldHaze, &Low = bSea ? SeaLowSky : LowSky, &Grey = bSea ? SeaSky : GreySky, &Dark = bSea ? SeaDarkSky : DarkSky;
			Ink C = Haze.Toward(Low, Smooth(0.0, 0.10, Up)).Toward(Grey, Smooth(0.10, 0.42, Up)).Toward(Dark, Smooth(0.36, 1.0, Up));
			// (long flat clouds, darker underneath, thinner toward the horizon)
			const double Cloud = Cloudy(Side * 1.3 + 3.0, Up * 4.6, 4, 101u) - 0.5;
			C = C * (1.0 + Cloud * 0.75 * Smooth(0.03, 0.30, Up));
			if (!bSea)
			{
				// (two lines of far woods in the haze, the nearer one lower and darker)
				const double Far = 0.060 + 0.075 * Cloudy(Side * 2.2, 0.0, 4, 131u), Near = 0.016 + 0.070 * Smooth(0.35, 0.75, Cloudy(Side * 3.1 + 9.0, 0.0, 3, 149u)) + 0.022 * Cloudy(Side * 23.0, 0.0, 2, 151u);
				// (both stand in ground mist, so that the floor runs into the wall and no edge shows)
				const double Clear = Smooth(-0.004, 0.034, Up);
				C = C.Toward(FarWood, 0.55 * (0.35 + 0.65 * Clear) * Clear * (1.0 - Smooth(Far - 0.016, Far + 0.010, Up)));
				C = C.Toward(NearWood, 0.80 * Clear * (1.0 - Smooth(Near - 0.012, Near + 0.008, Up)));
			}
			return C;
		}

		/** The sky about an aircraft, looked down through: U across her picture and V up it. */
		Ink SkyAt(double U, double V)
		{
			// (the country far below, its fields run together by the haze, which closes over them toward the picture's top)
			const double Field = Cloudy(U * 2.4 + V * 0.7, V * 4.4, 3, 173u) - 0.5, Seam = Cloudy(U * 7.0 - V * 2.0, V * 13.0, 2, 179u) - 0.5;
			Ink C = Field + 0.4 * Seam > 0.0 ? Country.Toward(CountryPale, std::min(1.0, (Field + 0.4 * Seam) * 3.2)) : Country.Toward(CountryDark, std::min(1.0, -(Field + 0.4 * Seam) * 3.2));
			C = C.Toward(AirHaze, 0.52 + 0.48 * Smooth(-0.75, 0.42, V));
			// (broken cloud, lit from above: its upper edge pale, its foot in its own shade)
			const auto Bank = [](double X, double Y) { return Cloudy(X * 1.55 + 1.0, Y * 2.9 + 4.0, 5, 191u); };
			const double Here = Bank(U, V), Over = Bank(U, V + 0.075);
			const double Thick = Smooth(0.50, 0.66, Here + 0.05 * V);
			const double Lit = Clamp01(0.55 + (Here - Over) * 5.5);
			return C.Toward(CloudShade.Toward(CloudLit, Lit), 0.86 * Thick);
		}
	}

	// The round piece that turns with her: where its points lie, and its mud or water before she is set on it, the same for every
	// machine and so worked out once.
	namespace
	{
		constexpr uint32_t Rings = 74, Spokes = 264;
		struct Bare
		{
			std::vector<double> At; // two a point
			std::vector<Ink> Of;
		};
		Bare BareOf(Place Of)
		{
			Bare Out;
			for (uint32_t R = 0; R <= Rings; ++R)
			{
				const double Far = PatchEdge * std::pow(static_cast<double>(R) / Rings, 0.82), Broad = 1.0 - Smooth(PlainFrom, PlainTo, Far); // (finer where she does not hide it)
				for (uint32_t K = 0; K <= Spokes; ++K)
				{
					const double Turn = 6.283185307179586 * (K % Spokes) / Spokes, X = Far * std::cos(Turn), Y = Far * std::sin(Turn);
					Out.At.insert(Out.At.end(), { X, Y });
					Out.Of.push_back(Of == Place::Sea ? WaterAt(X, Y, Broad) : MudAt(X, Y, Broad));
				}
			}
			return Out;
		}
		const Bare& BareGround()
		{
			static const Bare Made = BareOf(Place::Field);
			return Made;
		}
		const Bare& BareWater()
		{
			static const Bare Made = BareOf(Place::Sea);
			return Made;
		}
	}

	// The paint against the screen, from the Mac's own pictures of 25 December 2026 (build-hungary, build-romania: the soldiers'
	// meadow, haze and sky, whose paints are known). The studio's lamp and lens lift a middling paint about threefold, the film
	// bends the bright end over, and a third of a paint's colour goes grey and warm on the way. Good to some ten steps of 255.
	namespace
	{
		constexpr double Bright = 1.092, Bend = 0.355, Kept = 0.65;
		constexpr double Warm[3] = { 1.08, 0.995, 0.926 };
		double Linear(double Byte)
		{
			const double V = Byte / 255.0;
			return V <= 0.04045 ? V / 12.92 : std::pow((V + 0.055) / 1.055, 2.4);
		}
		double Coded(double V)
		{
			V = Clamp01(V);
			return 255.0 * (V <= 0.0031308 ? V * 12.92 : 1.055 * std::pow(V, 1.0 / 2.4) - 0.055);
		}
		double LightOf(const double V[3]) { return 0.2126 * V[0] + 0.7152 * V[1] + 0.0722 * V[2]; }
	}

	void PaintFor(const double Screen[3], double Stops, uint8_t Out[4])
	{
		double Want[3];
		for (int K = 0; K < 3; ++K) { Want[K] = Linear(std::clamp(Screen[K], 0.0, 255.0)) / Warm[K]; }
		const double Light = std::clamp(LightOf(Want), 1e-5, 0.95);
		const double Paint = Bend * Light / (Bright - Light) * std::exp2(Stops);
		for (int K = 0; K < 3; ++K)
		{
			const double Of = std::max(0.02, 1.0 + (Want[K] / Light - 1.0) / Kept);
			Out[K] = static_cast<uint8_t>(std::lround(Coded(Paint * Of)));
		}
		Out[3] = 255;
	}

	void SeenAs(const uint8_t Paint[4], double Stops, double Screen[3])
	{
		double C[3];
		for (int K = 0; K < 3; ++K) { C[K] = Linear(Paint[K]) * std::exp2(-Stops); }
		const double Light = std::max(LightOf(C), 1e-6), Seen = Bright * Light / (Light + Bend);
		for (int K = 0; K < 3; ++K) { Screen[K] = Coded(Seen * (1.0 + (C[K] / Light - 1.0) * Kept) * Warm[K]); }
	}

	Sheet Behind(Place Of, const double From[3])
	{
		Sheet S;
		const double Length = std::sqrt(From[0] * From[0] + From[1] * From[1] + From[2] * From[2]), Level = std::hypot(From[0], From[1]);
		if (Of == Place::None || Length <= 0.0 || Level <= 0.0)
		{
			return S;
		}
		// (In: the way the camera looks, level; Across: to the right of its picture)
		const double In[2] = { -From[0] / Level, -From[1] / Level }, Across[2] = { -In[1], In[0] };
		if (Of == Place::Sky)
		{
			// (one great sheet square to the lens, well behind her tail)
			constexpr double Behind = 1.55, HalfWide = 2.3, HalfHigh = 1.7, Step = 0.024;
			const double Look[3] = { -From[0] / Length, -From[1] / Length, -From[2] / Length };
			const double Up[3] = { -Look[2] * In[0], -Look[2] * In[1], Level / Length };
			const uint32_t Rows = static_cast<uint32_t>(std::lround(2.0 * HalfHigh / Step)) + 1, Columns = static_cast<uint32_t>(std::lround(2.0 * HalfWide / Step)) + 1;
			for (uint32_t R = 0; R < Rows; ++R)
			{
				const double V = -HalfHigh + Step * R;
				for (uint32_t C = 0; C < Columns; ++C)
				{
					const double U = -HalfWide + Step * C;
					Add(S, Look[0] * Behind + Across[0] * U + Up[0] * V, Look[1] * Behind + Across[1] * U + Up[1] * V, Look[2] * Behind + Up[2] * V, SkyAt(U, V), SkyStops);
				}
			}
			Weave(S, 0, Rows, Columns, From);
			return S;
		}
		// The floor, from under the picture's foot to the haze, finer where it is seen past her.
		constexpr double Floor = -0.004, Step = 0.028; // (a hair under the piece that turns with her)
		{
			const uint32_t Rows = static_cast<uint32_t>(std::lround((FarEdge - NearEdge) / Step)) + 1, Columns = static_cast<uint32_t>(std::lround(2.0 * SideEdge / Step)) + 1;
			for (uint32_t R = 0; R < Rows; ++R)
			{
				const double A = NearEdge + (FarEdge - NearEdge) * R / (Rows - 1);
				for (uint32_t C = 0; C < Columns; ++C)
				{
					const double Side = -SideEdge + 2.0 * SideEdge * C / (Columns - 1);
					const double X = In[0] * A + Across[0] * Side, Y = In[1] * A + Across[1] * Side;
					const double Broad = Smooth(PatchEdge - 0.06, PatchEdge + 0.35, std::hypot(X, Y));
					const Ink Near = Of == Place::Sea ? WaterAt(X, Y, Broad) : MudAt(X, Y, Broad);
					Add(S, X, Y, Floor, Near.Toward(Of == Place::Sea ? SeaHaze : FieldHaze, Smooth(PatchEdge - 0.10, FarEdge, A)), 0.0);
				}
			}
			const double Way[3] = { 0.0, 0.0, 1.0 };
			Weave(S, 0, Rows, Columns, Way);
		}
		// The wall at its far edge: fine by the horizon, coarser above.
		{
			std::vector<double> Heights;
			for (double Up = Floor; Up < WallTop; Up += Up < 0.17 ? 0.011 : 0.045) { Heights.push_back(Up); }
			Heights.push_back(WallTop);
			const uint32_t First = static_cast<uint32_t>(S.Points()), Columns = 241;
			for (const double Up : Heights)
			{
				for (uint32_t C = 0; C < Columns; ++C)
				{
					const double Side = -SideEdge + 2.0 * SideEdge * C / (Columns - 1);
					Add(S, In[0] * FarEdge + Across[0] * Side, In[1] * FarEdge + Across[1] * Side, Up, WallAt(Of, Side, Up - Floor), 0.0);
				}
			}
			const double Way[3] = { -In[0], -In[1], 0.0 };
			Weave(S, First, static_cast<uint32_t>(Heights.size()), Columns, Way);
		}
		return S;
	}

	Sheet Under(Place Of, const std::vector<float>& At, const std::vector<uint32_t>& Corners)
	{
		Sheet S;
		if (Of != Place::Field && Of != Place::Sea)
		{
			return S;
		}
		const bool bSea = Of == Place::Sea;
		// What of her stands close over the ground, square by square: 1 where she touches it, nothing from High up. A ship's is
		// her waterline, which is whole or not at all.
		constexpr int Side = 96;
		constexpr double Cell = 2.0 * PatchEdge / Side;
		const double High = bSea ? 0.035 : 0.34;
		std::vector<float> Over(static_cast<size_t>(Side * Side), 0.0f), Blurred;
		const size_t Points = At.size() / 3;
		const auto Mark = [&Over, High, bSea](double X, double Y, double Z)
		{
			const int C = static_cast<int>(std::floor((X + PatchEdge) / Cell)), R = static_cast<int>(std::floor((Y + PatchEdge) / Cell));
			if (C >= 0 && C < Side && R >= 0 && R < Side && Z < High)
			{
				float& Is = Over[static_cast<size_t>(R * Side + C)];
				Is = std::max(Is, bSea ? 1.0f : static_cast<float>(1.0 - std::max(0.0, Z) / High));
			}
		};
		double Low[2] = { 0.0, 0.0 }, Far[2] = { 0.0, 0.0 };
		for (size_t K = 0; K < Points; ++K)
		{
			if (At[K * 3 + 2] < High)
			{
				for (int X = 0; X < 2; ++X)
				{
					Low[X] = std::min(Low[X], static_cast<double>(At[K * 3 + static_cast<size_t>(X)]));
					Far[X] = std::max(Far[X], static_cast<double>(At[K * 3 + static_cast<size_t>(X)]));
				}
			}
		}
		for (size_t T = 0; T + 2 < Corners.size(); T += 3)
		{
			if (Corners[T] >= Points || Corners[T + 1] >= Points || Corners[T + 2] >= Points)
			{
				continue;
			}
			const float *A = &At[Corners[T] * 3], *B = &At[Corners[T + 1] * 3], *C = &At[Corners[T + 2] * 3];
			if (std::min({ A[2], B[2], C[2] }) >= High)
			{
				continue;
			}
			const double Long = std::max({ std::hypot(B[0] - A[0], B[1] - A[1]), std::hypot(C[0] - A[0], C[1] - A[1]), std::hypot(C[0] - B[0], C[1] - B[1]) });
			const int Steps = std::clamp(static_cast<int>(std::ceil(Long / (0.7 * Cell))), 1, 160);
			for (int I = 0; I <= Steps; ++I)
			{
				for (int J = 0; I + J <= Steps; ++J)
				{
					const double U = static_cast<double>(I) / Steps, V = static_cast<double>(J) / Steps, W = 1.0 - U - V;
					Mark(W * A[0] + U * B[0] + V * C[0], W * A[1] + U * B[1] + V * C[1], W * A[2] + U * B[2] + V * C[2]);
				}
			}
		}
		const auto Blur = [](std::vector<float> Map, int Reach)
		{
			std::vector<float> Out(Map.size());
			for (const int Way : { 1, Side })
			{
				for (int L = 0; L < Side; ++L)
				{
					for (int K = 0; K < Side; ++K)
					{
						float Sum = 0.0f;
						for (int D = -Reach; D <= Reach; ++D) { Sum += K + D >= 0 && K + D < Side ? Map[static_cast<size_t>(L * (Way == 1 ? Side : 1) + (K + D) * Way)] : 0.0f; }
						Out[static_cast<size_t>(L * (Way == 1 ? Side : 1) + K * Way)] = Sum / static_cast<float>(2 * Reach + 1);
					}
				}
				Map = Out;
			}
			return Map;
		};
		const auto Read = [](const std::vector<float>& Map, double X, double Y)
		{
			const double C = std::clamp((X + PatchEdge) / Cell - 0.5, 0.0, Side - 1.001), R = std::clamp((Y + PatchEdge) / Cell - 0.5, 0.0, Side - 1.001);
			const int IC = static_cast<int>(C), IR = static_cast<int>(R);
			const double U = C - IC, V = R - IR;
			const auto Is = [&Map](int Row, int Column) { return static_cast<double>(Map[static_cast<size_t>(Row * Side + Column)]); };
			return (Is(IR, IC) * (1.0 - U) + Is(IR, IC + 1) * U) * (1.0 - V) + (Is(IR + 1, IC) * (1.0 - U) + Is(IR + 1, IC + 1) * U) * V;
		};
		const std::vector<float> Close = Blur(Blur(Over, 1), 1), Wide = Blur(Blur(Over, 4), 4);
		// (where her wheels or tracks run, and how far back her stern is: her front is toward -X)
		const double Track = 0.80 * std::min(Far[1], -Low[1]), Stern = Far[0], Bow = Low[0], Beam = 0.5 * (Far[1] - Low[1]);
		const auto GroundAt = [&](double X, double Y, Ink C)
		{
			const double R = std::hypot(X, Y), Touch = Read(Close, X, Y), Shade = Read(Wide, X, Y);
			// Two ruts behind her, wet at the bottom, with a pale lip of thrown mud.
			const double Came = std::fabs(std::fabs(Y) - Track) < 0.16 && Track > 0.05 ? Smooth(Bow, Bow + 0.25, X) * (1.0 - Smooth(0.95, 1.26, R)) : 0.0;
			const double Off = Came > 0.0 ? std::fabs(std::fabs(Y) - Track) + 0.02 * (Cloudy(X * 9.0, Y * 9.0, 2, 211u) - 0.5) : 1.0;
			const double Cleat = 0.75 + 0.5 * Patches(X * 26.0, std::floor(Y * 3.0), 223u);
			C = C.Toward(WetMud, 0.85 * Came * Cleat * (1.0 - Smooth(0.050, 0.085, Off)));
			C = C.Toward(DryMud, 0.45 * Came * Smooth(0.070, 0.095, Off) * (1.0 - Smooth(0.105, 0.140, Off)));
			return C * (1.0 - 0.42 * Clamp01(Shade * 1.25)) * (1.0 - 0.40 * Clamp01(Touch * 1.1));
		};
		const auto SeaAt = [&](double X, double Y, Ink C)
		{
			const double R = std::hypot(X, Y), Touch = Read(Close, X, Y), Shade = Read(Wide, X, Y);
			C = C * (1.0 - 0.45 * Clamp01(Shade * 1.2));
			// White water: along her sides, thrown wide from the bow, and the wake she leaves.
			const double Torn = Cloudy(X * 15.0, Y * 24.0, 3, 229u);
			const double Sides = Smooth(0.02, 0.30, Touch) * Smooth(0.34, 0.58, Torn + 0.10);
			const double Aft = X - Bow;
			const double Arm = std::fabs(std::fabs(Y) - (0.25 * Beam + 0.30 * std::max(0.0, Aft)));
			const double Thrown = Aft > -0.01 ? (1.0 - Smooth(0.012, 0.030 + 0.030 * Aft, Arm)) * (1.0 - Smooth(0.10, 0.75, Aft)) * Smooth(0.36, 0.62, Torn) : 0.0;
			const double Behind = X - Stern;
			const double Wake = Behind > -0.08 ? (1.0 - Smooth(0.55 * Beam, 0.95 * Beam + 0.10 * std::max(0.0, Behind), std::fabs(Y))) * (1.0 - Smooth(0.88, 1.25, R)) * Smooth(0.30, 0.60, Torn) : 0.0;
			return C.Toward(Foam, Clamp01(0.85 * Sides + 0.75 * Thrown + 0.70 * Wake));
		};
		// (rings, not a square, whose corners would show against the haze)
		const Bare& Lies = bSea ? BareWater() : BareGround();
		for (size_t K = 0; K < Lies.Of.size(); ++K)
		{
			const double X = Lies.At[K * 2], Y = Lies.At[K * 2 + 1];
			Add(S, X, Y, 0.0, bSea ? SeaAt(X, Y, Lies.Of[K]) : GroundAt(X, Y, Lies.Of[K]), 0.0);
		}
		const double Way[3] = { 0.0, 0.0, 1.0 };
		Weave(S, 0, Rings + 1, Spokes + 1, Way);
		return S;
	}
}
