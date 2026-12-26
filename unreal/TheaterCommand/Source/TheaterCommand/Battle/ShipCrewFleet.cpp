#include "Battle/ShipCrewFleet.h"

#include <algorithm>
#include <cmath>

namespace ShipCrew
{
	namespace
	{
		constexpr double Pi = 3.14159265358979, Gravity = 9.81;
		/** How far back a crew is played on from (seconds), and in what steps. */
		constexpr double Longest = 240.0, Slice = 0.2;
		/** Whoever goes into the sea sitting, or on his feet, is out of sight with his seat or his soles so deep (metres). */
		constexpr double SatUnder = 1.0, StoodUnder = 1.85;
		/** So long after the gong everyone has been at his post for a while. */
		constexpr double Settled = 50.0;
		/** A man's height in the picture is reckoned from this (metres). */
		constexpr double ManHigh = 1.75;

		uint32_t Stir(uint32_t X)
		{
			X ^= X >> 16;
			X *= 0x7FEB352Du;
			X ^= X >> 15;
			X *= 0x846CA68Bu;
			return X ^ (X >> 16);
		}
		/** One of a man's own numbers, 0 to 1. */
		double Own(uint32_t Seed, uint32_t Which) { return static_cast<double>(Stir(Seed + Which * 0x9E3779B9u) >> 8) / 16777216.0; }
		double Turned(double A) { return std::remainder(A, 2.0 * Pi); }
		Place Plus(const Place& A, const Place& B, double By = 1.0) { return { A.X + B.X * By, A.Y + B.Y * By, A.Z + B.Z * By }; }
		double Dot(const Place& A, const Place& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		double Long(const Place& A) { return std::sqrt(Dot(A, A)); }
		/** The level way of W, a unit long; Else where it has none. */
		Place Level(const Place& W, const Place& Else)
		{
			const double L = std::hypot(W.X, W.Y);
			return L > 1e-3 ? Place { W.X / L, W.Y / L, 0.0 } : Else;
		}

		/** A place on main turret House as she lies, with that turret at rest (MineOf's other way). */
		Place AtRest(const Place& At, int House, const Lying& L)
		{
			if (House < 0 || static_cast<size_t>(House) >= L.Houses.size()) return At;
			const ShipCrew::House& H = L.Houses[static_cast<size_t>(House)];
			const double C = std::cos(H.Turn), S = std::sin(H.Turn), X = At.X - H.Pivot.X, Y = At.Y - H.Pivot.Y;
			return { H.Pivot.X + X * C + Y * S, H.Pivot.Y + Y * C - X * S, At.Z };
		}

		/** How high the sea stands on her at a place of hers, in her own frame. */
		double SeaOn(const void* With, const Place& P)
		{
			const Lying& L = *static_cast<const Lying*>(With);
			const Frame& F = L.Under(P.X);
			// (on her beam ends or past them there is no deck left to stand on: the sea has all of it)
			if (F.Up.Z < 0.05) return 1.0e6;
			return (L.SeaZ - F.At.Z - P.X * F.Ahead.Z - P.Y * F.Starboard.Z) / F.Up.Z;
		}

		/** A man's place on her and the way he faces, turned with the turret he stands on. */
		Place MineOf(const Man& M, const Lying& L, double& OutFacing)
		{
			Place At = M.At;
			OutFacing = M.Facing;
			if (M.Group > 0 && static_cast<size_t>((M.Group - 1) / 2) < L.Houses.size())
			{
				const House& H = L.Houses[static_cast<size_t>((M.Group - 1) / 2)];
				const double C = std::cos(H.Turn), S = std::sin(H.Turn), X = At.X - H.Pivot.X, Y = At.Y - H.Pivot.Y;
				At.X = H.Pivot.X + X * C - Y * S;
				At.Y = H.Pivot.Y + X * S + Y * C;
				OutFacing += H.Turn;
			}
			return At;
		}
		/** How he stands in the scene, at that place on the part of her that is On. */
		Stance StandsAt(const Man& M, const Place& Is, double Faces, const Frame& On)
		{
			double Facing = Faces;
			const Place Mine = Tucked(M, Is, Facing);
			const Place Up = Upright(M, On.Vertical());
			Place Ahead { std::cos(Facing), std::sin(Facing), 0.0 };
			// (with his seat on her side his feet point down it, each man's a little his own way)
			if (M.State == Man::Is::OnSide) Ahead = { 0.5 * (Own(M.Seed, 43) - 0.5), M.Side * Up.Z, -M.Side * Up.Y };
			Ahead = Plus(Ahead, Up, -Dot(Ahead, Up));
			const double Len = Long(Ahead);
			Ahead = Len > 1e-4 ? Place { Ahead.X / Len, Ahead.Y / Len, Ahead.Z / Len } : Place { 1.0, 0.0, 0.0 };
			Stance S;
			S.At = On.Point(M.Kick != 0.0 ? Plus(Mine, Ahead, -M.Kick) : Mine);
			S.Ahead = On.Way(Ahead);
			S.Up = On.Way(Up);
			S.Tall = M.Tall;
			Shown(M, S.A, S.B, S.Share);
			return S;
		}
	}

	Place Frame::Point(const Place& P) const { return Plus(At, Way(P)); }
	Place Frame::Way(const Place& W) const
	{
		return { Ahead.X * W.X + Starboard.X * W.Y + Up.X * W.Z, Ahead.Y * W.X + Starboard.Y * W.Y + Up.Y * W.Z, Ahead.Z * W.X + Starboard.Z * W.Y + Up.Z * W.Z };
	}

	double Fleet::Roll()
	{
		Dice = Stir(Dice + 0x9E3779B9u);
		return static_cast<double>(Dice >> 8) / 16777216.0;
	}

	int Fleet::KindOf(const std::string& Nation, bool bCarrier, bool bWhites)
	{
		const std::string Name = Nation + (bCarrier ? " carrier" : "") + (bWhites ? " whites" : "");
		for (size_t K = 0; K < All.size(); ++K)
		{
			if (All[K].Nation == Name) return static_cast<int>(K);
		}
		Kind New;
		New.Nation = Name;
		New.File = FileOf(Nation);
		New.Helmet = HelmetOf(Nation);
		New.Looks = LooksOf(Nation, bCarrier, bWhites);
		for (size_t L = 0; L < New.Looks.size(); ++L)
		{
			const LookRow& Row = New.Looks[L];
			std::vector<int>& Wears = New.Wears[static_cast<size_t>(Row.For)];
			Wears.insert(Wears.end(), static_cast<size_t>(std::max(1, Row.Share)), static_cast<int>(L));
			if (Row.For == Job::Hand && Row.Helmet == 0) New.Swims = static_cast<int>(L);
		}
		// (a job this navy has no dress for: a deck hand's)
		for (std::vector<int>& Wears : New.Wears)
		{
			if (Wears.empty()) Wears = New.Wears[static_cast<size_t>(Job::Hand)];
			if (Wears.empty()) Wears.push_back(0);
		}
		if (bStations)
		{
			// (before the gong, and until they have come to their posts, those with a helmet have their caps on)
			const size_t Many = New.Looks.size();
			New.Capped.assign(Many, -1);
			for (size_t L = 0; L < Many; ++L)
			{
				if (New.Looks[L].Helmet == 0) continue;
				LookRow Capped = New.Looks[L];
				Capped.Name += ", his cap on";
				Capped.Helmet = 0;
				Capped.Same = static_cast<int>(L);
				New.Capped[L] = static_cast<int>(New.Looks.size());
				New.Looks.push_back(std::move(Capped));
			}
		}
		All.push_back(std::move(New));
		return static_cast<int>(All.size()) - 1;
	}

	void Fleet::Clear()
	{
		Ships.clear();
		Water.clear();
		Splashes.clear();
		bBegun = false;
	}

	void Fleet::Lay(int Id, const std::shared_ptr<const Plan>& Her, int Of, uint32_t Seed)
	{
		Ships.erase(Id);
		if (!Her || Of < 0 || static_cast<size_t>(Of) >= All.size()) return;
		Aboard& New = Ships[Id];
		New.Her = Her;
		New.Id = Id;
		New.Of = Of;
		New.Seed = Seed | 1u;
		New.bCruises = bStations;
	}

	int Fleet::Hands(int Id) const
	{
		const auto It = Ships.find(Id);
		return It == Ships.end() ? 0 : static_cast<int>(It->second.Her->Posts.size() + It->second.Her->Beats.size());
	}

	Happening Splashed(double At, double Dx, double Dy, double Heading, double Speed, double High)
	{
		Happening Out;
		Out.What = Happening::Is::Water;
		Out.At = At;
		Out.Foot = { Dx * std::sin(Heading) + Dy * std::cos(Heading), Dx * std::cos(Heading) - Dy * std::sin(Heading), 0.0 };
		Out.High = High;
		Out.Falls = 3.4 * std::sqrt(std::max(High, 0.0) / 40.0); // (the last of it a little later: SeaDeluge::Over)
		Out.Speed = Speed;
		return Out;
	}

	void Fleet::Tell(int Id, const Happening& What)
	{
		const auto It = Ships.find(Id);
		if (It == Ships.end()) return;
		std::vector<Happening>& Told = It->second.Told;
		if (What.What == Happening::Is::Water)
		{
			// (hundreds in a battle, and once it is down nobody asks for it again)
			for (size_t K = It->second.Played; K-- > 0;)
			{
				if (Told[K].What != Happening::Is::Water) continue;
				Told.erase(Told.begin() + static_cast<std::ptrdiff_t>(K));
				--It->second.Played;
			}
			if (Told.size() >= 96) return;
		}
		// (a ship is lost once; and more blows than this no crew remembers)
		if (What.What == Happening::Is::Lose && Lost(Id)) return;
		if (Told.size() >= 64 && What.What == Happening::Is::Strike) return;
		size_t Where = Told.size();
		while (Where > 0 && Told[Where - 1].At > What.At) --Where;
		// (one told late, behind what has been played: played next)
		Where = std::max(Where, It->second.Played);
		Told.insert(Told.begin() + static_cast<std::ptrdiff_t>(Where), What);
	}

	bool Fleet::Lost(int Id) const
	{
		const auto It = Ships.find(Id);
		return It != Ships.end() && std::any_of(It->second.Told.begin(), It->second.Told.end(), [](const Happening& H) { return H.What == Happening::Is::Lose; });
	}

	void Fleet::Burns(int Id, std::vector<double>& Out) const
	{
		Out.clear();
		const auto It = Ships.find(Id);
		if (It == Ships.end()) return;
		for (const Happening& H : It->second.Told)
			if (H.What == Happening::Is::Strike && H.Hard >= 2.0) Out.push_back(H.Along * It->second.Her->Long);
	}

	bool Fleet::AtRail(int Id, int Side, std::vector<double>& Out) const
	{
		Out.clear();
		const auto It = Ships.find(Id);
		if (It == Ships.end() || !It->second.Men.Begun()) return false;
		for (const Man& M : It->second.Men.Men())
			if (M.State == Man::Is::AtRail && M.Side == Side) Out.push_back(M.At.X);
		return true;
	}

	void Fleet::Fights(int Id, bool bFires)
	{
		const auto It = Ships.find(Id);
		if (It != Ships.end()) It->second.bFires = bFires;
	}

	void Fleet::GunFires(int Id, int Gun, double Seconds)
	{
		const auto It = Ships.find(Id);
		if (It == Ships.end() || Gun < 1 || Gun > 512 || !(Seconds > 0.0)) return;
		std::vector<double>& Guns = It->second.Guns;
		if (Guns.size() <= static_cast<size_t>(Gun)) Guns.resize(static_cast<size_t>(Gun) + 1, -1.0e9);
		Guns[static_cast<size_t>(Gun)] = std::max(Guns[static_cast<size_t>(Gun)], Clock + Seconds);
	}

	int Fleet::Serves(int Id, int Gun) const
	{
		const auto It = Ships.find(Id);
		if (It == Ships.end() || Gun < 1) return 0;
		const Aboard& Her = It->second;
		if (Her.Men.Begun()) return Her.Men.At(Gun);
		// (not seen yet: her men are where her modeller stood them, unless she is lost)
		return Lost(Id) || static_cast<size_t>(Gun) >= Her.Her->AtGuns.size() ? 0 : Her.Her->AtGuns[static_cast<size_t>(Gun)];
	}

	bool Fleet::AtGun(int Id, int Gun, std::vector<GunHand>& Out) const
	{
		Out.clear();
		const auto It = Ships.find(Id);
		if (It == Ships.end() || !It->second.Men.Begun()) return false;
		const Aboard& Her = It->second;
		if (Gun < 1 || Lost(Id)) return true;
		for (const Man& M : Her.Men.Men())
		{
			if (M.State != Man::Is::AtPost || M.Post < 0 || Her.Her->Posts[static_cast<size_t>(M.Post)].Gun != Gun) continue;
			GunHand H;
			H.Feet = MineOf(M, Her.How, H.Facing);
			H.bSits = M.Now == Move::Sit;
			H.Head = static_cast<double>(M.Tall) * (H.bSits ? 1.16 : M.Now == Move::Sidle ? 1.57 - 0.27 * M.Low : 1.64);
			Out.push_back(H);
		}
		return true;
	}

	bool Fleet::Running(int Id, std::vector<Runner>& Out) const
	{
		Out.clear();
		const auto It = Ships.find(Id);
		if (It == Ships.end() || !It->second.Men.Begun()) return false;
		const Aboard& Her = It->second;
		if (!Her.Men.Runs()) return true;
		for (const Man& M : Her.Men.Men())
		{
			if (M.State != Man::Is::Called || M.Berth < 0) continue;
			const std::vector<Stretch>& On = Her.Her->Gong.Berths[static_cast<size_t>(M.Berth)].Way;
			if (M.Stage == 0 && M.Now != Move::Run && M.Now != Move::RunB && M.Now != Move::RunC && M.Now != Move::RunD) continue;
			Runner R;
			R.Feet = M.At;
			R.Facing = M.Facing;
			R.bLadder = M.bLadder;
			Place Was = M.At;
			for (size_t K = M.Stage; K < On.size(); ++K)
			{
				R.Left += Long(Plus(On[K].To, Was, -1.0));
				Was = On[K].To;
			}
			if (R.Left > 0.05) Out.push_back(R);
		}
		return true;
	}

	bool Fleet::DoorsOf(int Id, std::vector<DoorNow>& Out) const
	{
		Out.clear();
		const auto It = Ships.find(Id);
		if (It == Ships.end() || !It->second.Men.Begun()) return false;
		const std::vector<Doorway>& Hers = It->second.Her->Gong.Doors;
		for (size_t K = 0; K < Hers.size(); ++K)
		{
			if (Hers[K].bShut) Out.push_back({ static_cast<int>(K), Hers[K].Sill, It->second.Men.Open(K) });
		}
		return !Out.empty();
	}

	void Fleet::HurtOf(const Aboard& Her, Hurt& Out)
	{
		Out = Hurt();
		double When = 0.0;
		Out.bStruck = Her.Men.Struck(Out.Burst, When, Out.Hard);
		Out.Ago = Her.Clock - When;
		std::vector<Crew::Fight> All;
		Her.Men.Fights(All);
		for (const Crew::Fight& One : All) Out.Parties.push_back({ One.Fire, One.Front, One.Back, One.Hands, One.Water > 0.3 ? 0.0 : -1.0, One.Until - Her.Clock });
	}

	bool Fleet::HurtNow(int Id, Hurt& Out) const
	{
		const auto It = Ships.find(Id);
		if (It == Ships.end() || !It->second.Men.Begun() || Lost(Id)) return false;
		HurtOf(It->second, Out);
		return true;
	}

	bool Fleet::Foresee(int Id, double Every, int Many, double GongIn, std::vector<std::vector<Foreseen>>& Out, Hurt* OutHurt)
	{
		Out.clear();
		const auto It = Ships.find(Id);
		if (It == Ships.end() || Lost(Id) || !(Every > 0.0)) return false;
		Aboard Her = It->second; // (a copy: what these do has not happened)
		const auto IsGong = [](const Happening& H) { return H.What == Happening::Is::Stations; };
		if (GongIn >= 0.0 && std::none_of(Her.Told.begin(), Her.Told.end(), IsGong))
		{
			Happening Gong;
			Gong.What = Happening::Is::Stations;
			Gong.At = Clock + GongIn;
			const auto After = std::find_if(Her.Told.begin(), Her.Told.end(), [&Gong](const Happening& H) { return H.At > Gong.At; });
			Her.Told.insert(After, Gong);
		}
		std::map<double, double> Plays; // (by when a party was sent: its water)
		for (int K = 0; K <= Many; ++K)
		{
			Play(Her, Clock + K * Every);
			if (OutHurt)
			{
				Hurt Now;
				HurtOf(Her, Now);
				for (const Hurt::Party& P : Now.Parties)
					if (P.Plays >= 0.0) Plays.try_emplace(P.Front.X * 1000.0 + P.Front.Y, K * Every);
				if (K == Many)
				{
					*OutHurt = Now;
					OutHurt->Ago -= Many * Every;
					for (Hurt::Party& P : OutHurt->Parties)
					{
						const auto From = Plays.find(P.Front.X * 1000.0 + P.Front.Y);
						P.Plays = From == Plays.end() ? -1.0 : From->second;
						P.Stays += Many * Every;
					}
				}
			}
			std::vector<Foreseen>& Then = Out.emplace_back();
			const std::vector<Man>& Hands = Her.Men.Men();
			for (size_t M = 0; M < Hands.size(); ++M)
			{
				const Man& One = Hands[M];
				if (One.State == Man::Is::Dead || One.State == Man::Is::Away || One.State == Man::Is::OnRope || One.State == Man::Is::OnSide) continue;
				Foreseen F;
				F.Feet = MineOf(One, Her.How, F.Facing);
				F.Feet = Tucked(One, F.Feet, F.Facing);
				const bool bLow = One.Now == Move::SitDeck, bSits = One.Now == Move::Sit, bHunches = One.Now == Move::Hunch;
				F.bDucks = One.State == Man::Is::Down;
				F.High = static_cast<float>(One.Tall * (bLow ? 0.80f : bHunches ? 1.46f : bSits || F.bDucks ? 1.16f : 1.64f));
				F.Whose = static_cast<int>(M);
				F.Gun = One.Post >= 0 ? Her.Her->Posts[static_cast<size_t>(One.Post)].Gun : 0;
				F.bLadder = One.bLadder;
				F.bRuns = One.State == Man::Is::Called && (One.Stage > 0 || One.Now == Move::Run || One.Now == Move::RunB || One.Now == Move::RunC || One.Now == Move::RunD);
				F.bThere = One.State == Man::Is::AtPost && !One.bCalled;
				Then.push_back(F);
			}
		}
		return true;
	}

	void Fleet::Begin(double Now, const Eye& From)
	{
		if (!bBegun) Before = Now;
		else Before = Clock;
		if (bBegun && Now < Clock - 0.5)
		{
			// (the clock has run back: what has not happened yet is forgotten, and told again when it does)
			Water.clear();
			for (auto& Each : Ships)
			{
				Aboard& Her = Each.second;
				Her.Told.erase(std::remove_if(Her.Told.begin(), Her.Told.end(), [Now](const Happening& H) { return H.At > Now; }), Her.Told.end());
				Her.Men = Crew();
				Her.Played = 0;
				std::fill(Her.Guns.begin(), Her.Guns.end(), -1.0e9);
			}
			Before = Now;
		}
		Clock = Now;
		bBegun = true;
		Seen = From;
		for (auto& Each : Ships) Each.second.bSeen = Each.second.bLies = false;
	}

	bool Fleet::Sees(int Id, const Place& Middle)
	{
		const auto It = Ships.find(Id);
		if (It == Ships.end()) return false;
		Aboard& Her = It->second;
		const Place To = Plus(Middle, Seen.At, -1.0);
		const double Far = Long(To), Round = 0.5 * Her.Her->Long + 20.0;
		Her.Off = std::max(1.0, Far - 0.5 * Her.Her->Long);
		if (ManHigh * Seen.PerMetre / Her.Off < SpeckFrom * (Her.bShown ? 1.0 : 1.08)) return false;
		if (Far > Round)
		{
			const double Away = std::acos(std::clamp(Dot(To, Seen.Ahead) / Far, -1.0, 1.0)) - std::asin(std::min(1.0, Round / Far));
			if (Away > Seen.Wide) return false;
		}
		Her.bSeen = true;
		return true;
	}

	void Fleet::Lies(int Id, const Lying& How)
	{
		const auto It = Ships.find(Id);
		if (It == Ships.end()) return;
		It->second.How = How;
		It->second.bLies = true;
	}

	void Fleet::Drop(const Aboard& Her, const Place& At, const Frame& On, uint32_t Seed, float Tall, const Place& Out, bool bJumps)
	{
		if (Water.size() >= 220) return;
		Loose L;
		L.Of = Her.Of;
		L.Seed = Seed;
		L.Tall = Tall;
		L.At = On.Point(At);
		L.SeaZ = Her.How.SeaZ;
		const double Rise = bJumps ? 1.6 : 0.2, High = std::max(0.3, L.At.Z - L.SeaZ);
		const double Fall = (Rise + std::sqrt(Rise * Rise + 2.0 * Gravity * High)) / Gravity;
		const double Speed = bJumps ? std::max(1.8, 3.4 / std::max(0.6, Fall)) : 2.6;
		L.Goes = { Her.How.Goes.X * 0.8 + Out.X * Speed, Her.How.Goes.Y * 0.8 + Out.Y * Speed, Rise };
		L.Facing = std::atan2(Out.Y, Out.X) + 0.5 * (Own(Seed, 21) - 0.5);
		L.Bearing = L.Facing + 0.9 * (Own(Seed, 22) - 0.5);
		// (dressed as he was aboard)
		for (const Man& M : Her.Men.Men())
		{
			if (M.Seed != Seed) continue;
			L.For = M.For;
			L.bCap = M.bCap;
			break;
		}
		Water.push_back(L);
	}

	void Fleet::Overboard(Aboard& Her, double Now)
	{
		const auto Told = std::find_if(Her.Told.begin(), Her.Told.end(), [](const Happening& H) { return H.What == Happening::Is::Lose; });
		if (!bOwnWater || Told == Her.Told.end() || Told->At > Now) return;
		// (the word, the way to the rail, and a look at the water)
		if (Her.NextOver <= 0.0) Her.NextOver = Told->At + (Told->bQuick ? 1.6 : 11.0);
		for (int Most = 0; Now >= Her.NextOver && Most < 4; ++Most)
		{
			Her.NextOver += Told->bQuick ? 0.10 + 0.30 * Roll() : 0.45 + 1.2 * Roll();
			const int Side = Told->bQuick && Roll() < 0.5 ? -1 : Told->bQuick ? 1 : Told->Side >= 0 ? 1 : -1;
			Place At;
			uint32_t Whose = 0;
			bool bSlides = false;
			if (!Her.Men.TakeOver((Roll() - 0.5) * 0.9 * Her.Her->Long, Side, 0.3 * Her.Her->Long, At, Whose, &bSlides)) continue;
			if (bSlides) continue; // (TakeWent: he drops into the sea from the end of it)
			const Frame& On = Her.How.Under(At.X);
			Drop(Her, At, On, Whose, static_cast<float>(0.955 + 0.09 * Own(Whose, 1)), Level(On.Way({ 0.0, static_cast<double>(Side), 0.0 }), { 1.0, 0.0, 0.0 }), true);
		}
	}

	void Fleet::Play(Aboard& Her, double Now)
	{
		if (!Her.Men.Begun() || Now < Her.Clock - 0.5 || Now > Her.Clock + Longest)
		{
			double From = Now;
			for (const Happening& H : Her.Told)
			{
				if ((H.What != Happening::Is::Stations && H.What != Happening::Is::Water) || H.At > Now - Settled) From = std::min(From, H.At - 0.1);
			}
			From = std::max(From, Now - Longest);
			const bool bRung = std::any_of(Her.Told.begin(), Her.Told.end(), [From](const Happening& H) { return H.What == Happening::Is::Stations && H.At < From; });
			Her.Men.Begin(*Her.Her, Her.Seed, From, Her.bCruises && !bRung);
			Her.Clock = From;
			Her.Played = 0;
			Her.NextOver = 0.0;
			Her.Last.clear();
			// (the blows before that are long over; that she was lost is not)
			while (Her.Played < Her.Told.size() && Her.Told[Her.Played].At < From && (Her.Told[Her.Played].What == Happening::Is::Strike || Her.Told[Her.Played].What == Happening::Is::Stations || Her.Told[Her.Played].What == Happening::Is::Water)) ++Her.Played;
		}
		Her.Men.Lay(Her.How.Guns);
		while (Her.Clock < Now)
		{
			const double To = std::min(Now, Her.Clock + Slice);
			for (; Her.Played < Her.Told.size() && Her.Told[Her.Played].At <= To; ++Her.Played)
			{
				const Happening& H = Her.Told[Her.Played];
				switch (H.What)
				{
				case Happening::Is::Strike:
					if (H.Roof >= 0) Her.Men.StrikeRoof(H.Roof, H.Foot, AtRest(H.Foot, H.Roof, Her.How), H.Hard);
					else Her.Men.Strike(H.Along, H.Side, H.Hard);
					break;
				case Happening::Is::BlowUp: Her.Men.BlowUp(H.Along); break;
				case Happening::Is::FiresOut: Her.Men.FiresOut(); break;
				case Happening::Is::Stations: Her.Men.Call(); break;
				case Happening::Is::Water: Her.Men.Water(H.Foot, H.High, H.Falls, H.Speed); break;
				case Happening::Is::Lose:
					Her.Men.Lose(H.Side, H.bQuick);
					Her.Men.FromBelow(H.Below);
					break;
				}
			}
			Her.Men.Step(To, Her.bFires, Her.How.Rest.Vertical(), &SeaOn, &Her.How, Her.Guns.empty() ? nullptr : &Her.Guns);
			const size_t First = Water.size();
			Overboard(Her, To);
			for (const Went& W : Her.Men.TakeWent())
			{
				const Frame& On = Her.How.Under(W.At.X);
				const bool bScenes = W.bScenes && !bOwnWater;
				const size_t Were = Water.size();
				Drop(Her, W.At, On, W.Seed, W.Tall, Level(On.Way({ 0.0, W.At.Y > 0.0 ? 1.0 : -1.0, 0.0 }), { 1.0, 0.0, 0.0 }), false);
				if (Water.size() == Were)
				{
					if (bScenes) Her.InSea.push_back({ W.Seed, On.Point(W.At) });
					continue;
				}
				// (as fast as he came down it, and lying as he did)
				Loose& L = Water.back();
				const Place Runs = On.Way(W.Goes);
				const double Side = W.At.Y > 0.0 ? 1.0 : -1.0;
				L.Goes = { Her.How.Goes.X * 0.8 + Runs.X, Her.How.Goes.Y * 0.8 + Runs.Y, Runs.Z };
				L.Did = Move::Slip;
				L.Over = 0.0;
				L.Lay = On.Way(W.Steel);
				L.Feet = On.Way({ 0.0, Side * W.Steel.Z, -Side * W.Steel.Y });
				L.Rights = 1.0;
				L.Scene = bScenes ? Her.Id : -1;
			}
			// (those who went while nobody looked are where they have got to since)
			for (size_t K = First; To < Now - 1e-6 && K < Water.size(); ++K) Water[K].Since -= Now - To;
			Her.Clock = To;
		}
	}

	void Fleet::Swim(double Dt)
	{
		for (Loose& L : Water)
		{
			// (a man told of late has his time made up: Play took it off his clock)
			double Left = Dt;
			if (L.Does == Move::Drop && L.Since < 0.0)
			{
				Left += -L.Since;
				L.Since = 0.0;
			}
			while (Left > 1e-9)
			{
				const double Step = std::min(Left, L.Does == Move::Drop || L.bGoes ? 0.05 : 0.25);
				Left -= Step;
				L.Since += Step;
				L.DidSince += Step;
				if (L.Over < 1.0) L.Over = std::min(1.0, L.Over + Step / 0.3);
				if (L.Does != Move::Slip) L.Rights = std::max(0.0, L.Rights - Step / 0.45);
				auto Do = [&L](Move What)
				{
					L.Did = L.Does;
					L.DidSince = L.Since;
					L.Does = What;
					L.Since = 0.0;
					L.Over = 0.0;
				};
				if (L.bGoes)
				{
					// (the sea takes the way off him, and his own weight and clothes take him down till his head is under)
					const double Kept = std::exp(-3.0 * Step);
					L.Goes = { L.Goes.X * Kept, L.Goes.Y * Kept, -1.9 + (L.Goes.Z + 1.9) * Kept };
					L.At = Plus(L.At, L.Goes, Step);
					if (L.At.Z > L.SeaZ - (L.Does == Move::Slip ? SatUnder : StoodUnder)) continue;
					if (L.bScenes || !bOwnWater)
					{
						L.Until = -1.0; // (the scene's own man comes up for him)
						break;
					}
					L.bGoes = false;
					L.bUnder = true;
					L.Rights = 0.0;
					Do(Move::Tread);
					L.Over = 1.0;
					L.Until = 60.0;
				}
				else if (L.Does == Move::Drop)
				{
					L.At = Plus(L.At, L.Goes, Step);
					L.Goes.Z -= Gravity * Step;
					if (L.At.Z > L.SeaZ) continue;
					L.At.Z = L.SeaZ;
					// (he goes under as he fell, or as he sat if he has only just come off her side. Until 26 December he stood
					// upright on the sea's face for a moment, his hands at his chest, and sank from there: Move::Plunge)
					const bool bSits = L.Rights > 0.55;
					L.bGoes = true;
					if (L.Scene >= 0)
					{
						const auto Hers = Ships.find(L.Scene);
						if (Hers != Ships.end()) Hers->second.InSea.push_back({ L.Seed, L.At });
						L.Scene = -1;
						L.bScenes = true;
					}
					else if (Left < 0.5 && ShowsSplash(L.At)) Splashes.push_back(L.At); // (not one the clock has jumped past)
					if (bSits)
					{
						const double Sat = L.DidSince, Rose = L.Over;
						Do(Move::Slip);
						L.Since = Sat;
						L.Over = 1.0 - Rose;
					}
				}
				else if (L.Does == Move::Swim)
				{
					L.Facing += std::clamp(Turned(L.Bearing - L.Facing), -1.2 * Step, 1.2 * Step);
					const double Pace = PaceOf(Move::Swim) * (0.8 + 0.4 * Own(L.Seed, 24));
					L.At.X += std::cos(L.Facing) * Pace * Step;
					L.At.Y += std::sin(L.Facing) * Pace * Step;
					if (L.Since < L.Until) continue;
					Do(Move::Tread);
					L.Until = 60.0 + 90.0 * Own(L.Seed, 25);
				}
				else
				{
					L.Facing += 0.10 * std::sin(0.3 * L.Since + 6.0 * Own(L.Seed, 26)) * Step;
					if (L.bUnder)
					{
						L.At.Z = L.SeaZ - SeaSailors::StillUnder(L.Since);
						if (L.Since < 3.0) continue;
						// (up and his breath back: away from her)
						L.bUnder = false;
						L.At.Z = L.SeaZ;
						Do(Move::Swim);
						L.Until = 12.0 + 30.0 * Own(L.Seed, 23);
						continue;
					}
					if (L.Since > L.Until) L.At.Z -= 0.3 * Step;
					if (L.Since > L.Until + 6.0)
					{
						L.Until = -1.0;
						break;
					}
				}
			}
		}
		Water.erase(std::remove_if(Water.begin(), Water.end(), [](const Loose& L) { return L.Until < 0.0; }), Water.end());
	}

	void Fleet::Put(Picture& Out, Tally& Count, int Of, Job For, uint32_t Seed, bool bSwims, bool bCap, const Stance& Now, const Stance* Was) const
	{
		const Place To = Plus(Now.At, Seen.At, -1.0);
		const double Off = Long(To);
		if (Off < 0.4 || Out.Men >= MenMost) return;
		const double Points = ManHigh * Seen.PerMetre / Off;
		if (Points < 0.9 * SpeckFrom) return;
		if (Off > 14.0 && Dot(To, Seen.Ahead) < std::cos(std::min(Pi, Seen.Wide + 0.10)) * Off) return;
		const Size How = Points >= NearFrom && Count.Near < NearMost ? Size::Near : Points >= FarFrom ? Size::Far : Size::Speck;
		Count.Near += How == Size::Near ? 1 : 0;
		const Kind& Navy = All[static_cast<size_t>(Of)];
		const std::vector<int>& Wears = Navy.Wears[static_cast<size_t>(For)];
		int Look = bSwims ? Navy.Swims : Wears[(Seed >> 4) % Wears.size()];
		if (bCap && static_cast<size_t>(Look) < Navy.Capped.size() && Navy.Capped[static_cast<size_t>(Look)] >= 0) Look = Navy.Capped[static_cast<size_t>(Look)];
		const auto Row = Count.RowOf.emplace((Of * 64 + Look) * 4 + static_cast<int>(How), Out.Rows.size());
		if (Row.second)
		{
			Out.Rows.emplace_back();
			Out.Rows.back().Of = Of;
			Out.Rows.back().Look = Look;
			Out.Rows.back().How = How;
		}
		Drawn Man;
		Man.Now = Now;
		Man.Before = Was ? *Was : Now;
		// (his face: paler or browner, ruddier or sallower than the next man's)
		const float Light = static_cast<float>(0.80 + 0.28 * Own(Seed, 31)), Warm = static_cast<float>(0.05 * (Own(Seed, 32) - 0.4));
		Man.Tone[0] = Light * (1.f + Warm);
		Man.Tone[1] = Light;
		Man.Tone[2] = Light * (1.f - Warm);
		Man.Seed = Seed;
		Man.Points = static_cast<float>(Points);
		Out.Rows[Row.first->second].Men.push_back(Man);
		++Out.Men;
	}

	void Fleet::Runs(const Aboard& Her, Picture& Out) const
	{
		if (ManHigh * Seen.PerMetre / Her.Off < 9.0) return;
		// (nothing thinner than half a point of the picture, which would come and go)
		const double Least = 0.25 * Her.Off / Seen.PerMetre;
		std::vector<Jet> Wet;
		auto Lay = [&Her](std::vector<Rod>& Into, const Place& A, const Place& B, double Thick)
		{
			Rod R;
			R.From = Her.How.Under(A.X).Point(A);
			R.To = Her.How.Under(A.X).Point(B);
			R.WasFrom = Her.bWas ? Her.Was.Under(A.X).Point(A) : R.From;
			R.WasTo = Her.bWas ? Her.Was.Under(A.X).Point(B) : R.To;
			R.Thick = Thick;
			Into.push_back(R);
		};
		const Place Up = Her.How.Rest.Vertical();
		int Which = 0;
		for (const Hose& Laid : Her.Men.Hoses())
		{
			// (as she leans the men stand nearly upright, and what they hold is where their hands are)
			Hose H = Laid;
			for (size_t K = 0; K < H.Line.size() && K < H.Held.size(); ++K) H.Line[K] = Carried(H.Line[K], H.Held[K], Up);
			H.Nozzle = Carried(H.Nozzle, H.NozzleHeld, Up);
			for (size_t K = 0; K + 1 < H.Line.size(); ++K) Lay(Out.Hoses, H.Line[K], H.Line[K + 1], 0.04);
			const bool bFilmed = bFilmWater && Her.Off < SpoutsTo;
			if (bFilmed && H.Water > 0.02)
			{
				const Flight F = FlightOf(H);
				const Frame& On = Her.How.Under(F.From.X);
				Spout S;
				S.Id = Her.Id * 8 + Which;
				S.At = On.Point(F.From);
				S.Goes = On.Way(F.Goes);
				S.Falls = On.Way({ 0.0, 0.0, -F.Falls });
				S.Lasts = F.Lasts;
				S.Flow = H.Water;
				S.Off = Her.Off;
				Out.Spouts.push_back(S);
			}
			++Which;
			Wet.clear();
			Stream(H, Clock, Least, Wet, bFilmed);
			for (const Jet& J : Wet)
			{
				Lay(Out.Water, J.From, J.To, J.Thick);
				if (!Her.bWas) continue;
				// (it is not her that moves it: where that water was a frame ago)
				Rod& R = Out.Water.back();
				R.WasFrom = Her.Was.Under(J.From.X).Point(Plus(J.From, J.Goes, Before - Clock));
				R.WasTo = Her.Was.Under(J.From.X).Point(Plus(J.To, J.Goes, Before - Clock));
			}
		}
		for (const Rope& R : Her.Men.Ropes())
		{
			const Place D = Hangs(Up, R.Side);
			const double Down = (R.Edge.Z - SeaOn(&Her.How, R.Edge)) / std::max(0.3, -D.Z) + 1.0;
			if (Down < 0.5 || Down > 60.0) continue;
			Lay(Out.Ropes, R.Top, R.Edge, 0.02);
			Lay(Out.Ropes, R.Edge, Plus(R.Edge, D, Down), 0.02);
		}
	}

	void Fleet::Fits(const Aboard& Her, Picture& Out) const
	{
		const double Points = ManHigh * Seen.PerMetre / Her.Off;
		if (Points < 9.0) return;
		const Lying &Now = Her.How, &Was = Her.bWas ? Her.Was : Her.How;
		for (const Ladder& L : Her.Her->Gong.Ladders)
		{
			auto Bar = [&](const Place& A, const Place& B, double Thick) { Out.Ladders.push_back({ Now.Under(L.Foot.X).Point(A), Now.Under(L.Foot.X).Point(B), Was.Under(L.Foot.X).Point(A), Was.Under(L.Foot.X).Point(B), Thick }); };
			// Two bars and a rung to every foot of height. Where he steps off it onto a deck both go on over its head for his hands, a
			// little wider there for him to pass between them (Move::Crest), and bend over at the top; a wall's rim he takes hold of.
			const auto On = [&L](double Aside, double In, double Z) { return Place { L.Foot.X - Aside * L.OutY - In * L.OutX, L.Foot.Y + Aside * L.OutX - In * L.OutY, Z }; };
			const double High = L.Top - L.Foot.Z;
			// (her own ladder may go on up by itself)
			const bool bGrabs = !L.bRim && (L.bThought || L.Top < L.Head + 0.45);
			for (const double S : { -0.21, 0.21 })
			{
				const double Neck = L.bThought ? L.Head - 0.10 : std::min(L.Top, L.Head) - 0.20, Wide = S < 0.0 ? -0.25 : 0.25;
				if (L.bThought) Bar(On(S, 0.0, L.Foot.Z + 0.05), On(S, 0.0, bGrabs ? Neck : L.Head - 0.02), 0.018);
				if (!bGrabs) continue;
				Bar(On(S, 0.0, Neck), On(Wide, 0.0, L.Head + 0.18), 0.018);
				Bar(On(Wide, 0.0, L.Head + 0.18), On(Wide, 0.0, L.Head + 0.92), 0.018);
				if (Points < 26.0) continue;
				Bar(On(Wide, 0.0, L.Head + 0.92), On(Wide, 0.04, L.Head + 0.98), 0.018);
				Bar(On(Wide, 0.04, L.Head + 0.98), On(Wide, 0.13, L.Head + 0.98), 0.018);
			}
			if (!L.bThought || Points < 26.0) continue;
			const int Rungs = std::max(1, static_cast<int>(High / 0.305));
			for (int K = 0; K < Rungs; ++K)
			{
				const double Z = L.Top - 0.30 * K - 0.02;
				Bar(On(-0.21, 0.0, Z), On(0.21, 0.0, Z), 0.011);
			}
		}
		for (size_t K = 0; K < Her.Her->Gong.Doors.size(); ++K)
		{
			const Doorway& D = Her.Her->Gong.Doors[K];
			const double Open = Her.Men.Open(K);
			if (!D.bShut || Open <= 0.0) continue;
			auto Lay = [&](const Place& At, const Place& Faces, double Deep, bool bDark)
			{
				const Frame &A = Now.Under(D.Sill.X), &B = Was.Under(D.Sill.X);
				Panel P;
				P.At = A.Point(At);
				P.Out = A.Way(Faces);
				P.Up = A.Up;
				P.WasAt = B.Point(At);
				P.WasOut = B.Way(Faces);
				P.WasUp = B.Up;
				P.Deep = Deep;
				P.Wide = D.Wide;
				P.High = D.High;
				P.bDark = bDark;
				Out.Doors.push_back(P);
			};
			// The dark where her model has the leaf, and the leaf itself swung out about its hinge.
			const Place Away { D.OutX, D.OutY, 0.0 }, Along { -D.OutY, D.OutX, 0.0 };
			Place Middle = D.Sill;
			Middle.Z += D.Foot + 0.5 * D.High;
			Lay(Plus(Middle, Away, D.Proud + 0.012), Away, 0.02, true);
			const double A = 1.95 * Open * Open * (3.0 - 2.0 * Open), C = std::cos(A), S = std::sin(A);
			const Place Leaf { Along.X * -C + Away.X * S, Along.Y * -C + Away.Y * S, 0.0 }, Faces { Away.X * C + Along.X * S, Away.Y * C + Along.Y * S, 0.0 };
			Lay(Plus(Plus(Plus(Middle, Along, 0.5 * D.Wide), Leaf, 0.5 * D.Wide), Away, D.Proud + 0.045), Faces, 0.05, false);
		}
	}

	void Fleet::End(Picture& Out)
	{
		for (Picture::Row& Row : Out.Rows) Row.Men.clear();
		Out.Rows.clear();
		Out.Hoses.clear();
		Out.Spouts.clear();
		Out.Ropes.clear();
		Out.Water.clear();
		Out.Ladders.clear();
		Out.Doors.clear();
		Out.Men = Out.Ships = Out.InWater = 0;
		const double Dt = std::clamp(Clock - Before, 0.0, 30.0);
		std::vector<Aboard*> Near;
		for (auto& Each : Ships)
		{
			Aboard& Her = Each.second;
			if (Her.bSeen && Her.bLies) Near.push_back(&Her);
			else
			{
				Her.bShown = Her.bWas = false;
				Her.Last.clear();
			}
		}
		std::sort(Near.begin(), Near.end(), [](const Aboard* A, const Aboard* B) { return A->Off < B->Off; });
		Tally Count;
		int Room = MenMost;
		for (Aboard* One : Near)
		{
			Aboard& Her = *One;
			const int Many = static_cast<int>(Her.Her->Posts.size() + Her.Her->Beats.size());
			// (the two nearest whatever they carry; the rest as long as there is room)
			if (Out.Ships >= 2 && Many > Room)
			{
				Her.bShown = Her.bWas = false;
				Her.Last.clear();
				continue;
			}
			Room -= Many;
			++Out.Ships;
			Play(Her, Clock);
			const std::vector<Man>& Men = Her.Men.Men();
			Her.Last.resize(Men.size());
			for (size_t K = 0; K < Men.size(); ++K)
			{
				const Man& M = Men[K];
				Aboard::Kept& Kept = Her.Last[K];
				if (M.State == Man::Is::Away)
				{
					Kept.Whose = 0;
					continue;
				}
				const bool bSame = Kept.Whose == M.Seed;
				double Facing = 0.0;
				Place Mine = MineOf(M, Her.How, Facing);
				if (bSame && Kept.Group != M.Group)
				{
					Kept.Off = Plus(Kept.Mine, Mine, -1.0);
					Kept.OffLeft = 1.0;
				}
				else if (!bSame) Kept.OffLeft = 0.0;
				if (Kept.OffLeft > 0.0)
				{
					Kept.OffLeft = std::max(0.0, Kept.OffLeft - Dt);
					Mine = Plus(Mine, Kept.Off, Kept.OffLeft * Kept.OffLeft * (3.0 - 2.0 * Kept.OffLeft));
				}
				const Frame& On = Her.How.Under(Mine.X);
				// (a deck too steep to keep one's feet on: he goes down it and off her. And no way over from one of her halves to
				// the other)
				bool bSlips = On.Up.Z < 0.64 && M.State != Man::Is::OnRope && M.State != Man::Is::OnSide && Roll() < 7.0 * (0.70 - On.Up.Z) * std::min(Dt, 0.25);
				// (at the rail that has come up he goes over it instead, onto her side)
				if (bSlips && Her.Men.OverSide(K)) bSlips = false;
				const bool bGap = bSame && Her.How.bBroken && Her.bWas && Her.Was.bBroken && (Mine.X > Her.How.CutAt) != (Kept.Mine.X > Her.Was.CutAt);
				if (bSlips || bGap)
				{
					const Frame& From = bGap ? Her.How.Under(Kept.Mine.X) : On;
					const Place& At = bGap ? Kept.Mine : Mine;
					Drop(Her, { At.X, At.Y, At.Z + 0.3 }, From, M.Seed, M.Tall, bGap ? Level(From.Way({ Mine.X - At.X, 0.0, 0.0 }), { 1.0, 0.0, 0.0 }) : Level(From.Up, { 1.0, 0.0, 0.0 }), false);
					Her.Men.Gone(K);
					Kept.Whose = 0;
					continue;
				}
				const Stance S = StandsAt(M, Mine, Facing, On);
				// (set down elsewhere at once, about a gun that is laid anew at a film's cut: he has not raced there)
				const bool bSet = bSame && std::hypot(Mine.X - Kept.Mine.X, Mine.Y - Kept.Mine.Y) > 0.4 + 10.0 * Dt;
				Put(Out, Count, Her.Of, M.For, M.Seed, false, M.bCap, S, bSame && !bSet ? &Kept.Last : nullptr);
				Kept.Last = S;
				Kept.Mine = Mine;
				Kept.Group = M.Group;
				Kept.Whose = M.Seed;
			}
			Runs(Her, Out);
			if (Her.bCruises) Fits(Her, Out);
			Her.Was = Her.How;
			Her.bShown = Her.bWas = true;
		}
		Swim(Dt);
		Out.Splashes = std::move(Splashes);
		Splashes.clear();
		for (Loose& L : Water)
		{
			Man M;
			M.Now = L.Does;
			M.Time = L.Since;
			M.Was = L.Did;
			M.WasTime = L.DidSince;
			M.Over = L.Over;
			Stance S;
			S.At = L.At;
			S.Ahead = { std::cos(L.Facing), std::sin(L.Facing), 0.0 };
			if (L.Rights > 0.0)
			{
				const double W0 = L.Rights * L.Rights * (3.0 - 2.0 * L.Rights);
				Place Up = Plus({ 0.0, 0.0, 1.0 - W0 }, L.Lay, W0), Feet = Plus({ S.Ahead.X * (1.0 - W0), S.Ahead.Y * (1.0 - W0), 0.0 }, L.Feet, W0);
				const double A = std::max(1e-4, Long(Up));
				Up = { Up.X / A, Up.Y / A, Up.Z / A };
				Feet = Plus(Feet, Up, -Dot(Feet, Up));
				const double B = Long(Feet);
				if (B > 0.05)
				{
					S.Up = Up;
					S.Ahead = { Feet.X / B, Feet.Y / B, Feet.Z / B };
				}
			}
			S.Tall = L.Tall;
			Shown(M, S.A, S.B, S.Share);
			const bool bSwims = L.Does == Move::Swim || L.Does == Move::Tread; // (his helmet and coat are gone when he comes up)
			Put(Out, Count, L.Of, bSwims ? Job::Hand : L.For, L.Seed, bSwims, !bSwims && L.bCap, S, L.bLast ? &L.Last : nullptr);
			L.Last = S;
			L.bLast = true;
			++Out.InWater;
		}
	}

	bool Fleet::GoesOver(int Id, double Along, int Side, double Reach, Place& OutAt, uint32_t& OutSeed, bool& OutSlides)
	{
		OutSlides = false;
		const auto It = Ships.find(Id);
		if (It == Ships.end() || !It->second.bShown) return false;
		Place At;
		if (!It->second.Men.TakeOver(Along, Side, Reach, At, OutSeed, &OutSlides)) return false;
		OutAt = It->second.How.Under(At.X).Point(At);
		return true;
	}

	Fleet::Slide Fleet::Slides(int Id, uint32_t Whose, Place& OutAt) const
	{
		const auto It = Ships.find(Id);
		if (It == Ships.end()) return Slide::Nowhere;
		const Aboard& Her = It->second;
		for (const Man& M : Her.Men.Men())
		{
			if (M.Seed != Whose || M.State != Man::Is::OnSide) continue;
			OutAt = Her.How.Under(M.At.X).Point(M.At);
			return Slide::OnHer;
		}
		for (const Loose& L : Water)
		{
			if (L.Scene != Id || L.Seed != Whose) continue;
			OutAt = L.At;
			return Slide::OnHer;
		}
		for (const Aboard::Wet& W : Her.InSea)
		{
			if (W.Whose != Whose) continue;
			OutAt = W.At;
			return Slide::InSea;
		}
		return Slide::Nowhere;
	}

	bool Fleet::ShowsSplash(const Place& At) const
	{
		const double Off = std::max(1.0, Long(Plus(At, Seen.At, -1.0)));
		return ManHigh * Seen.PerMetre / Off >= SplashFrom;
	}
}
