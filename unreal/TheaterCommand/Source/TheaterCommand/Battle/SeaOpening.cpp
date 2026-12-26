#include "Battle/SeaOpening.h"

#include <algorithm>
#include <cmath>

namespace SeaOpening
{
	using SeaDirector::Aboard;
	using SeaLiveEye::Shot;

	namespace
	{
		constexpr double Pi = 3.14159265358979323846, Rad = Pi / 180.0;
		constexpr int Parts = static_cast<int>(Part::Count);

		/** So long each picture has stood when the next is looked for: at the first the gong has rung by then, and who goes where is
		 * settled; and the moments looked at (seconds apart). */
		constexpr double Seeks[Parts] = { 2.0, 1.0, 0.0, 0.0 };
		constexpr double Every = 0.25;
		/** What a picture has to be worth. */
		constexpr double Least[Parts] = { 0.30, 0.30, 0.25, 0.30 };
		/** While the card stands: all her places looked at again after so long. */
		constexpr double Again = 1.2;
		/** At BEGIN only so many of them are looked at once more, those that were the best a second ago. */
		constexpr int Few = 4;

		double Dot(const Vec& A, const Vec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		double Mix(double A, double B, double U) { return A + (B - A) * U; }
		int Moments(double For) { return static_cast<int>(std::lround(For / Every)); }
		size_t At(Part What) { return static_cast<size_t>(What); }
	}

	const char* NameOf(Part What)
	{
		return What == Part::Ease ? "at ease" : What == Part::Rush ? "to their stations" : What == Part::Guns ? "at the guns" : What == Part::More ? "still on their way" : "";
	}

	Vec Film::SunOn(const SeaAboard::Her& Her) const
	{
		if (!bSun) return Vec{};
		const Vec To{ std::sin(SunFrom * Rad) * std::cos(SunUp * Rad), std::cos(SunFrom * Rad) * std::cos(SunUp * Rad), std::sin(SunUp * Rad) };
		return Vec{ Dot(To, Her.Lies.Ahead), Dot(To, Her.Lies.Starboard), Dot(To, Her.Lies.Up) };
	}

	bool Film::Begins(const SeaAboard::Her& Her, Part What, double In)
	{
		Seek = Search();
		Seek.What = What;
		if (!Her.Men || !Her.Foresee || What == Part::Count) return false;
		const int Before = std::max(0, static_cast<int>(std::lround(In / Every))), Long = Moments(Stands[At(What)]);
		if (!Her.Foresee(Every, Before + Long, bRolling ? GongAt - Real : GongAt, Seek.Then) || Seek.Then.size() <= static_cast<size_t>(Before)) return false;
		Seek.Then.erase(Seek.Then.begin(), Seek.Then.begin() + Before);
		if (What != Part::Guns)
		{
			if (!Her.Rush || Her.Rush->NearPoints != Her.Men->NearPoints) return false;
			const int Good = What == Part::Ease ? 0 : 1;
			for (size_t K = 0; K < Her.Rush->Stands.size(); ++K)
				Seek.Tries.emplace_back(What == Part::Ease && K < Worths.size() ? Worths[K] : Her.Rush->Stands[K].Good[Good], static_cast<int>(K));
		}
		else
		{
			if (!Her.Seen || Her.Seen->NearPoints != Her.Men->NearPoints) return false;
			// Each gun by how many of its men come to it while it is filmed and have their helmets on before the cut, and by how
			// many stand there in the end; or a whole crew that has them on by then.
			std::map<int, std::pair<int, int>> Come; // (by the gun: come, there in the end)
			std::map<int, bool> Was;                 // (by the man: at his post)
			for (size_t K = 0; K < Seek.Then.size(); ++K)
				for (const ShipCrew::Foreseen& Man : Seek.Then[K])
				{
					if (Man.Gun <= 0) continue;
					const auto Old = Was.find(Man.Whose);
					if (Man.bThere && Old != Was.end() && !Old->second && K >= 3 && K + 2 < Seek.Then.size()) ++Come[Man.Gun].first;
					Was[Man.Whose] = Man.bThere;
					if (K + 1 == Seek.Then.size() && Man.bThere) ++Come[Man.Gun].second;
				}
			for (const auto& [Gun, Many] : Come)
				if ((Many.first > 0 && Many.second > 1) || Many.second > 3) Seek.Tries.emplace_back(0.7 * std::min(Many.first, 3) / 3.0 + 0.3 * std::min(Many.second, 4) / 4.0, Gun);
		}
		std::stable_sort(Seek.Tries.begin(), Seek.Tries.end(), [](const auto& A, const auto& B) { return A.first > B.first; });
		Seek.bOn = !Seek.Tries.empty();
		return Seek.bOn;
	}

	bool Film::Looks(const SeaAboard::Her& Her, int Many)
	{
		const Vec Sun = SunOn(Her);
		for (; Many > 0 && Seek.Next < Seek.Tries.size(); --Many, ++Seek.Next)
		{
			const auto& [Hope, Which] = Seek.Tries[Seek.Next];
			Take One;
			One.What = Seek.What;
			if (Seek.What != Part::Guns)
			{
				const size_t K = static_cast<size_t>(Which);
				if (!Her.Rush || K >= Her.Rush->Stands.size()) continue;
				One.From = SeaRush::Judge(Her.Rush->Stands[K], Seek.Then, Every, Seek.What == Part::Ease ? SeaRush::Part::Ease : SeaRush::Part::Rush, Sun);
				One.Worth = One.From.Worth;
				One.Eye = One.From.Eye;
				One.Yaw = 0.5 * (One.From.Yaw0 + One.From.Yaw1);
				if (Seek.What == Part::Ease)
				{
					Worths.resize(Her.Rush->Stands.size(), 0.0);
					Worths[K] = One.Worth;
				}
			}
			else
			{
				SeaAboard::Laid As;
				if (Her.Lay && !Her.Lay(Which, As)) As = SeaAboard::Laid();
				for (unsigned Other = 0; Other < 3; ++Other)
				{
					Aboard::Stand Stand;
					if (!SeaAboard::ByGun(Her, Which, Sun, Turn + Other, Stand, As, As)) break;
					// (from there the shield or the tub may hide most of those who come to it)
					if (Stand.Men < 2) continue;
					// (men run to other guns past this one: not through the camera)
					if (std::min(SeaRush::Passes(Stand.Eye0, Seek.Then), SeaRush::Passes(Stand.Eye1, Seek.Then)) < 1.4) continue;
					One.Stand = Stand;
					One.Stand.Gun = Which;
					One.Worth = Hope * (0.4 + 0.6 * std::clamp(Stand.Good / 4.0, 0.0, 1.0)) * (0.55 + 0.15 * std::min(Stand.Men, 3));
					// (and rather one with somebody at it or near all the while, than one they reach at the end)
					double Peopled = 0.0;
					for (const std::vector<ShipCrew::Foreseen>& Men : Seek.Then)
						Peopled += std::any_of(Men.begin(), Men.end(), [&](const ShipCrew::Foreseen& Man) { return Man.Gun == Which && std::hypot(Man.Feet.X - Stand.Look0.X, Man.Feet.Y - Stand.Look0.Y) < 6.0; }) ? 1.0 : 0.0;
					One.Worth *= std::pow(Peopled / static_cast<double>(std::max<size_t>(Seek.Then.size(), 1)), 1.5);
					// (rather a gun on the side the sun is on: on the other they stand in her shade)
					if (Sun.Length() > 0.5 && std::fabs(Stand.Look0.Y) > 2.0) One.Worth *= 1.0 - 0.3 * std::clamp(-Sun.Y * (Stand.Look0.Y > 0.0 ? 1.0 : -1.0) / 0.4, 0.0, 1.0);
					One.Eye = Stand.Eye0;
					One.Yaw = std::atan2(Stand.Look0.Y - Stand.Eye0.Y, Stand.Look0.X - Stand.Eye0.X) / Rad;
					break;
				}
			}
			// (a cut from a place to nearly the same place is a jump, not a cut)
			if (bRolling && (One.Eye - Now.Eye).Length() < 5.0 && std::fabs(std::remainder(One.Yaw - Now.Yaw, 360.0)) < 50.0) One.Worth -= 0.2;
			if (One.Worth > Seek.Best.Worth) Seek.Best = One;
		}
		return Seek.Next >= Seek.Tries.size();
	}

	void Film::Waits(int Key, double RealDt)
	{
		if (Key != Ship)
		{
			Leave();
			Ship = Key;
			Worths.clear();
			Waited = 1.0e9;
		}
		Waited += std::isfinite(RealDt) ? std::clamp(RealDt, 0.0, 0.25) : 0.0;
		SeaAboard::Her Her;
		if (Key < 0 || (!Seek.bOn && Waited < Again) || !Of || !Of(Key, Her)) return;
		if (!Seek.bOn)
		{
			Begins(Her, Part::Ease, 0.0);
			Waited = 0.0;
		}
		else if (Looks(Her, 1)) Seek.bOn = false;
	}

	bool Film::Begin(int Key)
	{
		if (Key != Ship) Worths.clear();
		Leave();
		Ship = Key;
		++Turn;
		SeaAboard::Her Her;
		if (Key < 0 || !Of || !Of(Key, Her)) return false;
		const bool bLooked = !Worths.empty();
		if (!Begins(Her, Part::Ease, 0.0)) return false;
		if (bLooked) Looks(Her, Few);
		if (Seek.Best.Worth < Least[0]) Looks(Her, 1 << 20);
		if (Seek.Best.Worth < Least[0])
		{
			Seek = Search();
			return false;
		}
		Now = Seek.Best;
		Seek = Search();
		Seek.What = Part::Rush;
		Deck = Her.Lies;
		For = Stands[0];
		T = Real = 0.0;
		bRolling = bCut = bNext = true;
		return true;
	}

	void Film::Leave()
	{
		bRolling = bCut = bNext = false;
		Seek = Search();
		T = Real = 0.0;
	}

	bool Film::Frame(double RealDt, Shot& Out)
	{
		if (!bRolling) return false;
		const double Dt = std::isfinite(RealDt) ? std::clamp(RealDt, 0.0, 0.25) : 0.0;
		SeaAboard::Her Her;
		if (!Of || !Of(Ship, Her)) // (she is hit, in two, or not at hand in her finest form any more)
		{
			Leave();
			return false;
		}
		Deck = Her.Lies;
		if (!bCut)
		{
			T += Dt;
			Real += Dt;
		}

		// The next picture, while this one stands.
		const auto Through = [this]() { return !Seek.bOn && Seek.Best.Worth >= Least[At(Seek.What)]; };
		const auto Later = [this, &Her]() // (what is not to be had is left out, for the one after it)
		{
			while (bNext && !Seek.bOn)
			{
				const Part What = static_cast<Part>(static_cast<int>(Seek.What) + 1);
				bNext = What != Part::Count; // (and after her guns, which made no picture, the run again)
				if (bNext && !Begins(Her, What, For - T)) Seek.What = What;
			}
		};
		if (bNext && !Through() && T >= Seeks[At(Now.What)])
		{
			if (!Seek.bOn && Seek.Tries.empty() && !Begins(Her, Seek.What, For - T)) Later();
			if (Seek.bOn)
			{
				const double Frames = std::max(1.0, 0.6 * (For - T) / std::max(Dt, 0.004));
				if (Looks(Her, static_cast<int>(std::ceil(static_cast<double>(Seek.Tries.size() - Seek.Next) / Frames))))
				{
					Seek.bOn = false;
					if (!Through()) Later();
				}
			}
		}
		if (T >= For)
		{
			// (a frame or two that took a second each: whatever is left to look at, now)
			while (bNext && !Through())
			{
				if (!Seek.bOn && Seek.Tries.empty() && !Begins(Her, Seek.What, 0.0)) Later();
				if (!Seek.bOn) break;
				Looks(Her, 1 << 20);
				Seek.bOn = false;
				if (!Through()) Later();
			}
			if (!bNext || !Through())
			{
				Leave();
				return false;
			}
			Now = Seek.Best;
			const int Next = static_cast<int>(Now.What) + 1;
			Seek = Search();
			Seek.What = static_cast<Part>(Next);
			bNext = Now.What != Part::Guns && Next < Parts;
			For = Stands[At(Now.What)];
			T = 0.0;
			bCut = true;
		}

		// In the hands of a man on her deck: he stands as she does, and it is the horizon that leans.
		Out = Shot();
		const double U = T / For;
		Vec Eye, Look;
		if (Now.What == Part::Guns)
		{
			Eye = Now.Stand.Eye0 + (Now.Stand.Eye1 - Now.Stand.Eye0) * U;
			Look = Now.Stand.Look0 + (Now.Stand.Look1 - Now.Stand.Look0) * U;
			Out.Lens = Now.Stand.Lens * (1.0 - 0.05 * U);
		}
		else
		{
			const double S = 0.5 * U + 0.5 * U * U * (3.0 - 2.0 * U);
			const double Yaw = Mix(Now.From.Yaw0, Now.From.Yaw1, S) + 0.35 * std::sin(1.9 * Real) + 0.2 * std::sin(3.7 * Real + 1.0);
			const double Up = Mix(Now.From.Up0, Now.From.Up1, S) + 0.3 * std::sin(2.3 * Real + 2.0) + 0.15 * std::sin(4.4 * Real);
			const Vec Way = SeaRush::WayOf(Yaw, Up);
			Eye = Now.From.Eye + Way * (0.24 * (S - 0.5)) + Vec{ 0.0, 0.0, 0.012 * std::sin(5.1 * Real) };
			Look = Eye + Way * 8.0;
			Out.Lens = SeaRush::Lens;
		}
		Out.Eye = Deck.Point(Eye);
		Out.Look = Deck.Point(Look);
		Out.Roll = SeaDirector::Leans(Deck, Out.Eye, Out.Look);
		Out.bCut = bCut;
		bCut = false;
		return true;
	}
}
