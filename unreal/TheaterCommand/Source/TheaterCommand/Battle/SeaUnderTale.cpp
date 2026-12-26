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
		double Lerp(double A, double B, double S) { return A + (B - A) * S; }
		P3 Up(double Z) { return P3(0.0, 0.0, Z); }
		double Turned(double From, double To) { return std::remainder(To - From, 360.0); }
		double LuckOf(int Key, int Which) { return ConvoyLook::Hash01(static_cast<uint64_t>(static_cast<uint32_t>(Key)) * 7919ull + static_cast<uint64_t>(Which) * 104729ull); }

		/** (the rows of the tubes under a boat's waterline, and how far she lies below her surfaced trim) */
		constexpr double TubeUnder = 2.0;
		/** (metres a second a charge goes on sinking while it waits for its turn in the ripple) */
		constexpr double SinksOn = 1.6;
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
				R.Aside = (std::abs(O.Key) % 11 - 5) * 2.4 + 1.2;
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
				for (const auto& Each : Runs) { if (R.Ship >= 0 && Each.second.Ship == R.Ship && std::fabs(Each.second.T0 - R.T0) < 3.0) { ++R.Nth; } }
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
		Ripple(T, Show);
		Blasts.erase(std::remove_if(Blasts.begin(), Blasts.end(), [T](const Blast& B) { return T - B.T > (B.bShip ? 60.0 : 26.0); }), Blasts.end());
	}

	void Tale::Ripple(double T, const SeaShow::Show& Show)
	{
		std::vector<std::pair<double, size_t>> Fresh;
		for (size_t I = 0; I < Blasts.size(); ++I)
		{
			Blast& B = Blasts[I];
			if (!B.bNew) { continue; }
			B.bNew = false;
			if (B.bShip || B.What == "ahead") { continue; }
			double Near = 1e9;
			for (const SeaShow::ShipOut& Ship : Show.Ships())
			{
				if (Ship.Class == "ss" && Ship.Doing != SeaShow::Fate::Gone) { Near = std::min(Near, Length(B.At - P3(Ship.At.X, Ship.At.Y, -Ship.Keel))); }
			}
			Fresh.push_back({ -Near, I });
		}
		if (Fresh.size() < 2) { return; }
		std::sort(Fresh.begin(), Fresh.end());
		std::vector<double> After(Fresh.size(), 0.0);
		for (size_t K = 1; K < Fresh.size(); ++K) { After[K] = After[K - 1] + 0.16 + 0.46 * ConvoyLook::Hash01(static_cast<uint64_t>(Blasts[Fresh[K].second].Luck * 1e6) + 17u); }
		const double Fits = std::min(1.0, RippleMost / After.back());
		for (size_t K = 0; K < Fresh.size(); ++K)
		{
			Blast& B = Blasts[Fresh[K].second];
			B.T = T + After[K] * Fits;
			B.At.Z -= SinksOn * (B.T - T);
		}
	}

	void Tale::WentOff(double From, double Until, std::vector<Blast>& Out) const
	{
		Out.clear();
		for (const Blast& B : Blasts) { if (!B.bNew && B.T > From && B.T <= Until) { Out.push_back(B); } }
	}

	void Tale::Effect(double T, const SeaShow::Fx& E, const SeaShow::Show& Show)
	{
		switch (E.Kind)
		{
		case SeaShow::FxKind::TrackStart:
			Wakeless[E.Key] = E.What == "wakeless";
			if (const auto Had = Runs.find(E.Key); Had != Runs.end()) { Had->second.bGas = E.What != "wakeless"; }
			break;
		case SeaShow::FxKind::ChargeDrop:
			if (const SeaShow::ShipOut* Escort = E.What == "ahead" ? nullptr : Show.Ship(E.Key))
			{
				Drops[E.Key].push_back({ T, P3(Escort->At.X, Escort->At.Y, 0.0), Escort->Heading, Escort->Speed, LongOf(*Escort) });
			}
			break;
		case SeaShow::FxKind::ChargeBurst:
			Blasts.push_back({ T, P3(E.At.X, E.At.Y, std::min(E.At.Z, -1.0)), ConvoyLook::ChargeKg(E.What), LuckOf(static_cast<int>(E.At.X * 8.0), static_cast<int>(E.At.Y * 8.0)), E.What, false, P3(), P3(), T, true });
			break;
		case SeaShow::FxKind::TorpedoHit:
		{
			Blast B{ T, P3(E.At.X, E.At.Y, -RunsAt), Warhead, LuckOf(E.Key, static_cast<int>(T * 10.0)), "torpedo", true, P3(E.Normal.X, E.Normal.Y, 0.0), P3(), T, true };
			const SeaShow::ShipOut* Her = Show.Ship(E.Key);
			const double Out = Length(B.Off);
			B.Off = Out > 0.5 ? B.Off * (1.0 / Out) : RightOf(Her ? Her->Heading : 0.0);
			B.Fore = P3(-B.Off.Y, B.Off.X, 0.0);
			if (Her && Dot(B.Fore, AheadOf(Her->Heading)) < 0.0) { B.Fore = B.Fore * -1.0; }
			B.At = B.At - B.Off * 1.9; // (the show stops a track two metres short of her plates)
			Blasts.push_back(B);
			break;
		}
		case SeaShow::FxKind::Sink:
			Ends.emplace(E.Key, T);
			break;
		default:
			break;
		}
	}

	const Tale::Dropped* Tale::DropOf(int Escort, double T) const
	{
		const auto Hers = Drops.find(Escort);
		if (Hers == Drops.end()) { return nullptr; }
		for (const Dropped& D : Hers->second) { if (std::fabs(D.T - T) < 0.6) { return &D; } }
		return nullptr;
	}

	const SeaUnder::Drum* Tale::Ridden(const SeaUnder::Window& W, const std::vector<SeaUnder::Drum>& Down, const P3& BoatAt, P3& OutAside)
	{
		const std::pair<int, double> Which(W.Boat, W.From);
		auto Had = Rides.find(Which);
		if (Had == Rides.end())
		{
			const SeaUnder::Drum* Best = nullptr;
			double BestOff = 26.0;
			for (const SeaUnder::Drum& D : Down)
			{
				const double Off = std::fabs(Length(P3(D.At.X - BoatAt.X, D.At.Y - BoatAt.Y, 0.0)) - Beside);
				if (!D.bBomb && D.Escort == W.Escort && D.At.Z < -4.0 && D.At.Z > BoatAt.Z + 4.0 && Off < BestOff) { Best = &D; BestOff = Off; }
			}
			if (!Best) { return nullptr; }
			const P3 To(BoatAt.X - Best->At.X, BoatAt.Y - Best->At.Y, 0.0);
			const double Far = Length(To);
			const P3 Way = Far > 0.5 ? To * (1.0 / Far) : AheadOf(W.Heading);
			Had = Rides.emplace(Which, Ride{ Best->Key, P3(-Way.Y, Way.X, 0.0) }).first;
		}
		OutAside = Had->second.Aside;
		for (const SeaUnder::Drum& D : Down) { if (D.Key == Had->second.Key) { return &D; } }
		return nullptr;
	}

	double Tale::Lags(const Run& R) { return R.Nth * Lerp(Apart * R.Speed, 5.0, Smooth(170.0, 600.0, R.Ran)); }

	P3 Tale::PlaceOf(const Run& R, double* OutHeading, double* OutPitch, double* OutRan)
	{
		// (straight out of the tube, then round to the show's own line: eased over the first eighty metres)
		const double Late = Lags(R), Ran = std::max(0.0, R.Ran - Late);
		// (its own tube of the four, side by side and over each other)
		const P3 Tube = R.bBoat ? RightOf(R.Out) * (R.Nth % 2 == 0 ? -0.75 : 0.75) + Up(R.Nth % 4 < 2 ? 0.0 : -0.95) : P3();
		auto Where = [&R, &Tube](double Far)
		{
			const double Join = R.bBoat ? Smooth(12.0, 80.0, Far) : 1.0;
			P3 At = Lerp(R.Muzzle + AheadOf(R.Out) * Far + Tube, P3(R.Muzzle.X, R.Muzzle.Y, 0.0) + R.Way * Far, Join);
			At.Z = -DepthOf(R.bBoat, -R.Muzzle.Z - Tube.Z, Far) - 0.12 * std::sin(Far * 0.021 + 6.0 * R.Luck) * Smooth(100.0, 200.0, Far);
			return At;
		};
		const P3 At = Where(Ran), Next = Where(Ran + 1.0), Went = Next - At;
		if (OutHeading) { *OutHeading = HeadingOf(P3(Went.X, Went.Y, 0.0), R.Out); }
		if (OutPitch) { *OutPitch = std::atan2(Went.Z, std::max(std::hypot(Went.X, Went.Y), 1e-3)) * 57.29577951; }
		if (OutRan) { *OutRan = Ran; }
		// (the show's own place, whatever small thing it did to it since)
		const P3 Off = P3(R.At.X, R.At.Y, 0.0) - (P3(R.Muzzle.X, R.Muzzle.Y, 0.0) + R.Way * (Ran + (R.Ran > Late ? Late : std::max(0.0, R.Ran))));
		// (and a little aside from it, each its own: two that the show runs down one line never lie in each other)
		const P3 Aside = RightOf(HeadingOf(R.Way, R.Out)) * (R.Aside * Smooth(60.0, 260.0, Ran));
		return P3(At.X + Off.X + Aside.X, At.Y + Off.Y + Aside.Y, At.Z);
	}

	bool Tale::FishAt(int Key, double T, Fish& Out) const
	{
		const auto It = Runs.find(Key);
		if (It == Runs.end() || It->second.StopT >= 0.0 || It->second.Ran < Lags(It->second)) { return false; }
		Out.Key = Key;
		Out.At = PlaceOf(It->second, &Out.Heading, &Out.Pitch, nullptr);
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
			const double ItsLong = LongOf(Ship);
			if (Near(At) - 0.5 * ItsLong > Reach) { continue; }
			const bool bBoat = Ship.Class == "ss";
			const double Down = bBoat ? DownBy(Ship) : 0.0, Draught = bBoat ? SeaUnder::BoatDraught : SeaUnder::DraughtOf(Ship.Class, Ship.Long);
			const bool bGoing = Ship.Doing == SeaShow::Fate::Sinking;
			Hull H;
			H.Mid = P3(At.X, At.Y, bBoat ? -SeaUnder::MiddleOf(std::max(0.0, Ship.Keel)) : -0.5 * Draught - (bGoing ? Ship.Under * 0.25 * Ship.Long : 0.0));
			H.Heading = Ship.Heading;
			H.Long = ItsLong;
			H.Beam = Ship.Beam;
			const double Fast = std::clamp(std::fabs(Ship.Speed) / (bBoat ? 9.0 : 13.0), 0.0, 1.0);
			H.Foam = Down > 3.0 ? 0.0 : std::clamp(std::fabs(Ship.Speed) / 8.0, 0.0, 1.0) * (1.0 - std::clamp(Ship.Under * 1.5, 0.0, 1.0));
			Out.Hulls.push_back(H);
			if (Fast > 0.05 && !(bGoing && Ship.Under > 0.4))
			{
				const double Hard = bBoat && Down > 3.0 ? 0.08 + 0.42 * Fast * Fast : 0.25 + 0.75 * Fast;
				const P3 Stern = At - AheadOf(Ship.Heading) * ((bBoat ? 0.47 : 0.449) * ItsLong) + Up(-Down - (bBoat ? 0.62 : 0.80) * Draught);
				LayScrews(Stern, Ship.Heading, std::fabs(Ship.Speed), Hard, bBoat ? 1.6 : Ship.Class == "mv" ? 0.0 : 0.21 * Ship.Beam, LuckOf(Ship.Key, 2), Out.Clouds);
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
			F.At = PlaceOf(R, &F.Heading, &F.Pitch, &Ran);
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
			const double Left0 = R.T0 + R.Nth * Apart;
			if (R.bBoat && Near(R.Muzzle) < Reach) { LayTubeAir(R.Muzzle + RightOf(R.Out) * (R.Nth % 2 == 0 ? -0.75 : 0.75) + Up(R.Nth % 4 < 2 ? 0.0 : -0.95), R.Out, T - Left0, R.Luck, Out.Clouds); }
			if (R.Ran < Lags(R)) { continue; } // (still in its tube)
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
			const double Far = Near(B.At);
			if (Far >= Reach) { continue; }
			if (B.bShip) { LayStrike(B.At, B.Off, B.Fore, T - B.T, B.Charge, B.Luck, Out.Clouds, Out.Blows); }
			else if (T < B.T)
			{
				SeaUnder::Drum D;
				D.At = B.At + Up(SinksOn * (B.T - T));
				D.Yaw = 360.0 * B.Luck + 40.0 * (T - B.Told);
				D.Tilt = 25.0 * std::sin(1.3 * (T - B.Told) + 6.0 * B.Luck);
				D.Key = static_cast<uint64_t>(B.Luck * 1e6);
				Out.Late.push_back(D);
			}
			else
			{
				LayBurst(B.At, T - B.T, B.Charge, B.Luck, Far < 45.0 ? 7 : Far < 90.0 ? 4 : 0, Out.Clouds, Out.Blows);
				// (the blow of a near one shakes a veil of air and rust off her plates, all along her)
				const double Age = T - B.T;
				for (const Hull& H : Out.Hulls)
				{
					const double Gap = Length(B.At - H.Mid);
					if (H.Foam > 0.0 || Gap > 55.0 || Age > 4.0) { continue; }
					const double Much = 0.62 * std::min(1.0, 22.0 / std::max(Gap, 1.0)) * Smooth(0.0, 0.12, Age) * std::exp(-Age / 1.5);
					if (Much < 0.04) { continue; }
					const P3 Along = AheadOf(H.Heading) * (0.44 * H.Long);
					Cloud V;
					V.A = H.Mid - Along + Up(0.8 + 0.5 * Age);
					V.B = H.Mid + Along + Up(0.8 + 0.5 * Age);
					V.Ra = V.Rb = 0.62 * H.Beam + 0.7 * Age;
					V.Thick = Much; V.Luck = B.Luck + 0.77; V.Beads = 1.0;
					Out.Clouds.push_back(V);
				}
			}
		}
		LayWreckage(T, Eye, See, Out);
		const size_t Told = Drums.size();
		for (size_t K = 0; K < Told + Out.Late.size(); ++K)
		{
			const SeaUnder::Drum& D = K < Told ? Drums[K] : Out.Late[K - Told];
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

	void Tale::LayWreckage(double T, const P3& Eye, double See, Stirred& Out) const
	{
		// What a hit tears off a ship: flung out from her side and stopped by the water, then down past the eye, turning over.
		for (const Blast& B : Blasts)
		{
			const double Since = T - B.T;
			if (!B.bShip || Since < 0.05 || Since > 45.0 || std::hypot(B.At.X - Eye.X, B.At.Y - Eye.Y) > 1.3 * See) { continue; }
			for (int K = 0; K < 14; ++K)
			{
				auto Of = [&B, K](int Which) { return ConvoyLook::Hash01(static_cast<uint64_t>(B.Luck * 1e6) + static_cast<uint64_t>(K) * 7919ull + static_cast<uint64_t>(Which) * 104729ull); };
				const double Heavy = Of(1), Falls = 0.9 + 1.7 * Heavy, S = std::max(0.0, Since - 0.8 * Of(2));
				const double Flung = (5.0 + 13.0 * Of(3)) * (1.0 - std::exp(-Since * 2.6)), Swings = 0.8 * (1.0 - Heavy) + 0.25, Beat = 0.7 + 0.8 * Of(4);
				Scrap P;
				P.Which = K % 5 == 4 ? 2 : K % 3 == 2 ? 1 : 0;
				P.Size = P.Which == 0 ? 0.8 + 1.7 * Of(5) * Of(5) : 0.8 + 0.7 * Of(5);
				P.At = B.At + B.Off * (Flung * (0.45 + 0.55 * Of(6))) + B.Fore * (Flung * 1.5 * (Of(7) - 0.5) + Swings * std::sin(S * Beat + 6.0 * Of(8)));
				// (a hatch board comes back up)
				P.At.Z += P.Which == 2 ? std::min(0.5 * S, -B.At.Z - 0.3) : (4.0 * Of(9) - 1.5) * (1.0 - std::exp(-Since * 2.0)) - Falls * S - 0.35 * Swings * std::cos(2.0 * (S * Beat + 6.0 * Of(8)));
				P.At.Z = std::min(P.At.Z, -0.3);
				P.Heading = 360.0 * Of(10) + S * (30.0 + 60.0 * Of(11));
				P.Pitch = P.Which == 1 ? 60.0 * std::sin(S * 0.5 + 6.0 * Of(12)) : 360.0 * Of(12) + S * (25.0 + 70.0 * Of(13));
				if (std::hypot(P.At.X - Eye.X, P.At.Y - Eye.Y) > See) { continue; }
				Out.Scraps.push_back(P);
				if (K % 4 == 0 && P.Which == 0)
				{
					Cloud C;
					C.A = P.At + Up(0.3);
					C.B = P.At + Up(4.0 + 1.5 * Falls);
					C.B.Z = std::min(C.B.Z, -0.4);
					C.Ra = 0.14; C.Rb = 0.38;
					C.Thick = 0.7 * (1.0 - Smooth(8.0, 25.0, Since));
					C.Luck = Of(14); C.Beads = 1.0;
					Out.Clouds.push_back(C);
				}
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
			if (T < W.When - Attacks::Mouth)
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
		if (T < W.When - Attacks::Below)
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

	Cuts CutsOf(const SeaUnder::Window& W, bool bDrop)
	{
		Cuts C;
		const bool bBursts = W.FirstBurst > W.From + 2.0;
		const double First = bBursts ? W.FirstBurst : W.Until, Last = bBursts ? std::max(W.LastBurst, First) : W.Until;
		const double Whole = std::min(First, W.Until) - W.From;
		C.Opens = W.From + (bDrop && Whole > 14.0 ? std::min(6.2, 0.26 * Whole) : 0.0);
		C.Breaks = bBursts ? std::max(First - 2.2, W.From + 5.5) : W.Until + 1.0;
		C.Rides = W.What == SeaUnder::Kind::Pattern && bBursts && Whole > 14.0 ? C.Breaks - std::clamp(0.27 * Whole, 4.0, 7.5) : C.Breaks + 1.0;
		C.Falls = C.Opens + std::clamp(0.45 * (std::min(C.Rides, std::min(C.Breaks, W.Until)) - C.Opens), 3.0, 9.0);
		const double Rings = Last + Tale::RippleMost + 0.9;
		C.Ebbs = bBursts && W.Until - Rings > 2.2 ? Rings : W.Until + 1.0;
		return C;
	}

	bool EyeOfHunt(const SeaUnder::Window& W, const SeaUnder::BoatPose& Boat, const Hunters& By, const std::vector<SeaUnder::Hull>& Others, double T, SeaUnder::EyePose& Out, int& OutPicture)
	{
		OutPicture = 9;
		if (T < W.From) { return false; }
		if (T > W.Until || !Boat.bThere) { return SeaUnder::EyeOf(W, Boat, Others, T, Out); }
		const P3 Ahead = AheadOf(Boat.Heading), Right = RightOf(Boat.Heading);
		const P3 Middle(Boat.At.X, Boat.At.Y, -SeaUnder::MiddleOf(Boat.Keel));
		const double Long = Boat.Long / 67.0;
		auto Place = [&](double Fore, double Aside, double Rise) { return Middle + Ahead * (Fore * Long) + Right * Aside + Up(Rise); };
		double Hand = W.Hand >= 0 ? 1.0 : -1.0;
		if (W.What == SeaUnder::Kind::Dive || W.What == SeaUnder::Kind::Rise)
		{
			const double Goes = std::clamp((T - W.From) / std::max(1.0, W.Until - W.From), 0.0, 1.0);
			OutPicture = 0;
			if (W.What == SeaUnder::Kind::Dive)
			{
				// Ahead of her and under her: she comes down out of the light at the eye, and past it.
				Out.Eye = Place(56.0 - 12.0 * Goes, Hand * (21.0 + 3.0 * Goes), -13.0 + 7.0 * Goes);
				Out.Look = Place(6.0, 0.0, 2.0);
				Out.Lens = 60.0;
			}
			else
			{
				// Under her quarter: she goes up away from the eye toward the light.
				Out.Eye = Place(-38.0 + 6.0 * Goes, Hand * 27.0, -17.0);
				Out.Look = Place(4.0, 0.0, 4.0 + 3.0 * Goes);
				Out.Lens = 62.0;
			}
			Out.Eye = SeaUnder::ClearOf(Out.Eye, Boat, Others);
			Out.bUnder = true;
			return true;
		}
		// Where the eye would stand as the escort lets them go: under her way, her stern coming at it. (Never farther from the boat
		// than the pictures beside her: HuntOff.)
		P3 Under, Stern;
		if (By.Drop && By.Escort)
		{
			const P3 Fore = AheadOf(By.Drop->Heading), Aside = RightOf(By.Drop->Heading);
			Stern = By.Drop->At - Fore * (0.5 * By.Drop->Long);
			// (off her side away from the sun, so that she is dark against the light)
			Under = Stern + Fore * std::clamp(4.4 * By.Drop->Speed, 18.0, 50.0) + Aside * (Dot(Aside, AheadOf(By.SunFrom)) > 0.0 ? -14.0 : 14.0);
		}
		const bool bDrop = By.Drop && By.Escort && Length(P3(Under.X - W.HerAt.X, Under.Y - W.HerAt.Y, 0.0)) < HuntOff;
		const Cuts C = CutsOf(W, bDrop);
		// (the side the most of them come down on: the eye stands on the other, so she is dark before the flashes)
		// (as she lay when it went under: she turns, and the eye must not jump across her)
		const P3 To = Length(W.Near) > 0.5 ? W.Near : P3(W.Aim.X - W.HerAt.X, W.Aim.Y - W.HerAt.Y, 0.0);
		const double Side = Dot(To, RightOf(W.Heading));
		if (std::fabs(Side) > 0.1) { Hand = Side > 0.0 ? -1.0 : 1.0; }
		if (T < C.Opens)
		{
			// Her hull runs over the eye, her screws turning, and her charges splash in behind her and come down past it.
			const double Goes = (T - W.From) / std::max(1.0, C.Opens - W.From);
			OutPicture = 4;
			const P3 Now = P3(By.Escort->At.X, By.Escort->At.Y, 0.0) - AheadOf(By.Escort->Heading) * (0.5 * By.Drop->Long);
			const double Turns = Smooth(0.30, 1.0, Goes);
			Out.Eye = Under + Up(-12.5 - 1.5 * Goes);
			Out.Look = (Now + Up(-1.5)) * (1.0 - Turns) + (Stern + (Under - Stern) * 0.35 + Up(-7.5)) * Turns;
			Out.Lens = 74.0;
		}
		else if (T < C.Falls)
		{
			const double Goes = (T - C.Opens) / std::max(1.0, C.Falls - C.Opens);
			OutPicture = 0;
			Out.Eye = Place(47.0 - 5.0 * Goes, Hand * (29.0 - 3.0 * Goes), -10.0);
			Out.Look = Place(6.0, 0.0, 7.0);
			Out.Lens = 62.0;
		}
		else if (T >= C.Rides && T < C.Breaks && By.Down)
		{
			// Down with one of them, tumbling before the eye, until she shows under it.
			const P3 On = Middle - By.Down->At, Way = On * (1.0 / std::max(Length(On), 1.0));
			OutPicture = 5;
			Out.Eye = By.Down->At - Way * 2.3 + By.Aside * 0.75 + Up(0.35);
			Out.Look = By.Down->At + Way * 9.0 - By.Aside * 0.5;
			Out.Lens = 64.0;
		}
		else if (T < C.Breaks)
		{
			// On her casing before the tower, looking up past it: they come tumbling down on both sides of her.
			const double Goes = (T - C.Falls) / std::max(1.0, std::min(C.Rides, C.Breaks) - C.Falls);
			OutPicture = 1;
			Out.Eye = Place(27.0 - 3.0 * Goes, Hand * 10.5, -1.0);
			Out.Look = Place(5.0, -Hand * 3.0, 11.0 - 4.0 * Goes);
			Out.Lens = 72.0;
		}
		else if (T < C.Ebbs)
		{
			const double Goes = std::min(1.0, (T - C.Breaks) / std::max(1.0, std::min(C.Ebbs, W.Until) - C.Breaks));
			OutPicture = 2;
			Out.Eye = Place(17.0 - 6.0 * Goes, Hand * 50.0, -5.0);
			Out.Look = Place(1.0, 0.0, 3.5);
			Out.Lens = 68.0;
		}
		else
		{
			const double Goes = std::clamp((T - C.Ebbs) / 8.0, 0.0, 1.0);
			OutPicture = 3;
			Out.Eye = Place(57.0 - 5.0 * Goes, Hand * -27.0, 1.0);
			Out.Look = Place(12.0, 0.0, 3.5);
			Out.Lens = 60.0;
		}
		Out.Eye = SeaUnder::ClearOf(Out.Eye, Boat, Others);
		Out.bUnder = true;
		return true;
	}

	bool EyeOfFilm(const SeaUnder::Window& W, const SeaShow::Show& Show, Tale& Water, const std::vector<SeaUnder::Drum>& Down, const std::vector<SeaUnder::Hull>& Others, double SunFrom, double T, SeaUnder::EyePose& Out, int& OutPicture)
	{
		if (W.What == SeaUnder::Kind::Fire || W.What == SeaUnder::Kind::Strike)
		{
			OutPicture = T >= W.When - (W.What == SeaUnder::Kind::Fire ? Attacks::Mouth : Attacks::Below) ? 1 : 0;
			return EyeOfAttack(W, Show, Water, Others, SunFrom, T, Out);
		}
		const SeaShow::ShipOut* Boat = Show.Ship(W.Boat);
		// (posed only while the show draws her and her crew are below: else the eye is up over the pattern, as the director
		// planned it from the same show)
		SeaUnder::BoatPose Her = Boat ? SeaUnder::PoseOf(*Boat) : SeaUnder::BoatPose();
		Her.bThere = Her.bThere && Boat != nullptr && !SeaUnder::CrewUp(*Boat, T);
		Hunters By;
		By.SunFrom = SunFrom;
		if (W.What == SeaUnder::Kind::Pattern)
		{
			By.Escort = Show.Ship(W.Escort);
			By.Drop = Water.DropOf(W.Escort, W.Drop);
			if (Her.bThere && T >= CutsOf(W, true).Rides && T < W.FirstBurst) { By.Down = Water.Ridden(W, Down, P3(Her.At.X, Her.At.Y, -SeaUnder::MiddleOf(Her.Keel)), By.Aside); }
		}
		return EyeOfHunt(W, Her, By, Others, T, Out, OutPicture);
	}

	SeaUnder::EyePose EyeRound(const SeaUnder::BoatPose& Boat, const std::vector<SeaUnder::Hull>& Others, double Since, int Hand)
	{
		SeaUnder::EyePose Out;
		const double Round = Boat.Heading + (Hand >= 0 ? 1.0 : -1.0) * (32.0 + 2.6 * std::max(0.0, Since));
		const P3 Middle(Boat.At.X, Boat.At.Y, -SeaUnder::MiddleOf(Boat.Keel));
		const double Along = std::fabs(std::cos((Round - Boat.Heading) / 57.29577951));
		Out.Eye = SeaUnder::ClearOf(Middle + AheadOf(Round) * (39.0 + 14.0 * Along) + Up(-6.0 + 4.0 * std::sin(Since * 0.045)), Boat, Others);
		Out.Look = Middle + Up(2.5);
		Out.Lens = 62.0;
		return Out;
	}
}
