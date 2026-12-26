#include "Battle/AirShipFilm.h"

#include <algorithm>
#include <cmath>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double Deg = 3.14159265358979323846 / 180.0;

	double Long(const Vec& V)
	{
		return std::sqrt(V.Dot(V));
	}

	double Flat(const Vec& V)
	{
		return std::hypot(V.X, V.Y);
	}

	/** The way a compass heading points, and the way to its right (radians). */
	Vec HeadOf(double H)
	{
		return Vec(std::sin(H), std::cos(H), 0.0);
	}

	Vec RightOf(double H)
	{
		return Vec(std::cos(H), -std::sin(H), 0.0);
	}

	/** The way from an aircraft to what is looked at past her, and the picture's right and up about it, its right as near
	 * Level as can be. */
	struct Line
	{
		Vec Down, Right, Up;
		Line(const Vec& From, const Vec& To, const Vec& Level)
		{
			const Vec L = To - From;
			Down = L * (1.0 / std::max(1.0, Long(L)));
			Right = Level - Down * Level.Dot(Down);
			Right = Right * (1.0 / std::max(1e-6, Long(Right)));
			Up = Vec(Right.Y * Down.Z - Right.Z * Down.Y, Right.Z * Down.X - Right.X * Down.Z, Right.X * Down.Y - Right.Y * Down.X);
		}
	};

	Vec EyeBehind(const Vec& Hers, const Vec& To, const Vec& Level, double Span, double Side)
	{
		const Line L(Hers, To, Level);
		return Hers - L.Down * (AirShipFilm::Beyond * Span) + L.Right * (Side * AirShipFilm::Aside * Span) + L.Up * (AirShipFilm::Above * Span);
	}

	/** Level to the way from here to there, across the sea. */
	Vec Across(const Vec& From, const Vec& To)
	{
		const Vec L = To - From;
		const double F = std::max(1.0, Flat(L));
		return Vec(L.Y / F, -L.X / F, 0.0);
	}

	const AirShow::PlaneOut* PlaneBy(const AirShow::Show& Show, int Key)
	{
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.Key == Key && P.bShown && !P.bFalling && !P.bOnGround)
			{
				return &P;
			}
		}
		return nullptr;
	}

	const AirShow::Ship* ShipBy(const AirShow::Show& Show, int Id)
	{
		for (const AirShow::Ship& S : Show.Ships())
		{
			if (S.Id == Id)
			{
				return &S;
			}
		}
		return nullptr;
	}

	double GroundAt(const AirShow::Show& Show, const Vec& At)
	{
		return Show.Ground ? std::max(0.0, Show.Ground(At.X, At.Y)) : 0.0;
	}

	/** What is done to a ship, for whether it is worth the seeing: struck; ended; ended by her own magazine. */
	int DoneTo(bool bEnds, bool bBig)
	{
		return bEnds ? bBig ? 3 : 2 : 1;
	}

	/** Where a ship is looked at past an aircraft: a little up her side. */
	Vec Her(const AirShow::Ship& S)
	{
		return S.At + Vec(0.0, 0.0, 0.07 * S.Long);
	}
}

void AirShipFilm::Begin(Take Which, int InPlane, int InShip, double Air)
{
	What = Which;
	Plane = InPlane;
	Target = InShip;
	Shown = 0.0;
	StruckFor = MissedFor = -1.0;
	GoneAt = -1.0;
	bGlide = bEnded = false;
	Taken T;
	T.What = Which;
	T.From = Air;
	T.Plane = InPlane;
	T.Ship = InShip;
	All.push_back(T);
}

void AirShipFilm::End(double Air)
{
	if (On() && !All.empty() && All.back().Till < 0.0)
	{
		All.back().Till = Air;
	}
	What = Take::None;
	Out = AirDesk::BombEye::Shot();
	Rested = 0.0;
}

void AirShipFilm::GiveUp()
{
	End(LastAir);
	bOver = true;
}

bool AirShipFilm::TryTorpedoes(const AirShow::Show& Show, const Told& Now, double Air)
{
	const std::vector<AirShow::Show::ShipBlow> Blows = Show.BlowsToCome();
	for (const auto& [Id, G] : Show.Groups())
	{
		if (G.bFighter || G.Strike != "torpedo")
		{
			continue;
		}
		std::vector<const AirShow::PlaneOut*> Them;
		bool bGone = false;
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.Group == Id && P.bShown && !P.bFalling && !P.bOnGround)
			{
				Them.push_back(&P);
				bGone = bGone || P.StickAway > 0;
			}
		}
		if (Them.empty())
		{
			continue;
		}
		const auto Seen = DroppedAt.find(Id);
		if (bGone && Seen == DroppedAt.end())
		{
			DroppedAt[Id] = Air;
		}
		const double Since = !bGone ? -1.0 : Seen == DroppedAt.end() ? 0.0 : Air - Seen->second;
		// (whom they strike: of the ships near ahead one that ends, a great one before any other, else the first; and where
		// they strike none, the greatest near ahead, for the run alone)
		// (by the foremost of them: one made late can be far behind)
		const Vec Fore = HeadOf(Them.front()->Heading * Deg);
		const AirShow::PlaneOut* Lead = Them.front();
		for (const AirShow::PlaneOut* P : Them)
		{
			Lead = P->At.Dot(Fore) > Lead->At.Dot(Fore) ? P : Lead;
		}
		auto Ahead = [&](const AirShow::Ship& S)
		{
			const Vec Off = S.At - Lead->At;
			const double Far = Flat(Off), Before = Off.Dot(Fore);
			return Far < ReachM && Before > 0.45 * Far;
		};
		const auto Counts = [](const AirShow::Show::ShipBlow& B) { return !B.bEnds ? 1 : B.bBig ? 3 : 2; };
		const AirShow::Show::ShipBlow* Blow = nullptr;
		const AirShow::Ship* Mark = nullptr;
		for (const AirShow::Show::ShipBlow& B : Blows)
		{
			const AirShow::Ship* S = B.bTorpedo && B.Group == Id ? ShipBy(Show, B.Ship) : nullptr;
			if (S && Ahead(*S) && (!Blow || Counts(B) > Counts(*Blow) || (Counts(B) == Counts(*Blow) && B.At < Blow->At)))
			{
				Blow = &B;
				Mark = S;
			}
		}
		if (Blow ? Blow->At - Air > RunLeadS + AirShow::Show::TorpedoWait || Blow->At - Air < RunLeastS : Since < 0.0 || Since > 0.2 * RunMissS)
		{
			continue;
		}
		for (const AirShow::Ship& S : Show.Ships())
		{
			if (!Blow && !S.bSunk && Ahead(S) && (!Mark || S.Long - 0.1 * Flat(S.At - Lead->At) > Mark->Long - 0.1 * Flat(Mark->At - Lead->At)))
			{
				Mark = &S;
			}
		}
		if (!Mark)
		{
			continue;
		}
		// (the aircraft: one of the foremost, that passes near the ship but not over her before she is struck, with the
		// most others in the picture round her and none too near the eye, all the way in)
		const double Left = Blow ? std::max(1.0, Blow->At - Air) : RunMissS;
		auto Then = [&](const AirShow::PlaneOut& P, double T) { return P.At + HeadOf(P.Heading * Deg) * (std::max(60.0, P.Speed) * T); };
		const Vec To = Her(*Mark);
		double Best = -1e9;
		const AirShow::PlaneOut* With = nullptr;
		double BestSide = 1.0;
		for (const AirShow::PlaneOut* P : Them)
		{
			if (P->At.Dot(Fore) < Lead->At.Dot(Fore) - BehindM)
			{
				continue;
			}
			const double Wide = std::max(LeastSpan, P->Span);
			for (const double Way : { 1.0, -1.0 })
			{
				double Worth = 0.0;
				bool bClear = true;
				for (const double Share : { 0.0, 0.35, 0.7, 1.0 })
				{
					const Vec Hers = Then(*P, Left * Share);
					const Vec Eye = EyeBehind(Hers, To, Across(Hers, To), Wide, Way);
					const Line L(Eye, To, Across(Eye, To));
					for (const AirShow::PlaneOut* O : Them)
					{
						const Vec D = Then(*O, Left * Share) - Eye;
						const double Away = D.Dot(L.Down);
						bClear = bClear && Long(D) > Clear * Wide;
						Worth += Away > 0.0 && std::fabs(D.Dot(L.Right)) < Away * 0.95 * std::tan(0.5 * RunLens * Deg) ? 0.25 : 0.0;
					}
				}
				const double Near = Flat(To - Then(*P, Left));
				const double Keep = 0.5 * Mark->Long + OffShipM;
				Worth -= Near > Keep ? (Near - Keep) / 150.0 : 3.0;
				Worth -= bClear ? 0.0 : 4.0;
				if (Worth > Best)
				{
					Best = Worth;
					With = P;
					BestSide = Way;
				}
			}
		}
		if (!With || (Now.Seen && !Now.Seen(With->At, To)))
		{
			continue;
		}
		Begin(Take::Torpedoes, With->Key, Mark->Id, Air);
		++Runs;
		Group = Id;
		Span = std::max(LeastSpan, With->Span);
		Side = BestSide;
		At = With->At;
		Going = HeadOf(With->Heading * Deg) * With->Speed;
		Aim = To;
		GoneAt = Since >= 0.0 ? Air - Since : -1.0;
		EyeAt = EyeBehind(At, Aim, Across(At, Aim), Span, Side);
		EyeGoing = Going;
		Out.bCut = true;
		return true;
	}
	return false;
}

bool AirShipFilm::TryDive(const AirShow::Show& Show, const Told& Now, double Air)
{
	const std::vector<AirShow::Show::ShipBlow> Blows = Show.BlowsToCome();
	const AirShow::PlaneOut* With = nullptr;
	AirShow::Show::Diver Best;
	int BestWorth = 0;
	for (const AirShow::Show::Diver& D : Show.DiversDown())
	{
		const AirShow::PlaneOut* P = D.bStrikes ? PlaneBy(Show, D.Plane) : nullptr;
		if (!P)
		{
			continue;
		}
		const double Sink = P->Speed * std::sin(-P->Pitch * Deg);
		const double ToGo = Sink > 20.0 ? (P->At.Z - GroundAt(Show, P->At) - 600.0) / Sink : 1e9;
		if (ToGo > DiveLeadS || ToGo < DiveLeastS)
		{
			continue;
		}
		// (what her strike is to see: hers, and the most of what is still to come at another ship)
		int Worth = 1, Most = 1;
		for (const AirShow::Show::ShipBlow& B : Blows)
		{
			if (!B.bTorpedo && B.Group == D.Group && B.bEnds)
			{
				const int It = B.bBig ? 3 : 2;
				Worth = B.Ship == D.Ship ? std::max(Worth, It) : Worth;
				Most = B.Ship != D.Ship && B.Divers > 0 ? std::max(Most, It) : Most;
			}
		}
		if (Worth <= BestWorth || (Dives > 0 && (Worth < 2 || Worth < Most)) || (Now.Seen && !Now.Seen(P->At, D.Down)))
		{
			continue;
		}
		With = P;
		Best = D;
		BestWorth = Worth;
	}
	if (!With)
	{
		return false;
	}
	Begin(Take::Dive, With->Key, Best.Ship, Air);
	++Dives;
	Group = Best.Group;
	Span = std::max(LeastSpan, With->Span);
	Side = With->Key % 2 ? 1.0 : -1.0;
	At = With->At;
	Going = (Best.Down - With->At) * (With->Speed / std::max(1.0, Long(Best.Down - With->At)));
	Aim = Best.Down;
	Out.bCut = true;
	return true;
}

bool AirShipFilm::TryStrike(const AirShow::Show& Show, const Told& Now, double Air)
{
	using Due = AirShow::Show::StrikeDue;
	const std::vector<Due> All_ = Show.StrikesDue();
	// (nothing that has been seen done to her already; the larger ship of two)
	auto WorthOf = [&](const Due& D)
	{
		const AirShow::Ship* S = ShipBy(Show, D.Ship);
		const int Did = DoneTo(D.bEnds, D.bBig);
		const auto Had = Filmed.find(D.Ship);
		return !S || (Had != Filmed.end() && Had->second >= Did) ? 0.0 : Did + 0.001 * S->Long;
	};
	const Due* Next = nullptr;
	double Best = 0.0;
	for (const Due& D : All_)
	{
		const double Worth = D.In <= StrikeLeadS && D.In >= StrikeLeastS ? WorthOf(D) : 0.0;
		if (Worth > Best)
		{
			Best = Worth;
			Next = &D;
		}
	}
	if (!Next || (On() && Next->Ship == Target))
	{
		return false;
	}
	for (const Due& D : All_)
	{
		// (a ship's end soon after this one's hit: that is waited for)
		if (D.Ship != Next->Ship && D.In > StrikeLeadS && D.In < Next->In + StrikeWaitS && WorthOf(D) > Best + 0.9)
		{
			return false;
		}
	}
	const Due It = *Next;
	const AirShow::Ship* S = ShipBy(Show, It.Ship);
	End(Air);
	Begin(Take::Ship, -1, It.Ship, Air);
	++Strikes;
	Group = It.Group;
	Going = Vec();
	At = S->At;
	const auto G = Show.Groups().find(Group);
	if (It.bTorpedo && G != Show.Groups().end())
	{
		// (from the side the torpedo comes in on: its track, and the column it throws up)
		Going = Vec(G->second.X - S->At.X, G->second.Y - S->At.Y, 0.0);
	}
	ToShip(Show, Now);
	return true;
}

void AirShipFilm::Fly(const AirShow::Show& Show, double Step)
{
	// (her own way while she flies; shot down in the picture, the eye flies on as she was flying and she falls out of it)
	if (const AirShow::PlaneOut* P = PlaneBy(Show, Plane))
	{
		if (Step > 1e-6)
		{
			Going = (P->At - At) * (1.0 / Step);
		}
		At = P->At;
	}
	else
	{
		At = At + Going * Step;
		At.Z = std::max(At.Z, GroundAt(Show, At) + 2.0 * LowM);
	}
}

void AirShipFilm::ToShip(const AirShow::Show& Show, const Told& Now)
{
	const AirShow::Ship* S = ShipBy(Show, Target);
	if (!S)
	{
		return;
	}
	// (which side of her: her length across the picture, the diver coming away toward the eye, her sunlit side; nothing
	// in the way, neither another ship nor a hill)
	const double Off = std::clamp(ShipLongs * S->Long, ShipNearM, ShipFarM);
	const Vec Away = Vec(Going.X, Going.Y, 0.0) * (1.0 / std::max(1.0, Flat(Going)));
	const Vec Light = Vec(Now.Sun.X, Now.Sun.Y, 0.0) * (1.0 / std::max(1e-6, Flat(Now.Sun)));
	double Best = -1e9;
	for (int K = 0; K < 24; ++K)
	{
		const double Bearing = K * 15.0 * Deg;
		const Vec Way = HeadOf(Bearing);
		const Vec Eye = S->At + Way * Off;
		double Worth = 1.2 * std::fabs(Way.Dot(RightOf(S->Face))) + 0.5 * Way.Dot(Away) + (Flat(Now.Sun) > 1e-6 ? 0.35 * Way.Dot(Light) : 0.0);
		for (const AirShow::Ship& O : Show.Ships())
		{
			if (O.Id == S->Id)
			{
				continue;
			}
			// (as near as her hull comes to the line from the eye to the ship)
			const Vec To = O.At - Eye;
			const double Along = std::clamp(To.Dot(Way * -1.0), 0.0, Off);
			const double Gap = Flat(To + Way * Along) - 0.5 * O.Long;
			Worth -= Along < Off && Gap < 40.0 ? 2.0 : 0.0;
		}
		const double Stand = GroundAt(Show, Eye) + ShipHigh * Off;
		for (const double Share : { 0.0, 0.2, 0.4, 0.6, 0.8 })
		{
			const Vec On = Eye + Way * (-Off * Share);
			Worth -= GroundAt(Show, On) > Stand * (1.0 - Share) + 10.0 * Share - 4.0 ? 3.0 : 0.0;
		}
		if (Worth > Best)
		{
			Best = Worth;
			Round = Bearing;
		}
	}
	EyeAt = S->At + HeadOf(Round) * Off;
	EyeAt.Z = GroundAt(Show, EyeAt) + ShipHigh * Off;
	Aim = S->At + Vec(0.0, 0.0, ShipLookUp * Off);
	What = Take::Ship;
	All.back().What = Take::Ship;
	Out.bCut = true;
}

void AirShipFilm::Watch(const AirShow::Show& Show, const Told& Now)
{
	const double Air = Show.AirNow();
	const double Step = LastAir < 0.0 ? 0.0 : std::max(0.0, Air - LastAir);
	LastAir = Air;
	Out.bCut = false;
	if (bOver || !Show.ShipStruck())
	{
		Out = AirDesk::BombEye::Shot();
		return;
	}
	if (!On())
	{
		Rested += std::max(0.0, Now.Real);
		if (!Now.bFree || Now.bBombs || Now.QuietFor < QuietS)
		{
			return;
		}
		const bool bRested = Rested >= RestS && !Now.bLends;
		const bool bBegun = (bRested && Runs < RunsMost && TryTorpedoes(Show, Now, Air)) || (bRested && Dives < DivesMost && TryDive(Show, Now, Air))
			|| (Rested >= StrikeRestS && Strikes < StrikesMost && TryStrike(Show, Now, Air));
		if (!bBegun)
		{
			return;
		}
	}
	else
	{
		const double Real = std::max(0.0, Now.Real);
		Shown += Real;
		if (!Now.bFree)
		{
			GiveUp();
			return;
		}
		if (Now.bBombs)
		{
			End(Air);
			return;
		}
		StruckFor += StruckFor >= 0.0 ? Real : 0.0;
		MissedFor += MissedFor >= 0.0 ? Real : 0.0;
		Fly(Show, Step);
		// (the ship struck, or her end)
		for (const AirShow::Fx& E : Show.Effects)
		{
			if (E.Key != Target || (E.Kind != AirShow::FxKind::ShipHit && E.Kind != AirShow::FxKind::ShipSunk))
			{
				continue;
			}
			bEnded = bEnded || E.Kind == AirShow::FxKind::ShipSunk;
			int& Had = Filmed[Target];
			Had = std::max(Had, DoneTo(E.Kind == AirShow::FxKind::ShipSunk, E.Size >= 1.0));
			if (StruckFor < 0.0 && (GoneAt >= 0.0 || What == Take::Ship))
			{
				StruckFor = 0.0;
				All.back().StruckAt = Air;
			}
		}
		// (seen struck, and held for as long as it takes to see it: over to the next ship, if one is about to be)
		if (StruckFor >= (bEnded ? HeldEndS : HeldS) && Strikes < StrikesMost)
		{
			TryStrike(Show, Now, Air);
		}
	}

	const AirShow::Ship* S = ShipBy(Show, Target);
	if (!S)
	{
		End(Air);
		return;
	}
	const std::vector<AirShow::Show::ShipBlow> Blows = Show.BlowsToCome();
	if (What == Take::Torpedoes)
	{
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.Group == Group && P.StickAway > 0 && GoneAt < 0.0)
			{
				GoneAt = Air;
			}
		}
		const bool bHers = std::any_of(Blows.begin(), Blows.end(), [this](const AirShow::Show::ShipBlow& B) { return B.bTorpedo && B.Group == Group && B.Ship == Target; });
		const bool bNone = GoneAt >= 0.0 && Air > GoneAt + RunMissS && !bHers && StruckFor < 0.0;
		const bool bLate = GoneAt < 0.0 && Air > All.back().From + 4.0 * RunLeadS;
		if (Shown >= MostS || bNone || bLate || StruckFor >= (bEnded ? EndedS : StruckS))
		{
			End(Air);
			return;
		}
		const Vec To = Her(*S);
		Aim = Aim + (To - Aim) * (1.0 - std::exp(-Step / (0.4 * SwingS)));
		const Vec Was = EyeAt;
		bGlide = bGlide || StruckFor >= 0.0 || Flat(S->At - EyeAt) < StopLongs * S->Long;
		if (!bGlide)
		{
			EyeAt = EyeBehind(At, Aim, Across(At, Aim), Span, Side);
			EyeGoing = Step > 1e-6 && !Out.bCut ? (EyeAt - Was) * (1.0 / Step) : EyeGoing;
		}
		else
		{
			EyeGoing = EyeGoing * std::exp(-Step / GlideS);
			EyeAt = EyeAt + EyeGoing * Step;
		}
		EyeAt.Z = std::max(EyeAt.Z, GroundAt(Show, EyeAt) + LowM);
		Out.Eye = EyeAt;
		Out.Look = Aim;
		Out.Lens = RunLens;
		Out.OverGround = LowM;
	}
	else if (What == Take::Dive)
	{
		const AirShow::Show::Diver* Hers = nullptr;
		const std::vector<AirShow::Show::Diver> Down = Show.DiversDown();
		for (const AirShow::Show::Diver& D : Down)
		{
			Hers = D.Plane == Plane ? &D : Hers;
		}
		if (Hers)
		{
			Aim = Aim + (Hers->Down - Aim) * (1.0 - std::exp(-Step / (0.4 * SwingS)));
		}
		else if (GoneAt < 0.0)
		{
			GoneAt = Air; // (let go, or shot down on her way)
		}
		if (GoneAt >= 0.0 && Air >= GoneAt + DiveAfterS)
		{
			ToShip(Show, Now);
		}
		else
		{
			const double H = std::atan2(Going.X, Going.Y);
			const Vec Level = RightOf(H), Fore = HeadOf(H);
			Vec Look = Aim;
			// (never looked at from straight above, or the picture would turn about: the ship a little before her)
			const Vec D = Look - At;
			const double Before = D.Dot(Fore), Least = 0.18 * std::fabs(D.Z);
			if (Before < Least)
			{
				Look = Look + Fore * (Least - Before);
			}
			EyeAt = EyeBehind(At, Look, Level, Span, Side);
			Out.Eye = EyeAt;
			Out.Look = Look;
			Out.Lens = DiveLens;
			Out.OverGround = 60.0;
		}
	}
	if (What == Take::Ship)
	{
		bool bFalling = false;
		for (const AirShow::Thing& T : Show.Things())
		{
			bFalling = bFalling || (T.Kind == AirShow::ThingKind::Bomb && T.Ship == Target && T.Group == Group);
		}
		for (const AirShow::Show::StrikeDue& D : Show.StrikesDue())
		{
			bFalling = bFalling || D.Ship == Target;
		}
		if (!bFalling && StruckFor < 0.0 && MissedFor < 0.0)
		{
			MissedFor = 0.0;
		}
		if (Shown >= MostS || StruckFor >= (bEnded ? EndedS : StruckS) || (StruckFor < 0.0 && MissedFor >= MissedS))
		{
			End(Air);
			return;
		}
		const double Off = std::clamp(ShipLongs * S->Long, ShipNearM, ShipFarM);
		Round += ShipRoundDeg * Deg * Step;
		const double High = EyeAt.Z;
		EyeAt = S->At + HeadOf(Round) * Off;
		EyeAt.Z = std::max(High, GroundAt(Show, EyeAt) + 0.7 * ShipHigh * Off);
		Out.Eye = EyeAt;
		Out.Look = Aim;
		Out.Lens = ShipLens;
		Out.OverGround = 0.6 * ShipHigh * Off;
	}
	Out.What = AirDesk::BombEye::Part::Fall;
	Out.Plane = What == Take::Ship ? -1 : Plane;
}

// ---- The torpedoes' tracks.

AirShow::Vec AirTorpedoTracks::Track::At(double Air) const
{
	const double Share = std::clamp((Air - Began) / std::max(0.01, Ends - Began), 0.0, 1.0);
	return From + (To - From) * Share;
}

AirShow::Vec AirTorpedoTracks::Track::Way() const
{
	return (To - From) * (1.0 / std::max(0.01, Ends - Began));
}

AirShow::Vec AirTorpedoTracks::Whence(int Ship) const
{
	for (size_t K = All.size(); K-- > 0;)
	{
		if (All[K].Ship == Ship && All[K].bStrikes)
		{
			const Vec Back = All[K].From - All[K].To;
			return Back * (1.0 / std::max(1e-6, Flat(Back)));
		}
	}
	return Vec();
}

void AirTorpedoTracks::Lay(const AirShow::Show& Show, const AirShow::Ship& Her, int Group, const Vec& Way, double Along, double Clear, double Ends, bool bStrikes)
{
	const Vec Fore = HeadOf(Her.Face), Abeam = RightOf(Her.Face);
	const double Across = Way.Dot(Abeam) < 0.0 ? -1.0 : 1.0;
	// (a strike: her near side, Along of her length from amidships. A miss: over the line of her keel, Clear metres past
	// the end of her that Along names)
	const Vec Mark = bStrikes ? Her.At + Fore * (Along * Her.Long) - Abeam * (Across * 0.5 * Her.Beam)
		: Her.At + Fore * ((Along < 0.0 ? -1.0 : 1.0) * (0.5 * Her.Long + Clear));
	auto Free = [&Show, &Her, bStrikes](const Vec& P, double Berth)
	{
		if (GroundAt(Show, P) > 0.5)
		{
			return false;
		}
		for (const AirShow::Ship& S : Show.Ships())
		{
			const Vec Off = P - S.At;
			const double Beside = S.Id == Her.Id && bStrikes ? -2.0 : Berth;
			if (std::fabs(Off.Dot(HeadOf(S.Face))) < 0.5 * S.Long + Beside && std::fabs(Off.Dot(RightOf(S.Face))) < 0.5 * S.Beam + Beside)
			{
				return false;
			}
		}
		return true;
	};
	// (seen from where the sea is open all the way to her: in a harbour, from the quay or the ship before it)
	// (and moored in a row, side by side, it reaches the outermost of them)
	const double Step = 8.0, Room = 12.0, Seen = SeenS * RunMps;
	double Short = 0.0;
	while (bStrikes && Short < NestM && !Free(Mark - Way * (Short + Step), Room))
	{
		Short += Step;
	}
	double Back = Short, Past = 0.0;
	while (Back < Seen && Free(Mark - Way * (Back + Step), Room))
	{
		Back += Step;
	}
	while (Short > 0.0 && Free(Mark - Way * (Short - 1.0), 0.0))
	{
		Short -= 1.0; // (to that ship's very side)
	}
	while (!bStrikes && Past < PastM && Free(Mark + Way * (Past + Step), Room))
	{
		Past += Step;
	}
	if (Back - Short < (bStrikes ? OpenLeast : OpenMiss) || (!bStrikes && !Free(Mark, Room)))
	{
		return;
	}
	Track T;
	T.Number = static_cast<int>(All.size());
	T.Group = Group;
	T.Ship = Her.Id;
	T.bStrikes = bStrikes;
	T.From = Mark - Way * Back;
	T.To = Mark + Way * (Past - Short);
	T.From.Z = T.To.Z = 0.0;
	T.Began = Ends - (Back - Short) / RunMps;
	T.Ends = Ends + Past / RunMps;
	All.push_back(T);
}

void AirTorpedoTracks::Watch(const AirShow::Show& Show)
{
	if (!Show.ShipStruck())
	{
		return;
	}
	const double Air = Show.AirNow();
	const std::vector<AirShow::Show::ShipBlow> Blows = Show.BlowsToCome();
	for (size_t K = 0; K < Blows.size(); ++K)
	{
		const AirShow::Show::ShipBlow& B = Blows[K];
		const AirShow::Ship* Her = B.bTorpedo && B.At - Air <= SeenS ? ShipBy(Show, B.Ship) : nullptr;
		if (!Her)
		{
			continue;
		}
		// (its own already: as many of this group's on her as there are such blows up to this one)
		auto Same = [&B](int Group, int Ship, double At) { return Group == B.Group && Ship == B.Ship && std::fabs(At - B.At) < 0.5; };
		int Told = 0, Laid = 0;
		for (size_t J = 0; J <= K; ++J)
		{
			Told += Blows[J].bTorpedo && Same(Blows[J].Group, Blows[J].Ship, Blows[J].At) ? 1 : 0;
		}
		for (const Track& T : All)
		{
			Laid += T.bStrikes && Same(T.Group, T.Ship, T.Ends) ? 1 : 0;
		}
		if (Laid >= Told)
		{
			continue;
		}
		// (from where the group's aircraft are, at her; from far off, or none left, the way the group goes)
		Vec Mid;
		int Count = 0;
		Vec Way = HeadOf(0.0);
		for (const auto& [Id, G] : Show.Groups())
		{
			Way = Id == B.Group ? HeadOf(G.Face) : Way;
		}
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.Group == B.Group && P.bShown && !P.bFalling)
			{
				Mid += P.At;
				++Count;
			}
		}
		const Vec Off = Count > 0 ? Her->At - Mid * (1.0 / Count) : Vec();
		if (Flat(Off) > 0.6 * Her->Long && Flat(Off) < 5000.0)
		{
			Way = Vec(Off.X, Off.Y, 0.0) * (1.0 / Flat(Off));
		}
		// (never along her: turned toward her beam)
		const Vec Fore = HeadOf(Her->Face), Abeam = RightOf(Her->Face);
		if (std::fabs(Way.Dot(Abeam)) < AcrossLeast)
		{
			const double Side = Way.Dot(Abeam) < 0.0 ? -1.0 : 1.0, End = Way.Dot(Fore) < 0.0 ? -1.0 : 1.0;
			Way = Abeam * (Side * AcrossLeast) + Fore * (End * std::sqrt(1.0 - AcrossLeast * AcrossLeast));
		}
		// (each its own place along her: the first near amidships, the next before it, the next behind)
		const double Own = std::fmod(0.618 * (B.Ship + 3 * B.Group + 1), 1.0);
		const double Along = (Laid % 3 == 0 ? 0.0 : Laid % 3 == 1 ? 0.24 : -0.24) + 0.14 * (Own - 0.5);
		const size_t Were = All.size();
		Lay(Show, *Her, B.Group, Way, Along, 0.0, B.At, true);
		if (Were < All.size() && Laid == 0)
		{
			Lay(Show, *Her, B.Group, Way, 1.0, ClearLeast + ClearMore * Own, B.At - 1.1, false);
			Lay(Show, *Her, B.Group, Way, -1.0, ClearLeast + ClearMore * (1.0 - Own), B.At + 0.8, false);
		}
	}
}
