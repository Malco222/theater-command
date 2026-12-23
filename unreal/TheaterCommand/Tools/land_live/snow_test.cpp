// Snow deadens the field (release 2, the rules' snowquiet; Brian, 28 November 2026; the design director's ruling DD-0236,
// form 2: the snow lying is reckoned once, by the rules, and the scene lays what it is sent). The rules' reckoning
// (src/battle/land/snow.ts) held to this game's own (LandScape::SnowOf), read as the game reads a recording:
//  - for every case of snow-cases.ts the two give the same snow;
//  - a battle's field laid with the snow the rules sent is the field laid without it, snow, ground and all.
// Usage: snow_test <folder>   (cases.jsonl, <battlefield>.off.json and .on.json: snow-cases.ts, snow.sh)

#include "Battle/LandFeed.h"
#include "Battle/LandField.h"
#include "Battle/LandJson.h"
#include "Battle/LandScape.h"
#include "Battle/LandSight.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{
	int Failures = 0;

	void Fail(const std::string& What)
	{
		++Failures;
		if (Failures <= 30) std::printf("FAIL: %s\n", What.c_str());
	}

	bool FieldFrom(const std::string& Text, LandFeed::Recording& Rec, LandField::Field& OutField)
	{
		std::string Error;
		LandJson::Json Root;
		if (!LandJson::Parse(Text, Root, Error) || !LandFeed::ReadRecording(Text, Rec, Error))
		{
			Fail("not read: " + Error);
			return false;
		}
		OutField = LandSight::FieldOf(Rec);
		OutField.Trial = Root["trial"].Str("");
		return true;
	}
}

int main(int Count, char** Words)
{
	const std::string Folder = Count > 1 ? Words[1] : ".";
	std::ifstream In(Folder + "/cases.jsonl");
	std::string Line, Error;
	int Cases = 0, Snowy = 0;
	double Worst = 0.0;
	while (std::getline(In, Line))
	{
		if (Line.empty()) continue;
		LandFeed::Recording Rec;
		LandField::Field F;
		LandJson::Json Root;
		if (!FieldFrom(Line, Rec, F) || !LandJson::Parse(Line, Root, Error)) continue;
		++Cases;
		const double Rules = Root["rules"].Num(-1.0), Scene = LandScape::SnowOf(F, LandScape::Pick(F));
		if (Scene > 0.0) ++Snowy;
		Worst = std::max(Worst, std::fabs(Rules - Scene));
		if (std::fabs(Rules - Scene) > 1e-12)
		{
			char Say[400];
			std::snprintf(Say, sizeof(Say), "the rules say %.4f, the scene %.4f at %.2f, %.2f in month %d, %s, weather \"%s\", look \"%s\" (%s), looks on \"%s\"", Rules, Scene, F.Lat, F.Lon, F.Month,
				F.Terrain.c_str(), F.Weather.c_str(), F.Look.c_str(), LandScape::NameOf(LandScape::Pick(F)), F.Trial.c_str());
			Fail(Say);
		}
	}
	std::printf("%d cases, snow lying in %d; the rules and the scene apart by at most %g\n", Cases, Snowy, Worst);
	if (Cases < 1000 || Snowy < 200) Fail("too few cases, or too few with snow: nothing was shown");

	int Fields = 0, White = 0;
	for (const auto& Entry : std::filesystem::directory_iterator(Folder))
	{
		const std::string Path = Entry.path().string();
		const size_t At = Path.rfind(".off.json");
		if (At == std::string::npos) continue;
		std::string Off, On;
		LandFeed::Recording RecOff, RecOn;
		LandField::Field FOff, FOn;
		if (!LandJson::ReadFile(Path, Off) || !LandJson::ReadFile(Path.substr(0, At) + ".on.json", On) || !FieldFrom(Off, RecOff, FOff) || !FieldFrom(On, RecOn, FOn)) { Fail("not read: " + Path); continue; }
		++Fields;
		if (RecOff.Ground.Snow >= 0.0 || RecOff.Ground.Quiet != 1.0) Fail(Path + ": the row off, and a word of the snow was sent");
		if (RecOn.Ground.Snow < 0.0) Fail(Path + ": the row on, and no snow was sent");
		const LandField::Ground A(FOff), B(FOn);
		if (A.SnowLying() != B.SnowLying()) Fail(Path + ": the snow laid is not the snow that lay there before the rules sent it");
		if (A.SnowLying() >= 0.5) ++White;
		if ((B.SnowLying() >= 0.5) != (RecOn.Ground.Quiet < 1.0)) Fail(Path + ": the rules' share does not follow the snow drawn");
		int Apart = 0;
		for (double Y = 5.0; Y < FOff.Rows * FOff.Cell; Y += 23.0)
		{
			for (double X = 5.0; X < FOff.Cols * FOff.Cell; X += 23.0)
			{
				if (A.HeightAt(X, Y) != B.HeightAt(X, Y) || std::string(A.At(X, Y).Fx) != std::string(B.At(X, Y).Fx)) ++Apart;
			}
		}
		if (Apart) Fail(Path + ": the field laid with the rules' snow is another field in " + std::to_string(Apart) + " places");
	}
	std::printf("%d battlefields laid with the snow the scene reckoned and with the snow the rules sent, %d of them under deep snow: %s\n", Fields, White, Failures ? "see above" : "the same fields");
	if (!Fields || !White) Fail("no battlefield, or none under snow: nothing was shown");
	std::printf(Failures ? "FAIL: %d\n" : "OK\n", Failures);
	return Failures ? 1 : 0;
}
