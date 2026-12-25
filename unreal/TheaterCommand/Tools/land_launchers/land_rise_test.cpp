// The cloud test of men who come up on a knee for the round they fire (release 2, the row launchers:
// LandMen::Crowd::SetUpForShots). A recorded battle is played twice, with it and without: a man whom the rules have crawl
// up to the very round he fires has his weapon up and on aim as it goes off, where it lay over his back; and everybody who
// fires no such round is drawn as before.
// Usage: land_rise_test <soldiers folder> <armies.json> <recording.json>
#include "Battle/LandFeed.h"
#include "Battle/LandJson.h"
#include "Battle/LandMen.h"
#include "Battle/LandMenCrouch.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace
{
	int Failures = 0;

	void Check(bool bOk, const std::string& What)
	{
		std::printf("  %s %s\n", bOk ? "ok  " : "FAIL", What.c_str());
		if (!bOk) ++Failures;
	}

	std::string Two(double V)
	{
		char Text[32];
		std::snprintf(Text, sizeof(Text), "%.2f", V);
		return Text;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::printf("land_rise_test <soldiers folder> <armies.json> <recording.json>\n");
		return 2;
	}
	std::string Armies, Text, Error;
	LandFeed::Recording Rec;
	if (!LandJson::ReadFile(Argv[2], Armies) || !LandJson::ReadFile(Argv[3], Text) || !LandFeed::ReadRecording(Text, Rec, Error))
	{
		std::printf("FAIL cannot read the armies or the recording: %s\n", Error.c_str());
		return 1;
	}
	LandMen::Crowd Was, Now;
	std::vector<std::filesystem::path> Files;
	for (const auto& E : std::filesystem::directory_iterator(Argv[1])) if (E.path().extension() == ".json") Files.push_back(E.path());
	std::sort(Files.begin(), Files.end());
	for (const std::filesystem::path& F : Files)
	{
		std::string Body;
		const auto S = std::make_shared<LandMen::Soldier>();
		if (F.stem().string().rfind("soldier_", 0) != 0 || !LandJson::ReadFile(F.string(), Body) || !S->Load(Body, Error)) continue;
		for (LandMen::Crowd* C : { &Was, &Now }) C->AddSoldier(F.stem().string().substr(8), S);
	}
	for (LandMen::Crowd* C : { &Was, &Now })
	{
		C->SetThrift(false);
		C->SetUpForShots(C == &Now);
		if (!C->ReadArmies(Armies, Error) || !C->Build(Text, [](double, double) { return LandMen::Ground(); }, Error))
		{
			std::printf("FAIL the men: %s\n", Error.c_str());
			return 1;
		}
		C->SetEye(0.0, 0.0, 0.0);
	}

	struct Fired { double T; int Man; bool bTank; };
	std::vector<Fired> Rounds;
	std::vector<std::vector<double>> Own(static_cast<size_t>(Now.Count()));
	double End = 0.0;
	for (const LandFeed::Round& R : Rec.Rounds)
	{
		if (R.W != "at" && R.W != "rifle") continue;
		const int Man = Now.Find(R.By, R.K, R.J);
		if (Man < 0) continue;
		Rounds.push_back({ R.T, Man, R.W == "at" });
		Own[static_cast<size_t>(Man)].push_back(R.T);
		if (R.W == "at") End = std::max(End, R.T + 3.0);
	}
	std::vector<double> Times;
	for (double T = 0.0; T < End; T += 0.05) Times.push_back(T);
	for (const Fired& F : Rounds) if (F.T < End) Times.push_back(F.T + 0.004);
	std::sort(Times.begin(), Times.end());
	Times.erase(std::unique(Times.begin(), Times.end()), Times.end());

	long long Same = 0, Otherwise = 0, Strange = 0;
	int Tanks = 0, Risen = 0, Low = 0, Lost = 0;
	double WasLow = 9.0, IsLow = 9.0;
	size_t Next = 0;
	std::sort(Rounds.begin(), Rounds.end(), [](const Fired& A, const Fired& B) { return A.T < B.T; });
	for (const double T : Times)
	{
		Was.Update(T);
		Now.Update(T);
		for (; Next < Rounds.size() && Rounds[Next].T + 0.004 <= T; ++Next)
		{
			const Fired& F = Rounds[Next];
			const LandMen::Playing A = Was.PlayingOf(F.Man), B = Now.PlayingOf(F.Man);
			LandMen::Vec3 AtA, AtB, Dir;
			if (!Was.Muzzle(F.Man, AtA, Dir) || !Now.Muzzle(F.Man, AtB, Dir)) continue;
			Tanks += F.bTank ? 1 : 0;
			if (F.bTank) std::printf("  a shot at a tank at %.1f s: %s, muzzle %.2f m up; now %s, %.2f m\n", F.T, A.Clip.c_str(), static_cast<double>(AtA.Z), B.Clip.c_str(), static_cast<double>(AtB.Z));
			if (A.Clip == B.Clip && std::fabs(static_cast<double>(AtA.Z - AtB.Z)) < 0.05) continue;
			++Risen;
			WasLow = std::min(WasLow, static_cast<double>(AtA.Z));
			IsLow = std::min(IsLow, static_cast<double>(AtB.Z));
			Low += AtB.Z < 0.6f ? 1 : 0;
			Lost += B.bGait ? 1 : 0;
		}
		for (int M = 0; M < Was.Count(); ++M)
		{
			const std::string A = Was.PlayingOf(M).Clip, B = Now.PlayingOf(M).Clip;
			if (A == B)
			{
				++Same;
				continue;
			}
			++Otherwise;
			bool bNear = false;
			for (const double R : Own[static_cast<size_t>(M)]) bNear = bNear || (T > R - 1.0 && T < R + 3.0);
			// (a man hit as he knelt falls from his knee: his fall goes on past those seconds)
			Strange += bNear || A.rfind("die_", 0) == 0 || B.rfind("die_", 0) == 0 ? 0 : 1;
		}
	}
	std::printf("  %s: %d shots at tanks; %d rounds of men who crawled up to them, lowest muzzle %.2f m, was %.2f; %lld man-moments as before, %lld not\n",
		Argv[3], Tanks, Risen, IsLow, WasLow, Same, Otherwise);
	Check(Was.Count() == Now.Count() && Now.Count() > 100, "the same men");
	Check(Risen > 0, "some crawl up to the round they fire");
	Check(Low == 0 && Lost == 0, "each of them is up as it goes off: lowest muzzle " + Two(IsLow) + " m");
	Check(Strange == 0, "nobody else is drawn otherwise: " + std::to_string(Strange));
	std::printf(Failures ? "%d FAILED\n" : "all passed\n", Failures);
	return Failures ? 1 : 0;
}
