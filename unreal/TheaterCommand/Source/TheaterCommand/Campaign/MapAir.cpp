#include "Campaign/MapAir.h"

#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>

namespace MapAir
{
	const char* const BedName[Beds] = { "map_sea", "map_shore", "map_land", "map_snow", "map_desert", "map_town", "map_harbour", "map_front", "map_sky", "map_camp", "map_train", "map_rain" };

	bool Rules::Read(const std::string& JsonText, std::string& OutError)
	{
		LandJson::Json Told;
		if (!LandJson::Parse(JsonText, Told, OutError)) return false;
		const LandJson::Json& Map = Told["map"];
		for (int B = 0; B < Beds; ++B) FullDb[B] = Map["fullDb"][BedName[B]].Num(FullDb[B]);
		const auto Take = [&Map](const char* Name, double& Into) { Into = Map[Name].Num(Into); };
		Take("lowDb", LowDb);
		Take("highDb", HighDb);
		Take("low", Low);
		Take("high", High);
		Take("hold", Hold);
		Take("reach", Reach);
		Take("reachLeast", ReachLeast);
		Take("reachMost", ReachMost);
		Most = static_cast<int>(Map["most"].Num(Most));
		return true;
	}

	namespace
	{
		/** From 0 at From to 1 at To, eased at both ends. */
		double Eased(double X, double From, double To)
		{
			const double T = std::clamp((X - From) / std::max(1e-6, To - From), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}

		double Part(double X) { return std::clamp(X, 0.0, 1.0); }
	}

	double Near(double Away, double Size, double Reach)
	{
		return 1.0 - Eased(Away, Size * 0.55, Size + std::max(1.0, Reach));
	}

	void PointAt(int Which, double& OutX, double& OutY)
	{
		const double Out = std::sqrt((Which + 0.5) / Points), Turn = Which * 2.399963;
		OutX = Out * std::cos(Turn);
		OutY = Out * std::sin(Turn);
	}

	void Levels(const Around& A, const Rules& R, double (&OutDb)[Beds])
	{
		// (Down: 1 with the camera on the ground, 0 from high up, where only the great things are heard)
		const double Down = 1.0 - Eased(A.Height, R.Low, R.High);
		const double Seen = 1.0 - Part(A.Hidden), Water = Part(A.Water), Dry = std::max(0.0, 1.0 - Water - Part(A.Hidden));
		const double Sand = std::min(Part(A.Sand), Dry), White = std::min(Part(A.White), Dry - Sand);
		double G[Beds] = {};
		G[Sea] = std::sqrt(Water) * (0.4 + 0.6 * Down);
		G[Shore] = std::sqrt(4.0 * Water * Dry) * Down;
		// (the wind blows over the haze too, or a camera over hidden ground would hear the sound break off)
		G[Land] = std::sqrt(Dry - Sand - White + Part(A.Hidden)) * (0.45 + 0.35 * Down);
		G[Snow] = std::sqrt(White) * (0.5 + 0.4 * Down);
		G[Desert] = std::sqrt(Sand) * (0.5 + 0.4 * Down);
		G[Town] = Part(A.Town) * Down;
		G[Harbour] = Part(A.Harbour) * Down;
		G[Camp] = 0.9 * Part(A.Camp) * Down;
		G[Train] = 0.9 * Part(A.Train) * Down;
		G[Front] = Part(A.Front) * (0.5 + 0.35 * Down);
		G[Sky] = Part(A.Sky) * (0.55 + 0.25 * Down);
		G[Rain] = std::sqrt(Part(A.Wet)) * (0.35 + 0.55 * Down) * std::sqrt(Seen);

		// (the loudest few are kept; of two as loud the earlier in the list, so that they never flicker between them)
		int Order[Beds];
		for (int B = 0; B < Beds; ++B) Order[B] = B;
		std::stable_sort(Order, Order + Beds, [&G](int L, int M) { return G[L] > G[M]; });
		double Power = 0.0;
		for (int Rank = 0; Rank < Beds; ++Rank)
		{
			double& One = G[Order[Rank]];
			if (Rank >= R.Most || One < 0.01) One = 0.0;
			Power += One * One;
		}
		const double Whole = R.HighDb + (R.LowDb - R.HighDb) * Down - (Power > 1.0 ? R.Hold * 20.0 * std::log10(Power) : 0.0);
		for (int B = 0; B < Beds; ++B) OutDb[B] = G[B] > 0.0 ? R.FullDb[B] + 20.0 * std::log10(G[B]) + Whole : Off;
	}

	/** A loop comes and goes over about this long: slower than a battle's, since a camera swept over the map would make them flicker. */
	static constexpr float MapRideSeconds = 2.2f;

	Mixer::Mixer() : Loops(Beds, MapRideSeconds) {}

	void Mixer::Tell(const Around& A)
	{
		double Db[Beds];
		Levels(A, R, Db);
		for (int B = 0; B < Beds; ++B) Loops.Want(B, Db[B] <= Off ? 0.0f : static_cast<float>(std::pow(10.0, Db[B] / 20.0)));
	}
}
