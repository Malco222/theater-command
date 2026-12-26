#include "Battle/LandEye.h"

#include <algorithm>
#include <cmath>
#include <limits>

// The grand shots of the ground battle's film (LandEye.h, Grand and Settings::bGrand; release 2, the trial word
// "grandshots"). Brian, 25 December 2026: "i want the air battles to be grand and epic feeling", "do the same for land
// battles", "make it realistic and cinimatic feeling". The film is mostly shot from among a few men, as it should be; about
// one shot in ten says instead how many they are. Each is only of what the battle offers just then: a company that is on
// the move, tanks that are coming, a place that is being shelled. Nothing is moved, held or added for it.
//
// Here and not in LandEye.cpp so that this file can be built with every warning on; the hooks there are marked bGrandNow.

namespace LandEye
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846, Rad = Pi / 180.0, Aspect = 16.0 / 9.0;

		/** From 0 to 1 with no speed and no push at either end. */
		double Smooth(double U)
		{
			U = std::clamp(U, 0.0, 1.0);
			return U * U * U * (U * (U * 6.0 - 15.0) + 10.0);
		}

		Vec Level(double Heading)
		{
			return Vec(std::sin(Heading), std::cos(Heading), 0.0);
		}

		Vec Along(double Heading, double Pitch)
		{
			return Vec(std::sin(Heading) * std::cos(Pitch), std::cos(Heading) * std::cos(Pitch), std::sin(Pitch));
		}

		double LevelGap(const Vec& A, const Vec& B)
		{
			return std::hypot(A.X - B.X, A.Y - B.Y);
		}

		/** Half a picture's height over its distance. */
		double TanOf(double Lens)
		{
			return std::tan(0.5 * Lens * Rad);
		}

		/** How high over the ground a man on foot reaches, as he stands, kneels or lies; in a trench his head and shoulders. */
		double Reaches(const LandFeed::Change* C)
		{
			if (!C) return 1.78;
			const std::string& P = C->Pose;
			if (C->Cover == "trench") return 0.8;
			if (P == "fire_prone" || P == "hide" || P == "observe" || P == "crawl" || P == "cower" || P == "lmg_burst") return 0.45;
			return P == "fire_kneel" || P == "wait" ? 1.2 : 1.78;
		}

		/** A cubic B-spline of points Knot apart, the first of them a knot before From: its place at T, held at its ends. */
		Vec SplineAt(const std::vector<Vec>& P, double From, double Knot, double T)
		{
			if (P.size() < 4) return P.empty() ? Vec() : P.back();
			const double S = std::clamp((T - From) / Knot, 0.0, static_cast<double>(P.size() - 3) - 1e-9);
			const size_t I = static_cast<size_t>(S);
			const double F = S - static_cast<double>(I);
			const double A = (1.0 - F) * (1.0 - F) * (1.0 - F) / 6.0, B = (3.0 * F * F * F - 6.0 * F * F + 4.0) / 6.0;
			const double C = (-3.0 * F * F * F + 3.0 * F * F + 3.0 * F + 1.0) / 6.0, D = F * F * F / 6.0;
			return P[I] * A + P[I + 1] * B + P[I + 2] * C + P[I + 3] * D;
		}

		/** Real seconds laid past a shot's length, should it be held a little; and before it, so that the look is already
		 * going with them as the film cuts to it (it is found a moment before or after the time it was looked for at). */
		constexpr double Tail = 1.5, LeadIn = 0.7;
	}

	const char* NameOf(Grand G)
	{
		switch (G)
		{
		case Grand::None: return "none";
		case Grand::Line: return "line";
		case Grand::Rise: return "rise";
		case Grand::Charge: return "charge";
		case Grand::Barrage: return "barrage";
		case Grand::Blaze: return "blaze";
		}
		return "?";
	}

	double Director::GrandRoll()
	{
		GrandDice += 0x9E3779B97F4A7C15ull;
		uint64_t Z = GrandDice;
		Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
		Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
		Z ^= Z >> 31;
		return static_cast<double>(Z >> 11) * (1.0 / 9007199254740992.0);
	}

	void Director::GrandBegin()
	{
		bGrandNow = false;
		GrandHeld = 0.0;
		GrandShot = GrandPlan();
		GrandLog.clear();
		GrandLast = GrandAsked = Grand::None;
		for (int& N : GrandUsed) N = 0;
		GrandLookCount = GrandFlownCount = 0;
		GrandStage = 0;
		GrandDue = -1.0;
		bGrandLong = false;
		GrandBodies.clear();
		GrandHidden.clear();
		GrandBursts.clear();
		GrandTries.clear();
		GrandDice = Set.Seed * 0x2545F4914F6CDD1Dull + 0x6A09E667F3BCC909ull;
	}

	void Director::AskGrand(Grand K)
	{
		if (!Set.bGrand) return;
		GrandAsked = K;
		GrandStage = 0;
		if (K != Grand::None) GrandDue = 0.0;
	}

	Vec Director::GrandSpot(int Track, double T) const
	{
		const LandFeed::Track& Tr = Rec->Tracks[static_cast<size_t>(Track)];
		// (a live battle is fought only a little ahead of the picture: past that he goes on as he was going)
		const double Known = Rec->bLive && !Rec->bOver ? Rec->Fought : std::numeric_limits<double>::max();
		if (T <= Known)
		{
			const LandFeed::Spot S = LandFeed::SpotAt(Tr, T);
			return Vec(S.X, S.Y, 0.0);
		}
		const LandFeed::Spot A = LandFeed::SpotAt(Tr, Known - 1.0), B = LandFeed::SpotAt(Tr, Known);
		return Vec(B.X + (B.X - A.X) * (T - Known), B.Y + (B.Y - A.Y) * (T - Known), 0.0);
	}

	void Director::GrandPose(const GrandPlan& P, double Real, double Battle, Vec& OutEye, Vec& OutLook) const
	{
		const double U = Smooth(Real / std::max(1.0, P.Length));
		OutEye = P.Eye + P.Drift * Real + P.Move * U;
		if (!P.Looks.empty()) OutLook = SplineAt(P.Looks, P.From, P.Knot, Battle);
		else OutLook = OutEye + Along(P.Heading0 + (P.Heading1 - P.Heading0) * U, P.Pitch0 + (P.Pitch1 - P.Pitch0) * U) * 60.0;
	}

	bool Director::GrandMay(double Battle, double Real) const
	{
		if (Shot == Kind::Open || bHeld || bGrandNow || bMassNow || bBailHold || bShotAsked || RadioStage != 0 || RideBlock >= 0 || LeanBlock >= 0) return false;
		if (HoldUntil >= 0.0 && Real < HoldUntil) return false;
		if (FellAt >= 0.0 || Real - ShotStarted < Set.ShotLeast) return false;
		if (WaitFor >= 0.0 && Battle < WaitFor + 0.2 && WaitFor - Battle < Soon(2.5)) return false;
		// (nor into the closing aerial, nor just before the one wide of the whole field)
		const double Till = Battle + Soon(Set.GrandLong);
		if (!(Rec->bLive && !Rec->bOver) && Till > Rec->End) return false;
		if (!bMassDone && Set.MassFrom > 0.0)
		{
			double From = 0.0, To = 0.0;
			MassWindow(From, To);
			if (Till > From && Battle <= To) return false;
		}
		// (a special moment found and coming is gone to instead)
		if (Set.bWhistle && !bWhistleDone && WhistleT >= 0.0 && WhistleT < Till && WhistleT > Battle - Soon(1.0)) return false;
		return true;
	}

	bool Director::GrandFrame(double Battle, double Real, long FrameFrom)
	{
		if (!Rec) return false;
		if (GrandDue < 0.0) GrandDue = Real + Set.GrandFirst;
		// (a grand shot run, or left: when the next is due, by when it began)
		if (GrandStage == 0 && (Real < GrandDue || !GrandMay(Battle, Real))) return false;
		if (GrandStage != 0 && !GrandMay(Battle, Real))
		{
			GrandStage = 0;
			return false;
		}
		const long Start = RaySteps;
		const long Budget = Set.ChooseSteps <= 0 ? std::numeric_limits<long>::max() / 2 : std::max<long>(Set.ChooseLeast, Set.ChooseSteps - (RaySteps - FrameFrom));
		if (GrandStage == 0)
		{
			++GrandLookCount;
			GrandStage = 1;
			// (none found for long: among hedges and woods few stand near and open, and one a little farther off is better
			// than none)
			bGrandLong = Real - (GrandLog.empty() ? Set.GrandFirst - Set.GrandSoonest : GrandLog.back().CutReal) > Set.GrandSoonest + 20.0;
			GrandScan = GrandTry = 0;
			GrandPart = 0;
			GrandFor = Battle + Soon(0.25);
			GrandBodies.clear();
			GrandHidden.clear();
			GrandTries.clear();
		}
		// (found too late for where it was looked for: looked for again)
		if (std::abs(Battle - GrandFor) > Soon(1.4))
		{
			GrandStage = 0;
			GrandDue = Real + 0.5;
			return false;
		}
		if (GrandStage == 1)
		{
			if (!GrandGather(Battle, Start, Budget)) return false;
			GrandStage = 2;
			GrandScan = 0;
			GrandBursts.clear();
			auto It = std::lower_bound(Heavy.begin(), Heavy.end(), GrandFor - Soon(10.0), [this](int I, double V) { return Rec->Rounds[static_cast<size_t>(I)].L < V; });
			for (; It != Heavy.end() && GrandBursts.size() < 80; ++It)
			{
				const LandFeed::Round& Rd = Rec->Rounds[static_cast<size_t>(*It)];
				if (Rd.L > GrandFor + Soon(5.0)) break;
				GrandBursts.push_back(Vec(Rd.X, Rd.Y, 0.0));
			}
		}
		if (GrandStage == 2)
		{
			for (; GrandScan < GrandBodies.size(); ++GrandScan)
			{
				if (ShareSpent(Start, Budget)) return false;
				GrandWeigh(GrandBodies[GrandScan]);
			}
			if (ShareSpent(Start, Budget)) return false;
			GrandWeighBarrage();
			GrandWeighBlaze();
			std::stable_sort(GrandTries.begin(), GrandTries.end(), [](const GrandPlan& A, const GrandPlan& B) { return A.Score > B.Score; });
			// (the best few of each kind, and two of those that look much alike: a wood that hides one company's line from
			// one end must not use up the look)
			std::vector<GrandPlan> Best;
			int Taken[Grands] = {};
			for (GrandPlan& P : GrandTries)
			{
				if (Best.size() >= 32) break;
				int Alike = 0;
				for (const GrandPlan& Q : Best) Alike += Q.Of == P.Of && Q.Block == P.Block && Q.Group == P.Group ? 1 : 0;
				if (Alike >= 2 || Taken[static_cast<size_t>(P.Of)] >= 11) continue;
				++Taken[static_cast<size_t>(P.Of)];
				Best.push_back(std::move(P));
			}
			GrandTries.swap(Best);
			GrandStage = 3;
			GrandTry = 0;
			GrandPart = 0;
			return false;
		}
		for (; GrandTry < GrandTries.size(); ++GrandTry, GrandPart = 0)
		{
			GrandPlan& P = GrandTries[GrandTry];
			if (GrandPart == 0) ++GrandFlownCount;
			bool bFit = true;
			for (const int Parts = GrandParts(P); GrandPart < Parts; ++GrandPart)
			{
				if (ShareSpent(Start, Budget)) return false;
				if (!GrandFits(P, GrandPart, Battle)) { bFit = false; break; }
			}
			if (!bFit) continue;
			GrandTake(Battle, Real);
			return true;
		}
		// (nothing fit just now: looked for again in a moment, among men who have gone on)
		GrandStage = 0;
		GrandDue = Real + (GrandAsked != Grand::None ? 0.6 : 1.5);
		return false;
	}

	void Director::GrandTake(double Battle, double Real)
	{
		GrandPlan P = std::move(GrandTries[GrandTry]);
		GrandTries.clear();
		GrandStage = 0;
		// (the shot on the screen left for it as for an event coming; a held moment run its hold is told so)
		LeftWhy = Why::Action;
		if (HeldSp != Special::None && !SpLog.empty() && SpLog.back().CutReal >= 0.0 && SpLog.back().Left < 0.0)
		{
			SpLog.back().Left = Real;
			SpLog.back().LeftWhy = LeftWhy;
		}
		bChoiceAsked = false;
		ChoiceComing = -1;
		ChoiceSp = Special::None;
		TrySp = Special::None;
		TryHouse = -1;
		TryThere = TakenThere = -1;
		bTrySalvo = false;
		Place(Kind::Wide, -1, Battle);
		bMassNow = false;
		FinishChoice(Battle, Real);
		HoldUntil = -1.0;
		WaitFor = -1.0;
		bGrandNow = true;
		GrandShot = std::move(P);
		ShotLength = GrandShot.Length;
		GrandPose(GrandShot, 0.0, Battle, Stand, Target);
		Now.Fov = GrandShot.Lens;
		GrandLast = GrandShot.Of;
		++GrandUsed[static_cast<size_t>(GrandShot.Of)];
		GrandAsked = Grand::None;
		GrandDue = Real + Set.GrandSoonest + GrandRoll() * std::max(0.0, Set.GrandLatest - Set.GrandSoonest);
		GrandBeat Beat;
		Beat.Of = GrandShot.Of;
		Beat.Cut = Battle;
		Beat.CutReal = Real;
		Beat.Length = GrandShot.Length;
		Beat.Lens = GrandShot.Lens;
		Beat.Block = GrandShot.Block;
		Beat.Men = GrandShot.Men;
		Beat.Vehicles = GrandShot.Vehicles;
		Beat.Tall = GrandShot.Tall;
		Beat.NearVehicles = GrandShot.NearVehicles;
		GrandLog.push_back(Beat);
	}

	bool Director::GrandGather(double Battle, long Start, long Budget)
	{
		(void)Battle;
		const double T = GrandFor;
		// (the men of each block now on the move, and each side's tanks, by a walk over the tracks, a frame's share at a time)
		for (; GrandScan < Rec->Tracks.size(); ++GrandScan)
		{
			if ((GrandScan & 63) == 0 && ShareSpent(Start, Budget)) return false;
			RaySteps += 2;
			const LandFeed::Track& Tr = Rec->Tracks[GrandScan];
			const int I = static_cast<int>(GrandScan);
			if (Tr.bTwin || Tr.At.empty() || Tr.Start() > T || (Tr.Fell >= 0.0 && Tr.Fell <= T + 0.5)) continue;
			if (HiddenNow(I))
			{
				GrandHidden.push_back(I);
				continue;
			}
			if ((Tr.Out >= 0.0 && Tr.Out <= T + Soon(Set.GrandLong)) || LandFeed::IsPatrolMan(Tr)) continue;
			const uint8_t Of = KindOf(GrandScan);
			if (Of != 0 && Of != KindTank) continue;
			const LandFeed::Block* const B = BlockOfTrack(I);
			if (!B) continue;
			const Vec At = GrandSpot(I, T), On = GrandSpot(I, T + 1.0), Way = On - At;
			const double Speed = Way.Length();
			if (Speed < (Of == KindTank ? 1.4 : 0.9)) continue;
			// (a man firing as he kneels or lies is not one of a company going forward)
			GrandBody* Mine = nullptr;
			for (GrandBody& G : GrandBodies)
				if (G.bTanks == (Of == KindTank) && G.Side == B->Side && (Of == KindTank ? (LevelGap(G.At.front(), At) < 170.0 && G.Way.Dot(Way) > 0.6 * G.Way.Length() * Speed) : G.Block == Tr.Block))
				{
					Mine = &G;
					break;
				}
			if (!Mine)
			{
				GrandBodies.push_back(GrandBody());
				Mine = &GrandBodies.back();
				Mine->Block = Tr.Block;
				Mine->Side = B->Side;
				Mine->bTanks = Of == KindTank;
			}
			Mine->Who.push_back(I);
			Mine->At.push_back(At);
			Mine->Way = Mine->Way + Way;
			Mine->Middle = Mine->Middle + At;
		}
		std::vector<GrandBody> Fit;
		for (GrandBody& G : GrandBodies)
		{
			const size_t N = G.Who.size();
			if (N < static_cast<size_t>(std::max(1, G.bTanks ? Set.GrandTanks : Set.GrandMen))) continue;
			const double Each = 1.0 / static_cast<double>(N);
			G.Middle = G.Middle * Each;
			G.Way = G.Way * Each;
			G.Speed = G.Way.Length();
			// (going one way, not milling about)
			if (G.Speed < 0.7) continue;
			// The way they are spread most: along a line abreast, or down a column.
			double Xx = 0.0, Xy = 0.0, Yy = 0.0;
			for (const Vec& P : G.At)
			{
				const double Dx = P.X - G.Middle.X, Dy = P.Y - G.Middle.Y;
				Xx += Dx * Dx;
				Xy += Dx * Dy;
				Yy += Dy * Dy;
			}
			const double Angle = 0.5 * std::atan2(2.0 * Xy, Xx - Yy);
			G.Axis = Vec(std::cos(Angle), std::sin(Angle), 0.0);
			G.Half = 2.0 * std::sqrt(std::max(0.0, (Xx * G.Axis.X * G.Axis.X + 2.0 * Xy * G.Axis.X * G.Axis.Y + Yy * G.Axis.Y * G.Axis.Y) * Each));
			Fit.push_back(std::move(G));
		}
		GrandBodies.swap(Fit);
		return true;
	}

	void Director::GrandOffer(GrandPlan&& P)
	{
		if (GrandAsked != Grand::None ? P.Of != GrandAsked : P.Of == GrandLast) return;
		// (the kinds the battle has had least first, and a throw of the dice, so two battles are not shot alike)
		int Most = 0;
		for (const int N : GrandUsed) Most = std::max(Most, N);
		P.Score += 0.8 * (Most - GrandUsed[static_cast<size_t>(P.Of)]) + 0.35 * GrandRoll();
		GrandTries.push_back(std::move(P));
	}

	void Director::GrandHolds(const GrandPlan& P, double Real, double Battle, int& OutIn, int& OutTall, double& OutSpread, double& OutDeep) const
	{
		OutIn = OutTall = 0;
		OutSpread = 0.0;
		OutDeep = 1.0;
		Vec E, L;
		GrandPose(P, Real, Battle, E, L);
		const Vec Fwd = (L - E).Unit();
		Vec Right(Fwd.Y, -Fwd.X, 0.0);
		Right = Right.Length() < 1e-6 ? Vec(1.0, 0.0, 0.0) : Right.Unit();
		const double Tan = TanOf(P.Lens), Wide = Tan * Aspect;
		double Least = 1.0, MostX = -1.0, Near = 1e9, Far = 0.0;
		for (const int I : P.Who)
		{
			const Vec At = GrandSpot(I, Battle);
			const Vec To(At.X - E.X, At.Y - E.Y, 0.0);
			const double Depth = To.X * Fwd.X + To.Y * Fwd.Y;
			if (Depth < 1.0) continue;
			const double X = To.Dot(Right) / (Depth * Wide);
			if (std::abs(X) > 0.97) continue;
			++OutIn;
			const bool bTank = IsVehicleAt(static_cast<size_t>(I));
			if (bTank ? Depth < Set.GrandTankNear : 1.75 / (2.0 * Depth * Tan) > Set.GrandTall) ++OutTall;
			Least = std::min(Least, X);
			MostX = std::max(MostX, X);
			Near = std::min(Near, Depth);
			Far = std::max(Far, Depth);
		}
		if (OutIn > 0)
		{
			OutSpread = 0.5 * std::max(0.0, MostX - Least);
			OutDeep = Far / std::max(1.0, Near);
		}
	}

	double Director::GrandSmoke(const GrandPlan& P, double Beyond) const
	{
		// (the shells that have just landed or are about to, in the picture beyond what it is of: smoke behind them)
		Pose Seen;
		GrandPose(P, 0.0, GrandFor, Seen.Eye, Seen.Look);
		Seen.Eye.Z = Seen.Look.Z = 0.0;
		Seen.Fov = P.Lens;
		int Many = 0;
		for (const Vec& B : GrandBursts)
			if (LevelGap(B, Seen.Eye) > 1.15 * Beyond && LevelGap(B, Seen.Eye) < 1200.0 && InPicture(Seen, Vec(B.X, B.Y, 0.0), 0.95)) ++Many;
		RaySteps += static_cast<long>(GrandBursts.size() / 8);
		return 0.5 * std::min(1.0, Many / 5.0);
	}

	void Director::GrandWeigh(const GrandBody& B)
	{
		const double T = GrandFor;
		const Vec F = B.Way.Unit(), R(F.Y, -F.X, 0.0);
		// (metres a real second)
		const double Pace1 = std::clamp(Pace, 0.1, 4.0), Speed = B.Speed * Pace1;
		const double Length = Set.GrandShort + 0.6 + GrandRoll() * std::max(0.0, Set.GrandLong - Set.GrandShort - 0.6);
		const bool bOwn = B.Side == Set.Own;
		// At most some two dozen of them asked after, spread through them.
		std::vector<int> Who;
		const size_t Every = std::max<size_t>(1, (B.Who.size() + 23) / 24);
		for (size_t I = 0; I < B.Who.size(); I += Every) Who.push_back(B.Who[I]);
		auto Follow = [&](GrandPlan& P, const std::vector<int>& Of, double Raise)
		{
			// (the middle of them by the battle's clock, laid once: the look goes with them as they go)
			P.From = T - Soon(LeadIn);
			P.Knot = std::max(0.2, Soon(0.6));
			const int Knots = static_cast<int>(std::ceil(Soon(P.Length + LeadIn + Tail + 1.0) / P.Knot)) + 4;
			P.Looks.clear();
			for (int K = 0; K < Knots; ++K)
			{
				Vec Sum;
				for (const int I : Of) Sum = Sum + GrandSpot(I, P.From + (K - 1) * P.Knot);
				Sum = Sum * (1.0 / static_cast<double>(std::max<size_t>(1, Of.size())));
				Sum.Z = Raise;
				P.Looks.push_back(Sum);
			}
		};
		RaySteps += static_cast<long>(Who.size()) * 12;
		// (how many of them stand in tall corn half way through the shot: of a tank in it only the turret shows, of a man his
		// helmet, so a wave that comes over open ground is the better picture)
		const auto Sunk = [&](int I, double Real)
		{
			if (!Here.Crop) return 0.0;
			const Vec At = GrandSpot(I, T + Soon(Real));
			RaySteps += 24;
			// (with "findmen", reeds and a country's own maize and rice hide him as corn does)
			return std::clamp(CropAt(At.X, At.Y) - 0.5, 0.0, 0.6) / 0.6;
		};
		double Corn = 0.0;
		{
			const size_t Each = std::max<size_t>(1, Who.size() / 6);
			int Asked = 0;
			for (size_t I = 0; I < Who.size(); I += Each, ++Asked) Corn += Sunk(Who[I], 0.5 * Length);
			Corn /= std::max(1, Asked);
		}
		const double Floor = HeightAt(B.Middle.X, B.Middle.Y);

		if (GrandAsked == Grand::None ? GrandLast != Grand::Line : GrandAsked == Grand::Line)
		{
			// Along them: from past either end of the way they are spread most, a little ahead of them so that they come on
			// aslant and their faces are seen, far enough that a long lens lays them one behind another.
			std::vector<Vec> Looks;
			{
				GrandPlan Laid;
				Laid.Length = Length;
				Follow(Laid, Who, 0.0);
				Looks = Laid.Looks;
			}
			for (const double End : { 1.0, -1.0 })
				for (const double Off : { 8.0, 18.0, 30.0 })
					for (const double Past : { 70.0, 105.0, 140.0, 180.0 })
						for (const double Lens : { 15.0, 12.5, 10.5 })
						for (const bool bOver : { false, true })
						{
							GrandPlan P;
							P.Of = Grand::Line;
							P.Group = (End > 0.0 ? 1 : 0) + (Off > 15.0 ? 2 : 0) + (bOver ? 4 : 0);
							P.Block = B.Block;
							P.Length = Length;
							P.Lens = Lens;
							P.Who = Who;
							P.From = T - Soon(LeadIn);
							P.Knot = std::max(0.2, Soon(0.6));
							// (a column's own way is its axis: then seen from ahead of its head)
							Vec Axis = B.Axis * End;
							const double On = Axis.Dot(F);
							if (On < -0.35) continue;
							const double Out = B.Half + Past;
							const Vec Way = (Axis + F * (std::tan(Off * Rad) * (1.0 - std::max(0.0, On)))).Unit();
							P.Eye = B.Middle + Way * Out + F * (0.5 * Speed * Length * 0.4);
							// (a few metres up, a small crane: from a man's height on level ground a hundred men are one thin
							// row; from here those farther off stand higher in the picture; and in country with hedges a
							// little more, over them)
							P.Up = B.bTanks ? (bOver ? 5.0 : 2.2) : bOver ? 8.0 : 4.6;
							P.Drift = F * std::min(1.1, 0.4 * Speed);
							const double Dist = LevelGap(P.Eye, B.Middle);
							// (the horizon a third down: they stand in the lower half, the sky and the smoke over them)
							const double Raise = Floor + 1.0 + Dist * TanOf(Lens) * 0.2;
							P.Looks = Looks;
							for (Vec& L : P.Looks) L.Z = Raise;
							int In = 0, Tall = 0, InOn = 0, TallOn = 0;
							double Spread = 0.0, Deep = 1.0, SpreadOn = 0.0, DeepOn = 1.0;
							GrandHolds(P, 0.0, T, In, Tall, Spread, Deep);
							const double Share = static_cast<double>(In) / static_cast<double>(Who.size());
							const int Men = static_cast<int>(std::lround(Share * static_cast<double>(B.Who.size())));
							if (B.bTanks ? In < Set.GrandTanks : (Men < Set.GrandMen || Share < 0.4)) continue;
							GrandHolds(P, Length, T + Soon(Length), InOn, TallOn, SpreadOn, DeepOn);
							if (InOn * 2 < In) continue;
							const int Most = static_cast<int>(std::lround(std::max(Tall, TallOn) * static_cast<double>(B.Who.size()) / static_cast<double>(Who.size())));
							if (Most > (B.bTanks ? Set.GrandNearTanks : Set.GrandTallMen)) continue;
							P.Men = B.bTanks ? 0 : Men;
							P.Vehicles = B.bTanks ? In : 0;
							P.Tall = B.bTanks ? 0 : Most;
							P.NearVehicles = B.bTanks ? Most : 0;
							// (many of them, one behind another, across a good half of the picture and none a speck)
							const double Lines = 1080.0 * (B.bTanks ? 2.7 : 1.75) / (2.0 * Dist * TanOf(Lens));
							P.Score = 0.6 * std::min(1.0, (B.bTanks ? 12 * In : Men) / 60.0) + 0.4 * Share + 0.9 * std::min(1.0, (Deep - 1.0) / 0.9) + 0.4 * std::min(1.0, Spread / 0.5) + (bOwn ? 0.25 : 0.0)
								+ 1.2 * std::min(1.0, Lines / (B.bTanks ? 70.0 : 40.0)) - (Spread < 0.2 ? 0.8 : 0.0) - (bOver ? 0.35 : 0.0) + GrandSmoke(P, Dist) - (B.bTanks ? 1.4 : 0.5) * Corn;
							GrandOffer(std::move(P));
						}
		}

		if (!B.bTanks && (GrandAsked == Grand::None ? GrandLast != Grand::Rise : GrandAsked == Grand::Rise))
		{
			// From behind them: a man's height, then up, as they go away from it. Behind the hindmost there, not over the men
			// beside the lens; looking a little along their line, so that it runs from one side of the picture to the other.
			for (const double Across : { 0.0, -0.45, 0.45, -0.85, 0.85 })
				for (const double Behind : { 8.0, 13.0, 19.0 })
					for (const double Aside : { 0.0, 24.0, -24.0 })
					{
						const double Off = Across * B.Half;
						double Hind = 1e9;
						for (const Vec& P : B.At)
						{
							const Vec D = P - B.Middle;
							if (std::abs(D.Dot(R) - Off) < 14.0) Hind = std::min(Hind, D.Dot(F));
						}
						if (Hind > 1e8) continue;
						GrandPlan P;
						P.Of = Grand::Rise;
						P.Group = static_cast<int>(std::lround((Across + 1.0) * 100.0));
						P.Block = B.Block;
						P.Length = std::max(Length, 8.5);
						P.Lens = 40.0;
						P.Who = Who;
						P.From = T;
						P.Eye = B.Middle + R * Off + F * (Hind - Behind);
						P.Up = 1.7;
						const double Top = 12.0 + 6.0 * GrandRoll();
						P.Move = Vec(0.0, 0.0, Top - P.Up);
						// (after them, slower than they go)
						P.Drift = F * std::min(1.4, 0.45 * Speed);
						const double Heading = std::atan2(F.X, F.Y) + Aside * Rad;
						P.Heading0 = Heading;
						P.Heading1 = Heading - 0.35 * Aside * Rad;
						P.Pitch0 = 1.0 * Rad;
						P.Pitch1 = -std::atan2(Top, 75.0);
						int In = 0, Tall = 0, InOn = 0, TallOn = 0;
						double Spread = 0.0, Deep = 1.0, SpreadOn = 0.0, DeepOn = 1.0;
						GrandHolds(P, 0.0, T, In, Tall, Spread, Deep);
						GrandHolds(P, P.Length, T + Soon(P.Length), InOn, TallOn, SpreadOn, DeepOn);
						const double Each = static_cast<double>(B.Who.size()) / static_cast<double>(Who.size());
						P.Men = static_cast<int>(std::lround(In * Each));
						P.Tall = static_cast<int>(std::lround(Tall * Each));
						if (P.Men < Set.GrandMen / 2 || InOn * Each < Set.GrandMen) continue;
						P.Score = 0.9 * std::min(1.0, InOn * Each / 80.0) + 0.5 * std::min(1.0, P.Men / 30.0) + 0.6 * SpreadOn - 0.05 * std::max(0, P.Tall - Set.GrandTallMen) + (bOwn ? 0.7 : 0.0);
						GrandOffer(std::move(P));
					}
		}

		if (B.bTanks && (GrandAsked == Grand::None ? GrandLast != Grand::Charge : GrandAsked == Grand::Charge))
		{
			// Ahead of the first of them and to the side, low: they come at the lens, and it turns with the first as she
			// passes.
			int First = B.Who.front();
			double Most = -1e9;
			for (size_t I = 0; I < B.Who.size(); ++I)
			{
				const double On = (B.At[I] - B.Middle).Dot(F);
				if (On > Most) { Most = On; First = B.Who[I]; }
			}
			const Vec Lead = GrandSpot(First, T);
			const double LeadCorn = 0.5 * (Sunk(First, 0.5 * Length) + Sunk(First, Length));
			std::vector<Vec> Leads, Middles;
			const double Knot = std::max(0.2, Soon(0.6)), Begin = T - Soon(LeadIn);
			const int Knots = static_cast<int>(std::ceil(Soon(Length + LeadIn + Tail + 1.0) / Knot)) + 4;
			for (int K = 0; K < Knots; ++K)
			{
				Leads.push_back(GrandSpot(First, Begin + (K - 1) * Knot));
				Vec Sum;
				for (const int I : Who) Sum = Sum + GrandSpot(I, Begin + (K - 1) * Knot);
				Middles.push_back(Sum * (1.0 / static_cast<double>(Who.size())));
			}
			for (const double Before : { 34.0, 55.0, 85.0, 125.0 })
				for (const double Aside : { 10.0, -10.0, 17.0, -17.0, 28.0, -28.0 })
					for (const double Lens : { 20.0, 15.0 })
					{
						GrandPlan P;
						P.Of = Grand::Charge;
						P.Group = (Aside > 0.0 ? 1 : 0) + static_cast<int>(Before) * 2;
						P.Block = B.Block;
						P.Lead = First;
						P.Length = Length;
						P.Lens = Lens;
						P.Who = Who;
						P.From = Begin;
						P.Knot = Knot;
						P.Eye = Lead + F * Before + R * Aside;
						P.Up = 1.3;
						// (the look between the first and the middle of them, all on her as she comes up to the lens)
						double Nearest = 1e9, Turned = 0.0;
						const double Began = std::atan2(Middles[1].X - P.Eye.X, Middles[1].Y - P.Eye.Y);
						for (size_t K = 0; K < Leads.size(); ++K)
						{
							const double Gap = LevelGap(Leads[K], P.Eye);
							Nearest = std::min(Nearest, Gap);
							const double On = LeadShare(Gap);
							Vec L = Middles[K] * (1.0 - On) + Leads[K] * On;
							// (each as far off as the other, so the turn is even: a direction, not a place between)
							const Vec A = (Middles[K] - P.Eye).Unit(), C = (Leads[K] - P.Eye).Unit();
							const Vec D = (A * (1.0 - On) + C * On).Unit();
							// (and short of her: the asks after what screens the picture look no farther than what it is of)
							// (how high it looks is laid with the eye's own height: GrandCharge)
							L = P.Eye + D * std::max(9.0, std::min(LevelGap(L, P.Eye), Gap - 6.0));
							L.Z = Floor + 1.4 + LevelGap(L, P.Eye) * TanOf(Lens) * 0.16;
							P.Looks.push_back(L);
							if (static_cast<double>(K) * Knot <= Soon(Length + LeadIn)) Turned = std::max(Turned, std::abs(std::remainder(std::atan2(D.X, D.Y) - Began, 2.0 * Pi)));
						}
						if (Nearest < 8.0 || Turned > 100.0 * Rad) continue;
						int In = 0, Close = 0, InOn = 0, CloseOn = 0, InMid = 0, CloseMid = 0;
						double Spread = 0.0, Deep = 1.0, SpreadOn = 0.0, DeepOn = 1.0;
						GrandHolds(P, 0.0, T, In, Close, Spread, Deep);
						GrandHolds(P, 0.5 * Length, T + Soon(0.5 * Length), InMid, CloseMid, SpreadOn, DeepOn);
						GrandHolds(P, Length, T + Soon(Length), InOn, CloseOn, SpreadOn, DeepOn);
						if (In < Set.GrandTanks || InMid < 2 || InOn < 1) continue;
						if (std::max(Close, std::max(CloseMid, CloseOn)) > Set.GrandNearTanks) continue;
						P.Vehicles = In;
						P.NearVehicles = std::max(Close, std::max(CloseMid, CloseOn));
						// (she comes near by its end, large and past; the rest behind her, not hid by her)
						P.Score = 0.7 * std::min(1.0, In / 6.0) + 0.9 * std::min(1.0, 14.0 / std::max(8.0, Nearest)) + 0.5 * std::min(1.0, Spread / 0.5) + 0.3 * std::min(1.0, Deep - 1.0) + 0.3 - 1.0 * LeadCorn - 0.7 * Corn;
						GrandOffer(std::move(P));
					}
		}
	}

	void Director::GrandWeighBarrage()
	{
		if (GrandAsked == Grand::None ? GrandLast == Grand::Barrage : GrandAsked != Grand::Barrage) return;
		const double T = GrandFor;
		const double Length = Set.GrandShort + 0.5 + 0.7 * GrandRoll() * std::max(0.0, Set.GrandLong - Set.GrandShort - 0.5);
		// The heavy rounds that land in its time, as far as they are known, and those of the last moments: with
		// Settings::bThere of the last six seconds, each worth half of one to come, for where they fell the next ones fall
		// (a live battle knows its rounds some seconds ahead, and in eight of them no place had three together in those).
		std::vector<Vec> Lands;
		const double From = T - Soon(Set.bThere ? 6.0 : 1.5), To = T + Soon(Length);
		auto It = std::lower_bound(Heavy.begin(), Heavy.end(), From, [this](int I, double V) { return Rec->Rounds[static_cast<size_t>(I)].L < V; });
		for (; It != Heavy.end() && Lands.size() < 90; ++It)
		{
			const LandFeed::Round& Rd = Rec->Rounds[static_cast<size_t>(*It)];
			if (Rd.L > To) break;
			Lands.push_back(Vec(Rd.X, Rd.Y, Rd.L >= T ? 1.0 : 0.0));
		}
		constexpr double Round = 65.0;
		// (a live battle knows its rounds only a little ahead: those few seconds must hold their share)
		const double Known = Rec->bLive && !Rec->bOver ? std::clamp((Rec->Fought - T) / std::max(0.1, To - T), 0.2, 1.0) : 1.0;
		const int Least = std::max(3, static_cast<int>(std::ceil(6.0 * Known)));
		RaySteps += static_cast<long>(Lands.size() * Lands.size() / 8);
		std::vector<std::pair<int, Vec>> Places;
		for (const Vec& P : Lands)
		{
			int N = 0, Past = 0;
			double X = 0.0, Y = 0.0;
			for (const Vec& Q : Lands)
				if (LevelGap(P, Q) < Round)
				{
					++(Q.Z > 0.5 ? N : Past);
					X += Q.X;
					Y += Q.Y;
				}
			if (Set.bThere && N >= 2) N += Past / 2;
			if (N < Least) continue;
			int All = 0;
			for (const Vec& Q : Lands) All += LevelGap(P, Q) < Round ? 1 : 0;
			Places.emplace_back(N, Vec(X / All, Y / All, 0.0));
		}
		std::stable_sort(Places.begin(), Places.end(), [](const std::pair<int, Vec>& A, const std::pair<int, Vec>& B) { return A.first > B.first; });
		std::vector<std::pair<int, Vec>> Apart;
		for (const auto& P : Places)
		{
			bool bNear = false;
			for (const auto& Q : Apart) bNear = bNear || LevelGap(P.second, Q.second) < 80.0;
			// (shells falling where only the guns know someone lies: the picture would tell the player)
			for (size_t K = 0; K < GrandHidden.size() && !bNear; ++K) bNear = LevelGap(P.second, GrandSpot(GrandHidden[K], T)) < 90.0;
			if (!bNear) Apart.push_back(P);
			if (Apart.size() >= 3) break;
		}
		std::vector<GrandPlace> Of;
		for (const auto& P : Apart)
		{
			Of.emplace_back();
			Of.back().Mid = P.second;
			Of.back().Count = 0.9 * std::min(1.0, P.first / 10.0);
		}
		GrandOver(Grand::Barrage, Length, Of);
	}

	void Director::GrandWeighBlaze()
	{
		if (!Here.Blazes || (GrandAsked == Grand::None ? GrandLast == Grand::Blaze : GrandAsked != Grand::Blaze)) return;
		const double Length = Set.GrandShort + 1.0 + 0.6 * GrandRoll() * std::max(0.0, Set.GrandLong - Set.GrandShort - 1.0);
		std::vector<World::Blaze> Burn;
		Here.Blazes(Burn);
		std::stable_sort(Burn.begin(), Burn.end(), [](const World::Blaze& A, const World::Blaze& B) { return A.Strong > B.Strong; });
		const Vec Goes(Rec->Weather.bWind ? Rec->Weather.WindX : 2.6, Rec->Weather.bWind ? Rec->Weather.WindY : 1.2, 0.0); // (as the effects' smoke drifts)
		std::vector<GrandPlace> Of;
		for (const World::Blaze& F : Burn)
		{
			// (one fire's stretches are one place)
			bool bHas = F.Strong < 0.35;
			for (const GrandPlace& P : Of) bHas = bHas || LevelGap(P.Mid, Vec(F.X, F.Y, 0.0)) < 60.0;
			if (bHas || Of.size() >= 3) continue;
			double Strong = 0.0, X = 0.0, Y = 0.0, Span = 0.0;
			for (const World::Blaze& Q : Burn)
				if (std::hypot(Q.X - F.X, Q.Y - F.Y) < 60.0)
				{
					Strong += Q.Strong;
					X += Q.Strong * Q.X;
					Y += Q.Strong * Q.Y;
				}
			GrandPlace P;
			P.Mid = Vec(X / Strong, Y / Strong, 0.0);
			for (const World::Blaze& Q : Burn)
				if (std::hypot(Q.X - F.X, Q.Y - F.Y) < 60.0) Span = std::max(Span, std::hypot(Q.X - P.Mid.X, Q.Y - P.Mid.Y) + Q.Wide);
			bool bHidden = false;
			for (size_t K = 0; K < GrandHidden.size() && !bHidden; ++K) bHidden = LevelGap(P.Mid, GrandSpot(GrandHidden[K], GrandFor)) < 60.0;
			if (bHidden) continue;
			P.Count = 0.9 * std::min(1.0, Strong / 1.6);
			P.Wide = std::clamp(2.4 * Span, 34.0, 70.0);
			P.Near = 24.0 + Span;
			P.Far = 190.0;
			P.Best = 70.0;
			P.Smoke = Goes.Length() > 0.3 ? Goes.Unit() : Vec();
			Of.push_back(P);
		}
		GrandOver(Grand::Blaze, Length, Of);
	}

	void Director::GrandOver(Grand Of, double Length, const std::vector<GrandPlace>& Places)
	{
		if (Places.empty()) return;
		const double T = GrandFor;
		// His men who could stand between: up or on a knee, or in a trench, within reach of one of the places.
		struct Man { Vec At; double Top = 1.75; int Track = -1; };
		std::vector<Man> His;
		for (size_t I = 0; I < Rec->Tracks.size(); ++I)
		{
			const LandFeed::Track& Tr = Rec->Tracks[I];
			if (Tr.bTwin || KindOf(I) != 0 || Tr.At.empty() || Tr.Start() > T || (Tr.Fell >= 0.0 && Tr.Fell <= T + 1.0) || (Tr.Out >= 0.0 && Tr.Out <= T + 2.0)) continue;
			const LandFeed::Block* const B = BlockOfTrack(static_cast<int>(I));
			if (!B || B->Side != Set.Own) continue;
			const Vec At = GrandSpot(static_cast<int>(I), T);
			bool bReach = false;
			for (const GrandPlace& P : Places) bReach = bReach || (LevelGap(At, P.Mid) < P.Far && LevelGap(At, P.Mid) > P.Near - 10.0);
			if (!bReach) continue;
			const LandFeed::Change* const C = LandFeed::ChangeAt(Tr, T);
			if (C && C->Pose == "mounted") continue;
			His.push_back({ At, Reaches(C), static_cast<int>(I) });
		}
		RaySteps += static_cast<long>(Rec->Tracks.size() / 4);
		for (const GrandPlace& Place : Places)
		{
			const Vec Mid = Place.Mid;
			const double Floor = HeightAt(Mid.X, Mid.Y), Count = Place.Count;
			auto Lay = [&](GrandPlan& P)
			{
				const double Dist = LevelGap(P.Eye, Mid);
				P.Of = Of;
				P.Length = Length;
				P.From = T;
				P.Aim = Vec(Mid.X, Mid.Y, Floor + 5.0);
				P.Heading0 = P.Heading1 = std::atan2(Mid.X - P.Eye.X, Mid.Y - P.Eye.Y);
				// (the bursts' feet a little under the middle, room for what they throw up)
				P.Pitch0 = P.Pitch1 = std::atan2(Floor + Dist * TanOf(P.Lens) * 0.18 - (HeightAt(P.Eye.X, P.Eye.Y) + P.Up), Dist);
			};
			// Over his men's helmets: behind a few who stand together with the bursts beyond them.
			struct Post { double Score = 0.0; Vec At; double Top = 1.75, Own = 1.75; int Mates = 0; std::vector<int> Who; };
			std::vector<Post> Stands;
			// (at most some four dozen of them asked who stands with them: a live battle has a thousand and more)
			const size_t Every = std::max<size_t>(1, (His.size() + 47) / 48);
			for (size_t I = 0; I < His.size(); I += Every)
			{
				const Man& M = His[I];
				const double Dist = LevelGap(M.At, Mid);
				if (Dist < Place.Near || Dist > Place.Far) continue;
				const Vec Way1 = (Mid - M.At).Unit(), Side1(Way1.Y, -Way1.X, 0.0);
				if (Way1.Dot(Place.Smoke) < -0.5) continue; // (its smoke would come over them and the lens)
				Post S;
				S.At = M.At;
				S.Own = M.Top;
				S.Who.push_back(M.Track);
				for (const Man& Q : His)
				{
					const Vec D = Q.At - M.At;
					const double On = D.Dot(Way1), Off = std::abs(D.Dot(Side1));
					if (On < -3.0 || On > 26.0 || Off > 4.0 + 0.4 * On) continue;
					++S.Mates;
					S.Top = std::max(S.Top == 1.75 ? 0.0 : S.Top, Q.Top);
					if (Q.Track != M.Track && S.Who.size() < 8) S.Who.push_back(Q.Track);
				}
				if (S.Mates < 3) continue;
				S.Score = 0.5 * std::min(1.0, S.Mates / 8.0) + 0.5 * std::min(1.0, Place.Best / Dist);
				Stands.push_back(S);
			}
			RaySteps += static_cast<long>(His.size() * std::min<size_t>(His.size(), 48) / 60);
			const auto Better = [](const Post& A, const Post& B) { return A.Score > B.Score; };
			std::stable_sort(Stands.begin(), Stands.end(), Better);
			// (men in tall corn are helmets at most, and soon nothing: those on open ground first. Of the best alone, for asking
			// what grows somewhere is dear)
			if (Stands.size() > 16) Stands.resize(16);
			for (Post& S : Stands)
				if (Here.Crop)
				{
					S.Score -= 0.6 * std::clamp(1.0 - (S.Own - CropAt(S.At.X, S.At.Y)) / 1.2, 0.0, 1.0);
					RaySteps += 24;
				}
			std::stable_sort(Stands.begin(), Stands.end(), Better);
			std::vector<Post> Few;
			for (const Post& S : Stands)
			{
				bool bNear = false;
				for (const Post& Q : Few) bNear = bNear || LevelGap(S.At, Q.At) < 14.0;
				if (!bNear) Few.push_back(S);
				if (Few.size() >= 7) break;
			}
			for (const Post& S : Few)
				for (const double Behind : { 6.5, 9.5 })
				for (const int Across : { 0, 1, -1 })
				{
					const Vec Way1 = (Mid - S.At).Unit();
					GrandPlan P;
					P.Eye = S.At - Way1 * Behind + Vec(Way1.Y, -Way1.X, 0.0) * (2.3 * Across);
					P.Up = std::max(1.0, S.Top + 0.25);
					const double Dist = LevelGap(P.Eye, Mid);
					P.Lens = std::clamp(2.0 * std::atan(Place.Wide / Dist / Aspect) / Rad, 14.0, 34.0);
					P.Drift = Way1 * 0.25;
					Lay(P);
					P.Men = S.Mates;
					P.Fore = S.Who;
					P.Group = 3 * static_cast<int>(&S - Few.data()) + Across + 1 + 40 * static_cast<int>(&Place - Places.data());
					P.Score = Count + S.Score + 0.6;
					GrandOffer(std::move(P));
				}
			// (a field on fire with nobody before it is a picture without the battle)
			if (Of == Grand::Blaze) continue;
			// A slow push in, from his own side of it.
			Vec Rear;
			for (const Man& M : His) Rear = Rear + M.At;
			Rear = His.empty() ? Mid - Level(Set.Own == 0 ? 0.0 : Pi) * 150.0 : Rear * (1.0 / static_cast<double>(His.size()));
			const Vec Out = LevelGap(Rear, Mid) > 5.0 ? (Rear - Mid).Unit() : Level(Set.Own == 0 ? Pi : 0.0);
			const double Way = std::atan2(Out.X, Out.Y);
			for (const double Aside : { 0.0, 25.0, -25.0, 50.0, -50.0 })
				for (const double Far : { 150.0, 195.0 })
				{
					GrandPlan P;
					P.Eye = Mid + Level(Way + Aside * Rad) * Far;
					P.Up = 3.4;
					P.Lens = Far < 170.0 ? 23.0 : 18.0;
					P.Drift = (Mid - P.Eye).Unit() * 1.7;
					P.Group = 30 + static_cast<int>((Aside + 50.0) / 25.0) + 40 * static_cast<int>(&Place - Places.data());
					Lay(P);
					P.Score = Count + 0.35 - 0.004 * std::abs(Aside);
					GrandOffer(std::move(P));
				}
		}
	}

	double Director::LeadShare(double Gap)
	{
		return 0.35 + 0.65 * Smooth((60.0 - Gap) / 45.0);
	}

	void Director::GrandCharge(GrandPlan& P) const
	{
		// How high a charge looks: at the tanks' own height as the eye sees it from where it stands, a little of the picture
		// over them. (By the ground under their middle, raised by how far off the look's place is, which is much nearer than
		// they are: where the ground there stood 1.6 m over the lens's, it looked over their turrets.)
		for (size_t K = 0; K < P.Looks.size(); ++K)
		{
			const double At = P.From + (static_cast<double>(K) - 1.0) * P.Knot;
			const Vec Lead = GrandSpot(P.Lead, At);
			Vec Middle;
			for (const int I : P.Who) Middle = Middle + GrandSpot(I, At);
			Middle = Middle * (1.0 / static_cast<double>(std::max<size_t>(1, P.Who.size())));
			const auto UpTo = [&](const Vec& Q) { return std::atan2(HeightAt(Q.X, Q.Y) + 1.4 - P.Eye.Z, std::max(4.0, LevelGap(Q, P.Eye))); };
			const double On = LeadShare(LevelGap(Lead, P.Eye));
			Vec& L = P.Looks[K];
			L.Z = P.Eye.Z + LevelGap(L, P.Eye) * std::tan(UpTo(Middle) * (1.0 - On) + UpTo(Lead) * On + std::atan(0.16 * TanOf(P.Lens)));
		}
		RaySteps += static_cast<long>(P.Looks.size() * (P.Who.size() / 8 + 2));
	}

	void Director::GrandLay(GrandPlan& P) const
	{
		// The eye's height for the whole of its way: over the ground under and round every part of it while it is low, over
		// the corn there, one height, so that nothing of the field is felt in it.
		double Ground = -1e9;
		for (double Real = 0.0; Real <= P.Length + Tail; Real += 1.5)
		{
			const double U = Smooth(Real / P.Length);
			// (a rise's way off the ground is its own)
			if (P.Move.Z * U > 2.5) break;
			const Vec At = P.Eye + P.Drift * Real + P.Move * U;
			const double Corn = CropAt(At.X, At.Y);
			const double Low = KeepAbove(Vec(At.X, At.Y, -1e6), 0.0).Z;
			Ground = std::max(Ground, std::max(Low + P.Up, HeightAt(At.X, At.Y) + (Corn > 0.0 ? Corn + 0.45 : 0.0)) - P.Move.Z * U);
		}
		P.Eye.Z = Ground;
	}

	bool Director::GrandSees(const Vec& Eye, const Vec& At, int Except) const
	{
		const Vec Way = At - Eye;
		const double Long = Way.Length();
		if (Long < 4.0) return true;
		const Vec Dir = Way * (1.0 / Long);
		for (double D = 2.0; D < Long - 3.0; D += D < 40.0 ? 1.2 : 2.0)
		{
			const Vec P = Eye + Dir * D;
			++RaySteps;
			if (P.Z < HeightAt(P.X, P.Y) - 0.15) return false;
			if (Here.Solid && Here.Solid(P, Except) == 2) return false;
		}
		return true;
	}

	bool Director::OverCrop(const Vec& Eye, const Vec& At) const
	{
		if (!Here.Crop) return true;
		const Vec Way = At - Eye;
		const double Long = LevelGap(Eye, At);
		for (double D = 1.0; D < Long - 0.6; D += std::max(0.8, 0.07 * D))
		{
			const Vec P = Eye + Way * (D / Long);
			RaySteps += 12;
			// (the ears stand apart: a hand's height of them hides nobody)
			if (P.Z < HeightAt(P.X, P.Y) + CropAt(P.X, P.Y) - 0.12) return false;
		}
		return true;
	}

	bool Director::GrandSeesPlace(const GrandPlan& P) const
	{
		// (the ground there or what stands up from it, at three places across the bursts)
		const Vec& E = P.Eye;
		const Vec To = (P.Aim - E).Unit(), Side1(To.Y, -To.X, 0.0);
		int Seen = 0;
		for (const double Off : { 0.0, -30.0, 30.0 }) Seen += GrandSees(E, P.Aim + Side1 * Off - Vec(0.0, 0.0, 2.0), -1) && !SmokeBetween(E, P.Aim + Side1 * Off, GrandFor) ? 1 : 0;
		if (Seen < 2) return false;
		// (a burning field's flames, two metres over its ground, over the corn between: from behind a rise only its smoke
		// stood in the picture)
		const Vec Foot = P.Aim - Vec(0.0, 0.0, 3.0);
		return P.Of != Grand::Blaze || (GrandSees(E, Foot, -1) && OverCrop(E, Foot));
	}

	int Director::GrandParts(const GrandPlan& P) const
	{
		// (the start and the cheap asks, then a part for each second and a half of its way, then what it is of in sight: with
		// Settings::bFindMen over its whole length, in two parts)
		return 2 + static_cast<int>(std::ceil((P.Length + Tail) / 1.5)) + (Set.bFindMen && !OfPlace(P.Of) ? 2 : 1);
	}

	bool Director::GrandFits(GrandPlan& P, int Part, double Battle) const
	{
		(void)Battle;
		const int Parts = GrandParts(P);
		const double T = GrandFor, Whole = P.Length + Tail;
		if (Part == 0)
		{
			for (const double Real : { 0.0, Whole })
			{
				const Vec At = P.Eye + P.Drift * Real;
				if (At.X < 4.0 || At.Y < 4.0 || At.X > Rec->Ground.W - 4.0 || At.Y > Rec->Ground.H - 4.0) return false;
			}
			GrandLay(P);
			if (P.Of == Grand::Charge) GrandCharge(P);
			// (a barrage's pitch from the height it was laid at)
			if (OfPlace(P.Of))
			{
				const double Dist = LevelGap(P.Eye, P.Aim);
				P.Pitch0 = P.Pitch1 = std::atan2(P.Aim.Z - 5.0 + Dist * TanOf(P.Lens) * 0.18 - P.Eye.Z, Dist);
				// (asked first: among hedges most of them fail by it, and the look for one went by in flying their ways)
				if (!GrandSeesPlace(P)) return false;
			}
			// (where a shot was left for a dark picture: not again)
			for (const Vec& Was : DarkSpots)
				if (LevelGap(Was, P.Eye) < Set.DarkClear) return false;
			// (no one the player has not found in the middle of the picture)
			for (int K = 0; K <= 5 && !GrandHidden.empty(); ++K)
			{
				Pose Seen;
				const double Real = P.Length * K / 5.0;
				GrandPose(P, Real, T + Soon(Real), Seen.Eye, Seen.Look);
				Seen.Fov = P.Lens;
				RaySteps += static_cast<long>(GrandHidden.size() / 4);
				for (const int H : GrandHidden)
				{
					const Vec Spot = GrandSpot(H, T + Soon(Real));
					if (LevelGap(Spot, Seen.Eye) < 450.0 && InPicture(Seen, Vec(Spot.X, Spot.Y, HeightAt(Spot.X, Spot.Y) + 1.0), 0.65)) return false;
				}
			}
			// (a tank's end known to come in its time out of its picture would take the film from it)
			for (const int V : Vehicles)
			{
				const LandFeed::Track& Tr = Rec->Tracks[static_cast<size_t>(V)];
				if (Tr.bTwin || Tr.Fell < T || Tr.Fell > T + Soon(P.Length) || HiddenNow(V)) continue;
				Pose Seen;
				GrandPose(P, OnScreen(Tr.Fell - T), Tr.Fell, Seen.Eye, Seen.Look);
				Seen.Fov = P.Lens;
				const Vec At = GrandSpot(V, Tr.Fell);
				if (!InPicture(Seen, Vec(At.X, At.Y, HeightAt(At.X, At.Y) + 1.0), 0.9)) return false;
			}
			// How its picture swings: no faster than the eye follows through that lens.
			Vec Was;
			for (double Real = 0.0; Real <= P.Length; Real += 0.2)
			{
				Vec E, L;
				GrandPose(P, Real, T + Soon(Real), E, L);
				const Vec Way = (L - E).Unit();
				if (Real > 0.0 && std::acos(std::clamp(Way.Dot(Was), -1.0, 1.0)) / 0.2 > (P.Of == Grand::Charge ? 0.95 : 0.5) * P.Lens * Rad) return false;
				Was = Way;
			}
			return true;
		}
		if (Part == 1)
		{
			// No man walking into the lens while it is down among them, no vehicle within reach of it, no shell at it.
			constexpr int Many = 25;
			Vec Eyes[Many];
			double Times[Many];
			for (int K = 0; K < Many; ++K)
			{
				Vec L;
				const double Real = Whole * K / (Many - 1);
				Times[K] = T + Soon(Real);
				GrandPose(P, Real, Times[K], Eyes[K], L);
				if (LensBurst(Eyes[K], L, P.Lens, Times[K] - Soon(0.6 * Whole / (Many - 1)), Times[K] + Soon(0.6 * Whole / (Many - 1)), -1, nullptr) || InCloud(Eyes[K], Times[K])) return false;
				if (Eyes[K].Z - HeightAt(Eyes[K].X, Eyes[K].Y) < 5.0)
					for (const int V : Vehicles)
						if (LevelGap(GrandSpot(V, Times[K]), Eyes[K]) < 7.0) return false;
			}
			// (nor close under it: a lens a hand over a helmet counts as one among them)
			for (Vec& Low : Eyes) Low.Z -= 0.2;
			if (Crossing(Eyes, Times, Many, -1, std::max(Set.ManClear, Set.CrossClear) + 0.3)) return false;
			// (a long lens looks through nothing's smoke near it: the bursts of the last seconds before what it is of)
			if (P.Lens < 26.0 && P.Of != Grand::Barrage)
			{
				Pose Seen;
				GrandPose(P, 0.0, T, Seen.Eye, Seen.Look);
				Seen.Fov = P.Lens;
				const double Far = LevelGap(Seen.Eye, Seen.Look);
				int Near = 0;
				auto It = std::lower_bound(Heavy.begin(), Heavy.end(), T - Soon(8.0), [this](int I, double V) { return Rec->Rounds[static_cast<size_t>(I)].L < V; });
				for (; It != Heavy.end(); ++It)
				{
					const LandFeed::Round& Rd = Rec->Rounds[static_cast<size_t>(*It)];
					if (Rd.L > T + Soon(0.6 * P.Length)) break;
					const Vec At(Rd.X, Rd.Y, HeightAt(Rd.X, Rd.Y) + 2.0);
					if (LevelGap(At, Seen.Eye) < 0.6 * Far && InPicture(Seen, At, 1.1) && ++Near > 1) return false;
				}
			}
			return true;
		}
		const bool bWhole = Set.bFindMen && !OfPlace(P.Of);
		if (Part < Parts - (bWhole ? 2 : 1))
		{
			// Its way, a second and a half apart: the lens clear, the picture open.
			const double Real = std::min(Whole, (Part - 2) * 1.5);
			Vec E, L;
			GrandPose(P, Real, T + Soon(Real), E, L);
			const double Over = E.Z - HeightAt(E.X, E.Y);
			if (KeepAbove(E, 0.9).Z > E.Z + 0.02) return false;
			if (Over < 12.0 && Here.Free && !Here.Free(E)) return false;
			// (and between two of them: a push of 1.7 m a second went through a hedge's bank, clear of it at both ends)
			for (const double On : { 0.5, 1.0 })
			{
				Vec To, There;
				GrandPose(P, Real + On, T + Soon(Real + On), To, There);
				if (Over < 12.0 && Here.Free && Real + On < Whole && !Here.Free(To)) return false;
			}
			// (a smoke round's screen before it, of those known)
			if (SmokeWall(E, L, P.Lens, T + Soon(Real))) return false;
			if (!RoomAt(E, -1)) return false;
			if (Over < 9.0 && (BlockedShare(E, L, P.Lens, -1, Set.BlockedMost) > Set.BlockedMost || EdgeShare(E, L, P.Lens, -1) > Set.EdgeMost)) return false;
			// (a wide lens low under a crown: its leaves fill the top of the picture and cost the most of all)
			if (P.Lens > 26.0 && Over < 8.0 && Here.Solid)
				for (const double High : { 3.0, 6.0, 9.0, 12.0 })
					for (const double On : { 0.0, 6.0 })
					{
						Vec Way = L - E;
						Way.Z = 0.0;
						if (Here.Solid(E + Way.Unit() * On + Vec(0.0, 0.0, High), -1) == 2) return false;
					}
			return ScreenShare(E, L, P.Lens, -1, Set.ScreenMost) <= Set.ScreenMost;
		}
		// What it is of in sight, as it begins and halfway on; with Settings::bFindMen a quarter on and near its end too, and
		// clear of hedges, houses and woods, no smaller than FindGrand (four tanks driving behind a wood were seen at the two
		// moments asked, between its trunks, and the rest of the nine seconds was trees; a rise looked after a company 340 m
		// off, seven lines of 1,080 tall). The rise may begin with a hedge before most of them.
		if (OfPlace(P.Of))
		{
			// (the place itself was asked for as it was laid: GrandSeesPlace. And his men before them, not sunk in corn nor under the picture's edge: two as it begins, one a third on)
			for (const double Real : { 0.3, 0.35 * P.Length })
			{
				if (P.Fore.empty()) break;
				Pose Then;
				GrandPose(P, Real, T + Soon(Real), Then.Eye, Then.Look);
				Then.Fov = P.Lens;
				int Shown = 0;
				for (const int I : P.Fore)
				{
					const Vec At = GrandSpot(I, T + Soon(Real));
					const double Top = Reaches(LandFeed::ChangeAt(Rec->Tracks[static_cast<size_t>(I)], T + Soon(Real)));
					// (a hand's height under his helmet's top; and a hand's height of him over what grows there)
					const Vec Head(At.X, At.Y, HeightAt(At.X, At.Y) + Top - 0.2);
					if (!InPicture(Then, Head, 0.95) || CropAt(At.X, At.Y) > Top - 0.3) continue;
					RaySteps += 24;
					// (nor behind the corn before him: his chest over it, where he stands or kneels)
					Shown += GrandSees(Then.Eye, Head, I) && OverCrop(Then.Eye, Head - Vec(0.0, 0.0, Top > 0.9 ? 0.4 : 0.0)) ? 1 : 0;
				}
				if (Shown < (Real < 1.0 ? 2 : 1)) return false;
			}
			return true;
		}
		const bool bLater = bWhole && Part == Parts - 1;
		for (const double Real : { bLater ? 0.25 * P.Length : 0.3, (bLater ? 0.9 : 0.55) * P.Length })
		{
			Pose Seen;
			GrandPose(P, Real, T + Soon(Real), Seen.Eye, Seen.Look);
			Seen.Fov = P.Lens;
			int In = 0, Clear = 0;
			const size_t Every = std::max<size_t>(1, P.Who.size() / 10);
			for (size_t I = 0; I < P.Who.size(); I += Every)
			{
				const int Who = P.Who[I];
				const Vec Spot = GrandSpot(Who, T + Soon(Real));
				const Vec At(Spot.X, Spot.Y, HeightAt(Spot.X, Spot.Y) + (IsVehicleAt(static_cast<size_t>(Who)) ? 2.0 : 1.3));
				if (!InPicture(Seen, At, 1.0)) continue;
				// (a charge's tank from her tracks to her turret's top)
				if (bWhole && P.Of == Grand::Charge && (!InPicture(Seen, At - Vec(0.0, 0.0, 1.7), 0.98) || !InPicture(Seen, At + Vec(0.0, 0.0, 0.4), 0.98))) continue;
				++In;
				if (bWhole)
				{
					// (nor sunk in what grows there)
					const double High = IsVehicleAt(static_cast<size_t>(Who)) ? 2.4 : 1.75;
					if (CropAt(Spot.X, Spot.Y) > 0.62 * High || SmokeBetween(Seen.Eye, At, T + Soon(Real))) continue;
					if (High < (bGrandLong ? 0.67 : 1.0) * Set.FindGrand * 2.0 * LevelGap(Seen.Eye, At) * TanOf(P.Lens) || (Here.Open && !Here.Open(Seen.Eye, At))) continue;
				}
				Clear += GrandSees(Seen.Eye, At, Who) ? 1 : 0;
			}
			// (where none was found for long, hedges stand before some of any line there is: two men in five will do)
			const int Of100 = bWhole && P.Of == Grand::Rise && Real < 0.5 * P.Length ? 30 : bGrandLong ? 40 : bWhole && Real > 0.3 ? 50 : 60;
			if (P.Of == Grand::Charge ? Clear < (bWhole && Real < 0.6 * P.Length ? 2 : std::min(2, In)) || In < 1 : (In < 2 || Clear * 100 < In * Of100)) return false;
		}
		return true;
	}

	// ---- The camera there first (Settings::bThere)

	void Director::ThereGuns(double Battle, double Real)
	{
		// The tanks' guns that fire in a few seconds, the best of them by what they do and by who has not been seen of late.
		// (and every tank that has fired in the last eight battle seconds or is about to: the tanks' turn goes to those first)
		const double From = Battle + Soon(Set.ThereFrom), To = Battle + Soon(Set.ThereTo);
		const size_t First = Theres.size();
		auto It = std::lower_bound(Rec->Rounds.begin(), Rec->Rounds.end(), Battle - 8.0, [](const LandFeed::Round& R, double T) { return R.T < T; });
		for (; It != Rec->Rounds.end() && It->T <= Battle + Soon(8.0); ++It)
		{
			const LandFeed::Round& R = *It;
			if (R.W != "tank" && R.W != "at") continue;
			const int Who = TrackOfShooter(R.By, R.K, R.J);
			if (Who < 0 || KindOf(static_cast<size_t>(Who)) != KindTank) continue;
			GunsNow.push_back(Who);
			if (R.T < From || R.T > To) continue;
			const LandFeed::Track& Tr = Rec->Tracks[static_cast<size_t>(Who)];
			if (Tr.bTwin || Tr.Start() > Battle || (Tr.Fell >= 0.0 && Tr.Fell < R.L + Soon(1.0)) || (Tr.Out >= 0.0 && Tr.Out < R.L + Soon(1.0))) continue;
			if (HiddenNow(Who) || OffRide(Who)) continue;
			const LandFeed::Spot S = LandFeed::SpotAt(Tr, R.T);
			const double Far = std::hypot(R.X - S.X, R.Y - S.Y);
			const LandFeed::Block* B = BlockOfTrack(Who);
			Moment M;
			M.Of = Awaited::Gun;
			M.Who = Who;
			M.T = R.T;
			M.Land = std::max(R.T, R.L);
			M.Aim = Vec(R.X, R.Y, HeightAt(R.X, R.Y));
			M.bKill = R.R == LandFeed::Result::Kill;
			M.bAim = Far < 450.0;
			M.Score = 10.0 + (M.bKill ? 14.0 : R.R != LandFeed::Result::Miss ? 6.0 : 0.0) + (Far < 350.0 ? 4.0 : 0.0)
				+ (Real - ShownAt[static_cast<size_t>(Who)] > 45.0 ? 8.0 : 0.0) + (Who == Subject ? -8.0 : 0.0)
				+ (B && B->Side != LastTankSide ? 6.0 : 0.0) + Roll() * 6.0;
			// (one of each tank's)
			bool bHad = false;
			for (size_t K = First; K < Theres.size() && !bHad; ++K)
				if (Theres[K].Who == Who)
				{
					bHad = true;
					if (M.Score > Theres[K].Score) Theres[K] = M;
				}
			if (!bHad) Theres.push_back(M);
		}
		std::sort(GunsNow.begin(), GunsNow.end());
		GunsNow.erase(std::unique(GunsNow.begin(), GunsNow.end()), GunsNow.end());
		std::stable_sort(Theres.begin() + static_cast<std::ptrdiff_t>(First), Theres.end(), [](const Moment& A, const Moment& B) { return A.Score > B.Score; });
		if (Theres.size() > First + 3) Theres.resize(First + 3);
	}

	void Director::ThereBursts(double Battle, double Real)
	{
		const double From = Battle + Soon(Set.ThereFrom), To = Battle + Soon(Set.ThereTo);
		const size_t First = Theres.size();
		std::vector<Moment> Found;
		// (the men who go down in that time)
		std::vector<Moment> Falls;
		for (const LandFeed::Track& Tr : Rec->Tracks)
		{
			if (Tr.Fell < From || Tr.Fell > To || Tr.bTwin || Tr.IsVehicle()) continue;
			const LandFeed::Spot S = LandFeed::SpotAt(Tr, Tr.Fell);
			Moment M;
			M.T = Tr.Fell;
			M.Aim = Vec(S.X, S.Y, 0.0);
			Falls.push_back(M);
			if (Falls.size() >= 60) break;
		}
		// (heavy shells, one of those that land together)
		auto It = std::lower_bound(Heavy.begin(), Heavy.end(), From, [this](int I, double T) { return Rec->Rounds[static_cast<size_t>(I)].L < T; });
		for (; It != Heavy.end(); ++It)
		{
			const LandFeed::Round& R = Rec->Rounds[static_cast<size_t>(*It)];
			if (R.L > To) break;
			if (R.W != "gun" && R.W != "mortar") continue;
			Moment M;
			M.Of = Awaited::Burst;
			M.T = M.Land = R.L;
			M.Aim = Vec(R.X, R.Y, HeightAt(R.X, R.Y));
			M.bKill = R.R == LandFeed::Result::Kill;
			M.bAim = true;
			M.Score = (R.W == "gun" ? 5.0 : 2.0) + (M.bKill ? 5.0 : 0.0);
			bool bWith = false;
			for (Moment& Q : Found)
				if (LevelGap(Q.Aim, M.Aim) < 14.0 && std::abs(Q.T - M.T) < 0.8)
				{
					Q.Score += 1.5 + (M.bKill ? 5.0 : 0.0);
					Q.bKill = Q.bKill || M.bKill;
					bWith = true;
					break;
				}
			if (!bWith) Found.push_back(M);
		}
		// (best where it throws men down)
		for (Moment& Q : Found)
			for (const Moment& F : Falls)
				if (F.T > Q.T - 0.3 && F.T < Q.T + 0.8 && LevelGap(F.Aim, Q.Aim) < 14.0) Q.Score += 3.0;
		// (and men who go down close together: three or more within 15 m of one another)
		for (const Moment& F : Falls)
		{
			int N = 0;
			Vec Mid;
			double Last = F.T;
			for (const Moment& Q : Falls)
				if (LevelGap(Q.Aim, F.Aim) < 15.0 && Q.T >= F.T)
				{
					++N;
					Mid = Mid + Q.Aim;
					Last = std::max(Last, Q.T);
				}
			if (N < 3) continue;
			Moment M;
			M.Of = Awaited::Mown;
			M.T = F.T;
			M.Land = Last;
			M.Aim = Vec(Mid.X / N, Mid.Y / N, HeightAt(Mid.X / N, Mid.Y / N));
			M.bKill = M.bAim = true;
			M.Score = 4.0 * N;
			Found.push_back(M);
		}
		RaySteps += static_cast<long>(Rec->Tracks.size() / 32 + Falls.size() * Falls.size() / 24);
		std::stable_sort(Found.begin(), Found.end(), [](const Moment& A, const Moment& B) { return A.Score > B.Score; });
		if (Found.size() > static_cast<size_t>(Set.ThereMost)) Found.resize(static_cast<size_t>(Set.ThereMost));
		for (const Moment& M : Found) Theres.push_back(M);
		if (Theres.size() == First) return;
		ThereMen(Battle, First);
		for (size_t K = First; K < Theres.size(); ++K) Theres[K].Score += Roll() * 4.0 - (Theres[K].Who == Subject || (Theres[K].Who >= 0 && Real - ShownAt[static_cast<size_t>(Theres[K].Who)] < 20.0) ? 4.0 : 0.0);
		std::stable_sort(Theres.begin() + static_cast<std::ptrdiff_t>(First), Theres.end(), [](const Moment& A, const Moment& B) { return A.Score > B.Score; });
		if (Theres.size() > First + 3) Theres.resize(First + 3);
	}

	void Director::ThereMen(double Battle, size_t First)
	{
		// (one walk over the men for all of them: who stands 8 to 40 m from each as it happens, best some 18 m)
		const size_t N = Theres.size() - First;
		std::vector<double> Best(N, 1e9);
		std::vector<int> Near(N, 0);
		const double Seen = Soon(1.5);
		for (size_t I = 0; I < Rec->Tracks.size(); ++I)
		{
			const LandFeed::Track& Tr = Rec->Tracks[I];
			if (Tr.bTwin || KindOf(I) != 0 || Tr.Start() > Battle || (Tr.Fell >= 0.0 && Tr.Fell <= Battle)) continue;
			const LandFeed::Spot Now0 = LandFeed::SpotAt(Tr, Battle);
			for (size_t K = 0; K < N; ++K)
			{
				Moment& M = Theres[First + K];
				if (std::abs(Now0.X - M.Aim.X) > 60.0 || std::abs(Now0.Y - M.Aim.Y) > 60.0) continue;
				const LandFeed::Spot S = LandFeed::SpotAt(Tr, M.T);
				const double Gap = std::hypot(S.X - M.Aim.X, S.Y - M.Aim.Y);
				if (Gap < 30.0) ++Near[K];
				if (Gap < 8.0 || Gap > 40.0) continue;
				if ((Tr.Fell >= 0.0 && Tr.Fell < M.Land + Seen) || (Tr.Out >= 0.0 && Tr.Out < M.Land + Soon(4.0))) continue;
				const LandFeed::Change* C = LandFeed::ChangeAt(Tr, Battle);
				if (C && C->Pose == "mounted") continue;
				const double Off = std::abs(Gap - 18.0) + (C && Reaches(C) < 1.0 ? 9.0 : 0.0);
				if (Off >= Best[K] || HiddenNow(static_cast<int>(I)) || OffRide(static_cast<int>(I)) || LostInGrowth(I, Battle)) continue;
				Best[K] = Off;
				M.Who = static_cast<int>(I);
			}
		}
		RaySteps += static_cast<long>(Rec->Tracks.size() / 8);
		for (size_t K = 0; K < N; ++K) Theres[First + K].Score += 0.5 * std::min(Near[K], 16);
		Theres.erase(std::remove_if(Theres.begin() + static_cast<std::ptrdiff_t>(First), Theres.end(), [](const Moment& M) { return M.Who < 0; }), Theres.end());
	}

	void Director::ThereOptions(double Battle, double Real, bool bTanksTurn, bool bFighting)
	{
		if (bTanksTurn) ThereGuns(Battle, Real);
		if (Theres.empty() && Roll() < Set.ThereShare) ThereBursts(Battle, Real);
		// (no shell coming among men: a gun after all, unless the last shot was a tank's)
		if (Theres.empty() && !bTanksTurn && bFighting && !(!Recent.empty() && (Recent.back() == Kind::Tank || Recent.back() == Kind::Track)) && Roll() < 0.5) ThereGuns(Battle, Real);
		for (size_t K = 0; K < Theres.size(); ++K)
		{
			const Moment& M = Theres[K];
			Option Op;
			Op.K = Kind::Watch;
			Op.Who = M.Who;
			Op.There = static_cast<int>(K);
			if (M.Of == Awaited::Gun)
			{
				// Over her, toward what she fires at; or off her front, her gun flashing past the lens; or across the picture.
				const double Throw = Roll();
				const int Style = M.bAim && (M.bKill || Throw < 0.4) ? 0 : Throw < 0.78 ? 1 : 2;
				Op.Style = Style;
				if (Style == 2) Op.K = Kind::Track;
				Options.push_back(Op);
				if (K == 0)
				{
					Op.Style = Style == 1 ? 2 : 1;
					Op.K = Op.Style == 2 ? Kind::Track : Kind::Watch;
					Options.push_back(Op);
				}
			}
			else Options.push_back(Op);
		}
	}

	bool Director::TherePlace(int Track, double Battle, double SideSign, double Further)
	{
		const Moment& M = Theres[static_cast<size_t>(TryThere)];
		const LandFeed::Track& Tr = Rec->Tracks[static_cast<size_t>(Track)];
		Vec At;
		double Facing = 0.0;
		if (!WhereIs(Track, Battle, At, Facing)) return false;
		// (by where he, or she, is as it happens: the eye stands there already, and they come into its picture)
		const LandFeed::Spot S = LandFeed::SpotAt(Tr, M.T);
		const Vec Him(S.X, S.Y, HeightAt(S.X, S.Y));
		const bool bGun = M.Of == Awaited::Gun;
		const double Way = LandFeed::FacingTo(Him.X, Him.Y, M.Aim.X, M.Aim.Y);
		const bool bFront = bGun && TryStyle == 1;
		double Angle = 0.0, Away = 0.0, High = 0.0;
		if (bFront)
		{
			Angle = Way + SideSign * (0.5 + Roll() * 0.4 + 0.15 * Further);
			Away = 15.0 + Roll() * 8.0 + 4.0 * Further;
			High = 1.1 + Roll() * 0.8 + 0.5 * Further;
		}
		else if (bGun)
		{
			Angle = Way + Pi + SideSign * (0.3 + Roll() * 0.3 + 0.1 * Further);
			Away = 15.0 + Roll() * 8.0 + 4.0 * Further;
			High = 2.4 + Roll() * 1.6 + 0.8 * Further;
		}
		else
		{
			Angle = Way + Pi + SideSign * (0.25 + Roll() * 0.3 + 0.1 * Further);
			Away = 6.0 + Roll() * 6.0 + 3.0 * Further;
			High = 1.5 + Roll() * 0.8 + 0.6 * Further;
		}
		const Vec Base = Him + Level(Angle) * Away;
		Stand = Vec(Base.X, Base.Y, HeightAt(Base.X, Base.Y) + High);
		const double Crop = CropAt(Stand.X, Stand.Y);
		if (Crop > 0.0) Stand.Z = std::max(Stand.Z, HeightAt(Stand.X, Stand.Y) + Crop + OverTheEars());
		// (he runs, or she drives, from where they are now to where it happens and on: never past the lens on the way)
		if (Comes(Track, Stand, Battle, M.Land + Soon(Set.ThereKill)) < (Tr.IsVehicle() ? Set.ThereClearTank : Set.ThereClear)) return false;
		const Vec Chest = Him + Vec(0.0, 0.0, bGun ? 1.5 : 1.0);
		const double Reach = std::max(1.0, LevelGap(Stand, Chest));
		Vec Look;
		if (bFront)
		{
			// (a little before her gun's mouth, so that the flash has room)
			Look = Chest + Level(Way) * 2.2;
			Now.Fov = 24.0 + Roll() * 8.0;
		}
		else
		{
			// (both in the picture, whatever stands between them: the look half way between the two edges, the lens as wide)
			const double HimAt = LandFeed::FacingTo(Stand.X, Stand.Y, Chest.X, Chest.Y), AimAt = LandFeed::FacingTo(Stand.X, Stand.Y, M.Aim.X, M.Aim.Y);
			const double AimFar = std::max(1.0, LevelGap(Stand, M.Aim));
			const double Turn = LandFeed::Wrap(AimAt - HimAt), Sign = Turn < 0.0 ? -1.0 : 1.0;
			const double HimHalf = std::atan2(bGun ? 3.6 : 1.0, Reach) + 0.04, AimHalf = std::atan2(bGun ? 5.0 : 7.0, AimFar) + 0.03;
			const double Edge0 = std::min(-HimHalf, Sign * Turn - AimHalf), Edge1 = std::max(HimHalf, Sign * Turn + AimHalf);
			const double Half = 0.5 * (Edge1 - Edge0);
			const double Needed = 2.0 * std::atan(std::tan(std::min(Half, 1.3)) / Aspect) / Rad;
			if (Needed > 44.0) return false;
			Now.Fov = std::max(Needed, (bGun ? 20.0 : 29.0) + Roll() * 6.0);
			const double Heading = HimAt + Sign * 0.5 * (Edge0 + Edge1);
			const double PitchHim = std::atan2(Chest.Z - Stand.Z, Reach), PitchAim = std::atan2(M.Aim.Z + (bGun ? 2.0 : 10.0) - Stand.Z, AimFar);
			Look = Stand + Along(Heading, 0.5 * (PitchHim + PitchAim)) * Reach;
		}
		Vec Body;
		const Vec Mid = (BodyOf(Track, Battle, Body) ? Body : At + Vec(0.0, 0.0, 1.0)) + (Him - At);
		if (bFront) ShotShift = Look - Mid;
		else
		{
			// (beside him by an angle, not by metres: LandEye.h, ShotTurn)
			const Vec To = Look - Stand, On = Mid - Stand;
			ShotTurn = Vec(LandFeed::Wrap(std::atan2(To.X, To.Y) - std::atan2(On.X, On.Y)),
				std::atan2(To.Z, std::hypot(To.X, To.Y)) - std::atan2(On.Z, std::hypot(On.X, On.Y)), 1.0);
		}
		Target = Beside(Stand, Mid);
		return !Here.Open || Here.Open(Stand, Chest);
	}

	bool Director::ThereFits(const Vec& Eye, const Vec& Look, double Battle) const
	{
		if (Shot != Kind::Watch || TryThere < 0) return true;
		const Moment& M = Theres[static_cast<size_t>(TryThere)];
		if (!M.bAim || (M.Of == Awaited::Gun && TryStyle != 0)) return true;
		Pose P;
		P.Eye = Eye;
		P.Look = Look;
		P.Fov = Now.Fov;
		if (M.Land > Battle) Intended(M.Land, P.Eye, P.Look);
		// (its earth or its flash over whatever is low between: 3 m up)
		const Vec At = M.Aim + Vec(0.0, 0.0, 3.0);
		return InPicture(P, At, 0.95) && (!Here.Open || Here.Open(P.Eye, At)) && SeenFrom(P.Eye, At, Subject);
	}

	bool Director::ThereIn(double From, double To, double& OutWhen) const
	{
		OutWhen = To + 1.0;
		auto See = [&](double T, const Vec& At, double Far, int Except)
		{
			if (T < OutWhen && (At - Now.Eye).Length() < Far && InPicture(Now, At, 0.9) && SeenFrom(Now.Eye, At, Except)) OutWhen = T;
		};
		for (auto It = std::lower_bound(Heavy.begin(), Heavy.end(), From, [this](int I, double T) { return Rec->Rounds[static_cast<size_t>(I)].L < T; }); It != Heavy.end(); ++It)
		{
			const LandFeed::Round& R = Rec->Rounds[static_cast<size_t>(*It)];
			if (R.L > To) break;
			if (R.W == "gun" || R.W == "mortar") See(R.L, Vec(R.X, R.Y, HeightAt(R.X, R.Y) + 2.0), 220.0, -1);
		}
		if (Subject >= 0 && KindOf(static_cast<size_t>(Subject)) == KindTank)
			for (auto It = std::lower_bound(Rec->Rounds.begin(), Rec->Rounds.end(), From, [](const LandFeed::Round& R, double T) { return R.T < T; }); It != Rec->Rounds.end() && It->T <= To; ++It)
				if ((It->W == "tank" || It->W == "at") && It->T < OutWhen && TrackOfShooter(It->By, It->K, It->J) == Subject) OutWhen = It->T;
		for (size_t I = 0; I < Rec->Tracks.size(); ++I)
		{
			const LandFeed::Track& Tr = Rec->Tracks[I];
			if (Tr.bTwin || Tr.Fell < From || Tr.Fell > To) continue;
			const LandFeed::Spot S = LandFeed::SpotAt(Tr, Tr.Fell);
			See(Tr.Fell, Vec(S.X, S.Y, HeightAt(S.X, S.Y) + 0.8), Tr.IsVehicle() ? 250.0 : 100.0, static_cast<int>(I));
		}
		return OutWhen <= To;
	}

	bool Director::TherePlaceClose(double Battle)
	{
		// A picture of men in place of the view over an empty field, in the middle of the fight where nothing else fits and
		// as the film's last: the thickest of those still up, from a low rise a stone's throw off, whichever way shows the
		// most of them. Up to four crowds are looked at, those the last such picture was not of first.
		std::vector<Vec> Men;
		for (size_t I = 0; I < Rec->Tracks.size(); ++I)
		{
			const LandFeed::Track& Tr = Rec->Tracks[I];
			if (Tr.bTwin || KindOf(I) != 0 || Tr.Start() > Battle || (Tr.Fell >= 0.0 && Tr.Fell <= Battle) || (Tr.Out >= 0.0 && Tr.Out < Battle + Soon(6.0))) continue;
			const LandFeed::Change* C = LandFeed::ChangeAt(Tr, Battle);
			if ((C && C->Pose == "mounted") || HiddenNow(static_cast<int>(I))) continue;
			const LandFeed::Spot S = LandFeed::SpotAt(Tr, Battle);
			Men.push_back(Vec(S.X, S.Y, S.V)); // (his pace in the place of a height)
		}
		RaySteps += static_cast<long>(Rec->Tracks.size() / 16);
		if (Men.size() < 6) return false;
		// (how many stand round each man: every so many of them asked, or all of a few)
		const size_t Step = std::max<size_t>(1, Men.size() / 160);
		struct Crowd { Vec At; double Of = 0.0, Pace = 0.0; };
		std::vector<Crowd> Crowds;
		for (size_t I = 0; I < Men.size(); I += Step)
		{
			Crowd C;
			C.At = Vec(Men[I].X, Men[I].Y, 0.0);
			C.Pace = Men[I].Z;
			for (size_t J = 0; J < Men.size(); J += Step) C.Of += LevelGap(Men[I], Men[J]) < 30.0 ? 1.0 : 0.0;
			if (bClosePlaced && LevelGap(LastClose, C.At) < 90.0) C.Of *= 0.4;
			Crowds.push_back(C);
		}
		std::stable_sort(Crowds.begin(), Crowds.end(), [](const Crowd& A, const Crowd& B) { return A.Of > B.Of; });
		std::vector<Vec> Hearts;
		for (const Crowd& C : Crowds)
		{
			bool bNear = false;
			for (const Vec& H : Hearts) bNear = bNear || LevelGap(H, C.At) < 110.0;
			if (!bNear) Hearts.push_back(C.At);
			if (Hearts.size() >= 4) break;
		}
		// (once one will do, no more than a frame's share of the choosing; four frames' at the most)
		constexpr int Plenty = 24;
		const long Start = RaySteps;
		auto Dear = [&](int Seen) { return Set.ChooseSteps > 0 && RaySteps - Start > (Seen >= 3 ? 1L : 4L) * Set.ChooseSteps; };
		int BestSeen = 0;
		Vec BestHeart;
		const double Turn = Roll() * 2.0 * Pi;
		for (size_t H = 0; H < Hearts.size() && BestSeen < Plenty; ++H)
			for (int K = 0; K < 10 && BestSeen < Plenty && !Dear(BestSeen); ++K)
			{
				const Vec& Heart = Hearts[H];
				const bool bNear = K % 2 == 0;
				const Vec Base = Heart + Level(Turn + K * (2.0 * Pi / 10.0) * 3.0) * (bNear ? 38.0 : 58.0);
				Pose P;
				P.Eye = Vec(Base.X, Base.Y, HeightAt(Base.X, Base.Y) + (bNear ? 4.5 : 9.0));
				P.Look = Vec(Heart.X, Heart.Y, HeightAt(Heart.X, Heart.Y) + 2.5);
				P.Fov = 34.0;
				if (Here.Free && !Here.Free(P.Eye)) continue;
				if (BlockedShare(P.Eye, P.Look, P.Fov, -1, Set.BlockedMost) > Set.BlockedMost || ScreenShare(P.Eye, P.Look, P.Fov, -1, Set.ScreenMost) > Set.ScreenMost) continue;
				int Seen = MenInPicture(P, Battle, 130.0, 30, -1);
				if (Seen <= BestSeen) continue;
				// (and from where its slow move across ends)
				Pose Q = P;
				const Vec Way = P.Look - P.Eye;
				Q.Eye = P.Eye + Vec(Way.Y, -Way.X, 0.0).Unit() * (CloseDrift * (Battle > Rec->End ? Set.ThereClose : Set.ShotMax * 0.7));
				if ((Here.Free && !Here.Free(Q.Eye)) || Q.Eye.Z < HeightAt(Q.Eye.X, Q.Eye.Y) + 1.5) continue;
				Seen = std::min(Seen, MenInPicture(Q, Battle, 130.0, 30, -1));
				if (Seen <= BestSeen) continue;
				BestSeen = Seen;
				BestHeart = Heart;
				Stand = P.Eye;
				Target = P.Look;
				Now.Fov = P.Fov;
			}
		if (BestSeen < 3)
		{
			// (under trees no rise shows them, and a view from high over the leaves shows nobody at all: then low among them,
			// a few steps from one who does not stand alone and is not on his way, the lens a little over his head. In the
			// Panama jungle a minute and a half of the film had been treetops, with eleven hundred men under them.)
			BestSeen = 0;
			std::vector<Vec> Asked;
			const long From = RaySteps;
			// (first those who stay where they are; then anybody; and only if nobody is seen elsewhere, back to where it was the
			// last six times, the longest ago first: something is kept of what a choice may cost for those)
			const int Passes = 2 + static_cast<int>(LowWere.size());
			for (int Pass = 0; Pass < Passes && BestSeen == 0; ++Pass)
			{
				auto Spent1 = [&]() { return Set.ChooseSteps > 0 && RaySteps - From > (BestSeen > 1 ? 1L : (Pass < 2 ? 3L : 5L)) * Set.ChooseSteps; };
				for (size_t I = 0; I < Crowds.size() && BestSeen < LowPlenty && !Spent1(); ++I)
				{
					const Vec& Man = Crowds[I].At;
					if (Pass == 0 && Crowds[I].Pace > 0.4) continue;
					if (Pass >= 2 && LevelGap(LowWere[static_cast<size_t>(Pass) - 2], Man) >= 40.0) continue;
					bool bNear = false;
					for (const Vec& L : LowWere) bNear = bNear || (Pass < 2 && LevelGap(L, Man) < 40.0);
					for (const Vec& A : Asked) bNear = bNear || LevelGap(A, Man) < 15.0;
					if (bNear) continue;
					Asked.push_back(Man);
					const Vec Chest(Man.X, Man.Y, HeightAt(Man.X, Man.Y) + 1.2);
					for (int K = 0; K < 6 && BestSeen < LowPlenty && !Spent1(); ++K)
					{
						const Vec Base = Man + Level(Turn + K * (2.0 * Pi / 6.0)) * 7.5;
						Pose P;
						P.Eye = Vec(Base.X, Base.Y, HeightAt(Base.X, Base.Y) + 2.1);
						P.Look = Chest;
						P.Fov = 40.0;
						Pose Q = P;
						const Vec Along = P.Look - P.Eye;
						Q.Eye = P.Eye + Vec(Along.Y, -Along.X, 0.0).Unit() * (CloseDrift * (Battle > Rec->End ? Set.ThereClose : Set.ShotMax * 0.7));
						if (Here.Free && (!Here.Free(P.Eye) || !Here.Free((P.Eye + Q.Eye) * 0.5) || !Here.Free(Q.Eye))) continue;
						if (Q.Eye.Z < HeightAt(Q.Eye.X, Q.Eye.Y) + 1.2) continue;
						if (!SeenFrom(P.Eye, Chest, -1) || !SeenFrom(Q.Eye, Chest, -1)) continue;
						if (BlockedShare(P.Eye, P.Look, P.Fov, -1, Set.BlockedMost) > Set.BlockedMost || ScreenShare(P.Eye, P.Look, P.Fov, -1, Set.ScreenMost) > Set.ScreenMost) continue;
						const int Seen = std::min(MenInPicture(P, Battle, 60.0, LowPlenty, -1), MenInPicture(Q, Battle, 60.0, LowPlenty, -1));
						if (Seen <= BestSeen) continue;
						BestSeen = Seen;
						BestHeart = Man;
						Stand = P.Eye;
						Target = P.Look;
						Now.Fov = P.Fov;
					}
				}
			}
			if (BestSeen == 0) return false;
			LowWere.erase(std::remove_if(LowWere.begin(), LowWere.end(), [&](const Vec& L) { return LevelGap(L, BestHeart) < 40.0; }), LowWere.end());
			LowWere.push_back(BestHeart);
			if (LowWere.size() > 6) LowWere.erase(LowWere.begin());
		}
		LastClose = BestHeart;
		bClosePlaced = bCloseNow = true;
		return true;
	}
}
