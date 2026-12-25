#pragma once

#include "Effects/TheaterFxCore.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

/**
 * A crew that bails out (AIR-SCENE.md item 176; Brian, 25 December 2026: "remember parachutes and realistic graphics if
 * they can bail out"): how a man leaves an aeroplane going down, falls, is caught by his parachute and comes down under
 * it, and what he and it look like. Plain C++, one header, no engine: AirShow lets him out and flies him, AAirBattle
 * draws what Draw makes, and the cloud draws the same mesh (Tools/air_bail).
 *
 * The rules decide everything that counts (src/battle/air/fates.ts): how many get out of her and the moment each canopy
 * is open (air:lost's chutes and chuteAt). Nothing here adds a man, takes one away or moves a moment: he leaves her so
 * much sooner that his canopy is full on it. And nobody is ever shown hurt, struck, on fire, or under a canopy that
 * fails (the design director's DD-1844): whom the battle does not let out is not seen.
 *
 * How it goes (the sources are with the plan of 28 November, air-battles/bailout-plan-1128):
 * - A fighter's pilot, or the two or three men of a carrier plane, go over the side: the hood is let go, he stands up in
 *   the slipstream and dives clear past the tail. A bomber's crew leave by their own hatches, the nose first (the
 *   navigator and the bomb aimer), the tail gunner by his, the men amidships by the side door and the bomb bay, the
 *   pilots last. The first by each hatch lets its door go, which tumbles away.
 * - He leaves at her speed and the air stops that within seconds: 55 m/s is all a falling man makes low down, more
 *   where the air is thin. He falls free 1 to 2.5 s, turning over.
 * - His canopy takes OpenS: the pack opens and the lines pay out (StreamS), a streamer of silk over him along the air's
 *   way past him; then it fills from its crown down (FillS), and the jolt swings his legs up in front of him.
 * - A 24 foot canopy of 24 gores, 4.8 m across as it flies, the man some 7 m under its hem. He sinks 6.5 to 7.5 m/s low
 *   down, goes with the wind the smoke goes with, and swings: 14 degrees each way at first, then 5, 4 s a swing.
 * - Down on land he gets up beside his silk, which falls in downwind; in the sea he swims in his yellow vest beside it,
 *   an arm up now and then.
 *
 * Places are the show's (metres, X east, Y north, Z up), times air seconds.
 */
namespace AirBail
{
	using Vec = TheaterFx::Vec;

	constexpr double Gee = 9.81, Turn = 6.283185307179586;
	/** Air seconds his pack takes to open and his lines to pay out, and his canopy to fill; both. */
	constexpr double StreamS = 0.5, FillS = 0.8, OpenS = StreamS + FillS;
	/** Air seconds a man who goes over the side is seen climbing out before he lets go. */
	constexpr double ClimbS = 0.9;
	/** His harness hangs this far under his canopy's hem (metres), and his lines gather this far over his harness. */
	constexpr double LinesLong = 6.3, RiserLong = 1.15;
	/** His canopy's gores, its silk from crown to hem (metres), and how wide its mouth is as it flies (from its middle). */
	constexpr int Gores = 24;
	constexpr double SilkLong = 3.65, MouthWide = 2.25;
	/** Air seconds he and his silk are left to be seen once he is down. */
	constexpr double DownS = 150.0;

	/** By which way he leaves her. */
	enum class Way : uint8_t { Side, Nose, Bay, Waist, Tail, Belly };

	/** What he wears, by his nation (never by the year). */
	enum class Dress : uint8_t { American, British, German, Japanese, Soviet, Other };
	inline Dress DressOf(const std::string& Nation)
	{
		if (Nation == "USA") return Dress::American;
		if (Nation == "GBR" || Nation == "UK" || Nation == "CAN" || Nation == "AUS") return Dress::British;
		if (Nation == "GER" || Nation == "DEU") return Dress::German;
		if (Nation == "JPN") return Dress::Japanese;
		if (Nation == "SOV" || Nation == "RUS") return Dress::Soviet;
		return Dress::Other;
	}

	/** One man, from the moment he is seen climbing out. */
	struct Man
	{
		bool bOn = false;            // (false: no such man; a parachute drawn as it was before this)
		int From = -1;               // her key
		int Nth = 0, Of = 1;         // which of those who get out of her he is, and how many they are
		Dress Wears = Dress::Other;
		Way By = Way::Side;
		bool bPilot = false;         // a fighter's
		bool bHeld = false;          // still at her side, climbing out
		double Left = 0.0;           // his age as he lets go
		double Opens = 4.0;          // his age when his canopy is full: the battle's own moment
		double Down = -1.0;          // his age as he came down (-1: in the air)
		bool bSea = false;           // into the sea
		uint32_t Own = 0;            // his own number: his turning, his swing, his silk
		/** As he lets go: which way his head and his chest are, and the line he turns over about and how fast. */
		Vec Head = Vec(0.0, 0.0, 1.0), Chest = Vec(1.0, 0.0, 0.0), About = Vec(0.0, 1.0, 0.0);
		double Turning = 2.0;
		/** The door or the hood he let go: where it is and how it goes. */
		bool bPlate = false;
		Vec PlateAt, PlateVel;
	};

	/** A number of his own from 0 to 1 (the same every frame; each K another). */
	inline double Own01(uint32_t Own, uint32_t K)
	{
		uint32_t H = Own * 2654435761u + K * 40503u + 0x9E3779B9u;
		H ^= H >> 16; H *= 0x7FEB352Du; H ^= H >> 15; H *= 0x846CA68Bu; H ^= H >> 16;
		return static_cast<double>(H & 0xFFFFFFu) / 16777216.0;
	}
	inline double Own(const Man& M, uint32_t K, double Low, double High) { return Low + (High - Low) * Own01(M.Own, K); }
	inline double Smooth(double T) { const double X = std::clamp(T, 0.0, 1.0); return X * X * (3.0 - 2.0 * X); }
	inline double Between(double A, double B, double T) { return A + (B - A) * T; }
	inline Vec Between(const Vec& A, const Vec& B, double T) { return A + (B - A) * T; }

	/** Where a man leaves her, in her own frame (X forward, Y right, Z up; metres), and how he pushes off. */
	struct Door
	{
		Way By = Way::Side;
		Vec At, Push;
		bool bPlate = false; // the first by it: its door (or the hood) goes with him
	};
	/** The hatch the Nth of Of men uses. Long, Body: her length and her fuselage's depth; Engines, bFighter: what she
	 * is; Hand: the side the men of a single-engined machine go over (-1 left, 1 right). */
	inline Door DoorOf(int Nth, int Of, bool bFighter, int Engines, double Long, double Body, double Hand)
	{
		Door D;
		if (bFighter || Engines <= 1)
		{
			// (a carrier plane's rear man first, over the other side)
			const bool bRear = !bFighter && Of > 1 && Nth + 1 < Of;
			const double Side = (Nth % 2 == 0) == (Hand >= 0.0) ? 1.0 : -1.0;
			D.By = Way::Side;
			D.At = Vec(bRear ? -Long * 0.12 : bFighter ? -Long * 0.03 : Long * 0.05, Side * 0.45, Body * 0.42);
			D.Push = Vec(0.0, Side * 5.2, 2.6);
			D.bPlate = !bRear;
			return D;
		}
		// (four engines: nose, tail, side door, nose, bay, side door, bay, side door, nose, bay; two: the hatch in her
		// floor aft, the nose, the floor again, the side)
		static const Way Four[10] = { Way::Nose, Way::Tail, Way::Waist, Way::Nose, Way::Bay, Way::Waist, Way::Bay, Way::Waist, Way::Nose, Way::Bay };
		static const Way Two[5] = { Way::Belly, Way::Nose, Way::Belly, Way::Waist, Way::Nose };
		const Way* Table = Engines >= 3 ? Four : Two;
		const int Most = Engines >= 3 ? 10 : 5;
		D.By = Table[Nth % Most];
		D.bPlate = true;
		for (int K = 0; K < Nth && K < Most; ++K) if (Table[K] == D.By) D.bPlate = false;
		switch (D.By)
		{
		case Way::Nose: D.At = Vec(Long * 0.30, -Body * 0.25, -Body * 0.5); D.Push = Vec(0.0, -1.2, -5.0); break;
		case Way::Bay: D.At = Vec(Long * 0.06, 0.0, -Body * 0.55); D.Push = Vec(0.0, Nth % 2 ? 0.8 : -0.8, -5.0); D.bPlate = false; break;
		case Way::Waist: D.At = Vec(-Long * 0.23, Body * 0.42, -Body * 0.05); D.Push = Vec(0.0, 3.0, -5.0); break;
		case Way::Tail: D.At = Vec(-Long * 0.41, Body * 0.22, -Body * 0.12); D.Push = Vec(0.0, 3.0, -4.5); break;
		default: D.At = Vec(-Long * 0.14, 0.0, -Body * 0.5); D.Push = Vec(0.0, 0.0, -5.0); break;
		}
		return D;
	}

	/** What the air and his own legs add to a man who has just let go, so that he goes by her tail and not into it: At,
	 * where he is in her own frame (X forward, Y right, Z up; metres from her middle); back, metres a second squared in
	 * the same frame. Nothing until he is within a few metres of her tail's front, nothing once he is behind it. */
	inline Vec PastTail(const Vec& At, double Long, double Span)
	{
		constexpr double Ahead = 6.0, Room = 1.7, Most = 55.0;
		if (At.X > -Long * 0.36 + Ahead || At.X < -Long * 0.5 - 0.6) return Vec();
		Vec Way;
		// Her tailplanes from tip to tip, and her fin: each a flat box seen from ahead.
		const double Half = Span * 0.17, Tall = Long * 0.17;
		const double Y = std::clamp(At.Y, -Half, Half), Z = std::clamp(At.Z, -0.1, 0.5);
		Vec Off(0.0, At.Y - Y, At.Z - Z);
		double Away = Off.Length();
		if (Away < 1e-3) { Off = Vec(0.0, 0.0, At.Z > 0.2 ? 1.0 : -1.0); Away = 0.0; }
		else Off = Off * (1.0 / Away);
		if (Away < Room) Way += Off * ((Room - Away) / Room);
		const double High = std::clamp(At.Z, 0.0, Tall);
		Off = Vec(0.0, At.Y, At.Z - High);
		Away = Off.Length();
		Off = Away < 1e-3 ? Vec(0.0, 1.0, 0.0) : Off * (1.0 / Away);
		if (Away < Room) Way += Off * ((Room - Away) / Room);
		const double Hard = Way.Length();
		return Hard < 1e-6 ? Vec() : Way * (Most * std::min(1.0, 1.6 * Hard) / Hard);
	}

	/** When he leaves her (air seconds of her fall), so that his canopy is full at Opens; Before: when the one before him
	 * left (less than nothing: he is the first). Free: how long he would fall before he pulls. */
	inline double LeavesAt(double Opens, double Free, double Before)
	{
		const double Wanted = std::max(0.3, Opens - OpenS - Free);
		return std::min(std::max(Wanted, Before + 0.6), std::max(0.0, Opens - OpenS - 0.4));
	}

	/** How full his canopy is at Age: 1 full; 0 as it begins to fill; under 0 his lines paying out; -1 and under packed. */
	inline double Filled(const Man& M, double Age)
	{
		const double Since = Age - (M.Opens - FillS);
		return Since >= 0.0 ? std::min(1.0, Since / FillS) : Since / StreamS;
	}

	/** The thin air of a height: how much faster than at the sea a thing falls through it. */
	inline double Thin(double High) { return std::exp(std::clamp(High, 0.0, 12000.0) / 18000.0); }

	/** Dt of a thing's way through the air (Most: what it falls at in the end, metres a second, at the sea). */
	inline void Through(Vec& At, Vec& Vel, double Dt, double Most, const Vec& Wind)
	{
		const Vec Air = Vel - Wind;
		const double Goes = Air.Length(), Slow = std::min(9.0 * Gee, Gee * (Goes / Most) * (Goes / Most));
		if (Goes > 1e-6) Vel = Vel - Air * std::min(1.0, Slow * Dt / Goes);
		Vel.Z -= Gee * Dt;
		At += Vel * Dt;
	}

	/** Dt more of his way, to Age, after he has let go and until he is down. The same however the frames fall, all but
	 * the last step's length. */
	inline void Step(Man& M, Vec& At, Vec& Vel, double Age, double Dt, const Vec& Wind)
	{
		const int Steps = std::clamp(static_cast<int>(std::ceil(Dt / 0.02)), 1, 400);
		const double H = Dt / Steps;
		for (int K = 0; K < Steps; ++K)
		{
			const double F = Filled(M, Age - Dt + H * (K + 1)), Air = Thin(At.Z);
			const double Body = Own(M, 1, 52.0, 58.0), Silk = Own(M, 2, 6.5, 7.5);
			// (his streamer slows him a little; then the silk that has filled holds the air, its share of it squared)
			const double Loose = F <= -1.0 ? 1.0 / (Body * Body) : Between(1.0 / (Body * Body), 1.0 / (40.0 * 40.0), std::min(1.0, F + 1.0));
			const double Most = 1.0 / std::sqrt(F <= 0.0 ? Loose : Between(Loose, 1.0 / (Silk * Silk), F * F));
			Through(At, Vel, H, Most * Air, Wind);
			if (M.bPlate) Through(M.PlateAt, M.PlateVel, H, 24.0 * Air, Wind);
		}
	}

	// ---------------------------------------------------------------------------------------------------------------
	// How he looks.

	/** The mesh of a man and his parachute: places from where he is (metres, the show's axes), the way each point faces,
	 * its colour (light, not picture values), three points a triangle and the way each triangle faces out. */
	struct Mesh
	{
		std::vector<Vec> Points, Facings, Colours, Outward;
		std::vector<int> Triangles;
		void Clear() { Points.clear(); Facings.clear(); Colours.clear(); Outward.clear(); Triangles.clear(); }
		int Add(const Vec& P, const Vec& N, const Vec& C)
		{
			Points.push_back(P); Facings.push_back(N); Colours.push_back(C);
			return static_cast<int>(Points.size()) - 1;
		}
		void Tri(int A, int B, int C, const Vec& Out)
		{
			Triangles.push_back(A); Triangles.push_back(B); Triangles.push_back(C);
			Outward.push_back(Out);
		}
		void Quad(int A, int B, int C, int D, const Vec& Out) { Tri(A, B, C, Out); Tri(A, C, D, Out); }
	};

	/** A body's own axes: the way his chest faces, his right, his head. */
	struct Frame
	{
		Vec F = Vec(1.0, 0.0, 0.0), R = Vec(0.0, -1.0, 0.0), U = Vec(0.0, 0.0, 1.0);
		Vec Of(const Vec& L) const { return F * L.X + R * L.Y + U * L.Z; }
	};
	inline Frame FrameOf(const Vec& Head, const Vec& Chest)
	{
		Frame A;
		A.U = Head.Unit();
		Vec Flat = Chest - A.U * Chest.Dot(A.U);
		if (Flat.Length() < 1e-3) Flat = std::fabs(A.U.Z) < 0.9 ? Vec(0.0, 0.0, 1.0).Cross(A.U) : Vec(1.0, 0.0, 0.0) - A.U * A.U.X;
		A.F = Flat.Unit();
		A.R = A.F.Cross(A.U);
		return A;
	}
	/** V turned by Angle about Axis (a metre long). */
	inline Vec Turned(const Vec& V, const Vec& Axis, double Angle)
	{
		const double C = std::cos(Angle), S = std::sin(Angle);
		return V * C + Axis.Cross(V) * S + Axis * (Axis.Dot(V) * (1.0 - C));
	}

	/** The twelve bones of a pose: which way each points (chest, right, head; the left side's are the right's mirrored). */
	struct Pose { Vec Bone[12]; };
	enum : int { Spine, Skull, ArmL, HandL, ArmR, HandR, ThighL, ShinL, FootL, ThighR, ShinR, FootR };
	inline Pose PoseOf(const Vec& Back, const Vec& Face, const Vec& Arm, const Vec& Hand, const Vec& Thigh, const Vec& Shin, const Vec& Foot)
	{
		auto Left = [](const Vec& V) { return Vec(V.X, -V.Y, V.Z); };
		Pose P;
		P.Bone[Spine] = Back; P.Bone[Skull] = Face;
		P.Bone[ArmR] = Arm; P.Bone[HandR] = Hand; P.Bone[ArmL] = Left(Arm); P.Bone[HandL] = Left(Hand);
		P.Bone[ThighR] = Thigh; P.Bone[ShinR] = Shin; P.Bone[FootR] = Foot;
		P.Bone[ThighL] = Left(Thigh); P.Bone[ShinL] = Left(Shin); P.Bone[FootL] = Left(Foot);
		return P;
	}
	inline Pose Between(const Pose& A, const Pose& B, double T)
	{
		Pose P;
		for (int K = 0; K < 12; ++K) P.Bone[K] = Between(A.Bone[K].Unit(), B.Bone[K].Unit(), T).Unit(B.Bone[K].Unit());
		return P;
	}

	/** How he holds himself at Age. */
	inline Pose PoseAt(const Man& M, double Age)
	{
		const Pose Climb = PoseOf(Vec(0.55, 0.0, 0.83), Vec(0.35, 0.0, 0.94), Vec(0.6, 0.45, -0.66), Vec(0.5, 0.1, -0.86), Vec(0.85, 0.2, -0.48), Vec(-0.45, 0.05, -0.89), Vec(0.8, 0.0, -0.6));
		const Pose Tuck = PoseOf(Vec(0.32, 0.0, 0.95), Vec(0.7, 0.0, 0.71), Vec(0.6, 0.35, -0.72), Vec(0.55, -0.65, 0.45), Vec(0.86, 0.16, -0.48), Vec(-0.35, 0.02, -0.94), Vec(0.6, 0.0, -0.8));
		const Pose Spread = PoseOf(Vec(-0.18, 0.0, 0.98), Vec(0.1, 0.0, 0.99), Vec(0.12, 0.88, 0.46), Vec(0.42, 0.3, 0.86), Vec(0.3, 0.36, -0.88), Vec(-0.62, 0.12, -0.77), Vec(0.1, 0.05, -0.99));
		Pose Pull = PoseOf(Vec(0.12, 0.0, 0.99), Vec(0.55, 0.0, 0.83), Vec(0.45, 0.4, -0.8), Vec(0.5, -0.82, 0.28), Vec(0.24, 0.22, -0.94), Vec(-0.58, 0.05, -0.81), Vec(0.2, 0.0, -0.98));
		Pull.Bone[ArmL] = Vec(0.2, -0.93, 0.3); Pull.Bone[HandL] = Vec(0.25, -0.55, 0.8);
		const Pose Jolt = PoseOf(Vec(-0.12, 0.0, 0.99), Vec(-0.1, 0.0, 0.99), Vec(0.35, 0.55, 0.76), Vec(0.25, 0.08, 0.96), Vec(0.82, 0.16, -0.55), Vec(0.45, 0.04, -0.89), Vec(0.9, 0.05, -0.4));
		Pose Hang = PoseOf(Vec(-0.03, 0.0, 1.0), Vec(0.22, 0.0, 0.97), Vec(0.2, 0.42, 0.88), Vec(0.12, -0.2, 0.97), Vec(0.4, 0.13, -0.9), Vec(-0.1, 0.02, -0.99), Vec(0.72, 0.1, -0.69));
		const double Since = Age - M.Left, Own1 = Own01(M.Own, 11) * Turn, Own2 = Own01(M.Own, 12) * Turn;
		if (M.Down >= 0.0)
		{
			const double On = Age - M.Down;
			if (M.bSea)
			{
				// Swimming in his vest, upright, his arms out over the water; every ten seconds or so one of them up.
				Pose Swim = PoseOf(Vec(-0.2, 0.0, 0.98), Vec(0.1, 0.0, 0.99), Vec(0.55, 0.75, -0.05), Vec(0.85, 0.2, 0.12), Vec(0.35, 0.2, -0.92), Vec(-0.3, 0.05, -0.95), Vec(0.4, 0.0, -0.9));
				const double Stroke = std::sin(On * 1.9 + Own1) * 0.28;
				Swim.Bone[ArmL] = Vec(0.55 + Stroke, -0.75, -0.05); Swim.Bone[ArmR] = Vec(0.55 - Stroke, 0.75, -0.05);
				const double Up = Smooth(1.0 - std::fabs(std::fmod(On + Own1 * 2.0, 11.0) - 5.0) / 2.2);
				Pose Waves = Swim;
				Waves.Bone[ArmR] = Vec(0.1, 0.4, 0.91); Waves.Bone[HandR] = Vec(0.05, 0.55 * std::sin(On * 5.5), 0.9);
				return Between(Swim, Waves, Up);
			}
			// Down on one knee as he lands, then up on his feet, looking about him.
			const Pose Kneel = PoseOf(Vec(0.5, 0.0, 0.86), Vec(0.6, 0.0, 0.8), Vec(0.4, 0.4, -0.82), Vec(0.6, 0.1, -0.8), Vec(0.85, 0.15, -0.5), Vec(-0.6, 0.05, -0.8), Vec(0.6, 0.0, -0.8));
			const Pose Stand = PoseOf(Vec(0.04, 0.0, 1.0), Vec(0.05, 0.0, 1.0), Vec(0.02, 0.2, -0.98), Vec(0.22, 0.06, -0.97), Vec(0.05, 0.1, -0.99), Vec(-0.04, 0.03, -1.0), Vec(0.96, 0.15, -0.25));
			return On < 0.7 ? Between(Hang, Kneel, Smooth(On / 0.7)) : Between(Kneel, Stand, Smooth((On - 3.0) / 2.0));
		}
		if (M.bHeld) return Climb;
		const double Pulls = M.Opens - OpenS;
		if (Age < M.Opens - FillS - 0.1)
		{
			Pose Falls = Between(M.By == Way::Side ? Climb : Tuck, Spread, Smooth((Since - 0.15) / 0.6));
			// (his arms and legs beat about in the wind of his fall)
			const double Beat = Smooth((Since - 0.3) / 0.5) * 0.3;
			Falls.Bone[ArmL] += Vec(0.3, 0.1, 0.5) * (Beat * std::sin(Age * 7.1 + Own1));
			Falls.Bone[ArmR] += Vec(0.35, 0.1, 0.5) * (Beat * std::sin(Age * 6.3 + Own2));
			Falls.Bone[ThighL] += Vec(0.7, 0.0, 0.0) * (Beat * std::sin(Age * 5.2 + Own2));
			Falls.Bone[ThighR] += Vec(0.7, 0.0, 0.0) * (Beat * std::sin(Age * 4.7 + Own1));
			return Between(Falls, Pull, Smooth((Age - (Pulls - 0.35)) / 0.35));
		}
		// (his legs hang and swing a little of themselves; now and then he looks about)
		Hang.Bone[ThighL].X += 0.16 * std::sin(Age * 1.3 + Own1); Hang.Bone[ThighR].X += 0.16 * std::sin(Age * 1.1 + Own2);
		Hang.Bone[ShinL].X += 0.12 * std::sin(Age * 1.6 + Own2); Hang.Bone[ShinR].X += 0.12 * std::sin(Age * 1.45 + Own1);
		Hang.Bone[Skull].Y += 0.35 * std::sin(Age * 0.45 + Own1);
		const double Full = Age - M.Opens;
		return Full < 0.1 ? Between(Pull, Jolt, Smooth((Full + FillS + 0.1) / FillS)) : Between(Jolt, Hang, Smooth((Full - 0.1) / 1.6));
	}

	/** Where he looks to be: his harness's place from the show's (metres), his body's axes, the way his lines pull, and
	 * where they gather and his canopy's hem's middle lie from the show's place. */
	struct Stance
	{
		Vec Harness;
		Frame Body;
		Vec Up = Vec(0.0, 0.0, 1.0);
		Vec Gather, Hem;
	};
	inline Stance StanceAt(const Man& M, const Vec& Vel, double Age, const Vec& Wind)
	{
		Stance S;
		const double Since = std::max(0.0, Age - M.Left), F = Filled(M, Age), Own1 = Own01(M.Own, 21) * Turn;
		// (turning over as he falls, slower as he spreads out)
		const double Over = M.bHeld ? 0.0 : M.Turning * (Since < 1.0 ? Since : 1.0 + (Since - 1.0) * 0.6);
		const Frame Free = FrameOf(Turned(M.Head, M.About, Over), Turned(M.Chest, M.About, Over));
		if (M.bHeld || F <= -1.0) { S.Body = Free; return S; }
		// His lines lie along the air's way past him; once he is with the wind, straight up. He swings under his canopy,
		// about its middle, so that it is he who moves.
		const Vec Along = M.Down >= 0.0 ? Vec(0.0, 0.0, 1.0) : ((Wind - Vel) + Vec(0.0, 0.0, 0.5)).Unit();
		const double Full = Age - M.Opens;
		Vec Pull = Along;
		if (Full > 0.0 && M.Down < 0.0)
		{
			const double Wide = Smooth(Full / 1.2) * (5.0 + 9.0 * std::exp(-Full / 14.0)) * Turn / 360.0;
			const Vec Line = Vec(std::cos(Own1), std::sin(Own1), 0.0), Cross(-Line.Y, Line.X, 0.0);
			Pull = Turned(Pull, Line, Wide * std::sin(Full * Turn / 4.1));
			Pull = Turned(Pull, Cross, Wide * 0.4 * std::sin(Full * Turn / 4.6 + Own1));
		}
		S.Up = Pull;
		const double Whole = LinesLong + 1.0;
		S.Harness = (Along - Pull) * (Whole * Smooth(Full / 0.6));
		const double Facing = Own1 + Own(M, 22, 0.8, 2.6) * (1.0 - std::exp(-std::max(0.0, Full) / 5.0)) + std::max(0.0, Full) * Own(M, 23, -0.07, 0.07);
		const Frame Hangs = FrameOf(Pull, Vec(std::cos(Facing), std::sin(Facing), 0.0));
		const double Caught = Smooth((F + 0.8) / 1.0);
		S.Body = Caught >= 1.0 ? Hangs : FrameOf(Between(Free.U, Hangs.U, Caught) + Hangs.U * 0.02, Between(Free.F, Hangs.F, Caught) + Hangs.F * 0.02);
		if (M.Down >= 0.0) S.Body = FrameOf(Between(M.bSea ? Vec(-0.25 * std::cos(Facing), -0.25 * std::sin(Facing), 1.0) : Vec(0.0, 0.0, 1.0), Hangs.U, 0.0), Hangs.F);
		// (his lines pay out: the streamer runs up them in StreamS)
		const double Paid = F < 0.0 ? Smooth(F + 1.0) : 1.0;
		S.Gather = S.Harness + Pull * (RiserLong * Paid);
		S.Hem = S.Harness + Pull * (LinesLong * Paid);
		return S;
	}

	/** How much of all this is worth making: by how far off he is as the picture has it (metres; a long lens brings him
	 * nearer): how many sides a limb has, how many points round and rings his canopy has, and how many of its lines. */
	struct Finish
	{
		int Sides = 4, Round = 6, Rings = 2, Lines = 0;
		int Level = 4;
		double Cord = 0.0;
	};
	inline Finish FinishAt(double Away)
	{
		Finish F;
		if (Away < 60.0) F = Finish{ 10, Gores * 2, 10, 24, 0, 0.0 };
		else if (Away < 160.0) F = Finish{ 7, Gores * 2, 8, 24, 1, 0.0 };
		else if (Away < 500.0) F = Finish{ 5, Gores, 6, 12, 2, 0.0 };
		else if (Away < 1500.0) F = Finish{ 4, 12, 4, 6, 3, 0.0 };
		else F = Finish{ 3, 8, 3, 0, 4, 0.0 };
		// (a cord is thinner than any point of the picture: as wide as it takes to be seen, faint, and no wider)
		F.Cord = std::clamp(Away * 0.00016, 0.004, 0.04);
		return F;
	}

	/** Shapes: a tube of rings with its ends rounded, a cord, a box. */
	struct Ring { Vec C; double A = 0.1, B = 0.1; };
	inline void Tube(Mesh& M, const Ring* Rings, int N, const Vec& SideWay, const Vec& Paint, int Sides, double Shade = 0.0)
	{
		const int First = static_cast<int>(M.Points.size());
		for (int K = 0; K < N; ++K)
		{
			const Vec Along = (Rings[std::min(K + 1, N - 1)].C - Rings[std::max(K - 1, 0)].C).Unit();
			const Vec S = (SideWay - Along * SideWay.Dot(Along)).Unit(Along.Cross(Vec(0.3, 0.5, 0.8)).Unit()), F = S.Cross(Along);
			for (int J = 0; J < Sides; ++J)
			{
				const double At = Turn * (J + 0.5) / Sides, C = std::cos(At), Sn = std::sin(At);
				const Vec Out = S * (C / std::max(1e-3, Rings[K].A)) + F * (Sn / std::max(1e-3, Rings[K].B));
				const double End = K == 0 ? -1.0 : K == N - 1 ? 1.0 : 0.0;
				M.Add(Rings[K].C + S * (C * Rings[K].A) + F * (Sn * Rings[K].B), (Out.Unit() + Along * (End * 0.8)).Unit(), Paint * (1.0 - Shade * (0.5 + 0.5 * Sn)));
			}
		}
		for (int K = 0; K + 1 < N; ++K)
		{
			for (int J = 0; J < Sides; ++J)
			{
				const int A = First + K * Sides + J, B = First + K * Sides + (J + 1) % Sides;
				const Vec Out = M.Facings[static_cast<size_t>(A)] + M.Facings[static_cast<size_t>(B + Sides)];
				M.Quad(A, B, B + Sides, A + Sides, Out);
			}
		}
	}
	/** A limb from A to B, Ra thick at A and Rb at B, both ends round. */
	inline void Limb(Mesh& M, const Vec& A, const Vec& B, double Ra, double Rb, const Vec& Side, const Vec& Paint, int Sides)
	{
		const Vec Way = (B - A).Unit();
		const Ring R[6] = { { A - Way * (Ra * 0.85), Ra * 0.35, Ra * 0.35 }, { A - Way * (Ra * 0.45), Ra * 0.85, Ra * 0.85 }, { A + Way * (Ra * 0.2), Ra, Ra },
			{ B - Way * (Rb * 0.2), Rb, Rb }, { B + Way * (Rb * 0.45), Rb * 0.85, Rb * 0.85 }, { B + Way * (Rb * 0.85), Rb * 0.35, Rb * 0.35 } };
		if (Sides > 5) Tube(M, R, 6, Side, Paint, Sides);
		else Tube(M, R + 1, 4, Side, Paint, Sides);
	}
	inline void Cord(Mesh& M, const Vec& A, const Vec& B, double R, const Vec& Paint)
	{
		const Vec Way = (B - A).Unit(), S = Way.Cross(std::fabs(Way.Z) < 0.9 ? Vec(0.0, 0.0, 1.0) : Vec(1.0, 0.0, 0.0)).Unit(), F = S.Cross(Way);
		const int First = static_cast<int>(M.Points.size());
		for (int J = 0; J < 3; ++J)
		{
			const Vec Out = S * std::cos(Turn * J / 3.0) + F * std::sin(Turn * J / 3.0);
			M.Add(A + Out * R, Out, Paint);
			M.Add(B + Out * R, Out, Paint);
		}
		for (int J = 0; J < 3; ++J)
		{
			const int P = First + J * 2, Q = First + ((J + 1) % 3) * 2;
			M.Quad(P, Q, Q + 1, P + 1, M.Facings[static_cast<size_t>(P)] + M.Facings[static_cast<size_t>(Q)]);
		}
	}
	inline void Box(Mesh& M, const Vec& C, const Vec& X, const Vec& Y, const Vec& Z, const Vec& Paint)
	{
		const Vec Ax[3] = { X, Y, Z };
		for (int K = 0; K < 3; ++K)
		{
			for (const double S : { -1.0, 1.0 })
			{
				const Vec N = (Ax[K] * S).Unit(), P = Ax[(K + 1) % 3], Q = Ax[(K + 2) % 3], At = C + Ax[K] * S;
				const int A = M.Add(At - P - Q, N, Paint), B = M.Add(At + P - Q, N, Paint), D = M.Add(At + P + Q, N, Paint), E = M.Add(At - P + Q, N, Paint);
				M.Quad(A, B, D, E, N);
			}
		}
	}

	/** What each nation's airmen wear (light values): suit, jacket, collar, helmet, life vest, boots. */
	struct Cloth { Vec Suit, Jacket, Collar, Helmet, Vest, Boots; };
	inline Cloth ClothOf(Dress D, bool bPilot)
	{
		const Vec Yellow(0.62, 0.36, 0.03);
		switch (D)
		{
		case Dress::American: return bPilot ? Cloth{ Vec(0.16, 0.14, 0.085), Vec(0.105, 0.058, 0.032), Vec(0.10, 0.055, 0.03), Vec(0.115, 0.06, 0.03), Yellow, Vec(0.075, 0.045, 0.028) }
			: Cloth{ Vec(0.115, 0.072, 0.045), Vec(0.105, 0.06, 0.036), Vec(0.50, 0.42, 0.29), Vec(0.10, 0.055, 0.03), Yellow, Vec(0.05, 0.035, 0.026) };
		case Dress::British: return Cloth{ Vec(0.075, 0.088, 0.115), Vec(0.115, 0.068, 0.04), Vec(0.42, 0.33, 0.21), Vec(0.085, 0.048, 0.028), Yellow, Vec(0.03, 0.026, 0.024) };
		case Dress::German: return Cloth{ Vec(0.15, 0.155, 0.15), Vec(0.105, 0.115, 0.13), Vec(0.085, 0.06, 0.042), Vec(0.075, 0.046, 0.03), Vec(0.55, 0.33, 0.04), Vec(0.035, 0.03, 0.028) };
		case Dress::Japanese: return Cloth{ Vec(0.13, 0.095, 0.05), Vec(0.13, 0.095, 0.05), Vec(0.17, 0.10, 0.055), Vec(0.10, 0.056, 0.03), Vec(0.17, 0.16, 0.075), Vec(0.05, 0.035, 0.025) };
		case Dress::Soviet: return Cloth{ Vec(0.105, 0.105, 0.06), Vec(0.09, 0.062, 0.042), Vec(0.13, 0.075, 0.042), Vec(0.08, 0.05, 0.032), Vec(0.12, 0.10, 0.06), Vec(0.04, 0.03, 0.026) };
		default: return Cloth{ Vec(0.14, 0.13, 0.10), Vec(0.10, 0.065, 0.042), Vec(0.12, 0.08, 0.05), Vec(0.09, 0.055, 0.034), Yellow, Vec(0.05, 0.04, 0.032) };
		}
	}

	/** The man himself: his body from his bones, his jacket, helmet, vest, harness, pack and boots. */
	inline void DrawMan(Mesh& Out, const Man& M, double Age, const Stance& S, const Finish& F)
	{
		const Frame& B = S.Body;
		const Cloth C = ClothOf(M.Wears, M.bPilot);
		if (F.Level >= 4)
		{
			Limb(Out, S.Harness - B.U * 0.75, S.Harness + B.U * 0.7, 0.13, 0.2, B.R, C.Jacket, F.Sides);
			return;
		}
		const Pose P = PoseAt(M, Age);
		auto Bone = [&](int K) { return B.Of(P.Bone[K].Unit()); };
		// (his harness, where the show has him, is at the top of his hips)
		const Vec Hips = S.Harness - B.U * 0.08, Back = Bone(Spine), Neck = Hips + Back * 0.56, Skulls = Bone(Skull), Chest = Hips + Back * 0.36;
		const Vec Fore = (B.F - Back * B.F.Dot(Back)).Unit(), Right = Fore.Cross(Back).Unit();
		const Vec Crown = Neck + Skulls * 0.17;
		const int N = F.Sides;
		{
			const Ring Trunk[7] = { { Hips - Back * 0.13, 0.10, 0.08 }, { Hips - Back * 0.05, 0.175, 0.135 }, { Hips + Back * 0.10, 0.17, 0.13 }, { Hips + Back * 0.28, 0.205, 0.15 },
				{ Hips + Back * 0.44, 0.215, 0.145 }, { Hips + Back * 0.53, 0.15, 0.115 }, { Hips + Back * 0.60, 0.07, 0.07 } };
			Tube(Out, Trunk, 7, Right, C.Jacket, N + (F.Level < 2 ? 2 : 0));
		}
		{
			const Ring Head[6] = { { Neck + Skulls * 0.03, 0.06, 0.065 }, { Neck + Skulls * 0.09, 0.088, 0.10 }, { Neck + Skulls * 0.17, 0.10, 0.118 }, { Neck + Skulls * 0.235, 0.092, 0.108 },
				{ Neck + Skulls * 0.28, 0.06, 0.072 }, { Neck + Skulls * 0.30, 0.02, 0.025 } };
			Tube(Out, Head, 6, Right, C.Helmet, N);
		}
		const double Fat = M.By == Way::Side ? 0.94 : 1.08; // (a bomber's crew in sheepskin)
		struct Joint { Vec A, B, C; };
		Joint Arms[2], Legs[2];
		for (int K = 0; K < 2; ++K)
		{
			const double Side = K == 0 ? -1.0 : 1.0;
			const Vec Shoulder = Hips + Back * 0.47 + Right * (Side * 0.2), Hip = Hips - Back * 0.05 + Right * (Side * 0.095);
			const Vec Elbow = Shoulder + Bone(K == 0 ? ArmL : ArmR) * 0.29, Wrist = Elbow + Bone(K == 0 ? HandL : HandR) * 0.26;
			const Vec Knee = Hip + Bone(K == 0 ? ThighL : ThighR) * 0.43, Ankle = Knee + Bone(K == 0 ? ShinL : ShinR) * 0.40;
			Arms[K] = Joint{ Shoulder, Elbow, Wrist };
			Legs[K] = Joint{ Hip, Knee, Ankle };
			Limb(Out, Shoulder, Elbow, 0.074 * Fat, 0.06 * Fat, Fore, C.Jacket, N);
			Limb(Out, Elbow, Wrist, 0.06 * Fat, 0.046 * Fat, Fore, C.Jacket * 0.95, N);
			Limb(Out, Hip, Knee, 0.098 * Fat, 0.072 * Fat, Fore, C.Suit, N);
			Limb(Out, Knee, Ankle, 0.072 * Fat, 0.056 * Fat, Fore, C.Suit * 0.93, N);
			if (F.Level > 2) continue;
			const Vec Toe = Bone(K == 0 ? FootL : FootR);
			Limb(Out, Knee + (Ankle - Knee) * 0.5, Ankle + (Ankle - Knee).Unit() * 0.03, 0.078 * Fat, 0.066 * Fat, Fore, C.Boots, N);
			Limb(Out, Ankle + Toe * -0.02 + (Ankle - Knee).Unit() * 0.05, Ankle + Toe * 0.19 + (Ankle - Knee).Unit() * 0.05, 0.055, 0.045, Fore, C.Boots, N);
			const Vec Hand = Bone(K == 0 ? HandL : HandR);
			Limb(Out, Wrist + Hand * 0.03, Wrist + Hand * 0.12, 0.046, 0.036, Fore, C.Boots * 1.25, N);
		}
		if (F.Level > 2) return;
		// (his vest: two full pads down his chest and one round his neck; it is what shows of him from far off)
		const bool bFull = M.Down >= 0.0 && M.bSea;
		const double Fill = bFull ? 1.35 : 1.0;
		for (const double Side : { -1.0, 1.0 })
		{
			Limb(Out, Chest + Fore * 0.135 + Right * (Side * 0.075) - Back * 0.14, Chest + Fore * 0.14 + Right * (Side * 0.085) + Back * 0.15, 0.056 * Fill, 0.062 * Fill, Fore, C.Vest, N);
		}
		if (F.Level > 1) return;
		Limb(Out, Neck - Back * 0.02 - Right * 0.10 - Fore * 0.03, Neck - Back * 0.02 + Right * 0.10 - Fore * 0.03, 0.062 * Fill, 0.062 * Fill, Fore, C.Collar, N);
		// His face, and his goggles up on his helmet.
		const Vec Looks = (Fore - Skulls * Fore.Dot(Skulls)).Unit();
		{
			const Ring Face[4] = { { Neck + Skulls * 0.055 + Looks * 0.055, 0.03, 0.03 }, { Neck + Skulls * 0.10 + Looks * 0.058, 0.058, 0.055 }, { Neck + Skulls * 0.165 + Looks * 0.060, 0.064, 0.063 },
				{ Neck + Skulls * 0.205 + Looks * 0.056, 0.05, 0.05 } };
			Tube(Out, Face, 4, Right, Vec(0.46, 0.27, 0.185), N);
		}
		Limb(Out, Crown + Skulls * 0.055 + Looks * 0.10 - Right * 0.045, Crown + Skulls * 0.055 + Looks * 0.10 + Right * 0.045, 0.026, 0.026, Fore, Vec(0.03, 0.032, 0.035), N);
		// His harness: over his shoulders, across his chest, round his thighs; the pack, square until he pulls, then
		// open and empty.
		const Vec Web(0.42, 0.38, 0.27);
		const bool bPacked = Filled(M, Age) <= -0.7;
		for (const double Side : { -1.0, 1.0 })
		{
			const int K = Side < 0.0 ? 0 : 1;
			Cord(Out, Hips + Fore * 0.15 + Right * (Side * 0.13), Hips + Back * 0.50 + Fore * 0.10 + Right * (Side * 0.135), 0.017, Web);
			Cord(Out, Hips + Back * 0.50 + Fore * 0.10 + Right * (Side * 0.135), Hips + Back * 0.50 - Fore * 0.13 + Right * (Side * 0.12), 0.017, Web);
			Cord(Out, Hips + Back * 0.50 - Fore * 0.13 + Right * (Side * 0.12), Hips - Fore * 0.14 + Right * (Side * 0.06), 0.017, Web);
			const Vec Th = Legs[K].A + (Legs[K].B - Legs[K].A) * 0.22, Al = (Legs[K].B - Legs[K].A).Unit(), Tf = (Fore - Al * Fore.Dot(Al)).Unit(), Tr = Tf.Cross(Al);
			Vec Last = Th + Tr * 0.105;
			for (int J = 1; J <= 6; ++J)
			{
				const Vec Next = Th + Tr * (0.105 * std::cos(Turn * J / 6.0)) + Tf * (0.105 * std::sin(Turn * J / 6.0));
				Cord(Out, Last, Next, 0.015, Web);
				Last = Next;
			}
		}
		Cord(Out, Chest + Fore * 0.165 - Right * 0.13, Chest + Fore * 0.165 + Right * 0.13, 0.017, Web);
		// (bombers' crews clip theirs to their chests, a fighter's pilot sits on his)
		const Vec Canvas(0.17, 0.16, 0.10);
		const double Deep = bPacked ? 0.075 : 0.02;
		if (M.bPilot || M.By == Way::Side) Box(Out, Hips - Back * 0.12 - Fore * (0.10 + Deep), Right * 0.18, Fore * Deep, Back * 0.17, Canvas);
		else Box(Out, Chest - Back * (bPacked ? 0.05 : 0.16) + Fore * (0.17 + Deep), Right * (bPacked ? 0.19 : 0.12), Fore * Deep, Back * (bPacked ? 0.11 : 0.09), Canvas);
		if (M.Down < 0.0 && Filled(M, Age) > -1.0)
		{
			for (const double Side : { -1.0, 1.0 })
			{
				const Vec Ring_ = Hips + Back * 0.50 + Fore * 0.06 + Right * (Side * 0.14);
				for (const double Way_ : { -1.0, 1.0 }) Cord(Out, Ring_, S.Gather + Right * (Side * 0.19) + Fore * (Way_ * 0.07), 0.016, Web);
			}
		}
	}

	/** His canopy's outline from crown to hem at how full it is: how far out from its middle and how far under its crown
	 * (metres) each of Rings + 1 rings lies. Its silk is as long from crown to hem at every stage: it fills from its
	 * crown down, a ball of air over a neck that opens. */
	inline void Outline(double Full, int Rings, double* Wide, double* Under)
	{
		constexpr int Sub = 5;
		const double So = std::clamp(Full, 0.02, 1.0), Neck = Between(0.17, MouthWide, std::pow(So, 1.6));
		double R = 0.0, Z = 0.0;
		Wide[0] = 0.0; Under[0] = 0.0;
		const int N = Rings * Sub;
		for (int K = 0; K < N; ++K)
		{
			const double At = (K + 0.5) / N, Long = SilkLong / N;
			const double Lean = At < So ? 1.85 * std::pow(At / So, 1.5) : R > Neck ? 2.35 : 1.5707963;
			R += std::cos(Lean) * Long;
			Z += std::sin(Lean) * Long;
			if (At >= So) R = std::max(R, Neck);
			if ((K + 1) % Sub == 0) { Wide[(K + 1) / Sub] = std::max(0.02, R); Under[(K + 1) / Sub] = Z; }
		}
	}

	/** His canopy and its lines. Sun: the way to the sun. */
	inline void DrawSilk(Mesh& Out, const Man& M, double Age, const Stance& S, const Finish& F, const Vec& Sun, const Vec& Wind)
	{
		const double Fill = Filled(M, Age);
		if (Fill <= -1.0) return;
		constexpr int MostRings = 10, MostRound = Gores * 2;
		double Wide[MostRings + 1], Under[MostRings + 1];
		const double Full = Age - M.Opens;
		Outline(std::max(0.0, Fill), F.Rings, Wide, Under);
		// (it springs past its size as it fills, and breathes)
		const double Breath = Full < 0.0 ? 1.0 : 1.0 + 0.075 * std::exp(-Full / 1.3) * std::cos(Full * Turn * 0.95) + 0.012 * std::sin(Full * 3.1 + Own01(M.Own, 31) * Turn);
		const double Loose = 1.0 - std::clamp(Fill, 0.0, 1.0);
		const Frame A = FrameOf(S.Up, Vec(std::cos(Own01(M.Own, 32) * Turn), std::sin(Own01(M.Own, 32) * Turn), 0.0));
		const double Deep = Under[F.Rings];
		const bool bGores = F.Round >= Gores * 2;
		const double Fallen = M.Down >= 0.0 ? (Age - M.Down) / 4.5 : 0.0;
		const Vec Blows = Vec(Wind.X, Wind.Y, 0.0).Unit(Vec(1.0, 0.0, 0.0)), Beside(-Blows.Y, Blows.X, 0.0);
		const double Sinks = M.bSea ? std::max(0.0, Age - M.Down - 70.0) * 0.012 : 0.0;
		Vec At[MostRings + 1][MostRound];
		for (int K = 0; K <= F.Rings; ++K)
		{
			const double Share = static_cast<double>(K) / F.Rings;
			for (int J = 0; J < F.Round; ++J)
			{
				const double Way_ = Turn * J / F.Round;
				const bool bMid = bGores && (J & 1);
				const uint32_t Gore = static_cast<uint32_t>(J * Gores / F.Round);
				double R = Wide[K] * Breath, Z = Deep - Under[K] / Breath;
				if (bGores)
				{
					// (between two lines the silk bulges out, and its hem rides up; before it fills it lies in folds)
					R *= bMid ? 1.0 + 0.05 * Share + 0.42 * Loose * Share : 1.0 - 0.015 * Share - 0.4 * Loose * Share;
					if (bMid) Z += 0.11 * Share * Share * Share;
				}
				R *= 1.0 + Loose * 0.35 * (Own01(M.Own, 40 + Gore) - 0.5);
				// (its hem flutters: hard as it streams, hardly at all once it is full)
				const double Shakes = (0.02 + 0.13 * Loose) * Share * std::sin(Age * (6.0 + 13.0 * Loose) + Way_ * 3.0 + Own01(M.Own, 33) * Turn);
				Vec P = S.Hem + A.F * (std::cos(Way_) * R) + A.R * (std::sin(Way_) * R) + A.U * Z + (A.F * std::cos(Way_ + 1.0) + A.R * std::sin(Way_ + 1.0)) * Shakes;
				if (Fallen > 0.0)
				{
					// Down: it falls in downwind of him and lies, longer than wide, in low folds; on the sea it fills
					// with water and goes under in the end.
					const double Own2 = Own01(M.Own, 34) * Turn, Own3 = Own01(M.Own, 35) * Turn;
					const double Ragged = 1.0 + 0.13 * std::sin(Way_ * 2.0 + Own2) + 0.09 * std::sin(Way_ * 5.0 + Own3) + 0.16 * (Own01(M.Own, 90 + Gore) - 0.5);
					const double Along = std::cos(Way_) * Share * 3.0 * Ragged * 1.35, Across = std::sin(Way_) * Share * 3.0 * Ragged * 0.8;
					// (long folds down the wind, bowed, a few across them where it bunched)
					const double Fold = std::pow(0.5 + 0.5 * std::sin(Across * 4.6 + 0.7 * std::sin(Along * 0.9 + Own3) + Own2), 2.0), Bunch = std::pow(0.5 + 0.5 * std::sin(Along * 2.1 + Across * 0.8 + Own3), 3.0);
					const double Lift = 0.04 + ((M.bSea ? 0.10 : 0.26) * Fold + (M.bSea ? 0.06 : 0.20) * Bunch) * (1.0 - 0.75 * Share * Share) - Sinks + (M.bSea ? 0.06 * std::sin(Age * 1.4 + Along) : 0.0);
					const Vec Lies = Blows * (6.4 + Along) + Beside * Across + Vec(0.0, 0.0, Lift + (M.bSea ? 0.35 : -0.9));
					const double Far = std::clamp((P - S.Hem).Dot(Blows) / 3.0, -1.0, 1.0);
					P = Between(P, Lies, Smooth(Fallen * 1.35 - 0.18 * (1.0 - Far)));
				}
				At[K][J] = P;
			}
		}
		// Its points twice over: the silk seen from outside, and from under it, where the sun comes through.
		const double White = Own(M, 37, 0.70, 0.80);
		const Vec Silk = Vec(White, White * 0.975, White * Own(M, 38, 0.87, 0.93));
		const int First = static_cast<int>(Out.Points.size());
		for (const bool bUnder : { false, true })
		{
			for (int K = 0; K <= F.Rings; ++K)
			{
				for (int J = 0; J < F.Round; ++J)
				{
					const Vec Round_ = At[K][(J + 1) % F.Round] - At[K][(J + F.Round - 1) % F.Round];
					const Vec Down_ = At[std::min(K + 1, F.Rings)][J] - At[std::max(K - 1, 0)][J];
					const Vec Away = K == 0 ? A.U : A.F * std::cos(Turn * J / F.Round) + A.R * std::sin(Turn * J / F.Round) + A.U * 0.6;
					Vec N = Fallen > 0.6 && K > 0 ? Round_.Cross(Down_).Unit(Vec(0.0, 0.0, 1.0)) : K == 0 ? A.U : Round_.Cross(Down_).Unit(A.U);
					if (N.Dot(Fallen > 0.6 ? Vec(0.0, 0.0, 1.0) : Away) < 0.0) N = -N;
					// (thin silk lets half the sun through: from under it the sunlit half glows, and the half turned from the
					// sun is lit through the other)
					const double Lit = std::max(0.0, N.Dot(Sun));
					const Vec Shows = Fallen > 0.6 ? N : bUnder ? (-N * 0.45 + Sun * (0.15 + 0.75 * Lit)).Unit(-N) : (N + Sun * 0.6).Unit(N);
					const double Seam = bGores ? (J & 1 ? 1.0 : 0.80) : 1.0;
					const double Panel = 1.0 - 0.05 * Own01(M.Own, 70 + static_cast<uint32_t>(J * Gores / F.Round));
					const double Edge = K == F.Rings ? 0.82 : K == 0 ? 0.7 : 1.0;
					const Vec Paint = Silk * (Seam * Panel * Edge * (M.bSea && Fallen > 0.0 ? Between(1.0, 0.72, Smooth(Fallen)) : 1.0));
					Out.Add(At[K][J], Shows, bUnder ? Vec(Paint.X * 0.80, Paint.Y * 0.77, Paint.Z * 0.70) : Paint);
				}
			}
		}
		const int Whole = (F.Rings + 1) * F.Round;
		for (int K = 0; K < F.Rings; ++K)
		{
			for (int J = 0; J < F.Round; ++J)
			{
				const int P = First + K * F.Round + J, Q = First + K * F.Round + (J + 1) % F.Round;
				const Vec Mid = (At[K][J] + At[K][(J + 1) % F.Round] + At[K + 1][J] + At[K + 1][(J + 1) % F.Round]) * 0.25;
				Vec N = (At[K + 1][(J + 1) % F.Round] - At[K][J]).Cross(At[K + 1][J] - At[K][(J + 1) % F.Round]).Unit(A.U);
				const Vec Middle = Fallen > 0.6 ? Mid - Vec(0.0, 0.0, 1.0) : S.Hem;
				if (N.Dot(Mid - Middle) < 0.0) N = -N;
				if (K > 0) Out.Tri(P, Q, Q + F.Round, N);
				Out.Tri(P, Q + F.Round, P + F.Round, N);
				if (K > 0) Out.Tri(P + Whole, Q + Whole, Q + F.Round + Whole, -N);
				Out.Tri(P + Whole, Q + F.Round + Whole, P + F.Round + Whole, -N);
			}
		}
		// Its lines, from its seams to where they gather over his shoulders; down, back to where he is.
		if (F.Lines > 0)
		{
			const Vec Cords(0.33, 0.32, 0.27);
			const Vec To = M.Down >= 0.0 ? S.Harness : S.Gather;
			const int Every = std::max(1, F.Round / F.Lines);
			for (int J = 0; J < F.Round; J += Every)
			{
				if (M.Down >= 0.0 && (J / Every) % 3 != 0) continue;
				const Vec End = At[F.Rings][J];
				const Vec Quarter = M.Down >= 0.0 ? Vec() : S.Body.R * ((End - S.Hem).Dot(S.Body.R) >= 0.0 ? 0.19 : -0.19) + S.Body.F * ((End - S.Hem).Dot(S.Body.F) >= 0.0 ? 0.07 : -0.07);
				Cord(Out, To + Quarter, End, F.Cord, Cords);
			}
		}
		// The small chute that draws it out, over it while it streams.
		if (F.Level < 3 && Fill < 0.35)
		{
			const Vec Top = S.Hem + A.U * (Deep + 1.1);
			const Ring Small[4] = { { Top, 0.34, 0.34 }, { Top + A.U * 0.13, 0.31, 0.31 }, { Top + A.U * 0.24, 0.2, 0.2 }, { Top + A.U * 0.29, 0.03, 0.03 } };
			Tube(Out, Small, 4, A.R, Silk * 0.9, std::max(5, F.Sides));
			Cord(Out, S.Hem + A.U * Deep, Top, F.Cord * 1.3, Vec(0.33, 0.32, 0.27));
		}
	}

	/** The hood or the door he let go, tumbling away behind her, for its first seconds. */
	inline void DrawPlate(Mesh& Out, const Man& M, const Vec& From, double Age, const Finish& F)
	{
		if (!M.bPlate || F.Level > 2 || Age - M.Left > 9.0) return;
		const Vec At = M.PlateAt - From;
		const double Spins = (Age - M.Left) * Own(M, 51, 5.0, 9.0) + Own01(M.Own, 52) * Turn;
		const Vec Axis = Vec(Own(M, 53, -1.0, 1.0), Own(M, 54, -1.0, 1.0), Own(M, 55, -0.6, 0.6)).Unit();
		const Vec X = Turned(M.Chest.Unit(), Axis, Spins), Y = Turned(M.Head.Cross(M.Chest).Unit(Vec(0.0, 1.0, 0.0)), Axis, Spins), Z = X.Cross(Y);
		if (M.By != Way::Side)
		{
			Box(Out, At, X * 0.42, Y * 0.36, Z * 0.025, Vec(0.115, 0.12, 0.09));
			return;
		}
		// (a hood: three hoops and three rails with panes between them)
		const Vec Metal(0.10, 0.105, 0.09), Pane(0.34, 0.40, 0.43);
		constexpr int Bend = 6;
		Vec P[3][Bend + 1];
		for (int K = 0; K < 3; ++K)
		{
			for (int J = 0; J <= Bend; ++J)
			{
				const double Way_ = Turn * 0.5 * J / Bend;
				P[K][J] = At + X * ((K - 1) * 0.42) + Y * (std::cos(Way_) * 0.34) + Z * (std::sin(Way_) * (K == 1 ? 0.36 : 0.30));
				if (J > 0) Cord(Out, P[K][J - 1], P[K][J], 0.018, Metal);
			}
		}
		for (int K = 0; K + 1 < 3; ++K)
		{
			for (int J = 0; J < Bend; ++J)
			{
				const Vec N = (P[K][J + 1] - P[K][J]).Cross(P[K + 1][J] - P[K][J]).Unit();
				for (const double Side : { -1.0, 1.0 })
				{
					const Vec Nn = N * Side;
					const int A = Out.Add(P[K][J], Nn, Pane), B = Out.Add(P[K][J + 1], Nn, Pane), C = Out.Add(P[K + 1][J + 1], Nn, Pane), D = Out.Add(P[K + 1][J], Nn, Pane);
					Out.Quad(A, B, C, D, Nn);
				}
				if (J % 3 == 0) Cord(Out, P[K][J], P[K + 1][J], 0.018, Metal);
			}
			Cord(Out, P[K][Bend], P[K + 1][Bend], 0.018, Metal);
		}
	}

	/** Everything of him, into Out (from his place At, metres, the show's axes). Away: how far off he looks to be; Sun: the
	 * way to the sun. */
	inline void Draw(Mesh& Out, const Man& M, const Vec& At, const Vec& Vel, double Age, double Away, const Vec& Sun, const Vec& Wind)
	{
		const Finish F = FinishAt(Away);
		Stance S = StanceAt(M, Vel, Age, Wind);
		if (M.Down >= 0.0 && M.bSea) S.Harness.Z += 0.07 * std::sin(Age * 1.4 + Own01(M.Own, 61) * Turn);
		DrawMan(Out, M, Age, S, F);
		DrawSilk(Out, M, Age, S, F, Sun, Wind);
		DrawPlate(Out, M, At, Age, F);
	}
}
