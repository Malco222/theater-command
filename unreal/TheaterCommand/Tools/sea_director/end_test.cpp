// How a ship goes down (Battle/ShipEnd.h): the cloud test. The formulas were AAirStage::MoveShip's own until the film camera had to
// know them too: Before is them as they stood there, and the two must agree to the last bit. Then what the camera is told: when she
// is under, how high her sides stand, what of her still shows, where her last air comes up and which acts are worth a picture.
#include "Battle/ShipEnd.h"

#include <cstdio>

namespace
{
	int Failed = 0, Asked = 0;
	void Is(bool bIt, const std::string& What)
	{
		++Asked;
		if (!bIt)
		{
			++Failed;
			std::printf("FAILED %s\n", What.c_str());
		}
	}

	double Ease(double X) { X = std::clamp(X, 0.0, 1.0); return X * X * (3.0 - 2.0 * X); }
	double EaseIn(double X) { X = std::clamp(X, 0.0, 1.0); return X * X; }
	ShipEnd::Pose Before(const ShipEnd::Hers& Ship, double T)
	{
		const double Settle = std::min(Ship.High * 0.3, 11.0), Under = Ship.High + 40.0, Side = Ship.Side;
		double Depth = 0.0, Pitch = 0.0, Roll = 0.0, Break = 0.0;
		if (Ship.How == "settle")
		{
			Depth = Settle * Ease(T / 45.0);
			Roll = (Ship.Roll >= 0.0 ? std::min(Ship.Roll, 25.0) : 7.0) * Side * Ease(T / 45.0);
			Pitch = 1.5 * Ease(T / 45.0);
		}
		else if (Ship.How == "sink")
		{
			Pitch = 14.0 * Ship.Down * Ease(T / 35.0);
			Roll = 5.0 * Side * Ease(T / 35.0);
			Depth = Under * EaseIn(T / 70.0);
		}
		else if (Ship.How == "capsize")
		{
			Roll = (Ship.bHarbour ? 150.0 : 165.0) * Side * Ease(T / 28.0);
			Depth = Ship.Beam * 0.25 * Ease(T / 28.0);
			if (!Ship.bHarbour) Depth += Under * EaseIn((T - 28.0) / 60.0);
		}
		else if (Ship.How == "explode" && Ship.bTorn)
		{
			Depth = T >= ShipTorn::Seconds ? Ship.High + 30.0 : 0.0;
		}
		else if (Ship.How == "explode")
		{
			Pitch = (Ship.bHarbour ? 5.0 : 20.0) * (Ship.Down < 0.0 ? -1.0 : 1.0) * Ease(T / (Ship.bHarbour ? 14.0 : 20.0));
			Depth = Ship.bHarbour ? Settle * 1.1 * Ease(T / 14.0) : Under * EaseIn(T / 30.0);
		}
		else if (Ship.How == "burn")
		{
			Roll = 4.0 * Side * Ease(T / 80.0);
			Depth = (Ship.bHarbour ? 2.5 : 1.5) * Ease(T / 200.0);
		}
		else if (Ship.How == "break")
		{
			Break = (Ship.bHarbour ? 12.0 : 28.0) * Ease(T / 25.0);
			Depth = Ship.bHarbour ? 6.0 * Ease(T / 20.0) : (Ship.High + 30.0) * EaseIn(T / 40.0);
		}
		ShipEnd::Pose P;
		P.Depth = Depth;
		P.Pitch = Pitch;
		P.Roll = Roll;
		P.Break = Break;
		return P;
	}
}

int main()
{
	const char* Ways[] = { "settle", "sink", "capsize", "explode", "burn", "break" };
	int Same = 0, All = 0;
	for (const char* How : Ways)
		for (const double Down : { -1.0, -0.15, 0.15, 1.0 })
			for (const double Side : { -1.0, 1.0 })
				for (const double Long : { 107.0, 123.0, 180.0, 263.0 })
					for (const bool bHarbour : { false, true })
						for (const bool bTorn : { false, true })
						{
							ShipEnd::Hers Ship;
							Ship.How = How;
							Ship.Down = Down;
							Ship.Side = Side;
							Ship.Roll = Down > 0.0 ? 18.0 : -1.0;
							Ship.Beam = 0.1 * Long;
							Ship.High = 0.19 * Long;
							Ship.bHarbour = bHarbour;
							Ship.bTorn = bTorn;
							for (double T = 0.0; T < 220.0; T += 0.37)
							{
								const ShipEnd::Pose A = ShipEnd::Lies(Ship, T), B = Before(Ship, T);
								++All;
								Same += A.Depth == B.Depth && A.Pitch == B.Pitch && A.Roll == B.Roll && A.Break == B.Break;
							}
							const std::string Which = std::string(How) + " " + std::to_string(static_cast<int>(Long)) + " m, down " + std::to_string(Down);
							ShipEnd::Act Acts[2];
							const bool bGreat = Long > 150.0;
							const int Count = ShipEnd::Acts(Ship, Long, bGreat, Acts);
							const bool bStays = bHarbour || Ship.How == "settle" || Ship.How == "burn";
							Is(bStays ? Count == 0 : Count >= 1, Which + ": acts at sea only, of a ship that goes to the bottom");
							for (int K = 0; K < Count; ++K)
								Is(Acts[K].From >= 0.0 && Acts[K].To > Acts[K].From + 5.0 && (K == 0 || Acts[K].From >= Acts[K - 1].To), Which + ": her acts follow each other, long enough to look at");
							if (bStays || (Ship.How == "explode" && bTorn)) continue;
							// (she is under when the last of her is, and a moment before that a little of her still shows)
							const double Gone = ShipEnd::Under(Ship, Long);
							double Aft = 0.0, Fore = 0.0;
							Is(Gone < 100.0 && !ShipEnd::Shows(Ship, Gone, Long, Aft, Fore) && ShipEnd::Shows(Ship, Gone - 1.0, Long, Aft, Fore), Which + ": under when the last of her is");
							const ShipEnd::Air Last = ShipEnd::LastAir(Ship, Long);
							Is(Last.At < Gone && Last.At > Gone - 4.0 && std::fabs(Last.Where) <= 0.4, Which + ": her last air as the sea closes over her, and over her");
							if (Ship.How == "sink" && std::fabs(Down) > 0.5) Is(Last.Where * Down < -0.25, Which + ": it comes up over the end that goes last");
							if (Count > 0 && Acts[Count - 1].bLast) Is(Acts[Count - 1].To > Gone && Acts[Count - 1].From < Last.At, Which + ": her last act holds her last air, and the sea after her");
						}
	Is(Same == All, "she lies as the stage laid her before: " + std::to_string(Same) + " of " + std::to_string(All));
	ShipEnd::Hers Ship;
	Ship.How = "sink";
	Is(ShipEnd::Boards(Ship, 114.0, -57.0) < 4.8 && ShipEnd::Boards(Ship, 114.0, 57.0) > 8.0, "a destroyer's side: 4.5 m aft, 8.5 at her stem");
	Ship.bFlat = true;
	Is(ShipEnd::Boards(Ship, 230.0, 0.0) > 16.0, "a carrier's flight deck");
	// Her burning oil: down the wind of her, whichever way she heads and it blows, and clear of her side.
	for (int Head = 0; Head < 360; Head += 15)
		for (int Wind = 5; Wind < 360; Wind += 10)
		{
			const double Rad = 0.017453292519943295, H = Head * Rad, From = Wind * Rad, Side = ShipEnd::OilSide(H, From);
			const double East = Side * std::cos(H), North = -Side * std::sin(H);
			Is(East * std::sin(From) + North * std::cos(From) < 1.0e-9, "her oil lies down the wind: heading " + std::to_string(Head) + ", wind from " + std::to_string(Wind));
		}
	for (const double Long : { 95.0, 114.0, 190.0, 270.0 })
		Is(ShipEnd::OilOff(0.1 * Long, Long, 0.12 * Long) - 0.12 * Long > 0.05 * Long + 8.0, "her oil lies clear of her side");
	if (Failed == 0) std::printf("end_test: %d checks passed, %d poses as before\n", Asked, Same);
	return Failed == 0 ? 0 : 1;
}
