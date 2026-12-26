// The made battles the effects kit's own tests are fought with: one on land, one in the air, one at sea, and one raid as
// thick as the target's flak and smoke are on the owner's Mac. The kit's own code, no engine, with the game's recipe
// (Content/Effects/battle-fx.json) and the overlays each kind of battle lays on it. A scene tells a kit, call for call,
// what the game would, by dice of its own, so any number of kits can be told the same battle side by side.
//
// fx_brisk_test.cpp holds the kit's quicker way to its plain one with them, Tools/fx_cores the kit laid over several
// cores to the kit laid on one.
#pragma once

#include "../fx_lamps/fx_lamps_recipe.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace FxScenes
{
	using FxLamps::JsonRecipe;
	using TheaterFx::Battle;
	using TheaterFx::Rgb;
	using TheaterFx::Vec;

	inline int Checks = 0, Failed = 0;
	inline std::string Base, Overlays;

	inline void Check(bool bOk, const std::string& What, const std::string& Got)
	{
		++Checks;
		if (!bOk)
		{
			++Failed;
		}
		std::printf("  %s %-58s %s\n", bOk ? "ok  " : "FAIL", What.c_str(), Got.c_str());
	}

	inline JsonRecipe With(const std::vector<std::string>& Over)
	{
		JsonRecipe R;
		if (!FxLamps::LoadRecipe(Base.c_str(), R))
		{
			std::printf("  FAIL no recipe %s\n", Base.c_str());
			++Failed;
		}
		for (const std::string& Name : Over)
		{
			const std::string Path = Overlays + "/" + Name + ".json";
			if (!FxLamps::LoadRecipe(Path.c_str(), R))
			{
				std::printf("  FAIL no overlay %s\n", Path.c_str());
				++Failed;
			}
		}
		return R;
	}

	/** A made battle's own dice: the same throws for both kits, and on every machine. */
	struct Throws
	{
		uint32_t Is = 12345u;
		double U(double A, double B)
		{
			Is = Is * 1664525u + 1013904223u;
			return A + (B - A) * (static_cast<double>(Is >> 8) / 16777215.0);
		}
		int Of(int Many) { return std::min(Many - 1, static_cast<int>(U(0.0, static_cast<double>(Many)))); }
	};

	inline double Rolling(void*, double X, double Y) { return 3.0 * std::sin(X / 90.0) * std::cos(Y / 70.0); }
	inline double Flat(void*, double, double) { return 0.0; }
	inline Vec OnField(double X, double Y, double Up) { return Vec(X, Y, Rolling(nullptr, X, Y) + Up); }

	inline Battle::View Aim(const Vec& Eye, const Vec& To, double LensDegrees)
	{
		Battle::View L;
		L.Eye = Eye;
		L.Forward = (To - Eye).Unit();
		L.Right = L.Forward.Cross(Vec(0.0, 0.0, 1.0)).Unit();
		L.Up = L.Right.Cross(L.Forward).Unit();
		L.HalfAcross = std::tan(LensDegrees * 0.5 * 3.14159265358979 / 180.0);
		L.HalfUp = L.HalfAcross * 9.0 / 16.0;
		L.PixelsPerRadian = 2560.0 / (2.0 * L.HalfAcross);
		L.Sun = Vec(0.4, 0.3, 0.7).Unit();
		L.SunLight = Rgb(1.0f, 0.97f, 0.9f);
		L.SmokeLight = Rgb(0.95f, 0.93f, 0.9f);
		return L;
	}

	/** One battle: how a kit is set up for it, what it is told by the clock, and where the eye is then. */
	struct Scene
	{
		const char* Name;
		std::vector<std::string> Over;
		double Seconds, Step;
		std::function<void(Battle&, const JsonRecipe&)> Begin;
		std::function<std::function<void(Battle&, double, double)>()> Teller; // (a fresh one a kit: its dice are its own)
		std::function<Battle::View(double)> Eye;
	};

	inline Scene LandScene()
	{
		Scene S;
		S.Name = "land";
		S.Over = { "battle-fx-film", "battle-fx-guns" };
		S.Seconds = 30.0;
		S.Step = 0.05;
		S.Begin = [](Battle& Kit, const JsonRecipe& Fx)
		{
			Kit.Setup(&Fx, &Rolling, nullptr, 3u);
			Kit.SetFilmFires(true, false);
			Kit.SetSoftContact(0.1);
			Kit.SetWholeHaze(true); // (as ALandBattle::Open asks since 26 December: low smoke whole from above)
			Kit.SetScars(true);
			Kit.SetLandGrade(true);
			Kit.SetFromAbove(true);
			Kit.SetWind(Vec(2.0, 1.0, 0.0));
			Kit.SetSky(150.0, 160.0, 170.0);
		};
		S.Teller = []()
		{
			struct Clocks
			{
				Throws D;
				double Shell = 0.0, Gun = 0.0, Mg = 0.0, Wreck = 2.0;
				int Wrecks = 0;
			};
			auto C = std::make_shared<Clocks>();
			return [C](Battle& Kit, double Now, double)
			{
				static const char* const Sizes[] = { "grenade", "light", "mortar", "gun75", "how105", "how150", "bomb250" };
				static const char* const Grounds[] = { "earth", "sand", "snow", "mud", "town", "rock", "woods" };
				Throws& D = C->D;
				for (int I = 0; I < 24; ++I)
				{
					const double X = -400.0 + I * 30.0 + Now * 2.2, Y = -260.0 + (I % 6) * 30.0 + Now * 1.4;
					Kit.VehicleDust(Now, I, OnField(X, Y, 0.4), Vec(4.0, 2.5, 0.0), Grounds[I % 4], I % 3 != 0);
				}
				while (C->Shell < Now)
				{
					const double X = D.U(-300.0, 300.0), Y = D.U(-100.0, 350.0);
					const int Size = D.Of(7), Ground = D.Of(7);
					Kit.Shell(Now, OnField(X, Y, 0.0), Sizes[Size], Grounds[Ground], D.U(0.0, 1.0) < 0.1);
					C->Shell += D.U(0.1, 0.5);
				}
				while (C->Gun < Now)
				{
					static const char* const Guns[] = { "tank_gun", "at_gun", "howitzer", "mortar" };
					const double X = D.U(-300.0, 300.0), Y = D.U(-250.0, -100.0);
					Kit.Muzzle(Now, OnField(X, Y, 2.0), Vec(0.1, 1.0, 0.02).Unit(), Guns[D.Of(4)], "earth");
					Kit.Glance(Now, OnField(X, 60.0, 1.5), Vec(0.1, 1.0, -0.05).Unit(), Vec(0.2, -0.9, 0.4).Unit());
					C->Gun += D.U(0.15, 0.6);
				}
				while (C->Mg < Now)
				{
					const int Gun = D.Of(60);
					const double X = -300.0 + Gun * 10.0, To = D.U(-300.0, 300.0);
					Kit.Shots(Now, Gun, OnField(X, -120.0, 0.7), OnField(To, 200.0, 1.0), Gun % 3 == 0 ? "rifle" : "mg", 12, 12.0, "earth");
					C->Mg += D.U(0.05, 0.2);
				}
				if (Now > C->Wreck && C->Wrecks < 9)
				{
					const double X = D.U(-200.0, 200.0), Y = D.U(-60.0, 200.0);
					const int No = C->Wrecks++;
					Kit.Burn(Now, OnField(X, Y, 1.5), No % 4 == 0 ? 14.0 : 3.5, 20.0, 500 + No);
					if (No % 2 == 0)
					{
						Kit.CookOff(Now, OnField(X, Y, 2.0), Vec(0.0, 0.0, 1.0), 2.5, 9, 14.0, 5.0, -1.0, 700 + No);
						Kit.Vent(Now, OnField(X + 8.0, Y, 2.0), 1.0, 12.0, 800 + No);
					}
					if (No % 3 == 0)
					{
						Kit.Screen(Now, OnField(X + 40.0, Y, 0.0), 50.0, 60.0, "wp", 900 + No);
						Kit.FuelBall(Now, OnField(X, Y, 2.0), 12.0);
						Kit.OilFire(Now, 300 + No, OnField(X - 60.0, Y + 40.0, 0.0), 12.0, "sunk");
					}
					C->Wreck += 3.0;
				}
			};
		};
		S.Eye = [](double Now)
		{
			const double A = Now * 0.05;
			const int Kind = static_cast<int>(Now / 5.0) % 4;
			const Vec Eye = Kind == 0 ? Vec(-170.0 * std::cos(A), -190.0, 45.0) : Kind == 1 ? OnField(-60.0, -140.0, 2.2) : Kind == 2 ? Vec(-250.0, -420.0, 190.0) : OnField(20.0 + 3.0 * Now, 40.0, 3.0);
			return Aim(Eye, Vec(30.0 * std::sin(A * 9.0), 60.0, 2.0), Kind == 1 ? 45.0 : 70.0);
		};
		return S;
	}

	inline Scene AirScene()
	{
		Scene S;
		S.Name = "air";
		S.Over = { "battle-fx-air-flak", "battle-fx-air-guns", "battle-fx-air-cases", "battle-fx-air-tracers", "battle-fx-air-shipflak", "battle-fx-air-spurt", "battle-fx-air-vapour", "battle-fx-air-fine" };
		S.Seconds = 40.0;
		S.Step = 0.05;
		S.Begin = [](Battle& Kit, const JsonRecipe& Fx)
		{
			Kit.Setup(&Fx, &Flat, nullptr, 3u);
			Kit.SetDrawBeyond(Kit.AirBeyond());
			Kit.SetFilmFires(false, true);
			Kit.SetWind(Vec(6.0, 2.0, 0.0));
			Kit.SetSky(150.0, 170.0, 190.0);
		};
		S.Teller = []()
		{
			struct Clocks
			{
				Throws D;
				double Flak = 0.0, Hit = 0.0, Fall = 5.0;
				int Falls = 0;
			};
			auto C = std::make_shared<Clocks>();
			return [C](Battle& Kit, double Now, double Step)
			{
				static const char* const Smokes[] = { "smoke", "fire", "fuel", "glycol", "oil", "streak", "doused", "mist" };
				static const char* const Parts[] = { "", "skin", "engine", "tank", "glass" };
				Throws& D = C->D;
				auto At = [](int I, double T) { return Vec(120.0 * T + (I % 4) * 60.0, (I / 4) * 70.0 - 100.0 + 12.0 * std::sin(0.4 * T + I), 4000.0 + (I % 3) * 25.0); };
				for (int I = 0; I < 16; ++I)
				{
					const Vec Is = At(I, Now), Goes = (At(I, Now + 0.05) - At(I, Now - 0.05)) * 10.0;
					if (Now <= 1.0 + I && 1.0 + I < Now + Step)
					{
						Kit.TrailStart(Now, 100 + I, Is, Goes, Smokes[I % 8], I % 2 == 0 ? 31.0 : 11.0);
					}
					else if (Now > 1.0 + I && Now < 24.0 + I)
					{
						Kit.TrailMove(Now, 100 + I, Is, Goes, 1.0);
					}
					else if (Now >= 24.0 + I && Now - Step < 24.0 + I)
					{
						Kit.TrailStop(100 + I);
					}
					if (static_cast<int>(Now * 0.5 + I) % 3 == 0)
					{
						Kit.AirGun(Now, I, Is, Vec(I % 2 == 0 ? 1.0 : 0.3, 0.4, -0.1).Unit(), Goes, I % 3 == 0 ? "cannon20" : I % 3 == 1 ? "hmg" : "rifle");
					}
					else
					{
						Kit.AirGunStop(I);
					}
				}
				while (C->Flak < Now)
				{
					const Vec Near = At(D.Of(16), Now);
					Kit.AirFlak(Now, Near + Vec(D.U(-400.0, 700.0), D.U(-400.0, 400.0), D.U(-150.0, 150.0)), "heavy");
					C->Flak += D.U(0.05, 0.4);
				}
				while (C->Hit < Now)
				{
					Kit.AirHit(Now, At(D.Of(16), Now), Vec(0.2, 0.4, 0.9).Unit(), Vec(120.0, 0.0, 0.0), D.U(0.0, 1.0) < 0.5 ? "cannon20" : "hmg", Parts[D.Of(5)]);
					C->Hit += D.U(0.05, 0.5);
				}
				if (Now > C->Fall && C->Falls < 5)
				{
					const int No = C->Falls++;
					Kit.AirFall(Now, 50 + No, At(No * 3, Now), Vec(90.0, 10.0, -20.0), No % 2 == 0 ? "fire" : "smoke", 31.0, 0.0);
					Kit.FuelBall(Now, At(No * 3 + 1, Now), 20.0, Vec(100.0, 0.0, -10.0));
					Kit.BombStick(Now, 1000 + No, Vec(120.0 * Now + 200.0, -100.0, 0.0), Vec(120.0 * Now + 700.0, 60.0, 0.0), 8, "bomb500", No % 2 == 0 ? "town" : "water", 2.0);
					C->Fall += 5.0;
				}
			};
		};
		S.Eye = [](double Now)
		{
			const int Kind = static_cast<int>(Now / 6.0) % 4;
			const Vec Of(120.0 * Now + 90.0, 0.0, 4020.0);
			const Vec Off = Kind == 0 ? Vec(-90.0, -60.0, 30.0) : Kind == 1 ? Vec(-600.0, -900.0, 200.0) : Kind == 2 ? Vec(-260.0, 5.0, 4.0) : Vec(300.0, 500.0, 900.0);
			return Aim(Of + Off, Of + Vec(0.0, 40.0 * std::sin(0.5 * Now), 0.0), 60.0);
		};
		return S;
	}

	inline Scene SeaScene()
	{
		Scene S;
		S.Name = "sea";
		S.Over = { "battle-fx-film", "battle-fx-sea-splashes", "battle-fx-sea-torpedo", "battle-fx-sea-cases", "battle-fx-sea-tracers" };
		S.Seconds = 30.0;
		S.Step = 0.05;
		S.Begin = [](Battle& Kit, const JsonRecipe& Fx)
		{
			Kit.Setup(&Fx, &Flat, nullptr, 3u);
			Kit.UseSea();
			Kit.SetFilm(true, true);
			Kit.SetWind(Vec(5.0, -3.0, 0.0));
			Kit.SetSky(140.0, 155.0, 175.0);
		};
		S.Teller = []()
		{
			struct Clocks
			{
				Throws D;
				double Salvo = 0.5, Aa = 0.0;
				int Salvos = 0;
				bool bLit = false;
			};
			auto C = std::make_shared<Clocks>();
			return [C](Battle& Kit, double Now, double)
			{
				static const char* const Guns[] = { "naval_heavy", "naval_medium", "naval_light", "ship_main" };
				Throws& D = C->D;
				auto Ship = [](int I, double T) { return Vec(-600.0 + I * 420.0 + 11.0 * T, (I % 2) * 700.0, 9.0); };
				const Vec Way(11.0, 0.0, 0.0);
				if (!C->bLit)
				{
					C->bLit = true;
					Kit.Burn(Now, Ship(0, Now), 18.0, 60.0, 1, true);
					Kit.Burn(Now, Ship(2, Now), 6.0, 60.0, 2, true);
					Kit.Steam(Now, 3, Ship(1, Now) + Vec(0.0, 0.0, 14.0), Vec(0.1, 0.0, 1.0).Unit(), 1.0, 20.0);
					Kit.OilFire(Now, 4, Vec(150.0, 380.0, 0.0), 45.0, "sunk");
					Kit.ScreenLay(Now, 5, Ship(3, Now), Way, true);
				}
				Kit.BurnMove(Now, 1, Ship(0, Now), Way);
				Kit.BurnMove(Now, 2, Ship(2, Now), Way);
				Kit.SteamMove(Now, 3, Ship(1, Now) + Vec(0.0, 0.0, 14.0), Vec(0.1, 0.0, 1.0).Unit(), Way);
				if (Now < 18.0)
				{
					Kit.ScreenLay(Now, 5, Ship(3, Now), Way, true);
				}
				else
				{
					Kit.ScreenLayStop(Now, 5);
				}
				if (Now > C->Salvo)
				{
					const int No = C->Salvos++, From = No % 4;
					for (int Gun = 0; Gun < 4; ++Gun)
					{
						Kit.Muzzle(Now, Ship(From, Now) + Vec(-30.0 + 20.0 * Gun, 0.0, 6.0), Vec(0.1, From % 2 == 0 ? 1.0 : -1.0, 0.15).Unit(), Guns[(No + Gun / 2) % 4], "water");
					}
					for (int Fell = 0; Fell < 3; ++Fell)
					{
						const Vec Near = Ship((From + 1) % 4, Now) + Vec(D.U(-160.0, 160.0), D.U(-160.0, 160.0), -9.0);
						Kit.SeaSplash(Now, Vec(Near.X, Near.Y, 0.0), Fell == 0 ? 356.0 : Fell == 1 ? 203.0 : 127.0, No % 3 == 0 ? "red" : "");
					}
					if (No % 4 == 1)
					{
						Kit.Shell(Now, Ship((From + 1) % 4, Now), "torpedo", "water");
						Kit.Shell(Now, Ship((From + 2) % 4, Now) + Vec(10.0, 0.0, 4.0), "how150", "water", true);
					}
					C->Salvo += D.U(0.6, 1.6);
				}
				while (C->Aa < Now)
				{
					Kit.Muzzle(Now, Ship(D.Of(4), Now) + Vec(D.U(-40.0, 40.0), 0.0, 8.0), Vec(0.3, 0.2, 0.9).Unit(), "ship_aa", "water");
					C->Aa += D.U(0.05, 0.3);
				}
			};
		};
		S.Eye = [](double Now)
		{
			const int Kind = static_cast<int>(Now / 5.0) % 3;
			const Vec Of(-180.0 + 11.0 * Now, 300.0, 15.0);
			const Vec Off = Kind == 0 ? Vec(-300.0, -700.0, 60.0) : Kind == 1 ? Vec(-420.0, -340.0, 12.0) : Vec(-1500.0, -4200.0, 500.0);
			return Aim(Of + Off, Of + Vec(60.0 * std::sin(0.4 * Now), 0.0, 0.0), 55.0);
		};
		return S;
	}

	/** A raid over its target as the owner's Mac had it at its thickest (24 December: about 2,700 puffs of 3,000): 48 bombers,
	 * twelve of them trailing, flak all round, eight sticks of bombs. */
	inline Scene RaidScene()
	{
		Scene S = AirScene();
		S.Name = "raid";
		S.Seconds = 16.0;
		S.Step = 1.0 / 30.0;
		S.Teller = []()
		{
			struct Clocks
			{
				Throws D;
				double Flak = 0.0, Hit = 0.0, Fall = 3.0;
				int Falls = 0, Told = 0;
			};
			auto C = std::make_shared<Clocks>();
			return [C](Battle& Kit, double Now, double)
			{
				static const char* const Smokes[] = { "smoke", "fire", "fuel", "glycol", "oil", "streak", "doused", "mist" };
				Throws& D = C->D;
				const int No = ++C->Told;
				const Vec Goes(90.0, 0.0, 0.0);
				auto At = [](int I, double T) { return Vec(90.0 * T + (I % 6) * 45.0, (I / 6) * 60.0 - 200.0, 4000.0 + (I % 3) * 25.0); };
				for (int I = 0; I < 48; ++I)
				{
					const Vec Is = At(I, Now);
					if (I % 4 == 0 && No == 1 + I)
					{
						Kit.TrailStart(Now, 100 + I, Is, Goes, Smokes[(I / 4) % 8], 31.0);
					}
					else if (I % 4 == 0 && No > 1 + I)
					{
						Kit.TrailMove(Now, 100 + I, Is, Goes, 1.0);
					}
					if (static_cast<int>(Now * 0.5 + I) % 3 == 0)
					{
						Kit.AirGun(Now, I, Is, Vec(I % 2 == 0 ? 1.0 : 0.3, 0.4, -0.1).Unit(), Goes, I % 3 == 0 ? "cannon20" : I % 3 == 1 ? "hmg" : "rifle");
					}
					else
					{
						Kit.AirGunStop(I);
					}
				}
				while (C->Flak < Now)
				{
					Kit.AirFlak(Now, At(D.Of(48), Now) + Vec(D.U(-300.0, 900.0), D.U(-500.0, 500.0), D.U(-150.0, 150.0)), "heavy");
					C->Flak += D.U(0.02, 0.1);
				}
				while (C->Hit < Now)
				{
					Kit.AirHit(Now, At(D.Of(48), Now), Vec(0.2, 0.4, 0.9).Unit(), Goes, "hmg", "skin");
					C->Hit += D.U(0.05, 0.3);
				}
				if (Now > C->Fall && C->Falls < 8)
				{
					const int Fell = C->Falls++;
					Kit.AirFall(Now, 500 + Fell, At(Fell * 5, Now), Vec(90.0, 10.0, -20.0), "fire", 31.0, 0.0);
					Kit.BombStick(Now, 1000 + Fell, Vec(90.0 * Now + 100.0, -100.0 + 40.0 * Fell, 0.0), Vec(90.0 * Now + 700.0, 60.0, 0.0), 10, "bomb500", "town", 2.0);
					C->Fall += 1.0;
				}
			};
		};
		S.Eye = [](double Now)
		{
			const Vec Of(90.0 * Now + 110.0, 0.0, 4000.0);
			return Aim(Of + Vec(-700.0, -900.0, 260.0), Of, 60.0);
		};
		return S;
	}

	inline bool SameBits(const void* A, const void* B, size_t Bytes) { return Bytes == 0 || std::memcmp(A, B, Bytes) == 0; }

	/** What the last frames of two kits told the same battle differ in, to the last bit; empty: in nothing. */
	inline const char* UnlikeIn(Battle& Old, int LaidOld, Battle& New, int LaidNew, double Now)
	{
		const size_t Points = static_cast<size_t>(LaidOld) * static_cast<size_t>(Old.PerPuff());
		Battle::Lamp LampOld[8], LampNew[8];
		const int LitOld = Old.Lamps(Now, LampOld, 8, 1.0), LitNew = New.Lamps(Now, LampNew, 8, 1.0);
		bool bLampsSame = LitOld == LitNew;
		for (int I = 0; I < LitOld && bLampsSame; ++I)
		{
			bLampsSame = SameBits(&LampOld[I].At, &LampNew[I].At, sizeof(Vec)) && SameBits(&LampOld[I].Strength, &LampNew[I].Strength, sizeof(LampOld[I].Strength));
		}
		return LaidOld != LaidNew ? "the puffs laid"
			: Old.PuffsAsked() != New.PuffsAsked() ? "the puffs asked for"
			: Old.PerPuff() != New.PerPuff() ? "the points a puff"
			: !SameBits(Old.Points().data(), New.Points().data(), Points * sizeof(Vec)) ? "a point's place"
			: !SameBits(Old.Colours().data(), New.Colours().data(), Points * 4) ? "a point's colour"
			: Old.Films().size() != New.Films().size() || !SameBits(Old.Films().data(), New.Films().data(), Old.Films().size() * sizeof(float)) ? "a filmed fire's picture"
			: !bLampsSame ? "a lamp"
			: "";
	}
}
