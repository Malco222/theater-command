#include "Battle/AirBailFilm.h"

#include <algorithm>
#include <cmath>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double Deg = 3.14159265358979323846 / 180.0;

	Vec FlatOf(const Vec& V)
	{
		return Vec(V.X, V.Y, 0.0);
	}

	/** The way a compass bearing points (radians). */
	Vec HeadOf(double H)
	{
		return Vec(std::sin(H), std::cos(H), 0.0);
	}

	Vec Between(const Vec& A, const Vec& B, double T)
	{
		return A + (B - A) * T;
	}

	/** How much of the way to go over something that takes Tau is gone in Step. */
	double Ease(double Step, double Tau)
	{
		return 1.0 - std::exp(-Step / Tau);
	}

	const AirShow::PlaneOut* FallingBy(const AirShow::Show& Show, int Key)
	{
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.Key == Key && P.bShown && P.bFalling && !P.bOnGround)
			{
				return &P;
			}
		}
		return nullptr;
	}

	bool IsMan(const AirShow::Thing& T)
	{
		return T.Kind == AirShow::ThingKind::Chute && T.Man.bOn;
	}

	double GroundAt(const AirShow::Show& Show, const Vec& At)
	{
		return Show.Ground ? std::max(0.0, Show.Ground(At.X, At.Y)) : 0.0;
	}

	/** How near any aircraft but Not comes to an eye that goes from At at Way (metres an air second) in the next For air
	 * seconds, over what it is to be kept off: 1 or more is clear. */
	double ClearOf(const AirShow::Show& Show, int Not, const Vec& At, const Vec& Way, double For)
	{
		double Least = 1e9;
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.Key == Not || !P.bShown || P.bOnGround)
			{
				continue;
			}
			const double H = P.Heading * Deg, Up = P.Pitch * Deg;
			const Vec Hers = (HeadOf(H) * std::cos(Up) + Vec(0.0, 0.0, std::sin(Up))) * P.Speed;
			const Vec Off = P.At - At, By = Hers - Way;
			const double Fast = By.Dot(By);
			const double When = Fast > 1e-6 ? std::clamp(-Off.Dot(By) / Fast, 0.0, For) : 0.0;
			Least = std::min(Least, (Off + By * When).Length() / std::max(AirBailFilm::ClearM, AirBailFilm::ClearSpans * P.Span));
		}
		return Least;
	}

	/** Where her fire is (the trail of a fall, by its key), or she where she has none. */
	Vec FireOf(const AirShow::Show& Show, const AirShow::PlaneOut& P)
	{
		Vec At = P.At;
		for (const AirShow::Fx& One : Show.Effects)
		{
			if (One.Kind == AirShow::FxKind::TrailMove && One.Key == P.Key * 8 + 1)
			{
				At = One.At;
			}
		}
		return At;
	}

	/** How far to a side of her flames her man Nth of Of is seen to pass (metres, where he is; FlameOffM at the most), as far
	 * as can be told; and where he passes before them, less than nothing: ten for each air second of it. From an eye Stand
	 * from her middle, which goes with him where bWith. Out: himself where he is out of her already. */
	double PastFlames(const AirShow::Show& Show, const AirShow::PlaneOut& P, const Vec& Going, const Vec& Stand, int Nth, int Of, const AirShow::Thing* Out, bool bWith)
	{
		const AirShow::Shape Hers = AirShow::ShapeOf(P.Model, P.bFighter);
		const double Up = P.Pitch * Deg, Cb = std::cos(P.Bank * Deg), Sb = std::sin(P.Bank * Deg);
		const Vec Head = HeadOf(P.Heading * Deg), F = Head * std::cos(Up) + Vec(0.0, 0.0, std::sin(Up)), Flat(Head.Y, -Head.X, 0.0), Over = Flat.Cross(F);
		const Vec R = Flat * Cb - Over * Sb, U = Over * Cb + Flat * Sb;
		const auto InHer = [&](const Vec& L) { return F * L.X + R * L.Y + U * L.Z; };
		// (they stream back along the way she goes)
		const Vec Root = FireOf(Show, P) - P.At, Back = Going.Unit(F) * -1.0;
		const AirBail::Door D = AirBail::DoorOf(Nth, Of, P.bFighter, static_cast<int>(Hers.Engines.size()), Hers.Long, Hers.Body, 1.0);
		Vec Him = Out ? Out->At - P.At : InHer(D.At), Goes = Out ? Out->Vel : Going + InHer(D.Push);
		const Vec Off = Stand - Him;
		constexpr double Dt = 0.1;
		double Least = AirBailFilm::FlameOffM, Before = 0.0;
		for (int K = 0; K < 16 && Him.Length() < 30.0; ++K)
		{
			const Vec Eye = bWith ? Him + Off : Stand, To = Him - Eye;
			double Past = AirBailFilm::FlameOffM;
			for (double S = 0.0; S <= AirBailFilm::FlameM; S += 1.0)
			{
				// (how far off his middle the line from the eye to that much of the flame goes by)
				const Vec On = Root + Back * S - Eye;
				Past = To.Dot(On) > 0.0 ? std::min(Past, To.Cross(On).Length() / std::max(1e-9, On.Length())) : Past;
			}
			Least = std::min(Least, Past);
			Before += Past < AirBailFilm::FlameHalfM ? Dt : 0.0;
			Vec There = P.At + Him;
			AirBail::Through(There, Goes, Dt, 55.0 * AirBail::Thin(There.Z), Show.BailsIn());
			Him = Him + (Goes - Going) * Dt;
		}
		return Before > 0.0 ? -10.0 * Before : Least;
	}

	/** Two men's together: the times before them summed, else the nearer. */
	double Both(double One, double Other)
	{
		return One < 0.0 || Other < 0.0 ? std::min(0.0, One) + std::min(0.0, Other) : std::min(One, Other);
	}
}

bool AirBailFilm::RunSoon(const AirShow::Show& Show, int MySide, double TargetX, double TargetY, double Within)
{
	bool bHis = false, bHisNear = false, bNear = false;
	for (const auto& [Id, G] : Show.Groups())
	{
		if (G.bFighter || G.Strike == "dive" || G.Strike == "torpedo")
		{
			continue;
		}
		const bool bThere = std::hypot(G.X - TargetX, G.Y - TargetY) < Within;
		bNear = bNear || bThere;
		bHis = bHis || G.Side == MySide;
		bHisNear = bHisNear || (bThere && G.Side == MySide);
	}
	return bHis ? bHisNear : bNear;
}

bool AirBailFilm::Waits(const AirShow::Show& Show, double Within) const
{
	if (bOver || static_cast<int>(All.size()) >= TakesMost)
	{
		return false;
	}
	auto High = [&Show](int Key) {
		const AirShow::PlaneOut* P = FallingBy(Show, Key);
		return P && P->At.Z - GroundAt(Show, P->At) >= HighM;
	};
	const std::vector<AirShow::Show::Leaving> Crews = Show.CrewsToLeave();
	return std::any_of(Crews.begin(), Crews.end(), [&](const AirShow::Show::Leaving& C) { return C.Men >= MenLeast && C.In < Within && High(C.Plane); })
		|| std::any_of(Show.Things().begin(), Show.Things().end(), [&](const AirShow::Thing& T) { return IsMan(T) && T.Man.Nth == 0 && T.Man.Of >= MenLeast && T.Age <= FirstS && High(T.Man.From); });
}

AirShow::Vec AirBailFilm::Beside() const
{
	const Vec Right(Fore.Y, -Fore.X, 0.0);
	return At + (Fore * -Behind + Right * (Side * Aside * std::cos(OverHer * Deg)) + Vec(0.0, 0.0, Aside * std::sin(OverHer * Deg))) * Span;
}

void AirBailFilm::RiseClear(const AirShow::Show& Show, double Step)
{
	const AirShow::PlaneOut* P = FallingBy(Show, Plane);
	double To = OverHer;
	if (P)
	{
		int Next = 1;
		for (const AirShow::Thing& T : Show.Things())
		{
			Next = IsMan(T) && T.Man.From == Plane && !T.Man.bHeld ? std::max(Next, T.Man.Nth + 1) : Next;
		}
		const double Was = OverHer;
		double Best = -1e9;
		// (the nearest height to the one it has that clears them, else the one that clears them best)
		for (int K = 0; K < 26 && Best < FlameOffM; ++K)
		{
			OverHer = Was + (K % 2 ? 4.0 : -4.0) * ((K + 1) / 2);
			if (OverHer < Overs[0] - 1e-9 || OverHer > Overs[4] + 1e-9 || (K > 0 && ClearOf(Show, Plane, Beside(), Going, BesideS) < 1.0))
			{
				continue;
			}
			const double Past = PastFlames(Show, *P, Going, Beside() - At, Next, All.back().Men, nullptr, true);
			if (Past > Best + 0.05)
			{
				Best = Past;
				To = OverHer;
			}
		}
		OverHer = Was;
	}
	OverGoing += (std::clamp((To - OverHer) * 3.0, -RiseMost, RiseMost) - OverGoing) * Ease(Step, 0.25);
	OverHer += OverGoing * Step;
}

bool AirBailFilm::Begin(const AirShow::Show& Show, const Told& Now, double Air)
{
	for (const AirShow::Thing& T : Show.Things())
	{
		if (!IsMan(T) || T.Man.Nth != 0 || T.Man.Of < MenLeast || T.Age < FirstS || T.Age > LateS)
		{
			continue;
		}
		const AirShow::PlaneOut* P = FallingBy(Show, T.Man.From);
		const bool bApart = std::any_of(Show.Things().begin(), Show.Things().end(), [&T](const AirShow::Thing& O) { return IsMan(O) && O.Man.From == T.Man.From && O.Man.Nth > 0; });
		if (!P || P->bFighter || bApart || P->Gone != 0 || P->At.Z - GroundAt(Show, P->At) < HighM || FlatOf(T.Vel).Length() < FastLeast)
		{
			continue;
		}
		// (over the deck with room under her, or wholly under it)
		if (Show.CloudTop > 0.0 && P->At.Z < Show.CloudTop + DeckM && P->At.Z > Now.Base - 0.2 * DeckM)
		{
			continue;
		}
		const double Up = P->Pitch * Deg;
		Going = (HeadOf(P->Heading * Deg) * std::cos(Up) + Vec(0.0, 0.0, std::sin(Up))) * P->Speed;
		// (the way she goes is told better by him who has just left her than by where she points)
		Fore = FlatOf(T.Vel).Unit(HeadOf(P->Heading * Deg));
		At = P->At;
		Span = P->Span;
		// The side of her the sun is on, and low over her; higher, or from the other side, where a man would pass before her
		// flames or an aircraft would be in the eye's way.
		const Vec Right(Fore.Y, -Fore.X, 0.0);
		const double Sunny = Now.Sun.Dot(Right) >= 0.0 ? 1.0 : -1.0;
		double Best = -1e9, BestSide = Sunny, BestHigh = Overs[0];
		for (const double TrySide : { Sunny, -Sunny })
		{
			for (const double TryHigh : Overs)
			{
				Side = TrySide;
				OverHer = TryHigh;
				if (Best >= FlameOffM || ClearOf(Show, P->Key, Beside(), Going, BesideS) < 1.0)
				{
					continue;
				}
				const Vec Stand = Beside() - At;
				const double Past = Both(PastFlames(Show, *P, Going, Stand, 0, T.Man.Of, &T, false), PastFlames(Show, *P, Going, Stand, 1, T.Man.Of, nullptr, true));
				if (Past > Best)
				{
					Best = Past;
					BestSide = TrySide;
					BestHigh = TryHigh;
				}
			}
		}
		if (Best < -10.0 * BeforeMostS)
		{
			continue;
		}
		Side = BestSide;
		OverHer = BestHigh;
		OverGoing = 0.0;
		What = Take::Beside;
		Plane = P->Key;
		Nth = -1;
		Began = Air;
		Shown = 0.0;
		FullFor = -1.0;
		Taken New;
		New.From = Air;
		New.Plane = Plane;
		New.Men = T.Man.Of;
		All.push_back(New);
		Out.bCut = true;
		return true;
	}
	return false;
}

void AirBailFilm::End(double Air)
{
	if (On() && !All.empty() && All.back().Till < 0.0)
	{
		All.back().Till = Air;
	}
	What = Take::None;
	Out = AirDesk::BombEye::Shot();
}

void AirBailFilm::GiveUp()
{
	End(LastAir);
	bOver = true;
}

bool AirBailFilm::GoWith(const AirShow::Show& Show, const Told& Now, double Air)
{
	// The next man out after BesideS; where none comes, or she is gone, the last one out who has not opened yet.
	const bool bLate = Air - Began >= BesideMostS || !FallingBy(Show, Plane);
	const AirShow::Thing* Him = nullptr;
	for (const AirShow::Thing& T : Show.Things())
	{
		if (!IsMan(T) || T.Man.From != Plane || T.Man.bHeld || T.Man.Nth == 0 || T.Age > T.Man.Opens - AirBail::FillS)
		{
			continue;
		}
		const bool bNext = Air - Began >= BesideS && T.Age - T.Man.Left <= 0.35;
		if ((bNext || bLate) && (!Him || T.Man.Nth > Him->Man.Nth))
		{
			Him = &T;
		}
	}
	if (!Him)
	{
		return false;
	}
	What = Take::Man;
	Nth = Him->Man.Nth;
	Base = Him->At;
	BaseGoing = Him->Vel;
	From = Off = Out.Eye - Him->At;
	Sees = Out.Look - Him->At;
	OffGoing = EyeGoing - Him->Vel;
	SeesGoing = LookGoing - Him->Vel;
	Turned = Freed = 0.0;
	const AirShow::PlaneOut* P = FallingBy(Show, Plane);
	const bool bCut = (P && FlatOf(Going).Length() < FastLeast) || From.Length() > FlyMostM;
	const Vec Hers = bCut && P ? FlatOf(P->At - Base).Unit(Fore) : Vec();
	All.back().OutAt = Air;
	All.back().Nth = Nth;
	// Round to where the rest of the raid is beyond him, by the light, and not far from where the eye is now.
	Vec Mean;
	int N = 0;
	for (const AirShow::PlaneOut& One : Show.Planes())
	{
		if (One.bShown && !One.bFighter && !One.bFalling && !One.bOnGround && (One.At - Base).Length() < 12000.0)
		{
			Mean += One.At;
			++N;
		}
	}
	// (where it will be, not where it is: it flies on while he hangs)
	const Vec Raid = N > 0 ? FlatOf(Mean * (1.0 / N) + Fore * 700.0 - Base).Unit(Fore) : Fore;
	const Vec Light = FlatOf(Now.Sun).Unit(Vec());
	const double Here = std::atan2(From.X, From.Y);
	double Best = -1e9;
	for (int K = 0; K < 36; ++K)
	{
		const double B = K * 10.0 * Deg, Swing = std::fabs(std::remainder(B - Here, 360.0 * Deg)) / (90.0 * Deg);
		const Vec Way = HeadOf(B);
		const Vec Stand = Way * HangM;
		const double Clear = ClearOf(Show, -1, Base + Stand, Vec(BaseGoing.X * 0.15, BaseGoing.Y * 0.15, -12.0), AheadS);
		const double Worth = -Way.Dot(Raid) + 0.45 * Way.Dot(Light) - 3.0 * std::max(0.0, 1.0 - Clear) - (bCut ? 2.5 * Way.Dot(Hers) : 0.55 * Swing * Swing);
		if (Worth > Best)
		{
			Best = Worth;
			Bearing = B;
		}
	}
	if (bCut)
	{
		From = Off = (HeadOf(Bearing) * std::cos(FallUp) + Vec(0.0, 0.0, std::sin(FallUp))) * FallM;
		Sees = OffGoing = SeesGoing = Vec();
		Freed = 1.0;
		Out.bCut = true;
		Out.Eye = Base + From;
		Out.Look = Base;
	}
	return true;
}

bool AirBailFilm::StayWith(const AirShow::Show& Show, const Told& Now, double Air, double Step)
{
	const AirShow::Thing* Him = nullptr;
	for (const AirShow::Thing& T : Show.Things())
	{
		if (IsMan(T) && T.Man.From == Plane && T.Man.Nth == Nth)
		{
			Him = &T;
		}
	}
	if (!Him)
	{
		return false;
	}
	// The eye's own place goes with him as on a spring: where the silk snatches him up it falls a few metres more.
	const int Steps = std::clamp(static_cast<int>(std::ceil(Step / 0.02)), 1, 400);
	const double H = Step / Steps;
	const auto Spring = [H](Vec& Place, Vec& Goes, const Vec& To, const Vec& ToGoes, double Stiff) {
		Goes += ((To - Place) * (Stiff * Stiff) + (ToGoes - Goes) * (2.0 * Stiff)) * H;
		Place += Goes * H;
	};
	Vec Lead = Him->At - Him->Vel * Step;
	for (int K = 0; K < Steps; ++K)
	{
		Lead += Him->Vel * H;
		Spring(Base, BaseGoing, Lead, Him->Vel, BaseStiff);
	}
	const double Since = Air - All.back().OutAt;
	// (the higher over him the eye was, the longer it takes to come down to him)
	const double Drops = DropS + DropMoreS * AirBail::Smooth((std::atan2(From.Z, std::max(1e-6, FlatOf(From).Length())) / Deg - 15.0) / 45.0);
	// (no nearer to him than she lets it: slow in a spin, she falls beside him for a while)
	const AirShow::PlaneOut* P = FallingBy(Show, Plane);
	const double Hers = P ? AirBail::Smooth(((P->At - Him->At).Length() / Span - 0.6) / 1.2) : 1.0;
	Freed = std::max(Freed, Hers);
	const double Near = AirBail::Smooth(Since / Drops) * Freed, Full = AirBail::Smooth((Him->Age - (Him->Man.Opens - AirBail::FillS - 0.7)) / 1.5);
	Turned += RoundDeg * Deg * Step * Full;
	// Where from: over from the place beside her to his own bearing, and down under him as he hangs.
	const double Here = std::atan2(From.X, From.Y), Swing = std::remainder(Bearing - Here, 360.0 * Deg);
	const double Flat = FlatOf(From).Length(), Long = From.Length();
	const double High = std::atan2(From.Z, std::max(1e-6, Flat));
	const double Round = Here + Swing * AirBail::Smooth(Since / 5.0) * Freed + (Swing >= 0.0 ? 1.0 : -1.0) * Turned;
	const double Rise = AirBail::Between(AirBail::Between(High, FallUp, Near), HangUp, Full);
	const double Far = AirBail::Between(AirBail::Between(Long, FallM, Near), HangM, Full);
	const Vec Way = HeadOf(Round) * std::cos(Rise) + Vec(0.0, 0.0, std::sin(Rise));
	Vec Stand = Way * Far;
	if (P)
	{
		const Vec Clear = Base + Stand - P->At;
		Stand += Clear.Unit(Way) * std::max(0.0, KeepOff * Span - Clear.Length());
	}
	// What is looked at: him, then the middle of him and his canopy, and he a little to one side, the raid on the other.
	const Vec Across(Way.Y, -Way.X, 0.0);
	const Vec Silk = (Show.BailsIn() - Him->Vel).Unit(Vec(0.0, 0.0, 1.0));
	const double Lags = AirBail::Between(0.45, 0.0, Full);
	const Vec Want = Between(Him->At, Base, Lags) + Silk * (LookUpM * Full) + Across * ((Swing >= 0.0 ? -1.0 : 1.0) * OffMiddleM * Full);
	for (int K = 0; K < Steps; ++K)
	{
		Spring(Off, OffGoing, Stand, Vec(), OffStiff);
		Spring(Sees, SeesGoing, Want - Base, (Him->Vel - BaseGoing) * (1.0 - Lags), SeesStiff);
	}
	const Vec Eye = Base + Off;
	Out.Eye = Eye;
	Out.Look = Base + Sees;
	if (Him->bOpen)
	{
		if (FullFor < 0.0)
		{
			All.back().FullAt = Air;
			FullFor = 0.0;
		}
		else
		{
			FullFor += std::max(0.0, Now.Real);
		}
	}
	return FullFor < HoldS && Him->Man.Down < 0.0 && Eye.Z > GroundAt(Show, Eye) + Out.OverGround;
}

void AirBailFilm::Watch(const AirShow::Show& Show, const Told& Now)
{
	const double Air = Show.AirNow();
	const double Step = LastAir < 0.0 ? 0.0 : std::max(0.0, Air - LastAir);
	LastAir = Air;
	Out.bCut = false;
	if (bOver || !Show.Bail())
	{
		Out = AirDesk::BombEye::Shot();
		return;
	}
	if (!On())
	{
		if (!Now.bFree || Now.bSoon || Now.QuietFor < QuietS || static_cast<int>(All.size()) >= TakesMost || !Begin(Show, Now, Air))
		{
			return;
		}
	}
	else
	{
		Shown += std::max(0.0, Now.Real);
		if (!Now.bFree || Shown >= MostS)
		{
			End(Air);
			return;
		}
	}
	Out.What = AirDesk::BombEye::Part::Fall;
	Out.Lens = Lens;
	Out.OverGround = 12.0;
	Out.Plane = Plane;
	if (What == Take::Beside)
	{
		// (her own way while she is there; gone, the eye flies on as she was flying)
		if (const AirShow::PlaneOut* P = FallingBy(Show, Plane))
		{
			if (Step > 1e-6)
			{
				Going = (P->At - At) * (1.0 / Step);
			}
			At = P->At;
		}
		else
		{
			At += Going * Step;
		}
		const Vec Flat = FlatOf(Going);
		Fore = Flat.Length() > 10.0 ? Between(Fore, Flat.Unit(), Ease(Step, 0.8)).Unit(Fore) : Fore;
		RiseClear(Show, Step);
		// (from her toward the men behind her, more and more)
		const double Back = 0.2 + 0.13 * AirBail::Smooth((Air - Began) / BesideS);
		const Vec Eye = Beside(), Look = At - Fore * (Back * Span) + Vec(0.0, 0.0, 0.04 * Span);
		const bool bFirst = Out.bCut || Step <= 1e-6;
		EyeGoing = bFirst ? Going : (Eye - Out.Eye) * (1.0 / Step);
		LookGoing = bFirst ? Going : (Look - Out.Look) * (1.0 / Step);
		Out.Eye = Eye;
		Out.Look = Look;
		if (GoWith(Show, Now, Air))
		{
			return;
		}
		if (Air - Began > 2.0 * BesideMostS)
		{
			End(Air);
		}
	}
	else if (!StayWith(Show, Now, Air, Step))
	{
		End(Air);
	}
}
