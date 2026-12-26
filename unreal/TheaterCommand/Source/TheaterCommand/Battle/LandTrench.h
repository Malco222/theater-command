#pragma once

#include "Battle/LandField.h"

#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

/**
 * The trenches of a dug-in line (release 2, the trial word "trenches"; Brian, 24 December 2026: "improving the graphics
 * for all Lancy and air battles ... realistic like I'm watching a World War II movie", and of all graphics "Make it look
 * great"). Where a block stood dug in the rules mark its ground as field works, and the scene drew them as a brown
 * oblong 175 m by 100 with the men standing about on it. Here the works are dug: a fire trench that zigzags along the
 * line so that no shell burst nor burst of fire can sweep it, a support trench behind it, crawl trenches between them, one
 * leading off to the rear, two-man rifle pits between and machine gun pits out before the line, walled with sandbags.
 * The earth out of them lies as a bank on the enemy's side and a lower one behind; about them the grass is trodden, and
 * the rest of the field is left as it was.
 *
 * Plain C++, no engine. LandField asks for them (Ground::Impl::MakeTrenches): Lay plans where they run, by a question
 * it answers for each place (is there room: no lane, no house, no hedge, no tree), Build digs them into the field's own
 * near meshes, so they cost no draw of their own, and cuts the ground out over them. Everything about a place is
 * answered by one sum over the lines (Rise): the meshes take their points from it, and so do the feet of the men who
 * stand in them (StandsAt), so what is seen and what is stood on are the same.
 *
 * Looks only: the fight knows the works as it did. Off, nothing here is asked and the field is laid as before.
 */
namespace LandTrench
{
	struct Pt
	{
		double X = 0.0, Y = 0.0;
	};

	enum class Kind : uint8_t
	{
		Fire,    // the front line's
		Support, // the second line's
		Way,     // a crawl trench to the rear, or out to a machine gun
		Pit,     // a rifle pit for two men
		Post     // a machine gun's pit, wide, sandbags round it
	};

	/** One run of trench: its middle line, and how it is dug. A pit is a very short one. */
	struct Run
	{
		Kind What = Kind::Fire;
		std::vector<Pt> Points;
		/** Half its width at the ground, and how deep it goes, metres. */
		double Half = 0.6, Deep = 1.05;
		/** The heights of its two banks: the enemy's side, and behind. */
		double Bank = 0.3, Back = 0.18;
		/** Whether its first and last point lie on another run's middle line, square to it: it opens into that one there. */
		bool bJoinA = false, bJoinB = false;
		uint64_t Key = 0;
	};

	/** A stretch of field works: what the rules marked, X0 to X1 along the line; Y the middle of the block that dug in
	 * there; Front +1 or -1, the way (up or down the field) the enemy comes from; how far before and behind Y it reaches. */
	struct Site
	{
		double X0 = 0.0, X1 = 0.0, Y = 0.0, Front = -1.0, Ahead = 50.0, Behind = 50.0;
	};

	/** From the floor a machine gunner stands on up to where his gun's bipod does: the earth's own level before the trench,
	 * its bank scraped away there (Battle/LandMenTrench makes his pose for this height). */
	constexpr double GunRest = 1.07;

	/** An opening for a machine gun through a front bank: At, the edge of the trench there; Out, the way she fires; Half,
	 * half its width. Sandbags stand on either side of it. */
	struct Nest
	{
		Pt At, Out;
		int Run = 0;
		double Half = 0.5;
	};

	/** A place for a man: on the trench's floor, close up to its front wall. */
	struct Slot
	{
		double X = 0.0, Y = 0.0;
		Kind What = Kind::Fire;
		/** Which run, and the way that run goes there (radians from east). */
		int Run = 0;
		double Along = 0.0;
		/** Whether a machine gun has her opening before it. */
		bool bGun = false;
	};

	/** Colours, 8-bit sRGB in doubles. */
	struct Tone
	{
		double R = 0.0, G = 0.0, B = 0.0;
	};

	/** What Build needs of the field. */
	struct Land
	{
		/** The ground as its near tiles draw it at a place: its height, its normal, its own colour. */
		std::function<void(double X, double Y, double& Z, double (&Up)[3], Tone& Own)> Drawn;
		/** The soil dug there (the works' own colour as they were painted). */
		std::function<Tone(double X, double Y)> Soil;
		/** The near mesh a point belongs to, and the mesh of what is built there (null: beyond the tiles). */
		std::function<LandField::Mesh*(double X, double Y)> Near, Built;
		/** What a point's sandbags are laid into: each as it is near by, and the same one as a plain block for the eye
		 * LandField::Tile::BuiltFrom metres off and more (none given: into Built, and no plain ones). */
		std::function<LandField::Mesh*(double X, double Y)> Sacks, SacksFar;
		/** The same two of the far level, seen from a few hundred metres on: the ground as it is drawn there, and its mesh. */
		std::function<void(double X, double Y, double& Z, double (&Up)[3], Tone& Own)> DrawnFar;
		std::function<LandField::Mesh*(double X, double Y)> Far;
		/** Snow lying, 0 to 1; wet ground (duckboards on the floors, water standing in places). */
		double Snow = 0.0;
		bool bWet = false;
	};

	class Works
	{
	public:
		/** How far from a trench's edge its banks reach at most, metres; how far the grass about it is trodden. */
		static constexpr double Reach = 3.1;
		static constexpr double Trod = 11.0;

		/** Plans the trenches of these stretches. Room: whether the ground is free for Want metres round a place. */
		void Lay(const std::vector<Site>& Sites, uint64_t Seed, const std::function<bool(double X, double Y, double Want)>& Room);
		bool Empty() const { return Runs_.empty(); }
		const std::vector<Run>& Runs() const { return Runs_; }

		/** Metres from the nearest trench's edge: under 0 in it; 1e9 where none lies within Trod. */
		double Off(double X, double Y) const;
		/** How far the ground stands over (or under) the field at a place: a bank, a floor; 0 where nothing was dug. bIn: in
		 * a trench, where the field's own ground is gone. */
		double Rise(double X, double Y, bool* bIn = nullptr) const;
		/** How trodden the ground is, 0 to 1. */
		double Worn(double X, double Y) const;
		/** Whether anything stands here to be stood on but the field itself: Z the field's height in, the trench's out. */
		bool StandsAt(double X, double Y, double& Z, bool& bIn) const;

		/** The machine guns' openings: one in each pit of theirs, and some along the front line. */
		const std::vector<Nest>& Nests() const { return Nests_; }

		/** The men's places, each run's in order along it. */
		std::vector<Slot> Slots() const;

		/** Digs them into the field's meshes: the banks, walls and floors, the ground cut out over them, and what men brought:
		 * boards, posts, sandbags. */
		void Build(const Land& L) const;

		/** The outlines the ground is cut by: x, y pairs, convex, counter-clockwise. */
		std::vector<std::vector<double>> Cuts() const;

	private:
		/** A straight piece of a run, filed by square. */
		struct Seg
		{
			Pt A, B;
			int Run = 0;
		};
		std::vector<Run> Runs_;
		std::vector<Seg> Segs;
		std::unordered_map<int64_t, std::vector<int>> Squares;
		uint64_t Seed = 1;
		std::vector<double> FrontOf; // each run's Front
		std::vector<Nest> Nests_;
		void File();
		void Open();
		double Bared(double X, double Y) const;
		const std::vector<int>* Near(double X, double Y) const;
		void Mound(double X, double Y, double& Void, double& High) const;
		void DigRun(size_t K, const Land& L) const;
		void Furnish(size_t K, const Land& L) const;
		void LineFar(size_t K, const Land& L) const;
	};
}
