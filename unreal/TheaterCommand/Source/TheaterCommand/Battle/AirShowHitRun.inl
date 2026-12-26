// Hit and run, and going home (the pilots, 11 December 2026). Included at the end of AirShow.cpp, inside namespace
// AirShow, so the flight core's own helpers (Ahead, RightOf, Up, Clamp, Wrap, Len, Flat, Norm, Deg, Pi, Gee) are in
// scope; kept in its own file so the passes as they were (FlyPass, FlyAway) stay as they were, line for line.
//
// Brian, after a 3D bomber raid on his Play build: "I feel like the fighters fly around aimlessly and don't have direct
// aggressive strafing runs at the bombers, and then peel off. They seem to just go around in circles without
// aggressively attacking the bombers with quick hit and run hits." The passes as they were (FlyPass) went back to a
// perch by steering at it with the box's own velocity: a fighter 70 m/s faster than the box overshot it and came
// round, and round again (the air pass probe on Bremen: a quarter of the fight "positioning", a fifth on a pass, and
// two passes in three never fired). The record (NOTES.md, the pilots' item 16, and its sources):
//
// - the Luftwaffe against the B-17 boxes, 1943 (the head-on pass from November 1942, Egon Mayer's JG 2; AFHRA and the
//   Eighth Air Force's tactical reports; Caldwell, "JG 26 War Diary"; Price, "Battle over the Reich"): a Staffel or a
//   Schwarm overtook the box well out on its flank, out of its gunners' reach, two to five kilometres ahead turned in
//   by fours or pairs, opened at 600 to 800 m, fired for a second or two as the closing speed of some 240 m/s allowed,
//   and broke at the last moment, a half-roll and a dive under the box (the Abschwung) or a pull up over it, dived
//   away and climbed back up its flank for the next pass, minutes later;
// - from astern (the high stern pass, and the Sturmgruppen of 1944 from close astern, wedge abreast): from behind and
//   above, a dive in at full throttle, fire from 400 to 600 m down to 150 or 100, then down and away under the box
//   and out to the side, never a turning fight in the gunners' cone;
// - the Allied fighters' bounce (the RAF's and the USAAF's tactical notes, Johnson's "Wing Leader"): height, a dive,
//   a short burst, and the zoom or the dive away; no long turning circles near the guns.
//
// So, with SetHitRun on, a pass at a box of bombers in the air is flown in four legs, each with one aim:
// the perch (HitPerch, by the pass the battle names; held weaving with the box until his four's turn on the beat),
// the run (in at full throttle on the lead of the bomber at the box's edge he comes at; his fire opened and his break
// begun by how fast he closes, his aim passing her a little under or over by the way he will break), the break (under:
// rolled past the vertical and pulled through, down and out to his side; over: pulled up and over, banked away), away
// (straight on, down and out from the box, until he is 1.6 km from it: no turning back at it), and back (round the
// box's flank 1.7 km out, out of its gunners' reach, to his perch: overtaking it from behind at an easy closing, or,
// past it, back down the flank and round; never steered at a point the box carries away from him, the old circles).
// Nobody is flown through another aircraft: HitClear looks 2.5 s ahead at the box and at every fighter going for it.

	Vec Show::HitPerch(const Craft& C, const std::string& Pass, const Vec& Box, const Vec& Fb, const Vec& Rb) const
	{
		// Out of the box's gunners' reach, where the pass is flown from: head-on, ahead on its flank to turn in (2.6 km
		// ahead, 1.3 km out, 450 m over); the front quarter, ahead and out, high; the beam, abreast and out; high astern
		// (1.1 km behind, 550 m over, a little out: his dive in gives him the speed to close); close astern, behind and a
		// little high; below, 750 m behind and 300 m under (a climbing chase from farther never closes).
		const double H = C.Hand;
		const bool bAhead = Pass == "headon" || Pass == "quarter" || Pass == "beam";
		Vec P;
		if (Pass == "headon") P = Box + Fb * 2600.0 + Rb * (H * 1300.0) + Up * 450.0;
		else if (Pass == "quarter") P = Box + Fb * 1700.0 + Rb * (H * 1600.0) + Up * 600.0;
		else if (Pass == "beam") P = Box + Fb * 400.0 + Rb * (H * 1900.0) + Up * 450.0;
		else if (Pass == "below") P = Box - Fb * 750.0 + Rb * (H * 200.0) - Up * 300.0;
		else if (Pass == "close") P = Box - Fb * 1300.0 + Rb * (H * 200.0) + Up * 200.0;
		else P = Box - Fb * 1100.0 + Rb * (H * 400.0) + Up * 550.0;
		// (each four beside the last, out and a little up; the second pair of a four behind its leader as the pass goes)
		const int Row = C.Flight % 3;
		P += Rb * (H * Row * 300.0) + Up * (Row * 80.0);
		if (C.Seat >= 2) P += Rb * (H * 180.0) + Fb * (bAhead ? 200.0 : -200.0) + Up * 40.0;
		P.Z = std::max(P.Z, GroundAt(P.X, P.Y) + 200.0);
		return P;
	}

	Vec Show::PassBy(const Craft& C, const Craft& T, double Dist) const
	{
		// Where his aim passes a bomber by, from her lead: out on the side of her away from her box's middle, by her half
		// span and 20 m or so from 450 m in (inside his sight's reach), and a little the way he will break; across his
		// line of sight and across her track (where the lead he gives her would take it back). From the beam, where the
		// box lies beyond her along his sight, over or under her as he will break. What misses her goes on into empty
		// sky, not into the bombers beyond her (the gunnery holds a stream that would); a hit owed is laid true
		// (Squeeze), whatever his aim.
		const auto EIt = Now.find(T.Group);
		const Group* As = EIt != Now.end() ? &AsFlown(EIt->second) : nullptr; // (SetPressOn)
		const Vec Middle = As ? Vec(As->X, As->Y, As->Alt) : T.P;
		const double Face = As ? As->Face : T.Hdg;
		const double Ramp = Clamp((850.0 - Dist) / 400.0, 0.0, 1.0);
		if (Ramp <= 0.0) return Vec();
		const double Wide = 0.5 * T.Form.Span + 18.0 + 0.01 * Dist;
		const double By = C.HitBy != 0.0 ? C.HitBy : -1.0;
		Vec Outward(T.P.X - Middle.X, T.P.Y - Middle.Y, 0.0);
		Outward = Flat(Outward) > 40.0 ? Norm(Outward) : RightOf(Face) * C.Hand;
		const Vec Sight = Norm(T.P - C.P), Track = Norm(Velocity(T), Ahead(Face));
		Outward = Outward - Sight * Outward.Dot(Sight);
		const Vec Across = Norm(Track - Sight * Track.Dot(Sight), Up);
		Outward = Outward - Across * Outward.Dot(Across);
		Outward = Len(Outward) > 0.3 ? Norm(Outward) : Up * By;
		return (Outward * Wide + Up * (By * 8.0)) * Ramp;
	}

	bool Show::HitClear(const Craft& C, Cmd& K, int BoxId) const
	{
		// Every aircraft of the box, and every fighter going for it: the one whose middle his way and its own would
		// bring nearest him in the next 2.5 s, inside their two half spans and 15 m. He passes it by under it or over it,
		// the way it already lies from where they would meet, his nose pushed down or pulled up at once (and rolled
		// upright to pull up). Far from the box there is nobody to miss.
		const auto BIt = Now.find(BoxId);
		if (BIt == Now.end()) return false;
		const Group& As = AsFlown(BIt->second); // (SetPressOn)
		const Vec Box(As.X, As.Y, As.Alt);
		if (Len(Box - C.P) > 2500.0) return false;
		const Vec Cv = Velocity(C);
		double Worst = 0.0;
		Vec Meet;
		auto Look = [&](const Craft& Q)
		{
			if (Q.Key == C.Key || !Q.bShown || !Live(Q) || Q.Doing == Role::Ground) return;
			const Vec R = Q.P - C.P;
			if (R.Dot(R) > 700.0 * 700.0) return;
			const Vec V = Velocity(Q) - Cv;
			const double VV = V.Dot(V);
			const double Tc = VV > 1.0 ? Clamp(-R.Dot(V) / VV, 0.0, 2.5) : 0.0;
			const Vec M = R + V * Tc;
			const double Short = 0.5 * (C.Form.Span + Q.Form.Span) + 15.0 - Len(M);
			if (Short > Worst) { Worst = Short; Meet = M; }
		};
		for (int Key_ : MembersOf(BoxId)) Look(Crafts.find(Key_)->second);
		const auto H = Hunters.find(BoxId);
		if (H != Hunters.end()) for (int Key_ : H->second) if (const Craft* Q = Find(Key_)) Look(*Q);
		if (Worst <= 0.0) return false;
		if (Meet.Z > 0.0)
		{
			K.Gam = std::min(K.Gam, C.Gam - 0.5);
		}
		else
		{
			K.Gam = std::max(K.Gam, C.Gam + 0.5);
			if (K.bBank && std::fabs(K.Bank) > 60.0 * Deg) K.Bank = (K.Bank > 0.0 ? 1.0 : -1.0) * 45.0 * Deg;
		}
		return true;
	}

	void Show::FlyHitRun(Craft& C, const Group& G, const Group& E, double Dt)
	{
		Band& B = Bands[G.Id];
		Wave& W = B.Waves[E.Id];
		const Vec Box(E.X, E.Y, E.Alt), Fb = Ahead(E.Face), Rb = RightOf(E.Face), Bv = FlownVelocity(E.Id);
		const double Fast = C.VMax;
		const std::string Named = PassOn(G, E.Id);
		const bool bSternKind = Named == "astern" || Named == "close" || Named == "below";
		// His four's leader, when he leads its second pair and they are on the same box.
		Craft* Boss = C.Boss ? Find(C.Boss) : nullptr;
		if (Boss && (!Live(*Boss) || Boss->Doing != Role::Fight || Boss->TargetGroup != E.Id || Boss->bGuard || Boss->Step == Phase::Away || Dodging(*Boss) || Boss->Step == Phase::Chase)) Boss = nullptr;
		if (Boss && C.Step != Phase::Run && C.Step != Phase::Break) C.Hand = Boss->Hand;
		Craft* T = C.Target >= 0 ? Find(C.Target) : nullptr;
		if (T && (T->Group != E.Id || !Live(*T))) { T = nullptr; C.Target = -1; }
		// (no room under a low box: every break is up and over it)
		const bool bLow = E.Alt - GroundAt(E.X, E.Y) < 900.0;
		if (C.Step != Phase::Run && C.Step != Phase::Break && C.Step != Phase::Hold && C.Step != Phase::Setup && C.Step != Phase::Climb)
		{
			// The fight's opening: in from where he stands, the box before him and near. After that, and otherwise, from
			// the perch his pass is flown from.
			const double Off = Len(Box - C.P);
			C.bAnywhere = !C.bOpened && Off < 3000.0 && (Box - C.P).Dot(Ahead(C.Hdg)) > 0.5 * Off;
			C.Step = C.bAnywhere ? Phase::Hold : Phase::Setup;
			C.StepT = 0.0;
			C.HitLeg = 1;
			C.bLow = bSternKind && C.P.Z < Box.Z - 350.0;
		}
		// (the pass the battle names, always: far below the box after his dive he climbs back up to its perch on his
		// way round, rather than come up at it from low astern, a slow climbing chase that never closes)
		const std::string& Pass = Named;
		const Vec Rel = C.P - Box;
		const double Along = Rel.Dot(Fb), Across = Rel.Dot(Rb);
		auto BreakOff = [&](bool bOver)
		{
			C.bUnder = !bOver;
			(C.bUnder ? Check.UnderBreaks : Check.OverBreaks)++;
			C.Step = Phase::Break;
			C.StepT = 0.0;
			C.Burst = 0.0;
			C.bHitChosen = false;
		};
		// (SetCrashes: one of his group is to be lost here and run into a bomber on its way down: he presses his attack home,
		// half as near again, so that whoever is hit as he goes in is where he cannot help it)
		const bool bHome = bCrashes && StrikesOwed(G.Id, E.Id);
		auto FlyIt = [&](Cmd K, double Least)
		{
			if (!bHome || C.Step != Phase::Run || !T || Len(T->P - C.P) < 220.0) HitClear(C, K, E.Id);
			MindGround(C, K, Least);
			Fly(C, K, Dt, true);
		};
		switch (C.Step)
		{
		case Phase::Run:
		{
			// (the one he was going in on has fallen out of its box, with a loss counted in the box itself and none on
			// this cripple: he lets it go for one still in the box)
			if (T && T->Doing == Role::Straggle && C.Burst <= 0.0 && DueOn(E.Id, G.Id) > 0 && !DueStrag.count({ E.Id, T->StragId })) T = nullptr;
			if (!T)
			{
				// (the one he was on has gone down: the next of them before his nose; just turned in, the next at the
				// edge he comes at, wherever it is; or he breaks away)
				const int Next = MarkBomber(C, E, C.Pass);
				T = Next >= 0 ? Find(Next) : nullptr;
				if (T && C.StepT > 4.0 && (Len(T->P - C.P) > 900.0 || Ahead(C.Hdg, C.Gam).Dot(T->P - C.P) < 0.0)) T = nullptr;
				C.Target = T ? T->Key : -1;
			}
			if (!T)
			{
				// (flown on as he was this step, his break begun on the next: a step not flown is a stop in the air, and
				// the rounds laid wide of him as he flew are drawn through him)
				BreakOff(true);
				FlyIt(C.Flown, 150.0);
				C.Task = "breaking";
				break;
			}
			const bool bStrafe = T->Doing == Role::Ground;
			C.bStrafing = bStrafe;
			const bool bHead = C.Pass == "headon";
			const bool bStern = C.Pass == "astern" || C.Pass == "close" || C.Pass == "below";
			const Vec Tp = T->P, Tv = Velocity(*T);
			const Vec ToT = Tp - C.P;
			const double Dist = Len(ToT);
			const double Closing = std::max(0.0, (Velocity(C) - Tv).Dot(Norm(ToT)));
			// His break, chosen as he goes in: under the box (a half-roll and a dive) or over it; head-on, from behind
			// and from the beam mostly under, as the Luftwaffe learned to (the top turret, and the speed kept); from
			// below, under again; over a box down low, or a close stern pass that ends on top of it, half of them.
			if (!C.bHitChosen)
			{
				C.bHitChosen = true;
				const double OverShare = bStrafe || bLow ? 1.0 : C.Pass == "below" ? 0.1 : C.Pass == "close" ? 0.5 : bHead ? 0.3 : 0.35;
				C.bUnder = Roll.U() >= OverShare;
				C.HitBy = C.bUnder ? -1.0 : 1.0;
			}
			// His aim on her lead, passing her by on the outside of the box, by her half span and 20 m or so from 450 m
			// in (inside his sight's reach), and a little the way he will break: he fires on her and goes by her, never into her, and
			// what misses her goes on into empty sky, not into the bombers beyond her. A hit owed is laid true
			// (Squeeze); his aim only passes her by. (With a loss or a hit the battle has counted on the box at his
			// group's guns, or his burst carrying one, he goes in on her as one who means to hit: no passing by.)
			const bool bOwed = DueAllOn(E.Id, G.Id) > 0 || Carrying(C.Key, -1) != nullptr || bHome;
			const Vec Aim = Tp + Tv * (Dist / 800.0) + (bOwed ? Vec() : PassBy(C, *T, Dist));
			// (in at full throttle, his dive's speed kept; from behind he throttles back inside 450 m, to hold his fire
			// on her a second or two at a closing of some 50 m/s; coming up at her from below he keeps his speed, to
			// hold his nose up on her)
			const double Speed = C.Pass == "below" ? Fast : bStern && Dist < 450.0 ? Clamp(Len(Tv) + 50.0, 118.0, Fast) : Dist > 700.0 ? C.VTop : Fast;
			Cmd K = Toward(C, Aim, Speed);
			// (inside 900 m his sight pulled on to her as hard as his aircraft turns: the nose that trails a crossing
			// bomber by twenty degrees lays no burst)
			if (Dist < 900.0) Bear(C, K);
			FlyIt(K, bStrafe ? 40.0 : 150.0);
			FightSpeed(C);
			C.Task = "attacking";
			// He opens by how fast he closes (head-on at 240 m/s, 750 m: a second and a half of fire to his break; from
			// behind at 45 m/s, 400 to 450 m), the steadier the closer; his bursts a second head-on, two from behind.
			const double Range = bStrafe ? 700.0 : Clamp(320.0 + 1.8 * Closing, 450.0, 800.0) - 60.0 * C.Skill;
			Squeeze(C, *T, G, Range, 12.0 * Deg, bHead ? 0.8 : 1.2, bHead ? 1.4 : bStern ? 2.2 : 1.8, Dt);
			// And breaks at the last moment, a second and a half out at the closing he has (no nearer than 130 m, close
			// astern 100), or as soon as another of the box is close before his nose.
			const double Near = bStrafe ? 330.0 : bHome ? Clamp(0.75 * Closing, 70.0, 190.0) : C.Pass == "close" ? Clamp(1.2 * Closing, 100.0, 300.0) : Clamp(1.5 * Closing, 130.0, 420.0);
			const bool bPast = C.StepT > 2.0 && Dist < 500.0 && ToT.Dot(Ahead(C.Hdg, C.Gam)) < 0.0;
			bool bCrowded = false;
			if (!bStrafe && !bHome)
			{
				const Vec Nose = Ahead(C.Hdg, C.Gam);
				for (int Key_ : MembersOf(E.Id))
				{
					const Craft& O = Crafts.find(Key_)->second;
					if (O.Key == T->Key || !Live(O)) continue;
					const Vec R = O.P - C.P;
					const double D = Len(R);
					if (D < Near && R.Dot(Nose) > 0.94 * D) bCrowded = true;
				}
			}
			// (a run that is not closing on her, a stern chase with nothing in hand, is given up for the next, not flown
			// on for half a minute)
			const bool bSlow = C.StepT > 6.0 && Closing < 30.0 && Dist > Range;
			// (SetPassFire: but one still closing on her at 40 m/s or more goes on in until he has fired: begun two kilometres
			// off, his way in takes longer than that, and he broke away 500 to 700 m short of her without a round)
			const bool bLate = C.StepT > (bStern ? 24.0 : 18.0) && !(bPassFire && Closing > 40.0 && C.StepT < 34.0);
			if (Dist < Near || bPast || bCrowded || bSlow || bLate) BreakOff(!C.bUnder);
			break;
		}
		case Phase::Break:
		{
			Cmd K;
			K.Hdg = C.Hdg;
			K.Spd = C.VTop;
			const bool bHead = C.Pass == "headon";
			if (C.bUnder)
			{
				// Rolled past the vertical his way and pulled through at once (the Abschwung): down under the box, then
				// right side up and on down and out to his side of it, from behind ahead under it, head-on behind it.
				const double Roll_ = bHead ? 2.5 : 3.0;
				K.bBank = C.StepT < Roll_;
				K.Bank = C.Hand * (bHead ? 115.0 : 140.0) * Deg;
				K.Gam = C.StepT < Roll_ ? -50.0 * Deg : -20.0 * Deg;
				if (C.StepT >= Roll_) K.Hdg = bHead ? C.Hdg : E.Face + C.Hand * (C.Pass == "beam" ? 20.0 : 55.0) * Deg;
			}
			else
			{
				// Pulled up over it, banked away his way.
				K.bBank = true;
				K.Bank = C.Hand * (bHead ? 25.0 : 60.0) * Deg;
				K.Gam = (bHead ? 25.0 : 30.0) * Deg;
				K.Spd = Fast;
			}
			FlyIt(K, 150.0);
			C.Task = "breaking";
			if (C.StepT > (C.bUnder ? (bHead ? 3.5 : 4.5) : 3.5))
			{
				C.Step = Phase::Climb;
				C.StepT = 0.0;
				C.Target = -1;
				C.HitLeg = 0;
				C.bLow = bSternKind && C.P.Z < Box.Z - 350.0;
				if (!Boss && Roll.U() < 0.4) C.Hand = -C.Hand;
			}
			break;
		}
		case Phase::Hold:
		{
			Cmd K;
			double Eta = 0.0;
			if (C.bAnywhere) K = Toward(C, Box + Up * 120.0, Fast);
			else
			{
				// On his perch, along with the box, in S-turns either side of its track to hold its speed with his own
				// fighting speed in hand, until his four's turn on the beat.
				const Vec P = HitPerch(C, Pass, Box, Fb, Rb);
				const double Wv = AirT * 2.0 * Pi / 24.0 + C.Weave;
				K = Steer(C, P + Rb * (350.0 * std::sin(Wv)), Bv + Rb * (350.0 * 2.0 * Pi / 24.0 * std::cos(Wv)), 0.08, 112.0, Fast);
				Eta = EtaTo(C, Box, Bv, Pass == "headon" ? 800.0 : 550.0);
				// (carried well off it: back round to it)
				if (Len(P - C.P) > 1600.0)
				{
					C.Step = Phase::Setup;
					C.StepT = 0.0;
					C.HitLeg = 1;
				}
			}
			FlyIt(K, 150.0);
			C.Task = "positioning";
			if (C.Step != Phase::Hold) break;
			// (a loss the battle has counted on this box at his group's guns, which the scene has yet to show, and
			// nobody going in: he goes now)
			const bool bDue = DueAllOn(E.Id, G.Id) > RunsOn(E.Id, G.Id);
			// (on his perch, he waits no more than 12 s for his turn on the beat: his group's guns are free on the box
			// all the while, the beat only times its passes)
			if (MayGo(C, W, Boss, Eta) || bDue || C.StepT > (C.bAnywhere ? 8.0 : 12.0)) StartRun(C, G, E, C.bAnywhere ? std::string("opening") : Pass);
			break;
		}
		case Phase::Climb:
		{
			// Away: straight on, fast, out from the box on his side of it, until he is clear of its gunners' reach. He
			// never turns back at it from close by.
			const double Side = Across >= 0.0 ? 1.0 : -1.0;
			const Vec Way = Norm(Norm(Vec(Rel.X, Rel.Y, 0.0), Rb * Side) + Rb * (Side * 0.6), Rb * Side);
			Cmd K;
			K.Hdg = std::atan2(Way.X, Way.Y);
			// (level out of his dive, and once a kilometre off, climbing back as he goes: the height his next pass wants
			// is won on the way out, not all of it on the way round)
			K.Gam = Flat(Rel) > 1000.0 && C.P.Z < Box.Z + 300.0 ? std::min(10.0 * Deg, ClimbMost(C)) : 0.0;
			K.Spd = C.VTop;
			Ease(C, K, 60.0 * Deg);
			FlyIt(K, 220.0);
			C.Task = "breaking";
			// (a loss the battle has counted on the box at his group's guns and nobody going in: round again as soon as
			// he is clear of its gunners' reach, a kilometre out)
			const bool bDueNow = DueAllOn(E.Id, G.Id) > RunsOn(E.Id, G.Id) && Flat(Rel) > 1000.0;
			if ((Flat(Rel) > 1600.0 && C.StepT > 3.0) || C.StepT > 10.0 || bDueNow)
			{
				C.Step = Phase::Setup;
				C.StepT = 0.0;
				C.HitLeg = 1;
			}
			break;
		}
		default:
		{
			// Back to his perch round the box's flank, 1.7 km out, out of its gunners' reach. Behind his perch he
			// overtakes it, steered on to it a little faster than the box, never under 125 m/s so as to climb as he
			// goes (and never at a point it carries away from him);
			// past it, he flies back down the flank until he is behind it and comes round on to it.
			const Vec P = HitPerch(C, Pass, Box, Fb, Rb);
			const Vec PRel = P - Box;
			const double PAlong = PRel.Dot(Fb), PAcross = PRel.Dot(Rb);
			const double Side = std::fabs(Across) > 300.0 ? (Across > 0.0 ? 1.0 : -1.0) : C.Hand;
			const double Flank = std::max(1700.0, std::fabs(PAcross));
			if (C.HitLeg != 2 && Along > PAlong + 600.0) C.HitLeg = 2;
			if (C.HitLeg == 2 && Along < PAlong - 300.0) C.HitLeg = 1;
			Vec To = P;
			Cmd K;
			if (C.HitLeg == 2)
			{
				To = Box + Fb * (PAlong - 600.0) + Rb * (Side * Flank) + Up * PRel.Z;
				K = Toward(C, To, Fast);
			}
			else
			{
				// (the box between him and his perch: up its flank first, a little ahead of him as he goes)
				const bool bAcross = (Across > 0.0) != (PAcross > 0.0) || std::fabs(Across) < 1200.0;
				if (bAcross && std::fabs(PAlong - Along) > 900.0 && std::fabs(Along) < 2500.0 && Along < PAlong)
				{
					To = Box + Fb * std::min(PAlong, Along + 1500.0) + Rb * (Side * Flank) + Up * PRel.Z;
				}
				K = Steer(C, To, Bv, 0.06, std::min(Fast, std::max(125.0, Len(Bv) + 15.0)), Fast);
			}
			// (height costs speed: with height to make he keeps his engine wide open and the speed of his dive, and
			// comes round in a climbing turn no harder than the climb can pay for)
			if (To.Z - C.P.Z > 60.0)
			{
				K.Spd = std::max(Fast, C.Spd);
				Ease(C, K, (C.Spd > 138.0 ? 45.0 : 66.0) * Deg);
			}
			FlyIt(K, 220.0);
			C.Task = "positioning";
			// A loss the battle has counted on this box at his group's guns, which the scene has yet to show, and
			// nobody going in: with the speed and the height for it he goes in now, from where he stands.
			const double Off = Len(Box - C.P);
			// (the box before him, within 70 degrees of his nose, and not far: never a stern chase from behind it)
			if (DueAllOn(E.Id, G.Id) > RunsOn(E.Id, G.Id) && Off < 2600.0 && C.Spd > 114.0 && C.P.Z > Box.Z - 300.0 && (Box - C.P).Dot(Ahead(C.Hdg)) > 0.34 * Off)
			{
				StartRun(C, G, E, "opening");
				break;
			}
			// (on his perch when he is by it with his nose the way the box goes)
			if ((Len(P - C.P) < 650.0 && Ahead(C.Hdg).Dot(Fb) > 0.5) || C.StepT > 110.0)
			{
				C.Step = Phase::Hold;
				C.StepT = 0.0;
			}
			break;
		}
		}
	}

	// Going home (SetGoHome; Brian, 11 December 2026: "When a fighter is out of ammo, or fuel they should leave the battle
	// and go home"; "After a certain amount of fighters head home, there should be a notification that they're retreating
	// back to refuel"). The battle's ledger of fight left (sim.ts, kit and vig: a group's ammunition, view extra.ammo)
	// runs a group dry over about four minutes of contact; the record has single-engined fighters of the war firing out
	// their ammunition in 15 to 30 seconds of trigger time (NOTES.md), spent over several passes, and a pilot whose guns
	// were empty broke off at once and went home with his wingman. So, with SetGoHome on, the pairs whose guns run dry
	// (SetSpent: by each pilot's own share, from a third of the group's ammunition left) turn for home together, the
	// wingman on his leader, and fly a straight line out of the fight, letting down gently, never circling by it; out of
	// it (7 km from the fight or 70 s on) they are gone from the fight for good (Leave: they fly on out of sight) and no
	// model is made in their place while half the group's models are still shown (Reconcile). Once a quarter of a
	// group's models have gone, the dispatch says so in plain words (air:homeward; the desk puts the group's name in,
	// AirDesk::Desk::Say).

	void Show::FlyHomeward(Craft& C, const Group& G, Craft* Follow, double Dt)
	{
		C.Task = "going home";
		Band& B = Bands[G.Id];
		auto Gone = [&](Craft& Q)
		{
			Leave(Q);
			if (Q.Doing != Role::Home) return;
			B.WentHome++;
			if (Q.Lead == Q.Key)
			{
				B.HomeLeaders++;
				// (his wingman with him: not left behind to fight on alone)
				Craft* Wm = Q.Wing ? Find(Q.Wing) : nullptr;
				if (Wm && Wm->Doing == Role::Fight && Wm->Lead == Q.Key)
				{
					Leave(*Wm);
					if (Wm->Doing == Role::Home) B.WentHome++;
				}
			}
			// (a quarter of the group gone home, two at the least: the dispatch, once)
			if (!B.bHomeSaid && B.WentHome >= 2 && 4 * B.WentHome >= std::max(1, G.Figures + B.WentHome))
			{
				B.bHomeSaid = true;
				Fx& D = Emit(FxKind::Dispatch, Vec(G.X, G.Y, G.Alt), "air:homeward", G.Id);
				D.Text = "Part of {n} is out of ammunition and heading home to rearm and refuel.";
				D.Side = G.Side;
			}
		};
		// The wingman on his leader, in formation, all the way; his leader gone, he goes with him.
		if (Follow && Follow != &C)
		{
			if (Follow->Doing == Role::Home)
			{
				if (C.StepT > 1.0) Gone(C);
				if (C.Doing == Role::Home) return;
			}
			else if (Live(*Follow) && Follow->Step == Phase::Away)
			{
				WingOn(C, *Follow, 70.0, 60.0, Dt);
				return;
			}
		}
		// Home: away from the target, as one going home flies on out of sight (Pilot, FlyHome), the one heading held
		// from the moment he turns for it, a little lower, at cruising speed.
		if (C.HomeAt < 0.0)
		{
			C.HomeAt = AirT;
			const Vec Away = Norm(Vec(C.P.X - TargetX, C.P.Y - TargetY, 0.0), Ahead(G.Face + Pi));
			C.HomeHdg = std::atan2(Away.X, Away.Y);
		}
		// (out of the fight: gone from it for good, flown on out of sight as one going home, Pilot's FlyHome, this step
		// and on; never while a burst the battle counted is on him, Leave)
		if (Flat(C.P - Vec(G.X, G.Y, 0.0) - FlownOff(G)) > 7000.0 || AirT - C.HomeAt > 70.0)
		{
			Gone(C);
			if (C.Doing == Role::Home) return;
		}
		Cmd K;
		K.Hdg = C.HomeHdg;
		const double Cruise = std::max(GroundAt(C.P.X, C.P.Y) + 900.0, G.Alt - 800.0);
		K.Gam = std::min(Clamp((Cruise - C.P.Z) / 800.0, -6.0 * Deg, 4.0 * Deg), std::max(0.0, ClimbMost(C)));
		K.Spd = 125.0;
		Ease(C, K, 35.0 * Deg);
		MindGround(C, K);
		Fly(C, K, Dt, true);
	}
