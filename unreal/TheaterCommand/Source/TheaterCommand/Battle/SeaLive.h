#pragma once

#include "Battle/ConvoyDesk.h"
#include "Battle/SeaAdmiral.h"
#include "Battle/SeaFeed.h"
#include "Battle/SeaFreeEyeGlue.h"
#include "Battle/SeaNightClock.h"
#include "Battle/SeaShow.h"

#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

/**
 * A live sea battle's talk with its rules (release 2, the row "seacommand"; Battle/SEA-LIVE.md): it opens the battle, asks
 * the rules for the next seconds just before the picture needs them, gives each answer to the show (as a view of a
 * recording that is still being written) and to the admiral's desk, carries his orders to the rules and their yes or no
 * back, and at the end fetches the after card and what the campaign is to be told.
 *
 * Like the signals officer between the bridge and the fleet: he runs both ways with messages and decides nothing.
 *
 * Plain C++, no engine: ASeaBattle gives it the campaign session's calls, Tools/sea_live the game's own rules in a pipe, and
 * plays whole battles through it.
 */
namespace SeaLive
{
	using Json = SeaFeed::Json;

	/** One call of the rules (TC.<Function>), its arguments a JSON array: true with the answer's text ("null" where it
	 * answers nothing), false with why. */
	using Rules = std::function<bool(const std::string& Function, const std::string& Arguments, std::string& Reply, std::string& Error)>;

	/** The text of an object's own field, as it stands in Source (which is a JSON object); empty where it has none. */
	std::string FieldText(const std::string& Source, const char* Key);

	class Action
	{
	public:
		/** The most battle seconds the rules are asked for at once, up to x4 and past it (the approach and the chase). */
		static constexpr double Stride = 1.0, LongStride = 2.0;
		/** The approach's own pace; above it (N) at most this many strides a frame. */
		static constexpr double ApproachPace = 8.0;
		static constexpr int LeapStrides = 2;
		/** A frame longer than this, real seconds, moves the battle no further than this: a hitch never skips the fight. */
		static constexpr double LongestFrame = 0.1;
		/** Battle seconds the picture runs on after the last blow before the card comes up; none where he handed it over. */
		static constexpr double Linger = 4.0;
		/** The rules failing this many times one after another: the battle cannot go on. */
		static constexpr int FailuresMost = 3;

		/** Opens it: Function is customSeaStart or seaStart, Arguments its JSON array. False, with why, where the rules have
		 * no such battle or its opening does not read: nothing is to be drawn then. */
		bool Begin(const Rules& InRules, const std::string& Function, const std::string& Arguments, std::string& OutWhy);
		/** The battle so far as a recording of one view (SeaFeed::ReadRecording): what the scene opens on. */
		const std::string& Recording() const { return Opening; }

		/** What he has ordered since last asked goes to the rules, and their answers to the desk. While the battle is held no
		 * view comes by itself, so one is fetched: his orders stand on the plot at once. */
		void Orders();
		/** The battle moves on by a frame of RealSeconds, at the desk's pace: the new views are put after Views (the
		 * recording's), and the battle time to show is given back (never past the latest view). After the end the ships
		 * steam on with their guns silent, so the picture stays alive behind the card. */
		double Step(double RealSeconds, std::vector<SeaFeed::Frame>& Views);

		/** Above 0, and while the film is on (the row "seagrand"): where the desk hurries, through the quiet minutes and again
		 * through the chase, the picture runs at this pace instead, a ship as heavy as she is, and what it falls behind is kept
		 * (Behind). RunOn makes it good between two shots: the rules run on by as much at once, no further than the first
		 * contact, and the battle time to go on from is given back. So the first shot falls as soon as it did. */
		double Stroll = 0.0;
		/** The battle time of what the film wants to show next (Director::Awaits), -1 none: no run goes past it. In the chase
		 * none goes past the loss of a ship either. */
		double Awaits = -1.0;
		double Behind() const { return Owing; }
		double RunOn(std::vector<SeaFeed::Frame>& Views);
		/** RunOn never makes good more than this at once, battle seconds: the rest is left for the next time. */
		static constexpr double LongestRun = 90.0;

		SeaAdmiral::Desk& Desk() { return His; }
		const SeaAdmiral::Desk& Desk() const { return His; }
		double Now() const { return T; }
		/** Above 0: the picture runs no faster than this for now, whatever the desk says, and nothing of it is made good: the film
		 * shows a ship's last moments, or her magazine, at the pace such things have (the row "seaepic"; the pursuit after a won
		 * fight runs at twice the pace). Only where the picture strolls is it made good like the rest (Stroll). */
		double Holds = 0.0;
		/** The pace the picture runs at now: the desk's, 1 after the end; and without Holds. */
		double Pace() const { return Holds > 0.0 ? std::min(Asked(), Holds) : Asked(); }
		double Asked() const { return bOver || bFailed ? 1.0 : bNight ? Night.Ran() : Strolls() ? Stroll : His.Pace(); }

		/** A convoy's night (its views say so, view.convoy): Step shows it by the night's own clock (Battle/SeaNightClock), the
		 * empty hours in shots of a few seconds. Leapt: the time Step gave back is a cut away from the last (SeaShow::Leap). */
		bool IsNight() const { return bNight; }
		/** The desk he commands such a night from (Battle/ConvoyDesk), null in a battle of fleets: his orders, the clock and the cards
		 * are its own, and Desk above keeps the camera's part alone (the film, a place to look at). It reads each view as the
		 * picture comes to it, so that its plot and its names stand where the ships are seen; what he has ordered it reads at once. */
		ConvoyDesk::Desk* NightDesk() { return bNight ? &Pack : nullptr; }
		const ConvoyDesk::Desk* NightDesk() const { return bNight ? &Pack : nullptr; }
		/** How far the convoy has steamed between the picture and the view that desk reads, board metres: its names are drawn, and
		 * his clicks read, that much back. */
		void NightAhead(double& X, double& Y) const;
		/** Once a frame, before the camera's: a place he asked that desk to be taken to is passed on to the camera's part. True:
		 * there was one. */
		bool NightLook();
		/** That desk's sounds since last asked; what he does there keeps the film from taking the picture back meanwhile. */
		std::vector<std::string> NightSounds();
		/** The picture for that desk, with that taken off; none under the water. */
		ConvoyDesk::Lens NightGlass(const SeaAdmiral::Lens& Of) const;
		bool Leapt() const { return bNight && Night.Leapt(); }
		const SeaNight::Clock& Hours() const { return Night; }
		bool Over() const { return bOver || bFailed; }
		/** He has pressed CONTINUE: hand back Answer(). */
		bool Closed() const { return bNight ? Pack.Closed() : His.Closed(); }
		/** TC.battleEnd's answer as it came, for the door that opened the battle; empty where its rules failed. */
		const std::string& Answer() const { return End; }

		/** For the log and the tests: calls made and refused, views given, orders and those the rules said no to. */
		int Views = 0, OrdersSent = 0, OrdersRefused = 0, Failures = 0;
		std::string LastError;

	private:
		bool Ask(const char* Function, const std::string& Arguments, std::string& Reply);
		/** bNow: an answer to an order of his, which the night's desk reads at once. */
		bool Read(const std::string& Reply, SeaFeed::Frame& Out, bool bNow = false);
		/** The views the picture has come to go to the night's desk (bAll: every one that has come). */
		void Reaches(double At, bool bAll);
		/** A frame of a night in which the rules were asked for no more of it: they work at what it would have been worth to the
		 * staff meanwhile (TC.convoyCount), so that its card stands the sooner. */
		void Count();
		void Fail(const std::string& Why);
		/** The desk hurries, and the picture does not. */
		bool Strolls() const { return Stroll > 0.0 && (His.Hurries() || His.Chases()); }
		/** The rules' next Seconds as a view after Views; false where there is none to be had this frame. */
		bool Fetch(double Seconds, std::vector<SeaFeed::Frame>& Views);
		/** A frame of a convoy's night, and what the rules answer to its clock's question. */
		double StepNight(double Real, std::vector<SeaFeed::Frame>& Given);
		bool FetchNight(const SeaNight::Clock::Question& Q, std::vector<SeaFeed::Frame>& Given);
		/** After the end: a view of the ships steaming on, their guns silent. */
		void SteamOn(std::vector<SeaFeed::Frame>& Given);
		/** The card, once the picture has seen the last of it. */
		void AskEnd();

		Rules Call;
		SeaAdmiral::Desk His;
		SeaFeed::Memory Kept;
		SeaFeed::Frame Last;
		/** Events the rules told with a view that is not shown (the one after an order): they go with the next that is. */
		std::vector<SeaShow::Event> Owed;
		std::vector<SeaShow::Zone> OwedZones;
		bool bOwedZones = false;
		std::string Opening, End;
		double T = 0.0, Fed = 0.0, OverAt = 0.0, Owing = 0.0;
		int InARow = 0, Stood = 0;
		SeaNight::Clock Night;
		SeaNight::Word Hour;
		ConvoyDesk::Desk Pack;
		std::deque<std::pair<double, Json>> Unread;
		/** The battle time of the last view Pack has read. */
		double ReadAt = 0.0;
		bool bCounted = false;
		bool bNight = false;
		bool bOver = false, bHanded = false, bAsked = false, bFailed = false;
	};

	/** The pieces' leading ships as drawn, for the desk's tags: a piece with none left in its line has its first still
	 * afloat (limping home), or none. */
	void StandsOf(const SeaShow::Show& Show, const SeaFreeEye::Lengths& Long, std::vector<SeaAdmiral::Stand>& Out);

	/** The picture as a camera at Eye looking at Look sees it: Lens degrees across, Aspect wide to high (board metres), turned
	 * over to the right by Roll degrees (SeaLiveEye::Shot's). The two functions hold everything they need by themselves. */
	SeaAdmiral::Lens GlassOf(const FreeEye::Vec& Eye, const FreeEye::Vec& Look, double Lens, double Aspect, double Roll = 0.0);
}
