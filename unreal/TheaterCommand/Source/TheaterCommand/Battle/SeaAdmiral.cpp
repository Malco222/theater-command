#include "Battle/SeaAdmiral.h"

#include "Battle/SeaAdmiralInner.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <utility>

/**
 * What the desk keeps and does (Battle/SeaAdmiral.h). The rules' answers come in at ReadView, his hands at Key, Down, Move
 * and Up, and his orders leave by Send. What the screen shows of it all is laid out in SeaAdmiralPaint.cpp.
 */
namespace SeaAdmiral
{
	namespace DeskInside
	{
		/** A pointer moved less than this between down and up has clicked, not dragged. */
		constexpr double DragFrom = 7.0;
		/** A card that has just come up takes no key and no click for this long: he may have been pressing for something else. */
		constexpr double Guard = 0.4;
		/** The opening film is deaf so long: the second tap or click on BEGIN is no wish to end it. */
		constexpr double OpeningDeaf = 0.5;
		/** The rush of the approach and the chase. */
		constexpr int Rush = 8;
		/** N, battle seconds a real second: an approach of four to nine minutes in two to five seconds. */
		constexpr int LeapRush = 120;

		double Share(double V) { return std::isfinite(V) ? std::clamp(V, 0.0, 1.0) : 0.0; }
		double Sane(double V, double Else) { return std::isfinite(V) ? V : Else; }

		double Turned(double Degrees)
		{
			double D = std::fmod(Degrees, 360.0);
			if (D > 180.0) D -= 360.0;
			if (D < -180.0) D += 360.0;
			return D;
		}

		Kind KindOf(const std::string& Cls)
		{
			return Cls == "bb" ? Kind::Battleship : Cls == "cv" ? Kind::Carrier : Cls == "ca" ? Kind::Cruiser : Kind::Destroyer;
		}

		Being BeingOf(const std::string& State)
		{
			return State == "wavering" ? Being::Wavering : State == "routing" ? Being::Routing : State == "withdrawn" ? Being::Withdrawn : State == "gone" ? Being::Gone : Being::Steady;
		}

		std::string Units(const std::vector<int>& Ids)
		{
			std::string S = "[";
			for (size_t I = 0; I < Ids.size(); ++I)
			{
				if (I) S += ',';
				S += std::to_string(Ids[I]);
			}
			return S + "]";
		}

		std::string Metres(double V)
		{
			char B[32];
			std::snprintf(B, sizeof(B), "%.0f", V);
			return B;
		}

		std::string Percent(double V)
		{
			return std::to_string(static_cast<int>(std::lround(Share(V) * 100.0))) + "%";
		}

		/** How far a point of the screen lies from a stroke. */
		double Off(double Px, double Py, double Ax, double Ay, double Bx, double By)
		{
			const double Dx = Bx - Ax, Dy = By - Ay, L = Dx * Dx + Dy * Dy;
			const double K = L > 1e-9 ? std::clamp(((Px - Ax) * Dx + (Py - Ay) * Dy) / L, 0.0, 1.0) : 0.0;
			return std::hypot(Px - Ax - K * Dx, Py - Ay - K * Dy);
		}
	}

	using namespace DeskInside;

	const char* KindWord(Kind K, bool bMany)
	{
		switch (K)
		{
		case Kind::Battleship: return bMany ? "battleships" : "battleship";
		case Kind::Carrier: return bMany ? "carriers" : "carrier";
		case Kind::Cruiser: return bMany ? "cruisers" : "cruiser";
		default: return bMany ? "destroyers" : "destroyer";
		}
	}

	std::string Hers(const Piece& P, bool bHead) { return (P.bMine ? (bHead ? "Your " : "your ") : (bHead ? "Enemy " : "enemy ")) + P.Name; }

	std::string Far(double M)
	{
		char B[32];
		if (M < 975.0) std::snprintf(B, sizeof(B), "%d m", static_cast<int>(std::lround(std::max(0.0, M) / 50.0)) * 50);
		else if (M < 9950.0) std::snprintf(B, sizeof(B), "%.1f km", M / 1000.0);
		else std::snprintf(B, sizeof(B), "%.0f km", M / 1000.0);
		return B;
	}

	double Piece::Hull() const
	{
		if (!Live() || Ships <= 0) return 0.0;
		return Share((Str * Ships0 - (Ships - 1) - 0.5) / 0.5);
	}

	// ---- What the rules say ---------------------------------------------------------------------------------------------

	Piece* Desk::Inner::Find(int Id)
	{
		for (Piece& P : Pieces)
			if (P.Id == Id) return &P;
		return nullptr;
	}

	void Desk::Inner::ReadHead(const Json& Opened)
	{
		const Json& Field = Opened["field"];
		const Json& Head = Opened["head"];
		FieldSize = std::clamp(Sane(Field["size"].Num(20000.0), 20000.0), 2000.0, 1.0e6);
		Title = Head["title"].Str("");
		Date = Head["date"].Str("");
		ZoneName = Head["zoneName"].Str(Field["zoneName"].Str("").c_str());
		HeadChance = Head["chance"].IsNumber() ? Share(Head["chance"].Num()) : -1.0;
		const std::string His = Opened["view"]["me"].Str("");
		if (!His.empty()) Me = His == "def" ? 1 : 0;
		else if (Head["def"]["human"].Truth() && !Head["att"]["human"].Truth()) Me = 1;
		for (int S = 0; S < 2; ++S)
		{
			const Json& Side = Head[(S == 0) == (Me == 0) ? "att" : "def"];
			Sides[S].Nat = Side["nat"].Str("");
			Sides[S].Adj = Side["adj"].Str("");
			Sides[S].Names.clear();
			for (size_t I = 0; I < Side["fleets"].Count() && I < 12; ++I) Sides[S].Names.push_back(Side["fleets"].At(I).Str(""));
		}
		bAdmiral = Field["admiral"].Truth(false);
		if (const Json& Dark = Field["night"]; Dark.IsObject())
		{
			const char* const Ours0 = Me ? "def" : "att";
			const char* const Theirs0 = Me ? "att" : "def";
			Night.bOn = true;
			Night.Lit = Share(Dark["moon"]["lit"].Num(0.0));
			Night.Up = Sane(Dark["moon"]["up"].Num(), 0.0);
			Night.bRadar[0] = Dark["radar"][Ours0].Truth();
			Night.bRadar[1] = Dark["radar"][Theirs0].Truth();
			Night.StarReach = std::clamp(Sane(Dark["star"]["reach"].Num(Night.StarReach), Night.StarReach), 100.0, 40000.0);
			Night.StarFlight = std::clamp(Sane(Dark["star"]["flight"].Num(Night.StarFlight), Night.StarFlight), 0.0, 60.0);
			Night.Point = std::clamp(Sane(Dark["point"].Num(Night.Point), Night.Point), 100.0, 40000.0);
		}
		if (Field["wind"].IsNumber()) { bWind = true; WindFrom = Sane(Field["wind"].Num(), 0.0); }
		Small.X = Small.Y = Large.X = Large.Y = FieldSize / 2.0;
	}

	void Desk::Inner::ReadPiece(const Json& U)
	{
		const int Id = U["id"].Int(-1);
		if (Id < 0) return;
		Piece* P = Find(Id);
		const bool bNew = !P;
		if (bNew)
		{
			if (Pieces.size() >= 400) return;
			Pieces.emplace_back();
			P = &Pieces.back();
			P->Id = Id;
		}
		P->bSeen = true;
		const Json& X = U["extra"];
		if (U["side"].IsString()) P->bMine = (U["side"].Text == "def") == (Me == 1);
		if (X["cls"].IsString()) P->What = KindOf(X["cls"].Text);
		else if (bNew && U["kind"].IsString()) P->What = KindOf(U["kind"].Text);
		if (U["name"].IsString() && P->Name.empty()) P->Name = P->Called = U["name"].Text;
		P->X = Sane(U["x"].Num(P->X), P->X);
		P->Y = Sane(U["y"].Num(P->Y), P->Y);
		P->Face = Sane(U["face"].Num(P->Face * Circle / 360.0), 0.0) * 360.0 / Circle;
		const Being Was = P->State;
		if (U["state"].IsString()) P->State = BeingOf(U["state"].Text);
		if (!bNew && Was != P->State && !P->Live()) P->OutAt = Now;
		const double StrNow = Share(U["str"].Num(P->Str));
		if (!bNew && StrNow < P->Str - 0.0015) P->HurtAt = Now;
		P->Str = StrNow;
		P->Ships0 = std::clamp(X["ships0"].Int(U["figures0"].Int(P->Ships0)), 1, 99);
		P->Ships = std::clamp(X["ships"].Int(U["figures"].Int(P->Ships)), 0, P->Ships0);
		P->Burnt = X["burnt"].Int(P->Burnt);
		P->Way = Sane(X["way"].Num(U["speed"].Num(P->Way)), 0.0);
		if (X["speed"].IsString()) P->Gait = X["speed"].Text == "slow" ? 0 : X["speed"].Text == "flank" ? 2 : 1;
		P->GaitAsked = -1;
		P->Foe = U["engaged"].Int(-1);
		P->Run = X["runPhase"].Str("") == "in" ? X["run"].Int(-1) : -1;
		P->CombUntil = X["combUntil"].Num(-1.0);
		P->bSmoke = X["smoke"].Truth();
		P->bSilent = X["holdsFire"].Truth();
		P->Turrets = std::clamp(X["turrets"]["of"].Int(0), 0, 12);
		P->TurretsOut = std::min(P->Turrets, X["turrets"]["out"].IsArray() ? static_cast<int>(X["turrets"]["out"].Count()) : 0);
		if (!P->bMine && P->Live() && X["unseen"].Truth()) P->bSeen = false;
	}

	void Desk::Inner::TieFirst()
	{
		int Number = 0;
		for (const Kind What : { Kind::Battleship, Kind::Carrier, Kind::Cruiser, Kind::Destroyer })
		{
			std::vector<int> Us;
			for (const Piece& P : Pieces)
				if (P.bMine && P.What == What && P.Heeds()) Us.push_back(P.Id);
			if (Us.empty()) continue;
			++Number;
			for (const int Id : Us) Find(Id)->Group = Number;
			Groups[static_cast<size_t>(Number)] = std::move(Us);
		}
	}

	void Desk::Inner::ReadView(const Json& View)
	{
		if (!View.IsObject()) return;
		bBegun = true;
		const double Was = T;
		T = Sane(View["t"].Num(T), T);
		Limit = View["limit"].Num(Limit);
		if (View["me"].IsString()) Me = View["me"].Text == "def" ? 1 : 0;
		if (T < Was) ShownT = T;

		const Json& Units = View["units"];
		if (Units.IsArray())
		{
			for (Piece& P : Pieces) P.bSeen = false;
			for (size_t I = 0; I < Units.Count(); ++I) ReadPiece(Units.At(I));
		}

		const Json& S = View["sea"];
		bSea = S.IsObject();
		const char* Ours = Me ? "def" : "att";
		const char* Theirs = Me ? "att" : "def";
		const Json& Broke = bSea ? S["broken"] : View["broken"];
		Broken = !Broke.IsString() ? -1 : Broke.Text == Ours ? 0 : 1;
		const bool bWasQuiet = bQuiet;
		const bool bTouched = View["contact"].IsNumber();
		bQuiet = S["quiet"].Kind == Json::Type::Bool ? S["quiet"].Flag : !bTouched;
		const bool bWasSighted = Night.bSighted, bWasMet = Night.bMet;
		if (const Json& Dark = S["night"]; Night.bOn && Dark.IsObject())
		{
			Night.Guns = std::clamp(Dark["guns"].Int(0), 0, 400);
			Night.Silent = std::clamp(Dark["held"].Int(0), 0, 400);
			Night.StarIn = std::clamp(Dark["star"].Int(0), 0, 9999);
			Night.bInReach = Dark["inReach"].Truth();
			Night.bSighted = Dark["sighted"].Truth();
			Night.bHidden = Dark["hidden"].Truth();
			Night.bMet = Dark["met"].Truth();
			Night.Metres = Dark["near"].IsNumber() ? std::clamp(Sane(Dark["near"].Num(), 0.0), 0.0, 99999.0) : -1.0;
			if (Night.bAsked && ((Night.Guns > 0 && Night.Silent >= Night.Guns) == Night.bAskedOn || Night.bMet || T > Night.AskedAt + 2.0)) Night.bAsked = false;
		}
		if (bLeap && ((!bLeapEnd && (!Calm() || Broken >= 0)) || !View["over"].IsNull())) EndLeap();
		const Json& How = S["near"].IsObject() ? S["near"] : View["breaking"];
		Near[0] = Share(How[Ours].Num(Near[0]));
		Near[1] = Share(How[Theirs].Num(Near[1]));
		Chance = S["chance"].IsNumber() ? Share(S["chance"].Num()) : -1.0;
		Minutes = std::clamp(S["minutes"].Int(0), 0, 999);
		bOver = !View["over"].IsNull();

		const Json& Called = S["called"];
		if (Called.IsObject())
			for (size_t I = 0; I < Called.Count(); ++I)
				if (Piece* P = Find(std::atoi(Called.Keys[I].c_str())); P && Called.Values[I].IsString() && P->Called != Called.Values[I].Text)
				{
					P->Called = Called.Values[I].Text;
					P->Name = P->Called.substr(0, P->Called.find(" \xC2\xB7 "));
				}

		const Json& Orders = S["orders"];
		const Json& Flights = S["strike"];
		for (Piece& P : Pieces)
		{
			if (const Told& O = P.bAsked ? P.Asked : P.Order; O.What == Deed::Attack) { P.Aim = O.Target; P.bAimFleet = O.bFleet; P.AimedAt = T; }
			P.Order = Told();
			P.bStrike = false;
		}
		if (Orders.IsObject())
			for (size_t I = 0; I < Orders.Count(); ++I)
				if (Piece* P = Find(std::atoi(Orders.Keys[I].c_str())); P && P->bMine)
				{
					const Json& O = Orders.Values[I];
					const std::string& K = O["kind"].Str();
					P->Order.What = K == "move" ? Deed::Move : K == "attack" ? Deed::Attack : K == "hold" ? Deed::Hold : K == "leave" ? Deed::Leave : K == "rescue" ? Deed::Rescue : K == "broadside" ? Deed::Broadside : Deed::None;
					P->Order.X = Sane(O["x"].Num(), 0.0);
					P->Order.Y = Sane(O["y"].Num(), 0.0);
					P->Order.Target = O["target"].Int(-1);
					P->Order.bFleet = O["fleet"].Truth();
				}
		if (Flights.IsObject())
			for (size_t I = 0; I < Flights.Count(); ++I)
				if (Piece* P = Find(std::atoi(Flights.Keys[I].c_str())); P && P->bMine)
				{
					const Json& F = Flights.Values[I];
					P->bStrike = true;
					P->bStrikeReady = F["ready"].Truth();
					P->StrikeIn = std::max(0.0, Sane(F["in"].Num(), 0.0));
					P->StrikeWhy = F["why"].Str("");
				}
		for (Piece& P : Pieces)
		{
			P.FishIn = P.Bears = -1.0;
			P.bDodging = false;
		}
		if (const Json& Fish = S["fish"]; bAdmiral && Fish.IsObject())
			for (size_t I = 0; I < Fish.Count(); ++I)
				if (Piece* P = Find(std::atoi(Fish.Keys[I].c_str())); P && P->bMine && P->Live())
				{
					P->FishIn = std::clamp(Sane(Fish.Values[I]["in"].Num(), 0.0), 0.0, 9999.0);
					P->bDodging = Fish.Values[I]["evading"].Truth();
				}
		if (const Json& Guns = S["bears"]; bAdmiral && Guns.IsObject())
			for (size_t I = 0; I < Guns.Count(); ++I)
				if (Piece* P = Find(std::atoi(Guns.Keys[I].c_str())); P && P->bMine && Guns.Values[I].IsNumber()) P->Bears = Share(Guns.Values[I].Num());
		for (Piece& P : Pieces)
		{
			P.FishRun = P.FishIn < 0.0 ? 0.0 : std::max(P.FishRun, P.FishIn);
			if (P.bDodgeAsked && (P.bDodging || P.FishIn < 0.0 || T > P.DodgeAt + 2.0)) P.bDodgeAsked = false;
		}
		// An order he gave stands as "ordered" until a view shows it, or shows that the rules have gone on without it.
		for (Piece& P : Pieces)
			if (P.bAsked && ((P.Order.What == P.Asked.What && (P.Asked.What != Deed::Attack || P.Order.Target == P.Asked.Target)) || T > P.AskedAt + 2.0 || !P.Heeds())) P.bAsked = false;
		NoteDeeds(std::clamp(T - Was, 0.0, 10.0));

		const Json& Zones = View["zones"];
		if (Zones.IsArray())
		{
			Slicks.clear();
			std::vector<Salvo> Keep;
			for (size_t I = 0; I < Zones.Count(); ++I)
			{
				const Json& Z = Zones.At(I);
				const std::string& K = Z["kind"].Str();
				const bool bHis = (Z["side"].Str("") == "def") == (Me == 1);
				if (K == "torpedo")
				{
					Salvo A;
					A.Id = Z["id"].Int(-1);
					for (const Salvo& B : Salvos)
						if (B.Id == A.Id) A = B;
					if (A.From < 0)
					{
						A.From = Z["unit"].Int(-1);
						A.bMine = bHis;
						A.X1 = Sane(Z["x"].Num(), 0.0);
						A.Y1 = Sane(Z["y"].Num(), 0.0);
						A.Fired = Sane(Z["at"].Num(T), T);
						A.Until = Sane(Z["until"].Num(T), T);
						const Piece* F = Find(A.From);
						A.X0 = F ? F->X : A.X1;
						A.Y0 = F ? F->Y : A.Y1;
					}
					Keep.push_back(A);
				}
				else if ((K == "sunk" || K == "burning") && Slicks.size() < 200)
				{
					Slick A;
					A.Id = Z["id"].Int(-1);
					A.X = Sane(Z["x"].Num(), 0.0);
					A.Y = Sane(Z["y"].Num(), 0.0);
					A.bMine = bHis;
					A.bBurning = K == "burning";
					Slicks.push_back(A);
				}
			}
			Salvos = std::move(Keep);
		}
		Salvos.erase(std::remove_if(Salvos.begin(), Salvos.end(), [this](const Salvo& A) { return A.Until <= T; }), Salvos.end());

		ReadEvents(View["events"]);
		Watch();

		for (Piece& P : Pieces)
			if (P.bMine && P.Big() && P.Heeds() && !P.bSaidHard && P.Hull() < 0.35)
			{
				// (said across the picture; the news have her quarters: Watch)
				P.bSaidHard = true;
				SlowDown(Hers(P, true) + " is badly hit");
			}
		// (by night destroyers may be running in with torpedoes long before a gun fires)
		if ((Night.bOn ? !bWasMet && Night.bMet : bWasQuiet && !bQuiet) && Broken < 0 && !bOver && T > 0.0 && !bSlowedForContact)
		{
			bSlowedForContact = true;
			Ring("bell");
			SlowDown(Night.bOn ? "THE GUNS OPEN FIRE" : "IN RANGE");
		}
		// (By night the fight begins as he makes them out: there is time yet to choose who fires first.)
		else if (Night.bOn && !bWasSighted && Night.bSighted && !Night.bMet && Broken < 0 && !bOver && T > 0.0)
		{
			Ring("bell");
			SlowDown("SHIPS IN THE DARK");
		}
		KeepHand();
		if (bOver && Asking != Question::None) Asking = Question::None;
	}

	void Desk::Inner::NoteDeeds(double Seconds)
	{
		if (Broken >= 0 || bOver) return;
		if (!bQuiet && MetAt < 0.0) MetAt = T;
		if (Night.bOn && !Night.bMet && !Night.bAsked && Silent()) Deeds.Hushed();
		int Guns = 0, Going = 0;
		for (const Piece& P : Pieces)
		{
			if (!P.bMine || !P.Heeds() || P.What == Kind::Carrier) continue;
			const bool bBig = P.What == Kind::Battleship || P.What == Kind::Cruiser;
			++Guns;
			Going += P.Order.What == Deed::Leave;
			if (bBig && P.Order.What == Deed::Broadside) Deeds.Turned(MetAt < 0.0 ? 0.0 : T - MetAt);
			if (MetAt < 0.0 || P.Order.What == Deed::Leave || P.Order.What == Deed::Rescue) continue;
			Deeds.Ship(P.Order.What == Deed::Broadside ? SeaNextTime::Way::Side : P.Order.What == Deed::Hold ? SeaNextTime::Way::Held : P.Order.What == Deed::Move ? SeaNextTime::Way::Steered : SeaNextTime::Way::Free, bBig, P.Bears, Seconds);
		}
		if (Guns > 0 && Going == Guns) Deeds.Gave();
	}

	void Desk::Inner::ReadEvents(const Json& Events)
	{
		for (size_t I = 0; I < Events.Count(); ++I)
		{
			const Json& E = Events.At(I);
			// (a view asked twice tells its events twice)
			char Key[96];
			std::snprintf(Key, sizeof(Key), "%.1f %s %d %s %d", E["t"].Num(T), E["what"].Str().substr(0, 24).c_str(), E["unit"].Int(-1), E["side"].Str().substr(0, 4).c_str(), E["extra"]["target"].Int(-1));
			const bool bCounted = E["what"].Str() == "sea:sunk" || E["what"].Str() == "sea:burning";
			if (!bCounted && std::find(Heard.begin(), Heard.end(), Key) != Heard.end()) continue;
			if (Heard.size() >= 48) Heard.erase(Heard.begin(), Heard.begin() + 24);
			Heard.emplace_back(Key);
			Hear(E);
		}
	}

	void Desk::Inner::Hear(const Json& E)
	{
		const std::string& What = E["what"].Str();
		if (What.empty()) return;
		const Json& X = E["extra"];
		Piece* P = Find(E["unit"].Int(-1));
		const bool bHis = (E["side"].Str("") == "def") == (Me == 1);
		const std::string Enemy = Sides[1].Adj.empty() ? std::string("enemy") : Sides[1].Adj;
		News N;
		if (E["x"].IsNumber() && E["y"].IsNumber())
		{
			N.bPlace = true;
			N.X = Sane(E["x"].Num(), 0.0);
			N.Y = Sane(E["y"].Num(), 0.0);
		}
		const auto Tell = [&](int Good, int Weight, std::string Words, std::string Key = std::string())
		{
			N.Good = Good;
			N.Weight = Weight;
			N.Text = std::move(Words);
			N.Key = std::move(Key);
			Report(N);
		};

		if (What == "contact") Tell(0, 5, Night.bOn ? "The first salvos light up the night!" : "The first salvos! The fleets are in range.");
		else if (What == "sea:sighted") { if (P && P->bMine) Tell(1, 6, Hers(*P, true) + (P->Ships0 > 1 ? " make" : " makes") + " out ships in the dark."); }
		else if (What == "sea:openFire")
		{
			const std::string Why = X["why"].Str("");
			if (bHis) Tell(0, 5, Why == "fired" ? "They have opened fire: your ships answer." : Why == "light" ? "Your star shell lights them: your ships open fire." : "They are close aboard: your ships open fire.");
		}
		else if (What == "sea:starshell")
		{
			if (bHis) Tell(1, 3, P ? Hers(*P, true) + (P->Ships0 > 1 ? " fire star shell over them." : " fires star shell over them.") : std::string("Star shell over them."), "star ours");
			else Tell(-1, 4, "Enemy star shell: they light up your ships.", "star theirs");
		}
		else if (What == "sea:sunk" || What == "sea:burning" || What == "sea:abandon" || What == "sea:surrender")
		{
			if (!P) return;
			const Kind K = X["cls"].IsString() ? KindOf(X["cls"].Text) : P->What;
			const bool bBurnt = What == "sea:burning", bBig = K == Kind::Battleship || K == Kind::Carrier;
			++OutSoFar[bHis ? 0 : 1][bBurnt ? 1 : 0][static_cast<int>(K)];
			const int Weight = bBig ? 6 : K == Kind::Cruiser ? 5 : 3;
			if (P->Ships0 == 1)
			{
				// A ship by herself by her own name, whose she is said with it: both fleets have a Battleship 4. And whose work it was,
				// where he had named her.
				const std::string By = bHis || K == Kind::Destroyer ? std::string() : WhoseWork(*P);
				std::string Words = Hers(*P, true) + (bBurnt ? " is burning and out of the fight." : bHis ? " is sunk." : " is sunk!");
				if (!By.empty()) Words = By + (bBurnt ? " knocked out " + Hers(*P, false) + ": she is burning and out of the fight!" : " sank " + Hers(*P, false) + "!");
				// (the same key as her quarters: what waits to be said of her hull is old news now)
				Tell(bHis ? -1 : 1, Weight, Words, "hull " + std::to_string(P->Id));
			}
			else
			{
				// (counted with others of its kind still waiting to be said: Losses has the words)
				N.Key = std::string(bBurnt ? "burnt " : "sunk ") + (bHis ? "h " : "e ") + KindWord(K, false);
				Tell(bHis ? -1 : 1, Weight, Losses(N), N.Key);
			}
			if (bHis && P->Big())
			{
				P->bSaidHard = true;
				SlowDown(Hers(*P, true) + (bBurnt ? " is out of the fight" : " is lost"));
			}
			if (bBig) Ring("bell");
		}
		else if (What == "broken")
		{
			if (bHis) Tell(-1, 7, "Your fleet has had enough and breaks off the action.");
			// (theirs is said once: the headline, and as it goes the question under the same words)
			Announce(bHis ? "YOUR FLEET BREAKS OFF" : "THEIR FLEET BREAKS OFF", bHis ? 4.0 : 2.2);
			Ring("bell");
			if (!bHis)
			{
				// (the moment first, at the pace he watched it; then the question)
				bChaseHand = true;
				ChaseAt = Now + 2.2;
			}
		}
		else if (What == "nearBreak")
		{
			// (his own stands in the top line as long as it is so; once a fleet has broken off neither is said)
			if (!bHis && Broken < 0) Tell(1, 4, "The " + Enemy + " fleet is near breaking off. Press them!", "near");
		}
		else if (What == "wavering") { if (P && P->bMine) Tell(-1, 2, Hers(*P, true) + (P->Ships0 > 1 ? " are wavering." : " is wavering.")); }
		else if (What == "rallied") { if (P && P->bMine) Tell(1, 1, Hers(*P, true) + (P->Ships0 > 1 ? " are steady again." : " is steady again.")); }
		else if (What == "routing") { if (P && P->bMine && Broken != 0) Tell(-1, 3, Hers(*P, true) + (P->Ships0 > 1 ? " have had enough and break off." : " has had enough and breaks off.")); }
		else if (What == "gone") { if (P && P->bMine && P->Ships0 > 1) Tell(-1, 4, "All " + std::to_string(P->Ships0) + " ships of " + Hers(*P, false) + " are lost."); }
		else if (What == "withdrawn") { if (P && P->bMine && Broken != 0) Tell(-1, 2, Hers(*P, true) + (P->Ships0 > 1 ? " are out of the fight." : " is out of the fight.")); }
		else if (What == "ability")
		{
			if (X["key"].Str("strike") != "strike") return;
			const Piece* At = Find(X["target"].Int(-1));
			const int Many = X["count"].Int(0);
			if (At) { N.bPlace = true; N.X = At->PlaceX(); N.Y = At->PlaceY(); }
			if (bHis) Tell(0, 3, (Many > 0 ? std::to_string(Many) + " bombers fly off" : std::string("Bombers fly off")) + (At ? " to strike " + Hers(*At, false) + "." : "."), "air off");
			else Tell(-1, 4, "Enemy bombers in the air" + (At && At->bMine ? ": they are after " + Hers(*At, false) + "." : std::string(".")), "air on");
		}
		else if (What == "sea:strike" || What == "sea:air")
		{
			// (the piece named is the one struck; the side is the aircraft's. What it did to her is no gun's first hit.)
			if (!P) return;
			P->StrMet = P->Str;
			const std::string Who = What == "sea:air" ? "aircraft from the coast" : "bombers";
			const double Got = X["landed"].Num(1.0), Flown = X["flown"].Num(1.0);
			const bool bTurned = Flown > 0.0 && Got < 0.34 * Flown;
			if (bHis) Tell(bTurned ? 0 : 1, 4, "Your " + Who + " attack " + Hers(*P, false) + (bTurned ? ", but few get through." : "."), bTurned ? "" : "air ours");
			else Tell(bTurned ? 1 : -1, 4, "Enemy " + Who + " attack " + Hers(*P, false) + (bTurned ? ". Few get through." : "."), bTurned ? "" : "air theirs");
		}
		else if (What == "sea:torpedo")
		{
			// (launched in the dark by nobody he sees: he hears of them when a lookout does, by `fish`)
			if (!bHis && X["unseen"].Truth()) return;
			const Piece* At = Find(X["target"].Int(-1));
			if (P && P->bMine) Tell(0, 2, Hers(*P, true) + (P->Ships0 > 1 ? " fire" : " fires") + " torpedoes" + (At ? " at " + Hers(*At, false) + "." : "."));
			else if (At && At->bMine)
			{
				Ring("bell");
				for (Salvo& A : Salvos)
					if (!A.bMine && A.From == E["unit"].Int(-1) && std::abs(A.Fired - E["t"].Num(T)) < 1.0) A.At = At->Id;
			}
		}
		else if (What == "sea:torpedoHit")
		{
			if (P) Tell(P->bMine ? -1 : 1, 5, P->bMine ? "Torpedo hit on " + Hers(*P, false) + "!" : "Your torpedoes hit " + Hers(*P, false) + "!");
		}
		// (the rules' own event for a salvo that found nothing: with `admiral` only)
		else if (What == "sea:torpedoMiss")
		{
			if (P) Tell(P->bMine ? 1 : 0, 5, (P->bMine ? "Torpedoes missed " : "Your torpedoes missed ") + Hers(*P, false) + (P->bMine ? "!" : "."));
		}
		// (where he turns them away himself, `fish` alone says who is turning)
		else if (What == "sea:comb") { if (P && P->bMine && !bAdmiral) Tell(0, 2, Hers(*P, true) + (P->Ships0 > 1 ? " turn" : " turns") + " away from the torpedoes.", "comb"); }
	}

	void Desk::Inner::Report(News N)
	{
		if (N.Text.empty()) return;
		N.Born = Now;
		const bool bCounts = N.Key.compare(0, 4, "sunk") == 0 || N.Key.compare(0, 5, "burnt") == 0;
		if (!bCounts)
		{
			// The same words are never said twice: a second strike at the same ship comes "again", a third "once more".
			for (const News& Was : ToSay)
				if (Was.Text == N.Text) return;
			for (const News& Was : Said)
				if (Was.Text == N.Text && Now - Was.Born < 9.0) return;
			const auto Told0 = [this](const std::string& Words) { return std::find(SaidEver.begin(), SaidEver.end(), Words) != SaidEver.end(); };
			if (Told0(N.Text))
			{
				const char End = N.Text.back();
				const std::string Stem = N.Text.substr(0, N.Text.size() - 1);
				if (Stem.size() >= 6 && Stem.compare(Stem.size() - 6, 6, " again") == 0) return;
				N.Text = Stem + " again" + End;
				if (Told0(N.Text)) N.Text = Stem + " once more" + End;
				if (Told0(N.Text)) return;
				for (const News& Was : ToSay)
					if (Was.Text == N.Text) return;
			}
		}
		if (!N.Key.empty())
			for (News& Was : ToSay)
				if (Was.Key == N.Key)
				{
					if (bCounts) N.Count = Was.Count + 1;
					N.Weight = std::max(N.Weight, Was.Weight);
					if (bCounts) N.Text = Losses(N);
					else if (N.Key.compare(0, 4, "air ") == 0)
					{
						// (three carriers' aircraft come in together: one line, not three)
						N.First = Was.First.empty() ? Was.Text.substr(0, Was.Text.size() - 1) : Was.First;
						N.Count = Was.Count + 1;
						N.Text = N.First + (N.Count > 2 ? " and " + std::to_string(N.Count - 1) + " more ships." : std::string(" and one more ship."));
					}
					Was = std::move(N);
					return;
				}
		if (ToSay.size() >= 24) ToSay.erase(std::min_element(ToSay.begin(), ToSay.end(), [](const News& A, const News& B) { return A.Weight < B.Weight; }));
		ToSay.push_back(std::move(N));
	}

	/** "You have lost a destroyer.", "2 more enemy destroyers sunk: 5 so far!": those of a kind lost within a breath are counted, not
	 * listed, and a line is never word for word the one before. */
	std::string Desk::Inner::Losses(const News& N) const
	{
		const bool bBurnt = N.Key.compare(0, 5, "burnt") == 0, bHis = N.Key.find(" h ") != std::string::npos, bMany = N.Count > 1;
		const std::string One = N.Key.substr(N.Key.rfind(' ') + 1);
		const Kind K = One == "battleship" ? Kind::Battleship : One == "carrier" ? Kind::Carrier : One == "cruiser" ? Kind::Cruiser : Kind::Destroyer;
		const int All = std::max(N.Count, OutSoFar[bHis ? 0 : 1][bBurnt ? 1 : 0][static_cast<int>(K)]);
		const bool bMore = All > N.Count;
		const std::string Many = std::to_string(N.Count) + (bMore ? " more " : " "), Word = KindWord(K, bMany);
		const std::string SoFar = bMore ? ": " + std::to_string(All) + " so far" : std::string();
		if (bBurnt)
		{
			const std::string Who = bHis ? (bMany ? Many + "of your " : bMore ? std::string("Another of your ") : std::string("One of your ")) + KindWord(K, true) : (bMany ? Many + "enemy " : bMore ? std::string("Another enemy ") : std::string("An enemy ")) + Word;
			return Who + (bMany ? " are" : " is") + " burning and out of the fight" + SoFar + ".";
		}
		if (bHis) return "You have lost " + (bMany ? Many : bMore ? std::string("another ") : std::string("a ")) + Word + SoFar + ".";
		return (bMany ? Many + "enemy " : bMore ? std::string("Another enemy ") : std::string("Enemy ")) + Word + " sunk" + SoFar + "!";
	}

	std::string Desk::Inner::WhoseWork(const Piece& E) const
	{
		const Piece* Best = nullptr;
		int Many = 0;
		for (const Piece& P : Pieces)
		{
			// (the rules drop the order with the ship: what he had last told her, a few seconds since)
			if (!P.bMine || P.Aim != E.Id || T - P.AimedAt > 4.0 || !P.Live()) continue;
			if (P.bAimFleet) return "Your fleet";
			++Many;
			if (!Best || static_cast<int>(P.What) < static_cast<int>(Best->What)) Best = &P;
		}
		return !Best ? std::string() : Many > 1 ? std::string("Your ships") : Hers(*Best, true);
	}

	void Desk::Inner::Watch()
	{
		if (bQuiet || Broken >= 0 || bOver) return;
		const auto Of = [this](const Piece& P, int Good, int Weight, std::string Words, std::string Key = std::string())
		{
			News N;
			N.Good = Good;
			N.Weight = Weight;
			N.Text = std::move(Words);
			N.Key = std::move(Key);
			N.bPlace = true;
			N.X = P.PlaceX();
			N.Y = P.PlaceY();
			Report(N);
		};
		for (Piece& P : Pieces)
		{
			const int S = P.bMine ? 0 : 1, Good = P.bMine ? -1 : 1;
			if (P.StrMet < 0.0) P.StrMet = P.Str;
			if (!P.Live() || !P.bSeen) continue;
			if (P.What == Kind::Battleship && P.Foe >= 0 && !bBigGuns[S])
			{
				bBigGuns[S] = true;
				Of(P, 0, 3, CountOf(P.bMine, Kind::Battleship, false) > 1 ? (P.bMine ? "Your battleships open fire." : "The enemy's battleships open fire.") : Hers(P, true) + " opens fire.");
			}
			// The first shell home on either side: the rules wear a hull away bit by bit, so it is told when one can be seen.
			if (!bFirstHit[S] && (P.StrMet - P.Str) * P.Ships0 >= 0.03)
			{
				bFirstHit[S] = true;
				Of(P, Good, 4, P.bMine ? "First hit on you: " + Hers(P, false) + (P.Ships0 > 1 ? " are struck." : " is struck.") : "First hit! Your guns strike " + Hers(P, false) + ".");
			}
			if (P.What == Kind::Destroyer || P.Ships0 != 1) continue;
			// Three quarters of her hull left, half, a quarter: each once, and only the last of them where two fall together.
			const double Hull0 = P.Hull();
			const int Now0 = Hull0 <= 0.0 ? 0 : Hull0 < 0.25 ? 1 : Hull0 < 0.5 ? 2 : Hull0 < 0.75 ? 3 : 4;
			if (Now0 >= P.Quarter) continue;
			P.Quarter = Now0;
			if (Now0 == 0) continue;
			static const char* const Words[3] = { " is nearly finished: hull ", " is badly damaged: hull ", " is damaged: hull " };
			const bool bNamed = !P.bMine && P.Id == Marked;
			Of(P, Good, (P.Big() ? 6 : 4) - Now0 + (bNamed ? 1 : 0), Hers(P, true) + Words[Now0 - 1] + Percent(Hull0) + ".", "hull " + std::to_string(P.Id));
		}
	}

	void Desk::Inner::Utter()
	{
		using namespace Pressroom;
		// (what waited too long is no news any more; of great things a little longer)
		ToSay.erase(std::remove_if(ToSay.begin(), ToSay.end(), [this](const News& N) { return Now - N.Born > (N.Weight <= 4 ? 13.0 : 22.0); }), ToSay.end());
		if (ToSay.empty()) return;
		const auto Next = std::max_element(ToSay.begin(), ToSay.end(), [](const News& A, const News& B) { return A.Weight < B.Weight; });
		if (Next->Weight < AtOnce && Now - SaidAt < (Next->Weight <= Slight ? EverySlight : Every)) return;
		// (lines that came together were told as one only now: the next wave at the same ships comes "again" too)
		if (Next->Count > 1 && Next->Key.compare(0, 4, "air ") == 0)
		{
			const std::string Stem = Next->Text.substr(0, Next->Text.size() - 1);
			for (const char* const More : { "", " again.", " once more." })
				if (*More == 0 || std::find(SaidEver.begin(), SaidEver.end(), Next->Text) != SaidEver.end()) Next->Text = Stem + (*More ? More : ".");
			if (std::find(SaidEver.begin(), SaidEver.end(), Next->Text) != SaidEver.end()) { ToSay.erase(Next); return; }
		}
		SaidAt = Now;
		Next->Born = Now;
		if (SaidEver.size() < 1000) SaidEver.push_back(Next->Text);
		Said.insert(Said.begin(), std::move(*Next));
		ToSay.erase(Next);
		if (Said.size() > 3) Said.pop_back();
	}

	void Desk::Inner::Say(const std::string& Words, double For)
	{
		Toast = Words;
		ToastUntil = Now + For;
	}

	void Desk::Inner::Announce(const std::string& Words, double For)
	{
		Banner = Words;
		BannerUntil = Now + For;
	}

	void Desk::Inner::Ring(const char* Sound)
	{
		if (Sounds.size() < 8 && (Sounds.empty() || Sounds.back() != Sound)) Sounds.emplace_back(Sound);
	}

	/** A ship picked or marked answers for herself, by the arsenal's key for her kind: the scene turns it into her sound (or a click). */
	void Desk::Inner::RingShip(Kind What)
	{
		Ring(What == Kind::Battleship ? "ship:bb" : What == Kind::Carrier ? "ship:cv" : What == Kind::Cruiser ? "ship:ca" : "ship:dd");
	}

	// ---- Which ships --------------------------------------------------------------------------------------------------------

	bool Desk::Inner::InHand(int Id) const { return std::find(Hand.begin(), Hand.end(), Id) != Hand.end(); }

	std::vector<int> Desk::Inner::Heeding(const std::vector<int>& Ids) const
	{
		std::vector<int> Out0;
		for (const int Id : Ids)
			if (const Piece* P = Find(Id); P && P->bMine && P->Heeds()) Out0.push_back(Id);
		return Out0;
	}

	std::vector<int> Desk::Inner::Trayed() const
	{
		std::vector<int> Ids;
		for (int K = 0; K < 4; ++K)
			for (const Piece& P : Pieces)
				if (P.bMine && static_cast<int>(P.What) == K) Ids.push_back(P.Id);
		return Ids;
	}

	bool Desk::Inner::Crowded() const
	{
		// (counted with those lost: the tray does not change its ways in the middle of a battle)
		return std::count_if(Pieces.begin(), Pieces.end(), [](const Piece& P) { return P.bMine; }) >= CrowdFrom;
	}

	void Desk::Inner::LookAtThem(const std::vector<int>& Ids)
	{
		if (Ids.empty()) return;
		double X = 0.0, Y = 0.0;
		for (const int Id : Ids) { X += Find(Id)->PlaceX(); Y += Find(Id)->PlaceY(); }
		LookAt(X / static_cast<double>(Ids.size()), Y / static_cast<double>(Ids.size()));
	}

	void Desk::Inner::TakeKind(int K, bool bAdd)
	{
		std::vector<int> Us;
		for (const Piece& P : Pieces)
			if (P.bMine && P.Heeds() && static_cast<int>(P.What) == K) Us.push_back(P.Id);
		if (Us.empty()) { Say(std::string("None of your ") + KindWord(static_cast<Kind>(std::clamp(K, 0, 3)), true) + " answers any more."); return; }
		const bool bTwice = LastDigit == 10 + K && Now - LastDigitAt < 0.6, bAll = Hand.size() == Us.size() && std::all_of(Us.begin(), Us.end(), [this](int Id) { return InHand(Id); });
		LastDigit = 10 + K;
		LastDigitAt = Now;
		if (bTwice && !bAdd) { LookAtThem(Us); return; }
		if (TrayOpen == K && bAll && !bAdd) { TrayOpen = -1; Ring("click"); return; }
		Gather(Us, bAdd);
		if (!bAdd) { TrayOpen = K; TrayFrom = 0; }
	}

	/** Those lost, gone home or out of hand leave it by themselves. */
	void Desk::Inner::KeepHand()
	{
		const auto Lost0 = [this](int Id) { const Piece* P = Find(Id); return !P || !P->Heeds(); };
		Hand.erase(std::remove_if(Hand.begin(), Hand.end(), Lost0), Hand.end());
		const auto Away = [this](int Id) { const Piece* P = Find(Id); return !P || !P->Live() || !P->bSeen; };
		if (Marked >= 0 && Away(Marked)) Marked = -1;
		if (Lock >= 0 && Away(Lock)) Lock = -1;
		if (Riding >= 0 && Away(Riding))
		{
			Riding = -1;
			if (Eye == View::Ride) Eye = View::Fleet;
		}
	}

	void Desk::Inner::Gather(std::vector<int> Ids, bool bAdd)
	{
		Ids = Heeding(Ids);
		if (!bAdd) Hand.clear();
		for (const int Id : Ids)
			if (!InHand(Id)) Hand.push_back(Id);
		Armed = Wanted::None;
		if (!Hand.empty())
		{
			// (the largest of those just taken speaks for them all)
			const Piece* Speaks = nullptr;
			for (const int Id : Ids)
				if (const Piece* P = Find(Id); P && (!Speaks || P->What < Speaks->What)) Speaks = P;
			if (Speaks) RingShip(Speaks->What);
			else Ring("click");
			Learn(0);
			bCardFolded = true;
		}
	}

	std::vector<int> Desk::Inner::InBox(const Grip& G, double X, double Y) const
	{
		std::vector<int> In0;
		const double L = std::min(X, G.X0), R = std::max(X, G.X0), T0 = std::min(Y, G.Y0), B = std::max(Y, G.Y0);
		if (G.bPlot)
		{
			for (const Painted& M : Marks)
				if (const double Cx = M.At.X + M.At.W / 2.0, Cy = M.At.Y + M.At.H / 2.0; M.bPlot && Cx >= L && Cx <= R && Cy >= T0 && Cy <= B) In0.push_back(M.Piece);
		}
		else
			for (const Piece& P : Pieces)
			{
				if (!P.bAhead || !P.bShown) continue;
				const double Px = P.U * W, Py = P.V * H, Tx = P.TopU * W, Ty = P.TopV * H;
				if ((Px >= L && Px <= R && Py >= T0 && Py <= B) || (Tx >= L && Tx <= R && Ty >= T0 && Ty <= B)) In0.push_back(P.Id);
			}
		return Heeding(In0);
	}

	void Desk::Inner::Pick(int Id, bool bAdd)
	{
		const Piece* P = Find(Id);
		if (!P || !P->bMine) return;
		if (!P->Heeds())
		{
			Say(Hers(*P, true) + (P->State == Being::Gone ? " is lost." : P->State == Being::Withdrawn ? " has left the fight." : " is breaking off and no longer answers."));
			return;
		}
		if (bAdd && InHand(Id))
		{
			Hand.erase(std::find(Hand.begin(), Hand.end(), Id));
			Ring("click");
			return;
		}
		Gather({ Id }, bAdd);
	}

	void Desk::Inner::MarkFoe(int Id)
	{
		Marked = Marked == Id ? -1 : Id;
		if (const Piece* P = Find(Marked)) RingShip(P->What);
		else Ring("click");
	}

	void Desk::Inner::LookAt(double X, double Y)
	{
		bLook = true;
		LookX = X;
		LookY = Y;
		Lock = -1;
		if (Eye != View::Fleet) { Eye = View::Fleet; Riding = -1; }
	}

	/** Tab: the next of his ships that answers, as the tray has them; the view goes to her only if she is out of the picture. */
	void Desk::Inner::Next(int By)
	{
		const std::vector<int> All = Heeding(Trayed());
		if (All.empty())
		{
			Say(Broken == 0 ? "Your fleet is already breaking off." : "No ship of yours answers any more.");
			return;
		}
		int At0 = By > 0 ? -1 : static_cast<int>(All.size());
		if (!Hand.empty())
			for (size_t I = 0; I < All.size(); ++I)
				if (All[I] == Hand.front()) At0 = static_cast<int>(I);
		const int N = static_cast<int>(All.size());
		const int Id = All[static_cast<size_t>(((At0 + By) % N + N) % N)];
		Gather({ Id }, false);
		if (const Piece* P = Find(Id))
		{
			TrayOpen = static_cast<int>(P->What);
			if (P->bShown && !P->bOn && Eye == View::Fleet) LookAt(P->PlaceX(), P->PlaceY());
		}
	}

	int Desk::Inner::CountOf(bool bMine, Kind K, bool bLiveOnly) const
	{
		int N = 0;
		for (const Piece& P : Pieces)
			if (P.bMine == bMine && P.What == K) N += bLiveOnly ? (P.Live() ? P.Ships : 0) : P.Ships0;
		return N;
	}

	/** The enemy he means: the one under the pointer, else the one he has marked. */
	int Desk::Inner::Foe() const
	{
		const int Id = FoeAtPointer();
		return Id >= 0 ? Id : Marked;
	}

	int Desk::Inner::FoeAtPointer() const
	{
		if (!bPointer || Asking != Question::None || bEnded) return -1;
		const Found F = At(Mx, My);
		const Piece* P = F.What == Under::Ship ? Find(F.Piece) : nullptr;
		return P && !P->bMine ? P->Id : -1;
	}

	// ---- His orders ----------------------------------------------------------------------------------------------------------

	void Desk::Inner::Send(const std::string& Command, Sent What)
	{
		for (const int Id : What.Units)
			if (Piece* P = Find(Id); P && What.What.What != Deed::None)
			{
				P->bAsked = true;
				P->Asked = What.What;
				P->AskedAt = T;
			}
		Out.push_back(Command);
		if (Asked.size() >= 256) Asked.pop_front();
		Asked.push_back(std::move(What));
	}

	void Desk::Inner::MakeWay(const std::vector<int>& Units0, int To)
	{
		if (Units0.empty()) return;
		static const char* const Words[3] = { "slow", "cruise", "flank" };
		Sent S;
		S.Units = Units0;
		Send("{\"do\":\"sea:speed\",\"units\":" + Units(Units0) + ",\"speed\":\"" + Words[std::clamp(To, 0, 2)] + "\"}", S);
		for (const int Id : Units0)
			if (Piece* P = Find(Id)) P->GaitAsked = To;
	}

	/** G: full speed, and back to cruising when all in hand already make it. */
	void Desk::Inner::ToggleFull()
	{
		const std::vector<int> Us = Heeding(Hand);
		if (Us.empty()) { Say("Pick a ship first, then G is full speed."); return; }
		bool bAll = true;
		for (const int Id : Us)
			if (const Piece* P = Find(Id)) bAll = bAll && (P->GaitAsked >= 0 ? P->GaitAsked : P->Gait) == 2;
		MakeWay(Us, bAll ? 1 : 2);
		Ring("stamp");
		Say(bAll ? "Back to cruising speed." : "Full speed.", 1.8);
	}

	void Desk::Inner::Engage(int Target)
	{
		const Piece* E = Find(Target);
		if (!E || E->bMine) return;
		if (Hand.empty())
		{
			Say("Pick one of your ships first, then right-click " + Hers(*E, false) + ".");
			return;
		}
		const std::vector<int> Us = Heeding(Hand);
		if (Us.empty()) { Say("They are breaking off and no longer answer."); return; }
		if (!E->Live()) { Say(Hers(*E, true) + " is out of the fight already."); return; }
		Marked = Target;
		// (a second click on the same enemy: full speed after her)
		bool bAgain = true;
		for (const int Id : Us)
		{
			const Piece* P = Find(Id);
			const Told& O = P->bAsked ? P->Asked : P->Order;
			bAgain = bAgain && O.What == Deed::Attack && O.Target == Target && O.bFleet == (Us.size() > 1);
		}
		if (bAgain)
		{
			bool bFull = true;
			for (const int Id : Us)
				if (const Piece* P = Find(Id)) bFull = bFull && (P->GaitAsked >= 0 ? P->GaitAsked : P->Gait) == 2;
			if (!bFull) { MakeWay(Us, 2); Ring("stamp"); Say("Full speed after " + Hers(*E, false) + ".", 1.8); }
			return;
		}
		Sent S;
		S.What.What = Deed::Attack;
		S.What.Target = Target;
		S.What.bFleet = Us.size() > 1;
		S.Units = Us;
		Send("{\"do\":\"attack\",\"units\":" + Units(Us) + ",\"target\":" + std::to_string(Target) + "}", S);
		Ring("stamp");
		Learn(1);
		if (Us.size() == 1)
			if (const Piece* P = Find(Us.front()); P->What == Kind::Carrier && P->bStrike && !P->bStrikeReady)
				Say(Hers(*P, true) + " strikes as soon as her aircraft are ready.");
	}

	/** Whether a point is his own sea while he chases a beaten enemy: an order to steer there ends the battle (sim.ts ownSea). */
	bool Desk::Inner::OwnSea(double X, double Y) const
	{
		double Mid[2][2] = { { 0.0, 0.0 }, { 0.0, 0.0 } };
		int N[2] = { 0, 0 };
		for (int Round = 0; Round < 2; ++Round)
		{
			for (const Piece& P : Pieces)
			{
				const int S = P.bMine ? 0 : 1;
				if (!P.Live() || !P.bSeen || (Round == 0 && !P.bMine) || (Round == 1 && P.bMine)) continue;
				if (P.bMine && P.State == Being::Routing) continue;
				Mid[S][0] += P.X;
				Mid[S][1] += P.Y;
				++N[S];
			}
		}
		if (!N[0] || !N[1]) return true;
		const double Home = std::hypot(X - Mid[0][0] / N[0], Y - Mid[0][1] / N[0]);
		// (a hair of room: a point on the line itself is asked about, never sent unasked)
		if (std::hypot(X - Mid[1][0] / N[1], Y - Mid[1][1] / N[1]) <= Home - 60.0) return false;
		for (const Piece& P : Pieces)
			if (!P.bMine && P.Live() && P.bSeen && std::hypot(P.X - X, P.Y - Y) <= Home - 60.0) return false;
		return true;
	}

	void Desk::Inner::Steer(double X, double Y)
	{
		if (Hand.empty())
		{
			Say("Pick one of your ships first, then right-click where she should go.");
			return;
		}
		const std::vector<int> Us = Heeding(Hand);
		if (Us.empty()) { Say("They are breaking off and no longer answer."); return; }
		const double Rim0 = std::min(Rule::Rim, FieldSize / 4.0);
		const bool bEdge = X < Rim0 || Y < Rim0 || X > FieldSize - Rim0 || Y > FieldSize - Rim0;
		X = std::clamp(X, Rim0, FieldSize - Rim0);
		Y = std::clamp(Y, Rim0, FieldSize - Rim0);
		// Where the order went already: full speed there.
		double Pu = 0.0, Pv = 0.0, Pd = 0.0;
		bool bNear = LastSteer.What == Deed::Move && LastSteered == Us && std::hypot(LastSteer.X - X, LastSteer.Y - Y) < 250.0;
		if (!bNear && LastSteer.What == Deed::Move && LastSteered == Us && Through.OnScreen && !bLarge && Through.OnScreen(LastSteer.X, LastSteer.Y, 0.0, Pu, Pv, Pd))
			bNear = std::hypot(Pu * W - Mx, Pv * H - My) < 20.0;
		if (bNear)
		{
			bool bStill = true, bFull = true;
			for (const int Id : Us)
			{
				const Piece* P = Find(Id);
				bStill = bStill && (P->bAsked ? P->Asked : P->Order).What == Deed::Move;
				bFull = bFull && (P->GaitAsked >= 0 ? P->GaitAsked : P->Gait) == 2;
			}
			if (bStill)
			{
				if (!bFull) { MakeWay(Us, 2); Ring("stamp"); Say("Full speed.", 1.8); }
				return;
			}
		}
		Sent S;
		S.What.What = Deed::Move;
		S.What.X = X;
		S.What.Y = Y;
		S.Units = Us;
		const std::string Command = "{\"do\":\"move\",\"units\":" + Units(Us) + ",\"x\":" + Metres(X) + ",\"y\":" + Metres(Y) + "}";
		if (Chasing() && OwnSea(X, Y)) { AskOrder = Command; AskUnits = Us; AskFirst(Question::EndChase); return; }
		LastSteer = S.What;
		LastSteered = Us;
		Send(Command, S);
		Ring("stamp");
		Learn(1);
		if (bEdge) Say("The battle's edge is there: they steer as near it as they may.");
	}

	void Desk::Inner::Form(double X0, double Y0, double X1, double Y1)
	{
		const std::vector<int> Us = Heeding(Hand);
		if (Us.empty()) { Say(Hand.empty() ? "Pick your ships first, then right-drag to form them in a line." : "They are breaking off and no longer answer."); return; }
		const double Rim0 = std::min(Rule::Rim, FieldSize / 4.0);
		for (double* V : { &X0, &Y0, &X1, &Y1 }) *V = std::clamp(*V, Rim0, FieldSize - Rim0);
		Sent S;
		S.What.What = Deed::Move;
		S.What.X = (X0 + X1) / 2.0;
		S.What.Y = (Y0 + Y1) / 2.0;
		S.Units = Us;
		const std::string Command = "{\"do\":\"line\",\"units\":" + Units(Us) + ",\"x0\":" + Metres(X0) + ",\"y0\":" + Metres(Y0) + ",\"x1\":" + Metres(X1) + ",\"y1\":" + Metres(Y1) + "}";
		if (Chasing() && (OwnSea(X0, Y0) || OwnSea(X1, Y1))) { AskOrder = Command; AskUnits = Us; AskFirst(Question::EndChase); return; }
		LastSteer = S.What;
		LastSteered = Us;
		Send(Command, S);
		Ring("stamp");
		Learn(1);
	}

	/** H and R: those in hand hold, or break off for home. In the chase either lets the enemy go, so it is asked first. */
	void Desk::Inner::HoldThem(Deed What)
	{
		const bool bHold = What == Deed::Hold;
		std::vector<int> Us = Heeding(Hand);
		if (Chasing())
		{
			if (Us.empty()) Us = Heeding(Trayed());
			if (Us.empty()) { Say("No ship of yours answers any more."); return; }
			AskOrder = std::string("{\"do\":\"") + (bHold ? "hold" : "withdraw") + "\",\"units\":" + Units(Us) + "}";
			AskUnits = Us;
			AskFirst(Question::EndChase);
			return;
		}
		if (Us.empty())
		{
			Say(Broken == 0 ? "Your fleet is already breaking off." : bHold ? "Pick the ships that should hold first." : "Pick the ships to pull back first. L breaks off with the whole fleet.");
			return;
		}
		// (never twice: those who have the order already keep it)
		std::vector<int> Rest;
		for (const int Id : Us)
			if (const Piece* P = Find(Id); (P->bAsked ? P->Asked : P->Order).What != What) Rest.push_back(Id);
		if (Rest.empty()) { Say(bHold ? "They are holding already." : "They are breaking off already."); return; }
		Sent S;
		S.What.What = What;
		S.Units = Rest;
		Send(std::string("{\"do\":\"") + (bHold ? "hold" : "withdraw") + "\",\"units\":" + Units(Rest) + "}", S);
		Ring("stamp");
		Learn(1);
	}

	void Desk::Inner::SideOn()
	{
		// (in the chase their backs are to him, and the rules take any standing order for home or a halt as letting them go)
		if (Chasing()) { Say("They are running for home: right-click one of them to go after her."); return; }
		// With nobody in hand it is the fleet's, all but the carriers. Its destroyers too: left out, they kept to their own
		// torpedo runs and were shot to pieces while the big ships turned, and the order was worth nothing (played by the hundred,
		// tools of the round of 26 December: half the battles won as with no order at all, three in four with them in it).
		const bool bFleet = Hand.empty();
		std::vector<int> Us = Heeding(bFleet ? Trayed() : Hand);
		if (Us.empty())
		{
			Say(Broken == 0 ? "Your fleet is already breaking off." : bFleet ? "No ship of yours answers any more." : "They are breaking off and no longer answer.", 4.5);
			return;
		}
		Us.erase(std::remove_if(Us.begin(), Us.end(), [this](int Id) { return Find(Id)->What == Kind::Carrier; }), Us.end());
		if (Us.empty()) { Say("A carrier has no big guns: she is best kept away from the enemy."); return; }
		std::vector<int> Rest;
		for (const int Id : Us)
			if (const Piece* P = Find(Id); (P->bAsked ? P->Asked : P->Order).What != Deed::Broadside) Rest.push_back(Id);
		if (Rest.empty()) { Say(bQuiet ? "They have that order already: they turn side-on as the guns come into range." : "They have that order already: side-on to the enemy, every gun firing."); return; }
		Sent S;
		S.What.What = Deed::Broadside;
		S.Units = Rest;
		Send("{\"do\":\"sea:broadside\",\"units\":" + Units(Rest) + "}", S);
		Ring("stamp");
		Learn(1);
		Learn(TipSide);
		// Before the guns meet they come on first, and turn as he comes into range (sim.ts callTurns).
		const bool bOne = Rest.size() == 1 && Find(Rest.front())->Ships0 <= 1;
		const std::string Who = bFleet && Rest.size() > 1 ? std::string("Your fleet") : Rest.size() == 1 ? Hers(*Find(Rest.front()), true) : std::string("They"), S1 = bOne || Who == "Your fleet" ? "s" : "";
		if (bQuiet) Say(Who + " close" + S1 + " in and turn" + S1 + " side-on as the guns come into range.", 3.4);
		else Say(Who + " turn" + S1 + " side-on to the enemy.", 2.4);
	}

	void Desk::Inner::Dodge()
	{
		// Those in hand with torpedoes at them; where none of those in hand has any, every ship of his that has: the line that
		// cries them offers this key, so it must do what the line says whatever he holds.
		std::vector<int> Us, All;
		bool bDeaf = false;
		for (const Piece& P : Pieces)
			if (P.bMine && P.Live() && P.FishIn >= 0.0)
			{
				if (!P.Heeds()) { bDeaf = true; continue; }
				All.push_back(P.Id);
				if (InHand(P.Id)) Us.push_back(P.Id);
			}
		if (Us.empty()) Us = All;
		if (Us.empty()) { Say(bDeaf ? "The ships they run at are breaking off and no longer answer." : "No torpedoes are running at your ships."); return; }
		std::vector<int> Go;
		for (const int Id : Us)
			if (const Piece* P = Find(Id); !P->bDodging && !P->bDodgeAsked) Go.push_back(Id);
		if (Go.empty()) { Say(Us.size() > 1 ? "They are turning away already." : Hers(*Find(Us.front()), true) + " is turning away already."); return; }
		Sent S;
		S.Units = Go;
		S.bDodge = true;
		Send("{\"do\":\"sea:evade\",\"units\":" + Units(Go) + "}", S);
		for (const int Id : Go)
			if (Piece* P = Find(Id)) { P->bDodgeAsked = true; P->DodgeAt = T; }
		Ring("stamp");
		Learn(TipDodge);
	}

	void Desk::Inner::HoldFire()
	{
		if (Night.bMet) { Say("The guns have fired: there is nothing left to hide."); return; }
		if (Broken >= 0) return;
		std::vector<int> Us;
		for (const Piece& P : Pieces)
			if (P.bMine && P.Heeds() && P.What != Kind::Carrier) Us.push_back(P.Id);
		if (Us.empty()) { Say("No ship of yours answers any more."); return; }
		const bool bOn = !Silent();
		Sent S;
		S.Units = Us;
		S.bSilence = true;
		Send("{\"do\":\"sea:holdFire\",\"units\":" + Units(Us) + ",\"on\":" + (bOn ? "true" : "false") + "}", S);
		Night.bAsked = true;
		Night.bAskedOn = bOn;
		Night.AskedAt = T;
		Ring("stamp");
		Learn(bOn ? TipSilence : TipOpen);
		Say(bOn ? "Guns silent. They open fire at " + Far(Night.Point) + ", or as soon as the enemy fires." : Night.bSighted ? "Open fire!" : "They open fire as soon as they see the enemy.", bOn ? 5.0 : 2.4);
	}

	void Desk::Inner::StarShell()
	{
		if (Broken >= 0) { Say("The fight is over: no more star shell."); return; }
		if (Night.StarIn > 0) { Say("The next star shell (flare) is ready in " + std::to_string(Night.StarIn) + (Night.StarIn == 1 ? " second." : " seconds.")); return; }
		if (!Night.bInReach) { Say("No enemy is near enough yet: star shell reaches " + Far(Night.StarReach) + "."); return; }
		std::vector<int> Us;
		for (const Piece& P : Pieces)
			if (P.bMine && P.Heeds() && P.What != Kind::Carrier) Us.push_back(P.Id);
		if (Us.empty()) { Say("No ship of yours answers any more."); return; }
		Sent S;
		S.Units = Us;
		S.bStar = true;
		Send("{\"do\":\"sea:star\",\"units\":" + Units(Us) + "}", S);
		// (one shell for one word: the next view says when the next is ready)
		Night.StarIn = 1;
		Ring("stamp");
		Learn(TipOpen);
		const std::string When = std::to_string(static_cast<int>(std::lround(Night.StarFlight)));
		Say("Star shell away: it lights them up in " + When + " seconds" + (Silent() ? ", and your guns open fire." : "."), 4.5);
	}

	void Desk::Inner::MainEffort(int Target)
	{
		Armed = Wanted::None;
		const std::vector<int> Us = Heeding(Trayed());
		if (Us.empty()) { Say(Broken == 0 ? "Your fleet is already breaking off." : "No ship of yours answers any more."); return; }
		const Piece* E = Target >= 0 ? Find(Target) : nullptr;
		if (!E || E->bMine || !E->Live())
		{
			Armed = Wanted::Main;
			Say(bAdmiral ? "ALL FIRE ON: click the enemy ship all your big guns should fire on." : "MAIN EFFORT: click the enemy ship your whole fleet should go for.", 8.0);
			return;
		}
		Marked = Target;
		bool bAgain = true;
		for (const int Id : Us)
		{
			const Piece* P = Find(Id);
			const Told& O = P->bAsked ? P->Asked : P->Order;
			bAgain = bAgain && O.What == Deed::Attack && O.Target == Target && O.bFleet == (Us.size() > 1);
		}
		if (bAgain) { Say(bAdmiral ? "All your big guns have that order already: fire on " + Hers(*E, false) + "." : "The whole fleet has " + Hers(*E, false) + " as its main effort already."); return; }
		Sent S;
		S.What.What = Deed::Attack;
		S.What.Target = Target;
		S.What.bFleet = Us.size() > 1;
		S.Units = Us;
		Send("{\"do\":\"attack\",\"units\":" + Units(Us) + ",\"target\":" + std::to_string(Target) + "}", S);
		Ring("stamp");
		Learn(1);
		if (bAdmiral) Learn(TipFocus);
		Say(bAdmiral ? "Every battleship and cruiser in reach fires on " + Hers(*E, false) + "." : "The whole fleet goes for " + Hers(*E, false) + ".", bAdmiral ? 4.5 : 3.6);
	}

	void Desk::Inner::Strike(int Target)
	{
		Armed = Wanted::None;
		std::vector<int> Us, All;
		for (const Piece& P : Pieces)
			if (P.bMine && P.What == Kind::Carrier)
			{
				All.push_back(P.Id);
				if (P.Heeds() && InHand(P.Id)) Us.push_back(P.Id);
			}
		if (All.empty()) { Say("You have no carrier in this battle."); return; }
		if (Us.empty()) Us = Heeding(All);
		if (Us.empty()) { Say("No carrier of yours can strike any more."); return; }
		const Piece* E = Target >= 0 ? Find(Target) : nullptr;
		if (!E || E->bMine || !E->Live())
		{
			Armed = Wanted::Strike;
			Say("STRIKE: click the enemy ship your bombers should go for.", 8.0);
			return;
		}
		Marked = Target;
		std::vector<int> Go, Later;
		for (const int Id : Us)
		{
			const Piece* P = Find(Id);
			if (P->bStrike && P->bStrikeReady) Go.push_back(Id); else Later.push_back(Id);
		}
		Sent S;
		S.What.What = Deed::Attack;
		S.What.Target = Target;
		if (!Go.empty())
		{
			S.Units = Go;
			S.bStrike = true;
			Send("{\"do\":\"ability\",\"key\":\"strike\",\"units\":" + Units(Go) + ",\"target\":" + std::to_string(Target) + "}", S);
			S.bStrike = false;
			// (she does not strike twice for one word: the next view says when she may again)
			for (const int Id : Go) if (Piece* P = Find(Id)) P->bStrikeReady = false;
		}
		// Those whose aircraft are still being armed strike as soon as they may: each her own order, as a joint one is the
		// whole fleet's main effort in the rules.
		int Soonest = 0;
		std::string Slow;
		for (const int Id : Later)
		{
			const Piece* P = Find(Id);
			const Told& O = P->bAsked ? P->Asked : P->Order;
			const int In0 = static_cast<int>(std::ceil(P->StrikeIn / 60.0));
			if (Slow.empty() || In0 < Soonest) { Soonest = In0; Slow = Hers(*P, true); }
			if (O.What == Deed::Attack && O.Target == Target && !O.bFleet) continue;
			S.Units = { Id };
			Send("{\"do\":\"attack\",\"units\":[" + std::to_string(Id) + "],\"target\":" + std::to_string(Target) + "}", S);
		}
		Ring("stamp");
		Learn(1);
		if (!Go.empty()) Say("Bombers away to strike " + Hers(*E, false) + ".");
		else Say(Slow + " strikes " + Hers(*E, false) + (Soonest > 1 ? " when her aircraft are ready, in about " + std::to_string(Soonest) + " minutes." : Soonest == 1 ? " when her aircraft are ready, in about a minute." : " as soon as her aircraft are ready."), 4.5);
	}

	// ---- What is asked once ---------------------------------------------------------------------------------------------------

	void Desk::Inner::AskFirst(Question Q)
	{
		if (bEnded || bOver || !bBegun) return;
		Asking = Q;
		AskedAt = Now;
		Armed = Wanted::None;
		Left = Grip();
		Right = Grip();
		Ring("tick");
	}

	std::string Desk::Inner::AskWords() const
	{
		if (Asking == Question::AllBreak)
		{
			const std::string S = "Break off with the whole fleet? Your ships run for home and the sea is theirs.";
			return Chance <= 0.005 || Broken >= 0 ? S : S + " The staff would still give you about " + Percent(Chance) + " to win it.";
		}
		if (Asking == Question::EndChase) return "Let them go? The battle ends here and the sea is yours.";
		if (Asking == Question::Chase)
		{
			// (what there is to win by it: those too badly hit to run far)
			int Lame = 0;
			for (const Piece& P : Pieces)
				if (!P.bMine && P.Live() && P.bSeen && (P.Ships0 > 1 ? P.Str : P.Hull()) < 0.5) Lame += P.Ships;
			const std::string S = "The sea is yours. ";
			return S + (Lame > 1 ? std::to_string(Lame) + " of their ships are badly hit: chase and sink them before they get away?" : Lame == 1 ? "One of their ships is badly hit: chase and sink her before she gets away?" : "Chase them, and sink what you can before they get away?");
		}
		std::string S = bQuiet && Broken < 0 ? "Hand the battle to the staff? No shot has been fired: they settle all of it at once." : "Hand the battle to the staff? They settle the rest at once, from where it stands now.";
		const double C = Chance >= 0.0 ? Chance : bQuiet ? HeadChance : -1.0;
		if (C < 0.0) return S;
		if (C >= 0.995) return S + " They are sure to win it.";
		if (C <= 0.005) return S + " They give you no chance of winning it.";
		return S + " They give you about " + Percent(C) + " to win it.";
	}

	void Desk::Inner::Answer(bool bYes)
	{
		if (Asking == Question::None || Now - AskedAt < Guard) return;
		const Question Q = Asking;
		Asking = Question::None;
		if (!bYes)
		{
			Ring("click");
			if (Q == Question::Chase)
			{
				Speed = std::max(Speed, 2);
				Announce("THE CHASE", 2.5);
			}
			return;
		}
		Ring("stamp");
		Sent S;
		if (Q == Question::Staff || Q == Question::AllBreak) Deeds.Gave();
		if (Q == Question::Staff) Send("{\"do\":\"dice\"}", S);
		else if (Q == Question::AllBreak || AskOrder.empty()) Send(std::string("{\"do\":\"withdrawAll\",\"side\":\"") + (Me ? "def" : "att") + "\"}", S);
		else { S.Units = AskUnits; Send(AskOrder, S); }
		AskOrder.clear();
	}

	// ---- The pace ----------------------------------------------------------------------------------------------------------------

	bool Desk::Inner::Rushing() const
	{
		if (bWaiting || bOver || bEnded || !bBegun || bBeside) return false;
		return Broken >= 0 ? !bChaseHand : Calm() && !bApproachHand && (bRaidWaved || Now >= RaidUntil);
	}

	double Desk::Inner::PaceNow() const
	{
		if (!bBegun || bHeld || bOver || bEnded || Asking != Question::None) return 0.0;
		if (bWaiting)
		{
			// While he reads the card the fleets steam on behind it, far apart yet, and come softly to rest; once he gives
			// orders before the start they wait for him.
			const double Go = bCardFolded || !bQuiet ? 0.0 : (Prologue - ShownT) / 5.0;
			return Go < 0.08 ? 0.0 : std::min(1.0, Go);
		}
		// (the dark first: nobody sees ships and planes jump)
		if (bLeap && Veil > 0.95) return LeapRush;
		return Rushing() ? Rush : Speed;
	}

	void Desk::Inner::Leap()
	{
		if (AsksOfChase()) return; // (he is about to be asked whether he wants a chase at all)
		if (!Calm() && Broken < 0) { Say(bQuiet ? "They are in sight: there is no quiet to pass over." : "The guns are firing: there is no quiet to pass over."); return; }
		if (bWaiting) Begun(true);
		else Ring("tick");
		bHeld = false;
		bApproachHand = false;
		// (aircraft over a fleet now: he passes them over with it, and those that come after stop it)
		bLeapRaid = Now < RaidUntil;
		bRaidWaved = true;
		// (once a fleet has broken off all is decided: to the end of the battle, whatever happens on the way)
		bLeapEnd = Broken >= 0;
		if (bLeapEnd) BannerUntil = std::min(BannerUntil, Now);
		bLeap = true;
		bLeapPlot = bLarge;
		LeapEye = Eye;
		LeapRiding = Riding;
		Eye = View::Fleet;
		Riding = -1;
		bLarge = true;
		Large.bHis = false;
		Large.bSet = false;
	}

	void Desk::Inner::EndLeap()
	{
		if (!bLeap) return;
		bLeap = false;
		bLarge = bLeapPlot;
		if (const Piece* P = Find(LeapRiding); LeapEye == View::Film || (LeapEye == View::Ride && P && P->Live()))
		{
			Eye = LeapEye;
			Riding = LeapRiding;
			MovedAt = Now - 1.0;
		}
		// (his own view stood on water his ships have long left; one that follows a ship is with her still)
		else bArrived = Lock < 0;
		// (and whatever stopped it is shown at the battle's own pace)
		PaceAt = -99.0;
		Speed = bLeapEnd ? Speed : 1;
	}

	void Desk::Inner::SetSpeed(int To)
	{
		(Broken >= 0 ? bChaseHand : bApproachHand) = true;
		if (Broken < 0 && !bQuiet) bApproachHand = false;
		Speed = To;
		bHeld = false;
		PaceAt = Now;
		Ring("tick");
		if (!bWaiting) Learn(2);
	}

	void Desk::Inner::SlowDown(const std::string& Why)
	{
		if (Now - PaceAt >= 5.0 && Speed > 1)
		{
			Speed = 1;
			Announce(Why + "  \xC2\xB7  back to \xC3\x97" "1", 3.5);
		}
		else Announce(Why, 3.0);
	}

	void Desk::Inner::Begun(bool bToTheGuns)
	{
		if (!bWaiting) return;
		bWaiting = false;
		bHeld = false;
		bCardFolded = true;
		Ring("stamp");
		// (from his own view alone: who has gone to the film or to a ship already looks at what he chose)
		if (!bOpensOnFilm || bToTheGuns || !Calm() || bRaided || Broken >= 0 || Eye != View::Fleet) return;
		bOpening = true;
		OpenedAt = Now;
		Eye = View::Film;
		Riding = Lock = -1;
		bLarge = false;
		Left = Grip();
		Right = Grip();
	}

	void Desk::Inner::EndOpening()
	{
		if (!bOpening) return;
		bOpening = false;
		bCommand = true;
		Eye = View::Fleet;
		MovedAt = Now;
	}

	void Desk::Inner::TogglePause()
	{
		if (bWaiting) { Begun(); return; }
		bHeld = !bHeld;
		Ring("tick");
		Learn(2);
	}

	// ---- The view -------------------------------------------------------------------------------------------------------------------

	void Desk::Inner::ToFilm(bool bOn)
	{
		if (bOn == (Eye == View::Film)) return;
		Eye = bOn ? View::Film : View::Fleet;
		Riding = -1;
		if (bOn) { Lock = -1; bLarge = false; MovedAt = Now - 1.0; Learn(4); }
		Ring("click");
	}

	void Desk::Inner::ToRide(bool bOn)
	{
		if (!bOn)
		{
			if (Eye == View::Ride) Eye = View::Fleet;
			Riding = -1;
			Ring("click");
			return;
		}
		const std::vector<int> All = Trayed();
		const Piece* Kept = Find(Lock);
		int Id = !Hand.empty() ? Hand.front() : Kept && Kept->bMine && Kept->Live() ? Lock : -1;
		// (nothing in hand: the ship he follows, else his heaviest still fighting)
		for (const int A : All)
			if (Id < 0 && Find(A)->Live() && Find(A)->bSeen) Id = A;
		if (Id < 0) { Say("No ship of yours is left to ride with."); return; }
		Eye = View::Ride;
		Riding = Id;
		Lock = -1;
		bLarge = false;
		MovedAt = Now - 1.0;
		Ring("click");
	}

	void Desk::Inner::ToLock(int Id)
	{
		const Piece* P = Find(Id);
		if (!P || !P->Live()) return;
		Lock = Lock == Id ? -1 : Id;
		if (Lock >= 0 && Eye != View::Fleet) { Eye = View::Fleet; Riding = -1; }
		Ring("click");
	}

	void Desk::Inner::EscKey()
	{
		if (Left.bDrag || Right.bDrag) { Left = Grip(); Right = Grip(); }
		else if (Armed != Wanted::None) { Armed = Wanted::None; ToastUntil = Now; }
		else if (bLeap) EndLeap();
		else if (bLarge) bLarge = false;
		else if (Eye == View::Film) ToFilm(false);
		else if (Eye == View::Ride) ToRide(false);
		else if (Lock >= 0) Lock = -1;
		else if (!Hand.empty()) Hand.clear();
		else Marked = -1;
	}

	// ---- The tips -------------------------------------------------------------------------------------------------------------------

	void Desk::Inner::Learn(int Which)
	{
		if (Learnt[Which]) return;
		Learnt[Which] = true;
		NewlyLearnt.emplace_back(TipNames[Which]);
		if (Tip == Which) { Tip = -1; TipRest = Now + 1.2; }
	}

	std::string Desk::Inner::KeyOf(Kind K) const
	{
		int Number = 0;
		for (const Piece& P : Pieces)
			if (P.bMine && P.What == K && P.Heeds())
			{
				if (P.Group == 0 || (Number && P.Group != Number)) return std::string();
				Number = P.Group;
			}
		return Number ? std::to_string(Number) : std::string();
	}

	bool Desk::Inner::TipDue(int Which)
	{
		if (Learnt[Which] || TipSpent[Which] >= 2 || Now < TipAgain[Which] || bWaiting || Broken >= 0) return false;
		if (Which == TipDodge)
			return std::any_of(Pieces.begin(), Pieces.end(), [](const Piece& P) { return P.bMine && P.Heeds() && P.FishIn >= 0.0 && !P.bDodging && !P.bDodgeAsked; });
		if (Which == TipSilence) return Stealing() && !Silent() && Night.bHidden && (Tip == Which || Night.bSighted || Minutes <= 3);
		if (Which == TipOpen) return Stealing() && Silent() && Night.bSighted && Night.Metres >= 0.0 && (!Night.bHidden || Night.Metres <= OpenFrom);
		if (Which == TipSide)
		{
			if (Stealing()) return false;
			// (from the first minute: told so early they close in first and turn as the guns come into range, sim.ts callTurns; destroyers
			// alone turn their guns on him by themselves, and the order is worth nothing to them)
			if (std::none_of(Pieces.begin(), Pieces.end(), [](const Piece& P) { return P.bMine && P.Heeds() && (P.What == Kind::Battleship || P.What == Kind::Cruiser); })) return false;
			return std::any_of(Pieces.begin(), Pieces.end(), [](const Piece& P) { return P.bMine && P.Heeds() && P.What != Kind::Carrier && (P.bAsked ? P.Asked : P.Order).What != Deed::Broadside; });
		}
		// The worst hurt of the enemy's big ships that a battleship or a cruiser of his can reach. The one spoken of stays the one.
		const auto Fits = [this](const Piece& E)
		{
			if (E.bMine || !E.Heeds() || !E.bSeen || E.What == Kind::Destroyer || E.Hull() >= HurtHull) return false;
			return std::any_of(Pieces.begin(), Pieces.end(), [&E](const Piece& P)
				{ return P.bMine && P.Heeds() && (P.What == Kind::Battleship || P.What == Kind::Cruiser) && std::hypot(P.X - E.X, P.Y - E.Y) < Rule::Reach[static_cast<int>(P.What)]; });
		};
		if (const Piece* E = Tip == Which ? Find(TipFoe) : nullptr; E && Fits(*E)) return true;
		const Piece* Worst = nullptr;
		for (const Piece& E : Pieces)
			if (Fits(E) && (!Worst || E.Hull() < Worst->Hull())) Worst = &E;
		TipFoe = Worst ? Worst->Id : -1;
		return Worst != nullptr;
	}

	void Desk::Inner::KeepTips()
	{
		if (bEnded || bOver || !bBegun || Eye != View::Fleet) { Tip = -1; return; }
		if (bAdmiral)
		{
			if (Tip >= 0 && Now - TipAt > 30.0) { ++TipSpent[Tip]; TipAgain[Tip] = Now + 40.0; Tip = -1; }
			// The most pressing first; torpedoes break in on whatever stands there and wait for nothing.
			int Want = -1;
			for (const int Which : { TipDodge, TipOpen, TipSilence, TipFocus, TipSide })
				if (Want < 0 && TipDue(Which)) Want = Which;
			if (Want != TipDodge && Tip >= 0 && TipDue(Tip)) Want = Tip;
			if (Want == Tip || (Want >= 0 && Want != TipDodge && Now < TipRest)) return;
			Tip = Want;
			TipAt = Now;
			return;
		}
		// One at a time, and none stands for ever: after half a minute it gives way, and comes again later.
		if (Tip >= 0 && Now - TipAt > 30.0) { TipRest = Now + 40.0; Tip = -1; }
		if (Tip >= 0 || Now < TipRest) return;
		for (int I = 0; I < 5; ++I)
			if (!Learnt[I] && (I < 2 || !bWaiting) && (I < 3 || !bQuiet))
			{
				Tip = I;
				TipAt = Now;
				return;
			}
	}

	std::string Desk::Inner::TipWords() const
	{
		switch (Tip)
		{
		case 0: return "Click one of your ships to pick her. Drag a box to pick several.";
		case 1: return Hand.empty() ? "Pick a ship, then right-click an enemy to engage it, or the sea to steer there." : "Now right-click an enemy ship to engage it, or the sea to steer there.";
		case 2: return "Space stops and starts the battle. - and + change how fast it runs.";
		case 3: return "O opens the plot: the whole battle from above. Orders work there too.";
		case 4: return "C watches the battle as a film. C again brings you back.";
		case TipSide:
		{
			const bool bGuns = std::any_of(Hand.begin(), Hand.end(), [this](int Id) { const Piece* P = Find(Id); return P && P->What != Kind::Carrier; });
			if (bQuiet) return std::string(bGuns ? "Press B: your ships close in and turn" : "Press B: your fleet closes in and turns") + " side-on as the guns come into range, so that every gun can fire.";
			return std::string(bGuns ? "Press B: your ships turn" : "Press B: your fleet turns") + " side-on to the enemy, so that every gun can fire.";
		}
		case TipFocus:
		{
			const Piece* E = Find(TipFoe);
			return E ? Hers(*E, true) + " is badly hurt. Press F: every big gun in reach fires on her, and she is out of the fight sooner." : std::string();
		}
		case TipSilence: return "Press Z: your ships hold their fire. Dark and silent they are hard to see: come close, then hit first.";
		case TipOpen: return Night.bHidden ? "They have not seen you and are close enough to hit hard. Press Z: open fire first!" : "They have seen you. Press Z: open fire before they do!";
		case TipDodge: return "Press T: the ships in danger turn away at full speed. They fire less until the torpedoes are past, then go on as before.";
		default: return std::string();
		}
	}

	// ---- The plots -------------------------------------------------------------------------------------------------------------------

	void Desk::Inner::BoardToPlot(const Chart& C, double X, double Y, double& Px, double& Py) const
	{
		const double K = std::min(C.At.W, C.At.H) / std::max(1.0, C.Span);
		Px = C.At.X + C.At.W / 2.0 + (X - C.X) * K;
		Py = C.At.Y + C.At.H / 2.0 - (Y - C.Y) * K;
	}

	void Desk::Inner::PlotToBoard(const Chart& C, double Px, double Py, double& X, double& Y) const
	{
		const double K = std::max(1e-9, std::min(C.At.W, C.At.H) / std::max(1.0, C.Span));
		X = C.X + (Px - C.At.X - C.At.W / 2.0) / K;
		Y = C.Y - (Py - C.At.Y - C.At.H / 2.0) / K;
	}

	/** Each plot keeps both fleets inside it, moving no faster than an eye likes, till he sets the large one himself. */
	void Desk::Inner::FitCharts(double Seconds)
	{
		double L = std::numeric_limits<double>::infinity(), B = L, R = -L, Top = -L;
		for (const Piece& P : Pieces)
			if (P.Live() && P.bSeen)
			{
				L = std::min(L, P.PlaceX());
				R = std::max(R, P.PlaceX());
				B = std::min(B, P.PlaceY());
				Top = std::max(Top, P.PlaceY());
			}
		if (!std::isfinite(L)) return;
		for (Chart* C : { &Small, &Large })
		{
			if (C->bHis || C->At.W < 1.0 || C->At.H < 1.0) continue;
			const double Short = std::min(C->At.W, C->At.H);
			const double Want = std::clamp(std::max((R - L) * Short / C->At.W, (Top - B) * Short / C->At.H) * 1.16 + 900.0, 6000.0, FieldSize * 1.1);
			const double Cx = (L + R) / 2.0, Cy = (B + Top) / 2.0;
			const double K = C->bSet ? 1.0 - std::exp(-std::clamp(Seconds, 0.0, 1.0) * 1.2) : 1.0;
			// (it opens up at once for a ship about to leave it, and closes in only when there is a good deal of room)
			if (!C->bSet || Want > C->Span || Want < C->Span * 0.86) C->Span += (Want - C->Span) * K;
			C->X += (Cx - C->X) * K;
			C->Y += (Cy - C->Y) * K;
			C->bSet = true;
		}
	}

	// ---- The picture ---------------------------------------------------------------------------------------------------------------

	void Desk::Inner::Project()
	{
		for (Piece& P : Pieces)
		{
			P.bAhead = P.bOn = P.bTail = false;
			if (!P.bShown || !Through.OnScreen) continue;
			double U0 = 0.0, V0 = 0.0, D = 0.0;
			if (!Through.OnScreen(P.SX, P.SY, 0.0, U0, V0, D) || !std::isfinite(U0) || !std::isfinite(V0)) continue;
			P.bAhead = true;
			P.U = U0;
			P.V = V0;
			P.Deep = D;
			P.bOn = U0 > -0.01 && U0 < 1.01 && V0 > -0.02 && V0 < 1.02;
			P.TopU = U0;
			P.TopV = V0;
			P.BowU = P.EndU = U0;
			P.BowV = P.EndV = V0;
			double U1 = 0.0, V1 = 0.0;
			if (Through.OnScreen(P.SX, P.SY, P.Big() ? 42.0 : 28.0, U1, V1, D) && std::isfinite(U1 + V1)) { P.TopU = U1; P.TopV = V1; }
			const double S = std::sin(P.SFace * Circle / 360.0), C = std::cos(P.SFace * Circle / 360.0), Half = P.SLong / 2.0;
			if (Through.OnScreen(P.SX + S * Half, P.SY + C * Half, 0.0, U1, V1, D) && std::isfinite(U1 + V1)) { P.BowU = U1; P.BowV = V1; }
			const double Back = Half + (P.Ships > 1 ? 3.0 * Rule::Long[static_cast<int>(P.What)] * (P.Ships - 1) : 0.0);
			if (Through.OnScreen(P.SX - S * Back, P.SY - C * Back, 0.0, U1, V1, D) && std::isfinite(U1 + V1)) { P.EndU = U1; P.EndV = V1; P.bTail = true; }
			P.bFar = P.Deep > (P.bFar ? 5600.0 : 6200.0);
		}
	}

	Found Desk::Inner::At(double X, double Y) const
	{
		Found F;
		if (!std::isfinite(X) || !std::isfinite(Y)) return F;
		for (size_t I = Page.Spots.size(); I-- > 0;)
		{
			const Spot& S = Page.Spots[I];
			if (X < S.X / Grow || Y < S.Y / Grow || X > (S.X + S.W) / Grow || Y > (S.Y + S.H) / Grow) continue;
			F.What = Under::Button;
			F.Button = Book.Text(S.Name);
			F.bOff = S.bOff;
			return F;
		}
		// A card that must be answered leaves nothing else to click.
		if (bEnded || Asking != Question::None) { F.What = Under::Plate; return F; }
		for (const bool bBig : { true, false })
		{
			const Chart& C = bBig ? Large : Small;
			if ((bBig ? !bLarge : bFolded || bLarge) || !C.At.Has(X, Y) || Shown < 0.3) continue;
			F.What = Under::Plot;
			F.bPlot = true;
			F.bBoard = true;
			PlotToBoard(C, X, Y, F.X, F.Y);
			double Best = bBig ? 15.0 : 9.0;
			for (const Painted& M : Marks)
			{
				if (!M.bPlot) continue;
				const Piece* P = Armed != Wanted::None ? Find(M.Piece) : nullptr;
				// (he is to name an enemy: one beside his own ship is the one he means)
				const double D = (P && P->bMine ? 6.0 : 0.0) + std::hypot(X - M.At.X - M.At.W / 2.0, Y - M.At.Y - M.At.H / 2.0) - (bBig ? M.At.W * 0.3 : 0.0);
				if (D < Best) { Best = D; F.What = Under::Ship; F.Piece = M.Piece; }
			}
			return F;
		}
		if (Through.SeaUnder && W > 0.0 && H > 0.0) F.bBoard = Through.SeaUnder(X / W, Y / H, F.X, F.Y) && std::isfinite(F.X) && std::isfinite(F.Y);
		if (StillOver(X, Y)) { F.What = Under::Ship; F.Piece = Over.Piece; F.bFleet = Over.bFleet; return F; }
		// While he is to name an enemy (STRIKE, FIRE) his own ships are looked through: the enemy on the horizon stands
		// behind them, and behind their names. Only where no enemy is there is it his own ship after all.
		for (const bool bFoes : { true, false })
		{
			if (bFoes && Armed == Wanted::None) continue;
			for (size_t I = Marks.size(); I-- > 0;)
			{
				if (Marks[I].bPlot || !Marks[I].At.Has(X, Y)) continue;
				if (const Piece* P = Find(Marks[I].Piece); bFoes && !Marks[I].bCard && P && P->bMine) continue;
				F.What = Under::Ship;
				F.Piece = Marks[I].Piece;
				F.bCard = Marks[I].bCard;
				F.bFleet = Marks[I].bFleet;
				return F;
			}
			for (const Zone& Z : Plates)
				if (Z.Has(X, Y)) { F.What = Under::Plate; return F; }
			if (HullAt(X, Y, bFoes, F.Piece)) { F.What = Under::Ship; return F; }
		}
		if (F.bBoard) F.What = Under::Sea;
		return F;
	}

	bool Desk::Inner::StillOver(double X, double Y) const
	{
		// A name grows as she is pointed at and may slide aside for its neighbours, out from under a pointer at rest. Were
		// she let go then, the names of two ships side by side would change places without end: she stays the one he points
		// at till he moves, or till she herself has gone from there.
		if (Over.What != Under::Ship || Over.bCard || Over.bPlot || std::hypot(X - RestX, Y - RestY) > 2.0) return false;
		const Piece* P = Find(Over.Piece);
		if (!P || !P->bShown || P->State == Being::Gone || (P->bMine && Armed != Wanted::None)) return false;
		for (const Zone& Z : Plates)
			if (Z.Has(X, Y)) return false;
		bool bNear = false;
		for (const Painted& M : Marks)
		{
			if (M.bCard && M.At.Has(X, Y)) return false;
			bNear = bNear || (!M.bCard && !M.bPlot && M.Piece == P->Id && Zone{ M.At.X - 40.0, M.At.Y - 40.0, M.At.W + 80.0, M.At.H + 80.0 }.Has(X, Y));
		}
		return bNear;
	}

	bool Desk::Inner::HullAt(double X, double Y, bool bFoes, int& Id) const
	{
		// Her hull: from her bow to her column's last ship, from the water to her masthead.
		double Best = 12.0;
		bool bAny = false;
		for (const Piece& P : Pieces)
		{
			if (!P.bShown || !P.bAhead || !P.bSeen || P.State == Being::Gone || (bFoes && P.bMine)) continue;
			const double Bx = P.BowU * W, By = P.BowV * H, Ex = P.EndU * W, Ey = P.EndV * H, Rise = std::max(0.0, (P.V - P.TopV) * H);
			double D = Off(X, Y, Bx, By, Ex, Ey);
			if (X > std::min(Bx, Ex) - 3.0 && X < std::max(Bx, Ex) + 3.0 && Y < std::max(By, Ey) + 3.0 && Y > std::min(By, Ey) - Rise) D = std::min(D, 1.0 + 4.0 * D / (D + Rise + 1.0));
			// (two in one place: the nearer to the eye)
			D += std::min(4.0, P.Deep / 6000.0);
			if (D < Best) { Best = D; bAny = true; Id = P.Id; }
		}
		return bAny;
	}

	int Desk::Inner::MinutesTo(const Piece& P, const Piece& E, double& M) const
	{
		const double Dx = E.PlaceX() - P.PlaceX(), Dy = E.PlaceY() - P.PlaceY();
		M = std::hypot(Dx, Dy);
		const int K = static_cast<int>(P.What);
		const double Gap = M - Rule::Reach[K];
		if (Gap <= 0.0) return 0;
		const int G = P.GaitAsked >= 0 ? P.GaitAsked : P.Gait;
		const double Hers0 = (std::sin(E.Heading() * Circle / 360.0) * Dx + std::cos(E.Heading() * Circle / 360.0) * Dy) / std::max(1.0, M) * E.Way;
		const double Closing = Rule::Speed[K] * Rule::Gait[std::clamp(G, 0, 2)] - Hers0;
		if (Closing < 1.0) return -1;
		return std::max(1, static_cast<int>(std::lround(Gap / Closing / 60.0)));
	}

	std::string Desk::Inner::Doing(const Piece& P) const
	{
		if (P.State == Being::Gone) return "lost";
		if (P.State == Being::Withdrawn) return "out of the fight";
		if (P.State == Being::Routing) return "breaking off";
		if (P.bDodging || P.bDodgeAsked) return "turning away from torpedoes";
		const Told& O = P.bAsked ? P.Asked : P.Order;
		const Piece* E = O.What == Deed::Attack ? Find(O.Target) : nullptr;
		switch (O.What)
		{
		case Deed::Broadside: return bQuiet ? "closing in, then side-on" : "side-on to the enemy";
		case Deed::Move: return "steering";
		case Deed::Attack: return !E ? "engaging" : P.What == Kind::Carrier ? "striking " + Hers(*E, false) : (O.bFleet ? (bAdmiral ? "firing on " : "main effort: ") : "engaging ") + Hers(*E, false);
		case Deed::Hold: return bAdmiral ? "holding her place" : "holding";
		case Deed::Leave: return "breaking off";
		case Deed::Rescue: return "picking up survivors";
		default: break;
		}
		const Piece* F = P.bSilent ? nullptr : Find(P.Foe);
		return F ? "firing on " + Hers(*F, false) : P.bSilent ? "closing in, guns silent" : "with the fleet";
	}

	std::string Desk::Inner::HoverWords(const Found& F) const
	{
		if (F.What == Under::Button)
		{
			const std::string& B = F.Button;
			if (B == "rope")
			{
				const std::string Them = Sides[1].Adj.empty() ? std::string("the enemy's fleet") : "the " + Sides[1].Adj + " fleet";
				if (Broken == 0) return "Your fleet has had enough, and is breaking off";
				if (Broken == 1) return "They have had enough: " + Them + " has broken off";
				if (Near[0] < 0.005 && Near[1] < 0.005) return "A fleet that is hurt enough breaks off, and the sea is the other's. Nobody is hurt yet";
				return "Hurt enough to break off: your fleet " + Percent(Near[0]) + " of the way, " + Them + " " + Percent(Near[1]);
			}
			if (B == "broadside") return "Broadside: turn side-on to the enemy, so that every gun can fire";
			if (B == "evade") return "Turn away from the torpedoes at full speed. She fires less while she turns";
			if (B == "hold") return bAdmiral ? "Hold: keep their place, side-on to the enemy, and go on firing" : "Hold: stop where they are and keep firing";
			if (B == "breakoff") return "Break off: the ships in hand leave the fight for home";
			if (B == "allbreak") return Chasing() ? "End the chase: the sea is yours" : "Break off with the whole fleet: the sea is theirs. Asks first";
			if (B == "full") return "Full speed, and back to cruising";
			if (B == "main") return bAdmiral ? "All fire on: every battleship and cruiser in reach fires on one enemy" : "Main effort: the whole fleet goes for one enemy";
			if (B == "strike") return "Say which enemy the carrier's bombers go for. They fly by themselves whenever they are ready";
			if (B == "lock") return "Lock on: the view follows her";
			if (B == "ride") return "Ride with her, close by her side";
			if (B == "film") return "Watch it as a film. C or Esc brings you back";
			if (B == "holdfire") return Silent() ? "Open fire: the first salvos hit an enemy who is not ready" : "Hold fire: dark and silent ships are hard to see. They open fire at " + Far(Night.Point) + ", or as soon as the enemy fires";
			if (B == "star") return Night.StarIn > 0 ? "The next star shell is ready in " + std::to_string(Night.StarIn) + " seconds" : !Night.bInReach ? "No enemy is near enough yet: star shell reaches " + Far(Night.StarReach) : std::string("Star shell: a bright light over the nearest enemy, so that every gun can aim. It shows him you are here");
			if (B == "nextmoment" && Broken >= 0 && !bLeap) return "Straight to the end of the battle (N)";
			if (B == "nextmoment" && Night.bOn && !bLeap) return "Straight to the first sight of them (N)";
			if (B == "nextmoment") return bLeap ? "Stop here" : "Straight to the first gun, or to the next aircraft (N)";
			if (B == "staff") return "Hand it to the staff: they settle the rest at once. Asks first";
			if (B == "plot") return "The plot, large: the whole battle from above";
			if (B == "fold") return bFolded ? "Open the small plot" : "Fold the small plot away";
			if (B == "pause") return bHeld ? "Go on" : "Pause";
			if (B.compare(0, 6, "group:") == 0 && B.size() == 7)
			{
				const int K = std::clamp(B[6] - '0', 0, 3);
				double Worst = 2.0;
				for (const Piece& P : Pieces)
					if (P.bMine && P.Live() && static_cast<int>(P.What) == K) Worst = std::min(Worst, P.Hull());
				const std::string Who = KindWord(static_cast<Kind>(K), CountOf(true, static_cast<Kind>(K), false) != 1);
				if (Worst > 1.5) return "Your " + Who + (Who.back() == 's' ? " are lost" : " is lost");
				if (Who.back() != 's') return "Your " + Who + ": hull " + Percent(Worst) + (TrayOpen == K ? ". Click: put her card away" : ". Click: pick her");
				return "Your " + Who + ": " + std::to_string(CountOf(true, static_cast<Kind>(K), true)) + " of " + std::to_string(CountOf(true, static_cast<Kind>(K), false)) + " left, the worst hull " + Percent(Worst)
					+ (TrayOpen == K ? ". Click: put their cards away" : ". Click: pick them all, and see each");
			}
			if (B.compare(0, 5, "news:") == 0) return "Click to look there";
			if (B.compare(0, 5, "look:") == 0) return "Click to look there";
			return std::string();
		}
		if (F.What != Under::Ship) return std::string();
		const Piece* P = Find(F.Piece);
		if (!P) return std::string();
		const std::string Hull0 = P->Live() ? "hull " + Percent(P->Ships0 > 1 ? P->Str : P->Hull()) : std::string();
		const char* const Dot = "  \xC2\xB7  ";
		if (P->bMine)
		{
			std::string S = "Your " + P->Called + Dot + Doing(*P);
			if (!Hull0.empty()) S += Dot + Hull0;
			if (P->SaysTurrets()) S += Dot + (P->TurretsOut < P->Turrets ? std::to_string(P->Turrets - P->TurretsOut) + " of " + std::to_string(P->Turrets) + " gun turrets left" : std::string("no gun turret left"));
			if (const int Guns = GunsOf(*P); Guns > 0 && !(P->SaysTurrets() && P->TurretsOut == P->Turrets)) S += Dot + std::string(Guns == 3 ? "all guns can fire" : Guns == 2 ? "most guns can fire" : "few guns can fire");
			if (P->bStrike && P->Heeds())
			{
				const int In0 = static_cast<int>(std::ceil(P->StrikeIn / 60.0));
				S += Dot + (!P->StrikeWhy.empty() ? P->StrikeWhy : P->bStrikeReady ? std::string("bombers ready") : In0 > 1 ? "bombers ready in " + std::to_string(In0) + " minutes" : std::string("bombers ready in a minute"));
			}
			return S;
		}
		const std::string Her = "enemy " + P->Called;
		if (!P->Live()) return "Enemy " + P->Called + Dot + "out of the fight";
		const std::vector<int> Us = Heeding(Hand);
		const Piece* Lead = nullptr;
		double Metres0 = 0.0;
		int Mins = -1;
		// (of those in hand, the one whose guns are there first)
		for (const int Id : Us)
		{
			double M = 0.0;
			const Piece* A = Find(Id);
			const int In0 = MinutesTo(*A, *P, M);
			if (A->What == Kind::Carrier && Us.size() > 1) continue;
			if (!Lead || (In0 >= 0 && (Mins < 0 || In0 < Mins)) || (In0 == Mins && M < Metres0)) { Lead = A; Mins = In0; Metres0 = M; }
		}
		if (Armed == Wanted::Main) return (bAdmiral ? "ALL FIRE ON: every big gun in reach at " : "MAIN EFFORT: the whole fleet at ") + Her;
		if (Armed == Wanted::Strike || (Lead && Lead->What == Kind::Carrier))
		{
			std::string S = "STRIKE: " + Her;
			if (Lead) S += ", " + Far(Metres0);
			if (Lead && Lead->bStrike)
			{
				const int In0 = static_cast<int>(std::ceil(Lead->StrikeIn / 60.0));
				S += Lead->bStrikeReady ? ", bombers ready" : In0 > 1 ? ", bombers ready in " + std::to_string(In0) + " minutes" : ", bombers ready in a minute";
			}
			return S;
		}
		if (!Lead) return "Enemy " + P->Called + Dot + Hull0 + (P->State == Being::Routing ? std::string(Dot) + "breaking off" : std::string());
		std::string S = "ENGAGE: " + Her + ", " + Far(Metres0);
		if (Mins == 0) S += ", in range";
		else if (Mins < 0) S += ", out of range and drawing away";
		else S += Mins == 1 ? ", out of range for about a minute" : ", out of range for about " + std::to_string(Mins) + " minutes";
		return S;
	}

	// ---- His hands -----------------------------------------------------------------------------------------------------------------

	bool Desk::Inner::Press(const std::string& B)
	{
		if (B == "continue")
		{
			if (!bEnded || Now - EndedAt < Guard) return false;
			bClosed = true;
			Ring("click");
			return true;
		}
		if (bEnded) return false;
		if (Asking != Question::None)
		{
			if (B != "yes" && B != "no") return false;
			Answer(B == "yes");
			return true;
		}
		if (B == "yes" || B == "no") return false;
		if (bOpening)
		{
			// (the film itself is what he wants: it goes on as the ordinary one)
			if (B == "film") { bOpening = false; MovedAt = Now - 1.0; Learn(4); Ring("click"); return true; }
			EndOpening();
			if (B == "back") { Ring("click"); return true; }
		}
		const auto Tail = [&B](const char* Head, int& V)
		{
			const size_t N = std::char_traits<char>::length(Head);
			if (B.compare(0, N, Head) != 0 || B.size() == N || B.size() > N + 6) return false;
			for (size_t I = N; I < B.size(); ++I)
				if (B[I] < '0' || B[I] > '9') return false;
			V = std::atoi(B.c_str() + N);
			return true;
		};
		int V = 0;
		if (B == "nextmoment")
		{
			if (!bBegun || bOver) return false;
			if (bLeap) EndLeap();
			else Leap();
			return true;
		}
		// (any other word of his ends it, and is done)
		EndLeap();
		if (B == "begin") { if (!bWaiting) return false; Begun(); return true; }
		if (B == "pause") { if (!bBegun || bOver) return false; TogglePause(); return true; }
		if (Tail("speed:", V)) { if (V != 1 && V != 2 && V != 4) return false; SetSpeed(V); return true; }
		if (B == "faster")
		{
			if (bWaiting) return true;
			if (bHeld) { bHeld = false; PaceAt = Now; Ring("tick"); Learn(2); }
			else if (Rushing()) Say("\xC3\x97" "8 is the fastest.", 1.8);
			else if (Speed < 4) SetSpeed(Speed * 2);
			else if (Calm() || Broken >= 0) { (Broken >= 0 ? bChaseHand : bApproachHand) = false; bRaidWaved = true; PaceAt = Now; Ring("tick"); }
			else Say("\xC3\x97" "4 is the fastest while the guns fire.", 1.8);
			return true;
		}
		if (B == "slower")
		{
			if (bWaiting || bHeld) return true;
			if (Rushing()) SetSpeed(4);
			else if (Speed > 1) SetSpeed(Speed / 2);
			else Say("\xC3\x97" "1 is the slowest. Space stops the battle.", 1.8);
			return true;
		}
		if (B == "film") { ToFilm(Eye != View::Film); return true; }
		if (B == "ride") { ToRide(Eye != View::Ride); return true; }
		if (B == "low")
		{
			if (Eye == View::Film) ToFilm(false);
			else if (Eye == View::Ride) ToRide(false);
			else Ring("click");
			bLarge = false;
			bLow = true;
			return true;
		}
		if (B == "back") { if (Eye == View::Film) ToFilm(false); else if (Eye == View::Ride) ToRide(false); else return false; return true; }
		if (B == "plot") { bLarge = !bLarge; Large.bHis = false; Large.bSet = false; if (bLarge) Learn(3); Ring("click"); return true; }
		if (B == "fold") { bFolded = !bFolded; Ring("click"); return true; }
		if (B == "tray:more") { TrayFrom += std::max(1, TrayFits - 1); Ring("click"); return true; }
		if (B == "tray:less") { TrayFrom = std::max(0, TrayFrom - std::max(1, TrayFits - 1)); Ring("click"); return true; }
		if (B == "tip")
		{
			if (Tip < 0) return false;
			Learn(Tip);
			Ring("click");
			return true;
		}
		if (Tail("news:", V))
		{
			if (V < 0 || V >= static_cast<int>(Said.size()) || !Said[static_cast<size_t>(V)].bPlace) return false;
			LookAt(Said[static_cast<size_t>(V)].X, Said[static_cast<size_t>(V)].Y);
			Ring("click");
			return true;
		}
		if (Tail("look:", V))
		{
			const Piece* P = Find(V);
			if (!P) return false;
			LookAt(P->PlaceX(), P->PlaceY());
			Ring("click");
			return true;
		}
		if (Tail("group:", V)) { if (V < 0 || V > 3 || !Crowded() || !CountOf(true, static_cast<Kind>(V), false)) return false; TakeKind(V, false); return true; }
		if (Tail("pick:", V)) { if (!Find(V) || !Find(V)->bMine) return false; Pick(V, false); return true; }
		if (B == "next") { Next(1); return true; }
		if (B == "prev") { Next(-1); return true; }
		if (B == "clear") { Hand.clear(); Marked = -1; Armed = Wanted::None; return true; }
		if (B == "lock")
		{
			const int Id = Lock >= 0 ? Lock : !Hand.empty() ? Hand.front() : Foe();
			if (Id < 0) { Say("Pick a ship first, then J follows her."); return true; }
			ToLock(Id);
			return true;
		}
		if (!bBegun || bOver) return false;
		if (B == "hold") { HoldThem(Deed::Hold); return true; }
		if (B == "broadside" || B == "evade")
		{
			if (!bAdmiral) return false;
			if (B == "evade") Dodge(); else SideOn();
			return true;
		}
		if (B == "holdfire" || B == "star")
		{
			if (!Night.bOn) return false;
			if (B == "star") StarShell(); else HoldFire();
			return true;
		}
		if (B == "breakoff") { HoldThem(Deed::Leave); return true; }
		if (B == "allbreak")
		{
			if (Broken == 0) { Say("Your fleet is already breaking off."); return true; }
			AskOrder.clear();
			AskFirst(Chasing() ? Question::EndChase : Question::AllBreak);
			return true;
		}
		if (B == "staff") { AskFirst(Question::Staff); return true; }
		if (B == "full") { ToggleFull(); return true; }
		if (B == "main")
		{
			// (while the line over the tray says who is badly hurt, F is for her: not for the one he marked a while ago)
			const int At0 = FoeAtPointer();
			MainEffort(At0 >= 0 ? At0 : Tip == TipFocus ? TipFoe : Marked);
			return true;
		}
		if (B == "strike") { Strike(Foe()); return true; }
		if (B == "engage") { if (Marked < 0) return false; Engage(Marked); return true; }
		return false;
	}

	bool Desk::Inner::Key(const std::string& Name, bool bDown, bool bShift, bool bChord, bool bRepeat)
	{
		bHandled = bHandled || bDown;
		struct Bind { const char* Key; const char* Button; };
		static const Bind Binds[] = { { "Space", "pause" }, { "Minus", "slower" }, { "Plus", "faster" }, { "H", "hold" }, { "R", "breakoff" }, { "L", "allbreak" }, { "G", "full" },
			{ "N", "nextmoment" }, { "F", "main" }, { "K", "strike" }, { "J", "lock" }, { "V", "ride" }, { "I", "low" }, { "O", "plot" }, { "M", "fold" }, { "C", "film" }, { "Tab", "next" } };
		const bool bDigit = Name.size() == 1 && Name[0] >= '1' && Name[0] <= '9';
		const char* Button = nullptr;
		for (const Bind& B : Binds)
			if (Name == B.Key) Button = B.Button;
		// (only where the rules have them: else B and T are nobody's)
		if (bAdmiral && Name == "B") Button = "broadside";
		if (bAdmiral && Name == "T") Button = "evade";
		// (and Z and X only by night)
		if (Night.bOn && Name == "Z") Button = "holdfire";
		if (Night.bOn && Name == "X") Button = "star";
		// (0 is the whole army on land and every fighter in the air: here it lets go of the ships picked, so that an order goes
		// to the whole fleet, and says which those are; all of them sent at one enemy would lose most battles)
		const bool bWhole = Name == "0";
		const bool bHis = Button || bDigit || bWhole || Name == "Esc" || Name == "Enter";
		if (bChord && !bDigit) return false;
		if (!bDown) return bHis;
		if (bOpening && !bEnded && Asking == Question::None)
		{
			// Any key ends the film; the ones that say no more than "go on" are spent on it. (Not the second tap of the Space that
			// began it.)
			const bool bGoOn = Name == "Space" || Name == "Enter" || Name == "Esc";
			if (bRepeat || (bGoOn && Now - OpenedAt < OpeningDeaf)) return true;
			if (Name != "C") EndOpening();
			if (bGoOn) { Ring("click"); return true; }
		}
		if (bEnded)
		{
			if (Name == "Enter" && !bRepeat) Press("continue");
			return bHis;
		}
		if (Asking != Question::None)
		{
			const bool bChase = Asking == Question::Chase;
			if (!bRepeat && (Name == "Esc" || Name == (bChase ? "P" : "N"))) Answer(false);
			else if (!bRepeat && Name == (bChase ? "L" : "Y")) Answer(true);
			return bHis || Name == "Y" || Name == "N" || Name == "P";
		}
		if (!bHis) return false;
		if (bRepeat && Name != "Tab") return true;
		if (Name == "Enter") return false;
		if (Name == "Esc") { EscKey(); return true; }
		if (Name == "Tab") { Next(bShift ? -1 : 1); return true; }
		if (bWhole)
		{
			Hand.clear();
			Marked = -1;
			Say(bAdmiral ? "The whole fleet at once: F fires every big gun on one enemy, B turns it side-on, L breaks off."
				: "The whole fleet at once: F sends it at one enemy, L breaks off.", 6.0);
			return true;
		}
		if (bDigit)
		{
			const size_t D = static_cast<size_t>(Name[0] - '0');
			if (bChord)
			{
				const std::vector<int> Us = Heeding(Hand);
				if (Us.empty()) { Say("Pick the ships first, then tie them as group " + Name + "."); return true; }
				Groups[D] = Us;
				for (Piece& P : Pieces)
				{
					if (P.Group == static_cast<int>(D)) P.Group = 0;
					if (InHand(P.Id)) P.Group = static_cast<int>(D);
				}
				Ring("stamp");
				Say("Group " + Name + " tied: press " + Name + " to pick them again.");
				return true;
			}
			const std::vector<int> Us = Heeding(Groups[D]);
			if (Us.empty())
			{
				Say(Groups[D].empty() ? "Group " + Name + " is empty. Command or Control with " + Name + " ties the ships in hand." : "No ship of group " + Name + " answers any more.");
				return true;
			}
			const bool bTwice = LastDigit == static_cast<int>(D) && Now - LastDigitAt < 0.6;
			LastDigit = static_cast<int>(D);
			LastDigitAt = Now;
			Gather(Us, bShift);
			// (the number of a kind brings out its ships' own cards too)
			for (int K = 0; K < 4 && !bShift; ++K)
				if (KeyOf(static_cast<Kind>(K)) == Name && TrayOpen != K) { TrayOpen = K; TrayFrom = 0; }
			if (bTwice) LookAtThem(Us);
			return true;
		}
		Press(Button);
		return true;
	}

	bool Desk::Inner::Down(int Button, double X, double Y, bool bShift, bool bChord, bool bTwice)
	{
		if (Button != 0 && Button != 1) return false;
		if (!std::isfinite(X) || !std::isfinite(Y)) return true;
		if (bOpening)
		{
			// (the click is spent on the film; the second half of a double click on BEGIN is not meant for it)
			if (Now - OpenedAt >= OpeningDeaf) { EndOpening(); Ring("click"); }
			return true;
		}
		Mx = X = std::clamp(X, -W, 2.0 * W);
		My = Y = std::clamp(Y, -H, 2.0 * H);
		bPointer = true;
		MovedAt = Now;
		bHandled = true;
		if (Aside.Away() > 0.5)
		{
			// (the row "stepback": nothing he could have meant is to be seen, so the click only brings his desk back)
			Left = Right = Grip();
			return true;
		}
		Grip& G = Button == 0 ? Left : Right;
		G = Grip();
		G.bDown = true;
		G.bShift = bShift;
		G.bChord = bChord;
		G.bTwice = bTwice;
		G.X0 = X;
		G.Y0 = Y;
		G.On = At(X, Y);
		G.bPlot = G.On.bPlot;
		// (the other hand's drag is given up: one thing at a time)
		if (Button == 0) Right = Grip(); else Left = Grip();
		return true;
	}

	void Desk::Inner::Move(double X, double Y)
	{
		if (!std::isfinite(X) || !std::isfinite(Y)) return;
		// (a drag may leave the window: no farther than its own size)
		X = std::clamp(X, -W, 2.0 * W);
		Y = std::clamp(Y, -H, 2.0 * H);
		if (std::hypot(X - Mx, Y - My) > 1.5) { MovedAt = Now; bHandled = true; }
		Mx = X;
		My = Y;
		bPointer = true;
		for (Grip* G : { &Left, &Right })
			if (G->bDown && !G->bDrag && std::hypot(X - G->X0, Y - G->Y0) > DragFrom)
			{
				const Under O = G->On.What;
				// A box begins anywhere on the sea or the plot, on a ship too; a line only where there is sea under both its ends.
				G->bDrag = !G->bTwice && !G->On.bCard && (O == Under::Sea || O == Under::Plot || O == Under::Ship || (G == &Left && O == Under::Nothing));
				if (G == &Right && !G->On.bBoard) G->bDrag = false;
			}
	}

	bool Desk::Inner::Up(int Button, double X, double Y)
	{
		if (Button != 0 && Button != 1) return false;
		Move(X, Y);
		Grip& Mine = Button == 0 ? Left : Right;
		const Grip G = Mine;
		Mine = Grip();
		if (!G.bDown) return true;
		const Found On = At(X, Y);
		if (G.On.What == Under::Button)
		{
			// (a button is pressed where he lets go of it; a right click presses nothing)
			if (Button == 0 && On.What == Under::Button && On.Button == G.On.Button && !On.bOff)
			{
				const std::string Name = On.Button;
				if (Name.compare(0, 5, "pick:") == 0) Pick(std::atoi(Name.c_str() + 5), G.bShift || G.bChord);
				else if (Name.compare(0, 6, "group:") == 0 && (G.bShift || G.bChord)) TakeKind(std::atoi(Name.c_str() + 6), true);
				else Press(Name);
			}
			return true;
		}
		if (bEnded || Asking != Question::None) return true;
		if (G.bDrag && Button == 0)
		{
			Gather(InBox(G, X, Y), G.bShift || G.bChord);
			return true;
		}
		if (G.bDrag)
		{
			if (On.bBoard && On.bPlot == G.bPlot) Form(G.On.X, G.On.Y, On.X, On.Y);
			return true;
		}
		if (G.bTwice) return true;
		const Found& F = G.On;
		const Piece* P = F.What == Under::Ship ? Find(F.Piece) : nullptr;
		if (P && !P->bMine && Armed != Wanted::None)
		{
			const int Id = P->Id;
			if (Armed == Wanted::Strike) Strike(Id); else MainEffort(Id);
			return true;
		}
		if (Button == 0)
		{
			if (P && P->bMine) Pick(P->Id, G.bShift || G.bChord);
			else if (P) MarkFoe(P->Id);
			else if (F.What == Under::Plate) return true;
			else if (F.bPlot && !bLarge) { LookAt(F.X, F.Y); Learn(3); Ring("click"); }
			else if (Armed != Wanted::None) { Armed = Wanted::None; ToastUntil = Now; }
			else if (!G.bShift && !G.bChord) { Hand.clear(); Marked = -1; }
			return true;
		}
		if (P && !P->bMine) Engage(P->Id);
		else if (F.bCard || F.What == Under::Plate) return true;
		else if (F.bBoard) Steer(F.X, F.Y);
		else if (!Hand.empty()) Say("Right-click on the sea to steer there, or on an enemy ship to engage it.");
		return true;
	}

	void Desk::Inner::See(double BattleT, double RealSeconds, const std::vector<Stand>& Ships, const Lens& Eye0)
	{
		Dt = std::clamp(Sane(RealSeconds, 0.0), 0.0, 1.0);
		Now += Dt;
		ShownT = Sane(BattleT, T);
		Through = Eye0;
		for (Piece& P : Pieces) P.bShown = false;
		for (const Stand& S : Ships)
			if (Piece* P = Find(S.Piece); P && std::isfinite(S.X) && std::isfinite(S.Y) && std::isfinite(S.Face))
			{
				P->bShown = S.bShown;
				P->bAfire = S.bAfire;
				P->Dyes = S.Dyes;
				P->SX = S.X;
				P->SY = S.Y;
				P->SFace = S.Face;
				P->SLong = S.Long > 1.0 ? S.Long : Rule::Long[static_cast<int>(P->What)];
			}
		int Raided = 0; // (1 his ships, 2 theirs)
		for (const Stand& S : Ships)
			if (const Piece* P = Find(S.Piece); P && S.bShown && S.bRaided && Raided != 1) Raided = P->bMine ? 1 : 2;
		bRaided = Raided != 0;
		if (bLeap && !Raided) bLeapRaid = false;
		if (bLeap && Raided && !bLeapRaid && !bLeapEnd)
		{
			EndLeap();
			RaidUntil = -1e9;
		}
		if (Raided && !bWaiting && !bOver && !bEnded)
		{
			// (a lull of half a minute between two waves is one raid)
			if (Now - RaidUntil > 25.0)
			{
				bRaidWaved = false;
				if (Raided == 1) Ring("bell");
				const char* Words = Raided == 1 ? "AIRCRAFT OVER YOUR FLEET" : "YOUR AIRCRAFT ARE GOING IN";
				// (once the guns are at it the pace is as he set it)
				if (bQuiet) SlowDown(Words);
				else Announce(Words, 2.5);
			}
			RaidUntil = Now + 4.0;
		}
		if (ChaseAt >= 0.0 && Now >= ChaseAt && Asking == Question::None)
		{
			ChaseAt = -1.0;
			if (Chasing() && CountOf(true, Kind::Battleship, true) + CountOf(true, Kind::Carrier, true) + CountOf(true, Kind::Cruiser, true) + CountOf(true, Kind::Destroyer, true) > 0) AskFirst(Question::Chase);
		}
		// (the news ages only while the battle runs, so what he stopped to read stays)
		if (PaceNow() <= 0.0 && !bEnded)
		{
			for (News& N : Said) N.Born += Dt;
			for (News& N : ToSay) N.Born += Dt;
			SaidAt += Dt;
		}
		Utter();
		while (!Said.empty() && Now - Said.back().Born > (Said.size() > 1 ? 7.0 + Said.back().Weight : 30.0)) Said.pop_back();
		// (the opening film holds till the battle itself calls: a gun, a ship made out in the dark, aircraft, a fleet that breaks off)
		if (bOpening && (!Calm() || bRaided || Broken >= 0 || bOver || bEnded || Asking != Question::None || Now - OpenedAt > OpeningMost)) EndOpening();
		const bool bStill = bOpening || (Eye != View::Fleet && !bEnded && Asking == Question::None && Now - MovedAt > 2.6 && !bWaiting);
		Shown = std::clamp(Shown + (bOpening ? -Dt * 5.0 : bStill ? -Dt * 2.0 : Dt * 5.0), 0.0, 1.0);
		// (the row "stepback": over his own fleet he may sit back too. The desk stays while something waits for him: a question, a
		// pause, the plot, a drag, a tip not yet read, and an enemy made out in the dark while his own guns are silent)
		const bool bRead = Tip >= 0 && Now - TipAt < TipReading, bWaits = Stealing() && Night.bSighted;
		const bool bMayGo = bStepsAside && bBegun && Eye == View::Fleet && !bWaiting && !bOver && !bEnded && Asking == Question::None && PaceNow() > 0.0 && !bLarge && !bLeap && Veil <= 0.0
			&& Armed == Wanted::None && !Left.bDown && !Right.bDown && !bRead && !bWaits;
		if (bHandled) HandledAt = Now;
		Aside.Step(Dt, bHandled, bMayGo);
		bHandled = false;
		// (over the film the tray stays away till he goes for it: the picture's foot, or the whole desk of it once it is out)
		const bool bFoot = Eye == View::Fleet || bLarge || (bPointer && !bOpening && My > H - (FootShown > 0.5 ? 118.0 : 58.0) && Mx < Small.At.X);
		FootShown = std::clamp(FootShown + (bFoot ? Dt * 6.0 : -Dt * 4.0), 0.0, 1.0);
		Veil = std::clamp(Veil + (bLeap ? Dt * 5.0 : -Dt * 2.0), 0.0, 1.0);
		// The knot of the rope: at their flag as they break off, at his as he does.
		const double Least = std::min(Near[0], Near[1]);
		const double Knot = Broken == 1 ? 1.0 : Broken == 0 ? 0.0 : Share(0.5 + 0.5 * (Near[1] - Near[0]) / std::max(0.02, 1.0 - Least));
		KnotAt += (Knot - KnotAt) * (1.0 - std::exp(-Dt * 2.5));
		KeepTips();
		Project();
		FitCharts(Dt);
	}

	// ---- The desk itself ---------------------------------------------------------------------------------------------------------

	Desk::Desk() : In(std::make_unique<Inner>()) {}
	Desk::~Desk() = default;
	Desk::Desk(Desk&&) noexcept = default;
	Desk& Desk::operator=(Desk&&) noexcept = default;

	void Desk::Begin(const Json& Opened)
	{
		// A new battle, a clean desk: only the words, the screen's size and what he has learnt are kept.
		auto Fresh = std::make_unique<Inner>();
		Fresh->Book = std::move(In->Book);
		Fresh->Wide = In->Wide;
		Fresh->High = In->High;
		Fresh->Scale = In->Scale;
		Fresh->MeasuredAt = In->MeasuredAt;
		Fresh->Now = In->Now;
		Fresh->NewlyLearnt = std::move(In->NewlyLearnt);
		std::copy(std::begin(In->Learnt), std::end(In->Learnt), std::begin(Fresh->Learnt));
		In = std::move(Fresh);
		In->SizeUp();
		In->bWaiting = true;
		In->ReadHead(Opened);
		In->ReadView(Opened["view"]);
		In->TieFirst();
		In->bBegun = true;
		In->ShownT = In->T;
	}

	void Desk::Take(const Json& View)
	{
		if (!In->bEnded) In->ReadView(View);
	}

	void Desk::Ended(const Json& End)
	{
		Inner& I = *In;
		I.bEnded = true;
		I.EndedAt = I.Now;
		I.Asking = Question::None;
		I.Armed = Wanted::None;
		I.Left = Grip();
		I.Right = Grip();
		I.bLarge = false;
		I.Hand.clear();
		I.Lock = -1;
		const Json& A = End["after"];
		I.EndLevel = A["level"].Str(End["level"].Str("The battle is over").c_str());
		I.bWon = A["won"].Truth();
		I.EndTitle = A["title"].Str(I.Title.c_str());
		I.EndKicker = A["kicker"].Str("");
		I.EndExpected = A["expected"].Str("");
		I.EndLines.clear();
		const Json& Lines = A["lines"].IsArray() ? A["lines"] : End["lines"];
		for (size_t L = 0; L < Lines.Count() && L < 6; ++L)
			if (!Lines.At(L).Str().empty()) I.EndLines.push_back(Lines.At(L).Str());
		I.bLosses = A["mine"].IsObject() && A["theirs"].IsObject();
		static const char* const Cls[4] = { "bb", "cv", "ca", "dd" };
		for (int K = 0; K < 4; ++K)
		{
			I.Lost[0][K] = std::clamp(A["mine"][Cls[K]].Int(0), 0, 999);
			I.Lost[1][K] = std::clamp(A["theirs"][Cls[K]].Int(0), 0, 999);
		}
		SeaNextTime::Day Day;
		// (without the rules' word for who won there is nothing to say of it)
		Day.bWon = I.bWon || A["won"].Kind != Json::Type::Bool;
		Day.bAdmiral = I.bAdmiral;
		Day.bNight = I.Night.bOn;
		Day.bBattleship = I.CountOf(true, Kind::Battleship, false) > 0;
		Day.Chance = I.HeadChance;
		I.EndNext = SeaNextTime::Tip(Day, I.Deeds);
		I.Ring("bell");
	}

	void Desk::Failed()
	{
		Inner& I = *In;
		Ended(Json());
		I.bFailed = true;
		I.EndLevel = "The battle had to stop";
		I.EndTitle = I.Title;
		I.EndLines = { "Something went wrong. Nothing you did caused it." };
	}

	bool Desk::Over() const { return In->bOver && !In->bEnded; }

	bool Desk::Closing() const { return In->bOver || In->bEnded; }

	bool Desk::AsksChase(double For) const { return In->Asking == Question::Chase && In->Now - In->AskedAt >= For; }

	void Desk::See(double BattleT, double RealSeconds, const std::vector<Stand>& Ships, const Lens& Through, double Wide, double High, double Scale)
	{
		if (Wide > 0.0 && High > 0.0) Room(Wide, High, Scale);
		In->See(BattleT, RealSeconds, Ships, Through);
	}

	void Desk::Room(double Wide, double High, double Scale)
	{
		if (!(Wide > 0.0) || !(High > 0.0) || !std::isfinite(Wide) || !std::isfinite(High)) return;
		if (Wide == In->Wide && High == In->High && Scale == In->Scale) return;
		In->Wide = Wide;
		In->High = High;
		In->Scale = Scale > 0.0 && std::isfinite(Scale) ? Scale : 1.0;
		In->SizeUp();
	}

	void Desk::SetMeasure(Measure How)
	{
		In->MeasuredAt = How ? In->Scale : 0.0;
		In->Book.SetMeasure(std::move(How));
	}

	bool Desk::NeedsMeasure() const { return In->MeasuredAt != In->Scale; }
	const Sheet& Desk::Paint() { return In->Paint(); }

	bool Desk::Key(const std::string& Name, bool bDown, bool bShift, bool bChord, bool bRepeat) { return In->Key(Name, bDown, bShift, bChord, bRepeat); }
	bool Desk::Down(int Button, double X, double Y, bool bShift, bool bChord) { return In->Down(Button, X / In->Grow, Y / In->Grow, bShift, bChord, false); }
	void Desk::Move(double X, double Y) { In->Move(X / In->Grow, Y / In->Grow); }
	bool Desk::Up(int Button, double X, double Y) { return In->Up(Button, X / In->Grow, Y / In->Grow); }

	bool Desk::Double(int Button, double X, double Y)
	{
		Inner& I = *In;
		X /= I.Grow;
		Y /= I.Grow;
		if (Button != 0 || I.bOpening || I.Aside.Away() > 0.5) return I.Down(Button, X, Y, false, false, false);
		const Found F = I.At(X, Y);
		const bool bWork = F.What == Under::Button || F.What == Under::Plate || I.bEnded || I.Asking != Question::None;
		I.Down(0, X, Y, false, false, !bWork);
		if (bWork) return true;
		const Piece* P = F.What == Under::Ship ? I.Find(F.Piece) : nullptr;
		if (P && P->bMine && F.bCard) { if (I.Lock != P->Id) I.ToLock(P->Id); }
		else if (P && P->bMine)
		{
			std::vector<int> Same;
			for (const Piece& Q : I.Pieces)
				if (Q.bMine && Q.What == P->What) Same.push_back(Q.Id);
			I.Gather(Same, false);
		}
		else if (P) I.LookAt(P->PlaceX(), P->PlaceY());
		else if (F.bBoard) { I.LookAt(F.X, F.Y); I.Ring("click"); }
		return true;
	}

	bool Desk::Wheel(double X, double Y, double Notches)
	{
		Inner& I = *In;
		X /= I.Grow;
		Y /= I.Grow;
		if (!I.bLarge || I.bEnded || I.Asking != Question::None || !I.Large.At.Has(X, Y) || !std::isfinite(Notches)) return false;
		double Bx = 0.0, By = 0.0, Ax = 0.0, Ay = 0.0;
		I.PlotToBoard(I.Large, X, Y, Bx, By);
		I.Large.Span = std::clamp(I.Large.Span * std::pow(0.86, std::clamp(Notches, -10.0, 10.0)), 2500.0, I.FieldSize * 1.3);
		I.PlotToBoard(I.Large, X, Y, Ax, Ay);
		I.Large.X = std::clamp(I.Large.X + Bx - Ax, 0.0, I.FieldSize);
		I.Large.Y = std::clamp(I.Large.Y + By - Ay, 0.0, I.FieldSize);
		I.Large.bHis = true;
		return true;
	}

	void Desk::Leave()
	{
		In->bPointer = false;
		In->Left = Grip();
		In->Right = Grip();
	}

	bool Desk::Press(const std::string& Button) { return In->Press(Button); }

	std::vector<std::string> Desk::TakeOrders() { return std::exchange(In->Out, {}); }

	void Desk::Answered(bool bOk)
	{
		Inner& I = *In;
		if (I.Asked.empty()) return;
		const Sent S = I.Asked.front();
		I.Asked.pop_front();
		if (bOk) return;
		for (const int Id : S.Units)
			if (Piece* P = I.Find(Id)) { P->bAsked = false; P->bDodgeAsked = false; P->GaitAsked = -1; }
		const Piece* E = S.What.What == Deed::Attack ? I.Find(S.What.Target) : nullptr;
		const Piece* Us = S.Units.empty() ? nullptr : I.Find(S.Units.front());
		if (E && !E->Live()) I.Say(Hers(*E, true) + " is out of the fight already.");
		else if (Us && !Us->Heeds()) I.Say(Hers(*Us, true) + " is breaking off and no longer answers.");
		else if (S.bSilence) { I.Night.bAsked = false; I.Say("The guns have fired: there is nothing left to hide."); }
		else if (S.bStar) I.Say("No star shell can be fired now.");
		else if (S.bDodge) I.Say("Too late to turn: the torpedoes are there.");
		else if (S.bStrike) I.Say("The bombers cannot fly now. They go when they are ready.");
		else I.Say(I.bOver ? "The battle is over." : "That order could not be carried out.");
	}

	double Desk::Pace() const { return In->PaceNow(); }

	bool Desk::Hurries() const { return In->Rushing() && In->Broken < 0 && In->PaceNow() > 0.0; }
	bool Desk::Chases() const { return In->Rushing() && In->Broken >= 0 && In->PaceNow() > 0.0; }
	View Desk::Looking() const { return In->Eye; }
	int Desk::RideOn() const { return In->Riding; }
	int Desk::Locked() const { return In->Lock; }

	void Desk::Beside(bool bIs) { In->bBeside = bIs; }

	void Desk::LetGo()
	{
		In->Lock = -1;
		In->Riding = -1;
		if (In->Eye == View::Ride) In->Eye = View::Fleet;
	}

	bool Desk::TakeLook(double& X, double& Y)
	{
		if (!In->bLook) return false;
		In->bLook = false;
		X = In->LookX;
		Y = In->LookY;
		return true;
	}

	bool Desk::TakeArrival() { return std::exchange(In->bArrived, false); }

	bool Desk::TakeLow(int& Piece)
	{
		if (!In->bLow) return false;
		In->bLow = false;
		Piece = In->Hand.empty() ? In->Lock : In->Hand.front();
		return true;
	}

	bool Desk::Closed() const { return In->bClosed; }
	std::vector<std::string> Desk::TakeSounds() { return std::exchange(In->Sounds, {}); }
	bool Desk::Waiting() const { return In->bWaiting && !In->bEnded; }

	void Desk::OpensOnFilm(bool bDoes) { In->bOpensOnFilm = bDoes; }
	bool Desk::Opening() const { return In->bOpening; }

	void Desk::StepsAside(bool bDoes) { In->bStepsAside = bDoes; }
	void Desk::Touched() { In->bHandled = true; }
	double Desk::Away() const { return In->Aside.Away(); }

	void Desk::Visit(double X, double Y)
	{
		Inner& I = *In;
		if (I.bWaiting || I.bOpening || I.bEnded || !std::isfinite(X + Y)) return;
		I.Eye = View::Fleet;
		I.Riding = I.Lock = -1;
		I.bLook = I.bHandled = true;
		I.LookX = X;
		I.LookY = Y;
	}

	double Desk::StillFor() const { return In->bHandled ? 0.0 : In->Now - In->HandledAt; }

	bool Desk::Rolls()
	{
		Inner& I = *In;
		if (I.Eye != View::Fleet || I.Lock >= 0 || I.bWaiting || I.bOpening || I.bOver || I.bEnded || I.bLeap || I.bLarge || I.Asking != Question::None || I.Armed != Wanted::None || I.Left.bDown || I.Right.bDown) return false;
		I.Eye = View::Film;
		I.Riding = -1;
		I.MovedAt = I.Now - 1.0;
		return true;
	}

	void Desk::OpeningDone()
	{
		Inner& I = *In;
		if (!I.bOpening) return;
		I.EndOpening();
		I.bCommand = false;
		I.bArrived = true;
	}

	bool Desk::TakeCommand() { return std::exchange(In->bCommand, false); }

	void Desk::Knows(const std::vector<std::string>& Tips)
	{
		for (const std::string& Known : Tips)
			for (int I = 0; I < TipCount; ++I)
				if (Known == TipNames[I]) In->Learnt[I] = true;
		if (In->Tip >= 0 && In->Learnt[In->Tip]) In->Tip = -1;
	}

	std::vector<std::string> Desk::TakeLearnt() { return std::exchange(In->NewlyLearnt, {}); }
	std::vector<int> Desk::InHand() const { return In->Hand; }
	int Desk::EnemyInMind() const { return In->Foe(); }
	int Desk::Side() const { return In->Me; }
}
