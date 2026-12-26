#include "Battle/AirHold.h"

#include "Battle/AirDesk.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double Pi = 3.14159265358979323846;

	double Far2(const AirShow::PlaneOut& A, const AirShow::PlaneOut& B)
	{
		const Vec Off = B.At - A.At;
		return Off.Dot(Off);
	}

	/** How many pixels of 1920 a metre is across a metre off, through the strategy camera's lens of 55 degrees. */
	constexpr double DeepPixels = 1920.0 / (2.0 * 0.5205670505517459);

	double SpanOf(const AirShow::PlaneOut& P) { return P.Span > 1.0 ? P.Span : 12.0; }
	double BoxOf(const AirShow::PlaneOut& P) { return std::clamp(AirHold::BoxSpans * SpanOf(P), 0.5 * AirHold::BoxM, AirHold::BoxM); }
}

AirHold::Find AirHold::Best(const std::vector<const AirShow::PlaneOut*>& Up, const std::map<int, AirShow::Group>& Groups, const Told& Now, Find& OutHeld) const
{
	Find Top;
	OutHeld = Find();
	const auto Offer = [&Top, &OutHeld, this](const Find& F) {
		if (F.Worth > Top.Worth) Top = F;
		if (F.Group == Held.Group && F.Plane == Held.Plane) OutHeld = F;
	};
	// (the bombers' formations, each by its thickest part: how many are in it, and how many of the enemy's fighters at it)
	std::map<int, std::vector<const AirShow::PlaneOut*>> Boxes;
	for (const AirShow::PlaneOut* P : Up)
	{
		if (!P->bFighter && (Now.Only < 0 || P->Group == Now.Only)) Boxes[P->Group].push_back(P);
	}
	for (const auto& [Id, In] : Boxes)
	{
		const auto G = Groups.find(Id);
		if (G == Groups.end() || G->second.Doing == AirShow::Act::Down) continue;
		const AirShow::PlaneOut* Middle = nullptr;
		int Most = 0;
		std::vector<int> Beside(In.size(), 0);
		for (size_t I = 0; I < In.size(); ++I)
		{
			const double Box = BoxOf(*In[I]);
			for (const AirShow::PlaneOut* B : In) Beside[I] += Far2(*In[I], *B) <= Box * Box ? 1 : 0;
			if (Beside[I] > Most) { Most = Beside[I]; Middle = In[I]; }
		}
		if (Now.bPart && !Now.bCut && Held.Group == Id && Held.Mid >= 0 && Most >= BoxLeast)
		{
			// (she it was found about, or she lost, the nearest to where she was)
			double Least = 1e18;
			for (size_t I = 0; I < In.size(); ++I)
			{
				const Vec Off = In[I]->At - Held.At;
				const double Far = In[I]->Key == Held.Mid ? -1.0 : Off.Dot(Off);
				if (Beside[I] >= std::max(1.0 * BoxLeast, MidKeep * Most) && Far < Least) { Least = Far; Middle = In[I]; }
			}
		}
		const bool bStream = G->second.Dark.bTold;
		if (bStream && Held.Group == Id && Held.Lead >= 0 && !Now.bCut)
		{
			// (not where a shot of the game's own is just over: the picture begins anew, so it begins where most of them are.
			// Over Bremen by night it came back from the bombs to one bomber with two about her, of 47 in the air.)
			// (the one the look is on, for as long as anyone is with her; she lost, the nearest to where she was who has company)
			const AirShow::PlaneOut* Her = nullptr;
			double Least = 1e18;
			for (const AirShow::PlaneOut* A : In)
			{
				int Near = 0;
				const double Box = Loose * BoxOf(*A);
				for (const AirShow::PlaneOut* B : In) Near += Far2(*A, *B) <= Box * Box ? 1 : 0;
				const Vec Off = A->At - Held.At;
				const double Far = A->Key == Held.Lead ? -1.0 : Off.Dot(Off);
				if (Near >= BoxLeast && Far < Least) { Least = Far; Her = A; }
			}
			if (Her) { Middle = Her; Most = std::max(Most, BoxLeast); }
		}
		if (Most < BoxLeast)
		{
			// (bPart, or a stream by night: strewn too wide to be one, they are looked at one by one, as fighters are)
			if (!(Now.bPart || bStream)) continue;
			for (const AirShow::PlaneOut* A : In)
			{
				Find F;
				F.Group = Id;
				F.Plane = A->Key;
				F.At = A->At;
				F.Reach = KnotM;
				F.Worth = (Lone + std::min(0.3 * About(*A, In, Now), 2.0)) * (A->Side == Now.MySide ? 1.0 : Theirs);
				Offer(F);
			}
			continue;
		}
		int AtIt = 0, Laden = 0;
		for (const AirShow::PlaneOut* B : In) Laden += B->bBombsGone ? 0 : 1;
		for (const AirShow::PlaneOut* F : Up)
		{
			AtIt += F->bFighter && F->Side != Middle->Side && Far2(*F, *Middle) <= (AtItM + BoxM) * (AtItM + BoxM) ? 1 : 0;
		}
		Find F;
		F.Group = Id;
		F.At = Middle->At;
		F.Reach = BoxOf(*Middle);
		F.Lead = bStream ? Middle->Key : -1;
		F.Mid = Middle->Key;
		// (with their bombs still to drop they are what the battle is about; homeward and left alone, less than a good fight)
		const bool bLaden = Laden * 2 > static_cast<int>(In.size());
		F.Worth = (bLaden || AtIt > 0 ? 0.5 : 0.3) * std::min(Most, 12) + 2.0 * std::min(AtIt, 8) + (bLaden ? 6.0 : 0.0) + (Middle->Side == Now.MySide ? 2.0 : 0.0);
		if (Middle->Side == Now.MySide) F.Worth = std::max(F.Worth, Homeward);
		Offer(F);
	}
	if (Now.Only >= 0 && Top.Group >= 0) return Top;
	// (the fighters, each by the company it has, the enemy's counting for more)
	for (const AirShow::PlaneOut* A : Up)
	{
		if (Now.Only >= 0 ? A->Group != Now.Only : !A->bFighter) continue;
		double Company = 0.0;
		int About = 1;
		for (const AirShow::PlaneOut* B : Up)
		{
			if (B == A || Far2(*A, *B) > KnotM * KnotM) continue;
			Company += B->Side != A->Side ? 1.6 : 1.0;
			++About;
		}
		Find F;
		F.Group = A->Group;
		F.Plane = A->Key;
		F.At = A->At;
		F.Reach = KnotM;
		F.Worth = 1.0 + std::min(Company, 10.0) + (A->Side == Now.MySide ? 0.5 : 0.0) + (A->bFiring ? 1.0 : 0.0);
		if (const auto Its = Behind.find(A->Key); Its != Behind.end()) F.Worth += Deep * Its->second;
		// (a duel's worth kept in the order of its company, so that with nothing else up the best of them is still held)
		if (About < FightLeast && Now.Only < 0) F.Worth = Duel * F.Worth / (F.Worth + 1.0);
		Offer(F);
	}
	return Top;
}

void AirHold::Look(const std::vector<const AirShow::PlaneOut*>& Up, const Told& Now)
{
	DeepIn = Now.bCut ? 0.0 : DeepIn - std::max(Now.Real, 0.0);
	if (Now.bDeep && Now.Only >= 0 && DeepIn > 0.0) return;
	Behind.clear();
	if (!Now.bDeep || Now.Only < 0) return;
	DeepIn = DeepS;
	for (const AirShow::PlaneOut* A : Up)
	{
		if (A->Group != Now.Only) continue;
		// (what there is to see from her by the way it lies, in twelfths of the compass, no higher or lower than a picture takes in)
		std::array<double, 12> Sides{};
		for (const AirShow::PlaneOut* B : Up)
		{
			if (B->Group == A->Group) continue;
			const Vec Off = B->At - A->At;
			const double Flat = std::hypot(Off.X, Off.Y), Pixels = SpanOf(*B) * DeepPixels / (std::sqrt(Off.Dot(Off)) + DeepAway);
			if (Pixels <= DeepLeast || Off.Z > 0.3 * Flat || Off.Z < -0.7 * Flat) continue;
			const int Side = static_cast<int>(std::floor((std::atan2(Off.X, Off.Y) + Pi) * 6.0 / Pi)) % 12;
			Sides[static_cast<size_t>(Side)] += std::sqrt(std::min(1.0, (Pixels - DeepLeast) / (DeepFull - DeepLeast)));
		}
		// (as much as one picture takes in: two of them side by side)
		double Most = 0.0;
		for (size_t I = 0; I < Sides.size(); ++I) Most = std::max(Most, Sides[I] + Sides[(I + 1) % Sides.size()]);
		Behind[A->Key] = Most;
	}
}

double AirHold::Fit(const std::vector<const AirShow::PlaneOut*>& In, const Told& Now) const
{
	const double H = Now.Heading * Pi / 180.0, P = Now.Pitch * Pi / 180.0;
	const Vec F(std::sin(H) * std::cos(P), std::cos(H) * std::cos(P), std::sin(P)), R(std::cos(H), -std::sin(H), 0.0);
	const Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X);
	const double Half = std::tan(27.5 * Pi / 180.0) * Fill, High = Half * 9.0 / 16.0;
	Vec Mid;
	double Span = 0.0;
	for (const AirShow::PlaneOut* A : In)
	{
		Mid += A->At;
		Span += SpanOf(*A);
	}
	Mid = Mid * (1.0 / static_cast<double>(In.size()));
	Span /= static_cast<double>(In.size());
	std::vector<double> Asked;
	for (const AirShow::PlaneOut* A : In)
	{
		const Vec D = A->At - Mid;
		Asked.push_back(std::max((std::fabs(D.Dot(R)) + 0.5 * Span) / Half, (std::fabs(D.Dot(U)) + 0.2 * Span) / High) - D.Dot(F));
	}
	// (most of them, not all: stragglers do not push the whole formation away)
	const auto Gone = std::count_if(In.begin(), In.end(), [](const AirShow::PlaneOut* A) { return A->bBombsGone; });
	const double Share = static_cast<size_t>(Gone) * 2 >= In.size() ? FitsHomeward : Fits;
	const size_t Nth = static_cast<size_t>(static_cast<double>(Asked.size() - 1) * Share);
	std::nth_element(Asked.begin(), Asked.begin() + static_cast<std::ptrdiff_t>(Nth), Asked.end());
	const double Old = AirDesk::Overview::TypeAwayOf(Span);
	return std::clamp(Asked[Nth], std::min(Old, Span * 1920.0 / (MostPixels * 2.0 * std::tan(27.5 * Pi / 180.0))), Old);
}

bool AirHold::Part(std::vector<const AirShow::PlaneOut*>& In)
{
	// (those within reach of one another by way of others between them are one part; where no three are, as in a stream by night,
	// the reach is drawn wider until three are)
	for (double Wide = 1.0; Wide * PartM <= BoxM; Wide *= PartWiden)
	{
		std::vector<size_t> Of(In.size());
		for (size_t I = 0; I < In.size(); ++I) Of[I] = I;
		for (size_t I = 0; I < In.size(); ++I)
		{
			const bool bWas = Kept.count(In[I]->Key) != 0;
			for (size_t J = 0; J < I; ++J)
			{
				const double Near = Wide * std::max(PartM, PartSpans * std::max(SpanOf(*In[I]), SpanOf(*In[J]))) * (bWas && Kept.count(In[J]->Key) != 0 ? PartLoose : 1.0);
				const size_t Mine = Of[I], Its = Of[J];
				if (Mine != Its && Far2(*In[I], *In[J]) <= Near * Near) std::replace(Of.begin(), Of.end(), Mine, Its);
			}
		}
		struct One
		{
			double Worth = 0.0;
			int Count = 0;
			bool bKept = false;
		};
		std::map<size_t, One> Parts;
		for (size_t I = 0; I < In.size(); ++I)
		{
			One& Its = Parts[Of[I]];
			const bool bWas = Kept.count(In[I]->Key) != 0;
			Its.Worth += bWas ? PartMore : 1.0;
			++Its.Count;
			Its.bKept = Its.bKept || bWas;
		}
		size_t Top = 0;
		double Most = 0.0;
		for (const auto& [Which, Its] : Parts)
		{
			// (one closer together than those looked at so far is gone over to only if it is of them)
			if (Its.Worth > Most && Its.Count >= BoxLeast && (Its.bKept || Kept.empty() || Wide >= KeptWide - 1e-9)) { Most = Its.Worth; Top = Which; }
		}
		if (Most <= 0.0) continue;
		size_t N = 0;
		for (size_t I = 0; I < In.size(); ++I)
		{
			if (Of[I] == Top) In[N++] = In[I];
		}
		In.resize(N);
		KeptWide = Wide;
		return Wide <= 1.0;
	}
	KeptWide = 1.0;
	return false;
}

double AirHold::About(const AirShow::PlaneOut& Her, const std::vector<const AirShow::PlaneOut*>& Of, const Told& Now) const
{
	const double H = Now.Heading * Pi / 180.0, P = Now.Pitch * Pi / 180.0, Half = std::tan(27.5 * Pi / 180.0);
	const Vec F(std::sin(H) * std::cos(P), std::cos(H) * std::cos(P), std::sin(P)), R(std::cos(H), -std::sin(H), 0.0);
	const Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X);
	const Vec Eye = Her.At - F * LoneAway(Her);
	double Sum = 0.0;
	for (const AirShow::PlaneOut* A : Of)
	{
		const Vec D = A->At - Eye;
		const double Z = D.Dot(F);
		if (A->Key == Her.Key || Z < 50.0 || std::fabs(D.Dot(R)) > 0.9 * Half * Z || std::fabs(D.Dot(U)) > 0.9 * Half * 9.0 / 16.0 * Z) continue;
		Sum += std::min(1.0, SpanOf(*A) * DeepPixels / (Z * AboutPixels));
	}
	return Sum;
}

double AirHold::LoneAway(const AirShow::PlaneOut& Her) { return SpanOf(Her) * DeepPixels / LonePixels; }

void AirHold::Alone(const std::vector<const AirShow::PlaneOut*>& Round, const std::vector<const AirShow::PlaneOut*>& In, bool bPart, const Told& Now)
{
	const auto Is = [](const std::vector<const AirShow::PlaneOut*>& Of, int Key) {
		return std::any_of(Of.begin(), Of.end(), [Key](const AirShow::PlaneOut* P) { return P->Key == Key; });
	};
	const int Was = With;
	PartFor = bPart ? PartFor + std::max(Now.Real, 0.0) : 0.0;
	if (With >= 0 && (!Is(Round, With) || (bPart && PartFor >= BetterS))) With = -1;
	const bool bBegins = With < 0 && !bPart;
	// (how many are about her in the picture: nobody for a while, and there is one with company, it goes over to that one)
	const AirShow::PlaneOut* Best = nullptr;
	double Most = -1.0;
	const auto Richest = [&]() {
		for (const AirShow::PlaneOut* P : Round)
		{
			const double Got = P->bFighter ? -1.0 : About(*P, Round, Now);
			if (Got > Most) { Most = Got; Best = P; }
		}
	};
	if (bBegins)
	{
		if (Held.Plane >= 0) With = Held.Plane;
		else if (Held.Lead >= 0 && Is(In, Held.Lead) && !Now.bCut) With = Held.Lead;
		else
		{
			Richest();
			With = Best ? Best->Key : -1;
		}
		LonelyFor = 0.0;
	}
	else if (With >= 0 && Held.Plane < 0)
	{
		const auto She = std::find_if(Round.begin(), Round.end(), [this](const AirShow::PlaneOut* P) { return P->Key == With; });
		LonelyFor = About(**She, Round, Now) < 1.0 ? LonelyFor + std::max(Now.Real, 0.0) : 0.0;
		if (LonelyFor >= BetterS)
		{
			Richest();
			if (Best && Most >= 1.5) With = Best->Key;
			LonelyFor = 0.0;
		}
	}
	if (With < 0) return;
	Out.Keys = { With };
	for (const AirShow::PlaneOut* P : Round)
	{
		if (P->Key != With) continue;
		Out.Away = LoneAway(*P);
		// (over to another who would not have been in the picture: a cut, not a sweep across the dark)
		if (Was >= 0 && Was != With && !Now.bCut && (P->At - WithAt).Length() > Out.Away) Out.bCut = true;
		WithAt = P->At;
	}
}

const AirHold::Aim& AirHold::Pick(const std::vector<AirShow::PlaneOut>& Planes, const std::map<int, AirShow::Group>& Groups, const Told& Now)
{
	std::vector<const AirShow::PlaneOut*> Up;
	for (const AirShow::PlaneOut& P : Planes)
	{
		if (P.bShown && !P.bFalling && !P.bOnGround) Up.push_back(&P);
	}
	Look(Up, Now);
	Find Here;
	const Find Top = Best(Up, Groups, Now, Here);
	const Vec Was = Held.At;
	const bool bHad = Held.Group >= 0;
	bool bGo = false;
	// (what is held gone, or no longer worth a look: at once. A lone fighter's company comes and goes, so she is only let go
	// of for another when that one has been better a while, unless she is lost)
	if (Here.Group < 0) bGo = true;
	else
	{
		HeldFor += std::max(Now.Real, 0.0);
		BetterFor = Top.Worth > Here.Worth * Better ? BetterFor + std::max(Now.Real, 0.0) : 0.0;
		const bool bOwn = Now.Only >= 0;
		// (bPart: a fight for the sky is all duels, so there one of them is held as long as anything: it was gone over to the next
		// 20 to 40 times in ten minutes, over Luxembourg and Semarang)
		const bool bDuels = Now.bPart && std::all_of(Up.begin(), Up.end(), [](const AirShow::PlaneOut* P) { return P->bFighter; });
		const bool bThin = !bOwn && !bDuels && Held.Plane >= 0 && Here.Worth <= Duel;
		// (and from a formation to a fight only once that has lasted: with an enemy's bombers homeward every knot of five was gone
		// over to, a duel again five seconds later, and back: 21 cuts in eight minutes over Calais)
		const bool bToFight = Now.bPart && Held.Plane < 0 && Top.Plane >= 0;
		bGo = BetterFor >= (bOwn ? OwnBetterS : bToFight ? FightS : BetterS) && HeldFor >= (bOwn ? OwnHeldS : bThin ? BetterS : HeldS) && Now.QuietFor >= QuietS;
	}
	Out = Aim();
	if (Now.bCut) Mates.clear();
	// (a shot of the game's own is over: back to the formation it held, unless something else is much better)
	const bool bBack = Now.bCut && !bGo && Held.Plane < 0 && Top.Worth <= Here.Worth * Better;
	if ((bGo || Now.bCut) && !bBack)
	{
		const bool bOther = Top.Group != Held.Group || Top.Plane != Held.Plane;
		Held = Top;
		HeldFor = BetterFor = 0.0;
		Out.bCut = bHad && bOther && Held.Group >= 0 && (Held.At - Was).Length() > CutM;
		Changes += bHad && bOther ? 1 : 0;
	}
	else
	{
		Held = Here;
		// (a stream by night is miles long: she it was on lost, the next with company may be far down it)
		Out.bCut = bHad && Held.Lead >= 0 && (Held.At - Was).Length() > CutM;
	}
	if (Held.Group < 0) return Out;
	Out.Group = Held.Group;
	Out.Plane = Held.Plane;
	std::vector<const AirShow::PlaneOut*> In;
	for (const AirShow::PlaneOut* P : Up)
	{
		if (Held.Plane < 0 && P->Group != Held.Group) continue;
		const Vec Off = P->At - Held.At;
		const double Reach = Held.Lead >= 0 && Mates.count(P->Key) != 0 ? Loose * Held.Reach : Held.Reach;
		if (P->Key != Held.Plane && Off.Dot(Off) > Reach * Reach) continue;
		Out.Keys.insert(P->Key);
		In.push_back(P);
	}
	if (Held.Lead >= 0) Mates = Out.Keys;
	else Mates.clear();
	const bool bBomber = std::any_of(In.begin(), In.end(), [this](const AirShow::PlaneOut* P) { return !P->bFighter && (Held.Plane < 0 || P->Key == Held.Plane); });
	const auto Of = Groups.find(Held.Group);
	const bool bStream = Of != Groups.end() && Of->second.Dark.bTold;
	if ((Now.bPart || bStream) && bBomber)
	{
		if (Now.bCut || Out.bCut)
		{
			Kept.clear();
			With = -1;
		}
		const std::vector<const AirShow::PlaneOut*> Round = In;
		const bool bPart = Held.Plane < 0 && Part(In);
		Out.Keys.clear();
		for (const AirShow::PlaneOut* P : In) Out.Keys.insert(P->Key);
		Kept = Out.Keys;
		Out.Away = Fit(In, Now);
		// (nobody near anybody: the middle of them is empty sky, so it looks at one, with the others about her)
		Alone(Round, In, bPart, Now);
		return Out;
	}
	Kept.clear();
	With = -1;
	if (!In.empty()) Out.Away = Fit(In, Now);
	return Out;
}

const AirHold::Aim& AirHold::Step(const std::vector<AirShow::PlaneOut>& Planes, const std::map<int, AirShow::Group>& Groups, const Told& Now)
{
	Pick(Planes, Groups, Now);
	Vec Mid;
	int Up = 0, Before = 0;
	for (const AirShow::PlaneOut& P : Planes)
	{
		if (Out.Keys.count(P.Key) == 0) continue;
		Mid = Mid + P.At;
		++Up;
		Before += Last.count(P.Key) != 0 ? 1 : 0;
	}
	if (Up > 0) Mid = Mid * (1.0 / Up);
	// (none of those it was on a frame ago, and well out of that picture: a cut, not a sweep across empty sky. A group of
	// dive bombers is strewn over two kilometres of height, and within one group nothing cut: the air tester, 26 December
	// 2026, over the China Fleet, 1.9 km down in a second and a half with nobody in the picture)
	if (Now.bPart && !Now.bCut && Up > 0 && !Last.empty() && Before == 0 && (Mid - LastMid).Length() > OtherAways * std::max(Out.Away, 1.0)) Out.bCut = true;
	Last = Out.Keys;
	LastMid = Mid;
	return Out;
}
