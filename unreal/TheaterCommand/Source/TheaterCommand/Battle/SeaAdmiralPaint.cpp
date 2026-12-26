#include "Battle/SeaAdmiralPaint.h"

#include "Battle/SeaAdmiralInner.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

/**
 * The admiral's screen, laid out (Battle/SeaAdmiralPaint.h): what stands where, in what words and colours. The desk
 * (SeaAdmiral.cpp) knows what is so; this file only says how it looks. The sea is the picture: all that stands over it is
 * slim, dark and warm, and steps back when nothing is asked of it.
 */
namespace SeaAdmiral
{
	// ---- The words, once each --------------------------------------------------------------------------------------------

	int WordBook::Of(std::string_view Line)
	{
		Asked.assign(Line.data(), Line.size());
		const auto Known = Index.find(Asked);
		if (Known != Index.end()) return Known->second;
		const int N = static_cast<int>(Lines.size());
		Lines.emplace_back();
		Lines.back().Text = Asked;
		Index.emplace(Asked, N);
		return N;
	}

	const std::string& WordBook::Text(int Word) const
	{
		static const std::string None;
		return Word >= 0 && Word < static_cast<int>(Lines.size()) ? Lines[static_cast<size_t>(Word)].Text : None;
	}

	double WordBook::Wide(int Word, int Points, bool bBold)
	{
		if (Word < 0 || Word >= static_cast<int>(Lines.size())) return 0.0;
		Entry& E = Lines[static_cast<size_t>(Word)];
		const int Key = Points + (bBold ? 100 : 0);
		for (const auto& Known : E.Wide)
			if (Known.first == Key) return Known.second;
		const double Got = How ? How(E.Text, Points, bBold) : ReckonedWide(E.Text, Points, bBold);
		E.Wide.emplace_back(Key, static_cast<float>(Got));
		return Got;
	}

	void WordBook::SetMeasure(Measure NewHow)
	{
		How = std::move(NewHow);
		for (Entry& E : Lines) E.Wide.clear();
	}

	void WordBook::Forget()
	{
		Lines.clear();
		Index.clear();
		Turned = NextTurn();
	}

	int WordBook::NextTurn()
	{
		static int Last = 0;
		return ++Last;
	}

	double ReckonedWide(const std::string& Words, int Points, bool bBold)
	{
		// The printable letters' widths in 2048ths of the letter's size, from the space on.
		static const short W[95] = { 507, 527, 655, 1261, 1150, 1500, 1273, 357, 700, 712, 882, 1161, 402, 565, 539, 844, 1150, 1150, 1150, 1150, 1150, 1150, 1150, 1150, 1150, 1150,
			496, 433, 1041, 1124, 1070, 967, 1839, 1336, 1275, 1333, 1343, 1164, 1132, 1395, 1460, 557, 1130, 1284, 1102, 1788, 1460, 1408, 1292, 1408, 1261, 1215, 1222, 1328, 1303, 1817,
			1284, 1230, 1226, 543, 840, 543, 856, 924, 633, 1114, 1149, 1072, 1155, 1085, 711, 1149, 1128, 497, 489, 1038, 497, 1795, 1131, 1168, 1149, 1164, 693, 1056, 669, 1129, 992, 1538,
			1015, 969, 1015, 693, 499, 693, 1392 };
		double Sum = 0.0;
		for (const char C : Words)
		{
			const unsigned char U = static_cast<unsigned char>(C);
			if (U >= 32 && U < 127) Sum += W[U - 32];
			else if (U >= 0xC0) Sum += 1150.0; // the first byte of a letter beyond them: as wide as a figure
		}
		return Sum / 2048.0 * Points * 4.0 / 3.0 * (bBold ? 1.045 : 1.012);
	}

	void Sheet::Clear()
	{
		Items.clear();
		Points.clear();
		Spots.clear();
		Pointer = 0;
	}

	namespace PaintInside
	{
		constexpr Ink Gold{ 0xC9A24A, 1.0f }, Slate{ 0x8FA0B2, 1.0f }, Pale{ 0xEFE6CF, 1.0f }, Cream{ 0xEDE6D6, 1.0f }, Dark{ 0x14110C, 1.0f }, Night{ 0x0B1822, 1.0f }, Alarm{ 0xD9694A, 1.0f }, White{ 0xFFFFFF, 1.0f };
		/** Enemy words on a dark plate: the bar's slate is too dim to read by. */
		constexpr Ink SlateWord{ 0xC3CEDA, 1.0f };
		constexpr float PlateA = 0.58f;

		/** What stands over what (Item::Layer): the sea's marks, the tags, the desk, the words over it, the cards. */
		enum Over0 : int { OnSea = 0, OnTag = 4, OnDesk = 10, OnTip = 20, OnCard = 28 };

		/** Lays things on the sheet in the desk's own measure. */
		class Brush
		{
		public:
			explicit Brush(Desk::Inner& Of) : I(Of), G(Of.Grow) {}

			/** All that is laid next is this much there (the film's desk coming and going). */
			double Fade = 1.0;

			void Box(int L, double X, double Y, double W, double H, Ink C)
			{
				if (W <= 0.0 || H <= 0.0) return;
				Item& T = Add(Shape::Box, L, X, Y, W, H);
				T.Fill = C.At(Fade);
			}
			void Round(int L, double X, double Y, double W, double H, double R, Ink C, Ink Edge = Ink{ 0, 0.0f }, double Thick = 0.0)
			{
				if (W <= 0.0 || H <= 0.0) return;
				Item& T = Add(Shape::Round, L, X, Y, W, H);
				T.Radius = static_cast<float>(R * G);
				T.Fill = C.At(Fade);
				T.Edge = Edge.At(Fade);
				T.Thick = static_cast<float>(Thick * G);
			}
			void Line(int L, double X0, double Y0, double X1, double Y1, Ink C, double Thick)
			{
				const Point P[2] = { At(X0, Y0), At(X1, Y1) };
				Stroke(L, P, 2, C, Thick);
			}
			/** (points already in the sheet's own measure: At) */
			void Stroke(int L, const Point* P, int N, Ink C, double Thick)
			{
				if (N < 2) return;
				Item& T = Add(Shape::Line, L, 0.0, 0.0, 0.0, 0.0);
				T.Fill = C.At(Fade);
				T.Thick = static_cast<float>(Thick * G);
				T.First = static_cast<int32_t>(I.Page.Points.size());
				T.Count = N;
				I.Page.Points.insert(I.Page.Points.end(), P, P + N);
			}
			void Tri(int L, double Ax, double Ay, double Bx, double By, double Cx, double Cy, Ink C)
			{
				Item& T = Add(Shape::Triangle, L, 0.0, 0.0, 0.0, 0.0);
				T.Fill = C.At(Fade);
				T.First = static_cast<int32_t>(I.Page.Points.size());
				T.Count = 3;
				I.Page.Points.push_back(At(Ax, Ay));
				I.Page.Points.push_back(At(Bx, By));
				I.Page.Points.push_back(At(Cx, Cy));
			}
			void Flag(int L, double X, double Y, double W, double H, int Which)
			{
				Item& T = Add(Shape::Flag, L, X, Y, W, H);
				T.Picture = static_cast<uint8_t>(Which);
				T.Fill = White.At(Fade);
				T.Size = Pts(9);
				T.bBold = true;
				T.Word = I.Book.Of(I.Sides[Which].Nat.empty() ? (Which ? "THEM" : "US") : I.Sides[Which].Nat);
				// (a hair round it: a flag's dark band would be lost on a dark plate)
				Round(L + 1, X, Y, W, H, 0.0, Ink{ 0, 0.0f }, Cream.At(0.4), 1.0);
			}
			int Of(std::string_view Words) { return I.Book.Of(Words); }
			double Wide(int Word, int Size, bool bBold) { return I.Book.Wide(Word, Pts(Size), bBold) / G; }
			double Wide(std::string_view Words, int Size, bool bBold) { return Wide(Of(Words), Size, bBold); }
			/** Words with the middle of their capitals at Y; X their left, middle or right by Anchor (0, 0.5, 1). Their width. */
			double Say(int L, double X, double Y, int Word, int Size, bool bBold, Ink C, double Anchor = 0.0)
			{
				if (I.Book.Text(Word).empty() || C.A * Fade < 0.004) return 0.0;
				const double Room = Wide(Word, Size, bBold), Em = Pts(Size) * 4.0 / 3.0 / G;
				Item& T = Add(Shape::Words, L, X - Room * Anchor, Y - Em * 0.5725, Room, Em * 1.172);
				T.Fill = C.At(Fade);
				T.Size = Pts(Size);
				T.bBold = bBold;
				T.Word = Word;
				return Room;
			}
			double Say(int L, double X, double Y, std::string_view Words, int Size, bool bBold, Ink C, double Anchor = 0.0) { return Say(L, X, Y, Of(Words), Size, bBold, C, Anchor); }
			/** Words with nothing dark behind them: their own shadow. */
			double SayBare(int L, double X, double Y, std::string_view Words, int Size, bool bBold, Ink C, double Anchor = 0.0)
			{
				const int N = Of(Words);
				Say(L, X + 1.2, Y + 1.4, N, Size, bBold, Dark.At(0.85 * C.A), Anchor);
				return Say(L + 1, X, Y, N, Size, bBold, C, Anchor);
			}
			void Spot(double X, double Y, double W, double H, std::string_view Name, bool bOff = false)
			{
				if (Fade < 0.3) return;
				SeaAdmiral::Spot S;
				S.X = static_cast<float>(X * G);
				S.Y = static_cast<float>(Y * G);
				S.W = static_cast<float>(W * G);
				S.H = static_cast<float>(H * G);
				S.Name = Of(Name);
				S.bOff = bOff;
				I.Page.Spots.push_back(S);
			}
			/** A plate, and the place it takes from the sea under it. */
			void Plate(int L, double X, double Y, double W, double H, double R = 6.0, double A = PlateA, Ink Edge = Cream.At(0.14))
			{
				Round(L, X, Y, W, H, R, Dark.At(A), Edge, 1.0);
				// (from the first moment it can be read: a line near the foot is to stand over it while it fades in too)
				if (Fade >= 0.1) I.Plates.push_back({ X, Y, W, H });
			}
			bool Hot(std::string_view Name) const { return I.bPointer && I.Over.What == Under::Button && I.Over.Button == Name; }
			Point At(double X, double Y) const { return Point{ static_cast<float>(X * G), static_cast<float>(Y * G) }; }
			uint8_t Pts(int Size) const { return static_cast<uint8_t>(std::clamp(std::lround(Size * G), 6L, 90L)); }

		private:
			Item& Add(Shape What, int L, double X, double Y, double W, double H)
			{
				I.Page.Items.emplace_back();
				Item& T = I.Page.Items.back();
				T.What = What;
				T.Layer = static_cast<uint8_t>(std::clamp(L, 0, 40));
				T.X = static_cast<float>(X * G);
				T.Y = static_cast<float>(Y * G);
				T.W = static_cast<float>(W * G);
				T.H = static_cast<float>(H * G);
				return T;
			}
			Desk::Inner& I;
			double G;
		};

		/** A line of words cut into lines no wider than Room. */
		void Cut(Brush& B, const std::string& Words, int Size, bool bBold, double Room, std::vector<std::string>& Out)
		{
			Out.clear();
			std::string Now;
			size_t From = 0;
			while (From <= Words.size())
			{
				const size_t To = std::min(Words.find(' ', From), Words.size());
				const std::string One = Words.substr(From, To - From), Try = Now.empty() ? One : Now + " " + One;
				if (!Now.empty() && B.Wide(Try, Size, bBold) > Room) { Out.push_back(Now); Now = One; }
				else Now = Try;
				From = To + 1;
			}
			if (!Now.empty()) Out.push_back(Now);
		}

		/** Words cut short with dots where they would run over Room. */
		std::string Fit(Brush& B, const std::string& Words, int Size, bool bBold, double Room)
		{
			if (B.Wide(Words, Size, bBold) <= Room) return Words;
			std::string S = Words;
			while (S.size() > 1)
			{
				do S.pop_back(); while (!S.empty() && (static_cast<unsigned char>(S.back()) & 0xC0) == 0x80);
				while (!S.empty() && (S.back() == ' ' || static_cast<unsigned char>(S.back()) >= 0xC0)) S.pop_back();
				if (B.Wide(S + "\xE2\x80\xA6", Size, bBold) <= Room) break;
			}
			return S + "\xE2\x80\xA6";
		}

		std::string Capitals(std::string S)
		{
			for (char& C : S)
				if (C >= 'a' && C <= 'z') C = static_cast<char>(C - 32);
			return S;
		}

		/** A small ship from the side, W wide with her keel at Y: each kind by her own outline, so no word is needed. */
		void Outline(Brush& B, int L, double X, double Y, double W, Kind K, Ink C)
		{
			const double U = W / 40.0;
			const auto Part = [&](double X0, double H0, double Wd, double Ht) { B.Box(L, X + X0 * U, Y - (H0 + Ht) * U, Wd * U, Ht * U, C); };
			switch (K)
			{
			case Kind::Battleship:
				Part(0, 3, 40, 2); Part(2, 0, 35, 3);
				Part(6, 5, 5, 2.2); Part(11, 6, 2.5, 0.9); Part(28, 5, 5, 2.2); Part(25.5, 6, 2.5, 0.9);
				Part(15, 5, 9, 3); Part(16, 8, 3.2, 5); Part(20.6, 8, 2.6, 2.6);
				break;
			case Kind::Carrier:
				Part(0, 5, 40, 1.7); Part(3, 0, 34, 5);
				Part(23, 6.7, 6, 3); Part(25, 9.7, 1.8, 3);
				break;
			case Kind::Cruiser:
				Part(3, 2.4, 34, 1.7); Part(5, 0, 30, 2.4);
				Part(8, 4.1, 3.6, 1.6); Part(28, 4.1, 3.6, 1.6);
				Part(14, 4.1, 3, 5); Part(19, 4.1, 2.2, 4); Part(23.4, 4.1, 2.2, 3.6);
				break;
			default:
				Part(7, 2, 26, 1.4); Part(8.5, 0, 23, 2);
				Part(13.5, 3.4, 2.6, 3.2); Part(18, 3.4, 1.8, 2.6); Part(22, 3.4, 1.8, 2.4); Part(10, 3.4, 1.8, 1.1);
				break;
			}
		}

		/** Hers what she can still take: one bar for a ship by herself, a pip for each ship of several. */
		void Strength(Brush& B, int L, double X, double Y, double W, double H, const Piece& P, Ink C)
		{
			const int N = std::min(P.Ships0, 12);
			const double Gap = N > 1 ? 1.6 : 0.0, One = (W - Gap * (N - 1)) / N;
			for (int K = 0; K < N; ++K)
			{
				const double X0 = X + K * (One + Gap), Full = !P.Live() || K >= P.Ships ? 0.0 : K == P.Ships - 1 ? P.Hull() : 1.0;
				B.Box(L, X0, Y, One, H, Dark.At(0.75));
				B.Box(L + 1, X0, Y, One * (Full > 0.0 ? std::max(Full, 0.06) : 0.0), H, Full < 0.35 ? Alarm : C);
			}
		}

		/** What she would have him know, in capitals; null when she is well and about her orders. */
		const char* Plight(const Piece& P, const Desk::Inner& I, bool& bBad)
		{
			bBad = true;
			if (P.State == Being::Gone) return I.Now - P.OutAt < 14.0 ? "SINKING" : nullptr;
			if (P.State == Being::Withdrawn) return I.Now - P.OutAt < 10.0 ? "OUT OF THE FIGHT" : nullptr;
			// (one of theirs that leaves with her whole fleet: that is said once, for the fleet)
			if (P.State == Being::Routing) return P.bMine || I.Broken != 1 ? "BREAKING OFF" : nullptr;
			if (I.bAdmiral ? P.bDodging || P.bDodgeAsked : P.CombUntil > I.T) { bBad = false; return "TURNING AWAY"; }
			if (P.FishIn >= 0.0) return "TORPEDOES!";
			if (P.bAfire) return "ON FIRE";
			if (P.Hull() < 0.35) return "BADLY HIT";
			if (P.State == Being::Wavering) return "WAVERING";
			bBad = false;
			if (P.Run >= 0) return "TORPEDO RUN";
			return nullptr;
		}

		/** The same for a narrow card: shorter, and shorter still. */
		const char* Shorter(std::string_view Words, int By)
		{
			static const char* const All[][3] = {
				{ "SINKING", "SINKING", "LOST" }, { "OUT OF THE FIGHT", "OUT", "OUT" }, { "BREAKING OFF", "LEAVING", "GOING" }, { "TURNING AWAY", "TURNING", "TURNS" },
				{ "ON FIRE", "ON FIRE", "FIRE" }, { "BADLY HIT", "BAD HIT", "HURT" }, { "WAVERING", "WAVERS", "SHAKY" }, { "TORPEDO RUN", "TORP. RUN", "RUN IN" }, { "TORPEDOES!", "TORPEDO!", "ALARM" } };
			for (const auto& One : All)
				if (Words == One[0]) return One[By];
			return "";
		}

		/** A stroke of dashes between two points of the screen (the desk's measure). */
		void Dashes(Brush& B, int L, double X0, double Y0, double X1, double Y1, Ink C, double Thick, double On = 11.0, double Off0 = 8.0)
		{
			const double Far0 = std::hypot(X1 - X0, Y1 - Y0);
			if (!(Far0 > 1.0) || !std::isfinite(Far0)) return;
			const double Ux = (X1 - X0) / Far0, Uy = (Y1 - Y0) / Far0, Step = Far0 / (On + Off0) > 60.0 ? Far0 / 60.0 : On + Off0;
			const double Dash = Step * On / (On + Off0);
			for (double D = 0.0; D < Far0; D += Step)
			{
				const double E = std::min(Far0, D + Dash);
				B.Line(L, X0 + Ux * D, Y0 + Uy * D, X0 + Ux * E, Y0 + Uy * E, C, Thick);
			}
		}

		/** Cuts a stroke to a zone; false when it lies outside it. */
		bool Within(const Zone& Z, double& X0, double& Y0, double& X1, double& Y1)
		{
			double T0 = 0.0, T1 = 1.0;
			const double Dx = X1 - X0, Dy = Y1 - Y0;
			const double P[4] = { -Dx, Dx, -Dy, Dy }, Q[4] = { X0 - Z.X, Z.X + Z.W - X0, Y0 - Z.Y, Z.Y + Z.H - Y0 };
			for (int K = 0; K < 4; ++K)
			{
				if (std::abs(P[K]) < 1e-12) { if (Q[K] < 0.0) return false; continue; }
				const double R = Q[K] / P[K];
				if (P[K] < 0.0) T0 = std::max(T0, R); else T1 = std::min(T1, R);
				if (T0 > T1) return false;
			}
			const double Ax = X0, Ay = Y0;
			X0 = Ax + Dx * T0; Y0 = Ay + Dy * T0;
			X1 = Ax + Dx * T1; Y1 = Ay + Dy * T1;
			return true;
		}

		/** A button: its word and its key, lit under the pointer and when what it does is so already. Its width. */
		double Button(Brush& B, int L, double X, double Y, double H, const char* Words, const char* Key, const char* Name, bool bLit, bool bOff = false, bool bDraw = true, Ink Lit = Gold)
		{
			const double Wd = B.Wide(Words, 10, true), Kd = *Key ? B.Wide(Key, 9, true) + 9.0 : 0.0, W = 20.0 + Wd + (*Key ? Kd + 6.0 : 0.0);
			if (!bDraw) return W;
			const bool bHot = B.Hot(Name) && !bOff;
			B.Round(L, X, Y, W, H, 4.0, bLit ? Lit.At(0.92) : bHot ? Cream.At(0.24) : Cream.At(0.09), (bHot ? Pale : Cream).At(bHot ? 0.7 : 0.16), 1.0);
			const Ink C = bLit ? Dark : bOff ? Cream.At(0.4) : bHot ? White : Cream;
			B.Say(L + 3, X + 10.0, Y + H / 2.0, Words, 10, true, C);
			if (*Key)
			{
				B.Round(L + 1, X + 16.0 + Wd, Y + H / 2.0 - 7.5, Kd, 15.0, 3.0, bLit ? Dark.At(0.2) : Dark.At(0.55));
				B.Say(L + 3, X + 16.0 + Wd + Kd / 2.0, Y + H / 2.0, Key, 9, true, bLit ? Dark.At(0.8) : Cream.At(bOff ? 0.35 : 0.72), 0.5);
			}
			B.Spot(X, Y, W, H, Name, bOff);
			return W;
		}

		// ---- On the sea ------------------------------------------------------------------------------------------------

		struct Sea
		{
			Desk::Inner& I;
			Brush& B;
			/** The ways and reaches drawn on the water, 0 to 1: from down by it they run across whatever stands before them. */
			double Clearly = 1.0;

			bool Seen(double X, double Y, double& Px, double& Py) const
			{
				double U = 0.0, V = 0.0, D = 0.0;
				if (!I.Through.OnScreen || !I.Through.OnScreen(X, Y, 0.0, U, V, D) || !std::isfinite(U) || !std::isfinite(V) || std::abs(U) > 6.0 || std::abs(V) > 6.0) return false;
				Px = U * I.W;
				Py = V * I.H;
				return true;
			}

			/** How high the eye stands over the water, metres; high where that cannot be told (it looks at the sky). */
			double Up() const
			{
				double X = 0.0, Y = 0.0, U = 0.0, V = 0.0, Deep = 0.0;
				if (!I.Through.SeaUnder || !I.Through.SeaUnder(0.5, 0.97, X, Y) || !I.Through.OnScreen(X, Y, 0.0, U, V, Deep)) return 1e9;
				return Deep * Steep(X, Y);
			}

			/** How steeply the eye looks down at a place on the water: the sine of the angle, 0 along it to 1 from straight over it. */
			double Steep(double X, double Y) const
			{
				double Px[3], Py[3];
				if (!Seen(X, Y, Px[0], Py[0]) || !Seen(X + 10.0, Y, Px[1], Py[1]) || !Seen(X, Y + 10.0, Px[2], Py[2])) return 1.0;
				const double Wide = std::hypot(Px[1] - Px[0], Px[2] - Px[0]), Tall = std::hypot(Py[1] - Py[0], Py[2] - Py[0]);
				return Wide > 1e-6 ? std::min(1.0, Tall / Wide) : 1.0;
			}

			/** The ring round a ship: whole from the fleet's height; close to her and low only its near side, for her hull stands before the rest. */
			void Round(double X, double Y, double Long, double Along, double Across, double Heading, Ink C, double Thick)
			{
				double Px = 0.0, Py = 0.0, Ex = 0.0, Ey = 0.0;
				const double Face = Heading * Circle / 360.0, Down = Steep(X, Y);
				double Whole = 1.0;
				if (Seen(X, Y, Px, Py) && Seen(X + 0.5 * Long * std::sin(Face), Y + 0.5 * Long * std::cos(Face), Ex, Ey))
				{
					const double Near = std::clamp((2.0 * std::hypot(Ex - Px, Ey - Py) - 90.0) / 90.0, 0.0, 1.0);
					Whole = 1.0 - Near * std::clamp((0.62 - Down) / 0.12, 0.0, 1.0);
				}
				if (Whole >= 1.0) return Ring(OnSea, X, Y, Along, Across, Heading, C, Thick);
				if (Whole > 0.05) Ring(OnSea, X, Y, Along, Across, Heading, C.At(Whole), Thick);
				Ring(OnSea, X, Y, Along, Across, Heading, C.At(0.7 * (1.0 - Whole)), Thick, 72, Py);
			}

			/** A ring on the water, longer along a heading than across it; broken where it passes behind the eye (and where it lies
			 * higher in the picture than Under). */
			void Ring(int L, double X, double Y, double Along, double Across, double Heading, Ink C, double Thick, int Parts = 28, double Under = -1e9)
			{
				Point P[80];
				int N = 0;
				const double S = std::sin(Heading * Circle / 360.0), K = std::cos(Heading * Circle / 360.0);
				Parts = std::min(Parts, 79);
				for (int J = 0; J <= Parts; ++J)
				{
					const double A = Circle * J / Parts, F = std::cos(A) * Along, R = std::sin(A) * Across;
					double Px = 0.0, Py = 0.0;
					if (Seen(X + S * F + K * R, Y + K * F - S * R, Px, Py) && Py >= Under) P[N++] = B.At(Px, Py);
					else { B.Stroke(L, P, N, C, Thick); N = 0; }
				}
				B.Stroke(L, P, N, C, Thick);
			}

			/** The way from a ship to where she is told to go: dashed; dotted and softer till the rules' own view shows it. */
			void Way(double X0, double Y0, double X1, double Y1, Ink C, bool bSoft, bool bPlain, double Clear = 0.0)
			{
				// (from the ring round her, not from under her hull)
				if (const double All0 = std::hypot(X1 - X0, Y1 - Y0); Clear > 0.0 && All0 > 2.0 * Clear) { X0 += (X1 - X0) * Clear / All0; Y0 += (Y1 - Y0) * Clear / All0; }
				double Ax = 0.0, Ay = 0.0, Bx = 0.0, By = 0.0;
				if (!Seen(X1, Y1, Bx, By) && !Seen(X0, Y0, Ax, Ay)) return;
				// (the end behind the eye is brought forward to the last point before it)
				double T0 = 0.0, T1 = 1.0;
				while (T0 < 0.99 && !Seen(X0 + (X1 - X0) * T0, Y0 + (Y1 - Y0) * T0, Ax, Ay)) T0 += 0.05;
				while (T1 > T0 && !Seen(X0 + (X1 - X0) * T1, Y0 + (Y1 - Y0) * T1, Bx, By)) T1 -= 0.05;
				if (T1 <= T0) return;
				const Zone All{ -20.0, -20.0, I.W + 40.0, I.H + 40.0 };
				if (!Within(All, Ax, Ay, Bx, By)) return;
				if (bPlain) B.Line(OnSea, Ax, Ay, Bx, By, C.At(0.45 * Clearly), 1.4);
				else Dashes(B, OnSea, Ax, Ay, Bx, By, C.At((bSoft ? 0.55 : 0.9) * Clearly), 2.0, bSoft ? 3.0 : 11.0, 8.0);
			}
		};

		void SeaMarks(Desk::Inner& I, Brush& B)
		{
			if (!I.Through.OnScreen) return;
			Sea S{ I, B };
			S.Clearly = std::clamp((S.Up() - 60.0) / 120.0, 0.22, 1.0);
			const double Beat = 0.75 + 0.25 * std::sin(I.Now * 5.0);
			int Rings = 0;
			// (the box he draws: those it would pick)
			for (const int Id : I.Boxed)
				if (const Piece* P = I.Find(Id); P && P->bShown && P->bAhead && !I.InHand(Id)) S.Round(P->SX, P->SY, P->SLong, P->SLong * 0.62 + 12.0, P->SLong * 0.2 + 16.0, P->SFace, Gold.At(0.7), 1.6);
			for (const int Id : I.Hand)
			{
				const Piece* P = I.Find(Id);
				if (!P || !P->bShown) continue;
				if (P->bAhead && Rings++ < 14) S.Round(P->SX, P->SY, P->SLong, P->SLong * 0.62 + 12.0, P->SLong * 0.2 + 16.0, P->SFace, Gold.At(0.95), 2.2);
				const Told& O = P->bAsked ? P->Asked : P->Order;
				const bool bMany = I.Hand.size() > 4;
				if (O.What == Deed::Move) S.Way(P->SX, P->SY, O.X, O.Y, Gold, P->bAsked, bMany, P->SLong * 0.62 + 12.0);
				else if (O.What == Deed::Attack)
					if (const Piece* E = I.Find(O.Target); E && E->Live() && E->bSeen) S.Way(P->SX, P->SY, E->PlaceX(), E->PlaceY(), Alarm, P->bAsked, bMany, P->SLong * 0.62 + 12.0);
			}
			// Where those in hand are bound: one ring, however many are sent there.
			int Drawn[8], N = 0;
			for (const int Id : I.Hand)
			{
				const Piece* P = I.Find(Id);
				if (!P) continue;
				const Told& O = P->bAsked ? P->Asked : P->Order;
				if (O.What == Deed::Move && I.Hand.size() <= 12) S.Ring(OnSea, O.X, O.Y, 90.0, 90.0, 0.0, Gold.At(P->bAsked ? 0.6 * Beat : 0.9), 2.0, 18);
				if (O.What != Deed::Attack || std::find(Drawn, Drawn + N, O.Target) != Drawn + N || N >= 8) continue;
				Drawn[N++] = O.Target;
				if (const Piece* E = I.Find(O.Target); E && E->Live() && E->bSeen && E->bAhead)
					S.Round(E->PlaceX(), E->PlaceY(), E->SLong, E->SLong * 0.7 + 30.0, E->SLong * 0.3 + 30.0, E->Heading(), Alarm.At(P->bAsked ? 0.65 * Beat : 0.95), 2.2);
			}
			if (const Piece* E = I.Find(I.Marked); E && E->Live() && E->bAhead && std::find(Drawn, Drawn + N, I.Marked) == Drawn + N)
				S.Round(E->SX, E->SY, E->SLong, E->SLong * 0.66 + 20.0, E->SLong * 0.25 + 22.0, E->SFace, SlateWord.At(0.95), 2.0);
			// (the one the line over the tray would have him fire on)
			if (const Piece* E = I.Tip == TipFocus ? I.Find(I.TipFoe) : nullptr; E && E->Live() && E->bAhead && E->Id != I.Marked && std::find(Drawn, Drawn + N, E->Id) == Drawn + N)
				S.Round(E->PlaceX(), E->PlaceY(), E->SLong, E->SLong * 0.7 + 30.0, E->SLong * 0.3 + 30.0, E->Heading(), Alarm.At(Beat), 2.2);
			// How far the guns of the one ship in hand reach.
			if (I.Hand.size() == 1)
				if (const Piece* P = I.Find(I.Hand.front()); P && P->bShown && P->What != Kind::Carrier)
				{
					const double R = Rule::Reach[static_cast<int>(P->What)];
					if (S.Clearly > 0.25) S.Ring(OnSea, P->SX, P->SY, R, R, 0.0, Pale.At(0.3 * S.Clearly), 1.4, 72);
				}
			if (I.Right.bDown && I.Right.bDrag && !I.Right.bPlot && I.Right.On.bBoard)
			{
				double Ax = 0.0, Ay = 0.0;
				if (S.Seen(I.Right.On.X, I.Right.On.Y, Ax, Ay))
				{
					B.Line(OnSea, Ax, Ay, I.Mx, I.My, Gold, 2.6);
					const int Many = std::clamp(static_cast<int>(I.Heeding(I.Hand).size()), 1, 24);
					for (int K = 0; K < Many; ++K)
					{
						const double T = Many == 1 ? 0.5 : static_cast<double>(K) / (Many - 1);
						B.Round(OnSea + 1, Ax + (I.Mx - Ax) * T - 4.0, Ay + (I.My - Ay) * T - 4.0, 8.0, 8.0, 4.0, Gold, Dark.At(0.6), 1.0);
					}
				}
			}
		}

		struct TagOf
		{
			int Piece = -1;
			double AnchorX = 0.0, AnchorY = 0.0;
			int Words = -1, State = -1;
			double WordsW = 0.0, StateW = 0.0;
			bool bBad = false, bBar = false, bHers = true, bMine = false, bLit = false;
			double A = 1.0;
		};

		void Tags(Desk::Inner& I, Brush& B, bool bFew)
		{
			static thread_local std::vector<TagOf> All;
			static thread_local std::vector<const Piece*> Far0;
			All.clear();
			I.TagWants.clear();
			int OnNow = 0;
			for (const Piece& P : I.Pieces)
				if (P.bShown && P.bOn && P.bSeen && !P.bFar) ++OnNow;
			const int Pointed = I.bPointer && I.Over.What == Under::Ship && !I.Over.bFleet ? I.Over.Piece : -1;
			const auto Put = [&](TagOf T, double W, double H)
			{
				LandTags::Want N;
				N.Block = static_cast<int>(All.size());
				N.X = T.AnchorX - W / 2.0;
				N.Y = T.AnchorY - H - 7.0;
				N.W = W;
				N.H = H;
				N.bMine = T.bMine;
				// (a name keeps its own place in the crowd by its ship, not by its turn)
				N.Block = T.bHers ? T.Piece : 100000 + T.Piece;
				I.TagWants.push_back(N);
				All.push_back(T);
			};
			for (int Turn = 0; Turn < 2; ++Turn)
			{
				const bool bMine = Turn == 0;
				Far0.clear();
				for (const Piece& P : I.Pieces)
				{
					if (P.bMine != bMine || !P.bShown || !P.bOn || !P.bSeen) continue;
					const bool bHand = bMine && I.InHand(P.Id), bAimed = !bMine && (P.Id == I.Marked || (I.Tip == TipFocus && P.Id == I.TipFoe)), bPoint = P.Id == Pointed;
					bool bBad = false;
					const char* State = Plight(P, I, bBad);
					if (!P.Live() && !State) continue;
					const bool bFirst = bHand || bAimed || bPoint;
					if (bFew && !bFirst) continue;
					if (P.bFar && !bFirst) { if (P.Live()) Far0.push_back(&P); continue; }
					TagOf T;
					T.Piece = P.Id;
					T.bMine = bMine;
					T.AnchorX = P.TopU * I.W;
					T.AnchorY = P.TopV * I.H;
					T.bLit = bFirst || I.InTheBox(P.Id);
					T.A = bFirst ? 1.0 : std::clamp(1.2 - P.Deep / 8000.0, 0.85, 1.0);
					const bool bFull = bFirst || OnNow <= 12 || (P.Big() && P.Deep < 4200.0) || (State && bBad && bMine && P.Deep < 4200.0);
					T.bBar = P.Live();
					double W = 28.0, H = 7.0;
					if (bFull)
					{
						T.Words = B.Of(P.Name);
						T.WordsW = B.Wide(T.Words, 9, true);
						W = T.WordsW + 22.0;
						H = T.bBar ? 21.0 : 17.0;
						if (State)
						{
							T.State = B.Of(State);
							T.StateW = B.Wide(T.State, 8, true);
							W = std::max(W, T.StateW + 12.0);
							H += 11.0;
							T.bBad = bBad;
						}
					}
					Put(T, W, H);
				}
				// The far ones by their fleet, not each by its name: a word on the horizon instead of a fence of them.
				if (Far0.empty()) continue;
				std::sort(Far0.begin(), Far0.end(), [](const Piece* A, const Piece* C) { return A->U < C->U; });
				int Live0 = 0;
				for (const Piece& P : I.Pieces)
					if (P.bMine == bMine && P.Live() && P.bSeen) Live0 += P.Ships;
				for (size_t From = 0; From < Far0.size();)
				{
					size_t To = From + 1;
					while (To < Far0.size() && (Far0[To]->U - Far0[To - 1]->U) * I.W < 120.0) ++To;
					double Sum = 0.0, Top = 1e9, Deep = 0.0;
					int Ships = 0;
					const Piece* Head = Far0[From];
					for (size_t K = From; K < To; ++K)
					{
						Sum += Far0[K]->TopU * I.W;
						Top = std::min(Top, Far0[K]->TopV * I.H);
						Deep += Far0[K]->Deep;
						Ships += Far0[K]->Ships;
						if (static_cast<int>(Far0[K]->What) < static_cast<int>(Head->What)) Head = Far0[K];
					}
					const double Many = static_cast<double>(To - From);
					TagOf T;
					T.Piece = Head->Id;
					T.bHers = false;
					T.bMine = bMine;
					T.AnchorX = Sum / Many;
					T.AnchorY = Top;
					T.A = 0.95;
					const std::string Adj = bMine ? std::string("YOUR") : I.Sides[1].Adj.empty() ? std::string("ENEMY") : Capitals(I.Sides[1].Adj);
					// (by night nobody can tell that these are all of them, and how near they are to his ships stands in the night's line)
					const bool bDark = !bMine && I.Night.bOn;
					std::string Words = Ships * 10 >= Live0 * 8 && !bDark ? Adj + " FLEET" : Many < 1.5 ? Capitals(Hers(*Head, true)) : std::to_string(Ships) + (bMine ? std::string(" OF YOUR SHIPS") : " " + Adj + " SHIPS");
					T.Words = B.Of(bDark && I.Stealing() ? Words : Words + "  " + Far(Deep / Many));
					T.WordsW = B.Wide(T.Words, 9, true);
					Put(T, T.WordsW + 22.0, 17.0);
					From = To;
				}
			}
			I.TagTaken.clear();
			for (const Zone& Z : I.Plates) I.TagTaken.push_back({ Z.X, Z.Y, Z.X + Z.W, Z.Y + Z.H });
			if (const Zone& Z = I.Headline; Z.W > 0.0) I.TagTaken.push_back({ Z.X, Z.Y, Z.X + Z.W, Z.Y + Z.H });
			const std::vector<LandTags::Place>& Places = I.TagRoom.Lay(I.TagWants, I.TagTaken, LandTags::Box{ 8.0, 8.0, I.W - 8.0, I.H - 8.0 }, I.Dt);
			for (size_t K = 0; K < All.size(); ++K)
			{
				const TagOf& T = All[K];
				const Piece& P = *I.Find(T.Piece);
				const double W = I.TagWants[K].W, H = I.TagWants[K].H, X = Places[K].X, Y = Places[K].Y;
				const Ink Mine = T.bMine ? Gold : Slate, Word0 = T.bMine ? Pale : SlateWord;
				const double Cx = X + W / 2.0, FootY = Y + H;
				if (std::hypot(Cx - T.AnchorX, FootY + 7.0 - T.AnchorY) > 16.0) B.Line(OnTag - 1, Cx, FootY > T.AnchorY ? Y : FootY, T.AnchorX, T.AnchorY - 1.0, Mine.At(0.6 * T.A), 1.2);
				if (T.Words < 0)
				{
					B.Round(OnTag, X, Y, W, H, 2.0, Dark.At(0.6 * T.A), (T.bLit ? Pale : Mine).At(0.85 * T.A), 1.0);
					Strength(B, OnTag + 2, X + 2.0, Y + 2.0, W - 4.0, H - 4.0, P, Mine.At(T.A));
				}
				else
				{
					B.Round(OnTag, X, Y, W, H, 3.0, Dark.At((T.bLit ? 0.78 : 0.62) * T.A), T.bLit ? (T.bMine ? Gold : SlateWord).At(0.95) : Mine.At(0.45 * T.A), T.bLit ? 1.4 : 1.0);
					// His a pennant, the enemy's a diamond: the side is read without its colour too.
					const double Gx = Cx - (T.WordsW + 10.0) / 2.0, Gy = Y + 8.5;
					if (T.bMine) B.Tri(OnTag + 2, Gx, Gy - 4.0, Gx + 7.0, Gy, Gx, Gy + 4.0, Gold.At(T.A));
					else { B.Tri(OnTag + 2, Gx - 1.0, Gy, Gx + 3.0, Gy - 4.2, Gx + 7.0, Gy, Slate.At(T.A)); B.Tri(OnTag + 2, Gx - 1.0, Gy, Gx + 3.0, Gy + 4.2, Gx + 7.0, Gy, Slate.At(T.A)); }
					B.Say(OnTag + 4, Gx + 10.0, Gy, T.Words, 9, true, Word0.At(T.A));
					if (T.State >= 0) B.Say(OnTag + 4, Cx, Y + 20.5, T.State, 8, true, (T.bBad ? Alarm : Pale).At(T.A), 0.5);
					if (T.bBar) Strength(B, OnTag + 2, X + 4.0, FootY - 5.0, W - 8.0, 2.6, P, Mine.At(T.A));
				}
				Desk::Inner::Painted M;
				M.Piece = T.Piece;
				M.bFleet = !T.bHers;
				M.At = Zone{ X - 2.0, Y - 2.0, W + 4.0, H + 4.0 };
				I.Marks.push_back(M);
			}
		}

		/** The Y for a box near the picture's foot, over whatever stands there already. */
		double OverFoot(const Desk::Inner& I, double X, double Y, double W, double H)
		{
			for (int Round = 0; Round < 3; ++Round)
				for (const Zone& Z : I.Plates)
					if (X < Z.X + Z.W + 6.0 && X + W + 6.0 > Z.X && Y < Z.Y + Z.H + 6.0 && Y + H + 6.0 > Z.Y && Z.Y > I.H * 0.5) Y = Z.Y - H - 8.0;
			return Y;
		}

		/** At the picture's edge, the way to his ships outside it (and to the enemy when none of them is in it). */
		void Edges(Desk::Inner& I, Brush& B)
		{
			double Nx = 0.0, Ny = 0.0, Fx = 0.0, Fy = 0.0;
			if (!I.Through.SeaUnder || !I.Through.SeaUnder(0.5, 0.97, Nx, Ny) || !(I.Through.SeaUnder(0.5, 0.75, Fx, Fy) || I.Through.SeaUnder(0.5, 0.85, Fx, Fy))) return;
			const double Ahead = std::atan2(Fx - Nx, Fy - Ny);
			struct Side0 { int Ships = 0; const Piece* Head = nullptr; double Near = 1e18, Lean = 0.0; };
			Side0 Out[2][3]; // his, theirs; left, right, below
			bool bTheirs = false;
			for (const Piece& P : I.Pieces)
			{
				if (!P.bShown || !P.Live() || !P.bSeen) continue;
				if (P.bOn) { bTheirs = bTheirs || !P.bMine; continue; }
				const double Dx = P.SX - Nx, Dy = P.SY - Ny, D = std::hypot(Dx, Dy);
				double Bear = std::atan2(Dx, Dy) - Ahead;
				while (Bear > Circle / 2.0) Bear -= Circle;
				while (Bear < -Circle / 2.0) Bear += Circle;
				Side0& S = Out[P.bMine ? 0 : 1][std::abs(Bear) > 2.4 ? 2 : Bear < 0.0 ? 0 : 1];
				S.Ships += P.Ships;
				if (D < S.Near) { S.Near = D; S.Head = &P; S.Lean = Bear; }
			}
			for (int Who = 0; Who < (bTheirs ? 1 : 2); ++Who)
				for (int K = 0; K < 3; ++K)
				{
					const Side0& S = Out[Who][K];
					if (!S.Head) continue;
					const Ink C = Who ? SlateWord : Gold;
					char Words[48], Name[24];
					std::snprintf(Words, sizeof(Words), "%d %s", S.Ships, Who ? "enemy" : S.Ships == 1 ? "ship" : "ships");
					std::snprintf(Name, sizeof(Name), "look:%d", S.Head->Id);
					const double Tw = B.Wide(Words, 9, true), W = Tw + 28.0, H = 20.0;
					const double X = K == 0 ? 10.0 : K == 1 ? I.W - 10.0 - W : I.W / 2.0 - W / 2.0 + (Who ? 130.0 : 0.0);
					double Y = K == 2 ? I.H - 130.0 : I.H * 0.46 + (Who ? 28.0 : 0.0);
					if (K == 2) Y = OverFoot(I, X, Y, W, H);
					B.Round(OnTag, X, Y, W, H, 3.0, Dark.At(B.Hot(Name) ? 0.85 : 0.55), C.At(0.6), 1.0);
					const double Cy = Y + H / 2.0;
					if (K == 0) B.Tri(OnTag + 2, X + 13.0, Cy - 5.0, X + 13.0, Cy + 5.0, X + 5.0, Cy, C);
					else if (K == 1) B.Tri(OnTag + 2, X + W - 13.0, Cy - 5.0, X + W - 13.0, Cy + 5.0, X + W - 5.0, Cy, C);
					else B.Tri(OnTag + 2, X + 5.0, Cy - 3.5, X + 15.0, Cy - 3.5, X + 10.0, Cy + 4.5, C);
					B.Say(OnTag + 4, K == 1 ? X + 8.0 : X + 20.0, Cy, Words, 9, true, Who ? SlateWord : Pale);
					B.Spot(X, Y, W, H, Name);
					I.Plates.push_back({ X, Y, W, H });
				}
		}

		// ---- The top of the picture ------------------------------------------------------------------------------------

		/** The one line under the rope: what matters most now, else what wins. */
		struct AimLine
		{
			char Words[160] = {};
			Ink Color = Pale.At(0.92);
			/** His fleet is near breaking off; and while the fleets only close, the line is N's button. */
			bool bCry = false, bSkips = false;
			/** Where he only watches (the row "stepback") it stays for these two alone. */
			bool Calls() const { return bCry || bSkips; }
		};

		AimLine AimNow(const Desk::Inner& I)
		{
			AimLine A;
			const bool bRush = I.Rushing();
			const char* const Enemy = I.Sides[1].Adj.empty() ? "enemy" : I.Sides[1].Adj.c_str();
			const char* const First = I.Night.bOn ? "first sight of them" : "first shots";
			if (I.bWaiting && !I.bCardFolded) std::snprintf(A.Words, sizeof(A.Words), "Your fleet closes with the enemy. Space: begin. N: skip to the %s.", First);
			else if (I.bWaiting) std::snprintf(A.Words, sizeof(A.Words), "PAUSED. Give your orders. Space: begin. N: skip to the %s.", First);
			else if (I.bHeld) std::snprintf(A.Words, sizeof(A.Words), "PAUSED. Give your orders; Space goes on.");
			else if (I.bLeap && I.bLeapEnd) std::snprintf(A.Words, sizeof(A.Words), "To the end of the battle...");
			else if (I.Broken == 0) std::snprintf(A.Words, sizeof(A.Words), "YOUR FLEET IS BREAKING OFF. The battle ends when it is clear. Press N to go there now.");
			else if (I.AsksOfChase()) A.Words[0] = 0; // (the question beside it says it all)
			else if (I.Broken == 1) std::snprintf(A.Words, sizeof(A.Words), "THE CHASE%s: sink what you can before they get away. Press N to go to the end.", bRush ? " at \xC3\x97" "8" : "");
			else if (I.Near[0] >= 0.75 && I.Near[0] >= I.Near[1]) { std::snprintf(A.Words, sizeof(A.Words), "YOUR FLEET IS NEAR BREAKING OFF. R may save a badly hit ship."); A.Color = Ink{ 0xF0A184, 1.0f }; A.bCry = true; }
			else if (I.Near[1] >= 0.75) std::snprintf(A.Words, sizeof(A.Words), "THE %s FLEET IS NEAR BREAKING OFF. Keep firing!", Capitals(Enemy).c_str());
			else if (I.bLeap) std::snprintf(A.Words, sizeof(A.Words), "To the %s...", First);
			else if (bRush && I.Minutes > 0) std::snprintf(A.Words, sizeof(A.Words), "In %s in about %s. Give your orders, or press N to go there now.", I.Night.bOn ? "sight" : "range", I.Minutes == 1 ? "a minute" : (std::to_string(I.Minutes) + " minutes").c_str());
			else if (bRush) std::snprintf(A.Words, sizeof(A.Words), "Nearly in %s. Press N to go there now.", I.Night.bOn ? "sight" : "range");
			else std::snprintf(A.Words, sizeof(A.Words), "THE AIM: hit their ships until the %s fleet breaks off.", Enemy);
			A.bSkips = !I.bLeap && !I.bHeld && (I.Broken < 0 ? bRush : !I.bWaiting && !I.AsksOfChase());
			return A;
		}

		void SayAim(Desk::Inner& I, Brush& B, const AimLine& A)
		{
			const double Y = 8.0;
			const double Tw = B.Say(OnDesk + 3, I.W / 2.0, Y + 40.0, A.Words, 10, A.bCry, A.bSkips && B.Hot("nextmoment") ? White : A.Color, 0.5);
			if (A.bSkips) B.Spot(I.W / 2.0 - Tw / 2.0 - 8.0, Y + 31.0, Tw + 16.0, 19.0, "nextmoment");
			if (A.bCry) B.Tri(OnDesk + 3, I.W / 2.0 - Tw / 2.0 - 17.0, Y + 45.0, I.W / 2.0 - Tw / 2.0 - 5.0, Y + 45.0, I.W / 2.0 - Tw / 2.0 - 11.0, Y + 34.5, Alarm);
		}

		/** What is left of the top line while his desk steps aside (the row "stepback"): the line alone where it calls him, on a
		 * plate of its own that comes as the other goes. */
		void AimAlone(Desk::Inner& I, Brush& B)
		{
			const AimLine A = AimNow(I);
			if (!A.Calls() || I.Aside.Away() <= 0.0) return;
			const double Was = B.Fade, Tw = B.Wide(A.Words, 10, A.bCry) + (A.bCry ? 46.0 : 24.0);
			B.Fade = Was * I.Aside.Away();
			B.Plate(OnDesk, (I.W - Tw) / 2.0, 37.0, Tw, 23.0);
			B.Fade = Was;
			SayAim(I, B, A);
		}

		void TopLine(Desk::Inner& I, Brush& B)
		{
			const double Block = 106.0, W = std::min(600.0, I.W - 24.0), X = (I.W - W) / 2.0, Y = 8.0, Cy = Y + 17.0;
			B.Plate(OnDesk, X, Y, W, 52.0);
			// Pause, and the battle's clock.
			const bool bStill = I.bWaiting || I.PaceNow() <= 0.0;
			const bool bHotPause = B.Hot("pause") || B.Hot("begin");
			const char* const Go = I.bWaiting ? "begin" : "pause";
			B.Round(OnDesk + 1, X + 8.0, Cy - 11.0, 26.0, 22.0, 4.0, bStill ? Gold.At(0.92) : Cream.At(bHotPause ? 0.26 : 0.1), Cream.At(bHotPause ? 0.7 : 0.16), 1.0);
			const Ink Mark = bStill ? Dark : Cream;
			if (bStill) B.Tri(OnDesk + 3, X + 17.0, Cy - 6.0, X + 17.0, Cy + 6.0, X + 27.0, Cy, Mark);
			else { B.Box(OnDesk + 3, X + 16.5, Cy - 5.5, 3.6, 11.0, Mark); B.Box(OnDesk + 3, X + 22.0, Cy - 5.5, 3.6, 11.0, Mark); }
			B.Spot(X + 6.0, Cy - 13.0, 30.0, 26.0, Go);
			char Clock[24];
			const int Sec = std::clamp(static_cast<int>(I.ShownT), 0, 359999);
			std::snprintf(Clock, sizeof(Clock), "%d:%02d", Sec / 60, Sec % 60);
			B.Say(OnDesk + 3, X + 65.0, Cy, Clock, 11, true, Cream, 0.5);

			// The rope between the flags: its knot runs to the flag of the fleet that breaks, and the words over it say so.
			const double Fw = 31.0, Fh = 20.0, Lx = X + Block, Rx = X + W - Block - Fw;
			B.Flag(OnDesk + 2, Lx, Cy - Fh / 2.0, Fw, Fh, 0);
			B.Flag(OnDesk + 2, Rx, Cy - Fh / 2.0, Fw, Fh, 1);
			const double Bx = Lx + Fw + 9.0, Bw = Rx - 9.0 - Bx, K = Bx + Bw * std::clamp(I.KnotAt, 0.0, 1.0), Ry = Cy + 5.5;
			B.Say(OnDesk + 3, Bx + Bw / 2.0, Cy - 8.0, "WHO BREAKS OFF FIRST", 8, true, Cream.At(B.Hot("rope") ? 1.0 : 0.72), 0.5);
			B.Round(OnDesk + 1, Bx - 1.0, Ry - 4.5, Bw + 2.0, 9.0, 3.0, Dark.At(0.7), Cream.At(0.25), 1.0);
			B.Box(OnDesk + 2, Bx, Ry - 3.5, K - Bx, 7.0, Gold);
			B.Box(OnDesk + 2, K, Ry - 3.5, Bx + Bw - K, 7.0, Slate);
			B.Box(OnDesk + 3, Bx + Bw / 2.0 - 0.75, Ry - 6.0, 1.5, 12.0, Pale.At(0.55));
			B.Round(OnDesk + 4, K - 3.0, Ry - 6.5, 6.0, 13.0, 2.0, Pale, Dark, 1.0);
			// (nothing to press: it answers the pointer with how far along each fleet is)
			B.Spot(Lx, Cy - 13.0, Rx + Fw - Lx, 27.0, "rope", true);

			// The pace.
			const bool bRush = I.Rushing();
			double Px = X + W - 7.0 - 4.0 * 22.0;
			for (int N = 0; N < 4; ++N)
			{
				static const char* const Names[4] = { "speed:1", "speed:2", "speed:4", "faster" };
				static const char* const Words[4] = { "\xC3\x97" "1", "\xC3\x97" "2", "\xC3\x97" "4", "\xC3\x97" "8" };
				const bool bNow = N == 3 ? bRush : !bRush && I.Speed == 1 << N, bCan = N < 3 || I.Calm() || I.Broken >= 0;
				if (!bCan) continue;
				const bool bHot = B.Hot(Names[N]) && !I.bWaiting;
				if (bNow) B.Round(OnDesk + 1, Px, Cy - 9.0, 22.0, 18.0, 3.0, Gold.At(bStill ? 0.4 : 0.92));
				else if (bHot) B.Round(OnDesk + 1, Px, Cy - 9.0, 22.0, 18.0, 3.0, Cream.At(0.24));
				B.Say(OnDesk + 3, Px + 11.0, Cy, Words[N], 10, true, bNow ? Dark : Cream.At(bHot ? 1.0 : 0.66), 0.5);
				if (!I.bWaiting) B.Spot(Px, Cy - 11.0, 22.0, 22.0, Names[N]);
				Px += 22.0;
			}

			// One line: what matters most now, else what wins. (While he only watches it stands by itself: AimAlone)
			const AimLine A = AimNow(I);
			if (!A.Calls() || I.Aside.Away() <= 0.0) SayAim(I, B, A);
		}

		/** The three things for the whole battle, small, out of the way at the upper right. */
		void Corner(Desk::Inner& I, Brush& B)
		{
			struct One { const char* Words; const char* Key; const char* Name; };
			const One All[3] = { { "FILM", "C", "film" }, { "HAND TO THE STAFF", "", "staff" }, { I.Chasing() ? "END THE CHASE" : "ALL BREAK OFF", "L", "allbreak" } };
			// (whether there is a chase to end he is asked first)
			const bool bAsks = I.AsksOfChase();
			double W = 6.0;
			for (const One& O : All)
				if (!bAsks || O.Key[0] != 'L') W += B.Wide(O.Words, 9, true) + (*O.Key ? B.Wide(O.Key, 9, true) + 6.0 : 0.0) + 18.0;
			double X = I.W - 12.0 - W;
			// (a narrow window: under the top line instead of beside it)
			const double Y = X < I.W / 2.0 + 310.0 ? 66.0 : 8.0;
			B.Plate(OnDesk, X, Y, W, 24.0, 5.0, 0.42, Cream.At(0.08));
			X += 3.0;
			for (const One& O : All)
			{
				if (bAsks && O.Key[0] == 'L') continue;
				const bool bHot = B.Hot(O.Name), bOff = std::string_view(O.Name) == "allbreak" && I.Broken == 0;
				const double Tw = B.Wide(O.Words, 9, true), Kw = *O.Key ? B.Wide(O.Key, 9, true) + 6.0 : 0.0, Wd = Tw + Kw + 18.0;
				if (bHot && !bOff) B.Round(OnDesk + 1, X, Y + 2.0, Wd, 20.0, 4.0, Cream.At(0.2));
				B.Say(OnDesk + 3, X + 9.0, Y + 12.0, O.Words, 9, true, bOff ? Cream.At(0.35) : bHot ? White : Cream.At(0.8));
				if (*O.Key) B.Say(OnDesk + 3, X + 9.0 + Tw + 6.0, Y + 12.0, O.Key, 9, true, Gold.At(bOff ? 0.4 : 0.95));
				B.Spot(X, Y, Wd, 24.0, O.Name, bOff);
				X += Wd;
			}
		}

		void Newsroom(Desk::Inner& I, Brush& B)
		{
			double Y = 8.0;
			const double Room = std::min(400.0, (I.W - 600.0) / 2.0 - 56.0);
			if (Room < 200.0) Y = 66.0;
			for (size_t N = 0; N < I.Said.size(); ++N)
			{
				const News& S = I.Said[N];
				const double Age = I.Now - S.Born, Life = I.Said.size() > 1 ? 7.0 + S.Weight : 30.0;
				const double A = std::clamp((Life - Age) * 1.2, 0.0, 1.0) * (N == 0 ? (Age > 9.0 ? 0.6 : 1.0) : 0.72);
				if (A <= 0.02) continue;
				Cut(B, S.Text, 10, N == 0, std::max(200.0, Room), I.Cut);
				double Wd = 0.0;
				for (const std::string& L : I.Cut) Wd = std::max(Wd, B.Wide(L, 10, N == 0));
				const double H = 9.0 + 15.0 * static_cast<double>(I.Cut.size()), W = Wd + 32.0;
				char Name[24];
				std::snprintf(Name, sizeof(Name), "news:%d", static_cast<int>(N));
				const double Was = B.Fade;
				B.Fade = Was * A;
				const Ink C = S.Good > 0 ? Gold : S.Good < 0 ? Alarm : Slate;
				B.Round(OnDesk, 12.0, Y, W, H, 4.0, Dark.At(B.Hot(Name) ? 0.8 : 0.58), Cream.At(B.Hot(Name) ? 0.5 : 0.1), 1.0);
				// Good news a triangle up, bad one down, neither a bar.
				const double Gy = Y + 12.0;
				if (S.Good > 0) B.Tri(OnDesk + 3, 20.0, Gy + 4.0, 29.0, Gy + 4.0, 24.5, Gy - 4.5, C);
				else if (S.Good < 0) B.Tri(OnDesk + 3, 20.0, Gy - 4.0, 29.0, Gy - 4.0, 24.5, Gy + 4.5, C);
				else B.Box(OnDesk + 3, 20.5, Gy - 1.5, 8.0, 3.0, C);
				for (size_t L = 0; L < I.Cut.size(); ++L) B.Say(OnDesk + 3, 35.0, Y + 12.0 + 15.0 * static_cast<double>(L), I.Cut[L], 10, N == 0, Cream);
				if (S.bPlace) B.Spot(12.0, Y, W, H, Name);
				B.Fade = Was;
				if (A * Was >= 0.3) I.Plates.push_back({ 12.0, Y, W, H });
				Y += H + 4.0;
			}
		}

		/** The same where he can do something about them (the rules' `fish`): whose ship they are at, the key that turns her away, and a
		 * line that shortens as they run. Once all of those are turning, it says so instead. */
		void FishWarning(Desk::Inner& I, Brush& B, double& Y)
		{
			// (the soonest of those that do nothing yet; when all are turning, the soonest of them)
			const Piece* First = nullptr;
			int Still = 0, Turning = 0;
			for (const Piece& P : I.Pieces)
			{
				if (!P.bMine || !P.Live() || P.FishIn < 0.0) continue;
				const bool bTurns = P.bDodging || P.bDodgeAsked || !P.Heeds();
				++(bTurns ? Turning : Still);
				const bool bFirstTurns = First && (First->bDodging || First->bDodgeAsked || !First->Heeds());
				if (!First || (bFirstTurns && !bTurns) || (bFirstTurns == bTurns && P.FishIn < First->FishIn)) First = &P;
			}
			if (!First || I.bWaiting) return;
			I.Warned = First->Id;
			const int More = (Still ? Still : Turning) - 1;
			const std::string Head = "Torpedoes at " + Hers(*First, false) + (More > 1 ? " and " + std::to_string(More) + " more ships" : More == 1 ? std::string(" and one more ship") : std::string()) + "!";
			const std::string Tail = Still ? std::string() : More > 0 || First->Ships0 > 1 ? "They are turning away" : First->Heeds() ? "She is turning away" : "She cannot turn away";
			char Name[24];
			std::snprintf(Name, sizeof(Name), "look:%d", First->Id);
			const double Hw = B.Wide(Head, 12, true), Tw = Still ? Button(B, 0, 0.0, 0.0, 22.0, "TURN AWAY", "T", "evade", true, false, false) : B.Wide(Tail, 11, false);
			const double W = 34.0 + Hw + 12.0 + Tw + (Still ? 6.0 : 14.0), X = (I.W - W) / 2.0, H = 32.0;
			const double Beat = Still ? 0.65 + 0.35 * std::sin(I.Now * 7.0) : 0.55;
			B.Round(OnDesk, X, Y, W, H, 4.0, Ink{ 0x3A130B, 0.86f }, Alarm.At(Beat), 1.6);
			B.Tri(OnDesk + 3, X + 10.0, Y + 20.5, X + 26.0, Y + 20.5, X + 18.0, Y + 7.0, Alarm);
			B.Say(OnDesk + 3, X + 34.0, Y + 14.0, Head, 12, true, White);
			// How long till they are there: the line shortens as they run.
			const double Left0 = std::max(0.0, First->FishIn - std::max(0.0, I.ShownT - I.T));
			B.Box(OnDesk + 1, X + 34.0, Y + H - 7.0, Hw, 2.0, Dark.At(0.7));
			B.Box(OnDesk + 2, X + 34.0, Y + H - 7.0, Hw * std::clamp(Left0 / std::max(1.0, First->FishRun), 0.0, 1.0), 2.0, Alarm);
			B.Spot(X, Y, W, H, Name);
			if (Still) Button(B, OnDesk + 4, X + 46.0 + Hw, Y + 5.0, 22.0, "TURN AWAY", "T", "evade", true);
			else B.Say(OnDesk + 3, X + 46.0 + Hw, Y + H / 2.0, Tail, 11, false, Pale);
			I.Plates.push_back({ X, Y, W, H });
			Y += H + 8.0;
		}

		/** Torpedoes coming at his ships: said over everything else till they have passed. */
		void Warning(Desk::Inner& I, Brush& B, double& Y)
		{
			I.Warned = -1;
			I.WarnedMore = 0;
			if (I.bAdmiral) return FishWarning(I, B, Y);
			const Salvo* First = nullptr;
			for (const Salvo& S : I.Salvos)
			{
				if (S.bMine || S.Until <= I.ShownT) continue;
				const Piece* P = I.Find(S.At);
				if (!P)
				{
					// (told by no event: whoever of his is nearest where they run)
					double Best = 1500.0;
					for (const Piece& Q : I.Pieces)
						if (Q.bMine && Q.Live())
							if (const double D = std::hypot(Q.X - S.X1, Q.Y - S.Y1); D < Best) { Best = D; P = &Q; }
				}
				if (!P || !P->bMine || !P->Live()) continue;
				++I.WarnedMore;
				if (!First || S.Until < First->Until) { First = &S; I.Warned = P->Id; }
			}
			if (!First || I.bWaiting) { I.Warned = -1; return; }
			--I.WarnedMore;
			const Piece& P = *I.Find(I.Warned);
			double Bear = std::atan2(First->X0 - P.PlaceX(), First->Y0 - P.PlaceY()) * 360.0 / Circle - P.Heading();
			while (Bear > 180.0) Bear -= 360.0;
			while (Bear < -180.0) Bear += 360.0;
			// (left and right for whoever does not know port from starboard: of the ship, not of the picture)
			const bool bMany = P.Ships0 > 1;
			const std::string Side = std::abs(Bear) < 30.0 ? std::string("ahead") : std::abs(Bear) > 150.0 ? std::string("behind") : (bMany ? std::string("their ") : std::string("her ")) + (Bear < 0.0 ? "left" : "right");
			const std::string Head = "Torpedoes at " + Hers(P, false) + "!", Tail = "From " + Side + "." + (P.CombUntil <= I.T ? "" : bMany ? "  They are turning away." : "  She is turning away.");
			char Name[24];
			std::snprintf(Name, sizeof(Name), "look:%d", P.Id);
			const double Hw = B.Wide(Head, 12, true), Tw = B.Wide(Tail, 10, false), W = 34.0 + Hw + 12.0 + Tw + 14.0, X = (I.W - W) / 2.0, H = 28.0;
			const double Beat = 0.65 + 0.35 * std::sin(I.Now * 7.0);
			B.Round(OnDesk, X, Y, W, H, 4.0, Ink{ 0x3A130B, 0.82f }, Alarm.At(Beat), 1.6);
			B.Tri(OnDesk + 3, X + 10.0, Y + 20.0, X + 26.0, Y + 20.0, X + 18.0, Y + 6.5, Alarm);
			B.Say(OnDesk + 3, X + 34.0, Y + H / 2.0, Head, 12, true, White);
			B.Say(OnDesk + 3, X + 46.0 + Hw, Y + H / 2.0, Tail, 10, false, Pale);
			B.Spot(X, Y, W, H, Name);
			I.Plates.push_back({ X, Y, W, H });
			Y += H + 8.0;
		}

		/** The moon as it stands over this battle, small: its lit part, or an empty ring where there is none. */
		void Moon(Brush& B, int L, double X, double Y, double R, const NightNow& N)
		{
			const bool bUp = N.Up > 0.0 && N.Lit >= 0.06;
			B.Round(L, X - R, Y - R, 2.0 * R, 2.0 * R, R, bUp ? Dark.At(0.9) : Ink{ 0, 0.0f }, Cream.At(bUp ? 0.35 : 0.5), 1.0);
			if (!bUp) return;
			// (thin slices: each runs from the limb to the line between light and dark)
			const double Edge = 1.0 - 2.0 * N.Lit, Step = 1.0;
			for (double H = -R + 0.5; H < R; H += Step)
			{
				const double Half = std::sqrt(std::max(0.0, R * R - H * H));
				B.Box(L + 1, X + Edge * Half, Y + H - Step / 2.0, Half * (1.0 - Edge), Step, Pale);
			}
		}

		/** By night, till a gun has fired: how near the enemy is, whether he seems to know of us, and the two things to do about it. */
		void NightLine(Desk::Inner& I, Brush& B, double& Y)
		{
			const NightNow& N = I.Night;
			if (!I.Stealing() || I.bLeap || (I.bWaiting && !I.bCardFolded)) return;
			const bool bSilent = I.Silent(), bNear = N.Metres >= 0.0, bFound = N.bSighted && !N.bHidden;
			const std::string Head = !N.bSighted ? std::string("Nobody in sight") : bNear ? "Enemy at " + Far(N.Metres) : std::string("Lost from sight");
			const std::string Tail = !N.bSighted ? std::string() : bFound ? std::string("They have seen you") : std::string("No sign they have seen you");
			const char* const Order = bSilent ? "OPEN FIRE" : "HOLD FIRE";
			const bool bStarOff = !N.bInReach || N.StarIn > 0, bNow = bSilent && N.bSighted && bNear && (bFound || N.Metres <= OpenFrom);
			const double H = 30.0, Bh = 22.0, Hw = B.Wide(Head, 11, true), Tw = Tail.empty() ? 0.0 : B.Wide(Tail, 10, false) + 10.0;
			const double Fw = Button(B, 0, 0.0, 0.0, Bh, Order, "Z", "holdfire", false, false, false), Sw = Button(B, 0, 0.0, 0.0, Bh, "STAR SHELL", "X", "star", false, false, false);
			const double W = 32.0 + Hw + Tw + 14.0 + Fw + 4.0 + Sw + 5.0, X = (I.W - W) / 2.0, Cy = Y + H / 2.0;
			B.Round(OnDesk, X, Y, W, H, 5.0, Dark.At(0.66), (bFound ? Alarm : Cream).At(bFound ? 0.8 : 0.14), 1.0);
			Moon(B, OnDesk + 1, X + 17.0, Cy, 7.0, N);
			B.Say(OnDesk + 3, X + 32.0, Cy, Head, 11, true, N.bSighted ? Pale : Cream.At(0.8));
			if (!Tail.empty()) B.Say(OnDesk + 3, X + 42.0 + Hw, Cy, Tail, 10, false, bFound ? Ink{ 0xF0A184, 1.0f } : Cream.At(0.85));
			const double Bx = X + 32.0 + Hw + Tw + 14.0;
			Button(B, OnDesk + 1, Bx, Cy - Bh / 2.0, Bh, Order, "Z", "holdfire", bNow);
			Button(B, OnDesk + 1, Bx + Fw + 4.0, Cy - Bh / 2.0, Bh, "STAR SHELL", "X", "star", false, bStarOff);
			I.Plates.push_back({ X, Y, W, H });
			Y += H + 8.0;
		}

		void BannerLine(Desk::Inner& I, Brush& B, double& Y)
		{
			const double Left0 = I.BannerUntil - I.Now;
			if (Left0 <= 0.0 || I.Banner.empty()) return;
			const double Was = B.Fade;
			B.Fade = Was * std::clamp(Left0 * 1.6, 0.0, 1.0);
			// (over the large plot it needs a plate of its own)
			const double Wd = B.Wide(I.Banner, 17, true) + 36.0;
			I.Headline = { I.W / 2.0 - Wd / 2.0, Y + 1.0, Wd, 30.0 };
			if (I.bLarge) B.Round(OnTip - 1, I.W / 2.0 - Wd / 2.0, Y + 1.0, Wd, 30.0, 5.0, Dark.At(0.8));
			B.SayBare(OnTip, I.W / 2.0, Y + 16.0, I.Banner, 17, true, Pale, 0.5);
			B.Fade = Was;
			Y += 36.0;
		}

		// ---- The foot of the picture -----------------------------------------------------------------------------------

		/** The number key of a card, on its corner. */
		void KeyBadge(Brush& B, double Cx, double Y, std::string_view Key)
		{
			B.Round(OnDesk + 3, Cx - 1.0, Y - 6.0, 13.0, 13.0, 3.0, Pale);
			B.Say(OnDesk + 4, Cx + 5.5, Y + 0.5, Key, 8, true, Dark, 0.5);
		}

		/** The gun turrets of a ship that has lost one or more, as a row of small squares: a full one still fires, an empty one is out. */
		void Turrets(Brush& B, int L, double X, double Y, const Piece& P, double A)
		{
			const double Step = std::min(7.0, 34.0 / P.Turrets), One = Step - 2.0;
			for (int K = 0; K < P.Turrets; ++K)
			{
				const bool bOut = K >= P.Turrets - P.TurretsOut;
				B.Round(L, X + K * Step, Y, One, 4.0, 1.0, bOut ? Dark.At(0.7 * A) : Pale.At(A), bOut ? Alarm.At(0.9 * A) : Pale.At(0.0), bOut ? 1.0 : 0.0);
			}
		}

		/** One piece's card in the tray. */
		void ShipCard(Desk::Inner& I, Brush& B, const Piece& P, double Cx, double Y, double W, double H)
		{
			const bool bHand = I.InHand(P.Id), bHot = I.InTheBox(P.Id) || (I.bPointer && I.Over.What == Under::Ship && I.Over.Piece == P.Id), bOut = !P.Live(), bGoing = P.State == Being::Routing;
			const double Hurt = std::clamp(1.0 - (I.Now - P.HurtAt) / 1.2, 0.0, 1.0);
			B.Round(OnDesk, Cx, Y, W, H, 4.0, bHand ? Ink{ 0x3A2E15, 0.86f } : Dark.At(bOut ? 0.35 : bHot ? 0.8 : PlateA), Hurt > 0.0 && !bHand ? Alarm.At(0.3 + 0.7 * Hurt) : bHand ? Gold : Cream.At(bHot ? 0.6 : 0.12), bHand ? 1.8 : 1.0);
			const double A = bOut ? 0.35 : bGoing ? 0.6 : 1.0;
			const Ink Hull0 = (bHand ? Gold : Cream).At(0.9 * A);
			if (W >= 96.0)
			{
				Outline(B, OnDesk + 2, Cx + 7.0, Y + (P.SaysTurrets() ? 17.5 : 19.0), 34.0, P.What, Hull0);
				if (P.SaysTurrets()) Turrets(B, OnDesk + 2, Cx + 7.0, Y + H - 17.5, P, A);
				bool bBad = false;
				const char* State = Plight(P, I, bBad);
				const bool bWideCard = W >= 118.0;
				// "Battleship 1", "Rodney"; on a narrower card "Battleship" is said by her outline, and her number stands by it.
				const std::string Name = bWideCard ? P.Name : P.Name.substr(P.Name.rfind(' ') == std::string::npos ? 0 : P.Name.rfind(' ') + 1);
				const double Nx = Cx + 47.0;
				if (bWideCard || !P.Rank.empty()) { const int Size = bWideCard ? 9 : 8; B.Say(OnDesk + 3, Nx, Y + 13.0, Fit(B, P.Name, Size, true, W - 52.0), Size, true, Cream.At(A)); }
				else B.Say(OnDesk + 3, Nx, Y + 13.0, Name, 11, true, Cream.At(A));
				const Told& O = P.bAsked ? P.Asked : P.Order;
				const char* Doing = bOut ? (P.State == Being::Gone ? "lost" : "out") : O.What == Deed::Attack ? (P.What == Kind::Carrier ? "striking" : "engaging") : O.What == Deed::Move ? "steering" : O.What == Deed::Hold ? "holding" : O.What == Deed::Broadside ? "side-on" : O.What == Deed::Leave ? "leaving" : P.Foe >= 0 ? "firing" : "";
				// (cards are narrow: the shorter word for it before one cut short)
				std::string Word0 = State ? State : Doing;
				for (int Try = 1; State && Try < 3 && B.Wide(Word0, 8, true) > Cx + W - 5.0 - Nx; ++Try) Word0 = Shorter(State, Try);
				if (!Word0.empty()) B.Say(OnDesk + 3, Nx, Y + 26.0, Fit(B, Word0, 8, State != nullptr, Cx + W - 5.0 - Nx), 8, State != nullptr, State ? (bBad ? Alarm.At(A) : Pale.At(A)) : (P.bAsked ? Gold.At(0.6) : Cream.At(0.62 * A)));
			}
			else
			{
				const double Sw = std::min(W - 22.0, 34.0);
				// (one with a name has it over her outline, right across the card)
				const bool bByName = !P.Rank.empty();
				Outline(B, OnDesk + 2, Cx + 5.0, Y + (bByName ? 28.5 : 20.0), Sw, P.What, Hull0);
				const size_t Cut0 = P.Name.rfind(' ');
				bool bBad = false;
				if (Plight(P, I, bBad) && bBad && !bOut) B.Tri(OnDesk + 3, Cx + W - 13.0, Y + 23.5, Cx + W - 5.0, Y + 23.5, Cx + W - 9.0, Y + 17.0, Alarm);
				if (bByName) B.Say(OnDesk + 3, Cx + W / 2.0, Y + 9.5, Fit(B, P.Name, 8, true, W - 6.0), 8, true, Cream.At(A), 0.5);
				else B.Say(OnDesk + 3, Cx + W - 5.0, Y + 10.5, Cut0 == std::string::npos ? P.Name.substr(0, 2) : P.Name.substr(Cut0 + 1), 9, true, Cream.At(A), 1.0);
			}
			Strength(B, OnDesk + 2, Cx + 6.0, Y + H - 7.0, W - 12.0, 3.4, P, Gold.At(A));
			// (in a crowded tray the kind's own card has its number: hers only when she is tied otherwise)
			if (P.Group > 0 && !bOut && !(I.Crowded() && !I.KeyOf(P.What).empty())) KeyBadge(B, Cx, Y, std::string(1, static_cast<char>('0' + P.Group)));
			if (I.Lock == P.Id) B.Tri(OnDesk + 3, Cx + W / 2.0 - 5.0, Y - 7.0, Cx + W / 2.0 + 5.0, Y - 7.0, Cx + W / 2.0, Y - 1.0, Pale);
			if (B.Fade >= 0.3)
			{
				Desk::Inner::Painted M;
				M.Piece = P.Id;
				M.At = Zone{ Cx, Y, W, H };
				M.bCard = true;
				I.Marks.push_back(M);
			}
		}

		/** To the cards that found no place, at both ends of the tray. */
		void TrayArrows(Desk::Inner& I, Brush& B, double X, double Total, double Y, double H, bool bFirst, bool bLast)
		{
			for (const bool bMore : { false, true })
			{
				const double Ax = bMore ? X + Total + 4.0 : X - 20.0;
				const bool bOff = bMore ? bLast : bFirst;
				B.Round(OnDesk, Ax, Y, 16.0, H, 3.0, Dark.At(PlateA));
				const double Cy = Y + H / 2.0, Tip0 = bMore ? Ax + 12.0 : Ax + 4.0, Back = bMore ? Ax + 5.0 : Ax + 11.0;
				B.Tri(OnDesk + 3, Back, Cy - 6.0, Back, Cy + 6.0, Tip0, Cy, Cream.At(bOff ? 0.25 : 0.9));
				B.Spot(Ax, Y, 16.0, H, bMore ? "tray:more" : "tray:less", bOff);
				I.Plates.push_back({ Ax, Y, 16.0, H });
			}
		}

		/** The card of all ships of a kind: how many are left, the worst hull in words, and every hull as a stroke of its foot. */
		void KindCard(Desk::Inner& I, Brush& B, int K, double Cx, double Y, double W, double H)
		{
			int Left = 0, All = 0, Pieces0 = 0, Held = 0, Heed = 0;
			double Worst = 2.0;
			bool bAlarm = false, bHot = false;
			for (const Piece& P : I.Pieces)
			{
				if (!P.bMine || static_cast<int>(P.What) != K) continue;
				++Pieces0;
				All += P.Ships0;
				Held += I.InHand(P.Id);
				Heed += P.Heeds();
				bHot = bHot || I.InTheBox(P.Id);
				if (!P.Live()) continue;
				Left += P.Ships;
				Worst = std::min(Worst, P.Hull());
				bAlarm = bAlarm || P.Hull() < 0.35 || (P.FishIn >= 0.0 && !P.bDodging && !P.bDodgeAsked);
			}
			char Name[12];
			std::snprintf(Name, sizeof(Name), "group:%d", K);
			bHot = bHot || B.Hot(Name);
			const bool bOut = Left == 0, bOpen = I.TrayOpen == K, bAllHeld = Held > 0 && Held == Heed;
			const double A = bOut ? 0.4 : 1.0;
			B.Round(OnDesk, Cx, Y, W, H, 4.0, Held ? Ink{ 0x3A2E15, 0.86f } : Dark.At(bOut ? 0.35 : bHot ? 0.8 : PlateA), Held ? Gold.At(bAllHeld ? 1.0 : 0.6) : Cream.At(bHot ? 0.6 : 0.12), bAllHeld ? 1.8 : 1.0);
			Outline(B, OnDesk + 2, Cx + 7.0, Y + 19.0, 34.0, static_cast<Kind>(K), (Held ? Gold : Cream).At(0.9 * A));
			const double Nx = Cx + 47.0, Room = Cx + W - 5.0 - Nx;
			std::string Who = KindWord(static_cast<Kind>(K), All != 1);
			const std::string Count = Left < All ? std::to_string(Left) + " of " + std::to_string(All) : std::to_string(All);
			if (bOut || All == 1) Who[0] = static_cast<char>(Who[0] - 32);
			// (room for the arrow; a narrow card says only how many are left, and the pointer's words of how many there were)
			else Who = (B.Wide(Count + " " + Who, 9, true) > Room - 14.0 ? std::to_string(Left) : Count) + " " + Who;
			char Hurt[24];
			std::snprintf(Hurt, sizeof(Hurt), "%d%%", static_cast<int>(std::lround(std::clamp(Worst, 0.0, 1.0) * 100.0)));
			const std::string Hull0 = Worst > 0.995 ? std::string(All == 1 ? "unhurt" : "all unhurt") : (All == 1 ? "hull " : "worst hit: ") + std::string(Hurt) + (All == 1 ? "" : " left");
			std::string Says = bOut ? std::string(All == 1 ? "lost" : "none left") : Heed == 0 ? std::string("breaking off") : Hull0;
			const std::string Brief = Worst > 0.995 ? std::string("unhurt") : (All == 1 ? "hull " : "worst ") + std::string(Hurt);
			if (B.Wide(Says, 8, false) > Room) Says = Brief;
			// (a narrow card: her outline says the kind, and the figures alone are left)
			const bool bWords = W >= 140.0;
			if (bWords) B.Say(OnDesk + 3, Nx, Y + 13.0, Who, 9, true, Cream.At(A));
			else
			{
				B.Say(OnDesk + 3, Nx, Y + 13.0, bOut ? std::string(All == 1 ? "lost" : "none left") : All == 1 ? std::string("1") : Count, 9, true, Cream.At(A));
				Says = bOut ? std::string() : Heed == 0 ? std::string("leaving") : Brief;
			}
			if (!Says.empty()) B.Say(OnDesk + 3, Nx, Y + 26.0, Fit(B, Says, 8, false, Room), 8, false, bAlarm && !bOut ? Ink{ 0xF0A184, 1.0f } : Cream.At(0.72 * A));
			// Which way a click moves her ships' cards: out beside this one, or in again.
			if (!bOut)
			{
				const double Tx = Cx + W - 12.0, Ty = Y + 12.5, D = bOpen ? -1.0 : 1.0;
				B.Tri(OnDesk + 3, Tx - 2.5 * D, Ty - 4.0, Tx - 2.5 * D, Ty + 4.0, Tx + 3.0 * D, Ty, (bHot ? White : Gold).At(0.9));
			}
			const int Strokes = std::min(Pieces0, 16);
			const double Gap = Strokes > 1 ? 2.0 : 0.0, One = (W - 12.0 - Gap * (Strokes - 1)) / std::max(1, Strokes);
			int J = 0;
			for (const Piece& P : I.Pieces)
			{
				if (!P.bMine || static_cast<int>(P.What) != K || J >= Strokes) continue;
				const double Full = !P.Live() ? 0.0 : P.Ships0 > 1 ? P.Str : P.Hull(), X0 = Cx + 6.0 + J * (One + Gap);
				B.Box(OnDesk + 2, X0, Y + H - 7.0, One, 3.4, Dark.At(0.75));
				if (Full > 0.0) B.Box(OnDesk + 3, X0, Y + H - 7.0, One * std::max(Full, 0.08), 3.4, Full < 0.35 ? Alarm : Gold);
				++J;
			}
			if (const std::string Key = I.KeyOf(static_cast<Kind>(K)); !Key.empty() && !bOut) KeyBadge(B, Cx, Y, Key);
			B.Spot(Cx, Y, W, H, Name, bOut);
		}

		/** The tray of a large fleet: a card for each kind of ship, and to the right of them those of the ships of the kind he has taken
		 * up. The kinds' cards keep their places whichever is open, so that a second click falls on the same one. */
		void KindTray(Desk::Inner& I, Brush& B, double PlotLeft, double& Top, double& Middle)
		{
			int Of[4] = {}, Kinds = 0, Most = 0;
			for (const Piece& P : I.Pieces)
				if (P.bMine) ++Of[static_cast<int>(P.What)];
			for (const int N : Of) { Kinds += N > 0; Most = std::max(Most, N); }
			if (I.TrayOpen >= 0 && std::none_of(I.Hand.begin(), I.Hand.end(), [&I](int Id) { const Piece* P = I.Find(Id); return P && static_cast<int>(P->What) == I.TrayOpen; })) I.TrayOpen = -1;
			const double Gap = 4.0, Apart = 10.0, Room = PlotLeft - 24.0, H = 40.0, Y = I.H - 12.0 - H;
			// The widest cards with which the largest kind can stand open beside the others.
			static const double Sizes[4][2] = { { 156.0, 58.0 }, { 156.0, 50.0 }, { 112.0, 54.0 }, { 112.0, 48.0 } };
			double Kw = 112.0, Sw = 48.0, All = 1e9;
			for (int K = 0; K < 4 && All > Room; ++K)
			{
				Kw = Sizes[K][0];
				Sw = Sizes[K][1];
				All = Kinds * (Kw + Gap) - Gap + Apart + Most * (Sw + Gap) - Gap;
			}
			// (no room for that: as many of them as there is place for, and an arrow to the rest)
			const double Closed = Kinds * (Kw + Gap) - Gap;
			const int Mine = I.TrayOpen >= 0 ? Of[I.TrayOpen] : 0, Fits = std::clamp(static_cast<int>((Room - Closed - (Closed + Apart + Mine * (Sw + Gap) - Gap > Room ? 50.0 : Apart) + Gap) / (Sw + Gap)), std::min(1, Mine), Mine);
			I.TrayFits = std::max(1, Fits);
			I.TrayFrom = std::clamp(I.TrayFrom, 0, Mine - Fits);
			const double X = std::max(12.0, std::min((I.W - Closed) / 2.0, PlotLeft - 12.0 - All));
			Top = Y;
			Middle = I.W / 2.0;
			double Cx = X;
			for (int K = 0; K < 4; ++K)
				if (Of[K]) { KindCard(I, B, K, Cx, Y, Kw, H); Cx += Kw + Gap; }
			const double Sx = Cx - Gap + (Fits < Mine ? 26.0 : Apart), Shown0 = Fits * (Sw + Gap) - Gap;
			int J = -1;
			for (const Piece& P : I.Pieces)
				if (P.bMine && static_cast<int>(P.What) == I.TrayOpen && ++J >= I.TrayFrom && J < I.TrayFrom + Fits) ShipCard(I, B, P, Sx + (J - I.TrayFrom) * (Sw + Gap), Y, Sw, H);
			if (Fits < Mine) TrayArrows(I, B, Sx, Shown0, Y, H, I.TrayFrom == 0, I.TrayFrom + Fits >= Mine);
			const double Total = Mine ? Sx + Shown0 - X : Closed;
			I.TagTaken.push_back({ X, Y, X + Total, Y + H });
			I.Plates.push_back({ X, Y - 2.0, Total, H + 14.0 });
		}

		void Tray(Desk::Inner& I, Brush& B, double PlotLeft, double& Top, double& Middle)
		{
			const std::vector<int> All = I.Trayed();
			const int N = static_cast<int>(All.size());
			Top = I.H - 12.0;
			Middle = I.W / 2.0;
			if (!N) return;
			if (I.Crowded()) return KindTray(I, B, PlotLeft, Top, Middle);
			const double Gap = 4.0, Room = PlotLeft - 24.0, Want = N <= 10 ? 126.0 : N <= 14 ? 98.0 : 66.0;
			double W = std::min(Want, (Room + Gap) / N - Gap);
			int Fits = N;
			if (W < 48.0) { W = 48.0; Fits = std::clamp(static_cast<int>((Room - 40.0 + Gap) / (W + Gap)), 1, N); }
			I.TrayFits = Fits;
			I.TrayFrom = std::clamp(I.TrayFrom, 0, N - Fits);
			const double H = W >= 96.0 ? 40.0 : 34.0, Total = Fits * (W + Gap) - Gap, Y = I.H - 12.0 - H;
			double X = std::min((I.W - Total) / 2.0, PlotLeft - 12.0 - Total);
			X = std::max(X, Fits < N ? 32.0 : 12.0);
			Top = Y;
			Middle = X + Total / 2.0;
			if (Fits < N) TrayArrows(I, B, X, Total, Y, H, I.TrayFrom == 0, I.TrayFrom + Fits >= N);
			for (int J = 0; J < Fits; ++J)
				ShipCard(I, B, *I.Find(All[static_cast<size_t>(I.TrayFrom + J)]), X + J * (W + Gap), Y, W, H);
			I.TagTaken.push_back({ X, Y, X + Total, Y + H });
			I.Plates.push_back({ X, Y - 2.0, Total, H + 14.0 });
		}

		/** A dye of SeaDye's as the desk shows it: its word, and its ink. */
		struct DyeSeen { const char* Word; Ink Is; };
		DyeSeen DyeOf(const std::string& Dye)
		{
			if (Dye == "red") return { "RED", { 0xD9544D, 1.0f } };
			if (Dye == "yellow") return { "YELLOW", { 0xE6C65C, 1.0f } };
			if (Dye == "green") return { "GREEN", { 0x72C26C, 1.0f } };
			if (Dye == "orange") return { "ORANGE", { 0xE58B3A, 1.0f } };
			if (Dye == "pink") return { "PINK", { 0xEBA0BE, 1.0f } };
			if (Dye == "blue") return { "BLUE", { 0x639BDE, 1.0f } };
			return { "WHITE", { 0xF2F2F2, 1.0f } };
		}

		/** What is in hand and what it may be told: only while something is in hand. */
		void Orders(Desk::Inner& I, Brush& B, double PlotLeft, double Middle, double& Top)
		{
			if (I.Hand.empty()) return;
			int Ships = 0, Flank = 0, Hold = 0, Carriers = 0, Side = 0;
			for (const int Id : I.Hand)
			{
				const Piece& P = *I.Find(Id);
				Ships += P.Ships;
				Flank += (P.GaitAsked >= 0 ? P.GaitAsked : P.Gait) == 2;
				Hold += (P.bAsked ? P.Asked : P.Order).What == Deed::Hold;
				Carriers += P.What == Kind::Carrier;
				Side += (P.bAsked ? P.Asked : P.Order).What == Deed::Broadside;
			}
			const Piece& Lead = *I.Find(I.Hand.front());
			const int N = static_cast<int>(I.Hand.size());
			const std::string Who = N == 1 ? "Your " + Lead.Rank + Lead.Called : std::to_string(Ships) + " ships in hand", What = N == 1 ? I.Doing(Lead) : std::string();
			struct One { const char* Words; const char* Key; const char* Name; bool bLit; };
			One All[9];
			int M = 0;
			// (the enemy marked with a left click, for one who has no right button to hand)
			bool bAtHer = true;
			for (const int Id : I.Hand)
			{
				const Piece& P = *I.Find(Id);
				const Told& O = P.bAsked ? P.Asked : P.Order;
				bAtHer = bAtHer && O.What == Deed::Attack && O.Target == I.Marked;
			}
			if (I.Marked >= 0 && !bAtHer) All[M++] = { "ENGAGE", "", "engage", false };
			if (Carriers) All[M++] = { "STRIKE", "K", "strike", I.Armed == Wanted::Strike };
			if (I.bAdmiral && Carriers < N && !I.Chasing()) All[M++] = { "BROADSIDE", "B", "broadside", Side > 0 && Side == N - Carriers };
			All[M++] = { "HOLD", "H", "hold", Hold == N };
			All[M++] = { "BREAK OFF", "R", "breakoff", false };
			All[M++] = { "FULL SPEED", "G", "full", Flank == N };
			All[M++] = { I.bAdmiral ? "ALL FIRE ON" : "MAIN EFFORT", "F", "main", I.Armed == Wanted::Main };
			// (one order more, one button less: J goes on, and a double click on her card)
			if (!I.bAdmiral) All[M++] = { "LOCK ON", "J", "lock", I.Lock >= 0 };
			All[M++] = { "RIDE", "V", "ride", false };
			const double H = 34.0, Bh = 24.0, Ww = B.Wide(Who, 11, true);
			double Buttons = 0.0, Last = 0.0;
			for (int K = 0; K < M; ++K) Buttons += Last = Button(B, 0, 0.0, 0.0, Bh, All[K].Words, All[K].Key, All[K].Name, false, false, false) + 4.0;
			// (in a narrow window RIDE, which is for the view alone, gives way; its key goes on)
			if (I.bAdmiral && PlotLeft - 24.0 - Buttons - Ww - 34.0 < 0.0) { Buttons -= Last; --M; }
			// How many of her guns can fire as she lies now, and what to do about it: of the one ship he has picked, nowhere else.
			const int Guns = N == 1 ? I.GunsOf(Lead) : 0;
			const bool bTurns = Lead.bDodging || Lead.bDodgeAsked || (Lead.bAsked ? Lead.Asked : Lead.Order).What == Deed::Broadside;
			const char* const GunWords = Guns == 3 ? "ALL GUNS" : Guns == 2 ? "MOST GUNS" : "FEW GUNS";
			const std::string GunMore = Guns == 0 || Guns == 3 || bTurns ? std::string() : std::string(": turn her side-on (B)");
			double Gw = Guns ? B.Wide(GunWords, 10, true) + 12.0 : 0.0;
			const double Gm = GunMore.empty() ? 0.0 : B.Wide(GunMore, 10, false);
			const double All0 = PlotLeft - 24.0 - Buttons - Ww - 34.0;
			const bool bGuns = Guns && All0 >= Gw, bMore = bGuns && Gm > 0.0 && All0 >= Gw + Gm + 60.0;
			Gw = bGuns ? Gw + (bMore ? Gm : 0.0) : 0.0;
			// The colour of the water her misses throw up, so that he can find her own among the columns: of the one ship he has picked.
			const std::string DyeWords = N != 1 || Lead.Dyes.empty() ? std::string() : Lead.Dyes.size() == 1 ? std::string("HER MISSES SPLASH ") + DyeOf(Lead.Dyes.front()).Word : std::string("THEIR MISSES' COLORS");
			double Dw = DyeWords.empty() ? 0.0 : 14.0 + 12.0 * static_cast<double>(Lead.Dyes.size()) + B.Wide(DyeWords, 9, true);
			if (All0 - Gw - Dw < (What.empty() ? 0.0 : 90.0)) Dw = 0.0;
			Gw += Dw;
			const double Room = All0 - Gw;
			const std::string Says = What.empty() || Room < 60.0 ? std::string() : Fit(B, What, 10, false, std::min(Room, 230.0));
			const double Sw = Says.empty() ? 0.0 : B.Wide(Says, 10, false) + 10.0;
			const double W = 12.0 + Ww + Sw + Gw + 14.0 + Buttons + 1.0;
			const double X = std::clamp(Middle - W / 2.0, 12.0, std::max(12.0, PlotLeft - 12.0 - W)), Y = Top - 8.0 - H, Cy = Y + H / 2.0;
			B.Plate(OnDesk, X, Y, W, H, 5.0, 0.66, Gold.At(0.35));
			B.Say(OnDesk + 3, X + 12.0, Cy, Who, 11, true, Pale);
			if (!Says.empty()) B.Say(OnDesk + 3, X + 22.0 + Ww, Cy, Says, 10, false, Cream.At(Lead.bAsked && N == 1 ? 0.6 : 0.85));
			if (bGuns)
			{
				const double Gx = X + 12.0 + Ww + Sw + 12.0, Wide0 = B.Say(OnDesk + 3, Gx, Cy, GunWords, 10, true, Guns == 3 ? Gold : Guns == 2 ? Pale : Ink{ 0xF0A184, 1.0f });
				if (bMore) B.Say(OnDesk + 3, Gx + Wide0, Cy, GunMore, 10, false, Cream.At(0.9));
			}
			if (Dw > 0.0)
			{
				double Dx = X + 12.0 + Ww + Sw + Gw - Dw + 14.0;
				for (const std::string& Each : Lead.Dyes)
				{
					B.Round(OnDesk + 2, Dx, Cy - 4.0, 8.0, 8.0, 4.0, DyeOf(Each).Is);
					Dx += 12.0;
				}
				B.Say(OnDesk + 3, Dx, Cy, DyeWords, 9, true, Cream.At(0.9));
			}
			double Bx = X + 12.0 + Ww + Sw + Gw + 14.0;
			for (int K = 0; K < M; ++K) Bx += Button(B, OnDesk + 1, Bx, Cy - Bh / 2.0, Bh, All[K].Words, All[K].Key, All[K].Name, All[K].bLit, false, true) + 4.0;
			Top = Y;
		}

		/** One line over the tray: what was refused or said, else a newcomer's tip. */
		void Lines(Desk::Inner& I, Brush& B, double Middle, double& Top)
		{
			if (I.ToastUntil > I.Now && !I.Toast.empty())
			{
				const double Was = B.Fade, W = B.Wide(I.Toast, 11, true) + 28.0, X = std::clamp(Middle - W / 2.0, 12.0, std::max(12.0, I.W - 12.0 - W)), Y = Top - 8.0 - 28.0;
				B.Fade = std::clamp((I.ToastUntil - I.Now) * 2.5, 0.0, 1.0);
				B.Round(OnTip, X, Y, W, 28.0, 5.0, Dark.At(0.8), Pale.At(0.5), 1.0);
				B.Say(OnTip + 3, X + 14.0, Y + 14.0, I.Toast, 11, true, Pale);
				B.Fade = Was;
				I.Plates.push_back({ X, Y, W, 28.0 });
				Top = Y;
			}
			else if (I.Tip >= 0)
			{
				const std::string Words = I.TipWords();
				const double Tw = B.Wide(Words, 11, false), W = Tw + 62.0, X = std::clamp(Middle - W / 2.0, 12.0, std::max(12.0, I.W - 12.0 - W)), Y = Top - 8.0 - 28.0, Cy = Y + 14.0;
				const double Was = B.Fade;
				B.Fade = Was * std::clamp((I.Now - I.TipAt) * 3.0, 0.0, 1.0);
				B.Round(OnTip, X, Y, W, 28.0, 14.0, Ink{ 0x2B2312, 0.86f }, Gold.At(0.75), 1.2);
				B.Round(OnTip + 1, X + 7.0, Cy - 7.5, 15.0, 15.0, 7.5, Gold);
				B.Say(OnTip + 3, X + 14.5, Cy, "?", 10, true, Dark, 0.5);
				B.Say(OnTip + 3, X + 30.0, Cy, Words, 11, false, Cream);
				const double Qx = X + W - 19.0;
				const Ink C = Cream.At(B.Hot("tip") ? 1.0 : 0.6);
				B.Line(OnTip + 3, Qx - 3.5, Cy - 3.5, Qx + 3.5, Cy + 3.5, C, 1.6);
				B.Line(OnTip + 3, Qx - 3.5, Cy + 3.5, Qx + 3.5, Cy - 3.5, C, 1.6);
				B.Spot(Qx - 11.0, Y, 25.0, 28.0, "tip");
				B.Fade = Was;
				I.Plates.push_back({ X, Y, W, 28.0 });
				Top = Y;
			}
		}

		// ---- The plots ---------------------------------------------------------------------------------------------------

		void Plot(Desk::Inner& I, Brush& B, bool bBig)
		{
			Chart& C = I.ChartOf(bBig);
			const Zone& Z = C.At;
			const int L = bBig ? OnDesk + 5 : OnDesk;
			B.Round(L, Z.X, Z.Y, Z.W, Z.H, bBig ? 6.0 : 5.0, Night.At(bBig ? 0.9 : 0.66), Cream.At(bBig ? 0.35 : 0.2), 1.0);
			I.Plates.push_back(Z);
			const double K = std::min(Z.W, Z.H) / C.Span;
			const Zone In{ Z.X + 1.0, Z.Y + 1.0, Z.W - 2.0, Z.H - 2.0 };
			const auto Way = [&](double X0, double Y0, double X1, double Y1, Ink Col, double Thick, bool bDash)
			{
				double Ax = 0.0, Ay = 0.0, Bx = 0.0, By = 0.0;
				I.BoardToPlot(C, X0, Y0, Ax, Ay);
				I.BoardToPlot(C, X1, Y1, Bx, By);
				if (!Within(In, Ax, Ay, Bx, By)) return;
				if (bDash) Dashes(B, L + 1, Ax, Ay, Bx, By, Col, Thick, 5.0, 4.0); else B.Line(L + 1, Ax, Ay, Bx, By, Col, Thick);
			};
			const auto Ring = [&](double X, double Y, double R, Ink Col, double Thick)
			{
				Point P[61];
				int N = 0;
				for (int J = 0; J <= 60; ++J)
				{
					double Px = 0.0, Py = 0.0;
					I.BoardToPlot(C, X + std::sin(Circle * J / 60.0) * R, Y + std::cos(Circle * J / 60.0) * R, Px, Py);
					if (In.Has(Px, Py)) P[N++] = B.At(Px, Py);
					else { B.Stroke(L + 1, P, N, Col, Thick); N = 0; }
				}
				B.Stroke(L + 1, P, N, Col, Thick);
			};
			// The ruled sea, five kilometres a square, and its edge.
			const double Grid = 5000.0;
			for (double G = 0.0; G <= I.FieldSize + 1.0; G += Grid)
			{
				const bool bRim = G < 1.0 || G > I.FieldSize - 1.0;
				Way(G, 0.0, G, I.FieldSize, Cream.At(bRim ? 0.3 : 0.1), 1.0, false);
				Way(0.0, G, I.FieldSize, G, Cream.At(bRim ? 0.3 : 0.1), 1.0, false);
			}
			// What his own eye sees now.
			if (I.Through.SeaUnder && I.Eye == View::Fleet)
			{
				double X[4], Y[4];
				static const double Us[4] = { 0.02, 0.98, 0.98, 0.02 }, Vs[4] = { 0.98, 0.98, 0.0, 0.0 };
				bool bAll = true;
				for (int J = 0; J < 4 && bAll; ++J)
				{
					bool bGot = false;
					for (double V = Vs[J]; V < 0.99 && !bGot; V += 0.06) bGot = I.Through.SeaUnder(Us[J], V, X[J], Y[J]);
					bAll = bGot;
				}
				if (bAll)
					for (int J = 0; J < 4; ++J)
						if (J != 2) // (the far side of it lies past the horizon)
							Way(X[J], Y[J], X[(J + 1) % 4], Y[(J + 1) % 4], Pale.At(0.4), 1.0, false);
			}
			for (const Slick& S : I.Slicks)
			{
				double Px = 0.0, Py = 0.0;
				I.BoardToPlot(C, S.X, S.Y, Px, Py);
				if (!In.Has(Px, Py)) continue;
				const double R = bBig ? 4.5 : 2.6;
				const Ink Col = (S.bMine ? Gold : Slate).At(0.6);
				B.Line(L + 1, Px - R, Py - R, Px + R, Py + R, Col, bBig ? 1.6 : 1.1);
				B.Line(L + 1, Px - R, Py + R, Px + R, Py - R, Col, bBig ? 1.6 : 1.1);
			}
			// Torpedoes on their way: the run made, and its head.
			for (const Salvo& S : I.Salvos)
			{
				const double T = std::clamp((I.ShownT - S.Fired) / std::max(1.0, S.Until - S.Fired), 0.0, 1.0), Hx = S.X0 + (S.X1 - S.X0) * T, Hy = S.Y0 + (S.Y1 - S.Y0) * T;
				const Ink Col = S.bMine ? Pale : Alarm;
				Way(S.X0, S.Y0, Hx, Hy, Col.At(0.5), 1.0, false);
				double Px = 0.0, Py = 0.0;
				I.BoardToPlot(C, Hx, Hy, Px, Py);
				// (over the ships' marks: the one thing on it he must not miss)
				const double R = bBig ? 3.0 : 2.2;
				if (In.Has(Px, Py)) B.Round(L + 4, Px - R, Py - R, 2.0 * R, 2.0 * R, R, Col, Night, 0.8);
			}
			if (I.Hand.size() == 1)
				if (const Piece* P = I.Find(I.Hand.front()); P && P->What != Kind::Carrier) Ring(P->PlaceX(), P->PlaceY(), Rule::Reach[static_cast<int>(P->What)], Gold.At(0.45), 1.0);
			for (const int Id : I.Hand)
			{
				const Piece* P = I.Find(Id);
				const Told& O = P->bAsked ? P->Asked : P->Order;
				const Piece* E = O.What == Deed::Attack ? I.Find(O.Target) : nullptr;
				if (O.What == Deed::Move) Way(P->PlaceX(), P->PlaceY(), O.X, O.Y, Gold.At(P->bAsked ? 0.5 : 0.9), 1.2, true);
				else if (E && E->Live()) Way(P->PlaceX(), P->PlaceY(), E->PlaceX(), E->PlaceY(), Alarm.At(P->bAsked ? 0.5 : 0.85), 1.2, true);
			}
			const int Pointed = I.bPointer && I.Over.What == Under::Ship ? I.Over.Piece : -1;
			// (many on the small one: smaller, or a line of them is one blot)
			const double Mark = bBig ? 10.0 : std::count_if(I.Pieces.begin(), I.Pieces.end(), [](const Piece& P) { return P.Live() && P.bSeen; }) > 24 ? 4.4 : 5.4;
			for (int Turn = 0; Turn < 2; ++Turn)
				for (const Piece& P : I.Pieces)
				{
					if (P.bMine != (Turn == 1) || !P.Live() || !P.bSeen) continue;
					double Px = 0.0, Py = 0.0;
					I.BoardToPlot(C, P.PlaceX(), P.PlaceY(), Px, Py);
					if (!In.Has(Px, Py)) continue;
					const bool bHand = P.bMine && I.InHand(P.Id), bAim = P.Id == I.Marked, bHot = P.Id == Pointed || (I.Left.bPlot && I.InTheBox(P.Id));
					const double Face = P.Heading() * Circle / 360.0, S = std::sin(Face), Co = -std::cos(Face);
					const double Size = (P.Big() ? 1.0 : P.What == Kind::Cruiser ? 0.8 : 0.62) * Mark, Wd = Size * (P.What == Kind::Carrier ? 0.62 : 0.42);
					const Ink Col = (P.bMine ? Gold : SlateWord).At(P.State == Being::Routing ? 0.55 : 1.0);
					if (bBig && P.Way > 0.5) B.Line(L + 1, Px, Py, Px + S * (Size + P.Way * 1.4), Py + Co * (Size + P.Way * 1.4), Col.At(0.5), 1.2);
					if (P.bSmoke)
						for (int J = 1; J <= 3; ++J) B.Round(L + 1, Px - S * Size * J * 0.9 - 3.0 - J, Py - Co * Size * J * 0.9 - 3.0 - J, 6.0 + 2.0 * J, 6.0 + 2.0 * J, 3.0 + J, Cream.At(0.16));
					const double Ax = Px + S * Size, Ay = Py + Co * Size, Bx = Px - S * Size * 0.7 - Co * Wd, By = Py - Co * Size * 0.7 + S * Wd, Dx = Px - S * Size * 0.7 + Co * Wd, Dy = Py - Co * Size * 0.7 - S * Wd;
					if (P.bMine) B.Tri(L + 2, Ax, Ay, Bx, By, Dx, Dy, Col);
					else
					{
						// The enemy's are hollow: told apart without their colour.
						const Point Loop[4] = { B.At(Ax, Ay), B.At(Bx, By), B.At(Dx, Dy), B.At(Ax, Ay) };
						if (bBig) B.Tri(L + 2, Ax, Ay, Bx, By, Dx, Dy, Night.At(0.9));
						B.Stroke(L + 3, Loop, 4, Col, bBig ? 1.6 : 1.0);
					}
					if (bHand || bAim || bHot) B.Round(L + 3, Px - Size - 3.5, Py - Size - 3.5, 2.0 * Size + 7.0, 2.0 * Size + 7.0, Size + 3.5, Ink{ 0, 0.0f }, (P.bMine ? Pale : SlateWord).At(bHand || bAim ? 0.95 : 0.6), bBig ? 1.6 : 1.2);
					if (B.Fade >= 0.3)
					{
						Desk::Inner::Painted M;
						M.Piece = P.Id;
						M.At = Zone{ Px - Size, Py - Size, 2.0 * Size, 2.0 * Size };
						M.bPlot = true;
						I.Marks.push_back(M);
					}
				}
			// (the longest round measure that takes no more than a third of its width)
			double Long = 100.0;
			for (const double Next : { 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
				if (Next * K <= Z.W * (bBig ? 0.3 : 0.36)) Long = Next;
			const double Rule0 = Long * K, Ry = Z.Y + Z.H - 9.0;
			const double Nx = Z.X + 14.0, Ny = Z.Y + (bBig ? 58.0 : 15.0);
			// Names on the large one: the ship he points at, those he has in hand or means, then the great ships that have room for theirs.
			// (the measure and the north have their places first)
			Zone Said[42] = { { Z.X + 9.0, Ry - 7.0, Rule0 + 34.0, 14.0 }, { Nx - 8.0, Ny - 9.0, I.bWind ? 76.0 : 16.0, 24.0 } };
			int Names0 = 2;
			for (int Turn = 0; bBig && Turn < 3; ++Turn)
				for (const Piece& P : I.Pieces)
				{
					const bool bPoint = P.Id == Pointed, bFirst = bPoint || P.Id == I.Marked || (P.bMine && I.InHand(P.Id));
					if (Turn != (bPoint ? 0 : bFirst ? 1 : 2) || (!bFirst && !P.Big()) || !P.Live() || !P.bSeen || Names0 >= 42) continue;
					double Px = 0.0, Py = 0.0;
					I.BoardToPlot(C, P.PlaceX(), P.PlaceY(), Px, Py);
					if (!In.Has(Px, Py)) continue;
					const double Tw = B.Wide(P.Name, 9, bFirst);
					// (to her right, or her left, or over or under her: the first that is free)
					for (int Try = 0; Try < 4; ++Try)
					{
						Zone At{ Try == 1 ? Px - 17.0 - Tw : Try == 0 ? Px + 17.0 : Px - Tw / 2.0, Try == 2 ? Py - 30.0 : Try == 3 ? Py + 16.0 : Py - 7.0, Tw, 14.0 };
						if (At.X <= In.X + 4.0 || At.X + At.W >= In.X + In.W - 4.0 || At.Y <= In.Y + 36.0 || At.Y + At.H >= In.Y + In.H - 4.0) continue;
						bool bWord = false, bFree = true;
						for (int J = 0; J < Names0 && !bWord; ++J) bWord = At.X <= Said[J].X + Said[J].W + 5.0 && At.X + At.W + 5.0 >= Said[J].X && At.Y <= Said[J].Y + Said[J].H && At.Y + At.H >= Said[J].Y;
						if (bWord) continue;
						for (const Desk::Inner::Painted& M : I.Marks)
							if (bFree && M.bPlot && M.Piece != P.Id) bFree = At.X > M.At.X + M.At.W || At.X + At.W < M.At.X || At.Y > M.At.Y + M.At.H || At.Y + At.H < M.At.Y;
						for (const Slick& S : I.Slicks)
						{
							double Sx = 0.0, Sy = 0.0;
							I.BoardToPlot(C, S.X, S.Y, Sx, Sy);
							bFree = bFree && (Sx < At.X - 5.0 || Sx > At.X + At.W + 5.0 || Sy < At.Y - 5.0 || Sy > At.Y + At.H + 5.0);
						}
						// (the one he points at has hers over anything but words)
						if (!bFree && !(bPoint && Try == 3)) continue;
						// (his in his own gold: both fleets have a Battleship 1)
						B.Say(L + 4, At.X, At.Y + 7.0, P.Name, 9, bFirst, (P.bMine ? Gold : SlateWord).At(bFirst ? 1.0 : 0.85));
						Said[Names0++] = At;
						break;
					}
				}
			// North, and the measure.
			B.Tri(L + 3, Nx - 3.5, Ny + 1.0, Nx + 3.5, Ny + 1.0, Nx, Ny - 8.0, Cream.At(0.7));
			B.Say(L + 4, Nx, Ny + 7.0, "N", 8, true, Cream.At(0.7), 0.5);
			if (I.bWind)
			{
				// (it blows from there: an arrow down the wind)
				const double A = I.WindFrom * Circle / 360.0, Wx = Nx + 22.0, Wy = Ny, Ds = -std::sin(A) * 8.0, Dc = std::cos(A) * 8.0;
				B.Line(L + 3, Wx - Ds, Wy - Dc, Wx + Ds, Wy + Dc, Cream.At(0.7), 1.4);
				B.Tri(L + 3, Wx + Ds * 1.5, Wy + Dc * 1.5, Wx + Ds * 0.6 - Dc * 0.45, Wy + Dc * 0.6 + Ds * 0.45, Wx + Ds * 0.6 + Dc * 0.45, Wy + Dc * 0.6 - Ds * 0.45, Cream.At(0.7));
				if (bBig) B.Say(L + 4, Wx + 14.0, Wy, "wind", 8, false, Cream.At(0.7));
			}
			B.Line(L + 3, Z.X + 9.0, Ry, Z.X + 9.0 + Rule0, Ry, Cream.At(0.6), 1.2);
			B.Say(L + 4, Z.X + 13.0 + Rule0, Ry, Long < 1000.0 ? std::to_string(static_cast<int>(Long)) + " m" : std::to_string(static_cast<int>(Long / 1000.0)) + " km", 8, false, Cream.At(0.7));
			// A box being drawn on it, or a line.
			const Grip& G = I.Left.bDown ? I.Left : I.Right;
			if (G.bDrag && G.bPlot && Z.Has(G.X0, G.Y0))
			{
				const double Ex = std::clamp(I.Mx, Z.X, Z.X + Z.W), Ey = std::clamp(I.My, Z.Y, Z.Y + Z.H);
				if (&G == &I.Left) B.Round(L + 3, std::min(G.X0, Ex), std::min(G.Y0, Ey), std::abs(Ex - G.X0), std::abs(Ey - G.Y0), 0.0, Gold.At(0.1), Gold, 1.2);
				else B.Line(L + 3, G.X0, G.Y0, Ex, Ey, Gold, 2.0);
			}
			if (bBig)
			{
				B.Say(L + 4, Z.X + 14.0, Z.Y + 18.0, "THE PLOT", 12, true, Pale);
				// (it gives way to a line cried across the picture's middle)
				if (I.BannerUntil <= I.Now) B.Say(L + 4, Z.X + 104.0, Z.Y + 18.0, "Click or drag a box to pick.  Right-click an enemy to engage, the sea to steer.  The wheel zooms.", 10, false, Cream.At(0.75));
				const double Bw = Button(B, 0, 0.0, 0.0, 24.0, "CLOSE", "O", "plot", false, false, false);
				Button(B, L + 1, Z.X + Z.W - Bw - 8.0, Z.Y + 6.0, 24.0, "CLOSE", "O", "plot", false);
			}
			else
			{
				double Bx = Z.X + Z.W - 23.0;
				for (const char* Key : { "M", "O" })
				{
					const char* const Name = *Key == 'O' ? "plot" : "fold";
					const bool bHot = B.Hot(Name);
					B.Round(L + 4, Bx, Z.Y + 4.0, 19.0, 17.0, 3.0, bHot ? Cream.At(0.35) : Dark.At(0.6), Cream.At(0.2), 1.0);
					if (*Key == 'O')
					{
						// (two corners pulled apart: larger)
						B.Line(L + 5, Bx + 10.5, Z.Y + 8.0, Bx + 14.5, Z.Y + 8.0, Cream, 1.4); B.Line(L + 5, Bx + 14.5, Z.Y + 8.0, Bx + 14.5, Z.Y + 12.0, Cream, 1.4);
						B.Line(L + 5, Bx + 4.5, Z.Y + 13.0, Bx + 4.5, Z.Y + 17.0, Cream, 1.4); B.Line(L + 5, Bx + 4.5, Z.Y + 17.0, Bx + 8.5, Z.Y + 17.0, Cream, 1.4);
						B.Line(L + 5, Bx + 6.0, Z.Y + 15.5, Bx + 13.0, Z.Y + 9.5, Cream, 1.2);
					}
					else B.Line(L + 5, Bx + 5.0, Z.Y + 12.5, Bx + 14.0, Z.Y + 12.5, Cream, 1.8);
					B.Spot(Bx - 1.0, Z.Y + 2.0, 21.0, 21.0, Name);
					Bx -= 22.0;
				}
			}
		}

		// ---- The cards ----------------------------------------------------------------------------------------------------

		std::string OddsWords(double C)
		{
			char P[48];
			std::snprintf(P, sizeof(P), " (the staff gives you %d%%).", static_cast<int>(std::lround(C * 100.0)));
			if (C >= 0.995) return "The staff is sure you will win.";
			if (C <= 0.005) return "The staff gives you no chance of winning.";
			return (C >= 0.8 ? "The odds are well in your favor" : C >= 0.58 ? "The odds lean your way" : C >= 0.42 ? "An even fight" : C >= 0.2 ? "The odds are against you" : "A desperate fight") + std::string(P);
		}

		void SetupCard(Desk::Inner& I, Brush& B)
		{
			if (I.bCardFolded)
			{
				// He is giving orders already: only the way on stands, under the top line.
				const double Bw = Button(B, 0, 0.0, 0.0, 30.0, "BEGIN", "Space", "begin", true, false, false), X = (I.W - Bw) / 2.0;
				Button(B, OnTip, X, 68.0, 30.0, "BEGIN", "Space", "begin", true);
				I.Plates.push_back({ X, 68.0, Bw, 30.0 });
				return;
			}
			const double W = std::min(600.0, I.W - 40.0), X = (I.W - W) / 2.0, In = 28.0;
			// What wins, as whole battles played against the rules have it: ships side-on as the guns come into range win half as
			// many battles again; which ship is fired at, and which the bombers go for, makes no odds. Where the rules have the admiral's
			// orders the lines over the tray teach those as they matter, and the card says only how a ship is told anything at all.
			std::string Big;
			for (const Kind K : { Kind::Battleship, Kind::Cruiser })
				if (I.CountOf(true, K, false) > 0) Big += (Big.empty() ? "" : " and ") + std::string(KindWord(K, true));
			const std::string Advice = I.bAdmiral ? std::string("Click one of your ships to pick her. Then right-click an enemy to fight her, or the sea to steer there. Left alone, your captains fight by themselves.")
				: (I.CountOf(true, Kind::Carrier, false) > 0 ? "Your carriers send their aircraft out by themselves. " : "") + (Big.empty() ? std::string("Left alone, your captains fight by themselves. Give an order only where you want something else.")
				: "As the guns come into range, turn your " + Big + " side-on: right-click the sea to one side of the enemy, and every gun can fire.");
			std::vector<std::string> Aim, Hint, Night0;
			const std::string Enemy = I.Sides[1].Adj.empty() ? std::string("enemy") : I.Sides[1].Adj;
			Cut(B, "Hit their ships until the " + Enemy + " fleet has had enough and breaks off, before yours does.", 11, false, W - 2.0 * In - 70.0, Aim);
			Cut(B, Advice, 11, false, W - 2.0 * In - 70.0, Hint);
			if (I.Night.bOn)
			{
				const NightNow& N = I.Night;
				const bool bMoon = N.Up > 0.0 && N.Lit >= 0.06;
				std::string Words = !bMoon ? "No moon" : N.Lit > 0.65 ? "A bright moon" : N.Lit > 0.35 ? "A half moon" : "A thin moon";
				Words += N.bRadar[0] && N.bRadar[1] ? ", and both fleets have radar. " : N.bRadar[0] ? ", and your radar sees farther than their eyes. " : N.bRadar[1] ? ", and their radar sees farther than your eyes. " : ". ";
				Cut(B, Words + "Nobody fires at what he cannot see. Z holds your fire: dark and silent you come close and hit first. X fires a star shell: a flare that lights them up.", 11, false, W - 2.0 * In - 70.0, Night0);
			}
			const double Dark0 = Night0.empty() ? 0.0 : static_cast<double>(Night0.size()) * 17.0 + 5.0;
			int Kinds = 0;
			for (int K = 0; K < 4; ++K) Kinds += I.CountOf(true, static_cast<Kind>(K), false) + I.CountOf(false, static_cast<Kind>(K), false) > 0;
			const double Fleets = !I.Sides[0].Names.empty() || !I.Sides[1].Names.empty() ? 17.0 : 0.0;
			const double H = 74.0 + 38.0 + Fleets + 25.0 * Kinds + 12.0 + 42.0 + static_cast<double>(Aim.size() + Hint.size()) * 17.0 + 5.0 + Dark0 + 10.0 + 34.0 + 18.0;
			double Y = std::max(72.0, (I.H - H) * 0.34);
			B.Plate(OnCard, X, Y, W, H, 8.0, 0.88, Gold.At(0.5));
			B.Say(OnCard + 3, I.W / 2.0, Y + 30.0, Fit(B, I.Title.empty() ? std::string("A battle at sea") : I.Title, 18, true, W - 2.0 * In), 18, true, Pale, 0.5);
			std::string Where = I.ZoneName;
			if (!I.Date.empty()) Where += (Where.empty() ? "" : "  \xC2\xB7  ") + I.Date;
			B.Say(OnCard + 3, I.W / 2.0, Y + 54.0, Fit(B, Where, 11, false, W - 2.0 * In), 11, false, Cream.At(0.75), 0.5);
			Y += 74.0;
			B.Box(OnCard + 1, X + In, Y, W - 2.0 * In, 1.0, Cream.At(0.2));
			// His on the left, theirs on the right, the kinds between them.
			for (int S = 0; S < 2; ++S)
			{
				const std::string Head = S ? Capitals(Enemy) + " FLEET" : std::string("YOUR FLEET");
				const double Edge = S ? X + W - In : X + In, A = S ? 1.0 : 0.0, Dir = S ? -1.0 : 1.0;
				B.Flag(OnCard + 2, S ? Edge - 34.0 : Edge, Y + 12.0, 34.0, 22.0, S);
				B.Say(OnCard + 3, Edge + Dir * 44.0, Y + 23.0, Head, 11, true, S ? SlateWord : Gold, A);
				if (Fleets <= 0.0) continue;
				std::string Names;
				for (const std::string& N : I.Sides[S].Names) Names += (Names.empty() ? "" : ", ") + N;
				B.Say(OnCard + 3, Edge, Y + 46.0, Fit(B, Names, 10, false, W / 2.0 - In - 12.0), 10, false, Cream.At(0.7), A);
			}
			Y += 38.0 + Fleets;
			for (int K = 0; K < 4; ++K)
			{
				const Kind Of = static_cast<Kind>(K);
				const int Mine = I.CountOf(true, Of, false), Theirs = I.CountOf(false, Of, false);
				if (Mine + Theirs == 0) continue;
				std::string Name = KindWord(Of, true);
				Name[0] = static_cast<char>(Name[0] - 32);
				const double Nw = B.Wide(Name, 11, false), Nx = I.W / 2.0 - (Nw + 46.0) / 2.0, Cy = Y + 12.0, Most = static_cast<double>(std::max({ Mine, Theirs, 1 }));
				Outline(B, OnCard + 2, Nx, Cy + 5.5, 36.0, Of, Cream.At(0.85));
				B.Say(OnCard + 3, Nx + 46.0, Cy, Name, 11, false, Cream);
				// (the count, and a bar of it toward its own side: who has more is seen before it is read)
				const double Span = W / 2.0 - In - 124.0;
				B.Say(OnCard + 3, I.W / 2.0 - 96.0, Cy, std::to_string(Mine), 13, true, Mine ? Gold : Cream.At(0.35), 0.5);
				B.Say(OnCard + 3, I.W / 2.0 + 96.0, Cy, std::to_string(Theirs), 13, true, Theirs ? SlateWord : Cream.At(0.35), 0.5);
				B.Box(OnCard + 2, I.W / 2.0 - 116.0 - Span * Mine / Most, Cy - 2.5, Span * Mine / Most, 5.0, Gold.At(0.8));
				B.Box(OnCard + 2, I.W / 2.0 + 116.0, Cy - 2.5, Span * Theirs / Most, 5.0, Slate.At(0.8));
				Y += 25.0;
			}
			Y += 12.0;
			B.Box(OnCard + 1, X + In, Y, W - 2.0 * In, 1.0, Cream.At(0.2));
			if (I.HeadChance >= 0.0) B.Say(OnCard + 3, I.W / 2.0, Y + 16.0, OddsWords(I.HeadChance), 12, true, Pale, 0.5);
			Y += 42.0;
			B.Say(OnCard + 3, X + In, Y, "THE AIM", 10, true, Gold);
			for (const std::string& L : Aim) { B.Say(OnCard + 3, X + In + 70.0, Y, L, 11, false, Cream); Y += 17.0; }
			Y += 5.0;
			B.Say(OnCard + 3, X + In, Y, I.bAdmiral ? "ORDERS" : "ADVICE", 10, true, Gold);
			for (const std::string& L : Hint) { B.Say(OnCard + 3, X + In + 70.0, Y, L, 11, false, Cream); Y += 17.0; }
			if (!Night0.empty())
			{
				Y += 5.0;
				B.Say(OnCard + 3, X + In, Y, "NIGHT", 10, true, Gold);
				Moon(B, OnCard + 2, X + In + 8.0, Y + 17.0, 6.0, I.Night);
				for (const std::string& L : Night0) { B.Say(OnCard + 3, X + In + 70.0, Y, L, 11, false, Cream); Y += 17.0; }
			}
			Y += 6.0;
			const double Bw = Button(B, 0, 0.0, 0.0, 34.0, "BEGIN", "Space", "begin", true, false, false);
			Button(B, OnCard + 1, (I.W - Bw) / 2.0, Y, 34.0, "BEGIN", "Space", "begin", true);
		}

		void AskCard(Desk::Inner& I, Brush& B)
		{
			const Question Q = I.Asking;
			B.Box(OnCard, 0.0, 0.0, I.W, I.H, Dark.At(0.35));
			const bool bChase = Q == Question::Chase;
			const std::string Broken = "THE " + (I.Sides[1].Adj.empty() ? std::string("ENEMY") : Capitals(I.Sides[1].Adj)) + " FLEET BREAKS OFF";
			const char* const Head = Q == Question::Staff ? "HAND IT TO THE STAFF" : bChase ? Broken.c_str() : Q == Question::EndChase ? "END THE CHASE" : "ALL BREAK OFF";
			const char* const Yes = Q == Question::Staff ? "HAND IT OVER" : bChase ? "END THE BATTLE" : Q == Question::EndChase ? "LET THEM GO" : "BREAK OFF";
			const char* const No = bChase ? "CHASE THEM" : Q == Question::EndChase ? "KEEP CHASING" : "KEEP FIGHTING";
			const char* const YesKey = bChase ? "L" : "Y";
			const char* const NoKey = bChase ? "P" : "N";
			const double W = std::min(520.0, I.W - 40.0), X = (I.W - W) / 2.0;
			Cut(B, I.AskWords(), 12, false, W - 48.0, I.Cut);
			const double H = 44.0 + static_cast<double>(I.Cut.size()) * 19.0 + 14.0 + 32.0 + 18.0;
			double Y = (I.H - H) * 0.42;
			B.Round(OnCard + 1, X, Y, W, H, 8.0, Dark.At(0.92), Gold.At(0.6), 1.2);
			B.Say(OnCard + 4, I.W / 2.0, Y + 25.0, Head, 13, true, Gold, 0.5);
			Y += 51.0;
			for (const std::string& L : I.Cut) { B.Say(OnCard + 4, I.W / 2.0, Y, L, 12, false, Cream, 0.5); Y += 19.0; }
			Y += 6.0;
			const double Aw = Button(B, 0, 0.0, 0.0, 32.0, No, NoKey, "no", false, false, false), Bw = Button(B, 0, 0.0, 0.0, 32.0, Yes, YesKey, "yes", false, false, false);
			const double Bx = (I.W - Aw - Bw - 12.0) / 2.0;
			Button(B, OnCard + 2, Bx, Y, 32.0, No, NoKey, "no", true);
			Button(B, OnCard + 2, Bx + Aw + 12.0, Y, 32.0, Yes, YesKey, "yes", false);
		}

		/** How it ended, as the land battle's card says it: "Close victory" reads as "shut". */
		std::string Verdict(const std::string& Level)
		{
			const size_t At = Level.find(' ');
			const std::string What = At == std::string::npos ? std::string() : Level.substr(At + 1);
			if (What != "victory" && What != "defeat") return Level;
			const std::string How = Level.substr(0, At);
			return "A " + (How == "Close" ? std::string("narrow") : How == "Pyrrhic" ? std::string("costly") : How) + " " + What;
		}

		void AfterCard(Desk::Inner& I, Brush& B)
		{
			B.Box(OnCard, 0.0, 0.0, I.W, I.H, Dark.At(0.3));
			const double W = std::min(580.0, I.W - 40.0), X = (I.W - W) / 2.0, In = 28.0;
			std::vector<std::vector<std::string>> Said;
			size_t Rows = 0;
			for (const std::string& L : I.EndLines)
			{
				Said.emplace_back();
				Cut(B, L, 11, false, W - 2.0 * In, Said.back());
				Rows += Said.back().size();
			}
			std::vector<std::string> Last;
			Cut(B, I.EndExpected, 11, true, W - 2.0 * In, Last);
			// One thing to do better, of a battle he lost (SeaNextTime.h): as the cards of land and air battles have it.
			std::vector<std::string> Next;
			Cut(B, I.EndNext, 11, false, W - 2.0 * In, Next);
			const double Lesson = I.EndNext.empty() ? 0.0 : 37.0 + static_cast<double>(Next.size()) * 17.0;
			int Kinds = 0;
			for (int K = 0; K < 4; ++K) Kinds += I.CountOf(true, static_cast<Kind>(K), false) + I.CountOf(false, static_cast<Kind>(K), false) + I.Lost[0][K] + I.Lost[1][K] > 0;
			const double Table = I.bLosses ? 30.0 + 24.0 * Kinds + 8.0 : 0.0;
			const double H = 88.0 + Table + static_cast<double>(Rows) * 17.0 + static_cast<double>(I.EndLines.size()) * 3.0 + 10.0 + static_cast<double>(Last.size()) * 17.0 + Lesson + 16.0 + 36.0 + 20.0;
			double Y = std::max(20.0, (I.H - H) * 0.4);
			B.Round(OnCard + 1, X, Y, W, H, 8.0, Dark.At(0.92), (I.bWon ? Gold : Slate).At(0.7), 1.4);
			B.Say(OnCard + 4, I.W / 2.0, Y + 36.0, Fit(B, Capitals(Verdict(I.EndLevel)), 21, true, W - 2.0 * In), 21, true, I.bWon ? Gold : Pale, 0.5);
			std::string Where = I.EndTitle;
			if (!I.EndKicker.empty()) Where += (Where.empty() ? "" : "  \xC2\xB7  ") + I.EndKicker;
			B.Say(OnCard + 4, I.W / 2.0, Y + 64.0, Fit(B, Where, 11, false, W - 2.0 * In), 11, false, Cream.At(0.7), 0.5);
			Y += 84.0;
			B.Box(OnCard + 2, X + In, Y, W - 2.0 * In, 1.0, Cream.At(0.2));
			Y += 4.0;
			if (I.bLosses)
			{
				const double C1 = X + W * 0.6, C2 = X + W * 0.84;
				B.Say(OnCard + 4, X + In, Y + 16.0, "SHIPS SUNK", 10, true, Cream.At(0.7));
				B.Flag(OnCard + 3, C1 - 15.0, Y + 6.0, 30.0, 19.0, 0);
				B.Flag(OnCard + 3, C2 - 15.0, Y + 6.0, 30.0, 19.0, 1);
				Y += 30.0;
				for (int K = 0; K < 4; ++K)
				{
					const Kind Of = static_cast<Kind>(K);
					if (I.CountOf(true, Of, false) + I.CountOf(false, Of, false) + I.Lost[0][K] + I.Lost[1][K] == 0) continue;
					std::string Name = KindWord(Of, true);
					Name[0] = static_cast<char>(Name[0] - 32);
					Outline(B, OnCard + 3, X + In, Y + 18.0, 38.0, Of, Cream.At(0.85));
					B.Say(OnCard + 4, X + In + 50.0, Y + 12.0, Name, 11, false, Cream);
					for (int S = 0; S < 2; ++S)
						B.Say(OnCard + 4, S ? C2 : C1, Y + 12.0, std::to_string(I.Lost[S][K]), 12, true, I.Lost[S][K] == 0 ? Cream.At(0.4) : S ? SlateWord : Gold, 0.5);
					Y += 24.0;
				}
				Y += 8.0;
			}
			Y += 10.0;
			for (const std::vector<std::string>& Lines0 : Said)
			{
				for (const std::string& L : Lines0) { B.Say(OnCard + 4, X + In, Y, L, 11, false, Cream); Y += 17.0; }
				Y += 3.0;
			}
			Y += 6.0;
			for (const std::string& L : Last) { B.Say(OnCard + 4, X + In, Y, L, 11, true, Pale); Y += 17.0; }
			if (Lesson > 0.0)
			{
				B.Box(OnCard + 2, X + In, Y + 1.0, W - 2.0 * In, 1.0, Cream.At(0.2));
				B.Say(OnCard + 4, X + In, Y + 18.0, "NEXT TIME", 10, true, Cream.At(0.7));
				Y += 37.0;
				for (const std::string& L : Next) { B.Say(OnCard + 4, X + In, Y, L, 11, false, Cream); Y += 17.0; }
			}
			Y += 4.0;
			const double Bw = Button(B, 0, 0.0, 0.0, 36.0, "CONTINUE", "Enter", "continue", true, false, false);
			Button(B, OnCard + 2, (I.W - Bw) / 2.0, Y, 36.0, "CONTINUE", "Enter", "continue", true);
		}

		/** What the pointer is over, beside it. */
		void Pointed(Desk::Inner& I, Brush& B)
		{
			if (!I.bPointer || I.Left.bDrag || I.Right.bDrag || I.Mx < 0.0 || I.My < 0.0 || I.Mx > I.W || I.My > I.H) return;
			// (while he watches, it goes with the rest of the desk)
			const double Here = (I.Eye == View::Fleet || I.bEnded || I.Asking != Question::None ? 1.0 : I.Shown) * (1.0 - I.Aside.Away()), Rest = I.Now - I.MovedAt;
			if (Here <= 0.02) return;
			std::string Words = I.HoverWords(I.Over);
			double There = 1.0;
			if (Words.empty() && I.Eye == View::Fleet && (I.Over.What == Under::Sea || I.Over.What == Under::Plot) && I.Over.bBoard && !I.Hand.empty() && Rest > 0.7 && Rest < 4.4 && I.Asking == Question::None && !I.bEnded)
			{
				// (over open water only when he comes to rest there, and not for long: a word, not a tail to his pointer)
				There = std::min(1.0, (4.4 - Rest) / 0.4);
				double Best = 1e18;
				for (const int Id : I.Hand) { const Piece* P = I.Find(Id); Best = std::min(Best, std::hypot(P->PlaceX() - I.Over.X, P->PlaceY() - I.Over.Y)); }
				Words = "Right-click: steer here, " + Far(Best);
			}
			if (Words.empty()) return;
			B.Fade = Here * There;
			const bool bOrder = Words.compare(0, 6, "ENGAGE") == 0 || Words.compare(0, 6, "STRIKE") == 0 || Words.compare(0, 11, "MAIN EFFORT") == 0 || Words.compare(0, 11, "ALL FIRE ON") == 0;
			const double Wd = B.Wide(Words, 10, bOrder), W = Wd + (bOrder ? 34.0 : 18.0), H = 24.0;
			double X = I.Mx + 16.0, Y = I.My + 18.0;
			if (X + W > I.W - 8.0) X = std::max(8.0, I.W - 8.0 - W);
			if (Y + H > I.H - 6.0 || I.My > I.H - 80.0) Y = I.My - 14.0 - H;
			B.Round(OnCard + 6, X, Y, W, H, 4.0, Dark.At(0.9), (bOrder ? Alarm : Cream).At(bOrder ? 0.95 : 0.35), bOrder ? 1.4 : 1.0);
			double Tx = X + 9.0;
			if (bOrder)
			{
				const double Cx = X + 15.0, Cy = Y + H / 2.0;
				B.Round(OnCard + 7, Cx - 5.0, Cy - 5.0, 10.0, 10.0, 5.0, Ink{ 0, 0.0f }, Alarm, 1.5);
				B.Line(OnCard + 7, Cx - 8.0, Cy, Cx + 8.0, Cy, Alarm, 1.2);
				B.Line(OnCard + 7, Cx, Cy - 8.0, Cx, Cy + 8.0, Alarm, 1.2);
				Tx = X + 27.0;
			}
			B.Say(OnCard + 8, Tx, Y + H / 2.0, Words, 10, bOrder, Cream);
			B.Fade = 1.0;
		}
	}

	using namespace PaintInside;

	void Desk::Inner::SizeUp()
	{
		// Unreal draws a small window's words at two thirds: the desk's grow back until they can be read, as far as there is room.
		const double Want = Scale < 0.8 ? 0.8 / std::max(0.2, Scale) : 1.0;
		Grow = std::clamp(std::min(Want, std::min(Wide / 1240.0, High / 700.0)), 0.4, 3.0);
		W = Wide / Grow;
		H = High / Grow;
		const double Side0 = std::clamp(H * 0.2, 150.0, 216.0);
		Small.At = Zone{ W - 12.0 - Side0, H - 12.0 - Side0, Side0, Side0 };
		// (under the line that cries torpedoes, over his orders)
		Large.At = Zone{ std::max(12.0, W * 0.1), 102.0, W - 2.0 * std::max(12.0, W * 0.1), std::max(200.0, H - 102.0 - 104.0) };
	}

	const Sheet& Desk::Inner::Paint()
	{
		// (while he draws a box nothing else lies under his pointer)
		const bool bBox = Left.bDown && Left.bDrag;
		Boxed = bBox ? InBox(Left, Mx, My) : std::vector<int>();
		const bool bRests = bPointer && !bBox && StillOver(Mx, My);
		Over = bPointer && !bBox ? At(Mx, My) : Found();
		if (!bRests) { RestX = Mx; RestY = My; }
		const bool bCross = Over.What == Under::Ship && Find(Over.Piece) && !Find(Over.Piece)->bMine && (!Hand.empty() || Armed != Wanted::None);
		const int Form0 = Aside.Away() > 0.5 ? 3 : Armed != Wanted::None || bCross ? 2 : (Over.What == Under::Button && !Over.bOff) || Over.What == Under::Ship ? 1 : 0;
		if (Book.Size() + 200 > WordBook::Most) Book.Forget();
		Page.Clear();
		Page.Wide = Wide;
		Page.High = High;
		Page.Pointer = Form0;
		Marks.clear();
		Plates.clear();
		TagTaken.clear();
		Headline = Zone();
		if (!bBegun && !bEnded) return Page;

		Brush B(*this);
		const bool bCard = bEnded || Asking != Question::None;
		// (the row "stepback": Here is the desk while he only watches, Calls what stays on the picture because it calls him)
		const double Stays = 1.0 - Aside.Away(), Calls = bEnded ? 0.0 : Shown, Here = Calls * Stays;
		B.Fade = Here;
		double Foot = H, Middle = W / 2.0, PlotLeft = W;
		// (N: the dark over the sea while the quiet is passed over on the plot)
		if (Veil > 0.0 && !bEnded) B.Box(OnDesk - 1, 0.0, 0.0, W, H, Dark.At(0.97 * Veil));
		if (Calls > 0.02)
		{
			double Under0 = 68.0 + (bWaiting ? 40.0 : 0.0);
			if (Here > 0.02)
			{
				TopLine(*this, B);
				Corner(*this, B);
				Newsroom(*this, B);
				NightLine(*this, B, Under0);
			}
			B.Fade = Calls;
			AimAlone(*this, B);
			Warning(*this, B, Under0);
			BannerLine(*this, B, Under0);
			B.Fade = Here;
			Foot = H - 40.0;
		}
		if (Here > 0.02)
		{
			if (!bFolded || bLarge) { if (!bLarge) Plot(*this, B, false); PlotLeft = Small.At.X; }
			else
			{
				const double Pw = B.Wide("PLOT", 9, true) + B.Wide("M", 9, true) + 26.0, Px = W - 12.0 - Pw, Py = H - 12.0 - 24.0;
				B.Plate(OnDesk, Px, Py, Pw, 24.0);
				B.Say(OnDesk + 3, Px + 10.0, Py + 12.0, "PLOT", 9, true, Cream.At(B.Hot("fold") ? 1.0 : 0.8));
				B.Say(OnDesk + 3, Px + Pw - 10.0, Py + 12.0, "M", 9, true, Gold, 1.0);
				B.Spot(Px, Py, Pw, 24.0, "fold");
				PlotLeft = Px;
			}
			// Over the film the tray and the orders keep out of the picture: a small word at its foot, and they come to the pointer there.
			// (first the one is gone, then the other comes: they have the same place)
			if (FootShown < 0.45 && !bEnded)
			{
				B.Fade = Here * (1.0 - FootShown / 0.45);
				const double Tw = B.Wide("YOUR SHIPS", 9, true), Ww = Tw + 34.0, Tx = (W - Ww) / 2.0, Ty = H - 12.0 - 22.0;
				B.Plate(OnDesk, Tx, Ty, Ww, 22.0, 5.0, 0.42, Cream.At(0.08));
				B.Say(OnDesk + 3, Tx + 10.0, Ty + 11.0, "YOUR SHIPS", 9, true, Cream.At(0.8));
				B.Tri(OnDesk + 3, Tx + Ww - 17.0, Ty + 14.0, Tx + Ww - 8.0, Ty + 14.0, Tx + Ww - 12.5, Ty + 7.5, Gold);
			}
			Foot = H - 40.0;
			B.Fade = Here * std::clamp((FootShown - 0.5) * 2.0, 0.0, 1.0);
			if (B.Fade > 0.02)
			{
				Tray(*this, B, PlotLeft, Foot, Middle);
				Orders(*this, B, PlotLeft, Middle, Foot);
			}
			B.Fade = Here;
			if (bLarge) Plot(*this, B, true);
		}
		else if (Calls <= 0.02) BannerLine(*this, B, Foot = 30.0);
		// (his names and lines over the sea, and the tips, step aside with the desk)
		B.Fade = Eye == View::Fleet ? Stays : 1.0;
		if (!bEnded)
		{
			if (!bCard && Eye == View::Fleet) Lines(*this, B, Middle, Foot);
			else if (ToastUntil > Now && Shown > 0.3) Lines(*this, B, Middle, Foot);
		}
		if (bWaiting && !bCard) SetupCard(*this, B);
		if (!bCard)
		{
			// Watching: the picture alone, and one thin line on the way back. Following one of them: whom.
			const Piece* P = Find(Eye == View::Ride ? Riding : Lock);
			std::string Words;
			if (bOpening) Words = "Any key: take command";
			else if (Eye != View::Fleet) Words = P ? "Riding with " + Hers(*P, false) + ".  Esc: back to your fleet" : std::string("Esc: leave the film");
			else if (P) Words = "Following " + Hers(*P, false) + ".  Esc lets go";
			const double There = Eye == View::Fleet ? 0.8 * (1.0 - Aside.Telling()) : 0.8 * std::clamp(1.0 - Shown * 9.0, 0.0, 1.0);
			if (!Words.empty() && There > 0.0)
			{
				const double Tw = B.Wide(Words, 10, false), Y = OverFoot(*this, 16.0, H - 26.0, Tw, 16.0);
				B.SayBare(OnTip, 16.0, Y + 8.0, Words, 10, false, Pale.At(There));
				Plates.push_back({ 16.0, Y, Tw, 16.0 });
			}
		}
		if (!bEnded && !bLarge && !(bWaiting && !bCardFolded))
		{
			if (Eye == View::Fleet) { if (B.Fade > 0.02) { SeaMarks(*this, B); Edges(*this, B); Tags(*this, B, false); } B.Fade = 1.0; }
			else if (Shown > 0.3) { B.Fade = Shown; SeaMarks(*this, B); Tags(*this, B, true); B.Fade = 1.0; }
		}
		if (Left.bDown && Left.bDrag && !Left.bPlot && !bCard)
			B.Round(OnTip, std::min(Left.X0, Mx), std::min(Left.Y0, My), std::abs(Mx - Left.X0), std::abs(My - Left.Y0), 0.0, Gold.At(0.1), Gold.At(0.95), 1.4);
		if (Aside.Telling() > 0.0) B.SayBare(OnTip, W / 2.0, H - 26.0, "MOVE THE MOUSE TO BRING YOUR SCREEN BACK", 10, true, Pale.At(0.8 * Aside.Telling()), 0.5);
		if (Asking != Question::None && !bEnded) AskCard(*this, B);
		if (bEnded) AfterCard(*this, B);
		Pointed(*this, B);

		// What lies lower first; things of one layer keep their order.
		int Count[42] = {};
		for (const Item& One : Page.Items) ++Count[One.Layer + 1];
		for (int L = 1; L < 42; ++L) Count[L] += Count[L - 1];
		Sorted.resize(Page.Items.size());
		for (const Item& One : Page.Items) Sorted[static_cast<size_t>(Count[One.Layer]++)] = One;
		Page.Items.swap(Sorted);
		return Page;
	}
}
