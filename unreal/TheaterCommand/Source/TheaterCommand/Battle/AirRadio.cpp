#include "Battle/AirRadio.h"

#include "Battle/AirFeed.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace AirRadio
{
	using AirShow::Fx;
	using AirShow::FxKind;
	using AirShow::PlaneOut;
	using AirShow::Thing;
	using AirShow::ThingKind;

	namespace
	{
		constexpr double Pi = 3.14159265358979323846;
		constexpr double Deg = Pi / 180.0;

		double Wrap180(double A)
		{
			A = std::fmod(A, 360.0);
			if (A > 180.0) A -= 360.0;
			if (A <= -180.0) A += 360.0;
			return A;
		}
		double Dist(const Vec& A, const Vec& B) { return (A - B).Length(); }
		bool Starts(const std::string& S, const char* P) { return S.rfind(P, 0) == 0; }
		std::string Two(int N)
		{
			char B[16];
			std::snprintf(B, sizeof B, "%02d", N);
			return B;
		}
		std::string Three(int N)
		{
			char B[16];
			std::snprintf(B, sizeof B, "%03d", N);
			return B;
		}
		std::string Lower(std::string S)
		{
			for (char& C : S) if (C >= 'A' && C <= 'Z') C = static_cast<char>(C - 'A' + 'a');
			return S;
		}
		bool Flying(const PlaneOut& P) { return P.bShown && !P.bOnGround && !P.bFalling; }
		/** A picture call's own name, without a clock (pos.sun.02 and pos.sun.03 are the same picture). */
		std::string PosBase(const std::string& Cue)
		{
			if (Starts(Cue, "pos.sun.")) return "pos.sun";
			return Cue;
		}
		bool IsFight(const std::string& Task) { return Task == "attacking" || Task == "evading" || Task == "breaking" || Task == "covering"; }
	}

	// ---- The book ----

	bool Crew::Has(const std::string& Seat) const
	{
		return std::find(Seats.begin(), Seats.end(), Seat) != Seats.end();
	}

	std::string Crew::SectorSeat(int Clock, const std::string& Height) const
	{
		for (const Sector& S : Sectors)
		{
			const bool bClock = std::find(S.Clocks.begin(), S.Clocks.end(), Clock) != S.Clocks.end();
			const bool bHeight = std::find(S.Heights.begin(), S.Heights.end(), Height) != S.Heights.end();
			if (bClock && bHeight) return S.Seat;
		}
		return std::string();
	}

	bool Pack::HasBy(const std::string& Cue, const std::string& Seat) const
	{
		const auto It = ByCue.find(Cue);
		if (It == ByCue.end()) return false;
		for (int I : It->second) if (Lines[static_cast<size_t>(I)].Seat == Seat) return true;
		return false;
	}

	bool Book::Read(const std::string& Text, std::string& OutError)
	{
		AirFeed::Json Root;
		if (!AirFeed::Parse(Text, Root, OutError)) return false;
		const AirFeed::Json& Ns = Root["nations"];
		const AirFeed::Json& Ps = Root["packs"];
		if (!Ns.IsObject() || !Ps.IsObject())
		{
			OutError = "the book has no nations or packs";
			return false;
		}
		Nations.clear();
		Packs.clear();
		for (size_t I = 0; I < Ns.Keys.size(); ++I) Nations[Ns.Keys[I]] = Ns.Values[I].Str("");
		for (size_t I = 0; I < Ps.Keys.size(); ++I)
		{
			const AirFeed::Json& J = Ps.Values[I];
			Pack P;
			P.Key = Ps.Keys[I];
			P.Lang = J["lang"].Str("");
			P.Name = J["name"].Str("");
			const AirFeed::Json& Cs = J["crews"];
			for (size_t K = 0; K < Cs.Keys.size(); ++K)
			{
				const AirFeed::Json& CJ = Cs.Values[K];
				Crew C;
				for (const AirFeed::Json& S : CJ["seats"].Items) C.Seats.push_back(S.Str(""));
				const AirFeed::Json& St = CJ["stations"];
				for (size_t Q = 0; Q < St.Keys.size(); ++Q) C.Stations[St.Keys[Q]] = St.Values[Q].Str("");
				for (const AirFeed::Json& SJ : CJ["sectors"].Items)
				{
					Sector Sc;
					for (const AirFeed::Json& X : SJ["clocks"].Items) Sc.Clocks.push_back(X.Int());
					for (const AirFeed::Json& X : SJ["heights"].Items) Sc.Heights.push_back(X.Str(""));
					Sc.Seat = SJ["seat"].Str("");
					C.Sectors.push_back(Sc);
				}
				P.Crews[Cs.Keys[K]] = C;
			}
			for (const AirFeed::Json& LJ : J["lines"].Items)
			{
				Line L;
				L.Cue = LJ["cue"].Str("");
				L.Seat = LJ["seat"].Str("");
				L.Take = LJ["take"].Str("");
				L.Text = LJ["text"].Str("");
				L.Secs = std::max(0.2, LJ["secs"].Num(1.5));
				if (L.Cue.empty() || L.Take.empty()) continue;
				P.ByCue[L.Cue].push_back(static_cast<int>(P.Lines.size()));
				if (Starts(L.Cue, "chutes.")) P.MostChutes = std::max(P.MostChutes, std::atoi(L.Cue.c_str() + 7));
				P.Lines.push_back(L);
			}
			Packs[P.Key] = P;
		}
		if (Packs.empty())
		{
			OutError = "the book has no packs";
			return false;
		}
		return true;
	}

	const Pack* Book::PackOf(const std::string& Nation) const
	{
		const auto N = Nations.find(Nation);
		if (N == Nations.end()) return nullptr;
		const auto P = Packs.find(N->second);
		return P == Packs.end() ? nullptr : &P->second;
	}

	size_t Book::LineCount() const
	{
		size_t N = 0;
		for (const auto& P : Packs) N += P.second.Lines.size();
		return N;
	}

	// ---- What the cues name ----

	std::string CrewKindOf(const std::string& Model)
	{
		const size_t N = AirShow::ShapeOf(Model, false).Engines.size();
		return N >= 4 ? "heavy" : N >= 2 ? "medium" : "light";
	}

	std::string KindOf(const std::string& Model, bool bFighter)
	{
		if (!bFighter) return "bomber";
		const std::string M = Lower(Model);
		auto Has = [&M](const char* W) { return M.find(W) != std::string::npos; };
		if (Has("109")) return "bf109";
		if (Has("190")) return "fw190";
		if (Has("262")) return "me262";
		if (Has("zero") || Has("a6m")) return "zero";
		if (Has("202") || Has("macchi") || Has("folgore")) return "c202";
		if (Has("spitfire")) return "spitfire";
		if (Has("hurricane")) return "hurricane";
		if (Has("mustang") || Has("p-51") || Has("p51")) return "mustang";
		if (Has("warhawk") || Has("kittyhawk") || Has("tomahawk") || Has("p-40") || Has("p40")) return "warhawk";
		if (Has("wildcat") || Has("f4f")) return "wildcat";
		if (Has("hellcat") || Has("f6f")) return "hellcat";
		if (Has("yak")) return "yak";
		if (Has("d520") || Has("d.520") || Has("dewoitine")) return "d520";
		return std::string();
	}

	int ClockOf(const Vec& From, double Heading, const Vec& At, double* OutOff)
	{
		const double Bearing = std::atan2(At.X - From.X, At.Y - From.Y) / Deg; // clockwise from north
		const double Off = Wrap180(Bearing - Heading);
		if (OutOff) *OutOff = Off;
		int C = static_cast<int>(std::lround(Off / 30.0)); // -6 to 6
		if (C <= 0) C += 12;
		return C;
	}

	std::string HeightOf(const Vec& From, const Vec& At, double* OutElev)
	{
		const double Level = std::hypot(At.X - From.X, At.Y - From.Y);
		const double Elev = std::atan2(At.Z - From.Z, std::max(1e-6, Level)) / Deg;
		if (OutElev) *OutElev = Elev;
		return Elev > 15.0 ? "hi" : Elev < -15.0 ? "lo" : "lv";
	}

	double Rest(const std::string& Cue)
	{
		static const std::map<std::string, double> Exact = {
			{ "fire", 8.0 }, { "smoke", 8.0 }, { "kill", 3.0 }, { "hit", 8.0 }, { "imhit", 20.0 }, { "flakhit", 12.0 },
			{ "enemydown", 12.0 }, { "frienddown", 12.0 }, { "countchutes", 12.0 }, { "flak", 25.0 }, { "flaknear", 20.0 },
			{ "flakthick", 90.0 }, { "ext", 20.0 }, { "fireout", 20.0 }, { "check", 600.0 }, { "lull", 40.0 },
			{ "escortlull", 45.0 }, { "regroup", 90.0 }, { "meet", 240.0 }, { "attack", 20.0 }, { "ontail", 15.0 }, { "cover", 10.0 },
			{ "firing", 6.0 }, { "homeammo", 30.0 }, { "homehit", 30.0 }, { "falling", 30.0 }, { "bigdown", 15.0 },
			{ "checkin", 0.0 }, { "bailgo", 0.0 }, { "nochutes", 0.0 } };
		const auto It = Exact.find(Cue);
		if (It != Exact.end()) return It->second;
		static const std::vector<std::pair<const char*, double>> Families = {
			{ "spot.", 12.0 }, { "spotb.", 20.0 }, { "type.", 120.0 }, { "pos.", 45.0 }, { "warn.", 15.0 }, { "escort.", 60.0 },
			{ "killok.", 4.0 }, { "hit.", 12.0 }, { "enghit.", 60.0 }, { "feather.", 60.0 }, { "engfire.", 60.0 },
			{ "break.", 6.0 }, { "matedown.", 30.0 }, { "named.", 0.0 }, { "chutes.", 0.0 } };
		for (const auto& F : Families) if (Starts(Cue, F.first)) return F.second;
		return 60.0; // the run's calls and the rest said once: not again inside a minute
	}

	std::string EngineName(const std::string& Model, bool bFighter, int Engine)
	{
		const AirShow::Shape S = AirShow::ShapeOf(Model, bFighter);
		const size_t N = S.Engines.size();
		if (N <= 1) return "S";
		if (N >= 4) return std::to_string(std::max(1, std::min(4, Engine)));
		if (N == 2) return Engine <= 1 ? "L" : "R";
		const size_t I = static_cast<size_t>(std::max(1, std::min(static_cast<int>(N), Engine)) - 1);
		const double Y = S.Engines[I].Y;
		return Y < -0.5 ? "L" : Y > 0.5 ? "R" : "S";
	}

	std::string PartOf(const std::string& Model, bool bFighter, const Vec& Aim)
	{
		const AirShow::Shape S = AirShow::ShapeOf(Model, bFighter);
		if (std::fabs(Aim.Y) > std::max(1.0, S.Body * 1.2)) return Aim.Y < 0.0 ? "wingL" : "wingR";
		if (Aim.X > S.Long * 0.28) return "nose";
		if (Aim.X < -S.Long * 0.28) return "tail";
		if (Aim.Z > S.Body * 0.35) return "top";
		return "body";
	}

	Vec OwnFrame(const PlaneOut& P, const Vec& At)
	{
		const double H = P.Heading * Deg, G = P.Pitch * Deg, B = P.Bank * Deg;
		const Vec F(std::sin(H) * std::cos(G), std::cos(H) * std::cos(G), std::sin(G));
		const Vec R0(std::cos(H), -std::sin(H), 0.0);
		const Vec U0 = R0.Cross(F);
		const Vec R = R0 * std::cos(B) - U0 * std::sin(B);
		const Vec U = U0 * std::cos(B) + R0 * std::sin(B);
		const Vec D = At - P.At;
		return Vec(D.Dot(F), D.Dot(R), D.Dot(U));
	}

	// ---- The director ----

	Director::Director(std::shared_ptr<const Book> InBook, uint64_t Seed)
		: Words(std::move(InBook)), Roll(Seed ? Seed : 1)
	{
	}

	void Director::SetBoard(double InTargetX, double InTargetY, double InTargetR)
	{
		TargetX = InTargetX;
		TargetY = InTargetY;
		TargetR = std::max(100.0, InTargetR);
	}

	void Director::SetSun(const Vec& Toward)
	{
		bSun = Toward.Length() > 0.1;
		Sun = Toward.Unit();
	}

	void Director::Take(const std::vector<AirShow::Event>& Events)
	{
		for (const AirShow::Event& E : Events)
		{
			if (E.What != "air:lost" || E.Models < 1) continue;
			Lost L;
			L.Unit = E.Unit;
			L.Art = E.BomberArt;
			L.Chutes = E.Chutes;
			L.Models = E.Models;
			L.Kind = E.Kind;
			// (a glide down under control, onto the sea or the land: nobody jumps, and nobody counts chutes)
			L.bDitch = E.bDitch || E.How == "glide";
			L.bTold = true;
			Told.push_back(L);
		}
	}

	Director::Call Director::Make(const std::string& Cue, const std::string& Seat, double Rank, double Life) const
	{
		Call C;
		C.Cue = Cue;
		C.Seat = Seat;
		C.Rank = Rank;
		C.Life = Life;
		C.Born = AirNow;
		return C;
	}

	const AirShow::Shape& Director::ShapeFor(const std::string& Model, bool bFighter)
	{
		const std::string Key = Model + (bFighter ? "|f" : "|b");
		auto It = Shapes.find(Key);
		if (It == Shapes.end()) It = Shapes.emplace(Key, AirShow::ShapeOf(Model, bFighter)).first;
		return It->second;
	}

	std::string Director::StationNear(const PlaneOut& P, const Vec& Own, double Most)
	{
		const AirShow::Shape& S = ShapeFor(P.Model, P.bFighter);
		std::string Best;
		double BestD = Most;
		for (const auto& St : S.Stations)
		{
			const double D = Dist(St.second, Own);
			if (D < BestD)
			{
				BestD = D;
				Best = St.first;
			}
		}
		return Best;
	}

	const PlaneOut* Director::Plane(int Key) const
	{
		if (!Frame) return nullptr;
		const auto It = Index.find(Key);
		return It == Index.end() ? nullptr : &(*Frame)[It->second];
	}

	const PlaneOut* Director::Man(int Slot, bool bFalling) const
	{
		if (Slot < 0 || Slot > 3) return nullptr;
		const PlaneOut* P = Plane(MenKey[Slot]);
		if (!P || !P->bShown || P->bOnGround) return nullptr;
		return P->bFalling && !bFalling ? nullptr : P;
	}

	int Director::SeatKey(const std::string& Seat) const
	{
		if (Seats) return FocusKey;
		if (Seat.size() == 2 && Seat[0] == 'f' && Seat[1] >= '0' && Seat[1] <= '3') return MenKey[Seat[1] - '0'];
		return FocusKey;
	}

	bool Director::CanSpeak(const std::string& Seat, bool bFalling) const
	{
		if (Seats) return Seats->Has(Seat);
		if (Seat.size() != 2 || Seat[0] != 'f' || Seat[1] < '0' || Seat[1] > '3') return false;
		return Man(Seat[1] - '0', bFalling) != nullptr;
	}

	const Line* Director::LineFor(const std::string& Cue, const std::string& Seat, bool bAny, const Memo& M, bool bFalling, double NoRepeat)
	{
		if (!Voices) return nullptr;
		const auto It = Voices->ByCue.find(Cue);
		if (It == Voices->ByCue.end()) return nullptr;
		std::vector<const Line*> Mine, Others;
		for (int I : It->second)
		{
			const Line& L = Voices->Lines[static_cast<size_t>(I)];
			if (!CanSpeak(L.Seat, bFalling)) continue;
			(L.Seat == Seat ? Mine : Others).push_back(&L);
		}
		// Of a man's lines (or the crew's): one not among the cue's last few takes of this crew (half its lines) nor
		// said by any crew in the last 20 s, where there is one; none said by this crew within NoRepeat at all.
		const auto Last = M.Recent.find(Cue);
		auto Pick = [&](const std::vector<const Line*>& From, bool& bOutFresh) -> const Line*
		{
			std::vector<const Line*> Fresh, Ok;
			const size_t Keep = std::max<size_t>(1, From.size() / 2);
			for (const Line* L : From)
			{
				const auto Mt = M.TakeAt.find(L->Take);
				if (NoRepeat > 0.0 && Mt != M.TakeAt.end() && RealNow - Mt->second < NoRepeat) continue;
				// (nor heard from any crew within NoRepeat: the ear rides from plane to plane, and hears them all as one)
				const auto Ht = TakeSaid.find(L->Take);
				if (NoRepeat > 0.0 && Ht != TakeSaid.end() && RealNow - Ht->second < NoRepeat) continue;
				Ok.push_back(L);
				bool bRecent = false;
				if (Last != M.Recent.end())
					for (size_t K = 0; K < Last->second.size() && K < Keep; ++K)
						bRecent = bRecent || Last->second[Last->second.size() - 1 - K] == L->Take;
				const auto Gt = TakeSaid.find(L->Take);
				if (Gt != TakeSaid.end() && RealNow - Gt->second < 20.0) bRecent = true;
				if (!bRecent) Fresh.push_back(L);
			}
			bOutFresh = !Fresh.empty();
			const std::vector<const Line*>& Use = bOutFresh ? Fresh : Ok;
			if (Use.empty()) return nullptr;
			// (of those, the one heard longest ago, from any crew, or never: the same words do not come back while another
			// way to say them waits; among equals, by the roll)
			double Oldest = 1e300;
			std::vector<const Line*> Least;
			for (const Line* L : Use)
			{
				const auto Gt = TakeSaid.find(L->Take);
				const double At = Gt == TakeSaid.end() ? -1e300 : Gt->second;
				if (At < Oldest - 1e-9) { Oldest = At; Least.clear(); }
				if (At <= Oldest + 1e-9) Least.push_back(L);
			}
			return Least[static_cast<size_t>(Roll.Whole(0, static_cast<int>(Least.size()) - 1))];
		};
		bool bMineFresh = false, bOtherFresh = false;
		const Line* L = Pick(Mine, bMineFresh);
		if (bMineFresh || (!bAny && !Seat.empty())) return L;
		// (his own line again, or none: another of the crew who has a fresh one says it)
		const Line* O = Pick(Others, bOtherFresh);
		return (bOtherFresh || !L) ? O : L;
	}

	bool Director::Ready(const std::string& Cue, const Memo& M) const
	{
		const auto It = M.Said.find(Cue);
		if (It != M.Said.end() && RealNow < It->second + Rest(Cue)) return false;
		// (the same cue from another crew the listener has just heard: not again so soon; the calls a bomber's own run,
		// losses and bail-out make are her own and always said)
		static const char* const Own[] = { "twomin", "twominack", "onemin", "yours", "gotit", "doors", "doorsack", "leaddrop", "away",
			"bayclear", "doorsshut", "rally", "home", "checkin", "bailgo", "goingdown", "bail", "bailball", "straggle", "stragradio",
			"nochutes", "falling", "homeall" };
		bool bOwn = Starts(Cue, "named.") || Starts(Cue, "chutes.");
		for (const char* O : Own) bOwn = bOwn || Cue == O;
		const auto Ht = HeardAt.find(Cue);
		if (!bOwn && Ht != HeardAt.end() && RealNow < Ht->second + 0.75 * Rest(Cue)) return false;
		// (the calls of where they are, not in a breathless string: a moment between any two, longer on a fighter's
		// radio; the escort above not called every minute)
		if ((Starts(Cue, "spot") || Starts(Cue, "pos.")) && RealNow < M.SpotAt + (Seats ? 3.0 : 8.0)) return false;
		const auto Escort = M.Said.find("escort*");
		if (Starts(Cue, "escort.") && Escort != M.Said.end() && RealNow < Escort->second + 90.0) return false;
		return true;
	}

	bool Director::PosAllowed(const std::string& Pos) const
	{
		// (at most one picture for every three clock calls, and never the same picture twice running)
		return (PictureCalls + 1) * 3 <= ClockCalls && PosBase(Pos) != LastPos;
	}

	std::string Director::Watcher(const PlaneOut& B, const PlaneOut& Other, const std::string& Cue) const
	{
		if (!Seats || !Voices) return std::string();
		const int Clock = ClockOf(B.At, B.Heading, Other.At);
		const std::string Seat = Seats->SectorSeat(Clock, HeightOf(B.At, Other.At));
		if (!Seat.empty() && Voices->HasBy(Cue, Seat)) return Seat;
		for (const std::string& S : Seats->Seats) if (Voices->HasBy(Cue, S)) return S;
		return std::string();
	}

	void Director::Ask(const Call& C, const Memo& M)
	{
		if (!Voices) return;
		const bool bWorked = C.Cue == "spot" || C.Cue == "spotb";
		if (!bWorked && !Voices->Has(C.Cue)) return;
		if (!bWorked && C.Parent == 0 && !Ready(C.Cue, M) && !Starts(C.Cue, "pos.")) return;
		for (const Call& Q : Calls) if (Q.Cue == C.Cue && Q.About == C.About && Q.Parent == C.Parent && Q.Seat == C.Seat) return;
		Calls.push_back(C);
		if (Calls.size() > 24)
		{
			// (the least of them, the oldest of the least, goes)
			size_t Worst = 0;
			for (size_t I = 1; I < Calls.size(); ++I)
				if (Calls[I].Rank < Calls[Worst].Rank || (Calls[I].Rank == Calls[Worst].Rank && Calls[I].Born < Calls[Worst].Born)) Worst = I;
			Calls.erase(Calls.begin() + static_cast<long>(Worst));
		}
	}

	void Director::PlaceFlights(const std::vector<PlaneOut>& Planes)
	{
		// Each fighter's place in his flight, as first seen and kept: his group's leaders in key order, each with his
		// wingmen after him (fours of two pairs: f0 leads, f1 his wingman, f2 the second pair's leader, f3 his).
		std::map<int, std::vector<const PlaneOut*>> New;
		for (const PlaneOut& P : Planes) if (P.bFighter && !Slots.count(P.Key)) New[P.Group].push_back(&P);
		for (auto& G : New)
		{
			std::vector<const PlaneOut*>& List = G.second;
			std::sort(List.begin(), List.end(), [](const PlaneOut* A, const PlaneOut* B) { return A->Key < B->Key; });
			std::set<int> Here;
			for (const PlaneOut* P : List) Here.insert(P->Key);
			int& Next = NextIn[G.first];
			for (const PlaneOut* P : List)
			{
				// (a wingman whose leader is here comes with him)
				if (P->Leader >= 0 && (Here.count(P->Leader) || Slots.count(P->Leader))) continue;
				Next += Next % 2;
				Slots[P->Key] = { Next / 4, Next % 4 };
				++Next;
				for (const PlaneOut* W : List)
				{
					if (W->Leader != P->Key || Slots.count(W->Key)) continue;
					Slots[W->Key] = { Next / 4, Next % 4 };
					++Next;
				}
			}
			// (one who joins a leader placed before)
			for (const PlaneOut* P : List)
			{
				if (Slots.count(P->Key)) continue;
				Next += Next % 2;
				Slots[P->Key] = { Next / 4, Next % 4 };
				++Next;
			}
		}
	}

	void Director::Watch(const AirShow::Show& Show, const std::vector<Fx>& Effects)
	{
		// The whole battle, whoever is listened to: who begins falling, the loss each falls for, the chutes out of each,
		// each bomber's first bomb, the moments of the gunnery.
		NewFalls.clear();
		Changed.clear();
		std::set<int> FallingNow;
		for (const PlaneOut& P : *Frame)
		{
			if (!P.bFalling) continue;
			FallingNow.insert(P.Key);
			if (!Falling.count(P.Key)) NewFalls.push_back(P.Key);
		}
		Falling = FallingNow;
		for (const Fx& F : Effects)
			if (F.Kind == FxKind::Blast || (F.Kind == FxKind::Fall && F.What == "explode")) Blown.insert(F.Key);
		for (int K : NewFalls)
		{
			const PlaneOut* P = Plane(K);
			Lost L;
			L.Unit = P->Group;
			L.Art = P->NamedArt;
			int Best = -1;
			for (size_t I = 0; I < Told.size(); ++I)
			{
				const Lost& T = Told[I];
				if (T.Unit != P->Group || T.Models <= 0) continue;
				if (P->NamedArt >= 0 && T.Art == P->NamedArt) { Best = static_cast<int>(I); break; }
				if (Best < 0) Best = static_cast<int>(I);
			}
			if (Best >= 0)
			{
				Lost& T = Told[static_cast<size_t>(Best)];
				L = T;
				L.Models = 1;
				// (the loss's other models fall with no chutes and no name, as the show lets them go)
				T.Models--;
				T.Chutes = 0;
				T.Art = -1;
				if (T.Models <= 0) Told.erase(Told.begin() + Best);
			}
			Fell[K] = L;
		}
		for (const Thing& T : Show.Things())
		{
			if (T.Kind == ThingKind::Bomb && T.Key > 0 && !FirstBombAt.count(T.Key)) FirstBombAt[T.Key] = AirNow;
			// (a chute out this frame: the show ages each thing by the frame's air seconds as it is made)
			if (T.Kind != ThingKind::Chute || DAir <= 0.0) continue;
			if (T.Man.bOn)
			{
				// (Show::SetBail: he says himself whose he is, and is counted as his canopy fills, wherever he is by then)
				if (T.bOpen && T.Age - DAir < T.Man.Opens - 1e-9)
				{
					ChutesOf[T.Man.From]++;
					ChuteLast[T.Man.From] = AirNow;
				}
				continue;
			}
			if (T.Age > DAir + 1e-6) continue;
			int Best = -1;
			double BestD = 80.0;
			for (int K : Falling)
			{
				const PlaneOut* P = Plane(K);
				const double D = P ? Dist(P->At, T.At) : 1e9;
				if (D < BestD) { BestD = D; Best = K; }
			}
			if (Best < 0) continue;
			ChutesOf[Best]++;
			ChuteLast[Best] = AirNow;
		}
		const auto& Ms = Show.Moments();
		for (size_t I = 0; I < Ms.size(); ++I)
		{
			const auto& Mo = Ms[I];
			const auto Key = std::make_tuple(Mo.Kind, Mo.Shooter, Mo.Victim, Mo.Id);
			const auto It = MomentStage.find(Key);
			if (It != MomentStage.end() && It->second == Mo.Stage) continue;
			MomentStage[Key] = Mo.Stage;
			Changed.push_back(I);
		}
	}

	void Director::Choose(const Vec& Eye, int Locked, int Close)
	{
		// Whose radio: the lock, else the close view's, else the nearest to the eye (held a little past PickM).
		auto Usable = [this](int K) { const PlaneOut* P = Plane(K); return P && P->bShown && !P->bOnGround; };
		int Want = -1;
		if (Locked >= 0 && Usable(Locked)) Want = Locked;
		else if (Close >= 0 && Usable(Close)) Want = Close;
		else
		{
			const PlaneOut* Cur = FocusKey >= 0 && Usable(FocusKey) ? Plane(FocusKey) : nullptr;
			const double CurD = Cur ? Dist(Cur->At, Eye) : 1e18;
			int Best = -1;
			double BestD = PickM;
			for (const PlaneOut& P : *Frame)
			{
				if (!Flying(P)) continue;
				const double D = Dist(P.At, Eye);
				if (D < BestD) { BestD = D; Best = P.Key; }
			}
			// (and a crew just come to is kept a few seconds while it is heard at all, so that the radio does not flick
			// from one to the next as a stream of them goes by)
			const bool bHold = Cur && (CurD <= HoldM || (CurD <= FarM && RealNow - FocusAt < 3.0));
			if (bHold && (Best < 0 || Best == FocusKey || BestD > CurD * 0.6 || RealNow - FocusAt < 3.0)) Want = FocusKey;
			else Want = Best;
		}
		// The crew or flight it is
		int Key = 0;
		const Pack* NewVoices = nullptr;
		const Crew* NewSeats = nullptr;
		int Group = -1, Four = -1;
		if (const PlaneOut* P = Want >= 0 ? Plane(Want) : nullptr)
		{
			NewVoices = Words->PackOf(P->Nation);
			if (NewVoices && P->bFighter)
			{
				const auto S = Slots.find(P->Key);
				if (S != Slots.end())
				{
					Group = P->Group;
					Four = S->second.first;
					Key = FlightMemo(Group, Four);
				}
				else NewVoices = nullptr;
			}
			else if (NewVoices)
			{
				const auto C = NewVoices->Crews.find(CrewKindOf(P->Model));
				if (C != NewVoices->Crews.end())
				{
					NewSeats = &C->second;
					Key = P->Key;
				}
				else NewVoices = nullptr;
			}
		}
		if (Want != FocusKey) FocusAt = RealNow;
		FocusKey = Want;
		if (!NewVoices) Key = 0;
		if (Key != MemoKey)
		{
			// (another crew: what this one had waiting is not theirs to say; the line being said finishes)
			MemoKey = Key;
			bFresh = Key != 0;
			Calls.clear();
			Losses.clear();
			EnemyDist.clear();
			Closing.clear();
			Nearest.clear();
			FlakAt.clear();
		}
		Voices = NewVoices;
		Seats = NewSeats;
		FlightGroup = Group;
		FlightFour = Four;
		for (int& K : MenKey) K = -1;
		if (!Seats && Voices)
		{
			for (const PlaneOut& P : *Frame)
			{
				if (!P.bFighter || P.Group != FlightGroup) continue;
				const auto S = Slots.find(P.Key);
				if (S != Slots.end() && S->second.first == FlightFour) MenKey[S->second.second] = P.Key;
			}
		}
	}

	std::vector<Say> Director::Step(const AirShow::Show& Show, const std::vector<Fx>& Effects, const Vec& Eye, int Locked, int Close, double RealDt)
	{
		std::vector<Say> Out;
		if (!Words) return Out;
		Frame = &Show.Planes();
		Index.clear();
		for (size_t I = 0; I < Frame->size(); ++I) Index[(*Frame)[I].Key] = I;
		const double Air = Show.AirNow();
		DAir = bStarted ? std::max(0.0, Air - AirNow) : 0.0;
		AirNow = Air;
		bStarted = true;
		const double Rd = std::max(0.0, RealDt);
		RealNow += Rd;
		// (the battle's pace: air seconds a real second, for how long a line lasts on the air clock)
		if (Rd > 1e-6) Pace += (DAir / Rd - Pace) * std::min(1.0, Rd / 0.5);
		PlaceFlights(*Frame);
		Watch(Show, Effects);
		Choose(Eye, Locked, Close);
		const PlaneOut* P = FocusKey >= 0 ? Plane(FocusKey) : nullptr;
		auto Level = [this, &Eye](const PlaneOut& Of)
		{
			const double D = Dist(Of.At, Eye);
			const double T = std::max(0.0, std::min(1.0, (FarM - D) / std::max(1.0, FarM - NearM)));
			return T * T * (3.0 - 2.0 * T);
		};
		GainNow = P && Voices ? Level(*P) : 0.0;
		// (a line being said keeps to its own crew's distance; an aircraft gone from the frame keeps its last level)
		if (Speaking() && LinePlane >= 0)
		{
			if (const PlaneOut* L = Plane(LinePlane)) LineGainNow = Level(*L);
		}
		if (P && Voices && MemoKey != 0)
		{
			Memo& M = Memos[MemoKey];
			if (bFresh)
			{
				Prime(Show, *P, M);
				bFresh = false;
			}
			else if (Seats) ListenBomber(Show, Effects, *P, M);
			else ListenFlight(Show, Effects, *P, M);
			Speak(Show, M, Out);
		}
		Frame = nullptr;
		return Out;
	}

	void Director::Distances(const PlaneOut& From)
	{
		for (const PlaneOut& O : *Frame)
		{
			if (O.Key == From.Key) continue;
			const double D = Dist(O.At, From.At);
			const auto It = EnemyDist.find(O.Key);
			if (It != EnemyDist.end() && DAir > 0.0)
			{
				double& C = Closing[O.Key];
				C += ((It->second - D) / DAir - C) * std::min(1.0, DAir / 0.5);
			}
			EnemyDist[O.Key] = D;
			const auto N = Nearest.find(O.Key);
			if (N == Nearest.end() || D < N->second) Nearest[O.Key] = D;
		}
	}

	double Director::LeftToDrop(const AirShow::Show& Show, const PlaneOut& P, Memo& M) const
	{
		// Air seconds to her box's drop: the run the view gives (Group::Run, of the rules' 45 air seconds), else her
		// flight to the target's ring and the 45 seconds' run in it.
		const auto G = Show.Groups().find(P.Group);
		if (G == Show.Groups().end()) return -1.0;
		if (G->second.Run > 0.0) return std::max(0.0, 1.0 - G->second.Run) * 45.0;
		const double D = std::hypot(P.At.X - TargetX, P.At.Y - TargetY);
		if (D <= TargetR) return std::max(0.0, 45.0 - M.InRing);
		const double V = M.Close > 20.0 ? M.Close : std::max(60.0, P.Speed);
		return (D - TargetR) / V + 45.0;
	}

	void Director::Prime(const AirShow::Show& Show, const PlaneOut& P, Memo& M)
	{
		// A crew or flight listened to from now: what has happened is caught up, so that nothing old is called as new.
		M.bPrimed = true;
		M.QuietAt = std::max(M.QuietAt, RealNow);
		if (Seats)
		{
			Distances(P);
			for (int E : P.DeadEngines) M.Engines.insert(E);
			M.bFeathered = P.bFeathered;
			M.LastBay = P.Bay;
			if (P.Bay > 0.0 && !M.bYours) { M.bYours = true; M.OpenAt = AirNow - 2.5 * P.Bay; }
			if (P.Bay >= 1.0) M.bDoors = true;
			if (FirstBombAt.count(P.Key)) M.bAway = M.bYours = M.bDoors = M.bLeadDrop = M.bTwoMin = M.bOneMin = true;
			const int Lead = Show.RunLead(P.Group);
			if (Lead >= 0 && FirstBombAt.count(Lead)) M.bLeadDrop = true;
			if (P.bBombsGone) M.bBayClear = M.bAway = true;
			if (M.bAway && P.Bay <= 0.0) M.bShut = M.bRally = true;
			if (P.bFalling) M.bDown = true;
			const auto C = ChutesOf.find(P.Key);
			M.Chutes = C == ChutesOf.end() ? 0 : C->second;
			M.BailNext = M.Chutes;
			if (Show.Checked().NotInBox.count(P.Key) && !P.DeadEngines.empty()) M.bStraggle = true;
			const double D = std::hypot(P.At.X - TargetX, P.At.Y - TargetY);
			M.LastDist = D;
			if (D <= TargetR) M.bTwoMin = M.bOneMin = true;
			const double Left = LeftToDrop(Show, P, M);
			if (Left >= 0.0 && Left < TwoMin - 15.0) M.bTwoMin = true;
			if (Left >= 0.0 && Left < OneMin - 12.0) M.bOneMin = true;
			for (const PlaneOut& O : *Frame)
			{
				const double Od = Dist(O.At, P.At);
				if (O.bFighter && O.Side != P.Side && Flying(O) && Od < ReachM) M.bMeet = true;
				if (O.bFighter && O.Side == P.Side && Flying(O) && Od < 1500.0) M.bFriends = true;
			}
			return;
		}
		const PlaneOut* Lead = Man(0) ? Man(0) : Man(2) ? Man(2) : &P;
		Distances(*Lead);
		bool bAllHome = true, bAny = false;
		for (int S = 0; S < 4; ++S)
		{
			const PlaneOut* Mn = Man(S, true);
			if (!Mn) continue;
			M.TaskOf[Mn->Key] = Mn->Task;
			M.Firing[Mn->Key] = Mn->bFiring;
			M.FiringSince[Mn->Key] = AirNow;
			if (Mn->bFalling) { M.Down.insert(Mn->Key); continue; }
			bAny = true;
			bAllHome = bAllHome && Mn->Task == "going home";
			if (IsFight(Mn->Task) || Mn->Task == "closing")
			{
				M.bTanks = true;
				M.FoughtAt = AirNow;
				M.bRegroup = false;
			}
		}
		if (bAny && bAllHome) M.bHomeAll = true;
	}

	void Director::ListenBomber(const AirShow::Show& Show, const std::vector<Fx>& Effects, const PlaneOut& P, Memo& M)
	{
		Distances(P);
		// ---- Her own fall: the pilot's call and the bell, and each man as he goes ----
		if (P.bFalling && !M.bDown)
		{
			M.bDown = true;
			Calls.clear();
			if (!Blown.count(P.Key))
			{
				const auto F = Fell.find(P.Key);
				const int Expect = F != Fell.end() && F->second.bTold ? F->second.Chutes : -1;
				Call C = Make("goingdown", "pilot", 8.5, 4.0);
				if (Expect != 0)
				{
					Call B = Make("bail", "pilot", 8.5, 4.0);
					if (Seats->Has("ball") && Voices->Has("bailball")) B.Then.push_back(Make("bailball", "copilot", 8.5, 3.0));
					C.Then.push_back(B);
				}
				Ask(C, M);
			}
		}
		if (M.bDown)
		{
			const auto C = ChutesOf.find(P.Key);
			const int Seen = C == ChutesOf.end() ? 0 : C->second;
			while (M.Chutes < Seen)
			{
				// (the crew go aft to front, the pilot last)
				const size_t N = Seats->Seats.size();
				const size_t I = N <= 1 ? 0 : static_cast<size_t>(M.BailNext) + 1 < N ? static_cast<size_t>(M.BailNext) + 1 : 0;
				Call B = Make("bailgo", N ? Seats->Seats[I] : std::string(), 8.0, 3.0);
				B.bAnySeat = false;
				Ask(B, M);
				M.Chutes++;
				M.BailNext = std::min(M.BailNext + 1, static_cast<int>(N));
			}
			return;
		}
		const auto& Checked = Show.Checked();
		// ---- Her hits ----
		const bool bOut = Checked.NotInBox.count(P.Key) && !P.DeadEngines.empty();
		if (!bOut) M.OutSince = -1.0;
		else if (M.OutSince < 0.0) M.OutSince = AirNow;
		if (!M.bStraggle && M.OutSince >= 0.0 && AirNow - M.OutSince > 3.0)
		{
			M.bStraggle = true;
			Call C = Make("straggle", "pilot", 7.0, 6.0);
			C.Then.push_back(Make("stragradio", "radio", 7.0, 3.0));
			Ask(C, M);
		}
		for (int E : P.DeadEngines)
		{
			if (M.Engines.count(E)) continue;
			M.Engines.insert(E);
			Ask(Make("enghit." + EngineName(P.Model, false, E), "", 7.0, 4.0), M);
		}
		if (P.bFeathered && !P.bSeized && !M.bFeathered && !P.DeadEngines.empty()) // (one that seized was never feathered)
			Ask(Make("feather." + EngineName(P.Model, false, P.DeadEngines.back()), "pilot", 6.5, 6.0), M);
		M.bFeathered = P.bFeathered;
		bool bFlakHit = false;
		int FlakHere = 0;
		for (const Fx& F : Effects)
		{
			if (F.Kind == FxKind::Hit && F.Key == P.Key)
			{
				if (F.Text == "flak") { bFlakHit = true; continue; }
				if (F.Text != "air" || M.Bursts.count(F.Id)) continue;
				M.Bursts.insert(F.Id);
				const std::string Part = "hit." + PartOf(P.Model, false, F.Aim);
				Ask(Make(Voices->Has(Part) && Roll.U() < 0.55 ? Part : "hit", "", 7.0, 2.0), M);
				// (a heavy strike by a gunner's window: he is hit)
				const std::string Station = StationNear(P, F.Aim, 1.2);
				const auto St = Seats->Stations.find(Station);
				if (St != Seats->Stations.end() && Roll.U() < 0.35)
				{
					Call C = Make("imhit", St->second, 7.0, 2.5);
					C.bAnySeat = false;
					Ask(C, M);
				}
			}
			else if (F.Kind == FxKind::TrailStart && (F.Key == P.Key * 8 + 1 || F.Key == P.Key * 8 + 7))
			{
				const int Engine = P.DeadEngines.empty() ? 1 : P.DeadEngines.back();
				if (F.What == "fire")
				{
					Call C = Make("engfire." + EngineName(P.Model, false, Engine), "", 7.0, 4.0);
					C.Then.push_back(Make("ext", "pilot", 7.0, 3.0));
					Ask(C, M);
				}
				else if (F.What == "doused") Ask(Make("fireout", "", 6.5, 5.0), M);
			}
			else if (F.Kind == FxKind::Gun && F.Key > 0 && F.Key < AirShow::MarkGunBase && F.Key / 64 == P.Key)
			{
				// (a gunner opening up after a while quiet: his seat by the station his gun is at)
				const auto Last = M.GunAt.find(F.Key);
				const bool bNew = Last == M.GunAt.end() || AirNow - Last->second > 6.0;
				M.GunAt[F.Key] = AirNow;
				if (!bNew) continue;
				const auto St = Seats->Stations.find(StationNear(P, OwnFrame(P, F.At), 6.0));
				if (St == Seats->Stations.end()) continue;
				Call C = Make("fire", St->second, 5.0, 1.5);
				C.bAnySeat = false;
				Ask(C, M);
			}
			else if (F.Kind == FxKind::Flak)
			{
				const double D = Dist(F.At, P.At);
				if (D > 1500.0) continue;
				FlakAt.push_back(AirNow);
				++FlakHere;
				double Off = 0.0;
				ClockOf(P.At, P.Heading, F.At, &Off);
				if (D < 150.0) Ask(Make("flaknear", "", 4.0, 2.0), M);
				else if (std::fabs(Off) < 45.0) Ask(Make("flak", "", 4.0, 3.0), M);
			}
		}
		if (bFlakHit) Ask(Make("flakhit", "", 7.0, 2.5), M);
		if (FlakHere > 0)
		{
			FlakAt.erase(std::remove_if(FlakAt.begin(), FlakAt.end(), [this](double T) { return AirNow - T > 10.0; }), FlakAt.end());
			if (FlakAt.size() >= 6) Ask(Make("flakthick", "", 4.0, 3.0), M);
		}
		// ---- Her gunners' hits and kills ----
		const auto& Ms = Show.Moments();
		for (size_t I : Changed)
		{
			const auto& Mo = Ms[I];
			if (Mo.Shooter != P.Key || (Mo.Kind != "gunner-hit" && Mo.Kind != "gunner-kill")) continue;
			const auto St = Seats->Stations.find(Mo.Station);
			if (St == Seats->Stations.end()) continue;
			if (Mo.Kind == "gunner-hit" && Mo.Stage == 1)
			{
				Call C = Make("smoke", St->second, 5.0, 2.0);
				C.About = Mo.Victim;
				C.bAnySeat = false;
				Ask(C, M);
			}
			else if (Mo.Kind == "gunner-kill" && Mo.Stage == 2)
			{
				Call C = Make("kill", St->second, 5.5, 2.5);
				C.About = Mo.Victim;
				C.bAnySeat = false;
				C.Then.push_back(Make("killok." + St->second, "pilot", 5.0, 3.0));
				Ask(C, M);
			}
		}
		// ---- Aircraft falling nearby: an enemy's, or a bomber of her formation (named, or one of ours), whose chutes
		// the man who called her then counts ----
		for (int K : NewFalls)
		{
			const PlaneOut* O = Plane(K);
			if (!O || K == P.Key) continue;
			const double D = Dist(O->At, P.At);
			if (O->Side != P.Side && O->bFighter && D < 1500.0)
			{
				bool bOurs = false;
				for (const auto& Mo : Ms) bOurs = bOurs || (Mo.Shooter == P.Key && Mo.Victim == K);
				if (bOurs) continue;
				Call C = Make("enemydown", Watcher(P, *O, "enemydown"), 4.5, 3.0);
				C.About = K;
				Ask(C, M);
				continue;
			}
			if (O->Side != P.Side || O->bFighter || D > FormationM || (O->Group != P.Group && D > 600.0)) continue;
			Loss L;
			L.Key = K;
			L.FellAt = AirNow;
			const auto F = Fell.find(K);
			L.Expect = F != Fell.end() && F->second.bTold ? F->second.Chutes : -1;
			L.bGlide = F != Fell.end() && F->second.bDitch;
			L.bBlown = Blown.count(K) > 0;
			Losses.push_back(L);
			Call C = Make("frienddown", Watcher(P, *O, "frienddown"), 6.0, 5.0);
			C.About = K;
			C.Loss = static_cast<int>(Losses.size()) - 1;
			const std::string Named = O->NamedArt >= 1 ? "named." + Three(O->NamedArt) : std::string();
			if (!Named.empty() && O->Group == P.Group && LineFor(Named, std::string(), true, M))
			{
				C.Cue = Named;
				C.Seat.clear();
			}
			Ask(C, M);
		}
		for (Loss& L : Losses)
		{
			if (L.bDone) continue;
			if (!L.bCalled)
			{
				if (AirNow - L.FellAt > 8.0) L.bDone = true; // (never called: nothing to count)
				continue;
			}
			const auto Cs = ChutesOf.find(L.Key);
			const int Seen = Cs == ChutesOf.end() ? 0 : Cs->second;
			const auto Lt = ChuteLast.find(L.Key);
			const double Last = Lt == ChuteLast.end() ? L.FellAt : Lt->second;
			const bool bGone = Plane(L.Key) == nullptr;
			// (a glide down under control: nobody jumps; and a crew with no man who counts chutes in the book does not)
			bool bCounts = false;
			for (const std::string& Sn : Seats->Seats) bCounts = bCounts || Voices->HasBy("chutes.1", Sn) || Voices->HasBy("nochutes", Sn);
			if (L.bGlide || !bCounts) { L.bDone = true; continue; }
			int Count = -1;
			if (L.Expect > 0)
			{
				if (Seen >= L.Expect) Count = L.Expect;
				else if (Seen > 0 && (AirNow - Last > 12.0 || (bGone && AirNow - Last > 4.0))) Count = Seen;
				else if (Seen == 0 && AirNow - L.FellAt > 25.0) { L.bDone = true; continue; }
				if (Count < 0 && Seen == 0 && !L.bCounting && AirNow - L.CalledAt > 3.0)
				{
					L.bCounting = true;
					Ask(Make("countchutes", "", 5.5, 4.0), M);
				}
			}
			else if (L.Expect == 0)
			{
				if (AirNow - L.FellAt > 7.0) Count = 0;
			}
			else
			{
				if (Seen > 0 && AirNow - Last > 10.0) Count = Seen;
				else if (Seen == 0 && AirNow - L.FellAt > 20.0) { L.bDone = true; continue; }
			}
			if (Count < 0) continue;
			L.bDone = true;
			const int Said = Count == 0 ? 0 : std::min(Count, std::max(1, Voices->MostChutes));
			Call C = Make(Said == 0 ? "nochutes" : "chutes." + std::to_string(Said), L.Watcher, 6.0, 6.0);
			C.About = L.Key;
			C.Chutes = Said;
			Ask(C, M);
		}
		// ---- The bomb run ----
		const auto G = Show.Groups().find(P.Group);
		const bool bLevel = G != Show.Groups().end() && G->second.Strike != "dive" && G->second.Strike != "torpedo";
		if (bLevel)
		{
			const double D = std::hypot(P.At.X - TargetX, P.At.Y - TargetY);
			if (M.LastDist >= 0.0 && DAir > 0.0) M.Close += ((M.LastDist - D) / DAir - M.Close) * std::min(1.0, DAir / 5.0);
			M.LastDist = D;
			if (D <= TargetR) M.InRing += DAir;
			const bool bMine = FirstBombAt.count(P.Key) > 0;
			M.LeftNow = -1.0;
			if (!bMine && !P.bBombsGone && !M.bYours)
			{
				const double Left = LeftToDrop(Show, P, M);
				M.LeftNow = Left;
				// (a bomber with no bay, her bomb slung under her: her run's quiet from BayLead before her drop, as a
				// bay's from its doors opening)
				if (M.OpenAt < 0.0 && Left >= 0.0 && Left <= Show.BayLead) M.OpenAt = AirNow - (Show.BayLead - Left);
				if (!M.bTwoMin && Left >= 0.0 && Left <= TwoMin && Left > TwoMin - 15.0)
				{
					M.bTwoMin = true;
					Call C = Make("twomin", "", 5.5, 12.0);
					C.bTimed = true;
					C.Then.push_back(Make("twominack", "", 4.0, 3.0));
					Ask(C, M);
				}
				if (!M.bOneMin && Left >= 0.0 && Left <= OneMin && Left > OneMin - 12.0)
				{
					M.bOneMin = true;
					Call C = Make("onemin", "", 5.5, 10.0);
					C.bTimed = true;
					Ask(C, M);
				}
			}
			if (P.Bay > 0.0 && M.LastBay <= 0.0 && !M.bYours && !bMine)
			{
				M.bYours = true;
				M.OpenAt = AirNow;
				M.bTwoMin = M.bOneMin = true;
				Calls.erase(std::remove_if(Calls.begin(), Calls.end(), [](const Call& C) { return C.Cue == "twomin" || C.Cue == "onemin" || C.Cue == "twominack"; }), Calls.end());
				// (the battle's clock run fast, two lines and more before her bombs not said in time: the doors called as
				// they open, the pilot's "she's yours" left out)
				const double Room = Show.BayLead - RunQuiet;
				if (Pace * 4.5 > Room)
				{
					M.bDoors = true;
					Call C = Make("doors", "", 5.8, 3.0);
					C.bTimed = true;
					if (Pace * 4.0 <= Room) C.Then.push_back(Make("doorsack", "", 4.6, 2.0));
					Ask(C, M);
				}
				else
				{
					Call C = Make("yours", "", 5.8, 5.0);
					C.bTimed = true;
					C.Then.push_back(Make("gotit", "", 4.6, 2.5));
					Ask(C, M);
				}
			}
			if (P.Bay >= 1.0 && M.bYours && !M.bDoors && !bMine)
			{
				M.bDoors = true;
				Call C = Make("doors", "", 5.7, 6.0);
				C.bTimed = true;
				C.Then.push_back(Make("doorsack", "", 4.6, 2.0));
				Ask(C, M);
			}
			const int Lead = Show.RunLead(P.Group);
			if (!M.bLeadDrop && M.bYours && !bMine && Lead >= 0 && Lead != P.Key && FirstBombAt.count(Lead))
			{
				M.bLeadDrop = true;
				Ask(Make("leaddrop", "", 8.8, 0.3), M);
			}
			if (bMine && !M.bAway)
			{
				M.bAway = M.bLeadDrop = true;
				Ask(Make("away", "", 9.5, 0.5), M);
			}
			if (P.bBombsGone && M.bAway && !M.bBayClear)
			{
				// (her bay clear, where she has one and her "bombs away" was heard; one with none has her run done as her
				// bomb goes)
				M.bBayClear = true;
				if (M.bYours && M.Said.count("away")) Ask(Make("bayclear", "", 4.0, 4.0), M);
				else
				{
					M.bShut = true;
					M.ShutAt = AirNow;
				}
			}
			if (M.bAway && !M.bShut && M.LastBay > 0.0 && P.Bay <= 0.0)
			{
				M.bShut = true;
				M.ShutAt = AirNow;
				Ask(Make("doorsshut", "", 4.0, 4.0), M);
			}
			if (M.bShut && !M.bRally && AirNow - M.ShutAt > 4.0)
			{
				M.bRally = true;
				Call C = Make("rally", "", 3.5, 8.0);
				C.Then.push_back(Make("home", "", 3.0, 3.0));
				Ask(C, M);
			}
			M.LastBay = P.Bay;
		}
		// ---- The fighters about her: the first of the enemy's, her own escort, each enemy as he comes, a warning ----
		const PlaneOut* Spotted = nullptr;
		double SpottedD = ReachM;
		bool bEnemyNear = false;
		for (const PlaneOut& O : *Frame)
		{
			if (!O.bFighter || !Flying(O)) continue;
			const double D = Dist(O.At, P.At);
			if (O.Side == P.Side)
			{
				if (!M.bFriends && D < 1500.0) { M.bFriends = true; Ask(Make("friends", "", 3.0, 5.0), M); }
				continue;
			}
			if (D < 3000.0) bEnemyNear = true;
			if (D >= ReachM) continue;
			if (!M.bMeet) { M.bMeet = true; Ask(Make("meet", "", 5.0, 4.0), M); }
			const auto Cl = Closing.find(O.Key);
			const double Close = Cl == Closing.end() ? 0.0 : Cl->second;
			// (one making a pass at her: the man on that side is warned)
			if (O.Target == P.Key && D < 800.0 && Close > 20.0)
			{
				const int Clock = ClockOf(P.At, P.Heading, O.At);
				const std::string Seat = Seats->SectorSeat(Clock, HeightOf(P.At, O.At));
				if (!Seat.empty())
				{
					Call C = Make("warn." + Seat, "", 5.2, 1.5);
					C.About = O.Key;
					Ask(C, M);
				}
			}
			const auto S = M.SpottedAt.find(O.Key);
			if (S != M.SpottedAt.end() && AirNow - S->second < 12.0) continue;
			if (Close <= 5.0 || D >= SpottedD) continue;
			SpottedD = D;
			Spotted = &O;
		}
		if (Spotted)
		{
			M.SpottedAt[Spotted->Key] = AirNow;
			Call C = Make("spot", "", 5.0, 2.0);
			C.About = Spotted->Key;
			const std::string Kind = KindOf(Spotted->Model, true);
			if (!Kind.empty() && Voices->Has("type." + Kind) && Roll.U() < 0.35)
			{
				Call T = Make("type." + Kind, "=", 4.8, 3.0);
				T.bAnySeat = false;
				C.Then.push_back(T);
			}
			Ask(C, M);
		}
		// (her escort above, now and then, in a quiet stretch)
		if (!bEnemyNear && RealNow - M.QuietAt > 8.0 && DAir > 0.0 && Roll.U() < DAir / 25.0)
		{
			for (const PlaneOut& O : *Frame)
			{
				if (!O.bFighter || !Flying(O) || O.Side != P.Side || Dist(O.At, P.At) > 1500.0) continue;
				double Elev = 0.0;
				HeightOf(P.At, O.At, &Elev);
				if (Elev < 5.0) continue;
				Ask(Make("escort." + Two(ClockOf(P.At, P.Heading, O.At)), "", 2.0, 3.0), M);
				break;
			}
		}
		Pictures(Show, P, M);
		// ---- A quiet moment: the pilot's check round, or a word ----
		if (!bEnemyNear && Calls.empty() && RealNow - std::max(M.QuietAt, FocusAt) > M.QuietFor && RealNow >= FreeAt)
		{
			M.QuietAt = RealNow;
			M.QuietFor = Roll.U(QuietLeast, QuietMost);
			if (Ready("check", M) && Voices->Has("check"))
			{
				Call C = Make("check", "pilot", 1.0, 5.0);
				for (size_t I = 1; I < Seats->Seats.size(); ++I)
				{
					if (!Voices->HasBy("checkin", Seats->Seats[I])) continue;
					Call In = Make("checkin", Seats->Seats[I], 1.0, 3.0);
					In.bAnySeat = false;
					C.Then.push_back(In);
				}
				Ask(C, M);
			}
			else Ask(Make("lull", "", 1.0, 5.0), M);
		}
	}

	void Director::Pictures(const AirShow::Show& Show, const PlaneOut& B, Memo& M)
	{
		// The picture calls that are not a spot's (pos.through, pos.away.*, pos.reform, pos.wait, pos.climb,
		// pos.escort): each only where its picture plainly holds, and no more than PosAllowed lets.
		if (RealNow < M.PictureAt + 6.0 || (PictureCalls + 1) * 3 > ClockCalls) return;
		(void)Show;
		int Ahead = 0, Astern = 0, Climbing = 0;
		std::string Pos;
		int About = -1;
		for (const PlaneOut& E : *Frame)
		{
			if (!E.bFighter || !Flying(E)) continue;
			const double D = Dist(E.At, B.At);
			if (E.Side == B.Side)
			{
				// (her escort on an enemy close by)
				const PlaneOut* T = E.Target >= 0 ? Plane(E.Target) : nullptr;
				if (Pos.empty() && T && D < 1000.0 && Dist(T->At, B.At) < 1000.0) { Pos = "pos.escort"; About = T->Key; }
				continue;
			}
			double Off = 0.0, Elev = 0.0;
			ClockOf(B.At, B.Heading, E.At, &Off);
			HeightOf(B.At, E.At, &Elev);
			const auto Cl = Closing.find(E.Key);
			const double Close = Cl == Closing.end() ? 0.0 : Cl->second;
			const auto Nr = Nearest.find(E.Key);
			const double Near = Nr == Nearest.end() ? 1e9 : Nr->second;
			if (D > 1500.0 && D < 3500.0 && Close < 10.0)
			{
				if (std::fabs(Off) < 45.0) ++Ahead;
				if (std::fabs(Off) > 135.0) ++Astern;
			}
			if (D < 3000.0 && Elev < -8.0 && E.Pitch > 8.0 && Close > 0.0) ++Climbing;
			if (!Pos.empty()) continue;
			// (one who has just made his pass: through the formation, or breaking away under or over)
			if (Near < 300.0 && D > 300.0 && D < 800.0 && Close < -30.0)
			{
				if (E.Task == "breaking" && Elev < -10.0) Pos = "pos.away.lo";
				else if (E.Task == "breaking" && Elev > 10.0) Pos = "pos.away.hi";
				else if (std::fabs(Off) > 120.0) Pos = "pos.through";
				if (!Pos.empty()) About = E.Key;
			}
		}
		if (Pos.empty() && Ahead >= 3) Pos = "pos.reform";
		if (Pos.empty() && Astern >= 3) Pos = "pos.wait";
		if (Pos.empty() && Climbing >= 3) Pos = "pos.climb";
		if (Pos.empty() || !PosAllowed(Pos) || !Voices->Has(Pos) || !Ready(Pos, M)) return;
		M.PictureAt = RealNow;
		const PlaneOut* E = About >= 0 ? Plane(About) : nullptr;
		Call C = Make(Pos, E ? Watcher(B, *E, Pos) : std::string(), 3.0, 2.5);
		C.About = About;
		Ask(C, M);
	}

	std::string Director::PosFor(const AirShow::Show& Show, const PlaneOut& B, const PlaneOut& E) const
	{
		// The picture a spot gives, where it plainly holds; else none (the clock call is said).
		double Off = 0.0, Elev = 0.0;
		const int Clock = ClockOf(B.At, B.Heading, E.At, &Off);
		HeightOf(B.At, E.At, &Elev);
		const double D = Dist(B.At, E.At);
		const auto Cl = Closing.find(E.Key);
		const double Close = Cl == Closing.end() ? 0.0 : Cl->second;
		if (E.Target == B.Key && D < 900.0) return "pos.us";
		if (bSun && Elev > 8.0 && E.Pitch < -10.0 && (E.At - B.At).Unit().Dot(Sun) > std::cos(25.0 * Deg)) return "pos.sun." + Two(Clock);
		if (std::fabs(Off) < 20.0 && std::fabs(Elev) < 12.0 && Close > 40.0) return "pos.headon";
		if (std::fabs(Off) > 160.0 && std::fabs(Elev) < 15.0 && Close > 10.0) return "pos.tail";
		if (Elev > 35.0 && E.Pitch < -25.0) return "pos.dive";
		if (Elev < -20.0 && E.Pitch > 8.0 && D < 1000.0) return "pos.under";
		for (const PlaneOut& F : *Frame)
			if (F.Key != E.Key && F.bFighter && Flying(F) && F.Side == E.Side && E.Target >= 0 && F.Target == E.Target && Dist(F.At, E.At) < 150.0) return "pos.pair";
		if (E.Target >= 0 && E.Target != B.Key)
		{
			const PlaneOut* T = Plane(E.Target);
			if (T && !T->bFighter && T->Group == B.Group && T->Side == B.Side)
			{
				if (Show.Checked().NotInBox.count(T->Key)) return "pos.strag";
				const int Lead = Show.RunLead(B.Group);
				if (T->Key == Lead) return "pos.lead";
				if (const PlaneOut* L = Plane(Lead))
				{
					if (T->At.Z < L->At.Z - 15.0) return "pos.lowsqn";
					if (T->At.Z > L->At.Z + 15.0) return "pos.highsqn";
				}
			}
		}
		int Many = 0;
		for (const PlaneOut& F : *Frame) if (F.bFighter && Flying(F) && F.Side != B.Side && Dist(F.At, B.At) < 1500.0) ++Many;
		if (Many >= 8) return "pos.many";
		return std::string();
	}

	bool Director::Spot(const AirShow::Show& Show, Call& C, Memo& M)
	{
		const PlaneOut* E = Plane(C.About);
		if (!E || !Flying(*E)) return false;
		const PlaneOut* From = Seats ? Plane(FocusKey) : Man(0) ? Man(0) : Man(2);
		if (!From) return false;
		const double D = Dist(From->At, E->At);
		const double Reach = Seats ? ReachM : E->bFighter ? FighterReachM : BomberReachM;
		if (D > Reach * 1.25) return false;
		const int Clock = ClockOf(From->At, From->Heading, E->At);
		const std::string H = HeightOf(From->At, E->At);
		const std::string Cue = std::string(C.Cue == "spotb" ? "spotb." : "spot.") + Two(Clock) + "." + H;
		C.From = From->Key;
		C.bAnySeat = true;
		if (Seats)
		{
			C.Seat = Seats->SectorSeat(Clock, H);
			// (a picture, where it says more than the clock)
			const std::string Pos = PosFor(Show, *From, *E);
			if (!Pos.empty() && PosAllowed(Pos) && Voices->Has(Pos) && Ready(Pos, M) && LineFor(Pos, C.Seat, true, M))
			{
				C.Cue = Pos;
				return true;
			}
		}
		else C.Seat = From == Man(0) ? "f0" : "f2";
		C.Cue = Cue;
		return Voices->Has(Cue);
	}

	void Director::ListenFlight(const AirShow::Show& Show, const std::vector<Fx>& Effects, const PlaneOut& P, Memo& M)
	{
		const PlaneOut* Lead = Man(0) ? Man(0) : Man(2) ? Man(2) : Man(1) ? Man(1) : Man(3) ? Man(3) : nullptr;
		Distances(Lead ? *Lead : P);
		std::set<int> Ours;
		for (int K : MenKey) if (K >= 0) Ours.insert(K);
		bool bAllHome = true, bAny = false, bFighting = false;
		const auto& Ms = Show.Moments();
		for (int S = 0; S < 4; ++S)
		{
			const PlaneOut* Mn = Man(S, true);
			if (!Mn) continue;
			const std::string Seat = "f" + std::to_string(S);
			// ---- One of them going down: his call and his mate's ----
			if (Mn->bFalling)
			{
				if (M.Down.count(Mn->Key)) continue;
				M.Down.insert(Mn->Key);
				if (!Blown.count(Mn->Key))
				{
					Call F = Make("falling", Seat, 8.0, 3.0);
					F.bAnySeat = false;
					F.From = Mn->Key;
					const auto Fl = Fell.find(Mn->Key);
					if (Fl == Fell.end() || !Fl->second.bTold || Fl->second.Chutes > 0)
					{
						Call B = Make("bail", Seat, 8.0, 3.0);
						B.bAnySeat = false;
						B.From = Mn->Key;
						F.Then.push_back(B);
					}
					Ask(F, M);
				}
				Call Mate = Make("matedown." + std::to_string(S), "", 7.0, 4.0);
				Mate.About = Mn->Key;
				Ask(Mate, M);
				continue;
			}
			bAny = true;
			bAllHome = bAllHome && Mn->Task == "going home";
			const std::string Was = M.TaskOf.count(Mn->Key) ? M.TaskOf[Mn->Key] : std::string();
			const std::string& Is = Mn->Task;
			if (Is != Was)
			{
				if (Is == "attacking" && AirNow - M.FoughtAt > 20.0) Ask(Make("attack", "", 5.0, 3.0), M);
				if (Is == "covering")
				{
					Call C = Make("cover", Seat, 5.0, 2.5);
					C.bAnySeat = false;
					Ask(C, M);
				}
				if (Is == "going home")
				{
					Call C = Make(Mn->Struck > 0 ? "homehit" : "homeammo", Seat, 5.0, 4.0);
					C.bAnySeat = false;
					Ask(C, M);
				}
				if (!M.bTanks && (Is == "closing" || IsFight(Is)))
				{
					M.bTanks = true;
					Ask(Make("tanks", "f0", 5.0, 4.0), M);
				}
			}
			if (IsFight(Is)) bFighting = true;
			M.TaskOf[Mn->Key] = Is;
			// (his guns open after a while quiet)
			const bool bWas = M.Firing.count(Mn->Key) && M.Firing[Mn->Key];
			const double Since = M.FiringSince.count(Mn->Key) ? M.FiringSince[Mn->Key] : -1e9;
			if (Mn->bFiring && !bWas && AirNow - Since > 3.0)
			{
				Call C = Make("firing", Seat, 4.5, 1.5);
				C.bAnySeat = false;
				Ask(C, M);
			}
			if (!Mn->bFiring && bWas) M.FiringSince[Mn->Key] = AirNow;
			M.Firing[Mn->Key] = Mn->bFiring;
			// (an enemy on his tail: his wingman calls the break, toward the side he is coming from; else he calls it)
			for (const PlaneOut& E : *Frame)
			{
				if (!E.bFighter || !Flying(E) || E.Side == Mn->Side || E.Target != Mn->Key) continue;
				const double D = Dist(E.At, Mn->At);
				double Off = 0.0;
				ClockOf(Mn->At, Mn->Heading, E.At, &Off);
				if (D > 700.0 || std::fabs(Off) < 120.0) continue;
				const PlaneOut* W = Man(S ^ 1);
				const std::string Break = "break." + std::to_string(S) + "." + (Off < 0.0 ? "L" : "R");
				if (W && Voices->HasBy(Break, "f" + std::to_string(S ^ 1)))
				{
					Call C = Make(Break, "f" + std::to_string(S ^ 1), 6.0, 1.5);
					C.bAnySeat = false;
					C.About = E.Key;
					Ask(C, M);
				}
				else
				{
					Call C = Make("ontail", Seat, 6.0, 2.0);
					C.bAnySeat = false;
					C.About = E.Key;
					Ask(C, M);
				}
				break;
			}
		}
		if (bFighting)
		{
			M.FoughtAt = AirNow;
			M.bRegroup = false;
		}
		if (bAny && bAllHome && !M.bHomeAll)
		{
			M.bHomeAll = M.bRegroup = true;
			Ask(Make("homeall", "f0", 4.0, 5.0), M);
		}
		// ---- Their hits, their kills ----
		for (const Fx& F : Effects)
		{
			if (F.Kind != FxKind::Hit || !Ours.count(F.Key) || F.Text == "ground" || F.Text == "water") continue;
			const int Burst = F.Text == "flak" ? -1 - F.Key : F.Id;
			if (M.Bursts.count(Burst)) continue;
			M.Bursts.insert(Burst);
			for (int S = 0; S < 4; ++S)
			{
				if (MenKey[S] != F.Key) continue;
				Call C = Make("hit", "f" + std::to_string(S), 7.0, 2.0);
				C.bAnySeat = false;
				Ask(C, M);
			}
		}
		for (size_t I : Changed)
		{
			const auto& Mo = Ms[I];
			if (Mo.Kind != "kill" || Mo.Stage != 2 || !Ours.count(Mo.Shooter)) continue;
			for (int S = 0; S < 4; ++S)
			{
				if (MenKey[S] != Mo.Shooter) continue;
				Call C = Make("kill", "f" + std::to_string(S), 5.5, 2.5);
				C.bAnySeat = false;
				C.About = Mo.Victim;
				C.Then.push_back(Make("killok." + std::to_string(S), "", 5.0, 3.0));
				Ask(C, M);
			}
		}
		// ---- A bomber they guard going down ----
		for (int K : NewFalls)
		{
			const PlaneOut* O = Plane(K);
			if (!O || O->bFighter || !Lead || O->Side != Lead->Side || Dist(O->At, Lead->At) > 2000.0) continue;
			Call C = Make("bigdown", "", 6.0, 4.0);
			C.About = K;
			Ask(C, M);
		}
		if (!Lead) return;
		// ---- What the leader sees: enemy fighters, enemy bombers ----
		const PlaneOut* Spotted = nullptr;
		double SpottedD = 1e18;
		bool bEnemyNear = false;
		// (in a fight the flight calls the breaks and the kills, not each enemy about them)
		const bool bCalling = AirNow - M.FoughtAt > 15.0;
		for (const PlaneOut& E : *Frame)
		{
			if (!Flying(E) || E.Side == Lead->Side) continue;
			const double D = Dist(E.At, Lead->At);
			if (D < 3000.0) bEnemyNear = true;
			if (!bCalling) continue;
			const double Reach = E.bFighter ? FighterReachM : BomberReachM;
			if (D > Reach || D >= SpottedD) continue;
			const auto S = M.SpottedAt.find(E.Key);
			if (S != M.SpottedAt.end() && AirNow - S->second < (E.bFighter ? 12.0 : 20.0)) continue;
			const auto Cl = Closing.find(E.Key);
			if ((Cl == Closing.end() || Cl->second <= 0.0) && D > 1500.0) continue;
			SpottedD = D;
			Spotted = &E;
		}
		if (Spotted)
		{
			// (one call for a group: the others of it near him count as spotted with him)
			for (const PlaneOut& E : *Frame)
				if (E.Group == Spotted->Group && Dist(E.At, Spotted->At) < 600.0) M.SpottedAt[E.Key] = AirNow;
			Call C = Make(Spotted->bFighter ? "spot" : "spotb", "", 5.0, 2.5);
			C.About = Spotted->Key;
			const std::string Kind = KindOf(Spotted->Model, Spotted->bFighter);
			if (!Kind.empty() && Voices->Has("type." + Kind) && Roll.U() < 0.4)
			{
				Call T = Make("type." + Kind, "=", 4.8, 3.0);
				T.bAnySeat = false;
				C.Then.push_back(T);
			}
			Ask(C, M);
		}
		// ---- The fight over: form up; a quiet moment ----
		if (!M.bRegroup && !bEnemyNear && AirNow - M.FoughtAt > 25.0)
		{
			M.bRegroup = true;
			Ask(Make("regroup", "f0", 3.0, 5.0), M);
		}
		if (!bEnemyNear && Calls.empty() && RealNow - std::max(M.QuietAt, FocusAt) > M.QuietFor && RealNow >= FreeAt)
		{
			M.QuietAt = RealNow;
			M.QuietFor = Roll.U(QuietLeast, QuietMost);
			if (Lead->Task == "escorting" && Ready("escortlull", M)) Ask(Make("escortlull", "f0", 1.0, 5.0), M);
			else Ask(Make("lull", "", 1.0, 5.0), M);
		}
	}

	bool Director::Speak(const AirShow::Show& Show, Memo& M, std::vector<Say>& Out)
	{
		if (RealNow < SpeakEnd || Calls.empty()) return false;
		// (silent past FarM; and nothing begun while the battle's clock is held)
		if (GainNow <= 0.01 || DAir <= 0.0) return false;
		// The stale go: a call waited too long, an answer whose line was not the last
		// (a call's life is air seconds at x1, longer with the battle's clock run fast, as each line then takes longer
		// on it; the bombs' and the lead's are their own moment's)
		const double Longer = std::max(1.0, Pace);
		Calls.erase(std::remove_if(Calls.begin(), Calls.end(), [this, Longer](const Call& C)
		{
			const bool bMoment = C.Cue == "away" || C.Cue == "leaddrop";
			return AirNow - C.Born > C.Life * (bMoment ? 1.0 : Longer) || (C.Parent != 0 && C.Parent != LastLine);
		}), Calls.end());
		if (Calls.empty()) return false;
		const PlaneOut* P = Plane(FocusKey);
		if (!P) return false;
		const bool bDown = Seats && P->bFalling;
		// The bomb run's quiet: from her doors opening until her own first bomb, no line that would still be speaking
		// as her bombs are due (her box's lead's: the run done, BayLead after the doors began to open; hers, once her
		// lead has let go, her own moment on his)
		double QuietFrom = 1e18;
		if (Seats && M.OpenAt >= 0.0 && !M.bAway && AirNow < M.OpenAt + Show.BayLead + 8.0)
		{
			QuietFrom = M.OpenAt + Show.BayLead - RunQuiet;
			const double Due = Show.DropDueOf(P->Key);
			if (Due >= 0.0) QuietFrom = std::min(QuietFrom, Due - 0.2);
		}
		// (and before, nothing still speaking as her doors are due to begin to open, by her box's flight to the drop:
		// at x1 the last second or two, the battle's clock run fast a line or more)
		if (Seats && M.OpenAt < 0.0 && !M.bYours && M.LeftNow > Show.BayLead && M.LeftNow < Show.BayLead + 30.0)
			QuietFrom = std::min(QuietFrom, AirNow + (M.LeftNow - Show.BayLead) - 0.2);
		// By weight (a bomb run's call more once it has waited a second), the oldest first
		std::vector<size_t> Order(Calls.size());
		for (size_t I = 0; I < Order.size(); ++I) Order[I] = I;
		// (an answer straight after its call, before anything but a hit or a bail; a bomb run's call more once it has
		// waited a second)
		auto Weight = [this](const Call& C) { return (C.Parent != 0 ? std::max(C.Rank, 6.9) : C.Rank) + (C.bTimed && AirNow - C.Born > 1.0 ? 1.5 : 0.0); };
		std::stable_sort(Order.begin(), Order.end(), [&](size_t A, size_t B)
		{
			const double Wa = Weight(Calls[A]), Wb = Weight(Calls[B]);
			if (Wa != Wb) return Wa > Wb;
			return Calls[A].Born < Calls[B].Born;
		});
		// (in the run's quiet, while a call of the run waits, nothing lesser than a hit is begun before it)
		auto IsRun = [](const std::string& Cue) { return Cue == "yours" || Cue == "gotit" || Cue == "doors" || Cue == "doorsack" || Cue == "leaddrop" || Cue == "away"; };
		bool bRunWaits = false;
		if (QuietFrom < 1e17) for (const Call& C : Calls) bRunWaits = bRunWaits || IsRun(C.Cue);
		std::vector<size_t> Drop;
		bool bSaid = false;
		for (size_t I : Order)
		{
			const Call& Q = Calls[I];
			if (bDown && Q.Rank < 8.0) continue;
			if (bRunWaits && !IsRun(Q.Cue) && Q.Rank < 7.0) continue;
			if (Q.Born > AirNow + 1e-9) continue;
			// (an answer comes sooner after its line; anything else after a natural gap; the bombs at once; and a call
			// waiting out its gap is not cut in on by a lesser answer)
			if (Q.Rank < 9.0 && RealNow < (Q.Parent != 0 ? AnswerAt : FreeAt))
			{
				if (Q.Parent == 0) break;
				continue;
			}
			Call Work = Q;
			if ((Work.Cue == "spot" || Work.Cue == "spotb") && !Spot(Show, Work, M)) { Drop.push_back(I); continue; }
			if (Starts(Work.Cue, "pos.") && Q.Cue != "spot" && !PosAllowed(Work.Cue)) { Drop.push_back(I); continue; }
			if (!Ready(Work.Cue, M)) continue;
			std::string Seat = Work.Seat;
			if (Seat == "=") Seat.clear();
			// (a quiet moment's word, or one said often, is not the same again within minutes)
			const bool bOften = Work.Cue == "frienddown" || Work.Cue == "enemydown" || Starts(Work.Cue, "flak") || Work.Cue == "ontail" || Work.Cue == "firing";
			const double NoRepeat = Work.Rank <= 3.0 ? 180.0 : bOften ? 45.0 : 0.0;
			const Line* L = LineFor(Work.Cue, Seat, Work.bAnySeat, M, Work.Rank >= 8.0, NoRepeat);
			if (!L) { Drop.push_back(I); continue; }
			const double EndAir = AirNow + L->Secs * Pace;
			if (Work.Cue == "leaddrop")
			{
				// (only where it ends before her own bombs are due: never over her "bombs away")
				const double Due = Show.DropDueOf(P->Key);
				if (Due < 0.0 || AirNow + (L->Secs + 0.15) * Pace > Due) { Drop.push_back(I); continue; }
			}
			else if (Work.Cue != "away" && EndAir > QuietFrom) continue;
			// Said
			Say S;
			S.Take = L->Take;
			S.Seat = L->Seat;
			S.Cue = Work.Cue;
			S.Text = L->Text;
			S.Secs = L->Secs;
			S.Gain = GainNow;
			S.Plane = FocusKey;
			LinePlane = FocusKey;
			LineGainNow = GainNow;
			S.From = Seats ? FocusKey : SeatKey(L->Seat);
			S.About = Work.About;
			S.Air = AirNow;
			S.Real = RealNow;
			S.Chutes = Work.Chutes;
			Out.push_back(S);
			++LineCount;
			LastLine = LineCount;
			SpeakEnd = RealNow + L->Secs;
			// (a breath between men: about half a second, an answer a little sooner. The Mac's ride over Bremen, 16 December
			// 2026, had a median of 0.37 s between lines, shortest 0.16, and sounded stitched: Brian, "choppy and robitic")
			FreeAt = SpeakEnd + Roll.U(0.4, 0.85);
			AnswerAt = SpeakEnd + Roll.U(0.25, 0.45);
			M.Said[Work.Cue] = RealNow;
			HeardAt[Work.Cue] = RealNow;
			if (Starts(Work.Cue, "escort.")) M.Said["escort*"] = RealNow;
			std::vector<std::string>& Recent = M.Recent[Work.Cue];
			Recent.push_back(L->Take);
			if (Recent.size() > 8) Recent.erase(Recent.begin());
			M.TakeAt[L->Take] = RealNow;
			TakeSaid[L->Take] = RealNow;
			M.QuietAt = SpeakEnd;
			if (Starts(Work.Cue, "spot") || Starts(Work.Cue, "pos.")) M.SpotAt = RealNow;
			if (Starts(Work.Cue, "spot.")) ++ClockCalls;
			if (Starts(Work.Cue, "pos."))
			{
				++PictureCalls;
				LastPos = PosBase(Work.Cue);
				M.PictureAt = RealNow;
			}
			if (Work.Loss >= 0 && Work.Loss < static_cast<int>(Losses.size()))
			{
				Loss& Lo = Losses[static_cast<size_t>(Work.Loss)];
				Lo.bCalled = true;
				Lo.Watcher = L->Seat;
				Lo.CalledAt = AirNow;
			}
			// (what follows it: the first straight after, the rest after that one)
			if (!Work.Then.empty())
			{
				Call A = Work.Then.front();
				A.Then.assign(Work.Then.begin() + 1, Work.Then.end());
				for (Call& T : A.Then) if (T.Seat == "=") T.Seat = L->Seat;
				if (A.Seat == "=") A.Seat = L->Seat;
				A.Parent = LastLine;
				A.Born = AirNow + L->Secs * Pace;
				A.Life = std::max(A.Life, 1.0);
				Drop.push_back(I);
				Calls.push_back(A);
			}
			else Drop.push_back(I);
			bSaid = true;
			break;
		}
		std::sort(Drop.begin(), Drop.end());
		Drop.erase(std::unique(Drop.begin(), Drop.end()), Drop.end());
		for (size_t K = Drop.size(); K-- > 0;)
		{
			// (the answer just pushed sits past the old calls: its place is not among those dropped)
			Calls.erase(Calls.begin() + static_cast<long>(Drop[K]));
		}
		return bSaid;
	}
}
