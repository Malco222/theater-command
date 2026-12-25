// Writes one ship's part of Content/Data/SeaAboard.json (Battle/SeaAboard; Tools/sea_aboard/bake.sh): at every light gun with men by
// it, the places for the camera worth standing at, how many of the men's faces each shows and what the picture is worth, tried
// against her finest model triangle by triangle; the same at every gun that turns (Content/Models/Ships/Mounts), turned every 30
// degrees; and for her rails, port and starboard, as her men gather at them.
//
//   bake <Content/Models/Ships> NAME        her line of the file, on stdout
#include "ships.h"

#include <cstdio>

namespace
{
	/** What a picture has to be worth, and how many places at a gun are kept. */
	constexpr double Least = 0.55;
	constexpr size_t Most = 14;

	/** The places off her rail on Side: from six crews of hers, upright and leaning. */
	std::vector<SeaAboard::Shown> Rails(const AboardBench::Hull& Her, const AboardBench::Steel& Hers, int Side)
	{
		constexpr double Lists[2] = { 0.03, 0.18 };
		std::vector<std::vector<FreeEye::Vec>> Men[2];
		for (int L = 0; L < 2; ++L)
			for (const uint32_t Seed : { 7u, 1031u, 50021u, 77u, 9041u, 300007u }) Men[L].push_back(AboardBench::Crowd(Her.Men, Side, Seed, Lists[L]));
		const std::vector<ShipCrew::RailPlace>& Rail = Her.Men.Rails[Side > 0 ? 1 : 0];
		std::vector<SeaAboard::Shown> All;
		double Last = 1.0e9;
		for (int K = 0; K < static_cast<int>(Rail.size()); ++K)
		{
			const ShipCrew::RailPlace& At = Rail[static_cast<size_t>(K)];
			// (a step on from the last one tried)
			if (At.Row != 0 || std::fabs(At.At.X) > 0.38 * Her.Men.Long || std::fabs(At.At.X - Last) < 1.2) continue;
			Last = At.At.X;
			for (int How = 0; How < 4; ++How)
			{
				const SeaDirector::Aboard::Rail One = SeaAboard::RailOf(Her.Men, Side, 4 * K + How);
				double Near = 0.0, Worth = 0.0;
				bool bAll = true;
				for (int L = 0; L < 2 && bAll; ++L)
					for (const double Share : { 0.0, 1.0 })
					{
						const AboardBench::AtRail Got = AboardBench::RailFrom(Hers, Men[L], AboardBench::Leans(Side, Lists[L]), One, Share, 2.0);
						bAll = bAll && Got.Near > 0.0;
						if (!bAll) break;
						Near += 0.25 * Got.Near;
						Worth += 0.25 * Got.Worth;
					}
				if (bAll && Near >= 3.0 && Worth >= Least) All.push_back({ 4 * K + How, static_cast<int>(std::lround(Near)), Worth });
			}
		}
		// (the best where most men go over; then the best wherever they are, for when she burns there)
		std::vector<SeaAboard::Shown> Out;
		for (const bool bWaist : { true, false })
		{
			const auto Good = [&](const SeaAboard::Shown& One) { return bWaist ? SeaAboard::RailWorth(Her.Men, SeaAboard::RailOf(Her.Men, Side, One.Which), One.Worth) : One.Worth; };
			std::stable_sort(All.begin(), All.end(), [&Good](const SeaAboard::Shown& A, const SeaAboard::Shown& B) { return Good(A) > Good(B); });
			// (not the same picture from a foot further on)
			for (const SeaAboard::Shown& One : All)
				if (Out.size() < (bWaist ? 10 : Most) && std::none_of(Out.begin(), Out.end(), [&](const SeaAboard::Shown& O) { return O.Which % 4 == One.Which % 4 && std::fabs(Rail[static_cast<size_t>(O.Which / 4)].At.X - Rail[static_cast<size_t>(One.Which / 4)].At.X) < 2.5; })) Out.push_back(One);
		}
		return Out;
	}

	/** The places at gun Gun of hers turned Step times 30 degrees: the camera stands still while the gun, its shield and its men swing
	 * a little either way after their plane, and what is seen all the while counts. One from each way round it, for the gun may be
	 * about to turn toward half of them. */
	std::vector<SeaAboard::Shown> Turned(const SeaAboard::Her& Ship, AboardBench::Steel& Hers, int Gun, int Step)
	{
		const auto Of = std::find_if(Ship.Mounts->Mounts.begin(), Ship.Mounts->Mounts.end(), [Gun](const ShipGunMounts::Mount& M) { return M.N == Gun; });
		SeaAboard::Laid At;
		SeaAboard::Crew Men, Swung[2];
		if (!SeaAboard::TriedAt(*Of, Step, At) || !SeaAboard::CrewOf(Ship, Gun, Men, At)) return {};
		const int Whose = static_cast<int>(Of - Ship.Mounts->Mounts.begin());
		AboardBench::Steel Moved[2];
		for (const int K : { 0, 1 })
		{
			SeaAboard::Laid So = At;
			So.Turn += K ? SeaAboard::TriedSwing : -SeaAboard::TriedSwing;
			if (!Of->bRound) So.Turn = std::clamp(So.Turn, -Of->Port, Of->Starboard);
			SeaAboard::CrewOf(Ship, Gun, Swung[K], So);
			Moved[K] = Hers.Turn(Whose, *Of, So);
		}
		Hers.Skip = Whose;
		std::vector<SeaAboard::Shown> Row, Out;
		for (int Which = 0; Which < SeaAboard::Places; ++Which)
		{
			SeaDirector::Aboard::Stand One = SeaAboard::PlaceOf(Men, Which);
			int Faces = 9;
			double Worth = 0.0;
			for (int K = 0; K < 2 && Faces > 0; ++K)
			{
				SeaAboard::Frames(Swung[K], One);
				Hers.Moved = &Moved[K];
				const int Seen = AboardBench::FacesFrom(Ship, Hers, Swung[K], One);
				Faces = Seen * 2 < static_cast<int>(Men.Heads.size()) ? 0 : std::min(Faces, Seen);
				Worth += Faces > 0 ? 0.5 * AboardBench::WorthOf(Hers, Swung[K], One, Seen) : 0.0;
			}
			if (Faces > 0 && Worth >= Least) Row.push_back({ Which, Faces, Worth });
		}
		Hers.Skip = -1;
		Hers.Moved = nullptr;
		std::stable_sort(Row.begin(), Row.end(), [](const SeaAboard::Shown& A, const SeaAboard::Shown& B) { return A.Worth > B.Worth; });
		for (const SeaAboard::Shown& One : Row)
			if (Out.size() < 8 && std::none_of(Out.begin(), Out.end(), [&One](const SeaAboard::Shown& O) { return O.Which / 12 == One.Which / 12; })) Out.push_back(One);
		return Out;
	}

	void Write(const std::vector<SeaAboard::Shown>& Row)
	{
		std::printf("[");
		for (size_t K = 0; K < std::min(Row.size(), Most); ++K) std::printf("%s[%d, %d, %d]", K ? ", " : "", Row[K].Which, Row[K].Faces, static_cast<int>(std::lround(100.0 * Row[K].Worth)));
		std::printf("]");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc != 3) return 2;
	AboardBench::Hull Her;
	AboardBench::Steel Hers;
	std::string Why;
	if (!AboardBench::Read(Argv[1], Argv[2], Her, Why) || !Hers.Read(Argv[1], Her) || Hers.Points != Her.Men.NearPoints)
	{
		std::fprintf(stderr, "%s does not read: %s\n", Argv[2], Why.empty() ? "her crew is another model's" : Why.c_str());
		return 1;
	}
	SeaAboard::Her Ship;
	Ship.Decks = &Her.Decks;
	Ship.Men = &Her.Men;
	Ship.Guns = &Her.Guns;
	std::printf("  \"%s\": {\"near_points\": %u, \"guns\": {", Argv[2], Hers.Points);
	const char* Before = "";
	std::vector<ShipGunPlaces::Place> Guns = Her.Guns;
	std::sort(Guns.begin(), Guns.end(), [](const ShipGunPlaces::Place& A, const ShipGunPlaces::Place& B) { return A.N < B.N; });
	for (const ShipGunPlaces::Place& Gun : Guns)
	{
		SeaAboard::Crew Men;
		if (!SeaAboard::CrewOf(Ship, Gun.N, Men)) continue;
		std::vector<SeaAboard::Shown> Row;
		for (int Which = 0; Which < SeaAboard::Places; ++Which)
		{
			const SeaDirector::Aboard::Stand At = SeaAboard::PlaceOf(Men, Which);
			const int Faces = AboardBench::FacesFrom(Ship, Hers, Men, At);
			if (Faces == 0 || Faces * 2 < static_cast<int>(Men.Heads.size())) continue;
			const double Worth = AboardBench::WorthOf(Hers, Men, At, Faces);
			if (Worth >= Least) Row.push_back({ Which, Faces, Worth });
		}
		std::stable_sort(Row.begin(), Row.end(), [](const SeaAboard::Shown& A, const SeaAboard::Shown& B) { return A.Worth > B.Worth; });
		if (Row.empty()) continue;
		std::printf("%s\n    \"%d\": ", Before, Gun.N);
		Write(Row);
		Before = ",";
	}
	Ship.Mounts = &Her.Mounts;
	std::printf("},\n    \"turned\": {");
	Before = "";
	for (const ShipGunPlaces::Place& Gun : Guns)
	{
		if (!SeaAboard::MountOf(Ship, Gun.N)) continue;
		bool bAny = false;
		for (int Step = 1 - SeaAboard::Steps / 2; Step <= SeaAboard::Steps / 2; ++Step)
		{
			const std::vector<SeaAboard::Shown> Row = Turned(Ship, Hers, Gun.N, Step);
			if (Row.empty()) continue;
			if (bAny) std::printf(", \"%d\": ", Step * SeaAboard::StepDeg);
			else std::printf("%s\n    \"%d\": {\"%d\": ", Before, Gun.N, Step * SeaAboard::StepDeg);
			Write(Row);
			bAny = true;
		}
		if (!bAny) continue;
		std::printf("}");
		Before = ",";
	}
	std::printf("},\n    \"rails\": [");
	Write(Rails(Her, Hers, -1));
	std::printf(", ");
	Write(Rails(Her, Hers, 1));
	std::printf("]}");
	return 0;
}
