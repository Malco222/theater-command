// What is heard under the water (row "undersound", Battle/SeaUnderSound.h), run by Tools/sea_show/run.sh: the ears stand
// 25 metres off a boat in the recorded convoy nights and hear the whole night through, as FSeaUnder does. Held: no blow
// too far off is heard and none close by is lost but in a crowd; never more than a set number begin together; no take twice
// running; a nearer blow is never the quieter; the screws and the torpedo swell and fade without a step.
// Usage: under_sound_test recording.json ...
#include "Battle/SeaFeed.h"
#include "Battle/SeaShow.h"
#include "Battle/SeaUnderSound.h"
#include "Battle/SeaUnderTale.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>

namespace
{
	int Checks = 0, Failed = 0;
	void Hold(bool bTrue, const std::string& What)
	{
		++Checks;
		if (bTrue) return;
		if (++Failed <= 20) std::printf("  FAILED %s\n", What.c_str());
	}

	void Laws()
	{
		for (uint64_t Seed = 0; Seed < 200; ++Seed)
		{
			UnderSound::Ears E;
			E.Begin(Seed);
			std::string Last;
			for (int K = 0; K < 60; ++K)
			{
				const UnderSound::Heard H = E.Charge(K * 1.0, 20.0 + 6.0 * (K % 9));
				Hold(static_cast<bool>(H) && H.Take != Last, "a close charge is heard, and never the last take again");
				if (H) Last = H.Take;
				Hold(H.Pitch >= 0.93 && H.Pitch <= 1.07 && H.Wait >= 0.0 && H.Wait < 0.06, "its pitch and its way through the water");
			}
			E.Begin(Seed);
			int Crowd = 0;
			for (int K = 0; K < 14; ++K) Crowd += E.Charge(100.0 + 0.1 * K, 60.0) ? 1 : 0;
			Hold(Crowd == UnderSound::Ears::MostClose, "fourteen charges at once close by: a set number heard");
			E.Begin(Seed);
			for (int K = 0; K < 14; ++K) E.Charge(100.0 + 0.05 * K, 500.0);
			Hold(!E.Charge(100.8, 150.0) && E.Charge(100.9, 60.0), "in a crowd of far ones, one close by is still heard");
			Hold(static_cast<bool>(E.Charge(106.0, 60.0)), "and the next, once they are over");
			Hold(static_cast<bool>(E.Charge(3.0, 60.0)), "and after the battle was wound back");
			Hold(!E.Charge(200.0, UnderSound::HeardBy + 1.0), "none past its reach");
		}
		// (as recorded, the loudest four tenths of a second: close -11.5 LUFS, off to one side -15, far -20)
		auto Loud = [](double Far)
		{
			UnderSound::Ears E;
			E.Begin(7);
			const UnderSound::Heard H = E.Charge(0.0, Far);
			return 20.0 * std::log10(H.Gain) + (Far <= UnderSound::CloseBy ? -11.5 : Far <= UnderSound::MidBy ? -15.0 : -20.0);
		};
		double Before = Loud(5.0);
		for (double Far = 6.0; Far <= UnderSound::HeardBy; Far += 1.0)
		{
			const double Now = Loud(Far);
			Hold(Now <= Before + 1.7, "farther off is never louder (" + std::to_string(Far) + " m: " + std::to_string(Now) + " after " + std::to_string(Before) + ")");
			Hold(Before - Now < 2.0, "and no step down between two metres");
			Before = Now;
		}
		for (double Speed = 0.0; Speed <= 20.0; Speed += 0.5)
			for (double Far = 0.0; Far < 2000.0; Far += 5.0)
			{
				const UnderSound::Screws A = UnderSound::ScrewsOf(Far, Speed), B = UnderSound::ScrewsOf(Far + 5.0, Speed);
				Hold(A.Close >= B.Close && A.Close <= 1.0 && A.Off >= 0.0 && A.Off <= 0.45 && std::abs(A.Off - B.Off) < 0.02 && A.Close - B.Close < 0.17, "the screws, metre by metre");
				Hold(A.Close * A.Close + A.Off * A.Off >= B.Close * B.Close + B.Off * B.Off, "and nearer is never quieter");
			}
		// The ear after a blow: the steady sounds step back by 12 dB at most and are whole again within three seconds.
		UnderSound::Ears Stun;
		Stun.Begin(3);
		Hold(Stun.Hears(0.0) == 1.0, "nothing takes the steady sounds back before a blow");
		Hold(static_cast<bool>(Stun.Charge(10.0, 20.0)), "a blow");
		double Least = 1.0, Prior = 0.0;
		for (double T = 10.1; T < 14.0; T += 0.05)
		{
			const double At = Stun.Hears(T);
			Least = std::min(Least, At);
			Hold(At >= 0.25 && At <= 1.0 && (Prior == 0.0 || (At >= Prior && At - Prior < 0.05)), "they come back smoothly");
			Prior = At;
		}
		Hold(Least < 0.28 && Prior == 1.0, "they step back, and are whole again: " + std::to_string(Least));
		for (double Far = 5.0; Far < 1300.0; Far += 5.0)
		{
			UnderSound::Ears Blow;
			Blow.Begin(static_cast<uint64_t>(Far));
			const UnderSound::Heard H = Blow.Struck(1.0, Far);
			Hold(static_cast<bool>(H) == (Far <= UnderSound::HeardBy) && H.Gain <= 1.0 && (Far > UnderSound::StruckBy || (H.Pitch < 0.9 && H.Gain > 0.48)), "a torpedo's hit " + std::to_string(Far) + " m off");
		}
		// Charges that fall in together: a patter, never a wall, and each quieter the farther off.
		UnderSound::Ears In;
		In.Begin(7);
		int Fell = 0;
		double Last = -1.0;
		for (int K = 0; K < 24; ++K)
		{
			const UnderSound::Heard H = In.Splash(100.0, 10.0 + K);
			if (!H) continue;
			++Fell;
			Hold(H.Gain <= 0.5 && H.Gain > 0.3 && H.Pitch > 0.8 && H.Pitch < 1.03, "a splash");
			Hold(H.Wait > Last + 0.08 && H.Wait < 1.7, "each after the one before");
			Last = H.Wait;
		}
		Hold(Fell >= 10 && Fell <= 18, "a pattern of ten is all heard, a salvo of two dozen as a patter: " + std::to_string(Fell));
		Hold(static_cast<bool>(In.Splash(5.0, 10.0)), "and heard when a battle is wound back");
	}

	/** bFilm: as the film lets charges and salvos go (SeaUnderTale), one after another. */
	void Night(const std::string& Path, bool bFilm)
	{
		std::ifstream In(Path, std::ios::binary);
		const std::string Text((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		SeaFeed::Recording Rec;
		std::string Error;
		if (!SeaFeed::ReadRecording(Text, Rec, Error) || Rec.Views.empty())
		{
			Hold(false, Path + " can't be read: " + Error);
			return;
		}
		SeaShow::Show Live(Rec.Seed ? Rec.Seed : 239);
		Live.SetField(Rec.Board);
		size_t Taken = 0;
		auto TakeNext = [&]()
		{
			const SeaFeed::Frame& V = Rec.Views[Taken++];
			Live.Take(V.Head.T, V.Pieces, V.Events, V.bZones ? &V.Zones : nullptr, V.Head.Contact);
		};
		TakeNext();
		UnderSound::Ears E;
		E.Begin(Rec.Board.Seed);
		const double From = Rec.Views.front().Head.T, To = Rec.Views.back().Head.T;
		int Bursts = 0, Heard = 0, Close = 0, CloseLost = 0, Tubes = 0, Struck = 0, Most = 0, Sounds = 0;
		double Close0 = 0.0, Off0 = 0.0, Fish0 = 0.0, LastT = -1.0, WorstStep = 0.0, Swelled = 0.0, Ran = 0.0, X = 0.0, Y = 0.0, Z = -30.0;
		int Boat = -1;
		std::vector<double> Ends;
		UnderSound::Running Run;
		SeaUnderFilm::Tale Stirs;
		std::vector<SeaUnderFilm::Tale::Blast> Going;
		double Went = -1e9, TubeLast = -1e9;
		if (bFilm) Stirs.Begin();
		double Leap = 0.0;
		bool bEar = false;
		for (int K = 0; From + K / 15.0 <= To; ++K)
		{
			const double T = From + K / 15.0;
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
			Live.Advance(T);
			// (the ear: beside the first boat still afloat, whichever side's)
			const SeaShow::ShipOut* Her = Boat >= 0 ? Live.Ship(Boat) : nullptr;
			bool bCut = false;
			if (!Her || Her->Doing == SeaShow::Fate::Gone)
			{
				Boat = -1;
				for (const SeaShow::ShipOut& S : Live.Ships())
					if (Boat < 0 && S.Class == "ss" && S.Doing != SeaShow::Fate::Gone) Boat = S.Key;
				Her = Boat >= 0 ? Live.Ship(Boat) : nullptr;
				bCut = true;
			}
			bEar = Her != nullptr;
			if (Her)
			{
				bCut = bCut || std::hypot(Her->At.X + 25.0 - X, Her->At.Y - Y) > 5.0;
				X = Her->At.X + 25.0;
				Y = Her->At.Y;
				Z = -std::max(12.0, Her->Keel);
			}
			if (bFilm)
			{
				for (const SeaShow::Fx& Fx : Live.Effects) Stirs.Effect(T, Fx, Live);
				Stirs.Remember(T, Live);
				Stirs.WentOff(Went, T, Going);
				Went = T;
				for (const SeaUnderFilm::Tale::Blast& B : Going)
				{
					if (!bEar || B.What == "torpedo") continue;
					const double Far = std::sqrt((B.At.X - X) * (B.At.X - X) + (B.At.Y - Y) * (B.At.Y - Y) + (B.At.Z - Z) * (B.At.Z - Z));
					const UnderSound::Heard H = E.Charge(T, Far);
					++Bursts;
					Heard += H ? 1 : 0;
					if (Far <= UnderSound::CloseBy) (H ? Close : CloseLost) += 1;
					if (H) { ++Sounds; Ends.push_back(T + H.Wait + 6.5 / H.Pitch); }
				}
			}
			for (const SeaShow::Fx& Fx : Live.Effects)
			{
				if (!bEar) break;
				const double Far = std::sqrt((Fx.At.X - X) * (Fx.At.X - X) + (Fx.At.Y - Y) * (Fx.At.Y - Y) + (Fx.At.Z - Z) * (Fx.At.Z - Z));
				UnderSound::Heard H;
				if (Fx.Kind == SeaShow::FxKind::ChargeBurst)
				{
					if (bFilm) continue; // (below, as it goes off)
					++Bursts;
					H = E.Charge(T, Far);
					Heard += H ? 1 : 0;
					if (Far <= UnderSound::CloseBy) (H ? Close : CloseLost) += 1;
					Hold(!H || Far <= UnderSound::HeardBy, "no charge past its reach");
				}
				else if (Fx.Kind == SeaShow::FxKind::TorpedoHit)
				{
					H = E.Struck(T, Far);
					Struck += H ? 1 : 0;
				}
				else if (Fx.Kind == SeaShow::FxKind::TrackStart)
				{
					const SeaShow::ShipOut* By = Live.Ship(static_cast<int>(Fx.Size));
					if (By && By->Class == "ss" && (H = E.Tube(T, By->Key, Far, bFilm ? SeaUnderFilm::Apart : 0.0)))
					{
						Hold(H.Wait >= 0.0 && H.Wait < 7.0, "a tube is heard as its torpedo leaves it");
						if (bFilm) Hold(std::abs(T + H.Wait - TubeLast) > 0.5, "no two tubes in one breath");
						TubeLast = T + H.Wait;
						++Tubes;
					}
				}
				if (H)
				{
					++Sounds;
					Ends.push_back(T + H.Wait + 6.5 / H.Pitch);
				}
			}
			Live.Effects.clear();
			Ends.erase(std::remove_if(Ends.begin(), Ends.end(), [T](double At) { return At <= T; }), Ends.end());
			Most = std::max(Most, static_cast<int>(Ends.size()));
			double CloseNow = 0.0, OffNow = 0.0, Fish = 0.0;
			for (const SeaShow::ShipOut& S : Live.Ships())
			{
				if (!bEar || S.Class == "ss" || S.Doing == SeaShow::Fate::Gone || S.Speed < 2.0) continue;
				const UnderSound::Screws One = UnderSound::ScrewsOf(std::sqrt((S.At.X - X) * (S.At.X - X) + (S.At.Y - Y) * (S.At.Y - Y) + Z * Z), S.Speed);
				if (One.Close + 0.1 * One.Off > CloseNow + 0.1 * OffNow) { CloseNow = One.Close; OffNow = One.Off; }
			}
			for (const SeaShow::TorpOut& P : Live.Torpedoes())
				if (bEar) Fish = std::max(Fish, UnderSound::FishAt(std::sqrt((P.At.X - X) * (P.At.X - X) + (P.At.Y - Y) * (P.At.Y - Y) + (Z + 3.6) * (Z + 3.6))));
			if (LastT >= 0.0 && !bCut) WorstStep = std::max({ WorstStep, std::abs(CloseNow - Close0), std::abs(Fish - Fish0) });
			Close0 = CloseNow;
			Off0 = OffNow;
			Fish0 = Fish;
			LastT = T;
			const UnderSound::Running Was = Run;
			Run.Step({ CloseNow, OffNow, 1.0 }, Fish, 1.0 / 15.0);
			Leap = std::max({ Leap, std::abs(Run.Ship.Close - Was.Ship.Close), std::abs(Run.Fish - Was.Fish) });
			Hold(Run.Ship.Close >= 0.0 && Run.Ship.Close <= 1.0 && Run.Fish >= 0.0 && Run.Fish <= 1.0, "no loop louder than it was recorded");
			Swelled = std::max(Swelled, CloseNow + Off0);
			Ran = std::max(Ran, Fish);
		}
		Hold(Most <= 2 * UnderSound::Ears::MostClose, "voices at once: " + std::to_string(Most));
		Hold(Leap < 0.24, "a loop leaps in a frame: " + std::to_string(Leap));
		std::printf("%s%s: %d charges, %d heard (%d close by, %d of those lost in a crowd), %d tubes, %d ships struck, at most %d blows sounding; screws up to %.2f, torpedoes %.2f, the largest step in a frame %.3f, heard as %.3f\n",
			Path.substr(Path.rfind('/') + 1).c_str(), bFilm ? " (film)" : "", Bursts, Heard, Close, CloseLost, Tubes, Struck, Most, Swelled, Ran, WorstStep, Leap);
	}
}

int main(int Count, char** Paths)
{
	Laws();
	for (int K = 1; K < Count; ++K)
	{
		Night(Paths[K], false);
		Night(Paths[K], true);
	}
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
