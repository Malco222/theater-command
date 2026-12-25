#include "Battle/AirVapour.h"

#include <algorithm>
#include <cmath>

namespace AirVapour
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;
		double Clamp01(double X) { return X < 0.0 ? 0.0 : X > 1.0 ? 1.0 : X; }
		double Smooth(double A, double B, double X)
		{
			const double T = Clamp01((X - A) / std::max(B - A, 1e-9));
			return T * T * (3.0 - 2.0 * T);
		}
		double Mix(double A, double B, double T) { return A + (B - A) * T; }
		double Len(const Vec& V) { return std::sqrt(V.Dot(V)); }
		Vec Unit(const Vec& V, const Vec& Else)
		{
			const double L = Len(V);
			return L > 1e-9 && std::isfinite(L) ? V * (1.0 / L) : Else;
		}
		/** Still in the air, not in time: the same place of the same trail sways the same way for as long as it hangs.
		 * By: the metres between two corners laid on it. A wave shorter than a few of those is left out, softly. */
		double Drift(double X, double Seed, double By)
		{
			double Sum = 0.0;
			const auto Wave = [&](double Amp, double Long, double Turn) {
				const double Told = 1.0 - Smooth(0.16 * Long, 0.36 * Long, By);
				if (Told > 0.0) Sum += Amp * Told * std::sin(X * (2.0 * Pi / Long) + Turn * Seed);
			};
			Wave(0.6, 1370.0, 41.0);
			Wave(0.36, 530.0, 97.0);
			Wave(0.14, 240.0, 13.0);
			return Sum;
		}
		Vec Mix3(const Vec& A, const Vec& B, double T) { return A * (1.0 - T) + B * T; }
		constexpr int StrandPort = 4, StrandBoard = 5, StrandBand = 6;
	}

	void Trails::Begin(double Cover, const Vec& InWind)
	{
		Clear();
		Wind = InWind;
		Damp = Clamp01((Cover - Is.CoverDry) / std::max(Is.CoverDamp - Is.CoverDry, 1e-6));
		LifeS = Mix(Is.LifeDry, Is.LifeDamp, Damp);
	}

	void Trails::Clear()
	{
		Lines.clear();
		Out.clear();
		Raw.clear();
		Strips.clear();
		ShareNow = 1.0;
		ShareAt = -1.0;
	}

	int Trails::Places() const
	{
		size_t N = 0;
		for (const Line& L : Lines) N += L.P.size();
		return static_cast<int>(N);
	}

	void Trails::Fly(int Key, double Now, const Vec& At, double Heading, double Pitch, double Bank, double Speed, double Span,
		const Vec* Engines, int EngineCount, double Strength, bool bFighter, bool bEnRoute)
	{
		if (EngineCount <= 0 || Strength <= 0.0 || !std::isfinite(At.X + At.Y + At.Z + Heading + Pitch + Bank)) return;
		const double H = Heading * Pi / 180.0, G = Pitch * Pi / 180.0, B = Bank * Pi / 180.0;
		Place Here;
		Here.At = At;
		Here.Way = Vec(std::sin(H) * std::cos(G), std::cos(H) * std::cos(G), std::sin(G));
		const Vec Right0(std::cos(H), -std::sin(H), 0.0), Up0 = Right0.Cross(Here.Way);
		Here.Right = Right0 * std::cos(B) - Up0 * std::sin(B);
		Here.Up = Up0 * std::cos(B) + Right0 * std::sin(B);
		Here.Born = Now;
		Here.Strength = static_cast<float>(Clamp01(Strength));
		Line* L = nullptr;
		for (Line& X : Lines)
			if (X.Key == Key && X.bLive) { L = &X; break; }
		// (the clock gone back, or the aircraft somewhere else than it can have flown to: this one ends, another begins)
		if (L && (Now < L->Head.Born - 1e-6 || Len(At - L->Head.At) > 400.0 + 3.0 * std::max(Speed, 60.0) * (Now - L->Head.Born)))
		{
			L->bLive = false;
			L->Ended = std::min(Now, L->Head.Born);
			L = nullptr;
		}
		if (!L)
		{
			Lines.emplace_back();
			L = &Lines.back();
			L->Key = Key;
			L->bLive = true;
			L->bFighter = bFighter;
			L->Life = LifeS * (bFighter ? Is.LifeFighter : 1.0);
			L->Seed = static_cast<float>(std::fmod(std::fabs(std::sin(Key * 12.9898 + 4.1) * 43758.5453), 1.0));
			L->ThinnedAt = Now;
			if (bEnRoute && Speed > 1.0)
			{
				// (it came this way: a trail as long as one of its life, laid as sparsely as an old one is kept)
				const double Back = L->Life * Is.SeedFor * Speed;
				double Metres = 0.0;
				std::vector<double> Off;
				for (double Step = Is.Lay; Metres < Back; Metres += Step)
				{
					Off.push_back(Metres);
					Step = std::max(Is.Lay, Metres * 0.05);
				}
				Vec Level = Here.Way;
				Level.Z = 0.0;
				Level = Unit(Level, Here.Way);
				for (size_t K = Off.size(); K-- > 1;)
				{
					Place P = Here;
					P.At = At - Level * Off[K];
					P.Way = Level;
					P.Right = Right0;
					P.Up = Vec(0.0, 0.0, 1.0);
					P.Born = Now - Off[K] / Speed;
					P.Along = static_cast<float>(-Off[K]);
					L->P.push_back(P);
				}
			}
		}
		Here.Along = 0.0f;
		if (!L->P.empty()) Here.Along = L->P.back().Along + static_cast<float>(Len(At - (L->P.back().At + Wind * (Now - L->P.back().Born))));
		L->Head = Here;
		L->bFlown = true;
		L->Span = Span;
		L->Engines = std::min(EngineCount, 4);
		for (int K = 0; K < L->Engines; ++K) L->Engine[K] = Engines[K];
		const bool bFirst = L->P.empty();
		const double Far = bFirst ? 0.0 : Here.Along - L->P.back().Along;
		const double Turned = bFirst ? 0.0 : std::acos(std::max(-1.0, std::min(1.0, Here.Way.Dot(L->P.back().Way)))) * 180.0 / Pi;
		if (bFirst || Far >= Is.Lay || (Turned >= Is.LayTurn && Far > 8.0)) L->P.push_back(Here);
	}

	void Trails::Thin(Line& L, double Now) const
	{
		// (an old place is wanted only every so often: a place goes when its neighbours are close beside its age and the
		// line between them runs through it)
		if (L.P.size() < 6) return;
		std::vector<Place> Kept;
		Kept.reserve(L.P.size());
		Kept.push_back(L.P.front());
		for (size_t K = 1; K + 1 < L.P.size(); ++K)
		{
			const Place& P = L.P[K];
			const double Age = Now - P.Born, Room = std::max(Is.Lay * 1.6, Age * 7.0);
			const double Gap = L.P[K + 1].Along - Kept.back().Along;
			const double Straight = std::cos((6.0 + std::min(Age, 60.0) * 0.25) * Pi / 180.0); // (6 degrees, an old one 20)
			const bool bBends = P.Way.Dot(Kept.back().Way) < Straight || P.Way.Dot(L.P[K + 1].Way) < Straight;
			if (Age > 14.0 && Gap < Room && !bBends) continue;
			Kept.push_back(P);
		}
		Kept.push_back(L.P.back());
		L.P.swap(Kept);
	}

	void Trails::Step(double Now)
	{
		int Flying = 0;
		for (const Line& L : Lines) Flying += L.bFlown && !L.bFighter ? 1 : 0;
		const double Want = std::sqrt(Is.Crowd / std::max(Is.Crowd, static_cast<double>(Flying)));
		if (Flying > 0) // (none left: what hangs stays as it is)
		{
			ShareNow = ShareAt < 0.0 || Now < ShareAt ? Want : ShareNow + (Want - ShareNow) * (1.0 - std::exp(-(Now - ShareAt) / 6.0));
			ShareAt = Now;
		}
		for (Line& L : Lines)
		{
			if (L.bLive && !L.bFlown)
			{
				L.bLive = false;
				L.Ended = L.Head.Born;
				if (L.P.empty() || L.Head.Along - L.P.back().Along > 4.0) L.P.push_back(L.Head);
			}
			L.bFlown = false;
			size_t Gone = 0;
			while (Gone + 1 < L.P.size() && Now - L.P[Gone + 1].Born > L.Life) ++Gone;
			if (Gone) L.P.erase(L.P.begin(), L.P.begin() + static_cast<long>(Gone));
			while (!L.P.empty() && L.P.back().Born > Now + 1e-6) L.P.pop_back(); // (the clock gone back)
			if (Now - L.ThinnedAt > 4.0 || Now < L.ThinnedAt)
			{
				Thin(L, Now);
				L.ThinnedAt = Now;
			}
		}
		Lines.erase(std::remove_if(Lines.begin(), Lines.end(), [Now](const Line& L) {
			return !L.bLive && (L.P.size() < 2 || Now - L.P.back().Born > L.Life); }), Lines.end());
	}

	Vec Trails::Middle(const Line& L, const Place& P, double Age, int Strand) const
	{
		const double Fall = Is.Sink * Is.SinkFor * (1.0 - std::exp(-Age / Is.SinkFor)) * (L.bFighter ? 0.45 : 1.0);
		Vec At = P.At + Wind * Age - Vec(0.0, 0.0, Fall);
		const double Tip = Is.VortexOut * L.Span;
		const double Join = Smooth(Is.JoinStart, Is.JoinEnd, Age);
		double Across = 0.0, High = 0.0;
		if (Strand < 4)
		{
			// (drawn out to the tip's vortex and round it: a quarter of a turn as it goes in)
			const Vec& En = L.Engine[Strand];
			const double Roll = Smooth(Is.RollStart, Is.RollEnd, Age);
			const double Sign = En.Y > 0.0 ? 1.0 : En.Y < 0.0 ? -1.0 : 0.0;
			Across = Mix(En.Y, L.bFighter ? 0.0 : Sign * Tip, Roll);
			High = Mix(En.Z, 0.0, Roll) + (L.bFighter ? 0.0 : std::sin(Roll * Pi) * 0.06 * L.Span * (std::fabs(En.Y) > 0.2 * L.Span ? -1.0 : 1.0));
		}
		else if (Strand < StrandBand)
		{
			// (the two pull at each other in long waves, until they touch and are one: the way a pair of vortices ends)
			const double Sign = Strand == StrandBoard ? 1.0 : -1.0;
			const double Wave = std::sin(P.Along * (2.0 * Pi / 265.0) + 31.0 * L.Seed) * Smooth(Is.JoinStart, Is.JoinEnd, Age);
			Across = Sign * Tip * (1.0 - 0.75 * Join) * (1.0 - 0.55 * Wave);
			High = -0.2 * Tip * Wave;
		}
		return At + P.Right * Across + P.Up * High;
	}

	void Trails::Ribbon(const Line& L, double Now, const Eye& E, int Strand)
	{
		// Its ages: the engines' lines, the pair, the band, each fading into the next where they have come together.
		const bool bOne = L.bFighter || L.Engines <= 1;
		double From = 0.0, To = L.Life;
		// (its engines' own lines are told apart within some two kilometres: past that the wing's one line starts at the gap)
		const double Fine = bOne ? 1.0 : 1.0 - Smooth(Is.FineTo * 0.7, Is.FineTo, Len(L.Head.At - E.At));
		if (Strand < 4 && Fine <= 0.0) return;
		if (Strand < 4) To = std::min(To, bOne ? L.Life : Is.RollEnd + 2.0);
		else if (Strand < StrandBand) { From = Fine < 1.0 ? 0.0 : Is.RollEnd - 2.0; To = std::min(To, Is.JoinEnd + 4.0); }
		else From = Is.JoinStart;
		// (no two engines run alike: each line starts a little nearer or farther behind it, and has more or less in it, so that
		// a raid's trails are not ruled with one pen)
		const double Own = std::fmod(L.Seed * 7.31 + 0.377 * Strand, 1.0), Gap = Is.Gap * (0.8 + 0.7 * Own), Full = 0.8 + 0.35 * std::fmod(Own * 5.7, 1.0);
		// (and it ends as it began, thinning out, the longer the air has had its end: never cut off with a knife)
		const double Fill = Is.GapFill + (L.bLive ? 0.0 : 9.0 * std::clamp(Now - L.Ended, 0.0, 20.0));
		struct Knot { Vec At, Way, Right, Up; double Age, Along, Wide, Thick; };
		static thread_local std::vector<Knot> K;
		K.clear();
		const auto Add = [&](const Place& P) {
			const double Age = std::max(0.0, Now - P.Born);
			if (Age < From - 1e-9 || Age > To + 1e-9) return;
			Knot N;
			N.At = Middle(L, P, Age, Strand);
			N.Way = P.Way;
			N.Right = P.Right;
			N.Up = P.Up;
			N.Age = Age;
			N.Along = P.Along;
			const double Spread = std::sqrt(Clamp01((Age - Is.JoinEnd) / std::max(Is.LifeDamp - Is.JoinEnd, 1.0)));
			double Thick = 1.0;
			if (Strand < 4)
			{
				N.Wide = Mix(Is.Thin, bOne ? 0.62 * Is.Rolled : 0.62 * Is.Rolled, std::pow(Clamp01(Age / Is.RollEnd), 0.6));
				if (bOne) N.Wide = Mix(N.Wide, 0.28 * Is.BandOld, std::sqrt(Clamp01((Age - Is.RollEnd) / Is.LifeDamp)));
				Thick = Mix(1.2, 0.55, Clamp01(Age / Is.RollEnd));
				if (!bOne) Thick *= Fine * (1.0 - Smooth(Is.RollEnd - 1.5, To, Age));
				else Thick *= std::pow(std::max(1.0, N.Wide / (0.62 * Is.Rolled)), -0.75);
			}
			else if (Strand < StrandBand)
			{
				N.Wide = Mix(Is.Rolled, 2.1 * Is.Rolled, Clamp01((Age - Is.RollEnd) / (Is.JoinEnd - Is.RollEnd))) * Mix(0.35, 1.0, std::sqrt(Clamp01(Age / Is.RollEnd)));
				Thick = 0.62 * Mix(1.0, Smooth(Is.RollEnd - 2.0, Is.RollEnd + 1.0, Age), Fine) * (1.0 - Smooth(0.4 * (Is.JoinStart + Is.JoinEnd), To, Age));
			}
			else
			{
				N.Wide = Mix(Is.Band, Is.BandOld, Spread) * Mix(0.55, 1.0, Smooth(Is.JoinStart, Is.JoinEnd, Age));
				Thick = 0.75 * Smooth(Is.JoinStart, Is.JoinEnd, Age) * std::pow(N.Wide / Is.Band, -0.6);
			}
			// (no trail for a wing's length or two behind the engine, then quickly whole; and gone at its life's end)
			const double Behind = L.Head.Along - P.Along;
			Thick *= Smooth(Gap, Gap + Fill, Behind);
			Thick *= 1.0 - Smooth(Is.Ends * L.Life, L.Life, Age);
			N.Thick = Thick * Full * P.Strength * (L.bFighter ? Is.IceFighter : Is.Ice * ShareNow);
			K.push_back(N);
		};
		// (only the places of these ages, and one to either side of them: the line runs old to new)
		const size_t Count = L.P.size();
		const auto Older = [&](double Age) {
			return static_cast<size_t>(std::partition_point(L.P.begin(), L.P.end(), [&](const Place& P) { return Now - P.Born > Age; }) - L.P.begin());
		};
		const size_t First = Older(To), Last = std::min(Count, Older(From) + 1);
		for (size_t I = First > 0 ? First - 1 : 0; I < Last; ++I)
		{
			Add(L.P[I]);
			// (a stage of its life begins or ends between two places: a knot there, so that it ends where it ends)
			if (I + 1 <= Count && (I + 1 < Count || L.bLive))
			{
				const Place& A = L.P[I];
				const Place& B = I + 1 < Count ? L.P[I + 1] : L.Head;
				double Cuts[8];
				int N = 0;
				const double Aa = Now - A.Born, Ab = Now - B.Born;
				const auto Cut = [&](double Age) { if (Age < Aa - 0.05 && Age > Ab + 0.05 && N < 8) Cuts[N++] = Age; };
				Cut(To);
				Cut(From);
				if (Strand < 4)
				{
					Cut(Is.RollEnd * 0.55);
					Cut(Is.RollStart);
				}
				if (Strand < 4 || !L.bLive)
				{
					const double Pace = std::max(1.0, (B.Along - A.Along) / std::max(Aa - Ab, 1e-6));
					Cut(Ab + (Gap - (L.Head.Along - B.Along)) / Pace);
					Cut(Ab + (Gap + Fill - (L.Head.Along - B.Along)) / Pace);
				}
				for (int C = 1; C < N; ++C) // (oldest first)
					for (int D = C; D > 0 && Cuts[D] > Cuts[D - 1]; --D) std::swap(Cuts[D], Cuts[D - 1]);
				for (int C = 0; C < N; ++C)
				{
					const double T = (Aa - Cuts[C]) / std::max(Aa - Ab, 1e-9), S = 1.0 - T;
					Place P = B;
					// (Hermite between the two, along the ways it was flown, in the air's own frame)
					const Vec Pa = A.At, Pb = B.At;
					const double Long = Len(Pb - Pa);
					P.At = Pa * (S * S * (1.0 + 2.0 * T)) + Pb * (T * T * (1.0 + 2.0 * S)) + (A.Way * (T * S * S) - B.Way * (T * T * S)) * Long;
					P.Way = Unit(A.Way * S + B.Way * T, B.Way);
					P.Right = Unit(A.Right * S + B.Right * T, B.Right);
					P.Up = Unit(A.Up * S + B.Up * T, B.Up);
					P.Born = A.Born + (B.Born - A.Born) * T;
					P.Along = static_cast<float>(Mix(A.Along, B.Along, T));
					P.Strength = static_cast<float>(Mix(A.Strength, B.Strength, T));
					Add(P);
				}
			}
		}
		if (L.bLive && Now - L.Head.Born < 0.5) Add(L.Head);
		if (K.size() < 2) return;
		// (places a few dots apart in the picture are one place in it; an end, and where it starts or stops, stays)
		{
			size_t Kept = 1;
			for (size_t I = 1; I + 1 < K.size(); ++I)
			{
				const double Off = std::max(Len(K[I].At - E.At), 1.0);
				const bool bEdge = (K[I].Thick <= 0.002) != (K[Kept - 1].Thick <= 0.002) || (K[I].Thick <= 0.002) != (K[I + 1].Thick <= 0.002);
				if (!bEdge && Len(K[I].At - K[Kept - 1].At) < Off * Is.Coarse) continue;
				K[Kept++] = K[I];
			}
			K[Kept++] = K.back();
			K.resize(Kept);
		}
		// (its way at a place is its neighbours' too once the air has moved it: no corner where two stretches meet)
		{
			static thread_local std::vector<Vec> Ways;
			Ways.assign(K.size(), Vec());
			for (size_t I = 0; I < K.size(); ++I)
			{
				Ways[I] = K[I].Way;
				if (I == 0 || I + 1 >= K.size()) continue;
				const Vec In = K[I].At - K[I - 1].At, On = K[I + 1].At - K[I].At;
				const double Di = std::max(Len(In), 1e-6), Do = std::max(Len(On), 1e-6);
				const Vec Through = Unit(In * (Do / Di) + On * (Di / Do), K[I].Way);
				Ways[I] = Unit(Mix3(K[I].Way, Through, Smooth(3.0, 9.0, K[I].Age)), K[I].Way);
			}
			for (size_t I = 0; I < K.size(); ++I) K[I].Way = Ways[I];
		}

		// (a thin line's lumps are as much smaller as it is: the sheet run along it faster)
		const double Grain = Strand < 4 ? (bOne ? 2.2 : 5.0) : Strand < StrandBand ? 3.0 : 1.0;
		const double Fade0 = Is.Beyond * 0.7;
		Strip S;
		S.First = static_cast<int>(Raw.size());
		double Nearest = 1e18;
		// (the two corners of one place on it, U -1 and 1)
		const auto Put = [&](const Vec& At, const Vec& Way, double Age, double Along, double Wide, double Thick, Corner Two[2]) {
			const Vec To2 = E.At - At;
			const double Off = Len(To2);
			Vec Side = Way.Cross(To2);
			const double Sin = Len(Side) / std::max(Off * Len(Way), 1e-9);
			Side = Unit(Side, E.Right);
			// (looked at along its length the eye goes through more of it, up to what it is made of there)
			const double Deep = 1.0 / std::max(Sin, 0.3);
			// (never thinner than most of a dot, at the same ice)
			const double Dot = 0.0006 * Off, W = std::max(Wide, Dot);
			const double T = Thick * Deep * (Wide / W) * Smooth(Is.NearNone + 0.4 * Wide, Is.NearWhole + 1.2 * Wide, Off) * (1.0 - Smooth(Fade0, Is.Beyond, Off));
			Corner C;
			C.Side = Side;
			C.Way = Way;
			C.V = static_cast<float>(Along * Grain);
			C.Thick = static_cast<float>(T);
			C.Old = static_cast<float>(Clamp01(Age / Is.LifeDamp * 1.6));
			C.Seed = static_cast<float>(std::fmod(L.Seed + 0.137 * Strand, 1.0));
			C.U = -1.0f;
			C.At = At - Side * W;
			Two[0] = C;
			C.U = 1.0f;
			C.At = At + Side * W;
			Two[1] = C;
			Nearest = std::min(Nearest, Off);
		};
		for (size_t I = 0; I + 1 < K.size(); ++I)
		{
			const Knot &A = K[I], &B = K[I + 1];
			const Vec Run = B.At - A.At;
			const double Long = Len(Run);
			if (!(Long > 0.01) || (A.Thick <= 0.002 && B.Thick <= 0.002)) continue;
			// (wholly behind the eye, or outside the picture by more than its own size: not laid)
			const Vec Mid = (A.At + B.At) * 0.5 - E.At;
			const double Reach = 0.5 * Long + std::max(A.Wide, B.Wide), Z = Mid.Dot(E.Forward);
			if (Z < -Reach || Len(Mid) - Reach > Is.Beyond) continue;
			if (std::fabs(Mid.Dot(E.Right)) > E.HalfAcross * std::max(Z, 0.0) + Reach * 1.6 || std::fabs(Mid.Dot(E.Up)) > E.HalfUp * std::max(Z, 0.0) + Reach * 1.6) continue;
			const Vec RunWay = Run * (1.0 / Long);
			const Vec Wa = A.Way.Dot(RunWay) > 0.5 ? A.Way : RunWay, Wb = B.Way.Dot(RunWay) > 0.5 ? B.Way : RunWay;
			// (cut finer where it is near the eye, and where it bends)
			const double Off = std::max(Len(Mid) - 0.5 * Long, 12.0);
			const double Bend = std::acos(std::max(-1.0, std::min(1.0, Wa.Dot(Wb))));
			// (as many as keep it within a dot or so of its curve)
			const double By = std::max(55.0, 0.045 * Off); // (the metres between two corners where the air has moved it)
			const double Moved = std::max(A.Age, B.Age) > 8.0 ? Long / By : 0.0;
			const int Cuts = std::max(1, std::min(24, static_cast<int>(std::ceil(std::max(std::max(Long / (1.1 * Off), Moved), std::sqrt(Bend * Long * 180.0 / Off))))));
			const auto At = [&](double T) {
				const double S1 = 1.0 - T;
				const Vec Flown = A.At * (S1 * S1 * (1.0 + 2.0 * T)) + B.At * (T * T * (1.0 + 2.0 * S1)) + (Wa * (T * S1 * S1) - Wb * (T * T * S1)) * Long;
				const double Age = Mix(A.Age, B.Age, T);
				if (Age <= 6.0) return Flown;
				// (the air's slow stir, by the place along it and its age alone: the same however few places are kept)
				const double Along = Mix(A.Along, B.Along, T), Sway = Is.Sway * std::sqrt(std::min(1.0, Age / Is.SwayBy)) * Smooth(6.0, 40.0, Age);
				return Flown + Mix3(A.Right, B.Right, T) * (Sway * Drift(Along, L.Seed, By)) + Mix3(A.Up, B.Up, T) * (0.6 * Sway * Drift(Along + 1700.0, 1.0 - L.Seed, By));
			};
			const auto Lay = [&](double T, Corner Two[2]) {
				const double D = std::max(0.02, std::min(0.25, 0.3 * By / Long));
				const Vec Way = Unit(At(std::min(1.0, T + D)) - At(std::max(0.0, T - D)), RunWay);
				Put(At(T), Way, Mix(A.Age, B.Age, T), Mix(A.Along, B.Along, T), Mix(A.Wide, B.Wide, T), Mix(A.Thick, B.Thick, T), Two);
			};
			Corner Old[2], New[2];
			Lay(0.0, Old);
			for (int C = 0; C < Cuts; ++C)
			{
				Lay(static_cast<double>(C + 1) / Cuts, New);
				Raw.push_back(Old[0]);
				Raw.push_back(Old[1]);
				Raw.push_back(New[1]);
				Raw.push_back(New[0]);
				Old[0] = New[0];
				Old[1] = New[1];
				++S.Quads;
			}
		}
		if (S.Quads <= 0) return;
		// (laid by the middle of what it shows, the far strands first)
		Vec Sum;
		for (int I = S.First; I < S.First + S.Quads * 4; ++I) Sum = Sum + Raw[static_cast<size_t>(I)].At;
		S.Deep = 0.5 * Nearest + 0.5 * Len(Sum * (1.0 / (S.Quads * 4)) - E.At);
		Strips.push_back(S);
	}

	bool Trails::Outside(const Line& L, double Now, const Eye& E) const
	{
		if (L.P.size() < 3) return false;
		Vec Low = L.Head.At, High = L.Head.At;
		const size_t Step = std::max<size_t>(1, L.P.size() / 24);
		double Most = 0.0;
		Vec Was = L.P.front().At;
		for (size_t I = 0;; I = std::min(I + Step, L.P.size() - 1))
		{
			const Vec At = L.P[I].At + Wind * (Now - L.P[I].Born);
			Low = Vec(std::min(Low.X, At.X), std::min(Low.Y, At.Y), std::min(Low.Z, At.Z));
			High = Vec(std::max(High.X, At.X), std::max(High.Y, At.Y), std::max(High.Z, At.Z));
			Most = std::max(Most, Len(L.P[I].At - Was));
			Was = L.P[I].At;
			if (I + 1 >= L.P.size()) break;
		}
		const Vec Mid = (Low + High) * 0.5 - E.At, Half = (High - Low) * 0.5;
		const double Room = 0.5 * Most + 250.0;
		const auto Past = [&](const Vec& Plane) { // (wholly on the far side of a side of the picture)
			return Mid.Dot(Plane) + std::fabs(Half.X * Plane.X) + std::fabs(Half.Y * Plane.Y) + std::fabs(Half.Z * Plane.Z) + Room * Len(Plane) < 0.0;
		};
		return Past(E.Forward) || Past(E.Forward * E.HalfAcross + E.Right) || Past(E.Forward * E.HalfAcross - E.Right)
			|| Past(E.Forward * E.HalfUp + E.Up) || Past(E.Forward * E.HalfUp - E.Up);
	}

	int Trails::Build(double Now, const Eye& E)
	{
		Raw.clear();
		Strips.clear();
		for (const Line& L : Lines)
		{
			if (L.P.empty()) continue;
			// (a trail the whole of which is out of the picture costs its box alone)
			if (Outside(L, Now, E)) continue;
			if (L.bFighter || L.Engines <= 1) { Ribbon(L, Now, E, 0); continue; }
			for (int K = 0; K < L.Engines; ++K) Ribbon(L, Now, E, K);
			bool bPort = false, bBoard = false;
			for (int K = 0; K < L.Engines; ++K) (L.Engine[K].Y < 0.0 ? bPort : bBoard) = true;
			if (bPort) Ribbon(L, Now, E, StrandPort);
			if (bBoard) Ribbon(L, Now, E, StrandBoard);
			Ribbon(L, Now, E, StrandBand);
		}
		std::sort(Strips.begin(), Strips.end(), [](const Strip& A, const Strip& B) { return A.Deep != B.Deep ? A.Deep > B.Deep : A.First < B.First; });
		int All = 0;
		for (const Strip& S : Strips) All += S.Quads;
		Out.clear();
		Out.reserve(static_cast<size_t>(std::min(All, Is.MostQuads)) * 4);
		int Skip = std::max(0, All - Is.MostQuads); // (too many: the farthest go)
		for (const Strip& S : Strips)
		{
			const int Drop = std::min(Skip, S.Quads);
			Skip -= Drop;
			Out.insert(Out.end(), Raw.begin() + S.First + Drop * 4, Raw.begin() + S.First + S.Quads * 4);
		}
		return static_cast<int>(Out.size() / 4);
	}

	// The sheet: billows (the crowns of round lumps, five sizes) with fine threads drawn out along the trail beside them.
	namespace
	{
		double Hashed(int X, int Y, int Salt)
		{
			uint32_t H = static_cast<uint32_t>(X) * 374761393u + static_cast<uint32_t>(Y) * 668265263u + static_cast<uint32_t>(Salt) * 2246822519u;
			H = (H ^ (H >> 13)) * 1274126177u;
			H ^= H >> 16;
			return H / 4294967296.0;
		}
		/** Smooth noise over a floor of Wx by Wy cells that runs on without a seam. */
		double Noise(double X, double Y, int Wx, int Wy, int Salt)
		{
			const double Fx = std::floor(X), Fy = std::floor(Y);
			const auto At = [&](int Dx, int Dy) {
				const int Cx = ((static_cast<int>(Fx) + Dx) % Wx + Wx) % Wx, Cy = ((static_cast<int>(Fy) + Dy) % Wy + Wy) % Wy;
				return Hashed(Cx, Cy, Salt);
			};
			double Tx = X - Fx, Ty = Y - Fy;
			Tx = Tx * Tx * (3.0 - 2.0 * Tx);
			Ty = Ty * Ty * (3.0 - 2.0 * Ty);
			return Mix(Mix(At(0, 0), At(1, 0), Tx), Mix(At(0, 1), At(1, 1), Tx), Ty);
		}
		/** The crowns of round lumps, one to a cell, highest in their middles. */
		double Billow(double X, double Y, int Wx, int Wy, int Salt)
		{
			const int Cx = static_cast<int>(std::floor(X)), Cy = static_cast<int>(std::floor(Y));
			double Best = 9.0;
			for (int Dy = -1; Dy <= 1; ++Dy)
				for (int Dx = -1; Dx <= 1; ++Dx)
				{
					const int Qx = ((Cx + Dx) % Wx + Wx) % Wx, Qy = ((Cy + Dy) % Wy + Wy) % Wy;
					const double Ox = Cx + Dx + Hashed(Qx, Qy, Salt) - X, Oy = Cy + Dy + Hashed(Qx, Qy, Salt + 57) - Y;
					Best = std::min(Best, Ox * Ox + Oy * Oy);
				}
			return std::sqrt(std::max(0.0, 1.0 - Best * 0.8));
		}
	}

	void MakeSheet(std::vector<uint8_t>& Rgba)
	{
		const int W = SheetWide, H = SheetLong;
		std::vector<float> Lump(static_cast<size_t>(W) * H), Thread(static_cast<size_t>(W) * H);
		// (a cell of the first size is 1/4 of the sheet across and 1/12 of its length: lumps half as long again as wide)
		double Low = 9.0, High = -9.0;
		for (int Y = 0; Y < H; ++Y)
			for (int X = 0; X < W; ++X)
			{
				const double U = (X + 0.5) / W, V = (Y + 0.5) / H;
				// (pushed about by a slow noise first, so that no row of cells shows)
				const double Pu = U + 0.16 * (Noise(U * 4, V * 12, 4, 12, 3) - 0.5) + 0.05 * (Noise(U * 13, V * 41, 13, 41, 7) - 0.5) + 0.02 * (Noise(U * 37, V * 120, 37, 120, 9) - 0.5);
				const double Pv = V + 0.05 * (Noise(U * 4, V * 12, 4, 12, 5) - 0.5) + 0.016 * (Noise(U * 13, V * 41, 13, 41, 8) - 0.5) + 0.006 * (Noise(U * 37, V * 120, 37, 120, 10) - 0.5);
				double Sum = 0.0, Amp = 1.0, All = 0.0;
				int Nx = 4, Ny = 14;
				for (int O = 0; O < 5; ++O)
				{
					Sum += Amp * Billow(Pu * Nx + 16.0, Pv * Ny + 64.0, Nx, Ny, 11 + O * 7);
					All += Amp;
					Amp *= 0.55;
					Nx *= 2;
					Ny *= 2;
				}
				Sum = Sum / All * (0.62 + 0.76 * Noise(U * 3, V * 7, 3, 7, 71));
				Lump[static_cast<size_t>(Y) * W + X] = static_cast<float>(Sum);
				Low = std::min(Low, Sum);
				High = std::max(High, Sum);
				Thread[static_cast<size_t>(Y) * W + X] = static_cast<float>(0.6 * Noise(Pu * 32, Pv * 24, 32, 24, 91) + 0.4 * Noise(Pu * 64, Pv * 64, 64, 64, 93));
			}
		const double Per = 1.0 / std::max(High - Low, 1e-6);
		Rgba.resize(static_cast<size_t>(W) * H * 4);
		const auto L = [&](int X, int Y) { return (Lump[static_cast<size_t>((Y + H) % H) * W + (X + W) % W] - Low) * Per; };
		for (int Y = 0; Y < H; ++Y)
			for (int X = 0; X < W; ++X)
			{
				uint8_t* Q = &Rgba[(static_cast<size_t>(Y) * W + X) * 4];
				const auto Byte = [](double V) { return static_cast<uint8_t>(std::lround(255.0 * Clamp01(V))); };
				Q[0] = Byte(L(X, Y));
				Q[1] = Byte(Thread[static_cast<size_t>(Y) * W + X]);
				// (they lean away from their crowns: down the slope of the lumps)
				Q[2] = Byte(0.5 - 5.0 * (L(X + 2, Y) - L(X - 2, Y)) * 0.5);
				Q[3] = Byte(0.5 - 5.0 * (L(X, Y + 2) - L(X, Y - 2)) * 0.5);
			}
	}

	namespace
	{
		double AlongSheet(const Corner& C) { return C.V / SheetMetres + 7.31 * C.Seed; }
	}
	double BaseOf(const Corner& Older) { return std::floor(AlongSheet(Older) + 0.5); }

	void Numbers(const Corner& C, double Base, const Vec& EyeAt, const Vec& Sun, float Out[8])
	{
		const Vec Off = EyeAt - C.At, Way = Unit(C.Way, Vec(0.0, 1.0, 0.0));
		const Vec ToEye = Unit(Off, Vec(0.0, 0.0, 1.0)), Toward = Unit(Off - Way * Off.Dot(Way), ToEye);
		Out[0] = C.U;
		Out[1] = static_cast<float>(AlongSheet(C) - Base);
		Out[2] = C.Thick;
		Out[3] = C.Old;
		Out[4] = static_cast<float>(C.Side.Dot(Sun));
		// (half its round side, half the ends of its lumps, which are what the eye sees of a trail looked at along its length:
		// by the side alone such a one was a dark slab with the sun behind the eye, by the lumps alone a far one had none)
		Out[5] = static_cast<float>(0.5 * (Toward.Dot(Sun) + ToEye.Dot(Sun)));
		Out[6] = static_cast<float>(Way.Dot(Sun));
		// (ice throws most of its light on the way it was going: looked at toward the sun a trail burns white)
		const double Ahead = std::max(0.0, -ToEye.Dot(Sun));
		Out[7] = static_cast<float>(0.55 * std::pow(Ahead, 5.0) + 1.1 * std::pow(Ahead, 40.0));
	}
}
