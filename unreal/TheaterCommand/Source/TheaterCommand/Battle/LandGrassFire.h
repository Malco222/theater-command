#pragma once

#include "Battle/LandField.h"
#include "Battle/LandVeil.h"

#include <cstdint>
#include <functional>
#include <queue>
#include <vector>

/**
 * Ripe corn and dry grass that catch fire (release 2, the row "fieldfires"; Brian, 26 December 2026: "make it more
 * realistic, and dramatic battles"). The men who fought at Kursk, before Caen and in the desert wrote of burning fields: a
 * tank brews up in ripe wheat, the straw round her catches, and a ragged line of flame goes off with the wind, under a long
 * pale smoke that leans over the field, and leaves black ground behind.
 *
 * It is a look and nothing else: the rules know nothing of it, and it harms nobody. So it keeps out of everybody's way. It
 * does not catch within KeepMen metres of a man, standing or lying; where one runs up to it, it dies down before him; it
 * stops at a lane, a hedge, a hole and at whatever is green; and a battle has MostFires of them at the most, each no bigger
 * than CellsEach squares of ground. Nothing burns in rain, on snow or in a month when the corn is green.
 *
 * What it knows is a grid of squares of Side metres: when each caught. From a square that burns the fire goes on to the ones
 * round it, each at its own time: fast with the wind, slowly against it, and faster here than there by a field's own dice, so
 * that the line runs out in tongues. All of it is reckoned on the seconds of life the smoke runs on, and is the same for the
 * same battle. Plain C++, no engine: the game draws it (Battle/LandBattleWar.cpp) and so does the film maker in the cloud.
 *
 * It is drawn in two parts. The flames and the smoke are cards in LandVeil's paint, all of them one mesh and one draw. The
 * burnt ground is a thin skin laid on the ground in the ground's own paint, a patch of PatchSide metres at a time, and no corn
 * or grass stands on it (Bare).
 */
namespace LandGrassFire
{
	/** What there is to burn at a place. */
	enum class Growth : uint8_t { None, Grass, Corn };

	struct Settings
	{
		double Wide = 3000.0, Deep = 2000.0;                  // the field, metres
		double WindX = 2.6, WindY = 1.2;                      // metres a second of life
		uint32_t Seed = 1;
		std::function<Growth(double X, double Y)> Grows;
		std::function<double(double X, double Y)> Ground;     // the ground's height as it is drawn
		std::function<double(double X, double Y)> Top;        // with what older shell holes threw out lying on it; none: Ground
		std::function<LandField::Rgb8(double X, double Y)> Shown; // its colour as it is drawn
		std::function<bool(double X, double Y)> Dug;          // where it is cut by a shell hole; none: nowhere
	};

	/** What burns on this field: ripe standing corn and grass gone to straw, by the colour the field gives them (green corn
	 * in June does not burn), nothing where snow lies or bWet. G must outlive it. */
	std::function<Growth(double X, double Y)> GrowsOn(const LandField::Ground& G, bool bWet);

	struct Spot
	{
		double X = 0.0, Y = 0.0;
	};

	class Fires
	{
	public:
		static constexpr double Side = 2.0;
		static constexpr int MostFires = 5, FromShells = 3; // in a battle; of them, set by a shell and not by a burning vehicle
		static constexpr int CellsEach = 2200;              // some 8,800 square metres
		static constexpr double Apart = 70.0;               // metres from one to where the next may begin
		static constexpr double KeepMen = 5.0;              // metres
		static constexpr double Bares = 3.0;                // seconds after a square caught its corn is gone and it is black
		static constexpr int PatchCells = 16;
		static constexpr double PatchSide = PatchCells * Side;
		static constexpr int MostFlames = 200, MostBillows = 160, Feet = 3; // (drawn at once; the feet of its long smoke, each fire's)
		static constexpr int MostCards = MostFlames + MostBillows + MostFires * Feet * LandFront::Stretches;

		void Begin(const Settings& S);
		/** Its grid laid now, as the battle loads (some 10 bytes a square of the field), and not as the first of them is lit. */
		void Ready();
		/** Fire is set to a place. False: nothing burns there, another burns too near, or the battle has had its fires. */
		bool Light(double X, double Y, bool bByShell = false);
		/** A vehicle of this length burns here: her fire gets into the corn beside her, down the wind if it can. False: not
		 * now (a man may lie there, or she stands on bare ground); ask again while she burns. */
		bool FromWreck(double X, double Y, double Long);
		/** So many battle seconds after a vehicle began to burn, by her number. */
		static double WreckAfter(int Vehicle);
		static constexpr double WreckTries = 60.0; // battle seconds after which nobody asks for her any more
		/** A shell burst here: about one in seventy of the big ones that fall in dry corn sets it on fire, and one in five
		 * phosphorus rounds. The same shell always the same. */
		bool FromShell(double X, double Y, double CalibreMm, bool bPhosphorus);
		/** Where everybody is now: a few times a second. */
		void Keep(const std::vector<Spot>& Men);
		/** Seconds of life go by. */
		void Step(double Seconds);

		int Lit() const { return static_cast<int>(All.size()); }
		Spot LitAt(int N) const { return { All[static_cast<size_t>(N)].X, All[static_cast<size_t>(N)].Y }; }
		/** Something of it burns or smokes. */
		bool Alive() const;
		/** Nothing stands here any more. */
		bool Bare(double X, double Y) const;
		/** The middles of the squares of BaredSide metres whose growth went since the last call. */
		static constexpr double BaredSide = 8.0;
		std::vector<Spot> TakeBared();

		/** The ground's colour there now, Own where nothing burnt: what a hole dug or a track pressed there later shows. */
		LandField::Rgb8 Inked(double X, double Y, const LandField::Rgb8& Own) const;

		/** The burnt ground: a mesh a patch. */
		int Patches() const { return static_cast<int>(Skins.size()); }
		const LandField::Mesh& Skin(int Patch) const { return Skins[static_cast<size_t>(Patch)].Laid; }
		/** Lays again up to Most patches whose ground changed, each in its turn, and says which. A patch asks the field for some
		 * twelve hundred heights and colours before its first laying: that is spread over calls, Rows of its rows in each (also
		 * with Most 0). */
		std::vector<int> TakeChanged(int Most = 1, int Rows = 8);
		/** A hole was dug here: the skin round it is cut open for it. */
		void Struck(double X, double Y, double Out);

		/** The flames and the smoke, the farthest first. */
		void Cards(const LandVeil::View& V, std::vector<LandVeil::Card>& Out) const;
		/** The feet of its smoke now, and how strongly each smokes (0 to 1). */
		struct Foot
		{
			double X = 0.0, Y = 0.0, Wide = 6.0, Strong = 0.0;
			/** How much burns there at this moment (0 to 1): its smoke stands on for a while after the flames. */
			double Flames = 0.0;
			bool bSet = false;
		};
		void Smokes(std::vector<Foot>& Out) const;

		/** For the checks: when a square caught (under 0: it has not), and how high its flame stands now (0 to 1). */
		double CaughtAt(double X, double Y) const;
		double HeatAt(double X, double Y) const;
		int Burning() const { return static_cast<int>(Hot.size()); }
		int Burnt() const { return BurntCells; }
		double Clock() const { return Now; }

	private:
		struct Fire
		{
			double X = 0.0, Y = 0.0, Born = 0.0;
			double X0 = 0.0, Y0 = 0.0, X1 = 0.0, Y1 = 0.0; // what it covers
			int Cells = 0, Live = 0;                       // its squares, and those in flames
			Foot At[Feet];
		};
		struct Next
		{
			double At = 0.0;
			int Cell = 0;
			uint8_t Of = 0, Tries = 0;
			bool operator>(const Next& B) const { return At != B.At ? At > B.At : Cell != B.Cell ? Cell > B.Cell : Of > B.Of; }
		};
		struct Flame
		{
			int Cell = 0;
			uint8_t Of = 0;
			bool bBared = false;
			float Stands = 1.0f; // dies down before a man who comes near
			float Z = 0.0f;      // the ground at its foot
		};
		/** A billow of smoke, from where it left the flames: every square gives off a few. */
		struct Billow
		{
			double X = 0.0, Y = 0.0, Z = 0.0, Born = 0.0;
			float Strong = 0.0f;
			int Own = 0;                        // its number: no two alike
		};
		struct SkinOf
		{
			int I = 0, J = 0, Rows = 0;
			bool bChanged = false;
			std::vector<float> High;            // a metre apart, one more on every side
			std::vector<LandField::Rgb8> Own;
			std::vector<float> Ragged, Black;   // each point's own dice for its edge, and how black it is laid
			std::vector<int> Point;             // its number in Laid, -1 none yet: a point keeps its number, so what is known of its paint stays known
			LandField::Mesh Laid;
		};

		Settings Set;
		int NX = 0, NY = 0;
		double Now = 0.0, WindOf = 0.0, Wx = 1.0, Wy = 0.0;
		std::vector<float> At;          // when each square caught; under 0 not
		std::vector<uint8_t> Grown;     // what grows there (255 not asked yet)
		std::vector<uint8_t> Gone;      // 1: burnt off
		std::vector<uint32_t> Kept;     // the turn a man stood near it last
		uint32_t KeepTurn = 1;
		std::vector<Fire> All;
		int ByShells = 0, BurntCells = 0;
		std::priority_queue<Next, std::vector<Next>, std::greater<Next>> Due;
		std::vector<Flame> Hot;
		std::vector<Billow> Rolls;
		std::vector<SkinOf> Skins;
		std::vector<int> SkinAt;        // each patch of the field's place in Skins, -1 none
		size_t SkinNext = 0;            // the one TakeChanged looks at first: each has its turn
		std::vector<Spot> Bared, Folk;
		std::vector<uint8_t> BaredNow;  // each square of BaredSide told of already

		int CellOf(double X, double Y) const;
		Growth GrowsIn(int Cell);
		double Dice(int Cell, uint32_t Of) const;
		double LastsOf(int Cell) const;
		double HeatOf(const Flame& F) const;
		Spot FootOf(int Cell) const;
		void Catch(int Cell, uint8_t Of);
		void Bareness(int Cell);
		void Feed(double Seconds);
		int SkinFor(int I, int J);
		double BlackAt(double X, double Y, double Ragged) const;
		static double RaggedAt(double X, double Y);
		static LandField::Rgb8 InkOf(double X, double Y, double Is, const LandField::Rgb8& Own);
		void LaySkin(SkinOf& S) const;
	};
}
