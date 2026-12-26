#include "Battle/AirRoam.h"

#include "Battle/AirLee.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double Deg = 3.14159265358979323846 / 180.0;
	constexpr double LongAgo = -1e9;

	/** The way a compass bearing points (radians). */
	Vec HeadOf(double H)
	{
		return Vec(std::sin(H), std::cos(H), 0.0);
	}

	Vec WayOf(double H, double Up)
	{
		return HeadOf(H) * std::cos(Up) + Vec(0.0, 0.0, std::sin(Up));
	}

	/** Metres an air second: nose and path are one, as the show flies them. */
	Vec GoesOf(const AirShow::PlaneOut& P)
	{
		return WayOf(P.Heading * Deg, P.Pitch * Deg) * P.Speed;
	}

	double Angle(const Vec& A, const Vec& B)
	{
		return std::atan2(A.Cross(B).Length(), A.Dot(B));
	}

	/** A turned toward B by so much, never past it (radians). */
	Vec Toward(const Vec& A, const Vec& B, double By)
	{
		const double Whole = Angle(A, B);
		if (Whole < 1e-6 || By >= Whole)
		{
			return B;
		}
		return (A * std::sin(Whole - By) + B * std::sin(By)).Unit(A);
	}

	double SpanOf(const AirShow::PlaneOut& P)
	{
		return P.Span > 1.0 ? P.Span : 12.0;
	}

	bool Flies(const AirShow::PlaneOut& P)
	{
		return P.bShown && !P.bOnGround;
	}

	const AirShow::PlaneOut* FindIn(const AirShow::Show& Show, int Key)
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

	/** How near any aircraft but these two comes to an eye that goes from At at Goes in the next For air seconds, over what it
	 * is to be kept off: 1 or more is clear. Away: the way from that one to the eye, as it goes by. */
	double ClearOf(const std::vector<AirRoam::Flier>& Up, int Not, int Nor, const Vec& At, const Vec& Goes, double For, Vec* Away = nullptr)
	{
		double Least = 1e9;
		for (const AirRoam::Flier& P : Up)
		{
			const Vec Off = P.At - At;
			if (P.Key == Not || P.Key == Nor || Off.Dot(Off) > 9.0e6)
			{
				continue;
			}
			const Vec By = P.Goes - Goes;
			const double Fast = By.Dot(By);
			const double When = Fast > 1e-6 ? std::clamp(-Off.Dot(By) / Fast, 0.0, For) : 0.0;
			const Vec Past = Off + By * When;
			const double Is = Past.Length() / std::max(AirRoam::ClearM, AirRoam::ClearSpans * P.Span);
			if (Is < Least)
			{
				Least = Is;
				if (Away)
				{
					*Away = (-Past).Unit(Vec(0.0, 0.0, 1.0));
				}
			}
		}
		return Least;
	}

	/** Whether nobody but these two comes nearer to such an eye than she is to be kept off (ClearOf at 1 or more), at the first who
	 * does; and whether nobody's burning smoke blows over it (AirLee), hers it is with among them, unless it goes down with her. */
	bool IsClear(const std::vector<AirRoam::Flier>& Up, int Not, int Nor, const Vec& At, const Vec& Goes, double For)
	{
		for (const AirRoam::Flier& P : Up)
		{
			const Vec Off = P.At - At;
			if (P.bBurning && !(P.Key == Not && P.bFalling) && AirLee::Blown(P.At, P.Goes, At, Goes, For))
			{
				return false;
			}
			if (P.Key == Not || P.Key == Nor || Off.Dot(Off) > 9.0e6)
			{
				continue;
			}
			const Vec By = P.Goes - Goes;
			const double Fast = By.Dot(By), When = Fast > 1e-6 ? std::clamp(-Off.Dot(By) / Fast, 0.0, For) : 0.0, Keep = std::max(AirRoam::ClearM, AirRoam::ClearSpans * P.Span);
			const Vec Past = Off + By * When;
			if (Past.Dot(Past) < Keep * Keep)
			{
				return false;
			}
		}
		return true;
	}

	/** Whether a place is on the same side of the deck of cloud as another, and off it. */
	bool SameSky(const AirShow::Show& Show, double Base, const Vec& A, const Vec& B)
	{
		const double Top = Show.CloudTop;
		return Top <= 0.0 || (A.Z > Top + AirRoam::DeckM && B.Z > Top) || (A.Z < Base - AirRoam::DeckM && B.Z < Base);
	}

	/** Whether an eye may stand there for the ground. Asked last, of the few places that are better than the best so far: the ground's
	 * height is dearer to ask for than all else about a place. */
	bool OverLand(const AirShow::Show& Show, const Vec& Eye)
	{
		return Eye.Z > GroundAt(Show, Eye) + AirRoam::LowM;
	}
}

const char* AirRoam::Name(Take Of)
{
	switch (Of)
	{
	case Take::Beside: return "beside a formation";
	case Take::Past: return "a formation flies past";
	case Take::Wide: return "the whole fight";
	case Take::Chase: return "behind a fighter";
	case Take::Pair: return "two from the side";
	case Take::Down: return "one going down";
	default: return "none";
	}
}

double AirRoam::LongOf(Take Of)
{
	return Of == Take::Beside ? BesideS : Of == Take::Past ? PastS : Of == Take::Wide ? WideS : Of == Take::Chase ? ChaseS : Of == Take::Pair ? PairS : DownS;
}

double AirRoam::LensOf(Take Of)
{
	return Of == Take::Beside ? BesideLens : Of == Take::Past ? PastLens : Of == Take::Wide ? WideLens : Of == Take::Chase ? ChaseLens : Of == Take::Pair ? PairLens : DownLens;
}

void AirRoam::Fliers(const AirShow::Show& Show, std::vector<Flier>& Out)
{
	Out.clear();
	Out.reserve(Show.Planes().size());
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		if (Flies(P))
		{
			Out.push_back({ P.At, GoesOf(P), SpanOf(P), P.Key, P.Side, P.bFighter, P.bFalling, P.bFiring, P.bBurning });
		}
	}
}

double AirRoam::Worth(const std::vector<Flier>& Up, const Vec& Eye, const Vec& Goes, const Vec& Way, double Lens, double After, int* Many, double* Largest)
{
	const double Half = std::tan(0.5 * Lens * Deg);
	const Vec F = Way.Unit(), R = F.Cross(Vec(0.0, 0.0, 1.0)).Unit(Vec(1.0, 0.0, 0.0)), U = R.Cross(F), From = Eye + Goes * After;
	double Sum = 0.0, Large = 0.0;
	int Seen = 0;
	for (const Flier& P : Up)
	{
		const Vec D = (After > 0.0 ? P.At + P.Goes * After : P.At) - From;
		const double Z = D.Dot(F);
		if (Z < 15.0)
		{
			continue;
		}
		// (most of them are out of the picture, and most of those to one side)
		const double Wide = Z * Half, Across = std::fabs(D.Dot(R));
		if (Across >= Wide)
		{
			continue;
		}
		const double Edge = std::max(Across / Wide, std::fabs(D.Dot(U)) / (Z * Half * 9.0 / 16.0));
		const double Pixels = P.Span * 1920.0 / (2.0 * Half * Z);
		if (Edge >= 1.0 || Pixels <= 6.0)
		{
			continue;
		}
		Seen += Pixels >= 12.0 ? 1 : 0;
		Large = std::max(Large, Pixels);
		Sum += std::sqrt(std::min(1.0, (Pixels - 6.0) / 74.0)) * std::min(1.0, (1.0 - Edge) / 0.2) * (P.bFalling ? 1.8 : P.bFiring ? 1.5 : 1.0) * (P.bFighter ? FighterCounts : 1.0);
	}
	if (Many)
	{
		*Many = Seen;
	}
	if (Largest)
	{
		*Largest = Large;
	}
	return Sum;
}

double AirRoam::Changes(Take Of, int Far, int High) const
{
	// (kept one up: 0 is none yet)
	const int K = static_cast<int>(Of);
	return (LastFar[K] == Far + 1 ? SameFar : 1.0) * (LastHigh[K] == High + 1 ? SameHigh : 1.0);
}

void AirRoam::Turn(const Vec& To, double Step, double Stiff)
{
	// (a spring on the way the eye looks, with a most to how fast it turns: AirClashFilm's)
	const int Steps = std::clamp(static_cast<int>(std::ceil(Step / 0.02)), 1, 400);
	const double H = Step / Steps, Most = TurnMost * Deg;
	for (int K = 0; K < Steps; ++K)
	{
		Turning += ((To - Way) * (Stiff * Stiff) - Turning * (2.0 * Stiff)) * H;
		const double Fast = Turning.Length();
		if (Fast > Most)
		{
			Turning = Turning * (Most / Fast);
		}
		Way = (Way + Turning * H).Unit(Way);
	}
}

void AirRoam::End(double Air)
{
	if (On() && !All.empty() && All.back().Till < 0.0)
	{
		All.back().Till = Air;
		All.back().Real = Shown;
	}
	What = Take::None;
	Out = AirDesk::BombEye::Shot();
}

void AirRoam::GiveUp()
{
	if (On())
	{
		++Took;
	}
	End(LastAir);
	Shots = 0;
	HomeFor = 0.0;
}

namespace
{
	/** The formations' own: the bombers up and flying level, each with how many others are about her; most about her first. */
	struct InBox
	{
		const AirShow::PlaneOut* P = nullptr;
		int About = 0;
		Vec Middle; // of those about her
	};

	std::vector<InBox> Boxes(const AirShow::Show& Show, const std::vector<AirRoam::Flier>& Up, int Least = AirRoam::BoxLeast)
	{
		std::vector<InBox> Out;
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (!Flies(P) || P.bFighter || P.bFalling || P.Speed < 30.0)
			{
				continue;
			}
			InBox One;
			One.P = &P;
			for (const AirRoam::Flier& Q : Up)
			{
				if (Q.Key == P.Key || Q.bFighter || Q.bFalling || Q.Side != P.Side || (Q.At - P.At).Length() > AirRoam::BoxM)
				{
					continue;
				}
				++One.About;
				One.Middle += Q.At;
			}
			if (One.About + 1 >= Least)
			{
				One.Middle = One.About > 0 ? One.Middle * (1.0 / One.About) : P.At;
				Out.push_back(One);
			}
		}
		return Out;
	}

	/** Whether the engine she burns at is seen from an eye so far from her: not where it is on the wing beyond her body, and the
	 * eye on a level with her. */
	bool FireSeen(const AirShow::PlaneOut& P, const Vec& Off)
	{
		const double Up = P.Pitch * Deg, Along = P.Heading * Deg, Lean = P.Bank * Deg;
		const Vec Ahead(std::sin(Along) * std::cos(Up), std::cos(Along) * std::cos(Up), std::sin(Up)), Flat(std::cos(Along), -std::sin(Along), 0.0), Over = Flat.Cross(Ahead);
		const double Across = Off.Dot(Flat * std::cos(Lean) - Over * std::sin(Lean)), High = Off.Dot(Over * std::cos(Lean) + Flat * std::sin(Lean));
		if (P.Burns.Y * Across >= 0.0)
		{
			return true;
		}
		const double Part = P.Burns.Y / (P.Burns.Y - Across);
		return std::fabs(P.Burns.Z + (High - P.Burns.Z) * Part) > AirRoam::FireBody * P.Span;
	}

	/** So many times more a picture is worth of one who burns, where the fire is seen. */
	double FireOf(const AirShow::PlaneOut& P, const Vec& Off)
	{
		return P.bBurning && FireSeen(P, Off) ? 1.0 + AirRoam::FireWorth : 1.0;
	}

	/** So many of them: those who burn and those under attack, the hardest pressed first, and the rest evenly out of the whole, so
	 * that every formation has its turn and the work stays small. */
	std::vector<InBox> Some(const std::vector<InBox>& All, size_t Most, int Turn, const std::map<int, double>& Pressed)
	{
		if (All.size() <= Most)
		{
			return All;
		}
		std::vector<std::pair<double, size_t>> Hard;
		for (size_t K = 0; K < All.size(); ++K)
		{
			const auto Is = Pressed.find(All[K].P->Key);
			if (Is != Pressed.end() || All[K].P->bBurning)
			{
				Hard.push_back({ (All[K].P->bBurning ? -1.0 : 0.0) - (Is != Pressed.end() ? Is->second : 0.0), K });
			}
		}
		std::sort(Hard.begin(), Hard.end());
		std::vector<InBox> Out;
		for (size_t K = 0; K < std::min({ Hard.size(), AirRoam::PressMost, Most }); ++K)
		{
			Out.push_back(All[Hard[K].second]);
		}
		for (size_t K = Out.size(); K < Most; ++K)
		{
			Out.push_back(All[(K * All.size() / Most + static_cast<size_t>(Turn) * 7) % All.size()]);
		}
		return Out;
	}

	/** How much a picture that looks the way his own camera does is worth of itself. */
	double Fresh(const Vec& Way, const AirRoam::Told& Now)
	{
		return AirRoam::SameWay + (1.0 - AirRoam::SameWay) * std::clamp((Angle(Way, WayOf(Now.Heading * Deg, Now.Pitch * Deg)) / Deg - 25.0) / 45.0, 0.0, 1.0);
	}
}

void AirRoam::Press(const AirShow::Show& Show)
{
	Pressed.clear();
	std::map<int, const Flier*> Bombers;
	for (const Flier& P : Lot)
	{
		if (!P.bFighter && !P.bFalling)
		{
			Bombers[P.Key] = &P;
		}
	}
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		if (!P.bFighter || P.Target < 0 || !Flies(P) || P.bFalling || (P.Task != "attacking" && P.Task != "closing"))
		{
			continue;
		}
		const auto Her = Bombers.find(P.Target);
		if (Her == Bombers.end() || Her->second->Side == P.Side)
		{
			continue;
		}
		const Vec To = Her->second->At - P.At;
		const double Far = To.Length(), Closes = (GoesOf(P) - Her->second->Goes).Dot(To.Unit());
		if (Far > PressM && (Closes < 20.0 || (Far - PressM) / Closes > PressS))
		{
			continue;
		}
		for (const auto& [Key, Q] : Bombers)
		{
			const double By = Q == Her->second ? 0.0 : (Q->At - Her->second->At).Length();
			if (Q->Side == Her->second->Side && By < PressBy)
			{
				double& Is = Pressed[Key];
				Is = std::min(1.0, Is + (Q == Her->second ? 0.7 : 0.35));
			}
		}
	}
}

bool AirRoam::Calls(const AirShow::Show& Show, const Told& Now)
{
	PressLook -= std::max(0.0, Now.Real);
	if (HomeFor < PressHomeS || Wait > 0.0 || PressLook > 0.0)
	{
		return false;
	}
	PressLook = PressLookS;
	Fliers(Show, Lot);
	Press(Show);
	return std::any_of(Pressed.begin(), Pressed.end(), [](const std::pair<const int, double>& One) { return One.second >= PressHard; });
}

double AirRoam::PressOf(int Key) const
{
	const auto Is = Pressed.find(Key);
	return Is != Pressed.end() ? Is->second : 0.0;
}

AirRoam::Find AirRoam::Besides(const AirShow::Show& Show, const Told& Now, bool bAny) const
{
	Find Top;
	const double For = BesideS * Now.Pace;
	for (const InBox& It : Some(Boxes(Show, Lot, bAny ? 1 : BoxLeast), 7, Turns, Pressed))
	{
		const Vec Goes = GoesOf(*It.P);
		const double Hot = 1.0 + PressWorth * PressOf(It.P->Key);
		int FarNo = -1;
		for (const double Far : { 2.4, 3.6, 5.0 })
		{
			++FarNo;
			int HighNo = -1;
			for (const double High : { -11.0, -3.0, 8.0, 19.0 })
			{
				++HighNo;
				for (double Round = 0.0; Round < 359.0; Round += 24.0)
				{
					const Vec Side = WayOf((It.P->Heading + Round) * Deg, High * Deg), Place = Side * (Far * SpanOf(*It.P)), Eye = It.P->At + Place;
					// (she a third off the middle, the others filling the rest)
					const Vec ToHer = -Side, ToThem = (It.Middle - Eye).Unit(ToHer);
					const double Apart = Angle(ToHer, ToThem), Off = std::min(Apart, 0.21 * BesideLens * Deg);
					const Vec Look = Toward(ToHer, ToThem, Off);
					if (Apart > 75.0 * Deg || !SameSky(Show, Now.Base, Eye, It.P->At) || !IsClear(Lot, It.P->Key, -1, Eye, Goes, For + 0.6))
					{
						continue;
					}
					double Got = Worth(Lot, Eye, Goes, Look, BesideLens, 0.0) + Worth(Lot, Eye, Goes, Look, BesideLens, 0.6 * For);
					Got = 0.5 * Got * (1.0 + 0.3 * Now.Sun.Dot(Side)) * Fresh(Look, Now) * Changes(Take::Beside, FarNo, HighNo) * (1.0 - 0.004 * std::fabs(High - 3.0)) * Hot * FireOf(*It.P, Place);
					if (Got > Top.Worth && OverLand(Show, Eye))
					{
						Top.Of = Take::Beside;
						Top.Worth = Got;
						Top.Plane = It.P->Key;
						Top.Place = Place;
						Top.Look = Look;
						Top.Far = FarNo;
						Top.High = HighNo;
						Top.Shift = Off;
						Top.Hand = ToHer.Cross(ToThem).Z >= 0.0 ? 1.0 : -1.0;
					}
				}
			}
		}
	}
	return Top;
}

AirRoam::Find AirRoam::Passes(const AirShow::Show& Show, const Told& Now) const
{
	Find Top;
	const double For = PastS * Now.Pace, When = 0.45 * For;
	for (const InBox& It : Some(Boxes(Show, Lot), 8, Turns, Pressed))
	{
		const Vec Goes = GoesOf(*It.P), Flat = Vec(Goes.X, Goes.Y, 0.0).Unit(Vec(0.0, 1.0, 0.0)), Right(Flat.Y, -Flat.X, 0.0);
		int OffNo = -1;
		for (const double Off : { -100.0, -58.0, 58.0, 100.0 })
		{
			++OffNo;
			int UpNo = -1;
			for (const double Up : { -48.0, -24.0, 22.0 })
			{
				++UpNo;
				const Vec Eye = It.P->At + Goes * When + Right * Off + Vec(0.0, 0.0, Up);
				if (!SameSky(Show, Now.Base, Eye, It.P->At) || !IsClear(Lot, -1, -1, Eye, Vec(), For + 0.4))
				{
					continue;
				}
				double Got = 0.0;
				for (const double T : { 0.0, 0.3, 0.6, 0.9 })
				{
					const Vec To = (It.P->At + Goes * (For * T) - Eye).Unit();
					Got += 0.25 * Worth(Lot, Eye, Vec(), To, PastLens, For * T) * (1.0 - 0.45 * Now.Sun.Dot(To));
				}
				Got *= (Up < 0.0 ? 1.1 : 1.0) * Changes(Take::Past, OffNo, UpNo) * (1.0 + PressWorth * PressOf(It.P->Key)) * FireOf(*It.P, Eye - It.P->At - Goes * When);
				if (Got > Top.Worth && OverLand(Show, Eye))
				{
					Top.Of = Take::Past;
					Top.Worth = Got;
					Top.Plane = It.P->Key;
					Top.Place = Eye;
					Top.Look = (It.P->At - Eye).Unit();
					Top.Far = OffNo;
					Top.High = UpNo;
				}
			}
		}
	}
	return Top;
}

AirRoam::Find AirRoam::Wides(const AirShow::Show& Show, const Told& Now) const
{
	// (about the aircraft with the most others about it: bombers, a fight between fighters, or both)
	Find Top;
	const std::vector<AirShow::PlaneOut>& Planes = Show.Planes();
	const size_t Step = std::max<size_t>(1, Planes.size() / 24);
	const AirShow::PlaneOut* Mid = nullptr;
	int Most = 0;
	std::vector<size_t> Tries;
	for (size_t K = static_cast<size_t>(Turns) % Step; K < Planes.size(); K += Step)
	{
		Tries.push_back(K);
	}
	// (and the bombers under attack: where the guns are firing)
	size_t Hard = 0;
	for (size_t K = 0; K < Planes.size() && Hard < PressMost; ++K)
	{
		if (PressOf(Planes[K].Key) > 0.6)
		{
			Tries.push_back(K);
			++Hard;
		}
	}
	for (const size_t K : Tries)
	{
		if (!Flies(Planes[K]) || Planes[K].bFalling)
		{
			continue;
		}
		int About = 0;
		for (const Flier& Q : Lot)
		{
			About += (Q.At - Planes[K].At).Length() < 1100.0 ? 1 : 0;
		}
		// (a box of bombers before as many fighters: it is larger, and the fight comes to it)
		About = Planes[K].bFighter ? About / 2 + 1 : static_cast<int>(About * (1.0 + PressWorth * PressOf(Planes[K].Key)));
		if (About > Most)
		{
			Most = About;
			Mid = &Planes[K];
		}
	}
	if (!Mid || Most < 4)
	{
		return Top;
	}
	if (Mid->bFighter)
	{
		return Knots(Show, Now);
	}
	// (the middle of the bombers nearest about it, not itself, is what it looks at: so the picture is full on both sides. Of those at its
	// own height alone: a formation can fly in two parts, one far over the other, and the middle of both is empty sky)
	Vec Middle;
	int Near = 0;
	for (const AirShow::PlaneOut& Q : Planes)
	{
		if (Flies(Q) && !Q.bFalling && !Q.bFighter && (Q.At - Mid->At).Length() < FightM && std::fabs(Q.At.Z - Mid->At.Z) < LevelM)
		{
			Middle += Q.At - Mid->At;
			++Near;
		}
	}
	Middle = Middle * (1.0 / std::max(1, Near));
	const double For = WideS * Now.Pace;
	const Vec Goes = GoesOf(*Mid);
	int FarNo = -1;
	for (const double Far : { 230.0, 360.0, 540.0 })
	{
		++FarNo;
		int HighNo = -1;
		for (const double High : { -7.0, 4.0, 14.0, 26.0 })
		{
			++HighNo;
			for (double Round = 0.0; Round < 359.0; Round += 20.0)
			{
				const Vec Side = WayOf(Round * Deg, High * Deg), Eye = Mid->At + Middle + Side * Far, Look = -Side;
				if (!SameSky(Show, Now.Base, Eye, Mid->At) || !IsClear(Lot, -1, -1, Eye, Goes, For + 0.4))
				{
					continue;
				}
				double First = 0.0, Later = 0.0;
				double Got = 0.5 * (Worth(Lot, Eye, Goes, Look, WideLens, 0.0, nullptr, &First) + Worth(Lot, Eye, Goes, Look, WideLens, 0.5 * For, nullptr, &Later));
				if (std::min(First, Later) < SpeckPx)
				{
					continue;
				}
				Got *= (1.0 + 0.3 * Now.Sun.Dot(Side)) * Fresh(Look, Now) * Changes(Take::Wide, FarNo, HighNo);
				if (Got > Top.Worth && OverLand(Show, Eye))
				{
					Top.Of = Take::Wide;
					Top.Worth = Got;
					Top.Plane = Mid->Key;
					Top.Middle = Middle;
					Top.Far = FarNo;
					Top.High = HighNo;
					Top.Place = Side * Far;
					Top.Look = Look;
				}
			}
		}
	}
	return Top;
}

AirRoam::Find AirRoam::Knots(const AirShow::Show& Show, const Told& Now) const
{
	// (those in the thick of it: the fighters with the most others about them, a few of them, one squadron's not all)
	Find Top;
	struct Thick
	{
		const AirShow::PlaneOut* P = nullptr;
		double About = 0.0;
		Vec Middle;
	};
	std::vector<Thick> In;
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		if (!Flies(P) || !P.bFighter || P.bFalling || P.Speed < 50.0)
		{
			continue;
		}
		Thick One;
		One.P = &P;
		for (const Flier& Q : Lot)
		{
			const double Far = (Q.At - P.At).Length();
			if (Q.Key == P.Key || Far > KnotM)
			{
				continue;
			}
			// (the nearer the larger behind him; one of the other side is what the fight is about)
			const double Is = (1.0 - 0.7 * Far / KnotM) * (Q.Side != P.Side ? 1.6 : 1.0) * (Q.bFiring ? 1.5 : 1.0);
			One.About += Is;
			One.Middle += Q.At * Is;
		}
		if (One.About > 1.0)
		{
			One.Middle = One.Middle * (1.0 / One.About);
			One.About *= P.bFiring ? 1.3 : 1.0;
			In.push_back(One);
		}
	}
	std::stable_sort(In.begin(), In.end(), [](const Thick& A, const Thick& B) { return A.About > B.About; });
	const double For = KnotS * Now.Pace;
	for (size_t K = 0; K < std::min<size_t>(6, In.size()); ++K)
	{
		const AirShow::PlaneOut& P = *In[K].P;
		const Vec Goes = GoesOf(P);
		int FarNo = -1;
		for (const double Far : { 4.6, 6.4, 8.8 })
		{
			++FarNo;
			int HighNo = -1;
			for (const double High : { -12.0, 0.0, 12.0, 24.0 })
			{
				++HighNo;
				for (double Round = 0.0; Round < 359.0; Round += 24.0)
				{
					const Vec Side = WayOf((P.Heading + Round) * Deg, High * Deg), Place = Side * (Far * SpanOf(P)), Eye = P.At + Place;
					const Vec ToHim = -Side, ToThem = (In[K].Middle - Eye).Unit(ToHim);
					const double Apart = Angle(ToHim, ToThem), Off = std::min(Apart, 0.2 * KnotLens * Deg);
					if (Apart > 75.0 * Deg || !SameSky(Show, Now.Base, Eye, P.At) || !IsClear(Lot, P.Key, -1, Eye, Goes, 0.6 * For))
					{
						continue;
					}
					const Vec Look = Toward(ToHim, ToThem, Off);
					double Got = 0.5 * (Worth(Lot, Eye, Goes, Look, KnotLens, 0.0) + Worth(Lot, Eye, Goes, Look, KnotLens, 0.5 * For));
					Got *= (1.0 + 0.3 * Now.Sun.Dot(Side)) * Fresh(Look, Now) * Changes(Take::Wide, FarNo, HighNo);
					if (Got > Top.Worth && OverLand(Show, Eye))
					{
						Top.Of = Take::Wide;
						Top.Worth = Got;
						Top.Plane = P.Key;
						Top.Place = Place;
						Top.Look = Look;
						Top.Far = FarNo;
						Top.High = HighNo;
						Top.Shift = Off;
						Top.Hand = ToHim.Cross(ToThem).Z >= 0.0 ? 1.0 : -1.0;
					}
				}
			}
		}
	}
	return Top;
}

AirRoam::Find AirRoam::Chases(const AirShow::Show& Show, const Told& Now) const
{
	Find Top;
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		if (!Flies(P) || !P.bFighter || P.bFalling || P.Target < 0 || P.Speed < 50.0 || !(P.Task == "attacking" || P.Task == "covering"))
		{
			continue;
		}
		const AirShow::PlaneOut* T = FindIn(Show, P.Target);
		if (!T || T->bFalling)
		{
			continue;
		}
		const Vec Off = T->At - P.At, Goes = GoesOf(P), Ahead = Goes.Unit();
		const double Far = Off.Length();
		if (Far < (T->bFighter ? ChaseNearM : 260.0) || Far > (T->bFighter ? ChaseFarM : 900.0) || Angle(Off, Ahead) > ChaseOff * Deg)
		{
			continue;
		}
		// (one who will be past the other in a moment has not much of a chase left)
		const double Closes = (Goes - GoesOf(*T)).Dot(Off.Unit()), Lasts = Closes > 5.0 ? 0.4 + 0.6 * std::clamp((Far - ByM) / Closes / (0.5 * ChaseS), 0.0, 1.0) : 1.0;
		const Vec Right = Ahead.Cross(Vec(0.0, 0.0, 1.0)).Unit(Vec(1.0, 0.0, 0.0));
		for (const double Side : { -1.0, 1.0 })
		{
			const Vec Eye = P.At - Ahead * BackM + Vec(0.0, 0.0, UpM) + Right * (Side * SideM);
			if (!SameSky(Show, Now.Base, Eye, P.At) || !IsClear(Lot, P.Key, -1, Eye, Goes, 2.0))
			{
				continue;
			}
			const Vec Look = Toward((P.At - Eye).Unit(Ahead), (T->At - Eye).Unit(Ahead), 16.0 * Deg);
			// (nearer is better, and he firing; what else is in the picture behind them)
			const double Got = Lasts * (3.0 + 2.0 * (1.0 - Far / 900.0) + (P.bFiring ? 1.0 : 0.0) + 0.5 * std::min(6.0, Worth(Lot, Eye, Goes, Look, ChaseLens, 0.0))) * (1.0 + 0.15 * Now.Sun.Dot(-Ahead));
			if (Got > Top.Worth && OverLand(Show, Eye))
			{
				Top.Of = Take::Chase;
				Top.Worth = Got;
				Top.Plane = P.Key;
				Top.Other = T->Key;
				Top.Look = Look;
				Top.Hand = Side;
			}
		}
	}
	return Top;
}

double AirRoam::PairAt(const Vec& Half, const Vec& Side)
{
	const double Along = std::fabs(Half.Dot(Side)), Across = (Half - Side * Half.Dot(Side)).Length();
	return Across / std::tan(PairAcross * Deg) + Along + PairM;
}

AirRoam::Find AirRoam::Pairs(const AirShow::Show& Show, const Told& Now) const
{
	Find Top;
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		if (!Flies(P) || !P.bFighter || P.bFalling || P.Target < 0 || P.Speed < 50.0 || !(P.Task == "attacking" || P.Task == "covering"))
		{
			continue;
		}
		const AirShow::PlaneOut* T = FindIn(Show, P.Target);
		if (!T || T->bFalling)
		{
			continue;
		}
		const Vec Off = T->At - P.At, Goes = (GoesOf(P) + GoesOf(*T)) * 0.5, Mid = P.At + Off * 0.5;
		const double Apart = Off.Length();
		if (Apart < 45.0 || Apart > PairFarM || Angle(Off, GoesOf(P)) > ChaseOff * Deg)
		{
			continue;
		}
		const double Along = std::atan2(Off.X, Off.Y) / Deg;
		int HighNo = -1;
		for (const double High : { -14.0, -3.0, 9.0, 22.0 })
		{
			++HighNo;
			for (const double Round : { -150.0, -120.0, -90.0, -60.0, -30.0, 30.0, 60.0, 90.0, 120.0, 150.0 })
			{
				const Vec Side = WayOf((Along + Round) * Deg, High * Deg);
				const double Far = PairAt(Off * 0.5, Side);
				const Vec Eye = Mid + Side * Far, Look = -Side;
				const double Pixels = SpanOf(P) * 1920.0 / (2.0 * std::tan(0.5 * PairLens * Deg) * Far);
				if (Pixels < PairPx || !SameSky(Show, Now.Base, Eye, Mid) || !IsClear(Lot, -1, -1, Eye, Goes, 1.5))
				{
					continue;
				}
				const double Got = (2.6 + 2.0 * std::min(1.0, Pixels / 180.0) + (P.bFiring ? 1.2 : 0.0) + 0.5 * std::min(6.0, Worth(Lot, Eye, Goes, Look, PairLens, 0.0))) * (1.0 + 0.3 * Now.Sun.Dot(Side)) * Changes(Take::Pair, -1, HighNo);
				if (Got > Top.Worth && OverLand(Show, Eye))
				{
					Top.Of = Take::Pair;
					Top.Worth = Got;
					Top.Plane = P.Key;
					Top.Other = T->Key;
					Top.Middle = Off * 0.5;
					Top.Place = Side * Far;
					Top.Look = Look;
					Top.High = HighNo;
				}
			}
		}
	}
	return Top;
}

AirRoam::Find AirRoam::Falls(const AirShow::Show& Show, const Told& Now, double Air) const
{
	Find Top;
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		const auto Since = Fell.find(P.Key);
		if (Seen.count(P.Key) || !Flies(P) || !P.bFalling || Since == Fell.end() || Air - Since->second > FreshS || P.At.Z < GroundAt(Show, P.At) + 700.0)
		{
			continue;
		}
		if (Show.CloudTop > 0.0 && P.At.Z > Now.Base - 200.0 && P.At.Z < Show.CloudTop + 350.0)
		{
			continue; // (into the clouds before he has seen her fall)
		}
		const Vec Goes = GoesOf(P);
		const double For = 2.0;
		for (const double Far : { P.bFighter ? 38.0 : 2.6 * SpanOf(P), P.bFighter ? 60.0 : 3.8 * SpanOf(P) })
		{
			for (const double High : { -4.0, 9.0, 24.0 })
			{
				for (double Round = 0.0; Round < 359.0; Round += 24.0)
				{
					const Vec Side = WayOf((P.Heading + Round) * Deg, High * Deg), Eye = P.At + Side * Far, Look = -Side;
					if (!SameSky(Show, Now.Base, Eye, P.At) || !IsClear(Lot, P.Key, -1, Eye, Goes * 0.7, For))
					{
						continue;
					}
					// (off her side rather than ahead of or behind her, the light on it, the others behind her)
					const double Astern = std::fabs(std::cos(Round * Deg));
					const double Got = ((P.bFighter ? 3.5 : 6.0) + 0.3 * std::min(10.0, Worth(Lot, Eye, Goes, Look, DownLens, 0.5))) * (1.0 + 0.3 * Now.Sun.Dot(Side)) * (1.0 - 0.35 * Astern * Astern);
					if (Got > Top.Worth && OverLand(Show, Eye))
					{
						Top.Of = Take::Down;
						Top.Worth = Got;
						Top.Plane = P.Key;
						Top.Place = Side * Far;
						Top.Look = Look;
					}
				}
			}
		}
	}
	return Top;
}

AirRoam::Find AirRoam::Best(const AirShow::Show& Show, const Told& Now, double Air, Take Of, bool bAny) const
{
	return Of == Take::Beside ? Besides(Show, Now, bAny) : Of == Take::Past ? Passes(Show, Now) : Of == Take::Wide ? Wides(Show, Now) : Of == Take::Chase ? Chases(Show, Now) : Of == Take::Pair ? Pairs(Show, Now) : Falls(Show, Now, Air);
}

bool AirRoam::Begin(const AirShow::Show& Show, const Told& Now, double Air, bool bFallOnly)
{
	std::vector<Take> Order;
	Press(Show);
	if (bFallOnly)
	{
		Order = { Take::Down };
	}
	else
	{
		// (a new fall first; else those longest not seen, and never the last again)
		Order = { Take::Beside, Take::Chase, Take::Past, Take::Pair, Take::Wide };
		std::stable_sort(Order.begin(), Order.end(), [this](Take A, Take B) { return Used[static_cast<int>(A)] < Used[static_cast<int>(B)]; });
		// (nobody is at the bombers, nor about to be: with a fighter who is after another before with them, where not a gun would fire)
		if (std::none_of(Pressed.begin(), Pressed.end(), [](const std::pair<const int, double>& One) { return One.second >= PressSome; }))
		{
			std::stable_partition(Order.begin(), Order.end(), [](Take Of) { return Of == Take::Chase || Of == Take::Pair; });
		}
		Order.insert(Order.begin(), Take::Down);
	}
	const Take Last = All.empty() ? Take::None : All.back().Of;
	// (his own picture has stood twice as long as it should: the kind it was last will do, and one bomber by herself)
	const bool bAny = !bFallOnly && Shots == 0 && HomeFor > (bFighters ? SpecksAnyS : 2.0 * HomeS);
	if (bAny)
	{
		Order.push_back(Last == Take::None || Last == Take::Down ? Take::Beside : Last);
	}
	size_t Of1 = 0;
	for (const Take Of : Order)
	{
		const bool bAgain = bAny && ++Of1 == Order.size();
		if (Of == Last && Of != Take::Down && !bAgain)
		{
			continue;
		}
		const Find It = Best(Show, Now, Air, Of, bAny);
		const AirShow::PlaneOut* P = It.Plane >= 0 ? FindIn(Show, It.Plane) : nullptr;
		if (!P || It.Worth < (bAny ? AnyWorth : WorthLeast))
		{
			continue;
		}
		What = Of;
		Plane = It.Plane;
		Other = It.Other;
		Shift = It.Shift;
		Hand = It.Hand;
		At = P->At + It.Middle;
		const AirShow::PlaneOut* T = FindIn(Show, It.Other);
		Going = Of == Take::Pair && T ? (GoesOf(*P) + GoesOf(*T)) * 0.5 : GoesOf(*P);
		Stand = It.Place;
		bKnot = Of == Take::Wide && P->bFighter;
		Nose = GoesOf(*P).Unit(Vec(0.0, 1.0, 0.0));
		Way = It.Look;
		Turning = Vec();
		EndsAt = -1.0;
		bStruck = false;
		Shown = DullFor = SpeckFor = 0.0;
		Used[static_cast<int>(Of)] = ++Turns;
		LastFar[static_cast<int>(Of)] = It.Far + 1;
		LastHigh[static_cast<int>(Of)] = It.High + 1;
		Out.bCut = true;
		if (Of == Take::Down)
		{
			Seen.insert(Plane);
		}
		Taken New;
		New.Of = Of;
		New.From = Air;
		New.Plane = Plane;
		New.Other = Other;
		All.push_back(New);
		return true;
	}
	return false;
}

bool AirRoam::Film(const AirShow::Show& Show, const Told& Now, double Air, double Step)
{
	const AirShow::PlaneOut* P = FindIn(Show, Plane);
	const bool bFirst = Out.bCut;
	Vec Look = Way;
	int With = Plane;
	double Ahead = 0.35; // (air seconds: nobody is to come near the eye within so long)
	switch (bKnot ? Take::Beside : What)
	{
	case Take::Beside:
	{
		// (with her, and where she goes down on with the others as she flew)
		if (P && !P->bFalling)
		{
			Going += (GoesOf(*P) - Going) * (1.0 - std::exp(-Step / 0.5));
			At = P->At;
		}
		else
		{
			At += Going * Step;
			bStruck = true;
			EndsAt = EndsAt < 0.0 ? Air + StruckS : EndsAt;
		}
		const double S = RoundDeg * Deg * Step * Hand, C = std::cos(S), N = std::sin(S);
		Stand = Vec(Stand.X * C + Stand.Y * N, Stand.Y * C - Stand.X * N, Stand.Z);
		EyeAt = At + Stand;
		// (she a third off the middle toward one side, as it began: turned level from the way to her)
		const Vec ToHer = -Stand.Unit(), Flat = Vec(ToHer.X, ToHer.Y, 0.0).Unit(ToHer);
		const double Head = std::atan2(Flat.X, Flat.Y) - Hand * Shift;
		Look = WayOf(Head, std::asin(std::clamp(ToHer.Z, -1.0, 1.0)) * 0.7);
		break;
	}
	case Take::Past:
	{
		At = P ? P->At : At + Going * Step;
		EyeAt = Stand;
		With = -1;
		Look = (At + Going * PastLeadS - EyeAt).Unit(Way);
		break;
	}
	case Take::Wide:
	{
		// (it goes with the middle of the bombers about it, whoever flies through them: they stay where they were in the picture)
		Vec Middle, Goes;
		int Many = 0;
		for (const AirShow::PlaneOut& Q : Show.Planes())
		{
			if (Flies(Q) && !Q.bFalling && !Q.bFighter && (Q.At - At).Length() < 1.3 * FightM && std::fabs(Q.At.Z - At.Z) < 1.3 * LevelM)
			{
				Middle += Q.At - At;
				Goes += GoesOf(Q);
				++Many;
			}
		}
		if (Many > 0)
		{
			const Vec Want = Goes * (1.0 / Many) + Middle * (1.0 / Many / 3.0);
			Going += (Want - Going) * (1.0 - std::exp(-Step / 1.2));
		}
		At += Going * Step;
		const double S = WideRoundDeg * Deg * Step, C = std::cos(S), N = std::sin(S);
		Stand = Vec(Stand.X * C + Stand.Y * N, Stand.Y * C - Stand.X * N, Stand.Z);
		EyeAt = At + Stand;
		With = -1;
		Look = -Stand.Unit();
		break;
	}
	case Take::Chase:
	{
		if (!P)
		{
			return false;
		}
		if (P->bFalling && !bStruck)
		{
			// (he himself is hit: after him a moment longer, and the next is his fall)
			bStruck = true;
			EndsAt = Air + StruckS;
		}
		const AirShow::PlaneOut* T = FindIn(Show, Other);
		const Vec Goes = GoesOf(*P).Unit(Nose);
		Nose = bFirst ? Goes : (Nose + (Goes - Nose) * (1.0 - std::exp(-Step / 0.4))).Unit(Goes);
		const Vec Right = Nose.Cross(Vec(0.0, 0.0, 1.0)).Unit(Vec(1.0, 0.0, 0.0));
		At = P->At;
		EyeAt = At - Nose * BackM + Vec(0.0, 0.0, UpM) + Right * (Hand * SideM);
		// (the other in the middle, but he never out of the picture for it)
		const Vec ToHim = (At - EyeAt).Unit(Nose), Beyond = ((T ? T->At : At + Nose * 60.0) - EyeAt).Unit(Nose);
		const double Head = std::atan2(ToHim.X, ToHim.Y), Up = std::asin(std::clamp(ToHim.Z, -1.0, 1.0));
		const double Round = std::remainder(std::atan2(Beyond.X, Beyond.Y) - Head, 360.0 * Deg), Rises = std::asin(std::clamp(Beyond.Z, -1.0, 1.0)) - Up;
		Look = WayOf(Head + std::clamp(Round, -ChaseAcross * Deg, ChaseAcross * Deg), Up + std::clamp(Rises, -ChaseUp * Deg, ChaseUp * Deg));
		if (EndsAt < 0.0 && (!T || T->bFalling))
		{
			EndsAt = Air + HitS;
		}
		else if (EndsAt < 0.0 && (P->Target != Other || P->Task == "breaking" || P->Task == "evading" || P->Task == "going home" || (T->At - At).Length() < ByM))
		{
			EndsAt = Air + BreakS; // (still behind him as he rolls out of it)
		}
		Ahead = 0.3;
		break;
	}
	case Take::Pair:
	{
		// (with the middle of the two, as they flew when he was last seen after the other: they fly out of it as they part)
		const AirShow::PlaneOut* T = FindIn(Show, Other);
		if (P && T && EndsAt < 0.0)
		{
			const Vec Mid = (P->At + T->At) * 0.5, Goes = (GoesOf(*P) + GoesOf(*T)) * 0.5;
			Going += (Goes + (Mid - At) * 1.2 - Going) * (1.0 - std::exp(-Step / 0.45));
		}
		At += Going * Step;
		if (P && T && !bFirst && EndsAt < 0.0)
		{
			// (it stands off as they part, and comes in as they close)
			const Vec Side = Stand.Unit();
			const double Far = Stand.Length();
			Stand = Side * (Far + (PairAt((T->At - P->At) * 0.5, Side) - Far) * (1.0 - std::exp(-Step / 0.6)));
		}
		EyeAt = At + Stand;
		Look = -Stand.Unit();
		if (P && T && (P->bFalling || T->bFalling))
		{
			// (one of them is hit: the eye goes down with that one a little)
			Look = Toward(Look, ((P->bFalling ? P->At : T->At) - EyeAt).Unit(Look), 20.0 * Deg);
		}
		if (EndsAt < 0.0 && (!P || !T || P->bFalling || T->bFalling))
		{
			EndsAt = Air + HitS;
		}
		else if (EndsAt < 0.0 && (P->Target != Other || P->Task == "breaking" || P->Task == "evading" || P->Task == "going home" || (T->At - P->At).Length() > 1.4 * PairFarM))
		{
			EndsAt = Air + BrokeS;
		}
		With = -1;
		Ahead = 0.3;
		break;
	}
	default:
	{
		// (she drops away from it: it goes on as she went, slowing, and sinks a part of the way after her; a fighter falls
		// so fast that it has to go with him, or he is a speck at once)
		Vec Away;
		if (P)
		{
			const double Along = P->bFighter ? 0.93 : 0.8, Sinks = P->bFighter ? 0.88 : 0.72;
			// (as she really goes, not as she points: one that falls slips and tumbles)
			const Vec Goes = bFirst || Step < 1e-6 ? Going : (P->At - At) * (1.0 / Step), Want(Goes.X * Along, Goes.Y * Along, Goes.Z * Sinks);
			Going += (Want - Going) * (1.0 - std::exp(-Step / (P->bFighter ? 0.25 : 0.9)));
			At = P->At;
			Away = Goes - Going;
		}
		else
		{
			Going = Going * std::exp(-Step / 1.1);
			At += Going * Step;
			EndsAt = EndsAt < 0.0 ? Air + GoneS : EndsAt;
		}
		// (it slows, and one of those behind comes up on it: it draws aside)
		Vec Aside;
		const double Room = bFirst ? 9.0 : ClearOf(Lot, Plane, -1, EyeAt, Going, AsideS, &Aside);
		if (Room < AsideFrom)
		{
			Going += Aside * (AsidePull * (AsideFrom - Room) * Step);
		}
		EyeAt = bFirst ? At + Stand : EyeAt + Going * Step;
		if (P && (EyeAt - At).Length() < DownSpans * SpanOf(*P))
		{
			// (she turns toward it as she goes: it gives way)
			EyeAt = At + (EyeAt - At).Unit(-Way) * (DownSpans * SpanOf(*P));
		}
		Look = (At + Away * (bFirst ? 0.0 : LeadS) - EyeAt).Unit(Way);
		if (P && !bFirst && EndsAt < 0.0)
		{
			// (she small, straight below or out of the picture: enough)
			const Vec To = At - EyeAt;
			const double Pixels = SpanOf(*P) * 1920.0 / (2.0 * std::tan(0.5 * DownLens * Deg) * std::max(1.0, To.Length()));
			if (Angle(To, Way) > 0.45 * DownLens * Deg)
			{
				return false;
			}
			if (Shown >= LeastS && (Pixels < (P->bFighter ? SmallFighterPx : SmallPx) || To.Unit().Z < -std::sin(SteepDeg * Deg)))
			{
				EndsAt = Air + 0.25;
			}
		}
		if (P && Show.CloudTop > 0.0 && EyeAt.Z > Show.CloudTop && P->At.Z < Show.CloudTop && EndsAt < 0.0)
		{
			EndsAt = Air + 0.6; // (gone into the clouds)
		}
		break;
	}
	}
	if (bFirst)
	{
		Way = Look.Unit(Way);
		EyeGoing = What == Take::Past ? Vec() : Going;
	}
	else
	{
		Turn(Look.Unit(Way), Step, What == Take::Chase || (What == Take::Down && P && P->bFighter) ? ChaseStiff : TurnStiff);
		EyeGoing = Step > 1e-6 ? (EyeAt - Out.Eye) * (1.0 / Step) : EyeGoing;
	}
	Out.What = AirDesk::BombEye::Part::Fall;
	Out.OverGround = LowM - 10.0;
	Out.Eye = EyeAt;
	Out.Look = EyeAt + Way * 100.0;
	Out.Plane = What == Take::Wide && !bKnot ? -1 : Plane;
	Out.Lens = bKnot ? KnotLens : LensOf(What);
	const double Lasts = (bKnot ? KnotS : LongOf(What)) * (1.0 + LongMore * std::sin(2.4 * Turns));
	double Largest = 0.0;
	DullFor = Worth(Lot, EyeAt, Vec(), Way, Out.Lens, 0.0, nullptr, &Largest) < DullWorth && EndsAt < 0.0 ? DullFor + Step : 0.0;
	SpeckFor = Largest < SpeckPx && What != Take::Down ? SpeckFor + Step : 0.0; // (one that falls has a law of her own)
	if (Shown >= Lasts + (Now.bNear ? LingerS : 0.0) || (EndsAt >= 0.0 && Air >= EndsAt + (Now.bNear ? EndMoreS : 0.0) && (Shown >= LeastS || bStruck)) || DullFor > DullS || SpeckFor > DullS)
	{
		return false;
	}
	// (never into the deck or the ground, nor so that anyone flies through the eye)
	const bool bDeck = Show.CloudTop > 0.0 && EyeAt.Z > Now.Base - 0.4 * DeckM && EyeAt.Z < Show.CloudTop + 0.4 * DeckM;
	return !bDeck && EyeAt.Z > GroundAt(Show, EyeAt) + 0.7 * LowM && (bFirst || ClearOf(Lot, With, -1, EyeAt, EyeGoing, Ahead) >= (Shown < LeastS ? ClearEarly : ClearOn));
}

void AirRoam::Watch(const AirShow::Show& Show, const Told& Now)
{
	const double Air = Show.AirNow();
	const bool bNew = LastAir < 0.0;
	const double Step = bNew ? 0.0 : std::max(0.0, Air - LastAir);
	LastAir = Air;
	Out.bCut = false;
	bFighters = true;
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		bFighters = bFighters && (P.bFighter || P.bFalling || !Flies(P));
		if (P.bFalling && Flies(P))
		{
			Fell.emplace(P.Key, bNew ? LongAgo : Air);
		}
	}
	if (Over())
	{
		End(Air);
		return;
	}
	bool bNext = false; // (another at once, after one that has run its time)
	if (On())
	{
		Shown += std::max(0.0, Now.Real);
		if (!Now.bFree)
		{
			// (a film of a moment, the bomb run's eye, a question: theirs)
			End(Air);
			Shots = 0;
			HomeFor = 0.0;
			return;
		}
		Fliers(Show, Lot);
		if (Film(Show, Now, Air, Step))
		{
			return;
		}
		End(Air);
		HomeFor = Wait = 0.0;
		bNext = Shots < RoundMost || bStruck;
		Shots = Shots < RoundMost ? Shots : 0;
	}
	if (!Now.bFree || Now.bDarkens)
	{
		HomeFor = 0.0;
		Shots = 0;
		return;
	}
	if (!bNext)
	{
		// (his own picture cut to another formation: that one is looked at as long as if it had come back to it)
		HomeFor = std::min(HomeFor + std::max(0.0, Now.Real), Now.Stood);
		Wait -= std::max(0.0, Now.Real);
	}
	if (Now.bSoon || Now.Pace > PaceMost || Now.QuietFor < QuietS * std::pow(2.0, Took))
	{
		Shots = 0;
		return;
	}
	const bool bHome = !bNext && HomeFor < (bFighters ? SpecksHomeS : HomeS) && !Calls(Show, Now);
	if ((bHome && HomeFor < FallHomeS) || (!bNext && Wait > 0.0))
	{
		return;
	}
	Fliers(Show, Lot);
	if (!Begin(Show, Now, Air, bHome))
	{
		// (a fall is looked for each frame: it costs next to nothing with nobody newly falling)
		Wait = bHome ? 0.0 : AgainS;
		Shots = 0;
		return;
	}
	++Shots;
	if (!Film(Show, Now, Air, 0.0))
	{
		End(Air);
		All.pop_back();
		Shots = 0;
		Wait = AgainS;
	}
}
