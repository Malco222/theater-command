#pragma once

#include "Battle/AirHullPack.h"
#include "Battle/LandArmourSkin.h"
#include "Battle/LandKit.h"

#include <cstdint>
#include <string>
#include <vector>

/**
 * A unit card's tank, lorry, gun or aircraft in the worn paint of the battles (release 2, the row "cardpaint"; Brian, 24
 * December 2026, of the machines on the BUILD screen's cards: "What are these? They look old compared to our new onee").
 *
 * The campaign's studio photographs one mesh with a flat colour a point, though the battles have long drawn the same machines
 * by painted sheets. Here one whole machine is put together for such a photograph out of what the battles draw it by: a land
 * vehicle's near bodies as they stand at rest, with what her crew has strapped on (LandKit, LandArmourSkin, LandGear); an
 * aircraft's painted hull with its marks laid on the skin (AirHullPack), its airscrews standing still. One surface a paint,
 * in the model's own axes: x ahead, y to its right, z up, metres; corners run so that their cross faces out.
 *
 * Plain C++, no engine, and nothing kept between calls, so that it runs on any thread: Campaign/CampaignWornCards.cpp hands it
 * the files and puts the paints on, and Tools/unit_card tests it on every machine the cards can show and draws the pictures.
 */
namespace UnitCard
{
	/** What a surface is painted with: the vehicles' ink, an aircraft's two sheets, her glass, the marks laid on those two sheets,
	 * or a plain colour a point. */
	enum class Paint : uint8_t { Armour, SheetA, SheetB, Glass, MarksA, MarksB, Plain };
	inline constexpr int PaintSorts = 7;

	struct Surface
	{
		Paint Of = Paint::Plain;
		std::vector<float> At, Out;       // three a point
		std::vector<float> Along;         // three a point: the way the sheet's u runs (an aircraft's; else empty)
		std::vector<uint8_t> Mirrored;    // one a point: her sheet's other way runs against the cross of the two (else empty)
		std::vector<float> Uv[4];         // two a point: the sheet's; the vehicles' ink takes all four (else empty)
		std::vector<uint8_t> Colour;      // four a point, 8-bit sRGB
		std::vector<uint32_t> Corners;
		size_t Points() const { return At.size() / 3; }
	};

	struct Picture
	{
		std::vector<Surface> Of;
		std::string Kind;                 // a vehicle's (LandKit::Model::Kind), for how she has been used
		size_t Points() const;
		size_t Triangles() const;
	};

	/** A land vehicle from her battle model's file and her .skin's bytes, dressed so. Seed: her number, for what is strapped on her.
	 * False, and why, where the file cannot be read or the skin is not hers. */
	bool Vehicle(const std::string& ModelText, const std::string& SkinBytes, const LandKit::Dress& Dress, uint32_t Seed, bool bGear, Picture& Out, std::string& Why);

	/** One with no battle model of her own (the 25-pounder, the KV-1, the T-34-85): her flat shape as the cards have it, in the same
	 * ink with no sheet of hers, so that she has mud, dust, rust and chips but no worn edges. Metal: whether a point is painted
	 * metal, one a point. */
	bool Plain(std::vector<float>&& At, std::vector<float>&& Facings, std::vector<uint8_t>&& Colours, const std::vector<bool>& Metal, std::vector<uint32_t>&& Corners, Picture& Out, std::string& Why);

	/** An aircraft from her pack and that pack's skin. Marks: what her country paints on her, three corners a triangle, the bottom
	 * coat first. Blades: her airscrews', in plain paint. Most: her finest level is taken unless it has more points than this.
	 * Half: how far she reaches to one side (AirHullKinds::HalfOf). */
	bool Aircraft(const AirHullPack::Hull& Hull, const AirHullPack::Skin& Skin, std::vector<AirHullPack::Painted> Marks, Surface&& Blades, size_t Most, double Half, Picture& Out, std::string& Why);

	/** The triangles of a model file's near shape that are airscrew blades with what is painted on them, and those of its painted
	 * blur: one a triangle. FileText: the model's file; At: the shape's points, the file's own first; none where the file
	 * paints no point or has more of them than the shape. */
	struct Screws
	{
		std::vector<bool> Blade, Blur;
		size_t FilePoints = 0;
	};
	Screws ScrewsOf(const std::string& FileText, const std::vector<float>& At, const std::vector<uint32_t>& Corners);

	/** An aircraft's near shape as the cards have it flat, painted for her country: her file's own points first, then the marks. */
	struct Flat
	{
		std::vector<float> At, Out;    // three a point
		std::vector<uint8_t> Colour;   // four a point, 8-bit sRGB
		std::vector<uint32_t> Corners;
	};
	/** What her painted hull still needs of it: the marks, to be laid on the hull's skin, and the blades of her airscrews, which
	 * the packs leave out. False, and why, where the shape was made from another version of the file than the pack. */
	bool TakeFlat(const std::string& FileText, const Flat& Shape, size_t PackPoints, std::vector<AirHullPack::Painted>& Marks, Surface& Blades, std::string& Why);

	/** The machines with no battle model of their own, whose flat shape wears the ink as it is (Plain). */
	bool PlainInInk(const std::string& Kind);
	/** Kind's finer file, for the aircraft whose painted hull is that one's ("Stuka" flies close to as "StukaFine"). */
	inline std::string FineOf(const std::string& Kind) { return Kind + "Fine"; }

	/** Of many points (three numbers each) the few that a camera needs to fit them all in its picture, from whichever side: the
	 * farthest each of many ways. */
	std::vector<float> Farthest(const std::vector<float>& At);

	/** How her picture is framed, in the model's own axes and metres. */
	struct Frame
	{
		double Middle[3] = { 0.0, 0.0, 0.0 };
		/** Half her box's longest slant, and half her size each way without the outermost hundredth of her points. */
		double Radius = 1.0, Half[3] = { 1.0, 1.0, 1.0 };
		std::vector<float> Outermost; // (Farthest, from the middle)
	};
	/** A vehicle's middle is that of her hull and turret, not of a box with her aerials in it, which stand twice as high as she
	 * does and left her small at the foot of her picture. */
	Frame FrameOf(const Picture& P, bool bAircraft);
}
