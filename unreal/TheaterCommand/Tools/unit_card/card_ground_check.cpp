#include "card_ground_check.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <mutex>

namespace CardGroundCheck
{
	namespace
	{
		using V = std::array<double, 3>;
		V operator+(const V& A, const V& B) { return { A[0] + B[0], A[1] + B[1], A[2] + B[2] }; }
		V operator-(const V& A, const V& B) { return { A[0] - B[0], A[1] - B[1], A[2] - B[2] }; }
		V operator*(const V& A, double S) { return { A[0] * S, A[1] * S, A[2] * S }; }
		double Dot(const V& A, const V& B) { return A[0] * B[0] + A[1] * B[1] + A[2] * B[2]; }
		V Unit(const V& A) { return A * (1.0 / std::sqrt(Dot(A, A))); }

		constexpr double TanWide = 0.17632698070846498; // (half of the studio lens's 20 degrees)

		struct Camera
		{
			V Eye, Ahead, Across, Upward;
			int Wide = 184, High = 112;
			double Turn = 0.0; // (the machine's, about her upright)
			std::string Name;
			void Face(const V& From)
			{
				Ahead = From * -1.0;
				Across = Unit({ -Ahead[1], Ahead[0], 0.0 });
				Upward = { Ahead[1] * Across[2] - Ahead[2] * Across[1], Ahead[2] * Across[0] - Ahead[0] * Across[2], Ahead[0] * Across[1] - Ahead[1] * Across[0] };
			}
		};

		/** AimStudioCamera, ShootPortrait and FitStudioCamera, as they stand in CampaignMapActor.cpp. */
		std::vector<Camera> CamerasFor(const Shape& S)
		{
			std::vector<Camera> Out;
			const V Quarter = Unit({ -0.78, -0.5, 0.36 }), Over = Unit({ -0.5, -0.72, 0.5 });
			const auto Fit = [&S](Camera& C, const V& From, double HighOverWide, double Fill)
			{
				C.Face(From);
				const double TanHigh = TanWide * HighOverWide;
				V Aim{ 0.0, 0.0, 0.0 };
				double Back = std::sqrt(S.Half[0] * S.Half[0] + S.Half[1] * S.Half[1] + S.Half[2] * S.Half[2]) / TanWide;
				for (int Try = 0; Try < 6; ++Try)
				{
					double Least[2] = { 1e9, 1e9 }, Most[2] = { -1e9, -1e9 };
					for (size_t K = 0; K + 2 < S.Outermost.size(); K += 3)
					{
						const V Off = V{ S.Outermost[K], S.Outermost[K + 1], S.Outermost[K + 2] } - Aim;
						const double Depth = std::max(Back + Dot(Off, C.Ahead), 1.0), Seen[2] = { Dot(Off, C.Across) / Depth, Dot(Off, C.Upward) / Depth };
						for (int Way = 0; Way < 2; ++Way)
						{
							Least[Way] = std::min(Least[Way], Seen[Way]);
							Most[Way] = std::max(Most[Way], Seen[Way]);
						}
					}
					Aim = Aim + (C.Across * (Least[0] + Most[0]) + C.Upward * (Least[1] + Most[1])) * (0.5 * Back);
					Back *= std::clamp(std::max((Most[0] - Least[0]) * 0.5 / (TanWide * Fill), (Most[1] - Least[1]) * 0.5 / (TanHigh * Fill)), 0.2, 5.0);
				}
				C.Eye = Aim + From * Back;
			};
			for (const bool bLarge : { false, true })
			{
				Camera C;
				C.Name = bLarge ? "large" : "small";
				C.Wide = bLarge ? 552 : 184;
				C.High = bLarge ? 336 : 112;
				if (S.Of == CardGround::Place::Sky)
				{
					Fit(C, Over, 336.0 / 552.0, 0.9);
				}
				else if (bLarge && S.Of == CardGround::Place::Sea)
				{
					Fit(C, Quarter, 336.0 / 552.0, 0.9);
				}
				else
				{
					C.Face(Quarter);
					double Back = S.Radius / TanWide * 1.02;
					if (bLarge)
					{
						const auto Half = [&S](const V& Axis) { return std::fabs(S.Half[0] * Axis[0]) + std::fabs(S.Half[1] * Axis[1]) + std::fabs(S.Half[2] * Axis[2]); };
						Back = std::max(Half(C.Across) / TanWide, Half(C.Upward) / (TanWide * 336.0 / 552.0)) * 1.1 + Half(C.Ahead) * 0.5;
					}
					C.Eye = Quarter * Back;
				}
				Out.push_back(C);
			}
			for (int Side = 0; Side < 8; ++Side)
			{
				Camera C;
				C.Name = "turning" + std::to_string(Side);
				C.Wide = 420;
				C.High = 260;
				C.Turn = Side * 0.7853981633974483;
				C.Face(Quarter);
				C.Eye = Quarter * (S.Radius / TanWide * 1.02);
				Out.push_back(C);
			}
			return Out;
		}

		struct Film
		{
			int Wide, High;
			std::vector<float> Depth, Light;     // (one over the depth; the light on the screen, three a point)
			std::vector<uint8_t> Of;             // (0 nothing, 1 the backdrop, 2 the machine)
			Film(int W, int H) : Wide(W), High(H), Depth(static_cast<size_t>(W * H), 0.0f), Light(static_cast<size_t>(W * H * 3), 0.0f), Of(static_cast<size_t>(W * H), 0) {}
		};

		/** One sheet through the lens. bOneSided: only the side the engine would draw. */
		void Draw(Film& F, const Camera& C, const std::vector<float>& At, const std::vector<uint8_t>& Colour, const std::vector<uint32_t>& Corners, double Scale, const V& Off, double Turn, double Stops, uint8_t Mark, bool bOneSided)
		{
			struct Seen { double X, Y, One; std::array<double, 3> Ink; V Place; };
			const size_t Points = At.size() / 3;
			std::vector<Seen> All(Points);
			const double Cos = std::cos(Turn), Sin = std::sin(Turn);
			for (size_t K = 0; K < Points; ++K)
			{
				const double X = At[K * 3] * Scale, Y = At[K * 3 + 1] * Scale;
				Seen& P = All[K];
				P.Place = V{ X * Cos - Y * Sin, X * Sin + Y * Cos, At[K * 3 + 2] * Scale } + Off;
				const V Ray = P.Place - C.Eye;
				const double Depth = std::max(Dot(Ray, C.Ahead), 1.0);
				P.One = 1.0 / Depth;
				P.X = F.Wide * 0.5 * (1.0 + Dot(Ray, C.Across) * P.One / TanWide);
				P.Y = F.High * 0.5 - F.Wide * 0.5 * Dot(Ray, C.Upward) * P.One / TanWide;
				double Screen[3];
				CardGround::SeenAs(&Colour[K * 4], Stops, Screen);
				P.Ink = { Screen[0], Screen[1], Screen[2] };
			}
			for (size_t T = 0; T + 2 < Corners.size(); T += 3)
			{
				const Seen &A = All[Corners[T]], &B = All[Corners[T + 1]], &D = All[Corners[T + 2]];
				const V U = B.Place - A.Place, W = D.Place - A.Place, Face{ U[1] * W[2] - U[2] * W[1], U[2] * W[0] - U[0] * W[2], U[0] * W[1] - U[1] * W[0] };
				if (bOneSided && Dot(Face, C.Eye - A.Place) <= 0.0)
				{
					continue;
				}
				const double Area = (B.X - A.X) * (D.Y - A.Y) - (D.X - A.X) * (B.Y - A.Y);
				if (std::fabs(Area) < 1e-9)
				{
					continue;
				}
				double Shade = 1.0;
				if (Mark == 2)
				{
					const V N = Unit(Face);
					const double Up = std::fabs(N[2]), Side = std::max(0.0, std::fabs(Dot(N, Unit({ -0.4, -0.8, 0.45 }))));
					Shade = 0.45 + 0.35 * Up + 0.30 * Side;
				}
				const int X0 = std::max(0, static_cast<int>(std::floor(std::min({ A.X, B.X, D.X })))), X1 = std::min(F.Wide - 1, static_cast<int>(std::ceil(std::max({ A.X, B.X, D.X }))));
				const int Y0 = std::max(0, static_cast<int>(std::floor(std::min({ A.Y, B.Y, D.Y })))), Y1 = std::min(F.High - 1, static_cast<int>(std::ceil(std::max({ A.Y, B.Y, D.Y }))));
				for (int Y = Y0; Y <= Y1; ++Y)
				{
					for (int X = X0; X <= X1; ++X)
					{
						const double PX = X + 0.5, PY = Y + 0.5;
						const double Wb = ((PX - A.X) * (D.Y - A.Y) - (D.X - A.X) * (PY - A.Y)) / Area, Wd = ((B.X - A.X) * (PY - A.Y) - (PX - A.X) * (B.Y - A.Y)) / Area, Wa = 1.0 - Wb - Wd;
						if (Wa < -1e-7 || Wb < -1e-7 || Wd < -1e-7)
						{
							continue;
						}
						const double One = Wa * A.One + Wb * B.One + Wd * D.One;
						const size_t P = static_cast<size_t>(Y * F.Wide + X);
						if (One <= F.Depth[P])
						{
							continue;
						}
						F.Depth[P] = static_cast<float>(One);
						F.Of[P] = Mark;
						for (size_t K = 0; K < 3; ++K) { F.Light[P * 3 + K] = static_cast<float>(Shade * (Wa * A.Ink[K] + Wb * B.Ink[K] + Wd * D.Ink[K])); }
					}
				}
			}
		}

		const CardGround::Sheet& Kept(CardGround::Place Of, bool bTurning)
		{
			static std::mutex Making;
			static CardGround::Sheet Made[4][2];
			const std::lock_guard<std::mutex> Lock(Making);
			CardGround::Sheet& S = Made[static_cast<int>(Of)][bTurning ? 1 : 0];
			if (S.Points() == 0)
			{
				const double Over[3] = { -0.5, -0.72, 0.5 }, Quarter[3] = { -0.78, -0.5, 0.36 };
				S = CardGround::Behind(Of, Of == CardGround::Place::Sky && !bTurning ? Over : Quarter);
			}
			return S;
		}
	}

	std::string Look(const Shape& S, const std::string& Pictures, std::string& OutSaid)
	{
		const bool bSky = S.Of == CardGround::Place::Sky;
		const double Stops = bSky ? CardGround::SkyStops : 0.0;
		std::vector<float> Rel(S.At.size());
		for (size_t K = 0; K < S.At.size(); ++K) { Rel[K] = static_cast<float>((S.At[K] - (K % 3 == 2 ? S.Ground : 0.0)) / S.Radius); }
		const CardGround::Sheet Under = CardGround::Under(S.Of, Rel, S.Corners);
		if (bSky != (Under.Points() == 0))
		{
			return "ground under an aircraft, or none under what stands on it";
		}
		double Worst = 1e9;
		std::string Cut;
		for (const Camera& C : CamerasFor(S))
		{
			Film F(C.Wide, C.High);
			const CardGround::Sheet& Back = Kept(S.Of, C.Name.rfind("turning", 0) == 0);
			for (const CardGround::Sheet* Each : { &Back, &Under })
			{
				for (const float V_ : Each->At) { if (!std::isfinite(V_)) return "a point of the backdrop is no number"; }
				if (Each->Colour.size() != Each->Points() * 4) return "a point of the backdrop has no colour";
			}
			Draw(F, C, Back.At, Back.Colour, Back.Corners, S.Radius, V{ 0.0, 0.0, bSky ? 0.0 : S.Ground }, 0.0, Stops, 1, true);
			if (!bSky) Draw(F, C, Under.At, Under.Colour, Under.Corners, S.Radius, V{ 0.0, 0.0, S.Ground }, C.Turn, Stops, 1, true);
			const size_t Bare = static_cast<size_t>(std::count(F.Of.begin(), F.Of.end(), uint8_t(0)));
			if (Bare > 0)
			{
				return "the " + C.Name + " picture sees " + std::to_string(Bare) + " points past the backdrop";
			}
			const std::vector<uint8_t> Before = F.Of;
			const std::vector<float> Behind = F.Light;
			Draw(F, C, S.At, S.Colour, S.Corners, 1.0, V{ 0.0, 0.0, 0.0 }, C.Turn, Stops, 2, false);
			const size_t Hers = static_cast<size_t>(std::count(F.Of.begin(), F.Of.end(), uint8_t(2)));
			// (a vehicle's aerial may leave her picture; a ship and an aircraft are seen whole)
			size_t Past = 0;
			for (size_t P = 0; P < F.Of.size(); ++P)
			{
				const int X = static_cast<int>(P) % F.Wide, Y = static_cast<int>(P) / F.Wide;
				Past += F.Of[P] == 2 && (X == 0 || Y == 0 || X == F.Wide - 1 || Y == F.High - 1) ? 1 : 0;
			}
			if (S.Of != CardGround::Place::Field && Past > 0) Cut = "she is cut off at the edge of the " + C.Name + " picture";
			// (how light the picture is just outside her outline: the black she stood on is what this is for)
			double Rim = 0.0;
			size_t Many = 0;
			for (int Y = 1; Y + 1 < F.High; ++Y)
			{
				for (int X = 1; X + 1 < F.Wide; ++X)
				{
					const size_t P = static_cast<size_t>(Y * F.Wide + X), Row = static_cast<size_t>(F.Wide);
					if (F.Of[P] == 1 && (F.Of[P - 1] == 2 || F.Of[P + 1] == 2 || F.Of[P - Row] == 2 || F.Of[P + Row] == 2))
					{
						Rim += 0.2126 * Behind[P * 3] + 0.7152 * Behind[P * 3 + 1] + 0.0722 * Behind[P * 3 + 2];
						++Many;
					}
				}
			}
			if (Hers * 50 < static_cast<size_t>(F.Wide * F.High) || Many == 0)
			{
				return "she is hardly in the " + C.Name + " picture";
			}
			Worst = std::min(Worst, Rim / static_cast<double>(Many));
			if (!Pictures.empty() && (C.Turn == 0.0 || C.Name == "turning3"))
			{
				std::string File = Pictures + "/" + S.Name + "-" + C.Name;
				std::replace(File.begin() + static_cast<std::ptrdiff_t>(Pictures.size() + 1), File.end(), ':', '-');
				for (const bool bEmpty : { false, true })
				{
					if (FILE* Out = std::fopen((File + (bEmpty ? "-empty.ppm" : ".ppm")).c_str(), "wb"))
					{
						std::fprintf(Out, "P6\n%d %d\n255\n", F.Wide, F.High);
						for (const float L : bEmpty ? Behind : F.Light) { std::fputc(static_cast<int>(std::clamp(L, 0.0f, 255.0f)), Out); }
						std::fclose(Out);
					}
				}
			}
		}
		char Said[64];
		std::snprintf(Said, sizeof(Said), "  round her %3.0f", Worst);
		OutSaid += Said;
		if (Worst < 50.0) // (a heavy tank's own shade on the mud is the darkest of them all, about 55: the KV-1's)
		{
			return "the picture is too dark round her to tell a dark machine by";
		}
		return Cut;
	}
}
