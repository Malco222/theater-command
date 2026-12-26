#pragma once

#include "Battle/ShipPaintCore.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

/**
 * The finer ships (22 December 2026): what a ship of the sea battle is drawn with under -TheaterSeaFineShips=1, in plain
 * C++ with no engine, so that the cloud test (Tools/ship_fine/fine_core_test.cpp) holds every file of them.
 *
 * Tools/ship_fine_in.py packs the battle modeller's models into Content/Models/Ships/Fine: <Name>.json (her paints, her
 * sockets, her turrets) and a mesh a form, <Name>.near.shp (a battleship's 200,000 to 260,000 triangles: her rails,
 * ladders, boats and light guns), <Name>.mid.shp (some 34,000, what the older models have at their nearest) and
 * <Name>.far.shp (some 8,000). Read unpacks one; Choose says which form each ship is shown in, by how long she stands in
 * the picture; NameOf says which file a ship is drawn with; PaintAll paints a mesh's points as the older models' reader
 * paints them (Battle/ShipPaintCore), so a fine ship and an older one carry the same paint, rust, salt and soot.
 */
namespace ShipFineCore
{
	enum class Form : uint8_t { Near = 0, Mid = 1, Far = 2 };
	inline constexpr int Forms = 3;
	/** "near", "mid", "far": in the file's name. */
	const char* NameOf(Form Which);

	/** A run of a mesh's triangles that is drawn on its own: her hull (group 0), a turret's house (1 + 2K) or its guns (2 + 2K). */
	struct Range
	{
		uint32_t FirstIndex = 0, Indices = 0;
		uint32_t LeastPoint = 0, MostPoint = 0; // the points its triangles use, first and last (both in)
	};

	/** One form of a ship, unpacked: the game's own frame (her bow toward -X, her right hand at -Y, up +Z), metres. */
	struct Mesh
	{
		uint32_t Points = 0, Triangles = 0;
		std::vector<float> At;       // three a point
		std::vector<int8_t> Facing;  // three a point, 127ths
		std::vector<uint8_t> Paint, Wear, Soot, Salt, Shade; // one a point; Shade in 255ths
		std::vector<uint32_t> Index; // three a triangle
		std::vector<Range> Groups;   // her hull first, then each turret's house and its guns
		float Least[3] = { 0.0f, 0.0f, 0.0f }, Most[3] = { 0.0f, 0.0f, 0.0f }; // her box

		/** The triangles of groups First to Last (both in), which lie one after another. An empty range where there are none. */
		Range Between(int First, int Last) const;
	};

	/** The bytes of a packed file: its four letters, how long it is unpacked, and where its zlib stream begins (0: not one). */
	size_t PackedHead(const uint8_t* File, size_t Bytes, uint32_t& OutUnpacked);
	/** Unpacks what zlib gave. False, and Out left empty, for anything that does not add up (a length, a corner past the
	 * points, a group out of its order): never a read past the end. */
	bool Read(const uint8_t* Raw, size_t Bytes, Mesh& Out);

	/** Leaves out every triangle on the points of Runs (each a first point and how many, in order and apart): the still figures
	 * of a ship whose living crew is drawn (Battle/ShipCrew). Her points stay as they were. How many triangles went. */
	uint32_t LeaveOut(Mesh& Of, const std::vector<std::pair<uint32_t, uint32_t>>& Runs);

	/** Puts the triangles on the points of each of Pieces (runs of them, as LeaveOut's: a light gun's mounting, its guns;
	 * Battle/ShipGunMounts) last among her hull's, piece after piece, and changes nothing else: her hull is drawn whole as
	 * before, and any piece on its own. The run of each, as many as Pieces; an empty one where no triangle of hers is on it. */
	std::vector<Range> SetApart(Mesh& Of, const std::vector<std::vector<std::pair<uint32_t, uint32_t>>>& Pieces);
	/** Her hull without the pieces of Apart (SetApart's) whose places in it Out names: the runs that are left of it, in order. */
	std::vector<Range> Without(const Range& Hull, const std::vector<Range>& Apart, const std::vector<int>& Out);

	/**
	 * Her corners' shade kept in the corners. The files give a shade a point (how much sky it sees), and a triangle carries it
	 * from point to point: the rim of a porthole in the middle of a bare plate is dark, the next point of that plate stands
	 * metres off, and the dark runs all the way there, a smudge in the shape of a star. So a point that is darker than the
	 * points far off on its own flat plate keeps its dark only for the hand's breadths that a corner's shade is wide
	 * (ShadeReach): the longer the way to them, the less of it is left. Where a whole edge is dark (a wall's foot, the plate
	 * under a platform) the points far off along it are dark too, and it stays. The shade only, never lower than the file's.
	 * How many points were lifted. 6 to 18 ms for a near form: for the thread that reads her.
	 */
	inline constexpr double ShadeReach = 0.35, ShadeFar = 0.6, ShadeLeast = 0.06; // (metres, metres, and a share of the light)
	uint32_t EvenShade(Mesh& Of);

	/**
	 * Her triangles' corners as the engine wants them, three a triangle, into Into (as many as Index has). The files' run the
	 * other way round (their cross points out along the facing; FMiniatureMesh::Face turns the older models' for the same
	 * reason): drawn as they lie, each plate shows from inside alone, and what is seen of a ship is the far side's lining,
	 * black, and the bulkheads of the place she breaks at, a box through her middle (the MacBook Air, off Samar, 23 December
	 * 2026). Whatever hands her triangles to the engine takes them from here, never from Index: the test looks for that.
	 */
	template <typename TCorner>
	void Turned(const Mesh& Of, TCorner* Into)
	{
		for (size_t K = 0; K + 2 < Of.Index.size(); K += 3)
		{
			Into[K] = static_cast<TCorner>(Of.Index[K]);
			Into[K + 1] = static_cast<TCorner>(Of.Index[K + 2]);
			Into[K + 2] = static_cast<TCorner>(Of.Index[K + 1]);
		}
	}

	/** Her paints as her .json gives them, by its own paint numbers. */
	struct Paints
	{
		std::vector<ShipPaintCore::Linear> Colours; // linear, as the engine reads the file's hex colours
		std::vector<bool> Metal, Coat, Planks;
		ShipPaintCore::Palette Palette;
		/** Which paints are steel, which painted steel that rusts and salts, and which a wooden deck's planks, by their names
		 * (the same lists as Campaign/CampaignMiniatures.cpp's ReadModelFile: the test holds the two together). */
		void Names(const std::vector<std::string>& PaintNames);
		/**
		 * Her decks as the air battles' lens can show them (AIR-SCENE.md item 208). That lens is set for dark aircraft on a
		 * bright sky, and a wooden deck in full sun, as pale as a file has it for the sea battles' softer light, lies past where
		 * its film goes flat: cream from bow to stern, no line on it, and the red on it salmon. The deck's wood ("planks" and
		 * "flight") is brought down to weathered wood, dark enough for its lines to show, a little nearer grey; a deck already
		 * dark, a blue one, stays as it is. The red, the white and the line paint give half their light back. All of it stays
		 * clean paint: no dirt, no grain, no two points of one paint apart. Names: PaintNames, as Names was given them.
		 */
		void ForTheAir(const std::vector<std::string>& PaintNames);
	};

	/** One point's coat: its colour (linear) and its finish (the material's metal, 128 less half its wear on steel; 255 not metal). */
	struct Coat
	{
		ShipPaintCore::Linear Colour;
		uint8_t Finish = 255;
	};
	/** Every point of a mesh painted, as the older models' reader paints them (FMiniatureMesh::Sculpted's ship branch). */
	void PaintAll(const Mesh& Of, const Paints& With, const ShipPaintCore::Options& Options, std::vector<Coat>& Out);

	// ---- Which file a ship is drawn with.

	/**
	 * The finer model for a ship of Class ("bb", "ca", "dd", "cv", "ss", "mv", and their kin) and Nation ("USA", "GER",
	 * "JPN" or "JAP", "GBR" or "UK", "FRA", "ITA"; a dominion's are Britain's, NavyKin.h), by the ship's own number: a named class of ship where the navy has one
	 * (an American battleship an Iowa, a Japanese one a Yamato), else her navy's, else the class's. Ships of one piece (Id
	 * / 64) are of one class, as a division steams; a Japanese carrier division is told apart ship by ship. Has says
	 * whether the game has a file. Empty: none, and she is drawn with the older model. OldName is the older model's
	 * file for her ("Submarine_GER", "Freighter"), which a boat and a merchant keep, since the convoy looks and the
	 * gun crews' places are measured off it; only the plain "Submarine" gives way to her navy's own ("Submarine_UK"),
	 * for those five stand on the plain boat's hull with every measured place where it was (tools/battle-models/navysubs.py).
	 */
	std::string NameFor(const std::string& Class, const std::string& Nation, int Id, const std::string& OldName, const std::function<bool(const std::string&)>& Has);
	/**
	 * The same for a ship with a name of her own (Name, "West Virginia"; the air battles over Oahu and Midway), Long and Beam
	 * metres as she was: the model of that very ship, else the first of her kind within a hand of her own size (FitsHer), so
	 * that Tennessee is drawn as an old battleship and never as an Iowa. Empty: none, and she keeps the older model, which is
	 * stretched to her. SizeOf gives a file's length and beam, 0 where it does not read.
	 */
	std::string NameForNamed(const std::string& Name, const std::string& Class, const std::string& Nation, int Id, const std::string& OldName, double Long, double Beam,
		const std::function<bool(const std::string&)>& Has, const std::function<std::pair<double, double>(const std::string&)>& SizeOf);
	/** Whether a model that long and wide may stand for a ship this long and wide without a stretch. */
	bool FitsHer(double Long, double Beam, double ModelLong, double ModelBeam);

	// ---- Which form she is shown in.

	struct Limits
	{
		/** How long she stands in the picture (pixels, stem to stern) to be shown near, and to stay so; mid, and to stay so. */
		double NearFrom = 600.0, NearKeep = 480.0;
		double MidFrom = 170.0, MidKeep = 135.0;
		/** Her near mesh is fetched (on a thread of its own) from this length on, before it is wanted. */
		double NearFetch = 380.0;
		/** The most ships shown near at once: the longest in the picture, one already near kept ahead of another as long. */
		int NearMost = 2;
	};
	struct Seen
	{
		int Key = 0;
		double Pixels = 0.0;
		Form Now = Form::Far;
		bool bNearReady = false; // her near mesh is in hand
		Form Want = Form::Far;   // Choose's answer
		bool bFetch = false;     // her near mesh should be fetched
	};
	void Choose(std::vector<Seen>& Ships, const Limits& By);
	/** How long a ship of Long metres stands in a picture Wide pixels across whose lens takes in Lens degrees, Away metres off. */
	double PixelsLong(double Long, double Away, double Wide, double Lens);
}
