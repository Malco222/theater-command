#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

/**
 * (Release 2, row warmeeting: war meetings and messages to allies. Brian, 25 December 2026: "host a meeting with your
 * allies", "debate how you want to attack and fight and who will do what". The four drawings he approved:
 * /allied-meetings/1 to 4 in the project's folder.)
 *
 * How the war table looks, as plain data: the answer of the rules' TC.warTable(press) (Rules/war-table.ts) read from its
 * JSON, and laid out as a list of draws (boxes, words, flags, arrows) and of places to press. Everything stands in the
 * table's own units, 1920 of them across the screen or more. This file has no engine in it: std only, no exceptions, so
 * Tools/war_table/run.sh builds it with g++, checks it and draws the pictures of it without Unreal. WarTable.cpp paints
 * the same list in Slate. Text is UTF-8.
 */
namespace WarTableLook
{
	// ---- What the rules say ------------------------------------------------------------------------------------------

	struct FBtn { std::string Label, Act, Tip; bool bOk = true, bOn = false; int Up = 0; };
	struct FCard { std::string Nat, Name, Quote, Wants, Fears, Record, Stance, Turn, Act; int Kept = 0, Broken = 0; bool bOn = false; };
	struct FPlan { int From = -1, Region = -1; std::string Nat, Head, Title, Act, Foe, Foes; std::vector<std::string> For, Against; bool bOn = false, bMine = false, bAsked = false, bHold = false; };
	struct FCase { std::string Id, Text, Why, Moves, Act; int Force = 0; };
	struct FColumn { std::string Nat, Name, Act, GivesHead, GetsHead, Says, Badge, Tone; bool bMe = false, bOn = false; std::vector<FBtn> Jobs; std::vector<std::string> Gives, Gets; int Costs = 0, Gains = 0; double Tilt = 0; };
	struct FTrust { std::string Nat, Name, Badge, Tone, Why; std::vector<FBtn> Chips; };
	struct FSheetRow { std::string Nat, Name, Text; };
	struct FFlagWord { std::string Nat, Word; };
	struct FLetter { int Id = 0; std::string Nat, Name, Text; std::vector<FBtn> Buttons; };
	struct FPromise { int Id = 0; std::string Nat, Head, Badge, Tone, Text, Why; bool bMine = false; std::vector<FBtn> Buttons; };
	struct FWire { std::string From, When, Text; };

	// (Release 2, row goodname: WHERE YOU STAND, Rules/war-name.ts. Brian, 26 December 2026: "how your actions impact how
	// other nations see you as a friend, enemy, or neutral country", "feel like you're a part of an alliance if you want to
	// be, or go it alone".)
	/** One country on the ladder: how it sees the player from -100 to 100, and whether that warmed (1) or cooled (-1) lately. */
	struct FNameRow { std::string Nat, Name, Regard, Tag, Act; int V = 0, Moved = 0; bool bOn = false; };
	struct FNameWhy { std::string Text; int V = 0; };
	/** One thing he did that countries still remember: how much of it is left (1 fresh, 0 forgotten). */
	struct FNameDeed { std::string When, Text, Fades; bool bGood = false; double Left = 0; };
	struct FNameBar { std::string Nat, Name; double Army = 0, Work = 0; bool bMe = false; };
	struct FNamePage
	{
		std::string Lead, RowsHead;
		int Friends = 0, Neutrals = 0, Enemies = 0;
		std::vector<FBtn> Tabs;
		std::vector<FNameRow> Rows;
		/** The country picked: why it sees him so, and what that changes. */
		bool bPick = false;
		std::string PickNat, PickName, PickRegard, PickBadge, PickTone, MeansHead;
		int PickV = 0;
		std::vector<FNameWhy> Why;
		std::vector<std::string> Means;
		/** What he did, the newest first. */
		std::string RecordHead;
		std::vector<FNameDeed> Record;
		/** Under the chip "What you did": every deed still remembered, in the ladder's place. Empty under the other chips. */
		std::vector<FNameDeed> All;
		/** His part of his alliance's war: each member's share of its army and of its fighting. */
		bool bPart = false;
		std::string PartHead, PartText, PartBadge, PartTone, PartNote;
		std::vector<FNameBar> Bars;
		/** His place among the alliances; and the question asked before a step that cannot be taken back. */
		std::string PlaceHead, PlaceText;
		std::vector<FBtn> PlaceButtons;
		bool bAsk = false;
		std::string AskTitle;
		std::vector<std::string> AskLines;
		FBtn AskYes, AskNo;
	};

	struct FView
	{
		/** "" closed; "call" (before the meeting), "meeting", "word" (a message), "book" (letters and promises), "name" (where he stands). */
		std::string Open;
		std::string Note, Kicker, Title, CaseHead, CaseNote, SweetHead, SweetNote, PayNote, SheetHead, Foot, WhereHead, WhereNote, Badge, Tone, BadgeWhy;
		bool bDirty = false;
		int Look = -1, Step = 0;
		std::vector<FBtn> Steps, When, Sweet, Pay, Side, Allies, Asks, Where, Much;
		FBtn Leave, Main;
		bool bMain = false, bWire = false;
		FWire Wire;
		std::vector<FCard> Cards;
		std::vector<FPlan> Plans;
		std::vector<FCase> Cases;
		std::vector<FColumn> Columns;
		std::vector<FSheetRow> Sheet;
		std::vector<FFlagWord> Flags;
		std::vector<FTrust> Trust;
		std::vector<FLetter> Letters;
		std::vector<FPromise> Promises;
		bool bName = false;
		FNamePage Name;
		bool IsOpen() const { return !Open.empty(); }
	};

	/** Reads the rules' answer. False, with the reason, where it is not that; what is missing keeps its plain value. */
	bool ReadView(std::string_view Json, FView& Out, std::string* Error = nullptr);

	// ---- What is drawn -----------------------------------------------------------------------------------------------

	struct FPt { double X = 0, Y = 0; };
	struct FRect
	{
		double X = 0, Y = 0, W = 0, H = 0;
		double Right() const { return X + W; }
		double Bottom() const { return Y + H; }
		bool Has(const FPt& P) const { return P.X >= X && P.X < X + W && P.Y >= Y && P.Y < Y + H; }
		bool Meets(const FRect& R) const { return X < R.X + R.W && R.X < X + W && Y < R.Y + R.H && R.Y < Y + H; }
	};
	/** A colour: 0xRRGGBB as the screen shows it, and how solid it is. */
	struct FInk { uint32_t Rgb = 0; double A = 1; };

	enum class EFace : uint8_t { Serif, SerifBold, SerifItalic, Typed, TypedBold };
	struct FFace { EFace Face = EFace::Serif; double Size = 21; /** Thousandths of the size between letters. */ int Spacing = 0; };

	enum class EDraw : uint8_t
	{
		Box,   // At, Fill, Edge and EdgeW, Radius
		Fade,  // At, from Fill (top or left) to Edge (bottom or right), Radius
		Glow,  // At: Fill in the middle's clear hole fading out to Edge at the rim (the lamp over the map)
		Text,  // Text in Font, its line's box at At, in Fill
		Flag,  // the flag of Key in At; Radius above 0: only a band of it, as wide as At asks, from that share of its height down
		Shape, // Tris (three points each) in Fill, and Points as its outline in Edge, EdgeW wide
		Line   // Points in Edge, EdgeW wide; Dash above 0 breaks it
	};
	struct FDraw
	{
		EDraw Kind = EDraw::Box;
		FRect At;
		FInk Fill, Edge;
		double EdgeW = 0, Radius = 0, Dash = 0;
		bool bAcross = false;
		std::string Text, Key;
		FFace Font;
		std::vector<FPt> Tris, Points;
		/** Turned this many degrees clockwise about Mid (the typed sheet and the telegram lie a little askew). */
		double Turn = 0;
		FPt Mid;
	};
	/** A place to press: what it does, what it says, whether it does anything now. */
	struct FHit { FRect At; std::string Act, Tip; bool bOk = true; double Radius = 6; };

	struct FPicture
	{
		/** The shade over the map, under the marks on it; then what stands over both. */
		std::vector<FDraw> Under, Draws;
		std::vector<FHit> Hits;
		/** What is covered: a press here never reaches the map. */
		std::vector<FRect> Solid;
		/** The part of the map left free for the marks. */
		FRect Free;
		/** Cards that did not fit below (a list is rolled by the wheel), and how many were rolled past. */
		int Below = 0, Rolled = 0;
		void Clear() { Under.clear(); Draws.clear(); Hits.clear(); Solid.clear(); Free = FRect(); Below = Rolled = 0; }
	};

	/** The size of a line of words in a face, in the table's units. */
	using FMeasure = std::function<FPt(std::string_view, const FFace&)>;

	/** Lays the panels for a screen W by H units. Rolled: cards of a long list rolled past. */
	void LayPanels(const FView& View, double W, double H, int Rolled, const FMeasure& Measure, FPicture& Out);

	/** Where a plan stands on the screen now: its place, where its arrow starts, and whether each could be told. */
	struct FMark { FPt At, From; bool bAt = false, bFrom = false; };
	/** Lays the arrows and their plates over the map (every frame: the map moves under them). Marks are the plans' in order. */
	void LayMarks(const FView& View, const std::vector<FMark>& Marks, const FPicture& Panels, const FMeasure& Measure, std::vector<FDraw>& Draws, std::vector<FHit>& Hits);

	/** Lays the words of a place to press beside the pointer, inside the screen. */
	void LayTip(const std::string& Tip, const FPt& Pointer, double W, double H, const FMeasure& Measure, std::vector<FDraw>& Draws);
	/** Lays a line that came of a press, for the moment it stands. */
	void LayNote(const std::string& Note, double W, double H, const FMeasure& Measure, std::vector<FDraw>& Draws);

	/**
	 * The place to press that carries these words ("CALL THE MEETING"), the words alone before words that hold them, in
	 * the order they are read; or the one that does this act ("table:who:BEL"). Null where there is none. (A step file's press.)
	 */
	const FHit* HitSaying(const FPicture& Picture, std::string_view Words);

	// ---- For whoever paints it ---------------------------------------------------------------------------------------

	/** A corner of a triangle, and how solid the ink is there. */
	struct FVert { FPt At; double A = 1; };
	/** A line's triangles, three corners each: its joints mitred, its edges fading out over Soft units, broken where Dash is above 0. */
	void MeshLine(const std::vector<FPt>& Points, double Width, double Dash, double Soft, std::vector<FVert>& Out);
	/** The Glow's triangles: how far each corner is on the way from the clear middle (0) to the rim's ink (1), in A. */
	void MeshGlow(const FRect& At, std::vector<FVert>& Out);
	/**
	 * The layer of each draw of a list, so that those that never touch share one (the engine draws a layer's words and
	 * plain boxes together) and each still lies over all it was drawn after. A shape has its rim on the layer above it.
	 * Gives how many layers there are.
	 */
	int LayersOf(const std::vector<FDraw>& Draws, std::vector<int>& Out);

	/** The units across and down for a window of so many pixels, and its pixels a unit. */
	void UnitsOf(double PixelsWide, double PixelsHigh, double& W, double& H, double& PerUnit);
}
