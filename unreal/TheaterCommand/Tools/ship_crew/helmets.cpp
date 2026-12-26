// The steel helmets of the ships' gun crews (Battle/ShipCrewMen): the first helmet finish of each army's soldier file, its
// shape alone, at the two sizes a sailor is drawn at, so that a sea battle need not read the soldier files for it.
// Usage: helmets FOLDER-OF-Soldiers OUT.json
#include "Battle/LandMen.h"

#include <cstdio>
#include <fstream>
#include <iterator>

int main(int Argc, char** Argv)
{
	if (Argc < 3) return 2;
	std::ofstream Out(Argv[2]);
	Out << "{\"about\": \"Made by Tools/ship_crew (helmets) from the soldier files' plain helmets, their inside left as it is: places and facings in a man's own axes at rest (x forward, y right, z up, metres), rigid on his head.\"";
	for (const char* Army : { "USA", "JAP", "UK", "GER", "ITA", "SOV" })
	{
		std::ifstream In(std::string(Argv[1]) + "/soldier_" + Army + ".json");
		LandMen::Soldier S;
		std::string Error;
		if (!S.Load(std::string((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>()), Error) || S.Finishes.empty())
		{
			std::printf("%s: %s\n", Army, Error.c_str());
			return 1;
		}
		Out << ",\n\"" << Army << "\": {";
		for (const int L : { LandMen::Mid, LandMen::Far })
		{
			const LandMen::Mesh& M = S.Finishes.front().Lods[L];
			auto Row = [&Out](const char* Name, const std::vector<float>& V)
			{
				Out << "\"" << Name << "\": [";
				char Text[32];
				for (size_t K = 0; K < V.size(); ++K)
				{
					std::snprintf(Text, sizeof(Text), "%s%.3f", K ? "," : "", static_cast<double>(V[K]));
					Out << Text;
				}
				Out << "], ";
			};
			Out << (L == LandMen::Mid ? "\"mid\": {" : ", \"far\": {");
			Row("at", M.At);
			Row("facing", M.Facing);
			Out << "\"triangles\": [";
			for (size_t K = 0; K < M.Triangles.size(); ++K) Out << (K ? "," : "") << M.Triangles[K];
			Out << "]}";
		}
		Out << "}";
	}
	Out << "\n}\n";
	return Out.good() ? 0 : 1;
}
