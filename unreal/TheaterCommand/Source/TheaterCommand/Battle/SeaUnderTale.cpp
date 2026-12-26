#include "Battle/SeaUnderTale.h"

#include <algorithm>
#include <cmath>

namespace SeaUnderFilm
{
	namespace
	{
		using ConvoyLook::AheadOf;
		using ConvoyLook::HeadingOf;
		using ConvoyLook::RightOf;
		using ConvoyLook::Smooth;
		double Dot(const P3& A, const P3& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		double Length(const P3& V) { return std::sqrt(Dot(V, V)); }
		P3 Lerp(const P3& A, const P3& B, double S) { return A + (B - A) * S; }
		P3 Up(double Z) { return P3(0.0, 0.0, Z); }
		double Turned(double From, double To) { return std::remainder(To - From, 360.0); }
		double LuckOf(int Key, int Which) { return ConvoyLook::Hash01(static_cast<uint64_t>(static_cast<uint32_t>(Key)) * 7919ull + static_cast<uint64_t>(Which) * 104729ull); }

		/** (the rows of the tubes under a boat's waterline, and how far she lies below her surfaced trim) */
		constexpr double TubeUnder = 2.0;
		double DownBy(const SeaShow::ShipOut& Ship) { return std::max(0.0, Ship.Dived); }

		/** How deep a torpedo is, so many metres from its tube: one from a boat eases to its running depth; one thrown from a
		 * ship's deck plunges first and comes back up to it. */
		double DepthOf(bool bBoat, double Tube, double Ran)
		{
			if (bBoat) { return Tube + (RunsAt - Tube) * Smooth(8.0, 90.0, Ran); }
			return Ran < 16.0 ? 0.4 + 7.6 * Smooth(0.0, 16.0, Ran) : 8.0 + (RunsAt - 8.0) * Smooth(16.0, 110.0, Ran);
		}
	}

	// ---- The tale of the water.

	void Tale::Begin()
	{
		Runs.clear();
		Wakeless.clear();
		Blasts.clear();
		Ends.clear();
	}

	void Tale::Remember(double T, const SeaShow::Show& Show)
	{
		for (const SeaShow::TorpOut& O : Show.Torpedoes())
		{
			const P3 Now(O.At.X, O.At.Y, 0.0), From(O.From.X, O.From.Y, 0.0);
			auto Had = Runs.find(O.Key);
			if (Had == Runs.end())
			{
				Run R;
				R.Ship = O.Ship;
				R.Way = AheadOf(HeadingOf(P3(O.At.X - O.From.X, O.At.Y - O.From.Y, 0.0), O.Heading * 180.0 / 3.14159265358979323846));
				R.Speed = std::max(O.Speed, 4.0);
				R.T0 = T - Length(Now - From) / R.Speed;
				R.Luck = LuckOf(O.Key, 1);
				const auto Told = Wakeless.find(O.Key);
				R.bGas = Told == Wakeless.end() || !Told->second;
				R.Out = HeadingOf(R.Way, 0.0);
				R.Muzzle = From;
				if (const SeaShow::ShipOut* Her = O.Ship >= 0 ? Show.Ship(O.Ship) : nullptr)
				{
					R.bBoat = Her->Class == "ss";
					if (R.bBoat)
					{
						R.Muzzle.Z = -DownBy(*Her) - TubeUnder;
						// (her tubes point as she does; a salvo off her bow curves round to its course once it is out)
						if (std::fabs(Turned(Her->Heading, R.Out)) < 100.0) { R.Out = Her->Heading; }
					}
				}
				if (!R.bBoat) { R.Muzzle.Z = -0.4; }
				Had = Runs.emplace(O.Key, R).first;
			}
			Run& R = Had->second;
			R.At = Now;
			R.Seen = T;
			R.Ran = Length(Now - From);
			R.StopT = -1.0;
		}
		for (auto It = Runs.begin(); It != Runs.end();)
		{
			Run& R = It->second;
			if (R.Seen < T - 1e-6 && R.StopT < 0.0) { R.StopT = T; }
			if (R.StopT >= 0.0 && T - R.StopT > 14.0)
			{
				Wakeless.erase(It->first);
				It = Runs.erase(It);
			}
			else { ++It; }
		}
		Blasts.erase(std::remove_if(Blasts.begin(), Blasts.end(), [T](const Blast& B) { return T - B.T > 26.0; }), Blasts.end());
	}

	void Tale::Effect(double T, const SeaShow::Fx& E, const SeaShow::Show& Show)
	{
		(void)Show;
		switch (E.Kind)
		{
		case SeaShow::FxKind::TrackStart:
			Wakeless[E.Key] = E.What == "wakeless";
			if (const auto Had = Runs.find(E.Key); Had != Runs.end()) { Had->second.bGas = E.What != "wakeless"; }
			break;
		case SeaShow::FxKind::ChargeBurst:
			Blasts.push_back({ T, P3(E.At.X, E.At.Y, std::min(E.At.Z, -1.0)), ConvoyLook::ChargeKg(E.What), LuckOf(static_cast<int>(E.At.X * 8.0), static_cast<int>(E.At.Y * 8.0)) });
			break;
		case SeaShow::FxKind::TorpedoHit:
			Blasts.push_back({ T, P3(E.At.X, E.At.Y, -RunsAt), Warhead, LuckOf(E.Key, static_cast<int>(T * 10.0)) });
			break;
		case SeaShow::FxKind::Sink:
			Ends.emplace(E.Key, T);
			break;
		default:
			break;
		}
	}

	P3 Tale::PlaceOf(const Run& R, double T, double* OutHeading, double* OutPitch, double* OutRan)
	{
		// (straight out of the tube, then round to the show's own line: eased over the first eighty metres)
		const double Ran = std::max(0.0, R.Ran);
		auto Where = [&R](double Far)
		{
			const double Join = R.bBoat ? Smooth(12.0, 80.0, Far) : 1.0;
			P3 At = Lerp(R.Muzzle + AheadOf(R.Out) * Far, P3(R.Muzzle.X, R.Muzzle.Y, 0.0) + R.Way * Far, Join);
			At.Z = -DepthOf(R.bBoat, -R.Muzzle.Z, Far) - 0.12 * std::sin(Far * 0.021 + 6.0 * R.Luck) * Smooth(100.0, 200.0, Far);
			return At;
		};
		const P3 At = Where(Ran), Next = Where(Ran + 1.0), Went = Next - At;
		if (OutHeading) { *OutHeading = HeadingOf(P3(Went.X, Went.Y, 0.0), R.Out); }
		if (OutPitch) { *OutPitch = std::atan2(Went.Z, std::max(std::hypot(Went.X, Went.Y), 1e-3)) * 57.29577951; }
		if (OutRan) { *OutRan = Ran; }
		(void)T;
		// (the show's own place, whatever small thing it did to it since)
		const P3 Off = P3(R.At.X, R.At.Y, 0.0) - (P3(R.Muzzle.X, R.Muzzle.Y, 0.0) + R.Way * Ran);
		return P3(At.X + Off.X, At.Y + Off.Y, At.Z);
	}

	bool Tale::FishAt(int Key, double T, Fish& Out) const
	{
		const auto It = Runs.find(Key);
		if (It == Runs.end() || It->second.StopT >= 0.0) { return false; }
		Out.Key = Key;
		Out.At = PlaceOf(It->second, T, &Out.Heading, &Out.Pitch, nullptr);
		Out.Turn = std::fmod((T - It->second.T0) * 900.0, 360.0);
		return true;
	}

	void Tale::Lay(double T, const P3& Eye, double See, const SeaShow::Show& Show, const std::vector<SeaUnder::Drum>& Drums, const SeaUnder::Window* In, Stirred& Out) const
	{
		Out.Clear();
		const double Reach = 2.4 * See;
		auto Near = [&Eye](const P3& At) { return std::hypot(At.X - Eye.X, At.Y - Eye.Y); };

		// ---- Hulls, the water their screws beat white, and the air of one that sinks.
		for (const SeaShow::ShipOut& Ship : Show.Ships())
		{
			if (Ship.Doing == SeaShow::Fate::Gone || !Ship.bShown) { continue; }
			const P3 At(Ship.At.X, Ship.At.Y, 0.0);
			if (Near(At) - 0.5 * Ship.Long > Reach) { continue; }
			const bool bBoat = Ship.Class == "ss";
			const double Down = bBoat ? DownBy(Ship) : 0.0, Draught = bBoat ? SeaUnder::BoatDraught : SeaUnder::DraughtOf(Ship.Class, Ship.Long);
			const bool bGoing = Ship.Doing == SeaShow::Fate::Sinking;
			Hull H;
			H.Mid = P3(At.X, At.Y, bBoat ? -SeaUnder::MiddleOf(std::max(0.0, Ship.Keel)) : -0.5 * Draught - (bGoing ? Ship.Under * 0.25 * Ship.Long : 0.0));
			H.Heading = Ship.Heading;
			H.Long = Ship.Long;
			H.Beam = Ship.Beam;
			const double Fast = std::clamp(std::fabs(Ship.Speed) / (bBoat ? 9.0 : 13.0), 0.0, 1.0);
			H.Foam = Down > 3.0 ? 0.0 : std::clamp(std::fabs(Ship.Speed) / 8.0, 0.0, 1.0) * (1.0 - std::clamp(Ship.Under * 1.5, 0.0, 1.0));
			Out.Hulls.push_back(H);
			if (Fast > 0.05 && !(bGoing && Ship.Under > 0.4))
			{
				const double Hard = bBoat && Down > 3.0 ? 0.08 + 0.42 * Fast * Fast : 0.25 + 0.75 * Fast;
				const P3 Stern = At - AheadOf(Ship.Heading) * (0.47 * Ship.Long) + Up(-Down - 0.62 * Draught);
				LayScrews(Stern, Ship.Heading, std::fabs(Ship.Speed), Hard, LuckOf(Ship.Key, 2), Out.Clouds);
			}
			const auto Ended = Ends.find(Ship.Key);
			if (Ended != Ends.end() && T >= Ended->second)
			{
				// (the air driven out of her through every opening, in two great torn columns; a boat's comes with her oil)
				const double Since = T - Ended->second, Much = Smooth(0.5, 5.0, Since) * (1.0 - Smooth(70.0, 110.0, Since));
				for (int K = 0; K < 2 && Much > 0.01; ++K)
				{
					const P3 Mouth = H.Mid + AheadOf(Ship.Heading) * (Ship.Long * (K == 0 ? 0.24 : -0.20));
					const double Rises = std::min(1.9 * Since, std::max(2.0, -Mouth.Z + (bBoat ? 0.0 : 1.0)));
					Cloud C;
					C.A = Mouth;
					C.B = Mouth + Up(Rises);
					C.B.Z = std::min(C.B.Z, -0.6);
					C.Ra = 0.7 + 0.05 * Ship.Beam;
					C.Rb = C.Ra + 0.16 * Rises + 0.4;
					C.Thick = (bBoat ? 1.15 : 0.95) * Much * (K == 0 ? 1.0 : 0.85);
					C.Luck = LuckOf(Ship.Key, 5 + K);
					C.Beads = 1.0;
					C.Dark = bBoat && K == 1 ? 0.75 : 0.0;
					Out.Clouds.push_back(C);
				}
			}
		}

		// ---- The torpedoes, their trails and the air that drove them out.
		const bool bOwn = In && In->What == SeaUnder::Kind::Strike;
		for (const auto& Each : Runs)
		{
			const Run& R = Each.second;
			Fish F;
			F.Key = Each.first;
			double Ran = 0.0;
			F.At = PlaceOf(R, T, &F.Heading, &F.Pitch, &Ran);
			F.Turn = std::fmod((T - R.T0) * 900.0, 360.0);
			double Since = R.StopT >= 0.0 ? T - R.StopT : 0.0;
			bool bRuns = R.StopT < 0.0;
			if (bOwn && Each.first == In->Fish)
			{
				// (its end is known: drawn on the straight line that ends there, the moment it ends there)
				const double Left = In->When - T;
				bRuns = Left > 0.0;
				Since = std::max(0.0, -Left);
				F.Heading = In->FishWay;
				F.Pitch = 0.0;
				F.At = In->HitAt - AheadOf(In->FishWay) * (In->FishFast * std::max(Left, 0.0) + 0.5 * FishLong) + Up(-RunsAt - In->HitAt.Z);
			}
			if (R.bBoat && Near(R.Muzzle) < Reach) { LayTubeAir(R.Muzzle, R.Out, T - R.T0, R.Luck, Out.Clouds); }
			if (Near(F.At) > Reach + 140.0) { continue; }
			if (bRuns) { Out.Fishes.push_back(F); }
			const double Fades = 1.0 - Smooth(2.0, 14.0, Since);
			const size_t First = Out.Clouds.size();
			LayTrail(F.At - AheadOf(F.Heading) * (0.5 * FishLong + 0.15), F.Heading, Ran - 0.5 * FishLong, R.Speed, R.Luck, Out.Clouds);
			for (size_t K = First; K < Out.Clouds.size(); ++K)
			{
				// (an electric one leaves no gas: only what its screws beat out of the water, gone in a few metres)
				Out.Clouds[K].Thick *= Fades * (R.bGas ? 1.0 : K == First ? 0.28 : 0.0);
			}
		}

		// ---- The bursts, and the charges on their way down with the air they drag under.
		for (const Blast& B : Blasts)
		{
			if (Near(B.At) < Reach) { LayBurst(B.At, T - B.T, B.Charge, B.Luck, Out.Clouds, Out.Blows); }
		}
		for (const SeaUnder::Drum& D : Drums)
		{
			if (Near(D.At) > Reach) { continue; }
			Cloud C;
			C.A = P3(D.At.X, D.At.Y, D.At.Z + 0.3);
			C.B = P3(D.At.X + 0.3, D.At.Y, std::min(D.At.Z + 9.0, -0.4));
			C.Ra = D.bBomb ? 0.10 : 0.18;
			C.Rb = D.bBomb ? 0.30 : 0.55;
			C.Thick = 0.75;
			C.Luck = ConvoyLook::Hash01(D.Key + 3);
			C.Beads = 1.0;
			Out.Clouds.push_back(C);
			if (!D.bBomb && D.At.Z > -26.0)
			{
				// (the hole it tore in the face, closing over)
				const double Fresh = 1.0 - Smooth(5.0, 26.0, -D.At.Z);
				Cloud S;
				S.A = P3(D.At.X, D.At.Y, -0.8);
				S.B = P3(D.At.X, D.At.Y, -2.6 - 1.5 * Fresh);
				S.Ra = 1.6 + 0.05 * -D.At.Z;
				S.Rb = 0.7;
				S.Thick = 1.2 * Fresh;
				S.Luck = C.Luck + 0.31;
				S.Beads = 0.8;
				Out.Clouds.push_back(S);
			}
		}
	}

	// ---- Which attacks are gone under for.

	void Attacks::Begin(double InClearBy)
	{
		ClearBy = InClearBy;
		Tracks.clear();
		Fired.clear();
		Pool.clear();
		Moments.clear();
	}

	void Attacks::Step(double T, const SeaShow::Show& Trial)
	{
		Moment Now;
		Now.T = T;
		SeaUnder::BoatsOf(Trial, Now.Boats);
		Moments.push_back(std::move(Now));
		for (const SeaShow::Fx& E : Trial.Effects)
		{
			if (E.Kind == SeaShow::FxKind::TrackStart)
			{
				Track K;
				K.Ship = static_cast<int>(std::lround(E.Size));
				K.T0 = K.Last = T;
				K.At = P3(E.At.X, E.At.Y, 0.0);
				const P3 V(E.Vel.X, E.Vel.Y, 0.0);
				K.Speed = std::max(Length(V), 1.0);
				K.Way = V * (1.0 / K.Speed);
				Tracks[E.Key] = K;
				const SeaShow::ShipOut* Boat = K.Ship >= 0 ? Trial.Ship(K.Ship) : nullptr;
				if (!Boat || Boat->Class != "ss" || !Boat->bShown || SeaUnder::CrewUp(*Boat, T)) { continue; }
				const auto Before = Fired.find(K.Ship);
				const bool bFirst = Before == Fired.end() || T - Before->second > 20.0;
				Fired[K.Ship] = T;
				const double Way = HeadingOf(K.Way, Boat->Heading);
				if (!bFirst || std::fabs(Turned(Boat->Heading, Way)) > 40.0) { continue; }
				SeaUnder::Window W;
				W.What = SeaUnder::Kind::Fire;
				W.Name = "under-attack";
				W.Boat = Boat->Key;
				W.BoatPiece = Boat->Piece;
				W.Side = Boat->Side;
				const SeaUnder::BoatPose Pose = SeaUnder::PoseOf(*Boat);
				W.HerAt = Pose.At;
				W.Heading = Pose.Heading;
				W.Keel = Pose.Keel;
				W.Long = Pose.Long;
				W.Beam = Pose.Beam;
				W.Hand = Turned(Boat->Heading, Way) > 0.0 ? 1 : -1; // (from the side it turns toward: it comes at the eye, then past)
				W.Fish = E.Key;
				W.When = T;
				W.FishWay = Way;
				W.FishFast = K.Speed;
				W.From = T - Stalk;
				W.Until = W.HoldUntil = T + After;
				Pool.push_back(W);
			}
			else if (E.Kind == SeaShow::FxKind::TorpedoHit)
			{
				// (its track is the one that stopped where it struck, in the same step)
				const SeaShow::Fx* Stop = nullptr;
				for (const SeaShow::Fx& O : Trial.Effects)
				{
					if (O.Kind == SeaShow::FxKind::TrackStop && std::hypot(O.At.X - E.At.X, O.At.Y - E.At.Y) < 0.5) { Stop = &O; }
				}
				const SeaShow::ShipOut* Her = Trial.Ship(E.Key);
				const auto It = Stop ? Tracks.find(Stop->Key) : Tracks.end();
				if (!Her || Her->Class == "ss" || It == Tracks.end() || T - It->second.T0 < 8.0) { continue; }
				SeaUnder::Window W;
				W.What = SeaUnder::Kind::Strike;
				W.Name = "under-hit";
				W.Fish = Stop->Key;
				W.Target = E.Key;
				W.Side = Her->Side;
				W.When = T;
				W.HitAt = P3(E.At.X, E.At.Y, -RunsAt);
				W.Side = Her->Side;
				const P3 Out(E.Normal.X, E.Normal.Y, 0.0);
				W.HerAt = P3(Her->At.X, Her->At.Y, 0.0);
				W.Heading = Her->Heading;
				W.Long = Her->Long;
				W.Beam = Her->Beam;
				W.Along = Dot(W.HitAt - W.HerAt, AheadOf(Her->Heading));
				const P3 Face = Length(Out) > 0.5 ? Out * (1.0 / Length(Out)) : RightOf(Her->Heading);
				W.HitAt = W.HitAt - Face * 1.9; // (the show stops a track two metres short of her plates)
				W.SideOut = Face;
				// (a torpedo that comes in along her side is drawn at a fair slant to it)
				double Way = HeadingOf(It->second.Way, 0.0);
				const double Straight = HeadingOf(Face * -1.0, 0.0), Off = std::clamp(Turned(Straight, Way), -62.0, 62.0);
				Way = Straight + Off;
				W.FishWay = Way;
				W.FishFast = std::clamp(It->second.Speed, 12.0, 24.0);
				W.From = T - Chase;
				W.Until = W.HoldUntil = T + Seen;
				Pool.push_back(W);
			}
		}
	}

	bool Attacks::Hidden(double From, double Until, const P3& Near) const
	{
		for (const Moment& M : Moments)
		{
			if (M.T < From - 1.0 || M.T > Until + 1.0) { continue; }
			for (const SeaUnder::BoatAt& B : M.Boats)
			{
				if (B.bAfloat && !B.bShown && std::hypot(B.X - Near.X, B.Y - Near.Y) <= ClearBy) { return true; }
			}
		}
		return false;
	}

	bool Attacks::Beside(int Boat, double From, double Until) const
	{
		bool bAny = false;
		for (const Moment& M : Moments)
		{
			if (M.T < From - 0.6 || M.T > Until + 0.6) { continue; }
			const SeaUnder::BoatAt* Her = nullptr;
			for (const SeaUnder::BoatAt& B : M.Boats) { if (B.Key == Boat) { Her = &B; } }
			if (!Her || !Her->bAfloat || !Her->bShown || Her->bStruck || Her->bGun || !SeaUnder::ClearOfUnheld(M.Boats, Boat, ClearBy)) { return false; }
			bAny = true;
		}
		return bAny;
	}

	std::vector<SeaUnder::Window> Attacks::Finish(const std::vector<SeaUnder::Window>& Taken, const std::vector<SeaUnder::Director::Beat>& Beats, double BeginT, double EndT) const
	{
		std::vector<SeaUnder::Window> Out;
		const int More = static_cast<int>(std::max(0.0, EndT - BeginT) / SeaUnder::Director::EveryMore);
		int Of[2] = { MostStrike + More, MostFire + More };
		// (the hits first, then the shots, each as they come)
		for (int Pass = 0; Pass < 2; ++Pass)
		{
			const SeaUnder::Kind Wanted = Pass == 0 ? SeaUnder::Kind::Strike : SeaUnder::Kind::Fire;
			for (SeaUnder::Window W : Pool)
			{
				if (W.What != Wanted || Of[Pass] <= 0) { continue; }
				if (!Beats.empty())
				{
					// (a staged scene: inside the beat that holds the moment itself, and long enough on the screen)
					const SeaUnder::Director::Beat* Held = nullptr;
					for (const SeaUnder::Director::Beat& B : Beats) { if (B.From <= W.When && W.When < B.To) { Held = &B; break; } }
					if (!Held) { continue; }
					W.From = std::max(W.From, Held->From);
					W.Until = W.HoldUntil = std::min(W.Until, Held->To);
					W.Pace = SeaUnder::Director::PaceOf(*Held);
				}
				W.From = std::max(W.From, BeginT + 0.5);
				W.Until = W.HoldUntil = std::min(W.Until, EndT);
				if (W.When - W.From < 1.5 || W.Until - W.When < 2.0 || (W.Until - W.From) / std::max(0.01, W.Pace) < 2.5) { continue; }
				bool bNear = false;
				for (const std::vector<SeaUnder::Window>* Had : { &Taken, static_cast<const std::vector<SeaUnder::Window>*>(&Out) })
				{
					for (const SeaUnder::Window& H : *Had) { bNear = bNear || (W.From < std::max(H.Until, H.HoldUntil) + Between && H.From < W.Until + Between); }
				}
				if (bNear) { continue; }
				if (W.What == SeaUnder::Kind::Fire ? !Beside(W.Boat, W.From, W.Until) : Hidden(W.From, W.Until, W.HitAt)) { continue; }
				--Of[Pass];
				Out.push_back(W);
			}
		}
		std::stable_sort(Out.begin(), Out.end(), [](const SeaUnder::Window& L, const SeaUnder::Window& R) { return L.From < R.From; });
		return Out;
	}

	// ---- The eye.

	bool EyeOfAttack(const SeaUnder::Window& W, const SeaShow::Show& Show, const Tale& Water, const std::vector<SeaUnder::Hull>& Others, double SunFrom, double T, SeaUnder::EyePose& Out)
	{
		if (T < W.From || T > W.Until) { return false; }
		Out.bUnder = true;
		if (W.What == SeaUnder::Kind::Fire)
		{
			const SeaShow::ShipOut* Boat = Show.Ship(W.Boat);
			if (!Boat || Boat->Doing == SeaShow::Fate::Gone || !Boat->bShown || SeaUnder::CrewUp(*Boat, T)) { return false; }
			const SeaUnder::BoatPose Pose = SeaUnder::PoseOf(*Boat);
			const P3 Ahead = AheadOf(Boat->Heading), Right = RightOf(Boat->Heading);
			const double Deep = std::max(0.0, Boat->Dived), Long = Boat->Long / 67.0;
			auto Place = [&](double Fore, double Aside, double Rise) { return P3(Boat->At.X, Boat->At.Y, -Deep) + Ahead * (Fore * Long) + Right * (Aside * W.Hand) + Up(Rise); };
			const double Since = T - W.When;
			if (Since < -Attacks::Mouth)
			{
				// The stalk: off her bow and under it, the whole of her coming on out of the murk against the light.
				const double Runs = 1.0 - std::clamp((W.When - Attacks::Mouth - T) / (Attacks::Stalk - Attacks::Mouth), 0.0, 1.0);
				Out.Eye = Place(57.0 - 5.0 * Runs, 25.0 - 2.5 * Runs, -7.6);
				Out.Look = Place(7.0 + 5.0 * Runs, -2.0, 1.0);
				Out.Lens = 55.0;
			}
			else
			{
				// The tube's mouth: close under her bow as it breaks out, then round after it as it runs off into the dark.
				Out.Eye = Place(54.0, 13.0, -4.4);
				const P3 Mouth = Place(33.0, -1.0, -1.6);
				P3 After = Mouth;
				Fish F;
				if (Water.FishAt(W.Fish, T, F)) { After = F.At; }
				const P3 On = After - Out.Eye;
				const double Far = Length(On);
				Out.Look = Lerp(Mouth, Far > 1.0 ? Out.Eye + On * (30.0 / Far) : Mouth, Smooth(0.35, 1.5, Since));
				Out.Lens = 58.0;
			}
			Out.Eye = SeaUnder::ClearOf(Out.Eye, Pose, Others);
			return true;
		}
		if (W.What != SeaUnder::Kind::Strike) { return false; }
		const SeaShow::ShipOut* Her = Show.Ship(W.Target);
		const double Since = T - W.When;
		const P3 Way = AheadOf(W.FishWay), Aside = RightOf(W.FishWay);
		if (Since < -Attacks::Below)
		{
			// Behind the torpedo and a little under it, the ship growing out of the murk ahead of it.
			const P3 At = W.HitAt - Way * (-Since * W.FishFast + 0.5 * FishLong);
			const double Hand = W.Hand >= 0 ? 1.0 : -1.0;
			Out.Eye = At - Way * 10.5 - Aside * (2.6 * Hand) + Up(-1.6);
			Out.Look = At + Way * 30.0 + Aside * (3.0 * Hand) + Up(-0.8);
			Out.Lens = 68.0;
			Out.Eye.Z = std::min(Out.Eye.Z, -2.5);
			return true;
		}
		// From below, off her side: her bottom dark against the light, the torpedo's last yards, the flash, the gas breaking up along her.
		const P3 Fore = AheadOf(W.Heading);
		// (from the end of her that puts the sun behind her)
		const P3 Sunward = AheadOf(SunFrom);
		const double End = Dot(Fore, Sunward) > 0.0 ? -1.0 : 1.0;
		const double Goes = Her && Since > 0.0 ? Dot(P3(Her->At.X, Her->At.Y, 0.0) - W.HerAt, Fore) : 0.0;
		const double Drift = std::clamp(Since + Attacks::Below, 0.0, 8.0);
		Out.Eye = W.HitAt + W.SideOut * (25.0 + 0.5 * Drift) + Fore * (End * 42.0) + Up(-26.4 - 0.35 * Drift);
		Out.Look = P3(W.HitAt.X, W.HitAt.Y, -2.0) + Fore * (0.35 * Goes) - W.SideOut * 2.0;
		Out.Lens = 62.0;
		SeaUnder::BoatPose None;
		Out.Eye = SeaUnder::ClearOf(Out.Eye, None, Others);
		return true;
	}
}
