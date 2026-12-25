// How each finer ship's plates are laid (the table of Battle/ShipPlateCore.h): her strakes' height and where the first begins,
// so that no lap runs through a row of her portholes, and how far they fan out toward the bow, from her own sheer.
//
//   fit <Content/Models/Ships/Fine> <Content/Data/Battle/ship-openings.json>        (prints the table's rows)
#include "Battle/ShipOpenings.h"
#include "../ship_grit/ship_file.h"

#include <algorithm>
#include <filesystem>
#include <map>

namespace
{
	/** How badly laps High apart, the first at -Lift, crowd the portholes at Rows (height, radius): 0 not at all. */
	double Crowds(const std::vector<std::pair<double, double>>& Rows, double High, double Lift)
	{
		double Sum = 0.0;
		for (const auto& [Z, Round] : Rows)
		{
			const double S = Z / High + Lift, Gap = std::fabs(S - std::floor(S + 0.5)) * High - Round;
			const double Short = std::clamp((0.24 - Gap) / 0.24, 0.0, 1.6);
			Sum += Short * Short;
		}
		return Rows.empty() ? 0.0 : Sum / static_cast<double>(Rows.size());
	}
	std::pair<double, double> Best(const std::vector<std::pair<double, double>>& Rows, double Like, double& Left)
	{
		std::pair<double, double> Out(Like, 0.17);
		Left = 1e9;
		for (double High = 0.84 * Like; High <= 1.20 * Like; High += 0.02)
		{
			for (double Lift = 0.0; Lift < 1.0; Lift += 0.02)
			{
				const double Bad = Crowds(Rows, High, Lift) + 0.05 * std::fabs(High / Like - 1.0);
				if (Bad < Left - 1e-9) { Left = Bad; Out = { High, Lift }; }
			}
		}
		Left = Crowds(Rows, Out.first, Out.second);
		return Out;
	}
}

int main(int Count, char** Said)
{
	if (Count < 3) { std::fprintf(stderr, "fit <Fine> <ship-openings.json>\n"); return 2; }
	ShipOpenings::Table Openings;
	std::string Wrong;
	if (!Openings.Read(ShipFile::Text(Said[2]), Wrong)) { std::fprintf(stderr, "%s\n", Wrong.c_str()); return 1; }
	std::vector<std::string> Ships;
	for (const auto& Each : std::filesystem::directory_iterator(Said[1]))
	{
		if (Each.path().extension() == ".json") Ships.push_back(Each.path().stem().string());
	}
	std::sort(Ships.begin(), Ships.end());
	for (const std::string& Name : Ships)
	{
		ShipFile Ship;
		if (!Ship.Read(Said[1], Name, ShipFineCore::Form::Mid)) { std::fprintf(stderr, "%s does not read\n", Name.c_str()); return 1; }
		const ShipFineCore::Mesh& Mesh = Ship.Mesh;
		const double Half = 0.5 * (Mesh.Most[0] - Mesh.Least[0]);
		// Her side's upper edge along her, from her own hull paint: how much taller she stands at the bow than amidships.
		std::map<int, double> Tall;
		for (uint32_t K = 0; K < Mesh.Points; ++K)
		{
			if (Ship.KindAt(K) == ShipGritCore::Kind::Hull && std::fabs(Mesh.Facing[K * 3 + 2]) < 60)
			{
				double& Top = Tall[static_cast<int>(std::floor(-Mesh.At[K * 3] / Half * 10.0))];
				Top = std::max(Top, static_cast<double>(Mesh.At[K * 3 + 2]));
			}
		}
		std::vector<double> Middle;
		for (const auto& [Tenth, Top] : Tall) { if (Tenth >= -4 && Tenth < 4) Middle.push_back(Top); }
		std::sort(Middle.begin(), Middle.end());
		const double Amidships = Middle.empty() ? 5.0 : Middle[Middle.size() / 2];
		double Up = 0.0, Under = 0.0;
		for (const auto& [Tenth, Top] : Tall)
		{
			if (Tenth >= 5 && Tenth < 10) { const double T = (Tenth + 0.5) / 10.0, W = T * T; Up += W * (Top / Amidships - 1.0); Under += W * W; }
		}
		const double Bow = std::clamp(Under > 0.0 ? Up / Under : 0.0, 0.0, 0.6);
		// Her portholes, each by the paint of the wall it is in.
		std::vector<std::pair<double, double>> Rows[2];
		if (const std::vector<ShipOpenings::Opening>* All = Openings.Of(Name))
		{
			for (const ShipOpenings::Opening& Each : *All)
			{
				if (Each.What != ShipOpenings::Kind::Window || std::fabs(Each.WayZ) > 0.6) continue;
				double Near = 9.0;
				ShipGritCore::Kind Is = ShipGritCore::Kind::None;
				for (uint32_t K = 0; K < Mesh.Points; ++K)
				{
					const ShipGritCore::Kind Here = Ship.KindAt(K);
					if (Here != ShipGritCore::Kind::Hull && Here != ShipGritCore::Kind::Upper) continue;
					const double Dy = Mesh.At[K * 3 + 1] - Each.Y;
					if (std::fabs(Dy) > 0.6) continue;
					const double D = std::hypot(Mesh.At[K * 3] - Each.X, Dy * 4.0, Mesh.At[K * 3 + 2] - Each.Z);
					if (D < Near) { Near = D; Is = Here; }
				}
				const double T = std::clamp(-Each.X / Half, 0.0, 1.0), Fan = Is == ShipGritCore::Kind::Hull ? 1.0 + Bow * T * T : 1.0;
				if (Is != ShipGritCore::Kind::None) Rows[Is == ShipGritCore::Kind::Hull ? 0 : 1].push_back({ Each.Z / Fan, 0.5 * Each.High });
			}
		}
		const double Large = std::clamp((Half - 45.0) / 75.0, 0.0, 1.0);
		double Left[2];
		const auto Hull = Best(Rows[0], 1.45 + 0.70 * Large, Left[0]), Upper = Best(Rows[1], 1.62, Left[1]);
		std::printf("\t\t{ \"%s\", 0.0f, %.2ff, %.2ff, %.2ff, %.2ff, %.2ff },\n", Name.c_str(), Bow, Hull.first, Hull.second, Upper.first, Upper.second);
		std::fprintf(stderr, "%-16s half %.0f side %.1f portholes %zu in her hull (left %.2f), %zu above (%.2f)\n", Name.c_str(), Half, Amidships, Rows[0].size(), Left[0], Rows[1].size(), Left[1]);
	}
	return 0;
}
