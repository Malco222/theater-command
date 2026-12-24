#pragma once

// A stage's ground as the scene has it, for the cloud's tests: Content/Data/Stages/<key>.json read as AAirStage::ReadStage
// reads it, painted by the same painter with the same arguments (AAirStage::BuildGround), its runways and its sun.

#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace StageGround
{
	struct Strip
	{
		std::string Name;
		double E = 0.0, N = 0.0, Heading = 0.0, Long = 0.0, Z = 0.0; // stage metres; the compass heading, radians
	};
	struct Stage
	{
		std::vector<AirGround::Drawn> Painted;
		std::vector<std::string> Names;
		std::vector<AirGround::Rgb8> Palette;
		std::vector<Strip> Runways;
		double SunAzimuth = 0.0, SunElevation = 0.0; // radians
	};

	inline bool Read(const std::string& Path, double AimX, double AimY, Stage& Out)
	{
		std::string Text, Why;
		LandJson::Json File;
		if (!LandJson::ReadFile(Path, Text) || !LandJson::Parse(Text, File, Why)) return false;
		const double Turn = 3.14159265358979323846 / 180.0;
		for (const LandJson::Json& P : File["palette"].Items)
		{
			const long Hex = std::strtol(P["hex"].Str().c_str() + (P["hex"].Str().empty() ? 0 : 1), nullptr, 16);
			Out.Names.push_back(P["name"].Str());
			Out.Palette.push_back({ static_cast<uint8_t>(Hex >> 16 & 255), static_cast<uint8_t>(Hex >> 8 & 255), static_cast<uint8_t>(Hex & 255) });
		}
		std::vector<AirGround::Part> Parts;
		for (const LandJson::Json& M : File["meshes"].Items)
		{
			AirGround::Part& Part = Parts.emplace_back();
			Part.Name = M["name"].Str();
			const std::vector<double> V = LandJson::Numbers(M["v"]);
			for (size_t K = 0; K + 2 < V.size(); K += 3)
			{
				Part.X.push_back(V[K] * 0.1);
				Part.Y.push_back(V[K + 1] * 0.1);
				Part.Z.push_back(V[K + 2] * 0.1);
			}
			for (const double C : LandJson::Numbers(M["c"])) Part.Paints.push_back(static_cast<int>(C));
			for (const double T : LandJson::Numbers(M["t"])) Part.Tris.push_back(static_cast<int>(T));
		}
		Out.SunAzimuth = File["sun"]["azimuth"].Num(120.0) * Turn;
		Out.SunElevation = File["sun"]["elevation"].Num(25.0) * Turn;
		for (const LandJson::Json& R : File["runways"].Items)
		{
			Out.Runways.push_back({ R["name"].Str(), R["at"].At(0).Num(), R["at"].At(1).Num(), R["heading"].Num() * Turn, R["len"].Num(), R["z"].Num() });
		}
		AirGround::Focus Near;
		Near.X = AimX;
		Near.Y = AimY;
		Near.Radius = 4000.0;
		Out.Painted = AirGround::Paint(Parts, Out.Names, Out.Palette, { 24, 58, 78 }, nullptr, Near);
		return !Out.Painted.empty();
	}

	inline const AirGround::Drawn* PartOf(const Stage& Of, const std::string& Name)
	{
		for (const AirGround::Drawn& D : Of.Painted)
		{
			if (D.Name == Name) return &D;
		}
		return nullptr;
	}

	/** A stage point on the board (AAirStage::StageToBoard). */
	inline void ToBoard(const AirFeed::Sky& Board, double E, double N, double& X, double& Y)
	{
		const double DX = E - Board.StageAimX, DY = N - Board.StageAimY, C = std::cos(Board.StageTurn), S = std::sin(Board.StageTurn);
		X = Board.TargetX + DX * C - DY * S;
		Y = Board.TargetY + DX * S + DY * C;
	}
}
