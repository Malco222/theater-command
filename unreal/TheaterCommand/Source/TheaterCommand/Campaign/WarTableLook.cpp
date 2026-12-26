#include "Campaign/WarTableLook.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

// (Release 2, war meetings and messages to allies.) See WarTableLook.h: the rules' answer read, and laid out. No engine here.

namespace WarTableLook
{
	namespace
	{
		// -----------------------------------------------------------------------------------------------------------
		// The rules' JSON

		struct FValue
		{
			enum class EKind : uint8_t { Null, Flag, Number, Text, List, Object } Kind = EKind::Null;
			bool bFlag = false;
			double Number = 0;
			std::string Text;
			/** An object's: what each of them is called. */
			std::string Name;
			std::vector<FValue> Items, Fields;

			const FValue* Field(std::string_view Sought) const
			{
				for (const FValue& Each : Fields)
				{
					if (Each.Name == Sought) { return &Each; }
				}
				return nullptr;
			}
		};

		class FReader
		{
		public:
			explicit FReader(std::string_view InText) : Text(InText) {}
			bool Read(FValue& Out) { return Value(Out, 0) && (Skip(), At == Text.size()); }
			size_t Where() const { return At; }

		private:
			std::string_view Text;
			size_t At = 0;

			void Skip() { while (At < Text.size() && (Text[At] == ' ' || Text[At] == '\n' || Text[At] == '\r' || Text[At] == '\t')) { ++At; } }
			bool Take(char Ch) { Skip(); if (At < Text.size() && Text[At] == Ch) { ++At; return true; } return false; }
			bool Word(std::string_view Name) { if (Text.substr(At, Name.size()) != Name) { return false; } At += Name.size(); return true; }

			static void AddUtf8(std::string& Out, uint32_t Code)
			{
				if (Code < 0x80) { Out += static_cast<char>(Code); }
				else if (Code < 0x800) { Out += static_cast<char>(0xC0 | (Code >> 6)); Out += static_cast<char>(0x80 | (Code & 0x3F)); }
				else if (Code < 0x10000) { Out += static_cast<char>(0xE0 | (Code >> 12)); Out += static_cast<char>(0x80 | ((Code >> 6) & 0x3F)); Out += static_cast<char>(0x80 | (Code & 0x3F)); }
				else { Out += static_cast<char>(0xF0 | (Code >> 18)); Out += static_cast<char>(0x80 | ((Code >> 12) & 0x3F)); Out += static_cast<char>(0x80 | ((Code >> 6) & 0x3F)); Out += static_cast<char>(0x80 | (Code & 0x3F)); }
			}
			bool Hex(uint32_t& Out)
			{
				if (At + 4 > Text.size()) { return false; }
				Out = 0;
				for (int K = 0; K < 4; ++K)
				{
					const char Ch = Text[At++];
					const int Digit = Ch >= '0' && Ch <= '9' ? Ch - '0' : Ch >= 'a' && Ch <= 'f' ? Ch - 'a' + 10 : Ch >= 'A' && Ch <= 'F' ? Ch - 'A' + 10 : -1;
					if (Digit < 0) { return false; }
					Out = Out * 16 + static_cast<uint32_t>(Digit);
				}
				return true;
			}
			bool String(std::string& Out)
			{
				if (!Take('"')) { return false; }
				while (At < Text.size())
				{
					const char Ch = Text[At++];
					if (Ch == '"') { return true; }
					if (Ch != '\\') { Out += Ch; continue; }
					if (At >= Text.size()) { return false; }
					const char Kind = Text[At++];
					switch (Kind)
					{
					case 'n': Out += '\n'; break;
					case 't': Out += '\t'; break;
					case 'r': case 'b': case 'f': break;
					case 'u':
					{
						uint32_t Code = 0, Low = 0;
						if (!Hex(Code)) { return false; }
						if (Code >= 0xD800 && Code < 0xDC00 && Text.substr(At, 2) == "\\u") { At += 2; if (!Hex(Low)) { return false; } Code = 0x10000 + ((Code - 0xD800) << 10) + (Low - 0xDC00); }
						AddUtf8(Out, Code);
						break;
					}
					default: Out += Kind; break;
					}
				}
				return false;
			}
			bool Value(FValue& Out, int Deep)
			{
				if (Deep > 24) { return false; }
				Skip();
				if (At >= Text.size()) { return false; }
				const char Ch = Text[At];
				if (Ch == '{')
				{
					++At; Out.Kind = FValue::EKind::Object;
					if (Take('}')) { return true; }
					do
					{
						std::string Name;
						Skip();
						if (!String(Name) || !Take(':')) { return false; }
						Out.Fields.emplace_back();
						Out.Fields.back().Name = std::move(Name);
						if (!Value(Out.Fields.back(), Deep + 1)) { return false; }
					}
					while (Take(','));
					return Take('}');
				}
				if (Ch == '[')
				{
					++At; Out.Kind = FValue::EKind::List;
					if (Take(']')) { return true; }
					do { Out.Items.emplace_back(); if (!Value(Out.Items.back(), Deep + 1)) { return false; } } while (Take(','));
					return Take(']');
				}
				if (Ch == '"') { Out.Kind = FValue::EKind::Text; return String(Out.Text); }
				if (Word("true")) { Out.Kind = FValue::EKind::Flag; Out.bFlag = true; return true; }
				if (Word("false")) { Out.Kind = FValue::EKind::Flag; return true; }
				if (Word("null")) { return true; }
				const size_t From = At;
				while (At < Text.size() && (std::string_view("+-.eE0123456789").find(Text[At]) != std::string_view::npos)) { ++At; }
				if (At == From) { return false; }
				Out.Kind = FValue::EKind::Number;
				Out.Number = std::strtod(std::string(Text.substr(From, At - From)).c_str(), nullptr);
				return true;
			}
		};

		/** The rules write plain marks; a printed page has curled ones: an opening quote at a line's or a word's start, else a closing one. */
		std::string Curled(const std::string& Text)
		{
			std::string Out;
			Out.reserve(Text.size() + 8);
			for (size_t K = 0; K < Text.size(); ++K)
			{
				const char Ch = Text[K];
				const bool bStart = K == 0 || Text[K - 1] == ' ' || Text[K - 1] == '\n' || Text[K - 1] == '(';
				if (Ch == '"') { Out += bStart ? "\xE2\x80\x9C" : "\xE2\x80\x9D"; }
				else if (Ch == '\'') { Out += bStart ? "\xE2\x80\x98" : "\xE2\x80\x99"; }
				else { Out += Ch; }
			}
			return Out;
		}
		void Get(const FValue& V, const char* Name, std::string& Out)
		{
			if (const FValue* F = V.Field(Name)) { if (F->Kind == FValue::EKind::Text) { Out = std::string_view(Name) == "act" ? F->Text : Curled(F->Text); } }
		}
		void Get(const FValue& V, const char* Name, bool& Out) { if (const FValue* F = V.Field(Name)) { if (F->Kind == FValue::EKind::Flag) { Out = F->bFlag; } } }
		void Get(const FValue& V, const char* Name, double& Out) { if (const FValue* F = V.Field(Name)) { if (F->Kind == FValue::EKind::Number) { Out = F->Number; } } }
		void Get(const FValue& V, const char* Name, int& Out) { double N = Out; Get(V, Name, N); Out = static_cast<int>(N); }
		void Get(const FValue& V, const char* Name, std::vector<std::string>& Out)
		{
			if (const FValue* F = V.Field(Name)) { for (const FValue& Each : F->Items) { if (Each.Kind == FValue::EKind::Text) { Out.push_back(Curled(Each.Text)); } } }
		}
		template <typename T, typename Fn> void Each(const FValue& V, const char* Name, std::vector<T>& Out, Fn Take)
		{
			if (const FValue* F = V.Field(Name)) { for (const FValue& One : F->Items) { Out.emplace_back(); Take(One, Out.back()); } }
		}
		void Take(const FValue& V, FBtn& B)
		{
			Get(V, "label", B.Label); Get(V, "act", B.Act); Get(V, "tip", B.Tip); Get(V, "ok", B.bOk); Get(V, "on", B.bOn); Get(V, "up", B.Up);
		}
		void Buttons(const FValue& V, const char* Name, std::vector<FBtn>& Out) { Each(V, Name, Out, [](const FValue& One, FBtn& B) { Take(One, B); }); }

		// -----------------------------------------------------------------------------------------------------------
		// The kit: the drawings' colours, faces and pieces

		namespace Kit
		{
			constexpr uint32_t Panel = 0x2B1F17, Card = 0x1F1A15, CardOn = 0x2C2318, Edge = 0x9A7A4C, CardEdge = 0x5D4D35, Brass = 0xE0B872, Kicker = 0xC9A55A,
				Cream = 0xEDE6D6, Bright = 0xF1E9D8, Quote = 0xF1E3C4, Muted = 0xA89F8D, Good = 0x9CC08A, Bad = 0xE08A6A, Fair = 0xE3B04B, Dark = 0x2A1C0C, Ink = 0x2B2115,
				MyArrow = 0xE8BD6C, AllyArrow = 0xC9705A, SecondArrow = 0xE6B94A;
		}

		const FFace Body{ EFace::Serif, 21, 0 }, Small{ EFace::Serif, 18, 0 }, SmallItalic{ EFace::SerifItalic, 18, 0 }, BodyItalic{ EFace::SerifItalic, 21, 0 }, BodyBold{ EFace::SerifBold, 21, 0 },
			Head{ EFace::Serif, 44, 0 }, HeadSmall{ EFace::Serif, 38, 0 }, Name{ EFace::SerifBold, 31, 0 }, NameSmall{ EFace::SerifBold, 27, 0 }, KickerFace{ EFace::TypedBold, 16, 90 }, KickerBig{ EFace::TypedBold, 18, 90 },
			ButtonFace{ EFace::TypedBold, 17, 70 }, ButtonBig{ EFace::TypedBold, 19.5, 70 }, ChipFace{ EFace::Serif, 20, 0 }, ChipOn{ EFace::SerifBold, 20, 0 }, ChipSmall{ EFace::Serif, 18, 0 }, ChipSmallOn{ EFace::SerifBold, 18, 0 },
			BadgeFace{ EFace::TypedBold, 19, 60 }, BadgeSmall{ EFace::TypedBold, 16, 60 }, TypedBody{ EFace::Typed, 21, 0 }, TypedBold{ EFace::TypedBold, 21, 0 }, TypedHead{ EFace::TypedBold, 24, 40 };

		/** The words of a line in capitals, as the typed faces have them (plain letters only; the rules write the rest). */
		std::string Upper(std::string Text)
		{
			for (char& Ch : Text) { if (Ch >= 'a' && Ch <= 'z') { Ch = static_cast<char>(Ch - 'a' + 'A'); } }
			return Text;
		}

		void BadgeInks(const std::string& Tone, uint32_t& Fill, uint32_t& Words)
		{
			Fill = Tone == "good" ? 0x33502C : Tone == "fair" ? 0x6E5013 : Tone == "bad" ? 0x6F2C21 : 0x3A3128;
			Words = Tone == "good" ? 0xD5EFC6 : Tone == "fair" ? 0xFFE3A0 : Tone == "bad" ? 0xFFD8CB : 0xCFC6B4;
		}

		struct FPen
		{
			const FMeasure& Measure;
			std::vector<FDraw>& Out;
			std::vector<FHit>* Hits = nullptr;
			double Turn = 0;
			FPt Mid{};

			FDraw& Add(EDraw Kind, const FRect& At) const
			{
				FDraw D;
				D.Kind = Kind; D.At = At; D.Turn = Turn; D.Mid = Mid;
				Out.push_back(std::move(D));
				return Out.back();
			}
			void Box(const FRect& At, FInk Fill, FInk Edge = FInk{ 0, 0 }, double EdgeW = 0, double Radius = 0) const
			{
				FDraw& D = Add(EDraw::Box, At);
				D.Fill = Fill; D.Edge = Edge; D.EdgeW = EdgeW; D.Radius = Radius;
			}
			void Fade(const FRect& At, FInk From, FInk To, double Radius = 0, bool bAcross = false) const
			{
				FDraw& D = Add(EDraw::Fade, At);
				D.Fill = From; D.Edge = To; D.Radius = Radius; D.bAcross = bAcross;
			}
			/** The soft shadow a piece throws: rings of a thin black, the outer ones fainter. */
			void Shadow(const FRect& At, double Wide, double Drop, double Dark, double Radius) const
			{
				const int Rings = std::max(4, std::min(16, static_cast<int>(Wide / 3)));
				for (int K = Rings; K >= 1; --K)
				{
					const double Out1 = static_cast<double>(K) / Rings, Grow = Wide * Out1;
					Box(FRect{ At.X - Grow, At.Y - Grow + Drop, At.W + 2 * Grow, At.H + 2 * Grow }, FInk{ 0, Dark / Rings * (1.7 - 1.4 * Out1) }, FInk{ 0, 0 }, 0, Radius + Grow);
				}
			}
			double Wide(std::string_view Words, const FFace& Face) const { return Measure(Words, Face).X; }
			void Text(double X, double Y, double LineH, std::string_view Words, const FFace& Face, FInk Ink) const
			{
				if (Words.empty()) { return; }
				FDraw& D = Add(EDraw::Text, FRect{ X, Y, Wide(Words, Face), LineH });
				D.Text = std::string(Words); D.Font = Face; D.Fill = Ink;
			}
			/** The words broken into lines no wider than Width, at most Most of them (the last then ends in three dots). */
			std::vector<std::string> Break(const std::string& Words, const FFace& Face, double Width, int Most = 99) const
			{
				std::vector<std::string> Lines;
				std::string Line;
				size_t At = 0;
				bool bCut = false;
				while (At <= Words.size())
				{
					const size_t End = std::min(Words.find_first_of(" \n", At), Words.size());
					const std::string Word = Words.substr(At, End - At);
					const std::string Tried = Line.empty() ? Word : Line + " " + Word;
					if (!Line.empty() && Wide(Tried, Face) > Width)
					{
						Lines.push_back(Line);
						Line = Word;
					}
					else
					{
						Line = Tried;
					}
					if (End < Words.size() && Words[End] == '\n') { Lines.push_back(Line); Line.clear(); }
					if (End >= Words.size()) { break; }
					At = End + 1;
				}
				if (!Line.empty()) { Lines.push_back(Line); }
				if (static_cast<int>(Lines.size()) > Most) { Lines.resize(static_cast<size_t>(Most)); bCut = true; }
				if (bCut && !Lines.empty())
				{
					std::string& Last = Lines.back();
					while (!Last.empty() && Wide(Last + "\xE2\x80\xA6", Face) > Width) { const size_t Space = Last.rfind(' '); Last = Space == std::string::npos ? std::string() : Last.substr(0, Space); }
					Last += "\xE2\x80\xA6";
				}
				return Lines;
			}
			/** Words in lines from the top left. Returns how high they stand. */
			double Para(double X, double Y, double Width, const std::string& Words, const FFace& Face, FInk Ink, double Line = 1.34, int Most = 99) const
			{
				const double High = std::round(Face.Size * Line);
				double Down = 0;
				for (const std::string& Each : Break(Words, Face, Width, Most)) { Text(X, Y + Down, High, Each, Face, Ink); Down += High; }
				return Down;
			}
			double ParaHigh(double Width, const std::string& Words, const FFace& Face, double Line = 1.34, int Most = 99) const
			{
				return std::round(Face.Size * Line) * static_cast<double>(Break(Words, Face, Width, Most).size());
			}
			void Flag(const FRect& At, const std::string& Nat, double Alpha = 1) const
			{
				Box(FRect{ At.X - 1, At.Y - 1, At.W + 2, At.H + 4 }, FInk{ 0, 0.45 * Alpha }, FInk{ 0, 0 }, 0, 2);
				FDraw& D = Add(EDraw::Flag, At);
				D.Key = Nat; D.Fill = FInk{ 0xFFFFFF, Alpha };
			}
			void Flag(double X, double Y, double W, const std::string& Nat, double Alpha = 1) const { Flag(FRect{ X, Y, W, std::round(W * 0.6) }, Nat, Alpha); }
			void Kicker(double X, double Y, const std::string& Words, uint32_t Ink = Kit::Kicker, bool bBig = false) const { Text(X, Y, bBig ? 23 : 21, Upper(Words), bBig ? KickerBig : KickerFace, FInk{ Ink, 1 }); }
			double KickerWide(const std::string& Words, bool bBig = false) const { return Wide(Upper(Words), bBig ? KickerBig : KickerFace); }

			void Hit(const FRect& At, const FBtn& B, double Radius) const { if (Hits && !B.Act.empty()) { Hits->push_back(FHit{ At, B.Act, B.Tip, B.bOk, Radius }); } }

			/** A button. Brass: the one to press; else plain; dim where it does nothing now. Its words shrink to the room they have. */
			void Button(const FRect& At, const FBtn& B, bool bBrass, bool bQuiet = false) const
			{
				const bool bGold = bBrass && B.bOk;
				if (bGold)
				{
					Fade(At, FInk{ 0xE9C587, 1 }, FInk{ 0xC99F5B, 1 }, 6);
					Box(At, FInk{ 0, 0 }, FInk{ 0xF0D49A, 1 }, 1.5, 6);
				}
				else
				{
					const bool bDim = bQuiet || !B.bOk;
					Box(At, FInk{ bDim ? 0x241C16u : 0x2B211Au, 1 }, FInk{ bDim ? Kit::CardEdge : Kit::Edge, 1 }, 1.5, 6);
				}
				const FInk Ink{ bGold ? Kit::Dark : !B.bOk ? 0x7B7263u : bQuiet ? Kit::Muted : Kit::Cream, 1 };
				FFace Face = bBrass && At.H >= 46 ? ButtonBig : ButtonFace;
				const std::string Words = Upper(B.Label);
				const double Room = At.W - (At.W > 300 ? 44 : 24);
				std::vector<std::string> Lines{ Words };
				while (Wide(Words, Face) > Room && Face.Size > 14.5) { Face.Size -= 0.5; }
				if (Wide(Words, Face) > Room) { Lines = Break(Words, Face, Room, 2); }
				const double High = Face.Size * 1.2;
				double Y = At.Y + (At.H - High * static_cast<double>(Lines.size())) * 0.5 + 1;
				for (const std::string& Each : Lines) { Text(At.X + (At.W - Wide(Each, Face)) * 0.5, Y, High, Each, Face, Ink); Y += High; }
				Hit(At, B, 6);
			}
			double ButtonWide(const FBtn& B) const { return std::ceil(Wide(Upper(B.Label), ButtonFace) + 42); }

			static std::string Ups(int Up) { std::string Out; for (int K = 0; K < Up; ++K) { Out += "\xE2\x96\xB2"; } return Out; }
			/** The small triangles after a chip's words: drawn, since not every face has the sign. */
			double UpsWide(int Up, double Size) const { return Up > 0 ? Up * (Size * 0.62) + (Up - 1) * Size * 0.14 : 0; }
			void DrawUps(double X, double MidY, int Up, double Size, uint32_t Ink) const
			{
				for (int K = 0; K < Up; ++K)
				{
					const double L = X + K * Size * 0.76, W = Size * 0.62, H = Size * 0.56;
					FDraw& D = Add(EDraw::Shape, FRect{ L, MidY - H / 2, W, H });
					D.Fill = FInk{ Ink, 1 };
					D.Tris = { FPt{ L, MidY + H / 2 }, FPt{ L + W / 2, MidY - H / 2 }, FPt{ L + W, MidY + H / 2 } };
				}
			}
			double ChipWide(const FBtn& B, bool bSmall) const { return std::ceil(Wide(B.Label, B.bOn ? (bSmall ? ChipSmallOn : ChipOn) : (bSmall ? ChipSmall : ChipFace)) + (bSmall ? 24 : 36) + (B.Up > 0 ? UpsWide(B.Up, 15) + 8 : 0)); }
			static double ChipHigh(bool bSmall) { return bSmall ? 36 : 40; }
			void Chip(double X, double Y, const FBtn& B, bool bSmall) const
			{
				const double W = ChipWide(B, bSmall), H = ChipHigh(bSmall);
				const FRect At{ X, Y, W, H };
				const bool bGold = B.bOn;
				Box(At, FInk{ bGold ? Kit::Brass : 0x241C16u, 1 }, FInk{ bGold ? 0xF0D49Au : B.bOk ? 0x7C6744u : 0x4A3F30u, 1 }, 1.5, H / 2);
				const FFace& Face = bGold ? (bSmall ? ChipSmallOn : ChipOn) : (bSmall ? ChipSmall : ChipFace);
				Text(X + (bSmall ? 12 : 18), Y, H - 1, B.Label, Face, FInk{ bGold ? Kit::Dark : B.bOk ? Kit::Cream : 0x766D5Eu, 1 });
				if (B.Up > 0) { DrawUps(X + W - (bSmall ? 12 : 18) - UpsWide(B.Up, 15), Y + H / 2, B.Up, 15, bGold ? 0x3F5A2Eu : Kit::Good); }
				Hit(At, B, H / 2);
			}
			/** Chips in rows from the top left. Returns how high they stand. bDraw false only measures. */
			double Chips(double X, double Y, double Width, const std::vector<FBtn>& List, bool bSmall, bool bDraw = true, double Gap = 9) const
			{
				double At = X, Down = 0;
				const double High = ChipHigh(bSmall);
				for (const FBtn& Each : List)
				{
					const double W = ChipWide(Each, bSmall);
					if (At > X && At + W > X + Width) { At = X; Down += High + Gap; }
					if (bDraw) { Chip(At, Y + Down, Each, bSmall); }
					At += W + Gap;
				}
				return List.empty() ? 0 : Down + High;
			}
			double BadgeWide(const std::string& Words, bool bSmall = false) const { return std::ceil(Wide(Upper(Words), bSmall ? BadgeSmall : BadgeFace) + (bSmall ? 22 : 28)); }
			void Badge(double X, double Y, const std::string& Words, const std::string& Tone, bool bSmall = false) const
			{
				uint32_t Fill = 0, Ink = 0;
				BadgeInks(Tone, Fill, Ink);
				const double H = bSmall ? 28 : 33;
				Box(FRect{ X, Y, BadgeWide(Words, bSmall), H }, FInk{ Fill, 1 }, FInk{ 0, 0 }, 0, 4);
				Text(X + (bSmall ? 11 : 14), Y + 1.5, H, Upper(Words), bSmall ? BadgeSmall : BadgeFace, FInk{ Ink, 1 });
			}
			void Panel(const FRect& At) const
			{
				Shadow(At, 46, 14, 0.62, 7);
				Box(At, FInk{ Kit::Panel, 0.965 }, FInk{ Kit::Edge, 1 }, 1.5, 7);
			}
			void CardBox(const FRect& At, bool bOn = false) const { Box(At, FInk{ bOn ? Kit::CardOn : Kit::Card, 1 }, FInk{ bOn ? Kit::Brass : Kit::CardEdge, 1 }, bOn ? 2 : 1, 5); }
			/** Cream paper, a little darker toward its foot, its edges worn. */
			void Paper(const FRect& At) const
			{
				Shadow(At, 34, 12, 0.6, 3);
				Fade(At, FInk{ 0xEFE4C8, 1 }, FInk{ 0xDFCFA8, 1 }, 3);
				Box(FRect{ At.X + 3, At.Y + 3, At.W - 6, At.H - 6 }, FInk{ 0, 0 }, FInk{ 0x6B573A, 0.16 }, 2, 2);
			}
		};

		// -----------------------------------------------------------------------------------------------------------
		// The scale on the parts' columns: a beam on a post, a pan at each end, red blocks for what it costs, green for the gain

		void Scale(const FPen& Pen, double MidX, double Y, double Tilt, int Costs, int Gains)
		{
			const double Turn = Tilt * 9.0 * 3.14159265358979 / 180.0, Arm = 110;
			auto Stroke = [&Pen](std::vector<FPt> Points, uint32_t Ink, double Wide)
			{
				FDraw& D = Pen.Add(EDraw::Line, FRect{});
				D.Points = std::move(Points); D.Edge = FInk{ Ink, 1 }; D.EdgeW = Wide;
			};
			Stroke({ { MidX, Y + 26 }, { MidX, Y + 104 } }, 0xB8934D, 5);
			Stroke({ { MidX - 35, Y + 106 }, { MidX + 35, Y + 106 } }, 0xB8934D, 5);
			const double Cos = std::cos(Turn), Sin = std::sin(Turn);
			Stroke({ { MidX - Arm * Cos, Y + 26 - Arm * Sin }, { MidX + Arm * Cos, Y + 26 + Arm * Sin } }, Kit::Brass, 5);
			for (int Side = -1; Side <= 1; Side += 2)
			{
				const double X = MidX + Side * Arm * Cos, Top = Y + 26 + Side * Arm * Sin, Pan = Top + 44;
				Stroke({ { X, Top }, { X - 38, Pan } }, 0xA98A55, 1.6);
				Stroke({ { X, Top }, { X + 38, Pan } }, 0xA98A55, 1.6);
				const int Blocks = Side < 0 ? Costs : Gains;
				for (int K = 0; K < Blocks; ++K)
				{
					Pen.Box(FRect{ X - 34 + (K % 3) * 23, Pan - 11 - (K / 3) * 12, 21, 11 }, FInk{ Side < 0 ? 0x8A4A38u : 0x567A48u, 1 }, FInk{ 0x1A140F, 1 }, 1, 2);
				}
				// (the pan: a shallow bowl)
				FDraw& D = Pen.Add(EDraw::Shape, FRect{ X - 44, Pan, 88, 10 });
				D.Fill = FInk{ 0xB8934D, 1 };
				constexpr int Parts = 12;
				FPt Last{ X - 44, Pan };
				for (int K = 1; K <= Parts; ++K)
				{
					const double T = static_cast<double>(K) / Parts;
					const FPt Next{ X - 44 + 88 * T, Pan + 4 * 9.0 * T * (1 - T) };
					D.Tris.push_back(FPt{ X, Pan }); D.Tris.push_back(Last); D.Tris.push_back(Next);
					Last = Next;
				}
			}
			Pen.Box(FRect{ MidX - 7, Y + 19, 14, 14 }, FInk{ 0xF0D49A, 1 }, FInk{ 0, 0 }, 0, 7);
		}

		// -----------------------------------------------------------------------------------------------------------
		// The steps and the way out, along the top right

		double Steps(const FPen& Pen, const FView& View, double Right, double Y, bool bShort)
		{
			const double LeaveW = Pen.ButtonWide(View.Leave);
			double X = Right - LeaveW;
			Pen.Button(FRect{ X, Y, LeaveW, 46 }, View.Leave, false);
			X -= 26;
			for (size_t K = View.Steps.size(); K-- > 0;)
			{
				FBtn Step = View.Steps[K];
				if (bShort && !Step.bOn) { Step.Label = Step.Label.substr(0, 1); }
				const double W = Pen.ButtonWide(Step);
				X -= W;
				const FRect At{ X, Y, W, 46 };
				// (the step he is at is brass and does nothing; one behind him goes back to it; one ahead waits)
				FBtn Face = Step;
				Face.bOk = Step.bOn || Step.bOk;
				FPen Plain = Pen;
				Plain.Hits = nullptr;
				Plain.Button(At, Face, Step.bOn, !Step.bOn);
				if (Step.bOk && Pen.Hits) { Pen.Hits->push_back(FHit{ At, Step.Act, Step.Tip.empty() ? std::string("Back to this step.") : Step.Tip, true, 6 }); }
				X -= 12;
			}
			return X;
		}

		// -----------------------------------------------------------------------------------------------------------
		// 1. The debate

		/** A side's card: its flag, what it says, what it is after, its word so far, and how it stands. Returns its height. */
		double AllyCard(const FPen& Pen, const FCard& C, double X, double Y, double W, double Tight, bool bDraw, double Fill = 0)
		{
			const double In = 20, Room = W - 2 * In, Gap = 15 * Tight;
			std::vector<FDraw> Off;
			FPen P = Pen;
			FPen Blind{ Pen.Measure, Off };
			const FPen& Q = bDraw ? P : Blind;
			if (bDraw)
			{
				P.Shadow(FRect{ X, Y, W, Fill }, 46, 14, 0.62, 7);
				P.Box(FRect{ X, Y, W, Fill }, FInk{ Kit::Panel, 0.965 }, FInk{ 0, 0 }, 0, 7);
				FDraw& D = P.Add(EDraw::Flag, FRect{ X + 1, Y + 1, W - 2, 112 });
				D.Key = C.Nat; D.Fill = FInk{ 0xFFFFFF, 1 };
				D.Radius = 0.12; // (a band of it from a little under its top: a flag's emblem stands high, and a cross stays whole enough)
				P.Fade(FRect{ X, Y, W, 114 }, FInk{ Kit::Panel, 0.12 }, FInk{ Kit::Panel, 1 }, 0);
				P.Box(FRect{ X, Y, W, Fill }, FInk{ 0, 0 }, FInk{ C.bOn ? Kit::Brass : Kit::Edge, 1 }, C.bOn ? 2.5 : 1.5, 7);
				P.Text(X + In, Y + 68, 38, C.Name, Name, FInk{ Kit::Bright, 1 });
				if (P.Hits) { P.Hits->push_back(FHit{ FRect{ X, Y, W, Fill }, C.Act, C.bOn ? std::string() : "Speak to " + C.Name + ".", true, 7 }); }
			}
			double At = Y + 112 + 14 * Tight;
			const double Quote = Q.Para(X + In + 17, At, Room - 17, "\xE2\x80\x9C" + C.Quote + "\xE2\x80\x9D", BodyItalic, FInk{ Kit::Quote, 1 });
			if (bDraw) { P.Box(FRect{ X + In, At, 3, Quote }, FInk{ Kit::Kicker, 1 }); }
			At += Quote + 18 * Tight;
			auto Part = [&](const char* Title, const std::string& Words)
			{
				Q.Kicker(X + In, At, Title);
				At += 24;
				At += Q.Para(X + In, At, Room, Words, Body, FInk{ Kit::Cream, 1 }) + Gap;
			};
			Part("What it wants", C.Wants);
			Part("What it fears", C.Fears);
			Q.Kicker(X + In, At, "Its word so far");
			At += 24;
			{
				double Along = X + In;
				auto Mark = [&](int Count, bool bKept)
				{
					for (int K = 0; K < std::min(Count, 5); ++K)
					{
						FDraw& D = Q.Add(EDraw::Line, FRect{});
						D.Edge = FInk{ bKept ? Kit::Good : Kit::Bad, 1 }; D.EdgeW = 3;
						if (bKept) { D.Points = { { Along, At + 15 }, { Along + 5, At + 21 }, { Along + 15, At + 7 } }; }
						else
						{
							D.Points = { { Along, At + 7 }, { Along + 13, At + 21 } };
							FDraw& E = Q.Add(EDraw::Line, FRect{});
							E.Edge = FInk{ Kit::Bad, 1 }; E.EdgeW = 3; E.Points = { { Along + 13, At + 7 }, { Along, At + 21 } };
						}
						Along += 21;
					}
				};
				Mark(C.Kept, true);
				Mark(C.Broken, false);
				if (Along > X + In) { Along += 6; }
				At += std::max(28.0, Q.Para(Along, At, X + W - In - Along, C.Record, Body, FInk{ C.Kept + C.Broken > 0 ? Kit::Cream : Kit::Muted, 1 })) + 18 * Tight;
			}
			Q.Kicker(X + In, At, "This plan");
			At += 27;
			Q.Badge(X + In, At, C.Stance == "for" ? "For" : "Against", C.Stance == "for" ? "good" : "bad");
			At += 33;
			if (!C.Turn.empty() && C.Turn != ".") { At += 12 * Tight; At += Q.Para(X + In, At, Room, C.Turn, Small, FInk{ Kit::Muted, 1 }); }
			return At + 20 * Tight + 4 - Y;
		}

		void Debate(const FPen& Pen, const FView& View, double W, double H, FPicture& Out)
		{
			// The case at the foot: as high as its fullest card asks.
			const double Side = 372, Left = 28, Wide = W - 56, In = 24, CasesW = Wide - 2 * In - Side - 26;
			const size_t Count = std::max<size_t>(1, View.Cases.size());
			const double CaseW = std::min(560.0, (CasesW - 16.0 * static_cast<double>(Count - 1)) / static_cast<double>(Count));
			const FFace CaseFace{ EFace::SerifBold, 22, 0 };
			double CaseH = 132;
			for (const FCase& Each : View.Cases) { CaseH = std::max(CaseH, 14 + Pen.ParaHigh(CaseW - 36, Each.Text, CaseFace, 1.26) + 4 + Pen.ParaHigh(CaseW - 36, Each.Why, Small) + 9 + 24 + 12); }
			const double FootH = 18 + 30 + 11 + CaseH + 20;
			const FRect Foot{ Left, H - 26 - FootH, Wide, FootH };

			// The lamp over the table, and the dark behind the title.
			{
				FPen Shade{ Pen.Measure, Out.Under };
				FDraw& D = Shade.Add(EDraw::Glow, FRect{ 0, 0, W, H });
				D.Fill = FInk{ 0x140C05, 0.06 }; D.Edge = FInk{ 0x080604, 0.86 };
				Shade.Fade(FRect{ 0, 0, W, 150 }, FInk{ 0x0C0805, 0.92 }, FInk{ 0x0C0805, 0 });
			}
			const double CardW = 344, TitleX = View.Cards.empty() ? 28 : 28 + CardW + 32;
			Pen.Kicker(TitleX, 22, View.Kicker);
			Pen.Text(TitleX, 45, 52, View.Title, Head, FInk{ Kit::Bright, 1 });
			Pen.Text(TitleX, 101, 26, View.Foot, SmallItalic, FInk{ Kit::Muted, 1 });
			Steps(Pen, View, W - 28, 30, false);

			// The allies: the first at the left, the second at the right.
			double FreeL = 40, FreeR = W - 40;
			for (size_t K = 0; K < View.Cards.size() && K < 2; ++K)
			{
				const double X = K == 0 ? 28 : W - 28 - CardW, Y = K == 0 ? 28 : 104, Most = Foot.Y - 16 - Y;
				double Tight = 1, High = AllyCard(Pen, View.Cards[K], X, Y, CardW, Tight, false);
				while (High > Most && Tight > 0.25) { Tight -= 0.15; High = AllyCard(Pen, View.Cards[K], X, Y, CardW, Tight, false); }
				AllyCard(Pen, View.Cards[K], X, Y, CardW, Tight, true, High);
				Out.Solid.push_back(FRect{ X, Y, CardW, High });
				(K == 0 ? FreeL : FreeR) = K == 0 ? X + CardW + 18 : X - 18;
			}
			Out.Free = FRect{ FreeL, 150, FreeR - FreeL, Foot.Y - 16 - 150 };

			Pen.Panel(Foot);
			Out.Solid.push_back(Foot);
			double Y = Foot.Y + 18;
			Pen.Kicker(Foot.X + In, Y + 2, View.CaseHead, Kit::Kicker, true);
			Pen.Text(Foot.X + In + Pen.KickerWide(View.CaseHead, true) + 18, Y, 26, View.CaseNote, SmallItalic, FInk{ Kit::Muted, 1 });
			Y += 41;
			double X = Foot.X + In;
			for (const FCase& Each : View.Cases)
			{
				const FRect At{ X, Y, CaseW, CaseH };
				Pen.CardBox(At, Each.Force >= 3);
				double Down = At.Y + 13;
				Down += Pen.Para(X + 18, Down, CaseW - 36, Each.Text, CaseFace, FInk{ Kit::Bright, 1 }, 1.26) + 4;
				Pen.Para(X + 18, Down, CaseW - 36, Each.Why, Small, FInk{ Kit::Muted, 1 });
				const double Low = At.Bottom() - 36;
				double Along = X + 18;
				if (Each.Force > 0) { Pen.DrawUps(Along, Low + 13, Each.Force, 17, Kit::Good); Along += Pen.UpsWide(Each.Force, 17) + 9; }
				Pen.Text(Along, Low, 24, Each.Moves, Small, FInk{ Each.Force > 0 ? Kit::Cream : Kit::Muted, 1 });
				if (Pen.Hits) { Pen.Hits->push_back(FHit{ At, Each.Act, std::string(), true, 5 }); }
				X += CaseW + 16;
			}
			if (View.Cases.empty())
			{
				Pen.CardBox(FRect{ X, Y, CasesW, CaseH });
				Pen.Para(X + 22, Y + CaseH / 2 - 15, CasesW - 44, View.CaseNote.empty() ? std::string("There is nothing left to say.") : View.CaseNote, Body, FInk{ Kit::Muted, 1 });
			}
			// What he does with it.
			const double Bx = Foot.Right() - In - Side;
			const size_t Quiet = View.Side.size();
			const double Plain = std::min(42.0, (CaseH - 50 - 8.0 * static_cast<double>(Quiet)) / std::max<double>(1, static_cast<double>(Quiet)));
			double By = Y;
			if (View.bMain) { Pen.Button(FRect{ Bx, By, Side, 50 }, View.Main, true); By += 58; }
			for (size_t K = 0; K < Quiet; ++K) { Pen.Button(FRect{ Bx, By, Side, Plain }, View.Side[K], false, K + 1 == Quiet); By += Plain + 8; }
		}

		// -----------------------------------------------------------------------------------------------------------
		// 2. Who does what

		double List(const FPen& Pen, double X, double Y, double W, const std::string& Title, const std::vector<std::string>& Lines, double Size, bool bDraw)
		{
			const FFace Face{ EFace::Serif, Size, 0 };
			double Down = 0;
			if (bDraw) { Pen.Kicker(X, Y, Title); }
			Down += 25;
			for (const std::string& Each : Lines)
			{
				const bool bMore = Each.compare(0, 3, "\xE2\x80\xA6") == 0;
				const double High = Pen.ParaHigh(W - 16, Each, Face, 1.27);
				if (bDraw)
				{
					if (!bMore) { Pen.Box(FRect{ X + 1, Y + Down + Size * 0.52, 6, 6 }, FInk{ Kit::Kicker, 0.8 }, FInk{ 0, 0 }, 0, 3); }
					Pen.Para(X + 16, Y + Down, W - 16, Each, Face, FInk{ bMore ? Kit::Muted : Kit::Cream, 1 }, 1.27);
				}
				Down += High + 3;
			}
			return Down;
		}

		double Column(const FPen& Pen, const FColumn& C, const FRect& At, double Size, bool bDraw)
		{
			const double In = 22, X = At.X + In, Room = At.W - 2 * In;
			if (bDraw)
			{
				Pen.CardBox(At, C.bOn);
				if (Pen.Hits && !C.Act.empty()) { Pen.Hits->push_back(FHit{ At, C.Act, std::string(), true, 5 }); }
				Pen.Flag(X, At.Y + 19, 62, C.Nat);
				Pen.Text(X + 76, At.Y + 18, 40, C.Name, Name, FInk{ Kit::Bright, 1 });
			}
			double Y = At.Y + 18 + 40 + 15;
			Y += Pen.Chips(X, Y, Room, C.Jobs, true, bDraw, 4) + 16;
			Y += List(Pen, X, Y, Room, C.GivesHead, C.Gives, Size, bDraw) + 9;
			if (!C.Gets.empty()) { Y += List(Pen, X, Y, Room, C.GetsHead, C.Gets, Size, bDraw) + 4; }
			if (!C.Says.empty())
			{
				Y += 6;
				Y += bDraw ? Pen.Para(X, Y, Room, C.bMe ? C.Says : "\xE2\x80\x9C" + C.Says + "\xE2\x80\x9D", SmallItalic, FInk{ C.bMe ? Kit::Fair : Kit::Quote, 1 }, 1.34, 4) : Pen.ParaHigh(Room, C.Says, SmallItalic, 1.34, 4);
			}
			const double Foot = 118 + 14 + 33 + 18;
			if (bDraw)
			{
				if (C.Costs + C.Gains > 0) { Scale(Pen, At.X + At.W / 2, At.Bottom() - Foot, C.Tilt, C.Costs, C.Gains); }
				const double Bw = Pen.BadgeWide(C.Badge);
				Pen.Badge(At.X + (At.W - Bw) / 2, At.Bottom() - 18 - 33, C.Badge, C.Tone);
			}
			return Y + 6 + Foot - At.Y;
		}

		void Parts(const FPen& Pen, const FView& View, double W, double H, FPicture& Out)
		{
			{ FPen Shade{ Pen.Measure, Out.Under }; Shade.Box(FRect{ 0, 0, W, H }, FInk{ 0x0C0805, 0.66 }); }
			const size_t Count = std::max<size_t>(1, View.Columns.size());
			const double PanelW = Count >= 3 ? 1620 : 1240, X = (W - PanelW) / 2, In = 34, Room = PanelW - 2 * In;
			const double ColW = (Room - 20.0 * static_cast<double>(Count - 1)) / static_cast<double>(Count);
			// (what is laid on the scale for the ally picked: its chips on the left, the offer on the right)
			const double Side = 380, SweetW = Room - Side - 26;
			const double SweetH = View.SweetHead.empty() ? 0 : 30 + 10 + Pen.Chips(0, 0, SweetW, View.Sweet, false, false, 10) + (View.Pay.empty() ? 0 : 14 + 40);
			const double ButtonsH = 54 + 10.0 * static_cast<double>(View.Side.size()) + 46.0 * static_cast<double>(View.Side.size());
			const double LowH = std::max(SweetH, ButtonsH), TopH = View.When.empty() ? 78 : 106;
			// (long lists are set smaller until the whole of it stands on the screen)
			double Size = Body.Size, ColH = 0, High = 0;
			for (; ; Size -= 0.5)
			{
				ColH = 0;
				for (const FColumn& Each : View.Columns) { ColH = std::max(ColH, Column(Pen, Each, FRect{ 0, 0, ColW, 0 }, Size, false)); }
				High = 24 + TopH + 16 + ColH + 20 + LowH + 26;
				if (High <= H - 20 || Size <= 16) { break; }
			}
			const FRect At{ X, std::max(8.0, (H - High) / 2), PanelW, High };
			Pen.Panel(At);
			Out.Solid.push_back(At);
			double Y = At.Y + 24;
			Pen.Kicker(X + In, Y, View.Kicker);
			const double Room1 = Steps(Pen, View, At.Right() - In, Y, true) - (X + In);
			FFace Title = Head;
			while (Pen.Wide(View.Title, Title) > Room1 && Title.Size > 26) { Title.Size -= 1; }
			Pen.Text(X + In, Y + 23, 54, View.Title, Title, FInk{ Kit::Bright, 1 });
			if (!View.When.empty())
			{
				double Wide = 0;
				for (const FBtn& Each : View.When) { Wide += Pen.ChipWide(Each, true) + 8; }
				const double Wx = At.Right() - In - Wide + 8;
				Pen.Kicker(Wx - Pen.KickerWide("When") - 14, Y + 70, "When");
				Pen.Chips(Wx, Y + 62, Wide + 4, View.When, true, true, 8);
			}
			Y += TopH + 16;
			for (size_t K = 0; K < View.Columns.size(); ++K) { Column(Pen, View.Columns[K], FRect{ X + In + static_cast<double>(K) * (ColW + 20), Y, ColW, ColH }, Size, true); }
			Y += ColH + 20;
			if (!View.SweetHead.empty())
			{
				Pen.Kicker(X + In, Y + 2, View.SweetHead, Kit::Kicker, true);
				const double Nx = X + In + Pen.KickerWide(View.SweetHead, true) + 16;
				// (the note's own sign is drawn: "▲ shows how much it cares")
				const size_t Skip = View.SweetNote.compare(0, 3, "\xE2\x96\xB2") == 0 ? 4 : 0;
				if (Skip) { Pen.DrawUps(Nx, Y + 14, 1, 15, Kit::Good); }
				Pen.Text(Nx + (Skip ? 16 : 0), Y, 26, View.SweetNote.size() > Skip ? View.SweetNote.substr(Skip) : std::string(), SmallItalic, FInk{ Kit::Muted, 1 });
				double Down = Y + 40;
				Down += Pen.Chips(X + In, Down, SweetW, View.Sweet, false, true, 10);
				if (!View.Pay.empty())
				{
					Down += 14;
					Pen.Kicker(X + In, Down + 10, "Pay");
					const double Px = X + In + Pen.KickerWide("Pay") + 14;
					Pen.Chips(Px, Down, SweetW, View.Pay, false, true, 10);
					double Along = Px;
					for (const FBtn& Each : View.Pay) { Along += Pen.ChipWide(Each, false) + 10; }
					Pen.Text(Along + 4, Down, 40, View.PayNote, SmallItalic, FInk{ Kit::Muted, 1 });
				}
			}
			double By = Y;
			const double Bx = At.Right() - In - Side;
			if (View.bMain) { Pen.Button(FRect{ Bx, By, Side, 54 }, View.Main, true); By += 64; }
			for (const FBtn& Each : View.Side) { Pen.Button(FRect{ Bx, By, Side, 46 }, Each, false, &Each == &View.Side.back() && View.Side.size() > 1); By += 56; }
		}

		// -----------------------------------------------------------------------------------------------------------
		// 3. The handshake

		void Handshake(const FPen& Pen, const FView& View, double W, double H, FPicture& Out)
		{
			{ FPen Shade{ Pen.Measure, Out.Under }; Shade.Box(FRect{ 0, 0, W, H }, FInk{ 0x0C0805, 0.66 }); }
			const double PanelW = 1620, X = (W - PanelW) / 2, In = 34, SheetW = 640;
			// (the typed sheet: each side's part, and the flags of those who said yes along its foot)
			double SheetH = 30 + 34 + 24;
			for (const FSheetRow& Each : View.Sheet) { SheetH += Pen.ParaHigh(SheetW - 76, Each.Name + " " + Each.Text, TypedBody, 1.42) + 20; }
			SheetH = std::max(430.0, SheetH + 24 + 47 + 34 + 26);
			const double RowsW = PanelW - 2 * In - SheetW - 40;
			double RowsH = 0;
			auto RowHigh = [&](const FTrust& T) { return 22 + 34 + 12 + Pen.ParaHigh(RowsW - 48, T.Why, Body) + (T.Chips.empty() ? 0 : 14 + Pen.Chips(0, 0, RowsW - 48, T.Chips, false, false)) + 22; };
			for (const FTrust& Each : View.Trust) { RowsH += RowHigh(Each) + 20; }
			RowsH += 30 + 24 + 54;
			const double Body1 = std::max(SheetH + 16, RowsH), High = 24 + 80 + 26 + Body1 + 30;
			const FRect At{ X, std::max(12.0, (H - High) / 2), PanelW, High };
			Pen.Panel(At);
			Out.Solid.push_back(At);
			const double Y = At.Y + 24;
			Pen.Kicker(X + In, Y, View.Kicker);
			const double Room = Steps(Pen, View, At.Right() - In, Y, true) - (X + In);
			FFace Title = Head;
			while (Pen.Wide(View.Title, Title) > Room && Title.Size > 26) { Title.Size -= 1; }
			Pen.Text(X + In, Y + 23, 54, View.Title, Title, FInk{ Kit::Bright, 1 });

			const FRect Sheet{ X + In + 6, Y + 80 + 26, SheetW, SheetH };
			FPen Askew = Pen;
			Askew.Turn = -1.0;
			Askew.Mid = FPt{ Sheet.X + Sheet.W / 2, Sheet.Y + Sheet.H / 2 };
			Askew.Paper(Sheet);
			double Sy = Sheet.Y + 28;
			Askew.Text(Sheet.X + 38, Sy, 32, View.SheetHead, TypedHead, FInk{ Kit::Ink, 1 });
			Askew.Box(FRect{ Sheet.X + 36, Sy + 36, SheetW - 72, 2 }, FInk{ 0x6B573A, 1 });
			Sy += 56;
			for (const FSheetRow& Each : View.Sheet)
			{
				// (the name in heavy type, the rest on after it: the lines are broken as one, the name's letters struck twice)
				const std::vector<std::string> Lines = Askew.Break(Each.Name + " " + Each.Text, TypedBody, SheetW - 76);
				for (size_t K = 0; K < Lines.size(); ++K)
				{
					if (K == 0 && Lines[0].compare(0, Each.Name.size(), Each.Name) == 0)
					{
						Askew.Text(Sheet.X + 38, Sy, 30, Each.Name, TypedBold, FInk{ Kit::Ink, 1 });
						Askew.Text(Sheet.X + 38 + Askew.Wide(Each.Name, TypedBody), Sy, 30, Lines[0].substr(Each.Name.size()), TypedBody, FInk{ Kit::Ink, 1 });
					}
					else
					{
						Askew.Text(Sheet.X + 38, Sy, 30, Lines[K], TypedBody, FInk{ Kit::Ink, 1 });
					}
					Sy += 30;
				}
				Sy += 20;
			}
			if (!View.Flags.empty())
			{
				const double Fy = Sheet.Bottom() - 26 - 28 - 47, Step = (SheetW - 76) / static_cast<double>(View.Flags.size());
				for (size_t K = 0; K < View.Flags.size(); ++K)
				{
					const double Mid = Sheet.X + 38 + Step * (static_cast<double>(K) + 0.5);
					const FFace Hand{ EFace::Typed, 17, 0 };
					Askew.Flag(Mid - 39, Fy, 78, View.Flags[K].Nat);
					Askew.Text(Mid - Askew.Wide(View.Flags[K].Word, Hand) / 2, Fy + 52, 24, View.Flags[K].Word, Hand, FInk{ Kit::Ink, 1 });
				}
			}

			const double Rx = X + In + SheetW + 46;
			double Ry = Y + 80 + 22;
			for (const FTrust& Each : View.Trust)
			{
				const FRect Row{ Rx, Ry, RowsW - 6, RowHigh(Each) };
				Pen.CardBox(Row, Each.Tone != "good");
				Pen.Flag(Rx + 24, Ry + 23, 54, Each.Nat);
				Pen.Text(Rx + 92, Ry + 21, 36, Each.Name, NameSmall, FInk{ Kit::Bright, 1 });
				Pen.Badge(Row.Right() - 24 - Pen.BadgeWide(Each.Badge), Ry + 23, Each.Badge, Each.Tone);
				double Down = Ry + 22 + 34 + 12;
				Down += Pen.Para(Rx + 24, Down, RowsW - 54, Each.Why, Body, FInk{ Kit::Cream, 1 });
				if (!Each.Chips.empty()) { Pen.Chips(Rx + 24, Down + 14, RowsW - 54, Each.Chips, false); }
				Ry += Row.H + 20;
			}
			Pen.Para(Rx + 4, Ry + 2, RowsW, View.Foot, SmallItalic, FInk{ Kit::Muted, 1 });
			Ry += 30 + 18;
			double Wide = RowsW - 6;
			for (const FBtn& Each : View.Side) { const double Bw = std::max(180.0, Pen.ButtonWide(Each)); Wide -= Bw + 14; Pen.Button(FRect{ Rx + Wide + 14, Ry, Bw, 54 }, Each, false, true); }
			if (View.bMain) { Pen.Button(FRect{ Rx, Ry, Wide, 54 }, View.Main, true); }
		}

		// -----------------------------------------------------------------------------------------------------------
		// 4. A message, and the book

		/** The shade under a panel at the right: the map stays clear at the left. */
		void RightShade(const FMeasure& Measure, FPicture& Out, double W, double H)
		{
			FPen Shade{ Measure, Out.Under };
			Shade.Fade(FRect{ 0, 0, 260, H }, FInk{ 0x080604, 0.72 }, FInk{ 0x080604, 0 }, 0, true);
			Shade.Fade(FRect{ W - 1000, 0, 1000, H }, FInk{ 0x0C0805, 0 }, FInk{ 0x0C0805, 0.62 }, 0, true);
			Shade.Box(FRect{ 0, 0, W, H }, FInk{ 0x0C0805, 0.12 });
		}

		/** An ally's letter: its flag, its words, its buttons under them (or one beside them). Returns its height. */
		double Letter(const FPen& Pen, const FLetter& L, double X, double Y, double W, bool bDraw)
		{
			const bool bOne = L.Buttons.size() == 1;
			const double Bw = bOne ? Pen.ButtonWide(L.Buttons[0]) : 0, Tx = 66, Tw = W - Tx - (bOne ? Bw + 16 : 0);
			const std::string Words = "\xE2\x80\x9C" + L.Text + "\xE2\x80\x9D";
			const double High = std::max(42.0, Pen.ParaHigh(Tw, Words, BodyItalic));
			if (bDraw)
			{
				Pen.Flag(X, Y + 4, 50, L.Nat);
				Pen.Para(X + Tx, Y, Tw, Words, BodyItalic, FInk{ Kit::Quote, 1 });
				if (bOne) { Pen.Button(FRect{ X + W - Bw, Y + std::max(0.0, (High - 42) / 2), Bw, 42 }, L.Buttons[0], false); }
			}
			if (bOne || L.Buttons.empty()) { return High; }
			if (bDraw)
			{
				const double Half = (W - 12) / 2;
				for (size_t K = 0; K < L.Buttons.size() && K < 2; ++K) { Pen.Button(FRect{ X + static_cast<double>(K) * (Half + 12), Y + High + 14, Half, 46 }, L.Buttons[K], K == 0, K == 1); }
			}
			return High + 14 + 46;
		}

		/** A row of chips behind its title. Returns its height. */
		double Named(const FPen& Pen, double X, double Y, double W, const std::string& Title, const std::vector<FBtn>& List, const std::string& Note, double Tab, bool bDraw)
		{
			if (List.empty() && Note.empty()) { return 0; }
			if (bDraw) { Pen.Kicker(X, Y + 10, Title); }
			const double High = Pen.Chips(X + Tab, Y, W - Tab, List, false, bDraw, 8);
			if (Note.empty()) { return High; }
			double Along = X + Tab, Down = Y;
			for (const FBtn& Each : List) { const double Cw = Pen.ChipWide(Each, false); if (Along > X + Tab && Along + Cw > X + W) { Along = X + Tab; Down += 48; } Along += Cw + 8; }
			const bool bBeside = Along + 6 + Pen.Wide(Note, SmallItalic) <= X + W;
			if (bDraw) { Pen.Text(bBeside ? Along + 6 : X + Tab + 2, bBeside ? Down : Y + High + 2, bBeside ? 40 : 26, Note, SmallItalic, FInk{ Kit::Muted, 1 }); }
			return bBeside ? std::max(High, 40.0) : High + 28;
		}

		double Message(const FPen& Pen, const FView& View, double Px, double Py, double Pw, double Tight, int Drop, bool bDraw, double High, FPicture& Out)
		{
			const double In = 32, X = Px + In, W = Pw - 2 * In;
			auto G = [Tight](double Gap) { return std::round(Gap * Tight); };
			if (bDraw)
			{
				const FRect At{ Px, Py, Pw, High };
				Pen.Panel(At);
				Out.Solid.push_back(At);
				const double Lw = Pen.ButtonWide(View.Leave);
				Pen.Button(FRect{ Px + Pw - In - Lw, Py + 28, Lw, 46 }, View.Leave, false, true);
				Pen.Kicker(X, Py + 24, View.Kicker);
				FFace Title = HeadSmall;
				while (Pen.Wide(View.Title, Title) > W - Lw - 16 && Title.Size > 24) { Title.Size -= 1; }
				Pen.Text(X, Py + 45, 48, View.Title, Title, FInk{ Kit::Bright, 1 });
			}
			double Y = Py + 24 + 21 + 48 + G(12);
			if (!View.Allies.empty())
			{
				const size_t Count = View.Allies.size();
				const double Fw = Count > 5 ? std::floor((W - 14.0 * static_cast<double>(Count)) / static_cast<double>(Count)) - 4 : 74, Fh = std::round(Fw * 0.6);
				double Along = X;
				for (const FBtn& Each : View.Allies)
				{
					if (bDraw)
					{
						const FRect Ring{ Along, Y, Fw + 12, Fh + 12 };
						if (Each.bOn) { Pen.Box(Ring, FInk{ 0, 0 }, FInk{ Kit::Brass, 1 }, 2, 4); }
						Pen.Flag(FRect{ Along + 6, Y + 6, Fw, Fh }, Each.Label, Each.bOn ? 1 : 0.62);
						Pen.Hit(Ring, Each, 4);
					}
					Along += Fw + 12 + (Count > 5 ? 2 : 6);
				}
				Y += Fh + 12 + G(18);
			}
			if (!View.Asks.empty())
			{
				if (bDraw) { Pen.Kicker(X, Y, "What do you ask?"); }
				Y += 28;
				Y += Pen.Chips(X, Y, W, View.Asks, false, bDraw) + G(16);
			}
			{
				const double Tab = std::max(82.0, std::max(View.Much.empty() ? 0.0 : Pen.KickerWide("How much"), Pen.KickerWide(View.WhereHead)) + 16);
				double Each = Named(Pen, X, Y, W, View.WhereHead, View.Where, View.WhereNote, Tab, bDraw);
				if (Each > 0) { Y += Each + G(12); }
				Each = Named(Pen, X, Y, W, View.Much.empty() ? std::string() : std::string("How much"), View.Much, std::string(), Tab, bDraw);
				if (Each > 0) { Y += Each + G(12); }
				Each = Named(Pen, X, Y, W, "When", View.When, std::string(), Tab, bDraw);
				if (Each > 0) { Y += Each + G(12); }
			}
			if (View.bWire)
			{
				Y += G(12);
				const std::string Words = Upper(View.Wire.Text);
				const double Paper = 18 + 26 + 14 + Pen.ParaHigh(W - 56, Words, TypedBody, 1.4) + 18;
				if (bDraw)
				{
					FPen Askew = Pen;
					Askew.Turn = 0.6;
					Askew.Mid = FPt{ X + W / 2, Y + Paper / 2 };
					Askew.Paper(FRect{ X, Y, W, Paper });
					Askew.Text(X + 28, Y + 18, 26, View.Wire.From, TypedBold, FInk{ Kit::Ink, 1 });
					Askew.Text(X + W - 28 - Askew.Wide(View.Wire.When, TypedBold), Y + 18, 26, View.Wire.When, TypedBold, FInk{ Kit::Ink, 1 });
					Askew.Box(FRect{ X + 26, Y + 47, W - 52, 2 }, FInk{ 0x6B573A, 1 });
					Askew.Para(X + 28, Y + 58, W - 56, Words, TypedBody, FInk{ Kit::Ink, 1 }, 1.4);
				}
				Y += Paper + G(20);
			}
			if (!View.Badge.empty() || !View.BadgeWhy.empty())
			{
				const double Bw = View.Badge.empty() ? 0 : Pen.BadgeWide(View.Badge) + 14;
				if (bDraw && Bw > 0) { Pen.Badge(X, Y, View.Badge, View.Tone); }
				const double Lines = bDraw ? Pen.Para(X + Bw, Y + 4, W - Bw, View.BadgeWhy, SmallItalic, FInk{ Kit::Muted, 1 }) : Pen.ParaHigh(W - Bw, View.BadgeWhy, SmallItalic);
				Y += std::max(Bw > 0 ? 33.0 : 0.0, Lines + 6) + G(16);
			}
			if (!View.SweetHead.empty())
			{
				if (bDraw)
				{
					Pen.Kicker(X, Y, View.SweetHead);
					const double Nx = X + Pen.KickerWide(View.SweetHead) + 16;
					Pen.DrawUps(Nx, Y + 11, 1, 15, Kit::Good);
					Pen.Text(Nx + 16, Y - 2, 25, View.SweetNote.size() > 4 ? View.SweetNote.substr(4) : std::string(), SmallItalic, FInk{ Kit::Muted, 1 });
				}
				Y += 28;
				Y += Pen.Chips(X, Y, W, View.Sweet, true, bDraw, 8) + G(16);
			}
			if (View.bMain)
			{
				if (bDraw) { Pen.Button(FRect{ X, Y, W, 54 }, View.Main, true); }
				Y += 54 + 11;
			}
			if (!View.Side.empty())
			{
				const double Bw = (W - 11.0 * static_cast<double>(View.Side.size() - 1)) / static_cast<double>(View.Side.size());
				for (size_t K = 0; K < View.Side.size(); ++K) { if (bDraw) { Pen.Button(FRect{ X + static_cast<double>(K) * (Bw + 11), Y, Bw, 46 }, View.Side[K], false, K > 0); } }
				Y += 46 + 11;
			}
			if (!View.Letters.empty() && Drop < 1)
			{
				Y += G(10);
				if (bDraw) { Pen.Box(FRect{ X, Y, W, 1 }, FInk{ Kit::CardEdge, 1 }); Pen.Kicker(X, Y + G(14), "They write to you too"); }
				Y += G(14) + 30;
				Y += Letter(Pen, View.Letters[0], X, Y, W, bDraw) + 6;
			}
			return Y + G(18) - Py;
		}

		double PromiseCard(const FPen& Pen, const FPromise& P, double X, double Y, double W, bool bDraw, double High)
		{
			const double In = 18, Room = W - 2 * In;
			if (bDraw)
			{
				Pen.CardBox(FRect{ X, Y, W, High }, false);
				Pen.Flag(X + In, Y + 15, 44, P.Nat);
				Pen.Kicker(X + In + 58, Y + 18, P.Head);
				Pen.Badge(X + W - In - Pen.BadgeWide(P.Badge, true), Y + 14, P.Badge, P.Tone, true);
			}
			double At = Y + 14 + 27 + 9;
			At += bDraw ? Pen.Para(X + In, At, Room, P.Text, Body, FInk{ Kit::Cream, 1 }) : Pen.ParaHigh(Room, P.Text, Body);
			if (!P.Why.empty()) { At += 3; At += bDraw ? Pen.Para(X + In, At, Room, "Why: " + P.Why, SmallItalic, FInk{ Kit::Muted, 1 }) : Pen.ParaHigh(Room, "Why: " + P.Why, SmallItalic); }
			if (!P.Buttons.empty()) { At += 10; At += Pen.Chips(X + In, At, Room, P.Buttons, true, bDraw); }
			return At + 15 - Y;
		}

		void Book(const FPen& Pen, const FView& View, double W, double H, int Rolled, FPicture& Out)
		{
			RightShade(Pen.Measure, Out, W, H);
			const double Pw = 700, Px = W - 40 - Pw, In = 32, X = Px + In, Room = Pw - 2 * In, Top = 40, Most = H - 2 * Top;
			const double FootH = (View.Foot.empty() ? 0 : Pen.ParaHigh(Room, View.Foot, SmallItalic) + 14) + 60.0 * static_cast<double>(View.Side.size()) + 14;
			// (what is laid: the letters first, then as many promises as there is room for)
			double Used = 24 + 21 + 48 + 16;
			std::vector<double> Lh;
			for (const FLetter& Each : View.Letters) { Lh.push_back(Letter(Pen, Each, 0, 0, Room - 28, false) + 34); Used += Lh.back() + 14; }
			const int Total = static_cast<int>(View.Promises.size());
			Rolled = std::max(0, std::min(Rolled, Total - 1));
			int Shown = 0;
			std::vector<double> Ph;
			for (int K = Rolled; K < Total; ++K)
			{
				const double Each = PromiseCard(Pen, View.Promises[static_cast<size_t>(K)], 0, 0, Room, false, 0);
				if (Shown > 0 && Used + Each + 12 + FootH + (K + 1 < Total || Rolled > 0 ? 30 : 0) > Most) { break; }
				Ph.push_back(Each); Used += Each + 12; ++Shown;
			}
			Out.Rolled = Rolled;
			Out.Below = Total - Rolled - Shown;
			if (Out.Below > 0 || Rolled > 0) { Used += 30; }
			const FRect At{ Px, Top, Pw, std::min(Most, Used + FootH) };
			Pen.Panel(At);
			Out.Solid.push_back(At);
			Out.Free = FRect{ 40, 60, Px - 80, H - 120 };
			const double Lw = Pen.ButtonWide(View.Leave);
			Pen.Button(FRect{ Px + Pw - In - Lw, Top + 28, Lw, 46 }, View.Leave, false, true);
			Pen.Kicker(X, Top + 24, View.Kicker);
			Pen.Text(X, Top + 45, 48, View.Title, HeadSmall, FInk{ Kit::Bright, 1 });
			double Y = Top + 24 + 21 + 48 + 16;
			for (size_t K = 0; K < View.Letters.size(); ++K)
			{
				Pen.CardBox(FRect{ X - 4, Y, Room + 8, Lh[K] }, true);
				Letter(Pen, View.Letters[K], X + 14, Y + 17, Room - 28, true);
				Y += Lh[K] + 14;
			}
			for (int K = 0; K < Shown; ++K) { PromiseCard(Pen, View.Promises[static_cast<size_t>(Rolled + K)], X, Y, Room, true, Ph[static_cast<size_t>(K)]); Y += Ph[static_cast<size_t>(K)] + 12; }
			if (Out.Below > 0 || Rolled > 0)
			{
				const std::string More = Out.Below > 0 ? std::to_string(Out.Below) + " more below. Turn the wheel to see " + (Out.Below == 1 ? "it." : "them.") : std::string("Turn the wheel to go back up.");
				Pen.Text(X + 2, Y - 2, 26, More, SmallItalic, FInk{ Kit::Kicker, 1 });
				Y += 30;
			}
			if (!View.Foot.empty()) { Y += Pen.Para(X, Y, Room, View.Foot, SmallItalic, FInk{ Kit::Muted, 1 }) + 14; }
			for (const FBtn& Each : View.Side) { Pen.Button(FRect{ X, Y, Room, 48 }, Each, true); Y += 60; }
		}

		// -----------------------------------------------------------------------------------------------------------
		// Where you stand (release 2, row goodname): the world as a ladder from friends down to enemies, one country's reasons
		// as a bill that adds up to its needle, and the player's own part and place

		/** Where a view from -100 to 100 stands along a track. */
		double AlongTrack(double X, double W, int V) { return X + W * (std::max(-100, std::min(100, V)) + 100) / 200.0; }
		/** The track: an enemy's third in red, a friend's in green, the knob where the country stands. */
		void Needle(const FPen& Pen, double X, double Y, double W, int V, bool bBig)
		{
			const double H = bBig ? 16 : 10, Knob = bBig ? 26 : 16, Lo = AlongTrack(X, W, -25), Hi = AlongTrack(X, W, 25);
			Pen.Box(FRect{ X, Y, W, H }, FInk{ 0x3A3128, 1 }, FInk{ 0, 0 }, 0, 3);
			Pen.Box(FRect{ X, Y, Lo - X, H }, FInk{ 0x8A3A2B, 0.85 }, FInk{ 0, 0 }, 0, 3);
			Pen.Box(FRect{ Hi, Y, X + W - Hi, H }, FInk{ 0x4F7A40, 0.9 }, FInk{ 0, 0 }, 0, 3);
			Pen.Box(FRect{ X + W / 2 - 0.75, Y - 3, 1.5, H + 6 }, FInk{ Kit::Muted, 0.7 });
			const double At = AlongTrack(X, W, V);
			const uint32_t Ink = V <= -25 ? Kit::Bad : V >= 25 ? Kit::Good : Kit::Bright;
			Pen.Box(FRect{ At - Knob / 2, Y + H / 2 - Knob / 2, Knob, Knob }, FInk{ Ink, 1 }, FInk{ Kit::Dark, 1 }, bBig ? 3 : 2, Knob / 2);
		}
		/** A small triangle: up in green where a view warmed, down in red where it cooled. */
		void Moved(const FPen& Pen, double X, double MidY, int Way)
		{
			if (Way == 0) { return; }
			const double W = 13, H = 11;
			FDraw& D = Pen.Add(EDraw::Shape, FRect{ X, MidY - H / 2, W, H });
			D.Fill = FInk{ Way > 0 ? Kit::Good : Kit::Bad, 1 };
			D.Tris = Way > 0 ? std::vector<FPt>{ FPt{ X, MidY + H / 2 }, FPt{ X + W / 2, MidY - H / 2 }, FPt{ X + W, MidY + H / 2 } } : std::vector<FPt>{ FPt{ X, MidY - H / 2 }, FPt{ X + W, MidY - H / 2 }, FPt{ X + W / 2, MidY + H / 2 } };
		}
		/** Lines with a brass dot before each. Returns how high they stand. */
		double Dotted(const FPen& Pen, double X, double Y, double W, const std::vector<std::string>& Lines, const FFace& Face, uint32_t Ink, bool bDraw)
		{
			double Down = 0;
			for (const std::string& Each : Lines)
			{
				if (bDraw) { Pen.Box(FRect{ X + 2, Y + Down + Face.Size * 0.5, 7, 7 }, FInk{ Kit::Brass, 1 }, FInk{ 0, 0 }, 0, 3.5); }
				Down += (bDraw ? Pen.Para(X + 22, Y + Down, W - 22, Each, Face, FInk{ Ink, 1 }) : Pen.ParaHigh(W - 22, Each, Face)) + 7;
			}
			return Lines.empty() ? 0 : Down - 7;
		}

		/** The country picked: its flag and name, the word for how it sees him, the needle, the bill of reasons, and what it changes. */
		double PickCard(const FPen& Pen, const FNamePage& N, double X, double Y, double W, int MostWhy, bool bDraw, double High)
		{
			const double In = 22, Room = W - 2 * In;
			if (bDraw)
			{
				Pen.CardBox(FRect{ X, Y, W, High }, false);
				Pen.Flag(X + In, Y + 20, 76, N.PickNat);
				Pen.Text(X + In + 94, Y + 16, 40, N.PickName, Name, FInk{ Kit::Bright, 1 });
				Pen.Badge(X + In + 94, Y + 58, N.PickBadge, N.PickTone, true);
			}
			double At = Y + 20 + 76;
			// the needle, with its three words under it
			At += 12;
			if (bDraw)
			{
				Needle(Pen, X + In, At + 6, Room, N.PickV, true);
				const double Wy = At + 32;
				Pen.Kicker(X + In, Wy, "ENEMY", N.PickRegard == "enemy" ? Kit::Bad : Kit::Muted);
				const std::string Mid = "NEITHER";
				Pen.Kicker(X + In + (Room - Pen.KickerWide(Mid)) / 2, Wy, Mid, N.PickRegard == "neutral" ? Kit::Bright : Kit::Muted);
				const std::string Fr = "FRIEND";
				Pen.Kicker(X + In + Room - Pen.KickerWide(Fr), Wy, Fr, N.PickRegard == "friend" ? Kit::Good : Kit::Muted);
			}
			At += 32 + 21 + 16;
			// the bill: each reason and what it is worth, the heaviest first
			if (!N.Why.empty())
			{
				if (bDraw) { Pen.Kicker(X + In, At, "WHY"); }
				At += 21 + 8;
				int Shown = 0;
				for (const FNameWhy& Each : N.Why)
				{
					if (Shown >= MostWhy) { break; }
					const std::string Sum = std::string(Each.V > 0 ? "+" : Each.V < 0 ? "\xE2\x88\x92" : "") + std::to_string(Each.V < 0 ? -Each.V : Each.V);
					if (bDraw) { Pen.Text(X + In + 50 - Pen.Wide(Sum, TypedBold), At, 28, Sum, TypedBold, FInk{ Each.V >= 0 ? Kit::Good : Kit::Bad, 1 }); }
					At += (bDraw ? Pen.Para(X + In + 66, At, Room - 66, Each.Text, Body, FInk{ Kit::Cream, 1 }) : Pen.ParaHigh(Room - 66, Each.Text, Body)) + 6;
					++Shown;
				}
				At += 8;
			}
			if (!N.Means.empty())
			{
				if (bDraw) { Pen.Box(FRect{ X + In, At, Room, 1 }, FInk{ Kit::CardEdge, 1 }); }
				At += 14;
				if (bDraw) { Pen.Kicker(X + In, At, N.MeansHead); }
				At += 21 + 8;
				At += Dotted(Pen, X + In, At, Room, N.Means, Body, Kit::Cream, bDraw);
			}
			return At + 20 - Y;
		}

		/** One deed: its month, under it a bar that shortens as it is forgotten, and beside them what he did and when it is gone. Returns its height. */
		double DeedRow(const FPen& Pen, const FNameDeed& Deed, double X, double Y, double Room, bool bDraw)
		{
			const double WhenW = 150, BarW = 118, Tx = X + WhenW, Tw = Room - WhenW;
			double At = Y;
			if (bDraw)
			{
				Pen.Text(X, At + 2, 26, Deed.When, Small, FInk{ Kit::Muted, 1 });
				// (under the month, how much of it is still told)
				Pen.Box(FRect{ X, At + 34, BarW, 6 }, FInk{ 0x3A3128, 1 }, FInk{ 0, 0 }, 0, 3);
				Pen.Box(FRect{ X, At + 34, std::max(4.0, BarW * std::max(0.0, std::min(1.0, Deed.Left))), 6 }, FInk{ Deed.bGood ? Kit::Good : Kit::Bad, 1 }, FInk{ 0, 0 }, 0, 3);
				Pen.Para(Tx, At, Tw, Deed.Text, Body, FInk{ Kit::Cream, 1 });
			}
			At += Pen.ParaHigh(Tw, Deed.Text, Body) + 2;
			At += (bDraw ? Pen.Para(Tx, At, Tw, Deed.Fades, SmallItalic, FInk{ Kit::Muted, 1 }) : Pen.ParaHigh(Tw, Deed.Fades, SmallItalic)) + 12;
			return At - Y;
		}

		/** What the world remembers of him: each deed with its month, and a bar that shortens as it is forgotten. Returns its height. */
		double RecordCard(const FPen& Pen, const FNamePage& N, double X, double Y, double W, int MostRows, bool bDraw, double High)
		{
			const double In = 22, Room = W - 2 * In;
			if (bDraw)
			{
				Pen.CardBox(FRect{ X, Y, W, High }, false);
				Pen.Kicker(X + In, Y + 20, N.RecordHead);
				// (where the country above leaves room for a few only, how many there are: the rest stand under the chip "What you did")
				const int Told = static_cast<int>(N.Record.size());
				if (MostRows < Told)
				{
					const std::string Of = std::to_string(MostRows) + " OF " + std::to_string(Told);
					Pen.Kicker(X + W - In - Pen.KickerWide(Of), Y + 20, Of, Kit::Muted);
				}
			}
			double At = Y + 20 + 21 + 10;
			int Shown = 0;
			for (const FNameDeed& Each : N.Record)
			{
				if (Shown >= MostRows) { break; }
				At += DeedRow(Pen, Each, X + In, At, Room, bDraw);
				++Shown;
			}
			return At + 8 - Y;
		}

		/** His part: a sentence, then each member's share of the army (brass) over its share of the fighting. */
		double PartCard(const FPen& Pen, const FNamePage& N, double X, double Y, double W, int MostBars, bool bDraw, double High)
		{
			const double In = 22, Room = W - 2 * In;
			if (bDraw)
			{
				Pen.CardBox(FRect{ X, Y, W, High }, false);
				Pen.Kicker(X + In, Y + 20, N.PartHead);
			}
			double At = Y + 20 + 21 + 8;
			if (bDraw) { Pen.Badge(X + In, At, N.PartBadge, N.PartTone, true); }
			At += 28 + 10;
			At += (bDraw ? Pen.Para(X + In, At, Room, N.PartText, Body, FInk{ Kit::Cream, 1 }) : Pen.ParaHigh(Room, N.PartText, Body)) + 12;
			double Top = 0.01;
			for (const FNameBar& Each : N.Bars) { Top = std::max(Top, std::max(Each.Army, Each.Work)); }
			const double NameW = 150, BarX = X + In + 44 + NameW, BarW = Room - 44 - NameW - 56;
			int Shown = 0;
			for (const FNameBar& Each : N.Bars)
			{
				if (Shown >= MostBars) { break; }
				if (bDraw)
				{
					Pen.Flag(X + In, At + 5, 34, Each.Nat);
					Pen.Text(X + In + 44, At, 30, Each.bMe ? std::string("You") : Each.Name, Each.bMe ? BodyBold : Body, FInk{ Each.bMe ? Kit::Bright : Kit::Cream, 1 });
					const double Aw = std::max(3.0, BarW * Each.Army / Top), Ww = std::max(3.0, BarW * Each.Work / Top);
					Pen.Box(FRect{ BarX, At + 5, Aw, 9 }, FInk{ Kit::Brass, 1 }, FInk{ 0, 0 }, 0, 2);
					Pen.Box(FRect{ BarX, At + 17, Ww, 9 }, FInk{ Each.bMe ? (N.PartTone == "bad" ? Kit::Bad : N.PartTone == "good" ? Kit::Good : Kit::Fair) : 0x8FA6B8u, 1 }, FInk{ 0, 0 }, 0, 2);
					const std::string Pct = std::to_string(static_cast<int>(std::round(Each.Work * 100))) + "%";
					Pen.Text(X + In + Room - Pen.Wide(Pct, Small), At + 2, 28, Pct, Small, FInk{ Kit::Muted, 1 });
				}
				At += 36;
				++Shown;
			}
			if (Shown > 0)
			{
				if (bDraw)
				{
					Pen.Box(FRect{ BarX, At + 8, 18, 9 }, FInk{ Kit::Brass, 1 }, FInk{ 0, 0 }, 0, 2);
					Pen.Text(BarX + 26, At, 24, "its army", SmallItalic, FInk{ Kit::Muted, 1 });
					const double Next = BarX + 26 + Pen.Wide("its army", SmallItalic) + 22;
					Pen.Box(FRect{ Next, At + 8, 18, 9 }, FInk{ 0x8FA6B8, 1 }, FInk{ 0, 0 }, 0, 2);
					Pen.Text(Next + 26, At, 24, "its fighting", SmallItalic, FInk{ Kit::Muted, 1 });
				}
				At += 24 + 10;
			}
			if (!N.PartNote.empty()) { At += bDraw ? Pen.Para(X + In, At, Room, N.PartNote, SmallItalic, FInk{ Kit::Quote, 1 }) : Pen.ParaHigh(Room, N.PartNote, SmallItalic); }
			return At + 18 - Y;
		}

		/** His place: where he stands and the ways out or in; or the question before a step, with what would come of it. */
		double PlaceCard(const FPen& Pen, const FNamePage& N, double X, double Y, double W, bool bDraw, double High)
		{
			const double In = 22, Room = W - 2 * In;
			if (bDraw) { Pen.CardBox(FRect{ X, Y, W, High }, N.bAsk); }
			double At = Y + 20;
			if (N.bAsk)
			{
				At += (bDraw ? Pen.Para(X + In, At, Room, N.AskTitle, NameSmall, FInk{ Kit::Bright, 1 }, 1.2) : Pen.ParaHigh(Room, N.AskTitle, NameSmall, 1.2)) + 12;
				At += Dotted(Pen, X + In, At, Room, N.AskLines, Body, Kit::Cream, bDraw) + 18;
				if (bDraw)
				{
					const double Half = (Room - 12) / 2;
					Pen.Button(FRect{ X + In, At, Half, 48 }, N.AskYes, true);
					Pen.Button(FRect{ X + In + Half + 12, At, Half, 48 }, N.AskNo, false);
				}
				return At + 48 + 20 - Y;
			}
			if (bDraw) { Pen.Kicker(X + In, At, N.PlaceHead); }
			At += 21 + 8;
			At += (bDraw ? Pen.Para(X + In, At, Room, N.PlaceText, Body, FInk{ Kit::Cream, 1 }) : Pen.ParaHigh(Room, N.PlaceText, Body)) + 14;
			// (two to a row where there are two; one to a row where there are more, each with its whole name)
			const bool bPair = N.PlaceButtons.size() == 2;
			for (size_t K = 0; K < N.PlaceButtons.size(); ++K)
			{
				if (bPair)
				{
					const double Half = (Room - 12) / 2;
					if (bDraw) { Pen.Button(FRect{ X + In + static_cast<double>(K) * (Half + 12), At, Half, 46 }, N.PlaceButtons[K], false); }
					if (K == 1) { At += 46 + 10; }
				}
				else
				{
					const FBtn& B = N.PlaceButtons[K];
					if (bDraw) { Pen.Button(FRect{ X + In, At, Room, 44 }, B, false); }
					At += 44 + 8;
					// (a way that is shut says why, where he reads it without pointing)
					if (!B.bOk && !B.Tip.empty()) { At += (bDraw ? Pen.Para(X + In + 4, At - 2, Room - 8, B.Tip, SmallItalic, FInk{ Kit::Muted, 1 }) : Pen.ParaHigh(Room - 8, B.Tip, SmallItalic)) + 8; }
				}
			}
			return At + 12 - Y;
		}

		void Standing(const FPen& Pen, const FView& View, double W, double H, int Rolled, FPicture& Out)
		{
			const FNamePage& N = View.Name;
			{
				FPen Shade{ Pen.Measure, Out.Under };
				Shade.Box(FRect{ 0, 0, W, H }, FInk{ 0x0C0805, 0.66 });
			}
			const FRect At{ 48, 30, W - 96, H - 60 };
			Pen.Panel(At);
			Out.Solid.push_back(At);
			Out.Free = FRect{ 0, 0, 0, 0 };
			const double In = 34, X = At.X + In, Room = At.W - 2 * In;
			const double Lw = Pen.ButtonWide(View.Leave);
			Pen.Button(FRect{ At.Right() - In - Lw, At.Y + 26, Lw, 46 }, View.Leave, false, true);
			Pen.Kicker(X, At.Y + 22, View.Kicker);
			Pen.Text(X, At.Y + 43, 48, View.Title, HeadSmall, FInk{ Kit::Bright, 1 });
			double Y = At.Y + 22 + 21 + 48 + 6;
			Y += Pen.Para(X, Y, Room - Lw - 40, N.Lead, BodyItalic, FInk{ Kit::Quote, 1 }) + 16;

			// the world in one bar: friends, neither, enemies
			{
				const int All = std::max(1, N.Friends + N.Neutrals + N.Enemies);
				const double Fw = std::round(Room * N.Friends / All), Ew = std::round(Room * N.Enemies / All), Nw = Room - Fw - Ew;
				auto Count = [](int K, const char* One, const char* Many) { return std::to_string(K) + " " + (K == 1 ? One : Many); };
				Pen.Kicker(X, Y, Count(N.Friends, "COUNTRY COUNTS YOU A FRIEND", "COUNTRIES COUNT YOU A FRIEND"), Kit::Good);
				const std::string Mid = Count(N.Neutrals, "IS NEITHER", "ARE NEITHER");
				Pen.Kicker(X + (Room - Pen.KickerWide(Mid)) / 2, Y, Mid, Kit::Muted);
				const std::string End = Count(N.Enemies, "SEES AN ENEMY", "SEE AN ENEMY");
				Pen.Kicker(X + Room - Pen.KickerWide(End), Y, End, Kit::Bad);
				Y += 21 + 6;
				if (Fw > 0) { Pen.Box(FRect{ X, Y, Fw, 12 }, FInk{ 0x4F7A40, 1 }, FInk{ 0, 0 }, 0, 3); }
				if (Nw > 0) { Pen.Box(FRect{ X + Fw + (Fw > 0 ? 3 : 0), Y, Nw - (Fw > 0 ? 3 : 0) - (Ew > 0 ? 3 : 0), 12 }, FInk{ 0x5A5145, 1 }, FInk{ 0, 0 }, 0, 3); }
				if (Ew > 0) { Pen.Box(FRect{ X + Room - Ew, Y, Ew, 12 }, FInk{ 0x8A3A2B, 1 }, FInk{ 0, 0 }, 0, 3); }
				Y += 12 + 22;
			}

			// three columns: the world, one country, and the player himself
			const double Gap = 26, ListW = std::round(Room * 0.31), MineW = std::round(Room * 0.31), PickW = Room - ListW - MineW - 2 * Gap, Foot = At.Bottom() - 26, Most = Foot - Y;
			// ---- the ladder
			{
				double Ly = Y;
				Ly += Pen.Chips(X, Ly, ListW, N.Tabs, true) + 14;
				Ly += Pen.Para(X, Ly, ListW, N.RowsHead, KickerFace, FInk{ Kit::Kicker, 1 }, 1.3) + 8;
				const double RowH = 46, TrackW = std::round(ListW * 0.36), MoveW = 22;
				// (Under "What you did" his deeds stand in the ladder's place, at full length, and the wheel turns them as it turns the ladder.)
				const bool bDeeds = N.Rows.empty() && !N.All.empty();
				const int Total = static_cast<int>(bDeeds ? N.All.size() : N.Rows.size());
				int Fit = std::max(1, static_cast<int>((Foot - Ly) / RowH));
				if (bDeeds)
				{
					// (deeds are of unequal height: as many, from the one the wheel stands at, as end above the foot, less a line for what is left over)
					auto Fits = [&](int First, double Floor)
					{
						double Tall = 0;
						int Count = 0;
						while (First + Count < Total)
						{
							const double Next = DeedRow(Pen, N.All[static_cast<size_t>(First + Count)], X, Ly, ListW, false);
							if (Ly + Tall + Next > Floor) { break; }
							Tall += Next;
							++Count;
						}
						return std::max(1, Count);
					};
					Rolled = std::max(0, std::min(Rolled, Total - 1));
					Fit = Fits(Rolled, Foot);
					if (Rolled > 0 || Rolled + Fit < Total) { Fit = Fits(Rolled, Foot - 30); }
				}
				else
				{
					if (Total > Fit) { Fit = std::max(1, static_cast<int>((Foot - Ly - 30) / RowH)); }
					Rolled = std::max(0, std::min(Rolled, std::max(0, Total - Fit)));
				}
				const int Shown = std::min(Fit, Total - Rolled);
				Out.Rolled = Rolled;
				Out.Below = Total - Rolled - Shown;
				for (int K = 0; bDeeds && K < Shown; ++K) { Ly += DeedRow(Pen, N.All[static_cast<size_t>(Rolled + K)], X, Ly, ListW, true); }
				for (int K = 0; !bDeeds && K < Shown; ++K)
				{
					const FNameRow& R = N.Rows[static_cast<size_t>(Rolled + K)];
					const FRect Row{ X - 6, Ly, ListW + 12, RowH - 4 };
					if (R.bOn) { Pen.CardBox(Row, true); }
					Pen.Flag(X + 4, Ly + 8, 40, R.Nat);
					const double NameX = X + 56, TrackX = X + ListW - MoveW - TrackW, TagW = R.Tag.empty() ? 0 : Pen.KickerWide(R.Tag) + 12;
					FFace Face = R.bOn ? BodyBold : Body;
					const double NameRoom = TrackX - 14 - NameX - TagW;
					std::string Shownname = R.Name;
					while (Pen.Wide(Shownname, Face) > NameRoom && Face.Size > 17) { Face.Size -= 0.5; }
					if (Pen.Wide(Shownname, Face) > NameRoom) { const std::vector<std::string> Cut = Pen.Break(Shownname, Face, NameRoom, 1); Shownname = Cut.empty() ? std::string() : Cut[0]; }
					Pen.Text(NameX, Ly + 6, 30, Shownname, Face, FInk{ R.bOn ? Kit::Bright : Kit::Cream, 1 });
					if (!R.Tag.empty()) { Pen.Kicker(NameX + Pen.Wide(Shownname, Face) + 12, Ly + 11, R.Tag, R.Tag == "ALLY" ? Kit::Kicker : Kit::Bad); }
					Needle(Pen, TrackX, Ly + 16, TrackW, R.V, false);
					Moved(Pen, X + ListW - 14, Ly + 21, R.Moved);
					FBtn B; B.Act = R.Act; B.Tip = R.Name;
					Pen.Hit(Row, B, 5);
					Ly += RowH;
				}
				if (Out.Below > 0 || Rolled > 0)
				{
					const std::string More = Out.Below > 0 ? std::to_string(Out.Below) + " more below. Turn the wheel to see " + (Out.Below == 1 ? "it." : "them.") : std::string("Turn the wheel to go back up.");
					Pen.Text(X + 2, Ly + 2, 26, More, SmallItalic, FInk{ Kit::Kicker, 1 });
				}
			}
			// ---- the country picked
			if (N.bPick)
			{
				const double Px = X + ListW + Gap;
				int MostWhy = 6;
				double High = PickCard(Pen, N, Px, Y, PickW, MostWhy, false, 0);
				while (High > Most && MostWhy > 2) { --MostWhy; High = PickCard(Pen, N, Px, Y, PickW, MostWhy, false, 0); }
				PickCard(Pen, N, Px, Y, PickW, MostWhy, true, std::min(High, Most));
				// (under it, as much of his record as there is room for)
				int MostRows = static_cast<int>(N.Record.size());
				const double Ry = Y + High + 16;
				while (MostRows > 0 && RecordCard(Pen, N, Px, Ry, PickW, MostRows, false, 0) > Foot - Ry) { --MostRows; }
				if (MostRows > 0) { RecordCard(Pen, N, Px, Ry, PickW, MostRows, true, RecordCard(Pen, N, Px, Ry, PickW, MostRows, false, 0)); }
			}
			// ---- the player himself: his part of the war, and his place (a question takes the part's room where both do not fit)
			{
				const double Mx = X + Room - MineW;
				const double PlaceH = PlaceCard(Pen, N, Mx, Y, MineW, false, 0);
				int MostBars = 5;
				double PartH = N.bPart ? PartCard(Pen, N, Mx, Y, MineW, MostBars, false, 0) : 0;
				while (N.bPart && PartH + 16 + PlaceH > Most && MostBars > 0) { --MostBars; PartH = PartCard(Pen, N, Mx, Y, MineW, MostBars, false, 0); }
				const bool bBoth = N.bPart && PartH + 16 + PlaceH <= Most;
				double My = Y;
				if (bBoth) { PartCard(Pen, N, Mx, My, MineW, MostBars, true, PartH); My += PartH + 16; }
				PlaceCard(Pen, N, Mx, My, MineW, true, PlaceH);
			}
		}

		// -----------------------------------------------------------------------------------------------------------
		// Before the meeting

		void Call(const FPen& Pen, const FView& View, double W, double H, FPicture& Out)
		{
			{ FPen Shade{ Pen.Measure, Out.Under }; Shade.Box(FRect{ 0, 0, W, H }, FInk{ 0x0C0805, 0.6 }); }
			const double Pw = 1060, X = (W - Pw) / 2, In = 40, Room = Pw - 2 * In, ColW = (Room - 2 * 24) / 3;
			double TextH = 0;
			for (const FSheetRow& Each : View.Sheet) { TextH = std::max(TextH, Pen.ParaHigh(ColW, Each.Text, Body)); }
			// (Who comes, side by side: the flag, the name, its record, and what it could do for him now.)
			const size_t Guests = std::min<size_t>(2, View.Cards.size());
			const double GuestW = Guests > 1 ? (Room - 36) / 2 : Room, GuestText = GuestW - 118;
			double GuestsH = 0;
			for (size_t K = 0; K < Guests; ++K) { GuestsH = std::max(GuestsH, 34 + 25 + Pen.ParaHigh(GuestText, View.Cards[K].Wants, Body)); }
			GuestsH = Guests == 0 ? 0 : std::max(GuestsH, 62.0) + 24;
			const double PickH = View.Allies.empty() ? 0 : 26 + 48 + 24;
			const double FootH = Pen.ParaHigh(Room, View.Foot, SmallItalic) + 18;
			const double High = 30 + 21 + 54 + 26 + GuestsH + PickH + 26 + TextH + 28 + FootH + 56 + 32;
			const FRect At{ X, (H - High) / 2, Pw, High };
			Pen.Panel(At);
			Out.Solid.push_back(At);
			double Y = At.Y + 30;
			Pen.Kicker(X + In, Y, View.Kicker);
			Pen.Text(X + In, Y + 21, 54, View.Title, Head, FInk{ Kit::Bright, 1 });
			Y += 21 + 54 + 26;
			for (size_t K = 0; K < Guests; ++K)
			{
				const FCard& Each = View.Cards[K];
				const double Gx = X + In + static_cast<double>(K) * (GuestW + 36);
				Pen.Flag(Gx, Y + 4, 96, Each.Nat);
				Pen.Text(Gx + 118, Y - 3, 34, Each.Name, FFace{ EFace::SerifBold, 25, 0 }, FInk{ Kit::Bright, 1 });
				Pen.Text(Gx + 118, Y + 32, 24, Each.Record, Small, FInk{ Each.Broken > Each.Kept ? Kit::Bad : Each.Kept > 0 ? Kit::Good : Kit::Muted, 1 });
				Pen.Para(Gx + 118, Y + 59, GuestText, Each.Wants, Body, FInk{ Kit::Cream, 1 });
			}
			Y += GuestsH;
			if (!View.Allies.empty())
			{
				Pen.Kicker(X + In, Y, View.WhereHead);
				double Along = X + In;
				for (const FBtn& Each : View.Allies)
				{
					const FRect Ring{ Along, Y + 26, 72, 48 };
					Pen.Box(Ring, FInk{ 0, Each.bOn ? 0.25 : 0.0 }, FInk{ Each.bOn ? Kit::Brass : Kit::Edge, 1 }, Each.bOn ? 2.5 : 1, 4);
					Pen.Flag(FRect{ Along + 6, Y + 32, 60, 36 }, Each.Label, Each.bOn ? 1 : 0.62);
					Pen.Hit(Ring, Each, 4);
					Along += 82;
				}
				Y += PickH;
			}
			for (size_t K = 0; K < View.Sheet.size(); ++K)
			{
				const double Cx = X + In + static_cast<double>(K) * (ColW + 24);
				Pen.Kicker(Cx, Y, std::to_string(K + 1) + "  " + View.Sheet[K].Name);
				Pen.Para(Cx, Y + 26, ColW, View.Sheet[K].Text, Body, FInk{ Kit::Cream, 1 });
			}
			Y += 26 + TextH + 28;
			Y += Pen.Para(X + In, Y, Room, View.Foot, SmallItalic, FInk{ View.bMain && View.Main.bOk ? Kit::Muted : Kit::Fair, 1 }) + 18;
			const double Lw = std::max(220.0, Pen.ButtonWide(View.Leave));
			if (View.bMain) { Pen.Button(FRect{ X + In, Y, Room - Lw - 14, 56 }, View.Main, true); }
			Pen.Button(FRect{ X + Pw - In - Lw, Y, Lw, 56 }, View.Leave, false, true);
		}
	}

	// -----------------------------------------------------------------------------------------------------------------

	bool ReadView(std::string_view Json, FView& Out, std::string* Error)
	{
		Out = FView();
		FValue V;
		FReader Reader(Json);
		if (!Reader.Read(V) || V.Kind != FValue::EKind::Object)
		{
			if (Error) { *Error = "not the war table's answer, at byte " + std::to_string(Reader.Where()); }
			return false;
		}
		Get(V, "open", Out.Open); Get(V, "note", Out.Note); Get(V, "dirty", Out.bDirty); Get(V, "look", Out.Look);
		Get(V, "kicker", Out.Kicker); Get(V, "title", Out.Title); Get(V, "step", Out.Step); Buttons(V, "steps", Out.Steps);
		if (const FValue* F = V.Field("leave")) { Take(*F, Out.Leave); }
		if (const FValue* F = V.Field("main")) { if (F->Kind == FValue::EKind::Object) { Take(*F, Out.Main); Out.bMain = true; } }
		Each(V, "cards", Out.Cards, [](const FValue& One, FCard& C)
		{
			Get(One, "nat", C.Nat); Get(One, "name", C.Name); Get(One, "quote", C.Quote); Get(One, "wants", C.Wants); Get(One, "fears", C.Fears); Get(One, "record", C.Record);
			Get(One, "stance", C.Stance); Get(One, "turn", C.Turn); Get(One, "act", C.Act); Get(One, "kept", C.Kept); Get(One, "broken", C.Broken); Get(One, "on", C.bOn);
		});
		Each(V, "plans", Out.Plans, [](const FValue& One, FPlan& P)
		{
			Get(One, "from", P.From); Get(One, "region", P.Region); Get(One, "nat", P.Nat); Get(One, "head", P.Head); Get(One, "title", P.Title); Get(One, "act", P.Act); Get(One, "foe", P.Foe); Get(One, "foes", P.Foes);
			Get(One, "for", P.For); Get(One, "against", P.Against); Get(One, "on", P.bOn); Get(One, "mine", P.bMine); Get(One, "asked", P.bAsked); Get(One, "hold", P.bHold);
		});
		Get(V, "caseHead", Out.CaseHead); Get(V, "caseNote", Out.CaseNote);
		Each(V, "cases", Out.Cases, [](const FValue& One, FCase& C) { Get(One, "id", C.Id); Get(One, "text", C.Text); Get(One, "why", C.Why); Get(One, "moves", C.Moves); Get(One, "act", C.Act); Get(One, "force", C.Force); });
		Each(V, "columns", Out.Columns, [](const FValue& One, FColumn& C)
		{
			Get(One, "nat", C.Nat); Get(One, "name", C.Name); Get(One, "act", C.Act); Get(One, "givesHead", C.GivesHead); Get(One, "getsHead", C.GetsHead); Get(One, "says", C.Says); Get(One, "badge", C.Badge); Get(One, "tone", C.Tone);
			Get(One, "me", C.bMe); Get(One, "on", C.bOn); Buttons(One, "jobs", C.Jobs); Get(One, "gives", C.Gives); Get(One, "gets", C.Gets); Get(One, "costs", C.Costs); Get(One, "gains", C.Gains); Get(One, "tilt", C.Tilt);
		});
		Buttons(V, "when", Out.When); Get(V, "sweetHead", Out.SweetHead); Get(V, "sweetNote", Out.SweetNote); Buttons(V, "sweet", Out.Sweet); Buttons(V, "pay", Out.Pay); Get(V, "payNote", Out.PayNote);
		Get(V, "sheetHead", Out.SheetHead);
		Each(V, "sheet", Out.Sheet, [](const FValue& One, FSheetRow& S) { Get(One, "nat", S.Nat); Get(One, "name", S.Name); Get(One, "text", S.Text); });
		Each(V, "flags", Out.Flags, [](const FValue& One, FFlagWord& S) { Get(One, "nat", S.Nat); Get(One, "word", S.Word); });
		Each(V, "trust", Out.Trust, [](const FValue& One, FTrust& T) { Get(One, "nat", T.Nat); Get(One, "name", T.Name); Get(One, "badge", T.Badge); Get(One, "tone", T.Tone); Get(One, "why", T.Why); Buttons(One, "chips", T.Chips); });
		Get(V, "foot", Out.Foot); Buttons(V, "side", Out.Side); Buttons(V, "allies", Out.Allies); Buttons(V, "asks", Out.Asks);
		Get(V, "whereHead", Out.WhereHead); Buttons(V, "where", Out.Where); Get(V, "whereNote", Out.WhereNote); Buttons(V, "much", Out.Much);
		if (const FValue* F = V.Field("wire")) { if (F->Kind == FValue::EKind::Object) { Get(*F, "from", Out.Wire.From); Get(*F, "when", Out.Wire.When); Get(*F, "text", Out.Wire.Text); Out.bWire = true; } }
		Get(V, "badge", Out.Badge); Get(V, "tone", Out.Tone); Get(V, "badgeWhy", Out.BadgeWhy);
		Each(V, "letters", Out.Letters, [](const FValue& One, FLetter& L) { Get(One, "id", L.Id); Get(One, "nat", L.Nat); Get(One, "name", L.Name); Get(One, "text", L.Text); Buttons(One, "buttons", L.Buttons); });
		Each(V, "promises", Out.Promises, [](const FValue& One, FPromise& P)
		{
			Get(One, "id", P.Id); Get(One, "nat", P.Nat); Get(One, "mine", P.bMine); Get(One, "head", P.Head); Get(One, "badge", P.Badge); Get(One, "tone", P.Tone); Get(One, "text", P.Text); Get(One, "why", P.Why); Buttons(One, "buttons", P.Buttons);
		});
		if (const FValue* F = V.Field("name"))
		{
			if (F->Kind == FValue::EKind::Object)
			{
				FNamePage& N = Out.Name;
				Out.bName = true;
				Get(*F, "lead", N.Lead); Get(*F, "rowsHead", N.RowsHead); Buttons(*F, "tabs", N.Tabs);
				if (const FValue* C = F->Field("counts")) { Get(*C, "friend", N.Friends); Get(*C, "neutral", N.Neutrals); Get(*C, "enemy", N.Enemies); }
				Each(*F, "rows", N.Rows, [](const FValue& One, FNameRow& R) { Get(One, "nat", R.Nat); Get(One, "name", R.Name); Get(One, "regard", R.Regard); Get(One, "tag", R.Tag); Get(One, "act", R.Act); Get(One, "v", R.V); Get(One, "moved", R.Moved); Get(One, "on", R.bOn); });
				if (const FValue* P = F->Field("pick"))
				{
					if (P->Kind == FValue::EKind::Object)
					{
						N.bPick = true;
						Get(*P, "nat", N.PickNat); Get(*P, "name", N.PickName); Get(*P, "regard", N.PickRegard); Get(*P, "badge", N.PickBadge); Get(*P, "tone", N.PickTone); Get(*P, "v", N.PickV); Get(*P, "meansHead", N.MeansHead); Get(*P, "means", N.Means);
						Each(*P, "why", N.Why, [](const FValue& One, FNameWhy& W) { Get(One, "text", W.Text); Get(One, "v", W.V); });
					}
				}
				Get(*F, "recordHead", N.RecordHead);
				Each(*F, "record", N.Record, [](const FValue& One, FNameDeed& D) { Get(One, "when", D.When); Get(One, "text", D.Text); Get(One, "fades", D.Fades); Get(One, "good", D.bGood); Get(One, "left", D.Left); });
				Each(*F, "all", N.All, [](const FValue& One, FNameDeed& D) { Get(One, "when", D.When); Get(One, "text", D.Text); Get(One, "fades", D.Fades); Get(One, "good", D.bGood); Get(One, "left", D.Left); });
				if (const FValue* P = F->Field("part"))
				{
					if (P->Kind == FValue::EKind::Object)
					{
						N.bPart = true;
						Get(*P, "head", N.PartHead); Get(*P, "text", N.PartText); Get(*P, "badge", N.PartBadge); Get(*P, "tone", N.PartTone); Get(*P, "note", N.PartNote);
						Each(*P, "bars", N.Bars, [](const FValue& One, FNameBar& B) { Get(One, "nat", B.Nat); Get(One, "name", B.Name); Get(One, "army", B.Army); Get(One, "work", B.Work); Get(One, "me", B.bMe); });
					}
				}
				if (const FValue* P = F->Field("place"))
				{
					Get(*P, "head", N.PlaceHead); Get(*P, "text", N.PlaceText); Buttons(*P, "buttons", N.PlaceButtons);
					if (const FValue* A = P->Field("ask"))
					{
						if (A->Kind == FValue::EKind::Object)
						{
							N.bAsk = true;
							Get(*A, "title", N.AskTitle); Get(*A, "lines", N.AskLines);
							if (const FValue* Y = A->Field("yes")) { Take(*Y, N.AskYes); }
							if (const FValue* Y = A->Field("no")) { Take(*Y, N.AskNo); }
						}
					}
				}
			}
		}
		return true;
	}

	void MeshLine(const std::vector<FPt>& Points, double Width, double Dash, double Soft, std::vector<FVert>& Out)
	{
		// (points on top of each other are one)
		std::vector<FPt> P;
		for (const FPt& Each : Points)
		{
			if (P.empty() || std::abs(Each.X - P.back().X) + std::abs(Each.Y - P.back().Y) > 1e-3) { P.push_back(Each); }
		}
		if (P.size() < 2 || Width <= 0) { return; }
		const double In = std::max(0.0, Width / 2 - Soft / 2), Over = Width / 2 + Soft / 2;
		auto Quad = [&Out](const FPt& A, double Aa, const FPt& B, double Ba, const FPt& C, double Ca, const FPt& D, double Da)
		{
			Out.push_back(FVert{ A, Aa }); Out.push_back(FVert{ B, Ba }); Out.push_back(FVert{ C, Ca });
			Out.push_back(FVert{ C, Ca }); Out.push_back(FVert{ B, Ba }); Out.push_back(FVert{ D, Da });
		};
		// One unbroken piece: a strip along its points, each joint cut along the middle of its turn.
		auto Strip = [&](const std::vector<FPt>& S, bool bRing)
		{
			const size_t N = bRing ? S.size() - 1 : S.size();
			if (N < 2) { return; }
			std::vector<FPt> Side;
			for (size_t K = 0; K < N; ++K)
			{
				const bool bBefore = bRing || K > 0, bAfter = bRing || K + 1 < N;
				const FPt& Here = S[K];
				const FPt& Was = S[bBefore ? (K + N - 1) % N : K];
				const FPt& Next = S[bAfter ? (K + 1) % N : K];
				auto Across = [](const FPt& A, const FPt& B) { const double X = B.X - A.X, Y = B.Y - A.Y, L = std::max(1e-9, std::sqrt(X * X + Y * Y)); return FPt{ -Y / L, X / L }; };
				const FPt One = bBefore ? Across(Was, Here) : Across(Here, Next), Two = bAfter ? Across(Here, Next) : One;
				FPt Mid{ One.X + Two.X, One.Y + Two.Y };
				const double L = std::sqrt(Mid.X * Mid.X + Mid.Y * Mid.Y);
				if (L < 1e-6) { Side.push_back(Two); continue; } // (straight back on itself)
				Mid.X /= L; Mid.Y /= L;
				const double Reach = std::min(2.6, 1.0 / std::max(0.2, Mid.X * Two.X + Mid.Y * Two.Y));
				Side.push_back(FPt{ Mid.X * Reach, Mid.Y * Reach });
			}
			auto At = [&](size_t K, double Off) { return FPt{ S[K].X + Side[K].X * Off, S[K].Y + Side[K].Y * Off }; };
			for (size_t K = 0; K + 1 < N + (bRing ? 1 : 0); ++K)
			{
				const size_t J = (K + 1) % N;
				if (Soft > 0) { Quad(At(K, -Over), 0, At(J, -Over), 0, At(K, -In), 1, At(J, -In), 1); }
				if (In > 0) { Quad(At(K, -In), 1, At(J, -In), 1, At(K, In), 1, At(J, In), 1); }
				if (Soft > 0) { Quad(At(K, In), 1, At(J, In), 1, At(K, Over), 0, At(J, Over), 0); }
			}
		};
		if (Dash <= 0)
		{
			const FPt &A = P.front(), &B = P.back();
			Strip(P, P.size() > 3 && std::abs(A.X - B.X) + std::abs(A.Y - B.Y) < 1e-2);
			return;
		}
		// Broken: a dash, then a gap of three quarters of one, along the whole of it.
		std::vector<FPt> Piece{ P.front() };
		bool bInk = true;
		double Left = Dash;
		for (size_t K = 0; K + 1 < P.size(); ++K)
		{
			const FPt A = P[K], B = P[K + 1];
			const double Long = std::sqrt((B.X - A.X) * (B.X - A.X) + (B.Y - A.Y) * (B.Y - A.Y));
			double Gone = 0;
			while (Long - Gone > Left)
			{
				Gone += Left;
				const FPt Here{ A.X + (B.X - A.X) * Gone / Long, A.Y + (B.Y - A.Y) * Gone / Long };
				if (bInk) { Piece.push_back(Here); Strip(Piece, false); }
				Piece.assign(1, Here);
				bInk = !bInk;
				Left = bInk ? Dash : Dash * 0.75;
			}
			Left -= Long - Gone;
			if (bInk) { Piece.push_back(B); }
		}
		if (bInk) { Strip(Piece, false); }
	}

	void MeshGlow(const FRect& At, std::vector<FVert>& Out)
	{
		constexpr int Wide = 32, High = 18;
		auto Corner = [&At](int X, int Y)
		{
			const double U = static_cast<double>(X) / Wide, V = static_cast<double>(Y) / High;
			const double Dx = (U - 0.5) / 0.62, Dy = (V - 0.46) / 0.68, Far = std::sqrt(Dx * Dx + Dy * Dy);
			return FVert{ FPt{ At.X + At.W * U, At.Y + At.H * V }, std::max(0.0, std::min(1.0, (Far - 0.42) / 0.58)) };
		};
		for (int Y = 0; Y < High; ++Y)
		{
			for (int X = 0; X < Wide; ++X)
			{
				const FVert A = Corner(X, Y), B = Corner(X + 1, Y), C = Corner(X, Y + 1), D = Corner(X + 1, Y + 1);
				Out.insert(Out.end(), { A, B, C, C, B, D });
			}
		}
	}

	int LayersOf(const std::vector<FDraw>& Draws, std::vector<int>& Out)
	{
		Out.assign(Draws.size(), 0);
		std::vector<FRect> Room(Draws.size());
		int Most = 0;
		for (size_t K = 0; K < Draws.size(); ++K)
		{
			const FDraw& D = Draws[K];
			FRect R = D.At;
			if (!D.Points.empty() || !D.Tris.empty())
			{
				double MinX = 1e9, MinY = 1e9, MaxX = -1e9, MaxY = -1e9;
				for (const std::vector<FPt>* List : { &D.Points, &D.Tris })
				{
					for (const FPt& P : *List) { MinX = std::min(MinX, P.X); MinY = std::min(MinY, P.Y); MaxX = std::max(MaxX, P.X); MaxY = std::max(MaxY, P.Y); }
				}
				const double Edge = D.EdgeW * 2 + 1;
				R = FRect{ MinX - Edge, MinY - Edge, MaxX - MinX + 2 * Edge, MaxY - MinY + 2 * Edge };
			}
			if (std::abs(D.Turn) > 1e-9)
			{
				// (turned about its middle: the room of its turned corners)
				const double T = D.Turn * 3.14159265358979323846 / 180, Cos = std::cos(T), Sin = std::sin(T);
				double MinX = 1e9, MinY = 1e9, MaxX = -1e9, MaxY = -1e9;
				for (const FPt& P : { FPt{ R.X, R.Y }, FPt{ R.Right(), R.Y }, FPt{ R.X, R.Bottom() }, FPt{ R.Right(), R.Bottom() } })
				{
					const double X = D.Mid.X + (P.X - D.Mid.X) * Cos - (P.Y - D.Mid.Y) * Sin, Y = D.Mid.Y + (P.X - D.Mid.X) * Sin + (P.Y - D.Mid.Y) * Cos;
					MinX = std::min(MinX, X); MinY = std::min(MinY, Y); MaxX = std::max(MaxX, X); MaxY = std::max(MaxY, Y);
				}
				R = FRect{ MinX, MinY, MaxX - MinX, MaxY - MinY };
			}
			Room[K] = FRect{ R.X - 1, R.Y - 1, R.W + 2, R.H + 2 };
			for (size_t J = 0; J < K; ++J)
			{
				if (Room[J].Meets(Room[K])) { Out[K] = std::max(Out[K], Out[J] + (Draws[J].Kind == EDraw::Shape ? 2 : 1)); }
			}
			Most = std::max(Most, Out[K] + (D.Kind == EDraw::Shape ? 2 : 1));
		}
		return Most;
	}

	void UnitsOf(double PixelsWide, double PixelsHigh, double& W, double& H, double& PerUnit)
	{
		// (1920 across and 1080 down always fit, whichever way the window is the longer)
		PerUnit = std::max(0.25, std::min(PixelsWide / 1920.0, PixelsHigh / 1080.0));
		W = std::max(1.0, PixelsWide) / PerUnit;
		H = std::max(1.0, PixelsHigh) / PerUnit;
	}

	void LayPanels(const FView& View, double W, double H, int Rolled, const FMeasure& Measure, FPicture& Out)
	{
		Out.Clear();
		if (!View.IsOpen()) { return; }
		const FPen Pen{ Measure, Out.Draws, &Out.Hits };
		if (View.Open == "call") { Call(Pen, View, W, H, Out); }
		else if (View.Open == "meeting")
		{
			if (View.Step == 1) { Debate(Pen, View, W, H, Out); }
			else if (View.Step == 2) { Parts(Pen, View, W, H, Out); }
			else { Handshake(Pen, View, W, H, Out); }
		}
		else if (View.Open == "word")
		{
			RightShade(Measure, Out, W, H);
			const double Pw = 700, Px = W - 40 - Pw, Top = 36, Most = H - 2 * Top;
			double Tight = 1, High = Message(Pen, View, Px, Top, Pw, Tight, 0, false, 0, Out);
			int Drop = 0;
			while (High > Most && Tight > 0.35) { Tight -= 0.15; High = Message(Pen, View, Px, Top, Pw, Tight, Drop, false, 0, Out); }
			if (High > Most) { Drop = 1; High = Message(Pen, View, Px, Top, Pw, Tight, Drop, false, 0, Out); }
			Message(Pen, View, Px, Top, Pw, Tight, Drop, true, High, Out);
			Out.Free = FRect{ 40, 60, Px - 80, H - 120 };
		}
		else if (View.Open == "name") { if (View.bName) { Standing(Pen, View, W, H, Rolled, Out); } }
		else { Book(Pen, View, W, H, Rolled, Out); }
	}

	void LayMarks(const FView& View, const std::vector<FMark>& Marks, const FPicture& Panels, const FMeasure& Measure, std::vector<FDraw>& Draws, std::vector<FHit>& Hits)
	{
		const FPen Pen{ Measure, Draws, &Hits };
		const FRect& Free = Panels.Free;
		if (Free.W < 200 || Free.H < 160) { return; }
		struct FPlate { FRect At; };
		std::vector<FRect> Taken;
		std::vector<std::pair<FPt, FPt>> Shafts;
		// The arrows first, the plan on the table last of them, so that it lies on top.
		std::vector<size_t> Order;
		for (size_t K = 0; K < View.Plans.size(); ++K) { if (!View.Plans[K].bOn) { Order.push_back(K); } }
		for (size_t K = 0; K < View.Plans.size(); ++K) { if (View.Plans[K].bOn) { Order.push_back(K); } }
		auto InkOf = [&View](size_t K) { const FPlan& P = View.Plans[K]; return P.bMine ? Kit::MyArrow : K > 0 && View.Plans[K - 1].bMine ? Kit::AllyArrow : K <= 1 ? Kit::AllyArrow : Kit::SecondArrow; };
		auto Inside = [&Free](const FPt& P) { return Free.Has(P); };
		for (const size_t K : Order)
		{
			if (K >= Marks.size() || !Marks[K].bAt || !Inside(Marks[K].At)) { continue; }
			const FPlan& P = View.Plans[K];
			const uint32_t Ink = InkOf(K);
			const FPt Tip = Marks[K].At;
			FPt Tail = Marks[K].bFrom ? Marks[K].From : FPt{ Tip.X - 110, Tip.Y - 90 };
			double Dx = Tip.X - Tail.X, Dy = Tip.Y - Tail.Y, Long = std::sqrt(Dx * Dx + Dy * Dy);
			if (Long < 1) { Dx = 1; Dy = 0; Long = 1; }
			std::vector<FPt> Rim, Tris;
			if (P.bHold)
			{
				// (A place to be held: a wall across the way the enemy would come, its teeth turned to him.)
				const double Face = std::atan2(-Dy, -Dx);
				constexpr int Parts = 13;
				const double Half = 1.15, In = 40, Out = 52, Tooth = 64;
				auto Ring = [&](double Turn, double Far) { return FPt{ Tip.X + std::cos(Face + Turn) * Far, Tip.Y + std::sin(Face + Turn) * Far }; };
				for (int S = 0; S < Parts; ++S)
				{
					const double From = -Half + 2 * Half * S / Parts, To = -Half + 2 * Half * (S + 1) / Parts, Far = S % 2 == 0 ? Tooth : Out;
					const FPt A = Ring(From, In), B = Ring(To, In), C = Ring(From, Far), D = Ring(To, Far);
					Tris.insert(Tris.end(), { A, C, B, B, C, D });
					Rim.push_back(C); Rim.push_back(D);
				}
				for (int S = Parts; S >= 0; --S) { Rim.push_back(Ring(-Half + 2 * Half * S / Parts, In)); }
				Rim.push_back(Rim.front());
			}
			else
			{
				// (never a stub, never across half the map: the arrow is a hand's length whatever the height of the eye)
				const double Want = std::max(110.0, std::min(190.0, Long * 1.25));
				Tail = FPt{ Tip.X - Dx / Long * Want, Tip.Y - Dy / Long * Want };
				// (a bend to its left, as a hand would sweep it)
				const double Bend = Want * 0.22;
				const FPt Mid{ (Tail.X + Tip.X) / 2 + Dy / Long * Bend, (Tail.Y + Tip.Y) / 2 - Dx / Long * Bend };
				auto On = [&](double T) { const double U = 1 - T; return FPt{ U * U * Tail.X + 2 * U * T * Mid.X + T * T * Tip.X, U * U * Tail.Y + 2 * U * T * Mid.Y + T * T * Tip.Y }; };
				auto Way = [&](double T) { const double U = 1 - T; FPt D{ 2 * U * (Mid.X - Tail.X) + 2 * T * (Tip.X - Mid.X), 2 * U * (Mid.Y - Tail.Y) + 2 * T * (Tip.Y - Mid.Y) }; const double L = std::max(1e-6, std::sqrt(D.X * D.X + D.Y * D.Y)); return FPt{ D.X / L, D.Y / L }; };
				constexpr int Parts = 14;
				const double Neck = 0.68;
				std::vector<FPt> LeftSide, RightSide;
				for (int S = 0; S <= Parts; ++S)
				{
					const double T = Neck * S / Parts, Half = 9 + 5.5 * T / Neck;
					const FPt C = On(T), D = Way(T);
					LeftSide.push_back(FPt{ C.X + D.Y * Half, C.Y - D.X * Half });
					RightSide.push_back(FPt{ C.X - D.Y * Half, C.Y + D.X * Half });
				}
				const FPt C = On(Neck), D = Way(Neck);
				const FPt BarbL{ C.X + D.Y * 32 - D.X * 5, C.Y - D.X * 32 - D.Y * 5 }, BarbR{ C.X - D.Y * 32 - D.X * 5, C.Y + D.X * 32 - D.Y * 5 };
				Rim = LeftSide;
				Rim.push_back(BarbL); Rim.push_back(Tip); Rim.push_back(BarbR);
				for (size_t S = RightSide.size(); S-- > 0;) { Rim.push_back(RightSide[S]); }
				Rim.push_back(LeftSide.front());
				for (size_t S = 0; S + 1 < LeftSide.size(); ++S)
				{
					Tris.insert(Tris.end(), { LeftSide[S], RightSide[S], LeftSide[S + 1], LeftSide[S + 1], RightSide[S], RightSide[S + 1] });
				}
				Tris.insert(Tris.end(), { BarbL, BarbR, Tip });
			}
			if (P.bAsked)
			{
				FDraw& Halo = Pen.Add(EDraw::Line, FRect{});
				Halo.Points = Rim; Halo.Edge = FInk{ 0x120A05, 0.55 }; Halo.EdgeW = 8;
				FDraw& Line = Pen.Add(EDraw::Line, FRect{});
				Line.Points = Rim; Line.Edge = FInk{ Kit::AllyArrow, 1 }; Line.EdgeW = 4.5; Line.Dash = 12;
			}
			else
			{
				for (int S = 3; S >= 1; --S)
				{
					FDraw& Shade = Pen.Add(EDraw::Shape, FRect{});
					Shade.Fill = FInk{ 0, 0.16 };
					for (const FPt& Each : Tris) { Shade.Tris.push_back(FPt{ Each.X + S * 1.6, Each.Y + 3 + S * 2.4 }); }
				}
				FDraw& Body1 = Pen.Add(EDraw::Shape, FRect{});
				Body1.Tris = Tris; Body1.Points = Rim; Body1.Fill = FInk{ Ink, P.bOn ? 1.0 : 0.82 }; Body1.Edge = FInk{ 0x33200E, 1 }; Body1.EdgeW = 2.5;
			}
			double MinX = 1e9, MinY = 1e9, MaxX = -1e9, MaxY = -1e9;
			for (const FPt& Each : Rim) { MinX = std::min(MinX, Each.X); MinY = std::min(MinY, Each.Y); MaxX = std::max(MaxX, Each.X); MaxY = std::max(MaxY, Each.Y); }
			Taken.push_back(FRect{ MinX, MinY, MaxX - MinX, MaxY - MinY });
			if (!P.Act.empty()) { Hits.push_back(FHit{ Taken.back(), P.Act, P.bOn ? std::string("This plan is on the table.") : "Puts this plan on the table.", true, 8 }); }
		}
		// Then a plate for each: beside its arrow where there is room; a place out of sight has its plate at the edge toward it.
		for (size_t R = Order.size(); R-- > 0;)
		{
			const size_t K = Order[R];
			const FPlan& P = View.Plans[K];
			if (K >= Marks.size() || !Marks[K].bAt) { continue; }
			const FFace TitleFace{ EFace::SerifBold, 25, 0 };
			const uint32_t Ink = P.bAsked ? Kit::Bad : InkOf(K) == Kit::AllyArrow ? Kit::Bad : InkOf(K);
			const bool bSides = !P.For.empty() || !P.Against.empty(), bFoes = !P.Foes.empty();
			double Wide = std::max(Pen.KickerWide(P.Head), Pen.Wide(P.Title, TitleFace));
			double SidesW = 0;
			if (!P.For.empty()) { SidesW += Pen.Wide("For", Small) + 9 + 43.0 * static_cast<double>(P.For.size()); }
			if (!P.Against.empty()) { SidesW += (SidesW > 0 ? 12 : 0) + Pen.Wide("Against", Small) + 9 + 43.0 * static_cast<double>(P.Against.size()); }
			const double FoesW = bFoes ? 34 + 10 + Pen.Wide(P.Foes, BodyBold) : 0;
			Wide = std::max(Wide, std::max(SidesW, FoesW)) + 30;
			const double High = 9 + 21 + 33 + (bSides ? 7 + 24 : 0) + (bFoes ? 9 + 28 : 0) + 10;
			const FPt To = Marks[K].At;
			const bool bSeen = Inside(To);
			FRect Best;
			double Least = 1e18;
			const FRect Arrow = [&]() { FRect Near{ To.X - 20, To.Y - 20, 40, 40 }; for (const FRect& Each : Taken) { if (Each.Has(To) || (std::abs(Each.X + Each.W / 2 - To.X) < 160 && std::abs(Each.Y + Each.H / 2 - To.Y) < 160 && bSeen)) { return Each; } } return Near; }();
			const double Cx = Arrow.X + Arrow.W / 2, Cy = Arrow.Y + Arrow.H / 2;
			const FPt Spots[] = { { Arrow.Right() + 14, Cy - High / 2 }, { Arrow.X - 14 - Wide, Cy - High / 2 }, { Cx - Wide / 2, Arrow.Bottom() + 12 }, { Cx - Wide / 2, Arrow.Y - 12 - High }, { Arrow.Right() + 14, Arrow.Y - High }, { Arrow.X - 14 - Wide, Arrow.Y - High }, { Arrow.Right() + 14, Arrow.Bottom() }, { Arrow.X - 14 - Wide, Arrow.Bottom() },
				{ Cx - Wide / 2, Arrow.Bottom() + 24 + High }, { Cx - Wide / 2, Arrow.Y - 24 - 2 * High } };
			for (size_t S = 0; S < sizeof(Spots) / sizeof(Spots[0]); ++S)
			{
				FRect Try{ Spots[S].X, Spots[S].Y, Wide, High };
				const double Kx = std::max(Free.X, std::min(Try.X, Free.Right() - Wide)), Ky = std::max(Free.Y, std::min(Try.Y, Free.Bottom() - High));
				double Cost = (std::abs(Kx - Try.X) + std::abs(Ky - Try.Y)) * (bSeen ? 6 : 1) + static_cast<double>(S) * 8;
				Try.X = Kx; Try.Y = Ky;
				for (const FRect& Each : Taken)
				{
					if (Try.Meets(Each)) { Cost += 200 + (std::min(Try.Right(), Each.Right()) - std::max(Try.X, Each.X)) * (std::min(Try.Bottom(), Each.Bottom()) - std::max(Try.Y, Each.Y)) / 20; }
				}
				if (Cost < Least) { Least = Cost; Best = Try; }
			}
			// (a plate that still lies on another's goes down past it: out of sight, two places may lie the same way)
			for (int Turn = 0; Turn < 4 && !bSeen; ++Turn) { for (const FRect& Each : Taken) { if (Best.Meets(Each)) { Best.Y = Each.Bottom() + 10 + High <= Free.Bottom() ? Each.Bottom() + 10 : std::max(Free.Y, Each.Y - 10 - High); } } }
			Taken.push_back(Best);
			Pen.Shadow(Best, 20, 6, 0.55, 6);
			Pen.Box(Best, FInk{ 0x1E1813, 0.95 }, FInk{ Ink, P.bAsked ? 0.0 : 1.0 }, P.bOn && bSides ? 2.5 : 1.5, 6);
			if (P.bAsked)
			{
				FDraw& Line = Pen.Add(EDraw::Line, FRect{});
				Line.Points = { { Best.X, Best.Y }, { Best.Right(), Best.Y }, { Best.Right(), Best.Bottom() }, { Best.X, Best.Bottom() }, { Best.X, Best.Y } };
				Line.Edge = FInk{ Kit::AllyArrow, 1 }; Line.EdgeW = 1.8; Line.Dash = 7;
			}
			double Y = Best.Y + 9;
			Pen.Kicker(Best.X + 15, Y, P.Head, Ink);
			Y += 21;
			Pen.Text(Best.X + 15, Y, 33, P.Title, TitleFace, FInk{ Kit::Bright, 1 });
			Y += 33;
			if (bSides)
			{
				Y += 7;
				double X = Best.X + 15;
				auto Row = [&](const char* Word, const std::vector<std::string>& Who, uint32_t Side)
				{
					if (Who.empty()) { return; }
					Pen.Text(X, Y, 24, Word, Small, FInk{ Side, 1 });
					X += Pen.Wide(Word, Small) + 9;
					for (const std::string& Each : Who) { Pen.Flag(X, Y + 2, 34, Each); X += 43; }
					X += 12;
				};
				Row("For", P.For, Kit::Good);
				Row("Against", P.Against, Kit::Bad);
				Y += 24;
			}
			if (bFoes)
			{
				Y += 9;
				Pen.Flag(Best.X + 15, Y + 4, 34, P.Foe);
				Pen.Text(Best.X + 15 + 44, Y, 28, P.Foes, BodyBold, FInk{ Kit::Cream, 1 });
			}
			if (!P.Act.empty()) { Hits.push_back(FHit{ Best, P.Act, P.bOn ? std::string("This plan is on the table.") : "Puts this plan on the table.", true, 6 }); }
		}
	}

	const FHit* HitSaying(const FPicture& Picture, std::string_view Words)
	{
		if (Words.empty()) { return nullptr; }
		for (const FHit& Hit : Picture.Hits) { if (Hit.Act == Words) { return &Hit; } }
		for (const bool bAlone : { true, false })
		{
			for (const FDraw& Draw : Picture.Draws)
			{
				if (Draw.Kind != EDraw::Text || (bAlone ? Draw.Text != Words : Draw.Text.find(Words) == std::string::npos)) { continue; }
				const FPt Middle{ Draw.At.X + Draw.At.W / 2, Draw.At.Y + Draw.At.H / 2 };
				for (size_t Each = Picture.Hits.size(); Each-- > 0;) { if (Picture.Hits[Each].At.Has(Middle)) { return &Picture.Hits[Each]; } }
			}
		}
		return nullptr;
	}

	void LayTip(const std::string& Tip, const FPt& Pointer, double W, double H, const FMeasure& Measure, std::vector<FDraw>& Draws)
	{
		if (Tip.empty()) { return; }
		const FPen Pen{ Measure, Draws };
		const std::vector<std::string> Lines = Pen.Break(Tip, Small, 420);
		double Wide = 0;
		for (const std::string& Each : Lines) { Wide = std::max(Wide, Pen.Wide(Each, Small)); }
		const double Bw = Wide + 28, Bh = 24.0 * static_cast<double>(Lines.size()) + 18;
		FRect At{ Pointer.X + 18, Pointer.Y + 24, Bw, Bh };
		if (At.Right() > W - 10) { At.X = std::max(10.0, Pointer.X - 12 - Bw); }
		if (At.Bottom() > H - 10) { At.Y = std::max(10.0, Pointer.Y - 14 - Bh); }
		Pen.Shadow(At, 14, 4, 0.5, 4);
		Pen.Box(At, FInk{ 0x15100B, 0.98 }, FInk{ Kit::Edge, 1 }, 1, 4);
		double Y = At.Y + 8;
		for (const std::string& Each : Lines) { Pen.Text(At.X + 14, Y, 24, Each, Small, FInk{ Kit::Cream, 1 }); Y += 24; }
	}

	void LayNote(const std::string& Note, double W, double H, const FMeasure& Measure, std::vector<FDraw>& Draws)
	{
		if (Note.empty()) { return; }
		const FPen Pen{ Measure, Draws };
		const std::vector<std::string> Lines = Pen.Break(Note, Body, 760);
		double Wide = 0;
		for (const std::string& Each : Lines) { Wide = std::max(Wide, Pen.Wide(Each, Body)); }
		const double Bw = Wide + 48, Bh = 29.0 * static_cast<double>(Lines.size()) + 24;
		const FRect At{ (W - Bw) / 2, H * 0.12, Bw, Bh };
		Pen.Shadow(At, 26, 8, 0.6, 6);
		Pen.Box(At, FInk{ 0x1E1711, 0.98 }, FInk{ Kit::Brass, 1 }, 1.5, 6);
		double Y = At.Y + 12;
		for (const std::string& Each : Lines) { Pen.Text(At.X + (Bw - Pen.Wide(Each, Body)) / 2, Y, 29, Each, Body, FInk{ Kit::Bright, 1 }); Y += 29; }
	}
}
