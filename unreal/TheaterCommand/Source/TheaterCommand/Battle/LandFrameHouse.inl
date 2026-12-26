// America's timber and brick buildings as a battle leaves them (release 2, inside "wallwork"): lapped boards one by one with
// their paint gone in flakes, shingles in rows, sashes with a pane out, porches, chimneys; and what a shell or a fire has done
// to them, the studs, the laths, the rafters and the rooms behind. Read inside LandAmerica.cpp's unnamed namespace after its
// own V3, Mottle and tones. Local axes: x along the front, y into the depth (the front looks to -y), z up from the yard.

/** Where a building is hurt: a rough ball or egg out of which everything is gone. bFire: burnt out, what is left round it char. */
struct Harm
{
	V3 C;
	double RX = 1.0, RY = 1.0, RZ = 1.0;
	bool bFire = false;
};

/** An opening in a wall: its middle along the wall and up, its half sizes, what fills it. */
struct Gap
{
	enum Fill : int { Sash, Door, Shop, BarnDoor, HayDoor, Open, Louvre, Tall };
	double S = 0.0, Z = 0.0, HS = 0.45, HZ = 0.78;
	Fill What = Sash;
};

/** One wall: from A along T, looking Out, from Foot up to its top line (metres along and up, rising then falling). */
struct Flank
{
	V3 A, T, Out;
	double Len = 1.0, Foot = 0.0;
	std::vector<std::pair<double, double>> Top;
	std::vector<Gap> Gaps;
	V3 At(double S, double Z, double Off = 0.0) const { return { A.X + S * T.X + Off * Out.X, A.Y + S * T.Y + Off * Out.Y, Z }; }
	/** The run of the wall that stands as high as Z; false: none does. */
	bool Reach(double Z, double& Lo, double& Hi) const
	{
		Lo = 1e9;
		Hi = -1e9;
		for (size_t K = 0; K < Top.size(); ++K)
		{
			if (Top[K].second >= Z - 1e-9)
			{
				Lo = std::min(Lo, Top[K].first);
				Hi = std::max(Hi, Top[K].first);
			}
			if (K + 1 >= Top.size() || (Top[K].second - Z) * (Top[K + 1].second - Z) >= 0.0) continue;
			const double S = Lerp(Top[K].first, Top[K + 1].first, (Z - Top[K].second) / (Top[K + 1].second - Top[K].second));
			Lo = std::min(Lo, S);
			Hi = std::max(Hi, S);
		}
		return Hi > Lo + 1e-6;
	}
	double Head() const
	{
		double H = Foot;
		for (const auto& P : Top) H = std::max(H, P.second);
		return H;
	}
	double TopAt(double S) const
	{
		for (size_t K = 0; K + 1 < Top.size(); ++K)
			if (S <= Top[K + 1].first + 1e-9) return Lerp(Top[K].second, Top[K + 1].second, Clamp01((S - Top[K].first) / std::max(1e-9, Top[K + 1].first - Top[K].first)));
		return Top.empty() ? Foot : Top.back().second;
	}
};

/** One plane of a roof: from E (the eave's end) along Along for Len, up the slope Up for Run. */
struct Pitch
{
	V3 E, Along, Up;
	double Len = 1.0, Run = 1.0;
	V3 N() const
	{
		const V3 K = Norm(Cross(Along, Up));
		return K.Z < 0.0 ? Times(K, -1.0) : K;
	}
	V3 At(double U, double V, double Off = 0.0) const { return Add(Add(E, Times(Along, U)), Add(Times(Up, V), Times(N(), Off))); }
};

class Carpenter
{
public:
	/** Level 0 every board, 1 the boards by threes and fours, 2 the walls in broad patches. */
	Carpenter(Writer& InW, int Level, uint64_t InKey, std::vector<Harm> InHurt) : W(InW), Lod(Level), Key(InKey), Hurt(std::move(InHurt)) {}

	Tone Paint = Rgb(192, 188, 176), Bare = Rgb(126, 119, 107), Edge = Rgb(200, 196, 184), Cover = Rgb(84, 78, 71);
	enum Skin { Lapped, Upright, Bricks, Iron, Blocks };
	Skin Face_ = Lapped;
	double Flaked = 0.35; // (how much of its paint is off)

	bool Harmed() const { return !Hurt.empty(); }
	/** How far out of the hurt P is, 1 its rim; whose. */
	double Out(const V3& P, const Harm*& Of) const
	{
		double Best = 1e9;
		Of = nullptr;
		for (const Harm& H : Hurt)
		{
			const double DX = (P.X - H.C.X) / H.RX, DY = (P.Y - H.C.Y) / H.RY, DZ = (P.Z - H.C.Z) / H.RZ;
			const double D = std::sqrt(DX * DX + DY * DY + DZ * DZ) + 0.62 * (Mottle(P.X + 0.8 * P.Y, P.Z - 0.3 * P.Y, H.bFire ? 0.9 : 0.55, Key ^ 0x601E) - 0.5);
			if (D < Best)
			{
				Best = D;
				Of = &H;
			}
		}
		return Best;
	}
	bool Gone(const V3& P) const
	{
		const Harm* H = nullptr;
		return Harmed() && Out(P, H) < 1.0;
	}
	bool Near(const V3& P, double Room) const
	{
		for (const Harm& H : Hurt)
			if (std::fabs(P.X - H.C.X) < 1.4 * H.RX + Room && std::fabs(P.Y - H.C.Y) < 1.4 * H.RY + Room && std::fabs(P.Z - H.C.Z) < 1.4 * H.RZ + Room) return true;
		return false;
	}
	/** A colour as it stands at P: mud at its foot, rain down it, soot and char round a hurt. */
	Tone Worn(const Tone& C, const V3& P, bool bInside = false) const
	{
		Tone K = C;
		if (!bInside)
		{
			const double Low = 0.42 * Smooth(1.7, 0.15, P.Z), Rain = 0.2 * Smooth(0.45, 0.95, Mottle(P.X + P.Y, 0.22 * P.Z, 0.5, Key ^ 0x3A1));
			K = Mixed(Mixed(K, Rgb(98, 86, 70), Low), Rgb(88, 80, 70), Rain);
		}
		if (Harmed())
		{
			const Harm* H = nullptr;
			const double D = Out(P, H);
			const double Black = H->bFire ? 0.95 * Smooth(1.95, 1.05, D - 0.1 * (P.Z - H->C.Z > 0.0 ? 1.0 : 0.0)) : 0.4 * Smooth(1.5, 0.95, D);
			K = Mixed(K, Rgb(40, 35, 31), Black);
		}
		K.Made = C.Made;
		return K;
	}
	void Quad(const V3& A, const V3& B, const V3& C, const V3& D, const V3& N, const Tone& Ca, const Tone& Cb, const Tone& Cc, const Tone& Cd)
	{
		const V3 G = Cross(Sub(B, A), Sub(D, A)), G2 = Cross(Sub(C, B), Sub(D, B));
		const bool bTurn = (G.X + G2.X) * N.X + (G.Y + G2.Y) * N.Y + (G.Z + G2.Z) * N.Z < 0.0;
		const uint32_t I = W.Vert(A.X, A.Y, A.Z, N.X, N.Y, N.Z, Ca);
		W.Vert(B.X, B.Y, B.Z, N.X, N.Y, N.Z, Cb);
		W.Vert(C.X, C.Y, C.Z, N.X, N.Y, N.Z, Cc);
		W.Vert(D.X, D.Y, D.Z, N.X, N.Y, N.Z, Cd);
		if (bTurn)
		{
			W.Tri(I, I + 2, I + 1);
			W.Tri(I, I + 3, I + 2);
		}
		else
		{
			W.Tri(I, I + 1, I + 2);
			W.Tri(I, I + 2, I + 3);
		}
	}
	void Quad(const V3& A, const V3& B, const V3& C, const V3& D, const V3& N, const Tone& K) { Quad(A, B, C, D, N, K, K, K, K); }
	/** A stick from A to B, Wide along S and Thick along S x (B - A), its four long faces and its ends. */
	void Stick(const V3& A, const V3& B, const V3& S, double Wide, double Thick, const Tone& C)
	{
		const V3 D = Norm(Sub(B, A)), Sd = Norm(Sub(S, Times(D, S.X * D.X + S.Y * D.Y + S.Z * D.Z))), Td = Cross(Sd, D);
		const V3 P = Times(Sd, 0.5 * Wide), Q = Times(Td, 0.5 * Thick);
		const V3 O[4] = { Add(P, Q), Add(Times(P, -1.0), Q), Add(Times(P, -1.0), Times(Q, -1.0)), Add(P, Times(Q, -1.0)) };
		const V3 Ns[4] = { Td, Times(Sd, -1.0), Times(Td, -1.0), Sd };
		const Tone Ca = Worn(C, A, true), Cb = Worn(C, B, true);
		for (int K = 0; K < 4; ++K)
		{
			if (Lod == 2 && K == 2) continue;
			Quad(Add(A, O[K]), Add(A, O[(K + 1) % 4]), Add(B, O[(K + 1) % 4]), Add(B, O[K]), Ns[K], Ca, Ca, Cb, Cb);
		}
		if (Lod > 0) return;
		Quad(Add(A, O[0]), Add(A, O[1]), Add(A, O[2]), Add(A, O[3]), Times(D, -1.0), Ca);
		Quad(Add(B, O[0]), Add(B, O[1]), Add(B, O[2]), Add(B, O[3]), D, Cb);
	}
	/** A box laid on a wall: S0..S1 along it, Z0..Z1 up, O0..O1 out of it; no back. */
	void On(const Flank& F, double S0, double S1, double Z0, double Z1, double O0, double O1, const Tone& C)
	{
		const V3 Mid = F.At(0.5 * (S0 + S1), 0.5 * (Z0 + Z1), O1);
		const Tone K = Worn(C, Mid);
		const V3 Up{ 0.0, 0.0, 1.0 };
		Quad(F.At(S0, Z0, O1), F.At(S1, Z0, O1), F.At(S1, Z1, O1), F.At(S0, Z1, O1), F.Out, K);
		Quad(F.At(S0, Z1, O0), F.At(S1, Z1, O0), F.At(S1, Z1, O1), F.At(S0, Z1, O1), Up, K);
		Quad(F.At(S0, Z0, O0), F.At(S1, Z0, O0), F.At(S1, Z0, O1), F.At(S0, Z0, O1), Times(Up, -1.0), Varied(K, 0.7, 0.0));
		Quad(F.At(S0, Z0, O0), F.At(S0, Z0, O1), F.At(S0, Z1, O1), F.At(S0, Z1, O0), Times(F.T, -1.0), K);
		Quad(F.At(S1, Z0, O0), F.At(S1, Z0, O1), F.At(S1, Z1, O1), F.At(S1, Z1, O0), F.T, K);
	}
	/** The same on a wall that may be hurt: laid in lengths, those in the hurt left out. bUp: it stands. */
	void Strip(const Flank& F, double S0, double S1, double Z0, double Z1, double O0, double O1, const Tone& C, bool bUp)
	{
		const double Long = bUp ? Z1 - Z0 : S1 - S0;
		const int N = Harmed() ? std::max(1, static_cast<int>(Long / 0.6)) : 1;
		for (int K = 0; K < N; ++K)
		{
			const double Ta = static_cast<double>(K) / N, Tb = static_cast<double>(K + 1) / N;
			const double Sa = bUp ? S0 : Lerp(S0, S1, Ta), Sb = bUp ? S1 : Lerp(S0, S1, Tb), Za = bUp ? Lerp(Z0, Z1, Ta) : Z0, Zb = bUp ? Lerp(Z0, Z1, Tb) : Z1;
			if (!Gone(F.At(0.5 * (Sa + Sb), 0.5 * (Za + Zb)))) On(F, Sa, Sb, Za, Zb, O0, O1, C);
		}
	}

	// ------------------------------------------------------------------ walls

	/** What of [S0, S1] is left at height Z between the openings. */
	static void Between(const std::vector<Gap>& Cuts, double Z, double S0, double S1, std::vector<std::pair<double, double>>& Runs)
	{
		Runs.assign(1, { S0, S1 });
		for (const Gap& G : Cuts)
		{
			if (std::fabs(Z - G.Z) >= G.HZ) continue;
			std::vector<std::pair<double, double>> Rest;
			for (const auto& [A, B] : Runs)
			{
				if (G.S - G.HS > A) Rest.push_back({ A, std::min(B, G.S - G.HS) });
				if (G.S + G.HS < B) Rest.push_back({ std::max(A, G.S + G.HS), B });
			}
			Runs.swap(Rest);
		}
		Runs.erase(std::remove_if(Runs.begin(), Runs.end(), [](const std::pair<double, double>& P) { return P.second - P.first < 0.004; }), Runs.end());
	}

	/** The wall laid in rows of High from its foot up, each row in pieces about Long; Emit(row, Za, Zb, Sa, Sb) for every one
	 * that still hangs. bTrue: the rows' joints also run at the openings' heads and sills. */
	template <class EmitFn>
	void Rows(const Flank& F, double High, double Long, double Cell, bool bTrue, uint64_t Salt, EmitFn&& Emit)
	{
		std::vector<double> Zs;
		const double Head = F.Head();
		// (from afar the panes and doors are laid on a wall that runs through behind them)
		std::vector<Gap> Cuts = F.Gaps;
		if (Lod == 2) Cuts.erase(std::remove_if(Cuts.begin(), Cuts.end(), [](const Gap& G) { return G.What != Gap::Open; }), Cuts.end());
		for (double Z = F.Foot; Z < Head - 1e-6; Z += High) Zs.push_back(Z);
		Zs.push_back(Head);
		if (bTrue)
		{
			for (const Gap& G : Cuts)
				for (const double Z : { G.Z - G.HZ, G.Z + G.HZ })
					if (Z > F.Foot && Z < Head) Zs.push_back(Z);
			for (const auto& P : F.Top)
				if (P.second > F.Foot && P.second < Head) Zs.push_back(P.second);
			std::sort(Zs.begin(), Zs.end());
			Zs.erase(std::unique(Zs.begin(), Zs.end(), [](double A, double B) { return std::fabs(A - B) < 0.01; }), Zs.end());
		}
		Rng Rn(Key ^ Salt);
		std::vector<std::pair<double, double>> Runs;
		for (size_t Row = 0; Row + 1 < Zs.size(); ++Row)
		{
			const double Za = Zs[Row], Zb = Zs[Row + 1], Zm = 0.5 * (Za + Zb);
			double Lo = 0.0, Hi = 0.0;
			if (!F.Reach(Za + 1e-4, Lo, Hi)) continue;
			Between(Cuts, Zm, Lo, Hi, Runs);
			for (const auto& [A, B] : Runs)
				for (double S = A; S < B - 1e-6;)
				{
					double E = std::min(B, S + Long * Rn.Range(0.65, 1.35));
					if (B - E < 0.3 * Long) E = B;
					if (Harmed() && Near(F.At(0.5 * (S + E), Zm), 0.5 * (E - S)))
					{
						// (near the hurt by its cells: what hangs on together stays one piece, its broken end where it broke)
						const int N = std::max(1, static_cast<int>(std::ceil((E - S) / Cell)));
						double From = -1.0;
						for (int K = 0; K <= N; ++K)
						{
							const double Sa = Lerp(S, E, static_cast<double>(K) / N), Sm = Lerp(S, E, (K + 0.5) / N);
							const bool bHangs = K < N && !Gone(F.At(Sm, Zm));
							if (bHangs && From < 0.0) From = K == 0 ? Sa : Sa - Cell * Rn.Range(-0.3, 0.5);
							if (!bHangs && From >= 0.0)
							{
								Emit(Row, Za, Zb, std::max(S, From), K == N ? E : std::min(E, Sa + Cell * Rn.Range(-0.3, 0.5)));
								From = -1.0;
							}
						}
					}
					else Emit(Row, Za, Zb, S, E);
					S = E;
				}
		}
	}
	/** A flat piece of wall, clipped to the wall's sloping top. */
	void Piece(const Flank& F, double Za, double Zb, double Sa, double Sb, double Oa, double Ob, const V3& N, const Tone& Ca, const Tone& Cb)
	{
		double La = 0.0, Ha = 0.0, Lb = 0.0, Hb = 0.0;
		if (!F.Reach(Za + 1e-4, La, Ha)) return;
		if (!F.Reach(Zb - 1e-4, Lb, Hb)) Lb = Hb = 0.5 * (La + Ha);
		const double A0 = std::clamp(Sa, La, Ha), A1 = std::clamp(Sb, La, Ha), B0 = std::clamp(Sa, Lb, Hb), B1 = std::clamp(Sb, Lb, Hb);
		if (A1 - A0 < 0.002 && B1 - B0 < 0.002) return;
		Quad(F.At(A0, Za, Oa), F.At(A1, Za, Oa), F.At(B1, Zb, Ob), F.At(B0, Zb, Ob), N, Ca, Cb, Cb, Ca);
	}
	/** The paint of a board at P: some of it whole, some flaked to the gray wood, more where the rain gets at it. */
	Tone Coat(const V3& P, uint64_t Own) const
	{
		const double Off = Smooth(0.62 - 0.5 * Flaked, 0.92 - 0.5 * Flaked, 0.55 * Mottle(P.X + 0.9 * P.Y, P.Z, 1.5, Key ^ 0xF1A) + 0.27 * Mottle(P.X + 0.9 * P.Y, 2.4 * P.Z, 0.45, Key ^ 0xF1E) + 0.18 * Unit(Hash(Own, 0xF1B)));
		Tone C = Mixed(Paint, Bare, 0.85 * Off);
		C = Varied(C, 0.94 + 0.11 * Unit(Hash(Own, 0xF1C)), 0.02 * (Unit(Hash(Own, 0xF1D)) - 0.5));
		C.Made = Paint.Made;
		return Worn(C, P);
	}
	void Clad(const Flank& F)
	{
		const V3 Lean = Norm(Add(F.Out, V3{ 0.0, 0.0, 0.14 }));
		const Tone Dark = Rgb(58, 52, 46);
		if (Face_ == Lapped)
		{
			const double High = Lod == 0 ? 0.14 : Lod == 1 ? 0.42 : 1.3, Long = Lod == 0 ? 1.5 : Lod == 1 ? 2.2 : 3.6;
			Rows(F, High, Long, Lod == 0 ? 0.26 : Lod == 1 ? 0.5 : 0.8, Lod == 2, 0x1A9, [&](size_t Row, double Za, double Zb, double Sa, double Sb) {
				const uint64_t Own = Hash(Key ^ 0xB0A2D, Row, static_cast<uint64_t>(std::llround(Sa * 100.0 + 5000.0)) + (F.Out.X > 0.5 ? 100000 : F.Out.X < -0.5 ? 200000 : F.Out.Y > 0.5 ? 300000 : 0));
				const V3 Pa = F.At(Sa, Zb), Pb = F.At(Sb, Zb);
				if (Lod == 0 && Unit(Own) < 0.018)
				{
					// (a board off: the sheathing behind it)
					const Tone Back = Worn(Wearing(Varied(Bare, 0.62, 0.0), Paint.Made), Pa);
					Piece(F, Za, Zb, Sa, Sb, 0.0, 0.0, F.Out, Back, Back);
					return;
				}
				const Tone Ca = Coat(Pa, Own), Cb = Coat(Pb, Own);
				if (Lod > 0) return Piece(F, Za, Zb, Sa, Sb, 0.015, 0.015, F.Out, Ca, Cb);
				Piece(F, Za, Zb, Sa, Sb, 0.028, 0.008, Lean, Ca, Cb);
				double Lo = 0.0, Hi = 0.0;
				if (!F.Reach(Za + 1e-4, Lo, Hi)) return;
				const double A = std::max(Sa, Lo), B = std::min(Sb, Hi);
				if (B - A > 0.01) Quad(F.At(A, Za, 0.0), F.At(B, Za, 0.0), F.At(B, Za, 0.028), F.At(A, Za, 0.028), V3{ 0.0, 0.0, -1.0 }, Wearing(Mixed(Dark, Ca, 0.25), Paint.Made));
			});
			return;
		}
		if (Face_ == Upright || Face_ == Iron)
		{
			// (boards standing side by side, or sheets of iron: each from the foot to the roof, or as far as it is left)
			const double Wide = Face_ == Iron ? (Lod == 2 ? 2.2 : 0.8) : Lod == 0 ? 0.25 : Lod == 1 ? 0.75 : 2.2, Cell = Lod == 0 ? 0.3 : Lod == 1 ? 0.5 : 0.8;
			const double Sheet = Face_ == Iron ? 2.45 : 1e9;
			Rng Rn(Key ^ 0x5B0A);
			int Col = 0;
			for (double S = 0.0; S < F.Len - 1e-6; ++Col)
			{
				double E = std::min(F.Len, S + Wide * (Face_ == Iron ? 1.0 : Rn.Range(0.75, 1.25)));
				if (F.Len - E < 0.35 * Wide) E = F.Len;
				// (a board is sawn to an opening's edge; from afar the doors and panes are laid on a wall that runs through)
				if (Lod < 2)
					for (const Gap& G : F.Gaps)
						for (const double Side : { G.S - G.HS, G.S + G.HS })
							if (Side > S + 1e-3 && Side < E) E = Side;
				const double Sm = 0.5 * (S + E), Off = Lod == 0 ? Rn.Range(0.006, 0.026) : 0.012;
				std::vector<std::pair<double, double>> Ups{ { F.Foot + (Lod == 0 && Face_ == Upright ? Rn.Range(0.0, 0.07) : 0.0), 1e9 } };
				for (const Gap& G : F.Gaps)
				{
					if (std::fabs(Sm - G.S) >= G.HS || (Lod == 2 && G.What != Gap::Open)) continue;
					std::vector<std::pair<double, double>> Rest;
					for (const auto& [A, B] : Ups)
					{
						if (G.Z - G.HZ > A) Rest.push_back({ A, std::min(B, G.Z - G.HZ) });
						if (G.Z + G.HZ < B) Rest.push_back({ std::max(A, G.Z + G.HZ), B });
					}
					Ups.swap(Rest);
				}
				const uint64_t Own = Hash(Key ^ 0x0B0A2D, static_cast<uint64_t>(Col), static_cast<uint64_t>(std::llround(10.0 * (F.Out.X + 2.0) + 100.0 * (F.Out.Y + 2.0))));
				const bool bOff = Lod == 0 && Face_ == Upright && Unit(Hash(Own, 7)) < 0.022;
				auto Lay = [&](double Za, double Zb) {
					const double Ta = std::min(Zb, F.TopAt(S)), Tb = std::min(Zb, F.TopAt(E));
					if (std::max(Ta, Tb) - Za < 0.02) return;
					const double Gp = Lod == 0 && Face_ == Upright ? 0.006 : 0.0, Up = Lod == 0 ? 1.4 : Lod == 1 ? 2.6 : 4.0;
					if (Lod == 0 && Face_ == Upright)
						Quad(F.At(S, Za, -0.02), F.At(E, Za, -0.02), F.At(E, std::max(Za, Tb), -0.02), F.At(S, std::max(Za, Ta), -0.02), F.Out, Wearing(Dark, Paint.Made));
					if (bOff) return;
					// (in lengths, so that the mud at its foot and the soot round a hurt stay where they are)
					const int N = std::max(1, static_cast<int>(std::ceil((std::max(Ta, Tb) - Za) / Up)));
					for (int K = 0; K < N; ++K)
					{
						const double T0 = static_cast<double>(K) / N, T1 = static_cast<double>(K + 1) / N;
						const V3 P0 = F.At(S + Gp, Lerp(Za, std::max(Za, Ta), T0), Off), P1 = F.At(E - Gp, Lerp(Za, std::max(Za, Tb), T0), Off);
						const V3 P2 = F.At(E - Gp, Lerp(Za, std::max(Za, Tb), T1), Off), P3 = F.At(S + Gp, Lerp(Za, std::max(Za, Ta), T1), Off);
						const uint64_t Hs = Face_ == Iron ? Hash(Own, static_cast<uint64_t>(std::llround(Za * 10.0 + 900.0))) : Own;
						const Tone C0 = Coat(Times(Add(P0, P1), 0.5), Hs), C1 = Coat(Times(Add(P2, P3), 0.5), Hs);
						Quad(P0, P1, P2, P3, F.Out, C0, C0, C1, C1);
					}
				};
				for (const auto& [A, B] : Ups)
					for (double Za = A, Last = std::min(B, std::max(F.TopAt(S), F.TopAt(E))); Za < Last - 1e-6;)
					{
						const double Zb = std::min(Last, Za + Sheet);
						if (!Harmed()) Lay(Za, Zb);
						else
						{
							const int N = std::max(1, static_cast<int>(std::ceil((Zb - Za) / Cell)));
							double From = -1.0;
							for (int K = 0; K <= N; ++K)
							{
								const double Zk = Lerp(Za, Zb, static_cast<double>(K) / N);
								const bool bHangs = K < N && !Gone(F.At(Sm, Zk + 0.5 * (Zb - Za) / N));
								if (bHangs && From < 0.0) From = Zk;
								if (!bHangs && From >= 0.0)
								{
									Lay(From, K == N ? Zb : Zk + Cell * Rn.Range(-0.5, 0.5));
									From = -1.0;
								}
							}
						}
						Za = Zb;
					}
				S = E;
			}
			return;
		}
		// (brick and stone: flat, their joints are M_LandWall's; round a hurt by three courses)
		const double High = Harmed() && Lod < 2 ? 0.225 : 0.9;
		Rows(F, High, Lod == 2 ? 4.0 : 2.0, Lod == 0 ? 0.24 : 0.6, true, 0xB21C, [&](size_t Row, double Za, double Zb, double Sa, double Sb) {
			const uint64_t Own = Hash(Key ^ 0xB21C, Row / (High < 0.5 ? 4 : 1), static_cast<uint64_t>(std::llround(Sa / 2.0 + 500.0)));
			Piece(F, Za, Zb, Sa, Sb, 0.0, 0.0, F.Out, Worn(Varied(Paint, 0.95 + 0.1 * Unit(Own), 0.0), F.At(Sa, Zb)), Worn(Varied(Paint, 0.95 + 0.1 * Unit(Hash(Own, 1)), 0.0), F.At(Sb, Zb)));
			if (!Harmed() || Lod == 2 || !Near(F.At(0.5 * (Sa + Sb), Za), 0.5 * (Sb - Sa))) return;
			// (its torn edge: the bricks' own depth, open to the sky)
			const Tone Core = Worn(Wearing(Varied(Paint, 0.8 + 0.3 * Unit(Hash(Own, 2)), 0.0), LandField::OfRubble), F.At(Sa, Za));
			const double Zm = 0.5 * (Za + Zb), Sm = 0.5 * (Sa + Sb), Dp = -0.3;
			if (Gone(F.At(Sm, Zb + 0.12))) Quad(F.At(Sa, Zb, Dp), F.At(Sb, Zb, Dp), F.At(Sb, Zb, 0.0), F.At(Sa, Zb, 0.0), V3{ 0.0, 0.0, 1.0 }, Core);
			if (Gone(F.At(Sm, Za - 0.12))) Quad(F.At(Sa, Za, Dp), F.At(Sb, Za, Dp), F.At(Sb, Za, 0.0), F.At(Sa, Za, 0.0), V3{ 0.0, 0.0, -1.0 }, Varied(Core, 0.6, 0.0));
			if (Gone(F.At(Sa - 0.16, Zm))) Quad(F.At(Sa, Za, Dp), F.At(Sa, Za, 0.0), F.At(Sa, Zb, 0.0), F.At(Sa, Zb, Dp), Times(F.T, -1.0), Core);
			if (Gone(F.At(Sb + 0.16, Zm))) Quad(F.At(Sb, Za, Dp), F.At(Sb, Za, 0.0), F.At(Sb, Zb, 0.0), F.At(Sb, Zb, Dp), F.T, Core);
		});
	}
	/** The wall from inside, papered or plastered by the storey, for a building one can see into. */
	void Inside(const Flank& F, double Thick, double Floor2, bool bPlain, bool bDay = false)
	{
		static const Tone Papers[4] = { Rgb(150, 156, 132), Rgb(168, 146, 128), Rgb(164, 158, 138), Rgb(140, 150, 152) };
		const V3 In = Times(F.Out, -1.0);
		Rows(F, Lod == 0 ? 0.42 : 0.9, Lod == 0 ? 1.3 : 2.4, Lod == 0 ? 0.3 : 0.7, true, 0x1251DE, [&](size_t, double Za, double Zb, double Sa, double Sb) {
			const V3 P = F.At(0.5 * (Sa + Sb), 0.5 * (Za + Zb), -Thick);
			Tone C = bPlain ? Wearing(Varied(Bare, 0.62, 0.0), LandField::OfBoards) : Wearing(Papers[(Key + (P.Z > Floor2 ? 1 : 0) + (F.Out.X < 0.0 ? 2 : 0)) % 4], LandField::OfRender);
			// (its room's shade: darker away from the hurt that lets the day in)
			const Harm* H = nullptr;
			const double D = Harmed() ? Out(P, H) : 2.0;
			C = Varied(C, bDay ? 1.25 : Lerp(0.8, 0.45, Smooth(1.0, 2.6, D)), 0.0);
			const Tone K = Worn(C, P, true);
			Piece(F, Za, Zb, Sa, Sb, -Thick, -Thick, In, K, K);
		});
	}
	/** The frame laid bare where a wall is gone: studs, a few whole, most of them snapped; in a fire charred to a rake. */
	void Studs(const Flank& F, double Pitch0, double Wide, double Deep)
	{
		if (!Harmed()) return;
		Rng Rn(Key ^ 0x57D5 ^ static_cast<uint64_t>(std::llround(7.0 * F.Out.X + 31.0 * F.Out.Y + 64.0)));
		const Tone Wood = Wearing(Rgb(134, 116, 88), LandField::OfWood);
		for (double S = 0.1; S < F.Len; S += Pitch0 * (Lod == 2 ? 2.0 : 1.0))
		{
			const double Top = F.TopAt(S);
			double From = -1.0;
			for (double Z = F.Foot; Z <= Top + 0.2; Z += 0.2)
			{
				const V3 P = F.At(S, std::min(Z, Top));
				const bool bBare = Z <= Top && Gone(P);
				if (bBare && From < 0.0) From = Z;
				if (bBare || From < 0.0) continue;
				const Harm* H = nullptr;
				Out(F.At(S, 0.5 * (From + Z)), H);
				const double Lg = Z - From, U = Rn.Next(), Lean = Rn.Range(-0.05, 0.05);
				auto Post = [&](double Za, double Zb, double Slip) {
					if (Zb - Za < 0.12) return;
					V3 A = F.At(S, Za, -0.07), B = F.At(S + Slip, Zb, -0.07 + 0.5 * Slip);
					Stick(A, B, F.T, Wide * (Lod == 2 ? 2.0 : 1.0), Deep, H && H->bFire ? Mixed(Wood, Rgb(38, 33, 29), 0.9) : Wood);
				};
				if (H && H->bFire) Post(From - 0.1, From + Lg * (U < 0.45 ? 1.0 : Rn.Range(0.25, 0.85)), Lean);
				else if (U < 0.3) Post(From - 0.05, Z + 0.05, 0.0);
				else
				{
					Post(From - 0.05, From + Lg * Rn.Range(0.1, 0.5), 2.0 * Lean);
					Post(Z - Lg * Rn.Range(0.05, 0.35), Z + 0.05, 0.0);
				}
				From = -1.0;
			}
		}
	}

	// ------------------------------------------------------------------ what fills an opening

	void Glass_(const Flank& F, double S0, double S1, double Z0, double Z1, double Off, uint64_t Own, double Broken)
	{
		const double U = Unit(Hash(Own, 0x61A5));
		if (U < Broken)
		{
			// (a pane out: the room's dark, where nothing else is seen in it, and what glass still sits in the putty)
			if (!Harmed()) Quad(F.At(S0, Z0, Off - 0.02), F.At(S1, Z0, Off - 0.02), F.At(S1, Z1, Off - 0.02), F.At(S0, Z1, Off - 0.02), F.Out, Rgb(30, 28, 26));
			if (Lod > 0) return;
			const Tone Shard = Rgb(116, 126, 134);
			const double W1 = S1 - S0, H1 = Z1 - Z0, A = Unit(Hash(Own, 1)), B = Unit(Hash(Own, 2));
			Quad(F.At(S0, Z0, Off), F.At(S0 + (0.3 + 0.5 * A) * W1, Z0, Off), F.At(S0 + 0.12 * W1, Z0 + 0.3 * H1, Off), F.At(S0, Z0 + (0.4 + 0.5 * B) * H1, Off), F.Out, Shard);
			Quad(F.At(S1, Z1, Off), F.At(S1 - (0.2 + 0.4 * B) * W1, Z1, Off), F.At(S1 - 0.1 * W1, Z1 - 0.2 * H1, Off), F.At(S1, Z1 - (0.3 + 0.5 * A) * H1, Off), F.Out, Shard);
			return;
		}
		const Tone Low = Varied(Rgb(62, 70, 78), 0.9 + 0.3 * U, 0.0), High = Varied(Rgb(112, 124, 134), 0.85 + 0.3 * Unit(Hash(Own, 3)), 0.0);
		Quad(F.At(S0, Z0, Off), F.At(S1, Z0, Off), F.At(S1, Z1, Off), F.At(S0, Z1, Off), F.Out, Low, Low, High, High);
	}
	void Fill(const Flank& F, const Gap& G, uint64_t Own)
	{
		const V3 Mid = F.At(G.S, G.Z);
		const Harm* H = nullptr;
		const double D = Harmed() ? Out(Mid, H) : 9.0;
		const bool bBrick = Face_ == Bricks;
		const Tone Case = Wearing(bBrick ? Rgb(178, 170, 152) : Edge, LandField::OfWood), Dark = Rgb(34, 31, 28);
		const double S0 = G.S - G.HS, S1 = G.S + G.HS, Z0 = G.Z - G.HZ, Z1 = G.Z + G.HZ;
		if (D < 1.0) return;
		const bool bBurnt = H && H->bFire && D < 1.75;
		const double Broken = bBurnt ? 1.0 : D < 2.4 ? 0.85 : 0.3;
		if (Lod == 2)
		{
			if (G.What == Gap::Open)
			{
				if (!Harmed()) Quad(F.At(S0, Z0, -0.3), F.At(S1, Z0, -0.3), F.At(S1, Z1, -0.3), F.At(S0, Z1, -0.3), F.Out, Dark);
				return;
			}
			if (!bBrick && G.What != Gap::BarnDoor) Quad(F.At(S0 - 0.09, Z0 - 0.09, 0.03), F.At(S1 + 0.09, Z0 - 0.09, 0.03), F.At(S1 + 0.09, Z1 + 0.09, 0.03), F.At(S0 - 0.09, Z1 + 0.09, 0.03), F.Out, Worn(Case, Mid));
			const Tone C = G.What == Gap::Door ? Rgb(84, 66, 50) : G.What == Gap::BarnDoor || G.What == Gap::HayDoor ? Worn(Wearing(Varied(Paint, 0.76, 0.0), LandField::OfBoards), Mid) : G.What == Gap::Louvre ? Rgb(82, 78, 70) : Unit(Hash(Own, 4)) < Broken ? Rgb(40, 38, 36) : Rgb(86, 95, 103);
			Quad(F.At(S0, Z0, 0.045), F.At(S1, Z0, 0.045), F.At(S1, Z1, 0.045), F.At(S0, Z1, 0.045), F.Out, C);
			return;
		}
		// its sides: a brick wall's own depth, a frame wall's casing
		const double In = bBrick ? -0.16 : -0.07, Rim = bBrick ? 0.0 : 0.028;
		if (bBrick || G.What == Gap::Open)
		{
			const Tone Side = Worn(Varied(bBrick ? Paint : Wearing(Bare, LandField::OfWood), 0.7, 0.0), Mid);
			const double Back = G.What == Gap::Open ? -0.14 : In;
			Quad(F.At(S0, Z0, Back), F.At(S0, Z0, 0.0), F.At(S0, Z1, 0.0), F.At(S0, Z1, Back), F.T, Side);
			Quad(F.At(S1, Z0, Back), F.At(S1, Z0, 0.0), F.At(S1, Z1, 0.0), F.At(S1, Z1, Back), Times(F.T, -1.0), Side);
			Quad(F.At(S0, Z1, Back), F.At(S1, Z1, Back), F.At(S1, Z1, 0.0), F.At(S0, Z1, 0.0), V3{ 0.0, 0.0, -1.0 }, Varied(Side, 0.7, 0.0));
		}
		if (G.What == Gap::Open) return;
		if (!bBrick)
		{
			const double Wd = G.What == Gap::BarnDoor ? 0.16 : 0.1;
			On(F, S0 - Wd, S0, Z0, Z1, In, Rim + 0.02, Case);
			On(F, S1, S1 + Wd, Z0, Z1, In, Rim + 0.02, Case);
			On(F, S0 - Wd - 0.03, S1 + Wd + 0.03, Z1, Z1 + Wd + 0.02, In, Rim + 0.035, Case);
		}
		else
		{
			// (a stone lintel and sill, the sash's own frame in the brick)
			const Tone Stone = Wearing(Rgb(168, 160, 142), LandField::OfSlabs);
			On(F, S0 - 0.12, S1 + 0.12, Z1, Z1 + 0.2, -0.02, 0.025, Stone);
			On(F, S0, S0 + 0.06, Z0, Z1, In, In + 0.04, Case);
			On(F, S1 - 0.06, S1, Z0, Z1, In, In + 0.04, Case);
		}
		if (G.What != Gap::Door && G.What != Gap::BarnDoor)
			On(F, S0 - 0.13, S1 + 0.13, Z0 - 0.06, Z0, In, Rim + 0.06, bBrick ? Wearing(Rgb(168, 160, 142), LandField::OfSlabs) : Case);
		const double Gl = In + 0.01;
		switch (G.What)
		{
		case Gap::Sash:
		case Gap::Tall:
		{
			const int Up = G.What == Gap::Tall ? 5 : 2, Across = 2;
			for (int I = 0; I < Up; ++I)
				for (int J = 0; J < Across; ++J)
				{
					const double Sa = Lerp(S0, S1, static_cast<double>(J) / Across), Sb = Lerp(S0, S1, static_cast<double>(J + 1) / Across), Za = Lerp(Z0, Z1, static_cast<double>(I) / Up), Zb = Lerp(Z0, Z1, static_cast<double>(I + 1) / Up);
					Glass_(F, Sa, Sb, Za, Zb, Gl, Hash(Own, static_cast<uint64_t>(I * 7 + J)), Broken);
				}
			if (bBurnt) break;
			for (int I = 1; I < Up; ++I)
			{
				const double Z = Lerp(Z0, Z1, static_cast<double>(I) / Up);
				On(F, S0, S1, Z - 0.022, Z + 0.022, Gl, Gl + 0.03, Case);
			}
			if (Lod == 0) On(F, G.S - 0.014, G.S + 0.014, Z0, Z1, Gl, Gl + 0.02, Case);
			// (a curtain in one of three, or a board nailed over)
			if (Lod == 0 && !Harmed() && Unit(Hash(Own, 5)) < 0.12)
				for (int K = 0; K < 3; ++K)
				{
					const double Z = Lerp(Z0, Z1, (K + 0.4) / 3.0), Tl = 0.1 * (Unit(Hash(Own, 6, K)) - 0.5);
					Stick(F.At(S0 - 0.12, Z - Tl, 0.07), F.At(S1 + 0.12, Z + Tl, 0.07), V3{ 0.0, 0.0, 1.0 }, 0.17, 0.02, Wearing(Bare, LandField::OfWood));
				}
			break;
		}
		case Gap::Shop:
			for (int J = 0; J < 2; ++J) Glass_(F, Lerp(S0, S1, 0.5 * J), Lerp(S0, S1, 0.5 * (J + 1)), Z0, Z1, Gl, Hash(Own, static_cast<uint64_t>(J)), std::min(1.0, Broken + 0.25));
			On(F, G.S - 0.03, G.S + 0.03, Z0, Z1, Gl, Gl + 0.05, Case);
			break;
		case Gap::Door:
		{
			const Tone Leaf = Wearing(Unit(Hash(Own, 8)) < 0.5 ? Rgb(92, 72, 54) : Rgb(74, 82, 70), LandField::OfWood);
			if (Harmed() && D < 2.6) break; // (blown in: the way into the house stands open)
			Quad(F.At(S0, Z0, Gl), F.At(S1, Z0, Gl), F.At(S1, Z1, Gl), F.At(S0, Z1, Gl), F.Out, Worn(Leaf, Mid));
			if (Lod == 0)
				for (int I = 0; I < 2; ++I)
					for (int J = 0; J < 2; ++J)
					{
						const double Sa = Lerp(S0, S1, 0.12 + 0.42 * J), Sb = Sa + 0.34 * (S1 - S0), Za = Lerp(Z0, Z1, I == 0 ? 0.08 : 0.5), Zb = Lerp(Z0, Z1, I == 0 ? 0.42 : 0.93);
						if (I == 1 && Unit(Hash(Own, 9)) < 0.6) Glass_(F, Sa, Sb, Za, Zb, Gl + 0.004, Hash(Own, 10u + static_cast<uint64_t>(J)), 0.5);
						else On(F, Sa, Sb, Za, Zb, Gl, Gl + 0.014, Varied(Leaf, 0.86, 0.0));
					}
			break;
		}
		case Gap::BarnDoor:
		case Gap::HayDoor:
		{
			const Tone Leaf = Wearing(Varied(Paint, 0.84, 0.0), LandField::OfBoards);
			const int N = Lod == 0 ? std::max(2, static_cast<int>((S1 - S0) / 0.26)) : 2;
			for (int K = 0; K < N; ++K)
			{
				const double Sa = Lerp(S0, S1, static_cast<double>(K) / N), Sb = Lerp(S0, S1, static_cast<double>(K + 1) / N) - (Lod == 0 ? 0.012 : 0.0), O = Gl + 0.012 * Unit(Hash(Own, 20, K));
				const Tone C = Coat(F.At(0.5 * (Sa + Sb), G.Z), Hash(Own, 21, K));
				Quad(F.At(Sa, Z0, O), F.At(Sb, Z0, O), F.At(Sb, Z1, O), F.At(Sa, Z1, O), F.Out, Wearing(Varied(Mixed(C, Leaf, 0.4), 0.9, 0.0), LandField::OfBoards));
			}
			if (Lod == 0) Quad(F.At(S0, Z0, Gl - 0.02), F.At(S1, Z0, Gl - 0.02), F.At(S1, Z1, Gl - 0.02), F.At(S0, Z1, Gl - 0.02), F.Out, Dark);
			// (each leaf's rails and its brace)
			for (int L = 0; L < 2; ++L)
			{
				const double Sa = Lerp(S0, S1, 0.5 * L) + 0.05, Sb = Lerp(S0, S1, 0.5 * (L + 1)) - 0.05;
				for (const double Z : { Z0 + 0.12, Z1 - 0.2 }) On(F, Sa, Sb, Z, Z + 0.15, Gl, Gl + 0.05, Case);
				Stick(F.At(L ? Sa : Sb, Z0 + 0.25, Gl + 0.04), F.At(L ? Sb : Sa, Z1 - 0.2, Gl + 0.04), F.T, 0.14, 0.03, Worn(Case, Mid));
			}
			break;
		}
		case Gap::Louvre:
		{
			Quad(F.At(S0, Z0, Gl - 0.03), F.At(S1, Z0, Gl - 0.03), F.At(S1, Z1, Gl - 0.03), F.At(S0, Z1, Gl - 0.03), F.Out, Dark);
			const int N = Lod == 0 ? 8 : 4;
			for (int K = 0; K < N; ++K)
			{
				const double Z = Lerp(Z0, Z1, (K + 0.2) / N), Hz = 0.6 * (Z1 - Z0) / N;
				Quad(F.At(S0, Z, Gl + 0.04), F.At(S1, Z, Gl + 0.04), F.At(S1, Z + Hz, Gl - 0.02), F.At(S0, Z + Hz, Gl - 0.02), Norm(Add(F.Out, V3{ 0.0, 0.0, 0.8 })), Worn(Case, Mid));
			}
			break;
		}
		default: break;
		}
	}
	/** Splinters and small holes where rifles and splinters have struck a wall. */
	void Pocks(const Flank& F, int N)
	{
		if (Lod > 0) return;
		Rng Rn(Key ^ 0x90C5 ^ static_cast<uint64_t>(std::llround(5.0 * F.Out.X + 17.0 * F.Out.Y + 40.0)));
		// (they come in bursts, across the wall at a man's height)
		double S = Rn.Range(0.5, F.Len - 0.5), Z = Rn.Range(F.Foot + 0.5, F.Foot + 2.2);
		for (int K = 0; K < N; ++K)
		{
			if (K % 6 == 0)
			{
				S = Rn.Range(0.5, F.Len - 0.5);
				Z = Rn.Range(F.Foot + 0.5, F.Foot + 2.4);
			}
			S += Rn.Range(0.12, 0.45);
			const double Zk = Z + Rn.Range(-0.15, 0.15), R0 = Rn.Range(0.022, 0.05);
			bool bFree = S < F.Len - 0.2 && Zk < F.TopAt(S) - 0.2;
			for (const Gap& G : F.Gaps)
				if (std::fabs(S - G.S) < G.HS + 0.15 && std::fabs(Zk - G.Z) < G.HZ + 0.15) bFree = false;
			if (!bFree || Gone(F.At(S, Zk))) continue;
			const double O = 0.031;
			const Tone Raw = Face_ == Bricks ? Wearing(Varied(Paint, 1.25, 0.0), LandField::OfRubble) : Wearing(Rgb(158, 134, 98), LandField::OfWood);
			Quad(F.At(S - 2.6 * R0, Zk - 0.2 * R0, O), F.At(S + 0.3 * R0, Zk - 1.1 * R0, O), F.At(S + 2.4 * R0, Zk + 0.3 * R0, O), F.At(S - 0.2 * R0, Zk + 1.1 * R0, O), F.Out, Raw);
			Quad(F.At(S - R0, Zk, O + 0.002), F.At(S, Zk - 0.7 * R0, O + 0.002), F.At(S + R0, Zk, O + 0.002), F.At(S, Zk + 0.7 * R0, O + 0.002), F.Out, Rgb(30, 27, 24));
		}
	}
	/** A wall whole: its cladding, what fills it, its frame where it is torn, its inner face if one can see in. */
	void Wall(const Flank& F, bool bSeen, double Floor2 = 3.0, bool bPlain = false)
	{
		Clad(F);
		for (size_t K = 0; K < F.Gaps.size(); ++K) Fill(F, F.Gaps[K], Hash(Key ^ 0x9A9, K, static_cast<uint64_t>(std::llround(3.0 * F.Out.X + 11.0 * F.Out.Y + 32.0))));
		if (Face_ != Bricks) Studs(F, 0.42, 0.05, 0.1);
		if (bSeen) Inside(F, Face_ == Bricks ? 0.3 : 0.13, Floor2, bPlain);
		Pocks(F, 14);
	}

	// ------------------------------------------------------------------ roofs

	void Roof(const Pitch& P, bool bTin, bool bFrame = true)
	{
		const V3 N = P.N(), Down = Times(P.Up, -1.0);
		const double Cell = Lod == 0 ? 0.3 : Lod == 1 ? 0.55 : 0.9;
		Rng Rn(Key ^ 0x200F ^ static_cast<uint64_t>(std::llround(100.0 * (P.E.X + P.E.Y + P.E.Z) + 50000.0)));
		const Tone Under = Wearing(Rgb(66, 58, 50), LandField::OfBoards);
		auto Lay = [&](double U0, double U1, double V0, double V1, double O0, double O1, const Tone& C, bool bButt) {
			const Tone Ca = Worn(C, P.At(U0, V0), true), Cb = Worn(C, P.At(U1, V0), true);
			Quad(P.At(U0, V0, O0), P.At(U1, V0, O0), P.At(U1, V1, O1), P.At(U0, V1, O1), N, Ca, Cb, Cb, Ca);
			if (bButt) Quad(P.At(U0, V0, O0 - 0.022), P.At(U1, V0, O0 - 0.022), P.At(U1, V0, O0), P.At(U0, V0, O0), Down, Varied(Ca, 0.55, 0.0));
		};
		if (bTin)
		{
			// (sheets from the ridge to the eave, a seam at every joint, the zinc dull and the rust running down from the nails)
			const double Wide = Lod == 2 ? 2.4 : 0.66;
			for (double U = 0.0; U < P.Len - 1e-6;)
			{
				double E = std::min(P.Len, U + Wide);
				if (P.Len - E < 0.3 * Wide) E = P.Len;
				const double Lit = Rn.Range(0.86, 1.1), Rust = Smooth(0.5, 1.0, Rn.Next());
				const int M = std::max(1, static_cast<int>(std::ceil(P.Run / (Harmed() ? Cell : Lod == 0 ? 0.9 : 2.0))));
				for (int K = 0; K < M; ++K)
				{
					const double V0 = P.Run * K / M, V1 = P.Run * (K + 1) / M;
					if (Gone(P.At(0.5 * (U + E), 0.5 * (V0 + V1)))) continue;
					const double Rs = Clamp01(Rust * (0.4 + 0.9 * Mottle(U, V0, 1.1, Key ^ 0x2057)));
					Tone C = Varied(Mixed(Rgb(116, 117, 114), Rgb(112, 78, 56), 0.75 * Rs), Lit, 0.0);
					Lay(U, E, V0, V1, 0.0, 0.0, C, false);
					if (Lod == 0) Quad(P.At(E - 0.02, V0, 0.0), P.At(E - 0.02, V1, 0.0), P.At(E, V1, 0.035), P.At(E, V0, 0.035), Norm(Sub(N, P.Along)), Varied(C, 0.8, 0.0));
				}
				U = E;
			}
		}
		else
		{
			const double Row = Lod == 0 ? 0.2 : Lod == 1 ? 0.62 : 1.9, Long = Lod == 0 ? 0.75 : Lod == 1 ? 1.6 : 3.4;
			const Tone Wood = Wearing(Cover, Lod == 0 ? LandField::OfWood : LandField::OfSlate);
			int I = 0;
			for (double V = 0.0; V < P.Run - 1e-6; V += Row, ++I)
			{
				const double Ve = std::min(P.Run, V + Row);
				for (double U = 0.0; U < P.Len - 1e-6;)
				{
					double E = std::min(P.Len, U + Long * Rn.Range(0.6, 1.4));
					if (P.Len - E < 0.3 * Long) E = P.Len;
					const double Lit = Rn.Range(0.8, 1.16), Moss = 0.35 * Smooth(0.55, 0.9, Mottle(U, V, 1.6, Key ^ 0x3055));
					const Tone C = Wearing(Varied(Mixed(Wood, Rgb(84, 86, 62), Moss), Lit, 0.03 * (Lit - 1.0)), Wood.Made);
					const bool bOff = Lod == 0 && Rn.Next() < 0.025;
					const int M = Harmed() && Near(P.At(0.5 * (U + E), V), 0.5 * (E - U)) ? std::max(1, static_cast<int>(std::ceil((E - U) / Cell))) : 1;
					double From = -1.0;
					for (int K = 0; K <= M; ++K)
					{
						const double Uk = Lerp(U, E, static_cast<double>(K) / M);
						const bool bHangs = K < M && !Gone(P.At(Lerp(U, E, (K + 0.5) / M), 0.5 * (V + Ve)));
						if (bHangs && From < 0.0) From = Uk;
						if (bHangs || From < 0.0) continue;
						if (bOff) Lay(From, Uk, V, Ve, -0.01, -0.01, Wearing(Varied(Wood, 0.6, 0.0), Wood.Made), false);
						else Lay(From, Uk, V, Ve, Lod == 0 ? 0.03 : 0.012, Lod == 0 ? 0.008 : 0.012, C, Lod == 0);
						From = -1.0;
					}
					U = E;
				}
			}
		}
		// its underside, by the same cells where it is torn
		{
			const int Nu = Harmed() ? std::max(1, static_cast<int>(P.Len / (Lod == 0 ? 0.7 : 1.4))) : 1, Nv = Harmed() ? std::max(1, static_cast<int>(P.Run / (Lod == 0 ? 0.7 : 1.4))) : 1;
			for (int I = 0; I < Nu; ++I)
				for (int J = 0; J < Nv; ++J)
				{
					const double U0 = P.Len * I / Nu, U1 = P.Len * (I + 1) / Nu, V0 = P.Run * J / Nv, V1 = P.Run * (J + 1) / Nv;
					if (Gone(P.At(0.5 * (U0 + U1), 0.5 * (V0 + V1)))) continue;
					Quad(P.At(U0, V0, -0.05), P.At(U1, V0, -0.05), P.At(U1, V1, -0.05), P.At(U0, V1, -0.05), Times(N, -1.0), Worn(Under, P.At(0.5 * (U0 + U1), 0.5 * (V0 + V1)), true));
				}
		}
		if (!Harmed() || !bFrame) return;
		// the rafters where the covering is gone
		const Tone Wood = Wearing(Rgb(128, 110, 84), LandField::OfWood);
		for (double U = 0.3; U < P.Len; U += Lod == 2 ? 1.2 : 0.6)
		{
			double From = -1.0;
			for (double V = 0.0; V <= P.Run + 0.25; V += 0.25)
			{
				const bool bBare = V <= P.Run && Gone(P.At(U, V));
				if (bBare && From < 0.0) From = V;
				if (bBare || From < 0.0) continue;
				const Harm* H = nullptr;
				Out(P.At(U, 0.5 * (From + V)), H);
				const double Lg = V - From, X = Rn.Next();
				const Tone C = H && H->bFire ? Mixed(Wood, Rgb(38, 33, 29), 0.9) : Wood;
				auto Beam_ = [&](double V0, double V1, double Sag) {
					if (V1 - V0 > 0.15) Stick(P.At(U, V0, -0.09), P.At(U, std::min(V1, P.Run), -0.09 - Sag), P.Along, 0.055 * (Lod == 2 ? 2.0 : 1.0), 0.14, C);
				};
				if (H && H->bFire)
				{
					if (X < 0.3) Beam_(From - 0.2, V + 0.1, 0.0);
					else if (X < 0.75) Beam_(From - 0.2, From + Lg * Rn.Range(0.1, 0.5), 0.12);
				}
				else if (X < 0.45) Beam_(From - 0.2, V + 0.2, 0.0);
				else
				{
					Beam_(From - 0.2, From + Lg * Rn.Range(0.1, 0.5), 0.2 * Rn.Next());
					Beam_(V - Lg * Rn.Range(0.05, 0.35), V + 0.2, 0.0);
				}
				From = -1.0;
			}
		}
	}
	/** A board along a roof's edge from A to B, in lengths where the building is hurt. */
	void Trim_(const V3& A, const V3& B, const V3& S, double Wide, double Thick, const Tone& C)
	{
		const int N = Harmed() ? 8 : 1;
		for (int K = 0; K < N; ++K)
		{
			const V3 P = Add(A, Times(Sub(B, A), static_cast<double>(K) / N)), Q = Add(A, Times(Sub(B, A), static_cast<double>(K + 1) / N));
			if (!Gone(Times(Add(P, Q), 0.5))) Stick(P, Q, S, Wide, Thick, C);
		}
	}
	/** A floor, or a flat roof (Laid its own cover): its boards above, the plaster of the ceiling under it, its joists where
	 * it is torn. */
	void Floor(double X0, double X1, double Y0, double Y1, double Z, bool bUpper, const Tone& Laid = Wearing(Rgb(104, 88, 68), LandField::OfBeam))
	{
		const double C0 = Lod == 0 ? 0.75 : 1.5;
		const int Nx = std::max(1, static_cast<int>((X1 - X0) / C0)), Ny = std::max(1, static_cast<int>((Y1 - Y0) / C0));
		const Tone Up = Laid, Down = Face_ == Upright ? Wearing(Varied(Bare, 0.8, 0.0), LandField::OfBeam) : Wearing(Rgb(128, 122, 110), LandField::OfRender);
		if (!bUpper) Z += 0.03; // (clear of the footing's own top)
		for (int I = 0; I < Nx; ++I)
			for (int J = 0; J < Ny; ++J)
			{
				const double Xa = Lerp(X0, X1, static_cast<double>(I) / Nx), Xb = Lerp(X0, X1, static_cast<double>(I + 1) / Nx), Ya = Lerp(Y0, Y1, static_cast<double>(J) / Ny), Yb = Lerp(Y0, Y1, static_cast<double>(J + 1) / Ny);
				const V3 M{ 0.5 * (Xa + Xb), 0.5 * (Ya + Yb), Z };
				if (bUpper && Gone(M)) continue;
				const Harm* H = nullptr;
				const double D = Harmed() ? Out(M, H) : 2.0, Lit = Lerp(0.95, 0.5, Smooth(1.0, 2.6, D)) * (0.88 + 0.24 * Unit(Hash(Key ^ 0xF100, I * 64 + J)));
				Quad({ Xa, Ya, Z }, { Xb, Ya, Z }, { Xb, Yb, Z }, { Xa, Yb, Z }, { 0.0, 0.0, 1.0 }, Worn(Varied(Up, Lit, 0.0), M, true));
				if (bUpper) Quad({ Xa, Ya, Z - 0.2 }, { Xb, Ya, Z - 0.2 }, { Xb, Yb, Z - 0.2 }, { Xa, Yb, Z - 0.2 }, { 0.0, 0.0, -1.0 }, Worn(Varied(Down, 0.8 * Lit, 0.0), M, true));
			}
		if (!bUpper || !Harmed() || Lod == 2) return;
		// (its joists out into the hole)
		Rng Rn(Key ^ 0x3015);
		for (double X = X0 + 0.3; X < X1; X += 0.45)
		{
			double From = -1.0;
			for (double Y = Y0; Y <= Y1 + 0.25; Y += 0.25)
			{
				const bool bBare = Y <= Y1 && Gone({ X, Y, Z });
				if (bBare && From < 0.0) From = Y;
				if (bBare || From < 0.0) continue;
				if (Rn.Next() < 0.7) Stick({ X, From - 0.2, Z - 0.1 }, { X, From + (Y - From) * Rn.Range(0.15, 0.7), Z - 0.1 - 0.35 * Rn.Next() }, { 1.0, 0.0, 0.0 }, 0.05, 0.18, Wearing(Rgb(122, 104, 78), LandField::OfWood));
				From = -1.0;
			}
		}
	}
	/** A brick stack from Z0 to Z1, its corbelled head, or its broken one. */
	void Chimney(double X, double Y, double Z0, double Z1, double HX, double HY, bool bBroken)
	{
		const Tone Bk = Wearing(Rgb(122, 76, 60), LandField::OfBrick);
		Flank F;
		F.Foot = Z0;
		const double Head = bBroken ? Z1 - 0.7 : Z1;
		const V3 Cs[4] = { { X - HX, Y - HY, 0.0 }, { X + HX, Y - HY, 0.0 }, { X + HX, Y + HY, 0.0 }, { X - HX, Y + HY, 0.0 } };
		for (int K = 0; K < 4; ++K)
		{
			const V3 A = Cs[K], B = Cs[(K + 1) % 4], T = Norm(Sub(B, A)), O{ T.Y, -T.X, 0.0 };
			const double L = std::hypot(B.X - A.X, B.Y - A.Y);
			const int N = std::max(1, static_cast<int>((Head - Z0) / 1.6));
			for (int I = 0; I < N; ++I)
			{
				const double Za = Lerp(Z0, Head, static_cast<double>(I) / N), Zb = Lerp(Z0, Head, static_cast<double>(I + 1) / N);
				const Tone Ca = Mixed(Bk, Rgb(48, 43, 40), 0.55 * Smooth(Z1 - 1.6, Z1, Za) + 0.1), Cb = Mixed(Bk, Rgb(48, 43, 40), 0.55 * Smooth(Z1 - 1.6, Z1, Zb) + 0.1);
				Quad({ A.X, A.Y, Za }, { B.X, B.Y, Za }, { B.X, B.Y, Zb }, { A.X, A.Y, Zb }, O, Wearing(Ca, Bk.Made), Wearing(Ca, Bk.Made), Wearing(Cb, Bk.Made), Wearing(Cb, Bk.Made));
			}
			(void)L;
		}
		Quad({ X - HX, Y - HY, Head }, { X + HX, Y - HY, Head }, { X + HX, Y + HY, Head }, { X - HX, Y + HY, Head }, { 0.0, 0.0, 1.0 }, Rgb(40, 36, 34));
		if (Lod == 2) return;
		if (!bBroken)
		{
			for (int K = 0; K < 2; ++K) W.Box(X, Y, Head - 0.3 + 0.16 * K, HX + 0.05 + 0.04 * K, HY + 0.05 + 0.04 * K, 0.08, 0.0, Wearing(Varied(Bk, 0.72, 0.0), Bk.Made), true);
			return;
		}
		Rng Rn(Key ^ 0xC419);
		for (int K = 0; K < 26; ++K)
			W.Box(X + Rn.Range(-1.0, 1.0) * (HX - 0.05), Y + Rn.Range(-1.0, 1.0) * (HY - 0.05), Head + Rn.Range(0.0, 0.32), 0.11, 0.05, 0.035, Rn.Next() < 0.5 ? 0.0 : 1.57, Wearing(Varied(Bk, Rn.Range(0.6, 1.1), 0.0), LandField::OfRubble));
	}
	/** What came down: boards, laths, shingles and bricks lying about below the hurts; round a fire charred timbers. (A
	 * thing of its own, RaiseWreck: in the house's model it would hang in the air where the ground falls away.) */
	void Fallen(int N, double Spread)
	{
		Rng Rn(Key ^ 0xFA11E);
		if (Lod == 2) N /= 6;
		else if (Lod == 1) N /= 2;
		for (const Harm& H : Hurt)
			for (int K = 0; K < N; ++K)
			{
				const double A = Rn.Range(0.0, 2.0 * Pi), D = Spread * std::sqrt(Rn.Next()), X = H.C.X + (H.RX + D) * std::cos(A) * 0.8, Y = H.C.Y + (H.RY + D) * std::sin(A) * 0.8;
				const double Yaw = Rn.Range(0.0, 2.0 * Pi), Lg = 0.5 * Rn.Range(0.5, H.bFire ? 3.2 : 2.2) * (Lod == 2 ? 1.6 : 1.0), Z = 0.03 + 0.4 * Rn.Next() * Rn.Next() * Smooth(Spread, 0.0, D), Tip = Rn.Range(-0.12, 0.12) * Lg;
				const double U = Rn.Next();
				const V3 Ax{ std::cos(Yaw), std::sin(Yaw), 0.0 }, Sd{ -Ax.Y, Ax.X, 0.0 };
				Tone C = Wearing(U < 0.45 ? Varied(Paint, Rn.Range(0.75, 1.0), 0.0) : Varied(Bare, Rn.Range(0.7, 1.1), 0.0), LandField::OfWood);
				if (Face_ == Bricks && U < 0.7)
				{
					W.Box(X, Y, 0.04 + 0.5 * Z, 0.11, 0.055, 0.04, Yaw, Wearing(Varied(Paint, Rn.Range(0.7, 1.15), 0.0), LandField::OfRubble));
					continue;
				}
				if (H.bFire && Rn.Next() < 0.75) C = Wearing(Varied(Rgb(42, 37, 33), Rn.Range(0.8, 1.4), 0.0), LandField::OfChar);
				const double Wd = U < 0.45 ? 0.13 : Rn.Range(0.05, 0.16) * (H.bFire ? 1.4 : 1.0);
				const V3 M{ X, Y, Z + std::fabs(Tip) };
				Stick(Add(M, V3{ -Lg * Ax.X, -Lg * Ax.Y, -Tip }), Add(M, V3{ Lg * Ax.X, Lg * Ax.Y, Tip }), Sd, Wd * (Lod == 2 ? 2.0 : 1.0), H.bFire ? 0.09 : 0.025, C);
			}
	}

	Writer& W;
	int Lod;
	uint64_t Key;
	std::vector<Harm> Hurt;
};

/** Four walls about a floor X0..X1 by Y0..Y1: the front (-y), the right (+x), the back, the left. Under a ridge higher than
 * the eaves two of them are gables: left and right where it runs along x (bAlong), else front and back. */
std::array<Flank, 4> FourWalls(double X0, double X1, double Y0, double Y1, double Foot, double Eave, double Ridge, bool bAlong)
{
	std::array<Flank, 4> F;
	const V3 As[4] = { { X0, Y0, 0.0 }, { X1, Y0, 0.0 }, { X1, Y1, 0.0 }, { X0, Y1, 0.0 } }, Ts[4] = { { 1.0, 0.0, 0.0 }, { 0.0, 1.0, 0.0 }, { -1.0, 0.0, 0.0 }, { 0.0, -1.0, 0.0 } };
	for (int K = 0; K < 4; ++K)
	{
		Flank& Of = F[static_cast<size_t>(K)];
		Of.A = As[K];
		Of.T = Ts[K];
		Of.Out = { Ts[K].Y, -Ts[K].X, 0.0 };
		Of.Len = K % 2 ? Y1 - Y0 : X1 - X0;
		Of.Foot = Foot;
		if ((K % 2 == 1) == bAlong && Ridge > Eave) Of.Top = { { 0.0, Eave }, { 0.5 * Of.Len, Ridge }, { Of.Len, Eave } };
		else Of.Top = { { 0.0, Eave }, { Of.Len, Eave } };
	}
	return F;
}

/** A gable roof over those walls, Over past the eaves and End past the gables, with its boards along the edges. */
void GableRoof(Carpenter& C, double X0, double X1, double Y0, double Y1, double Eave, double Ridge, double Over, double End, bool bAlong, bool bTin, const Tone& Board)
{
	const double Half = 0.5 * (bAlong ? Y1 - Y0 : X1 - X0), Slope = (Ridge - Eave) / Half, Run = Half + Over, Low = Eave - Over * Slope + 0.03;
	const double MX = 0.5 * (X0 + X1), MY = 0.5 * (Y0 + Y1), Len = (bAlong ? X1 - X0 : Y1 - Y0) + 2.0 * End;
	for (const double S : { -1.0, 1.0 })
	{
		Pitch P;
		P.E = bAlong ? V3{ X0 - End, MY + S * Run, Low } : V3{ MX + S * Run, Y0 - End, Low };
		P.Along = bAlong ? V3{ 1.0, 0.0, 0.0 } : V3{ 0.0, 1.0, 0.0 };
		P.Up = Norm(bAlong ? V3{ 0.0, -S, Slope } : V3{ -S, 0.0, Slope });
		P.Len = Len;
		P.Run = std::hypot(Run, Run * Slope);
		C.Roof(P, bTin);
		if (C.Lod == 2) continue;
		C.Trim_(P.At(0.0, 0.0, -0.1), P.At(Len, 0.0, -0.1), V3{ 0.0, 0.0, 1.0 }, 0.17, 0.03, Board);
		for (const double U : { 0.0, Len }) C.Trim_(P.At(U, 0.0, -0.09), P.At(U, P.Run, -0.09), P.N(), 0.18, 0.035, Board);
		// (its ridge: a board a side, or the tin's roll)
		C.Trim_(P.At(0.0, P.Run - 0.09, 0.045), P.At(Len, P.Run - 0.09, 0.045), P.Up, 0.2, 0.03, bTin ? Varied(Rgb(116, 117, 114), 0.9, 0.0) : Wearing(Varied(C.Cover, 0.92, 0.0), LandField::OfWood));
	}
}

/** The boards at a frame building's corners and under its eaves. */
void Corners(Carpenter& C, const std::array<Flank, 4>& Fs, double Eave)
{
	if (C.Lod == 2) return;
	for (const Flank& F : Fs)
	{
		C.Strip(F, -0.03, 0.12, F.Foot, Eave, 0.0, 0.045, C.Edge, true);
		C.Strip(F, F.Len - 0.12, F.Len + 0.03, F.Foot, Eave, 0.0, 0.045, C.Edge, true);
		if (F.Top.size() == 2) C.Strip(F, 0.0, F.Len, Eave - 0.24, Eave - 0.02, 0.0, 0.05, C.Edge, false);
		C.Strip(F, -0.03, F.Len + 0.03, F.Foot - 0.05, F.Foot + 0.16, 0.0, 0.055, C.Edge, false);
	}
}

/** A footing of fieldstone (or cut blocks) from well under the ground up to Top. */
void Footing(Writer& W, double X0, double X1, double Y0, double Y1, double Top, const Tone& Stone, double Down = 1.6)
{
	W.Box(0.5 * (X0 + X1), 0.5 * (Y0 + Y1), 0.5 * (Top - Down), 0.5 * (X1 - X0), 0.5 * (Y1 - Y0), 0.5 * (Top + Down), 0.0, Stone);
}

/** A porch before a front at y = Y: from X0 to X1, Out deep, its floor at Floor, its roof from High at the wall to Low. */
void Porch(Carpenter& C, double X0, double X1, double Y, double Out, double Floor, double High, double Low, int Posts, double DoorX)
{
	Writer& W = C.W;
	const Tone Plank = Wearing(Rgb(128, 122, 110), LandField::OfWood), Post = Wearing(C.Edge, LandField::OfWood), Shade = Wearing(Rgb(96, 88, 76), LandField::OfFieldstone);
	Rng R(C.Key ^ 0x90C4);
	if (C.Lod == 0)
	{
		// (its planks side by side out from the wall, one gone here and there; the joists' dark between)
		W.Box(0.5 * (X0 + X1), Y - 0.5 * Out + 0.05, Floor - 0.16, 0.5 * (X1 - X0) - 0.06, 0.5 * Out - 0.1, 0.06, 0.0, Wearing(Rgb(52, 46, 40), LandField::OfWood));
		const int N = static_cast<int>((X1 - X0) / 0.17);
		for (int K = 0; K < N; ++K)
		{
			const double X = X0 + (K + 0.5) * (X1 - X0) / N, Lit = R.Range(0.82, 1.12), Off = R.Range(-0.03, 0.05);
			if (R.Next() < 0.03 || C.Gone({ X, Y - 0.5 * Out, Floor })) continue;
			W.Box(X, Y - 0.5 * Out + 0.5 * Off, Floor - 0.02, 0.5 * (X1 - X0) / N - 0.006, 0.5 * Out - 0.5 * Off, 0.022, 0.0, C.Worn(Varied(Plank, Lit, 0.0), { X, Y - Out, 0.6 }, true));
		}
	}
	else W.Box(0.5 * (X0 + X1), Y - 0.5 * Out, Floor - 0.06, 0.5 * (X1 - X0), 0.5 * Out, 0.06, 0.0, Plank);
	// what it stands on: stone piers, and laths between them down to the ground
	W.Box(0.5 * (X0 + X1), Y - 0.5 * Out + 0.06, 0.5 * (Floor - 0.12 - 1.6), 0.5 * (X1 - X0) - 0.12, 0.5 * Out - 0.1, 0.5 * (Floor - 0.12 + 1.6), 0.0, Shade);
	// the steps up to the door
	for (int K = 0; K < 2 && C.Lod < 2; ++K)
		W.Box(DoorX, Y - Out - 0.14 - 0.28 * K, 0.5 * (Floor * (0.66 - 0.33 * K) - 1.8), 0.75, 0.15, 0.5 * (Floor * (0.66 - 0.33 * K) + 1.8), 0.0, Wearing(Varied(Rgb(128, 122, 110), 0.92 + 0.08 * K, 0.0), LandField::OfBeam));
	// its posts, the beam over them, a rail between them but for the way in
	const double Ye = Y - Out + 0.14;
	for (int K = 0; K < Posts; ++K)
	{
		const double X = Lerp(X0 + 0.12, X1 - 0.12, static_cast<double>(K) / (Posts - 1));
		if (!C.Gone({ X, Ye, 0.5 * (Floor + Low) })) C.Stick({ X, Ye, Floor }, { X, Ye, Low - 0.1 }, { 1.0, 0.0, 0.0 }, 0.14, 0.14, Post);
		if (C.Lod > 0 || K + 1 == Posts) continue;
		const double Xn = Lerp(X0 + 0.12, X1 - 0.12, static_cast<double>(K + 1) / (Posts - 1));
		if ((DoorX > X && DoorX < Xn) || C.Gone({ 0.5 * (X + Xn), Ye, Floor + 0.4 })) continue;
		for (const double Z : { Floor + 0.12, Floor + 0.85 }) C.Stick({ X, Ye, Z }, { Xn, Ye, Z }, { 0.0, 0.0, 1.0 }, 0.07, 0.05, Post);
		for (double B = X + 0.18; B < Xn - 0.1; B += 0.17)
			if (R.Next() > 0.06) C.Stick({ B, Ye, Floor + 0.12 }, { B, Ye, Floor + 0.85 }, { 1.0, 0.0, 0.0 }, 0.035, 0.035, Post);
	}
	C.Trim_({ X0, Ye, Low - 0.02 }, { X1, Ye, Low - 0.02 }, { 0.0, 0.0, 1.0 }, 0.2, 0.12, Post);
	Pitch P;
	P.E = { X0 - 0.2, Y - Out - 0.15, Low + 0.08 };
	P.Along = { 1.0, 0.0, 0.0 };
	P.Up = Norm(V3{ 0.0, Out + 0.15, High - Low });
	P.Len = X1 - X0 + 0.4;
	P.Run = std::hypot(Out + 0.15, High - Low);
	C.Roof(P, false);
	if (C.Lod < 2) C.Trim_(P.At(0.0, 0.0, -0.07), P.At(P.Len, 0.0, -0.07), { 0.0, 0.0, 1.0 }, 0.14, 0.03, Post);
}

/** The rooms of a house one can look into: its floors, and a wall across it at Xp (or along it at Yp). */
void Rooms(Carpenter& C, const std::array<Flank, 4>& Fs, double Foot, double Upper, double Eave, double Cross)
{
	const double X0 = Fs[0].A.X + 0.1, X1 = X0 + Fs[0].Len - 0.2, Y0 = Fs[0].A.Y + 0.1, Y1 = Y0 + Fs[1].Len - 0.2;
	C.Floor(X0, X1, Y0, Y1, Foot, false);
	if (Upper > Foot) C.Floor(X0, X1, Y0, Y1, Upper, true);
	if (Eave > Upper) C.Floor(X0, X1, Y0, Y1, Eave - 0.06, true);
	if (C.Lod == 2) return;
	for (const double S : { -1.0, 1.0 })
	{
		Flank P;
		P.A = { X0 + Cross * (X1 - X0), S > 0.0 ? Y0 : Y1, 0.0 };
		P.T = { 0.0, S, 0.0 };
		P.Out = { S, 0.0, 0.0 };
		P.Len = Y1 - Y0;
		P.Foot = Foot;
		P.Top = { { 0.0, Eave - 0.06 }, { P.Len, Eave - 0.06 } };
		Gap Way;
		Way.S = S > 0.0 ? 0.62 * P.Len : 0.38 * P.Len;
		Way.Z = Foot + 1.0;
		Way.HS = 0.42;
		Way.HZ = 1.0;
		P.Gaps.push_back(Way);
		C.Inside(P, 0.06, Upper, false);
	}
}

/** The clapboard farmhouse, 10.4 by 6.4 m and two storeys, a brick chimney in each gable, a porch along its front. State 0:
 * weathered, as the front found it; 1: a shell through its upper front corner; 2: burnt out from one end. */
void RaiseFarmhouse(Writer& W, int Lod, int State, uint64_t Key)
{
	constexpr double By = 1.4, HL = 5.2, HD = 3.2, Foot = 0.6, Eave = 5.8, Ridge = 8.4, Upper = 3.25;
	std::vector<Harm> Hurt;
	if (State == 1) Hurt = { Harm{ { 3.3, By - 2.9, 5.9 }, 2.5, 2.7, 2.2, false }, Harm{ { -5.1, By + 1.2, 1.9 }, 0.9, 1.0, 0.95, false } };
	if (State == 2) Hurt = { Harm{ { 2.7, By - 0.4, 6.8 }, 5.4, 6.2, 4.9, true } };
	Carpenter C(W, Lod, Key, Hurt);
	C.Paint = Wearing(State == 1 ? Rgb(186, 180, 158) : Rgb(190, 187, 176), LandField::OfBeam);
	C.Edge = Wearing(Rgb(198, 194, 182), LandField::OfWood);
	C.Flaked = State == 0 ? 0.45 : 0.6;
	Footing(W, -HL - 0.05, HL + 0.05, By - HD - 0.05, By + HD + 0.05, Foot, Wearing(Rgb(120, 113, 102), LandField::OfFieldstone));
	std::array<Flank, 4> Fs = FourWalls(-HL, HL, By - HD, By + HD, Foot, Eave, Ridge, true);
	for (int Bay = 0; Bay < 5; ++Bay)
	{
		Fs[0].Gaps.push_back(Gap{ 1.2 + 2.0 * Bay, 4.45, 0.42, 0.74, Gap::Sash });
		if (Bay != 2) Fs[0].Gaps.push_back(Gap{ 1.2 + 2.0 * Bay, 1.95, 0.42, 0.78, Gap::Sash });
		else Fs[0].Gaps.push_back(Gap{ 5.2, 1.66, 0.48, 1.06, Gap::Door });
	}
	for (int Bay = 0; Bay < 3; ++Bay)
	{
		Fs[2].Gaps.push_back(Gap{ 2.2 + 3.0 * Bay, 4.45, 0.42, 0.74, Gap::Sash });
		if (Bay != 1) Fs[2].Gaps.push_back(Gap{ 2.2 + 3.0 * Bay, 1.95, 0.42, 0.78, Gap::Sash });
		else Fs[2].Gaps.push_back(Gap{ 5.2, 1.66, 0.46, 1.06, Gap::Door });
	}
	for (const size_t D : { size_t(1), size_t(3) })
	{
		for (const double S : { 1.75, 4.65 })
		{
			Fs[D].Gaps.push_back(Gap{ S, 4.45, 0.42, 0.74, Gap::Sash });
			Fs[D].Gaps.push_back(Gap{ S, 1.95, 0.42, 0.78, Gap::Sash });
		}
		Fs[D].Gaps.push_back(Gap{ 2.35, 6.75, 0.26, 0.36, Gap::Louvre });
	}
	for (const Flank& F : Fs) C.Wall(F, State > 0, Upper);
	Corners(C, Fs, Eave);
	GableRoof(C, -HL, HL, By - HD, By + HD, Eave, Ridge, 0.38, 0.28, true, false, C.Edge);
	for (const double S : { -1.0, 1.0 }) C.Chimney(S * 4.6, By + 0.1, State == 0 ? 7.0 : Foot, State == 2 && S > 0.0 ? 8.9 : 9.35, 0.34, 0.34, State == 2 && S > 0.0);
	Porch(C, -4.4, 4.4, By - HD, 2.5, Foot, 3.42, 2.78, 5, 0.0);
	if (State > 0) Rooms(C, Fs, Foot, Upper, Eave, 0.44);
}

/** The house with its gable to the street, 7.2 m of front and 9.6 deep, a storey and a half, its porch across the front. */
void RaiseGableHouse(Writer& W, int Lod, int State, uint64_t Key)
{
	constexpr double By = 1.0, HL = 3.6, HD = 4.8, Foot = 0.6, Eave = 4.6, Ridge = 8.2, Upper = 3.25;
	std::vector<Harm> Hurt;
	if (State == 1) Hurt = { Harm{ { 3.0, By + 0.6, 5.4 }, 2.4, 2.7, 2.1, false } };
	if (State == 2) Hurt = { Harm{ { 0.6, By + 2.6, 6.2 }, 5.2, 5.6, 4.4, true } };
	Carpenter C(W, Lod, Key, Hurt);
	C.Paint = Wearing(State == 0 ? Rgb(178, 172, 152) : State == 1 ? Rgb(146, 154, 142) : Rgb(188, 182, 160), LandField::OfBeam);
	C.Edge = Wearing(Rgb(196, 192, 180), LandField::OfWood);
	C.Flaked = State == 0 ? 0.4 : 0.55;
	Footing(W, -HL - 0.05, HL + 0.05, By - HD - 0.05, By + HD + 0.05, Foot, Wearing(Rgb(126, 118, 106), LandField::OfBlocks));
	std::array<Flank, 4> Fs = FourWalls(-HL, HL, By - HD, By + HD, Foot, Eave, Ridge, false);
	Fs[0].Gaps = { Gap{ 1.7, 1.95, 0.5, 0.78, Gap::Sash }, Gap{ 5.35, 1.66, 0.48, 1.06, Gap::Door }, Gap{ 2.75, 5.3, 0.4, 0.68, Gap::Sash }, Gap{ 4.45, 5.3, 0.4, 0.68, Gap::Sash } };
	Fs[2].Gaps = { Gap{ 1.8, 1.95, 0.42, 0.78, Gap::Sash }, Gap{ 5.2, 1.66, 0.46, 1.06, Gap::Door }, Gap{ 3.6, 5.3, 0.4, 0.68, Gap::Sash } };
	for (const size_t D : { size_t(1), size_t(3) }) Fs[D].Gaps = { Gap{ 1.8, 1.95, 0.42, 0.78, Gap::Sash }, Gap{ 4.8, 1.95, 0.42, 0.78, Gap::Sash }, Gap{ 7.8, 1.95, 0.42, 0.78, Gap::Sash } };
	for (const Flank& F : Fs) C.Wall(F, State > 0, Upper);
	Corners(C, Fs, Eave);
	GableRoof(C, -HL, HL, By - HD, By + HD, Eave, Ridge, 0.38, 0.3, false, false, C.Edge);
	C.Chimney(1.5, By + 1.2, State == 0 ? 6.0 : Foot, 9.1, 0.3, 0.3, State == 1);
	Porch(C, -3.5, 3.5, By - HD, 2.0, Foot, 3.25, 2.72, 4, 1.75);
	if (State > 0) Rooms(C, Fs, Foot, Upper, Eave, 0.5);
}

/** The barn, 20 by 12.8 m, its boards red once, under a gambrel roof of cedar shingle; State 1: a shell in its roof and one
 * through its side; 2: burnt down to its frame at one end. */
void RaiseBarn(Writer& W, int Lod, int State, uint64_t Key)
{
	constexpr double HL = 10.0, HD = 6.4, Foot = 0.9, Eave = 5.0, KneeIn = 2.2, Knee = 8.6, Ridge = 10.8;
	std::vector<Harm> Hurt;
	if (State == 1) Hurt = { Harm{ { 4.6, -4.4, 7.4 }, 3.3, 3.4, 2.6, false }, Harm{ { -6.2, -6.5, 2.6 }, 1.25, 1.2, 1.15, false } };
	if (State == 2) Hurt = { Harm{ { 4.4, 0.0, 8.0 }, 9.6, 10.5, 6.4, true } };
	Carpenter C(W, Lod, Key, Hurt);
	C.Face_ = Carpenter::Upright;
	C.Paint = Wearing(Rgb(120, 50, 40), Lod == 0 ? LandField::OfWood : LandField::OfBoards);
	C.Bare = Rgb(118, 104, 92);
	C.Edge = Wearing(Rgb(184, 178, 164), LandField::OfWood);
	C.Cover = Rgb(100, 95, 87);
	C.Flaked = 0.4;
	Footing(W, -HL - 0.06, HL + 0.06, -HD - 0.06, HD + 0.06, Foot, Wearing(Rgb(150, 143, 128), LandField::OfFieldstone));
	std::array<Flank, 4> Fs = FourWalls(-HL, HL, -HD, HD, Foot, Eave, Ridge, true);
	for (const size_t D : { size_t(1), size_t(3) })
	{
		Fs[D].Top = { { 0.0, Eave }, { KneeIn, Knee }, { HD, Ridge }, { 2.0 * HD - KneeIn, Knee }, { 2.0 * HD, Eave } };
		Fs[D].Gaps = { Gap{ HD, Foot + 1.95, 2.0, 1.95, Gap::BarnDoor }, Gap{ HD, 7.2, 1.0, 0.95, Gap::HayDoor }, Gap{ 2.2, 2.7, 0.36, 0.36, Gap::Sash }, Gap{ 10.6, 2.7, 0.36, 0.36, Gap::Sash } };
	}
	for (const size_t D : { size_t(0), size_t(2) })
		for (int K = 0; K < 5; ++K) Fs[D].Gaps.push_back(Gap{ 2.4 + 3.8 * K, 2.8, 0.38, 0.36, Gap::Sash });
	for (const Flank& F : Fs) C.Wall(F, State > 0, 50.0, true);
	Corners(C, Fs, Eave);
	// the roof's four planes, steep and shallow, and the ramp of stone and earth up to each door
	const double Over = 0.35, End = 0.35, Steep = (Knee - Eave) / KneeIn, Flat = (Ridge - Knee) / (HD - KneeIn);
	for (const double S : { -1.0, 1.0 })
	{
		Pitch Lo, Up;
		Lo.E = { -HL - End, S * (HD + Over), Eave - Over * Steep * 0.5 };
		Lo.Along = Up.Along = { 1.0, 0.0, 0.0 };
		Lo.Len = Up.Len = 2.0 * (HL + End);
		const double DY = KneeIn + Over, DZ = Knee + 0.04 - Lo.E.Z;
		Lo.Up = Norm(V3{ 0.0, -S * DY, DZ });
		Lo.Run = std::hypot(DY, DZ);
		Up.E = { -HL - End, S * (HD - KneeIn + 0.12), Knee - 0.12 * Flat + 0.06 };
		Up.Up = Norm(V3{ 0.0, -S, Flat });
		Up.Run = std::hypot(HD - KneeIn + 0.12, (HD - KneeIn + 0.12) * Flat);
		C.Roof(Lo, false);
		C.Roof(Up, false);
		if (Lod == 2) continue;
		C.Trim_(Lo.At(0.0, 0.0, -0.1), Lo.At(Lo.Len, 0.0, -0.1), { 0.0, 0.0, 1.0 }, 0.18, 0.03, C.Edge);
		for (const double U : { 0.0, Lo.Len })
		{
			C.Trim_(Lo.At(U, 0.0, -0.1), Lo.At(U, Lo.Run, -0.1), Lo.N(), 0.2, 0.04, C.Edge);
			C.Trim_(Up.At(U, 0.0, -0.1), Up.At(U, Up.Run, -0.1), Up.N(), 0.2, 0.04, C.Edge);
		}
		C.Trim_(Up.At(0.0, Up.Run - 0.1, 0.045), Up.At(Up.Len, Up.Run - 0.1, 0.045), Up.Up, 0.22, 0.03, Wearing(Varied(C.Cover, 0.9, 0.0), LandField::OfWood));
	}
	for (const double S : { -1.0, 1.0 })
	{
		// (the hay hood out over its door, its beam and pulley)
		if (C.Gone({ S * HL, 0.0, 10.0 })) continue;
		for (const double Q : { -1.0, 1.0 })
		{
			Pitch H;
			H.E = { S > 0.0 ? HL + 0.2 : -HL - 1.7, Q * 1.25, Ridge - 1.25 * 0.62 };
			H.Along = { 1.0, 0.0, 0.0 };
			H.Up = Norm(V3{ 0.0, -Q, 0.62 });
			H.Len = 1.5;
			H.Run = 1.25 * std::hypot(1.0, 0.62);
			C.Roof(H, false, false);
		}
		if (Lod < 2) C.Stick({ S * HL, 0.0, Ridge - 0.35 }, { S * (HL + 1.6), 0.0, Ridge - 0.35 }, { 0.0, 1.0, 0.0 }, 0.14, 0.2, Wearing(C.Bare, LandField::OfWood));
		// (earth banked between two low walls of stone, up to the sill)
		const Tone Earth = Wearing(Rgb(98, 86, 68), LandField::OfLoose), Rock = Wearing(Rgb(136, 129, 115), LandField::OfFieldstone);
		const double Xa = S * HL, Xb = S * (HL + 3.6), Za = Foot - 0.02, Zb = -0.35;
		C.Quad({ Xa, -2.1, Za }, { Xb, -2.4, Zb }, { Xb, 2.4, Zb }, { Xa, 2.1, Za }, Norm(V3{ S * (Za - Zb), 0.0, 3.6 }), Varied(Earth, 0.94, 0.0), Earth, Earth, Varied(Earth, 0.94, 0.0));
		// (and where the ground falls away before it, on down as a bank)
		const double Xc = S * (HL + 7.0), Zc = -3.6;
		C.Quad({ Xb, -2.4, Zb }, { Xc, -3.3, Zc }, { Xc, 3.3, Zc }, { Xb, 2.4, Zb }, Norm(V3{ S * (Zb - Zc), 0.0, 2.4 }), Earth, Varied(Earth, 0.86, 0.0), Varied(Earth, 0.86, 0.0), Earth);
		for (const double Q : { -1.0, 1.0 })
			C.Quad({ Xb, Q * 2.4, Zb }, { S * (HL + 1.0), Q * 4.2, Zc }, { Xc, Q * 3.3, Zc }, { Xb, Q * 2.4, Zb }, Norm(V3{ 0.0, Q * 2.2, 1.6 }), Earth, Varied(Earth, 0.8, 0.0), Varied(Earth, 0.86, 0.0), Earth);
		for (const double Q : { -1.0, 1.0 })
			for (int K = 0; K < 3; ++K)
			{
				const double X0 = HL + 1.0 * K, T = Lerp(Za, Zb, (X0 + 0.5 - HL) / 3.6) + 0.16;
				W.Box(S * (X0 + 0.5), Q * 2.3, 0.5 * (T - 3.6), 0.5, 0.2, 0.5 * (T + 3.6), 0.0, Varied(Rock, 0.92 + 0.05 * K, 0.0));
			}
	}
	// the cupola on its ridge
	if (!C.Gone({ 0.0, 0.0, Ridge + 0.5 }))
	{
		std::array<Flank, 4> Cs = FourWalls(-0.7, 0.7, -0.7, 0.7, Ridge - 0.5, Ridge + 1.0, Ridge + 1.0, true);
		Carpenter Q(W, Lod, Key ^ 0xC090, Hurt);
		Q.Face_ = Carpenter::Upright;
		Q.Paint = Wearing(Rgb(176, 170, 156), Lod == 0 ? LandField::OfWood : LandField::OfBoards);
		Q.Bare = C.Bare;
		Q.Edge = C.Edge;
		Q.Cover = C.Cover;
		for (Flank& F : Cs) F.Gaps = { Gap{ 0.7, Ridge + 0.45, 0.42, 0.36, Gap::Louvre } };
		for (const Flank& F : Cs) Q.Wall(F, false);
		for (const double S : { -1.0, 1.0 })
		{
			Pitch P;
			P.E = { -0.9, S * 0.9, Ridge + 0.95 };
			P.Along = { 1.0, 0.0, 0.0 };
			P.Up = Norm(V3{ 0.0, -S, 0.7 });
			P.Len = 1.8;
			P.Run = 0.9 * std::hypot(1.0, 0.7);
			Q.Roof(P, false, false);
			Face(W, { { S * 0.72, -0.7, Ridge + 1.0 }, { S * 0.72, 0.7, Ridge + 1.0 }, { S * 0.72, 0.0, Ridge + 1.55 } }, { S, 0.0, 0.0 }, Q.Paint);
		}
	}
	if (State == 0) return;
	// inside: the threshing floor, the loft and its hay, the great frame
	C.Floor(-HL + 0.15, HL - 0.15, -HD + 0.15, HD - 0.15, Foot, false, Wearing(Rgb(116, 100, 76), LandField::OfBeam));
	C.Floor(-HL + 0.15, 3.0, -HD + 0.15, -1.8, 4.6, true);
	C.Floor(-HL + 0.15, HL - 0.15, 1.8, HD - 0.15, 4.6, true);
	const Tone Oak = Wearing(Rgb(116, 98, 74), LandField::OfHewn);
	Rng R(Key ^ 0xF4A3);
	for (double X = -HL + 0.4; X < HL; X += 4.8)
		for (const double Y : { -HD + 0.35, -1.8, 1.8, HD - 0.35 })
		{
			// (its posts stand where the boards are gone; a fire leaves them black and shorter)
			const double Head = std::fabs(Y) > 3.0 ? Eave : Knee + 0.6;
			const bool bGone = C.Gone({ X, Y, 0.75 * Head });
			const double Z1 = !bGone ? Head : State == 2 ? Foot + (Head - Foot) * R.Range(0.45, 1.0) : Foot + (Head - Foot) * R.Range(0.6, 1.0);
			C.Stick({ X, Y, Foot }, { X, Y, Z1 }, { 1.0, 0.0, 0.0 }, 0.22, 0.22, bGone && State == 2 ? Mixed(Oak, Rgb(40, 35, 31), 0.9) : Oak);
			if (Z1 > 4.8 && Y < HD - 1.0 && R.Next() < 0.8) C.Stick({ X, Y, 4.45 }, { X, Y < -2.0 ? -1.8 : Y < 0.0 ? 1.8 : HD - 0.35, 4.45 }, { 0.0, 0.0, 1.0 }, 0.24, 0.18, bGone && State == 2 ? Mixed(Oak, Rgb(40, 35, 31), 0.9) : Oak);
		}
	if (State == 1)
		for (int K = 0; K < (Lod == 0 ? 11 : 5); ++K)
		{
			// (the loft's hay, heaped)
			const double X = R.Range(-HL + 1.5, HL - 1.5), Y = R.Range(2.8, HD - 1.4), Wide = R.Range(1.0, 1.7), High = R.Range(0.7, 1.4), DX = R.Range(-0.3, 0.3), DY = R.Range(-0.3, 0.3);
			const Tone Low = Wearing(Rgb(108, 94, 60), LandField::OfThatch), Top = Wearing(Rgb(158, 140, 92), LandField::OfThatch);
			Tube(W, X, Y, 4.6, Wide, X + DX, Y + DY, 4.6 + High, 0.55 * Wide, Lod == 0 ? 9 : 5, Low, Mixed(Low, Top, 0.7));
			Tube(W, X + DX, Y + DY, 4.6 + High, 0.55 * Wide, X + DX, Y + DY, 4.6 + 1.35 * High, 0.03, Lod == 0 ? 9 : 5, Mixed(Low, Top, 0.7), Top);
		}
}

/** Two stores shoulder to shoulder, 16 m of front and 15 deep: both of brick and two storeys (bBrickRow), or a frame store
 * behind its square false front beside a one-storey brick. State 1: a shell through the front of one. */
void RaiseStores(Writer& W, int Lod, int State, bool bBrickRow, uint64_t Key)
{
	constexpr double HD = 7.5, Foot = 0.15;
	std::vector<Harm> Hurt;
	if (State == 1) Hurt = { bBrickRow ? Harm{ { 3.2, -7.0, 6.2 }, 3.0, 4.2, 2.9, false } : Harm{ { -4.6, -5.6, 5.8 }, 2.7, 3.4, 2.7, false }, bBrickRow ? Harm{ { -6.4, -7.5, 1.6 }, 1.5, 1.2, 1.4, false } : Harm{ { 5.2, -7.3, 2.2 }, 1.7, 1.6, 1.8, false } };
	for (int I = 0; I < 2; ++I)
	{
		const double CX = -4.0 + 8.0 * I;
		const uint64_t Own = Hash(Key, 0x5707, static_cast<uint64_t>(I + (bBrickRow ? 0 : 2)));
		const bool bFalse = !bBrickRow && I == 0;
		const double Pick = Unit(Hash(Own, 4)), Top = bFalse ? 7.4 : bBrickRow ? 7.6 + 1.3 * Unit(Hash(Own, 5)) : 5.0, Body = bFalse ? 4.4 : Top - 0.55;
		Carpenter C(W, Lod, Own, Hurt);
		C.Face_ = bFalse ? Carpenter::Lapped : Carpenter::Bricks;
		C.Paint = bFalse ? Wearing(Pick < 0.5 ? Rgb(178, 174, 158) : Rgb(148, 154, 136), LandField::OfBeam) : Wearing(Pick < 0.4 ? Rgb(132, 78, 60) : Pick < 0.75 ? Rgb(112, 66, 54) : Rgb(146, 108, 80), LandField::OfBrick);
		C.Edge = Wearing(Rgb(186, 180, 164), LandField::OfWood);
		C.Flaked = 0.5;
		const Tone Stone = Wearing(Rgb(164, 155, 136), LandField::OfSlabs);
		W.Box(CX, 0.0, 0.5 * (Foot - 1.6), 4.0, HD + 0.02, 0.5 * (Foot + 1.6), 0.0, Wearing(Rgb(118, 110, 98), LandField::OfBlocks));
		std::array<Flank, 4> Fs = FourWalls(CX - 4.0, CX + 4.0, -HD, HD, Foot, bFalse ? Body : Top, bFalse ? 5.9 : 0.0, false);
		if (bFalse) Fs[0].Top = { { 0.0, 6.6 }, { 1.4, 6.6 }, { 1.41, Top }, { 6.59, Top }, { 6.6, 6.6 }, { 8.0, 6.6 } };
		else
			for (const size_t K : { size_t(1), size_t(2), size_t(3) })
				for (auto& P : Fs[K].Top) P.second = Body + 0.32;
		// the shop's front: two windows on a paneled base, the door between them, three windows up, a cornice
		Fs[0].Gaps = { Gap{ 1.85, 1.72, 1.35, 1.12, Gap::Shop }, Gap{ 6.15, 1.72, 1.35, 1.12, Gap::Shop }, Gap{ 4.0, 1.4, 0.5, 1.25, Gap::Door } };
		if (Top > 6.0 && !bFalse)
			for (int K = 0; K < 3; ++K) Fs[0].Gaps.push_back(Gap{ 1.6 + 2.4 * K, 5.55, 0.45, 0.85, Gap::Sash });
		if (bFalse)
			for (int K = 0; K < 2; ++K) Fs[0].Gaps.push_back(Gap{ 2.6 + 2.8 * K, 5.05, 0.42, 0.68, Gap::Sash });
		Fs[2].Gaps = { Gap{ 2.0, 1.7, 0.45, 0.7, Gap::Sash }, Gap{ 4.6, 1.2, 0.5, 1.05, Gap::Door } };
		if (Top > 6.0 && !bFalse)
			for (int K = 0; K < 3; ++K) Fs[2].Gaps.push_back(Gap{ 1.6 + 2.4 * K, 5.5, 0.42, 0.75, Gap::Sash });
		const size_t Free = I == 0 ? 3 : 1; // (its side that shows)
		for (int K = 0; K < 3; ++K) Fs[Free].Gaps.push_back(Gap{ 3.5 + 4.0 * K, Top > 6.0 && !bFalse ? 5.4 : 2.6, 0.42, 0.7, Gap::Sash });
		const double Upper = bBrickRow ? 3.9 : 50.0;
		for (const Flank& F : Fs) C.Wall(F, State > 0, Upper, bFalse);
		// (what of the front stands over the roof has a back)
		if (Lod < 2)
		{
			Flank Bk = Fs[0];
			C.Inside(Bk, C.Face_ == Carpenter::Bricks ? 0.3 : 0.13, 0.0, true, true);
		}
		if (bFalse)
		{
			Corners(C, Fs, Body);
			GableRoof(C, CX - 4.0, CX + 4.0, -HD + 0.35, HD, Body, 5.9, 0.12, 0.2, false, true, C.Edge);
			if (Lod < 2)
			{
				C.Strip(Fs[0], 1.3, 6.7, Top - 0.02, Top + 0.16, -0.12, 0.3, C.Edge, false);
				C.Strip(Fs[0], 1.35, 6.65, Top - 0.3, Top - 0.02, 0.0, 0.14, C.Edge, false);
				for (const double S : { 0.0, 6.6 }) C.Strip(Fs[0], S - 0.05, S + 1.45, 6.58, 6.72, -0.12, 0.22, C.Edge, false);
				// (the raking struts that hold it up from behind)
				for (const double X : { -2.4, 2.4 }) C.Stick({ CX + X, -HD + 2.6, 5.2 }, { CX + X, -HD - 0.0 + 0.1, 7.0 }, { 1.0, 0.0, 0.0 }, 0.09, 0.09, Wearing(C.Bare, LandField::OfWood));
			}
		}
		else
		{
			// a flat roof of tar and gravel behind its parapet, the coping, the cornice on its brackets
			C.Floor(CX - 3.75, CX + 3.75, -HD + 0.25, HD - 0.25, Body, true, Wearing(Rgb(78, 74, 68), LandField::OfLoose));
			for (size_t K = 0; K < 4; ++K)
			{
				const double Zt = K == 0 ? Top : Body + 0.32;
				C.Strip(Fs[K], -0.04, Fs[K].Len + 0.04, Zt - 0.02, Zt + 0.09, -0.34, 0.05, Stone, false);
			}
			C.Strip(Fs[0], 0.0, 8.0, Top - 0.62, Top - 0.46, 0.0, 0.2, Stone, false);
			C.Strip(Fs[0], 0.0, 8.0, Top - 0.46, Top - 0.3, 0.0, 0.3, Stone, false);
			if (Lod == 0)
				for (double S = 0.2; S < 7.9; S += 0.4)
					if (!C.Gone(Fs[0].At(S, Top - 0.7))) C.On(Fs[0], S, S + 0.14, Top - 0.82, Top - 0.62, 0.0, 0.16, Stone);
			if (Top > 6.0) C.Strip(Fs[0], 0.0, 8.0, 3.95, 4.12, 0.0, 0.08, Stone, false);
			C.Chimney(CX + 2.6, 3.4, Body, Top + 1.0, 0.34, 0.34, false);
		}
		// its signboard, blank; the awning, what is left of it, on its iron arms
		const double Sg = Unit(Hash(Own, 1));
		C.Strip(Fs[0], 0.4, 7.6, 3.32, 3.86, 0.0, 0.07, Wearing(Sg < 0.4 ? Rgb(172, 163, 138) : Sg < 0.7 ? Rgb(56, 74, 60) : Rgb(50, 47, 44), LandField::OfBeam), false);
		C.Strip(Fs[0], 0.3, 7.7, 3.2, 3.32, 0.0, 0.16, C.Edge, false);
		if (Unit(Hash(Own, 2)) < 0.75 && Lod < 2)
		{
			const double Aw = Unit(Hash(Own, 3));
			const Tone A1 = Aw < 0.4 ? Rgb(66, 86, 68) : Aw < 0.75 ? Rgb(124, 66, 54) : Rgb(168, 160, 140), A2 = Aw < 0.75 ? Varied(A1, 0.9, 0.0) : Rgb(124, 66, 54);
			Rng R(Own ^ 0xA3);
			for (int St = 0; St < 20; ++St)
			{
				const double X0 = CX - 3.7 + 0.37 * St, X1 = X0 + 0.37, Cut = R.Next() < (State ? 0.4 : 0.14) ? R.Range(0.25, 0.75) : 1.0, Sag = 0.05 * std::sin(0.9 * St);
				if (C.Gone({ X0, -HD - 0.6, 3.0 })) continue;
				const Tone C1 = Wearing(C.Worn(Varied(St % 2 ? A2 : A1, R.Range(0.85, 1.05), 0.0), { X0, -HD - 1.0, 2.6 }), LandField::OfSacking);
				const V3 P0{ X0, -HD - 0.02, 3.2 }, P1{ X1, -HD - 0.02, 3.2 }, P2{ X1, -HD - 0.02 - 1.7 * Cut, 3.2 - 0.62 * Cut - Sag }, P3{ X0, -HD - 0.02 - 1.7 * Cut, 3.2 - 0.62 * Cut - Sag - (Cut < 1.0 ? 0.1 : 0.0) }, Up = Norm(V3{ 0.0, -0.36, 1.0 });
				C.Quad(P0, P1, P2, P3, Up, C1);
				C.Quad(P0, P1, P2, P3, Times(Up, -1.0), Varied(C1, 0.85, 0.0));
				if (Cut >= 1.0)
				{
					const V3 D2{ P2.X, P2.Y, P2.Z - 0.2 }, D3{ P3.X, P3.Y, P3.Z - 0.2 };
					C.Quad(P3, P2, D2, D3, { 0.0, -1.0, 0.0 }, Varied(C1, 0.94, 0.0));
					C.Quad(P3, P2, D2, D3, { 0.0, 1.0, 0.0 }, Varied(C1, 0.75, 0.0));
				}
			}
			for (const double X : { CX - 3.7, CX + 3.7 }) C.Stick({ X, -HD, 2.3 }, { X, -HD - 1.7, 2.6 }, { 1.0, 0.0, 0.0 }, 0.025, 0.025, Rgb(56, 52, 48));
		}
		if (State > 0)
		{
			C.Floor(CX - 3.75, CX + 3.75, -HD + 0.25, HD - 0.25, Foot + 0.03, false);
			if (bBrickRow) C.Floor(CX - 3.75, CX + 3.75, -HD + 0.25, HD - 0.25, Upper, true);
		}
	}
}

/** A square spire of shingles from Half at Z0 to its point at Z1. */
void Spire(Carpenter& C, double CX, double CY, double Half, double Z0, double Z1)
{
	Rng R(C.Key ^ 0x59124);
	const double High = Z1 - Z0, Row = C.Lod == 0 ? 0.24 : C.Lod == 1 ? 0.75 : 2.9;
	for (int Side = 0; Side < 4; ++Side)
	{
		const V3 T = Side % 2 ? V3{ 0.0, Side == 1 ? 1.0 : -1.0, 0.0 } : V3{ Side == 0 ? 1.0 : -1.0, 0.0, 0.0 }, O{ T.Y, -T.X, 0.0 }, N = Norm(Add(O, V3{ 0.0, 0.0, Half / High }));
		for (double Z = Z0; Z < Z1 - 0.05; Z += Row)
		{
			const double Ze = std::min(Z1, Z + Row), Ha = Half * (Z1 - Z) / High, Hb = Half * (Z1 - Ze) / High;
			const int M = std::max(1, static_cast<int>(2.0 * Ha / (C.Lod == 0 ? 0.42 : C.Lod == 1 ? 0.9 : 5.0)));
			for (int K = 0; K < M; ++K)
			{
				const double Ua = -1.0 + 2.0 * K / M, Ub = -1.0 + 2.0 * (K + 1) / M;
				auto At = [&](double U, double H, double Zz, double Off) { return V3{ CX + U * H * T.X + (H + Off) * O.X, CY + U * H * T.Y + (H + Off) * O.Y, Zz }; };
				if (C.Gone(At(0.5 * (Ua + Ub), Ha, Z, 0.0))) continue;
				const Tone S = C.Worn(Wearing(Varied(C.Cover, R.Range(0.78, 1.16), 0.0), C.Lod == 0 ? LandField::OfWood : LandField::OfSlate), At(Ua, Ha, Z, 0.0), true);
				const double Off = C.Lod == 0 ? 0.028 : 0.0;
				C.Quad(At(Ua, Ha, Z, Off), At(Ub, Ha, Z, Off), At(Ub, Hb, Ze, 0.0), At(Ua, Hb, Ze, 0.0), N, S);
				if (C.Lod == 0) C.Quad(At(Ua, Ha, Z, 0.0), At(Ub, Ha, Z, 0.0), At(Ub, Ha, Z, Off), At(Ua, Ha, Z, Off), { 0.0, 0.0, -1.0 }, Varied(S, 0.5, 0.0));
			}
		}
	}
}

/** The frame church: its nave 16 m by 9, the tower and its spire at the front (-x). State 1: a bite out of the tower and a
 * shell through the nave's side. */
void RaiseChurch(Writer& W, int Lod, int State, uint64_t Key)
{
	constexpr double HL = 8.0, HD = 4.5, Foot = 0.6, Eave = 5.2, Ridge = 9.6, TX = -8.6, TH = 1.7;
	std::vector<Harm> Hurt;
	if (State == 1) Hurt = { Harm{ { TX + 1.0, -1.9, 13.4 }, 1.7, 1.8, 2.7, false }, Harm{ { 3.0, -4.2, 6.0 }, 2.9, 2.9, 2.4, false } };
	Carpenter C(W, Lod, Key, Hurt);
	C.Paint = Wearing(Rgb(192, 189, 178), LandField::OfBeam);
	C.Edge = Wearing(Rgb(200, 196, 184), LandField::OfWood);
	C.Flaked = 0.4;
	Footing(W, -HL - 0.05, HL + 0.05, -HD - 0.05, HD + 0.05, Foot, Wearing(Rgb(122, 115, 104), LandField::OfFieldstone));
	Footing(W, TX - TH - 0.05, TX + TH, -TH - 0.05, TH + 0.05, Foot, Wearing(Rgb(122, 115, 104), LandField::OfFieldstone));
	std::array<Flank, 4> Fs = FourWalls(-HL, HL, -HD, HD, Foot, Eave, Ridge, true);
	for (const size_t D : { size_t(0), size_t(2) })
		for (int K = 0; K < 4; ++K) Fs[D].Gaps.push_back(Gap{ 3.2 + 3.2 * K, 3.0, 0.5, 1.45, Gap::Tall });
	for (const Flank& F : Fs) C.Wall(F, State > 0, 50.0);
	Corners(C, Fs, Eave);
	GableRoof(C, -HL, HL, -HD, HD, Eave, Ridge, 0.35, 0.3, true, false, C.Edge);
	std::array<Flank, 4> Ts = FourWalls(TX - TH, TX + TH, -TH, TH, Foot, 12.0, 12.0, true);
	for (size_t K = 0; K < 4; ++K)
	{
		Ts[K].Gaps.push_back(Gap{ TH, 10.4, 0.65, 0.85, Gap::Louvre });
		if (K == 3) Ts[K].Gaps.push_back(Gap{ TH, 1.95, 0.72, 1.35, Gap::Door });
		if (K != 1) Ts[K].Gaps.push_back(Gap{ TH, 6.2, 0.4, 0.8, Gap::Sash });
	}
	for (const Flank& F : Ts) C.Wall(F, State > 0, 50.0, true);
	Corners(C, Ts, 12.0);
	if (Lod < 2)
		for (const Flank& F : Ts)
			for (const double Z : { 8.9, 12.0 }) C.Strip(F, -0.12, F.Len + 0.12, Z, Z + 0.16, 0.0, 0.16, C.Edge, false);
	Spire(C, TX, 0.0, 1.95, 12.12, 21.0);
	W.Box(TX - TH - 0.75, 0.0, 0.5 * (0.3 - 1.0), 0.75, 1.1, 0.5 * (0.3 + 1.0), 0.0, Wearing(Rgb(132, 125, 112), LandField::OfSlabs));
	if (State == 0) return;
	C.Floor(-HL + 0.1, HL - 0.1, -HD + 0.1, HD - 0.1, Foot, false);
	// (the pews, as the shell left them)
	Rng R(Key ^ 0x9E3);
	for (int K = 0; K < 10 && Lod < 2; ++K)
		for (const double Y : { -2.3, 2.3 })
		{
			const double X = -5.6 + 1.05 * K, Turn = std::fabs(X - 3.0) < 3.0 && Y < 0.0 ? R.Range(-0.8, 0.8) : R.Range(-0.03, 0.03);
			const V3 Ax{ std::sin(Turn), std::cos(Turn), 0.0 };
			for (const double Z : { 0.42, 0.85 }) C.Stick({ X - 1.5 * Ax.X + (Z > 0.5 ? 0.2 : 0.0), Y - 1.5 * Ax.Y, Foot + Z }, { X + 1.5 * Ax.X + (Z > 0.5 ? 0.2 : 0.0), Y + 1.5 * Ax.Y, Foot + Z }, { 1.0, 0.0, Z > 0.5 ? 6.0 : 0.0 }, 0.38, 0.04, Wearing(Rgb(92, 70, 50), LandField::OfWood));
		}
}

/** The country grain elevator, in sheets of iron over its cribbed bins, 27.5 m to its head's ridge. */
void RaiseElevator(Writer& W, int Lod, uint64_t Key)
{
	Carpenter C(W, Lod, Key, {});
	C.Face_ = Carpenter::Iron;
	C.Paint = Rgb(112, 68, 56);
	C.Bare = Rgb(112, 92, 80);
	C.Edge = Rgb(110, 104, 96);
	C.Flaked = 0.42;
	const Tone Stone = Wearing(Rgb(132, 126, 114), LandField::OfRender);
	Footing(W, -5.1, 3.1, -4.1, 4.1, 0.6, Stone);
	Footing(W, 3.0, 7.05, -3.05, 3.05, 0.3, Stone);
	std::array<Flank, 4> Bin = FourWalls(-5.0, 3.0, -4.0, 4.0, 0.6, 22.0, 22.9, true), Head = FourWalls(-3.0, 1.0, -4.0, 4.0, 22.0, 26.0, 27.5, false), Way = FourWalls(3.0, 7.0, -3.0, 3.0, 0.3, 5.0, 5.0, true);
	Bin[0].Gaps = { Gap{ 4.0, 20.3, 0.36, 0.5, Gap::Sash } };
	Bin[2].Gaps = { Gap{ 4.0, 20.3, 0.36, 0.5, Gap::Sash } };
	for (const size_t K : { size_t(0), size_t(2) }) Head[K].Gaps = { Gap{ 2.0, 24.6, 0.36, 0.5, Gap::Sash } };
	for (const size_t K : { size_t(1), size_t(3) }) Head[K].Gaps = { Gap{ 2.0, 24.4, 0.36, 0.5, Gap::Sash }, Gap{ 6.0, 24.4, 0.36, 0.5, Gap::Sash } };
	Way[0].Gaps = { Gap{ 2.0, 2.3, 1.7, 2.0, Gap::BarnDoor } };
	Way[2].Gaps = { Gap{ 2.0, 2.3, 1.7, 2.0, Gap::BarnDoor } };
	Way[1].Gaps = { Gap{ 3.0, 2.6, 0.4, 0.5, Gap::Sash } };
	for (const auto* Of : { &Bin, &Head, &Way })
		for (const Flank& F : *Of) C.Wall(F, false);
	GableRoof(C, -5.0, 3.0, -4.0, 4.0, 22.0, 22.9, 0.25, 0.25, true, true, C.Edge);
	GableRoof(C, -3.0, 1.0, -4.0, 4.0, 26.0, 27.5, 0.25, 0.25, false, true, C.Edge);
	Pitch P;
	P.E = { 7.3, -3.25, 4.95 };
	P.Along = { 0.0, 1.0, 0.0 };
	P.Up = Norm(V3{ -4.3, 0.0, 1.1 });
	P.Len = 6.5;
	P.Run = std::hypot(4.3, 1.1);
	C.Roof(P, true, false);
	// its name board, painted out; the ladder up its side, the spout for the cars
	C.On(Bin[0], 1.0, 7.0, 16.2, 17.8, 0.0, 0.06, Wearing(Rgb(168, 160, 140), LandField::OfBeam));
	if (Lod == 2) return;
	for (const double Y : { 1.0, 1.4 }) C.Stick({ -5.12, Y, 0.6 }, { -5.12, Y, 22.4 }, { 0.0, 1.0, 0.0 }, 0.04, 0.04, Rgb(86, 80, 74));
	for (double Z = 0.9; Z < 22.2; Z += Lod == 0 ? 0.35 : 1.4) C.Stick({ -5.12, 1.0, Z }, { -5.12, 1.4, Z }, { 0.0, 0.0, 1.0 }, 0.03, 0.03, Rgb(86, 80, 74));
	C.Stick({ -5.0, -2.2, 12.0 }, { -7.4, -2.2, 5.2 }, { 0.0, 1.0, 0.0 }, 0.34, 0.34, Rgb(104, 100, 94));
}

/** The machine shed, 14 by 6.4 m, three bays of it open to the yard. */
void RaiseShed(Writer& W, int Lod, uint64_t Key)
{
	Carpenter C(W, Lod, Key, {});
	C.Face_ = Carpenter::Upright;
	C.Paint = Wearing(Rgb(128, 119, 106), Lod == 0 ? LandField::OfWood : LandField::OfBoards);
	C.Bare = Rgb(116, 108, 97);
	C.Edge = Wearing(Rgb(122, 113, 100), LandField::OfWood);
	C.Flaked = 0.9;
	std::array<Flank, 4> Fs = FourWalls(-7.0, 7.0, -3.2, 3.2, -2.2, 3.8, 5.3, true);
	for (int K = 0; K < 3; ++K) Fs[0].Gaps.push_back(Gap{ 2.4 + 4.6 * K, 1.63, 1.95, 1.52, Gap::Open });
	Fs[1].Gaps = { Gap{ 3.2, 1.8, 0.4, 0.45, Gap::Sash } };
	for (const Flank& F : Fs) C.Wall(F, true, 50.0, true);
	GableRoof(C, -7.0, 7.0, -3.2, 3.2, 3.8, 5.3, 0.45, 0.3, true, true, C.Edge);
	const Tone Dirt = Wearing(Rgb(82, 72, 58), LandField::OfLoose);
	C.Quad({ -6.9, -3.2, 0.06 }, { 6.9, -3.2, 0.06 }, { 6.9, 3.1, 0.06 }, { -6.9, 3.1, 0.06 }, { 0.0, 0.0, 1.0 }, Dirt);
	if (Lod == 2) return;
	const Tone Pole = Wearing(Rgb(104, 94, 80), LandField::OfHewn);
	for (const double X : { -2.3, 2.3 })
		for (const double Y : { -2.9, 0.0 }) C.Stick({ X, Y, 0.0 }, { X, Y, 3.75 }, { 1.0, 0.0, 0.0 }, 0.18, 0.18, Pole);
	for (const double X : { -2.3, 2.3 }) C.Stick({ X, -3.0, 3.6 }, { X, 3.0, 3.6 }, { 0.0, 0.0, 1.0 }, 0.18, 0.1, Pole);
	// (a hay rake's wheels and a barrel or two, in its shade)
	if (Lod == 0)
		for (const double X : { -5.3, -3.6 })
			for (int K = 0; K < 16; ++K)
			{
				const double A = 2.0 * Pi * K / 16.0, B = 2.0 * Pi * (K + 1) / 16.0;
				const Tone Iron = Rgb(92, 62, 48);
				C.Stick({ X, 0.4 + 0.6 * std::cos(A), 0.68 + 0.6 * std::sin(A) }, { X, 0.4 + 0.6 * std::cos(B), 0.68 + 0.6 * std::sin(B) }, { 1.0, 0.0, 0.0 }, 0.07, 0.03, Iron);
				if (K % 2 == 0) C.Stick({ X, 0.4, 0.68 }, { X, 0.4 + 0.58 * std::cos(A), 0.68 + 0.58 * std::sin(A) }, { 1.0, 0.0, 0.0 }, 0.03, 0.03, Iron);
			}
	if (Lod == 0) C.Stick({ -5.3, 0.4, 0.68 }, { -3.6, 0.4, 0.68 }, { 0.0, 1.0, 0.0 }, 0.07, 0.07, Rgb(92, 62, 48));
	for (const double X : { 3.6, 4.4, 5.6 }) Tube(W, X, 1.8, 0.06, 0.29, X, 1.8, 0.94, 0.29, Lod == 0 ? 12 : 6, Rgb(76, 70, 62), Rgb(94, 78, 62));
}

/** The corn crib, 8 by 3 m, its slats and the ears behind them. */
void RaiseCrib(Writer& W, int Lod, uint64_t Key)
{
	Carpenter C(W, Lod, Key, {});
	C.Edge = Wearing(Rgb(122, 113, 100), LandField::OfWood);
	Footing(W, -3.95, 3.95, -1.45, 1.45, 0.3, Wearing(Rgb(116, 108, 96), LandField::OfFieldstone));
	std::array<Flank, 4> Fs = FourWalls(-4.0, 4.0, -1.5, 1.5, 0.3, 3.4, 4.8, true);
	Rng R(Key ^ 0xC01B);
	const Tone Slat = Wearing(Rgb(130, 120, 104), LandField::OfBeam), Ear = Rgb(170, 132, 62), Gloom = Rgb(66, 54, 40);
	for (const Flank& F : Fs)
	{
		// (the ears heaped behind the slats, the dark over them)
		const double Cell = Lod == 0 ? 0.32 : Lod == 1 ? 0.8 : 4.0;
		const int Nu = std::max(1, static_cast<int>(F.Len / Cell)), Nz = std::max(1, static_cast<int>(3.1 / Cell));
		for (int I = 0; I < Nu; ++I)
			for (int J = 0; J < Nz; ++J)
			{
				const double S0 = F.Len * I / Nu, S1 = F.Len * (I + 1) / Nu, Z0 = 0.3 + 3.1 * J / Nz, Z1 = 0.3 + 3.1 * (J + 1) / Nz, Full = 2.6 + 0.4 * Mottle(S0, F.Out.X + 2.0 * F.Out.Y, 1.4, Key);
				C.Quad(F.At(S0, Z0, -0.09), F.At(S1, Z0, -0.09), F.At(S1, Z1, -0.09), F.At(S0, Z1, -0.09), F.Out, 0.5 * (Z0 + Z1) < Full ? Varied(Ear, R.Range(0.62, 1.1), 0.0) : Gloom);
			}
		const double High = Lod == 0 ? 0.11 : Lod == 1 ? 0.3 : 0.62, Step = Lod == 0 ? 0.165 : Lod == 1 ? 0.45 : 0.93;
		for (double Z = 0.3; Z + High < F.Head(); Z += Step)
		{
			double Lo = 0.0, Hi = 0.0;
			if (!F.Reach(Z + High, Lo, Hi)) break;
			if (Lod == 0 && R.Next() < 0.03) continue;
			for (double S = Lo; S < Hi - 1e-6;)
			{
				const double E = Hi - S < 3.2 ? Hi : S + R.Range(1.9, 3.0), Off = Lod == 0 ? R.Range(0.0, 0.014) : 0.0;
				const Tone K = C.Worn(Varied(Slat, R.Range(0.78, 1.14), 0.0), F.At(S, Z));
				C.Quad(F.At(S, Z, Off), F.At(E, Z, Off), F.At(E, Z + High, Off), F.At(S, Z + High, Off), F.Out, K);
				if (Lod == 0) C.Quad(F.At(S, Z, -0.03), F.At(E, Z, -0.03), F.At(E, Z, Off), F.At(S, Z, Off), { 0.0, 0.0, -1.0 }, Varied(K, 0.5, 0.0));
				S = E;
			}
		}
		if (Lod < 2)
			for (double S = 0.0; S <= F.Len + 0.01; S += F.Len / (F.Len > 4.0 ? 4.0 : 1.0)) C.On(F, S - 0.06, S + 0.06, 0.3, F.TopAt(std::min(S, F.Len)) - 0.02, 0.0, 0.08, C.Edge);
	}
	GableRoof(C, -4.0, 4.0, -1.5, 1.5, 3.4, 4.8, 0.45, 0.3, true, true, C.Edge);
}

/** What lies on the ground below a hurt, some 3.4 m across: a house's boards (0), a barn's (1), charred timbers (2), bricks (3).
 * Laid piece by piece round the wreck, so that each lies on the ground it lies on. */
void RaiseWreck(Writer& W, int Lod, int What, uint64_t Key)
{
	Carpenter C(W, Lod, Key, { Harm{ { 0.0, 0.0, 0.0 }, 0.15, 0.15, 0.15, What == 2 } });
	if (What == 1)
	{
		C.Paint = Rgb(120, 50, 40);
		C.Bare = Rgb(118, 104, 92);
	}
	else if (What == 3)
	{
		C.Face_ = Carpenter::Bricks;
		C.Paint = Rgb(126, 76, 60);
	}
	C.Fallen(What == 3 ? 46 : What == 2 ? 22 : 26, 1.75);
}

/** The stave silo, 4.2 m across, its hoops, its dome of iron, the chute up its side. */
void RaiseSilo(Writer& W, int Lod, uint64_t Key)
{
	const int Round = Lod == 0 ? 26 : Lod == 1 ? 16 : 10;
	const double High = Lod == 0 ? 0.78 : Lod == 1 ? 1.56 : 6.24, R0 = 2.1;
	const Tone Stave = Wearing(Rgb(158, 151, 137), LandField::OfRender);
	Carpenter C(W, Lod, Key, {});
	auto Ring = [&](double Rad, double Z, int K) { const double A = 2.0 * Pi * K / Round; return V3{ Rad * std::cos(A), Rad * std::sin(A), Z }; };
	auto Band = [&](double Ra, double Za, double Rb, double Zb, int K, const Tone& Ca, const Tone& Cb) {
		const double A = 2.0 * Pi * (K + 0.5) / Round, L = Zb - Za, Lean = Ra - Rb;
		C.Quad(Ring(Ra, Za, K), Ring(Ra, Za, K + 1), Ring(Rb, Zb, K + 1), Ring(Rb, Zb, K), Norm(V3{ L * std::cos(A), L * std::sin(A), Lean }), Ca, Ca, Cb, Cb);
	};
	for (double Z = -1.98; Z < 12.4; Z += High)
		for (int K = 0; K < Round; ++K)
		{
			const double Ze = std::min(12.5, Z + High), A = 2.0 * Pi * (K + 0.5) / Round;
			const uint64_t Own = Hash(Key ^ 0x5170, K, static_cast<uint64_t>(std::llround(Z * 10.0 + 100.0)));
			// (each stave its own gray; rust and rain down it from the hoops, green at the foot)
			auto At = [&](double Zz) {
				Tone T = Varied(Stave, 0.88 + 0.2 * Unit(Own), 0.0);
				T = Mixed(T, Rgb(122, 98, 74), 0.4 * Smooth(0.55, 0.95, Mottle(5.0 * A, 0.16 * Zz, 0.6, Key ^ 0x31)));
				T = Mixed(T, Rgb(92, 92, 70), 0.45 * Smooth(2.4, 0.2, Zz));
				T.Made = Stave.Made;
				return T;
			};
			Band(R0, Z, R0, Ze, K, At(Z), At(Ze));
		}
	const Tone Iron = Rgb(84, 74, 66), Zinc = Rgb(128, 128, 124);
	if (Lod < 2)
		for (double Z = 0.5; Z < 12.4; Z += Lod == 0 ? 0.78 : 1.56)
			for (int K = 0; K < Round; ++K) Band(R0 + 0.03, Z, R0 + 0.03, Z + 0.05, K, Iron, Iron);
	const double Rs[5] = { 2.2, 2.0, 1.45, 0.75, 0.05 }, Zs[5] = { 12.45, 13.1, 13.75, 14.15, 14.3 };
	for (int I = 0; I < 4; ++I)
		for (int K = 0; K < Round; ++K)
		{
			const double Lit = 0.86 + 0.24 * Unit(Hash(Key ^ 0xD03E, K / 2, I));
			Band(Rs[I], Zs[I], Rs[I + 1], Zs[I + 1], K, Varied(Zinc, Lit, 0.0), Varied(Zinc, Lit, 0.0));
		}
	// (the chute: a wooden half pipe with its little roof)
	W.Box(0.0, -2.38, 5.5, 0.42, 0.36, 7.3, 0.0, Wearing(Rgb(136, 126, 110), LandField::OfBoards));
	W.Box(0.0, -2.4, 12.86, 0.5, 0.46, 0.05, 0.0, Zinc);
}
