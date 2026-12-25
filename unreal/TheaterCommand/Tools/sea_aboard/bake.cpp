// Writes one ship's part of Content/Data/SeaAboard.json (Battle/SeaAboard; Tools/sea_aboard/bake.sh): at every light gun with men by
// it, how many of their faces each place for the camera shows, tried against her finest model triangle by triangle.
//
//   bake <Content/Models/Ships> NAME        her line of the file, on stdout
#include "ships.h"

#include <cstdio>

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
	std::map<int, std::string> Guns;
	for (const ShipGunPlaces::Place& Gun : Her.Guns)
	{
		SeaAboard::Crew Men;
		if (!SeaAboard::CrewOf(Ship, Gun.N, Men)) continue;
		std::string Row;
		for (int Which = 0; Which < SeaAboard::Places; ++Which) Row += static_cast<char>('0' + AboardBench::FacesFrom(Ship, Hers, Men, SeaAboard::PlaceOf(Men, Which)));
		if (Row.find_first_not_of('0') != std::string::npos) Guns[Gun.N] = Row;
	}
	std::printf("  \"%s\": {\"near_points\": %u, \"guns\": {", Argv[2], Hers.Points);
	const char* Before = "";
	for (const auto& [N, Row] : Guns)
	{
		std::printf("%s\n    \"%d\": \"%s\"", Before, N, Row.c_str());
		Before = ",";
	}
	std::printf("}}");
	return 0;
}
