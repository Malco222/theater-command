#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

/**
 * The bombs and torpedoes that fall in the battle in the air, as the real ones were (release 2, 16 December 2026; Brian,
 * with a wartime photograph of a B-17 letting go a stick of ten: "make the bombs look realistic"). Before this every one
 * was the same plain six-sided grey rod, 2 m by 0.4 (a torpedo 5.5 m by 0.56): the row "flyBombLook" off draws that rod
 * still, to the byte.
 *
 * Plain C++, with no engine in it, so that the cloud's tools build and measure the very shapes the game draws
 * (Tools/air_show/air_bombs_test.cpp) and Blender renders them (Tools/bomb_look.py). The game's side is thin: it copies a
 * Shape's points into a mesh and stands each falling bomb along its fall, turned by Sway.
 *
 * What is true to the real ones, and where it is from:
 * - US AN-M64 500 lb general purpose: 57 to 59 in overall, 14.2 in body, box fin 18.9 in across; olive drab, a 1 in
 *   yellow band at the nose and at the rear of the body and a 1/4 in one at the centre of gravity (the Harrington
 *   museum's and the ordnance manual's pages, read 16 December 2026). AN-M65 1,000 lb: 67 in by 18.8 in, the same paint.
 * - German SC 250: 164 cm overall, 117.3 cm body, 36.8 cm; four fins braced by struts; SC 500: 202 cm by 47 cm. Painted
 *   field grey, with a yellow stripe along the tail cone between each pair of fins (yellow: SC).
 * - British 500 lb MC with the No. 25 tail: 70.6 in overall, 41 in body, 12.9 in, a 28 in tail ending in a drum of the
 *   body's width; dark green, a 1/2 in red band round the nose and a 1 in light green one at the base of the ogive.
 *   1,000 lb MC: 72.6 in by 17.75 in.
 * - Japanese navy Type 99 No. 25 (250 kg): 170 cm overall, 71 cm tail, 30 cm; four fins braced by box struts; grey, a
 *   green nose and green tail struts. Type 99 No. 80 (the Kate's 800 kg, made from a 41 cm shell): 243 cm, 110 cm tail,
 *   40.9 cm.
 * - Soviet FAB-100: 96 cm by 26.7 cm, 34.5 cm across the fins; dark grey. (From memory, as are the German and Soviet
 *   paints and the Italian bomb: to be checked by the historian.)
 * - Torpedoes: the US Mark 13 (4.09 m by 57 cm, short and fat), the Japanese Type 91 (5.27 m by 45 cm, with the wooden
 *   plates on its fins that broke away in the water), and an 18 in one for everyone else (5.2 m by 45 cm).
 * Paint is one look for the whole war (Brian, 26 November 2026: markings and paint never by the year).
 *
 * How they leave: a bomb goes out level, as the aircraft flies, and noses over as its fall steepens: the game stands it
 * along its velocity, which is exactly that. As the air takes its fins it rocks a few degrees and steadies within about
 * two seconds (Sway). The He 111 and the SM.79 stowed their bombs nose up in cells: theirs leave tail first and swing
 * over (LoadFor's bTailFirst).
 */
namespace AirBombs
{
	/** A paint: sRGB bytes, as a model file's colours are. */
	struct Paint
	{
		std::uint8_t R = 0, G = 0, B = 0;
	};

	/**
	 * A shape: its points (x, y, z), their outward facings (unit), their paints, and its triangles, three points each,
	 * counter-clockwise seen from outside (taking x, y, z as a right-handed frame; the game's own Face orders them for
	 * the engine by the facings). Metres, about the bomb's own middle, its nose along +X and its lugs up +Z.
	 */
	struct Shape
	{
		std::vector<double> Points, Facings;
		std::vector<Paint> Paints;
		std::vector<int> Triangles;
		int Count() const { return static_cast<int>(Paints.size()); }
	};

	/** The making of a shape: a turned body, flat plates, tubes and struts. */
	namespace Making
	{
		inline constexpr double Pi = 3.14159265358979323846;

		struct V3
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
		};
		inline V3 operator+(const V3& A, const V3& B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
		inline V3 operator-(const V3& A, const V3& B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
		inline V3 operator*(const V3& A, double By) { return { A.X * By, A.Y * By, A.Z * By }; }
		inline double Dot(const V3& A, const V3& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		inline V3 Cross(const V3& A, const V3& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
		inline V3 Unit(const V3& A)
		{
			const double Long = std::sqrt(Dot(A, A));
			return Long > 1.0e-12 ? A * (1.0 / Long) : V3{ 1.0, 0.0, 0.0 };
		}

		/** A paint darker (By under 1) or paler. */
		inline Paint Dim(const Paint& P, double By)
		{
			const auto One = [By](std::uint8_t C) { return static_cast<std::uint8_t>(std::clamp(std::lround(C * By), 0L, 255L)); };
			return { One(P.R), One(P.G), One(P.B) };
		}

		inline int Add(Shape& S, const V3& At, const V3& Facing, const Paint& Ink)
		{
			const V3 F = Unit(Facing);
			S.Points.insert(S.Points.end(), { At.X, At.Y, At.Z });
			S.Facings.insert(S.Facings.end(), { F.X, F.Y, F.Z });
			S.Paints.push_back(Ink);
			return S.Count() - 1;
		}

		inline V3 PointOf(const Shape& S, int K) { return { S.Points[K * 3], S.Points[K * 3 + 1], S.Points[K * 3 + 2] }; }
		inline V3 FacingOf(const Shape& S, int K) { return { S.Facings[K * 3], S.Facings[K * 3 + 1], S.Facings[K * 3 + 2] }; }

		/** A triangle, put counter-clockwise seen from the side its points face; one with no area is left out. */
		inline void Tri(Shape& S, int A, int B, int C)
		{
			const V3 Flat = Cross(PointOf(S, B) - PointOf(S, A), PointOf(S, C) - PointOf(S, A));
			if (Dot(Flat, Flat) < 1.0e-18) return;
			const V3 Out = FacingOf(S, A) + FacingOf(S, B) + FacingOf(S, C);
			if (Dot(Flat, Out) >= 0.0) S.Triangles.insert(S.Triangles.end(), { A, B, C });
			else S.Triangles.insert(S.Triangles.end(), { A, C, B });
		}

		/** A flat face of four corners in order round it, facing Out. */
		inline void Quad(Shape& S, const V3& A, const V3& B, const V3& C, const V3& D, const V3& Out, const Paint& Ink)
		{
			const int IA = Add(S, A, Out, Ink), IB = Add(S, B, Out, Ink), IC = Add(S, C, Out, Ink), ID = Add(S, D, Out, Ink);
			Tri(S, IA, IB, IC);
			Tri(S, IA, IC, ID);
		}

		/** A thin plate of four corners in order round it, Thick through: its two faces, each in its own paint (its edges
		 * are too thin to be seen). */
		inline void Plate(Shape& S, const V3& A, const V3& B, const V3& C, const V3& D, double Thick, const Paint& Up, const Paint& Down)
		{
			const V3 Out = Unit(Cross(B - A, D - A));
			const V3 Half = Out * (Thick * 0.5);
			Quad(S, A + Half, B + Half, C + Half, D + Half, Out, Up);
			Quad(S, A - Half, B - Half, C - Half, D - Half, Out * -1.0, Down);
		}

		/** A four-sided strut from From to To, Half its half-width. */
		inline void Strut(Shape& S, const V3& From, const V3& To, double Half, const Paint& Ink)
		{
			const V3 Axis = Unit(To - From);
			const V3 Side = Unit(Cross(Axis, std::abs(Axis.X) < 0.9 ? V3{ 1.0, 0.0, 0.0 } : V3{ 0.0, 1.0, 0.0 }));
			const V3 Other = Cross(Axis, Side);
			const V3 Outs[4] = { Side, Other, Side * -1.0, Other * -1.0 };
			for (int K = 0; K < 4; ++K)
			{
				const V3 Out = Outs[K], Along = Outs[(K + 1) % 4];
				Quad(S, From + Out * Half - Along * Half, From + Out * Half + Along * Half, To + Out * Half + Along * Half, To + Out * Half - Along * Half, Out, Ink);
			}
		}

		/** A small block, its sides along the axes: its top and its four sides (it stands on the body). */
		inline void Block(Shape& S, const V3& Middle, const V3& Half, const Paint& Ink)
		{
			const V3 X{ Half.X, 0.0, 0.0 }, Y{ 0.0, Half.Y, 0.0 }, Z{ 0.0, 0.0, Half.Z };
			Quad(S, Middle + Z - X - Y, Middle + Z + X - Y, Middle + Z + X + Y, Middle + Z - X + Y, Z, Ink);
			Quad(S, Middle + X - Y - Z, Middle + X + Y - Z, Middle + X + Y + Z, Middle + X - Y + Z, X, Ink);
			Quad(S, Middle - X - Y - Z, Middle - X + Y - Z, Middle - X + Y + Z, Middle - X - Y + Z, X * -1.0, Ink);
			Quad(S, Middle + Y - X - Z, Middle + Y + X - Z, Middle + Y + X + Z, Middle + Y - X + Z, Y, Ink);
			Quad(S, Middle - Y - X - Z, Middle - Y + X - Z, Middle - Y + X + Z, Middle - Y - X + Z, Y * -1.0, Ink);
		}

		/** A point of a turned body's outline: how far along the bomb, and its radius there; bCrease, a corner (the lengths
		 * on its two sides are not smoothed into one another). */
		struct Step
		{
			double X = 0.0, R = 0.0;
			bool bCrease = false;
		};

		inline V3 Round(double X, double R, double Angle) { return { X, R * std::cos(Angle), R * std::sin(Angle) }; }

		/** The outline's radius at X (the outline's points rising in X; held at its ends). */
		inline double RadiusAt(const std::vector<Step>& Line, double X)
		{
			if (Line.empty()) return 0.0;
			if (X <= Line.front().X) return Line.front().R;
			for (size_t K = 0; K + 1 < Line.size(); ++K)
			{
				const Step& A = Line[K];
				const Step& B = Line[K + 1];
				if (X <= B.X && B.X - A.X > 1.0e-9) return A.R + (B.R - A.R) * (X - A.X) / (B.X - A.X);
			}
			return Line.back().R;
		}

		/** A point put into the outline at X, where a length of it crosses X (none where a point already stands there). */
		inline void Cut(std::vector<Step>& Line, double X)
		{
			for (size_t K = 0; K + 1 < Line.size(); ++K)
			{
				if (X > Line[K].X + 1.0e-6 && X < Line[K + 1].X - 1.0e-6)
				{
					Line.insert(Line.begin() + static_cast<std::ptrdiff_t>(K) + 1, Step{ X, RadiusAt(Line, X), false });
					return;
				}
			}
		}

		/**
		 * A tangent ogive: from its wide end (radius Wide at XWide, where it runs on from a parallel body) to its narrow one
		 * (radius Narrow at XNarrow), Steps lengths, closer together toward the narrow end where it curves the most. The
		 * points from the wide end to the narrow.
		 */
		inline std::vector<Step> Ogive(double XWide, double XNarrow, double Wide, double Narrow, int Steps)
		{
			const double Long = std::abs(XNarrow - XWide);
			const auto At = [Wide](double Full, double D)
			{
				const double Rho = (Wide * Wide + Full * Full) / (2.0 * Wide);
				return std::sqrt(std::max(0.0, Rho * Rho - D * D)) + Wide - Rho;
			};
			// (the whole ogive's length, of which this is the part that reaches Narrow: found by halving)
			double Low = Long, High = Long * 60.0;
			for (int K = 0; K < 70; ++K)
			{
				const double Mid = 0.5 * (Low + High);
				(At(Mid, Long) < Narrow ? Low : High) = Mid;
			}
			const double Full = 0.5 * (Low + High);
			std::vector<Step> Out;
			for (int K = 0; K <= Steps; ++K)
			{
				const double Share = std::sin(0.5 * Pi * K / Steps);
				Out.push_back({ XWide + (XNarrow - XWide) * Share, K == 0 ? Wide : K == Steps ? Narrow : At(Full, Long * Share), false });
			}
			return Out;
		}

		/**
		 * The outline turned about the long axis, Sides round it: each length of the outline in its own paint (Inks, one a
		 * length), its facings smoothed along the outline except at a crease. With StripeEvery over 0, every
		 * StripeEvery-th side of the lengths behind StripeBehind is in Stripe: a stripe along the tail cone.
		 */
		inline void Turn(Shape& S, const std::vector<Step>& Line, const std::vector<Paint>& Inks, int Sides, int StripeEvery = 0, double StripeBehind = 0.0, const Paint& Stripe = Paint())
		{
			const size_t Count = Line.size();
			if (Count < 2 || Sides < 3) return;
			// (a length's own facing, in the plane of along and out)
			const auto Lean = [&Line](size_t K)
			{
				const double Dx = Line[K + 1].X - Line[K].X, Dr = Line[K + 1].R - Line[K].R;
				const double Long = std::max(1.0e-12, std::hypot(Dx, Dr));
				return std::pair<double, double>(-Dr / Long, Dx / Long);
			};
			const auto Whole = [&Line](size_t K) { return std::hypot(Line[K + 1].X - Line[K].X, Line[K + 1].R - Line[K].R) > 1.0e-9; };
			for (size_t K = 0; K + 1 < Count; ++K)
			{
				if (!Whole(K)) continue;
				const std::pair<double, double> Own = Lean(K);
				const auto Smoothed = [&](size_t Point, bool bTailEnd)
				{
					const bool bOther = bTailEnd ? K > 0 : K + 2 < Count;
					const size_t Beside = bTailEnd ? K - 1 : K + 1;
					if (!bOther || Line[Point].bCrease || !Whole(Beside)) return Own;
					const std::pair<double, double> Other = Lean(Beside);
					const double Along = Own.first + Other.first, Out = Own.second + Other.second;
					const double Long = std::max(1.0e-12, std::hypot(Along, Out));
					return std::pair<double, double>(Along / Long, Out / Long);
				};
				const std::pair<double, double> Tail = Smoothed(K, true), Nose = Smoothed(K + 1, false);
				const bool bStriped = StripeEvery > 0 && 0.5 * (Line[K].X + Line[K + 1].X) < StripeBehind;
				for (int Side = 0; Side < Sides; ++Side)
				{
					const double A0 = 2.0 * Pi * (Side - 0.5) / Sides, A1 = 2.0 * Pi * (Side + 0.5) / Sides;
					const Paint& Ink = bStriped && Side % StripeEvery == 0 ? Stripe : Inks[std::min(K, Inks.size() - 1)];
					const auto Facing = [](const std::pair<double, double>& F, double Angle) { return V3{ F.first, F.second * std::cos(Angle), F.second * std::sin(Angle) }; };
					const int T0 = Add(S, Round(Line[K].X, Line[K].R, A0), Facing(Tail, A0), Ink);
					const int T1 = Add(S, Round(Line[K].X, Line[K].R, A1), Facing(Tail, A1), Ink);
					const int N1 = Add(S, Round(Line[K + 1].X, Line[K + 1].R, A1), Facing(Nose, A1), Ink);
					const int N0 = Add(S, Round(Line[K + 1].X, Line[K + 1].R, A0), Facing(Nose, A0), Ink);
					Tri(S, T0, T1, N1);
					Tri(S, T0, N1, N0);
				}
			}
		}

		/** A flat round end at X, facing along the bomb (Way +1 its nose, -1 its tail). */
		inline void Cap(Shape& S, double X, double R, double Way, int Sides, const Paint& Ink)
		{
			if (R < 0.004) return;
			const V3 Out{ Way, 0.0, 0.0 };
			const int Middle = Add(S, { X, 0.0, 0.0 }, Out, Ink);
			int Before = Add(S, Round(X, R, 2.0 * Pi * -0.5 / Sides), Out, Ink);
			for (int Side = 0; Side < Sides; ++Side)
			{
				const int Next = Add(S, Round(X, R, 2.0 * Pi * (Side + 0.5) / Sides), Out, Ink);
				Tri(S, Middle, Before, Next);
				Before = Next;
			}
		}

		/** An open tube round the long axis from X0 to X1, Thick through: its outside and its inside. */
		inline void Tube(Shape& S, double X0, double X1, double R, double Thick, int Sides, const Paint& Outside, const Paint& Inside)
		{
			for (int Side = 0; Side < Sides; ++Side)
			{
				const double A0 = 2.0 * Pi * (Side - 0.5) / Sides, A1 = 2.0 * Pi * (Side + 0.5) / Sides;
				for (int Face = 0; Face < 2; ++Face)
				{
					const double At = Face == 0 ? R : R - Thick, Way = Face == 0 ? 1.0 : -1.0;
					const Paint& Ink = Face == 0 ? Outside : Inside;
					const int T0 = Add(S, Round(X0, At, A0), Round(0.0, Way, A0), Ink), T1 = Add(S, Round(X0, At, A1), Round(0.0, Way, A1), Ink);
					const int N1 = Add(S, Round(X1, At, A1), Round(0.0, Way, A1), Ink), N0 = Add(S, Round(X1, At, A0), Round(0.0, Way, A0), Ink);
					Tri(S, T0, T1, N1);
					Tri(S, T0, N1, N0);
				}
			}
		}
	}

	/** What stands round a bomb's fins. */
	enum class Tail
	{
		Bare,   // the fins alone (a torpedo's)
		Box,    // a square box of sheet steel, the fins to its corners (American)
		Struts, // struts from fin tip to fin tip (German, Japanese, Soviet)
		Drum,   // a drum of the body's width (British)
		Ring,   // a narrow ring round the fin tips
	};

	/** A band painted round a bomb: From metres behind the tip of its nose (its fuze not counted), Wide along it. */
	struct Band
	{
		double From = 0.0, Wide = 0.0;
		Paint Ink;
	};

	/** One kind of bomb or torpedo, as its maker's drawing gives it. Lengths in metres. */
	struct Plan
	{
		std::string Name, Says;
		bool bTorpedo = false;
		/** Overall, tail's end to nose's (or fuze's) tip; and its body's diameter. */
		double Long = 0.0, Body = 0.0;
		/** Its nose fuze: how far it stands out, how thick; whether it carries an arming vane. */
		double Fuze = 0.0, FuzeWide = 0.0;
		bool bVane = false;
		/** Its nose: the ogive's length and the radius it ends at; its parallel body; the taper of the body to its base
		 * (length, and the radius at the base; 0 long: a flat base); the tail cone's radius at the tail's end. */
		double Nose = 0.0, NoseTip = 0.0, Parallel = 0.0, Aft = 0.0, AftTo = 0.0, ConeTo = 0.0;
		/** Its fins, four of them: their tips' radius; how far ahead of the tail's end their trailing edge stands
		 * (FinEnd), their leading edge leaves the body (FinRoot) and their tips begin (FinEnd + FinTip); and how they
		 * stand round the bomb, degrees (45 an X, 0 a +). */
		Tail Kind = Tail::Bare;
		double FinReach = 0.0, FinEnd = 0.0, FinRoot = 0.0, FinTip = 0.0, FinTurn = 45.0;
		/** A box's, drum's or ring's length; for struts, how far ahead of the tail's end they stand. */
		double Shroud = 0.0;
		/** Its lugs up top (0, 1 or 2): about the point LugAt behind the nose's tip, LugGap apart. */
		int Lugs = 0;
		double LugAt = 0.0, LugGap = 0.0;
		Paint Coat, TailCoat, FuzeInk, StrutInk;
		std::vector<Band> Bands;
		/** Stripes along its tail cone, one between each pair of fins. */
		bool bStripes = false;
		Paint Stripe;
		/** A torpedo's two screws at its tail. */
		bool bScrews = false;
		Paint ScrewInk;
		/** Wooden plates carrying each fin out to this radius (0: none). */
		double Wood = 0.0;
		Paint WoodInk;
	};

	/** A plan's shape: bFine the one seen close (twelve sides, its bands, lugs, vane and struts), else the far one (six
	 * sides, its plain coat and fins). */
	inline Shape Build(const Plan& P, bool bFine)
	{
		using namespace Making;
		Shape S;
		const int Sides = bFine ? 12 : 6;
		const double R = P.Body * 0.5;
		const double Tip = P.Long * 0.5, End = -P.Long * 0.5;
		const double FuzeBase = Tip - P.Fuze;
		const double NoseBase = FuzeBase - P.Nose;
		const double AftTop = NoseBase - P.Parallel;
		const double Base = AftTop - P.Aft;
		// Its outline, from its tail's end to its nose.
		std::vector<Step> Line;
		Line.push_back({ End, P.ConeTo, true });
		Line.push_back({ Base, P.AftTo, true });
		if (P.Aft > 1.0e-6)
		{
			const std::vector<Step> Curve = Ogive(AftTop, Base, R, P.AftTo, bFine ? 3 : 1);
			for (size_t K = Curve.size() - 1; K-- > 0;) Line.push_back(Curve[K]);
		}
		else
		{
			Line.push_back({ Base, R, true }); // (a flat base: the cone stands on it)
		}
		const std::vector<Step> Head = Ogive(NoseBase, FuzeBase, R, P.NoseTip, bFine ? 4 : 2);
		for (const Step& Each : Head) if (Each.X > Line.back().X + 1.0e-6) Line.push_back(Each);
		if (P.Fuze > 1.0e-6)
		{
			const double Half = P.FuzeWide * 0.5;
			Line.back().bCrease = true;
			Line.push_back({ FuzeBase, Half, true });
			Line.push_back({ Tip - P.Fuze * 0.25, Half, true });
			Line.push_back({ Tip, Half * 0.55, true });
		}
		// Its bands: the outline cut at each one's two edges (the near shape only: far off a band is under a pixel).
		if (bFine)
		{
			for (const Band& Each : P.Bands)
			{
				Cut(Line, FuzeBase - Each.From);
				Cut(Line, FuzeBase - Each.From - Each.Wide);
			}
		}
		std::vector<Paint> Inks;
		for (size_t K = 0; K + 1 < Line.size(); ++K)
		{
			const double Mid = 0.5 * (Line[K].X + Line[K + 1].X);
			Paint Ink = Mid < Base ? P.TailCoat : Mid > FuzeBase ? P.FuzeInk : P.Coat;
			if (bFine && Mid <= FuzeBase)
			{
				for (const Band& Each : P.Bands) if (Mid < FuzeBase - Each.From && Mid > FuzeBase - Each.From - Each.Wide) Ink = Each.Ink;
			}
			Inks.push_back(Ink);
		}
		Turn(S, Line, Inks, Sides, bFine && P.bStripes ? Sides / 4 : 0, Base, P.Stripe);
		Cap(S, End, P.ConeTo, -1.0, Sides, P.TailCoat);
		Cap(S, Tip, Line.back().R, 1.0, Sides, P.Fuze > 1.0e-6 ? P.FuzeInk : P.Coat);
		// Its fins: each a plate from the body out to its tip, its leading edge swept back.
		const double Trail = End + P.FinEnd, Lead = End + P.FinRoot, TipLead = Trail + P.FinTip;
		const bool bInside = P.Kind == Tail::Box || P.Kind == Tail::Drum;
		const Paint FinInk = bInside ? Dim(P.TailCoat, 0.82) : P.TailCoat;
		for (int Fin = 0; Fin < 4; ++Fin)
		{
			const double Angle = (P.FinTurn + 90.0 * Fin) * Pi / 180.0;
			const V3 A = Round(Lead, std::max(0.0, RadiusAt(Line, Lead) - 0.004), Angle);
			const V3 B = Round(Trail, std::max(0.0, RadiusAt(Line, Trail) - 0.004), Angle);
			const V3 C = Round(Trail, P.FinReach, Angle);
			const V3 D = Round(TipLead, P.FinReach, Angle);
			Plate(S, A, B, C, D, 0.005, FinInk, FinInk);
			if (P.Wood > P.FinReach)
			{
				Plate(S, D, C, Round(Trail, P.Wood, Angle), Round(TipLead + 0.08, P.Wood, Angle), 0.012, P.WoodInk, P.WoodInk);
			}
		}
		// What stands round them.
		if (P.Kind == Tail::Box)
		{
			// (a square box, the fins to its corners: each side a plate, darker inside where the sky does not reach)
			const double Half = P.FinReach / std::sqrt(2.0);
			for (int Side = 0; Side < 4; ++Side)
			{
				const double Angle = 0.5 * Pi * Side;
				const V3 Out = Round(0.0, 1.0, Angle), Across = Round(0.0, 1.0, Angle + 0.5 * Pi);
				const V3 A = V3{ End, 0.0, 0.0 } + Out * Half - Across * Half, B = V3{ End, 0.0, 0.0 } + Out * Half + Across * Half;
				const V3 Ahead{ P.Shroud, 0.0, 0.0 };
				Plate(S, B, A, A + Ahead, B + Ahead, 0.005, P.TailCoat, Dim(P.TailCoat, 0.6));
			}
		}
		else if (P.Kind == Tail::Struts && bFine)
		{
			for (int Fin = 0; Fin < 4; ++Fin)
			{
				const double A0 = (P.FinTurn + 90.0 * Fin) * Pi / 180.0, A1 = A0 + 0.5 * Pi;
				Strut(S, Round(End + P.Shroud, P.FinReach * 0.96, A0), Round(End + P.Shroud, P.FinReach * 0.96, A1), 0.009, P.StrutInk);
			}
		}
		else if (P.Kind == Tail::Drum || P.Kind == Tail::Ring)
		{
			Tube(S, End, End + P.Shroud, P.FinReach, 0.006, Sides, P.TailCoat, Dim(P.TailCoat, 0.6));
		}
		if (bFine)
		{
			// Its lugs, its fuze's arming vane, a torpedo's screws: seen only close.
			for (int Lug = 0; Lug < P.Lugs; ++Lug)
			{
				const double X = FuzeBase - P.LugAt + (P.Lugs > 1 ? (Lug == 0 ? 0.5 : -0.5) * P.LugGap : 0.0);
				Block(S, { X, 0.0, RadiusAt(Line, X) + 0.012 }, { 0.028, 0.007, 0.016 }, Dim(P.Coat, 0.75));
			}
			if (P.bVane && P.Fuze > 1.0e-6)
			{
				const double X = Tip - P.Fuze * 0.12;
				Plate(S, { X, -0.05, -0.011 }, { X, 0.05, -0.011 }, { X, 0.05, 0.011 }, { X, -0.05, 0.011 }, 0.004, Dim(P.FuzeInk, 0.55), Dim(P.FuzeInk, 0.55));
			}
		}
		if (P.bScrews)
		{
			// (two screws of four blades each, one behind the other and turned an eighth of a turn from it)
			for (int Screw = 0; Screw < 2; ++Screw)
			{
				const double X = End + 0.04 + 0.07 * Screw, Reach = P.FinReach * 0.72;
				for (int Blade = 0; Blade < 2; ++Blade)
				{
					const double Angle = 0.25 * Pi * Screw + 0.5 * Pi * Blade;
					const V3 Out = Round(0.0, Reach, Angle), Across = Round(0.0, 0.035, Angle + 0.5 * Pi);
					const V3 At{ X, 0.0, 0.0 };
					Plate(S, At - Out - Across, At + Out - Across, At + Out + Across, At - Out + Across, 0.006, P.ScrewInk, P.ScrewInk);
				}
			}
		}
		return S;
	}

	/** One kind as the battle draws it: its plan and its two shapes. */
	struct Kind
	{
		Plan Is;
		Shape Near, Far;
	};

	namespace Making
	{
		// The paints (sRGB, one look for the whole war).
		inline constexpr Paint OliveDrab{ 74, 76, 54 }, Yellow{ 208, 164, 44 }, Steel{ 140, 142, 136 }, Brass{ 166, 134, 72 };
		inline constexpr Paint FieldGrey{ 88, 96, 80 }, DarkGreen{ 44, 62, 42 }, Red{ 160, 44, 34 }, LightGreen{ 124, 166, 108 };
		inline constexpr Paint NavyGrey{ 132, 136, 136 }, LeafGreen{ 62, 106, 68 }, DarkGrey{ 84, 88, 90 }, BlueGrey{ 122, 138, 150 };
		inline constexpr Paint OliveGrey{ 92, 96, 82 }, TorpedoSteel{ 138, 143, 146 }, Warhead{ 58, 62, 54 }, Black{ 38, 40, 42 }, Wood{ 182, 154, 104 };

		/** An American general purpose bomb, sized from the 500 lb one. */
		inline Plan American(const char* Name, const char* Says, double Long, double Body, double BoxAcross)
		{
			const double By = Body / 0.36;
			Plan P;
			P.Name = Name;
			P.Says = Says;
			P.Long = Long;
			P.Body = Body;
			P.Fuze = 0.07;
			P.FuzeWide = 0.046;
			P.bVane = true;
			P.Nose = 0.31 * By;
			P.NoseTip = 0.036;
			P.Aft = 0.22 * By;
			P.AftTo = 0.105 * By;
			P.Parallel = Long - P.Fuze - P.Nose - P.Aft - 0.49 * (Long / 1.5);
			P.ConeTo = 0.03;
			P.Kind = Tail::Box;
			P.FinReach = BoxAcross * 0.5 * std::sqrt(2.0);
			P.FinRoot = 0.52 * (Long / 1.5);
			P.FinTip = 0.27 * (Long / 1.5);
			P.Shroud = P.FinTip;
			P.Lugs = 2;
			P.LugGap = 0.356;
			P.LugAt = P.Nose + P.Parallel * 0.5;
			P.Coat = P.TailCoat = P.StrutInk = OliveDrab;
			P.FuzeInk = Steel;
			// (a 1 in yellow band at the nose and at the rear of the body, a 1/4 in one at the centre of gravity)
			P.Bands = { { 0.05, 0.025, Yellow }, { P.Nose + P.Parallel + 0.03, 0.025, Yellow }, { P.LugAt, 0.008, Yellow } };
			return P;
		}

		/** A German SC bomb: no nose fuze (its fuze is in its side), four fins braced by struts, a yellow stripe along
		 * the tail cone between each pair. */
		inline Plan German(const char* Name, const char* Says, double Long, double Body, double BodyLong)
		{
			const double By = Body / 0.368;
			Plan P;
			P.Name = Name;
			P.Says = Says;
			P.Long = Long;
			P.Body = Body;
			P.Nose = 0.40 * By;
			P.NoseTip = 0.02;
			P.Aft = 0.293 * By;
			P.AftTo = 0.13 * By;
			P.Parallel = BodyLong - P.Nose - P.Aft;
			P.ConeTo = 0.02;
			P.Kind = Tail::Struts;
			P.FinReach = Body * 0.545;
			P.FinRoot = (Long - BodyLong) * 0.94;
			P.FinTip = (Long - BodyLong) * 0.5;
			P.Shroud = (Long - BodyLong) * 0.26;
			P.Lugs = 1;
			P.LugAt = BodyLong * 0.5;
			P.Coat = P.TailCoat = FieldGrey;
			P.StrutInk = Dim(FieldGrey, 0.8);
			P.bStripes = true;
			P.Stripe = Yellow;
			return P;
		}

		/** A British medium capacity bomb: a nose pistol, a flat base, and a tail cone ending in a drum of its own width. */
		inline Plan British(const char* Name, const char* Says, double Long, double Body, double BodyLong)
		{
			const double By = Body / 0.328;
			Plan P;
			P.Name = Name;
			P.Says = Says;
			P.Long = Long;
			P.Body = Body;
			P.Fuze = 0.045;
			P.FuzeWide = 0.052;
			P.Nose = 0.36 * By;
			P.NoseTip = 0.04;
			P.Parallel = BodyLong - P.Fuze - P.Nose;
			P.AftTo = Body * 0.47;
			P.ConeTo = 0.03;
			P.Kind = Tail::Drum;
			P.FinReach = Body * 0.5;
			P.Shroud = (Long - BodyLong) * 0.3;
			P.FinRoot = (Long - BodyLong) * 0.56;
			P.FinTip = P.Shroud;
			P.Lugs = 1;
			P.LugAt = BodyLong * 0.5;
			P.Coat = P.TailCoat = DarkGreen;
			P.FuzeInk = Steel;
			// (a 1/2 in red band round the nose, a 1 in light green one at the base of the ogive)
			P.Bands = { { 0.04, 0.013, Red }, { P.Nose - 0.03, 0.025, LightGreen } };
			return P;
		}

		/** A Japanese navy bomb: grey, a green nose and green box struts between its fins. */
		inline Plan Japanese(const char* Name, const char* Says, double Long, double Body, double TailLong, double Fuze, double NoseLong)
		{
			Plan P;
			P.Name = Name;
			P.Says = Says;
			P.Long = Long;
			P.Body = Body;
			P.Fuze = Fuze;
			P.FuzeWide = 0.05;
			P.bVane = Fuze > 0.0;
			P.Nose = NoseLong;
			P.NoseTip = 0.034;
			P.Aft = Body * 0.6;
			P.AftTo = Body * 0.34;
			P.Parallel = Long - TailLong - Fuze - P.Nose - P.Aft;
			P.ConeTo = 0.025;
			P.Kind = Tail::Struts;
			P.FinReach = Body * 0.65;
			P.FinRoot = TailLong * 0.82;
			P.FinTip = TailLong * 0.37;
			P.Shroud = TailLong * 0.14;
			P.Lugs = 1;
			P.LugAt = P.Nose + P.Parallel * 0.5;
			P.Coat = P.TailCoat = NavyGrey;
			P.FuzeInk = Brass;
			P.StrutInk = LeafGreen;
			P.Bands = { { 0.0, NoseLong * 0.3, LeafGreen } };
			return P;
		}

		/** A plain bomb of about 250 kg with a ring round its fins: the Italian one, and any other country's. */
		inline Plan Ringed(const char* Name, const char* Says, const Paint& Coat, bool bRedNose)
		{
			Plan P;
			P.Name = Name;
			P.Says = Says;
			P.Long = 1.75;
			P.Body = 0.38;
			P.Fuze = 0.05;
			P.FuzeWide = 0.05;
			P.Nose = 0.40;
			P.NoseTip = 0.035;
			P.Parallel = 0.45;
			P.Aft = 0.25;
			P.AftTo = 0.12;
			P.ConeTo = 0.025;
			P.Kind = Tail::Ring;
			P.FinReach = 0.20;
			P.FinRoot = 0.56;
			P.FinTip = 0.24;
			P.Shroud = 0.07;
			P.Lugs = 1;
			P.LugAt = 0.62;
			P.Coat = P.TailCoat = P.StrutInk = Coat;
			P.FuzeInk = Steel;
			if (bRedNose) P.Bands = { { 0.03, 0.05, Red } };
			return P;
		}

		/** A torpedo: a blunt head, a long parallel body, a long taper to its two screws, four fins. */
		inline Plan Torpedo(const char* Name, const char* Says, double Long, double Body, double HeadLong, const Paint& Head, double WoodTo)
		{
			Plan P;
			P.Name = Name;
			P.Says = Says;
			P.bTorpedo = true;
			P.Long = Long;
			P.Body = Body;
			P.Nose = Body * 0.72;
			P.NoseTip = 0.02;
			P.Aft = Long * 0.3;
			P.AftTo = 0.06;
			P.Parallel = Long - P.Nose - P.Aft - 0.16;
			P.ConeTo = 0.03;
			P.Kind = Tail::Bare;
			P.FinTurn = 0.0;
			P.FinReach = Body * 0.5;
			P.FinEnd = 0.16;
			P.FinRoot = 0.16 + Long * 0.16;
			P.FinTip = 0.22;
			P.Coat = P.TailCoat = TorpedoSteel;
			P.Bands = { { 0.0, HeadLong, Head } };
			P.bScrews = true;
			P.ScrewInk = Brass;
			P.Wood = WoodTo;
			P.WoodInk = Wood;
			return P;
		}
	}

	/** Every kind, each built once. A falling bomb names its kind by its place here (AirShow's Thing::Sort). */
	inline const std::vector<Kind>& Kinds()
	{
		static const std::vector<Kind> All = []
		{
			using namespace Making;
			std::vector<Plan> Plans;
			Plans.push_back(American("us-500", "US AN-M64 500 lb general purpose, box fin, olive drab with yellow bands", 1.50, 0.36, 0.48));
			Plans.push_back(American("us-1000", "US AN-M65 1,000 lb general purpose, box fin, olive drab with yellow bands", 1.72, 0.478, 0.645));
			Plans.push_back(German("de-250", "German SC 250, braced fins, field grey with yellow tail stripes", 1.64, 0.368, 1.173));
			Plans.push_back(German("de-500", "German SC 500, braced fins, field grey with yellow tail stripes", 2.02, 0.47, 1.47));
			Plans.push_back(British("gb-500", "British 500 lb medium capacity, drum tail, dark green with red and green bands", 1.79, 0.328, 1.04));
			Plans.push_back(British("gb-1000", "British 1,000 lb medium capacity, drum tail, dark green with red and green bands", 1.84, 0.451, 1.13));
			Plans.push_back(Japanese("jp-250", "Japanese navy Type 99 No. 25 (250 kg), box struts, grey with a green nose", 1.70, 0.30, 0.71, 0.06, 0.33));
			Plans.push_back(Japanese("jp-800", "Japanese navy Type 99 No. 80 (800 kg, from a 41 cm shell), grey with a green nose", 2.43, 0.409, 1.10, 0.0, 0.62));
			{
				// (the Soviet FAB-100: a short stout bomb, its four fins braced by struts; dark grey)
				Plan P = Japanese("su-100", "Soviet FAB-100, braced fins, dark grey", 0.96, 0.267, 0.35, 0.05, 0.24);
				P.FinReach = 0.1725;
				P.Coat = P.TailCoat = DarkGrey;
				P.StrutInk = Dim(DarkGrey, 0.8);
				P.FuzeInk = Steel;
				P.Bands.clear();
				Plans.push_back(P);
			}
			Plans.push_back(Ringed("it-250", "Italian 250 kg, ringed fins, blue grey with a red nose band", BlueGrey, true));
			Plans.push_back(Ringed("any-250", "A plain 250 kg bomb, ringed fins, olive grey", OliveGrey, false));
			Plans.push_back(Torpedo("us-mk13", "US Mark 13 aerial torpedo, short and fat", 4.09, 0.569, 0.95, Warhead, 0.0));
			Plans.push_back(Torpedo("jp-91", "Japanese Type 91 aerial torpedo, with its wooden tail plates", 5.27, 0.45, 1.1, Black, 0.42));
			Plans.push_back(Torpedo("torp-18", "An 18 in aerial torpedo", 5.2, 0.45, 1.05, Making::DarkGrey, 0.0));
			std::vector<Kind> Made;
			for (const Plan& P : Plans) Made.push_back({ P, Build(P, true), Build(P, false) });
			return Made;
		}();
		return All;
	}

	/** A kind's place in Kinds by its name; -1 for a name that is none. */
	inline int KindNamed(const std::string& Name)
	{
		const std::vector<Kind>& All = Kinds();
		for (size_t K = 0; K < All.size(); ++K) if (All[K].Is.Name == Name) return static_cast<int>(K);
		return -1;
	}

	/** What an aircraft lets go: the kind (its place in Kinds), and whether it leaves tail first. */
	struct Load
	{
		int Sort = -1;
		bool bTailFirst = false;
	};

	/**
	 * What an aircraft lets go, by her model (a recording's "B17", "He111", "Kate") and, for one not listed, her nation
	 * (USA, UK, GER, ITA, JAP, SOV, as a recording names them); any other country a plain 250 kg bomb or an 18 in
	 * torpedo. The He 111 and the SM.79 stowed their bombs nose up in cells: bTailFirst.
	 */
	inline Load LoadFor(const std::string& Model, const std::string& Nation, bool bTorpedo)
	{
		std::string M, N;
		for (const char Ch : Model) if (std::isalnum(static_cast<unsigned char>(Ch))) M.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(Ch))));
		for (const char Ch : Nation) N.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(Ch))));
		const bool bUs = N == "USA" || N == "US", bGb = N == "UK" || N == "GBR" || N == "GB" || N == "ENG";
		const bool bDe = N == "GER" || N == "DE", bIt = N == "ITA" || N == "IT";
		const bool bJp = N == "JAP" || N == "JPN" || N == "JP", bSu = N == "SOV" || N == "USSR" || N == "SU";
		Load L;
		if (bTorpedo)
		{
			L.Sort = KindNamed(bUs ? "us-mk13" : bJp ? "jp-91" : "torp-18");
			return L;
		}
		static const std::pair<const char*, const char*> ByModel[] = {
			{ "b17", "us-500" }, { "b17fine", "us-500" }, { "b24", "us-500" }, { "b25", "us-500" }, { "b26", "us-500" }, { "b29", "us-500" },
			{ "avenger", "us-500" }, { "tbf", "us-500" }, { "devastator", "us-500" }, { "dauntless", "us-1000" }, { "dauntlessfine", "us-1000" }, { "sbd", "us-1000" },
			{ "helldiver", "us-1000" },
			{ "lancaster", "gb-1000" }, { "lancasterfine", "gb-1000" }, { "halifax", "gb-1000" }, { "stirling", "gb-1000" }, { "wellington", "gb-500" }, { "blenheim", "gb-500" },
			{ "he111", "de-250" }, { "he111fine", "de-250" }, { "ju88", "de-250" }, { "do17", "de-250" }, { "stuka", "de-500" },
			{ "stukafine", "de-500" }, { "ju87", "de-500" },
			{ "betty", "jp-250" }, { "g4m", "jp-250" }, { "nell", "jp-250" }, { "g3m", "jp-250" }, { "val", "jp-250" }, { "valfine", "jp-250" }, { "d3a", "jp-250" },
			{ "kate", "jp-800" }, { "katefine", "jp-800" }, { "b5n", "jp-800" },
			{ "sturmovik", "su-100" }, { "sturmovikfine", "su-100" }, { "il2", "su-100" }, { "pe2", "su-100" },
			{ "sm79", "it-250" },
		};
		for (const auto& Each : ByModel)
		{
			if (M == Each.first)
			{
				L.Sort = KindNamed(Each.second);
				break;
			}
		}
		if (L.Sort < 0) L.Sort = KindNamed(bUs ? "us-500" : bGb ? "gb-500" : bDe ? "de-250" : bIt ? "it-250" : bJp ? "jp-250" : bSu ? "su-100" : "any-250");
		L.bTailFirst = M == "he111" || M == "he111fine" || M == "sm79";
		return L;
	}

	/**
	 * How a falling bomb's nose stands off the line of its fall, radians: Up (its nose above the line) and Side, Age
	 * seconds after it left, by its own Seed (any number: two bombs of a stick rock out of step). As the air takes its
	 * fins a bomb rocks four to eight degrees and steadies within about two seconds; a torpedo barely at all; one
	 * stowed nose up leaves tail first, its nose a right angle above its fall, and swings over in about a second.
	 * Nothing after six seconds.
	 */
	inline void Sway(double Age, double Seed, bool bTailFirst, bool bTorpedo, double& Up, double& Side)
	{
		Up = Side = 0.0;
		const double T = std::max(0.0, Age);
		if (T > 6.0) return;
		const double Rock = bTorpedo ? 0.02 : 0.07 + 0.07 * (0.5 + 0.5 * std::sin(Seed * 3.7 + 1.3));
		const double Beat = 2.0 * Making::Pi * (1.1 + 0.3 * std::sin(Seed * 5.1));
		const double Still = std::exp(-T / 0.9);
		Up = Rock * Still * std::cos(Beat * T + Seed);
		Side = 0.7 * Rock * Still * std::sin(Beat * T + 1.7 * Seed);
		if (bTailFirst && !bTorpedo) Up += 0.5 * Making::Pi * std::exp(-T / 0.45) * std::cos(2.0 * Making::Pi * 0.8 * T);
		Up = std::clamp(Up, -0.5 * Making::Pi, 0.5 * Making::Pi);
	}
}
