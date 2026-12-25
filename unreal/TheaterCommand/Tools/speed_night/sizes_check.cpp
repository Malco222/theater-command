// sizes_check.cpp: the arithmetic of tc.Speed.PictureSizes, checked against the game's own plain headers.
//
//   c++ -std=c++20 -Wall -Wextra -Wshadow -Werror -I Source/TheaterCommand Tools/speed_night/sizes_check.cpp
//       Source/TheaterCommand/Battle/ShipFineCore.cpp Source/TheaterCommand/Battle/ShipPaintCore.cpp -o sizes_check
// (one command, from unreal/TheaterCommand), then ./sizes_check
//
// Not part of the game (Tools is not built by Unreal): tests/speed-leftovers.test.ts compiles and runs it where a
// compiler is at hand. It holds that at a share of 1, as the switch comes, no man and no ship changes; that at a half
// a man's two finer sizes begin where they do in a plain window of half the lines and his farthest size does not move;
// that a man about a mark does not flicker; and that a ship changes only from her middle form to her far one, her
// nearest form untouched. The ships' limits are worked out here as AAirStage::ShowFine works them out.
#include "Battle/LandClothPack.h"
#include "Battle/ShipFineCore.h"
#include <algorithm>
#include <cstdio>
#include <vector>
static int Fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++Fails; std::printf("FAIL: " __VA_ARGS__); std::printf("\n"); } } while (0)
int main()
{
	// 1. At a share of 1 (and at nonsense shares) the answer is the old one, for every size and every level he may be at.
	for (int Now = -1; Now <= 3; ++Now)
	{
		for (double Px = 1.0; Px < 2400.0; Px += 0.37)
		{
			const int Old = LandClothPack::LevelOf(Px, Now);
			for (const double Fine : { 1.0, 0.0, -1.0, 1.5, 2.0 })
			{
				CHECK(LandClothPack::LevelOf(Px, Now, Fine) == Old, "share %.1f changes the level at %.2f px from %d", Fine, Px, Now);
			}
		}
	}
	// 2. At a half: the two finer marks stand at twice the window's pixels, the farthest where it was.
	for (int Now = -1; Now <= 3; ++Now)
	{
		for (double Px = 1.0; Px < 2400.0; Px += 0.37)
		{
			const int Half = LandClothPack::LevelOf(Px, Now, 0.5);
			const int PlainAtHalf = LandClothPack::LevelOf(Px * 0.5, Now); // a plain window of the picture's size
			const int Old = LandClothPack::LevelOf(Px, Now);
			CHECK(Half >= Old, "a half makes a man finer at %.2f px (from %d: %d, was %d)", Px, Now, Half, Old);
			if (Half <= 1 || PlainAtHalf <= 1) CHECK(Half == std::min(PlainAtHalf, 2), "the finer sizes at %.2f px from %d: %d, a plain window of half the lines %d", Px, Now, Half, PlainAtHalf);
			CHECK((Half == 3) == (Old == 3), "the farthest size moved at %.2f px from %d", Px, Now);
		}
	}
	// 3. With give: a man walking away and back does not flicker, at a half as at 1.
	for (const double Fine : { 1.0, 0.5 })
	{
		int L = 0, Changes = 0;
		for (int Step = 0; Step < 4000; ++Step)
		{
			const double Px = 900.0 / Fine * 0.5 + 12.0 * ((Step % 2) ? 1.0 : -1.0); // jitters about a mark
			const int N = LandClothPack::LevelOf(Px, L, Fine);
			Changes += N != L;
			L = N;
		}
		CHECK(Changes <= 1, "a man jittering about a mark changes size %d times at share %.1f", Changes, Fine);
	}
	// 4. Ships: the middle limit by the picture, capped before the nearest form's fetch; the nearest untouched.
	const ShipFineCore::Limits Own;
	for (const double Share : { 1.0, 0.5, 0.4, 0.75 })
	{
		ShipFineCore::Limits Now = Own;
		if (Share < 1.0 && Own.MidFrom > 0.0)
		{
			Now.MidFrom = std::min(Own.MidFrom / Share, 0.9 * Own.NearFetch);
			Now.MidKeep = Now.MidFrom * Own.MidKeep / Own.MidFrom;
		}
		CHECK(Now.NearFrom == Own.NearFrom && Now.NearKeep == Own.NearKeep && Now.NearFetch == Own.NearFetch, "the nearest form moved");
		CHECK(Now.MidKeep < Now.MidFrom && Now.MidFrom < Own.NearFetch, "the middle limit %.0f/%.0f is out of order at share %.2f", Now.MidFrom, Now.MidKeep, Share);
		std::printf("share %.2f: middle from %.0f, kept to %.0f (window pixels); nearest from %.0f\n", Share, Now.MidFrom, Now.MidKeep, Now.NearFrom);
		for (double Px = 10.0; Px < 900.0; Px += 1.0)
		{
			std::vector<ShipFineCore::Seen> A(1), B(1);
			A[0].Pixels = B[0].Pixels = Px; A[0].bNearReady = B[0].bNearReady = true;
			ShipFineCore::Choose(A, Own); ShipFineCore::Choose(B, Now);
			CHECK(static_cast<int>(B[0].Want) == static_cast<int>(A[0].Want) || (A[0].Want == ShipFineCore::Form::Mid && B[0].Want == ShipFineCore::Form::Far), "a ship %.0f px long changed otherwise than from middle to far", Px);
			if (Share == 1.0) CHECK(B[0].Want == A[0].Want, "share 1 changed a ship");
		}
	}
	std::printf(Fails ? "%d FAILED\n" : "all right (%d)\n", Fails);
	return Fails ? 1 : 0;
}
