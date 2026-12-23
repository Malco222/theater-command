#include "Battle/AirLooks.h"

#include <algorithm>
#include <cmath>

namespace AirLooks
{
	namespace
	{
		constexpr double TwoPi = 6.28318530717958647692;

		Vec3 Sub(const Vec3& A, const Vec3& B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
		Vec3 Add(const Vec3& A, const Vec3& B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
		Vec3 Mul(const Vec3& A, double K) { return { A.X * K, A.Y * K, A.Z * K }; }
		double Dot(const Vec3& A, const Vec3& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		Vec3 Cross(const Vec3& A, const Vec3& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
		double Len(const Vec3& A) { return std::sqrt(Dot(A, A)); }
		Vec3 Unit(const Vec3& A, const Vec3& Else)
		{
			const double L = Len(A);
			return L > 1e-12 ? Mul(A, 1.0 / L) : Else;
		}

		/** Where the line From + Way * T crosses the triangle A B C (Moller and Trumbore), T in Hit; false where it does not. */
		bool Crosses(const Vec3& From, const Vec3& Way, const Vec3& A, const Vec3& B, const Vec3& C, double& Hit)
		{
			const Vec3 E1 = Sub(B, A), E2 = Sub(C, A);
			const Vec3 P = Cross(Way, E2);
			const double Det = Dot(E1, P);
			if (std::fabs(Det) < 1e-14) return false;
			const double Inv = 1.0 / Det;
			const Vec3 S = Sub(From, A);
			const double U = Dot(S, P) * Inv;
			if (U < -1e-9 || U > 1.0 + 1e-9) return false;
			const Vec3 Q = Cross(S, E1);
			const double V = Dot(Way, Q) * Inv;
			if (V < -1e-9 || U + V > 1.0 + 1e-9) return false;
			Hit = Dot(E2, Q) * Inv;
			return true;
		}

		/** A byte from a share of 255, rounded and held to a byte. */
		unsigned char Byte(double V) { return static_cast<unsigned char>(std::lround(std::clamp(V, 0.0, 255.0))); }

		/** sRGB to light and back (the painter's 2.2, as M_MapSurface's Power). */
		double Light(unsigned char C) { return std::pow(C / 255.0, 2.2); }
		unsigned char Paint(double L) { return Byte(255.0 * std::pow(std::clamp(L, 0.0, 1.0), 1.0 / 2.2)); }
	}

	// ---- flyPropSoft ----------------------------------------------------------------------------------------------

	double SoftAlpha(double Ahead, int Ring)
	{
		if (Ring <= 0 || Ring >= 3) return 0.0;
		const double Behind = 1.0 - Ahead;
		// (the arc just behind a blade, where it has just been, fading round to the next; the blade's own edge ahead of it
		// soft, as a film's 1/50 s blurs it; the tips' ring a little lighter)
		const double Arc = SoftHaze + SoftArc * std::exp(-6.0 * Behind) + 0.5 * SoftArc * std::exp(-30.0 * Ahead);
		return std::min(SoftMost, Arc) * (Ring == 2 ? 0.85 : 1.0);
	}

	AirScrew::DiscMade MakeSoftDisc(double Radius, int Blades)
	{
		// (AirScrew::MakeDisc's near disc, point for point and triangle for triangle, in the soft grey and its own alpha)
		AirScrew::DiscMade Out = AirScrew::MakeDisc(Radius, Blades, false);
		const int Round = AirScrew::NearRound;
		const int Many = std::max(1, Blades);
		for (size_t K = 0; K < Out.Points.size(); ++K)
		{
			const int Ring = static_cast<int>(std::min<size_t>(3, K / static_cast<size_t>(Round)));
			const double A = TwoPi * static_cast<double>(K % static_cast<size_t>(Round)) / Round;
			const double Turned = A * Many / TwoPi;
			const double Ahead = Turned - std::floor(Turned);
			Out.Red[K] = SoftRgb[0];
			Out.Green[K] = SoftRgb[1];
			Out.Blue[K] = SoftRgb[2];
			Out.Alpha[K] = Byte(255.0 * SoftAlpha(Ahead, Ring));
		}
		return Out;
	}

	std::vector<bool> BlurOnly(const std::vector<int>& Paints, const AirScrew::PaintsAre& Are, const std::vector<int>& Triangles)
	{
		const size_t Count = Triangles.size() / 3;
		std::vector<bool> Out(Count, false);
		auto IsBlur = [&](int Point) { return Point >= 0 && static_cast<size_t>(Point) < Paints.size() && Are.IsBlur(Paints[static_cast<size_t>(Point)]); };
		for (size_t T = 0; T < Count; ++T)
		{
			Out[T] = IsBlur(Triangles[T * 3]) && IsBlur(Triangles[T * 3 + 1]) && IsBlur(Triangles[T * 3 + 2]);
		}
		return Out;
	}

	// ---- noseArtSkin ----------------------------------------------------------------------------------------------

	Coloured PaintPanel(const AirNoseArt::Side& Side, const unsigned char* Rgba, int Width, int Height, double CellM)
	{
		Coloured Out;
		if (!Rgba || Width <= 0 || Height <= 0 || CellM <= 0.0) return Out;
		const int Points = static_cast<int>(Side.Points.size());
		auto PointOf = [&](int K) { return Vec3{ Side.Points[static_cast<size_t>(K)].At[0], Side.Points[static_cast<size_t>(K)].At[1], Side.Points[static_cast<size_t>(K)].At[2] }; };
		auto FacingOf = [&](int K) { return Vec3{ Side.Points[static_cast<size_t>(K)].Facing[0], Side.Points[static_cast<size_t>(K)].Facing[1], Side.Points[static_cast<size_t>(K)].Facing[2] }; };
		auto Fits = [&](size_t T) {
			const int IA = Side.Triangles[T], IB = Side.Triangles[T + 1], IC = Side.Triangles[T + 2];
			return IA >= 0 && IB >= 0 && IC >= 0 && IA < Points && IB < Points && IC < Points;
		};
		auto CutsOf = [&](size_t T, double Cell) {
			const Vec3 A = PointOf(Side.Triangles[T]), B = PointOf(Side.Triangles[T + 1]), C = PointOf(Side.Triangles[T + 2]);
			const double Longest = std::max({ Len(Sub(B, A)), Len(Sub(C, B)), Len(Sub(A, C)) });
			return std::clamp(static_cast<int>(std::ceil(Longest / Cell)), 1, 400);
		};
		// (a large panel cut coarser until its cells are at most PaintMostCells; at most 60 steps of 8 per cent)
		for (int Step = 0; Step < 60; ++Step)
		{
			long long Cells = 0;
			for (size_t T = 0; T + 2 < Side.Triangles.size(); T += 3)
				if (Fits(T)) Cells += static_cast<long long>(CutsOf(T, CellM)) * CutsOf(T, CellM);
			if (Cells <= PaintMostCells) break;
			CellM *= 1.08;
		}
		for (size_t T = 0; T + 2 < Side.Triangles.size(); T += 3)
		{
			if (!Fits(T)) continue;
			const int IA = Side.Triangles[T], IB = Side.Triangles[T + 1], IC = Side.Triangles[T + 2];
			const Vec3 A = PointOf(IA), B = PointOf(IB), C = PointOf(IC);
			const Vec3 FA = FacingOf(IA), FB = FacingOf(IB), FC = FacingOf(IC);
			const AirNoseArt::Point& PA = Side.Points[static_cast<size_t>(IA)];
			const AirNoseArt::Point& PB = Side.Points[static_cast<size_t>(IB)];
			const AirNoseArt::Point& PC = Side.Points[static_cast<size_t>(IC)];
			const int N = CutsOf(T, CellM);
			// (a point of the triangle by its shares along AB (I) and AC (J), N steps each)
			auto At = [&](int I, int J) {
				const double S = static_cast<double>(I) / N, R = static_cast<double>(J) / N;
				return Add(A, Add(Mul(Sub(B, A), S), Mul(Sub(C, A), R)));
			};
			auto Place = [&](double S, double R, double& U, double& V) {
				U = PA.U + (PB.U - PA.U) * S + (PC.U - PA.U) * R;
				V = PA.V + (PB.V - PA.V) * S + (PC.V - PA.V) * R;
			};
			auto Cell = [&](int I0, int J0, int I1, int J1, int I2, int J2) {
				// (the cell's place on the picture: its corners' bounds, the picture's pixels inside them averaged as light)
				double U[3], V[3];
				const int Is[3] = { I0, I1, I2 }, Js[3] = { J0, J1, J2 };
				for (int K = 0; K < 3; ++K) Place(static_cast<double>(Is[K]) / N, static_cast<double>(Js[K]) / N, U[K], V[K]);
				const int X0 = std::clamp(static_cast<int>(std::floor(std::min({ U[0], U[1], U[2] }) * Width)), 0, Width - 1);
				const int X1 = std::clamp(static_cast<int>(std::ceil(std::max({ U[0], U[1], U[2] }) * Width)) - 1, X0, Width - 1);
				const int Y0 = std::clamp(static_cast<int>(std::floor(std::min({ V[0], V[1], V[2] }) * Height)), 0, Height - 1);
				const int Y1 = std::clamp(static_cast<int>(std::ceil(std::max({ V[0], V[1], V[2] }) * Height)) - 1, Y0, Height - 1);
				double Sum[3] = { 0.0, 0.0, 0.0 };
				int Solid = 0, All = 0;
				for (int Y = Y0; Y <= Y1; ++Y)
				{
					for (int X = X0; X <= X1; ++X)
					{
						const unsigned char* Px = Rgba + (static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)) * 4;
						++All;
						if (Px[3] < 128) continue;
						++Solid;
						for (int K = 0; K < 3; ++K) Sum[K] += Light(Px[K]);
					}
				}
				if (All == 0 || Solid * 2 < All) return; // (mostly clear: her skin shows there)
				const int First = Out.Count();
				const double S = (Is[0] + Is[1] + Is[2]) / (3.0 * N), R = (Js[0] + Js[1] + Js[2]) / (3.0 * N);
				const Vec3 Facing = Unit(Add(FA, Add(Mul(Sub(FB, FA), S), Mul(Sub(FC, FA), R))), FA);
				for (int K = 0; K < 3; ++K)
				{
					const Vec3 P = At(Is[K], Js[K]);
					Out.Points.insert(Out.Points.end(), { P.X, P.Y, P.Z });
					Out.Normals.insert(Out.Normals.end(), { Facing.X, Facing.Y, Facing.Z });
					Out.Rgb.insert(Out.Rgb.end(), { Paint(Sum[0] / Solid), Paint(Sum[1] / Solid), Paint(Sum[2] / Solid) });
				}
				Out.Triangles.insert(Out.Triangles.end(), { First, First + 1, First + 2 });
			};
			for (int J = 0; J < N; ++J)
			{
				for (int I = 0; I + J < N; ++I)
				{
					// (each cell in its triangle's own order, so that it faces out as the panel does)
					Cell(I, J, I + 1, J, I, J + 1);
					if (I + J + 1 < N) Cell(I + 1, J, I + 1, J + 1, I, J + 1);
				}
			}
		}
		return Out;
	}

	// ---- flyHitSkin -----------------------------------------------------------------------------------------------

	namespace
	{
		/** The nearest place to P on the triangle A B C. */
		Vec3 NearestOn(const Vec3& P, const Vec3& A, const Vec3& B, const Vec3& C)
		{
			const Vec3 Ab = Sub(B, A), Ac = Sub(C, A), Ap = Sub(P, A);
			const double D1 = Dot(Ab, Ap), D2 = Dot(Ac, Ap);
			if (D1 <= 0.0 && D2 <= 0.0) return A;
			const Vec3 Bp = Sub(P, B);
			const double D3 = Dot(Ab, Bp), D4 = Dot(Ac, Bp);
			if (D3 >= 0.0 && D4 <= D3) return B;
			const double Vc = D1 * D4 - D3 * D2;
			if (Vc <= 0.0 && D1 >= 0.0 && D3 <= 0.0) return Add(A, Mul(Ab, D1 / std::max(1e-12, D1 - D3)));
			const Vec3 Cp = Sub(P, C);
			const double D5 = Dot(Ab, Cp), D6 = Dot(Ac, Cp);
			if (D6 >= 0.0 && D5 <= D6) return C;
			const double Vb = D5 * D2 - D1 * D6;
			if (Vb <= 0.0 && D2 >= 0.0 && D6 <= 0.0) return Add(A, Mul(Ac, D2 / std::max(1e-12, D2 - D6)));
			const double Va = D3 * D6 - D5 * D4;
			if (Va <= 0.0 && D4 - D3 >= 0.0 && D5 - D6 >= 0.0) return Add(B, Mul(Sub(C, B), (D4 - D3) / std::max(1e-12, (D4 - D3) + (D5 - D6))));
			const double Sum = Va + Vb + Vc;
			return Sum > 1e-18 ? Add(A, Add(Mul(Ab, Vb / Sum), Mul(Ac, Vc / Sum))) : A;
		}
	}

	Pane NearestPane(const Vec3& From, const Vec3& Toward, const std::vector<Vec3>& Panes)
	{
		Pane Found;
		double Best = 1e30;
		size_t Which = 0;
		for (size_t T = 0; T + 2 < Panes.size(); T += 3)
		{
			const Vec3 &A = Panes[T], &B = Panes[T + 1], &C = Panes[T + 2];
			// (none of it is nearer than its first corner less its longest side from there)
			const double Wide = std::sqrt(std::max(Dot(Sub(B, A), Sub(B, A)), Dot(Sub(C, A), Sub(C, A))));
			if (Found.bOn && Len(Sub(From, A)) - Wide >= Best) continue;
			const Vec3 On = NearestOn(From, A, B, C);
			const double Away = Len(Sub(From, On));
			if (Away < Best)
			{
				Best = Away;
				Which = T;
				Found.bOn = true;
				Found.At = On;
			}
		}
		if (!Found.bOn) return Found;
		Found.Away = Best;
		Found.Out = Unit(Cross(Sub(Panes[Which + 1], Panes[Which]), Sub(Panes[Which + 2], Panes[Which])), Unit(Toward, Vec3{ 0.0, 0.0, 1.0 }));
		if (Dot(Found.Out, Toward) < 0.0) Found.Out = Mul(Found.Out, -1.0);
		return Found;
	}

	/** Whether P stands over the surface (There its nearest place on it), not out past its edge: past an edge the way to it
	 * runs along the surface, over it the way runs out of it. Way: the way the mark faces; an edge's own thin face, looking
	 * along it, is not the surface. */
	static bool Stands(const Vec3& P, const Pane& There, const Vec3& Way, double Units)
	{
		if (!There.bOn || Dot(There.Out, Way) < 0.3) return false;
		const Vec3 Off = Sub(P, There.At);
		const double Aside = Len(Sub(Off, Mul(There.Out, Dot(Off, There.Out))));
		return Aside <= 0.004 * Units || Aside <= 0.5 * There.Away;
	}

	namespace
	{
		/** How far along the way To (a unit vector) from From the triangle A B C is crossed, or a negative number. */
		double CrossedAt(const Vec3& From, const Vec3& To, const Vec3& A, const Vec3& B, const Vec3& C)
		{
			const Vec3 Ab = Sub(B, A), Ac = Sub(C, A), H = Cross(To, Ac);
			const double Det = Dot(Ab, H);
			if (std::fabs(Det) < 1e-12) return -1.0;
			const Vec3 S = Sub(From, A);
			const double U = Dot(S, H) / Det;
			if (U < -1e-6 || U > 1.0 + 1e-6) return -1.0;
			const Vec3 Q = Cross(S, Ab);
			const double V = Dot(To, Q) / Det;
			if (V < -1e-6 || U + V > 1.0 + 1e-6) return -1.0;
			return Dot(Ac, Q) / Det;
		}

		/** The first of the faces crossed on the way To from From, between Least and Far, or (bLast) the last; -1: none. */
		double Crossed(const Vec3& From, const Vec3& To, double Least, double Far, bool bLast, const std::vector<Vec3>& Faces, size_t* Which = nullptr)
		{
			double Found = -1.0;
			for (size_t T = 0; T + 2 < Faces.size(); T += 3)
			{
				const double At = CrossedAt(From, To, Faces[T], Faces[T + 1], Faces[T + 2]);
				if (At < Least || At > Far || (Found >= 0.0 && (bLast ? At <= Found : At >= Found))) continue;
				Found = At;
				if (Which) *Which = T;
			}
			return Found;
		}
	}

	Brought BringOut(const Vec3& Laid, const Vec3& Out, const Vec3& Toward, double Reach, double Units, const std::vector<Vec3>& Panes, const std::vector<Vec3>& Skin)
	{
		Brought Found;
		const Vec3 Up = Unit(Out, Vec3{ 0.0, 0.0, 1.0 }), Way = Unit(Toward, Up);
		const double Far = InsideFar * Units, Least = 0.002 * Units;
		if (Panes.size() < 3) return Found;
		// (nothing in the way of its own face: outside, as nearly every strike is; else eight ways more about it, two of which
		// may find a gap in the file between a pane and its frame)
		const Vec3 From = Add(Laid, Mul(Up, 0.01 * Units));
		const Vec3 Side = Unit(Cross(Up, std::fabs(Up.Z) < 0.9 ? Vec3{ 0.0, 0.0, 1.0 } : Vec3{ 1.0, 0.0, 0.0 }), Vec3{ 1.0, 0.0, 0.0 }), Ahead = Cross(Up, Side);
		bool bPane = false;
		int Open = 0;
		for (int K = -1; K < 8; ++K)
		{
			const double A = TwoPi * K / 8.0;
			const Vec3 To = K < 0 ? Up : Unit(Add(Up, Add(Mul(Side, std::cos(A)), Mul(Ahead, std::sin(A)))), Up);
			const double Glass = Crossed(From, To, Least, Far, false, Panes);
			const double Wall = Crossed(From, To, Least, Far, false, Skin);
			if (Glass < 0.0 && Wall < 0.0 && (K < 0 || ++Open > 2)) return Found;
			bPane = bPane || Glass >= 0.0;
		}
		if (!bPane) return Found;
		size_t Face = 0;
		const double Glass = Crossed(Laid, Way, Least, Far, true, Panes);
		const double Wall = Crossed(Laid, Way, Least, Far, true, Skin, &Face);
		if (Glass < 0.0 && Wall < 0.0) return Found;
		Found.bInside = true;
		const Pane On = NearestPane(Add(Laid, Mul(Way, std::max(Glass, Wall))), Way, Panes);
		if (Glass >= Wall || On.Away < Reach)
		{
			Found.On = On;
			return Found;
		}
		Found.Which = Face;
		Found.Outside = NearestPane(Add(Laid, Mul(Way, Wall)), Way, { Skin[Face], Skin[Face + 1], Skin[Face + 2] });
		return Found;
	}

	Pane SeatOn(const Vec3& At, const Vec3& Out, const Vec3& Struck, double Ring, double Units, const std::vector<Vec3>& Skin)
	{
		const Vec3 Way = Unit(Out, Vec3{ 0.0, 0.0, 1.0 });
		const Pane Here = NearestPane(At, Way, Skin);
		if (!Here.bOn) return Here;
		// (how many of twelve places round the ring stand over her skin)
		auto Whole = [&](const Pane& On) {
			const Vec3 Side = Unit(Cross(On.Out, std::fabs(On.Out.Z) < 0.9 ? Vec3{ 0.0, 0.0, 1.0 } : Vec3{ 1.0, 0.0, 0.0 }), Vec3{ 1.0, 0.0, 0.0 }), Ahead = Cross(On.Out, Side);
			int Count = 0;
			for (int K = 0; K < 12; ++K)
			{
				const double A = TwoPi * K / 12.0;
				const Vec3 P = Add(On.At, Mul(Add(Mul(Side, std::cos(A)), Mul(Ahead, std::sin(A))), Ring));
				Count += Stands(P, NearestPane(P, On.Out, Skin), On.Out, Units) ? 1 : 0;
			}
			return Count;
		};
		Pane Best = Here;
		int Most = Whole(Here);
		double Off = 0.0;
		for (int K = 0; K < 12 && Most < 12; ++K)
		{
			// (a ring's width off, then two: ahead and behind, to either side, above and below)
			const double Step = (K < 6 ? 1.1 : 2.2) * Ring * (K % 2 == 0 ? 1.0 : -1.0);
			const int Axis = K % 6 / 2;
			// (from the side it was struck on: of a wing's two skins by its edge, the one the round came at)
			Vec3 From = Sub(Struck, Here.At);
			From = Mul(From, std::min(1.0, Ring / std::max(1e-9, Len(From))));
			(Axis == 0 ? From.X : Axis == 1 ? From.Y : From.Z) = Step;
			const Pane There = NearestPane(Add(Here.At, From), Vec3(), Skin); // (its face's own way out)
			const int Count = Whole(There);
			const double Away = Len(Sub(There.At, Here.At));
			if (Count > Most || (Count == Most && Off > 0.0 && Away < Off))
			{
				Best = There;
				Most = Count;
				Off = Away;
			}
		}
		if (Off <= 0.0) return Pane{ true, 0.0, At, Way };
		Best.At = Add(Best.At, Mul(Best.Out, Here.Away));
		return Best;
	}

	int LayStrike(const Strike& S, double Units, Coloured& Out, const std::vector<Vec3>* Skin)
	{
		const Vec3 At{ S.At[0], S.At[1], S.At[2] };
		const Vec3 Way = Unit(Vec3{ S.Out[0], S.Out[1], S.Out[2] }, Vec3{ 0.0, 0.0, 1.0 });
		// (the air's way along the skin there; where the skin faces the air head on, any way across it)
		Vec3 Aft = Sub(Vec3{ S.Aft[0], S.Aft[1], S.Aft[2] }, Mul(Way, Dot(Way, Vec3{ S.Aft[0], S.Aft[1], S.Aft[2] })));
		if (Len(Aft) < 1e-6) Aft = Cross(Way, std::fabs(Way.Z) < 0.9 ? Vec3{ 0.0, 0.0, 1.0 } : Vec3{ 1.0, 0.0, 0.0 });
		Aft = Unit(Aft, Vec3{ 1.0, 0.0, 0.0 });
		const Vec3 Across = Unit(Cross(Way, Aft), Vec3{ 0.0, 1.0, 0.0 });
		const double Turn = S.Turn * TwoPi / 360.0;
		const double Half = std::max(0.01, S.Soot) * Units;
		const int Before = static_cast<int>(Out.Triangles.size() / 3);
		// (a little dice of its own from its turn, for the ragged edges: the same strike always the same shape)
		auto Rough = [&](int K) {
			const unsigned H = static_cast<unsigned>(S.Turn * 7919 + K * 104729 + S.Kind * 1299709);
			return static_cast<double>((H ^ (H >> 7) ^ (H >> 13)) % 1000u) / 1000.0;
		};
		const bool bBent = Skin && Skin->size() >= 3;
		// (a fan's colour from its middle, Rgb, out to its rim, Rim, mixed as light: soot thins out into her paint, and torn metal
		// is in the hole's shade where it is bent in)
		auto Mixed = [](const unsigned char Rgb[3], const unsigned char Rim[3], double T, unsigned char Into[3]) {
			for (int K = 0; K < 3; ++K) Into[K] = T <= 0.0 ? Rgb[K] : T >= 1.0 ? Rim[K] : Paint(Light(Rgb[K]) * (1.0 - T) + Light(Rim[K]) * T);
		};
		// (bent along her skin: Rings rings of points, each brought down onto it, and none past its edge)
		auto Bent = [&](int Sides, int Rings, double Lift, const unsigned char Rgb[3], const unsigned char Rim[3], auto&& Reach) {
			// (as high over her skin as its place was given: the new B-17's stand clear of the markings laid on hers)
			const Pane Here = NearestPane(At, Way, *Skin);
			auto Point = [&](const Vec3& On, const Vec3& N, double T) {
				const Vec3 P = Add(On, Mul(N, Lift * Units + Here.Away));
				Out.Points.insert(Out.Points.end(), { P.X, P.Y, P.Z });
				Out.Normals.insert(Out.Normals.end(), { N.X, N.Y, N.Z });
				unsigned char C[3];
				Mixed(Rgb, Rim, T, C);
				Out.Rgb.insert(Out.Rgb.end(), { C[0], C[1], C[2] });
			};
			const int Middle = Out.Count();
			Point(Here.At, Here.Out, 0.0);
			for (int K = 0; K < Sides; ++K)
			{
				const double A = TwoPi * K / Sides;
				const Vec3 To = Add(Mul(Aft, std::cos(A + Turn)), Mul(Across, std::sin(A + Turn)));
				double Far = Reach(K, A);
				if (const Vec3 P = Add(At, Mul(To, Far)); !Stands(P, NearestPane(P, Way, *Skin), Way, Units))
				{
					double Low = 0.0, High = Far;
					for (int Step = 0; Step < 6; ++Step)
					{
						const double Half2 = 0.5 * (Low + High);
						const Vec3 Q = Add(At, Mul(To, Half2));
						(Stands(Q, NearestPane(Q, Way, *Skin), Way, Units) ? Low : High) = Half2;
					}
					Far = Low;
				}
				for (int Ring = 1; Ring <= Rings; ++Ring)
				{
					const Pane On = NearestPane(Add(At, Mul(To, Far * Ring / Rings)), Way, *Skin);
					Point(On.At, On.Out, static_cast<double>(Ring) / Rings);
				}
			}
			auto Face = [&Out](int A, int B, int C) { Out.Triangles.insert(Out.Triangles.end(), { A, B, C, A, C, B }); };
			for (int K = 0; K < Sides; ++K)
			{
				const int A = Middle + 1 + K * Rings, B = Middle + 1 + ((K + 1) % Sides) * Rings;
				Face(Middle, A, B);
				for (int Ring = 1; Ring < Rings; ++Ring)
				{
					Face(A + Ring - 1, A + Ring, B + Ring);
					Face(A + Ring - 1, B + Ring, B + Ring - 1);
				}
			}
		};
		auto Fan = [&](int Sides, double Lift, const unsigned char Rgb[3], const unsigned char Rim[3], auto&& Reach) {
			if (bBent)
			{
				Bent(Sides, S.Kind == 0 ? 2 : Sides > 10 ? 5 : 3, Lift, Rgb, Rim, Reach);
				return;
			}
			const int Middle = Out.Count();
			const Vec3 Up = Mul(Way, Lift * Units);
			const Vec3 C = Add(At, Up);
			Out.Points.insert(Out.Points.end(), { C.X, C.Y, C.Z });
			for (int K = 0; K < Sides; ++K)
			{
				const double A = TwoPi * K / Sides;
				const Vec3 P = Add(C, Add(Mul(Aft, std::cos(A + Turn) * Reach(K, A)), Mul(Across, std::sin(A + Turn) * Reach(K, A))));
				Out.Points.insert(Out.Points.end(), { P.X, P.Y, P.Z });
			}
			for (int K = 0; K <= Sides; ++K)
			{
				Out.Normals.insert(Out.Normals.end(), { Way.X, Way.Y, Way.Z });
				const unsigned char* C2 = K == 0 ? Rgb : Rim;
				Out.Rgb.insert(Out.Rgb.end(), { C2[0], C2[1], C2[2] });
			}
			for (int K = 0; K < Sides; ++K)
			{
				const int A = Middle + 1 + K, B = Middle + 1 + (K + 1) % Sides;
				// (both faces: a mark on a thin wing or a fin is seen from whichever side it lies on)
				Out.Triangles.insert(Out.Triangles.end(), { Middle, A, B, Middle, B, A });
			}
		};
		// The soot: nearly soot itself, ragged, a little thinner at its rim, drawn out behind the hole by the air (more behind,
		// less ahead). Dark enough to read as a scorch over a star or a number too: a wide disc of her paint only half darkened
		// read as a sticker there.
		unsigned char Sooty[3], Thin[3];
		const double Share = std::clamp(0.60 + 0.35 * S.Dark, 0.0, 0.95);
		for (int K = 0; K < 3; ++K)
		{
			Sooty[K] = Paint(Light(S.Skin[K]) * (1.0 - Share) + Light(SootRgb[K]) * Share);
			Thin[K] = Paint(Light(S.Skin[K]) * (1.0 - 0.7 * Share) + Light(SootRgb[K]) * 0.7 * Share);
		}
		Fan(S.Kind == 0 ? 14 : 26, StrikeLiftM, Sooty, Thin, [&](int K, double A) {
			const double Behind = std::pow(std::max(0.0, std::cos(A + Turn)), 3.0);
			return Half * (0.45 + 0.2 * Behind + (K % 2 == 0 ? 0.5 : 0.15) * Rough(K)) * (1.0 + 1.1 * Behind);
		});
		// The torn skin: bare metal where the paint has flaked off round the hole, wide on the side the round came slanting in
		// from, here and there none (a shell's torn into a star of petals no two alike). An even ring reads as a washer bolted
		// on (23 December 2026, looked at from 5 m).
		const double HoleR = Half * std::clamp(S.Hole, 0.1, 0.9);
		const int Petals = S.Star > 0.0 ? 10 : 9;
		const double Slant = TwoPi * Rough(90);
		auto Slanted = [&](int K) { return std::max(0.0, std::cos(TwoPi * K / Petals - Slant)); };
		unsigned char Shade[3];
		for (int K = 0; K < 3; ++K) Shade[K] = Paint(Light(MetalRgb[K]) * 0.12);
		Fan(Petals, StrikeLiftM * 1.8, Shade, MetalRgb, [&](int K, double) {
			const double Flake = Rough(K + 31);
			if (S.Star > 0.0) return HoleR * (1.2 + 0.4 * Flake) * (K % 2 == 0 ? 1.0 + 1.5 * S.Star * Rough(K + 71) : 1.0);
			return HoleR * std::min(1.9, 0.95 + 0.45 * Flake * Flake + 0.7 * Slanted(K) * Slanted(K));
		});
		// The hole: near black, ragged, drawn out a little along the round's slant.
		Fan(Petals, StrikeLiftM * 2.6, HoleRgb, HoleRgb, [&](int K, double) {
			const double Point = S.Star > 0.0 && K % 2 == 0 ? 1.0 + 0.6 * S.Star : 1.0;
			return HoleR * (0.7 + 0.3 * Rough(K + 57) + 0.12 * Slanted(K)) * Point;
		});
		return static_cast<int>(Out.Triangles.size() / 3) - Before;
	}

	Pane PaneStruck(const Vec3& Struck, const Vec3& Laid, const Vec3& Toward, double Reach, const std::vector<Vec3>& Panes)
	{
		const Pane There = NearestPane(Struck, Toward, Panes);
		if (!There.bOn || There.Away <= Len(Sub(Struck, Laid))) return There;
		const Pane Beside = NearestPane(Laid, Toward, Panes);
		return Beside.Away < Reach ? Beside : Pane();
	}

	int LayCrack(const Strike& S, double Units, const std::vector<Vec3>& Panes, Coloured& Out)
	{
		const Vec3 At{ S.At[0], S.At[1], S.At[2] };
		const Vec3 Way = Unit(Vec3{ S.Out[0], S.Out[1], S.Out[2] }, Vec3{ 0.0, 0.0, 1.0 });
		const Vec3 Along = Unit(Cross(Way, std::fabs(Way.Z) < 0.9 ? Vec3{ 0.0, 0.0, 1.0 } : Vec3{ 1.0, 0.0, 0.0 }), Vec3{ 1.0, 0.0, 0.0 });
		const Vec3 Across = Cross(Way, Along);
		const int Kind = std::clamp(S.Kind, 0, 2);
		const int Before = static_cast<int>(Out.Triangles.size() / 3);
		// (its hole, the crazed white round it, a crack's width at its root, metres; and its cracks)
		constexpr double HoleM[3] = { 0.006, 0.014, 0.030 }, CrazedM[3] = { 0.014, 0.034, 0.060 }, WideM[3] = { 0.004, 0.006, 0.008 };
		constexpr int Cracks[3] = { 7, 10, 12 }, Steps = 3;
		const int Count = Cracks[Kind];
		const double Reach = std::max(CrazedM[Kind] * 1.5, S.Soot * StrikeReach) * Units;
		auto Rough = [&](int K) {
			const unsigned H = static_cast<unsigned>(S.Turn * 7919 + K * 104729 + S.Kind * 1299709 + 7);
			return static_cast<double>((H ^ (H >> 7) ^ (H >> 13)) % 1000u) / 1000.0;
		};
		// (the panes its cracks can reach, so that each step looks at a few)
		std::vector<Vec3> Near;
		for (size_t T = 0; T + 2 < Panes.size(); T += 3)
		{
			const Vec3 &A = Panes[T], &B = Panes[T + 1], &C = Panes[T + 2];
			if (Len(Sub(NearestOn(At, A, B, C), At)) < Reach * 1.1) Near.insert(Near.end(), { A, B, C });
		}
		auto Point = [&Out](const Vec3& P, const Vec3& N, const unsigned char Rgb[3]) {
			Out.Points.insert(Out.Points.end(), { P.X, P.Y, P.Z });
			Out.Normals.insert(Out.Normals.end(), { N.X, N.Y, N.Z });
			Out.Rgb.insert(Out.Rgb.end(), { Rgb[0], Rgb[1], Rgb[2] });
			return Out.Count() - 1;
		};
		auto Face = [&Out](int A, int B, int C) { Out.Triangles.insert(Out.Triangles.end(), { A, B, C, A, C, B }); };
		auto Fan = [&](double Lift, double Wide, int Salt, const unsigned char Rgb[3]) {
			const Vec3 C = Add(At, Mul(Way, Lift * Units));
			const int Middle = Point(C, Way, Rgb), Sides = 9;
			for (int K = 0; K < Sides; ++K)
			{
				const double A = TwoPi * K / Sides, R = Wide * Units * (0.7 + 0.5 * Rough(K + Salt));
				Point(Add(C, Add(Mul(Along, std::cos(A) * R), Mul(Across, std::sin(A) * R))), Way, Rgb);
			}
			for (int K = 0; K < Sides; ++K) Face(Middle, Middle + 1 + K, Middle + 1 + (K + 1) % Sides);
		};
		struct Step
		{
			Vec3 At, Out;
			double Half = 0.0;
		};
		auto Ribbon = [&](const Step& A, const Step& B) {
			const Vec3 Side = Unit(Cross(A.Out, Sub(B.At, A.At)), Across);
			const Vec3 Up = Mul(A.Out, StrikeLiftM * 0.5 * Units), UpB = Mul(B.Out, StrikeLiftM * 0.5 * Units);
			const int First = Point(Add(Add(A.At, Up), Mul(Side, A.Half)), A.Out, CrazedRgb);
			Point(Add(Add(A.At, Up), Mul(Side, -A.Half)), A.Out, CrazedRgb);
			Point(Add(Add(B.At, UpB), Mul(Side, B.Half)), B.Out, CrazedRgb);
			Point(Add(Add(B.At, UpB), Mul(Side, -B.Half)), B.Out, CrazedRgb);
			Face(First, First + 1, First + 2);
			Face(First + 1, First + 3, First + 2);
		};
		std::vector<Step> Firsts;
		for (int K = 0; K < Count; ++K)
		{
			double A = TwoPi * (K + 0.55 * (Rough(K) - 0.5)) / Count + S.Turn * TwoPi / 360.0;
			const double Long = Reach * (0.55 + 0.45 * Rough(K + 20));
			Step Was{ At, Way, 0.5 * WideM[Kind] * Units };
			for (int J = 1; J <= Steps; ++J)
			{
				A += 0.35 * (Rough(K * 5 + J + 40) - 0.5);
				const double R = Long / Steps;
				const Vec3 To = Add(Was.At, Add(Mul(Along, std::cos(A) * R), Mul(Across, std::sin(A) * R)));
				// (down onto the pane there; past its edge the crack ends at the edge)
				const Pane On = NearestPane(To, Way, Near);
				if (!On.bOn) break;
				const bool bEdge = !Stands(To, On, Way, Units);
				const Step Now{ On.At, On.Out, J == Steps || bEdge ? 0.0 : Was.Half * 0.62 };
				Ribbon(Was, Now);
				if (J == 1) Firsts.push_back(bEdge ? Step() : Now);
				Was = Now;
				if (bEdge) break;
			}
		}
		// (and here and there a crack from one to the next, round the hole)
		for (int K = 0; static_cast<int>(Firsts.size()) == Count && K < Count; ++K)
		{
			const Step &A = Firsts[static_cast<size_t>(K)], &B = Firsts[static_cast<size_t>((K + 1) % Count)];
			if (Rough(K + 70) < 0.45 && A.Half > 0.0 && B.Half > 0.0) Ribbon(Step{ A.At, A.Out, A.Half * 0.7 }, Step{ B.At, B.Out, B.Half * 0.7 });
		}
		Fan(StrikeLiftM * 0.75, CrazedM[Kind], 90, CrazedRgb);
		Fan(StrikeLiftM, HoleM[Kind], 110, HoleRgb);
		return static_cast<int>(Out.Triangles.size() / 3) - Before;
	}

	// ---- flyMarkFit -----------------------------------------------------------------------------------------------

	Draped Drape(std::vector<Vec3>& Mark, size_t First, const Vec3& Middle, const Vec3& OutAsked, double Radius, const std::vector<Vec3>& Skin,
	             const std::vector<int>& SkinTriangles, const std::vector<Vec3>* SkinFacings)
	{
		Draped Result;
		if (First >= Mark.size() || Radius <= 0.0) return Result;
		const Vec3 Out = Unit(OutAsked, Vec3{ 0.0, 0.0, 1.0 });
		// (how far along its facing a point may move: a cambered wing's curve under a big roundel, never through her)
		const double Reach = std::max(0.12, Radius * 0.45);
		// The skin's faces near the mark: those whose bounds meet the mark's (its reach every way), and that face its way.
		const double Box = Radius * 1.3 + Reach;
		std::vector<int> Near;
		for (size_t T = 0; T + 2 < SkinTriangles.size(); T += 3)
		{
			const int IA = SkinTriangles[T], IB = SkinTriangles[T + 1], IC = SkinTriangles[T + 2];
			if (IA < 0 || IB < 0 || IC < 0 || static_cast<size_t>(std::max({ IA, IB, IC })) >= Skin.size()) continue;
			const Vec3 &A = Skin[static_cast<size_t>(IA)], &B = Skin[static_cast<size_t>(IB)], &C = Skin[static_cast<size_t>(IC)];
			if (std::max({ A.X, B.X, C.X }) < Middle.X - Box || std::min({ A.X, B.X, C.X }) > Middle.X + Box) continue;
			if (std::max({ A.Y, B.Y, C.Y }) < Middle.Y - Box || std::min({ A.Y, B.Y, C.Y }) > Middle.Y + Box) continue;
			if (std::max({ A.Z, B.Z, C.Z }) < Middle.Z - Box || std::min({ A.Z, B.Z, C.Z }) > Middle.Z + Box) continue;
			// (a face edge on to the mark's facing is no place for it; one whose points face away from it is the skin's other
			// side, a wing's underside under an upper roundel)
			const Vec3 Face = Unit(Cross(Sub(B, A), Sub(C, A)), Vec3{ 0.0, 0.0, 0.0 });
			if (std::fabs(Dot(Face, Out)) < 0.2) continue;
			if (SkinFacings && SkinFacings->size() == Skin.size())
			{
				const Vec3 Facing = Add((*SkinFacings)[static_cast<size_t>(IA)], Add((*SkinFacings)[static_cast<size_t>(IB)], (*SkinFacings)[static_cast<size_t>(IC)]));
				if (Dot(Facing, Out) <= 0.0) continue;
			}
			Near.push_back(static_cast<int>(T));
		}
		// The nearest face along the facing, either way, within Reach; with its own facing the mark's way.
		auto Find = [&](const Vec3& Foot, double& Hit) {
			bool bFound = false;
			double Best = Reach;
			for (const int T : Near)
			{
				const Vec3 &A = Skin[static_cast<size_t>(SkinTriangles[static_cast<size_t>(T)])], &B = Skin[static_cast<size_t>(SkinTriangles[static_cast<size_t>(T) + 1])],
				           &C = Skin[static_cast<size_t>(SkinTriangles[static_cast<size_t>(T) + 2])];
				double H = 0.0;
				if (!Crosses(Foot, Out, A, B, C, H) || std::fabs(H) > Best) continue;
				Best = std::fabs(H);
				Hit = H;
				bFound = true;
			}
			return bFound;
		};
		// How far the mark's middle stood off the skin (the modeller's own hair, kept).
		double MiddleHit = 0.0;
		const bool bMiddle = Find(Middle, MiddleHit);
		const double Lift = bMiddle ? std::clamp(-MiddleHit, MinLiftM, MaxLiftM) : MinLiftM;
		Result.MiddleOffM = bMiddle ? -MiddleHit : 0.0;
		const size_t Count = Mark.size() - First;
		std::vector<double> Height(Count, 0.0), Moved(Count, 0.0);
		std::vector<bool> Found(Count, false);
		for (size_t K = 0; K < Count; ++K)
		{
			const Vec3& P = Mark[First + K];
			Height[K] = Dot(Sub(P, Middle), Out); // (its layer's own height over the mark's plane)
			const Vec3 Foot = Sub(P, Mul(Out, Height[K]));
			double Hit = 0.0;
			if (Find(Foot, Hit))
			{
				Found[K] = true;
				Moved[K] = Hit + Lift; // (onto the skin there, its lift and its layer's height over it)
			}
		}
		for (size_t K = 0; K < Count; ++K)
		{
			if (Found[K]) continue;
			// (no skin under it: an edge passed. It keeps the move of the nearest point that found skin, so that it lies on
			// with the rest and does not stand off in the air)
			++Result.Overhang;
			double Nearest = 1e300;
			for (size_t J = 0; J < Count; ++J)
			{
				if (!Found[J]) continue;
				const double D = Len(Sub(Mark[First + J], Mark[First + K]));
				if (D < Nearest)
				{
					Nearest = D;
					Moved[K] = Moved[J];
				}
			}
		}
		for (size_t K = 0; K < Count; ++K)
		{
			if (std::fabs(Moved[K]) < 1e-9) continue;
			Mark[First + K] = Add(Mark[First + K], Mul(Out, Moved[K]));
			++Result.Moved;
			Result.MostMoveM = std::max(Result.MostMoveM, std::fabs(Moved[K]));
		}
		return Result;
	}

	// ---- flyPropFilm ----------------------------------------------------------------------------------------------

	double BladeCover(double R, int Blades)
	{
		const double Share = std::max(1, Blades) / 3.0;
		if (R <= CoverRings[0] || R >= 1.0) return 0.0;
		if (R >= CoverRings[9]) return std::min(0.9, Share * CoverOfThree[9] * (1.0 - R) / (1.0 - CoverRings[9]));
		size_t K = 1;
		while (K < 9 && R > CoverRings[K]) ++K;
		const double T = (R - CoverRings[K - 1]) / (CoverRings[K] - CoverRings[K - 1]);
		return std::min(0.9, Share * (CoverOfThree[K - 1] + (CoverOfThree[K] - CoverOfThree[K - 1]) * T));
	}

	double FilmSweep(double Off)
	{
		const double Turned = Off - std::floor(Off);
		const double From = std::min(Turned, 1.0 - Turned);
		const double Bump = From < FilmSweepHalf ? 0.5 * (1.0 + std::cos(3.14159265358979323846 * From / FilmSweepHalf)) : 0.0;
		return FilmSweepLow + (FilmSweepHigh - FilmSweepLow) * Bump;
	}

	double FilmAlpha(double R, double Off, int Blades)
	{
		const double Cover = std::min(0.95, BladeCover(R, Blades) * FilmSweep(Off));
		return std::min(FilmMost, 1.0 - std::pow(1.0 - Cover, FilmGamma));
	}

	AirScrew::DiscMade MakeFilmDisc(double Radius, int Blades, const unsigned char* Tip, double Strength)
	{
		AirScrew::DiscMade Out;
		const double Strong = std::clamp(Strength, 0.0, FilmStrengthMost);
		const int Round = FilmRound;
		const int Many = std::max(1, Blades);
		// (the tips' paint made linear, as the aircraft's own ink makes it and as AirScrew::MakeTipArcs does)
		unsigned char Ink[3] = { FilmRgb[0], FilmRgb[1], FilmRgb[2] };
		if (Tip)
		{
			for (int C = 0; C < 3; ++C) Ink[C] = Byte(255.0 * std::pow(Tip[C] / 255.0, 2.2));
		}
		const int BodyCount = static_cast<int>(sizeof(FilmRings) / sizeof(FilmRings[0]));
		const int TipCount = static_cast<int>(sizeof(FilmTipRings) / sizeof(FilmTipRings[0]));
		for (int Ring = 0; Ring < BodyCount + TipCount; ++Ring)
		{
			const bool bTipRing = Ring >= BodyCount;
			const double R = bTipRing ? FilmTipRings[Ring - BodyCount] : FilmRings[Ring];
			for (int K = 0; K < Round; ++K)
			{
				const double A = TwoPi * K / Round;
				Out.Points.push_back({ 0.0, std::sin(A) * Radius * R, std::cos(A) * Radius * R });
				// (a sweep's middle where a blade was half way through the frame: a share Off of the way on from it)
				const double Turned = A * Many / TwoPi;
				const double Off = Turned - std::floor(Turned);
				double Alpha = 0.0;
				if (Ring > 0 && !(bTipRing && Ring == BodyCount + TipCount - 1))
				{
					if (bTipRing && Tip)
					{
						const double Cover = std::min(0.95, BladeCover(R, Blades) * FilmSweep(Off) * FilmTipLift);
						Alpha = std::min(FilmMost, 1.0 - std::pow(1.0 - Cover, FilmGamma));
					}
					else
					{
						Alpha = FilmAlpha(R, Off, Blades);
					}
				}
				const unsigned char* Rgb = bTipRing && Tip ? Ink : FilmRgb;
				Out.Red.push_back(Rgb[0]);
				Out.Green.push_back(Rgb[1]);
				Out.Blue.push_back(Rgb[2]);
				Out.Alpha.push_back(Byte(255.0 * std::min(FilmStrongMost, Alpha * Strong)));
			}
		}
		// (its front faces, then its back ones: the veil's rings, then the tips'; none between the two at FilmTipRings[0])
		for (int Side = 0; Side < 2; ++Side)
		{
			for (int Ring = 0; Ring + 1 < BodyCount + TipCount; ++Ring)
			{
				if (Ring == BodyCount - 1) continue;
				for (int K = 0; K < Round; ++K)
				{
					const int A = Ring * Round + K, B = Ring * Round + (K + 1) % Round, C = A + Round, D = B + Round;
					if (Side == 0) Out.Triangles.insert(Out.Triangles.end(), { A, B, D, A, D, C });
					else Out.Triangles.insert(Out.Triangles.end(), { A, D, B, A, C, D });
				}
			}
			if (Side == 0) Out.Front = Out.Triangles.size();
		}
		return Out;
	}

	// ---- flyPropOverCloud ------------------------------------------------------------------------------------------

	CloudLaw CloudLawShipped()
	{
		CloudLaw Law;
		Law.Gain = CloudGain;
		Law.Most = CloudMost;
		Law.TipGain = CloudTipGain;
		Law.Floor = CloudFloor;
		return Law;
	}

	double CloudShare(double Share, double Gain, double Most)
	{
		if (Most <= 0.0 || Gain <= 0.0 || Share <= 0.0) return 0.0;
		return Most * (1.0 - std::exp(-Gain * Share / Most));
	}

	AirScrew::DiscMade MakeCloudDisc(double Radius, int Blades, const unsigned char* Tip, double Strength, const CloudLaw& Law)
	{
		// (the film disc's points and triangles, and its tips' paint; each point's share worked again from its ring and
		// its place round it as MakeFilmDisc works it, so nothing is lost to its bytes)
		AirScrew::DiscMade Out = MakeFilmDisc(Radius, Blades, Tip, 1.0);
		const double Strong = std::clamp(Strength, 0.0, FilmStrengthMost);
		const double Gain = std::clamp(Law.Gain, 0.0, CloudGainMost), Most = std::clamp(Law.Most, 0.0, CloudMostMost);
		const double TipGain = std::clamp(Law.TipGain, 0.0, CloudGainMost);
		const int Round = FilmRound;
		const int Many = std::max(1, Blades);
		const int BodyCount = static_cast<int>(sizeof(FilmRings) / sizeof(FilmRings[0]));
		const int TipCount = static_cast<int>(sizeof(FilmTipRings) / sizeof(FilmTipRings[0]));
		const unsigned char Grey[3] = { Law.Floor, Law.Floor, static_cast<unsigned char>(std::min(255, Law.Floor + 2)) };
		for (int Ring = 0; Ring < BodyCount + TipCount; ++Ring)
		{
			const bool bTipRing = Ring >= BodyCount;
			const double R = bTipRing ? FilmTipRings[Ring - BodyCount] : FilmRings[Ring];
			const bool bPainted = bTipRing && Tip;
			for (int K = 0; K < Round; ++K)
			{
				const size_t At = static_cast<size_t>(Ring * Round + K);
				if (At >= Out.Alpha.size()) break;
				const double A = TwoPi * K / Round;
				const double Turned = A * Many / TwoPi;
				const double Off = Turned - std::floor(Turned);
				// (the ring's share with no sweep eased in, then the sweeps laid on it, CloudSweepDepth of the film disc's,
				// so that easing the share does not flatten them; never past CloudPeak)
				double Share = 0.0;
				if (Ring > 0 && !(bTipRing && Ring == BodyCount + TipCount - 1))
				{
					const double Cover = std::min(0.95, BladeCover(R, Blades) * (bPainted ? FilmTipLift : 1.0));
					const double Even = std::min(FilmMost, 1.0 - std::pow(1.0 - Cover, FilmGamma));
					Share = std::min(CloudPeak, CloudShare(Strong * Even, bPainted ? TipGain : Gain, bPainted ? CloudTipMost : Most) * (1.0 + CloudSweepDepth * (FilmSweep(Off) - 1.0)));
				}
				if (!bPainted)
				{
					Out.Red[At] = Grey[0];
					Out.Green[At] = Grey[1];
					Out.Blue[At] = Grey[2];
				}
				Out.Alpha[At] = Byte(255.0 * std::min(FilmStrongMost, Share));
			}
		}
		return Out;
	}

	AirScrew::DiscMade MakeCloudBlurDisc(double Radius, int Blades, const CloudLaw& Law)
	{
		AirScrew::DiscMade Out = AirScrew::MakeBlurDisc(Radius, Blades);
		const double Gain = std::clamp(Law.Gain, 0.0, CloudGainMost), Most = std::clamp(Law.Most, 0.0, CloudMostMost);
		for (size_t K = 0; K < Out.Points.size() && K < Out.Alpha.size(); ++K)
		{
			Out.Red[K] = Law.Floor;
			Out.Green[K] = Law.Floor;
			Out.Blue[K] = static_cast<unsigned char>(std::min(255, Law.Floor + 2));
			Out.Alpha[K] = Byte(255.0 * std::min(FilmStrongMost, CloudShare(Out.Alpha[K] / 255.0, Gain, Most)));
		}
		return Out;
	}

	Coloured MakeFeathered(double Radius, int Blades, const unsigned char* Tip)
	{
		Coloured Out;
		// (AirBattle.cpp's still blades: from 0.12 of the radius, broad at the root, fined to the tip; cut where the tips'
		// paint begins, on the straight edge between 0.8 and the tip, so the outline is the one it was)
		const double Cut = 0.12 + (0.07 - 0.12) * (FeatherTipFrom - 0.8) / 0.2;
		const double Steps[5] = { 0.12, 0.45, 0.8, FeatherTipFrom, 1.0 };
		const double Chords[5] = { 0.15, 0.16, 0.12, Cut, 0.07 };
		const int Many = std::max(1, Blades);
		for (int Blade = 0; Blade < Many; ++Blade)
		{
			const double A = TwoPi * Blade / Many;
			const Vec3 Along{ 0.0, std::sin(A), std::cos(A) };
			const Vec3 Across{ 0.0, std::cos(A), -std::sin(A) };
			// (the chord along the shaft, then the thin face in the disc's plane)
			for (int Face = 0; Face < 2; ++Face)
			{
				const Vec3 Wide = Face == 0 ? Vec3{ 1.0, 0.0, 0.0 } : Mul(Across, 0.3);
				const Vec3 Facing = Face == 0 ? Across : Vec3{ 1.0, 0.0, 0.0 };
				// (two pieces: the blade to the cut in its grey, then the tip in the tips' paint, each its own points)
				for (int Piece = 0; Piece < 2; ++Piece)
				{
					const int From = Piece == 0 ? 0 : 3, To = Piece == 0 ? 3 : 4;
					const unsigned char* Rgb = Piece == 1 && Tip ? Tip : FeatherRgb;
					const int First = Out.Count();
					for (int K = From; K <= To; ++K)
					{
						for (int Side = 0; Side < 2; ++Side)
						{
							const Vec3 P = Add(Mul(Along, Radius * Steps[K]), Mul(Wide, Radius * Chords[K] * (Side == 0 ? -0.5 : 0.5)));
							Out.Points.insert(Out.Points.end(), { P.X, P.Y, P.Z });
							Out.Normals.insert(Out.Normals.end(), { Facing.X, Facing.Y, Facing.Z });
							Out.Rgb.insert(Out.Rgb.end(), { Rgb[0], Rgb[1], Rgb[2] });
						}
					}
					for (int K = 0; K < To - From; ++K)
					{
						const int P0 = First + K * 2, P1 = P0 + 1, P2 = P0 + 2, P3 = P0 + 3;
						Out.Triangles.insert(Out.Triangles.end(), { P0, P1, P3, P0, P3, P2 });
						Out.Triangles.insert(Out.Triangles.end(), { P0, P3, P1, P0, P2, P3 });
					}
				}
			}
		}
		return Out;
	}
}
