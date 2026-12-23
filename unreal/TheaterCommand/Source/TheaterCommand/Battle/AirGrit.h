#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/**
 * Aircraft that look flown (release 2; the Battle rules card's row flyPlaneGrit, AIR-SCENE.md item 124). Brian, 23
 * December 2026: "i want it to ne gritty and realistic", "remember i want it to be gritty and dark not pristine unless
 * they are hit". On his Mac the evening before, the new B-17 flew dark and dirty and the P-51 beside her chalk white and
 * clean: every other aircraft is painted from its file a point at a time (Campaign/CampaignMiniatures.cpp), one flat
 * colour a paint, and the stains its file carries ("soot", a number a point) are laid so faintly that they do not show
 * (a fighter's are on one point in twelve and under 5 of 100 at most of those: a fiftieth of the way to the soot's
 * colour).
 *
 * This works out, from a shape's own points and nothing else, what a season of flying leaves on it, three numbers a
 * point (Mark), and the miniatures lay them on the point's finished paint as they lay its baked shade:
 * - Soot: the file's own stains brought up to where they are seen. They are the modeller's, and lie where the real ones
 *   lay: back along the fuselage from the exhausts, under the belly behind the engine, behind the guns, along the hinge
 *   lines. A faint stain is brought up most (the file's 2 of 100 becomes about a fifth of the way to soot at a streak's
 *   heart), a strong one little, and each is laid in streaks fore and aft, as the air carries smoke and oil back; rivets
 *   and seams take the stain of the skin they lie on, so that none stands clean in a streak.
 * - Dirt: a film of grime in streaks that run fore and aft as the air and the rain draw them, a third of the way to the
 *   grime's colour on the average and from an eighth to a half; more on what faces the ground, in the corners (where
 *   the file's baked shade is deep), where crews walk (where the file says the paint is worn), in the seams and round
 *   the rivets. (The new B-17's lesson of 23 December, on the Mac: grime laid evenly only read as a darker aircraft.)
 * - Kept: the light the paint keeps: a little less everywhere, and panel by panel up to a fifth apart, as skin from
 *   different sheets and of different ages is.
 * Never touched: glass, the men, lamps, tyres, blades and their blur, the engines seen through the cowling, torn metal,
 * the cockpit's inside. Her markings take the dirt of the skin under them (Under) and are dulled with her (Dull), so
 * that none reads as a sticker; and dirt is matt, so a dirtied point of a glossy or bare metal skin loses that much of
 * its shine (ShineKept): a silver fighter comes out dull, streaked metal, not flat grey.
 *
 * Each aircraft her own share of it (Brian, 23 December 2026, the day the row went into his game: "dont have all the
 * planes the same levels of dirty. i dont want them all to look exactly the same"). One painted shape a type gave every
 * Mustang of a squadron the same streaks at the same strength, to the point. A law now carries which share an aircraft
 * flies with, Own (OwnOf of her number in the battle): OwnMany of them, each with how strongly the stains, the film,
 * the seams' dirt and the tone are laid on her (Shares) and each with streaks, patches, blots and panels that lie in
 * places of their own. Share 0 is the type's dirt exactly as it was built before, to the byte.
 *
 * The first shares went from a machine not long from the depot to one a season overdue for a wash, and beside the new
 * B-17s' own dozen kinds of wear that was too much (Brian, the same day: "the bombers look to dirty and mismatched
 * now"). So a squadron is one paint. Share 0, the type as it was built, is its most worn and none is dirtier; the
 * others carry a little less exhaust soot, a slightly thinner film, and their dirt in other places, and the freshest
 * keeps about a fifteenth more of her coat's light than the most worn where the first set gave her twice as much. So
 * that the small steps are the shares' and not chance's, a share is evened (Lay): what her stains, her film and her
 * panels' tone come to over her coat is brought to share 0's, then laid by her share's strengths. None is clean: he
 * asked for gritty and dark, never pristine.
 *
 * Nothing is random from one run to the next and nothing depends on who flies her: an aircraft's number gives her
 * share, and two with the same share carry the same dirt, as two carry the same shape. With the row off nothing here
 * runs and every point is today's to the byte; a law of noughts gives marks that change nothing. No model file is
 * changed. Known and left: the nose art and the tally are meshes of their own and stay clean; the panels are the
 * dirt's own (bricks PanelLong by PanelWide), not the model's panel lines.
 *
 * Plain C++, so that the cloud test (Tools/air_show/air_grit_test.cpp) and the pictures read exactly what the game
 * lays. Metres in the files' own axes: x forward, y to the right, z up.
 */
namespace AirGrit
{
	/** What a paint is to the dirt, by the name its file gives it (the plain build's eighteen where a file names none):
	 * the coat (skin of any colour, the spinner, the canopy's frame), a seam or a panel line, a rivet, a fitting (steel,
	 * a leg, a bomb, a gun), or nothing it settles on. A name not known is Never. */
	enum class Role : uint8_t { Never, Coat, Seam, Rivet, Bit };
	Role RoleOf(const char* PaintName);
	/** Whether a paint's name has been given its place (a name RoleOf does not know is Never too: the test holds every
	 * name of every aircraft file to this, so that a new paint is placed before it ships). */
	bool Placed(const char* PaintName);
	/** The plain build's eighteen paints, in order, for a file that names none. */
	const std::vector<std::string>& PlainNames();
	/** True for an aircraft that carries her dirt on painted sheets of her own, so that this row lays none on her: the new
	 * B-17 of 22 December (the row flyB17New, the B-17 thread's Content/Models/Hull/B17New.json; her far shape, her marks
	 * and her earned colours take their colours from the miniatures' build of her, and would be dirtied twice). ModelName
	 * is a model's name as the air battle gives it, a file's name under Content/Models with or without ":" and a nation
	 * after it ("Hull/B17New:USA", "B17New"): anything in the folder Hull/, and B17New wherever she lies. */
	bool OwnPaint(const std::string& ModelName);

	/** How strongly each part is laid: 1 as built, 0 none of it. The development word -TheaterAirPlaneGritLook= sets
	 * them in this order (ParseLaw) for the Mac's eye, without a new build. */
	struct Law
	{
		double Soot = 1.0;  // the stains
		double Film = 1.0;  // the film of grime
		double Lines = 1.0; // the dirt in the seams and round the rivets
		double Tone = 1.0;  // the light lost, and how far the panels stand apart
		double Marks = 1.0; // how far her markings are dulled
		int Own = 0;        // which share of it this aircraft flies with (OwnOf): 0 the type's as built, to OwnMany - 1
		bool operator==(const Law& O) const { return Soot == O.Soot && Film == O.Film && Lines == O.Lines && Tone == O.Tone && Marks == O.Marks && Own == O.Own; }
	};
	/** The most any of a law's numbers may be. */
	constexpr double LawMost = 2.0;
	/** The strengths the row flies with in the game (FAirBattleState::PlaneGritLaw), where no -TheaterAirPlaneGritLook
	 * asks others: a step under the dirt as built. The first build of 23 December flew it as built; then the new B-17's
	 * squadron was made cleaner than her paint of that morning, each ship keeping 22 to 70 in 100 of her sheets' dirt,
	 * and Brian called that "much better". An escort as dirty as built would be the dirtiest thing in that sky, and on
	 * bare metal the stains at full strength read as smudges. So the stains and the film are laid at seven tenths, the
	 * seams and the panels' tone at four fifths; her markings are dulled as built, for they lie under the same dirt. A
	 * Law() is still the dirt as built, which the tests measure and "-TheaterAirPlaneGritLook=1,1,1,1" flies again. Each
	 * number is one KeyOf tells apart. */
	inline Law Shipped()
	{
		Law L;
		L.Soot = 0.70;
		L.Film = 0.70;
		L.Lines = 0.80;
		L.Tone = 0.80;
		return L;
	}
	/** "soot,film,lines,tone,marks", each optional ("1.3,,0.5" leaves the film as it is); false and why for one that is
	 * not a number from 0 to LawMost. Out is changed only where the text gives a number. */
	bool ParseLaw(const std::string& Text, Law& Out, std::string& Why);
	/** A law as one whole number, for a shape's key: laws that differ give keys that differ (a share of 0 gives the key
	 * the law had before there were shares). */
	int KeyOf(const Law& L);

	/** How many shares of the dirt there are (Law::Own from 0 to one under this). Each is a painted shape of its own a
	 * type, near and far, made once a run: on the Mac of 22 December a fighter's took 0.12 s and a finer bomber's 0.2
	 * to 0.5 s, so this is the most a battle's opening is asked to wait for. */
	constexpr int OwnMany = 5;
	/** How many of them the battle's aircraft fly with: the most worn and the freshest. On the MacBook Air of 23 December
	 * 2026 the opening's black lasted 4.2 to 4.6 s with one, 5.7 to 6.2 with two, 6.6 to 7.0 with three and 8.2 to 9.0
	 * with all five (a raid of 48, Bremen, Oahu), and no number of them cost a frame in flight. More of them wait for a
	 * cheaper way to make a share. */
	constexpr int OwnShipped = 2;
	/** How a share is laid, by the type's dirt as built: the stains, the film, the dirt in the seams and round the
	 * rivets, the tone. */
	struct Share
	{
		double Soot, Film, Lines, Tone;
	};
	/** The shares, none laid more strongly than the type's dirt as built ("the bombers look to dirty and mismatched
	 * now"): 0 as built, the most worn of a squadron; 1 its freshest (still flown: nothing here is clean); 2 engines that
	 * smoke as hers do, on a skin wiped down a little more often; 3 a skin as worn as any behind engines that run
	 * cleaner; 4 between. What the numbers do to the light a coat keeps is held by the test (OwnShares). */
	constexpr Share Shares[OwnMany] = {
		{ 1.00, 1.00, 1.00, 1.00 },
		{ 0.60, 0.93, 0.90, 0.96 },
		{ 1.00, 0.93, 0.95, 0.99 },
		{ 0.65, 0.98, 1.00, 0.99 },
		{ 0.80, 0.95, 0.92, 0.97 },
	};
	/** A share as a law's Own takes it: one out of range is 0. */
	constexpr int OwnIn(int Own) { return Own >= 0 && Own < OwnMany ? Own : 0; }
	/** The share an aircraft flies with, from her number in the battle (AirShow's PlaneOut::Key), among the first Many
	 * shares (1 to OwnMany; 1, or less: every aircraft share 0, as before there were shares). Aircraft numbered one after
	 * the other never fly the same share, and any Many of them in a row fly all Many: a flight of four is four machines. */
	int OwnOf(int PlaneKey, int Many = OwnMany);
	/** The law a share is laid by: L's strengths by its share's (Shares), its Own kept. Lay does this itself; it is here
	 * for the test and the pictures. */
	Law Shared(const Law& L);

	/** What is laid on one point's finished paint (Paint): how far it goes toward the soot's colour over and above the
	 * file's own soot the game has already laid, then how far toward the grime's, then the share of its light it keeps. */
	struct Mark
	{
		float Soot = 0.0f, Dirt = 0.0f, Kept = 1.0f;
		bool Clean() const { return Soot == 0.0f && Dirt == 0.0f && Kept == 1.0f; }
	};

	/** A shape as its file gives it: three numbers a point for where it is and for the way its skin faces, one paint a
	 * point; its soot and wear (0 to 100) and its baked shade (1 open to the sky), each one a point or null. */
	struct Shape
	{
		const double* Points = nullptr;
		const double* Facings = nullptr;
		const int* Paints = nullptr;
		const int* Soot = nullptr;
		const int* Wear = nullptr;
		const float* Shade = nullptr;
		size_t Count = 0;
	};
	/** The marks of a shape's points, in order; Roles by paint number (a paint past them is Never). */
	std::vector<Mark> Lay(const Shape& S, const std::vector<Role>& Roles, const Law& L);

	/** A point of the coat in the grid it is found through. */
	struct Spot
	{
		int64_t Cell = 0;
		int Point = 0;
		double X = 0.0, Y = 0.0, Z = 0.0;
	};
	/** How far from a marking's point the skin under it is looked for (metres): within UnderReach first, and where a
	 * shape's points lie too far apart for that (a far shape's wing has one every third of a metre) within UnderWide. */
	constexpr double UnderReach = 0.30, UnderWide = 0.90;
	/**
	 * The skin under a marking. A star, a cross, a letter or a number is painted over the skin and the same smoke and oil
	 * run over it: its points are not the file's, so each asks here for the dirt of the coat's nearest point. Built once
	 * a shape from the marks Lay gave it, by the law's Marks: at 1 and over the skin's dirt whole, under 1 that share of
	 * it, at 0 none (every marking clean, as with the row off).
	 */
	class Under
	{
	public:
		Under(const Shape& S, const std::vector<Role>& Roles, const std::vector<Mark>& Marks, const Law& L);
		/** The mark of the coat's point nearest the place, if one lies within UnderWide; else a clean one. Its Soot is
		 * the WHOLE stain there, the file's own with what Lay added: the marking has had none of either. (All by the
		 * law's Marks, as above.) */
		Mark At(double X, double Y, double Z) const;
		bool Empty() const { return Spots.empty(); }

	private:
		std::vector<Spot> Spots, Wide; // (the coat's points in cells UnderReach and UnderWide across: a Spot's Point is its place in Whole)
		std::vector<Mark> Whole;
	};

	/** The grime's colour in linear light: a dark warm grey (sRGB 62, 54, 44), dust and oil together. */
	constexpr float GrimeRgb[3] = { 0.048f, 0.037f, 0.025f };
	/** The soot's, where a model gives none: every aircraft file's twelfth paint, 241F1B. */
	constexpr float SootRgb[3] = { 0.0176f, 0.0137f, 0.0110f };
	/** How far the file's own soot takes a point toward the soot's colour, as the miniatures have always laid it. */
	constexpr double FileSootMost = 0.72;
	/** A mark laid on a colour in linear light (0 to 1 a channel): toward the soot (Sooty), toward the grime, then its light. */
	void Paint(const Mark& M, const float Sooty[3], float Ink[3]);
	/** A marking's colour in linear light, dulled with the aircraft it is on: laid after the dirt of the skin under it
	 * (Paint with Under's mark there). */
	void Dull(const Law& L, float Ink[3]);

	// ---- The numbers (the test holds each to what it does) ----------------------------------------------------------
	/** The stains: the most of the way to soot a stain is taken, the file's soot at which it is 63% of that, and the
	 * least of it left between its streaks (a stain is laid in streaks StainLong by StainWide metres, fore and aft, as
	 * the air carries the smoke and the oil back). */
	constexpr double StainMost = 0.82, StainKnee = 6.0, StainLow = 0.30, StainLong = 1.4, StainWide = 0.16;
	/** How far from a seam, a rivet or a fitting the skin it lies on is looked for (metres), and the share of that
	 * skin's stain a fitting takes. */
	constexpr double SkinReach = 0.22, BitShare = 0.7;
	/** The film: on any skin, more on what faces the ground, in a corner by the depth of its shade (to CornerDeep of
	 * it), where it is worn and faces the sky; a fitting takes BitFilm of it. Uneven from FilmLow to FilmLow + FilmSpan
	 * of that in streaks StreakLong by StreakWide metres, and from PatchLow to PatchLow + PatchSpan in patches PatchWide
	 * metres across and PatchLong times that fore and aft. Dirt runs back with the air: the streaks are long enough
	 * (their finer part StreakFine of their length, where a stain's is StainFine) that a fin or a tailplane, a metre and
	 * a bit from front to back, is streaked along its chord and not blotched across it (the B-17 thread's eye, 23
	 * December 2026: soft patches up and down a fin read as cloud shadow, not as stains). */
	constexpr double FilmBase = 0.34, FilmUnder = 0.12, FilmCorner = 0.55, CornerDeep = 0.30, FilmWalk = 0.12, BitFilm = 0.6;
	constexpr double FilmLow = 0.40, FilmSpan = 1.20, StreakLong = 3.0, StreakWide = 0.24, StreakFine = 0.75, StainFine = 0.45;
	constexpr double PatchLow = 0.82, PatchSpan = 0.36, PatchWide = 1.3, PatchLong = 2.5;
	/** A streak's edge: the smooth noise is stretched so that under StreakFrom of it is clean and over StreakTo is whole. */
	constexpr double StreakFrom = 0.32, StreakTo = 0.68;
	/** The dirt in a seam or a panel line and round a rivet, in blots BlotWide metres across: none where the smooth
	 * noise is under BlotFrom, BlotMost times it where over BlotTo. A line dirtied evenly from end to end reads as a
	 * grid drawn on a pale or a bare metal skin (the B-17 thread's find on the Mac, and its eye on these, 23 December
	 * 2026), so it is laid lightly and fades out in places; on dark paint a seam is near the grime's colour already. */
	constexpr double SeamDirt = 0.18, RivetDirt = 0.07, BlotWide = 0.8, BlotFrom = 0.25, BlotTo = 0.75, BlotMost = 1.6;
	/** The share of her shine a point keeps under its dirt (1: none lost). Soot and grime are matt: a stained or filmed
	 * point of a glossy or a bare metal skin is that much rougher (the air battle's SheenOnto takes it with the light
	 * her corner keeps). FileSoot is the file's own soot at the point, 0 to 100; 0 for a marking, whose mark from Under
	 * holds the whole stain already. Never under ShineLeast. */
	double ShineKept(const Mark& M, int FileSoot);
	constexpr double ShineSoot = 1.0, ShineDirt = 0.9, ShineLeast = 0.08;

	/** The most dirt any point takes. */
	constexpr double DirtMost = 0.72;
	/** The light lost everywhere, and the most more a panel loses; a panel PanelLong by PanelWide metres. */
	constexpr double ToneDull = 0.06, TonePanel = 0.22, PanelLong = 0.75, PanelWide = 0.60;
	/** The least light a point keeps. */
	constexpr double KeptLeast = 0.70;
	/** A marking, over and above the dirt of the skin under it (Under): how far toward the grime, and the light it loses. */
	constexpr double MarkDirt = 0.12, MarkDull = 0.06;
}
