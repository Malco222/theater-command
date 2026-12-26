// Sheaves of grain and what they are stood up in: Sicily's stooks (LandMed.cpp) and America's shocks (LandAmerica.cpp), and the
// tapered tube they and much else are drawn with. Read inside a file's own unnamed namespace, after LandHouse.h.

/** A tapered tube from one ring to another (a trunk, a limb, a sheaf, a pole), Sides round, its ends open, its
 * faces out. */
inline void Tube(Writer& W, double X0, double Y0, double Z0, double R0, double X1, double Y1, double Z1, double R1, int Sides, const Tone& C0, const Tone& C1)
{
	const double AX = X1 - X0, AY = Y1 - Y0, AZ = Z1 - Z0, AL = std::sqrt(AX * AX + AY * AY + AZ * AZ);
	if (AL < 1e-6 || Sides < 3) return;
	const double UX = AX / AL, UY = AY / AL, UZ = AZ / AL;
	// two axes square to it: P level, Q = U x P
	double PX = -UY, PY = UX;
	const double PL = std::hypot(PX, PY);
	if (PL < 1e-6)
	{
		PX = 1.0;
		PY = 0.0;
	}
	else
	{
		PX /= PL;
		PY /= PL;
	}
	const double QX = -UZ * PY, QY = UZ * PX, QZ = UX * PY - UY * PX;
	const uint32_t First = static_cast<uint32_t>(W.M.Colours.size());
	for (int K = 0; K < Sides; ++K)
	{
		const double A = 2.0 * Pi * K / Sides, CA = std::cos(A), SA = std::sin(A);
		const double NX = CA * PX + SA * QX, NY = CA * PY + SA * QY, NZ = SA * QZ;
		W.Vert(X0 + R0 * NX, Y0 + R0 * NY, Z0 + R0 * NZ, NX, NY, NZ, C0);
		W.Vert(X1 + R1 * NX, Y1 + R1 * NY, Z1 + R1 * NZ, NX, NY, NZ, C1);
	}
	for (int K = 0; K < Sides; ++K)
	{
		const uint32_t A0 = First + 2 * K, A1 = A0 + 1, B0 = First + 2 * ((K + 1) % Sides), B1 = B0 + 1;
		W.Tri(A0, B0, B1);
		W.Tri(A0, B1, A1);
	}
}

/** A flat run of straw from A to B, Wa and Wb wide, its face out from the sheaf's middle (OX, OY). */
inline void Straws(Writer& W, const double A[3], const double B[3], double Wa, double Wb, double OX, double OY, double Lift, const Tone& Ca, const Tone& Cb)
{
	const double SX = -OY, SY = OX, NL = std::sqrt(1.0 + Lift * Lift), NX = OX / NL, NY = OY / NL, NZ = Lift / NL;
	const uint32_t P = W.Vert(A[0] - 0.5 * Wa * SX, A[1] - 0.5 * Wa * SY, A[2], NX, NY, NZ, Ca);
	W.Vert(A[0] + 0.5 * Wa * SX, A[1] + 0.5 * Wa * SY, A[2], NX, NY, NZ, Ca);
	W.Vert(B[0] + 0.5 * Wb * SX, B[1] + 0.5 * Wb * SY, B[2], NX, NY, NZ, Cb);
	W.Vert(B[0] - 0.5 * Wb * SX, B[1] - 0.5 * Wb * SY, B[2], NX, NY, NZ, Cb);
	W.Tri(P, P + 1, P + 2);
	W.Tri(P, P + 2, P + 3);
}

/** One sheaf of a stook: the dark between its stalks, the straw itself in Runs runs round it, no two of one tone,
 * their butts uneven on the ground, drawn in at the band and spread above it; near the eye (bNear) the band of
 * twisted straw, each run's ears hanging over it, and stalks that slipped out. FX, FY: its foot; HX, HY: its head. */
inline void Sheaf(Writer& W, Rng& R, double FX, double FY, double HX, double HY, double High, int Runs, bool bNear)
{
	const Tone Shade = Rgb(108, 88, 54), Butt = Rgb(178, 152, 104), Straw = Rgb(216, 190, 132), Ears = Rgb(204, 170, 104);
	const double WX = Lerp(FX, HX, 0.55), WY = Lerp(FY, HY, 0.55), WZ = 0.55 * High;
	Tube(W, FX, FY, 0.0, 0.10, WX, WY, WZ, 0.058, 5, Mixed(Shade, Butt, 0.15), Shade);
	Tube(W, WX, WY, WZ, 0.058, HX, HY, 0.97 * High, 0.115, 5, Shade, Mixed(Shade, Ears, 0.5));
	const uint32_t Peak = W.Vert(HX, HY, 1.03 * High, 0.0, 0.0, 1.0, Mixed(Shade, Ears, 0.7));
	for (int S = 0; S < 5; ++S)
	{
		const double A = 2.0 * Pi * S / 5.0;
		W.Vert(HX + 0.12 * std::cos(A), HY + 0.12 * std::sin(A), 0.97 * High, 0.5 * std::cos(A), 0.5 * std::sin(A), 0.87, Mixed(Shade, Ears, 0.5));
	}
	for (int S = 0; S < 5; ++S) W.Tri(Peak, Peak + 1 + S, Peak + 1 + (S + 1) % 5);
	const double Wide = 2.0 * Pi * 0.13 / Runs, From = R.Range(0.0, 2.0 * Pi);
	for (int K = 0; K < Runs; ++K)
	{
		const double A = From + 2.0 * Pi * (K + R.Range(-0.3, 0.3)) / Runs, B = A + R.Range(-0.35, 0.35), C = A + R.Range(-0.3, 0.3);
		const double Rf = R.Range(0.11, 0.155), Rh = R.Range(0.11, 0.19), Lit = R.Range(0.72, 1.16), Up = High * R.Range(0.9, 1.03);
		const double Foot[3] = { FX + Rf * std::cos(A), FY + Rf * std::sin(A), R.Range(0.0, 0.07) };
		const double Waist[3] = { WX + 0.072 * std::cos(B), WY + 0.072 * std::sin(B), WZ + R.Range(-0.02, 0.02) };
		const double Head[3] = { HX + Rh * std::cos(C), HY + Rh * std::sin(C), Up };
		Straws(W, Foot, Waist, Wide * R.Range(0.7, 1.25), 0.62 * Wide, std::cos(A), std::sin(A), 0.15, Varied(Butt, Lit, 0.0), Varied(Straw, 0.92 * Lit, 0.0));
		Straws(W, Waist, Head, 0.62 * Wide, Wide * R.Range(0.7, 1.2), std::cos(C), std::sin(C), 0.1, Varied(Straw, 0.86 * Lit, 0.0), Varied(Straw, 1.05 * Lit, 0.0));
		if (!bNear) continue;
		// (the ears, bowed out and over)
		for (int E = K % 2; E < 2; ++E)
		{
			const double D = C + R.Range(-0.45, 0.45), Out = R.Range(0.04, 0.12), Z = Up + R.Range(-0.07, 0.02);
			W.Blade(HX + (Rh - 0.02) * std::cos(D), HY + (Rh - 0.02) * std::sin(D), Z, HX + (Rh + Out) * std::cos(D), HY + (Rh + Out) * std::sin(D), Z + R.Range(-0.09, 0.09), 0.022, Varied(Ears, 0.85 * Lit, 0.0), Varied(Ears, 1.05 * Lit, 0.0));
		}
	}
	if (!bNear) return;
	Tube(W, WX, WY, WZ - 0.02, 0.082, WX, WY, WZ + 0.02, 0.082, 6, Rgb(150, 122, 70), Rgb(206, 180, 118));
	for (int K = 0; K < 4; ++K)
	{
		const double A = R.Range(0.0, 2.0 * Pi), Z = R.Range(0.1, 0.8) * High, T = Z / High, X = Lerp(FX, HX, T), Y = Lerp(FY, HY, T), Out = R.Range(0.16, 0.3);
		W.Blade(X + 0.08 * std::cos(A), Y + 0.08 * std::sin(A), Z, X + Out * std::cos(A), Y + Out * std::sin(A), std::max(0.02, Z + R.Range(-0.16, 0.1)), 0.012, Straw, Ears);
	}
}

/** A stook: eight sheaves stood leaning together heads up, a ninth in their middle; some 1.3 m. Runs: of straw round
 * each (Sheaf). */
inline void Stook(Writer& W, Rng& R, int Runs, bool bNear)
{
	for (int K = 0; K < 9; ++K)
	{
		const bool bMid = K == 8;
		const double Az = K * 2.0 * Pi / 8.0 + R.Range(-0.2, 0.2), Foot = bMid ? 0.0 : R.Range(0.36, 0.5), Head = bMid ? 0.0 : R.Range(0.1, 0.17);
		const double High = bMid ? R.Range(1.28, 1.4) : R.Range(1.06, 1.28);
		Sheaf(W, R, Foot * std::cos(Az), Foot * std::sin(Az), Head * std::cos(Az), Head * std::sin(Az), High, Runs, bNear);
	}
	if (!bNear) return;
	// (what fell as they were carted together)
	for (int K = 0; K < 26; ++K)
	{
		const double A = R.Range(0.0, 2.0 * Pi), D = R.Range(0.5, 0.95), B = R.Range(0.0, 2.0 * Pi), Len = R.Range(0.15, 0.4);
		W.Blade(D * std::cos(A), D * std::sin(A), 0.02, D * std::cos(A) + Len * std::cos(B), D * std::sin(A) + Len * std::sin(B), R.Range(0.02, 0.07), 0.014, Rgb(168, 142, 92), Rgb(204, 178, 118));
	}
}
