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
// - her loss waits until the two airframes touch, wing or fuselage, and she loses what was hit;
// - the others' pilots see what is coming down at them after the time a pilot takes, and get out of its way as hard as a
//   heavy bomber can; then they come back to their places.
//
// How hard a bomber gets out of the way (38 degrees of bank, 32 degrees of roll a second, 6 m/s2 up or down) and how long
// her pilot takes to see it (a third of a second to a second and a quarter, by how good he is) are chosen here by eye for a
// loaded heavy bomber, slow in the roll, with room to spare under what her wings bear; they are not measured figures.

	namespace
	{
		/** The least distance between two straight pieces, each from its middle half along H either way, and the middle of the
		 * line across them there. */
		double PiecesApart(const Vec& C1, const Vec& H1, const Vec& C2, const Vec& H2, Vec& Between)
		{
			const Vec R = C1 - C2;
			const double A = std::max(H1.Dot(H1), 1e-9), E = std::max(H2.Dot(H2), 1e-9), B = H1.Dot(H2), C = H1.Dot(R), F = H2.Dot(R), D = A * E - B * B;
			double S = D > 1e-9 ? Clamp((B * F - C * E) / D, -1.0, 1.0) : 0.0;
			const double T = Clamp((B * S + F) / E, -1.0, 1.0);
			S = Clamp((B * T - C) / A, -1.0, 1.0);
			const Vec P1 = C1 + H1 * S, P2 = C2 + H2 * T;
			Between = (P1 + P2) * 0.5;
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

	double Show::EasiestMeeting(const Craft& F, const std::vector<Vec>& Way, int Box, double Soonest, Meeting& M) const
	{
		// (of each bomber, and each place on her, the moment that asks the least)
		struct Way_ { double Score = 1e9, Pull = 1e9, In = 0.0; int Key = 0; Vec Aim, Need; };
		std::vector<Way_> Ways;
		const int First = std::max(4, static_cast<int>(std::ceil(Soonest / WayStep)));
		for (int Key : LiveOf(Box))
		{
			const Craft& V = *Find(Key);
			if (V.bFighter || V.Key == F.Key || V.Doing != Role::Slot || V.StragId >= 0 || !V.bShown || V.ShotOn != 0 || StruckNext(Key)) continue;
			// (where on her: either wing halfway out, her fuselage behind the wing, her middle)
			const double W = V.Form.Span, L = V.Form.Long;
			const Vec Aims[4] = { Vec(L * 0.1, W * 0.27, 0.0), Vec(L * 0.1, -W * 0.27, 0.0), Vec(-L * 0.28, 0.0, 0.3), Vec(L * 0.05, 0.0, 0.0) };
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
					const double Score = Pull + 0.7 * T + 0.35 * std::max(0.0, 14.0 - Len(Past));
					if (Score >= W_.Score) continue;
					W_ = { Score, Pull, T, Key, Aims[A], Need };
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
		size_t Take = 0;
		double Widest = CrashClearM;
		M.bClear = false;
		for (size_t K = 0; K < Ways.size() && Widest < CrashApartM; ++K)
		{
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
		const double Pull = M.Way.empty() ? 1e9 : EasiestMeeting(C, M.Way, M.Box, StruckIn(E), M);
		Check.Meetings++;
		// (nobody it could come to: her loss is shown as it can be, ReleaseUnmet)
		M.bOver = M.Victim == 0 || Pull > (M.Piece ? 1.6 * MeetPullFtr : BendMost(C));
		M.At = AirT + M.In;
		Meetings[E.Fid] = M;
		for (Held& H : Later) if (H.Crash == E.Fid) H.At = M.bOver ? AirT : M.At + 1.5;
	}

	bool Show::LayAgain(Meeting& M, const Craft& C)
	{
		// (the one it was laid to is gone, shot down herself: another, from where it is now)
		if (M.Piece) return false;
		M.Way = FallPath(C, WayStep, 50);
		M.Victim = 0;
		const double Pull = EasiestMeeting(C, M.Way, M.Box, 0.8, M);
		if (M.Victim == 0 || Pull > BendMost(C)) return false;
		M.Clock = 0.0;
		M.At = AirT + M.In;
		M.bWas = false;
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
			const int Subs = !M.Piece && M.bWas ? 4 : 1;
			for (int K = 1; K <= Subs && Least > 0.0; ++K)
			{
				const double S = static_cast<double>(K) / Subs;
				const Vec Pf = Subs > 1 ? M.WasF + (Now_ - M.WasF) * S : Now_, Pv = Subs > 1 ? M.WasV + (V->P - M.WasV) * S : V->P;
				double D;
				if (M.Piece)
				{
					const Frame Fr(Pv, V->Hdg, V->Gam, V->Bank, V->Form.Long, V->Form.Span, V->Form.Body);
					const double R = std::min(4.0, 0.3 * P->Size);
					D = PiecesApart(Pf, Vec(), Fr.Body, Fr.HalfBody, At) - Fr.Thick - R;
					Vec AtWing;
					const double Dw = PiecesApart(Pf, Vec(), Fr.Wing, Fr.HalfWing, AtWing) - WingThick - R;
					if (Dw < D) { D = Dw; At = AtWing; }
				}
				else D = AirframesApart(*C, Pf, *V, Pv, At);
				if (D < Least) { Least = D; Where = At; }
			}
			if (!M.Piece) { M.WasF = Now_; M.WasV = V->P; M.bWas = true; }
			// (past its time and still not quite there: near enough that the eye has them touch, or not at all)
			const bool bLate = M.Clock > M.In + 0.8;
			if (bTold && (Least <= 0.0 || (bLate && Least < 1.0)))
			{
				Check.MeetApart = std::max(Check.MeetApart, Least);
				M.bOver = true;
				if (P) P->bMeeting = false;
				Meet(Pair.first, Where);
			}
			else if (bLate)
			{
				Over();
			}
		}
	}

	void Show::Meet(int Fid, const Vec& Where)
	{
		const Meeting M = Meetings[Fid];
		const auto It = std::find_if(Later.begin(), Later.end(), [Fid](const Held& H) { return H.Crash == Fid; });
		Craft* V = Find(M.Victim);
		if (It == Later.end() || !V) return;
		const Held H = *It;
		Later.erase(It);
		Band& B = Bands[H.E.Unit];
		B.Pending = std::max(0, B.Pending - 1);
		Craft* C = Find(M.Faller);
		const Thing* P = nullptr;
		if (M.Piece) for (const Thing& T : Small) if (T.Key == M.Piece && T.Kind == ThingKind::Piece) P = &T;
		const bool bFighter = !M.Piece && C && C->bFighter;
		const bool bRolls = C && (C->Falling == FallHow::Wing || C->Falling == FallHow::Spin || (C->Falling == FallHow::Tail && !C->bHeavy));
		const Vec Hers = Velocity(*V);
		const Vec Its = P ? P->Vel : !C ? Hers : (!bRolls ? Velocity(*C) : C->Falling == FallHow::Spin ? C->FallV + Ahead(C->Hdg) * C->Spd : C->FallV) + C->Shove;
		const Vec W = Its - Hers;
		Check.MeetingsMet++;
		Check.MetBy.emplace_back(M.Faller, M.Victim);
		Check.MeetingsByFighters += bFighter ? 1 : 0;
		Check.MeetLate = std::max(Check.MeetLate, AirT - H.Since);
		if (V->bDodging) Check.DodgesLate++;
		// What of her was struck: a wing, from there out; her tail; her middle, cut in two or on fire.
		const Vec On = ToOwn(*V, Where - V->P);
		const double Span = std::max(1.0, V->Form.Span), Long = std::max(1.0, V->Form.Long);
		V->HitSide = 0.0;
		V->HitOut = 0.0;
		if (std::fabs(On.Y) > 0.14 * Span)
		{
			V->HitHow = "wing";
			V->HitSide = On.Y > 0.0 ? 1.0 : -1.0;
			V->HitOut = Clamp(std::fabs(On.Y) / Span, 0.17, 0.36);
		}
		else if (On.X < -0.2 * Long) V->HitHow = "tail";
		else V->HitHow = (bFighter || P) && H.E.Look % 2 == 0 ? "body" : "cut";
		// (each takes some of the other's way: as heavy as each other the most, a fighter or a piece little)
		V->Shove = W * (M.Piece || bFighter ? 0.1 : 0.3);
		V->MetWith = M.Faller;
		V->MetAt = AirT;
		const int Key = V->Key;
		Release(H.E, Key, nullptr, false);
		V = Find(Key);
		// (what the blow itself throws out: a few plates of her skin, no more)
		const auto Scraps = [&](const Craft& Of, const Vec& Way, int N)
		{
			for (int K = 0; K < N; ++K)
				Piece(Of, 4 + K, Where + Vec(Roll.U(-1.0, 1.0), Roll.U(-1.0, 1.0), Roll.U(-0.5, 0.5)) * 1.5,
				      Way * 0.8 + Vec(Roll.U(-1.0, 1.0), Roll.U(-1.0, 1.0), Roll.U(-0.4, 1.0)) * 10.0, Of.Form.Span * Roll.U(0.05, 0.11), K == 0 ? 10.0 : 0.0, nullptr, 25.0);
		};
		if (V) Scraps(*V, Hers + W * 0.3, 3);
		if (M.Piece || !C) return;
		C->MetWith = Key;
		C->MetAt = AirT;
		if (bFighter)
		{
			// The fighter breaks up on her; on fire, it goes up in a ball of it.
			C->FallV = Hers * 0.55 + Its * 0.45;
			C->Shove = Vec();
			Emit(FxKind::FallStop, C->P, "boom", C->Key);
			BlowApart(*C, C->bLit || C->Look >= 2);
			return;
		}
		Scraps(*C, Hers + W * 0.7, 2);
		// The bomber that fell on her goes on down with more of it gone: the wing that struck, or its tail; else as it was.
		const Vec Mine = ToOwn(*C, Where - C->P);
		const double CSpan = std::max(1.0, C->Form.Span);
		const bool bWing = std::fabs(Mine.Y) > 0.14 * CSpan && (C->Gone & (PartStarboard | PartPort)) == 0;
		const bool bTail = !bWing && Mine.X < -0.2 * C->Form.Long && (C->Gone & PartTail) == 0;
		const Vec After = Its - W * 0.3;
		if (bWing)
		{
			const double Side = Mine.Y > 0.0 ? 1.0 : -1.0;
			C->GoneAt = Clamp(std::fabs(Mine.Y) / CSpan, 0.17, 0.36);
			C->Gone |= Side > 0.0 ? PartStarboard : PartPort;
			Piece(*C, 3, Local(*C, Vec(0.0, Side * C->GoneAt * CSpan, 0.0)), After * 0.7 + RightOf(C->Hdg) * (Side * 5.0), CSpan * (0.5 - C->GoneAt) * 1.6, 10.0, nullptr, 90.0);
			Small.back().Part = Side > 0.0 ? PartStarboard : PartPort;
			Small.back().PartAt = C->GoneAt;
			// (and rolls to it, whatever was the matter with it before)
			C->Turn = Side;
			C->Falling = FallHow::Wing;
			C->FallV = After;
			C->Shove = Vec();
		}
		else
		{
			if (bTail)
			{
				C->Gone |= PartTail;
				Piece(*C, 3, Local(*C, Vec(-C->Form.Long * 0.42, 0.0, 0.5)), After * 0.75, CSpan * 0.3, 11.0, nullptr, 90.0);
				Small.back().Part = PartTail;
				if (!bRolls) C->Falling = FallHow::Tail;
			}
			C->Shove += W * -0.3;
		}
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
