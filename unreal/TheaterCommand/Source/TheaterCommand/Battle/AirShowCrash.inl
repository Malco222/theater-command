// A plane going down may hit another, and the others see it coming (Show::SetCrashes, 25 December 2026). Included at the
// end of AirShow.cpp, inside namespace AirShow, after AirShowHitRun.inl; the calls to it stand in AirShow.cpp, each behind
// bCrashes.
//
// Brian, of the bombers' boxes: "if a plane is spiring out of of formation and going down it can hit and take down
// another plane", "have the other planes aware and try to avoid if possible", "but have the physics be real that they can
// hit each other", "enemy planes going down can take out bombers to if they cant control it".
//
// Whether a way down strikes a bomber, and that she had no time to get clear, is the battle's to say (src/battle/air/
// crash.ts flies it down through the box; the loss that strikes says so, "strikes", and the bomber struck is a loss of her
// own, "struck" by its number). Which of the drawn bombers fell first is the scene's, by whose guns were on her, so where
// the two were in the box is not the battle's to say either. So:
// - the way down is laid from where the scene has it to the bomber of the box it comes nearest to by itself, at the moment
//   that asks the least of it, and bent there, a little all the way, as an aircraft out of trim slews off;
// - her loss waits until the two airframes touch, and then what breaks is worked out as they go through one another (Grind):
//   the energy they meet with, by their weights and how fast the one goes past the other, spent tearing whichever of the two
//   parts is the weaker there. So a bomber that comes down on a wing tears it off and leaves its own there, and a fighter
//   diving into a fuselage goes through it and she breaks in two (Brian, the same day, of the first film of it: "when the
//   bomber hits the other bomber it should have ripped off the wing not the tail", "use the physics to make it realistic",
//   "that german fighter should have ripped through the middle of the bomber in half");
// - the others' pilots see what is coming down at them after the time a pilot takes, and get out of its way as hard as a
//   heavy bomber can; then they come back to their places.
//
// How hard a bomber gets out of the way (38 degrees of bank, 32 degrees of roll a second, 6 m/s2 up or down) and how long
// her pilot takes to see it (a third of a second to a second and a quarter, by how good he is) are chosen here by eye for a
// loaded heavy bomber, slow in the roll, with room to spare under what her wings bear; they are not measured figures.

	namespace
	{
		/** The least distance between two straight pieces, each from its middle half along H either way, the middle of the
		 * line across them there, how far along each that is (-1 to 1), and
		 * the way from the second to the first there. */
		double PiecesApart(const Vec& C1, const Vec& H1, const Vec& C2, const Vec& H2, Vec& Between, double* On1 = nullptr, double* On2 = nullptr, Vec* Apart = nullptr)
		{
			const Vec R = C1 - C2;
			const double A = std::max(H1.Dot(H1), 1e-9), E = std::max(H2.Dot(H2), 1e-9), B = H1.Dot(H2), C = H1.Dot(R), F = H2.Dot(R), D = A * E - B * B;
			double S = D > 1e-9 ? Clamp((B * F - C * E) / D, -1.0, 1.0) : 0.0;
			const double T = Clamp((B * S + F) / E, -1.0, 1.0);
			S = Clamp((B * T - C) / A, -1.0, 1.0);
			const Vec P1 = C1 + H1 * S, P2 = C2 + H2 * T;
			Between = (P1 + P2) * 0.5;
			if (On1) *On1 = S;
			if (On2) *On2 = T;
			if (Apart) *Apart = P1 - P2;
			return Len(P1 - P2);
		}

		/** An aircraft as two straight pieces: her fuselage, and her wing across it a little ahead of its middle. */
		struct Frame
		{
			Vec Body, HalfBody, Wing, HalfWing;
			double Thick = 1.0;
			Frame(const Vec& P, double Hdg, double Gam, double Bank, double Long, double Span, double BodyThick)
			{
				const Vec F = Ahead(Hdg, Gam), R0 = RightOf(Hdg), U0 = R0.Cross(F);
				const Vec R = R0 * std::cos(Bank) - U0 * std::sin(Bank);
				Body = P;
				HalfBody = F * (0.5 * Long);
				Wing = P + F * (0.12 * Long);
				HalfWing = R * (0.5 * Span);
				Thick = 0.5 * BodyThick;
			}
		};
		constexpr double WingThick = 0.35; // (half a wing's depth and what stands out of it, metres)

		// What two airframes do to one another. An airframe is its fuselage and its wing, the wing as deep as its chord. There
		// are two ways for it to give:
		// - torn through: that costs what crushing its metal takes, about 20 kJ a kilogram, the order of what riveted light alloy
		//   takes up as it folds and tears, for as many kilograms as the other makes a gash wide;
		// - and a wing struck from above or below snaps, for far less: it is built to bear some three times her weight more than
		//   it does in level flight, and bends about a tenth of her span at its tip before it goes.
		// The weights are their loaded weight by the square of their span, near enough for all of them (a B-17 25 t, a Lancaster
		// 24 t, a He 111 13 t; a Bf 109 2.8 t, a Fw 190 3.2 t, a P-51 3.7 t). About a ninth of it is wing, thinning to its tip; the
		// fuselage with what is in it a sixth of a bomber and, with its engine, near half of a fighter, twice as strong where the
		// wing goes through and an empty shell, half as strong, behind it. The shares and the 20 kJ are chosen here, from what such aircraft are like; none is a measured
		// figure of one of these types.
		constexpr double CrushJ = 20000.0, WingShare = 0.11, BodyShare = 0.16, BodyShareFtr = 0.45, HeartStrong = 2.2, RearStrong = 0.55, SnapG = 3.0;
		/** A fuselage torn this far through does not hold in the air. */
		constexpr double WeakShare = 0.25;
		/** Two bombers that have broken one another: slower than SlideBy past each other (m/s) their torn metal no longer holds
		 * them, and it springs them apart at SpringTo (m/s), SpringPull (m/s2) at the most. From there the air has them, each
		 * broken her own way, and takes them from one another, no slower than PartBy (m/s), until they are ApartTo apart skin to
		 * skin. By eye: neither may stay inside the other as they go down, nor the two fall as one (26 December: they had, at
		 * 3 m/s from one another, one before the other in the picture for three seconds). */
		constexpr double SlideBy = 16.0, SpringTo = 19.0, SpringPull = 75.0, PartBy = 9.0, ApartTo = 16.0, PartS = 3.0;
		/** Their tearing is told so often (air seconds), for the metal, the dust and the petrol it throws out. */
		constexpr double TellTear = 0.045;
		enum Zone : int { ZoneStar, ZonePort, ZoneRear, ZoneHeart, ZoneNose };

	}

	/** An aircraft as what another tears through. */
	struct Hulk
	{
		Vec P, F, R, U;
		double Mass = 1.0, Span = 1.0, Long = 1.0, Thick = 0.5, Chord = 1.0, WingX = 0.0, BodyMass = 1.0;
		double Port = 0.5, Star = 0.5, Astern = 0.5; // (what is left of its wings and its fuselage, shares of the span and the length)

		/** The middle of what is left of its wing Fore of a chord ahead of the wing's own middle, and half of it. */
		void Wing(double Fore, Vec& C, Vec& H) const
		{
			C = P + F * (WingX + Fore * Chord) + R * (0.5 * (Star - Port) * Span);
			H = R * (0.5 * (Star + Port) * Span);
		}
		void Body(Vec& C, Vec& H) const
		{
			C = P + F * (0.5 * (0.5 - Astern) * Long);
			H = F * (0.5 * (0.5 + Astern) * Long);
		}
		/** Which part of it a place is: at a share of its span out, or of its length ahead. */
		int ZoneOf(bool bWing, double At) const
		{
			if (bWing) return std::fabs(At) <= 0.07 ? ZoneHeart : At > 0.0 ? ZoneStar : ZonePort;
			const double Off = At * Long - WingX;
			return Off < -0.6 * Chord ? ZoneRear : Off < 0.6 * Chord ? ZoneHeart : ZoneNose;
		}
		/** How wide a gash it makes, going Way (a metre long) across something that lies along Lies. */
		double Broad(bool bWing, const Vec& Way, const Vec& Lies) const
		{
			const double Same = std::fabs((bWing ? R : F).Dot(Lies)), Across = bWing ? std::max(0.5, Chord * (0.15 + 0.85 * std::fabs(Way.Dot(U)))) : 2.0 * Thick;
			return Across * (1.0 - Same) + 0.2 * (bWing ? Span : Long) * Same;
		}
		/** What it takes to part it there, joules, by one that comes Way and makes a gash Wide metres wide; and how far that one
		 * has to come for it, metres. */
		double Need(bool bWing, double At, const Vec& Way, double Wide, double& Far) const
		{
			if (bWing)
			{
				const double Cut = CrushJ * WingShare * Mass / Span * 1.6 * (1.0 - 1.5 * std::min(0.5, std::fabs(At))) * (ZoneOf(true, At) == ZoneHeart ? HeartStrong : 1.0) * Wide;
				const double Through = std::max(0.4, Chord * (0.15 + 0.85 * std::fabs(Way.Dot(F))));
				Far = Through;
				if (ZoneOf(true, At) == ZoneHeart) return Cut;
				// (the load that breaks it, laid on as far out as it is struck, times half the way it gives there)
				const double Level = Way.Dot(U) * Way.Dot(U), Gives = 0.2 * Span * std::fabs(At);
				const double Snap = std::min(Cut, SnapG * 0.5 * Mass * Gee * 0.21 / std::fabs(At) * 0.5 * Gives);
				Far = Through * (1.0 - Level) + Gives * Level;
				return Cut * (1.0 - Level) + Snap * Level;
			}
			// (from the side as wide as the gash, and end on all of it)
			const double End = std::fabs(Way.Dot(F)) * std::fabs(Way.Dot(F)), Strong = ZoneOf(false, At) == ZoneHeart ? HeartStrong : ZoneOf(false, At) == ZoneRear ? RearStrong : 1.0;
			Far = 2.0 * Thick * (1.0 - End) + Long * End;
			return CrushJ * BodyMass * (Strong * Wide / Long * (1.0 - End) + End);
		}
		/** Where a wing struck At goes, as shares of her span: cut, there; snapped, where the blow's leverage is the most for what
		 * the wing bears, which thins out to its tip. */
		static double PartsAt(double At, double Level)
		{
			const double Out = std::fabs(At);
			return Clamp(Out + (2.0 * Out - 0.5 - Out) * Level, 0.17, 0.36);
		}
	};

	namespace
	{
		/** Where a part of one touches a part of the other: how far apart (skin to skin, metres), the place, and how far out or
		 * ahead that is on each. */
		struct Contact
		{
			double Gap = 1e9, On[2] = { 0.0, 0.0 };
			bool bWing[2] = { false, false };
			Vec At, Apart;
			double Thick = 1.0; // (how far apart the middles of the two may be and still touch)
			/** How squarely the one meets the other, going Way: 1 full on or already deep in it, little where it slides along. */
			double Square(const Vec& Way) const
			{
				const double L = Len(Apart), Out = Clamp(L / Thick, 0.0, 1.0);
				return L < 1e-6 ? 1.0 : 1.0 - Out * (1.0 - std::max(0.1, std::fabs(Apart.Dot(Way)) / L));
			}
		};

		/** The four of them, fuselage and wing of each; the least gap of all. */
		double Touching(const Hulk& A, const Hulk& B, Contact (&Out)[4])
		{
			constexpr double Lines[3] = { -0.35, 0.0, 0.35 };
			double Least = 1e9;
			for (int K = 0; K < 4; ++K)
			{
				Contact& Best = Out[K];
				Best = Contact();
				Best.bWing[0] = (K & 1) != 0;
				Best.bWing[1] = (K & 2) != 0;
				for (int I = 0; I < (Best.bWing[0] ? 3 : 1); ++I) for (int J = 0; J < (Best.bWing[1] ? 3 : 1); ++J)
				{
					Vec Ca, Ha, Cb, Hb, At, Apart;
					double Sa = 0.0, Sb = 0.0;
					if (Best.bWing[0]) A.Wing(Lines[I], Ca, Ha); else A.Body(Ca, Ha);
					if (Best.bWing[1]) B.Wing(Lines[J], Cb, Hb); else B.Body(Cb, Hb);
					const double Thick = (Best.bWing[0] ? WingThick : A.Thick) + (Best.bWing[1] ? WingThick : B.Thick), Gap = PiecesApart(Ca, Ha, Cb, Hb, At, &Sa, &Sb, &Apart) - Thick;
					if (Gap >= Best.Gap) continue;
					Best.Gap = Gap;
					Best.At = At;
					Best.Apart = Apart;
					Best.Thick = Thick;
					Best.On[0] = Best.bWing[0] ? 0.5 * (A.Star - A.Port) + 0.5 * (A.Star + A.Port) * Sa : 0.5 * (0.5 - A.Astern) + 0.5 * (0.5 + A.Astern) * Sa;
					Best.On[1] = Best.bWing[1] ? 0.5 * (B.Star - B.Port) + 0.5 * (B.Star + B.Port) * Sb : 0.5 * (0.5 - B.Astern) + 0.5 * (0.5 + B.Astern) * Sb;
				}
				Least = std::min(Least, Best.Gap);
			}
			return Least;
		}

		/** The aircraft as such a pair: her size, how she stands (her own three ways), and what is left of her. */
		Hulk HulkOf(const Shape& Form, bool bFighter, int Gone, double GoneAt, const Vec& P, const Vec& F, const Vec& R, const Vec& U)
		{
			Hulk H;
			H.P = P;
			H.F = F;
			H.R = R;
			H.U = U;
			H.Span = std::max(1.0, Form.Span);
			H.Long = std::max(1.0, Form.Long);
			H.Thick = 0.5 * Form.Body;
			H.Mass = (bFighter ? 29.0 : 25.0) * H.Span * H.Span;
			H.BodyMass = H.Mass * (bFighter ? BodyShareFtr : BodyShare);
			H.Chord = H.Span * (bFighter ? 0.17 : 0.135);
			// (a bomber's wing lies behind her engines' noses, where her file says where those are)
			H.WingX = 0.12 * H.Long;
			if (!bFighter && Form.Engines.size() >= 2)
			{
				double Ahead_ = 0.0;
				for (const Vec& E : Form.Engines) Ahead_ += E.X / static_cast<double>(Form.Engines.size());
				H.WingX = std::max(H.WingX, Ahead_ - 0.9 * H.Chord);
			}
			if (Gone & PartStarboard) H.Star = GoneAt;
			if (Gone & PartPort) H.Port = GoneAt;
			if (Gone & PartTail) H.Astern = 0.17;
			return H;
		}

		/** Something of a number's own between 0 and 1, the same each time: no throw of the show's dice. */
		double OwnShare(int Key, int Salt)
		{
			const double X = std::sin(Key * 12.9898 + Salt * 78.233) * 43758.5453;
			return X - std::floor(X);
		}

		/** A place on a way, T seconds along it; straight on past its end. */
		Vec Along(const std::vector<Vec>& Way, double Step, double T)
		{
			if (Way.empty()) return Vec();
			if (Way.size() < 2) return Way.front();
			const double At = std::max(0.0, T / Step);
			const size_t K = std::min(Way.size() - 2, static_cast<size_t>(At));
			return Way[K] + (Way[K + 1] - Way[K]) * (At - static_cast<double>(K));
		}
	}

	double Show::AirframesApart(const Craft& A, const Vec& Pa, const Craft& B, const Vec& Pb, Vec& Between)
	{
		const Frame Fa(Pa, A.Hdg, A.Gam, A.Bank, A.Form.Long, A.Form.Span, A.Form.Body), Fb(Pb, B.Hdg, B.Gam, B.Bank, B.Form.Long, B.Form.Span, B.Form.Body);
		Vec At;
		double Least = PiecesApart(Fa.Body, Fa.HalfBody, Fb.Body, Fb.HalfBody, Between) - Fa.Thick - Fb.Thick;
		const auto Try = [&](const Vec& C1, const Vec& H1, double T1, const Vec& C2, const Vec& H2, double T2)
		{
			const double D = PiecesApart(C1, H1, C2, H2, At) - T1 - T2;
			if (D < Least) { Least = D; Between = At; }
		};
		Try(Fa.Body, Fa.HalfBody, Fa.Thick, Fb.Wing, Fb.HalfWing, WingThick);
		Try(Fa.Wing, Fa.HalfWing, WingThick, Fb.Body, Fb.HalfBody, Fb.Thick);
		Try(Fa.Wing, Fa.HalfWing, WingThick, Fb.Wing, Fb.HalfWing, WingThick);
		return Least;
	}

	const Show::Meeting* Show::StruckNext(int Key) const
	{
		for (const auto& Pair : Meetings) if (!Pair.second.bOver && Pair.second.Victim == Key) return &Pair.second;
		return nullptr;
	}

	std::vector<Show::Collision> Show::CrashesToCome() const
	{
		std::vector<Collision> Them;
		for (const auto& Pair : Meetings)
		{
			const Meeting& M = Pair.second;
			if (!M.bOver && !M.bIn && M.Piece == 0)
			{
				Them.push_back({ M.Faller, M.Victim, M.At, M.In });
			}
		}
		return Them;
	}

	std::vector<Vec> Show::FallPath(const Craft& F, double Step, int N) const
	{
		std::vector<Vec> Way;
		Way.reserve(static_cast<size_t>(N) + 1);
		Way.push_back(F.P);
		Craft C = F;
		// (nothing of it seen: no smoke lit, nobody jumping, no blast later on)
		C.bLit = true;
		C.TrailKey = C.TrailKey2 = 0;
		C.BoomAt = -1.0;
		C.ChutesLeft = 0;
		C.FallDeck = 0.0;
		C.Shove = Vec();
		const int Fine = std::max(1, static_cast<int>(std::ceil(Step / 0.1 - 1e-9)));
		// (PilotFall moves nothing but the copy while bGhost stands)
		Show& Self = const_cast<Show&>(*this);
		bGhost = true;
		for (int K = 0; K < N; ++K)
		{
			for (int S = 0; S < Fine && C.P.Z > GroundAt(C.P.X, C.P.Y) + 40.0; ++S) Self.PilotFall(C, Step / Fine);
			Way.push_back(C.P);
		}
		bGhost = false;
		return Way;
	}

	Show::Craft Show::AsFalling(const Craft& From, const Event& E) const
	{
		// (as StartFall begins it, less what is seen of it)
		Craft C = From;
		const std::string How = E.How;
		C.Doing = Role::Fall;
		C.FallT = 0.0;
		C.Look = std::clamp(E.Look, 0, 3);
		C.Turn = E.Roll < 0 ? -1.0 : E.Roll > 0 ? 1.0 : (E.Hand < 0 ? -1.0 : E.Hand > 0 ? 1.0 : C.Hand);
		C.bHeavy = !C.bFighter;
		C.Ended = -1.0;
		C.Spin = 0.0;
		C.FallV = Velocity(C);
		C.FallHigh = C.P.Z - GroundAt(C.P.X, C.P.Y);
		C.FallZ0 = C.P.Z;
		C.FallV0 = Len(C.FallV);
		C.FallSteep = 0.0;
		C.Dur = E.Dur > 0.0 ? E.Dur : (C.bFighter ? 45.0 : 75.0);
		// (blown apart, its pieces go on as it went and drop: near enough a wing gone)
		C.Falling = How == "spin" ? FallHow::Spin : How == "flamer" ? FallHow::Flamer : How == "wing" || How == "explode" || How == "breakup" ? FallHow::Wing
		          : How == "tail" ? FallHow::Tail : How == "pilot" ? FallHow::Pilot : How == "glide" ? FallHow::Glide : FallHow::Burn;
		if (C.Falling == FallHow::Spin)
		{
			C.Spin = Wrap(C.Hdg - C.Turn * Pi * 0.5);
			const double Radius = C.Look < 2 ? 6.0 + C.Form.Span * 0.4 : 14.0 + C.Form.Span * 0.8;
			C.Axis = C.P - Vec(std::sin(C.Spin), std::cos(C.Spin), 0.0) * Radius;
			if (C.bHeavy) C.FallV = Vec(C.FallV.X * 0.5, C.FallV.Y * 0.5, std::min(C.FallV.Z, 0.0));
		}
		C.bCarry = true;
		C.CarryA = CarryOf(C);
		return C;
	}

	Vec Show::CarryOf(const Craft& C)
	{
		// (no harder than a pilot turns)
		const double L = Len(C.GunA);
		return L > 45.0 ? C.GunA * (45.0 / L) : C.GunA;
	}

	double Show::EasiestMeeting(const Craft& F, const std::vector<Vec>& Way, int Box, double Soonest, Meeting& M, bool bLay) const
	{
		// (of each bomber, and each place on her, the moment that asks the least)
		struct Way_ { double Score = 1e9, Pull = 1e9, In = 0.0, Across = 0.0; int Key = 0; Vec Aim, Need, Past; };
		std::vector<Way_> Ways;
		const int First = std::max(4, static_cast<int>(std::ceil(Soonest / WayStep)));
		for (int Key : LiveOf(Box))
		{
			const Craft& V = *Find(Key);
			if (V.bFighter || V.Key == F.Key || V.Doing != Role::Slot || V.StragId >= 0 || !V.bShown || V.ShotOn != 0 || StruckNext(Key)) continue;
			// (where on her: either wing halfway out, her fuselage behind the wing, her middle)
			const double W = V.Form.Span, L = V.Form.Long;
			const double Wx = HulkAs(V).WingX;
			const Vec Fore = FromOwn(V, Vec(1.0, 0.0, 0.0)); // (a blow along her fuselage has all of it to go through)
			const Vec Aims[4] = { Vec(Wx, W * 0.25, 0.0), Vec(Wx, -W * 0.25, 0.0), Vec(-L * 0.15, 0.0, 0.0), Vec(-L * 0.03, 0.0, 0.0) };
			// (one bomber coming down on another meets the most of her in her wings, twice as wide as she is long; a fighter that
			// dives goes for the middle of her: each a little sooner than the rest)
			const double Rather[4] = { F.bFighter ? 3.0 : 0.0, F.bFighter ? 3.0 : 0.0, F.bFighter ? 0.0 : 5.0, F.bFighter ? 0.5 : 5.0 };
			const Vec Vv = Velocity(V);
			for (int A = 0; A < 4; ++A)
			{
				const Vec On = V.P + FromOwn(V, Aims[A]);
				Way_ W_;
				for (int K = First; K < static_cast<int>(Way.size()); ++K)
				{
					const double T = K * WayStep;
					const Vec Need = On + Vv * T - Way[static_cast<size_t>(K)];
					const double Pull = 3.0 * Len(Need) / (T * T);
					// (the way it goes past her then: one that only drifts onto her is no blow; and the sooner the better, for
					// her loss waits on it)
					const Vec Past = (Way[static_cast<size_t>(K)] - Way[static_cast<size_t>(K - 1)]) * (1.0 / WayStep) - Vv + Need * (1.5 / T);
					const double Across = Len(Past - Fore * Past.Dot(Fore));
					const double Score = Pull + 0.7 * T + 0.35 * std::max(0.0, 14.0 - Len(Past)) + Rather[A] + (F.bFighter ? 0.08 * std::max(0.0, 90.0 - Across) : 0.0);
					if (Score >= W_.Score) continue;
					W_ = { Score, Pull, T, Across, Key, Aims[A], Need, Past };
				}
				if (W_.Key) Ways.push_back(W_);
			}
		}
		M.Box = Box;
		M.Pull = 1e9;
		if (Ways.empty()) return M.Pull;
		std::sort(Ways.begin(), Ways.end(), [](const Way_& A, const Way_& B) { return A.Score < B.Score; });
		// (the least of them that comes near no other bomber on the way, its nose down along that way unless it tumbles; if
		// none is, the one that keeps the farthest from them, where that is still 20 ft; else the least)
		const bool bTumbles = F.Falling == FallHow::Wing || F.Falling == FallHow::Spin || (F.Falling == FallHow::Tail && !F.bHeavy);
		Craft Then = F;
		const auto Room = [&](const Way_& To)
		{
			double Gap = CrashApartM;
			Vec At;
			for (const auto& Pair : Crafts)
			{
				const Craft& Q = Pair.second;
				if (Q.bFighter || !Q.bShown || Q.Key == To.Key || Q.Key == F.Key || (Q.Doing != Role::Slot && Q.Doing != Role::Straggle)) continue;
				const Vec Qv = Velocity(Q);
				const double Far = 0.5 * std::hypot(Q.Form.Span, Q.Form.Long) + 0.5 * std::hypot(F.Form.Span, F.Form.Long) + CrashApartM;
				Vec Was = F.P;
				for (double T = 0.1; T < To.In + 0.5; T += 0.1)
				{
					const double S = std::min(1.0, T / To.In);
					const Vec Pf = Along(Way, WayStep, T) + To.Need * (S * S * (1.5 - 0.5 * S)), Pq = Q.P + Qv * T;
					const Vec Go = Pf - Was;
					Was = Pf;
					if (Len(Pf - Pq) >= Far) continue;
					if (!bTumbles) Then.Gam = std::atan2(Go.Z, std::max(1e-6, Flat(Go)));
					Gap = std::min(Gap, AirframesApart(Then, Pf, Q, Pq, At));
					if (Gap <= 0.0) return Gap;
				}
			}
			return Gap;
		};
		// (not one that asks far more, for that)
		const double Most = std::max(PullMost(F), 1.5 * Ways[0].Pull);
		size_t Firsts = Ways.size();
		if (F.bFighter)
		{
			// (of the easiest two dozen, those first that come at her fuselage with nothing of her wing before it)
			const auto Clean = [&](const Way_& To)
			{
				const Craft& V = *Find(To.Key);
				const Vec Go = To.Past + Velocity(V);
				Then.Gam = bTumbles ? F.Gam : std::atan2(Go.Z, std::max(1e-6, Flat(Go)));
				Hulk A = HulkAs(Then);
				const Hulk B = HulkAs(V);
				const Vec On = V.P + FromOwn(V, To.Aim);
				const double Step = 1.6 / std::max(10.0, Len(To.Past));
				Contact All[4];
				for (int K = -24; K <= 3; ++K)
				{
					A.P = On + To.Past * (K * Step);
					const double Gap = Touching(A, B, All);
					if (Gap > 0.0) continue;
					for (const Contact& Each : All) if (Each.Gap <= Gap) return !Each.bWing[1] && Each.On[1] > -0.34 && Each.On[1] < 0.1;
				}
				return false;
			};
			Firsts = static_cast<size_t>(std::stable_partition(Ways.begin(), Ways.begin() + static_cast<std::ptrdiff_t>(std::min<size_t>(bLay ? 24 : 8, Ways.size())), [&](const Way_& W) { return W.Pull <= Most && Clean(W); }) - Ways.begin());
		}
		size_t Take = 0;
		double Widest = CrashClearM;
		M.bClear = false;
		for (size_t K = 0; K < Ways.size() && Widest < CrashApartM; ++K)
		{
			if (K == Firsts && M.bClear) break;
			if (Ways[K].Pull > Most) continue;
			const double Gap = Room(Ways[K]);
			if (Gap <= Widest) continue;
			Widest = Gap;
			Take = K;
			M.bClear = true;
		}
		M.Victim = Ways[Take].Key;
		M.In = Ways[Take].In;
		M.Aim = Ways[Take].Aim;
		M.Pull = Ways[Take].Pull;
		M.Across = Ways[Take].Across;
		M.bClean = F.bFighter && Take < Firsts;
		return M.Pull;
	}

	bool Show::Strikes(const Event& E) const
	{
		if (!bCrashes || E.StrikesBox < 0 || E.Fid < 0 || E.Strag >= 0 || E.What != "air:lost") return false;
		const auto M = Meetings.find(E.Fid);
		return M == Meetings.end() || !M->second.bOver;
	}

	double Show::StrikesEasily(const Event& E, const Craft& C, double Lead) const
	{
		if (C.StragId >= 0 || (C.bFighter ? C.Doing != Role::Fight : C.Doing != Role::Slot)) return 1e9;
		std::pair<double, double>& Kept = StrikeEase.try_emplace({ E.Fid, C.Key }, -1e9, 1e9).first->second;
		if (AirT - Kept.first < 0.25) return Kept.second;
		Craft F = AsFalling(C, E);
		F.P += Velocity(C) * Lead;
		// (and the box flown on as long: the two in its frame)
		const auto Box = Now.find(E.StrikesBox);
		if (Box != Now.end()) F.P = F.P - Ahead(Box->second.Face) * (Box->second.Speed * Lead);
		if (F.Falling == FallHow::Spin) F.Axis += F.P - C.P;
		Meeting M;
		Kept = { AirT, EasiestMeeting(F, FallPath(F, WayStep, 50), E.StrikesBox, StruckIn(E), M) };
		if (C.bFighter)
		{
			// (a fighter that would only drift onto her is no blow that takes a bomber down: sooner another of them who comes
			// across her fast, the less so the longer the loss has waited)
			double Waited = 0.0;
			for (const Held& H : Later) if (H.E.Fid == E.Fid) Waited = AirT - H.Since;
			// (and sooner one whose way down ends in her fuselage than one that would only take a wing with it)
			Kept.second += (0.35 * std::max(0.0, 75.0 - M.Across) + (M.bClean ? 0.0 : 14.0)) * Clamp(1.0 - Waited / 45.0, 0.0, 1.0);
		}
		return Kept.second;
	}

	bool Show::StrikesOwed(int Unit, int Box) const
	{
		const auto Owes = [&](const Event& E) { return E.StrikesBox == Box && E.Unit == Unit && Strikes(E); };
		return std::any_of(Later.begin(), Later.end(), [&](const Held& H) { return Owes(H.E); })
		    || std::any_of(Booked.begin(), Booked.end(), [&](const Shot& S) { return !S.bDone && Owes(S.E); });
	}

	bool Show::AnyStrikes(const Event& E) const
	{
		// (as PickToFall has them: none another burst is on or another is about to strike, nor the one painted as its ace)
		const auto Painted = PaintedAce.find(E.Unit);
		int Ace = -1;
		if (Painted != PaintedAce.end() && !AceGone.count(E.Unit) && E.AceDown != Painted->second)
			if (const auto L = FirstOf.find(E.Unit); L != FirstOf.end()) Ace = L->second;
		for (int Key : LiveOf(E.Unit))
		{
			const Craft& C = *Find(Key);
			if (Key != Ace && C.ShotOn == 0 && !StruckNext(Key) && StrikesEasily(E, C, 0.0) <= PullMost(C)) return true;
		}
		return false;
	}

	void Show::LayMeeting(Craft& C, const Event& E)
	{
		Meeting M;
		M.Faller = C.Key;
		M.Box = E.StrikesBox;
		if (C.Falling == FallHow::Explode || C.Falling == FallHow::Breakup)
		{
			// (blown apart: the biggest of its pieces that drops, as SmallThings flies it)
			const Thing* Big = nullptr;
			for (const Thing& T : Small) if (T.Kind == ThingKind::Piece && T.Key / 8 == C.Key && T.Age <= 0.0 && T.Flutter <= 0.0 && (!Big || T.Size > Big->Size)) Big = &T;
			if (Big)
			{
				M.Piece = Big->Key;
				Vec P = Big->At, V = Big->Vel;
				M.Way.push_back(P);
				for (int K = 0; K < 60; ++K)
				{
					V = V * (1.0 - 0.12 * WayStep) + Vec(0.0, 0.0, -Gee * WayStep);
					P += V * WayStep;
					M.Way.push_back(P);
				}
			}
		}
		else M.Way = FallPath(C, WayStep, 60);
		const double Pull = M.Way.empty() ? 1e9 : EasiestMeeting(C, M.Way, M.Box, StruckIn(E), M, true);
		Check.Meetings++;
		// (nobody it could come to: her loss is shown as it can be, ReleaseUnmet)
		M.bOver = M.Victim == 0 || Pull > (M.Piece ? 1.6 * MeetPullFtr : BendMost(C));
		M.At = AirT + M.In;
		Meetings[E.Fid] = M;
		for (Held& H : Later) if (H.Crash == E.Fid) H.At = M.bOver ? AirT : M.At + 1.5;
		if (bBail && !M.bOver) JumpBefore(M);
	}

	namespace
	{
		constexpr double LeapS = 1.2, StayS = 1.6; // he is out so long before the two meet, or no sooner than so long after
		constexpr double CutS = 3.0;               // the first out of a half of one cut in two, after she was
		constexpr double NextS = 0.5;              // and one after another
	}

	void Show::JumpBefore(const Meeting& M)
	{
		// (nobody is seen to come to harm: a fighter's pilot, who would have jumped as he struck her, or been thrown out of the
		// fire after, jumps in good time; his canopy opens when the battle says, as ever)
		Craft* C = Find(M.Faller);
		if (!C || M.Piece) return;
		double Before = -10.0;
		for (size_t K = 0; K < C->BailAt.size(); ++K)
		{
			double& At = C->BailAt[K];
			if (static_cast<int>(K) >= C->BailNext)
			{
				const double Meets = C->FallT + std::max(0.0, M.At - AirT);
				if (C->bFighter) At = std::min(At, std::max(C->FallT + 0.2, Meets - LeapS));
				At = std::max(At, Before + NextS);
				if (!C->bFighter && At > Meets - LeapS && At < Meets + StayS) At = Meets + StayS;
			}
			Before = At;
		}
	}

	void Show::JumpAfter(Craft& C)
	{
		double Next = C.HitHow == "cut" ? CutS : StayS;
		for (double& At : C.BailAt)
		{
			At = std::max(At, Next);
			Next = At + NextS;
		}
	}

	void Show::LetClear(double Dt)
	{
		for (size_t K = 0; K < Aboards.size();)
		{
			if (Aboards[K].When > AirT) { ++K; continue; }
			Thing T = Aboards[K].Him;
			const double Stayed = AirT - Aboards[K].Since;
			Aboards.erase(Aboards.begin() + static_cast<long>(K));
			AirBail::Man& M = T.Man;
			// (out of the half he is in: every third man out of the tail)
			const int Half = M.Nth % 3 == 2 ? PartTail : PartBody;
			const auto P = std::find_if(Small.begin(), Small.end(), [&M, Half](const Thing& S) { return S.Kind == ThingKind::Piece && S.Key / 8 == M.From && (S.Part & Half); });
			const double High = P == Small.end() ? 0.0 : P->At.Z - GroundAt(P->At.X, P->At.Y);
			if (High < 100.0) { Check.BailsNone++; continue; }
			const Vec Side = (P->Vel.Cross(Vec(0.0, 0.0, 1.0))).Unit(Vec(1.0, 0.0, 0.0)) * (M.Nth % 2 == 0 ? 1.0 : -1.0);
			T.At = P->At + Side * 2.0 + Vec(0.0, 0.0, 1.0);
			T.Vel = P->Vel * 0.96 + Side * 5.0;
			T.Deck = DeckFor(T.At);
			M.Opens = PullsIn(High, std::max(12.0, -T.Vel.Z), std::max(AirBail::OpenS + 0.1, M.Opens - Stayed)) + Dt;
			M.bPlate = false;
			Small.push_back(T);
			Check.BailsOut++;
		}
	}

	bool Show::LayAgain(Meeting& M, const Craft& C)
	{
		// (the one it was laid to is gone, shot down herself: another, from where it is now)
		if (M.Piece) return false;
		M.Way = FallPath(C, WayStep, 50);
		M.Victim = 0;
		const double Pull = EasiestMeeting(C, M.Way, M.Box, 0.8, M, true);
		if (M.Victim == 0 || Pull > BendMost(C)) return false;
		M.Clock = 0.0;
		M.At = AirT + M.In;
		M.bWas = false;
		if (bBail) JumpBefore(M);
		return true;
	}

	namespace
	{
		/** The pull that brings one Need metres off where it is to be in Left seconds there, least all the way (it dies away as
		 * it gets there), no harder than Most. */
		Vec PullTo(const Vec& Need, double Left, double Most)
		{
			const Vec A = Need * (3.0 / (Left * Left));
			const double L = Len(A);
			return L > Most ? A * (Most / L) : A;
		}
	}

	void Show::BendToMeet(Craft& C, double Dt)
	{
		for (auto& Pair : Meetings)
		{
			Meeting& M = Pair.second;
			if (M.bIn && M.Faller == C.Key)
			{
				// (tearing through her: as it goes, less what that has taken from it, Grind)
				const Vec Step = C.Shove * Dt;
				C.P += Step;
				if (C.Falling == FallHow::Spin) C.Axis += Step;
				return;
			}
			if (M.bOver || M.Faller != C.Key || M.Piece) continue;
			const Craft* V = Find(M.Victim);
			if ((!V || !Live(*V) || V->Doing != Role::Slot) && LayAgain(M, C)) V = Find(M.Victim);
			if (!V || !Live(*V)) break; // (MeetNow ends it)
			M.Clock += Dt;
			const double Left = std::max(0.2, M.In - M.Clock);
			// (where it will be by itself from here on, and where she will be)
			const Vec Go = Along(M.Way, WayStep, M.Clock + Left) - Along(M.Way, WayStep, M.Clock);
			const Vec Need = V->P + FromOwn(*V, M.Aim) + Velocity(*V) * Left - (C.P + Go + C.Shove * Left);
			const double Most = BendMost(C) * (Left < 0.7 ? 1.6 : 1.0);
			const Vec Pull = PullTo(Need, Left, Most);
			if (Left > 0.7) Check.MeetPull = std::max(Check.MeetPull, Len(Pull));
			C.Shove += Pull * Dt;
			const Vec Step = C.Shove * Dt;
			C.P += Step;
			if (C.Falling == FallHow::Spin) C.Axis += Step;
			return;
		}
		C.bCarry = false;
		// (what bent it, or a blow, dying away in the air)
		if (C.Shove.Dot(C.Shove) < 1e-6) return;
		const Vec Step = C.Shove * Dt;
		C.P += Step;
		if (C.Falling == FallHow::Spin) C.Axis += Step;
		C.Shove = C.Shove * std::exp(-Dt / 1.8);
	}

	void Show::MeetNow(double Dt)
	{
		for (auto& Pair : Meetings)
		{
			Meeting& M = Pair.second;
			if (M.bIn)
			{
				Grind(Pair.first, M, Dt);
				continue;
			}
			if (M.bOver) continue;
			Craft* V = Find(M.Victim);
			Thing* P = nullptr;
			if (M.Piece) for (Thing& T : Small) if (T.Key == M.Piece && T.Kind == ThingKind::Piece) P = &T;
			const Craft* C = Find(M.Faller);
			const bool bThere = M.Piece ? P != nullptr : C && C->Doing == Role::Fall && C->bShown && C->Ended < 0.0;
			const auto Over = [&]()
			{
				M.bOver = true;
				if (P) P->bMeeting = false;
				for (Held& H : Later) if (H.Crash == Pair.first) H.At = AirT;
			};
			if (!bThere || !V || !Live(*V)) { Over(); continue; }
			Vec Now_ = M.Piece ? P->At : C->P;
			if (M.Piece)
			{
				M.Clock += Dt;
				const double Left = std::max(0.2, M.In - M.Clock);
				const Vec Go = Along(M.Way, WayStep, M.Clock + Left) - Along(M.Way, WayStep, M.Clock);
				const Vec Free = Along(M.Way, WayStep, M.Clock);
				const Vec Need = V->P + FromOwn(*V, M.Aim) + Velocity(*V) * Left - (Free + M.Over + Go + M.OverVel * Left);
				M.OverVel += PullTo(Need, Left, MeetPullFtr * (Left < 0.7 ? 2.5 : 1.6)) * Dt;
				M.Over += M.OverVel * Dt;
				P->At = Free + M.Over;
				P->Vel = (Along(M.Way, WayStep, M.Clock + 0.1) - Free) * 10.0 + M.OverVel;
				P->bMeeting = true; // (SmallThings leaves its way to this)
				Now_ = P->At;
			}
			// (nor before the battle has told her loss)
			const bool bTold = std::any_of(Later.begin(), Later.end(), [&](const Held& H) { return H.Crash == Pair.first; });
			Vec Where, At;
			double Least = 1e9;
			const double Went = !M.Piece && M.bWas ? Len(Now_ - M.WasF - V->P + M.WasV) : 0.0;
			const int Subs = !M.Piece && M.bWas ? std::clamp(static_cast<int>(std::ceil(Went / 0.8)), 1, 12) : 1;
			double Took = 1.0;
			for (int K = 1; K <= Subs && Least > 0.0; ++K)
			{
				const double S = static_cast<double>(K) / Subs;
				const Vec Pf = Subs > 1 ? M.WasF + (Now_ - M.WasF) * S : Now_, Pv = Subs > 1 ? M.WasV + (V->P - M.WasV) * S : V->P;
				double D = 1e9;
				Took = S;
				if (M.Piece)
				{
					const Frame Fr(Pv, V->Hdg, V->Gam, V->Bank, V->Form.Long, V->Form.Span, V->Form.Body);
					const double R = std::min(4.0, 0.3 * P->Size);
					D = PiecesApart(Pf, Vec(), Fr.Body, Fr.HalfBody, At) - Fr.Thick - R;
					Vec AtWing;
					const double Dw = PiecesApart(Pf, Vec(), Fr.Wing, Fr.HalfWing, AtWing) - WingThick - R;
					if (Dw < D) { D = Dw; At = AtWing; }
				}
				else if (Len(Pf - Pv) < 0.6 * (C->Form.Span + V->Form.Span + C->Form.Long + V->Form.Long))
				{
					Hulk A = HulkAs(*C), B = HulkAs(*V);
					A.P = Pf;
					B.P = Pv;
					Contact All[4];
					D = Touching(A, B, All);
					for (const Contact& Each : All) if (Each.Gap <= D) At = Each.At;
				}
				if (D < Least) { Least = D; Where = At; }
			}
			// (touched within this step: what is left of it is the tearing's)
			const Vec FromF = M.bWas ? M.WasF + (Now_ - M.WasF) * Took : Now_, FromV = M.bWas ? M.WasV + (V->P - M.WasV) * Took : V->P;
			if (!M.Piece) { M.WasF = Now_; M.WasV = V->P; M.bWas = true; }
			// (past its time and still not quite there: near enough that the eye has them touch, or not at all)
			const bool bLate = M.Clock > M.In + 0.8;
			if (bTold && (Least <= 0.0 || (bLate && Least < 1.0)))
			{
				Check.MeetApart = std::max(Check.MeetApart, Least);
				if (P)
				{
					M.bOver = true;
					P->bMeeting = false;
					MeetPiece(Pair.first, M, *P, Where);
					continue;
				}
				// (her loss waits for what gives, a moment at the most)
				M.bIn = true;
				M.WasF = FromF;
				M.WasV = FromV;
				for (Held& H : Later) if (H.Crash == Pair.first) H.At = AirT + 5.0;
				Craft* F = Find(M.Faller);
				F->MetWith = V->Key;
				V->MetWith = F->Key;
				F->MetAt = V->MetAt = AirT;
				if (V->bDodging) Check.DodgesLate++;
				M.Hard = Len(FallVelocity(*F) - Velocity(*V));
				M.First = ToOwn(*V, Where - FromV);
				const double Ma = HulkAs(*F).Mass, Mb = HulkAs(*V).Mass;
				M.Has = 0.5 * Ma * Mb / (Ma + Mb) * M.Hard * M.Hard;
				Grind(Pair.first, M, 0.0);
			}
			else if (bLate)
			{
				Over();
			}
		}
	}

	Vec Show::FallVelocity(const Craft& C) const
	{
		const bool bRolls = C.Falling == FallHow::Wing || C.Falling == FallHow::Spin || (C.Falling == FallHow::Tail && !C.bHeavy);
		return (!bRolls ? Velocity(C) : C.Falling == FallHow::Spin ? C.FallV + Ahead(C.Hdg) * C.Spd : C.FallV) + C.Shove;
	}

	Hulk Show::HulkAs(const Craft& C) const
	{
		return HulkOf(C.Form, C.bFighter, C.Gone, C.GoneAt, C.P, FromOwn(C, Vec(1.0, 0.0, 0.0)), FromOwn(C, Vec(0.0, 1.0, 0.0)), FromOwn(C, Vec(0.0, 0.0, 1.0)));
	}

	bool Show::LoseHer(int Fid, Meeting& M, int Zone_, double At, const Vec& Where, const Vec& Blow)
	{
		const auto It = std::find_if(Later.begin(), Later.end(), [Fid](const Held& H) { return H.Crash == Fid; });
		Craft* V = Find(M.Victim);
		M.bOver = true;
		if (It == Later.end() || !V) return false;
		const Held H = *It;
		Later.erase(It);
		Band& B = Bands[H.E.Unit];
		B.Pending = std::max(0, B.Pending - 1);
		const Craft* C = Find(M.Faller);
		Check.MeetingsMet++;
		Check.MetBy.emplace_back(M.Faller, M.Victim);
		Check.MeetingsByFighters += !M.Piece && C && C->bFighter ? 1 : 0;
		Check.MeetLate = std::max(Check.MeetLate, AirT - H.Since);
		Checks::Blow Told;
		Told.By = M.Faller;
		Told.Her = M.Victim;
		Told.bFighter = C && C->bFighter;
		Told.bPiece = M.Piece != 0;
		Told.Speed = M.Hard;
		Told.Has = M.Has * 1e-6;
		Told.X = M.First.X;
		Told.Y = M.First.Y;
		for (int Z = 0; Z < 5; ++Z) Told.Torn[Z] = M.Torn[1][Z];
		Told.After = M.InT;
		V->HitSide = Zone_ == ZoneStar ? 1.0 : Zone_ == ZonePort ? -1.0 : 0.0;
		V->HitOut = At;
		V->HitHow = V->HitSide != 0.0 ? "wing" : Zone_ != ZoneRear ? "body" : M.First.X < -0.32 * V->Form.Long ? "tail" : "cut";
		Told.Lost = V->HitHow;
		Told.Side = V->HitSide;
		Check.Blows.push_back(Told);
		V->Shove = Blow;
		V->MetWith = M.Faller;
		V->MetAt = AirT;
		const int Key = V->Key;
		const Vec Hers = Velocity(*V);
		Release(H.E, Key, nullptr, false);
		// (what the blow itself throws out: a few plates of her skin, no more)
		V = Find(Key);
		if (V) Scraps(*V, Where, Hers + Blow * 1.5, 3);
		return true;
	}

	void Show::Scraps(const Craft& Of, const Vec& Where, const Vec& Way, int N)
	{
		for (int K = 0; K < N; ++K)
		{
			const double Ax = Roll.U(-1.0, 1.0), Ay = Roll.U(-1.0, 1.0), Az = Roll.U(-0.5, 0.5), Vx = Roll.U(-1.0, 1.0), Vy = Roll.U(-1.0, 1.0), Vz = Roll.U(-0.4, 1.0), Size = Of.Form.Span * Roll.U(0.05, 0.11);
			Piece(Of, 4 + K, Where + Vec(Ax, Ay, Az) * 1.5, Way * 0.8 + Vec(Vx, Vy, Vz) * 10.0, Size, K == 0 ? 10.0 : 0.0, nullptr, 25.0);
		}
	}

	void Show::MeetPiece(int Fid, Meeting& M, const Thing& P, const Vec& Where)
	{
		const Craft* C = Find(M.Faller);
		const Craft* V = Find(M.Victim);
		if (!C || !V) return;
		// (at once: what it weighs, how fast it comes, and what the part of her it strikes bears)
		const Hulk B = HulkAs(*V);
		const Vec On = ToOwn(*V, Where - V->P), W = P.Vel - Velocity(*V);
		const double Weighs = HulkAs(*C).Mass * (P.Part & PartBody ? 0.7 : P.Part ? 0.12 : 0.04), Speed = std::max(1.0, Len(W)), Has = 0.5 * Weighs * B.Mass / (Weighs + B.Mass) * Speed * Speed;
		const Vec Way = W * (1.0 / Speed);
		const bool bWing = std::fabs(On.Y) > 0.07 * B.Span;
		const double At = bWing ? On.Y / B.Span : On.X / B.Long;
		double Far = 0.0;
		const double Need = B.Need(bWing, At, Way, std::min(4.0, 0.4 * P.Size), Far);
		const int Z = B.ZoneOf(bWing, At);
		M.Hard = Speed;
		M.Has = Has;
		M.First = On;
		M.Torn[1][Z] = Has / Need;
		const double Level = Way.Dot(B.U) * Way.Dot(B.U);
		LoseHer(Fid, M, bWing || Has >= WeakShare * Need ? Z : static_cast<int>(ZoneNose), Hulk::PartsAt(At, Level), Where, W * (0.5 * Weighs / (Weighs + B.Mass)));
	}

	void Show::Grind(int Fid, Meeting& M, double Dt)
	{
		Craft* C = Find(M.Faller);
		Craft* V = Find(M.Victim);
		const auto Done = [&](bool bBlow)
		{
			M.bIn = false;
			M.bOver = true;
			// (her loss still owed, and nothing of her struck to be seen: shown as it can be)
			for (Held& H : Later) if (H.Crash == Fid) H.At = AirT;
			if (!bBlow || !C || !C->bFighter || C->Doing != Role::Fall || !C->bShown) return;
			// The fighter, through her, breaks up; on fire, it goes up in a ball of it.
			C->FallV = FallVelocity(*C);
			C->Shove = Vec();
			Emit(FxKind::FallStop, C->P, "boom", C->Key);
			BlowApart(*C, C->bLit || C->Look >= 2, 4);
		};
		if (!C || C->Doing != Role::Fall || !C->bShown || !V || (!M.bOver && !Live(*V))) return Done(false);
		M.InT += Dt;
		// (she is there to be torn while she flies, and as she falls until she is in two)
		const auto There = [&]() { return M.bOver ? V->Doing == Role::Fall && V->bShown && V->Falling != FallHow::Breakup && V->Falling != FallHow::Explode : Live(*V); };
		const Vec StepF = C->P - M.WasF, StepV = V->P - M.WasV;
		const double Went = Len(StepF - StepV);
		const int Subs = std::clamp(static_cast<int>(std::ceil(Went / 0.35)), 1, 24);
		bool bTouched = false;
		int Tears = 0;
		double Least = 1e9;
		Vec Vf = FallVelocity(*C), Vv = M.bOver ? FallVelocity(*V) : Velocity(*V) + M.Blow;
		for (int S = 1; S <= Subs && There(); ++S)
		{
			Hulk A = HulkAs(*C), B = HulkAs(*V);
			A.P = M.WasF + StepF * (static_cast<double>(S) / Subs);
			B.P = M.WasV + StepV * (static_cast<double>(S) / Subs);
			Contact All[4];
			Least = Touching(A, B, All);
			for (const Contact& Each : All)
			{
				if (Each.Gap < M.Nearest)
				{
					M.Nearest = Each.Gap;
					M.NearZone = B.ZoneOf(Each.bWing[1], Each.On[1]);
					M.NearAt = Hulk::PartsAt(Each.On[1], 0.5);
					M.NearWhere = Each.At;
				}
				if (Each.Gap > 0.0 || !There()) continue;
				bTouched = true;
				if (Tears < 2 && M.InT - M.Told >= TellTear)
				{
					// (what of hers gives, and how wide: a wing as deep as it is there, a fuselage as thick)
					Fx& Torn = Emit(FxKind::Tear, Each.At, std::string(), V->Key);
					Torn.Normal = Len(Each.Apart) > 0.05 ? Each.Apart * (1.0 / Len(Each.Apart)) : B.U;
					Torn.Vel = (Vf + Vv) * 0.5;
					Torn.Size = Each.bWing[1] ? B.Chord : 2.0 * B.Thick;
					Torn.Text = Each.bWing[1] ? "wing" : "body";
					++Tears;
				}
				const Vec W = Vf - Vv;
				const double Speed = Len(W);
				// (two bombers, once she has given way, are torn metal that lets the one slide on past the other)
				if (Speed < (M.bOver && !C->bFighter ? SlideBy : 1.0)) continue;
				const Vec Way = W * (1.0 / Speed);
				const int Za = A.ZoneOf(Each.bWing[0], Each.On[0]), Zb = B.ZoneOf(Each.bWing[1], Each.On[1]);
				double FarA = 1.0, FarB = 1.0;
				const double NeedA = A.Need(Each.bWing[0], Each.On[0], Way, B.Broad(Each.bWing[1], Way, Each.bWing[0] ? A.R : A.F), FarA);
				const double NeedB = B.Need(Each.bWing[1], Each.On[1], Way, A.Broad(Each.bWing[0], Way, Each.bWing[1] ? B.R : B.F), FarB);
				// The two press on one another with one force (little of it where they only slide along each other), and the weaker gives: what is torn is the force the weaker bears, over
				// the way they went, the more of it hers the weaker she is there.
				const double Fa = NeedA / FarA, Fb = NeedB / FarB, Pair_ = A.Mass * B.Mass / (A.Mass + B.Mass), Has = 0.5 * Pair_ * Speed * Speed;
				const double Spent = std::min(Has, std::min(Fa, Fb) * Each.Square(Way) * Went / Subs), Hers = Fa * Fa / (Fa * Fa + Fb * Fb);
				M.Torn[0][Za] += Spent * (1.0 - Hers) / NeedA;
				M.Torn[1][Zb] += Spent * Hers / NeedB;
				const double Slower = Speed - std::sqrt(std::max(0.0, Speed * Speed - 2.0 * Spent / Pair_));
				const Vec Fell = Way * (-Slower * B.Mass / (A.Mass + B.Mass)), Pushed = Way * (Slower * A.Mass / (A.Mass + B.Mass));
				C->Shove += Fell;
				Vf += Fell;
				Vv += Pushed;
				M.Blow += Pushed;
				if (M.bOver) V->Shove += Pushed;
				// What has given on the one that fell: a wing, or its tail.
				const double UpA = Way.Dot(A.U) * Way.Dot(A.U), UpB = Way.Dot(B.U) * Way.Dot(B.U);
				if (M.Torn[0][Za] >= 1.0 && !(M.Off[0] >> Za & 1) && Za <= ZoneRear)
				{
					M.Off[0] |= 1 << Za;
					TearOff(*C, Za, Hulk::PartsAt(Each.On[0], UpA), Vf, Each.At);
					Vf = FallVelocity(*C);
					A = HulkAs(*C);
				}
				// And on her: the first of it is her loss; the rest goes as she falls.
				if (M.Torn[1][Zb] >= 1.0 && !(M.Off[1] >> Zb & 1))
				{
					M.Off[1] |= 1 << Zb;
					const double At = Hulk::PartsAt(Each.On[1], UpB);
					if (!M.bOver)
					{
						if (!LoseHer(Fid, M, Zb == ZoneHeart ? static_cast<int>(ZoneRear) : Zb, At, Each.At, M.Blow)) return Done(false);
						C = Find(M.Faller);
						V = Find(M.Victim);
						if (!C || !V) return Done(false);
					}
					else if (Zb <= ZoneRear) TearOff(*V, Zb, At, FallVelocity(*V), Each.At);
				}
			}
		}
		if (Tears) M.Told = M.InT;
		M.WasF = C->P;
		M.WasV = V->P;
		// (one with its wing torn off by her comes on, nearer and nearer, till its fuselage is there)
		if (bTouched || (There() && Least < M.Gap)) M.Out = 0.0;
		else M.Out += Dt;
		M.Gap = Least;
		if (M.bOver && !C->bFighter && Least < ApartTo && V->Doing == Role::Fall)
		{
			// (and what was pressed together springs apart: neither stays inside the other, nor goes down beside it as one)
			Vec Off = C->P - V->P;
			Off = Off * (1.0 / std::max(0.5, Len(Off)));
			const double Free = Clamp(Least / ApartTo, 0.0, 1.0), To = Least < 0.5 ? SpringTo : SpringTo + (PartBy - SpringTo) * Free;
			const double More = std::clamp(To - (Vf - Vv).Dot(Off), 0.0, SpringPull * (Least < 0.5 ? 1.0 : 0.4) * Dt), Ma = HulkAs(*C).Mass, Mb = HulkAs(*V).Mass;
			C->Shove += Off * (More * Mb / (Ma + Mb));
			V->Shove += Off * (-More * Ma / (Ma + Mb));
		}
		const double Speed = Len(Vf - Vv);
		// (spent, or through her, or long enough)
		const bool bThrough = M.Out > (M.bOver ? 0.0 : 0.06), bSpent = Speed < 3.0 || M.InT > 0.7;
		if (!M.bOver && (bThrough || bSpent))
		{
			// (nothing of her parted at the blow itself: what it weakened the most goes under the load of flight. A fuselage torn a
			// quarter through does not bear her tail, nor does one struck with a quarter of what it takes to part it)
			int Worst = M.NearZone;
			double Most = 0.0, Far = 0.0;
			// (another bomber down on her: her wings bear her weight, and one of them hurt goes sooner than a nose or a middle hurt as much)
			for (int Z = 0; Z <= ZoneNose; ++Z) if (const double Hurt = M.Torn[1][Z] * (!C->bFighter && (Z == ZoneStar || Z == ZonePort) ? 2.0 : 1.0); Hurt > Most) { Most = Hurt; Worst = Z; }
			const Hulk B = HulkAs(*V);
			// (one that went along her fuselage has torn it from end to end: all of that counts together)
			if (const double Body = M.Torn[1][ZoneRear] + M.Torn[1][ZoneHeart] + M.Torn[1][ZoneNose]; C->bFighter && Body > Most) { Most = Body; Worst = ZoneRear; }
			if (Worst == ZoneRear || Worst == ZoneHeart) Worst = Most >= WeakShare || M.Has >= WeakShare * B.Need(false, -0.15, B.U, 2.0 * HulkAs(*C).Thick, Far) ? ZoneRear : ZoneNose;
			if (!LoseHer(Fid, M, Worst, M.NearAt, M.NearWhere, M.Blow)) return Done(false);
			C = Find(M.Faller);
			if (!C) return Done(false);
		}
		if (!M.bOver) return;
		if (C->bFighter ? M.Out * Speed > 9.0 || M.Out > 0.3 || bSpent : Least > ApartTo || M.InT > PartS) Done(true);
	}

	void Show::TearOff(Craft& C, int Zone_, double At, const Vec& V, const Vec& Where)
	{
		if (Zone_ == ZoneRear)
		{
			if (C.bFighter || (C.Gone & PartTail)) return;
			C.Gone |= PartTail;
			Piece(C, 6, Local(C, Vec(-C.Form.Long * 0.42, 0.0, 0.5)), V * 0.85, C.Form.Span * 0.3, 11.0, nullptr, 90.0);
			Small.back().Part = PartTail;
			if (C.Falling != FallHow::Wing && C.Falling != FallHow::Spin) C.Falling = FallHow::Tail;
			return;
		}
		const double Side = Zone_ == ZoneStar ? 1.0 : -1.0;
		const int Of = Side > 0.0 ? PartStarboard : PartPort;
		// (a bomber is drawn with one wing gone at the most)
		if ((C.Gone & Of) || (!C.bFighter && (C.Gone & (PartStarboard | PartPort)))) return;
		C.GoneAt = At;
		C.Gone |= Of;
		Piece(C, Side > 0.0 ? 7 : C.bFighter ? 6 : 3, Local(C, Vec(0.0, Side * At * C.Form.Span, 0.0)), V * 0.8 + FromOwn(C, Vec(0.0, Side * 5.0, 2.0)), C.Form.Span * (0.5 - At) * 1.6, 10.0, nullptr, 90.0);
		Small.back().Part = Of;
		Small.back().PartAt = At;
		if (C.bFighter) return;
		Scraps(C, Where, V, 2);
		// (and she rolls to it, whatever was the matter with her before)
		C.Turn = Side;
		C.Falling = FallHow::Wing;
		C.FallV = V;
		C.Shove = Vec();
	}

	void Show::ReleaseUnmet(const Held& H)
	{
		Band& B = Bands[H.E.Unit];
		B.Pending = std::max(0, B.Pending - 1);
		Check.StruckUnmet++;
		// (the bomber of her box nearest to what was to strike her, where that is still to be seen)
		const auto M = Meetings.find(H.Crash);
		const Craft* C = M == Meetings.end() ? nullptr : Find(M->second.Faller);
		if (M != Meetings.end()) M->second.bOver = true;
		int Best = -1;
		double Near = 1e18;
		if (C) for (int Key : LiveOf(H.E.Unit))
		{
			const Craft& V = *Find(Key);
			if (V.bFighter || V.Doing != Role::Slot || V.StragId >= 0 || V.ShotOn != 0 || StruckNext(Key)) continue;
			const double D = Len(V.P - C->P);
			if (D < Near) { Near = D; Best = Key; }
		}
		Release(H.E, Best, nullptr, false);
	}

	void Show::WatchFallers()
	{
		// (ten times an air second: no pilot looks faster)
		if (AirT - WatchedAt < 0.1 - 1e-6) return;
		WatchedAt = AirT;
		// (who is going down among them, and which way)
		for (auto It = FallWays.begin(); It != FallWays.end();)
		{
			const Craft* F = Find(It->first);
			if (!F || F->Doing != Role::Fall || !F->bShown || F->Ended >= 0.0) It = FallWays.erase(It);
			else ++It;
		}
		std::vector<Craft*> Boxes;
		for (auto& Pair : Crafts)
		{
			Craft& B = Pair.second;
			if (!B.bFighter && B.bShown && (B.Doing == Role::Slot || B.Doing == Role::Straggle)) Boxes.push_back(&B);
		}
		const int N = std::max(2, static_cast<int>(DodgeLookS / WatchStep));
		if (!Boxes.empty()) for (const auto& Pair : Crafts)
		{
			const Craft& F = Pair.second;
			if (F.Doing != Role::Fall || !F.bShown || F.Ended >= 0.0 || F.Falling == FallHow::Explode || F.Falling == FallHow::Breakup || F.P.Z < GroundAt(F.P.X, F.P.Y) + 150.0) continue;
			const bool bNear = std::any_of(Boxes.begin(), Boxes.end(), [&F](const Craft* B) { return Len(B->P - F.P) < 420.0; });
			if (!bNear) continue;
			FallWay& W = FallWays[F.Key];
			if (AirT - W.T > 0.35 || W.Way.empty())
			{
				W.Way = FallPath(F, WatchStep, N);
				W.T = AirT;
			}
			const double Since = AirT - W.T;
			const Vec Off = F.P - Along(W.Way, WatchStep, Since); // (how it has been pushed about since)
			for (Craft* B : Boxes)
			{
				if (B->DodgeSee < 1e17 || (B->bDodging && AirT < B->DodgeUntil) || B->MetWith == F.Key || F.Key == B->Key) continue;
				// (on her bomb run she holds her line, whatever comes)
				if ((B->Bay > 0.0 && !B->bDropped) || B->StickLeft > 0) continue;
				const Vec Bv = Velocity(*B);
				const double Far = 0.5 * std::hypot(B->Form.Span, B->Form.Long) + 0.5 * std::hypot(F.Form.Span, F.Form.Long) + DodgeM;
				double Least = 1e9;
				Vec At;
				for (int K = 0; K <= N; ++K)
				{
					const double T = K * WatchStep;
					const Vec Pf = Along(W.Way, WatchStep, Since + T) + Off + F.Shove * T, Pb = B->P + Bv * T;
					if (Len(Pf - Pb) > Far) continue;
					Least = std::min(Least, AirframesApart(F, Pf, *B, Pb, At));
				}
				const Meeting* Hers = StruckNext(B->Key);
				const bool bHers = Hers && Hers->Faller == F.Key && !Hers->Piece;
				if (Least >= DodgeM && !(bHers && Hers->In - Hers->Clock < 1.0)) continue;
				B->DodgeFrom = F.Key;
				B->DodgeSee = AirT + (0.35 + 0.9 * (1.0 - B->Skill)) * (0.8 + 0.4 * OwnShare(B->Key, F.Key));
				// (the one the battle says was struck sees it too late)
				if (bHers) B->DodgeSee = std::max(B->DodgeSee, AirT + Hers->In - Hers->Clock - 0.75 - 0.3 * OwnShare(B->Key, 7));
			}
		}
		for (Craft* B : Boxes)
		{
			if (B->DodgeSee > AirT) continue;
			B->DodgeSee = 1e18;
			const Craft* F = Find(B->DodgeFrom);
			const auto W = FallWays.find(B->DodgeFrom);
			if (F && W != FallWays.end()) PickDodge(*B, *F, W->second.Way, AirT - W->second.T);
		}
	}

	void Show::PickDodge(Craft& C, const Craft& F, const std::vector<Vec>& Way, double Since)
	{
		// Each way out she has, right, left, up, down and between, a little or as far as she goes: how clear it leaves her of
		// what is coming, as fast as she gets there, and of her neighbors where they are or are going. The best of them.
		const Vec Off = F.P - Along(Way, WatchStep, Since), Cv = Velocity(C), Rt = RightOf(C.Hdg);
		const int N = std::max(2, static_cast<int>(DodgeLookS / WatchStep));
		const bool bLow = C.P.Z - GroundAt(C.P.X, C.P.Y) < 200.0;
		const auto Offset = [&Rt](double X, double Z) { return Rt * X + Up * Z; };
		double Best = -1e9, BestX = 0.0, BestZ = 0.0, BestT = 1.0;
		Vec At;
		const Meeting* Hers = StruckNext(C.Key);
		for (int A = -1; A < 8; ++A) for (int S = 0; S < (A < 0 ? 1 : 3); ++S)
		{
			const double Turn = A * Pi / 4.0, Go = A < 0 ? 0.0 : DodgeFarM * (S + 1) / 3.0, Dx = A < 0 ? 0.0 : std::cos(Turn), Dz = A < 0 ? 0.0 : std::sin(Turn);
			if (bLow && Dz < -0.1) continue;
			double Least = 1e9, LeastT = 0.0;
			for (int K = 0; K <= N; ++K)
			{
				const double T = K * WatchStep;
				// (into her bank first, then as hard as she turns; the nose up or down at once)
				const double Sx = std::max(0.0, T - 0.5), Sz = std::max(0.0, T - 0.2);
				const double X = Dx * std::min(Go, 0.5 * 5.5 * Sx * Sx), Z = Dz * std::min(Go, 0.5 * DodgePull * Sz * Sz);
				const Vec Pf = Along(Way, WatchStep, Since + T) + Off + F.Shove * T, Pc = C.P + Cv * T + Offset(X, Z);
				if (Len(Pf - Pc) > 90.0) continue;
				const double D = AirframesApart(F, Pf, C, Pc, At);
				if (D < Least) { Least = D; LeastT = T; }
			}
			// (she stands on only where that leaves her clear of it; one it is about to hit does what she can)
			if (A < 0 && (Least < 9.0 || Hers)) continue;
			double Score = std::min(Least, 18.0) - 0.12 * Go - (Dz > 0.1 ? 0.6 : 0.0);
			const Vec To = C.P + Offset(Dx * Go, Dz * Go);
			for (const auto& Pair : Crafts)
			{
				const Craft& Q = Pair.second;
				if (&Q == &C || Q.bFighter || !Q.bShown || (Q.Doing != Role::Slot && Q.Doing != Role::Straggle) || Len(Q.P - C.P) > 130.0) continue;
				const Vec Goes = Q.bDodging && AirT < Q.DodgeUntil ? Q.P + RightOf(Q.Hdg) * (Q.DodgeToX - Q.DodgeX) + Up * (Q.DodgeToZ - Q.DodgeZ) : Q.P;
				for (int Part_ = 1; Part_ <= 2; ++Part_)
				{
					const double Gap = AirframesApart(C, C.P + (To - C.P) * (0.5 * Part_), Q, Q.P + (Goes - Q.P) * (0.5 * Part_), At);
					if (Gap < 14.0) Score -= 3.0 * (14.0 - Gap);
				}
			}
			if (Score > Best) { Best = Score; BestX = Dx * Go; BestZ = Dz * Go; BestT = LeastT; }
		}
		if (BestX == 0.0 && BestZ == 0.0) return; // (she stands on: nothing is better)
		C.DodgeToX = C.DodgeX + BestX;
		C.DodgeToZ = C.DodgeZ + BestZ;
		const double Far = std::hypot(C.DodgeToX, C.DodgeToZ);
		if (Far > DodgeFarM) { C.DodgeToX *= DodgeFarM / Far; C.DodgeToZ *= DodgeFarM / Far; }
		C.DodgeUntil = AirT + std::max(1.4, BestT + 1.0);
		if (!C.bDodging) C.DodgeWorn = Vec();
		if (!C.bDodging) C.DodgeHdg = C.DodgeGam = C.DodgeWornBank = 0.0;
		C.bDodging = true;
		Check.Dodges++;
	}

	void Show::FlyDodge(Craft& C, double Dt)
	{
		const bool bAway = AirT < C.DodgeUntil;
		const double ToX = bAway ? C.DodgeToX : 0.0, ToZ = bAway ? C.DodgeToZ : 0.0;
		// (how fast she may go to it that she can still stop there; hard out of its way, gently back)
		const auto Pace = [](double Off, double Brake, double Most, double Soft) { return (Off < 0.0 ? -1.0 : 1.0) * std::min({ Most, std::sqrt(2.0 * Brake * std::fabs(Off)), std::fabs(Off) * Soft }); };
		const double BankMost = (bAway ? DodgeBankMost : 14.0) * Deg, RollMost = (bAway ? DodgeRoll : 16.0) * Deg;
		// (counting on the time she takes to roll out of it)
		const double WantVx = Pace(ToX - C.DodgeX - (bAway ? 0.6 * C.DodgeVx : 0.0), bAway ? 3.2 : 0.9, bAway ? 15.0 : 4.5, bAway ? 1.6 : 0.5);
		const double WantBank = Clamp(std::atan((WantVx - C.DodgeVx) / (bAway ? 0.5 : 1.6) / Gee), -BankMost, BankMost);
		C.DodgeBank += Clamp(WantBank - C.DodgeBank, -RollMost * Dt, RollMost * Dt);
		C.DodgeVx += Gee * std::tan(C.DodgeBank) * Dt;
		C.DodgeX += C.DodgeVx * Dt;
		const double WantVz = Pace(ToZ - C.DodgeZ, bAway ? 0.6 * DodgePull : 0.6, bAway ? 14.0 : 3.0, bAway ? 1.6 : 0.5);
		const double PullMost = bAway ? DodgePull : 1.2, WantAz = Clamp((WantVz - C.DodgeVz) / (bAway ? 0.4 : 1.6), -PullMost, PullMost);
		C.DodgeAz += Clamp(WantAz - C.DodgeAz, -16.0 * Dt, 16.0 * Dt);
		C.DodgeVz += C.DodgeAz * Dt;
		C.DodgeZ += C.DodgeVz * Dt;
		Check.DodgeMost = std::max(Check.DodgeMost, std::hypot(C.DodgeX, C.DodgeZ));
		Check.DodgeBank = std::max(Check.DodgeBank, std::fabs(C.DodgeBank) / Deg);
		if (!bAway && std::hypot(C.DodgeX, C.DodgeZ) < 0.03 && std::hypot(C.DodgeVx, C.DodgeVz) < 0.05 && std::fabs(C.DodgeBank) < 0.15 * Deg)
		{
			// (back in her place)
			C.DodgeX = C.DodgeZ = C.DodgeVx = C.DodgeVz = C.DodgeAz = C.DodgeBank = 0.0;
			C.bDodging = false;
		}
	}

	void Show::WearDodge(Craft& C, double Way)
	{
		if (Way > 0.0)
		{
			// (moving aside, her nose goes that way as it does in any turn, and up or down as she climbs or sinks)
			const double Spd = std::max(C.Spd, 40.0);
			C.DodgeWorn = RightOf(C.Hdg) * C.DodgeX + Up * C.DodgeZ;
			C.DodgeHdg = std::atan(C.DodgeVx / Spd);
			C.DodgeGam = std::atan(C.DodgeVz / Spd);
			C.DodgeWornBank = C.DodgeBank;
		}
		C.P += C.DodgeWorn * Way;
		C.Hdg = Wrap(C.Hdg + C.DodgeHdg * Way);
		C.Gam += C.DodgeGam * Way;
		C.Bank += C.DodgeWornBank * Way;
	}
