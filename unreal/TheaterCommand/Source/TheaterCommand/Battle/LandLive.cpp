#include "Battle/LandLive.h"
#include "Battle/LandLivePace.h"

#include "TheaterCommand.h"
#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"
#include "HAL/RunnableThread.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "Release2Ship.h"
#include "Rules/RulesHost.h"

#include <cstdlib>
#include <cstring>
#include <utility>

namespace
{
	/** A string as a JSON string, quoted and escaped. */
	FString Quoted(const FString& Text)
	{
		FString Out = TEXT("\"");
		for (const TCHAR C : Text)
		{
			if (C == TEXT('"') || C == TEXT('\\')) { Out.AppendChar(TEXT('\\')); Out.AppendChar(C); }
			else if (C < 32) Out += FString::Printf(TEXT("\\u%04x"), static_cast<int32>(C));
			else Out.AppendChar(C);
		}
		Out.AppendChar(TEXT('"'));
		return Out;
	}

	/** A field's text from a small JSON answer ({"ok":false,"why":"..."}), without reading the whole (plain words only). */
	FString FieldText(const FString& Json, const TCHAR* Name)
	{
		const FString Opening = FString::Printf(TEXT("\"%s\":\""), Name);
		const int32 At = Json.Find(Opening);
		if (At == INDEX_NONE) return FString();
		FString Out;
		for (int32 I = At + Opening.Len(); I < Json.Len() && Json[I] != TEXT('"'); ++I)
		{
			if (Json[I] == TEXT('\\') && I + 1 < Json.Len()) ++I;
			Out.AppendChar(Json[I]);
		}
		return Out;
	}

	/** The vehicles knock down what they drive through on the screen (the look "knockdown", or "all", in
	 * -TheaterLandTrial=, read as the battle reads it: its LandParts::OnTrial). */
	bool KnocksDown()
	{
		FString Looks;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterLandTrial="), Looks, false);
		Looks = FString::Printf(TEXT(",%s,"), *Looks.Replace(TEXT(" "), TEXT("")).ToLower());
		return Looks.Contains(TEXT(",knockdown,")) || Looks.Equals(TEXT(",all,"));
	}
}

FLandLive::FLandLive()
{
	Wake = FPlatformProcess::GetSynchEventFromPool(false);
}

FLandLive::~FLandLive()
{
	Close();
	if (Wake)
	{
		FPlatformProcess::ReturnSynchEventToPool(Wake);
		Wake = nullptr;
	}
}

namespace
{
	/** The player's battle rules, in the order the practice card lists them (FLandLive::FRule). */
	// (each tip: what the rule does, then "Off:" what changes; the UI director, 22 November 20:56Z. Smoke is off until he
	// switches it on: the tactics thread's paired measure, 21:29Z, has an attacking staff's own screens blunting its own
	// assault on plains, forest and city, so it stays his choice until that is mended.)
	const FLandLive::FRule LandRuleTable[] = {
		{ TEXT("cutters"), TEXT("Hedge cutters"), TEXT("Your tanks cut a gap through a hedge where you pick (from July 1944). Off: no cutting; tanks cross hedges as they always have."), TEXT("TheaterLandNoCutters"), true, nullptr },
		{ TEXT("smoke"), TEXT("Smoke on call"), TEXT("Your men on foot lay a smoke screen along a line you drag, and both staffs lay their own. Off: no smoke screens."), TEXT("TheaterLandNoSmoke"), false, TEXT("TheaterLandSmoke") },
		{ TEXT("hide"), TEXT("Forest ambushes"), TEXT("Units in woods stay hidden from the enemy until found or firing. Off: woods hide no one."), TEXT("TheaterLandNoHide"), true, nullptr },
		{ TEXT("relief"), TEXT("Hold till relieved"), TEXT("A unit digs in to wait for a corps coming up; if help comes late, it breaks sooner. Off: no hold order; help simply arrives."), TEXT("TheaterLandNoRelief"), true, nullptr },
		{ TEXT("rider"), TEXT("Dispatch riders"), TEXT("A corps coming up sends a rider ahead; click him for its news. Off: help arrives with no word ahead."), TEXT("TheaterLandNoRider"), true, nullptr },
		// (Brian, 22 November 17:33Z, "make it where we can toggle it off", and 21:21Z, each starting on)
		{ TEXT("phones"), TEXT("Field telephones"), TEXT("The defense's posts are wired to their headquarters, so orders reach them quickly until shellfire cuts a line. Off: no telephone lines."), TEXT("TheaterLandNoPhones"), true, nullptr },
		// (release 1.5: Stretcher bearers start off, the release 1.5 lead 23 Nov 05:37Z under Brian's rule that a new rule ships on only
		// if it plays clean: a light case the rules stood back up still lay on the screen. Mended since (TESTS-5: TrackDelta.rose, and
		// LandMen's man getting up), so release 2's ship list turns the row on. -TheaterLandRuleBearers turns them on for a run.)
		{ TEXT("bearers"), TEXT("Stretcher bearers"), TEXT("Bearers carry the wounded back, and the lightly hurt return to the line later in the battle. Off: no one comes back."), TEXT("TheaterLandNoBearers"), false, TEXT("TheaterLandRuleBearers") },
		{ TEXT("patrol"), TEXT("Night patrol"), TEXT("While you place your army, send a unit on foot out the night before to find hidden posts; it may be caught. Needs Forest ambushes. Off: no patrols."), TEXT("TheaterLandNoPatrol"), true, nullptr },
		// (looks only, release 2: Brian, 23 November 01:11Z, "Do all of these"; the 3D game draws them once its own trial
		// passes, and nothing in the fight reads them)
		// (Captured tanks, Old ruts and Scarred ground start off, the lead 23 Nov 01:40Z and 01:45Z: a drawn look waits for the art director's
		// stills and 45 fps on the Mac, then its row flips to on in one line; -TheaterLandRuleCaptured, -TheaterLandRuleOldRuts and
		// -TheaterLandRuleScars turn one on for a run. Worn uniforms stayed on in release 2 (nothing draws them until the 3D's own trial word); in 1.5 they start off too. The 3D's
		// -TheaterLandWorn=N and -TheaterLandOldRuts=N stand-ins are other flags.)
		{ TEXT("captured"), TEXT("Captured tanks"), TEXT("An army that lately beat one with tanks fields a few of them in its own paint. Off: every tank is its own side's."), TEXT("TheaterLandNoCaptured"), false, TEXT("TheaterLandRuleCaptured") },
		// (release 1.5: Worn uniforms start off with the other looks, the release 1.5 lead 23 Nov 06:38Z; -TheaterLandRuleWorn
		// turns them on for a run. The 3D's -TheaterLandWorn=N stand-in is another flag.)
		{ TEXT("worn"), TEXT("Worn uniforms"), TEXT("Men long in the line without a rest wear faded, patched kit. Off: every army is turned out fresh."), TEXT("TheaterLandNoWorn"), false, TEXT("TheaterLandRuleWorn") },
		{ TEXT("mud"), TEXT("Old ruts"), TEXT("A field fought over in the mud keeps its ruts for the next battle there. Off: the ground dries out between battles."), TEXT("TheaterLandNoOldRuts"), false, TEXT("TheaterLandRuleOldRuts") },
		// (Shell blasts, release 2: Brian, 23 November 05:04Z, "explosions on the ground should be able to take out multiple
		// people if they are close to it". The drill's, looks only: the rules' counts are untouched. Off until a Mac
		// off/on line and the art director pass; -TheaterLandRuleBlast turns it on for a run.)
		{ TEXT("escort"), TEXT("Infantry with tanks"), TEXT("Riflemen near a friendly tank walk behind it for cover as it advances, and step out of the way of their own tanks and trucks. An enemy tank can run a man over. Off: men and vehicles move on their own."), TEXT("TheaterLandNoEscort"), false, TEXT("TheaterLandRuleEscort") },
		// (Squad life, release 2: Brian, 25 November 13:40Z, "i dont want all the soldiers of a squad doing the exact same
		// thing at the same time. I want them to work together and look real as individuals apart of a squad". The drill's,
		// looks only: nothing in the fight reads it, and a battle ends the same with it on or off (tests/land-squad-life). It
		// brings the drill book on with the men drawn as sections (no platoon crowds). Off until a Mac off/on line and the
		// art director pass it; -TheaterLandRuleSquadLife turns it on for a run.)
		{ TEXT("life"), TEXT("Squads of individuals"), TEXT("Each soldier does his own part of his squad's job in his own time: pairs rush in turn while their mates cover them, men react a moment apart, stand, kneel or lie as their cover suits, and each watches his own arc. Off: a squad moves and fires more as one."), TEXT("TheaterLandNoSquadLife"), false, TEXT("TheaterLandRuleSquadLife") },
		// (Heads up, hatches down, release 2: Brian, 25 November 15:11Z, "do those 3 ideas": tank commanders ride with heads
		// out for a better view, then button up when bullets fly. The drill's, looks only: each commander closes his
		// hatch in his own time, and a battle ends the same with it on or off (tests/land-hatches). What a closed-up tank
		// can see is not touched: that part changes results and waits for the design director's ruling under a switch of
		// its own. Off until a Mac off/on line and the art director pass it; -TheaterLandRuleHatches turns it on for a run.)
		{ TEXT("hatches"), TEXT("Heads up, hatches down"), TEXT("Each tank commander rides with his head out of the hatch for the view, and drops inside in his own time when rounds come at his tank or the enemy gets close: green crews early and for long, veterans late and briefly. Off: a platoon's tanks all close up together when the enemy is within 120 meters."), TEXT("TheaterLandNoHatches"), false, TEXT("TheaterLandRuleHatches") },
		// (Experience you can see, release 2: Brian, 25 November 15:11Z, "do those 3 ideas": green squads bunch up and
		// freeze under first fire, veterans spread out and get down fast. The drill's, looks only, by the block's training
		// alone (never its nation or the date); it works only with squad life on, and a battle ends the same with it on or
		// off (tests/land-seasoned). Off until a Mac off/on line and the art director pass it; -TheaterLandRuleSeasoned
		// turns it on for a run.)
		{ TEXT("seasoned"), TEXT("Experience you can see"), TEXT("A squad's training shows in how it moves. Green squads bunch together and freeze for a moment when first fired on; veterans keep wider gaps and get down at once. Needs Squads of individuals on. Off: every squad spaces itself and reacts alike."), TEXT("TheaterLandNoSeasoned"), false, TEXT("TheaterLandRuleSeasoned") },
		// (Veterans hear it coming, release 2: Brian, 28 November 2026, "approve all of these"; the design director's ruling
		// DD-0236, form 3: under a far gun's shell trained men are flat before it lands, new men a beat too late. The
		// drill's, looks only, by the block's experience alone: the men lost already read it, and a battle ends the same
		// with it on or off (tests/land-shellwise). A mortar bomb gives no notice, so it is not in it. On by the ship
		// list; Brian's pick, 22 December 2026.)
		{ TEXT("shellwise"), TEXT("Veterans hear shells coming"), TEXT("Men near where a far gun's shell comes down throw themselves flat. Veterans hear it in time and are down before it lands; new men stay on their feet a moment too long. Looks only: veterans already lose fewer men, and now you can see why. Off: everybody ducks only once the shell has burst."), TEXT("TheaterLandNoShellwise"), false, TEXT("TheaterLandRuleShellwise") },
		// (When the leader falls, release 2: Brian, 25 November 15:11Z, "do those 3 ideas": the squad hesitates a few
		// seconds, then the next man takes charge. The drill's, looks only: the acting leader is marked in the drill and
		// no man's model is swapped; it works only with squad life on, and a battle ends the same with it on or off
		// (tests/land-leaders). Off until a Mac off/on line and the art director pass it; -TheaterLandRuleLeaders turns it
		// on for a run.)
		{ TEXT("leaders"), TEXT("When the leader falls"), TEXT("When a squad's leader is hit, his men go to ground and hesitate for a few seconds, some looking his way, until the next man takes charge and leads them on. Green squads take longer. Needs Squads of individuals on. Off: a squad carries on as if nothing had happened."), TEXT("TheaterLandNoLeaders"), false, TEXT("TheaterLandRuleLeaders") },
		// (Tanks with minds of their own, release 2: Brian, 25 November 15:57Z, "i dont want the tanks and vehicles doing
		// the exact same thing as each other. i want everything to see like it has its own mind". The drill's, looks only:
		// the block's place and pace stay the rules', and a battle ends the same with it on or off (tests/land-tank-mind).
		// It needs neither squad life nor the drill book. Built by the tanks helper (AI-3, AI-9, AI-10, AI-12, HITS-6:
		// drill.ts minds, drill.json tankmind). -TheaterLandRuleTankMind turns it on for a run, -TheaterLandNoTankMind
		// off.)
		{ TEXT("tankmind"), TEXT("Tanks with minds of their own"), TEXT("Each tank acts for herself within her platoon's plan: she takes up an order at her own moment, keeps her own place in a line or a wedge 30 to 50 m from her mates, halts at her own spot to fire and moves on while her partner covers, fires her main gun from the halt, and keeps her own target, her hull to the threat and her turret on it. Most rounds fired at tanks miss, the more the further. Off: a platoon's tanks drive, halt and fire as one, and most rounds at tanks strike."), TEXT("TheaterLandNoTankMind"), false, TEXT("TheaterLandRuleTankMind") },
		// (Tank machine guns, release 2: Brian, 25 November 15:55Z, "i never see the machine guns on the tanks firing",
		// and 15:56Z, "i dont want it to be all the time as thats unrealistic with ammo". The drill's, looks only: a
		// battle ends the same with it on or off (tests/land-tankmg). It needs neither squad life nor the drill book.
		// Off until a Mac off/on line and the art director pass it; -TheaterLandRuleTankMg turns it on for a run.)
		{ TEXT("tankmg"), TEXT("Tank machine guns"), TEXT("Tanks fire their machine guns at enemy soldiers in short bursts, each tank at her own moment and at targets worth the rounds, with pauses between, and they ease off as their ammunition runs down. Off: tanks' machine guns stay silent."), TEXT("TheaterLandNoTankMg"), false, TEXT("TheaterLandRuleTankMg") },
		// (Only anti-tank weapons take a tank, release 2: Brian, 25 November 15:58Z, "are bullets taking out german
		// tanks? cannon fire or bazookas should be the only think taking them out". A REAL rule (the rules' sim.pierce,
		// LAND.pierce): it changes results. He kept it off until it played fair, and said yes to it on 22 December,
		// when it did. On from the ship list (Release2Ship.cpp, with the figures); -TheaterLandNoPierce turns it off for a run.)
		{ TEXT("pierce"), TEXT("Only anti-tank weapons stop tanks"), TEXT("Rifles and machine guns can no longer knock out a tank. A tank falls only to other tanks, to guns, to anti-tank launchers at short range, or to infantry assaulting it up close. Off: infantry fire wears tanks down from as far as it can reach."), TEXT("TheaterLandNoPierce"), false, TEXT("TheaterLandRulePierce") },
		// (Planes hit what they fly over, release 2: the land playtest's HITS-7, 22 December. A real rule (the rules'
		// sim.runs): the staff's fighters do the same harm, laid where they fly. On from the ship list (Release2Ship.cpp);
		// -TheaterLandNoRuns turns it off for a run.)
		{ TEXT("runs"), TEXT("Planes hit what they fly over"), TEXT("Fighters called in by either staff lay their strafing runs over the units they are after, and a unit they cannot reach in one pass waits for the next. Off: a run goes down the front of one unit, and others far to the side lose men to it as well."), TEXT("TheaterLandNoRuns"), false, TEXT("TheaterLandRuleRuns") },
		// (Tanks duel at long range, release 2: the land playtest's AI-10, "tanks duelled muzzle to muzzle", 22 December.
		// A REAL rule (the rules' sim.long, LAND.long), and only with Line of sight on. On or off from the ship list
		// (Release2Ship.cpp); -TheaterLandNoLongshot turns it off for a run.)
		{ TEXT("longshot"), TEXT("Tanks duel at long range"), TEXT("Tanks open fire on enemy tanks they can see from about 600 meters, close to about 330 and fight it out there; far shots do less. Against everything else they fight as before. Needs Line of sight. Off: tanks drive to within about 200 meters of each other before they fire."), TEXT("TheaterLandNoLongshot"), false, TEXT("TheaterLandRuleLongshot") },
		// (Line of sight, release 2: the land playtest's AI-5, AI-6, GROUND-1, GROUND-2 and GROUND-14, 15 December. A REAL
		// rule (the rules' sim.sight, LAND.los): it changes results. On from the ship list (Release2Ship.cpp);
		// -TheaterLandNoSight turns it off for a run.)
		{ TEXT("sight"), TEXT("Line of sight"), TEXT("Units fire only at enemies they can see: hedges, woods, houses and the rise of the ground hide what is behind them, and guns firing from far back hit half as hard where nobody on their side can see the target. Men behind a hedge bank or a wall are harder to hit through it, and a unit that goes quiet in a wood hides again. The battle may run a quarter longer, as an attack must find its enemy first. Off: every unit fires at any enemy in range, through anything, as before."), TEXT("TheaterLandNoSight"), false, TEXT("TheaterLandRuleSight") },
		// (Men who leave the field are seen leaving, release 2: Brian, 25 November 17:11Z, "some soldiers freeze and
		// then disapear". The drill's, looks only: a battle ends the same with it on or off (tests/land-exits). Off
		// until a Mac off/on line and the art director pass it; -TheaterLandRuleExits turns it on for a run.)
		{ TEXT("exits"), TEXT("Soldiers leave the field on foot"), TEXT("Men who run away keep running past the edge of the field, and the men of a unit that falls back are seen running to the rear until they are gone, instead of stopping where they stand and vanishing. Off: a unit that leaves the battle disappears where it is."), TEXT("TheaterLandNoExits"), false, TEXT("TheaterLandRuleExits") },
		// (Wounded you can see, release 2: the land fix of 15 December (ODDS-11's drawn half; Brian's rule 1, "every hit
		// shows on what it struck"). The drill's, looks only: with the stretcher bearers off, about three in four of the
		// men who fall lie wounded, at one rate for every army (the rules' own killed share, at its mean). Off: every
		// man who falls lies dead, as before; -TheaterLandNoFallen turns it off for a run.)
		{ TEXT("fallen"), TEXT("Wounded you can see"), TEXT("Of the soldiers who fall, about three in four lie wounded where they fell, alive, moving and calling for help, as the records have it, the same in every army. Off: every soldier who falls lies dead."), TEXT("TheaterLandNoFallen"), false, TEXT("TheaterLandRuleFallen") },
		// (Each man his own spacing and pace, release 2: Brian, 22 December 16:49Z, "i want each person to feel like their
		// own person and not unified group running with the same look and feel". The drill's, looks only: a battle ends the
		// same with it on or off (tests/land-ownpace). On by the ship list, his card of 22 December; -TheaterLandNoOwnPace turns it off for a run.)
		{ TEXT("ownpace"), TEXT("Each soldier at his own pace"), TEXT("Soldiers on the move keep uneven gaps, and each goes at a pace of his own, dropping back a few steps and catching up again. Off: a squad keeps even places and one pace."), TEXT("TheaterLandNoOwnPace"), false, TEXT("TheaterLandRuleOwnPace") },
		// (Machine gun and mortar teams at work, release 2: Brian, 25 November 14:15Z, machine gun and mortar teams "lay down
		// suppressing fire, such as the German MG 42 and the US machine gun". The drill's, looks only: where a team sets up,
		// how its crew works the gun (number two at the feed, the NCO with his glasses, bearers running ammunition), bursts
		// and spells, barrel changes, sweeping a sector, lifting as its own men close, and moving one gun at a time, and a
		// battle ends the same with it on or off (tests/land-teamwork). What the fire does to the enemy is not touched: that
		// part changes results and is the fight's own. Off until a Mac off/on line and the art director pass it;
		// -TheaterLandRuleTeamwork turns it on for a run. Name and line: the UI director's, 25 November 17:55Z.)
		{ TEXT("teamwork"), TEXT("Gun crews at work"), TEXT("How machine gun and mortar crews are drawn: siting the gun, feeding the belt, each man in his own time. Looks only: no result changes."), TEXT("TheaterLandNoTeamwork"), false, TEXT("TheaterLandRuleTeamwork") },
		// (release 2: Brian, 23 November 07:01Z, yes to half-tracks carrying armoured infantry; looks only, starting off
		// until the Mac holds 45 fps with it and the art director has passed it; -TheaterLandRuleMech turns it on for a run)
		{ TEXT("mech"), TEXT("Armored infantry"), TEXT("An armored unit's riflemen ride behind its tanks in their army's half-tracks or trucks, and get down to fight near the enemy. Off: the tanks go alone."), TEXT("TheaterLandNoMech"), false, TEXT("TheaterLandRuleMech") },
		// (Self-propelled guns and tank destroyers, release 2: Brian, 23 November 07:01Z, yes to "a tank destroyer and a
		// self-propelled gun for each major army"; looks only, a campaign battle's only, off until the Mac and the art
		// director pass them)
		{ TEXT("spg"), TEXT("Self-propelled guns"), TEXT("Some of an army's field guns are drawn as its self-propelled howitzers (the American M7, the British Sexton, the German Hummel, the Soviet SU-76), driving with the battery instead of towed. Campaign battles only. Off: every gun is towed."), TEXT("TheaterLandNoSpg"), false, TEXT("TheaterLandRuleSpg") },
		{ TEXT("td"), TEXT("Tank destroyers"), TEXT("One vehicle in some armored units is drawn as its army's tank destroyer or assault gun (the M10, the SU-85, the Semovente), fighting as its unit does. Campaign battles only. Off: the tanks alone."), TEXT("TheaterLandNoTd"), false, TEXT("TheaterLandRuleTd") },
		// (Armoured cars and AA vehicles, release 2: the same yes, item 3; looks only, a campaign battle's only, off until the
		// Mac and the art director pass them)
		{ TEXT("cars"), TEXT("Armored cars"), TEXT("Some units bring their army's armored cars (the German Sd.Kfz. 222, the American M8, the rest a generic car), out ahead on the flanks until the enemy is near, then back behind the unit. Campaign battles only. Off: none drawn."), TEXT("TheaterLandNoCars"), false, TEXT("TheaterLandRuleCars") },
		{ TEXT("aa"), TEXT("AA vehicles"), TEXT("Some units and batteries bring their army's anti-aircraft vehicles (the American M16, the German flak half-track, the rest a flak truck), kept behind them. Campaign battles only. Off: none drawn."), TEXT("TheaterLandNoAa"), false, TEXT("TheaterLandRuleAa") },
		{ TEXT("light"), TEXT("Jeeps and motorcycles"), TEXT("Units bring their army's jeeps, field cars and motorcycles (the Willys jeep, the Kubelwagen, the BMW with its sidecar and more), riding out ahead with the screen or parked behind, dispatch riders coming and going. Campaign battles only. Off: none drawn."), TEXT("TheaterLandNoLight"), false, TEXT("TheaterLandRuleLight") },
		{ TEXT("blast"), TEXT("Shell blasts"), TEXT("One shell can take out several men standing close to where it bursts; men lying down or in cover are hit less often. Off: each man falls to a shell of his own."), TEXT("TheaterLandNoBlast"), false, TEXT("TheaterLandRuleBlast") },
		// (Men in lorries, release 1.5: Brian, 23 November 14:10Z, "troops are stuck under the truck", and 15:50Z "yes" to the
		// ride and the hop out in 1.5 if it passes the pre-check and his Mac in time. The drill seats each lorried man on
		// her benches and has them get down one at a time (sim.trucks); the 3D seats a man dressed as each on her bench,
		// her tilt stowed, and walks him to the tailboard and down.
		// (release 1.5, 24 November: ON. The Mac held 62-64 fps while the men got down (Poznan, 88-145 s, 58-68 the whole
		// battle) on d40cc95d. The art director judges the close stills (-TheaterLandLorryPan) on the launch candidate;
		// should they fail, this row goes back to false. -TheaterLandNoTrucks turns it off for a run.)
		{ TEXT("trucks"), TEXT("Men in trucks"), TEXT("Motorized infantry ride on the benches in the back of their trucks, the canvas rolled away, and get down over the tailboard one at a time. Off: they ride out of sight under the canvas and all get down at once."), TEXT("TheaterLandNoTrucks"), true, TEXT("TheaterLandRuleTrucks") },
		{ TEXT("scars"), TEXT("Scarred ground"), TEXT("A field fought over before keeps the craters of those battles, weathered by the months since. Off: every field is fresh."), TEXT("TheaterLandNoScars"), false, TEXT("TheaterLandRuleScars") },
		// (release 1.5, Brian 23 Nov 06:35Z "yes 1 and 2 for 1.5": the campaign's weather word on the field, off until the art
		// director's stills and 45 fps pass it; -TheaterLandRuleWetMud turns it on for a run. The 3D's -TheaterLandWeatherWord=
		// stand-in is another flag.)
		{ TEXT("wet"), TEXT("Wet mud"), TEXT("The month's weather reaches the field: deep mud in the thaw in the east, snow in winter, rain under a closed sky. Off: the ground is dry and the sky fair, whatever the month."), TEXT("TheaterLandNoWetMud"), false, TEXT("TheaterLandRuleWetMud") },
		// (release 1.6, the air battles: Brian, 23 November 06:52Z, the campaign's air fights opened as 3D air battles. FLY IT
		// YOURSELF on the raid card of a bombing raid by day or a fight for the sky. Off until the playtester passes it (ruling
		// 217) and the Mac holds 45 fps, then this row flips to on in one line; -TheaterAirCampaignLive turns it on for a run.
		// The campaign reads it (AAirBattle::CampaignLiveOn); it is never sent to the land rules.)
		// (release 1.5, 24 November 03:42Z: ON. The playtester passed it on 4351110c, the Mac held 49-60 fps in flight (Part B on
		// 6c676061) and the art director passed every raid's stills on 8913978d. -TheaterAirNoCampaignLive turns it off for a run.)
		{ TEXT("flyLive"), TEXT("Fly raids yourself"), TEXT("On a bombing raid by day or a fight for the sky, FLY IT YOURSELF takes you into the battle in the air, where you give your groups their orders. Off: your crews fly every raid."), TEXT("TheaterAirNoCampaignLive"), true, TEXT("TheaterAirCampaignLive") },
		// (release 2, 25 December 2026; Brian, 24 December 2026 12:37Z: "making sure the gameplay during the battles is easy and
		// fun": the staff's proposal on a raid's card sends the bombers alone, 63 cards of 63 checked, and a raid flown so is
		// lost nearly always. The campaign's raid card reads it (CampaignHUD, above FLY THE RAID; the words and the figures are
		// the rules', campaign-bridge.ts raidEscortOf, tests/raid-escort-offer-r2); no battle does. Off here;
		// -TheaterAirSendEscort turns it on for a run, -TheaterAirNoSendEscort off.)
		{ TEXT("flySendEscort"), TEXT("Offer your fighters for a raid"), TEXT("Where a raid is planned without fighters that could go with it, its card says so above FLY THE RAID, with the chance and the bombers lost both ways. One press sends them all along. They leave their patrols at home for the rest of the month. Off: you add fighter groups yourself, one at a time, from those that could join."), TEXT("TheaterAirNoSendEscort"), false, TEXT("TheaterAirSendEscort") },
		// (release 2, the air battles over an army: Brian, 24 November 2026, "if a bomber group is bombing troops instead of a
		// factory or town and they get intercepted than i want that playable". FLY IT YOURSELF on the raid card of a raid on
		// troops: the 3D stands the army's column on its road under the planes (its tanks, lorries, guns and men), and every
		// bomb and strafing pass the rules count shows on the piece it struck. Off until the playtester and the Mac pass it,
		// then this row flips to on in one line; -TheaterAirRuleTroops turns it on for a run, -TheaterAirNoRuleTroops off.
		// The campaign reads it (AAirBattle::CampaignLiveOn(TEXT("ground"))); it is never sent to the land rules.)
		{ TEXT("flyTroops"), TEXT("Fly raids on troops yourself"), TEXT("On a raid on an army's column, FLY IT YOURSELF takes you into the battle in the air over its road, where you watch the bombs and strafing passes land on its tanks, trucks, guns and men and give your groups their orders. Off: your crews fly every raid on troops."), TEXT("TheaterAirNoRuleTroops"), false, TEXT("TheaterAirRuleTroops") },
		// (release 2, the night raids: Brian, 25 December 2026, "keep going" to the idea "Fly the night raid": "Today your
		// staff settles every night raid on paper. With this you'd fly it in 3D: searchlights sweeping, colored target flares
		// falling, bombers seen as black shapes against the burning city." FLY IT YOURSELF on the raid card of a raid by
		// night; the rules are told of it by TC.airKinds, src/battle/air/night.ts. Brian's pick that evening: "Let me fly night
		// raids", so release 2's list turns it on (Release2Ship.cpp); -TheaterAirNoRuleNight turns it off for a run.
		// The campaign reads it (AAirBattle::CampaignLiveOn(TEXT("night"))); it is never sent to the land rules.)
		{ TEXT("flyNight"), TEXT("Fly night raids yourself"), TEXT("On a bombing raid by night, FLY IT YOURSELF takes you into the dark over the city: searchlights sweep for your bombers, colored flares fall on the target, and you choose which flares to bomb on and when to corkscrew. Off: your crews fly every night raid."), TEXT("TheaterAirNoRuleNight"), false, TEXT("TheaterAirRuleNight") },
		// (release 2, strikes on ships: Brian, 24 November 2026, "i want every air battle playable". FLY IT YOURSELF on the raid
		// card of a strike on a fleet at sea, anywhere: until 26 December 2026 the 3D had the enemy's ships over Pearl Harbor's
		// and Midway's stages only, and the rules offered neither from the campaign. The open sea is AAirStage's "sea"
		// (AIR-SCENE.md item 215); a raid on a harbour only where there is a stage to moor its ships at. The rules are told of
		// it by TC.airKinds. The campaign reads it (AAirBattle::CampaignLiveOn(TEXT("fleet"))); it is never sent to the land rules.)
		{ TEXT("flyShips"), TEXT("Fly strikes on ships yourself"), TEXT("On a strike on enemy ships, at sea or in a harbor, FLY IT YOURSELF takes you over them: your dive bombers and torpedo planes go in through their guns, and every ship you see go down is gone from the enemy's fleet. Off: your crews fly every strike on ships."), TEXT("TheaterAirNoRuleShips"), false, TEXT("TheaterAirRuleShips") },
		// (Bomber nose art, release 2: the modeller's 200 paintings on the American bombers in the air battles, Brian, 25
		// November 2026 01:30Z, "american only". Looks only: nothing in the battle reads it. Off until the Mac holds 45 fps
		// with it and the art director has passed it, then this row flips to on in one line; -TheaterAirNoseArt turns it
		// on for a run, -TheaterAirNoNoseArt off. The air battle reads it (AAirBattle::DrawNoseArt); it is never sent to the
		// land rules.)
		{ TEXT("noseArt"), TEXT("Bomber nose art"), TEXT("American bombers in the air battles wear painted nose art, each crew's own picture and name. Off: every bomber's nose is bare."), TEXT("TheaterAirNoNoseArt"), false, TEXT("TheaterAirNoseArt") },
		// (Oil and fuel at the hit, release 2: Brian, 26 November 2026, more of a film's dramatic detail in the battles. On: a
		// strike that finds fuel, oil or coolant (the battle's own Hit, its Part) throws its spray from the hole, the effects
		// kit's air_hit.spurt, its look laid over the recipe as the air battle begins (battle-fx-air-spurt.json, on both of
		// the battle's kits); the windscreen's oil film and the cowling's smears join this row later. Looks only: nothing the
		// rules count reads it. Off until the Mac holds 45 fps with it and the art director has passed it, then this row flips
		// to on in one line; -TheaterAirOilFilm turns it on for a run, -TheaterAirNoOilFilm off. NOT a fly-it-yourself row:
		// its key begins "fly" only so that FLandLive::Start passes it over with the air battles' other switches. The air
		// battle reads it once a battle (AirBattle.cpp's AirRowsRead); it is never sent to the land rules.)
		{ TEXT("flyOilFilm"), TEXT("Oil and fuel at the hit"), TEXT("In the battle in the air, rounds that hole a fuel tank, an oil line or a radiator throw a spray of fuel, oil or glycol from the hole. Off: every strike on an aircraft looks the same."), TEXT("TheaterAirNoOilFilm"), false, TEXT("TheaterAirOilFilm") },
		// (Contrails, release 2: Brian, 26 November 2026, more of a film's dramatic detail in the battles. On: every aircraft
		// over the day's trail height (AirFeed's TrailHeight, by the place's weather zone and month) lays the effects kit's
		// contrails, air_vapour, near or far, its look laid over the recipe as the air battle begins (battle-fx-air-vapour.json,
		// on both of the battle's kits). Looks only: nothing the rules count reads it. Off until the Mac holds 45 fps with it
		// and the art director has passed it, then this row flips to on in one line; -TheaterAirVapour turns it on for a run,
		// -TheaterAirNoVapour off. NOT a fly-it-yourself row: its key begins "fly" only so that FLandLive::Start passes it
		// over. The air battle reads it once a battle (AirBattle.cpp's AirRowsRead); it is never sent to the land rules.)
		{ TEXT("flyVapour"), TEXT("Contrails"), TEXT("In the battle in the air, aircraft flying high enough on a cold day draw white vapor trails behind their engines, which hang in the sky and spread. Off: no vapor trails."), TEXT("TheaterAirNoVapour"), false, TEXT("TheaterAirVapour") },
		// (The aircraft's looks of 11 December 2026, release 2: Brian's raid of 10 December on his Play build. Each looks only:
		// nothing the rules count reads them. Their keys begin "fly" only so that FLandLive::Start passes them over; the air
		// battle reads each once a battle (AirBattle.cpp); none is ever sent to the land rules. Battle/AirLooks.h.)
		// - flyPropSoft (Brian: "the propellers wouldn't spin", four black discs bigger than the props): an airscrew close to
		//   a see-through grey blur with faint arcs behind its blades, in place of the near-black smear; and no modeller's
		//   blur disc is ever drawn solid, near or far, even where its blades cannot be turned.
		{ TEXT("flyPropSoft"), TEXT("Propellers a soft blur close to"), TEXT("In the battle in the air, a turning propeller seen close is a see-through gray blur with a faint arc behind each blade, and no propeller is ever drawn as a solid disc. Off: close to, the dark smear of Turning propellers."), TEXT("TheaterAirNoPropSoft"), false, TEXT("TheaterAirPropSoft") },
		// - flyNoseArtSkin (Brian: "The B-17s didn't have nose art"; the Mac's P48 close-ups showed a grey chequered panel):
		//   each painting painted into a fine mesh of its own on the bomber's own paint (her ink, M_MapSurface), not a
		//   picture handed to M_TallyMark. Needs the row noseArt on (it says whether bombers wear nose art at all).
		{ TEXT("flyNoseArtSkin"), TEXT("Nose art painted on the skin"), TEXT("With Bomber nose art on, each painting is painted into the bomber's own skin instead of a picture laid over it, so it shows on every computer. Off: the picture on its panel."), TEXT("TheaterAirNoNoseArtSkin"), false, TEXT("TheaterAirNoseArtSkin") },
		// - flyHitSkin (Brian: "None of the planes also showed bullet holes or damage when they got hit"): each strike's hole,
		//   torn bare metal and soot laid as a small mesh on the aircraft's own paint (needs no M_HitMark), on her far shape
		//   as well as her near one; a struck aircraft within 400 m stays on her own mesh so they show.
		{ TEXT("flyHitSkin"), TEXT("Bullet holes on every aircraft near you"), TEXT("In the battle in the air, every hit an aircraft takes leaves its holes, torn metal and soot on its skin, on every aircraft within 400 m of the eye. Off: the holes are drawn only on the closest aircraft, and only where the decal ink was built."), TEXT("TheaterAirNoHitSkin"), false, TEXT("TheaterAirHitSkin") },
		// - flyMarkFit (Brian: "the round logo on the british plane was bigger than the wing"): each national mark laid on
		//   the curve of the skin under it (AirLooks::Drape) instead of a flat disc standing off a cambered wing, whose
		//   front edge stood up to 6.5 cm off a Spitfire's wing and 18.5 cm off a Lancaster's, showing past it from behind.
		{ TEXT("flyMarkFit"), TEXT("Wing marks lie on the skin"), TEXT("Every aircraft's national marks follow the curve of its wings and tail instead of standing flat over them, so none shows past a leading edge. Off: flat marks as before."), TEXT("TheaterAirNoMarkFit"), false, TEXT("TheaterAirMarkFit") },
		// (Close airscrews as film shows them, 15 December 2026, release 2 pass 2 item 3: Brian's "close airscrews look
		// frozen", a near B-17 with an engine out whose only blades seen were the stopped engine's, sharp and black, the
		// running engines' soft discs lost against the bright overcast. Looks only: nothing the rules count reads it. Its key
		// begins "fly" only so that FLandLive::Start passes it over; the air battle reads it once a battle
		// (AAirBattle::PropFilmOn); it is never sent to the land rules. Battle/AirLooks.h's flyPropFilm.)
		// - flyPropFilm: each near airscrew a see-through veil as dark as its blades cover the ring, through film's contrast
		//   (never over 0.36), three soft sweeps turning in it at the scene's slow turn, its tips' paint a ring, no edge
		//   anywhere; a stopped, feathered engine's blades still and sharp, their tips in their paint.
		{ TEXT("flyPropFilm"), TEXT("Close propellers as film shows them"), TEXT("In the battle in the air, a turning propeller seen close is a see-through veil with soft sweeps turning in it and a ring where its painted tips run, as wartime film shows them, never dark and never a sharp blade; only a stopped engine's feathered blades stand still, with their painted tips. Off: close to, the propellers as Propellers a soft blur close to draws them."), TEXT("TheaterAirNoPropFilm"), false, TEXT("TheaterAirPropFilm") },
		// (Running airscrews seen over bright cloud, 15 December 2026, pass 3: the Mac's stills of that day, the film veil not
		// seen at all over a white cloud deck at strength 1.0 or 1.4, so a near B-17 over cloud looked as if her engines
		// were stopped. Looks only: nothing the rules count reads it. Its key begins "fly" only so that FLandLive::Start
		// passes it over; the air battle reads it once a battle (AAirBattle::PropCloudOn); it is never sent to the land
		// rules. Battle/AirLooks.h's flyPropOverCloud.)
		// - flyPropOverCloud: the near film disc (flyPropFilm) and the far faint disc (flyPropBlur) each take a larger share
		//   of the light behind them, in the blades' own dark grey, eased so it never passes 0.55: a bright deck sits on the
		//   tone curve's shoulder, where the film veil's small share moved the screen a level or two.
		{ TEXT("flyPropOverCloud"), TEXT("Running propellers seen over bright cloud"), TEXT("In the battle in the air, a turning propeller takes a share of the light behind it, so that over a bright white cloud deck its disc, its soft sweeps and its tips' ring are seen as on wartime film, and an aircraft whose engines run never looks as if they had stopped; over blue sky it is a gray veil and over the sea as faint as before, never a dark plate. Off: the propellers as Close propellers as film shows them and Far propellers a faint blur draw them."), TEXT("TheaterAirNoPropOverCloud"), false, TEXT("TheaterAirPropOverCloud") },
		// (The aircraft's paint shaded and worn, 15 December 2026, release 2. Brian: "use blender of whatever you need to
		// help improving the graphics to make it look even more realistic". Looks only: nothing the rules count reads
		// them. Their keys begin "fly" only so that FLandLive::Start passes them over; the air battle reads each once a
		// battle (AirRowsRead); neither is ever sent to the land rules. Battle/AirLooks.h's flyPlaneShade and flyPlaneWorn.)
		// - flyPlaneShade: each point's paint darkened by its file's own "shade", the shadow in the aircraft's corners
		//   worked out in Blender (Tools/plane_shade.py: how much of the sky each point sees, 48 rays a point).
		{ TEXT("flyPlaneShade"), TEXT("Shadow in the aircraft's corners"), TEXT("In the battle in the air, every aircraft is darker where its skin is tucked away from the sky's light: where a wing meets the body, round the engines, in the cockpit and under the tail. Off: flat paint, lit by the sun alone."), TEXT("TheaterAirNoPlaneShade"), false, TEXT("TheaterAirPlaneShade") },
		// - flyPlaneWorn: the aircraft on their own meshes in M_MapSurface's worn paint (a second ink, PlaneWornInk): soft
		//   patches about a tenth darker and paler than the paint, fixed on the aircraft, and bare metal in small specks
		//   where its file says the paint is worn. The far copies keep the plain ink.
		{ TEXT("flyPlaneWorn"), TEXT("Worn paint on aircraft"), TEXT("In the battle in the air, the aircraft near you wear paint that has seen service: soft patches a little darker and paler than the paint, and bare metal showing in small specks along leading edges and walkways. Off: every aircraft one even color a paint."), TEXT("TheaterAirNoPlaneWorn"), false, TEXT("TheaterAirPlaneWorn") },
		// (The finer bombers and attack aircraft, 15 December 2026, release 2, AIR-SCENE.md item 100: Brian, "use blender of
		// whatever you need to help improving the graphics to make it look even more realistic". The modeller's newer
		// He 111, Ju 87 Stuka, Il-2 Sturmovik and plain twin-engined bomber (Content/Models/He111Fine.json, StukaFine.json,
		// SturmovikFine.json, BomberFine.json; and since 22 December the Lancaster, LancasterFine.json, item 107, and the Dauntless, the Kate and the Val,
		// DauntlessFine.json, KateFine.json, ValFine.json, item 117; brought in and mended by Tools/planes_fine.py) drawn in place of today's eight,
		// as the finer B-17 is (row b17Fine): in the air battles, every nation's stand-in bomber among them, and in the land
		// battle's air strikes (their far forms). Looks only: nothing the rules count reads it. Its key begins "fly" so that
		// FLandLive::Start passes it over; the air battle reads it once as it starts (AAirBattle::PlanesFineRead), at most
		// -TheaterAirPlanesFineNear=N (8) of their close-up shapes made a battle; never sent to the land rules.)
		{ TEXT("flyPlanesFine"), TEXT("Finer bombers and attack aircraft"), TEXT("The He 111, the Stuka, the Sturmovik, the Lancaster, the Dauntless, the Kate, the Val and the plain twin-engined bomber that stands in for a country's own are drawn from the modeler's newer, finer models: their panel lines, rivets, cockpits and engines close to, in their own paint, in the air battles and in the land battle's air strikes. Off: today's simpler eight."), TEXT("TheaterAirNoPlanesFine"), false, TEXT("TheaterAirPlanesFine") },
		// (The aircraft's own finish and the sky's light on them, 15 December 2026, release 2 pass 3: AIR-SCENE.md items 101
		// and 102, Battle/AirSheen.h. Looks only: nothing the rules count reads them. Their keys begin "fly" only so that
		// FLandLive::Start passes them over; the air battle reads each once a battle; none is ever sent to the land rules.)
		// - flyB17Sheen: the finer B-17's paint its own finish a point on M_AirPaint (pass 2's design, ported): a cool satin
		//   sheen on her wing tops and back, glinting glass, metal on her true fittings alone; never sand at a low sun.
		{ TEXT("flyB17Sheen"), TEXT("B-17 paint sheen"), TEXT("In the battle in the air, the finer B-17's paint has the faint satin sheen of real service paint on her wing tops and back, her glass glints and her bare fittings shine like metal; with a low sun ahead she keeps her flat paint. Off: her paint flat all over."), TEXT("TheaterAirNoB17Sheen"), false, TEXT("TheaterAirB17Sheen") },
		// - flyMustangMetal: the Mustang drawn from her bare metal file (MustangBare.json), polished aluminium that mirrors
		//   the sky, her black bands and anti-glare paint satin, from the month her natural metal scheme stands.
		{ TEXT("flyMustangMetal"), TEXT("Silver Mustang"), TEXT("In the battle in the air, the Mustang flies in bare polished aluminum that mirrors the sky and the cloud below, with her black bands and anti-glare panel in paint. Off: every Mustang as before."), TEXT("TheaterAirNoMustangMetal"), false, TEXT("TheaterAirMustangMetal") },
		// - flySkyFill: every aircraft lit on its shaded side by the sky above and the deck, sea or ground below (the
		//   light thrown up from below moved into it, so a belly is lit as before and a side now too).
		{ TEXT("flySkyFill"), TEXT("Light from the sky and the cloud below on aircraft"), TEXT("In the battle in the air, the side of an aircraft turned from the sun is lit by the blue sky above it and the bright cloud, sea or ground below it, as it is in wartime photographs, so its paint still shows. Off: the side turned from the sun nearly black."), TEXT("TheaterAirNoSkyFill"), false, TEXT("TheaterAirSkyFill") },
		// (Release 2, pass 3 of 15 December 2026, branch air3/shipflak: Brian, "when the torpedo or dive bombers are going after
		// a ship have tons of anti aircraft gun flak like real like". Looks only: the ships' gunnery (Battle/ShipGuns) has its
		// own dice and never decides a loss. Read once as a battle opens (AAirBattle's ShipFlakRead) into
		// AirShow::Show::SetShipFlak and the kits' battle-fx-air-shipflak.json; its key begins "fly" so it is never sent to the
		// land rules. Off here; Release2Ship.cpp ships it on; -TheaterAirShipFlak on for a run, -TheaterAirNoShipFlak off.)
		{ TEXT("flyShipFlak"), TEXT("Ships throw up a wall of anti-aircraft fire"), TEXT("In the battle in the air, while dive bombers and torpedo planes are on their runs at the ships, every ship's guns fire as her guns really could: black bursts fill the sky along the attackers' path and hang there, streams of tracer from several ships meet on each attacker, shells throw up a wall of water ahead of the low torpedo planes, and spent rounds pock the sea about the ships. The ships with the most attackers on them and the nearest show the most. Far ships' gun tracers are small burning sparks, and their guns flash as they fire. Most rounds miss; who falls is still the battle's. Off: a few bursts a second, and big pale far tracers."), TEXT("TheaterAirNoShipFlak"), false, TEXT("TheaterAirShipFlak") },
		// (25 December 2026, release 2: the owner, "how about the machine gun fire from the ships". Looks only: battle-fx-ship-guns.json on
		// both kits and the muzzles out of AAirStage::LightGunAt; needs flyGroundFire. Off here and in Release2Ship.cpp until the owner
		// has picked it; -TheaterAirShipGuns on for a run, -TheaterAirNoShipGuns off.)
		{ TEXT("flyShipGuns"), TEXT("Ships' machine guns up close"), TEXT("In the battle in the air, a ship's fire at aircraft comes out of the guns you see on her, with a flash of burning gas, gun smoke that drifts along the deck and brass that falls beside the gun. Off: flat orange flashes in two even rows along the deck."), TEXT("TheaterAirNoShipGuns"), false, TEXT("TheaterAirShipGuns") },
		// (and those guns turn: Battle/ShipGunMounts, AAirStage::SetGunsTurn; needs flyShipGuns and flyFineShips. Off here and in
		// Release2Ship.cpp until the owner has picked it; -TheaterAirShipGunsTurn on for a run, -TheaterAirNoShipGunsTurn off.)
		{ TEXT("flyShipGunsTurn"), TEXT("Ships' machine guns follow the planes"), TEXT("In the battle in the air, the light guns of the ships near you swing round and lift after the plane they fire at, and hold their fire until the barrels are on it. Needs the two switches Ships' machine guns up close and the finer ships. Off: the guns stand still while they fire."), TEXT("TheaterAirNoShipGunsTurn"), false, TEXT("TheaterAirShipGunsTurn") },
		// (and the bigger guns: Battle/ShipSideGuns, AAirStage::SetSideGuns; needs flyShipGunsTurn. The owner, 26 December 2026: "make
		// sure all cannons can move around and shoot in a realistic range of motion". Off here; Release2Ship.cpp ships it on;
		// -TheaterAirShipSideGuns on for a run, -TheaterAirNoShipSideGuns off.)
		{ TEXT("flyShipSideGuns"), TEXT("Ships' cannons follow the planes"), TEXT("In the battle in the air, the cannons along a ship's sides swing round and lift after the plane they fire at, as far as the real ones could, and destroyers point their main guns at it. A cannon that can't point there holds its fire. Needs the switch Ships' machine guns follow the planes. Off: those cannons stand still, and their shots flash from the deck."), TEXT("TheaterAirNoShipSideGuns"), false, TEXT("TheaterAirShipSideGuns") },
		// (and one that is hit is out: Battle/ShipGunReach, AAirStage::SetGunsOut; needs flyShipGuns and flyFineShips. The owner, 26
		// December 2026: "if a gun is hit it is then out of commission and cant keep shooting". Off here; Release2Ship.cpp ships it
		// on; -TheaterAirShipGunsOut on for a run, -TheaterAirNoShipGunsOut off.)
		{ TEXT("flyShipGunsOut"), TEXT("Ships' guns that are hit stay silent"), TEXT("In the battle in the air, a gun on a ship that a bomb or a shell strikes, or bursts beside, never fires again: it stands knocked aside with its barrels down. Needs the two switches Ships' machine guns up close and the finer ships. Off: every gun fires on until the ship goes down."), TEXT("TheaterAirNoShipGunsOut"), false, TEXT("TheaterAirShipGunsOut") },
		// (the sea against the ships: Battle/AirHullSea, AAirStage::SetHullSea; needs the wakes and the rocking, which are on. The
		// owner, 25 December 2026, of ships at sea: "Make the waves dynamic hitting the hull", "So it just isn't gliding"; the sea
		// battles' row is hullsea. Off here; Release2Ship.cpp ships it on; -TheaterAirHullSea on for a run, -TheaterAirNoHullSea off.)
		{ TEXT("flyHullSea"), TEXT("Waves strike the ships' sides"), TEXT("In the battle in the air, the ships at sea near you ride the waves, and water climbs their sides, runs off and leaves foam beside them, as in the sea battles. Torn white water closes over a ship that goes down. Off: the ships only sway a little, and the water meets their sides in a straight line."), TEXT("TheaterAirNoHullSea"), false, TEXT("TheaterAirHullSea") },
		// (Crew radio chatter, 15 December 2026, release 2, branch radio/director: the crews' intercom and radio, recorded
		// by Tools/crew_radio for eight nations' crews (Content/Data/Radio/crew-radio.json, Sounds/Radio). Sound only: nothing
		// the rules count, nor anything drawn, reads it. Its key begins "fly" only so that FLandLive::Start passes it over;
		// the air battle reads it once a battle (AAirBattle's RadioRead); it is never sent to the land rules.
		// Battle/AirRadio.h's director, Tools/air_show/air_radio_test.cpp.)
		// - flyCrewRadio: the crew of the aircraft the eye is with (the one clicked, else the one the close view rides,
		//   else the nearest within 150 m) is heard one man at a time: the gunners calling fighters by the clock, the bomb
		//   run's calls from two minutes out to the rally, hits and dead engines, a friend going down and her chutes
		//   counted; a fighter flight's calls in the fight. Full within 60 m, nothing past 250 m (mix.json air.radio).
		{ TEXT("flyCrewRadio"), TEXT("Crew radio chatter"), TEXT("In the battle in the air, the aircraft you are close to, the one you clicked or ride, is heard on its crew's intercom and radio, one man at a time: gunners calling fighters by the clock, the bomb run from two minutes out to bombs away and the turn for home, hits and dead engines, a bomber of the box going down and her chutes counted, and a fighter flight's calls in the fight. Off: no crew is heard, as before."), TEXT("TheaterAirNoCrewRadio"), false, TEXT("TheaterAirCrewRadio") },
		// (Release 2, 22 December 2026: Brian, with a wartime photograph of a B-17 letting go a stick of ten finned bombs,
		// "make the bombs look realistic". Looks only: Battle/AirBombs.h's shapes, read once as a battle opens
		// (AAirBattle's AirRowsRead); its key begins "fly" so it is never sent to the land rules. Off here; Release2Ship.cpp
		// ships it on; -TheaterAirBombLook on for a run, -TheaterAirNoBombLook off.)
		{ TEXT("flyBombLook"), TEXT("Bombs as the real ones were"), TEXT("In the battle in the air, every bomb and torpedo is the real one its aircraft carried, to its true size and in its own paint: the American olive drab bomb with its box fins and yellow bands, the British dark green one with its drum tail, the German, Japanese, Soviet and Italian ones, and each navy's torpedo. Each leaves level as the aircraft flies, rocks a little as the air takes its fins, steadies, and noses over as it falls. Off: every bomb a plain gray bar."), TEXT("TheaterAirNoBombLook"), false, TEXT("TheaterAirBombLook") },
		// (Release 2 pass 4, 22 December 2026, AIR-SCENE.md item 112: Brian's Mac of 16 December, the finer B-17's nose a solid
		// blue cone with her whole crew modelled behind it. Looks only: Battle/AirGlass.h, read once as a battle opens
		// (AAirBattle's AirRowsRead); its key begins "fly" so it is never sent to the land rules. Off here and in
		// Release2Ship.cpp until its Mac pictures are seen; -TheaterAirGlass on for a run, -TheaterAirNoGlass off.)
		{ TEXT("flyGlass"), TEXT("See-through glass: the crews in their aircraft"), TEXT("In the battle in the air, the glass of an aircraft near you is clear: you see the bombardier in the nose, the pilots at their windows, the gunners in their turrets and a fighter pilot's head in his canopy, with the sky and the sun caught in the panes. Off: glass painted solid blue."), TEXT("TheaterAirNoGlass"), false, TEXT("TheaterAirGlass") },
		// (Fighters press their attacks, release 2, pass 4 of 22 December 2026: Brian, 11 December, "the fighters fly around
		// aimlessly". The battle turns a raid for home on the spot as it bombs, and the fighters in a fight flew about its
		// empty place, up to 13 km from the bombers drawn (AirShow::Show::SetPressOn). Looks only: who is lost and when stay
		// the battle's. Off here; Release2Ship.cpp ships it on; -TheaterAirPressOn turns it on for a run, -TheaterAirNoPressOn
		// off. The air battle reads it once as a battle opens; its key begins "fly" so it is never sent to the land rules.)
		{ TEXT("flyPressOn"), TEXT("Fighters press their attacks"), TEXT("In the battle in the air, fighters stay in their fight. As the bombers turn for home after their bombs, the fighters attacking them and those guarding them turn with them: pass, break, back to a perch and in again. Who is lost is still the battle's. Off: many fly about a place kilometers from the bombers until the fight is over."), TEXT("TheaterAirNoPressOn"), false, TEXT("TheaterAirPressOn") },
		// (An engine dies where you can see it, release 2, 23 December 2026, AIR-SCENE.md item 122: Brian, "i want it to feel
		// like a movie and realistic with engines being show out an bombers being slowed". At his pace a bomber was 15 seconds
		// losing one length on her box and her airscrew stopped between two frames (AirShow::Show::SetEngineOut). Looks only:
		// who loses an engine and when stay the battle's. Off here; Release2Ship.cpp ships it on; -TheaterAirEngineOut turns
		// it on for a run, -TheaterAirNoEngineOut off. The air battle reads it once as a battle opens; its key begins "fly"
		// so it is never sent to the land rules.)
		{ TEXT("flyEngineOut"), TEXT("An engine dies where you can see it"), TEXT("In the battle in the air, when a bomber loses an engine her wing drops toward it and her pilot fights it level, she loses way at once and slides back a length before she drifts on behind her formation, and the dead engine's propeller winds down to a stop. Who is hit and when is still the battle's. Off: she drifts back slowly and the propeller stops in an instant."), TEXT("TheaterAirNoEngineOut"), false, TEXT("TheaterAirEngineOut") },
		// (Ships are struck as the bombs land, release 2, 24 December 2026, AIR-SCENE.md item 148: over every fleet played, a
		// ship blew up 13 to 90 seconds before a dive bomber had let a bomb go, and the bombs fell round others
		// (AirShow::Show::SetShipStruck). Looks only: which ships are hit and how they end stay the battle's. Off here;
		// Release2Ship.cpp ships it on; -TheaterAirShipStruck turns it on for a run, -TheaterAirNoShipStruck off. The air
		// battle reads it once as a battle opens; its key begins "fly" so it is never sent to the land rules.)
		{ TEXT("flyShipStruck"), TEXT("Ships are struck as the bombs land"), TEXT("In the battle in the air, dive bombers go down on the ships they hit, and a ship is struck in the moment the bomb reaches her. Bombs that miss throw up columns of water beside her. Which ships are hit is still the battle's. Off: ships are hit a fixed time after the attack is called, often before a bomb has been dropped."), TEXT("TheaterAirNoShipStruck"), false, TEXT("TheaterAirShipStruck") },
		// (The attacks on ships, filmed, release 2: Brian, 24 December 2026 12:37Z, "realistic like I'm watching a World War II
		// movie"; the Mac's pictures of Midway that day: the torpedo planes and the dive bombers never on the screen. AIR-SCENE.md
		// item 149: AirBattleShipFilm.cpp, AirShipFilm. It needs flyShipStruck.)
		{ TEXT("flyShipFilm"), TEXT("The attacks on ships, filmed"), TEXT("In the battle in the air, when your bombers or the enemy's go for ships, the camera goes in low behind a torpedo plane until her ship is struck, and later down behind a dive bomber, then to the sea beside the ship as the bomb lands. Torpedoes leave white tracks on the sea. Picking a group, a drag or a zoom gives you the camera back. Off: the camera stays with the formations."), TEXT("TheaterAirNoShipFilm"), false, TEXT("TheaterAirShipFilm") },
		// (Aircraft that look flown, release 2, 23 December 2026, AIR-SCENE.md item 124: Brian, "remember i want it to be gritty
		// and dark not pristine unless they are hit". On his Mac the new B-17 flew dark and streaked and the silver P-51
		// beside her chalk white: every other aircraft's stains lie in her file at a fiftieth of where they show. Battle/
		// AirGrit.h works the dirt out from each file's own lists and the miniatures lay it on her paint; no model file is
		// changed and nothing costs a frame (colours only, worked out once a shape). Looks only. Off here and in
		// Release2Ship.cpp until Brian's yes and the Mac's eye; -TheaterAirPlaneGrit turns it on for a run, -TheaterAirNoPlaneGrit off; the development word
		// -TheaterAirPlaneGritLook=soot,film,lines,tone,marks sets how strongly each part is laid. The air battle reads it
		// once as a battle opens; its key begins "fly" so it is never sent to the land rules.)
		{ TEXT("flyPlaneGrit"), TEXT("Aircraft that look flown"), TEXT("In the battle in the air, every aircraft carries the dirt of a season's flying: exhaust and gun smoke streaked back along her skin, oil under her belly, grime in her seams, her panels a little apart in tone, and her markings dirtied with her. Off: every aircraft in clean paint, as new from the works."), TEXT("TheaterAirNoPlaneGrit"), false, TEXT("TheaterAirPlaneGrit") },
		// (Guns and turrets follow their fire, release 2, pass 4 of 22 December 2026, AIR-SCENE.md item 115: the turrets and hand
		// guns drawn never moved, so a top turret fired aft with its barrels ahead. Looks only. Off here and in Release2Ship.cpp
		// until its Mac pictures; -TheaterAirGunsTurn turns it on for a run, -TheaterAirNoGunsTurn off; it needs flyGunTrue. The
		// air battle reads it once as a battle opens; its key begins "fly" so it is never sent to the land rules.)
		{ TEXT("flyGunsTurn"), TEXT("Guns and turrets follow their fire"), TEXT("In the battle in the air, a bomber's turrets and hand guns near you turn to the fighter each gunner is firing at, no faster than a man or a turret can, and go back to rest after. Needs \"Gunners' fire true to their guns\". Off: they stay as modeled, whichever way their fire goes."), TEXT("TheaterAirNoGunsTurn"), false, TEXT("TheaterAirGunsTurn") },
		// (The new B-17, release 2, 22 December 2026, AIR-SCENE.md item 120: Brian, "can you redo the b-17 bombers to see what it
		// would look like in opus 5.6 now? the graphics look a lot better", and "keep going". Looks only: the B-17 built and painted
		// anew (tools/b17-next, Content/Models/Hull), close to on meshes of her own that wear painted sheets (Battle/AirHull,
		// M_AirHull). Off here and in Release2Ship.cpp until Brian's Mac has timed it and he has seen it there;
		// -TheaterAirB17New turns it on for a run, -TheaterAirNoB17New off; it needs b17Fine, whose place she takes. The air
		// battle reads it once as a battle opens (AAirBattle::B17NewRead); its key begins "fly" so it is never sent to the land rules.)
		{ TEXT("flyB17New"), TEXT("New B-17: painted skin and clear glass"), TEXT("In the battle in the air, the B-17s are the ones built anew in December: every panel, rivet, stain and chip painted on her olive drab skin, clear glass, and her crew at their guns behind it. Needs \"Finer B-17\". Off: the finer B-17 of November."), TEXT("TheaterAirNoB17New"), false, TEXT("TheaterAirB17New") },
		// (Wings and tails that tear off, release 2, 23 December 2026, AIR-SCENE.md item 123: Brian, "remember i want it to feel
		// like a movie and realistic with engines being show out an bombers being slowed". Looks only: a B-17 the flight core takes
		// a wing or the tail off is drawn without it, and it falls beside her in its own paint; a dead engine is burnt, soot and oil
		// back over the wing. Off here and in Release2Ship.cpp until its Mac pictures and Brian's own yes; -TheaterAirTornOff turns it
		// on for a run, -TheaterAirNoTornOff off; it needs flyB17New. The air battle reads it once as a battle opens
		// (AAirBattle::B17NewRead); its key begins "fly" so it is never sent to the land rules.)
		{ TEXT("flyTornOff"), TEXT("B-17 wings and tails that tear off"), TEXT("In the battle in the air, a new B-17 that loses a wing or her tail really loses it: ragged metal, broken ribs and hanging cables where it was, and the wing itself tumbling down beside her in its own paint. An engine shot out is scorched, with soot and oil streaked back over the wing. Needs \"New B-17\". Off: she falls whole."), TEXT("TheaterAirNoTornOff"), false, TEXT("TheaterAirTornOff") },
		// (Every other aircraft painted as the new B-17 is, Brian 23 December 2026: "make sure all the planes have the same level
		// of detail and glass cockpits". Off until he says yes to it for his game; -TheaterAirPlaneSkins turns it on for a run,
		// -TheaterAirNoPlaneSkins off. The air battle reads it once as a battle opens (AAirBattle::PlaneSkinsRead); its key begins
		// "fly" so it is never sent to the land rules.)
		{ TEXT("flyPlaneSkins"), TEXT("Painted aircraft"), TEXT("In the battle in the air, every aircraft close to you is painted as finely as the new B-17: its own camouflage, panel lines and rivets, chipped and faded paint, soot behind the exhausts, and clear glass over the crew. Each battle takes a little longer to open. Off: each point of an aircraft wears one plain color."), TEXT("TheaterAirNoPlaneSkins"), false, TEXT("TheaterAirPlaneSkins") },
		// (And past 300 m too, Brian 25 December 2026: "find ways to make the graphics in the game better but also removing waste".
		// Looks only. Off here and in Release2Ship.cpp until he has seen it; -TheaterAirFarPaint turns it on for a run,
		// -TheaterAirNoFarPaint off. The air battle reads it once as a battle opens (AAirBattle::FarPaintRead); its key begins "fly"
		// so it is never sent to the land rules.)
		{ TEXT("flyFarPaint"), TEXT("Paint on distant aircraft"), TEXT("In the battle in the air, an aircraft keeps its painted camouflage, stars and wear as it draws away, where it turned plain at 300 meters. Needs \"Painted aircraft\" or \"New B-17\". Off: far aircraft are in plain colors."), TEXT("TheaterAirNoFarPaint"), false, TEXT("TheaterAirFarPaint") },
		// (Earned colours, Brian 25 November 03:27Z: "unique colorings or markings like the tuskegee airmen". Off until the
		// art director has scored the Mac's stills (the historian checked the palette twice); -TheaterAirUnitColours turns it
		// on for a run, -TheaterAirNoUnitColours off. The air battle reads it (Battle/AirBattleUnitColours.cpp); never sent to the
		// land rules.)
		{ TEXT("unitColours"), TEXT("Earned colors"), TEXT("Air groups that have flown hard wear colors of their own: first the spinner, then a band round the nose, then the tail. Off: every aircraft wears its plain paint."), TEXT("TheaterAirNoUnitColours"), false, TEXT("TheaterAirUnitColours") },
		// (The finer B-17, release 2: Brian, 25 November 2026, "why don't we have the new b-17 models in the game?" and "it is
		// still the old one". The modeller's newer B-17 of 22 November (Content/Models/B17Fine.json: 142,896 triangles close
		// up, 20,514 far, her own engines, nose-art panel and kill tally) drawn in the air battles in place of the older
		// one (B17.json, 23,386 and 7,122). Looks only: nothing the rules count reads it. Off until the Mac has timed it (the
		// Bremen raid's 12 B-17s, AIR-SCENE.md item 60; a 50-bomber raid's cost is arithmetic) and the art director has passed it, then this row flips to on in one line;
		// -TheaterAirB17Fine turns it on for a run, -TheaterAirNoB17Fine off. The air battle reads it once as it starts
		// (AAirBattle::B17FineRead); the campaign map keeps the older one; it is never sent to the land rules.)
		// (The raids' slower pace, AIR-SCENE.md item 84: Brian, 27 November 2026 01:19:44Z, "the bombers look like they are
		// going to fast past the clouds", and 01:19:53Z, "lets try making the 1/2 speed the normal speed of their flight";
		// 26 November 04:15:36Z, "i still think it runs better at 1/2 speed visually". The x1 he sees runs what x1/2 runs
		// today (half of real time); x1/2, x2 and x4 scale from it; the run-up's x10 stays; the buttons' words stay. Looks
		// only: the same battle seconds are flown and nothing counted reads it. Off until Brian has flown a raid with it,
		// then this row flips to on in one line; -TheaterAirRealPace turns it on for a run, -TheaterAirNoRealPace off. The
		// air battle reads it once as it starts (AAirBattle::RealPaceRead); a picture run, the timing eye and a run of
		// fixed steps keep x1 at real time; it is never sent to the land rules.)
		{ TEXT("airRealPace"), TEXT("Raids fly at the slower, real pace"), TEXT("In the air battles x1 runs at half of real time, the pace x1/2 ran, so the bombers drift past the clouds as in the wartime films; x1/2, x2 and x4 scale from it (x2 is real time), the run-up's x10 stays. The same battle, slower to watch. Off: x1 is real time."), TEXT("TheaterAirNoRealPace"), false, TEXT("TheaterAirRealPace") },
		{ TEXT("b17Fine"), TEXT("Finer B-17"), TEXT("The B-17s in the air battles are drawn as the newer, finer model: her riveted skin, her own engines, nose-art panel and kill tally. Slower to draw. Off: the older B-17."), TEXT("TheaterAirNoB17Fine"), false, TEXT("TheaterAirB17Fine") },
		// (Turning airscrews, release 2: Brian, 26 November 2026 04:00Z, "the b-17 propellers didnt look like they were
		// spinning". Past 300 m from the eye, the whole of the Overview, every aircraft was drawn from its far shape, which
		// kept its blades standing still and drew the newer models' own blur disc solid. On: no still blades at any distance,
		// each airscrew an even haze on the copies (M_ScrewHaze, Tools/build_content.py) and a stronger smear close to; a dead
		// engine feathered still shows its blades. Looks only: nothing the rules count reads it. Off until the Mac has
		// timed it and the art director has passed it (AIR-SCENE.md item 62), then this row flips to on in one line;
		// -TheaterAirPropSpin turns it on for a run, -TheaterAirNoPropSpin off. NOT a fly-it-yourself row: its key begins
		// "fly" only so that FLandLive::Start passes it over with the air battles' other switches. The air battle reads it
		// once a battle (AAirBattle::PropSpinOn); it is never sent to the land rules.)
		{ TEXT("flyPropSpin"), TEXT("Turning propellers"), TEXT("Every aircraft's propellers are drawn turning at every distance: a soft haze far off, a blurred sweep close to; an engine stopped with its blades feathered shows them standing still. Off: past 300 m the blades stand still."), TEXT("TheaterAirNoPropSpin"), false, TEXT("TheaterAirPropSpin") },
		// (Bomb bay doors shut once the bay is clear, release 2: Brian, 27 November 2026 01:18:42Z, "how about opening bomb
		// bay doors and dropping bombs?", 01:18:50Z "the lead plane should always be the one to drop first", 01:18:58Z
		// "then they close the bomb bay doors". A bomber's doors stay open a moment after her last bomb, while her
		// bombardier sees the bay clear, and then shut as she turns away with her box, as the 8th Air Force's bombardiers
		// did (AirShow::Show::SetBombRun); the doors opening together on the run and the lead's stick first, or his
		// deputy's when he is down, were there before and stay either way. Looks only: nothing the rules count reads it.
		// Off until the Mac and the art director pass it, then this row flips to on in one line; -TheaterAirBombRun turns
		// it on for a run, -TheaterAirNoBombRun off. The air battle reads it once as a battle opens; it is never sent to
		// the land rules.)
		{ TEXT("flyBombRun"), TEXT("Bomb bay doors shut once the bay is clear"), TEXT("In the battle in the air, the bomber at the head of each box drops first, the deputy in his place if the lead has been shot down, and each bomber keeps her bomb bay doors open for a moment after her last bomb, while her bombardier sees that all have gone, and then closes them as she turns for home. Off: her doors start to close as her last bomb leaves, and with the lead shot down the next by number drops first, wherever she is, as before."), TEXT("TheaterAirNoBombRun"), false, TEXT("TheaterAirBombRun") },
		// (The bomb run watched, a break in the clouds over the target, and the countdown to the target, release 2: Brian,
		// 11 December 2026, of his Play build: "When the bombers were over their target, I never saw them open the bomb
		// bay doors or drop their bombs", "it would be fun to be able to see the bombs hitting the ground as well too as
		// they pass", and "When the bombers are flying on a raid, it should have a countdown how long until they're over
		// their target and dropping their bombs". Three rows, each usable without the others; looks only, nothing the
		// rules count reads them. The camera: once a battle, from the first box's doors opening, the eye beside and under
		// its lead, then held in the sky where the bombs left as they fall and burst (AirDesk::BombEye). The break: a deck
		// keeps the ships' hole over a level raid's target on land by day (AirSky::Placing::bBreak). The countdown: a line
		// under the clock's tag (AirDesk::RaidClock), told as the clock is, in real seconds at x1 (Desk::SetSecond). Off on the card as before; the
		// release 2 ship list starts all three on (Release2Ship.cpp); -TheaterAirBombEye, -TheaterAirBombBreak and -TheaterAirRaidClock
		// turn each on for a run, -TheaterAirNoBombEye, -TheaterAirNoBombBreak and -TheaterAirNoRaidClock off. Their keys
		// begin "fly" so that FLandLive::Start passes them over; the air battle reads them once a battle, never the land
		// rules. AIR-SCENE.md item 88.)
		{ TEXT("flyBombEye"), TEXT("The camera watches the bomb run"), TEXT("In the battle in the air, the camera goes to your first bomber box as it reaches the target: beside its lead plane as her bomb bay doors open and her bombs go first and the rest of the box follows, then held in the sky where the bombs left, watching them fall away and burst across the ground, then back. Picking a group, a drag or a zoom gives you the camera back. Off: the camera stays where you left it."), TEXT("TheaterAirNoBombEye"), false, TEXT("TheaterAirBombEye") },
		{ TEXT("flyBombBreak"), TEXT("A break in the clouds over the target"), TEXT("In the battle in the air, on a day raid on a target on land, a solid layer of cloud below the bombers opens over the target, as it does over ships, so the bombardiers and you can see the ground and the bombs bursting. Off: the cloud can hide the target."), TEXT("TheaterAirNoBombBreak"), false, TEXT("TheaterAirBombBreak") },
		{ TEXT("flyRaidClock"), TEXT("Countdown to the target"), TEXT("In the battle in the air, a line under the clock counts down until your bombers are over the target, then until their bombs go, says Bombs away, then counts down until they are clear of the target area. It counts real seconds at \u00D71, as the clock does, and runs faster or slower with the battle. Off: no countdown."), TEXT("TheaterAirNoRaidClock"), false, TEXT("TheaterAirRaidClock") },
		// (The city burns, release 2: Brian, 24 December 2026 12:37Z, "realistic like I'm watching a World War II movie"; the
		// Mac's pictures of Bremen that day: the bombs burst, the dust drifted off, and nothing had burned. AIR-SCENE.md
		// item 145: AirBattleCity.cpp, AirCityFire, AirLookBack.)
		{ TEXT("flyCityBurns"), TEXT("The city burns after the bombs"), TEXT("In the battle in the air, bombs that land among houses, works or woods start fires that take hold and burn to the end of the battle, each under a column of smoke that leans down the wind. Once a battle, as your bombers leave, the camera looks back past one of them at the burning target for seven seconds. Picking a group, a drag or a zoom gives you the camera back. Off: the bombs' dust drifts away and nothing burns."), TEXT("TheaterAirNoCityBurns"), false, TEXT("TheaterAirCityBurns") },
		{ TEXT("flyGroundFire"), TEXT("Filmed fire on the ground and on ships"), TEXT("In the battle in the air, a burning city, burning ships and burning oil show moving flames under rolling black smoke, the same as in the sea battles. Off: the drawn orange tongues."), TEXT("TheaterAirNoGroundFire"), false, TEXT("TheaterAirGroundFire") },
		{ TEXT("flySharpTown"), TEXT("The target seen close"), TEXT("In the battle in the air, the middle of the bombed town is painted four times as fine: every house has its roof, its yard and its shadow, and fires burn it house by house, its rooms glowing and its walls left standing black. Off: the town is as blurred as the country round it."), TEXT("TheaterAirNoSharpTown"), false, TEXT("TheaterAirSharpTown") },
		{ TEXT("flyFineShips"), TEXT("Detailed ships under the bombers"), TEXT("In the battle in the air, the ships below are the sea battles' detailed ones, Akagi, Kaga, Soryu, Hiryu and Arizona each her own, and bombs, torpedoes and fires leave holes and burnt decks on them. Off: the plainer ships, never marked."), TEXT("TheaterAirNoFineShips"), false, TEXT("TheaterAirFineShips") },
		{ TEXT("flyDeckCrew"), TEXT("Sailors on the ships' decks"), TEXT("In the battle in the air, every detailed ship below has a living crew: men serve her guns, duck when she is hit, run hoses to her fires, and jump into the sea when she is lost. Off: a few still figures on the nearest ships."), TEXT("TheaterAirNoDeckCrew"), false, TEXT("TheaterAirDeckCrew") },
		{ TEXT("flyCrewStations"), TEXT("Sailors run to their guns"), TEXT("In the battle in the air, the crews of the ships below are at ease until the aircraft come near: men sit, talk and lean on the rail. Then the alarm rings, and they run along the deck and up the ladders to their guns. Needs sailors on the ships' decks. Off: every man is at his gun from the start."), TEXT("TheaterAirNoCrewStations"), false, TEXT("TheaterAirCrewStations") },
		// (Far airscrews a faint blur, release 2: Brian, 27 November 2026 01:23:16Z, "yeah the far propellers don't move and
		// dont look good"; his picture of the Overview showed each far B-17's airscrew a big solid disc with a yellow rim,
		// the modeller's blur disc drawn on the far shape's solid ink, as every build played draws it and as "Turning
		// airscrews" does too without its haze's ink. On: past 300 m no solid disc and no still blades, each airscrew a
		// faint grey disc on the copies (M_ScrewHaze); close to, the blades' painted marks (the finer B-17's, the
		// Wellington's) go with the blades and the tips' paint is a faint arc on the turning disc. Looks only: nothing the
		// rules count reads it. Off until the Mac and the art director have passed it (AIR-SCENE.md item 85);
		// -TheaterAirPropBlur turns it on for a run, -TheaterAirNoPropBlur off. NOT a fly-it-yourself row: its key begins
		// "fly" only so that FLandLive::Start passes it over. The air battle reads it once a battle (AAirBattle::PropBlurOn).)
		{ TEXT("flyPropBlur"), TEXT("Far propellers a faint blur"), TEXT("Past 300 m each aircraft's propellers are drawn as a faint, see-through gray disc in place of the solid disc with its yellow rim and the blades standing still; close to, the blades' painted marks turn away with them and the yellow tips show as a faint arc. Off: the far propellers as before."), TEXT("TheaterAirNoPropBlur"), false, TEXT("TheaterAirPropBlur") },
		// (Old wrecks, Brian 23 November 20:09Z: starts off as Scarred ground does, until the effects thread's wrecks pass the
		// art director and 45 fps; -TheaterLandRuleOldWrecks turns it on for a run. The 3D's -TheaterLandOldWrecks=N and
		// -TheaterLandOldWreckMonths=M stand-ins are other flags.)
		{ TEXT("wrecks"), TEXT("Old wrecks"), TEXT("A field fought over before keeps the burnt-out tanks and armored vehicles those battles left on it. Off: the field is cleared between battles."), TEXT("TheaterLandNoOldWrecks"), false, TEXT("TheaterLandRuleOldWrecks") },
		// (Release 2, the scramble offer: Brian, 24 November 2026 22:21Z, "i want every air battle playable". In the enemy's
		// month the campaign stops where an enemy raid on his ground meets his fighters and offers SCRAMBLE: taken, he flies
		// the defence in the battle in the air (AAirBattle, his side 'def'), and the month runs on with what the battle
		// decided. The month's stop is the warplanes thread's (air-battles/every-kind/CONTRACT.md section 7); until it lands,
		// -TheaterAirScrambleDemo has the bridge's stand-in offer one raid after the month, booking nothing. Off until that
		// stop lands, the Mac holds 45 fps, the art director and a playtest pass it (ruling 217); -TheaterAirRuleDefend turns
		// it on for a run. The campaign reads it (AAirBattle::DefendOn), as flyLive; it is never sent to the land rules.)
		{ TEXT("flyDefend"), TEXT("Scramble your fighters"), TEXT("Every few months at most, an enemy air force in reach gathers for a great raid on you by day. The month stops on a SCRAMBLE card: take it and you fly your fighters against the raid in the battle in the air. Off: no such raid comes, and your staff meets all others."), TEXT("TheaterAirNoRuleDefend"), false, TEXT("TheaterAirRuleDefend") },
		// (The raid camera holds steady, release 2: Brian, 26 November 2026 04:11Z, watching a raid, "the bombing video
		// camera is super choppy", "the german planes kept hopping forward like it was buffering". The strategy camera
		// goes with the aircraft it is on (AirDesk::Overview) instead of taking its crowd's middle whole, which jumped the
		// whole picture about 90 times a real minute at x1 on Bremen; a scroll of the zoom is eased. Looks only: nothing
		// the rules count reads it. Off until the Mac and the art director pass it, then this row flips to on in one line;
		// -TheaterAirSteadyEye turns it on for a run, -TheaterAirNoSteadyEye off. The air battle reads it once as a battle
		// opens (AAirBattle::BeginReplay, BeginLiveCall); it is never sent to the land rules.)
		// (24 December 2026, the Mac's own pictures: minutes of cloud with one to three specks in it: Battle/AirHold.h)
		{ TEXT("flyHoldFight"), TEXT("The camera keeps to the fight"), TEXT("In the battle in the air, with nothing chosen the camera holds one thing at a time, as near as it fits: your bombers while they have bombs to drop or fighters at them, else the thickest of the fight. A fighter squadron you follow is seen where it has company. Off: the camera looks at the middle of all who fight, often an empty sky."), TEXT("TheaterAirNoHoldFight"), false, TEXT("TheaterAirHoldFight") },
		{ TEXT("flySteadyEye"), TEXT("The raid camera holds steady"), TEXT("In the battle in the air, the camera over the raid goes smoothly with the aircraft it is on, and a scroll of the zoom glides instead of stepping. Off: the camera as it was, re-aimed on the crowd's middle in small jerks."), TEXT("TheaterAirNoSteadyEye"), false, TEXT("TheaterAirSteadyEye") },
		// (Each bomber keeps her place in her box, release 2: Brian, 25 November 2026 13:27Z, "the bomber is shaking in the
		// video too like the fighter". Each bomber keeps her slot as her box loses others, only the gaps closed up, and her
		// place is eased on to her slot's; a straggler drops back from where she fell out (AirShow::Show::SetBoxKeep).
		// Looks only: the rules' counts are untouched (the show draws what they decided). Off until the Mac and the art
		// director pass it, then this row flips to on in one line; -TheaterAirBoxKeep turns it on for a run,
		// -TheaterAirNoBoxKeep off. The air battle reads it once as a battle opens; it is never sent to the land rules.)
		{ TEXT("flyBoxKeep"), TEXT("Each bomber keeps her place in her box"), TEXT("In the battle in the air, each bomber keeps her own place in her box as it loses others, and closes up gently instead of weaving across it. Off: the bombers renumber their places at each loss and weave to them, as before."), TEXT("TheaterAirNoBoxKeep"), false, TEXT("TheaterAirBoxKeep") },
		// (Bombers fly a tight combat box, release 2: Brian, 27 November 2026 01:22:39Z, with a picture of the Bremen raid,
		// "why are all the bombers skattered like this? was this normal?". A day bomber box is laid at the 8th Air Force's
		// own spacing, the B-17 Pilot Training Manual's and the 303rd Bomb Group's: 50 feet off the next one's wingtip
		// and tail, each flight 75 feet over or under the next, instead of from the rules' own width and depth, which
		// spread Bremen's 24 three times as wide as a real box; it opens to the 1942 spacing only when the rules have it
		// loose, and spreads when they have it broken (AirShow::Show::SetTightBox). Not by night, nor a torpedo or dive
		// bombers' group. Looks only: the rules' counts are untouched. It needs the row above on as well (with it off the
		// stragglers fall out of the box across it). Off until the Mac and the art director pass it, then this row flips to
		// on in one line; -TheaterAirTightBox turns it on for a run, -TheaterAirNoTightBox off. The air battle reads it once
		// as a battle opens; it is never sent to the land rules.)
		{ TEXT("flyTightBox"), TEXT("Bombers fly a tight combat box"), TEXT("In the battle in the air, a day bomber box flies as close as the real ones did, 50 feet between wingtips and each flight stepped 75 feet up or down, and opens out only when the battle has it shaken or broken. Needs the row above on. Off: the box spread as wide as the battle's own width, as before."), TEXT("TheaterAirNoTightBox"), false, TEXT("TheaterAirTightBox") },
		// (The box closes up after a loss, release 2: Brian, 11 December 2026, after a 3D bomber raid, "when bombers get
		// shot down, the formation should tighten back up to remain that box coverage to protect each other". In the tight
		// combat box, a gap is filled from the rear, one bomber at a time by her own lane, and the box's lead lost with
		// his flight, the high flight's leader takes his place, as the 303rd Bomb Group's formation SOP of October 1944
		// has it (AirShow::Show::SetBoxClose). Looks only: the rules' counts are untouched. It needs the two rows above
		// on. Ships on (Release2Ship.cpp); -TheaterAirBoxClose turns it on for a run, -TheaterAirNoBoxClose off. The air
		// battle reads it once as a battle opens; it is never sent to the land rules.)
		{ TEXT("flyBoxClose"), TEXT("The box closes up after a loss"), TEXT("In the battle in the air, when a bomber of a tight box is shot down or falls out, the one behind moves up into the gap a little later, by her own lane, and the high flight's leader takes the lead's place if he is lost. Needs the two rows above on. Off: the gaps stay open, as before."), TEXT("TheaterAirNoBoxClose"), false, TEXT("TheaterAirBoxClose") },
		// (A bomber with an engine out loses her place, release 2: Brian, 11 December 2026, "When a bombers are hit, I
		// want there to be realistic damage that if an engine goes out, they start slowing down and losing their spot in
		// the formation, which makes it easier to be picked off". Who falls out, how far and when she is lost stay the
		// battle's (its stragglers and their next loss, sim.ts); the scene shows a bomber it keeps in her box with an
		// engine out sagging back and down in her place, one falling out going out to her side of the tight box before
		// she goes down, and the fighters picking the one with an engine out a little sooner (AirShow::Show::SetStragFall).
		// Looks only. Ships on (Release2Ship.cpp); -TheaterAirStragFall turns it on for a run, -TheaterAirNoStragFall off.
		// The air battle reads it once as a battle opens; it is never sent to the land rules.)
		{ TEXT("flyStragFall"), TEXT("A bomber with an engine out loses her place"), TEXT("In the battle in the air, a bomber with an engine out sags back and down in her box, her propeller feathered and smoking; one that falls out goes out to the side of the box before she drops, and the enemy's fighters go for her first. Off: as before."), TEXT("TheaterAirNoStragFall"), false, TEXT("TheaterAirStragFall") },
		// (Escorts fly over their bombers, release 2: Brian, 11 December 2026, "When the battle began, the fighters that
		// were covering the bombers were way out ahead, which seems not realistic. The fighters should be flying above the
		// bombers to protect them in a realistic manner, not way out in advance". Every escort is made at its station over
		// its box as the battle opens, and a sweep (the battle's 1944 role, 7 km ahead) flies over and a little ahead of its
		// box, weaving, until the enemy's fighters come near, then goes out to meet them (AirShow::Show::SetEscortOver).
		// Looks only: the battle's roles and counts are untouched. Ships on (Release2Ship.cpp); -TheaterAirEscortOver
		// turns it on for a run, -TheaterAirNoEscortOver off. The air battle reads it once as a battle opens; it is never
		// sent to the land rules.)
		{ TEXT("flyEscortOver"), TEXT("Escorts fly over their bombers"), TEXT("In the battle in the air, the fighters escorting a raid fly above and beside their bombers from the start, weaving, and a sweep goes out ahead only when the enemy's fighters come near. Off: a sweep flies its whole way 7 km out in front of the bombers, as before."), TEXT("TheaterAirNoEscortOver"), false, TEXT("TheaterAirEscortOver") },
		// (Bombers never drawn through one another, release 2, pass 2: Brian's Mac pictures of 11 December 2026, on
		// Bremen's bomb run "two B-17s drawn inside each other". A bomber going down still flying ran up to her top speed
		// at the box's height through those ahead; stragglers dropping back came to one place; torpedo aircraft turned for
		// home into each other and dive bombers joining their box crossed through it. Now a falling bomber is no faster
		// than the height she has lost gives and is eased out of the way of those still flying, and a bomber off her place
		// gives way to the others, at least 25 feet clear skin to skin (half the 50 feet of the B-17 Pilot Training
		// Manual, HQ AAF 1943); the tight box's own places are untouched (AirShow::Show::SetBoxApart). Looks only: who is
		// lost, when and where stay the battle's. Ships on (Release2Ship.cpp); -TheaterAirBoxApart turns it on for a run,
		// -TheaterAirNoBoxApart off. The air battle reads it once as a battle opens; it is never sent to the land rules.)
		{ TEXT("flyBoxApart"), TEXT("Bombers never drawn through one another"), TEXT("In the battle in the air, a bomber going down, one that has fallen out, and one joining her box, moving up in it or turning for home after her run each fly clear of the other bombers, so no two are ever seen inside each other. The box keeps its tight places. Off: as before, when two could be drawn through each other."), TEXT("TheaterAirNoBoxApart"), false, TEXT("TheaterAirBoxApart") },
		// (The fighter pilots, release 2: Brian, 11 December 2026, "the fighters fly around aimlessly and don't have direct
		// aggressive strafing runs at the bombers, and then peel off. They seem to just go around in circles"; "When a
		// fighter is out of ammo, or fuel they should leave the battle and go home"; "After a certain amount of fighters
		// head home, there should be a notification that they're retreating back to refuel". Three rows, each its own:
		// the hit-and-run passes at a bomber box (AirShow::Show::SetHitRun), the pairs with empty guns flown home out of
		// the fight (AirShow::Show::SetGoHome), and the turn for home in plain words on the dispatches
		// (AirDesk::Desk::SetHomeWords). Looks and words only: the rules' counts are untouched (the show draws what they
		// decided). Off here, each as before to the byte; Release2Ship ships them on. -TheaterAirHitRun,
		// -TheaterAirGoHome, -TheaterAirHomeWords turn each on for a run, -TheaterAirNoHitRun, -TheaterAirNoGoHome,
		// -TheaterAirNoHomeWords off. The air battle reads them once as a battle opens; they are never sent to the land
		// rules.)
		{ TEXT("flyHitRun"), TEXT("Fighters attack bombers hit and run"), TEXT("In the battle in the air, fighters attack a box of bombers as the pilots of the war did: from a place out of its gunners' reach, a fast pass by the attack the battle names (head-on, from behind, the quarter, the beam or below), a short burst, a break under or over the box, away and back round its flank for the next. Off: the passes as before."), TEXT("TheaterAirNoHitRun"), false, TEXT("TheaterAirHitRun") },
		{ TEXT("flyGoHome"), TEXT("Fighters with empty guns go home"), TEXT("In the battle in the air, a pair of fighters whose guns are empty leaves the fight together and flies home out of sight, instead of circling the fight with nothing left to fire. Off: they stand off the fight until their group goes home."), TEXT("TheaterAirNoGoHome"), false, TEXT("TheaterAirGoHome") },
		{ TEXT("flyHomeWords"), TEXT("Word when fighters turn for home"), TEXT("In the battle in the air, the dispatches say in plain words when fighters turn for home: when part of a group has gone home to rearm and refuel, and when a group is out of ammunition or short of fuel. Off: the dispatches as before."), TEXT("TheaterAirNoHomeWords"), false, TEXT("TheaterAirHomeWords") },
		// (The battle in the air's shoot-downs, flak and guns, release 2: Brian, 11 December 2026, after a raid of the 3D
		// bombers: "I want there to be dramatic explosions and planes being shot down, as I don't want every air battle to
		// be the same", "i never saw flak shoot down a plane or do any damage", "the fire from the machine guns didn't
		// look that real also", "it would be cool to see the shell casings fall out of the machine guns on the fighters
		// if that was realistic". Looks only, each its own row: the rules' counts and ways down are untouched (the show
		// draws what they decided). Off here; Release2Ship.cpp ships them on. -TheaterAir<Name> turns one on for a run,
		// -TheaterAirNo<Name> off. The air battle reads them once as a battle opens (AAirBattle's ShowRowsRead); they are
		// never sent to the land rules.)
		{ TEXT("flyFallLooks"), TEXT("Varied shoot-downs"), TEXT("In the battle in the air, each aircraft shot down goes the way the battle says, each its own: a fireball as big as the blast was, bigger with its bombs still aboard, with burning fuel streaking out of it; a wing or the tail torn off, a break-up or a collision with its own shower of torn panels. Off: every one throws the same debris."), TEXT("TheaterAirNoFallLooks"), false, TEXT("TheaterAirFallLooks") },
		{ TEXT("flyFlakHits"), TEXT("Flak that hits"), TEXT("In the battle in the air, an aircraft the flak brings down is seen hit: the battery's salvo bursts round it, the shell that hits bursts beside the engine, wing or tail that then fails and its splinters strike there, and the news of the loss says flak. Off: one burst inside the aircraft, no splinters, and the news does not say flak."), TEXT("TheaterAirNoFlakHits"), false, TEXT("TheaterAirFlakHits") },
		{ TEXT("flyFlakLook"), TEXT("Flak by its size"), TEXT("In the battle in the air, light and medium flak burst as their own smaller gray puffs that soon thin away, and only the heavy guns' shells as big black bursts. Off: every flak burst is a heavy gun's."), TEXT("TheaterAirNoFlakLook"), false, TEXT("TheaterAirFlakLook") },
		{ TEXT("flyGunSmoke"), TEXT("Gun smoke trails"), TEXT("In the battle in the air, each firing gun trails a thin line of gray smoke behind it, as in the gun camera films. Off: small round puffs that are hard to see."), TEXT("TheaterAirNoGunSmoke"), false, TEXT("TheaterAirGunSmoke") },
		{ TEXT("flyGunCases"), TEXT("Falling cases"), TEXT("In the battle in the air, a fighter's spent cartridge cases and links stream from under it as it fires, seen out to 90 m; a bomber's hand-held waist guns keep theirs inside. Off: seen only within 60 m, fainter, and from every gun."), TEXT("TheaterAirNoGunCases"), false, TEXT("TheaterAirGunCases") },
		// (Pass 2 of Brian's item 27, "the fire from the machine guns didn't look that real also": his Bremen still's tracers
		// fat soft dashes like confetti, his Pearl Harbor still's ship guns two solid beams across the screen. Looks only,
		// read and laid as the rows above, battle-fx-air-tracers.json; off here, Release2Ship.cpp ships it on.)
		{ TEXT("flyTracerLook"), TEXT("Tracers as thin sparks"), TEXT("In the battle in the air, each tracer is a short thin bright spark with a hot white middle, as in the gun camera films; a ship's guns throw rising strings of separate red or yellow dots that burn out as they climb; far off, a gun's tracers fly as small sparks. Off: longer, wider soft tracers, a ship's light guns joined into lines, and far guns drawn as standing dashes."), TEXT("TheaterAirNoTracerLook"), false, TEXT("TheaterAirTracerLook") },
		// ---- The camera (11 December 2026, the camera helper, branch air/camera; Brian's items 13, 14, 15 and 25 after his
		// play of a 3D air battle). Five rows, each looks only: nothing the rules count reads them, and off each is the
		// scene as it was. Each is read once as a battle opens (AAirBattle::CameraRowsRead, Battle/AirBattleCamera.cpp); its
		// key begins "fly" so FLandLive::Start passes it over with the air battles' other switches; never sent to the land
		// rules. -TheaterAir<Name> turns one on for a run, -TheaterAirNo<Name> off. ----
		// (Item 14, "The planes were skipping around as well too": the clock ran x10 until the formations met and dropped to
		// the player's pace in one frame, a twentyfold step, and jumped back the same way as the fight wound down; on, its
		// pace eases between its speeds over about a second, AirDesk::PaceEase.)
		{ TEXT("flyPaceEase"), TEXT("The clock eases between its speeds"), TEXT("In the battle in the air, when the clock slows from its fast run as the formations meet, or speeds up again as the fight winds down, it changes over about a second instead of at once, so the aircraft never leap or stall across the picture. Off: the clock steps between its speeds."), TEXT("TheaterAirNoPaceEase"), false, TEXT("TheaterAirPaceEase") },
		// (Brian, 22 December 2026 17:08Z, watching a raid on his Mac: "the bombers are still flying to fast past the clouds.
		// i thought we fixed this". The slower pace, airRealPace, halved his x1 and left the clock's own x10 in view: forty
		// times his pace until the formations meet and on the way home. AirDesk::TimeCut, AIR-SCENE.md item 116; read with
		// the pace in AAirBattle::RealPaceRead; -TheaterAirTimeCut turns it on for a run, a run nobody watches too,
		// -TheaterAirNoTimeCut off.)
		{ TEXT("flyTimeCut"), TEXT("Long flights are cut, not fast-forwarded"), TEXT("In the battle in the air, the minutes before the formations meet and the flight home are no longer shown racing by at ten times speed. The picture goes to black with the raid's name and the minutes that pass, as a film cuts, and comes back as the formations meet. Off: the clock runs x10 in full view."), TEXT("TheaterAirNoTimeCut"), false, TEXT("TheaterAirTimeCut") },
		// (Item 14: a fighter whose target went down in the middle of its firing pass stood still in the air for one frame
		// before breaking away, the jump Brian saw; on, it flies that frame on as it was flying, AirShow::Show::SetNoStall.)
		{ TEXT("flyNoStall"), TEXT("No fighter stops in the air"), TEXT("In the battle in the air, a fighter whose target goes down in the middle of its firing pass flies straight on into its break instead of standing still for a moment. Off: it pauses for one frame before it breaks."), TEXT("TheaterAirNoStallMend"), false, TEXT("TheaterAirStallMend") },
		// (Item 13, "when I was trying to watch one squadron, it would jump to another one randomly": the squadron he picks,
		// his or the enemy's, is kept to by both views until he picks another, presses Esc, or it has none left up; then
		// the nearest of its side and kind, said on the screen. A click takes a squadron only on its tag as drawn.)
		{ TEXT("flyFollowKeep"), TEXT("A squadron you follow stays followed"), TEXT("In the battle in the air, the camera stays with the squadron you clicked, yours or the enemy's, in the overview and behind its aircraft, until you click another or press Esc. If it loses every aircraft the camera says so and moves to the nearest squadron of the same kind. Off: the camera may move to another squadron or to the fight."), TEXT("TheaterAirNoFollowKeep"), false, TEXT("TheaterAirFollowKeep") },
		// (Item 15, "no fighters are ever shown": where no defending fighters are seen yet, the opening's third shot shows
		// a squadron of the defence's fighters that the board has up climbing toward the raid, staged, never counted;
		// with none up, no such shot. AirDesk::Flyover::BeginClimb.)
		{ TEXT("flyClimbShot"), TEXT("The defense climbs in the opening"), TEXT("In the opening shots of a raid a squadron of the defending fighters is shown: climbing in formation toward the bombers where they are already in the air, or climbing out from its airfield where they are still on the ground. Off: the opening shows the raid and its target only."), TEXT("TheaterAirNoClimbShot"), false, TEXT("TheaterAirClimbShot") },
		// (23 December 2026, the Mac's own pictures of that shot: near black, the ground smeared, no airfield: AirBattleHome.cpp)
		{ TEXT("flyHomeField"), TEXT("An airfield under the take-off"), TEXT("In the opening of a raid, where the defense's fighters climb out from the ground, their airfield is built under them: runway, hangars, parked fighters, ground crews, and sunlight through a gap in the clouds. Off: they climb out over open country."), TEXT("TheaterAirNoHomeField"), false, TEXT("TheaterAirHomeField") },
		// (24 December 2026, the Mac's own pictures: raids over Bremen as pale as milk, silver fighters as white paint: Battle/AirFilmLook.h)
		{ TEXT("flyFilmLook"), TEXT("The dark film look in the air"), TEXT("By day the battle in the air looks like a war film: heavier skies, bare metal that looks like metal, duller colors. Off: the paler picture as it was."), TEXT("TheaterAirNoFilmLook"), false, TEXT("TheaterAirFilmLook") },
		// (25 December 2026, Brian: "i want the air battles to be grand and epic feeling", "how about vapor trails for bombers at
		// high levels", "make it realistic and cinimatic feeling", "why is the bomber movie showing only a few bombers?":
		// AIR-SCENE.md items 181 to 184, looks only, each off = the scene before it)
		{ TEXT("flyGrandTrails"), TEXT("Vapor trails from every engine"), TEXT("In the battle in the air, on a high mission in cold air, each engine of a bomber or fighter draws its own soft white trail. The trails flow together into ribbons that spread, drift with the wind and hang behind a raid for miles, and turning fighters draw curls. Off: thin trails that fade behind each aircraft."), TEXT("TheaterAirNoGrandTrails"), false, TEXT("TheaterAirGrandTrails") },
		{ TEXT("flyHighRaid"), TEXT("Bombers at their real height"), TEXT("In the battle in the air, by day over land, raids of heavy bombers fly at different heights. Some are high missions, B-17s at about 26,000 feet, and leave vapor trails. In some only the highest groups do. The others fly lower and leave none. The battle's result and every number stay the same. Off: every raid is drawn at about 15,000 feet."), TEXT("TheaterAirNoHighRaid"), false, TEXT("TheaterAirHighRaid") },
		{ TEXT("flyGrandOpen"), TEXT("Grand opening shots"), TEXT("The opening of a bomber raid begins close beside one bomber and draws back until every bomber is in the picture, then looks up from below as they pass over. Off: one shot from behind the last three bombers."), TEXT("TheaterAirNoGrandOpen"), false, TEXT("TheaterAirGrandOpen") },
		{ TEXT("flyFullRaid"), TEXT("Every aircraft drawn"), TEXT("In the battle in the air, every bomber and fighter that takes part is drawn, up to 400 of them. In bigger battles one stands for several. The battle's result is the same. Off: at most about 150 are drawn, so in a raid like Bremen one bomber stands for two."), TEXT("TheaterAirNoFullRaid"), false, TEXT("TheaterAirFullRaid") },
		// (A crew that bails out, filmed, release 2: Brian, 25 December 2026, "make it realistic and cinimatic feeling",
		// "remember parachutes": AIR-SCENE.md item 185, AirBailFilm, AirBattleBailFilm.cpp. It needs the crews of item 176.)
		{ TEXT("flyBailFilm"), TEXT("A crew bails out, filmed"), TEXT("In the battle in the air, once a battle, when the crew of a bomber going down bails out, the camera flies beside her as they leave, then goes down with one of them until he hangs under his parachute. Picking a group, a drag or a zoom gives you the camera back. Off: the camera stays with the formations."), TEXT("TheaterAirNoBailFilm"), false, TEXT("TheaterAirBailFilm") },
		// (The first attack, filmed, release 2: Brian, 25 December 2026, "i want the air battles to be grand and epic feeling":
		// AIR-SCENE.md item 201, AirClashFilm, AirBattleClashFilm.cpp.)
		{ TEXT("flyClashFilm"), TEXT("The first attack, filmed"), TEXT("In the battle in the air, once a battle, when enemy fighters first dive at a formation of bombers, the camera goes in behind one of them, then flies beside the bomber he fires at, then goes in with the next, and ends beside the formation as it flies on. About 8 to 31 seconds. Picking a group, a drag or a zoom gives you the camera back. Off: the camera stays with the formations."), TEXT("TheaterAirNoClashFilm"), false, TEXT("TheaterAirClashFilm") },
		{ TEXT("flyCrashFilm"), TEXT("A collision, filmed"), TEXT("In the battle in the air, once a battle, when a plane that is going down is about to hit a bomber, the camera flies beside that bomber until they collide, and stays with what is left of her. About 6 to 13 seconds. Picking a group, a drag or a zoom gives you the camera back. Off: the camera stays with the formations."), TEXT("TheaterAirNoCrashFilm"), false, TEXT("TheaterAirCrashFilm") },
		// (The camera looks into the fight, release 2: Brian, 26 December 2026, "more realistic, and dramatic battles":
		// AIR-SCENE.md item 210, AirView, AirBattleView.cpp, looks only, off = the camera as it was)
		{ TEXT("flyFightView"), TEXT("The camera looks into the fight"), TEXT("In the battle in the air, a fighter squadron you follow is seen from the side with the most of the battle behind it: the bombers, the other fights, the planes going down. The camera goes round slowly as the battle moves. Drag it and it stays the way you turned it. Off: the camera looks along the bombers' way, often into an empty sky."), TEXT("TheaterAirNoFightView"), false, TEXT("TheaterAirFightView") },
		// (Rough air, release 2: Brian, 25 and 26 December 2026, "make it realistic and cinimatic feeling", "more realistic, and
		// dramatic battles": AIR-SCENE.md item 211, AirRough, AirBattleRough.cpp, looks only, off = the scene as it was)
		{ TEXT("flyRoughAir"), TEXT("Rough air and close bursts rock the planes"), TEXT("In the battle in the air, gusts lift and sink the bombers one after another, each pilot holds his place in his own way, and a shell that bursts close by, or a plane that blows up, throws the planes beside it before they are brought back level. Only how they look: no plane is lost or saved by it. Off: formations fly as if on rails."), TEXT("TheaterAirNoRoughAir"), false, TEXT("TheaterAirRoughAir") },
		// (The camera goes about the battle, release 2: Brian, 25 and 26 December 2026, "i want the air battles to be grand and
		// epic feeling", "more realistic, and dramatic battles": AIR-SCENE.md item 212, AirRoam, AirBattleRoam.cpp, looks only,
		// off = the camera as it was)
		{ TEXT("flyRoam"), TEXT("The camera goes about the battle"), TEXT("In the battle in the air, when you have left the mouse and the keys alone for ten seconds, the picture cuts to another place in the battle for a few seconds, then back to yours: beside a formation, a formation flying past, the whole fight, a dogfight, or a plane going down. Move the mouse or press a key and you have your own camera back at once. It waits while you have a squadron in hand or follow one. Your own picture of a formation starts from the side where the enemy's fighters are, until you turn the camera yourself. Off: the camera stays on one formation, from one side, until you move it."), TEXT("TheaterAirNoRoam"), false, TEXT("TheaterAirRoam") },
		// (The last picture of a battle, release 2: Brian, 25 and 26 December 2026, "i want the air battles to be grand and epic
		// feeling", "more realistic, and dramatic battles": AIR-SCENE.md item 214, AirLastShot, AirBattleLast.cpp, looks only,
		// off = the picture stands as the battle ends, as it did)
		{ TEXT("flyLastShot"), TEXT("The survivors fly home"), TEXT("When the battle in the air is over, the planes that are left fly on home, and the camera starts close beside one of the last of your bombers, or of your fighters, and slowly falls back until you see them all, before the result comes up and behind it. The result comes as soon as ever. Drag or zoom and you have your own camera back. Off: the planes hang still in the air once the battle is over."), TEXT("TheaterAirNoLastShot"), false, TEXT("TheaterAirLastShot") },
		// (Fighters that open fire, release 2: Brian, 26 December 2026, "make it more realistic, and dramatic battles"; 11 December,
		// "the fighters fly around aimlessly": AIR-SCENE.md item 220, AirShow::Show::SetPassFire, looks only: who is lost and when
		// stay the battle's. Read once as a battle opens)
		{ TEXT("flyPassFire"), TEXT("Fighters fire on every pass"), TEXT("In the battle in the air, a fighter that dives in on a bomber with her in his sights opens fire, for as long as his rounds last, and finishes the attack he began. The bombers' gunners fire back all through the battle. Who is hit and who is lost is still the battle's. Off: many fighters dive right in on a bomber and turn away without a shot, and some bombers' gunners fall silent halfway through."), TEXT("TheaterAirNoPassFire"), false, TEXT("TheaterAirPassFire") },
		// (How hard he turns, to be seen, release 2: Brian, 26 December 2026, "make it more realistic, and dramatic battles":
		// AIR-SCENE.md item 219, AirTips, AirBattleTips.cpp, looks only; laid in flyGrandTrails' mesh, nothing without it)
		{ TEXT("flyTipVapor"), TEXT("Vapor off the wingtips"), TEXT("In the battle in the air, a plane that pulls a very hard turn close to the camera draws two thin white lines of vapor off its wingtips, as real fighters do in damp air. They are gone within a second, and easier to get near the clouds than high above them. Nothing shows in an ordinary turn. Needs \"Vapor trails from every engine\" on. Off: hard turns leave no mark."), TEXT("TheaterAirNoTipVapor"), false, TEXT("TheaterAirTipVapor") },
		{ TEXT("flyRealWreck"), TEXT("Wreckage cut from the aircraft"), TEXT("When an aircraft breaks up, what falls is its own wing, tail, body and nose, in its own paint, torn ragged and scorched with broken ribs showing, and one that has lost a wing falls without it. Off: every piece is a flat gray board."), TEXT("TheaterAirNoRealWreck"), false, TEXT("TheaterAirRealWreck") },
		// (Item 25, "if you click on a plane it locks on to it and you can follow around it with a 360 view. if you click off
		// it then you can move around again": Battle/FreeEye's boom about the aircraft clicked, its label under it.)
		{ TEXT("flyLockOn"), TEXT("Click an aircraft to fly with it"), TEXT("In the battle in the air, click an aircraft and the camera flies with it: drag to turn all the way round it, scroll to zoom, and a label says its type, squadron and pilot where known. Click a ship and the camera goes down to her the same way. Click the sky or press Esc to let go. Off: a click picks squadrons only."), TEXT("TheaterAirNoLockOn"), false, TEXT("TheaterAirLockOn") },
		// ---- (The air rules helper's three rows, release 2: Brian's list of 11 December 2026, items 19, 21 and 22. Each
		// changes what the air battle counts, not only what it shows, so each is a rule of the rules (src/battle/air/rules.ts),
		// off here until Release2Ship.cpp ships it; the air battle reads all three once as it opens and tells the rules
		// (AAirBattle::BeginLiveCall, TC.airRules); never sent to the land rules. Their keys begin "fly" so that
		// FLandLive::Start passes them over with the air battles' other switches.)
		// Item 19, "the fighter wings are too big with 100 fighters": a campaign fighter group bigger than one and a half of
		// its air force's tactical groups (a Gruppe of about 40, a wing of 36, an American group of 48) comes into the battle
		// as those groups, each named as its air force named it (I./JG 1, II./JG 1), on its own field, flown in squadrons.
		{ TEXT("flyRealUnits"), TEXT("Fighters fly in their real units"), TEXT("In the battle in the air, a big fighter command comes up as its real units: a Geschwader as its Gruppen of about forty, each from its own field and named as its air force named it, each flying as its Staffeln of about a dozen. The same aircraft in all. Off: each command comes up as one block."), TEXT("TheaterAirNoRealUnits"), false, TEXT("TheaterAirRealUnits") },
		// Item 21, "I don't want every outcome of every air battle to be exactly the same": the cloud over the target, each
		// defending group's controller and each escort's rendezvous are drawn for the day and told, the raid card the average day.
		{ TEXT("flyDayLuck"), TEXT("Every battle has its day"), TEXT("In the battle in the air, the day has its say and the dispatches tell it: cloud over the target hides the bombers and spoils the bombing, a controller may bring his fighters in well or late, an escort may miss its rendezvous. On average the raid card holds. Off: only the battle's small dice."), TEXT("TheaterAirNoDayLuck"), false, TEXT("TheaterAirDayLuck") },
		// Item 22, aces and veteran crews: a group's best pilots from its record, named, painted on its lead aircraft and
		// told when they score or fall; veteran bomber crews shoot better and hold their box. Each side's whole is the card's.
		{ TEXT("flyAces"), TEXT("Aces and veteran crews"), TEXT("In the battle in the air, a fighter group with a record has its aces: named on its tag and its lead aircraft, scoring at many times a common pilot's rate, and named in the dispatches when they score or fall. A bomber box's veteran crews shoot better and hold a tighter box. Off: every pilot and crew alike."), TEXT("TheaterAirNoAces"), false, TEXT("TheaterAirAces") },
		// (25 December 2026; Brian: "if a plane is spiring out of of formation and going down it can hit and take down another
		// plane", "have the other planes aware and try to avoid if possible", "but have the physics be real that they can hit
		// each other", "enemy planes going down can take out bombers to if they cant control it".) The rules fly each way down
		// through the box and count who it runs into and who has the time to get clear (src/battle/air/crash.ts); the show has
		// the two touch and the others bank away (AirShow::Show::SetCrashes). Only 3D battles; the raid card is as it was.
		{ TEXT("flyCrashes"), TEXT("Falling planes can hit others"), TEXT("In the battle in the air, a plane going down out of control can run into a bomber in formation and take her down too, an enemy fighter as well as one of her own side. Crews who see it coming bank away, and seasoned crews see it sooner. About one a raid. Off: falling planes always miss the others."), TEXT("TheaterAirNoCrashes"), false, TEXT("TheaterAirCrashes") },
		// (Gunners' fire true to their guns, release 2, pass 4 of 22 December 2026: Brian, 11 December, "the fire from the
		// machine guns didn't look that real". Every bomber's gun windows were laid by one rule, metres from the guns on most
		// (the B-17's ball turret 4 m), and a burst meant to miss could swing a gun ten times as fast as a man lays it. Looks
		// only: who is lost, when and where stay the battle's (AirShow::Show::SetGunTrue). Off here; Release2Ship.cpp ships it
		// on; -TheaterAirGunTrue turns it on for a run, -TheaterAirNoGunTrue off. The air battle reads it once as a battle
		// opens; its key begins "fly" so it is never sent to the land rules.)
		{ TEXT("flyGunTrue"), TEXT("Gunners' fire true to their guns"), TEXT("In the battle in the air, every bomber's tracers leave the very guns you see on her: the ball turret under a B-17, the turret on a Lancaster's back, the rear gun of a dive bomber. No gunner swings his gun faster than a man or a turret can. Who is hit is still the battle's. Off: the fire leaves places laid by one rule for every bomber, some of them meters from the gun."), TEXT("TheaterAirNoGunTrue"), false, TEXT("TheaterAirGunTrue") },
		// (Japan's own tank and gun, release 2: the Japan and Pacific thread's finding of 25 November, that Japan fought
		// in a borrowed light tank and a German howitzer. Looks only, a campaign battle's only, off until the art
		// director and a Mac reading pass them; -TheaterLandRuleJapan turns it on for a run.)
		{ TEXT("japan"), TEXT("Japan's own tank and gun"), TEXT("Japanese units are drawn with their own Type 97 medium tank and 75 mm field gun instead of the generic light tank and a German howitzer. Campaign battles only. Off: the generic models."), TEXT("TheaterLandNoJapan"), false, TEXT("TheaterLandRuleJapan") },
		// (Island ground, release 2, looks only: a campaign battle on an island of the campaign's table is drawn as that
		// island, beach and palms or jungle under its own sun, where the campaign's ticket names its look and its place.
		// Off until the island look has its Mac still and the art director's pass; -TheaterLandRuleIsland turns it on
		// for a run. The campaign side's keys, ticket.look and ticket.latLon, are the Japan and Pacific thread's.)
		{ TEXT("island"), TEXT("Island ground"), TEXT("A battle on a Pacific island is drawn as that island: beach, reef and palms, or jungle on the big islands, under its own sun. Campaign battles only. Off: it is drawn on the same ground as any other battle."), TEXT("TheaterLandNoIsland"), false, TEXT("TheaterLandRuleIsland") },
		// (Every infantry force with its own teams, release 2: Brian, 25 November 14:14Z, "Where are the machine gun teams
		// and mortar teams in the infantry squad", and his "Both" at 14:42Z. The rules' own-teams.ts: each infantry,
		// mountain or lorried corps of a campaign battle gives a small share of itself to a machine-gun and a mortar
		// battalion of its own, so nothing is added to a side. It is NOT looks only: it changes what fights, so it stays
		// off until the design director's ruling and the fairness tables pass it; -TheaterLandRuleTeams turns it on for
		// a run. The weapons themselves are drawn on the 3D's own trial word, teamguns. In the joined build this row
		// goes after the squad life, hatches and tank machine gun rows. Its name and line are the UI director's of
		// 25 November 17:58Z (the campaign's row is "Machine gun and mortar brigades", the look's "Gun crews at work").
		// Since the design director's ruling of 17:52Z the same switch turns on the rules' sim.teamsRule in every
		// battle, the custom battles too: a team's fire shakes by its own harm, and a defence's line stays in its
		// places while its teams fire. So the line says "into battle", not "campaign battles".)
		{ TEXT("teams"), TEXT("Support teams in battle"), TEXT("Every infantry corps takes its own machine gun and mortar teams into battle, drawn from its own men, not extra ones, and they fire in support: the machine guns from beside its line, the mortars from behind it. This changes how battles turn out. A change takes effect from the next battle. It works only with Units face the fire that hurts most and Units keep their stand on."), TEXT("TheaterLandNoTeams"), false, TEXT("TheaterLandRuleTeams") },
		// (Units face the fire that hurts most, release 2: the design director's ruling of 25 November 21:54Z on the
		// fairness gate's trace. Off, any blow on a block's front holds it to its facing, at any range, however light
		// and whatever its cover: ruled a fault. On, a block is held only by the enemy whose blows cost it most after
		// its cover, and turns to meet another that costs it more (the rules' sim.faceRule). It is NOT looks only: it
		// moves every battle, guns hold too, so it has this row of its own and its own fairness gate, and stays off
		// until that gate and the design director pass it; -TheaterLandRuleFacing turns it on for a run. "Support
		// teams in battle" above does nothing without it (the same ruling: the bridge and live.ts read both). Its key,
		// name and line are the UI director's of 25 November 22:14Z, and "A change takes effect from the next battle." on
		// both rows theirs of 22:30Z: a battle reads its rows once, as it begins.)
		{ TEXT("facing"), TEXT("Units face the fire that hurts most"), TEXT("A unit faces the enemy that hurts it most, once its cover is counted, and turns to meet another only when that one hurts it more. Fire that truly hurts still holds a unit to its facing; a far-off gun that does it little harm no longer keeps it facing the wrong way while infantry comes in at its side. Off: any enemy striking a unit's front, however lightly and from however far, keeps it from turning to meet another at its side, as before. This changes how battles turn out. A change takes effect from the next battle. It works only with Units keep their stand on."), TEXT("TheaterLandNoFacing"), false, TEXT("TheaterLandRuleFacing") },
		// (Units keep their stand, release 2: the art director's number of 26 November 2026 00:50Z and the design
		// director's ruling of 01:02Z. Off, a block on an attack order asks afresh every tick whether it is well in
		// reach, with no memory: its target hovering at that edge, it stands a tick and wheels to what it fights, marches
		// a tick and wheels back to its way, and rocks on the spot (counted in today's rules at its gate: the note
		// land-battles/facing-gate-1126.md). Ruled a fault, for every block on an attack order. On, a block that has stood to
		// fight its target stands while the target is within its hold, the stand's own figure, and closes again only
		// beyond it (the rules' sim.standRule). It is NOT looks only: it moves every battle, so it has this row of its
		// own and its own fairness gate, and stays off until that gate, the Mac and the art director pass it;
		// -TheaterLandRuleStand turns it on for a run. The two rows above do nothing without it (the same ruling: the
		// bridge and live.ts read all three). Key, name and line: mine until the UI director names them.)
		{ TEXT("stand"), TEXT("Units keep their stand"), TEXT("A unit sent to attack closes to good range, stops and fights from there, and moves up again only when its enemy has drawn well back. Off: it asks itself every moment whether it is close enough, so with its enemy right at the edge of range it stops, turns to fight, turns back and steps on, over and over, and rocks on the spot, as before. This changes how battles turn out. A change takes effect from the next battle."), TEXT("TheaterLandNoStand"), false, TEXT("TheaterLandRuleStand") },
		// (Each army fights with its own kit, release 2: the land playtest of 15 December 2026, ODDS-1, ODDS-2 and
		// GROUND-16. Off, a battle's tanks, radios, telephones, foot anti-tank weapons, patrols and hedge cutters go by the
		// battle's month and by the flag on the hull, so the same two armies with the same kit win or lose by the calendar
		// and by their nation. On, each side's kit year comes from its own research (the rules' sim.ownkit, fed the
		// bridge's kitYears), and every flag reads one table for radios, telephones, patrols and foot anti-tank weapons.
		// Each nation keeps its own tank line by that year (armour.ts kitTankOf, the one place: one tank table for every
		// flag is a line there). It is NOT looks only: it changes results. ON in release 2; -TheaterLandNoOwnKit turns it
		// off for a run.)
		{ TEXT("ownkit"), TEXT("Each army fights with its own kit"), TEXT("Each side's tanks, radios, field telephones, anti-tank weapons and hedge cutters come from its own research, never the battle's month, and every army waits alike for its orders, its telephone lines and its night patrols. Each nation still fields its own tanks of that year. Off: they go by the battle's month and the army's nation, as before. This changes how battles turn out. A change takes effect from the next battle."), TEXT("TheaterLandNoOwnKit"), false, TEXT("TheaterLandRuleOwnKit") },
		// (Sound ranging, release 2: Brian, 28 November 2026, "approve all of these"; the design director's ruling DD-0236,
		// form 1. Off, a battery that opens fire from cover is struck at half until the clock has run, whether it fires
		// on or not. On, the clock runs only on its own fire: each round tightens the circle on his map and is worth more
		// of the fire sent back, and a battery that falls silent in its cover keeps its secret (the rules' sim.ranging).
		// One rule for both sides and every army. It is NOT looks only: it changes how long a silent battery is safe, but
		// not who wins (370 battles, 12 the other way, 5 to 7). On by the ship list; Brian's pick, 22 December 2026.)
		{ TEXT("soundranging"), TEXT("Sound ranging"), TEXT("A battery that fires from cover gives itself away round by round: a circle on your map shows where it must be, and it closes as the guns go on firing. Fire at the circle counts for little at first and for more as it closes. A battery that falls silent stays hidden. The enemy listens for your guns the same way, and the computer hides its guns in woods and hedges when any are near. Off: a battery is found by the clock, whether it fires on or not. This changes how battles turn out. A change takes effect from the next battle."), TEXT("TheaterLandNoSoundRanging"), false, TEXT("TheaterLandRuleSoundRanging") },
		// (Snow deadens the field, release 2: Brian, 28 November 2026, "in winter, gunfire and engines carry half as far, so
		// ambushes get closer before they're heard"; the design director's ruling DD-0236, form 2. The rules hear one thing
		// alone, a tank on the move in cover, at LAND.hide.heard; on, where snow lies deep on this field, at half that. The
		// snow is reckoned once, on the rules' side (src/battle/land/snow.ts, this game's own LandScape::SnowOf), and sent in
		// the header, so the field drawn is the field fought on. One rule for both sides. It is NOT looks only, but
		// not who wins either (188 battles in deep snow, 3 the other way). On by the ship list; Brian's pick, 22 December 2026.)
		{ TEXT("snowquiet"), TEXT("Snow deadens the field"), TEXT("Where snow lies deep, engines carry only half as far: a tank creeping through woods or hedges is heard at half the distance, so theirs can come closer before you know, and so can yours. The same for both sides. Off: a moving tank is heard as far over snow as over bare ground."), TEXT("TheaterLandNoSnowQuiet"), false, TEXT("TheaterLandRuleSnowQuiet") },
		// (Hedges slow men on foot, and vehicles clear the way, release 2: Brian, 22 December 2026, "have it that the
		// soldiers can run through hedge rows faster when they are knocked down vs not", "so there is an advantage of having
		// vechicles clear a pay". The rules' LAND.crossing: before, a block on foot walked through a hedge as if none were
		// there. On, a standing one costs it about five seconds, and the lanes its own side's or the enemy's vehicles have
		// driven through it cost it a second or two. One rule for both sides and every army; the knock-down itself is a look of
		// its own (the ship list's knockdown). It is NOT looks only: it changes how long an attack over hedged country
		// takes, and the attack wins 59.5 in 100 battles in hedged country in place of 61.9, where the odds card says 56.8
		// (336 battles, tools/crossing-gate.ts). On by the ship list; Brian's ask, 22 December 2026.)
		{ TEXT("crossing"), TEXT("Tanks clear the way through hedges"), TEXT("Soldiers on foot lose time climbing through a standing hedge. Where a tank or a truck has driven through and flattened it, they run through without slowing down, so send your tanks in front. The gaps stay for the whole battle, and the enemy can use them too. It needs the battle look that has vehicles knock down hedges and trees: with that switched off, this is off too. Off: soldiers walk through every hedge as if it were not there. This changes how battles turn out. A change takes effect from the next battle."), TEXT("TheaterLandNoCrossing"), false, TEXT("TheaterLandRuleCrossing") },
		// (Sniper teams, release 2: Brian, 25 November 16:07Z, "should we add snipers? how would that impact the battle?",
		// then "yes". The rules' LAND.snipers: each side's foot gives its army's share of its power to a few sniper teams,
		// so the card's odds stand; they change how a battle goes, so this row waits for the design director's ruling and
		// its paired measure, then the Mac and the art director. Off; -TheaterLandRuleSnipers turns it on for a run.)
		{ TEXT("snipers"), TEXT("Sniper teams"), TEXT("Each army brings a few sniper pairs, hidden in houses, woods and hedges. They kill few, but they shoot officers, machine gunners and tank commanders, slow an advance and shake men's nerve; once found they are easily driven off. Needs Forest ambushes. Off: no snipers on the field."), TEXT("TheaterLandNoSnipers"), false, TEXT("TheaterLandRuleSnipers") },
		// (Anti-tank guns of their own, release 2: Brian, 23 December 2026 14:05Z, "also dont forget anti tank cannon
		// placements", "generals can place them in the starting deployment phase if they have them", 14:06Z "if their crews
		// get killed then the anti tank gun is out of action". The rules' LAND.atguns: foot and lorried infantry whose country
		// has researched anti-tank guns brings batteries carved from its own power, so the card's odds stand. A real rule.
		// Off until it is measured fair and he has seen it; -TheaterLandRuleAtGuns turns it on for a run.)
		{ TEXT("atguns"), TEXT("Anti-tank guns"), TEXT("Infantry whose country has researched anti-tank guns brings them to the battle. Before the clock starts you drag them where you want them, and the computer places its own. Hidden in woods, hedges or houses, they wait until the tanks are close. When a gun's crew is dead, that gun is out of action. Needs Forest ambushes. Off: anti-tank guns are counted with the infantry and never seen. This changes how battles turn out. A change takes effect from the next battle."), TEXT("TheaterLandNoAtGuns"), false, TEXT("TheaterLandRuleAtGuns") },
		// (The general uses his guns well, release 2: Brian, 23 December 2026 21:06Z, on "teach the computer to fight well
		// with the new pieces: anti-tank guns, machine gun and mortar teams, and tanks that rifles can't destroy". The rules'
		// LandBattle.gunwise, staffguns.ts: staff orders only, both staffs alike, nothing read that a staff's side has not
		// found. It does something only where the field has machine-gun teams or anti-tank guns (Support teams in battle,
		// Anti-tank guns) and Line of sight is on. A real rule. Off until he has said yes and seen it;
		// -TheaterLandRuleGunwise turns it on for a run.)
		{ TEXT("gunwise"), TEXT("The general uses his guns well"), TEXT("A computer general brings his machine guns and anti-tank guns forward with the infantry they belong to, and has them fire as soon as they see an enemy. His machine guns fire on the enemy his own men are attacking, his mortars shell an anti-tank gun that has his tanks under fire, and an anti-tank gun with no tank coming its way moves to where the tanks are fighting. Your own staff does the same with the units you leave to it; a gun you placed or ordered yourself stays yours. Needs Line of sight, and does something only with Anti-tank guns or Support teams in battle on. Off: he leaves them where they started until his infantry is already fighting. This changes how battles turn out. A change takes effect from the next battle."), TEXT("TheaterLandNoGunwise"), false, TEXT("TheaterLandRuleGunwise") },
		// (The general plans around tanks, release 2: the coordinator's job of 24 December 2026 for the computer opponent
		// thread, "teach the computer's general to plan its land attacks and defences around tanks that rifles and machine
		// guns can't destroy", the rule Brian picked on 22 December knowing "the computer's army doesn't plan around it yet".
		// The rules' LandBattle.tankwise, stafftanks.ts: staff orders only, both staffs alike, nothing read that a staff's
		// side has not found. It does something only with Only anti-tank weapons stop tanks on. A real rule. Brian's yes:
		// 24 December 05:17Z, "Switch it on next update" (if it runs without faults on his MacBook Air), so the ship list
		// (Release2Ship.cpp) turns it on; off here at first as every row. -TheaterLandRuleTankwise turns it on for a run,
		// -TheaterLandNoTankwise off.)
		{ TEXT("tankwise"), TEXT("The general plans around tanks"), TEXT("A computer general plans around tanks that rifles cannot hurt. His infantry that has no anti-tank guns goes for enemy infantry, even some way along the line, instead of walking at tanks. When he attacks, his own tanks take on the enemy tanks that infantry was sent away from. When he defends, tanks standing idle drive to where enemy tanks are hitting his infantry, and go back once that fight is over. Your own staff does the same with the units you leave to it; a unit you ordered yourself stays yours. Needs Only anti-tank weapons stop tanks. Off: his infantry looks only at the enemy straight ahead of it, and a defender's tanks wait where they were placed. This changes how battles turn out. A change takes effect from the next battle."), TEXT("TheaterLandNoTankwise"), false, TEXT("TheaterLandRuleTankwise") },
		// (Cracks first, release 2: the land testers' second round, 26 December 2026, on Brian's "do as many testers as
		// possible" and "make it more realistic, and dramatic battles" (26 December 00:26Z): with luck like real battles an
		// army quits at a point drawn for it, often with every unit still steady, and nothing on the field had said so.
		// The rules' LandBattle.cracks, LAND.cracks: near its point some of its units waver, and at it the army comes apart
		// unit by unit over a quarter of a minute or so before it is beaten. The point itself, and so who wins, is as drawn.
		// A real rule: the end is fought. The ship list (Release2Ship.cpp) turns it on; -TheaterLandRuleCracks turns it on
		// for a run, -TheaterLandNoCracks off.)
		{ TEXT("cracks"), TEXT("Armies crack before they break"), TEXT("An army that has nearly had enough shows it: some of its units waver, then one after another they run, and only then is the battle over. So you see the end coming, for the enemy and for your own men. Off: an army can give up from one moment to the next with all its units still in order. Your chance to win stays as the card says. A change takes effect from the next battle."), TEXT("TheaterLandNoCracks"), false, TEXT("TheaterLandRuleCracks") },
		// (Everyone fires at what he sees, release 2: the land testers' FILMS2-1 and RECHECK2-2, 26 December 2026: in Kharkov
		// three shots in four went through a house, in Calabria one in five through a hill. The rules' Drill.clearline,
		// drill.ts OWN_LINE: whoever fires has an open line of his own, or fires at what hides the enemy, or holds his fire;
		// a tank that sees nobody shifts to where she does; who falls is shot by one who sees him, or by nobody that is
		// seen. Looks only: the fight is the same to the last man. The ship list (Release2Ship.cpp) turns it on;
		// -TheaterLandRuleClearLine turns it on for a run, -TheaterLandNoClearLine off.)
		{ TEXT("clearline"), TEXT("Men and tanks fire at what they see"), TEXT("A rifleman, a machine gunner or a tank fires only where his own line to the enemy is open. Behind a hill, a house or a hedge bank he holds his fire, or shoots at the wall that hides the enemy, and a tank drives on to where she can see. Off: shots go through hills and houses. It changes what you see, not who wins. A change takes effect from the next battle."), TEXT("TheaterLandNoClearLine"), false, TEXT("TheaterLandRuleClearLine") },
		// (The infantry's own mortars, release 2: the land testers' REALISM2-1, 26 December 2026: nine of ten men fell to
		// bullets, where the US Army's count of real wounds has 58 of 100 from shells and bombs. The rules' Drill.ownmortars,
		// drill.ts OWN_MORTARS: a share of the men a block of foot takes from another beyond close range fall to its own 81 mm
		// mortars, two or three together where they bunch, with a miss or two about them; the tubes stand out of sight. Looks
		// only: the fight is the same to the last man. The ship list (Release2Ship.cpp) turns it on;
		// -TheaterLandRuleOwnMortars turns it on for a run, -TheaterLandNoOwnMortars off.)
		{ TEXT("ownmortars"), TEXT("Foot soldiers bring their own mortars"), TEXT("Every infantry unit had mortars of its own, and most men in the real war were hit by shells and bombs, not bullets. Now you see their bombs land among the men they fight, and men fall to them two or three together. Off: nearly everyone falls to rifles and machine guns. It changes what you see, not who wins. A change takes effect from the next battle."), TEXT("TheaterLandNoOwnMortars"), false, TEXT("TheaterLandRuleOwnMortars") },
		// (The tank you see is the tank that fights, release 2: the land testers' REALISM2-3 and FILMS2-6, 26 December 2026:
		// three tank units in seven of the campaign were drawn as another tank than the rules weigh, a Tiger that fought as a
		// Panzer IV, Italians in StuGs. live.ts drawnAs names the model by what the rules weigh, a heavy tank corps in its
		// heavy tanks (NationKit.h), and at most one tank unit in four as captured ones. Looks only. The ship list
		// (Release2Ship.cpp) turns it on; -TheaterLandRuleAsFought turns it on for a run, -TheaterLandNoAsFought off.)
		{ TEXT("asfought"), TEXT("The tank you see is the tank that fights"), TEXT("Each tank unit in a campaign battle is drawn as the tank its army really has by then: what your research and your factories gave it. Tigers come with a heavy tank corps. Off: a mix of tanks from that army's history, whatever they fight as. It changes what you see, not who wins. A change takes effect from the next battle."), TEXT("TheaterLandNoAsFought"), false, TEXT("TheaterLandRuleAsFought") },
		// Only units that lie in wait spring an ambush (release 2, a real rule; the land testers' SCREENS2-4 of 26 December
		// 2026: divisions on the march "sprang their ambush" on nobody, 42 of 43 told in three attacks). LandBattle.trueambush.
		{ TEXT("trueambush"), TEXT("Only units in wait spring an ambush"), TEXT("A unit has to stand still in cover for a while before it is hidden. One that marches through the woods, or shoots at empty bushes on its way, springs no ambush, and the enemy's fire finds it at once. Off: divisions on the march hide and spring ambushes on nobody. A change takes effect from the next battle."), TEXT("TheaterLandNoTrueAmbush"), false, TEXT("TheaterLandRuleTrueAmbush") },
		// A unit that can't get past waits its turn (release 2, a real rule; found behind the land testers' FILMS2-7 of
		// 26 December 2026: tanks that drove the same small square). LandBattle.patient, LAND.stall.
		{ TEXT("patient"), TEXT("Blocked units wait their turn"), TEXT("A unit with a friend in its way stops for a few seconds and tries again, and one that has stood to fight stays put when it is nudged. Off: it marches on the spot, to and fro, and its tanks drive in small circles. A change takes effect from the next battle."), TEXT("TheaterLandNoPatient"), false, TEXT("TheaterLandRulePatient") },
		// (Drawing up while he places his army, release 2: Brian, 26 November 2026 03:45Z, "i should be able to move my
		// units in a formation before the battle begins during the deployed phase". A control of the setup step and no
		// battle rule (the design director, 03:50Z): several units dragged as one, a line drawn on his ground, and LINE,
		// TWO LINES, WEDGE, COLUMN, each place by the rules' own land:place, all of them or none. Off until the Mac and
		// the art director pass it; -TheaterLandRuleDrawUp turns it on for a run. Name and line the UI director's of
		// 03:51Z. The rules do not read the key: the screen does (LandBattleCommand.cpp, LandBattleScreen.cpp).)
		{ TEXT("drawup"), TEXT("Draw up units together before battle"), TEXT("Before the battle begins you can take several units in hand, drag them as one, and draw them up in a line, two lines, a wedge or a column. Off: you place them one at a time, as before. Only how you place them: no result changes."), TEXT("TheaterLandNoDrawUp"), false, TEXT("TheaterLandRuleDrawUp") },
		// (Groups on the number keys, release 2: Brian, 26 November 2026 03:51Z, "you should be able to group units so
		// you can hit the #1 and the units tied to it are all selected". Cmd on a Mac, Ctrl elsewhere, with a number
		// ties those in hand to it; the number takes them in hand again, with Shift adds them, twice glides the view to
		// them. The clock's pace moves from the numbers to the minus and plus keys while the row is on. A control and
		// no battle rule. Off until the Mac and the art director pass it; -TheaterLandRuleGroups turns it on for a run.
		// Name and line the UI director's of 03:53Z. The rules do not read the key: the screen does.)
		{ TEXT("groups"), TEXT("Groups on the number keys"), TEXT("Tie the units in hand to a number with Cmd and that number (Ctrl on Windows); press the number to take them in hand again, twice to look at them. The clock's pace moves to \u2212 and +. Off: the numbers set the pace, as before. Only how you give orders: no result changes."), TEXT("TheaterLandNoGroups"), false, TEXT("TheaterLandRuleGroups") },
		// (A map of the field in the corner, release 2: Brian, 26 November 2026 03:45Z, "its would be helpful to see a
		// small map of the battle on the bottom right to know where everyone is". It shows the field, his units, the
		// enemy units the field itself shows him and where he is looking (the design director, 03:50Z: the player's
		// sight only); a click glides the view there, M folds it. Looks only. Off until the Mac and the art director
		// pass it; -TheaterLandRuleFieldMap turns it on for a run. Name and line the UI director's of 03:51Z. The rules
		// do not read the key: the screen does (Battle/LandFieldMap, LandBattleScreen.cpp).)
		{ TEXT("fieldmap"), TEXT("A map of the field in the corner"), TEXT("A small map at the bottom right of the battle shows the field, your units, the enemy your men can see and where you are looking. Click it to look there; M folds it away. Looks only: no result changes."), TEXT("TheaterLandNoFieldMap"), false, TEXT("TheaterLandRuleFieldMap") },
		// (A free camera in battle, release 2: Brian, 26 November 2026 03:45Z, "I want to be able to see the ground level
		// view but zoomed out so I can see it from a higher angle"; 04:13Z, "i want the camera angle to be like god mode
		// ... a free camera mode where i can move where every i want"; 04:14Z, "if i click a specific unit it locks in on
		// them and follows them as the formation moves forward". The camera thread's (LandGeneralEye): HILL VIEW (I), his
		// tilt keys on down past the automatic tilt to almost level, LOCK ON (J, or one of his units clicked twice on the
		// field). Looks only. Read as the battle's view begins. Off until the Mac and the art director pass it;
		// -TheaterLandRuleFreeView turns it on for a run. Key J the UI director's of 27 November 2026 06:31Z (L, her
		// first, has been ALL FALL BACK since release 1.5, and a shipped key moves only with his word); the name passed
		// and the line mended by her at 06:23Z, who also set it here, with the rows that change no result.
		// The rules do not read the key: the screen does (LandBattleCommand.cpp, LandBattleScreen.cpp).)
		{ TEXT("freeview"), TEXT("A free camera in battle"), TEXT("Your own view of the battle tilts all the way from straight down to almost level with the ground (Shift with W or S). I gives the hill view: a look along the ground from higher up and further back, as from a hill. J locks the view on the unit in hand, and so does a second click on it: the view follows it, and still turns, tilts and zooms as you wish, until you move it elsewhere or press J again. Off: the view as before. A change takes effect from the next battle. Only how you watch: no result changes."), TEXT("TheaterLandNoFreeView"), false, TEXT("TheaterLandRuleFreeView") },
		// (Fighting on after the break, release 2: Brian, 26 November 2026, 03:53Z, "i feel like the battles end abruptly"
		// and "if the enemy retreats, i have the option to continue on with the battle or end it". When an army breaks in a
		// battle a player fights, it does not end at once: the clock stands and a player who won chooses PURSUE or END THE
		// BATTLE; a computer general that won chooses at its own sight. END is the battle as it ends today, to the figure;
		// PURSUE fights on with the verdict fixed, the broken army only falling back, until the last of it is off the field,
		// either player ends it, or a day's length from the break is up (the rules' sim.pursue, "After the break";
		// tests/land-pursue). It is NOT looks only: a pursuit changes what the broken army loses, never who wins. Off here;
		// -TheaterLandRulePursue turns it on for a run, -TheaterLandNoPursue off. The name and the line are the UI
		// director's (26 November, 13:32Z and 18:12Z), with the broken army's own END added.)
		{ TEXT("pursue"), TEXT("Winners choose whether to pursue a broken army"), TEXT("When an army breaks, the battle need not end there. If yours has won, the clock stands while you choose: pursue the broken army until the last of it has left the field, for at most a day's length from the break, or end the battle at once. You can call a pursuit off at any time. A computer army that wins chooses for itself, by what it can see. A broken army falls back to its own edge of the field; when it is yours, you choose its way back, can hurry it, and can end the battle there. Off: the battle ends the moment an army breaks, as before. This changes what a beaten army loses, never who wins. A change takes effect from the next battle."), TEXT("TheaterLandNoPursue"), false, TEXT("TheaterLandRulePursue") },
		// (the plainer battle screen, release 2: Brian, 24 December 2026 12:37Z, "making sure the gameplay during the battles
		// is easy and fun yet realistic like I'm watching a World War II movie". What wins the battle and the time left in
		// the top bar, all his units' cards in one row along the foot, his own orders' units on brass in place of STAFF and
		// YOURS, the camera's buttons in one block over the map of the field, the dispatches gathered, a sentence for the
		// button under the pointer. LandBattleScreen's ClearHud reads it each frame, LandHudWords has the words. Looks and
		// words only. Off here; -TheaterLandRuleClearHud turns it on for a run, -TheaterLandNoClearHud off.)
		{ TEXT("clearhud"), TEXT("A plainer battle screen"), TEXT("The top of the battle's screen says what wins the battle and how long is left. Every unit has its card in one row at the foot, units under your own orders stand out in brass, several reports of one kind become one line, and a button under the pointer says what it does. The result shows what each side lost and how each of your units did. Off: the screen as before. Looks only: no result changes."), TEXT("TheaterLandNoClearHud"), false, TEXT("TheaterLandRuleClearHud") },
		// (release 2, 24 December 2026, Brian 12:37Z: "making sure the gameplay during the battles is easy and fun yet
		// realistic like I'm watching a World War II movie", 23:23Z "Keep going. Full build ahead!". 80 battles played in the
		// cloud: three to four minutes at x1 before anything of his fires, and a unit of his that wavers runs 25 battle
		// seconds later, unseen. The key N and a plate under the top band go to what is happening; where nothing is, the
		// quiet is passed over on a staff map. Battle/LandMoments has the moments and the clock, LandBattleMoments.cpp the
		// scene's part, SLandBattleScreen::PaintPass the map. The rules' clock alone runs faster: no result changes. Off
		// here; -TheaterLandRuleNextMoment turns it on for a run, -TheaterLandNoNextMoment off.)
		{ TEXT("nextmoment"), TEXT("Go to the action, skip the quiet"), TEXT("While you command a battle, a small sign at the top says what is happening: a unit of yours in trouble, the first shots, a march that has ended. Press N, or the sign, and your view goes there. When all is quiet, N shows a staff map with both armies on the move and brings you back just before the next thing happens. No fight of your units is ever skipped, and any key stops it. Off: no sign, and you wait or speed the battle up yourself. Looks and controls only: no result changes."), TEXT("TheaterLandNoNextMoment"), false, TEXT("TheaterLandRuleNextMoment") },
		// (release 2, 25 December 2026, 03:47Z: Brian on the wait before an air battle, "it is just a waste of time". N took 12
		// to 15 seconds over three quiet minutes, because the rules worked out every soldier's steps under a map where nobody
		// sees them: 97 parts in 100 of their work. With this a scout, a copy of the battle with no men in it, finds the next
		// moment first; the rules then fight up to it with nobody drawn, the men find their feet again, and the clock goes over
		// it in one frame: 4 to 6 seconds in all. The same fight to the last shot (tests/land-quickpass). Only with nextmoment.
		// Off here; -TheaterLandRuleQuickPass turns it on for a run, -TheaterLandNoQuickPass off.)
		{ TEXT("quickpass"), TEXT("Skip the quiet faster"), TEXT("When you press N in a quiet stretch, the staff map takes you to the next thing that happens in about five seconds, however far off it is. Off: about twelve. Looks and controls only: the battle goes just the same."), TEXT("TheaterLandNoQuickPass"), false, TEXT("TheaterLandRuleQuickPass") },
		// (release 2, 25 December 2026, from the same words of Brian's: the second find of the 80 battles played. Pointing at an
		// enemy said ATTACK and nothing of what it would cost, and two thirds of what an attacker loses comes from the units
		// beside the one he goes at. The rules are asked (TC.landOutlook, src/battle/land/outlook.ts: only what his staff may
		// know) and the pointer says it, LandOdds the words. Words only: no result changes. Off here; -TheaterLandRuleOdds
		// turns it on for a run, -TheaterLandNoOdds off.)
		{ TEXT("odds"), TEXT("Say what an attack would cost"), TEXT("With up to three units in hand, point at an enemy unit you have met, and the pointer says whether attacking it is in your favor, about even, costly or a bad trade, how many enemy units stand in your way and how many can fire on you there. It only counts enemies you have met. Off: the pointer says ATTACK. Words only: no result changes."), TEXT("TheaterLandNoOdds"), false, TEXT("TheaterLandRuleOdds") },
		// (release 2, 25 December 2026, for the same words of Brian's: battles played in the cloud as a new player might, an
		// order to attack every 15 seconds, were lost far more often by the defender, and it was the attacks the pointer calls
		// COSTLY or A BAD TRADE that lost them. The card of a lost battle spoke of units that never fired and of blows from the
		// side, and not of that. LandOdds::Ledger keeps what he sent in and what stood by his pointer, LandHudWords::DayOf has
		// the words. Only with clearhud and odds on. Words only. Off here; -TheaterLandRuleNextTime turns it on for a run,
		// -TheaterLandNoNextTime off.)
		{ TEXT("nexttime"), TEXT("The result says which attacks cost you"), TEXT("After a land battle you lost or barely won, the result says how many of your attacks went in where the pointer said COSTLY or A BAD TRADE, and what to do instead. It needs the plainer battle screen and the row that says what an attack would cost. Off: the result does not mention them. Words only: no result changes."), TEXT("TheaterLandNoNextTime"), false, TEXT("TheaterLandRuleNextTime") },
		// (release 2, 25 December 2026, for the same words of Brian's: 2,000 battles fought in the cloud with orders given by a
		// plain rule (the flank, two on one, only at good odds) were won LESS often than with none given, and those with the one
		// or two orders thought through on copies of the battle more often. So the staff that thinks is his: the rules' thread
		// does it in its spare time (TC.landCounsel, src/battle/land/counsel.ts: only what his side knows), LandOpening has the
		// words, LandBattleOpening.cpp the scene's part. He gives the order or lets it go; until he does the battle is the one
		// fought without it. Off here; -TheaterLandRuleOpening turns it on for a run, -TheaterLandNoOpening off.)
		{ TEXT("opening"), TEXT("Your chief of staff points out an opening"), TEXT("Now and then your chief of staff sees an attack that promises much: a sign at the top says which unit to send at which enemy and why, and an arrow on the ground shows the way. Press Y to give the order, press the words to see the unit first, or let it pass. He only counts enemies you have met, and gives no order himself. Off: no such signs."), TEXT("TheaterLandNoOpening"), false, TEXT("TheaterLandRuleOpening") },
		// (release 2, 25 December 2026, for the same words of Brian's: on the MacBook Air's pictures every unit in a fight said
		// FIGHTING, the one about to throw the enemy out as well as the one about to run, and SHAKEN, the first word of
		// trouble, came 32 battle seconds before a unit ran. Which of two units in a fight gives way first shows in what the
		// last twelve seconds cost each of them: over 60 battles LOSING stood on a card 56 battle seconds before its unit ran,
		// and of the units it stood on 43 in 100 ran within 90 seconds and the enemy before them 2. LandFares reads it from
		// the views, of enemies he has met only; the screen writes it, and the key N's plate offers a fight that turns bad.
		// It is no lever: helping the unit so marked won no more battles. Words only. Off here; -TheaterLandRuleFares turns
		// it on for a run, -TheaterLandNoFares off.)
		{ TEXT("fares"), TEXT("Units say who is winning their fight"), TEXT("A unit in a fight says WINNING on its card while the enemy in front of it gives way faster than it does. When it is the other way round it says LOSING in amber, on its card, on its name over the field and on the small map, and a unit that wavers says SHAKEN the same way. Point at the unit to read whom it fights and how many are on it. With the key N, N takes you to a fight that turns bad. It only counts enemies you have met. Off: every unit in a fight says FIGHTING. Words only: no result changes."), TEXT("TheaterLandNoFares"), false, TEXT("TheaterLandRuleFares") },
		// (release 2, 25 December 2026, for the same words of Brian's: a campaign battle of a great power, fought out in the
		// cloud and its screen drawn (Voronezh, May 1942: 16 German corps, 46 divisions and 22 support battalions against 28
		// Soviet units), stood 96 name plates round and over the field, most of them pinned at the edge of his view for
		// units beyond it. With this the units of one corps beyond one edge, and those on the field whose names would
		// touch, stand under one plate with the corps' name and their number (LandFold); pointed at, it lists them, and
		// the left button on one of his own takes them all in hand. A side with fewer than 13 units keeps every name, and
		// so does a unit with something to say (RUNNING, LOSING, SHAKEN, help due) or one he holds without the rest. The
		// screen only: no rule of the battle. Off here; -TheaterLandRuleCorpsNames turns it on for a run,
		// -TheaterLandNoCorpsNames off.)
		{ TEXT("corpsnames"), TEXT("Big battles: one name for each corps"), TEXT("In a battle where a side has 13 units or more, the units of one corps that lie beyond the edge of your view share one name plate with the corps' name and how many they are, and so do units far off whose names would lie against each other. Look that way or come closer and each division has its own name again. Point at a corps' plate to read who is under it; click one of your own to take them all in hand, twice to go and look at them. A unit that is running, losing or shaken always keeps its own name. Off: every unit has its own name plate at all times. The screen only: no result changes."), TEXT("TheaterLandNoCorpsNames"), false, TEXT("TheaterLandRuleCorpsNames") },
		// (release 2, 26 December 2026, for Brian's words of 26 December 00:26Z, "make it fun and easy to play and UI, make it
		// smoother, faster, and cleaner to play, make it more realistic, and dramatic battles": in a battle on land, in the
		// air and at sea his bars, cards, map and name plates stood over the picture from the first minute to the last, also
		// while he only watched. With this they fade away once he has touched nothing for seven seconds while the battle runs,
		// the pointer with them, and come back in a fifth of a second with the mouse, a key or a click; that click does
		// nothing else (ScreenRest, one clock for the three screens). What calls him stays: the line of the key N, torpedoes
		// at his ships, a question, the pause, the result. Never in a run nobody watches (pictures, steps, clips: ScreenRestRule.h),
		// unless asked by name. The screen only: no rule of the battle. Off here; -TheaterLandRuleStepBack turns it on for a
		// run, -TheaterLandNoStepBack off.)
		{ TEXT("stepback"), TEXT("The screen steps aside while you watch"), TEXT("In a battle on land, in the air or at sea, the buttons, cards, maps and name plates fade away once you have touched nothing for seven seconds, so you watch the battle like a film. Move the mouse, press a key or click and all of it is back at once; that click does nothing else. News that needs you stays on the screen, and so do a question, a pause and the result. Off: they stay on the screen all the time. The screen only: no result changes."), TEXT("TheaterLandNoStepBack"), false, TEXT("TheaterLandRuleStepBack") },
		// (release 2, 26 December 2026, for the same words of Brian's: three battles seen from where the general's view opens
		// had a fight of his own in the picture 98, 0 and 0 seconds of a hundred at the slowest pace, because an army that
		// advances walks out of a view that stands still. With this the view follows his men by itself while he touches
		// nothing: slowly, at the height and the angle he left it, to the fight that matters most, and it stands still while
		// that one is well in the picture (LandKeepUp; 96, 98 and 94 seconds of a hundred in the same battles). Any move of
		// his own takes the view back, and the key J (LOCK ON with no unit in hand) lets go of it or begins it again. The view
		// only: no rule of the battle. Off here; -TheaterLandRuleKeepUp turns it on for a run, -TheaterLandNoKeepUp off.)
		{ TEXT("keepup"), TEXT("Your view keeps up with the battle"), TEXT("In a land battle the view follows your men by itself while you touch nothing: slowly, from the height you left it, to the fight that matters most. Move the view yourself and it is yours again; the key J, or LOCK ON with no unit in hand, sends it back to the fighting. LOCK ON is lit while the view keeps up. Off: the view stays where you left it, and the armies walk out of it. The view only: no result changes."), TEXT("TheaterLandNoKeepUp"), false, TEXT("TheaterLandRuleKeepUp") },
		// (release 2, 26 December 2026, for Brian's words of 25 December 03:47Z on a wait before a battle: "it is just a waste
		// of time": the key N of `nextmoment` and `flyNextMoment` skips a quiet stretch, but who only watches never pressed it.
		// In 12 land battles nobody of his fought for the first 37 to 139 battle seconds, up to four and a half real minutes at
		// x1, and strikes on fleets had 3 quiet minutes in 17. Now the key presses itself once he has touched nothing for 20
		// seconds of quiet on land, 8 in the air (20 under flak); the last five are counted on the plate, and a touch begins the
		// wait anew, or stops that count for good until something has happened (ScreenRest.h QuietPass). Not while his chief of staff points out an order, while he rides with a crew, or in
		// the film view. Needs those rows. The clock only: the same battle to the last shot. Off here; -TheaterLandRuleQuietPass
		// turns it on for a run, -TheaterLandNoQuietPass off.)
		{ TEXT("quietpass"), TEXT("Quiet stretches skip themselves while you watch"), TEXT("In a battle on land or in the air, when nothing is happening and you have touched nothing for a while (20 seconds on land, 8 in the air), the game skips ahead to the next thing that happens, as if you had pressed N. The line at the top counts down the last five seconds. Move the mouse or press a key while it counts, and that stretch is not skipped. Off: only the N key skips ahead. The clock only: no result changes."), TEXT("TheaterLandNoQuietPass"), false, TEXT("TheaterLandRuleQuietPass") },
		// (release 2, 24 December 2026: the same for the battles in the air, for the same words of Brian's. What wins the raid
		// and how it stands under the bar at the top, the orders of the squadron in hand in one row with their keys, a card for
		// each of the player's squadrons, a small map of the sky, the dispatches gathered, a sentence for the button under the
		// pointer; the keys are the land battle's own. AirBattleScreen reads it as it opens, Battle/AirHudWords has the words.
		// Looks and words only. Off here; -TheaterAirClearHud turns it on for a run, -TheaterAirNoClearHud off.)
		{ TEXT("flyClearHud"), TEXT("A plainer air battle screen"), TEXT("In the battle in the air, the top of the screen says what wins the raid and who is ahead. Every squadron of yours has its card and its number at the foot, a small map shows the whole sky, the keys are the same as in a land battle, and a button under the pointer says what it does. The result shows what each side lost, side by side. Off: the screen as before. Looks only: no result changes."), TEXT("TheaterAirNoClearHud"), false, TEXT("TheaterAirClearHud") },
		// (release 2, 25 December 2026, for the same words of Brian's: that small map drew the whole way in from first to
		// last, so over the target every squadron lay on one spot, their marks pushed apart to where nobody was. It draws
		// closer to the fight, up to four times, and out again; Battle/AirSkyMap fits it, Tools/air_screen/sky_map.sh holds
		// it. Only with flyClearHud on. Looks only. Off here; -TheaterAirSkyZoom turns it on for a run, -TheaterAirNoSkyZoom
		// off.)
		{ TEXT("flySkyZoom"), TEXT("The map of the sky follows the fight"), TEXT("In the battle in the air, the small map of the sky moves in closer to where the squadrons fight, and out again when they part. A right click on it sends a squadron to a place more exactly. If the target lies off the map, an arrow points the way. Off: the map always shows the whole way in. It needs the plainer air battle screen. Looks only: no result changes."), TEXT("TheaterAirNoSkyZoom"), false, TEXT("TheaterAirSkyZoom") },
		// (release 2, 25 December 2026, for the same words of Brian's: the opening film runs straight into the fight, so a
		// battle in the air gave no moment to command before its first shot, and that is when height is decided. The film asks
		// once, and nothing waits for the answer. Battle/AirFirstOrders has whom it asks and who is sent up when,
		// Tools/air_screen/first_orders.sh holds it; read with the pace in AAirBattle::RealPaceRead. Only with flyClearHud on.
		// No rule changes: the same orders, given sooner. Off here; -TheaterAirFirstOrders turns it on for a run, a run nobody
		// watches too, -TheaterAirNoFirstOrders off.)
		{ TEXT("flyFirstOrders"), TEXT("Send your fighters high from the opening film"), TEXT("In the battle in the air, the opening film has one button, SEND YOUR FIGHTERS HIGH (the U key). Press it and your fighters climb above the enemy on the way in, if there is time. From above, they dive first and hit harder. The film runs on, and nothing waits for your answer. Your fighters then go high in the next battles too, until you press U again. The HIGH button in the battle says whether there is still time to climb. Off: the film has no button. It needs the plainer air battle screen. No rule of the battle changes."), TEXT("TheaterAirNoFirstOrders"), false, TEXT("TheaterAirFirstOrders") },
		// (release 2, 25 December 2026, for the same words of Brian's of 24 December 12:37Z: a big raid is eleven squadrons and
		// more, and an order for all his fighters took ten clicks with Shift held. Battle/AirHand says whom the key takes,
		// Tools/air_screen/all_fighters.sh holds it. Only with flyClearHud on. Controls only: no rule changes. Off here;
		// -TheaterAirAllFighters turns it on for a run, -TheaterAirNoAllFighters off.)
		{ TEXT("flyAllFighters"), TEXT("One key for all your fighters"), TEXT("In the battle in the air, the 0 key or the button ALL FIGHTERS takes every fighter squadron of yours in hand at once, so that one order reaches them all. Press it again for only the squadrons not in a fight. Off: you take squadrons one at a time, or several with Shift held. It needs the plainer air battle screen. No rule of the battle changes."), TEXT("TheaterAirNoAllFighters"), false, TEXT("TheaterAirAllFighters") },
		{ TEXT("flyWingCards"), TEXT("One card for a whole air division"), TEXT("In a big raid you have more squadrons than the number keys 1 to 9 can reach. With this on, the squadrons of one division (or air group, or wing) share one card at the foot of the screen, one number and one name in the sky. A click or its number takes all of them in hand, and an order goes to them all; press again to look at the next of them. For one squadron alone, click its mark on the map. With nine squadrons or fewer nothing changes. Off: a card for every squadron, on two pages in the biggest raids. It needs the plainer air battle screen. No rule of the battle changes."), TEXT("TheaterAirNoWingCards"), false, TEXT("TheaterAirWingCards") },
		// (release 2, 25 December 2026, for the same words of Brian's of 24 December 12:37Z: in the Rhineland raid the Mac flew,
		// three fresh enemy squadrons came round at his bombers with nobody in their way, and nothing on the screen said so.
		// The land battle's key N (nextmoment), in the air: Battle/AirMoments says what there is to go to,
		// Tools/air_screen/moments.sh holds it. Only with flyClearHud and flyFollowKeep on. Looks and camera only: no rule
		// changes, no order is given. Off here; -TheaterAirNextMoment turns it on for a run, -TheaterAirNoNextMoment off.)
		{ TEXT("flyNextMoment"), TEXT("Go to what matters in the air"), TEXT("In the battle in the air, a line under the raid's plate says what matters most: enemy fighters coming at your bombers with nobody in their way, a squadron that wavers, the bomb run. The N key takes you there and stays with it. Esc goes back to the whole fight. Where nobody fights and nobody can for a while, the line says ALL QUIET, and N skips ahead to the next thing that happens: the first flak, the bomb run, enemy fighters. No order is given, and the squadrons in hand stay in hand. Off: no line, and N does nothing. It needs the plainer air battle screen. No rule of the battle changes."), TEXT("TheaterAirNoNextMoment"), false, TEXT("TheaterAirNextMoment") },
		// (release 2, 25 December 2026, for the same words of Brian's of 24 December 12:37Z: only a side the computer flies gave
		// its squadrons new tasks, so one the player sent at an enemy followed it home once it was beaten, or circled on the
		// spot, while the bombers flew on alone. A rule of the rules (src/battle/air/rules.ts 'rejoin', AirSim takeUp), told
		// with the three above as a battle opens; tests/air-rules-rejoin holds it. Off here; -TheaterAirRejoin turns it on for
		// a run, -TheaterAirNoRejoin off.)
		// (release 2, 25 December 2026, for the same words of Brian's of 24 December 12:37Z: 392 test raids for each order showed
		// that HUNT, HOLD and a climb in the middle of a fight cost a raid far more than they bring, and nothing on the screen
		// said so. AirHudWords::OrderSays and AirFirstOrders::HighSays have the sentences. Only with flyClearHud on. Words
		// only: no rule changes. Off here; -TheaterAirOrderWords turns it on for a run, -TheaterAirNoOrderWords off.)
		{ TEXT("flyOrderWords"), TEXT("Say what an order does"), TEXT("In the battle in the air, the order you give your fighters says in a sentence what it brings and what it costs: over the orders for a few seconds when you use a key, and at the button under the pointer. HIGH says whether they would be up in time. After a battle that went badly the result's card says one thing to do better next time. Off: the buttons say only what the order is, and the card only what was lost. It needs the plainer air battle screen. No rule of the battle changes."), TEXT("TheaterAirNoOrderWords"), false, TEXT("TheaterAirOrderWords") },
		{ TEXT("flyRejoin"), TEXT("Squadrons take up their next task"), TEXT("In the battle in the air, a fighter squadron you sent at an enemy goes back to your bombers by itself once that enemy is beaten, and the dispatches say so. In the defense it turns on the next raider. An order that still stands is never touched. Off: it chases a beaten enemy home or circles on the spot until you send it on."), TEXT("TheaterAirNoRejoin"), false, TEXT("TheaterAirRejoin") },
		// (release 2; Brian, 25 December 2026 03:47Z: "i dont like the minute later count down before the battle", "it is just a
		// waste of time": the black of flyTimeCut stood 4 s on his Mac and up to 8 in recorded raids, with "THE FORMATIONS
		// CLOSE" and the minutes counting up. The same cut as a blink: AirDesk::TimeCut::SetStraight, AAirBattle::StraightOn,
		// Tools/air_show/air_straight_in_test. Only with flyTimeCut on; read with it in AAirBattle::RealPaceRead. Off here;
		// -TheaterAirStraightIn turns it on for a run, with -TheaterAirTimeCut in one nobody watches; -TheaterAirNoStraightIn off.)
		{ TEXT("flyStraightIn"), TEXT("Straight into the fight"), TEXT("In the battle in the air, the opening film leads straight into the fight. The minutes in between, and the flight home, pass in a blink of black, with no title, no words and no count of minutes. Off: the black screen counts the minutes until the formations meet. It needs long flights to be cut. Looks only: no result changes."), TEXT("TheaterAirNoStraightIn"), false, TEXT("TheaterAirStraightIn") },
	};
	const TCHAR* const RulesSection = TEXT("TheaterCommand.LandRules");
}

int32 FLandLive::RuleCount()
{
	return UE_ARRAY_COUNT(LandRuleTable);
}

bool FLandLive::RuleDrawn(int32 Index)
{
	// (The Play top-up, 27 November 2026. On this tree these rows are wired with nothing behind them, or an early copy:
	// on, the field draws exactly what off draws (the tank and soldier AI thread's read of 04:56Z; tankmg's drill.json
	// block is a heading only). Their pieces are on the pass-2 line, rows off, and come with their code. tankmind came
	// with its code from the tanks helper, and is drawn.)
	static const TCHAR* const NotDrawn[] = { TEXT("seasoned"), TEXT("leaders"), TEXT("tankmg") };
	const TCHAR* const RowKey = RuleAt(Index).Key;
	for (const TCHAR* const Key : NotDrawn)
	{
		if (FCString::Strcmp(RowKey, Key) == 0)
		{
			return false;
		}
	}
	return true;
}

const FLandLive::FRule& FLandLive::RuleAt(int32 Index)
{
	return LandRuleTable[FMath::Clamp(Index, 0, RuleCount() - 1)];
}

bool FLandLive::RuleOn(int32 Index)
{
	// (Release 2 assembly; Brian, 25 November 2026: "turn them on automatically") A row the release 2 ship list ships on
	// starts on too, until he switches it off on the card (Release2Ship.h; -TheaterR2Off leaves the rows as before it).
	bool bOn = RuleAt(Index).bOnAtFirst || Release2Ship::Ships(Release2Ship::EKind::LandRule, RuleAt(Index).Key);
	if (GConfig)
	{
		GConfig->GetBool(RulesSection, RuleAt(Index).Key, bOn, GGameUserSettingsIni);
	}
	return bOn;
}

bool FLandLive::RuleNow(const TCHAR* Key)
{
	for (int32 R = 0; R < RuleCount(); ++R)
	{
		const FRule& Rule = LandRuleTable[R];
		if (FCString::Strcmp(Rule.Key, Key) == 0)
		{
			return (RuleOn(R) || (Rule.OnFlag && FParse::Param(FCommandLine::Get(), Rule.OnFlag))) && !FParse::Param(FCommandLine::Get(), Rule.OffFlag);
		}
	}
	return false;
}

void FLandLive::SetRule(int32 Index, bool bOn)
{
	if (!GConfig)
	{
		return;
	}
	GConfig->SetBool(RulesSection, RuleAt(Index).Key, bOn, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void FLandLive::FlipRule(int32 Index)
{
	if (Index < 0 || Index >= RuleCount())
	{
		return;
	}
	const bool bWas = RuleOn(Index);
	SetRule(Index, !bWas);
	const bool bNow = RuleOn(Index);
	UE_LOG(LogTheater, Display, TEXT("Battle rules card: %s switched %s -> %s (saved; it reads %s)%s"), RuleAt(Index).Label, bWas ? TEXT("ON") : TEXT("OFF"),
		bNow ? TEXT("ON") : TEXT("OFF"), bNow ? TEXT("ON") : TEXT("OFF"), bNow == bWas ? TEXT(": THE SWITCH DID NOT TURN") : TEXT(""));
}

void FLandLive::FlipFromCommandLine()
{
	static bool bDone = false;
	FString Keys;
	if (bDone || !FParse::Value(FCommandLine::Get(), TEXT("TheaterRulesFlip="), Keys, false))
	{
		return;
	}
	bDone = true;
	TArray<FString> Named;
	Keys.ParseIntoArray(Named, TEXT(","), true);
	for (const FString& Key : Named)
	{
		int32 Found = INDEX_NONE;
		for (int32 R = 0; R < RuleCount(); ++R)
		{
			if (Key.Equals(RuleAt(R).Key, ESearchCase::IgnoreCase))
			{
				Found = R;
			}
		}
		if (Found == INDEX_NONE)
		{
			UE_LOG(LogTheater, Warning, TEXT("Battle rules card: no switch called \"%s\" to click"), *Key);
			continue;
		}
		if (!RuleDrawn(Found))
		{
			UE_LOG(LogTheater, Warning, TEXT("Battle rules card: \"%s\" is not on the card in this build (its piece is not in it): not clicked"), *Key);
			continue;
		}
		FlipRule(Found);
	}
}

bool FLandLive::Start(const FString& InKey, int32 InSeed, const FString& InMe, bool bInSetup)
{
	if (Thread)
	{
		return false;
	}
	Key = InKey;
	Seed = InSeed;
	Me = InMe;
	bSetup = bInSetup;
	// (the battle rules the player may switch off, read here on the game thread, where his settings are written: each on
	// as he left it on the Battle rules card (or as it starts), or for one run on the command line)
	Switches.Reset();
	for (int32 R = 0; R < RuleCount(); ++R)
	{
		const FString RuleKey(LandRuleTable[R].Key);
		if (RuleKey.StartsWith(TEXT("fly"), ESearchCase::CaseSensitive) || RuleKey.Equals(TEXT("noseArt"), ESearchCase::CaseSensitive) || RuleKey.Equals(TEXT("unitColours"), ESearchCase::CaseSensitive)
			|| RuleKey.Equals(TEXT("b17Fine"), ESearchCase::CaseSensitive) || RuleKey.Equals(TEXT("airRealPace"), ESearchCase::CaseSensitive))
		{
			continue; // (the air battles' own switches, on the same card: flyLive, flyFightView, flyRoughAir, flyRoam, flyTipVapor, flyLastShot, flyTroops, flyNight, flyShips, flyDefend, flySteadyEye, flyBoxKeep, flyTightBox, flyBoxClose, flyStragFall, flyEscortOver, flyBombRun, flyBombEye, flyBombBreak, flyRaidClock, flyCityBurns, flyGroundFire, flySharpTown, flyFineShips, flyDeckCrew, flyCrewStations, flyHoldFight, flyShipStruck, flyShipFilm, flyGrandTrails, flyHighRaid, flyGrandOpen, flyFullRaid, flyBailFilm, flyFarPaint, flyShipGuns, flyClashFilm, flyCrashFilm, flyShipGunsTurn, flyShipSideGuns, flyShipGunsOut, flyHullSea, noseArt, unitColours, b17Fine, airRealPace and those to come; the campaign and the air battle read them, the land rules never do)
		}
		bool bOn = RuleDrawn(R) && RuleNow(LandRuleTable[R].Key); // (a row not drawn on the card is off: RuleDrawn)
		if (bOn && RuleKey.Equals(TEXT("crossing"), ESearchCase::CaseSensitive) && !KnocksDown())
		{
			// (the way through a hedge is a gap he sees: with the knock-down off the hedges all stand on the screen, and men
			// would run through them there; the land battle thread's review, 22 December 2026)
			bOn = false;
			UE_LOG(LogTheater, Display, TEXT("Land battle (live): tanks clear the way through hedges: off, since the look that knocks the hedges down is off"));
		}
		Switches += FString::Printf(TEXT(",\"%s\":%s"), LandRuleTable[R].Key, bOn ? TEXT("true") : TEXT("false"));
	}
	// (snow deadens the field, the rules' snowquiet: the looks this game has on, "-TheaterLandTrial=climate,rice,...", which
	// its winters are laid by, LandScape::SnowOf, so the rules reckon the same snow; letters, figures and commas alone)
	if (RuleNow(TEXT("snowquiet")))
	{
		FString Looks;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterLandTrial="), Looks, false);
		FString Words;
		for (const TCHAR Ch : Looks.ToLower())
		{
			if (FChar::IsAlnum(Ch) || Ch == TEXT(',')) Words.AppendChar(Ch);
		}
		Switches += FString::Printf(TEXT(",\"looksOn\":\"%s\""), *Words);
	}
	Thread = FRunnableThread::Create(this, TEXT("TheaterLandRules"), 0, TPri_Normal);
	return Thread != nullptr;
}

bool FLandLive::StartTicket(const FString& LookJson, const FString& InMe, bool bInSetup)
{
	if (Thread || !LookJson.TrimStart().StartsWith(TEXT("{")))
	{
		return false;
	}
	Ticket = LookJson;
	return Start(TEXT("field"), 0, InMe, bInSetup);
}

bool FLandLive::Result(FString& OutJson) const
{
	FScopeLock Hold(&HeaderGate);
	if (ResultJson.IsEmpty())
	{
		return false;
	}
	OutJson = ResultJson;
	return true;
}

bool FLandLive::TakeHeader(std::string& OutHeader)
{
	FScopeLock Hold(&HeaderGate);
	if (!bHeaderReady || bHeaderTaken)
	{
		return false;
	}
	bHeaderTaken = true;
	OutHeader = std::move(HeaderText);
	HeaderText.clear();
	return true;
}

bool FLandLive::Failed(FString& OutWhy) const
{
	FScopeLock Hold(&HeaderGate);
	OutWhy = Why;
	return bFailed;
}

void FLandLive::Fail(const FString& InWhy)
{
	FScopeLock Hold(&HeaderGate);
	bFailed = true;
	Why = InWhy;
	UE_LOG(LogTheater, Warning, TEXT("Land battle (live): %s"), *InWhy);
}

void FLandLive::Want(double Shown, double Ahead)
{
	WantT.store(Shown);
	AheadT.store(FMath::Max(0.5, Ahead));
	if (Wake && Shown + Ahead > FoughtT.load())
	{
		Wake->Trigger();
	}
}

bool FLandLive::TakeOne(std::string& OutDelta)
{
	return Deltas.Dequeue(OutDelta);
}

void FLandLive::ScoutOut()
{
	ScoutOn.store(++Scouts);
	if (Wake) Wake->Trigger();
}

void FLandLive::ScoutHome()
{
	ScoutOn.store(0);
	if (Wake) Wake->Trigger();
}

double FLandLive::ScoutFrom() const
{
	return Scouts > 0 && ScoutSet.load() == Scouts ? ScoutAt.load() : -1.0;
}

bool FLandLive::TakeScouted(std::string& OutDelta, bool& bOutHalt)
{
	FScouted Next;
	while (Scouted.Dequeue(Next))
	{
		if (Next.Scout == Scouts)
		{
			OutDelta = MoveTemp(Next.Delta);
			bOutHalt = Next.bHalt;
			return true;
		}
	}
	return false;
}

void FLandLive::PassTo(double T)
{
	PassT.store(T);
	ScoutHome();
}

void FLandLive::Order(const FString& CommandJson)
{
	Requests.Enqueue({ TEXT("order"), TEXT("landOrder"), TEXT("[") + CommandJson + TEXT("]"), CommandJson });
	if (Wake) Wake->Trigger();
}

void FLandLive::Outlook(const FString& ArgumentsJson)
{
	Requests.Enqueue({ TEXT("outlook"), TEXT("landOutlook"), ArgumentsJson, ArgumentsJson });
	if (Wake) Wake->Trigger();
}

void FLandLive::Think(bool bOn)
{
	bThink.store(bOn);
}

bool FLandLive::TakeOpening(std::string& OutNote)
{
	return Openings.Dequeue(OutNote);
}

void FLandLive::Place(int32 Id, double X, double Y, double Face)
{
	Requests.Enqueue({ TEXT("place"), TEXT("landPlace"), FString::Printf(TEXT("[%d,%.2f,%.2f,%.4f]"), Id, X, Y, Face), FString::FromInt(Id) });
	if (Wake) Wake->Trigger();
}

void FLandLive::PlaceMany(const FString& ListJson)
{
	Requests.Enqueue({ TEXT("place"), TEXT("landPlaceMany"), TEXT("[") + ListJson + TEXT("]"), TEXT("several as one") });
	if (Wake) Wake->Trigger();
}

void FLandLive::DrawUp(const FString& ArgumentsJson, const FString& Kind)
{
	Requests.Enqueue({ TEXT("drawup"), TEXT("landDrawUp"), ArgumentsJson, Kind });
	if (Wake) Wake->Trigger();
}

void FLandLive::Begin()
{
	Requests.Enqueue({ TEXT("begin"), TEXT("landBegin"), TEXT("[]"), FString() });
	if (Wake) Wake->Trigger();
}

void FLandLive::Field(const FString& HedgesJson, const FString& GatesJson, const FString& SolidsJson, const FString& DecksJson, const FString& TrunksJson, const FString& DigsJson)
{
	const FString Trunks = !TrunksJson.IsEmpty() ? TEXT(",") + TrunksJson : DigsJson.IsEmpty() ? FString() : FString(TEXT(",null"));
	Requests.Enqueue({ TEXT("hedges"), TEXT("landHedges"), TEXT("[") + HedgesJson + TEXT(",") + GatesJson + TEXT(",") + SolidsJson + TEXT(",") + DecksJson
		+ Trunks + (DigsJson.IsEmpty() ? FString() : TEXT(",") + DigsJson) + TEXT("]"), FString() });
	if (Wake) Wake->Trigger();
}

void FLandLive::Answers(TArray<FAnswer>& Out)
{
	FAnswer A;
	while (Replies.Dequeue(A))
	{
		Out.Add(MoveTemp(A));
	}
}

double FLandLive::TimeOf(const std::string& Delta, bool& bOutLast, bool& bOutAsk, bool* bOutHalt)
{
	// {"t":12.3,"end":12.3,... : the rules write t first, and end straight after it on the battle's last delta; or
	// "ask":true there while the player who won has not chosen between PURSUE and END (release 2, `pursue`); or, in a
	// scout's word, "halt":true where he can see no further (release 2, `quickpass`).
	bOutLast = false;
	bOutAsk = false;
	if (Delta.compare(0, 5, "{\"t\":") != 0)
	{
		return -1.0;
	}
	const char* At = Delta.c_str() + 5;
	char* Past = nullptr;
	const double T = std::strtod(At, &Past);
	if (Past == At)
	{
		return -1.0;
	}
	bOutLast = std::strncmp(Past, ",\"end\":", 7) == 0;
	bOutAsk = std::strncmp(Past, ",\"ask\":true", 11) == 0;
	if (bOutHalt) *bOutHalt = std::strncmp(Past, ",\"halt\":true", 12) == 0;
	return T;
}

bool FLandLive::Stuck(double Secs) const
{
	const double From = CallFrom.load();
	return From > 0.0 && FPlatformTime::Seconds() - From > Secs;
}

void FLandLive::Stop()
{
	bStopping.store(true);
	if (Wake) Wake->Trigger();
}

void FLandLive::Close()
{
	if (!Thread)
	{
		return;
	}
	Stop();
	Thread->WaitForCompletion();
	delete Thread;
	Thread = nullptr;
}

uint32 FLandLive::Run()
{
	// The rules engine is made, used and let go on this thread alone.
	TUniquePtr<FRulesHost> Host = MakeUnique<FRulesHost>();
	if (!Host->IsAvailable())
	{
		Fail(TEXT("this build has no engine to run the land rules on"));
		return 1;
	}
	FString Error;
	const FString Bundle = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Rules"), TEXT("land-rules.js"));
	if (!Host->LoadScript(Bundle, Error))
	{
		Fail(FString::Printf(TEXT("the land rules (Content/Rules/land-rules.js) did not load: %s. Run Tools/build_land_rules.sh."), *Error));
		return 1;
	}
	// (each rifle figure drawn as its whole platoon, about 2,000 men in Normandy, only when asked: the Mac draws that many
	// at 8 to 20 frames a second until the crowd is skinned on the graphics chip (the Mac builds thread, 22 November
	// 06:36Z); sections, about 700, are smooth. Brian's rule: as many as the Mac draws smoothly, the ratio said)
	const bool bPlatoons = FParse::Param(FCommandLine::Get(), TEXT("TheaterLandPlatoons"));
	// (the player's battle rules, read as the battle was asked for (Start); the bocage, tanks without cutters crossing
	// hedges only at gaps, only when asked while the tactics thread finishes it)
	const bool bBocage = FParse::Param(FCommandLine::Get(), TEXT("TheaterLandBocage"));
	const FString Options = FString::Printf(TEXT("{\"me\":%s,\"setup\":%s,\"platoons\":%s,\"bocage\":%s%s}"), Me.IsEmpty() ? TEXT("null") : *Quoted(Me),
		bSetup ? TEXT("true") : TEXT("false"), bPlatoons ? TEXT("true") : TEXT("false"), bBocage ? TEXT("true") : TEXT("false"), *Switches);
	UE_LOG(LogTheater, Display, TEXT("Land battle (live): the battle's rules %s"), *Options);
	// (a campaign battle from its ticket: the campaign's look answer as it stands, the same options beside it)
	const bool bTicket = !Ticket.IsEmpty();
	const FString Arguments = bTicket ? FString::Printf(TEXT("[%s,%s]"), *Ticket, *Options)
		: FString::Printf(TEXT("[%s,%s,%s]"), *Quoted(Key), Seed > 0 ? *FString::FromInt(Seed) : TEXT("null"), *Options);
	FString Header;
	const double Opened = FPlatformTime::Seconds();
	if (!Host->Call(bTicket ? TEXT("landStartTicket") : TEXT("landStart"), Arguments, Header, Error) || !Header.StartsWith(TEXT("{")))
	{
		Fail(bTicket ? FString::Printf(TEXT("TC.landStartTicket (a campaign battle, %d KB of ticket) failed: %s"), Ticket.Len() / 1024, *Error)
			: FString::Printf(TEXT("TC.landStart(%s) failed: %s"), *Key, *Error));
		return 1;
	}
	UE_LOG(LogTheater, Display, TEXT("Land battle (live): %s opened in %.0f ms (%d KB), the player %s%s"), *Key, (FPlatformTime::Seconds() - Opened) * 1000.0,
		Header.Len() / 1024, Me.IsEmpty() ? TEXT("watching") : *Me, bSetup ? TEXT(", deploying first") : TEXT(""));
	{
		const FTCHARToUTF8 Narrow(*Header);
		FScopeLock Hold(&HeaderGate);
		HeaderText.assign(Narrow.Get(), static_cast<size_t>(Narrow.Length()));
		bHeaderReady = true;
	}

	// The first piece is the men as they stand (every track first seen), fought or not; then the rules are kept ahead.
	// The clock waits for the 3D field's hedges (Field), or 20 s.
	// (asked only once a step of theirs is due: LandLivePace. "-TheaterLandEmptyPieces": as before, to measure)
	const bool bEmptyPieces = FParse::Param(FCommandLine::Get(), TEXT("TheaterLandEmptyPieces"));
	bool bNeedPiece = true;
	bool bDeploying = bSetup;
	// (after the break, release 2 `pursue`: the player who won is asked and the rules fight nothing more until he
	// answers, so no more is asked of them; an order they take while he is asked is his answer)
	bool bAsked = false;
	// (the way past a quiet stretch, release 2 `quickpass`: the scout under way, and how far he has seen; one who can see no
	// further, or whose word no longer holds because an order was taken, sends nothing more)
	int32 Scout = 0;
	double Seen = 0.0;
	bool bScoutDone = false;
	// (the chief of staff, release 2 `opening`: his last word, whether he has more to think about at once, whether he may be
	// asked, the battle time he last was at, and until when he rests)
	std::string Counsel;
	bool bThinking = false, bCounsel = true;
	double CounselAt = -1.0, RestTo = 0.0;
	const double HeaderAt = FPlatformTime::Seconds();
	// (tc.Speed.WideStride: how many steps at a time the drawn men are moved on)
	LandLivePace::Stride Stride;
	while (!bStopping.load())
	{
		bool bDidSomething = false;
		FRequest Asked;
		while (Requests.Dequeue(Asked))
		{
			FString Reply;
			FAnswer A;
			A.Kind = Asked.Kind;
			A.Asked = Asked.Asked;
			CallFrom.store(FPlatformTime::Seconds());
			A.bOk = Host->Call(Asked.Function, Asked.Arguments, Reply, Error) && Reply.Contains(TEXT("\"ok\":true"));
			CallFrom.store(0.0);
			if (!A.bOk)
			{
				A.Why = FieldText(Reply, TEXT("why"));
				if (A.Why.IsEmpty() && !Error.IsEmpty()) A.Why = Error;
			}
			// (an order taken may carry a word with it: a block held by an enemy on top of it pulls out only slowly, AI-8)
			else if (Asked.Kind == TEXT("order"))
			{
				A.Why = FieldText(Reply, TEXT("note"));
			}
			else
			{
				// (a yes with a word to it: a draw-up that left some where they are dug in, or stood them a way off)
				A.Note = FieldText(Reply, TEXT("note"));
			}
			// (a block placed stands its men again: the next piece starts them afresh; begun, the clock runs)
			if (A.bOk && (Asked.Kind == TEXT("place") || Asked.Kind == TEXT("drawup"))) bNeedPiece = true;
			if (A.bOk && Asked.Kind == TEXT("begin")) { bDeploying = false; bNeedPiece = true; }
			if (A.bOk && Asked.Kind == TEXT("order") && bAsked) { bAsked = false; bNeedPiece = true; }
			if (Asked.Kind == TEXT("order")) bScoutDone = true;
			// (the hedges in, the blocks on their lines hide: their men stand again; given or not, the clock may run)
			if (Asked.Kind == TEXT("hedges"))
			{
				bFieldIn.store(true);
				if (A.bOk) bNeedPiece = true;
				UE_LOG(LogTheater, Display, TEXT("Land battle (live): the field's hedges %s the rules (%s)"), A.bOk ? TEXT("handed to") : TEXT("not taken by"), *Reply.Left(80));
			}
			Replies.Enqueue(MoveTemp(A));
			bDidSomething = true;
		}
		const double Target = WantT.load() + AheadT.load();
		const double Now = FoughtT.load();
		const bool bFieldWait = !bFieldIn.load() && FPlatformTime::Seconds() - HeaderAt < 20.0;
		const bool bMayFight = !bDeploying && !bFieldWait && !bOver.load() && !bAsked;
		// (release 2, `quickpass`: while the scout is out the battle stands, and he goes on five battle seconds a call)
		const int32 Out = bMayFight ? ScoutOn.load() : 0;
		if (Out != 0 && !bNeedPiece)
		{
			if (Out != Scout)
			{
				Scout = Out;
				Seen = Now;
				bScoutDone = false;
				ScoutAt.store(Now);
				ScoutSet.store(Out);
			}
			if (!bScoutDone)
			{
				FString Word;
				CallFrom.store(FPlatformTime::Seconds());
				const bool bSeen = Host->Call(TEXT("landScout"), FString::Printf(TEXT("[%.3f]"), Seen + 5.0), Word, Error);
				CallFrom.store(0.0);
				const FTCHARToUTF8 Narrow(*Word);
				FScouted Piece;
				Piece.Scout = Scout;
				Piece.Delta.assign(Narrow.Get(), static_cast<size_t>(Narrow.Length()));
				bool bLast = false, bAsk = false;
				const double T = bSeen ? TimeOf(Piece.Delta, bLast, bAsk, &Piece.bHalt) : -1.0;
				if (T < 0.0)
				{
					// (the battle itself is as it was: the quiet is then run fast, as without him)
					UE_LOG(LogTheater, Warning, TEXT("Land battle (live): TC.landScout failed at %.1f s: %s"), Seen, *Error);
				}
				bScoutDone = T <= Seen || Piece.bHalt;
				Seen = FMath::Max(Seen, T);
				if (T >= 0.0) Scouted.Enqueue(MoveTemp(Piece));
				continue;
			}
		}
		// (told to fight on with nobody drawn: twenty battle seconds a call, for nothing he orders comes meanwhile)
		const double Pass = PassT.load();
		const bool bUnseen = bMayFight && Pass > Now + 0.05;
		const bool bBehind = bUnseen || (bMayFight && Out == 0 && LandLivePace::Due(Now, Target, bEmptyPieces));
		if (bNeedPiece || bBehind)
		{
			// At most half a battle second a call, so orders given meanwhile wait no longer than that.
			const double To = bUnseen ? FMath::Min(Pass, Now + 20.0) : bBehind ? LandLivePace::To(Now, Target) : Now;
			const TCHAR* const Function = bUnseen ? TEXT("landPass") : TEXT("landTo");
			FString Answer;
			const double Began = FPlatformTime::Seconds();
			CallFrom.store(Began);
			const int32 Steps = Stride.Next(RoomT.load(), bWideAlways.load());
			// (a stretch fought unseen moves no men, so it takes no stride)
			const bool bStepped = Host->Call(Function, bUnseen ? FString::Printf(TEXT("[%.3f]"), To)
				: Steps > 1 ? FString::Printf(TEXT("[%.3f,50,%d]"), To, Steps) : FString::Printf(TEXT("[%.3f,50]"), To), Answer, Error);
			CallFrom.store(0.0);
			if (!bStepped)
			{
				Fail(FString::Printf(TEXT("TC.%s failed at %.1f s: %s"), Function, Now, *Error));
				break;
			}
			const double Ms = (FPlatformTime::Seconds() - Began) * 1000.0;
			LastStepMs.store(Ms);
			if (Ms > MostStepMs.load()) MostStepMs.store(Ms);
			const FTCHARToUTF8 Narrow(*Answer);
			std::string Delta(Narrow.Get(), static_cast<size_t>(Narrow.Length()));
			bool bLast = false, bAsk = false;
			const double T = TimeOf(Delta, bLast, bAsk);
			if (T < 0.0)
			{
				Fail(FString::Printf(TEXT("TC.%s's answer is not a delta"), Function));
				break;
			}
			if (bLast)
			{
				// (the result as the campaign takes it, kept for its hand-back, TC.battleSettleLand: before the last delta
				// goes, so the game thread that reads the end finds it)
				FString Over;
				bool bResult = Host->Call(TEXT("landResult"), TEXT("[]"), Over, Error) && Over.StartsWith(TEXT("{"));
				if (!bResult)
				{
					bResult = Host->Call(TEXT("landResult"), TEXT("[]"), Over, Error) && Over.StartsWith(TEXT("{"));
				}
				if (!bResult)
				{
					// (SCREEN-9: fought to its end, but its result could not be had: the battle is taken as stopped here, as any
					// failure of the rules is, never shown as a normal end whose result then books nothing)
					Fail(FString::Printf(TEXT("TC.landResult failed at the end (%.1f s): %s"), T, *Error));
					break;
				}
				FScopeLock Hold(&HeaderGate);
				ResultJson = Over;
			}
			if (!bUnseen)
			{
				Stride.Took(Ms, T - Now); // (what the watched fight takes: a stretch unseen is a fortieth of it)
				SecondStepMs.store(Stride.Ms);
				StrideT.store(Steps);
			}
			Deltas.Enqueue(MoveTemp(Delta));
			FoughtT.store(T);
			if (bLast) bOver.store(true);
			bAsked = bAsk;
			bNeedPiece = false;
			// (there, or no further to be had: the men stand again in the next piece asked for)
			if (bUnseen && (T >= Pass - 0.05 || T <= Now || bLast || bAsk)) PassT.store(-1.0);
			bDidSomething = true;
		}
		// (release 2, `opening`: nothing to fight and nothing asked: the chief of staff thinks on, sixty steps of a copy at a
		// time, so that an order or the next step waits no longer than that, and rests half as long as each piece took, for the
		// Mac has no fan; with nothing more to think about he is asked again once the battle has gone on)
		if (!bDidSomething && bMayFight && Out == 0 && bCounsel && bThink.load() && FPlatformTime::Seconds() >= RestTo && (bThinking || FMath::Abs(FoughtT.load() - CounselAt) >= 0.5))
		{
			FString Word;
			const double Began = FPlatformTime::Seconds();
			CounselAt = FoughtT.load();
			CallFrom.store(Began);
			const bool bAnswered = Host->Call(TEXT("landCounsel"), TEXT("[60]"), Word, Error);
			CallFrom.store(0.0);
			if (!bAnswered)
			{
				// (the battle itself is as it was: it goes on without him)
				UE_LOG(LogTheater, Warning, TEXT("Land battle (live): TC.landCounsel failed at %.1f s, and is not asked again: %s"), CounselAt, *Error);
				bCounsel = false;
			}
			bThinking = bAnswered && Word.Contains(TEXT("\"busy\":true"));
			RestTo = FPlatformTime::Seconds() + 0.5 * (FPlatformTime::Seconds() - Began);
			const FTCHARToUTF8 Narrow(*FieldText(Word, TEXT("note")));
			const std::string Said(Narrow.Get(), static_cast<size_t>(Narrow.Length()));
			if (Said != Counsel)
			{
				Counsel = Said;
				Openings.Enqueue(Said);
			}
		}
		if (!bDidSomething && Wake)
		{
			Wake->Wait(FTimespan::FromMilliseconds(5.0));
		}
	}
	FString Ignored;
	Host->Call(TEXT("landEnd"), TEXT("[]"), Ignored, Error);
	Host.Reset();
	return 0;
}
