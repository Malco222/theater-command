#pragma once

#include "Battle/LandKit.h"

#include <cstdint>
#include <string>
#include <vector>

/**
 * The ground battle's vehicles as the war leaves them (release 2, the row "armourskin"; Brian, 23 December 2026: "can we
 * make the tanks and vechicles upleveled in graphics now too?", with his "gritty and dark not pristine" and "i dont want
 * them all to look exactly the same" of the same day).
 *
 * Every model has a sheet made from her own shape (Tools/land_armour: Content/Models/Battle/Skin/T_Armour_<Name>.png and
 * <Name>.skin): where her proud edges are, how open each spot is to the light, what runs down onto it, where dirt holds.
 * The chip lays worn paint, chips to dark steel, rust, streaks, soot, dust and mud over her clean coat by it
 * (LandArmourSkin.inl, M_LandArmour). This file says what the chip is told a point and a vehicle at a time: what stuff
 * each point is, where it lies on her, and how THIS one has been used, by her number in the battle, so no two in a troop
 * are alike and the same one is the same each time the battle is shown. Plain C++, no engine: Tools/land_armour paints
 * its pictures and runs its test on the same code.
 */
namespace LandArmour
{
	/** What a paint of the files stands for on the chip (LandArmourSkin.inl's Kind). */
	enum Stuff : int
	{
		Coat = 0,
		Track = 1,
		Rubber = 2,
		Cloth = 3,
		Glass = 4,
		Wood = 5,
		Pipe = 6,
		Plain = 7,
		Marks = 8 // her star, cross or number: the coat's paint, left bare by a whitewash
	};
	int StuffOf(const std::string& PaintName);

	/** The field she fights on, as her dirt needs it. */
	struct Field
	{
		double Soil[3] = { 0.105, 0.080, 0.050 }; // linear: the ground's own earth (WholeLook::FieldDust)
		double Wet = 0.0;                         // 0 dry to 1 rain: more mud, less dust
		double Snow = 0.0;                        // 0 none to 1 deep: hardly any dust, dark slush for mud
		bool bDesert = false;                     // sand: no mud to speak of, dust everywhere, paint scoured
		double Tone = 1.0;                        // the coat paler (over 1) or darker, all of them alike ("-TheaterLandArmourTone=1.1")
		double Dirt = 1.0;                        // more or less of every wear (mud, dust, chips, rust, streaks), all of them alike ("-TheaterLandArmourDirt=0.7")
		double White = 0.0;                       // 0 none to 1: the army's vehicles washed white for the winter (the row "whitewash"; WhiteOf)
	};

	/** How one vehicle has been used: the chip's "Mine" and "Also", and where its pictures start on her. */
	struct Own
	{
		float Mine[4] = { 0.8f, 0.6f, 0.4f, 0.5f }; // how high the mud reaches (metres), how much, dust, chips
		float Also[4] = { 0.4f, 0.5f, 0.4f, 1.0f }; // rust, streaks, bleaching, tone (and whitewash, Told)
		float Shift[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	};
	/** How much an army washes its vehicles white where Lying of the ground (0 to 1) is under snow (Field::White). */
	double WhiteOf(double Lying);
	/** Her tone and her whitewash (0 to 1, kept in sevenths) as one number, the chip's Also.w: no pin more on the material. */
	float Told(double Tone, double Whitewash);
	double ToneOf(float Told);
	double WhitewashOf(float Told);

	/** By her number in the battle (Seed), what she is (LandKit::Model's Kind) and the field. */
	Own OwnOf(uint32_t Seed, const std::string& Kind, const Field& On);

	/** What the chip is given a point, beside her paint: four pairs, two numbers each, as the mesh's texture coordinates.
	 *   0: her place on the sheet, from -1 to 1 (the engine keeps them in halves, which are finest about nothing)
	 *   1: where it lies on her at rest: ahead, right (metres)
	 *   2: up from the ground (metres), what stuff it is
	 *   3: how sooty her exhaust has left it (0 to 1), how high it is for the mud: over the ground, but a wheel's all as
	 *      high as its hub and a track's all at one height, for they roll
	 */
	struct Points
	{
		std::vector<float> Pair[4];
	};
	void PointsOf(const LandKit::Model& M, const LandKit::Body& B, const LandKit::Mesh& Near, Points& Out);
	/** The same for what is strapped on her (LandGear): it lies nowhere on her sheet, and its stuff is given a point. */
	void PointsOf(const LandKit::Body& B, const LandKit::Mesh& Added, const std::vector<uint8_t>& StuffAt, Points& Out);

	/** The same for a far piece of hers (LandKit::SplitFar; its lid-up copy's points are in the same order) that wears her own
	 * small sheet (release 2, the row "farworn"; LandKit::Model::Flat): the four pairs, pair 0 on that sheet; and each
	 * point's colour, r, g, b, a: a 255 where the sheet's paint is read, else the paint is the point's own (her marks, a
	 * body that stands in at its near level) and a is how open it lies to the light, 0 to 127. */
	void PointsOf(const LandKit::Model& M, const LandKit::FarSplit& Split, const LandKit::FarPiece& Piece, Points& Out, std::vector<uint8_t>& OutColours);
	/** A far sheet's three pictures as the chip is given them, each with its smaller copies, the biggest first: her paint and
	 * soot; the near sheet's four numbers; how her near shape leans, and in the last number what stuff it is (Stuff). */
	void FarPictures(const LandKit::Model& M, std::vector<std::vector<uint8_t>> (&Out)[3]);

	/** Her far meshes (past 140 m, drawn with no sheet: Battle/LandCrowd) dirtied point by point by the same chip's text,
	 * each point the mean of what its spot would be over the pictures, and the wear of a middling one of her kind: so she
	 * does not change colour where the near mesh takes over. Once a model, as she is loaded with her skin. */
	void DirtFar(LandKit::Model& Look, const Field& On);
}
