#include "Battle/SeaNightClock.h"

#include <algorithm>
#include <cmath>

namespace SeaNight
{
	Word ReadWord(const Json& View)
	{
		Word W;
		const Json& C = View["convoy"];
		if (!C.IsObject() || !C["at"].IsObject()) return W;
		W.bIs = true;
		const std::string Goes = C["pace"]["tempo"].Str("");
		W.Goes = Goes == "scene" ? Tempo::Scene : Goes == "run" ? Tempo::Run : Goes == "tense" ? Tempo::Tense : Tempo::Quiet;
		W.X = C["at"]["x"].Num();
		W.Y = C["at"]["y"].Num();
		W.HalfW = C["at"]["halfW"].Num();
		W.HalfL = C["at"]["halfL"].Num();
		W.Speed = C["at"]["speed"].Num();
		W.Dark = C["dark"]["words"].Str("");
		W.bDone = C["end"].IsString() && C["end"].Text != "run";
		return W;
	}

	namespace
	{
		/** What he would watch, of what the rules tell (their own list, sim.ts SCENE_FOR: the clock's slowing starts with it). */
		bool Watched(const SeaShow::Event& E)
		{
			static const char* const Kinds[] = { "sea:torpedo", "sea:torpedoHit", "sea:sunk", "sea:depthChargeHit", "sea:gun", "sea:surrender", "sea:starshell", "sea:scopeSeen" };
			for (const char* K : Kinds)
				if (E.What == K) return true;
			return E.What == "sea:depthCharge" || (E.What == "sea:dive" && E.Why == "forced");
		}
	}

	void Clock::Begin(double InT, const Word& First)
	{
		*this = Clock();
		T = Last = InT;
		Is = First;
		Look L;
		L.T = InT;
		L.Goes = First.Goes;
		L.X = First.X;
		L.Y = First.Y;
		Looks.push_back(L);
		bStep = First.Goes >= Tempo::Run;
	}

	void Clock::Told(double At, const Word& Now, const std::vector<SeaShow::Event>& Events)
	{
		Is = Now;
		Look L;
		L.T = At;
		L.Goes = Now.Goes;
		L.X = Now.X;
		L.Y = Now.Y;
		for (const SeaShow::Event& E : Events)
		{
			if (E.What == "sea:torpedo" && L.Fired < 0.0) L.Fired = E.T;
			// (only where the clock has slowed for it: a salvo of a boat his side has not found is not told him, nor is every
			// pattern of a long hunt something to stop for)
			if (Now.Goes == Tempo::Scene && Watched(E) && L.Watch < 0.0) L.Watch = E.T;
		}
		if (At <= Last + 1e-9)
		{
			// (the same moment told again: what is new of it stands with the last)
			if (!Looks.empty())
			{
				Look& Had = Looks.back();
				Had.Goes = L.Goes;
				if (Had.Watch < 0.0) Had.Watch = L.Watch;
				if (Had.Fired < 0.0) Had.Fired = L.Fired;
			}
			return;
		}
		Last = At;
		Looks.push_back(L);
	}

	void Clock::Frame(double RealSeconds, double HisPace)
	{
		Real = std::isfinite(RealSeconds) ? std::clamp(RealSeconds, 0.0, 0.1) : 0.0;
		His = std::isfinite(HisPace) ? std::clamp(HisPace, 0.0, 8.0) : 0.0;
		bLeapt = false;
		bAsked = false;
		Since += Real;
	}

	double Clock::Due() const
	{
		for (size_t K = 0; K < Looks.size(); ++K)
		{
			const Look& L = Looks[K];
			if (L.T <= T || L.Goes < Tempo::Run) continue;
			double At = L.Watch >= 0.0 ? L.Watch : K > 0 ? std::max(Looks[K - 1].T, L.T - Stride) : L.T;
			// (torpedoes nobody saw leave, and here they are: from where they were fired)
			for (size_t Back = 0; Back <= K; ++Back)
			{
				if (Looks[Back].Fired > T && Looks[Back].Fired >= At - Launched && Looks[Back].Fired < At)
				{
					At = Looks[Back].Fired;
					break;
				}
			}
			return std::max(T, At - Before);
		}
		return -1.0;
	}

	double Clock::PaceHere() const
	{
		for (const Look& L : Looks)
		{
			if (L.T < T - 1e-9 || L.Goes != Tempo::Scene) continue;
			const double From = (L.Watch >= 0.0 ? std::min(L.Watch, L.T) : L.T - Stride) - Before;
			if (T >= From) return 1.0;
			break;
		}
		for (const Look& L : Looks)
			if (L.Fired >= 0.0 && T >= L.Fired - Before && T <= L.Fired + Before) return 1.0; // (a salvo leaves its tubes in real time, whoever knew of it)
		return Runs;
	}

	Clock::Question Clock::Next()
	{
		Question Q;
		if (Is.bDone)
		{
			// (their count for the card goes on by their being asked)
			if (bAsked) return Q;
			bAsked = true;
			Q.Seconds = 1e-9;
			return Q;
		}
		if (!bStep)
		{
			// The empty hours: the rules go on at the night's own pace (0: held, and still asked now and then, for their own count).
			if (Due() >= 0.0 || bAsked || Since < Often) return Q;
			bAsked = true;
			Q.Seconds = Since * His;
			Q.bInStep = false;
			Since = 0.0;
			if (Q.Seconds <= 0.0) Q.Seconds = 1e-9;
			return Q;
		}
		if (His <= 0.0)
		{
			if (bAsked || Since < 0.25) return Q;
			bAsked = true;
			Since = 0.0;
			Q.Seconds = 1e-9;
			Q.bInStep = true;
			return Q;
		}
		if (Last - T >= Ahead + Real * His * PaceHere()) return Q;
		Q.Seconds = Stride;
		Q.bInStep = true;
		return Q;
	}

	double Clock::Show(double Holds, bool bOver)
	{
		Pace = His > 0.0 ? 1.0 : 0.0;
		if (His <= 0.0) return T;
		const double Was = T;
		if (!bStep)
		{
			const double To = Due();
			ShotFor += Real;
			if (To >= 0.0 && (To - T <= LeapLeast || (ShotFor >= ShotLeast && Holds <= 0.0)))
			{
				bStep = true;
				if (To - T > LeapLeast)
				{
					T = To;
					bLeapt = true;
				}
			}
			else if (To >= 0.0) T += Real; // (it waits for this shot: the rules are asked nothing more meanwhile)
			else
			{
				if (Holds > 0.0) ShotFor = std::min(ShotFor, Shot - 0.5);
				if ((ShotFor >= Shot || bOver) && Last - T > LeapLeast)
				{
					// (to the present: a little short of the last the rules have told, so there is somewhere to go)
					T = std::max(T, Last - Stride);
					bLeapt = true;
					ShotFor = 0.0;
				}
				else T += Real;
			}
		}
		if (bStep && !bLeapt)
		{
			Pace = His * PaceHere();
			if (Holds > 0.0) Pace = std::min(Pace, Holds);
			double To = T + Real * Pace;
			if (Pace > His + 1e-9)
			{
				// (never run past the moment it slows for)
				const double Upto = Due();
				if (Upto > T) To = std::min(To, std::max(T + Real, Upto));
			}
			T = To;
		}
		T = std::max(Was, std::min(T, Last));
		for (const Look& L : Looks)
			if (L.T <= T + 1e-9 && L.Goes >= Tempo::Run) LastSlow = std::max(LastSlow, L.T);
		while (Looks.size() > 1 && Looks[1].T <= T) Looks.pop_front();
		if (bStep && !bLeapt && Holds <= 0.0 && T > LastSlow + After && Due() < 0.0)
		{
			// (nothing more of it: back to the hours, the shot that stands left soon)
			bStep = false;
			ShotFor = 0.5 * Shot;
			Since = 0.0;
		}
		return T;
	}

	void Clock::Middle(double At, double& X, double& Y) const
	{
		X = Is.X;
		Y = Is.Y;
		for (size_t K = 0; K < Looks.size(); ++K)
		{
			if (Looks[K].T < At && K + 1 < Looks.size()) continue;
			const Look& B = Looks[K];
			const Look& A = K > 0 ? Looks[K - 1] : B;
			const double F = B.T > A.T ? std::clamp((At - A.T) / (B.T - A.T), 0.0, 1.0) : 1.0;
			X = A.X + (B.X - A.X) * F;
			Y = A.Y + (B.Y - A.Y) * F;
			return;
		}
	}
}
