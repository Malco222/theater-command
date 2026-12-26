#include "Battle/ConvoyDesk.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <utility>

namespace ConvoyDesk
{
	using SeaAdmiral::Ink;
	using SeaAdmiral::Item;
	using SeaAdmiral::Point;
	using SeaAdmiral::Shape;
	using SeaAdmiral::Sheet;
	using SeaAdmiral::WordBook;

	namespace
	{
		// (the admiral's desk's own inks, SeaAdmiralPaint.cpp: one fleet, one look)
		constexpr Ink Gold{ 0xC9A24A, 1.0f }, Slate{ 0x8FA0B2, 1.0f }, Pale{ 0xEFE6CF, 1.0f }, Cream{ 0xEDE6D6, 1.0f }, Dark{ 0x14110C, 1.0f }, Night{ 0x0B1822, 1.0f }, Alarm{ 0xD9694A, 1.0f };
		constexpr Ink SlateWord{ 0xC3CEDA, 1.0f }, Warm{ 0xF0A184, 1.0f }, InHandFill{ 0x3A2E15, 0.9f }, None{ 0, 0.0f };

		/** What stands over what (Item::Layer): the names on the sea, the desk, its tips, the cards. */
		enum Over0 : int { OnSea = 2, OnMark = 3, OnName = 4, OnDesk = 10, OnTip = 20, OnCard = 28 };

		/** One choice of a row of the plan, or one of its own buttons: the rules' key, label and tip. */
		struct Choice
		{
			std::string Key, Label, Tip;
		};
		struct Row
		{
			std::string Key, Title;
			std::vector<Choice> Choices;
		};
		/** An order for a boat or an escort: what it needs pointed at (a "ship", a "boat", a "wreck", a "spot"; none: sent
		 * as pressed), what it may be given, and the rules' own command. */
		struct Order
		{
			std::string Key, Label, Tip, Needs, May;
			Json Cmd;
		};
		/** A piece of the last view: his own, or one of the other side's he knows of. */
		struct Piece
		{
			int Id = -1;
			bool bMine = false, bLive = true, bSunk = false;
			/** 's' a boat, 'd' an escort, 'm' a merchant ship. */
			char Kind = 'm';
			std::string Name;
			double X = 0.0, Y = 0.0;
			/** An escort piece of a great guard stands for several ships (the rules' extra.ships, extra.ships0): how many now, and at dusk. */
			int Ships = 1, Ships0 = 1;
			/** (his own boats and escorts: the rules' sentence, the same in two words, its tone, his order it is under) */
			std::string Line, Brief, Tone, Under;
			/** The orders that cannot be given her now, each with why. */
			std::vector<std::pair<std::string, std::string>> No;
			const std::string* Why(const std::string& Key) const
			{
				for (const auto& N : No)
					if (N.first == Key) return &N.second;
				return nullptr;
			}
		};
		struct Seen
		{
			int Id = -1;
			double X = 0.0, Y = 0.0;
		};
		struct News
		{
			std::string Text;
			double Age = 0.0;
			bool bAlarm = false;
		};

		void Quoted(std::string& Out, const std::string& S)
		{
			Out += '"';
			for (const char C : S)
			{
				if (C == '"' || C == '\\') { Out += '\\'; Out += C; }
				else if (static_cast<unsigned char>(C) < 0x20) { char B[8]; std::snprintf(B, sizeof(B), "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(C))); Out += B; }
				else Out += C;
			}
			Out += '"';
		}
		void Numbered(std::string& Out, double V)
		{
			char B[40];
			if (!std::isfinite(V)) V = 0.0;
			if (V == std::floor(V) && std::fabs(V) < 1e15) std::snprintf(B, sizeof(B), "%.0f", V);
			else std::snprintf(B, sizeof(B), "%.3f", V);
			Out += B;
		}
		/** A value of the rules' own, written back as it was read. */
		void Written(std::string& Out, const Json& J)
		{
			switch (J.Kind)
			{
			case Json::Type::Null: Out += "null"; break;
			case Json::Type::Bool: Out += J.Flag ? "true" : "false"; break;
			case Json::Type::Number: Numbered(Out, J.Value); break;
			case Json::Type::String: Quoted(Out, J.Text); break;
			case Json::Type::Array:
				Out += '[';
				for (size_t K = 0; K < J.Items.size(); ++K) { if (K) Out += ','; Written(Out, J.Items[K]); }
				Out += ']';
				break;
			case Json::Type::Object:
				Out += '{';
				for (size_t K = 0; K < J.Values.size() && K < J.Keys.size(); ++K) { if (K) Out += ','; Quoted(Out, J.Keys[K]); Out += ':'; Written(Out, J.Values[K]); }
				Out += '}';
				break;
			}
		}

		Choice ChoiceOf(const Json& J)
		{
			return Choice{ J["key"].Str(""), J["label"].Str(""), J["tip"].Str("") };
		}

		bool Starts(const std::string& S, const char* With)
		{
			return S.rfind(With, 0) == 0;
		}
	}

	struct Desk::Inner
	{
		// ---- The opening ------------------------------------------------------------------------------------------------
		bool bOpen = false, bAtt = true, bSmart = false;
		std::string Title, Date, Zone;
		std::vector<std::string> HeadLines;
		std::vector<Row> Rows;
		Choice Go, Staff, Hand;
		std::vector<Order> Orders;

		// ---- The last view ----------------------------------------------------------------------------------------------
		std::vector<Piece> Pieces;
		std::vector<Seen> LastSeen;
		std::string DarkWords, End = "run", EndWords, Tempo = "quiet";
		double Rate = 600.0;
		int Sunk = 0, Ships = 0, BoatsLost = 0, Boats = 0, EscortsLost = 0, Escorts = 0;
		bool bPlan = false, bGo = false, bStaff = false, bByStaff = true, bOver = false;
		std::string PlanNote;
		std::vector<std::pair<std::string, std::string>> Picked;
		std::vector<News> Log;

		/** The convoy as the last view placed it: its middle, and half its width and length. */
		double ConvoyX = 15000.0, ConvoyY = 15000.0, HalfW = 3600.0, HalfL = 1100.0;
		/** The plot as last laid out: its middle and half its side on the screen, the metres from its middle to its edge
		 * (kept between frames, so that it does not breathe as a boat nears an edge), and the place on the sea at its middle. */
		struct Plot0
		{
			bool bOn = false;
			double Cx = 0.0, Cy = 0.0, Half = 0.0, R = 8000.0, Ax = 15000.0, Ay = 15000.0;
		} Chart;
		/** The piece whose mark on the plot the pointer is over; -1 none. */
		int ChartHot = -1;

		// ---- The cards --------------------------------------------------------------------------------------------------
		bool bWaiting = true, bEnded = false, bFailed = false, bClosed = false, bAsksHand = false;
		struct After
		{
			std::string Kicker, Title, Level, Headline, Staff;
			bool bWon = false;
			std::vector<std::string> Lines, Facts;
		} Card;

		// ---- His hands --------------------------------------------------------------------------------------------------
		std::vector<int> InHand;
		/** The order he is pointing for (its key), none: empty. bMay: it was given already as pressed (the rules' "may"),
		 * to MayUnits, and a ship clicked within a few seconds names their target; a click elsewhere, or nothing, leaves it
		 * as given. */
		std::string Pointing;
		bool bMay = false;
		std::vector<int> MayUnits;
		double SinceMay = 0.0;
		double Px = -1.0, Py = -1.0, SincePick = 99.0;
		bool bPointer = false, bTook[3] = { false, false, false }, bHotOff = false;
		std::string Hot;
		double Chosen = 1.0, SpeedSaid = -1.0;
		bool bHeld = false, bLook = false;
		double LookX = 0.0, LookY = 0.0;
		std::vector<std::string> Out, Sounds;

		// ---- The screen -------------------------------------------------------------------------------------------------
		double W = 1440.0, H = 900.0, Scale = 1.0, MeasuredAt = 0.0;
		bool bMeasure = false;
		Lens Through;
		WordBook Book;
		Sheet Page;
		std::vector<Item> Layers[41];

		// ---- Asked of the view ------------------------------------------------------------------------------------------
		const Piece* Of(int Id) const
		{
			for (const Piece& P : Pieces)
				if (P.Id == Id) return &P;
			return nullptr;
		}
		const Order* OrderOf(const std::string& Key) const
		{
			for (const Order& O : Orders)
				if (O.Key == Key) return &O;
			return nullptr;
		}
		bool Mine(const Piece& P) const { return P.bMine && P.Kind != 'm'; }
		bool CardUp() const { return bWaiting || bEnded || bFailed; }
		bool Running() const { return bOpen && !CardUp() && !bClosed && End == "run"; }
		const std::string* PickedOn(const std::string& RowKey) const
		{
			for (const auto& P : Picked)
				if (P.first == RowKey) return &P.second;
			return nullptr;
		}
		/** Those in hand who can be given this order now. */
		std::vector<int> Able(const std::string& Key) const
		{
			std::vector<int> Ids;
			for (const int Id : InHand)
			{
				const Piece* P = Of(Id);
				if (P && P->bLive && !P->Why(Key)) Ids.push_back(Id);
			}
			return Ids;
		}
		void Sound(const char* Name) { if (Sounds.size() < 16) Sounds.emplace_back(Name); }
		/** He points for nothing any more. */
		void Drop()
		{
			Pointing.clear();
			bMay = false;
			MayUnits.clear();
		}
		/** What the order he points for is pointed at: a "ship", a "boat", a "wreck", a "spot"; pointing for none: empty. */
		std::string Wants() const
		{
			const Order* O = OrderOf(Pointing);
			return !O ? std::string() : bMay ? O->May : O->Needs;
		}
		/** Whom the order he points for goes to. */
		std::vector<int> Pointers() const
		{
			if (!bMay) return Able(Pointing);
			std::vector<int> Ids;
			for (const int Id : MayUnits)
			{
				const Piece* P = Of(Id);
				if (P && P->bLive) Ids.push_back(Id);
			}
			return Ids;
		}

		// ---- Orders -----------------------------------------------------------------------------------------------------
		/** The rules' command with his pieces, and what he pointed at, added. */
		void Send(const Json& Cmd, const std::vector<int>& Units, int Target, bool bPlace, double X, double Y)
		{
			std::string S = "{";
			for (size_t K = 0; K < Cmd.Values.size() && K < Cmd.Keys.size(); ++K)
			{
				if (S.size() > 1) S += ',';
				Quoted(S, Cmd.Keys[K]);
				S += ':';
				Written(S, Cmd.Values[K]);
			}
			if (!Units.empty())
			{
				S += S.size() > 1 ? ",\"units\":[" : "\"units\":[";
				for (size_t K = 0; K < Units.size(); ++K) { if (K) S += ','; Numbered(S, Units[K]); }
				S += ']';
			}
			if (Target >= 0) { S += ",\"target\":"; Numbered(S, Target); }
			if (bPlace) { S += ",\"x\":"; Numbered(S, std::round(X)); S += ",\"y\":"; Numbered(S, std::round(Y)); }
			S += '}';
			Out.push_back(std::move(S));
			Drop();
			Sound("stamp");
		}
		void SendPlain(const char* Text)
		{
			Out.emplace_back(Text);
			Sound("stamp");
		}
		/** Whether a piece is one the order being pointed for can be given. */
		bool Fits(const Piece& P, const std::string& Needs) const
		{
			if (Needs == "ship") return !P.bMine && P.Kind == 'm' && P.bLive;
			if (Needs == "boat") return !P.bMine && P.Kind == 's' && P.bLive;
			if (Needs == "wreck") return P.Kind == 'm' && P.bSunk;
			return false;
		}
		/** The order pointed for, given at a piece. */
		bool Aim(int Id)
		{
			const Order* O = OrderOf(Pointing);
			if (!O) return false;
			const std::vector<int> Units = Pointers();
			const std::string Needs = Wants();
			if (Units.empty()) { Drop(); return false; }
			const Piece* P = Of(Id);
			double X = 0.0, Y = 0.0;
			bool bKnown = P != nullptr;
			if (P) { X = P->X; Y = P->Y; }
			else
				for (const Seen& S : LastSeen)
					if (S.Id == Id) { X = S.X; Y = S.Y; bKnown = true; }
			if (!bKnown) return false;
			// (the rules' command is read before Send drops what he points for)
			const Json Cmd = O->Cmd;
			if (Needs == "spot") { Send(Cmd, Units, -1, true, X, Y); return true; }
			if (P ? !Fits(*P, Needs) : Needs != "boat") return false;
			Send(Cmd, Units, Id, false, 0.0, 0.0);
			return true;
		}
		/** Where a place on the sea stands on the screen: on the plot (bChart; beyond its edge: at the edge, on its
		 * bearing), or in the picture. */
		bool ToScreen(bool bChart, double Bx, double By, double& X, double& Y) const
		{
			if (bChart)
			{
				if (!Chart.bOn) return false;
				double Dx = (Bx - Chart.Ax) / Chart.R, Dy = (By - Chart.Ay) / Chart.R;
				const double Far = std::max(std::fabs(Dx), std::fabs(Dy));
				if (Far > 0.96) { Dx *= 0.96 / Far; Dy *= 0.96 / Far; }
				X = Chart.Cx + Dx * Chart.Half;
				Y = Chart.Cy - Dy * Chart.Half;
				return true;
			}
			double U = 0.0, V = 0.0, Deep = 0.0;
			if (!Through.OnScreen || !Through.OnScreen(Bx, By, 0.0, U, V, Deep)) return false;
			X = U * W;
			Y = V * H;
			return true;
		}
		/** The place on the sea under a point of the screen. */
		bool ToSea(bool bChart, double X, double Y, double& Bx, double& By) const
		{
			if (bChart)
			{
				if (!Chart.bOn || Chart.Half <= 0.0) return false;
				Bx = Chart.Ax + (X - Chart.Cx) / Chart.Half * Chart.R;
				By = Chart.Ay - (Y - Chart.Cy) / Chart.Half * Chart.R;
				return true;
			}
			return Through.SeaUnder && W > 0.0 && H > 0.0 && Through.SeaUnder(X / W, Y / H, Bx, By);
		}
		bool InChart(double X, double Y) const { return Chart.bOn && std::fabs(X - Chart.Cx) <= Chart.Half && std::fabs(Y - Chart.Cy) <= Chart.Half; }
		/** The piece nearest a point of the screen that Fits (Needs "mine": his own boats or escorts afloat), within
		 * reach of a finger; -1 none. */
		int Near(double X, double Y, const std::string& Needs, bool bChart) const
		{
			int Best = -1;
			double BestD = bChart ? 13.0 : 46.0;
			auto Try = [&](int Id, double Bx, double By)
			{
				double Sx = 0.0, Sy = 0.0;
				if (!ToScreen(bChart, Bx, By, Sx, Sy)) return;
				const double D = std::hypot(Sx - X, Sy - Y);
				if (D < BestD) { BestD = D; Best = Id; }
			};
			for (const Piece& P : Pieces)
				if (Needs == "mine" ? Mine(P) && P.bLive : Fits(P, Needs)) Try(P.Id, P.X, P.Y);
			if (Needs == "boat")
				for (const Seen& S : LastSeen) Try(S.Id, S.X, S.Y);
			return Best;
		}
		/** A click on the sea, or on the plot, while he points for an order; false: it found nothing to order there. */
		bool PointAt(double X, double Y, bool bChart)
		{
			const Order* O = OrderOf(Pointing);
			if (!O) { Drop(); return false; }
			const std::string Needs = Wants();
			if (Needs == "spot")
			{
				double Bx = 0.0, By = 0.0;
				const std::vector<int> Units = Pointers();
				const Json Cmd = O->Cmd;
				if (Units.empty() || !ToSea(bChart, X, Y, Bx, By)) return false;
				Send(Cmd, Units, -1, true, Bx, By);
				return true;
			}
			const int Id = Near(X, Y, Needs, bChart);
			return Id >= 0 && Aim(Id);
		}
		/** The right button on the sea, or on the plot, with pieces in hand: the plain thing to do there. */
		bool Plainly(double X, double Y, bool bChart)
		{
			if (InHand.empty() || !Running()) return false;
			Json Cmd;
			Cmd.Kind = Json::Type::Object;
			auto Do = [&Cmd](const char* What)
			{
				Json V;
				V.Kind = Json::Type::String;
				V.Text = What;
				Cmd.Keys.emplace_back("do");
				Cmd.Values.push_back(std::move(V));
			};
			if (bAtt)
			{
				const int Id = Near(X, Y, "ship", bChart);
				// (her own depth kept: the order names the ship alone)
				std::vector<int> Units;
				for (const int B : InHand)
				{
					const Piece* P = Of(B);
					if (P && P->bLive && !(P->Why("attack") && P->Why("under"))) Units.push_back(B);
				}
				if (Id < 0 || Units.empty()) return false;
				Do("convoy:attack");
				Send(Cmd, Units, Id, false, 0.0, 0.0);
				return true;
			}
			const int Id = Near(X, Y, "boat", bChart);
			if (Id >= 0)
			{
				const std::vector<int> Units = Able("hunt");
				if (Units.empty()) return false;
				Do("convoy:hunt");
				Send(Cmd, Units, Id, false, 0.0, 0.0);
				return true;
			}
			double Bx = 0.0, By = 0.0;
			const std::vector<int> Units = Able("move");
			if (Units.empty() || !ToSea(bChart, X, Y, Bx, By)) return false;
			Do("move");
			Send(Cmd, Units, -1, true, Bx, By);
			return true;
		}

		// ---- Buttons ----------------------------------------------------------------------------------------------------
		bool Take(int Id, bool bAlso)
		{
			const Piece* P = Of(Id);
			if (!P || !Mine(*P) || !P->bLive) return false;
			const auto At = std::find(InHand.begin(), InHand.end(), Id);
			if (bAlso)
			{
				if (At != InHand.end()) InHand.erase(At);
				else InHand.push_back(Id);
			}
			else
			{
				// (the card clicked again within a moment: he is taken to her)
				if (InHand.size() == 1 && InHand[0] == Id && SincePick < 0.6) { bLook = true; LookX = P->X; LookY = P->Y; }
				InHand.assign(1, Id);
			}
			SincePick = 0.0;
			Drop();
			Sound("click");
			return true;
		}
		bool Press(const std::string& B)
		{
			if (!bOpen || bClosed) return false;
			if (bEnded || bFailed)
			{
				if (B != "continue") return false;
				bClosed = true;
				Sound("click");
				return true;
			}
			if (bWaiting)
			{
				if (B != "begin") return false;
				bWaiting = false;
				bHeld = false;
				Sound("click");
				return true;
			}
			if (B == "pause") { bHeld = !bHeld; Sound("click"); return true; }
			if (Starts(B, "speed:"))
			{
				const int To = std::atoi(B.c_str() + 6);
				if (To != 1 && To != 2 && To != 4) return false;
				Chosen = To;
				bHeld = false;
				Sound("click");
				return true;
			}
			if (B == "none")
			{
				if (InHand.empty() && Pointing.empty()) return false;
				InHand.clear();
				Drop();
				return true;
			}
			if (B == "next")
			{
				// (his next boat or escort afloat after the last in hand, round and round)
				std::vector<int> Mine0;
				for (const Piece& P : Pieces)
					if (Mine(P) && P.bLive) Mine0.push_back(P.Id);
				if (Mine0.empty()) return false;
				size_t At = 0;
				if (!InHand.empty())
				{
					const auto It = std::find(Mine0.begin(), Mine0.end(), InHand.back());
					At = It == Mine0.end() ? 0 : (static_cast<size_t>(It - Mine0.begin()) + 1) % Mine0.size();
				}
				InHand.assign(1, Mine0[At]);
				Drop();
				const Piece* P = Of(Mine0[At]);
				bLook = true;
				LookX = P->X;
				LookY = P->Y;
				Sound("click");
				return true;
			}
			if (Starts(B, "pick:")) return Take(std::atoi(B.c_str() + 5), false);
			if (Starts(B, "also:")) return Take(std::atoi(B.c_str() + 5), true);
			if (!Running()) return false;
			if (Starts(B, "plan:"))
			{
				const size_t Cut = B.find(':', 5);
				if (Cut == std::string::npos) return false;
				const std::string RowKey = B.substr(5, Cut - 5), Pick = B.substr(Cut + 1);
				for (const Row& R : Rows)
					if (R.Key == RowKey)
						for (const Choice& C : R.Choices)
							if (C.Key == Pick)
							{
								std::string S = "{\"do\":\"convoy:plan\",";
								Quoted(S, RowKey);
								S += ':';
								Quoted(S, Pick);
								S += '}';
								Out.push_back(std::move(S));
								Sound("stamp");
								return true;
							}
				return false;
			}
			if (B == "go") { if (!bGo) return false; SendPlain("{\"do\":\"convoy:plan\",\"go\":true}"); return true; }
			if (B == "staff") { if (!bStaff) return false; SendPlain("{\"do\":\"convoy:plan\",\"staff\":true}"); return true; }
			if (B == "hand") { bAsksHand = true; Drop(); Sound("click"); return true; }
			if (B == "no") { if (!bAsksHand) return false; bAsksHand = false; Sound("click"); return true; }
			if (B == "yes")
			{
				if (!bAsksHand) return false;
				bAsksHand = false;
				SendPlain("{\"do\":\"dice\"}");
				return true;
			}
			if (Starts(B, "order:"))
			{
				const Order* O = OrderOf(B.substr(6));
				if (!O) return false;
				const std::vector<int> Units = Able(O->Key);
				if (Units.empty()) return false;
				if (!O->Needs.empty())
				{
					// (pressed again: never mind)
					if (Pointing == O->Key && !bMay) Drop();
					else { Drop(); Pointing = O->Key; }
					Sound("click");
					return true;
				}
				const std::string Key = O->Key;
				const bool bNames = !O->May.empty();
				const Json Cmd = O->Cmd;
				Send(Cmd, Units, -1, false, 0.0, 0.0);
				// (given as pressed; a ship clicked next names their target)
				if (bNames) { Pointing = Key; bMay = true; MayUnits = Units; SinceMay = 0.0; }
				return true;
			}
			if (Starts(B, "aim:")) return !Pointing.empty() && Aim(std::atoi(B.c_str() + 4));
			return false;
		}
		/** The button under a point of the screen, the topmost; null none. */
		const SeaAdmiral::Spot* Under(double X, double Y) const
		{
			for (size_t K = Page.Spots.size(); K-- > 0;)
			{
				const SeaAdmiral::Spot& S = Page.Spots[K];
				if (X >= S.X && Y >= S.Y && X <= S.X + S.W && Y <= S.Y + S.H) return &S;
			}
			return nullptr;
		}
		void Point0()
		{
			Hot.clear();
			bHotOff = false;
			if (!bPointer) return;
			if (const SeaAdmiral::Spot* S = Under(Px, Py))
			{
				Hot = Book.Text(S->Name);
				bHotOff = S->bOff;
			}
		}
	};

	namespace
	{
		/** Lays things on the sheet, each on its layer; the layers are laid one after another at the end (Brush::Done). */
		class Brush
		{
		public:
			explicit Brush(Desk::Inner& Of) : I(Of) {}

			void Box(int L, double X, double Y, double W, double H, Ink C)
			{
				if (W <= 0.0 || H <= 0.0) return;
				Add(Shape::Box, L, X, Y, W, H).Fill = C;
			}
			void Round(int L, double X, double Y, double W, double H, double R, Ink C, Ink Edge = None, double Thick = 0.0)
			{
				if (W <= 0.0 || H <= 0.0) return;
				Item& T = Add(Shape::Round, L, X, Y, W, H);
				T.Radius = static_cast<float>(R);
				T.Fill = C;
				T.Edge = Edge;
				T.Thick = static_cast<float>(Thick);
			}
			void Line(int L, double X0, double Y0, double X1, double Y1, Ink C, double Thick)
			{
				Item& T = Add(Shape::Line, L, 0.0, 0.0, 0.0, 0.0);
				T.Fill = C;
				T.Thick = static_cast<float>(Thick);
				T.First = static_cast<int32_t>(I.Page.Points.size());
				T.Count = 2;
				I.Page.Points.push_back(Point{ static_cast<float>(X0), static_cast<float>(Y0) });
				I.Page.Points.push_back(Point{ static_cast<float>(X1), static_cast<float>(Y1) });
			}
			void Tri(int L, double Ax, double Ay, double Bx, double By, double Cx, double Cy, Ink C)
			{
				Item& T = Add(Shape::Triangle, L, 0.0, 0.0, 0.0, 0.0);
				T.Fill = C;
				T.First = static_cast<int32_t>(I.Page.Points.size());
				T.Count = 3;
				I.Page.Points.push_back(Point{ static_cast<float>(Ax), static_cast<float>(Ay) });
				I.Page.Points.push_back(Point{ static_cast<float>(Bx), static_cast<float>(By) });
				I.Page.Points.push_back(Point{ static_cast<float>(Cx), static_cast<float>(Cy) });
			}
			/** A small diamond about a point: a piece's mark on the sea. */
			void Diamond(int L, double X, double Y, double R, Ink C)
			{
				Tri(L, X - R, Y, X, Y - R, X + R, Y, C);
				Tri(L, X - R, Y, X, Y + R, X + R, Y, C);
			}
			double Wide(std::string_view Words, int Size, bool bBold) { return I.Book.Wide(I.Book.Of(Words), Size, bBold); }
			/** Words with the middle of their capitals at Y; X their left, middle or right by Anchor (0, 0.5, 1). Their width. */
			double Say(int L, double X, double Y, std::string_view Words, int Size, bool bBold, Ink C, double Anchor = 0.0)
			{
				if (Words.empty() || C.A < 0.004f) return 0.0;
				const int Word = I.Book.Of(Words);
				const double Room = I.Book.Wide(Word, Size, bBold), Em = Size * 4.0 / 3.0;
				Item& T = Add(Shape::Words, L, X - Room * Anchor, Y - Em * 0.5725, Room, Em * 1.172);
				T.Fill = C;
				T.Size = static_cast<uint8_t>(std::clamp(Size, 6, 90));
				T.bBold = bBold;
				T.Word = Word;
				return Room;
			}
			/** Words with nothing dark behind them: their own shadow. */
			double SayBare(int L, double X, double Y, std::string_view Words, int Size, bool bBold, Ink C, double Anchor = 0.0)
			{
				Say(L, X + 1.2, Y + 1.4, Words, Size, bBold, Dark.At(0.85 * C.A), Anchor);
				return Say(L + 1, X, Y, Words, Size, bBold, C, Anchor);
			}
			void Spot(double X, double Y, double W, double H, std::string_view Name, bool bOff = false)
			{
				SeaAdmiral::Spot S;
				S.X = static_cast<float>(X);
				S.Y = static_cast<float>(Y);
				S.W = static_cast<float>(W);
				S.H = static_cast<float>(H);
				S.Name = I.Book.Of(Name);
				S.bOff = bOff;
				I.Page.Spots.push_back(S);
			}
			/** Where the next button will stand in the list of them: a plate laid after its buttons (its height known only
			 * then) is put under them by this. */
			size_t Mark() const { return I.Page.Spots.size(); }
			void Plate(int L, double X, double Y, double W, double H, size_t Under = SIZE_MAX, double A = 0.74)
			{
				Round(L, X, Y, W, H, 6.0, Dark.At(A), Cream.At(0.14), 1.0);
				// (a click on a plate is the desk's, never the camera's)
				Spot(X, Y, W, H, "plate", true);
				if (Under < I.Page.Spots.size() - 1) std::rotate(I.Page.Spots.begin() + static_cast<std::ptrdiff_t>(Under), I.Page.Spots.end() - 1, I.Page.Spots.end());
			}
			bool Hot(std::string_view Name) const { return I.bPointer && I.Hot == Name; }
			/** A button: lit where it is what stands, dim where it cannot be pressed now. */
			void Button(int L, double X, double Y, double W, double H, std::string_view Name, const std::string& Label, int Size, bool bLit, bool bOff, bool bStrong = false)
			{
				const bool bHot = Hot(Name) && !bOff;
				const Ink Fill = bLit ? Gold.At(0.92) : bOff ? Dark.At(0.3) : bHot ? Ink{ 0x2B2312, 0.92f } : Dark.At(0.62);
				const Ink Edge = bLit ? Gold : bOff ? Cream.At(0.1) : bStrong ? Gold.At(bHot ? 1.0 : 0.75) : Cream.At(bHot ? 0.6 : 0.26);
				Round(L, X, Y, W, H, 4.0, Fill, Edge, bStrong && !bOff ? 1.4 : 1.0);
				const Ink Word = bLit ? Dark : bOff ? Cream.At(0.34) : bHot ? Ink{ 0xFFFFFF, 1.0f } : Cream;
				Say(L + 1, X + W * 0.5, Y + H * 0.5, Fit(Label, Size, true, W - 10.0), Size, true, Word, 0.5);
				Spot(X, Y, W, H, Name, bOff);
			}
			/** A line of words cut into lines no wider than Room. */
			std::vector<std::string> Cut(const std::string& Words, int Size, bool bBold, double Room)
			{
				std::vector<std::string> Lines;
				std::string Now;
				size_t From = 0;
				while (From <= Words.size())
				{
					const size_t To = std::min(Words.find(' ', From), Words.size());
					const std::string One = Words.substr(From, To - From), Try = Now.empty() ? One : Now + " " + One;
					if (!Now.empty() && Wide(Try, Size, bBold) > Room) { Lines.push_back(Now); Now = One; }
					else Now = Try;
					From = To + 1;
				}
				if (!Now.empty()) Lines.push_back(Now);
				return Lines;
			}
			/** Words cut short with dots where they would run over Room. */
			std::string Fit(const std::string& Words, int Size, bool bBold, double Room)
			{
				if (Wide(Words, Size, bBold) <= Room) return Words;
				std::string S = Words;
				while (S.size() > 1)
				{
					do S.pop_back(); while (!S.empty() && (static_cast<unsigned char>(S.back()) & 0xC0) == 0x80);
					while (!S.empty() && (S.back() == ' ' || static_cast<unsigned char>(S.back()) >= 0xC0)) S.pop_back();
					if (Wide(S + "\xE2\x80\xA6", Size, bBold) <= Room) break;
				}
				return S + "\xE2\x80\xA6";
			}
			/** Cut lines laid one under another from Y (the first line's middle); the Y after the last. At most Most lines, the last
			 * cut short where there were more. */
			double Para(int L, double X, double Y, const std::string& Words, int Size, bool bBold, Ink C, double Room, size_t Most = 99, double Anchor = 0.0)
			{
				std::vector<std::string> Lines = Cut(Words, Size, bBold, Room);
				if (Lines.size() > Most)
				{
					Lines.resize(Most);
					if (Most > 0) Lines.back() = Fit(Lines.back() + " \xE2\x80\xA6 \xE2\x80\xA6", Size, bBold, Room);
				}
				const double Step = Size * 4.0 / 3.0 * 1.28;
				for (const std::string& One : Lines) { Say(L, X, Y, One, Size, bBold, C, Anchor); Y += Step; }
				return Y;
			}
			/** How high Para would stand. */
			double ParaHigh(const std::string& Words, int Size, bool bBold, double Room, size_t Most = 99)
			{
				return static_cast<double>(std::min(Most, Cut(Words, Size, bBold, Room).size())) * Size * 4.0 / 3.0 * 1.28;
			}
			/** The layers laid one after another, the lowest first. */
			void Done()
			{
				for (std::vector<Item>& Layer : I.Layers)
				{
					I.Page.Items.insert(I.Page.Items.end(), Layer.begin(), Layer.end());
					Layer.clear();
				}
			}

		private:
			Item& Add(Shape What, int L, double X, double Y, double W, double H)
			{
				std::vector<Item>& Layer = I.Layers[std::clamp(L, 0, 40)];
				Layer.emplace_back();
				Item& T = Layer.back();
				T.What = What;
				T.Layer = static_cast<uint8_t>(std::clamp(L, 0, 40));
				T.X = static_cast<float>(X);
				T.Y = static_cast<float>(Y);
				T.W = static_cast<float>(W);
				T.H = static_cast<float>(H);
				return T;
			}
			Desk::Inner& I;
		};

		std::string Count(const char* What, int Lost, int Of)
		{
			char B[96];
			std::snprintf(B, sizeof(B), "%s %d of %d", What, Lost, Of);
			return B;
		}

		/** The night's tempo in his words (the rules name it: scene, run, tense, quiet). */
		const char* TempoWords(const std::string& Tempo)
		{
			return Tempo == "scene" ? "The action" : Tempo == "run" ? "Torpedoes running" : Tempo == "tense" ? "Boats near the convoy" : "Quiet sea";
		}

		/** What he is asked to click for an order that needs pointing. */
		const char* PointWords(const std::string& Needs)
		{
			return Needs == "ship" ? "Now click a ship of the convoy." : Needs == "boat" ? "Now click a boat, or where one was last seen."
				: Needs == "wreck" ? "Now click a ship that has gone down." : "Now click a place on the sea.";
		}

		// ---- The names over the sea -------------------------------------------------------------------------------------
		struct Clear
		{
			double L, T, R, B;
			bool Meets(double L0, double T0, double R0, double B0) const { return L0 < R && R0 > L && T0 < B && B0 > T; }
		};

		// ---- The plot: the night from above, the convoy at its middle -----------------------------------------------------
		/** Laid under the orders (OrdersFoot) and over the cards along the foot (Foot). The room it took; none: no room. */
		bool Plot(Brush& B, Desk::Inner& I, double OrdersFoot, double Foot, Clear& Took)
		{
			I.Chart.bOn = false;
			const double Wd = 340.0, Head = 24.0, X = I.W - 10.0 - Wd;
			const double Side = std::min(Wd - 16.0, Foot - 10.0 - (OrdersFoot + 8.0) - Head - 8.0);
			if (Side < 150.0) return false;
			const double Ht = Head + Side + 8.0, Y = Foot - 10.0 - Ht, Half = Side * 0.5, Cx = X + Wd * 0.5, Cy = Y + Head + Half;
			// How far it reaches: all of his own and all he knows of the other side, in steps, and slow to change.
			double Need = std::max(I.HalfW, I.HalfL) * 1.2;
			for (const Piece& P : I.Pieces)
				if (P.Kind != 'm' && P.bLive) Need = std::max(Need, std::max(std::fabs(P.X - I.ConvoyX), std::fabs(P.Y - I.ConvoyY)) * 1.08);
			for (const Seen& S : I.LastSeen) Need = std::max(Need, std::max(std::fabs(S.X - I.ConvoyX), std::fabs(S.Y - I.ConvoyY)) * 1.08);
			if (Need > I.Chart.R || Need < I.Chart.R * 0.45)
			{
				I.Chart.R = 60000.0;
				for (const double Step : { 6000.0, 10000.0, 16000.0, 25000.0, 40000.0, 60000.0 })
					if (Step >= Need) { I.Chart.R = Step; break; }
			}
			I.Chart.bOn = true;
			I.Chart.Cx = Cx;
			I.Chart.Cy = Cy;
			I.Chart.Half = Half;
			I.Chart.Ax = I.ConvoyX;
			I.Chart.Ay = I.ConvoyY;
			const double R = I.Chart.R;
			Took = Clear{ X - 6.0, Y - 6.0, X + Wd + 6.0, Y + Ht + 6.0 };

			B.Plate(OnDesk, X, Y, Wd, Ht);
			B.Say(OnDesk + 2, X + 12.0, Y + 14.0, "THE PLOT", 9, true, Gold);
			char Reach[64];
			std::snprintf(Reach, sizeof(Reach), "north is up  \xC2\xB7  %.0f km to each edge", R / 1000.0);
			B.Say(OnDesk + 2, X + Wd - 12.0, Y + 14.0, Reach, 8, false, SlateWord, 1.0);
			B.Round(OnDesk + 1, Cx - Half, Cy - Half, Side, Side, 4.0, Night.At(0.8), Cream.At(0.16), 1.0);
			// (a ring half way to the edge)
			B.Round(OnDesk + 2, Cx - Half * 0.5, Cy - Half * 0.5, Half, Half, Half * 0.5, None, Cream.At(0.1), 1.0);
			const std::string Needs = I.CardUp() ? std::string() : I.Wants();
			auto At = [&I](double Bx, double By, double& Sx, double& Sy) { return I.ToScreen(true, Bx, By, Sx, Sy); };
			// The convoy: its box, and each ship afloat a dot (the ones he may point at now, warm).
			{
				const double Bw = I.HalfW / R * Half, Bl = I.HalfL / R * Half;
				if (Bw < Half && Bl < Half)
					for (const auto& E : { std::pair{ std::pair{ -Bw, -Bl }, std::pair{ Bw, -Bl } }, std::pair{ std::pair{ Bw, -Bl }, std::pair{ Bw, Bl } }, std::pair{ std::pair{ Bw, Bl }, std::pair{ -Bw, Bl } }, std::pair{ std::pair{ -Bw, Bl }, std::pair{ -Bw, -Bl } } })
						B.Line(OnDesk + 3, Cx + E.first.first, Cy + E.first.second, Cx + E.second.first, Cy + E.second.second, Slate.At(0.45), 1.0);
			}
			const double Dot = std::clamp(140.0 / R * Half * 2.0, 1.6, 3.4);
			for (const Piece& P : I.Pieces)
			{
				double Sx = 0.0, Sy = 0.0;
				if (P.Kind != 'm' || !At(P.X, P.Y, Sx, Sy)) continue;
				const bool bAim = !Needs.empty() && I.Fits(P, Needs);
				if (P.bSunk && !bAim) continue;
				B.Box(OnDesk + 3, Sx - Dot * 0.5, Sy - Dot * 0.5, Dot, Dot, bAim ? Warm : Cream.At(0.6));
			}
			// The boats and the escorts: his own pale (gold in hand), the other side's as far as he knows them, red.
			size_t Own = 0;
			for (const Piece& P : I.Pieces) Own += I.Mine(P) && P.bLive;
			std::vector<Clear> Names;
			auto Label = [&](double Sx0, double Sy, const std::string& Name, Ink C, bool bBold)
			{
				// (clear of the ring round one in hand)
				const double Sx = Sx0 + (bBold ? 4.0 : 0.0);
				// (her number alone, or her name where it is short)
				const size_t Cut = Name.rfind(' ');
				const std::string Short = Cut != std::string::npos && Name.size() - Cut - 1 <= 4 ? Name.substr(Cut + 1) : Name.size() <= 5 ? Name : std::string();
				if (Short.empty()) return;
				const double Wide = B.Wide(Short, 7, bBold);
				const Clear Mine{ Sx + 6.0, Sy - 6.0, Sx + 8.0 + Wide, Sy + 6.0 };
				if (Mine.R > Cx + Half - 2.0) return;
				for (const Clear& K : Names)
					if (K.Meets(Mine.L, Mine.T, Mine.R, Mine.B)) return;
				Names.push_back(Mine);
				B.Say(OnDesk + 5, Sx + 7.0, Sy, Short, 7, bBold, C);
			};
			for (const Piece& P : I.Pieces)
			{
				double Sx = 0.0, Sy = 0.0;
				if (P.Kind == 'm' || !P.bLive || !At(P.X, P.Y, Sx, Sy)) continue;
				if (I.Mine(P))
				{
					const bool bHand = std::find(I.InHand.begin(), I.InHand.end(), P.Id) != I.InHand.end();
					if (bHand) B.Round(OnDesk + 2, Sx - 8.0, Sy - 8.0, 16.0, 16.0, 8.0, None, Gold, 1.4);
					B.Diamond(OnDesk + 4, Sx, Sy, bHand ? 4.6 : 3.8, bHand ? Gold : P.Tone == "alarm" ? Warm : Pale);
					if (bHand || Own <= 20) Label(Sx, Sy, P.Name, bHand ? Gold : Pale.At(0.8), bHand);
				}
				else
				{
					const bool bAim = !Needs.empty() && I.Fits(P, Needs);
					if (bAim) B.Round(OnDesk + 2, Sx - 7.0, Sy - 7.0, 14.0, 14.0, 7.0, None, Warm, 1.2);
					B.Diamond(OnDesk + 4, Sx, Sy, 3.6, Alarm);
					if (P.Kind == 's' || bAim) Label(Sx, Sy, P.Name, Warm, false);
				}
			}
			for (const Seen& S : I.LastSeen)
			{
				double Sx = 0.0, Sy = 0.0;
				if (I.Of(S.Id) || !At(S.X, S.Y, Sx, Sy)) continue;
				B.Round(OnDesk + 2, Sx - 5.0, Sy - 5.0, 10.0, 10.0, 5.0, None, Warm.At(0.75), 1.0);
			}
			B.Spot(Cx - Half, Cy - Half, Side, Side, "plot");
			// Under the pointer: whose mark it is, in full.
			I.ChartHot = -1;
			if (I.bPointer && !I.CardUp() && I.InChart(I.Px, I.Py))
			{
				int Id = Needs.empty() || Needs == "spot" ? -1 : I.Near(I.Px, I.Py, Needs, true);
				const bool bAim = Id >= 0;
				if (Id < 0 && Needs.empty()) Id = I.Near(I.Px, I.Py, "mine", true);
				const Piece* P = Id >= 0 ? I.Of(Id) : nullptr;
				double Sx = 0.0, Sy = 0.0;
				if (P && At(P->X, P->Y, Sx, Sy))
				{
					I.ChartHot = Id;
					const std::string Says = bAim || P->Brief.empty() ? P->Name : P->Name + "  \xC2\xB7  " + P->Brief;
					const double Wide = B.Wide(Says, 8, true) + 14.0, Lx = std::clamp(Sx - Wide * 0.5, Cx - Half + 2.0, Cx + Half - 2.0 - Wide), Ly = Sy - 26.0 < Cy - Half + 2.0 ? Sy + 10.0 : Sy - 26.0;
					B.Round(OnDesk + 6, Lx, Ly, Wide, 17.0, 4.0, Ink{ 0x2B2312, 0.96f }, (bAim ? Warm : Gold).At(0.8), 1.0);
					B.Say(OnDesk + 7, Lx + 7.0, Ly + 8.5, Says, 8, true, bAim ? Warm : Pale);
				}
			}
			return true;
		}
		/** Kept: the desk's own plates, where nothing is laid on the sea. */
		void Sea(Brush& B, Desk::Inner& I, double Top, double Foot, std::vector<Clear> Kept)
		{
			if (!I.Through.OnScreen || I.CardUp()) return;
			const std::string Needs = I.Wants();
			auto Where = [&](double Bx, double By, double& X, double& Y)
			{
				double U = 0.0, V = 0.0, Deep = 0.0;
				if (!I.Through.OnScreen(Bx, By, 0.0, U, V, Deep)) return false;
				X = U * I.W;
				Y = V * I.H;
				if (!(X > 24.0 && X < I.W - 24.0 && Y > Top + 30.0 && Y < Foot - 20.0)) return false;
				for (const Clear& K : Kept)
					if (K.Meets(X - 18.0, Y - 28.0, X + 18.0, Y + 18.0)) return false;
				return true;
			};
			// (a name is said only where no other name stands already: the mark alone tells the rest)
			std::vector<Clear> Names;
			auto Named = [&](int L, double X, double Y, const std::string& Name, int Size, bool bBold, Ink C)
			{
				const double Half = B.Wide(Name, Size, bBold) * 0.5 + 3.0, Em = Size * 4.0 / 3.0;
				const Clear Mine{ X - Half, Y - Em * 0.7, X + Half, Y + Em * 0.7 };
				if (Mine.L < 4.0 || Mine.R > I.W - 4.0) return;
				for (const Clear& K : Names)
					if (K.Meets(Mine.L, Mine.T, Mine.R, Mine.B)) return;
				for (const Clear& K : Kept)
					if (K.Meets(Mine.L, Mine.T, Mine.R, Mine.B)) return;
				Names.push_back(Mine);
				B.SayBare(L, X, Y, Name, Size, bBold, C, 0.5);
			};
			for (const Piece& P : I.Pieces)
			{
				double X = 0.0, Y = 0.0;
				const bool bAim = !Needs.empty() && I.Fits(P, Needs);
				if (I.Mine(P))
				{
					if (!P.bLive || !Where(P.X, P.Y, X, Y)) continue;
					const bool bHand = std::find(I.InHand.begin(), I.InHand.end(), P.Id) != I.InHand.end();
					char Name[32];
					std::snprintf(Name, sizeof(Name), "pick:%d", P.Id);
					const bool bHot = B.Hot(Name);
					if (bHand) B.Round(OnSea, X - 11.0, Y - 11.0, 22.0, 22.0, 11.0, None, Gold, 1.6);
					B.Diamond(OnMark, X, Y, 5.0, bHand || bHot ? Gold : Pale.At(0.9));
					Named(OnName, X, Y - 17.0, P.Name, 8, bHand, bHand || bHot ? Gold : Pale.At(0.85));
					B.Spot(X - 16.0, Y - 24.0, 32.0, 40.0, Name);
				}
				else if (bAim)
				{
					if (!Where(P.X, P.Y, X, Y)) continue;
					char Name[32];
					std::snprintf(Name, sizeof(Name), "aim:%d", P.Id);
					const bool bHot = B.Hot(Name);
					B.Round(OnSea, X - 9.0, Y - 9.0, 18.0, 18.0, 9.0, None, bHot ? Gold : Warm.At(0.85), bHot ? 2.0 : 1.2);
					if (bHot) Named(OnName, X, Y - 18.0, P.Name, 8, true, Gold);
					B.Spot(X - 14.0, Y - 14.0, 28.0, 28.0, Name);
				}
				else if (!P.bMine && P.Kind != 'm' && P.bLive)
				{
					// (one of the other side's he knows of: a boat found, an escort in sight)
					if (!Where(P.X, P.Y, X, Y)) continue;
					B.Diamond(OnMark, X, Y, 4.0, Alarm);
					Named(OnName, X, Y - 15.0, P.Name, 8, false, Warm);
				}
			}
			if (!I.bAtt)
				for (const Seen& S : I.LastSeen)
				{
					double X = 0.0, Y = 0.0;
					if (I.Of(S.Id) || !Where(S.X, S.Y, X, Y)) continue;
					char Name[32];
					std::snprintf(Name, sizeof(Name), "aim:%d", S.Id);
					const bool bAim = Needs == "boat", bHot = bAim && B.Hot(Name);
					B.Round(OnSea, X - 7.0, Y - 7.0, 14.0, 14.0, 7.0, None, bHot ? Gold : Warm.At(0.6), 1.0);
					Named(OnName, X, Y - 15.0, "last seen", 7, false, Warm.At(0.8));
					if (bAim) B.Spot(X - 14.0, Y - 14.0, 28.0, 28.0, Name);
				}
		}

		// ---- The head: the dark, the count, the clock ---------------------------------------------------------------------
		void Head(Brush& B, Desk::Inner& I)
		{
			const double ClockW = 340.0, Wd = std::clamp(I.W - 2.0 * (ClockW + 24.0), 420.0, 660.0), X = (I.W - Wd) * 0.5, Y = 8.0, Ht = 52.0;
			B.Plate(OnDesk, X, Y, Wd, Ht);
			B.Say(OnDesk + 2, X + 14.0, Y + 16.0, I.bAtt ? "THE WOLF PACK" : "THE ESCORTS", 9, true, Gold);
			B.Say(OnDesk + 2, X + Wd * 0.5 + 40.0, Y + 16.0, B.Fit(I.DarkWords, 12, true, Wd - 190.0), 12, true, Pale, 0.5);
			const std::string Score = Count("Sunk", I.Sunk, I.Ships) + "   \xC2\xB7   " + Count("Boats lost", I.BoatsLost, I.Boats) + "   \xC2\xB7   " + Count("Escorts lost", I.EscortsLost, I.Escorts);
			B.Say(OnDesk + 2, X + Wd * 0.5, Y + 37.0, B.Fit(Score, 10, false, Wd - 24.0), 10, false, Cream.At(0.88), 0.5);

			// The clock: hold or run, the three speeds, and what the night's own tempo makes of them.
			const double Cx = I.W - 10.0 - ClockW;
			B.Plate(OnDesk, Cx, Y, ClockW, Ht);
			const bool bCard = I.CardUp();
			B.Button(OnDesk + 1, Cx + 12.0, Y + 6.0, 126.0, 22.0, "pause", I.bHeld ? "RESUME" : "PAUSE", 9, I.bHeld, bCard);
			double Bx = Cx + 144.0;
			for (const int S : { 1, 2, 4 })
			{
				char Name[16], Label[8];
				std::snprintf(Name, sizeof(Name), "speed:%d", S);
				std::snprintf(Label, sizeof(Label), "x%d", S);
				B.Button(OnDesk + 1, Bx, Y + 6.0, 58.0, 22.0, Name, Label, 9, !I.bHeld && I.Chosen == S, bCard);
				Bx += 62.0;
			}
			// (how much of the night a second of his brings, in his words: the night's own tempo times his speed)
			char Pace[120];
			const double Now = I.Rate * I.Chosen, Minutes = Now / 60.0;
			if (I.bHeld || bCard) std::snprintf(Pace, sizeof(Pace), "The clock is held.");
			else if (Now <= 1.01) std::snprintf(Pace, sizeof(Pace), "%s: real time", TempoWords(I.Tempo));
			else if (Now < 60.0) std::snprintf(Pace, sizeof(Pace), "%s: %.0f times real time", TempoWords(I.Tempo), Now);
			else if (Minutes < 10.0 && std::fabs(Minutes - std::round(Minutes)) > 0.05) std::snprintf(Pace, sizeof(Pace), "%s: %.1f minutes a second", TempoWords(I.Tempo), Minutes);
			else std::snprintf(Pace, sizeof(Pace), "%s: %.0f minute%s a second", TempoWords(I.Tempo), Minutes, std::lround(Minutes) == 1 ? "" : "s");
			B.Say(OnDesk + 2, Cx + ClockW * 0.5, Y + 40.0, Pace, 9, false, I.Tempo == "scene" && !I.bHeld ? Gold : SlateWord, 0.5);
		}

		// ---- The plan -----------------------------------------------------------------------------------------------------
		/** The standing plan's panel on the left; its foot. */
		double Plan(Brush& B, Desk::Inner& I, double Top)
		{
			const double X = 10.0, Wd = 292.0, In = 12.0, Room = Wd - 2.0 * In;
			const bool bOff = !I.Running();
			const size_t Under = B.Mark();
			double Y = Top + 18.0;
			const bool bRows = I.bSmart && I.bPlan && !I.Rows.empty();
			B.Say(OnDesk + 2, X + In, Y, bRows ? "YOUR PLAN" : "THE NIGHT", 10, true, Gold);
			if (bRows) B.Say(OnDesk + 2, X + Wd - In, Y, I.bByStaff ? "set by your staff" : "your own", 8, false, SlateWord, 1.0);
			Y += 16.0;
			if (bRows)
			{
				for (const Row& R : I.Rows)
				{
					B.Say(OnDesk + 2, X + In, Y + 4.0, R.Title, 8, true, SlateWord);
					Y += 14.0;
					const std::string* On = I.PickedOn(R.Key);
					for (const Choice& C : R.Choices)
					{
						B.Button(OnDesk + 1, X + In, Y, Room, 23.0, "plan:" + R.Key + ":" + C.Key, C.Label, 9, On && *On == C.Key, bOff);
						Y += 26.0;
					}
					Y += 5.0;
				}
				Y = B.Para(OnDesk + 2, X + In, Y + 6.0, I.PlanNote, 9, false, Cream.At(0.86), Room, 9) + 2.0;
				if (I.bGo) { B.Button(OnDesk + 1, X + In, Y, Room, 26.0, "go", I.Go.Label, 9, false, bOff, true); Y += 30.0; }
				if (I.bStaff) { B.Button(OnDesk + 1, X + In, Y, Room, 23.0, "staff", I.Staff.Label, 9, false, bOff); Y += 27.0; }
				B.Box(OnDesk + 1, X + In, Y + 3.0, Room, 1.0, Cream.At(0.16));
				Y += 10.0;
			}
			if (I.bAsksHand)
			{
				B.Say(OnDesk + 2, X + In, Y + 8.0, "Hand the rest of the night to your staff?", 9, true, Pale);
				Y += 20.0;
				B.Button(OnDesk + 1, X + In, Y, Room * 0.5 - 3.0, 24.0, "yes", "YES, HAND IT OVER", 8, false, bOff, true);
				B.Button(OnDesk + 1, X + In + Room * 0.5 + 3.0, Y, Room * 0.5 - 3.0, 24.0, "no", "NO, FIGHT ON", 8, false, bOff);
				Y += 28.0;
			}
			else if (!I.Hand.Label.empty())
			{
				B.Button(OnDesk + 1, X + In, Y, Room, 23.0, "hand", I.Hand.Label, 8, false, bOff);
				Y += 27.0;
			}
			Y += 6.0;
			B.Plate(OnDesk, X, Top, Wd, Y - Top, Under);
			return Y;
		}

		// ---- His boats or escorts: the cards along the foot ---------------------------------------------------------------
		/** The cards' top. */
		double Tray(Brush& B, Desk::Inner& I)
		{
			std::vector<const Piece*> Mine0;
			for (const Piece& P : I.Pieces)
				if (I.Mine(P)) Mine0.push_back(&P);
			if (Mine0.empty()) return I.H - 8.0;
			const double Gap = 4.0, Room = I.W - 20.0, ChipH = 34.0;
			const size_t N = Mine0.size();
			const size_t PerRow = std::max<size_t>(1, std::min(N, static_cast<size_t>((Room + Gap) / (84.0 + Gap))));
			const size_t RowsN = (N + PerRow - 1) / PerRow;
			const double ChipW = std::min(168.0, (Room + Gap) / static_cast<double>(PerRow) - Gap);
			const double Top = I.H - 8.0 - static_cast<double>(RowsN) * (ChipH + Gap) + Gap;
			for (size_t K = 0; K < N; ++K)
			{
				const Piece& P = *Mine0[K];
				const size_t RowAt = K / PerRow, InRow = std::min(PerRow, N - RowAt * PerRow);
				const double RowW = static_cast<double>(InRow) * (ChipW + Gap) - Gap;
				const double X = (I.W - RowW) * 0.5 + static_cast<double>(K % PerRow) * (ChipW + Gap), Y = Top + static_cast<double>(RowAt) * (ChipH + Gap);
				char Name[32];
				std::snprintf(Name, sizeof(Name), "pick:%d", P.Id);
				const bool bHand = std::find(I.InHand.begin(), I.InHand.end(), P.Id) != I.InHand.end(), bOut = !P.bLive || P.Tone == "out", bHot = B.Hot(Name) && P.bLive;
				const Ink Edge = bHand ? Gold : P.Tone == "alarm" ? Alarm.At(0.95) : P.Tone == "busy" ? Gold.At(0.6) : Cream.At(bOut ? 0.1 : bHot ? 0.6 : 0.26);
				B.Round(OnDesk, X, Y, ChipW, ChipH, 4.0, bHand ? InHandFill : Dark.At(bOut ? 0.4 : bHot ? 0.86 : 0.72), Edge, bHand ? 1.6 : 1.0);
				// (a piece that stands for several escorts says how many are left of it: "Escort 4" alone would read as one ship
				// under a head that counts 45)
				double NameRoom = ChipW - 20.0;
				if (P.Ships0 > 1 && P.bLive)
				{
					char Count[24];
					if (ChipW >= 100.0) std::snprintf(Count, sizeof(Count), P.Ships == 1 ? "%d ship" : "%d ships", P.Ships);
					else std::snprintf(Count, sizeof(Count), "x%d", P.Ships);
					const double CountW = B.Wide(Count, 8, false);
					B.Say(OnDesk + 2, X + ChipW - 17.0 - CountW, Y + 11.0, Count, 8, false, Cream.At(0.7));
					NameRoom -= CountW + 5.0;
				}
				B.Say(OnDesk + 2, X + 7.0, Y + 11.0, B.Fit(P.Name, 9, true, NameRoom), 9, true, (bHand ? Gold : Pale).At(bOut ? 0.45 : 1.0));
				B.Say(OnDesk + 2, X + 7.0, Y + 24.0, B.Fit(P.Brief, 8, false, ChipW - 12.0), 8, false, (P.Tone == "alarm" ? Warm : Cream).At(bOut ? 0.4 : 0.8));
				// (under an order of his own: a small gold mark, so that he sees whom he took from her captain)
				if (!P.Under.empty() && P.bLive) B.Diamond(OnDesk + 1, X + ChipW - 9.0, Y + 10.0, 3.0, Gold);
				B.Spot(X, Y, ChipW, ChipH, Name, !P.bLive);
			}
			return Top;
		}

		// ---- The piece in hand, and its orders ----------------------------------------------------------------------------
		/** Its foot. */
		double Orders(Brush& B, Desk::Inner& I, double Top)
		{
			const double Wd = 340.0, X = I.W - 10.0 - Wd, In = 12.0, Room = Wd - 2.0 * In;
			const size_t Under = B.Mark();
			double Y = Top + 18.0;
			std::vector<const Piece*> Hand;
			for (const int Id : I.InHand)
				if (const Piece* P = I.Of(Id)) Hand.push_back(P);
			if (Hand.empty())
			{
				Y = B.Para(OnDesk + 2, X + In, Y, I.bAtt ? "Click one of your boats below to give her orders. Until you do, each captain fights by the plan."
					: "Click one of your escorts below to give it orders. Until you do, the screen follows the plan.", 9, false, Cream.At(0.8), Room) + 2.0;
				B.Plate(OnDesk, X, Top, Wd, Y - Top, Under);
				return Y;
			}
			char Many[48];
			std::snprintf(Many, sizeof(Many), "%d %s in hand", static_cast<int>(Hand.size()), I.bAtt ? "boats" : "escorts");
			B.Say(OnDesk + 2, X + In, Y, Hand.size() == 1 ? B.Fit(Hand[0]->Name, 11, true, Room - 30.0) : std::string(Many), 11, true, Gold);
			B.Button(OnDesk + 1, X + Wd - In - 22.0, Top + 7.0, 22.0, 20.0, "none", "x", 9, false, false);
			Y += 18.0;
			Y = B.Para(OnDesk + 2, X + In, Y, Hand[0]->Line, 9, false, Cream.At(0.9), Room, 4) + 4.0;
			const bool bOff = !I.Running();
			const double Half = (Room - 6.0) * 0.5;
			for (size_t K = 0; K < I.Orders.size(); ++K)
			{
				const Order& O = I.Orders[K];
				const double Bx = X + In + (K % 2 ? Half + 6.0 : 0.0);
				B.Button(OnDesk + 1, Bx, Y, Half, 24.0, "order:" + O.Key, O.Label, 8, I.Pointing == O.Key, bOff || I.Able(O.Key).empty());
				if (K % 2 || K + 1 == I.Orders.size()) Y += 27.0;
			}
			Y += 4.0;
			B.Plate(OnDesk, X, Top, Wd, Y - Top, Under);
			return Y;
		}

		// ---- What a button under the pointer does, in a line or two ---------------------------------------------------------
		void Tip(Brush& B, Desk::Inner& I, double Foot)
		{
			std::string Says;
			bool bNo = false;
			if (!I.Pointing.empty())
			{
				if (I.bMay) Says = "Order given. Click a ship of the convoy to name the target, or carry on and her captain picks one.";
				else Says = std::string(PointWords(I.Wants())) + " Esc: never mind.";
			}
			else if (I.Hot.empty() || I.CardUp()) return;
			else if (Starts(I.Hot, "plan:"))
			{
				const size_t Cut = I.Hot.find(':', 5);
				for (const Row& R : I.Rows)
					if (Cut != std::string::npos && R.Key == I.Hot.substr(5, Cut - 5))
						for (const Choice& C : R.Choices)
							if (C.Key == I.Hot.substr(Cut + 1)) Says = C.Tip;
			}
			else if (I.Hot == "go") Says = I.Go.Tip;
			else if (I.Hot == "staff") Says = I.Staff.Tip;
			else if (I.Hot == "hand" || I.Hot == "yes") Says = I.Hand.Tip;
			else if (I.Hot == "pause") Says = "Space holds the clock or lets it run. You can give every order while it is held.";
			else if (Starts(I.Hot, "speed:")) Says = "The night keeps its own pace: quiet hours fly by, and it slows to real time when torpedoes run. These buttons speed all of it up.";
			else if (Starts(I.Hot, "order:"))
			{
				if (const Order* O = I.OrderOf(I.Hot.substr(6)))
				{
					Says = O->Tip;
					// (none in hand can: the first one's own reason)
					if (I.Able(O->Key).empty())
						for (const int Id : I.InHand)
							if (const Piece* P = I.Of(Id))
								if (const std::string* Why = P->Why(O->Key)) { Says = *Why; bNo = true; break; }
				}
			}
			if (Says.empty()) return;
			const double Wd = std::min(560.0, I.W - 40.0), Room = Wd - 28.0;
			const double Ht = B.ParaHigh(Says, 9, false, Room, 3) + 14.0, X = (I.W - Wd) * 0.5, Y = Foot - 10.0 - Ht;
			B.Round(OnTip, X, Y, Wd, Ht, 6.0, Ink{ 0x2B2312, 0.92f }, (bNo ? Alarm : Gold).At(0.75), 1.2);
			B.Para(OnTip + 1, X + Wd * 0.5, Y + 14.0, Says, 9, false, bNo ? Warm : Cream, Room, 3, 0.5);
		}

		// ---- What the night has just told him -----------------------------------------------------------------------------
		void Told(Brush& B, Desk::Inner& I, double Top, double Foot)
		{
			const double Step = 15.0, X = 16.0, Room = std::min(460.0, I.W * 0.36);
			std::vector<const News*> Show;
			for (size_t K = I.Log.size(); K-- > 0 && Show.size() < 5;)
				if (I.Log[K].Age < 45.0) Show.push_back(&I.Log[K]);
			while (!Show.empty() && Foot - 6.0 - static_cast<double>(Show.size()) * Step < Top + 6.0) Show.pop_back();
			double Y = Foot - 12.0;
			for (const News* N : Show)
			{
				const double A = N->Age > 38.0 ? std::max(0.0, (45.0 - N->Age) / 7.0) : 1.0;
				B.SayBare(OnDesk, X, Y, B.Fit(N->Text, 9, false, Room), 9, false, (N->bAlarm ? Warm : Cream).At(0.92 * A));
				Y -= Step;
			}
		}

		// ---- The cards ------------------------------------------------------------------------------------------------------
		void Shade(Brush& B, Desk::Inner& I)
		{
			B.Box(OnCard, 0.0, 0.0, I.W, I.H, Night.At(0.5));
			B.Spot(0.0, 0.0, I.W, I.H, "shade", true);
		}
		void OpenCard(Brush& B, Desk::Inner& I)
		{
			Shade(B, I);
			const double Wd = std::min(600.0, I.W - 40.0), In = 28.0, Room = Wd - 2.0 * In;
			double Ht = 30.0 + 16.0 + 30.0 + 20.0;
			for (const std::string& L : I.HeadLines) Ht += B.ParaHigh(L, 10, false, Room) + 4.0;
			const std::string How = "The quiet hours of the night pass in seconds. When a torpedo runs or the depth charges go down, the clock slows to real time so that you can watch. Your staff has a plan ready, and you can change it at any moment.";
			Ht += 8.0 + B.ParaHigh(How, 9, false, Room) + 16.0 + 34.0 + 24.0;
			const double X = (I.W - Wd) * 0.5, Y0 = std::max(20.0, (I.H - Ht) * 0.5);
			B.Round(OnCard + 1, X, Y0, Wd, Ht, 8.0, Dark.At(0.94), Gold.At(0.55), 1.2);
			double Y = Y0 + 30.0;
			B.Say(OnCard + 2, X + In, Y, I.bAtt ? "YOU COMMAND THE WOLF PACK" : "YOU COMMAND THE ESCORTS", 9, true, Gold);
			Y += 26.0;
			B.Say(OnCard + 2, X + In, Y, B.Fit(I.Title, 18, true, Room), 18, true, Pale);
			Y += 26.0;
			B.Say(OnCard + 2, X + In, Y, B.Fit(I.Date + "  \xC2\xB7  " + I.Zone, 10, false, Room), 10, false, SlateWord);
			Y += 24.0;
			for (const std::string& L : I.HeadLines) Y = B.Para(OnCard + 2, X + In, Y, L, 10, false, Cream, Room) + 4.0;
			Y = B.Para(OnCard + 2, X + In, Y + 8.0, How, 9, false, Cream.At(0.72), Room) + 12.0;
			B.Button(OnCard + 2, X + (Wd - 180.0) * 0.5, Y, 180.0, 34.0, "begin", "BEGIN THE NIGHT", 10, false, false, true);
		}
		void EndCard(Brush& B, Desk::Inner& I)
		{
			Shade(B, I);
			const Desk::Inner::After& A = I.Card;
			const double Wd = std::min(640.0, I.W - 40.0), In = 28.0, Room = Wd - 2.0 * In;
			double Ht = 30.0 + 24.0 + 26.0;
			if (I.bFailed) Ht += 40.0;
			else
			{
				Ht += B.ParaHigh(A.Headline, 11, true, Room) + 10.0;
				for (const std::string& L : A.Lines) Ht += B.ParaHigh(L, 10, false, Room) + 3.0;
				Ht += 6.0;
				for (const std::string& L : A.Facts) Ht += B.ParaHigh(L, 10, false, Room) + 3.0;
				if (!A.Staff.empty()) Ht += 8.0 + B.ParaHigh(A.Staff, 9, false, Room);
			}
			Ht += 18.0 + 34.0 + 22.0;
			const double X = (I.W - Wd) * 0.5, Y0 = std::max(12.0, (I.H - Ht) * 0.5);
			B.Round(OnCard + 1, X, Y0, Wd, Ht, 8.0, Dark.At(0.95), (I.bFailed || !A.bWon ? Slate : Gold).At(0.6), 1.2);
			double Y = Y0 + 30.0;
			if (I.bFailed)
			{
				B.Say(OnCard + 2, X + In, Y, "THE NIGHT COULD NOT BE FOUGHT", 9, true, Warm);
				Y += 28.0;
				Y = B.Para(OnCard + 2, X + In, Y, "Something went wrong in the game's rules. Nothing is lost: the night is settled as if you had left it to your staff.", 10, false, Cream, Room) + 14.0;
			}
			else
			{
				B.Say(OnCard + 2, X + In, Y, B.Fit(A.Kicker, 9, true, Room - 150.0), 9, true, SlateWord);
				B.Say(OnCard + 2, X + Wd - In, Y, A.Level, 10, true, A.bWon ? Gold : Warm, 1.0);
				Y += 24.0;
				B.Say(OnCard + 2, X + In, Y, B.Fit(A.Title, 16, true, Room), 16, true, Pale);
				Y += 28.0;
				Y = B.Para(OnCard + 2, X + In, Y, A.Headline, 11, true, A.bWon ? Gold : Pale, Room) + 10.0;
				for (const std::string& L : A.Lines) Y = B.Para(OnCard + 2, X + In, Y, L, 10, false, Cream, Room) + 3.0;
				Y += 6.0;
				for (const std::string& L : A.Facts) Y = B.Para(OnCard + 2, X + In, Y, L, 10, false, SlateWord, Room) + 3.0;
				if (!A.Staff.empty()) Y = B.Para(OnCard + 2, X + In, Y + 8.0, A.Staff, 9, false, Cream.At(0.72), Room);
				Y += 12.0;
			}
			B.Button(OnCard + 2, X + (Wd - 160.0) * 0.5, Y, 160.0, 34.0, "continue", "CONTINUE", 10, false, false, true);
		}
	}

	// ---- The desk ---------------------------------------------------------------------------------------------------------

	Desk::Desk() : In(std::make_unique<Inner>()) {}
	Desk::~Desk() = default;
	Desk::Desk(Desk&&) noexcept = default;
	Desk& Desk::operator=(Desk&&) noexcept = default;

	void Desk::Begin(const Json& Opened)
	{
		// (the screen's room and its measure stay: they are the window's, not the night's)
		const double W = In->W, H = In->H, Scale = In->Scale;
		std::unique_ptr<Inner> Fresh = std::make_unique<Inner>();
		Fresh->W = W;
		Fresh->H = H;
		Fresh->Scale = Scale;
		In = std::move(Fresh);
		Inner& I = *In;
		const Json& Head = Opened["head"];
		const Json& Look = Opened["look"]["desk"];
		I.bOpen = Opened["view"].IsObject();
		I.bAtt = Head["role"].Str("att") != "def";
		I.bSmart = Head["smart"].Truth();
		I.Title = Head["title"].Str("");
		I.Date = Head["date"].Str("");
		I.Zone = Head["zoneName"].Str("");
		for (size_t K = 0; K < Head["lines"].Count(); ++K) I.HeadLines.push_back(Head["lines"].At(K).Str(""));
		for (size_t K = 0; K < Look["plan"].Count(); ++K)
		{
			const Json& R = Look["plan"].At(K);
			Row Next{ R["key"].Str(""), R["title"].Str(""), {} };
			for (size_t C = 0; C < R["options"].Count(); ++C) Next.Choices.push_back(ChoiceOf(R["options"].At(C)));
			if (!Next.Key.empty()) I.Rows.push_back(std::move(Next));
		}
		I.Go = ChoiceOf(Look["go"]);
		I.Staff = ChoiceOf(Look["staff"]);
		I.Hand = ChoiceOf(Look["hand"]);
		for (size_t K = 0; K < Look["orders"].Count(); ++K)
		{
			const Json& O = Look["orders"].At(K);
			if (!O["cmd"].IsObject() || O["key"].Str("").empty()) continue;
			I.Orders.push_back(Order{ O["key"].Str(""), O["label"].Str(""), O["tip"].Str(""), O["needs"].Str(""), O["may"].Str(""), O["cmd"] });
		}
		if (I.bOpen) Take(Opened["view"]);
	}

	void Desk::Take(const Json& View)
	{
		Inner& I = *In;
		if (!View.IsObject()) return;
		const std::string Me = View["me"].Str(I.bAtt ? "att" : "def");
		const Json& C = View["convoy"];
		I.Pieces.clear();
		const Json& U = View["units"];
		for (size_t K = 0; K < U.Count(); ++K)
		{
			const Json& Q = U.At(K);
			Piece P;
			P.Id = Q["id"].Int(-1);
			if (P.Id < 0) continue;
			P.bMine = Q["side"].Str("") == Me;
			const std::string Kind = Q["kind"].Str("mv"), State = Q["state"].Str("steady");
			P.Kind = Kind == "ss" ? 's' : Kind == "dd" ? 'd' : 'm';
			P.Name = Q["name"].Str("");
			P.X = Q["x"].Num();
			P.Y = Q["y"].Num();
			P.bSunk = State == "gone";
			P.bLive = State != "gone" && State != "withdrawn";
			if (P.Kind == 'd')
			{
				P.Ships0 = std::clamp(Q["extra"]["ships0"].Int(1), 1, 99);
				P.Ships = std::clamp(Q["extra"]["ships"].Int(P.Ships0), 0, P.Ships0);
			}
			const Json& Mine0 = C["pieces"][std::to_string(P.Id)];
			if (Mine0.IsObject())
			{
				P.Line = Mine0["line"].Str("");
				P.Brief = Mine0["brief"].Str("");
				P.Tone = Mine0["tone"].Str("calm");
				P.Under = Mine0["order"].Str("");
				const Json& No = Mine0["no"];
				for (size_t N = 0; N < No.Keys.size() && N < No.Values.size(); ++N) P.No.emplace_back(No.Keys[N], No.Values[N].Str(""));
				// (a boat still on her way to the convoy, or gone home, takes no order)
				if (P.Tone == "out") P.bLive = false;
			}
			I.Pieces.push_back(std::move(P));
		}
		I.LastSeen.clear();
		for (size_t K = 0; K < View["lastSeen"].Count(); ++K)
		{
			const Json& S = View["lastSeen"].At(K);
			if (S["id"].IsNumber()) I.LastSeen.push_back(Seen{ S["id"].Int(-1), S["x"].Num(), S["y"].Num() });
		}
		if (C["at"].IsObject())
		{
			I.ConvoyX = C["at"]["x"].Num(I.ConvoyX);
			I.ConvoyY = C["at"]["y"].Num(I.ConvoyY);
			I.HalfW = std::clamp(C["at"]["halfW"].Num(I.HalfW), 100.0, 40000.0);
			I.HalfL = std::clamp(C["at"]["halfL"].Num(I.HalfL), 100.0, 40000.0);
		}
		I.DarkWords = C["dark"]["words"].Str("");
		I.End = C["end"].Str("run");
		I.EndWords = C["endWords"].Str("");
		I.Tempo = C["pace"]["tempo"].Str("quiet");
		I.Rate = C["pace"]["rate"].Num(600.0);
		const Json& S = C["score"];
		I.Sunk = S["sunk"].Int();
		I.Ships = S["ships"].Int();
		I.BoatsLost = S["boatsLost"].Int();
		I.Boats = S["boats"].Int();
		I.EscortsLost = S["escortsLost"].Int();
		I.Escorts = S["escorts"].Int();
		const Json& P = C["plan"];
		I.bPlan = P.IsObject();
		I.bByStaff = P["by"].Str("staff") != "player";
		I.PlanNote = P["note"].Str("");
		I.bGo = P["go"].Truth();
		I.bStaff = P["staff"].Truth();
		I.Picked.clear();
		for (size_t K = 0; K < P["picked"].Keys.size() && K < P["picked"].Values.size(); ++K) I.Picked.emplace_back(P["picked"].Keys[K], P["picked"].Values[K].Str(""));
		I.bOver = !View["over"].IsNull();
		const Json& E = View["events"];
		for (size_t K = 0; K < E.Count(); ++K)
		{
			const std::string Text = E.At(K)["text"].Str(""), What = E.At(K)["what"].Str("");
			if (Text.empty()) continue;
			// (an order the rules did not take is told in their own words, in the colour of bad news)
			const Json& Ok = E.At(K)["extra"]["ok"];
			const bool bRefused = What == "sea:order" && Ok.Kind == Json::Type::Bool && !Ok.Flag;
			I.Log.push_back(News{ Text, 0.0, bRefused || What == "sea:torpedoHit" || What == "sea:sunk" || What == "sea:depthChargeHit" || What == "sea:gunHit" });
		}
		if (I.Log.size() > 40) I.Log.erase(I.Log.begin(), I.Log.end() - 40);
		// (what he held that is gone, and what he was about to do in a night that has ended)
		I.InHand.erase(std::remove_if(I.InHand.begin(), I.InHand.end(), [&I](int Id) { const Piece* Q = I.Of(Id); return !Q || !Q->bLive; }), I.InHand.end());
		if (I.End != "run") { I.Drop(); I.bAsksHand = false; }
		if (!I.Pointing.empty() && (!I.OrderOf(I.Pointing) || I.Pointers().empty())) I.Drop();
	}

	void Desk::Ended(const Json& End)
	{
		Inner& I = *In;
		const Json& A = End["after"];
		if (!A.IsObject()) { Failed(); return; }
		I.bEnded = true;
		I.bWaiting = false;
		I.Card.Kicker = A["kicker"].Str("");
		I.Card.Title = A["title"].Str("");
		I.Card.Level = A["level"].Str("");
		I.Card.Headline = A["headline"].Str("");
		I.Card.Staff = A["staff"].Str("");
		I.Card.bWon = A["won"].Truth();
		I.Card.Lines.clear();
		I.Card.Facts.clear();
		for (size_t K = 0; K < A["lines"].Count(); ++K) I.Card.Lines.push_back(A["lines"].At(K).Str(""));
		for (size_t K = 0; K < A["facts"].Count(); ++K) I.Card.Facts.push_back(A["facts"].At(K).Str(""));
		I.Drop();
		I.InHand.clear();
	}

	void Desk::Failed()
	{
		In->bFailed = true;
		In->bOpen = true;
		In->bWaiting = false;
		In->Drop();
	}

	bool Desk::Over() const { return In->bOver && !In->bEnded && !In->bFailed; }
	bool Desk::Closing() const { return In->bOver || In->bEnded || In->bFailed; }
	bool Desk::Closed() const { return In->bClosed; }
	bool Desk::Waiting() const { return In->bWaiting; }

	void Desk::See(double RealSeconds, const Lens& Through, double Wide, double High, double Scale)
	{
		Inner& I = *In;
		const double Real = std::clamp(RealSeconds, 0.0, 1.0);
		I.SincePick += Real;
		I.SinceMay += Real;
		if (I.bMay && I.SinceMay > 12.0) I.Drop();
		for (News& N : I.Log) N.Age += Real;
		I.Through = Through;
		Room(Wide, High, Scale);
	}

	void Desk::Room(double Wide, double High, double Scale)
	{
		if (Wide > 0.0 && High > 0.0) { In->W = Wide; In->H = High; }
		if (Scale > 0.0) In->Scale = Scale;
	}

	void Desk::SetMeasure(SeaAdmiral::Measure How)
	{
		In->Book.SetMeasure(std::move(How));
		In->bMeasure = true;
		In->MeasuredAt = In->Scale;
	}

	bool Desk::NeedsMeasure() const { return !In->bMeasure || In->MeasuredAt != In->Scale; }

	const Sheet& Desk::Paint()
	{
		Inner& I = *In;
		if (I.Book.Size() + 400 > WordBook::Most) I.Book.Forget();
		I.Page.Clear();
		I.Page.Wide = I.W;
		I.Page.High = I.H;
		I.Page.Book = &I.Book;
		if (!I.bOpen) return I.Page;
		Brush B(I);
		const double Top = 68.0;
		Head(B, I);
		const double Foot = Tray(B, I);
		const double PlanFoot = Plan(B, I, Top), OrdersFoot = Orders(B, I, Top);
		std::vector<Clear> Kept{ Clear{ 0.0, Top - 8.0, 310.0, PlanFoot + 4.0 }, Clear{ I.W - 358.0, Top - 8.0, I.W, OrdersFoot + 4.0 }, Clear{ 0.0, Foot - 5.0 * 15.0 - 14.0, std::min(480.0, I.W * 0.36) + 24.0, Foot } };
		Clear Chart{ 0.0, 0.0, 0.0, 0.0 };
		if (Plot(B, I, OrdersFoot, Foot, Chart)) Kept.push_back(Chart);
		Sea(B, I, Top, Foot, Kept);
		Told(B, I, PlanFoot, Foot);
		Tip(B, I, Foot);
		if (!I.CardUp() && I.End != "run" && !I.EndWords.empty())
		{
			// (handed over, or dawn: the staff's count is being finished)
			const double Wd = std::min(620.0, I.W - 40.0), Ht = B.ParaHigh(I.EndWords, 11, true, Wd - 36.0) + 22.0, X = (I.W - Wd) * 0.5, Y = I.H * 0.3;
			B.Round(OnTip, X, Y, Wd, Ht, 8.0, Dark.At(0.9), Gold.At(0.6), 1.2);
			B.Para(OnTip + 1, X + Wd * 0.5, Y + 19.0, I.EndWords, 11, true, Pale, Wd - 36.0, 4, 0.5);
		}
		if (I.bEnded || I.bFailed) EndCard(B, I);
		else if (I.bWaiting) OpenCard(B, I);
		B.Done();
		// (the pointer's own button, for the next frame's hover, and its form)
		I.Point0();
		I.Page.Pointer = !I.Pointing.empty() && !I.CardUp() ? 2 : !I.Hot.empty() && !I.bHotOff && (I.Hot != "plot" || I.ChartHot >= 0) ? 1 : 0;
		return I.Page;
	}

	bool Desk::Key(const std::string& Name, bool bDown, bool /*bShift*/, bool bChord, bool bRepeat)
	{
		Inner& I = *In;
		if (!I.bOpen || I.bClosed || bChord) return false;
		const bool bOurs = Name == "Space" || Name == "Enter" || Name == "Esc" || Name == "Tab" || Name == "1" || Name == "2" || Name == "4";
		if (!bOurs) return false;
		if (!bDown || bRepeat) return true;
		if (I.bEnded || I.bFailed) return Name == "Enter" || Name == "Space" ? Press("continue") : true;
		if (I.bWaiting) return Name == "Enter" || Name == "Space" ? Press("begin") : true;
		if (Name == "Space") return Press("pause");
		if (Name == "1" || Name == "2" || Name == "4") return Press("speed:" + Name);
		if (Name == "Tab") { Press("next"); return true; }
		if (Name == "Esc")
		{
			if (I.bAsksHand) { I.bAsksHand = false; return true; }
			if (!I.Pointing.empty()) { I.Drop(); return true; }
			if (!I.InHand.empty()) { I.InHand.clear(); return true; }
			return false;
		}
		if (Name == "Enter") return I.bAsksHand ? Press("yes") : false;
		return false;
	}

	bool Desk::Down(int Button, double X, double Y, bool bShift, bool /*bChord*/)
	{
		Inner& I = *In;
		if (Button < 0 || Button > 1 || !I.bOpen || I.bClosed) return false;
		I.Px = X;
		I.Py = Y;
		I.bPointer = true;
		bool bTaken = false;
		if (Button == 1)
		{
			if (I.CardUp()) bTaken = true;
			else if (!I.Pointing.empty()) { I.Drop(); bTaken = true; }
			else if (const SeaAdmiral::Spot* S = I.Under(X, Y))
			{
				const std::string Name = I.Book.Text(S->Name);
				// (on the plot the right button orders as on the sea, and the click is the desk's either way)
				if (Name == "plot") { I.Plainly(X, Y, true); bTaken = true; }
				else bTaken = !Starts(Name, "pick:") && !Starts(Name, "aim:") ? true : I.Plainly(X, Y, false);
			}
			else bTaken = I.Plainly(X, Y, false);
		}
		else if (const SeaAdmiral::Spot* S = I.Under(X, Y))
		{
			bTaken = true;
			if (!S->bOff)
			{
				const std::string Name = I.Book.Text(S->Name);
				if (Name == "plot")
				{
					// (pointing for an order: what the plot shows there; else one of his own, taken in hand)
					if (!I.Pointing.empty())
					{
						const bool bWas = I.bMay, bFound = I.PointAt(X, Y, true);
						if (bWas && !bFound) I.Drop();
					}
					else if (const int Id = I.Near(X, Y, "mine", true); Id >= 0) I.Take(Id, bShift);
				}
				else if (bShift && Starts(Name, "pick:")) I.Press("also:" + Name.substr(5));
				else I.Press(Name);
			}
		}
		else if (I.CardUp()) bTaken = true;
		else if (!I.Pointing.empty())
		{
			// (pointing for an order that needs a place, the click is the desk's whatever it found; one already given only
			// takes a click that names a ship, and any other ends it and is the camera's)
			const bool bWas = I.bMay, bFound = I.PointAt(X, Y, false);
			if (bWas && !bFound) I.Drop();
			bTaken = !bWas || bFound;
		}
		I.bTook[Button] = bTaken;
		return bTaken;
	}

	void Desk::Move(double X, double Y)
	{
		In->Px = X;
		In->Py = Y;
		In->bPointer = true;
		In->Point0();
	}

	bool Desk::Up(int Button, double X, double Y)
	{
		if (Button < 0 || Button > 1) return false;
		In->Px = X;
		In->Py = Y;
		const bool bWas = In->bTook[Button];
		In->bTook[Button] = false;
		return bWas;
	}

	bool Desk::Wheel(double /*X*/, double /*Y*/, double /*Notches*/) { return In->CardUp() && In->bOpen && !In->bClosed; }

	void Desk::Leave()
	{
		In->bPointer = false;
		In->Hot.clear();
		In->bTook[0] = In->bTook[1] = false;
	}

	bool Desk::Press(const std::string& Button) { return In->Press(Button); }

	std::vector<std::string> Desk::TakeOrders()
	{
		std::vector<std::string> Out;
		Out.swap(In->Out);
		return Out;
	}

	void Desk::Answered(bool bOk)
	{
		// (refused: the rules say why in the next view's own words, sea:order; the desk only ticks)
		if (!bOk) In->Sound("tick");
	}

	double Desk::Speed() const { return In->CardUp() || In->bHeld || !In->bOpen ? 0.0 : In->Chosen; }

	bool Desk::TakeSpeed(double& To)
	{
		// (the night's end given, the rules have closed it: there is no clock to set any more)
		if (In->bEnded || In->bFailed || In->bClosed) return false;
		const double Now = Speed();
		if (Now == In->SpeedSaid) return false;
		In->SpeedSaid = Now;
		To = Now;
		return true;
	}

	std::vector<int> Desk::InHand() const { return In->InHand; }

	bool Desk::TakeLook(double& X, double& Y)
	{
		if (!In->bLook) return false;
		In->bLook = false;
		X = In->LookX;
		Y = In->LookY;
		return true;
	}

	std::vector<std::string> Desk::TakeSounds()
	{
		std::vector<std::string> Out;
		Out.swap(In->Sounds);
		return Out;
	}

	int Desk::Side() const { return In->bAtt ? 0 : 1; }
}
