/**
 * The admiral's desk (Battle/SeaAdmiral, Battle/SeaAdmiralPaint: the game's own code, no engine) on the bench. Run by
 * Tools/sea_admiral/run.sh.
 *   sea_admiral_test hands <data/battle/sea.json>            every key and click of SEA-LIVE.md on a small made battle
 *   sea_admiral_test tapes <recording.json> ...              the recorded actions through the desk, at five window sizes
 *   (play, fuzz, news: "admiral" as the last word turns on live.ts's stand-in for BROADSIDE and the dodge; "night" fights it in
 *    the dark, with them too)
 *   sea_admiral_test play <live.mjs> <which> <seed> <side>   an admiral who only clicks and presses keys, a whole battle long
 *   sea_admiral_test fuzz <live.mjs> <which> <seed> <side>   the same battle under hands that do anything
 *   sea_admiral_test news <live.mjs> <which> <seed> <side> <pace>   a battle watched and its news held to their pace (SEA_ADMIRAL_NEWS=1 prints them)
 *   sea_admiral_test junk <rounds> <seed>                    broken views, broken answers, broken places
 *   sea_admiral_test clock <live.mjs>                        what a frame of the largest fleets costs
 */
#include "bench.h"
#include "sheet_check.h"

#include "Battle/SeaAdmiralInner.h"

#include <cctype>
#include <chrono>
#include <random>
#include <set>

using namespace Bench;
using SeaAdmiral::Item;
using SeaAdmiral::Shape;
using SeaAdmiral::Sheet;
using SeaAdmiral::View;

namespace
{
	int Failed = 0;

	void Check(bool bOk, const std::string& What)
	{
		std::printf("  %s %s\n", bOk ? "ok   " : "FAILED", What.c_str());
		Failed += bOk ? 0 : 1;
	}

	/** Said once however many frames it stands. */
	void Fault(const std::string& What)
	{
		static std::set<std::string> Said;
		if (What.empty()) return;
		++Failed;
		if (Said.size() < 40 && Said.insert(What).second) std::printf("  FAILED %s\n", What.c_str());
	}

	/** Both fleets have a Battleship 4: a line of words that names a ship says whose she is. (A name by itself, on her tag, her
	 * card or the plot, has her side's colour and mark.) Nothing where every line does. */
	std::string Whose(const Sheet& P)
	{
		static const char* const Kinds[4] = { "battleship ", "carrier ", "cruiser ", "destroyers " };
		std::string Before;
		for (const Item& I : P.Items)
		{
			if (I.What != Shape::Words) continue;
			std::string S = P.WordOf(I);
			for (char& C : S) C = static_cast<char>(std::tolower(static_cast<unsigned char>(C)));
			for (const char* Kind : Kinds)
			{
				const size_t N = std::char_traits<char>::length(Kind);
				for (size_t At = S.find(Kind); At != std::string::npos; At = S.find(Kind, At + 1))
				{
					if (At + N >= S.size() || !std::isdigit(static_cast<unsigned char>(S[At + N]))) continue;
					if (At == 0 && S.find_first_not_of("0123456789", N) == std::string::npos) continue;
					// (a line may be cut just before her name)
					const std::string Lead = At ? S.substr(0, At) : Before + " ";
					const auto Ends = [&Lead](const char* With) { const std::string W = With; return Lead.size() >= W.size() && Lead.compare(Lead.size() - W.size(), W.size(), W) == 0; };
					if (!Ends("your ") && !Ends("enemy ")) return "whose ship: \"" + P.WordOf(I) + "\"";
				}
			}
			Before = S;
		}
		return std::string();
	}

	void Look(const Sheet& P, const std::string& Where, bool bRest = false)
	{
		for (const std::string& F : { SheetCheck::Fault(P, bRest), SheetCheck::SlateFault(P, false, bRest), SheetCheck::SlateFault(P, true, bRest), Whose(P) })
			if (!F.empty()) Fault(Where + ": " + F);
	}

	/** The same picture once the ships' names have slid to their places. */
	void AtRest(Scene& S, const std::string& Where)
	{
		for (int I = 0; I < 3; ++I) S.D.See(S.T, 0.5, S.Ships, S.Glass(), S.Wide(), S.High(), S.Scale), S.D.Paint();
		S.D.See(S.T, 0.01, S.Ships, S.Glass(), S.Wide(), S.High(), S.Scale);
		Look(S.D.Paint(), Where + " at rest", true);
	}

	/** Whether the page says it, over the ends of its lines too. */
	bool Says(const Sheet& P, const std::string& Words)
	{
		std::string All;
		for (const Item& I : P.Items)
			if (I.What == Shape::Words && I.Fill.A > 0.1f) All += P.WordOf(I) + " ";
		return All.find(Words) != std::string::npos;
	}

	/** The news as they stand on the page, the newest first, each in one piece however many lines it takes. */
	std::vector<std::string> NewsOn(const Sheet& P)
	{
		std::vector<std::string> All;
		double Last = -99.0;
		for (const Item& I : P.Items)
		{
			if (I.What != Shape::Words || I.Layer != 13 || I.X > 60.0 || I.Y > P.High * 0.4) continue;
			if (I.Y - Last < 20.0 * I.X / 35.0) All.back() += " " + P.WordOf(I);
			else All.push_back(P.WordOf(I));
			Last = I.Y;
		}
		return All;
	}

	/** Whether the word at his pointer, held here, names a ship of his: "Your Cruiser 2", "Your battlecruiser Hood". */
	bool Names(SeaAdmiral::Desk& D, const std::string& Called, double X, double Y)
	{
		D.Move(X, Y);
		const Sheet& P = D.Paint();
		if (P.Pointer != 1) return false;
		for (const Item& I : P.Items)
		{
			if (I.What != Shape::Words || I.Layer < 34) continue;
			const std::string W = P.WordOf(I);
			const size_t At = W.find(Called + "  ");
			if (W.compare(0, 5, "Your ") == 0 && At != std::string::npos && (At == 5 || W.find(' ', 5) == At - 1)) return true;
		}
		return false;
	}

	/** Her card in the tray, found as he finds it: the pointer run along it, the hover naming her. */
	bool CardOf(SeaAdmiral::Desk& D, double Wide, double High, const std::string& Called, double& X, double& Y)
	{
		Y = High - 26.0;
		for (X = 6.0; X < Wide - 12.0; X += 9.0)
			if (Names(D, Called, X, Y)) return true;
		return false;
	}

	// ---- A small battle made by hand ---------------------------------------------------------------------------------------------------

	struct Ship
	{
		int Id;
		bool bHis;
		const char* Cls;
		std::string Name;
		double X, Y;
		std::string State = "steady";
		double Str = 1.0;
		int Ships = 1, Ships0 = 1;
		std::string Order = std::string(), Strike = std::string(), Gait = "cruise";
		int Foe = -1;
		/** (the admiral's orders: the seconds till the torpedoes at her arrive, below 0 none; whether she turns away; the share of her guns that bear) */
		double Fish = -1.0, Bears = -1.0;
		bool bEvading = false;
		/** (by night: nobody of the other side makes her out; she holds her fire) */
		bool bUnseen = false, bSilent = false;
		/** (guns that stay out once hit: how many turrets she has, and how many are out; 0 not said) */
		int Turrets = 0, Out = 0;
		/** (his campaign knows her by name: "battleship", "battlecruiser" or "carrier", and Name is hers) */
		std::string Named = std::string();
	};

	struct Made
	{
		std::vector<Ship> Ships;
		std::string Me = "att", Broken = "null", Events = "[]", Zones = "[]", Over = "null";
		double T = 0.0, NearHis = 0.0, NearTheirs = 0.0, Chance = 0.62;
		int Minutes = 4;
		bool bQuiet = true;
		/** The rules have the admiral's orders and say so; bSays: their answers come whether they said so or not. */
		bool bAdmiral = false, bSays = false;
		/** A night action, and what the rules say of it: the enemy found, not found by him, a gun fired, near enough for star shell, till the next. */
		bool bNight = false, bSighted = false, bHidden = true, bMet = false, bInReach = false;
		int StarIn = 0;

		static std::string Silenced(const Ship& S)
		{
			if (!S.Turrets) return std::string();
			std::string Which;
			for (int K = 0; K < S.Out; ++K) Which += (K ? "," : "") + std::to_string(K);
			return ",\"turrets\":{\"of\":" + std::to_string(S.Turrets) + ",\"fore\":" + std::to_string(S.Turrets / 2) + ",\"out\":[" + Which + "]}";
		}

		std::string Text() const
		{
			const std::string Them = Me == "att" ? "def" : "att";
			std::string U, O, C, F, Tp, Gn;
			for (const Ship& S : Ships)
			{
				const std::string Id = std::to_string(S.Id);
				const auto Add = [&Id](std::string& To, const std::string& What) { To += (To.empty() ? "\"" : ",\"") + Id + "\":" + What; };
				char B[640];
				std::snprintf(B, sizeof B,
					"%s{\"id\":%d,\"side\":\"%s\",\"kind\":\"%s\",\"name\":\"%s\",\"x\":%.1f,\"y\":%.1f,\"face\":%.3f,\"str\":%.3f,\"mor\":1,\"state\":\"%s\",\"figures0\":%d,\"figures\":%d,\"speed\":11,\"engaged\":%d,"
					"\"extra\":{\"cls\":\"%s\",\"ships0\":%d,\"ships\":%d,\"speed\":\"%s\"%s%s%s}}",
					U.empty() ? "" : ",", S.Id, S.bHis ? Me.c_str() : Them.c_str(), S.Cls, S.Name.c_str(), S.X, S.Y, S.bHis ? 0.0 : 3.1416, S.Str, S.State.c_str(), S.Ships0, S.Ships, S.Foe, S.Cls, S.Ships0, S.Ships, S.Gait.c_str(), S.bUnseen ? ",\"unseen\":true" : "", S.bSilent ? ",\"holdsFire\":true" : "", (Silenced(S) + (S.Named.empty() ? std::string() : ",\"named\":\"" + S.Named + "\"")).c_str());
				U += B;
				Add(C, "\"" + S.Name + (S.Ships < S.Ships0 ? " \xC2\xB7 " + std::to_string(S.Ships) + " of " + std::to_string(S.Ships0) : std::string()) + "\"");
				if (!S.Order.empty()) Add(O, S.Order);
				if (!S.Strike.empty()) Add(F, S.Strike);
				if (S.bHis && S.Fish >= 0.0) Add(Tp, "{\"in\":" + std::to_string(S.Fish) + ",\"evading\":" + (S.bEvading ? "true}" : "false}"));
				if (S.bHis && S.Bears >= 0.0) Add(Gn, std::to_string(S.Bears));
			}
			char B[256];
			std::snprintf(B, sizeof B, "{\"t\":%.1f,\"limit\":1500,\"me\":\"%s\",\"over\":%s,", T, Me.c_str(), Over.c_str());
			char N[256];
			std::snprintf(N, sizeof N, "\"sea\":{\"quiet\":%s,\"broken\":%s,\"near\":{\"%s\":%.3f,\"%s\":%.3f},\"odds\":1.1,\"chance\":%.3f,\"minutes\":%d,", bQuiet ? "true" : "false", Broken.c_str(), Me.c_str(), NearHis,
				Them.c_str(), NearTheirs, Chance, Minutes);
			return std::string(B) + "\"units\":[" + U + "],\"events\":" + Events + ",\"zones\":" + Zones + "," + N + "\"orders\":{" + O + "},\"called\":{" + C + "},\"strike\":{" + F + "}" + (bAdmiral || bSays ? ",\"fish\":{" + Tp + "},\"bears\":{" + Gn + "}" : std::string()) + (bNight ? Dark() : std::string()) + "}}";
		}
		/** The view's `sea.night` (SEA-LIVE.md). */
		std::string Dark() const
		{
			int Guns = 0, Held = 0;
			double Near = 1e9;
			for (const Ship& S : Ships)
				if (S.bHis && S.State == "steady" && std::string(S.Cls) != "cv")
				{
					++Guns;
					Held += S.bSilent;
					for (const Ship& E : Ships)
						if (!E.bHis && !E.bUnseen) Near = std::min(Near, std::hypot(E.X - S.X, E.Y - S.Y));
				}
			const auto Yes = [](bool b) { return b ? "true" : "false"; };
			char B[320];
			std::snprintf(B, sizeof B, ",\"night\":{\"moon\":{\"lit\":0.5,\"up\":30,\"from\":90},\"guns\":%d,\"held\":%d,\"star\":%d,\"inReach\":%s,\"sighted\":%s,\"hidden\":%s,\"near\":%s,\"met\":%s}", Guns, Held, StarIn,
				Yes(bInReach), Yes(bSighted), Yes(bHidden), Near < 1e8 ? std::to_string(Near).c_str() : "null", Yes(bMet));
			return B;
		}
		std::string Opened() const
		{
			return std::string("{\"field\":{\"size\":20000,\"edge\":2500,\"zoneName\":\"North Sea\"") + (bAdmiral ? ",\"admiral\":true" : "")
				+ (bNight ? ",\"night\":{\"moon\":{\"lit\":0.5,\"up\":30,\"from\":90},\"radar\":{\"att\":true},\"star\":{\"reach\":5400,\"flight\":8,\"burn\":45,\"r\":2500},\"point\":1400}" : "") + "},\"head\":{\"title\":\"Two squadrons\",\"date\":\"May 1941\",\"zoneName\":\"North Sea\",\"odds\":1.1,\"chance\":0.62,"
				"\"att\":{\"nat\":\"UK\",\"adj\":\"British\",\"human\":true,\"fleets\":[\"Home Fleet\"]},\"def\":{\"nat\":\"GER\",\"adj\":\"German\",\"human\":false,\"fleets\":[\"Battle Fleet\"]}},\"view\":" + Text() + "}";
		}
		Ship& Of(int Id)
		{
			for (Ship& S : Ships)
				if (S.Id == Id) return S;
			throw std::runtime_error("no ship " + std::to_string(Id));
		}
		/** The rules' part: an order he gives stands in the next view. */
		void Obey(const Json& O)
		{
			const std::string Do = O["do"].Str("");
			for (size_t I = 0; I < O["units"].Count(); ++I)
			{
				Ship& S = Of(O["units"].At(I).Int());
				if (Do == "hold") S.Order = "{\"kind\":\"hold\"}";
				else if (Do == "withdraw") S.Order = "{\"kind\":\"leave\"}";
				else if (Do == "attack" || Do == "ability") S.Order = "{\"kind\":\"attack\",\"target\":" + std::to_string(O["target"].Int()) + (O["units"].Count() > 1 ? ",\"fleet\":true}" : "}");
				else if (Do == "move") S.Order = "{\"kind\":\"move\",\"x\":" + std::to_string(O["x"].Num()) + ",\"y\":" + std::to_string(O["y"].Num()) + "}";
				else if (Do == "line") S.Order = "{\"kind\":\"move\",\"x\":" + std::to_string((O["x0"].Num() + O["x1"].Num()) / 2) + ",\"y\":" + std::to_string((O["y0"].Num() + O["y1"].Num()) / 2) + "}";
				else if (Do == "sea:broadside" && bAdmiral) S.Order = "{\"kind\":\"broadside\"}";
				else if (Do == "sea:evade" && bAdmiral) S.bEvading = S.Fish >= 0.0;
				else if (Do == "sea:holdFire" && bNight) S.bSilent = O["on"].Truth();
				else if (Do == "sea:star" && bNight) StarIn = 90;
				else if (Do == "sea:speed") S.Gait = O["speed"].Str("");
			}
		}
	};

	/** The desk before that battle, and his hands on it. */
	struct Table
	{
		Made M;
		Scene S;
		std::vector<Json> Got;
		std::vector<std::string> Raw;
		std::vector<std::string> Heard;
		double Lx = -1.0, Ly = -1.0;

		explicit Table(bool bKnows = true, const char* Me = "att", bool bAdmiral = false, bool bNight = false)
		{
			M.Me = Me;
			M.bAdmiral = bAdmiral || bNight;
			M.bNight = bNight;
			M.Ships = { { 1, true, "bb", "Battleship 1", 9300, 5000 }, { 2, true, "bb", "Battleship 2", 10700, 5000 }, { 3, true, "ca", "Cruiser 1", 8600, 5700 }, { 4, true, "cv", "Carrier 1", 10000, 3900 },
				{ 5, true, "dd", "Destroyers 1", 11300, 5900 }, { 11, false, "bb", "Battleship 1", 9500, 9000 }, { 12, false, "ca", "Cruiser 1", 10700, 8800 }, { 13, false, "dd", "Destroyers 1", 11600, 8600 } };
			for (const int Id : { 5, 13 }) M.Of(Id).Ships = M.Of(Id).Ships0 = 4;
			M.Of(4).Strike = "{\"ready\":true,\"in\":0}";
			// (a night action has no carriers, and nobody is in sight as it opens)
			if (bNight) std::erase_if(M.Ships, [](const Ship& H) { return H.Id == 4; });
			for (Ship& H : M.Ships) H.bUnseen = bNight && !H.bHis;
			S.Window(1440.0, 900.0);
			if (bKnows) S.D.Knows({ "pick", "engage", "pace", "plot", "film", "broadside", "focus", "dodge", "silence", "openfire" });
			S.Open(Read(M.Opened()));
			S.Cam.Over(10000.0, 5400.0, 0.0, 2600.0, 520.0, 9.0);
			Rest(0.6);
		}
		/** One frame: his orders to the made rules, their view, the picture. */
		const Sheet& Frame(double Dt = 0.05)
		{
			bool bAny = false;
			for (const std::string& O : S.D.TakeOrders())
			{
				Raw.push_back(O);
				Got.push_back(Read(O));
				M.Obey(Got.back());
				S.D.Answered(true);
				bAny = true;
			}
			if (bAny) S.Give(Read(M.Text()));
			S.D.See(S.T, Dt, S.Ships, S.Glass(), S.Wide(), S.High(), S.Scale);
			double X = 0.0, Y = 0.0;
			if (S.D.TakeLook(X, Y)) { Lx = X; Ly = Y; }
			for (const std::string& H : S.D.TakeSounds()) Heard.push_back(H);
			const Sheet& P = S.D.Paint();
			Look(P, "hands");
			return P;
		}
		const Sheet& Rest(double Seconds)
		{
			const Sheet* P = nullptr;
			for (double Done = 0.0; Done < Seconds || !P; Done += 0.05) P = &Frame();
			return *P;
		}
		/** The rules' next view, as M stands. */
		const Sheet& Give(double By = 1.0)
		{
			M.T += By;
			S.Give(Read(M.Text()));
			return Frame();
		}
		bool Key(const char* K, bool bShift = false, bool bChord = false)
		{
			const bool bTaken = S.D.Key(K, true, bShift, bChord, false);
			S.D.Key(K, false, bShift, bChord, false);
			Frame();
			return bTaken;
		}
		void Click(int Button, double X, double Y, bool bShift = false, bool bChord = false)
		{
			S.D.Move(X, Y);
			S.D.Down(Button, X, Y, bShift, bChord);
			S.D.Up(Button, X, Y);
			Frame();
		}
		void Twice(double X, double Y)
		{
			S.D.Down(0, X, Y, false, false);
			S.D.Up(0, X, Y);
			S.D.Double(0, X, Y);
			S.D.Up(0, X, Y);
			Frame();
		}
		void Drag(int Button, double X0, double Y0, double X1, double Y1)
		{
			S.D.Move(X0, Y0);
			S.D.Down(Button, X0, Y0, false, false);
			S.D.Move((X0 + X1) / 2, (Y0 + Y1) / 2);
			Frame();
			S.D.Move(X1, Y1);
			S.D.Up(Button, X1, Y1);
			Frame();
		}
		/** A board point on the screen. */
		void On(double Bx, double By, double& X, double& Y, double Up = 0.0) const
		{
			double U = 0.0, V = 0.0, D = 0.0;
			if (!S.Cam.On(Bx, By, Up, U, V, D)) throw std::runtime_error("behind the eye");
			X = U * S.Wide();
			Y = V * S.High();
		}
		void Hull(int Id, double& X, double& Y) { On(M.Of(Id).X, M.Of(Id).Y, X, Y, 4.0); }
		/** Her name's tag: the words nearest over her hull. */
		bool Tag(int Id, double& X, double& Y)
		{
			double Hx = 0.0, Hy = 0.0, Best = 160.0;
			Hull(Id, Hx, Hy);
			const Sheet& P = S.D.Paint();
			bool bFound = false;
			for (const Item& I : P.Items)
				if (I.What == Shape::Words && P.WordOf(I) == M.Of(Id).Name && I.Y + 6.0 < Hy && std::hypot(I.X + I.W / 2 - Hx, I.Y - Hy) < Best)
				{
					Best = std::hypot(I.X + I.W / 2 - Hx, I.Y - Hy);
					X = I.X + I.W / 2;
					Y = I.Y + 7.0;
					bFound = true;
				}
			return bFound;
		}
		bool Button(const std::string& Name, double& X, double& Y)
		{
			const Sheet& P = S.D.Paint();
			for (const auto& B : P.Spots)
				if (P.Book->Text(B.Name) == Name && !B.bOff)
				{
					X = B.X + B.W / 2;
					Y = B.Y + B.H / 2;
					return true;
				}
			return false;
		}
		bool ClickOn(const std::string& Name, int B = 0, bool bShift = false)
		{
			double X = 0.0, Y = 0.0;
			if (!Button(Name, X, Y)) return false;
			Click(B, X, Y, bShift);
			return true;
		}
		bool Card(int Id, double& X, double& Y)
		{
			const Ship& H = M.Of(Id);
			return CardOf(S.D, S.Wide(), S.High(), H.Name + (H.Ships < H.Ships0 ? " \xC2\xB7 " + std::to_string(H.Ships) + " of " + std::to_string(H.Ships0) : std::string()), X, Y);
		}
		bool ClickCard(int Id, bool bShift = false, bool bChord = false)
		{
			double X = 0.0, Y = 0.0;
			if (!Card(Id, X, Y)) return false;
			Click(0, X, Y, bShift, bChord);
			return true;
		}
		/** Her mark on a plot (the small one's corner, or the large one): where the pointer finds her. */
		bool Mark(int Id, bool bLarge, double& X, double& Y)
		{
			const double G = S.High() - 230.0;
			const double L = bLarge ? S.Wide() * 0.1 : S.Wide() - 230.0, T = bLarge ? 110.0 : G, R = bLarge ? S.Wide() * 0.9 : S.Wide() - 12.0, B = bLarge ? S.High() - 130.0 : S.High() - 12.0;
			const bool bHis = M.Of(Id).bHis;
			double Sx = 0.0, Sy = 0.0;
			int N = 0;
			for (double Y0 = T; Y0 < B; Y0 += 3.0)
				for (double X0 = L; X0 < R; X0 += 3.0)
				{
					if (bHis ? !Names(S.D, M.Of(Id).Name, X0, Y0) : (S.D.Move(X0, Y0), S.D.EnemyInMind() != Id)) continue;
					Sx += X0;
					Sy += Y0;
					++N;
				}
			S.D.Leave();
			Frame();
			if (!N) return false;
			X = Sx / N;
			Y = Sy / N;
			return true;
		}
		void Clear() { Got.clear(); Raw.clear(); Heard.clear(); }
		std::string Do(size_t I = 0) const { return I < Got.size() ? Got[I]["do"].Str("") : std::string("nothing"); }
		std::vector<int> UnitsOf(size_t I = 0) const
		{
			std::vector<int> U;
			if (I < Got.size())
				for (size_t K = 0; K < Got[I]["units"].Count(); ++K) U.push_back(Got[I]["units"].At(K).Int());
			return U;
		}
	};

	using Ids = std::vector<int>;

	// ---- Every key and every click ------------------------------------------------------------------------------------------------------

	void Opening()
	{
		std::printf("The opening\n");
		Table A(false);
		const Sheet& P = A.Rest(0.3);
		Check(A.S.D.Waiting() && A.S.D.Pace() == 1.0 && Says(P, "Space: begin"), "it waits for him, the fleets steaming on behind the card");
		{
			Table Long(false);
			Long.S.T = 43.0;
			Long.Frame();
			const double Slowing = Long.S.D.Pace();
			Long.S.T = 45.0;
			Long.Frame();
			Check(Slowing > 0.2 && Slowing < 0.6 && Long.S.D.Pace() == 0.0 && Long.S.D.Waiting(), "for three quarters of a minute: then they come softly to rest");
		}
		Check(Says(P, "YOUR FLEET") && Says(P, "GERMAN FLEET") && Says(P, "THE AIM") && Says(P, "ADVICE") && Says(P, "BEGIN") && Says(P, "62%"), "the card: two fleets, the staff's odds, the aim, one line of advice, BEGIN");
		Check(Says(P, "Click one of your ships"), "the first tip");
		Check(!A.S.D.Key("Enter", true, false, false, false) && A.S.D.Waiting(), "Enter does not begin it (it only closes the last card)");
		A.Key("Space");
		Check(!A.S.D.Waiting() && A.S.D.Pace() == 8.0, "Space begins, eight times as fast while no gun is in range");
		Check(Says(A.Frame(), "\xC3\x97" "8"), "the picture says so");
		Table B;
		Check(B.ClickOn("begin") && !B.S.D.Waiting(), "a click on BEGIN begins too");
		Table C;
		double X = 0.0, Y = 0.0;
		C.Hull(1, X, Y);
		C.Click(0, X, Y);
		Check(C.S.D.InHand() == Ids{ 1 } && C.S.D.Waiting() && C.S.D.Pace() == 0.0 && Says(C.Frame(), "PAUSED"), "a ship can be picked, and ordered, before it begins: the battle holds for it");
		C.Hull(11, X, Y);
		C.Click(1, X, Y);
		Check(C.Do() == "attack" && C.S.D.Pace() == 0.0, "an order given in the pause is sent at once, and the battle stays paused");
	}

	/** The word at his pointer: over open water when he comes to rest there, and never over the film. */
	void AtThePointer()
	{
		std::printf("The word at the pointer\n");
		Table A;
		A.Key("Space");
		double X = 0.0, Y = 0.0;
		A.Hull(3, X, Y);
		A.Click(0, X, Y);
		A.On(10000.0, 7000.0, X, Y);
		A.S.D.Move(X, Y);
		Check(!Says(A.Rest(0.3), "steer here"), "no tail to a pointer on its way");
		Check(Says(A.Rest(0.8), "steer here"), "at rest over open water: what a right click does there");
		Check(!Says(A.Rest(4.0), "steer here"), "read by now: it goes");
		A.S.D.Move(X + 30.0, Y);
		Check(Says(A.Rest(1.0), "steer here"), "and comes again where he rests next");
		A.Key("C");
		Check(!Says(A.Rest(1.0), "steer here") && !Says(A.Rest(3.0), "steer here"), "not over the film");
		A.Hull(3, X, Y);
		A.S.D.Move(X, Y);
		Check(Says(A.Rest(0.4), "hull"), "there a ship under a moving pointer says who she is");
		Check(!Says(A.Rest(4.0), "hull"), "and the picture is clean again when it rests");

		// Enemies in a cluster, their names crowding each other: the pointer lies still, and so does what it says.
		Table C;
		C.Key("Space");
		for (int I = 0; I < 16; ++I)
			C.M.Ships.push_back({ 40 + I, false, I % 4 ? "dd" : "bb", (I % 4 ? "Destroyers " : "Battleship ") + std::to_string(20 + I), 9700.0 + (I % 8) * 95.0, I < 8 ? 7600.0 : 8000.0 });
		C.Give();
		C.Rest(1.0);
		C.Hull(43, X, Y);
		int Places = 0, Named = 0, Changed = 0;
		for (double Dy = -70.0; Dy <= 10.0; Dy += 8.0)
			for (double Dx = -120.0; Dx <= 160.0; Dx += 23.0)
			{
				C.S.D.Move(X + Dx, Y + Dy);
				C.Rest(0.8);
				const int Is = C.S.D.EnemyInMind();
				++Places;
				Named += Is >= 0;
				for (int K = 0; K < 12; ++K)
				{
					C.Frame(0.1);
					if (C.S.D.EnemyInMind() != Is) { ++Changed; break; }
				}
			}
		Check(Named * 3 > Places && Changed == 0, "at rest among names that crowd each other it stays on one ship (" + std::to_string(Changed) + " of " + std::to_string(Places) + " places changed)");
		C.Hull(43, X, Y);
		C.S.D.Move(X, Y);
		C.Rest(0.5);
		const int On0 = C.S.D.EnemyInMind();
		for (Ship& O : C.M.Ships) O.X += O.Id >= 40 ? 2500.0 : 0.0;
		C.Give();
		C.Rest(0.5);
		Check(On0 >= 40 && C.S.D.EnemyInMind() < 0, "but not on one that has steamed away from under it");
	}

	void Picking()
	{
		std::printf("Picking\n");
		Table A;
		A.Key("Space");
		double X = 0.0, Y = 0.0, X1 = 0.0, Y1 = 0.0;
		A.Hull(1, X, Y);
		A.Click(0, X, Y);
		Check(A.S.D.InHand() == Ids{ 1 }, "a click on her hull picks her");
		A.Click(0, X, Y - 120.0);
		Check(A.S.D.InHand().empty(), "a click on open sea lets go");
		Check(A.Tag(2, X, Y), "she has a tag");
		A.Click(0, X, Y);
		Check(A.S.D.InHand() == Ids{ 2 }, "a click on her tag picks her");
		Check(A.ClickCard(3) && A.S.D.InHand() == Ids{ 3 }, "a click on her card picks her");
		Check(A.ClickCard(4, true) && A.S.D.InHand() == Ids({ 3, 4 }), "Shift and a click adds her");
		Check(A.ClickCard(3, true) && A.S.D.InHand() == Ids{ 4 }, "Shift and a click on one in hand drops her");
		A.ClickCard(5, false, true);
		Check(A.S.D.InHand() == Ids({ 4, 5 }), "Control and a click adds as Shift does");
		for (const bool bLarge : { false, true })
		{
			if (bLarge) A.Key("O");
			bool bAll = true;
			for (const int Id : { 1, 3, 4 })
			{
				bAll = bAll && A.Mark(Id, bLarge, X, Y);
				A.Click(0, X, Y);
				bAll = bAll && A.S.D.InHand() == Ids{ Id };
			}
			Check(bAll, bLarge ? "a click on her mark on the large plot picks her" : "a click on her mark on the small plot picks her");
			if (bLarge) A.Key("O");
		}
		A.Hull(1, X, Y);
		A.Hull(2, X1, Y1);
		A.Drag(0, std::min(X, X1) - 40, std::min(Y, Y1) - 25, std::max(X, X1) + 40, std::max(Y, Y1) + 25);
		Check(A.S.D.InHand() == Ids({ 1, 2 }), "a drag on the sea picks what its box holds");
		{
			// (while the box is drawn the two are ringed already, softer than those in hand, and nothing is said by the pointer)
			A.Key("Esc");
			const auto Rings = [&A]() { int N = 0; for (const Item& I : A.Frame().Items) N += I.What == Shape::Line && I.Layer == 0 && I.Count > 20; return N; };
			const int Was = Rings();
			A.S.D.Down(0, std::min(X, X1) - 40, std::min(Y, Y1) - 25, false, false);
			A.S.D.Move(std::max(X, X1) + 40, std::max(Y, Y1) + 25);
			Check(Rings() == Was + 2 && A.S.D.InHand().empty(), "the ships in the box are ringed while he draws it");
			A.S.D.Move(std::min(X, X1) - 30, std::min(Y, Y1) - 20);
			Check(Rings() == Was, "and no longer when it is drawn small again");
			A.S.D.Up(0, std::max(X, X1) + 40, std::max(Y, Y1) + 25);
			Check(A.S.D.InHand() == Ids({ 1, 2 }), "what it held when he let go is in hand");
		}
		A.Twice(X, Y);
		Check(A.S.D.InHand() == Ids({ 1, 2 }), "a double click picks every ship of that kind");
		A.Key("Esc");
		Check(A.S.D.InHand().empty(), "Esc lets go of those in hand");
		A.Key("Tab");
		const Ids First = A.S.D.InHand();
		A.Key("Tab");
		const Ids Second = A.S.D.InHand();
		A.Key("Tab", true);
		Check(First == Ids{ 1 } && Second == Ids{ 2 } && A.S.D.InHand() == First, "Tab the next, Shift+Tab the one before");
		A.Hull(11, X, Y);
		A.Click(0, X, Y);
		A.S.D.Leave();
		Check(A.S.D.EnemyInMind() == 11 && A.S.D.InHand() == First, "a click on an enemy marks it and keeps those in hand");
	}

	void Orders()
	{
		std::printf("Orders\n");
		Table A;
		A.Key("Space");
		double X = 0.0, Y = 0.0, X1 = 0.0, Y1 = 0.0;
		const auto Engaged = [&A](int Target, const Ids& Us) { return A.Got.size() == 1 && A.Do() == "attack" && A.Got[0]["target"].Int() == Target && A.UnitsOf() == Us; };
		A.ClickCard(1);
		A.Hull(11, X, Y);
		A.S.D.Move(X, Y);
		Check(Says(A.Frame(), "ENGAGE: enemy Battleship 1, 4.0 km, in range") && A.S.D.Paint().Pointer == 2, "over an enemy the pointer says what a right click does");
		A.Click(1, X, Y);
		Check(Engaged(11, { 1 }), "a right click on her hull: engage");
		A.Clear();
		A.Click(1, X, Y);
		Check(A.Got.size() == 1 && A.Do() == "sea:speed" && A.Got[0]["speed"].Str("") == "flank", "a second one: full speed after her, and the order is not sent twice");
		A.Clear();
		A.Click(1, X, Y);
		Check(A.Got.empty(), "a third sends nothing");
		Check(A.Tag(12, X, Y), "the enemy cruiser has a tag");
		A.Click(1, X, Y);
		Check(Engaged(12, { 1 }), "a right click on its tag: engage");
		A.Clear();
		Check(A.Mark(13, false, X, Y), "the enemy destroyers have a mark on the small plot");
		A.ClickCard(3);
		A.Click(1, X, Y);
		Check(Engaged(13, { 3 }), "a right click on it: engage");
		A.Clear();
		A.Key("O");
		Check(A.Mark(11, true, X, Y), "and one on the large plot");
		A.ClickCard(2);
		A.Click(1, X, Y);
		Check(Engaged(11, { 2 }), "a right click on it: engage");
		A.Clear();
		A.Key("O");

		A.On(9000.0, 6800.0, X, Y);
		A.ClickCard(3);
		A.Click(1, X, Y);
		Check(A.Got.size() == 1 && A.Do() == "move" && std::abs(A.Got[0]["x"].Num() - 9000.0) < 40 && std::abs(A.Got[0]["y"].Num() - 6800.0) < 40, "a right click on the sea: steer there");
		A.Clear();
		A.Click(1, X + 3, Y + 1);
		Check(A.Got.size() == 1 && A.Do() == "sea:speed" && A.Got[0]["speed"].Str("") == "flank", "a second one where the order went: full speed");
		A.Clear();
		A.ClickCard(1);
		A.ClickCard(2, true);
		A.On(8800.0, 6600.0, X, Y);
		A.On(10900.0, 6900.0, X1, Y1);
		A.Drag(1, X, Y, X1, Y1);
		Check(A.Got.size() == 1 && A.Do() == "line" && std::abs(A.Got[0]["x0"].Num() - 8800.0) < 40 && std::abs(A.Got[0]["x1"].Num() - 10900.0) < 40 && A.UnitsOf() == Ids({ 1, 2 }), "a right drag: a line along it");
		A.Clear();
		A.Key("H");
		Check(A.Do() == "hold" && A.UnitsOf() == Ids({ 1, 2 }), "H: hold");
		A.Key("H");
		Check(A.Got.size() == 1, "H again sends nothing");
		A.Clear();
		A.Key("G");
		Check(A.Do() == "sea:speed" && A.Got[0]["speed"].Str("") == "flank", "G: full speed");
		A.Key("G");
		Check(A.Got.size() == 2 && A.Got[1]["speed"].Str("") == "cruise", "G again: back to cruising");
		A.Clear();
		A.Hull(11, X, Y);
		A.S.D.Move(X, Y);
		A.Key("F");
		Check(Engaged(11, { 1, 2, 4, 3, 5 }), "F: the whole fleet's main effort on the enemy under the pointer");
		A.Clear();
		A.S.D.Leave();
		A.Key("Esc");
		A.Key("Esc");
		A.Key("Esc");
		A.Key("F");
		Check(A.Got.empty() && Says(A.Frame(), "MAIN EFFORT: click the enemy"), "F with no enemy in mind asks for one");
		A.Hull(12, X, Y);
		A.Click(0, X, Y);
		Check(Engaged(12, { 1, 2, 4, 3, 5 }), "and the next click on one gives it");
		A.Clear();
		{
			// Seen from low over the sea his own ships stand before the enemy's: her name and masts hide the hull behind.
			Table C;
			C.Key("Space");
			bool bHidden = false;
			for (double Up = 6400.0; Up < 8600.0 && !bHidden; Up += 100.0)
			{
				C.M.Of(3).X = 10000.0 + 700.0 * (Up - 2800.0) / 6000.0;
				C.M.Of(3).Y = Up;
				C.S.D.Leave();
				C.Give();
				C.Rest(1.0);
				C.Hull(12, X, Y);
				bHidden = Names(C.S.D, "Cruiser 1", X, Y);
			}
			Check(bHidden, "his cruiser stands before the enemy's");
			C.Key("K");
			Check(C.Got.empty() && Says(C.Frame(), "STRIKE: click the enemy"), "K there asks which enemy");
			C.Click(0, X, Y);
			Check(C.Do() == "ability" && C.Got[0]["target"].Int() == 12, "and the click goes past his own ship to the enemy behind her");
			C.S.D.Leave();
			C.Key("Esc");
			C.Key("Esc");
			C.Rest(1.0);
			C.Clear();
			C.Click(0, X, Y);
			C.Key("H");
			Check(C.Do() == "hold" && C.UnitsOf() == Ids{ 3 }, "while a click with nothing to name still picks his own");
		}
		A.Hull(11, X, Y);
		A.S.D.Move(X, Y);
		A.Key("K");
		Check(A.Do() == "ability" && A.Got[0]["key"].Str("") == "strike" && A.Got[0]["target"].Int() == 11 && A.UnitsOf() == Ids{ 4 }, "K: the carrier's strike");
		A.M.Of(4).Strike = "{\"ready\":false,\"in\":170}";
		A.Give();
		A.Clear();
		A.Key("K");
		Check(A.Got.empty() && Says(A.Frame(), "in about 3 minutes"), "K again: she goes on at the same enemy as soon as she may, so nothing is sent, and the desk says when");
		A.Hull(12, X, Y);
		A.S.D.Move(X, Y);
		A.Key("K");
		Check(A.Do() == "attack" && A.UnitsOf() == Ids{ 4 } && A.Got[0]["target"].Int() == 12 && Says(A.Frame(), "in about 3 minutes"), "at another while her aircraft are armed: she strikes it when they are ready");
		A.Clear();
		A.ClickCard(3);
		A.Key("R");
		Check(A.Do() == "withdraw" && A.UnitsOf() == Ids{ 3 }, "R: those in hand break off");
		A.Clear();
		A.ClickCard(1);
		double Bx = 0.0, By = 0.0;
		Check(A.Button("hold", Bx, By) && A.Button("breakoff", Bx, By) && A.Button("full", Bx, By) && A.Button("main", Bx, By) && A.Button("lock", Bx, By) && A.Button("ride", Bx, By), "with a ship in hand her orders stand as buttons");
		Check(A.ClickOn("hold") && A.Do() == "hold" && A.UnitsOf() == Ids{ 1 }, "and a click on one gives it");
		A.Key("Esc");
		Check(!A.Button("hold", Bx, By), "with none in hand they are gone");
		A.Clear();
		for (const char* K : { "H", "R", "G" }) A.Key(K);
		A.On(9000.0, 6800.0, X, Y);
		A.Click(1, X, Y);
		Check(A.Got.empty() && Says(A.Frame(), "Pick one of your ships first"), "orders with no ship in hand send nothing and say why");

		// Refused by the rules, in plain words.
		A.ClickCard(2);
		A.Hull(13, X, Y);
		A.S.D.Down(1, X, Y, false, false);
		A.S.D.Up(1, X, Y);
		const size_t Sent = A.S.D.TakeOrders().size();
		A.S.D.Answered(false);
		Check(Sent == 1 && Says(A.Frame(), "could not be carried out"), "an order the rules refuse is said so");
	}

	void EveryView()
	{
		std::printf("Orders in every view\n");
		Table A;
		A.Key("Space");
		A.Key("C");
		Check(A.S.D.Looking() == View::Film, "C: the film");
		A.Rest(4.0);
		Check(!Says(A.Frame(), "HAND TO THE STAFF") && Says(A.Frame(), "leave the film"), "at rest the film shows only the way back");
		A.S.D.Move(600.0, 500.0);
		A.Rest(0.5);
		double X = 0.0, Y = 0.0;
		Check(Says(A.Frame(), "HAND TO THE STAFF") && Says(A.Frame(), "YOUR SHIPS") && !Says(A.Frame(), "Battleship 2") && !A.Card(1, X, Y), "the pointer moved brings the desk back, but not the tray");
		A.S.D.Move(700.0, A.S.High() - 30.0);
		A.Rest(0.5);
		Check(!Says(A.Frame(), "YOUR SHIPS") && A.ClickCard(1) && A.S.D.InHand() == Ids{ 1 } && A.S.D.Looking() == View::Film, "at the picture's foot the tray comes, and picks as ever");
		Check(A.Button("hold", X, Y), "his orders with it");
		A.S.D.Move(700.0, 400.0);
		A.Rest(0.6);
		Check(!A.Button("hold", X, Y) && Says(A.Frame(), "YOUR SHIPS"), "and both go as he leaves it");
		A.Mark(11, false, X, Y);
		A.S.D.Press("pick:1");
		A.Click(1, X, Y);
		Check(A.Do() == "attack" && A.S.D.Looking() == View::Film, "an order by the plot, the film still running");
		A.Key("C");
		Check(A.S.D.Looking() == View::Fleet, "C goes back");
		A.Key("C");
		A.Key("Esc");
		Check(A.S.D.Looking() == View::Fleet, "Esc goes back too");
		A.S.D.Press("pick:3");
		A.Key("V");
		Check(A.S.D.Looking() == View::Ride && A.S.D.RideOn() == 3, "V rides with the ship in hand");
		A.Rest(3.5);
		A.S.D.Move(610.0, 500.0);
		A.Rest(0.5);
		A.Clear();
		A.Key("H");
		Check(A.Do() == "hold" && A.UnitsOf() == Ids{ 3 } && A.S.D.Looking() == View::Ride, "orders by key while he rides");
		A.M.Of(3).State = "gone";
		A.Give();
		Check(A.S.D.Looking() == View::Fleet && A.S.D.RideOn() == -1, "the ship he rode with lost: back to the fleet");
		A.S.D.Press("pick:1");
		A.Key("J");
		Check(A.S.D.Locked() == 1, "J follows the ship in hand");
		A.Key("J");
		Check(A.S.D.Locked() == -1, "J again lets go");
		A.Card(2, X, Y);
		A.Twice(X, Y);
		Check(A.S.D.Locked() == 2, "a double click on her card follows her");
		A.Key("Esc");
		Check(A.S.D.Locked() == -1 && !A.S.D.InHand().empty(), "Esc lets go of the ship followed first, and keeps those in hand");
		A.S.D.Press("lock");
		A.S.D.LetGo();
		Check(A.S.D.Locked() == -1, "the scene can let go of her");
		int On = -2;
		A.Key("I");
		Check(A.S.D.TakeLow(On) && On == 2 && !A.S.D.TakeLow(On), "I asks once for the look from her deck");
		A.Key("O");
		Check(Says(A.Frame(), "wheel") || Says(A.Frame(), "Esc") || A.S.D.Wheel(A.S.Wide() * 0.5, A.S.High() * 0.5, 2.0), "O: the plot, large, and the wheel zooms it");
		Check(A.S.D.Wheel(A.S.Wide() * 0.5, A.S.High() * 0.5, 2.0) && !A.S.D.Wheel(20.0, 300.0, 2.0), "the wheel off the plot is the camera's");
		A.Key("O");
		Check(!A.S.D.Wheel(A.S.Wide() * 0.5, A.S.High() * 0.5, 2.0), "O closes it");
		{
			// A battleship in every place of the plot in turn: her name never lies on its measure, its north or its head.
			Table C;
			C.Key("Space");
			C.ClickCard(1);
			C.Key("O");
			C.Rest(0.5);
			C.S.D.Wheel(C.S.Wide() * 0.3, C.S.High() * 0.75, 3.0);
			C.Rest(0.5);
			const int Was = Failed;
			for (double Y0 = 1500.0; Y0 <= 9000.0; Y0 += 50.0)
				for (double X0 = 5000.0; X0 <= 13000.0; X0 += 350.0)
				{
					C.M.Of(1).X = X0;
					C.M.Of(1).Y = Y0;
					C.Give(0.0);
				}
			Check(Failed == Was, "a ship's name on the large plot stays off its measure, its north and its head");
		}
		A.Key("M");
		Check(Says(A.Frame(), "PLOT"), "M folds the small plot");
		A.Key("M");
		Check(!Says(A.Frame(), "PLOT"), "M opens it");
		A.Lx = -1.0;
		A.Click(0, A.S.Wide() - 40.0, A.S.High() - 60.0);
		Check(A.Lx >= 0.0, "a click on the small plot looks there");
		A.Lx = -1.0;
		A.On(9000.0, 6800.0, X, Y);
		A.Twice(X, Y);
		Check(std::abs(A.Lx - 9000.0) < 40.0, "a double click on the sea looks there");
		bool bCamera = true;
		for (const char* K : { "W", "A", "S", "D", "Q", "E", "Up", "Down", "Left", "Right", "U" }) bCamera = bCamera && !A.Key(K) && !A.Key(K, true);
		Check(bCamera, "W A S D, the arrows, Q, E and U are the camera's");
		Check(!A.Key("H", false, true) && !A.Key("C", false, true) && !A.Key("Tab", false, true), "keys with Command or Control held are not the desk's (but the numbers)");
	}

	void Groups()
	{
		std::printf("Groups\n");
		Table A;
		A.Key("Space");
		{
			const std::vector<int> None;
			std::vector<int> Before, First;
			for (const char* Number : { "1", "2", "3", "4" })
			{
				A.Key(Number);
				if (std::string(Number) == "1") First = A.S.D.InHand();
				if (A.S.D.InHand() == Before) break;
				Before = A.S.D.InHand();
			}
			Check(First != None && Before != First, "each kind of ship is a group of its own from the start");
			A.Key("Esc");
		}
		A.ClickCard(1);
		A.ClickCard(3, true);
		A.Key("2", false, true);
		A.Key("Esc");
		const double Was = A.S.D.Pace();
		A.Rest(1.0);
		A.Key("2");
		Check(A.S.D.InHand() == Ids({ 1, 3 }) && A.S.D.Pace() == Was, "Command and a number ties those in hand, the number takes them, and it is not the pace");
		A.Lx = -1.0;
		A.Key("2");
		Check(std::abs(A.Lx - 8950.0) < 60.0, "twice glides to them");
		A.Key("7");
		Check(Says(A.Frame(), "Group 7 is empty"), "an empty group says so");
		A.M.Of(1).State = "gone";
		A.Give();
		A.Rest(1.0);
		A.Key("2");
		Check(A.S.D.InHand() == Ids{ 3 }, "a ship lost is out of her group");
	}

	/** A large fleet: a card for each kind of ship, and those of one kind when he takes it up. */
	void LargeFleet()
	{
		std::printf("A large fleet\n");
		const auto Cards = [](const Sheet& P, const std::string& Head) { int N = 0; for (const auto& Q : P.Spots) N += P.Book->Text(Q.Name).compare(0, Head.size(), Head) == 0; return N; };
		const auto Fill = [](Table& A, int Bb, int Cv, int Ca, int Dd)
		{
			std::erase_if(A.M.Ships, [](const Ship& S) { return S.bHis; });
			int Id = 100;
			const auto Add = [&](const char* Cls, const char* Name, int N, double Y0, int Each)
			{
				for (int I = 0; I < N; ++I)
				{
					A.M.Ships.push_back({ Id++, true, Cls, std::string(Name) + " " + std::to_string(I + 1), 10000.0 + (I - N / 2.0) * 420.0, Y0 });
					A.M.Ships.back().Ships = A.M.Ships.back().Ships0 = Each;
				}
			};
			Add("bb", "Battleship", Bb, 5000, 1);
			Add("cv", "Carrier", Cv, 3900, 1);
			Add("ca", "Cruiser", Ca, 5700, 1);
			Add("dd", "Destroyers", Dd, 6100, 4);
			A.S.D.Begin(Read(A.M.Opened()));
			A.S.Give(Read(A.M.Text()));
			A.Rest(0.3);
			A.S.D.Press("begin");
		};
		Table A;
		Fill(A, 6, 1, 5, 6);
		double X = 0.0, Y = 0.0, X1 = 0.0, Y1 = 0.0;
		Check(Cards(A.Frame(), "group:") == 4 && !A.Card(100, X, Y), "eighteen pieces: four cards, one for each kind");
		Check(Says(A.Frame(), "24 destroyers") && Says(A.Frame(), "all unhurt"), "how many there are, and that none is hurt");
		A.M.Of(103).Str = 0.62;
		A.M.Of(101).State = "gone";
		A.Give();
		// (a ship leaves the line at half her strength: at 0.62 she has a quarter of her hull)
		Check(Says(A.Frame(), "5 battleships") && Says(A.Frame(), "worst hit: 24% left"), "how many are left, and the worst hull");
		A.Button("group:0", X, Y);
		A.S.D.Move(X, Y);
		Check(Says(A.Frame(), "Your battleships: 5 of 6 left, the worst hull 24%"), "in words under the pointer");
		A.Click(0, X, Y);
		Check(A.S.D.InHand() == Ids({ 100, 102, 103, 104, 105 }) && A.Card(103, X1, Y1), "a click takes them all in hand and brings out their own cards");
		Check(Cards(A.Frame(), "group:") == 4, "the other kinds keep their cards");
		A.Button("group:0", X1, Y1);
		Check(X == X1 && Y == Y1, "and she keeps her place under his pointer");
		A.Rest(1.0);
		Check(A.ClickCard(103) && A.S.D.InHand() == Ids{ 103 } && A.Card(104, X1, Y1), "one of them by her card: the rest of the cards stay");
		A.ClickOn("group:0");
		A.Rest(1.0);
		A.ClickOn("group:0");
		Check(A.S.D.InHand().size() == 5 && !A.Card(103, X1, Y1), "a second click puts the cards away, the ships still in hand");
		A.Rest(1.0);
		A.Key("1");
		Check(A.S.D.InHand().size() == 5 && A.Card(103, X1, Y1), "their number does the same as a click");
		A.Key("4");
		Check(A.S.D.InHand().size() == 6 && A.Card(112, X1, Y1) && !A.Card(103, X1, Y1), "another number, another kind");
		A.S.D.Leave();
		A.Key("Esc");
		A.Frame();
		Check(!A.Card(112, X1, Y1) && A.S.D.InHand().empty(), "nobody in hand: the cards go in by themselves");
		A.ClickOn("group:0");
		A.Rest(1.0);
		A.ClickOn("group:2", 0, true);
		Check(A.S.D.InHand().size() == 10, "Shift and a click adds a kind");
		A.Rest(1.0);
		A.Lx = -1.0;
		A.Button("group:2", X, Y);
		A.Click(0, X, Y);
		A.Twice(X, Y);
		Check(A.Lx >= 0.0 && A.Card(107, X1, Y1), "a quick second click goes to them, and the cards stay out");
		A.Rest(1.0);
		A.Key("Tab");
		Check(A.S.D.InHand().size() == 1 && A.Card(A.S.D.InHand().front(), X1, Y1), "Tab shows whom it took");
		for (int Id = 100; Id < 106; ++Id) A.M.Of(Id).State = "gone";
		A.Give();
		Check(Says(A.Frame(), "none left") && !A.Button("group:0", X, Y), "a kind that is gone says so, and is nothing to click");
		// One tied into a group of his own: the kind has no number then, and she shows hers.
		A.Key("4");
		A.Rest(1.0);
		A.ClickCard(112);
		A.Key("7", false, true);
		A.Key("Esc");
		A.ClickOn("group:3");
		int Sevens = 0;
		const Sheet& Page = A.Frame();
		for (const Item& I : Page.Items) Sevens += I.What == Shape::Words && I.Size == 8 && Page.WordOf(I) == "7";
		Check(Sevens == 1, "a ship he has tied otherwise shows her own number");

		Table Few;
		Fill(Few, 4, 1, 4, 5);
		Check(Cards(Few.Frame(), "group:") == 0 && Few.Card(100, X, Y) && !Few.S.D.Press("group:0"), "fourteen: a card for each, as ever");

		// Every window, every kind open, up to more of one kind than any tray has room for.
		bool bAll = true;
		for (const auto& Size : { std::pair<double, double>{ 1280, 720 }, { 1440, 900 }, { 1920, 1080 }, { 1024, 768 }, { 2560, 1664 } })
			for (const auto& Of : { std::array<int, 4>{ 6, 2, 8, 8 }, { 4, 0, 5, 9 }, { 2, 0, 0, 24 } })
			{
				Table W;
				W.S.Window(Size.first, Size.second);
				Fill(W, Of[0], Of[1], Of[2], Of[3]);
				W.S.Cam.Over(10000.0, 5400.0, 0.0, 2600.0, 520.0, 9.0);
				for (int K = 0; K < 4; ++K)
				{
					if (!Of[static_cast<size_t>(K)]) continue;
					W.Rest(0.8);
					bAll = bAll && W.ClickOn("group:" + std::to_string(K)) && W.S.D.InHand().size() == static_cast<size_t>(Of[static_cast<size_t>(K)]);
					const int First = 100 + (K > 0 ? Of[0] : 0) + (K > 1 ? Of[1] : 0) + (K > 2 ? Of[2] : 0), Last = First + Of[static_cast<size_t>(K)] - 1;
					bAll = bAll && W.Card(First, X, Y);
					for (int Turn = 0; Turn < 9 && !W.Card(Last, X, Y); ++Turn) W.ClickOn("tray:more");
					bAll = bAll && W.Card(Last, X, Y) && W.Button("hold", X, Y);
				}
			}
		Check(bAll, "at every size of window every ship of the kind can be reached");
	}

	void Pace()
	{
		std::printf("The pace\n");
		Table A;
		A.Key("Space");
		A.Key("Space");
		Check(A.S.D.Pace() == 0.0 && Says(A.Frame(), "PAUSED"), "Space holds it");
		A.Key("Space");
		Check(A.S.D.Pace() == 8.0, "Space goes on");
		A.Key("Minus");
		Check(A.S.D.Pace() == 4.0, "any pace key takes the rush in hand");
		A.Key("Minus");
		A.Key("Minus");
		A.Key("Minus");
		Check(A.S.D.Pace() == 1.0, "- down to \xC3\x97" "1 and no lower");
		A.Key("Plus");
		Check(A.S.D.Pace() == 2.0, "+ faster");
		Check(A.ClickOn("speed:4") && A.S.D.Pace() == 4.0, "a click on \xC3\x97" "4");
		A.Rest(6.0);
		A.M.bQuiet = false;
		A.Clear();
		A.Give();
		Check(A.S.D.Pace() == 1.0 && Says(A.Frame(), "IN RANGE") && std::count(A.Heard.begin(), A.Heard.end(), "bell") == 1, "in range: \xC3\x97" "1 by itself, said, with a bell");
		A.Key("Plus");
		A.M.Of(1).Str = 0.55;
		A.Give();
		Check(A.S.D.Pace() == 2.0 && Says(A.Frame(), "Your Battleship 1 is badly hit"), "a pace he chose in the last five seconds is left alone, the news said");
		A.Rest(6.0);
		A.M.Of(2).Str = 0.55;
		A.Give();
		Check(A.S.D.Pace() == 1.0, "later one of his big ships badly hit slows it to \xC3\x97" "1");
		A.Key("Plus");
		A.Rest(6.0);
		A.M.Of(2).Str = 0.54;
		A.Give();
		Check(A.S.D.Pace() == 2.0, "once for each ship");
		A.M.Broken = "\"def\"";
		for (const int Id : { 11, 12, 13 }) A.M.Of(Id).State = "routing";
		A.Give();
		Check(A.S.D.Pace() == 8.0 && Says(A.Frame(), "\xC3\x97" "8"), "the chase runs eight times as fast again");
		A.Key("Minus");
		Check(A.S.D.Pace() == 4.0, "and a pace key takes that in hand too");
	}

	/** N: the quiet water passed over on the plot, to the first gun or the next aircraft. */
	void TheSkip()
	{
		std::printf("Straight to the first gun\n");
		Table A(false);
		A.Key("N");
		Check(!A.S.D.Waiting() && A.S.D.Pace() == 8.0, "N on the opening card begins the battle; the dark comes first");
		A.Rest(0.4);
		Check(A.S.D.Pace() == 120.0 && Says(A.Frame(), "To the first shots"), "then the quiet goes by at a hundred and twenty");
		{
			const Sheet& P = A.S.D.Paint();
			Check(std::any_of(P.Items.begin(), P.Items.end(), [&P](const Item& I) { return I.What == Shape::Box && I.W > P.Wide - 1.0 && I.H > P.High - 1.0 && I.Fill.A > 0.9; }), "with the sea dark behind the plot");
		}
		Check(!A.S.D.TakeArrival(), "no arrival yet");
		A.M.bQuiet = false;
		A.Clear();
		A.Give();
		Check(A.S.D.Pace() == 1.0 && Says(A.Frame(), "IN RANGE") && std::count(A.Heard.begin(), A.Heard.end(), "bell") == 1, "in range: \xC3\x97" "1, said, with a bell");
		Check(A.S.D.TakeArrival() && !A.S.D.TakeArrival(), "the scene is told once to show him his fleet anew");
		A.Rest(0.8);
		{
			const Sheet& P = A.S.D.Paint();
			Check(std::none_of(P.Items.begin(), P.Items.end(), [&P](const Item& I) { return I.What == Shape::Box && I.W > P.Wide - 1.0 && I.H > P.High - 1.0; }), "and the dark is gone");
		}
		A.Key("N");
		Check(A.S.D.Pace() == 1.0 && Says(A.Frame(), "no quiet to pass over"), "once the guns fire there is nothing to pass over");

		Table B;
		B.Key("Space");
		Check(Says(B.Frame(), "press N to go there now") && B.ClickOn("nextmoment"), "the line under the bar says so, and is its button");
		B.Rest(0.4);
		B.Key("N");
		Check(B.S.D.Pace() == 8.0 && B.S.D.TakeArrival(), "N again stops there");
		B.Key("N");
		B.Rest(0.4);
		B.Key("Space");
		Check(B.S.D.Pace() == 0.0 && Says(B.Frame(), "PAUSED"), "Space holds the battle where it is");
		B.Key("N");
		B.Rest(0.4);
		Check(B.S.D.Pace() == 120.0, "and N goes on from there");
		B.Key("Esc");
		Check(B.S.D.Pace() == 8.0, "Esc ends it");
		B.S.D.TakeArrival();
		B.Key("C");
		B.Key("N");
		B.Rest(0.4);
		Check(B.S.D.Looking() == View::Fleet && B.S.D.Pace() == 120.0, "from the film");
		B.Key("N");
		Check(B.S.D.Looking() == View::Film && !B.S.D.TakeArrival(), "back to the film");
		B.Key("C");

		// Aircraft stop it; those he has seen he can pass over, and the next lot stops it again.
		const auto Raid = [&B](bool bOn) { for (auto& One : B.S.Ships) if (One.Piece == 1) One.bRaided = bOn; };
		B.Clear();
		B.Key("N");
		B.Rest(0.4);
		Raid(true);
		B.Frame();
		Check(B.S.D.Pace() == 1.0 && Says(B.Frame(), "AIRCRAFT OVER YOUR FLEET"), "aircraft over his fleet stop it, at the battle's own pace");
		B.Key("N");
		B.Rest(0.6);
		Check(B.S.D.Pace() == 120.0, "N passes those over");
		Raid(false);
		B.Rest(0.3);
		Raid(true);
		B.Frame();
		Check(B.S.D.Pace() == 1.0, "the next ones stop it again");
	}

	/** The row "seaopening": BEGIN opens on the film of the men running to their guns, and any key or click gives him the command. */
	/** The row "stepback": he only watches, and the desk steps aside (Battle/ScreenRest.h). */
	void HeSitsBack()
	{
		std::printf("He sits back and watches\n");
		const auto Things = [](Table& T) { return T.S.D.Paint().Items.size(); };
		const auto Begun = [](Table& T) { T.S.D.StepsAside(true); T.Key("Space"); T.S.D.Leave(); T.Frame(); T.Clear(); };
		{
			Table A;
			A.Key("Space");
			A.Rest(20.0);
			Check(A.S.D.Away() == 0.0 && Things(A) > 60 && A.S.D.Paint().Pointer != 3, "without the row the desk stands however long he watches");
		}
		{
			Table A;
			A.S.D.StepsAside(true);
			A.Rest(20.0);
			Check(A.S.D.Away() == 0.0, "the opening card waits for him");
		}
		Table A;
		Begun(A);
		const size_t Ever = Things(A);
		A.Rest(6.0);
		Check(A.S.D.Away() == 0.0 && Things(A) > Ever / 2, "after six seconds all of it is there");
		A.Rest(3.0);
		const Sheet& P = A.Frame();
		const auto Seen = std::count_if(P.Items.begin(), P.Items.end(), [](const Item& I) { return I.Fill.A > 0.004f || I.Edge.A > 0.004f; });
		Check(A.S.D.Away() == 1.0 && Seen < 12, "after nine it is away: " + std::to_string(Seen) + " things of " + std::to_string(Ever));
		Check(P.Pointer == 3, "the pointer with it");
		Check(Says(P, "MOVE THE MOUSE TO BRING YOUR SCREEN BACK") && Says(P, "press N to go there now."), "the way back stands at the foot, and the line N answers under the top edge");
		A.Rest(6.0);
		Check(!Says(A.Frame(), "MOVE THE MOUSE") && A.S.D.Away() == 1.0, "the way back is said for five seconds, once");
		// (a click where a ship of his lies: nothing picked, nothing ordered)
		double X = 0.0, Y = 0.0;
		A.Hull(1, X, Y);
		A.S.D.Down(0, X, Y, false, false);
		A.S.D.Up(0, X, Y);
		A.Rest(0.3);
		Check(A.S.D.InHand().empty() && A.S.D.Away() == 0.0 && Things(A) > Ever / 2 && A.S.D.Paint().Pointer != 3, "a click brings it back and does nothing else");
		A.Click(0, X, Y);
		Check(A.S.D.InHand() == std::vector<int>{ 1 }, "the next one picks her");
		A.Rest(9.5);
		Check(A.S.D.Away() == 1.0, "a ship in hand is no reason to stay");
		const size_t Orders = A.Got.size();
		A.S.D.Down(1, 600.0, 420.0, false, false);
		A.S.D.Up(1, 600.0, 420.0);
		A.Rest(0.3);
		Check(A.S.D.Away() == 0.0 && A.Got.size() == Orders, "a right click orders nothing while he sees nothing");
		A.Rest(9.5);
		A.S.D.Move(640.0, 400.0);
		A.Rest(0.3);
		Check(A.S.D.Away() == 0.0, "the pointer moved brings it back");
		A.Rest(9.5);
		A.S.D.Touched();
		A.Rest(0.3);
		Check(A.S.D.Away() == 0.0, "so does his hand on the camera");
		A.Rest(9.5);
		A.Key("H");
		A.Rest(0.3);
		Check(A.S.D.Away() == 0.0 && A.Got.size() > Orders, "and a key, which does its own work as ever");
		A.Key("Space");
		A.Rest(12.0);
		Check(A.S.D.Away() == 0.0, "a battle he has stopped keeps the desk");
		A.Key("Space");
		A.Rest(9.5);
		A.Key("L");
		A.Rest(12.0);
		Check(A.S.D.Away() == 0.0, "a question too");
		A.Key("Esc");
		A.Key("O");
		A.Rest(12.0);
		Check(A.S.D.Away() == 0.0, "and the large plot");
		A.Key("O");
		A.S.D.Leave();
		A.Rest(9.5);
		Check(A.S.D.Away() == 1.0, "that done, it goes again");
		{
			Table B(true, "att", true);
			Begun(B);
			B.Rest(9.5);
			B.M.Of(2).Fish = 48.0;
			B.Give();
			double Tx = 0.0, Ty = 0.0;
			Check(B.S.D.Away() == 1.0 && Says(B.Rest(0.5), "Torpedoes at your Battleship 2!") && !B.Button("speed:1", Tx, Ty), "torpedoes at his ships are cried all the same, and nothing else");
			B.Key("T");
			Check(B.Got.size() == 1 && B.Do() == "sea:evade", "and T answers at once");
		}
		{
			Table B(true, "att", false, true);
			Begun(B);
			B.Rest(9.5);
			Check(B.S.D.Away() == 1.0, "by night it goes while nobody is in sight");
			for (Ship& H : B.M.Ships) H.bUnseen = false;
			B.M.bSighted = true;
			B.Give();
			B.Rest(9.5);
			Check(B.S.D.Away() == 0.0, "an enemy made out while his guns are silent brings it back");
		}
	}

	void TheOpening()
	{
		std::printf("The opening, filmed\n");
		const auto Made = [](Table& T) { T.S.D.OpensOnFilm(true); T.Frame(); T.Clear(); };
		const auto Bare = [](Table& T) { const Sheet& P = T.S.D.Paint(); return P.Spots.empty() && std::count_if(P.Items.begin(), P.Items.end(), [](const Item& I) { return I.What == Shape::Words; }) == 2; }; // (its words, and their shadow)
		{
			Table A;
			Made(A);
			Check(A.S.D.Waiting() && !A.S.D.Opening() && A.S.D.Looking() == View::Fleet, "the opening card stands as ever");
			Check(A.Key("Space") && !A.S.D.Waiting() && A.S.D.Opening() && A.S.D.Looking() == View::Film && !A.S.D.TakeCommand() && !A.S.D.TakeArrival(), "Space begins, and the film has the picture");
			Check(A.S.D.Pace() == 8.0 && A.S.D.Hurries(), "the approach is run as ever (the scene strolls and makes it good)");
			A.Rest(0.3);
			Check(Bare(A) && Says(A.Frame(), "Any key: take command"), "the desk is gone but for one line");
			A.S.D.Move(700.0, 860.0);
			A.Rest(1.0);
			Check(A.S.D.Opening() && Bare(A), "a pointer moved brings nothing back, at the picture's foot neither");
			A.S.D.OpeningDone();
			Check(!A.S.D.Opening() && A.S.D.Looking() == View::Fleet && A.S.D.TakeArrival() && !A.S.D.TakeCommand() && !A.S.D.TakeArrival(), "it ends by itself: his fleet, as at any opening, told once");
			A.S.D.OpeningDone();
			Check(!A.S.D.TakeArrival(), "and not again");
			A.Rest(0.6);
			Check(!Bare(A) && !Says(A.Frame(), "Any key"), "his desk is back");
			A.Key("C");
			Check(A.S.D.Looking() == View::Film && !A.S.D.Opening(), "C is the ordinary film from then on");
			std::vector<std::string> Learnt = A.S.D.TakeLearnt();
			Check(Learnt.empty(), "nothing counts as learnt that he knew");
		}
		{
			Table A(false);
			Made(A);
			A.Key("Space");
			A.S.D.TakeLearnt();
			A.Rest(2.0);
			Check(A.S.D.TakeLearnt().empty(), "the film that comes by itself teaches him no key");
			A.Key("C");
			Check(A.S.D.Looking() == View::Film && !A.S.D.Opening() && !A.S.D.TakeCommand() && A.S.D.TakeLearnt() == std::vector<std::string>{ "film" }, "C keeps the film, as the ordinary one");
		}
		for (const char* K : { "Space", "Esc", "Enter" })
		{
			Table A;
			Made(A);
			A.ClickOn("begin");
			Check(A.S.D.Opening(), "a click on BEGIN opens on the film too");
			Check(A.S.D.Key(K, true, false, false, true) && A.S.D.Opening(), std::string(K) + " still held from before does not end it");
			Check(A.S.D.Key(K, true, false, false, false) && A.S.D.Opening(), "nor a second tap of it at once");
			A.Rest(0.6);
			Check(A.Key(K) && !A.S.D.Opening() && A.S.D.Looking() == View::Fleet && A.S.D.TakeCommand() && !A.S.D.TakeCommand() && !A.S.D.TakeArrival() && A.S.D.Pace() == 8.0, std::string(K) + " ends it and does nothing else: he stands over his fleet, the battle running");
		}
		{
			Table A;
			Made(A);
			A.Key("Space");
			Check(!A.S.D.Key("W", true, false, false, false) && !A.S.D.Opening() && A.S.D.TakeCommand(), "a key of the camera's ends it and is the camera's");
			Table B;
			Made(B);
			B.Key("Space");
			B.Key("1");
			Check(!B.S.D.Opening() && B.S.D.InHand() == Ids{ 1, 2 } && B.S.D.TakeCommand(), "a number ends it and picks his ships");
			Table C;
			Made(C);
			C.Key("Space");
			C.Key("V");
			Check(!C.S.D.Opening() && C.S.D.Looking() == View::Ride, "V ends it aboard a ship");
			Table D;
			Made(D);
			D.Key("Space");
			D.Rest(1.0);
			D.Key("N");
			D.Rest(0.4);
			Check(!D.S.D.Opening() && D.S.D.Looking() == View::Fleet && D.S.D.Pace() == 120.0, "N ends it and passes the quiet over");
			Table E;
			Made(E);
			E.Key("Space");
			Check(!E.S.D.Key("Tab", true, false, true, false) && E.S.D.Opening(), "a key with Command is the system's");
		}
		{
			Table A;
			Made(A);
			A.Key("Space");
			A.S.D.Double(0, 700.0, 400.0);
			A.S.D.Up(0, 700.0, 400.0);
			A.Frame();
			Check(A.S.D.Opening(), "the second half of a double click on BEGIN is not meant for the film");
			A.Rest(0.6);
			double X = 0.0, Y = 0.0;
			A.Hull(1, X, Y);
			A.Click(0, X, Y);
			Check(!A.S.D.Opening() && A.S.D.TakeCommand() && A.S.D.InHand().empty() && A.Got.empty(), "a click ends it, and is spent on that: no ship picked by a click into the film");
			A.Click(0, X, Y);
			Check(A.S.D.InHand() == Ids{ 1 }, "the next one picks her");
			Table B;
			Made(B);
			B.Key("2");
			const Ids Had = B.S.D.InHand();
			B.Key("Space");
			B.Rest(0.6);
			B.Hull(11, X, Y);
			B.Click(1, X, Y);
			Check(!B.S.D.Opening() && B.Got.empty() && !Had.empty() && B.S.D.InHand() == Had, "nor an order given; whom he had in hand he has still");
		}
		{
			Table A;
			Made(A);
			A.Key("N");
			Check(!A.S.D.Waiting() && !A.S.D.Opening() && A.S.D.Looking() == View::Fleet, "N on the card: straight to the first gun, no film");
			Table B;
			Made(B);
			B.Key("Space");
			B.Rest(1.0);
			B.M.bQuiet = false;
			B.Give();
			Check(!B.S.D.Opening() && B.S.D.Looking() == View::Fleet && B.S.D.TakeCommand(), "the first gun ends it");
			Table C;
			Made(C);
			for (auto& One : C.S.Ships) if (One.Piece == 1) One.bRaided = true;
			C.Frame();
			C.Key("Space");
			Check(!C.S.D.Opening() && C.S.D.Looking() == View::Fleet, "with aircraft over a fleet already there is none");
			Table D;
			Made(D);
			D.Key("Space");
			D.Rest(1.0);
			for (auto& One : D.S.Ships) if (One.Piece == 11) One.bRaided = true;
			D.Frame();
			Check(!D.S.D.Opening() && D.S.D.TakeCommand(), "and those that come end it");
			Table E;
			Made(E);
			E.Key("Space");
			E.Rest(SeaAdmiral::Desk::OpeningMost - 1.0);
			Check(E.S.D.Opening(), "it may take its time");
			E.Rest(1.5);
			Check(!E.S.D.Opening() && E.S.D.TakeCommand(), "but not for ever");
			Table F;
			F.Key("Space");
			Check(!F.S.D.Opening() && F.S.D.Looking() == View::Fleet, "with the row off BEGIN is what it was");
			Made(E);
			E.S.Open(Read(E.M.Opened()));
			Check(E.S.D.Waiting() && !E.S.D.Opening() && !E.S.D.TakeCommand(), "a new battle on the same desk is clean");
		}
	}

	void Asks()
	{
		std::printf("What is asked once\n");
		Table A;
		A.Key("Space");
		A.ClickCard(1);
		A.Key("L");
		Check(A.S.D.Pace() == 0.0 && Says(A.Frame(), "the sea is theirs") && Says(A.Frame(), "62%"), "L asks first, the battle held, with what it costs");
		A.S.D.Press("yes");
		A.Frame();
		Check(A.Got.empty(), "a key pressed as the card comes up does not answer it");
		A.Rest(0.6);
		Check(A.S.D.Key("Enter", true, false, false, false) && A.Got.empty() && Says(A.Frame(), "the sea is theirs"), "Enter does not answer");
		double X = 0.0, Y = 0.0;
		A.Hull(11, X, Y);
		A.Click(1, X, Y);
		A.Key("H");
		Check(A.Got.empty(), "nothing else is ordered under it");
		A.Key("N");
		Check(A.Got.empty() && A.S.D.Pace() == 8.0, "N: no, and the battle goes on");
		A.Key("L");
		A.Rest(0.6);
		A.Key("Esc");
		Check(A.Got.empty() && A.S.D.Pace() == 8.0 && A.S.D.InHand() == Ids{ 1 }, "Esc: no, and nothing else let go");
		A.ClickOn("allbreak");
		A.Rest(0.6);
		A.Key("Y");
		Check(A.Got.size() == 1 && A.Do() == "withdrawAll" && A.Got[0]["side"].Str("") == "att", "Y: the whole fleet breaks off");
		A.Clear();
		Check(A.ClickOn("staff") && Says(A.Frame(), "62%"), "HAND TO THE STAFF asks, with their chance");
		A.Rest(0.6);
		Check(A.ClickOn("yes") && A.Got.size() == 1 && A.Do() == "dice", "a click on yes hands it over");

		Table B(true, "def");
		B.Key("Space");
		B.Key("L");
		B.Rest(0.6);
		B.Key("Y");
		Check(B.Do() == "withdrawAll" && B.Got[0]["side"].Str("") == "def", "as the defender it is his own side that breaks off");

		Table C;
		C.Key("Space");
		C.M.bQuiet = false;
		C.M.Broken = "\"def\"";
		for (const int Id : { 11, 12, 13 }) C.M.Of(Id).State = "routing";
		C.Give();
		C.ClickCard(1);
		C.Key("H");
		Check(C.Got.empty() && Says(C.Frame(), "Let them go?"), "in the chase an order that lets them go is asked first");
		C.Rest(0.6);
		C.Key("Y");
		Check(C.Do() == "hold", "and then given");
		C.Clear();
		C.On(9400.0, 3600.0, X, Y);
		C.Click(1, X, Y);
		Check(C.Got.empty() && Says(C.Frame(), "Let them go?"), "steering home as well");
		C.Rest(0.6);
		C.Key("Esc");
		C.Hull(11, X, Y);
		C.Click(1, X, Y);
		Check(C.Do() == "attack", "going after them is not");
	}

	void Pursuit()
	{
		std::printf("Their fleet breaks off: pursue, or end the battle\n");
		const auto Break = [](Table& A)
		{
			A.Key("Space");
			A.M.bQuiet = false;
			A.M.Broken = "\"def\"";
			for (const int Id : { 11, 12, 13 }) A.M.Of(Id).State = "routing";
			A.M.Of(11).Str = 0.3;
			A.M.Events = "[{\"t\":2,\"what\":\"broken\",\"side\":\"def\"}]";
			A.Give();
			A.M.Events = "[]";
		};
		{
			Table A;
			Break(A);
			Check(Says(A.Frame(), "THEIR FLEET BREAKS OFF") && A.S.D.Pace() == 1.0 && !A.S.D.AsksChase(0.0), "the moment itself first, at the pace he watched it");
			A.Rest(2.6);
			Check(A.S.D.AsksChase(0.0) && A.S.D.Pace() == 0.0 && Says(A.Frame(), "THE GERMAN FLEET BREAKS OFF") && Says(A.Frame(), "CHASE THEM") && Says(A.Frame(), "END THE BATTLE"), "then he is asked, the battle held");
			Check(Says(A.Frame(), "badly hit"), "with what there is to win by it");
			A.Rest(0.6);
			A.Key("Y");
			A.Key("N");
			A.Key("Space");
			Check(A.S.D.AsksChase(0.0) && A.Got.empty(), "the keys of the other questions do not answer it");
			A.Key("P");
			Check(!A.S.D.AsksChase(0.0) && A.Got.empty() && A.S.D.Pace() == 2.0 && Says(A.Frame(), "THE CHASE"), "P: after them, at twice the pace, no order needed");
			A.Rest(8.0);
			A.Give();
			Check(!A.S.D.AsksChase(0.0), "asked once only");
			A.Key("L");
			A.Rest(0.6);
			Check(Says(A.Frame(), "Let them go?"), "and L ends it later all the same");
		}
		{
			Table A;
			Break(A);
			A.Rest(3.2);
			A.Key("L");
			Check(A.Got.size() == 1 && A.Do() == "withdrawAll" && A.Got[0]["side"].Str("") == "att", "L: it ends here, the sea his");
		}
		{
			Table A;
			Break(A);
			A.Key("C");
			A.Rest(3.2);
			Check(Says(A.Frame(), "CHASE THEM") && A.ClickOn("no") && !A.S.D.AsksChase(0.0), "asked over the film too, and a click answers");
		}
		{
			Table A;
			A.Key("Space");
			A.M.bQuiet = false;
			A.M.Broken = "\"att\"";
			A.M.Events = "[{\"t\":2,\"what\":\"broken\",\"side\":\"att\"}]";
			A.Give();
			A.Rest(4.0);
			Check(!A.S.D.AsksChase(0.0), "his own fleet broken: nothing to ask");
			Check(A.S.D.Pace() == 8.0 && A.S.D.Chases() && !A.S.D.Hurries(), "the way home is run through (the film strolls there too, and makes it good)");
			Check(Says(A.Frame(), "YOUR FLEET IS BREAKING OFF") && Says(A.Frame(), "Press N to go there now") && A.ClickOn("nextmoment"), "or passed over: the line under the bar says so, and is its button");
			A.Rest(0.4);
			Check(A.S.D.Pace() == 120.0 && Says(A.Frame(), "To the end of the battle"), "N: straight to its end, under the dark");
			for (auto& One : A.S.Ships) One.bRaided = true;
			A.M.Events = "[]";
			A.Clear();
			A.Give();
			A.Rest(0.4);
			Check(A.S.D.Pace() == 120.0, "aircraft do not stop it any more, nor the guns");
			A.Key("N");
			Check(A.S.D.Pace() == 8.0, "N again does");
			A.Key("N");
			A.Rest(0.4);
			A.M.Over = "{\"winner\":\"def\"}";
			A.Give();
			Check(A.S.D.Pace() == 0.0 && !A.S.D.Chases(), "over: it stands");
		}
		{
			Table A;
			Break(A);
			A.Key("N");
			Check(A.S.D.Pace() == 1.0, "N does nothing before he is asked");
			A.Rest(3.2);
			A.Key("N");
			Check(A.S.D.Pace() == 0.0 && A.S.D.AsksChase(0.0), "nor while he is");
			A.Key("P");
			A.Rest(0.5);
			Check(A.S.D.Pace() == 2.0 && !A.S.D.Chases() && Says(A.Frame(), "Press N to go to the end"), "the chase is his, at twice the pace");
			A.Key("N");
			A.Rest(0.4);
			Check(A.S.D.Pace() == 120.0, "and N passes over the rest of it");
			A.Key("Esc");
			Check(A.S.D.Pace() == 2.0, "Esc goes back to it, at the pace it had");
		}
		{
			Table A;
			Break(A);
			A.M.Over = "{\"winner\":\"att\"}";
			A.Give();
			A.Rest(4.0);
			Check(!A.S.D.AsksChase(0.0), "nor once the battle is over");
		}
	}

	void News()
	{
		std::printf("What he is told\n");
		Table A;
		A.Key("Space");
		A.M.bQuiet = false;
		A.Give();
		A.M.Of(13).State = "gone";
		A.M.Events = "[{\"t\":2,\"what\":\"sea:sunk\",\"unit\":13,\"side\":\"def\",\"x\":11600,\"y\":8600,\"extra\":{\"cls\":\"dd\"}}]";
		A.Give();
		const Sheet* P = &A.Frame();
		int Lines = 0;
		for (const auto& B : P->Spots) Lines += P->Book->Text(B.Name).compare(0, 5, "news:") == 0;
		Check(Lines >= 1 && Lines <= 3, "a ship lost is a dispatch he can click");
		A.Lx = -1.0;
		Check(A.ClickOn("news:0") && std::abs(A.Lx - 11600.0) < 1.0, "a click on it looks there");
		std::string Many = "[";
		const char* const Kinds[] = { "sea:sunk", "sea:burning", "wavering", "sea:torpedoHit", "sea:strike" };
		for (int I = 0; I < 60; ++I)
			Many += (I ? "," : "") + std::string("{\"t\":3,\"what\":\"") + Kinds[I % 5] + "\",\"unit\":" + std::to_string(I % 2 ? I % 5 + 1 : 11 + I % 3) + ",\"side\":\"" + (I % 2 ? "att" : "def") + "\",\"x\":9000,\"y\":9000,\"extra\":{\"cls\":\"dd\"}}";
		A.M.Events = Many + "]";
		A.Give();
		A.M.Events = "[]";
		{
			int Most = 0, New = 0;
			double Last = -99.0, Closest = 99.0;
			std::string Was = NewsOn(A.Frame()).front();
			for (int I = 0; I < 400; ++I)
			{
				const std::vector<std::string> On = NewsOn(A.Frame(0.05));
				Most = std::max(Most, static_cast<int>(On.size()));
				if (On.empty() || On.front() == Was) continue;
				Was = On.front();
				if (Last > 0.0) Closest = std::min(Closest, I * 0.05 - Last);
				Last = I * 0.05;
				++New;
			}
			Check(Most <= 3 && New >= 2 && Closest > 4.9, "sixty things at once: three lines at most, a new one every five seconds and no sooner");
		}
		A.M.T += 1.0;
		char Z[256];
		std::snprintf(Z, sizeof Z, "[{\"id\":900,\"kind\":\"torpedo\",\"unit\":12,\"side\":\"def\",\"at\":%.1f,\"until\":%.1f,\"x\":9300,\"y\":5600,\"extra\":{}}]", A.M.T, A.M.T + 90.0);
		A.M.Zones = Z;
		A.Give();
		bool bCried = false;
		for (int I = 0; I < 80 && !bCried; ++I) bCried = Says(A.Give(), "Torpedoes at your Battleship 1!");
		Check(bCried, "torpedoes running at his ships are cried out");
		struct From { double X, Y; const char* Said; };
		for (const From& S : { From{ 9300.0, 9000.0, "From ahead." }, From{ 6000.0, 5200.0, "From her left." }, From{ 12500.0, 5200.0, "From her right." }, From{ 9300.0, 1000.0, "From behind." } })
		{
			Table C;
			C.Key("Space");
			C.M.Of(12).X = S.X;
			C.M.Of(12).Y = S.Y;
			std::snprintf(Z, sizeof Z, "[{\"id\":900,\"kind\":\"torpedo\",\"unit\":12,\"side\":\"def\",\"at\":%.1f,\"until\":%.1f,\"x\":9300,\"y\":5000,\"extra\":{}}]", C.M.T, C.M.T + 90.0);
			C.M.Zones = Z;
			C.Give();
			Check(Says(C.Rest(0.5), std::string("Torpedoes at your Battleship 1! ") + S.Said), std::string("which side of her they come from, in plain words: ") + S.Said);
		}
	}

	/** What a commander would be told from the first gun on, the weightiest first and each thing once. */
	void FirstMinute()
	{
		std::printf("The first minute of gunfire\n");
		Table A;
		A.Key("Space");
		std::vector<std::string> All;
		const auto Watch = [&](double Seconds)
		{
			for (double Done = 0.0; Done < Seconds; Done += 0.1)
			{
				const std::vector<std::string> On = NewsOn(A.Frame(0.1));
				if (!On.empty() && (All.empty() || All.back() != On.front())) All.push_back(On.front());
			}
		};
		const auto Told = [&All](const std::string& Words) { return std::count(All.begin(), All.end(), Words) == 1; };
		A.M.Of(11).Str = 0.99; // (a bomb's work, long before the guns)
		A.Give();
		Watch(3.0);
		Check(All.empty(), "nothing to tell before the guns");
		A.M.bQuiet = false;
		A.M.Events = "[{\"t\":2,\"what\":\"contact\",\"side\":\"att\",\"unit\":3}]";
		A.Give();
		A.M.Events = "[]";
		A.M.Of(1).Foe = 11;
		A.Give();
		Watch(6.0);
		Check(All.size() == 2 && All[0] == "The first salvos! The fleets are in range." && All[1] == "Your battleships open fire.", "the first salvos, then the battleships' own");
		A.M.Of(12).Str = 0.96;
		A.M.Of(3).Str = 0.95;
		A.Give();
		Watch(12.0);
		Check(Told("First hit! Your guns strike enemy Cruiser 1.") && Told("First hit on you: your Cruiser 1 is struck."), "the first hit on each side");
		A.M.Of(12).Str = 0.93;
		A.M.Of(1).Str = 0.96;
		A.Give();
		Watch(12.0);
		Check(All.size() == 4, "and only the first");
		A.M.Of(3).Str = 0.86;   // (a cruiser under three quarters)
		A.M.Of(11).Str = 0.74;  // (a battleship under half)
		A.M.Of(13).Str = 0.80;  // (destroyers: no word of their hulls)
		A.Give();
		Watch(0.5);
		Check(All.back() == "Enemy Battleship 1 is badly damaged: hull 48%.", "the weightiest first");
		Watch(12.0);
		Check(All.size() == 6 && All.back() == "Your Cruiser 1 is damaged: hull 72%.", "then the lesser; nothing of destroyers");
		A.M.Of(3).Str = 0.80;
		A.Give();
		Watch(12.0);
		Check(All.size() == 6, "each quarter once");
		A.M.Of(2).Str = 0.86;
		A.Give();
		A.M.Of(4).Str = 0.86;
		A.Give();
		A.M.Of(4).Str = 0.61;
		A.Give();
		Watch(12.0);
		Check(All.size() == 8 && All.back() == "Your Carrier 1 is nearly finished: hull 22%.", "two quarters in a breath: only the last is said");
		// The ship he named, knocked out by the one he sent at her.
		A.ClickCard(1);
		double X = 0.0, Y = 0.0;
		A.Hull(11, X, Y);
		A.Click(1, X, Y);
		A.M.Of(11).Str = 0.6;
		A.M.Events = "[{\"t\":9,\"what\":\"sea:burning\",\"unit\":11,\"side\":\"def\",\"x\":9500,\"y\":9000,\"extra\":{\"cls\":\"bb\"}}]";
		A.M.Of(11).State = "gone";
		A.M.Of(1).Order.clear();
		A.Give();
		A.M.Events = "[]";
		Watch(12.0);
		Check(All.size() == 9 && All.back() == "Your Battleship 1 knocked out enemy Battleship 1: she is burning and out of the fight!", "his own ship's work is said to be hers");
		Table B;
		B.Key("Space");
		B.M.bQuiet = false;
		B.Hull(11, X, Y);
		B.S.D.Move(X, Y);
		B.Key("F");
		B.M.Of(11).State = "gone";
		for (Ship& S : B.M.Ships) S.Order.clear();
		B.M.Events = "[{\"t\":2,\"what\":\"sea:sunk\",\"unit\":11,\"side\":\"def\",\"x\":9500,\"y\":9000,\"extra\":{\"cls\":\"bb\"}}]";
		B.Give();
		B.M.Events = "[]";
		Check(Says(B.Rest(6.0), "Your fleet sank enemy Battleship 1!"), "and his whole fleet's to be its own");
		if (std::getenv("SEA_ADMIRAL_NEWS")) for (const std::string& L : All) std::printf("    %s\n", L.c_str());
		// (a strike of three carriers is one line)
		Table C;
		C.Key("Space");
		C.M.Events = "[{\"t\":1,\"what\":\"ability\",\"side\":\"def\",\"extra\":{\"key\":\"strike\",\"target\":1}},{\"t\":1,\"what\":\"ability\",\"side\":\"def\",\"extra\":{\"key\":\"strike\",\"target\":2}},"
			"{\"t\":1,\"what\":\"ability\",\"side\":\"def\",\"extra\":{\"key\":\"strike\",\"target\":4}}]";
		C.Give();
		C.M.Events = "[]";
		Check(Says(C.Rest(0.3), "Enemy bombers in the air: they are after your Battleship 1 and 2 more ships."), "three carriers' aircraft together: one line");
		// (a second strike at the same ship is told as one)
		C.Rest(20.0);
		C.M.Events = "[{\"t\":30,\"what\":\"sea:strike\",\"unit\":1,\"side\":\"def\"}]";
		C.Give();
		C.M.Events = "[]";
		C.Rest(20.0);
		C.M.Events = "[{\"t\":60,\"what\":\"sea:strike\",\"unit\":1,\"side\":\"def\"}]";
		C.Give();
		C.M.Events = "[]";
		Check(Says(C.Rest(6.0), "Enemy bombers attack your Battleship 1 again."), "a second strike comes \"again\", not in the same words");
	}

	/** Whose ship every line speaks of, both fleets having a Battleship 1, a Cruiser 1 and Destroyers 1 (Whose, above, holds
	 * every page of every test to it; here each thing that can be said is said once). */
	void WhoseShip()
	{
		std::printf("Whose ship\n");
		Table A;
		A.Key("Space");
		A.M.bQuiet = false;
		A.Give();
		const auto Told = [&A](const std::string& What, int Unit, const char* Side, const std::string& Extra, const std::string& Words)
		{
			char E[400];
			std::snprintf(E, sizeof E, "[{\"t\":%.1f,\"what\":\"%s\",\"unit\":%d,\"side\":\"%s\",\"x\":9000,\"y\":9000,\"extra\":{%s}}]", A.M.T + 1.0, What.c_str(), Unit, Side, Extra.c_str());
			A.M.Events = E;
			A.Give();
			A.M.Events = "[]";
			// (what is weightier may be told first)
			bool bSaid = false;
			for (int I = 0; I < 160 && !bSaid; ++I) bSaid = Says(A.Frame(0.1), Words);
			Check(bSaid, Words);
			A.Rest(12.0);
		};
		Told("sea:sunk", 11, "def", "\"cls\":\"bb\"", "Enemy Battleship 1 is sunk!");
		Told("sea:sunk", 2, "att", "\"cls\":\"bb\"", "Your Battleship 2 is sunk.");
		Told("sea:burning", 12, "def", "\"cls\":\"ca\"", "Enemy Cruiser 1 is burning and out of the fight.");
		Told("sea:burning", 3, "att", "\"cls\":\"ca\"", "Your Cruiser 1 is burning and out of the fight.");
		Told("sea:sunk", 13, "def", "\"cls\":\"dd\"", "Enemy destroyer sunk!");
		Told("sea:sunk", 5, "att", "\"cls\":\"dd\"", "You have lost a destroyer.");
		Told("sea:torpedoHit", 11, "def", "", "Your torpedoes hit enemy Battleship 1!");
		Told("sea:torpedoHit", 1, "att", "", "Torpedo hit on your Battleship 1!");
		Told("sea:torpedo", 5, "att", "\"target\":11", "Your Destroyers 1 fire torpedoes at enemy Battleship 1.");
		Told("sea:strike", 1, "def", "\"landed\":5,\"flown\":6", "Enemy bombers attack your Battleship 1.");
		Told("sea:strike", 12, "att", "\"landed\":5,\"flown\":6", "Your bombers attack enemy Cruiser 1.");
		Told("ability", 4, "att", "\"key\":\"strike\",\"target\":11,\"count\":40", "40 bombers fly off to strike enemy Battleship 1.");
		Told("ability", 11, "def", "\"key\":\"strike\",\"target\":4", "they are after your Carrier 1.");
		Told("wavering", 5, "att", "", "Your Destroyers 1 are wavering.");
		Told("routing", 3, "att", "", "Your Cruiser 1 has had enough and breaks off.");
		Told("sea:comb", 1, "att", "", "Your Battleship 1 turns away from the torpedoes.");
		double X = 0.0, Y = 0.0;
		A.ClickCard(1);
		A.Hull(11, X, Y);
		A.Click(1, X, Y);
		Check(Says(A.Frame(), "Your Battleship 1") && Says(A.Frame(), "engaging enemy Battleship 1"), "the ship in hand and what she is told, each with its side");
		A.S.D.Leave();
		A.Key("J");
		Check(Says(A.Frame(), "Following your Battleship 1"), "the ship the view follows");
		A.Key("J");
		A.Key("Esc");
		A.S.D.Move(X, Y);
		Check(Says(A.Frame(), "Enemy Battleship 1  \xC2\xB7  hull"), "and an enemy under the pointer");
	}

	/** Ships his campaign knows by name: whose and what she is stand before it in the news, the name alone on her card, her tag
	 * and the short lines; and it is cut to no card's edge at any size of tray. */
	void ShipsByName()
	{
		std::printf("Ships by name\n");
		Table A;
		for (Ship& S : A.M.Ships)
			if (S.Id == 1) { S.Name = "Rodney"; S.Named = "battleship"; }
			else if (S.Id == 2) { S.Name = "Hood"; S.Named = "battlecruiser"; }
			else if (S.Id == 4) { S.Name = "Ark Royal"; S.Named = "carrier"; }
			else if (S.Id == 11) { S.Name = "Oktyabrskaya Revolyutsiya"; S.Named = "battleship"; }
		A.S.Open(Read(A.M.Opened()));
		A.Rest(0.6);
		A.Key("Space");
		A.M.bQuiet = false;
		A.Give();
		const auto Told = [&A](const std::string& What, int Unit, const char* Side, const std::string& Extra, const std::string& Words)
		{
			char E[400];
			std::snprintf(E, sizeof E, "[{\"t\":%.1f,\"what\":\"%s\",\"unit\":%d,\"side\":\"%s\",\"x\":9000,\"y\":9000,\"extra\":{%s}}]", A.M.T + 1.0, What.c_str(), Unit, Side, Extra.c_str());
			A.M.Events = E;
			A.Give();
			A.M.Events = "[]";
			bool bSaid = false;
			for (int I = 0; I < 160 && !bSaid; ++I) bSaid = Says(A.Frame(0.1), Words);
			Check(bSaid, Words);
			A.Rest(12.0);
		};
		Told("sea:torpedoHit", 11, "def", "", "Your torpedoes hit enemy battleship Oktyabrskaya Revolyutsiya!");
		Told("sea:torpedoHit", 2, "att", "", "Torpedo hit on your battlecruiser Hood!");
		Told("ability", 4, "att", "\"key\":\"strike\",\"target\":11,\"count\":40", "40 bombers fly off to strike enemy battleship Oktyabrskaya Revolyutsiya.");
		double X = 0.0, Y = 0.0;
		A.ClickCard(1);
		A.Hull(11, X, Y);
		A.Click(1, X, Y);
		Check(Says(A.Frame(), "Your battleship Rodney") && !Says(A.Frame(), "engaging enemy"), "the ship in hand is his by name, and the enemy she engages needs no more than hers");
		A.Key("Esc");
		A.S.D.Move(X, Y);
		Check(Says(A.Frame(), "Enemy battleship Oktyabrskaya Revolyutsiya  \xC2\xB7  hull"), "an enemy under the pointer, by name and what she is");
		Told("sea:sunk", 11, "def", "\"cls\":\"bb\"", "Your battleship Rodney sank enemy battleship Oktyabrskaya Revolyutsiya!");
		Told("sea:sunk", 2, "att", "\"cls\":\"bb\"", "Your battlecruiser Hood is sunk.");
	}

	/** The page as one line of numbers and words, to hold two of them against each other. */
	std::string Written(const Sheet& P)
	{
		std::string All;
		for (const Item& I : P.Items)
		{
			char B[200];
			std::snprintf(B, sizeof B, "%d %d %.1f %.1f %.1f %.1f %06x %.2f %d ", static_cast<int>(I.What), static_cast<int>(I.Layer), I.X, I.Y, I.W, I.H, I.Fill.Rgb, I.Fill.A, I.Count);
			All += B + (I.Word >= 0 ? P.WordOf(I) : std::string()) + "\n";
		}
		for (const auto& S : P.Spots) All += P.Book->Text(S.Name) + "\n";
		return All;
	}

	/** BROADSIDE (B) and the dodge (T), against a stand-in for the rules' answers (Made::Obey). */
	/** Guns that stay out once hit: her card says how many of her turrets are left, and the pointer says it in words. */
	void SilencedTurrets()
	{
		std::printf("Turrets that are out\n");
		double X = 0.0, Y = 0.0;
		Table A(true, "att", true);
		A.Key("Space");
		A.M.bQuiet = false;
		A.Give();
		const std::string Whole = Written(A.Frame());
		A.M.Of(1).Turrets = 4;
		A.Give(0.0);
		Check(Written(A.Frame()) == Whole, "a ship with all her turrets says nothing of them");
		const auto Point = [&](int Out) {
			A.M.Of(1).Out = Out;
			A.Give(0.1);
			CardOf(A.S.D, A.S.Wide(), A.S.High(), A.M.Of(1).Name, X, Y);
			A.Frame();
			return Written(A.Frame());
		};
		const std::string One = Point(1), Three = Point(3), All = Point(4);
		Check(One.find("3 of 4 gun turrets left") != std::string::npos, "one of four out: three of four are left, at the pointer");
		Check(Three.find("1 of 4 gun turrets left") != std::string::npos, "three out: one is left");
		Check(All.find("no gun turret left") != std::string::npos && All.find("guns can fire") == std::string::npos, "all out: none is left, and nothing is said of guns that could fire");
		A.M.Of(1).State = "gone";
		Check(Point(4).find("gun turret") == std::string::npos, "nor of a ship that is lost");
	}

	void ColoredMisses()
	{
		std::printf("The color of her misses\n");
		Table A(true, "att", true);
		A.Key("Space");
		A.M.bQuiet = false;
		A.S.Dyes[1] = { "red" };
		A.S.Dyes[2] = { "green", "blue" };
		A.Give();
		A.ClickCard(1);
		Check(Says(A.Frame(), "HER MISSES SPLASH RED"), "the one ship in hand: which water is hers");
		A.ClickCard(2);
		Check(Says(A.Frame(), "THEIR MISSES' COLORS") && !Says(A.Frame(), "SPLASH RED"), "two ships in one piece: both colors, no word for either");
		A.ClickCard(1, true);
		Check(!Says(A.Frame(), "MISSES"), "two pieces in hand: nothing of it");
		A.ClickCard(3);
		Check(!Says(A.Frame(), "MISSES"), "a ship with white water: nothing of it");
		A.S.Dyes.clear();
		A.Give();
		A.ClickCard(1);
		Check(!Says(A.Frame(), "MISSES"), "and none where nobody's shells are dyed");
	}

	void AdmiralsOrders()
	{
		std::printf("Broadside and the dodge\n");
		double X = 0.0, Y = 0.0;
		{
			// Without the rules' word for them nothing of it is there, even if a view should speak of it.
			Table A, B;
			for (Table* One : { &A, &B })
			{
				One->Key("Space");
				One->M.bQuiet = false;
				One->M.bSays = One == &B;
				One->M.Of(1).Fish = 30.0;
				One->M.Of(1).Bears = 0.5;
				One->M.Of(2).Fish = 40.0;
				One->Give();
				One->ClickCard(1);
			}
			bool bSame = true, bNone = true;
			for (int I = 0; I < 40; ++I)
			{
				if (I == 10) bNone = !A.Key("B") && !A.Key("T") && !B.Key("B") && !B.Key("T") && !B.S.D.Press("broadside") && !B.S.D.Press("evade") && B.Got.empty();
				const std::string Page = Written(A.Give(0.1));
				bSame = bSame && Page == Written(B.Give(0.1));
			}
			Check(bNone, "without the rules' word for them B and T are nobody's keys, and send nothing");
			Check(bSame && !B.Button("broadside", X, Y) && !Says(B.Frame(), "GUNS") && !Says(B.Frame(), "Torpedoes at"), "and the page is the same, thing for thing");
		}
		Table A(true, "att", true);
		A.Key("Space");
		A.M.bQuiet = false;
		A.Give();
		Check(A.Key("B") && A.Got.size() == 1 && A.Do() == "sea:broadside" && A.UnitsOf() == Ids({ 1, 2, 3, 5 }) && Says(A.Frame(), "Your fleet turns side-on"), "B with nobody in hand turns his whole fleet but the carrier, destroyers too, and says so");
		for (const int Id : { 1, 2, 3, 5 }) A.M.Of(Id).Order.clear();
		A.Clear();
		A.Give();
		A.ClickCard(1);
		A.ClickCard(3, true);
		A.ClickCard(4, true);
		A.Key("B");
		Check(A.Got.size() == 1 && A.Do() == "sea:broadside" && A.UnitsOf() == Ids({ 1, 3 }), "B: the gun ships in hand turn side-on, the carrier not");
		A.Clear();
		A.Key("B");
		Check(A.Got.empty() && Says(A.Frame(), "every gun firing"), "B again sends nothing");
		A.ClickCard(1);
		Check(Says(A.Frame(), "side-on to the enemy"), "her order is said by her name");
		Check(A.ClickOn("hold") && A.Do() == "hold", "HOLD takes it back");
		A.Clear();
		Check(A.ClickOn("broadside") && A.Do() == "sea:broadside", "and the button gives it");
		A.ClickCard(4);
		A.Clear();
		Check(!A.Button("broadside", X, Y) && A.Key("B") && A.Got.empty() && Says(A.Frame(), "no big guns"), "a carrier alone has no such button");

		// How many of her guns can fire: of the one picked ship only.
		A.ClickCard(3);
		A.M.Of(3).Order.clear();
		for (const auto& [Share, Words] : { std::pair<double, const char*>{ 1.0, "ALL GUNS" }, { 0.8, "MOST GUNS" }, { 0.45, "FEW GUNS" } })
		{
			for (const int Id : { 1, 2, 3 }) A.M.Of(Id).Bears = Share;
			int N = 0;
			const Sheet& P = A.Give();
			for (const Item& I : P.Items) N += I.What == Shape::Words && P.WordOf(I) == Words;
			Check(N == 1, std::string(Words) + ", said once");
		}
		Check(Says(A.Frame(), "FEW GUNS : turn her side-on (B)") || Says(A.Frame(), "FEW GUNS"), "and what to do about it");
		A.Key("B");
		A.S.D.Leave();
		Check(Says(A.Frame(), "FEW GUNS") && !Says(A.Frame(), "turn her side-on"), "told so already: not said again");
		A.Card(3, X, Y);
		A.S.D.Move(X, Y);
		Check(Says(A.Frame(), "few guns can fire"), "under the pointer too");
		A.ClickCard(1, true);
		Check(!Says(A.Frame(), "FEW GUNS"), "with several in hand nothing of guns");
		A.S.D.Leave();
		A.Key("Esc");

		// Torpedoes.
		A.Clear();
		Check(A.Key("T") && A.Got.empty() && Says(A.Frame(), "No torpedoes are running at your ships"), "T with no torpedoes about says so");
		A.M.Of(2).Fish = 48.0;
		A.M.Of(5).Fish = 61.0;
		A.Give();
		Check(Says(A.Frame(), "Torpedoes at your Battleship 2 and one more ship!") && A.Button("evade", X, Y) && !Says(A.Frame(), "From her"), "the warning names her, and offers T");
		A.Clear();
		A.Key("T");
		Check(A.Got.size() == 1 && A.Do() == "sea:evade" && A.UnitsOf() == Ids({ 2, 5 }), "T with nobody in hand: every ship with torpedoes at her");
		A.Give();
		Check(Says(A.Frame(), "Torpedoes at your Battleship 2 and one more ship! They are turning away") && !A.Button("evade", X, Y), "turning: it says so, and offers nothing more");
		A.Clear();
		A.Key("T");
		Check(A.Got.empty() && Says(A.Frame(), "turning away already"), "T again sends nothing");
		A.M.Of(2).Fish = A.M.Of(5).Fish = -1.0;
		A.M.Of(2).bEvading = A.M.Of(5).bEvading = false;
		A.M.Events = "[{\"t\":300,\"what\":\"sea:torpedoMiss\",\"unit\":2,\"side\":\"def\",\"extra\":{\"turned\":true}}]";
		A.Give();
		A.M.Events = "[]";
		Check(!Says(A.Frame(), "Torpedoes at"), "past: the warning is gone");
		Check(Says(A.Rest(6.0), "Torpedoes missed your Battleship 2!"), "and the news say they missed");
		A.M.Of(1).Fish = 50.0;
		A.M.Of(3).Fish = 30.0;
		A.Give();
		A.Key("Esc");
		A.ClickCard(1);
		A.Clear();
		A.Key("T");
		Check(A.UnitsOf() == Ids{ 1 }, "with one of them in hand T is for her");
		A.Give();
		Check(Says(A.Frame(), "Torpedoes at your Cruiser 1!") && A.Button("evade", X, Y), "the warning goes on for the one that does nothing yet");
		A.Clear();
		A.Key("Esc");
		A.ClickCard(2);
		Check(A.ClickOn("evade") && A.UnitsOf() == Ids{ 3 }, "with a ship in hand that has none at her, the warning's button is for those that have");
		A.Give();
		// (a ship he ordered before she dodged goes back to it: the desk keeps her order as the rules do)
		A.M.Of(1).Order = "{\"kind\":\"attack\",\"target\":11}";
		A.Give();
		A.ClickCard(1);
		A.S.D.Leave();
		Check(Says(A.Frame(), "turning away from torpedoes"), "her order is shown again only when she is out of it");
		A.M.Of(1).Fish = A.M.Of(3).Fish = -1.0;
		A.M.Of(1).bEvading = A.M.Of(3).bEvading = false;
		A.Give();
		Check(Says(A.Frame(), "engaging enemy Battleship 1"), "and then it is");
		// Refused: said plainly, and it can be asked again.
		A.M.Of(1).Fish = 20.0;
		A.Give();
		A.S.D.Press("evade");
		A.S.D.TakeOrders();
		A.S.D.Answered(false);
		Check(Says(A.Frame(), "Too late to turn") && A.Button("evade", X, Y), "too late: said so");
		// The chase: a standing order could let them go.
		A.M.Broken = "\"def\"";
		for (const int Id : { 11, 12, 13 }) A.M.Of(Id).State = "routing";
		A.Give();
		A.Clear();
		A.Key("B");
		Check(A.Got.empty() && !A.Button("broadside", X, Y) && Says(A.Frame(), "running for home"), "in the chase there is no broadside to turn to");

		// The whole bar in every window, with everything it can hold.
		bool bAll = true;
		for (const auto& Size : { std::pair<double, double>{ 1280, 720 }, { 1440, 900 }, { 1920, 1080 }, { 1024, 768 }, { 2560, 1664 } })
		{
			Table W(true, "att", true);
			W.S.Window(Size.first, Size.second);
			W.Frame();
			W.Key("Space");
			W.M.bQuiet = false;
			W.M.Of(4).Bears = W.M.Of(1).Bears = 0.5;
			W.M.Of(1).Fish = 12.0;
			W.Give();
			for (const int Id : { 1, 4 })
			{
				W.S.D.Press("pick:" + std::to_string(Id));
				if (Id == 4) W.S.D.Down(0, 0, 0, false, false), W.S.D.Leave();
				W.S.D.Press("main");
				W.Frame();
				bAll = bAll && W.Button("breakoff", X, Y) && W.Button("full", X, Y) && W.Button("main", X, Y) && (Id == 4 || W.Button("broadside", X, Y));
			}
		}
		Check(bAll, "every fighting order stands in the bar at every size of window");
	}

	/** Where the rules have the admiral's orders three things are taught and no more, each as it matters: B, F and T. */
	void AdmiralsTips()
	{
		Table A(false, "att", true);
		const Sheet& Card = A.Rest(0.6);
		Check(Says(Card, "ORDERS") && Says(Card, "right-click an enemy") && Says(Card, "fight by themselves") && !Says(Card, "Drag a box"), "with the admiral's orders the card says how a ship is told anything, and no tip stands under it");
		const auto Tip = [&]() { for (const char* W : { "side-on to the enemy, so that", "is badly hurt. Press F", "Press T: the ships in danger", "Drag a box", "Space stops", "O opens", "C watches" }) if (Says(A.S.D.Paint(), W)) return std::string(W); return std::string(); };
		A.S.D.Press("begin");
		A.Rest(3.0);
		Check(Says(A.S.D.Paint(), "Press B: your fleet closes in and turns side-on as the guns come into range"), "from the first minute: B, for his whole fleet");
		A.Key("1");
		Check(Says(A.Frame(), "Press B: your ships close in and turn side-on"), "with them in hand only the key");
		{
			// (told so before the guns meet: they come on first, and the page says so)
			Table E(false, "att", true);
			E.S.D.Press("begin");
			E.Rest(1.0);
			E.Key("B");
			Check(E.Do() == "sea:broadside" && Says(E.Frame(), "Your fleet closes in and turns side-on as the guns come into range."), "B while he is far off: they close in first");
			E.Clear();
			E.Key("B");
			Check(E.Got.empty() && Says(E.Frame(), "They have that order already: they turn side-on as the guns come into range."), "and again sends nothing");
			E.ClickCard(1);
			Check(Says(E.Frame(), "closing in, then side-on"), "her order is said as it stands");
			// (destroyers alone: the order is worth nothing to them, and nobody is taught it)
			Table F(false, "att", true);
			for (const int Id : { 1, 2, 3 }) F.M.Of(Id).State = "routing";
			F.S.D.Press("begin");
			F.Give();
			F.Rest(3.0);
			Check(!Says(F.S.D.Paint(), "Press B"), "no battleship or cruiser of his left: no word of B");
		}
		// Torpedoes break in on it; the rest waits.
		A.M.bQuiet = false;
		A.M.Of(2).Fish = 40.0;
		A.M.Of(12).Str = 0.7;
		A.Give();
		A.Rest(0.5);
		Check(Tip() == "Press T: the ships in danger", "torpedoes running: T, at once");
		A.Key("T");
		A.M.Of(2).Fish = -1.0;
		A.M.Of(2).bEvading = false;
		A.Give();
		A.Rest(2.0);
		Check(Tip() == "is badly hurt. Press F" && Says(A.S.D.Paint(), "Enemy Cruiser 1 is badly hurt"), "learnt, and past: then the enemy that is badly hurt, by her name");
		A.Clear();
		// (he engaged another a while ago: F is for the one spoken of all the same)
		double X = 0.0, Y = 0.0;
		A.Hull(11, X, Y);
		A.Click(1, X, Y);
		A.S.D.Leave();
		A.Frame();
		A.Clear();
		A.Key("F");
		Check(A.Do() == "attack" && A.Got[0]["target"].Int() == 12 && A.S.D.EnemyInMind() == 12, "F there is for the ship the line names");
		A.Rest(5.0);
		Check(Tip() == "side-on to the enemy, so that", "B again, not learnt yet");
		A.Key("1");
		A.Key("B");
		A.Rest(5.0);
		Check(Tip().empty(), "all three learnt: nothing more is taught");
		std::vector<std::string> Got = A.S.D.TakeLearnt();
		int N = 0;
		for (const char* W : { "broadside", "focus", "dodge" }) N += static_cast<int>(std::count(Got.begin(), Got.end(), W));
		Check(N == 3, "and the desk says so, for his next battle");

		// Unheeded: half a minute, once more later, and then no more in this battle.
		Table C(false, "att", true);
		C.S.D.Press("begin");
		C.M.bQuiet = false;
		C.Give();
		int Times = 0;
		double Stood = 0.0;
		bool bWas = false;
		for (double S0 = 0.0; S0 < 240.0; S0 += 0.25)
		{
			const bool bIs = Says(C.Frame(0.25), "so that every gun can fire");
			Times += bIs && !bWas;
			Stood += bIs ? 0.25 : 0.0;
			bWas = bIs;
		}
		Check(Times == 2 && Stood < 63.0, "a tip he does not heed comes twice, half a minute each, and lets him be");
	}

	/** A night action: who is not made out is nowhere on the screen, Z holds and opens fire, X fires star shell. */
	void InTheDark()
	{
		std::printf("In the dark\n");
		{
			Table A(true, "att", true);
			A.S.D.Press("begin");
			A.Rest(0.5);
			A.Clear();
			Check(!A.S.D.Key("Z", true, false, false, false) && !A.S.D.Key("X", true, false, false, false) && !A.S.D.Press("holdfire") && !A.S.D.Press("star") && A.Rest(0.2).Items.size() > 0 && A.Got.empty() && !Says(A.Frame(), "HOLD FIRE"),
				"by day Z and X are nobody's, and nothing of the night stands on the screen");
		}
		Table A(false, "att", true, true);
		Check(Says(A.Rest(0.6), "NIGHT") && Says(A.S.D.Paint(), "A half moon, and your radar sees farther than their eyes") && Says(A.S.D.Paint(), "skip to the first sight of them"), "the card tells of the night, the moon and whose radar it is");
		A.Key("Space");
		A.Rest(1.0);
		double X = 0.0, Y = 0.0;
		const auto Nowhere = [&](int Id) { return !A.Tag(Id, X, Y) && !A.Mark(Id, false, X, Y); };
		Check(Says(A.Frame(), "Nobody in sight") && Nowhere(11) && Nowhere(12) && Nowhere(13), "nobody made out yet: no tag, no mark on the plot");
		A.Hull(11, X, Y);
		A.S.D.Move(X, Y);
		A.Frame();
		Check(A.S.D.EnemyInMind() != 11, "and the pointer on the dark where she is finds nobody");
		A.S.D.Leave();
		Check(A.S.D.Pace() == 8.0 && Says(A.Frame(), "In sight in about 4 minutes"), "the fleets close at eight times the pace");

		// Hold fire.
		A.M.Minutes = 3;
		A.Give();
		A.Rest(1.5);
		Check(Says(A.Frame(), "Press Z: your ships hold their fire"), "the first thing taught is to hold fire");
		A.Clear();
		Check(A.Key("Z") && A.Do() == "sea:holdFire" && A.Got[0]["on"].Truth() && A.UnitsOf() == Ids({ 1, 2, 3, 5 }) && Says(A.Frame(), "OPEN FIRE") && Says(A.Frame(), "Guns silent"), "Z: every ship with guns holds her fire");
		A.Rest(6.0);
		A.Clear();
		Check(!Says(A.Frame(), "Press Z") && A.Key("X") && A.Got.empty() && Says(A.Frame(), "star shell reaches 5.4 km"), "star shell is refused while nobody is near enough");
		std::vector<std::string> Got = A.S.D.TakeLearnt();
		Check(std::count(Got.begin(), Got.end(), "silence") == 1, "and the desk says that he knows it");

		// Made out: x8 ends, a bell, and he has the choice.
		A.Rest(3.0);
		A.M.bSighted = A.M.bInReach = true;
		A.M.Of(11).bUnseen = false;
		A.Clear();
		A.Give();
		Check(A.S.D.Pace() == 1.0 && Says(A.Frame(), "SHIPS IN THE DARK") && std::count(A.Heard.begin(), A.Heard.end(), "bell") == 1, "the first of them made out: \xC3\x97" "1, said, with a bell");
		A.Rest(3.0);
		Check(Says(A.Frame(), "ENEMY BATTLESHIP 1") && !Says(A.Frame(), "GERMAN FLEET") && A.Mark(11, false, X, Y) && Nowhere(12) && Says(A.Frame(), "Enemy at 3.4 km") && Says(A.Frame(), "No sign they have seen you"), "she alone has a tag and a mark, and the line says how near she is");
		A.Key("N");
		Check(A.S.D.Pace() == 1.0 && Says(A.Frame(), "no quiet to pass over"), "N passes nothing over any more");
		A.Rest(5.0);
		Check(!Says(A.Frame(), "open fire first"), "far off yet: nothing to teach");
		for (const int Id : { 11, 12, 13 }) A.M.Of(Id).Y -= 1700.0;
		A.Give();
		A.Rest(1.5);
		Check(Says(A.Frame(), "Press Z: open fire first!"), "near enough, and not seen: open fire");
		A.M.bHidden = false;
		A.Give();
		Check(Says(A.Frame(), "They have seen you") && Says(A.Frame(), "open fire before they do"), "or before they do, once they have seen him");
		// The one he marked goes out of sight.
		A.Hull(11, X, Y);
		A.Click(0, X, Y);
		Check(A.S.D.EnemyInMind() == 11, "marked with a click");
		A.S.D.Leave();
		A.M.Of(11).bUnseen = true;
		A.Give();
		Check(A.S.D.EnemyInMind() < 0 && Nowhere(11) && Says(A.Frame(), "Lost from sight"), "out of sight again: no mark, no tag, and the line says so");
		A.M.Of(11).bUnseen = false;
		A.Give();

		// Star shell, once for one word.
		A.Clear();
		Check(A.ClickOn("star") && A.Do() == "sea:star" && A.UnitsOf() == Ids({ 1, 2, 3, 5 }) && Says(A.Frame(), "in 8 seconds, and your guns open fire"), "STAR SHELL: by the button, and it says when it bursts");
		A.Give();
		A.Clear();
		A.Key("X");
		Check(A.Got.empty() && Says(A.Frame(), "ready in 90 seconds"), "the next one is not ready yet");
		A.Key("Z");
		Check(A.Do() == "sea:holdFire" && !A.Got[0]["on"].Truth() && Says(A.Frame(), "Open fire!"), "Z again: open fire");

		// Torpedoes from nobody in sight are not cried; a gun ends the line.
		A.Clear();
		A.M.Events = "[{\"t\":9,\"what\":\"sea:torpedo\",\"unit\":13,\"side\":\"def\",\"x\":9,\"y\":9,\"extra\":{\"target\":1,\"unseen\":true}}]";
		A.Give();
		Check(std::count(A.Heard.begin(), A.Heard.end(), "bell") == 0, "torpedoes launched by nobody in sight ring no bell");
		A.M.Events = "[]";
		A.M.bMet = true;
		A.M.bQuiet = false;
		A.Give();
		Check(Says(A.Frame(), "THE GUNS OPEN FIRE") && !Says(A.Frame(), "HOLD FIRE") && !Says(A.Frame(), "STAR SHELL"), "the first gun: said, and the night's line is gone");
		A.Clear();
		A.Key("Z");
		Check(A.Got.empty() && Says(A.Frame(), "nothing left to hide"), "and Z has nothing to do any more");
	}

	/** Nothing on the page says what whole battles against the rules have shown to be untrue. */
	void TrueAdvice()
	{
		std::printf("What the advice says\n");
		const auto All = [](const Sheet& P) { std::string S; for (const Item& I : P.Items) if (I.What == Shape::Words) S += P.WordOf(I) + " "; return S; };
		for (const bool bAdmiral : { false, true })
			for (const int Fleet : { 0, 1, 2 }) // (all kinds; no carrier; destroyers alone)
			{
				Table A(false, "att", bAdmiral);
				if (Fleet) std::erase_if(A.M.Ships, [&](const Ship& S) { return S.bHis && (std::string(S.Cls) == "cv" || (Fleet == 2 && std::string(S.Cls) != "dd")); });
				A.S.D.Begin(Read(A.M.Opened()));
				A.S.Last = Read(A.M.Text());
				const std::string Page = All(A.Rest(0.6));
				Check(Page.find("press K") == std::string::npos && Page.find("one ship at a time") == std::string::npos && Page.find("(F)") == std::string::npos, "the card promises nothing that does not work");
				Check((Page.find("turn your battleships and cruisers side-on") != std::string::npos) == (!bAdmiral && Fleet < 2) && (Page.find("aircraft out by themselves") != std::string::npos) == (!bAdmiral && Fleet == 0), "it says what does, for the fleet he has");
			}
		Table A;
		A.Key("Space");
		A.M.bQuiet = false;
		A.M.NearHis = 0.8;
		Check(Says(A.Give(), "NEAR BREAKING OFF. R may save a badly hit ship."), "near breaking off: what R can do, and no more");

		// The bar between the flags says what it is, and under the pointer how far along each fleet is.
		Table R0;
		R0.Key("Space");
		const auto OnRope = [&R0](const char* Words)
		{
			for (const auto& Q : R0.S.D.Paint().Spots)
				if (R0.S.D.Paint().Book->Text(Q.Name) == "rope") { R0.S.D.Move(Q.X + Q.W * 0.4, Q.Y + Q.H / 2); break; }
			return Says(R0.Frame(), Words);
		};
		Check(Says(R0.Frame(), "WHO BREAKS OFF FIRST") && OnRope("Nobody is hurt yet"), "the bar between the flags has its words");
		R0.M.bQuiet = false;
		R0.M.NearHis = 0.35;
		R0.M.NearTheirs = 0.6;
		R0.Give();
		Check(OnRope("your fleet 35% of the way, the German fleet 60%") && R0.S.D.Paint().Pointer == 0, "and under the pointer the two figures; it is nothing to press");
		R0.M.Broken = "\"def\"";
		R0.Give();
		R0.S.D.Press("no");
		Check(OnRope("the German fleet has broken off") || Says(R0.Frame(), "CHASE THEM"), "and who it was");
	}

	void Tips()
	{
		std::printf("The first battle's tips\n");
		Table A(false);
		std::vector<std::string> Got;
		const auto Learn = [&]() { for (const std::string& L : A.S.D.TakeLearnt()) Got.push_back(L); };
		double X = 0.0, Y = 0.0;
		Check(Says(A.Frame(), "Click one of your ships"), "one: pick");
		A.ClickCard(1);
		Check(!Says(A.Rest(2.0), "Click one of your ships") && Says(A.Frame(), "right-click an enemy"), "done, it is gone; two: engage");
		A.Hull(11, X, Y);
		A.Click(1, X, Y);
		A.Key("Space");
		Check(Says(A.Rest(2.0), "Space stops and starts"), "three: the pace, once it runs");
		A.Key("Space");
		A.Key("Space");
		A.M.bQuiet = false;
		A.Give();
		Check(Says(A.Rest(2.0), "O opens the plot"), "four: the plot, once the guns are in range");
		A.Key("O");
		A.Key("O");
		Check(Says(A.Rest(2.0), "C watches the battle"), "five: the film");
		Check(A.ClickOn("tip") && !Says(A.Rest(2.0), "C watches"), "a click puts a tip away for good");
		Learn();
		std::sort(Got.begin(), Got.end());
		Check(Got == std::vector<std::string>({ "engage", "film", "pace", "pick", "plot" }), "the desk says which he has learnt");
		Table B(false);
		B.S.D.Knows(Got);
		Check(!Says(B.Rest(2.0), "Click one of your ships"), "what he has learnt is never shown again");
		AdmiralsTips();
	}

	void Ending()
	{
		std::printf("The end\n");
		Table A;
		A.Key("Space");
		A.M.Over = "{\"winner\":\"att\"}";
		A.Give();
		Check(A.S.D.Over() && A.S.D.Pace() == 0.0, "the rules say it is over: the scene asks for the end");
		A.S.D.Ended(Read("{\"R\":1.4,\"level\":\"Close victory\",\"lines\":[\"The enemy broke off.\"],\"after\":{\"won\":true,\"level\":\"Close victory\",\"title\":\"Two squadrons\",\"kicker\":\"Practice action\",\"lines\":[\"The German fleet broke "
			"off.\",\"You lost 1 cruiser and the enemy 1 battleship.\"],\"mine\":{\"bb\":0,\"cv\":0,\"ca\":1,\"dd\":0},\"theirs\":{\"bb\":1,\"cv\":0,\"ca\":0,\"dd\":2},\"expected\":\"As the staff expected: they gave you about 62% to win it.\"}}"));
		const Sheet& P = A.Frame();
		Check(!A.S.D.Over() && Says(P, "A NARROW VICTORY") && Says(P, "As the staff expected") && Says(P, "CONTINUE"), "the card: who won, what it cost, what the staff expected");
		A.S.D.Key("Enter", true, false, false, false);
		Check(!A.S.D.Closed(), "a key pressed as it comes up does not close it");
		A.Rest(0.6);
		A.Key("H");
		A.Key("Space");
		Check(!A.S.D.Closed() && A.Got.empty(), "no other key closes it or gives an order");
		A.Key("Enter");
		Check(A.S.D.Closed(), "Enter closes it");
		Table B;
		B.S.D.Failed();
		Check(Says(B.Frame(), "THE BATTLE HAD TO STOP") && Says(B.Frame(), "CONTINUE"), "the rules failed: the card says so");
		B.Rest(0.6);
		Check(B.ClickOn("continue") && B.S.D.Closed(), "and CONTINUE still hands back");
		Table C;
		C.S.D.Ended(Read("{\"level\":\"Close defeat\",\"lines\":[\"The enemy holds the sea.\"]}"));
		Check(Says(C.Frame(), "CONTINUE"), "an answer with no `after` still makes a card");
		C.S.Open(Read(C.M.Opened()));
		C.Frame();
		Check(C.S.D.Waiting() && !C.S.D.Closed() && C.S.D.InHand().empty(), "a new battle on the same desk is clean");
	}

	/** NEXT TIME on the card of a battle he lost: one lesson, from what his ships did (Battle/SeaNextTime.h). */
	void NextTime()
	{
		std::printf("Next time\n");
		const char* const Lost = "{\"after\":{\"won\":false,\"level\":\"Close defeat\",\"lines\":[\"German ships hold the North Sea.\"],\"expected\":\"It could have gone either way: the staff gave you about 50%.\"}}";
		const char* const Won = "{\"after\":{\"won\":true,\"level\":\"Close victory\",\"lines\":[\"British ships hold the North Sea.\"],\"expected\":\"\"}}";
		const char* const Early = "Press B as the battle begins: your fleet closes in and turns side-on, so that every gun can fire.";
		// Two minutes of fight as his ships stand, half of them firing with this share of their guns; then the card's lesson, or "".
		const auto After = [&](Table& A, double Bears, const char* End = nullptr)
		{
			A.M.bQuiet = false;
			A.M.bMet = A.M.bNight;
			for (const int Id : { 1, 3 }) A.M.Of(Id).Bears = Bears;
			for (int I = 0; I < 120; ++I) A.Give();
			A.S.D.Ended(Read(End ? End : Lost));
			const Sheet& P = A.Rest(0.6);
			if (!Says(P, "NEXT TIME")) return std::string();
			std::string Out;
			bool bUnder = false;
			for (const Item& I : P.Items)
				if (I.What == Shape::Words)
				{
					const std::string W = P.WordOf(I);
					if (W == "CONTINUE") break;
					if (bUnder) Out += (Out.empty() ? "" : " ") + W;
					bUnder = bUnder || W == "NEXT TIME";
				}
			return Out;
		};
		const auto All = [](Table& A, const char* Order, std::initializer_list<int> Of = { 1, 2, 3, 5 }) { for (const int Id : Of) A.M.Of(Id).Order = Order; };
		const char* const Side = "{\"kind\":\"broadside\"}";
		const char* const Going = "{\"kind\":\"move\",\"x\":10000,\"y\":9000}";
		{ Table A(true, "att", true); Check(After(A, 0.89) == Early, "no order at all: B, as the battle begins"); }
		{ Table A(true, "att", true); Check(After(A, 0.89, Won).empty(), "won: nothing to teach"); }
		{ Table A(true, "def", true); All(A, Side); Check(After(A, 0.99).empty(), "the whole fleet turned side-on in time: he did what there was to do"); }
		{ Table A(true, "att", true); All(A, Side, { 1, 2, 3 }); Check(After(A, 0.97).find("Your big ships turned side-on without your destroyers. Press B with no ship picked") == 0, "the destroyers left out: B with nobody in hand"); }
		{ Table A(true, "att", true); All(A, Going); Check(After(A, 0.62).find("Your ships steamed straight at the enemy, so only your front guns could fire. Press B instead") == 0, "straight at them"); }
		{ Table A(true, "att", true); All(A, Going); Check(After(A, 0.92).find("You steered your ships by hand while the guns fired. Press B instead") == 0, "steered by hand"); }
		{ Table A(true, "att", true); A.Key("H"); All(A, "{\"kind\":\"hold\"}"); Check(After(A, 0.93).find("Your ships held their place and let them come. Press B instead of H") == 0, "held in place"); }
		{
			Table A(true, "att", true);
			std::erase_if(A.M.Ships, [](const Ship& H) { return H.bHis && std::string(H.Cls) == "bb"; });
			A.S.Open(Read(A.M.Opened()));
			All(A, "{\"kind\":\"hold\"}", { 3, 5 });
			A.M.bQuiet = false;
			for (int I = 0; I < 60; ++I) A.Give();
			A.S.D.Ended(Read(Lost));
			Check(!Says(A.Rest(0.6), "NEXT TIME"), "held in place without a battleship, where it does no harm: nothing");
		}
		{
			Table A(true, "att", true);
			A.M.bQuiet = false;
			for (int I = 0; I < 90; ++I) A.Give();
			All(A, Side);
			for (int I = 0; I < 30; ++I) A.Give();
			Check(After(A, 0.99).empty(), "B late, and most of the fight under it: nothing");
			Table B(true, "att", true);
			B.M.bQuiet = false;
			for (int I = 0; I < 200; ++I) B.Give();
			All(B, Side);
			Check(After(B, 0.95).find("You pressed B late, with the guns long firing.") == 0, "B late, after most of the fight: sooner");
		}
		{
			Table A(true, "att", true);
			All(A, "{\"kind\":\"leave\"}");
			Check(After(A, 0.4).empty(), "he broke off himself: nothing");
			Table B(true, "att", true);
			B.Key("Space");
			B.S.D.Press("staff");
			B.Rest(1.0);
			B.S.D.Press("yes");
			Check(After(B, 0.8).empty(), "he gave it to the staff: nothing");
		}
		{
			Table A(true, "att", true);
			std::string Hopeless = A.M.Opened();
			const size_t At = Hopeless.find("\"chance\":0.62");
			Hopeless.replace(At, 13, "\"chance\":0.03");
			A.S.Open(Read(Hopeless));
			Check(After(A, 0.89) == "They were far stronger than you. Press L before the guns meet: your whole fleet breaks off and comes home.", "no chance against them: break off in time");
		}
		{ Table A(true, "att", true, true); Check(After(A, 0.89).find("By night, press Z as the battle begins") == 0, "by night with the guns never silent: Z"); }
		{
			Table A(true, "att", true, true);
			A.Key("Z");
			A.Give();
			A.Give();
			Check(After(A, 0.89).empty(), "by night, silent till the guns met: nothing");
		}
		{ Table A; Check(After(A, 0.6).empty(), "without the admiral's orders there is no B to speak of"); }
		{
			Table A(true, "att", true);
			for (int I = 0; I < 3; ++I) A.Give();
			A.S.D.Ended(Read(Lost));
			Check(!Says(A.Rest(0.6), "NEXT TIME"), "the guns never met: nothing");
			A.S.D.Failed();
			Check(!Says(A.Frame(), "NEXT TIME"), "nor where the battle had to stop");
		}
	}

	void Numbers(const std::string& Path)
	{
		std::printf("The rules' own numbers\n");
		const Json J = ReadFile(Path);
		const char* const Cls[4] = { "bb", "cv", "ca", "dd" };
		bool bOk = true;
		for (int I = 0; I < 4; ++I)
		{
			const Json& C = J["classes"][Cls[I]];
			bOk = bOk && C["reach"].Num() == SeaAdmiral::Rule::Reach[I] && C["speed"].Num() == SeaAdmiral::Rule::Speed[I] && C["len"].Num() == SeaAdmiral::Rule::Long[I];
			if (!bOk) std::printf("  %s: reach %g speed %g len %g\n", Cls[I], C["reach"].Num(), C["speed"].Num(), C["len"].Num());
		}
		Check(bOk, "reach, speed and length of the four classes");
		const Json& G = J["speeds"];
		Check(G["slow"].Num() == SeaAdmiral::Rule::Gait[0] && G["cruise"].Num() == SeaAdmiral::Rule::Gait[1] && G["flank"].Num() == SeaAdmiral::Rule::Gait[2], "slow, cruising and full speed");
	}

	// ---- The recordings -------------------------------------------------------------------------------------------------------------------

	const double Windows[5][2] = { { 1280, 720 }, { 1440, 900 }, { 1728, 1117 }, { 2560, 1664 }, { 1920, 1080 } };

	/** The eye behind his fleet, looking at the enemy's. */
	void Behind(Scene& S, double Back, double High, double Down, double Turn = 0.0)
	{
		double M[2][3] = {};
		const Json& U = S.Last["units"];
		for (size_t I = 0; I < U.Count(); ++I)
		{
			if (U.At(I)["state"].Str("") == "gone" || U.At(I)["state"].Str("") == "withdrawn") continue;
			double(&A)[3] = M[U.At(I)["side"].Str("") == S.Last["me"].Str("att") ? 0 : 1];
			A[0] += U.At(I)["x"].Num();
			A[1] += U.At(I)["y"].Num();
			A[2] += 1.0;
		}
		for (auto& A : M) { A[0] /= std::max(1.0, A[2]); A[1] /= std::max(1.0, A[2]); }
		S.Cam.Over(M[0][0], M[0][1], std::atan2(M[1][0] - M[0][0], M[1][1] - M[0][1]) * 180.0 / M_PI + Turn, Back, High, Down);
	}

	void Tape(const std::string& Path)
	{
		const Json J = ReadFile(Path);
		const Json& Views = J["views"];
		size_t Shown = 0, Most = 0;
		for (int K = 0; K < 5; ++K)
		{
			Scene S;
			S.Window(Windows[K][0], Windows[K][1]);
			// (a recording has a field and views, no head)
			Json O;
			O.Kind = Json::Type::Object;
			O.Keys = { "field", "view" };
			O.Values = { J["field"], Views.At(0) };
			S.Open(O);
			S.D.Press("begin");
			const int His = Views.At(0)["me"].Str("") == "def" ? 1 : 0;
			Check(S.D.Side() == His, "his side read from " + Path.substr(Path.rfind('/') + 1));
			for (size_t I = 0; I < Views.Count(); I += 1 + static_cast<size_t>(K) % 2)
			{
				S.Give(Views.At(I));
				Behind(S, 700.0 + 40.0 * static_cast<double>(I % 60), 60.0 + 14.0 * static_cast<double>(I % 60), 3.0 + 0.2 * static_cast<double>(I % 60), static_cast<double>(I) * 3.0);
				if (I % 40 == 9) S.D.Key("Tab", true, false, false, false);
				if (I % 40 == 19) S.D.Press("plot");
				if (I % 40 == 29) S.D.Press("plot");
				if (I % 90 == 55) S.D.Press("film");
				if (I % 90 == 75) S.D.Press("back");
				S.D.Move(std::fmod(static_cast<double>(I) * 97.0, S.Wide()), std::fmod(static_cast<double>(I) * 61.0, S.High()));
				for (int F = 0; F < 2; ++F)
				{
					const Sheet& P = S.Look(0.3);
					Look(P, Path.substr(Path.rfind('/') + 1) + " " + std::to_string(static_cast<int>(Windows[K][0])) + " view " + std::to_string(I));
					++Shown;
					Most = std::max(Most, P.Items.size());
				}
				if (I % 5 == 0) AtRest(S, Path.substr(Path.rfind('/') + 1) + " " + std::to_string(static_cast<int>(Windows[K][0])) + " view " + std::to_string(I));
			}
			S.Give(Views.At(Views.Count() - 1));
			Check(S.D.Over(), "it ends as it did");
		}
		std::printf("  %zu pages, at most %zu things\n", Shown, Most);
	}

	// ---- An admiral who only clicks and presses keys --------------------------------------------------------------------------------------

	struct Hands
	{
		Scene& S;
		Rules& R;
		std::mt19937 Dice;
		long Frames = 0;
		std::map<std::string, int> Given;

		double Roll(double A, double B) { return std::uniform_real_distribution<double>(A, B)(Dice); }
		int Pick(int N) { return N < 1 ? 0 : std::uniform_int_distribution<int>(0, N - 1)(Dice); }

		const Sheet& Go(double Seconds = 0.1)
		{
			const Sheet* P = nullptr;
			for (double Done = 0.0; Done < Seconds || !P; Done += 0.1)
			{
				P = &S.Frame(R, 0.1);
				if (++Frames % 7 == 0) Look(*P, "play");
				if (Frames % 70 == 0) AtRest(S, "play");
			}
			for (const std::string& O : S.Log) ++Given[Read(O)["do"].Str("")];
			S.Log.clear();
			return *P;
		}
		std::vector<int> Of(bool bMine, const char* Cls = nullptr) const
		{
			std::vector<int> Out;
			const Json& U = S.Last["units"];
			for (size_t I = 0; I < U.Count(); ++I)
				if ((U.At(I)["side"].Str("") == S.Last["me"].Str("")) == bMine && (!Cls || U.At(I)["extra"]["cls"].Str("") == Cls) && (U.At(I)["state"].Str("") == "steady" || (!bMine && U.At(I)["state"].Str("") == "routing")))
					Out.push_back(U.At(I)["id"].Int());
			return Out;
		}
		bool Spot(int Id, double& X, double& Y) const
		{
			for (const SeaAdmiral::Stand& A : S.Ships)
				if (A.Piece == Id)
				{
					double U = 0.0, V = 0.0, D = 0.0;
					if (!A.bShown || !S.Cam.On(A.X, A.Y, 6.0, U, V, D) || U < 0.03 || U > 0.97 || V < 0.12 || V > 0.84) return false;
					X = U * S.Wide();
					Y = V * S.High();
					return true;
				}
			return false;
		}
		void Click(int B, double X, double Y, bool bShift = false)
		{
			S.D.Move(X, Y);
			Go();
			S.D.Down(B, X, Y, bShift, false);
			S.D.Up(B, X, Y);
			Go();
		}
		bool ClickOn(const std::string& Name, bool bShift = false)
		{
			const Sheet& P = S.D.Paint();
			for (const auto& B : P.Spots)
				if (P.Book->Text(B.Name) == Name && !B.bOff) { Click(0, B.X + B.W / 2, B.Y + B.H / 2, bShift); return true; }
			return false;
		}
		bool ClickCard(int Id, bool bShift = false)
		{
			double X = 0.0, Y = 0.0;
			const std::string Called = S.Last["sea"]["called"][std::to_string(Id).c_str()].Str("");
			if (!CardOf(S.D, S.Wide(), S.High(), Called, X, Y))
			{
				// (a crowded tray: the card of her kind first, which takes them all in hand; with Shift he would lose those he has)
				int Kind = 0;
				const Json& U = S.Last["units"];
				for (size_t I = 0; I < U.Count(); ++I)
					if (U.At(I)["id"].Int() == Id) { const std::string Cls = U.At(I)["extra"]["cls"].Str(""); Kind = Cls == "bb" ? 0 : Cls == "cv" ? 1 : Cls == "ca" ? 2 : 3; }
				Go(0.7);
				if (bShift || !ClickOn("group:" + std::to_string(Kind)) || !CardOf(S.D, S.Wide(), S.High(), Called, X, Y)) return false;
			}
			Click(0, X, Y, bShift);
			return true;
		}
		void Key(const char* K, bool bShift = false, bool bChord = false)
		{
			S.D.Key(K, true, bShift, bChord, false);
			S.D.Key(K, false, bShift, bChord, false);
			Go();
		}
	};

	/** What the rules hold for a piece now. */
	std::string Holds(const Scene& S, int Id) { return S.Last["sea"]["orders"][std::to_string(Id).c_str()]["kind"].Str("none"); }

	void Play(const char* Script, int Which, int Seed, bool bAttacker, bool bAdmiral, bool bNight)
	{
		std::printf("An admiral's battle: practice %d, seed %d, %s%s\n", Which, Seed, bAttacker ? "attacking" : "defending", bNight ? ", by night" : bAdmiral ? ", with broadside and the dodge" : "");
		Rules R(Script, Which, Seed, bAttacker, bAdmiral, bNight);
		Scene S;
		S.Window(Windows[Seed % 5][0], Windows[Seed % 5][1]);
		S.Open(R.Opened);
		Behind(S, 2300.0, 420.0, 8.0);
		Hands H{ S, R, std::mt19937(static_cast<unsigned>(Seed) * 31u + static_cast<unsigned>(Which)), 0, {} };
		H.Go(0.6);
		Check(S.D.Waiting(), "the card stands");
		H.Key("Space");
		int Shown = 0, Asked = 0, Lost = 0, Dodged = 0, Undodged = 0;
		double Stuck = 0.0, LastT = -1.0;
		long Turns = 0;
		if (const std::vector<int> Cv = H.Of(true, "cv"); !Cv.empty())
		{
			// The moment her aircraft are ready he sends them himself (the staff's own strike goes within the second).
			const auto Ready = [&]() { return S.Last["sea"]["strike"][std::to_string(Cv.front()).c_str()]["ready"].Truth(); };
			H.ClickCard(Cv.front());
			for (int I = 0; I < 4 && S.D.Pace() > 1.0; ++I) H.Key("Minus");
			for (int I = 0; I < 4000 && !Ready(); ++I) H.Go();
			double X = 0.0, Y = 0.0;
			bool bSaw = false;
			S.D.Key("K", true, false, false, false);
			for (const int E : H.Of(false))
				if (!bSaw && H.Spot(E, X, Y)) { bSaw = true; S.D.Move(X, Y); S.D.Down(0, X, Y, false, false); S.D.Up(0, X, Y); }
			H.Go();
			Check(!bSaw || H.Given["ability"] == 1, "the strike sent the moment her aircraft are ready, and taken by the rules");
			H.Key("Esc");
			H.Key("Plus");
		}
		// (one battle in four he breaks off from, one in four he hands over, the rest he fights out)
		const int Way = Seed % 4;
		while (!S.D.Closed() && ++Turns < 6000)
		{
			if ((Way == 1 || Way == 2) && S.T > 420.0 && S.Last["over"].IsNull() && S.D.Pace() > 0.0)
			{
				if (Way == 1) H.Key("L"); else H.ClickOn("staff");
				H.Go(0.6);
				if (!H.ClickOn("yes")) H.Key("Y");
			}
			if (S.Last["over"].IsNull() == false)
			{
				H.Go(0.6);
				if (!H.ClickOn("continue")) H.Key("Enter");
				continue;
			}
			if (S.D.AsksChase(0.6))
			{
				if (!H.ClickOn(H.Pick(3) ? "no" : "yes")) Fault("CHASE THEM and END THE BATTLE cannot be clicked");
				continue;
			}
			// (time must pass: nothing he does may leave the battle standing)
			if (S.T > LastT + 1e-6) { LastT = S.T; Stuck = 0.0; }
			else if (++Stuck > 60) { Fault("the battle stands still at " + std::to_string(S.T)); break; }
			if (S.D.Pace() <= 0.0) H.Key("Space");
			if (H.Pick(4) == 0) Behind(S, H.Roll(500, 2500), H.Roll(80, 700), H.Roll(3, 14), H.Roll(-40, 40));
			H.Go(H.Roll(0.3, 1.6));
			const std::vector<int> Us = H.Of(true), Them = H.Of(false);
			if (Us.empty() || Them.empty()) { H.Go(1.0); continue; }
			const auto AtOurs = [&]()
			{
				const Json& Fish = S.Last["sea"]["fish"];
				for (size_t I = 0; I < Fish.Count(); ++I)
					if (std::find(Us.begin(), Us.end(), std::atoi(Fish.Keys[I].c_str())) != Us.end()) return true;
				return false;
			};
			if (bAdmiral && AtOurs() && !S.Last["sea"]["broken"].IsString())
			{
				// Torpedoes at his ships: T, or the button, and the next view has every one of them turning.
				H.Key("Esc");
				if (H.Pick(2)) H.Key("T"); else H.ClickOn("evade");
				H.Go(0.3);
				if (S.Last["sea"]["broken"].IsString()) continue; // (a fleet broke off in that very second)
				const Json& Fish = S.Last["sea"]["fish"];
				for (size_t I = 0; I < Fish.Count(); ++I)
					if (Fish.Values[I]["in"].Num() < 80.0 && !Fish.Values[I]["evading"].Truth() && std::find(Us.begin(), Us.end(), std::atoi(Fish.Keys[I].c_str())) != Us.end()) ++Undodged;
				++Dodged;
			}
			if (const Json& Dark = S.Last["sea"]["night"]; bNight && !Dark["met"].Truth() && !S.Last["sea"]["broken"].IsString())
			{
				// By night: guns silent from the start, open once the enemy is near or has seen him, now and then with star shell.
				const bool bSilent = Dark["held"].Int() > 0, bNow = Dark["sighted"].Truth() && (Dark["near"].Num(9999.0) < 2300.0 || !Dark["hidden"].Truth());
				if (bSilent ? bNow : !bNow)
				{
					H.Key("Esc");
					if (bSilent && Dark["inReach"].Truth() && Dark["star"].Int() == 0 && H.Pick(3) == 0) H.Key("X");
					else if (H.Pick(2) || !H.ClickOn("holdfire")) H.Key("Z");
					H.Go(0.3);
				}
			}
			const int A = Us[static_cast<size_t>(H.Pick(static_cast<int>(Us.size())))], E = Them[static_cast<size_t>(H.Pick(static_cast<int>(Them.size())))];
			double X = 0.0, Y = 0.0;
			bool bHas = false;
			const bool bChase = S.Last["sea"]["broken"].IsString();
			switch (H.Pick(bAdmiral ? 16 : 13))
			{
			case 13: case 14: case 15:
				H.Key(std::to_string(1 + H.Pick(3)).c_str());
				if (H.Pick(2) == 0 || !H.ClickOn("broadside")) H.Key("B");
				break;
			case 0:
				bHas = H.Spot(A, X, Y);
				if (bHas) H.Click(0, X, Y);
				break;
			case 1:
				if (H.ClickCard(A) && !bChase)
				{
					const std::vector<int> Mine = S.D.InHand();
					if (Mine.empty()) break;
					const std::string Was = Holds(S, Mine.front());
					H.Key("H");
					H.Go(0.3);
					// (she may be lost, or break, in that very second; and so may a side: from then on there is a chase to order, and no hold)
					if (S.D.InHand() == Mine && !S.Last["sea"]["broken"].IsString()) { ++Asked; if (Holds(S, Mine.front()) == "hold") ++Shown; else if (Was != "hold") ++Lost; }
				}
				break;
			case 2:
				H.ClickCard(A);
				if (H.Spot(E, X, Y)) H.Click(1, X, Y);
				break;
			case 3:
				H.ClickCard(A);
				H.ClickCard(Us.front(), true);
				if (H.Spot(E, X, Y)) { H.Click(1, X, Y); H.Click(1, X, Y); }
				break;
			case 4:
				H.Key("Tab");
				X = H.Roll(0.1, 0.9) * S.Wide();
				Y = H.Roll(0.45, 0.8) * S.High();
				H.Click(1, X, Y);
				if (H.Pick(2)) H.Click(1, X, Y);
				break;
			case 5:
				S.D.Down(0, S.Wide() * 0.1, S.High() * 0.3, false, false);
				S.D.Move(S.Wide() * 0.9, S.High() * 0.8);
				H.Go();
				S.D.Up(0, S.Wide() * 0.9, S.High() * 0.8);
				S.D.Down(1, S.Wide() * 0.3, S.High() * 0.6, false, false);
				S.D.Move(S.Wide() * 0.7, S.High() * 0.55);
				H.Go();
				S.D.Up(1, S.Wide() * 0.7, S.High() * 0.55);
				H.Go();
				break;
			case 6:
				H.Key("O");
				H.ClickCard(A);
				H.Click(1, S.Wide() * H.Roll(0.2, 0.8), S.High() * H.Roll(0.2, 0.75));
				H.Key("O");
				break;
			case 7:
				H.Key(H.Pick(2) ? "G" : "Tab");
				H.Key("G");
				break;
			case 8:
				if (H.Spot(E, X, Y)) { S.D.Move(X, Y); H.Key("F"); }
				else { H.Key("F"); H.Key("Esc"); }
				break;
			case 9:
				if (!H.Of(true, "cv").empty())
				{
					H.ClickCard(H.Of(true, "cv").front());
					H.Key("K");
					// (none in mind: it asks for one, and he clicks it, or on the plot)
					if (H.Spot(E, X, Y)) H.Click(0, X, Y);
					else H.Key("Esc");
				}
				break;
			case 10:
				H.Key(H.Pick(2) ? "C" : "V");
				H.Go(H.Roll(0.5, 4.0));
				H.Key("Esc");
				break;
			case 11:
				if (S.T > 500.0 && H.Pick(3) == 0) { H.ClickCard(A); H.Key("R"); }
				else H.Key(H.Pick(2) ? "Minus" : "Plus");
				break;
			default:
				H.Key("L");
				H.Go(0.6);
				H.Key("N");
				if (H.ClickOn("staff")) { H.Go(0.6); H.Key("Esc"); }
				break;
			}
		}
		Check(S.D.Closed(), "he fought it to the end and closed the card");
		if (S.Refused) std::printf("  refused: %s\n", S.LastRefused.c_str());
		Check(S.Refused == 0, std::to_string(S.Orders) + " orders, none refused");
		if (bNight) Check(H.Given["sea:holdFire"] > 0, "he held his fire in the dark");
		if (bAdmiral) Check(H.Given["sea:broadside"] > 0 && (Dodged == 0 || H.Given["sea:evade"] > 0) && Undodged <= Dodged / 4, "broadsides given, and torpedoes dodged " + std::to_string(Dodged) + " times");
		Check(Lost == 0, "every hold he gave stood in the next view (" + std::to_string(Shown) + " of " + std::to_string(Asked) + ")");
		std::string All;
		for (const auto& G : H.Given) All += " " + G.first + " " + std::to_string(G.second);
		std::printf("  given:%s; %.0f battle seconds, %ld frames\n", All.c_str(), S.T, H.Frames);
	}

	/** A whole battle watched, the news written down: from the first gun on something is told, never more than a line in five real
	 * seconds (but that a fleet has broken off), and never the same line twice. He gives one order: his fleet at one enemy. */
	void Listen(const char* Script, int Which, int Seed, bool bAttacker, int Speed, bool bAdmiral, bool bNight)
	{
		std::printf("The news of a battle: practice %d, seed %d, %s, at \xC3\x97%d\n", Which, Seed, bAttacker ? "attacking" : "defending", Speed);
		Rules R(Script, Which, Seed, bAttacker, bAdmiral, bNight);
		Scene S;
		S.Window(1920.0, 1080.0);
		S.Open(R.Opened);
		Behind(S, 2300.0, 420.0, 8.0);
		S.D.Press("begin");
		std::vector<std::string> Shown;
		std::map<std::string, int> Times;
		double Now = 0.0, Last = -99.0, Contact = -1.0, Longest = 0.0, Quiet = 0.0;
		int Close = 0, Twice = 0, Most = 0;
		while (!S.D.Over() && S.Last["over"].IsNull() && Now < 1500.0)
		{
			const Sheet& P = S.Frame(R, 0.1);
			if (S.D.AsksChase(0.5)) break;
			if (S.D.Pace() > 0.0) Now += 0.1;
			if (Contact < 0.0 && S.Last["contact"].IsNumber())
			{
				Contact = Last = Now;
				for (int V = 1; V < Speed; V *= 2) S.D.Key("Plus", true, false, false, false);
				for (const char* Cls : { "bb", "ca", "dd" })
				{
					std::vector<int> Foe;
					const Json& U = S.Last["units"];
					for (size_t I = 0; I < U.Count(); ++I)
						if (U.At(I)["side"].Str("") != S.Last["me"].Str("") && U.At(I)["extra"]["cls"].Str("") == Cls) Foe.push_back(U.At(I)["id"].Int());
					if (Foe.empty()) continue;
					S.D.Press("main");
					S.D.Press("clear");
					break;
				}
			}
			const std::vector<std::string> On = NewsOn(P);
			Most = std::max(Most, static_cast<int>(On.size()));
			if (On.empty() || (!Shown.empty() && On.front() == Shown.back())) continue;
			const bool bBreak = On.front().find("had enough") != std::string::npos;
			if (Contact >= 0.0)
			{
				if (Now - Last < 4.85 && !bBreak && Shown.size() && Last > Contact) ++Close;
				if (S.Last["sea"]["broken"].IsNull()) { Longest = std::max(Longest, Now - Last); if (Now - Contact < 60.0) Quiet = std::max(Quiet, Now - Last); }
				Last = Now;
			}
			Shown.push_back(On.front());
			if (++Times[On.front()] > 1) { ++Twice; std::printf("    twice: %s\n", On.front().c_str()); }
			if (std::getenv("SEA_ADMIRAL_NEWS")) std::printf("    %6.1f s  %5.0f  %s\n", Contact < 0.0 ? -1.0 : Now - Contact, S.T, On.front().c_str());
		}
		std::printf("  %zu lines; the longest silence after the first gun %.0f real seconds (%.0f in the first minute)\n", Shown.size(), Longest, Quiet);
		Check(Close == 0, "never more than a line in five seconds");
		Check(Twice == 0, "nothing said twice");
		Check(Most <= 3, "three lines at most");
		Check(Quiet > 0.0 && Quiet < 22.0, "the first minute of gunfire is told");
	}

	// ---- Hands that do anything ------------------------------------------------------------------------------------------------------------

	const char* const Keys[] = { "Space", "Minus", "Plus", "Tab", "Esc", "Enter", "H", "R", "L", "G", "F", "K", "J", "V", "I", "O", "M", "C", "Y", "N", "P", "B", "T", "W", "A", "S", "D", "Q", "E", "U", "Up", "Left", "1", "2", "3", "9", "0", "", "Z", "X", "\xFF" };
	const char* const Buttons[] = { "begin", "pause", "speed:1", "speed:2", "speed:4", "speed:3", "slower", "faster", "hold", "breakoff", "allbreak", "broadside", "evade", "holdfire", "star", "full", "main", "strike", "engage", "lock", "film", "ride", "low", "back", "plot", "fold", "staff",
		"yes", "no", "clear", "next", "prev", "tip", "tray:more", "tray:less", "group:0", "group:2", "group:3", "group:9", "rope", "news:0", "news:7", "news:-1", "look:3", "pick:1", "pick:99999", "pick:", "pick:x", "continue", "", "speed:", "nonsense" };

	/** (bEndings: he may also say yes to what ends the battle) */
	void Anything(Hands& H, Scene& S, bool bEndings)
	{
		const double X = H.Pick(40) == 0 ? H.Roll(-1e6, 1e6) : H.Roll(-10.0, S.Wide() + 10.0), Y = H.Roll(-10.0, S.High() + 10.0);
		switch (H.Pick(14))
		{
		case 0: case 1: S.D.Move(X, Y); break;
		case 2: case 3: S.D.Down(H.Pick(3), X, Y, H.Pick(3) == 0, H.Pick(5) == 0); break;
		case 4: case 5: S.D.Up(H.Pick(3), X, Y); break;
		case 6: S.D.Double(H.Pick(2), X, Y); break;
		case 7: S.D.Wheel(X, Y, H.Roll(-12, 12)); break;
		case 8:
		{
			// (a click that lands: on a ship, any of them)
			double Sx = 0.0, Sy = 0.0;
			if (H.Pick(4) == 0) S.D.Leave();
			else if (!S.Ships.empty() && H.Spot(S.Ships[static_cast<size_t>(H.Pick(static_cast<int>(S.Ships.size())))].Piece, Sx, Sy))
			{
				const int B = H.Pick(2);
				S.D.Down(B, Sx, Sy, H.Pick(3) == 0, false);
				S.D.Up(B, Sx, Sy);
			}
			break;
		}
		case 9: case 10:
		{
			const char* K = Keys[static_cast<size_t>(H.Pick(static_cast<int>(std::size(Keys))))];
			if (bEndings || K[0] != 'Y') S.D.Key(K, H.Pick(4) != 0, H.Pick(4) == 0, H.Pick(5) == 0, H.Pick(6) == 0);
			break;
		}
		case 11:
		{
			const std::string N = Buttons[static_cast<size_t>(H.Pick(static_cast<int>(std::size(Buttons))))];
			if (bEndings || (N != "yes" && N != "staff")) S.D.Press(N);
			break;
		}
		case 12:
		{
			const Sheet& P = S.D.Paint();
			if (P.Spots.empty()) break;
			const auto& B = P.Spots[static_cast<size_t>(H.Pick(static_cast<int>(P.Spots.size())))];
			const double Bx = B.X + B.W / 2, By = B.Y + B.H / 2;
			if (!bEndings && P.Book->Text(B.Name) == "yes") break;
			S.D.Down(0, Bx, By, false, false);
			S.D.Up(0, Bx, By);
			break;
		}
		default:
			if (H.Pick(4) == 0) S.D.LetGo();
			if (H.Pick(6) == 0) S.D.OpeningDone();
			if (H.Pick(6) == 0) Behind(S, H.Roll(200, 4000), H.Roll(5, 2500), H.Roll(-5, 60), H.Roll(-180, 180));
			if (H.Pick(60) == 0) S.Window(H.Roll(640, 3000), H.Roll(480, 1900));
			break;
		}
	}

	void Fuzz(const char* Script, int Which, int Seed, bool bAttacker, bool bAdmiral, bool bNight)
	{
		std::printf("Hands that do anything: practice %d, seed %d, %s\n", Which, Seed, bAttacker ? "attacking" : "defending");
		Rules R(Script, Which, Seed, bAttacker, bAdmiral, bNight);
		Scene S;
		S.Window(1440.0, 900.0);
		S.Open(R.Opened);
		S.D.OpensOnFilm(Seed % 2 == 0);
		S.D.StepsAside(Seed % 3 == 1);
		Behind(S, 2300.0, 420.0, 8.0);
		Hands H{ S, R, std::mt19937(static_cast<unsigned>(Seed)), 0, {} };
		long Done = 0;
		double Stood = 0.0, LastT = -1.0;
		while (!S.D.Closed() && Done < 90000)
		{
			for (int N = H.Pick(5); N > 0; --N, ++Done) Anything(H, S, S.T > 600.0);
			H.Go();
			++Done;
			// (left alone in a pause he would wait for ever: a hand that means to go on)
			if (S.T > LastT) { LastT = S.T; Stood = 0.0; }
			else if (++Stood > 120.0)
			{
				S.D.Key("Esc", true, false, false, false);
				S.D.Press("no");
				H.Go(0.5);
				S.D.Press("no");
				if (S.D.Waiting()) S.D.Press("begin");
				else if (S.D.Pace() <= 0.0) S.D.Press("pause");
				H.Go(0.5);
				if (Stood > 600.0) { Fault("nothing goes on any more at " + std::to_string(S.T)); break; }
			}
		}
		Check(S.D.Closed(), "it was fought to the end and closed: " + std::to_string(Done) + " turns of his hands, " + std::to_string(H.Frames) + " frames");
		if (S.Refused) std::printf("  refused: %s\n", S.LastRefused.c_str());
		Check(S.Refused == 0, std::to_string(S.Orders) + " orders, none refused");
		std::string All;
		for (const auto& G : H.Given) All += " " + G.first + " " + std::to_string(G.second);
		std::printf("  given:%s\n", All.c_str());
	}

	/** A value gone wrong somewhere in a view. */
	void Spoil(Json& J, std::mt19937& Dice, int Deep = 0)
	{
		const auto Pick = [&Dice](size_t N) { return static_cast<size_t>(Dice() % std::max<size_t>(1, N)); };
		if ((J.IsObject() || J.IsArray()) && !J.Values.empty() && (Deep < 2 || Pick(5)))
		{
			const size_t K = Pick(J.Values.size());
			if (Deep > 0 && Pick(12) == 0)
			{
				J.Values.erase(J.Values.begin() + static_cast<std::ptrdiff_t>(K));
				if (J.IsObject()) J.Keys.erase(J.Keys.begin() + static_cast<std::ptrdiff_t>(K));
				return;
			}
			Spoil(J.Values[K], Dice, Deep + 1);
			return;
		}
		static const char* const Bad[] = { "null", "true", "-1", "1e300", "-1e300", "0", "2147483648", "\"\"", "\"def\"", "\"torpedo\"", "[]", "{}", "[1,2]", "{\"a\":1}", "\"a line of words far too long for any place on this screen, said by rules that have lost their mind\"" };
		J = Read(Bad[Pick(std::size(Bad))]);
	}

	void Junk(int Rounds, int Seed)
	{
		std::printf("Broken views, broken answers\n");
		std::mt19937 Dice(static_cast<unsigned>(Seed));
		int Orders = 0;
		for (int N = 0; N < Rounds; ++N)
		{
			Table A(N % 2 == 0, N % 3 ? "att" : "def", N % 5 != 0, N % 7 == 3);
			for (const int Id : { 1, 3, 5 }) { A.M.Of(Id).Fish = Id * 9.0; A.M.Of(Id).Bears = 0.3 * Id; }
			Json O = Read(A.M.Opened());
			for (int K = static_cast<int>(Dice() % 6); K > 0; --K) Spoil(O, Dice);
			A.S.Open(O);
			A.S.D.Press("begin");
			A.M.bQuiet = N % 4 == 0;
			A.M.Zones = "[{\"id\":900,\"kind\":\"torpedo\",\"unit\":12,\"side\":\"def\",\"at\":1,\"until\":99,\"x\":9300,\"y\":5600},{\"id\":3,\"kind\":\"sunk\",\"x\":9000,\"y\":9000,\"side\":\"att\"}]";
			A.M.Events = "[{\"t\":2,\"what\":\"sea:sunk\",\"unit\":13,\"side\":\"def\",\"x\":11600,\"y\":8600},{\"t\":2,\"what\":\"sea:torpedo\",\"unit\":12,\"side\":\"def\",\"x\":9,\"y\":9,\"extra\":{\"target\":1}}]";
			for (int I = 0; I < 14; ++I)
			{
				A.M.T += 1.0;
				Json V = Read(A.M.Text());
				for (int K = static_cast<int>(Dice() % 5); K > 0; --K) Spoil(V, Dice);
				A.S.D.Take(V);
				A.S.D.Press(Buttons[Dice() % std::size(Buttons)]);
				A.S.D.Key(Keys[Dice() % std::size(Keys)], true, Dice() % 3 == 0, Dice() % 4 == 0, false);
				double X = static_cast<double>(Dice() % 1700), Y = static_cast<double>(Dice() % 1000);
				A.S.D.Down(static_cast<int>(Dice() % 2), X, Y, false, false);
				A.S.D.Up(static_cast<int>(Dice() % 2), X, Y);
				if (Dice() % 20 == 0) { X = std::nan(""); A.S.D.Move(X, Y); A.S.D.Down(1, X, Y, false, false); A.S.D.Up(1, X, Y); A.S.D.Wheel(X, Y, X); }
				A.S.D.See(Dice() % 9 ? A.M.T : std::nan(""), Dice() % 9 ? 0.05 : std::nan(""), A.S.Ships, Dice() % 7 ? A.S.Glass() : SeaAdmiral::Lens(), A.S.Wide(), A.S.High(), A.S.Scale);
				const std::string F = SheetCheck::Fault(A.S.D.Paint(), false);
				// (words gone wrong may be too long for their place: only what is no number, or out of the list, is a fault here)
				if (!F.empty() && F.compare(0, 5, "words") != 0) Fault("junk " + std::to_string(N) + ": " + F);
				for (const std::string& Say : A.S.D.TakeOrders()) { Read(Say); ++Orders; A.S.D.Answered(Dice() % 2 == 0); }
				A.S.D.Answered(true);
			}
			Json E = Read("{\"level\":\"Close victory\",\"lines\":[\"x\"],\"after\":{\"won\":true,\"level\":\"Close victory\",\"lines\":[\"a\",\"b\"],\"mine\":{\"bb\":1},\"theirs\":{\"dd\":4},\"expected\":\"e\"}}");
			for (int K = static_cast<int>(Dice() % 4); K > 0; --K) Spoil(E, Dice);
			A.S.D.Ended(E);
			A.S.D.Paint();
			A.S.D.See(0.0, 1.0, A.S.Ships, A.S.Glass(), 0.0, 0.0, 1.0);
			A.S.D.Paint();
			if (!A.S.D.Press("continue") || !A.S.D.Closed()) Fault("junk " + std::to_string(N) + ": the last card cannot be closed");
		}
		Check(Failed == 0, std::to_string(Rounds) + " broken battles, " + std::to_string(Orders) + " orders, all of them whole");
	}

	void Clock(const char* Script)
	{
		std::printf("What a frame costs: the largest fleets, 48 pieces, the fight at its height\n");
		Rules R(Script, 5, 7, true);
		Scene S;
		S.Window(1440.0, 900.0);
		S.Open(R.Opened);
		Behind(S, 2300.0, 420.0, 8.0);
		S.D.Press("begin");
		S.Look(0.05);
		while (S.T < 380.0) S.Frame(R, 0.1);
		Behind(S, 1500.0, 700.0, 12.0);
		using Now = std::chrono::steady_clock;
		const auto Spent = [&S](int N, auto&& Do)
		{
			(void)S;
			std::vector<double> Ms;
			for (int I = 0; I < N; ++I)
			{
				const auto A = Now::now();
				Do(I);
				Ms.push_back(std::chrono::duration<double, std::milli>(Now::now() - A).count());
			}
			std::sort(Ms.begin(), Ms.end());
			return std::make_pair(Ms[Ms.size() / 2], Ms[Ms.size() * 99 / 100]);
		};
		size_t Things = 0;
		for (const char* What : { "at rest", "one in hand", "the large plot" })
		{
			if (std::string(What) == "one in hand") S.D.Key("Tab", true, false, false, false);
			if (std::string(What) == "the large plot") S.D.Press("plot");
			const SeaAdmiral::Lens G = S.Glass();
			const auto See = Spent(2000, [&](int I) { S.D.Move(500.0 + I % 700, 400.0); S.Cam.X += 0.5; S.D.See(S.T, 0.0166, S.Ships, G, S.Wide(), S.High(), S.Scale); });
			const auto Page = Spent(2000, [&](int I)
			{
				S.D.Move(500.0 + I % 700, 400.0);
				S.D.See(S.T, 0.0166, S.Ships, G, S.Wide(), S.High(), S.Scale);
				Things = S.D.Paint().Items.size();
			});
			std::printf("  %s: %zu things; See %.3f ms, See and Paint %.3f ms (one in a hundred over %.3f)\n", What, Things, See.first, Page.first, Page.second);
			Check(Page.first < 0.3, std::string("under 0.3 ms ") + What);
		}
		const Json V = S.Last;
		const auto Take = Spent(500, [&](int) { S.D.Take(V); });
		std::printf("  a view taken: %.3f ms\n", Take.first);
	}
}

int main(int N, char** V)
{
	if (N < 2) return 2;
	const std::string What = V[1];
	const bool bNight = N > 6 && std::string(V[N - 1]) == "night", bAdmiral = bNight || (N > 6 && std::string(V[N - 1]) == "admiral");
	try
	{
		if (What == "hands" && N > 2)
		{
			Opening();
			AtThePointer();
			Picking();
			Orders();
			EveryView();
			Groups();
			LargeFleet();
			Pace();
			TheSkip();
			TheOpening();
			HeSitsBack();
			Asks();
			Pursuit();
			News();
			FirstMinute();
			WhoseShip();
		ShipsByName();
			AdmiralsOrders();
	ColoredMisses();
			SilencedTurrets();
			InTheDark();
			TrueAdvice();
			Tips();
			Ending();
			NextTime();
			Numbers(V[2]);
		}
		else if (What == "tapes") for (int I = 2; I < N; ++I) Tape(V[I]);
		else if (What == "play" && N > 5) Play(V[2], std::atoi(V[3]), std::atoi(V[4]), std::string(V[5]) != "def", bAdmiral, bNight);
		else if (What == "fuzz" && N > 5) Fuzz(V[2], std::atoi(V[3]), std::atoi(V[4]), std::string(V[5]) != "def", bAdmiral, bNight);
		else if (What == "news" && N > 6) Listen(V[2], std::atoi(V[3]), std::atoi(V[4]), std::string(V[5]) != "def", std::atoi(V[6]), bAdmiral, bNight);
		else if (What == "junk" && N > 3) Junk(std::atoi(V[2]), std::atoi(V[3]));
		else if (What == "clock" && N > 2) Clock(V[2]);
		else return 2;
	}
	catch (const std::exception& E)
	{
		std::printf("  FAILED %s\n", E.what());
		++Failed;
	}
	std::printf("%s: %s\n", What.c_str(), Failed ? (std::to_string(Failed) + " failed").c_str() : "all well");
	return Failed ? 1 : 0;
}
