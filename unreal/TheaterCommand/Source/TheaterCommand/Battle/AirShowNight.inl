// A night raid the player flies himself (release 2, the Battle rules card's row "flyNight"). Included at the end of
// AirShow.cpp, inside namespace AirShow, as AirShowHitRun.inl is.
//
// Brian, 25 December 2026, to the idea "Fly the night raid": your staff settles every night raid on paper; fly it, with
// the searchlights sweeping, colored target flares falling and the bombers black against the burning city.
//
// Here is how the bombers themselves fly by night. By day a box holds together for its guns; by night each crew flew its
// own course in a stream, hardly saw another, and lived by not being seen:
//  - the stream (StreamSlotOf, in AirShow.cpp beside the box's own places);
//  - the corkscrew (Bomber Command's drill from 1943): over and down to one side, up and over to the other, again and
//    again round the course, so that neither a night fighter's gunner nor a searchlight's crew can lead her;
//  - the bombs: no lead to watch, each bomb aimer lets go on the target flares by his own sight.
//
// The rules (src/battle/air/night.ts) have the odds of every part of it. Nothing here is counted, and nothing here runs for
// a group the night has not told of (Group::Dark), so every other battle flies as before, to the byte.

	/** A crew's own throw, the same every time: how far (one sigma each way, metres) its bombs fall from the flares. */
	static Vec FlareThrow(int Key, double Sigma)
	{
		auto Share = [Key](double Times) { const double V = std::sin((Key + 3) * Times) * 43758.5453; return V - std::floor(V); };
		const double Far = Sigma * std::sqrt(-2.0 * std::log(1.0 - 0.98 * Share(12.9898))), Way = 2.0 * Pi * Share(78.233);
		return Vec(Far * std::cos(Way), Far * std::sin(Way), 0.0);
	}

	const Show::Marker* Show::MarkerOf(const Group& G) const
	{
		const Marker *Red = nullptr, *Green = nullptr;
		for (const Marker& M : FlaresDown) if (const Marker*& Of = M.bGreen ? Green : Red; !Of) Of = &M;
		return Red && Green && G.Dark.bBeen && Green->Off < Red->Off ? Green : Red;
	}

	/**
	 * How many air seconds of its run a group has flown (RingT). The rules count a night's run from the flares it goes for,
	 * not from the target's middle: flares a kilometre long let its bombs go as much later, and the doors had stood open for
	 * half a minute by then. And one that waits for the green flares flies its circle first: until 26 December 2026 its doors
	 * opened on that circle, inside the target's ring, with nothing to let go, the camera that watches the bomb run went to
	 * look (AirDesk::BombEye, once a battle), and the real drop two minutes later had none (the air battle tester).
	 */
	double Show::NightRun(const Group& G) const
	{
		if (G.Dark.Round >= 0.0 || (G.Dark.bGreen && !G.Dark.bBeen)) return 0.0;
		const Marker* M = MarkerOf(G);
		const double InFrom = TargetR - ((M ? M->Y : TargetY) - G.Y);
		return std::max(0.0, InFrom * Scale / std::max(30.0 * Scale, G.Speed));
	}

	void Show::DarkEased(Craft& C, const Group* G, double Dt)
	{
		// (in her place in the stream, none of her bombs on their way out; anyone else comes out of it)
		const bool bWant = G && G->Dark.Screw > 0.0 && C.Doing == Role::Slot && !C.bJoining && C.StickLeft == 0 && C.DropDue < 0.0;
		const double Was = C.Screw;
		C.Screw = Clamp(C.Screw + (bWant ? Dt : -Dt) / std::max(ScrewEase, 0.1), 0.0, 1.0);
		C.ScrewRate = Dt > 0.0 ? (C.Screw - Was) / Dt : 0.0;
		const bool bRound = G && G->Dark.Round >= 0.0 && C.Doing == Role::Slot;
		C.Circle = Clamp(C.Circle + (bRound ? Dt : -Dt) / 4.0, 0.0, 1.0);
	}

	double Show::NightClear(const Craft& C) const
	{
		const Vec V = Velocity(C);
		double Climb = 0.0;
		for (const auto& Pair : Crafts)
		{
			const Craft& X = Pair.second;
			if (X.Key == C.Key || X.bFighter || X.Doing == Role::Fall || X.Doing == Role::Gone || X.Doing == Role::Ground) continue;
			const Vec R = X.P - C.P;
			if (std::fabs(R.X) > 1200.0 || std::fabs(R.Y) > 1200.0) continue;
			// (where the two are nearest, going on as they go now)
			const Vec W = Velocity(X) - V;
			const double Fast = W.Dot(W), At = Fast > 1.0 ? Clamp(-R.Dot(W) / Fast, 0.0, StreamClearT) : 0.0;
			const Vec Near = R + W * At;
			const double Gap = Len(Near);
			if (Gap >= StreamClearM) continue;
			const bool bOver = std::fabs(Near.Z) > 2.0 ? Near.Z < 0.0 : C.Key > X.Key;
			Climb += (bOver ? 1.0 : -1.0) * (1.0 - Gap / StreamClearM);
		}
		return Clamp(Climb * 2.0, -1.0, 1.0) * StreamClearGam;
	}

	void Show::NightPlace(const Craft& C, const Group& G, Cmd& K) const
	{
		if (G.Dark.Round >= 0.0)
		{
			// (the turn her circle asks for at her speed, and what she is off her heading on top of it: chasing her place
			// alone she would trail it all the way round)
			const double In = Clamp(std::min(G.Dark.Round, 1.0 - G.Dark.Round) / 0.03, 0.0, 1.0), S = std::max(C.Spd, 30.0);
			const double Turn = In * S / CircleM + Clamp(Wrap(K.Hdg - C.Hdg) * 0.5, -0.06, 0.06);
			K.bBank = true;
			K.Bank = std::atan(S * Turn / Gee);
			// (no faster than her circle lets her bank: one behind cuts a little inside it instead)
			K.Spd = std::min(K.Spd, Len(GroupVelocity(C.Group)) + 6.0);
		}
		if (const double Over = NightClear(C); Over != 0.0) K.Gam = Clamp(K.Gam + Over, -0.25, 0.25);
	}

	void Show::Corkscrew(const Craft& C, const Group& G, Vec& To, Vec& ToVel) const
	{
		if (C.Screw <= 0.0) return;
		// (her place goes round her course: across it as the sine, over and under it as the cosine, and she flies after it.
		// Those beside her a little behind her in it: no drill, and never one across another's way)
		const double S = C.Screw, Much = S * S * (3.0 - 2.0 * S), Grows = 6.0 * S * (1.0 - S) * C.ScrewRate;
		const double W = 2.0 * Pi / std::max(ScrewRound, 1.0), At = W * AirT + 0.45 * (C.Slot % StreamWide) + 0.3 * (C.Slot / StreamWide);
		const Vec R = RightOf(G.Face);
		To += R * (ScrewWide * Much * std::sin(At)) + Up * (ScrewHigh * Much * std::cos(At));
		ToVel += R * (ScrewWide * (Much * W * std::cos(At) + Grows * std::sin(At))) + Up * (ScrewHigh * (Grows * std::cos(At) - Much * W * std::sin(At)));
	}

	void Show::NightDrop(const Group& G, const std::vector<int>& Keys)
	{
		// Each lets go when what she drops would come down on the flares (the middle of her stick, by her own throw): the
		// first of the stream now, those behind them as they come up. None waits longer than StreamDropMost, and one already
		// past her moment lets go at once.
		const Marker* M = MarkerOf(G);
		const Vec Aim = M ? Vec(M->X, M->Y, 0.0) : Vec(TargetX, TargetY, 0.0);
		Band& B = Bands[G.Id];
		for (int Key : Keys)
		{
			Craft& C = *Find(Key);
			if (C.Doing == Role::Ground || C.bDropped || C.DropDue >= 0.0) continue;
			Thing One;
			One.At = C.P;
			One.Vel = Velocity(C);
			double X = 0.0, Y = 0.0;
			LandsAt(One, X, Y);
			const double Stick = 0.5 * StickGap * std::max(0, BombsOf(C.Model, C.Form.Span, false) - 1);
			const double Short = (Aim + FlareThrow(Key, FlareScatterM) - Vec(X, Y, 0.0)).Dot(Ahead(C.Hdg)) / std::max(30.0, C.Spd);
			C.DropDue = AirT + Clamp(Short - Stick, 0.0, StreamDropMost);
			C.bRunHeld = true;
			C.RunHdg = C.Hdg; // (the battle has its group turned for home already)
			if (B.LeadBombAt < 0.0 || C.DropDue < B.LeadBombAt)
			{
				B.LeadBombAt = C.DropDue;
				B.LeadKey = Key;
			}
		}
	}

	bool Show::NightHome(Craft& C, const Group& G, Band& B, double Dt)
	{
		// The battle turns its group for home the moment it has bombed; here each crew flies on to its own dropping, holds
		// level while the bombs go and the camera takes its picture of the flash, and only then turns, by itself, its own
		// way round: a stream has no lead to turn on.
		if (G.bFighter || C.bHomeward) return false;
		const bool bBombs = C.DropDue >= 0.0 || C.StickLeft > 0 || (C.StickDone >= 0.0 && AirT < C.StickDone + StickSteady);
		const double Left = Wrap(G.Face - C.Hdg);
		if (!bBombs && std::fabs(Left) <= 12.0 * Deg)
		{
			C.bHomeward = true;
			if (B.RallyAt < 0.0) B.RallyAt = AirT;
			B.bTurnDone = B.bRallied = true;
			return false;
		}
		Cmd K;
		K.bBank = true;
		K.Gam = bBombs ? 0.0 : NightClear(C);
		K.Spd = bBombs ? C.Spd : std::min(C.Spd, 90.0);
		if (bBombs) K.Hdg = C.RunHdg;
		else
		{
			// (those on the stream's right turn right, those on its left turn left, and the middle by turns: none across
			// another's nose)
			const int Col = C.Slot % StreamWide;
			const double Way = Col == 0 ? (C.Slot / StreamWide % 2 == 0 ? 1.0 : -1.0) : Col % 2 == 1 ? 1.0 : -1.0;
			K.Bank = (std::fabs(Left) > 150.0 * Deg ? Way : Left >= 0.0 ? 1.0 : -1.0) * 33.0 * Deg;
		}
		Fly(C, K, Dt, true);
		return true;
	}

	void Show::DriftToFlares(Thing& Bomb, const Craft& C) const
	{
		const auto G = Now.find(C.Group);
		const Marker* M = G == Now.end() ? nullptr : MarkerOf(G->second);
		if (!M) return;
		double X = 0.0, Y = 0.0;
		const double Falls = LandsAt(Bomb, X, Y);
		if (Falls < 1.0) return;
		// (across her way only: along it her bombs lie in the stick she let go)
		const Vec R = RightOf(C.Hdg);
		const double Off = (Vec(M->X, M->Y, 0.0) + FlareThrow(C.Key, FlareScatterM) - Vec(X, Y, 0.0)).Dot(R);
		const double Most = FlareDriftMost * Falls, By = Clamp(Off, -Most, Most);
		Bomb.bWant = true;
		Bomb.WantX = X + R.X * By;
		Bomb.WantY = Y + R.Y * By;
	}
