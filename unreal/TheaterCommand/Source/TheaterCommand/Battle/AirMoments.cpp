#include "Battle/AirMoments.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace AirMoments
{
	namespace
	{
		bool Flies(const AirShow::Group& G)
		{
			return G.Figures > 0 && G.Doing != AirShow::Act::Down && G.Job != "wait" && G.State != "gone" && G.State != "withdrawn";
		}

		/** It flies and has not turned away. */
		bool Presses(const AirShow::Group& G) { return Flies(G) && G.Doing != AirShow::Act::Rout && G.State != "routing" && G.Job != "home"; }

		bool FiresAt(const AirShow::Group& G, int At)
		{
			return std::any_of(G.Firing.begin(), G.Firing.end(), [At](const AirShow::Fire& F) { return F.On == At; });
		}

		bool Fights(const AirShow::Group& G) { return G.Doing == AirShow::Act::Fight || G.Engaged >= 0; }

		double Apart(const AirShow::Group& A, const AirShow::Group& B) { return std::hypot(A.X - B.X, A.Y - B.Y); }

		std::pair<int, int> KeyOf(const Moment& M) { return { static_cast<int>(M.What), M.What == Kind::Coming || M.What == Kind::Loose || M.What == Kind::Fight ? -1 : M.Group }; }
	}

	bool BombsGone(const std::vector<AirShow::PlaneOut>& Planes, int Id)
	{
		int Flying = 0, Gone = 0;
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (P.Group != Id || P.bFalling) continue;
			++Flying;
			Gone += P.bBombsGone ? 1 : 0;
		}
		return Gone * 2 > Flying;
	}

	std::vector<Moment> Now(const std::map<int, AirShow::Group>& Groups, const std::vector<AirShow::PlaneOut>& Planes, int Side)
	{
		std::vector<Moment> Out;
		// Whether one of his fighters is on that enemy, or making for it.
		auto Met = [&Groups, Side](int Enemy)
		{
			return std::any_of(Groups.begin(), Groups.end(), [Side, Enemy](const auto& Each)
			{
				const AirShow::Group& G = Each.second;
				return G.Side == Side && G.bFighter && Presses(G) && (G.Engaged == Enemy || G.Quarry == Enemy || FiresAt(G, Enemy));
			});
		};
		Moment Come{ Kind::Coming, -1, 0, 0, true }, Hard{ Kind::Fight, -1, 0, 0, false };
		double Nearest = 1.0e18, Least = 2.0;
		for (const auto& [Id, G] : Groups)
		{
			if (G.Side != Side || !Flies(G)) continue;
			if (!G.bFighter)
			{
				Moment At{ Kind::AtBombers, Id, 0, 0, true };
				for (const auto& [FoeId, Foe] : Groups)
				{
					if (Foe.Side == Side || !Foe.bFighter || !Presses(Foe)) continue;
					if (Foe.Engaged == Id || FiresAt(Foe, Id) || G.Engaged == FoeId)
					{
						++At.Count;
						At.Planes += Foe.N;
					}
					else if (const double Far = Apart(G, Foe); Foe.Quarry == Id && !Fights(Foe) && Far <= NearM && !Met(FoeId))
					{
						++Come.Count;
						Come.Planes += Foe.N;
						if (Far < Nearest)
						{
							Nearest = Far;
							Come.Group = FoeId;
						}
					}
				}
				if (At.Count > 0) Out.push_back(At);
				if (G.Run > 0.0 && !BombsGone(Planes, Id)) Out.push_back({ Kind::OurRun, Id, 1, 0, false });
			}
			if (G.State == "wavering" && G.Job != "home") Out.push_back({ Kind::Wavering, Id, 1, 0, true });
			if (Fights(G) && Presses(G))
			{
				++Hard.Count;
				const double Left = G.Figures0 > 0 ? static_cast<double>(G.Figures) / G.Figures0 : 1.0;
				if (Left < Least)
				{
					Least = Left;
					Hard.Group = Id;
				}
			}
		}
		if (Come.Count > 0) Out.push_back(Come);
		if (Hard.Count > 0) Out.push_back(Hard);
		if (Side == 1)
		{
			const bool bFree = std::any_of(Groups.begin(), Groups.end(), [](const auto& Each) { return Each.second.Side == 1 && Each.second.bFighter && Presses(Each.second) && !Fights(Each.second); });
			Moment In{ Kind::Loose, -1, 0, 0, true };
			int Biggest = -1;
			for (const auto& [Id, G] : Groups)
			{
				if (G.Side == Side || G.bFighter || !Presses(G) || BombsGone(Planes, Id)) continue;
				if (G.Run > 0.0) Out.push_back({ Kind::TheirRun, Id, 1, 0, true });
				else if (bFree && !Met(Id))
				{
					++In.Count;
					In.Planes += G.N;
					if (G.N > Biggest)
					{
						Biggest = G.N;
						In.Group = Id;
					}
				}
			}
			if (In.Count > 0) Out.push_back(In);
		}
		std::stable_sort(Out.begin(), Out.end(), [](const Moment& A, const Moment& B) { return std::make_tuple(static_cast<int>(A.What), -A.Count) < std::make_tuple(static_cast<int>(B.What), -B.Count); });
		return Out;
	}

	double FlaresIn(double RedAt, double GreenAt, double Battle, double Scale)
	{
		if (GreenAt >= 0.0) return Battle < GreenAt ? GreenAt - Battle : -1.0;
		if (RedAt < 0.0) return -1.0;
		// (never under 0: they may fall a step late)
		return std::max(0.0, RedAt + GreenAfter / std::max(0.1, Scale) - Battle);
	}

	bool GreenNext(const std::map<int, AirShow::Group>& Groups, double Flares)
	{
		if (Flares < 0.0) return false;
		for (const auto& [Id, G] : Groups)
		{
			if (G.Side == 0 && !G.bFighter && Presses(G) && !(G.Dark.bGreen && !G.Dark.bBeen)) return false;
		}
		return true;
	}

	double CalmFor(const std::map<int, AirShow::Group>& Groups, const std::vector<AirShow::PlaneOut>& Planes, const Field& At)
	{
		// (metres a battle second, as the views give a group's own speed)
		const auto Pace = [&At](const AirShow::Group& G) { return std::max(G.Speed, (G.bFighter ? FighterMs : BomberMs) * std::max(0.1, At.Scale)); };
		double Least = At.Flares < 0.0 ? CalmMost : std::min(CalmMost, At.Flares);
		for (const auto& [Id, G] : Groups)
		{
			if (!Flies(G)) continue;
			if (Fights(G) || !G.Firing.empty()) return 0.0;
			if (G.Side == 0 && !G.bFighter && Presses(G) && !BombsGone(Planes, Id))
			{
				if (G.Run > 0.0) return 0.0;
				// (one that waits for the green flares flies its circle at the target's ring first, and is on it from Round 0 on)
				const double ToFly = G.Dark.bGreen && !G.Dark.bBeen ? std::clamp(1.0 - G.Dark.Round, 0.0, 1.0) * CircleM / Pace(G) : 0.0;
				if (G.Dark.Round >= 0.0 && ToFly > 0.0)
				{
					Least = std::min(Least, ToFly);
					continue;
				}
				const double Away = std::hypot(G.X - At.X, G.Y - At.Y);
				// (the views tell of the guns up to a kilometre inside their ring; none by then: this target has none)
				const bool bToGuns = G.Flak.empty() && Away > At.Guns - 1000.0;
				Least = std::min(Least, std::max(0.0, Away - (bToGuns ? At.Guns : At.Ring)) / Pace(G) + (bToGuns ? 0.0 : ToFly));
			}
			if (!G.bFighter || !Presses(G)) continue;
			for (const auto& [FoeId, Foe] : Groups)
			{
				// (one on its way home is left alone, but by a squadron that is after it)
				if (Foe.Side != G.Side && (Presses(Foe) || (Flies(Foe) && G.Quarry == FoeId))) Least = std::min(Least, std::max(0.0, Apart(G, Foe) - MeetM) / (Pace(G) + Pace(Foe)));
			}
		}
		return Least;
	}

	bool UnderFlak(const std::map<int, AirShow::Group>& Groups)
	{
		return std::any_of(Groups.begin(), Groups.end(), [](const auto& P) {
			return P.second.Side == 0 && !P.second.bFighter && Flies(P.second) && !P.second.Flak.empty();
		});
	}

	std::string Says(const Moment& M, const std::string& Name)
	{
		const std::string Many = M.Planes < 10 ? std::string() : std::to_string(M.Planes / 10 * 10) + "+ ";
		switch (M.What)
		{
		case Kind::AtBombers: return Many + "ENEMY FIGHTERS AT YOUR BOMBERS";
		case Kind::TheirRun: return "THE ENEMY'S BOMBERS ARE ON THEIR BOMB RUN";
		case Kind::Coming: return Many + "ENEMY FIGHTERS COMING AT YOUR BOMBERS";
		case Kind::Loose: return Many + "ENEMY BOMBERS: NO ONE IS ATTACKING THEM";
		case Kind::Wavering: return (Name.empty() ? std::string("ONE OF YOUR SQUADRONS") : Name) + " IS WAVERING";
		case Kind::OurRun: return "YOUR BOMBERS ARE ON THEIR BOMB RUN";
		case Kind::Fight: break;
		}
		return M.Count == 1 ? "ONE OF YOUR SQUADRONS IS IN A FIGHT" : std::to_string(M.Count) + " OF YOUR SQUADRONS ARE IN A FIGHT";
	}

	bool Book::IsNews(const Moment& M, double Battle) const
	{
		if (M.What == Kind::Fight) return false; // (there is always a fight: it asks for nothing)
		const auto It = Seen.find(KeyOf(M));
		// (more of them than when he was there is news again)
		return It == Seen.end() || Battle - It->second.At > Again || Battle < It->second.At || M.Count > It->second.Count;
	}

	void Book::Read(std::vector<Moment> There, double Battle, int Watched)
	{
		All = std::move(There);
		Offer = -1;
		int Best = -1, Still = -1;
		for (size_t K = 0; K < All.size(); ++K)
		{
			const Moment& M = All[K];
			// (where his eye is already he needs no telling, and has been there)
			if (Watched >= 0 && M.Group == Watched)
			{
				Been& B = Seen[KeyOf(M)];
				B.At = Battle;
				B.Count = std::max(B.Count, M.Count);
				continue;
			}
			if (!IsNews(M, Battle)) continue;
			if (Best < 0) Best = static_cast<int>(K);
			if (KeyOf(M) == KeyOf(Last)) Still = static_cast<int>(K);
		}
		const bool bHeld = Still >= 0 && Battle >= OfferedAt && Battle - OfferedAt < Stays;
		Offer = bHeld ? Still : Best;
		if (Offer >= 0 && Offer != Still)
		{
			OfferedAt = Battle;
			Last = All[static_cast<size_t>(Offer)];
		}
	}

	int Book::Take(double Battle)
	{
		if (All.empty()) return -1;
		size_t K = 0;
		if (Offer >= 0) K = static_cast<size_t>(Offer);
		else
		{
			for (size_t I = 0; I < All.size(); ++I)
			{
				if (KeyOf(All[I]) == Went) K = (I + 1) % All.size();
			}
		}
		const Moment& M = All[K];
		Went = KeyOf(M);
		Seen[Went] = { Battle, M.Count };
		Offer = -1;
		return M.Group;
	}

	const char* Book::QuietSays() const
	{
		if (!bGuns) return bToGreen ? "ALL QUIET UNTIL THE GREEN FLARES" : "ALL QUIET";
		if (bDark) return bToGreen ? "SEARCHLIGHTS AND FLAK UNTIL THE GREEN FLARES" : "SEARCHLIGHTS AND FLAK UNTIL THE TARGET";
		return "ONLY FLAK UNTIL THE TARGET";
	}

	void Book::Rest(double Calm, bool bFlak, double Battle, bool bNight, bool bGreen)
	{
		bGuns = bFlak;
		bDark = bNight;
		bToGreen = bGreen;
		if (Calm < (bQuiet ? CalmWorth - QuietOut : CalmWorth))
		{
			bQuiet = false;
			QuietFrom = -1.0;
			return;
		}
		if (QuietFrom < 0.0 || Battle < QuietFrom) QuietFrom = Battle;
		bQuiet = bQuiet || Battle - QuietFrom >= QuietIn;
	}
}
