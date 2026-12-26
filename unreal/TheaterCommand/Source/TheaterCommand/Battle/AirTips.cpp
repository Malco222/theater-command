#include "Battle/AirTips.h"

#include <algorithm>
#include <cmath>

namespace AirTips
{
	namespace
	{
		constexpr double Rad = 3.14159265358979323846 / 180.0, Gee = 9.81;
		double Clamp01(double X) { return X < 0.0 ? 0.0 : X > 1.0 ? 1.0 : X; }
		double Smooth(double A, double B, double X)
		{
			const double T = Clamp01((X - A) / std::max(B - A, 1e-9));
			return T * T * (3.0 - 2.0 * T);
		}
		double Mix(double A, double B, double T) { return A + (B - A) * T; }
		Vec Unit(const Vec& V, const Vec& Else)
		{
			const double L = V.Length();
			return L > 1e-9 && std::isfinite(L) ? V * (1.0 / L) : Else;
		}
	}

	void Wisps::Begin(double Cover, double DeckBase, double DeckTop)
	{
		Clear();
		Damp = Clamp01((Cover - Is.CoverDry) / std::max(Is.CoverDamp - Is.CoverDry, 1e-6));
		Base = std::min(DeckBase, DeckTop);
		Top = std::max(DeckBase, DeckTop);
	}

	void Wisps::Clear() { All.clear(); }

	double Wisps::DampAt(double Z) const
	{
		// (under the deck and in it the air is as damp as the day has it; over it, drier by the metre)
		const double Over = Smooth(Is.DeckNear, Is.DeckFar, Z - Top);
		return Mix(0.45, 1.0, Damp) * Mix(1.0, 0.35, Over);
	}

	double Wisps::FromAt(double Z) const { return Mix(Is.FromDry, Is.FromDamp, DampAt(Z)); }

	double Wisps::Shows(double Pull, double Speed, double Z) const
	{
		const double From = FromAt(Z);
		return Smooth(From, From + Is.Whole, Pull) * Smooth(Is.SlowNone, Is.SlowWhole, Speed);
	}

	Wisps::Craft& Wisps::Of(int Key)
	{
		const auto At = std::lower_bound(All.begin(), All.end(), Key, [](const Craft& C, int K) { return C.Key < K; });
		if (At != All.end() && At->Key == Key) return *At;
		Craft Fresh;
		Fresh.Key = Key;
		Fresh.Seed = static_cast<float>(std::fmod(0.618 * (Key % 997) + 0.31, 1.0));
		return *All.insert(At, Fresh);
	}

	double Wisps::PullOf(int Key) const
	{
		for (const Craft& C : All)
			if (C.Key == Key) return C.bPull ? C.Pull : 0.0;
		return 0.0;
	}

	int Wisps::Places() const
	{
		size_t Count = 0;
		for (const Craft& C : All) Count += C.P[0].size() + C.P[1].size();
		return static_cast<int>(Count);
	}

	bool Wisps::Fly(int Key, double Now, const Vec& At, double Heading, double Pitch, double Bank, double Speed)
	{
		Craft& C = Of(Key);
		const double Dt = Now - C.Seen;
		if (C.Seen >= 0.0 && std::fabs(Dt) <= 1e-6) return false; // (the clock stands)
		const double Ch = std::cos(Heading * Rad), Sh = std::sin(Heading * Rad), Cp = std::cos(Pitch * Rad), Sp = std::sin(Pitch * Rad);
		const double Cb = std::cos(Bank * Rad), Sb = std::sin(Bank * Rad);
		const Vec Ahead(Sh * Cp, Ch * Cp, Sp), Level(Ch, -Sh, 0.0), Over(-Sh * Sp, -Ch * Sp, Cp);
		const Vec Up = Over * Cb + Level * Sb, Vel = Ahead * Speed;
		if (C.Seen >= 0.0 && Dt > 0.0 && Dt <= Is.Gap)
		{
			// (what her wings carry: the way her path bends, and her weight, along her own up)
			Vec Bend = (Vel - C.Vel) * (1.0 / Dt);
			Bend.Z += Gee;
			const double Read = std::max(0.0, Bend.Dot(Up) / Gee);
			C.Pull = C.bPull ? C.Pull + (Read - C.Pull) * (1.0 - std::exp(-Dt / std::max(Is.Ease, 1e-6))) : Read;
			C.bPull = true;
			C.Along += static_cast<float>(Speed * Dt);
		}
		else
		{
			// (met, or met again past a cut: nothing is known of her pull, and nothing hangs on from before)
			C.bPull = false;
			C.Pull = 0.0;
			C.bLive = false;
			C.P[0].clear();
			C.P[1].clear();
		}
		C.Seen = Now;
		C.Vel = Vel;
		C.Shown = C.bPull ? static_cast<float>(Shows(C.Pull, Speed, At.Z)) : 0.0f;
		if (C.Shown <= 0.0f && !C.bLive) return false;
		C.At = At;
		C.Ahead = Ahead;
		C.Right = Level * Cb - Over * Sb;
		C.Up = Up;
		return true;
	}

	void Wisps::Lay(int Key, const Vec Tips[2])
	{
		Craft& C = Of(Key);
		for (int K = 0; K < 2; ++K)
		{
			std::vector<Place>& P = C.P[K];
			Place Tip;
			Tip.At = C.At + C.Ahead * Tips[K].X + C.Right * Tips[K].Y + C.Up * Tips[K].Z;
			Tip.Way = C.Ahead;
			Tip.Born = C.Seen;
			Tip.Along = C.Along;
			Tip.Strength = C.Shown;
			Tip.bFirst = !C.bLive;
			// (the last place is where the tip is, moved on with it until it has gone far enough from the one before to stay)
			if (C.bLive && P.size() >= 2 && !P.back().bFirst && (P.back().At - P[P.size() - 2].At).Length() < Is.Lay) P.back() = Tip;
			else P.push_back(Tip);
		}
		C.bLive = C.Shown > 0.0f;
	}

	void Wisps::Step(double Now)
	{
		for (Craft& C : All)
		{
			if (C.Seen < Now - 1e-6) C.bLive = false;
			for (std::vector<Place>& P : C.P)
			{
				size_t Gone = 0;
				while (Gone < P.size() && Now - P[Gone].Born > Is.Life) ++Gone;
				if (Gone > 0) P.erase(P.begin(), P.begin() + static_cast<std::ptrdiff_t>(Gone));
			}
		}
		All.erase(std::remove_if(All.begin(), All.end(), [&](const Craft& C) { return C.Seen < Now - 2.0 || C.Seen > Now + 1e-6; }), All.end());
	}

	int Wisps::Build(double Now, const AirVapour::Eye& E, std::vector<AirVapour::Corner>& Out, int Room) const
	{
		struct Near
		{
			const Craft* C;
			double Off;
		};
		std::vector<Near> Those;
		for (const Craft& C : All)
		{
			if (C.P[0].size() < 2) continue;
			const Vec To = C.P[0].back().At - E.At;
			const double Off = To.Length(), Z = To.Dot(E.Forward);
			// (out of the picture by more than its own length, or too far off to be told)
			const double Reach = (C.P[0].back().At - C.P[0].front().At).Length() + 30.0;
			if (Off - Reach > Is.FarNone || Z < -Reach) continue;
			if (std::fabs(To.Dot(E.Right)) > E.HalfAcross * std::max(Z, 0.0) + 1.6 * Reach || std::fabs(To.Dot(E.Up)) > E.HalfUp * std::max(Z, 0.0) + 1.6 * Reach) continue;
			Those.push_back({ &C, Off });
		}
		// (far to near, and where there are too many the farthest go)
		std::sort(Those.begin(), Those.end(), [](const Near& A, const Near& B) { return A.Off != B.Off ? A.Off < B.Off : A.C->Key < B.C->Key; });
		int Left = std::max(0, std::min(Room, Is.MostQuads)), Many = 0;
		size_t Last = 0;
		for (; Last < Those.size(); ++Last)
		{
			const int Asks = static_cast<int>(Those[Last].C->P[0].size() + Those[Last].C->P[1].size()) - 2;
			if (Asks > Left) break;
			Left -= Asks;
		}
		for (size_t I = Last; I-- > 0;)
		{
			const Craft& C = *Those[I].C;
			for (int K = 0; K < 2; ++K)
			{
				const std::vector<Place>& P = C.P[K];
				AirVapour::Corner Was[2];
				for (size_t J = 0; J < P.size(); ++J)
				{
					const Place& At = P[J];
					const double Age = std::max(0.0, Now - At.Born), T = Clamp01(Age / Is.Life);
					const Vec To = E.At - At.At;
					const double Off = To.Length();
					Vec Side = At.Way.Cross(To);
					const double Sin = Side.Length() / std::max(Off, 1e-9);
					Side = Unit(Side, E.Right);
					const double Wide = Mix(Is.Thin, Is.Wide, std::sqrt(T)), W = std::max(Wide, 0.0006 * Off);
					// (thinner as it spreads, and gone at its life's end; looked at along its length the eye goes through more of it)
					double Thick = Is.Ice * At.Strength * std::pow(1.0 - T, 1.5) * (Wide / W) / std::max(Sin, 0.35);
					Thick *= Smooth(Is.NearNone, Is.NearWhole, Off) * (1.0 - Smooth(Is.FarFrom, Is.FarNone, Off));
					AirVapour::Corner Now2[2];
					for (int S = 0; S < 2; ++S)
					{
						AirVapour::Corner& Q = Now2[S];
						Q.At = At.At + Side * (S == 0 ? -W : W);
						Q.Side = Side;
						Q.Way = At.Way;
						Q.U = S == 0 ? -1.0f : 1.0f;
						Q.V = At.Along * 14.0f; // (its lumps a fourteenth of a bomber's trail's)
						Q.Thick = static_cast<float>(Thick);
						Q.Old = static_cast<float>(0.5 * T);
						Q.Seed = static_cast<float>(std::fmod(C.Seed + 0.37 * K, 1.0));
					}
					if (J > 0 && !At.bFirst && (Was[0].Thick > 0.002f || Now2[0].Thick > 0.002f))
					{
						Out.push_back(Was[0]);
						Out.push_back(Was[1]);
						Out.push_back(Now2[1]);
						Out.push_back(Now2[0]);
						++Many;
					}
					Was[0] = Now2[0];
					Was[1] = Now2[1];
				}
			}
		}
		return Many;
	}
}
