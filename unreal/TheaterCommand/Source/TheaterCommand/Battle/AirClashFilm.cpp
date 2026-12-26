#include "Battle/AirClashFilm.h"

#include "Battle/AirLee.h"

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

	double Smooth(double T)
	{
		const double C = std::clamp(T, 0.0, 1.0);
		return C * C * (3.0 - 2.0 * C);
	}

	/** Metres an air second: nose and path are one, as the show flies them. */
	Vec GoesOf(const AirShow::PlaneOut& P)
	{
		const double Up = P.Pitch * Deg;
		return (HeadOf(P.Heading * Deg) * std::cos(Up) + Vec(0.0, 0.0, std::sin(Up))) * P.Speed;
	}

	double Angle(const Vec& A, const Vec& B)
	{
		return std::atan2(A.Cross(B).Length(), A.Dot(B));
	}

	bool Flies(const AirShow::PlaneOut& P)
	{
		return P.bShown && !P.bOnGround;
	}

	bool IsBomber(const AirShow::PlaneOut& P)
	{
		return Flies(P) && !P.bFighter && !P.bFalling;
	}

	const AirShow::PlaneOut* Find(const AirShow::Show& Show, int Key)
	{
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.Key == Key && Flies(P))
			{
				return &P;
			}
		}
		return nullptr;
	}

	double GroundAt(const AirShow::Show& Show, const Vec& At)
	{
		return Show.Ground ? std::max(0.0, Show.Ground(At.X, At.Y)) : 0.0;
	}

	/** What an eye is kept off an aircraft by, metres. */
	double KeepOff(const AirShow::PlaneOut& P)
	{
		return std::max(AirClashFilm::ClearM, AirClashFilm::ClearSpans * P.Span);
	}

	/** How near any aircraft but Not comes to an eye that goes from At at Goes in the next For air seconds, over what it is
	 * to be kept off: 1 or more is clear. */
	double ClearOf(const AirShow::Show& Show, int Not, const Vec& At, const Vec& Goes, double For)
	{
		double Least = 1e9;
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			const Vec Off = P.At - At;
			if (P.Key == Not || !Flies(P) || Off.Dot(Off) > 9.0e6)
			{
				continue;
			}
			const Vec By = GoesOf(P) - Goes;
			const double Fast = By.Dot(By);
			const double When = Fast > 1e-6 ? std::clamp(-Off.Dot(By) / Fast, 0.0, For) : 0.0;
			Least = std::min(Least, (Off + By * When).Length() / KeepOff(P));
		}
		return Least;
	}

	/** Whether the smoke of one who burns blows over such an eye in the next For air seconds, hers it is beside too (AirLee). */
	bool Smoked(const AirShow::Show& Show, const Vec& At, const Vec& Goes, double For)
	{
		return std::any_of(Show.Planes().begin(), Show.Planes().end(), [&](const AirShow::PlaneOut& P) { return P.bBurning && Flies(P) && AirLee::Blown(P.At, GoesOf(P), At, Goes, For); });
	}

	/** Whether a place is on the same side of the deck of cloud as another, and off it. */
	bool SameSky(const AirShow::Show& Show, double Base, const Vec& A, const Vec& B)
	{
		const double Top = Show.CloudTop;
		return Top <= 0.0 || (A.Z > Top + AirClashFilm::DeckM && B.Z > Top + AirClashFilm::DeckM) || (A.Z < Base - AirClashFilm::DeckM && B.Z < Base - AirClashFilm::DeckM);
	}

	/** Whether the first of her crew has left her a moment ago: what is about her men is AirBailFilm's. */
	bool CrewLeaves(const AirShow::Show& Show, int Key)
	{
		return std::any_of(Show.Things().begin(), Show.Things().end(), [Key](const AirShow::Thing& T) { return T.Kind == AirShow::ThingKind::Chute && T.Man.bOn && T.Man.From == Key && T.Age >= AirClashFilm::LeftS; });
	}

	/** Where a way from the eye lies in a picture so many degrees across: 0 its middle, 1 its edges. */
	bool Framed(const Vec& Way, double Lens, const Vec& To, double& X, double& Y)
	{
		const Vec Right = Vec(Way.Y, -Way.X, 0.0).Unit(Vec(1.0, 0.0, 0.0)), Up = Right.Cross(Way);
		const double Deep = To.Dot(Way), Half = std::tan(0.5 * Lens * Deg);
		if (Deep <= 1e-3)
		{
			return false;
		}
		X = To.Dot(Right) / (Deep * Half);
		Y = To.Dot(Up) / (Deep * Half * 9.0 / 16.0);
		return std::fabs(X) < 1.0 && std::fabs(Y) < 1.0;
	}
}

std::vector<AirClashFilm::Run> AirClashFilm::Runs(const AirShow::Show& Show)
{
	std::vector<Run> Them;
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		if (!Flies(P) || !P.bFighter || P.bFalling || P.Target < 0 || P.Task != "attacking")
		{
			continue;
		}
		const AirShow::PlaneOut* Her = Find(Show, P.Target);
		if (!Her || !IsBomber(*Her))
		{
			continue;
		}
		Run It;
		It.Him = &P;
		It.Her = Her;
		It.Goes = GoesOf(P);
		It.HersGoes = GoesOf(*Her);
		const Vec Off = P.At - Her->At, By = It.Goes - It.HersGoes;
		It.Off = Off.Length();
		It.Closing = -By.Dot(Off) / std::max(1.0, It.Off);
		It.In = (It.Off - BreakM) / std::max(1.0, It.Closing);
		It.Pass = -Off.Dot(By) / std::max(1.0, By.Dot(By));
		It.Miss = (Off + By * It.Pass).Length();
		if (It.Pass <= 0.0 || It.Miss > MissM || It.Closing < CloseLeast)
		{
			continue;
		}
		int Box = 0;
		for (const AirShow::PlaneOut& Q : Show.Planes())
		{
			const double Far = IsBomber(Q) ? (Q.At - Her->At).Length() : 1e9;
			Box += Far < BoxM ? 1 : 0;
			It.Near += Q.Key != Her->Key && Far < NearM ? 1 : 0;
		}
		if (Box >= BoxLeast)
		{
			Them.push_back(It);
		}
	}
	return Them;
}

void AirClashFilm::Turn(const Vec& To, double Step)
{
	// A spring on the way the eye looks, with a most to how fast it turns, so that one who goes by close is not whipped after.
	const int Steps = std::clamp(static_cast<int>(std::ceil(Step / 0.02)), 1, 400);
	const double H = Step / Steps, Most = TurnMost * Deg;
	for (int K = 0; K < Steps; ++K)
	{
		Turning += ((To - Way) * (TurnStiff * TurnStiff) - Turning * (2.0 * TurnStiff)) * H;
		const double Fast = Turning.Length();
		if (Fast > Most)
		{
			Turning = Turning * (Most / Fast);
		}
		Way = (Way + Turning * H).Unit(Way);
	}
}

void AirClashFilm::End(double Air)
{
	if (On() && !All.empty() && All.back().Till < 0.0)
	{
		All.back().Till = Air;
	}
	What = Take::None;
	Out = AirDesk::BombEye::Shot();
}

void AirClashFilm::GiveUp()
{
	End(LastAir);
	bOver = true;
}

bool AirClashFilm::Follow(const AirShow::Show& Show, const Told& Now, double Air, Take As, double Least, double Most)
{
	const Run* One = nullptr;
	double Best = -1e9, Side = 1.0;
	const std::vector<Run> Them = Runs(Show);
	for (const Run& It : Them)
	{
		if (It.In > Most || It.In < Least || (As == Take::Next && It.Near < NearLeast) || !SameSky(Show, Now.Base, It.Him->At, It.Her->At))
		{
			continue;
		}
		const Vec Ahead = It.Goes.Unit(), Right = Vec(Ahead.Y, -Ahead.X, 0.0).Unit(Vec(1.0, 0.0, 0.0));
		for (const double Try : { 1.0, -1.0 })
		{
			const Vec EyeAt = It.Him->At - Ahead * BackM + Vec(0.0, 0.0, UpM) + Right * (Try * SideM);
			if (ClearOf(Show, It.Him->Key, EyeAt, It.Goes, 1.5) < 1.0 || EyeAt.Z < GroundAt(Show, EyeAt) + LowM || Angle(It.Him->At - EyeAt, It.Her->At - EyeAt) > BothMost * Deg)
			{
				continue;
			}
			// (nearly there, the light on this side of him, at her rather than past her, and she one of many)
			const double Worth = -0.5 * std::fabs(It.In - 0.5 * (Least + Most)) + 0.6 * Now.Sun.Dot(Right * Try) - It.Miss / 250.0 + 0.08 * std::min(It.Near, 8);
			if (Worth > Best)
			{
				Best = Worth;
				One = &It;
				Side = Try;
			}
		}
	}
	if (!One)
	{
		return false;
	}
	What = As;
	Since = Air;
	Lead = One->Him->Key;
	Prey = One->Her->Key;
	Hand = Side;
	Nose = One->Goes.Unit();
	BrokeAt = -1.0;
	Turning = Vec();
	EyeGoing = One->Goes;
	Out.bCut = true;
	return true;
}

bool AirClashFilm::Behind(const AirShow::Show& Show, const Told& Now, double Air, double Step)
{
	const AirShow::PlaneOut* Him = Find(Show, Lead);
	const AirShow::PlaneOut* Her = Him && Him->Target >= 0 ? Find(Show, Him->Target) : nullptr;
	if (Her && IsBomber(*Her))
	{
		Prey = Her->Key;
	}
	Her = Find(Show, Prey);
	if (!Him || !Her || Air - Since > BehindMostS)
	{
		return GoAlong(Show, Now, Air);
	}
	const Vec Goes = GoesOf(*Him);
	Nose = (Nose + (Goes.Unit(Nose) - Nose) * (1.0 - std::exp(-Step / 0.3))).Unit(Nose);
	const Vec Right = Vec(Nose.Y, -Nose.X, 0.0).Unit(Vec(1.0, 0.0, 0.0));
	const Vec EyeAt = Him->At - Nose * BackM + Vec(0.0, 0.0, UpM) + Right * (Hand * SideM);
	if (Step > 1e-6 && !Out.bCut)
	{
		EyeGoing += ((EyeAt - Out.Eye) * (1.0 / Step) - EyeGoing) * (1.0 - std::exp(-Step / 0.08));
	}
	// (between him, low in the picture, and those he goes for)
	const Vec Hers = (Her->At - EyeAt).Unit(), His = (Him->At - EyeAt).Unit();
	// (the picture is lower than it is wide: he who goes in from below her is held in it by how far under her he is)
	const double Under = std::fabs(std::asin(std::clamp(Hers.Z, -1.0, 1.0)) - std::asin(std::clamp(His.Z, -1.0, 1.0))) / Deg;
	const double Toward = std::min({ 0.66, HimOff / std::max(1.0, Angle(Hers, His) / Deg), HimUnder / std::max(1.0, Under) });
	const Vec Look = Hers * Toward + His * (1.0 - Toward);
	if (Out.bCut)
	{
		Way = Look.Unit(Nose);
	}
	else
	{
		Turn(Look.Unit(Way), Step);
	}
	Out.Eye = EyeAt;
	Out.Look = EyeAt + Way * 100.0;
	Out.Plane = Lead;
	Out.Lens = WithLens;
	const bool bGoesIn = !Him->bFalling && Him->Task == "attacking";
	BrokeAt = bGoesIn ? -1.0 : BrokeAt < 0.0 ? Air : BrokeAt;
	if (What == Take::First && Air - Since >= TakeLeastS)
	{
		// Cut from to the bomber's side as he is about to fire; and where he has turned away, to one another comes at.
		const std::vector<Run> Them = Runs(Show);
		const bool bNear = std::any_of(Them.begin(), Them.end(), [this](const Run& R) { return R.Him->Key == Lead && R.In <= CutS; });
		if ((bNear || !bGoesIn) && (StandBy(Show, Now, Air) || (!bGoesIn && GoNext(Show, Now, Air))))
		{
			return true;
		}
	}
	// How far the eye may go on as it goes now, measured from the formation, before it is as near one of them as it may be.
	const Vec By = EyeGoing - GoesOf(*Her);
	const double Fast = By.Length();
	const Vec Along = By.Unit(Nose);
	double Room = (Her->At - EyeAt).Length();
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		const Vec Off = P.At - EyeAt;
		const double Ahead = Off.Dot(Along), Keep = std::max(RestM, RestSpans * P.Span), Aside = (Off - Along * Ahead).Length();
		if (IsBomber(P) && Ahead > 0.0 && Aside < Keep)
		{
			Room = std::min(Room, Ahead - std::sqrt(Keep * Keep - Aside * Aside));
		}
	}
	// Cut from, once he has rolled away or before she is out of the picture or the eye among them, to those who fly on.
	double X = 0.0, Y = 0.0;
	const bool bHer = Framed(Way, WithLens, Hers, X, Y) && std::max(std::fabs(X), std::fabs(Y)) < 0.9;
	// (hit by her gunners as the take has just begun, he turns for home: stayed with until it has stood long enough to be seen)
	const bool bLeft = !bGoesIn && Air - BrokeAt >= BrokeS && Air - Since >= TakeLeastS;
	if (bLeft || Room < NearS * Fast || (!bHer && !Her->bFalling && Air - Since >= TakeLeastS))
	{
		return GoAlong(Show, Now, Air);
	}
	return true;
}

bool AirClashFilm::GoNext(const AirShow::Show& Show, const Told& Now, double Air)
{
	if (!Follow(Show, Now, Air, Take::Next, NextLeastS, NextMostS))
	{
		return false;
	}
	Taken& Film = All.back();
	Film.NextAt = Air;
	Film.Next = Lead;
	Film.Second = Prey;
	return Behind(Show, Now, Air, 0.0);
}

bool AirClashFilm::StandBy(const AirShow::Show& Show, const Told& Now, double Air)
{
	double Best = 0.0;
	const Run* Of = nullptr;
	Vec BestStand;
	const std::vector<Run> Them = Runs(Show);
	const bool bHis = std::any_of(Them.begin(), Them.end(), [this](const Run& R) { return R.Him->Key == Lead; });
	for (const Run& It : Them)
	{
		if (It.In < CutLeastS || (bHis ? It.Him->Key != Lead : It.In > CutS + 0.9))
		{
			continue;
		}
		const Vec Off = It.Him->At - It.Her->At, By = It.Goes - It.HersGoes, From = FlatOf(Off).Unit(HeadOf(It.Her->Heading * Deg));
		const double Bearing = std::atan2(From.X, From.Y) + 180.0 * Deg, Span = It.Her->Span;
		// Off the far side of her from him: he comes on beside her in the picture, neither behind her nor out of it, nobody
		// between him and the eye, others of her formation about her, the light on this side of her.
		for (const double Far : Offs)
		{
			for (const double High : Highs)
			{
				for (int K = 0; K < 11; ++K)
				{
					const double Round = Bearing + (K % 2 ? 1.0 : -1.0) * Rounds[(K + 1) / 2] * Deg;
					const Vec Place = (HeadOf(Round) * std::cos(High * Deg) + Vec(0.0, 0.0, std::sin(High * Deg))) * (Far * Span);
					const Vec EyeAt = It.Her->At + Place;
					if (EyeAt.Z < GroundAt(Show, EyeAt) + LowM + 4.0 || !SameSky(Show, Now.Base, EyeAt, It.Her->At) || ClearOf(Show, It.Her->Key, EyeAt, It.HersGoes, It.Pass + PastS) < 1.0 || Smoked(Show, EyeAt, It.HersGoes, It.Pass + PastS))
					{
						continue;
					}
					const Vec Hers = (Place * -1.0).Unit();
					double Worth = 2.0 + 0.5 * Now.Sun.Dot(Place.Unit()) - 0.2 * std::fabs(Far - 2.0);
					Vec Mid;
					for (const double T : { 0.0, 0.25, 0.5, 0.75 })
					{
						const Vec To = Off + By * (It.Pass * T) - Place;
						const double Apart = Angle(Hers, To) / Deg;
						// (her own half breadth there, some 12 degrees; the picture holds 22 to each side of its middle)
						Worth -= 0.06 * std::max(0.0, 13.0 - Apart) + 0.07 * std::max(0.0, Apart - 18.0);
						Mid += To.Unit() * 0.25;
						for (const AirShow::PlaneOut& Q : Show.Planes())
						{
							const Vec Hides = Q.At - EyeAt;
							if (Q.Key != It.Her->Key && IsBomber(Q) && Hides.Length() < std::min(900.0, To.Length()) && Angle(Hides, To) < std::atan(0.55 * Q.Span / std::max(1.0, Hides.Length())))
							{
								Worth -= 0.45;
							}
						}
					}
					// (looked up at against the sky, rather than down on against the country)
					Worth += 0.6 * std::clamp(Mid.Z / 0.2, -1.0, 1.0);
					const Vec Middle = (Hers + Mid.Unit(Hers)).Unit(Hers);
					int Others = 0;
					for (const AirShow::PlaneOut& Q : Show.Planes())
					{
						const Vec To = Q.At - EyeAt;
						Others += Q.Key != It.Her->Key && IsBomber(Q) && To.Length() < 900.0 && Angle(To, Middle) < 20.0 * Deg ? 1 : 0;
					}
					Worth += 0.12 * std::min(Others, 5);
					if (Worth > Best)
					{
						Best = Worth;
						Of = &It;
						BestStand = Place;
					}
				}
			}
		}
	}
	if (!Of)
	{
		return false;
	}
	What = Take::Beside;
	FellAt = -1.0;
	FireAt = -1.0;
	Sinks = 0.0;
	Lead = Of->Him->Key;
	Prey = Of->Her->Key;
	At = Of->Her->At;
	Going = Of->HersGoes;
	Stand = BestStand;
	Turning = Vec();
	Taken& Film = All.back();
	Since = Film.BesideAt = Air;
	Film.First = Lead;
	Film.Bomber = Prey;
	Out.bCut = true;
	return Beside(Show, Now, Air, 0.0);
}

void AirClashFilm::SeeFire(const AirShow::Show& Show, const Told& Now, const AirShow::PlaneOut& Her, double Air)
{
	// He has come from the far side of her, and the engine he has set on fire is the one on that side: where her body is
	// between it and the eye, the eye goes over her back or under her, the nearer of the two that is clear on the way and there.
	const double Far = Stand.Length(), H = Her.Heading * Deg;
	const Vec Flat = FlatOf(Stand).Unit(HeadOf(H));
	FireAt = Air;
	HighFrom = HighTo = std::asin(std::clamp(Stand.Z / std::max(1.0, Far), -1.0, 1.0));
	if (std::fabs(Her.Burns.Y) < FireOffM || Her.Burns.Y * Flat.Dot(Vec(std::cos(H), -std::sin(H), 0.0)) > 0.0)
	{
		return;
	}
	double Least = 1e9;
	for (const double High : { FireHigh * Deg, -FireHigh * Deg })
	{
		const double By = std::fabs(High - HighFrom) - (High > 0.0 ? FireOver * Deg : 0.0);
		bool bFree = std::fabs(HighFrom) < std::fabs(High) && By < Least;
		for (const double T : { 0.5, 1.0 })
		{
			const double Up = HighFrom + (High - HighFrom) * T;
			const Vec EyeAt = Her.At + Flat * (Far * std::cos(Up)) + Vec(0.0, 0.0, Far * std::sin(Up)) + Going * (FireS * T);
			bFree = bFree && EyeAt.Z > GroundAt(Show, EyeAt) + LowM && SameSky(Show, Now.Base, EyeAt, Her.At);
			bFree = bFree && ClearOf(Show, Prey, EyeAt - Going * (FireS * T), Going, FireStayS) >= 1.0 && !Smoked(Show, EyeAt - Going * (FireS * T), Going, FireStayS);
		}
		if (bFree)
		{
			Least = By;
			HighTo = High;
		}
	}
}

bool AirClashFilm::Beside(const AirShow::Show& Show, const Told& Now, double Air, double Step)
{
	const AirShow::PlaneOut* Her = Find(Show, Prey);
	const bool bFell = Her && Her->bFalling;
	FellAt = !bFell ? -1.0 : FellAt < 0.0 ? Air : FellAt;
	if (Her && !bFell)
	{
		Going += (GoesOf(*Her) - Going) * (1.0 - std::exp(-Step / 0.5));
		At = Her->At;
	}
	else
	{
		// (going down she draws away below; the eye sinks after her a little, where that brings it near nobody else)
		At += Going * Step;
		const double Down = bFell ? (Her->At.Z - At.Z) / 2.5 : 0.0;
		const bool bClear = ClearOf(Show, Prey, At + Stand, Going + Vec(0.0, 0.0, Down), 1.6) >= 1.0;
		Sinks += ((bClear ? Down : 0.0) - Sinks) * (1.0 - std::exp(-Step / 0.3));
		At.Z += Sinks * Step;
	}
	Taken& Film = All.back();
	const AirShow::PlaneOut* Him = Find(Show, Lead);
	const double S = RoundDeg * Deg * Step, C = std::cos(S), N = std::sin(S);
	Stand = Vec(Stand.X * C + Stand.Y * N, Stand.Y * C - Stand.X * N, Stand.Z);
	if (Her && !bFell && Her->bBurning && FireAt < 0.0 && All.back().PastAt >= 0.0)
	{
		SeeFire(Show, Now, *Her, Air);
	}
	const double Burns = FireAt < 0.0 ? 0.0 : Smooth((Air - FireAt) / FireS);
	if (HighTo != HighFrom && FireAt >= 0.0)
	{
		const double Up = HighFrom + (HighTo - HighFrom) * Burns, Far = Stand.Length();
		Stand = FlatOf(Stand).Unit() * (Far * std::cos(Up)) + Vec(0.0, 0.0, Far * std::sin(Up));
	}
	const Vec EyeAt = At + Stand, Hers = ((Her ? Her->At - (bFell ? Vec() : GoesOf(*Her).Unit() * (Burns * FireBack * Her->Span)) : At) - EyeAt).Unit();
	if (Film.PastAt < 0.0 && (bFell || !Him || Him->bFalling || Him->Task != "attacking" || (Him->At - At).Dot(GoesOf(*Him) - Going) > 0.0 || Angle(Him->At - EyeAt, Hers) > 30.0 * Deg))
	{
		Film.PastAt = Air;
	}
	// What is looked at: she on one side and he on the other, also as he rolls away, until he is out of the picture with her in
	// it; and then she and those about her.
	Vec Look = Hers;
	if (Him)
	{
		const Vec To = (Him->At - EyeAt).Unit();
		const double Gone = Film.PastAt < 0.0 ? 0.0 : Air - Film.PastAt;
		Look = Hers + (To - Hers) * ((bFell ? 0.3 : 0.5) * (1.0 - Smooth((Angle(To, Hers) / Deg - 26.0) / 14.0)) * (1.0 - Smooth((Gone - 0.8) / 0.9)));
	}
	Vec Mean;
	int Count = 0;
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		if (Film.PastAt >= 0.0 && !bFell && IsBomber(P) && P.Key != Prey && (P.At - At).Length() < 700.0 && Angle(P.At - EyeAt, Hers) < 45.0 * Deg)
		{
			Mean += (P.At - EyeAt).Unit();
			++Count;
		}
	}
	if (Count > 0)
	{
		Look = Look + (Mean * (1.0 / Count)) * (0.4 * Smooth((Air - Film.PastAt - 0.6) / 1.0));
	}
	if (Out.bCut)
	{
		Way = Look.Unit(Hers);
	}
	else
	{
		Turn(Look.Unit(Way), Step);
	}
	Out.Eye = EyeAt;
	Out.Look = EyeAt + Way * 100.0;
	Out.Plane = Prey;
	Out.Lens = BesideLens;
	if (bFell)
	{
		return Air - FellAt < FellS + (Now.bNear ? LingerS : 0.0) && !CrewLeaves(Show, Prey);
	}
	// (another of the formation that drifts up to the eye once he is past ends it sooner)
	const bool bRoom = Film.PastAt < 0.0 || ClearOf(Show, Prey, EyeAt, Going, 0.25) >= 0.8;
	if (FireAt >= 0.0 && bRoom && Air - FireAt < FireStayS)
	{
		return Air - Since < FireMostS;
	}
	if (Film.PastAt < 0.0 || (bRoom && Air - Film.PastAt < PastS))
	{
		return Air - Since < CutS + 3.6;
	}
	if (GoNext(Show, Now, Air))
	{
		return true;
	}
	return bRoom && Air - Film.PastAt < PastS + WaitS && Air - Since < BesideMostS;
}

AirShow::Vec AirClashFilm::LookAlong(const AirShow::Show& Show, const Vec& EyeAt, const Vec& Hers) const
{
	// Between her and those about her beyond her, the near ones more; she never far from the middle.
	Vec Mean;
	double Sum = 0.0;
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		const Vec To = P.At - EyeAt;
		if (P.Key != Prey && IsBomber(P) && To.Length() < 900.0)
		{
			const double Much = (1.0 - Smooth((Angle(To, Hers) / Deg - 28.0) / 20.0)) / (60.0 + To.Length());
			Mean += To.Unit() * Much;
			Sum += Much;
		}
	}
	const Vec Look = Sum > 1e-9 ? (Hers * 0.4 + (Mean * (1.0 / Sum)) * 0.6).Unit(Hers) : Hers;
	const double Off = Angle(Look, Hers) / Deg;
	return Off > OffMiddle ? (Hers + (Look - Hers) * (OffMiddle / Off)).Unit(Hers) : Look;
}

bool AirClashFilm::GoAlong(const AirShow::Show& Show, const Told& Now, double Air)
{
	const AirShow::PlaneOut* Mark = Find(Show, Prey);
	if (!Mark)
	{
		return false;
	}
	std::vector<const AirShow::PlaneOut*> Them;
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		if (IsBomber(P) && (P.At - Mark->At).Length() < BoxM)
		{
			Them.push_back(&P);
		}
	}
	const Vec By = Mark->At;
	std::sort(Them.begin(), Them.end(), [&By](const AirShow::PlaneOut* A, const AirShow::PlaneOut* B)
	{
		const double Fa = (A->At - By).Length(), Fb = (B->At - By).Length();
		return Fa != Fb ? Fa < Fb : A->Key < B->Key;
	});
	Them.resize(std::min(Them.size(), static_cast<size_t>(AlongOf)));
	const int Was = Prey;
	double Best = -1e9;
	const AirShow::PlaneOut* Of = nullptr;
	Vec BestStand;
	for (const AirShow::PlaneOut* Her : Them)
	{
		const Vec Goes = GoesOf(*Her);
		Prey = Her->Key;
		for (const double Far : AlongOffs)
		{
			for (const double High : AlongHighs)
			{
				for (double Round = 0.0; Round < 359.9; Round += AlongStep)
				{
					const Vec Place = (HeadOf((Her->Heading + Round) * Deg) * std::cos(High * Deg) + Vec(0.0, 0.0, std::sin(High * Deg))) * (Far * Her->Span);
					const Vec EyeAt = Her->At + Place, Hers = (Place * -1.0).Unit();
					if (EyeAt.Z < GroundAt(Show, EyeAt) + LowM + 4.0 || !SameSky(Show, Now.Base, EyeAt, Her->At) || ClearOf(Show, Her->Key, EyeAt, Goes, AwayS) < 1.0 || Smoked(Show, EyeAt, Goes, AwayS))
					{
						continue;
					}
					// The most of the others in it, the nearer the better, none cut by its edge close by; the sun behind the eye;
					// and looked up at against the sky rather than down on against the country.
					const Vec Look = LookAlong(Show, EyeAt, Hers);
					double Many = 0.0, Cut = 0.0;
					int Others = 0;
					for (const AirShow::PlaneOut& Q : Show.Planes())
					{
						const Vec To = Q.At - EyeAt;
						const double Off = To.Length();
						if (Q.Key == Her->Key || !IsBomber(Q) || Off > 1200.0)
						{
							continue;
						}
						double X = 0.0, Y = 0.0;
						const double Wide = Q.Span / (2.0 * Off * std::tan(0.5 * AlongLens * Deg));
						const bool bIn = Framed(Look, AlongLens, To, X, Y);
						if (bIn && Wide > 0.02 && Angle(To, Hers) > std::atan(0.4 / Far))
						{
							Many += std::min(1.0, Wide / 0.09);
							++Others;
						}
						Cut += Wide > 0.2 && std::max(std::fabs(X), std::fabs(Y)) > 1.0 - 0.6 * Wide && std::max(std::fabs(X), std::fabs(Y)) < 1.0 + Wide ? 1.0 : 0.0;
					}
					if (Others < AlongLeast)
					{
						continue;
					}
					const double Worth = 0.45 * std::min(Many, 6.0) - 0.8 * Cut + 0.6 * Now.Sun.Dot(Place.Unit()) + 0.7 * std::clamp(Look.Z / 0.15, -1.0, 1.0);
					if (Worth > Best)
					{
						Best = Worth;
						Of = Her;
						BestStand = Place;
					}
				}
			}
		}
	}
	if (!Of)
	{
		Prey = Was;
		return false;
	}
	What = Take::Away;
	Prey = Of->Key;
	FellAt = -1.0;
	At = Of->At;
	Going = GoesOf(*Of);
	Stand = BestStand;
	Turning = Vec();
	Taken& Film = All.back();
	Since = Film.AwayAt = Air;
	Film.Last = Prey;
	Out.bCut = true;
	return Along(Show, Now, Air, 0.0);
}

bool AirClashFilm::Along(const AirShow::Show& Show, const Told& Now, double Air, double Step)
{
	const AirShow::PlaneOut* Her = Find(Show, Prey);
	const bool bFell = Her && Her->bFalling;
	FellAt = !bFell ? -1.0 : FellAt < 0.0 ? Air : FellAt;
	if (Her && !bFell)
	{
		Going += (GoesOf(*Her) - Going) * (1.0 - std::exp(-Step / 0.5));
		At = Her->At;
	}
	else
	{
		At += Going * Step;
	}
	const double S = RoundDeg * Deg * Step, C = std::cos(S), N = std::sin(S);
	Stand = Vec(Stand.X * C + Stand.Y * N, Stand.Y * C - Stand.X * N, Stand.Z) * (1.0 + DrawBack * Step);
	const Vec EyeAt = At + Stand, Look = LookAlong(Show, EyeAt, ((Her ? Her->At : At) - EyeAt).Unit());
	if (Out.bCut)
	{
		Way = Look;
	}
	else
	{
		Turn(Look, Step);
	}
	Out.Eye = EyeAt;
	Out.Look = EyeAt + Way * 100.0;
	Out.Plane = Prey;
	Out.Lens = AlongLens;
	return Air - Since < AwayS + (Now.bNear ? LingerS : 0.0) && !(bFell && CrewLeaves(Show, Prey)) && (Air - Since < 1.0 || ClearOf(Show, Prey, EyeAt, Going, 0.25) >= 0.8);
}

void AirClashFilm::Watch(const AirShow::Show& Show, const Told& Now)
{
	const double Air = Show.AirNow();
	const double Step = LastAir < 0.0 ? 0.0 : std::max(0.0, Air - LastAir);
	LastAir = Air;
	Out.bCut = false;
	if (bOver)
	{
		Out = AirDesk::BombEye::Shot();
		return;
	}
	if (!On())
	{
		if (!Now.bFree || Now.bSoon || Now.QuietFor < QuietS || static_cast<int>(All.size()) >= FilmsMost || !Follow(Show, Now, Air, Take::First, FirstLeastS, FirstMostS))
		{
			return;
		}
		Shown = 0.0;
		Taken New;
		New.From = Air;
		New.First = Lead;
		New.Bomber = Prey;
		All.push_back(New);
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
	Out.OverGround = LowM - 4.0;
	const bool bGoesOn = What == Take::Beside ? Beside(Show, Now, Air, Step) : What == Take::Away ? Along(Show, Now, Air, Step) : Behind(Show, Now, Air, Step);
	if (!bGoesOn)
	{
		End(Air);
	}
}
