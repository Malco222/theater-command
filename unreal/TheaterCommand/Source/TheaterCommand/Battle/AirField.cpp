#include "AirField.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace AirField
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

		inline double Clamp01(double V) { return V < 0.0 ? 0.0 : V > 1.0 ? 1.0 : V; }
		inline double Lerp(double A, double B, double T) { return A + (B - A) * T; }
		inline double SmoothStep(double A, double B, double V)
		{
			const double T = Clamp01((V - A) / (B - A));
			return T * T * (3.0 - 2.0 * T);
		}
		inline uint64_t Mix(uint64_t H)
		{
			H ^= H >> 30;
			H *= 0xbf58476d1ce4e5b9ull;
			H ^= H >> 27;
			H *= 0x94d049bb133111ebull;
			return H ^ (H >> 31);
		}
		/** A number from 0 to 1 by a place in a grid and a seed, always the same one. */
		inline double Unit(int64_t X, int64_t Y, uint64_t S)
		{
			return static_cast<double>(Mix(static_cast<uint64_t>(X) * 0x9E3779B97F4A7C15ull ^ static_cast<uint64_t>(Y) * 0xC2B2AE3D27D4EB4Full ^ Mix(S)) >> 11) * (1.0 / 9007199254740992.0);
		}
		/** Smooth noise, about -1 to 1. */
		double Noise(double X, double Y, uint64_t S)
		{
			const double FX = std::floor(X), FY = std::floor(Y);
			const double TX = X - FX, TY = Y - FY;
			const double U = TX * TX * (3.0 - 2.0 * TX), V = TY * TY * (3.0 - 2.0 * TY);
			const int64_t I = static_cast<int64_t>(FX), J = static_cast<int64_t>(FY);
			return 2.0 * Lerp(Lerp(Unit(I, J, S), Unit(I + 1, J, S), U), Lerp(Unit(I, J + 1, S), Unit(I + 1, J + 1, S), U), V) - 1.0;
		}
		double Fbm(double X, double Y, uint64_t S, int Octaves)
		{
			double Sum = 0.0, Amp = 0.5, Norm = 0.0;
			for (int K = 0; K < Octaves; ++K)
			{
				Sum += Amp * Noise(X, Y, S + static_cast<uint64_t>(K) * 7919u);
				Norm += Amp;
				const double NX = X * 1.6 - Y * 1.2, NY = X * 1.2 + Y * 1.6; // (twice as fine, turned 37 degrees: no grid shows)
				X = NX + 17.3;
				Y = NY - 9.1;
				Amp *= 0.5;
			}
			return Sum / Norm;
		}

		/** How much of a point T wide lies within Half of a middle D away. */
		inline double Cover(double D, double Half, double T) { return Clamp01((Half + 0.5 * T - D) / T); }
		/** The share of a point T wide that a thin line Half each side holds, its middle D away. */
		inline double Line(double D, double Half, double T) { return Clamp01((std::min(D + Half, 0.5 * T) - std::max(D - Half, -0.5 * T)) / T); }
		/** How much a pattern Size wide still shows at T a point. */
		inline double Shows(double Size, double T) { return Clamp01((Size / T - 0.7) / 1.3); }

		struct Ink
		{
			double R = 0.0, G = 0.0, B = 0.0;
		};
		inline Ink Over(const Ink& A, const Ink& B, double T)
		{
			T = Clamp01(T);
			return Ink{ Lerp(A.R, B.R, T), Lerp(A.G, B.G, T), Lerp(A.B, B.B, T) };
		}
		inline Ink Bright(const Ink& A, double F) { return Ink{ A.R * F, A.G * F, A.B * F }; }

		/** How a nation built its fields: the runway's paving, and the paint of what stands there. */
		struct Style
		{
			const char* Nation;
			Ink Paving;          // concrete, or rolled earth and coral
			bool bPaved;         // laid in slabs, with joints
			Ink Hangar, Blotch;  // the hangars' paint and its second tone
			Ink Hut, HutRoof;
			bool bRound;         // huts of bent sheet iron, round over; else gabled
			Ink Cloth;           // the ground crews'
			Ink Lorry;
		};
		/** A field in peacetime: its halls and huts painted for show, no blots. */
		Style AtPeace(const Style& Was)
		{
			Style Now = Was;
			Now.Hangar = { 156, 148, 126 };
			Now.Blotch = { 146, 137, 115 };
			Now.Hut = { 164, 154, 132 };
			Now.HutRoof = { 122, 72, 56 };
			Now.bRound = false;
			return Now;
		}
		const Style& StyleOf(const std::string& Nation)
		{
			static const Style Styles[] = {
				{ "GER", { 124, 121, 113 }, true, { 112, 112, 94 }, { 78, 86, 66 }, { 92, 80, 66 }, { 70, 64, 60 }, false, { 72, 76, 74 }, { 74, 76, 70 } },
				{ "UK", { 116, 114, 108 }, true, { 88, 96, 76 }, { 108, 94, 74 }, { 84, 88, 80 }, { 78, 82, 74 }, true, { 66, 74, 88 }, { 76, 86, 98 } },
				{ "USA", { 130, 126, 116 }, true, { 112, 110, 84 }, { 88, 92, 66 }, { 118, 104, 80 }, { 82, 78, 70 }, false, { 112, 102, 76 }, { 82, 82, 58 } },
				{ "JAP", { 142, 126, 98 }, false, { 104, 96, 76 }, { 80, 82, 62 }, { 112, 96, 74 }, { 82, 78, 70 }, false, { 120, 110, 84 }, { 88, 86, 64 } },
				{ "USSR", { 122, 106, 82 }, false, { 84, 84, 64 }, { 66, 70, 52 }, { 104, 88, 68 }, { 80, 74, 66 }, false, { 104, 96, 72 }, { 74, 78, 56 } },
				{ "ITA", { 134, 126, 110 }, true, { 140, 126, 98 }, { 104, 100, 74 }, { 150, 134, 106 }, { 128, 90, 72 }, false, { 98, 98, 84 }, { 118, 112, 86 } },
				{ "", { 122, 118, 108 }, true, { 96, 92, 76 }, { 78, 80, 64 }, { 116, 104, 86 }, { 92, 78, 70 }, false, { 92, 88, 74 }, { 80, 80, 66 } },
			};
			for (const Style& S : Styles)
			{
				if (Nation == S.Nation)
				{
					return S;
				}
			}
			return Styles[sizeof Styles / sizeof Styles[0] - 1];
		}

		// ---- What the field is laid out by. Ahead along the take-off, Aside to its right (the eye flies on the right of
		// the runway and looks ahead and to the left across it, so what there is to see stands on the left). ----------

		constexpr double TaxiAside = -150.0, TaxiHalf = 8.0, TaxiFrom = -440.0, TaxiTo = 1430.0;
		constexpr double Joins[] = { -430.0, 690.0, 1420.0 }; // the short ways from the taxiing track to the runway
		constexpr double TrackIn = 34.0, TrackHalf = 4.5;     // the track round the bounds, so far inside them
		constexpr double ApronFrom = 560.0, ApronTo = 930.0, ApronNear = -285.0, ApronFar = -372.0;

		/** A fighter's pen: a standing of hard ground inside a horseshoe bank, open to the taxiing track. */
		struct Pen
		{
			double Ahead, Aside;
		};
		constexpr double PenR = 13.5; // the standing's radius; the bank stands round it
		const std::vector<Pen>& Pens()
		{
			static const std::vector<Pen> All = { { 392, -206 }, { 470, -214 }, { 545, -204 }, { 628, -212 }, { 780, -205 }, { 862, -213 }, { 948, -204 }, { 1036, -212 }, { 1130, -206 } };
			return All;
		}
		/** A building's plan: its middle, its length along the runway, its depth, how high its walls and its ridge. */
		struct Hall
		{
			double Ahead, Aside, Long, Deep, Wall, Ridge;
			int Kind; // 0 hangar, 1 hangar burnt out, 2 hut, 3 watch office
		};
		const std::vector<Hall>& Halls()
		{
			static const std::vector<Hall> All = [] {
				std::vector<Hall> H = {
					{ 610, -398, 62, 46, 7.0, 13.5, 0 }, { 742, -400, 62, 46, 7.0, 13.5, 0 }, { 874, -397, 62, 46, 7.0, 13.5, 1 },
					{ 512, -302, 17, 11, 7.2, 7.8, 3 },
				};
				for (int K = 0; K < 11; ++K)
				{
					const double At = 470.0 + 44.0 * K;
					if (K != 4) H.push_back({ At, -478.0 - 5.0 * (K % 3), 32, 9.5, 2.8, 5.6, 2 });
					if (K % 4 != 2) H.push_back({ At + 9.0, -512.0 - 4.0 * (K % 2), 32, 9.5, 2.8, 5.6, 2 });
				}
				H.push_back({ 452, -330, 24, 9.0, 2.8, 5.4, 2 });
				H.push_back({ 448, -366, 24, 9.0, 2.8, 5.4, 2 });
				return H;
			}();
			return All;
		}
		/** What a hall is on this field: the burnt-out hangar whole where no raid has been. */
		inline int KindOf(const Site& S, const Hall& H) { return S.bUntouched && H.Kind == 1 ? 0 : H.Kind; }
		/** Craters of old raids, filled: Ahead, Aside, radius. */
		constexpr double Craters[][3] = { { 520, -62, 5.5 }, { 566, -96, 6.5 }, { 706, -44, 5 }, { 800, 26, 6 }, { 838, 2, 5 }, { 604, 30, 4.5 }, { 905, -90, 7 }, { 1010, -40, 6 }, { 432, -108, 5 }, { 860, -330, 7 }, { 902, -318, 5 }, { 700, 112, 6 } };

		/** The way from a point to the middle line of a strip lying along the runway (bAlong) or across it. */
		inline double Strip(double Along, double Across, double From, double To, double At)
		{
			const double Past = std::max({ From - Along, Along - To, 0.0 });
			return std::hypot(Past, Across - At);
		}

		/** The field's hard ground at a point: how much of it (0 to 1), and which (0 runway, 1 taxiing track, 2 the way round, 3 apron and standings). */
		double HardAt(const Site& S, double A, double R, double T, int& Which)
		{
			double Most = 0.0;
			Which = -1;
			auto Take = [&Most, &Which](double Share, int Kind)
			{
				if (Share > Most)
				{
					Most = Share;
					Which = Kind;
				}
			};
			// (the way round: a narrow made road)
			Take(Cover(std::fabs(Bounds(S, A, R) + TrackIn), TrackHalf, T) * 0.92, 2);
			if (R > -300.0 && R < -10.0)
			{
				Take(Cover(Strip(A, R, TaxiFrom, TaxiTo, TaxiAside), TaxiHalf, T), 1);
				for (const double J : Joins)
				{
					Take(Cover(Strip(R, A, TaxiAside, RunwayAside, J), TaxiHalf + 1.0, T), 1);
				}
				for (const Pen& P : Pens())
				{
					if (std::fabs(A - P.Ahead) < 40.0)
					{
						Take(Cover(std::hypot(A - P.Ahead, R - P.Aside), PenR, T), 3);
						Take(Cover(Strip(R, A, P.Aside, TaxiAside, P.Ahead), 5.0, T), 3);
					}
				}
			}
			Take(Cover(std::max({ ApronFrom - A, A - ApronTo, R - ApronNear, ApronFar - R }), 0.0, T), 3);
			Take(Cover(Strip(R, A, ApronNear, TaxiAside, 712.0), 7.0, T), 1);
			Take(Cover(std::max({ RunwayFrom - A, A - RunwayTo, std::fabs(R - RunwayAside) - 0.5 * RunwayWide }), 0.0, T), 0);
			return Most;
		}

		/** An airfield's grass: the season's, darker and browner for the boots and wheels on it (no lawn). */
		inline Ink Trodden(const uint8_t Grass[3])
		{
			return Over(Bright(Ink{ static_cast<double>(Grass[0]), static_cast<double>(Grass[1]), static_cast<double>(Grass[2]) }, 0.90), Ink{ 92, 82, 60 }, 0.24);
		}
		inline double ToSrgbByte(double V) { return std::clamp(V + 0.5, 0.0, 255.0); }

		// ---- The mesh --------------------------------------------------------------------------------------------

		struct V3
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
			V3 operator+(const V3& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; }
			V3 operator-(const V3& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; }
			V3 operator*(double S) const { return { X * S, Y * S, Z * S }; }
			double Dot(const V3& O) const { return X * O.X + Y * O.Y + Z * O.Z; }
			V3 Cross(const V3& O) const { return { Y * O.Z - Z * O.Y, Z * O.X - X * O.Z, X * O.Y - Y * O.X }; }
			V3 Unit() const
			{
				const double L = std::sqrt(Dot(*this));
				return L > 1e-9 ? *this * (1.0 / L) : V3{ 0.0, 0.0, 1.0 };
			}
		};

		struct Builder
		{
			Mesh& Out;
			uint64_t Seed;

			int Point(const V3& P, const V3& N, const Ink& C)
			{
				const int At = static_cast<int>(Out.Count());
				for (const double V : { P.X, P.Y, P.Z }) Out.Points.push_back(static_cast<float>(V));
				for (const double V : { N.X, N.Y, N.Z }) Out.Normals.push_back(static_cast<float>(V));
				for (const double V : { C.R, C.G, C.B }) Out.Colours.push_back(static_cast<uint8_t>(ToSrgbByte(V)));
				return At;
			}
			/** A face, wound so that Unreal shows the side Outward is on. */
			void Wind(int A, int B, int C, const V3& PA, const V3& PB, const V3& PC, const V3& Outward)
			{
				const bool bRight = (PB - PC).Cross(PA - PC).Dot(Outward) >= 0.0;
				Out.Triangles.push_back(A);
				Out.Triangles.push_back(bRight ? B : C);
				Out.Triangles.push_back(bRight ? C : B);
			}
			/** Four corners in order round a flat face, its first two (the foot) in Foot, the others in Head. */
			void Quad(const V3& A, const V3& B, const V3& C, const V3& D, const V3& Outward, const Ink& Foot, const Ink& Head)
			{
				V3 N = (B - A).Cross(C - A).Unit();
				if (N.Dot(Outward) < 0.0) N = N * -1.0;
				const int IA = Point(A, N, Foot), IB = Point(B, N, Foot), IC = Point(C, N, Head), ID = Point(D, N, Head);
				Wind(IA, IB, IC, A, B, C, N);
				Wind(IA, IC, ID, A, C, D, N);
			}
			void Tri(const V3& A, const V3& B, const V3& C, const V3& Outward, const Ink& Foot, const Ink& Head)
			{
				V3 N = (B - A).Cross(C - A).Unit();
				if (N.Dot(Outward) < 0.0) N = N * -1.0;
				const int IA = Point(A, N, Foot), IB = Point(B, N, Foot), IC = Point(C, N, Head);
				Wind(IA, IB, IC, A, B, C, N);
			}
			/** A box: its middle on the ground plan, its size, its foot and top, turned Yaw radians; the foot grimed. */
			void Box(double A, double R, double Long, double Wide, double Low, double High, const Ink& Paint, double Yaw = 0.0, double Grime = 0.72, bool bTop = true)
			{
				const double C = std::cos(Yaw), S = std::sin(Yaw);
				auto At = [&](double X, double Y, double Z) { return V3{ A + X * C - Y * S, R + X * S + Y * C, Z }; };
				const double X = 0.5 * Long, Y = 0.5 * Wide;
				const V3 L[4] = { At(-X, -Y, Low), At(X, -Y, Low), At(X, Y, Low), At(-X, Y, Low) };
				const V3 H[4] = { At(-X, -Y, High), At(X, -Y, High), At(X, Y, High), At(-X, Y, High) };
				const V3 Mid = At(0.0, 0.0, 0.5 * (Low + High));
				for (int K = 0; K < 4; ++K)
				{
					const int N = (K + 1) % 4;
					const V3 Away = (L[K] + L[N]) * 0.5 - V3{ Mid.X, Mid.Y, Low };
					Quad(L[K], L[N], H[N], H[K], Away, Bright(Paint, Grime), Paint);
				}
				if (bTop) Quad(H[0], H[1], H[2], H[3], { 0.0, 0.0, 1.0 }, Bright(Paint, 1.06), Bright(Paint, 1.06));
			}
			/** An upright post, or a tank, of Sides sides, Foot and Top its radii. */
			void Round(double A, double R, double Foot, double Top, double Low, double High, const Ink& Paint, int Sides, bool bTop = true)
			{
				V3 Last{}, LastHigh{};
				for (int K = 0; K <= Sides; ++K)
				{
					const double Way = 2.0 * Pi * K / Sides;
					const V3 L{ A + Foot * std::cos(Way), R + Foot * std::sin(Way), Low }, H{ A + Top * std::cos(Way), R + Top * std::sin(Way), High };
					if (K > 0)
					{
						const V3 Away = (L + Last) * 0.5 - V3{ A, R, Low };
						Quad(Last, L, H, LastHigh, Away, Bright(Paint, 0.78), Paint);
						if (bTop) Tri(LastHigh, H, { A, R, High }, { 0.0, 0.0, 1.0 }, Paint, Paint);
					}
					Last = L;
					LastHigh = H;
				}
			}
			/** A thin bar from one point to another. */
			void Bar(const V3& From, const V3& To, double Half, const Ink& Paint)
			{
				const V3 Way = (To - From).Unit();
				const V3 Side = (std::fabs(Way.Z) > 0.9 ? V3{ 1.0, 0.0, 0.0 } : V3{ 0.0, 0.0, 1.0 }).Cross(Way).Unit() * Half, Up = Way.Cross(Side.Unit()) * Half;
				const V3 Round4[4] = { Side + Up, Side * -1.0 + Up, Side * -1.0 - Up, Side - Up };
				for (int K = 0; K < 4; ++K)
				{
					const V3& P = Round4[K];
					const V3& Q = Round4[(K + 1) % 4];
					Quad(From + P, From + Q, To + Q, To + P, P + Q, Paint, Paint);
				}
			}
			/** A crown's mass: a lumpy shape of Sides sides and three rings, no two alike, its underside in its own shade. */
			void Crown(const V3& Foot, double High, double Wide, const Ink& Leaf, bool bPointed, int Sides, uint64_t Key)
			{
				struct Ring { double Up, Out; };
				const Ring Leafy[4] = { { 0.0, 0.45 }, { 0.38, 1.0 }, { 0.76, 0.74 }, { 1.0, 0.0 } };
				const Ring Fir[4] = { { 0.0, 1.0 }, { 0.34, 0.66 }, { 0.68, 0.35 }, { 1.0, 0.0 } };
				const Ring* Shape = bPointed ? Fir : Leafy;
				const int64_t K0 = static_cast<int64_t>(Key);
				const double Turn = 2.0 * Pi * Unit(K0, 1, Seed), Tone = 0.80 + 0.36 * Unit(K0, 2, Seed);
				int Last[12] = {};
				V3 LastAt[12];
				Sides = std::clamp(Sides, 3, 12);
				const V3 Heart = Foot + V3{ 0.0, 0.0, High * (bPointed ? 0.2 : 0.35) };
				for (int J = 0; J < 4; ++J)
				{
					int Here[12] = {};
					V3 At[12];
					for (int K = 0; K < (J == 3 ? 1 : Sides); ++K)
					{
						const double Lump = 0.62 + 0.76 * Unit(K0 * 16 + K, J, Seed ^ 0x7E);
						const double Way = Turn + 2.0 * Pi * (K + 0.5 * (J % 2)) / Sides, Out2 = Shape[J].Out * Wide * Lump;
						At[K] = Foot + V3{ Out2 * std::cos(Way), Out2 * std::sin(Way), High * (Shape[J].Up + (J > 0 && J < 3 ? 0.16 * (Lump - 1.0) : 0.0)) };
						Here[K] = Point(At[K], ((At[K] - Heart).Unit() + V3{ 0.0, 0.0, 0.7 }).Unit(), Bright(Leaf, Tone * (0.46 + 0.60 * Shape[J].Up) * (0.82 + 0.36 * Lump)));
					}
					if (J > 0)
					{
						for (int K = 0; K < Sides; ++K)
						{
							const int N = (K + 1) % Sides;
							if (J == 3)
							{
								Wind(Last[K], Last[N], Here[0], LastAt[K], LastAt[N], At[0], (LastAt[K] + LastAt[N]) * 0.5 - Heart);
								continue;
							}
							// (the rings are turned half a side from each other)
							const int M = J % 2 ? K : N, O = J % 2 ? (K + Sides - 1) % Sides : K;
							Wind(Last[K], Last[N], Here[M], LastAt[K], LastAt[N], At[M], (LastAt[K] + LastAt[N]) * 0.5 - Heart);
							Wind(Last[K], Here[O], Here[M], LastAt[K], At[O], At[M], (At[O] + At[M]) * 0.5 - Heart);
						}
					}
					for (int K = 0; K < Sides; ++K)
					{
						Last[K] = Here[K];
						LastAt[K] = At[K];
					}
				}
			}
			/** A spray of bare twigs: a thin three-sided spike, dark at its foot, pale at its tip. */
			void Spray(const V3& From, const V3& Tip, double Foot, const Ink& Wood)
			{
				V3 P[3];
				int I[3] = {};
				for (int K = 0; K < 3; ++K)
				{
					const double Way = 2.0 * Pi * K / 3.0 + From.X;
					const V3 Out2{ std::cos(Way), std::sin(Way), 0.0 };
					P[K] = From + Out2 * Foot;
					I[K] = Point(P[K], (Out2 + V3{ 0.0, 0.0, 0.6 }).Unit(), Bright(Wood, 0.62));
				}
				const int T = Point(Tip, { 0.0, 0.0, 1.0 }, Bright(Wood, 1.12));
				for (int K = 0; K < 3; ++K) Wind(I[K], I[(K + 1) % 3], T, P[K], P[(K + 1) % 3], Tip, (P[K] + P[(K + 1) % 3]) * 0.5 - From + V3{ 0.0, 0.0, 0.1 });
			}
			enum class Growth { Leafy, Bare, Fir };
			/** A tree: a fir; a broadleaf in leaf, its crown in several lumps; or one bare in winter, a brush of twigs. */
			void Tree(double A, double R, double High, double Wide, const Ink& Leaf, Growth Kind, int Sides, uint64_t Key)
			{
				const int64_t K0 = static_cast<int64_t>(Key);
				if (Kind == Growth::Fir)
				{
					Crown({ A, R, 0.08 * High }, 0.92 * High, Wide, Leaf, true, Sides, Key);
					return;
				}
				const int Lumps = Sides >= 6 ? 4 : Sides >= 5 ? 3 : 2;
				if (Kind == Growth::Bare)
				{
					Crown({ A, R, 0.22 * High }, 0.52 * High, 0.72 * Wide, Bright(Leaf, 0.74), false, std::max(3, Sides - 2), Key);
					for (int K = 0; K < Lumps + 2; ++K)
					{
						const double Way = 2.0 * Pi * (K + 0.7 * Unit(K0, K, Seed ^ 0x51)) / (Lumps + 2), Out2 = Wide * (0.35 + 0.55 * Unit(K0, K, Seed ^ 0x52));
						Spray({ A + 0.35 * Out2 * std::cos(Way), R + 0.35 * Out2 * std::sin(Way), 0.40 * High }, { A + Out2 * std::cos(Way), R + Out2 * std::sin(Way), High * (0.76 + 0.26 * Unit(K0, K, Seed ^ 0x53)) }, 0.36 * Wide, Leaf);
					}
					return;
				}
				Crown({ A, R, 0.10 * High }, 0.78 * High, 0.86 * Wide, Leaf, false, Sides, Key);
				for (int K = 0; K < Lumps; ++K)
				{
					const double Way = 2.0 * Pi * (K + 0.6 * Unit(K0, K, Seed ^ 0x51)) / Lumps, Out2 = Wide * (0.40 + 0.30 * Unit(K0, K, Seed ^ 0x52));
					Crown({ A + Out2 * std::cos(Way), R + Out2 * std::sin(Way), High * (0.34 + 0.26 * Unit(K0, K, Seed ^ 0x53)) }, 0.40 * High, 0.50 * Wide, Leaf, false, std::max(3, Sides - 2), Key * 31u + static_cast<uint64_t>(K));
				}
			}
			/** A far tree, cheap: its crown's mass down to the ground, no underside and no lumps: a ring at the ground, one at
			 * its shoulder and its top, three faces a side (a fir a cone, one a side). For woods seen only from afar and from
			 * over them (Build: deep forest past 1,200 m). */
			void Tuft(double A, double R, double High, double Wide, const Ink& Leaf, Growth Kind, int Sides, uint64_t Key)
			{
				struct Ring { double Up, Out; };
				const Ring Leafy[3] = { { 0.0, 0.78 }, { 0.60, 0.94 }, { 1.0, 0.0 } };
				const Ring Fir[2] = { { 0.0, 1.0 }, { 1.0, 0.0 } };
				const bool bPointed = Kind == Growth::Fir, bBare = Kind == Growth::Bare;
				const Ring* Shape = bPointed ? Fir : Leafy;
				const int Rings = bPointed ? 2 : 3;
				const Ink Paint = bBare ? Bright(Leaf, 0.8) : Leaf;
				const double Tall = High * (bBare ? 0.84 : bPointed ? 1.0 : 0.94), Broad = Wide * (bBare ? 0.8 : 1.0);
				const int64_t K0 = static_cast<int64_t>(Key);
				const double Turn = 2.0 * Pi * Unit(K0, 1, Seed), Tone = 0.80 + 0.36 * Unit(K0, 2, Seed);
				int Last[12] = {};
				V3 LastAt[12];
				Sides = std::clamp(Sides, 3, 12);
				const V3 Foot{ A, R, 0.0 }, Heart = Foot + V3{ 0.0, 0.0, Tall * (bPointed ? 0.2 : 0.35) };
				for (int J = 0; J < Rings; ++J)
				{
					const bool bTop = J == Rings - 1;
					int Here[12] = {};
					V3 At[12];
					for (int K = 0; K < (bTop ? 1 : Sides); ++K)
					{
						const double Lump = 0.62 + 0.76 * Unit(K0 * 16 + K, J, Seed ^ 0x7E);
						const double Way = Turn + 2.0 * Pi * (K + 0.5 * (J % 2)) / Sides, Out2 = Shape[J].Out * Broad * Lump;
						At[K] = Foot + V3{ Out2 * std::cos(Way), Out2 * std::sin(Way), Tall * (Shape[J].Up + (J > 0 && !bTop ? 0.16 * (Lump - 1.0) : 0.0)) };
						Here[K] = Point(At[K], ((At[K] - Heart).Unit() + V3{ 0.0, 0.0, 0.7 }).Unit(), Bright(Paint, Tone * (0.46 + 0.60 * Shape[J].Up) * (0.82 + 0.36 * Lump)));
					}
					if (J > 0)
					{
						for (int K = 0; K < Sides; ++K)
						{
							const int N = (K + 1) % Sides;
							if (bTop)
							{
								Wind(Last[K], Last[N], Here[0], LastAt[K], LastAt[N], At[0], (LastAt[K] + LastAt[N]) * 0.5 - Heart);
								continue;
							}
							// (the rings are turned half a side from each other)
							const int M = J % 2 ? K : N, O = J % 2 ? (K + Sides - 1) % Sides : K;
							Wind(Last[K], Last[N], Here[M], LastAt[K], LastAt[N], At[M], (LastAt[K] + LastAt[N]) * 0.5 - Heart);
							Wind(Last[K], Here[O], Here[M], LastAt[K], At[O], At[M], (At[O] + At[M]) * 0.5 - Heart);
						}
					}
					for (int K = 0; K < Sides; ++K)
					{
						Last[K] = Here[K];
						LastAt[K] = At[K];
					}
				}
			}
			/** A coconut palm: a thin leaning stem, and its fronds arching out and down. */
			void Palm(double A, double R, double High, uint64_t Key)
			{
				const int64_t K0 = static_cast<int64_t>(Key);
				const double Lean = 2.0 * Pi * Unit(K0, 1, Seed), Far = 0.10 * High * Unit(K0, 2, Seed);
				const V3 Foot{ A, R, -0.3 }, Mid{ A + 0.35 * Far * std::cos(Lean), R + 0.35 * Far * std::sin(Lean), 0.5 * High }, Top{ A + Far * std::cos(Lean), R + Far * std::sin(Lean), High };
				const Ink Stem{ 112, 100, 84 }, Frond{ 72, 92, 48 };
				Bar(Foot, Mid, 0.20, Bright(Stem, 0.86));
				Bar(Mid, Top, 0.15, Stem);
				const int Fronds = 11;
				for (int K = 0; K < Fronds; ++K)
				{
					const double Way = 2.0 * Pi * (K + 0.6 * Unit(K0, K + 10, Seed)) / Fronds, Lift = 0.35 + 0.75 * Unit(K0, K + 30, Seed), Long = 2.5 + 0.9 * Unit(K0, K + 50, Seed);
					const V3 Out2{ std::cos(Way), std::sin(Way), 0.0 }, Side{ -std::sin(Way), std::cos(Way), 0.0 };
					const V3 Bend = Top + Out2 * (0.55 * Long) + V3{ 0.0, 0.0, Lift }, Tip = Top + Out2 * (1.15 * Long) + V3{ 0.0, 0.0, Lift - 1.5 };
					const Ink Green = Bright(Frond, 0.78 + 0.44 * Unit(K0, K + 70, Seed));
					// (each half of a frond hangs a little from its rib: two faces a half, seen from over and from under)
					for (const double Hand : { -1.0, 1.0 })
					{
						const V3 Wide = Side * (0.42 * Hand) + V3{ 0.0, 0.0, -0.22 };
						Quad(Top, Bend, Bend + Wide, Top + Wide * 0.3, { 0.0, 0.0, 1.0 }, Bright(Green, 0.8), Green);
						Tri(Bend, Bend + Wide, Tip, { 0.0, 0.0, 1.0 }, Green, Bright(Green, 1.12));
						Quad(Top, Bend, Bend + Wide, Top + Wide * 0.3, { 0.0, 0.0, -1.0 }, Bright(Green, 0.55), Bright(Green, 0.6));
						Tri(Bend, Bend + Wide, Tip, { 0.0, 0.0, -1.0 }, Bright(Green, 0.6), Bright(Green, 0.7));
					}
				}
			}
			/** A gabled house, Long along Yaw. */
			void House(double A, double R, double Long, double Wide, double Wall, double Ridge, const Ink& Walls, const Ink& Roof, double Yaw)
			{
				Box(A, R, Long, Wide, -0.5, Wall, Walls, Yaw, 0.7, false);
				const double C = std::cos(Yaw), S = std::sin(Yaw);
				auto At = [&](double X, double Y, double Z) { return V3{ A + X * C - Y * S, R + X * S + Y * C, Z }; };
				const double X = 0.5 * Long, Y = 0.5 * Wide, Eave = 0.4;
				for (const double Side : { -1.0, 1.0 })
				{
					const V3 Away{ -S * Side, C * Side, 1.0 };
					Quad(At(-X - Eave, Side * (Y + Eave), Wall - 0.2), At(X + Eave, Side * (Y + Eave), Wall - 0.2), At(X + Eave, 0.0, Ridge), At(-X - Eave, 0.0, Ridge), Away, Bright(Roof, 0.9), Bright(Roof, 1.05));
					Tri(At(Side * X, -Y, Wall), At(Side * X, Y, Wall), At(Side * X, 0.0, Ridge), V3{ C * Side, S * Side, 0.0 }, Walls, Walls);
				}
			}
			/** A man standing, a head and shoulders over his legs: from 200 m, a figure of a dozen points. */
			void Man(double A, double R, double Yaw, const Ink& Cloth)
			{
				Box(A, R, 0.30, 0.42, 0.0, 0.86, Bright(Cloth, 0.72), Yaw, 0.8);
				Box(A, R, 0.34, 0.56, 0.86, 1.48, Cloth, Yaw, 0.9);
				Box(A, R, 0.24, 0.22, 1.5, 1.78, Ink{ 150, 116, 94 }, Yaw, 1.0);
			}
			/** A lorry: bonnet, cab, and a tilt or a tank behind. */
			void Lorry(double A, double R, double Yaw, const Ink& Paint, bool bTank)
			{
				const double C = std::cos(Yaw), S = std::sin(Yaw);
				auto Put = [&](double X, double Long, double Wide, double Low, double High, const Ink& P) { Box(A + X * C, R + X * S, Long, Wide, Low, High, P, Yaw, 0.8); };
				const Ink Tyre{ 34, 33, 32 };
				Put(2.5, 1.5, 1.7, 0.6, 1.5, Paint);
				Put(1.1, 1.4, 2.1, 0.6, 2.2, Paint);
				Put(1.15, 0.9, 2.14, 1.5, 2.0, Ink{ 44, 50, 54 });
				if (bTank) Put(-1.6, 3.8, 1.9, 1.0, 2.4, Bright(Paint, 1.06));
				else Put(-1.6, 3.9, 2.2, 0.9, 2.8, Bright(Paint, 1.18));
				for (const double X : { 2.3, -0.9, -2.5 })
					for (const double Y : { -0.95, 0.95 }) Box(A + X * C - Y * S, R + X * S + Y * C, 0.9, 0.3, 0.0, 0.9, Tyre, Yaw, 1.0);
			}
			/** An earth bank round a pen: a horseshoe, open toward +Aside. */
			void Bank(double A, double R, double In, const Ink& Earth, const Ink& Turf)
			{
				const int Steps = 14;
				const double Open = 52.0 * Pi / 180.0; // (how much of the ring each side of the mouth is left out)
				struct Cut { double Out, Up; };
				const Cut Section[4] = { { 0.0, 0.0 }, { 1.9, 2.9 }, { 3.0, 2.9 }, { 6.4, -0.1 } };
				V3 Last[4];
				for (int K = 0; K <= Steps; ++K)
				{
					const double Way = 0.5 * Pi + Open + (2.0 * Pi - 2.0 * Open) * K / Steps; // (from the mouth's one side round to its other)
					const double Low = K == 0 || K == Steps ? 0.25 : 1.0;                     // (its ends slope down)
					V3 Here[4];
					for (int J = 0; J < 4; ++J)
					{
						const double Out2 = In + Section[J].Out + 0.35 * (Unit(K, J, Seed ^ static_cast<uint64_t>(A)) - 0.5);
						Here[J] = V3{ A + Out2 * std::cos(Way), R + Out2 * std::sin(Way), Section[J].Up * Low * (0.92 + 0.16 * Unit(K, J + 9, Seed ^ static_cast<uint64_t>(A))) };
					}
					if (K > 0)
					{
						const V3 Mid = (Here[0] + Last[0]) * 0.5;
						const V3 Inward = V3{ A, R, 0.0 } - V3{ Mid.X, Mid.Y, 0.0 };
						const double Tone = 0.9 + 0.2 * Unit(K, 5, Seed ^ static_cast<uint64_t>(R));
						Quad(Last[0], Here[0], Here[1], Last[1], Inward + V3{ 0.0, 0.0, 1.0 }, Bright(Earth, 0.7 * Tone), Bright(Earth, Tone));
						Quad(Last[1], Here[1], Here[2], Last[2], { 0.0, 0.0, 1.0 }, Bright(Over(Earth, Turf, 0.6), Tone), Bright(Over(Earth, Turf, 0.8), Tone));
						Quad(Last[3], Here[3], Here[2], Last[2], Inward * -1.0 + V3{ 0.0, 0.0, 1.0 }, Bright(Turf, 0.86 * Tone), Bright(Turf, Tone));
					}
					for (int J = 0; J < 4; ++J) Last[J] = Here[J];
				}
			}
			/** A hangar, its ridge along the way in (Aside), its doors to the runway: curved roof on lattice ribs. */
			void Hangar(const Hall& H, const Style& Look, bool bBurnt)
			{
				const int Ribs = 14, Bays = 12;
				const double X = 0.5 * H.Long, Front = H.Aside + 0.5 * H.Deep, Back = H.Aside - 0.5 * H.Deep;
				auto Arch = [&](int K, double Y)
				{
					const double Way = Pi * K / Ribs;
					return V3{ H.Ahead - X * std::cos(Way), Y, H.Wall + (H.Ridge - H.Wall) * std::sin(Way) };
				};
				auto Paint = [&](const V3& P)
				{
					// (a rough disruptive pattern in two paints, soot and rust run down it)
					const double Blot = Fbm(P.X / 13.0 + 3.0, (P.Y + 1.7 * P.Z) / 11.0, Seed ^ 0xCA, 3);
					const Ink C = Over(Look.Hangar, Look.Blotch, SmoothStep(-0.05, 0.05, Blot));
					return Bright(C, 0.86 + 0.2 * Unit(static_cast<int64_t>(std::floor(P.X / 3.0)), static_cast<int64_t>(std::floor(P.Y / 6.0)), Seed));
				};
				const Ink Soot{ 38, 35, 33 }, Iron{ 58, 50, 45 }, Dark{ 30, 31, 32 };
				for (int B = 0; B < Bays; ++B)
				{
					const double Y0 = Lerp(Back, Front, static_cast<double>(B) / Bays), Y1 = Lerp(Back, Front, static_cast<double>(B + 1) / Bays);
					for (int K = 0; K < Ribs; ++K)
					{
						if (bBurnt && Unit(B, K, Seed ^ 0xB0) < 0.72 && B > 0) continue; // (the sheeting gone: the ribs stand against the sky)
						const V3 P0 = Arch(K, Y0), P1 = Arch(K + 1, Y0), P2 = Arch(K + 1, Y1), P3 = Arch(K, Y1);
						const V3 Away = (P0 + P2) * 0.5 - V3{ H.Ahead, 0.5 * (Y0 + Y1), H.Wall - 4.0 };
						Ink C = Paint((P0 + P2) * 0.5);
						if (bBurnt) C = Over(C, Soot, 0.55 + 0.4 * Unit(B, K, Seed ^ 0xB1));
						Quad(P0, P1, P2, P3, Away, C, C);
						const V3 In = Away.Unit() * -0.15; // (its inside, a hand's breadth within)
						Quad(P0 + In, P1 + In, P2 + In, P3 + In, Away * -1.0, Dark, Dark);
					}
					for (const double Side : { -1.0, 1.0 })
					{
						const V3 A0{ H.Ahead + Side * X, Y0, -0.5 }, A1{ H.Ahead + Side * X, Y1, -0.5 }, B0{ H.Ahead + Side * X, Y0, H.Wall }, B1{ H.Ahead + Side * X, Y1, H.Wall };
						const Ink C = Over(Paint({ H.Ahead + Side * X, Y0, 0.0 }), Soot, bBurnt ? 0.6 : 0.0);
						Quad(A0, A1, B1, B0, { Side, 0.0, 0.0 }, Bright(C, 0.7), C);
						const V3 In{ -0.15 * Side, 0.0, 0.0 };
						Quad(A0 + In, A1 + In, B1 + In, B0 + In, { -Side, 0.0, 0.0 }, Dark, Dark);
					}
				}
				if (bBurnt)
				{
					for (int B = 0; B <= Bays; ++B)
					{
						const double Y = Lerp(Back, Front, static_cast<double>(B) / Bays);
						const double Sag = B == 5 || B == 6 || B == 7 ? 0.55 : 1.0; // (two ribs came down in the fire)
						for (int K = 0; K < Ribs; ++K)
						{
							V3 P0 = Arch(K, Y), P1 = Arch(K + 1, Y);
							P0.Z = Lerp(1.0, P0.Z, K > 3 && K < 11 ? Sag : 1.0);
							P1.Z = Lerp(1.0, P1.Z, K + 1 > 3 && K + 1 < 11 ? Sag : 1.0);
							Bar(P0, P1, 0.22, Iron);
						}
					}
					for (int K = 0; K < 26; ++K)
					{
						const double A = H.Ahead + (Unit(K, 1, Seed ^ 0xB2) - 0.5) * 0.9 * H.Long, R = H.Aside + (Unit(K, 2, Seed ^ 0xB2) - 0.5) * 0.9 * H.Deep;
						Box(A, R, 2.0 + 5.0 * Unit(K, 3, Seed ^ 0xB2), 0.6 + 1.6 * Unit(K, 4, Seed ^ 0xB2), 0.0, 0.5 + 1.3 * Unit(K, 5, Seed ^ 0xB2), Bright(Iron, 0.7 + 0.5 * Unit(K, 6, Seed ^ 0xB2)), 6.0 * Unit(K, 7, Seed ^ 0xB2));
					}
				}
				// Its ends: the back closed, the front's half moon over the doors, the doors run half open.
				for (const double Y : { Back, Front })
				{
					const double Way = Y == Front ? 1.0 : -1.0;
					for (int K = 0; K < Ribs; ++K)
					{
						if (bBurnt && K % 3 == 1) continue;
						const V3 P0 = Arch(K, Y), P1 = Arch(K + 1, Y);
						const V3 Q0{ P0.X, Y, H.Wall }, Q1{ P1.X, Y, H.Wall };
						Ink C = Bright(Paint((P0 + Q1) * 0.5), 0.94);
						if (bBurnt) C = Over(C, Soot, 0.6);
						if (K == 0) Tri(Q0, Q1, P1, { 0.0, Way, 0.0 }, C, C);
						else if (K == Ribs - 1) Tri(Q0, Q1, P0, { 0.0, Way, 0.0 }, C, C);
						else Quad(Q0, Q1, P1, P0, { 0.0, Way, 0.0 }, C, C);
					}
				}
				Box(H.Ahead, Back, H.Long, 0.4, -0.5, H.Wall, Bright(Look.Hangar, 0.92));
				const int Leaves = 8;
				for (int K = 0; K < Leaves; ++K)
				{
					const bool bOpen = K >= 2 && K <= 5;
					if (bOpen) continue;
					const double A = H.Ahead - X + (K + 0.5) * H.Long / Leaves;
					Box(A, Front + 0.3 + 0.35 * (K % 2), H.Long / Leaves + 0.3, 0.25, 0.0, H.Wall - 0.1, bBurnt ? Over(Look.Hangar, Soot, 0.7) : Bright(Over(Look.Hangar, Look.Blotch, 0.5 * (K % 2)), 0.96));
				}
				Quad({ H.Ahead - X, Back + 1.0, 0.05 }, { H.Ahead + X, Back + 1.0, 0.05 }, { H.Ahead + X, Front, 0.05 }, { H.Ahead - X, Front, 0.05 }, { 0.0, 0.0, 1.0 }, Dark, Bright(Dark, 1.7));
			}
			/** A hut: gabled boards, or bent sheet iron. */
			void Hut(const Hall& H, const Style& Look)
			{
				const double Tone = 0.88 + 0.24 * Unit(static_cast<int64_t>(H.Ahead), static_cast<int64_t>(H.Aside), Seed);
				if (!Look.bRound)
				{
					House(H.Ahead, H.Aside, H.Long, H.Deep, H.Wall, H.Ridge, Bright(Look.Hut, Tone), Bright(Look.HutRoof, Tone), 0.0);
				}
				else
				{
					const int Ribs = 8;
					const double X = 0.5 * H.Long, High = 0.5 * H.Deep * 0.95;
					for (int K = 0; K < Ribs; ++K)
					{
						const double W0 = Pi * K / Ribs, W1 = Pi * (K + 1) / Ribs;
						const V3 P0{ H.Ahead - X, H.Aside - 0.5 * H.Deep * std::cos(W0), High * std::sin(W0) }, P1{ H.Ahead - X, H.Aside - 0.5 * H.Deep * std::cos(W1), High * std::sin(W1) };
						const V3 Q0{ H.Ahead + X, P0.Y, P0.Z }, Q1{ H.Ahead + X, P1.Y, P1.Z };
						const V3 Away{ 0.0, P0.Y + P1.Y - 2.0 * H.Aside, P0.Z + P1.Z };
						Quad(P0, Q0, Q1, P1, Away, Bright(Look.HutRoof, Tone * (K == 0 || K == Ribs - 1 ? 0.75 : 1.0)), Bright(Look.HutRoof, Tone));
						for (const double Side : { -1.0, 1.0 })
							Tri({ H.Ahead + Side * X, P0.Y, P0.Z }, { H.Ahead + Side * X, P1.Y, P1.Z }, { H.Ahead + Side * X, H.Aside, 0.0 }, { Side, 0.0, 0.0 }, Bright(Look.Hut, Tone), Bright(Look.Hut, 0.8 * Tone));
					}
				}
				for (int K = -2; K <= 2; ++K) // (windows, dark by day, on the runway's side)
					Box(H.Ahead + 0.17 * K * H.Long, H.Aside + 0.5 * H.Deep + (Look.bRound ? -0.9 : 0.02), 1.3, 0.1, 1.1, 2.1, { 42, 46, 50 }, 0.0, 1.0);
				Box(H.Ahead + 0.3 * H.Long, H.Aside, 0.6, 0.6, H.Ridge - 1.2, H.Ridge + 1.1, { 84, 62, 54 }); // (its stove's chimney)
			}
			/** The watch office: two floors of windows, a balcony, a glazed room on its roof, a mast. */
			void Office(const Hall& H, const Style& Look)
			{
				const Ink Wall = Over(Look.Hut, { 150, 144, 130 }, 0.5), Pane{ 46, 54, 60 };
				Box(H.Ahead, H.Aside, H.Long, H.Deep, -0.5, H.Wall, Wall);
				Box(H.Ahead, H.Aside, H.Long + 2.6, H.Deep + 2.6, 3.6, 3.85, Bright(Wall, 0.82));
				Box(H.Ahead, H.Aside, H.Long + 0.5, H.Deep + 0.5, H.Wall, H.Wall + 0.5, Bright(Wall, 0.9));
				for (int F = 0; F < 2; ++F)
				{
					for (int K = -2; K <= 2; ++K) Box(H.Ahead + 3.1 * K, H.Aside + 0.5 * H.Deep, 1.7, 0.16, 1.0 + 3.6 * F, 2.6 + 3.6 * F, Pane, 0.0, 1.0);
					for (int K = -1; K <= 1; ++K) Box(H.Ahead - 0.5 * H.Long, H.Aside + 3.2 * K, 0.16, 1.7, 1.0 + 3.6 * F, 2.6 + 3.6 * F, Pane, 0.0, 1.0);
				}
				Box(H.Ahead, H.Aside, 6.4, 5.4, H.Wall + 0.5, H.Wall + 1.3, Wall);
				Box(H.Ahead, H.Aside, 6.2, 5.2, H.Wall + 1.3, H.Wall + 2.9, { 74, 88, 94 }, 0.0, 0.8);
				for (const double A : { -3.1, -1.0, 1.0, 3.1 })
					for (const double R : { -2.6, 2.6 }) Box(H.Ahead + A, H.Aside + R, 0.18, 0.18, H.Wall + 1.3, H.Wall + 2.9, Bright(Wall, 0.8));
				Box(H.Ahead, H.Aside, 7.2, 6.2, H.Wall + 2.9, H.Wall + 3.15, Bright(Wall, 0.86));
				Round(H.Ahead + 6.5, H.Aside, 0.09, 0.05, H.Wall, H.Wall + 11.0, { 92, 88, 82 }, 5);
				for (int K = -1; K <= 1; ++K) Man(H.Ahead + 2.4 * K, H.Aside + 0.5 * H.Deep + 0.7, 1.4, Look.Cloth);
				for (size_t V = Out.Points.size() - 3 * 36 * 3; V < Out.Points.size(); V += 3) Out.Points[V + 2] += 3.85f; // (three of them out on its balcony)
			}
			/** A light flak post: a ring of sandbags, its gun laid up at the sky, its crew. */
			void Flak(double A, double R, const Style& Look)
			{
				const int Bags = 16;
				for (int K = 0; K < Bags; ++K)
				{
					const double Way = 2.0 * Pi * K / Bags;
					if (K == 5) continue; // (the way in)
					Box(A + 3.1 * std::cos(Way), R + 3.1 * std::sin(Way), 1.25, 0.8, 0.0, 0.95 + 0.12 * Unit(K, 3, Seed), Bright({ 128, 114, 88 }, 0.84 + 0.3 * Unit(K, 4, Seed)), Way + 0.5 * Pi, 0.75);
				}
				const Ink Steel{ 62, 64, 62 };
				Round(A, R, 0.9, 0.5, 0.0, 0.8, Steel, 8);
				Box(A, R, 1.1, 0.9, 0.8, 1.5, Steel);
				for (const double Y : { -0.35, 0.35 }) Bar({ A + 0.2, R + Y, 1.4 }, { A + 2.1, R + Y + 0.4, 2.9 }, 0.06, Bright(Steel, 0.7));
				Man(A - 1.3, R + 0.2, 0.0, Look.Cloth);
				Man(A + 0.2, R - 1.5, 1.4, Look.Cloth);
				Man(A - 0.6, R + 1.7, -1.0, Look.Cloth);
			}
			void Sleeve(double A, double R)
			{
				Round(A, R, 0.12, 0.07, 0.0, 9.0, { 170, 164, 152 }, 6);
				for (int K = 0; K < 5; ++K)
				{
					const double X0 = 0.3 + 0.85 * K, X1 = X0 + 0.85, H0 = 0.52 - 0.055 * K, H1 = H0 - 0.055;
					const Ink C = K % 2 ? Ink{ 176, 170, 158 } : Ink{ 168, 78, 44 };
					for (const double Z : { -1.0, 1.0 })
					{
						Quad({ A + X0, R - H0, 8.6 - 0.12 * K }, { A + X1, R - H1, 8.5 - 0.12 * K }, { A + X1, R, 8.5 - 0.12 * K + Z * H1 }, { A + X0, R, 8.6 - 0.12 * K + Z * H0 }, { 0.0, -1.0, Z }, C, C);
						Quad({ A + X0, R + H0, 8.6 - 0.12 * K }, { A + X1, R + H1, 8.5 - 0.12 * K }, { A + X1, R, 8.5 - 0.12 * K + Z * H1 }, { A + X0, R, 8.6 - 0.12 * K + Z * H0 }, { 0.0, 1.0, Z }, C, C);
					}
				}
			}
		};
		/** A fighter's wheels and their legs (the files have her in the air, none), about her own middle, nose along x. */
		void LegsOf(Mesh& Out, double Span, double Sit, double Nose)
		{
			Builder L{ Out, 7u };
			const double Sin = std::sin(Nose * Pi / 180.0), Cos = std::cos(Nose * Pi / 180.0), Track = 0.155 * Span, X = 0.09 * Span;
			const double WheelR = 0.036 * Span, Axle = -(Sit - WheelR + X * Sin) / Cos;
			const Ink Steel{ 96, 98, 96 }, Tyre{ 32, 31, 30 };
			for (const double Side : { -1.0, 1.0 })
			{
				L.Bar({ 0.5 * X, Side * Track, -0.03 * Span }, { X, Side * Track, Axle }, 0.07, Steel);
				L.Box(X, Side * (Track + 0.12), 0.7, 0.05, Axle + 0.1, -0.05 * Span, { 84, 88, 86 }, 0.0, 1.0);
				const int Sides = 12;
				for (int K = 0; K < Sides; ++K)
				{
					const double W0 = 2.0 * Pi * K / Sides, W1 = 2.0 * Pi * (K + 1) / Sides, Y0 = Side * Track - 0.12, Y1 = Side * Track + 0.12;
					const V3 P0{ X + WheelR * std::cos(W0), Y0, Axle + WheelR * std::sin(W0) }, P1{ X + WheelR * std::cos(W1), Y0, Axle + WheelR * std::sin(W1) };
					const V3 Q0{ P0.X, Y1, P0.Z }, Q1{ P1.X, Y1, P1.Z }, Hub{ X, Side * Track, Axle };
					L.Quad(P0, P1, Q1, Q0, (P0 + Q1) * 0.5 - Hub, Tyre, Tyre);
					L.Tri(P0, P1, { X, Y0, Axle }, { 0.0, -1.0, 0.0 }, Tyre, Steel);
					L.Tri(Q0, Q1, { X, Y1, Axle }, { 0.0, 1.0, 0.0 }, Tyre, Steel);
				}
			}
			const double Back = -0.46 * Span, TailZ = (0.022 * Span - Sit - Back * Sin) / Cos;
			L.Box(Back, 0.0, 0.4, 0.14, TailZ - 0.022 * Span, TailZ + 0.022 * Span, Tyre, 0.0, 1.0);
			L.Bar({ Back, 0.0, TailZ }, { Back + 0.25, 0.0, TailZ + 0.55 }, 0.05, Steel);
		}
		/** A mesh about a fighter's middle, added to one in the field's own metres where she stands. */
		void Carry(const Mesh& One, const Stand& At, Mesh& Out)
		{
			const double H = At.Heading * Pi / 180.0, P = At.Pitch * Pi / 180.0;
			const V3 Fore{ std::cos(P) * std::cos(H), std::cos(P) * std::sin(H), std::sin(P) }, Right{ -std::sin(H), std::cos(H), 0.0 };
			const V3 Up{ -std::sin(P) * std::cos(H), -std::sin(P) * std::sin(H), std::cos(P) };
			const int First = static_cast<int>(Out.Count());
			auto Turned = [&](const std::vector<float>& From, size_t K) { return Fore * From[K] + Right * From[K + 1] + Up * From[K + 2]; };
			for (size_t K = 0; K < One.Points.size(); K += 3)
			{
				const V3 To = Turned(One.Points, K) + V3{ At.Ahead, At.Aside, At.Up }, N = Turned(One.Normals, K);
				for (const double V : { To.X, To.Y, To.Z }) Out.Points.push_back(static_cast<float>(V));
				for (const double V : { N.X, N.Y, N.Z }) Out.Normals.push_back(static_cast<float>(V));
			}
			Out.Colours.insert(Out.Colours.end(), One.Colours.begin(), One.Colours.end());
			for (const int T : One.Triangles) Out.Triangles.push_back(First + T);
		}
	}

	void ToField(const Site& S, double X, double Y, double& Ahead, double& Aside)
	{
		const double DX = X - S.X, DY = Y - S.Y, Sin = std::sin(S.Heading), Cos = std::cos(S.Heading);
		Ahead = DX * Sin + DY * Cos;
		Aside = DX * Cos - DY * Sin;
	}

	void ToBoard(const Site& S, double Ahead, double Aside, double& X, double& Y)
	{
		const double Sin = std::sin(S.Heading), Cos = std::cos(S.Heading);
		X = S.X + Ahead * Sin + Aside * Cos;
		Y = S.Y + Ahead * Cos - Aside * Sin;
	}

	std::vector<AirLand::Frame> Frames(const Site& S)
	{
		// (each round where the shot looks from its middle; each one's last few hundred metres painted ever coarser toward
		// the next one's step, so that no line is seen where one ends)
		std::vector<AirLand::Frame> Out(3);
		const double Steps[3] = { 0.5, 2.0, 10.0 }, On[3] = { 370.0, 1250.0, 3600.0 }, Rims[3] = { 110.0, 500.0, 1600.0 }, Next[3] = { 2.0, 10.0, 24.0 };
		const int Sides[3] = { 1536, 1536, 1024 };
		for (int K = 0; K < 3; ++K)
		{
			const double Half = 0.5 * Steps[K] * Sides[K];
			Out[static_cast<size_t>(K)] = { S.EyeX + On[K] * std::sin(S.Look) - Half, S.EyeY + On[K] * std::cos(S.Look) - Half, Steps[K], Sides[K], Sides[K], Rims[K], Next[K] };
		}
		return Out;
	}

	double Bounds(const Site& S, double Ahead, double Aside)
	{
		// (a long field with round corners, its edge wandering where it meets the farmland)
		const double A = std::fabs(Ahead - 500.0) - (1220.0 - 260.0), R = std::fabs(Aside + 130.0) - (430.0 - 260.0);
		const double D = std::hypot(std::max(A, 0.0), std::max(R, 0.0)) + std::min(std::max(A, R), 0.0) - 260.0;
		return D < 120.0 && D > -160.0 ? D + 26.0 * Fbm(Ahead / 330.0, Aside / 330.0, S.Seed ^ 0xF1E1D, 2) : D;
	}

	double Hard(const Site& S, double Ahead, double Aside, double T)
	{
		int Which = -1;
		return HardAt(S, Ahead, Aside, T, Which);
	}

	void Paint(const Site& S, const AirLand::Country& Country, const AirLand::Frame& F, int Row0, int Row1, uint8_t* Rgba, float* Heights)
	{
		uint8_t Grass[3] = {};
		Country.GrassInk(Grass);
		const Style Look = S.bUntouched ? AtPeace(StyleOf(S.Nation)) : StyleOf(S.Nation);
		const uint64_t Seed = S.Seed ^ 0xA1F1E1Dull;
		const Ink Turf = Trodden(Grass);
		// (bare ground worn through the grass: a dull brown, darker where the grass is dark)
		const Ink Mud = Over(Ink{ 104, 90, 70 }, Bright(Turf, 0.9), 0.35);
		for (int J = std::max(0, Row0); J < std::min(F.H, Row1); ++J)
		{
			const double Y = F.Y0 + (F.H - J - 0.5) * F.Step;
			// (the country first, but not where the field will lie over it whole: most of the finest picture)
			for (int K = 0, From = 0; K <= F.W; ++K)
			{
				double A = 0.0, R = 0.0;
				if (K < F.W)
				{
					ToField(S, F.X0 + (K + 0.5) * F.Step, Y, A, R);
				}
				if (K == F.W || Bounds(S, A, R) < -0.5 * std::max(F.StepAt(F.X0 + (K + 0.5) * F.Step, Y), 3.0))
				{
					Country.PaintSpan(F, J, From, K, Rgba, Heights);
					From = K + 1;
				}
			}
			for (int K = 0; K < F.W; ++K)
			{
				const double X = F.X0 + (K + 0.5) * F.Step;
				double A = 0.0, R = 0.0;
				ToField(S, X, Y, A, R);
				if (A < -800.0 || A > 1800.0 || R < -640.0 || R > 380.0)
				{
					continue;
				}
				const double T = F.StepAt(X, Y);
				const double In = Cover(Bounds(S, A, R), 0.0, std::max(T, 3.0));
				if (In <= 0.0)
				{
					continue;
				}
				// The grass: mown in broad strips, patchy, worn thin where men and wheels go.
				Ink C = Bright(Turf, 1.0 + 0.10 * Fbm(A / 140.0, R / 140.0, Seed, 3) + 0.10 * Shows(4.0, T) * Fbm(A / 4.5, R / 4.5, Seed ^ 1, 3)
					+ 0.13 * Shows(1.2, T) * Noise(A / 0.9, R / 0.9, Seed ^ 2) + 0.030 * Shows(14.0, T) * (std::fmod(std::fabs(R) + 3000.0, 28.0) < 14.0 ? 1.0 : -1.0));
				C = Over(C, Bright(Turf, 0.82), 0.55 * SmoothStep(0.15, 0.6, Fbm(A / 60.0, R / 38.0, Seed ^ 3, 3)));
				double Worn = 0.62 * SmoothStep(0.22, 0.62, Fbm(A / 34.0, R / 26.0, Seed ^ 4, 4));
				Worn = std::max(Worn, 0.8 * SmoothStep(34.0, 6.0, std::fabs(R - RunwayAside) - 0.5 * RunwayWide) * SmoothStep(-0.35, 0.35, Fbm(A / 22.0, R / 5.0, Seed ^ 5, 3)));
				Worn = std::max(Worn, 0.9 * SmoothStep(16.0, 2.0, std::fabs(R - TaxiAside) - TaxiHalf) * SmoothStep(-0.4, 0.3, Fbm(A / 16.0, R / 4.0, Seed ^ 6, 3)));
				if (R < -190.0 && R > -540.0 && A > 380.0 && A < 1200.0)
				{
					Worn = std::max(Worn, 0.75 * SmoothStep(-0.2, 0.4, Fbm(A / 26.0, R / 26.0, Seed ^ 7, 4)));
				}
				C = Over(C, Bright(Mud, 1.0 + 0.16 * Shows(1.5, T) * Fbm(A / 2.2, R / 2.2, Seed ^ 8, 3)), Worn);
				// Wheel tracks: pairs of ruts, wandering between the pens, the huts and the runway's side.
				for (int W = 0; W < 7 && T < 3.0 && A > 300.0 && A < 1300.0; ++W)
				{
					const double Mid = -110.0 - 62.0 * W + 30.0 * std::sin(A / (90.0 + 17.0 * W) + W) + 14.0 * Noise(A / 70.0, W, Seed ^ 9);
					const double Off = std::fabs(std::fabs(R - Mid) - 0.8);
					C = Over(C, Bright(Mud, 0.78), 0.7 * Line(Off, 0.24, T) * SmoothStep(-0.5, 0.1, Noise(A / 120.0, 5.0 * W, Seed ^ 10)));
				}
				for (const auto& Hole : Craters)
				{
					if (S.bUntouched)
					{
						break;
					}
					const double D = std::hypot(A - Hole[0], R - Hole[1]) + 1.6 * Shows(3.0, T) * Fbm(A / 3.0, R / 3.0, Seed ^ 11, 2);
					if (D < 3.4 * Hole[2])
					{
						// (filled and rolled: raw earth thrown round it, a paler fill settled into a shallow dish)
						C = Over(C, Bright(Mud, 1.12), 0.7 * SmoothStep(3.0 * Hole[2], 1.1 * Hole[2], D) * SmoothStep(-0.5, 0.2, Fbm(A / 2.5, R / 2.5, Seed ^ 12, 2)));
						C = Over(C, Bright(Mud, 0.80 + 0.25 * Fbm(A / 1.7, R / 1.7, Seed ^ 13, 2)), 0.85 * SmoothStep(1.05 * Hole[2], 0.7 * Hole[2], D));
					}
				}
				// The hard ground: slabs with their joints, stained and mended; grass and mud over its edges.
				int Which = -1;
				double Made = HardAt(S, A, R, T, Which);
				if (Made > 0.0)
				{
					Ink P = Which == 2 ? Over(Look.Paving, { 92, 88, 82 }, 0.6) : Which == 0 ? Look.Paving : Bright(Look.Paving, 0.94);
					P = Bright(P, 1.0 + 0.09 * Fbm(A / 70.0, R / 24.0, Seed ^ 20, 3) + 0.07 * Shows(1.2, T) * Fbm(A / 1.3, R / 1.3, Seed ^ 21, 2));
					if (Look.bPaved && Which != 2)
					{
						const double Slab = 7.5;
						const double SA = A / Slab, SR = (R - RunwayAside) / Slab;
						P = Bright(P, 1.0 + 0.13 * Shows(Slab, T) * (Unit(static_cast<int64_t>(std::floor(SA)), static_cast<int64_t>(std::floor(SR)), Seed ^ 22) - 0.5));
						const double Joint = std::min(std::fabs(SA - std::round(SA)), std::fabs(SR - std::round(SR))) * Slab;
						P = Over(P, { 58, 54, 48 }, 0.62 * Line(Joint, 0.10, std::max(T, 0.45)));
					}
					// (toned down against the eye in the air: thin dark green and brown sprayed over it in blots)
					P = Over(P, Bright(Over(Turf, Mud, 0.4), 0.86), (S.bUntouched ? 0.08 : Which == 0 ? 0.42 : 0.30) * SmoothStep(-0.05, 0.25, Fbm(A / 48.0, R / 30.0, Seed ^ 23, 3)));
					if (Which == 0)
					{
						// Tyre rubber, thickest where they touch down, in streaks along the way they run; oil down the middle.
						const double Across = R - RunwayAside;
						const double Ends = std::max(SmoothStep(620.0, 60.0, A - RunwayFrom), SmoothStep(560.0, 60.0, RunwayTo - A));
						const double Streak = SmoothStep(-0.15, 0.6, Fbm(A / 160.0, Across / 1.1, Seed ^ 24, 3));
						P = Over(P, { 46, 44, 42 }, (0.22 + 0.42 * Ends) * std::exp(-Across * Across / 190.0) * Lerp(0.5, Streak, Shows(1.4, T)));
						for (int M = 0; M < (S.bUntouched ? 0 : 26); ++M) // (squares of it broken out by bombs and laid again, darker)
						{
							const double MA = Lerp(RunwayFrom, RunwayTo, Unit(M, 1, Seed ^ 25)), MR = RunwayAside + (Unit(M, 2, Seed ^ 25) - 0.5) * 48.0;
							const double Half = 3.0 + 5.0 * Unit(M, 3, Seed ^ 25);
							const double Mend = Cover(std::max(std::fabs(A - MA) - Half, std::fabs(R - MR) - 0.7 * Half), 0.0, T);
							P = Over(P, Unit(M, 4, Seed ^ 25) < 0.6 ? Ink{ 74, 71, 67 } : Ink{ 148, 143, 132 }, 0.7 * Mend);
						}
					}
					if (Which == 3)
					{
						// Oil and spilt fuel where they stand.
						P = Over(P, { 40, 37, 34 }, 0.62 * SmoothStep(0.18, 0.55, Fbm(A / 5.5, R / 5.5, Seed ^ 26, 3)));
						for (const Pen& Q : Pens())
						{
							P = Over(P, { 34, 31, 29 }, 0.75 * SmoothStep(4.6, 1.0, std::hypot(A - Q.Ahead, R - (Q.Aside + 2.0)) + 1.2 * Fbm(A / 1.6, R / 1.6, Seed ^ 27, 2)));
						}
					}
					// (dirt trodden and blown over its edges: they are never a ruled line)
					const double Ragged = 0.5 * Shows(2.0, T) * SmoothStep(0.1, 0.5, Fbm(A / 2.6, R / 2.6, Seed ^ 28, 3)) * (1.0 - SmoothStep(0.0, 1.0, Hard(S, A, R, std::max(T, 5.0)) * 1.0 - 0.45));
					Made *= 1.0 - Clamp01(Ragged);
					C = Over(C, P, Made);
				}
				// The landing cross, white cloth pegged out by the runway's side.
				const double CA = std::fabs(A - 588.0), CR = std::fabs(R + 34.0);
				C = Over(C, { 196, 192, 182 }, 0.9 * std::max(std::min(Cover(CA, 6.0, T), Cover(CR, 0.75, T)), std::min(Cover(std::fabs(A - 588.0 - 3.0), 0.75, T), Cover(CR, 4.0, T))));
				// What stands there, for the painter's shadows (its walls and roofs are Build's own).
				double High = 0.0;
				for (const Hall& H : Halls())
				{
					const int Kind = KindOf(S, H);
					if (Kind != 1 && std::fabs(A - H.Ahead) < 0.5 * H.Long && std::fabs(R - H.Aside) < 0.5 * H.Deep)
					{
						High = Kind == 0 ? H.Wall + (H.Ridge - H.Wall) * std::sqrt(std::max(0.0, 1.0 - std::pow((A - H.Ahead) / (0.5 * H.Long), 2.0))) : Kind == 3 ? H.Ridge : Lerp(H.Ridge, H.Wall, std::fabs(R - H.Aside) / (0.5 * H.Deep));
					}
					else if (Kind == 1 && std::fabs(A - H.Ahead) < 0.72 * H.Long && std::fabs(R - H.Aside) < 0.8 * H.Deep)
					{
						const double Edge = std::max(std::fabs(A - H.Ahead) / H.Long, std::fabs(R - H.Aside) / H.Deep);
						C = Over(C, { 40, 37, 34 }, 0.85 * SmoothStep(0.72, 0.46, Edge + 0.12 * Fbm(A / 9.0, R / 9.0, Seed ^ 30, 3))); // (the ground scorched round the fire)
						High = std::fabs(std::fabs(A - H.Ahead) - 0.5 * H.Long) < 0.6 ? H.Wall : 0.0;
					}
				}
				for (const Pen& P : Pens())
				{
					const double D = std::hypot(A - P.Ahead, R - P.Aside);
					if (D > PenR && D < PenR + 6.0 && R < P.Aside + 0.6 * D)
					{
						High = std::max(High, 2.9 * std::min(1.0, std::min((D - PenR) / 1.9, (PenR + 6.4 - D) / 3.4)));
					}
				}
				const size_t At = static_cast<size_t>(J) * static_cast<size_t>(F.W) + static_cast<size_t>(K);
				uint8_t* Px = Rgba + At * 4;
				Px[3] = 255;
				C = In >= 1.0 ? C : Over(Ink{ static_cast<double>(Px[0]), static_cast<double>(Px[1]), static_cast<double>(Px[2]) }, C, In);
				Px[0] = static_cast<uint8_t>(ToSrgbByte(C.R));
				Px[1] = static_cast<uint8_t>(ToSrgbByte(C.G));
				Px[2] = static_cast<uint8_t>(ToSrgbByte(C.B));
				if (Heights)
				{
					Heights[At] = static_cast<float>(In > 0.5 ? High : Heights[At]);
				}
			}
		}
	}

	std::vector<Mesh> Cut(const Mesh& Whole, size_t Most)
	{
		std::vector<Mesh> Out;
		std::vector<int> Now(Whole.Count(), -1); // (each point's number in the piece in hand)
		std::vector<int> Used;
		for (size_t T = 0; T + 2 < Whole.Triangles.size(); T += 3)
		{
			if (Out.empty() || Out.back().Count() + 3 > Most)
			{
				for (const int P : Used) Now[static_cast<size_t>(P)] = -1;
				Used.clear();
				Out.emplace_back();
			}
			Mesh& Piece = Out.back();
			for (size_t C = 0; C < 3; ++C)
			{
				const int P = Whole.Triangles[T + C];
				const size_t At = static_cast<size_t>(P);
				if (Now[At] < 0)
				{
					Now[At] = static_cast<int>(Piece.Count());
					Used.push_back(P);
					for (size_t K = 0; K < 3; ++K)
					{
						Piece.Points.push_back(Whole.Points[At * 3 + K]);
						Piece.Normals.push_back(Whole.Normals[At * 3 + K]);
						Piece.Colours.push_back(Whole.Colours[At * 3 + K]);
					}
				}
				Piece.Triangles.push_back(Now[At]);
			}
		}
		return Out;
	}

	Made Build(const Site& S, const AirLand::Country& Country, const AirLand::Frame& Middle, const uint8_t* Rgba, const float* Heights)
	{
		Made Out;
		const Style Look = S.bUntouched ? AtPeace(StyleOf(S.Nation)) : StyleOf(S.Nation);
		Builder B{ Out.Works, S.Seed ^ 0xB17Dull };
		uint8_t Grass[3] = { 96, 104, 76 };
		Country.GrassInk(Grass);
		const Ink Turf = Trodden(Grass);
		const bool bLeaf = Grass[1] > Grass[0] + 12; // (the grass green: the trees in leaf)
		// ---- The field.
		for (const Hall& H : Halls())
		{
			const int Kind = KindOf(S, H);
			if (Kind <= 1) B.Hangar(H, Look, Kind == 1);
			else if (Kind == 2) B.Hut(H, Look);
			else B.Office(H, Look);
		}
		for (const Pen& P : Pens()) B.Bank(P.Ahead, P.Aside, PenR, { 98, 87, 69 }, Turf);
		if (!S.bUntouched)
		{
			B.Flak(452.0, -72.0, Look);
			B.Flak(716.0, 84.0, Look);
			B.Flak(1080.0, -84.0, Look);
		}
		B.Sleeve(560.0, -66.0);
		// (a water tower on its legs, behind the huts)
		for (const double A : { -2.2, 2.2 })
			for (const double R : { -2.2, 2.2 }) B.Bar({ 1004.0 + A, -462.0 + R, 0.0 }, { 1004.0 + 0.6 * A, -462.0 + 0.6 * R, 17.0 }, 0.18, { 70, 66, 62 });
		B.Round(1004.0, -462.0, 3.0, 3.0, 17.0, 22.0, Bright(Look.Hangar, 1.05), 12);
		B.Round(1004.0, -462.0, 3.1, 0.2, 22.0, 23.6, Look.HutRoof, 12, false);
		// (fuel and kit: drums, crates, a petrol lorry by each second pen, others on the apron and the way round)
		for (int K = 0; K < 46; ++K)
		{
			const double A = 575.0 + 7.0 * (K % 23) + 2.0 * Unit(K, 1, B.Seed), R = -374.0 + 3.0 * (K / 23) + Unit(K, 2, B.Seed);
			if (K % 5 == 4) B.Box(A, R, 1.6, 1.2, 0.0, 1.1, { 116, 98, 70 }, Unit(K, 3, B.Seed));
			else B.Round(A, R, 0.3, 0.3, 0.0, 0.9, K % 3 ? Ink{ 70, 74, 64 } : Ink{ 104, 58, 44 }, 7);
		}
		B.Lorry(488.0, -181.0, 1.9, Look.Lorry, true);
		B.Lorry(640.0, -182.0, 1.2, Look.Lorry, true);
		B.Lorry(530.0, -286.0, 0.2, Look.Lorry, false);
		B.Lorry(548.0, -291.0, 0.35, Bright(Look.Lorry, 0.88), false);
		B.Lorry(436.0, -100.0, -0.5, Look.Lorry, false);
		B.Lorry(806.0, -178.0, 1.5, Look.Lorry, false);
		B.Lorry(905.0, 96.0, 0.1, Look.Lorry, false);
		// (the ground crews: by each pen, by the flak, along the runway's side to see them off)
		for (size_t K = 0; K < Pens().size(); ++K)
		{
			const Pen& P = Pens()[K];
			for (int M = 0; M < 4; ++M)
			{
				const double Way = 2.0 * Pi * Unit(static_cast<int64_t>(K), M, B.Seed ^ 40), Off = 6.8 + 3.0 * Unit(static_cast<int64_t>(K), M + 9, B.Seed ^ 40);
				B.Man(P.Ahead + Off * std::cos(Way), P.Aside + Off * std::sin(Way) + 2.0, Way + Pi, Look.Cloth);
			}
		}
		for (int M = 0; M < 9; ++M) B.Man(498.0 + 2.1 * M + Unit(M, 1, B.Seed ^ 41), -50.0 - 3.0 * Unit(M, 2, B.Seed ^ 41), 1.5, Look.Cloth);
		// ---- Its other fighters, and one's wheels. Set on their tail wheels, nose 11 degrees up, the middle a fifth of
		// the span over the ground.
		const double Sit = 0.19 * S.Span, Nose = 11.0;
		for (size_t K = 0; K < Pens().size(); ++K)
		{
			if (S.bUntouched ? K % 4 != 1 : K == 3 || K == 7) continue; // (two away; or most of them on the apron)
			Out.Fighters.push_back({ Pens()[K].Ahead + 0.6 * (Unit(static_cast<int64_t>(K), 1, B.Seed ^ 42) - 0.5), Pens()[K].Aside + 0.5, Sit, 90.0 + 10.0 * (Unit(static_cast<int64_t>(K), 2, B.Seed ^ 42) - 0.5), Nose, false });
		}
		if (S.bUntouched)
		{
			// (two rows down the apron's far end, which the shot looks at, wing to wing, their noses to the runway)
			const double Pitch = 1.22 * S.Span;
			for (int K = 0; K < 14; ++K) Out.Fighters.push_back({ ApronTo - 14.0 - Pitch * (K % 8) - (K < 8 ? 0.0 : 0.5 * Pitch), K < 8 ? -299.0 : -326.0, Sit, 90.0, Nose, false });
		}
		else
		{
			for (int K = 0; K < 4; ++K) Out.Fighters.push_back({ 588.0 + 1.45 * S.Span * K, -300.0, Sit, 96.0, Nose, false });
		}
		// (a second flight on its way to the runway's end, each weaving a little to see past her own nose)
		for (int K = 0; K < 4; ++K) Out.Fighters.push_back({ 512.0 + 34.0 * K, TaxiAside + (K % 2 ? 1.4 : -1.4), Sit, 180.0 + (K % 2 ? 9.0 : -8.0), Nose, true });
		Mesh Legs;
		LegsOf(Legs, S.Span, Sit, Nose);
		for (const Stand& F : Out.Fighters)
		{
			Carry(Legs, F, F.bRolls ? Out.Wheels : Out.Works);
		}
		// ---- The country: a tree wherever the painter has something tall and leafy, a house wherever it has a roof, out
		// to where the picture's points are too coarse to miss them, and only where the shot looks.
		const double Cell = 7.0;
		const double LookX = std::sin(S.Look), LookY = std::cos(S.Look);
		auto Seen = [&S, LookX, LookY](double X, double Y, double& Off)
		{
			// (the lens is 55 degrees across; the eye moves some 250 m along through the shot)
			const double DX = X - S.EyeX, DY = Y - S.EyeY;
			const double On = DX * LookX + DY * LookY, By = std::fabs(DX * LookY - DY * LookX);
			Off = std::hypot(DX, DY);
			return On > -150.0 && By < 0.56 * On + 230.0;
		};
		auto TexelOf = [&Middle](double X, double Y, int& I, int& J)
		{
			I = static_cast<int>(std::floor((X - Middle.X0) / Middle.Step));
			J = static_cast<int>(std::floor((Middle.Y1() - Y) / Middle.Step));
			return I >= 0 && J >= 0 && I < Middle.W && J < Middle.H;
		};
		const size_t Wide = static_cast<size_t>(Middle.W);
		std::vector<uint8_t> Taken(Wide * static_cast<size_t>(Middle.H), 0);
		// Houses first: each patch of roof (tall and redder than any leaf, in a village, a town or a farm's yard) one
		// gabled house on the patch's own long axis.
		std::vector<size_t> Patch;
		auto Roofed = [&](size_t At)
		{
			const uint8_t* C = Rgba + At * 4;
			return Heights[At] > 6.0f && C[0] > C[1] + 16;
		};
		for (int J = 1; J + 1 < Middle.H; ++J)
		{
			for (int I = 1; I + 1 < Middle.W; ++I)
			{
				const size_t At = static_cast<size_t>(J) * Wide + static_cast<size_t>(I);
				double Off = 0.0;
				if (Taken[At] || !Roofed(At) || !Seen(Middle.X0 + (I + 0.5) * Middle.Step, Middle.Y1() - (J + 0.5) * Middle.Step, Off) || Off > 1900.0)
				{
					continue;
				}
				Patch.assign(1, At);
				Taken[At] = 1;
				double SX = 0.0, SY = 0.0, SXX = 0.0, SYY = 0.0, SXY = 0.0, High = 0.0;
				Ink Tile;
				for (size_t K = 0; K < Patch.size() && Patch.size() < 400; ++K)
				{
					const int CellI = static_cast<int>(Patch[K] % Wide), CellJ = static_cast<int>(Patch[K] / Wide);
					if (CellI < 1 || CellJ < 1 || CellI + 1 >= Middle.W || CellJ + 1 >= Middle.H) continue;
					for (const size_t Next : { Patch[K] - 1, Patch[K] + 1, Patch[K] - Wide, Patch[K] + Wide })
					{
						if (!Taken[Next] && Roofed(Next))
						{
							Taken[Next] = 1;
							Patch.push_back(Next);
						}
					}
				}
				const double N = static_cast<double>(Patch.size());
				for (const size_t P : Patch)
				{
					const double X = Middle.X0 + (static_cast<double>(P % Wide) + 0.5) * Middle.Step, Y = Middle.Y1() - (static_cast<double>(P / Wide) + 0.5) * Middle.Step;
					double A = 0.0, R = 0.0;
					ToField(S, X, Y, A, R);
					SX += A;
					SY += R;
					SXX += A * A;
					SYY += R * R;
					SXY += A * R;
					High = std::max(High, static_cast<double>(Heights[P]));
					Tile.R += Rgba[P * 4];
					Tile.G += Rgba[P * 4 + 1];
					Tile.B += Rgba[P * 4 + 2];
				}
				if (N * Middle.Step * Middle.Step < 28.0 || Patch.size() >= 400) continue;
				const double A = SX / N, R = SY / N, VA = SXX / N - A * A, VR = SYY / N - R * R, VC = SXY / N - A * R;
				const double Yaw = 0.5 * std::atan2(2.0 * VC, VA - VR), Root = std::sqrt(0.25 * (VA - VR) * (VA - VR) + VC * VC), Mean = 0.5 * (VA + VR);
				const double Long = std::clamp(std::sqrt(12.0 * (Mean + Root)), 7.0, 34.0), Deep = std::clamp(std::sqrt(12.0 * std::max(0.0, Mean - Root)), 6.0, 15.0);
				const double Ridge = std::clamp(High, 7.0, 12.0);
				const Ink Walls = Unit(static_cast<int64_t>(A), static_cast<int64_t>(R), B.Seed ^ 50) < 0.55 ? Ink{ 132, 84, 66 } : Ink{ 158, 150, 134 };
				B.House(A, R, Long, Deep, 0.5 * Ridge, Ridge, Walls, Bright(Tile, 1.0 / N), Yaw);
				++Out.Houses;
			}
		}
		// Trees: one to a cell, near its middle, tall in a wood and low in a hedge. Every cell's tree first (Saplings), then
		// as many of them as a field may stand (Steps).
		const double Far = 2100.0;
		const int CellsHalf = static_cast<int>(Far / Cell);
		struct Sapling
		{
			int64_t GI = 0, GJ = 0;
			double X = 0.0, Y = 0.0, A = 0.0, R = 0.0, Off = 0.0, High = 0.0;
			Ink Leaf;
			Builder::Growth Kind = Builder::Growth::Leafy;
			bool bEdge = false;
		};
		std::vector<Sapling> Saplings;
		const size_t CellsWide = static_cast<size_t>(2 * CellsHalf + 1);
		std::vector<uint8_t> Wooded(CellsWide * CellsWide, 0);
		for (int J = -CellsHalf; J <= CellsHalf; ++J)
		{
			for (int I = -CellsHalf; I <= CellsHalf; ++I)
			{
				const int64_t GI = static_cast<int64_t>(std::floor(S.EyeX / Cell)) + I, GJ = static_cast<int64_t>(std::floor(S.EyeY / Cell)) + J;
				double Off = 0.0;
				const double CX = (static_cast<double>(GI) + 0.5) * Cell, CY = (static_cast<double>(GJ) + 0.5) * Cell;
				if (!Seen(CX, CY, Off) || Off > Far) continue;
				const double X = CX + (Unit(GI, GJ, B.Seed ^ 60) - 0.5) * 0.7 * Cell, Y = CY + (Unit(GI, GJ, B.Seed ^ 61) - 0.5) * 0.7 * Cell;
				int TI = 0, TJ = 0;
				if (!TexelOf(X, Y, TI, TJ)) continue;
				// (the tallest leafy point near it)
				size_t Best = 0;
				double Tall = 0.0;
				int Leafy = 0, Asked = 0;
				for (int DJ = -5; DJ <= 5; ++DJ)
				{
					for (int DI = -5; DI <= 5; ++DI)
					{
						const int CellI = TI + DI, CellJ = TJ + DJ;
						if (CellI < 0 || CellJ < 0 || CellI >= Middle.W || CellJ >= Middle.H) continue;
						const size_t At = static_cast<size_t>(CellJ) * Wide + static_cast<size_t>(CellI);
						++Asked;
						const bool bLeafy = Heights[At] > 2.6f && !Taken[At] && !Roofed(At);
						Leafy += bLeafy ? 1 : 0;
						if (bLeafy && std::abs(DI) <= 1 && std::abs(DJ) <= 1 && Heights[At] > Tall)
						{
							Tall = Heights[At];
							Best = At;
						}
					}
				}
				if (Tall <= 0.0) continue;
				double A = 0.0, R = 0.0;
				ToField(S, X, Y, A, R);
				if (Bounds(S, A, R) < 4.0) continue;
				const uint8_t* C = Rgba + Best * 4;
				Sapling T;
				T.GI = GI;
				T.GJ = GJ;
				T.X = CX;
				T.Y = CY;
				T.A = A;
				T.R = R;
				T.Off = Off;
				T.Leaf = Ink{ static_cast<double>(C[0]), static_cast<double>(C[1]), static_cast<double>(C[2]) };
				const bool bFir = T.Leaf.G > T.Leaf.R + 6.0 && T.Leaf.G < 78.0;
				T.Kind = bFir ? Builder::Growth::Fir : T.Leaf.G > T.Leaf.R + 3.0 ? Builder::Growth::Leafy : Builder::Growth::Bare;
				const double Wood = static_cast<double>(Leafy) / std::max(1, Asked), Any = Unit(GI, GJ, B.Seed ^ 62);
				T.High = Wood > 0.55 ? 10.5 + 8.5 * Any + (bFir ? 2.5 : 0.0) : 4.5 + 7.5 * Any * Any;
				Saplings.push_back(T);
				Wooded[static_cast<size_t>(J + CellsHalf) * CellsWide + static_cast<size_t>(I + CellsHalf)] = 1;
			}
		}
		// How they stand, by how far off the eye: every cell's tree to 1,200 m, seven-sided to 700 m and five-sided beyond;
		// past that one cell in two, four-sided, its crown wider. So every field had them, and has them still wherever its
		// trees are no more than a field may stand (TreeFacesMost). In deep forest they are more: under the fighters'
		// sweep over Luxembourg the woods stood 21,216 trees in 881,107 faces, twice air_field_test's 420,000;
		// 33,580 of the 38,006 cells lay past 1,200 m, and the 4,451 trees nearer were 262,624 faces of it.
		// There the trees inside a wood are made cheaper, the first step of Steps that fits, and those at its edge toward
		// the eye (bEdge: bare ground within EdgeCells cells that way) stand as ever: from the take-off's height a wood
		// 1 km off is its front rows and, over them, the tops of the rest. Inside, past 1,200 m, each is its crown's mass
		// alone (Builder::Tuft, 12 faces for 50, a fir 4 for 20); then from 700 to 1,200 m (bMid) they stand as the far
		// ones always did, one cell in two and four-sided; then the far ones one cell in four, in eight, in sixteen, each
		// crown as much wider as closes the wood over the cells left bare. By lot besides (Kept under 1) only if the
		// last step is still over. (That field: the second step, 294,351 faces of trees.)
		constexpr int EdgeCells = 4;
		for (Sapling& T : Saplings)
		{
			if (T.Off < 700.0) continue;
			const double TowardX = (S.EyeX - T.X) / T.Off, TowardY = (S.EyeY - T.Y) / T.Off;
			for (int K = 1; K <= EdgeCells && !T.bEdge; ++K)
			{
				const int64_t CI = static_cast<int64_t>(std::floor((T.X + TowardX * Cell * K) / Cell)) - static_cast<int64_t>(std::floor(S.EyeX / Cell)) + CellsHalf;
				const int64_t CJ = static_cast<int64_t>(std::floor((T.Y + TowardY * Cell * K) / Cell)) - static_cast<int64_t>(std::floor(S.EyeY / Cell)) + CellsHalf;
				T.bEdge = CI < 0 || CJ < 0 || CI >= static_cast<int64_t>(CellsWide) || CJ >= static_cast<int64_t>(CellsWide)
					|| !Wooded[static_cast<size_t>(CJ) * CellsWide + static_cast<size_t>(CI)];
			}
		}
		struct Thinning
		{
			/** Inside a far wood: 0 as ever, else Tufts, one cell in two (1), four (2), eight (3), sixteen (4). */
			int Far;
			bool bMid;
		};
		static constexpr Thinning Steps[] = { { 0, false }, { 1, false }, { 1, true }, { 2, true }, { 3, true }, { 4, true } };
		static constexpr double Wider[] = { 1.0, 1.45, 2.0, 2.7, 3.7 };
		struct Standing
		{
			int Thinned, Sides;
			bool bPlain;
		};
		auto How = [](const Sapling& T, const Thinning& By)
		{
			if (T.Off < 700.0) return Standing{ 0, 7, false };
			if (T.Off < 1200.0) return By.bMid && !T.bEdge ? Standing{ 1, 4, false } : Standing{ 0, 5, false };
			if (!(T.Off > 1200.0)) return Standing{ 0, 4, false };
			return By.Far > 0 && !T.bEdge ? Standing{ By.Far, 4, true } : Standing{ 1, 4, false };
		};
		auto Stands = [](const Sapling& T, int Thinned)
		{
			const bool bBothEven = !((T.GI | T.GJ) & 1);
			return Thinned == 0 || (Thinned == 1 ? !((T.GI ^ T.GJ) & 1) : Thinned == 2 ? bBothEven : Thinned == 3 ? bBothEven && !(((T.GI >> 1) ^ (T.GJ >> 1)) & 1) : !((T.GI | T.GJ) & 3));
		};
		auto FacesOf = [](Builder::Growth Kind, const Standing& As)
		{
			// (Builder::Tree: a crown is five faces a side, a lump's crown two sides fewer, a spray of twigs three faces;
			// Builder::Tuft: three faces a side, a fir one)
			if (As.bPlain) return Kind == Builder::Growth::Fir ? As.Sides : 3 * As.Sides;
			const int Lumps = As.Sides >= 6 ? 4 : As.Sides >= 5 ? 3 : 2, Small = std::max(3, As.Sides - 2);
			return Kind == Builder::Growth::Fir ? 5 * As.Sides : Kind == Builder::Growth::Bare ? 5 * Small + 3 * (Lumps + 2) : 5 * As.Sides + Lumps * 5 * Small;
		};
		auto FacesBy = [&](const Thinning& By, bool bPlainOnly)
		{
			size_t Sum = 0;
			for (const Sapling& T : Saplings)
			{
				const Standing As = How(T, By);
				if (Stands(T, As.Thinned) && (!bPlainOnly || As.bPlain)) Sum += static_cast<size_t>(FacesOf(T.Kind, As));
			}
			return Sum;
		};
		Thinning By = Steps[0];
		for (const Thinning& Try : Steps)
		{
			By = Try;
			if (FacesBy(Try, false) <= TreeFacesMost) break;
		}
		double Kept = 1.0;
		if (const size_t All = FacesBy(By, false); All > TreeFacesMost)
		{
			const size_t Plain = FacesBy(By, true), Rest = All - Plain;
			Kept = Plain > 0 && TreeFacesMost > Rest ? static_cast<double>(TreeFacesMost - Rest) / static_cast<double>(Plain) : 0.0;
		}
		for (const Sapling& T : Saplings)
		{
			const Standing As = How(T, By);
			if (!Stands(T, As.Thinned)) continue;
			if (Kept < 1.0 && As.bPlain && Unit(T.GI, T.GJ, B.Seed ^ 64) >= Kept) continue;
			const bool bFir = T.Kind == Builder::Growth::Fir;
			const double Broad = (bFir ? 0.21 : 0.36) * T.High * Wider[As.Thinned] + 0.6;
			const uint64_t Key = static_cast<uint64_t>(T.GI) * 73856093ull ^ static_cast<uint64_t>(T.GJ) * 19349663ull;
			if (As.bPlain) B.Tuft(T.A, T.R, T.High, Broad, T.Leaf, T.Kind, As.Sides, Key);
			else B.Tree(T.A, T.R, T.High, Broad, T.Leaf, T.Kind, As.Sides, Key);
			++Out.Trees;
		}
		// (a few on the field itself: round the huts and the watch office)
		for (int K = 0; K < 54; ++K)
		{
			const double A = 430.0 + 540.0 * Unit(K, 1, B.Seed ^ 63), R = K % 3 ? -536.0 + 9.0 * Unit(K, 2, B.Seed ^ 63) : -452.0 + 7.0 * Unit(K, 2, B.Seed ^ 63);
			const bool bFir = K % 4 == 1;
			if (S.bPalms && K % 3 != 1)
			{
				B.Palm(A, R, 9.0 + 7.0 * Unit(K, 3, B.Seed ^ 63), 990000u + static_cast<uint64_t>(K));
				continue;
			}
			B.Tree(A, R, 8.0 + 6.0 * Unit(K, 3, B.Seed ^ 63), 2.6 + 1.6 * Unit(K, 4, B.Seed ^ 63), bFir ? Ink{ 46, 58, 44 } : Over(Bright(Turf, 0.72), { 84, 74, 62 }, 0.6), bFir ? Builder::Growth::Fir : bLeaf ? Builder::Growth::Leafy : Builder::Growth::Bare, 7, 990000u + static_cast<uint64_t>(K));
		}
		return Out;
	}
}
