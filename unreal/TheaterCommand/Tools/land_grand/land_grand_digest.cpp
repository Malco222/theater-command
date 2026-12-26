// Every pose the film's camera takes through whole battles with the grand shots off, as one number for each battle
// (Tools/land_grand/run.sh). With the switch off (LandEye::Settings::bGrand, the trial word "grandshots") the film must be to
// the last bit what it was before they were written: poses-off.txt holds the numbers of the camera as it stood then, and
// LAND_GRAND_BASE=<commit> builds this same file with that commit's own LandEye.h and LandEye.cpp and compares again. It
// therefore uses nothing of LandEye that is newer than they are.
//
// Usage: land_grand_digest <recording.json or live folder> ...
#include "grand_ground.h"

namespace
{
	struct Sum
	{
		uint64_t H = 1469598103934665603ull;
		void Bytes(const void* P, size_t N)
		{
			const unsigned char* const B = static_cast<const unsigned char*>(P);
			for (size_t I = 0; I < N; ++I) H = (H ^ B[I]) * 1099511628211ull;
		}
		void Number(double V) { Bytes(&V, sizeof V); }
		void Whole(int64_t V) { Bytes(&V, sizeof V); }
	};
}

int main(int Count, char** Args)
{
	for (int A = 1; A < Count; ++A)
		for (int Run = 0; Run < 3; ++Run)
		{
			Grand::Ground G;
			if (!G.Read(Args[A])) return 1;
			// (either side's film; and the attacker's at life's pace throughout with the special moments on)
			LandEye::Settings Set;
			Set.Own = Run == 1 ? 1 : 0;
			Set.Seed = static_cast<uint64_t>(7 + Run);
			Set.bWhistle = Set.bLastStand = Run == 2;
			// (by the ground asked alone, not the clock: the same on any machine, however busy)
			Set.ChooseMs = 0.0;
			LandEye::Director Eye;
			G.Grow(0.0);
			G.Place(0.0);
			Eye.Begin(G.Rec, G.World, Set);
			Sum S;
			const double Dt = 1.0 / 30.0;
			double Battle = 0.0, Real = 0.0;
			int Frames = 0;
			while (!G.Over(Battle - 6.0) && Real < 700.0)
			{
				Battle += Dt * (Run != 2 && G.Rec.Contact >= 0.0 && Battle < G.Rec.Contact - 10.0 ? 2.0 : 0.5);
				Real += Dt;
				G.Grow(Battle);
				G.Place(Battle);
				const LandEye::Pose P = Eye.Update(Battle, Real, Dt);
				for (const double V : { P.Eye.X, P.Eye.Y, P.Eye.Z, P.Look.X, P.Look.Y, P.Look.Z, P.Fov, P.Roll, P.Focus }) S.Number(V);
				S.Whole(static_cast<int64_t>(P.Shot));
				S.Whole(P.Subject);
				S.Whole(P.bCut ? 1 : 0);
				S.Whole(static_cast<int64_t>(P.Sp));
				S.Whole(P.Card);
				++Frames;
			}
			S.Whole(Eye.Cuts());
			S.Whole(Eye.Steps());
			std::string Name = Args[A];
			while (!Name.empty() && Name.back() == '/') Name.pop_back();
			Name = Name.substr(Name.find_last_of('/') + 1);
			std::printf("%s run %d: %d frames, %d cuts, %016llx\n", Name.c_str(), Run, Frames, Eye.Cuts(), static_cast<unsigned long long>(S.H));
			std::fflush(stdout);
		}
	return 0;
}
