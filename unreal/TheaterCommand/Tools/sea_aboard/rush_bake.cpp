// Writes one ship's part of Content/Data/SeaRush.json (Battle/SeaRush; Tools/sea_aboard/bake.sh): the places on her decks and just
// off her rails from which her men are best seen at ease as the gong rings and then running to their guns. Tried against her finest
// model triangle by triangle, with the crews of a dozen ships of her class.
//
//   rush_bake <Content/Models/Ships> NAME          her line of the file, on stdout
//   rush_bake <Content/Models/Ships> NAME say      and what was tried, on stderr
#include "ships.h"

#include "Battle/SeaRush.h"

#include <chrono>
#include <cstdio>

namespace
{
	using SeaRush::Vec;
	constexpr double Pi = 3.14159265358979, Rad = Pi / 180.0;

	/** The film's times (SeaDirector): the first picture opens a second before the gong, the second follows it. Seconds. */
	constexpr double Every = 0.25, GongIn = 1.0;
	constexpr int EaseMany = 18, RushFrom = 18, RushMany = 19, All = RushFrom + RushMany;

	/** How many of a part are kept, and what one has to be worth. */
	constexpr size_t Most[SeaRush::Parts] = { 9, 13 };
	constexpr double Least[SeaRush::Parts] = { 0.22, 0.26 };

	struct Tried
	{
		SeaRush::Stand At;
		double Good[SeaRush::Parts] = {};
	};

	/** Her steel seen all round from Eye, a ray to a cell of Cell degrees. */
	struct Round
	{
		static constexpr int Wide = 103;
		std::vector<float> Far;
		Round(const AboardBench::Steel& Hers, const Vec& Eye) : Far(static_cast<size_t>(Wide) * static_cast<size_t>(SeaRush::Tall))
		{
			for (int R = 0; R < SeaRush::Tall; ++R)
				for (int C = 0; C < Wide; ++C)
				{
					const double Yaw = (C + 0.5) * 360.0 / Wide, Up = SeaRush::Low + (R + 0.5) * SeaRush::Cell;
					Far[static_cast<size_t>(R * Wide + C)] = static_cast<float>(Hers.Hit(Eye, SeaRush::WayOf(Yaw, Up), 60.0));
				}
		}
		SeaRush::Stand Toward(const Vec& Eye, double Yaw) const
		{
			SeaRush::Stand Out;
			Out.Eye = Eye;
			Out.Yaw = Yaw;
			for (int R = 0; R < SeaRush::Tall; ++R)
				for (int C = 0; C < SeaRush::Wide; ++C)
				{
					const double At = Yaw + (C + 0.5 - 0.5 * SeaRush::Wide) * SeaRush::Cell;
					const int Of = static_cast<int>(std::floor((At - 360.0 * std::floor(At / 360.0)) * Wide / 360.0)) % Wide;
					const float F = Far[static_cast<size_t>(R * Wide + Of)];
					Out.Far[static_cast<size_t>(R * SeaRush::Wide + C)] = SeaRush::CodeOf(F >= 50.f ? 1.0e6 : static_cast<double>(F));
				}
			return Out;
		}
	};

	/** The same with nine rays to a cell, the middle one of what they meet. */
	void Fine(const AboardBench::Steel& Hers, SeaRush::Stand& At)
	{
		for (int R = 0; R < SeaRush::Tall; ++R)
			for (int C = 0; C < SeaRush::Wide; ++C)
			{
				double Met[9];
				for (int K = 0; K < 9; ++K)
				{
					const double Yaw = At.Yaw + (C + (K % 3 + 0.5) / 3.0 - 0.5 * SeaRush::Wide) * SeaRush::Cell, Up = SeaRush::Low + (R + (K / 3 + 0.5) / 3.0) * SeaRush::Cell;
					Met[K] = Hers.Hit(At.Eye, SeaRush::WayOf(Yaw, Up), 60.0);
				}
				std::nth_element(Met, Met + 4, Met + 9);
				At.Far[static_cast<size_t>(R * SeaRush::Wide + C)] = SeaRush::CodeOf(Met[4] >= 50.0 ? 1.0e6 : Met[4]);
			}
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3) return 2;
	const std::string Ships = Argv[1], Name = Argv[2];
	const bool bSay = Argc > 3;
	AboardBench::Hull Her;
	AboardBench::Steel Hers;
	std::string Why;
	if (!AboardBench::Read(Ships, Name, Her, Why) || !Hers.Read(Ships, Her) || Hers.Points != Her.Men.NearPoints
		|| !ShipCrew::ReadStations(AboardBench::Text(Ships + "/Stations/" + Name + ".json"), Her.Men.NearPoints, Her.Men.Posts.size(), Her.Men.Gong, Why))
	{
		std::fprintf(stderr, "%s does not read: %s\n", Name.c_str(), Why.empty() ? "her crew is another model's" : Why.c_str());
		return 1;
	}

	// A dozen crews of hers, called to their stations: half of them to look with, the others to judge what was found.
	const std::shared_ptr<const ShipCrew::Plan> Plan = std::make_shared<const ShipCrew::Plan>(Her.Men);
	std::vector<SeaRush::Crew> Crews[SeaRush::Parts];
	for (int Which = 0; Which < 12; ++Which)
	{
		ShipCrew::Fleet Fleet;
		Fleet.bStations = true;
		Fleet.Lay(1, Plan, Fleet.KindOf("USA", Her.Men.bCarrier, false), 7919u * static_cast<uint32_t>(Which + 1));
		Fleet.Begin(100.0, ShipCrew::Eye());
		SeaRush::Crew Then;
		if (!Fleet.Foresee(1, Every, All, GongIn, Then)) return 1;
		Crews[0].emplace_back(Then.begin(), Then.begin() + EaseMany + 1);
		Crews[1].emplace_back(Then.begin() + RushFrom, Then.end());
	}
	const auto Of = [&Crews](const SeaRush::Stand& At, int Part, size_t From, size_t To, double* OutLeast = nullptr)
	{
		double Sum = 0.0;
		std::vector<double> Each;
		for (size_t K = From; K < To; ++K)
		{
			Each.push_back(SeaRush::Judge(At, Crews[Part][K], Every, static_cast<SeaRush::Part>(Part), Vec{}).Worth);
			Sum += Each.back();
		}
		std::sort(Each.begin(), Each.end());
		if (OutLeast) *OutLeast = Each[Each.size() / 4];
		return Sum / static_cast<double>(Each.size());
	};

	// Where a camera might stand: on every deck a man can stand on, at his knees, his eyes and over his head, and off her rails.
	struct Place { Vec Eye; double Near[SeaRush::Parts] = {}; };
	std::vector<Place> Places;
	const ShipCrew::Floor& Deck = Her.Men.Deck;
	for (int Row = 0; Row < Deck.Rows; Row += 1)
		for (int Col = Row % 2; Col < Deck.Cols; Col += 2)
		{
			const int Cell = Row * Deck.Cols + Col;
			if (!Deck.Stands(Cell) || !Deck.Open(Cell)) continue;
			const ShipCrew::Place At = Deck.Middle(Cell);
			for (const double Up : { 0.95, 1.65, 2.5 }) Places.push_back({ Vec{ At.X, At.Y, At.Z + Up } });
		}
	for (const int Side : { 0, 1 })
	{
		double Last = 1.0e9;
		for (const ShipCrew::RailPlace& Rail : Her.Men.Rails[Side])
		{
			if (Rail.Row != 0 || std::fabs(Rail.At.X - Last) < 1.4) continue;
			Last = Rail.At.X;
			for (const double Out : { 0.9, 2.4 })
				for (const double Up : { 1.3, 2.4, 3.6 }) Places.push_back({ Vec{ Rail.At.X, (Side ? 1.0 : -1.0) * (Rail.Edge + Out), Rail.At.Z + Up } });
		}
	}
	const size_t Every0 = Places.size();
	// (only where men come by: what they would be worth with nothing in the way)
	const auto Blind = [](double Off) { return Off < 1.2 ? -0.6 : std::pow(std::min(1.0, 4.2 / Off), 1.6); };
	for (Place& P : Places)
		for (int Part = 0; Part < SeaRush::Parts; ++Part)
			for (size_t K = 0; K < 4; ++K)
				for (size_t S = 0; S < Crews[Part][K].size(); S += 3)
					for (const ShipCrew::Foreseen& Man : Crews[Part][K][S])
					{
						const double X = Man.Feet.X - P.Eye.X, Y = Man.Feet.Y - P.Eye.Y, Z = Man.Feet.Z + 1.1 - P.Eye.Z;
						if (std::fabs(X) > 14.0 || std::fabs(Y) > 14.0 || std::fabs(Z) > 6.0) continue;
						P.Near[Part] += Blind(std::sqrt(X * X + Y * Y + Z * Z)) * (Part == 0 || Man.bRuns ? 1.0 : 0.2);
					}
	std::vector<size_t> Order;
	for (int Part = 0; Part < SeaRush::Parts; ++Part)
	{
		std::vector<size_t> By(Places.size());
		for (size_t K = 0; K < By.size(); ++K) By[K] = K;
		std::stable_sort(By.begin(), By.end(), [&](size_t A, size_t B) { return Places[A].Near[Part] > Places[B].Near[Part]; });
		By.resize(std::min<size_t>(By.size(), 900));
		Order.insert(Order.end(), By.begin(), By.end());
	}
	std::sort(Order.begin(), Order.end());
	Order.erase(std::unique(Order.begin(), Order.end()), Order.end());

	std::vector<Tried> Found;
	int Roomy = 0;
	for (const size_t K : Order)
	{
		const Vec& Eye = Places[K].Eye;
		if (Hers.Room(Eye) < 0.45) continue;
		++Roomy;
		const Round Sees(Hers, Eye);
		Tried Best[SeaRush::Parts];
		for (int Yaw = 0; Yaw < 360; Yaw += 45)
		{
			const SeaRush::Stand At = Sees.Toward(Eye, Yaw);
			for (int Part = 0; Part < SeaRush::Parts; ++Part)
			{
				const double Good = Of(At, Part, 0, 2);
				if (Good > Best[Part].Good[Part])
				{
					Best[Part].At = At;
					Best[Part].Good[Part] = Good;
				}
			}
		}
		for (int Part = 0; Part < SeaRush::Parts; ++Part)
			if (Best[Part].Good[Part] > 0.75 * Least[Part]) Found.push_back(Best[Part]);
	}
	// The best of them looked at again, with more rays and with every crew; not two of nearly the same picture.
	std::vector<SeaRush::Stand> Kept;
	for (int Part = 0; Part < SeaRush::Parts; ++Part)
	{
		std::stable_sort(Found.begin(), Found.end(), [Part](const Tried& A, const Tried& B) { return A.Good[Part] > B.Good[Part]; });
		std::vector<Tried> Sure;
		for (size_t K = 0; K < std::min<size_t>(Found.size(), 160); ++K)
		{
			if (Found[K].Good[Part] <= 0.0) break;
			Tried One = Found[K];
			if (Hers.Room(One.At.Eye) < 0.45) continue;
			Fine(Hers, One.At);
			double Low = 0.0;
			for (int P = 0; P < SeaRush::Parts; ++P) One.At.Good[P] = One.Good[P] = Of(One.At, P, 0, 12, P == Part ? &Low : nullptr);
			One.Good[Part] = 0.6 * One.Good[Part] + 0.4 * Low; // (one that is good for one crew in two is not good)
			if (One.Good[Part] >= Least[Part]) Sure.push_back(One);
		}
		std::stable_sort(Sure.begin(), Sure.end(), [Part](const Tried& A, const Tried& B) { return A.Good[Part] > B.Good[Part]; });
		size_t Took = 0;
		for (const Tried& One : Sure)
		{
			if (Took >= Most[Part]) break;
			if (std::any_of(Kept.begin(), Kept.end(), [&One](const SeaRush::Stand& O) { return (O.Eye - One.At.Eye).Length() < 3.0 && std::fabs(std::remainder(O.Yaw - One.At.Yaw, 360.0)) < 50.0; })) continue;
			Kept.push_back(One.At);
			++Took;
		}
		if (bSay) std::fprintf(stderr, "  part %d: %zu found, %zu sure, %zu kept, best %.2f\n", Part, Found.size(), Sure.size(), Took, Sure.empty() ? 0.0 : Sure[0].Good[Part]);
	}
	if (bSay)
	{
		std::fprintf(stderr, "%s: %zu places, %zu looked at, %d with room, %zu kept\n", Name.c_str(), Every0, Order.size(), Roomy, Kept.size());
		for (const SeaRush::Stand& S : Kept)
		{
			std::fprintf(stderr, "  eye %6.1f %5.1f %5.1f yaw %4.0f good %.2f %.2f |", S.Eye.X, S.Eye.Y, S.Eye.Z, S.Yaw, S.Good[0], S.Good[1]);
			const int Part = S.Good[1] > S.Good[0] ? 1 : 0;
			const SeaRush::Shot T = SeaRush::Judge(S, Crews[Part][0], Every, static_cast<SeaRush::Part>(Part), Vec{});
			std::fprintf(stderr, " part %d crew 0: worth %.2f, %.1f men, nearest %.1f, yaw %.0f to %.0f, up %.0f to %.0f\n", Part, T.Worth, T.Men, T.Nearest, T.Yaw0, T.Yaw1, T.Up0, T.Up1);
		}
	}
	std::printf("  \"%s\": {\"near_points\": %u, \"stands\": [", Name.c_str(), Hers.Points);
	const char* Before = "";
	for (const SeaRush::Stand& S : Kept)
	{
		std::printf("%s\n    {\"eye\": [%.2f, %.2f, %.2f], \"yaw\": %.0f, \"good\": [%d, %d], \"far\": \"%s\"}", Before, S.Eye.X, S.Eye.Y, S.Eye.Z, S.Yaw, static_cast<int>(std::lround(100.0 * S.Good[0])), static_cast<int>(std::lround(100.0 * S.Good[1])), SeaRush::Written(S.Far).c_str());
		Before = ",";
	}
	std::printf("]}");
	return 0;
}
