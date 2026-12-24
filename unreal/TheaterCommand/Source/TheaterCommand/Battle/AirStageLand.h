#pragma once

#include "AirField.h"
#include "AirGround.h"
#include "AirLand.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/**
 * A stage's land seen from close to (AIR-SCENE.md item 142): the country round the take-off field of a battle fought over a
 * stage (Oahu: Wheeler Field), as Battle/AirLand is for every other raid's. The stage's land is a mesh with a point every
 * 150 m and a colour each, made to be seen from the raid's height; the opening's take-off shot looks at it from 65 m up, and
 * there it was bare smooth hills (the Mac's pictures of the night of 24 December 2026: "no airfield under the American
 * fighters taking off"). This paints the same ground as it is from there, for that shot alone:
 *  - the stage's own land under it: every picture is laid on the stage's own triangles (Under), so it lies on the hills
 *    exactly, and what stands there is lifted onto them (Drape);
 *  - the stage's own colours decide what grows: where they are green, sugar cane and pineapple, each in its own blocks,
 *    rows and red dirt lanes, at every stage of growth; where they are the red earth, fields ploughed or newly planted;
 *    where they are dark, forest; and between them wooded gulches, windbreaks, plantation camps;
 *  - what the map has there (PlanOf): at Oahu the town of Wahiawa, the reservoir in its gulch, the road to it;
 *  - toward the edge of the last picture it all runs out into the stage's own colours, so that no edge is seen.
 * Plain C++ with no Unreal types: the cloud's test builds and pictures the very ground the scene shows
 * (Tools/air_show/air_field_test.cpp).
 */
namespace AirStageLand
{
	/** What the stage and the battle give. */
	struct Given
	{
		/** The stage's land as it is drawn (AirGround::Paint's "land"), stage metres. */
		std::shared_ptr<const AirGround::Drawn> Land;
		/** The stage's name ("oahu"): what the map has there (PlanOf). */
		std::string Stage;
		/** Where the stage lies on the board: its point Aim on the board's Target, turned by Turn (AAirStage::StageToBoard). */
		double AimX = 0.0, AimY = 0.0, Turn = 0.0, TargetX = 0.0, TargetY = 0.0;
		/** Toward the sun, board metres and up. */
		double SunX = 0.5, SunY = 0.5, SunZ = 0.3;
		/** The middle of what is asked for (the field), board metres: the land within Reach of it is kept. */
		double X = 0.0, Y = 0.0;
		uint64_t Seed = 1;
	};

	/** The land's own triangles under a picture, cut at the picture's edges: points and normals on the board (x, y, up), three
	 * numbers a point, metres; the triangles as the stage has them (the scene turns each its face up). */
	struct Sheet
	{
		std::vector<double> Points, Normals;
		std::vector<int> Triangles;
		size_t Count() const { return Points.size() / 3; }
	};

	class Near final : public AirLand::Country
	{
	public:
		/** How far from the middle the land is kept, metres along each of the board's axes: the farthest picture's reach. */
		static constexpr double Reach = 9600.0;

		explicit Near(const Given& From);
		~Near() override;

		void PaintSpan(const AirLand::Frame& F, int Row, int Col0, int Col1, uint8_t* Rgba, float* Heights) const override;
		void ShadeRows(const AirLand::Frame& F, int Row0, int Row1, uint8_t* Rgba, const float* Heights) const override;
		void GrassInk(uint8_t Rgb[3]) const override;

		/** The land's height at a board point, metres over the sea, exactly as its mesh is drawn; 0 where there is none. */
		double Height(double X, double Y) const;
		/** The land's triangles under a picture. */
		Sheet Under(const AirLand::Frame& F) const;
		/** Whether a field can lie here: all of it on land, nowhere at the water's edge and no steeper than a field may be. */
		bool Carries(const AirField::Site& S) const;
		/** Its fields' and camps' number, for the log. */
		int Plots() const;

	private:
		struct Impl;
		std::unique_ptr<Impl> Inner;
	};

	/** A mesh of the field's (AirField::Build: as on level ground) laid on the land: each point as much higher as the land
	 * under it is higher than where the squadron stood. */
	void Drape(AirField::Mesh& Works, const AirField::Site& S, const Near& Land);
}
