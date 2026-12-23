#pragma once

#include "Battle/LandCrater.h"
#include "Battle/LandField.h"
#include "../land_field/land_field_picture.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

/**
 * The knock-down's pictures (Tools/land_field's own painter, one picture from any eye): the field with what has been
 * knocked down taken away, the ground cut and torn where a bank is gone, and whatever is given laid over it (the fallen
 * trees, the flattened shrubs, the vehicles).
 */
namespace LandTopplePicture
{
	struct Piece
	{
		/** In the field's own frame, as it lies. */
		LandField::Mesh Mesh;
		/** 0 solid, 1 leaves, 2 blades. */
		int Look = 0;
		/** A leaf card mesh (its Uvs on the leaves' picture). */
		bool bCards = false;
	};
	struct Eye
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
		/** Radians from east; radians up. */
		double Yaw = 0.0, Pitch = 0.0, Fov = 55.0;
		/** The picture's size as written. */
		int W = 1600, H = 900;
	};
	struct Laid
	{
		/** A standing copy that is not drawn any more. */
		std::function<bool(LandField::Base Kind, uint32_t Index)> Gone;
		/** Where no grass stands. */
		std::function<bool(double X, double Y)> Bare;
		/** The ground cut by the torn banks (none: whole). */
		const LandCrater::Dug* Ground = nullptr;
		const LandCrater::Field* Holes = nullptr;
		std::vector<Piece> Pieces;
	};
	/** Whether the leaves' picture could be read (else the sprigs are drawn, as the game does without it). */
	bool Cards();
	bool Paint(const LandField::Ground& G, const LandField::Field& F, const LandFieldPicture::Sky& Sky, const Eye& From, const Laid& What, const std::string& Path);
}
