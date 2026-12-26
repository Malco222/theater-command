// The sea against the ships (the row "hullsea"; Battle/HullSea, HullSeaRide and HullWash) held to its rules, with no Unreal:
//   - ships of four sizes steamed through light air to a gale, on the waves made for the level sea and on the real water's own:
//     what they do is a number, stays under its most, goes smoothly from picture to picture, and differs as it should (a rough sea
//     more than a calm one, a destroyer more than a battleship, the side the waves come to more than the lee);
//   - the water at their sides and on their plating: within its bounds, on the plating, never over her deck's edge;
//   - a recorded battle played twice, with and without: nothing the show tells differs but how the ships lie.
// Usage: hull_sea_test recording.json...        (hull_sea_test --source SRC: the game's own lines that it hangs on)
#include "Battle/AirHullSea.h"
#include "Battle/FleetSwell.h"
#include "Battle/FleetSpray.h"
#include "Battle/HullSeaRide.h"
#include "Battle/HullWash.h"
#include "Battle/SeaFeed.h"
#include "Battle/ShipDecks.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	int Checks = 0, Failed = 0;
	void Check(const char* What, bool bOk, const std::string& Got)
	{
		++Checks;
		Failed += bOk ? 0 : 1;
		std::printf("  %s  %s: %s\n", bOk ? "ok  " : "FAIL", What, Got.c_str());
	}
	std::string Said(const char* Form, ...)
	{
		char Buf[700];
		va_list All;
		va_start(All, Form);
		std::vsnprintf(Buf, sizeof(Buf), Form, All);
		va_end(All);
		return Buf;
	}
	/** A rule asked of every picture: how often it broke, and where first. */
	struct Rule
	{
		const char* What;
		explicit Rule(const char* Is) : What(Is) {}
		long long Held = 0, Broke = 0;
		std::string First;
		/** Where: what gives the words for it, asked for only where it broke. */
		template <typename WhereT> void Ask(bool bOk, const WhereT& Where)
		{
			++Held;
			if (!bOk && Broke++ == 0) First = Where();
		}
		void Tell() const { Check(What, Held > 0 && Broke == 0, std::to_string(Held) + " asked, " + std::to_string(Broke) + " broke it" + (First.empty() ? "" : ", first " + First)); }
	};

	struct Kind
	{
		const char* Name;
		double Long, Beam, Rake, Speed;
	};
	constexpr Kind Kinds[4] = { { "destroyer", 114.0, 11.0, 4.5, 14.0 }, { "cruiser", 186.0, 19.0, 7.0, 13.0 }, { "escort carrier", 156.0, 20.0, 3.0, 9.0 }, { "battleship", 263.0, 38.9, 11.0, 12.0 } };

	/** The waves of the real water, as FFleetSeaSheet::WavesAt reads them (its first three bands: shorter waves are left out). */
	struct Drawn final : HullSea::DrawnWater
	{
		FleetSwell::Field Field;
		FleetSwell::Sheet Frames[4];
		explicit Drawn(double Wind)
		{
			FleetSwell::Weather Told;
			Told.Wind = Wind;
			Told.Toward = 0.7;
			Told.Seed = 11;
			Told.Swell = HullSea::LeastSwell;
			Told.SwellLong = HullSea::SwellLong;
			Field.Begin(Told);
		}
		void SetTime(double T)
		{
			for (int B = 0; B < 4; ++B)
			{
				if (Field.Longest(B) > 7.0) Field.Make(B, T, nullptr, Frames[B]);
			}
		}
		double At(double X, double Y) const override
		{
			const FleetSwell::Sheet* All[4] = { &Frames[0], &Frames[1], &Frames[2], &Frames[3] };
			return Field.HeightAt(All, X, Y, 7.0, 2);
		}
		bool Shown() const override { return true; }
		double Significant() const override { return Field.Significant(); }
	};

	struct Tally
	{
		double Heel = 0.0, Pitch = 0.0, Heave = 0.0, MostHeel = 0.0, MostPitch = 0.0, White = 0.0, Threw = 0.0, Bare = 0.0;
		long long Pictures = 0, Hits = 0, HitsOn[2] = {}, Weather = 0, Lee = 0;
		std::vector<double> Heels;
		double Rms(double Sum) const { return std::sqrt(Sum / std::max<long long>(Pictures, 1)); }
	};
	struct Rules
	{
		Rule Numbers{ "every number is one" }, Limits{ "she never leans, pitches or lifts past her most" }, Smooth{ "she goes smoothly from one picture to the next" },
			Bounds{ "the water at her side stays within its bounds" }, Thrown{ "what is thrown up her side stands no lower than the water there, and falls back" },
			Struck{ "a hit lies on her side, with a strength from 0 to 1" }, Rests{ "no place is struck again within a second and a half" };
	};

	/** One ship on a straight way for Seconds. */
	template <typename SeaT> Tally Steam(SeaT& Sea, double Significant, const Kind& Of, double Toward, double Heading, double Seconds, double Rate, bool bDrawn, Rules& Held, int Key = 1, double Speed = -1.0, double X0 = 0.0)
	{
		Tally Out;
		HullSea::Fleet All;
		All.Begin(&Sea, Toward);
		HullSea::Ask Her;
		Her.Key = Key;
		Her.X = X0;
		Her.Heading = Heading;
		Her.Speed = Speed < 0.0 ? Of.Speed : Speed;
		Her.Long = Of.Long;
		Her.Beam = Of.Beam;
		Her.Rake = Of.Rake;
		HullSea::Usual(Her, Significant);
		HullSea::Ride Last;
		std::vector<HullSea::Hit> Hits;
		std::map<int, double> LastHit;
		const double Meets = -(std::cos(Toward) * std::cos(Heading) - std::sin(Toward) * std::sin(Heading)); // (over 0: the waves come to her starboard side)
		for (int K = 0; K < static_cast<int>(Seconds * Rate); ++K)
		{
			const double T = 50.0 + K / Rate;
			Sea.SetTime(T);
			All.Look(bDrawn, Her.X, Her.Y + 200.0, Key);
			Her.X += Her.Speed * std::sin(Heading) / Rate;
			Her.Y += Her.Speed * std::cos(Heading) / Rate;
			const HullSea::Ride Now = All.Move(T, Her);
			auto Where = [&]() { return Said("%s, wind sea %.1f m, heading %.0f, at %.1f s", Of.Name, Significant, Heading * 180.0 / Pi, T); };
			Held.Numbers.Ask(std::isfinite(Now.Heel) && std::isfinite(Now.Pitch) && std::isfinite(Now.Heave), Where);
			Held.Limits.Ask(std::fabs(Now.Heel) <= Her.RollMost + 1e-6 && std::fabs(Now.Pitch) <= Her.PitchMost + 2.5 && std::fabs(Now.Heave) <= 1.1 * Significant + 0.3, [&]() { return Where() + Said(": heel %.2f of %.2f, pitch %.2f of %.2f, heave %.2f", Now.Heel, Her.RollMost, Now.Pitch, Her.PitchMost, Now.Heave); });
			if (K > 6)
			{
				Held.Smooth.Ask(std::fabs(Now.Heel - Last.Heel) * Rate < 14.0 && std::fabs(Now.Pitch - Last.Pitch) * Rate < 6.0 && std::fabs(Now.Heave - Last.Heave) * Rate < 3.5, [&]() { return Where() + Said(": %.2f and %.2f degrees, %.2f m a second", (Now.Heel - Last.Heel) * Rate, (Now.Pitch - Last.Pitch) * Rate, (Now.Heave - Last.Heave) * Rate); });
			}
			Last = Now;
			++Out.Pictures;
			Out.Heel += Now.Heel * Now.Heel;
			Out.Pitch += Now.Pitch * Now.Pitch;
			Out.Heave += Now.Heave * Now.Heave;
			Out.MostHeel = std::max(Out.MostHeel, std::fabs(Now.Heel));
			Out.MostPitch = std::max(Out.MostPitch, std::fabs(Now.Pitch));
			Out.Heels.push_back(Now.Heel);
			const HullSea::Ship* Is = All.Of(Key);
			if (!Is || !Is->Any()) continue;
			for (int Hand = 0; Hand < 2; ++Hand)
			{
				const HullSea::Side& S = Is->Sides[Hand];
				for (int P = 0; P < HullSea::Places; ++P)
				{
					bool bFine = true;
					for (const float V : { S.Off[P], S.Sea[P], S.Rises[P], S.Up[P], S.Climb[P], S.Speed[P], S.White[P], S.Wet[P], S.Fresh[P], S.Old[P], S.Met[P], S.Own[P] }) bFine = bFine && std::isfinite(V);
					Held.Numbers.Ask(bFine, Where);
					Held.Bounds.Ask(S.White[P] >= 0.0f && S.White[P] <= 1.0f && S.Fresh[P] >= 0.0f && S.Fresh[P] <= 1.0f && S.Old[P] >= 0.0f && S.Old[P] <= 1.0f && std::fabs(S.Up[P]) < 5.0f && S.Sea[P] > -4.5f && S.Sea[P] < 9.0f && S.Climb[P] < 16.0f,
						[&]() { return Where() + Said(": place %d, sea %.2f, up %.2f, thrown to %.2f, white %.2f, foam %.2f %.2f", P, S.Sea[P], S.Up[P], S.Climb[P], S.White[P], S.Fresh[P], S.Old[P]); });
					Held.Thrown.Ask(S.Climb[P] >= S.Sea[P] - 1e-4f && S.Wet[P] >= S.Climb[P] - 1e-4f && S.Speed[P] < 13.0f, [&]() { return Where() + Said(": place %d, sea %.2f, thrown to %.2f, wet to %.2f", P, S.Sea[P], S.Climb[P], S.Wet[P]); });
					Out.White += S.White[P] * std::max(S.Climb[P] - S.Sea[P], 0.0f);
					Out.Threw = std::max(Out.Threw, static_cast<double>(S.Climb[P] - S.Sea[P]));
				}
				Out.Bare = std::max(Out.Bare, -static_cast<double>(S.Sea[HullSea::Places - 1]));
			}
			All.TakeHits(Hits);
			for (const HullSea::Hit& H : Hits)
			{
				const double Dx = H.X - Her.X, Dy = H.Y - Her.Y, Ahead = Dx * std::sin(Heading) + Dy * std::cos(Heading), Right = Dx * std::cos(Heading) - Dy * std::sin(Heading);
				Held.Struck.Ask(H.Key == Key && H.Strength > 0.1 && H.Strength <= 1.0 && std::fabs(Ahead) < 0.52 * Of.Long && std::fabs(Right) < 0.55 * Of.Beam && (H.Hand ? Right > 0.0 : Right < 0.0) && std::fabs(std::hypot(H.OutX, H.OutY) - 1.0) < 1e-9, [&]() { return Where() + Said(": %.1f m ahead, %.1f to starboard, strength %.2f", Ahead, Right, H.Strength); });
				const int Place = H.Hand * 1000 + static_cast<int>(std::lround(H.Along * 10.0));
				Held.Rests.Ask(!LastHit.count(Place) || T - LastHit[Place] > 1.5, Where);
				LastHit[Place] = T;
				++Out.Hits;
				++Out.HitsOn[H.Hand];
				if (std::fabs(Meets) > 0.7) ++((H.Hand ? Meets > 0.0 : Meets < 0.0) ? Out.Weather : Out.Lee);
			}
		}
		return Out;
	}

	/** A plain hull: a wedge of a bow, straight sides that flare a little, a deck Freeboard over the water, as a grid of her decks. */
	ShipDecks::Grid PlainHull(double Long, double Beam, double Freeboard)
	{
		std::vector<float> At;
		std::vector<uint32_t> Index;
		const int Cuts = 40;
		auto Put = [&](double X, double Y, double Z) { At.insert(At.end(), { static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Z) }); return static_cast<uint32_t>(At.size() / 3 - 1); };
		std::vector<uint32_t> Rings;
		for (int K = 0; K <= Cuts; ++K)
		{
			const double X = -0.5 * Long + Long * K / Cuts, Wide = 0.5 * Beam * std::min(1.0, 0.04 + std::pow(static_cast<double>(K) / Cuts / 0.28, 0.8));
			for (const double Side : { 1.0, -1.0 })
			{
				Rings.push_back(Put(X, Side * 0.80 * Wide, -4.0));
				Rings.push_back(Put(X, Side * Wide, Freeboard));
			}
		}
		for (int K = 0; K < Cuts; ++K)
		{
			const uint32_t* A = &Rings[static_cast<size_t>(K) * 4];
			const uint32_t* B = A + 4;
			for (const auto& Q : { std::pair<int, int>{ 0, 1 }, std::pair<int, int>{ 2, 3 }, std::pair<int, int>{ 1, 3 } })
			{
				Index.insert(Index.end(), { A[Q.first], B[Q.first], B[Q.second], A[Q.first], B[Q.second], A[Q.second] });
			}
		}
		return ShipDecks::Of(At.data(), At.size() / 3, Index.data(), Index.size());
	}

	void Plating()
	{
		std::printf("The water on her plating\n");
		Rule Shares{ "its shares, light and places are numbers within their bounds" }, On{ "it lies on her side, port on the port side, a hand clear of her plates; at its foot no more than a step" }, Climbs{ "it climbs as she runs on past it: close behind her stem none is thrown up high, or it stands there as a spire" }, Under{ "none stands over her deck's edge" }, Still{ "it goes smoothly from one picture to the next" },
			Parts{ "where her stem cuts the level sea the water parts white right at it, and covers what shows of her red bottom" },
			Closes{ "it comes round her stern too, white behind her, and her two sides' water is one there" };
		long long Shown = 0, Pictures = 0;
		double Took = 0.0, CalmShown = 0.0, RoughShown = 0.0;
		for (const double Wind : { 3.0, 12.0 })
		{
			for (const Kind& Of : Kinds)
			{
				const double Freeboard = 3.0 + 0.012 * Of.Long;
				const ShipDecks::Grid Decks = PlainHull(Of.Long, Of.Beam, Freeboard);
				HullSea::Swells Sea;
				Sea.Begin(Wind, 0.4, 5);
				HullSea::Fleet All;
				All.Begin(&Sea, 0.4);
				HullSea::Ask Her;
				Her.Key = 3;
				Her.Heading = 0.9;
				Her.Speed = Of.Speed;
				Her.Long = Of.Long;
				Her.Beam = Of.Beam;
				Her.Rake = Of.Rake;
				HullSea::Usual(Her, Sea.Significant());
				HullWash::Shape Shape;
				HullWash::Sheet Sheet, Was;
				for (int K = 0; K < 900; ++K)
				{
					const double T = 10.0 + K / 30.0;
					Sea.SetTime(T);
					Her.X += Her.Speed * std::sin(Her.Heading) / 30.0;
					Her.Y += Her.Speed * std::cos(Her.Heading) / 30.0;
					All.Look(false, Her.X, Her.Y, 3);
					All.Move(T, Her);
					const HullSea::Ship& Is = *All.Of(3);
					if (!Is.Any()) continue;
					if (!Shape.bGood) HullWash::Take(Decks, Is.Stem, Is.Waterline, Shape);
					const double Sun[3] = { 0.3, 0.7, 0.65 };
					const auto Began = std::chrono::steady_clock::now();
					HullWash::Lay(Is, Shape, Sun, Sheet);
					Took += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
					++Pictures;
					if (!Sheet.bAny) continue;
					++Shown;
					auto Where = [&]() { return Said("%s, wind %.0f, at %.2f s", Of.Name, Wind, T); };
					Shares.Ask(Sheet.Points.size() == static_cast<size_t>(2 * HullWash::Columns * HullWash::Rows) && Sheet.Ran >= 0.0f && Sheet.Ran <= HullWash::RanRound, Where);
					for (size_t I = 0; I < Sheet.Points.size(); ++I)
					{
						const HullWash::Point& P = Sheet.Points[I];
						const bool bPort = I < Sheet.Points.size() / 2;
						bool bFine = true;
						for (const float V : { P.Ahead, P.Right, P.Up, P.Aft, P.FlowV, P.HullV, P.White, P.Runs, P.Film, P.Lit, P.Sky }) bFine = bFine && std::isfinite(V);
						Shares.Ask(bFine && P.White >= 0.0f && P.White <= 1.0f && P.Runs >= 0.0f && P.Runs <= 1.0f && P.Film >= 0.0f && P.Film <= 1.0f && P.Lit > 0.3f && P.Lit < 1.4f && P.Sky >= 0.0f && P.Sky <= 1.05f && P.Aft >= -3.6f && P.Aft < 1.02f * Of.Long, [&]() { return Where() + Said(": point %zu, white %.4f, runs %.2f, film %.2f, lit %.2f, sky %.2f, aft %.1f", I, P.White, P.Runs, P.Film, P.Lit, P.Sky, P.Aft); });
						// (her side at that place, as the plain hull has it)
						const double Along = (0.5 * Of.Long - P.Ahead) / Of.Long, Wide = 0.5 * Of.Beam * std::min(1.0, 0.04 + std::pow(std::max(Along, 0.0) / 0.28, 0.8)) * (1.0 + 0.2 * (P.Up - Freeboard) / (Freeboard + 4.0));
						const bool bBehind = static_cast<int>(I / HullWash::Rows) % HullWash::Columns == HullWash::Columns - 1; // (the last column stands behind her)
						On.Ask((bPort ? P.Right < 0.0f || bBehind : P.Right > 0.0f || bBehind) && std::fabs(P.Right) < Wide + (I % HullWash::Rows == 0 ? 2.2 : 1.6) && (std::fabs(P.Right) > Wide - 1.6 || bBehind) && std::fabs(P.Ahead) < 0.56 * Of.Long, [&]() { return Where() + Said(": point %zu, %.2f m ahead, %.2f m to starboard, her side at %.2f", I, P.Ahead, P.Right, Wide); });
						// (the fourth row stands at a good half of what is thrown up over the second)
						if (I % HullWash::Rows == 4 && P.Aft >= 0.0f && P.Aft < 6.0f) Climbs.Ask(P.Up - Sheet.Points[I - 2].Up < 0.45 + 0.36 * P.Aft, [&]() { return Where() + Said(": point %zu, %.2f m behind her stem, %.2f m", I, P.Aft, P.Up - Sheet.Points[I - 2].Up); });
						Under.Ask(P.Up < Freeboard + 1.1 && P.Up > HullWash::Lowest - 0.6f, [&]() { return Where() + Said(": point %zu, %.2f m up, her deck at %.2f", I, P.Up, Freeboard); });
						// (square metres of white, about, a metre and more over the wave she makes herself, which is as high in any weather)
						const size_t At = std::min<size_t>((I / HullWash::Rows) % HullWash::Columns / 2, HullSea::Places - 1);
						const HullSea::Side& There = Is.Sides[bPort ? 0 : 1];
						if (I % HullWash::Rows > 0 && Sheet.Points[I - 1].Up > There.Lies[At] + There.Own[At] + 1.0f) (Wind < 5.0 ? CalmShown : RoughShown) += 0.5 * (P.White + Sheet.Points[I - 1].White) * std::max(P.Up - Sheet.Points[I - 1].Up, 0.0f) * Of.Long / HullWash::Columns / 720.0;
						if (Was.bAny && K > 8) Still.Ask(std::fabs(P.Up - Was.Points[I].Up) < 0.9f && std::fabs(P.White - Was.Points[I].White) < 0.75f && (I / HullWash::Rows % HullWash::Columns > 1 || I % HullWash::Rows > 3 ? std::fabs(P.Aft - Was.Points[I].Aft) < 1e-4f : std::fabs(P.Aft + P.Ahead - Was.Points[I].Aft - Was.Points[I].Ahead) < 1e-3f && std::fabs(P.Ahead - Was.Points[I].Ahead) < 0.5f), [&]() { return Where() + Said(": point %zu, up %.2f to %.2f, white %.2f to %.2f", I, Was.Points[I].Up, P.Up, Was.Points[I].White, P.White); });
					}
					for (int Hand = 0; Hand < 2; ++Hand)
					{
						// (the second column; the plain hull's stem stands upright. Where a wave or her own is thrown up high it begins farther aft)
						const HullWash::Point* Rows = &Sheet.Points[static_cast<size_t>((Hand * HullWash::Columns + 1) * HullWash::Rows)];
						const float Low = Is.Sides[Hand].Lies[0];
						if (Rows[2].Up - Low < 0.8f) Parts.Ask(std::fabs(Rows[1].Ahead - 0.5 * Of.Long) < 0.6 && std::fabs(Rows[2].Ahead - 0.5 * Of.Long) < 0.6 && Rows[2].Up > std::max(Low + 0.25f, -0.30f) && Rows[1].White > 0.5f && Rows[1].Film > 0.6f && Rows[1 - HullWash::Rows].White > 0.2f,
							[&]() { return Where() + Said(": the sea at %.2f, water from %.2f to %.2f, %.2f and %.2f m ahead, white %.2f, film %.2f", Low, Rows[1].Up, Rows[2].Up, Rows[1].Ahead, Rows[2].Ahead, Rows[1].White, Rows[1].Film); });
					}
					// (behind her, on her middle line; and it leaves no hole there from the one side's to the other's)
					const HullWash::Point* Ends[2] = { &Sheet.Points[static_cast<size_t>((HullWash::Columns - 1) * HullWash::Rows)], &Sheet.Points[static_cast<size_t>((2 * HullWash::Columns - 1) * HullWash::Rows)] };
					const float Meets = 0.5f * (Is.Sides[0].Lies[HullSea::Places - 1] + Is.Sides[1].Lies[HullSea::Places - 1]);
					for (int R = 0; R < 5; ++R)
					{
						Closes.Ask(std::fabs(Ends[0][R].Right - Ends[1][R].Right) < 0.02f && std::fabs(Ends[0][R].Up - Ends[1][R].Up) < 0.02f && std::fabs(Ends[0][R].Ahead - Ends[1][R].Ahead) < 0.02f && std::fabs(Ends[0][R].White - Ends[1][R].White) < 0.02f && Ends[0][R].Ahead < -0.46 * Of.Long, [&]() { return Where() + Said(": row %d, %.2f and %.2f m to starboard, %.2f and %.2f up, white %.2f and %.2f", R, Ends[0][R].Right, Ends[1][R].Right, Ends[0][R].Up, Ends[1][R].Up, Ends[0][R].White, Ends[1][R].White); });
					}
					Closes.Ask(Ends[0][1].White > 0.45f && Ends[0][2].Up > std::max(Meets + 0.15f, -0.35f), [&]() { return Where() + Said(": the sea at %.2f, water to %.2f, white %.2f", Meets, Ends[0][2].Up, Ends[0][1].White); });
					// (and no dark water along its rim: that stood round a fast ship's stern like a bowl of glass)
					if (Of.Speed > 11.0 && Meets > -0.15f) Closes.Ask(Ends[0][0].Film < 0.05f && Ends[1][0].Film < 0.05f, [&]() { return Where() + Said(": the sea at %.2f, dark water at the rim %.2f and %.2f", Meets, Ends[0][0].Film, Ends[1][0].Film); });
					Was = Sheet;
				}
			}
		}
		for (const Rule* R : { &Shares, &On, &Climbs, &Under, &Still, &Parts, &Closes }) R->Tell();
		Check("more of it high up her side in a rough sea than in a light air", RoughShown > 1.5 * CalmShown, Said("%.0f against %.0f square metres", RoughShown, CalmShown));
		// (its triangles: every corner a point, none without a face, the outside turned the same way on both sides)
		const std::vector<int32_t>& Order = HullWash::Order();
		bool bIn = Order.size() == static_cast<size_t>(2 * (HullWash::Columns - 1) * (HullWash::Rows - 1) * 6);
		int Out[2] = {}, In[2] = {};
		for (size_t K = 0; bIn && K + 2 < Order.size(); K += 3)
		{
			double At[3][3];
			for (size_t C = 0; C < 3; ++C)
			{
				bIn = bIn && Order[K + C] >= 0 && Order[K + C] < 2 * HullWash::Columns * HullWash::Rows;
				const int Hand = Order[K + C] / (HullWash::Columns * HullWash::Rows), Column = Order[K + C] / HullWash::Rows % HullWash::Columns, Row = Order[K + C] % HullWash::Rows;
				At[C][0] = -Column;
				At[C][1] = Hand ? 1.0 : -1.0;
				At[C][2] = Row;
			}
			const double Ux = At[1][0] - At[0][0], Uz = At[1][2] - At[0][2], Vx = At[2][0] - At[0][0], Vz = At[2][2] - At[0][2], Face = Uz * Vx - Ux * Vz; // (its part to starboard)
			const int Hand = At[0][1] > 0.0 ? 1 : 0;
			++((Hand ? Face > 0.0 : Face < 0.0) ? Out : In)[Hand];
		}
		Check("its triangles: every corner a point, all turned the same way out on both sides", bIn && ((Out[0] == 0 && Out[1] == 0) || (In[0] == 0 && In[1] == 0)), Said("%zu corners, out %d and %d, in %d and %d", Order.size(), Out[0], Out[1], In[0], In[1]));
		std::printf("  note  laid in %lld of %lld pictures, %.3f ms each\n", Shown, Pictures, Took / std::max<long long>(Pictures, 1));
	}

	/** A ship that lies still on the sea that is drawn level: the wave at her side is water on her plates, not a line as if ruled. */
	void Lying()
	{
		std::printf("A ship that lies still\n");
		Rule Stands{ "water stands at her side all along her, over what shows of her red bottom" }, Foot{ "its foot lies on the sea, and no farther out than ten metres" }, Clear{ "and is clear there, whatever it is on her plates: any share of it out on the sea has an edge like a cut" }, Still{ "it rises and falls smoothly" }, Goes{ "a ship that goes has none but a step of it by her quarters, white and torn, with no dark water in it: the sea's own dark water lies on her plates, and no higher than she meets it" }, Red{ "and it stands over what shows of her red bottom as the level sea leaves her" };
		double Least = 100.0;
		for (const Kind& Of : Kinds)
		{
			const ShipDecks::Grid Decks = PlainHull(Of.Long, Of.Beam, 3.0 + 0.012 * Of.Long);
			for (const double Speed : { 0.0, 1.5, 6.0 })
			{
				HullSea::Swells Sea;
				Sea.Begin(9.0, 0.4, 5);
				HullSea::Fleet All;
				All.Begin(&Sea, 0.4);
				HullSea::Ask Her;
				Her.Key = 4;
				Her.Heading = 1.3;
				Her.Speed = Speed;
				Her.Long = Of.Long;
				Her.Beam = Of.Beam;
				Her.Rake = Of.Rake;
				Her.MoreHeel = 2.5; // (and she has a list)
				HullSea::Usual(Her, Sea.Significant());
				HullWash::Shape Shape;
				HullWash::Sheet Sheet, Was;
				for (int K = 0; K < 900; ++K)
				{
					const double T = 10.0 + K / 30.0;
					Sea.SetTime(T);
					Her.X += Her.Speed * std::sin(Her.Heading) / 30.0;
					Her.Y += Her.Speed * std::cos(Her.Heading) / 30.0;
					All.Look(false, Her.X, Her.Y, 4);
					All.Move(T, Her);
					const HullSea::Ship& Is = *All.Of(4);
					if (!Is.Any()) continue;
					if (!Shape.bGood) HullWash::Take(Decks, Is.Stem, Is.Waterline, Shape);
					const double Sun[3] = { 0.3, 0.7, 0.65 };
					HullWash::Lay(Is, Shape, Sun, Sheet);
					auto Where = [&]() { return Said("%s at %.1f m/s, at %.2f s", Of.Name, Speed, T); };
					const double Heel = std::sin((Is.Lies.Heel + Her.MoreHeel) * 3.14159265358979 / 180.0), Pitch = std::sin(Is.Lies.Pitch * 3.14159265358979 / 180.0);
					for (int Hand = 0; Hand < 2; ++Hand)
					{
						double Low = 100.0, High = -100.0;
						for (int C = 1; C < HullWash::Columns; ++C)
						{
							const HullWash::Point* Rows = &Sheet.Points[static_cast<size_t>((Hand * HullWash::Columns + C) * HullWash::Rows)];
							auto Over = [&](const HullWash::Point& P) { return P.Up + Is.Lies.Heave + P.Ahead * Pitch - P.Right * Heel; }; // (metres over the level sea)
							if (Speed > 5.5)
							{
								Goes.Ask(Rows[0].Film <= 1.0f && Rows[1].Film <= 1.0f && Rows[2].Film <= 1.0f && Rows[3].Film < 0.56f && Rows[4].Film < 0.31f && Rows[5].Film == 0.0f && std::fabs(Rows[0].Right) < std::fabs(Rows[2].Right) + 1.5f && (std::hypot(Rows[0].Right - Rows[1].Right, Rows[0].Ahead - Rows[1].Ahead) < 0.8f || Rows[0].Film < 0.35f || C < 3), [&]() { return Where() + Said(": column %d, the foot %.2f m out, film %.2f", C, std::hypot(Rows[0].Right - Rows[1].Right, Rows[0].Ahead - Rows[1].Ahead), Rows[0].Film); });
								const double Meets = Rows[2].Up - Over(Rows[2]); // (where the level sea stands on her side)
								if (Meets < -0.85) Red.Ask(Rows[1].Film > 0.64f && Rows[2].Film > 0.75f && Over(Rows[0]) < 0.0, [&]() { return Where() + Said(": column %d, the sea %.2f m down her side, %.2f and %.2f", C, Meets, Rows[1].Film, Rows[2].Film); });
								continue;
							}
							const double Top = Over(Rows[2]);
							Stands.Ask(Rows[1].Film > 0.98f && Rows[2].Film > 0.98f && Over(Rows[1]) < 0.75 && Top > 0.0 && Rows[2].Up > -0.45f, [&]() { return Where() + Said(": column %d, from %.2f to %.2f m over the sea, %.2f on her side", C, Over(Rows[1]), Top, Rows[2].Up); });
							Foot.Ask(Over(Rows[0]) < 0.16 && Over(Rows[0]) > -0.65 && std::fabs(Rows[0].Right) - std::fabs(Rows[1].Right) < 10.5 && (std::fabs(Rows[0].Right) - std::fabs(Rows[1].Right) < 2.4 || Over(Rows[0]) > -0.12), [&]() { return Where() + Said(": column %d, %.2f m over the sea, %.2f m out", C, Over(Rows[0]), std::fabs(Rows[0].Right) - std::fabs(Rows[1].Right)); });
							if (std::hypot(Rows[0].Right - Rows[1].Right, Rows[0].Ahead - Rows[1].Ahead) > 0.8f) Clear.Ask(Rows[0].White < 0.03f && Rows[0].Runs < 0.03f && Rows[0].Film < 0.03f, [&]() { return Where() + Said(": column %d, %.2f m out, white %.2f, runs %.2f, film %.2f", C, std::hypot(Rows[0].Right - Rows[1].Right, Rows[0].Ahead - Rows[1].Ahead), Rows[0].White, Rows[0].Runs, Rows[0].Film); });
							Low = std::min(Low, Top);
							High = std::max(High, Top);
							const HullWash::Point* Before = Was.Points.empty() ? nullptr : &Was.Points[static_cast<size_t>((Hand * HullWash::Columns + C) * HullWash::Rows)];
							if (Before && K > 8) Still.Ask(std::fabs(Rows[2].Up - Before[2].Up) < 0.25f && (std::fabs(Rows[0].Right - Before[0].Right) < 0.5f || Is.Sides[Hand].Fresh[C / 2] > 0.02f || Is.Sides[Hand].Fresh[std::min(C / 2 + 1, HullSea::Places - 1)] > 0.02f), [&]() { return Where() + Said(": column %d, up %.2f to %.2f, out %.2f to %.2f", C, Before[2].Up, Rows[2].Up, Before[0].Right, Rows[0].Right); });
						}
						if (Speed < 5.5) Least = std::min(Least, High - Low);
					}
					Was = Sheet;
				}
			}
		}
		for (const Rule* R : { &Stands, &Foot, &Clear, &Still, &Goes, &Red }) R->Tell();
		Check("its top is never level along her", Least > 0.12, Said("%.2f m between its highest and its lowest, at the least", Least));
	}

	/** A recorded battle, the show played twice side by side: as it is, and with the ships carried. */
	void Battle(const char* Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Text;
		Text << In.rdbuf();
		SeaFeed::Recording Rec;
		std::string Error;
		if (!SeaFeed::ReadRecording(Text.str(), Rec, Error) || Rec.Views.empty())
		{
			Check("a recording to be read", false, std::string(Path) + ": " + Error);
			return;
		}
		std::printf("%s\n", Path);
		const uint64_t Seed = Rec.Seed ? Rec.Seed : 239;
		SeaShow::Show Plain(Seed), Rides(Seed);
		HullSea::Riders Riders;
		for (SeaShow::Show* One : { &Plain, &Rides })
		{
			One->SetField(Rec.Board);
			One->SetMine(SeaFeed::SideOf(Rec.Views.front().Head.Me));
		}
		size_t Taken = 0;
		auto TakeNext = [&]()
		{
			const SeaFeed::Frame& F = Rec.Views[Taken++];
			for (SeaShow::Show* One : { &Plain, &Rides }) One->Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact);
		};
		TakeNext();
		Riders.Begin(Plain.WindSpeed(), std::atan2(Plain.Wind().Y, Plain.Wind().X), Seed, nullptr);
		Rides.SetRider(&Riders);
		Rule Same{ "nothing the show tells differs but how a ship lies" }, Boats{ "a submarine rides as she did" }, Bounded{ "every ship's ride a number, within 18 degrees (some have a list), 8 of pitch and 4 metres" }, Smooth{ "every ship goes smoothly from picture to picture" },
			Sided{ "the ships nearest the eye have their sides worked out, none that is going down" };
		std::map<int, SeaShow::ShipOut> Was;
		const double BeginT = Rec.Views.front().Head.T, EndT = Rec.Views.back().Head.T;
		const int Frames = static_cast<int>(std::floor((EndT - BeginT) * 30.0)) + 1;
		double TookPlain = 0.0, TookRides = 0.0, Longest = 0.0, SumHeel[2] = {}, SumPitch[2] = {};
		long long Ships = 0, HitsAll = 0, SidesAll = 0;
		std::vector<HullSea::Hit> Hits;
		// (the spray over the bows, as Battle/HeavyWeather feeds it: by the table's ride, and by the waves')
		FleetSpray::Spray Bows[2];
		std::vector<FleetSpray::Call> Calls;
		for (FleetSpray::Spray& One : Bows) One.SetSprayRow(true);
		for (int Fr = 0; Fr < Frames; ++Fr)
		{
			const double T = BeginT + Fr / 30.0;
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
			SeaShow::Vec Eye(0.0, -3000.0, 900.0);
			int LookAt = -1;
			if (!Plain.Ships().empty())
			{
				const SeaShow::ShipOut& By = Plain.Ships()[static_cast<size_t>(T / 20.0) % Plain.Ships().size()];
				Eye = SeaShow::Vec(By.At.X + 180.0, By.At.Y + 60.0, 20.0);
				LookAt = By.Key;
			}
			Plain.Eye = Rides.Eye = Eye;
			auto Start = std::chrono::steady_clock::now();
			Plain.Advance(T);
			auto Mid = std::chrono::steady_clock::now();
			Riders.Step(T, Eye.X, Eye.Y, LookAt);
			Rides.Advance(T);
			const double A = std::chrono::duration<double, std::milli>(Mid - Start).count(), B = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Mid).count();
			TookPlain += A;
			TookRides += B;
			Longest = std::max(Longest, B - A);
			auto When = [T]() { return Said("at %.2f s", T); };
			bool bSame = Plain.Ships().size() == Rides.Ships().size() && Plain.Effects.size() == Rides.Effects.size() && Plain.Planes().size() == Rides.Planes().size();
			for (size_t K = 0; bSame && K < Plain.Ships().size(); ++K)
			{
				const SeaShow::ShipOut &P = Plain.Ships()[K], &R = Rides.Ships()[K];
				bSame = P.Key == R.Key && P.At.X == R.At.X && P.At.Y == R.At.Y && P.At.Z == R.At.Z && P.Heading == R.Heading && P.Speed == R.Speed && P.Wake == R.Wake && P.Funnel == R.Funnel && P.Doing == R.Doing && P.Down == R.Down && P.Train == R.Train && P.Elevation == R.Elevation && P.bFiring == R.bFiring && P.NextSalvo == R.NextSalvo && P.bShown == R.bShown && P.DiveAngle == R.DiveAngle;
				if (P.Class == "ss") Boats.Ask(P.Heel == R.Heel && P.Pitch == R.Pitch && P.Heave == R.Heave && P.SeaPitch == R.SeaPitch, When);
				else
				{
					++Ships;
					SumHeel[0] += P.Heel * P.Heel;
					SumHeel[1] += R.Heel * R.Heel;
					SumPitch[0] += P.Pitch * P.Pitch;
					SumPitch[1] += R.Pitch * R.Pitch;
				}
				if (R.Class != "ss") Bounded.Ask(std::isfinite(R.Heel + R.Pitch + R.Heave) && std::fabs(R.Heel) < 18.0 && std::fabs(R.Pitch) < 8.0 && std::fabs(R.Heave) < 4.0, [&]() { return When() + Said(", ship %d (%s): heel %.2f, pitch %.2f, heave %.2f", R.Key, R.Class.c_str(), R.Heel, R.Pitch, R.Heave); });
				const auto Before = Was.find(R.Key);
				if (Before != Was.end() && Fr > 3 && R.Class != "ss")
				{
					Smooth.Ask(std::fabs(R.Heel - Before->second.Heel) < 0.47 && std::fabs(R.Pitch - Before->second.Pitch) < 0.25 && std::fabs(R.Heave - Before->second.Heave) < 0.15, [&]() { return When() + Said(", ship %d (%s): heel %.2f to %.2f, pitch %.2f to %.2f, heave %.2f to %.2f", R.Key, R.Class.c_str(), Before->second.Heel, R.Heel, Before->second.Pitch, R.Pitch, Before->second.Heave, R.Heave); });
				}
			}
			for (size_t K = 0; bSame && K < Plain.Effects.size(); ++K)
			{
				const SeaShow::Fx &P = Plain.Effects[K], &R = Rides.Effects[K];
				bSame = P.Kind == R.Kind && P.Key == R.Key && P.At.X == R.At.X && P.At.Y == R.At.Y && P.At.Z == R.At.Z && P.What == R.What && P.Size == R.Size;
			}
			Same.Ask(bSame, When);
			for (int Of = 0; Of < 2; ++Of)
			{
				const SeaShow::Show& Told = Of ? Rides : Plain;
				std::vector<FleetSpray::Hull> Hulls;
				for (const SeaShow::ShipOut& S : Told.Ships())
				{
					FleetSpray::Hull& H = Hulls.emplace_back();
					H.Key = S.Key;
					H.Class = S.Class;
					H.Long = S.Long;
					H.Beam = S.Beam;
					H.X = S.At.X;
					H.Y = S.At.Y;
					H.Heading = S.Heading * Pi / 180.0;
					H.Speed = S.Speed;
					H.Heave = S.Heave - S.Dived;
					H.Pitch = S.SeaPitch;
					H.WaterAtStem = S.StemSea;
					H.bTableRide = !Told.Ridden() || S.Class == "ss";
					H.bThrows = S.bShown && (S.Doing == SeaShow::Fate::Line || S.Doing == SeaShow::Fate::Limping) && (S.Class != "ss" || S.Dive.empty() || S.Dive == "surfaced");
				}
				FleetSpray::Wind Blows;
				Blows.U = Told.WindSpeed();
				Blows.From = Told.WindFrom();
				Calls.clear();
				Bows[Of].Step(T, Hulls, Eye.X, Eye.Y, Blows, false, Calls);
			}
			Plain.Effects.clear();
			Rides.Effects.clear();
			Was.clear();
			for (const SeaShow::ShipOut& R : Rides.Ships()) Was.emplace(R.Key, R);
			int Worked = 0;
			for (const int Key : Riders.Sided())
			{
				const HullSea::Ship* Her = Riders.Of(Key);
				const auto Is = Was.find(Key);
				if (!Her || !Her->Any()) continue;
				++Worked;
				Sided.Ask(Is != Was.end() && (Is->second.Doing != SeaShow::Fate::Sinking || (Her->Now.bLost && Her->Now.Shows > 0.0)) && Is->second.Class != "ss", [&]() { return When() + ", ship " + std::to_string(Key); });
				FleetWake::Ship Into;
				Riders.Tell(Key, Into);
				Sided.Ask(Into.Wash.size() == 2, When);
			}
			SidesAll += Worked;
			Riders.TakeHits(Hits);
			HitsAll += static_cast<long long>(Hits.size());
		}
		for (const Rule* R : { &Same, &Bounded, &Smooth, &Sided }) R->Tell();
		if (Boats.Held > 0) Boats.Tell();
		const double N = static_cast<double>(std::max<long long>(Ships, 1));
		std::printf("  note  spray over the bows of the nearest ships: %.1f sheets a minute by the table's ride, %.1f on the waves\n", 1800.0 * Bows[0].Counted().Sheets / Frames, 1800.0 * Bows[1].Counted().Sheets / Frames);
		std::printf("  note  wind %.1f m/s; ships heel %.2f degrees on the mean (by the show's table %.2f), pitch %.2f (%.2f as it was held); %.1f ships' sides a picture, %.1f waves a minute strike hard; %.3f ms a picture more than the show's own %.3f (at the most %.2f)\n",
			Plain.WindSpeed(), std::sqrt(SumHeel[1] / N), std::sqrt(SumHeel[0] / N), std::sqrt(SumPitch[1] / N), std::sqrt(SumPitch[0] / N), static_cast<double>(SidesAll) / Frames, 1800.0 * static_cast<double>(HitsAll) / Frames, (TookRides - TookPlain) / Frames, TookPlain / Frames, Longest);
	}

	/** One that is lost: the water at her side runs on with her and goes, it does not vanish; nor does it come back. */
	void Lost()
	{
		std::printf("Ships that are lost\n");
		for (const bool bLeans : { false, true })
		{
			constexpr double Rate = 30.0, LostAt = 20.0;
			HullSea::Riders Of;
			Of.Begin(8.0, 0.7, 77, nullptr);
			std::vector<HullSea::Hit> Hits;
			double Was = 1.0, Jumps = 0.0, First = -1.0, Gone = -1.0, White = 0.0;
			bool bBack = false, bLow = true, bStruck = false, bBare = true;
			for (int K = 0; K < 60 * 30; ++K)
			{
				const double T = K / Rate, Since = T - LostAt;
				SeaShow::ShipOut Her;
				Her.Key = 9;
				Her.Class = "dd";
				Her.At.Y = 14.0 * T;
				Her.Speed = Since < 0.0 ? 14.0 : 14.0 * std::exp(-Since / 25.0);
				Her.Wake = Her.Speed / 18.0;
				Her.Long = 112.0;
				Her.Beam = 11.0;
				Her.bShown = true;
				if (Since >= 0.0)
				{
					Her.Doing = SeaShow::Fate::Sinking;
					Her.How = bLeans ? "capsize" : "sink";
					Her.DownFor = 150.0;
					Her.Down = Since / Her.DownFor;
					Of.More(9, { bLeans ? 5.0 * Since : 0.0, 0.0, 0.0 });
				}
				Of.Step(T, 60.0, Her.At.Y, -1);
				Of.TakeHits(Hits);
				bStruck = bStruck || (Since > 0.1 && !Hits.empty());
				Of.Ride(T, 0.0, Her);
				if (K < 3) continue;
				FleetWake::Ship Into;
				Of.Tell(9, Into);
				const double Now = Into.Wash.empty() ? 0.0 : Into.Washes;
				bLow = bLow && Into.bLow;
				Jumps = std::max(Jumps, std::fabs(Now - Was));
				bBack = bBack || (Since > 0.0 && Now > Was + 1e-12);
				if (First < 0.0 && Since >= 0.0) First = Now;
				if (Gone < 0.0 && Now <= 0.0) Gone = Since;
				if (Since >= 0.0 && Now > 0.0)
				{
					for (const FleetWake::SideWash& Side : Into.Wash) White = std::max(White, static_cast<double>(*std::max_element(std::begin(Side.Fresh), std::end(Side.Fresh))));
				}
				bBare = bBare && (Now > 0.0 || Into.Wash.empty());
				Was = Now;
			}
			Check(bLeans ? "one that rolls over keeps it until she lies well over" : "one that settles keeps it for some seconds", First > 0.98 && Gone > (bLeans ? 3.5 : 12.0) && Gone < (bLeans ? 4.6 : 14.2) && White > 0.2, Said("all of it at first (%.2f), gone %.1f s after, foam up to %.2f", First, Gone, White));
			Check("it goes by little and little, and does not come back", Jumps < 0.03 && !bBack && bBare, Said("at the most %.4f a picture", Jumps));
			Check("no wave strikes her that spray or camera would answer, and no heap rises at her bows in its place", !bStruck && bLow, "");
		}
	}

	/** The ships under an air battle, which keep their places while the water goes past them (Battle/AirHullSea.h). */
	void UnderAnAirBattle()
	{
		std::printf("Ships that keep their places (the air battles')\n");
		constexpr double Speed = 14.0, Face = 0.6, Rate = 30.0;
		HullSea::Riders Steams, Stays;
		Steams.Begin(6.0, 0.7, 212, nullptr);
		Stays.Begin(6.0, 0.7, 212, nullptr);
		AirHullSea::Berth Her;
		Her.Key = 5;
		Her.Class = "ca";
		Her.X = 1200.0;
		Her.Y = -800.0;
		Her.Face = Face;
		Her.Long = 203.0;
		Her.Beam = 21.0;
		Her.Speed = Speed;
		double Apart = 0.0, Sides = 0.0, Most = 0.0;
		bool bSided = true, bSigns = true;
		for (int K = 0; K < 1800; ++K)
		{
			const double T = K / Rate, Gone = Speed * T;
			SeaShow::ShipOut Moves;
			Moves.Key = Her.Key;
			Moves.Class = Her.Class;
			Moves.At.X = Her.X + std::sin(Face) * Gone;
			Moves.At.Y = Her.Y + std::cos(Face) * Gone;
			Moves.Heading = Face * 180.0 / Pi;
			Moves.Speed = Speed;
			Moves.Wake = Speed / Her.Flank;
			Moves.Long = Her.Long;
			Moves.Beam = Her.Beam;
			Moves.bShown = true;
			Steams.Step(T, Moves.At.X + 90.0, Moves.At.Y, -1);
			Steams.Ride(T, 0.0, Moves);
			Her.Came = Gone;
			Stays.Step(T, Her.X + 90.0, Her.Y, -1);
			const ShipRock::Lean Lies = AirHullSea::Carry(Stays, T, Her);
			Apart = std::max({ Apart, std::fabs(Lies.List + Moves.Heel), std::fabs(Lies.Trim + Moves.Pitch), std::fabs(Lies.Heave - Moves.Heave) });
			Most = std::max(Most, std::fabs(Lies.List));
			const HullSea::Ride Told = Stays.Told(Her.Key);
			bSigns = bSigns && Lies.List == -Told.Heel && Lies.Trim == -Told.Pitch && Lies.Heave == Told.Heave;
			if (K < 3) continue; // (the eye's nearest ships are chosen before she is first moved)
			FleetWake::Ship One, Two;
			Steams.Tell(Her.Key, One);
			Stays.Tell(Her.Key, Two);
			bSided = bSided && One.Wash.size() == 2 && Two.Wash.size() == 2;
			const HullSea::Ship *A = Steams.Of(Her.Key), *B = Stays.Of(Her.Key);
			for (int Hand = 0; Hand < 2; ++Hand)
			{
				for (int P = 0; P < HullSea::Places; ++P) Sides = std::max(Sides, static_cast<double>(std::fabs(A->Sides[Hand].Climb[P] - B->Sides[Hand].Climb[P])));
			}
		}
		Check("she rides as one that steams through the same sea, and the same water climbs her sides", Apart < 1e-6 && Sides < 1e-3 && Most > 0.1 && bSided, Said("%.1e degrees and metres apart, %.1e m at her sides, most list %.2f", Apart, Sides, Most));
		Check("a heel to starboard is a list to starboard, a bow that lifts a trim by the stern", bSigns, "ShipRock's list lowers her port side, its trim her bow");
		Stays.Leave(Her.Key);
		FleetWake::Ship After;
		Stays.Tell(Her.Key, After);
		Check("let go of, she has no water at her sides", !Stays.Of(Her.Key) && After.Wash.empty(), "");
		ShipRock::Lean Table, Blows, Waves;
		Table.List = 3.0; Table.Trim = -1.0; Table.Heave = 0.2;
		Blows.List = 2.0; Blows.Trim = 0.5; Blows.Heave = -0.1;
		Waves.List = 1.0; Waves.Trim = 0.4; Waves.Heave = 0.3;
		const ShipRock::Lean Far = AirHullSea::Mixed(Table, Blows, Waves, AirHullSea::ShareAt(3600.0), 1.0), Near = AirHullSea::Mixed(Table, Blows, Waves, AirHullSea::ShareAt(800.0), 0.5);
		Check("far off she lies as she did; near, the waves carry her, a blow on top, and the less the more she has filled", Far.List == Table.List && Far.Trim == Table.Trim && Far.Heave == Table.Heave && std::fabs(Near.List - 2.5) < 1e-12 && std::fabs(Near.Trim - 0.7) < 1e-12 && std::fabs(Near.Heave - 0.05) < 1e-12, "");
	}

	void Source(const std::string& Src)
	{
		auto Read = [&Src](const char* Name)
		{
			std::ifstream File(Src + "/" + Name, std::ios::binary);
			std::stringstream All;
			All << File.rdbuf();
			return All.str();
		};
		const std::string Stage = Read("Battle/AirStage.cpp"), Air = Read("Battle/AirBattle.cpp"), Rules = Read("Battle/LandLive.cpp");
		const std::string Sea = Read("Battle/SeaBattle.cpp"), Ship = Read("Release2Ship.cpp"), Scene = Read("Battle/HullSeaScene.cpp"), Content = Read("../../Tools/build_content.py");
		auto At = [](const std::string& In, const char* What) { return In.find(What); };
		const size_t Step = At(Sea, "ShipsSea->Step(T, "), Advance = At(Sea, "S.Show.Advance(T);");
		Check("the waves are set to the moment before the show goes to it", Step != std::string::npos && Advance != std::string::npos && Step < Advance, "SeaBattle.cpp");
		const size_t Off = At(Sea, "State->Show.SetRider(nullptr);"), Gone = At(Sea, "ShipsSea.Reset();");
		Check("the show lets go of its rider before that is gone", Off != std::string::npos && Gone != std::string::npos && Off < Gone && Sea.find("ShipsSea.Reset();", Gone + 1) == std::string::npos, "SeaBattle.cpp");
		const size_t Ends = At(Sea, "void ASeaBattle::EndPlay("), Closes = Sea.find("CloseHullSea();", Ends), Real = Sea.find("RealSea->End();", Ends);
		Check("and it is gone before the real water it reads", Ends != std::string::npos && Closes < Real && Real != std::string::npos, "SeaBattle.cpp");
		const size_t Row = At(Ship, "TEXT(\"hullsea\")");
		Check("its row starts the game with its word", Row != std::string::npos && Ship.substr(Row, Ship.find('\n', Row) - Row).find("-TheaterSeaHull=1") != std::string::npos, "Release2Ship.cpp");
		bool bPins = true;
		for (const char* Pin : { "TEXT(\"Lace\")", "TEXT(\"Brightness\")", "TEXT(\"SkyLight\")", "TEXT(\"Deep\")", "TEXT(\"Ran\")" }) bPins = bPins && At(Scene, Pin) != std::string::npos;
		const size_t Made = At(Content, "def build_hull_wash():"), After = Content.find("\ndef ", Made + 1);
		const std::string Text = Made == std::string::npos ? std::string() : Content.substr(Made, After - Made);
		for (const char* Pin : { "\"Brightness\"", "\"SkyLight\"", "\"Deep\"", "\"Ran\"", "lace_picture(m" }) bPins = bPins && At(Text, Pin) != std::string::npos;
		Check("the numbers the scene sets are the ones its material has", bPins, "HullSeaScene.cpp, build_content.py");
		// (the air battles')
		const size_t Rock = At(Stage, "void AAirStage::RockShips("), Goes = Stage.find("StepHull(Now, Eye);", Rock), Rides = Stage.find("RideWaves(Ship, Now, Off, SeaShare, ", Rock), Skips = Stage.find("if (ShipRock::Apart(", Rock);
		Check("under an air battle the waves go on before a ship is asked how she lies, and she lies so", Rock != std::string::npos && Goes < Rides && Rides < Skips && Skips != std::string::npos, "AirStage.cpp, RockShips");
		const size_t Lays = At(Stage, "W.Fleet.Lay(W.At, W.Scene);"), Tells = At(Stage, "TellHull(W.Scene);"), Foams = Stage.find("SeaFoam::Look By;", Lays);
		Check("the foam is told of them before it is laid", Lays != std::string::npos && Lays < Tells && Tells < Foams && Foams != std::string::npos, "AirStage.cpp, LayWakes");
		const size_t Ticks = At(Stage, "void AAirStage::Advance("), Moves = Stage.find("MoveShip(Pair.Value, Now);", Ticks), Fine = Stage.find("ShowFine();", Ticks), Draws = Stage.find("DrawHull();", Ticks);
		Check("the water on her plating is laid once she is", Ticks != std::string::npos && Moves < Fine && Fine < Draws && Draws != std::string::npos, "AirStage.cpp, Advance");
		const size_t Swims = At(Air, "Stage->SetRocking(bRocks);"), Wakes = At(Air, "Stage->SetWakes(true)"), Hulls = At(Air, "Stage->SetHullSea(true, ");
		// (the sea closing over a ship going down: the row "sinkfoam", and in the air battles flyHullSea)
		const std::string Closing = Read("Battle/AirStageClosing.cpp"), Looks = Read("Battle/SeaLookSwitches.h"), Shelves = Read("Campaign/CampaignOptionShelves.h");
		const size_t Moved = Stage.find("MoveShip(Pair.Value, Now);", Ticks), Closes2 = Stage.find("StepClosing(Now);", Ticks), Adds = Stage.find("TellClosing(W.Scene);", Lays);
		Check("the water over a ship going down is worked out once she lies where she does", Moved < Closes2 && Closes2 < Draws, "AirStage.cpp, Advance");
		Check("and told before the foam is laid, on both seas and under an air battle", Tells < Adds && Adds < Foams && At(Sea, "Stage->TellClosing(Into);") != std::string::npos && At(Air, "Stage->SetClosing(true);") != std::string::npos, "AirStage.cpp, LayWakes; SeaBattle.cpp, GatherWakes; AirBattle.cpp");
		const size_t SinkRow = At(Ship, "TEXT(\"sinkfoam\")");
		Check("its row starts the game with its word, stands on the Options screen, and switches it on", SinkRow != std::string::npos && Ship.substr(SinkRow, Ship.find('\n', SinkRow) - SinkRow).find("TEXT(\"-TheaterSeaSinkFoam=1\"), true") != std::string::npos && At(Looks, "{ \"TheaterSeaSinkFoam=\", \"0\"") != std::string::npos && At(Shelves, "TEXT(\"r2:sinkfoam\")") != std::string::npos && At(Sea, "bSinkFoam = SeaLookSwitches::TakeOnOff(SeaLook, \"TheaterSeaSinkFoam=\");") != std::string::npos && At(Sea, "Stage->SetClosing(true);") != std::string::npos, "Release2Ship.cpp, SeaLookSwitches.h, CampaignOptionShelves.h, SeaBattle.cpp");
		Check("the bow is the model's -X and the cut is told from there", At(Closing, "Task.Lies.Cut = -Ship.Cut * Ship.Long;") != std::string::npos && At(Closing, "Turn.RotateVector(-FVector::ForwardVector), Is.Ahead") != std::string::npos && At(Closing, "Turn.RotateVector(-FVector::RightVector), Is.Right") != std::string::npos && Stage.find("(X < Ship.Cut * Ship.Long * UnitsPerMetre ? Bow : Stern)") != std::string::npos, "AirStageClosing.cpp; AirStage.cpp, PartHull");
		Check("it is switched on after what it stands on, by its own row", Swims < Wakes && Wakes < Hulls && Hulls != std::string::npos && At(Air, "RuleNow(TEXT(\"flyHullSea\"))") < Hulls && At(Rules, "TEXT(\"flyHullSea\")") != std::string::npos && At(Ship, "TEXT(\"flyHullSea\")") != std::string::npos, "AirBattle.cpp, LandLive.cpp, Release2Ship.cpp");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc > 2 && std::string(Argv[1]) == "--source")
	{
		Source(Argv[2]);
	}
	else if (Argc > 1)
	{
		for (int K = 1; K < Argc; ++K) Battle(Argv[K]);
	}
	else
	{
		std::printf("The waves made for the level sea\n");
		for (const double Wind : { 0.5, 6.0, 12.0 })
		{
			HullSea::Swells Sea;
			Sea.Begin(Wind, 0.7, 3);
			double Sum = 0.0, Square = 0.0;
			int N = 0;
			for (int T = 0; T < 60; ++T)
			{
				Sea.SetTime(13.7 * T);
				for (int K = 0; K < 400; ++K)
				{
					const double Up = Sea.At(37.0 * K, 53.0 * ((K * 7) % 400));
					Sum += Up;
					Square += Up * Up;
					++N;
				}
			}
			const double Hs = 4.0 * std::sqrt(Square / N - Sum * Sum / N / N);
			Check("as high as they say, about the still sea", std::fabs(Hs / Sea.Significant() - 1.0) < 0.10 && std::fabs(Sum / N) < 0.05, Said("wind %.1f m/s: %.2f m measured, %.2f m said, mean %.3f", Wind, Hs, Sea.Significant(), Sum / N));
		}
		std::printf("Ships on them\n");
		Rules Held;
		Tally By[3][4];
		static constexpr double Winds[3] = { 3.0, 8.0, 13.0 };
		for (int W = 0; W < 3; ++W)
		{
			HullSea::Swells Sea;
			Sea.Begin(Winds[W], 0.7, 3);
			for (int K = 0; K < 4; ++K)
			{
				// (the sea on her bow, on her beam, and from astern)
				for (const double Heading : { -2.27, 0.35, 2.1 })
				{
					const Tally One = Steam(Sea, Sea.Significant(), Kinds[K], 0.7, Heading, 120.0, 30.0, false, Held, K + 1);
					Tally& All = By[W][K];
					All.Heel += One.Heel;
					All.Pitch += One.Pitch;
					All.Heave += One.Heave;
					All.MostHeel = std::max(All.MostHeel, One.MostHeel);
					All.MostPitch = std::max(All.MostPitch, One.MostPitch);
					All.Pictures += One.Pictures;
					All.White += One.White;
					All.Threw = std::max(All.Threw, One.Threw);
					All.Hits += One.Hits;
					All.Weather += One.Weather;
					All.Lee += One.Lee;
					All.Bare = std::max(All.Bare, One.Bare);
				}
				const Tally& All = By[W][K];
				std::printf("  note  wind %.0f m/s, %s: heels %.2f degrees on the mean, %.1f at the most; pitches %.2f, %.1f; lifts %.2f m; %.1f waves a minute strike hard, water thrown %.1f m up at the most\n", Winds[W], Kinds[K].Name, All.Rms(All.Heel), All.MostHeel, All.Rms(All.Pitch), All.MostPitch, All.Rms(All.Heave), 1800.0 * static_cast<double>(All.Hits) / static_cast<double>(All.Pictures), All.Threw);
			}
		}
		bool bRougher = true, bSmaller = true, bMoves = true;
		for (int K = 0; K < 4; ++K)
		{
			bRougher = bRougher && By[2][K].Rms(By[2][K].Heel) > 1.5 * By[0][K].Rms(By[0][K].Heel) && By[2][K].White > 2.0 * By[0][K].White;
			bMoves = bMoves && By[1][K].Rms(By[1][K].Heel) > 0.25 && By[1][K].Rms(By[1][K].Heave) > 0.05;
		}
		for (int W = 0; W < 3; ++W) bSmaller = bSmaller && By[W][0].Rms(By[W][0].Heel) > 1.6 * By[W][3].Rms(By[W][3].Heel) && By[W][0].Rms(By[W][0].Pitch) > 1.6 * By[W][3].Rms(By[W][3].Pitch);
		Check("no ship glides: every one moves in a fresh breeze", bMoves, "heels over 0.25 degrees and lifts over 5 cm on the mean");
		Check("a rough sea moves them more than a light air, and throws more water up their sides", bRougher, "each of the four");
		Check("a destroyer rides livelier than a battleship", bSmaller, "in each wind, in heel and pitch");
		long long Weather = 0, Lee = 0, Calm = 0, Rough = 0;
		for (int K = 0; K < 4; ++K)
		{
			Weather += By[2][K].Weather + By[1][K].Weather;
			Lee += By[2][K].Lee + By[1][K].Lee;
			Calm += By[0][K].Hits;
			Rough += By[2][K].Hits;
		}
		Check("the waves strike the side they come to more than the lee", Weather > 2 * Lee && Weather > 20, Said("%lld against %lld", Weather, Lee));
		Check("they strike harder and more often in a rough sea", Rough > 3 * Calm && Rough > 50, Said("%lld against %lld", Rough, Calm));
		// (alike ships apart, and the same ship at another rate of pictures)
		{
			HullSea::Swells Sea;
			Sea.Begin(9.0, 0.7, 3);
			const Tally A = Steam(Sea, Sea.Significant(), Kinds[0], 0.7, 0.35, 120.0, 30.0, false, Held, 21), B = Steam(Sea, Sea.Significant(), Kinds[0], 0.7, 0.35, 120.0, 30.0, false, Held, 22, -1.0, 400.0);
			double Ab = 0.0, Aa = 0.0, Bb = 0.0;
			for (size_t K = 0; K < A.Heels.size(); ++K)
			{
				Ab += A.Heels[K] * B.Heels[K];
				Aa += A.Heels[K] * A.Heels[K];
				Bb += B.Heels[K] * B.Heels[K];
			}
			Check("two ships of a class 400 m apart do not roll as one", std::fabs(Ab / std::sqrt(Aa * Bb)) < 0.6, Said("their rolls alike by %.2f", Ab / std::sqrt(Aa * Bb)));
			const Tally Slow = Steam(Sea, Sea.Significant(), Kinds[0], 0.7, -1.9, 120.0, 20.0, false, Held, 21), Fast = Steam(Sea, Sea.Significant(), Kinds[0], 0.7, -1.9, 120.0, 60.0, false, Held, 21);
			const double S = Slow.Rms(Slow.Heel), F = Fast.Rms(Fast.Heel);
			Check("she rides the same at 20 pictures a second as at 60", std::fabs(S / F - 1.0) < 0.10 && Slow.Hits > 0 && std::fabs(static_cast<double>(Slow.Hits) / static_cast<double>(Fast.Hits) - 1.0) < 0.5, Said("heels %.3f and %.3f, struck %lld and %lld times", S, F, Slow.Hits, Fast.Hits));
		}
		{
			// (a cut far on in time, as when the battle is run ahead)
			HullSea::Swells Sea;
			Sea.Begin(11.0, 0.7, 3);
			HullSea::Fleet All;
			All.Begin(&Sea, 0.7);
			HullSea::Ask Her;
			Her.Speed = 14.0;
			HullSea::Usual(Her, Sea.Significant());
			double Most = 0.0;
			HullSea::Ride Last;
			for (int K = 0; K < 240; ++K)
			{
				const double T = K < 120 ? K / 30.0 : 900.0 + K / 30.0;
				Sea.SetTime(T);
				All.Look(true, 0.0, 0.0, 0);
				const HullSea::Ride Now = All.Move(T, Her);
				if (K > 124 || (K > 4 && K < 120)) Most = std::max({ Most, std::fabs(Now.Heel - Last.Heel), std::fabs(Now.Pitch - Last.Pitch) });
				Last = Now;
			}
			Check("after a cut she lies on the sea there at once, and goes on from it", Most < 0.35, Said("at the most %.2f degrees from one picture to the next", Most));
		}
		std::printf("Ships on the real water\n");
		{
			Drawn Sea(10.0);
			Tally Destroyer, Battleship;
			Destroyer = Steam(Sea, Sea.Significant(), Kinds[0], 0.7, 0.35, 30.0, 20.0, true, Held, 31);
			Battleship = Steam(Sea, Sea.Significant(), Kinds[3], 0.7, 0.35, 30.0, 20.0, true, Held, 32);
			Check("they ride its own waves, the destroyer the more", Destroyer.Rms(Destroyer.Heel) > 0.5 && Destroyer.Rms(Destroyer.Heel) > 1.5 * Battleship.Rms(Battleship.Heel) && Battleship.Rms(Battleship.Heel) > 0.1, Said("heels %.2f and %.2f degrees on the mean in waves of %.1f m, struck %lld and %lld times", Destroyer.Rms(Destroyer.Heel), Battleship.Rms(Battleship.Heel), Sea.Significant(), Destroyer.Hits, Battleship.Hits));
			Check("the water at their sides leaves little of their bottoms bare", Destroyer.Bare < 2.0 && Battleship.Bare < 3.0, Said("at their sterns %.2f and %.2f m under the waterline at the most", Destroyer.Bare, Battleship.Bare));
		}
		for (const Rule* R : { &Held.Numbers, &Held.Limits, &Held.Smooth, &Held.Bounds, &Held.Thrown, &Held.Struck, &Held.Rests }) R->Tell();
		Plating();
		Lying();
		UnderAnAirBattle();
		Lost();
	}
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
