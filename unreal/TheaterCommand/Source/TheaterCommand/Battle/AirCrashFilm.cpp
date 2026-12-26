#include "Battle/AirCrashFilm.h"

#include <algorithm>
#include <cmath>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double Deg = 3.14159265358979323846 / 180.0;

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

	/** How far apart two ways to look are in the picture's own measure, 16 by 9: 1 from its middle to its edge. */
	double Across(const Vec& A, const Vec& B)
	{
		const double Half = 0.5 * AirCrashFilm::Lens * Deg, Tall = std::atan(std::tan(Half) * 9.0 / 16.0);
		const double Level = Angle(Vec(A.X, A.Y, 0.0), Vec(B.X, B.Y, 0.0)) * std::cos(std::asin(std::clamp(0.5 * (A.Z + B.Z), -1.0, 1.0)));
		const double Up = std::asin(std::clamp(A.Z, -1.0, 1.0)) - std::asin(std::clamp(B.Z, -1.0, 1.0));
		return std::max(Level / Half, std::fabs(Up) / Tall);
	}

	bool Flies(const AirShow::PlaneOut& P)
	{
		return P.bShown && !P.bOnGround;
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

	/** What is left of one that broke up: the piece with her nose on it (a piece's key is its aircraft's times eight and more). */
	const AirShow::Thing* PieceOf(const AirShow::Show& Show, int Key)
	{
		for (const AirShow::Thing& T : Show.Things())
		{
			if (T.Kind == AirShow::ThingKind::Piece && T.Key / 8 == Key && (T.Part & AirShow::PartBody))
			{
				return &T;
			}
		}
		return nullptr;
	}

	double GroundAt(const AirShow::Show& Show, const Vec& At)
	{
		return Show.Ground ? std::max(0.0, Show.Ground(At.X, At.Y)) : 0.0;
	}

	/** How near any aircraft but these two comes to an eye that goes from At at Goes in the next For air seconds, over what it
	 * is to be kept off: 1 or more is clear. */
	double ClearOf(const AirShow::Show& Show, int Not, int Nor, const Vec& At, const Vec& Goes, double For)
	{
		double Least = 1e9;
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			const Vec Off = P.At - At;
			if (P.Key == Not || P.Key == Nor || !Flies(P) || Off.Dot(Off) > 9.0e6)
			{
				continue;
			}
			const Vec By = GoesOf(P) - Goes;
			const double Fast = By.Dot(By);
			const double When = Fast > 1e-6 ? std::clamp(-Off.Dot(By) / Fast, 0.0, For) : 0.0;
			Least = std::min(Least, (Off + By * When).Length() / std::max(AirCrashFilm::ClearM, AirCrashFilm::ClearSpans * P.Span));
		}
		return Least;
	}

	/** Whether a place is on the same side of the deck of cloud as another, and off it. */
	bool SameSky(const AirShow::Show& Show, double Base, const Vec& A, const Vec& B)
	{
		const double Top = Show.CloudTop;
		return Top <= 0.0 || (A.Z > Top + AirCrashFilm::DeckM && B.Z > Top + AirCrashFilm::DeckM) || (A.Z < Base - AirCrashFilm::DeckM && B.Z < Base - AirCrashFilm::DeckM);
	}
}

void AirCrashFilm::Turn(const Vec& To, double Step)
{
	// (a spring on the way the eye looks, with a most to how fast it turns: AirClashFilm's)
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

void AirCrashFilm::End(double Air)
{
	if (bOn && !All.empty() && All.back().Till < 0.0)
	{
		All.back().Till = Air;
	}
	bOn = false;
	Out = AirDesk::BombEye::Shot();
}

void AirCrashFilm::GiveUp()
{
	End(LastAir);
	bOver = true;
}

bool AirCrashFilm::Waits(const AirShow::Show& Show, double Within) const
{
	if (bOn || bOver || static_cast<int>(All.size()) >= FilmsMost)
	{
		return false;
	}
	const std::vector<AirShow::Show::Collision> Coming = Show.CrashesToCome();
	return std::any_of(Coming.begin(), Coming.end(), [&](const AirShow::Show::Collision& It) {
		const AirShow::PlaneOut* She = Find(Show, It.Victim);
		return She && !She->bFalling && Find(Show, It.Faller) && It.At - Show.AirNow() >= LeastS && It.At - Show.AirNow() <= Within;
	});
}

bool AirCrashFilm::Begin(const AirShow::Show& Show, const Told& Now, double Air)
{
	for (const AirShow::Show::Collision& It : Show.CrashesToCome())
	{
		const double Left = It.At - Air;
		const AirShow::PlaneOut* He = Find(Show, It.Faller);
		const AirShow::PlaneOut* She = Find(Show, It.Victim);
		if (!He || !She || She->bFalling || Left < LeastS || Left > AheadS)
		{
			continue;
		}
		const Vec Off = He->At - She->At, Hers = GoesOf(*She), Down = Off.Unit(Vec(0.0, 0.0, 1.0));
		double Best = 0.0;
		for (const double Far : Offs)
		{
			for (const double High : Highs)
			{
				for (double Round = 0.0; Round < 359.0; Round += RoundStep)
				{
					const Vec Side = HeadOf((She->Heading + Round) * Deg) * std::cos(High * Deg) + Vec(0.0, 0.0, std::sin(High * Deg)), Place = Side * (Far * She->Span);
					const Vec EyeAt = She->At + Place;
					if (EyeAt.Z < GroundAt(Show, EyeAt) + LowM || !SameSky(Show, Now.Base, EyeAt, She->At) || ClearOf(Show, It.Faller, It.Victim, EyeAt, Hers, Left + 1.5) < 1.0)
					{
						continue;
					}
					// His way down to her, as she sees it: past the eye by enough, in the picture with her, across it rather than
					// along it, and she not between them. From nearly level with her, off her side, the light on this side of her.
					double Near = 1e9, Beyond = 0.0, Behind = 0.0;
					for (const double T : { 0.0, 0.2, 0.4, 0.6, 0.8 })
					{
						const Vec To = Off * (1.0 - T) - Place;
						const double Apart = Angle(To, Place * -1.0) / Deg;
						Near = std::min(Near, To.Length());
						Beyond += (0.1 + 0.25 * T) * std::max(0.0, Across(To.Unit(), Place.Unit() * -1.0) - HimOff - HerOff);
						Behind += T < 0.7 && To.Length() > Place.Length() && Apart < 9.0 ? 0.25 : 0.0;
					}
					if (Near < HisSpans * She->Span)
					{
						continue;
					}
					const double Along = Side.Dot(Down), Ahead = std::cos(Round * Deg);
					double Worth = 4.0 - 1.5 * Beyond - 1.2 * Along * Along - Behind - 0.9 * Ahead * Ahead + 0.6 * Now.Sun.Dot(Side) - 0.25 * std::fabs(High - 6.0) / 30.0 - 0.3 * std::fabs(Far - 2.8);
					int Others = 0;
					for (const AirShow::PlaneOut& Q : Show.Planes())
					{
						const Vec To = Q.At - EyeAt;
						const double Long = To.Length();
						if (!Flies(Q) || Q.Key == It.Faller || Q.Key == It.Victim || Q.bFighter || Long > 900.0)
						{
							continue;
						}
						const double Apart = Angle(To, Place * -1.0);
						Others += Long > Place.Length() && Apart < 20.0 * Deg ? 1 : 0;
						Worth -= Long < Place.Length() && Apart < std::atan(0.5 * (Q.Span + She->Span) / std::max(1.0, Long)) ? 1.5 : 0.0;
					}
					Worth += 0.12 * std::min(Others, 5);
					if (Worth > Best)
					{
						Best = Worth;
						Stand = Place;
					}
				}
			}
		}
		if (Best <= 0.0)
		{
			continue;
		}
		bOn = true;
		Him = It.Faller;
		Her = It.Victim;
		Due = It.At;
		At = Rest = She->At;
		Going = Went = Hers;
		Wide = She->Span;
		With = WithGoing = Turning = Vec();
		Open = 1.0;
		Out.bCut = true;
		return true;
	}
	return false;
}

bool AirCrashFilm::Film(const AirShow::Show& Show, double Air, double Step)
{
	Taken& It = All.back();
	const AirShow::PlaneOut* She = Find(Show, Her);
	const AirShow::PlaneOut* He = Find(Show, Him);
	const AirShow::Thing* Piece = She ? nullptr : PieceOf(Show, Her);
	const bool bStruck = !She || She->bFalling;
	if (bStruck && It.MetAt < 0.0)
	{
		It.MetAt = Air;
		WithGoing += Went - Going; // (the eye goes on as it went: no jolt as they meet)
	}
	if (!bStruck)
	{
		Went = Step > 1e-6 ? (She->At - At) * (1.0 / Step) : Went;
		Going += (GoesOf(*She) - Going) * (1.0 - std::exp(-Step / 0.5));
		At = Rest = She->At;
		if (Air > Due + LateS)
		{
			return false; // (they have missed)
		}
	}
	else
	{
		At += Going * Step;
		Rest = She ? She->At : Piece ? Piece->At : Rest + Going * Step;
	}
	const double Since = bStruck ? Air - It.MetAt : 0.0;
	// (with her a part of the way as she drops back and down, where that brings it near nobody else)
	const Vec Hers = At + With + Stand;
	const bool bSmall = Wide < SmallM;
	const double Room = ClearOf(Show, Her, Him, Hers, Going + WithGoing, 1.2);
	// (from beside a small one the next in the formation may be near already: going down with her is no worse than staying)
	const bool bClear = Room >= 1.0 || (bSmall && Room >= RoomSmall && Room >= ClearOf(Show, Her, Him, Hers, Going, 1.2) - 0.02);
	// (a small one's fall is followed fast: where the way is no longer clear the eye slows to a stop, it does not brake at once)
	Open = bSmall ? Open + ((bClear ? 1.0 : 0.0) - Open) * (1.0 - std::exp(-Step / OpenS)) : bClear ? 1.0 : 0.0;
	const Vec Off = Hers - Rest;
	const double Short = std::max(0.0, OffHer * Wide - Off.Length());
	const double Much = bSmall ? GoWithSmall : GoWith, Stiff = bSmall ? WithStiffSmall : WithStiff;
	const int Steps = std::clamp(static_cast<int>(std::ceil(Step / 0.02)), 1, 400);
	const double H = Step / Steps;
	for (int K = 0; K < Steps; ++K)
	{
		const Vec Want = bSmall ? With + ((Rest - At) * Much + Off.Unit() * (1.5 * Short) - With) * Open : bClear ? (Rest - At) * Much + Off.Unit() * (1.5 * Short) : With;
		WithGoing += ((Want - With) * (Stiff * Stiff) - WithGoing * (2.0 * Stiff)) * H;
		With += WithGoing * H;
	}
	const double S = RoundDeg * Deg * Step, C = std::cos(S), N = std::sin(S);
	Stand = Vec(Stand.X * C + Stand.Y * N, Stand.Y * C - Stand.X * N, Stand.Z);
	Vec EyeAt = At + With + Stand;
	EyeAt.Z = std::max(EyeAt.Z, GroundAt(Show, EyeAt) + LowM);
	// What is looked at: she, and before they meet he as well, no farther off the middle than he is still in the picture.
	const Vec ToHer = (Rest - EyeAt).Unit(Way);
	Vec Look = ToHer;
	if (He)
	{
		const Vec ToHim = (He->At - EyeAt).Unit(ToHer);
		const double Apart = std::max(0.1, Across(ToHim, ToHer));
		const double Toward = std::min(std::max(0.35, 1.0 - HimOff / Apart), HerOff / Apart) * (1.0 - Smooth((Apart - 1.8) / 1.2));
		Look = ToHer + (ToHim - ToHer) * (Toward * (1.0 - Smooth((Since - 0.1) / 0.7)));
	}
	if (Out.bCut)
	{
		Way = Look.Unit(ToHer);
	}
	else
	{
		Turn(Look.Unit(Way), Step);
	}
	Out.What = AirDesk::BombEye::Part::Fall;
	Out.OverGround = LowM - 4.0;
	Out.Eye = EyeAt;
	Out.Look = EyeAt + Way * 100.0;
	Out.Plane = Her;
	Out.Lens = Lens;
	if (!bStruck)
	{
		return true;
	}
	if (bSmall && Since >= ThenS && Across((Rest - EyeAt).Unit(Way), Way) > OutAt)
	{
		return false; // (she has fallen out of the picture: no empty sky)
	}
	const bool bLeft = Since >= ThenS && std::any_of(Show.Things().begin(), Show.Things().end(), [this](const AirShow::Thing& T) { return T.Kind == AirShow::ThingKind::Chute && T.Man.bOn && T.Man.From == Her && T.Age >= LeftS; });
	return Since < AfterS && !bLeft && (Since < 1.0 || ClearOf(Show, Her, Him, EyeAt, Going + WithGoing, 0.25) >= 0.8);
}

void AirCrashFilm::Watch(const AirShow::Show& Show, const Told& Now)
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
	if (!bOn)
	{
		if (!Now.bFree || Now.bSoon || Now.QuietFor < QuietS || static_cast<int>(All.size()) >= FilmsMost || !Begin(Show, Now, Air))
		{
			return;
		}
		Shown = 0.0;
		Taken New;
		New.From = Air;
		New.Faller = Him;
		New.Bomber = Her;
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
	if (!Film(Show, Air, bOn && Out.bCut ? 0.0 : Step))
	{
		End(Air);
	}
}
