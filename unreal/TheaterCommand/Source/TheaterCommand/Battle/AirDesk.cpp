#include "Battle/AirDesk.h"
#include "Battle/AirGrand.inl"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace AirDesk
{
	namespace
	{
		std::string Percent(double Share)
		{
			char Buf[32];
			std::snprintf(Buf, sizeof Buf, "%d%%", static_cast<int>(std::lround(std::clamp(Share, 0.0, 1.0) * 100.0)));
			return Buf;
		}

		std::string Units(const std::vector<int>& Ids)
		{
			std::string Out = "[";
			for (size_t K = 0; K < Ids.size(); ++K)
			{
				if (K) Out += ",";
				Out += std::to_string(Ids[K]);
			}
			return Out + "]";
		}

		std::string Metres(double V)
		{
			char Buf[48];
			std::snprintf(Buf, sizeof Buf, "%.1f", V);
			return Buf;
		}

		std::string Upper(std::string S)
		{
			for (char& C : S) if (C >= 'a' && C <= 'z') C = static_cast<char>(C - 'a' + 'A');
			return S;
		}

		/** Every From in Text made To (the after card's lines of a raid on troops speak of the column, not "the target"). */
		std::string Swapped(std::string Text, const std::string& From, const std::string& To)
		{
			if (From.empty()) return Text;
			for (size_t At = Text.find(From); At != std::string::npos; At = Text.find(From, At + To.size()))
			{
				Text.replace(At, From.size(), To);
			}
			return Text;
		}

		/** A share as a percentage with one place, "1.2%" (the organisation a raid on troops cuts: 4% at most). */
		std::string Tenths(double Share)
		{
			char Buf[32];
			std::snprintf(Buf, sizeof Buf, "%.1f%%", std::clamp(Share, 0.0, 1.0) * 100.0);
			return Buf;
		}

		/** How a column stands (place.marks.posture), in words after its name. */
		std::string PostureWords(const std::string& Posture)
		{
			if (Posture == "march") return " on the march";
			if (Posture == "camp") return " in camp";
			if (Posture == "dug") return " dug in";
			if (Posture == "works") return " in its works";
			if (Posture == "town") return " in the town";
			return std::string();
		}

		// (SetHomeWords) A group's name inside a line, with "the" where the battle's own lines give it one: names.ts
		// subjectOf's whom, as the UI director ruled it (an ordinal group takes "the"; a code, a "No." name, the
		// American navy's squadrons, "Force H", the RAF's commands and a name in its own language do not; any other
		// does; a group named for its aircraft takes "the"; a fleet's carrier wing is "the Home Fleet's carrier fighters").
		std::vector<std::string> NameWords(const std::string& Name)
		{
			std::vector<std::string> Out;
			size_t From = 0;
			while (From <= Name.size())
			{
				const size_t To = Name.find(' ', From);
				Out.push_back(Name.substr(From, To == std::string::npos ? std::string::npos : To - From));
				if (To == std::string::npos) break;
				From = To + 1;
			}
			return Out;
		}

		bool Ordinal(const std::string& W)
		{
			static const char* const Spelt[] = { "First", "Second", "Third", "Fourth", "Fifth", "Sixth", "Seventh", "Eighth", "Ninth", "Tenth", "Eleventh", "Twelfth",
			                                     "Thirteenth", "Fourteenth", "Fifteenth", "Sixteenth", "Seventeenth", "Eighteenth", "Nineteenth", "Twentieth" };
			for (const char* X : Spelt) if (W == X) return true;
			size_t K = 0;
			while (K < W.size() && std::isdigit(static_cast<unsigned char>(W[K]))) ++K;
			if (K == 0 || K + 2 != W.size()) return false;
			const std::string End = W.substr(K);
			return End == "st" || End == "nd" || End == "rd" || End == "th";
		}

		bool Capitalised(const std::string& W)
		{
			if (W.empty() || !std::isupper(static_cast<unsigned char>(W[0]))) return false;
			for (char Ch : W) if (!std::isalpha(static_cast<unsigned char>(Ch))) return false;
			return true;
		}

		bool TakesThe(const std::string& Name)
		{
			const std::vector<std::string> W = NameWords(Name);
			// An ordinal group, its nation word first as the battle calls it: "8th Bomb Group", "US Ninth Air Force",
			// "VIII Bomber Command".
			for (size_t K = 0; K < 3 && K + 1 < W.size(); ++K)
			{
				bool bLead = true;
				for (size_t J = 0; J < K; ++J) bLead = bLead && Capitalised(W[J]);
				if (!bLead) break;
				const bool bRoman = !W[K].empty() && W[K].find_first_not_of("IVX") == std::string::npos && std::isupper(static_cast<unsigned char>(W[K + 1].empty() ? 'a' : W[K + 1][0]));
				if (Ordinal(W[K]) || bRoman) return true;
			}
			static const char* const Tongue[] = { "Jagdgeschwader", "Kampfgeschwader", "Stukageschwader", "Zerst\xC3\xB6rergeschwader", "Nachtjagdgeschwader", "Schlachtgeschwader",
			                                      "Geschwader", "Luftflotte", "Fliegerkorps", "Fliegerdivision", "Gruppe", "Staffel", "Stormo", "Gruppo", "Squadriglia", "Groupe",
			                                      "Escadrille", "Escadre", "Kokutai", "K\xC5\x8Dk\xC5\xABtai", "Sentai", "Hik\xC5\x8Dtai", "Hikotai", "Hikodan", "Butai" };
			static const char* const Navy[] = { "Bombing", "Fighting", "Torpedo", "Scouting", "Patrol" };
			for (size_t K = 0; K < W.size(); ++K)
			{
				const std::string& A = W[K];
				const std::string B = K + 1 < W.size() ? W[K + 1] : std::string();
				// (a code: "JG 26", "KG 2", "VMF-221")
				size_t Caps = 0;
				while (Caps < A.size() && std::isupper(static_cast<unsigned char>(A[Caps]))) ++Caps;
				auto Digits = [](const std::string& S) { return !S.empty() && S.find_first_not_of("0123456789") == std::string::npos; };
				if (Caps >= 2 && ((Caps == A.size() && Digits(B)) || (Caps < A.size() && A[Caps] == '-' && Digits(A.substr(Caps + 1))))) return false;
				if (A == "No." && K + 1 < W.size()) return false;
				for (const char* X : Navy)
					if (A == X && B.size() >= 2 && std::isupper(static_cast<unsigned char>(B[0])) && std::islower(static_cast<unsigned char>(B[1]))) return false;
				if (A == "Force" && K + 2 == W.size() && B.size() == 1 && std::isupper(static_cast<unsigned char>(B[0]))) return false;
				if ((A == "Bomber" || A == "Fighter" || A == "Coastal") && B == "Command" && K + 2 == W.size()) return false;
				for (const char* X : Tongue) if (A == X) return false;
			}
			return true;
		}

		std::string WhomOf(const std::string& Name)
		{
			const std::vector<std::string> W = NameWords(Name);
			// (a fleet's carrier wing: "the Home Fleet's carrier fighters", "Force H's strike wing")
			if (W.size() >= 3 && (W[W.size() - 2] == "carrier" || (W[W.size() - 2] == "strike" && W.back() == "wing")))
			{
				const std::string Tail = W[W.size() - 2] + " " + W.back();
				const std::string Fleet = Name.substr(0, Name.size() - Tail.size() - 1);
				return (TakesThe(Fleet) ? "the " : "") + Fleet + "'s " + Tail;
			}
			// (one named for its aircraft: "the Shokaku and Zuikaku dive bombers")
			const std::string& Last = W.back();
			bool bCraft = Last.size() >= 2 && Last.back() == 's';
			for (char Ch : Last) bCraft = bCraft && std::islower(static_cast<unsigned char>(Ch));
			return bCraft || TakesThe(Name) ? "the " + Name : Name;
		}
	}

	double Clock::Step(double Real, const AirFeed::Top& Head, double Scale, std::string& Tag)
	{
		Tag.clear();
		bFast = false;
		FastNow = RunNow = 0.0;
		bHomeNow = false;
		SinceStrike = bStrike ? 0.0 : SinceStrike + std::max(0.0, Real);
		if (Head.bOver) return 0.0;
		if (bQuestion)
		{
			Tag = "PAUSED WHILE YOU DECIDE";
			return 0.0;
		}
		if (bFlyover)
		{
			Tag = "SURVEYING THE FIELD \xC2\xB7 CLICK OR PRESS ANY KEY TO TAKE COMMAND";
			// (at x1, as the player's x1 runs: with the slower pace on, half of real time; SetRealPace)
			return Real * Pace / std::max(Scale, 0.1);
		}
		if (Speed <= 0.0)
		{
			Tag = "PAUSED";
			return 0.0;
		}
		// (the player's pace: his button's, the share of it SetRealPace runs, 1 unless the slower pace is on; multiplied
		// by 1 the step is today's to the last bit)
		const double Run = Real * Speed * Pace / std::max(Scale, 0.1);
		// Fast until the formations meet, and once the fight has wound down (the play version's mark 1); but never while
		// the strike is on, nor StrikeHoldS after it: the bombs and the dives are seen at the player's pace, then the
		// clock eases into the fast run over StrikeEaseS.
		const auto RunFast = [&](const char* Words) {
			const double Share = std::min(1.0, std::max(0.0, (SinceStrike - StrikeHoldS) / std::max(StrikeEaseS, 0.01)));
			bFast = Share > 0.5;
			FastNow = Share; // (for the row "flyTimeCut", TimeCut: read only)
			RunNow = Run;
			Tag = Share <= 0.0 ? std::string("THE STRIKE \xC2\xB7 RUNNING \xC3\x97") + (Speed == 0.5 ? "\xC2\xBD" : std::to_string(static_cast<int>(Speed))) : std::string(Words);
			return Run + (Real * 10.0 - Run) * Share;
		};
		if (Head.Contact < 0.0 && !bLights) return RunFast("\xC3\x97" "10 UNTIL THE FORMATIONS MEET");
		if (SinceMet < 0.0) SinceMet = 0.0;
		SinceMet += Real;
		if (Head.bWinding)
		{
			const double Fast = RunFast("\xC3\x97" "10 UNTIL THE LAST ARE HOME");
			bHomeNow = true;
			return Fast;
		}
		if (bPass)
		{
			SinceStrike = 1e9; // (he has asked for it: at once, though a strike was on a moment ago)
			return RunFast("\xC3\x97" "10 WHILE ALL IS QUIET");
		}
		if (SinceMet < 3.0) Tag = std::string(Head.Contact < 0.0 ? "THE TARGET AHEAD" : "THE FORMATIONS MEET") + " \xC2\xB7 RUNNING \xC3\x97" "1";
		else if (Speed == 0.5) Tag = "RUNNING \xC3\x97\xC2\xBD";
		else if (Speed != 1.0) Tag = "RUNNING \xC3\x97" + std::to_string(static_cast<int>(Speed));
		return Run;
	}

	void Desk::Begin(const AirFeed::Sky& Board, const std::string& InMe)
	{
		Sky = Board;
		Me = InMe == "def" ? "def" : "att";
		MyIndex = Me == "att" ? 0 : 1;
		bStarted = false;
		bLightsNear = false;
		KnotShown = 0.5;
		Settled.clear();
		Called.clear();
		LabelsNow.clear();
		Said.clear();
		Heard = AirHudWords::Feed();
		HitNow = SunkNow = AblazeNow = 0;
		bHeld = false;
		HeadRead = AirFeed::Top();
		ShipsRead.clear();
		HitBefore.clear();
		SunkBefore.clear();
		WorthShown = ChanceBefore = 0.0;
		SunkTold = 0;
		Turned = AirHudWords::Swing();
		EngagedOnce.clear();
		Ahead.clear();
		Raid.Begin(Board, MyIndex);
		Against.Begin(Board, 1 - MyIndex, true);
		ShownNow = 0.0;
	}

	void Desk::Take(const AirFeed::Frame& View)
	{
		if (!bStarted)
		{
			// (the first view is read at once: the screen opens on it)
			Read(View);
			return;
		}
		Ahead.push_back(View);
	}

	void Desk::Reach(double ShownT)
	{
		size_t K = 0;
		ShownNow = ShownT;
		while (K < Ahead.size() && Ahead[K].Head.T <= ShownT + 1e-6) Read(Ahead[K++]);
		if (K) Ahead.erase(Ahead.begin(), Ahead.begin() + static_cast<std::ptrdiff_t>(K));
	}

	void Desk::Struck(const AirMarks::Column& Shown, double Cut)
	{
		if (!OnTroops()) return;
		// The vehicles and guns wrecked, burning and damaged, and the men lost from the blocks, as the show has them now:
		// each piece as the hits shown on it and the views' words after them leave it (AirShow::Show::Marks), so that the
		// aim slip never counts a hit whose bomb or rounds are still on their way (the reviewer, 25 November: it had
		// counted each as its view came). The cut so far, likewise (Show::MarksCut).
		MarksWrecked = MarksBurning = MarksDamaged = MarksMenLost = 0;
		for (const AirMarks::Piece& P : Shown.Pieces)
		{
			if (P.What == "men")
			{
				MarksMenLost += std::max(0, P.N - P.Men);
				continue;
			}
			MarksWrecked += P.Now == AirMarks::State::Out ? 1 : 0;
			MarksBurning += P.Now == AirMarks::State::Burn ? 1 : 0;
			MarksDamaged += P.Now == AirMarks::State::Hit ? 1 : 0;
		}
		MarksCutNow = std::max(MarksCutNow, Cut);
	}

	bool Desk::ColumnTheirs() const
	{
		// (the column is the enemy's when its nation is theirs; his own when it is his; any other (an ally's, or none
		// said) stands with the side whose ground it is, the defender's)
		const std::string& Mine = MyIndex == 0 ? Sky.AttNat : Sky.DefNat;
		const std::string& Theirs = MyIndex == 0 ? Sky.DefNat : Sky.AttNat;
		if (!Sky.Marks.Nat.empty() && Sky.Marks.Nat == Mine) return false;
		if (!Sky.Marks.Nat.empty() && Sky.Marks.Nat == Theirs) return true;
		return MyIndex == 0;
	}

	void Desk::Landed(const AirShow::Show::Fallen& Shown)
	{
		if (!bLanded || !bStarted) return;
		const AirFeed::Top& Is = HeadRead;
		// The ships, each as she has been shown; at the end as the battle has them.
		int Counted = 0, Seen = 0;
		HitNow = SunkNow = AblazeNow = 0;
		for (const AirFeed::ShipRow& Row : ShipsRead)
		{
			const bool bSunk = Row.bSunk && (Is.bOver || SunkBefore.count(Row.Id) > 0 || Shown.Sunk.count(Row.Id) > 0);
			const bool bHit = bSunk || (Row.Hits > 0 && (Is.bOver || HitBefore.count(Row.Id) > 0 || Shown.Hit.count(Row.Id) > 0));
			HitNow += bHit ? 1 : 0;
			SunkNow += bSunk ? 1 : 0;
			AblazeNow += bSunk && Row.SunkHow == "burn" ? 1 : 0;
			ShipsNow[Row.Id] = bSunk ? 2 : bHit ? 1 : 0;
			if (!Row.bSunk || SunkBefore.count(Row.Id) > 0) continue;
			++Counted;
			Seen += bSunk ? 1 : 0;
		}
		// What the bombs count for: on ships, as the ships they sank have been seen to go; elsewhere, as the bombs land.
		const double Share = Is.bOver ? 1.0 : Counted > 0 ? static_cast<double>(Seen) / Counted : std::clamp(Shown.Bombs, 0.0, 1.0);
		WorthShown = std::min(Is.Worth, std::max(WorthShown, Is.Worth * Share));
		bHeld = WorthShown < Is.Worth - 1e-6;
		bComing = Shown.bComing && !Is.bOver;
		HeadNow = Is;
		if (bHeld)
		{
			HeadNow.Worth = WorthShown;
			// (the battle's own measure: src/battle/air/sim.ts, score())
			HeadNow.Ratio = (Is.LostDef + WorthShown + 10.0) / (Is.LostAtt + 10.0);
			HeadNow.Chance = ChanceBefore + (Is.Chance - ChanceBefore) * WorthShown / Is.Worth;
		}
		if (Share < 0.5) HeadNow.bCut = HeadNow.bRuined = false;
		// (who is ahead is told as it turns: with a ship seen to go down, or once the last bomb is down, not at each bomb)
		if (bHeld && SunkNow == SunkTold) return;
		SunkTold = SunkNow;
		const std::string News = Turned.Read(HeadNow.Ratio, HeadNow.Worth, HeadNow.LostAtt + HeadNow.LostDef, MyIndex);
		Heard.Say("swing", News, MyIndex, -1, Turned.Way() > 0);
	}

	void Desk::Read(const AirFeed::Frame& View)
	{
		if (bLanded)
		{
			// (the staff's chance as it stood before the bombs counted for more)
			if (!bStarted || (!bHeld && View.Head.Worth > HeadRead.Worth + 1e-6)) ChanceBefore = bStarted ? HeadRead.Chance : View.Head.Chance;
			if (!View.ShipRows.empty()) ShipsRead = View.ShipRows;
			if (!bStarted)
			{
				WorthShown = View.Head.Worth;
				for (const AirFeed::ShipRow& Row : ShipsRead)
				{
					if (Row.Hits > 0 || Row.bSunk) HitBefore.insert(Row.Id);
					if (Row.bSunk) SunkBefore.insert(Row.Id);
				}
			}
			HeadRead = View.Head;
		}
		const bool bTell = !bLanded || !bStarted; // (else Landed does, this same frame)
		if (bTell) HeadNow = View.Head;
		bStarted = true;
		// (release 2, a raid on troops: the view's marks are not read here, but from the show, as its pieces are drawn
		// struck: Struck)
		for (const auto& Pair : View.Head.Called) Called[Pair.first] = Pair.second;
		for (const AirFeed::Label& L : View.Labels) LabelsNow[L.Id] = L;
		if (bTell && !View.ShipRows.empty())
		{
			HitNow = SunkNow = AblazeNow = 0;
			for (const AirFeed::ShipRow& Row : View.ShipRows)
			{
				HitNow += Row.Hits > 0 || Row.bSunk ? 1 : 0;
				SunkNow += Row.bSunk ? 1 : 0;
				AblazeNow += Row.bSunk && Row.SunkHow == "burn" ? 1 : 0;
				ShipsNow[Row.Id] = Row.bSunk ? 2 : Row.Hits > 0 ? 1 : 0;
			}
		}
		if (bTell)
		{
			const std::string News = Turned.Read(HeadNow.Ratio, HeadNow.Worth, HeadNow.LostAtt + HeadNow.LostDef, MyIndex);
			Heard.Say("swing", News, MyIndex, -1, Turned.Way() > 0);
		}
		if (bRaidClock)
		{
			Raid.Read(View);
			if (MyIndex == 1) Against.Read(View);
		}
		if (!bLightsNear)
		{
			// (by day the reach of the target's guns: AtTheLights)
			const double Near = Sky.Dark.bGiven ? LightsM : Sky.FlakR + GunsM;
			bLightsNear = !View.Head.Night.Fallen.empty();
			for (const AirShow::Group& G : View.Groups)
			{
				bLightsNear = bLightsNear || (G.Side == 0 && !G.bFighter && G.Doing != AirShow::Act::Down && std::hypot(G.X - Sky.TargetX, G.Y - Sky.TargetY) <= Near);
			}
		}
	}

	void Desk::Say(const std::string& What, const std::string& Text, int Side, int Unit)
	{
		if (Text.empty() || What == "air:rejoin" || What == "air:ship-hit") return;
		// (SetHomeWords: the turn for home in plain words, the group by the name the battle calls it)
		if (What == "air:homeward" || (bHomeWords && (What == "air:spent" || What == "air:bingo")))
		{
			if (!bHomeWords) return;
			std::string Plain = Text;
			auto Swap = [&Plain](const std::string& From, const std::string& To)
			{
				const size_t At = Plain.find(From);
				if (At != std::string::npos) Plain.replace(At, From.size(), To);
			};
			Swap(" has fought itself out and breaks off for home.", " is out of ammunition and heading home.");
			Swap(" have fought themselves out and break off for home.", " are out of ammunition and heading home.");
			Swap(" is short of fuel and turns for home.", " is short of fuel and turning for home.");
			Swap(" are short of fuel and turn for home.", " are short of fuel and turning for home.");
			if (Plain.find("{N}") != std::string::npos || Plain.find("{n}") != std::string::npos)
			{
				const auto Cn = Called.find(Unit);
				const auto Ln = LabelsNow.find(Unit);
				const std::string Name = Side != MyIndex && Cn != Called.end() && !Cn->second.empty() ? Cn->second : Ln != LabelsNow.end() ? Ln->second.Name : std::string();
				if (Name.empty()) return;
				// ({N} opening the line, {n} inside it, as the battle's own lines name a group: names.ts told)
				const std::string Whom = WhomOf(Name);
				std::string Who = Whom;
				Who[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(Who[0])));
				Swap("{N}", Who);
				Swap("{n}", Whom);
			}
			if (Plain != Text)
			{
				Say(What + ":plain", Plain, Side, Unit);
				return;
			}
		}
		if (What == "air:engage")
		{
			// (shown the first time each escort group breaks away; the scene shows the rest)
			if (EngagedOnce[Unit]) return;
			EngagedOnce[Unit] = true;
		}
		if (What == "air:near" && Side == MyIndex) return; // (his own side's is the near line that stays, not a dispatch)
		Heard.Say(What, Text, Side, Unit, Side == MyIndex); // (release 2, the plainer screen's own: gathered)
		// (a line still on the screen is not said again: Oahu 02 showed one twice, word for word, on the Mac's release 2
		// check; the screen lets a dispatch go 14 s after it is said)
		for (const Dispatch& Was : Said)
		{
			if (Was.Text == Text && Was.Age < 14.0) return;
		}
		Dispatch D;
		D.Text = Text;
		D.Side = Side;
		D.bMine = Side == MyIndex;
		Said.push_back(D);
		while (Said.size() > 6) Said.erase(Said.begin());
	}

	std::string Desk::Elapsed(double Seconds) const
	{
		const int S = std::max(0, static_cast<int>(Seconds));
		char Buf[32];
		std::snprintf(Buf, sizeof Buf, "%d:%02d", S / 60, S % 60);
		return Buf;
	}

	std::string NearSays(const AirFeed::Near& Mine, bool bEscort, bool bRaid)
	{
		const bool bAmmo = Mine.Why == "ammo";
		if (Mine.Of == "home" || (Mine.Of == "escort" && !bEscort)) return std::string();
		if (Mine.Of == "escort") return bAmmo ? "Your escort is short of ammunition" : "Your escort is near breaking off";
		if (Mine.Of == "bombers") return "Your bombers are near turning back";
		return std::string(bRaid ? "Your raid is near breaking off" : "Your fighters are near breaking off") + (bAmmo ? ": short of ammunition" : "");
	}

	void Desk::Write(double Real, const std::map<int, AirShow::Group>& Shown, const std::string& ClockTag, Words& Out)
	{
		const AirFeed::Top& H = HeadNow;
		Out = Words();
		Out.Title = OnTroops() ? TroopsTitle() : Sky.Title;
		Out.MySide = MyIndex == 0 ? Sky.AttAdj : Sky.DefAdj;
		Out.TheirSide = MyIndex == 0 ? Sky.DefAdj : Sky.AttAdj;
		// The top bar (b384, land's form): the card's chance and the staff's now, his side's.
		const double Card = MyIndex == 0 ? Sky.CardChance : 1.0 - Sky.CardChance;
		// (release 2, the scramble offer: the view's chance is the raider's; read for the defender, it is turned to his)
		const double StaffNow = DefendRead() ? 1.0 - H.Chance : H.Chance;
		Out.Chance = (Sky.CardChance > 0.0 ? "Card about " + Percent(Card) + " \xC2\xB7 now about " : std::string("Now about ")) + Percent(StaffNow);
		// (release 2, a raid on troops: what the raid has done to the army so far, as the rules count it, view.marks.cut;
		// a raid cuts 4% of an army's organisation at most)
		if (OnTroops())
		{
			Out.Chance += std::string(" \xC2\xB7 ") + (ColumnTheirs() ? "their" : "your") + " column's organization cut by " + Tenths(MarksCutNow) + " so far";
		}
		// The tug-of-war bar (it took the place of the strength fill and its start mark: the UI director, 14:47Z).
		KnotShown = KnotEase(KnotShown, bChanceBar ? KnotToCome(H, MyIndex, Winner()) : KnotOf(H, MyIndex, Winner()), Real);
		Out.Knot = KnotShown;
		Out.MyNat = MyIndex == 0 ? Sky.AttNat : Sky.DefNat;
		Out.TheirNat = MyIndex == 0 ? Sky.DefNat : Sky.AttNat;
		const AirFeed::Near& Mine = MyIndex == 0 ? H.NearAtt : H.NearDef;
		const AirFeed::Near& Theirs = MyIndex == 0 ? H.NearDef : H.NearAtt;
		Out.MyBar = Mine.At;
		Out.TheirBar = Theirs.At;
		Out.ClockTag = ClockTag;
		// (told in real seconds at x1 and running between two views, SetSecond; unset, battle seconds, one a view)
		const double Since = SecondS == 1.0 || H.bOver ? 0.0 : std::clamp(ShownNow - H.T, 0.0, 1.0);
		Out.Clock = Elapsed((H.T + Since) * SecondS);
		if (bRaidClock) Out.RunLine = Raid.Line(SecondS, Since, StillFalling());
		if (bRaidClock && MyIndex == 1 && !H.bOver) Out.TheirLine = Against.TheirLine(SecondS, Since);
		// (a raid on troops may be fighters alone, and one for the sky too: only where bombers are sure to come)
		if (bRaidClock && MyIndex == 1 && !H.bOver && Out.TheirLine.empty() && Against.NoneYet() && !H.bWinding && Sky.PlaceKind != "ground" && Sky.PlaceKind != "superiority" && Sky.PlaceKind != "sky")
		{
			Out.TheirLine = "BOMBERS NOT IN SIGHT YET";
		}
		Out.bOver = H.bOver;

		// The aim slip (b397): what the raid is for, how it stands, the aircraft lost.
		const int Lost = MyIndex == 0 ? H.LostAtt : H.LostDef, TheirLost = MyIndex == 0 ? H.LostDef : H.LostAtt;
		const std::string Place = Sky.PlaceName.empty() ? std::string("the target") : Sky.PlaceSaid();
		if (Sky.PlaceKind == "harbour")
		{
			Out.AimTarget = (Sky.FleetName.empty() ? std::string("The fleet") : "The " + Sky.FleetName) + " at " + Place;
		}
		else if (Sky.PlaceKind == "fleet")
		{
			// ("Force H", as the service said it, and never "The Force H")
			Out.AimTarget = Sky.FleetName.empty() ? "The fleet off " + Place : Sky.FleetName.rfind("Force ", 0) == 0 ? Sky.FleetName : "The " + Sky.FleetName;
		}
		else if (Sky.PlaceKind == "sky" || Sky.PlaceKind == "superiority")
		{
			Out.AimTarget = (Sky.bFieldsAlone ? "The airfields of " : "The sky over ") + Place;
		}
		else if (OnTroops())
		{
			// (release 2: "The British I Corps on the march near Hampshire")
			std::string Named = ColumnName();
			if (!Named.empty()) Named[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(Named[0])));
			Out.AimTarget = Named + PostureWords(Sky.Marks.Posture) + (Sky.PlaceName.empty() ? std::string() : " near " + Sky.PlaceSaid());
		}
		else
		{
			Out.AimTarget = Place; // ("The Ruhr", "Bremen")
			if (!Out.AimTarget.empty()) Out.AimTarget[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(Out.AimTarget[0])));
		}
		if (OnTroops())
		{
			// (release 2, a raid on troops: the vehicles and guns wrecked, burning and damaged, and the men lost from the
			// blocks, as the rules count them and as the show has drawn them struck (Struck); never the scene's own)
			const int Wrecked = MarksWrecked, Burning = MarksBurning, Damaged = MarksDamaged, MenLost = MarksMenLost;
			std::string Done;
			auto Add = [&Done](int N, const char* One, const char* Many)
			{
				if (N <= 0) return;
				Done += (Done.empty() ? "" : ", ") + std::to_string(N) + " " + (N == 1 ? One : Many);
			};
			Add(Wrecked, "vehicle or gun wrecked", "vehicles and guns wrecked");
			Add(Burning, "burning", "burning");
			Add(Damaged, "damaged", "damaged");
			Add(MenLost, "man lost", "men lost");
			const bool bTheirs = ColumnTheirs();
			Out.AimState = Done.empty() ? std::string(bTheirs ? "No hits on the column yet" : "No hits on your column yet")
				: std::string(bTheirs ? "On the column so far: " : "On your column so far: ") + Done;
		}
		else if ((Sky.PlaceKind == "sky" || Sky.PlaceKind == "superiority") && !Sky.bFieldsAlone)
		{
			const int Up = MyIndex == 0 ? H.UpAtt : H.UpDef, TheirUp = MyIndex == 0 ? H.UpDef : H.UpAtt;
			Out.AimState = "Fighters in the air: yours " + std::to_string(Up) + ", " + Out.TheirSide + " " + std::to_string(TheirUp);
		}
		else if (H.bCut)
		{
			Out.AimState = "The line is cut";
		}
		else if (H.bRuined)
		{
			Out.AimState = "A factory is wrecked";
		}
		else if (DefendRead())
		{
			// (release 2, the scramble offer: the raid is the enemy's, and he is the one it costs)
			Out.AimState = H.Ratio >= 1.0 ? "So far the raid's bombs have done more than it has cost the enemy" : "So far the raid has cost the enemy more than its bombs have done";
		}
		else
		{
			Out.AimState = H.Ratio >= 1.0 ? "So far its bombs have done more than the raid has cost" : "So far the raid has cost more than its bombs have done";
		}
		Out.AimLost = "Aircraft lost: yours " + std::to_string(Lost) + ", " + Out.TheirSide + " " + std::to_string(TheirLost);
		// (every squadron of his out of the fight: nothing is left to break off, and no warning of it either. It stood for
		// minutes over a raid that had bombed and was flying home, and under YOU WON)
		int Pressing = 0, His = 0, Escort = 0;
		for (const auto& Pair : Shown)
		{
			const AirShow::Group& G = Pair.second;
			if (G.Side != MyIndex) continue;
			++His;
			const bool bPresses = G.Doing != AirShow::Act::Down && G.State != "withdrawn" && G.State != "routing" && G.Job != "home";
			Pressing += bPresses ? 1 : 0;
			Escort += bPresses && G.bFighter ? 1 : 0;
		}
		Out.bAllHome = His > 0 && Pressing == 0;
		if (Mine.At >= 0.75 && !H.bOver && !Out.bAllHome)
		{
			// (a fight for the sky without a bomber in it is no raid to its player: his fighters, as the rules call them)
			const bool bRaid = MyIndex == 0 && ((Sky.PlaceKind != "sky" && Sky.PlaceKind != "superiority") || Sky.bFields);
			// (whose mark it is. An escort that had shot its guns empty turned for home, and "Your raid is near breaking off:
			// short of ammunition" stood for ten minutes over bombers that flew on to the target, beside "Your chance now:
			// almost certain", and after their bombs had fallen. A strike off the Bonins, 26 December 2026)
			Out.NearLine = NearSays(Mine, Escort > 0, bRaid);
		}

		// The tags: his own groups by their names, the enemy's with their country word (sim.called).
		for (const auto& Pair : Shown)
		{
			const AirShow::Group& G = Pair.second;
			Tag T;
			T.Id = G.Id;
			T.Side = G.Side;
			T.bMine = G.Side == MyIndex;
			T.bFighter = G.bFighter;
			auto C = Called.find(G.Id);
			T.Name = T.bMine || C == Called.end() || C->second.empty() ? G.Name : C->second;
			auto L = LabelsNow.find(G.Id);
			const int N = L != LabelsNow.end() ? L->second.N : G.N;
			T.Strength = N;
			T.Count = std::to_string(N) + " aircraft";
			// (The rules' aces and veteran crews, the Battle rules card's row flyAces: its ace by name and victories, a
			// box's veteran crews. The rules send them only with the row on, so with it off the tag is as it was.)
			if (!G.AceName.empty()) T.Count += ", ace " + G.AceName + " (" + std::to_string(G.AceKills) + ")";
			if (G.Vets > 0) T.Count += ", " + std::to_string(G.Vets) + (G.Vets == 1 ? " veteran crew" : " veteran crews");
			if (G.State == "wavering") T.Doing = "wavering";
			else if (G.State == "routing" || G.Job == "home") T.Doing = "heading home";
			else if (G.Doing == AirShow::Act::Idle) T.Doing = "on the ground";
			T.bGone = G.Doing == AirShow::Act::Down || G.State == "withdrawn";
			Out.Tags.push_back(T);
		}

		for (Dispatch& D : Said) D.Age += Real;
		Out.Dispatches = Said;
		Heard.Step(Real);
		Out.Heard = Heard.Lines();
	}

	void Desk::SettleFrom(const AirFeed::After& After)
	{
		// (the card's level is the verdict as the player reads it: "Close victory", "Decisive defeat", "Crushing defeat")
		std::string Level = After.Level;
		for (char& Ch : Level) Ch = static_cast<char>(std::tolower(static_cast<unsigned char>(Ch)));
		const std::string Other = Me == "att" ? "def" : "att";
		if (Level.find("victory") != std::string::npos) Settled = Me;
		else if (Level.find("defeat") != std::string::npos) Settled = Other;
	}

	Card Desk::CardOf(const AirFeed::After& After, const AirFeed::Frame* Opening) const
	{
		Card C;
		const bool bSky = (Sky.PlaceKind == "sky" || Sky.PlaceKind == "superiority") && !Sky.bFieldsAlone;
		C.Kicker = std::string(bSky ? "BATTLE RESULT" : "RAID RESULT") + (Sky.Date.empty() ? std::string() : " \xC2\xB7 " + Sky.Date);
		C.Title = Sky.Title;
		C.Level = Upper(After.Level);
		C.Stamp = Upper(After.Stamp);
		C.Reckoning = After.Reckoning;
		C.Lines = After.Lines;
		if (OnTroops())
		{
			// (release 2, a raid on troops: the card's title names the column, and a line that speaks of "the target"
			// speaks of the column)
			C.Title = TroopsTitle();
			auto ColumnWords = [](const std::string& Line)
			{
				return Swapped(Swapped(Swapped(Line, "before the target", "before they reached the column"), "the target", "the column"), "The target", "The column");
			};
			C.Reckoning = ColumnWords(C.Reckoning);
			for (std::string& Line : C.Lines)
			{
				Line = ColumnWords(Line);
			}
		}
		// (a big raid's lists of squadrons cut short: AirHudWords::ShortLists)
		std::vector<std::string> Names;
		auto Know = [&](const std::string& Name)
		{
			// (the enemy's are called with their country's word, "German III./JG 2"; the card's lines leave it out)
			Names.push_back(Name);
			for (const std::string& Adj : { Sky.AttAdj, Sky.DefAdj })
			{
				if (!Adj.empty() && Name.rfind(Adj + " ", 0) == 0) Names.push_back(Name.substr(Adj.size() + 1));
			}
		};
		for (const auto& Pair : Called) Know(Pair.second);
		for (const auto& Pair : LabelsNow) Know(Pair.second.Name);
		if (Opening)
		{
			for (const auto& Pair : Opening->Head.Called) Know(Pair.second);
			for (const AirShow::Group& G : Opening->Groups) Know(G.Name);
		}
		for (std::string& Line : C.Lines) Line = AirHudWords::ShortLists(Line, Names);
		for (int Pass = 0; Pass < 2; ++Pass)
		{
			for (const AirFeed::AfterRow& R : After.Groups)
			{
				const bool bMine = R.Side == Me;
				if ((Pass == 0) != bMine) continue;
				Card::Row Row;
				Row.Name = R.Name;
				Row.Words = R.Words;
				Row.bMine = bMine;
				Row.bFighter = R.Kind != "bmr";
				Row.Lost = R.Lost;
				C.Rows.push_back(Row);
				Card::Count& Of = (Row.bFighter ? C.Fighters : C.Bombers)[Pass];
				Of.Flew += R.Flew;
				Of.Lost += R.Lost;
			}
		}
		const bool bRaider = Me == "att";
		C.bTally = C.Fighters[0].Flew + C.Bombers[0].Flew > 0 && C.Fighters[1].Flew + C.Bombers[1].Flew > 0
			&& C.Fighters[bRaider ? 0 : 1].Lost == After.LostAttFtr && C.Bombers[bRaider ? 0 : 1].Lost == After.LostAttBmr
			&& C.Fighters[bRaider ? 1 : 0].Lost == After.LostDefFtr && C.Bombers[bRaider ? 1 : 0].Lost == After.LostDefBmr;
		return C;
	}

	std::string Desk::Attack(const std::vector<int>& Ids, int Target) const
	{
		if (Ids.empty()) return std::string();
		return "{\"do\":\"attack\",\"units\":" + Units(Ids) + ",\"target\":" + std::to_string(Target) + "}";
	}

	std::string Desk::Move(const std::vector<int>& Ids, double X, double Y) const
	{
		if (Ids.empty()) return std::string();
		return "{\"do\":\"move\",\"units\":" + Units(Ids) + ",\"x\":" + Metres(X) + ",\"y\":" + Metres(Y) + "}";
	}

	std::string Desk::Hold(const std::vector<int>& Ids) const
	{
		return Ids.empty() ? std::string() : "{\"do\":\"hold\",\"units\":" + Units(Ids) + "}";
	}

	std::string Desk::BreakOff(const std::vector<int>& Ids) const
	{
		return Ids.empty() ? std::string() : "{\"do\":\"withdraw\",\"units\":" + Units(Ids) + "}";
	}

	std::string Desk::BreakOffAll() const
	{
		return "{\"do\":\"withdrawAll\",\"side\":\"" + Me + "\"}";
	}

	std::string Desk::Escort(const std::vector<int>& Ids, int Box, bool bClose) const
	{
		if (Ids.empty() || Box < 0) return std::string();
		return "{\"do\":\"air:escort\",\"units\":" + Units(Ids) + ",\"target\":" + std::to_string(Box) + ",\"close\":" + (bClose ? "true" : "false") + "}";
	}

	std::string Desk::Hunt(const std::vector<int>& Ids) const
	{
		return Ids.empty() ? std::string() : "{\"do\":\"air:hunt\",\"units\":" + Units(Ids) + "}";
	}

	/** His own groups of a kind among these, still in the battle. */
	static std::vector<int> OfKind(const std::vector<int>& Ids, const std::vector<Tag>& Tags, bool bFighter)
	{
		std::vector<int> Out;
		for (const int Id : Ids)
		{
			for (const Tag& T : Tags)
			{
				if (T.Id == Id && T.bMine && T.bFighter == bFighter && !T.bGone)
				{
					Out.push_back(Id);
					break;
				}
			}
		}
		return Out;
	}

	std::string Desk::Strafe(const std::vector<int>& Ids, const std::vector<Tag>& Tags) const
	{
		if (!CanStrafe()) return std::string();
		const std::vector<int> Fighters = OfKind(Ids, Tags, true);
		return Fighters.empty() ? std::string() : "{\"do\":\"air:strafe\",\"units\":" + Units(Fighters) + "}";
	}

	std::string Desk::Flares(const std::vector<int>& Ids, const std::vector<Tag>& Tags, bool bWait) const
	{
		const std::vector<int> Bombers = ByNight() ? OfKind(Ids, Tags, false) : std::vector<int>();
		return Bombers.empty() ? std::string() : "{\"do\":\"air:flares\",\"units\":" + Units(Bombers) + ",\"wait\":" + (bWait ? "true" : "false") + "}";
	}

	std::string Desk::Corkscrew(const std::vector<int>& Ids, const std::vector<Tag>& Tags) const
	{
		const std::vector<int> Bombers = ByNight() ? OfKind(Ids, Tags, false) : std::vector<int>();
		return Bombers.empty() ? std::string() : "{\"do\":\"air:corkscrew\",\"units\":" + Units(Bombers) + "}";
	}

	std::string Desk::CorkscrewNotNow(const AirShow::Group& G)
	{
		if (G.Dark.Screw > 0.0) return "They are corkscrewing already.";
		if (G.Dark.Rest > 0.0) return "The pilots need to catch their breath before they corkscrew again.";
		return std::string();
	}

	std::string Desk::ColumnName() const
	{
		const std::string Adj = Sky.Marks.Nat == Sky.DefNat ? Sky.DefAdj : Sky.Marks.Nat == Sky.AttNat ? Sky.AttAdj : std::string();
		const std::string Whose = Adj.empty() ? std::string("the ") : "the " + Adj + " ";
		if (!Sky.Marks.Under.empty() && !Sky.Marks.Under.front().Name.empty())
		{
			return Whose + Sky.Marks.Under.front().Name;
		}
		return Whose + "column";
	}

	std::string Desk::TroopsTitle() const
	{
		return "The raid on " + ColumnName() + (Sky.PlaceName.empty() ? std::string() : " near " + Sky.PlaceSaid());
	}

	std::string Desk::Band(const std::vector<int>& Ids, int InBand) const
	{
		if (Ids.empty() || InBand < 0 || InBand > 2) return std::string();
		return "{\"do\":\"air:band\",\"units\":" + Units(Ids) + ",\"band\":" + std::to_string(InBand) + "}";
	}

	std::string Desk::Jettison(const std::vector<int>& Ids) const
	{
		return Ids.empty() ? std::string() : "{\"do\":\"air:jettison\",\"units\":" + Units(Ids) + "}";
	}

	std::string Desk::HandOver() const
	{
		return "{\"do\":\"dice\"}";
	}

	std::string Desk::StaffQuestion() const
	{
		const bool bSky = (Sky.PlaceKind == "sky" || Sky.PlaceKind == "superiority") && !Sky.bFieldsAlone;
		// (release 2, the scramble offer: read for the defender, the raid is the enemy's to hand over, the fight his, and
		// the chance the staff give him his own, not the raider's)
		const bool bDefending = DefendRead();
		std::string Q = bSky || bDefending ? "Hand the fight to your staff?" : "Hand the raid to your staff?";
		// (SetLanded: the battle's own chance, not the one the bar shows while the bombs fall: he decides by it)
		const double Raiders = bLanded ? HeadRead.Chance : HeadNow.Chance;
		const double Yours = bDefending ? 1.0 - Raiders : Raiders;
		const long Of = std::lround(100.0 * std::clamp(Yours, 0.0, 1.0));
		const std::string Gives = Of <= 1 ? " Your staff sees almost no chance of winning it." : Of >= 99 ? " Your staff is almost certain to win it." : " Your staff gives you about " + Percent(Yours) + " to win it.";
		if (!HeadNow.bFired) return Q + " No shot has been fired: the whole raid is settled at once." + Gives;
		return Q + " The rest is settled at once, from where it stands now." + Gives;
	}

	Subject Choose(const std::vector<AirShow::PlaneOut>& Planes, const std::vector<int>& Firing, const AirShow::Vec& Near, int Avoid)
	{
		(void)Firing;
		Subject Best;
		double BestScore = 1e18;
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (!P.bShown || P.bOnGround || P.bFalling || P.Key == Avoid) continue;
			// A fighter firing on its quarry first, then one on a pass, then a bomber; nearest the eye's middle.
			const double Kind = P.bFiring && P.Target >= 0 ? 0.0 : P.Target >= 0 ? 3000.0 : P.bFighter ? 9000.0 : 6000.0;
			const double D = std::sqrt((P.At.X - Near.X) * (P.At.X - Near.X) + (P.At.Y - Near.Y) * (P.At.Y - Near.Y) + (P.At.Z - Near.Z) * (P.At.Z - Near.Z));
			const double Score = Kind + D;
			if (Score < BestScore)
			{
				BestScore = Score;
				Best.Plane = P.Key;
				Best.Other = P.Target;
			}
		}
		return Best;
	}

	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

		/** The way an aircraft flies (board axes: east, north, up). */
		AirShow::Vec WayOf(const AirShow::PlaneOut& P)
		{
			const double H = P.Heading * Pi / 180.0, Up = P.Pitch * Pi / 180.0;
			return AirShow::Vec(std::sin(H) * std::cos(Up), std::cos(H) * std::cos(Up), std::sin(Up));
		}

		const AirShow::PlaneOut* QuarryOf(const AirShow::PlaneOut& P, const std::vector<AirShow::PlaneOut>& All)
		{
			if (!P.bFighter || P.Target < 0) return nullptr;
			for (const AirShow::PlaneOut& Q : All)
			{
				if (Q.Key == P.Target) return Q.bShown && !Q.bFalling && !Q.bOnGround ? &Q : nullptr;
			}
			return nullptr;
		}

		double Ease(double U)
		{
			U = std::clamp(U, 0.0, 1.0);
			return U * U * (3.0 - 2.0 * U);
		}

		AirShow::Vec Level(const AirShow::Vec& V, const AirShow::Vec& Otherwise)
		{
			const AirShow::Vec Flat(V.X, V.Y, 0.0);
			return Flat.Length() > 1e-6 ? Flat.Unit() : Otherwise;
		}

		bool Flying(const AirShow::Group& G)
		{
			return G.Doing != AirShow::Act::Down && G.Doing != AirShow::Act::Idle && G.Alt > 150.0;
		}
	}

	double HeadOn(const AirShow::PlaneOut& Fighter, const std::vector<AirShow::PlaneOut>& All)
	{
		const AirShow::PlaneOut* Quarry = QuarryOf(Fighter, All);
		if (!Quarry || Quarry->bFighter) return 0.0;
		const AirShow::Vec Mine = WayOf(Fighter), Its = WayOf(*Quarry);
		const AirShow::Vec Gap = Quarry->At - Fighter.At;
		const double Apart = Gap.Length();
		if (Apart < 1.0) return 0.0;
		// (flying the other way to it, and out ahead of it)
		const double Against = std::max(0.0, -Mine.Dot(Its));
		const double Ahead = std::max(0.0, -Gap.Dot(Its) / Apart);
		return Against * Ahead;
	}

	Subject ChooseRide(const std::vector<AirShow::PlaneOut>& Planes, const std::vector<AirShow::PlaneOut>& All, const AirShow::Vec& Near, int Avoid)
	{
		Subject Best;
		double BestScore = 1e18;
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (!P.bShown || P.bOnGround || P.bFalling || P.Key == Avoid) continue;
			const AirShow::PlaneOut* Quarry = QuarryOf(P, All);
			if (!Quarry) continue;
			const AirShow::Vec Gap = Quarry->At - P.At;
			const double Apart = Gap.Length();
			// (within 2.5 km of it, and the nearer its nose is pointed at it the better: the quarry ahead of the eye that
			// rides behind it, or soon to be as it turns in)
			if (Apart > 2500.0 || Apart < 1.0) continue;
			const double Pointed = Gap.Dot(WayOf(P)) / Apart;
			const AirShow::Vec Off = P.At - Near;
			// (a bomber before any fighter, however near: the raid's attackers are the picture; head-on most of all)
			const double Score = Apart + (P.bFiring ? 0.0 : 400.0) + 900.0 * (1.0 - Pointed) + (Quarry->bFighter ? 5000.0 : 0.0) - 1200.0 * HeadOn(P, All) + 0.1 * Off.Length();
			if (Score < BestScore)
			{
				BestScore = Score;
				Best.Plane = P.Key;
				Best.Other = P.Target;
			}
		}
		return Best.Plane >= 0 ? Best : Choose(Planes, std::vector<int>(), Near, Avoid);
	}

	std::vector<int> RideLine(const std::vector<AirShow::PlaneOut>& Planes, int Group)
	{
		std::vector<int> Line;
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (P.Group == Group && P.bShown && !P.bOnGround && !P.bFalling) Line.push_back(P.Key);
		}
		std::sort(Line.begin(), Line.end());
		return Line;
	}

	int RideStep(const std::vector<AirShow::PlaneOut>& Planes, int Group, int Current, int Step)
	{
		const std::vector<int> Line = RideLine(Planes, Group);
		if (Line.empty()) return -1;
		if (Step == 0)
		{
			return std::binary_search(Line.begin(), Line.end(), Current) ? Current : Line.front();
		}
		if (Step > 0)
		{
			const auto After = std::upper_bound(Line.begin(), Line.end(), Current);
			return After == Line.end() ? Line.front() : *After;
		}
		const auto Before = std::lower_bound(Line.begin(), Line.end(), Current);
		return Before == Line.begin() ? Line.back() : *(Before - 1);
	}

	std::vector<int> RideSquadrons(const std::vector<Tag>& Tags, const std::vector<AirShow::PlaneOut>& Planes)
	{
		std::vector<int> Out;
		for (int Pass = 0; Pass < 2; ++Pass)
		{
			for (const Tag& T : Tags)
			{
				if (T.bMine != (Pass == 0) || T.bGone) continue;
				if (!RideLine(Planes, T.Id).empty()) Out.push_back(T.Id);
			}
		}
		return Out;
	}

	int RideSquadronStep(const std::vector<Tag>& Tags, const std::vector<AirShow::PlaneOut>& Planes, int Current, int Step)
	{
		const std::vector<int> Ones = RideSquadrons(Tags, Planes);
		if (Ones.empty()) return -1;
		const auto At = std::find(Ones.begin(), Ones.end(), Current);
		if (At == Ones.end()) return Step < 0 ? Ones.back() : Ones.front();
		const int N = static_cast<int>(Ones.size());
		const int Here = static_cast<int>(At - Ones.begin());
		return Ones[static_cast<size_t>(((Here + (Step < 0 ? -1 : 1)) % N + N) % N)];
	}

	std::string RideCount(const std::vector<AirShow::PlaneOut>& Planes, int Group, int Current, int Strength)
	{
		const std::vector<int> Line = RideLine(Planes, Group);
		const auto At = std::find(Line.begin(), Line.end(), Current);
		if (At == Line.end()) return std::string();
		if (Strength > static_cast<int>(Line.size())) return "One of " + std::to_string(Strength) + " aircraft";
		return "Aircraft " + std::to_string(At - Line.begin() + 1) + " of " + std::to_string(Line.size());
	}

	bool CrowdOf(const std::vector<AirShow::PlaneOut>& Planes, const std::vector<int>& Groups, double Reach, int& Anchor, AirShow::Vec& Middle)
	{
		std::vector<const AirShow::PlaneOut*> In;
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (P.bShown && !P.bFalling && !P.bOnGround && std::find(Groups.begin(), Groups.end(), P.Group) != Groups.end())
			{
				In.push_back(&P);
			}
		}
		if (In.empty())
		{
			Anchor = -1;
			return false;
		}
		const double Reach2 = Reach * Reach;
		auto Near = [Reach2](const AirShow::PlaneOut& A, const AirShow::PlaneOut& B)
		{
			const AirShow::Vec Off = B.At - A.At;
			return Off.Dot(Off) <= Reach2;
		};
		const AirShow::PlaneOut* Best = nullptr;
		const AirShow::PlaneOut* Held = nullptr;
		int Most = -1, HeldCount = 0;
		for (const AirShow::PlaneOut* A : In)
		{
			int Around = 0;
			for (const AirShow::PlaneOut* B : In)
			{
				Around += Near(*A, *B) ? 1 : 0;
			}
			if (Around > Most)
			{
				Most = Around;
				Best = A;
			}
			if (A->Key == Anchor)
			{
				Held = A;
				HeldCount = Around;
			}
		}
		if (Held && HeldCount * 4 >= Most * 3)
		{
			Best = Held;
		}
		Anchor = Best->Key;
		AirShow::Vec Sum;
		int Count = 0;
		for (const AirShow::PlaneOut* B : In)
		{
			if (Near(*Best, *B))
			{
				Sum += B->At;
				++Count;
			}
		}
		Middle = Sum * (1.0 / std::max(Count, 1));
		return true;
	}

	namespace
	{
		/** A critically damped ease over Real seconds of what is still to go (Off, from where it is wanted) and its
		 * speed (Vel): about three fifths of the way in Ease seconds and nine tenths in twice it, never past, and its
		 * speed never stepping. */
		template <typename T>
		void Settle(T& Off, T& Vel, double Real, double Ease)
		{
			const double W = 2.0 / std::max(Ease, 1e-3);
			const double Fall = std::exp(-W * std::max(Real, 0.0));
			const T Lead = Vel + Off * W;
			Off = (Off + Lead * Real) * Fall;
			Vel = (Vel - Lead * (W * Real)) * Fall;
		}

		/** An aircraft's weight in a ring of Reach metres about a point it is Far from: 1 well inside, 0 well outside,
		 * eased between over Overview::Soft metres either side of the ring. */
		double InRing(double Far, double Reach)
		{
			const double X = std::clamp((Reach + Overview::Soft - Far) / (2.0 * Overview::Soft), 0.0, 1.0);
			return X * X * (3.0 - 2.0 * X);
		}
	}

	double Overview::Near(double Far, double Radius)
	{
		const double X = Far / std::max(Radius, 1.0);
		return 1.0 / (1.0 + X * X * X * X);
	}

	bool Overview::ZoomEase(double& Shown, double& Vel, double Want, double Real)
	{
		// (eased in the distance's logarithm, so that a notch out or in is the same glide near or far, over its own
		// ZoomEaseS: the framing's AwayEase was slow and floaty for a hand on the wheel, a notch 95% there in 2.4 s; and
		// never faster than ZoomMost, so that a spin of many notches glides at an even pace instead of lurching)
		const double Was = std::log(std::max(Shown, 1e-3) / std::max(Want, 1e-3));
		double Gone = Was;
		Settle(Gone, Vel, Real, ZoomEaseS);
		const double Most = ZoomMost * std::max(Real, 0.0);
		Gone = Was + std::clamp(Gone - Was, -Most, Most);
		Vel = std::clamp(Vel, -ZoomMost, ZoomMost);
		if (std::fabs(Gone) < 1e-4 && std::fabs(Vel) < 1e-3)
		{
			Shown = Want;
			Vel = 0.0;
			return true;
		}
		Shown = Want * std::exp(Gone);
		return false;
	}

	double Overview::TypeAwayOf(double Span)
	{
		const double Heavy = std::clamp((Span - 24.0) / 2.0, 0.0, 1.0);
		const double Pixels = 45.0 + 25.0 * Heavy * Heavy * (3.0 - 2.0 * Heavy);
		return std::clamp(Span * 1920.0 / (Pixels * 2.0 * std::tan(27.5 * 3.14159265358979323846 / 180.0)), 250.0, 1500.0);
	}

	Overview::Aim Overview::Step(const std::vector<AirShow::PlaneOut>& Planes, const std::vector<int>& Picked, double Real, int& Anchor, bool bCut, double Framed)
	{
		if (bCut)
		{
			Fade.clear();
			Prev.clear();
			Weight.clear();
			bStarted = bGiven = bMid = bFocus = false;
			LastAnchor = -1;
			InMid.clear();
			InClose.clear();
			Away = -1.0;
			AwayVel = 0.0;
			Off = OffVel = AirShow::Vec();
			Pace = 0.0;
			Radius = Tight;
		}
		Carry = AirShow::Vec();
		// (each aircraft's share of its weight: eased in while it flies, is drawn and is of the groups looked at, eased
		// out once it is not; all in at once on a cut)
		const double Ease = std::clamp(Real / FadeS, 0.0, 1.0);
		std::map<int, double> Shares;
		for (const AirShow::PlaneOut& P : Planes)
		{
			const bool bIn = P.bShown && !P.bFalling && !P.bOnGround && std::find(Picked.begin(), Picked.end(), P.Group) != Picked.end();
			const auto It = Fade.find(P.Key);
			const double Was = It != Fade.end() ? It->second : (!bStarted && bIn ? 1.0 : 0.0);
			const double Share = bIn ? std::min(1.0, Was + Ease) : std::max(0.0, Was - Ease);
			if (Share > 0.0) Shares[P.Key] = Share;
		}
		Fade.swap(Shares);
		bStarted = true;
		Aim A;
		auto Frame = [this, Real, &A](double Wanted)
		{
			if (Away < 0.0) Away = Wanted;
			double Gone = Away - Wanted;
			Settle(Gone, AwayVel, Real, AwayEase);
			Away = Wanted + Gone;
			A.TypeAway = Away;
		};
		AirShow::Vec Crowd;
		const AirShow::PlaneOut* Held = nullptr;
		if (CrowdOf(Planes, Picked, Reach, Anchor, Crowd))
		{
			for (const AirShow::PlaneOut& P : Planes)
			{
				if (P.Key == Anchor) Held = &P;
			}
		}
		if (!Held)
		{
			Prev.clear();
			Weight.clear();
			bMid = bFocus = false;
			Frame(800.0);
			return A;
		}
		// The crowd's middle, each aircraft by its weight in the ring: about its middle as it was the last frame while
		// any of its aircraft are still about it, else about the anchor; a move to another crowd when the anchor is
		// one far from it. (About the anchor itself each frame, a change of anchor to another aircraft of the same
		// crowd, a few hundred metres off, moved the middle as far in one frame: 6 times in the raid's busiest forty
		// seconds at x4. Moved whenever the one anchor flew more than Reach from the middle, at the Hampshire raid's
		// end at x10, its few aircraft spread over kilometres, the look jumped 2 km 12 times a real minute)
		double Around = 0.0;
		if (bMid)
		{
			for (const AirShow::PlaneOut& P : Planes)
			{
				const auto Share = Fade.find(P.Key);
				if (Share != Fade.end()) Around += Share->second * InRing((P.At - LastMid).Length(), Reach);
			}
		}
		const bool bMoved = !bMid || Around < 0.5 || (Held->Key != LastAnchor && (Held->At - LastMid).Length() >= Reach);
		const AirShow::Vec About = bMoved ? Held->At : LastMid;
		LastAnchor = Held->Key;
		// (and each aircraft's weight in a ring eased in time as well, in or out over RingS real seconds: at x10 a
		// fighter crosses the soft edge of the look's ring in a tenth of a real second, and the middle jumped 12 m rms
		// in 0.4 s; on a move to another crowd every weight is as it is at once)
		if (bMoved)
		{
			InMid.clear();
			InClose.clear();
		}
		const double RingStep = std::clamp(Real / RingS, 0.0, 1.0);
		auto Eased = [RingStep](std::map<int, double>& Was, std::map<int, double>& Now, int Key, double Target)
		{
			const auto It = Was.find(Key);
			const double From = It != Was.end() ? It->second : Target;
			const double To = From + std::clamp(Target - From, -RingStep, RingStep);
			Now[Key] = To;
			return To;
		};
		std::map<int, double> MidNow;
		AirShow::Vec Mid;
		double MidWeight = 0.0;
		for (const AirShow::PlaneOut& P : Planes)
		{
			const auto Share = Fade.find(P.Key);
			if (Share == Fade.end()) continue;
			const double W = Share->second * Eased(InMid, MidNow, P.Key, InRing((P.At - About).Length(), Reach));
			Mid += P.At * W;
			MidWeight += W;
		}
		InMid.swap(MidNow);
		Mid = MidWeight > 1e-9 ? Mid * (1.0 / MidWeight) : Held->At;
		LastMid = Mid;
		bMid = true;
		// The look's own knot of the crowd: the middle of its aircraft about a point (Centre), each by how near it is
		// (Near), carried each frame by their travel and drawn on to that middle over CentreEase. So it stays on the
		// knot it is on, a few aircraft or one, and goes over to a bigger one near it as the point is drawn there, never
		// in a step. (The middle of those within 350 m of the crowd's middle, and with fewer than two there the one
		// nearest it, stepped as that one changed: at the Hampshire raid's end at x4 by 700 m and more, the look
		// panning over empty sky after it twice a real minute, 520 m behind what it was after at the 95th percentile)
		if (bMoved || !bFocus) Centre = Held->At;
		AirShow::Vec Travel;
		{
			double TravelWeight = 0.0;
			for (const AirShow::PlaneOut& P : Planes)
			{
				const auto Was = Prev.find(P.Key);
				if (Was == Prev.end()) continue;
				double W = 0.0;
				if (!bMoved && bFocus)
				{
					const auto It = Weight.find(P.Key);
					W = It != Weight.end() ? It->second : 0.0;
				}
				else
				{
					const auto Share = Fade.find(P.Key);
					W = Share != Fade.end() ? Share->second * Near((P.At - Centre).Length(), Radius) : 0.0;
				}
				Travel += (P.At - Was->second) * W;
				TravelWeight += W;
			}
			Travel = TravelWeight > 1e-9 ? Travel * (1.0 / TravelWeight) : AirShow::Vec();
		}
		if (!bMoved && bFocus) Centre += Travel;
		// (the knot as wide as its aircraft fly in KnotS real seconds, Tight at the least and Reach at the most: at x10 a
		// fighter crosses a knot 350 m wide in a third of a real second, and its middle swung 200 m and more either way
		// twice a second as the dive bombers went down through it over Midway)
		{
			const double Speed = Real > 1e-6 ? Travel.Length() / Real : Pace;
			Pace = bMoved || !bFocus ? Speed : Pace + (Speed - Pace) * (1.0 - std::exp(-std::max(Real, 0.0) / PaceEase));
			Radius = std::clamp(Pace * KnotS, Tight, Reach);
		}
		std::map<int, double> CloseNow, WeightNow;
		AirShow::Vec Knot;
		double KnotWeight = 0.0, SpanSum = 0.0, SpanWeight = 0.0;
		for (const AirShow::PlaneOut& P : Planes)
		{
			const auto Share = Fade.find(P.Key);
			if (Share == Fade.end()) continue;
			const auto Ring = InMid.find(P.Key);
			const double InCrowd = Ring != InMid.end() ? Ring->second : 0.0;
			const double W = Share->second * InCrowd * Eased(InClose, CloseNow, P.Key, Near((P.At - Centre).Length(), Radius));
			if (W > 0.0)
			{
				WeightNow[P.Key] = W;
				Knot += P.At * W;
				KnotWeight += W;
			}
			const double Ws = Share->second * InRing((P.At - Mid).Length(), Reach);
			SpanSum += Ws * (P.Span > 1.0 ? P.Span : 12.0);
			SpanWeight += Ws;
		}
		InClose.swap(CloseNow);
		Weight.swap(WeightNow);
		const AirShow::Vec Focus = KnotWeight > 1e-9 ? Knot * (1.0 / KnotWeight) : Held->At;
		Centre += (Focus - Centre) * (1.0 - std::exp(-std::max(Real, 0.0) / CentreEase));
		// (the look goes with the knot: its aircraft's travel and its middle's own drift as they turn, close up or part,
		// up to DriftLeast metres a real second and DriftShare of their speed; past that, a move to another crowd or a
		// knot's aircraft all gone, the rest is eased, Look. Gone after only at the aircraft's travel, and the rest eased,
		// at x10 the look trailed what it was after by 100 m and more in a third to a half of the frames over the set
		// pieces and the busiest seconds)
		if (bFocus && !bMoved)
		{
			const AirShow::Vec Drift = Focus - (LastFocus + Travel);
			const double Most = (DriftLeast + DriftShare * Travel.Length() / std::max(Real, 1e-6)) * std::max(Real, 0.0);
			const double Far = Drift.Length();
			Carry = Travel + (Far > Most ? Drift * (Most / Far) : Drift);
		}
		else Carry = Travel;
		LastFocus = Focus;
		bFocus = true;
		Prev.clear();
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (Fade.count(P.Key)) Prev[P.Key] = P.At;
		}
		A.bFound = true;
		A.Focus = Focus;
		A.Span = SpanWeight > 1e-9 ? SpanSum / SpanWeight : 12.0;
		Frame(Framed > 0.0 ? Framed : TypeAwayOf(A.Span));
		return A;
	}

	AirShow::Vec Overview::Look(const AirShow::Vec& Was, const AirShow::Vec& Wanted, double Real)
	{
		// (the look is what it is after and an offset: the offset kept as it was while the look goes with the knot of
		// aircraft it is on (Step's Carry), any of the way it does not go added to it, and the offset eased away,
		// critically damped over LookEase, so that neither the look nor its speed steps. A look set otherwise since
		// this one's last, a picture's or a cut's, starts from where it is, going with what it is after. The speed it
		// goes with is eased over CarryEase real seconds: taken as it was each frame, the look shook with the knot's
		// travel frame to frame, at x10 on a Mac's uneven frames 15 pixels at the 99th percentile over the raid's
		// steps; eased over 0.15 s it trailed the Hampshire raid's last He111s through their turns by 110 m)
		const AirShow::Vec Rate = Real > 1e-6 ? Carry * (1.0 / Real) : CarryVel;
		if (!bGiven || (Was - Given).Length() > 0.01)
		{
			Off = Was - Wanted;
			OffVel = AirShow::Vec();
			CarryVel = Rate;
		}
		else
		{
			CarryVel += (Rate - CarryVel) * (1.0 - std::exp(-std::max(Real, 0.0) / CarryEase));
			Off = Was + CarryVel * Real - Wanted;
		}
		Carry = AirShow::Vec();
		Settle(Off, OffVel, Real, LookEase);
		Given = Wanted + Off;
		bGiven = true;
		return Given;
	}

	bool Flyover::Begin(const std::map<int, AirShow::Group>& Groups, double InTargetX, double InTargetY, bool bHarbour)
	{
		TargetX = InTargetX;
		TargetY = InTargetY;
		bOverHarbour = bHarbour;
		Raid = Guard = -1;
		bUnseen = false; // (BeginHome's, after this, where no raid is found)
		bGrand = false; // (BeginGrand's, after this: the row flyGrandOpen)
		bClimb = false; // (the climb's shot is BeginClimb's, after this: the row flyClimbShot)
		bScramble = false;
		ClimbGround = {};
		ClimbSlots.clear();
		Last.clear();
		Leads.clear();
		Fallen.clear();
		Shifts.clear();
		Middles.clear();
		Trios.clear();
		Stands.clear();
		RaidSide = 0.0;
		// (the raid: the raider's biggest bomber formation in the air; its biggest of any kind if it has no bombers up)
		int MostRaid = -1, MostAny = -1, Any = -1;
		for (const auto& Pair : Groups)
		{
			const AirShow::Group& G = Pair.second;
			if (G.Side != 0 || !Flying(G)) continue;
			const int Size = std::max(G.N, G.Figures);
			if (!G.bFighter && Size > MostRaid)
			{
				MostRaid = Size;
				Raid = G.Id;
			}
			if (Size > MostAny)
			{
				MostAny = Size;
				Any = G.Id;
			}
		}
		if (Raid < 0) Raid = Any;
		if (Raid < 0) return false;
		const AirShow::Group& R = Groups.at(Raid);
		RaidAt = AirShow::Vec(R.X, R.Y, R.Alt);
		Toward = Level(RaidAt - AirShow::Vec(TargetX, TargetY, 0.0), AirShow::Vec(0.0, 1.0, 0.0));
		// (the guard: the defender's biggest fighter formation up)
		int MostGuard = -1;
		for (const auto& Pair : Groups)
		{
			const AirShow::Group& G = Pair.second;
			if (G.Side != 1 || !G.bFighter || !Flying(G)) continue;
			const int Size = std::max(G.N, G.Figures);
			if (Size > MostGuard)
			{
				MostGuard = Size;
				Guard = G.Id;
			}
		}
		return true;
	}

	bool Flyover::BeginHome(const std::map<int, AirShow::Group>& Groups)
	{
		if (Raid >= 0) return false;
		// (his fighters: the biggest formation up, else the biggest that waits on its field)
		const AirShow::Group *Up = nullptr, *Waits = nullptr;
		for (const auto& Pair : Groups)
		{
			const AirShow::Group& G = Pair.second;
			if (G.Side == 0) return false;
			if (!G.bFighter || G.Doing == AirShow::Act::Down) continue;
			const AirShow::Group*& Most = Flying(G) ? Up : Waits;
			if (!Most || std::max(G.N, G.Figures) > std::max(Most->N, Most->Figures)) Most = &G;
		}
		const AirShow::Group* Mine = Up ? Up : Waits;
		if (!Mine) return false;
		bUnseen = true;
		Guard = Up ? Up->Id : -1;
		// (nobody knows yet where the raid comes from: the look lifts toward the squadron the next shot shows)
		Toward = Level(AirShow::Vec(Mine->X, Mine->Y, 0.0) - AirShow::Vec(TargetX, TargetY, 0.0), AirShow::Vec(0.0, 1.0, 0.0));
		RaidAt = AirShow::Vec(TargetX, TargetY, 0.0) + Toward * UnseenOff + AirShow::Vec(0.0, 0.0, UnseenHigh);
		return true;
	}

	const AirShow::Group* Flyover::Find(const std::map<int, AirShow::Group>& Groups, int Id) const
	{
		const auto It = Groups.find(Id);
		if (It != Groups.end() && It->second.Doing != AirShow::Act::Down)
		{
			Last[Id] = It->second;
			return &It->second;
		}
		const auto Kept = Last.find(Id);
		return Kept != Last.end() ? &Kept->second : nullptr;
	}

	bool Flyover::BeginGrand(const std::vector<AirShow::PlaneOut>& Planes, const AirShow::Vec& Sun, double CloudTop)
	{
		bGrand = Raid >= 0 && Grand.Begin(Planes, Raid, Sun, CloudTop);
		return bGrand;
	}

	Flyover::Shot Flyover::At(double T, const std::map<int, AirShow::Group>& Groups, const std::vector<AirShow::PlaneOut>& Planes) const
	{
		// (once the shots are over, the last pose of the last one, for the scene's glide)
		const bool bOver = T >= Length();
		T = std::clamp(T, 0.0, Length() - 1e-3);
		const AirShow::Vec Up(0.0, 0.0, 1.0);
		const AirShow::Vec Target(TargetX, TargetY, 0.0);
		Shot Out;
		// What it comes for: from beyond the target, the far side from the raid, pushing in from 2.6 km to 1.9 km and
		// down from 650 m to 520 m, the look lifting from the target toward the raid. Over a harbour the look lifts no
		// further than holds the target HarbourLow degrees under the picture's middle, in its lower third (the art
		// director on build 1750's Oahu frame: the hills had pushed Ford Island and the ships off the picture's foot).
		auto OverTarget = [&](double Into)
		{
			const double S = Ease(Into / TargetLong);
			Out.Eye = Target - Toward * (2600.0 - 700.0 * S) + Up * (650.0 - 130.0 * S);
			const AirShow::Vec From = Target + Up * 40.0;
			const AirShow::Vec To = Target + Toward * 3500.0 + Up * std::clamp(RaidAt.Z * 0.35, 300.0, 1500.0);
			Out.Look = From + (To - From) * S;
			if (bOverHarbour)
			{
				const AirShow::Vec Way = Out.Look - Out.Eye, ToTarget = Target - Out.Eye;
				const double Flat = std::hypot(Way.X, Way.Y);
				const double Most = std::atan2(ToTarget.Z, std::hypot(ToTarget.X, ToTarget.Y)) + HarbourLow * Pi / 180.0;
				if (Flat > 1e-6 && std::atan2(Way.Z, Flat) > Most)
				{
					const double Far = Way.Length();
					Out.Look = Out.Eye + AirShow::Vec(Way.X / Flat * std::cos(Most), Way.Y / Flat * std::cos(Most), std::sin(Most)) * Far;
				}
			}
			Out.Index = 1;
		};
		// The raid's and the guard's shots: from above and just behind three of the formation's planes, looking down
		// Down degrees at them (RaidLookDown, LookDown) so the sea or the cloud deck is behind them, near enough that each
		// of the three is about Share of the picture's width; pushing in from 1.2 times that to 0.9 as the shot runs, and
		// swinging in behind them from out on one side. The guard's three are its lead: the plane furthest ahead as the
		// shot begins and the two nearest it (they fly some 30 to 150 m behind the slots their group's place gives). The
		// raid's are its trailing element (bTrail: the plane furthest back and the two nearest it), so the whole raid
		// stretches ahead of them toward the horizon in its vics (the art director on build 1760: three planes alone do
		// not read as a raid). With none of them up, the group's first three slots.
		auto Behind = [&](const AirShow::Group& G, double Side, double S, int Index, double DownDegrees, bool bTrail, double Share)
		{
			const AirShow::Vec Ahead(std::sin(G.Face), std::cos(G.Face), 0.0), Right(std::cos(G.Face), -std::sin(G.Face), 0.0);
			std::vector<int>& Three = Leads[G.Id];
			if (Three.empty())
			{
				// (the plane furthest ahead, or furthest back, and the two nearest it: its own element, a vic of three,
				// not three planes strung across the formation's front. One whose element is not with it, its second
				// nearest more than twice as far as the group's own spacing (the middle of every plane's second nearest),
				// is passed over for the next: a fighter group's last flight may be a pair strung out a kilometre behind
				// the rest, and three planes taken across two flights put the eye among them, looking at empty sky; the
				// shakeout of the campaign's fight for the sky, 23 November. The set pieces' first plane always passes.)
				const double Sense = bTrail ? -1.0 : 1.0;
				std::vector<const AirShow::PlaneOut*> Mine;
				for (const AirShow::PlaneOut& P : Planes)
				{
					if (P.Group == G.Id && P.bShown && !P.bFalling) Mine.push_back(&P);
				}
				// (furthest ahead first, or furthest back; the first seen first among equals, as before)
				std::stable_sort(Mine.begin(), Mine.end(), [&](const AirShow::PlaneOut* A, const AirShow::PlaneOut* B) { return Sense * Ahead.Dot(A->At) > Sense * Ahead.Dot(B->At); });
				auto Nearest = [&Mine](const AirShow::PlaneOut* Of)
				{
					std::vector<std::pair<double, int>> Order;
					for (const AirShow::PlaneOut* P : Mine) Order.push_back({ (P->At - Of->At).Length(), P->Key });
					std::sort(Order.begin(), Order.end());
					return Order;
				};
				size_t Pick = 0;
				if (Mine.size() >= 3)
				{
					std::vector<double> Seconds;
					for (const AirShow::PlaneOut* P : Mine) Seconds.push_back(Nearest(P)[2].first);
					std::vector<double> Sorted = Seconds;
					std::nth_element(Sorted.begin(), Sorted.begin() + Sorted.size() / 2, Sorted.end());
					const double Spacing = Sorted[Sorted.size() / 2];
					while (Pick < Mine.size() && Seconds[Pick] > 2.0 * Spacing) ++Pick;
					if (Pick == Mine.size()) Pick = 0;
				}
				if (!Mine.empty())
				{
					const std::vector<std::pair<double, int>> Order = Nearest(Mine[Pick]);
					for (size_t K = 0; K < Order.size() && K < 3; ++K) Three.push_back(Order[K].second);
				}
				if (bTrail)
				{
					// (the raid's middle as the shot begins, kept in the group's own frame, ahead, right and up of its
					// place: the look rides it with the group, and never hops as a plane drops out)
					AirShow::Vec Sum;
					int Count = 0;
					for (const AirShow::PlaneOut& P : Planes)
					{
						if (P.Group == G.Id && P.bShown && !P.bFalling)
						{
							Sum = Sum + P.At;
							++Count;
						}
					}
					const AirShow::Vec Off = Count > 0 ? Sum * (1.0 / Count) - AirShow::Vec(G.X, G.Y, G.Alt) : AirShow::Vec();
					Middles[G.Id] = AirShow::Vec(Ahead.Dot(Off), Right.Dot(Off), Off.Z);
					// (and where each of the three flies off their own middle, kept the same way: the look is held to
					// these, so it does not hop as one of them drops out)
					std::vector<AirShow::Vec>& Trio = Trios[G.Id];
					Trio.clear();
					AirShow::Vec Mid;
					for (const AirShow::PlaneOut& P : Planes)
					{
						if (P.bShown && std::find(Three.begin(), Three.end(), P.Key) != Three.end())
						{
							Trio.push_back(P.At);
							Mid = Mid + P.At;
						}
					}
					for (AirShow::Vec& Each : Trio)
					{
						const AirShow::Vec From = Each - Mid * (1.0 / Trio.size());
						Each = AirShow::Vec(Ahead.Dot(From), Right.Dot(From), From.Z);
					}
				}
			}
			AirShow::Vec Lead, Was;
			double Span = 0.0;
			int Found = 0, FoundWas = 0;
			// (a lead plane going down leaves the aim where its fellows fly: it is never followed down; the pre-check on round 8.
			// And the aim does not hop as it drops out: Was is the middle with the planes that began to fall this frame
			// still counted, and the aim keeps that much off the flying leads' middle from then on; the pre-check on round 10)
			std::vector<int>& Fell = Fallen[G.Id];
			AirShow::Vec& Shift = Shifts[G.Id];
			for (const AirShow::PlaneOut& P : Planes)
			{
				if (!P.bShown || std::find(Three.begin(), Three.end(), P.Key) == Three.end())
				{
					continue;
				}
				const bool bNewly = P.bFalling && std::find(Fell.begin(), Fell.end(), P.Key) == Fell.end();
				if (!P.bFalling)
				{
					Lead = Lead + P.At;
					Span += P.Span;
					++Found;
				}
				if (!P.bFalling || bNewly)
				{
					Was = Was + P.At;
					++FoundWas;
				}
				if (bNewly)
				{
					Fell.push_back(P.Key);
				}
			}
			if (Found > 0)
			{
				Lead = Lead * (1.0 / Found);
				Span /= Found;
				if (FoundWas > Found)
				{
					Shift = Shift + Was * (1.0 / FoundWas) - Lead;
				}
				Lead = Lead + Shift;
			}
			else
			{
				Lead = (AirShow::SlotOf(G, 0) + AirShow::SlotOf(G, 1) + AirShow::SlotOf(G, 2)) * (1.0 / 3.0);
				Span = AirShow::ShapeOf(G.Model, G.bFighter).Span;
			}
			const double Close = Span / (2.0 * std::tan(Lens * 0.5 * Pi / 180.0) * Share);
			double Near = Close;
			// (the raid's three wider than the picture holds at that size, a fighter sweep's loose flights some 400 m
			// across against a bomber vic's 100: the eye stands back until each is within RaidAside of the look, so the
			// raid is framed smaller rather than lost; the shakeout of the campaign's fight for the sky, 23 November.
			// A bomber raid's three always fit, and its shot is as it was)
			if (bTrail)
			{
				const auto Spread = Trios.find(G.Id);
				if (Spread != Trios.end())
				{
					double Aside = 0.0, Deep = 0.0;
					for (const AirShow::Vec& Each : Spread->second)
					{
						Aside = std::max(Aside, std::fabs(Each.Y));
						Deep = std::max(Deep, std::fabs(Each.X));
					}
					Near = std::max(Near, Aside * 1.15 / std::tan(RaidAside * Pi / 180.0) + Deep);
				}
			}
			const double Down = DownDegrees * Pi / 180.0;
			// (the eye and the look with the push-in S of the way run: Back, how many times Near the eye stands off, the
			// push-in itself no longer for it; On, how far the raid's look goes on toward the raid's middle)
			auto Pose = [&](double Into, double Back, double On, AirShow::Vec& Eye, AirShow::Vec& Look)
			{
				const double Pull = Near * (1.2 - 0.3 * Into) + (Back > 1.0 ? Near * 0.9 * (Back - 1.0) : 0.0);
				Eye = Lead - Ahead * (Pull * std::cos(Down)) + Up * (Pull * std::sin(Down)) + Right * (Side * Near * 0.3 * (1.0 - Into));
				Look = Lead;
				// (the raid's shot looks on along the raid, square across at its middle and RaidLookOn of the way ahead to it,
				// the eye still Down degrees over its trailing three: they stand low in the picture and the rest recede ahead
				// of them toward the horizon)
				const auto Middle = Middles.find(G.Id);
				if (bTrail && Middle != Middles.end())
				{
					const AirShow::Vec& M = Middle->second;
					const AirShow::Vec OnTo = AirShow::Vec(G.X, G.Y, G.Alt) + Ahead * M.X + Right * M.Y + Up * M.Z - Lead;
					const AirShow::Vec Across = Right * Right.Dot(OnTo);
					Look = Lead + Across + (OnTo - Across) * On;
					// (but never so far on that one of the three leaves the picture: the look is drawn back toward them
					// until each stands no more than RaidLow degrees under the picture's middle and RaidAside to its side)
					const auto Trio = Trios.find(G.Id);
					if (Trio != Trios.end() && !Trio->second.empty())
					{
						const AirShow::Vec Full = Look - Lead;
						const double TanLow = std::tan(RaidLow * Pi / 180.0), TanAside = std::tan(RaidAside * Pi / 180.0);
						auto Holds = [&](double K)
						{
							const AirShow::Vec Fw = (Lead + Full * K - Eye).Unit(Ahead);
							const AirShow::Vec Rt = AirShow::Vec(Fw.Y, -Fw.X, 0.0).Unit(Right);
							const AirShow::Vec Hi = Rt.Cross(Fw);
							for (const AirShow::Vec& Each : Trio->second)
							{
								const AirShow::Vec To = Lead + Ahead * Each.X + Right * Each.Y + Up * Each.Z - Eye;
								const double Deep = To.Dot(Fw);
								if (Deep <= 1.0 || -To.Dot(Hi) > Deep * TanLow || std::fabs(To.Dot(Rt)) > Deep * TanAside)
								{
									return false;
								}
							}
							return true;
						};
						if (!Holds(1.0))
						{
							double Kept = 0.0, Lost = 1.0;
							for (int Halving = 0; Halving < 16; ++Halving)
							{
								const double Half = 0.5 * (Kept + Lost);
								(Holds(Half) ? Kept : Lost) = Half;
							}
							Look = Lead + Full * Kept;
						}
					}
				}
			};
			double Back = 1.0, On = RaidLookOn;
			if (bTrail)
			{
				// (a big raid ran out of the picture: framed by the size of its trailing three alone, 24 of a box of 60
				// stood in it. As the shot begins the eye takes its stand, once: where it would stand as before if
				// RaidKept of the raid is in the picture from there, a second in and as the push-in ends, and else no
				// farther back than holds RaidHolds of it, the look going on up to the raid's middle where that takes less)
				const auto Had = Stands.find(G.Id);
				if (Had != Stands.end())
				{
					Back = Had->second.first;
					On = Had->second.second;
				}
				else
				{
					auto HeldOf = [&](double ABack, double AnOn)
					{
						double Least = 1.0;
						for (const double Into : { Ease(1.0 / RaidLong), 1.0 })
						{
							AirShow::Vec Eye, Look;
							Pose(Into, ABack, AnOn, Eye, Look);
							const AirShow::Vec Fw = (Look - Eye).Unit(Ahead);
							const AirShow::Vec Rt = AirShow::Vec(Fw.Y, -Fw.X, 0.0).Unit(Right);
							const AirShow::Vec Hi = Rt.Cross(Fw);
							const double Aside = std::tan(Lens * 0.5 * Pi / 180.0), High = std::tan(RaidHigh * Pi / 180.0);
							int Mine = 0, Held = 0;
							for (const AirShow::PlaneOut& P : Planes)
							{
								if (P.Group != G.Id || !P.bShown || P.bFalling) continue;
								const AirShow::Vec To = P.At - Eye;
								const double Deep = To.Dot(Fw);
								++Mine;
								Held += Deep > 1.0 && std::fabs(To.Dot(Rt)) < Deep * Aside && std::fabs(To.Dot(Hi)) < Deep * High ? 1 : 0;
							}
							if (Mine > 0) Least = std::min(Least, static_cast<double>(Held) / Mine);
						}
						return Least;
					};
					double Best = HeldOf(1.0, RaidLookOn);
					const bool bLost = Best < RaidKept;
					const double Most = RaidBack * Close / Near;
					for (double ABack = 1.0; bLost && Best < RaidHolds && ABack < Most + 1e-6; ABack += 0.05)
					{
						for (const double AnOn : { RaidLookOn, 0.75, 1.0 })
						{
							const double Now = HeldOf(ABack, AnOn);
							if (Now <= Best) continue;
							Best = Now;
							Back = ABack;
							On = AnOn;
							if (Best >= RaidHolds) break;
						}
					}
					Stands[G.Id] = { Back, On };
				}
			}
			Pose(S, Back, On, Out.Eye, Out.Look);
			Out.Index = Index;
		};
		const double RaidTill = RaidEnds();
		if (bGrand && T < RaidTill)
		{
			// The raid, grand: all of it (Battle/AirGrand). None of it left to show, its last pose stands.
			// (it is framed between the flyover's bars: RaidHigh)
			const AirGrand::Shot Big = Grand.At(T, Planes, std::tan(RaidHigh * Pi / 180.0) / std::tan(Lens * 0.5 * Pi / 180.0));
			Out.Eye = Big.Index >= 0 ? Big.Eye : RaidAt - Toward * 600.0 + Up * 150.0;
			Out.Look = Big.Index >= 0 ? Big.Look : RaidAt;
			Out.Wide = Big.Index >= 0 ? Big.Lens : Lens;
			Out.Index = 0;
		}
		else if (T < RaidTill)
		{
			// The raid (gone before its shot is over, its last pose stands); out on the side away from the target as the
			// shot begins.
			const AirShow::Group* R = Find(Groups, Raid);
			if (R)
			{
				// (the side taken once, as the shot begins: a raid flying straight at its target would otherwise swing the
				// eye across the formation as its heading wavers by a hundredth of a degree; the flight test on Bremen)
				if (RaidSide == 0.0)
				{
					const AirShow::Vec Right(std::cos(R->Face), -std::sin(R->Face), 0.0);
					RaidSide = Right.Dot(Target - AirShow::Vec(R->X, R->Y, R->Alt)) > 0.0 ? -1.0 : 1.0;
				}
				Behind(*R, RaidSide, Ease(T / RaidLong), 0, RaidLookDown, true, TrailShare);
			}
			else
			{
				Out.Eye = RaidAt - Toward * 600.0 + Up * 150.0;
				Out.Look = RaidAt;
				Out.Index = 0;
			}
		}
		else if (T < RaidTill + TargetLong)
		{
			OverTarget(T - RaidTill);
		}
		else if (bClimb && bScramble)
		{
			// The defence off its field (BeginClimb where it waits on the ground): from the right rear quarter of its last
			// section and above it, near enough that each of that section is ScrambleShare of the picture across at the
			// push-in's middle (from 1.15 to 0.9 of that), the look laid on the whole squadron (below), so that the stream
			// rises away across the picture. The eye rides with the last section; never in a cloud whose base lies over
			// the field, never nearer the ground under it than ScrambleEyeClear.
			const double Into = std::clamp(T - RaidTill - TargetLong, 0.0, ClimbLong);
			const int Sections = (static_cast<int>(ClimbSlots.size()) + ScramblePer - 1) / std::max(1, ScramblePer);
			const AirShow::Vec Rear = ScrambleLeader(Sections - 1, Into), Front = ScrambleLeader(0, Into);
			const AirShow::Vec Flat(std::sin(ClimbHeading), std::cos(ClimbHeading), 0.0), Right(std::cos(ClimbHeading), -std::sin(ClimbHeading), 0.0);
			const double Quarter = ScrambleQuarter * Pi / 180.0, Down = ScrambleLookDown * Pi / 180.0;
			const AirShow::Vec Seen = Flat * std::cos(Quarter) - Right * std::sin(Quarter);
			const double Near = ClimbSpan / (2.0 * std::tan(Lens * 0.5 * Pi / 180.0) * ScrambleShare);
			const double Far = Near * (1.15 - 0.25 * Ease(Into / ClimbLong));
			Out.Eye = Rear - Seen * (Far * std::cos(Down)) + Up * (Far * std::sin(Down));
			Out.Eye.Z = std::min(Out.Eye.Z, ClimbCeiling - ClimbUnderBase);
			Out.Eye.Z = std::max(Out.Eye.Z, (ClimbGround ? std::max(0.0, ClimbGround(Out.Eye.X, Out.Eye.Y)) : 0.0) + ScrambleEyeClear);
			// (the look: between the last section and the lead, then turned so that the squadron, each aircraft where it
			// is that moment, lies as far from the picture's left edge as from its right and as far from the upper bar as
			// from the lower. Aimed midway between the two leaders alone, the last section's wingmen, the nearest and so
			// the widest apart, lay on the lower bar and under it: Bremen's fours, 46 aircraft-frames of the shot's 1,272)
			const AirShow::Vec ToRear = (Rear - Out.Eye).Unit(Seen), ToFront = (Front - Out.Eye).Unit(Seen);
			const AirShow::Vec Aim = (ToRear + ToFront).Unit(Seen);
			const double Level = std::hypot(Aim.X, Aim.Y);
			AirShow::Vec Bent = Aim;
			if (Level > 1e-6)
			{
				const AirShow::Vec Aside(Aim.Y / Level, -Aim.X / Level, 0.0), Over(-Aim.X * Aim.Z / Level, -Aim.Y * Aim.Z / Level, Level);
				double Left = 1e9, RightMost = -1e9, Low = 1e9, High = -1e9;
				for (const AirShow::Vec& At : ScramblePlaces(Into))
				{
					const AirShow::Vec To = At - Out.Eye;
					const double Ahead = To.Dot(Aim);
					if (Ahead < 1.0) continue;
					const double Across = std::atan2(To.Dot(Aside), Ahead), Above = std::atan2(To.Dot(Over), Ahead);
					Left = std::min(Left, Across);
					RightMost = std::max(RightMost, Across);
					Low = std::min(Low, Above);
					High = std::max(High, Above);
				}
				if (Left <= RightMost) Bent = (Aim + Aside * std::tan(0.5 * (Left + RightMost)) + Over * std::tan(0.5 * (Low + High))).Unit(Aim);
			}
			Out.Look = Out.Eye + Bent * Far;
			Out.Index = 3;
		}
		else if (bClimb)
		{
			// The defence climbing (BeginClimb; never with a guard up): from its right rear quarter (ClimbQuarter off its
			// tail) and a little above (ClimbLookDown), so their wings show and not their edges (from under a climb as
			// steep as the look, each wing lay edge on: the test's drawings), their fours opened out across the picture
			// and the cloud or the ground under them, looking along the climb a little ahead; pushed in from 1.15 to 0.9 of
			// the distance at which its slots, as seen from there, fill ClimbShare of the lens across.
			const double Into = std::clamp(T - RaidTill - TargetLong, 0.0, ClimbLong);
			const double Gamma = std::asin(std::clamp(ClimbRate / ClimbSpeed, 0.0, 0.5));
			const AirShow::Vec Flat(std::sin(ClimbHeading), std::cos(ClimbHeading), 0.0), Right(std::cos(ClimbHeading), -std::sin(ClimbHeading), 0.0);
			const AirShow::Vec Way = Flat * std::cos(Gamma) + Up * std::sin(Gamma);
			const double Quarter = ClimbQuarter * Pi / 180.0;
			const AirShow::Vec Seen = Flat * std::cos(Quarter) - Right * std::sin(Quarter);
			const AirShow::Vec Sideways(Seen.Y, -Seen.X, 0.0);
			double Least = 0.0, Most = 0.0;
			AirShow::Vec Mid;
			for (const AirShow::Vec& Slot : ClimbSlots)
			{
				const AirShow::Vec Off = Right * Slot.X + Flat * Slot.Y + Up * Slot.Z;
				Least = std::min(Least, Off.Dot(Sideways));
				Most = std::max(Most, Off.Dot(Sideways));
				Mid = Mid + Off;
			}
			if (!ClimbSlots.empty()) Mid = Mid * (1.0 / static_cast<double>(ClimbSlots.size()));
			const AirShow::Vec Middle = ClimbFrom + Way * (ClimbSpeed * Into) + Mid;
			const double Wide = (Most - Least) + 2.0 * ClimbSpan;
			const double Fills = Wide / ClimbShare / (2.0 * std::tan(Lens * 0.5 * Pi / 180.0));
			const double Above = ClimbLookDown * Pi / 180.0, Under = ClimbLookUnder * Pi / 180.0;
			// (the cloud's base just over them, where the eye over them would stand at any moment of the shot: from under
			// them the whole shot, so the eye is never in the cloud and never jumps; from there their fours lie up the
			// picture as well as across it, and it stands ClimbUnderBack farther off)
			const bool bUnder = ClimbFrom.Z + Mid.Z + ClimbRate * ClimbLong + Fills * 1.15 * std::sin(Above) > ClimbCeiling - ClimbUnderBase;
			const double Far = Fills * (1.15 - 0.25 * Ease(Into / ClimbLong)) * (bUnder ? ClimbUnderBack : 1.0);
			Out.Eye = bUnder ? Middle - Seen * (Far * std::cos(Under)) - Up * (Far * std::sin(Under)) : Middle - Seen * (Far * std::cos(Above)) + Up * (Far * std::sin(Above));
			Out.Look = Middle + Way * (Far * 0.15);
			Out.Index = 3;
		}
		else
		{
			// The guard (gone before its shot, the target's last pose stands).
			const AirShow::Group* G = Find(Groups, Guard);
			if (G)
			{
				Behind(*G, 1.0, Ease((T - RaidTill - TargetLong) / GuardLong), 2, LookDown, false, LeadShare);
			}
			else
			{
				OverTarget(TargetLong);
			}
		}
		if (bOver)
		{
			Out.Index = -1;
		}
		return Out;
	}

	double KnotOf(const AirFeed::Top& Head, int MyIndex)
	{
		return KnotOf(Head, MyIndex, Head.Winner);
	}

	double KnotOf(const AirFeed::Top& Head, int MyIndex, const std::string& Winner)
	{
		double K = 0.5;
		if (Head.LostAtt + Head.LostDef > 0 || Head.Worth > 0.0)
		{
			// (the ratio has the rules' floors of 10 aircraft each way, so the first loss moves it a little, never flings it)
			const double X = std::isfinite(Head.Ratio) && Head.Ratio > 0.0 ? Head.Ratio : 1.0;
			K = X / (1.0 + X);
			if (MyIndex == 1) K = 1.0 - K; // (1 / x) / (1 + 1 / x)
		}
		if (Head.bOver)
		{
			// The stamp decides the side: a side that held the field won whatever the exchange said, and the knot settles past
			// the middle on its side (the ruling: "settles on the side the stamp names"). Since release 1.5 the stamp is the
			// after card's once it is read (Desk::Winner), so the bar never ends on the side the card then calls beaten.
			const int Won = AirFeed::SideOf(Winner);
			if (Won == MyIndex) K = std::max(K, 0.5 + KnotSettle);
			else if (Won == 1 - MyIndex) K = std::min(K, 0.5 - KnotSettle);
		}
		return std::min(0.98, std::max(0.02, K));
	}

	double KnotToCome(const AirFeed::Top& Head, int MyIndex, const std::string& Winner)
	{
		if (Head.bOver || !Head.bChance || Head.Worth > 0.0 || Head.bCut || Head.bRuined) return KnotOf(Head, MyIndex, Winner);
		return std::min(0.98, std::max(0.02, MyIndex == 0 ? Head.Chance : 1.0 - Head.Chance));
	}

	double KnotEase(double Shown, double Want, double Real)
	{
		if (!(Real > 0.0) || !std::isfinite(Want)) return Shown;
		return Shown + (Want - Shown) * (1.0 - std::exp(-std::min(Real, 0.1) / KnotLag));
	}

	// ---------------------------------------------------------------------------------------------------------------
	// The raid's countdown (release 2, row flyRaidClock).

	void RaidClock::Begin(const AirFeed::Sky& Board, int MyIndex, bool bSeen)
	{
		bSeenOnly = bSeen;
		TargetX = Board.TargetX;
		TargetY = Board.TargetY;
		TargetR = Board.TargetR > 0.0 ? Board.TargetR : 6000.0;
		FlakR = std::max(TargetR, Board.FlakR > 0.0 ? Board.FlakR : 12000.0);
		Scale = std::max(0.1, Board.Scale);
		Mine = MyIndex;
		Boxes.clear();
		ViewStep = 1.0;
		LastT = LastInFlak = -1.0;
		What = Part::None;
		LeftS = 0.0;
		bNext = false;
	}

	double RaidClock::Pace(const Box& B) const
	{
		// (the view's speed is metres a battle second, the rules' u.speed; none given, or standing: the cruise)
		return B.Speed > 1.0 ? B.Speed : CruiseM * Scale;
	}

	double RaidClock::ToRing(const Box& B) const
	{
		// (on its course, Face clockwise from north as the rules' bearing gives it, to where it crosses the ring; a course
		// that misses the ring or leads away, the straight way to it; a box held at its lane's end beside the ring, on
		// its run there)
		const double Dx = B.X - TargetX, Dy = B.Y - TargetY, Vx = std::sin(B.Face), Vy = std::cos(B.Face);
		const double C = Dx * Dx + Dy * Dy - TargetR * TargetR;
		if (C <= 0.0 || B.bHold) return 0.0;
		const double Bh = Dx * Vx + Dy * Vy, Disc = Bh * Bh - C;
		const double Way = Disc >= 0.0 && -Bh - std::sqrt(Disc) > 0.0 ? -Bh - std::sqrt(Disc) : std::sqrt(Dx * Dx + Dy * Dy) - TargetR;
		return Way / Pace(B);
	}

	double RaidClock::ToDrop(const Box& B) const
	{
		// (the rest of its run: the view's run where it gives one (a level, dive or torpedo strike's share of SKY.run),
		// else the battle seconds it has held inside the ring, as the rules count u.run; inside, to the view that will
		// bring its word: the first on the views' step at or after the rules' step that ends its run)
		const double Held = B.Run > 0.0 ? B.Run * RunS / Scale : B.InRing;
		const double Ring = ToRing(B), Rest = std::max(0.0, RunS / Scale - Held);
		if (Ring > 0.0) return Ring + Rest;
		// (the run ends on a rules' step: the view's run comes rounded, a thousandth of the whole)
		const double Steps = RulesStep * std::round(Rest / RulesStep);
		return ViewStep * std::ceil(Steps / ViewStep - 1e-6);
	}

	void RaidClock::Read(const AirFeed::Frame& View)
	{
		const double T = View.Head.T;
		const double Dt = LastT < 0.0 ? 0.0 : std::clamp(T - LastT, 0.0, 1.0);
		if (Dt > 1e-6) ViewStep = std::max(0.05, Dt);
		LastT = T;
		for (const AirShow::Group& G : View.Groups)
		{
			if (G.bFighter || G.Side != Mine) continue;
			Box& B = Boxes[G.Id];
			B.X = G.X;
			B.Y = G.Y;
			B.Face = G.Face;
			B.Speed = G.Speed;
			B.Run = G.Run;
			B.bTorpedo = G.Strike == "torpedo";
			B.SeenT = T;
			B.bAlive = G.Figures > 0 && G.Doing != AirShow::Act::Down;
			// (on its way and inside the ring after this step's move, as the rules add dt to u.run, or standing at its
			// lane's end beside the ring, a stream's edge box; turned for home without bombing, it is out of the raid's
			// count)
			const double Dx = G.X - TargetX, Dy = G.Y - TargetY, R2 = Dx * Dx + Dy * Dy;
			const bool bOnWay = !B.bDropped && !B.bOut && G.Job != "home";
			B.bHold = bOnWay && G.Speed <= 1.0 && R2 > TargetR * TargetR && R2 <= FlakR * FlakR;
			if (bOnWay && (R2 <= TargetR * TargetR || B.bHold))
			{
				if (B.bIn) B.InRing += Dt;
				else
				{
					// (first seen inside: the time since it crossed the ring, back along its course at its pace, within
					// the last step)
					const double Vx = std::sin(G.Face), Vy = std::cos(G.Face), Bh = Dx * Vx + Dy * Vy;
					const double Back = B.bHold ? 0.0 : Bh + std::sqrt(std::max(0.0, Bh * Bh - (R2 - TargetR * TargetR)));
					const double Since = Back / Pace(B);
					B.InRing = Dt > 0.0 ? std::min(Since, Dt) : std::min(Since, RunS / Scale);
					B.bIn = true;
				}
			}
			if (!B.bDropped && G.Job == "home") B.bOut = true;
		}
		for (const AirShow::Event& E : View.Events)
		{
			const auto It = Boxes.find(E.Unit);
			if (It == Boxes.end()) continue;
			if (E.What == "air:bombs" && !It->second.bDropped)
			{
				It->second.bDropped = true;
				It->second.DroppedT = T;
			}
			else if (E.What == "air:jettison" && !It->second.bDropped) It->second.bOut = true;
		}
		// The line, for the first box of his still to bomb; then each drop; then his boxes on their way out.
		double LastDrop = -1.0, Soonest = 1e18, OutLeft = -1.0;
		const Box* First = nullptr;
		bool bAnyDropped = false, bLastTorpedo = false;
		for (const auto& [Id, B] : Boxes)
		{
			if (B.bDropped)
			{
				bAnyDropped = true;
				if (B.DroppedT > LastDrop) bLastTorpedo = B.bTorpedo;
				LastDrop = std::max(LastDrop, B.DroppedT);
				const double Dx = B.X - TargetX, Dy = B.Y - TargetY, C = Dx * Dx + Dy * Dy - FlakR * FlakR;
				if (B.bAlive && C < 0.0)
				{
					const double Bh = Dx * std::sin(B.Face) + Dy * std::cos(B.Face);
					OutLeft = std::max(OutLeft, (-Bh + std::sqrt(std::max(0.0, Bh * Bh - C))) / Pace(B));
				}
				continue;
			}
			if (!B.bAlive || B.bOut || (bSeenOnly && B.SeenT < T)) continue;
			const double Left = ToDrop(B);
			if (Left < Soonest) { Soonest = Left; First = &B; }
		}
		if (OutLeft >= 0.0) LastInFlak = T;
		const Part Was = What;
		const double WasLeft = LeftS;
		bNext = bAnyDropped;
		bTorpedoes = false;
		if (bAnyDropped && T - LastDrop < AwayHoldS)
		{
			What = Part::BombsAway;
			LeftS = 0.0;
			bTorpedoes = bLastTorpedo;
		}
		else if (First)
		{
			const double Ring = ToRing(*First);
			What = Ring > 0.0 ? Part::ToTarget : Part::OnRun;
			LeftS = Ring > 0.0 ? Ring : Soonest;
			bTorpedoes = First->bTorpedo;
		}
		else if (OutLeft >= 0.0)
		{
			What = Part::Leaving;
			LeftS = OutLeft;
		}
		else if (bAnyDropped && LastInFlak >= 0.0 && T - LastInFlak < ClearHoldS)
		{
			What = Part::Clear;
			LeftS = 0.0;
		}
		else
		{
			What = Part::None;
			LeftS = 0.0;
		}
		// (a count never ticks up for a second's wobble of its speed or course, as a box climbs or turns: within 3 s
		// over where it would have run down to, it runs down from there; a real change, more)
		if (What == Was && (What == Part::ToTarget || What == Part::Leaving))
		{
			const double Ran = WasLeft - Dt;
			if (LeftS > Ran && LeftS - Ran < 3.0) LeftS = std::max(0.0, Ran);
		}
	}

	RaidClock::Home RaidClock::GoingHome() const
	{
		bool bAny = false, bBombed = false;
		for (const auto& [Id, B] : Boxes)
		{
			bAny = true;
			bBombed = bBombed || B.bDropped;
			if (!B.bDropped && !B.bOut && B.bAlive) return Home::No;
		}
		return !bAny ? Home::No : bBombed ? Home::Bombed : Home::TurnedBack;
	}

	std::string RaidClock::Line(double Second, double Since, bool bFalling) const
	{
		if (bFalling && What != Part::BombsAway && GoingHome() == Home::Bombed)
		{
			bool bBombs = false, bFish = false; // (dive bombers may still be coming down after the last torpedo is in the water)
			for (const auto& [Id, B] : Boxes) if (B.bDropped) (B.bTorpedo ? bFish : bBombs) = true;
			return bBombs && bFish ? "BOMBS AND TORPEDOES AWAY" : bFish ? "TORPEDOES AWAY" : "BOMBS AWAY";
		}
		const int S = static_cast<int>(std::ceil(std::max(0.0, LeftS - Since) * Second - 1e-9));
		char Clock[32];
		std::snprintf(Clock, sizeof Clock, "%d:%02d", S / 60, S % 60);
		switch (What)
		{
		case Part::ToTarget: return std::string(bNext ? "NEXT BOX OVER THE TARGET IN " : "OVER THE TARGET IN ") + Clock;
		case Part::OnRun:
			if (bTorpedoes) return std::string(bNext ? "NEXT BOX ON ITS TORPEDO RUN: TORPEDOES AWAY IN " : "ON THE TORPEDO RUN: TORPEDOES AWAY IN ") + Clock;
			return std::string(bNext ? "NEXT BOX ON ITS BOMB RUN: BOMBS AWAY IN " : "ON THE BOMB RUN: BOMBS AWAY IN ") + Clock;
		case Part::BombsAway: return bTorpedoes ? "TORPEDOES AWAY" : "BOMBS AWAY";
		case Part::Leaving: return std::string("LEAVING THE TARGET AREA IN ") + Clock;
		case Part::Clear: return "CLEAR OF THE TARGET AREA";
		default: return std::string();
		}
	}

	std::string RaidClock::TheirLine(double Second, double Since) const
	{
		const int S = static_cast<int>(std::ceil(std::max(0.0, LeftS - Since) * Second - 1e-9));
		char Clock[32];
		std::snprintf(Clock, sizeof Clock, "%d:%02d", S / 60, S % 60);
		switch (What)
		{
		case Part::ToTarget: return std::string(bNext ? "THE NEXT BOMBERS ARRIVE IN " : "BOMBERS ARRIVE IN ") + Clock;
		case Part::OnRun: return std::string(bTorpedoes ? "TORPEDOES IN THE WATER IN " : "BOMBS FALL IN ") + Clock;
		case Part::BombsAway: return bTorpedoes ? "TORPEDOES IN THE WATER" : "THE BOMBS ARE FALLING";
		default: return std::string();
		}
	}

	// ---------------------------------------------------------------------------------------------------------------
	// The bomb run, watched (release 2, row flyBombEye).

	void BombEye::GiveUp()
	{
		bOver = true;
		if (EndAt < 0.0) EndAt = LastAir;
		Out = Shot();
	}

	void BombEye::StandShot(const Stand& At, double Age, const AirShow::PlaneOut& Bomber, AirShow::Vec& Eye, AirShow::Vec& Look)
	{
		constexpr double Rad = 3.14159265358979323846 / 180.0;
		const double Size = std::max(RunLeastM, Bomber.Span), H = Bomber.Heading * Rad;
		const double Drift = std::max(0.0, CrowdDriftMost - CrowdDrift * std::max(0.0, Age));
		const double Round = (At.Round + (At.Round < 0.0 ? -Drift : Drift)) * Rad, Under = At.Under * Rad;
		const AirShow::Vec Fwd(std::sin(H), std::cos(H), 0.0), Right(std::cos(H), -std::sin(H), 0.0), Up(0.0, 0.0, 1.0);
		const AirShow::Vec Level = Fwd * std::cos(Round) + Right * std::sin(Round);
		const double Far = Size * At.Off;
		Eye = Bomber.At + (Level * std::cos(Under) - Up * std::sin(Under)) * Far;
		// (the picture's right, as it looks back along Level at her)
		const AirShow::Vec Across(-Level.Y, Level.X, 0.0);
		Look = Bomber.At - Up * (Size * 0.25) - Across * (At.Aside * Far * std::tan(0.5 * RunLens * Rad));
	}

	double BombEye::Crowd(const Stand& At, double Age, const AirShow::PlaneOut& Bomber, const std::vector<AirShow::PlaneOut>& Planes, int* InPicture)
	{
		AirShow::Vec Eye, Look;
		StandShot(At, Age, Bomber, Eye, Look);
		AirShow::Vec F = Look - Eye;
		F = F * (1.0 / std::max(1e-6, std::sqrt(F.Dot(F))));
		AirShow::Vec R(F.Y, -F.X, 0.0);
		R = R * (1.0 / std::max(1e-6, std::sqrt(R.Dot(R))));
		const AirShow::Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X);
		const double Tan = std::tan(0.5 * RunLens * 3.14159265358979323846 / 180.0);
		// (a place in the picture: X and Y in half widths from its middle, so its top is at 9/16, and Z ahead of the eye)
		const auto Place = [&](const AirShow::Vec& P)
		{
			const AirShow::Vec D = P - Eye;
			const double Z = D.Dot(F);
			return Z > 1.0 ? AirShow::Vec(D.Dot(R) / (Z * Tan), D.Dot(U) / (Z * Tan), Z) : AirShow::Vec(9.0, 9.0, Z);
		};
		const AirShow::Vec Her = Place(Bomber.At);
		const double HerHalf = 0.5 * Bomber.Span / (Her.Z * Tan);
		double Sum = 0.0;
		int In = 0;
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (P.Key == Bomber.Key || P.bFighter || !P.bShown || P.bFalling || P.Side != Bomber.Side) continue;
			const AirShow::Vec Gap = P.At - Eye;
			if (Gap.Dot(Gap) < 2.6 * P.Span * P.Span) Sum -= 8.0; // (some 1.6 spans: a wing through the eye)
			const AirShow::Vec It = Place(P.At);
			if (It.Z <= 1.0) continue;
			const double Half = 0.5 * P.Span / (It.Z * Tan), Dx = std::fabs(It.X - Her.X), Dy = std::fabs(It.Y - Her.Y);
			if (std::fabs(It.X) > 0.95 || std::fabs(It.Y) > 0.52) continue;
			++In;
			if (It.Z < Her.Z)
			{
				if (Dx < HerHalf + Half && Dy < 0.4 * (HerHalf + Half)) Sum -= 4.0;
				continue;
			}
			const bool bHidden = Dx < 0.6 * HerHalf && Dy < 0.22 * HerHalf;
			Sum += std::min(1.0, Half / 0.08) * (bHidden ? 0.3 : 1.0);
		}
		if (InPicture) *InPicture = In;
		return Sum;
	}

	BombEye::Stand BombEye::PickStand(const AirShow::PlaneOut& Bomber, const std::vector<AirShow::PlaneOut>& Planes, const AirShow::Vec& Sun)
	{
		// (how well the sun lights what is seen of her from a stand: her flank and her fin most of all, her nose a little. Past
		// a third of the full light nothing more is gained)
		const auto LitWorth = [&](const Stand& At)
		{
			constexpr double Rad = 3.14159265358979323846 / 180.0;
			const double H = Bomber.Heading * Rad, Round = At.Round * Rad;
			const double Front = Sun.X * std::sin(H) + Sun.Y * std::cos(H), Flank = Sun.X * std::cos(H) - Sun.Y * std::sin(H);
			return 9.0 * std::min(0.35, Flank * std::sin(Round) + 0.35 * Front * std::cos(Round));
		};
		Stand Best;
		double Most = -1e18;
		for (const double Round : { 28.0, 40.0, 52.0, 66.0, 80.0 })
			for (const double Turn : { 1.0, -1.0 })
				for (const double Under : { 8.0, 12.0, 17.0 })
					for (const double Off : { 3.0, 3.6 })
						for (const double Aside : { 0.0, 0.18, -0.18, 0.34, -0.34 })
						{
							Stand It;
							It.Round = Turn * Round;
							It.Under = Under;
							It.Off = Off;
							It.Aside = Aside;
							// (as the run begins and as its drift ends; and, where nothing is gained, near her front quarter with
							// her in the middle)
							const double Worth = std::min(Crowd(It, 0.0, Bomber, Planes), Crowd(It, CrowdDriftMost / CrowdDrift, Bomber, Planes))
								- 0.4 * std::fabs(Round - 45.0) / 45.0 - 0.1 * (Under - 8.0) / 9.0 - 0.6 * std::fabs(Aside) - 0.1 * (Off - 3.0) + LitWorth(It);
							if (Worth > Most)
							{
								Most = Worth;
								Best = It;
							}
						}
		return Best;
	}

	void BombEye::Watch(const AirShow::Show& Show, int MySide)
	{
		const double Air = Show.AirNow();
		LastAir = Air;
		Out.bCut = false;
		if (bOver)
		{
			Out = Shot();
			return;
		}
		const std::vector<AirShow::PlaneOut>& Planes = Show.Planes();
		const std::map<int, AirShow::Group>& Groups = Show.Groups();
		auto Level = [](const AirShow::Group& G) { return !G.bFighter && G.Strike != "dive" && G.Strike != "torpedo"; };
		if (Watched < 0)
		{
			// (his first level box whose doors start to open, or whose first bomb has gone where she has no bay; the
			// other side's only when he has none)
			bool bHis = false;
			for (const auto& [Id, G] : Groups) bHis = bHis || (Level(G) && G.Side == MySide);
			std::map<int, int> GroupOf;
			for (const AirShow::PlaneOut& P : Planes) GroupOf[P.Key] = P.Group;
			std::map<int, bool> Bombing;
			for (const AirShow::Thing& T : Show.Things())
				if (T.Kind == AirShow::ThingKind::Bomb && !T.bTorpedo && GroupOf.count(T.Key)) Bombing[GroupOf[T.Key]] = true;
			for (const AirShow::PlaneOut& P : Planes)
				if (P.bShown && !P.bFalling && P.Bay > 0.0) Bombing[P.Group] = true;
			for (const auto& [Id, G] : Groups)
			{
				if (!Level(G) || (bHis && G.Side != MySide) || !Bombing.count(Id)) continue;
				Watched = Id;
				break;
			}
			if (Watched < 0)
			{
				Out = Shot();
				return;
			}
			RunFrom = Air;
			Out.What = Part::Run;
			Out.bCut = true;
		}
		auto Find = [&Planes](int Key) -> const AirShow::PlaneOut*
		{
			for (const AirShow::PlaneOut& P : Planes)
				if (P.Key == Key) return &P;
			return nullptr;
		};
		const int Now = Show.RunLead(Watched);
		const AirShow::PlaneOut* L = Now >= 0 ? Find(Now) : nullptr;
		if (L && (!L->bShown || L->bFalling || L->bOnGround)) L = nullptr;
		if (L && Now != Lead && !(bRide && Out.What == Part::Fall)) // (the bombs ridden down: it goes with them, whoever leads)
		{
			// (a new bomber to go with: on the side away from her box's middle, so the box stands beyond her)
			if (Lead >= 0) Out.bCut = true;
			Lead = Now;
			AirShow::Vec Mid;
			int N = 0;
			for (const AirShow::PlaneOut& P : Planes)
				if (P.Group == Watched && P.bShown && !P.bFalling) { Mid = Mid + P.At; ++N; }
			const double H = L->Heading * 3.14159265358979323846 / 180.0;
			const AirShow::Vec Right(std::cos(H), -std::sin(H), 0.0);
			Hand = N > 0 && (Mid * (1.0 / N) - L->At).Dot(Right) > 0.0 ? -1.0 : 1.0;
			if (bCrowd)
			{
				Stood = PickStand(*L, Planes, Sun);
				StoodAt = Air;
			}
		}
		if (Out.What == Part::Run)
		{
			if (!L || Air - RunFrom > RunMostS)
			{
				Out.What = Part::Fall;
				Out.bCut = true;
				FallFrom = Air;
			}
			else
			{
				bHadBay = bHadBay || L->Bay > 0.0;
				// (her doors shut once her stick is gone; a bomber with no bay, her bomb gone)
				if (L->bBombsGone && (L->Bay <= 0.0 || !bHadBay) && GoneAt < 0.0) GoneAt = Air;
				if (GoneAt >= 0.0 && Air - GoneAt >= (bHadBay ? ShutHoldS : NoBayHoldS))
				{
					Out.What = Part::Fall;
					Out.bCut = true;
					FallFrom = Air;
				}
				else
				{
					const double H = L->Heading * 3.14159265358979323846 / 180.0;
					const AirShow::Vec Fwd(std::sin(H), std::cos(H), 0.0), Right(std::cos(H), -std::sin(H), 0.0), Up(0.0, 0.0, 1.0);
					// (a small bomber's eye as far off as a 20 m one's, and the look a quarter of that under her, so that
					// her bombs stay in the picture for their first two seconds' fall, some 20 m)
					const double Size = std::max(RunLeastM, L->Span);
					Out.Plane = L->Key;
					Out.Eye = L->At + Fwd * (Size * RunAhead) + Right * (Hand * Size * RunSide) - Up * (Size * RunBelow);
					Out.Look = L->At - Up * (Size * 0.25) - Fwd * (Size * 0.1);
					Out.Lens = RunLens;
					if (bCrowd) StandShot(Stood, Air - StoodAt, *L, Out.Eye, Out.Look);
					return;
				}
			}
		}
		Fall(Show, Air);
	}

	void BombEye::Burning(const std::vector<AirShow::Vec>& Fires)
	{
		if (bRide) Alight = Fires;
	}

	void BombEye::Lend(bool bAway)
	{
		if (bLent && !bAway && Out.What != Part::None)
		{
			Out.bCut = true;
			if (StillFall == 0) GiveUp();
		}
		bLent = bAway;
	}

	double BombEye::Quicken(double AirS, double Real)
	{
		double Want = 0.0; // (the air seconds to a real one asked for; 0 none: the player's own)
		if (bRide && Out.What == Part::Fall && !bLent)
		{
			const bool bFalls = Bursts.empty() && LastAir - FallFrom > 0.8 && FirstLands > 3.2 && FirstLands < 1e8;
			const bool bBurns = BurnFrom >= 0.0 && LastAir - (bEnough ? BurnFrom : LastBurst) > 1.2;
			Want = bFalls ? FallAirS * FarFall : bBurns ? (bEnough ? LateAirS : BurnAirS) : 0.0;
		}
		const double To = Want > 0.0 && AirS > 1e-6 ? std::clamp(Want / AirS, 1.0, 3.0 * (Bursts.empty() ? FarFall : 1.0)) : 1.0;
		// (eased as the ear and the eye take a change of pace, by its ratio)
		Faster *= std::pow(To / Faster, 1.0 - std::exp(-std::max(0.0, Real) / 0.35));
		if (To == 1.0 && Faster < 1.01) Faster = 1.0;
		return Faster;
	}

	namespace
	{
		constexpr double FallDrag = 0.02, FallGee = 9.81; // (AirShow's own flight of a bomb)

		/** The air seconds a bomb has yet to fall to Floor. */
		double FallsFor(const AirShow::Vec& At, const AirShow::Vec& Vel, double Floor)
		{
			if (At.Z <= Floor) return 0.0;
			auto Z = [&](double T) { return At.Z + (Vel.Z + FallGee / FallDrag) * (1.0 - std::exp(-FallDrag * T)) / FallDrag - FallGee / FallDrag * T; };
			double Lo = 0.0, Hi = 4.0;
			while (Z(Hi) > Floor && Hi < 500.0) { Lo = Hi; Hi *= 2.0; }
			for (int I = 0; I < 24; ++I)
			{
				const double Mid = 0.5 * (Lo + Hi);
				(Z(Mid) > Floor ? Lo : Hi) = Mid;
			}
			return 0.5 * (Lo + Hi);
		}

		/** Where it is T air seconds on. */
		AirShow::Vec FallsTo(const AirShow::Vec& At, const AirShow::Vec& Vel, double T)
		{
			const double F = (1.0 - std::exp(-FallDrag * T)) / FallDrag;
			return AirShow::Vec(At.X + Vel.X * F, At.Y + Vel.Y * F, At.Z + (Vel.Z + FallGee / FallDrag) * F - FallGee / FallDrag * T);
		}

		double Smooth(double K)
		{
			K = std::clamp(K, 0.0, 1.0);
			return K * K * (3.0 - 2.0 * K);
		}
	}

	double BombEye::Share(double T) const { return std::clamp(T / OffFor, 0.0, 1.0); }

	AirShow::Vec BombEye::DrawnTo(double T) const
	{
		// (a curve that leaves with the bombs' own speed and ends still)
		const double K = Share(T), K2 = K * K, K3 = K2 * K;
		return OffAt * (2.0 * K3 - 3.0 * K2 + 1.0) + OffVel * (OffFor * (K3 - 2.0 * K2 + K)) + End * (3.0 * K2 - 2.0 * K3);
	}

	void BombEye::PickEnd(const AirShow::Show& Show, const std::vector<const AirShow::Thing*>& Bombs, double Up, bool bLeaves)
	{
		// (back from where they strike along the way the eye has looked all the way down, so that nothing turns; as low as it
		// must to have the middle of it and the ground about in sight under a deck, or through the hole in one. As it leaves
		// the stick: turned aside from that way as far as it must to go clear between the other sticks)
		const double Flat = std::max(1e-6, std::hypot(Behind.X, Behind.Y));
		AirShow::Vec Best;
		double Most = -1e18;
		for (const double Turn : { 0.0, 12.0, -12.0, 24.0, -24.0, 36.0, -36.0, 48.0, -48.0, 60.0, -60.0 })
		{
			const double C = std::cos(Turn * 3.14159265358979323846 / 180.0), S = std::sin(Turn * 3.14159265358979323846 / 180.0);
			const AirShow::Vec Back((Behind.X * C - Behind.Y * S) / Flat, (Behind.X * S + Behind.Y * C) / Flat, 0.0), Side(-Back.Y, Back.X, 0.0);
			bool bClear = false;
			for (const double Low : { 1.0, 0.85, 0.7, 0.55, 0.42 })
			{
				End = Struck + Back * (EndOffM / EndUpM * Up * Low) + AirShow::Vec(0.0, 0.0, Up * Low);
				const double Floor = Show.Ground ? Show.Ground(End.X, End.Y) : 0.0;
				End.Z = std::max(End.Z, Floor + 150.0);
				bClear = true;
				for (const AirShow::Vec& Spot : { Struck, Struck + Side * 350.0, Struck - Side * 350.0, Struck - Back * 500.0, Struck + Back * 300.0 })
					bClear = bClear && (!Seen || Seen(End, Spot));
				if (bClear) break;
			}
			if (!bLeaves) return;
			double Near = 1e18;
			for (double T = 0.0; T <= OffFor; T += 0.25)
			{
				const AirShow::Vec Eye = DrawnTo(T);
				for (const AirShow::Thing* B : Bombs)
				{
					const AirShow::Vec To = FallsTo(B->At, B->Vel, T) - Eye;
					Near = std::min(Near, To.Dot(To));
				}
			}
			const double Worth = std::min(std::sqrt(Near), RideClearM * 1.5) - (bClear ? 0.0 : 1000.0);
			if (Worth > Most + 1e-6) { Most = Worth; Best = End; }
			if (bClear && std::sqrt(Near) >= RideClearM * 1.5) break;
		}
		End = Best;
	}

	void BombEye::Ride(const AirShow::Show& Show, double Air)
	{
		constexpr double Rad = 3.14159265358979323846 / 180.0;
		std::map<int, int> GroupOf;
		for (const AirShow::PlaneOut& P : Show.Planes()) GroupOf[P.Key] = P.Group;
		std::vector<const AirShow::Thing*> Bombs;
		for (const AirShow::Thing& T : Show.Things())
		{
			if (T.Kind != AirShow::ThingKind::Bomb || T.bTorpedo) continue;
			const auto Of = GroupOf.find(T.Key);
			if (Of != GroupOf.end() && Of->second == Watched) Bombs.push_back(&T);
		}
		const int Falling = StillFall = static_cast<int>(Bombs.size());
		const bool bFirst = Out.bCut || !bFallEye;
		const double Dt = std::clamp(Air - (FallSeen < 0.0 ? Air : FallSeen), 0.0, 1.0);
		FallSeen = Air;
		FirstLands = 1e9;
		AirShow::Vec Mid, Strikes;
		for (const AirShow::Thing* T : Bombs)
		{
			const double Floor = Show.Ground ? Show.Ground(T->At.X, T->At.Y) : 0.0, Left = FallsFor(T->At, T->Vel, Floor);
			FirstLands = std::min(FirstLands, Left);
			Mid = Mid + T->At;
			Strikes = Strikes + FallsTo(T->At, T->Vel, Left);
		}
		if (Falling > 0) Mid = Mid * (1.0 / Falling);
		// (where the box's will strike: kept once some of them have)
		if (Falling > 0 && Falling >= MostFalling && OffFrom < 0.0)
		{
			MostFalling = Falling;
			Struck = Strikes * (1.0 / Falling);
			Struck.Z = Show.Ground ? Show.Ground(Struck.X, Struck.Y) : 0.0;
		}
		// (bombs on ships: the one of the box's that does the most to a ship, and where she is)
		const AirShow::Show::StrikeDue* Mark = nullptr;
		const std::vector<AirShow::Show::StrikeDue> Due = Show.StrikesDue();
		for (const AirShow::Show::StrikeDue& D : Due)
		{
			const auto Worth = [](const AirShow::Show::StrikeDue& Of) { return Of.bEnds ? Of.bBig ? 3 : 2 : 1; };
			if (!D.bTorpedo && D.Group == Watched && (!Mark || Worth(D) > Worth(*Mark))) Mark = &D;
		}
		for (const AirShow::Ship& S : Show.Ships())
		{
			if (Mark && S.Id == Mark->Ship && OffFrom < 0.0) Struck = AirShow::Vec(S.At.X, S.At.Y, Struck.Z);
		}
		// The stick it goes with: the lead's own, else the one nearest the box's middle; its last bomb, the highest, T air
		// seconds on, and how many times farther off than at first the eye stands then, as the stick draws out.
		struct Hanging { AirShow::Vec At, Vel, Next; double Out = 1.0; }; // (Next: from it to the bomb under it)
		const auto LastOf = [&Bombs](int Key, double T, Hanging& Last)
		{
			const AirShow::Thing* Top = nullptr;
			const AirShow::Thing* Foot = nullptr;
			int N = 0;
			for (const AirShow::Thing* B : Bombs)
			{
				if (B->Key != Key) continue;
				if (!Top || B->At.Z > Top->At.Z) Top = B;
				if (!Foot || B->At.Z < Foot->At.Z) Foot = B;
				++N;
			}
			if (!Top) return false;
			Last.At = FallsTo(Top->At, Top->Vel, T);
			Last.Vel = Top->Vel;
			Last.Next = (FallsTo(Foot->At, Foot->Vel, T) - Last.At) * (1.0 / std::max(N - 1, 1));
			Last.Out = std::clamp(std::sqrt(Last.Next.Dot(Last.Next)) / RideApartM, 1.0, RideMost);
			return true;
		};
		// (the way that has the last bomb and the third from it as far above the middle of the picture as below it)
		const auto DownIt = [this](const Hanging& From)
		{
			AirShow::Vec A = From.At - FallEye, B = A + From.Next * 2.0;
			A = A * (1.0 / std::max(1.0, std::sqrt(A.Dot(A))));
			B = B * (1.0 / std::max(1.0, std::sqrt(B.Dot(B))));
			const AirShow::Vec Way = A + B;
			return Way * (1.0 / std::max(1e-6, std::sqrt(Way.Dot(Way))));
		};
		Hanging Last;
		const AirShow::Vec EyeWas = FallEye;
		if (bFirst && Falling > 0)
		{
			Stick = Mark ? Mark->Plane : Lead;
			if (!LastOf(Stick, 0.0, Last))
			{
				double Best = 1e18;
				for (const AirShow::Thing* T : Bombs)
				{
					const double D = (T->At - Mid).Dot(T->At - Mid);
					if (D < Best) { Best = D; Stick = T->Key; }
				}
				LastOf(Stick, 0.0, Last);
			}
			// (beside it and above, on either hand: the first way that keeps the eye clear of every other stick all the way down,
			// else the clearest)
			const double Head = std::atan2(Last.Vel.X, Last.Vel.Y);
			double Best = -1.0;
			for (const double Aside : { 100.0, 85.0, 115.0, 70.0, 130.0 })
				for (const double Side : { Hand, -Hand })
				{
					const double Way = Head + Side * Aside * Rad, Flat = std::cos(RideDown * Rad);
					const AirShow::Vec Back(-std::sin(Way) * Flat, -std::cos(Way) * Flat, std::sin(RideDown * Rad));
					double Clear = 1e18;
					for (double T = 0.0; T < FirstLands; T += 2.0)
					{
						Hanging Then;
						LastOf(Stick, T, Then);
						const AirShow::Vec Stands = Then.At + Back * (RideOffM * Then.Out);
						for (const AirShow::Thing* B : Bombs)
						{
							if (B->Key == Stick) continue;
							const AirShow::Vec To = FallsTo(B->At, B->Vel, T) - Stands;
							Clear = std::min(Clear, std::sqrt(To.Dot(To)));
						}
					}
					if (Clear > Best && Best < RideClearM) { Best = Clear; Behind = Back; }
				}
			bFallEye = true;
			FallEye = Last.At + Behind * (RideOffM * Last.Out);
			bLook = true;
			LensNow = RideLens;
		}
		else if (Falling > 0)
		{
			LastOf(Stick, 0.0, Last);
		}
		for (const AirShow::Fx& E : Show.Effects)
		{
			if (E.Kind != AirShow::FxKind::BombHit || !bFallEye || std::hypot(E.At.X - Struck.X, E.At.Y - Struck.Y) > BurstNearM) continue;
			Bursts.push_back(E.At);
			LastBurst = Air;
			if (FirstBurst < 0.0) FirstBurst = Air;
			++BurstsSeen;
		}
		// (a stream that bombs one by one: enough of its bursts seen)
		bEnough = bEnough || (Falling > 0 && FirstBurst >= 0.0 && Air - FirstBurst > BurstMostS);
		// (the fires that burn where it looks)
		AirShow::Vec Fires;
		double Wide = 0.0;
		int Near = 0;
		for (const AirShow::Vec& F : Alight)
			if (std::hypot(F.X - Struck.X, F.Y - Struck.Y) < BurnNearM) { Fires = Fires + F; ++Near; }
		if (Near > 0)
		{
			Fires = Fires * (1.0 / Near);
			for (const AirShow::Vec& F : Alight)
				if (std::hypot(F.X - Struck.X, F.Y - Struck.Y) < BurnNearM) Wide = std::max(Wide, std::hypot(F.X - Fires.X, F.Y - Fires.Y));
		}
		if ((Falling == 0 || bEnough) && LastBurst >= 0.0 && Near >= 2 && BurnFrom < 0.0) BurnFrom = Air;
		if (Falling > 0 && !bEnough && BurnFrom >= 0.0 && Air - BurnFrom < 0.5) BurnFrom = -1.0;
		const double Hold = BurnFrom >= 0.0 ? BurnHoldS : FallHoldS;
		const bool bDone = (Falling == 0 && LastBurst >= 0.0 && Air - LastBurst > Hold) || Air - FallFrom > FallMostS
			|| (bEnough && Air - (BurnFrom >= 0.0 ? BurnFrom : FirstBurst + BurstMostS) > Hold)
			|| (Falling == 0 && Bursts.empty() && Air - FallFrom > 5.0) || !bFallEye;
		if (bDone)
		{
			bOver = true;
			EndAt = Air;
			Out = Shot();
			return;
		}
		// 1. with the bombs, until it must draw off to come to rest by the time the first of them strike.
		if (OffFrom < 0.0 && Falling > 0)
		{
			const AirShow::Vec Eye = Last.At + Behind * (RideOffM * Last.Out);
			if (High <= 0.0) High = std::max(200.0, Eye.Z - Struck.Z);
			const double Up = std::min(EndUpM, 0.4 * High);
			OffFor = RideOffS * std::sqrt(std::clamp(High / 3000.0, 0.25, 1.0));
			PickEnd(Show, Bombs, Up, false);
			FallEye = Eye;
			// (its fall is taken off it evenly over that time: so it begins as high over its end as it falls in half of it)
			if (Eye.Z - End.Z <= 0.5 * OffFor * std::fabs(Last.Vel.Z) || FirstLands < OffFor + 1.5)
			{
				OffFrom = Air;
				OffAt = Eye;
				OffVel = Dt > 1e-6 && !bFirst ? (Eye - EyeWas) * (1.0 / Dt) : Last.Vel;
				PickEnd(Show, Bombs, Up, true);
			}
		}
		// 2. drawn off to where it comes to rest.
		if (OffFrom >= 0.0 || Falling == 0)
		{
			AirShow::Vec Eye = DrawnTo(Air - OffFrom);
			// 3. and slowly round the fires, once they are all down
			const double Settled = bEnough ? BurnFrom : Falling == 0 ? LastBurst : -1.0;
			if (Air - OffFrom >= OffFor && Settled >= 0.0)
			{
				Turned += BurnTurn * Rad * Dt * Smooth((Air - Settled) / 3.0);
				const AirShow::Vec From = End - Struck;
				const double C = std::cos(Turned), S = std::sin(Turned);
				Eye = Struck + AirShow::Vec(From.X * C - From.Y * S, From.X * S + From.Y * C, From.Z);
			}
			FallEye = Eye;
		}
		// The look: on the stick, the town coming in under it; as the eye draws off, on where they strike; on the bursts; on
		// the fires and the foot of their smoke.
		const double Drawn = OffFrom >= 0.0 ? Smooth((Air - OffFrom) / OffFor) : 0.0;
		AirShow::Vec Want = Struck;
		if (!Bursts.empty())
		{
			AirShow::Vec Sum;
			const size_t From = Bursts.size() > 12 ? Bursts.size() - 12 : 0;
			for (size_t K = From; K < Bursts.size(); ++K) Sum = Sum + Bursts[K];
			Want = Struck * 0.65 + Sum * (0.35 / static_cast<double>(Bursts.size() - From));
		}
		else if (Falling > 0)
		{
			Want = Struck * 0.7 + Mid * 0.3;
		}
		if (BurnFrom >= 0.0) Want = Fires + AirShow::Vec(0.0, 0.0, 45.0);
		if (OffFrom < 0.0)
		{
			LookNow = FallEye + DownIt(Last) * RideOffM;
		}
		else if (Drawn < 1.0 && Bursts.empty())
		{
			// (by directions, not places: the stick is a hundred metres off and the town two thousand. On its own stick as
			// that goes on ahead, then on the whole of the box's between here and where they strike)
			const AirShow::Vec ToStick = LastOf(Stick, 0.0, Last) ? DownIt(Last) : Behind * -1.0;
			const AirShow::Vec ToTown = (Falling > 0 ? Struck * 0.7 + Mid * 0.3 : Struck) - FallEye;
			const double Far = std::max(1.0, std::sqrt(ToTown.Dot(ToTown))), On = Smooth((Drawn - 0.3) / 0.7);
			AirShow::Vec Way = ToStick * (1.0 - On) + ToTown * (On / Far);
			Way = Way * (1.0 / std::max(1e-6, std::sqrt(Way.Dot(Way))));
			// (never faster than RideTurn: a pan, not a whip)
			const AirShow::Vec Was = Facing;
			const double Turn = std::acos(std::clamp(Way.Dot(Was), -1.0, 1.0)), Most = RideTurn * Rad * Dt;
			if (Turn > Most)
			{
				Way = Was + (Way - Was) * (Most / Turn);
				Way = Way * (1.0 / std::max(1e-6, std::sqrt(Way.Dot(Way))));
			}
			LookNow = FallEye + Way * Far;
		}
		else
		{
			LookNow = LookNow + (Want - LookNow) * (1.0 - std::exp(-Dt / (BurnFrom >= 0.0 ? 2.5 : LookEase * 2.0)));
		}
		const AirShow::Vec Away = LookNow - FallEye;
		const double Dist = std::sqrt(Away.Dot(Away));
		Facing = Away * (1.0 / std::max(1e-6, Dist));
		double LensWant = RideLens + (EndLens - RideLens) * Drawn;
		if (BurnFrom >= 0.0) LensWant = std::clamp(2.0 * std::atan(0.5 * std::max(EndAcrossM, 2.6 * Wide) / std::max(1.0, Dist)) / Rad, 20.0, EndLens);
		LensNow = OffFrom < 0.0 || BurnFrom < 0.0 ? LensWant : LensNow + (LensWant - LensNow) * (1.0 - std::exp(-Dt / 5.0));
		Out.Stops = DeckOver > 0.0 ? RideStops * Smooth((DeckOver + RideOpenM - FallEye.Z) / std::max(1.0, DeckOver + RideOpenM - DeckBase)) : 0.0;
		Out.What = Part::Fall;
		Out.Lens = LensNow;
		Out.Look = LookNow;
		Out.Eye = FallEye;
		Out.OverGround = 60.0;
		Out.Plane = -1;
	}

	void BombEye::Fall(const AirShow::Show& Show, double Air)
	{
		if (bRide)
		{
			Ride(Show, Air);
			return;
		}
		const std::vector<AirShow::PlaneOut>& Planes = Show.Planes();
		std::map<int, int> GroupOf;
		const AirShow::PlaneOut* L = nullptr;
		for (const AirShow::PlaneOut& P : Planes)
		{
			GroupOf[P.Key] = P.Group;
			if (P.Key == Lead && P.bShown && !P.bFalling && !P.bOnGround) L = &P;
		}
		// The box's bombs as they fall now, their middle, and where they will strike (a stone's fall from where each is:
		// which bursts are the box's, not the show's own fall)
		AirShow::Vec Mid, Land;
		int Falling = 0;
		for (const AirShow::Thing& T : Show.Things())
		{
			if (T.Kind != AirShow::ThingKind::Bomb || T.bTorpedo) continue;
			const auto Of = GroupOf.find(T.Key);
			if (Of == GroupOf.end() || Of->second != Watched) continue;
			const double Floor = Show.Ground ? Show.Ground(T.At.X, T.At.Y) : 0.0;
			const double H = std::max(0.0, T.At.Z - Floor), G = 9.81;
			const double Left = (T.Vel.Z + std::sqrt(T.Vel.Z * T.Vel.Z + 2.0 * G * H)) / G;
			Mid = Mid + T.At;
			Land = Land + AirShow::Vec(T.At.X + T.Vel.X * Left, T.At.Y + T.Vel.Y * Left, Floor);
			++Falling;
		}
		if (Falling > 0)
		{
			Mid = Mid * (1.0 / Falling);
			Land = Land * (1.0 / Falling);
		}
		// (where the eye stops: behind the stick's middle along her heading, out to her side and a little under it; her
		// gone, the box's heading, else where the eye was)
		if (!bFallEye)
		{
			double Heading = L ? L->Heading : 0.0;
			bool bHeading = L != nullptr;
			if (!bHeading)
			{
				const auto G = Show.Groups().find(Watched);
				if (G != Show.Groups().end()) { Heading = G->second.Face * 180.0 / 3.14159265358979323846; bHeading = true; }
			}
			const AirShow::Vec From = Falling > 0 ? Mid : L ? L->At : Out.Eye;
			const double H = Heading * 3.14159265358979323846 / 180.0;
			const AirShow::Vec Fwd(std::sin(H), std::cos(H), 0.0), Right(std::cos(H), -std::sin(H), 0.0);
			FallEye = bHeading ? From - Fwd * FallBackM + Right * (Hand * FallSideM) - AirShow::Vec(0.0, 0.0, FallBelowM) : Out.Eye;
			bFallEye = true;
		}
		// (its bursts: those that come down near where its bombs will strike, or near where the eye looks)
		const AirShow::Vec Near = Falling > 0 ? Land : LookNow;
		for (const AirShow::Fx& E : Show.Effects)
		{
			if (E.Kind != AirShow::FxKind::BombHit) continue;
			if (!(Falling > 0 || bLook) || std::hypot(E.At.X - Near.X, E.At.Y - Near.Y) > BurstNearM) continue;
			Bursts.push_back(E.At);
			LastBurst = Air;
			++BurstsSeen;
		}
		// (the look: on the middle of the falling bombs; once they strike, between them and the latest dozen bursts, as
		// the bursts walk across the ground; the bombs all down, on the bursts)
		AirShow::Vec Want = LookNow;
		bool bWant = bLook;
		if (!Bursts.empty())
		{
			AirShow::Vec Sum;
			const size_t From = Bursts.size() > 12 ? Bursts.size() - 12 : 0;
			for (size_t K = From; K < Bursts.size(); ++K) Sum = Sum + Bursts[K];
			Want = Sum * (1.0 / static_cast<double>(Bursts.size() - From));
			if (Falling > 0) Want = (Want + Mid) * 0.5;
			bWant = true;
		}
		else if (Falling > 0)
		{
			Want = Mid;
			bWant = true;
		}
		const bool bFirst = Out.bCut || !bLook;
		const double Dt = std::clamp(Air - (FallSeen < 0.0 ? Air : FallSeen), 0.0, 1.0);
		if (bWant)
		{
			LookNow = bFirst ? Want : LookNow + (Want - LookNow) * (1.0 - std::exp(-Dt / LookEase));
			bLook = true;
		}
		FallSeen = Air;
		const bool bDone = (Falling == 0 && LastBurst >= 0.0 && Air - LastBurst > FallHoldS) || Air - FallFrom > FallMostS
			|| (Falling == 0 && Bursts.empty() && Air - FallFrom > 5.0) || !bLook;
		if (bDone)
		{
			bOver = true;
			EndAt = Air;
			Out = Shot();
			return;
		}
		// (the lens: FallAcrossM of ground across the picture where it looks, within FallLens and FallLensFar, eased as
		// the look is)
		const AirShow::Vec Off = LookNow - FallEye;
		const double Far = std::sqrt(Off.Dot(Off));
		const double LensWant = std::clamp(2.0 * std::atan(0.5 * FallAcrossM / std::max(1.0, Far)) * 180.0 / 3.14159265358979323846, FallLensFar, FallLens);
		LensNow = bFirst ? LensWant : LensNow + (LensWant - LensNow) * (1.0 - std::exp(-Dt / LookEase));
		Out.What = Part::Fall;
		Out.Lens = LensNow;
		Out.Look = LookNow;
		Out.Eye = FallEye;
		Out.Plane = L ? L->Key : -1;
	}

	// ---- The camera (11 December 2026, Brian's items 13, 14, 15 and 25; the camera helper, branch air/camera) ----

	bool Flyover::BeginClimb(const AirFeed::Sky& Board, const std::map<int, AirShow::Group>& Groups, const std::function<double(double, double)>& Ground)
	{
		bClimb = false;
		bScramble = false;
		ClimbGround = {};
		ClimbSlots.clear();
		if ((Raid < 0 && !bUnseen) || Guard >= 0) return false;
		// (the view: the raider's groups, and what it holds of the defence: its fighters standing on their fields, the
		// biggest of those groups and how many aircraft they are, and whether one of its fighters is in the air)
		bool bRaider = false, bDefence = false, bDefenceUp = false;
		const AirShow::Group* Waits = nullptr;
		int WaitingAircraft = 0;
		for (const auto& Pair : Groups)
		{
			const AirShow::Group& G = Pair.second;
			bRaider = bRaider || G.Side == 0;
			if (G.Side != 1) continue;
			bDefence = true;
			if (!G.bFighter || G.Doing == AirShow::Act::Down) continue;
			if (G.Doing == AirShow::Act::Idle || (G.Job == "wait" && G.Alt < 30.0))
			{
				const int Size = std::max(G.N, G.Figures);
				WaitingAircraft += Size;
				if (!Waits || Size > std::max(Waits->N, Waits->Figures)) Waits = &G;
			}
			else
			{
				bDefenceUp = true;
			}
		}
		if (!bRaider && !bUnseen) return false;
		// Whose a start is. The board's starts are the two sides' together, each by its corps (ticket.ts), and nothing on
		// the board says whose; the view's groups go by numbers of their own, counted from 1 (sim.ts), their corps named
		// only where the rules send it. So: the raid's own starts are where it came on from, behind each of its groups on
		// that group's line in to the target (at the opening, where the group stands), or the start of a raiding group's
		// own corps. (Until 23 December 2026 a start was taken for the raid's where its corps' number was one of the
		// view's groups' numbers, two different counts: over a defence that waits on its fields, Bremen's, the raid's own
		// start, the only one not waiting, was taken for the defence's and its fighters shown climbing from amid the
		// bombers; and the defence's own start left out where its number was a raiding group's.)
		const auto RaidsOwn = [this, &Groups](const AirFeed::Sky::Start& Start)
		{
			for (const auto& Pair : Groups)
			{
				const AirShow::Group& G = Pair.second;
				if (G.Side != 0) continue;
				if (G.Corps >= 0 && G.Corps == Start.Unit) return true;
				const double InX = G.X - TargetX, InY = G.Y - TargetY, Out = std::hypot(InX, InY);
				if (Out < 1.0) continue;
				const double Back = ((Start.X - G.X) * InX + (Start.Y - G.Y) * InY) / Out;
				const double Aside = std::fabs((Start.X - G.X) * InY - (Start.Y - G.Y) * InX) / Out;
				if (Back >= -OwnStartAhead && Aside <= OwnStartAside) return true;
			}
			return false;
		};
		const auto Model = Board.Models.find(Board.DefNat + ":ftr");
		const bool bModel = !Board.DefNat.empty() && Model != Board.Models.end() && !Model->second.empty();
		const AirSky::Day& Cloud = Board.Cloud;
		// The defence up as the battle opens and none of it seen: the raider's view, his groups standing and none of the
		// defender's (a defender sees all his own, so he never gets this, nor does a raid with some of the defence
		// already in sight); a start that does not wait on the ground and is none of the raider's groups; of those, the
		// one nearest the target.
		if (!bDefence && bModel)
		{
			const AirFeed::Sky::Start* From = nullptr;
			double Nearest = 1e18;
			for (const AirFeed::Sky::Start& Start : Board.Starts)
			{
				if (Start.bWait || RaidsOwn(Start)) continue;
				const double Far = std::hypot(Start.X - TargetX, Start.Y - TargetY);
				if (Far < Nearest)
				{
					Nearest = Far;
					From = &Start;
				}
			}
			if (From)
			{
				static const double BandsAsWas[3] = { 1800.0, 4500.0, 7200.0 };
				const size_t Band = static_cast<size_t>(std::clamp(From->Band, 0, 2));
				double Alt = Band < Board.Bands.size() && Board.Bands[Band] > 0.0 ? Board.Bands[Band] : BandsAsWas[Band];
				Alt = Board.High.Of(Alt); // (drawn as the rest of the battle is: AirHeights)
				// (its band just under the cloud or in it: from just under the cloud's base, so the lead flies up into it. A day
				// with no cloud given stands as the scene lays it, the kind's own; a clear day has none)
				if (Cloud.Cover != 0.0 && Cloud.Top > Cloud.Base && Alt >= Cloud.Base - 600.0 && Alt <= Cloud.Top) Alt = Cloud.Base - ClimbBelowCloud;
				ClimbCeiling = Cloud.Cover != 0.0 && Cloud.Top > Cloud.Base && Alt < Cloud.Base ? Cloud.Base : 1e9;
				ClimbFrom = AirShow::Vec(From->X, From->Y, std::max(Alt, 300.0));
				const AirShow::Vec ToRaid = RaidAt - ClimbFrom;
				ClimbHeading = std::hypot(ToRaid.X, ToRaid.Y) > 1.0 ? std::atan2(ToRaid.X, ToRaid.Y) : std::atan2(Toward.X, Toward.Y);
				ClimbModel = Model->second;
				ClimbNation = Board.DefNat;
				ClimbSpan = std::max(6.0, AirShow::ShapeOf(ClimbModel, true).Span);
				ClimbSlots = FormationOf(ClimbNation, Board.Year, Board.Month, ClimbSpan);
				bClimb = !ClimbSlots.empty();
				return bClimb;
			}
		}
		// The defence still on its fields (23 December 2026, "why does the scramble fighters clip new show the
		// fighters"): the first squadron off the grass. From the field of the biggest of its fighter groups the view holds
		// standing there (the set pieces, and a defender's own view), the way the flight core will take it off (its
		// facing: toward the target), no more aircraft than they are; or, the view holding none of the defence (the
		// raider's), from the board's waiting start nearest the target, toward the target, a whole squadron. Never with one
		// of the defence's fighters seen in the air.
		// (Over the open sea there is no such shot: the field is a far shore's, and no land is drawn there.)
		if (Board.StageKey == "sea") return false;
		double FieldX = 0.0, FieldY = 0.0;
		int Count = 0;
		if (Waits && !bDefenceUp)
		{
			FieldX = Waits->X;
			FieldY = Waits->Y;
			ClimbHeading = Waits->Face;
			ClimbModel = !Waits->Model.empty() ? Waits->Model : bModel ? Model->second : std::string();
			ClimbNation = !Waits->Nation.empty() ? Waits->Nation : Board.DefNat;
			Count = WaitingAircraft;
		}
		else if (!bDefence && bModel)
		{
			const AirFeed::Sky::Start* From = nullptr;
			double Nearest = 1e18;
			for (const AirFeed::Sky::Start& Start : Board.Starts)
			{
				if (!Start.bWait || RaidsOwn(Start)) continue;
				const double Far = std::hypot(Start.X - TargetX, Start.Y - TargetY);
				if (Far < Nearest)
				{
					Nearest = Far;
					From = &Start;
				}
			}
			if (!From) return false;
			FieldX = From->X;
			FieldY = From->Y;
			ClimbHeading = Nearest > 1.0 ? std::atan2(TargetX - FieldX, TargetY - FieldY) : std::atan2(Toward.X, Toward.Y);
			ClimbModel = Model->second;
			ClimbNation = Board.DefNat;
		}
		else
		{
			return false;
		}
		if (ClimbModel.empty()) return false;
		for (const Strip& On : Strips)
		{
			if (std::hypot(On.X - FieldX, On.Y - FieldY) > OnStrip) continue;
			// (its runway, by the end nearer the way it means to go)
			ClimbHeading = std::cos(On.Heading - ClimbHeading) >= 0.0 ? On.Heading : On.Heading + Pi;
			break;
		}
		ClimbGround = Ground;
		ClimbFrom = AirShow::Vec(FieldX, FieldY, ClimbGround ? std::max(0.0, ClimbGround(FieldX, FieldY)) : 0.0);
		ClimbSpan = std::max(6.0, AirShow::ShapeOf(ClimbModel, true).Span);
		ScramblePer = InFours(ClimbNation, Board.Year, Board.Month) ? 4 : 3;
		ClimbSlots = FormationOf(ClimbNation, Board.Year, Board.Month, ClimbSpan);
		// (whole sections of them, one at the least; fewer aircraft than a section: those)
		if (Count > 0 && Count < static_cast<int>(ClimbSlots.size())) ClimbSlots.resize(static_cast<size_t>(Count >= ScramblePer ? Count / ScramblePer * ScramblePer : Count));
		ClimbCeiling = Cloud.Cover != 0.0 && Cloud.Top > Cloud.Base ? Cloud.Base : 1e9;
		bScramble = bClimb = !ClimbSlots.empty();
		return bClimb;
	}

	double Flyover::Clock(double T, double Real, bool bMaking, double& Waited) const
	{
		const double Cut = RaidEnds() + TargetLong, Rest = Cut - 1e-3, Next = T + Real;
		if (!bMaking || Waited >= FieldWait || T >= Cut || Next < Cut || !Scrambling() || Guard >= 0) return Next;
		Waited += T >= Rest ? Real : Next - Cut;
		return std::max(T, Rest);
	}

	bool Flyover::Home(Field& Out) const
	{
		if (!Scrambling() || Guard >= 0)
		{
			return false;
		}
		// (the scramble's shot reads neither the groups nor the aircraft: At's branch for it)
		const Shot Half = At(RaidEnds() + TargetLong + 0.5 * ClimbLong, {}, {});
		Out.At = ClimbFrom;
		Out.Eye = Half.Eye;
		Out.Look = Half.Look;
		Out.Heading = ClimbHeading;
		Out.Span = ClimbSpan;
		Out.Model = ClimbModel;
		Out.Nation = ClimbNation;
		return true;
	}

	bool Flyover::InFours(const std::string& Nation, int Year, int Month)
	{
		const double When = Year + Month / 12.0;
		return Nation == "GER" || Nation == "FIN" || (Nation == "UK" && When >= 1941.5) || (Nation == "USA" && When >= 1942.0)
			|| (Nation == "JAP" && When >= 1944.0) || (Nation == "USSR" && When >= 1943.0);
	}

	void Flyover::ScramblePath(double Tau, double& Along, double& High, double& Over, double& Rise)
	{
		// Off the grass at ScrambleOff over the ground and ScrambleRise up, each growing by the second until it is the
		// climb's own (ClimbSpeed along its path, ClimbRate up): a fighter holds her nose down for speed as her wheels
		// come up, then lifts it into her best climb.
		Tau = std::max(0.0, Tau);
		const double Level = std::sqrt(std::max(1.0, ClimbSpeed * ClimbSpeed - ClimbRate * ClimbRate));
		const double OverBy = (Level - ScrambleOff) / ScrambleGain, RiseBy = (ClimbRate - ScrambleRise) / ScrambleRiseGain;
		Over = Tau < OverBy ? ScrambleOff + ScrambleGain * Tau : Level;
		Along = Tau < OverBy ? ScrambleOff * Tau + 0.5 * ScrambleGain * Tau * Tau : ScrambleOff * OverBy + 0.5 * ScrambleGain * OverBy * OverBy + Level * (Tau - OverBy);
		Rise = Tau < RiseBy ? ScrambleRise + ScrambleRiseGain * Tau : ClimbRate;
		High = Tau < RiseBy ? ScrambleRise * Tau + 0.5 * ScrambleRiseGain * Tau * Tau : ScrambleRise * RiseBy + 0.5 * ScrambleRiseGain * RiseBy * RiseBy + ClimbRate * (Tau - RiseBy);
	}

	std::vector<AirShow::Vec> Flyover::ScramblePlaces(double Into) const
	{
		std::vector<AirShow::Vec> Out;
		Out.reserve(ClimbSlots.size());
		const AirShow::Vec Ahead(std::sin(ClimbHeading), std::cos(ClimbHeading), 0.0), Aside(std::cos(ClimbHeading), -std::sin(ClimbHeading), 0.0);
		for (size_t K = 0; K < ClimbSlots.size(); ++K)
		{
			const int Section = static_cast<int>(K) / std::max(1, ScramblePer);
			const AirShow::Vec Off = ClimbSlots[K] - ClimbSlots[static_cast<size_t>(Section * ScramblePer)];
			double Over = 0.0, Rise = 0.0;
			const AirShow::Vec Lead = ScrambleLeader(Section, Into, &Over, &Rise);
			AirShow::Vec At = Lead + Aside * Off.X + Ahead * Off.Y + AirShow::Vec(0.0, 0.0, 1.0) * (Off.Z + Off.Y * Rise / std::max(1.0, Over));
			At.Z = std::max(At.Z, (ClimbGround ? std::max(0.0, ClimbGround(At.X, At.Y)) : 0.0) + ScrambleClear);
			Out.push_back(At);
		}
		return Out;
	}

	AirShow::Vec Flyover::ScrambleLeader(int Section, double Into, double* Over, double* Rise) const
	{
		const int Sections = (static_cast<int>(ClimbSlots.size()) + ScramblePer - 1) / std::max(1, ScramblePer);
		const double Gap = ScramblePer == 4 ? ScrambleGapFours : ScrambleGapVics;
		double Along = 0.0, High = 0.0, OverNow = 0.0, RiseNow = 0.0;
		ScramblePath(Into + ScrambleLast + (Sections - 1 - Section) * Gap, Along, High, OverNow, RiseNow);
		if (Over) *Over = OverNow;
		if (Rise) *Rise = RiseNow;
		return ClimbFrom + AirShow::Vec(std::sin(ClimbHeading), std::cos(ClimbHeading), 0.0) * (ScrambleRoll + Along) + AirShow::Vec(0.0, 0.0, 1.0) * High;
	}

	std::vector<AirShow::Vec> Flyover::FormationOf(const std::string& Nation, int Year, int Month, double Span)
	{
		// The squadron as it went up to meet a raid (Month from 0, as the board's). The finger four (the Luftwaffe's
		// Schwarm since Spain; Fighter Command's from the summer of 1941; the American flights and divisions from 1942;
		// the Japanese navy's four-plane shotai from 1944; the Finns' from the Winter War; the Soviet air force's from
		// 1943), three of them, twelve aircraft; else the vic of three: four vics, twelve, Fighter Command's squadron of
		// 1940 (Red, Yellow, Blue and Green sections), three, nine, for the Japanese chutai, the Italian squadriglia and
		// the Soviet eskadrilya. Closed up to climb through cloud together, as squadrons did (each in sight of the
		// next): a wingman 1.6 spans out and 1.2 back from his leader, the sections 5 to 8 spans apart.
		const bool bFours = InFours(Nation, Year, Month);
		std::vector<AirShow::Vec> Slots;
		auto Put = [&Slots, Span](double Right, double Ahead, double Up) { Slots.push_back(AirShow::Vec(Right * Span, Ahead * Span, Up * Span)); };
		if (bFours)
		{
			// (each four: its leader, his wingman out on the left, the second pair's leader out on the right and his
			// wingman beyond him; the second four on the left and the third on the right, each a little back)
			const double Fours[3][3] = { { 0.0, 0.0, 0.0 }, { -7.0, -3.5, -0.4 }, { 8.0, -4.5, 0.3 } };
			for (const auto& F : Fours)
			{
				Put(F[0], F[1], F[2]);
				Put(F[0] - 1.8, F[1] - 1.4, F[2] - 0.15);
				Put(F[0] + 2.2, F[1] - 1.0, F[2] + 0.1);
				Put(F[0] + 4.2, F[1] - 2.2, F[2]);
			}
			return Slots;
		}
		const bool bNine = Nation == "JAP" || Nation == "ITA" || Nation == "USSR";
		const double Vics[4][3] = { { 0.0, 0.0, 0.0 }, { -5.0, -4.0, -0.5 }, { 5.0, -4.0, -0.5 }, { 0.0, -8.0, -1.0 } };
		for (int V = 0; V < (bNine ? 3 : 4); ++V)
		{
			Put(Vics[V][0], Vics[V][1], Vics[V][2]);
			Put(Vics[V][0] - 1.6, Vics[V][1] - 1.2, Vics[V][2] - 0.15);
			Put(Vics[V][0] + 1.6, Vics[V][1] - 1.2, Vics[V][2] - 0.15);
		}
		return Slots;
	}

	std::vector<AirShow::PlaneOut> Flyover::Climbers(double T, double Past) const
	{
		std::vector<AirShow::PlaneOut> Out;
		const double Into = T - RaidEnds() - TargetLong;
		if (!bClimb || Guard >= 0 || Into < 0.0 || Into >= ClimbLong + Past) return Out;
		if (bScramble)
		{
			// (the first squadron off its field: each section on the same climb-out, the later the lower; a wingman where
			// FormationOf has him by his section's leader, on the leader's own slope; none nearer the ground than
			// ScrambleClear)
			const std::vector<AirShow::Vec> Places = ScramblePlaces(Into);
			for (size_t K = 0; K < ClimbSlots.size(); ++K)
			{
				double Over = 0.0, Rise = 0.0;
				ScrambleLeader(static_cast<int>(K) / std::max(1, ScramblePer), Into, &Over, &Rise);
				AirShow::PlaneOut P;
				P.Key = ClimbKey + static_cast<int>(K);
				P.Group = -1;
				P.Side = 1;
				P.bFighter = true;
				P.Model = ClimbModel;
				P.Nation = ClimbNation;
				P.At = Places[K];
				P.Heading = ClimbHeading * 180.0 / Pi;
				if (P.Heading < 0.0) P.Heading += 360.0;
				// (the nose a couple of degrees over the path, as in the climb)
				P.Pitch = std::atan2(Rise, Over) * 180.0 / Pi + 2.0;
				P.Bank = 0.0;
				P.Span = ClimbSpan;
				P.Speed = std::hypot(Over, Rise);
				P.Task = "closing";
				P.Leader = K == 0 ? -1 : ClimbKey;
				Out.push_back(P);
			}
			return Out;
		}
		const double Gamma = std::asin(std::clamp(ClimbRate / ClimbSpeed, 0.0, 0.5));
		const AirShow::Vec Flat(std::sin(ClimbHeading), std::cos(ClimbHeading), 0.0), Right(std::cos(ClimbHeading), -std::sin(ClimbHeading), 0.0);
		const AirShow::Vec Up(0.0, 0.0, 1.0);
		const AirShow::Vec Way = Flat * std::cos(Gamma) + Up * std::sin(Gamma);
		for (size_t K = 0; K < ClimbSlots.size(); ++K)
		{
			const AirShow::Vec& Slot = ClimbSlots[K];
			AirShow::PlaneOut P;
			P.Key = ClimbKey + static_cast<int>(K);
			P.Group = -1;
			P.Side = 1;
			P.bFighter = true;
			P.Model = ClimbModel;
			P.Nation = ClimbNation;
			P.At = ClimbFrom + Way * (ClimbSpeed * Into) + Right * Slot.X + Flat * Slot.Y + Up * Slot.Z;
			P.Heading = ClimbHeading * 180.0 / Pi;
			if (P.Heading < 0.0) P.Heading += 360.0;
			// (the nose a couple of degrees over the path: the wing's angle of attack in a climb at 80 m/s)
			P.Pitch = Gamma * 180.0 / Pi + 2.0;
			P.Bank = 0.0;
			P.Span = ClimbSpan;
			P.Speed = ClimbSpeed;
			P.Task = "closing";
			P.Leader = K == 0 ? -1 : ClimbKey;
			Out.push_back(P);
		}
		return Out;
	}

	double PaceEase::Step(double Battle, double Real)
	{
		if (!(Real > 0.0) || !std::isfinite(Battle)) return Battle;
		if (!(Battle > 0.0))
		{
			Now = -1.0; // (held: at once, and off it at the asked pace at once)
			return Battle;
		}
		const double Want = Battle / Real;
		if (!(Now > 0.0))
		{
			Now = Want;
			return Battle;
		}
		const double Most = std::exp(std::log(20.0) * Real / TwentyfoldS);
		Now = std::clamp(Want, Now / Most, Now * Most);
		return Now * Real;
	}

	double TimeCut::Step(double Asked, double Player, double Share, bool bHome, double Real, double Scale)
	{
		if (!(Real > 0.0) || !std::isfinite(Asked)) return Asked;
		// (the clock is in its fast run, or easing into it after a strike: a clock held, in the flyover or over asks none)
		if (Share > 0.0 && Asked > 0.0)
		{
			if (!bRunning && Black <= 0.0) AirS = RealS = 0.0; // (a new cut)
			bRunning = true;
			RealS += Real;
			double Run = Player; // (the picture goes dark at the player's own pace: nothing races while it can be seen)
			if (Black < 1.0) Black = std::min(1.0, Black + Real / std::max(OutS, 0.01));
			else
			{
				Run = Real * 10.0 * std::max(1.0, Under);
				if (bStraight) Run = std::min(Run, HurryNear); // (a small step here; the scene flies the rest: StraightOn)
				AirS += Run * std::max(Scale, 0.1);
			}
			if (bStraight)
			{
				SettledS = HeldS = 0.0;
				return Run; // (no words, no count)
			}
			const long Minutes = static_cast<long>(AirS / 60.0);
			Words = bHome ? "THE FLIGHT HOME" : "THE FORMATIONS CLOSE";
			if (Minutes >= 1) Words += " \xC2\xB7 " + std::to_string(Minutes) + (Minutes == 1 ? " MINUTE LATER" : " MINUTES LATER");
			return Run;
		}
		bRunning = false;
		if (bStraight && Black >= 1.0 && SettledS < SettleS && HeldS < SettleMost)
		{
			// (there: dark until the picture runs again)
			HeldS += Real;
			if (Real < SlowFrame) SettledS += Real;
			return Asked;
		}
		if (Black > 0.0) Black = std::max(0.0, Black - Real / std::max(InS, 0.01));
		return Asked;
	}

	void TimeCut::SetStraight(bool bOn)
	{
		bStraight = bOn;
		OutS = bOn ? 0.25 : 0.6;
		InS = bOn ? 0.5 : 0.9;
	}

	void TimeCut::Flew(double Battle, double Scale)
	{
		if (Battle > 0.0) AirS += Battle * std::max(Scale, 0.1);
	}

	void KeepLasting(std::vector<AirShow::Fx>& Effects)
	{
		const auto Passing = [](const AirShow::Fx& E)
		{
			switch (E.Kind)
			{
			case AirShow::FxKind::Gun:
			case AirShow::FxKind::Hit:
			case AirShow::FxKind::TrailMove:
			case AirShow::FxKind::Flak:
			case AirShow::FxKind::FallMove:
			case AirShow::FxKind::Splash:
			case AirShow::FxKind::Sound:
			case AirShow::FxKind::ShipGun:
			case AirShow::FxKind::MarkGun:
				return true;
			default:
				return false;
			}
		};
		Effects.erase(std::remove_if(Effects.begin(), Effects.end(), Passing), Effects.end());
	}

	RideKept KeepRide(const std::vector<AirShow::PlaneOut>& Planes, int Squadron, int Current, bool bLost, const std::vector<int>& Unclear)
	{
		RideKept Out;
		const std::vector<int> Line = RideLine(Planes, Squadron);
		if (Line.empty()) return Out;
		auto Clear = [&Unclear](int Key) { return std::find(Unclear.begin(), Unclear.end(), Key) == Unclear.end(); };
		// (round the line from the one after Current: the order RideStep goes)
		const auto After = std::upper_bound(Line.begin(), Line.end(), Current);
		std::vector<int> Round(After, Line.end());
		Round.insert(Round.end(), Line.begin(), After);
		for (const int Key : Round)
		{
			if (Key != Current && Clear(Key))
			{
				Out.Plane = Key;
				return Out;
			}
		}
		const bool bFlies = std::find(Line.begin(), Line.end(), Current) != Line.end();
		if (!bLost && bFlies)
		{
			Out.Plane = Current;
			Out.bStay = true;
			return Out;
		}
		for (const int Key : Round)
		{
			if (Key != Current)
			{
				Out.Plane = Key;
				return Out;
			}
		}
		return Out;
	}

	Nearest NearestSquadron(const std::vector<AirShow::PlaneOut>& Planes, int Side, bool bFighter, int Except, const AirShow::Vec& From)
	{
		Nearest Kind, Any;
		double KindFar = 1e300, AnyFar = 1e300;
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (P.Side != Side || P.Group == Except || P.Group < 0 || !P.bShown || P.bFalling || P.bOnGround) continue;
			const AirShow::Vec Off = P.At - From;
			const double Far = Off.Dot(Off);
			if (P.bFighter == bFighter && Far < KindFar)
			{
				KindFar = Far;
				Kind.Group = P.Group;
				Kind.Plane = P.Key;
			}
			if (Far < AnyFar)
			{
				AnyFar = Far;
				Any.Group = P.Group;
				Any.Plane = P.Key;
			}
		}
		return Kind.Group >= 0 ? Kind : Any;
	}

	std::string GoneWords(const std::string& Gone, const std::string& Next)
	{
		const std::string Who = Gone.empty() ? std::string("That squadron") : Gone;
		return Who + " has no aircraft left in the air. " + (Next.empty() ? std::string("The view follows the fight.") : "Now following " + Next + ".");
	}

	int PlaneAt(const std::vector<Spot>& Spots, double X, double Y)
	{
		int Best = -1;
		double BestShare = 1e300, BestDepth = 1e300;
		for (const Spot& S : Spots)
		{
			if (S.Key < 0 || !std::isfinite(S.X) || !std::isfinite(S.Y) || !(S.Depth > 0.0)) continue;
			const double Radius = std::max(S.Radius, PickLeast);
			const double Off = std::hypot(X - S.X, Y - S.Y);
			if (Off > Radius) continue;
			// (nearest its middle for its size; a tie within a tenth to the one nearer the eye, which is drawn over it)
			const double Share = Off / Radius;
			if (Share < BestShare - 0.1 || (Share <= BestShare + 0.1 && S.Depth < BestDepth))
			{
				Best = S.Key;
				BestShare = std::min(Share, BestShare);
				BestDepth = S.Depth;
			}
		}
		return Best;
	}

	std::string ModelName(const std::string& Model)
	{
		static const std::map<std::string, std::string> Known = {
			{ "B5N", "B5N Kate" }, { "D3A", "D3A Val" }, { "SBD", "SBD Dauntless" }, { "TBD", "TBD Devastator" }, { "TBF", "TBF Avenger" },
			{ "F4F", "F4F Wildcat" }, { "F6F", "F6F Hellcat" }, { "G4M", "G4M Betty" }, { "G3M", "G3M Nell" }, { "A6M", "A6M Zero" },
			{ "P40", "P-40 Warhawk" }, { "P-40", "P-40 Warhawk" }, { "Stuka", "Ju 87 Stuka" }, { "Me262", "Me 262" }, { "C202", "C.202" },
			{ "SM79", "SM.79" }, { "Pe2", "Pe-2" }, { "LeO451", "LeO 451" }, { "D520", "D.520" }, { "B17", "B-17 Flying Fortress" },
			{ "B24", "B-24 Liberator" },
		};
		const auto It = Known.find(Model);
		if (It != Known.end()) return It->second;
		const auto Upper = [](char C) { return std::isupper(static_cast<unsigned char>(C)) != 0; };
		const auto Lower = [](char C) { return std::islower(static_cast<unsigned char>(C)) != 0; };
		const auto Digit = [](char C) { return std::isdigit(static_cast<unsigned char>(C)) != 0; };
		// (the German makers': two letters, the second small, then the number: Bf109, He111, Ju88, Do17, Fw190)
		if (Model.size() >= 3 && Upper(Model[0]) && Lower(Model[1]) && Digit(Model[2])) return Model.substr(0, 2) + " " + Model.substr(2);
		// (the American Army's: one letter, then the number: B25, P51, A20)
		if (Model.size() >= 2 && Upper(Model[0]) && Digit(Model[1]) && std::all_of(Model.begin() + 1, Model.end(), Digit)) return Model.substr(0, 1) + "-" + Model.substr(1);
		return Model;
	}

	std::string LockLabel(const std::string& Model, const std::string& Unit, const std::string& Who)
	{
		std::string Out;
		for (const std::string* Part : { &Model, &Unit, &Who })
		{
			if (Part->empty()) continue;
			if (!Out.empty()) Out += " \xC2\xB7 ";
			Out += *Part;
		}
		return Out;
	}

	double LockFov(double LensAcross, double Aspect)
	{
		// (FreeEye's lens is the vertical one: its tangent the across one's over the picture's aspect)
		const double A = std::isfinite(Aspect) && Aspect > 0.1 ? Aspect : 16.0 / 9.0;
		return 2.0 * std::atan(std::tan(std::clamp(LensAcross, 5.0, 150.0) * 0.5 * Pi / 180.0) / A) * 180.0 / Pi;
	}
}
