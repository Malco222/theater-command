#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

/**
 * The admiral's screen as a list (release 2, the row "seacommand"; Battle/SEA-LIVE.md): every plate, line, mark and word
 * of a live sea battle's screen, with its place, colour and size, and every place he can click. The desk
 * (Battle/SeaAdmiral) lays it out each frame; Slate draws it in the game (Battle/SeaAdmiralScreen) and a cloud tool draws
 * the very same list as a picture (Tools/sea_admiral), so what is looked at in the cloud is what he sees.
 *
 * Like a scene painter's cut list: the painter cuts nothing himself and never asks what the play is about.
 *
 * Plain C++, no engine. All places are screen units (Slate's local units: the window's pixels over its DPI scale), from
 * the top left. Colours are as they read on the screen (sRGB), never linear.
 */
namespace SeaAdmiral
{
	/** A colour as it is seen, RRGGBB, and how much of it (0 to 1). */
	struct Ink
	{
		uint32_t Rgb = 0xFFFFFF;
		float A = 1.0f;
		Ink At(double Share) const { return Ink{ Rgb, static_cast<float>(A * Share) }; }
	};

	/** What the screen draws. */
	enum class Shape : uint8_t
	{
		/** A filled box: X, Y, W, H. */
		Box,
		/** A filled box with round corners (Radius) and, where Thick is over 0, an edge in Edge. */
		Round,
		/** A stroke through Count points from Sheet::Points[First], Thick wide. */
		Line,
		/** A filled triangle: three points from Sheet::Points[First]. */
		Triangle,
		/** His flag (Picture 0) or the enemy's (Picture 1) in X, Y, W, H; Word is the country's word, drawn where there is no cloth. */
		Flag,
		/** Words[Word] at X, Y (the upper left of the line), Size in Slate's points, bBold. W is the room it takes. */
		Words
	};

	struct Item
	{
		Shape What = Shape::Box;
		/** Drawn in the order of the list; Layer groups what may be drawn together (0 to 40, never falling along the list). */
		uint8_t Layer = 0;
		uint8_t Size = 12;
		bool bBold = false;
		uint8_t Picture = 0;
		float X = 0.0f, Y = 0.0f, W = 0.0f, H = 0.0f;
		float Radius = 0.0f, Thick = 0.0f;
		Ink Fill, Edge;
		int32_t First = 0, Count = 0;
		int32_t Word = -1;
	};

	struct Point
	{
		float X = 0.0f, Y = 0.0f;
	};

	/** A place he can click, and the button's name a click on it presses ("pause", "pick:3", "speed:2": Desk::Press). */
	struct Spot
	{
		float X = 0.0f, Y = 0.0f, W = 0.0f, H = 0.0f;
		int32_t Name = -1;
		/** Drawn but not to be pressed now (its hover still says why). */
		bool bOff = false;
	};

	/** How wide a line of words is, in screen units: the words, Slate's points, bold. The screen gives Slate's own measure;
	 * the cloud its font's; none, a close reckoning of Roboto's own widths. */
	using Measure = std::function<double(const std::string& Words, int Points, bool bBold)>;

	/**
	 * Every line of words the screen has said, once each, by number: a line is turned into the engine's own string once
	 * and measured once, however many frames it stands. Forgotten all together when there are Most of them. Turn
	 * is a number no other book, and no forgetting, ever had: a screen that keeps strings by number drops them when it changes.
	 */
	class WordBook
	{
	public:
		static constexpr size_t Most = 3000;
		int Of(std::string_view Line);
		const std::string& Text(int Word) const;
		size_t Size() const { return Lines.size(); }
		int Turn() const { return Turned; }
		double Wide(int Word, int Points, bool bBold);
		void SetMeasure(Measure How);
		void Forget();

	private:
		struct Entry
		{
			std::string Text;
			/** Widths already measured: points (bold: points + 100) and the width. */
			std::vector<std::pair<int, float>> Wide;
		};
		std::vector<Entry> Lines;
		std::unordered_map<std::string, int> Index;
		/** (kept between askings: no new string for a line already in the book) */
		std::string Asked;
		Measure How;
		static int NextTurn();
		int Turned = NextTurn();
	};

	/** Roboto's own widths, near enough to lay out by where nothing measures (never narrower than it by more than a hair). */
	double ReckonedWide(const std::string& Words, int Points, bool bBold);

	/** One frame of the screen. */
	struct Sheet
	{
		double Wide = 0.0, High = 0.0;
		std::vector<Item> Items;
		std::vector<Point> Points;
		std::vector<Spot> Spots;
		/** The words by number; kept by the desk between frames. */
		WordBook* Book = nullptr;
		/** The pointer's form: 0 the arrow, 1 a hand over a button or a ship of his, 2 the cross over an enemy to engage,
		 * 3 none: the desk has stepped aside while he watches (Desk::StepsAside). */
		int Pointer = 0;
		void Clear();
		const std::string& WordOf(const Item& I) const { return Book->Text(I.Word); }
	};
}
