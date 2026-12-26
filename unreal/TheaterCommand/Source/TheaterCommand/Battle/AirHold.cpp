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
		for (const AirShow::PlaneOut* A : In)
		{
			int Near = 0;
			const double Box = BoxOf(*A);
			for (const AirShow::PlaneOut* B : In) Near += Far2(*A, *B) <= Box * Box ? 1 : 0;
			if (Near > Most) { Most = Near; Middle = A; }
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
		if (Most < BoxLeast) continue;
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

void AirHold::Part(std::vector<const AirShow::PlaneOut*>& In)
{
	// (those within reach of one another by way of others between them are one part)
	std::vector<size_t> Of(In.size());
	for (size_t I = 0; I < In.size(); ++I) Of[I] = I;
	for (size_t I = 0; I < In.size(); ++I)
	{
		const bool bWas = Kept.count(In[I]->Key) != 0;
		for (size_t J = 0; J < I; ++J)
		{
			const double Near = std::max(PartM, PartSpans * std::max(SpanOf(*In[I]), SpanOf(*In[J]))) * (bWas && Kept.count(In[J]->Key) != 0 ? PartLoose : 1.0);
			const size_t Mine = Of[I], Its = Of[J];
			if (Mine != Its && Far2(*In[I], *In[J]) <= Near * Near) std::replace(Of.begin(), Of.end(), Mine, Its);
		}
	}
	std::map<size_t, std::pair<double, int>> Parts; // (what each is worth, how many are in it)
	for (size_t I = 0; I < In.size(); ++I)
	{
		auto& One = Parts[Of[I]];
		One.first += Kept.count(In[I]->Key) != 0 ? PartMore : 1.0;
		++One.second;
	}
	size_t Top = 0;
	double Most = 0.0;
	for (const auto& [Which, One] : Parts)
	{
		if (One.first > Most && One.second >= BoxLeast) { Most = One.first; Top = Which; }
	}
	if (Most > 0.0)
	{
		size_t N = 0;
		for (size_t I = 0; I < In.size(); ++I)
		{
			if (Of[I] == Top) In[N++] = In[I];
		}
		In.resize(N);
	}
}

const AirHold::Aim& AirHold::Step(const std::vector<AirShow::PlaneOut>& Planes, const std::map<int, AirShow::Group>& Groups, const Told& Now)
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
		const bool bThin = !bOwn && Held.Plane >= 0 && Here.Worth <= Duel;
		bGo = BetterFor >= (bOwn ? OwnBetterS : BetterS) && HeldFor >= (bOwn ? OwnHeldS : bThin ? BetterS : HeldS) && Now.QuietFor >= QuietS;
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
	else Held = Here;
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
	if (Now.bPart && Held.Plane < 0 && !In.empty())
	{
		if (Now.bCut || Out.bCut) Kept.clear();
		Part(In);
		Out.Keys.clear();
		for (const AirShow::PlaneOut* P : In) Out.Keys.insert(P->Key);
		Kept = Out.Keys;
	}
	else Kept.clear();
	if (!In.empty()) Out.Away = Fit(In, Now);
	return Out;
}
