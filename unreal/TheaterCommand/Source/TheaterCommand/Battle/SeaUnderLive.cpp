#include "Battle/SeaUnderLive.h"

#include <algorithm>
#include <cmath>

namespace SeaUnderFilm
{
	namespace
	{
		using ConvoyLook::AheadOf;
		using ConvoyLook::HeadingOf;
		using ConvoyLook::RightOf;
		using SeaUnder::Kind;
		using SeaUnder::Window;
		double Dot(const P3& A, const P3& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		double Length(const P3& V) { return std::sqrt(Dot(V, V)); }
		double Level(const P3& A, const P3& B) { return std::hypot(A.X - B.X, A.Y - B.Y); }
		double Turned(double From, double To) { return std::remainder(To - From, 360.0); }
	}

	void Living::Begin(double InClearBy)
	{
		ClearBy = InClearBy;
		Offers.clear();
		Boats.clear();
		Fired.clear();
		Kinds.clear();
		Hits.clear();
		bGoal = false;
		Stepped = Viewed = Stride = Now = Seen = 0.0;
		Ended = -1.0e9;
	}

	void Living::Leapt()
	{
		Offers.clear();
		Boats.clear();
		Fired.clear();
		Hits.clear();
		bGoal = false;
		Viewed = Stride = 0.0;
	}

	void Living::View(double T)
	{
		if (T > Viewed + 1e-6)
		{
			Stride = Viewed > 0.0 ? T - Viewed : 0.0;
			Viewed = T;
		}
	}

	double Living::StepAfter(double T) const
	{
		return Stride > 0.05 && Stride <= LongestStride ? Viewed + Stride * std::ceil((T - Viewed) / Stride - 1e-6) : T;
	}

	P3 Living::By(const Meets& M, double Late) const { return M.At + AheadOf(M.Her->Heading) * (M.Her->Speed * Late); }

	bool Living::May(const SeaShow::ShipOut& Boat, double T) const
	{
		if (Boat.Doing == SeaShow::Fate::Gone || !Boat.bShown || SeaUnder::CrewUp(Boat, T)) { return false; }
		return SeaUnder::ClearOfUnheld(Boats, Boat.Key, ClearBy);
	}

	bool Living::Hidden(const P3& Near) const
	{
		for (const SeaUnder::BoatAt& B : Boats)
		{
			if (B.bAfloat && !B.bShown && std::hypot(B.X - Near.X, B.Y - Near.Y) <= ClearBy) { return true; }
		}
		return false;
	}

	void Living::Lie(Window& W, const SeaShow::ShipOut& Boat)
	{
		W.Boat = Boat.Key;
		W.BoatPiece = Boat.Piece;
		W.Side = Boat.Side;
		const SeaUnder::BoatPose Pose = SeaUnder::PoseOf(Boat);
		W.HerAt = Pose.At;
		W.Heading = Pose.Heading;
		W.Keel = Pose.Keel;
		W.Long = Pose.Long;
		W.Beam = Pose.Beam;
	}

	void Living::Effect(double T, const SeaShow::Fx& E, const SeaShow::Show& Show)
	{
		if (E.Kind == SeaShow::FxKind::ChargeDrop)
		{
			// (the boat they were meant for: the nearest that the show draws. One nobody has found is not told of here.)
			const P3 Aim(E.Aim.X, E.Aim.Y, 0.0);
			const SeaShow::ShipOut* Boat = nullptr;
			double Best = SeaUnder::Director::PatternSeen + 0.5 * std::max(0.0, E.Spread);
			for (const SeaShow::ShipOut& Ship : Show.Ships())
			{
				if (Ship.Class != "ss" || !Ship.bShown || Ship.Doing == SeaShow::Fate::Gone || Ship.Doing == SeaShow::Fate::Sinking) { continue; }
				const double Off = Level(P3(Ship.At.X, Ship.At.Y, 0.0), Aim);
				if (Off < Best) { Best = Off; Boat = &Ship; }
			}
			const SeaShow::ShipOut* Escort = Show.Ship(E.Key);
			if (!Boat || !Escort) { return; }
			Window W;
			W.What = E.What == "ahead" ? Kind::Ahead : Kind::Pattern;
			W.Name = W.What == Kind::Ahead ? "under-ahead" : "under-pattern";
			W.Escort = E.Key;
			W.Drop = T;
			W.Sinking = E.Sinking;
			W.Spread = E.Spread;
			W.Run = E.Until;
			W.N = static_cast<int>(std::lround(E.Size));
			W.Aim = Aim;
			const P3 Way(E.Vel.X, E.Vel.Y, 0.0);
			W.Track = Length(Way) > 0.1 ? Way * (1.0 / Length(Way)) : AheadOf(Escort->Heading);
			Lie(W, *Boat);
			const double Across = Dot(W.Aim - W.HerAt, RightOf(W.Heading));
			W.Hand = std::fabs(Across) > 1.0 ? (Across > 0.0 ? -1 : 1) : SeaUnder::HandOf(Boat->Key);
			W.FirstBurst = T + std::max(0.0, E.Sinking);
			W.LastBurst = W.FirstBurst + std::max(0.0, E.Until);
			W.From = std::max(T, W.FirstBurst - LongestFall);
			W.Until = W.HoldUntil = W.LastBurst + (W.What == Kind::Pattern ? Tale::RippleMost : 0.0) + Ebb;
			Offers.push_back(W);
		}
		else if (E.Kind == SeaShow::FxKind::Dive)
		{
			const SeaShow::ShipOut* Boat = Show.Ship(E.Key);
			if (!Boat || E.What != "dive" || Boat->Dive != "deep") { return; }
			Window W;
			W.What = Kind::Dive;
			W.Name = "under-dive";
			Lie(W, *Boat);
			W.Hand = SeaUnder::HandOf(Boat->Key);
			W.From = T + 3.0;
			W.Until = W.HoldUntil = T + 16.0;
			Offers.push_back(W);
		}
		else if (E.Kind == SeaShow::FxKind::TrackStart)
		{
			const int Key = static_cast<int>(std::lround(E.Size));
			const SeaShow::ShipOut* Boat = Key >= 0 ? Show.Ship(Key) : nullptr;
			if (!Boat || Boat->Class != "ss") { return; }
			const auto Before = Fired.find(Key);
			const bool bFirst = Before == Fired.end() || T - Before->second > 20.0;
			Fired[Key] = T;
			const P3 V(E.Vel.X, E.Vel.Y, 0.0);
			const double Fast = std::max(Length(V), 1.0), Way = HeadingOf(V * (1.0 / Fast), Boat->Heading);
			// (one that turns far off her bow leaves the picture at once)
			if (!bFirst || std::fabs(Turned(Boat->Heading, Way)) > 40.0) { return; }
			Window W;
			W.What = Kind::Fire;
			W.Name = "under-attack";
			Lie(W, *Boat);
			W.Hand = Turned(Boat->Heading, Way) > 0.0 ? 1 : -1;
			W.Fish = E.Key;
			W.When = T;
			W.FishWay = Way;
			W.FishFast = Fast;
			W.From = T;
			// (a boat's four leave one by one)
			W.Until = W.HoldUntil = T + Attacks::After + Apart;
			Offers.push_back(W);
		}
		else if (E.Kind == SeaShow::FxKind::TorpedoHit)
		{
			const P3 Out(E.Normal.X, E.Normal.Y, 0.0);
			Hits.push_back({ E.Key, P3(E.At.X, E.At.Y, -RunsAt), Length(Out) > 0.5 ? Out * (1.0 / Length(Out)) : P3() });
		}
	}

	bool Living::Meeting(const SeaShow::TorpOut& O, const SeaShow::Show& Show, double Most, Meets& Out)
	{
		const P3 From(O.At.X, O.At.Y, 0.0), Way(std::sin(O.Heading), std::cos(O.Heading), 0.0);
		bool bAny = false;
		for (const SeaShow::ShipOut& Ship : Show.Ships())
		{
			if (Ship.Class == "ss" || Ship.Side == O.Side || !Ship.bShown || Ship.Doing == SeaShow::Fate::Gone || Ship.Doing == SeaShow::Fate::Sinking) { continue; }
			const P3 Off = From - P3(Ship.At.X, Ship.At.Y, 0.0);
			if (Length(Off) > 0.5 * Ship.Long + Most * (O.Speed + 20.0)) { continue; }
			// (as she sees it come: a box as long and as wide as she is, the torpedo's line in it)
			const P3 Fore = AheadOf(Ship.Heading), Right = RightOf(Ship.Heading), Goes = Way * O.Speed - Fore * Ship.Speed;
			const double At[2] = { Dot(Off, Fore), Dot(Off, Right) }, Fast[2] = { Dot(Goes, Fore), Dot(Goes, Right) }, Half[2] = { 0.5 * Ship.Long, 0.5 * Ship.Beam };
			double In = 0.0, Leaves = Most;
			for (int K = 0; K < 2; ++K)
			{
				if (std::fabs(Fast[K]) < 1e-6)
				{
					if (std::fabs(At[K]) > Half[K]) { Leaves = -1.0; }
					continue;
				}
				const double A = (-Half[K] - At[K]) / Fast[K], B = (Half[K] - At[K]) / Fast[K];
				In = std::max(In, std::min(A, B));
				Leaves = std::min(Leaves, std::max(A, B));
			}
			// (against her side: not her stem, nor her stern)
			if (In <= 0.0 || In > Leaves || (bAny && In >= Out.In) || std::fabs(At[0] + Fast[0] * In) > 0.42 * Ship.Long) { continue; }
			bAny = true;
			Out.Her = &Ship;
			Out.In = In;
			Out.Way = Way;
			Out.Fast = O.Speed;
			Out.At = From + Way * (O.Speed * In);
			Out.At.Z = -RunsAt;
			Out.Out = Right * (At[1] >= 0.0 ? 1.0 : -1.0);
		}
		return bAny;
	}

	bool Living::Comes(const SeaShow::Show& Show, double Within)
	{
		Meets M;
		for (const SeaShow::TorpOut& O : Show.Torpedoes())
		{
			if (Meeting(O, Show, Within, M)) { return true; }
		}
		return false;
	}

	bool Living::Room(const Window& W, int Hand, const std::vector<Window>& Plan) const
	{
		const Window* Last = Plan.empty() ? nullptr : &Plan.back();
		const bool bHis = Hand >= 0 && (W.Boat == Hand || W.By == Hand);
		const double Opens = Seen + std::max(0.0, W.From - Now);
		if (bHis) { return Opens > Ended + Beside; }
		const auto Same = Kinds.find(static_cast<int>(W.What));
		if (Same != Kinds.end() && W.What != Kind::Strike && Opens < Same->second.first + SameKind * std::min(1.0 + Rarer * (Same->second.second - 1), Rarest)) { return false; }
		if (!Last) { return true; }
		// (her torpedoes are followed to where they go: a shot and its hits belong together)
		const bool bGoesOn = W.What == Kind::Strike && (Last->What == Kind::Strike || (Last->What == Kind::Fire && Last->Boat == W.By));
		return Opens > Ended + (bGoesOn ? Follows : Quiet);
	}

	void Living::Tend(double T, const SeaShow::Show& Show, Window& W)
	{
		if (W.What == Kind::Strike)
		{
			const SeaShow::ShipOut* Her = Show.Ship(W.Target);
			for (const Struck& H : Hits)
			{
				if (H.Her != W.Target || !W.bForeseen) { continue; }
				// It is so: now. (The battle has it strike her where its dice say, up to a third of her length from where the line
				// came to her: what is looked at eases over to it, and never jumps.)
				W.bForeseen = false;
				W.When = T;
				W.Until = W.HoldUntil = T + Attacks::Seen;
				if (Length(H.Out) > 0.5 && Dot(H.Out, W.SideOut) > 0.0) { Goal = P3(H.At.X, H.At.Y, W.HitAt.Z) - W.SideOut * 1.9; bGoal = true; }
			}
			if (W.bForeseen)
			{
				Meets M;
				bool bSeen = false;
				for (const SeaShow::TorpOut& O : Show.Torpedoes())
				{
					if (O.Key == W.Fish) { bSeen = Meeting(O, Show, Attacks::Chase + 1.0, M) && M.Her->Key == W.Target; }
				}
				if (bSeen && T < W.When - Attacks::Below)
				{
					// (as she turns or slows: the torpedo is drawn on its way to there, a little faster or slower, and never jumps)
					const double Due = StepAfter(T + M.In), Ease = 0.4 * std::clamp(T - Stepped, 0.0, 0.1);
					W.When += std::clamp(Due - W.When, -Ease, Ease);
					const P3 On = By(M, Due - T - M.In) - W.HitAt;
					W.HitAt = W.HitAt + On * std::min(1.0, 5.0 * std::clamp(T - Stepped, 0.0, 0.1) / std::max(Length(On), 1e-6));
				}
				if (Her) { W.HerAt = P3(Her->At.X, Her->At.Y, 0.0); }
				if (T > W.When + 0.5) { W.Until = W.HoldUntil = std::min(W.Until, W.When + Missed); }
			}
			else if (bGoal)
			{
				const P3 On = Goal - W.HitAt;
				const double Far = Length(On), Goes = 9.0 * std::clamp(T - Stepped, 0.0, 0.1);
				if (Far <= Goes) { bGoal = false; }
				else { W.HitAt = W.HitAt + On * (Goes / Far); }
			}
			if (!Her || !Her->bShown || Hidden(W.HitAt)) { W.Until = W.HoldUntil = std::min(W.Until, T); }
			return;
		}
		const SeaShow::ShipOut* Boat = Show.Ship(W.Boat);
		if (!Boat || !May(*Boat, T))
		{
			W.Until = W.HoldUntil = std::min(W.Until, std::max(T, W.From));
			return;
		}
		if (Boat->Doing == SeaShow::Fate::Sinking && W.End < 0.0)
		{
			W.End = T;
			W.Until = W.HoldUntil = std::max(W.Until, T + 8.0);
		}
	}

	void Living::Step(double T, const SeaShow::Show& Show, int Hand, std::vector<Window>& Plan)
	{
		SeaUnder::BoatsOf(Show, Boats);
		Now = T;
		Seen += std::clamp(T - Stepped, 0.0, 0.25);
		if (!Plan.empty() && T <= Plan.back().Until)
		{
			Tend(T, Show, Plan.back());
			Ended = Seen;
		}
		// A torpedo about to strike comes before all else: it cannot wait.
		if (Plan.empty() || T > Plan.back().Until)
		{
			Meets Best;
			double Awaited = 0.0;
			Window W;
			for (const SeaShow::TorpOut& O : Show.Torpedoes())
			{
				Meets M;
				if (std::hypot(O.At.X - O.From.X, O.At.Y - O.From.Y) < 8.0 * O.Speed || !Meeting(O, Show, Attacks::Chase, M)) { continue; }
				const double Due = StepAfter(T + M.In) - T;
				if (Due < SeenComing || Due > Attacks::Chase || (Best.Her && Due >= Awaited)) { continue; }
				Best = M;
				Awaited = Due;
				W.Fish = O.Key;
				W.By = O.Ship;
			}
			if (Best.Her)
			{
				const SeaShow::ShipOut& Her = *Best.Her;
				W.What = Kind::Strike;
				W.Name = "under-hit";
				W.bForeseen = true;
				W.Target = Her.Key;
				W.Side = Her.Side;
				W.When = T + Awaited;
				W.HitAt = By(Best, Awaited - Best.In);
				W.SideOut = Best.Out;
				W.HerAt = P3(Her.At.X, Her.At.Y, 0.0);
				W.Heading = Her.Heading;
				W.Long = Her.Long;
				W.Beam = Her.Beam;
				W.Along = Dot(W.HitAt - W.HerAt, AheadOf(Her.Heading));
				// (one that comes in along her side is drawn at a fair slant to it, as Attacks has it)
				const double Straight = HeadingOf(W.SideOut * -1.0, 0.0);
				W.FishWay = Straight + std::clamp(Turned(Straight, HeadingOf(Best.Way, 0.0)), -62.0, 62.0);
				W.FishFast = std::clamp(Best.Fast, 12.0, 24.0);
				W.From = T;
				W.Until = W.HoldUntil = W.When + Attacks::Seen;
				if (!Hidden(W.HitAt) && Room(W, Hand, Plan)) { Offers.push_back(W); std::swap(Offers.front(), Offers.back()); }
			}
		}
		for (const Window& W : Offers)
		{
			if (!Plan.empty() && T <= Plan.back().Until) { break; } // (one at a time)
			if (!Room(W, Hand, Plan)) { continue; }
			if (W.What != Kind::Strike)
			{
				const SeaShow::ShipOut* Boat = Show.Ship(W.Boat);
				if (!Boat || !May(*Boat, T)) { continue; }
				if (W.What != Kind::Fire && W.Boat != Hand && Comes(Show, W.Until - T + Follows)) { continue; }
			}
			Plan.push_back(W);
			auto& [Last, Many] = Kinds[static_cast<int>(W.What)];
			Last = Seen + std::max(0.0, W.From - T);
			++Many;
			Ended = Last;
			bGoal = false;
		}
		Offers.clear();
		Hits.clear();
		Stepped = T;
	}
}
