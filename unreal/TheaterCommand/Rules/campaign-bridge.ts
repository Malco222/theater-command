// The doorway between the campaign rules and the Unreal game.
//
// The rules are the browser prototype's own (src/campaign). Nothing here decides anything about
// the war: it asks the rules, gives them the player's orders, and hands back plain pictures of
// the result as JSON. Tools/build_rules.sh bundles this file and everything it imports into
// Content/Rules/campaign-rules.js, which the game runs.
//
// The Unreal side calls these by name through a global object, TC:
//
//   TC.starts()                         -> { years: [{ year, title, from, note }], groups: [{ title, from, view, sides: [{ nat, name, blurb, aims }] }] }
//                                          (with the whole world on, `years` is September 1939 alone and `only` is the line that says so; else `only` is '')
//   TC.grand(from, seed, world)         -> { from, chart, beyond, nations: [{ nat, name, major, small, blurb, door, standing, corps, regions }], absent: [{ nat, name, years, line }] }: who can be led in the grand campaign from that month; 'door' is a far seat's own words under its blurb (a control they name is named as the 3D game names it), 'absent' the seats of other years, 'beyond' the line about the map this game is not on
//   TC.nationsBook(world)               -> [{ tag, name, adjective, colour, alignment }]: every country the rules know (the running campaign's, else a first day's on that chart)
//   TC.start({ human, from, view, seed }) -> view. view 'grand' is the grand campaign: history up to `from`, and free play after it
//   TC.save()                           -> { text }: the whole campaign as text
//   TC.peek(text)                       -> { human, name, date, open } for a saved campaign, or null
//   TC.peekChart(text)                  -> { chart: 'europe' | 'americas' | 'whole', now, fits, why }: the map a saved war was made on, whether this game can continue it, and the sentence to show when it cannot; null if the text is no save
//   TC.load(text)                       -> view, or null if the save cannot be read
//   TC.view()                           -> view
//   TC.reach([corpsId, ...])            -> { regions: [{ id, cost, attack, prev }], danger: [regionId, ...] }
//   TC.move([corpsId, ...], regionId)   -> { moved: [{ id, path }], note, view }: 'note' is the staff's word on the order ('' where the piece moving is the answer):
//                                          a march that carries on, two corps that would change places, or an island of the Pacific that has no room
//                                          for the corps sent ("Hong Kong has room for one division, about 15,000 men: you are sending 30,000.":
//                                          rulings 173(b) and 179(s), in men by the UI director's marks of 15:02Z 25 November 2026)
//   TC.previewAttack([corpsId, ...], regionId) -> the odds and the Battle Ticket, or null
//   TC.attack([corpsId, ...], regionId) -> { report, note, view }
//   TC.endMonth()                       -> { steps, headlines, events, fallen, ready, view }
//   TC.stance([corpsId, ...], posture)  -> view: stand, dig in ('dig') or fall back ('back') when attacked
//   TC.railReach([corpsId, ...])        -> { regions: [id, ...] } the picked corps could go to by rail
//   TC.rail([corpsId, ...], regionId)   -> { moved, view }
//   TC.province(regionId)               -> what a territory holds, and what the player can raise or build there
//                                          ('island' on the whole-world map: { room, line } for an island of the Pacific, its room in corps and the sentence that says so; null for other ground)
//   TC.raise(kind, regionId)            -> { ok, view }: orders a new corps
//   TC.fortify(regionId)                -> { ok, view }: orders the next level of fortification
//   TC.cancel(buildId)                  -> { ok, view }: takes back an order placed this month
//   TC.arsenal(regionId)                -> everything the player can order with that province in mind: corps, aircraft, ships and works
//   TC.order(key, regionId)             -> { ok, name, view }: places one of those orders
//   TC.ledger()                         -> the player's books: money in by source, upkeep by arm, what is left, every province's yield, what is on order
//   TC.declare(nation)                  -> { ok, view }: the player declares war. view.declare lists who it can be declared on
//   TC.diplomacy()                     -> the foreign office: the powers at war, every country at peace on the track, political capital
//   TC.court(nation)                    -> { ok, note, view }: courts a neutral
//   TC.warPlan(nation, regionId?)       -> { ok, lead, friends, lines }: what declaring war would mean, for the question asked first
//   TC.record(corpsId)                  -> one corps' service record: what it is, its honours, its diary
//   TC.school([corpsId, ...], go)       -> { ok, note, view }: sends them to the battle schools for the month (go true), or calls them back (release 2).
//                                          Each corps in the view carries school (at the schools now), schoolTo (the grade it would come back) and schoolWhy (why it cannot go, '' if it can)
//                                          and wear, how worn its uniforms look, 0.1 fresh to 1 after six weeks in the line (its battles' blocks carry the same)
//   TC.roll()                           -> the roll of honour and the memorial wall of the player's nation
//   TC.offers()                         -> { count, head, note, can, why, rows }: the formations offered out of the player's own corps, and the loans that have ended (a row with loan: true:
//                                          a regiment lent to a campaign, which its division awaits, goes home only if he lets it go) (the whole world; Rules/offers-look.ts)
//   TC.offerTake(ids | 'all')           -> { ok, taken, left, said, offers, view }: he takes those offers; TC.offerDecline(ids | 'all') -> { ok, declined, said, offers, view }

import { setTeams, TEAMS_RELEASE, teamsOn } from '../../../src/campaign/teams';
import { setTeamFire, teamFireOn } from '../../../src/campaign/teamfire';
import { DEFENCE, allied, atWar, bloc, byLorry, collapseScore, createGame, ensureSupply, fieldArmy, frontage, hostileUnits, keepSupply, limitAttackers, men, moveCost, railReach as railReachOf, litTracks, railReachFor, railSays, rideLines, storesEnd, whyNoRoom, whyNoTrain, whyNoTrainFor, weather as weatherNow, worksOf } from '../../../src/campaign/game';
import { FIELDS, MAX_TEAMS, RESEARCH, arrival, bureauCost, doctrineOf, inService, lead, monthsAhead, nextStep, stepsOf, teamsFree, teamsTotal } from '../../../src/campaign/research';
import type { Field, Skill } from '../../../src/campaign/types';
import { ARSENAL as arsenalBook, NO_MEN, airJoinsPlan, factoriesBuilt, joinsFleet, workLevel, yardLevel } from '../../../src/campaign/arsenal';
import { TECH as TECH_TREE, hasTech, idleTeams, techOf } from '../../../src/campaign/tech';
import { eliteOf, traitRule, traitRules, traitsOf, eliteRule } from '../../../src/campaign/traits';
import { commandOf, menWord, orderDepth, orderDesk, orderStaffCap, staffRunsDesk } from '../../../src/campaign/turn';
import * as everyRule from '../../../src/campaign/turn';
// (the air war's rules by name too: a rule a later version adds is used when the rules have it, and not missed when they have not)
import * as everyAirRule from '../../../src/campaign/air';
import { gunsAlone, homeAlarms, type HomeAlarm } from '../../../src/campaign/danger';
import { DEPTH, deskDef, deskRan, type DeskId } from '../../../src/campaign/depth';
import { deskRuns } from '../../../src/campaign/desks';
import { LEAGUE, leagueFounded, leagueMembers, type PathId } from '../../../src/campaign/league';
import { causeLine, causeRow, commonCause } from '../../../src/campaign/commoncause';
import { DIPLOMACY, TRACK, TRACK_LABEL, TRACK_PHRASE, canCourt, courtable, friendsOf, majorsOf, momentum, pcIncome, receptive, step, tradePartners } from '../../../src/campaign/diplomacy';
import { startGunsOnLoad } from '../../../src/campaign/airversion';
import {
  arsenalOffers, beginEve, beginHuman, canOrder, candidates, current, declarable, endEve, endHuman, humanUp, onEve, orderRebase, orderAttack, orderBuildCorps, orderArsenal, orderDeclare, whyNotDeclare, whyNotAttackWith,
  orderBuildFort, orderCancelBuild, orderMove, orderRail, orderStance, postureOf, previewAttack, reach, runTurnAI, stepAI,
  orderAir, orderAirBase, orderFleet, orderScuttle, fleetKeptByHand, handBackFleet, orderShadowFleet, stopShadowFleet, whyNotShadowFleet, orderMinesFleet, whyNotMinesFleet, orderTaskForce, releaseTaskForce, whyNotTaskForce, orderHoldRear, orderStandDown, whyNotRearguardOf, levelNow, orderLevel, orderLand, orderShip, previewLanding,
  depots, shippingLanes, previewAirOrder,
  townBuildings, orderBuilding, buildingTips, tradeLedger, orderTrade, orderEndTrade,
  fleetsInSight, wingsOfFleet,
  prizesOf, prizesOnMap, whyNotWreckPrize, orderWreck, whyNotBurnOrder, orderBurn, orderScorchPolicy,
  governmentOf, whyNotAppointMinister, orderAppoint, whyNotOrderDecree, orderDecree, whyNotSetAsideDirective, orderSetAside,
  manpowerOf, cabinetIsOff, orderCabinet, cabinetBillOf, callUpOf, officeIsSecure, orderOffice, orderEarlyClass, orderCallUp,
  promiseTargetsOf, promiseTermsOf, whyNotOrderPromise, orderPromise, whyNotTakeBackPromise, orderTakeBack, whyNotStandByGeneral, orderStandBy, orderSack,
  townSiege, siegesInSight, whyNotGarrisonTown, orderGarrison, whyNotLeaveTown, orderTakeField, apForOrders, whyNotStormTown, stormOutlook, orderStorm, marchOutlook, orderTake, stormCandidates, stormChoice, verdictOf, whyNotGate, gateQuestion, orderGate, gateLeft, whyNotOrder, whyNotOrderGarrison, garrisonLine, whyNotSallyOut, sallyOutlook, orderSally,
  sight, secretService, orderRecruitAgent, orderSendAgent, orderAgentMission, orderRetireAgent, orderFog, whyNotSendAgent, orderArrest, whyNotArrestAgent, orderTurn, whyNotTurnAgent,
  lastAct, standings, orderDomination, orderKeepPeace, whyNotOrderDomination,
  orderBureau, orderTeams, techTree, orderResearch, orderStopResearch, whyNotOrderResearch, orderAssign, orderPromote, orderRelieve, orderSkill,
  invasions, previewDeclare, orderCourt, leagueInvites, leaguePartners, orderLeagueInvite, orderPath, paths, whyNotLeagueInvite,
  engineerJobs, orderBlowBridges, orderCutRailway, orderEngineers, orderStopWork, whyNotBlowBridges, whyNotCutRailway,
} from '../../../src/campaign/turn';
import { jobLine, type JobKind } from '../../../src/campaign/engineers';
import { BUDGET, PRODUCTION, budgeted, canRaise, corpsUpkeep, fortCost, income, isHome, ledger as ledgerOf, needsOf, orderCorps, provinceYield } from '../../../src/campaign/economy';
import { PRIZES, type PrizeKind, type ScorchPolicy } from '../../../src/campaign/prizes';
import { COMMAND, SKILLS, corpsOf, fit, generalOf, rankOf, vacant, waiting, whyNotAssign, whyNotPromote, xpToNext } from '../../../src/campaign/commanders';
import { STORIES, awardTitle, citation, designation, diaryText, fameOf, grade, honourDef, honoursOf, isGuards, stat, takeOver } from '../../../src/campaign/stories';
import { KIND, MEN_PER_DIV, TERRAIN_DEF } from '../../../src/campaign/types';
import { MANPOWER, men1000, menLeft, menScale } from '../../../src/campaign/manpower';
import { foldCardLines, foldCardWords } from '../../../src/campaign/fold';
import { arsenalTop } from '../../../src/campaign/rifles';
import { GOALS, GOAL_KEYS, GOAL_NAME, adoptGoals, goalBarred, goalChecks, goalEnds, goalOf, goalState, goalWhen, judgeGoals, openGoals, type GoalCheck, type GoalKey, type GoalState } from '../../../src/campaign/goals';
import { isOpen, startOpen } from '../../../src/campaign/staff';
import { airPiece } from '../../../src/campaign/airversion';
import { customCalls, customRules } from './custom-bridge';
import { KEEP_REPORTS, KEEP_SEA, crossesToWhole, loadGame, peekSave, saveChart, saveGame } from '../../../src/campaign/save';
import { ashoreSays } from '../../../src/campaign/ashore';
import { guardSays } from '../../../src/campaign/guard';
import { carried, gunsByResearchOn, setGunsByResearch } from '../../../src/campaign/support';
import { realLuckOn, setRealLuck } from '../../../src/campaign/realluck';
import { setTankStand, setTankWorth, tankStandOn, tankWorthOn } from '../../../src/campaign/tankcard';
import { briefTicket } from '../../../src/campaign/facing';
import { seatLeftOpen, type SeatOpen } from '../../../src/campaign/seat';
import { guardMen, guardOf, garrisonOf, previewSally, salliers } from '../../../src/campaign/siege';
import { GROUND, groundRules, groundSays } from '../../../src/campaign/ground';
import { blocked, bridgeDown, crossingsOf, riverBetween, riverName, riverNotes, riversOf } from '../../../src/campaign/rivers';
import { cutRail, railCut, railLinks, railNote, railsAt, ruinedAt, workingFactories, type RailCause } from '../../../src/campaign/rails';
import { INTEL as SERVICE, agentAt, corpsKnown, cutSays, cutsKnown, layNetwork, orderSecretWar, photographedNow } from '../../../src/campaign/intel';
import { GRADE_PIPS, LIES, anyonesGuess, bandWords, ghostGrade, ghostShare, ghostSource, ghostsOf, liesOn, reportView, setLiesRule } from '../../../src/campaign/spyreport';
import { paperCost, paperName, papersFor, papersOn, patrolTip, patrolsOn, patrolsOut, pressOf, pressWords, prisonersOn, readPaper, readsPaper, sendPatrol, setPapersRule, setPatrolsRule, setPrisonersRule, whyNoPaper, whyNoPatrol } from '../../../src/campaign/spychecks';
import { enemyDummyHelp, setStaffDummy, staffDummyOn } from '../../../src/campaign/staffdummy';
import { setStaffChecks, staffChecksOn } from '../../../src/campaign/staffchecks';
import { retoolsHelp, setStaffRetools, staffRetoolsOn } from '../../../src/campaign/staffretools';
import { setStaffFog, staffFogOn } from '../../../src/campaign/staffknows';
import { openingsOn, setOpenings } from '../../../src/campaign/opening';
import { capturedHelp, capturedOn, ordersView, ordersWonLine, setCaptured } from '../../../src/campaign/captured';
import { foreseenHelp, foreseenLine, foreseenOn, setForeseen } from '../../../src/campaign/foreseen';
import { setStaffCards, staffCardsOn } from '../../../src/campaign/staffcards';
import { setStaffSpies, staffSpiesOn } from '../../../src/campaign/spystaff';
import { quietList, quietPlacesAt, quietView, endSilence, hush, setSilenceRule, silenceOn, silenceText, whyNotHush } from '../../../src/campaign/radiosilence';
import { closeLine, escapeOn, escapeView, lineCost, lineOpen, lineText, openLine, setEscapeRule, whyNotLine } from '../../../src/campaign/escapelines';
import { armPartisans, armsCost, armsOn, buildDummy, dummyCost, dummyOn, opsView, setArmsRule, setDummyRule, setSwapRule, swapAgent, swapOn, whyNotArm, whyNotDummy, whyNotSwap } from '../../../src/campaign/spyops';
import { SPYCRAFT, buildVans, coverOn, dropAgent, dropCost, dropOn, dropRiskPct, radioOn, setCoverRule, setDropRule, setRadio, setRadioRule, takeCover, vansCost, whyNotCover, whyNotDrop, whyNotRadio, whyNotVans, type Cover, type Radio } from '../../../src/campaign/spycraft';
import { secretWarOn, secretWarSettable } from '../../../src/campaign/secretwar';
import { adrift, baseTargets, cutOff, cutOffHomeTip, cutOffLine, struckLine, bookBaseOf, fleetReach, harbourFor, landingTargets, passageWhy, safeHarbour, seaAt as seaUnder, seaReading, seekOnceOn, setSeekOnce, beatReachOn, setBeatReach, voyageMonths, whyNotLand, whyNotShip, whyNotShipAll } from '../../../src/campaign/navy';
import { gateBar, gateSpot, gateViews } from '../../../src/campaign/gates';
import { armyHolds, armyRound, armyStands, atFront, frontIdle, heldArmies, holdArmy, holdRear, nextArmy, rearToPost, releaseHolds, roundCount, roundQuestion, roundWords, settleStands, standArmy, wokenArmies } from '../../../src/campaign/round';
import { AIR, MISSION, SHIP_AIR_TIP, airRange, airTargets, fightersOver, flakGuns, forecastAir, gunsAt as gunsRound, gunsStop, km as airKm, moveTargets, noneSeen, overOcean, seenAgo, skyOver, standingGuns, whyNotMission } from '../../../src/campaign/air';
import type { AirMission, Stance } from '../../../src/campaign/types';
import { DIFFICULTY } from '../../../src/campaign/difficulty';
import { airAct, airPage, crewRollOn, setCrewRoll } from '../../../src/campaign/airpages';
import type { FoughtAir } from '../../../src/campaign/airfought';
import { strafedLine } from '../../../src/campaign/strafers';
import type { FieldBill } from '../../../src/campaign/game';
import { battleCalls } from './battle-bridge';
import { nearMoves, type NearArrow } from './near-moves'; // (release 2, the enemy's month near you)
import { scrambleCalls } from './scramble-demo'; // (release 2, the scramble offer's stand-in: a demonstration, nothing booked)
import { formationOffers, whyNotAnswerOffers, type RowOffer } from '../../../src/campaign/turn';
import { DIV_WORD, askDecline, askForm, asideLines, cardRowOf, headOf, noteOf, offerCalls, offerLines, offersLook, type OffersLook } from './offers-look'; // (release 2, the whole world: formations offered out of the player's own corps, ruling B8)
import { fleetOptions, fleetView, orderBombard, orderEscort, orderFleetAttackNow, orderMerge, orderSplit, previewBombard, previewFleetAttack, whyNotSplit } from '../../../src/campaign/turn';
import { fleetAttackOn, setFleetAttack, whyNotFleetAttack } from '../../../src/campaign/fleetattack';
import { breakUp as breakCorps, breakUpOn, rejoin as rejoinCorps, rejoinTargets, setBreakUp, whyNotBreakUp, whyNotRejoin } from '../../../src/campaign/breakup';
import { setTaskForce, taskForceOn, taskLine } from '../../../src/campaign/taskforce';
import { fleetWhy, fleetWhyOn, setFleetWhy } from '../../../src/campaign/fleetwhy';
import { REARGUARD, isRearguard, rearBridgesOn, rearguardOn, setRearBridges, setRearguard } from '../../../src/campaign/rearguard';
import { setShadow, setShadowRelay, shadowLine, shadowOn, shadowRelayOn } from '../../../src/campaign/shadow';
import { mineLine, minesSeen, seaMinesOn, setSeaMines } from '../../../src/campaign/mines';
import { ATOM as ATOM_DATA, PACES as ATOM_PACES, armedAt as atomArmedAt, atomOn, atomView, finishWords as atomFinishWords, setAtom, type AtomView } from '../../../src/campaign/atom';
import type { AtomPace } from '../../../src/campaign/types';
import { anchorLine, carrierStrikeOn, setCarrierStrike, strikeHarbours, whyNotCarrierStrike } from '../../../src/campaign/harbourstrike';
import { rousedSet, rousedView, rousedWarLine, setRoused } from '../../../src/campaign/roused';
import { PARLEY, parleyAccept, parleyAsk, parleyHas, parleySet, parleyView, parleyWarLine, setParley } from '../../../src/campaign/parley';
import { TAKEN, setTaken, takenCard, takenRow, takenSet } from '../../../src/campaign/takenheld';
import { PACIFIC as PACIFIC_RULES, setShoreFree, shoreFreeSet } from '../../../src/campaign/pacific';
import { BERTHS, berthsSet, setBerths } from '../../../src/campaign/berths';
import { CUTOFF } from '../../../src/campaign/cutoff';
import { EXILE, exileSet, setExile } from '../../../src/campaign/exile';
import { WIDER, callWider, setWider, widerHint, widerSet, widerView, widerWords } from '../../../src/campaign/wider';
import { ROADS, roadsSet, seatGoals, seatLeftWords, seatOrder, seatView, setRoads } from '../../../src/campaign/roads';
import { setWingByDate, wingByDateOn } from '../../../src/campaign/carriers';
import { orderCarrierStrikeFleet } from '../../../src/campaign/turn';
import { galeLine, galeSeas, heavySeasOn, setHeavySeas } from '../../../src/campaign/heavyseas';
import { setVoyageLog, voyageLines, voyageOn } from '../../../src/campaign/voyage';
import { ownWaterOn, sailorsOn, setOwnWater, setSailors } from '../../../src/battle/sea/ticket';
import { bomberOf, fighterOf } from '../../../src/battle/air/doctrine';
import { PLANS, whyNoTechPlans } from '../../../src/campaign/plans';
import { oddsWord } from '../../../src/campaign/seaplan';
import { raidTargetsFor as raidStopsFor } from '../../../src/campaign/turn';
import { raidFogOn, skyKnown, switchRaidFog } from '../../../src/campaign/airfog';
import { cityOrders as ordersBook, inMonths as readyWhen, type CityOrders as CityBook } from '../../../src/campaign/orders';
import { inOrAt, townName } from '../../../src/campaign/towns';
import { aboutMonths, advanceMarches, enemyReach, farGround, farRoad, forgetMarch, marchMonths, marchOf, marchState, orderMarch, planMarch } from '../../../src/campaign/marches';
import { buildDoorOn, orderDoor, townsDoor } from '../../../src/campaign/doorwords';
import { markFor as markOfRules, monthCard as cardOfRules, monthMark, monthOrders, type CardFigure as RuleFigure, type CardTone, type MonthCard as RuleCard, type MonthMark } from '../../../src/campaign/monthcard';
import { keepsStores } from '../../../src/campaign/resources';
import { newsSide } from '../../../src/campaign/turn';
import { cancelAtomStrike, orderAtomMaking, orderAtomPace, orderAtomPause, orderAtomPlants, orderAtomSite, orderAtomStrike, whyNotAtomPlants, whyNotAtomStrike } from '../../../src/campaign/turn';
import { airWords, gunsOfThem, raidKindRows, shipsLose, type RaidKind, type RaidPlan, type RaidWay } from '../../../src/campaign/airwar';
import { fieldRepairView } from '../../../src/campaign/fieldstate';
import { orderScout as sendScout, previewRaid as weighRaid, previewDayNight as weighDayNight, joinOffers, orderJoinAll, orderSendBack, orderEvacuate, evePlan, orderEvePlan, orderCash, orderSeen, orderDrafts, orderSchool } from '../../../src/campaign/turn';
import { FIGHTERS } from '../../../src/campaign/fighters';
import { whyNotCash, drillTo, whyNoSchool, wearOf } from '../../../src/campaign/stories';
import { popular } from '../../../src/campaign/commanders';
import { afterCrossing, landingOpts, numberWord, seaOpenAt } from '../../../src/campaign/navy';
import { unfedAdvice } from '../../../src/campaign/unfedwords';
import { LANE_NO_STAFF, LANE_UNCOUNTED, laneCarries } from '../../../src/campaign/navy';
import { NAVY, subScene } from '../../../src/campaign/navy';
import { subSceneOf } from './sub-scene'; // D1 (ruling 241): the month's submarine scene, staged; look only
import { assess as assessFight, battleCost, chanceOn, headline, offersOn, setTrueReach, trueReach, trueReachSettable } from '../../../src/campaign/game';
// (Rules 84.2.6) Britain by the name the news gives her, every name's article where it follows a word, and a dominion's mother country.
import { ENGINEERS_ALONE, GUNS_ALONE, corpsNamed, gunsRule, handsUpIn, hasRoom, newsName, placeName, placed, theWords } from '../../../src/campaign/game';
import { CHART_NOW, answersOf, attachWorld, closedCountry, motherLine, patronOf, warWorkLeft } from '../../../src/campaign/world';
import { footingLine } from '../../../src/campaign/footing';
import { islandOf, refusedWhole, roomSays, stayBehind, swapOffer } from '../../../src/campaign/islands';
import { FAR_PATHS } from '../../../src/campaign/far-rows';
// (Release 2, Japan and the Pacific: ruling 201's two lines, read where the war between the alliances goes on after a great power's fall.)
import { warGoesOn } from '../../../src/campaign/domination';
import { atSea as fleetAtSea, shipCount as shipsIn } from '../../../src/campaign/navy';
import { fleetKnown as fleetKnownTo, fleetsSeen, seaPicture as seaPictureOf } from '../../../src/campaign/carriers';
import { arrivalWaitOf, FROMWAIT_ROW, fromWaitOn, setFromWait } from '../../../src/campaign/arrivalwaits';
import { airfieldsSeen, announcements, attackOutlook, turnsOnReport, openingForce, seatHeldBack, pocketAt, softenOptions, orderProbe, foldChoicesAt, orderFold, fieldworksLeft, rivalStaff, swapChoices, orderSwap, jointForce, whyNotAttack, corpsDetail, corpsKnownAs, fallenCapitalAt, flownRaids, knowledgeOf, nationsFallen, playerFell, playerLost, prize as prizeOfPlace, townIn, towns as townsOfMap, chanceAfterProbe } from '../../../src/campaign/turn';
import { STARTS } from './starts';
import grandData from '../../../data/campaign/grand.json';
// (the history book's dated arrivals, for the city panel's "Arriving" rows: the same rows game.ts reads as each month opens)
import setupBook from '../../../data/campaign/setup-1939.json';
import { turnToDate } from '../../../src/core/ticket';
import { TRADE as TRADE_RULES, dealsOf as tradeDealsOf, housesOf as tradeHousesOf, tradePath as tradePathOf, tradeRules as tradeIsOn, whyNoTrade as whyNoTradeWith } from '../../../src/campaign/trade';
import { CIVIC, GOVERNOR_KINDS, appointGovernor, bombedOn, buyShelter, buyYard, civicAdvice, civicLine, civicReady, civicSum as civicSumOf, gangsAt, governorName, governorOf, governorWord, governorsMost, governorsOf, governorsOn, growthOf, hasShelter, hasYard, hospitalNear, setBombed, setGovernors, setSettledTowns, setShelters, setTitles, setTownsGrow, setYards, settledTownsOn, sheltersOn, titlesOn, townMoney, townTitles, townsGrowOn, whyNotGovernor, whyNotShelter, whyNotYard, yardsOn } from '../../../src/campaign/buildings';
import type { GovernorKind } from '../../../src/campaign/buildings';
import { buildersSoldiersOn, evacTarget, evacWorksOn, evacsOf, evacuateWorks, railTownsOn, railWords, raiseWords, setBuildersSoldiers, setEvacWorks, setRailTowns, threatened, whyNotEvacuate } from '../../../src/campaign/railtowns';
import { addQueue, dropQueue, nextQueued, queueHeads, queueOf, queuedAt, queuedName, setTownQueue, townQueueOn, whyNotQueue } from '../../../src/campaign/townqueue';
import { cityDefences, cityDefencesOn, flakGroundOn, lightsAt, radarLays, setCityDefences, townWorksAt } from '../../../src/campaign/citydefences';
// (Rules 84.3.3) FIRST COMMAND: the first hour's ten staff notes, one list for both games.
import {
  BOMBING, CLOSING, FIRST_COMMAND, LESSONS, LESSON_DOOR, LESSON_GROUPS, LESSON_NAMES, LESSON_SETTING, MORE, MORE_LABEL, TIPS, allDone, bringBack, closingOwed,
  currentLesson, currentMore, doneCount, firstCommand, isDone, lessonDeed, lessonWords, lessonsAgain, lessonsOn, moreDeed, moreOpen, namedWords, notesWanted, pickupPlace,
  putAway, readNotebook, showAgain, siegeOf, waitingCount,
  type Deed, type Due, type Lesson, type Moment, type MoreDeed, type Notebook,
} from '../../../src/campaign/lessons';
import { cutThroughGuns } from '../../../src/campaign/rails';
import type { BattleReport, Build, Corps, Game, Kind, Nation, Posture, Region } from '../../../src/campaign/types';
import { seaWhat, seaWhere } from '../../../src/campaign/sea-words';
import { patrolLoss } from '../../../src/campaign/seapatrol';
import { bargainCalls } from './bargains-look';
import { bargainRules, heldOf, rowById, setBargains, setSplitSale, splitSaleOn, SPLIT } from '../../../src/campaign/bargains';
import { angerLine, closedLine, landJobs, occupiedPage, occupiedRoom, skyLandAct, skyLandRule, skyZones, squeezeOn, stationsSet, weatherOn as skyOn, weatherPage, weatherRoom } from './sky-land-pages';
import { breadOn, breadPage, breadRoom, hungerLine, stormBreadAct, stormBreadJobs, stormBreadRule, stormLine, stormRow, stormStep, stormTodo, stormWaitSet } from './storm-bread-pages';
import { WATCH, keepsWatch, orderWatch, setWatch, watchCost, watchOn, whyNoWatch } from '../../../src/campaign/watch';
import { SURPLUS, orderSurplus, setSurplus, surplusBuyer, surplusCount, surplusOffers, surplusOn, surplusOrders, type SurplusKind } from '../../../src/campaign/surplus';
import {
  CADRE, RUSH, REFILL, cancelRefill, orderRefill, orderRush, orderVetCorps, refillOn, refillTerms, rushLeft, rushOn, rushPrice, setRefill, setRush, setVetCadres,
  vetCadresOn, vetTerms, whyNoRefill, whyNoRush, whyNoVet,
  ARM_CARDS, ARM_WORDS, RETRAIN, SIZES, TRAITS, TRAIT_KEYS, cancelRetrain, orderRetrain, orderSizedCorps, orderTrait, orderVetSized, ownCorpsOn, retrainKinds, retrainOn,
  retrainTerms, setOwnCorps, setRetrain, setTraits, sizeTerms, traitOf, traitsOn, whyNoRetrain, whyNoSize, whyNoTrait,
  DIV_WORDS, HABITS, HAND_DOWN, battleGroupsOn, depotAt, groupLine, groupOf, habitMul, handDownOn, handDownPrice, lendTargets, lentCard, oldHabitsOn,
  orderCallBack, orderLend, setBattleGroups, setHandDown, setOldHabits, whyNoCallBack, whyNoLend,
} from '../../../src/campaign/unitcards';
import { columnsOn as columnsAreOn, columnsSettable, columnsView, setColumns } from '../../../src/campaign/columns';
import { nicknamesOn, setNicknames } from '../../../src/campaign/nicknames';
import { airNamesOn, setAirNames } from '../../../src/campaign/airnames';
import { markedOn, setMarked } from '../../../src/campaign/marked';
import { thePlace } from '../../../src/campaign/bombers';
import { kitLine, pressedOn, setPressed } from '../../../src/campaign/pressed';
import { diaryEntries, diaryOn, setDiary } from '../../../src/campaign/diary';
import { chanceWords as heldChanceWords, heldOn, heldRibbon, setHeld } from '../../../src/campaign/heldline';
import { ARMISTICE, armisticeArmyOn, setArmisticeArmy } from '../../../src/campaign/armistice';
import { setWorn, wornLine, wornOn, WORN } from '../../../src/campaign/wornout';
import { HOSP, hospOn, setHosp, woundedLine } from '../../../src/campaign/fieldhospitals';
import { interceptsOn, setIntercepts } from '../../../src/campaign/intercepts';
import { FIRES, burningAt, dumpFiresOn, setDumpFires } from '../../../src/campaign/dumpfires';
import { cancelDump, dumpPlaces, dumpPrice, dumpsOf, dumpsOn as dumpsAreOn, dumpsView, firstFront, frontsAt, logisticsSet, lorryPool, orderDump, poolOn as lorryPoolOn, setLogistics, setLorryFirst, shiftOn as lorryShiftOn, wagonsOn as wagonsAreOn, whyNoDump, LOGI, type LogisticsSwitch } from '../../../src/campaign/logistics';
import { railheads } from '../../../src/campaign/rails';
import { fuelMet, laneNotCounted } from '../../../src/campaign/resources';

let g: Game | null = null;
/** The player's nation, once it has been beaten. The war goes on with nobody at the controls. */
let fallenNation: string | null = null;

function game(): Game {
  if (!g) throw new Error('No campaign has been started');
  return g;
}

/** Where a nation stands with the player: own, ally, enemy or neutral. */
function standingOf(game: Game, nat: string): string {
  const me = game.human;
  if (!me) return 'neutral';
  if (nat === me) return 'own';
  if (atWar(game, me, nat)) return 'enemy';
  return allied(game, me, nat) ? 'ally' : 'neutral';
}

/** A corps of the player's as its card reads: its divisions, how it feels and how rested it is. Empty if the rules keep none. */
function cardOf(s: Game, c: Corps): Record<string, unknown> {
  try {
    const d = corpsDetail(s, c);
    const m = d.mood;
    const pts = (x: number): string => `${x >= 0 ? '+' : '\u2212'}${Math.max(1, Math.round(Math.abs(x) * 100))}`;
    return {
      mor: m.morale ?? -1, morWord: m.moraleWord, trend: m.trend, rest: m.rest, restWord: m.restWord, moodLine: m.line, restLine: m.restLine, resting: m.resting,
      why: m.why.slice(0, 6).map((w) => `${pts(w.delta)}  ${w.text}${w.earlier ? ' (last month)' : ''}`),
      service: d.service,
      // (Battle groups) the division lent to it stands last in its row, in its own arm
      dv: [...d.divisions, ...[lentCard(s, c)].filter((x): x is NonNullable<typeof x> => !!x)].map((x) => ({ name: x.short, full: x.name, kind: x.kind, str: x.str, men: x.men, stripes: x.stripes, grade: x.grade, hard: x.hardened })),
    };
  } catch {
    return {};
  }
}

/**
 * (release 1) What each arm is, for the bigger unit card: its weight in attack and in defence, what it is for, and
 * the ground it is at its best and its worst on. Every figure is read from the rules' own tables, so the card can
 * never promise what a battle will not deliver.
 */
function armsTable(s: Game): { kind: string; label: string; atk: number; def: number; role: string; good: string; poor: string }[] {
  const out: { kind: string; label: string; atk: number; def: number; role: string; good: string; poor: string }[] = [];
  try {
    const grand = groundRules(s), alone = gunsRule(s);
    const GROUNDS: [string, string][] = [['plains', 'open country'], ['desert', 'desert'], ['forest', 'forest'], ['hills', 'hills'], ['mountain', 'mountains'], ['marsh', 'marsh'], ['urban', 'cities']];
    const by = (m: number): string => `${m > 1 ? '+' : '−'}${Math.round(Math.abs(m - 1) * 100)}%`;
    const upTo = (x: number): string => `${Math.round(x * 100)}%`;
    const A = GROUND.arms;
    const roles: Record<string, string> = {
      inf: grand ? `Holds ground better than it takes it. With tanks beside it, it is worth up to ${upTo(A.infantry)} more.` : 'Holds ground better than it takes it.',
      mot: grand ? 'Infantry on wheels: quick off the roads, and it counts as the infantry tanks need beside them.' : 'Infantry on wheels: quick off the roads.',
      arm: grand ? `The hardest hitter there is. With infantry beside it, it is worth up to ${upTo(A.armour)} more; alone in a city or a forest it is worth less.` : 'The hardest hitter there is.',
      cav: 'Quick and light: for scouting and pursuit, not for a stand-up fight.',
      mtn: 'At home in hills and mountains, where everyone else struggles.',
      fort: 'A fortress garrison: it holds its works and does not march.',
      // (Rules 84.2.6; the design director's log b357.) Where guns never go forward alone, the card says so in the rules' sentence.
      art: grand ? `Massed guns. Against forts and dug-in troops, up to ${DEFENCE.frontage.guns} artillery corps join an attack without taking room on the roads, and their fire wears the works down.${alone ? ` ${GUNS_ALONE.split('. ')[0]}.` : ''}` : 'Massed guns.',
      eng: `Builds and breaches: bridges, fieldworks, minefields and railways. It is not there for its rifles.${alone ? ` ${ENGINEERS_ALONE.split('. ')[0]}.` : ''}`,
    };
    for (const kind of Object.keys(KIND) as (keyof typeof KIND)[]) {
      const k = KIND[kind];
      const good: string[] = [], poor: string[] = [];
      for (const [t, word] of GROUNDS) {
        let a = grand ? (GROUND.attack[kind] as Record<string, number> | undefined)?.[t] ?? 1 : 1;
        const d = grand ? (GROUND.defence[kind] as Record<string, number> | undefined)?.[t] ?? 1 : 1;
        const m = grand ? (GROUND.march[kind] as Record<string, number> | undefined)?.[t] ?? 0 : 0;
        // (the classic rule, in every campaign: tanks attack at 60% in mountain, city and marsh)
        if (kind === 'arm' && (t === 'mountain' || t === 'urban' || t === 'marsh')) a *= 0.6;
        if (a === 1 && d === 1 && !m) continue;
        const bits = [a !== 1 ? `attack ${by(a)}` : '', d !== 1 ? `defence ${by(d)}` : '', m ? 'slow to enter' : ''].filter(Boolean).join(', ');
        (a > 1 || d > 1 ? good : poor).push(`${word} (${bits})`);
      }
      if (kind === 'arm') good.unshift('open country and desert');
      if (grand && GROUND.steep.barred.includes(kind)) poor.push('the highest mountains (cannot enter)');
      out.push({ kind, label: k.label, atk: k.atk, def: k.def, role: roles[kind] ?? '', good: good.join('; '), poor: poor.join('; ') });
    }
  } catch { /* a card without its notes is still a card */ }
  return out;
}

/**
 * (release 1) The admiral's chart: how well the player's side has each sea searched (0 not searched, 1 thinly: a
 * fleet there would be reported, 2 well: it would be identified, 3 in full view, where this game keeps no fog at
 * sea), and old sightings: enemy ships that were found at sea in the last three months and are lost again, each
 * with the sea they were last seen in and how many months ago. The last sighting of each enemy fleet is kept with
 * the game, as a flag.
 */
function chartOf(s: Game): { seas: number[]; old: { zone: number; nat: string; months: number }[] } {
  const seas: number[] = [], old: { zone: number; nat: string; months: number }[] = [];
  try {
    const me = s.human;
    if (!me || !s.nations[me]?.alive) return { seas, old };
    for (const z of s.seas) {
      const p = seaPictureOf(s, z.id, me);
      seas[z.id] = p.word.startsWith('In full view') ? 3 : p.search >= p.needFind ? 2 : p.search >= p.needReport ? 1 : 0;
    }
    const live = new Set<string>();
    for (const f of s.fleets) {
      const key = `sight:${f.id}`;
      if (!shipsIn(f.ships) || !atWar(s, f.nat, me)) continue;
      live.add(key);
      const known = fleetKnownTo(s, f, me);
      if (known !== 'none') {
        // (found: at sea it is on the chart as a piece; in harbour there is nothing to look for)
        if (fleetAtSea(f)) s.flags[key] = s.turn * 1000 + f.zone; else delete s.flags[key];
        continue;
      }
      const at = s.flags[key];
      if (at === undefined) continue;
      const months = s.turn - Math.floor(at / 1000);
      if (months > 3) { delete s.flags[key]; continue; }
      if (months >= 1 && s.seas[at % 1000]) old.push({ zone: at % 1000, nat: f.nat, months });
    }
    // (a fleet that is no more, or no longer an enemy's, leaves no sighting)
    for (const key of Object.keys(s.flags)) if (key.startsWith('sight:') && !live.has(key)) delete s.flags[key];
  } catch { /* a chart that cannot be drawn is left blank */ }
  return { seas, old };
}

/** What taking a place is worth, in a sentence; nothing where it is worth nothing (bare ground, or a scenario that keeps no money). */
function prizeLine(s: Game, region: number): string {
  const z = prizeOfPlace(s, region);
  return z && (z.income > 0 || z.incomeNow > 0 || z.vp > 0 || z.factories > 0 || z.oil > 0 || z.capitalOf || z.frees) ? z.line : '';
}

/**
 * (The whole-world map, cutoff.ts.) Said on the card the player sends troops from, where his stores would not follow
 * them: beyond Europe they go only so far by road.
 */
function hungryLine(s: Game, region: number): string {
  try {
    const r = s.regions[region];
    if (!s.human || !r || !s.nations[s.human].atWar.length) return '';
    ensureSupply(s);
    if (!storesEnd(s, s.human, r)) return '';
    return `No supplies would reach you at ${r.name}: on this ground lorries carry them ${numberWord(byLorry(r, s.human))} provinces past the last railway or port${r.overseas ? `, and a depot no ship reaches feeds only its own country's ground and ${CUTOFF.depot === 1 ? 'one province' : `${numberWord(CUTOFF.depot)} provinces`} past the border, while its stores last` : ''}.`;
  } catch { return ''; }
}
/** What taking a place is worth, and that no supplies would follow, where they would not: the card's own line. */
const cardPrize = (s: Game, region: number): string => [prizeLine(s, region), hungryLine(s, region)].filter(Boolean).join(' ');

/** The picture of the war the game draws. */
/**
 * (Rulings 153, 159, 163 and 169.) The player's agents as pieces on the map, each with what its card says: where it
 * is, what it is doing, the chance it is caught this month, the armies it has in sight, and the work it can be given
 * there with the odds and the reason for any it cannot. Every sentence is the rules' own. `stuck` is the rules' reason
 * why it cannot be sent anywhere now (in training, on the road, not his month), or empty. `marks` are the places where
 * one of his agents was caught this month: the secret war is settled as his month opens, so the note carries this month.
 */
function agentsOnMap(s: Game, up: boolean) {
  type Work = { id: string; label: string; text: string; why: string; ok: boolean; now: boolean; caught: number; success: number; act: string };
  type Seen = { region: number; name: string; nat: string; corps: number; divs: number };
  type Piece = { id: number; name: string; rank: string; skill: number; ranks: number; xp: number; next: number; toward: string; region: number; where: string; host: string; hostName: string;
    abroad: boolean; atWork: boolean; wait: number; mission: string; doing: string; status: string; caught: number; rest: number; stuck: string; home: string; will: string; work: Work[]; sees: Seen[];
    // (Release 2, spycraft.ts) The agent's cover and wireless, each choice with its act; the vans where the agent stands; a night drop's landing.
    cover: string; covers: Craft[]; radio: string; radios: Craft[]; vans: boolean; landing: number };
  type Craft = { id: string; label: string; text: string; why: string; ok: boolean; now: boolean; act: string };
  const none = { agents: [] as Piece[], agentMarks: [] as { region: number; text: string }[] };
  try {
    const room = pictureSpies(s);
    if (!room) return none;
    const live = up && !onEve(s);
    const pct100 = (x: number) => Math.round(x * 100);
    const home = room.threat.foes.length ? `This month the chance of an enemy strike at home is ${pct(room.threat.chance)}, with ${room.threat.guards === 1 ? 'one agent' : `${inWords(room.threat.guards)} agents`} on guard.` : 'No enemy service is working against you at home this month.';
    // (The UI director, 22 November, release 2: the card lists the work in force, then the work that can be done where
    // the agent stands, then the rest; it has room for six, and the rest are in the room.)
    const firstUp = (m: { ok: boolean; now: boolean }): number => (m.now ? 0 : m.ok ? 1 : 2);
    return {
      agents: room.agents.map((a): Piece => ({
        id: a.id, name: a.name, rank: a.rank, skill: a.skill, ranks: SERVICE.agents.ranks.length, xp: a.xp, next: a.next ?? 0, toward: a.next !== null ? SERVICE.agents.ranks[a.skill] ?? '' : '',
        region: a.reg, where: a.where, host: a.host, hostName: s.nations[a.host]?.name ?? a.host,
        abroad: a.abroad, atWork: a.atWork, wait: a.wait, mission: a.mission, doing: a.doing,
        // (the room's status line without its place, "watching and reporting": the card says it after the place)
        status: a.status, caught: pct100(a.caught), rest: a.rest,
        // (Release 2, spycraft.ts: an agent dropped or on a press pass this month moves on next month; the rules say so here too.)
        stuck: !live || !a.atWork || s.intel.agents.some((x) => x.id === a.id && x.came === s.turn) ? whyNotSendAgent(s, a.id, a.reg) ?? '' : '',
        home: a.abroad ? '' : home,
        // (what the work he will take up is, in the rules' words: for the card of an agent still on the road)
        will: a.missions.find((m) => m.id === a.mission)?.text ?? '',
        work: [...a.missions].filter((m) => m.ok || m.now || !WORK_NEVER.test(m.why)).sort((x, y) => firstUp(x) - firstUp(y)).map((m) => ({ id: m.id, label: m.label, text: m.text, why: m.why, ok: live && m.ok && !m.now, now: m.now, caught: pct100(m.caught), success: m.success === null ? -1 : pct100(m.success), act: `spy:mission:${a.id}:${m.id}` })),
        sees: a.sees.map((x) => ({ region: x.reg, name: s.regions[x.reg]?.name ?? '', nat: x.nat, corps: x.corps, divs: Math.round(x.divs) })),
        cover: a.cover ?? '', radio: a.radio ?? '', vans: !!a.vans, landing: pct100(a.landing ?? 0),
        covers: (a.covers ?? []).map((c) => ({ id: c.id, label: c.label, text: c.text, why: c.why, ok: live && c.ok && !c.now, now: c.now, act: `spy:cover:${a.id}:${c.id}` })),
        radios: (a.radios ?? []).map((c) => ({ id: c.id, label: c.label, text: c.text, why: c.why, ok: live && c.ok && !c.now, now: c.now, act: `spy:radio:${a.id}:${c.id}` })),
      })),
      agentMarks: room.notes.filter((n) => n.what === 'caught' && n.turn === s.turn).map((n) => ({ region: n.reg, text: theWords(n.text) })),
    };
  } catch { return none; }
}

/**
 * (Release 2, the spies thread of 24 November 2026: Brian played and saw no spies.) The enemy agents his hunters have
 * uncovered on his ground and not yet arrested or turned, as pieces on the map in their country's colours: the agent's
 * number, whose it is, where it stands, whether it is a watcher, and the room's sentence for the pointer. A press on
 * one opens THE SECRET SERVICE, where it is arrested or turned. `spiesWaiting` is the number on the SPIES door: those
 * agents, and his own agents newly at work this month (none while his staff runs the secret service).
 */
function foesOnMap(s: Game) {
  type Foe = { id: number; nat: string; region: number; watch: boolean; text: string };
  const none = { foeAgents: [] as Foe[], spiesWaiting: 0 };
  try {
    const room = pictureSpies(s);
    if (!room) return none;
    const found = room.found ?? [];
    const fresh = room.agents.filter((a) => a.atWork && s.intel.agents.find((x) => x.id === a.id)?.ready === s.turn).length;
    let staffed = false;
    try { staffed = staffRunsDesk(s, 'spies'); } catch { staffed = false; }
    return {
      foeAgents: found.map((f): Foe => ({ id: f.id, nat: f.nat, region: f.reg, watch: f.watch, text: theWords(`${f.text}. ${f.then}`) })),
      spiesWaiting: staffed ? 0 : found.length + fresh,
    };
  } catch { return none; }
}

/** (Ruling 163.) Why the player's agent cannot be sent to this province, in the rules' words; empty where he can go. */
function agentWhy(id: number, region: number) {
  // (Release 2, spycraft.ts: with night drops on, also why the agent cannot be dropped there, empty where it can, and the price.)
  try {
    const s = game();
    const drop = dropOn(s) && s.human ? { dropOn: true, dropWhy: whyNotDrop(s, s.human, id, region) ?? '', dropCost: dropCost(), dropRisk: dropRiskPct() } : { dropOn: false, dropWhy: '', dropCost: 0, dropRisk: 0 };
    return { why: whyNotSendAgent(s, id, region) ?? '', ...drop };
  } catch { return { why: '', dropOn: false, dropWhy: '', dropCost: 0, dropRisk: 0 }; }
}

/**
 * (For the photographer only: no start has an agent, and the piece needs its pictures.) Recruits an agent by the
 * rules' own order and sets him at work in a province at once, watching abroad or on guard at home; with `mission`
 * his work there is set by the rules' own order where they allow it. Where the treasury cannot pay, he is written
 * straight into the service's list.
 */
function stageAgent(region: number, mission: string) {
  const s = game();
  const r = s.regions[region];
  if (!r || !s.human) return { ok: false, id: -1, view: view() };
  let a = orderRecruitAgent(s);
  if (!a) {
    a = { id: s.intel.next++, nat: s.human, name: ['Halberd', 'Chalice', 'Lantern', 'Anvil'][s.intel.agents.length % 4], xp: 0, reg: region, ready: s.turn, mission: 'watch', born: s.turn - 2 };
    s.intel.agents.push(a);
  }
  a.reg = region;
  a.ready = mission === 'road' ? s.turn + 1 : s.turn;
  a.months = 1;
  a.mission = allied(s, r.ctrl, s.human) ? 'guard' : 'watch';
  if (mission && mission !== 'road') orderAgentMission(s, a.id, mission as Parameters<typeof orderAgentMission>[2]);
  return { ok: true, id: a.id, view: view() };
}

/** (For the photographer only.) Writes into the service's file that an agent of his was caught in a province this month, in the rules' own sentence, for a picture of the mark left there. */
function stageCaught(region: number) {
  const s = game();
  const r = s.regions[region];
  if (!r || !s.human) return { ok: false, view: view() };
  const host = s.nations[r.ctrl];
  s.intel.notes.push({ turn: s.turn, agent: 'Halberd', nat: s.human, reg: region, what: 'caught', text: `Agent Halberd is caught at ${r.name} by ${host?.adj ?? 'enemy'} counter-intelligence. Nothing more is heard.`, good: false });
  return { ok: true, view: view() };
}

/**
 * (Version 84; rulings 146 and 156.) The weapons a corps carries, for the row of signs on its card and for the weapons
 * that stand on its ring: its anti-tank guns' level (0 to 3), then machine guns, mortars and snipers as 1 or 0. Null
 * for a corps the rule counts none for (tanks, guns, engineers), and outside the grand campaign.
 */
function carriedBy(s: Game, c: Corps): number[] | null {
  try { const k = carried(s, c); return k ? [k.antiTank, k.machineGuns ? 1 : 0, k.mortars ? 1 : 0, k.snipers ? 1 : 0] : null; } catch { return null; }
}

// (Speed, 17 November 2026.) One picture of the war asked for the player's trade book three times over (for the
// lanes on the table, for the pages, and for what wants doing), and the book was the dearest thing in it.
//
// (Speed, second round.) Of the book, the picture uses only the player's own agreements (the gold lanes on the
// table, and a route cut) and, when a trading house stands idle with the political capital to fill it, whether any
// country is ready to sign. The rest of the book, every country's offer with its route and what it would pay, was
// half of the picture's time, and the picture threw it away. So the picture now works out the agreements as the book
// does, line for line (tradeBook, in src/campaign/trade.ts: keep the two the same), and asks after the offers only when
// the list of what wants doing needs to know, stopping at the first country ready. The trade page still gets the whole
// book. While a picture is being drawn up nothing in the war changes, so this is worked out once a picture.
interface PictureTrade {
  used: number;
  houses: number;
  pc: number;
  cost: number;
  deals: { nat: string; pays: number; full: number; state: 'open' | 'raided' | 'cut'; path: [number, number][] }[];
  /** Whether a country would sign now: the book's `offers.some((o) => o.why === null)`. */
  anyReady: () => boolean;
}
let pictureDepth = 0;
let pictureTradeKept: { s: Game; trade: PictureTrade | null } | null = null;
function pictureTrade(s: Game): PictureTrade | null {
  if (pictureDepth > 0 && pictureTradeKept && pictureTradeKept.s === s) return pictureTradeKept.trade;
  const trade = workOutPictureTrade(s);
  if (pictureDepth > 0) pictureTradeKept = { s, trade };
  return trade;
}
function workOutPictureTrade(s: Game): PictureTrade | null {
  // (null exactly when tradeLedger(s) is: no player, or not the grand campaign)
  const nat = s.human;
  const n = nat ? s.nations[nat] : undefined;
  if (!nat || !n || !tradeIsOn(s)) return null;
  const boost = civicSumOf(s, nat).trade;
  const deals = tradeDealsOf(s, nat).map((d) => {
    const o = d.a === nat ? d.b : d.a;
    return { nat: o, pays: d.state === 'cut' ? 0 : d.worth * (1 - d.lost) * (1 + boost), full: d.worth * (1 + boost), state: d.state, path: tradePathOf(s, d) };
  }).sort((x, y) => y.full - x.full || (x.nat < y.nat ? -1 : 1));
  let ready: boolean | null = null;
  const houses = tradeHousesOf(s, nat);
  return {
    used: deals.length, houses, pc: n.pc, cost: TRADE_RULES.sign.pc, deals,
    // (An offer's `why` is null when the rules find nothing in the way and the player has the political capital. A
    // country the book leaves out of the offers, the player's own, one fallen or asleep, one already trading, always
    // has something in the way, so asking every country is the same as asking the offers.)
    // (Speed, b414 mark 2.) whyNoTrade asks after the player's own free trading house for every country it is asked
    // about, and each time works out what his towns add to his houses. Here that is already known (deals.length and
    // houses above, the same dealsOf and housesOf it uses), so it is asked once and whyNoTrade is told to skip it: the
    // same countries come out ready.
    anyReady: () => {
      if (ready === null) {
        const ctx = new Map();
        ready = n.pc >= TRADE_RULES.sign.pc && deals.length < houses && Object.values(s.nations).some((b) => whyNoTradeWith(s, nat, b.id, ctx, false) === null);
      }
      return ready;
    },
  };
}

// (Speed, b414 mark 2.) The depth and the six desks, likewise worked out once a picture: the frame's brief asked
// commandOf once, then once more for each desk's bar, and the list of pages asked for the brief again, fourteen
// times in all. Outside a picture (a desk's own screen, the staff's room) each still asks afresh.
let pictureCommandKept: { s: Game; v: ReturnType<typeof commandOf>; failed: boolean; why: unknown } | null = null;
function pictureCommand(s: Game): ReturnType<typeof commandOf> {
  if (pictureDepth > 0 && pictureCommandKept && pictureCommandKept.s === s) {
    if (pictureCommandKept.failed) throw pictureCommandKept.why;
    return pictureCommandKept.v;
  }
  let v: ReturnType<typeof commandOf>;
  try { v = commandOf(s); } catch (why) {
    if (pictureDepth > 0) pictureCommandKept = { s, v: null, failed: true, why };
    throw why;
  }
  if (pictureDepth > 0) pictureCommandKept = { s, v, failed: false, why: null };
  return v;
}
let pictureBriefKept: { s: Game; brief: ReturnType<typeof workOutCommandBrief> } | null = null;

// (Speed, the far map, 24 November 2026.) Likewise the rules' readings a picture asks for more than once: the cabinet
// (the seal, the promise's seal, the pages, the alerts and what wants doing), the secret service (his agents, the
// enemy's uncovered, the pages, what wants doing), the sieges (the paint, the marks, what wants doing), the book of
// what is on order (the badges, the plates, the treasury), the reserve of men (the plate, the alerts), the damaged
// towns, the idle teams, the arsenal's offers and his guns left alone (the frame, and what wants doing). Each is a
// reading only, and nothing it reads changes while a picture is drawn up (the one thing a picture writes is the
// admiral's old sightings, chartOf's 'sight:' flags, which none of them reads), so each is asked once a picture and
// handed to every place that shows it, unchanged: none of them changes what it is handed. A reading that fails fails
// the same way at every place that asks, as it did. Outside a picture each is asked afresh.
let pictureKept: Map<string, { s: Game; ok: boolean; v: unknown }> | null = null;
function inPicture<T>(s: Game, key: string, work: () => T): T {
  if (pictureDepth <= 0) return work();
  const was = pictureKept?.get(key);
  if (was && was.s === s) {
    if (!was.ok) throw was.v;
    return was.v as T;
  }
  let v: T;
  try { v = work(); } catch (why) {
    (pictureKept ??= new Map()).set(key, { s, ok: false, v: why });
    throw why;
  }
  (pictureKept ??= new Map()).set(key, { s, ok: true, v });
  return v;
}
const pictureGov = (s: Game): ReturnType<typeof governmentOf> => inPicture(s, 'gov', () => governmentOf(s));
const pictureSpies = (s: Game): ReturnType<typeof secretService> => inPicture(s, 'spies', () => secretService(s));
// ('seen' where the caller has the player's sight already: the picture's own, worked out from the same war.)
const pictureSieges = (s: Game, seen?: Uint8Array): ReturnType<typeof siegesInSight> => inPicture(s, 'sieges', () => siegesInSight(s, seen));
const pictureMen = (s: Game): ReturnType<typeof manpowerOf> => inPicture(s, 'men', () => manpowerOf(s));
const pictureIdle = (s: Game, nat: string): number => inPicture(s, `idle:${nat}`, () => idleTeams(s, nat));
const pictureOffers = (s: Game): ReturnType<typeof arsenalOffers> => inPicture(s, 'offers', () => arsenalOffers(s, -1));
const pictureDamaged = (s: Game): RepairLike[] => inPicture(s, 'damaged', () => damagedOfMine(s));
const pictureGunsAlone = (s: Game): ReturnType<typeof gunsAloneOf> => inPicture(s, 'alone', () => gunsAloneOf(s));

function view(step = false) {
  // (The supply window, turn.ts stepAI: an order that answers with the picture hands it a fresh supply picture, as part
  // of the order itself. Every other call ends fresh by the wrapper at this file's foot, so a picture never finds
  // supply stale, and when a picture is drawn decides nothing.)
  if (pictureDepth === 0 && g) ensureSupply(g);
  pictureDepth++;
  try {
    return drawView(step);
  } finally {
    if (--pictureDepth === 0) { pictureTradeKept = null; pictureCommandKept = null; pictureBriefKept = null; pictureKept = null; }
  }
}

/**
 * (Release 2; Brian, 24 November 2026 18:30Z: "let me know when a unit has been delivered".) The player's corps handed
 * over as this month opened for him (a nation's builds are handed over as its month begins, startPhase; the rules tag
 * that news 'ready'): new through his month and the others' months that follow it. Read from the month's news, so a
 * campaign loaded again keeps them.
 */
function readyCorps(s: Game): Set<number> {
  const out = new Set<number>();
  if (!s.human) return out;
  const when = s.turn;
  for (let i = s.headlines.length - 1; i >= 0 && s.headlines[i].turn >= when; i--) {
    const h = s.headlines[i];
    if (h.turn === when && h.ready === 'corps' && h.nat === s.human && h.unit !== undefined) out.add(h.unit);
  }
  return out;
}

/**
 * (Release 2, the same ask.) The units handed over to the player as his new month opened, for the month's end to tell:
 * what each is, its line of news, where it stands now and, for a corps, which one (one lost since is left out).
 */
function readyOf(s: Game, from: number): { what: string; text: string; region: number; corps: number; name: string }[] {
  if (!s.human) return [];
  const out: { what: string; text: string; region: number; corps: number; name: string }[] = [];
  for (const h of s.headlines.slice(from)) {
    if (!h.ready || h.nat !== s.human) continue;
    const c = h.ready === 'corps' ? s.corps.find((x) => x.id === h.unit && !x.dead && x.nat === s.human) : undefined;
    if (h.ready === 'corps' && !c) continue;
    out.push({ what: h.ready, text: h.text, region: c ? c.reg : h.region ?? -1, corps: c ? c.id : -1, name: c ? c.name : '' });
  }
  return out;
}

/**
 * The war as the player sees it: the table, and everything the panels, cards and plates read. (Speed, the far map, 25
 * November 2026.) A month's step (step: true) is only ever laid on the table while the month is watched (the 3D game's
 * ShowWar: the holders, the armies, the fleets, the agents and the table's marks); the panels and cards read the month's
 * own picture, which is drawn after the last step. So a step's picture leaves out what only they read (panel()), and is
 * the same as before in everything the table reads.
 */
function drawView(step = false) {
  const s = game();
  const up = humanUp(s);
  const panel = <T>(f: () => T): T | undefined => (step ? undefined : f());
  const seen = sight(s);
  // Where air groups are based: each such place is an airfield on the table.
  const based = new Set(s.airFleets.filter((f) => f.ftr + f.bmr > 0).map((f) => f.base));
  // The airfields as the player knows them (the grand campaign): the size of each, and which the fog hides.
  // (the player's sight just worked out: the same airfields.ts would work out again, from the same war)
  const fields = airfieldsSeen(s, seen);
  const fieldSize = new Map(fields.map((a) => [a.region, a.size] as const));
  const fieldHidden = new Set(fields.filter((a) => a.groups < 0).map((a) => a.region));
  // (Release 2, the marked army; marked.ts) An enemy corps that took one of his towns, where he knows who it is: the town it took.
  const marks = markedOn(s);
  const markOf = (c: Corps): { mark?: string } => (marks && c.mark && s.human && c.nat !== s.human ? { mark: thePlace(s.regions[c.mark.place]?.name ?? '') } : {});
  // (Release 2; Brian, 24 November 2026 18:30Z: "let me know when a unit has been delivered") His corps handed over as
  // his month opened, which the table tags NEW for the month they are new in.
  const fresh = readyCorps(s);
  // (Speed, the far map.) How each country stands with him, asked once a country rather than once a province: nothing
  // in a picture changes who is at war with whom.
  const standing = new Map<string, string>();
  const standOf = (nat: string): string => { let v = standing.get(nat); if (v === undefined) standing.set(nat, (v = standingOf(s, nat))); return v; };
  return {
    rules: 'campaign',
    turn: s.turn,
    week: s.week,
    date: turnToDate(s.turn).label,
    human: s.human,
    current: current(s),
    humanUp: up,
    // Where an ally's corps stand beside the player's own and could be asked to march with them: the province, how many, and whose.
    joins: panel(() => s.human && up ? [...new Set(s.corps.filter((c) => !c.dead && c.nat === s.human && c.kind !== 'fort').map((c) => c.reg))].map((reg) => {
      const can = joinOffers(s, reg).filter((o) => !o.why);
      return { region: reg, n: can.length, nats: [...new Set(can.map((o) => s.nations[o.nat]?.adj ?? o.nat))] };
    }).filter((x) => x.n > 0) : []),
    // (Version 64) Where two of the player's corps standing together are worn thin and could be folded into one: the province, and their names.
    folds: panel(() => s.human && up ? [...new Set(s.corps.filter((c) => !c.dead && c.nat === s.human && c.kind !== 'fort').map((c) => c.reg))].map((reg) => {
      let vs: ReturnType<typeof foldChoicesAt> = [];
      try { vs = foldChoicesAt(s, reg).filter((v) => !v.why); } catch { vs = []; }
      return { region: reg, names: [...new Set(vs.map((v) => v.keepName))] };
    }).filter((x) => x.names.length > 0) : []),
    // (Version 64) Fieldworks standing empty on ground of the player's side: the province, tenths of a month of work, and room for how many corps.
    worksLeft: (() => {
      const out: number[] = [];
      if (s.flags.open !== 1) return out;
      try { for (const r of s.regions) { const v = fieldworksLeft(s, r.id); if (v) out.push(r.id, Math.round(v.months * 10), v.corps); } } catch { /* none */ }
      return out;
    })(),
    // Works going up from the arsenal, for the table to show as a builder's yard in scaffolding: the province, and
    // what is being built there as bits (1 a factory, 2 a shipyard, 4 anti-aircraft guns, 8 an airfield, 16
    // fortifications, 32 a field strip, release 2's airfields). Only where the player can know it.
    cityOrders: panel(() => { try { return cityOrdersOf(s); } catch { return []; } }),
    // (Release 2: the city at a glance.) Every town the player may know something of, with its plate's marks and their words.
    glance: panel(() => { try { return glanceMarks(s, seen); } catch { return []; } }),
    going: (() => {
      const at = new Map<number, number>();
      try {
        for (const n of Object.values(s.nations)) {
          for (const b of n.queue) {
            const q = b as unknown as { what?: string; item?: string; region?: number };
            if (q.region === undefined || !s.regions[q.region]) continue;
            const bit = q.what === 'fort' ? 16 : q.what === 'work' ? ({ factory: 1, yard: 2, aa: 4, field: 8, strip: 32 } as Record<string, number>)[q.item ?? ''] ?? 0 : 0;
            if (!bit) continue;
            const r = s.regions[q.region];
            const known = !s.human || r.ctrl === s.human || allied(s, r.ctrl, s.human) || seen[r.id] > 0;
            if (known) at.set(r.id, (at.get(r.id) ?? 0) | bit);
          }
        }
      } catch { /* nothing on order */ }
      return [...at.entries()].flat();
    })(),
    // Factories that are not working (bombed, sabotaged or burnt by their own side), for the table to show as
    // wrecks with cold chimneys: the province and how many. Only where the player can know it: on his own side's
    // ground, or ground he has eyes on.
    wrecked: (() => {
      const out: number[] = [];
      try {
        for (const r of s.regions) {
          if (r.fac <= 0) continue;
          const lost = r.fac - workingFactories(s, r);
          if (lost <= 0) continue;
          const known = !s.human || r.ctrl === s.human || allied(s, r.ctrl, s.human) || seen[r.id] > 0;
          if (known) out.push(r.id, lost);
        }
      } catch { /* no such rule in this game */ }
      return out;
    })(),
    // Cold chimneys (Brian's pick, the idle half): from his second month on, when the player has nothing at all on
    // order and the arsenal has something he could order (the very state the NOTHING IS ON ORDER chip tells of,
    // whoever runs the desk), the stacks of every factory town he holds stand cold, so
    // idle industry shows at a glance. (Orders here are placed with the country's arsenal, not with one factory:
    // counted town by town, all but two or three of a country's towns would stand cold in every month of the war.
    // Other countries' order books are their own secret, so their chimneys say nothing about them.)
    cold: (() => {
      try {
        const me = s.human ? s.nations[s.human] : null;
        if (!me || !me.alive || me.queue.length > 0) return [];
        // (and only where there is an arsenal with something he could order: a game without one has no idle industry to show)
        if (!pictureOffers(s).some((o) => !o.why)) return [];
        // (the design director's ruling: a new campaign opens on a living map, so not in the player's first month)
        const began = (s.flags as Record<string, number>).began;
        if (began !== undefined && s.turn <= began) return [];
        return s.regions.filter((r) => r.fac > 0 && r.ctrl === me.id).map((r) => r.id);
      } catch { return []; }
    })(),
    // Ground the player has no eyes on (where the fog of war is kept): the map dims it.
    unseen: s.human ? s.regions.filter((r) => seen[r.id] === 0).map((r) => r.id) : [],
    // (Ruling 154.) Ground he only glimpses (the rules' sight 1): the haze stays over it, and an army there is a flag and no more.
    glimpsed: s.human ? s.regions.filter((r) => seen[r.id] === 1).map((r) => r.id) : [],
    // (Rulings 153 and 159.) His agents, each a piece on the map that he alone sees, with everything its card says; and where one of his was caught this month.
    ...agentsOnMap(s, up),
    ...foesOnMap(s),
    // The weather the rules keep: mud in the east in spring and autumn, and the eastern winter. With it, the ground it lies on.
    weather: (() => {
      const w = weatherNow(s);
      // (the countries the rules count as the east; the winter bites on Soviet ground)
      const east = new Set(w.mud ? ['POL', 'SOV', 'LIT', 'LAT', 'EST', 'ROM', 'FIN'] : w.winter ? ['SOV'] : []);
      return { mud: w.mud, winter: w.winter, text: [w.mud || w.winter ? w.text : '', closedLine(s) ?? ''].filter(Boolean).join(' '), ground: s.regions.filter((r) => east.has(r.owner)).map((r) => r.id) };
    })(),
    // On the eve of war: the staff has a plan for placing the army, and will carry it out if asked.
    evePlan: onEve(s) && !!evePlan(s),
    // Whether the player's country is at war with anybody: the music follows it.
    atWar: !!s.human && (s.nations[s.human]?.atWar.length ?? 0) > 0,
    eve: onEve(s),
    // (Version 58) In the grand campaign whoever stands a month digs in unasked: the tray then offers two orders,
    // stand (and dig in) or fall back; and the works are finished after this many months.
    autoDig: s.flags.open === 1 && !!DEFENCE.entrench.auto, dugFull: DEFENCE.entrench.months,
    open: isOpen(s),
    level: isOpen(s) && s.human ? levelNow(s).name : '',
    // (Version 66) How deep the player plays: the depth's name, and each desk with who runs it and a line for a bar on
    // its own screen (the staff's news of the month where it runs the desk, an offer to hand it over where it does not).
    command: panel(() => commandBrief(s)),
    fallen: fallenNation,
    // The player's treasury: production points in hand, what the factories earn a month, and what is on order.
    treasury: panel(() => s.human ? treasuryOf(s, s.human) : null),
    // The countries the player could declare war on this month: those at peace with him that he borders or can reach by sea.
    declare: panel(() => up ? declarable(s) : []),
    // Bridges that are down (by their place in the list of crossings) and provinces whose railway is cut.
    down: groundRules(s) ? crossingsOf(s).map((c, i) => (bridgeDown(s, c) ? i : -1)).filter((i) => i >= 0) : [],
    // (Rulings 113 and 114: the cuts drawn are the cuts he knows of, with how he knows each and the rules' words for it.)
    ...((): { cut: number[]; cuts: { region: number; how: string; head: string; line: string; short: string }[] } => {
      if (!groundRules(s)) return { cut: [], cuts: [] };
      try {
        // (The player's sight as this picture worked it out above, for the list and for each cut's words: asked afresh
        // for every cut, it was the sight of the whole map again each time. The far map's playtest, finding 41.)
        const known = [...cutsKnown(s, s.human, seen).entries()];
        return {
          cut: known.map(([id]) => id),
          cuts: known.map(([id, k]) => { const said = cutSays(s, id, s.human, seen); return { region: id, how: k.how, head: said?.head ?? '', line: said?.line ?? '', short: said?.short ?? '' }; }),
        };
      } catch { return { cut: s.regions.filter((r) => railCut(s, r.id)).map((r) => r.id), cuts: [] }; }
    })(),
    // Each region: who holds it, and the works built there since the war began that the table shows as models:
    // [factories built, shipyard level, anti-aircraft level, airfield level]. Left out where there are none.
    regions: s.regions.map((r) => {
      const w = [factoriesBuilt(s, r.id), yardLevel(s, r), workLevel(s, 'aa', r.id), fields.length ? fieldSize.get(r.id) ?? 0 : Math.max(workLevel(s, 'field', r.id), based.has(r.id) ? 1 : 0)];
      // (The ownership paint: where the holder is not the lawful owner, the owner is named too, for the stripes of occupied ground.)
      const own = r.owner && r.owner !== r.ctrl ? { own: r.owner } : {};
      // (City defences, with the switch on only, each left out at nought, and as open as the guns' level beside them:
      // 'lt' the searchlights' level, 'tw' the months of the garrison's town works, 'gl' 1 in the month a level of the
      // town's guns was lost by storm and the month after, for the scorched pits.)
      const cd = cityDefences(s) ? cityMarks(s, r) : {};
      return w.some((x) => x > 0) ? { id: r.id, ctrl: r.ctrl, stand: standOf(r.ctrl), w, ...own, ...cd } : { id: r.id, ctrl: r.ctrl, stand: standOf(r.ctrl), ...own, ...cd };
    }),
    // (The ownership paint: every siege the player knows of, for the besieger's colour creeping over the field. Who
    // stands round the town, how far the siege has gone (the works broken down, or the stores eaten, whichever is
    // further: 0 when it is laid, 1 when the town is about to fall), whether the ring is closed, and the
    // neighbouring provinces the besieger's side holds, which are the sides his colour comes in from.)
    siegePaint: (() => {
      try {
        return pictureSieges(s, seen).filter((v) => v.by).map((v) => {
          const from = (s.regions[v.region]?.nb ?? []).filter((n) => { const c = s.regions[n]?.ctrl; return !!c && (c === v.by || allied(s, c, v.by!)); });
          const done = Math.max(v.broken ?? 0, v.stores > 0 ? 1 - v.left / v.stores : 0);
          return { r: v.region, by: v.by, p: Math.max(0, Math.min(1, done)), closed: v.closed ? 1 : 0, from };
        });
      } catch { return []; }
    })(),
    // Under the fog of war the player's map shows only what he is allowed to know: an army seen whole, an army
    // only glimpsed (a flag and how many corps, 'dim'), or nothing at all.
    corps: s.corps.filter((c) => !c.dead && seen[c.reg] > 0).map((c) => {
      // A foreign corps is known exactly, from a report gone stale, or not identified at all (the grand campaign).
      const kn = s.human && c.nat !== s.human && !allied(s, c.nat, s.human) ? knowledgeOf(s, c) : { level: 'exact' as const, age: 0 };
      if (seen[c.reg] === 1 || kn.level === 'none') {
        return { id: c.id, nat: c.nat, name: seen[c.reg] === 1 ? 'An army seen from afar' : 'A corps not identified', kind: 'inf', elite: '', divs: 0, str: 0, org: 0, reg: c.reg, ap: 0, apMax: 0, gen: null, posture: postureOf(c), canOrder: false, supplied: true, men: 0, xp: 0, grade: '', nick: null, honours: [], dim: true, near: seen[c.reg] !== 1 };
      }
      if (kn.level === 'report') {
        // Known from a report some months old: its name and its arm, and its strength only as a band.
        const card = corpsKnownAs(s, c);
        const lo = card?.strLo ?? c.str, hi = card?.strHi ?? c.str, mid = (lo + hi) / 2;
        return { id: c.id, nat: c.nat, name: c.name, kind: c.kind, elite: '', divs: c.divs, str: mid, org: 0.5, reg: c.reg, ap: 0, apMax: 0, gen: null, posture: postureOf(c), canOrder: false, supplied: true, men: Math.round(c.divs * 15000 * mid), xp: 0, grade: '', nick: null, honours: [], dim: false, stale: kn.age, strLo: lo, strHi: hi, carry: carriedBy(s, c), ...markOf(c) };
      }
      // (Battle groups; the Mac's pictures of 11 December 2026) a division lent to it counts where it stands: in its
      // corps' divisions and men, and so in its army's figures and its flag
      const lentHere = lentCard(s, c);
      return ({
      id: c.id, nat: s.human && c.joint === s.human ? s.human : c.nat, ally: s.human && c.joint === s.human ? c.nat : '', name: c.name, kind: c.kind, elite: c.elite ?? '', divs: c.divs + (lentHere ? 1 : 0), str: c.str, org: c.org, reg: c.reg,
      ...(c.vol ? { vol: c.vol } : {}), // (release 2) a volunteer legion: its home, whose flag it flies
      ap: c.ap, apMax: c.apMax, gen: generalOf(s, c)?.name ?? null, posture: postureOf(c),
      // (release 1) the province it is marching to on a standing order, or -1, and about how many months it has still to go
      marchTo: marchOf(s, c), marchMonths: marchState(s, c)?.months ?? 0,
      // (One voice after a press, 17 November) and whether that march is still to set off, as the next month opens
      marchNext: marchOf(s, c) >= 0 && s.flags[`marchLegs:${c.id}`] === 0,
      canOrder: up && canOrder(s, c), noOrders: whyNotOrder(s, c) ?? '', supplied: c.supplied, dug: !!c.dug, dugFor: (c as { dugFor?: number }).dugFor ?? 0,
      // (Version 61) how far its works have got, in months, where months are counted: attacks wear them down. -1 where they are not.
      works: c.dug && s.flags.open === 1 && DEFENCE.entrench.auto ? Math.round(worksOf(c) * 10) / 10 : -1, town: !!(c as { town?: unknown }).town, men: men(c) + (lentHere?.men ?? 0),
      // (Rules 84.2.4; the UI director, 17 November.) A corps of his own inside a town: the rules' refusal, naming the town, for its card.
      // (The 1.5.3 patch, the playtest's find 18: one that went in this month is told when it can march, not to take the field.)
      garrison: (c as { town?: unknown }).town && c.nat === s.human ? stayLine(s, [c]) : '',
      // (The 1.5.3 patch, the playtest's finds 14 and 15.) And the moves it has once out, as an order brings it out (apForOrders:
      // all but one of its month, none if it went in this month, and none while it may not come out). `ap` stays the
      // rules' own, 0 inside the town.
      ...((c as { town?: unknown }).town && c.nat === s.human ? { apOut: (() => { try { return apForOrders(s, c); } catch { return 0; } })() } : {}),
      // Its story so far: how seasoned it is, the name the army gives it, and the honours on its colours.
      xp: Math.round(c.xp * 100), grade: grade(c.xp), nick: c.nick ?? null,
      honours: [...honoursOf(s, c).filter((a) => !a.old).map((a) => ({ title: awardTitle(s, a), ribbon: honourDef(a.hon)?.ribbon ?? ['#b08d57', '#f2ead6'] })),
        // (Release 2, heldline.ts, behind its switch) The 'held the line' medal, as one more ribbon.
        ...(() => { const h = heldRibbon(s, c); return h ? [h] : []; })()],
      dim: false,
      // (Version 84) the weapons it carries; and whether it has begun to dig where the first month's digging shows no works (the open desert)
      carry: carriedBy(s, c), digging: !c.dug && ((c as { digging?: number }).digging ?? 0) > 0,
      // The player's own corps as its card reads: its divisions by name, its morale and its rest, each with why.
      lean: !!c.lean,
      // (Release 2) the battle schools: at them this month, the grade a month there brings it to, and why it cannot go ('' if it can).
      school: !!c.school, schoolTo: grade(drillTo(c.xp)), schoolWhy: c.nat === s.human && !c.school ? whyNoSchool(s, c) ?? '' : '',
      // (Release 2, unitcards.ts, behind its switch) Refill from the card: replacements on their way (TAKE BACK), what they
      // cost, and why none can be sent ('' if they can). Absent with the switch off, and on other countries' corps.
      ...(refillOn(s) && c.nat === s.human
        ? { refill: !!c.refill, refillCost: shown(c.refill ? c.refill.paid : refillTerms(s, c).price), refillWhy: c.refill ? '' : !humanUp(s) || onEve(s) ? 'It is not your month.' : whyNoRefill(s, c) ?? '' }
        : {}),
      // (Release 2, unitcards.ts, behind its switch) Retrain a corps: the arm it is retraining as and when it is done
      // (CALL BACK in the month it was sent), or the arms it could be retrained as, each with its price, months and why not.
      ...(retrainOn(s) && c.nat === s.human && retrainKinds(c).length
        ? {
          retrain: c.retrain ? { to: c.retrain.to, word: ARM_WORDS[c.retrain.to] ?? c.retrain.to, due: turnToDate(c.retrain.eta).label, back: c.retrain.from === s.turn && humanUp(s) && !onEve(s) } : null,
          retrainTo: c.retrain ? [] : retrainKinds(c).map((k) => {
            const t = retrainTerms(s, c, k);
            const no = !humanUp(s) || onEve(s) ? 'It is not your month.' : whyNoRetrain(s, c, k);
            return { kind: k, word: ARM_WORDS[k] ?? k, card: ARM_CARDS[k] ?? k.toUpperCase(), cost: shown(t?.price ?? 0), months: t?.months ?? 0, grade: t ? grade(t.xp) : '', ok: !no, why: no ?? '' };
          }),
        }
        : {}),
      // (Release 2, unitcards.ts, behind its switch) Battle traits: the specialty it fights with ('' none), and for a
      // veteran of the player's without one (or one taken this month), the four to pick from.
      ...(traitsOn(s) && (c.nat === s.human || (s.human && c.joint === s.human))
        ? {
          trait: traitOf(s, c) ?? '', traitName: traitOf(s, c) ? TRAITS.list[traitOf(s, c)!]?.short ?? '' : '',
          traitText: traitOf(s, c) ? `${TRAITS.list[traitOf(s, c)!]?.name}: ${Math.round(TRAITS.gain * 100)}% stronger ${TRAITS.list[traitOf(s, c)!]?.text}.` : '',
          traits: c.nat === s.human && (!c.trait || c.trait.turn === s.turn) && c.xp >= TRAITS.minXp - 1e-9 && humanUp(s) && !onEve(s)
            ? TRAIT_KEYS.map((k) => ({ k, card: TRAITS.list[k].card, name: TRAITS.list[k].name, text: `${Math.round(TRAITS.gain * 100)}% stronger ${TRAITS.list[k].text}.`, ok: !whyNoTrait(s, c, k), why: whyNoTrait(s, c, k) ?? '', on: c.trait?.k === k }))
            : [],
        }
        : {}),
      // (Release 2, unitcards.ts, behind their switches; Brian 10 December 2026 13:26Z "yes to all") The third three. Old
      // habits: a newly retrained corps that would fight its first battle the old way, as its card's line (absent where
      // it would not). Battle groups: the division lent to it or by it, as its card's line, with CALL BACK where both
      // stand ('' and false where neither); and for a corps that can spare a division, the corps of the other arm beside
      // it it could lend one to, each with why not ('' where it can).
      ...(c.nat === s.human && habitMul(s, c) < 1 ? { habit: `Old habits: its first battle as ${ARM_WORDS[c.kind] ?? 'its new arm'}, ${Math.round((1 - HABITS.mul) * 100)}% weaker, unless a general who knows ${ARM_WORDS[c.kind] ?? 'the arm'} leads it.` } : {}),
      ...(battleGroupsOn(s) && c.nat === s.human
        ? (() => {
          const pair = groupOf(s, c);
          const mine = humanUp(s) && !onEve(s);
          return {
            group: groupLine(s, c),
            groupBack: !!pair && mine && !whyNoCallBack(s, c),
            groupBackWhy: !pair ? '' : !mine ? 'It is not your month.' : whyNoCallBack(s, c) ?? '',
            lendTo: pair || !mine || whyNoLend(s, c) ? [] : lendTargets(s, c).map((x) => ({ id: x.id, name: x.name, word: DIV_WORDS[c.kind] ?? '' })),
          };
        })()
        : {}),
      // How worn its uniforms and kit look (release 2, looks only): 0.1 fresh to 1 after six weeks in the line.
      wear: wearOf(c), fresh: c.fresh ?? 0,
      // (Release 2, pressed.ts, behind its switch) The captured tanks it has pressed into service, as its card's line:
      // "14 captured Soviet tanks in its own colours." Absent where it has none.
      ...(c.kit && pressedOn(s) && (c.nat === s.human || (s.human && c.joint === s.human)) ? { kit: kitLine(s, c) } : {}),
      // (Release 2, wornout.ts, behind its switch) What its months in the line have taken off its edge, as its card's line:
      // "Worn out: 6% weaker after 5 months in the line. A month at rest brings it back." Absent where it has lost none.
      ...(c.spent && (c.nat === s.human || (s.human && c.joint === s.human)) ? { worn: wornLine(c) } : {}),
      // (Release 2, fieldhospitals.ts, behind its switch) Its wounded, as its card's line: "Wounded: 3,400 men in the
      // hospitals; about 900 rejoin next month." Absent where it has none.
      ...(c.wd && (c.nat === s.human || (s.human && c.joint === s.human)) ? { wounded: woundedLine(s, c, c.supplied, hospitalNear(s, c, (h) => h === c.nat || allied(s, h, c.nat))) } : {}),
      ...markOf(c),
      ...(fresh.has(c.id) ? { ready: true } : {}),
      // (Release 2, breakup.ts; Brian 24 November 2026 18:02Z) Where breaking corps up is on: why this corps cannot have
      // divisions split off now ('' if it can), and the corps it could rejoin here, the first of them.
      ...(c.nat === s.human && breakUpOn(s) ? (() => {
        const to = up ? rejoinTargets(s, c)[0] : undefined;
        return { breakWhy: up ? whyNotBreakUp(s, c, [0]) ?? '' : 'It is not your month.', rejoinId: to?.id ?? -1, rejoinName: to?.name ?? '' };
      })() : {}),
      // (Release 2, rearguard.ts; Brian 24 November 2026 18:24Z) Where rearguards are on: whether it holds as one now,
      // and why it cannot be ordered to ('' if it can).
      ...(c.nat === s.human && rearguardOn(s) ? { rear: isRearguard(s, c), rearWhy: c.rear ? '' : up ? whyNotRearguardOf(s, c.id) ?? '' : 'It is not your month.' } : {}),
      ...(c.nat === s.human || (s.human && c.joint === s.human) ? cardOf(s, c) : {}),
      // (Release 2, the telling, arrivalwaits.ts: the UI director's words of 21:49Z, 25 November 2026, section 2, its
      // month as section 7 case 8 gives it.) A corps of the player's at the front that a waiting dated arrival is to be
      // formed from: the whole line for its card's muted note ('An arrival due in Paotow, ..., and has waited for it
      // since December 1942. ...'). Only where there is one.
      ...(c.nat === s.human ? (() => { const w = arrivalWaitOf(s, c); return w ? { arrivalWait: w.whole } : {}; })() : {}),
    }); }).concat(ghostCorps(s, seen) as never[], pressCorps(s, seen) as never[]),
    // The fleets, and the sea each is in (a fleet in harbour lies at its base), and the air fleets on their airfields.
    // (Version 53: only the fleets the player's side has found. One that is only reported is a flag and a rough
    // size: its ships are not counted, and what it is about is not known. One not found is not on the table.)
    fleets: fleetsInSight(s).map((k) => ({ k, f: s.fleets.find((x) => x.id === k.id)! })).filter((x) => !!x.f).map(({ k, f }) => {
      const exact = k.known === 'exact';
      const wings = exact ? wingsOfFleet(s, f.id) : [];
      return {
      id: f.id, nat: f.nat, name: k.name, zone: f.zone, home: f.home, base: f.base, port: exact ? f.port : '', stance: exact ? f.stance : (k.atSea ? 'patrol' : 'port'),
      bb: exact ? f.ships.bb : 0, cv: exact ? f.ships.cv : 0, ca: exact ? f.ships.ca : 0, dd: exact ? f.ships.dd : 0, ss: exact ? f.ships.ss : 0,
      report: !exact, size: k.size,
      // The aircraft its carriers bring: fighters, and strike aircraft.
      wingFtr: Math.round(wings.filter((w) => w.kind === 'ftr').reduce((n, w) => n + w.aircraft, 0)),
      wingStrike: Math.round(wings.filter((w) => w.kind !== 'ftr').reduce((n, w) => n + w.aircraft, 0)),
      // For the player's own fleets: the seas each can reach this month, so that a fleet in hand shows where it can go.
      // (Release 2, the far chart: none for a fleet in passage to a new base, which keeps on its way or is turned back.)
      // (1.5.2) A fleet cut off beyond a shut strait reaches no sea: only a harbour on its side (bases).
      reach: f.nat === s.human && up && f.stance !== 'passage' && !cutOff(s, f) ? fleetReach(s, f) : [],
      // (Ruling 86.) And the seas it would reach but for a gate shut to it, each with that gate: sea, gate, sea, gate.
      barred: f.nat === s.human && up && f.stance !== 'passage' ? barredSeas(s, f) : [],
      // And the friendly ports it could make its new home. (1.5.1) None for a fleet held where its battle left it this
      // month: the rules refuse it a new base, so no port is tinted to offer one (its seas still say why when hovered).
      // (Release 2, the far chart: and none for a fleet in passage, which keeps on its way or is turned back.)
      // (One waiting at sea with no harbour it could reach: the harbours open to it now, where any is.)
      bases: f.nat === s.human && up && (f.stance !== 'passage' || adrift(f)) && !heldWhy(s, f) ? baseTargets(s, f).map((r) => r.id) : [],
      };
    }),
    // (Ruling 86.) The sea gates: where each mark stands, who holds it, and whether the player's ships may pass.
    gates: panel(() => gatesOf(s)),
    // (Rulings 88, 101 and 102.) The round of armies, counted by the rules for both builds.
    round: panel(() => roundOf(s)),
    // The airfields as the player knows them (the grand campaign): where each is, whose, how big (1 to 4), and how
    // many groups and aircraft stand on it, or -1 where the fog hides that.
    // (Release 2; the art director's airfield spec of 24 November, item 2: the card says a shut runway, a repair in
    // hand, and strip or airfield, as the airfield page's reader has them: only where airfields are targets, and the
    // shut runway and the repair only where the player knows them.)
    airfields: fields.map((a) => {
      const v = fieldRepairView(s, a.region, s.human, seen);
      return { region: a.region, nat: a.holder, side: a.side, size: a.size, word: a.word, holds: a.holds, groups: a.groups, aircraft: a.aircraft, crowded: a.crowded,
        ...(v ? { shut: v.shut, mend: v.repairing, tier: v.tier } : {}) };
    }),
    air: s.airFleets.filter((f) => f.ftr + f.bmr > 0 && (f as { ship?: number }).ship === undefined && !fieldHidden.has(f.base)).map((f) => ({
      id: f.id, nat: f.nat, name: f.name, base: f.base, ftr: Math.round(f.ftr), bmr: Math.round(f.bmr), mission: f.mission,
      // (Release 2, better air unit names and earned names: the role word where the name does not say it, the counter's
      // short form, the name with its earned name set as its arm sets it, and its earned colours. Words and paint only.)
      ...airWords(s, f),
    })),
    // The year each nation's own designers have reached for tanks, fighters and bombers: a nation that pushes a
    // branch fields its later models early, and one that neglects it keeps the old ones longer. The tanks' year is
    // also armourYear in src/campaign/tech.ts, which the field battle's shells read: keep the two in step.
    designs: Object.fromEntries(Object.values(s.nations).filter((n) => n.alive && (n.lab || techOf(s, n.id))).map((n) => {
      const year = 1939 + Math.floor((Math.max(1, s.turn) + 7) / 12);
      if (techOf(s, n.id)) {
        // The grand campaign: the technology tree decides. No medium tanks, no later tank; heavy tanks bring the
        // heavy models as soon as they are researched, and so with long-range fighters and four-engined bombers.
        // (With medium tanks held the year is 1942 at once: the game shows the medium tank from that month, and no
        // country's own models change between 1939 and 1942.)
        const armour = !hasTech(s, n.id, 'mediums') ? 1939 : !hasTech(s, n.id, 'heavies') ? 1942 : Math.max(year, 1943);
        const fighters = hasTech(s, n.id, 'escorts') ? Math.max(year, 1943) : Math.min(year, 1941);
        const bombers = hasTech(s, n.id, 'heavybombers') ? Math.max(year, 1942) : Math.min(year, 1941);
        return [n.id, [armour, fighters, bombers]];
      }
      return [n.id, (['armour', 'fighters', 'bombers'] as const).map((f) => 1939 + Math.floor((Math.max(1, s.turn + Math.round(n.lab!.clock[f] - n.lab!.months)) + 7) / 12))];
    })),
    // Things the player should be told as his month opens, and the rooms beyond the main screens that are open to him.
    // Capitals of fallen countries the player would set free by taking them (or holds already): ringed in gold.
    free: nationsFallen(s).filter((f) => f.canReturn && f.yours && f.capital >= 0).map((f) => ({ region: f.capital, nat: f.nat })),
    alerts: panel(() => alertsOf(s)),
    todo: panel(() => todoOf(s)),
    // (Rules 84.2.6; ruling 211(c).) The alarm that names the cure: the red row first in the tray. Empty until the rules have it.
    alarms: panel(() => alarmsOf(s)),
    // (Rules 84.2.6.) His own guns left alone round an enemy town: the siege's row in the rules' words. Empty until the rules have it.
    alone: panel(() => pictureGunsAlone(s)),
    // For the night: the nations at war, whose towns are blacked out; and the fronts, where armies at war stand in
    // provinces side by side, as far as the player sees them (pairs of regions), for the guns that flicker there.
    // (release 1) What each arm is, for the bigger unit card.
    arms: panel(() => armsTable(s)),
    // (Version 70) The history dial as it stands: null outside the grand campaign, and where the rules have none.
    dial: panel(() => { const d = dialNow(s); return d ? { stop: d.stop, name: d.name, under: d.under } : null; }),
    // (Version 72) The sea lift in a few words, for the heading of the fleet card: empty where the rules have none.
    lift: panel(() => { try { const l = seaCalls.lift ? seaCalls.lift(s) : null; return l ? (l.lift > 0 ? `sea lift for ${l.lift} corps a month, ${l.left} left` : 'no sea lift') : ''; } catch { return ''; } }),
    // (release 1) The admiral's chart: each sea by how well it is searched, and old sightings.
    // (A step's picture leaves the chart out but still draws it: drawing it writes the admiral's sightings, the
    // 'sight:' flags kept with the game, and a fleet seen only in the middle of a month is remembered by them.)
    chart: step ? void chartOf(s) : chartOf(s),
    // (release 1) Wrecks on the chart: where the big ships went down.
    wrecks: wrecksOf(s),
    dark: Object.values(s.nations).filter((n) => n.alive && n.atWar.length > 0).map((n) => n.id),
    // For the drawn front line (release 1): every pair of living nations at war, tag by tag, two by two. The table
    // draws the line itself along every frontier between two such holders, so it moves the moment ground changes hands.
    wars: (() => {
      const out: string[] = [];
      for (const n of Object.values(s.nations)) {
        if (!n.alive) continue;
        for (const b of n.atWar) if (n.id < b && s.nations[b]?.alive) out.push(n.id, b);
      }
      return out.slice(0, 400);
    })(),
    fronts: (() => {
      const there = new Map<number, Set<string>>();
      for (const c of s.corps) {
        if (c.dead || !(seen[c.reg] > 0) || c.kind === 'fort') continue;
        if (!there.has(c.reg)) there.set(c.reg, new Set());
        there.get(c.reg)!.add(c.nat);
      }
      const out: number[] = [];
      for (const [reg, nats] of there) {
        for (const nb of s.regions[reg].nb) {
          const other = nb > reg ? there.get(nb) : undefined;
          if (other && [...nats].some((a) => [...other].some((b) => atWar(s, a, b)))) out.push(reg, nb);
        }
      }
      return out.slice(0, 160);
    })(),
    // Prizes to mark on the map (Version 56): for each province the region, the tag of the army that holds prizes
    // outside a town it has not taken ('' if none; an airfield alone does not count), and 1 if something there burns.
    prizes: (() => {
      try {
        return prizesOnMap(s, seen).map((m) => ({ region: m.region, by: m.by && m.seized.some((k) => k !== 'airfield') ? m.by : '', burning: m.burning.length > 0 ? 1 : 0 }))
          .filter((m) => m.by || m.burning);
      } catch { return []; }
    })(),
    // (Version 59) The town a directive of the war cabinet names, and the months left: for a small seal on the map.
    seal: (() => { try { const d = pictureGov(s)?.directive; return d && d.region !== undefined && d.region >= 0 ? { region: d.region, left: d.left } : null; } catch { return null; } })(),
    // (Version 60) And the town the player has promised the cabinet, with the months left: a second seal.
    vow: (() => { try { const pr = (pictureGov(s) as { promise?: { region?: number; left: number } | null } | null)?.promise; return pr && pr.region !== undefined && pr.region >= 0 ? { region: pr.region, left: pr.left } : null; } catch { return null; } })(),
    // Towns under siege that the player knows of (Version 54): region, 1 if the ring is closed, months of stores left.
    // (Brian's ask of 16 November 2026: a city or target that is bombed stands under black smoke through the next
    // month.) The provinces bombed this month or last, where the player can know of it: his own side's raid, a raid
    // on his own side, or ground he has eyes on.
    bombed: (() => {
      try {
        // (pairs: the province, and what the raids on it were worth on the rules' own scale, where one aircraft is 1.
        // The art director's brief: smoke only where a raid did damage. The design director's ruling 66: it shows
        // nothing the player could not know already.)
        const out = new Map<number, number>();
        for (const r of s.airReports) {
          const reg = s.regions[r.region];
          if (!reg || r.turn < s.turn - 1 || !['bomb', 'night', 'town', 'harbour', 'ground', 'line'].includes(r.mission as string)) continue;
          const known = !s.human || r.attNat === s.human || r.defNat === s.human || allied(s, r.attNat, s.human) || allied(s, r.defNat, s.human) || reg.ctrl === s.human || seen[reg.id] > 0;
          const worth = r.worth ?? (r.won ? 1 : 0);
          if (known && worth > 0) out.set(reg.id, (out.get(reg.id) ?? 0) + worth);
        }
        // (Release 2, dumpfires.ts, behind its switch) Forward dumps set burning this month or last, where the player can know of it.
        if (dumpFiresOn(s)) for (const f of s.dumpFires ?? []) {
          if (f.turn < s.turn - 1 || !s.regions[f.region]) continue;
          const known = !s.human || f.nat === s.human || allied(s, f.nat, s.human) || f.mine === 1 || seen[f.region] > 0;
          if (known) out.set(f.region, (out.get(f.region) ?? 0) + FIRES.smoke);
        }
        return [...out].flat();
      } catch { return []; }
    })(),
    sieges: (() => { try { return pictureSieges(s, seen).filter((v) => v.by).flatMap((v) => [v.region, v.closed ? 1 : 0, v.left]); } catch { return []; } })(),
    // (Damaged cities) Each damaged town the player can know: pairs of the region and the percent of it in ruins
    // (to a whole percent), for the table to unroof that share of its houses. Empty in rules without them.
    damaged: (() => {
      try {
        return (repairCalls.marks?.(s) ?? []).filter((t) => !s.human || allied(s, t.holder, s.human) || seen[t.region] > 0).flatMap((t) => [t.region, Math.max(1, Math.round(t.damage * 100))]);
      } catch { return []; }
    })(),
    // Where battles were lately fought, for the scars they leave on the table: three numbers for each place, the
    // region, the months since, and how big the fighting was (1 to 3). Only what the player saw or took part in.
    scars: (() => {
      const last = new Map<number, [number, number]>();
      for (const r of s.reports) {
        const age = s.turn - r.turn;
        if (age < 0 || age > 3 || r.yielded) continue;
        const mine = !s.human || r.attNat === s.human || r.defNat === s.human || allied(s, r.attNat, s.human) || allied(s, r.defNat, s.human);
        if (!mine && !(seen[r.region] > 0)) continue;
        const lost = r.attLost + r.defLost;
        const size = lost >= 30000 ? 3 : lost >= 8000 ? 2 : 1;
        const cur = last.get(r.region);
        if (!cur) last.set(r.region, [age, size]);
        else last.set(r.region, [Math.min(cur[0], age), Math.max(cur[1], size)]);
      }
      return [...last.entries()].flatMap(([reg, [age, size]]) => [reg, age, size]);
    })(),
    // Every building of the towns' own that stands or is going up, for the table: region, line (0 market, 1 farm,
    // 2 school, 3 camp, 4 hospital, 5 hall), the level that stands, and 1 while the next is being built.
    civic: (() => {
      const LINES = ['market', 'farm', 'school', 'camp', 'hospital', 'hall'];
      const seen = new Map<string, [number, number, number, number]>();
      for (const k of Object.keys(s.flags)) {
        if (!k.startsWith('cv:')) continue;
        const [, line, reg] = k.split(':');
        const i = LINES.indexOf(line), lv = s.flags[k];
        if (i >= 0 && lv > 0) seen.set(`${reg}:${i}`, [Number(reg), i, lv, 0]);
      }
      for (const n of Object.values(s.nations)) {
        for (const b of n.queue) {
          const q = b as unknown as { what?: string; item?: string; region?: number };
          const i = q.what === 'civic' ? LINES.indexOf(q.item ?? '') : -1;
          if (i < 0 || q.region === undefined) continue;
          const cur = seen.get(`${q.region}:${i}`);
          if (cur) cur[3] = 1; else seen.set(`${q.region}:${i}`, [q.region, i, 0, 1]);
        }
      }
      return [...seen.values()].flat();
    })(),
    // (A step's picture carries only the towns page, where it is open: the table reads a step's page list for that
    // alone, to keep ground open for a town's buildings (ShowWar's SetTownPlots); the page list the screens show is the
    // month's own picture's.)
    pages: step ? townsPageOnly(s) : pagesOf(s),
    // Oil and supplies in the player's depots (the grand campaign; null for a small country or a scenario), each with
    // the months it will last and its books in words, and every shipping lane to draw over the sea.
    stores: panel(() => storesOf(s)),
    // (Version 59) The reserve of men: how much of what the war opened with is left, in a word and in a sentence.
    men: panel(() => {
      try {
        const m = pictureMen(s);
        if (!m) return null;
        const words = (n: number): string => (n >= 1000000 ? `${(n / 1000000).toFixed(1).replace(/\.0$/, '')} million` : Math.round(n / 1000) * 1000 >= 1000 ? `${(Math.round(n / 1000) * 1000).toLocaleString('en-US')}` : `${Math.round(n)}`);
        return {
          share: Math.max(0, Math.min(1, m.share)), word: m.word, short: m.word === 'Short' || m.word === 'Spent',
          // (A nation with a scale of its own says its reserve in divisions' worth in its first line, the UI director's
          // line 14: the second line, which said it again in figures, is left out for it.)
          // (Under one division the sentence above already says how far off the next one is: "about 0 divisions" told nothing.)
          tip: [m.line, ...(!m.comes && Math.floor(m.divs) >= 1 ? [`That is enough for about ${Math.floor(m.divs)} division${Math.floor(m.divs) === 1 ? '' : 's'}.`] : []),
            m.comes ?? `Each month ${words(m.classMen)} more come of age${m.home < 0.995 ? `, from the ${Math.round(m.home * 100)}% of the homeland still in your hands` : ''}.`,
            `Drawn since the campaign opened: ${words(m.drawn)}.`, 'Every new corps and every replacement comes out of this reserve. When it is spent, nothing new can be raised.', 'Click for the count, and your say over the call-up.'].join('\n'),
        };
      } catch { return null; }
    }),
    // (Version 59) The war cabinet can be switched off by a player who wants the war without the politics.
    // The countries whose armies fight beside the player's: a province crowded with friendly flags shows one, with a count.
    allied: s.human ? Object.keys(s.nations).filter((n) => n !== s.human && s.nations[n].alive && allied(s, n, s.human!)) : [],
    cabinet: (() => { try { const off = cabinetIsOff(s); return s.human && s.flags.open === 1 ? { can: true, off, secure: officeIsSecure(s) } : { can: false, off: false, secure: false }; } catch { return { can: false, off: false, secure: false }; } })(),
    lanes: s.flags.open === 1 ? [
      ...shippingLanes(s).filter((l) => l.kind === 'sea' && l.path.length > 1 && l.state !== 'idle').map((l) => ({ path: l.path.flat(), state: l.state, flow: l.flow })),
      // The player's trade routes, over land and sea, in gold: red where one is cut.
      ...(pictureTrade(s)?.deals ?? []).filter((d) => d.path.length > 1).map((d) => ({ path: d.path.flat(), state: d.state === 'open' ? 'trade' : `trade-${d.state}`, flow: d.full > 0 ? d.pays / d.full : 1 })),
    ] : [],
    // (Release 2, columns.ts) The month's supply columns the player can see: the road from the railhead to the corps as
    // map points (x, y, ...), whose they are ('ours', 'friend', 'theirs'), the lorries sent and lost, the share that got
    // through, and where they were caught (x, y, 1 aircraft or 2 partisans, lorries lost; four numbers a place). Empty
    // while the columns are off.
    // (Release 2, logistics.ts) Also, where those switches are on: the loads that went by horse-drawn wagon ('horse'),
    // whether the column was stocking a forward dump ('fill') or set out from one ('fromDump').
    columns: (() => { try { return columnsView(s).map((v) => ({ nat: v.nat, side: v.side, path: v.points.flat(), lorries: v.lorries, lost: v.lost, share: Math.round(v.share * 100) / 100, hits: v.hits.flatMap((h) => [h.x, h.y, h.by === 'air' ? 1 : 2, h.lost]), horse: v.horse, fill: v.fill, fromDump: v.fromDump })); } catch { return []; } })(),
    // (Release 2, logistics.ts) The forward dumps the player can see: where, whose, the division-months in them, and
    // whether they are still being brought up. Empty while the dumps are off.
    dumps: (() => { try { return dumpsView(s).map((d) => ({ nat: d.nat, side: d.side, x: d.x, y: d.y, region: d.region, stock: d.stock, filling: d.filling, ...(burningAt(s, d.nat, d.region) ? { burning: 1 } : {}) })); } catch { return []; } })(),
    // (Release 2, nicknames.ts) Whether the names corps earn are shown on the flags on the table.
    nickFlags: nicknamesOn(s),
    // (Release 2, airnames.ts) Whether new air groups are named with their arms' own numbers and words.
    airNames: airNamesOn(s),
    // (Release 2, marked.ts) Whether the armies that took his towns are marked in red.
    markedOn: markedOn(s),
    // (Release 2, fleetattack.ts) Whether the player's fleets can be dropped on an enemy fleet to attack it at once.
    fleetAttack: fleetAttackOn(s),
    // (The 1.5.1 patch) A grand campaign, where the OPTIONS row for it is shown (on or off).
    fleetAttackCan: s.flags.open === 1,
    // (Release 2, breakup.ts) Whether the player can split divisions off his corps, and put them back.
    breakUp: breakUpOn(s),
    // (The 1.5 patch) A grand campaign, where the OPTIONS row for it is shown (on or off).
    breakUpCan: s.flags.open === 1,
    // (Release 2, taskforce.ts) Whether the player can make task forces of his fleets: a standing job, refit, and back.
    taskForce: taskForceOn(s),
    // (Release 2, fleetwhy.ts) Whether the admirals give a reason for each fleet they order.
    fleetWhy: fleetWhyOn(s),
    // (Release 2, teams.ts) Whether machine-gun and mortar brigades can be raised in this war (every power's, the computer's too).
    supportTeams: teamsOn(s),
    // (Release 2, arrivalwaits.ts) Whether a dated arrival formed from corps in the field waits while they are at the front.
    fromWait: fromWaitOn(s),
    // (Release 2, rearguard.ts) Whether the player can order a small corps to hold as a rearguard.
    rearguard: rearguardOn(s),
    // (Release 2, rearguard.ts) Whether a rearguard's engineers lay charges on the bridges behind it (the switch as set: it works only with rearguards on).
    rearBridges: s.flags.open === 1 && s.flags.rearBridges === 1,
    // (Release 2, shadow.ts) Whether a fleet of cruisers can be set to shadow an enemy fleet.
    shadow: shadowOn(s),
    // (Release 2, voyage.ts) Whether each fleet keeps a voyage log on its page.
    voyageLog: voyageOn(s),
    // (Release 2, the sea field's sailor rules: battle/sea/ticket.ts) Whether men go into the water when a ship goes down.
    sailors: sailorsOn(s),
    // (Release 2, the sea field's own water: battle/sea/ticket.ts) Whether captains mind their own side's torpedoes.
    ownWater: ownWaterOn(s),
    // (Release 2, mines.ts) Whether fleets can lay mines at sea, and the fields the player knows of: his side's and the enemy's he has found.
    seaMines: seaMinesOn(s),
    mines: minesSeen(s),
    // (Release 2, atom.ts) Whether the atomic project is in this campaign.
    atomBomb: atomOn(s),
    // (Release 2, heavyseas.ts) Whether gales blow at sea, and the seas in a gale this month.
    heavySeas: heavySeasOn(s),
    gales: [...galeSeas(s)],
    // (Release 2, harbourstrike.ts) Whether a carrier fleet's page offers a strike on an enemy harbour from the air.
    carrierStrike: carrierStrikeOn(s),
    // (Release 2, roused.ts) Whether America's entry waits on its patience, not on a date (the switch as set: it reads at the stops that keep no book).
    roused: rousedSet(s),
    // (Release 2, parley.ts) Whether a beaten enemy signs a peace for the asking (the switch as set: it reads only a war Japan is in, on the whole-world chart, at the stops that keep no book).
    parley: parleySet(s),
    // (Release 2, pacific.ts) Whether a landing in the Pacific is bound by the country's own shipping and not by history's dated landing ships (the switch as set: it reads on the whole-world chart, at the stops that keep no book).
    shoreFree: shoreFreeSet(s),
    // (Release 2, takenheld.ts) Whether taken ground nobody holds goes back to its people (the switch as set: it reads beyond Europe on the whole-world chart, at the stops that keep no book).
    takenHeld: takenSet(s),
    // (Release 2, berths.ts) Whether a raid on a harbour goes for the big ships and a computer's fleet in a tense peace spends some months at sea (the switch as set: it reads in the grand campaign).
    berths: berthsSet(s),
    // (Release 2, wider.ts) Whether the player of a smaller country may call up more of its people than the yearly classes bring (the switch as set: it reads in the grand campaign).
    widerCall: widerSet(s),
    // (Release 2, exile.ts) Whether the player's government sails to his colonies and fights on when his home country falls (the switch as set: it reads on the whole-world chart).
    exile: exileSet(s),
    // (Release 2, roads.ts) Whether the computer's Japan chooses among several plans of war, the choice differing from war to war (the switch as set: it reads on the whole-world chart, at the stops that keep no book, and never for a player's Japan).
    roads: roadsSet(s),
    wingByDate: wingByDateOn(s),
    // (Release 2, shadow.ts) Whether a shadow's fuel runs out and a fresh squadron takes over (the switch as set: it works only with shadowing on).
    shadowRelay: s.flags.open === 1 && s.flags.shadowRelay === 1,
    // (Release 2, navy.ts) Whether a fleet seeks battle at most once a month, by order or at a month's end.
    seekOnce: seekOnceOn(s),
    // (Release 2, navy.ts) Whether a fleet moved to withdraw or to cover a landing keeps a beat in its new base's reach.
    beatReach: beatReachOn(s),
    // (Release 2, buildings.ts) Whether a conquered town can put up every kind of building once it has settled.
    settledTowns: settledTownsOn(s),
    // (Release 2, buildings.ts; Brian 9 December 2026) A second builders' yard, town titles, bombed buildings.
    secondYard: yardsOn(s), townTitles: titlesOn(s), bombedBuildings: bombedOn(s),
    // (Release 2, buildings.ts; Brian 9 December 2026, "yes to add") Towns that grow, town governors, air-raid shelters.
    townsGrow: townsGrowOn(s), governors: governorsOn(s), shelters: sheltersOn(s),
    // (Release 2, railtowns.ts; Brian 10 December 2026, "yes to all") Rail towns, evacuate the works, builders or soldiers.
    railTowns: railTownsOn(s), evacWorks: evacWorksOn(s), buildersSoldiers: buildersSoldiersOn(s),
    // (Release 2, pressed.ts) Whether captured tanks are pressed into service; (airpages.ts) whether a bomber group's page has THE CREWS.
    pressedTanks: pressedOn(s),
    crewRoll: crewRollOn(s),
    // (Release 2) The war diary (diary.ts), the 'held the line' medal (heldline.ts) and supply dumps that burn (dumpfires.ts).
    warDiary: diaryOn(s), heldLine: heldOn(s), dumpFires: dumpFiresOn(s),
    // (Release 2, armistice.ts) Whether the armistice leaves Vichy France an army at home.
    armisticeArmy: armisticeArmyOn(s),
    // (Release 2, batch 3) Worn out in the line (wornout.ts).
    wornOut: wornOn(s),
    // (Release 2, batch 3) Field hospitals (fieldhospitals.ts).
    fieldHospitals: hospOn(s),
    // (Release 2, batch 3) Radio intercepts (intercepts.ts): words only.
    intercepts: interceptsOn(s),
    // (Release 2, support.ts; the land playtest's ODDS-4) Whether a line's anti-tank guns go by research, never the year.
    gunsByResearch: gunsByResearchOn(s),
    // (Release 2, realluck.ts; the land playtest's ODDS-6 to ODDS-8, Brian 22 December 2026) Luck like real battles.
    realLuck: realLuckOn(s),
    // (Release 2, tankcard.ts; the land playtest's ODDS-5 and ODDS-2) Whether tanks hold against tanks, and whether the odds count how good each side's are.
    tankStand: tankStandOn(s), tankWorth: tankWorthOn(s),
    // (Release 2, bargains.ts; Brian 8 December 2026) Whether the neutrals sell their goods to the countries at war.
    bargains: bargainRules(s),
    // (Release 2; Brian 8 December 2026 23:03Z, "do all 3") Split the sale, the border watch, surplus arms: the switches as set.
    splitSale: splitSaleOn(s), borderWatch: watchOn(s), surplusArms: surplusOn(s),
    // (Release 2; Brian 22 December 2026 02:54Z, "go") The weather over the war, weather stations, squeezing the occupied
    // land (sky-land-pages.ts): the switches as set, and this month's sky for the map's own sky layer (none with the weather off).
    weatherOver: skyOn(s), wxStations: stationsSet(s), squeezeLand: squeezeOn(s), skies: panel(() => skyZones(s)),
    // (Release 2; Brian 23 December 2026, "keep going") Attacking under a storm and bread trains (storm-bread-pages.ts), as set.
    stormWait: stormWaitSet(s), breadTrains: breadOn(s),
    // (Release 2; Brian 9 December 2026 17:59Z, yes to all three) The unit cards' ideas: veteran cadres, rush orders,
    // refill from the card (unitcards.ts): the switches as set.
    vetCadres: vetCadresOn(s), rushOrders: rushOn(s), refillCards: refillOn(s),
    // (Release 2; Brian 9 December 2026 20:49Z "yes to add") The second three: retrain a corps, build your own corps,
    // battle traits (unitcards.ts): the switches as set.
    retrainCorps: retrainOn(s), ownCorps: ownCorpsOn(s), battleTraits: traitsOn(s),
    // (Release 2; Brian 10 December 2026 13:26Z "yes to all") The third three: old habits, hand-me-down guns, battle
    // groups (unitcards.ts): the switches as set.
    oldHabits: oldHabitsOn(s), handDownGuns: handDownOn(s), battleGroups: battleGroupsOn(s),
    // (Release 2, townqueue.ts) Whether the player can queue the next buildings for his towns.
    townQueue: townQueueOn(s),
    // (Release 2, citydefences.ts) Whether searchlights can be built, the guns fight by night by what they see and a
    // garrison fortifies its town (the town's heavy guns fire on attacking tanks only under the sub-switch flakGround).
    cityDefences: cityDefencesOn(s),
    // (Release 2) The two switches as the options page shows them: whether this is a grand campaign that can carry them,
    // whether the columns run, and whether they can still be switched (in the campaign's opening month only).
    r2Switches: s.flags.open === 1,
    columnsOn: columnsAreOn(s),
    columnsCan: columnsSettable(s),
    // (Release 2, game.ts) True reach as the options page shows it: whether it runs, and whether it can still be switched
    // (only as a September 1939 war opens, in its first month).
    trueReachOn: trueReach(s),
    trueReachCan: trueReachSettable(s),
    // (Release 2, logistics.ts) The three supply orders' switches as thrown (each does something only with the columns on).
    lorryShiftSet: logisticsSet(s, 'lorryShift'),
    wagonsSet: logisticsSet(s, 'wagons'),
    dumpsSet: logisticsSet(s, 'dumps'),
    // (Release 2, the spies thread of 24 November 2026) The secret war's one switch as the options page shows it: whether
    // any of release 2's spying is on in this campaign, and whether it can still be switched (its opening month only).
    secretWar: (() => { try { return secretWarOn(s); } catch { return false; } })(),
    secretWarCan: (() => { try { return secretWarSettable(s); } catch { return false; } })(),
    // (Release 2, spycraft.ts; Brian 9 December 2026: yes to three spy ideas) Night drop, cover stories, radio hunters: the switches as set.
    spyDrop: dropOn(s), spyCover: coverOn(s), spyRadio: radioOn(s), spyDropCost: dropCost(), spyDropRisk: dropRiskPct(),
    // (Release 2, spyops.ts; Brian 9 December 2026: yes to Dummy armies, Arm the resistance, Prisoner swaps: each its Options row.)
    opsDummy: dummyOn(s), opsArms: armsOn(s), opsSwap: swapOn(s), opsDummyCost: dummyCost(), opsArmsCost: armsCost(),
    // (Release 2, spyreport.ts; Brian 10 December 2026: false reports, ghosts on the map and in the odds) its Options switch.
    spyLies: liesOn(s),
    // (Release 2, spychecks.ts; Brian 22 December 2026 "go": three ways to check a spy report) their Options switches, and
    // for the look at an enemy army beside his front, whether a patrol can go there and what it would cost.
    spyPrisoners: prisonersOn(s), spyPatrols: patrolsOn(s), spyPapers: papersOn(s),
    patrolAt: panel(() => patrolPlaces(s)) ?? [],
    // (Release 2, radiosilence.ts and escapelines.ts; Brian 23 December 2026 "keep going") their Options switches, and for
    // the card of an army of his own the order to go off the air, or back on.
    radioSilence: silenceOn(s), escapeLines: escapeOn(s),
    quietAt: panel(() => quietPlacesAt(s, humanUp(s) && !onEve(s))) ?? [],
    // (Release 2, staffcards.ts; Brian 15 December 2026 "do all 3": the computer opponent plans like a general) its Options switch.
    staffPrepares: staffCardsOn(s),
    // (Release 2, spystaff.ts; the same ask, piece 2: the enemy's spies serve his general) its Options switch.
    staffSpies: staffSpiesOn(s),
    // (Release 2, staffdummy.ts; the same ask, piece 3: the enemy's dummy armies) its Options switch.
    staffDummies: staffDummyOn(s),
    // (Release 2, staffchecks.ts; the same ask, piece 4: the enemy checks your dummy armies) its Options switch.
    staffChecks: staffChecksOn(s),
    staffRetools: staffRetoolsOn(s),
    // (Release 2, staffknows.ts: the enemy under your fog.)
    staffFog: staffFogOn(s),
    // (Release 2, airfog.ts: scout before you raid, the fog on raids.)
    raidFog: raidFogOn(s),
    openings: openingsOn(s), // (release 2, opening.ts: countries take their chance)
    // (Release 2, captured.ts: captured orders.) The switch, and the orders the player holds this month: each set in a
    // sentence, the provinces it shows him, and its plan's arrows in the shape the watch of the enemy's month draws
    // (near-moves.ts: an army coming at him), with what each arrow is ('plan': blow, thrust, gather, landing).
    foreseen: foreseenOn(s), // (release 2, foreseen.ts: he has read your book)
    captured: capturedOn(s),
    orders: panel(() => (capturedOn(s) ? ordersView(s).map((o) => ({
      from: o.from, name: o.name, at: o.at, place: o.place, general: o.general, until: o.untilLabel, line: o.line, seen: o.seen,
      arrows: o.arrows.map((a) => ({ kind: 'move', from: a.from, to: a.to, nat: a.nat, war: true, corps: a.corps, divs: null, plan: a.kind })),
    })) : [])),
    // Research teams of the player's with nothing to do: they never choose their own work, so the game says so.
    idle: panel(() => s.human ? pictureIdle(s, s.human) : 0),
    // The members of the League, the third alliance: their ground is shown in its own colour.
    league: leagueMembers(s).map((n) => n.id),
    nations: Object.fromEntries(Object.values(s.nations).map((n) => [n.id, {
      name: n.name, adj: n.adj, alive: n.alive, standing: standOf(n.id), atWar: n.atWar,
    }])),
  };
}

/** Money as the player sees it: a production point is shown as BUDGET.scale (a hundred), in whole numbers. */
const shown = (pp: number): number => Math.round(pp * BUDGET.scale);
const inHand = (pp: number): number => (pp >= 0 ? Math.floor(pp * BUDGET.scale + 1e-6) : shown(pp));

/** What a nation's treasury gains in a month, after its forces are paid for, in production points (0 where there is no ledger). */
const netOf = (s: Game, nat: string): number => { try { return ledgerOf(s, nat).net; } catch { return 0; } };
/**
 * The words for an order the treasury cannot pay for yet: how far short it is, what the treasury holds, and how many
 * months of saving that is at this month's earnings. (Brian, 8 December 2026, as Sweden: "i also couldnt build any
 * units". A smaller country at peace earns little, and its cheapest corps was months of saving away without a word of
 * how many.) `net` is asked for only when an order is short, as the ledger is long to work out.
 */
function shortWords(cost: number, pp: number, net: () => number, locale = 'en'): string {
  const have = inHand(pp), short = Math.max(1, shown(cost) - have), gain = shown(net());
  const months = gain > 0 ? Math.ceil(short / gain - 1e-9) : 0;
  const when = gain <= 0 ? ' At this month\'s earnings it is not growing.'
    : ` It gains about ${gain.toLocaleString(locale)} a month, so this is ${months === 1 ? 'a month' : `${months} months`} of saving away.`;
  return `${short.toLocaleString(locale)} short: the treasury holds ${have.toLocaleString(locale)}.${when}`;
}
/** netOf asked once, and only if asked: one ledger for a whole list of offers. */
const netOnce = (s: Game, nat: string): (() => number) => { let v: number | null = null; return () => (v ??= netOf(s, nat)); };

/**
 * The player's treasury in a few numbers, for the plate that is always on screen: what is in hand, what comes
 * in each month, what the forces cost, and what is left. `budget` is true in the grand campaign, where upkeep
 * is charged and the treasury can run into debt; in the scenarios only income is counted.
 */
function treasuryOf(s: Game, nat: string) {
  const L = ledgerOf(s, nat);
  return {
    pp: Math.floor(s.nations[nat].pp),
    income: Math.round(income(s, nat)),
    pc: Math.floor(s.nations[nat].pc),
    orders: ((book) => s.nations[nat].queue.map((b) => orderLine(s, b, book)))(ordersBookOf(s)),
    scale: BUDGET.scale,
    budget: L.budget,
    money: inHand(L.treasury),
    gross: shown(L.gross),
    upkeep: shown(L.upkeepTotal),
    net: shown(L.net),
    debt: L.debt,
  };
}

/** The player's books in full. Every amount is money as the player sees it. */
function ledger() {
  const s = game();
  const me = s.human;
  if (!me) return null;
  const L = ledgerOf(s, me);
  const line = (l: { label: string; amount: number; count?: number }) => ({ label: l.label, amount: shown(l.amount), count: l.count ?? 0 });
  const orders = ((book) => s.nations[me].queue.map((b) => ({ ...orderLine(s, b, book), cost: shown(b.cost) })))(ordersBookOf(s));
  return {
    nation: s.nations[me].name,
    date: turnToDate(s.turn).label,
    budget: L.budget,
    money: inHand(L.treasury),
    gross: shown(L.gross),
    upkeepTotal: shown(L.upkeepTotal),
    net: shown(L.net),
    debt: L.debt,
    // How deep the debt may go before the lenders stop, and what it does to the army meanwhile.
    debtFloor: shown(BUDGET.debt.floor * Math.max(1, L.gross)),
    income: L.income.map(line),
    changes: L.changes.map(line),
    upkeep: L.upkeep.map(line),
    provinces: L.provinces.map((p) => ({
      id: p.id, name: p.name, land: shown(p.land), port: shown(p.port), oil: shown(p.oil), fac: shown(p.fac), capital: shown(p.capital), total: shown(p.total),
      home: s.regions[p.id].owner === me,
    })),
    orders,
    onOrder: orders.reduce((sum, o) => sum + o.cost, 0),
    // (Release 2, the MONEY board) The quickest ways to earn more, and what the savings buy month by month.
    ...((money, net) => {
      let ways: MoneyWay[] = [];
      try { ways = L.budget ? waysToEarn(s, me, money, net) : []; } catch { ways = []; }
      let track: ReturnType<typeof savingsTrack> = [];
      try { track = L.budget ? savingsTrack(s, me, money, net, ways) : []; } catch { track = []; }
      return { ways, track, atWar: s.nations[me].atWar.length > 0 };
    })(inHand(L.treasury), shown(L.net)),
  };
}

// ---- What each city has on order (Brian's ask of 15 November 2026; the design director's rulings 46 and 57) ----
// (The rules' own shared call of Version 78, `cityOrders` in orders.ts: one working-out for the browser page and for
// this game. The badge, the pointer's list and the city card all read it through here. Ruling 57: the sign is the
// unit ready soonest; the count is the orders there of exactly what the sign shows; the plus says other kinds of
// unit are on order there too; works take no badge.)

/** The rules' book of what is on order place by place, as the player may know it. */
function ordersBookOf(s: Game): CityBook[] {
  // (asked once a picture: the badges, the plates and the treasury each read it, inPicture above)
  return inPicture(s, 'book', () => {
    const me = s.human;
    return me && s.nations[me]?.alive ? ordersBook(s, me) : [];
  });
}

/**
 * Every place with something on order that the player may know of, for its one badge and for the pointer's list:
 * his own, and another country's where an agent of his reports it. A place with only works under way has no sign.
 */
function cityOrdersOf(s: Game) {
  return ordersBookOf(s).map((c) => ({
    region: c.region, sign: c.badge?.mark ?? '', star: !!c.badge?.starred, count: c.badge?.count ?? 0, plus: !!c.badge?.plus,
    months: c.badge?.months ?? c.months, total: c.units, spied: c.spied,
    head: `${c.spied ? 'Your agent reports: ' : ''}${c.summary}`,
    lines: c.lines.map((l) => `${upFirst(l.label)}, ready ${readyWhen(l.months)}`),
  }));
}

// ---- The city at a glance (release 2) ----
// Brian, 22 November 2026: "i want it to be easy to know which units are being built in each city, which units are
// garrisoned in the city, and which builds are being built or repaired". The art director's spec of the same day
// (r2-city-glance-spec.md): a plate under each town's name with up to four marks, garrison, on order, going up and
// damaged, a card the pointer opens with a line for each, and the city panel's AT A GLANCE tab on three shelves. The
// design director's check: display only, nothing here changes a game. What a town holds is the corps inside its walls
// and its own guard; what flies from it and lies in its harbour is told beside them. Planes and ships on order say
// what they will join, never the city as a promise. Another country's town shows only what the player's agents and
// scouts have seen of it, with the age of the report, and never the true list.

/** How the player knows a town: his own (or an ally's), only through reports, or not at all. */
type GlanceSight = { own: boolean; ally: boolean; spied: boolean; agent: boolean; known: Corps[]; ago: number };

function glanceSight(s: Game, id: number, seen: Uint8Array, ally?: (nat: string) => boolean): GlanceSight | null {
  const me = s.human, r = s.regions[id];
  if (!me || !r || !s.nations[me]?.alive) return null;
  const inside = garrisonOf(r).filter((c) => !c.dead);
  if (r.ctrl === me) return { own: true, ally: false, spied: false, agent: false, known: inside, ago: 0 };
  if (ally ? ally(r.ctrl) : allied(s, r.ctrl, me)) return { own: false, ally: true, spied: false, agent: false, known: inside, ago: 0 };
  // (another country's town: only the corps his side has identified, and the newest report's age; an agent of his at
  // work in the very place sees the whole garrison this month. Without one, a corps is named in the town only where
  // the town is in full sight, the rule the map's own pieces keep: a report says who a corps is, not where it stands now.)
  const agent = !!agentAt(s, id, me);
  let ago = agent ? 0 : -1;
  const known: Corps[] = [];
  if (agent || seen[id] >= 2) {
    for (const c of inside) {
      const k = agent ? { level: 'exact', age: 0 } : corpsKnown(s, c, me);
      if (k.level === 'none') continue;
      known.push(c);
      ago = ago < 0 ? k.age : Math.min(ago, k.age);
    }
  }
  if (!agent && !known.length && !(seen[id] > 0)) return null;
  return { own: false, ally: false, spied: true, agent, known, ago };
}

/**
 * A corps' strength, 0 to 1, as the player may know it: the truth for his own side's, in a town his agent watches and
 * from a report of this month; from an older report, the middle of the report's band, as the map's piece shows it.
 */
function glanceStr(s: Game, c: Corps, see: GlanceSight): number {
  let v = c.str;
  if (!see.own && !see.ally && !see.agent && corpsKnown(s, c, s.human).level === 'report') {
    try { const card = corpsKnownAs(s, c); if (card) v = ((card.strLo ?? c.str) + (card.strHi ?? c.str)) / 2; } catch { /* the truth's own band */ }
  }
  return Math.max(0, Math.min(1, v));
}

/** A town's damage as the player may know it: the share of the town in ruins (damaged cities), and its wrecked factories. */
function glanceDamage(s: Game, id: number, see: GlanceSight, seen: Uint8Array) {
  const r = s.regions[id];
  if (!see.own && !see.ally && !see.agent && !(seen[id] > 0)) return null;
  const ruin = repairView(s, id, false); // (the share in ruins alone: what a repair would bring back is not reckoned for every town at every look)
  let lost = 0;
  try { lost = r.fac > 0 ? Math.max(0, r.fac - workingFactories(s, r)) : 0; } catch { lost = 0; }
  const town = ruin && ruin.damage > 0 ? ruin.pct : 0;
  const plants = r.fac > 0 ? Math.round((lost / r.fac) * 100) : 0;
  const pct = Math.max(town, plants);
  if (pct <= 0) return null;
  return { pct, town, lost, fac: r.fac, ruin: ruin && ruin.damage > 0 ? ruin : null };
}

const sayDivs = (d: number): string => `${d} div`;
const sayMonths = (m: number): string => (m <= 0 ? 'now' : `${m} mo`);
const joinWords = (xs: string[]): string => (xs.length <= 1 ? xs[0] ?? '' : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
/** A corps' name as the player says it: his own plainly ("Third Army"), another country's with its adjective. */
const glanceName = (s: Game, c: Corps): string => (c.nat === s.human ? c.name : corpsNamed(s, c.nat, c.name));
/** How much of the town's guard is still on its feet, 0 to 1 (what bombardment and storms have not put out of action). */
const guardLeft = (s: Game, id: number): number => 1 - Math.max(0, Math.min(100, (s.flags as Record<string, number>)[`guard:${id}`] ?? 0)) / 100;

// (Release 2, the art director's read of run 2, 22 November: a town held by its own guard alone says nothing new, and
// 70 such plates buried the ones that matter. It wears its "guard" plate only inside the enemy's reach this month,
// where it is news; elsewhere the plate is quiet, and "guard" stays in the hover card and the panel. The enemy's
// reach is the release 1 reach of the armies the player can see.)
// (The rules builder, 25 November 2026: the answer is kept only inside one picture. It was kept between pictures while
// the enemy's corps and the provinces' holders were the same, but the reach also turns on the player's own corps, the
// friends, supply, bridges, mines and the enemy's full moves, so a plate could stay quiet beside an enemy who had just
// come up. A picture is drawn from one state of the war, so inside one the answer cannot go stale; outside a picture it
// is worked out afresh. It is asked once a picture today, by the town plates.)
function guardReach(s: Game, me: string): Set<number> {
  return inPicture(s, `guard:${me}`, () => {
    try { return enemyReach(s, (id) => s.regions[id]?.ctrl === me); } catch { return new Set<number>(); }
  });
}

/** Every town the player may know something of, with its plate's marks and a line of words for each mark. */
function glanceMarks(s: Game, seen: Uint8Array) {
  const me = s.human;
  if (!me || !s.nations[me]?.alive) return [];
  let book: CityBook[] = [];
  try { book = ordersBookOf(s); } catch { book = []; }
  const byRegion = new Map(book.map((c) => [c.region, c] as const));
  const out: {
    region: number; own: boolean; spied: boolean; ago: number;
    garr: number; guard: boolean; quiet: boolean; garrFig: string; garrWords: string;
    orderFig: string; orderWords: string;
    up: number; upFig: string; upWords: string;
    dmg: number; dmgFig: string; dmgWords: string;
  }[] = [];
  let reach: Set<number> | null = null;
  // (Speed, the far map.) Asked once a picture, not once a town: whether a country is his ally (as glanceSight asks it,
  // allied(holder, him)), and how many of his air groups and of his fleets in port each town has, counted as the plate
  // counts them. Nothing in a picture moves them.
  const sides = new Map<string, boolean>();
  const ally = (nat: string): boolean => { let v = sides.get(nat); if (v === undefined) sides.set(nat, (v = allied(s, nat, me))); return v; };
  let airAt: Map<number, number> | null = null, shipsAt: Map<number, number> | null = null;
  const countAt = (m: Map<number, number>, at: number): void => { m.set(at, (m.get(at) ?? 0) + 1); };
  for (const r of s.regions) {
    const see = glanceSight(s, r.id, seen, ally);
    if (!see || see.ally) continue; // (an ally's towns keep their names alone: the plates are for his own and his enemies')
    // Garrison: divisions inside the walls, rounded, and the town's own guard (an enemy's guard only where an agent sees it).
    const divs = see.known.reduce((n, c) => n + c.divs * glanceStr(s, c, see), 0);
    let guard = 0;
    try { guard = see.own || see.agent ? guardOf(s, r) : 0; } catch { guard = 0; }
    const garr = see.known.length ? Math.max(1, Math.round(divs + guard)) : 0;
    const guardOnly = !see.known.length && guard > 0;
    const names = see.known.map((c) => glanceName(s, c));
    // (his own armies standing in the open country of the province are not inside the walls: said after the garrison)
    const outside = see.own ? r.units.filter((c) => !c.dead && c.nat === me && c.kind !== 'fort').length : 0;
    if (see.own && !airAt) {
      airAt = new Map();
      for (const f of s.airFleets) if (f.nat === me && f.ship === undefined && f.ftr + f.bmr >= 1) countAt(airAt, f.base);
      shipsAt = new Map();
      for (const f of s.fleets) if (f.nat === me && f.stance === 'port' && shipsIn(f.ships) > 0) countAt(shipsAt, f.base);
    }
    const air = see.own ? airAt!.get(r.id) ?? 0 : 0;
    const ships = see.own ? shipsAt!.get(r.id) ?? 0 : 0;
    const besides = [outside ? `${outside} corps in the field outside` : '', air ? `${air} air group${air === 1 ? '' : 's'} based here` : '', ships ? `${ships} fleet${ships === 1 ? '' : 's'} in port` : ''].filter(Boolean);
    const who = names.length > 3 ? `${names.length} corps` : joinWords(names);
    const garrWords = garr || guardOnly
      ? `${guardOnly ? "the town's own guard" : `${who}${guard > 0 ? ' and the guard' : ''}`}${besides.length ? ` \u00B7 ${besides.join(', ')}` : ''}`
      : '';
    // On order: the units forming here, the next ready first (the badge's own grammar); works go up under scaffolding.
    const c = byRegion.get(r.id);
    const units = c ? c.lines.filter((l) => l.unit) : [];
    const works = c ? c.lines.filter((l) => !l.unit) : [];
    let orderFig = '', orderWords = '';
    if (units.length) {
      const first = units[0];
      const same = units.filter((l) => l.mark === first.mark && l.elite === first.elite).length;
      orderFig = sayMonths(first.months);
      orderWords = `${same === 1 ? first.label : `${same} ${first.plural}`}${units.length > same ? `, then ${units.length - same} more` : ''}`;
    }
    let up = -1, upFig = '', upWords = '';
    if (works.length) {
      const next = works.slice().sort((a, b) => a.months - b.months || a.id - b.id)[0];
      up = next.months;
      upFig = sayMonths(next.months);
      upWords = `${next.label}${works.length > 1 ? `, then ${works.length - 1} more` : ''}`;
    }
    // Damaged: the share of the town in ruins, or of its factories wrecked, whichever is more.
    const hurt = glanceDamage(s, r.id, see, seen);
    let dmgFig = '', dmgWords = '';
    if (hurt) {
      dmgFig = `${hurt.pct}%`;
      const bits: string[] = [];
      if (hurt.town > 0) bits.push(`the town ${hurt.town}% in ruins`);
      if (hurt.lost > 0) bits.push(`${hurt.lost} of ${hurt.fac} ${hurt.fac === 1 ? 'factory' : 'factories'} wrecked`);
      dmgWords = `${bits.join(', ')}${see.own && hurt.ruin && hurt.ruin.why === null ? `, repair ${moneyWords(hurt.ruin.cost)}` : ''}`;
    }
    if (!garr && !guardOnly && !orderFig && up < 0 && !hurt) continue;
    // (the guard alone, out of the enemy's reach: no "guard" on the plate, and no plate if it has nothing else to say)
    let quiet = false;
    if (guardOnly && see.own) {
      if (!reach) reach = guardReach(s, me);
      quiet = !reach.has(r.id);
    }
    out.push({
      region: r.id, own: see.own, spied: see.spied, ago: see.spied ? see.ago : -1,
      garr, guard: guardOnly, quiet, garrFig: guardOnly ? 'guard' : garr ? sayDivs(garr) : '', garrWords,
      orderFig, orderWords, up, upFig, upWords, dmg: hurt?.pct ?? 0, dmgFig, dmgWords,
    });
  }
  return out;
}

/** The ship classes a fleet holds, the biggest first: "2 battleships, 4 destroyers". */
function shipsWords(f: { ships: Record<string, number> }): string {
  const parts: string[] = [];
  for (const k of ['bb', 'cv', 'ca', 'dd', 'ss'] as const) {
    const n = Math.round(f.ships[k] ?? 0);
    const spec = (NAVY.classes as Record<string, { one: string; many: string }>)[k];
    if (n > 0 && spec) parts.push(`${n} ${n === 1 ? spec.one : spec.many}`);
  }
  return parts.slice(0, 2).join(', ') || 'no ships';
}

/** The city panel's AT A GLANCE tab: its three shelves, garrison, on order here, building and repairs, and its foot line. */
function glanceShelves(s: Game, id: number) {
  const me = s.human, r = s.regions[id];
  if (!me || !r) return null;
  const seen = sight(s);
  const see = glanceSight(s, id, seen);
  if (!see) return null;
  // GARRISON: the armies inside the town, its guard, the air groups based here and the fleets in its harbour; and his
  // own armies standing in the open country outside, said as such.
  const garrison: { kind: string; sign: string; name: string; line: string; share: number; id: number }[] = [];
  // (The Mac pictures of 22 November: the header counts divisions at their strength, "1 div", while First Army's card
  // said "2 divisions" at half strength. A corps under strength says so on its card, so the two agree.)
  // (The art director's read of run 3, 22 November: Tula's header said "2 div" over a corps of "3 divisions · 71%
  // strength", two counts side by side. The card now counts the header's way too: "3 divisions at 71% strength,
  // worth 2", the worth being what the header adds up, divisions times strength. A worth under one is said to a tenth.)
  const strWords = (c: Corps, share: number): string => {
    if (share >= 0.95) return '';
    const sure = see.own || see.ally || see.agent || corpsKnown(s, c, s.human).level !== 'report';
    const worth = c.divs * share, about = sure ? '' : 'about ';
    const worthSaid = worth >= 0.95 ? String(Math.round(worth)) : (Math.round(worth * 10) / 10).toFixed(1);
    // (The UI director's HUD read, 22 November: mend 6. On Tula's card the line broke between "worth" and its figure,
    // leaving "2" alone on a third line. "worth 2" and "worth about 2" are held by no-break spaces: it breaks before "worth".)
    return ` at ${about}${Math.round(share * 100)}% strength, worth ${sure ? '' : 'about '}${worthSaid}`;
  };
  for (const c of see.known) {
    const share = glanceStr(s, c, see);
    garrison.push({ kind: 'army', sign: c.kind === 'fort' ? 'defence' : c.airborne ? 'para' : c.kind, name: glanceName(s, c), line: `1 corps \u00B7 ${c.divs} division${c.divs === 1 ? '' : 's'}${strWords(c, share)}${c.nat !== r.ctrl ? ` \u00B7 ${s.nations[c.nat]?.adj ?? c.nat}` : ''}`, share, id: c.id });
  }
  let guard = 0;
  try { guard = see.own || see.ally || see.agent ? guardOf(s, r) : 0; } catch { guard = 0; }
  if (guard > 0) {
    garrison.push({ kind: 'guard', sign: 'defence', name: 'Town guard', line: `${(Math.round(guard * 10) / 10).toFixed(1)} div \u00B7 ${see.known.length ? 'beside the garrison' : 'holds alone'}`, share: guardLeft(s, id), id: -1 });
  }
  if (see.own || see.ally) {
    for (const f of s.airFleets) {
      if (f.base !== id || f.ship !== undefined || f.ftr + f.bmr < 1 || !(f.nat === me || allied(s, f.nat, me))) continue;
      const ftr = Math.round(f.ftr), bmr = Math.round(f.bmr);
      const est = Math.max(1, (f.est?.ftr ?? 0) + (f.est?.bmr ?? 0) + (f.extra?.ftr ?? 0) + (f.extra?.bmr ?? 0));
      garrison.push({ kind: 'air', sign: bmr > ftr ? 'bmr' : 'ftr', name: f.name, line: `${[ftr ? `${ftr} fighters` : '', bmr ? `${bmr} bombers` : ''].filter(Boolean).join(', ')} \u00B7 based here`, share: Math.max(0, Math.min(1, (f.ftr + f.bmr) / est)), id: f.id });
    }
    for (const f of s.fleets) {
      if (f.base !== id || f.stance !== 'port' || shipsIn(f.ships) <= 0 || !(f.nat === me || allied(s, f.nat, me))) continue;
      garrison.push({ kind: 'fleet', sign: f.ships.cv > 0 ? 'cv' : f.ships.ss > 0 && f.ships.bb + f.ships.ca + f.ships.dd === 0 ? 'ss' : 'hull', name: f.name, line: `${shipsWords(f)} \u00B7 in port`, share: Math.max(0, Math.min(1, f.ready)), id: f.id });
    }
    for (const c of r.units) {
      if (c.dead || c.nat !== me) continue;
      if (c.kind === 'fort') continue;
      garrison.push({ kind: 'field', sign: c.airborne ? 'para' : c.kind, name: glanceName(s, c), line: `${c.divs} division${c.divs === 1 ? '' : 's'} \u00B7 in the field outside the town`, share: Math.max(0, Math.min(1, c.str)), id: c.id });
    }
  }
  const divsIn = see.known.reduce((n, c) => n + c.divs * glanceStr(s, c, see), 0);
  const garrDivs = see.known.length ? Math.max(1, Math.round(divsIn + guard)) : 0;
  const airN = garrison.filter((g) => g.kind === 'air').length, fleetN = garrison.filter((g) => g.kind === 'fleet').length;
  // (the UI director's HUD read, 22 November: "1 div · 1 air group", "2 air groups", never a bare "1 air")
  const garrHead = [garrDivs ? sayDivs(garrDivs) : guard > 0 ? 'guard' : '', airN ? `${airN} air group${airN === 1 ? '' : 's'}` : '', fleetN ? `${fleetN} fleet${fleetN === 1 ? '' : 's'}` : ''].filter(Boolean).join(' \u00B7 ');
  // ON ORDER HERE: one row an order of a unit, with what planes and ships will join; then the dated arrivals.
  let book: CityBook[] = [];
  try { book = ordersBookOf(s); } catch { book = []; }
  const c = book.find((x) => x.region === id);
  const orders: { sign: string; star: boolean; name: string; line: string; share: number; months: number; id: number; fresh: boolean }[] = [];
  const works: typeof orders = [];
  // (where each wing on order would go, by the very choice its delivery makes, every wing ahead of it in the queue
  // counted in first: the group on its field with room for it, else a new group founded there, else the strongest of
  // its kind elsewhere, said with its base)
  let plan: ReturnType<typeof airJoinsPlan> = new Map();
  if (c && !c.spied) { try { plan = airJoinsPlan(s, c.holder); } catch { plan = new Map(); } }
  for (const l of c?.lines ?? []) {
    const b = s.nations[c!.holder]?.queue.find((q) => q.id === l.id);
    let joins = '';
    if (!c!.spied && b && b.what === 'air') {
      const to = plan.get(b.id) ?? null;
      const at = (base: number): string => (base === id ? '' : ` at ${s.regions[base]?.name ?? 'its base'}`);
      // (the code checker, 22 November: two new groups on one field are told apart, "forms a second new air group here")
      const which = !to || to.nth <= 1 ? 'new' : `${['second', 'third', 'fourth', 'fifth'][to.nth - 2] ?? 'further'} new`;
      joins = !to ? 'goes to the air reserve'
        : to.found ? (to.first ? `forms a ${which} air group${to.base === id ? ' here' : at(to.base)}` : `joins the ${which} air group${to.base === id ? ' formed here' : at(to.base)}`)
        : `joins ${to.name}${at(to.base)}`;
    } else if (!c!.spied && b && b.what === 'ship') {
      if (b.item === 'tp') joins = 'joins the sea lift';
      else {
        let f: { name: string } | null = null;
        try { f = joinsFleet(s, me, (b.item ?? 'dd') as 'bb' | 'cv' | 'ca' | 'dd' | 'ss', id); } catch { f = null; }
        joins = f ? `joins the ${f.name}` : 'forms a new fleet at this yard';
      }
    } else if (!c!.spied && b && b.what === 'corps') {
      joins = 'forms here';
    }
    // (how big it is: so many aircraft or ships in the order, or a corps' divisions; the UI director's HUD read, 22
    // November: a wing counts what it is, "100 bombers" and "100 fighters", as an air group's card says "240 fighters")
    const size = l.holds > 1 ? `${l.holds} ${l.what === 'air' ? (l.sign === 'bmr' ? 'bombers' : l.sign === 'ftr' ? 'fighters' : 'aircraft') : 'ships'}` : b && b.what === 'corps' && b.divs ? `${b.divs} division${b.divs === 1 ? '' : 's'}` : '';
    const row = {
      sign: l.mark || (l.unit ? l.sign : ''), star: l.elite, name: upFirst(l.label),
      line: [size, joins, l.unit ? '' : `ready ${l.ready}`].filter(Boolean).join(' \u00B7 ') || l.name,
      share: Math.min(1, Math.max(0, l.done / Math.max(1, l.need))), months: l.months, id: l.id, fresh: l.fresh && !c!.spied,
    };
    // (a town's own building is one of its plots below, so only the arsenal's works and fortifications are listed apart)
    if (l.unit) orders.push(row); else if (l.what !== 'civic') works.push(row);
  }
  // (Dated arrivals: the reinforcements and new formations history's book sends to this place, the next six months.)
  const arriving: { name: string; line: string; when: string }[] = [];
  if (see.own) {
    try {
      const rows = [...((setupBook as { reinforcements?: unknown[][] }).reinforcements ?? []), ...((setupBook as { formations?: unknown[][] }).formations ?? [])];
      for (const row of rows) {
        const turn = Number(row[0]), opts = (row[6] ?? {}) as { open?: boolean };
        if (row[1] !== me || turn <= s.turn || turn > s.turn + 6 || s.byName[String(row[5])]?.id !== id) continue;
        if (opts.open && s.flags.open !== 1) continue;
        const divs = Number(row[4]) || 0;
        arriving.push({ name: String(row[2]), line: `${KIND[row[3] as Kind]?.label ?? 'Corps'}${divs ? `, ${divs} division${divs === 1 ? '' : 's'}` : ''}`, when: turnToDate(turn).label });
      }
    } catch { /* a book without dated rows */ }
  }
  // BUILDING AND REPAIRS: the town's plots as tiles (going up, standing, free), the arsenal's works going up, the
  // damage with its repair, and the fleets refitting and air groups resting here as rows under them.
  // (Release 2; Brian, 23 November 2026: "the buildings that you can build have very poor graphics of what the
  // buildings are and the value they provide". Each building wears the sign of its line, as the town plan's cards do,
  // and says what it gives: what the levels standing do now, or what the level going up will do.)
  const tiles: { kind: string; sign: string; name: string; line: string; share: number; months: number; cost: number; key: string; cause: string; does: string }[] = [];
  let t: ReturnType<typeof townBuildings> = null;
  try { t = see.own || see.ally ? townBuildings(s, id) : null; } catch { t = null; }
  for (const p of t?.plots ?? []) {
    if (!p.line) { tiles.push({ kind: 'free', sign: '', name: 'Free plot', line: 'choose a building', share: 0, months: 0, cost: 0, key: 'plots', cause: '', does: '' }); continue; }
    if (p.building) {
      const q = s.nations[r.ctrl]?.queue.find((b) => b.what === 'civic' && b.region === id && b.item === p.line);
      const share = q && q.eta > q.ordered ? Math.min(1, Math.max(0, (s.turn - q.ordered) / (q.eta - q.ordered))) : 0;
      const next = t?.offers.find((o) => o.line === p.line)?.effect ?? '';
      tiles.push({ kind: 'up', sign: `civic-${p.line}`, name: p.label || p.name, line: p.level > 0 ? `level ${p.level} \u2192 ${p.level + 1}` : 'new, level 1', share, months: Math.max(0, (p.due ?? s.turn) - s.turn), cost: 0, key: '', cause: '', does: next ? `When built: ${next}` : '' });
    } else {
      tiles.push({ kind: 'stands', sign: `civic-${p.line}`, name: p.label || p.name, line: `${p.name}, level ${p.level}`, share: 1, months: 0, cost: 0, key: '', cause: '', does: p.does });
    }
  }
  for (const w of works) tiles.push({ kind: 'up', sign: 'scaffold', name: w.name, line: w.line, share: w.share, months: w.months, cost: 0, key: '', cause: '', does: '' });
  const hurt = glanceDamage(s, id, see, seen);
  if (hurt?.ruin) {
    const why = hurt.ruin.why;
    tiles.push({ kind: 'damaged', sign: 'wrench', name: hurt.ruin.town, line: `${hurt.ruin.pct}% wrecked`, share: 1 - hurt.ruin.damage, months: 0, cost: see.own && why === null ? shown(hurt.ruin.cost) : 0, key: see.own && why === null ? 'work:repair' : '', cause: hurt.ruin.hit ? 'hit this month' : '', does: '' });
  }
  if (hurt && hurt.lost > 0) {
    // (a wrecked factory is put back to work by engineers standing here: the order, where one of his can take it)
    let key = '';
    if (see.own) {
      for (const e of r.units) {
        if (e.dead || e.nat !== me || e.kind !== 'eng' || e.job) continue;
        try { if (engineerJobs(s, e).some((j) => j.key === 'plant' && !j.why)) { key = `work:job:${e.id}:plant`; break; } } catch { /* none */ }
      }
    }
    let cause = '';
    try { cause = ruinedAt(s, r) > 0 ? 'bombed' : 'burnt'; } catch { cause = ''; }
    tiles.push({ kind: 'damaged', sign: 'wrench', name: hurt.lost === 1 ? 'A factory' : `${hurt.lost} factories`, line: `${hurt.lost} of ${hurt.fac} wrecked`, share: 1 - hurt.lost / Math.max(1, hurt.fac), months: 0, cost: 0, key, cause: see.own && !key ? 'engineers rebuild it' : cause, does: '' });
  }
  const rows: { name: string; line: string; share: number; sign: string }[] = [];
  if (see.own) {
    for (const f of s.fleets) if (f.nat === me && f.base === id && f.stance === 'port' && shipsIn(f.ships) > 0 && f.ready < 0.97) rows.push({ name: f.name, line: 'refit in harbour', share: Math.max(0, Math.min(1, f.ready)), sign: 'hull' });
    for (const f of s.airFleets) if (f.nat === me && f.base === id && f.ship === undefined && f.ftr + f.bmr >= 1 && f.ready < 0.97) rows.push({ name: f.name, line: 'resting', share: Math.max(0, Math.min(1, f.ready)), sign: f.bmr > f.ftr ? 'bmr' : 'ftr' });
  }
  const upN = tiles.filter((x) => x.kind === 'up').length, hurtN = tiles.filter((x) => x.kind === 'damaged').length;
  // The foot line: his agents here, one of them on guard against the enemy's, and the railway.
  let agents = 0, onGuard = false, rail = '';
  try {
    for (const a of s.intel.agents) if (a.nat === me && a.reg === id) { agents++; if (a.mission === 'guard') onGuard = true; }
  } catch { /* no secret war in this game */ }
  try { const n = railNote(s, id); rail = !n ? '' : !n.line ? 'none' : n.cut ? 'cut' : 'open'; } catch { rail = ''; }
  const up = humanUp(s) && !onEve(s);
  return {
    own: see.own, spied: see.spied, agent: see.agent, ago: see.spied ? see.ago : -1,
    garrHead, garrison, orders, arriving, ordersHead: orders.length,
    buildHead: [upN ? `${upN} going up` : '', hurtN ? `${hurtN} damaged` : ''].filter(Boolean).join(' \u00B7 '),
    tiles, rows, agents, onGuard, rail,
    air: glanceAir(s, id, see, up),
    can: see.own ? glanceCan(s, id, up) : [],
  };
}

/**
 * (Release 2; Brian, 23 November 2026: "when you click on a city, it should be very easy to see ... what anti-aircraft
 * capabilities they have".) The town's AIR DEFENCE shelf: the level of guns built round it, the guns as a count (heavy
 * and light, as the raid card counts them), the share of a bombing raid they stop, the fighters that would come up
 * over it against the enemy, who holds the sky over it, and the next level of guns with its price. His own towns and
 * his allies' in full; an enemy town his agent watches, its guns alone (where the enemy's fighters are is not his to
 * know from a town's panel). Null where nothing of it is known. Display only: ADD GUNS is the arsenal's own order.
 */
function glanceAir(s: Game, id: number, see: GlanceSight, up: boolean) {
  const me = s.human, r = s.regions[id];
  if (!me || !r || !(see.own || see.ally || see.agent)) return null;
  try {
    const level = gunsRound(s, id), guns = flakGuns(level);
    const ours = see.own || see.ally;
    const foe = ours ? (s.nations[r.ctrl]?.atWar ?? []).find((n) => s.nations[n]?.alive) ?? null : null;
    const fighters = foe ? Math.round(fightersOver(s, id, foe)) : 0;
    const sky = skyOver(s, id);
    const going = s.nations[r.ctrl]?.queue.filter((b) => b.what === 'work' && b.item === 'aa' && b.region === id).length ?? 0;
    const o = see.own ? arsenalOffers(s, id).find((x) => x.key === 'work:aa' && x.at === id) : undefined;
    const short = o && up && o.poor && shown(o.cost) > inHand(s.nations[me].pp) ? shortWords(o.cost, s.nations[me].pp, () => netOf(s, me)) : '';
    // (The UI director, 25 Nov 2026 19:10Z, section B: the built guns first, the light guns every town has named apart.
    // words is her sentence and base the standing light guns: the 3D shelf is to draw words. Until its C++ reads words
    // it prints light as a number ("N light guns, no heavy ones"), so light stays what it was, the larger of the built
    // light guns and the standing ones: a bare town says its 60, never 0. heavy is the built heavy guns, as it was.)
    const base = standingGuns(), n = (x: number): string => x.toLocaleString('en-US');
    const words = guns.all
      ? `About ${n(guns.all)} guns built round ${placeName(townName(r))}, ${n(guns.heavy)} of them heavy, and the ${n(base)} light guns every town has.`
      : `Only the ${n(base)} light guns every town has.`;
    return {
      level, heavy: guns.heavy, light: Math.max(base, guns.light), base, words, stop: Math.round(gunsStop(level) * 100), going,
      fighters, watch: ours, foe: foe ? s.nations[foe]?.adj ?? foe : '',
      sky: !sky ? '' : sky === me || allied(s, sky, me) ? 'ours' : 'theirs', skyBy: sky ? s.nations[sky]?.adj ?? sky : '',
      add: o ? { key: o.key, size: o.size, cost: shown(o.cost), months: o.months, why: !up ? 'It is not your month.' : short || (o.why ?? '') } : null,
      // (City defences, the switch on only) The searchlights beside the guns, seen as the guns are.
      ...(cityDefences(s) ? { lights: glanceLights(s, id, level) } : {}),
    };
  } catch { return null; }
}

/**
 * (City defences, the switch on) The AIR DEFENCE shelf's searchlights, beside the guns: their level, the levels of the
 * guns they light by night under a clear sky (one level of guns a level of lights), whether the holder has Fighter
 * control's radar to lay the guns (without it the lights help only the night fighters) and the levels going up (the
 * UI director's words, "For the map thread": "level {2}: {2} of the {3} levels of guns are lit by night, under a clear
 * sky"). The counts after the level are in words, "level 2: two of the three levels of guns are lit by night, under a
 * clear sky" (the UI director, 25 Nov 2026 20:36Z); the level itself stays a digit. The counted form has its twins
 * (the UI director, 25 Nov 2026 21:16Z): one level of guns reads "the guns are lit", every level lit reads "every level
 * of guns is lit", and "one of the two levels of guns is lit" takes the singular. The next level's offer lives in one
 * place, `work:lights` in `glance.can`, and not here (the UI director).
 */
function glanceLights(s: Game, id: number, guns: number) {
  const r = s.regions[id];
  const level = lightsAt(s, id);
  const going = s.nations[r.ctrl]?.queue.filter((b) => b.what === 'work' && b.item === 'lights' && b.region === id).length ?? 0;
  // With lights and no guns there is nothing to count: the raid card's own words for that case (the UI director's
  // section 2, "No guns built"), after the level, rather than "0 of the 0 levels of guns". The town is one the side
  // sees, so it takes the known form, with the small letter after the colon (the UI director, 25 Nov 2026 20:33Z).
  const lit = Math.min(level, guns);
  const line = level <= 0 ? ''
    : guns <= 0 ? `level ${level}: there are no guns built here for them to light. They help the night fighters a little.`
    : guns === 1 ? `level ${level}: the guns are lit by night, under a clear sky`
    : lit >= guns ? `level ${level}: every level of guns is lit by night, under a clear sky`
    : lit === 1 ? `level ${level}: one of the ${inWords(guns)} levels of guns is lit by night, under a clear sky`
    : `level ${level}: ${inWords(lit)} of the ${inWords(guns)} levels of guns are lit by night, under a clear sky`;
  return {
    level, lit, guns, radar: radarLays(s, id), going,
    line,
    // (The UI director, 26 Nov 2026, 03:34Z: the 3D shelf's own row, in the form of the fighters' row.) The same line
    // with its capital and a full stop, "Searchlights level 2: every level of guns is lit by night, under a clear
    // sky.", for the shelf to draw as it comes: one source of words for the glance and the shelf. Empty with none
    // built; the no-guns line ends in its own full stop and takes no second.
    shelf: line ? `Searchlights ${line}${line.endsWith('.') ? '' : '.'}` : '',
  };
}

/**
 * (City defences, the switch on) A region's searchlights, town works and guns lost by storm, for the map: only what is
 * not nought. The guns lost (the scorched pits) only with the sub-switch flakGround on as well (citydefences.ts).
 */
function cityMarks(s: Game, r: { id: number; ctrl: string; owner: string }): { lt?: number; tw?: number; gl?: number } {
  const out: { lt?: number; tw?: number; gl?: number } = {};
  const lt = lightsAt(s, r.id), tw = townWorksAt(s, s.regions[r.id]), lost = flakGroundOn(s) ? s.flags[`aal:${r.id}`] : undefined;
  if (lt > 0) out.lt = lt;
  if (tw > 0) out.tw = tw;
  if (lost !== undefined && s.turn - lost >= 0 && s.turn - lost <= 1) out.gl = 1;
  return out;
}

/** The sign of an arsenal offer on the city's shelf: the order badges' own pictures, and the UI kit's for works. */
function offerSign(s: Game, key: string, kind?: string): string {
  const [group, item = ''] = key.split(':');
  if (group === 'corps') return item;
  if (group === 'elite') return eliteOf(s.human ?? '')?.kind ?? 'inf';
  if (group === 'cadre') return kind ?? 'inf';
  if (group === 'para') return 'para';
  if (group === 'air') return item;
  if (group === 'ship') return item === 'cv' || item === 'ss' || item === 'tp' ? item : 'hull';
  return ({ factory: 'factory', fort: 'defence', yard: 'hull', aa: 'aa', lights: 'lights', field: 'ftr', strip: 'ftr', repair: 'wrench' } as Record<string, string>)[item] ?? 'scaffold';
}

/**
 * (Release 2; Brian, 23 November 2026: "easier user interface of what units that city can build".) The town's CAN BUILD
 * HERE shelf: every order of the arsenal that would be raised, based, laid down or built in this very town, with its
 * sign, what it delivers, its price and its months, and why not where it cannot be ordered now. The guns have their own
 * shelf, and a repair its own tile. One press orders it here (the arsenal's own order, orderArsenal with this town).
 */
function glanceCan(s: Game, id: number, up: boolean) {
  const me = s.human;
  if (!me) return [];
  const net = netOnce(s, me);
  let all: ReturnType<typeof arsenalOffers> = [];
  try { all = arsenalOffers(s, id); } catch { all = []; }
  const purse = inHand(s.nations[me].pp);
  // (only what can be ordered here now, or would be with the money: an order that waits on a year, a technology or a
  // harbour the town has not got stays on the ORDER page, which says why)
  return all.filter((o) => o.at === id && o.key !== 'work:aa' && o.key !== 'work:repair' && (o.why === null || o.poor)).map((o) => ({
    key: o.key, group: o.group, sign: offerSign(s, o.key, o.kind), star: o.key === 'elite', label: o.label, size: o.size, cost: shown(o.cost), months: o.months,
    why: !up ? 'It is not your month.' : o.poor && shown(o.cost) > purse ? shortWords(o.cost, s.nations[me].pp, net) : o.why ?? '',
  }));
}

/** Something on order, as a line: what, where, when it is due, and whether the order can still be taken back. */
function orderLine(s: Game, b: Build, book: CityBook[] = ordersBookOf(s)) {
  const months = Math.max(0, b.eta - s.turn);
  // (for the city card's "Forming here": its sign, what it is, and how far along it is, as the rules have them)
  const shownAs = book.find((c) => c.region === b.region && !c.spied)?.lines.find((l) => l.id === b.id);
  return {
    id: b.id, what: b.what, name: b.name, region: b.region, where: s.regions[b.region]?.name ?? '',
    due: turnToDate(b.eta).label, months, cost: b.cost, canCancel: b.ordered === s.turn && humanUp(s),
    sign: shownAs?.mark ?? '', star: !!shownAs?.elite, words: upFirst(shownAs?.label ?? b.name),
    share: shownAs ? Math.min(1, Math.max(0, shownAs.done / shownAs.need)) : b.eta > b.ordered ? Math.min(1, Math.max(0, (s.turn - b.ordered) / (b.eta - b.ordered))) : 1,
    // (Release 2, unitcards.ts, behind its switch) A corps of the player's that is forming can be rushed a month sooner:
    // what a month costs, why not ('' if it can), the months already cut, and whether it formed round veterans. Absent
    // with the switches off.
    ...(rushOn(s) && b.what === 'corps' && s.human && s.nations[s.human]?.queue.includes(b)
      ? { rushCost: shown(rushPrice(s, s.human, b)), rushWhy: !humanUp(s) || onEve(s) ? 'It is not your month.' : whyNoRush(s, s.human, b) ?? '', rushed: b.rush ?? 0, rushLeft: rushLeft(s, b) }
      : {}),
    ...(b.vet !== undefined ? { vetFrom: s.corps.find((c) => c.id === b.vet)?.name ?? '' } : {}),
  };
}

const corpsById = (s: Game, ids: number[]): Corps[] =>
  ids.map((id) => s.corps.find((c) => c.id === id)).filter((c): c is Corps => !!c && !c.dead);

// ---- A garrison sent somewhere comes out of its town on the way (release 2, and the 1.5.1 patch) ----------------
// (Brian, 24 November 2026: "if a unit is dug in and i click them to attack and move I want them to over ride their
// orders insted of me having to press a button".) The corps of the player's hand that are inside a town come out as
// part of the order's own call, as TAKE THE FIELD would bring them (one move), and each stays out only if it went: a
// corps that after the call has not moved, spent a move, fallen or been given a march to keep (a refusal, or one left
// behind by the order, as one that went in this month and has no move once out) is put back inside, with nothing
// spent. The calls that only look (the reach, the march's plan, the odds, the march onto empty ground, guns alone, the
// general's battle) see them as if out and always put them back, so the 3D game can show and ask about an order
// before anything is carried out (the 1.5 release lead, 18:42Z: a No at a card, the war question's No or a refusal
// must leave them inside). The corps inside are judged together: where they cannot all come out (room outside for one
// of two), none does, and the call is made with them inside, as before, so that it says the rules' own sentence (the
// city glance thread's pre-check, 18:42Z). Putting one back touches that corps and nothing else (the release lead,
// 18:56Z): it is taken out of its province's field by identity and set back at its old place in the town, its town and
// moves as they were, and the corps' and the province's keys in their old order, so that a look leaves the save the
// same to the byte and an order leaves whatever else it did as it did it.
/** A corps of the garrison as it stood before it came out. */
type Inside = { c: Corps; r: Region; at: number; town: number; ap: number; keys: string[]; regionKeys: string[]; march: unknown };
const marchKey = (c: Corps): string => `march:${c.id}`;
const insideNow = (s: Game, c: Corps): Inside => {
  const r = s.regions[c.reg];
  return { c, r, at: r.garr ? r.garr.indexOf(c) : -1, town: c.town!, ap: c.ap, keys: Object.keys(c), regionKeys: Object.keys(r), march: s.flags[marchKey(c)] };
};
/** An object's keys set back in an earlier order (keys since gone stay gone, new ones come after), its values as they are now. */
const keysInOrder = (o: object, keys: string[]): void => {
  const r = o as Record<string, unknown>, now = { ...r };
  for (const k of Object.keys(r)) delete r[k];
  for (const k of keys) if (k in now) r[k] = now[k];
  for (const k of Object.keys(now)) if (!(k in r)) r[k] = now[k];
};
/** Puts corps that came out back inside their towns, each at its old place, touching nothing else. */
const backInside = (xs: Inside[]): void => {
  for (const x of [...xs].sort((p, q) => p.at - q.at)) {
    const { c, r } = x;
    const k = r.units.indexOf(c);
    if (k >= 0) r.units.splice(k, 1);
    const garr = (r.garr ??= []);
    if (!garr.includes(c)) garr.splice(Math.min(Math.max(x.at, 0), garr.length), 0, c);
    c.reg = r.id;
    c.town = x.town;
    c.ap = x.ap;
    keysInOrder(c, x.keys);
    keysInOrder(r, x.regionKeys);
  }
};
/** True where a corps that came out went with the order: it moved, spent a move, fell, went back in, or was given a march to keep. */
const wentOut = (s: Game, x: Inside, out: { reg: number; ap: number }): boolean =>
  x.c.dead || x.c.reg !== out.reg || x.c.ap !== out.ap || x.c.town !== undefined || s.flags[marchKey(x.c)] !== x.march;
/** The player's corps among these ids that stand inside a town. */
const insideOf = (s: Game, ids: unknown): Corps[] => {
  try { return Array.isArray(ids) && s.human ? corpsById(s, ids as number[]).filter((c) => c.town !== undefined && c.nat === s.human) : []; } catch { return []; }
};
/**
 * Makes a call with the garrison in hand out of its town. 'looks' calls always put it back; after an order, each corps
 * that did not go is put back. Anything not a garrison, or a garrison that cannot all come out, is called as it stands.
 */
function comeOut<R>(ids: unknown, call: () => R, looks: boolean): R {
  const s = game();
  const inside = insideOf(s, ids).map((c) => insideNow(s, c));
  if (!inside.length) return call();
  const done: Inside[] = [];
  for (const x of inside) {
    if (!orderTakeField(s, x.c)) { backInside(done); return call(); }
    done.push(x);
  }
  const out = inside.map((x) => ({ reg: x.c.reg, ap: x.c.ap }));
  const settle = (): Inside[] => {
    const back = looks ? inside : inside.filter((x, i) => !wentOut(s, x, out[i]));
    backInside(back);
    return back;
  };
  let result: R;
  try { result = call(); } catch (e) { settle(); throw e; }
  const put = settle();
  // (The 1.5 pre-check, 24 Nov 19:11Z.) An order's answer carries the picture of the war drawn inside the call, with
  // the garrison still out; the 3D game takes it as the map's (TakeView). Where any corps was put back (a refusal, or
  // one the order left behind), the picture is drawn again, with it inside its town and its moves as they were.
  if (!looks && put.length > 0 && result && typeof result === 'object' && 'view' in result) (result as { view: unknown }).view = view();
  // (The 1.5.3 review.) Where the order went and left corps of the town behind (one with a move fewer for coming out,
  // that could not keep up), the answer's note names them as they stay in the town, so that they are not left without
  // a word.
  const answer = !looks && put.length > 0 && result && typeof result === 'object' ? (result as { note?: unknown; moved?: unknown; report?: unknown }) : null;
  if (answer && typeof answer.note === 'string' && (put.length < inside.length || (Array.isArray(answer.moved) && answer.moved.length > 0) || !!answer.report)) {
    const stay = leftInTown(put.map((x) => x.c), put.length === 1 ? 'It could not go with the rest.' : 'They could not go with the rest.');
    answer.note = answer.note ? `${answer.note} ${stay}` : stay;
  }
  return result;
}
/** A call that only looks, made with the garrison in hand as if out: put back after. */
const lookOut = <A extends unknown[], R>(fn: (...a: A) => R) => (...a: A): R => comeOut(a[0], () => fn(...a), true);
/** An order, made with the garrison in hand out of its town: it stays out if the order went. */
const goOut = <A extends unknown[], R>(fn: (...a: A) => R) => (...a: A): R => comeOut(a[0], () => fn(...a), false);

// ---- What a garrison in hand is told (the 1.5.3 patch; the playtest's finds 16 and 18) ----------------------------
/** The player's corps among these ids, where every one of them stands inside a town: a hand that is all garrison. Empty otherwise. */
const garrisonHand = (s: Game, ids: unknown): Corps[] => {
  const inside = insideOf(s, ids);
  try { return inside.length && inside.length === corpsById(s, ids as number[]).length ? inside : []; } catch { return []; }
};
/**
 * (The 1.5.3 review.) The corps of a hand that a train or a ship takes. Beside the army in the field, the corps of the
 * town's garrison take neither (whyNoTrain, whyNotShip): the train, the voyage and the landing are the field army's,
 * judged on it alone, and the garrison stays in its town, as rail() and ship() leave it. A hand that is all garrison,
 * or has none, is judged whole.
 */
const afield = (cs: Corps[]): Corps[] => {
  const field = cs.filter((c) => c.town === undefined);
  return field.length && field.length < cs.length ? field : cs;
};
/** (The 1.5.3 review.) The corps of a hand left in their town as the rest go by train or by sea, named, with the rules' reason ('' where none is left). */
function leftInTown(stay: Corps[], why: string): string {
  if (!stay.length) return '';
  const names = stay.map((c) => shortName(c.name));
  return `${names.length > 1 ? `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]} stay` : `${names[0]} stays`} in the town.${why ? ` ${why}` : ''}`;
}
/**
 * Why these corps of his inside a town march nowhere this month, in the sentence the 3D game's pointer gives a
 * garrison in hand (garrisonWhy): the rules' garrisonLine, which tells one that went in this month when it can march
 * (it has no move once out) and any other the way out (TAKE THE FIELD, or a sortie where an army stands round the
 * town). '' where there are none.
 */
function stayLine(s: Game, cs: Corps[]): string {
  if (!cs.length) return '';
  try { return garrisonLine(s, cs); } catch { return ''; }
}
/**
 * An order whose answer says nothing when nothing was done: for a hand that is all garrison, the answer's `key` then
 * carries the reason the 3D game's pointer gives (`why`, asked once the call is over and the garrison back inside;
 * where it gives '', the answer stays ''). Any other hand, and any answer that did something or said something, is
 * left as it is.
 */
function sayWhyInside<A extends [unknown, ...unknown[]], R>(fn: (...a: A) => R, key: string, idle: (r: R) => boolean, why: (s: Game, cs: Corps[], a: A) => string = (s, cs) => stayLine(s, cs)) {
  return (...a: A): R => {
    const out = fn(...a);
    try {
      const s = game();
      const cs = garrisonHand(s, a[0]);
      const said = out && typeof out === 'object' ? (out as Record<string, unknown>)[key] : undefined;
      if (cs.length && said === '' && idle(out)) (out as Record<string, unknown>)[key] = why(s, cs, a);
    } catch { /* (the answer stands as the order gave it) */ }
    return out;
  };
}
/** True where the garrison in hand comes out with a move to make and the place is in its reach once out (ComesOutTo in the 3D game). */
const comesOutTo = (hand: { out: number[]; regions: { id: number }[] }, to: unknown): boolean => hand.out.length > 0 && hand.regions.some((r) => r.id === to);
/**
 * (The 1.5.3 review.) For a march or a march up, the garrison's line is the reason only where the 3D pointer gives it
 * (ComesOutTo): the hand cannot come out with a move to make, or the place is beyond its reach once out. Where it
 * could come out and get there, nothing stands in its way but what stands in a field army's, and the place's own
 * answer stands as a field army gets it: '' for a march onto the enemy next door, which is an attack, not a march.
 */
function garrisonOrPlace(s: Game, cs: Corps[], a: [unknown, ...unknown[]]): string {
  return comesOutTo(reachHand(a[0] as number[]), a[1]) ? '' : stayLine(s, cs);
}
/**
 * (The 1.5.3 review; the playtest's find 16.) The march up and the attack, planned with the garrison in hand as if out
 * of its town (lookOut). A hand that is all garrison and would have no move once out (it went in this month) is
 * planned nothing, as the 3D game asks for no plan then (GarrisonApproach): the answer says why in the pointer's
 * words, not that the nearest ground is a month's march off, which it could not set off on. Any other refusal with
 * nothing said is told why as a march is (garrisonOrPlace).
 */
function approachHand(ids: number[], to: number) {
  const plan = lookOut(approach)(ids, to);
  try {
    const s = game();
    const cs = plan.ok ? [] : garrisonHand(s, ids);
    if (cs.length) {
      const hand = reachHand(ids);
      const why = !hand.out.length || (plan.none === '' && !comesOutTo(hand, to)) ? stayLine(s, cs) : '';
      if (why) return { ...plan, rows: [], none: why };
    }
  } catch { /* (the plan stands as the rules made it) */ }
  return plan;
}
/**
 * (The 1.5.3 review; the playtest's find 14.) Why the last corps of the hand inside a town that no order would bring
 * out with a move stays inside, in the rules' words, so that the 3D game can take it out of a hand beside the army in
 * the field and say why. They are taken out in turn, as an order takes them (comeOut, all or none), and put back: the
 * first the rules keep inside gives the reason ("There is no room in the field at Saar for another corps."), and where
 * every one comes out, the last has no move once out (it went in this month: garrisonLine says when it can march).
 * '' where every corps of the hand inside a town comes out with a move.
 */
function staysWhy(s: Game, ids: number[], out: number[]): string {
  const inside = insideOf(s, ids);
  const left = inside.filter((c) => !out.includes(c.id));
  if (!left.length) return '';
  const xs = inside.map((c) => insideNow(s, c));
  const done: Inside[] = [];
  let why = '';
  try {
    for (const x of xs) {
      const no = whyNotLeaveTown(s, x.c);
      if (no !== null || !orderTakeField(s, x.c)) { why = no ?? ''; break; }
      done.push(x);
    }
  } catch { why = ''; } finally { backInside(done); }
  return why || stayLine(s, [left[left.length - 1]]);
}


/** One formation seen to fly a raid: where from, where to, whose, what flies, and what it meets. */
interface Flight { from: number; x: number; y: number; nat: string; bombers: boolean; escort: boolean; region: number; aa: number; meet: string; meetFrom: number; loss: number; fromX?: number; fromY?: number; fleet?: number; /** (Ruling 107.) Flown by night: the place raided shows its searchlights. */ night?: boolean; /** (The art director's flak brief, 2c.) Bombers over a target on land with no guns built: the light guns any target puts up, as a count above 0. Never on a row over built guns (aa above 0), and on no fighters' row. */ light?: number;
  /** (City defences, the switch on, a night raid) The searchlights at the target from the raid's report: 'sl' their level, 'cloud' 1 where cloud blinded them, 'lit' the share 0 to 1 of the guns' levels firing by searchlight. Each left out at nought. */
  sl?: number; cloud?: number; lit?: number }

/** (City defences) A night raid's searchlights on its flight row, from the report's own reading: only what is not nought. */
function flightLights(l: { level: number; cloud: boolean; lit: number }): { sl?: number; cloud?: number; lit?: number } {
  const out: { sl?: number; cloud?: number; lit?: number } = {};
  if (l.level > 0) out.sl = l.level;
  if (l.cloud) out.cloud = 1;
  if (l.lit > 0) out.lit = l.lit;
  return out;
}

const lastAirReport = (s: Game): number => s.airReports.reduce((m, r) => Math.max(m, r.id), -1);

/** The raids flown since a report (by its id), as the player may know them: each group that flew, from its own airfield. */
function raidsSince(s: Game, since: number, turns: number[], skipNat: string | null = null): { flights: Flight[]; notes: string[]; focus: number[]; mine: boolean } {
  const flights: Flight[] = [], notes: string[] = [], focus: number[] = [];
  let mine = false;
  const seenIds = new Set<number>();
  for (const turn of [...new Set(turns)]) {
    for (const r of flownRaids(s, turn)) {
      if (r.id <= since || seenIds.has(r.id) || r.attNat === skipNat) continue;
      seenIds.add(r.id);
      const riser = r.defenders.find((d) => d.ftr >= 1 && d.base >= 0);
      let first = true;
      // (The art director's flak brief, 2c.) Light flak: bombers over a target on land with no guns built still lose
      // some of their number to the light guns any target puts up (air.ts assessAir: the plain flak share, by day or
      // by night, beside the guns of each level built). Each bomber flight of such a raid says so, with the count of
      // those guns; a raid over built guns says nothing here, for the ring round the target is those guns' own.
      // (The kind of raid is the replay's `kind`. The row read a `mission` the replay does not carry, so no flight
      // ever said night and the searchlights of ruling 107 were never lit on the map in play: mended 25 November 2026.)
      const byNight = r.kind === 'night';
      const lightGuns = r.region >= 0 && workLevel(s, 'aa', r.region) === 0 && (byNight ? AIR.combat.night.flak : AIR.combat.flak) > 0 ? Math.max(1, standingGuns()) : 0;
      // (a carrier wing has no airfield: it takes off from where its fleet was, which the report gives as a point)
      const deck = (x: { base: number; x: number; y: number }): boolean => x.base < 0 && (x.x > 0 || x.y > 0);
      for (const a of r.attackers.filter((x) => (x.base >= 0 || deck(x)) && x.ftr + x.bmr >= 1).slice(0, 4)) {
        flights.push({
          from: a.base, ...(deck(a) ? { fromX: a.x, fromY: a.y, fleet: (s.airFleets.find((g) => g.id === a.id) as { ship?: number } | undefined)?.ship ?? -1 } : {}), x: r.x, y: r.y, nat: a.nat, bombers: a.bmr >= 1, escort: a.bmr >= 1 && a.ftr >= 1, region: r.region,
          aa: first && r.region >= 0 ? workLevel(s, 'aa', r.region) : 0, meet: first && riser ? riser.nat : '', meetFrom: first && riser ? riser.base : -1,
          loss: a.bmr >= 1 ? a.lostBmr / a.bmr : a.ftr >= 1 ? a.lostFtr / a.ftr : 0,
          night: byNight,
          ...(lightGuns && a.bmr >= 1 ? { light: lightGuns } : {}),
          ...(first && cityDefences(s) && r.lights ? flightLights(r.lights) : {}),
        });
        first = false;
      }
      if (first) continue;
      // (every raid takes its slot, as in 1.5.1, empty or not: the callers drop the empty ones after taking their two;
      // 1.5.2, playtest #38: trimmed, so a joined note never opens with a space)
      notes.push(r.result.trim());
      if (r.region >= 0) focus.push(r.region);
      if (r.defNat === s.human || (r.region >= 0 && s.regions[r.region].ctrl === s.human)) mine = true;
    }
  }
  return { flights, notes, focus, mine };
}

const lastSeaReport = (s: Game): number => s.seaReports.reduce((m, r) => Math.max(m, r.id), -1);
const lastShoreReport = (s: Game): number => (s.shoreReports ?? []).reduce((m, r) => Math.max(m, r.id), -1);

/** The coasts shelled from the sea since a report (by its id): where, what came of each, and whether it was the player's coast. */
function shellingSince(s: Game, since: number): { regions: number[]; notes: string[]; mine: boolean } {
  const fresh = (s.shoreReports ?? []).filter((r) => r.id > since && r.nat !== s.human);
  return {
    regions: [...new Set(fresh.map((r) => r.region))],
    notes: fresh.map((r) => `${s.nations[r.nat]?.adj ?? r.nat} warships shell ${r.place}. ${r.result}`),
    mine: fresh.some((r) => r.defNat === s.human || s.regions[r.region]?.ctrl === s.human),
  };
}

/** The classes of ship a fight's losses are told in, the biggest first. */
const SUNK_ORDER = ['bb', 'cv', 'ca', 'dd', 'ss'];

/** The fights at sea since a report (by its id): the seas they were in, a line on each, and whether the player's ships were in one. */
function seaFightsSince(s: Game, since: number): { zones: number[]; notes: string[]; mine: boolean; sunk: { zone: number; nat: string; cls: string; n: number; ships?: { name: string | null; cls: string; crew: number; lost: number; pair?: boolean; type?: 'battlecruiser' }[] }[] } {
  const fresh = s.seaReports.filter((r) => r.id > since);
  const adj = (nat: string): string => s.nations[nat]?.adj ?? nat;
  // (release 1) Ships seen to sink: in a fight the player's side took part in he knows what went down, on both
  // sides. Each loss is listed in the fight's own note and shown on the table, and the biggest ship a side lost
  // (a battleship, a carrier or a cruiser) leaves a wreck on the chart, kept with the game as a flag.
  const me = s.human;
  const ours = (nat: string): boolean => !!me && (nat === me || allied(s, nat, me));
  const nats = Object.keys(s.nations);
  const sunk: { zone: number; nat: string; cls: string; n: number; ships?: { name: string | null; cls: string; crew: number; lost: number; pair?: boolean; type?: 'battlecruiser' }[] }[] = [];
  const lostIn = new Map<number, string>();
  try {
    for (const r of fresh) {
      const sides = [...r.att, ...r.def];
      if (!sides.some((x) => ours(x.nat))) continue;
      const said: string[] = [];
      // (The campaign playtest of 22 December 2026: "German ships sunk: 1 destroyer. German ships sunk: 1 destroyer.")
      // Two fleets of one navy in a fight are one line: what went down is added up by country, in the order the
      // countries stand in the report. The list for the memorial card and the wrecks stay fleet by fleet.
      const lostBy = new Map<string, Record<string, number>>();
      sides.forEach((side, i) => {
        for (const cls of SUNK_ORDER) {
          const n = (side.sunk as unknown as Record<string, number>)[cls] ?? 0;
          if (n <= 0) continue;
          // (Brian's memorial card) The battleships and carriers lost, by name, with their crews and the men lost (the rules' 'hulls').
          const ships = cls === 'bb' || cls === 'cv' ? (side.hulls ?? []).filter((h) => h.cls === cls) : [];
          sunk.push({ zone: r.zone, nat: side.nat, cls, n, ...(ships.length ? { ships } : {}) });
          const tally = lostBy.get(side.nat) ?? {};
          tally[cls] = (tally[cls] ?? 0) + n;
          lostBy.set(side.nat, tally);
        }
        const big = ['bb', 'cv', 'ca'].find((cls) => ((side.sunk as unknown as Record<string, number>)[cls] ?? 0) > 0);
        const who = nats.indexOf(side.nat);
        if (big && who >= 0) s.flags[`wreck:${r.id}:${i}`] = ((r.turn * 100 + who) * 10 + (big === 'bb' ? 1 : big === 'cv' ? 2 : 3)) * 1000 + r.zone;
      });
      for (const [nat, tally] of lostBy) {
        const parts = SUNK_ORDER.filter((cls) => (tally[cls] ?? 0) > 0).map((cls) => `${tally[cls]} ${SHIP_WORD[cls][tally[cls] === 1 ? 0 : 1]}`);
        if (parts.length) said.push(`${adj(nat)} ships sunk: ${parts.join(', ')}.`);
      }
      if (said.length) lostIn.set(r.id, said.join(' '));
    }
  } catch { /* a fight whose losses cannot be read is told without them */ }
  return {
    zones: [...new Set(fresh.map((r) => r.zone))],
    notes: fresh.map((r) => `${adj(r.attNat)} and ${adj(r.defNat)} ships fight ${seaWhere(r.zoneName)}: ${r.won ? `the ${adj(r.attNat)} fleet has the better of it` : `the ${adj(r.defNat)} fleet holds the sea`}.${lostIn.has(r.id) ? ` ${lostIn.get(r.id)}` : ''}`),
    mine: fresh.some((r) => r.attNat === s.human || r.defNat === s.human),
    sunk,
  };
}

/** (Brian's memorial card) The ships sunk by strikes from the air since a report (by its id): carrier battles and raids on a harbour, where the player's side was in it, as the sea fights give them (a harbour's by its province, 'region', with 'zone' -1). */
function strikeLossesSince(s: Game, since: number): { zone: number; region?: number; nat: string; cls: string; n: number; ships?: { name: string | null; cls: string; crew: number; lost: number; pair?: boolean; type?: 'battlecruiser' }[] }[] {
  const me = s.human;
  const ours = (nat: string): boolean => !!me && (nat === me || allied(s, nat, me));
  const out: { zone: number; region?: number; nat: string; cls: string; n: number; ships?: { name: string | null; cls: string; crew: number; lost: number; pair?: boolean; type?: 'battlecruiser' }[] }[] = [];
  try {
    for (const r of s.airReports) {
      if (r.id <= since || !r.ships?.length || !(ours(r.attNat) || r.ships.some((x) => ours(x.nat)))) continue;
      for (const side of r.ships) {
        for (const cls of ['bb', 'cv', 'ca', 'dd', 'ss']) {
          const n = (side.sunk as unknown as Record<string, number>)[cls] ?? 0;
          if (n <= 0) continue;
          const ships = cls === 'bb' || cls === 'cv' ? (side.hulls ?? []).filter((h) => h.cls === cls) : [];
          out.push({ zone: r.zone, ...(r.zone < 0 ? { region: r.region } : {}), nat: side.nat, cls, n, ...(ships.length ? { ships } : {}) });
        }
      }
    }
  } catch { /* a strike whose losses cannot be read is shown without them */ }
  return out;
}

/** (release 1) The wrecks on the chart: where a battleship, a carrier or a cruiser went down in a fight the player's side was in. The latest forty. */
function wrecksOf(s: Game): { zone: number; nat: string; cls: string; turn: number; seed: number }[] {
  const out: { zone: number; nat: string; cls: string; turn: number; seed: number }[] = [];
  try {
    const nats = Object.keys(s.nations);
    for (const key of Object.keys(s.flags)) {
      if (!key.startsWith('wreck:')) continue;
      // (A ship's wreck is 'wreck:<raid>:<n>'. 'wreck:<region>', one part, is an airfield saboteurs wrecked this
      // month (airversion.ts, ruling 151(b), switched on for release 2): not a ship, and never drawn as one.)
      if (key.split(':').length !== 3) continue;
      const v = s.flags[key];
      const zone = v % 1000, a = Math.floor(v / 1000), cls = a % 10, b = Math.floor(a / 10), nat = nats[b % 100], turn = Math.floor(b / 100);
      const bits = key.split(':');
      if (!nat || !s.seas[zone]) continue;
      out.push({ zone, nat, cls: cls === 1 ? 'bb' : cls === 2 ? 'cv' : 'ca', turn, seed: Number(bits[1]) * 2 + Number(bits[2]) });
    }
  } catch { /* none to show */ }
  return out.sort((x, y) => y.turn - x.turn || y.seed - x.seed).slice(0, 40);
}

/** One computer nation's month. If it did something worth seeing, that is noted. */
function stepOne(s: Game, steps: unknown[] | null): void {
  {
    const ctrl = s.regions.map((r) => r.ctrl);
    const r0 = s.reports.length;
    const month = s.turn;
    const stood = new Map(s.corps.filter((c) => !c.dead).map((c) => [c.id, c.reg] as const));
    const air0 = lastAirReport(s), sea0 = lastSeaReport(s), shore0 = lastShoreReport(s);
    const foes0 = new Set(steps && s.human && s.nations[s.human] ? s.nations[s.human].atWar : []); // (release 2, the enemy's month near you)
    const nat = stepAI(s);
    if (s.human && s.turn !== month) judgeGoals(s, s.human);
    if (!steps) return;
    // The raids it flew, or that were flown as its month closed: shown over the map with the rest of what it did.
    const air = raidsSince(s, air0, [month, s.turn]);
    const raidNote = air.notes.slice(0, 2).filter(Boolean).join(' ');
    const sea = seaFightsSince(s, sea0);
    const shore = shellingSince(s, shore0);
    const sunk = [...sea.sunk, ...strikeLossesSince(s, air0)];
    const seaNote = [...sea.notes.slice(0, 2), ...shore.notes.slice(0, 1)].join(' ');
    const taken = s.regions.filter((r, i) => r.ctrl !== ctrl[i]).map((r) => r.id);
    const reps = s.reports.slice(r0);
    // (Speed, the far map, 24 November 2026.) The player's sight after the step, worked out the first time it is asked
    // for and kept for the rest of the step: most steps never ask (on the far map, 49 of 576 in nine months), and it was
    // worked out twice in some. Nothing below changes the war before it is asked.
    let seenNow: Uint8Array | null = null;
    const look = (): Uint8Array => (seenNow ??= sight(s));
    // ---- (release 2, the enemy's month near you: Brian, 24 November 2026) The moves near his ground and the attacks on his
    // troops, drawn as arrows while the 3D table watches this nation's month; 'near' marks the steps the watch stops at.
    const close = nearMoves(s, nat, stood, ctrl, reps, look, foes0);
    const nearOf = (mine: boolean): { near: boolean; arrows: NearArrow[]; nearNote: string; nearAllies?: boolean; allyNote?: string } => ({ near: close.near || mine, arrows: close.arrows, nearNote: close.nearNote, ...(close.nearAllies ? { nearAllies: true, allyNote: close.allyNote ?? '' } : {}) });
    // ---- (end release 2)
    if (!taken.length && !reps.length) {
      // Nothing was fought for or taken, but armies the player can see may have marched: that is shown too.
      const to = [...new Set(s.corps.filter((c) => !c.dead && c.nat === nat && stood.has(c.id) && stood.get(c.id) !== c.reg && (look()[c.reg] > 0 || look()[stood.get(c.id)!] > 0)).map((c) => c.reg))];
      if (air.flights.length) steps.push({ nat, note: [raidNote, seaNote].filter(Boolean).join(' '), taken: [], battles: [], focus: air.focus.length ? air.focus : air.flights.map((f) => f.from), mine: air.mine || sea.mine || shore.mine, raids: air.flights, seas: sea.zones, sunk, shelled: shore.regions, ...nearOf(air.mine || sea.mine || shore.mine), view: view(true) });
      else if (sea.zones.length || shore.regions.length) steps.push({ nat, note: seaNote, taken: [], battles: [], focus: shore.regions, mine: sea.mine || shore.mine, seas: sea.zones, sunk: sea.sunk, shelled: shore.regions, ...nearOf(sea.mine || shore.mine), view: view(true) });
      else if (to.length || close.near || close.nearAllies) steps.push({ nat, note: `${s.nations[nat].adj} forces are on the move.`, taken: [], battles: [], focus: to.length ? to.slice(0, 6) : close.arrows.map((a) => a.to).slice(0, 6), mine: false, moved: true, ...nearOf(false), view: view(true) });
      return;
    }
    // (A place fought over twice in the month is named once.)
    const some = (all: string[]): string => { const names = [...new Set(all)]; return names.length <= 3 ? names.join(', ') : `${names.slice(0, 3).join(', ')} and ${names.length - 3} more`; };
    const won = reps.filter((r) => r.taken).map((r) => r.regionName);
    const held = reps.filter((r) => !r.taken).map((r) => r.regionName);
    const walked = taken.filter((id) => !reps.some((r) => r.taken && r.region === id)).map((id) => s.regions[id].name);
    const said = [
      won.length ? `took ${some(won)}` : '',
      walked.length ? `moved into ${some(walked)}` : '',
      held.length ? `${won.length || walked.length ? 'and were' : 'were'} thrown back at ${some(held)}` : '',
    ].filter(Boolean);
    // (Version 63) Where the player's own troops fought, the price of the costliest battle: men lost on each side, and the share of those sent in.
    const own = reps.filter((r) => !r.yielded && !!s.human && (r.defenders.some((u) => u.nat === s.human) || r.attackers.some((u) => u.nat === s.human)))
      .sort((a, b) => b.attLost + b.defLost - (a.attLost + a.defLost));
    const price = own.length ? ` At ${own[0].regionName} ${priceLine(s, own[0]).replace(/^I/, 'i')}` : '';
    steps.push({
      nat,
      note: `${s.nations[nat].adj} forces ${said.join(', ')}.${price}${shore.notes.length ? ` ${shore.notes[0]}` : ''}${raidNote ? ` ${raidNote}` : ''}`,
      taken,
      raids: air.flights,
      seas: sea.zones,
      sunk,
      shelled: shore.regions,
      battles: reps.map((r) => r.region),
      focus: [...new Set([...taken, ...reps.map((r) => r.region)])],
      // The player's own ground or troops were involved.
      mine: reps.some((r) => r.defNat === s.human || r.defenders.some((u) => u.nat === s.human)) || taken.some((id) => ctrl[id] === s.human),
      ...nearOf(reps.some((r) => r.defNat === s.human || r.defenders.some((u) => u.nat === s.human)) || taken.some((id) => ctrl[id] === s.human) || air.mine || sea.mine || shore.mine),
      view: view(true),
    });
  }
}

/** Every computer nation's month until the player is up again, or has fallen. */
function runOthers(s: Game, steps: unknown[] | null): void {
  for (let guard = 0; guard < 80 && !humanUp(s); guard++) {
    if (s.human && !s.nations[s.human].alive) break;
    stepOne(s, steps);
  }
}

/**
 * The card for a player whose country has fallen with campaigns won: which they were, each goal's end at its foot, and
 * the rules' own words on how the country can come back (`back`, from the roll's entry for its fall). Null when none
 * was won: the fall is told as it always was.
 */
function wonBeforeFall(s: Game, nat: string, back: string): { nat: string; title: string; text: string; good: boolean; kicker: string; more: string; facts: { label: string; value: string }[]; ending: boolean } | null {
  const n = s.nations[nat];
  if (!n) return null;
  const goals = GOAL_KEYS.flatMap((key) => { const goal = goalOf(s, nat, key); return goal ? [{ key, goal, state: goalState(s, key) }] : []; });
  const won = goals.filter((x) => x.state === 'won');
  if (!won.length) return null;
  const when = turnToDate(n.fellOn?.turn ?? s.turn).label;
  const end: Record<GoalState, string> = { won: 'won', lost: 'lost', out: 'not in play', open: 'not decided' };
  return {
    nat, title: 'WON BEFORE THE FALL',
    text: `${upFirst(theName(s, nat))} fell in ${when}, with ${won.length === 1 ? 'one campaign' : `${inWords(won.length)} campaigns`} won: ${listNames(won.map((x) => `${x.goal.title} (the ${GOAL_NAME[x.key]})`))}.`,
    more: back || 'The war goes on without you.',
    kicker: `Your campaigns \u00B7 ${when}`,
    facts: goals.slice(0, 3).map((x) => ({ label: x.goal.title, value: end[x.state] })),
    good: true, ending: true,
  };
}

/** How a fallen country's campaigns ended, none of them won, in one sentence for the card of its fall; '' where it had none. */
function campaignsEnded(s: Game, nat: string): string {
  try {
    const end: Record<GoalState, string> = { won: 'won', lost: 'lost', out: 'not in play', open: 'not decided' };
    const goals = GOAL_KEYS.flatMap((key) => { const goal = goalOf(s, nat, key); return goal ? [`${goal.title} (${end[goalState(s, key)]})`] : []; });
    return goals.length ? `None of your campaigns was won: ${listNames(goals)}.` : '';
  } catch { return ''; }
}

/** Opens the player's month once the others have had theirs. Returns the nation that fell, if the player's did. */
function arrive(s: Game): string | null {
  if (s.human) judgeGoals(s, s.human);
  const lost = s.human && !s.nations[s.human].alive ? s.human : null;
  if (lost) {
    // The month the country fell in is played out to its end. The war goes on without the player.
    fallenNation = lost;
    // The rules remember the seat: if the country is liberated, the player is given it back.
    if (!playerFell(s)) s.human = null;
    while (s.phase > 0 && !s.human) stepAI(s);
  }
  if (humanUp(s)) beginHuman(s);
  // (The code checker, 17 November.) A country can fall in what its own month's opening settles: caught here too, as
  // the browser catches it, and handled as a fall before it is.
  if (!lost && s.human && !s.nations[s.human].alive) {
    const late = s.human;
    fallenNation = late;
    if (!playerFell(s)) s.human = null;
    while (s.phase > 0 && !s.human) stepAI(s);
    return late;
  }
  return lost;
}

/** With the whole world on: the one day its war begins from, said under the years (the owner's answer of 25 November 2026: 1939 first, December 1941 next). */
const WHOLE_FROM_1939 = 'On the whole-world map the war begins in September 1939.';

/** The places a campaign can begin, with each playable nation's aims for the campaigns that start in September 1939. */
function starts() {
  // (Release 2, Japan and the Pacific.) On the whole-world map a later year is no start at all yet: history up to it is
  // played on Europe's chart and the far side is laid over it as of September 1939, so January 1942 opened with America
  // at peace with Japan and the Pacific Fleet still at San Diego. Only the first day is offered there, and `only` says so.
  const whole = CHART_NOW === 'whole';
  return {
    years: GRAND.years.filter((y) => !whole || y.turn <= 1).map((y) => ({ year: String(y.year), title: y.date.replace(/^1 /, ''), from: y.turn, note: y.text })),
    only: whole ? WHOLE_FROM_1939 : '',
    // How hard a grand campaign can be made, easiest first, and the level it is on unless another is chosen.
    levels: DIFFICULTY.levels.map((l) => ({ id: l.id, name: l.name, blurb: l.blurb, lines: l.lines })),
    level: DIFFICULTY.start,
    // (Version 66) How deep a grand campaign is played: which desks the player's staff runs for him. The one offered first.
    depths: DEPTH.depths.map((d) => ({ id: d.id, name: d.name, under: d.under, blurb: d.blurb })),
    depth: DEPTH.start,
    // (Version 70) The history dial's five stops, and the one a campaign opens on: none where the rules have no dial.
    histories: dialStops().map((x) => ({ stop: x.stop, id: x.id, name: x.name, under: x.under, blurb: x.blurb, lines: x.lines })),
    history: 3,
    groups: STARTS.map((group) => ({
      ...group,
      sides: group.sides.map((side) => ({
        ...side,
        aims: side.nat && group.from === 1
          ? GOAL_KEYS.map((key) => {
            const goal = GOALS[side.nat!]?.[key];
            return goal ? `${upFirst(GOAL_NAME[key])}: ${goal.text}` : '';
          }).filter(Boolean)
          : [],
      })),
    })),
  };
}

/** The grand campaign as the shared data sets it out: the days on offer, and a word to each great power for each. */
const GRAND = grandData as unknown as {
  years: { year: number; turn: number; date: string; text: string }[];
  nations: { id: string; small?: boolean; years: Record<string, string> }[];
};

/** History played by the computer up to a month, kept as saved text so that it is only played once. */
const histories = new Map<number, string>();
let historySeed = -1;

function historyTo(from: number, seed: number): Game {
  if (seed !== historySeed) {
    histories.clear(); // new dice, a new history
    historySeed = seed;
  }
  let text = histories.get(from);
  if (!text) {
    // Carry on from the latest month already played, if there is one before this.
    let latest = 0;
    for (const month of histories.keys()) if (month < from && month > latest) latest = month;
    const h = (latest ? loadGame(histories.get(latest)!) : null) ?? createGame(seed, null);
    while (h.turn < from) runTurnAI(h);
    text = saveGame(h);
    histories.set(from, text);
  }
  const loaded = loadGame(text);
  if (!loaded) throw new Error('History could not be read back');
  return loaded;
}

/** The war as the grand campaign finds it on the first day of a month: history up to then, nobody at the controls. */
/**
 * Whether the grand campaign is played on the wider world (rules version 74: North America and its seas) or kept to
 * the map of Europe. The 3D table says which, when a campaign is started: it is the wider world only where the table
 * has that world's provinces laid on it.
 */
let wideWorld = false;

function grandGame(from: number, seed: number, human: string | null): Game {
  // September 1939 is free play from the first day. A later year is history up to the day the player takes
  // over, and from that day no nation follows history's plan: each one's staff decides for itself.
  if (from <= 1) return startOpen(createGame(seed, human), wideWorld);
  return startOpen(historyTo(from, seed), wideWorld);
}

/**
 * Who can be led in the grand campaign from a month: every country still standing. The great powers named in
 * the shared data come first, each with the data's word about what the player is taking on that year, and
 * are offered only in the years the data gives them. Every other country is offered whenever it is still there.
 */
/** With the whole world off: where Japan is. The door shows it under the countries (the owner's question of 24 November 2026, "why can't you play as Japan?"). */
const BEYOND_THE_CHART = "Japan, China and the Pacific are on the whole-world map. To lead them, switch 'The map: the whole world' ON in OPTIONS and start the game again.";
/**
 * (The front door, 25 November 2026.) The 3D game's own words for a control named in a far seat's line, where they
 * are not the browser's, as the lessons have theirs (LESSON_NAMES_3D). The browser game has "Your path" on its top
 * bar. The 3D game keeps a small country's path in the foreign office, under YOUR COUNTRY'S PATH, and DIPLOMACY on
 * its top bar opens that. A line that names no control is given as it is.
 */
const DOOR_WORDS_3D: [string, string][] = [
  ['Open Your path on the top bar.', "Open DIPLOMACY on the top bar and choose YOUR COUNTRY'S PATH."],
];
const doorWords3D = (line: string): string => DOOR_WORDS_3D.reduce((said, [was, now]) => said.replace(was, now), line);
function grand(from = 1, seed = 1939, world = false) {
  wideWorld = world === true;
  const h = grandGame(from, seed, null);
  const year = String(GRAND.years.find((y) => y.turn === from)?.year ?? '');
  const order = GRAND.nations.map((n) => n.id);
  // The small countries whose path is their own to choose: led like any other, with a word about each in 1939.
  const smallOnes = new Set(GRAND.nations.filter((n) => n.small).map((n) => n.id));
  // (Release 2, Japan and the Pacific.) A country of closed ground is nobody's seat: Tibet has no army and no army
  // enters it, and it stood among the other countries on the door.
  const nations = Object.entries(h.nations)
    .filter(([nat, n]) => n.alive && !closedCountry(nat) && (!order.includes(nat) || smallOnes.has(nat) || GRAND.nations.find((x) => x.id === nat)!.years[year] !== undefined))
    .map(([nat, n]) => {
      const foes = Object.keys(h.nations).filter((other) => other !== nat && h.nations[other].alive && atWar(h, nat, other));
      return {
        nat,
        name: n.name,
        major: order.includes(nat) && !smallOnes.has(nat),
        small: smallOnes.has(nat),
        // What makes the country fight, build and earn in its own way, and its special formation, in words.
        abilities: abilityLines(nat),
        blurb: GRAND.nations.find((x) => x.id === nat)?.years[year] ?? '',
        // A far seat's own words for the door (a client's tie, a dominion's place): the browser shows them after the blurb.
        // (The front door: with the 3D game's own name for the control they point to, where they point to one.)
        door: doorWords3D(FAR_PATHS[nat] ?? ''),
        standing: foes.length ? theWords(`At war with ${listNames(foes.map((f) => h.nations[f].name))}`) : 'At peace',
        corps: h.corps.filter((c) => c.nat === nat).length,
        regions: h.regions.filter((r) => r.ctrl === nat).length,
      };
    })
    .filter((n) => n.corps > 0 || n.regions > 0)
    .sort((a, b) => (a.major === b.major ? (a.major ? order.indexOf(a.nat) - order.indexOf(b.nat) : a.small === b.small ? a.name.localeCompare(b.name) : a.small ? -1 : 1) : a.major ? -1 : 1));
  // The great powers that can be led, but not from this year: the door greys them and says when (Japan is led from
  // September 1939 for now; France not after 1940). A seat with no year at all is not listed.
  const absent = GRAND.nations
    .filter((n) => !n.small && n.years[year] === undefined && Object.keys(n.years).length > 0 && h.nations[n.id] && !nations.some((x) => x.nat === n.id))
    .map((n) => {
      const years = Object.keys(n.years).map(Number).sort((a, b) => a - b);
      return { nat: n.id, name: h.nations[n.id].name, years, line: `${h.nations[n.id].name} can be led from ${listNames(years.map(String)).replace(/ and /, ' or ')}.` };
    });
  return { from, chart: wideWorld ? CHART_NOW : 'europe', beyond: wideWorld && CHART_NOW !== 'whole' ? BEYOND_THE_CHART : '', nations, absent };
}

/**
 * (Release 2, Japan and the Pacific, 24 November 2026) Every country the rules know, for the 3D table's own list: its
 * tag, name, adjective, colour ('#rrggbb') and where it stands, in the rules' own words as the data files write
 * `align`: 'allies', 'allies_cobelligerent', 'leaning_allies', 'independent', 'leaning_axis', 'axis_cobelligerent'
 * or 'axis'. The table kept its own list from the data files, and so lagged the rules wherever a chart added
 * countries (the far side's fourteen; Tibet stands in no file at all). With a campaign running it is that campaign's
 * countries as they stand today, so it may be asked again after one changes sides. With none, it is the countries of
 * a first day on the chart asked for: `world` as TC.grand and TC.start take it (the wider chart, which is the whole
 * world where the far switch is on). That first day is laid once and kept. It changes nothing.
 */
const bookDays = new Map<boolean, Game>();
/** A first day on the chart asked for, laid once and kept: the countries the rules know before any campaign is begun. */
function bookDay(wide: boolean): Game {
  let s = bookDays.get(wide);
  if (!s) {
    s = createGame(1, null);
    if (wide) attachWorld(s);
    bookDays.set(wide, s);
  }
  return s;
}
function nationsBook(world = false) {
  const s = g ?? bookDay(world === true);
  return Object.values(s.nations).map((n) => ({ tag: n.id, name: n.name, adjective: n.adj, colour: n.color, alignment: n.align }));
}

function listNames(names: string[]): string {
  if (names.length <= 2) return names.join(' and ');
  if (names.length > 4) return `${names.slice(0, 3).join(', ')} and ${names.length - 3} more`;
  return `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}`;
}

/** Starts a campaign. With a later starting month, the computer plays history up to it and then hands over. */
function start(options?: { human?: string | null; from?: number; view?: string; seed?: number; level?: string; secure?: boolean; depth?: string; history?: number; world?: boolean; first?: boolean }) {
  wideWorld = options?.world === true;
  const human = options?.human === undefined ? 'GER' : options.human;
  const from = options?.from ?? 1;
  const seed = options?.seed ?? 1939;
  swapAsked = ''; wreckAsked = ''; offersAsked = ''; // (nothing asked in the campaign being left is remembered in this one)
  fallenNation = null;
  forgetOwnOrders();
  lastMonth = null;
  lastReel = -9;
  monthBook = null;
  lastCard = null;
  todoStood = {};
  // Air campaigns are set right after startOpen, as the war runners set them (TC_AC=1), so a war started here is the
  // war the gates measured.
  if (options?.view === 'grand') {
    g = grandGame(from, seed, human);
    openAirCampaigns(g);
  } else {
    g = createGame(seed, from > 1 ? null : human);
    if (options?.view === 'open') { startOpen(g, false); openAirCampaigns(g); }
    while (g.turn < from) runTurnAI(g);
  }
  if (options?.view === 'grand' || options?.view === 'open') { try { repairCalls.on?.(g, true); } catch { /* rules without damaged cities */ } }
  // Airfields as targets (Brian's ask; damage.json field.on): set last, as the browser's newGame sets them, after the
  // air campaigns they need. (The playtester, 22 November 21:26Z: the bridge never set them, so a 3D grand campaign
  // played with them off.)
  if (options?.view === 'grand' || options?.view === 'open') openFieldTargets(g);
  g.human = human;
  // How hard the war is to be (the grand campaign only): set once the player has his seat.
  if (human && options?.level) orderLevel(g, options.level);
  // (Version 62) A government that cannot fall, chosen as the campaign is set up.
  if (human && options?.secure) { try { orderOffice(g, false); } catch { /* no government in this game */ } }
  // (Version 66) How deep he plays: a depth sets the desks his staff runs, the cabinet, whether it can fall, and the fog of
  // war. The staff goes to work when his first month opens. A game started with no depth is the full game.
  if (human && options?.view === 'grand' && options?.depth) { try { orderDepth(g, options.depth); } catch { /* no depths in this game */ } }
  // The support teams (release 2, src/campaign/teams.ts): on in a grand campaign once release 2 opens them; release 1 never.
  if (options?.view === 'grand' && TEAMS_RELEASE) setTeams(g, true);
  // (Version 70) The history dial, for a campaign that starts at a stop other than the third: a watched war included.
  if (options?.view === 'grand' && options?.history && options.history !== 3) { try { dialCalls.order?.(g, options.history, true); } catch { /* no dial in these rules */ } }
  // The month the player took his seat, kept with the game (the chimneys of an idle country stand cold only from his second month).
  if (human) (g.flags as Record<string, number>).began = g.turn;
  // (Release 2, the spies thread of 24 November 2026: Brian played and saw no spies.) With the switch 'sw:net' the
  // player's service opens the war with its network already at work, standing on the map from the first month.
  if (human && (options?.view === 'grand' || options?.view === 'open')) layNetwork(g, human);
  // (Rules 84.3.3) The campaign FIRST COMMAND opened, marked as the browser marks it: the notes teach in any campaign
  // while they are on, and the Guide lists them by its months in this one.
  if (human && options?.first) (g.flags as Record<string, number>).firstCommand = 1;
  lessonsBegin(!!human && !!options?.first);
  // Honours earned before the player took over are his to carry; their citations are old news.
  if (from > 1) takeOver(g);
  if (human) {
    openGoals(g, human, from);
    // A country that is attacked before its first month comes round places its army on the eve of war.
    if (!(from === 1 && beginEve(g))) {
      runOthers(g, null);
      arrive(g);
    }
  }
  // (Release 2, new units ready; development only) "-TheaterR2Ready" sets TC_READY_DEMO: the player's month opens
  // with one infantry corps on order at his capital, paid for as usual and due next month, so that the pictures can
  // catch it handed over.
  if (human && (globalThis as { TC_READY_DEMO?: unknown }).TC_READY_DEMO && humanUp(g)) {
    const n = g.nations[human];
    const b = n && n.capital >= 0 ? orderCorps(g, human, 'inf' as Kind, n.capital) : null;
    if (b) b.eta = g.turn + 1;
  }
  try { openMonthBook(g); } catch { monthBook = null; }
  return view();
}

/** The whole campaign as text, to be kept and picked up again later. */
function save() {
  const s = game();
  // (1.5.2, playtest #32.) The month's report is the table's, not the rules': it is written into the save beside the
  // rules' flags only while the save is made, and taken out again as the save is loaded, so the war itself never
  // carries it and a save and load gives back the same text.
  const stood = Object.keys(todoStood).length > 0;
  if (!lastMonth && !lastCard && !stood) return { text: saveGame(s) };
  const flags = s.flags as Record<string, unknown>;
  if (lastMonth) flags.monthReport = lastMonth;
  if (lastCard) flags.monthCard = lastCard;
  // (the chief's list: how long each standing job has been left, todoStood)
  if (stood) flags.todoStood = todoStood;
  // (A save keeps only the newest reports of each kind: the mark is moved back by as many as it leaves out, or a month
  // begun after the eightieth air report would be counted from a place the loaded lists do not have.)
  if (monthBook) {
    const back = (at: number, had: number, keep: number): number => Math.max(0, at - Math.max(0, had - keep));
    flags.monthBook = {
      ...monthBook, r: back(monthBook.r, s.reports.length, KEEP_REPORTS), s: back(monthBook.s, s.seaReports.length, KEEP_SEA),
      a: back(monthBook.a, s.airReports.length, KEEP_SEA), shore: back(monthBook.shore, (s.shoreReports ?? []).length, KEEP_SEA),
    };
  }
  try { return { text: saveGame(s) }; } finally { delete flags.monthReport; delete flags.monthCard; delete flags.monthBook; delete flags.todoStood; }
}

/**
 * The month's mark a save carries (see save), or null where the save has none or it does not read right: a save from
 * before the mark was kept, or one whose mark is not of this map, closes its month from the file as before (markBackTo).
 */
function bookOfSave(s: Game): MonthMark | null {
  const flags = s.flags as Record<string, unknown>;
  const b = flags.monthBook as MonthMark | undefined;
  delete flags.monthBook;
  const count = (x: unknown): boolean => typeof x === 'number' && Number.isInteger(x) && x >= 0;
  const fine = !!b && count(b.turn) && b.turn <= s.turn
    && count(b.h) && b.h <= s.headlines.length && count(b.r) && b.r <= s.reports.length && count(b.s) && b.s <= s.seaReports.length
    && count(b.a) && b.a <= s.airReports.length && count(b.shore) && b.shore <= (s.shoreReports ?? []).length
    && Array.isArray(b.before) && b.before.length === s.regions.length && b.before.every((x) => typeof x === 'string')
    && Array.isArray(b.warring) && b.warring.every((x) => typeof x === 'string') && Array.isArray(b.orders);
  return fine ? b! : null;
}

/** How long each standing job of the chief's list had been left, as a save carries it (see save); nothing where it has none or it does not read right. */
function stoodOfSave(s: Game): Record<string, number> {
  const flags = s.flags as Record<string, unknown>;
  const kept = flags.todoStood as Record<string, unknown> | undefined;
  delete flags.todoStood;
  const out: Record<string, number> = {};
  if (kept && typeof kept === 'object' && !Array.isArray(kept)) for (const [k, v] of Object.entries(kept)) if (typeof v === 'number' && Number.isInteger(v) && v > 0 && v < 2000) out[k] = v;
  return out;
}

/** The month's report and its card a save carries (see save), each null where the save has none or it does not read right. */
function reportOfSave(s: Game): { report: typeof lastMonth; card: MonthCard | null } {
  const flags = s.flags as Record<string, unknown>;
  const m = flags.monthReport as typeof lastMonth | undefined;
  const c = flags.monthCard as MonthCard | undefined;
  delete flags.monthReport;
  delete flags.monthCard;
  const fine = !!m && typeof m.date === 'string' && Array.isArray(m.rows) && Array.isArray(m.news)
    && m.rows.every((r) => r && typeof r.nat === 'string' && typeof r.note === 'string' && typeof r.region === 'number' && r.region < s.regions.length)
    && m.news.every((x) => typeof x === 'string');
  const card = !!c && typeof c === 'object' && typeof c.date === 'string' && Array.isArray(c.staff);
  return { report: fine ? m! : null, card: card ? c! : null };
}

/**
 * (Release 2, Japan and the Pacific.) A war is continued on the map it was saved on. The game knew a save's map only
 * by its province count: with the whole world off, a whole-world save was "a save that could not be read", and with
 * it on, a war saved on Europe and the Americas loaded with the far side laid over it as of September 1939, whatever
 * its month, and the next autosave kept it so. Now the save says which map it is, the game says the true sentence,
 * and peek and load leave a war of the other map alone.
 */
const SAVED_ON_WHOLE = "This war was saved on the whole-world map. To continue it, switch 'The map: the whole world' ON in OPTIONS and start the game again.";
const SAVED_ON_AMERICAS = "This war was saved on the map of Europe and the Americas. To continue it, switch 'The map: the whole world' OFF in OPTIONS and start the game again.";
function peekChart(text: string) {
  const chart = saveChart(text);
  if (!chart) return null;
  const other = chart === 'whole' ? CHART_NOW !== 'whole' : crossesToWhole(text);
  const fits = !other && !!peekSave(text);
  return { chart, now: CHART_NOW, fits, why: fits ? '' : chart === 'whole' && other ? SAVED_ON_WHOLE : other ? SAVED_ON_AMERICAS : 'That saved war could not be read.' };
}

/** A line about a saved campaign for the opening screen, without loading it. */
function peek(text: string) {
  if (crossesToWhole(text)) return null; // (a war of the other map is not offered: TC.peekChart says why)
  const p = peekSave(text);
  if (!p) return null;
  // (The seat's name from the war in play, else from a first day on the wider chart: a sample of Europe alone knew no
  // Japan, and the line read "JAP".)
  const seat = p.human ? g?.nations[p.human] ?? bookDay(true).nations[p.human] : undefined;
  return { human: p.human, name: p.human ? seat?.name ?? p.human : null, date: turnToDate(p.turn).label, open: p.open };
}

function load(text: string) {
  // (A war saved on Europe and the Americas is never laid over the whole world by the player's CONTINUE or LOAD.)
  const loaded = crossesToWhole(text) ? null : loadGame(text);
  if (!loaded) return null;
  g = loaded;
  airCampaignsOnLoad(g);
  startGunsLoaded(g);
  lessonsBegin(false);
  swapAsked = ''; wreckAsked = ''; offersAsked = ''; // (nothing asked in the campaign being left is remembered in this one)
  fallenNation = null;
  forgetOwnOrders();
  // (Release 2, goals.ts: a war saved before the smaller countries had goals takes them up where it stands.)
  if (g.human) adoptGoals(g, g.human);
  // (The campaign playtest of 22 December 2026, its patch: the first card after a load counted the month before again,
  // Germany's 13 battles as 22.) The month's mark a save carries: what the card that closes this month is counted from.
  const bookKept = bookOfSave(g);
  const kept = reportOfSave(g);
  todoStood = stoodOfSave(g);
  lastMonth = kept.report;
  lastReel = -9;
  monthBook = bookKept;
  lastCard = kept.card;
  if (g.human && !humanUp(g)) {
    runOthers(g, null);
    arrive(g);
  }
  return view();
}

// ---- The history dial (Version 70) ---------------------------------------------------------------
// One setting of the grand campaign with five stops, from "By the book" to "Anything goes": how far the computer's
// countries may move away from what history did. Its calls are asked for by name, so that this bridge builds on
// the rules before Version 70 as well: there the dial is simply not there.

interface DialStop { stop: number; id: string; name: string; under: string; blurb: string; lines: string[] }
interface DialNow { stop: number; name: string; under: string; blurb: string; lines: string[]; loosest: number; loosestName: string; closed: { theatre: string; name: string; turn: number }[]; locked: string | null; expects?: { theatre: string; name: string; turn: number; text: string }[] }
interface ClaimRow { id: string; nat: string; on: string; name: string; why: string; ground: string[]; state: 'claims' | 'pressing' | 'marched'; since: number; onYou: boolean }
const rulesByName: Record<string, unknown> = { ...everyRule };
const dialCalls = {
  stops: rulesByName['historyStops'] as (() => DialStop[]) | undefined,
  order: rulesByName['orderHistory'] as ((g: Game, stop: number, atStart?: boolean) => boolean) | undefined,
  now: rulesByName['dialOf'] as ((g: Game) => DialNow | null) | undefined,
  whyNot: rulesByName['whyNotSetHistory'] as ((g: Game, stop: number) => string | null) | undefined,
  claims: rulesByName['claimsOf'] as ((g: Game) => ClaimRow[]) | undefined,
};
const dialStops = (): DialStop[] => { try { return dialCalls.stops ? dialCalls.stops() : []; } catch { return []; } };

// (Rules 84.2.5; ruling 211(a).) Guns and engineers never go forward alone: the rules' sentence where a force has no
// fighting corps in it, the order an army marches in (the fighting corps first), and the paper's line where his order
// leaves guns alone round a town. Asked for by name like the dial's, so that this bridge builds on the rules before
// that version too: there nothing is refused here and the corps march in the order given, as the rules then have it.
const leadCalls = {
  whyNot: rulesByName['whyNotLead'] as ((g: Game, corps: Corps[], to: number) => string | null) | undefined,
  order: rulesByName['marchOrder'] as ((g: Game, corps: Corps[]) => Corps[]) | undefined,
  leftAlone: rulesByName['gunsLeftAlone'] as ((g: Game, region: number) => string | null) | undefined,
};
const leadWhy = (g: Game, corps: Corps[], to: number): string => { try { return leadCalls.whyNot?.(g, corps, to) ?? ''; } catch { return ''; } };
const inMarchOrder = (g: Game, corps: Corps[]): Corps[] => { try { return leadCalls.order ? leadCalls.order(g, corps) : corps; } catch { return corps; } };

// Damaged cities (Brian, 20 November 2026: "when you click the cities there should be a repair button to press to
// repair the damaged buildings from artillery, bomb runs, and attacks"). Bombs, shells and the fighting leave a town
// partly in ruins, and it pays that much less until its holder pays to repair it: paid and done at once, and taken
// back with the money in the month it was ordered. Asked for by name, so that this bridge builds on rules without
// damaged cities too: there no town is ever damaged and nothing here shows.
interface RepairLike { region: number; town: string; province: string; damage: number; pct: number; holder: string; lost: number; cost: number; months: number; hit: boolean; why: string | null; poor: boolean; undo: boolean }
interface RepairAllLike { towns: RepairLike[]; pick: RepairLike[]; cost: number; gain: number; all: number; short: number }
const repairCalls = {
  on: rulesByName['setCityDamage'] as ((g: Game, on: boolean) => boolean) | undefined,
  view: rulesByName['cityDamage'] as ((g: Game, region: number, gain?: boolean) => RepairLike | null) | undefined,
  mine: rulesByName['damagedCities'] as ((g: Game) => RepairLike[]) | undefined,
  plan: rulesByName['repairAllOutlook'] as ((g: Game) => RepairAllLike | null) | undefined,
  marks: rulesByName['damageMarks'] as ((g: Game) => { region: number; town: string; damage: number; holder: string; hit: boolean }[]) | undefined,
  order: rulesByName['orderRepair'] as ((g: Game, region: number) => boolean) | undefined,
  all: rulesByName['orderRepairAll'] as ((g: Game) => string[]) | undefined,
  undo: rulesByName['orderUndoRepair'] as ((g: Game, region: number) => boolean) | undefined,
};

// Air campaigns (ruling 236.2): flown in a new grand campaign as shipped (aircampaigns.json `on`; the design director,
// 22 November 12:28Z, b623 and b636). Asked for by name, so that this bridge builds on rules without the switch too:
// there the war is played as before. A saved game keeps the switch it was started with.
const acCalls = {
  shipped: rulesByName['airCampaignsShipped'] as (() => boolean) | undefined,
  on: rulesByName['setAirCampaigns'] as ((g: Game, on: boolean) => void) | undefined,
};
function openAirCampaigns(g: Game): void {
  try { if (acCalls.shipped?.()) acCalls.on?.(g, true); } catch { /* rules without air campaigns */ }
}
/**
 * A grand campaign saved before air campaigns were flown (Brian, 23 November: "i want this in release 1 as its a major
 * part") flies them from the month it is loaded, as a new one does from its first, with one line in the news. Only a
 * grand campaign (startOpen's flag): a scenario or a history campaign is never open, so it is never touched.
 */
function airCampaignsOnLoad(g: Game): void {
  if (!isOpen(g) || g.flags.ac) return;
  openAirCampaigns(g);
  if (g.flags.ac) headline(g, 'info', 'Air campaigns are flown in this war from this month: the air forces fight standing campaigns for the sky and bomb to a plan.', g.human ?? undefined);
}

// Airfields as targets, the same way: on in a new grand campaign where the data ships them on (damage.json field.on).
// A saved game keeps the switch it was started with (g.flags.fields, saved with the flags).
const fieldCalls = {
  shipped: rulesByName['airfieldTargetsShipped'] as (() => boolean) | undefined,
  on: rulesByName['setFieldRules'] as ((g: Game, on: boolean) => boolean) | undefined,
};
function openFieldTargets(g: Game): void {
  try { if (fieldCalls.shipped?.()) fieldCalls.on?.(g, true); } catch { /* rules without airfields as targets */ }
}
/**
 * A grand campaign saved before the start guns were on lays them as it is loaded (1.5.1; Brian, 24 November 22:31Z: "Yes,
 * when I load a saved war"): once, for every great power, with one line in the news. airversion.ts startGunsOnLoad.
 */
function startGunsLoaded(g: Game): void {
  if (startGunsOnLoad(g, majorsOf(g))) headline(g, 'info', "Anti-aircraft guns now stand round each great power's capital and its two chief factory towns.", g.human ?? undefined);
}
const repairView = (g: Game, region: number, gain = true): RepairLike | null => { try { return repairCalls.view?.(g, region, gain) ?? null; } catch { return null; } };
const damagedOfMine = (g: Game): RepairLike[] => { try { return repairCalls.mine?.(g) ?? []; } catch { return []; } };
/** A town is said to be in ruins from two fifths of it; below that it is damaged (the campaign playtest of 22 December 2026). */
const inRuins = (t: { pct: number }): boolean => t.pct >= 40;
const leftAloneAt = (g: Game, region: number): string => { try { return leadCalls.leftAlone?.(g, region) ?? ''; } catch { return ''; } };

/** (Rules 84.2.5.) Why the corps picked cannot go forward onto that ground by themselves, in the rules' words; '' where they can. */
function leadOf(ids: number[], to: number) {
  const s = game(), r = s.regions[to];
  if (!r) return { why: '' };
  const picked = corpsById(s, ids);
  const first = leadWhy(s, picked, to);
  // (Rules 84.2.6; the design director's log b357.) Where enemy troops stand next door, the right-click opens the attack
  // card on the staff's best force, which may bring infantry or tanks in beside the guns: the refusal stands only where
  // that force is guns alone too, as the browser's hover reads it. (Not next door, the order is the march up, and the
  // guns would still go forward alone.)
  if (!first || !s.human || !hostileUnits(s, r, s.human).length) return { why: first };
  const near = picked.filter((c) => s.regions[c.reg]?.nb.includes(to));
  if (!near.length) return { why: first };
  try { return { why: leadWhy(s, openingForce(s, near, r).corps, to) }; } catch { return { why: first }; }
}

// ---- The alarm that names the cure (Rules 84.2.6; ruling 211(c); the UI director's sheet 35) -------------------------
// One rules reading that both games draw: homeAlarms(g, nat) in danger.ts, nearest his capital first, each with the
// row's three sentences (the second left out where nothing of his is in reach), where the nearest help stands, what a
// press picks up (`help.corps`), the province to right-click (`help.to`), and the paper's line after it (`hand`, ''
// where no army can come).
// (Release 2; the campaign playtest of 22 December 2026.) First among them, where it is so: the army his capital lies
// open to, two marches off, on a row of its own ('open') or on the row it had with a sentence more.
function alarmsOf(s: Game) {
  if (!s.human || !humanUp(s)) return [];
  let all: HomeAlarm[] = [];
  try { all = homeAlarms(s, s.human) ?? []; } catch { return []; }
  return all.map((a) => ({
    // (Release 2, danger.ts openRoad.) Where his capital lies open to this army too, the row says so before the help.
    case: a.case, region: a.region, by: a.by, lines: [a.lines?.[0], a.lines?.[1], a.capital, a.lines?.[2]].filter((t): t is string => !!t),
    help: a.help ? a.help.region : -1, pick: a.help?.corps ?? [], to: a.help?.to ?? a.region, hand: a.hand ?? '',
  }));
}

// (Rules 84.2.6; ruling 211(a) as passed at 16:54 UTC.) His own guns left alone round an enemy town: his siege's own row
// in the tray, red while the cure is in his hands, plain where nothing of his can reach them. (Rules 84.3: a press on a
// red row picks up the infantry or tanks that can come, `help`, from where they stand, `from`; a plain one centres the town.)
function gunsAloneOf(s: Game) {
  if (!s.human || !humanUp(s)) return [];
  try { return (gunsAlone(s, s.human) ?? []).filter((a) => !!a.line).map((a) => ({ region: a.region, what: a.what ?? '', red: !!a.red, line: a.line, help: a.help ?? [], from: a.from ?? -1 })); } catch { return []; }
}

// ---- Crossing a defended sea (Version 72) ---------------------------------------------------------
// The danger of a landing's crossing can be read, prepared for and brought down: the reckoning line by line, what
// would make it safer with the danger as it would then be, the list of crossings open to the player, the one he
// names as his plan, and the shipping that carries his armies.

// (Version 73) Whether the sea behind a beach stays open to the supply ships once the force is ashore: a ticket shaped like the reckoning.
interface SeaHoldView { sea: number; open: boolean; port: boolean; lines: { label?: string; value?: string; effect?: string }[]; contested?: boolean; island?: boolean; months?: number; rested?: number; known?: { open: boolean; contested: boolean } }
/**
 * (The Pacific playtest, 24 December 2026.) The sea behind a beach as the player's card may speak of it: under his fog,
 * the sums made on the enemy his side knows of (navy.ts seaHold, `known`), so that the warning never counts a fleet
 * the fleet page has not found. With the fog off it is the rule's own answer. No order and no rule reads it.
 */
const holdSeen = <T extends SeaHoldView>(h: T): T => (h.known ? { ...h, open: h.known.open, contested: h.known.contested } : h);
interface CrossAccount { risk: number; loss: number; sky: string; worst: number; skyWon: number | null; lines: { label?: string; value?: string; effect?: string }[]; helps: { id: string; text: string; risk: number }[]; hold?: SeaHoldView }
interface CrossingRow { foe: string; owner: string; home: boolean; from: { id: number; name: string }; to: { id: number; name: string }; path: number[]; bar: string | null; barred: string | null; account: CrossAccount; planned: boolean; hope?: boolean }
const seaCalls = {
  crossings: rulesByName['crossings'] as ((g: Game) => CrossingRow[]) | undefined,
  plan: rulesByName['orderCrossingPlan'] as ((g: Game, from: number | null, to: number | null) => boolean) | undefined,
  lift: rulesByName['liftOf'] as ((g: Game) => { lift: number; left: number; building: number[]; room: number } | null) | undefined,
};

/** The player's shipping for armies, in a line: what it carries a month, what is left this month, and the troopships on the slips. */
function liftLine(s: Game): string {
  try {
    const l = seaCalls.lift ? seaCalls.lift(s) : null;
    if (!l) return '';
    const slips = (l.building ?? []).length;
    return `Sea lift: your shipping carries ${l.lift} corps a month, and ${l.left} ${l.left === 1 ? 'is' : 'are'} left this month.${slips ? ` ${slips} lot${slips === 1 ? '' : 's'} of troopships on the slips, the first ready in ${turnToDate(Math.min(...l.building)).label}.` : ''}`;
  } catch { return ''; }
}

/** (Version 73) The holding of the sea behind a beach as lines to read, under a heading of its own; nothing where the rules have none. */
function holdLines(h: SeaHoldView | undefined | null): string[] {
  if (!h || !(h.lines ?? []).length) return [];
  return ['ONCE ASHORE: HOLDING THE SEA BEHIND THE BEACH', ...h.lines.map((l) => `\u00B7 ${l.label ?? ''}${l.value ? `: ${l.value}` : ''}${l.effect ? `  (${l.effect})` : ''}`)];
}
/** (Version 73) The warning where the enemy could close that sea behind the force, in the browser's own words; nothing where he could not. */
function holdWarning(s: Game, h0: SeaHoldView | undefined | null, landing: boolean): string {
  if (!h0) return '';
  const h = holdSeen(h0);
  const sea = s.seas[h.sea]?.name ?? 'sea';
  // (Version 76: a whole island that can be cut off, where the force lives a while on what it carries, and a sea that is contested)
  if (!h.open && h.island) return `Once ashore the force is on its own: the enemy can close the ${sea} behind it. Cut off, it can hold out for about ${h.months === 1 ? 'a month' : `${h.months ?? 0} months`} on what it carries.`;
  if (h.open) return h.contested ? `Once ashore, the ${sea} behind the force is contested: yours today, but the enemy can bring ships enough to fight you for it.` : '';
  return landing
    ? `As things stand the enemy can close the ${sea} behind the force, and the troops would be cut off from their supplies: beat his fleets, or bring more of your own ships and aircraft into that sea first.`
    : `Once ashore, the enemy can close the ${sea} behind the force: he can bring more than twice your strength into it.`;
}

/** The reckoning of a crossing as lines to read: each line of the account, then what would make it safer and the danger as it would then be. */
function accountLines(a: CrossAccount | undefined | null): string[] {
  if (!a) return [];
  const out: string[] = [];
  for (const l of a.lines ?? []) out.push(`${l.label ?? ''}${l.value ? `: ${l.value}` : ''}${l.effect ? `  (${l.effect})` : ''}`);
  if ((a.helps ?? []).length) {
    out.push('What would make it safer:');
    for (const h of a.helps) out.push(`${h.text.replace(/[.\s]+$/, '')}: the danger would then be about ${Math.round(h.risk * 100)} in 100.`);
  }
  return out.filter(Boolean);
}

/** The crossings open to the player: for each shore an enemy holds that his army cannot march to, the safest way over, what bars it, why, and what would help. */
function crossingsPage(s: Game): Page | null {
  if (!seaCalls.crossings || !s.human) return null;
  const up = humanUp(s) && !onEve(s);
  let list: CrossingRow[] = [];
  try { list = seaCalls.crossings(s); } catch { list = []; }
  const rows: PageRow[] = list.map((c) => {
    const risk = Math.round((c.account?.risk ?? 0) * 100);
    return {
      nat: c.owner, title: `${c.from.name} to ${c.to.name}${c.planned ? '  \u00B7  YOUR PLAN' : ''}`,
      lines: [c.bar ? `Barred today: ${c.bar}` : `Open today. About ${risk} in 100 of the force would be caught at sea.`,
        ...(c.hope ? ['It is listed because it would be the safest way to this shore once the sky over the beach was won.'] : []), ...accountLines(c.account), ...holdLines(c.account?.hold)],
      // (Version 73: set out in red where the enemy could close the sea behind the force)
      alarm: holdWarning(s, c.account?.hold, false),
      buttons: [c.planned
        ? { label: 'DROP THE PLAN', act: 'crossing:none', ok: up, tip: 'Your admirals and your air staff go back to their own judgement.' }
        : { label: 'NAME THIS THE PLAN', act: `crossing:${c.from.id}:${c.to.id}`, ok: up, tip: 'Where you have handed them the navy and the air war, your admirals stand a fleet off this beach and your air staff fights for the sky over it. The landing itself is always your own order.' }],
    };
  });
  return {
    id: 'crossings', title: 'SEA CROSSINGS',
    headline: rows.length ? `${rows.length} shore${rows.length === 1 ? '' : 's'} across the water` : 'No crossing to plan',
    note: liftLine(s) || 'You have no shipping for an army.', top: [],
    sections: [{
      heading: 'THE CROSSINGS',
      text: rows.length ? 'For each shore an enemy holds that your army cannot march to: the safest way over from one of your ports, what bars it today, why it is as dangerous as it is, and what would make it safer. Each figure is exact: do the thing and the danger is that number.'
        : 'Every enemy shore can be reached by land, or you are at war with nobody across the sea.',
      rows,
    }],
  };
}
const dialNow = (s: Game): DialNow | null => { try { return dialCalls.now ? dialCalls.now(s) : null; } catch { return null; } };

/**
 * Claims and ambitions for the Powers view, worded as the browser words them: who claims what ground from whom, and
 * how far it has gone. Claims on the player's ground come first. Null where there is nothing to say (no dial, or
 * a dial that has never stood loose enough for a claim).
 */
function claimsPane(s: Game): { lead: string; rows: { title: string; from: string; tag: string; state: number; onYou: boolean; region: number }[] } | null {
  try {
    const d = dialNow(s);
    if (!d) return null;
    const list = dialCalls.claims ? dialCalls.claims(s) : [];
    if (!list.length && d.stop <= 3) return null;
    const rows = list.map((c) => {
      const when = turnToDate(c.since).label, at = s.byName[c.ground[0]];
      return {
        title: `${upFirst(theName(s, c.nat))} claims ${c.name}`,
        from: `from ${theName(s, c.on)}${c.why ? `: ${c.why}` : ''}.`,
        tag: c.state === 'marched' ? `At war for it since ${when}` : c.state === 'pressing' ? `Pressing its claim since ${when}: it may march` : 'A claim it has not pressed',
        state: c.state === 'marched' ? 2 : c.state === 'pressing' ? 1 : 0,
        onYou: !!c.onYou,
        region: at ? at.id : -1,
      };
    });
    const lead = d.stop > 3
      ? `With the history dial at ${d.name}, a country outside the war may press a claim on ground a neighbour holds and march for it when its moment comes. It always gives warning first, and every claim that could be pressed is listed here.${rows.length ? '' : ' No country holds a claim it could press today.'}`
      : 'Raised while the history dial stood looser than it does now. A war begun for a claim is fought to its end.';
    return { lead, rows };
  } catch { return null; }
}

/** The dial's part of the staff's room: where it stands, the five stops with a button each, and where history's book is closed. */
function dialSection(s: Game): { heading: string; text: string; rows: PageRow[] } | null {
  const d = dialNow(s), stops = dialStops();
  if (!d || !stops.length) return null;
  const up = humanUp(s) && !onEve(s);
  const closed = d.closed.map((c) => `History's book is closed in ${c.name} since ${turnToDate(c.turn).label}.`);
  return {
    heading: 'THE HISTORY DIAL',
    text: [`How far the other countries may move away from what history did. It stands at ${d.name} (${d.under}). ${d.blurb}`,
      d.locked ? d.locked : 'The dial leashes the world the computer runs, never you: your own orders are free at every stop.',
      d.loosest !== d.stop ? `This campaign has been played as loose as ${d.loosestName}.` : '', ...closed,
      // (Version 72) What history's book still expects, soonest first.
      ...((d.expects ?? []).length ? ["History's book still expects:", ...(d.expects ?? []).slice(0, 4).map((e) => `${turnToDate(e.turn).label}, ${e.name}: ${e.text}`)] : [])].filter(Boolean).join('\n'),
    rows: stops.map((x) => {
      const on = x.stop === d.stop;
      let why: string | null = null;
      try { why = on ? null : dialCalls.whyNot ? dialCalls.whyNot(s, x.stop) : null; } catch { why = null; }
      return {
        nat: '', title: `${x.stop}  ·  ${x.name}  ·  ${x.under}${on ? '  ·  where it stands' : ''}`, lines: [x.blurb, ...x.lines],
        // (The UI director, 11:19 on build 1638, as for the depth played: the stop the dial stands at has no button.
        // Its title already says where it stands.)
        buttons: on ? [] : [{ label: `TURN THE DIAL TO ${x.name.toUpperCase()}`, act: `history:${x.stop}`, ok: up && !why,
          tip: why ?? "The change reaches the other countries' decisions from next month. It can be turned again in any month." }],
      };
    }),
  };
}

// ---- Marches that carry on ------------------------------------------------------------------------
// (Rules Version 82; the design director's rulings 87, 93 and 94.) A march to friendly ground is a standing order:
// the corps goes as far as it can at once, and on again as each of the player's months opens, until it arrives. A
// corps with no moves left sets off as the next month opens, to the province next door as to any other. Its first
// leg always marches; after that it halts only for news (the enemy can now reach its next halt, it was attacked, or
// the way is closed), and says which. Any other order ends it. All of it is the rules' own (src/campaign/marches.ts),
// kept with the game as flags, so that a saved game reads the same in the browser and here.
const monthsOf = marchMonths;
const inMonths = aboutMonths;

/** Where a picked-up army could go: anywhere any one of its corps could, and what it could attack. */
function reachOf(ids: number[]) {
  const s = game();
  const merged = new Map<number, { id: number; cost: number; attack: boolean; prev: number; war?: string; take?: boolean }>();
  if (humanUp(s)) {
    const cs = corpsById(s, ids);
    for (const c of cs) {
      for (const [id, r] of reach(s, c)) {
        if (id === c.reg) continue;
        const old = merged.get(id);
        if (!old || r.cost < old.cost) merged.set(id, { id, cost: r.cost, attack: r.attack || !!old?.attack, prev: r.prev });
        else if (r.attack) old.attack = true;
      }
    }
    // Ground across a neutral frontier: the army can go there only by declaring war, and the game asks first.
    for (const [id, on] of invasions(s, cs)) {
      if (merged.has(id)) continue;
      const from = cs.find((c) => s.regions[c.reg].nb.includes(id));
      merged.set(id, { id, cost: 0, attack: false, prev: from ? from.reg : -1, war: on });
    }
    // (Rules 84.1, ruling 175(c).) Enemy ground with no army in its field: marching there is the order to take the
    // place. The game asks takeOutlook what the march will meet before it sends anybody.
    try {
      const me = s.human;
      // (The playtest, 22 December 2026: the Royal Artillery beside an empty Fez was shown the place as theirs to take,
      // and stood still. Guns and engineers lead nowhere, rules 84.2.5: ground the rules refuse them is not marked.)
      if (me) for (const e of merged.values()) if (!e.attack && !e.war && atWar(s, me, s.regions[e.id].ctrl) && !leadWhy(s, cs, e.id)) e.take = true;
    } catch { /* (a reach without the marks is still a reach) */ }
  }
  // Enemy reach (release 1): how far the enemy corps the player can see could strike next month. Kept to the ground
  // that matters to the army in hand: his side's own, and wherever this army could go.
  let danger = new Set<number>();
  try {
    const me = s.human;
    if (me && humanUp(s)) danger = enemyReach(s, (id) => { const r = s.regions[id]; return r.ctrl === me || allied(s, r.ctrl, me) || merged.has(id); });
  } catch { danger = new Set<number>(); }
  // Friendly ground beyond this month's reach (release 1, marches that carry on): each such province with about how
  // many months the march would take, two by two; and the road still ahead of a corps already on a standing march.
  const far: number[] = [];
  let standing: number[] = [];
  let standingTo = -1;
  // (Ruling 87.) True when every corps in hand that takes orders has used its moves: an order is kept for next month.
  let spent = false;
  try {
    if (humanUp(s) && !onEve(s)) {
      const cs = corpsById(s, ids).filter((c) => canOrder(s, c));
      const lead = cs[0];
      spent = cs.length > 0 && cs.every((c) => c.ap <= 0);
      if (lead) {
        for (const [id, g] of farGround(s, lead)) {
          // (a province next door that cannot be entered this month is full: that is a matter of changing places, not of a long march)
          // (Ruling 87: but a corps with no moves left is another matter. Its march next door is kept like any other, and sets off as the next month opens.)
          if (id === lead.reg || merged.has(id) || (lead.ap > 0 && s.regions[lead.reg].nb.includes(id)) || far.length >= 1200) continue;
          far.push(id, monthsOf(lead, g.cost));
        }
        const on = cs.find((c) => marchOf(s, c) >= 0);
        if (on) { standingTo = marchOf(s, on); standing = farRoad(s, on, standingTo)?.road ?? []; }
      }
    }
  } catch { far.length = 0; standing = []; standingTo = -1; spent = false; }
  return { regions: [...merged.values()], danger: [...danger], far, standing, standingTo, spent };
}

/**
 * (The 1.5.3 patch; the playtest's finds 14 and 18.) The reach of the army in hand as the 3D game asks for it: its
 * garrison looked at as if out (lookOut), and two things more. `out`: the corps of the hand inside a town that an
 * order would bring out with a move to make (comeOut brings them all or none, and one that went in this month has
 * none once out), so that a hand of a garrison and a field army can say which come out. `why`: for a hand that is all
 * garrison and can march nowhere this month, the reason, in the sentence garrisonWhy gives. (The 1.5.3 review.) It
 * is spent as any hand is (reachOf): not on the eve of war, where a corps brought out of its town has its whole month
 * when the war opens, as every corps in the field has. `stays`: for a hand beside the army in the field, why the last
 * of its corps inside a town that no order brings out with a move stays inside (staysWhy), so that the 3D game takes
 * it out of the hand and says so.
 */
function reachHand(ids: number[]) {
  const s = game();
  const inside = insideOf(s, ids);
  let out: number[] = [];
  const seen = comeOut(ids, () => {
    out = inside.filter((c) => c.town === undefined && !c.dead && c.ap > 0).map((c) => c.id);
    return reachOf(ids);
  }, true);
  const stuck = humanUp(s) && !out.length ? garrisonHand(s, ids) : [];
  const mixed = humanUp(s) && inside.length > 0 && !stuck.length && inside.length < corpsById(s, ids).length;
  return { ...seen, out, why: stayLine(s, stuck), stays: mixed ? staysWhy(s, ids, out) : '' };
}

/**
 * (Rulings 88, 101 and 102(b).) The round of armies as the rules count it (round.ts), so that both builds show the
 * same numbers: `bright` on NEXT ARMY's disc (while it is above nothing END THE MONTH stays dark), `quiet` for the
 * rear, `front` for how many of the bright stand at the front, `all` for every army Tab still goes to, and `idle`
 * for the question at the month's end.
 */
function roundOf(s: Game) {
  try {
    const c = roundCount(s);
    // (rulings 111(f) and 116: the bright count in the rules' own words, the same beside NEXT ARMY and in the question)
    return { bright: c.bright, quiet: c.quiet, front: c.front, all: armyRound(s).length, idle: frontIdle(s).length, words: roundWords(c), question: c.bright > 0 ? roundQuestion(c) : '' };
  } catch { return { bright: 0, quiet: 0, front: 0, all: 0, idle: 0, words: '', question: '' }; }
}

/** The army Tab goes to next, given those already visited this round and where the eye is (the rules' nextArmy). */
function nextArmyOf(seen: number[], x: number, y: number) {
  try {
    const n = nextArmy(game(), seen, Number.isFinite(x) && Number.isFinite(y) ? { x, y } : null);
    return { reg: n.army ? n.army.reg : -1, seen: n.seen, again: n.again };
  } catch { return { reg: -1, seen: [] as number[], again: false }; }
}

/** STAND THIS MONTH for the army in a province, or taking it back: kept in the game itself, so in its saves. */
function standOf(reg: number, on: boolean) {
  const s = game();
  let changed = 0;
  try { changed = standArmy(s, reg, on); } catch { changed = 0; }
  let stands = '';
  try { stands = armyStands(s, reg) ?? ''; } catch { stands = ''; }
  return { changed, stands, holds: holdsWord(s, reg), view: view() };
}

/** How much of the army in a province holds its line: 'all', 'some', 'none', or '' where it has nothing that could. */
function holdsWord(s: Game, reg: number): string {
  try { return armyHolds(s, reg) ?? ''; } catch { return ''; }
}

/**
 * (Release 2; Brian, 16 December 2026, of the campaign: "very choppy, clunky"; the plan he said "yes to all" to:
 * "'Hold this line' orders that last. Armies you've posted stay posted and stop asking for orders every month".)
 * HOLD THIS LINE for the army in a province, or taking it back: kept in the game itself, so in its saves. `note` is
 * what the order means where it was given, in a sentence for the notice line.
 */
function holdOf(reg: number, on: boolean) {
  const s = game();
  let changed = 0, front = false;
  try { changed = holdArmy(s, reg, on); front = atFront(s, reg); } catch { changed = 0; }
  const holds = holdsWord(s, reg);
  let stands = '';
  try { stands = armyStands(s, reg) ?? ''; } catch { stands = ''; }
  const note = !changed ? '' : holdNote(on, front);
  return { changed, holds, stands, note, view: view() };
}

/** What an order to hold means where it was given, or its taking back, in a sentence for the notice line. */
const holdNote = (on: boolean, front: boolean): string =>
  !on ? 'The order to hold is taken back: this army waits for orders again.'
    : front ? 'This army holds its line. It asks for no more orders until you give it one or take this back.'
      : 'This army holds its line. It asks for no more orders until you give it one, or an enemy comes next door.';

/**
 * True where the game in hand offers HOLD THIS LINE (release 2, tc.UI.HoldOrder): the 3D game sets
 * globalThis.TC_HOLD_ORDER before the rules load (CampaignSession.cpp, beside TC_BUILD_DOOR), so that the pages the
 * rules lay out offer the order only where the army's own card does. Where it is not set no page offers it; an
 * order already given is shown and can be taken back, as on the card.
 */
const holdOrderOn = (): boolean => !!(globalThis as { TC_HOLD_ORDER?: unknown }).TC_HOLD_ORDER;

/**
 * (For the photographer only.) Cuts a province's railway by the rules' own cutRail, with a cause; or, with `how`
 * "report" or "seen", writes down only that the player knows of a cut there (for the hollow sign of a cut he cannot see).
 */
function stageCut(region: number, cause: string, how: string) {
  const s = game();
  if (!s.regions[region]) return { ok: false, view: view() };
  const why = (['bombed', 'agent', 'saboteurs', 'retreat', 'hasty', 'order'].includes(cause) ? cause : 'bombed') as RailCause;
  if (how === 'report' || how === 'seen') {
    (s.intel.cuts ??= {})[region] = { t: Math.max(1, s.turn - 1), how, why };
    return { ok: true, view: view() };
  }
  const done = cutRail(s, region, why);
  return { ok: done, view: view() };
}

/**
 * (For the photographer only: no start has a place with anti-aircraft guns, and the raid card's defences need a
 * picture.) Gives a province guns of a level, as if they had been built there.
 */
function stageGuns(region: number, level: number) {
  const s = game();
  if (s.regions[region]) s.flags[`wk:aa:${region}`] = Math.max(0, Math.min(3, Math.round(level)));
  return { ok: !!s.regions[region], view: view() };
}

/**
 * (Release 2, spyreport.ts; Brian, 10 December 2026: "Ghosts on map and in odds".) The plants his agents swallowed, as
 * corps on his map: each ghost's corps stand with the army it was reported with, so that army's plate counts them,
 * with a question mark and a REPORTED tag. Their numbers are made up (never a corps' own), and nothing can be done
 * with them. None with the switch off, and none on ground he cannot see.
 */
function ghostCorps(s: Game, seen: Uint8Array) {
  const out: object[] = [];
  for (const x of ghostsOf(s, s.human)) {
    if (!seen[x.reg]) continue;
    // (Who reported it: the agent it was fed to, or, for an enemy staff's dummy army, his forward posts: staffdummy.ts.)
    const src = ghostSource(s, x);
    const each = Math.max(1, Math.round(x.divs / x.corps));
    const grade = ghostGrade(s, x);
    for (let k = 0; k < x.corps; k++) {
      out.push({
        id: -(1000000 + x.id * 8 + k), nat: x.nat, name: 'Reported, not confirmed', kind: x.kind, elite: '', divs: each, str: 1, org: 0.5, reg: x.reg,
        ap: 0, apMax: 0, gen: null, posture: 'stand', canOrder: false, supplied: true, men: each * 15000, xp: 0, grade: '', nick: null, honours: [], dim: false,
        reported: `${src.from} · ${grade.toLowerCase()}`,
        // (Brian 11 Dec 2026 04:55Z, of the look tray: "very overwhelming and cluttered".) The parts of that line for the
        // calm look's one card of everything reported: who, how they knew, how sure in words and in pips (1 to 4).
        reportedFrom: src.from, reportedHow: src.how,
        reportedGrade: grade, reportedSure: GRADE_PIPS[grade],
      });
    }
  }
  return out;
}

/**
 * (Release 2, spychecks.ts 'Neutral newspapers'.) The armies the neutral papers write of, as corps on his map: only on
 * ground he cannot see, where nothing else is drawn, so a story never doubles an army in his sight. Always doubtful, with
 * a question mark and a REPORTED tag, and no part of any odds. Two papers with the same story draw one army, the larger.
 */
function pressCorps(s: Game, seen: Uint8Array) {
  const out: object[] = [], drawn = new Map<string, ReturnType<typeof pressOf>[number]>();
  for (const x of pressOf(s, s.human)) {
    const key = `${x.reg}|${x.nat}`, was = drawn.get(key);
    if (!seen[x.reg] && (!was || x.divs > was.divs)) drawn.set(key, x);
  }
  for (const x of drawn.values()) {
    const each = Math.max(1, Math.round(x.divs / x.corps));
    for (let k = 0; k < x.corps; k++) {
      out.push({
        id: -(500000000 + x.id * 64 + Math.min(k, 63)), nat: x.nat, name: 'Reported, not confirmed', kind: 'inf', elite: '', divs: each, str: 1, org: 0.5, reg: x.reg,
        ap: 0, apMax: 0, gen: null, posture: 'stand', canOrder: false, supplied: true, men: each * 15000, xp: 0, grade: '', nick: null, honours: [], dim: false,
        reported: `${paperName(x.paper)} \u00B7 doubtful`, reportedFrom: paperName(x.paper), reportedHow: 'read in a neutral country, true or propaganda', reportedGrade: 'DOUBTFUL', reportedSure: GRADE_PIPS.DOUBTFUL,
      });
    }
  }
  return out;
}

/** (Release 2, spychecks.ts 'Night patrols'.) The enemy armies beside the player's front, and whether a patrol can go to each now. */
function patrolPlaces(s: Game) {
  if (!patrolsOn(s) || !s.human) return [];
  const up = humanUp(s) && !onEve(s), at = new Set<number>();
  for (const c of s.corps) if (!c.dead && c.nat === s.human && c.kind !== 'fort') for (const j of s.regions[c.reg].nb) at.add(j);
  return [...at].sort((a, b) => a - b).filter((j) => s.regions[j].units.some((c) => !c.dead && c.kind !== 'fort' && atWar(s, s.human!, c.nat))).map((j) => {
    const why = up ? whyNoPatrol(s, j) : 'It is not your month.';
    return { region: j, ok: why === null, out: patrolsOut(s).some((p) => p.reg === j), tip: why ?? patrolTip(s, j) };
  });
}

/** (Release 2, spyreport.ts) The attack card's rows for the ghosts reported with the defence: counted in its odds, never fought. */
function ghostDefenders(s: Game, to: number, defenders: Corps[]) {
  const gh = ghostShare(s, to, defenders, s.human);
  if (!gh) return [];
  // (The card's roster gives the arm, the divisions and the men after the name, as for a corps it knows: the men as the
  // map's plate counts them, so the strength line adds up.)
  return gh.list.map((x) => ({ id: -(1000000 + x.id * 8), nat: x.nat, name: `Reported, not confirmed (${x.corps === 1 ? 'one corps' : `${inWords(x.corps)} corps`}, ${ghostGrade(s, x).toLowerCase()})`, kind: x.kind, divs: x.divs, men: Math.max(1, Math.round(x.divs / x.corps)) * x.corps * 15000, gen: null }));
}

/** (For the photographer only.) Flies a reconnaissance flight over a province by the rules' own sendScout, with the first of the player's air groups that can go. */
function stageRecon(region: number) {
  const s = game();
  let said = '';
  try {
    for (const f of s.airFleets) {
      if (f.nat !== s.human) continue;
      const flown = sendScout(s, f.id, region);
      if (flown.ok) { said = flown.text || 'flown'; break; }
    }
  } catch { /* none could go */ }
  return { ok: !!said, said, view: view() };
}

/** How much of the army in a province stands this month: 'all', 'some', 'none', or '' where it has nothing to stand. */
function standsOf(reg: number) {
  // (`holds`, release 2: how much of it holds its line, HOLD THIS LINE; asked with the same question)
  try { return { stands: armyStands(game(), reg) ?? '', holds: holdsWord(game(), reg) }; } catch { return { stands: '', holds: '' }; }
}

/**
 * (Ruling 86.) Where each gate's mark stands: on the water at its narrowest, by latitude and longitude. A gate the
 * rules add later, and not named here, stands on the province that holds it until it is given a place.
 */
const GATE_AT: Record<string, [number, number]> = {
  'the Panama Canal': [9.62, -79.92],
  'the Danish straits': [55.35, 10.95],
  'the Strait of Gibraltar': [35.95, -5.6],
  'the Turkish straits': [40.2, 26.4],
};

/**
 * (Speed, the far map, 24 November 2026.) Where gates.ts sets a gate's mark that has no place above: worked out from the
 * chart alone (the two seas' borders and middles, the province's middle, the land's outlines, the chart's sea squares,
 * which world it is), none of which changes in a campaign, and it was a twentieth of every picture of the far map.
 * So it is worked out once a gate and kept beside the gate, and asked again if the gate, its seas, its province, the
 * list of provinces (the wider world adds to it) or the chart is not the one it was worked out on.
 */
const gateSpotKept = new WeakMap<object, { a: number; b: number; region: number; world: unknown; seas: unknown; regions: unknown; n: number; spot: { x: number; y: number } }>();
function gateSpotOf(s: Game, gt: Game['gates'][number]): { x: number; y: number } {
  const k = gateSpotKept.get(gt);
  if (k && k.a === gt.a && k.b === gt.b && k.region === gt.region && k.world === s.flags.world && k.seas === s.seas && k.regions === s.regions && k.n === s.regions.length) return k.spot;
  const spot = gateSpot(s, gt);
  gateSpotKept.set(gt, { a: gt.a, b: gt.b, region: gt.region, world: s.flags.world, seas: s.seas, regions: s.regions, n: s.regions.length, spot });
  return spot;
}

/**
 * (Rulings 86 and 90b.) The sea gates as the player is shown them. Who holds each, whether his ships may pass and
 * the words for it are the rules' own (gates.ts, which reads canPass and each gate's own rule), so that both builds
 * say the same. The box marks the words that answer the question in a colour of their own, so the line is handed
 * over in three parts: what comes before "Open to your ships." or "Shut to your ships:", those words, and the rest.
 * A gate with no place given above stands where the rules put it (gateSpot).
 */
function gatesOf(s: Game) {
  try {
    return gateViews(s, s.human ?? null).map((v) => {
      const gt = s.gates[v.id];
      const at = GATE_AT[gt.name];
      const spot = at ? { x: (at[1] + 11) * 25.7115, y: (71.4 - at[0]) * 40 } : gateSpotOf(s, gt);
      const open = v.open !== false;
      const key = open ? 'Open to your ships' : 'Shut to your ships:';
      const i = v.line.indexOf(key);
      const mark = i < 0 ? '' : open && v.line[i + key.length] === '.' ? `${key}.` : key;
      const lead = i < 0 ? v.line : v.line.slice(0, i), rest = i < 0 ? '' : v.line.slice(i + mark.length);
      // (for a fleet's route that is refused: the gate named, with the same reason, as gateBar words it)
      const shut = open ? '' : `${v.theName} ${/s$/.test(v.name) ? 'are' : 'is'} closed to your ships: ${v.why}.`;
      return { id: v.id, name: v.name, x: spot.x, y: spot.y, holder: v.holder, open, lead, mark, rest, shut, order: v.order ?? '', orderLine: v.orderLine, shutLine: v.shutLine };
    });
  } catch { return []; }
}

/** (Ruling 86.) The seas a fleet would reach this month but for a gate shut to it, each with that gate: sea, gate, sea, gate. */
function barredSeas(s: Game, f: Game['fleets'][number]): number[] {
  const out: number[] = [];
  try {
    const now = new Set(fleetReach(s, f));
    for (let z = 0; z < s.seas.length; z++) {
      if (now.has(z)) continue;
      const bar = gateBar(s, f, z);
      if (bar) out.push(z, bar.gate.id);
    }
  } catch { out.length = 0; }
  return out;
}

/**
 * (Ruling 87.) Before the order is given: could the corps in hand be marched to that place on a standing order, about
 * how long it would take, the road, and the line for the pointer. All of it is the rules' own (marches.ts); for more
 * than one corps the line speaks of them together. Nothing in the game is changed by asking.
 */
function marchPlanOf(ids: number[], to: number, army = '', armyIds: number[] = [], together = false) {
  const none = { ok: false, spent: false, now: false, months: 0, road: [] as number[], line: '' };
  try {
    const s = game();
    const cs = corpsById(s, ids).filter((c) => canOrder(s, c));
    if (together) return togetherPlan(s, cs, to);
    const lead = cs[0];
    if (!lead || !s.regions[to]) return none;
    const p = planMarch(s, lead, to);
    let line = p.line.split(lead.name).join(shortName(lead.name)), months = p.months;
    if (p.ok && !p.now && cs.length > 1) {
      for (const c of cs.slice(1)) { const q = planMarch(s, c, to); if (q.ok && !q.now) months = Math.max(months, q.months); }
      const all = cs.every((c) => c.ap <= 0);
      // (One voice after a press) named as the order's own sentence will name them: the army, or so many corps of it
      const { who, many } = whoOf(cs, army, armyIds);
      line = all ? `${leading(who)} ${many ? 'march' : 'marches'} here from next month, ${inMonths(months)}.`
        : `${leading(who)} ${many ? 'march' : 'marches'} here over ${inMonths(months)}, going on by ${many ? 'themselves' : 'itself'} as each month opens.`;
    }
    return { ok: p.ok, spent: p.spent, now: p.now, months, road: p.road, line };
  } catch { return none; }
}

/** (Release 2, tc.UI.GroupOrder) What a joint order answers where the place is not his or a friend's. */
const TOGETHER_ONLY_MARCH = 'Several armies in hand march only onto ground that is yours or a friend\'s. An attack, or a march onto other ground, is ordered army by army, with its odds in front of you: Esc puts the armies down.';

/**
 * (Release 2, tc.UI.GroupOrder; Brian, 16 December 2026, of the campaign: "very choppy, clunky"; the plan he answered
 * "yes to all": "Send several armies together. Pick a few, give one order, and they all march".) Several armies in
 * hand and one order: whether it can go to that place, about how many months the slowest of them takes, and where it
 * cannot, the reason. A joint order is a march and nothing else: onto his own ground or a friend's, by this month's
 * road for those it carries there and as a march that carries on for the rest (marches.ts). It never attacks, never
 * takes ground and never asks a country at peace for war: those are ordered army by army, where the odds are shown.
 * Nothing in the game is changed by asking.
 */
function togetherPlan(s: Game, cs: Corps[], to: number) {
  const no = (line: string) => ({ ok: false, spent: false, now: false, months: 0, road: [] as number[], line });
  const place = s.regions[to];
  if (!place || !s.human) return no('');
  if (!cs.length) return no('None of the armies in hand takes an order this month.');
  if (!allied(s, s.human, place.ctrl)) return no(TOGETHER_ONLY_MARCH);
  const going = cs.filter((c) => c.reg !== to);
  if (!going.length) return no('They are there already.');
  // (his own ground with an enemy army standing on it is an attack all the same, and is ordered army by army)
  if (going.some((c) => reach(s, c).get(to)?.attack)) return no(TOGETHER_ONLY_MARCH);
  let months = 0, can = 0, now = true, why = '';
  for (const c of going) {
    const p = planMarch(s, c, to);
    if (!p.ok) { why ||= p.line; continue; }
    can++;
    if (!p.now) { now = false; months = Math.max(months, p.months); }
  }
  if (!can) return no(why || 'None of them can march there.');
  return { ok: true, spent: going.every((c) => c.ap <= 0), now, months, road: [] as number[], line: '' };
}

/** (Version 65) The swap last offered: asked once, done when the same march is ordered again. */
let swapAsked = '';

/** A corps' own name, without the divisions in brackets that some names in the data still carry ("First Army (1st Division)" is First Army). */
const shortName = (name: string): string => name.replace(/\s*\([^()]*Division[^()]*\)\s*$/, '');
/** A sentence's first letter made a capital ("the American army" leading a sentence). */
const leading = (text: string): string => text.charAt(0).toUpperCase() + text.slice(1);

/**
 * (One voice after a press; the UI director's brief, ruled by the design director at 17:16 UTC on 17 November.) Who
 * an order speaks of: the whole army in hand by the army's own name, as the tray's head names it ("the American
 * army", "Heinz Guderian's army"); part of it as "2 corps of the American army"; one corps alone by its own name.
 * `army` and `armyIds` are the table's: the army's name and the corps it has in the field there.
 */
function whoOf(cs: Corps[], army: string, armyIds: number[]): { who: string; many: boolean } {
  if (cs.length === 1) return { who: shortName(cs[0].name), many: false };
  const has = new Set(cs.map((c) => c.id));
  if (army && armyIds.length > 0 && armyIds.every((id) => has.has(id))) return { who: army, many: false };
  return { who: army ? `${cs.length} corps of ${army}` : `${cs.length} corps`, many: true };
}

function move(ids: number[], to: number, army = '', armyIds: number[] = []) {
  const s = game();
  const moved: { id: number; path: number[] }[] = [];
  let note = '';
  // (One voice after a press) the corps whose march is kept, said of together once they are all ordered
  const kept: Corps[] = [];
  let keptMonths = 0, setOff = false;
  // (Version 65) A friendly province next door that is full: the corps can change places with one that stands
  // there. It is asked once, and done when the same march is ordered again.
  const trySwap = (c: Corps): void => {
    let others: Corps[] = [];
    try { others = s.regions[c.reg]?.nb.includes(to) ? swapChoices(s, c, to) : []; } catch { others = []; }
    // (Release 2, the Pacific's islands.) An island that has no room for one more corps says so in its own words,
    // where nobody there can change places with the corps, in the UI director's words (rulings 173(b), 179(s); counted
    // in men since the design director's 14:28Z of 25 November 2026: islands.ts roomRefusal).
    if (!others.length && !moved.length && !note) { try { note = whyNoRoom(s, c, s.regions[to]) ?? ''; } catch { note = ''; } }
    // (A march order reads the march's sentence, as the page does; the swap's sentence is said only where a swap is
    // asked, game.ts whyNoSwap for the corps he picked: the UI director, 00:19Z, 27 November 2026, U3 and U4.)
    if (!others.length || moved.length) return;
    const other = others[0], from = c.reg, key = `${c.id}:${to}:${s.turn}`;
    if (swapAsked === key) {
      swapAsked = '';
      if (orderSwap(s, c, other)) {
        moved.push({ id: c.id, path: [to] }, { id: other.id, path: [from] });
        note = `${c.name} and ${other.name} have changed places.`;
      }
    } else {
      swapAsked = key;
      // (An island of the Pacific is full at its own room, and says that: "Hong Kong has room for one division, about
      // 15,000 men.", its corps named as the news names them, U8: islands.ts swapOffer. Other ground: as it was.)
      note = swapOffer(s, s.regions[to], c, other, s.regions[from]) ?? `${s.regions[to].name} is full. Order the march again and ${c.name} changes places with ${other.name}, which comes back to ${s.regions[from].name}.`;
    }
  };
  // (Rules 84.2.5) the fighting corps first: guns and engineers follow them onto enemy-held ground. (The code checker, 17
  // November) and those that can get there this month before those that cannot, so that a corps kept for a later
  // month never offers a swap, or takes a place, ahead of one that arrives.
  const order = inMarchOrder(s, corpsById(s, ids));
  const gets = (c: Corps): boolean => { const e = reach(s, c).get(to); return !!e && !e.attack && to !== c.reg; };
  const sent = [...order.filter(gets), ...order.filter((c) => !gets(c))];
  const from = new Set(sent.map((c) => c.reg));
  // (Release 2, tc.UI.GroupOrder) Where each stood as the order was given: corps from more than one province are several armies.
  const stoodAt = new Map(sent.map((c) => [c.id, c.reg] as const));
  for (const c of sent) {
    const m = reach(s, c);
    const end = m.get(to);
    if (to === c.reg || end?.attack) continue;
    if (!end) {
      // (Rules Version 82.) Friendly ground it cannot reach this month: a march that carries on. The corps sets off at
      // once with the moves it has; with none left it sets off as the next month opens, to the province next door
      // as to any other. (A province next door that is only full is another matter: there the two change places.)
      const full = c.ap > 0 && s.regions[c.reg].nb.includes(to);
      const plan = full ? null : planMarch(s, c, to);
      if (plan && plan.ok && !plan.now) {
        const done = orderMarch(s, c, to);
        if (done.moved > 0) moved.push({ id: c.id, path: plan.road.slice(0, done.moved) });
        if (done.kept) {
          kept.push(c);
          keptMonths = Math.max(keptMonths, done.months);
          if (done.moved > 0) setOff = true;
        }
        continue;
      }
      // (Release 2, tc.UI.GroupOrder) Several armies and one order: no change of places is offered, since "order the
      // march again" would be asked of a hand already put down. The corps is named below as one that stayed.
      if (from.size <= 1) trySwap(c);
      continue;
    }
    forgetMarch(s, [c.id]); // (a new order ends a standing march)
    const path: number[] = [];
    for (let at = to; at !== c.reg && at >= 0; at = m.get(at)!.prev) path.unshift(at);
    const n = orderMove(s, c, to);
    if (n > 0) moved.push({ id: c.id, path: path.slice(0, n) });
    else if (from.size <= 1) trySwap(c);
  }
  // (An island counted in men often takes some corps of a group and not others. Those that stayed next door for the
  // island's room are told the island's line for themselves, what they send being their own men; refused whole, the
  // group is told it once for all of them, the march's line: the UI director, 00:19Z, 27 November 2026, U3 and U6
  // (islands.ts stayBehind and roomRefusal, her section 3 of 15:02Z). Other ground: as it always was.)
  const isleTo = s.regions[to];
  if (isleTo && islandOf(s, isleTo)) {
    try {
      const stayed = sent.filter((c) => c.reg !== to && !moved.some((x) => x.id === c.id) && !kept.includes(c) && s.regions[c.reg].nb.includes(to) && whyNoRoom(s, c, isleTo) !== null);
      if (stayed.length && moved.length) {
        // (Named, the UI director, 00:19Z, 27 November 2026, U6: islands.ts stayBehind, the page's sentence too.)
        const line = stayBehind(s, isleTo, stayed);
        if (line) note = note ? `${note} ${line}` : line;
      } else if (stayed.length > 1 && !moved.length && note === whyNoRoom(s, stayed[0], isleTo)) note = refusedWhole(s, isleTo, stayed) ?? note;
    } catch { /* the march's own sentence stands */ }
  }
  if (kept.length) {
    // One sentence answers the press, of everyone whose march is kept. (a) It set off this month and goes on; (b) it
    // was laid for next month, nobody having stirred yet. A march that arrives says nothing: the piece moving is the answer.
    const armies = new Set(kept.map((c) => stoodAt.get(c.id))).size;
    // (Release 2, tc.UI.GroupOrder) Several armies sent by one order are said of together: "3 armies are on the march to ...".
    const { who, many } = armies > 1 ? { who: `${armies} armies`, many: true } : whoOf(kept, army, armyIds), place = s.regions[to].name;
    const said = setOff
      ? `${leading(who)} ${many ? 'are' : 'is'} on the march to ${place}: ${inMonths(keptMonths)} more, going on as each month opens. Any other order ends the march.`
      : `${leading(who)} will march to ${place} from next month, ${inMonths(keptMonths)}. Any other order ends the march.`;
    note = note ? `${said} ${note}` : said;
    // (The playtest, 22 December 2026: corps ordered to a province that already held all it has room for were told
    // "about 2 months more", and halted on the road.) Said with the order, while he can still make room.
    let full = false;
    try { full = kept.some((c) => !hasRoom(s, s.regions[to], c)); } catch { full = false; }
    if (full) note = `${note} ${placeName(place, true)} is full as things stand: the march will halt short of it unless a corps there moves on.`;
  }
  // (Rules 84.2.5; ruling 211(a).) His order has left only guns round a town he was besieging: the rules' line, as the infantry leave.
  for (const r of from) {
    const alone = r !== to && moved.length ? leftAloneAt(s, r) : '';
    if (alone) note = note ? `${note} ${alone}` : alone;
  }
  // (Release 2, tc.UI.GroupOrder) Of several armies sent by one order, the corps that stayed where they stood are
  // named, with the first one's reason: one order never leaves an army behind without a word.
  if (from.size > 1) {
    const gone = new Set(moved.map((m) => m.id)), marching = new Set(kept.map((c) => c.id));
    // Where every army that went arrives this month, nothing is kept and the kept march's sentence is not said: one
    // sentence says that they went, since several pieces move at once and not all of them in his sight.
    if (!kept.length && moved.length) {
      const went = new Set(moved.map((m) => stoodAt.get(m.id))).size;
      const said = `${went === 1 ? 'One army has' : `${went} armies have`} marched to ${placeName(s.regions[to].name)}.`;
      note = note ? `${said} ${note}` : said;
    }
    const stayed = sent.filter((c) => c.reg !== to && c.reg === stoodAt.get(c.id) && !gone.has(c.id) && !marching.has(c.id));
    if (stayed.length) {
      let why = '';
      try { const p = planMarch(s, stayed[0], to); why = p.ok ? '' : p.line; } catch { why = ''; }
      const left = `${stayed.length === 1 ? `${shortName(stayed[0].name)} has` : `${stayed.length} corps have`} stayed where ${stayed.length === 1 ? 'it' : 'they'} stood${why ? `: ${why}` : `: ${placeName(s.regions[to].name, true)} has no room for ${stayed.length === 1 ? 'it' : 'them'} this month.`}`;
      note = note ? `${note} ${left}` : left;
    }
  }
  // (The playtest, 22 December 2026: an order that moved nobody and said nothing.) Where nobody went and nothing else
  // was said, the rules' own refusal is the answer: "Guns cannot take ground alone. Send infantry or tanks in with them."
  if (!moved.length && !note) note = leadWhy(s, corpsById(s, ids), to);
  return { moved, note, view: view() };
}

/** The player's corps that could join an attack on a region: the ones picked that stand next to it. */
/** The corps of those picked that could attack a region at all. */
function wouldAttack(s: Game, ids: number[], to: number): Corps[] {
  const able = new Set(candidates(s, s.regions[to]).map((c) => c.id));
  return corpsById(s, ids).filter((c) => able.has(c.id));
}

/**
 * And those of them that the front has room for: only so many corps can attack a province from each side, the
 * strongest first, as the battle itself will take them. (Without this the card would promise better odds than
 * the battle delivers.)
 */
function attackers(s: Game, ids: number[], to: number): Corps[] {
  return limitAttackers(s, wouldAttack(s, ids, to), s.regions[to]);
}

/** A line for the Battle Ticket where the front is too narrow for everybody: how many go in, and who waits. */
function frontLine(s: Game, ids: number[], to: number): { label: string; value: string; effect: string } | null {
  const all = wouldAttack(s, ids, to), going = new Set(attackers(s, ids, to).map((c) => c.id));
  const left = all.filter((c) => !going.has(c.id));
  if (!left.length) return null;
  // (Version 61) Attacked from three sides or more, each side's roads carry one corps more; and against works a
  // few artillery corps go in over and above the roads. The line says so where it happened.
  const sent = attackers(s, ids, to);
  const sides = new Set(sent.map((c) => c.reg)).size;
  const wider = s.flags.open === 1 && sides >= DEFENCE.frontage.sides;
  const cap = frontage(s.regions[to]) + (wider ? DEFENCE.frontage.extra : 0);
  const gunsOver = s.flags.open === 1 && sent.some((c) => c.kind === 'art') && (!!s.regions[to].fort || s.regions[to].units.some((u) => !u.dead && u.dug && !!s.human && atWar(s, s.human, u.nat)));
  return {
    label: 'The front', value: `${going.size} of ${all.length} corps go in`,
    effect: `Only ${cap} corps can attack ${s.regions[to].terrain === 'plains' ? 'open country' : s.regions[to].terrain === 'mountain' ? 'mountains' : 'this ground'} from one side${wider ? ` (one more than usual, as the attack comes in from ${sides} sides)` : ''}, the strongest first.${gunsOver ? ` Against works up to ${DEFENCE.frontage.guns} artillery corps fire over their heads and take no room on the roads.` : ''} ${listOf(left.slice(0, 3).map((c) => c.name))}${left.length > 3 ? ` and ${left.length - 3} more` : ''} ${left.length === 1 ? 'waits' : 'wait'} behind.`,
  };
}

/** A chance as a whole percentage that never rounds a near thing up to a sure one, or a faint hope down to none. */
const oddsPct = (p: number): number => (p >= 0.9995 ? 100 : p <= 0.0005 ? 0 : Math.min(99, Math.max(1, Math.round(p * 100))));

type Look = NonNullable<ReturnType<typeof attackOutlook>>;
/**
 * (Version 63) A chance or a band of chances in words: one figure where the staff can give one, its best guess with
 * the limits where the band is too wide to plan on.
 */
const chanceWords = (look: Look): string => (look.exact || Math.round(look.chanceLo * 100) === Math.round(look.chanceHi * 100) ? `about ${oddsPct(look.chanceLo)}%`
  : look.wide ? `a best guess of ${oddsPct(look.guess)}%, anywhere from ${oddsPct(look.chanceLo)} to ${oddsPct(look.chanceHi)}%` : `${oddsPct(look.chanceLo)} to ${oddsPct(look.chanceHi)}%`);
/**
 * (The UI director, 17 November, on Version 84.3.) The chance of taking a place, said: at the ends of the scale in
 * words, never "about 100%" or "about 0%". The card's own odds line says it the same way (ChanceTo in the controller).
 */
// (Rules 84.3.1: the browser's endSaid, word for word.) `named` where the line has already named the staff.
const endWords = (words: string, named = false): string => (words === 'about 100%' ? (named ? 'they are sure of it' : 'your staff is sure of it')
  : words === 'about 0%' ? (named ? 'they give it no chance' : 'your staff gives it no chance') : '');
/**
 * (Release 2, the intelligence report.) The card's odds line where it turns on a report nobody has checked: both
 * chances, with the reported corps there and without them. '' on every other card, which says its odds as it always has.
 */
const oddsSaid = (look: Look | null, place: string): string => {
  if (!look || !turnsOnReport(look)) return '';
  const there = { lo: look.chanceLo, hi: look.chanceHi }, gone = { lo: look.unreported!.chanceLo, hi: look.unreported!.chanceHi };
  if (anyonesGuess(there) && anyonesGuess(gone)) return `Taking ${place} is anyone's guess, whether the report is true or false`;
  const to = bandWords(there);
  const first = to === 'no chance' ? `No chance of taking ${place}` : anyonesGuess(there) ? `Taking ${place} is anyone's guess` : `${to.charAt(0).toUpperCase()}${to.slice(1)} to take ${place}`;
  return `${first} if the report is true  \u00B7  ${bandWords(gone)} if it is false`;
};
const chanceTo = (look: Look, place: string): string => {
  const words = chanceWords(look);
  return endWords(words) || `${words} to take ${place}`;
};
/** Men to the nearest hundred, for a forecast that is not exact. */
const roughMen = (n: number): string => (n < 100 ? 'under 100' : (Math.round(n / 100) * 100).toLocaleString('en'));
/**
 * (Version 63) The bill before the order: what the fight is likely to cost each side in men, if it carries the
 * ground and if it is thrown back. The enemy's loss is a count where every defender is identified, and a share of
 * his men where the defence is partly a guess.
 */
function costLines(look: Look | null): string[] {
  if (!look?.cost) return [];
  const row = (c: Look['cost']['won'], head: string): string => {
    if (!c) return '';
    const theirs = c.theirs !== null ? `${roughMen(c.theirs)} men` : `${Math.max(1, Math.round(c.share * 100))}% of their men`;
    return `${head}: you lose about ${roughMen(c.ours)} men, they lose about ${theirs}.`;
  };
  return [row(look.cost.won, look.cost.lost ? 'If it carries' : 'It should carry'), row(look.cost.lost, look.cost.won ? 'If it is thrown back' : 'Thrown back, as it will be')].filter(Boolean);
}

/**
 * (Version 61) Everyone the roads will carry, where more stand in reach than were picked: what the attack could
 * be, said in a sentence, with the corps to pick to make it so.
 */
function massNote(s: Game, corps: Corps[], to: number, odds: number | null): { note: string; ids: number[] } | null {
  const target = s.regions[to];
  const cands = candidates(s, target);
  const everyone = jointForce(s, limitAttackers(s, jointForce(s, cands, target), target), target);
  const inSet = new Set(corps.map((c) => c.id));
  const extra = everyone.filter((c) => !inSet.has(c.id)).length;
  const massed = extra ? attackOutlook(s, everyone, target) : null;
  if (!massed || (odds !== null && massed.odds <= odds * 1.02)) return null;
  return {
    note: `${extra === 1 ? 'One more corps stands' : `${extra} more corps stand`} within reach. Send everyone the roads will carry, ${everyone.length} corps in all, and the odds ${odds !== null ? `go from ${odds.toFixed(2)} to ${massed.odds.toFixed(2)} to 1` : `are ${massed.odds.toFixed(2)} to 1`}: ${chanceTo(massed, target.name)}.`,
    ids: cands.map((c) => c.id),
  };
}

/** (Version 64) The last probe of a line this month: who went, what was found, what it cost. Said on the attack card afterwards. */
let lastProbe: { turn: number; region: number; name: string; found: string[]; wear: number; lost: number; was: string; now: string; none: string } | null = null;

/** (Release 2, the intelligence report) The corps only reported with the army the player would meet in a province, in the report's words; '' where there are none. */
function reportedAt(s: Game, to: number): string {
  if (!s.human) return '';
  const gh = ghostShare(s, to, hostileUnits(s, s.regions[to], s.human), s.human);
  return gh ? `${gh.corps} corps` : '';
}

/**
 * (Version 64) The row on the attack card that offers to soften the line first: a probe by one corps, or the
 * bombers on its fieldworks. Null where there is nothing to soften and nothing more to find.
 */
function softenRow(s: Game, corps: Corps[], to: number) {
  let v: ReturnType<typeof softenOptions> = null;
  try { v = softenOptions(s, corps, s.regions[to]); } catch { v = null; }
  const done = lastProbe && lastProbe.turn === s.turn && lastProbe.region === to ? lastProbe : null;
  // (Release 2, the intelligence report.) Corps only reported there are something to find: a probe is offered for them alone.
  const told = reportedAt(s, to);
  if (!v || (v.works <= 0 && v.probe.fresh <= 0 && !done && !told)) return null;
  const mo = (m: number): string => { const x = Math.round(m * 10) / 10; return x === 1 ? 'a month' : `${x} months`; };
  const num = (n: number): string => Math.round(n).toLocaleString('en');
  const gains = [v.probe.fresh ? `name the ${v.probe.fresh === 1 ? 'corps' : `${v.probe.fresh} corps`} the staff cannot see` : '', told ? `show whether the ${told} reported there ${told === '1 corps' ? 'is' : 'are'} real` : '', v.probe.wear > 0 ? `take ${mo(v.probe.wear)} off their fieldworks` : ''].filter(Boolean).join(' and ');
  // (Version 65) A corps too thin for a full probe does less: said, with what a full one takes.
  const pw = v.probe as typeof v.probe & { weight?: number; full?: number };
  const thin = pw.weight !== undefined && pw.weight < 0.995 ? ` It has the men for ${Math.max(1, Math.round(pw.weight * 100))}% of a full probe${pw.full ? `, which takes ${num(pw.full)} men` : ''}.` : '';
  // (Release 2, the intelligence report.) It wears the works, and the corps that goes, so what follows it can be a good deal better or worse than "if it is false" on the odds line.
  const who = told && !v.probe.why ? s.corps.find((c) => c.id === v!.probe.corps) : undefined;
  const now = who ? attackOutlook(s, corps, s.regions[to]) : null, later = who && now?.unreported ? chanceAfterProbe(s, corps, s.regions[to], who) : null;
  const then = later && !anyonesGuess(later) && Math.abs(later.lo + later.hi - now!.unreported!.chanceLo - now!.unreported!.chanceHi) / 2 >= LIES.card.apart
    ? ` If the report is false, your staff would then ${bandWords(later) === 'certain' ? 'be sure of it' : `give you ${bandWords(later)}`}.` : '';
  // (The playtest of 24 December 2026, finding 22: the Guards probed Singapore, had too few moves left to go in, and
  // the works were whole again the month after. Said on the offer: words only, the probe is as it was.)
  const trap = ` A corps that probes may not have the moves left to attack this month${v.probe.wear > 0 ? ', and the defenders dig their works back within a month' : ''}: probe with a corps you will not send in, in the month you attack.`;
  const probeText = v.probe.why ?? (gains ? `It would ${gains}, for about ${menWord(v.probe.men)} men and ${v.probe.ap} of its moves. It is not a battle: nothing changes hands.${trap}${thin}${then}` : 'There is nothing more a probe could find here.');
  return {
    head: v.works > 0 ? `The defenders stand in fieldworks of ${mo(v.works)}${v.works >= DEFENCE.entrench.months ? ', finished' : ''}.` : 'The defenders are not dug in.',
    done: done ? `${done.name} has probed this line: it found ${listOf(done.found)}${done.none ? `, and no sign of the ${done.none} reported there` : ''}${done.wear > 0 ? `, and their fieldworks are ${mo(done.wear)} the worse` : ''}. It cost ${num(done.lost)} men.${done.was && done.now && done.was !== done.now ? ` Before it the staff gave ${done.was} to take the place; now ${endWords(done.now, true) || `it reads ${done.now}`}.` : ''}` : '',
    probe: { label: `PROBE${v.probe.name ? ` WITH ${v.probe.name.toUpperCase()}` : ' THE LINE'}`, text: probeText, ok: !v.probe.why && !!gains, corps: v.probe.corps },
    bomb: v.bomb ? {
      label: 'BOMB THE LINE', ok: !v.bomb.why,
      // (the raid planner, on this line, with the groups the staff would send)
      open: v.bomb.why ? '' : `plan:line:${to}:${(() => { try { return weighRaid(s, 'line', to).picked.join('.'); } catch { return ''; } })()}`,
      text: v.bomb.why ?? `${v.bomb.groups === 1 ? 'One air group' : `${v.bomb.groups} air groups`} with ${num(v.bomb.bombers)} bombers can reach it, and should take about ${mo(v.bomb.wear)} off the fieldworks. ${v.bomb.verdict}. The planner shows what will meet them.`,
    } : null,
  };
}

/** (Release 2, stormwait.ts) The attack card's row WAIT FOR A STORM (storm-bread-pages.ts), or null. */
function waitRow(s: Game, corps: Corps[], picked: number[], to: number, look: Look | null) {
  try { return stormRow(s, corps, picked, to, look ? chanceWords(look) : '', chanceWords); } catch { return null; }
}

/**
 * (The UI director, 17 November, on the 3D replay of v8425 C.) The card always shows exactly what the player picked,
 * never the whole army. Where that pick cannot go (guns or engineers alone, ruling 211(a)), the attacking side shows
 * the corps picked and no men to take the ground, there is no forecast, `alone` is the rules' sentence for the foot,
 * and the row of everyone in reach stays as the way to mend the pick.
 */
function barredCard(s: Game, ids: number[], to: number, alone: string) {
  const target = s.regions[to];
  const picked = wouldAttack(s, ids, to);
  const mass = massNote(s, picked, to, null);
  const foes = s.human ? hostileUnits(s, target, s.human).filter((u) => !u.dead) : [];
  const named = (c: Corps) => {
    const kn = c.nat !== s.human && s.human && !allied(s, c.nat, s.human) ? knowledgeOf(s, c) : { level: 'exact' as const, age: 0 };
    return kn.level === 'none' ? { id: c.id, nat: c.nat, name: 'A corps not identified', kind: '', divs: 0, men: 0, gen: null }
      : kn.level === 'report' ? { id: c.id, nat: c.nat, name: `${corpsNamed(s, c.nat, c.name)} (a report ${kn.age} month${kn.age === 1 ? '' : 's'} old)`, kind: c.kind, divs: c.divs, men: 0, gen: null }
        : { id: c.id, nat: c.nat, name: corpsNamed(s, c.nat, c.name), kind: c.kind, divs: c.divs, men: men(c), gen: generalOf(s, c)?.name ?? null };
  };
  return {
    region: to, alone, exact: true, attack: 0, defence: 0, odds: 0, lo: 0, hi: 0, even: 1.2, note: '', lines: [], face: [], cost: [], opened: '',
    hasChance: false, chanceWords: '', tone: '', verdict: '', soften: null, wait: null, prize: cardPrize(s, to),
    allies: [...new Set(picked.filter((c) => c.nat !== s.human).map((c) => s.nations[c.nat]?.name ?? c.nat))],
    mass: mass?.note ?? '', massIds: mass?.ids ?? [], ids: picked.map((c) => c.id), pickedIds: [] as number[],
    attackers: picked.map((c) => ({ id: c.id, name: corpsNamed(s, c.nat, c.name), kind: c.kind, divs: c.divs, men: men(c), gen: generalOf(s, c)?.name ?? null })),
    defenders: foes.map(named),
  };
}

// (Speed, second round.) `glance` is the pointer's tip, which reads only the odds: it leaves out the row that offers to
// soften the line first, which asks after every air group that could fly at it and was nineteen parts in twenty of the
// time this took. The attack card never asks with `glance`, and gets the whole answer as before.
function preview(ids: number[], to: number, open = false, glance = false) {
  const s = game();
  // (Version 63) The card opens on the best attack to be had: everyone the roads will carry, where that beats the
  // corps picked. It says so, and gives back the corps that were picked so one button can return to them.
  let pickedIds: number[] = [];
  if (open) {
    const mine = wouldAttack(s, ids, to);
    const best = mine.length ? openingForce(s, mine, s.regions[to]) : null;
    if (best?.widened) { pickedIds = mine.map((c) => c.id); ids = best.corps.map((c) => c.id); }
  }
  // (Rules 84.2.5; ruling 211(a).) Guns open no attack alone: the rules' sentence, where no fighting corps goes in with
  // them. Where the order opens the card (or the pointer asks for the odds) that is all there is to say.
  const alone = leadWhy(s, wouldAttack(s, ids, to), to);
  if (alone && (open || glance)) return { region: to, refused: alone };
  // (Version 55) Enemy troops standing on the ground of a country the player is not at war with cannot be attacked
  // until war is declared on that country: the rules say why, and the game tells the player instead of the odds.
  const foeThere = !!s.human && s.regions[to].units.some((u) => !u.dead && atWar(s, s.human!, u.nat));
  const refused = foeThere ? whyNotAttack(s, s.regions[to]) : '';
  if (refused) return { region: to, refused };
  if (alone) return barredCard(s, ids, to, alone);
  const corps = attackers(s, ids, to);
  const a = previewAttack(s, corps, s.regions[to]);
  if (!a) return null;
  // Where the defenders are not all identified, the odds are a band and the ticket leaves out what is not known.
  const look = attackOutlook(s, corps, s.regions[to]);
  // (Version 55) The odds at which it is an even chance: 1.2 to 1 in the open, more for an assault on a town.
  const even = look?.even ?? 1.2;
  // (Version 58: an attack on a line that is dug in and fed needs better odds too, and the rules' own line says so:
  // it is not said twice. Since Version 61 that is the one "Dug in" line, which carries the works, the day's luck
  // and what the attack takes off them.)
  const saidAlready = [...(look?.lines ?? []), ...a.lines].some((l) => l.label === 'Prepared defence' || (l.label === 'Dug in' && /even chance/.test(l.effect ?? '')));
  let mass = massNote(s, corps, to, look?.odds ?? a.odds);
  // (Release 2, seat.ts) The army that holds his capital, which the staff leaves at home where its going would open the
  // city: said where the card says what it brought in, and on the offer to send everyone, which would take it out.
  // (23 December 2026: asked of the corps ON THE CARD, before the front thins them. Asked of those that go in, the
  // corps of the capital's army that he picked himself and that wait behind a narrow front counted as left at home by
  // the staff: "except your army in Moscow: it holds your capital", above a ticket that says its army goes.)
  let back: ReturnType<typeof seatHeldBack> = null;
  const onCard = glance ? [] : wouldAttack(s, ids, to);
  try { back = glance ? null : seatHeldBack(s, onCard, s.regions[to]); } catch { back = null; }
  const seat = s.human && s.nations[s.human].capital >= 0 ? s.regions[s.nations[s.human].capital].name : '';
  const seatSaid = (why: SeatOpen): string => why.beside !== undefined ? `an enemy army stands at ${s.regions[why.beside].name}, beside the city` : `an enemy army at ${s.regions[why.road!.from].name} is two marches from the city`;
  const seatWhy = back ? seatSaid(back.why) : '';
  // (..."the rest of" it, here and in the staff's sentence below, where some of that army is on the card by his own pick.)
  const part = !!s.human && onCard.some((c) => c.reg === s.nations[s.human!].capital);
  if (back && mass) mass = { ...mass, note: `${mass.note} That would take ${part ? 'the rest of your army' : 'your army'} out of ${seat}, your capital, while ${seatWhy}.` };
  // (Version 63) What was brought in over the pick, in a sentence.
  let opened = '';
  if (pickedIds.length && look) {
    const mine = corpsById(s, pickedIds), mineLook = mine.length ? attackOutlook(s, mine, s.regions[to]) : null;
    opened = `The staff has brought in every corps the roads will carry. ${corps.length === 1 ? 'One corps goes' : `${corps.length} corps go`} in at ${look.odds.toFixed(2)} to 1${mineLook ? `, where the ${mine.length === 1 ? 'corps' : `${mine.length} corps`} you picked ${mine.length === 1 ? 'reads' : 'read'} ${mineLook.odds.toFixed(2)} to 1` : ''}.`;
    if (back) opened = opened.replace('The staff has brought in every corps the roads will carry.', `The staff has brought in every corps the roads will carry, except ${part ? 'the rest of your army' : 'your army'} in ${seat}: it holds your capital, and ${seatWhy}.`);
  }
  const pct = {
    chancePct: oddsPct(look?.chance ?? 0), chancePctLo: oddsPct(look?.chanceLo ?? look?.chance ?? 0), chancePctHi: oddsPct(look?.chanceHi ?? look?.chance ?? 0), hasChance: !!look, mass: mass?.note ?? '', massIds: mass?.ids ?? [],
    // (Version 63) the chance in words, the likely cost in men either way, and the corps the card opened with
    // (Release 2, the intelligence report) ...and both chances, where they turn on a report nobody has checked
    chanceWords: look ? chanceWords(look) : '', oddsSaid: oddsSaid(look, s.regions[to].name), cost: costLines(look), ids, opened, pickedIds,
    tone: look ? verdictOf(look).tone : '', verdict: look ? verdictOf(look).word : '',
    // (Version 64) soften the line first: a probe by one corps, or the bombers on its fieldworks
    soften: glance ? null : softenRow(s, corps, to),
    // (Release 2, stormwait.ts) or wait for the month a storm grounds the enemy's aircraft
    wait: glance ? null : waitRow(s, corps, pickedIds.length ? pickedIds : ids, to, look),
    // (Version 84; rulings 149(d), 164(f) and 174) WHAT YOU FACE: a sign and a sentence for each thing the defence will
    // do to what he brings, four at most, and one more for what is not scouted. Empty in a history campaign.
    face: (look?.face ?? []).map((l) => ({ sign: l.sign, text: l.text, unknown: !!l.unknown })),
  };
  const evenLine = even > 1.21 && !saidAlready ? [{ label: 'An even chance', value: `${even.toFixed(1)} to 1`, effect: 'Luck runs wider in the streets of a town than in the open, and mostly against the attacker: it takes better odds here than in the field to make it an even chance.' }] : [];
  // (Release 2, seat.ts) His own order takes troops out of his capital while an enemy army is near the city (picked by
  // hand, or by the offer to send everyone): the ticket says what a win would do, since every corps that fights follows up.
  let ownSeat: SeatOpen | null = null, someStay = false;
  try {
    const going = s.human ? corps.filter((c) => c.reg === s.nations[s.human!].capital) : [];
    ownSeat = !glance && going.length ? seatLeftOpen(s, s.human!, going, s.regions[to]) : null;
    // (A part of it, where the rest stays: kept at home by the staff, not picked, or waiting behind a narrow front.)
    someStay = !!ownSeat && candidates(s, s.regions[to]).some((c) => c.reg === s.nations[s.human!].capital && !going.includes(c));
  } catch { ownSeat = null; }
  if (ownSeat) evenLine.push({ label: 'Your capital', value: someStay ? 'part of its army goes' : 'its army goes', effect: `If this attack wins, the troops you send from ${seat} follow up into ${s.regions[to].name}, while ${seatSaid(ownSeat)}.` });
  const allies = [...new Set(corps.filter((c) => c.nat !== s.human).map((c) => s.nations[c.nat]?.name ?? c.nat))];
  const named = (c: Corps) => {
    const kn = c.nat !== s.human && s.human && !allied(s, c.nat, s.human) ? knowledgeOf(s, c) : { level: 'exact' as const, age: 0 };
    return kn.level === 'none' ? { id: c.id, nat: c.nat, name: 'A corps not identified', kind: '', divs: 0, men: 0, gen: null }
      : kn.level === 'report' ? { id: c.id, nat: c.nat, name: `${corpsNamed(s, c.nat, c.name)} (a report ${kn.age} month${kn.age === 1 ? '' : 's'} old)`, kind: c.kind, divs: c.divs, men: 0, gen: null }
        : { id: c.id, nat: c.nat, name: corpsNamed(s, c.nat, c.name), kind: c.kind, divs: c.divs, men: men(c), gen: generalOf(s, c)?.name ?? null };
  };
  // (Release 2, foreseen.ts 'He has read your book', behind its switch: one failed attack short of a habit, his card
  // says so. His own battles only. Once it is a habit, the ticket's own 'Expected' line stands, where the defence is
  // seen; where it is only reckoned, this line says it.)
  const habit = foreseenLine(s, to, (look && !look.exact ? look.lines : look?.lines ?? a.lines).some((l) => l.label === 'Expected'));
  const habitLine = habit ? [habit] : [];
  if (look && !look.exact) {
    return {
      region: to, allies, prize: prizeLine(s, to), attack: look.odds, defence: 1, odds: look.odds, ...pct,
      exact: false, lo: look.lo, hi: look.hi, chance: look.chance, chanceLo: look.chanceLo, chanceHi: look.chanceHi, note: `${look.note}${look.wide && look.narrow ? ` ${look.narrow}` : ''}`, even,
      lines: briefTicket([...look.lines, ...(frontLine(s, ids, to) ? [frontLine(s, ids, to)!] : []), ...evenLine, ...habitLine], look.face),
      attackers: corps.map((c) => ({ id: c.id, name: corpsNamed(s, c.nat, c.name), kind: c.kind, divs: c.divs, men: men(c), gen: generalOf(s, c)?.name ?? null })),
      defenders: [...a.defenders.map(named), ...ghostDefenders(s, to, a.defenders)],
    };
  }
  const seenOdds = look?.odds ?? a.odds;
  return {
    ...pct,
    // (The intelligence report, release 2: a ghost reported with the defence is in the odds he is shown, and on the ticket.
    // Without one, the outlook's odds and lines are the assessment's own.)
    allies, exact: true, lo: seenOdds, hi: seenOdds, chance: look?.chance ?? 0, chanceLo: look?.chance ?? 0, chanceHi: look?.chance ?? 0, note: '', even,
    region: to,
    // What taking the place is worth, in a sentence, for the screen that asks whether to attack.
    prize: cardPrize(s, to),
    attack: a.A,
    defence: seenOdds !== a.odds && seenOdds > 0 ? a.A / seenOdds : a.D,
    odds: seenOdds,
    lines: briefTicket([...(look?.lines ?? a.lines), ...(frontLine(s, ids, to) ? [frontLine(s, ids, to)!] : []), ...evenLine, ...habitLine], look?.face),
    attackers: corps.map((c) => ({ id: c.id, name: corpsNamed(s, c.nat, c.name), kind: c.kind, divs: c.divs, men: men(c), gen: generalOf(s, c)?.name ?? null })),
    defenders: [...a.defenders.map((c) => ({ id: c.id, nat: c.nat, name: corpsNamed(s, c.nat, c.name), kind: c.kind, divs: c.divs, men: men(c), gen: generalOf(s, c)?.name ?? null })), ...ghostDefenders(s, to, a.defenders)],
  };
}

/**
 * (Rules 84.3; the UI director's words for b357, item 8.) The battle result as the card shows it: every corps on it
 * carries its country's word ("German XIX Corps" against "Polish Pomorze Corps"), as the rules' corpsNamed gives it.
 * A copy: the rules' own report is left as it is.
 */
function namedReport<R extends { attackers: { nat: string; name: string }[]; defenders: { nat: string; name: string }[] }>(s: Game, r: R | null | undefined): R | null {
  if (!r) return null;
  const named = <U extends { nat: string; name: string }>(u: U): U => ({ ...u, name: corpsNamed(s, u.nat, u.name) });
  return { ...r, attackers: r.attackers.map(named), defenders: r.defenders.map(named) };
}

/** What a battle came to, in a sentence. */
function battleNote(s: Game, r: BattleReport): string {
  // (Captured orders, release 2: where this battle took a general's orders, the result says so in one more sentence.
  // The 3D game shows a note only where no result card stands, after a landing or a march; a battle's own card is
  // built from the report, its price and who paid, so each of those calls gives the sentence again as `orders`.)
  const said = battleSaid(s, r), won = ordersWonLine(s, r);
  return won ? `${said} ${won}` : said;
}
function battleSaid(s: Game, r: BattleReport): string {
  if (r.yielded) return `The ${s.nations[r.defNat].adj} troops fell back from ${r.regionName} without a fight.`;
  const prisoners = r.prisoners > 0 ? `, ${r.prisoners.toLocaleString('en')} prisoners` : '';
  const x = r as BattleReport & { siege?: boolean; town?: boolean; relief?: boolean; sally?: boolean; gates?: boolean; prepared?: number };
  const town = townSiege(s, r.region)?.town ?? r.regionName;
  // (Version 54: the town is the key to its province. Winning the country round it does not take it.)
  // (Version 55: a town held only by its guard may open its gates to the army that has just won the field outside.)
  const came = x.gates ? `the army outside is beaten, and ${town} opens its gates without a fight`
    : x.town ? (r.taken ? `${town} is stormed and taken` : `the assault on ${town} is thrown back`)
    : x.sally ? (r.taken ? `the garrison of ${town} breaks the ring: the siege is raised` : `the garrison's sortie from ${town} is driven back in`)
      : x.relief ? (r.taken ? `the besiegers are driven off and ${town} is relieved` : `the relief of ${town} is held off`)
        : x.siege ? `the country is won, but ${town} holds: it is now besieged`
          // (Version 58: a line that was dug in and fed either held or was broken, and the note says which)
          : (x.prepared ?? 0) >= 0.5 ? (r.taken ? 'the prepared line is broken and the ground is taken' : 'the attack breaks on a prepared line')
            : r.taken ? 'the ground is taken' : 'the attack is held';
  // (Version 63) The price: men lost on each side, and the share of those sent in.
  return `${r.level} at ${r.regionName}: ${came}${prisoners}. ${priceLine(s, r)}${wornNote(s, r)}`;
}

/** (Version 63) What one side lost in a battle, in men and as a share of those engaged: the fight itself and whoever laid down his arms after it. */
function lostIn(us: BattleReport['attackers'], fought: number): { lost: number; pct: number } {
  const total = us.reduce((n, u) => n + u.men, 0);
  const lost = Math.max(fought, us.reduce((n, u) => n + u.lost, 0));
  return { lost, pct: total > 0 && lost > 0 ? Math.max(1, Math.round(100 * Math.min(1, lost / total))) : 0 };
}
/** (Version 63) The price of a battle in one sentence, to whichever side reads its report. */
function priceLine(s: Game, r: BattleReport): string {
  if (r.yielded) return '';
  const a = lostIn(r.attackers, r.attLost), d = lostIn(r.defenders, r.defLost);
  const num = (n: number): string => n.toLocaleString('en');
  // (a figure and its share are kept together where the line folds)
  const of = (x: { lost: number; pct: number }): string => `${num(x.lost)}${x.pct ? `\u00A0(${x.pct}%)` : ''}`;
  if (s.human && (r.attNat === s.human || r.attackers.some((u) => u.nat === s.human))) return `It cost you ${num(a.lost)} men${a.pct ? `, ${a.pct}% of those sent in,` : ''} against ${of(d)} of theirs.`;
  if (s.human && r.defenders.some((u) => u.nat === s.human)) return `It cost the attackers ${num(a.lost)} men${a.pct ? `, ${a.pct}% of those sent in,` : ''} against ${of(d)} of yours.`;
  return `The attackers lost ${of(a)} men, the defenders ${of(d)}.`;
}

/** (Version 61) An attack thrown back from dug-in troops still wears their works down: said to whichever side reads it. */
function wornNote(s: Game, r: BattleReport): string {
  const x = r as BattleReport & { worn?: number; works?: number };
  if (!x.worn) return '';
  const full = DEFENCE.entrench.months, left = x.works ?? 0;
  const took = x.worn >= 0.95 && x.worn < 1.05 ? 'a month' : `${x.worn} months`;
  const now = left < 0.05 ? 'nothing is left of them' : `they stand at ${left} of ${full} months`;
  const regrow = DEFENCE.wear.regrow;
  const pace = regrow <= 0 ? 'do no digging' : regrow >= 1 ? 'dig as usual' : regrow === 0.5 ? 'dig at half pace' : `get ${Math.round(regrow * 100)}% of their digging done`;
  return r.defNat === s.human
    ? ` The line held, but its works are worn: the attack took ${took} off them, and ${now}. Your troops there ${pace} this month. A quiet month builds the works up again.`
    : ` Thrown back, but not for nothing: the attack took ${took} off the defenders' works, and ${now}. The defenders ${pace} this month, so the next blow meets less. Guns in the attack wear works down faster.`;
}

/** (The design director, 17 November 2026: on a town no army holds, the ticket's forces line reads "against no army: the town guard of about 30,000", never "0 corps, 0 men". The rules' line is mended here until the rules word it so themselves.) */
const noArmy = <T extends { label: string; value: string }>(lines: T[]): T[] => lines.map((l) => (l.label === 'Forces' ? { ...l, value: l.value.replace('against 0 corps, 0 men: ', 'against no army: ') } : l));

/**
 * (Rules 84.1; rulings 175(c), 177 and 178.) What marching these corps onto enemy ground with no army in its field
 * will meet: the place falls with the move ('open', 'gates'), its town guard fights ('guard': the forecast of the
 * assault as the army arrives, and of the same assault made ready next month), corps hold the town ('garrison': a
 * siege begins), or the reports do not say ('unknown'). Null where the march is a plain move or a field battle.
 * For the card, never for every province the pointer crosses: the rules read the forecast off a copy of the campaign.
 */
/**
 * (The design director, 17 November 2026, on Brian's find of the same day: "if an enemy army is out of a city i
 * couldnt attack them".) An enemy army that is not next door: the march up and the attack are planned as one order,
 * and shown before anything is carried out. The rows are the provinces beside the enemy that the army in hand can
 * march to this month: the soonest first; among equals no river between it and the enemy, then the better ground to
 * stand on, then friendly ground before enemy ground. Each row says what is left on arrival, and its river and
 * ground in a word. A province whose town guard would fight for it has a card of its own and is no approach; nor is
 * one from which nothing in hand could go in. Where nothing beside the enemy can be reached this month, `none` says
 * so and names the nearest. The choice is never made silently: the game shows the first row and up to three more.
 */
// (Rules 84.5; the design director's ruling of 15:50 UTC and sheet 34.) The rules' reading of the approaches, read by
// name: the staff's pick first, each { region, left, river, ground }. Until it is bundled the bridge reckons them by
// the same rule and with the same mend: an approach is ground the army can stand on this month without a fight.
interface ApproachRule { region: number; left: number; river: boolean; ground: unknown }
const approachRule = rulesByName['approaches'] as ((g: Game, corps: Corps[], target: Region) => ApproachRule[]) | undefined;
type ArmySeen = { name: string; known: string; corpsCount: number; divs: number; men: number; line: string };
const armyAtRule = rulesByName['armyAt'] as ((g: Game, region: number, nat: string) => ArmySeen | null) | undefined;

function approach(ids: number[], to: number) {
  const s = game();
  const target = s.regions[to];
  type Row = { id: number; name: string; cost: number; left: number; attack: boolean; river: string; riverWords: string; down: boolean; ground: string; enemy: boolean; arrive: string; how: string; says: string; road: number[]; going: number[] };
  // (sheet 34) and the card's two sides: where the road starts, the hand in numbers, and the enemy as far as the fog shows
  const out = { ok: false, name: target?.name ?? '', rows: [] as Row[], none: '', from: '', ours: '', foe: '', foeName: '', foeLine: '' };
  const me = s.human;
  try {
    if (!target || !me || !humanUp(s) || onEve(s)) return out;
    if (!hostileUnits(s, target, me).length || whyNotAttack(s, target, me)) return out;
    const cs = corpsById(s, ids).filter((c) => canOrder(s, c) && !(c as { town?: unknown }).town);
    if (!cs.length || cs.some((c) => c.ap > 0 && s.regions[c.reg].nb.includes(to))) return out; // (next door already: the attack card is the order)
    const reaches = cs.map((c) => ({ c, m: reach(s, c) }));
    // One row: a province beside the enemy, the corps of the hand that reach it this month, and what is left on arrival.
    const rowFor = (j: number, ruled?: number): Row | null => {
      const r = s.regions[j];
      const going = reaches.filter(({ m }) => { const e = m.get(j); return !!e && !e.attack; });
      if (!going.length || going.every(({ c }) => blocked(s, c, target, j))) return null; // (nothing in hand could ever go in from there)
      const cost = Math.min(...going.map(({ m }) => m.get(j)!.cost));
      const lefts = going.map(({ c, m }) => ({ c, left: Math.max(0, c.ap - m.get(j)!.cost) }));
      const left = ruled ?? Math.max(0, ...lefts.map((x) => x.left));
      const attack = left > 0 && lefts.some(({ c, left: l }) => l > 0 && !blocked(s, c, target, j));
      const cross = riverBetween(s, j, to);
      const river = cross ? riverName(cross) : '';
      const down = !!cross && bridgeDown(s, cross);
      const arrive = attack ? `${left} move${left === 1 ? '' : 's'} left on arrival: you can attack this month`
        : left > 0 ? `${left} move${left === 1 ? '' : 's'} left on arrival, but the way in from there is barred to this army this month`
          : 'No move left on arrival: the attack waits for next month';
      // (its river in words, as sheet 34 has it; the ground goes by its key, and each game prints its own label for it)
      const riverWords = river ? `across the ${river.replace(/^the /i, '')}${down ? ', bridges down' : ''}` : 'no river to cross';
      const how = `${riverWords} \u00B7 ${r.terrain}`;
      // The road there, as the first corps that can go would march it.
      const first = going.slice().sort((a, b) => a.m.get(j)!.cost - b.m.get(j)!.cost)[0];
      const road: number[] = [];
      for (let at = j; at !== first.c.reg && at >= 0 && road.length < 32; at = first.m.get(at)?.prev ?? -1) road.unshift(at);
      // (The code checker, 17 November.) The corps of the hand that can reach it this month: they alone are sent by this row.
      return { id: j, name: r.name, cost, left, attack, river, riverWords, down, ground: r.terrain, enemy: false, arrive, how, says: '', road, going: going.map(({ c }) => c.id) };
    };
    let rows: Row[] = [];
    let ruled: ApproachRule[] | null = null;
    try { ruled = approachRule ? approachRule(s, cs, target) : null; } catch { ruled = null; }
    if (ruled) {
      // (Rules 84.5.) The rules' own approaches, in their order: the staff's pick first, and up to three more.
      rows = ruled.slice(0, 4).map((a) => rowFor(a.region, a.left)).filter((x): x is Row => x !== null);
    } else {
      for (const j of target.nb) {
        // (Sheet 34's mend, passed at 16:23 UTC.) Ground in enemy hands is never a row: marching there is an attack of its own.
        if (!allied(s, me, s.regions[j].ctrl)) continue;
        const row = rowFor(j);
        if (row) rows.push(row);
      }
      // The staff's pick: reached soonest; among equals no river between it and the enemy; then the better ground.
      rows.sort((a, b) => a.cost - b.cost || (a.river ? 1 : 0) - (b.river ? 1 : 0) || (TERRAIN_DEF[s.regions[b.id].terrain] ?? 1) - (TERRAIN_DEF[s.regions[a.id].terrain] ?? 1) || a.id - b.id);
      rows = rows.slice(0, 4);
    }
    if (rows.length) {
      // The card's two sides (sheet 34): the hand in numbers, and the enemy as far as the fog shows.
      const num = (n: number): string => Math.round(n).toLocaleString('en-US');
      const divs = (n: number): string => `${num(n)} division${Math.round(n) === 1 ? '' : 's'}`;
      out.from = s.regions[cs[0].reg]?.name ?? '';
      out.ours = `${cs.length} corps \u00B7 ${divs(cs.reduce((t, c) => t + c.divs, 0))} \u00B7 ${num(cs.reduce((t, c) => t + men(c), 0))} men`;
      const foe = hostileUnits(s, target, me)[0]?.nat ?? '';
      let seen: ArmySeen | null = null;
      try { seen = foe && armyAtRule ? armyAtRule(s, to, foe) : null; } catch { seen = null; }
      let siege: { by: string | null; town: string } | null = null;
      try { siege = townSiege(s, to); } catch { siege = null; }
      out.foe = foe;
      out.foeName = siege && siege.by === foe ? `Round ${siege.town}` : seen?.name ?? '';
      out.foeLine = !seen ? '' : seen.known === 'full' ? `${seen.corpsCount} corps \u00B7 ${divs(seen.divs)} \u00B7 ${num(seen.men)} men` : seen.line || `${seen.corpsCount} corps not identified`;
      return { ...out, ok: true, rows };
    }
    // Nothing beside the enemy can be reached this month: the fact first, then the cure (sheet 34), the nearest
    // ground of his side beside it by the kept march's own reckoning.
    let best: { name: string; months: number } | null = null;
    for (const j of target.nb) {
      if (!allied(s, me, s.regions[j].ctrl)) continue;
      for (const c of cs) {
        let q: ReturnType<typeof planMarch> | null = null;
        try { q = planMarch(s, c, j); } catch { q = null; }
        if (q && q.ok && !q.now && (!best || q.months < best.months)) best = { name: s.regions[j].name, months: q.months };
      }
    }
    out.none = best
      ? `No ground beside the army round ${target.name} can be reached this month. The nearest is ${best.name}, ${inMonths(best.months)}' march: right-click it to set off.`.replace("month' march", "month's march")
      : `No ground beside the army round ${target.name} can be reached this month.`;
    return out;
  } catch { return out; }
}

/**
 * (The design director, 17 November 2026: no press fights a battle whose odds have not been shown.) The garrison's
 * sortie against the army round its town, for the attack card: the same fields an attack's forecast has, the
 * garrison as the attackers and the besiegers as far as they are known. `refused` where the rules will not have a
 * sortie now (one a month from each town, nobody fit to go, no army round it); null where there is nothing to ask.
 */
function sallyLook(region: number) {
  const s = game();
  const r = s.regions[region];
  const me = s.human;
  if (!r || !me) return null;
  const why = whyNotSallyOut(s, region);
  if (why) return { region, refused: why };
  const corps = salliers(s, r, me);
  const a = corps.length ? previewSally(s, r, me) : null;
  const look = a ? sallyOutlook(s, region) : null;
  if (!a || !look) return null;
  let town = r.name;
  try { town = townSiege(s, region)?.town ?? r.name; } catch { town = r.name; }
  const v = verdictOf(look, 'sortie');
  const named = (c: Corps) => {
    const kn = c.nat !== me && !allied(s, c.nat, me) ? knowledgeOf(s, c) : { level: 'exact' as const, age: 0 };
    return kn.level === 'none' ? { id: c.id, nat: c.nat, name: 'A corps not identified', kind: '', divs: 0, men: 0, gen: null }
      : kn.level === 'report' ? { id: c.id, nat: c.nat, name: `${corpsNamed(s, c.nat, c.name)} (a report ${kn.age} month${kn.age === 1 ? '' : 's'} old)`, kind: c.kind, divs: c.divs, men: 0, gen: null }
        : { id: c.id, nat: c.nat, name: corpsNamed(s, c.nat, c.name), kind: c.kind, divs: c.divs, men: men(c), gen: generalOf(s, c)?.name ?? null };
  };
  const ids = corps.map((c) => c.id);
  return {
    region, sortie: true, town,
    chancePct: oddsPct(look.exact ? look.chance : look.guess), chancePctLo: oddsPct(look.chanceLo), chancePctHi: oddsPct(look.chanceHi), hasChance: true, mass: '', massIds: [] as number[],
    chanceWords: chanceWords(look), cost: costLines(look), ids, opened: '', pickedIds: [] as number[],
    tone: v.tone, verdict: v.word,
    face: (look.face ?? []).map((l) => ({ sign: l.sign, text: l.text, unknown: !!l.unknown })),
    allies: [] as string[], exact: look.exact, lo: look.lo, hi: look.hi, chance: look.chance, chanceLo: look.chanceLo, chanceHi: look.chanceHi,
    note: look.exact ? '' : `${look.note}${look.wide && look.narrow ? ` ${look.narrow}` : ''}`, even: look.even,
    prize: `Win, and the army round ${town} is driven off: the siege is raised. The garrison goes back inside either way.`,
    attack: look.exact ? a.A : look.odds, defence: look.exact ? a.D : 1, odds: look.exact ? a.odds : look.odds,
    lines: briefTicket(look.exact ? a.lines : look.lines, look.face),
    attackers: corps.map((c) => ({ id: c.id, name: corpsNamed(s, c.nat, c.name), kind: c.kind, divs: c.divs, men: men(c), gen: generalOf(s, c)?.name ?? null })),
    defenders: a.defenders.map(named),
  };
}

/** The sortie ordered from its card. The answer reads as an attack's does. */
function sally(region: number) {
  const s = game();
  const r = s.regions[region];
  const why = r ? whyNotSallyOut(s, region) : 'Pick a province.';
  const report = why ? null : orderSally(s, region);
  const paid = report?.paid && !report.yielded ? { text: report.paid.att, sign: report.paid.sign ?? '' } : null;
  return { report: namedReport(s, report), siege: false, fell: false, stands: '', marched: 0, note: report ? battleNote(s, report) : why ?? '', price: report ? priceLine(s, report) : '', orders: report ? ordersWonLine(s, report) : '', paid, moved: [] as { id: number; path: number[] }[], view: view() };
}

/**
 * (Rules 84.2.4.) Why the player's corps inside a province's town take no marching orders, in the rules' own sentence;
 * '' where he has none there. (The 1.5.3 patch, the playtest's find 18: where every one of them went in this month,
 * and so has no move once out, the rules' sentence says when they can march, not to take the field: garrisonLine.)
 * (The 1.5.3 review.) Given the corps in hand, the sentence is theirs, not the whole town's: one that went in this
 * month beside an older garrison is told when it can march, as its own card tells it.
 */
function garrisonWhy(region: number, ids?: number[]) {
  try {
    const s = game();
    const hand = insideOf(s, ids).filter((c) => c.reg === region && !c.dead);
    return { why: hand.length ? stayLine(s, hand) : whyNotOrderGarrison(s, region) ?? '' };
  } catch { return { why: '' }; }
}

/**
 * (The playtest of 24 December 2026, finding 11: THE ROAD TO X IS OPEN was followed with single divisions, which were
 * walked in behind and left without supplies.) What his reports show beside a place he may march into: the enemy
 * corps known in the enemy's provinces round it, and how many of those provinces are out of his sight. Words only.
 */
function besideSays(s: Game, to: number): string {
  const me = s.human;
  if (!me || !s.regions[to]) return '';
  const seen = sight(s), at: string[] = [];
  let n = 0, blind = 0;
  for (const j of s.regions[to].nb) {
    const r = s.regions[j];
    if (r.ctrl === me || allied(s, r.ctrl, me) || !atWar(s, me, r.ctrl)) continue;
    const k = knownHolders(s, j, seen);
    if (k === null) blind++;
    else if (k.length) { n += k.length; at.push(r.name); }
  }
  const known = n ? `Your reports show ${n} enemy corps beside it, at ${listNames(at)}.` : 'Your reports show no enemy corps beside it.';
  return blind ? `${known} ${blind === 1 ? 'One enemy province beside it is' : `${blind} enemy provinces beside it are`} out of your sight.` : known;
}

/**
 * The road back from a place he may march into: the ground of his side beside it, whether the march leaves the only
 * such ground empty, and whether supplies reach that ground today (the supply picture as it stands: what the month
 * brings is not foretold). Words only.
 */
function roadBackSays(s: Game, ids: number[], to: number): string {
  const me = s.human;
  if (!me || !s.regions[to]) return '';
  const back = s.regions[to].nb.map((j) => s.regions[j]).filter((r) => r.ctrl === me || allied(s, r.ctrl, me));
  if (!back.length) return 'No ground of your side lies beside it.';
  const empty = (r: Region): boolean => !s.corps.some((c) => !c.dead && c.reg === r.id && !ids.includes(c.id) && (c.nat === me || allied(s, c.nat, me)));
  const fed = back.filter((r) => !!s.supply[me]?.[r.id]);
  const road = back.length === 1 ? `The only road back from it runs through ${back[0].name}${empty(back[0]) ? ', which this march leaves empty' : ''}.` : `The road back from it runs through ${listNames(back.map((r) => r.name))}.`;
  const supply = fed.length === back.length ? 'Supplies reach that ground today.' : fed.length ? `Supplies reach ${listNames(fed.map((r) => r.name))} today.` : 'No supplies reach that ground today.';
  return `${road} ${supply}`;
}

/** What a march into a place should know first: what stands beside it by his reports, and the road back. Empty on any fault. */
function aheadSays(s: Game, ids: number[], to: number): string {
  try { return [besideSays(s, to), roadBackSays(s, ids, to)].filter(Boolean).join(' '); } catch { return ''; }
}

function takeOutlook(ids: number[], to: number) {
  const s = game();
  let m: ReturnType<typeof marchOutlook> = null;
  // (The playtest, 22 December 2026.) No card promises a march the rules refuse: guns alone take no ground.
  if (leadWhy(s, corpsById(s, ids), to)) return null;
  try { m = marchOutlook(s, corpsById(s, ids), to); } catch { m = null; }
  if (!m) return null;
  const shape = (look: Look | null) => (!look ? null : {
    odds: look.odds, lo: look.lo, hi: look.hi, exact: look.exact, even: look.even,
    chance: look.exact ? look.chance : look.guess, chancePct: oddsPct(look.exact ? look.chance : look.guess), chancePctLo: oddsPct(look.chanceLo), chancePctHi: oddsPct(look.chanceHi),
    chanceWords: chanceWords(look), cost: costLines(look), note: look.exact ? '' : `${look.note}${look.wide && look.narrow ? ` ${look.narrow}` : ''}`,
    lines: noArmy(briefTicket(look.lines, look.face)),
    face: (look.face ?? []).map((l) => ({ sign: l.sign, text: l.text, unknown: !!l.unknown })),
  });
  const going = corpsById(s, m.going);
  const now = shape(m.outlook), prepared = shape(m.prepared);
  // (Rules 84.1: the verdict, the order the card lights and the sentence under each order are the rules' own.)
  const favours = m.favours ?? 'siege';
  const r = s.regions[to];
  const size = m.sizeWord.toLowerCase();
  const divisions = `${m.guard.toFixed(1)} division${m.guard === 1 ? '' : 's'}`;
  // (the UI director's HUD read, 22 November: the figure after "about" is rounded, as the rules' own lines round it)
  const guardMen = `about ${menWord(m.guardMen)} men`;
  // The walls, as the ticket states them: the first line of WHAT YOU FACE on the card.
  const wall = m.outlook?.lines.find((l) => l.label === 'The town');
  const walls = wall?.effect ? [{ sign: 'defence', text: `The walls of a ${size}: ${wall.effect.charAt(0).toLowerCase()}${wall.effect.slice(1)}.`, unknown: false }] : [];
  return {
    region: to, forecast: !!now, meets: m.meets, town: m.town, sizeWord: m.sizeWord, guard: m.guard, guardMen: m.guardMen, line: m.line, going: m.going, favours,
    // (the slip's lines, and the card's)
    forces: m.guard > 0 && (m.meets === 'guard' || m.meets === 'gates') ? `Town guard only: ${divisions}, ${guardMen}` : m.meets === 'open' ? `No troops here, and a ${size} has no guard` : '',
    order: m.meets === 'open' || m.meets === 'gates' ? 'March in and take it' : m.meets === 'guard' ? `March on the ${size}` : m.meets === 'garrison' ? 'March in and lay siege' : 'March up to it',
    guardName: `Town guard of ${m.town}`, guardLine: `${divisions} · ${guardMen}`, guardWho: 'Depot troops, police and militia · no army inside',
    nowLabel: 'SEND THEM IN  \u00B7  A HASTY ASSAULT AS YOU ARRIVE', laterLabel: 'LAY SIEGE FIRST  \u00B7  THE ASSAULT A MONTH LATER, MADE READY', waitSays: '',
    nowVerdict: m.outlook ? verdictOf(m.outlook, 'storm').word : '',
    nowSays: m.outlook ? `${verdictOf(m.outlook, 'storm').word}. ${m.ifStorm}` : '',
    laterVerdict: m.prepared ? verdictOf(m.prepared, 'storm').word : '',
    laterSays: m.prepared ? `${verdictOf(m.prepared, 'storm').word}. ${m.ifSiege}` : '',
    // (The playtest of 24 December 2026, finding 11: beside what the place is worth, what stands beside it by his
    // reports, and the road back with whether supplies reach it today. Words only.)
    holder: r.ctrl, holderName: s.nations[r.ctrl]?.name ?? r.ctrl, prize: [cardPrize(s, to), aheadSays(s, m.going, to)].filter(Boolean).join(' '), allies: [] as string[],
    attackers: going.map((c) => ({ id: c.id, name: corpsNamed(s, c.nat, c.name), kind: c.kind, divs: c.divs, men: men(c), gen: generalOf(s, c)?.name ?? null })),
    defenders: [] as never[],
    // (where the guard will fight: the assault as the army arrives, in the fields an attack's forecast is read from)
    ...(now ? {
      attack: now.odds, defence: 1, odds: now.odds, exact: now.exact, lo: now.lo, hi: now.hi, even: now.even, note: now.note,
      hasChance: true, chancePct: now.chancePct, chancePctLo: now.chancePctLo, chancePctHi: now.chancePctHi, chanceWords: now.chanceWords,
      cost: now.cost, lines: now.lines, face: [...walls, ...now.face], ids: m.going, opened: '', pickedIds: [] as number[], mass: '', massIds: [] as number[],
    } : {}),
    prepared: prepared ? { odds: prepared.odds, exact: prepared.exact, lo: prepared.lo, hi: prepared.hi, chancePct: prepared.chancePct, chanceWords: prepared.chanceWords } : null,
  };
}

/**
 * (Rules 84.1.) The order to take a place: the corps march in, and where only the town's guard holds out they go at
 * the town as they arrive (`assault` false: they only close round it, and the assault can go in next month made
 * ready). The answer reads as an attack's does, with whether the place fell and what still holds the town.
 */
function take(ids: number[], to: number, assault = true) {
  const s = game();
  const cs = corpsById(s, ids);
  // The roads, read before anybody moves.
  const roads = new Map<number, number[]>();
  for (const c of cs) {
    const m = reach(s, c), end = m.get(to), path: number[] = [];
    if (end && !end.attack) for (let at = to; at !== c.reg && at >= 0; at = m.get(at)?.prev ?? -1) path.unshift(at);
    roads.set(c.id, path);
  }
  const before = new Map(cs.map((c) => [c.id, c.reg]));
  const res = orderTake(s, cs, to, assault);
  const moved = cs.filter((c) => !c.dead && c.reg !== before.get(c.id)).map((c) => {
    const road = roads.get(c.id) ?? [], at = road.indexOf(c.reg);
    return { id: c.id, path: at >= 0 ? road.slice(0, at + 1) : [c.reg] };
  });
  forgetMarch(s, moved.map((m) => m.id)); // (an order carried out ends a standing march; one refused leaves it standing)
  const report = res.report;
  const r = s.regions[to];
  const town = townSiege(s, to)?.town ?? r.name;
  const note = report ? battleNote(s, report)
    : !res.moved ? leadWhy(s, cs, to) // (the playtest, 22 December 2026: nobody marched, and the rules' refusal says why)
      : res.fell ? `${r.name} is yours: your army has marched in.`
        : res.stands === 'garrison' ? `Your army has closed round ${town}: the siege begins.`
          : res.stands === 'guard' ? `Your army stands round ${town}, and its town guard holds out. The assault can go in next month made ready.`
            : '';
  const paid = report?.paid && !report.yielded ? { text: report.paid.att, sign: report.paid.sign ?? '' } : null;
  return { report: namedReport(s, report), siege: false, fell: res.fell, stands: res.stands ?? '', marched: res.moved, note, price: report ? priceLine(s, report) : '', orders: report ? ordersWonLine(s, report) : '', paid, moved, view: view() };
}

/**
 * (Rules 84.1; ruling 182; the UI director's sheet 21.) The assault on a town the player's army already stands
 * round, for its card: no storm is fought without it. One forecast, in an attack's own fields; what waiting brings,
 * in the rules' own sentence where they have one; and which button the verdict lights. `refused` where the rules
 * will not have a storm this month (one assault a town a month); null where there is nothing to storm.
 */
function stormLook(region: number) {
  const s = game();
  const r = s.regions[region];
  if (!r || !s.human) return null;
  let v: ReturnType<typeof townSiege> = null;
  try { v = townSiege(s, region); } catch { v = null; }
  if (!v || !v.by || !allied(s, s.human, v.by) || !atWar(s, s.human, r.ctrl)) return null;
  const why = whyNotStormTown(s, region);
  if (why) return { region, refused: why };
  // (the rules' own choice: the storm now, hasty or made ready; the same storm a month later where it is hasty; the
  // order the verdict lights; and the sentence under each order)
  const choice = stormChoice(s, region);
  if (!choice) return null;
  const look = choice.outlook;
  const going = stormCandidates(s, region);
  const verdict = verdictOf(look, 'storm').word;
  const size = v.sizeWord.toLowerCase();
  // (The UI director, 18 November 2026: "0.0 divisions" reads as none. A guard under a division is "part of a division", as the province's card says.)
  const divisions = v.guard < 0.95 ? 'part of a division' : `${v.guard.toFixed(1)} division${v.guard.toFixed(1) === '1.0' ? '' : 's'}`;
  const menOfGuard = v.guard > 0 ? Math.round(guardMen(s, r)) : 0;
  const guardOnly = v.inside === 0;
  const wall = look.lines.find((l) => l.label === 'The town');
  const walls = wall?.effect ? [{ sign: 'defence', text: `The walls of a ${size}: ${wall.effect.charAt(0).toLowerCase()}${wall.effect.slice(1)}.`, unknown: false }] : [];
  const forces = look.lines.find((l) => l.label === 'Forces');
  const against = forces?.value && / against /.test(forces.value) ? forces.value.split(' against ')[1] : '';
  return {
    region, forecast: true, meets: guardOnly ? 'guard' : 'garrison', town: v.town, sizeWord: v.sizeWord, guard: v.guard, guardMen: menOfGuard, line: '', going: going.map((c) => c.id),
    favours: choice.favours, forces: '', order: '',
    guardName: guardOnly ? `Town guard of ${v.town}` : `Garrison of ${v.town}`,
    guardLine: guardOnly ? `${divisions} \u00B7 about ${menWord(menOfGuard)} men` : `${v.inside < 0 ? 'strength not known' : `${v.inside} corps inside`}${v.guard > 0 ? ` \u00B7 and its town guard, ${divisions}` : ''}`,
    guardWho: guardOnly ? 'Depot troops, police and militia \u00B7 no army inside' : against ? `${against.charAt(0).toUpperCase()}${against.slice(1)}` : '',
    nowLabel: choice.hasty ? 'SEND THEM IN  \u00B7  A HASTY ASSAULT' : 'SEND THEM IN  \u00B7  THE ASSAULT, MADE READY',
    laterLabel: choice.prepared ? 'KEEP UP THE SIEGE  \u00B7  THE ASSAULT A MONTH LATER, MADE READY' : choice.ifWait ? 'KEEP UP THE SIEGE  \u00B7  WHAT WAITING BRINGS' : '',
    waitSays: choice.prepared ? '' : choice.ifWait,
    nowVerdict: verdict, nowSays: `${verdict}. ${choice.ifStorm}`,
    laterVerdict: choice.prepared ? verdictOf(choice.prepared, 'storm').word : '', laterSays: choice.prepared ? `${verdictOf(choice.prepared, 'storm').word}.` : '',
    holder: r.ctrl, holderName: s.nations[r.ctrl]?.name ?? r.ctrl, prize: prizeLine(s, region), allies: [] as string[],
    attackers: going.map((c) => ({ id: c.id, name: corpsNamed(s, c.nat, c.name), kind: c.kind, divs: c.divs, men: men(c), gen: generalOf(s, c)?.name ?? null })),
    defenders: [] as never[],
    attack: look.odds, defence: 1, odds: look.odds, exact: look.exact, lo: look.lo, hi: look.hi, even: look.even, note: look.exact ? '' : `${look.note}${look.wide && look.narrow ? ` ${look.narrow}` : ''}`,
    hasChance: true, chancePct: oddsPct(look.exact ? look.chance : look.guess), chancePctLo: oddsPct(look.chanceLo), chancePctHi: oddsPct(look.chanceHi), chanceWords: chanceWords(look),
    cost: costLines(look), lines: noArmy(briefTicket(look.lines, look.face)), face: [...walls, ...(look.face ?? []).map((l) => ({ sign: l.sign, text: l.text, unknown: !!l.unknown }))],
    ids: going.map((c) => c.id), opened: '', pickedIds: [] as number[], mass: '', massIds: [] as number[],
    prepared: choice.prepared ? { odds: choice.prepared.odds, exact: choice.prepared.exact, lo: choice.prepared.lo, hi: choice.prepared.hi, chancePct: oddsPct(choice.prepared.exact ? choice.prepared.chance : choice.prepared.guess), chanceWords: chanceWords(choice.prepared) } : null,
  };
}

/** (Rules 84.1; ruling 182.) The storm ordered from its card: every corps of the player's round the town goes in. The answer reads as an attack's does. */
function storm(region: number) {
  const s = game();
  const r = s.regions[region];
  const why = r ? whyNotStormTown(s, region) : 'Pick a province.';
  const report = why ? null : orderStorm(s, region);
  const fell = !!report && !!s.human && !!r && allied(s, s.human, r.ctrl);
  let inside = 0;
  try { inside = townSiege(s, region)?.inside ?? 0; } catch { inside = 0; }
  const paid = report?.paid && !report.yielded ? { text: report.paid.att, sign: report.paid.sign ?? '' } : null;
  return { report: namedReport(s, report), siege: false, fell, stands: fell || !report ? '' : inside > 0 ? 'garrison' : 'guard', marched: 0, note: report ? battleNote(s, report) : why ?? '', price: report ? priceLine(s, report) : '', orders: report ? ordersWonLine(s, report) : '', paid, moved: [] as { id: number; path: number[] }[], view: view() };
}

/** (Rules 84.1; ruling 176(e).) The gate's question for its holder: what the order does and whose trade it costs, as rows, before he gives it. */
function gateAsk(gate: number) {
  const s = game();
  const why = whyNotGate(s, gate);
  const q = why ? null : gateQuestion(s, gate);
  if (!q) return { ok: false, why: why ?? '' };
  // (the loss is in the rules' money: shown as every other sum is, by the budget's scale. Rules 84.2: his own row
  // stands first, always; the last row of the tally is the others' alone, and it is the others' rows added up.)
  const fig = (n: number): string => `${shown(n).toLocaleString('en-US')} a month`;
  const others = q.rows.filter((r) => !r.own);
  return {
    ok: true, why: '', order: q.order, label: q.label, question: q.question, lead: q.lead, heading: q.heading, holder: q.gate.holder, name: q.gate.name,
    rows: q.rows.map((r) => ({ nat: r.nat, name: r.own ? 'You' : r.name, what: r.what, loss: shown(r.loss) > 0 ? `\u2212${fig(r.loss)}` : '' })),
    total: others.length > 1 ? `${q.sumLabel}: \u2212${others.reduce((n, r) => n + shown(r.loss), 0).toLocaleString('en-US')} a month` : '',
    none: others.length ? '' : q.none,
    // (ruling 177(a)) who resents it, a row each, and what that comes to
    resentHeading: q.resent.length ? q.resentHeading : '', resentNote: q.resentNote, resent: q.resent.map((r) => `${r.name}: ${r.line}`),
    yes: q.yes, no: q.no,
  };
}

/** (Rules 84.2.) The warning before the last corps leaves a gate's province: "If they go, the Panama Canal is left to its town guard: about 4,800 men, and no army." Empty otherwise. */
function gateLeftOf(ids: number[]) {
  const s = game();
  let line = '';
  try { line = gateLeft(s, corpsById(s, ids))?.ifLine ?? ''; } catch { line = ''; }
  return { line };
}

/** (Rules 84.1.) The holder's order: shuts his gate to all ships but his own and his allies', or opens it again. */
function gateOrder(gate: number, shut: boolean) {
  const s = game();
  const why = whyNotGate(s, gate);
  const ok = !why && orderGate(s, gate, shut);
  let note = why ?? '';
  try { if (ok) note = gateViews(s, s.human ?? null)[gate]?.line ?? ''; } catch { /* (the order stands without its line) */ }
  return { ok, note, view: view() };
}

/**
 * The player's attack. Fought out on the field (battle-bridge.ts battleEnd), 'fought' is the field's R in place of the
 * dice and 'field' what the field cost each corps and side (ruling 226(6)); without them the dice roll as always.
 */
function attack(ids: number[], to: number, fought?: number, field?: FieldBill) {
  const s = game();
  const before = new Map(s.corps.map((c) => [c.id, c.reg]));
  const sent = attackers(s, ids, to);
  const report = orderAttack(s, sent, s.regions[to], fought, field);
  if (report) forgetMarch(s, sent.map((c) => c.id)); // (an order carried out ends a standing march; one refused leaves it standing)
  // Corps that followed up into the ground they won, for the game to march across.
  const moved = report
    ? s.corps.filter((c) => !c.dead && (c.nat === s.human || (!!s.human && c.joint === s.human)) && c.reg === to && before.get(c.id) !== to).map((c) => ({ id: c.id, path: [to] }))
    : [];
  // (where the town still holds, the province has not changed hands: the screen shows no capture)
  const siege = !!(report as (BattleReport & { siege?: boolean }) | null)?.siege;
  // (Version 63) The price in a sentence, for the result card; the report's own ticket reads in the past tense.
  // (Version 84) Who paid and to what, under the price: one sentence or two, as the attacker reads it.
  const paid = report?.paid && !report.yielded ? { text: report.paid.att, sign: report.paid.sign ?? '' } : null;
  // (The Japan playtest's finding 9: a refused attack says why, in the rules' words.)
  const note = report ? battleNote(s, report) : (whyNotAttackWith(s, corpsById(s, ids), s.regions[to]) ?? 'The attack cannot be made.');
  return { report: namedReport(s, report && siege ? { ...report, taken: false } : report), siege, note, price: report ? priceLine(s, report) : '', orders: report ? ordersWonLine(s, report) : '', paid, moved, view: view() };
}

// ---- The month on one card ---------------------------------------------------------------------------
// (Brian, 16 November 2026: "i dont love the turn update UI telling you what happend. its very plain and hard to
// read". The design director's rulings 64, 65, 84 and 95 set what is on the card, in what order and by what weight;
// the art director's brief sets its look.) The card is the rules' own (src/campaign/monthcard.ts, Version 82): the
// same card, in the same order, as the browser's. The bridge keeps the mark the rules ask an interface to keep (as
// the player's month opens, and what he has on order as he ends it) and hands the card to the screen in the shape
// the screen reads. Display only.

interface CardFigure { value: string; label: string }
interface MonthCard {
  /** (Rules 84.3.3; ruling 123(b).) The card that opens a campaign: headed by the moment, "As September 1939 opens". */
  opening?: boolean;
  date: string;
  bands: { kind: string; flags: string[]; text: string; tip: string; week: number; when: string; region: number; title: string; sub: string; note: string; good: boolean; spent: boolean; alarm: boolean }[];
  score: { label: string; sign: string; figure: string; sub: string; tone: number }[];
  lead: null | { tag: string; stamp: string; tone: number; headline: string; a: string; aName: string; b: string; bName: string; picture: string; line: string; figures: CardFigure[]; region: number; report: number };
  rows: { picture: string; sign: string; place: string; tag: string; tone: number; a: string; b: string; join: string; joinName: string; text: string; figures: CardFigure[]; region: number; sea: number }[];
  none: string; foot: string; count: string;
  home: { sign: string; count: string; text: string; where: string; grey: boolean; tip: string }[];
  staff: { text: string; tip: string; desk: string; act: string }[];
  elsewhere: { nat: string; text: string; tip: string }[];
  /** What is said at the card's foot of the news that found no line: "3 more lines of news are in the Newsreel." */
  rest: string;
  /**
   * (Release 2, the whole world; the design director's ruling B8 of 25 November 2026.) The formations offered out of
   * the player's own corps, the month's one list: how many stand open, and each in plain words (Rules/offers-look.ts,
   * the same as TC.offers()). He takes all, takes some or declines with TC.offerTake and TC.offerDecline. A list of
   * none on the older maps, where no offer is ever made. The end of a loan is a row of the same list (`loan`): a
   * regiment lent to a campaign, which its division awaits, goes home only if he lets it go.
   */
  offers: OffersLook;
  /**
   * (Release 2, the whole world; the UI director's marks of 25 November 2026, section 1.) The card's one row for the
   * offers, first under the red bands: its text ("10 formations offered: they wait for your answer."), whether it is
   * amber (only when an offer is in its last month), and the act a press makes ('open:offers', which opens the offers
   * page). All empty ('', false, '') when nothing is offered, and always on the older maps.
   */
  offersRow: { text: string; amber: boolean; act: string };
}

/** The mark kept as the player's month opened: what the card that closes it is counted from. */
let monthBook: MonthMark | null = null;
/** The last month's card, kept so that the report can be opened again. */
let lastCard: MonthCard | null = null;
/**
 * (Release 2; the campaign playtest of 22 December 2026, find A: "185 TOWNS CAN BUILD", "A TRADING HOUSE STANDS IDLE" and
 * "N TOWNS IN RUINS" stood in the chief's list nearly every month of whole wars, so a row that mattered looked the same
 * as one that never left.) For each standing job of the list (todoRows' `cls`), how many months running it stood there
 * as the player's month opened without his doing it; and under `<cls>:at`, for a job with a number, the number it had
 * when it was folded. The table's, not the rules': kept as the month's mark is, written into a save only while it is
 * made and taken out as it is loaded, so the war itself never carries it.
 * (The playtest's six whole wars on the first build of this, 22 December 2026: it was counted as the month ended, when
 * a player who spends his money has no town he can pay for, so "N TOWNS CAN BUILD" stood 76 months of 77 for America
 * and never folded; and the damaged towns were a new job whenever their number moved, which in a war is every month,
 * so "N TOWNS DAMAGED" stood 54 months of 55 for Germany.)
 */
let todoStood: Record<string, number> = {};
/** A standing job shown fresh for this many months running and left each time is folded to the foot of the list. */
const TODO_STALE = 3;
/** A folded job with a number is news again once the number has grown by this share since it was folded; never when it falls. */
const TODO_GROWN = 0.25;

function openMonthBook(s: Game): void {
  // (the rules' own mark: in a campaign's first month it reaches back to the war's opening, so that the declaration
  // that began it is on the first card)
  monthBook = s.human && s.nations[s.human] ? markOfRules(s) : null;
}

const cardNum = (n: number): string => Math.round(n).toLocaleString('en-US');

/** A mark for a month whose opening was not seen (a game picked up from its file): everything of that month counts, and nothing of who held what before. */
function markBackTo(s: Game, month0: number): MonthMark {
  const before = <T extends { turn: number }>(list: T[]): number => { const i = list.findIndex((x) => x.turn >= month0); return i < 0 ? list.length : i; };
  return { ...monthMark(s), turn: month0, h: before(s.headlines), r: before(s.reports), s: before(s.seaReports), a: before(s.airReports), shore: before(s.shoreReports ?? []), orders: [] };
}

/** The rules' card in the shape the screen reads. */
function shownCard(s: Game, c: RuleCard): MonthCard {
  const tone = (x: CardTone): number => (x === 'good' ? 1 : x === 'bad' ? -1 : x === 'warn' ? 2 : 0);
  const figures = (fs: RuleFigure[]): CardFigure[] => fs.map((f) => ({ value: f.n, label: f.label }));
  const name = (nat: string | null): string => (nat ? s.nations[nat]?.name ?? nat : '');
  const boxSign: Record<string, string> = { provinces: 'flag', battles: '', men: 'inf', sea: 'hull', air: 'ftr', treasury: '' };
  const lead = c.lead;
  // (The art director's brief, "What the browser build taught".) Each foot box holds three lines beside a lead story
  // and five on a quieter card; what is over is counted, not lost. At home: what is ready first, then research,
  // then what next month brings, then the other news of home. Deliveries that find no line are counted in one;
  // news that finds none is in the Newsreel.
  const lines = lead ? 3 : 5;
  type HomeLine = { sign: string; count: string; text: string; where: string; grey: boolean; tip: string; ready: number; next: number; waits?: boolean };
  const homeAll: HomeLine[] = [
    // (Release 2, the telling, arrivalwaits.ts: the UI director's section 2.) A dated arrival of his that waits only for
    // another arrival to form has no corps to carry its line: the month card carries it, muted, every month it waits.
    // First among the home lines (the 3D's card has no men's line), never cut and never counted: it is not news of the
    // Newsreel. Her section 8 point 4, 02:10Z, 26 November 2026; the browser's card, ui/monthview.ts, by the same rule.
    ...(c.waits ?? []).map((text) => ({ sign: '', count: '', text, where: '', grey: true, tip: text, ready: 0, next: 0, waits: true })),
    // (A work or a town building is not counted, ruling 133(g): 'Anti-aircraft guns ready', 'Market hall finished', with
    // no number before it. The 3D card draws whatever count it is sent.)
    ...c.home.filter((x) => !x.next).map((x) => ({ sign: x.sign, count: x.bare ? '' : String(x.count), text: x.text, where: x.place, grey: false, tip: '', ready: x.count, next: 0 })),
    // (The playtest, 22 December 2026: the month's news never named an aircraft, so the Lancaster a research had just
    // brought showed only in an air battle. The row names the machine, and its tip is the research page's sentence.)
    ...c.research.map((text) => ({ sign: 'star', count: '', ...researchRow(s, text), where: '', grey: false, ready: 0, next: 0 })),
    ...c.home.filter((x) => x.next).map((x) => ({ sign: x.sign, count: String(x.count), text: x.text, where: x.place, grey: true, tip: '', ready: 0, next: x.count })),
    ...c.also.map((text, i) => ({ sign: '', count: '', text, where: '', grey: false, tip: c.alsoFull[i] ?? text, ready: 0, next: 0 })),
  ];
  // (The box takes every waits line, and the line that counts what is over after them: `homeRoom` is `lines` but
  // where the waits lines would fill it. With none it is `lines`, as before.)
  const homeRoom = c.waits?.length ? Math.max(lines, c.waits.length + 1) : lines;
  let home = homeAll.slice(0, homeRoom), homeOver = 0;
  if (homeAll.length > homeRoom) {
    const hid = homeAll.slice(homeRoom - 1);
    const ready = hid.reduce((n, x) => n + x.ready, 0), next = hid.reduce((n, x) => n + x.next, 0);
    const said = [ready ? `${ready} more ready` : '', next ? `${next} due next month` : ''].filter(Boolean).join('  \u00B7  ');
    if (said) home = [...homeAll.slice(0, homeRoom - 1), { sign: '', count: '', text: said, where: '', grey: true, tip: '', ready: 0, next: 0 }];
    homeOver = (said ? hid : homeAll.slice(homeRoom)).filter((x) => !x.ready && !x.next && !x.waits).length;
  }
  // (A desk's first line carries its button, and the first lines of the desks come first.)
  const firsts = c.staff.filter((x, i) => c.staff.findIndex((y) => y.desk === x.desk) === i);
  const staffAll = [...firsts, ...c.staff.filter((x) => !firsts.includes(x))];
  const over = c.more + homeOver + Math.max(0, staffAll.length - lines) + Math.max(0, c.elsewhere.length - lines) + c.letters.length;
  return {
    date: c.month,
    // (Ruling 102(a): the rules give each item its date in words, "week 3" or "as July opens"; nothing else is printed for a date.)
    // (Version 83.1: a band's own title, the second line it must be read with, the sentence that says what to do, and how its edge is worn.)
    bands: c.bands.map((x) => ({ kind: x.word, flags: x.nats.slice(0, 3), text: x.head, tip: x.text, week: x.week, when: x.when ?? '', region: x.region ?? -1,
      title: x.title ?? '', sub: x.sub ?? '', note: x.note ?? '', good: !!x.good, spent: !!x.spent,
      // (Rules 84.2.6; ruling 211(c).) A warning that ends with the help of his home ground's first alarm: its SHOW ON MAP is a press on the red row.
      alarm: !!x.alarm })),
    score: c.boxes.map((x) => ({ label: x.label.toUpperCase(), sign: boxSign[x.key] ?? '', figure: x.figure, sub: x.sub, tone: x.tone === 'good' ? 1 : x.tone === 'bad' ? -1 : 0 })),
    lead: lead ? {
      tag: lead.when ? `${lead.kind.toUpperCase()}  ·  ${lead.when.toUpperCase()}` : lead.kind.toUpperCase(), stamp: lead.tag, tone: tone(lead.tone), headline: lead.head,
      a: lead.ours ?? '', aName: name(lead.ours), b: lead.theirs ?? '', bName: name(lead.theirs), picture: lead.picture ?? '',
      line: lead.follows || lead.line, figures: figures(lead.facts), region: lead.region ?? -1, report: lead.report?.type === 'land' ? lead.report.id : -1,
    } : null,
    // (A province has a place on the map and a sea has one on the chart: either way the row carries the pin.)
    // (Rules 84.2.6.) The word that goes with the tag and the other side's name: "WON from", "LOST to", "HELD against", "BESIEGED by".
    rows: c.rows.map((x) => ({ picture: x.picture ?? '', sign: x.sign, place: x.place, tag: x.tag, tone: tone(x.tone), a: x.ours ?? '', b: x.theirs ?? '', join: x.join?.word ?? '', joinName: x.join?.name ?? '', text: x.line, figures: figures(x.figures), region: x.region ?? -1, sea: x.sea ?? -1 })),
    none: c.quiet, foot: c.foot, count: c.count,
    home: home.map((x) => ({ sign: x.sign, count: x.count, text: x.text, where: x.where, grey: x.grey, tip: x.tip })),
    // (Release 2, the desk split: recruitment's line that told towns and trade's month too, as the one desk did, takes both back.)
    staff: staffAll.slice(0, lines).map((x) => ({ text: x.short || x.text, tip: x.text, desk: String(x.desk), act: !firsts.includes(x) ? '' : x.desk === 'build' && bothTold(s) ? 'desk:build+towns:own' : `desk:${x.desk}:own` })),
    elsewhere: c.elsewhere.slice(0, lines).map((x) => ({ nat: x.nat, text: x.text, tip: x.full ?? x.text })),
    rest: over > 0 ? `${over} more ${over === 1 ? 'line' : 'lines'} of news ${over === 1 ? 'is' : 'are'} in the Newsreel.` : "Every figure comes from the month's own battle reports.",
    // (Ruling B8) What is offered him this month and still open from earlier ones: one list, never a card each.
    offers: offersLook(s),
    offersRow: offersRowNow(s),
  };
}

function endMonth() {
  const s = game();
  const h0 = s.headlines.length;
  // Who stands as the month ends, to tell afterwards who has been struck from the map and who has come back.
  const stoodUp = new Set(Object.values(s.nations).filter((n) => n.alive && !n.dormant).map((n) => n.id));
  const wasDown = new Set(Object.values(s.nations).filter((n) => !n.alive && !n.dormant).map((n) => n.id));
  const steps: unknown[] = [];
  let fallen: string | null = null;
  let marched: { note: string; region: number }[] = [];
  const roll0 = s.passings.length, month0 = s.turn;
  const seaStart = lastSeaReport(s);
  // How the player's own campaigns stood, to tell afterwards which were decided this month.
  const me0 = s.human;
  const goals0 = GOAL_KEYS.map((key) => goalState(s, key));
  if (!s.human) {
    // Nobody at the controls (the player's country has fallen): one whole month of the war, every nation on the computer.
    const month = s.turn;
    for (let guard = 0; guard < 80 && s.turn === month && !s.human; guard++) stepOne(s, steps);
    if (s.human) {
      // The country has been liberated: the player leads it again. The others finish their month, and his opens.
      fallenNation = null;
  lastMonth = null;
  lastReel = -9;
      runOthers(s, steps);
      if (humanUp(s)) beginHuman(s);
    }
  } else {
    const air0 = lastAirReport(s), sea00 = lastSeaReport(s), month = s.turn, me = s.human;
    const fought0 = s.reports.length, had = s.waits ? s.regions.map((r) => r.ctrl) : null; // (release 2, stormwait.ts)
    if (onEve(s)) endEve(s);
    else {
      judgeGoals(s, s.human);
      try { noteTodoDone(s); } catch { /* the list is shown whole without it */ }
      try { if (monthBook) monthBook.orders = monthOrders(s); } catch { /* the card tells of home without it */ }
      // The raids to read next month are those filed from here on (airpages.ts raidsToRead): his own side's as his
      // month closes, the other nations', and those he orders then.
      s.flags.raidsFrom = air0;
      endHuman(s);
    }
    // (Release 2, stormwait.ts) His armies that waited for a storm went in as he ended the month: shown first.
    const under = had ? stormStep(s, s.reports.slice(fought0), (r) => priceLine(s, r)) : null;
    if (under && had) {
      const taken = s.regions.filter((r, i) => r.ctrl !== had[i]).map((r) => r.id);
      steps.push({ nat: me, note: under.note, taken, battles: under.battles, focus: [...new Set([...taken, ...under.battles])], mine: true, view: view(true) });
    }
    const air = raidsSince(s, air0, [month, s.turn]);
    if (air.flights.length) steps.push({ nat: me, note: air.notes.slice(0, 2).filter(Boolean).join(' '), taken: [], battles: [], focus: air.focus.length ? air.focus : air.flights.map((f) => f.from), mine: true, raids: air.flights, sunk: strikeLossesSince(s, air0), view: view(true) });
    const sea = seaFightsSince(s, sea00);
    if (sea.zones.length) steps.push({ nat: me, note: sea.notes.slice(0, 2).join(' '), taken: [], battles: [], focus: [], mine: true, seas: sea.zones, sunk: sea.sunk, view: view(true) });
    runOthers(s, steps);
    fallen = arrive(s);
    // (release 1) The player's armies on a standing march go on as his month opens: shown as the month's last move.
    if (!fallen && s.human) {
      // (as his month opens, last month's orders to stand are forgotten)
      try { settleStands(s); } catch { /* the marks are dated: an old one counts for nothing */ }
      const out = advanceMarches(s);
      marched = out.ended;
      const said = [out.went.length ? `${out.went.length === 1 ? 'One of your corps is' : `${out.went.length} of your corps are`} on the march.` : '', ...out.ended.slice(0, 2).map((x) => x.note)].filter(Boolean).join(' ');
      if (said) steps.push({ nat: s.human, note: said, taken: [], battles: [], focus: [...out.ended.map((x) => x.region), ...out.went].slice(0, 6), mine: false, moved: true, view: view(true) });
    }
  }
  // Fights at sea that no nation's own move accounts for (they are settled as a month opens): shown last.
  {
    const shown = new Set((steps as { seas?: number[] }[]).flatMap((x) => x.seas ?? []));
    const late = s.seaReports.filter((r) => r.id > seaStart && !shown.has(r.zone));
    if (late.length) {
      const all = seaFightsSince(s, seaStart);
      const zones = [...new Set(late.map((r) => r.zone))];
      const adj = (nat: string): string => s.nations[nat]?.adj ?? nat;
      steps.push({
        nat: late[0].attNat, taken: [], battles: [], focus: [], seas: zones, sunk: all.sunk.filter((x) => zones.includes(x.zone)), mine: late.some((r) => r.attNat === s.human || r.defNat === s.human),
        note: late.slice(0, 2).map((r) => `${adj(r.attNat)} and ${adj(r.defNat)} ships fight ${seaWhere(r.zoneName)}: ${r.won ? `the ${adj(r.attNat)} fleet has the better of it` : `the ${adj(r.defNat)} fleet holds the sea`}.`).join(' ') || all.notes[0] || '',
        view: view(true),
      });
    }
  }
  const headlines = s.headlines.slice(h0).map((h) => ({
    kind: h.kind,
    // A letter from the front is signed by whoever wrote it.
    text: h.kind === 'letter' ? `\u201C${h.text}\u201D${h.by ? `  ${h.by}` : ''}` : h.text,
    nat: h.nat ?? null, turn: h.turn, week: h.week,
    // (Rules 84.2.5; ruling 211(b).) A line of news with a title of its own: "Britain stands by Canada".
    head: (h as { head?: string }).head ?? '',
  }));
  // The few lines worth telling first: declarations of war, countries falling, events, honours won and letters home.
  const weight: Record<string, number> = { fall: 0, war: 1, goal: 2, honour: 3, event: 4, letter: 5 };
  // (news with a title of its own is told first beside the declarations of war: Britain stands by Canada, or stays out)
  const rank = (h: { kind: string; head: string }): number => (h.head ? 1.5 : weight[h.kind]);
  const first = headlines.filter((h) => h.kind in weight || !!h.head).sort((a, b) => rank(a) - rank(b));
  const events = (first.length ? first : headlines).slice(0, 12).map((h) => ({ kind: h.kind, text: h.text }));
  // The great moments of the month, each told on a screen of its own: a nation eliminated, a nation liberated.
  const said = (nat: string): string => [...headlines].reverse().find((h) => h.nat === nat && (h.kind === 'fall' || h.kind === 'event' || h.kind === 'war'))?.text ?? '';
  const announce: { nat: string; title: string; text: string; good: boolean; kicker?: string; more?: string; facts?: { label: string; value: string }[]; region?: number; ending?: boolean }[] = [];
  const capitalOfNat = (nat: string): number => s.regions.find((r) => r.cap && r.owner === nat)?.id ?? -1;
  // (Version 72) A headline may carry a warning addressed to the player, with a short title: each is set out as a
  // card of its own, with the place to look at where it names one (the coast the shipping is gathering against).
  for (const h of s.headlines.slice(h0) as { nat?: string; text: string; warn?: string; region?: number }[]) {
    if (h.warn && s.human && h.nat === s.human) announce.push({ nat: s.human, title: h.warn.toUpperCase(), text: h.text, good: false, kicker: 'A WARNING', region: typeof h.region === 'number' ? h.region : undefined });
  }
  // The rules keep a roll of every nation that leaves the war or comes back into it, in words (the grand campaign).
  // (Every month from the one he ended to the one now open: when his country falls the month it fell in is played out
  // to its end, so the roll's entries of that month lie between the two, and were told in the plain words below.)
  const told = Array.from({ length: Math.max(1, s.turn - month0 + 1) }, (_, i) => month0 + i).flatMap((t) => announcements(s, t)).filter((c) => c.id > roll0);
  const cards = told.filter((c) => c.nat !== fallen);
  for (const c of cards) {
    const foe = s.human ? atWar(s, s.human, c.nat) : false;
    const friend = s.human ? allied(s, s.human, c.nat) || c.nat === s.human : false;
    announce.push({
      nat: c.nat, title: c.title.toUpperCase(), text: c.text, more: c.more, kicker: c.kicker, facts: c.facts, region: c.region,
      good: c.kind === 'freed' ? friend || !foe : foe,
    });
  }
  if (!cards.length) for (const n of Object.values(s.nations)) {
    if (n.id === s.human || n.id === fallen) continue;
    const mine = s.human ? allied(s, s.human, n.id) : false;
    const foe = s.human ? atWar(s, s.human, n.id) : false;
    if (stoodUp.has(n.id) && !n.alive) announce.push({ nat: n.id, title: theWords(`${n.name} has fallen`).toUpperCase(), text: said(n.id) || `${upFirst(theName(s, n.id))} is eliminated from the war.`, good: foe });
    else if (wasDown.has(n.id) && n.alive) announce.push({ nat: n.id, title: theWords(`${n.name} is liberated`).toUpperCase(), text: said(n.id) || `${upFirst(theName(s, n.id))} is free again, and back in the war.`, good: mine || !foe });
  }
  // A campaign of the player's own decided this month: won, or lost.
  // (not when the country itself has fallen: that is told in its own way, and there is no playing on)
  if (me0 && s.nations[me0] && !fallen) {
    GOAL_KEYS.forEach((key, i) => {
      const now = goalState(s, key), goal = goalOf(s, me0, key);
      if (!goal || goals0[i] !== 'open' || (now !== 'won' && now !== 'lost')) return;
      // (Release 2: the bold campaign is an offer. One that runs out untaken is a line of the month's news and the
      // page's "Not taken up", and no card: there is nothing to mourn.)
      if (key === 'bold' && now === 'lost') return;
      const longOpen = key === 'short' && goalState(s, 'long') === 'open' && !!goalOf(s, me0, 'long');
      announce.unshift({
        nat: me0, title: now === 'won' ? `VICTORY: ${goal.title.toUpperCase()}` : `${goal.title.toUpperCase()}: THE CHANCE IS GONE`,
        text: now === 'won' ? `${goal.text} It is done. The ${GOAL_NAME[key]} is won.` : `${goal.text} It was not to be: the ${GOAL_NAME[key]} is lost.`,
        more: now === 'won' ? (longOpen ? 'The war goes on, and the long campaign is still to win. You can play on as long as you like.' : 'You can play on as long as you like.') : 'The war goes on, and you can play on as long as you like.',
        kicker: `The ${GOAL_NAME[key]} \u00B7 ${turnToDate(month0).label}`,
        facts: goalChecks(s, me0, goal).slice(0, 3).map((c) => ({ label: c.label, value: c.done ? 'done' : 'not done' })),
        region: capitalOfNat(me0), good: now === 'won', ending: true,
      });
    });
  }
  // (Release 2; the campaign playtest of 22 December 2026: the Netherlands won "Behind the water" as June 1940 opened,
  // fell that same month and was never told. Poland, whose campaigns are won by going down late, the same.) The country
  // has fallen with campaigns of its own won, this month or before: one card says which, with how it can come back.
  if (fallen) {
    const fell = told.find((c) => c.nat === fallen && c.kind === 'fell');
    const card = wonBeforeFall(s, fallen, fell?.more ?? '');
    if (card) announce.unshift({ ...card, region: capitalOfNat(fallen) });
    // (22 December 2026.) A country that fell with no campaign won was told of it by a strip under the map that leaves
    // in twelve seconds, and by nothing else: the end of a player's war deserves its card. It is the rules' own card of
    // the fall, the one every other country's fall is told by (who took it, in which week, whether it can come back),
    // closed with how his campaigns ended. Where the roll has no entry to read, the plain words stand.
    else {
      const name = s.nations[fallen] ? theName(s, fallen) : fallen;
      announce.unshift({
        nat: fallen, title: (fell?.title ?? theWords(`${upFirst(name)} has fallen`)).toUpperCase(),
        text: [fell?.text ?? said(fallen) ?? '', campaignsEnded(s, fallen)].filter((x) => x).join(' '),
        more: fell?.more || 'The war goes on without you.', kicker: fell?.kicker ?? 'Your country', facts: fell?.facts ?? [],
        region: fell && fell.region >= 0 ? fell.region : capitalOfNat(fallen), good: false, ending: true,
      });
    }
  }
  // The newsreel: the month's few great stories, each with the place to show while it is told. A quiet month has none.
  const short = (t: string, most = 230): string => (t.length <= most ? t : `${t.slice(0, t.lastIndexOf('.', most) + 1) || `${t.slice(0, most)}...`}`);
  const capitalOf = (nat: string | null): number => (nat ? s.regions.find((r) => r.cap && r.owner === nat)?.id ?? -1 : -1);
  const reel: { nat: string; title: string; text: string; region: number }[] = [];
  for (const a of announce) reel.push({ nat: a.nat, title: a.title, text: short(a.text), region: a.region ?? capitalOf(a.nat) });
  // A declaration of war that touches the player is always news; one between others is told when a reel is due anyway.
  const myName = s.human ? s.nations[s.human]?.name ?? '' : '';
  const touches = (h: { nat: string | null; text: string }): boolean => !!s.human && (h.nat === s.human || (!!myName && h.text.includes(myName)));
  const wars = headlines.filter((x) => x.kind === 'war');
  const always = reel.length > 0 || wars.some(touches);
  // (Rules 84.2.5) a declaration with a title of its own is told under that title: BRITAIN STANDS BY CANADA
  for (const h of [...wars.filter(touches), ...wars.filter((x) => !touches(x))].slice(0, 2)) reel.push({ nat: h.nat ?? '', title: h.head ? h.head.toUpperCase() : 'WAR IS DECLARED', text: short(h.text), region: capitalOf(h.nat) });
  // and news with a title of its own that is no war, where it touches him (Britain stays out of Canada's war)
  for (const h of headlines.filter((x) => !!x.head && x.kind !== 'war' && x.kind !== 'fall' && touches(x)).slice(0, 1)) reel.push({ nat: h.nat ?? '', title: h.head.toUpperCase(), text: short(h.text), region: capitalOf(h.nat) });
  // (the fighting on the ground only: raids are flown every month and are shown as they happen)
  const fights = (steps as { nat: string; note: string; focus?: number[]; mine?: boolean; moved?: boolean; battles?: number[]; taken?: number[]; raids?: unknown[] }[])
    .filter((x) => x.note && !x.moved && ((x.battles?.length ?? 0) > 0 || (x.taken?.length ?? 0) > 0))
    .sort((a, b) => (b.mine ? 100 : 0) + (b.battles?.length ?? 0) + (b.taken?.length ?? 0) - ((a.mine ? 100 : 0) + (a.battles?.length ?? 0) + (a.taken?.length ?? 0)));
  // A newsreel is an occasion: always for a nation's fall or return, a campaign decided or a declaration of war;
  // for hard fighting no more than once in three months.
  const heavy = fights.some((x) => x.mine && (x.taken?.length ?? 0) > 0) || fights.reduce((n, x) => n + (x.taken?.length ?? 0), 0) >= 4;
  const big = always || ((heavy || wars.length > 0) && s.turn - lastReel >= 3);
  if (big) lastReel = s.turn;
  for (const f of fights.slice(0, 2)) {
    const n = s.nations[f.nat];
    reel.push({ nat: f.nat, title: `THE ${(n?.adj ?? f.nat).toUpperCase()} ARMY ON THE MARCH`, text: short(f.note), region: f.focus?.[0] ?? capitalOf(f.nat) });
  }
  const newsreel = big ? { date: turnToDate(month0).label, cards: reel.slice(0, 4) } : null;
  lastMonth = {
    date: turnToDate(month0).label,
    rows: (steps as { nat: string; note: string; focus?: number[]; mine?: boolean; moved?: boolean }[]).filter((x) => x.note?.trim() && !x.moved).map((x) => ({ nat: x.nat, note: x.note.trim(), region: x.focus?.[0] ?? -1, mine: !!x.mine })),
    news: events.map((e) => e.text),
  };
  // (every march that ended is told with the player's own fronts, with the way to go and look at the army)
  if (s.human) for (const x of marched) lastMonth.rows.push({ nat: s.human, note: x.note, region: x.region, mine: true });
  // A title card as each year opens: the year, and how the player stands as it begins.
  const year = (() => {
    const d = turnToDate(s.turn);
    const me = s.human && s.nations[s.human]?.alive ? s.nations[s.human] : null;
    if (d.month !== 0 || !me) return null;
    const foes = me.atWar.filter((id) => s.nations[id]?.alive);
    const held = s.regions.filter((r) => r.ctrl === me.id).length, own = s.regions.filter((r) => r.owner === me.id).length;
    const divs = s.corps.filter((c) => !c.dead && c.nat === me.id).reduce((n, c) => n + c.divs, 0);
    const lines = [
      foes.length ? `At war with ${listOf(foes.slice(0, 5).map((id) => theName(s, id)))}${foes.length > 5 ? ` and ${foes.length - 5} more` : ''}.` : 'At peace.',
      `${held} province${held === 1 ? '' : 's'} under your flag${held > own ? `, ${held - own} more than your own country` : held < own ? `, ${own - held} of your own in other hands` : ''}. ${divs} division${divs === 1 ? '' : 's'} in the field.`,
    ];
    for (const key of GOAL_KEYS) {
      const goal = goalOf(s, me.id, key);
      if (!goal || goalState(s, key) !== 'open' || goalBarred(s, me.id, goal)) continue;
      const checks = goalChecks(s, me.id, goal);
      lines.push(`The ${GOAL_NAME[key]}: ${checks.filter((c) => c.done).length} of ${checks.length} done, ${goalWhen(goal, (t: number) => turnToDate(t).label)}.`);
      break;
    }
    const months = s.turn - 1;
    return { year: String(d.year), title: foes.length ? `${upFirst(theName(s, me.id))} at war` : `${upFirst(theName(s, me.id))} at peace`, kicker: months > 0 ? `${months} month${months === 1 ? '' : 's'} since September 1939` : '', lines };
  })();
  // (Rulings 64 and 65.) The month on one card; and the book is opened for the month that now begins.
  let month: MonthCard | null = null;
  try {
    const freed = cards.filter((c) => c.kind === 'freed').map((c) => ({ nat: c.nat, text: c.text, region: typeof c.region === 'number' ? c.region : -1 }));
    void freed;
    // (The UI director's review of build 1628: no sentence is cut with three dots. The card's rows and boxes wrap and
    // grow here, so the rules give every line whole.)
    month = fallen || !s.human ? null : shownCard(s, cardOfRules(s, monthBook ?? markBackTo(s, month0), s.human, { whole: true }));
  } catch { month = null; }
  lastCard = month;
  // (as his month opens, with its income in: the standing jobs the list shows him now)
  if (!fallen && s.human && humanUp(s)) { try { noteTodoOpened(s); } catch { /* the list is shown whole without it */ } }
  try { openMonthBook(s); } catch { monthBook = null; }
  // (Release 2; Brian, 24 November 2026 18:30Z) The units handed over to him this month, for the table to say plainly.
  const ready = fallen ? [] : readyOf(s, h0);
  return { steps, headlines, events, fallen, announce, newsreel, year, month, ready, view: view() };
}

/** The player's standing order for the picked corps on the day the enemy comes. */
function stance(ids: number[], posture: Posture) {
  const s = game();
  for (const c of corpsById(s, ids)) orderStance(s, c, posture);
  return view();
}

/** Where the picked corps could go by rail: anywhere any one of them could. */
function railReach(ids: number[]) {
  const s = game();
  const out = new Set<number>();
  if (humanUp(s)) for (const c of corpsById(s, ids)) if (canOrder(s, c)) for (const id of railReachOf(s, c)) out.add(id);
  return { regions: [...out] };
}

function rail(ids: number[], to: number) {
  const s = game();
  const moved: { id: number; path: number[] }[] = [];
  const asked = corpsById(s, ids).filter((c) => c.reg !== to);
  const went: string[] = [];
  for (const c of asked) if (orderRail(s, c, to)) { forgetMarch(s, [c.id]); moved.push({ id: c.id, path: [to] }); went.push(c.name); } // (an order carried out ends a standing march)
  // (the message line, as the browser says it)
  // (The 1.5.3 review.) A corps of the town's garrison beside the army in the field takes no train: it is named as it
  // stays in the town, with the rules' reason (whyNoTrain), and is not counted among those the place has no room for.
  const inside = asked.filter((c) => c.town !== undefined && !moved.some((m) => m.id === c.id));
  const place = s.regions[to]?.name ?? '', left = asked.length - inside.length - went.length;
  const stay = inside.length ? ` ${leftInTown(inside, whyNoTrain(s, inside[0])?.line ?? '')}` : '';
  const said = went.length ? `${went.length === 1 ? `${went[0]} goes` : `${went.length} corps go`} to ${place} by rail: there this month, the whole month spent.${left ? ` ${left === 1 ? 'One corps stays' : `${left} corps stay`} behind: ${place} has no room for more.` : ''}${stay}` : '';
  return { moved, said, view: view() };
}

/**
 * (Brian, 16 November 2026; rulings 110, 112, 116, 118; the art director's railway brief.) What the railway shows
 * for the army in hand, all of it from the rules' shared functions: whether it can ride and the one line that says
 * so; every working track a train could carry it along; where a train would take it beyond its march (`march` is the
 * provinces it can walk to this month, which the table has from the march's reach); the provinces that take a station
 * dot (none on the steepest ground for armour, and none on a cut, which has its lamp); the lit lines that stop at a
 * cut; and the cuts engineers in hand can be carried to.
 */
/**
 * (One voice after a press: the design director's note of 17 November.) The tray's rail line names whom it is true
 * of. Where no corps in hand can ride, each for the same reason, it speaks of them together ("No train for the
 * American army this month: ..."), never of one corps of three; where it names one corps, that corps goes by its own
 * name. Any other line stands as the rules give it.
 */
function trainWho(s: Game, cs: Corps[], line: string, army: string, armyIds: number[]): string {
  const head = 'No train for \u0000 this month:';
  if (cs.length > 1) {
    const lines = cs.map((c) => { const no = whyNoTrain(s, c); return no ? no.line.split(c.name).join('\u0000') : null; });
    const first = lines[0];
    if (first && first.startsWith(head) && lines.every((l) => l === first)) {
      const { who, many } = whoOf(cs, army, armyIds);
      const rest = first.slice(head.length);
      return `No train for ${who} this month:${many ? rest.replace(/\bit has\b/g, 'they have').replace(/\bits month\b/g, 'their month') : rest}`;
    }
  }
  let out = line;
  for (const c of cs) if (shortName(c.name) !== c.name) out = out.split(c.name).join(shortName(c.name));
  return out;
}

function railShow(ids: number[], march: number[], army = '', armyIds: number[] = []) {
  const s = game();
  const none = { can: false, strong: '', line: '', tracks: [] as number[][], reach: [] as number[], dots: [] as number[], tint: [] as number[], bars: [] as number[][], ringed: [] as number[] };
  try {
    if (!humanUp(s) || onEve(s)) return none;
    // (The 1.5.3 review.) Beside the army in the field, the town's garrison in hand takes no train: the field army is
    // judged alone, as rail() sends it, and where it rides the line names the garrison as it stays in its town.
    const all = corpsById(s, ids).filter((c) => !c.dead && canOrder(s, c));
    const cs = afield(all), stay = all.filter((c) => !cs.includes(c));
    if (!cs.length) return none;
    const walked = new Set<number>(march);
    const reach = [...railReachFor(s, cs)];
    const beyond = reach.filter((id) => !walked.has(id));
    const said = railSays(s, cs, beyond.length, 'right-click', { one: 'the station dot', many: 'a station dot' });
    const tracks = litTracks(s, cs);
    const cuts = cutsKnown(s);
    const steep = new Set<string>(GROUND.steep.regions);
    const barred = cs.some((c) => GROUND.steep.barred.includes(c.kind));
    const lit = new Set<number>(), pair = new Set<string>();
    for (const [a, b] of tracks) { lit.add(a); lit.add(b); pair.add(`${Math.min(a, b)}:${Math.max(a, b)}`); }
    const bars: number[][] = [];
    for (const a of lit) {
      if (cuts.has(a)) continue;
      for (const b of railsAt(a)) if (cuts.has(b) && !pair.has(`${Math.min(a, b)}:${Math.max(a, b)}`)) bars.push([a, b]);
    }
    // (The UI director, 18 November 2026.) Corps that are a town's garrison by choice were told of a siege that is not
    // there ("... is shut in the town at New York. No train leaves a siege."). Until the rules' own new line arrives
    // (the rules builder's 3c897ba), a garrison of a town nobody besieges is told what it is and how it comes out.
    let line = said ? trainWho(s, cs, said.line, army, armyIds) : '';
    try {
      const seat = townSiege(s, cs[0].reg);
      const inTown = cs.every((c) => !!(c as { town?: boolean }).town || !!(c as { garrison?: unknown }).garrison);
      if (said && !said.can && seat && !seat.by && inTown && / is shut in the town /.test(said.line)) {
        // (one corps by its own name, as the banner that sent it in names it; several as the army in hand is named)
        const named = whoOf(cs, army, armyIds);
        const who = named.who.charAt(0).toUpperCase() + named.who.slice(1);
        const stronger = /fights? (\d+)% stronger/.exec(seat.lines.join(' '))?.[1];
        line = `${who} ${named.many ? 'are' : 'is'} ${seat.town}'s garrison${stronger ? `: inside the town ${named.many ? 'they fight' : 'it fights'} ${stronger}% stronger` : ''}. TAKE THE FIELD brings ${named.many ? 'them' : 'it'} out.`;
      }
    } catch { /* the rules' own line stands */ }
    if (said?.can && stay.length) line = `${line} ${leftInTown(stay, whyNoTrain(s, stay[0])?.line ?? '')}`;
    return {
      can: !!said?.can, strong: said?.strong ?? '', line, tracks, reach,
      dots: beyond.filter((id) => !cuts.has(id) && !(barred && steep.has(s.regions[id].name))),
      tint: beyond, bars, ringed: reach.filter((id) => cuts.has(id)),
    };
  } catch { return none; }
}

/**
 * The words under the pointer for a province beyond the march of the army in hand (the art director's railway brief,
 * section 8): the rules' one line where a train would take it there; or why none will, with the opening that takes
 * the emphasis where the reason is a break he can act on, and whether that reason is a cut at this very province (so
 * that the cut is said once). (The 1.5.3 review.) A hand that is all garrison asked of its own province, as the BY RAIL
 * notice asks it (ToggleRail in the 3D game), is told why no train takes it from there, judged whole.
 */
function railTip(ids: number[], to: number) {
  const s = game();
  const none = { ride: '', relay: '', no: '', strong: '', cutHere: false };
  try {
    const home = humanUp(s) ? garrisonHand(s, ids) : [];
    if (home.length && home.every((c) => c.reg === to)) {
      const no = whyNoTrainFor(s, home);
      return no ? { ...none, no: no.line, strong: no.strong ?? '' } : none;
    }
    // (The 1.5.3 review.) The field army is judged alone, as railShow judges it; the ride names the garrison that stays.
    const all = corpsById(s, ids).filter((c) => !c.dead && canOrder(s, c) && c.reg !== to);
    const cs = afield(all), stay = all.filter((c) => !cs.includes(c));
    if (!cs.length || !s.regions[to] || !humanUp(s)) return none;
    if (railReachFor(s, cs).has(to)) {
      const said = rideLines(s, cs, to, 'Right-click');
      return { ...none, ride: stay.length ? `${said.line} ${leftInTown(stay, '')}` : said.line, relay: said.relay };
    }
    const no = whyNoTrainFor(s, cs, to);
    return no ? { ...none, no: no.line, strong: no.strong ?? '', cutHere: no.code === 'cut' && no.at === to } : none;
  } catch { return none; }
}

/**
 * Where the chosen corps could go by sea this month: friendly ports to be shipped to, and enemy coasts to land on.
 * (Asked as one sea reading, navy.ts `seaReading`: each sea's balance and each search by sea from the corps' port
 * are worked out once for the whole list, not again for every port on the map. The playtest's finding 40.)
 */
function seaReach(ids: number[]) {
  const s = game();
  const ports = new Set<number>();
  let beaches: number[] = [];
  if (humanUp(s) && !onEve(s)) seaReading(s, () => {
    const cs = afield(corpsById(s, ids).filter((c) => canOrder(s, c))); // (the 1.5.3 review: the garrison beside the field army stays in its town)
    for (const c of cs) for (const r of s.regions) if (r.port && r.id !== c.reg && whyNotShip(s, c, r) === null) ports.add(r.id);
    beaches = landingTargets(s, cs).map((r) => r.id);
  });
  return { ports: [...ports], beaches };
}

/**
 * (The UI director, 18 November 2026; ruling 204.) Why the chosen corps cannot go by sea to a place the by-sea offer
 * leaves out: the first test the place fails, in the rules' own words (to friendly ground, the first corps that
 * cannot be shipped there; to any other, the landing). Empty where the rules have nothing against it. (The 1.5.3
 * review: a hand that is all garrison is judged whole, as the landing and the train judge it: whyNotShipAll.)
 */
function bySeaWhy(ids: number[], to: number): { why: string } {
  const s = game();
  const r = s.regions[to];
  const cs = afield(corpsById(s, ids).filter((c) => canOrder(s, c))); // (the 1.5.3 review, as seaReach)
  if (!r || !cs.length) return { why: '' };
  // (One sea reading, as `seaReach`: a refusal for lying beyond a month's sailing searches from every port on the way.)
  return seaReading(s, () => ({ why: (allied(s, cs[0].nat, r.ctrl) ? roomWho(s, whyNotShipAll(s, cs, r) ?? '', r, cs[0].nat) : whyNotLand(s, cs, r)) ?? '' }));
}

/**
 * (The Pacific playtest of 24 December 2026: "a sixth corps sent to a full province is refused without a word".) Who
 * holds the room on ground where five corps of a side is all it takes, the allies' corps counted beside his own as
 * the rule counts them (game.ts placed): "5 corps of yours are there", "2 British corps and 3 of yours are there".
 */
function holdersLine(s: Game, r: Region, nat: string): string {
  const here = placed(s, r, nat), mine = here.filter((u) => u.nat === nat).length;
  const others = new Map<string, number>();
  for (const u of here) if (u.nat !== nat) others.set(u.nat, (others.get(u.nat) ?? 0) + 1);
  const parts: string[] = [];
  others.forEach((k, n) => parts.push(`${k} ${s.nations[n]?.adj ?? n} corps`));
  if (mine) parts.push(parts.length ? `${mine} of yours` : `${mine} corps of yours`);
  return parts.length ? `${joinWords(parts)} ${here.length === 1 ? 'is' : 'are'} there` : '';
}
/**
 * The rules' plain refusal for room (navy.ts whyNotQuay: "Johore has no room for another corps.") with who holds it:
 * "Johore has no room for another corps: 5 corps of yours are there." An island's own sentence says its room and who
 * is there already (islands.ts roomRefusal), and it and every other refusal stand as the rules give them.
 */
function roomWho(s: Game, why: string, r: Region, nat: string): string {
  if (why !== `${r.name} has no room for another corps.`) return why;
  let who = '';
  try { who = holdersLine(s, r, nat); } catch { who = ''; }
  return who ? `${why.slice(0, -1)}: ${who}.` : why;
}
/**
 * (The Pacific playtest of 24 December 2026: "a ship order for five corps moves three and says nothing of the two left
 * behind".) What a ship order says once given, as a train's does (rail): who went, and what the crossing cost them
 * where the enemy found the convoy; who stayed, each with the rules' own reason, read as his turn to embark came (the
 * room and the shipping those before him took are counted); and where nobody sailed, that reason alone.
 */
function shipSaid(dest: Region | undefined, went: { name: string; lost: number }[], stayed: { c: Corps; why: string }[]): string {
  const place = dest ? placeName(dest.name) : '';
  const lost = went.reduce((n, w) => n + w.lost, 0);
  const out: string[] = [];
  if (went.length) out.push(`${went.length === 1 ? `${shortName(went[0].name)} goes` : `${went.length} corps go`} to ${place} by sea: there this month, the whole month spent.${lost >= 1 ? ` ${went.length === 1 ? 'It' : 'They'} lost ${lost.toLocaleString('en-US')} men to enemy ships and aircraft on the crossing.` : ''}`);
  const whys: string[] = [];
  for (const x of stayed) if (whys.indexOf(x.why) < 0) whys.push(x.why);
  for (const why of whys) {
    const cs = stayed.filter((x) => x.why === why).map((x) => x.c);
    if (!went.length && whys.length === 1 && why) { out.push(why); continue; } // (nobody sailed, for one reason: the reason is the answer)
    const who = cs.length > 3 ? `${cs.length} corps stay` : `${joinWords(cs.map((c) => shortName(c.name)))} ${cs.length === 1 ? 'stays' : 'stay'}`;
    out.push(`${who} behind.${why ? ` ${why}` : went.length ? '' : ` No ship can take ${cs.length === 1 ? 'it' : 'them'} to ${place} this month.`}`);
  }
  return out.join(' ');
}

/** Ships the chosen corps to a friendly port, and says what was done: who went, who stayed and why (`said`, as a train's order). */
function ship(ids: number[], to: number) {
  const s = game();
  const moved: { id: number; path: number[] }[] = [];
  const dest: Region | undefined = s.regions[to];
  const went: { name: string; lost: number }[] = [], stayed: { c: Corps; why: string }[] = [];
  for (const c of corpsById(s, ids)) {
    if (c.reg === to) continue;
    // (The reason is read before the order and changes nothing: the rules' own refusal for this corps, as the pointer gives it.)
    let why = '';
    try { why = dest ? roomWho(s, whyNotShip(s, c, dest) ?? '', dest, c.nat) : ''; } catch { why = ''; }
    const before = men(c);
    if (orderShip(s, c, to)) { forgetMarch(s, [c.id]); moved.push({ id: c.id, path: [to] }); went.push({ name: c.name, lost: Math.max(0, before - men(c)) }); } // (an order carried out ends a standing march)
    else stayed.push({ c, why });
  }
  return { moved, said: shipSaid(dest, went, stayed), view: view() };
}

/** What a landing on an enemy coast would meet, before the order is given. */
function landingPlan(ids: number[], to: number) {
  const s = game();
  const cs = afield(corpsById(s, ids).filter((c) => canOrder(s, c))); // (the 1.5.3 review: the force is the field army's, as seaReach offers the coast)
  const p = previewLanding(s, cs, to);
  const lines: string[] = [];
  if (!p.why) {
    // (Versions 74 and 76, the design director's rulings 24, 36 and 37.) The headline speaks for the whole venture and
    // is never more cheerful than the worst line on the card. What applies, worst first: a mainland beach that can
    // be cut off (red); a crossing that would lose one man in four or more at sea; a whole island that can be cut
    // off, where the force lives a while on what it carries; a contested sea (these three amber). The worst leads,
    // the next is the line under it, and the fight for the beach then has a line of its own. A fight that is itself
    // all but lost keeps the headline, with the worst warning under it.
    const holdTrue = p.air ? null : ((p as { hold?: SeaHoldView }).hold ?? null);
    // (The warnings go by what the player's side knows of the enemy at sea, as the lines under them do: holdSeen.)
    const holdNow = holdTrue ? holdSeen(holdTrue) : null;
    const seaBehind = holdNow ? s.seas[holdNow.sea]?.name ?? 'sea' : 'sea';
    const place = s.regions[to].name;
    const lossAtSea = p.air ? 0 : Math.round(p.risk * NAVY.intercept.loss * 100);
    const word = (n: number): string => ['no', 'one', 'two', 'three', 'four', 'five', 'six'][n] ?? String(n);
    // (How long the corps that would sail last cut off, and, where they are worn, what a rest before sailing would add: navy.ts holdFor.)
    // (The month is named, this one counted, as the list's row on a corps with no supplies names it: one count, said one way.)
    const months = `${holdNow?.months === 1 ? 'a month' : `${word(holdNow?.months ?? 0)} months`} on what it carries, this month counted: until ${monthOf(s.turn + Math.max(1, holdNow?.months ?? 1) - 1)} ends${holdNow?.rested ? `, or about ${word(holdNow.rested)} if it rests before it sails` : ''}`;
    const warns: { tone: 'red' | 'amber'; head: string; text: string; also: string }[] = [];
    if (holdNow && !holdNow.open && !holdNow.island) warns.push({ tone: 'red', head: 'Ashore, then cut off', text: `The force can land, but the enemy can close the ${seaBehind} behind it and the troops would be cut off from their supplies.`, also: `And a force that did get ashore could be cut off: the enemy can close the ${seaBehind} behind it.` });
    // (Version 83.1, ruling 134(d).) The test of strength's own head, in the rules' words: red, third in the order,
    // after the fight's own and ASHORE, THEN CUT OFF. The order to sail stays his.
    // (Release 2) The reports he has not checked count here as they do on the attack card (spyreport.ts).
    const said = ashoreSays(s, cs, s.regions[to], s.human, ghostsOf(s, s.human));
    if (said?.warn) warns.push({ tone: 'red', head: said.warn.head, text: said.warn.text, also: said.warn.also });
    if (!p.surprise && !p.air && lossAtSea >= 25) warns.push({ tone: 'amber', head: 'A costly crossing', text: `About ${lossAtSea}% of the force would be lost at sea before it lands.`, also: `And about ${lossAtSea}% of the force would be lost at sea before it lands.` });
    if (holdNow && !holdNow.open && holdNow.island) warns.push({ tone: 'amber', head: 'Ashore, but on its own', text: `The force can take ${place}, but the enemy can close the ${seaBehind} behind it. Cut off, it can hold out for about ${months}.`, also: `And a force that took ${place} would be on its own: the enemy can close the ${seaBehind} behind it, and cut off it can hold out for about ${months}.` });
    if (holdNow && holdNow.contested) warns.push({ tone: 'amber', head: 'Ashore, on a contested sea', text: `The force can land and the ${seaBehind} behind it is yours today. But the enemy can bring ships enough to fight you for it, and if he wins the troops are cut off.`, also: `And the ${seaBehind} behind the force is contested: yours today, but the enemy can bring ships enough to fight you for it.` });
    // (The Pacific playtest, 24 December 2026.) The fight for the beach is fought by the corps as they step ashore:
    // the crossing first takes its share of every corps' men and order (navy.ts crossing). The card gave the odds of
    // the force as it stood on the quay, 1.3 to 1 and "The odds favour you", for landings that were fought at less
    // and thrown back; it gave no chance in 100 where the fight was the headline, and no word of what failure
    // costs. Now the odds are those of the force the crossing would leave, the chance is always said, and the
    // bill stands under it as on the attack card. The plan the rules and the staffs read (planLanding) is untouched.
    const worn = !!p.defended && !!p.assess && !p.air && !p.surprise && p.risk > 0;
    const going = worn ? afterCrossing(cs, p.risk) : cs;
    const fought = p.defended && p.assess ? (worn ? assessFight(s, going, s.regions[to], landingOpts(s, cs, s.regions[to])) : p.assess) : null;
    const chance = fought ? chanceOn(fought.odds, fought.dice) : 1;
    const chanceSaid = !fought ? '' : oddsPct(chance) >= 100 ? 'your staff is sure of it' : oddsPct(chance) <= 0 ? 'your staff gives it no chance' : `about ${oddsPct(chance)} in 100 to take ${place}`;
    const bill = fought ? battleCost(s, fought, going, s.regions[to]) : null;
    const hopeless = !!fought && chance < 0.3;
    const fight = !fought ? 'The coast is undefended' : chance >= 0.95 ? 'Victory is all but certain' : chance >= 0.6 ? 'The odds favour you' : chance >= 0.3 ? 'It could go either way' : chance > 0 ? 'A long shot' : p.air ? 'This assault will fail' : 'This landing will fail';
    const fightTone = !fought || chance >= 0.6 ? 'good' : chance >= 0.3 ? '' : 'red';
    const lead = hopeless ? null : warns[0] ?? null;
    const next = hopeless ? warns[0] ?? null : warns[1] ?? null;
    const verdict = lead ? lead.head : fight;
    const tone = lead ? lead.tone : fightTone;
    const under = lead ? `${lead.text}${next ? `\n${next.text}` : ''}` : next ? next.also : '';
    const underTone = lead ? (lead.tone === 'red' || next?.tone === 'red' ? 'red' : 'amber') : next ? next.tone : '';
    if (lead) lines.push(p.air ? 'THE FIGHT ON THE GROUND' : 'THE FIGHT FOR THE BEACH', `\u00B7 ${fight}${fought ? `: odds of ${fought.odds.toFixed(2)} to 1, ${chanceSaid}` : ''}`, '');
    lines.push(p.air ? 'The force goes in by air.' : p.surprise ? 'War was declared this month: the defenders are caught unready, and no fleet can stop the crossing.'
      // (Version 72: the danger is the share of the force caught at sea; the reckoning says what share of the men that costs.)
      : p.risk > 0.005 ? ((p as { account?: CrossAccount }).account
        ? `${p.risk >= 0.2 ? 'The crossing is dangerous' : 'The crossing carries some risk'}: about ${Math.max(1, Math.round(p.risk * 100))} in 100 of the force would be caught at sea by enemy ships and aircraft.`
        : `The crossing is dangerous: about ${Math.round(p.risk * 100)} in 100 of the men could be lost to enemy ships and aircraft on the way.`) : 'The crossing is safe.');
    if (p.sortie > 0 && !p.surprise && !p.air) lines.push('Enemy warships within reach will put to sea against it.');
    lines.push(p.sky ? 'You hold the sky over the beach.' : 'You do not hold the sky over the beach.');
    lines.push(p.defended ? `The coast is defended: the troops must fight their way ashore${fought ? `, at odds of ${fought.odds.toFixed(1)} to 1${worn ? ' once the crossing has taken its share' : ''}${lead ? '' : `: ${chanceSaid}`}` : ''}.` : 'The coast is undefended: they land unopposed.');
    // (What the fight itself is likely to cost in men, each way: the attack card's own bill, game.ts battleCost. The men lost at sea come on top.)
    if (bill?.won) lines.push(`${bill.lost ? 'If it carries' : 'It should carry'}: you lose about ${roughMen(bill.won.ours)} men in the fight for the beach.`);
    if (bill?.lost) lines.push(`${bill.won ? 'If it is thrown back' : 'Thrown back, as it will be'}: you lose about ${roughMen(bill.lost.ours)} men, and ${place} is not taken.`);
    // (Version 72) Why the crossing is as dangerous as it is, and what would make it safer. (Absent in a surprise landing.)
    // (Set apart under a heading of its own, each line marked, so that the card reads as a list and not as a block.)
    const reckoning = accountLines((p as { account?: CrossAccount }).account);
    if (reckoning.length) lines.push('', 'THE RECKONING', ...reckoning.map((l) => (l.endsWith(':') ? l : `\u00B7 ${l}`)));
    // (Version 73) And whether the sea behind the beach stays open once they are ashore.
    const hold = (p as { hold?: SeaHoldView }).hold;
    const holding = holdLines(hold);
    if (holding.length) lines.push('', ...holding);
    if (hold && holdSeen(hold).open && !p.air) lines.push('', `${hold.known ? 'As far as is known' : 'As things stand'} the enemy cannot close the ${s.seas[hold.sea]?.name ?? 'sea'} behind it.`);
    // (the long warning in red stays under the card where the headline does not already say it)
    // (the headline and the line under it now say what the long warning in red said)
    // (Version 83, ruling 89(f).) The test of strength, as the card's last note: the reckoning his rivals' staffs make
    // before they sail, for his own force at that beach. The rules' own words; it never stops him.
    return { ok: !p.why, why: p.why ?? '', name: s.regions[to].name, lines, warn: '', verdict, tone, under, underTone, ashore: said ? { head: said.head, line: said.line, tone: said.tone } : null };
  }
  return { ok: !p.why, why: p.why ?? '', name: s.regions[to].name, lines, warn: '', verdict: '', tone: '', under: '', underTone: '', ashore: null };
}

/** A month by its name alone: "October". */
const monthOf = (turn: number): string => turnToDate(turn).label.split(' ')[0];
/** Lands the chosen corps on an enemy coast. */
function landOn(ids: number[], to: number) {
  const s = game();
  const cs = afield(corpsById(s, ids).filter((c) => canOrder(s, c))); // (the 1.5.3 review, as landingPlan: the garrison stays in its town)
  const before = new Map(cs.map((c) => [c.id, c.reg] as const));
  const r = orderLand(s, cs, to);
  const moved = cs.filter((c) => !c.dead && c.reg !== before.get(c.id)).map((c) => ({ id: c.id, path: [c.reg] }));
  forgetMarch(s, moved.map((m) => m.id)); // (an order carried out ends a standing march; one refused leaves it standing)
  const bits: string[] = [];
  if (r.ok) {
    bits.push(r.taken ? `The landing at ${s.regions[to].name} has succeeded: the troops are ashore.` : `The landing at ${s.regions[to].name} was thrown back into the sea.`);
    if (r.lostAtSea && r.lostAtSea >= 100) bits.push(`${r.lostAtSea.toLocaleString('en-US')} men were lost on the crossing.`);
    // (The UI director, 18 November 2026: a notice holds three lines at most. The landing's own sentence and what it
    // cost; what the attack did to the defenders' works is the battle report's to say.)
    if (r.report) { const price = priceLine(s, r.report); if (price) bits.push(price); }
  }
  return { ok: r.ok, taken: !!r.taken, note: r.ok ? bits.join(' ') : r.why ?? 'The landing could not be made.', moved, view: view() };
}

/** What a territory holds, and what the player can raise or build there this month. */
function province(id: number) {
  const s = game();
  const r = s.regions[id];
  const me = s.human;
  if (!r) return null;
  const up = !!me && humanUp(s) && !onEve(s);
  const n = me ? s.nations[me] : null;
  const home = !!me && isHome(s, me, r);
  const raiseHere = !!me && canRaise(s, me, r);
  const cost = me ? fortCost(s, me, r) : null;
  const level = r.fort?.lv ?? 0;
  return {
    id: r.id,
    name: r.name,
    home,
    // The chief town of the province, and what the player gets for taking the place (or has from holding it).
    town: (() => { const t = townIn(s, r.id); return t ? { name: t.name, size: t.sizeWord, worth: t.worth, rank: t.rank } : null; })(),
    // (the line through the rules' own pass for names: "the United States' 51", never "the United States's")
    prize: (() => { const z = prizeOfPlace(s, r.id); return z && prizeLine(s, r.id) ? { kind: z.kind, line: theWords(z.line), items: z.items.map((i) => `${i.label}: ${i.text}`) } : null; })(),
    // The town's building plots (the grand campaign): what stands, what is going up, how many are free.
    plots: (() => {
      const t = townBuildings(s, r.id);
      if (!t) return null;
      const lineNo = (id: string | null): number => (id ? ['market', 'farm', 'school', 'camp', 'hospital', 'hall'].indexOf(id) : -1);
      // (Release 2, townqueue.ts) Where BUILD cannot be pressed for the builders or the money, the press that queues the
      // line's next level instead, and that level's name; nothing with the switch off or outside his month.
      // (A press of QUEUE queues the level above everything standing, going up and queued in the line, which can be a
      // level above the one the offer describes: its name, level, price and months, and the level it goes up after,
      // so that the map and the town card show what the press queues.)
      const queueOf_ = (line: string): { queue: string; queueLabel: string; queueLevel: number; queueCost: number; queueMonths: number; queueAfter: string } => {
        const me = t.mine ? s.human : null, l = civicLine(line);
        if (!me || !l || !humanUp(s) || onEve(s) || whyNotQueue(s, me, r.id, line) !== null) return { queue: '', queueLabel: '', queueLevel: 0, queueCost: 0, queueMonths: 0, queueAfter: '' };
        const lv = nextQueued(s, me, r.id, line);
        return { queue: `queue:${r.id}:${line}`, queueLabel: l.levels[lv - 1] ?? '', queueLevel: lv, queueCost: shown(l.cost[lv - 1]), queueMonths: l.months[lv - 1], queueAfter: lv > 1 ? l.levels[lv - 2] : '' };
      };
      return {
        town: t.town, mine: t.mine, free: t.free, can: t.offers.filter((o) => o.why === null).length,
        list: t.plots.map((p) => (p.line ? `${p.name}: ${p.level > 0 ? p.label : 'going up'}${p.building && p.level > 0 ? ' (next level going up)' : ''}` : 'Free plot')),
        // The same as things to draw: every plot with what stands on it, and every line that could be built or raised.
        size: t.size,
        plots: t.plots.map((p) => ({ line: p.line ?? '', no: lineNo(p.line), name: p.line ? p.name : 'Free plot', label: p.line ? p.label : '', level: p.level, building: p.building, due: p.building && p.due >= 0 ? turnToDate(p.due).label : '', does: p.does })),
        offers: t.offers.map((o) => ({ line: o.line, no: lineNo(o.line), name: o.name, label: o.label, level: o.level, has: o.has, cost: shown(o.cost), months: o.months, effect: o.effect, blurb: o.blurb, why: !humanUp(s) || onEve(s) ? 'It is not your month.' : o.why ?? '', ...queueOf_(o.line) })),
        // (Release 2, build from the map: the UI director's fix 5) The building the staff would put up here next (the
        // board's pick, civicAdvice), so the province panel can offer it in one press; and what is queued here, in a line.
        best: (() => {
          if (!t.mine || !s.human) return '';
          const rank = civicAdvice(s, s.human).lines;
          const open = t.offers.filter((o) => o.why === null || o.poor || queueOf_(o.line).queue).sort((a, b) => rank.indexOf(a.line) - rank.indexOf(b.line));
          return open[0]?.line ?? '';
        })(),
        queued: (() => {
          const q = t.mine && s.human && townQueueOn(s) ? queuedAt(s, s.human, r.id) : [];
          if (!q.length) return '';
          const head = queueHeads(s, s.human!).find((x) => x.q.region === r.id);
          const wait = !head ? '' : head.after ? ` Goes up after the ${head.after}.` : head.short > 0 ? ` Waits for ${head.short.toLocaleString('en-US')} more.` : ' Goes up at the opening of your next month.';
          return `Queued: ${q.map((x) => (civicLine(x.line)?.levels[x.level - 1] ?? x.line).toLowerCase()).join(', then ')}.${wait}`;
        })(),
      };
    })(),
    // A fallen country's capital: whether it can come back, and whether the player taking this place would free it.
    fallenNote: fallenCapitalAt(s, r.id)?.note ?? '',
    industry: r.fac,
    works: level,
    worksFacing: r.fort?.vs.map((v) => s.nations[v]?.name ?? v) ?? [],
    harbour: r.port,
    capital: r.cap,
    // (Release 2, the Pacific's islands: rulings 173(b) and 179(s).) An island's room in corps, and the sentence that says so.
    island: (() => { const isle = islandOf(s, r); return isle ? { room: isle.room, line: roomSays(s, r) ?? '' } : null; })(),
    // What the province gives whoever holds it each month, as money: by its land, harbour, oil, factories and seat of government.
    yield: (() => {
      const y = provinceYield(s, r);
      return { land: shown(y.land), port: shown(y.port), oil: shown(y.oil), fac: shown(y.fac), capital: shown(y.capital), total: shown(y.total) };
    })(),
    budget: budgeted(s),
    // New corps: what each kind is, what it costs, how long it takes, and whether it can be ordered now.
    // (1.5.2, playtest #29: the price and the yes or no are the rules' own, the arsenal's offer for this province, so a
    // button shown open is never refused and one the treasury can pay for is never shut: the nation's own price, the
    // technology, the men, and whether this province can form up a corps of the kind at all.)
    raise: raiseHere ? (() => {
      const offers = new Map(arsenalOffers(s, id).map((o) => [o.key, o]));
      return (Object.keys(PRODUCTION.builds) as Kind[]).map((kind) => {
        const spec = PRODUCTION.builds[kind];
        const o = offers.get(`corps:${kind}`);
        const price = o?.cost ?? spec.cost;
        const here = !!o && o.at === id;
        const need = needsOf(s, kind);
        const short = r.fac < need ? `${r.name} has not the ${need === 1 ? '1 factory' : `${need} factories`} it needs` : `${r.name} is too steep for tanks to form up`;
        const why = !up ? 'It is not your month.'
          : !o ? 'It cannot be ordered now.'
            : o.poor && n ? `Needs ${shown(price).toLocaleString('en-US')}; the treasury has ${inHand(n.pp).toLocaleString('en-US')}.`
              : o.why ? o.why
                : !here ? `${short}.${o.at >= 0 ? ` Raise it at ${s.regions[o.at].name}.` : ''}` : '';
        // (Release 2, unitcards.ts, behind its switch) Raised round veterans: the corps that would give them, the grade
        // the new corps would start at, and whether it can be (the same yes as RAISE, and a corps that can spare men).
        const vt = vetCadresOn(s) && me ? vetTerms(s, me, kind, id) : null;
        const vetNo = vetCadresOn(s) && me ? whyNoVet(s, me, kind) : null;
        return {
          kind, label: spec.label, divs: spec.divs, cost: shown(price), months: spec.months, blurb: spec.blurb,
          // What the new corps will cost to keep each month once it has arrived (nothing in the scenarios).
          keep: budgeted(s) ? shown(corpsUpkeep(kind, spec.divs, 1)) : 0,
          ok: up && !!o && !o.why && here,
          why,
          // (Release 2, unitcards.ts 'Hand-me-down guns', behind its switch) Old guns of this arm wait in this town's
          // depot: the card's OLD GUNS tag, and its words. Absent where none do.
          ...(handDownOn(s) && me && depotAt(s, me, kind, id) !== null ? { oldGuns: `Old guns wait in the depot here: ${Math.round(HAND_DOWN.off * 100)}% off the next corps of ${ARM_WORDS[kind] ?? 'this arm'}.` } : {}),
          ...(vetCadresOn(s) ? {
            vetOk: up && !!o && !o.why && here && !vetNo && !!vt,
            vetWhy: why || vetNo || '',
            vetFrom: vt?.donor.name ?? '',
            vetGrade: vt ? grade(vt.xp) : '',
          } : {}),
          // (Release 2, unitcards.ts 'Build your own corps', behind its switch) The sizes the card's - and + step through:
          // each with its price, its months and whether it can be ordered here now (the arm's own size is RAISE's own yes).
          ...(ownCorpsOn(s) && me ? {
            sizes: Array.from({ length: SIZES.most - SIZES.least + 1 }, (_, i) => SIZES.least + i).map((d) => {
              const t = sizeTerms(s, me, kind, d);
              const own = d === spec.divs;
              const no = own ? null : whyNoSize(s, me, kind, d, id);
              // (the money and the men are counted for this size by whyNoSize: a reserve too small for the arm's own three
              // divisions may still fill one)
              const arms = o?.why && !o.poor && !o.why.startsWith(NO_MEN) ? o.why : null;
              return {
                // (the old guns in this depot take their share off every size: release 2, 'Hand-me-down guns')
                divs: d, cost: own ? shown(price) : shown(handDownPrice(s, me, kind, id, t?.cost ?? 0)), months: own ? spec.months : t?.months ?? spec.months,
                keep: budgeted(s) ? shown(corpsUpkeep(kind, d, 1)) : 0,
                // (another size's own price is its own yes: the arm's offer being short of money says nothing of it)
                ok: own ? up && !!o && !o.why && here : up && !!o && !arms && here && !no,
                why: own ? why : !up ? 'It is not your month.' : !o ? 'It cannot be ordered now.' : arms ? arms : !here ? `${short}.${o.at >= 0 ? ` Raise it at ${s.regions[o.at].name}.` : ''}` : no ?? '',
              };
            }),
          } : {}),
        };
      });
    })() : [],
    raiseNote: raiseHere ? '' : home ? 'New corps are raised in the home country and sent out by sea.' : '',
    // Fortifications: the next level, if there is one.
    // (fortCost is null off home ground, save a conquered town that has settled: release 2, buildings.ts.)
    fort: cost !== null ? {
      level: level + 1, cost: shown(cost), months: PRODUCTION.fort.months,
      ok: up && !!n && n.pp >= cost,
      why: !up ? 'It is not your month.' : n && n.pp < cost ? `Needs ${shown(cost).toLocaleString('en-US')}; the treasury has ${inHand(n.pp).toLocaleString('en-US')}.` : '',
    } : null,
    ...((book) => ({
      forming: me ? s.nations[me].queue.filter((b) => b.region === r.id).sort((a, b) => a.eta - b.eta).map((b) => orderLine(s, b, book)) : [],
      formingHead: book.find((c) => c.region === r.id && !c.spied)?.summary ?? '',
    }))((() => { try { return ordersBookOf(s); } catch { return []; } })()),
    // (Release 2: the city at a glance.) The AT A GLANCE tab's three shelves and its foot line.
    glance: (() => { try { return glanceShelves(s, r.id); } catch { return null; } })(),
    // What kind of country it is for an army, the rivers on its borders and their bridges, and its railway
    // (all only in the grand campaign, where those rules apply).
    // What can be done to the country itself this month: bridges blown, the railway torn up, engineers set to work.
    // The town as a fortress (Version 54): what it adds to its defenders, and how its siege stands, in plain lines.
    // (The UI director, 18 November 2026: the besieger's name takes its article, "BESIEGED BY THE UNITED STATES"; and `own` says the town is the player's own, the one case in which the head is red.)
    siege: (() => { try { const v = townSiege(s, r.id); return v ? { town: v.town, by: v.by ? theWords(`by ${s.nations[v.by]?.name ?? v.by}`).slice(3) : '', own: !!me && r.ctrl === me, lines: v.lines, inside: v.inside, room: v.room } : null; } catch { return null; } })(),
    // (Version 63) A province cut off from the rest of its country: what its troops live on, and for how long.
    pocket: (() => {
      try {
        const v = pocketAt(s, r.id);
        if (!v) return null;
        const mine = v.nat === s.human, foe = !!s.human && atWar(s, s.human, v.nat);
        const tail = mine ? (v.spent ? ' Break the ring from outside, or attack out of it while the corps can still fight.' : ' Break the ring from outside before the stores are gone.')
          : foe ? (v.spent ? ' An attack now meets hungry troops whose works count for nothing.' : ' Wait, and they starve. Attack, and you meet them at full strength.') : '';
        return {
          title: v.spent ? 'CUT OFF, AND THE STORES ARE SPENT' : `CUT OFF SINCE ${turnToDate(v.since).label.toUpperCase()}  \u00B7  STORES FOR ${v.left} MONTH${v.left === 1 ? '' : 'S'}`,
          text: `${v.text}${tail}`, spent: v.spent, mine,
        };
      } catch { return null; }
    })(),
    // (Version 64) Fieldworks standing empty here, which a corps of the player's side takes over by marching in.
    leftWorks: (() => {
      try {
        const v = fieldworksLeft(s, r.id);
        if (!v) return null;
        const m = Math.round(v.months * 10) / 10;
        return {
          title: `FIELDWORKS STAND EMPTY HERE  \u00B7  ROOM FOR ${v.corps === 1 ? 'ONE CORPS' : `${v.corps} CORPS`}  \u00B7  ${m === 1 ? 'A MONTH' : `${m} MONTHS`} OF WORK`,
          text: 'A corps of yours that marches or rides in takes them over at once and fights from them, as if it had dug them itself. Empty, they lose a month of work every month.',
        };
      } catch { return null; }
    })(),
    // (Version 59) A directive of the war cabinet that names this province: said on its panel, with the months left.
    directive: (() => {
      try {
        const gov = governmentOf(s);
        const d = gov?.directive;
        const pr = (gov as { promise?: { region?: number; town: string; left: number; progress: string } | null } | null)?.promise;
        return [
          d && d.region === r.id ? `The war cabinet's directive: ${d.title}. ${d.left <= 1 ? 'It is due this month.' : `${d.left} months left.`} ${d.progress}` : '',
          pr && pr.region === r.id ? `Your word to the cabinet: ${pr.town} ${pr.left <= 1 ? 'this month' : `within ${pr.left} months`}. ${pr.progress}` : '',
        ].filter(Boolean).join('\n');
      } catch { return ''; }
    })(),
    // The places of the province that are prizes of their own (Version 56), in plain lines.
    places: placesOf(s, r.id),
    jobs: (() => {
      const out: { key: string; label: string; detail: string; ok: boolean; why: string }[] = [];
      if (!me) return out;
      // A siege's own orders: the assault, the garrison's sortie, and corps into the town or out of it.
      try {
        const v = townSiege(s, r.id);
        if (v) {
          const odds = (o: { exact: boolean; odds: number; lo: number; hi: number; chance: number } | null): string => !o ? ''
            : ` The staff put the odds at ${o.exact ? o.odds.toFixed(1) : `${o.lo.toFixed(1)} to ${o.hi.toFixed(1)}`} to 1, about ${Math.round(o.chance * 100)} chances in a hundred.`;
          if (v.by === me) {
            const why = whyNotStormTown(s, r.id);
            out.push({ key: 'storm', label: `Storm ${v.town}`, detail: `An assault on the town itself, once a month. It costs more men than a fight in the open.${odds(stormOutlook(s, r.id))}`, ok: why === null, why: why ?? '' });
          }
          if (v.holder === me && v.by) {
            const why = whyNotSallyOut(s, r.id);
            out.push({ key: 'sally', label: `Sally out from ${v.town}`, detail: `The garrison comes out against the army round the town: win, and the siege is raised.${odds(sallyOutlook(s, r.id))}`, ok: why === null, why: why ?? '' });
          }
          for (const c of s.corps) {
            if (c.dead || c.nat !== me || c.reg !== r.id || c.kind === 'fort') continue;
            if ((c as { town?: unknown }).town) {
              const why = whyNotLeaveTown(s, c);
              out.push({ key: `field:${c.id}`, label: `${c.name}: take the field`, detail: `It leaves ${v.town} and stands in the open country of the province again.`, ok: why === null, why: why ?? '' });
            } else if (r.ctrl === me || allied(s, r.ctrl, me)) {
              const why = whyNotGarrisonTown(s, c);
              out.push({ key: `garrison:${c.id}`, label: `${c.name}: into ${v.town}`, detail: `It goes into the town as its garrison: it fights much stronger behind the walls, and holds the province while the town holds.`, ok: why === null, why: why ?? '' });
            }
          }
        }
      } catch { /* a campaign from history has no sieges */ }
      // A reconnaissance flight over ground that is not the player's: one press, by the group the staff would send.
      if (!allied(s, r.ctrl, me)) {
        try {
          const plan = weighRaid(s, 'recon', r.id);
          if (plan.picked.length) {
            const group = s.airFleets.find((f) => f.id === plan.picked[0]);
            out.push({ key: `recon:${plan.picked[0]}`, label: 'Send a reconnaissance flight', detail: `${group?.name ?? 'An air group'} photographs ${placeName(r.name)}: every army here and beside it is seen whole and identified until the month ends. ${plan.effects[0] ?? ''}`.trim(), ok: up && !plan.why, why: plan.why ?? (up ? '' : 'It is not your month.') });
          }
        } catch { /* the air war as its own game is the grand campaign's alone */ }
      }
      // A corps of a sea power standing in a foreign port can be lifted off by sea, as from the beaches of Dunkirk.
      const N = s.nations[me];
      if (N?.seaSupply && r.port && r.owner !== me && N.capital >= 0) {
        for (const c of s.corps) {
          if (c.dead || c.nat !== me || c.reg !== r.id || c.kind === 'fort') continue;
          const open = seaOpenAt(s, me, r);
          const can = up && canOrder(s, c) && open;
          out.push({ key: `evac:${c.id}`, label: `Lift ${c.name} off by sea`, detail: 'Taken off from the port to a haven or home. It leaves a quarter of its strength and its order behind, and can do no more this month.', ok: can, why: can ? '' : !up ? 'It is not your month.' : !open ? 'The enemy holds the sea off this port.' : 'That corps cannot be given orders now.' });
        }
      }
      // (Damaged cities) Repair the town, or take back this month's repair.
      const ruin = repairView(s, r.id);
      if (ruin && ruin.holder === me) {
        if (ruin.undo && ruin.damage <= 0) out.push({ key: 'unrepair', label: `Take back the repair of ${ruin.town}`, detail: 'Repaired this month. Taken back, the town is as it was and the money comes back.', ok: up, why: up ? '' : 'It is not your month.' });
        else out.push({ key: 'repair', label: `Repair ${ruin.town} \u00B7 ${moneyWords(ruin.cost)}`, detail: `${ruin.pct}% of the town lies in ruins: it pays ${moneyWords(ruin.lost)} a month less. Paid and done at once; it pays for itself in ${monthsWords(ruin.months)}.`, ok: up && ruin.why === null, why: !up ? 'It is not your month.' : ruin.why ?? '' });
      }
      // (Release 2; Brian 22 December 2026, "go") Squeeze an occupied province or ease off it, and a weather post on its coast.
      out.push(...landJobs(s, r, up));
      // (Release 2; Brian 23 December 2026, "keep going") Bread for its angry people, and an army's order to wait for a storm taken back.
      out.push(...stormBreadJobs(s, r, up));
      if (!groundRules(s)) return out;
      for (const n of riverNotes(s, r.id)) {
        if (n.down) continue;
        const why = whyNotBlowBridges(s, r.id, n.far);
        out.push({ key: `blow:${n.far}`, label: `Blow the bridges over the ${n.river}`, detail: `Toward ${s.regions[n.far].name}. Wheels and tracks cannot cross until engineers rebuild them.`, ok: why === null, why: why ?? '' });
      }
      const rail = railNote(s, r.id);
      if (rail && rail.line && !rail.cut) {
        const why = whyNotCutRailway(s, r.id);
        out.push({ key: 'cutrail', label: 'Tear up the railway', detail: 'No trains run through here, for either side, until engineers relay it.', ok: why === null, why: why ?? '' });
      }
      // (Version 56) Wreck a prize the player's troops hold, and scorched earth for the province and the nation.
      out.push(...placeJobs(s, r.id));
      // (Version 60) Call your shot: an enemy town within reach can be promised to the cabinet from its own panel.
      try {
        if (r.ctrl !== me && governmentOf(s)?.mine && whyNotOrderPromise(s) === null) {
          for (const months of [2, 3, 4, 6]) {
            if (whyNotOrderPromise(s, r.id, months) !== null) continue;
            const terms = promiseTermsOf(s, r.id, months);
            if (terms) out.push({ key: `promise:${months}`, label: `Promise ${terms.town} to the cabinet in ${months} months`, detail: terms.text, ok: up, why: up ? '' : 'It is not your month.' });
          }
        }
      } catch { /* no cabinet in this game */ }
      for (const c of s.corps) {
        if (c.dead || c.nat !== me || c.reg !== r.id || c.kind !== 'eng') continue;
        if (c.job) {
          out.push({ key: `stop:${c.id}`, label: `${c.name}: stop work`, detail: jobLine(s, c), ok: up, why: up ? '' : 'It is not your month.' });
          continue;
        }
        for (const job of engineerJobs(s, c)) {
          out.push({ key: `job:${c.id}:${job.key}`, label: `${c.name}: ${job.label}`, detail: job.blurb, ok: up && !job.why, why: job.why ?? (up ? '' : 'It is not your month.') });
        }
      }
      return out;
    })(),
    country: (() => {
      const lines: string[] = [];
      const says = groundSays(s, r);
      // (Release 2, squeeze.ts) How his occupied people take it, or his own under an occupier.
      const anger = angerLine(s, r);
      // (the UI director's HUD read, 22 November: the ground's line ends with a full stop like the lines under it; the
      // rules keep it without one, for the browser's heading and the odds table's value)
      if (says) lines.push(/[.!?]$/.test(says) ? says : `${says}.`);
      if (anger) lines.push(anger);
      // (Release 2, stormwait.ts and bread.ts) An army that hides here or waits to attack here; a neutral that goes hungry.
      for (const said of [stormLine(s, r), hungerLine(s, r)]) if (said) lines.push(said);
      // (Release 2, takenheld.ts) His own ground with nobody near it, and when it is lost.
      const thin = takenCard(s, r);
      if (thin) lines.push(thin);
      // (Damaged cities) Only where the player could know it: his own side's town, or one he has eyes on.
      const ruin = repairView(s, r.id);
      if (ruin && ruin.damage > 0 && (!me || allied(s, r.ctrl, me) || sight(s)[r.id] > 0)) lines.push(`${ruin.town} is ${ruin.pct}% in ruins${ruin.hit ? ', hit this month' : ''}: it pays ${r.ctrl === me ? 'you' : 'its holder'} that much less until it is repaired.`);
      for (const n of riverNotes(s, r.id)) {
        lines.push(`The ${n.river} lies toward ${s.regions[n.far].name}: ${n.down ? 'the bridges are down' : 'the bridges stand'}.`);
      }
      const rail = railNote(s, r.id);
      if (rail) {
        const hasty = (rail as { hasty?: number }).hasty ?? 0;
        lines.push(rail.line ? (rail.cut ? (hasty > 0 ? `The railway here is cut: torn up in haste, the railwaymen will have it running in about ${hasty === 1 ? 'a month' : `${hasty} months`}.` : 'The railway here is cut: it stays cut until engineers relay it.') : 'A railway runs through here.')
          : rail.road > 0 ? `No railway: ${rail.road} province${rail.road === 1 ? '' : 's'} of road from the railhead.` : 'No railway.');
        // (Version 83.1, ruling 125: the guns that guard the line, and the order the railway's row offers, in the rules' own words.)
        const guard = rail.line ? guardSays(s, r.id) : null;
        if (guard) {
          lines.push(guard.line);
          if (guard.order) lines.push(`${guard.order.head}: ${guard.order.text} \u00B7 ${inHand(guard.order.cost).toLocaleString('en-US')} \u00B7 ${guard.order.months} month${guard.order.months === 1 ? '' : 's'}${guard.order.why ? `. ${guard.order.why}` : ''}`);
        }
        if (rail.ruined > 0) lines.push(`${rail.factories === 1 ? 'Its one factory lies' : `${rail.ruined} of its ${rail.factories} factories ${rail.ruined === 1 ? 'lies' : 'lie'}`} in ruins from bombing.`);
      }
      return lines;
    })(),
  };
}

// ---- Prizes outside the town, and scorched earth (Version 56) ----------------------------------
const WRECK_WORD: Record<PrizeKind, string> = { oil: 'Fire the wells', works: 'Blow up the works', airfield: 'Plough up the airfield', harbour: 'Block the harbour', junction: 'Blow the junction' };
const WRECKED_WORD: Record<PrizeKind, string> = { oil: 'The wells are fired.', works: 'The works are blown up.', airfield: 'The airfield is ploughed up.', harbour: 'The harbour is blocked.', junction: 'The junction is blown.' };
const POLICY_WORD: Record<ScorchPolicy, string> = { never: 'never', conquered: 'on conquered ground', everywhere: 'everywhere' };
const wreckTip = (k: PrizeKind): string => (k === 'junction'
  ? 'One corps spends its month on it. No train runs through for either side until engineers relay the line.'
  : `One corps spends its month on it, engineers for choice. Nobody has the use of it for ${PRIZES.wreck[k]} months, you included.`);

/**
 * The places of a province that are prizes of their own: its oilfield, factory district, airfield, harbour and
 * great rail junction, each with who holds it and how it stands, and what the player's troops do if they are
 * driven off. In plain lines for the province panel; null where there are none (and outside the grand campaign).
 */
function placesOf(s: Game, region: number): { head: string; lines: string[]; seized: boolean; burns: boolean } | null {
  let v: ReturnType<typeof prizesOf> = null;
  try { v = prizesOf(s, region); } catch { return null; }
  if (!v || !v.prizes.length) return null;
  const r = s.regions[region];
  const me = s.human;
  const town = townSiege(s, region)?.town ?? r.name;
  const under = v.prizes.some((p) => p.holder !== r.ctrl);
  const lines: string[] = [];
  if (under) lines.push(`The army round ${town} holds what lies outside its walls, and has the use of it after a month.`);
  for (const p of v.prizes) {
    const held = p.holder !== r.ctrl ? ` Held by ${theName(s, p.holder)}.` : '';
    // (where the detail already says which side of the walls it lies, it is not said twice)
    const where = /inside|outside/.test(p.detail) ? '' : p.inside ? ' (inside the defences)' : ' (outside the walls)';
    lines.push(`${p.name}${where}: ${p.detail}. ${p.state}${held}`);
  }
  const mine = !!me && s.nations[me].alive && (r.ctrl === me || v.prizes.some((p) => p.holder === me));
  if (mine) {
    const odds = Math.round(PRIZES.burn.chance * 100);
    lines.push(`If your troops are driven off ${r.name}: ${v.burns
      ? `they burn what they hold as they go (each place about ${odds} times in 100; a burned place is out of use for ${PRIZES.burn.months.airfield} to ${PRIZES.burn.months.oil} months, whoever holds it).`
      : 'they leave everything whole, for the enemy to use.'} ${v.order ? 'That is your order for this province.' : `That follows your scorched earth policy: ${POLICY_WORD[v.policy]}.`}`);
  }
  return { head: 'PLACES OF THEIR OWN', lines, seized: under, burns: v.burns };
}

/** The orders a province offers over its prizes: wreck one the player's troops hold, and scorched earth. */
function placeJobs(s: Game, region: number): { key: string; label: string; detail: string; ok: boolean; why: string }[] {
  const out: { key: string; label: string; detail: string; ok: boolean; why: string }[] = [];
  const me = s.human;
  if (!me || !s.nations[me]?.alive) return out;
  let v: ReturnType<typeof prizesOf> = null;
  try { v = prizesOf(s, region); } catch { return out; }
  if (!v) return out;
  const r = s.regions[region];
  const up = humanUp(s) && !onEve(s);
  for (const p of v.prizes) {
    if (p.holder !== me || p.out > 0) continue;
    const why = up ? whyNotWreckPrize(s, region, p.kind) : 'It is not your month.';
    out.push({ key: `wreck:${p.kind}`, label: `${WRECK_WORD[p.kind]}`, detail: `${p.name}. ${wreckTip(p.kind)}`, ok: why === null, why: why ?? '' });
  }
  if (r.ctrl === me || v.prizes.some((p) => p.holder === me)) {
    const why = up ? whyNotBurnOrder(s, region) : 'It is not your month.';
    // (only the orders that would change something are offered: the one in force is told in the panel's own lines)
    const seg = (val: number, label: string, detail: string): void => { if (v!.order !== val) out.push({ key: `burn:${val}`, label, detail, ok: why === null, why: why ?? '' }); };
    seg(1, `If ${r.name} is lost: burn it`, 'Scorched earth here, whatever your policy says.');
    seg(-1, `If ${r.name} is lost: leave it whole`, 'Nothing is burned here, whatever your policy says.');
    seg(0, `If ${r.name} is lost: follow the policy`, `This province follows your scorched earth policy again: ${POLICY_WORD[v.policy]}.`);
    const pol = (pp: ScorchPolicy, label: string, detail: string): void => { if (v!.policy !== pp) out.push({ key: `scorch:${pp}`, label, detail, ok: up, why: up ? '' : 'It is not your month.' }); };
    pol('never', 'Scorched earth policy: never', 'For every province without an order of its own: your troops burn nothing they leave.');
    pol('conquered', 'Scorched earth policy: conquered ground', 'For every province without an order of its own: your troops burn what they leave on ground that is not your own or an ally\'s.');
    pol('everywhere', 'Scorched earth policy: everywhere', 'For every province without an order of its own: your troops burn what they leave, at home too.');
  }
  return out;
}

/** The wreck order the player has been asked to confirm: province, kind and month. */
let wreckAsked = '';
/** The appointment or decree the player has been asked to confirm, and the month. */
let cabinetAsked = '';
/** The fleet the player has been asked to confirm scuttling (release 2, the far chart): the game, the order and the month. */
let scuttleAsked = '';
/** (Release 2, the far chart) Why a fleet waiting at sea with no harbour it can reach is not turned back, and what he can do. */
const ADRIFT_PICK = 'It has no harbour to turn back to: pick a harbour open to it on the map once one opens, or scuttle it.';
/** The page of the cabinet room that is open (Version 62): its business, the ministers, the decrees or the minutes. Back to its business as each month opens. */
let cabinetTab: 'now' | 'table' | 'decrees' | 'minutes' = 'now';
let cabinetTabTurn = -1;

/** Carries out one of the works a province offers (see province().jobs). */
function work(key: string, region: number) {
  const s = game();
  const [what, a, b] = key.split(':');
  let ok = false;
  let note = 'That cannot be done now.';
  const flies: Flight[] = [];
  if (what === 'blow') {
    ok = orderBlowBridges(s, region, Number(a));
    if (ok) note = 'The bridges are blown.';
  } else if (what === 'cutrail') {
    ok = orderCutRailway(s, region);
    if (ok) note = 'The railway is torn up.';
  } else if (what === 'job') {
    const c = s.corps.find((x) => x.id === Number(a));
    ok = !!c && orderEngineers(s, c, b as JobKind);
    if (ok && c) note = jobLine(s, c) + '.';
  } else if (what === 'stop') {
    const c = s.corps.find((x) => x.id === Number(a));
    ok = !!c && orderStopWork(s, c);
    if (ok) note = 'The engineers are taken off their work.';
  } else if (what === 'evac') {
    const c = s.corps.find((x) => x.id === Number(a));
    const h0 = s.headlines.length;
    ok = !!c && orderEvacuate(s, c);
    if (ok && c) note = s.headlines.slice(h0).map((h) => h.text).join(' ') || `${c.name} is lifted off by sea to ${s.regions[c.reg].name}.`;
  } else if (what === 'storm' || what === 'sally') {
    const why = what === 'storm' ? whyNotStormTown(s, region) : whyNotSallyOut(s, region);
    const report = why ? null : what === 'storm' ? orderStorm(s, region) : orderSally(s, region);
    ok = !!report;
    note = report ? battleNote(s, report) : why ?? note;
  } else if (what === 'garrison' || what === 'field') {
    const c = s.corps.find((x) => x.id === Number(a));
    const why = !c ? 'That corps is not there.' : what === 'garrison' ? whyNotGarrisonTown(s, c) : whyNotLeaveTown(s, c);
    ok = !!c && !why && (what === 'garrison' ? orderGarrison(s, c) : orderTakeField(s, c));
    const town = townSiege(s, region)?.town ?? s.regions[region]?.name ?? 'the town';
    note = ok && c ? (what === 'garrison' ? `${c.name} goes into ${town} as its garrison.` : `${c.name} leaves ${town} and takes the field.`) : why ?? note;
  } else if (what === 'promise') {
    // (Version 60) The player's word to the cabinet, given from the town's own panel: asked twice.
    const months = Number(a);
    const why = whyNotOrderPromise(s, region, months);
    const terms = why ? null : promiseTermsOf(s, region, months);
    const asking = `promise:${region}:${months}:${s.turn}`;
    if (!why && terms && wreckAsked !== asking) {
      wreckAsked = asking;
      return { ok: false, note: `Promise ${terms.town} to the cabinet within ${months} months? ${terms.bandName}: kept, ${terms.reward}; broken, its trust falls ${terms.price}. Press it again to give your word.`, flies, view: view() };
    }
    wreckAsked = '';
    ok = !why && orderPromise(s, region, months);
    note = ok ? `Your word is given: ${terms?.town ?? 'the town'} by the end of ${terms ? turnToDate(terms.due).label : 'the time named'}.` : why ?? note;
  } else if (what === 'wreck') {
    const kind = a as PrizeKind;
    const why = whyNotWreckPrize(s, region, kind);
    // (it cannot be undone, so it is asked twice: the first press says what it will cost, the second does it)
    const asking = `${region}:${kind}:${s.turn}`;
    if (!why && wreckAsked !== asking) {
      wreckAsked = asking;
      const place = prizesOf(s, region)?.prizes.find((x) => x.kind === kind)?.name ?? 'It';
      return { ok: false, note: `${WRECK_WORD[kind]} at ${s.regions[region]?.name ?? 'this place'}? ${place} cannot be un-wrecked: ${kind === 'junction' ? 'no train runs through, for either side, until engineers relay the line' : `nobody has the use of it for ${PRIZES.wreck[kind as Exclude<PrizeKind, 'junction'>]} months, you included`}. Press it again to give the order.`, flies, view: view() };
    }
    wreckAsked = '';
    ok = !why && orderWreck(s, region, kind);
    note = ok ? `${WRECKED_WORD[kind] ?? 'It is wrecked.'} ${kind === 'junction' ? 'No train runs through until engineers relay the line.' : `Nobody has the use of it for ${PRIZES.wreck[kind as Exclude<PrizeKind, 'junction'>]} months.`}` : why ?? note;
  } else if (what === 'burn') {
    const why = whyNotBurnOrder(s, region);
    ok = !why && orderBurn(s, region, Number(a));
    const name = s.regions[region]?.name ?? 'the province';
    note = ok ? (Number(a) === 1 ? `If ${name} is lost, your troops burn what they hold as they go.` : Number(a) === -1 ? `If ${name} is lost, your troops leave it whole.` : `${name} follows your scorched earth policy again.`) : why ?? note;
  } else if (what === 'scorch') {
    ok = orderScorchPolicy(s, a as ScorchPolicy);
    if (ok) note = `Scorched earth policy: ${POLICY_WORD[a as ScorchPolicy] ?? a}. A province's own order still overrides it.`;
  } else if (what === 'squeeze' || what === 'ease' || what === 'wxpost') {
    // (Release 2, sky-land-pages.ts) From the province's own card, as from their rooms.
    const done = skyLandAct(s, what === 'wxpost' ? ['wx', 'build', 'post', String(region)] : ['land', what === 'squeeze' ? 'take' : 'ease', String(region)], humanUp(s) && !onEve(s));
    ok = !!done?.ok;
    note = done?.note ?? note;
  } else if (what === 'bread' || what === 'nobread' || what === 'nowait') {
    // (Release 2, storm-bread-pages.ts) From the province's own card, as from their rooms.
    const done = stormBreadAct(s, what === 'nowait' ? ['stormwait', 'stop', String(region)] : what === 'bread' ? ['bread', 'land', String(region)] : ['bread', 'stop', 'land', String(region)], humanUp(s) && !onEve(s));
    ok = !!done?.ok;
    note = done?.note ?? note;
  } else if (what === 'repair' || what === 'unrepair') {
    // (Damaged cities) Paid and done at once; taken back in its month with the money.
    const v = repairView(s, region);
    try { ok = what === 'repair' ? !!repairCalls.order?.(s, region) : !!repairCalls.undo?.(s, region); } catch { ok = false; }
    note = ok ? (what === 'repair' ? `${v?.town ?? 'The town'} is repaired for ${moneyWords(v?.cost ?? 0)}: it pays in full again from this month.` : `The repair of ${v?.town ?? 'the town'} is taken back, and the money with it.`) : v?.why ?? note;
  } else if (what === 'recon') {
    const group = s.airFleets.find((f) => f.id === Number(a));
    const flown = sendScout(s, Number(a), region);
    ok = flown.ok;
    note = flown.text || (ok ? 'The flight is back with its photographs.' : 'No flight can be sent there now.');
    // The flight is seen to go out and come back: a few fighters from the group's own airfield.
    if (ok && group && s.regions[region]) flies.push({ from: group.base, x: s.regions[region].x, y: s.regions[region].y, nat: group.nat, bombers: false, escort: false, region: -1, aa: 0, meet: '', meetFrom: -1, loss: 0 });
  }
  return { ok, note, flies, view: view() };
}

interface ForceOption { key: string; label: string; detail: string; ok: boolean; why: string }

/**
 * A fleet or an air fleet, for the panel that opens when it is clicked: what it is, where it is and what it
 * is doing, and (when it is the player's and it is his month) the orders it can be given.
 */
function force(kind: string, id: number) {
  const s = game();
  const up = humanUp(s) && !onEve(s);
  const notNow = up ? '' : 'It is not your month.';
  const options: ForceOption[] = [];
  if (kind === 'fleet') {
    const f = s.fleets.find((x) => x.id === id);
    if (!f) return null;
    const seen = fleetsInSight(s).find((x) => x.id === id);
    if (!seen) return null;
    if (seen.known !== 'exact') {
      const where = seen.atSea ? `In the ${s.seas[f.zone]?.name ?? 'sea'}` : 'In harbour';
      return { name: seen.name, nat: f.nat, mine: false, lines: [`${seen.size}, not identified. ${where}.`, 'A report and no more: its ships are not counted. Search this sea from the air, or with a carrier\'s aircraft, to find out what it is.'], options: [] };
    }
    const parts: string[] = [];
    const count = (n: number, one: string, many: string) => { if (n > 0) parts.push(`${n} ${n === 1 ? one : many}`); };
    count(f.ships.bb, 'battleship', 'battleships');
    count(f.ships.cv, 'carrier', 'carriers');
    count(f.ships.ca, 'cruiser', 'cruisers');
    count(f.ships.dd, 'destroyer', 'destroyers');
    count(f.ships.ss, 'submarine', 'submarines');
    const sea = s.seas[f.zone]?.name ?? 'the sea';
    const doing = `${fleetView(s, f.id)?.doing ?? (f.stance === 'port' ? `In harbour at ${f.port}` : f.stance === 'raid' ? `Raiding shipping in the ${sea}` : `On patrol in the ${sea}`)}.`;
    const mine = f.nat === s.human;
    // (Release 2, the far chart: a fleet in passage to a new base offers no sea, and its order to harbour turns it back.)
    const passage = f.stance === 'passage' && f.passage ? { from: f.passage.fromPort } : null;
    if (mine && passage) {
      // (Waiting at sea with no harbour it can reach, it has none to turn back to: the fourth review, 12.)
      const lost = adrift(f);
      options.push({ key: `fleet:${id}:${f.home}:port`, label: `Turn back to ${passage.from}`, detail: 'Back to the harbour it left, steamed from where it is: within its reach it is in this month, beyond it in passage again.', ok: up && !lost, why: lost ? ADRIFT_PICK : notNow });
    } else if (mine) {
      // (1.5.1; the playtester, 25 November) A fleet sent at the enemy this month stays where the battle left it: its
      // seas and its harbour are shown, refused, with the reason, and not offered only to be turned down.
      const held = heldWhy(s, f);
      // (1.5.2) Cut off at sea beyond a shut strait, it can go to no sea in its reach: only to a harbour on its side.
      const cut = cutOff(s, f), haven = cut ? harbourFor(s, f) : null;
      const reach = cut ? [] : fleetReach(s, f).slice().sort((a, b) => (a === f.zone ? -1 : b === f.zone ? 1 : 0));
      for (const z of reach) {
        const here = f.zone === z && f.stance === 'patrol';
        options.push({ key: `fleet:${id}:${z}:patrol`, label: `Patrol the ${s.seas[z].name}`, detail: 'Seeks out enemy warships there and guards the convoys.', ok: up && !here && !held, why: here ? 'It is doing so now.' : notNow || held });
      }
      for (const z of reach) {
        const here = f.zone === z && f.stance === 'raid';
        options.push({ key: `fleet:${id}:${z}:raid`, label: `Raid shipping in the ${s.seas[z].name}`, detail: 'Goes for merchant ships and avoids a fight with the enemy fleet.', ok: up && !here && !held, why: here ? 'It is doing so now.' : notNow || held });
      }
      options.push({ key: `fleet:${id}:${f.home}:port`, label: `Return to harbour at ${haven?.name ?? f.port}`,
        detail: cut && haven ? (haven.id === f.base ? `It is cut off beyond a shut strait: it comes in to ${haven.name} on its own side, and keeps its base there.` : `It is cut off beyond a shut strait: it makes for ${haven.name}, the nearest friendly harbour it can reach, which becomes its base.`) : 'Safe from the enemy fleet, and takes no part at sea.',
        ok: up && f.stance !== 'port' && !held && (!cut || !!haven),
        why: f.stance === 'port' ? 'It is in harbour now.' : notNow || held || (cut && !haven ? 'It is cut off beyond a shut strait, and no friendly harbour on its side can take it.' : '') });
    }
    if (mine) {
      if (staffRunsDesk(s, 'navy') && fleetKeptByHand(s, id)) options.push({ key: `fleet:${id}:staff`, label: 'Hand it back to your admirals', detail: HAND_BACK_TIP, ok: up, why: notNow });
      // (Release 2, taskforce.ts) Its job made a standing order, or the standing order taken down.
      if (taskForceOn(s)) {
        if (f.task) options.push({ key: `fleet:${id}:untask`, label: 'Release the task force', detail: RELEASE_TIP, ok: up, why: notNow });
        else { const why = whyNotTaskForce(s, id); options.push({ key: `fleet:${id}:task`, label: 'Make it a task force', detail: TASK_TIP, ok: up && !why, why: why ?? notNow }); }
      }
    }
    const who = mine ? whoSails(s, id) : '';
    const task = mine ? taskLine(s, f) : '';
    const why = mine ? fleetWhyNow(s, f) : '';
    // (Release 2, shadow.ts) What it shadows and where that is.
    const shadow = mine ? shadowLine(s, f) : '';
    // (Release 2, mines.ts and heavyseas.ts) Enemy mines where it sails, and a gale over its sea.
    const mined = mine ? mineLine(s, f) : '';
    const gale = mine ? galeLine(s, f) : '';
    // (1.5.2) A cut-off fleet's own card says so for as long as it is (the DD, 25 Nov 04:05Z).
    const cut = mine ? cutOffLine(s, f) : '';
    return { name: f.name, nat: f.nat, mine, lines: [parts.join(', ') || 'No ships left', doing, ...(cut ? [cut] : []), ...(mine && passage ? [passageWhy(s, f)] : []), ...(mine && struckLine(s, f) ? [struckLine(s, f)] : []), ...(shadow ? [shadow] : []), ...(mined ? [mined] : []), ...(gale ? [gale] : []), ...(why ? [why] : []), ...(task ? [task] : []), ...(who ? [who] : [])], options };
  }
  const f = s.airFleets.find((x) => x.id === id);
  if (!f) return null;
  const base = s.regions[f.base];
  // (A strike on shipping and a sea patrol against submarines are aimed at a sea; every other mission at a province.)
  const targetName = (m: AirMission, t: number) => (m === 'strike' || m === 'seapatrol' ? `the ${s.seas[t]?.name ?? 'sea'}` : s.regions[t]?.name ?? '');
  const doing = `${MISSION[f.mission].label}${f.target >= 0 ? `: ${targetName(f.mission, f.target)}` : ''}.`;
  const mine = f.nat === s.human;
  if (mine) {
    for (const m of ['support', 'rest'] as AirMission[]) {
      options.push({ key: `air:${id}:${m}:-1`, label: MISSION[m].label, detail: MISSION[m].what, ok: up && f.mission !== m, why: f.mission === m ? 'It is doing so now.' : notNow });
    }
    const far = (m: AirMission, t: number) => {
      const p = m === 'strike' ? s.seas[t] : s.regions[t];
      return Math.hypot(p.x - base.x, p.y - base.y);
    };
    for (const m of ['superiority', 'bomb', 'night', 'strike'] as AirMission[]) {
      const targets = airTargets(s, f, m).sort((a, b) => far(m, a) - far(m, b)).slice(0, m === 'strike' ? 3 : 5);
      for (const t of targets) {
        const now = f.mission === m && f.target === t;
        options.push({ key: `air:${id}:${m}:${t}`, label: `${MISSION[m].label}: ${targetName(m, t)}`, detail: MISSION[m].what, ok: up && !now, why: now ? 'It is doing so now.' : notNow });
      }
    }
    // (85.1: the player's list is moveTargets, as in the browser: the far islands of the wider world by sea included. airBases is the staffs'.)
    const bases = moveTargets(s, f).sort((a, b) => Math.hypot(a.x - base.x, a.y - base.y) - Math.hypot(b.x - base.x, b.y - base.y)).slice(0, 5);
    for (const r of bases) {
      options.push({ key: `airbase:${id}:${r.id}`, label: `Move to airfields in ${r.name}`, detail: overOcean(s, f, r) ? SHIP_AIR_TIP : 'Settling in costs it some readiness for a month.', ok: up, why: notNow });
    }
  }
  return {
    name: f.name, nat: f.nat, mine,
    lines: [`${Math.round(f.ftr)} fighters, ${Math.round(f.bmr)} bombers`, `Based in ${base ? placeName(base.name) : 'the field'}.`, doing], options,
  };
}

/**
 * (1.5.1; the playtester, 25 November 2026) A fleet sent at the enemy this month stays where the battle left it until
 * next month (turn.ts refuses its sailing, harbour, new base and escort orders). Its panel and its page show those
 * orders dimmed with the reason, and an order sent from the map anyway is answered with it, in the rules' own words
 * (fleetOptions().held), not "That order cannot be given now." The map's ring is left as it was: its tip over a sea
 * already gives the reason (FleetHand.Held), and a right-click there comes here for the answer.
 */
function heldWhy(s: Game, f: { id: number; nat: string; attacked?: number }): string {
  return f.nat === s.human && f.attacked === s.turn ? fleetOptions(s, f.id)?.held ?? '' : '';
}
function heldWhyId(s: Game, id: number): string {
  const f = s.fleets.find((x) => x.id === id);
  return f ? heldWhy(s, f) : '';
}
/** (1.5.2) Why one of the player's fleets was refused an order: held where this month's battle left it, or cut off beyond a shut strait (its card's line). Empty for neither. */
function fleetWhyId(s: Game, id: number): string {
  const f = s.fleets.find((x) => x.id === id);
  return !f || f.nat !== s.human ? '' : heldWhy(s, f) || cutOffLine(s, f);
}

/**
 * (The Pacific playtest of 24 December 2026: "Patrolling the North Pacific" over "so it waits in harbour".) The
 * admirals' reason for a fleet this month (fleetwhy.ts), where it still fits what the fleet is doing. A reason that
 * left it in harbour or moved its base ("so it waits in harbour", "it withdraws to Santa Barbara") was overtaken where
 * a later order of the same month sent the fleet to sea: it is then not said, and the page's head says where it is.
 */
function fleetWhyNow(s: Game, f: Game['fleets'][number]): string {
  const why = fleetWhy(s, f);
  return why && /in harbour|its base to|withdraws to/.test(why) && f.stance !== 'port' && f.stance !== 'passage' ? '' : why;
}

/**
 * (1.5.1; Brian, 24 November 2026 18:32Z: "when i move my navy they go right back to where they were before the next
 * turn") Who sails one of the player's fleets while his admirals run the navy: a line for its panel and its page. Empty
 * where he runs the navy himself, when every fleet is his anyway.
 */
function whoSails(s: Game, id: number): string {
  if (!staffRunsDesk(s, 'navy')) return '';
  return fleetKeptByHand(s, id)
    ? 'Under your own orders: your admirals leave it to you, wherever it is.'
    : 'Your admirals sail it each month. Give it an order yourself and it stays where you send it.';
}
const HAND_BACK_TIP = 'Your admirals sail it again from next month, with the rest of the navy.';
// (Release 2, taskforce.ts)
const TASK_TIP = 'Its job now becomes its standing order: each month it comes into harbour to refit when worn, and goes back to the job when fit, until you give it another order.';
const RELEASE_TIP = 'It stays where it is, under your orders, with no standing job.';

/** Gives a fleet or an air fleet one of the orders its panel offered. */
function forceOrder(key: string) {
  const s = game();
  const [what, id, a, b] = key.split(':');
  let ok = false;
  // (The panel's 'fleet:<id>:staff' hands a fleet back to the admirals: the map sends every 'fleet:' key here.)
  if (what === 'fleet' && a === 'staff') ok = handBackFleet(s, Number(id));
  // (Release 2, taskforce.ts) 'fleet:<id>:task' and 'fleet:<id>:untask' from the panel.
  else if (what === 'fleet' && a === 'task') ok = orderTaskForce(s, Number(id));
  else if (what === 'fleet' && a === 'untask') ok = releaseTaskForce(s, Number(id));
  else if (what === 'fleet') ok = orderFleet(s, Number(id), Number(a), b as Stance);
  else if (what === 'fleetbase') ok = orderRebase(s, Number(id), Number(a));
  else if (what === 'air') ok = orderAir(s, Number(id), a as AirMission, Number(b));
  else if (what === 'airbase') ok = orderAirBase(s, Number(id), Number(a));
  return { ok, note: ok ? 'The order is given.' : (((what === 'fleet' && a !== 'staff') || what === 'fleetbase') && fleetWhyId(s, Number(id))) || 'That order cannot be given now.', view: view() };
}

/** Every province's chief town with what the province pays a month and how that ranks (0 to 5), for the map's labels and its wealth view. */
function townsList() {
  const s = game();
  return { towns: townsOfMap(s).map((t) => ({ region: t.region, name: t.name, province: t.province, size: t.size, worth: t.worth, rank: t.rank, signs: t.signs })) };
}

/** Asks every ally's corps in a province that can to march with the player's army there. */
function joinArmyAt(region: number) {
  const s = game();
  const n = orderJoinAll(s, region);
  const why = n ? '' : joinOffers(s, region).map((o) => o.why).find(Boolean) ?? 'No ally\'s corps here can join.';
  return { ok: n > 0, note: n ? `${n} allied corps ${n === 1 ? 'marches' : 'march'} with your army: ${n === 1 ? 'it takes' : 'they take'} your orders, and ${n === 1 ? 'goes' : 'go'} home if left a month without your troops beside ${n === 1 ? 'it' : 'them'}.` : why, view: view() };
}

/** Sends an ally's corps that marches with the player's army back to its own command. */
function sendBack(id: number) {
  const s = game();
  const c = s.corps.find((x) => x.id === id);
  const ok = !!c && orderSendBack(s, c);
  return { ok, note: ok && c ? `${c.name} goes back to ${s.nations[c.nat]?.adj ?? 'its own'} command.` : 'It cannot be sent back now.', view: view() };
}

/** The rivers, their crossings, the railways and the steep country: geography that does not change. */
function land() {
  const s = game();
  const steepNames = new Set<string>(GROUND.steep.regions);
  return {
    // (rules version 74: on the wider chart, its rivers, crossings and lines follow Europe's, which keep their numbers)
    // (`into`: what the wider chart's file says each river runs into, another river or a sea; the game joins a
    // tributary's ribbon only to the river it names)
    rivers: riversOf(s).map((r) => ({ name: r.name, pts: r.pts, into: (r as { into?: string }).into ?? '' })),
    crossings: crossingsOf(s).map((c) => [c.a, c.b, c.river, c.x, c.y]),
    rails: railLinks(s).map((l) => [l.a, l.b, l.x, l.y]),
    steep: s.regions.filter((r) => steepNames.has(r.name)).map((r) => r.id),
  };
}

function raise(kind: Kind, region: number) {
  const s = game();
  // (Release 2, unitcards.ts 'Build your own corps', behind its switch) 'inf:4': a corps of four divisions.
  const [k, d] = String(kind).split(':');
  const b = d !== undefined && ownCorpsOn(s) && humanUp(s) ? orderSizedCorps(s, s.human!, k as Kind, region, Number(d)) : orderBuildCorps(s, k as Kind, region);
  // (The Japan playtest's finding 9: a refusal says why, as the arsenal says it.)
  return { ok: !!b, name: b?.name ?? '', due: b ? turnToDate(b.eta).label : '', why: b ? '' : whyNotRaise(s, k, region), view: view() };
}

/** Why a corps of this kind cannot be raised at this province now, in the arsenal's own words. */
function whyNotRaise(s: Game, kind: string, region: number): string {
  const me = s.human;
  if (!me || !humanUp(s) || onEve(s)) return 'It is not your month.';
  const o = arsenalOffers(s, region).find((x) => x.key === `corps:${kind}`);
  if (!o) return 'That kind of corps cannot be raised.';
  if (o.poor && shown(o.cost) > inHand(s.nations[me].pp)) return shortWords(o.cost, s.nations[me].pp, netOnce(s, me));
  if (o.why) return o.why;
  const here = s.regions[region];
  if (o.at !== region) return `${here ? here.name : 'That province'} cannot raise it.${o.at >= 0 ? ` It can form up at ${s.regions[o.at].name}.` : ''}`;
  return 'It cannot be raised there now.';
}

function fortify(region: number) {
  const s = game();
  const b = orderBuildFort(s, region);
  return { ok: !!b, name: b?.name ?? '', due: b ? turnToDate(b.eta).label : '', view: view() };
}

function cancel(id: number) {
  const s = game();
  const ok = orderCancelBuild(s, id);
  if (ok) forgetOwnOrder(id);
  return { ok, view: view() };
}

/**
 * The arsenal: everything the player's nation can order, with one province in mind (-1 for none). The list
 * is the rules' own (arsenalOffers), so both versions of the game offer the same things at the same prices.
 */
function arsenal(region = -1) {
  const s = game();
  const me = s.human;
  if (!me) return null;
  const up = humanUp(s) && !onEve(s);
  const net = netOnce(s, me);
  return {
    budget: budgeted(s),
    money: inHand(s.nations[me].pp),
    region: s.regions[region]?.name ?? '',
    // (Release 2, China's rifles: for a nation whose store binds, the store's line, the sentence under it and, while it
    // is true, the line on replacements held back, at the top of the arsenal: rifles.ts arsenalTop, the UI director's
    // point 7 of 26 November 2026. Every other nation's arsenal has no such field, as before.)
    ...((top) => (top ? { notes: top } : {}))(arsenalTop(s, me)),
    offers: arsenalOffers(s, region).map((o) => ({
      key: o.key, group: o.group, label: o.label, blurb: o.blurb, size: o.size, months: o.months, kind: (o as { kind?: string }).kind ?? '',
      cost: shown(o.cost), upkeep: shown(o.upkeep), at: o.at, where: s.regions[o.at]?.name ?? '',
      // (Version 59: what it takes from the reserve of men, said with its note; a nation that keeps a store of rifles says
      // what it takes in divisions' worth of men and rifles, rifles.ts riflesTakes)
      note: [o.note, o.takes ?? ((o as { men?: number }).men ? `Takes ${Math.round((o as { men?: number }).men!).toLocaleString('en-US')} men from the reserve.` : '')].filter(Boolean).join(' '),
      // (Versions 65 and 67) where money is the only thing in the way, how far short the treasury is and what it holds
      why: up ? (o.poor && shown(o.cost) > inHand(s.nations[me].pp) ? shortWords(o.cost, s.nations[me].pp, net) : o.why) : 'It is not your month.', poor: o.poor,
    })),
    orders: ((book) => s.nations[me].queue.map((b) => ({ ...orderLine(s, b, book), cost: shown(b.cost) })))(ordersBookOf(s)),
  };
}

/** Places an order from the arsenal. */
function order(key: string, region = -1) {
  const s = game();
  const label = arsenalOffers(s, region).find((o) => o.key === key)?.label ?? '';
  const built = orderArsenal(s, key, region);
  if (built) noteOwnOrder(s, built, key, region, label || built.name); // (release 2, the home front's ORDER AGAIN)
  return { ok: !!built, name: built?.name ?? '', view: view() };
}

/** The player declares war on a country he is at peace with. */
function declare(on: string) {
  const s = game();
  const h0 = s.headlines.length;
  // (The Japan playtest of 15 December 2026, finding 8.) A refusal says why; an accepted declaration names the
  // countries that go to war with him at once beside the one declared on.
  const why = whyNotDeclare(s, on);
  const before = new Set(s.human ? s.nations[s.human].atWar : []);
  const besideWas = new Set(s.human ? Object.keys(s.nations).filter((n) => n !== s.human && allied(s, n, s.human!)) : []);
  const ok = !why && humanUp(s) && orderDeclare(s, on);
  if (!ok) return { ok, note: why ?? '', view: view() };
  // (HOLD THIS LINE) An army posted beside a neighbour he has just declared war on stands beside the enemy from this press on.
  if (ok) { try { settleStands(s); } catch { /* it wakes as the next month opens */ } }
  // (Rules 84.2.5; the UI director, 17 November: one voice after a press.) What the declaration brought at once, as the
  // rules head it ("Britain stands by Canada", "Britain stays out of Canada's war"): the paper answers the press with it.
  const said = s.headlines.slice(h0).filter((h) => !!(h as { head?: string }).head).map((h) => `${(h as { head?: string }).head}. ${h.text}`);
  const joined = s.nations[s.human!].atWar.filter((n) => n !== on && !before.has(n) && s.nations[n]);
  // (The playtest of 24 December 2026: war on America was answered with an empty note, and war on Britain made
  // Germany, Italy, Slovakia and Thailand his allies without a word. Words only: the declaration is as it was.)
  if (!said.length && atWar(s, s.human!, on)) said.push(`You are at war with ${theName(s, on)} from today.`);
  if (joined.length) said.push(`${upFirst(listOf(joined.map((n) => theName(s, n))))} ${joined.length === 1 ? 'goes' : 'go'} to war with you at once beside ${theName(s, on)}.`);
  const beside = Object.keys(s.nations).filter((n) => n !== s.human && s.nations[n].alive && allied(s, n, s.human!) && !besideWas.has(n));
  if (beside.length) said.push(`You now stand beside ${listOf(beside.map((n) => theName(s, n)))}: ${beside.length === 1 ? 'it is your ally' : 'they are your allies'} from today.`);
  return { ok, note: said.join(' '), view: view() };
}

/** A nation's name as it reads inside a sentence: "the United Kingdom", "Germany". */
const theName = (s: Game, id: string): string => { const nm = s.nations[id]?.name ?? id; return /^(United|Soviet|Netherlands)/.test(nm) ? `the ${nm}` : nm; };
const upFirst = (t: string): string => (t ? t[0].toUpperCase() + t.slice(1) : t);
const listOf = (names: string[]): string => (names.length <= 1 ? names.join('') : `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}`);
/** (Rules 84.2.6.) A dominion's mother country, alive, in the open campaign outside World Domination: first among its friends. */
const motherOf = (s: Game, nat: string): string | null => { const p = isOpen(s) && !s.flags.dom ? patronOf(nat) : null; return p && s.nations[p]?.alive ? p : null; };

// ---- What a declaration would bring, read from the declaration made on a copy (the playtest of 24 December 2026) ----
let dryMemo: { g: Game; key: string; out: { war: Game; enemies: string[]; allies: string[] } | null } | null = null;
/**
 * The game as it would stand had he declared war on `ons` this moment: a save read back and declared in (as the
 * fleet's attack card tries its declaration, fleetAttackPlan), with who else is then at war with him and who is then
 * his ally. Nothing in the game in hand is changed. Remembered while nothing it reads has moved. Null outside his
 * month, and where none of `ons` can be declared on.
 */
function dryWar(s: Game, ons: string[]): { war: Game; enemies: string[]; allies: string[] } | null {
  const me = s.human;
  if (!me || !humanUp(s) || onEve(s)) return null;
  const can = declarable(s);
  const todo = ons.filter((x) => s.nations[x]?.alive && !atWar(s, me, x) && can.includes(x));
  if (!todo.length) return null;
  const key = `${s.turn}|${todo.join(',')}|${s.nations[me].atWar.join(',')}|${s.nations[me].align}|${s.corps.reduce((h, c) => (c.nat === me && !c.dead ? (h * 31 + c.id * 7 + c.reg) % 1000000007 : h), 7)}`;
  if (dryMemo && dryMemo.g === s && dryMemo.key === key) return dryMemo.out;
  let out: { war: Game; enemies: string[]; allies: string[] } | null = null;
  try {
    const war = loadGame(saveGame(s));
    if (war) {
      const before = new Set(s.nations[me].atWar);
      const done = todo.filter((x) => orderDeclare(war, x));
      if (done.length) out = {
        war,
        enemies: war.nations[me].atWar.filter((n) => !done.includes(n) && !before.has(n) && war.nations[n]?.alive),
        allies: Object.keys(war.nations).filter((n) => n !== me && war.nations[n].alive && allied(war, n, me) && !allied(s, n, me)),
      };
    }
  } catch { out = null; }
  dryMemo = { g: s, key, out };
  return out;
}

/** The enemy corps he knows to stand in a place that is not his, or null where the place is not in his sight (the province card's own rule, glanceSight). */
function knownHolders(s: Game, id: number, seen: Uint8Array): Corps[] | null {
  const me = s.human!;
  const agent = !!agentAt(s, id, me);
  if (!agent && seen[id] < 2) return null;
  return s.corps.filter((c) => c.reg === id && !c.dead && c.nat !== me && !allied(s, c.nat, me) && (agent || corpsKnown(s, c, me).level !== 'none'));
}

/**
 * What declaring war on a country would mean, in the words the question is asked in: where it stands, who its
 * friends are, and what follows from saying yes. Nothing is changed. With a region, the army in hand is on its way there.
 */
function warPlan(on: string, target = -1) {
  const s = game();
  const f = previewDeclare(s, on);
  const n = s.nations[on];
  // (The Japan playtest's finding 8: a fallen country, or one already at war with him, says so.)
  if (!f || !n || !s.human) { const why = whyNotDeclare(s, on) ?? ''; return { ok: false, name: n ? theName(s, on) : '', lead: why, friends: '', lines: why ? [why] : [] as string[] }; }
  const mine = bloc(s.nations[s.human]);
  const blocOf = (b: 'allies' | 'axis'): string => (b === 'axis' ? 'the Axis' : 'the Allies');
  const The = upFirst(theName(s, on));
  const trade = shown(DIPLOMACY.tradeIncome).toLocaleString('en-US');
  // (whole divisions, as the browser's card counts them: "Canada and its 2 divisions", never "1.6 divisions")
  const divsOf = (n: number): string => `${Math.round(n).toLocaleString('en-US')} division${Math.round(n) === 1 ? '' : 's'}`;
  const divs = divsOf(fieldArmy(s, on));
  const lines: string[] = [];
  lines.push(f.joins ? `${The} joins ${blocOf(f.joins)} the moment it is attacked, and its ${divs} ${Math.round(fieldArmy(s, on)) === 1 ? 'fights' : 'fight'} for them.` : `${The} and its ${divs} are at war with you from today.`);
  if (f.league.length) lines.push(`The League stands by it. ${The} belongs to ${LEAGUE.name}, and war on one member is war on all: ${listOf(f.league.map((x) => theName(s, x)))} ${f.league.length === 1 ? 'goes' : 'go'} to war with you the same day, with ${divsOf(f.league.reduce((sum, id) => sum + fieldArmy(s, id), 0))} between them.`);
  // (The playtest of 24 December 2026: war on Britain brought Canada, South Africa, Nepal, Australia and New Zealand
  // "at once" and made Germany, Italy, Slovakia and Thailand his allies, and the card had said neither.) Who stands
  // with it already and follows it the same day, and whom he then stands beside: read from the declaration made on
  // a copy. (Only those bound to it today are named: what a mother country may do stays the odds below.)
  {
    const dry = dryWar(s, [on]);
    const follow = dry ? dry.enemies.filter((x) => !f.league.includes(x) && x !== (f as { patron?: string | null }).patron && allied(s, x, on)) : [];
    if (follow.length) lines.push(`${upFirst(listOf(follow.map((x) => theName(s, x))))} ${follow.length === 1 ? 'stands' : 'stand'} with ${theName(s, on)} already and ${follow.length === 1 ? 'goes' : 'go'} to war with you the same day, with ${divsOf(follow.reduce((sum, id) => sum + fieldArmy(s, id), 0))} between them.`);
    if (dry?.allies.length) lines.push(`It puts you beside ${listOf(dry.allies.map((x) => theName(s, x)))}: ${dry.allies.length === 1 ? 'it becomes your ally' : 'they become your allies'} the same day.`);
  }
  // (Rules 84.2.5; ruling 211(b).) A mother country that may stand by it: the odds in plain words, never a promise.
  const patron = (f as { patronSays?: [string, string] | null }).patronSays;
  if (patron) lines.push(`${patron[0]} ${patron[1]}`);
  // (Release 2, roused.ts: what war on America does to its patience. Nothing with that switch off.)
  { const pat = rousedWarLine(s, s.human, on); if (pat) lines.push(pat); }
  // (Release 2, parley.ts: war on a country he stands in a truce with ends the truce. Nothing with that switch off.)
  { const tr = s.human ? parleyWarLine(s, s.human, on) : null; if (tr) lines.push(tr); }
  if (f.trade) lines.push(`Its trade ends. ${The} trades with you today, worth ${trade} a month to your treasury.`);
  if (f.sneak > 1) lines.push(`Surprise. It is at peace and not expecting you: this month your attacks on its ground are ${Math.round((f.sneak - 1) * 100)}% stronger. Next month the bonus is gone.`);
  else if (f.ready === 'war') lines.push('No surprise: it is already at war with your side and its army is ready.');
  else if (f.ready === 'alert') lines.push(`No surprise: ${traitsOf(on).find((t) => t.alert)?.name.toLowerCase() ?? 'its intelligence service'} has read the signs, and its army is ready.`);
  else lines.push('No surprise: its army is watching the frontier and is ready for you.');
  const moved = f.alarm.filter((a) => a.from !== a.to);
  const friends = f.alarm.filter((a) => a.friend);
  const other = mine === 'axis' ? 'the Allies' : 'the Axis', own = mine === 'axis' ? 'the Axis' : 'the Allies';
  if (f.alarm.length) {
    if (friends.length) lines.push(`Its friends turn against you. Public opinion in ${listOf(friends.map((a) => theName(s, a.nat)))} swings hard toward ${other}, and part of that never comes back.`);
    const rest = f.alarm.length - friends.length;
    if (rest > 0) lines.push(`The neutral world grows wary. ${rest} other ${rest === 1 ? 'neutral moves' : 'neutrals move'} a little away from ${own}. Every attack on a neutral adds to it.`);
    for (const a of moved) {
      const was = TRACK.indexOf(a.from) - 3, now = TRACK.indexOf(a.to) - 3;
      const how = now === 0 ? `no longer leans toward ${blocOf(was > 0 ? 'axis' : 'allies')}` : Math.abs(now) === 1 ? `begins to lean toward ${blocOf(now > 0 ? 'axis' : 'allies')}` : `throws in its lot with ${blocOf(now > 0 ? 'axis' : 'allies')}`;
      lines.push(`${upFirst(theName(s, a.nat))} ${how}${a.trade ? `, and stops trading with you (${trade} a month lost)` : ''}.`);
    }
    if (!moved.length) lines.push('Nobody changes sides over this one attack, but the next may tip them.');
  } else if (f.joins === null && bloc(n) === 'league') lines.push('The neutrals on the track between the blocs take no side in a quarrel with the League.');
  else if (f.joins === null && bloc(n) !== null) lines.push(`${The} already belongs to ${blocOf(bloc(n) as 'allies' | 'axis')}: the neutral world expects this war and takes no fright at it.`);
  else if (!mine) lines.push('Your country belongs to neither bloc, so the neutrals have no side to turn away from. They will remember it all the same.');
  const at = TRACK.indexOf(n.align) - 3;
  const stands = n.league ? `is a member of ${LEAGUE.name} and at peace with you` : at === 0 ? 'is neutral and at peace with you' : Math.abs(at) === 1 ? `is neutral, leans toward ${blocOf(at > 0 ? 'axis' : 'allies')}, and is at peace with you` : `is ${TRACK_PHRASE[n.align]}, but at peace with you`;
  const r = target >= 0 ? s.regions[target] : null;
  // (24 December 2026, from a war as America: a power at war with his allies and at peace with him. Said plainly.)
  const theirs = s.human ? n.atWar.filter((x) => allied(s, s.human!, x) && !!s.nations[x]?.alive) : [];
  const apart = theirs.length ? ` It is at war with ${listOf(theirs.map((x) => theName(s, x)))}, your ${theirs.length === 1 ? 'ally' : 'allies'}: that war is yours to declare, or ${newsName(n)}'s to bring.` : '';
  const lead = r ? `Your army is about to cross the frontier into ${r.name}. ${The} ${stands}. Marching in means war.${apart}` : `${The} ${stands}.${apart}`;
  // Friends that share a tie are named together, with the tie said once.
  // (Rules 84.2.6.) A dominion's mother country stands first, by name, with the year of the tie: "Britain (the mother
  // country: Canada has been a dominion since 1867)". Display only: the tie moves no opinion.
  // (23 December 2026, from a war as Japan that turned on Manchukuo: his own country is no name in a list of the friends
  // that may be angry with him. The tie is told to him as his.)
  const mother = motherOf(s, on);
  const his = f.friends.find((x) => x.nat === s.human)?.why;
  const ties = new Map<string, string[]>();
  for (const x of f.friends) if (x.nat !== mother && x.nat !== s.human) ties.set(x.why, [...(ties.get(x.why) ?? []), theName(s, x.nat)]);
  const said = [
    ...(mother && mother !== s.human ? [`${newsName(s.nations[mother])} (${motherLine(mother, on, n.name).replace(/^The /, 'the ').replace(/\.$/, '')})`] : []),
    ...[...ties].map(([why, who]) => `${listOf(who)} (${why})`),
  ];
  // (24 December 2026, from a war as America: the card said nothing of what war does to his own economy, where the
  // rules know it. A country at peace whose industry climbs to war work by the month, world.json 'warWork', is told
  // where it stands today in the ledger's own words and how long the climb is. Words only; last of the lines.)
  {
    const meN = s.nations[s.human], climb = meN && !meN.atWar.length ? warWorkLeft(s, s.human) : 0;
    if (climb > 0) lines.push(`${footingLine(s, s.human)} today. At war it climbs to all of industry in ${climb} month${climb === 1 ? '' : 's'}, and your income climbs with it.`);
  }
  const hisLine = his ? `You count among its friends yourself (${his}).` : '';
  const friendsLine = [said.length ? `${hisLine ? 'Its other friends' : 'Its friends'}: ${said.join('; ')}.` : hisLine ? '' : `${The} has no close friends among the nations.`, hisLine].filter(Boolean).reverse().join(' ');
  return { ok: true, name: theName(s, on), lead, friends: friendsLine, lines };
}

// ---- Rooms drawn by one general panel: the bridge writes the words and the buttons, the game draws them ----------

// (`safe`, release 2: the safe answer of a question asked in place on a page's head, GO BACK, drawn in lit brass and
// taking Enter and Esc, ruling 134(f); the offers page. `tones`, release 2: how each of a row's lines is set, '' plain,
// 'muted' or 'amber', where a row says it; the offers page, on the UI director's marks of 25 November 2026.)
interface PageButton { label: string; act: string; ok: boolean; tip: string; danger?: boolean; safe?: boolean }
interface PageRow { nat: string; title: string; lines: string[]; buttons: PageButton[]; meter?: number; picture?: string; alarm?: string; tones?: string[] }
interface Page { id: string; title: string; headline: string; note: string; top: PageButton[]; sections: { heading: string; text: string; rows: PageRow[] }[] }

/** A question about World Domination waiting for its second and third yes. */
let domAsked = 0;

/** pagesOf's towns page alone, where it is open. */
function townsPageOnly(s: Game): { id: string; label: string }[] {
  return s.human && s.nations[s.human] && townBuildings(s, s.nations[s.human].capital) ? [{ id: 'towns', label: 'TOWNS TO BUILD UP' }] : [];
}

// ---- PEACE TALKS (release 2, parley.ts): Peace by asking, drawn by the general panel ---------------------------
//
// One row for each enemy the rule reads: the label, its three conditions each met or not yet, the months counted,
// what follows, and one button: ASK FOR PEACE at any time in his month (the answer comes back as the act's note), or
// ACCEPT where its offer stands. Under them the truces he stands in. Null where the rule does not read, or he has
// neither an enemy it reads nor a truce: the room is then not on the list.
const parleyWords = (line: string, words: Record<string, string | number>): string => line.replace(/\{(\w+)\}/g, (m, k: string) => (words[k] !== undefined ? String(words[k]) : m));

function peacePage(s: Game): Page | null {
  if (!s.human || !parleyHas(s)) return null;
  const v = parleyView(s);
  if (!v) return null;
  const P = PARLEY.says, up = humanUp(s) && !onEve(s);
  const rows: PageRow[] = v.cards.map((c) => {
    const open = c.signs || c.offer;
    const lines = [`${c.label}:`, ...c.rows.map((r) => `${r.text}: ${r.met ? P.met : P.notMet}.${r.now ? ` ${r.now}` : ''}`), `${c.months[0].toUpperCase()}${c.months.slice(1)}.`, c.offer ? parleyWords(P.offered, { Name: c.name }) : c.then, ...(open ? c.terms : [])];
    const tones = ['muted', ...c.rows.map((r) => (r.met ? 'green' : 'muted')), '', open ? 'amber' : '', ...(open ? c.terms.map(() => 'muted') : [])];
    const button: PageButton = c.offer
      ? { label: P.accept, act: `parley:accept:${c.nat}`, ok: up, tip: parleyWords(P.acceptTip, { name: c.name, truce: PARLEY.truce }), danger: true }
      : { label: P.ask, act: `parley:ask:${c.nat}`, ok: up, tip: parleyWords(c.signs ? P.askTipYes : P.askTip, { Name: c.name, name: c.name, truce: PARLEY.truce }), ...(c.signs ? { danger: true } : {}) };
    // (The bar under the words: the months counted of the months wanted, full only where it will sign today.)
    return { nat: c.nat, title: c.name, lines, tones, buttons: [button], meter: c.signs ? 1 : Math.min(c.n, c.of - 1) / c.of };
  });
  const truces: PageRow[] = v.truces.map((t) => ({ nat: t.nat, title: t.name, lines: [t.line], tones: [''], buttons: [] }));
  const willing = v.cards.filter((c) => c.signs || c.offer);
  const headline = willing.length === 1 ? parleyWords(willing[0].offer ? P.offered : P.pageSign, { Name: willing[0].name })
    : willing.length > 1 ? parleyWords(P.pageSignMany, { n: willing.length })
    : v.cards.length ? P.pageWont : P.pageTruce;
  const note = `${up ? '' : `${P.notMonth}\n`}${parleyWords(P.pageNote, { months: PARLEY.months, truce: PARLEY.truce })}`;
  return {
    id: 'peace', title: P.pageTitle, headline, note, top: [],
    sections: [{ heading: P.headWar, text: '', rows }, { heading: P.headTruce, text: '', rows: truces }].filter((x) => x.rows.length),
  };
}

// ---- THE SOUTHERN ARMY (release 2, roads.ts): a player's Japan gathers its landing forces and ships on his order ----
//
// One button at the top gives the order or takes it back. Under it the ships, then a row for each part of the army: its
// forces, each called, formed or waiting, and a button that puts that part's turn first. Null for every other country,
// and wherever Japan's war plans do not read: the room is then not on the list.
/**
 * (The playtest of 24 December 2026: no beach shows before war is declared, a step that cannot be undone.) Where each
 * formed landing force of the plan could land if the plan's wars were declared this month, from where it stands
 * today: the landing rules' own answer, asked of a copy the wars are declared in (dryWar), with what his reports say
 * holds the place (his fog: knownHolders). Null where no landing force stands formed.
 */
function southLanding(s: Game): PageRow | null {
  const P = ROADS.seat.says, me = s.human!, G = seatGoals(s);
  const formed = (G?.goals ?? []).filter((x) => x.corps);
  if (!G || !formed.length) return null;
  const foes = G.declare.filter((x) => s.nations[x]?.alive && !atWar(s, me, x));
  const dry = foes.length ? dryWar(s, foes) : null;
  if (foes.length && !dry) return null;
  const W = dry?.war ?? s, seen = sight(s), lines: string[] = [];
  seaReading(W, () => {
    for (const x of formed) {
      const c = W.corps.find((k) => k.id === x.corps!.id && !k.dead);
      const goals = x.to.map((nm) => W.byName[nm]).filter((r) => r && r.ctrl !== me && !allied(W, me, r.ctrl));
      if (!c || !goals.length) continue;
      const tried = goals.map((r) => ({ r, why: atWar(W, me, r.ctrl) ? whyNotLand(W, [c], r) : parleyWords(P.landPeace, { holder: theName(s, r.ctrl) }) }));
      const hit = tried.find((t) => t.why === null) ?? tried[0];
      const held = knownHolders(s, hit.r.id, seen);
      const heldSays = held === null ? P.landHeldBlind : !held.length ? P.landHeldNone : held.length === 1 ? P.landHeldOne : parleyWords(P.landHeld, { n: held.length });
      lines.push(parleyWords(hit.why === null ? P.landReach : P.landNoReach, { name: x.name, place: s.regions[x.corps!.reg].name, goal: hit.r.name, why: hit.why ?? '', held: heldSays }));
    }
  });
  if (!lines.length) return null;
  return { nat: me, title: P.landTitle, buttons: [], lines: [foes.length ? parleyWords(P.landNote, { foes: listOf(foes.map((x) => theName(s, x))) }) : P.landNoteWar, ...lines], tones: ['muted'] };
}

/**
 * (The playtest of 24 December 2026: Palau, Kwajalein, Truk and the rest fell with "No battle was fought".) His islands
 * that the formed forces of the southern army leave with nobody when they sail, and those where nothing of his or a
 * friend's stands today. Null where there is neither.
 */
function southBare(s: Game, v: NonNullable<ReturnType<typeof seatView>>): PageRow | null {
  const P = ROADS.seat.says, me = s.human!;
  const formed = new Set(v.groups.flatMap((x) => x.rows).filter((r) => r.state === 'formed').map((r) => r.name));
  const leave: string[] = [], bare: string[] = [];
  for (const r of s.regions) {
    if (r.ctrl !== me || !islandOf(s, r)) continue;
    const there = s.corps.filter((c) => c.reg === r.id && !c.dead && (c.nat === me || allied(s, c.nat, me)));
    if (!there.length) bare.push(r.name);
    else if (there.every((c) => c.nat === me && formed.has(c.name))) leave.push(r.name);
  }
  if (!leave.length && !bare.length) return null;
  return { nat: me, title: P.bareTitle, buttons: [], lines: [...(leave.length ? [parleyWords(P.bareLeave, { list: listOf(leave) })] : []), ...(bare.length ? [parleyWords(P.bareNow, { list: listOf(bare) })] : []), P.bareTail], tones: leave.length ? ['amber'] : [] };
}

function southPage(s: Game): Page | null {
  const v = seatView(s);
  if (!v || !s.human) return null;
  const P = ROADS.seat.says, me = s.nations[s.human], up = humanUp(s) && !onEve(s), U = ROADS.muster;
  const num = (n: number): string => Math.round(n).toLocaleString('en-US'), cost = (n: number): string => num(shown(n));
  const go: PageButton = v.ordered
    ? { label: P.stopButton, act: 'south:stop', ok: up, tip: P.stopTip, danger: true }
    : { label: P.goButton, act: 'south:go', ok: up && v.state === 'idle', tip: v.state === 'gathered' ? P.gathered : parleyWords(P.goTip, { pace: U.pace, ships: U.lift.month, month: cost(v.month) }) };
  const groups: PageRow[] = v.groups.map((x) => ({
    nat: s.human!, title: x.name,
    // (The order given, a force not yet called is waiting its turn: 'not called' read as if the order had not taken.)
    lines: x.rows.map((r) => parleyWords(r.state === 'open' ? (v.ordered ? (r.from.length ? P.turnFrom : P.turn) : r.from.length ? P.openFrom : P.open) : P[r.state], { name: r.name, place: r.place, from: r.from.join(' and your ') })),
    tones: x.rows.map((r) => (r.state === 'formed' ? 'green' : r.state === 'called' ? 'amber' : r.state === 'open' ? '' : 'muted')),
    buttons: x.k >= 0 && x.rows.some((r) => r.state === 'open') ? [{ label: x.first ? P.firstOffButton : P.firstButton, act: `south:first:${x.k}`, ok: up, tip: P.firstTip }] : [],
    meter: x.rows.filter((r) => r.state === 'formed').length / x.rows.length,
  }));
  const whole = v.lift.now >= v.lift.whole;
  const ships: PageRow = {
    nat: s.human, title: P.ships, buttons: [], meter: v.lift.now / Math.max(1, v.lift.whole),
    lines: [parleyWords(whole ? P.shipsWhole : P.shipsLine, { now: num(v.lift.now), whole: num(v.lift.whole) }), ...(v.keep > 0 ? [parleyWords(P.keep, { keep: cost(v.keep) })] : [])],
    tones: ['', 'muted'],
  };
  const left = v.state === 'gathered' ? (v.waits ? [P.leftWaits] : []) : [parleyWords(P.left, { rows: `${v.left.rows} ${v.left.rows === 1 ? 'force' : 'forces'}`, men: num(Math.round(v.left.men * MEN_PER_DIV / 100) * 100), pp: cost(v.left.pp) })];
  const short = v.state === 'gathering' && me.pp < U.lift.pp ? [parleyWords(P.short, { have: num(inHand(me.pp)) })] : [];
  return {
    id: 'south', title: P.title, headline: P[v.state], note: [...(up ? [] : [P.notMonth]), ...short, ...left, ...(v.ordered ? [] : [P.note])].join('\n'), top: [go],
    // (The playtest of 24 December 2026: where the formed forces could land, and the islands they leave bare. Each
    // answers for itself: a fault in either leaves the page as it was.)
    sections: [{ heading: '', text: '', rows: [ships, ...groups, ...[() => southLanding(s), () => southBare(s, v)].flatMap((f) => { try { const r = f(); return r ? [r] : []; } catch { return []; } })] }],
  };
}

// ---- AMERICA'S PATIENCE (release 2, roused.ts), drawn by the general panel -------------------------------------
//
// The whole of the patience card, which until now only the foreign office's one sentence showed (24 December 2026,
// from a war as America: the card's lines were written and never drawn). One row under America's flag: how fast it
// wears and by whose doing, the ships sunk, the marks ahead, with a bar of how much is used up. To America's own
// player in the second person, and once he stands in an alliance what holds now. Null where the rule does not read:
// the room is then not on the list. Words only.
function patiencePage(s: Game): Page | null {
  const v = s.human ? rousedView(s) : null;
  if (!v) return null;
  const rest = v.lines.slice(1);
  return {
    id: 'patience', title: v.title, headline: v.lines[0], note: '', top: [],
    sections: rest.length || !v.over ? [{ heading: '', text: '', rows: [{ nat: v.nation, title: theName(s, v.nation).replace(/^the /, 'The '), lines: rest, tones: rest.map(() => ''), buttons: [], ...(v.over ? {} : { meter: Math.max(0, Math.min(1, v.at / 100)) }) }] }] : [],
  };
}

function pagesOf(s: Game): { id: string; label: string }[] {
  const out: { id: string; label: string }[] = [];
  if (!s.human) return out;
  if (lastMonth) out.push({ id: 'reports', label: "THE MONTH'S REPORT" });
  // (Release 2, parley.ts) Peace by asking: the talks with each enemy the rule reads, and the truces he stands in.
  if (parleyHas(s)) out.push({ id: 'peace', label: PARLEY.says.pageTitle });
  // (Release 2, roused.ts) America's patience in full, where the rule reads: for every player, in his own words.
  { const pat = rousedView(s); if (pat) out.push({ id: 'patience', label: pat.title }); }
  // (Release 2, roads.ts) A player's Japan: the landing forces and ships of the south, gathered on his order.
  if (seatView(s)) out.push({ id: 'south', label: ROADS.seat.says.title });
  // (Release 2, the whole world: the formations offered out of his own corps, ruling B8; the UI director's marks.)
  if (offersPage(s)) out.push({ id: 'offers', label: 'FORMATIONS OFFERED' });
  if (s.stories.awards.some((a) => a.nat === s.human && !a.old)) out.push({ id: 'heroes', label: 'HEROES AT HOME' });
  if (commandBrief(s)) out.push({ id: 'staff', label: 'YOUR STAFF' });
  if (pictureSpies(s)) out.push({ id: 'spies', label: 'THE SECRET SERVICE' });
  // The government and its war cabinet (Version 57, the grand campaign).
  try { if (pictureGov(s)?.mine) out.push({ id: 'cabinet', label: 'THE CABINET' }); } catch { /* no government in this game */ }
  // Towns to build up and trade agreements (the grand campaign).
  if (pictureTrade(s)) out.push({ id: 'trade', label: 'TRADE AGREEMENTS' });
  // (Release 2, surplus.ts and watch.ts) A smaller country's arms from abroad and its border watch.
  if (abroadPage(s)) out.push({ id: 'abroad', label: 'ARMS AND THE BORDER' });
  // (Release 2; Brian 22 December 2026, "go") The land he occupies (squeeze.ts), and the sky with his weather stations (wxstations.ts).
  if (occupiedRoom(s)) out.push({ id: 'occupied', label: 'THE OCCUPIED LAND' });
  // (Release 2; Brian 23 December 2026, "keep going") His own food for an angry province or a hungry neutral (bread.ts).
  if (breadRoom(s)) out.push({ id: 'bread', label: 'BREAD TRAINS' });
  if (weatherRoom(s)) out.push({ id: 'weather', label: 'THE WEATHER' });
  if (homeFrontOn() && s.nations[s.human]?.alive && townBuildings(s, s.nations[s.human].capital)) out.push({ id: 'home', label: 'THE HOME FRONT' });
  if (s.nations[s.human] && townBuildings(s, s.nations[s.human].capital)) out.push({ id: 'towns', label: 'TOWNS TO BUILD UP' });
  if (pictureDamaged(s).length) out.push({ id: 'repairs', label: 'DAMAGED TOWNS' });
  // (Release 2, columns.ts and logistics.ts) The supply columns, where they run.
  if (columnsAreOn(s) && s.nations[s.human]?.alive) out.push({ id: 'lorries', label: 'SUPPLY COLUMNS' });
  // (Release 2, atom.ts) The atomic project, where it is in this campaign.
  if (atomOn(s) && s.nations[s.human]?.alive) out.push({ id: 'atom', label: 'THE ATOMIC PROJECT' });
  const act = lastAct(s);
  if (act && (act.decided || act.on)) out.push({ id: 'lastact', label: act.on ? 'THE WORLD STANDINGS' : 'THE LAST ACT' });
  return out;
}

/**
 * What is still worth doing before the month is ended, besides moving the armies: each a line for a chip under the
 * END THE MONTH button, the screen that deals with it, and a word of explanation. Nothing here has to be done.
 */
function todoOf(s: Game): { k: string; t: string; tip: string; tone?: number }[] {
  const rows = todoRows(s);
  const plain = ({ k, t, tip, tone }: TodoRow): { k: string; t: string; tip: string; tone?: number } => (tone === undefined ? { k, t, tip } : { k, t, tip, tone });
  // (Release 2; the campaign playtest of 22 December 2026, find A.) A standing job he has left as it is for three months
  // running goes to the foot of the list, and two or more of them wait there as one quiet row: so a row that is new
  // this month is the one that shows. Nothing is hidden: the row's hover names each, and a press opens the first.
  const stale = rows.filter((r) => r.cls && !r.tone && (todoStood[r.cls] ?? 0) > TODO_STALE);
  if (!stale.length) return rows.map(plain);
  const fresh = rows.filter((r) => !stale.includes(r));
  if (stale.length === 1) return [...fresh, stale[0]].map(plain);
  const said = stale.map((r) => r.said ?? r.t.toLowerCase());
  return [...fresh.map(plain), {
    k: stale[0].k, t: `${stale.length} STANDING JOBS`,
    tip: `Left as they are for ${inWords(TODO_STALE)} months or more, so they wait here together: ${said.join('; ')}. A press opens the first.`,
  }];
}

/** A row of the chief's list as the bridge makes it: `cls` marks a standing job, by its kind, `n` is the job's number where it has one, and `said` is the job inside a sentence. */
interface TodoRow { k: string; t: string; tip: string; tone?: number; cls?: string; n?: number; said?: string }

/**
 * As his month opens: which standing jobs the list shows him, and for how many months running (todoStood). One that is
 * not there this month starts again from nothing. A folded job with a number (the damaged towns, the queued
 * buildings) is news again when the number has grown by a quarter or more since it was folded, and never when it falls.
 */
function noteTodoOpened(s: Game): void {
  const next: Record<string, number> = {};
  for (const r of todoRows(s)) {
    if (!r.cls || next[r.cls] !== undefined) continue;
    let months = (todoStood[r.cls] ?? 0) + 1;
    let at: number | undefined = todoStood[`${r.cls}:at`];
    if (r.n !== undefined && months > TODO_STALE) {
      if (at === undefined) at = Math.max(1, r.n);
      else if (r.n >= Math.ceil(at * (1 + TODO_GROWN))) { months = 1; at = undefined; }
    }
    next[r.cls] = months;
    if (at !== undefined && months > TODO_STALE) next[`${r.cls}:at`] = at;
  }
  todoStood = next;
}

/**
 * As his month ends: a standing job he did this month was not left, and starts again from nothing. A building ordered
 * in a town of his (by his hand, or by the queue he set) is the towns' job done; a town repaired is the damaged towns'.
 */
function noteTodoDone(s: Game): void {
  const me = s.human;
  if (!me) return;
  const forget = (cls: string): void => { delete todoStood[cls]; delete todoStood[`${cls}:at`]; };
  if (s.nations[me]?.queue.some((b) => b.what === 'civic' && b.ordered === s.turn)) forget('towns');
  let mended = false;
  try { mended = !!repairCalls.view && s.regions.some((r) => r.ctrl === me && repairCalls.view!(s, r.id)?.undo === true); } catch { mended = false; }
  if (mended) forget('ruins');
}

/**
 * (Release 2; the campaign playtest of 22 December 2026, find G: as Turkey at war with Bulgaria, Plovdiv and Varna stood
 * empty beside idle armies for over five years. The list said "TEHRAN IS IN RUINS" 67 times and never that the road was
 * open.) Enemy ground one of the player's armies can march into this month with no enemy army in its field, as the map
 * marks it once the army is in hand (reachOf's `take`): the best first, a province nothing holds before a town with
 * only its guard, before one his reports say nothing of. Never ground an army of his side already stands on (a siege:
 * the list has its own row), nor a town with an army inside it. Read for the list only: nothing is changed.
 */
function openRoads(s: Game, me: Nation): { to: Region; from: Region; army: Corps; kind: 'open' | 'guard' | 'unknown'; men: number }[] {
  const out: { to: Region; from: Region; army: Corps; kind: 'open' | 'guard' | 'unknown'; men: number }[] = [];
  if (!me.atWar.length) return out;
  // His armies in the field with a move left, by where they stand: the strongest fighting corps speaks for each place.
  const stands = new Map<number, Corps>();
  for (const c of s.corps) {
    if (c.dead || c.nat !== me.id || c.ap <= 0 || !canOrder(s, c) || !s.regions[c.reg]?.units.includes(c)) continue;
    const old = stands.get(c.reg);
    if (!old || c.divs > old.divs) stands.set(c.reg, c);
  }
  const seen = new Set<number>();
  for (const [at, c] of stands) {
    const near = s.regions[at].nb.filter((j) => !seen.has(j) && atWar(s, me.id, s.regions[j].ctrl) && !s.regions[j].units.some((u) => !u.dead));
    if (!near.length) continue;
    const m = reach(s, c);
    for (const j of near) {
      const e = m.get(j);
      if (!e || e.attack) continue;
      const r = s.regions[j];
      let v: ReturnType<typeof townSiege> = null;
      try { v = townSiege(s, j); } catch { v = null; }
      if (v && (v.inside > 0 || v.by)) continue; // (an army inside it, or somebody already at its gates)
      seen.add(j);
      out.push({ to: r, from: s.regions[at], army: c, kind: !v || (v.inside === 0 && v.guard <= 0) ? 'open' : v.inside === 0 ? 'guard' : 'unknown', men: v && v.guard > 0 ? guardMen(s, r) : 0 });
      if (out.length >= 8) break;
    }
    if (out.length >= 8) break;
  }
  const rank = { open: 0, guard: 1, unknown: 2 };
  return out.sort((a, b) => rank[a.kind] - rank[b.kind] || Number(!!b.to.cap) - Number(!!a.to.cap) || (b.to.fac ?? 0) - (a.to.fac ?? 0) || a.to.id - b.to.id);
}

/**
 * (Release 2, HOLD THIS LINE.) The row of the chief's list for the armies whose line the enemy reached as this month
 * opened (round.ts wokenArmies): told to hold where no enemy stood next door, they wait for orders again. Said in the
 * month it happens, while they are untouched. A press takes the first in hand.
 */
function wokenRow(s: Game): TodoRow | null {
  const at = wokenArmies(s);
  if (!at.length) return null;
  const names = at.map((id) => placeName(s.regions[id].name));
  const one = at.length === 1;
  const t = !one ? `THE ENEMY HAS REACHED ${at.length} LINES` : `THE ENEMY IS BESIDE ${s.regions[at[0]].name.toUpperCase()}`;
  return {
    k: `siege:${at[0]}`, t: t.length <= 34 ? t : 'THE ENEMY HAS REACHED A LINE', tone: 1,
    tip: `You told your ${one ? 'army' : 'armies'} at ${listNames(names)} to hold ${one ? 'its line' : 'their lines'} while no enemy stood next door. One does now, so the order has ended and ${one ? 'the army waits' : 'they wait'} for you again. A press takes ${one ? 'it' : 'the first'} in hand: give it an order, or HOLD THIS LINE to keep it where it is.`,
  };
}

/** The row of the chief's list for ground that lies open (openRoads), or null. A press takes the army beside it in hand. */
function openRoadRow(s: Game, me: Nation): TodoRow | null {
  const roads = openRoads(s, me);
  if (!roads.length) return null;
  const x = roads[0];
  const fit = (t: string, short: string): string => (t.length <= 34 ? t : short);
  const army = `${x.army.name} at ${x.from.name}`;
  const town = townName(x.to);
  const rest = roads.slice(1).map((y) => y.to.name);
  const more = rest.length ? ` No enemy army stands in the field at ${listNames(rest)} either.` : '';
  const press = ' A press takes that army in hand: the map marks the ground it can take.';
  // (The playtest of 24 December 2026, finding 11: the row's own words add what his reports show beside the place,
  // and where to read of the road back and its supplies. Which rows the list has, and their order, are as they were.)
  let ahead = '';
  try { ahead = ` ${besideSays(s, x.to.id)} The march's own card names the road back, and whether supplies reach it.`; } catch { ahead = ''; }
  if (x.kind === 'open') return { k: `siege:${x.from.id}`, t: fit(`THE ROAD TO ${x.to.name.toUpperCase()} IS OPEN`, 'ENEMY GROUND LIES OPEN'), tip: `Nothing holds ${x.to.name}, beside ${army}: no army and no town guard. It is yours as your army marches in.${ahead}${more}${press}` };
  if (x.kind === 'guard') return { k: `siege:${x.from.id}`, t: fit(`ONLY A TOWN GUARD HOLDS ${town.toUpperCase()}`, 'A TOWN HAS ONLY ITS GUARD'), tip: `No army holds ${town}, beside ${army}: only its town guard, about ${menWord(x.men)} men. March in, and its card says what the guard will do before anybody is sent.${more}${press}` };
  return { k: `siege:${x.from.id}`, t: fit(`NO ARMY BARS THE WAY TO ${x.to.name.toUpperCase()}`, 'NO ARMY BARS THE WAY'), tip: `No enemy army stands in the field at ${x.to.name}, beside ${army}. Your reports do not say what holds ${town === x.to.name ? 'its town' : town}: an army that marches up to it finds out.${more}${press}` };
}

function todoRows(s: Game): TodoRow[] {
  // (`tone`, where given, is the row's standing for the folded list, release 2: 2 it is lost this month, 1 next month)
  const out: TodoRow[] = [];
  const me = s.human && s.nations[s.human]?.alive ? s.nations[s.human] : null;
  if (!me || !humanUp(s) || onEve(s)) return out;
  // (Release 2, stormwait.ts) The storm an army of his waited for is there, this month only: before everything else.
  try { const row = stormTodo(s); if (row) out.push(row); } catch { /* rules without the order */ }
  // (Release 2) The next step toward his nearest open goal, where the map does not already say it: first in the list.
  try { const row = goalRow(s, me); if (row) out.push(row); } catch { /* a campaign without goals */ }
  // (Release 2, parley.ts) An enemy's offer of peace that stands: it is withdrawn the month it no longer holds.
  if (parleyHas(s)) {
    const offers = (parleyView(s)?.cards ?? []).filter((c) => c.offer);
    if (offers.length) {
      out.push({
        k: 'page:peace', t: offers.length === 1 ? parleyWords(PARLEY.says.chip, { NAME: offers[0].name.toUpperCase() }) : parleyWords(PARLEY.says.chipMany, { n: offers.length }),
        tip: parleyWords(PARLEY.says.chipTip, { Name: offers[0].name }),
      });
    }
  }
  // (Release 2, commoncause.ts) A bloc that fights his small country's enemy would take it in: three months, then it is old news.
  const cause = causeRow(s);
  if (cause) out.push({ k: 'diplomacy', t: cause.t, tip: cause.tip });
  // (Release 2) Then the best move the map offers and nobody has named: enemy ground that lies open beside an army of his.
  try { const row = openRoadRow(s, me); if (row) out.push(row); } catch { /* a campaign whose rules have no such march */ }
  // (Release 2, HOLD THIS LINE) An army he posted in a quiet rear, in the month the enemy comes next door: its order has ended.
  try { const row = wokenRow(s); if (row) out.push(row); } catch { /* rules without the order */ }
  // A general waiting for a command while a corps he may take has nobody.
  const open = vacant(s, me.id).filter((c) => !c.dead);
  const free = open.length ? waiting(s, me.id).filter((x) => open.some((c) => !whyNotAssign(s, x, c))) : [];
  if (free.length) {
    out.push({
      k: 'generals', t: free.length === 1 ? 'A GENERAL AWAITS A COMMAND' : `${free.length} GENERALS AWAIT A COMMAND`,
      tip: `${free.length === 1 ? 'A general is' : `${free.length} generals are`} waiting for a command, and ${open.length === 1 ? 'a corps has' : `${open.length} corps have`} nobody. A corps with no general fights by the book. Open GENERALS.`,
    });
  }
  // Design teams with nothing to do: they never choose their own work.
  const idle = pictureIdle(s, me.id);
  if (idle > 0) {
    out.push({
      k: 'research', t: idle === 1 ? 'A DESIGN TEAM IS IDLE' : `${idle} DESIGN TEAMS ARE IDLE`,
      tip: 'A design team with nothing to do designs nothing. Open RESEARCH and give it work.',
    });
  }
  // The cabinet (Version 57): a directive newly set or nearly due, or a cabinet about to fall.
  try {
    const gov = pictureGov(s);
    if (gov?.mine) {
      const d = gov.directive;
      if (gov.low > 0 && gov.trust <= gov.fallsAt) {
        out.push({ k: 'page:cabinet', t: 'THE CABINET IS ABOUT TO FALL', tip: `The cabinet's trust is ${Math.round(gov.trust)} of 100. At ${gov.fallsAt} or under for ${gov.crisisMonths} months running, it falls; it has been there for ${gov.low}. Open THE CABINET.` });
      } else if ((gov as { head?: { name: string } | null }).head) {
        // (unanswered by the end of its last month, the cabinet takes it as a refusal: so it never folds away)
        const left = (gov as { head?: { left?: number } | null }).head!.left ?? 1;
        out.push({ k: 'page:cabinet', t: 'THE CABINET WANTS A HEAD', tip: `The cabinet asks you to dismiss ${(gov as { head?: { name: string } | null }).head!.name}. Open THE CABINET to dismiss him or stand by him.`, tone: left <= 1 ? 2 : 1 });
      } else if ((gov as { promise?: { town: string; left: number } | null }).promise && (gov as { promise?: { town: string; left: number } | null }).promise!.left <= 2) {
        const pr = (gov as { promise?: { town: string; left: number } | null }).promise!;
        out.push({ k: 'page:cabinet', t: pr.left <= 1 ? 'YOUR PROMISE IS DUE THIS MONTH' : 'YOUR PROMISE IS DUE NEXT MONTH', tip: `You promised the cabinet ${pr.town}. Open THE CABINET.` });
      } else if (d && d.issued === s.turn) {
        out.push({ k: 'page:cabinet', t: 'A NEW DIRECTIVE', tip: `${d.by}: ${d.title}. ${d.text} Open THE CABINET.` });
      } else if (d && d.left <= 2) {
        out.push({ k: 'page:cabinet', t: d.left <= 1 ? 'A DIRECTIVE IS DUE THIS MONTH' : 'A DIRECTIVE IS DUE NEXT MONTH', tip: `${d.title}. ${d.progress} Open THE CABINET.` });
      }
    }
  } catch { /* no government in this game */ }
  // Sieges: a town of the player's shut in, and towns his armies stand round.
  try {
    const all = pictureSieges(s).filter((v) => v.by);
    // (Rules 84.2.6.) A siege whose guns are left alone has its own row, in the rules' words: it is not said twice.
    const lone = new Set(pictureGunsAlone(s).map((a) => a.region));
    const mine = all.filter((v) => v.holder === me.id), theirs = all.filter((v) => v.by === me.id && !lone.has(v.region));
    if (mine.length) out.push({ k: `goto:${mine[0].region}`, t: mine.length === 1 ? `${mine[0].town.toUpperCase()} IS BESIEGED` : `${mine.length} OF YOUR TOWNS ARE BESIEGED`, tip: `${mine.map((v) => v.town).slice(0, 4).join(', ')}: ${mine[0].lines[mine[0].lines.length - 1]} Attack the army round it to raise the siege, or let the garrison sally out.` });
    // (Brian, 18 November 2026: he had beaten an army into its town and found no way to attack it again. A press takes the
    // besieging army in hand at the town, where its own card carries STORM <TOWN>.)
    // (The playtest of 24 December 2026: YOU BESIEGE BATAVIA stood two months while the town's own card offered a
    // storm at 96 chances in a hundred. The row's own words: where a storm can be ordered this month, and the odds as
    // the town's card says them, stormOutlook. Which rows the list has, and their order, are as they were.)
    if (theirs.length) {
      const storms = theirs.slice(0, 4).flatMap((v) => {
        try {
          if (whyNotStormTown(s, v.region) !== null) return [];
          const o = stormOutlook(s, v.region);
          return [o ? `${v.town}, at about ${Math.round(o.chance * 100)} chances in a hundred` : v.town];
        } catch { return []; }
      });
      const offer = storms.length ? ` A storm can be ordered this month at ${storms.join('; ')}.` : '';
      out.push({ k: `siege:${theirs[0].region}`, t: theirs.length === 1 ? `YOU BESIEGE ${theirs[0].town.toUpperCase()}` : `YOU BESIEGE ${theirs.length} TOWNS`, tip: `${theirs.map((v) => v.town).slice(0, 4).join(', ')}. Starve it out, or storm it: a press takes your army there in hand, and STORM on its card attacks the town.${offer}` });
    }
  } catch { /* a campaign from history has no sieges */ }
  // His corps that hunger takes this month or next: they carry stores for about three months, then lay down their arms.
  // (One shut in a besieged town is that town's row, above.)
  try {
    ensureSupply(s);
    const shut = new Set(pictureSieges(s).filter((v) => v.by && v.holder === me.id).map((v) => v.region));
    const starving = s.corps.filter((c) => !c.dead && c.nat === me.id && !shut.has(c.reg)).map((c) => ({ c, left: handsUpIn(s, c) }))
      .filter((x): x is { c: Corps; left: number } => x.left !== null && x.left <= 2).sort((a, b) => a.left - b.left || b.c.divs * b.c.str - a.c.divs * a.c.str);
    const now = starving.filter((x) => x.left <= 1), named = (now.length ? now : starving), n = starving.length;
    if (n) {
      const who = listNames(named.map((x) => `${x.c.name} ${inOrAt(s.regions[x.c.reg])}`));
      out.push({
        k: `goto:${named[0].c.reg}`, tone: now.length ? 2 : 1, t: n === 1 ? 'A CORPS HAS NO SUPPLIES' : `${n} CORPS HAVE NO SUPPLIES`,
        // (The Pacific playtest, 24 December 2026.) The month is named, as the landing card now names it: "this month"
        // a month after a card that said "about two months" read as a month taken away, when both count the same
        // month-ends (game.ts monthsUnfed). And the way out is the map's own: by sea where the corps' ground ends at
        // the water, the ground to take where the rules can name it (unfedAdvice).
        tip: `${upFirst(theWords(who))} will lay down ${named.length === 1 ? 'its' : 'their'} arms when ${now.length ? 'this month' : 'next month'} ends (${monthOf(s.turn + (now.length ? 0 : 1))})${now.length && n > now.length ? `, and ${n - now.length === 1 ? 'another corps' : `${inWords(n - now.length)} more corps`} a month later` : ''}. ${unfedAdvice(s, me.id, named.map((x) => x.c.reg), n === 1)}`,
      });
    }
  } catch { /* the list stands without the row */ }
  // (Release 2, takenheld.ts) Ground of his that nobody holds goes back to its people: a press goes where one corps would hold the most of it.
  const thin = takenRow(s);
  if (thin) out.push({ k: `goto:${thin.reg}`, tone: thin.tone, t: thin.t, tip: thin.tip });
  // Trade: a route cut, or a trading house idle with a country ready to sign.
  const book = pictureTrade(s);
  if (book) {
    const cut = book.deals.filter((d) => d.state === 'cut').length;
    if (cut) out.push({ k: 'page:trade', t: cut === 1 ? 'A TRADE ROUTE IS CUT' : `${cut} TRADE ROUTES ARE CUT`, tip: 'An agreement pays nothing while its route is cut. Open TRADE AGREEMENTS to see which, and why.' });
    else if (book.houses > book.used && book.pc >= book.cost && book.anyReady()) {
      out.push({ k: 'page:trade', t: 'A TRADING HOUSE STANDS IDLE', tip: 'A country is ready to sign a trade agreement, and you have a trading house free for it. It would pay into the treasury every month.', cls: 'house', said: 'a trading house stands idle (TRADE AGREEMENTS)' });
    }
  }
  // (Version 86, the design director's b448; the UI director, 18 November 2026.) His crowded airfields, in one row:
  // a single field names its place ("OREL'S AIRFIELD IS CROWDED"), with "AN AIRFIELD IS CROWDED" only where the name
  // will not fit; several are counted. The rules' own sentence is its hover, and a press opens the worst field.
  try {
    const air = everyAirRule as Record<string, unknown>;
    const fieldsOf = air['crowdedFields'] as ((g: Game, nat: string | null) => { region: number }[]) | undefined;
    const rowOf = air['crowdedRow'] as ((g: Game, cs: { region: number }[]) => string) | undefined;
    const crowded = fieldsOf ? fieldsOf(s, me.id) : [];
    if (crowded.length && rowOf) {
      const named = `${(s.regions[crowded[0].region]?.name ?? '').toUpperCase()}'S AIRFIELD IS CROWDED`;
      out.push({
        k: `field:${crowded[0].region}`,
        t: crowded.length > 1 ? `${crowded.length} AIRFIELDS ARE CROWDED` : named.length <= 34 ? named : 'AN AIRFIELD IS CROWDED',
        tip: ((row: string) => (/[.!?]$/.test(row) ? row : `${row}.`))(rowOf(s, crowded)),
      });
    }
  } catch { /* rules before Version 86 */ }
  // (Damaged cities) Towns of his in ruins that the treasury can repair now.
  // (The campaign playtest of 22 December 2026: "LONDON IS IN RUINS" stood here at 6 per cent for a whole war.) A town
  // is IN RUINS from two fifths, DAMAGED below that; and one whose damage costs nothing a month is no chore, so it
  // stays on the page and off this list.
  const ruins = pictureDamaged(s).filter((t) => t.why === null && shown(t.lost) > 0);
  if (ruins.length) {
    const word = ruins.every(inRuins) ? 'IN RUINS' : 'DAMAGED';
    const one = `${ruins[0].town.toUpperCase()} IS ${word}`;
    out.push({
      k: 'page:repairs', t: ruins.length > 1 ? `${ruins.length} TOWNS ${word}` : one.length <= 34 ? one : `A TOWN IS ${word}`, tip: `${listNames(ruins.map((t) => `${t.town} (${t.pct}%)`))}: ${ruins.length > 1 ? 'they pay' : 'it pays'} that much less until repaired. Open DAMAGED TOWNS to repair them.`,
      // (A standing job with its number: once folded it is news again only when a quarter more towns are damaged.)
      cls: 'ruins', n: ruins.length, said: `${ruins.length > 1 ? `${ruins.length} towns are` : `${ruins[0].town} is`} ${word === 'IN RUINS' ? 'in ruins' : 'damaged'} (DAMAGED TOWNS)`,
    });
  }
  // (Release 2, the spies thread of 24 November 2026: Brian played and saw no spies.) The secret service asks for him
  // while an enemy agent his hunters uncovered is still at large, and in the month his network opens the war.
  try {
    const room = pictureSpies(s);
    const found = room?.found ?? [];
    if (room && found.length) {
      // ('a' or 'an' by the sound: an Italian watcher, a Ukrainian agent)
      const aOrAn = (w: string): string => (/^[AEIOU]/i.test(w) && !/^(Uru|Ukr|Uni|Eu|Use|Usu)/i.test(w) ? 'an' : 'a');
      const what = (f: (typeof found)[number]): string => `${s.nations[f.nat]?.adj ?? 'enemy'} ${f.watch ? 'watcher' : 'agent'} ${inOrAt(s.regions[f.reg])}`;
      const watchers = found.filter((f) => f.watch).length;
      out.push({
        k: 'page:spies',
        t: found.length === 1 ? (found[0].watch ? 'AN ENEMY WATCHER IS UNCOVERED' : 'AN ENEMY AGENT IS UNCOVERED') : `${found.length} ENEMY AGENTS ARE UNCOVERED`,
        tip: `${upFirst(theWords(listNames(found.slice(0, 3).map((f) => `${aOrAn(what(f))} ${what(f)}`))))}${found.length > 3 ? ' and more' : ''}. ${watchers === found.length ? 'A watcher helps their side\'s attacks until arrested.' : watchers ? 'A saboteur strikes when their time comes, and a watcher helps their side\'s attacks, until arrested.' : 'A saboteur strikes when their time comes unless arrested.'} They stand on the map in their country\'s colours. Open THE SECRET SERVICE to arrest ${found.length === 1 ? 'them' : 'each'}${room.doubles ? ' or turn them' : ''}.`,
      });
    }
    const laid = room ? room.agents.filter((a) => s.intel.agents.find((x) => x.id === a.id)?.net && a.atWork && s.intel.agents.find((x) => x.id === a.id)?.ready === s.turn) : [];
    if (room && laid.length && s.turn === (s.flags.openFrom ?? 1)) {
      const doing = (a: (typeof laid)[number]): string => `${a.name} ${a.mission === 'guard' ? 'on guard' : a.mission === 'hunt' ? 'hunting enemy agents' : 'watching'} ${inOrAt(s.regions[a.reg])}`;
      out.push({
        k: 'page:spies', t: 'YOUR SPIES ARE IN PLACE',
        tip: `Your secret service has ${laid.length === 1 ? 'one agent' : `${inWords(laid.length)} agents`} in place: ${theWords(listNames(laid.map(doing)))}. They stand on the map, the figures with a newspaper: click one to see what they see and give them other work. Open THE SECRET SERVICE.`,
      });
    }
  } catch { /* rules without the secret war */ }
  // (Release 2, atom.ts) A bomb in hand and no strike armed: from the month a bomb is ready until he has opened THE
  // ATOMIC PROJECT once after that (the UI director: a bomb kept in hand is a choice, not a chore; the count stays on the page).
  const atom = atomOn(s) ? me.atom : undefined;
  if (atom?.bombs && !(atom.armed && atom.armed[0] === s.turn) && atom.struck !== s.turn && (atom.seen === undefined || atom.seen < (atom.fresh ?? atom.ready ?? 0))) {
    out.push({ k: 'page:atom', t: atom.bombs === 1 ? 'AN ATOMIC BOMB IS READY' : `${atom.bombs} ATOMIC BOMBS ARE READY`, tip: 'A bomb is carried by a raid of four-engined bombers on an enemy city that is not a capital. Open THE ATOMIC PROJECT to choose the city, or keep it in hand.' });
  }
  // Nothing on order at all, with money in the treasury for something the arsenal offers. (The door is named as the
  // game in hand shows it: BUILD behind the 3D game's one BUILD door, doorwords.ts.)
  // (Release 2; the campaign playtest of 22 December 2026.) Also where all the treasury runs to is a corps smaller than
  // its arm's own, which the board now offers (boardSize): a small country's first division is such an order.
  const smallOne = (): boolean => { try { const net = netOnce(s, me.id); return pictureOffers(s).some((o) => boardSize(s, me.id, o, net)?.ok === true); } catch { return false; } };
  if (me.queue.length === 0 && (pictureOffers(s).some((o) => !o.why) || smallOne())) {
    out.push({
      k: 'arsenal', t: 'NOTHING IS ON ORDER',
      // (The playtest of 24 December 2026: while the southern army gathers it takes the month's money, and the row
      // said nothing was being raised. The row's own words only: when it shows and where it stands are unchanged.)
      tip: ((): string => {
        const plain = `Nothing is being raised or built, and there is ${inHand(me.pp).toLocaleString('en-US')} in the treasury. Open ${orderDoor()} to order corps, aircraft, ships or works.`;
        try {
          const v = seatView(s);
          if (!v || v.state !== 'gathering') return plain;
          return parleyWords(ROADS.seat.says.todoGathering, { pp: inHand(me.pp).toLocaleString('en-US'), month: Math.round(shown(v.month)).toLocaleString('en-US'), left: seatLeftWords(v), door: orderDoor() });
        } catch { return plain; }
      })(),
    });
  }
  // (Release 2, the home front board; Brian, 25 November 2026.) Money in hand and towns with the builders free: the
  // chips named idle generals and idle design teams and never an idle town. Only where the game shows the board.
  if (homeFrontOn()) {
    let can = 0;
    try { can = civicReady(s, me.id); } catch { can = 0; }
    // (Release 2, townqueue.ts; the design director: "the towns chip counts it") Queued buildings waiting for money.
    let waits: { name: string; short: number }[] = [];
    try { waits = townQueueOn(s) ? queueHeads(s, me.id).filter((h) => !h.after && h.short > 0) : []; } catch { waits = []; }
    const waitWords = waits.length ? ` ${waits.slice(0, 3).map((w) => `${upFirst(w.name)} waits for ${w.short.toLocaleString('en-US')} more.`).join(' ')}${waits.length > 3 ? ` And ${waits.length - 3} more wait.` : ''}` : '';
    if (can > 0) {
      out.push({
        k: 'page:home', t: `${can === 1 ? 'A TOWN CAN BUILD' : `${can} TOWNS CAN BUILD`}${waits.length ? `  \u00B7  ${waits.length} WAITING` : ''}`,
        tip: `${can === 1 ? 'One of your towns has' : `${can} of your towns have`} the builders free and something the treasury can pay for: it holds ${inHand(me.pp).toLocaleString('en-US')}. Open ${townsDoor()} to build in each with one press.${waitWords}`,
        cls: 'towns', said: `${can === 1 ? 'a town' : `${can} towns`} can build (${townsDoor()})`,
      });
    } else if (waits.length) {
      out.push({
        k: 'page:home', t: waits.length === 1 ? 'A QUEUED BUILDING WAITS' : `${waits.length} QUEUED BUILDINGS WAIT`,
        tip: `The treasury holds ${inHand(me.pp).toLocaleString('en-US')}.${waitWords} Each is ordered for you at the opening of a month once it can be paid for. Open ${townsDoor()} to see the queues.`,
        cls: 'queue', n: waits.length, said: `${waits.length === 1 ? 'a queued building waits' : `${waits.length} queued buildings wait`} for money (${townsDoor()})`,
      });
    }
  }
  // (Version 66) What belongs to a desk the staff runs is the staff's to deal with: it does not ask for the player's attention.
  // (Release 2, the desk split: trade, repairs and the towns' building are towns and trade's.)
  const theirs: Record<string, DeskId> = { research: 'research', arsenal: 'build', 'page:trade': 'towns', 'page:spies': 'spies', 'page:repairs': 'towns', 'page:home': 'towns' };
  // (a crowded field is the air desk's, as in the browser: its row is not shown while the staff runs the air war)
  return out.filter((t) => { const desk = t.k.startsWith('field:') ? ('air' as DeskId) : theirs[t.k]; try { return !(desk && staffRunsDesk(s, desk)); } catch { return true; } });
}

function alertsOf(s: Game): string[] {
  const out: string[] = [];
  if (!s.human) return out;
  const act = lastAct(s);
  if (act?.winner) out.push(`${upFirst(theName(s, act.winner))} has won the world.`);
  else if (act?.open && !act.peace) out.push('The war between the alliances is decided. Open DIPLOMACY and choose THE LAST ACT.');
  // (Version 59) The reserve of men running low, and a cabinet that has begun to doubt the player.
  try {
    const m = pictureMen(s);
    if (m && (m.word === 'Short' || m.word === 'Spent')) out.push(m.word === 'Spent' ? (m.oneIn > 0 && m.classMen < MEN_PER_DIV ? `The reserve of men is spent: the men for one new division are about ${m.oneIn === 1 ? 'a month' : `${m.oneIn} months`} away.` : 'The reserve of men is spent: nothing new can be raised until more come of age.') : `The reserve of men is short. ${m.line}`);
    const gov = pictureGov(s);
    if (gov?.mine && gov.doubts) out.push(`The cabinet doubts you.${gov.withheld ? ` ${gov.withheld}` : ''} Open DIPLOMACY, THE CABINET.`);
    const talk = gov as (typeof gov & { head?: { name: string; left: number } | null; promise?: { town: string; left: number } | null }) | null;
    if (talk?.mine && talk.head) out.push(`The cabinet wants ${talk.head.name} dismissed, and an answer ${talk.head.left <= 1 ? 'this month' : `within ${talk.head.left} months`}. Open DIPLOMACY, THE CABINET.`);
    if (talk?.mine && talk.promise && talk.promise.left <= 1) out.push(`Your promise of ${talk.promise.town} falls due this month.`);
  } catch { /* neither rule in this game */ }
  return out;
}

const pct = (x: number): string => `${Math.round(x * 100)}%`;

// (The UI director's ruling of 22 November, release 2: an agent's row in the room carries only the work that can be
// done where the agent stands, the work in force, SEND and RETIRE; the rest is one plain line saying what it needs.)
// What each barred piece of work needs, read from the rules' own reason (never from the work's name: a railway already
// cut has a railway, and a field with fighters but no bombers has aircraft). A reason no place can mend (a great
// power draws its own plans, a country already has them, the campaign has no such work, home work abroad) is left
// out; the peace, work already done this month and lying low are said once in the rules' own words.
const WORK_NEEDS: [RegExp, string][] = [
  [/keeps its books in its capital/, 'a capital'],
  [/^There is no industry /, 'a factory'],
  [/^No factory .* is left to wreck/, 'a working factory'],
  [/^No railway runs through /, 'a railway'],
  [/^There is no oilfield /, 'an oilfield'],
  [/^No enemy bomber group flies from /, 'enemy bombers on the field'],
  [/^No enemy air group flies from /, 'enemy aircraft on the field'],
  [/are kept by the great powers|keeps its plans at home|keeps its (.+ )?plans at /, "a great power's plans"],
];
const WORK_NEVER = /^Not in this campaign\.$|only on friendly ground\.$|on its own designs\.$|develops its own |^Every country here |already \S+ .* on \S+ designs\.$| designs once |^Only the great powers develop /;
const orList = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} or ${xs[xs.length - 1]}`);
// (The UI director, 22 November: a count in a sentence is a word, "Four more need", "with one agent on guard".)
const NUMBER_WORDS = ['no', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten', 'eleven', 'twelve'];
const inWords = (n: number): string => NUMBER_WORDS[n] ?? String(n);
/** Months still to run, this month counted: "this month", "this month and next", "this month and two more". */
const monthAndMore = (left: number): string => (left <= 1 ? 'this month' : left === 2 ? 'this month and next' : `this month and ${inWords(left - 1)} more`);
function barredLine(missions: { id: string; ok: boolean; now: boolean; why: string }[], o: { host: string; restSaid: boolean }): string {
  const atPeace = (m: { why: string }): boolean => /^You are at peace with /.test(m.why);
  const peace = `You are at peace with ${o.host}: sabotage would be an act of war.`;
  const barred = missions.filter((m) => !m.ok && !m.now && !WORK_NEVER.test(m.why) && !(o.restSaid && /lying low/.test(m.why)))
    .map((m) => (atPeace(m) ? { ...m, why: peace } : m));
  if (!barred.length) return '';
  const whys = [...new Set(barred.map((m) => m.why))];
  if (whys.length === 1) return whys[0]; // (one cause, one sentence: the card's own rule)
  const told: string[] = [], needs: string[] = [];
  let n = 0, yet = 0;
  for (const m of barred) {
    const need = WORK_NEEDS.find(([re]) => re.test(m.why))?.[1];
    if (need) { n++; if (!needs.includes(need)) needs.push(need); continue; }
    if (/ yet: there are no plans to steal\.$/.test(m.why)) { yet++; continue; }
    if (!told.includes(m.why)) told.push(m.why);
  }
  // (bombers are aircraft: a field that has none needs no second word for them)
  const say = needs.includes('enemy aircraft on the field') ? needs.filter((x) => x !== 'enemy bombers on the field') : needs;
  return [
    n ? `${n === 1 ? 'One more needs' : `${upFirst(inWords(n))} more need`} ${orList(say)} here.` : '',
    yet ? `${yet === 1 ? 'One more has' : `${upFirst(inWords(yet))} more have`} no plans to steal here yet.` : '',
    ...told,
  ].filter(Boolean).join(' ');
}

const aAnWord = (w: string): string => (/^[AEIOU]/i.test(w) ? 'an' : 'a');

/**
 * (Release 2, spyreport.ts; Brian, 9 December 2026 23:04Z: "How do we have the spy intel show in a report? Some of it is
 * real and some is fake", and his pick of 10 December 13:00Z, ghosts on the map and in the odds.) THE INTELLIGENCE
 * REPORT: each enemy's counter-intelligence, every army his agents have in view as reported, graded by its source and
 * stamped where it is checked, with PHOTOGRAPH IT on each line still open; what makes a report sure; his agents' records.
 */
function spyReportPage(s: Game): Page | null {
  const v = reportView(s, photographedNow(s));
  if (!v || !s.human) return null;
  const up = humanUp(s);
  // Where a reconnaissance flight of his could go this month (none on another's month).
  let reach = new Set<number>();
  try { if (up) reach = new Set(raidStopsFor(s, 'recon', -1).filter((t) => !t.sea).map((t) => t.id)); } catch { reach = new Set(); }
  // (Release 2, spychecks.ts: night patrols, to the enemy armies beside his front.)
  const places = patrolPlaces(s), beside = new Map(places.map((x) => [x.region, x]));
  const patrolButton = (reg: number): PageButton => { const x = beside.get(reg)!; return { label: x.out ? 'PATROL OUT' : 'SEND A PATROL', act: `spyrep:patrol:${reg}`, ok: x.ok, tip: x.tip }; };
  const pips = (n: number): string => '\u25CF'.repeat(n) + '\u25CB'.repeat(4 - n);
  const tone = (grade: string): string => (grade === 'SURE' ? 'green' : grade === 'LIKELY' ? '' : grade === 'POSSIBLE' ? 'amber' : 'red');
  const rows: PageRow[] = v.lines.map((l) => {
    const nat = s.nations[l.nat];
    const stamp = l.checked === 'FALSE' ? 'FALSE' : l.checked === 'CONFIRMED' ? 'CONFIRMED' : 'Checked: not yet';
    const lines = [l.source, `How sure: ${pips(GRADE_PIPS[l.grade])}  ${l.grade}`, `${stamp}${l.why && l.checked !== 'NOT YET' ? `: ${l.why}` : ''}`, ...(l.checked === 'NOT YET' && l.why ? [l.why] : [])];
    const tones = ['muted', tone(l.grade), l.checked === 'FALSE' ? 'red' : l.checked === 'CONFIRMED' ? 'green' : 'muted', ...(l.checked === 'NOT YET' && l.why ? ['muted'] : [])];
    const can = l.open && reach.has(l.reg);
    const patrol = l.open && patrolsOn(s) && beside.has(l.reg) ? [patrolButton(l.reg)] : [];
    return {
      nat: l.nat, title: `${l.place}  \u00B7  ${nat?.adj ?? l.nat}: ${l.what}`, lines, tones,
      buttons: l.open ? [{ label: 'PHOTOGRAPH IT', act: `spyrep:photo:${l.reg}`, ok: can, tip: can ? `A few aircraft fly over ${placeName(l.place)}: every army there and beside it is seen as it is, and a false report is found out. They may not all come back.` : up ? `No air group of yours can reach ${placeName(l.place)} this month, or every group has flown its reconnaissance.` : 'It is not your month.' }, ...patrol] : [],
    };
  });
  // (Release 2, spychecks.ts: the neutral papers' stories, each to photograph or stamped, and the papers to read.)
  const papers = papersFor(s), stories = s.intel.press ?? [];
  const live = new Set(pressOf(s).map((x) => x.id));
  const press: PageRow[] = stories.filter((x) => x.out || live.has(x.id)).sort((a, b) => Number(!!a.out) - Number(!!b.out) || b.turn - a.turn || a.id - b.id).map((x) => {
    const r = s.regions[x.reg], can = reach.has(x.reg);
    return {
      nat: x.nat, title: `${r.name}  \u00B7  ${s.nations[x.nat]?.adj ?? x.nat}: ${pressWords(x)}`,
      lines: [`${paperName(x.paper)} \u00B7 ${x.turn === s.turn ? 'this month' : "last month's news"}`, `How sure: ${pips(GRADE_PIPS.DOUBTFUL)}  DOUBTFUL`, x.out ? `${x.out.so ? 'CONFIRMED' : 'FALSE'}: ${x.out.text}` : 'Checked: not yet'],
      tones: ['muted', 'red', x.out ? (x.out.so ? 'green' : 'red') : 'muted'],
      buttons: x.out ? [] : [{ label: 'PHOTOGRAPH IT', act: `spyrep:photo:${x.reg}`, ok: can, tip: can ? `A few aircraft fly over ${placeName(r.name)}: every army there and beside it is seen as it is, and the story is stamped true or false. They may not all come back.` : up ? `No air group of yours can reach ${placeName(r.name)} this month, or every group has flown its reconnaissance.` : 'It is not your month.' }],
    };
  });
  const paperRows: PageRow[] = papers.map((p) => {
    const on = readsPaper(s, p.id), why = whyNoPaper(s, p.id);
    return {
      nat: p.nat, title: `${paperName(p.id)}  \u00B7  ${on ? 'your people read them' : 'not read'}`,
      lines: [on ? `${paperCost().toLocaleString('en-US')} a month. New stories come with each month.` : why ?? `${paperCost().toLocaleString('en-US')} a month. This month's stories come at once.`], tones: ['muted'],
      buttons: [on
        ? { label: 'STOP READING THEM', act: `spyrep:paper:${p.id}:off`, ok: up, tip: 'No more is paid from next month. The stories already printed stand until they are checked or old.' }
        : { label: `READ THE ${p.place.toUpperCase()} PAPERS  \u00B7  ${paperCost().toLocaleString('en-US')} A MONTH`, act: `spyrep:paper:${p.id}:on`, ok: up && why === null, tip: up ? why ?? `Your people in ${p.place} send home what its papers print of enemy armies, far beyond your agents' reach. About half of it is so. The rest is propaganda, and nothing says which is which.` : 'It is not your month.' }],
    };
  });
  const out = patrolsOut(s).map((p): PageRow => ({ nat: s.human!, title: `${s.regions[p.reg].name}  \u00B7  a patrol of ${s.corps.find((c) => c.id === p.corps)?.name ?? 'yours'}`, lines: ['Out there now. It comes back as next month opens, if it is not caught.'], tones: ['muted'], buttons: [] }));
  // (Armies beside his front that no agent reports on: a patrol can name them too.)
  const front = places.filter((x) => x.ok && !v.lines.some((l) => l.reg === x.region && l.open)).map((x): PageRow => ({ nat: s.regions[x.region].ctrl, title: `${s.regions[x.region].name}  \u00B7  no agent of yours reports on it`, lines: ['An enemy army stands there, seen from your front only.'], tones: ['muted'], buttons: [patrolButton(x.region)] }));
  const date = turnToDate(s.turn).label;
  // (Release 2, captured.ts) The orders he holds, each in its sentence, while that rule is on.
  const held: PageRow[] = capturedOn(s) ? ordersView(s).map((o) => ({ nat: o.from, title: `${o.place}  \u00B7  ${s.nations[o.from]?.adj ?? o.from} orders, good until the end of ${o.untilLabel}`, lines: [o.line], buttons: [], tones: [''] })) : [];
  // (Release 2, staffdummy.ts) What an enemy staff's dummy armies are and how they are found out, while that rule works.
  const rubber = enemyDummyHelp(s);
  return {
    id: 'spyreport', title: 'THE SECRET SERVICE  \u00B7  INTELLIGENCE REPORT',
    headline: `${date}: what your agents found`,
    note: `Not all of it is true. Enemy counter-intelligence plants false news: rubber tanks, a radio unit playing a corps' traffic. A better agent sees through more of it, and the service grades every line by how far it trusts the source. ${v.seen ? `${v.seen === 1 ? 'One line not checked stands' : 'Lines not checked stand'} on your map with a question mark and a REPORTED tag, and your attack odds count ${v.seen === 1 ? 'it' : 'them'}, until checked.` : 'A line not checked stands on your map with a question mark, and your attack odds count it, until checked.'}`,
    top: [{ label: 'BACK TO THE SECRET SERVICE', act: 'open:spies', ok: true, tip: '' }],
    sections: [
      ...(v.ci.length ? [{ heading: 'ENEMY COUNTER-INTELLIGENCE', text: '', rows: v.ci.map((c) => ({ nat: c.nat, title: `${s.nations[c.nat]?.adj ?? c.nat} counter-intelligence: ${c.word}`, lines: [c.text], tones: [c.word === 'STRONG' ? 'red' : c.word === 'FAIR' ? 'amber' : ''], buttons: [] })) }] : []),
      ...(held.length ? [{ heading: 'CAPTURED ORDERS', text: 'Taken with an enemy general as his corps was destroyed. Until the month named, your map shows his armies round the place as they stand, and the arrows of his plan.', rows: held }] : []),
      { heading: 'WHAT YOUR AGENTS FOUND', text: rows.length ? '' : 'None of your agents abroad has an army in view this month. Send agents to watch enemy ground, and their reports come in here.', rows },
      ...(out.length || front.length ? [{ heading: 'NIGHT PATROLS', text: '', rows: [...out, ...front] }] : []),
      ...(papers.length ? [{ heading: 'WHAT THE NEUTRAL PAPERS SAY', text: press.length ? '' : 'The papers of neutral countries write of armies far beyond your agents\' reach. A cheap source, and always a doubtful one.', rows: [...paperRows, ...press] }] : []),
      { heading: 'WHAT MAKES A REPORT SURE', text: "Your agent's rank against the enemy's counter-intelligence. Seen with its own eyes beats heard next door. This month's news beats last month's. A second agent who reports the same moves a line up a grade, though both can be fooled. An agent once fooled is trusted less for a few months. An air photograph, a second agent who sees through it, or a battle finds a false line out: then it leaves your map." + (prisonersOn(s) ? ' Win a battle, and its prisoners name the armies beside it: real ones are confirmed, false ones found out.' : '') + (patrolsOn(s) ? ' A night patrol from a corps beside an enemy army comes back next month with the truth of it, if it is not caught.' : ''), rows: [] },
      ...(rubber ? [{ heading: "THE ENEMY'S DUMMY ARMIES", text: rubber, rows: [] }] : []),
      { heading: "YOUR AGENTS' RECORDS", text: v.records.length ? v.records.map((r) => `${r.name}: ${r.saw ? `saw through ${r.saw === 1 ? 'one plant' : `${inWords(r.saw)} plants`}` : 'has seen through no plant yet'}${r.wrong ? `, fooled ${r.wrong === 1 ? 'once' : r.wrong === 2 ? 'twice' : `${inWords(r.wrong)} times`}` : ''}.`).join(' ') : 'No plant has been seen through or found out yet.', rows: [] },
    ],
  };
}

function spiesPage(s: Game, region: number): Page | null {
  const room = secretService(s);
  if (!room) return null;
  const up = humanUp(s) && !onEve(s);
  const here = s.regions[region];
  // (Release 2, spyops.ts) Dummy armies, armed partisans and prisoners, where their switches are on.
  const ops = opsView(s, s.human ?? '', region);
  const rows: PageRow[] = room.agents.map((a) => {
    const whySend = here ? whyNotSendAgent(s, a.id, region) : 'Pick the agent up on the map and right-click where they should go; or click a province on the map and open the room again.';
    const buttons: PageButton[] = a.missions.filter((m) => m.now || m.ok).map((m) => ({
      label: m.now ? `${m.label.toUpperCase()} (NOW)` : m.label.toUpperCase(), act: `spy:mission:${a.id}:${m.id}`, ok: up && m.ok && !m.now,
      tip: `${m.text}${m.success !== null ? ` Chance of success ${pct(m.success)}.` : ''}${a.abroad ? ` Chance of being caught ${pct(m.caught)}.` : ''}${m.ok ? '' : ` ${m.why}`}`,
    }));
    buttons.push({ label: here ? `SEND TO ${here.name.toUpperCase()}` : 'SEND TO A PROVINCE', act: `spy:send:${a.id}`, ok: up && !!here && whySend === null && here.id !== a.reg, tip: whySend ?? `The agent travels to ${here ? placeName(here.name) : 'the province selected on the map'} and sets to work there.` });
    // (Release 2, spycraft.ts; Brian 9 December 2026: yes to Night drop, Cover stories and Radio hunters.) The night drop
    // beside SEND; a cover the agent can take now; the other way to report.
    if (dropOn(s) && here && s.human && here.id !== a.reg) {
      const whyDrop = whyNotDrop(s, s.human, a.id, region);
      buttons.push({ label: `DROP ON ${here.name.toUpperCase()} BY NIGHT  \u00B7  ${dropCost().toLocaleString('en-US')}`, act: `spy:drop:${a.id}`, ok: up && whyDrop === null, tip: whyDrop ?? `A bomber drops the agent by parachute over ${placeName(here.name)} tonight: at work there this month, not next. The landing adds ${dropRiskPct()}% to the chance of being caught in the first month.` });
    }
    for (const c of a.covers ?? []) if (!c.now && c.ok) buttons.push({ label: c.id === 'plain' ? 'DROP THE COVER' : `COVER: ${c.label.toUpperCase()}`, act: `spy:cover:${a.id}:${c.id}`, ok: up, tip: c.text });
    for (const r of a.radios ?? []) if (!r.now) buttons.push({ label: r.id === 'rarely' ? 'REPORT RARELY' : 'REPORT OFTEN', act: `spy:radio:${a.id}:${r.id}`, ok: up && r.ok, tip: r.ok ? r.text : `${r.text} ${r.why}` });
    // (Release 2, spyops.ts: arm the resistance) Rifles for the partisans, for an agent at work in occupied ground.
    if (armsOn(s) && s.human && a.atWork && a.abroad) {
      const whyArm = whyNotArm(s, s.human, a.id);
      if (whyArm === null || !/occupied ground/.test(whyArm)) buttons.push({ label: `ARM THE PARTISANS  \u00B7  ${armsCost().toLocaleString('en-US')}`, act: `spy:arms:${a.id}`, ok: up && whyArm === null, tip: whyArm ?? (ops.arms?.text ?? '') });
    }
    // (Release 2, escapelines.ts) An escape line, for an agent at work in occupied ground.
    if (escapeOn(s) && s.human && a.atWork && a.abroad) {
      const me = s.intel.agents.find((x) => x.id === a.id), runs = !!me && lineOpen(s, me), whyLine = runs ? null : whyNotLine(s, s.human, a.id);
      if (runs) buttons.push({ label: 'CLOSE THE ESCAPE LINE', act: `spy:line:${a.id}`, ok: up, tip: 'Nobody new is hidden and nothing more is paid. The men already on their way still come home.' });
      else if (whyLine === null || !/occupied ground/.test(whyLine)) buttons.push({ label: `OPEN AN ESCAPE LINE  \u00B7  ${lineCost()} A MONTH`, act: `spy:line:${a.id}`, ok: up && whyLine === null, tip: whyLine ?? lineText(me) });
    }
    buttons.push({ label: 'RETIRE', act: `spy:retire:${a.id}`, ok: up, tip: 'The agent leaves the service, which frees a place in it.', danger: true });
    // (The UI director, 22 November: "Berlin, in Germany: watching and reporting."; an agent at home cannot be caught,
    // so that line is only for one abroad.)
    const lines = [`${placeName(a.where, true)}, ${a.host === s.human ? 'at home' : `in ${theName(s, a.host)}`}: ${a.status}.`];
    if (a.wait > 0) lines.push(`At work in ${a.wait === 1 ? 'a month' : `${inWords(a.wait)} months`}.`);
    // (Release 2, spycraft.ts) The cover and the wireless, in one line, where either is on.
    const craft = [a.cover ? `Cover: ${a.cover === 'plain' ? 'none, a face in the crowd' : (a.covers ?? []).find((c) => c.id === a.cover)?.label.toLowerCase() ?? a.cover}.` : '', a.radio ? `Reports ${a.radio === 'rarely' ? 'rarely: last month\'s news, and safer' : 'often: fresh news'}.${a.vans ? ' Radio-detection vans are on the roads here.' : ''}` : '', a.landing ? `The night drop's landing adds ${pct(a.landing)} this month.` : ''].filter(Boolean).join(' ');
    if (craft) lines.push(craft);
    if (a.atWork && a.abroad) lines.push(`Chance of being caught this month: ${pct(a.caught)}.${a.rest > 0 ? ` Lying low for ${a.rest === 1 ? 'another month' : `${inWords(a.rest)} more months`} before another act of sabotage.` : ''}`);
    // (an agent in training has the month's wait above and no work yet; one on the road can be given its work for where
    // it is going, as the design director ruled on 22 November, so its row says what the rest would need there)
    const rest = a.training ? '' : barredLine(a.missions, { host: theName(s, a.host), restSaid: a.atWork && a.abroad && a.rest > 0 });
    if (rest) lines.push(rest);
    // (whole divisions, as the agent card counts them: a worn corps is not "2.9472 divisions")
    for (const x of a.sees.slice(0, 5)) { const d = Math.round(x.divs); lines.push(`In sight ${inOrAt(s.regions[x.reg])}: ${s.nations[x.nat]?.adj ?? x.nat} army, ${x.corps} corps, ${d} division${d === 1 ? '' : 's'}.`); }
    return { nat: a.nat, title: `${a.rank} ${a.name}`, lines, buttons };
  });
  const notes = room.notes.slice(0, 10).map((n) => `${turnToDate(n.turn).label}: ${theWords(n.text)}`);
  // (Ruling 151(c), switched on by Brian for release 2, 22 November.) The enemy agents his hunters uncovered, each
  // with ARREST; and (ruling 135) what his agents have read of the enemy's bombing orders.
  const found: PageRow[] = (room.found ?? []).map((f) => {
    const why = up ? whyNotArrestAgent(s, f.id) : 'Orders are given in your own month.';
    const buttons: PageButton[] = [{ label: 'ARREST', act: `spy:arrest:${f.id}`, ok: why === null, tip: why ?? (f.watch ? 'Arrest the agent: they map your defences no more.' : 'Arrest the agent before they can strike.') }];
    // (Double agents, Brian, 22 November, release 2: TURN beside ARREST.)
    if (room.doubles) {
      const whyTurn = up ? whyNotTurnAgent(s, f.id) : 'Orders are given in your own month.';
      buttons.push({ label: 'TURN', act: `spy:turn:${f.id}`, ok: whyTurn === null, tip: whyTurn ?? 'Turn the agent: they go back to their service and work for you, warning of every new agent the service sends and opening its books, until they are found out.' });
    }
    return { nat: f.nat, title: `${s.nations[f.nat]?.adj ?? 'Enemy'} ${f.watch ? 'watcher' : 'agent'} ${inOrAt(s.regions[f.reg])}`, lines: [`${f.text}. ${f.then}`], buttons };
  });
  // (Double agents) The player's own, each in an enemy service: name, which service, since when.
  const doubles: PageRow[] = (room.doubles ?? []).map((d) => ({ nat: d.of, title: `Double agent ${d.name}`, lines: [d.text], buttons: [] }));
  const orders = room.orders ?? [];
  // (Brian, 22 November, release 2: every country at war with him spies on him, a smaller one less.) Who, and how often.
  const who = room.threat.foes.map((f) => `${theName(s, f)} ${pct(room.threat.rate[f] ?? 0)}`).join(', ');
  // (Release 2, spyops.ts) The dummy armies standing, the partisans armed, the prisoners both ways. (The Mac's pictures,
  // 9 December 2026: a section with rows stands above YOUR AGENTS, where it is seen without scrolling past every agent;
  // one with only its words stays below.)
  // (Release 2, radiosilence.ts, escapelines.ts) His quiet armies, and the airmen his agents hide, where their switches are on.
  const hushHere = here && silenceOn(s) ? quietView(s, region) : null, hushed = quietList(s), lines = escapeView(s);
  const tally = (n: [number, number]): string => [n[0] ? `${n[0] === 1 ? 'one bomber crew' : `${inWords(n[0])} bomber crews`}` : '', n[1] ? `${n[1] === 1 ? 'one fighter pilot' : `${inWords(n[1])} fighter pilots`}` : ''].filter(Boolean).join(' and ');
  const opsSections: { heading: string; text: string; rows: PageRow[] }[] = [
      ...(silenceOn(s) ? [{ heading: 'RADIO SILENCE', text: `${hushed.length ? '' : 'Pick up an army of yours near the enemy and press RADIO SILENCE. '}${silenceText(s, "A quiet army's")}`, rows: hushed.map((q) => ({
        nat: s.human ?? '', title: `Quiet army ${inOrAt(s.regions[q.reg])}`, lines: [q.text],
        buttons: [{ label: 'BACK ON THE AIR', act: `silence:speak:${q.id}`, ok: up, tip: quietView(s, q.reg)?.tip ?? '' }],
      })) }] : []),
      ...(lines ? [{
        heading: 'ESCAPE LINES',
        text: `${lines.lines.length ? '' : `An agent at work in occupied ground can open one, from its own row below. ${lines.text} `}${tally(lines.home) ? `Home so far: ${tally(lines.home)}.` : ''}${tally(lines.taken) ? `${tally(lines.home) ? ' ' : ''}Never came home: ${tally(lines.taken)}.` : ''}`.trim(),
        rows: lines.lines.map((l) => ({
          nat: s.regions[l.reg].owner, title: l.open ? `Agent ${l.name}'s escape line ${inOrAt(s.regions[l.reg])}` : `Still on their way from ${placeName(l.place)}`,
          lines: [...(l.open ? [`${lines.cost} a month. It adds ${pct(l.risk)} to the chance that the agent is caught this month.`] : []), ...(l.hidden.length ? l.hidden.slice(0, 6).map((h) => `${h.text}. Home in ${h.due}.`) : ['Nobody is hidden there now.']), ...(l.hidden.length > 6 ? [`And ${inWords(l.hidden.slice(6).reduce((n, h) => n + h.men, 0))} more.`] : [])],
          buttons: l.open ? [{ label: 'CLOSE THE ESCAPE LINE', act: `spy:line:${l.agent}`, ok: up, tip: 'Nobody new is hidden and nothing more is paid. The men already on their way still come home.' }] : [],
        })),
      }] : []),
      ...(ops.dummy ? [{ heading: 'DUMMY ARMIES', text: ops.dummy.text, rows: ops.dummy.list.map((d) => ({ nat: s.human ?? '', title: `Dummy army ${inOrAt(s.regions[d.reg])}`, lines: [`${d.left === 1 ? 'Packed away at the end of this month.' : `Stands ${monthAndMore(d.left)}.`} ${d.text}`], buttons: [] })) }] : []),
      ...(ops.arms && ops.arms.list.length ? [{ heading: 'ARMED PARTISANS', text: ops.arms.text, rows: ops.arms.list.map((x) => ({ nat: s.regions[x.reg].owner, title: `Partisans ${inOrAt(s.regions[x.reg])}`, lines: [`Armed for ${monthAndMore(x.left)}. ${x.burned > 0 ? `Last month the partisans there and beside it burned ${x.burned.toLocaleString('en-US')} enemy lorries.` : 'No enemy column has been caught there yet.'}`], buttons: [] })) }] : []),
      ...(ops.swap && (ops.swap.held.length || ops.swap.cells.length) ? [{
        heading: 'PRISONERS', text: `${ops.swap.text}${ops.swap.cells.length ? ` You hold: ${ops.swap.cells.map((c) => `${aAnWord(c.adj)} ${c.adj} agent, arrested ${inOrAt(s.regions[c.at])}`).join('; ')}.` : ''}`,
        rows: ops.swap.held.map((h) => ({
          nat: h.by, title: `Agent ${h.name}, held by ${h.byName}`,
          lines: [`Caught ${inOrAt(s.regions[h.at])} in ${turnToDate(h.since).label}. ${h.danger}`],
          buttons: [{ label: `TRADE FOR ${aAnWord(s.nations[h.by]?.adj ?? 'enemy').toUpperCase()} ${(s.nations[h.by]?.adj ?? 'enemy').toUpperCase()} AGENT`, act: `spy:swap:${h.id}`, ok: up && h.why === null, tip: h.why ?? 'One for one: the enemy agent you hold goes home, and yours comes home on the road, with all its experience.' }],
        })),
      }] : []),
  ];
  const opsFirst = opsSections.filter((x) => x.rows.length), opsAfter = opsSections.filter((x) => !x.rows.length);
  return {
    id: 'spies', title: 'THE SECRET SERVICE',
    headline: `${room.agents.length} of ${room.most} agents in the service`,
    // (The UI director, 22 November, release 2: the head note in about 30 words; the quiet months say only "this month".)
    note: `Agents abroad see through the fog of war, read the enemy's books${room.orders ? ', steal orders' : ''} and sabotage. At home they stand guard. ${room.threat.foes.length ? `Enemy strike at home this month: ${pct(room.threat.chance)}, with ${room.threat.guards === 1 ? 'one agent' : `${inWords(room.threat.guards)} agents`} on guard.` : 'No enemy service is working against you at home this month.'}`,
    top: [
      { label: `RECRUIT AN AGENT  \u00B7  ${Math.round(room.cost).toLocaleString('en-US')}`, act: 'spy:recruit', ok: up && room.whyNotRecruit === null, tip: room.whyNotRecruit ?? 'A new agent joins the service, at home, and can be sent abroad.' },
      // (Release 2, spycraft.ts: radio hunters) The player's own vans, once.
      ...(room.vans && !room.vans.have ? [{ label: `BUILD RADIO-DETECTION VANS  \u00B7  ${room.vans.cost.toLocaleString('en-US')}`, act: 'spy:vans', ok: up && room.vans.why === null, tip: room.vans.why ?? room.vans.text }] : []),
      // (Release 2, spyreport.ts: the intelligence report) What his agents found, true and false.
      ...(liesOn(s) ? [{ label: 'INTELLIGENCE REPORT', act: 'open:spyreport', ok: true, tip: 'What your agents found this month, graded by how far the service trusts each source: some of it may be false.' }] : []),
      // (Release 2, spyops.ts: dummy armies) On the province picked on the map.
      ...(ops.dummy ? [{ label: here ? `DUMMY ARMY ${inOrAt(here).toUpperCase()}  \u00B7  ${ops.dummy.cost.toLocaleString('en-US')}` : `SET OUT A DUMMY ARMY  \u00B7  ${ops.dummy.cost.toLocaleString('en-US')}`, act: 'spy:dummy', ok: up && !!here && ops.dummy.why === null, tip: here ? ops.dummy.why ?? ops.dummy.text : `Click a province of yours on the front, then open the secret service again. ${ops.dummy.text}` }] : []),
      // (Release 2, radiosilence.ts) For the army of his in the province picked on the map; the army's own card has it too.
      ...(hushHere && hushHere.corps && hushHere.quiet < hushHere.corps ? [{ label: `RADIO SILENCE ${inOrAt(here!).toUpperCase()}`, act: `silence:hush:${region}`, ok: up && hushHere.why === null, tip: hushHere.tip }] : []),
      { label: room.fog ? 'LIFT THE FOG OF WAR' : 'LAY THE FOG OF WAR AGAIN', act: room.fog ? 'fog:off' : 'fog:on', ok: true, tip: room.fog ? 'Show every army on the map, as before spies were in the game. Agents and sabotage go on either way.' : 'Hide again what your armies and agents cannot see.' },
    ],
    sections: [
      // (The UI director, 22 November, release 2: one sentence here; how the enemy spies on him has its own last section.)
      ...opsFirst,
      { heading: 'YOUR AGENTS', text: rows.length ? (here ? `Your agents stand on the map: click one to pick it up and right-click where the agent should go, or send one to ${placeName(here.name)} from here.` : 'Your agents stand on the map: click one to pick it up, then right-click where the agent should go, or drag the piece there.') : 'The service has no agents yet: recruit one above, and the new agent stands on the map at home.', rows },
      ...(found.length ? [{ heading: 'ENEMY AGENTS UNCOVERED', text: `Your hunters have found these enemy agents on your ground. ${room.watchHelp ? 'A saboteur strikes when their time comes, and a watcher helps their side attack, unless they are arrested first.' : 'Each strikes when their time comes unless they are arrested first.'}${room.doubles ? ' One can be turned instead, to work for you inside their own service.' : ''}`, rows: found }] : []),
      ...(doubles.length ? [{ heading: 'DOUBLE AGENTS', text: 'Enemy agents you have turned. Each works for you inside their own service until that service stops trusting them.', rows: doubles }] : []),
      ...(orders.length ? [{ heading: "THE ENEMY'S ORDERS", text: orders.map((o) => o.text).join('\n'), rows: [] }] : []),
      { heading: "THE SERVICE'S FILE", text: notes.length ? notes.join('\n') : 'Nothing has been reported yet.', rows: [] },
      // (the chance by country, Brian's, kept here so the head note stays at about 30 words)
      ...(room.threat.foes.length > 1 || room.watchHelp || room.turnedHelp || room.staffHelp ? [{ heading: 'HOW THE ENEMY SPIES ON YOU', text: [room.threat.foes.length > 1 ? `The chance of a strike at home each month, by country: ${who}.` : '', room.watchHelp, room.staffHelp, room.turnedHelp].filter(Boolean).join(' '), rows: [] }] : []),
      ...opsAfter,
      // (Release 2, spycraft.ts: radio hunters) What the vans do, and whether his are built.
      ...(room.vans ? [{ heading: 'RADIO-DETECTION VANS', text: `${room.vans.have ? 'Your vans are on the roads. ' : ''}${room.vans.text}`, rows: [] }] : []),
    ],
  };
}

function lastActPage(s: Game): Page | null {
  const act = lastAct(s);
  if (!act || !(act.decided || act.on)) return null;
  const board = standings(s);
  const up = humanUp(s);
  const row = (r: (typeof board.rows)[number]): PageRow => ({
    nat: r.nat, title: r.you ? `${r.name} (you)` : r.name,
    lines: [r.alive
      ? `${r.provinces} province${r.provinces === 1 ? '' : 's'}, ${pct(r.share)} of the world. ${r.few ? `Fewer than ${r.divisions} divisions` : `${r.exact ? '' : 'About '}${r.divisions} division${r.divisions === 1 ? '' : 's'}`}${r.income !== null ? `. Income ${Math.round(r.income * board.scale).toLocaleString('en-US')} a month` : ''}.`
      : `Fell in ${r.fell ? turnToDate(r.fell.turn).label : 'the war'}${r.fell ? ` to ${theName(s, r.fell.to)}` : ''}.`],
    buttons: [],
  });
  const top: PageButton[] = [];
  let note = '';
  // (Version 71) Brian's rule for winning the world: the last great power standing takes it, once it holds a set share
  // of the map's worth; the small countries left then lay down their arms. The board says which great powers still
  // stand, the share it takes, and how many laid down their arms. (Asked for by name: older rules have none of it.)
  const world = board as typeof board & { great?: string[]; need?: number; laid?: number };
  const need = world.need ?? 0, laid = world.laid ?? 0;
  const mine = board.rows.find((r) => r.you);
  const rivals = (world.great ?? []).filter((id) => id !== s.human);
  const needWords = Math.abs(need - 0.75) < 1e-9 ? 'three quarters' : Math.abs(need - 2 / 3) < 1e-3 ? 'two thirds' : Math.abs(need - 0.5) < 1e-9 ? 'half' : `${Math.round(need * 100)}%`;
  const laidWords = laid === 1 ? 'the last country still standing has laid down its arms' : `the last ${laid} countries still standing have laid down their arms`;
  if (act.winner) {
    const name = upFirst(theName(s, act.winner)), top1 = board.rows[0];
    note = need > 0
      ? (act.winner === s.human
        ? `No great power is left to fight you. You hold ${pct(top1?.share ?? 1)} of the world${laid ? `, and ${laidWords}` : ''}. The world is won.`
        : `${name} is the last great power standing and holds ${pct(top1?.share ?? 1)} of the world${laid ? `, and ${laidWords}` : ''}. ${name} stands alone.`)
      : `${name} is the last nation standing. The world is won.`;
  } else if (act.on) note = need > 0
    ? `The last act began in ${turnToDate(act.since).label}. Every alliance is dissolved and every nation still standing is at war with every other. ${act.left} are left. The world goes to the last great power standing, once it holds ${needWords} of it: the countries still standing then lay down their arms.`
    : `The last act began in ${turnToDate(act.since).label}. Every alliance is dissolved and every nation still standing is at war with every other. ${act.left} are left. The last one standing wins the world.`;
  else {
    const why = whyNotOrderDomination(s);
    note = `The war between the alliances is decided. You can take the victory and leave the world as it is, or choose World Domination: every alliance is dissolved, your allies of yesterday become your enemies, and the last nation standing wins. It cannot be undone.${act.peace ? ' You have taken the victory; the last act stays open to you.' : ''}`;
    if (domAsked === 0) top.push({ label: 'WORLD DOMINATION', act: 'dom:ask', ok: up && why === null, tip: why ?? 'Turn on every nation still standing. You will be asked twice whether you mean it.', danger: true });
    else top.push({ label: domAsked === 1 ? 'YES, I MEAN IT' : 'YES. BEGIN THE LAST ACT. IT CANNOT BE UNDONE', act: domAsked === 1 ? 'dom:ask2' : 'dom:yes', ok: up && why === null, tip: why ?? '', danger: true }, { label: 'NO', act: 'dom:no', ok: true, tip: 'Leave things as they are.' });
    if (!act.peace) top.push({ label: 'TAKE THE VICTORY AND KEEP THE PEACE', act: 'dom:peace', ok: up, tip: 'The war is won. The world stays as it is, and the last act can still be chosen in a later month.' });
  }
  return {
    id: 'lastact', title: act.on ? 'THE WORLD STANDINGS' : 'THE LAST ACT',
    headline: act.winner ? 'The world is won' : act.on ? `${act.left} nations still stand` : 'The war is decided',
    note, top,
    sections: [
      // (Version 71) The two tests, as they stand for the player: the great powers still against him, and his share of the world.
      ...(act.on && !act.winner && mine && need > 0 ? [{
        heading: 'THE TWO TESTS FOR WINNING THE WORLD', text: '',
        rows: [
          { nat: '', title: rivals.length ? `${rivals.length === 1 ? 'One great power' : `${rivals.length} great powers`} still to beat` : 'No great power stands against you',
            lines: [rivals.length ? `${upFirst(listOf(rivals.map((id) => theName(s, id))))}.` : 'The first test is met.'], buttons: [] },
          { nat: '', title: `${pct(mine.share)} of the world is yours`, lines: [`It takes ${Math.round(need * 100)}%.${mine.share >= need ? ' The second test is met.' : ''}`], buttons: [],
            meter: Math.min(1, mine.share / need) },
        ],
      }] : []),
      { heading: 'STILL STANDING', text: '', rows: board.rows.map(row) },
      { heading: 'FALLEN', text: board.fallen.length ? '' : 'Nobody has fallen yet.', rows: board.fallen.map(row) },
    ],
  };
}

// ---- The air war: airfields, the groups on them, and the planning of a raid --------------------------------

const craftOf = (ftr: number, bmr: number): string => [ftr >= 1 ? `${Math.round(ftr).toLocaleString('en-US')} fighters` : '', bmr >= 1 ? `${Math.round(bmr).toLocaleString('en-US')} bombers` : ''].filter(Boolean).join(', ') || 'no aircraft fit to fly';
/** Where a group's mission is aimed: a sea for a strike on shipping and a sea patrol against submarines, else a province. */
const airPlace = (s: Game, m: AirMission, t: number): string => (m === 'strike' || m === 'seapatrol' ? `the ${s.seas[t]?.name ?? 'sea'}` : s.regions[t]?.name ?? '');
const airDoing = (s: Game, f: Game['airFleets'][number]): string => `${MISSION[f.mission].label}${f.target >= 0 ? `: ${airPlace(s, f.mission, f.target)}` : ''}`;
const RAID_TITLE: Record<string, string> = { bomb: 'A BOMBING RAID BY DAY', night: 'RAIDS BY NIGHT', superiority: 'A FIGHT FOR THE SKY', strike: 'A STRIKE ON SHIPPING' };

/** An airfield: the air groups based in a province, what each is doing, and the work each can be given. */
function airfieldPage(s: Game, region: number): Page | null {
  const r = s.regions[region];
  if (!r || !s.human) return null;
  const up = humanUp(s) && !onEve(s);
  const here = s.airFleets.filter((f) => f.base === region && f.ftr + f.bmr > 0);
  const level = workLevel(s, 'field', region);
  const rows: PageRow[] = here.map((f) => {
    const mine = f.nat === s.human;
    const rg = airRange(f);
    const lines = [`${craftOf(f.ftr, f.bmr)}. Fighters reach ${rg.ftr} km, bombers ${rg.bmr} km.`, `Orders: ${airDoing(s, f)}.`];
    const buttons: PageButton[] = [];
    if (mine) {
      if (f.bmr >= 1) {
        buttons.push({ label: 'PLAN A BOMBING RAID', act: `open:raid:bomb:${f.id}`, ok: up, tip: MISSION.bomb.what });
        buttons.push({ label: 'PLAN RAIDS BY NIGHT', act: `open:raid:night:${f.id}`, ok: up, tip: MISSION.night.what });
        buttons.push({ label: 'PLAN A STRIKE ON SHIPPING', act: `open:raid:strike:${f.id}`, ok: up, tip: MISSION.strike.what });
      }
      buttons.push({ label: 'FIGHT FOR THE SKY', act: `open:raid:superiority:${f.id}`, ok: up, tip: MISSION.superiority.what });
      buttons.push({ label: 'SUPPORT THE ARMIES', act: `air:${f.id}:support:-1`, ok: up && f.mission !== 'support', tip: `${MISSION.support.what} Its fighters patrol their own sky and meet any raid that comes.` });
      buttons.push({ label: 'REST AND REFIT', act: `air:${f.id}:rest:-1`, ok: up && f.mission !== 'rest', tip: MISSION.rest.what });
      buttons.push({ label: 'MOVE TO ANOTHER AIRFIELD', act: `open:rebase:${f.id}`, ok: up, tip: 'Settling in costs it some readiness for a month.' });
    }
    // (the group's own aircraft, large, beside its orders: the fighter, or the bomber where it is mostly bombers)
    return { nat: f.nat, title: f.name, lines, buttons, picture: `${f.bmr > f.ftr ? 'air:bmr' : 'air:ftr'}:${f.nat}` };
  });
  return {
    id: 'airfield', title: `THE AIRFIELDS AT ${r.name.toUpperCase()}`,
    headline: here.length ? `${here.length} air group${here.length === 1 ? '' : 's'} based here` : 'No air group is based here',
    note: `${level > 0 ? `Airfields of level ${level}.` : 'Rough landing grounds only.'} Aircraft take off from here and come back here. Fighters left to support the armies also guard this sky against raids. Bombers are sent on raids you plan: you pick the target, see the odds and the likely losses, and decide which groups fly it together. Better airfields are built from ${orderDoor()} with this province selected.`,
    top: [], sections: [{ heading: 'THE AIR GROUPS', text: here.length ? '' : `Order aircraft in ${orderDoor()}, or move a group here from another airfield.`, rows }],
  };
}

/** Planning a raid for one air group: every target in reach with what the raid would meet and do, and who else could fly it. */
function raidPage(s: Game, mission: AirMission, id: number): Page | null {
  const f = s.airFleets.find((x) => x.id === id);
  if (!f || f.nat !== s.human) return null;
  const up = humanUp(s) && !onEve(s);
  const base = s.regions[f.base];
  const far = (t: number): number => { const p = mission === 'strike' ? s.seas[t] : s.regions[t]; return Math.hypot(p.x - base.x, p.y - base.y); };
  const targets = airTargets(s, f, mission).sort((a, b) => far(a) - far(b)).slice(0, 10);
  const others = s.airFleets.filter((x) => x.nat === f.nat && x.id !== f.id && x.ftr + x.bmr > 0);
  const rows: PageRow[] = [];
  for (const t of targets) {
    const a = previewAirOrder(s, f.id, mission, t);
    const why = whyNotMission(s, f, mission, t) ?? a?.why ?? (a ? null : 'Nothing can reach the target.');
    const place = airPlace(s, mission, t);
    const lines: string[] = [];
    const buttons: PageButton[] = [];
    if (why || !a) lines.push(why ?? '');
    else {
      const fc = forecastAir(s, a, mission, t);
      const loss = Math.round(fc.bomberLoss * 100);
      if (mission === 'superiority') {
        lines.push(`${a.D <= 0 ? 'No fighters will come up.' : fc.odds >= AIR.sky.win ? 'The sky can be won.' : fc.odds >= 1.2 ? 'A hard fight that wears them down.' : fc.odds >= 0.8 ? 'An even fight.' : 'The defenders have the edge.'} Fighter odds ${fc.odds.toFixed(1)} to 1.${a.B > 0 ? ` About ${loss}% of the bombers are likely to be lost.` : ''}`);
      } else if (mission === 'strike') {
        // (Ruling 240, rider 4: with the dc switch on, the share is the fight's expected loss, in the forecast's voice, as the
        // browser's cards say it (airwar.ts shipsLose); off, release 1's line.)
        lines.push(`Likely bomber losses: about ${loss}%. Warships caught at sea there ${shipsLose(s, fc.cut)} of their number.`);
      } else {
        const fac = s.regions[t].fac > 0;
        lines.push(`Likely bomber losses: about ${loss}% (${loss <= 10 ? 'light' : loss <= 25 ? 'the fighters will take a toll' : 'heavy'}). ${fac ? `The raid should stop about ${Math.round(fc.cut * 100)}% of its output for a month.` : 'There is no industry here: the bombers go for the rail yards.'}${fc.rail ? ` About a ${Math.round(fc.rail * 100)}% chance of cutting its railway.` : ''}${fc.ruin ? ` About a ${Math.round(fc.ruin * 100)}% chance of wrecking a factory outright.` : ''}`);
      }
      lines.push(`Flying it: ${a.att.map((x) => `${x.f.name} from ${placeName(s.regions[x.f.base].name)} (${craftOf(mission === 'night' ? 0 : x.ftr, x.bmr)})`).join('; ')}.`);
      lines.push(a.def.length ? `Rising to meet them: ${a.def.map((x) => `${x.f.name}, about ${Math.round(x.f.ftr * x.w)} fighters`).join('; ')}.${a.aa > 0 ? ` Anti-aircraft guns of level ${a.aa}.` : ''}` : `No enemy fighters are in reach.${a.aa > 0 ? ` Anti-aircraft guns of level ${a.aa}.` : ''}`);
      const now = f.mission === mission && f.target === t;
      buttons.push({ label: now ? 'ORDERED' : `SEND ${f.name.toUpperCase()}`, act: `air:${f.id}:${mission}:${t}`, ok: up && !now, tip: 'Flown when you end the month. A group on a raid does not defend its own sky that month.' });
      // Other groups that could fly the same raid with it: together they stand a better chance.
      for (const o of others) {
        if (o.mission === mission && o.target === t) continue;
        if (whyNotMission(s, o, mission, t) !== null) continue;
        buttons.push({ label: `ALSO SEND ${o.name.toUpperCase()}`, act: `air:${o.id}:${mission}:${t}`, ok: up, tip: `${o.name} from ${placeName(s.regions[o.base].name)} (${craftOf(o.ftr, o.bmr)}) joins the raid. Groups given the same target fly it together, and the odds above are worked out again.` });
        if (buttons.length >= 5) break;
      }
    }
    rows.push({ nat: mission === 'strike' ? '' : s.regions[t].ctrl, title: mission === 'strike' ? upFirst(place) : `${place}, ${Math.round(airKm(s, f.base, t)).toLocaleString('en-US')} km`, lines, buttons });
  }
  return {
    id: `raid:${mission}:${id}`, title: `${RAID_TITLE[mission] ?? 'A RAID'}  \u00B7  ${f.name.toUpperCase()}`,
    headline: targets.length ? `${targets.length} target${targets.length === 1 ? '' : 's'} in reach, nearest first` : 'No target is in reach',
    note: `${MISSION[mission].what} ${f.name} flies from ${placeName(base.name)} with ${craftOf(f.ftr, f.bmr)}. Its orders now: ${airDoing(s, f)}. Send more than one group against the same target and they fly it together, which spreads the defenders' fire.`,
    top: [{ label: 'BACK TO THE AIRFIELD', act: 'open:airfield', ok: true, tip: '' }],
    sections: [{ heading: 'TARGETS', text: targets.length ? '' : 'Move the group to an airfield nearer the enemy, or wait for aircraft with a longer reach.', rows }],
  };
}

/** Moving an air group: the airfields it could go to. */
function rebasePage(s: Game, id: number): Page | null {
  const f = s.airFleets.find((x) => x.id === id);
  if (!f || f.nat !== s.human) return null;
  const up = humanUp(s) && !onEve(s);
  const base = s.regions[f.base];
  const rows: PageRow[] = moveTargets(s, f).sort((a, b) => Math.hypot(a.x - base.x, a.y - base.y) - Math.hypot(b.x - base.x, b.y - base.y)).slice(0, 14).map((r) => ({
    nat: r.ctrl, title: r.name, lines: [`${workLevel(s, 'field', r.id) > 0 ? `Airfields of level ${workLevel(s, 'field', r.id)}` : 'Rough landing grounds'}.${s.airFleets.some((x) => x.base === r.id && x.id !== f.id && x.ftr + x.bmr > 0) ? ' Other groups are based there already.' : ''}`],
    buttons: [{ label: 'MOVE HERE', act: `airbase:${f.id}:${r.id}`, ok: up, tip: overOcean(s, f, r) ? SHIP_AIR_TIP : 'Settling in costs it some readiness for a month.' }],
  }));
  return {
    id: `rebase:${id}`, title: `A NEW AIRFIELD  \u00B7  ${f.name.toUpperCase()}`, headline: `${rows.length} airfield${rows.length === 1 ? '' : 's'} it could move to, nearest first`,
    note: `${f.name} is based at ${placeName(base.name)}. A group reaches farther into enemy country from an airfield nearer the front.`,
    top: [{ label: 'BACK TO THE AIRFIELD', act: 'open:airfield', ok: true, tip: '' }], sections: [{ heading: 'AIRFIELDS', text: '', rows }],
  };
}

/** What the last month brought, kept so that it can be read again after it has been watched: each nation's doings and where. */
/** The month the last newsreel was shown in, so that they do not come too often. */
let lastReel = -9;

let lastMonth: { date: string; rows: { nat: string; note: string; region: number; mine: boolean }[]; news: string[] } | null = null;

/** The month card's one row for the formations offered, as they stand now (offers-look.ts `cardRowOf`); empty where none is. */
function offersRowNow(s: Game): { text: string; amber: boolean; act: string } {
  try { return cardRowOf(s, formationOffers(s)); } catch { return { text: '', amber: false, act: '' }; }
}

/** The month's card as it is shown now: a desk the player has since taken back no longer offers to be taken. */
function monthShown(s: Game, card: MonthCard) {
  let run: string[] = [];
  try { run = (commandOf(s)?.desks ?? []).filter((d) => d.staff).map((d) => String(d.id)); } catch { run = []; }
  // (Ruling B8) And the offers as they stand now: one he has answered since is off the list, and the card's row for
  // them is counted again, so a card opened once more after his answers never shows offers that are gone.
  return { ...card, staff: card.staff.map((x) => ({ ...x, ok: run.includes(x.desk) })), offers: offersLook(s), offersRow: offersRowNow(s) };
}

/** A battle's report set out to be read: who fought, what each lost, and what the map fed into the fight. */
function battleReportPage(s: Game, id: number): Page | null {
  const r = s.reports.find((x) => x.id === id);
  if (!r) return null;
  const nameOf = (nat: string): string => upFirst(theName(s, nat));
  const side = (units: BattleReport['attackers']): PageRow[] => units.map((u) => ({
    // (Rules 84.3.) Every corps on the report carries its country's word: "German XIX Corps".
    nat: u.nat, title: `${corpsNamed(s, u.nat, u.name)}${u.guard ? '' : `  \u00B7  ${u.divs} division${u.divs === 1 ? '' : 's'}`}`,
    lines: [`${cardNum(u.men)} men, ${cardNum(u.lost)} lost${u.fate ? `  \u00B7  ${u.fate}` : ''}`], buttons: [],
  }));
  return {
    id: `battle:${id}`, title: `THE BATTLE REPORT  \u00B7  ${r.regionName.toUpperCase()}`,
    headline: r.yielded ? 'The defenders gave ground without a fight' : r.taken ? `${nameOf(r.attNat)} takes ${r.regionName}` : r.siege ? `${r.regionName} is besieged` : `${nameOf(r.defNat)} holds ${r.regionName}`,
    // (Version 84: and who paid, to what, as whichever side reads it)
    note: `${turnToDate(r.turn).label}, week ${r.week}. Odds ${r.odds.toFixed(1)} to 1. The attack lost ${cardNum(r.attLost)} men and the defence ${cardNum(r.defLost)}${r.prisoners ? `, with ${cardNum(r.prisoners)} taken prisoner` : ''}.${r.paid && !r.yielded ? ` ${s.human && !(r.attNat === s.human || r.attackers.some((u) => u.nat === s.human)) && r.defenders.some((u) => u.nat === s.human) ? r.paid.def : r.paid.att}` : ''}`,
    top: [{ label: "BACK TO THE MONTH'S REPORT", act: 'open:reports', ok: true, tip: '' }, { label: `GO TO ${r.regionName.toUpperCase()}`, act: `goto:region:${r.region}`, ok: true, tip: 'Looks at the place on the map.' }],
    sections: [
      { heading: 'THE ATTACK', text: '', rows: side(r.attackers) },
      { heading: 'THE DEFENCE', text: '', rows: side(r.defenders) },
      { heading: 'WHAT THE MAP FED INTO THE FIGHT', text: r.lines.map((l) => `${l.label}: ${l.value}${l.effect ? `  (${l.effect})` : ''}`).join('\n'), rows: [] },
    ].filter((x) => x.rows.length || x.text),
  };
}

/** The month's report: what every nation did while the player waited, each with a way to go and look. */
/** (Release 2, diary.ts) The war diary: one entry for each month gone, the latest first, by year. Null with the switch off. */
function diaryPage(s: Game): Page | null {
  if (!s.human || !diaryOn(s)) return null;
  const all = diaryEntries(s);
  const years: { heading: string; text: string; rows: PageRow[] }[] = [];
  for (const e of all) {
    const y = String(turnToDate(e.t).year);
    const last = years[years.length - 1];
    if (last?.heading === y) last.text += `\n\n${e.text}`;
    else years.push({ heading: y, text: e.text, rows: [] });
  }
  return {
    id: 'diary', title: `THE WAR DIARY  \u00B7  ${(s.nations[s.human]?.name ?? s.human).toUpperCase()}`,
    headline: all.length ? `${all.length} month${all.length === 1 ? '' : 's'} set down` : 'Nothing set down yet',
    note: 'Kept month by month as the war goes: the best of each month and the worst of it, in the words of the time.',
    top: lastMonth ? [{ label: "THE MONTH'S REPORT", act: 'open:reports', ok: true, tip: '' }] : [],
    sections: years.length ? years : [{ heading: 'THE FIRST ENTRY', text: 'The first entry is set down when your next month opens.', rows: [] }],
  };
}

function reportsPage(s: Game): Page | null {
  if (!lastMonth) return null;
  const row = (r: { nat: string; note: string; region: number }): PageRow => ({
    nat: r.nat, title: s.nations[r.nat]?.name ?? r.nat, lines: [r.note],
    buttons: r.region >= 0 ? [{ label: `GO TO ${s.regions[r.region].name.toUpperCase()}`, act: `goto:region:${r.region}`, ok: true, tip: 'Looks at the place on the map.' }] : [],
  });
  const mine = lastMonth.rows.filter((r) => r.mine).map(row), rest = lastMonth.rows.filter((r) => !r.mine).map(row);
  // What the staff did at the desks it runs, each with the way to take the desk back (Version 66: a staff's
  // headline is never read without the button that undoes the arrangement beside it).
  let staffed: PageRow[] = [];
  try {
    const v = commandOf(s);
    if (v && s.human && s.nations[s.human]?.alive) {
      staffed = v.desks.filter((d) => d.staff && d.news).map((d) => ({
        nat: '', title: `${d.name}  \u00B7  your staff runs it`, lines: [d.news as string],
        buttons: [{ label: 'TAKE IT BACK', act: `desk:${d.id}:own`, ok: true, tip: `${deskDef(d.id)?.hand ?? ''} What your staff ordered this month stands.` }],
      }));
    }
  } catch { staffed = []; }
  // (Release 2, the whole world: the month card's row for the formations offered, so they can be found after the
  // card is put away: the UI director's marks, section 1, and SEE THE OFFERS by his second marks of 15:23Z.)
  let offered: PageRow[] = [];
  try {
    const card = cardRowOf(s, formationOffers(s));
    if (card.text) offered = [{ nat: '', title: '', lines: [card.text], tones: [card.amber ? 'amber' : ''], buttons: [{ label: 'SEE THE OFFERS', act: card.act, ok: true, tip: '' }] }];
  } catch { offered = []; }
  return {
    id: 'reports', title: `THE MONTH'S REPORT  \u00B7  ${lastMonth.date.toUpperCase()}`,
    headline: lastMonth.rows.length ? `${mine.length ? `${mine.length} report${mine.length === 1 ? '' : 's'} from your own fronts` : 'Nothing touched your own fronts'}, ${rest.length} from elsewhere` : 'A quiet month',
    note: 'What every nation did while your month was closed, as it was shown on the table. Your own fronts come first.',
    // (Release 2, diary.ts) The war diary's door, where it is on.
    top: diaryOn(s) ? [{ label: 'THE WAR DIARY', act: 'open:diary', ok: true, tip: 'One entry for each month: its best and its worst, set down at the time.' }] : [],
    sections: [
      { heading: 'FORMATIONS OFFERED', text: '', rows: offered },
      { heading: 'YOUR FRONTS', text: mine.length ? '' : 'No enemy moved against you, and none of your ground changed hands.', rows: mine },
      { heading: 'WHAT YOUR STAFF DID', text: '', rows: staffed },
      { heading: 'ELSEWHERE', text: rest.length ? '' : 'Nothing was fought for elsewhere.', rows: rest },
      { heading: 'THE NEWS', text: lastMonth.news.join('\n'), rows: [] },
    ].filter((x) => x.rows.length || x.text),
  };
}

// ---- Formations offered (release 2, the whole world) ------------------------------------------------------
// The design director's ruling B8 of 25 November 2026 and his rulings of 13:39Z that day; the words and the buttons
// are the UI director's marks of 13:39Z (pacific-japan/wip/offers-list-UI-MARKS.md), word for word, built in
// offers-look.ts. A page of the generic page system, id 'offers', as the cabinet's and a fleet's: the 3D game draws it
// with no widget of its own. Its acts: offers:take:<id> (FORM IT, or SEND IT HOME at a loan's end), offers:decline:<id>
// (DECLINE, or KEEP IT), offers:ask:take and offers:ask:decline (ACCEPT ALL and DECLINE ALL, which ask first, in place
// on the head row), offers:back (GO BACK), and offers:all:take and offers:all:decline (FORM ALL and DECLINE ALL, the
// answers to the two questions). Null with the whole world off, and where nothing is offered.

/** The question asked on the offers page's head and the month it was asked ('take:30', 'decline:30'), or '' for none: a second state of the head, as THE LAST ACT's (domAsked). */
let offersAsked = '';

function offersPage(s: Game): Page | null {
  if (!s.human || !offersOn(s)) return null;
  let open: RowOffer[] = [];
  try { open = formationOffers(s); } catch { open = []; }
  if (!open.length) return null;
  const up = whyNotAnswerOffers(s) === null;
  const forms = open.filter((o) => !o.lent).length, loans = open.length - forms;
  const [what, when] = offersAsked.split(':');
  const asked = up && when === String(s.turn) ? what : '';
  const formQ = askForm(s, open);
  const back: PageButton = { label: 'GO BACK', act: 'offers:back', ok: true, tip: '', safe: true };
  let note = noteOf(forms, loans), top: PageButton[];
  if (asked === 'take' && formQ) { note = formQ; top = [back, { label: 'FORM ALL', act: 'offers:all:take', ok: true, tip: '', danger: true }]; }
  else if (asked === 'decline') { note = askDecline(open); top = [back, { label: 'DECLINE ALL', act: 'offers:all:decline', ok: true, tip: '', danger: true }]; }
  else top = [{ label: 'ACCEPT ALL', act: 'offers:ask:take', ok: up && formQ !== null, tip: '' }, { label: 'DECLINE ALL', act: 'offers:ask:decline', ok: up, tip: '' }];
  // (The way back to the month's card, as a battle report has it: the UI director's marks, section 1, "the card comes
  // back when the page is closed, as it does for a battle report". Only where there is a card to go back to, and never
  // beside a question: its two answers stand alone.)
  if (top[0] !== back && lastMonth) top.unshift({ label: "BACK TO THE MONTH'S REPORT", act: 'open:reports', ok: true, tip: '' });
  // (Not his month: every button greyed, and the reason said once, under the head: the marks, section 3.)
  if (!up) note = `It is not your month.\n${note}`;
  const rows: PageRow[] = open.map((o) => {
    const lines = offerLines(s, o);
    return {
      nat: s.human as string, title: o.name, lines: lines.map((l) => l.text), tones: lines.map((l) => l.tone),
      buttons: [
        // (FORM IT shut is greyed, with its reason as its tip and as the row's last line; DECLINE stays open.)
        { label: o.lent ? 'SEND IT HOME' : 'FORM IT', act: `offers:take:${o.id}`, ok: up && !o.why, tip: o.why ?? '' },
        { label: o.lent ? 'KEEP IT' : 'DECLINE', act: `offers:decline:${o.id}`, ok: up, tip: '' },
      ],
    };
  });
  const aside = asideLines(s);
  return {
    id: 'offers', title: 'FORMATIONS OFFERED', headline: headOf(forms, loans), note, top,
    sections: [
      { heading: '', text: '', rows },
      // (The two lines the design director asked for, muted; their headings and words are the UI director's second marks of 15:23Z, section 6.)
      { heading: 'LENT TO YOU', text: aside.loans.join('\n'), rows: [] },
      { heading: 'WAITING FOR A WAR', text: aside.waiting.join('\n'), rows: [] },
    ].filter((x) => x.rows.length || x.text),
  };
}

/** The honours the player's units have won and what can be made of each at home: a bond tour, or instructors for the schools. */
function heroesPage(s: Game): Page | null {
  const me = s.human;
  if (!me) return null;
  const up = humanUp(s) && !onEve(s);
  const mine = s.stories.awards.filter((a) => a.nat === me && !a.old);
  // To open the room is to have read the citations.
  for (const a of mine) orderSeen(s, a.id);
  const rows: PageRow[] = mine.slice(-30).reverse().map((a) => {
    const fame = fameOf(a);
    const button = (how: 'bonds' | 'school', label: string, what: string): PageButton => {
      const why = whyNotCash(s, a, how);
      return { label, act: `cash:${a.id}:${how}`, ok: up && !why, tip: why || what };
    };
    return {
      nat: me, title: `${awardTitle(s, a)}  \u00B7  ${a.name}`,
      lines: [citation(s, a), a.cash ? (a.cash === 'bonds' ? 'Its heroes have been home on a bond tour.' : 'The men who earned it are instructors at the schools.') : `Worth ${fame} at home. Until it is cashed in, the honour gives its unit an edge at the front.`],
      buttons: a.cash ? [] : [
        button('bonds', 'A BOND TOUR', `Its heroes go home to sell war bonds: money for the treasury and political capital, ${fame} time${fame === 1 ? '' : 's'} over. The honour stops giving its edge at the front, and a corps is out of the line for two months.`),
        button('school', 'INSTRUCTORS', 'The men who earned it go to the schools: every later draft reaches the front better trained. The honour stops giving its edge at the front, and a corps is out of the line for two months.'),
      ],
    };
  });
  const open = mine.filter((a) => !a.cash).length;
  return {
    id: 'heroes', title: 'HEROES AT HOME', headline: mine.length ? `${mine.length} honour${mine.length === 1 ? '' : 's'} won, ${open} not yet cashed in` : 'No honours have been won yet',
    note: 'An honour gives its unit an edge at the front. It can be cashed in once instead: a bond tour brings money and political capital; instructors make every later draft better trained.',
    top: [], sections: [{ heading: 'THE HONOURS', text: mine.length ? '' : 'Honours are won in battle: for ground taken against the odds, for standing fast, for a raid pressed home.', rows }],
  };
}

// ---- The navy as pieces (the grand campaign) --------------------------------------------------------------

const SHIP_WORD: Record<string, [string, string]> = { bb: ['battleship', 'battleships'], cv: ['carrier', 'carriers'], ca: ['cruiser', 'cruisers'], dd: ['destroyer', 'destroyers'], ss: ['submarine', 'submarines'] };

/**
 * (Release 2; Brian, 26 November 2026 03:51Z: "i can't drag my fleet on top of another fleet to start a battle".) The
 * fleets in sight of countries at peace with the player that he could declare war on this month (an ally's are not
 * among them), each with the rules' reason fleet `id` could not be sent at it even once at war, or '' where it could.
 * The sights' quick hint, read on the war as it stands (whyNotFleetAttack's asAtWar): the drop itself asks
 * warFleetAttack, which reads the war declared on a copy, before war is offered.
 */
function peaceFleets(s: Game, id: number): { id: number; why: string }[] {
  const me = s.human;
  if (!me) return [];
  const can = new Set(declarable(s));
  if (!can.size) return [];
  const out: { id: number; why: string }[] = [];
  for (const k of fleetsInSight(s)) {
    const t = s.fleets.find((x) => x.id === k.id);
    if (!t || t.nat === me || !can.has(t.nat) || allied(s, me, t.nat) || atWar(s, me, t.nat)) continue;
    out.push({ id: t.id, why: whyNotFleetAttack(s, id, t.id, true) ?? '' });
  }
  return out;
}

/** The ships left behind in the 3D fleet tray, as 'bb.1,ca.2': ship class to count. */
function shipsLeftBehind(spec: string): Record<string, number> {
  const take: Record<string, number> = {};
  for (const bit of spec.split(',')) { const [cls, n] = bit.split('.'); if (cls && Number(n) > 0) take[cls] = (take[cls] ?? 0) + Number(n); }
  return take;
}

/**
 * (Release 2; Brian, 26 November 2026 03:51Z.) Fleet `id` set down on fleet `target` of a country at peace with him:
 * why it could not be sent at those ships once war on that country is declared, or '' where it could. Read on a copy
 * of the campaign on which the war has been declared as DECLARE WAR declares it (orderDeclare: the friends that come
 * in with it, the side he then stands with, so the straits that open or shut to him), and on which the ships left
 * behind in the tray (`staying`, as 'bb.1,ca.2') have been split off, as the card does before it asks. So war is put to
 * him only where the attack card that follows could be fought. Nothing in the war is changed. `declare` is false where
 * war cannot be declared on that country this month (or he is at war with it already: `why` is then the card's own).
 * `ok` is false where it could not be read.
 */
function warFleetAttack(id: number, target: number, staying = '') {
  const s = game();
  const me = s.human;
  const t = s.fleets.find((x) => x.id === target);
  if (!me || !t || t.nat === me) return { ok: false, declare: false, why: '' };
  if (atWar(s, me, t.nat)) return { ok: true, declare: false, why: whyNotFleetAttack(s, id, target) ?? '' };
  if (!humanUp(s) || allied(s, me, t.nat) || !declarable(s).includes(t.nat)) return { ok: true, declare: false, why: '' };
  const war = loadGame(saveGame(s));
  if (!war || !orderDeclare(war, t.nat)) return { ok: false, declare: true, why: '' };
  const take = shipsLeftBehind(staying);
  if (Object.keys(take).length && orderSplit(war, id, take) < 0) {
    return { ok: true, declare: true, why: whyNotSplit(war, id, take) ?? 'Those ships cannot be split off now.' };
  }
  return { ok: true, declare: true, why: whyNotFleetAttack(war, id, target) ?? '' };
}

/** One of the player's fleets in hand: its card, and everything it could be told to do this month. Null where the rules keep no such navy. */
function fleetInHand(id: number) {
  const s = game();
  try {
    const card = fleetView(s, id);
    if (!card || card.nat !== s.human) return null;
    // (the navy as pieces is the grand campaign's: a historical scenario keeps its fleets to patrol, raid and harbour)
    const grand = s.flags.open === 1;
    const o = grand ? fleetOptions(s, id) : null;
    return {
      ok: true, grand, id, name: card.name, admiral: card.admiral ? `${card.admiral.name}, level ${card.admiral.level}` : '', doing: card.doing, order: card.order, stance: card.stance,
      ready: card.ready, guns: Math.round(card.guns), screen: card.screen.gap > 0 ? `${cap1(card.screen.word)}: ${card.screen.have} destroyers where ${card.screen.need} are needed.` : '', shelled: card.shelled,
      // Battle stars (b477): the row as the rules count it (stars.ts starRow: most, silver, bronze, each, battles,
      // words), or null where no ship of the class has one. The 3D card draws it as it comes, without recounting.
      cards: card.cards.map((c) => ({ cls: c.cls, label: c.label, count: c.count, lost: c.lost, role: c.role, brief: c.brief, stars: c.stars ?? null })),
      seas: (o?.seas ?? []).map((z) => ({ zone: z.zone, name: z.name, surface: z.surface, subs: z.subs, meet: z.meet, hunt: z.hunt, torpedo: z.torpedo, reported: z.reported ?? 0, search: z.search ?? '' })),
      coasts: o?.coasts ?? [], merge: o?.merge ?? [], split: !!o?.split, canOrder: !!o,
      // (Release 2, fleetattack.ts) The enemy fleets it can be dropped on to attack now, and why it stays put this
      // month once it has attacked. Empty while the switch is off.
      fleetAttack: fleetAttackOn(s), attack: o?.attack ?? [], held: o?.held ?? '',
      // (1.5.2) Cut off beyond a shut strait: its card's line, and RETURN TO HARBOUR's tip where a harbour on its side can
      // take it (empty with none, or when it is not cut off).
      ...((): { cut: string; homeTip: string } => {
        const f = s.fleets.find((x) => x.id === id);
        return { cut: f ? cutOffLine(s, f) : '', homeTip: f ? cutOffHomeTip(s, f) : '' };
      })(),
      // (Release 2; Brian, 26 November 2026 03:51Z) The fleets of countries at peace with him that he could declare war
      // on this month, each with why it could not be sent at them even at war (empty where it could): set down on one,
      // the question of war is asked first, and only where the attack could then be made.
      peace: o && fleetAttackOn(s) ? peaceFleets(s, id) : [],
      wings: wingsOfFleet(s, id).map((w) => ({ id: w.id, label: w.label, aircraft: Math.round(w.aircraft), doing: w.doing, flew: w.flew })),
    };
  } catch {
    return null;
  }
}
const cap1 = (t: string): string => (t ? t[0].toUpperCase() + t.slice(1) : t);

/** A fleet's orders, all in one room: what it is, the seas in its reach and what it would meet, lanes to escort, coasts to shell, splitting and joining. */
/** (1.5.2) The cut-off line at the head of the fleet page's note, with a space after it; empty when it is not cut off. */
function cutOffNote(s: Game, id: number): string {
  const f = s.fleets.find((x) => x.id === id), line = f ? cutOffLine(s, f) : '';
  return line ? `${line} ` : '';
}
/** (1.5.2) Why a cut-off fleet's page lists no sea in its reach. */
function cutOffWhyNoSea(s: Game, id: number): string {
  const f = s.fleets.find((x) => x.id === id);
  return `Every sea in its reach lies beyond the shut strait. ${f && cutOffHomeTip(s, f) ? 'RETURN TO HARBOUR takes it to a harbour on its side.' : 'No friendly harbour on its side can take it, so it stays at sea.'}`;
}
/**
 * (1.5.3, the 1.5.2 review) The page note's rule for a fleet's orders, with a space before it. A cut-off fleet reaches no
 * sea, so it is not told it reaches three from its base: it keeps its one order a month where a harbour on its side can
 * take it, and with none no order moves it, so nothing is said (the cut-off line at the head of the note says why).
 */
function fleetRuleNote(s: Game, id: number): string {
  const f = s.fleets.find((x) => x.id === id);
  if (!f || !cutOff(s, f)) return ' A fleet reaches three seas from its base, and can be given one order a month.';
  return harbourFor(s, f) ? ' It can be given one order a month.' : '';
}

function fleetPage(s: Game, id: number): Page | null {
  const card = s.flags.open === 1 ? fleetView(s, id) : null;
  if (!card || card.nat !== s.human) return null;
  const o = fleetOptions(s, id);
  const up = !!o;
  const share = (x: number): string => `${Math.round(x * 100)}%`;
  const ships: PageRow[] = card.cards.map((c) => {
    const buttons: PageButton[] = [];
    if (o?.split) {
      const all = { [c.cls]: c.count } as Record<string, number>;
      const whyAll = whyNotSplit(s, id, all);
      buttons.push({ label: c.count === 1 ? 'SPLIT IT OFF' : 'SPLIT THEM ALL OFF', act: `fleetsplit:${id}:${c.cls}:${c.count}`, ok: up && !whyAll, tip: whyAll ?? 'They leave as a fleet of their own, in the same sea or harbour, which can be given its own orders.' });
      if (c.count >= 2) {
        const half = Math.floor(c.count / 2);
        const whyHalf = whyNotSplit(s, id, { [c.cls]: half } as Record<string, number>);
        buttons.push({ label: `SPLIT OFF ${half}`, act: `fleetsplit:${id}:${c.cls}:${half}`, ok: up && !whyHalf, tip: whyHalf ?? 'Half of them leave as a fleet of their own.' });
      }
    }
    return { nat: card.nat, title: `${c.count} ${SHIP_WORD[c.cls]?.[c.count === 1 ? 0 : 1] ?? c.label.toLowerCase()}`, lines: [c.role, c.lost ? `${c.lost} lost since the war began.` : '', c.stars?.words[0] ?? ''].filter(Boolean), buttons };
  });
  const seas: PageRow[] = (o?.seas ?? []).map((z) => {
    const meet = z.meet === 'clear' ? 'A patrol would meet no enemy fleet.' : z.meet === 'battle' ? 'A patrol would bring the enemy fleet to battle.' : 'The enemy there is too strong: a patrol would not face him.';
    const enemy = z.surface || z.subs ? `Enemy there: ${[z.surface ? `${z.surface} surface warship${z.surface === 1 ? '' : 's'}` : '', z.subs ? `${z.subs} submarine${z.subs === 1 ? '' : 's'}` : ''].filter(Boolean).join(' and ')}.` : 'No enemy ships are known there.';
    const hunt = z.subs ? `Hunting would sink about ${share(z.hunt)} of the submarines in a month${z.huntNow > 0 ? ` (${share(z.huntNow)} as things stand)` : ''}.` : '';
    const risk = z.torpedo >= 0.005 ? `Chance of losing a heavy ship to a torpedo: ${share(z.torpedo)}.` : '';
    const at = (st: string): boolean => z.here && card.stance === st;
    return {
      nat: '', title: `${z.name}${z.here ? '  \u00B7  it is here' : ''}`, lines: [`${enemy} ${meet}`, [hunt, risk].filter(Boolean).join(' ')].filter(Boolean),
      buttons: [
        // (1.5.2, playtest #37: a button shut because it is the fleet's order now says so, as the side panel does.)
        { label: 'PATROL', act: `fleet:${id}:${z.zone}:patrol`, ok: up && !at('patrol'), tip: `${at('patrol') ? 'It is doing so now. ' : ''}Seeks out the enemy's warships there and guards the convoys that cross it.` },
        { label: 'RAID SHIPPING', act: `fleet:${id}:${z.zone}:raid`, ok: up && !at('raid'), tip: `${at('raid') ? 'It is doing so now. ' : ''}Goes for merchant ships and keeps clear of a fight with the enemy fleet.` },
        { label: 'HUNT SUBMARINES', act: `fleet:${id}:${z.zone}:hunt`, ok: up && !at('hunt') && card.hunters > 0, tip: card.hunters > 0 ? `${at('hunt') ? 'It is doing so now. ' : ''}Its destroyers sweep the sea for submarines: the more destroyers, the more it sinks.` : 'It has no destroyers to hunt with.' },
      ],
    };
  });
  // (Release 2: a lane whose shipping is not counted in the game says so in place of its losses, and that no staff
  // guards or raids it: the design director's 12:39Z, Pacific batch 3, A(2); the UI director's words.)
  const lanes: PageRow[] = (o?.lanes ?? []).map((l) => ({
    nat: l.to, title: l.name,
    lines: (laneCarries(s, l.lane)
      ? [l.why ?? `Cargoes lost on it now: ${share(l.now)}. With this fleet as its escort: ${share(l.then)}.`, l.bound ? 'This fleet is its escort now.' : '']
      : [l.why ?? '', LANE_UNCOUNTED, LANE_NO_STAFF, l.bound ? 'This fleet is its escort now.' : '']).filter(Boolean),
    buttons: [{ label: l.bound ? 'ITS ESCORT NOW' : 'ESCORT THIS LANE', act: `fleetescort:${id}:${l.lane}`, ok: up && !l.why && !l.bound, tip: l.why ?? 'The fleet is bound to the lane and sails with its convoys: fewer cargoes are sunk, and it fights only for them.' }],
  }));
  const coasts: PageRow[] = (o?.coasts ?? []).map((r) => {
    const t = previewBombard(s, id, r, 'troops'), c = previewBombard(s, id, r, 'city');
    const lines: string[] = [];
    if (t?.can.troops) lines.push(`The troops there (${t.corps} corps, ${t.divs} division${t.divs === 1 ? '' : 's'}) would lose about ${share(t.cut)} of their order.`);
    if (c?.can.city) lines.push(`Its city would lose about ${share(c.output)} of its output for a month.`);
    const reply = t ?? c;
    if (reply && reply.fort > 0) lines.push(`A fortress of level ${reply.fort} answers: it is likely to sink about ${share(reply.reply)} of the cruisers and destroyers.`);
    return {
      nat: s.regions[r].ctrl, title: s.regions[r].name, lines,
      buttons: [
        { label: 'SHELL THE TROOPS', act: `fleetshell:${id}:${r}:troops`, ok: up && !!t?.can.troops && !t.why, tip: t?.why ?? 'The guns fall on the troops in the open: they fight the weaker for it until they have rested.' },
        { label: 'SHELL THE CITY', act: `fleetshell:${id}:${r}:city`, ok: up && !!c?.can.city && !c.why, tip: c?.why ?? 'The guns fall on its docks and works: part of its output is stopped for a month.' },
      ],
    };
  });
  // (Release 2, fleetattack.ts) The enemy fleets in its reach it can be sent straight at, each with its odds.
  const targets: PageRow[] = (o?.attack ?? []).map((t) => {
    const p = previewFleetAttack(s, id, t);
    const them = p?.theirs.fleets.find((x) => x.id === t);
    // (1.5.3, playtest #25) A fleet only reported is in harbour, and no more: the map gives it no port.
    const where = p ? (p.where === 'harbour' ? `In harbour${them?.known === 'exact' ? ` at ${p.port}` : ''}.` : `At sea, ${seaWhere(p.zoneName)}.`) : '';
    return {
      nat: them?.nat ?? '', title: them?.name ?? 'An enemy fleet',
      // (1.5.3) Hopeless odds read "less than 0.1 to 1", not "0.0 to 1", as on the card.
      lines: [where, p?.odds ? `${p.verdict}: ${oddsWord(p.odds.mid)} to 1.` : 'Its strength is not known.'].filter(Boolean),
      buttons: [{ label: 'ATTACK', act: `open:fleetattack:${id}:${t}`, ok: up, tip: 'Shows the odds first. Or drop the fleet on theirs on the map.' }],
    };
  });
  // (Release 2, shadow.ts) The enemy fleets it can be set to shadow: it follows one and reports where it goes.
  const shadows: PageRow[] = (o?.shadow ?? []).map((t) => {
    const them = s.fleets.find((x) => x.id === t);
    const seen = fleetsSeen(s).find((x) => x.id === t);
    return {
      nat: them?.nat ?? '', title: seen?.name ?? 'An enemy fleet',
      lines: [them ? (them.stance === 'port' ? `In harbour at ${them.port}.` : `At sea, ${seaWhere(s.seas[them.zone]?.name ?? 'sea')}.`) : ''].filter(Boolean),
      buttons: [{ label: 'SHADOW IT', act: `fleetshadow:${id}:${t}`, ok: up, tip: 'It follows that fleet wherever it goes in its reach, keeps it identified for you, and reports where it is each month. It seeks no battle, and is mostly fast enough to keep its distance if found.' }],
    };
  });
  // (Release 2, mines.ts) The seas it can lay a field of mines in: narrow seas, and seas off a harbour an enemy fleet sails from.
  const fields = minesSeen(s);
  const minable: PageRow[] = (o?.mines ?? []).map((z) => {
    const name = s.seas[z]?.name ?? 'sea';
    const here = fields.filter((m) => m.zone === z);
    const ours = here.find((m) => m.own), theirs = here.filter((m) => !m.own);
    const off = s.fleets.filter((e) => e.home === z && s.human && Object.values(e.ships).some((n) => n > 0) && s.nations[s.human]?.atWar.includes(e.nat)).map((e) => e.port);
    const lines = [
      s.seas[z]?.narrow ? 'A narrow sea.' : `Off ${[...new Set(off)].join(' and ') || 'an enemy harbour'}: enemy ships sailing from there pass through it.`,
      ours ? `Your side's minefield here is ${ours.word}: laying again makes it whole.` : '',
      theirs.length ? `There are ${s.nations[theirs[0].nat]?.adj ?? theirs[0].nat} mines here too.` : '',
    ].filter(Boolean);
    return { nat: card.nat, title: cap1(seaWhat(name)), lines, buttons: [{ label: 'LAY MINES', act: `fleetmines:${id}:${z}`, ok: up, tip: 'It sails there and lays a field. Enemy ships at sea there, or sailing from a harbour on it, may lose a ship each month, until their destroyers sweep it. The field wears down over a few months.' }] };
  });
  // (Release 2, the far chart: a fleet in passage moves its base nowhere else on its way. It can only be turned back.
  // A longer move than a month's steaming is a voyage, and the tip says how long.)
  const fp = s.fleets.find((x) => x.id === id);
  const passing = fp?.stance === 'passage';
  const moveTip = (r: { id: number }, tip: string): string => {
    if (!fp) return tip;
    if (passing) return passageWhy(s, fp);
    const m = voyageMonths(s, fp, s.regions[r.id]);
    return m ? `${tip.replace(/ It spends the month in harbour there\.$/, '')} It is a voyage: ${m === 1 ? 'a month' : `${m} months`} at sea on the way, and a month in harbour there when it comes in.` : tip;
  };
  // (Release 2, harbourstrike.ts) The enemy harbours its carriers' aircraft reach, or would from another base, with what lies there.
  const may = new Set(s.human && up ? declarable(s) : []);
  const harbours: PageRow[] = (card.ships > 0 ? strikeHarbours(s, id, (nat) => may.has(nat)) : []).map((h) => {
    const who = s.nations[h.holder];
    const base = h.forward >= 0 ? s.regions[h.forward] : undefined;
    const lines = [
      `At anchor: ${h.fleets.join(', ')}${anchorLine(h) ? ` (${anchorLine(h)})` : ''}.`,
      h.launch >= 0 ? `Its aircraft reach it from ${seaWhat(s.seas[h.launch]?.name ?? 'sea')}.` : base ? `Beyond its aircraft from ${s.fleets.find((x) => x.id === id)?.port ?? 'its base'}: from ${base.name} they reach it.` : '',
      h.atWar ? '' : `${who ? upFirst(theName(s, h.holder)) : h.holder} is at peace with you. Declare war first: a strike flown in the month war is declared goes in without warning.`,
    ].filter(Boolean);
    const buttons = h.launch >= 0
      ? [{ label: 'STRIKE FROM THE AIR', act: `fleetstrike:${id}:${h.region}`, ok: up && !h.why, tip: h.why ?? 'It sails to the nearest sea from which its aircraft reach the harbour, and its wings go in with this month\'s air war. Ships at anchor cannot manoeuvre.' }]
      : base ? [{ label: `MOVE BASE TO ${base.name.toUpperCase()}`, act: `fleetstrikebase:${id}:${base.id}`, ok: up && !passing, tip: moveTip(base, `Its new home port: from there its aircraft reach ${h.name}.`) }] : [];
    return { nat: h.holder, title: `${h.name}${who ? ` (${who.adj ?? who.name})` : ''}`, lines, buttons };
  });
  // (The far side's dated rows) A base move of the staff's plan that waits on him: he keeps the fleet, or runs the navy.
  const fb = s.fleets.find((x) => x.id === id);
  const waits = fb ? bookBaseOf(s, fb) : null;
  const plan: PageRow[] = waits ? [{
    nat: card.nat, title: waits.region.name,
    lines: [
      `${waits.words} (${turnToDate(waits.turn).label}).`,
      staffRunsDesk(s, 'navy') ? 'You keep it under your own orders: hand it back to your admirals and it goes there with their next month.' : 'You run the navy yourself: the move is yours to make.',
    ],
    buttons: [{ label: `MOVE BASE TO ${waits.region.name.toUpperCase()}`, act: `fleetbookbase:${id}`, ok: up && !passing, tip: moveTip(waits.region, 'Its new home port, where the staff\'s plan has it. It spends the month in harbour there.') }],
  }] : [];
  // (Release 2, the far chart: struck at anchor, the move out of the strikers' reach that the news offers him.)
  const away = fp && !passing && struckLine(s, fp) ? safeHarbour(s, fp) : null;
  const withdraw: PageRow[] = away ? [{
    nat: card.nat, title: away.name,
    lines: [`The nearest friendly harbour out of reach of the aircraft that struck it at anchor at ${fp!.port}.`],
    buttons: [{ label: `WITHDRAW TO ${away.name.toUpperCase()}`, act: `fleetstrikebase:${id}:${away.id}`, ok: up, tip: moveTip(away, 'Its new home port, out of the strikers\' reach. It spends the month in harbour there.') }],
  }] : [];
  const joins: PageRow[] = (o?.merge ?? []).map((other) => {
    const f = fleetView(s, other);
    // (1.5.3, playtest #26) "1 ship", not "1 ships", here and in the room's note.
    return { nat: card.nat, title: f?.name ?? 'A fleet', lines: [f ? `${f.ships} ship${f.ships === 1 ? '' : 's'}. ${f.doing}.` : ''], buttons: [{ label: 'JOIN IT', act: `fleetmerge:${id}:${other}`, ok: up, tip: 'The two become one fleet under the other\'s flag and orders.' }] };
  });
  const gap = card.screen.gap > 0 ? ` ${cap1(card.screen.word)}: it has ${card.screen.have} destroyers where its heavy ships need ${card.screen.need}.` : '';
  const who = whoSails(s, id);
  const fl = s.fleets.find((x) => x.id === id);
  const task = fl ? taskLine(s, fl) : '';
  const why = fl ? fleetWhyNow(s, fl) : '';
  const whyTask = taskForceOn(s) && fl && !fl.task ? whyNotTaskForce(s, id) : null;
  // (The Pacific playtest of 24 December 2026: "the carriers cannot be sent south".) A fleet's base is moved on the map,
  // in peace too, and its page said so nowhere: one sentence, where a harbour is open to it now (fleetOptions' ports).
  const station = o && o.ports.length ? ' To station it elsewhere, take it in hand on the map and press a harbour of yours.' : '';
  const atPeace = !s.nations[card.nat]?.atWar.length;
  // (Release 2, shadow.ts and voyage.ts) What it shadows, and its voyage log, newest first.
  const shadowing = fl ? shadowLine(s, fl) : '';
  const voyage = fl ? voyageLines(s, fl) : [];
  return {
    id: `fleet:${id}`, title: card.name.toUpperCase(), headline: `${card.doing}`,
    // (Release 2, the far chart: struck at anchor this month or last, the card says so first, and where is out of reach.)
    // (1.5.2) Cut off beyond a shut strait: the cut-off line heads the note.
    note: `${cutOffNote(s, id)}${fl && struckLine(s, fl) ? `${struckLine(s, fl)} ` : ''}${card.admiral ? `${card.admiral.name} commands (level ${card.admiral.level}). ` : ''}${card.ships} ship${card.ships === 1 ? '' : 's'}, readiness ${share(card.ready)}.${gap}${card.shelled ? ' Its guns have spoken this month.' : ''}${fleetRuleNote(s, id)}${station}${why ? ` ${why}` : ''}${task ? ` ${task}` : ''}${who ? ` ${who}` : ''}`,
    top: [
      // (Release 2, the far chart: a fleet in passage to a new base is turned back by the same order.)
      // (1.5.2's #37 and 1.5.1's held fleet, both: the reason it is held comes first, else it says if it is the order now.)
      fl?.stance === 'passage' && fl.passage
        // (Waiting at sea with no harbour it can reach, it has none to turn back to: a harbour open to it is picked on the
        // map, as one opens. The fourth review, 25 November 2026, 12.)
        ? adrift(fl)
          ? { label: 'TURN BACK', act: `fleet:${id}:${fl.home}:port`, ok: false, tip: `${passageWhy(s, fl)} ${ADRIFT_PICK}` }
          : { label: 'TURN BACK', act: `fleet:${id}:${fl.home}:port`, ok: up, tip: `${passageWhy(s, fl)} Turned back, it makes for ${fl.passage.fromPort} again, steamed from where it is.` }
        : ((): PageButton => {
          // (1.5.2) Cut off at sea beyond a shut strait, it makes for the nearest friendly harbour on its side, or has none.
          const cut = !!fl && cutOff(s, fl), haven = cut && fl ? harbourFor(s, fl) : null;
          return { label: 'RETURN TO HARBOUR', act: `fleet:${id}:${s.fleets.find((f) => f.id === id)?.home ?? card.zone}:port`, ok: up && card.stance !== 'port' && !o?.held && (!cut || !!haven),
            tip: o?.held || (cut ? (haven && fl ? cutOffHomeTip(s, fl) : 'Cut off beyond a shut strait, and no friendly harbour on its side can take it.') : `${card.stance === 'port' ? 'It is in harbour now. ' : ''}Safe from the enemy fleet, and takes no part at sea.`) };
        })(),
      // (Release 2, the far chart: waiting at sea with no harbour it can reach, it may be scuttled on his order.)
      ...(fl && adrift(fl) ? [{ label: 'SCUTTLE IT', act: `fleetscuttle:${id}`, ok: up, tip: `${passageWhy(s, fl)} Scuttled, its ships go down at sea and are lost for good.` }] : []),
      ...(staffRunsDesk(s, 'navy') && fleetKeptByHand(s, id) ? [{ label: 'HAND BACK TO YOUR ADMIRALS', act: `fleetstaff:${id}`, ok: up, tip: HAND_BACK_TIP }] : []),
      ...(taskForceOn(s) && fl ? [fl.task
        ? { label: 'RELEASE TASK FORCE', act: `taskforce:${id}:off`, ok: up, tip: RELEASE_TIP }
        : { label: 'MAKE IT A TASK FORCE', act: `taskforce:${id}:on`, ok: up && !whyTask, tip: whyTask ?? TASK_TIP }] : []),
      ...(shadowing ? [{ label: 'STOP SHADOWING', act: `fleetshadow:${id}:off`, ok: up, tip: 'It stays where it is, under your orders, and no longer follows the enemy fleet.' }] : []),
      ...(wingsOfFleet(s, id).length ? [{ label: 'CARRIER AIRCRAFT', act: `open:wings:${id}`, ok: true, tip: 'The fighters and strike aircraft its carriers bring: search a sea for the enemy, strike a fleet, or raid a harbour.' }] : []),
    ],
    sections: [
      { heading: 'ITS SHIPS', text: '', rows: ships },
      { heading: 'ENEMY FLEETS TO ATTACK', text: '', rows: targets },
      { heading: 'SHADOWING', text: shadowing, rows: [] },
      { heading: 'ENEMY FLEETS TO SHADOW', text: '', rows: shadows },
      { heading: 'SEAS TO MINE', text: '', rows: minable },
      { heading: 'ENEMY HARBOURS TO STRIKE', text: '', rows: harbours },
      { heading: 'OUT OF THE STRIKERS\' REACH', text: '', rows: withdraw },
      { heading: 'THE STAFF\'S PLAN', text: '', rows: plan },
      // (1.5.2, the release review) Cut off, it is offered no sea: the section says why, not that the country is at peace.
      { heading: 'SEAS IN ITS REACH', text: seas.length ? '' : o?.held ? o.held : cutOffNote(s, id) ? cutOffWhyNoSea(s, id) : up ? (atPeace ? `The country is at peace: no fleet is sent to sea.${station ? ' It can still change its harbour.' : ''}` : `No sea lies within its reach from ${fl?.port ?? 'its base'}.`) : 'It is not your month.', rows: seas },
      { heading: 'LANES TO ESCORT', text: '', rows: lanes },
      { heading: 'COASTS TO SHELL', text: '', rows: coasts },
      { heading: 'FLEETS TO JOIN', text: '', rows: joins },
      { heading: 'VOYAGE LOG', text: voyage.join('\n'), rows: [] },
    ].filter((x) => x.rows.length || x.text),
  };
}

/**
 * (Release 2, fleetattack.ts; Brian 23 November 2026 22:23Z) The question before a fleet is sent straight at an enemy
 * fleet, as an army's face-off card asks it before an attack: the two sides, the odds, the chance it is won, what each
 * side is likely to lose, and the chances he is not found or slips away. SEND THEM IN fights it at once.
 */
function fleetAttackPage(s: Game, id: number, target: number): Page | null {
  const card = s.flags.open === 1 ? fleetView(s, id) : null;
  if (!card || card.nat !== s.human || !fleetAttackOn(s)) return null;
  const p = previewFleetAttack(s, id, target);
  if (!p) return null;
  const share = (x: number): string => `${Math.round(x * 100)}%`;
  // (1.5.3, playtest #26) "1 cruiser and 3 destroyers": the last of a list after "and".
  const lost = (x: Record<string, number>): string => {
    const parts = ['bb', 'cv', 'ca', 'dd', 'ss'].filter((c) => (x[c] ?? 0) > 0).map((c) => `${x[c]} ${SHIP_WORD[c][x[c] === 1 ? 0 : 1]}`);
    return parts.length ? listOf(parts) : 'nothing';
  };
  // (1.5.3, playtest #26) A battleship or carrier the likely count rounds away, though it may well go down, is named after it.
  const likely = (x: Record<string, number>, heavy: string[]): string => {
    const list = lost(x);
    if (!heavy.length) return list;
    const warn = `${listOf(heavy.map((c) => `a ${SHIP_WORD[c][0]}`))} may well go down`;
    return list === 'nothing' ? `Probably nothing, but ${warn}` : `${list}, and ${warn}`;
  };
  // (1.5.3, playtest #26) The fewest and the most each side loses as the dice fall, said plainly, and once where they are the same.
  const range = (r: Record<string, number>[], own: boolean): string => {
    const few = lost(r[0]), most = lost(r[1]);
    if (few === most) return `${own ? 'You lose' : 'He loses'} ${few} however the day goes.`;
    return own ? `At best you lose ${few}; at worst ${most}.` : `At the least he loses ${few}; at the most ${most}.`;
  };
  const them = p.theirs.fleets.find((x) => x.id === target);
  const name = them?.name ?? 'the enemy fleet';
  // (1.5.3, playtest #25) A fleet only reported is in harbour, and no more: the map gives it no port.
  const where = p.where === 'harbour' ? `in harbour${them?.known === 'exact' ? ` at ${p.port}` : ''}` : seaWhere(p.zoneName);
  const side = (fs: typeof p.ours.fleets, own: boolean): PageRow[] => fs.map((x) => ({
    nat: x.nat, title: `${x.name}${x.count >= 0 ? `  \u00B7  ${x.count} ${x.count === 1 ? 'ship' : 'ships'}` : x.size ? `  \u00B7  ${x.size.toLowerCase()}` : ''}`,
    lines: [
      x.ships ? ['bb', 'cv', 'ca', 'dd', 'ss'].filter((c) => (x.ships as unknown as Record<string, number>)[c] > 0).map((c) => `${(x.ships as unknown as Record<string, number>)[c]} ${SHIP_WORD[c][(x.ships as unknown as Record<string, number>)[c] === 1 ? 0 : 1]}`).join(', ') : 'Reported, not identified: its ships and strength are not known.',
      own ? `${x.admiral ? `${x.admiral} commands. ` : ''}Readiness ${share(x.ready ?? 1)}.` : '',
      x.power !== null ? `Fleet strength ${Math.round(x.power)}.` : '',
    ].filter(Boolean),
    buttons: [],
  }));
  // (1.5.3, the release review) A fleet the player's side has not found at all (an old page, a fleet since lost from
  // sight) is refused, and the card says nothing of where it is: not its sea, not whether it is in harbour, and not the
  // fleets of either side that would fight beside it there. Only the fleet that was to be sent is shown.
  if (!them) {
    const why = p.why ?? 'No such enemy fleet is known.';
    return {
      id: `fleetattack:${id}:${target}`, title: 'ATTACK THE ENEMY FLEET?', headline: why, note: `${card.name} against the enemy fleet.`,
      top: [
        { label: 'SEND THEM IN', act: `fleetattack:${id}:${target}`, ok: false, tip: why, danger: false },
        { label: 'CALL IT OFF', act: `goto:fleet:${id}`, ok: true, tip: 'The fleet stays where it is, in your hand.' },
      ],
      sections: [
        { heading: 'YOUR SHIPS', text: '', rows: side(p.ours.fleets.filter((x) => x.id === id), true) },
        { heading: 'THE ODDS', text: 'Nothing of his strength is known: the odds cannot be given.', rows: [] },
      ].filter((x) => x.rows.length || x.text),
    };
  }
  const ticket: PageRow[] = p.lines.map((l) => ({ nat: '', title: l.label, lines: [l.value, l.effect ?? ''].filter(Boolean), buttons: [] }));
  const losses: PageRow[] = p.odds ? [
    { nat: card.nat, title: 'You are likely to lose', lines: [likely(p.likely.ours as unknown as Record<string, number>, p.risk.ours), range(p.range.ours as unknown as Record<string, number>[], true)], buttons: [] },
    { nat: them?.nat ?? '', title: 'He is likely to lose', lines: [likely(p.likely.theirs as unknown as Record<string, number>, p.risk.theirs), range(p.range.theirs as unknown as Record<string, number>[], false)], buttons: [] },
  ] : [];
  return {
    id: `fleetattack:${id}:${target}`, title: `ATTACK ${name.toUpperCase()}?`,
    // (1.5.3) The odds as the card's own lines say them: "more than 10", and "less than 0.1", not "0.0" (seaplan.ts).
    headline: p.why ? p.why : p.odds ? `${p.verdict}: ${oddsWord(p.odds.mid)} to 1, about ${share(p.win)} to win` : 'Its strength is not known',
    note: `${card.name} against ${name}, ${where}. ${p.where === 'harbour' ? 'Ships at anchor cannot manoeuvre, and the harbour\'s guns fire on the attackers.' : 'Fought at once, on the ships, guns, air cover, training and readiness of both sides.'}`,
    top: [
      { label: 'SEND THEM IN', act: `fleetattack:${id}:${target}`, ok: !p.why, tip: p.why ?? 'The fleet sails at once and the battle is fought now. The side that loses makes for its home port.', danger: !p.why && p.win < 0.4 },
      { label: 'CALL IT OFF', act: `goto:fleet:${id}`, ok: true, tip: 'The fleet stays where it is, in your hand.' },
    ],
    sections: [
      { heading: 'YOUR SHIPS', text: '', rows: side(p.ours.fleets, true) },
      { heading: 'HIS SHIPS, AS FAR AS YOU KNOW', text: '', rows: side(p.theirs.fleets, false) },
      { heading: 'THE ODDS', text: p.odds ? '' : 'Nothing of his strength is known: the odds cannot be given.', rows: ticket },
      { heading: 'IF IT IS FOUGHT', text: '', rows: losses },
      { heading: 'WORTH KNOWING', text: p.notes.join('\n'), rows: [] },
    ].filter((x) => x.rows.length || x.text),
  };
}

/** The question before a coast is shelled: what the guns would do to the troops there, or to the city, and what the shore would answer. */
function shellPage(s: Game, id: number, region: number): Page | null {
  const card = s.flags.open === 1 ? fleetView(s, id) : null;
  const r = s.regions[region];
  if (!card || card.nat !== s.human || !r) return null;
  const share = (x: number): string => `${Math.round(x * 100)}%`;
  const rows: PageRow[] = [];
  for (const what of ['troops', 'city'] as const) {
    const plan = previewBombard(s, id, region, what);
    if (!plan || !plan.can[what]) continue;
    const does = what === 'troops' ? `The troops there (${plan.corps} corps, ${plan.divs} division${plan.divs === 1 ? '' : 's'}) would lose about ${share(plan.cut)} of their order, and fight the weaker for it until they have rested.`
      : `About ${share(plan.output)} of ${r.name}'s output would be stopped for a month: ${(plan.nation * 100).toFixed(1)}% of ${s.nations[r.ctrl]?.adj ?? 'the enemy\'s'} production.`;
    rows.push({
      nat: r.ctrl, title: what === 'troops' ? 'The troops on the coast' : 'The city and its works',
      lines: [does, plan.fort > 0 ? `A fortress of level ${plan.fort} answers: it is likely to sink about ${share(plan.reply)} of the cruisers and destroyers that stand in.` : 'No fortress answers from the shore.', ...plan.lines.map((l) => `${l.label}: ${l.value}${l.effect ? ` (${l.effect})` : ''}`)],
      buttons: [{ label: what === 'troops' ? 'SHELL THE TROOPS' : 'SHELL THE CITY', act: `fleetshell:${id}:${region}:${what}`, ok: !plan.why, tip: plan.why ?? 'The fleet stands in and opens fire. Its guns speak once a month.' }],
    });
  }
  return {
    id: `shell:${id}:${region}`, title: `SHELL ${r.name.toUpperCase()}?`, headline: `${card.name}, with guns of weight ${Math.round(card.guns)}`,
    note: 'A fleet with heavy guns can stand in to an enemy coast and shell it: the troops in the open there, or the docks and works of its city. Battleships and cruisers do the work; a fortress on the coast shoots back.',
    top: [{ label: 'THE FLEET\'S OTHER ORDERS', act: `open:fleet:${id}`, ok: true, tip: '' }],
    sections: [{ heading: 'WHAT TO SHELL', text: rows.length ? '' : card.shelled ? 'Its guns have spoken this month: they can speak again next month.' : 'There is nothing there the guns can reach.', rows }],
  };
}

/** The side a country stands with, for the end of a sentence: "the League", "the Allies". */
const sideWords = (n: Nation): string => { const b = bloc(n); return b === 'league' ? LEAGUE.name : b === 'axis' ? 'the Axis' : b === 'allies' ? 'the Allies' : 'nobody'; };

/**
 * How one thing a goal asks for stands today, as the objectives page says it under the tick: who holds the city, how
 * many divisions there are, and for a thing still open the screen that deals with it (release 2: the goals of the
 * smaller countries ask for armies, leagues and trade contracts, which no "GO THERE" answers).
 */
function goalLine(s: Game, me: string, c: GoalCheck): string {
  const r = c.place !== undefined ? s.regions[c.place] : undefined;
  const n = (x: number): string => (Math.round(x * 10) / 10).toLocaleString('en-US');
  const who = c.who && s.nations[c.who] ? theName(s, c.who) : '';
  switch (c.kind) {
    // (24 December 2026, from a war as America: Paris "in the hands of France: it must be yours or an ally's" read as an
    // order to take it from a friend. A holder he is not at war with is said to be no enemy, with what makes it count.)
    case 'hold': return !r ? (c.done ? 'Done.' : 'Not yet.') : c.done ? `Held by ${theName(s, r.ctrl)}.`
      : !atWar(s, me, r.ctrl) && s.nations[r.ctrl]?.alive ? `Held by ${theName(s, r.ctrl)}, no enemy of yours: it counts the day ${theName(s, r.ctrl)} is your ally.`
      : `In the hands of ${theName(s, r.ctrl)}: it must be yours or an ally's.`;
    case 'own': return !r ? (c.done ? 'Done.' : 'Not yet.') : c.done ? 'Under your flag.' : allied(s, me, r.ctrl) ? `${upFirst(theName(s, r.ctrl))} keeps it: it must be under your own flag.` : `In the hands of ${theName(s, r.ctrl)}: it must be under your own flag.`;
    case 'all': {
      const lost = c.names ?? [];
      return c.done ? 'All of them are under your flag.' : `${listNames(lost.slice(0, 3))}${lost.length > 3 ? ` and ${lost.length - 3} more` : ''} ${lost.length === 1 ? 'is' : 'are'} in other hands. Take ${lost.length === 1 ? 'it' : 'them'} back before the day and the goal still stands.`;
    }
    case 'land': return c.done ? `${n(c.have ?? 0)} today.` : `${n(c.have ?? 0)} today: ${n((c.need ?? 0) - (c.have ?? 0))} more to take.`;
    case 'div': return c.done ? `${n(c.have ?? 0)} today, forts not counted.` : `${n(c.have ?? 0)} today, forts not counted: ${n((c.need ?? 0) - (c.have ?? 0))} more to raise. Open ${orderDoor()} to raise them.`;
    case 'league': {
      if (c.done) return `Both are members of ${LEAGUE.name}.`;
      const mine = !!s.nations[me]?.league, theirs = !!(c.who && s.nations[c.who]?.league);
      return mine ? `${upFirst(who)} is not a member yet: invite it in DIPLOMACY.`
        : theirs ? `${upFirst(who)} is a member of ${LEAGUE.name} and you are not: join it in DIPLOMACY, under YOUR COUNTRY'S PATH.`
        : `Open DIPLOMACY and look under YOUR COUNTRY'S PATH: found ${LEAGUE.name} with ${who}, or join it once it stands and invite ${who}.`;
    }
    case 'pact': return c.done ? `You stand with ${s.nations[me] ? sideWords(s.nations[me]) : 'others'}.` : `You stand alone. Open DIPLOMACY and look under YOUR COUNTRY'S PATH: ${LEAGUE.name}, the Axis or the Allies.`;
    case 'trade': {
      const sold = c.have ?? 0, year = c.need ?? 12;
      if (c.done) return sold >= year ? `${sold} months sold: a year's worth counts, with or without a buyer on the day.` : 'A buyer has it.';
      return `No buyer today${sold ? `, and ${sold} month${sold === 1 ? '' : 's'} sold so far` : ''}. The bids come on its trade card, at your capital on the map: choose a buyer there. A contract running on the day counts, and so do ${year} months sold by then.`;
    }
    case 'beaten': return c.done ? 'Beaten.' : c.who && s.nations[me]?.atWar.includes(c.who) ? 'Still in the war.' : `You are at peace with ${who}: that war is yours to start, in DIPLOMACY.`;
    case 'ashore': return c.done ? 'Ashore.' : `Not yet. Your ships carry ${s.nations[me]?.sealift ?? 0} corps a month.`;
    default: return c.done ? 'Done.' : 'Not yet.';
  }
}

/**
 * The next step toward the player's nearest open goal, for the head of the chief's list (release 2; the campaign
 * playtest of 22 December 2026: a waiting small country had no next step at all, and Germany in 1944, with only "beat
 * the Soviet Union" left and at peace with it, was told of idle trading houses). Only what the map does not already
 * say: an army, a league or a contract still short, and an objective held by a country he is at peace with while he
 * fights nobody else for the goal. A war in hand needs no row. The bold campaign is an offer and never a chore.
 */
function goalRow(s: Game, me: Nation): { k: string; t: string; tip: string } | null {
  for (const key of ['short', 'long'] as GoalKey[]) {
    const goal = goalOf(s, me.id, key);
    if (!goal || goalState(s, key) !== 'open' || goalBarred(s, me.id, goal)) continue;
    const open = goalChecks(s, me.id, goal).filter((c) => !c.done);
    if (!open.length) continue; // (everything holds and only the day is awaited: the next goal has the next step)
    const head = `The ${GOAL_NAME[key]}, ${goal.title}: ${goal.text}`;
    const fit = (t: string, short: string): string => (t.length <= 34 ? t : short);
    const pick = (kind: GoalCheck['kind']): GoalCheck | undefined => open.find((c) => c.kind === kind);
    const league = pick('league'), trade = pick('trade'), pact = pick('pact'), div = pick('div');
    if (league) return { k: 'page:goals', t: fit(`YOUR GOAL: A LEAGUE WITH ${(s.nations[league.who!]?.name ?? '').toUpperCase()}`, 'YOUR GOAL NEEDS A LEAGUE'), tip: `${head} ${goalLine(s, me.id, league)}` };
    // (A contract is his to sign only while bids stand: with none there is nothing to press, and the next thing is named.)
    const bids = trade ? (goal.trade ?? []).map((id) => ({ row: rowById(s, id), n: Object.keys(heldOf(s, id)?.round?.bids ?? {}).length })).find((x) => x.row && x.n > 0) : undefined;
    if (trade && bids) return { k: 'page:goals', t: 'YOUR GOAL: CHOOSE A BUYER', tip: `${head} ${bids.n === 1 ? 'One bid stands' : `${upFirst(inWords(bids.n))} bids stand`} for your ${bids.row!.name}, and nothing is sold until you choose: its trade card is at your capital on the map.` };
    // (Only a buyer is awaited, and no bid stands yet: the next campaign has the next step.)
    if (open.every((c) => c.kind === 'trade')) continue;
    if (pact) return { k: 'page:goals', t: 'YOUR GOAL: DO NOT STAND ALONE', tip: `${head} ${goalLine(s, me.id, pact)}` };
    if (div) {
      const short = Math.ceil((div.need ?? 0) - (div.have ?? 0));
      return { k: 'page:goals', t: `${short} DIVISION${short === 1 ? '' : 'S'} SHORT OF YOUR GOAL`, tip: `${head} You have ${Math.floor(div.have ?? 0)} of the ${div.need}. Open ${orderDoor()} to raise more.` };
    }
    // The country that stands between him and each thing still open: its holder, or the nation to beat. While he is
    // at war with one of them the map says what to do. With none, the list names the one whose war is his to start: a
    // nation to beat, or one that holds a city his own flag must fly over. (A city an ally's flag would do for is left
    // out: neutral America is not told to march on Paris.)
    const foeOf = (c: GoalCheck): string | null => (c.kind === 'beaten' ? c.who ?? null : (c.kind === 'hold' || c.kind === 'own') && c.place !== undefined ? s.regions[c.place].ctrl : null);
    const stands = open.map((c) => ({ c, foe: foeOf(c) })).filter((x) => x.foe && x.foe !== me.id && s.nations[x.foe]?.alive);
    if (stands.length && !stands.some((x) => me.atWar.includes(x.foe!))) {
      const may = new Set(declarable(s));
      const x = stands.find((y) => y.c.kind !== 'hold' && may.has(y.foe!));
      if (x) {
        const them = theName(s, x.foe!), last = open.length === 1 ? 'last ' : '';
        if (x.c.kind === 'beaten') return { k: 'page:goals', t: fit(`${last.toUpperCase()}OBJECTIVE: ${them.toUpperCase()}`, 'YOUR OBJECTIVE IS AT PEACE'), tip: `${head} Your ${last}objective is ${them}, and you are at peace with it. That war is yours to start: open DIPLOMACY.` };
        const town = s.regions[x.c.place!];
        // (The objectives page, as every goal row: a row that goes to a place is read by the 3D game as a town of his
        // under siege, and drawn as one about to be lost.)
        return { k: 'page:goals', t: fit(`${last.toUpperCase()}OBJECTIVE: ${town.name.toUpperCase()}`, 'YOUR OBJECTIVE IS AT PEACE'), tip: `${head} Your ${last}objective is ${town.name}, which ${them} holds, and you are at peace with ${them}. That war is yours to start: open DIPLOMACY.` };
      }
    }
    const ashore = pick('ashore');
    if (ashore && me.atWar.length) {
      // (The playtest's America: 83 corps at home in 1945, for want of knowing what its ships carry.)
      const home = s.corps.filter((c) => c.nat === me.id && !c.dead && c.kind !== 'fort' && (s.regions[c.reg].first ?? s.regions[c.reg].owner) === me.id && !s.regions[c.reg].overseas).length;
      return { k: 'page:goals', t: 'OBJECTIVE: AN ARMY ASHORE', tip: `${head} ${ashore.label} is still to come. ${home === 1 ? 'One corps stands' : `${home} corps stand`} at home, and your ships carry ${me.sealift} a month. Troopships, ordered in ${orderDoor()}, carry more.` };
    }
    return null; // (a war in hand, or ground to win back: the map says it)
  }
  return null;
}

/** What winning means: the player's short campaign and his long one, each thing they ask for ticked or not, and how long is left. */
function goalsPage(s: Game): Page | null {
  // (The playtest of 22 December 2026: after the fall the page answered nothing, so what had been won could not be read.)
  // A player whose country has fallen still reads its page: every campaign is decided, and it says how each ended.
  const me = s.human ?? playerLost(s) ?? fallenNation;
  if (!me || !s.nations[me]) return null;
  const gone = !s.human;
  const date = (turn: number): string => turnToDate(turn).label;
  const sections: Page['sections'] = [];
  let open = 0, wonAny = 0;
  for (const key of GOAL_KEYS) {
    const goal = goalOf(s, me, key);
    if (!goal) continue;
    const barred = goalBarred(s, me, goal);
    const state = goalState(s, key) === 'open' && barred ? 'out' : goalState(s, key);
    const checks = goalChecks(s, me, goal);
    const done = checks.filter((c) => c.done).length;
    const left = goalEnds(goal) - s.turn;
    if (state === 'open') open++;
    if (state === 'won') wonAny++;
    const standing = state === 'won' ? 'Won.' : state === 'lost' ? (key === 'bold' && s.nations[me]?.alive ? 'Not taken up: its time ran out.' : 'Lost: its time ran out, or the country fell.')
      : state === 'out' ? (barred && goal.trade?.length ? 'Not in play while trade contracts are switched off: the switch is Neutral war sales, in OPTIONS.' : 'Not in play in this campaign.')
      : `${done} of ${checks.length} done, ${goalWhen(goal, date)}${goal.outlast === undefined && left >= 0 ? ` (${left} month${left === 1 ? '' : 's'} left)` : ''}.`;
    sections.push({
      heading: `THE ${GOAL_NAME[key].toUpperCase()}  \u00B7  ${goal.title.toUpperCase()}`,
      text: `${goal.text}${key === 'bold' && state === 'open' ? '\nAn offer, never a duty: nothing is lost by leaving it.' : ''}\n${standing}`,
      rows: checks.map((c) => {
        const r = c.place !== undefined && (c.kind === 'hold' || c.kind === 'own' || !c.done) ? s.regions[c.place] : undefined;
        return {
          nat: r ? r.ctrl : '', title: `${c.done ? '\u2713' : '\u25CB'}  ${c.label}`,
          lines: [goalLine(s, me, c)],
          buttons: r ? [{ label: 'GO THERE', act: `goto:region:${r.id}`, ok: true, tip: 'Looks at the place on the map.' }] : [],
        };
      }),
    });
  }
  if (!sections.length) return null;
  return {
    id: 'goals', title: 'YOUR OBJECTIVES', headline: wonAny ? `${wonAny} campaign${wonAny === 1 ? '' : 's'} won${open ? `, ${open} still to win` : ''}` : open ? `${open} campaign${open === 1 ? '' : 's'} to win` : 'Nothing left to win',
    note: gone ? `What ${theName(s, me)} played for, and how each campaign ended. The country has fallen, and the war goes on without you.` : 'What winning means for your country. Goals judge the war and never change it: you can play on after they are decided.',
    top: [], sections,
  };
}

/** Every force the player commands, each with a way to go to it: his armies by where they stand, his fleets, his airfields. */
/**
 * (Release 2, HOLD THIS LINE) The two presses at the head of the FORCES page: the whole rear told to hold, and every
 * such order taken back. Each shows only while it would do something, with its count on the button.
 */
function holdTop(s: Game, offer: boolean, up: boolean): PageButton[] {
  const out: PageButton[] = [];
  try {
    const rear = offer ? rearToPost(s).length : 0, held = up ? heldArmies(s).length : 0;
    if (rear > 0) out.push({ label: `HOLD THE REAR: ${rear} ${rear === 1 ? 'ARMY' : 'ARMIES'}`, act: 'postrear', ok: true, tip: `${rear === 1 ? 'One army stands' : `${rear} armies stand`} where no enemy is next door. One press tells ${rear === 1 ? 'it' : 'them all'} to hold: ${rear === 1 ? 'it asks' : 'they ask'} for no more orders, month after month, until you give one or an enemy comes next door. Armies beside the enemy are left to you.` });
    if (held > 0) out.push({ label: `TAKE BACK ${held} HOLD ${held === 1 ? 'ORDER' : 'ORDERS'}`, act: 'postnone', ok: true, tip: `${held === 1 ? 'One army holds its line' : `${held} armies hold their lines`}. One press takes ${held === 1 ? 'the order' : 'every such order'} back, and ${held === 1 ? 'it waits' : 'they wait'} for your orders again.` });
  } catch { /* rules without the order */ }
  return out;
}

function forcesPage(s: Game): Page | null {
  const me = s.human;
  if (!me) return null;
  const up = humanUp(s) && !onEve(s);
  const num = (n: number): string => Math.round(n).toLocaleString('en-US');
  const places = new Map<number, Corps[]>();
  for (const c of s.corps) if (!c.dead && c.nat === me) places.set(c.reg, [...(places.get(c.reg) ?? []), c]);
  let canMove = 0;
  // (Release 2, HOLD THIS LINE; the plan's part 5: "Armies you've posted stay posted and stop asking for orders every
  // month".) The list says which armies hold their line, posts one or takes its order back, and posts the whole
  // rear at one press: the Soviet Union's twenty-one armies in September 1939 are one press, not forty.
  const offer = up && holdOrderOn();
  let holding = 0;
  const armies: PageRow[] = [...places.entries()].map(([reg, cs]) => {
    const moving = cs.filter((c) => up && canOrder(s, c) && c.ap > 0);
    const field = cs.filter((c) => c.kind !== 'fort');
    const holds = holdsWord(s, reg);
    const front = holds ? atFront(s, reg) : false;
    if (holds === 'all' || holds === 'some') holding++;
    if (moving.length && holds !== 'all') canMove++;
    const gen = cs.map((c) => generalOf(s, c)?.name).find(Boolean);
    const kinds = new Map<string, number>();
    for (const c of field) kinds.set(KIND[c.kind]?.label ?? c.kind, (kinds.get(KIND[c.kind]?.label ?? c.kind) ?? 0) + c.divs);
    // (1.5.2, playtest #36: each kind with its own count and noun, "1 infantry division, 2 engineer divisions", never
    // "1 infantry divisions"; the kinds' words as a division is named, "armoured" and "engineer".)
    // (The words are offers-look.ts's DIV_WORD, which the offers page reads too.)
    const what = [...kinds.entries()].map(([k, n]) => `${n} ${DIV_WORD[k] ?? k.toLowerCase()} division${n === 1 ? '' : 's'}`).join(', ');
    const held = holds === 'all' ? `It holds this line and asks for no orders until you give it one${front ? '' : ', or an enemy comes next door'}.`
      : holds === 'some' ? 'Part of it holds this line and asks for no orders.' : '';
    const hides = stormLine(s, s.regions[reg]); // (release 2, stormwait.ts)
    const buttons: PageButton[] = [{ label: 'GO THERE', act: `goto:army:${reg}`, ok: true, tip: 'Looks at the army and picks it up.' }];
    if (offer && (holds === 'none' || holds === 'some')) buttons.push({ label: 'HOLD THIS LINE', act: `posthold:${reg}:1`, ok: true, tip: `This army stays where it is and asks for no more orders, month after month, until you give it one${front ? ' or take this back' : ', or an enemy comes next door'}.` });
    // (An order given can always be taken back here, as on the army's card: also where the game no longer offers it.)
    if (up && (holds === 'all' || holds === 'some')) buttons.push({ label: 'TAKE THE ORDER BACK', act: `posthold:${reg}:0`, ok: true, tip: 'This army waits for your orders again, every month.' });
    return {
      // (those that still ask come first; an army that holds its line asks for nothing, and is listed after them)
      sort: (moving.length && holds !== 'all' ? 0 : 1) * 1e6 - cs.reduce((n, c) => n + men(c), 0) / 1000,
      row: {
        nat: me, title: `${s.regions[reg].name}${gen ? `  ·  ${gen}` : ''}`,
        lines: [`${cs.length} corps, ${num(cs.reduce((n, c) => n + men(c), 0))} men${what ? `: ${what}` : ''}.`, hides ?? '', held || (moving.length ? `${moving.length} corps can still move this month.` : up ? 'It has used its month, or holds its ground.' : '')].filter(Boolean),
        buttons,
      },
    };
  }).sort((a, b) => a.sort - b.sort).map((x) => x.row);
  const fleets: PageRow[] = s.fleets.filter((f) => f.nat === me && f.ships.bb + f.ships.cv + f.ships.ca + f.ships.dd + f.ships.ss > 0).map((f) => {
    const parts = [[f.ships.bb, 'battleships'], [f.ships.cv, 'carriers'], [f.ships.ca, 'cruisers'], [f.ships.dd, 'destroyers'], [f.ships.ss, 'submarines']].filter((x) => (x[0] as number) > 0).map((x) => `${x[0]} ${x[1]}`).join(', ');
    const sea = s.seas[f.zone]?.name ?? 'the sea';
    return {
      nat: me, title: f.name,
      lines: [`${parts}.`, `${fleetView(s, f.id)?.doing ?? (f.stance === 'port' ? `In harbour at ${f.port}` : f.stance === 'raid' ? `Raiding shipping in the ${sea}` : `On patrol in the ${sea}`)}.`],
      buttons: [{ label: 'GO THERE', act: `goto:fleet:${f.id}`, ok: true, tip: 'Looks at the fleet and picks it up.' }],
    };
  });
  const bases = new Map<number, Game['airFleets']>();
  for (const f of s.airFleets) if (f.nat === me && f.ftr + f.bmr >= 1) bases.set(f.base, [...(bases.get(f.base) ?? []), f]);
  const fields: PageRow[] = [...bases.entries()].map(([reg, fs]) => ({
    nat: me, title: s.regions[reg]?.name ?? 'An airfield',
    lines: [`${fs.length} air group${fs.length === 1 ? '' : 's'}: ${num(fs.reduce((n, f) => n + f.ftr, 0))} fighters, ${num(fs.reduce((n, f) => n + f.bmr, 0))} bombers.`, fs.map((f) => f.name).slice(0, 6).join(', ') + (fs.length > 6 ? ` and ${fs.length - 6} more` : '') + '.'],
    buttons: [{ label: 'OPEN THE AIRFIELD', act: `goto:field:${reg}`, ok: true, tip: 'Looks at the airfield and opens it.' }],
  }));
  return {
    id: 'forces', title: 'YOUR FORCES', headline: `${armies.length} arm${armies.length === 1 ? 'y' : 'ies'}, ${fleets.length} fleet${fleets.length === 1 ? '' : 's'}, ${fields.length} airfield${fields.length === 1 ? '' : 's'} with aircraft`,
    note: (up ? (canMove ? `${canMove} of your armies can still move this month. They are listed first.` : holding ? 'No army is waiting for an order.' : 'Every army has used its month.') : 'It is not your month.')
      + (holding ? ` ${holding === 1 ? 'One army holds its line and asks' : `${holding} armies hold their lines and ask`} for no orders.` : ''),
    // (Version 72) The crossings of a defended sea, and the plan the player names among them: the grand campaign only.
    top: [
      ...(seaCalls.crossings && s.flags.open === 1 ? [{ label: 'SEA CROSSINGS', act: 'open:crossings', ok: true, tip: 'Each enemy shore your army cannot march to: the safest way over, what bars it, and what would make it safer. Name one as your plan.' }] : []),
      ...holdTop(s, offer, up),
    ],
    sections: [
      { heading: 'ARMIES', text: armies.length ? '' : 'You have no army in the field.', rows: armies },
      { heading: 'FLEETS', text: fleets.length ? '' : 'You have no fleet.', rows: fleets },
      { heading: 'AIRFIELDS', text: fields.length ? '' : 'You have no aircraft.', rows: fields },
    ],
  };
}

/** One of the rooms the general panel shows. region is the province selected on the map, or -1. */
const moneyWords = (pp: number): string => shown(pp).toLocaleString('en-US');
const monthsWords = (n: number): string => `${n} month${n === 1 ? '' : 's'}`;

/**
 * The situation as a campaign opens, told as a flight over the map: the player's capital, each enemy's frontier,
 * his friends, what he is short of, and his first objective. Each stop has a place to look at, how close, which way
 * the eye is turned, a heading and a few plain sentences. Only what the player may know is said.
 */
function briefing() {
  const s = game();
  const me = s.human && s.nations[s.human]?.alive ? s.nations[s.human] : null;
  if (!me) return { ok: false };
  const seen = sight(s);
  const cards: { region: number; zoom: number; turn: number; title: string; text: string }[] = [];
  const cap = me.capital >= 0 ? me.capital : s.regions.find((r) => r.ctrl === me.id)?.id ?? -1;
  const num = (n: number): string => Math.round(n).toLocaleString('en-US');
  const count = (n: number, one: string, many: string): string => `${num(n)} ${Math.round(n) === 1 ? one : many}`;
  // What answers to him.
  const mine = s.corps.filter((c) => !c.dead && c.nat === me.id);
  // (Counted as YOUR FORCES counts its armies, every province where his corps stand: the playtest's finding 13.)
  const places = new Set(mine.map((c) => c.reg)).size;
  const divs = mine.reduce((n, c) => n + c.divs, 0);
  const ships = s.fleets.filter((f) => f.nat === me.id).reduce((n, f) => n + f.ships.bb + f.ships.cv + f.ships.ca + f.ships.dd + f.ships.ss, 0);
  const planes = s.airFleets.filter((f) => f.nat === me.id).reduce((n, f) => n + f.ftr + f.bmr, 0);
  const forces = [count(divs, 'division', 'divisions') + ` in ${count(places, 'army', 'armies')}`, ships ? count(ships, 'warship', 'warships') : '', planes >= 1 ? `${num(planes)} aircraft` : ''].filter(Boolean);
  cards.push({
    region: cap, zoom: 0.4, turn: 0, title: `${me.name.toUpperCase()}  \u00B7  ${turnToDate(s.turn).label.toUpperCase()}`,
    text: `You lead ${theName(s, me.id)}${s.regions[cap] ? ` from ${townIn(s, cap)?.name ?? s.regions[cap].name}` : ''}. ${listOf(forces)} answer to you.${budgeted(s) ? ` The treasury holds ${inHand(me.pp).toLocaleString('en-US')}.` : ''}`,
  });
  // His enemies: each where its ground meets his, or at its capital if the sea lies between.
  const foes = me.atWar.filter((id) => s.nations[id]?.alive).sort((a, b) => fieldArmy(s, b) - fieldArmy(s, a));
  let turn = -18;
  for (const foe of foes.slice(0, 3)) {
    const them = s.nations[foe];
    let best = -1, bestSeen = -1;
    for (const r of s.regions) {
      if (r.ctrl !== foe || !r.nb.some((n) => s.regions[n].ctrl === me.id)) continue;
      const there = seen[r.id] > 0 ? s.corps.filter((c) => !c.dead && c.reg === r.id && c.nat === foe).reduce((n, c) => n + c.divs, 0) : 0;
      if (there > bestSeen) { bestSeen = there; best = r.id; }
    }
    const theirCap = them.capital >= 0 ? s.regions[them.capital] : null;
    if (best >= 0) {
      const inSight = s.regions.filter((r) => r.ctrl === foe && seen[r.id] > 1).reduce((n, r) => n + s.corps.filter((c) => !c.dead && c.reg === r.id && c.nat === foe).reduce((m, c) => m + c.divs, 0), 0);
      cards.push({
        region: best, zoom: 0.33, turn, title: `AT WAR WITH ${theName(s, foe).toUpperCase()}`,
        text: `${cap1(theName(s, foe))} lies across this frontier.${inSight ? ` ${count(inSight, 'division', 'divisions')} of its army ${inSight === 1 ? 'is' : 'are'} in sight.` : ' What it has behind the frontier is not known.'}${theirCap ? ` Its capital is ${townIn(s, theirCap.id)?.name ?? theirCap.name}.` : ''}`,
      });
    } else if (theirCap) {
      cards.push({
        region: theirCap.id, zoom: 0.5, turn, title: `AT WAR WITH ${theName(s, foe).toUpperCase()}`,
        text: `${cap1(theName(s, foe))} has no frontier with you: the sea, or another country, lies between. Its fleets and its bombers can still reach you, and yours can reach it.`,
      });
    }
    turn = -turn;
  }
  if (!foes.length) {
    // At peace: the strongest power on his borders.
    const near = [...new Set(s.regions.filter((r) => r.ctrl === me.id).flatMap((r) => r.nb.map((n) => s.regions[n].ctrl)).filter((id) => id !== me.id && s.nations[id]?.alive))].sort((a, b) => fieldArmy(s, b) - fieldArmy(s, a));
    const big = near[0];
    const at = big ? s.regions.find((r) => r.ctrl === big && r.nb.some((n) => s.regions[n].ctrl === me.id))?.id ?? cap : cap;
    // (24 December 2026, from a war as America: "Mexico is the strongest power on your borders, with 2 divisions" was all
    // the card said of a country whose objectives lie over the sea. The powers that hold the places his open objectives
    // name, or that they name to be beaten, are said too: not his own side's, and not the neighbours just named.)
    const lean = TRACK.indexOf(me.align) - 3, leans = lean > 0 ? 'axis' : lean < 0 ? 'allies' : null;
    const against = new Set<string>();
    for (const key of GOAL_KEYS) {
      const goal = goalOf(s, me.id, key);
      if (!goal || goalState(s, key) !== 'open' || goalBarred(s, me.id, goal)) continue;
      for (const c of goalChecks(s, me.id, goal)) {
        if (c.done) continue;
        const id = (c.kind === 'hold' || c.kind === 'own') && c.place !== undefined ? s.regions[c.place].ctrl : c.kind === 'beaten' ? c.who ?? '' : '';
        const N = s.nations[id];
        if (!N || !N.alive || id === me.id || allied(s, me.id, id) || near.includes(id) || (leans !== null && bloc(N) === leans)) continue;
        against.add(id);
      }
    }
    const far = [...against].sort((a, b) => fieldArmy(s, b) - fieldArmy(s, a)).slice(0, 3);
    const farLine = far.length ? ` Your objectives lie beyond them, against ${listOf(far.map((id) => `${theName(s, id)} (${count(fieldArmy(s, id), 'division', 'divisions')})`))}.` : '';
    cards.push({
      region: at, zoom: 0.4, turn: 14, title: 'AT PEACE',
      text: `Nobody is at war with you.${big ? ` ${cap1(theName(s, big))} is the strongest power on your borders, with ${count(fieldArmy(s, big), 'division', 'divisions')}${near.length > 1 ? `; ${listOf(near.slice(1, 4).map((id) => theName(s, id)))} ${near.length === 2 ? 'is' : 'are'} your other neighbour${near.length === 2 ? '' : 's'}` : ''}.` : ''}${farLine} The war will come to your borders or it will not: how you stand toward it is yours to decide.`,
    });
  }
  // His friends.
  const friends = Object.values(s.nations).filter((n) => n.alive && n.id !== me.id && allied(s, n.id, me.id)).sort((a, b) => fieldArmy(s, b.id) - fieldArmy(s, a.id));
  if (friends.length) {
    const first = friends[0];
    cards.push({
      region: first.capital >= 0 ? first.capital : cap, zoom: 0.5, turn: 10, title: 'YOUR ALLIES',
      text: `${cap1(listOf(friends.slice(0, 4).map((n) => theName(s, n.id))))} ${friends.length === 1 ? 'stands' : 'stand'} with you${friends.length > 4 ? `, and ${friends.length - 4} more` : ''}${friends.length === 1 ? `, with ${count(fieldArmy(s, first.id), 'division', 'divisions')}.` : `. ${cap1(theName(s, first.id))} is the strongest of them, with ${count(fieldArmy(s, first.id), 'division', 'divisions')}.`}`, // (one ally: no "strongest of them", the playtest's finding 12)
    });
  } else if (foes.length) {
    cards.push({ region: cap, zoom: 0.62, turn: 0, title: 'YOU STAND ALONE', text: 'No country fights beside you. DIPLOMACY shows where every neutral stands, and which of them might be won over.' });
  }
  // What he is short of.
  const st = storesOf(s);
  if (st) {
    const line = (word: string, b: { months: number; net: number; short: boolean }): string => (b.short ? `${word} is already short: the army and the factories are going without.`
      : b.net < 0 && b.months >= 0 && b.months <= 18 ? `${word} will last ${count(b.months, 'month', 'months')} at this rate.` : '');
    const said = [line('Oil', st.oil), line('Supply', st.sup)].filter(Boolean);
    if (said.length) {
      const oilAt = s.regions.find((r) => r.oil && r.ctrl === me.id)?.id ?? cap;
      cards.push({ region: st.oil.short || (st.oil.net < 0 && st.oil.months >= 0 && st.oil.months <= 18) ? oilAt : cap, zoom: 0.45, turn: -8, title: 'WHAT YOU ARE SHORT OF', text: `${said.join(' ')} The bars under the treasury show both, and what feeds them.` });
    }
  }
  // His first objective.
  for (const key of GOAL_KEYS) {
    const goal = goalOf(s, me.id, key);
    if (!goal || goalState(s, key) !== 'open' || goalBarred(s, me.id, goal)) continue;
    const checks = goalChecks(s, me.id, goal);
    const next = checks.find((c) => !c.done && (c.kind === 'hold' || c.kind === 'own') && c.place !== undefined);
    const r = next ? s.regions[next.place!] : null;
    // (Release 2: a goal of the smaller countries may ask for no ground at all. Then the first thing still open is named,
    // with the screen that deals with it, and the other goals are counted: they are on the same page.)
    const first = r ? null : (['league', 'trade', 'pact', 'div'] as GoalCheck['kind'][]).map((kind) => checks.find((c) => !c.done && c.kind === kind)).find(Boolean) ?? null;
    // (24 December 2026, from a war as America: "Begin with Paris, which France holds" read as an order to take Paris
    // from a friend. Where the holder is no enemy the card says so, and what makes the place count. Words only.)
    const beginAt = (r: Region, kind: GoalCheck['kind']): string => {
      const them = theName(s, r.ctrl);
      return atWar(s, me.id, r.ctrl) || !s.nations[r.ctrl]?.alive ? ` Begin with ${r.name}, which ${them} holds.`
        : kind === 'hold' ? ` It begins at ${r.name}: ${them} holds it and is no enemy of yours. It counts for you the day ${them} is your ally, and should an enemy take it, it is yours to win back.`
        : allied(s, me.id, r.ctrl) ? ` It begins at ${r.name}: your ally ${them} keeps it, and it must be under your own flag.`
        : ` It begins at ${r.name}: ${them} holds it, and you are at peace with ${them}. That war is yours to start, in DIPLOMACY.`;
    };
    const beginWith = (c: GoalCheck): string => (c.kind === 'league' ? `Begin with ${theName(s, c.who ?? '')}: found ${LEAGUE.name} together in DIPLOMACY, under YOUR COUNTRY'S PATH.`
      : c.kind === 'trade' ? 'Begin with a buyer: the bids come on the trade card at your capital.'
      : c.kind === 'pact' ? 'Begin by choosing your friends: DIPLOMACY, under YOUR COUNTRY\'S PATH.'
      : `Begin with the army: you have ${Math.floor(c.have ?? 0)} of the ${c.need} divisions, and ${orderDoor()} raises more.`);
    const others = GOAL_KEYS.filter((k) => k !== key && goalState(s, k) === 'open' && !!goalOf(s, me.id, k)).length;
    cards.push({
      region: r ? r.id : cap, zoom: 0.4, turn: 6, title: `YOUR OBJECTIVE  \u00B7  ${goal.title.toUpperCase()}`,
      text: `${goal.text}${r ? beginAt(r, next!.kind) : first ? ` ${beginWith(first)}` : ''} The O key shows how it stands at any time${first && others ? `, with your ${others === 1 ? 'other goal' : `${inWords(others)} other goals`}` : ''}.`,
    });
    break;
  }
  return { ok: true, date: turnToDate(s.turn).label, nation: me.name, cards: cards.filter((c) => c.region >= 0).slice(0, 7) };
}

/** The town plan of one province: its plots, what stands on them, and every line of building that could go up. */
function townPage(s: Game, region: number): Page | null {
  const t = townBuildings(s, region);
  const r = s.regions[region];
  if (!t || !r) return null;
  const up = humanUp(s) && !onEve(s);
  const date = (turn: number): string => turnToDate(turn).label;
  const n = t.plots.length;
  const me = t.mine ? s.human : null;
  const net = netOnce(s, me ?? '');
  const plots: PageRow[] = t.plots.map((p, i) => p.line
    ? {
      nat: '', title: `Plot ${i + 1}  \u00B7  ${p.name}: ${p.level > 0 ? p.label : 'being built'}${p.level > 0 ? `  (level ${p.level} of 3)` : ''}`,
      lines: [p.does, p.building ? `${p.level > 0 ? 'The next level is going up' : 'Going up'}: due ${date(p.due)}.` : ''].filter(Boolean), buttons: [],
    }
    : { nat: '', title: `Plot ${i + 1}  \u00B7  Free`, lines: [t.mine ? 'Choose a building for it below.' : 'Nothing built.'], buttons: [] });
  const offers: PageRow[] = t.offers.map((o) => {
    const p = t.plots.find((x) => x.line === o.line);
    const going = !!p?.building, top = o.has >= 3 && !going;
    const lines = top ? [`Complete: ${o.hasLabel}.`, o.blurb]
      : going ? [`${o.label} is going up: due ${date(p!.due)}.`, o.blurb]
        : [`${o.has ? 'Next' : 'First'}: ${o.label}  \u00B7  ${moneyWords(o.cost)}  \u00B7  ${monthsWords(o.months)}`, o.effect, o.blurb];
    // (Release 2, townqueue.ts) Where BUILD cannot be pressed now for the builders or the money, the next level can be queued.
    const queueWhy = me && townQueueOn(s) ? whyNotQueue(s, me, region, o.line) : 'off';
    const qLine = civicLine(o.line), qLevel = queueWhy === null ? nextQueued(s, me!, region, o.line) : 0;
    const queued = queueWhy === null && qLine ? `${qLine.levels[qLevel - 1] ?? o.label} (${moneyWords(qLine.cost[qLevel - 1] ?? o.cost)} at today's price)` : '';
    return {
      nat: '', title: `${o.name}${o.has ? `  \u00B7  ${o.hasLabel}` : ''}`, lines,
      buttons: [
        // (Brian, 8 December 2026, as Sweden: "i didnt see any options to further build new buildings in stockholm": in
        // his first month every BUILD here was shut with "The treasury cannot cover it." The tip says how far short and
        // how many months of saving, as the arsenal's does.)
        ...(top || going ? [] : [{ label: o.has ? 'RAISE' : 'BUILD', act: `civic:${region}:${o.line}`, ok: up && o.why === null, tip: !up ? 'It is not your month.' : o.poor && me ? shortWords(o.cost, s.nations[me].pp, net) : o.why ?? `${o.label}: ${o.effect}` }]),
        ...(queueWhy === null ? [{ label: 'QUEUE', act: `queue:${region}:${o.line}`, ok: up, tip: !up ? 'It is not your month.' : `${queued}, queued here: ordered for you at the opening of a month once the builders are free and the treasury can pay, at that day's price.` }] : []),
      ],
    };
  });
  const queue = me && townQueueOn(s) ? queuedAt(s, me, region) : [];
  const head = queue.length ? queueHeads(s, me!).find((x) => x.q.region === region) : undefined;
  const queueRows: PageRow[] = queue.map((q, k) => ({
    nat: '', title: `${k + 1}.  ${civicLine(q.line)?.levels[q.level - 1] ?? q.line}`,
    lines: [k > 0 ? 'After the one above.' : !head ? '' : head.after ? `Goes up after the ${head.after}.` : head.short > 0 ? `Waits for ${head.short.toLocaleString('en-US')} more.` : 'Goes up at the opening of your next month.'].filter(Boolean),
    buttons: [{ label: 'TAKE IT OFF', act: `unqueue:${region}:${k}`, ok: up, tip: up ? 'Comes off the queue. Nothing has been paid for it.' : 'It is not your month.' }],
  }));
  const sections: Page['sections'] = [{ heading: 'THE PLOTS', text: `${r.name}${r.owner === r.ctrl ? '' : ', conquered ground'}.`, rows: plots }];
  if (queueRows.length) sections.push({ heading: 'QUEUED HERE', text: 'Ordered for you in this order, at the opening of your month, at that day\'s price.', rows: queueRows });
  if (t.mine) sections.push({ heading: 'WHAT CAN BE BUILT HERE', text: 'One building goes up at a time in a town.', rows: offers });
  return {
    id: `town:${region}`, title: `THE TOWN PLAN  \u00B7  ${t.town.toUpperCase()}`,
    headline: `${t.size === 'capital' ? 'The capital' : `A ${t.size}`}: ${n} building plot${n === 1 ? '' : 's'}, ${t.free ? `${t.free} free` : 'all taken'}`,
    note: 'A town is a high street with a few empty lots: a village has one, a town two, a city three and the capital four. Each lot takes one kind of building, and each building can be raised two more levels. A lot once built on stays that kind.',
    top: [
      { label: 'SHOW ON THE MAP', act: `goto:region:${region}`, ok: true, tip: 'Looks at the place on the map.' },
      // (Release 2, THE HOME FRONT) The way back to the board, where the game shows it.
      ...(homeFrontOn() ? [{ label: 'THE HOME FRONT', act: 'open:home', ok: true, tip: 'Every town of yours on one board, with raising forces and everything on order.' }] : []),
      { label: 'TOWNS TO BUILD UP', act: 'open:towns', ok: true, tip: 'The best place for each kind of building now.' },
      { label: 'TRADE AGREEMENTS', act: 'open:trade', ok: !!tradeLedger(s), tip: 'What the commerce of your towns is traded for.' },
    ],
    sections,
  };
}

/** The buildings worth ordering next: for each kind, the richest of the player's places that can take it now. */
/** (Damaged cities) The player's damaged towns, the ones whose damage costs most first, and REPAIR ALL. */
function repairsPage(s: Game): Page | null {
  const me = s.human ? s.nations[s.human] : null;
  let plan: RepairAllLike | null = null;
  try { plan = repairCalls.plan?.(s) ?? null; } catch { plan = null; }
  if (!me || !plan) return null;
  const up = humanUp(s) && !onEve(s);
  const lost = plan.towns.reduce((t, x) => t + x.lost, 0);
  const rows: PageRow[] = plan.towns.map((t) => ({
    nat: '', title: `${t.town}  \u00B7  ${t.pct < 1 ? 'UNDER 1' : t.pct}% ${inRuins(t) ? 'IN RUINS' : 'DAMAGED'}${t.hit ? '  \u00B7  HIT THIS MONTH' : ''}`,
    // (The same playtest: "Pays for itself in 3197.1 months" for a town losing 0 a month.) Damage that costs nothing
    // shown is said so, with no month count.
    lines: [shown(t.lost) > 0
      ? `It pays ${moneyWords(t.lost)} a month less.  \u00B7  Repair ${moneyWords(t.cost)}, done at once.  \u00B7  Pays for itself in ${monthsWords(t.months)}.`
      : `The damage costs you nothing a month yet.  \u00B7  Repair ${moneyWords(t.cost)}, done at once.`, ...(t.why && !t.poor ? [t.why] : [])],
    buttons: [
      { label: `REPAIR \u00B7 ${moneyWords(t.cost)}`, act: `repair:${t.region}`, ok: up && t.why === null, tip: !up ? 'It is not your month.' : t.why ?? 'The town pays in full again from this month.' },
      { label: 'GO THERE', act: `goto:region:${t.region}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  }));
  return {
    id: 'repairs', title: 'DAMAGED TOWNS',
    headline: plan.towns.length ? `${plan.towns.length} town${plan.towns.length === 1 ? '' : 's'} ${plan.towns.some(inRuins) ? 'in ruins' : 'damaged'}, costing ${moneyWords(lost)} a month` : 'Every one of your towns stands whole',
    note: 'Bombs, shells and the fighting leave a town partly in ruins, and it pays that much less until it is repaired: its factories, land, harbour and buildings. A repair costs a few months of what the damage costs, is paid and done at once, and can be taken back in the month it was ordered.',
    top: [{ label: `REPAIR ALL YOU CAN AFFORD \u00B7 ${moneyWords(plan.cost)}`, act: 'repair:all', ok: up && plan.pick.length > 0, tip: plan.pick.length ? `Repairs ${plan.pick.length} town${plan.pick.length === 1 ? '' : 's'}, the ones whose damage costs you most first: ${moneyWords(plan.gain)} a month more.${plan.short ? ` ${plan.short} more must wait for money.` : ''}` : 'The treasury cannot cover a repair now.' }],
    sections: [{ heading: 'THE TOWNS, THE ONES THAT COST YOU MOST FIRST', text: rows.length ? '' : 'Nothing to repair.', rows }],
  };
}

const PACE_WORD: Record<AtomPace, string> = { steady: 'STEADY', full: 'FULL', crash: 'CRASH' };

/**
 * (Release 2, atom.ts; Brian 25 November 2026) The atomic project: the three rows of research, the plants (where they
 * stand, the pace they draw at, how far they have come), the bombs in hand, a strike to arm, and what the player knows
 * of other countries' projects. Plain words, no count, no spectacle (ruling 230, 4e).
 */
function atomPage(s: Game): Page | null {
  const nat = s.human;
  const me = nat ? s.nations[nat] : null;
  if (!nat || !me?.alive) return null;
  const v: AtomView | null = atomView(s, nat);
  if (!v) return null;
  const up = humanUp(s) && !onEve(s);
  const notUp = 'It is not your month.';
  const where = (r: number | null): string => (r === null ? 'nowhere yet' : townName(s.regions[r]));
  const pct = (x: number): string => `${Math.round(x * 100)}%`;
  const sections: Page['sections'] = [];
  const top: PageButton[] = [];
  // The research.
  const rowWord = (r: AtomView['rows'][number]): string => (r.done ? 'done' : r.work ? 'a team is at work on it' : 'not begun');
  const NAMES = ['Atomic physics', 'Chain reaction', 'Atomic weapon design'];
  sections.push({
    heading: 'THE RESEARCH',
    text: 'Three steps of the Industry branch, ordered from RESEARCH like any other. Chain reaction lets the plants be started; Atomic weapon design is needed before the first bomb.',
    rows: v.rows.map((r, i) => ({ nat: '', title: NAMES[i].toUpperCase(), lines: [`${NAMES[i]}: ${rowWord(r)}.`], buttons: [], meter: r.done ? 1 : 0 })),
  });
  // The plants.
  const paceButtons = (): PageButton[] => ATOM_PACES.map((p) => ({
    label: `${PACE_WORD[p]} \u00B7 ${pct(ATOM_DATA.plants.pace[p])}`, act: `atom:pace:${p}`, ok: up && p !== v.pace,
    tip: !up ? notUp : p === v.pace ? 'The plants draw at this pace already.' : `The plants take ${pct(ATOM_DATA.plants.pace[p])} of your earnings every month.`,
  }));
  if (v.plants === null) {
    const rows: PageRow[] = v.sites.map((x) => ({
      nat, title: `${townName(s.regions[x.region]).toUpperCase()}${x.region === v.site ? '  \u00B7  CHOSEN' : ''}`,
      lines: [`${s.regions[x.region].fac} factor${s.regions[x.region].fac === 1 ? 'y' : 'ies'}.  \u00B7  ${x.hops >= 99 ? 'No enemy ground anywhere near.' : `${x.hops} province${x.hops === 1 ? '' : 's'} from the nearest enemy ground.`}`],
      buttons: [{ label: x.region === v.site ? 'CHOSEN' : 'BUILD THEM HERE', act: `atom:site:${x.region}`, ok: up && x.region !== v.site, tip: !up ? notUp : 'The plants will stand here. Bombing and sabotage here set them back, and if the province is lost, so are they.' }],
    }));
    sections.push({
      heading: 'WHERE THE PLANTS WILL STAND',
      text: `The plants are not research: they take a share of your earnings every month, for years, towards one great bill. A large industry finishes them in about two years; a small one never does. ${v.months === null ? "At today's earnings yours would never be finished." : `At ${PACE_WORD[v.pace].toLowerCase()} pace and today's earnings, they ${atomFinishWords(v.months)}.`}`,
      rows,
    });
    top.push({ label: 'START THE ATOMIC PLANTS', act: 'atom:begin', ok: up && v.canPlants === null, tip: !up ? notUp : v.canPlants ?? `Work starts ${where(v.site) === 'nowhere yet' ? '' : `at ${where(v.site)} `}at ${PACE_WORD[v.pace].toLowerCase()} pace.` });
    top.push(...paceButtons());
  } else if (!v.done) {
    sections.push({
      heading: 'THE ATOMIC PLANTS',
      text: `${v.paused ? 'Stopped by your order: they draw nothing, and their work stands.' : v.idle ? 'They stand idle: the treasury is in debt. They start again once it is out of debt.' : v.drawn ? `This month they take ${moneyWords(v.draw)} of your earnings.` : `From next month they take ${moneyWords(v.draw)} of your earnings.`} ${v.months === null ? "At today's earnings they would never be finished." : v.months > 60 ? "At this pace and today's earnings they need more than five years more." : `At this pace and today's earnings they need about ${v.months <= 1 ? 'a month' : `${v.months} months`} more.`} Bombing the town and sabotage there set them back; if the province is lost, so are they.`,
      rows: [{ nat, title: `AT ${where(v.site).toUpperCase()}  \u00B7  ${pct(v.plants / v.bill)} DONE`, lines: [`Pace: ${PACE_WORD[v.pace].toLowerCase()}.`], buttons: [], meter: Math.min(1, v.plants / v.bill) }],
    });
    top.push(...paceButtons());
    top.push({ label: v.paused ? 'START THEM AGAIN' : 'STOP THE PLANTS', act: v.paused ? 'atom:resume' : 'atom:pause', ok: up, tip: !up ? notUp : v.paused ? 'They draw their share again from this month.' : 'They draw nothing until you let them, and keep the work done.' });
  } else {
    sections.push({
      heading: 'THE BOMBS',
      text: v.bombs ? `${v.bombs === 1 ? 'One atomic bomb is' : `${v.bombs} atomic bombs are`} in hand.` : 'No atomic bomb is in hand.',
      rows: [{ nat, title: v.making ? 'THE PLANTS MAKE MORE' : 'THE PLANTS MAKE NO MORE', lines: [v.making ? `One more every ${inWords(ATOM_DATA.plants.every)} months, for a tenth of your earnings, ${inWords(ATOM_DATA.plants.most)} in hand at most.` : 'They draw nothing.'], buttons: [{ label: v.making ? 'MAKE NO MORE' : 'MAKE MORE', act: `atom:making:${v.making ? 'off' : 'on'}`, ok: up, tip: !up ? notUp : v.making ? 'The plants stop making bombs.' : 'The plants make more bombs again.' }], meter: v.making ? Math.min(1, v.next / ATOM_DATA.plants.every) : 0 }],
    });
  }
  // A strike.
  if (v.bombs > 0) {
    const rows: PageRow[] = v.targets.map((t) => ({
      nat: s.regions[t.region].ctrl, title: `${townName(s.regions[t.region]).toUpperCase()}${v.armed === t.region ? '  \u00B7  SET ASIDE' : ''}`,
      lines: t.why ? [t.why] : ['A bomber group of yours can reach it this month.'],
      buttons: v.armed === t.region
        ? [{ label: 'PLAN THE RAID', act: `atom:arm:${t.region}`, ok: up, tip: 'Opens the raid card for this city.' }, { label: 'CANCEL THE STRIKE', act: 'atom:disarm', ok: up, tip: 'The bomb stays in hand.' }]
        : [{ label: 'CARRY THE BOMB HERE', act: `atom:arm:${t.region}`, ok: up && t.why === null, tip: !up ? notUp : t.why ?? 'Your next bombing raid on this city this month carries the bomb. The raid card opens.' }],
    }));
    sections.push({
      heading: 'A STRIKE',
      text: 'A bomb is carried by an ordinary raid of four-engined bombers on an enemy city, flown like any raid: if the bomber that carries it is shot down, the bomb is lost with it. One strike a month. Never a capital: there must be a government left to give in.',
      rows,
    });
  }
  // What strikes have cost the player, and what he knows of others.
  if (v.worn > 0) sections.push({ heading: 'YOUR OWN CITIES', text: `Atomic strikes on your cities have taken ${pct(v.worn)} of your people's will to fight. It does not come back.`, rows: [] });
  sections.push({
    heading: 'OTHER COUNTRIES\' PROJECTS',
    text: v.known.length ? 'What your agents, your allies and the news have told you.' : 'You know of no other country\'s atomic project. Your agents may find one: in the province its plants stand in, or reading the books in its capital.',
    rows: v.known.map((k) => ({
      nat: k.nat, title: (s.nations[k.nat]?.name ?? k.nat).toUpperCase(),
      lines: k.done ? ['Its plants are finished.', ...(k.used ? ['It has used an atomic bomb.'] : [])] : [k.plants === null ? 'Its plants are lost.' : `Its plants are about ${pct(k.plants / v.bill)} done.`],
      buttons: [], ...(k.plants !== null && !k.done ? { meter: Math.min(1, k.plants / v.bill) } : {}),
    })),
  });
  const headline = v.armed !== null ? `A bomb is set aside for ${where(v.armed)}`
    : v.bombs ? (v.bombs === 1 ? 'An atomic bomb is ready' : `${v.bombs} atomic bombs are ready`)
    : v.done ? 'The plants are finished'
    : v.plants !== null ? `The plants are ${pct(v.plants / v.bill)} done`
    : v.rows[1].done ? 'The plants can be started'
    : 'The research comes first';
  return {
    id: 'atom', title: 'THE ATOMIC PROJECT', headline,
    note: 'A long gamble: years of research and a great share of your industry, taken from tanks and aircraft, for a weapon that can break the will of an enemy already beaten. Every country plays by the same rules.',
    top, sections,
  };
}

/**
 * (Release 2; Brian, 8 December 2026 23:03Z, "do all 3") ARMS AND THE BORDER: a smaller country's purchases from a
 * great power's old stocks (surplus.ts) and the watch on its frontier (watch.ts). Null where neither applies.
 */
function abroadPage(s: Game): Page | null {
  const nat = s.human;
  const me = nat ? s.nations[nat] : null;
  if (!nat || !me?.alive) return null;
  const buys = surplusBuyer(s, nat);
  const watchable = watchOn(s) && whyNoWatch(s, nat) === null;
  if (!buys && !watchable) return null;
  const up = humanUp(s) && !onEve(s);
  const notUp = 'It is not your month.';
  const sections: Page['sections'] = [];
  const top: PageButton[] = [];
  if (buys) {
    const offers = surplusOffers(s, nat);
    const sellers = [...new Set(offers.map((o) => o.seller))];
    const rows: PageRow[] = sellers.map((seller) => ({
      nat: seller, title: `FROM ${theName(s, seller).toUpperCase()}${/S$/i.test(theName(s, seller)) ? "'" : "'S"} OLD STOCKS`,
      lines: offers.filter((o) => o.seller === seller).map((o) => `${o.kind === 'ftr' ? `${surplusCount()} older fighters` : 'A corps of older tanks'}: ${moneyWords(o.cost)}, arriving in ${o.months} months.`),
      buttons: offers.filter((o) => o.seller === seller).map((o) => ({
        label: o.kind === 'ftr' ? 'BUY FIGHTERS' : 'BUY TANKS', act: `surplus:buy:${seller}:${o.kind}`, ok: up && o.why === null,
        tip: !up ? notUp : o.why ?? `${o.kind === 'ftr' ? `${surplusCount()} fighters` : 'A tank corps, crewed by your own men'} from ${theName(s, seller)}, for ${moneyWords(o.cost)}. If ${theName(s, seller)} goes to war before they arrive, it keeps them and the money comes back.`,
      })),
    }));
    for (const o of surplusOrders(s, nat)) rows.push({ nat: o.seller, title: o.name.toUpperCase(), lines: [`On the way from ${theName(s, o.seller)}: arrives in ${o.arrives}.`], buttons: [] });
    sections.push({
      heading: 'ARMS FROM ABROAD',
      text: sellers.length
        ? `A great power at war with nobody sells from its old stocks: the fighters it is retiring, or older tanks, at ${Math.round(SURPLUS.price * 100)}% of what the same would cost you new. They arrive ${SURPLUS.months.ftr} months (fighters) or ${SURPLUS.months.arm} months (tanks) later, ${Math.round(SURPLUS.worn * 100)}% of them fit to fight. Tanks need no technology of yours. One order of each kind at a time.`
        : 'No great power sells from its old stocks now: every one is at war, or stands with your enemies.',
      rows,
    });
  }
  if (watchable) {
    const kept = keepsWatch(s, nat);
    const cost = watchCost(s, nat);
    sections.push({
      heading: 'THE BORDER WATCH',
      text: `Men on every road in, for ${Math.round(WATCH.share * 100)}% of your income a month (${moneyWords(cost)} now). While the watch is kept nobody catches you by surprise when war comes, and a great power needs ${WATCH.odds === 2 ? 'twice' : `${WATCH.odds} times`} the odds before it presses a claim on your ground. Claims on a neutral's ground are pressed only at the Loose and Anything goes settings of the history dial. It stands down by itself if you go to war or the treasury falls into debt.`,
      rows: [{ nat, title: kept ? 'THE WATCH IS KEPT' : 'NO WATCH IS KEPT', lines: [kept ? `It costs ${moneyWords(cost)} this month.` : 'Your frontier is guarded only by the troops that stand on it.'], buttons: [] }],
    });
    top.push(kept
      ? { label: 'STAND THE WATCH DOWN', act: 'watch:off', ok: up, tip: !up ? notUp : 'Save the money: the frontier is left to the troops that stand on it.' }
      : { label: 'KEEP A WATCH', act: 'watch:on', ok: up, tip: !up ? notUp : `Costs ${moneyWords(cost)} a month at today's income.` });
  }
  return {
    id: 'abroad', title: 'ARMS AND THE BORDER',
    headline: buys && watchable ? 'Old arms from abroad, a watch at home' : buys ? 'Old arms from the great powers' : 'A watch on your frontier',
    note: 'Every country plays by the same rules.',
    top, sections,
  };
}

/**
 * (Release 2, columns.ts and logistics.ts) The supply columns: what last month's columns brought the corps beyond the
 * railhead and what caught them, the front the lorries go to first, and the forward dumps.
 */
function lorriesPage(s: Game): Page | null {
  const nat = s.human;
  const me = nat ? s.nations[nat] : null;
  if (!nat || !me?.alive || !columnsAreOn(s)) return null;
  const up = humanUp(s) && !onEve(s);
  const name = (p: number): string => s.regions[p]?.name ?? '?';
  const plural = (n: number, one: string, many = `${one}s`): string => `${Math.round(n).toLocaleString('en-US')} ${n === 1 ? one : many}`;
  const runs = s.columns?.[nat] ?? [];
  const feed = runs.filter((r) => !r.fill);
  const divs = feed.reduce((t, r) => t + r.divs, 0);
  const got = divs ? Math.round((feed.reduce((t, r) => t + r.share * r.divs, 0) / divs) * 100) : 100;
  const shift = lorryShiftOn(s), horses = wagonsAreOn(s), dumps = dumpsAreOn(s);
  const sections: Page['sections'] = [];
  const top: PageButton[] = [];
  // The lorries: how many the nation has, and where they go first.
  if (lorryPoolOn(s)) {
    const pool = lorryPool(s, nat), need = feed.reduce((t, r) => t + (r.need ?? r.lorries), 0);
    const carried = feed.reduce((t, r) => t + r.lorries, 0), wagons = feed.reduce((t, r) => t + (r.horse ?? 0), 0), left = feed.reduce((t, r) => t + (r.short ?? 0), 0);
    const fuel = Math.round(fuelMet(s, nat) * 100);
    const lines = [
      `Your industry keeps ${plural(pool, 'lorry', 'lorries')} on the roads this month${fuel < 100 ? `: only ${fuel}% of the fuel they need comes in, and the rest stand idle` : ''}.`,
      need ? `Last month your columns needed ${plural(need, 'load')}: lorries carried ${Math.round(carried).toLocaleString('en-US')}${wagons ? `, horse-drawn wagons ${Math.round(wagons).toLocaleString('en-US')}` : ''}${left ? `, and ${Math.round(left).toLocaleString('en-US')} were left at the railhead for want of lorries` : ''}.` : 'Last month no column of yours had to leave the railhead.',
    ];
    const rows: PageRow[] = [];
    if (shift) {
      const first = firstFront(s, nat);
      const fronts = new Map<string, number>();
      for (const r of feed) for (const foe of frontsAt(s, nat, r.path[r.path.length - 1])) fronts.set(foe, (fronts.get(foe) ?? 0) + r.divs);
      if (first && !fronts.has(first)) fronts.set(first, 0);
      for (const [foe, d] of [...fronts].sort((a, b) => b[1] - a[1] || a[0].localeCompare(b[0]))) {
        rows.push({
          nat: foe, title: `THE ${(s.nations[foe]?.name ?? foe).toUpperCase()} FRONT${foe === first ? '  \u00B7  FIRST' : ''}`,
          lines: [d ? `${plural(d, 'division')} of yours stand beyond the railhead facing them.` : 'None of your corps stands beyond the railhead facing them now.'],
          buttons: [{ label: foe === first ? 'FIRST NOW' : 'SEND THE LORRIES HERE FIRST', act: `lorries:first:${foe}`, ok: up && foe !== first, tip: !up ? 'It is not your month.' : foe === first ? 'Your lorries go to this front first already.' : 'From next month the columns facing them get their lorries first, the biggest concentrations first; the other fronts share what is left.' }],
        });
      }
      if (!rows.length) lines.push('None of your corps beyond the railhead faces an enemy now: the lorries go where they are needed.');
      top.push({ label: 'SHARE THE LORRIES EVENLY', act: 'lorries:even', ok: up && first !== null, tip: !up ? 'It is not your month.' : first ? 'Every front gets the same share of what it needs.' : 'Your lorries are shared out evenly already.' });
    }
    sections.push({ heading: shift ? 'YOUR LORRIES, AND THE FRONT THEY GO TO FIRST' : 'YOUR LORRIES', text: lines.join(' '), rows });
  }
  // Last month's columns, the biggest first.
  const sorted = [...feed].sort((a, b) => b.divs - a.divs || a.path[a.path.length - 1] - b.path[b.path.length - 1]).slice(0, 12);
  sections.push({
    heading: "LAST MONTH'S COLUMNS, THE BIGGEST FIRST",
    text: feed.length ? '' : 'No corps of yours stood beyond the railhead: the trains brought everything.',
    rows: sorted.map((r) => {
      const to = r.path[r.path.length - 1];
      const air = r.hits.filter((h) => h[1] === 'air').reduce((t, h) => t + h[2], 0), bands = r.hits.filter((h) => h[1] === 'partisans').reduce((t, h) => t + h[2], 0);
      const by = [air ? `${Math.round(air)} by aircraft` : '', bands ? `${Math.round(bands)} by partisans` : ''].filter(Boolean).join(', ');
      return {
        nat: '', title: `${name(to).toUpperCase()}  \u00B7  ${plural(r.divs, 'DIVISION', 'DIVISIONS')}  \u00B7  ${Math.round(r.share * 100)}% GOT THROUGH${r.first ? '  \u00B7  FIRST' : ''}`,
        meter: r.share,
        lines: [
          `${plural(r.path.length - 1, 'province')} of road from ${r.dump !== undefined ? `the forward dump at ${name(r.dump)}` : `the railhead at ${name(r.path[0])}`}.  \u00B7  ${plural(r.lorries, 'lorry', 'lorries')}${r.horse ? `, ${plural(r.horse, 'wagon')}` : ''}${r.short ? `; ${plural(r.short, 'load')} left behind for want of lorries` : ''}.`,
          r.lost || r.worn ? `${r.lost ? `${Math.round(r.lost)} lost on the road${by ? ` (${by})` : ''}` : 'None lost'}${r.worn ? `; ${Math.round(r.worn)} held up by the ground or the wagons' pace` : ''}.` : 'Nothing caught it on the road.',
        ],
        buttons: [{ label: 'GO THERE', act: `goto:region:${to}`, ok: true, tip: 'Looks at the place on the map.' }],
      };
    }),
  });
  // Forward dumps: those of the nation's, and the best places for another.
  if (dumps) {
    const mine = dumpsOf(s, nat);
    const rows: PageRow[] = mine.map((d) => ({
      nat: '', title: `DUMP AT ${name(d.region).toUpperCase()}  \u00B7  ${d.fill > 0 ? 'BEING BROUGHT UP' : `${Math.round(d.stock)} DIVISION-MONTHS`}`,
      lines: [d.fill > 0 ? (d.turn === s.turn ? 'Ordered this month: a column brings it up from the railhead next month.' : 'A column is bringing it up from the railhead.') : 'Feeds your corps nearer to it than to the railhead, a division-month for each division a month. Enemy aircraft over it burn part of it; if its ground is lost it is burned.'],
      buttons: [
        ...(d.turn === s.turn && d.stock === 0 ? [{ label: 'TAKE IT BACK', act: `dump:cancel:${d.region}`, ok: up, tip: up ? 'The order is cancelled and the money paid back.' : 'It is not your month.', danger: true }] : []),
        { label: 'GO THERE', act: `goto:region:${d.region}`, ok: true, tip: 'Looks at the place on the map.' },
      ],
    }));
    const road = railheads(s, nat);
    for (const c of dumpPlaces(s, nat).slice(0, Math.max(0, 5 - rows.length))) {
      const why = whyNoDump(s, nat, c.region);
      rows.push({
        nat: '', title: `${name(c.region).toUpperCase()}  \u00B7  WOULD SAVE ${plural(c.saving, 'DIVISION-PROVINCE', 'DIVISION-PROVINCES')} OF ROAD`,
        lines: [`${road ? plural(road[c.region], 'province') : 'Some provinces'} beyond the railhead, on the road to your corps.`],
        buttons: [
          { label: `STOCK A DUMP \u00B7 ${moneyWords(dumpPrice())}`, act: `dump:${c.region}`, ok: up && why === null, tip: !up ? 'It is not your month.' : why ?? `A column brings ${LOGI.dumps.size} division-months of supply up from the railhead next month; from then on the corps nearer to it than to the railhead are fed from it.` },
          { label: 'GO THERE', act: `goto:region:${c.region}`, ok: true, tip: 'Looks at the place on the map.' },
        ],
      });
    }
    sections.push({ heading: 'FORWARD DUMPS', text: rows.length ? `You keep ${LOGI.dumps.most} at most.` : 'No place on your columns\' roads is far enough beyond the railhead for a dump to pay.', rows });
  }
  return {
    id: 'lorries', title: 'SUPPLY COLUMNS',
    headline: feed.length ? `${got}% of what your ${plural(divs, 'division')} beyond the railhead needed got through last month` : 'No corps of yours stands beyond the railhead',
    note: [
      'Beyond the railhead your armies live on what columns bring them up the roads. Enemy aircraft hunting over the roads and partisans in occupied country catch them; what does not get through means fewer drafts and worse rest at the front.',
      shift ? 'You have as many lorries as your industry and fuel allow: name the front they go to first.' : '',
      horses ? 'Horse-drawn wagons carry what the lorries cannot, slower: mud bogs lorries down, snow and the desert are hard on horses.' : '',
      dumps ? 'A forward dump beyond the railhead feeds the corps near it by a shorter road.' : '',
    ].filter(Boolean).join(' '),
    top,
    sections,
  };
}

function townsPage(s: Game): Page | null {
  const me = s.human ? s.nations[s.human] : null;
  if (!me || !townBuildings(s, me.capital)) return null;
  const up = humanUp(s) && !onEve(s);
  const net = netOnce(s, me.id);
  const tips = buildingTips(s, 8);
  const going = me.queue.filter((b) => (b as { what?: string }).what === 'civic');
  const rows: PageRow[] = tips.map((tip) => {
    const o = tip.offer;
    return {
      nat: '', title: `${o.name}: ${o.label}  \u00B7  ${tip.town}${tip.town === tip.province ? '' : `, ${tip.province}`}`,
      lines: [`${moneyWords(o.cost)}  \u00B7  ${monthsWords(o.months)}`, o.effect],
      buttons: [
        { label: o.has ? 'RAISE' : 'BUILD', act: `civic:${tip.region}:${o.line}`, ok: up && o.why === null, tip: !up ? 'It is not your month.' : o.poor && s.human ? shortWords(o.cost, s.nations[s.human].pp, net) : o.why ?? o.blurb },
        { label: 'TOWN PLAN', act: `open:town:${tip.region}`, ok: true, tip: 'Every plot of this town and everything that could be built there.' },
      ],
    };
  });
  const sections: Page['sections'] = [{ heading: 'THE BEST PLACE FOR EACH KIND OF BUILDING NOW', text: tips.length ? '' : 'Nothing more can be built in your towns this month.', rows }];
  if (going.length) {
    sections.push({
      heading: 'GOING UP', text: '',
      rows: going.map((b) => ({ nat: '', title: orderLine(s, b).name, lines: [`Due ${turnToDate(b.eta).label}.`], buttons: [{ label: 'TOWN PLAN', act: `open:town:${b.region}`, ok: true, tip: 'Every plot of this town.' }] })),
    });
  }
  return {
    id: 'towns', title: 'TOWNS TO BUILD UP', headline: `${tips.length} building${tips.length === 1 ? '' : 's'} worth ordering${going.length ? `, ${going.length} going up` : ''}`,
    note: 'Commerce pays into the treasury, farming fills the depots, learning quickens research, training and medicine look after the army, and administration brings in tax and political capital. Pick any province of yours on the map and press TOWN PLAN to see its plots.',
    top: [{ label: 'TRADE AGREEMENTS', act: 'open:trade', ok: !!tradeLedger(s), tip: 'What the commerce of your towns is traded for.' }],
    sections,
  };
}

// ---- The home front (release 2; Brian, 25 November 2026) -------------------------------------------------
// (Brian, 13:41Z: "lets make the campaign map and playing of that feel less choppy and hard to manage. I want the UI
// and user experience to feel seamless and easy to manage the cities, recruitment, ect".) The United States holds 186
// towns with 293 plots, each town was a screen of its own and a building four presses, and nothing showed all the
// towns or everything on order. THE HOME FRONT is one room for every town, raising forces and everything on order.
// It gives no order of its own (the design director, seamless-r2-1125.md): BUILD is the town plan's own act
// ('civic:<region>:<line>'), RAISE the arsenal's own order and TAKE IT BACK its own cancel, at the same prices and
// through the same checks, and the building named for a town is the one the staff would put up there next
// (civicAdvice, the working-out civicAI makes). ORDER AGAIN repeats the player's own orders of the last month he
// ordered in, at today's prices; what he ordered is kept here beside the month's report and never in the war.

/** True where the 3D game shows the home front board (-TheaterHomeFront sets it before the rules load): its door among the pages and its chip. The room itself answers either way. */
const homeFrontOn = (): boolean => !!(globalThis as { TC_HOME_FRONT?: unknown }).TC_HOME_FRONT;

/** A building that could be ordered in a town from the board: BUILD on its row, or one of the others behind its caret. */
interface HomeBuild { line: string; name: string; label: string; cost: number; months: number; effect: string; ok: boolean; why: string; act: string }
/** A plot of a town as a mark on its row: built (with its level), going up (with the months left), or free. */
interface HomePlot { s: 'built' | 'going' | 'free'; line: string; name: string; level: number; months: number }
interface HomeTown {
  region: number; town: string; province: string; size: string; own: boolean; pays: number;
  /** 'ready' the best building can be ordered now, 'short' only money is in the way, 'going' the builders are at work, 'done' nothing more can go up. */
  state: 'ready' | 'short' | 'going' | 'done';
  plots: HomePlot[]; best: HomeBuild | null; more: HomeBuild[];
  going: { id: number; name: string; due: string; months: number; cancel: boolean; act: string } | null;
  note: string;
  /**
   * (Release 2, a queue for a town: townqueue.ts; empty with that switch off) What is queued here in its order, each
   * with the press that takes it off; how the first stands ('Waits for 40 more.', 'Goes up after the market hall.');
   * and what could be queued next, the staff's pick first, each with the press that queues it.
   */
  queue: { line: string; label: string; act: string }[];
  wait: string;
  then: HomeBuild[];
}
interface HomeRaise { key: string; group: string; label: string; cost: number; months: number; where: string; note: string; ok: boolean; why: string; act: string }
interface HomeOrder { id: number; what: string; name: string; where: string; due: string; months: number; cost: number; cancel: boolean; act: string; share: number; region: number }
interface HomeAgain { ok: boolean; when: string; text: string; cost: number; left: string; why: string; act: string }
interface HomeBoard {
  nation: string; date: string; up: boolean; money: number; net: number;
  tiles: { k: string; label: string; figure: string; sub: string }[];
  counts: { ready: number; going: number; all: number; waits: number };
  towns: HomeTown[]; raise: HomeRaise[]; again: HomeAgain | null; orders: HomeOrder[];
  staff: {
    on: boolean; line: string; label: string; act: string; tip: string; cap: number; caps: { n: number; now: boolean; act: string }[];
    /** (Release 2, the desk split) The strip's heading, and recruitment and towns and trade, each with its own switch. */
    head: string; desks: { name: string; on: boolean; act: string; tip: string }[];
  } | null;
}

// What the player ordered from the arsenal by his own press, this month and the last month he ordered in (works are
// left out: a work belongs to the province it was ordered for). Kept here, never in the war or its save.
interface OwnOrder { id: number; key: string; region: number; label: string }
let ordersNow: { turn: number; list: OwnOrder[] } | null = null;
let ordersBefore: { turn: number; list: OwnOrder[] } | null = null;
function forgetOwnOrders(): void { ordersNow = null; ordersBefore = null; }
function noteOwnOrder(s: Game, b: Build, key: string, region: number, label: string): void {
  if (key.startsWith('work:')) return;
  if (!ordersNow || ordersNow.turn !== s.turn) {
    if (ordersNow && ordersNow.list.length) ordersBefore = ordersNow;
    ordersNow = { turn: s.turn, list: [] };
  }
  ordersNow.list.push({ id: b.id, key, region, label });
}
function forgetOwnOrder(id: number): void {
  if (ordersNow) ordersNow.list = ordersNow.list.filter((o) => o.id !== id);
}
/** The arsenal key a build on the queue was ordered by, for the forces ORDER AGAIN repeats; '' for anything else. */
const keyOfBuild = (b: Build): string => (b.what === 'corps' && b.kind && !b.elite && !(b as { airborne?: boolean }).airborne && !b.revive ? `corps:${b.kind}` : b.what === 'air' && b.item ? `air:${b.item}` : b.what === 'ship' && b.item ? `ship:${b.item}` : '');
/**
 * The orders ORDER AGAIN would repeat, and the month they were placed in: what the player ordered by his own press in
 * the last month he ordered in. After a load nothing is remembered, and the queue's own record of last month stands
 * in where every order on it is his own (he runs building himself); where the staff orders too, there is none until
 * he has ordered once (the design director, 25 November 2026: never the staff's orders).
 */
function ownOrdersBefore(s: Game): { turn: number; list: { key: string; region: number; label: string }[] } | null {
  const kept = ordersNow && ordersNow.turn < s.turn && ordersNow.list.length ? ordersNow : ordersBefore && ordersBefore.turn < s.turn && ordersBefore.list.length ? ordersBefore : null;
  if (kept) return kept;
  if (ordersNow || ordersBefore) return null;
  const me = s.human ? s.nations[s.human] : null;
  let staffed = true;
  try { staffed = !!pictureCommand(s)?.desks.some((d) => (d.id === 'build' || d.id === 'towns') && d.staff); } catch { staffed = true; }
  if (!me || staffed) return null;
  const offers = arsenalOffers(s, -1);
  const list = me.queue.filter((b) => b.ordered === s.turn - 1 && keyOfBuild(b)).map((b) => ({ key: keyOfBuild(b), region: -1, label: offers.find((o) => o.key === keyOfBuild(b))?.label ?? b.name }));
  return list.length ? { turn: s.turn - 1, list } : null;
}
/** "2 infantry corps and 1 fighter wing": orders counted by their kind, in the order first placed. */
function ordersInWords(labels: string[]): string {
  const counts = new Map<string, number>();
  for (const l of labels) counts.set(l, (counts.get(l) ?? 0) + 1);
  const many = (l: string): string => (/(corps|ships)$/i.test(l) ? l : `${l}s`);
  return listNames([...counts].map(([l, n]) => `${n} ${lowFirst(n === 1 ? l : many(l))}`));
}
/** What ORDER AGAIN would place now, in order, with what it must leave out and why: each order by today's offer and today's price, the treasury counted down as it goes. */
function againPlan(s: Game): { when: string; go: { key: string; region: number; label: string; cost: number }[]; out: { label: string; why: string }[] } | null {
  const me = s.human ? s.nations[s.human] : null;
  const before = me ? ownOrdersBefore(s) : null;
  if (!me || !before) return null;
  const book = new Map<number, ReturnType<typeof arsenalOffers>>();
  const offersAt = (region: number) => { if (!book.has(region)) book.set(region, arsenalOffers(s, region)); return book.get(region)!; };
  let pp = me.pp;
  const go: { key: string; region: number; label: string; cost: number }[] = [], out: { label: string; why: string }[] = [];
  for (const it of before.list) {
    const o = offersAt(it.region).find((x) => x.key === it.key);
    if (!o) { out.push({ label: it.label, why: 'no longer on offer' }); continue; }
    if (o.why && !o.poor) { out.push({ label: o.label, why: o.why.replace(/\.$/, '') }); continue; }
    if (o.cost > pp) { out.push({ label: o.label, why: `${Math.max(1, shown(o.cost) - inHand(pp)).toLocaleString('en-US')} short` }); continue; }
    pp -= o.cost;
    go.push({ key: it.key, region: it.region, label: o.label, cost: o.cost });
  }
  return { when: turnToDate(before.turn).label, go, out };
}

/** Everything the board shows, worked out once: the rules' own lists, in the player's money. */
/**
 * (Release 2; the campaign playtest of 22 December 2026, find E: for Greece the BUILD board's Infantry card read "4,565
 * short ... 20 months of saving away" for the arm's own three divisions, while one division, which a town's TROOPS tab
 * offers under 'Build your own corps', cost a third and was six months away. A test player who used only the board
 * never raised a man as Yugoslavia in 76 months.) The size the board offers a corps at, where the arm's own size is out
 * of reach: null where the card stands as the arsenal gives it, which is where 'Build your own corps' is off, where
 * something other than money or men holds the arm (a technology, no town with the factories), and where the arm's own
 * size can be ordered now or is no more than two months of saving away with the men in reserve. Otherwise the biggest
 * smaller size that can be ordered today; failing that, the biggest that six months of saving pays for; failing that,
 * one division. `fullIn` is the months of saving the arm's own size is away, and `fullMen` whether the reserve could fill it.
 */
/** The divisions in an arsenal offer's size ("3 divisions"), 0 where it names none. */
const specDivs = (size: string): number => { const m = /^(\d+) division/.exec(size); return m ? Number(m[1]) : 0; };
function boardSize(s: Game, nat: string, o: ReturnType<typeof arsenalOffers>[number], net: () => number): { divs: number; own: number; cost: number; months: number; ok: boolean; men: boolean; fullMen: boolean; fullIn: number } | null {
  if (!ownCorpsOn(s) || !o.key.startsWith('corps:') || !o.why || o.at < 0) return null;
  const kind = o.key.slice(6) as Kind;
  const own = specDivs(o.size);
  if (own <= SIZES.least || (!o.poor && !o.why.startsWith(NO_MEN))) return null;
  const n = s.nations[nat];
  const have = inHand(n.pp);
  const saving = (cost: number): number => { if (n.pp >= cost) return 0; const gain = shown(net()); return gain > 0 ? Math.max(1, Math.ceil((shown(cost) - have) / gain - 1e-9)) : Infinity; };
  const menFor = (d: number): boolean => menLeft(s, nat) >= d - 1e-9;
  const fullIn = saving(o.cost);
  if (menFor(own) && fullIn <= 2) return null;
  const sizes: { divs: number; cost: number; months: number; ok: boolean; men: boolean; wait: number }[] = [];
  for (let d = own - 1; d >= SIZES.least; d--) {
    const t = sizeTerms(s, nat, kind, d);
    if (!t) continue;
    const cost = handDownPrice(s, nat, kind, o.at, t.cost);
    sizes.push({ divs: d, cost, months: t.months, ok: whyNoSize(s, nat, kind, d, o.at) === null, men: menFor(d), wait: saving(cost) });
  }
  const pick = sizes.find((x) => x.ok) ?? sizes.find((x) => x.men && x.wait <= 6) ?? sizes[sizes.length - 1];
  return pick ? { divs: pick.divs, own, cost: pick.cost, months: pick.months, ok: pick.ok, men: pick.men, fullMen: menFor(own), fullIn } : null;
}

function homeBoard(s: Game): HomeBoard | null {
  const me = s.human ? s.nations[s.human] : null;
  if (!me || !me.alive || !townBuildings(s, me.capital)) return null;
  const up = humanUp(s) && !onEve(s);
  const notUp = 'It is not your month.';
  const earns = netOnce(s, me.id);
  const advice = civicAdvice(s, me.id);
  const rank = new Map<string, number>(advice.lines.map((l, i) => [l, i]));
  const place = new Map<number, number>(advice.home.map((id, i) => [id, i]));
  const pays = new Map<number, number>();
  try { for (const p of ledgerOf(s, me.id).provinces) pays.set(p.id, shown(p.total)); } catch { /* a campaign with no ledger */ }
  const held = s.regions.filter((r) => r.ctrl === me.id).sort((a, b) => (place.get(a.id) ?? 1e6) - (place.get(b.id) ?? 1e6) || (pays.get(b.id) ?? 0) - (pays.get(a.id) ?? 0) || a.id - b.id);
  const towns: HomeTown[] = [];
  const queueOn = townQueueOn(s);
  const heads = queueOn ? queueHeads(s, me.id) : [];
  for (const r of held) {
    const t = townBuildings(s, r.id);
    if (!t || !t.mine || !t.plots.length) continue;
    const asBuild = (o: (typeof t.offers)[number]): HomeBuild => ({
      line: o.line, name: o.name, label: o.label, cost: shown(o.cost), months: o.months, effect: o.effect,
      ok: up && o.why === null, why: !up ? notUp : o.poor ? shortWords(o.cost, me.pp, earns, 'en-US') : o.why ?? '', act: `civic:${r.id}:${o.line}`,
    });
    const open = t.offers.filter((o) => o.why === null || o.poor).sort((a, b) => (rank.get(a.line) ?? 99) - (rank.get(b.line) ?? 99));
    const b = me.queue.find((x) => x.what === 'civic' && x.region === r.id);
    const going = b ? { id: b.id, name: b.name.split(' at ')[0], due: turnToDate(b.eta).label, months: Math.max(0, b.eta - s.turn), cancel: b.ordered === s.turn && up, act: `home:cancel:${b.id}` } : null;
    const best = open.length ? asBuild(open[0]) : null;
    // (Release 2, townqueue.ts) The queue: only with its switch on, and only in his own towns.
    const queued = queueOn ? queuedAt(s, me.id, r.id) : [];
    const head = queued.length ? heads.find((h) => h.q.region === r.id) : undefined;
    const lineLabel = (line: string, level: number): string => civicLine(line)?.levels[level - 1] ?? line;
    const then: HomeBuild[] = !queueOn ? [] : t.offers.map((o) => ({ o, why: whyNotQueue(s, me.id, r.id, o.line) }))
      .filter((x) => x.why === null)
      .sort((a, b) => (rank.get(a.o.line) ?? 99) - (rank.get(b.o.line) ?? 99))
      .map(({ o }) => {
        const level = nextQueued(s, me.id, r.id, o.line), l = civicLine(o.line);
        const cost = l ? l.cost[level - 1] : o.cost;
        return {
          line: o.line, name: o.name, label: lineLabel(o.line, level), cost: shown(cost), months: l ? l.months[level - 1] : o.months, effect: level === o.level ? o.effect : o.blurb,
          ok: up, why: up ? '' : notUp, act: `queue:${r.id}:${o.line}`,
        };
      });
    towns.push({
      region: r.id, town: t.town, province: r.name, size: t.size, own: r.owner === me.id, pays: pays.get(r.id) ?? 0,
      state: going ? 'going' : !best ? 'done' : open[0].poor ? 'short' : 'ready',
      plots: t.plots.map((p) => ({ s: !p.line ? 'free' as const : p.building ? 'going' as const : 'built' as const, line: p.line ?? '', name: p.line ? (p.level > 0 ? p.label : p.name) : '', level: p.level, months: p.building ? Math.max(0, p.due - s.turn) : 0 })),
      best, more: open.slice(1).map(asBuild), going,
      // (why nothing is offered: the one reason every line gives, or that the town is complete)
      note: best || going ? '' : ((whys) => (whys.length && whys.every((w) => w === whys[0]) ? whys[0] : 'Nothing more can be built here now.'))(t.offers.map((o) => o.why ?? '').filter(Boolean)),
      queue: queued.map((q, k) => ({ line: q.line, label: lineLabel(q.line, q.level), act: `unqueue:${r.id}:${k}` })),
      wait: !head ? '' : head.after ? `Goes up after the ${head.after}.` : head.short > 0 ? `Waits for ${head.short.toLocaleString('en-US')} more.` : 'Goes up at the opening of your next month.',
      then,
    });
  }
  const waits = heads.filter((h) => !h.after && h.short > 0).length;
  const ready = towns.filter((t) => t.state === 'ready' || t.state === 'short').length, goingUp = towns.filter((t) => t.state === 'going').length;
  const book = ordersBookOf(s);
  const orders: HomeOrder[] = me.queue.filter((b) => b.what !== 'civic').slice().sort((a, b) => a.eta - b.eta || a.id - b.id).map((b) => {
    const l = orderLine(s, b, book);
    return { id: l.id, what: l.what, name: l.words, where: l.where, due: l.due, months: l.months, cost: shown(b.cost), cancel: l.canCancel && up, act: `home:cancel:${l.id}`, share: l.share, region: l.region };
  });
  const money = inHand(me.pp);
  const raise: HomeRaise[] = arsenalOffers(s, -1).filter((o) => o.group !== 'works').map((o) => {
    const whole: HomeRaise = {
      key: o.key, group: o.group, label: o.label, cost: shown(o.cost), months: o.months, where: s.regions[o.at]?.name ?? '', note: o.note,
      ok: up && !o.why, why: !up ? notUp : o.poor && shown(o.cost) > money ? shortWords(o.cost, me.pp, earns, 'en-US') : o.why ?? '', act: `home:order:${o.key}`,
    };
    // (Release 2; the campaign playtest of 22 December 2026, find E.) A corps the country cannot pay for or man at its
    // arm's own size is offered at the size it can: see boardSize.
    let small: ReturnType<typeof boardSize> = null;
    try { small = boardSize(s, me.id, o, earns); } catch { small = null; }
    if (!small) return whole;
    const sized = `${small.divs} division${small.divs === 1 ? '' : 's'}`;
    const far = !small.fullMen ? ', which the reserve has not the men for' : small.fullIn > 0 && Number.isFinite(small.fullIn) ? `, which is about ${small.fullIn === 1 ? 'a month' : `${small.fullIn} months`} of saving away` : small.fullIn > 0 ? ', which the treasury is not saving toward' : '';
    // (No men for the smallest either: how far off the men for one division are, as the reserve's own tile says it.)
    let wait = '';
    try { const m = pictureMen(s); if (m && m.oneIn > 0) wait = ` The men for one are about ${m.oneIn === 1 ? 'a month' : `${m.oneIn} months`} away.`; } catch { wait = ''; }
    return {
      ...whole, label: `${o.label}, ${sized}`, cost: shown(small.cost), months: small.months,
      note: `Smaller than the usual corps of ${small.own} divisions (${shown(o.cost).toLocaleString('en-US')})${far}. A town's TROOPS tab raises any size.`,
      ok: up && small.ok, why: !up ? notUp : small.ok ? '' : small.men ? shortWords(small.cost, me.pp, earns, 'en-US') : widerHint(s, me.id, `The reserve of men cannot fill ${sized}.${wait}`) ?? '',
      act: `home:raise:${o.key.slice(6)}:${small.divs}`,
    };
  });
  const plan = againPlan(s);
  const total = plan ? plan.go.reduce((sum, x) => sum + shown(x.cost), 0) : 0;
  const leftOut = plan && plan.out.length ? `Left out: ${plan.out.map((x) => `${lowFirst(x.label)} (${lowFirst(x.why)})`).join('; ')}.` : '';
  const again: HomeAgain | null = plan ? {
    ok: up && plan.go.length > 0, when: plan.when, cost: total, left: leftOut, act: 'home:again',
    text: plan.go.length ? `As in ${plan.when}: ${ordersInWords(plan.go.map((x) => x.label))}.` : `Nothing of ${plan.when}'s order can be placed now.`,
    why: !up ? notUp : plan.go.length ? '' : leftOut,
  } : null;
  let T: ReturnType<typeof treasuryOf> | null = null;
  try { T = treasuryOf(s, me.id); } catch { T = null; }
  const net = T ? T.net : 0;
  let men: ReturnType<typeof manpowerOf> = null;
  try { men = manpowerOf(s); } catch { men = null; }
  const short = (n: number): string => (Math.abs(n) >= 1e6 ? `${(n / 1e6).toFixed(Math.abs(n) >= 1e7 ? 0 : 1)} million` : Math.round(n).toLocaleString('en-US'));
  const tiles = [
    { k: 'money', label: 'TREASURY', figure: money.toLocaleString('en-US'), sub: T && T.budget ? `${net < 0 ? '−' : '+'}${Math.abs(net).toLocaleString('en-US')} a month` : '' },
    { k: 'orders', label: 'ON ORDER', figure: String(orders.length), sub: orders.length ? `next ready ${orders[0].due}` : 'nothing is being raised' },
    { k: 'towns', label: 'TOWNS', figure: String(towns.length), sub: `${ready} can build  ·  ${goingUp} building${waits ? `  ·  ${waits} waiting` : ''}` },
    ...(men ? [{ k: 'men', label: 'MEN IN RESERVE', figure: short((men as { men: number }).men), sub: (men as { word: string }).word }] : []),
  ];
  let staff: HomeBoard['staff'] = null;
  try {
    const v = commandOf(s), bar = deskBar(s, 'build');
    const forces = v?.desks.find((d) => d.id === 'build'), works = v?.desks.find((d) => d.id === 'towns');
    if (v && bar && forces && works) {
      const told = [forces.news, works.news].filter((x, i, all): x is string => !!x && all.indexOf(x) === i).join(' ') || 'Nothing to report this month.';
      const line = forces.staff && works.staff ? `Your staff raises the forces and your ministers run the towns and trade. ${told} What you order here by hand still goes out.`
        : forces.staff ? `Your staff raises the forces; the towns and trade are yours. ${told} What you order here by hand still goes out.`
        : works.staff ? `Your ministers run the towns and trade; raising the forces is yours. ${told} What you order here by hand still goes out.`
        : 'You raise the forces and run the towns and trade yourself. Either can go to your staff, which spends only the share of the treasury you allow it.';
      staff = {
        on: forces.staff || works.staff, line, label: bar.label, act: bar.act, tip: bar.tip, cap: v.cap, caps: v.caps.map((c) => ({ n: c, now: c === v.cap, act: `cap:${c}` })),
        head: forces.staff && works.staff ? 'YOUR STAFF GIVES THESE ORDERS' : forces.staff || works.staff ? 'YOU AND YOUR STAFF SHARE THESE ORDERS' : 'YOU GIVE THESE ORDERS YOURSELF',
        desks: [forces, works].map((d) => ({
          name: d.name.toUpperCase(), on: d.staff, act: `desk:${d.id}:${d.staff ? 'own' : 'staff'}`,
          tip: d.staff ? `${deskDef(d.id)?.hand ?? ''} What your staff ordered this month stands.` : `${deskRuns(s, d.id)} Handed over in your own month, the staff goes to work at once.`,
        })),
      };
    }
  } catch { staff = null; }
  return { nation: me.name, date: turnToDate(s.turn).label, up, money, net, tiles, counts: { ready, going: goingUp, all: towns.length, waits }, towns, raise, again, orders, staff };
}

/** THE HOME FRONT as a room of the rules' own: the same lists as rows, for a game that draws no board of its own. */
function homePage(s: Game): (Page & { home: HomeBoard }) | null {
  const h = homeBoard(s);
  if (!h) return null;
  const cash = (n: number): string => n.toLocaleString('en-US');
  const can = h.towns.filter((t) => t.state === 'ready' || t.state === 'short');
  // (Release 2, townqueue.ts) A town's queue in a line, and the press that queues the staff's pick next.
  const queueWords = (t: HomeTown): string => (t.queue.length ? `Queued: ${t.queue.map((q) => q.label.toLowerCase()).join(', then ')}. ${t.wait}` : '');
  const queueButton = (t: HomeTown): PageButton[] => (t.then.length ? [{ label: 'QUEUE', act: t.then[0].act, ok: t.then[0].ok, tip: t.then[0].ok ? `${t.then[0].label}, queued here: ordered for you at the opening of a month once the builders are free and the treasury can pay, at that day's price.` : t.then[0].why }] : []);
  const townRows: PageRow[] = can.slice(0, 60).map((t) => ({
    nat: '', title: `${t.town}${t.town === t.province ? '' : `, ${t.province}`}  ·  ${t.size}${t.pays ? `  ·  pays ${cash(t.pays)}` : ''}`,
    lines: [`${t.best!.name}: ${t.best!.label}  ·  ${cash(t.best!.cost)}  ·  ${monthsWords(t.best!.months)}`, t.best!.effect, queueWords(t)].filter(Boolean),
    buttons: [
      { label: 'BUILD', act: t.best!.act, ok: t.best!.ok, tip: t.best!.ok ? `${t.best!.label}: ${t.best!.effect}` : t.best!.why },
      ...(t.best!.ok ? [] : queueButton(t)),
      { label: 'TOWN PLAN', act: `open:town:${t.region}`, ok: true, tip: 'Every plot of this town and everything that could be built there.' },
      { label: 'SHOW ON THE MAP', act: `goto:region:${t.region}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  }));
  const goingRows: PageRow[] = h.towns.filter((t) => t.going).map((t) => ({
    nat: '', title: `${t.going!.name}  ·  ${t.town}`, lines: [`Due ${t.going!.due}.`, queueWords(t)].filter(Boolean),
    buttons: [...(t.going!.cancel ? [{ label: 'TAKE IT BACK', act: t.going!.act, ok: true, tip: 'The order is taken back and the money returned. Only in the month it was placed.' }] : []), ...queueButton(t)],
  }));
  const queueRows: PageRow[] = h.towns.flatMap((t) => t.queue.map((q, k) => ({
    nat: '', title: `${q.label}  ·  ${t.town}`, lines: [k === 0 ? t.wait : `After the ${t.queue[k - 1].label.toLowerCase()}.`],
    buttons: [{ label: 'TAKE IT OFF', act: q.act, ok: h.up, tip: h.up ? 'Comes off the queue. Nothing has been paid for it.' : 'It is not your month.' }],
  })));
  const raiseRows: PageRow[] = [
    ...(h.again ? [{ nat: '', title: `Order again${h.again.cost ? `  ·  ${cash(h.again.cost)}` : ''}`, lines: [h.again.text, h.again.left].filter(Boolean), buttons: [{ label: 'ORDER AGAIN', act: h.again.act, ok: h.again.ok, tip: h.again.ok ? 'Places each of these orders again at today\'s price.' : h.again.why }] }] : []),
    ...h.raise.map((o) => ({
      nat: '', title: `${o.label}  ·  ${cash(o.cost)}  ·  ${monthsWords(o.months)}`, lines: [o.note, o.ok ? '' : o.why].filter(Boolean),
      buttons: [{ label: 'RAISE', act: o.act, ok: o.ok, tip: o.ok ? o.note : o.why }],
    })),
  ];
  const orderRows: PageRow[] = h.orders.map((o) => ({
    nat: '', title: `${o.name}  ·  ${cash(o.cost)}`, lines: [`${o.where ? `${o.where}. ` : ''}Due ${o.due}.`],
    buttons: o.cancel ? [{ label: 'TAKE IT BACK', act: o.act, ok: true, tip: 'The order is taken back and the money returned. Only in the month it was placed.' }] : [],
  }));
  const n = h.counts.ready;
  return {
    id: 'home', title: `THE HOME FRONT  ·  ${h.nation.toUpperCase()}  ·  ${h.date.toUpperCase()}`,
    headline: `${h.money >= 0 ? `${cash(h.money)} to spend` : `The treasury is ${cash(-h.money)} overdrawn`}, and ${n === 0 ? 'no town can take a building now' : n === 1 ? 'one town can take a building' : `${n} towns can take a building`}`,
    note: 'Every town of yours, raising forces and everything on order, in one place. BUILD puts up the building your staff would choose for that town; TOWN PLAN shows every choice.',
    top: [{ label: 'TRADE AGREEMENTS', act: 'open:trade', ok: !!tradeLedger(s), tip: 'What the commerce of your towns is traded for.' }],
    sections: [
      { heading: 'TOWNS THAT CAN TAKE A BUILDING', text: can.length ? (can.length > 60 ? `The richest 60 of ${can.length}.` : '') : 'Every town is building or complete.', rows: townRows },
      ...(goingRows.length ? [{ heading: 'GOING UP IN YOUR TOWNS', text: '', rows: goingRows }] : []),
      ...(queueRows.length ? [{ heading: 'QUEUED IN YOUR TOWNS', text: 'Each is ordered for you at the opening of your month, oldest first, once its builders are free and the treasury can pay, at that day\'s price.', rows: queueRows }] : []),
      { heading: 'RAISE FORCES', text: h.up ? '' : 'It is not your month.', rows: raiseRows },
      { heading: 'ON ORDER', text: orderRows.length ? '' : 'Nothing is being raised.', rows: orderRows },
      // (Release 2, the desk split) Recruitment and towns and trade, each with its own switch: the board draws them on its staff strip.
      ...(h.staff ? [{ heading: 'WHO GIVES THESE ORDERS', text: h.staff.line, rows: h.staff.desks.map((d) => ({
        nat: '', title: `${d.name}  ·  ${d.on ? 'YOUR STAFF' : 'YOU'}`, lines: [],
        buttons: [{ label: d.on ? 'TAKE IT BACK' : 'LET MY STAFF RUN IT', act: d.act, ok: true, tip: d.tip }],
      })) }] : []),
    ],
    home: h,
  };
}

// ---- The three boards: TROOPS, BUILD and MONEY (release 2; Brian, 8 December 2026) -------------------------------
// Brian, 22:03Z: "i didnt see any options to further build new buildings in stockholm to increase the monthly income";
// 22:23Z he picked "Build the three boards": one place each for raising troops, putting up buildings and seeing where
// the money comes from. Display only: the town plan's and the arsenal's own offers, prices and orders, laid out a town
// at a time with what each one earns a month and the month the savings reach its price. Nothing here changes a rule.

/** What a change would add to the month's net, in the player's money: the change is made, the books read, and it is undone at once. */
function netGainBy(s: Game, nat: string, change: () => () => void): number {
  const before = ledgerOf(s, nat).net;
  const undo = change();
  let after = before;
  try { after = ledgerOf(s, nat).net; } finally { undo(); }
  return Math.round((after - before) * BUDGET.scale);
}
/** One more level of a line of town building in a province, as a change netGainBy makes and undoes. */
const civicTry = (s: Game, line: string, region: number) => (): (() => void) => {
  const k = `cv:${line}:${region}`, was = s.flags[k], any = s.flags['cv:any'];
  s.flags['cv:any'] = 1;
  s.flags[k] = (was ?? 0) + 1;
  return () => {
    if (was === undefined) delete s.flags[k]; else s.flags[k] = was;
    if (any === undefined) delete s.flags['cv:any']; else s.flags['cv:any'] = any;
  };
};
/** One more factory in a province, the same way. */
const factoryTry = (s: Game, region: number) => (): (() => void) => {
  const r = s.regions[region];
  r.fac += 1;
  return () => { r.fac -= 1; };
};

const MONTH_SHORT = ['JAN', 'FEB', 'MAR', 'APR', 'MAY', 'JUN', 'JUL', 'AUG', 'SEP', 'OCT', 'NOV', 'DEC'];
/** When the savings reach a price, if nothing is spent meanwhile: NOW, a month ("OCT", "FEB 1940"), or '' where the month's balance never gets there. */
function savedBy(s: Game, money: number, net: number, cost: number): { when: string; months: number; month: string } {
  if (cost <= money) return { when: 'NOW', months: 0, month: '' };
  if (net <= 0) return { when: '', months: -1, month: '' };
  const m = Math.ceil((cost - money) / net);
  const d = turnToDate(s.turn + m), now = turnToDate(s.turn);
  return { when: `${MONTH_SHORT[d.month]}${d.year !== now.year ? ` ${d.year}` : ''}`, months: m, month: d.label };
}
/** How long a building takes to pay for itself: its months going up and its price over what it earns. */
function paybackWords(cost: number, months: number, gain: number): string {
  if (gain <= 0) return '';
  const m = months + cost / gain;
  return m < 18 ? `about ${Math.max(1, Math.round(m))} months` : `about ${Math.round(m / 12)} years`;
}

interface BoardCard {
  key: string; kind: 'civic' | 'works'; pic: string; name: string; label: string;
  cost: number; months: number; gain: number; does: string; tip: string;
  ok: boolean; poor: boolean; why: string; when: string; act: string; shelf: 'money' | 'forces' | 'not'; best: boolean;
  /** (Release 2, Brian 9 December 2026) A level in rubble, rebuilt for less; the title this level earns the town ('MARKET TOWN'), or ''. */
  repair: boolean; title: string;
}
/** (Release 2: a second builders' yard, a governor, air-raid shelters) One button the town's board offers beside its buildings. */
interface BoardChoice { label: string; cost: number; ok: boolean; poor: boolean; on: boolean; why: string; when: string; act: string; tip: string }
/**
 * (Release 2, Brian 9 December 2026) A thing a town can be given that is not a building on a plot, as its board shows
 * it: what stands ('says', brass) or nothing, a line of words under it, and the buttons that buy it. Each is left off
 * where its switch is off or the town cannot take it.
 */
interface BoardExtra { key: 'yard' | 'governor' | 'shelter' | 'evac'; head: string; has: boolean; says: string; line: string; tip: string; choices: BoardChoice[] }
interface BuildBoard {
  region: number; town: string; province: string; size: string; nation: string; up: boolean;
  money: number; net: number; free: number;
  plots: { s: 'built' | 'going' | 'free' | 'rubble'; line: string; name: string; level: number; months: number; rubble: number }[];
  works: { label: string; value: string }[];
  going: string[];
  cards: BoardCard[];
  towns: { region: number; town: string; free: number; can: number; here: boolean; title: string }[];
  /** (Town titles) The titles this town carries ('Market town'); (release 2) its yard, governor and shelters, where offered. */
  titles: string[]; extras: BoardExtra[]; gangs: number;
  /** (Towns that grow) The plots this town has gained by growing, and a sentence on how it grows ('' with the switch off). */
  grown: number; grow: string;
  /** (Rail towns) The railway's word for the town ('RAIL JUNCTION', 'ON THE RAILWAY', 'LINE CUT') and its sentence, '' off the net or switched off; (builders or soldiers) the warning about raising corps here this month, or ''. */
  railWord: string; railLine: string; raise: string;
}

/** Each kind of town building and works in a few words, for its card: what it does where it earns nothing. */
const BOARD_DOES: Record<string, string> = {
  school: 'Research goes faster.', camp: 'New corps start better trained.', hospital: 'Wounded men return sooner.',
  yard: 'Ships are built and mended here.', aa: 'Guns against bombers.', field: 'Air groups can be based here.', strip: 'Air groups can be based here.',
  lights: 'Searchlights over the town.', fort: 'The town holds out longer.',
};

/** (The BUILD board) One of the player's towns: what stands, what can go up, and what each one earns or does a month. Region -1 is the capital. */
function buildBoard(s: Game, at: number): BuildBoard | null {
  const me = s.human ? s.nations[s.human] : null;
  if (!me || !me.alive || !budgeted(s)) return null;
  const region = at >= 0 ? at : me.capital;
  const r = s.regions[region];
  const t = r ? townBuildings(s, region) : null;
  if (!r || !t || !t.mine) return null;
  const up = humanUp(s) && !onEve(s);
  const L = ledgerOf(s, me.id);
  const money = inHand(me.pp), net = shown(L.net);
  const atPeace = !me.atWar.length;
  const cash = (n: number): string => n.toLocaleString('en-US');
  const cards: BoardCard[] = [];
  const sayMoney = (cost: number, poor: boolean): string => {
    if (!poor) return '';
    const w = savedBy(s, money, net, cost);
    return w.months > 0 ? ` You hold ${cash(money)}. At ${cash(net)} a month you can order it in ${w.month}.` : ` You hold ${cash(money)}, and the treasury is not growing.`;
  };
  // The town's own buildings, a line each (the next level of it).
  for (const o of t.offers) {
    const cost = shown(o.cost);
    const open = o.why === null || o.poor;
    const gain = open && (o.line === 'market' || o.line === 'farm' || o.line === 'hall') ? netGainBy(s, me.id, civicTry(s, o.line, region)) : 0;
    const does = gain > 0 ? (o.line === 'hall' ? 'a month, and favour' : 'a month') : BOARD_DOES[o.line] ?? (o.effect || o.blurb);
    const back = paybackWords(cost, o.months, gain);
    const why = !up ? 'It is not your month.' : o.poor ? `${cash(Math.max(1, cost - money))} short.${sayMoney(cost, true)}` : o.why ?? '';
    const repair = !!o.repair;
    cards.push({
      key: `civic:${o.line}`, kind: 'civic', pic: o.line, name: o.label, label: `${o.name.toUpperCase()}  ·  ${repair ? 'REBUILD ' : ''}LEVEL ${o.level} OF 3`,
      cost, months: o.months, gain, does,
      tip: `${repair ? 'The bombs brought it down: it is rebuilt out of the rubble at half the price, in half the time. ' : ''}${cash(cost)}, and it is up in ${monthsWords(o.months)}. ${o.effect}${gain > 0 ? ` In all it adds about ${cash(gain)} a month to what is left.` : ''}${back ? ` It pays for itself in ${back}.` : ''}${o.level === 1 && !repair ? ' It takes a free plot.' : ''}`,
      ok: up && o.why === null, poor: o.poor, why, when: o.poor || o.why === null ? savedBy(s, money, net, cost).when : '',
      act: `civic:${region}:${o.line}`, shelf: !open ? 'not' : gain > 0 ? 'money' : 'forces', best: false,
      repair, title: o.title ? o.title.toUpperCase() : '',
    });
  }
  // The arsenal's works for the town: factories, the shipyard, guns, airfields, searchlights and fortifications.
  for (const o of arsenalOffers(s, region)) {
    if (o.group !== 'works') continue;
    const what = o.key.slice(5);
    const cost = shown(o.cost);
    const here = o.at === region;
    const open = here && (!o.why || o.poor);
    const gain = open && what === 'factory' ? netGainBy(s, me.id, factoryTry(s, region)) : 0;
    const does = gain > 0 ? (atPeace ? 'a month, more at war' : 'a month') : BOARD_DOES[what] ?? o.blurb;
    const back = paybackWords(cost, o.months, gain);
    const why = !up ? 'It is not your month.' : o.poor ? `${cash(Math.max(1, cost - money))} short.${sayMoney(cost, true)}` : !here ? (o.why || `It cannot be built at ${r.name}.`) : o.why ?? '';
    cards.push({
      key: o.key, kind: 'works', pic: what === 'strip' ? 'field' : what, name: o.label, label: o.size ? o.size.toUpperCase() : 'WORKS',
      cost, months: o.months, gain, does,
      tip: `${cash(cost)}, and it is ready in ${monthsWords(o.months)}. ${o.blurb}${gain > 0 ? ` It adds about ${cash(gain)} a month to what is left${atPeace ? ', and about twice that once the country is at war: at peace industry runs at half speed' : ''}.` : ''}${back ? ` It pays for itself in ${back}.` : ''}${o.upkeep ? ` It costs ${cash(shown(o.upkeep))} a month to man.` : ''}${o.note ? ` ${o.note}` : ''} Works need no plot.`,
      ok: up && here && !o.why, poor: here && o.poor, why, when: open ? savedBy(s, money, net, cost).when : '',
      act: o.key, shelf: !open ? 'not' : gain > 0 ? 'money' : 'forces', best: false, repair: false, title: '',
    });
  }
  // (an airfield is offered as a field strip or as concrete, whichever this ground takes: the one that cannot be had is left off)
  const fieldOpen = cards.some((c) => (c.key === 'work:field' || c.key === 'work:strip') && c.shelf !== 'not');
  if (fieldOpen) for (let i = cards.length - 1; i >= 0; i--) if ((cards[i].key === 'work:field' || cards[i].key === 'work:strip') && cards[i].shelf === 'not') cards.splice(i, 1);
  // The quickest to pay for itself, among those that earn.
  let best: BoardCard | null = null;
  for (const c of cards) if (c.shelf === 'money' && (!best || c.cost / c.gain < best.cost / best.gain)) best = c;
  if (best) best.best = true;
  cards.sort((a, b) => (a.shelf === b.shelf ? (a.shelf === 'money' ? a.cost / a.gain - b.cost / b.gain : 0) : ['money', 'forces', 'not'].indexOf(a.shelf) - ['money', 'forces', 'not'].indexOf(b.shelf)));
  const lv = (n: number): string => (n > 0 ? `level ${n}` : 'none');
  const slips = yardLevel(s, r);
  const works = [
    { label: 'Factories', value: String(r.fac) },
    { label: 'Airfields', value: lv(workLevel(s, 'field', region)) },
    { label: 'Anti-aircraft guns', value: lv(workLevel(s, 'aa', region)) },
    { label: 'Fortifications', value: lv(r.fort?.lv ?? 0) },
    { label: 'Harbour', value: !r.port ? 'none' : slips > 0 ? `shipyard ${slips}` : 'quays' },
  ];
  const book = ordersBookOf(s);
  const going = me.queue.filter((b) => b.region === region && (b.what === 'civic' || b.what === 'work')).sort((a, b) => a.eta - b.eta)
    .map((b) => { const l = orderLine(s, b, book); return `${l.words || b.name.split(' at ')[0]}, ready ${l.due}`; });
  const pays = new Map<number, number>(L.provinces.map((p) => [p.id, p.total]));
  const towns = s.regions.filter((x) => x.ctrl === me.id).map((x) => ({ x, t: townBuildings(s, x.id) })).filter(({ t: tb }) => !!tb && tb.mine && tb.plots.length > 0)
    .sort((a, b) => (pays.get(b.x.id) ?? 0) - (pays.get(a.x.id) ?? 0) || a.x.id - b.x.id)
    .map(({ x, t: tb }) => ({ region: x.id, town: tb!.town, free: tb!.free, can: tb!.offers.filter((o) => o.why === null || o.poor).length, here: x.id === region, title: townTitles(s, x.id)[0]?.title ?? '' }));
  // (Release 2: a second builders' yard, a governor and air-raid shelters, each where its switch is on and the town can take it.)
  const extras: BoardExtra[] = [];
  const choice = (label: string, cost: number, act: string, tip: string, why: string | null, on = false): BoardChoice => {
    const poor = !on && why === null && cost > money;
    return {
      label, cost, act, tip, on, poor, ok: up && !on && why === null && !poor,
      why: on ? '' : !up ? 'It is not your month.' : why ?? (poor ? `${cash(Math.max(1, cost - money))} short.${sayMoney(cost, true)}` : ''),
      when: on || why !== null ? '' : savedBy(s, money, net, cost).when,
    };
  };
  if (yardsOn(s) && (hasYard(s, region) || whyNotYard(s, me.id, region) === null)) {
    const has = hasYard(s, region), cost = shown(CIVIC.yard.cost);
    const tip = has ? `${t.town} keeps two gangs of builders: two of its buildings go up at the same time, never two levels of one kind.`
      : `A second builders' yard at ${t.town}: ${cash(cost)}, paid once. Two of its buildings then go up at the same time, never two levels of one kind. Only a city or a capital can keep two gangs.`;
    extras.push({ key: 'yard', head: 'BUILDERS', has, says: has ? 'TWO GANGS OF BUILDERS' : '', line: '', tip, choices: has ? [] : [choice('SECOND YARD', cost, `civic:${region}:yard`, tip, null)] });
  }
  if (governorsOn(s)) {
    const now = governorOf(s, r), name = governorName(s, r), cost = shown(CIVIC.governors.cost);
    const G = CIVIC.governors, most = governorsMost(s, me.id), named = governorsOf(s, me.id).length;
    const what: Record<GovernorKind, string> = {
      builder: `A builder: the town's buildings go up in two-thirds of the time.`,
      merchant: `A merchant: the town's shops and taxes earn ${Math.round(G.merchant.money * 100)}% more.`,
      hard: `A hard-liner: when the war goes badly, troops in the town hold their morale better, and a conquered town gives up ${Math.round(G.hard.occupied * 100)}% more.`,
    };
    const does: Record<GovernorKind, string> = { builder: 'buildings go up faster.', merchant: 'the town earns more.', hard: 'order holds when the war goes badly.' };
    const tip = `A governor runs ${t.town}: ${cash(cost)} to name one, paid once, and he serves until the town changes hands. Your country can keep ${most} (one, and one more for every ${G.per} home towns); ${named} ${named === 1 ? 'is' : 'are'} named.`;
    extras.push({
      key: 'governor', head: 'GOVERNOR', has: !!now, says: '',
      line: now ? `${name || 'The governor'}, a ${governorWord(now)}: ${does[now]}` : `None here yet. You have named ${named} of the ${most} your country can keep.`,
      tip,
      choices: GOVERNOR_KINDS.map((k) => choice(k === 'hard' ? 'HARD-LINER' : k.toUpperCase(), cost, `civic:${region}:gov:${k}`, `${what[k]} ${now && now !== k ? `He replaces the ${governorWord(now)}. ` : ''}${tip}`, now === k ? null : whyNotGovernor(s, me.id, region, k), now === k)),
    });
  }
  if (sheltersOn(s) && (hasShelter(s, region) || whyNotShelter(s, me.id, region) === null)) {
    const has = hasShelter(s, region), cost = shown(CIVIC.shelters.cost);
    const half = Math.round((1 - CIVIC.shelters.cut) * 100);
    const tip = has ? `${t.town} has its air-raid shelters: a raid is ${half}% less likely to bring one of its buildings down.`
      : `Air-raid shelters at ${t.town}: ${cash(cost)}, dug once. A raid is then ${half}% less likely to bring one of its buildings down. Farms lie outside the town and are never hit.`;
    extras.push({ key: 'shelter', head: 'SHELTERS', has, says: has ? 'AIR-RAID SHELTERS DUG' : '', line: '', tip, choices: has ? [] : [choice('SHELTERS', cost, `civic:${region}:shelter`, tip, null)] });
  }
  // (Evacuate the works: with the enemy at the door, a factory can go by train to the rear; what is on the trains from here.)
  if (evacWorksOn(s)) {
    const away = evacsOf(s, me.id).filter((e) => e.from === region);
    const why = whyNotEvacuate(s, me.id, region);
    const open = why === null || (threatened(s, r, me.id) && workingFactories(s, r) > 0);
    if (open || away.length) {
      const to = why === null ? evacTarget(s, me.id, region) : null;
      const tip = `With the enemy at the door, one of ${t.town}'s factories a month can go by train to the safest town of yours its working lines reach. It earns nothing for ${monthsWords(CIVIC.evac.months)} on the way, then works there; it is lost if that town falls first.`;
      const onWay = away.map((e) => `1 factory to ${townName(s.regions[e.to])}, at work in ${turnToDate(e.due).label}`).join('; ');
      extras.push({
        key: 'evac', head: 'THE WORKS', has: away.length > 0, says: away.length ? 'ON THE TRAINS' : '',
        line: away.length ? `${onWay}.` : `The enemy is at the door. ${workingFactories(s, r)} factor${workingFactories(s, r) === 1 ? 'y' : 'ies'} at work here.`,
        tip,
        choices: open ? [choice(to ? `EVACUATE TO ${townName(to).toUpperCase()}` : 'EVACUATE', 0, `civic:${region}:evac`, `${to ? `To ${townName(to)}. ` : ''}${tip}`, why)] : [],
      });
    }
  }
  // (Rail towns: what the railway does for the town's building, in a word and a sentence.)
  const rw = railWords(s, r);
  // (Towns that grow: how this town gains its next plot, in a sentence.)
  const gr = growthOf(s, region);
  const grow = !gr ? '' : gr.full ? `${t.town} has grown all it can: ${gr.grown} plot${gr.grown === 1 ? '' : 's'} more than when the war began.`
    : `${gr.grown > 0 ? `${t.town} has grown ${gr.grown} plot${gr.grown === 1 ? '' : 's'}. ` : ''}${gr.counting ? `It is busy and growing: a new plot opens in ${monthsWords(gr.left)}.`
      : `${gr.grown > 0 ? 'It grows another' : `${t.town} grows a new plot`} after ${CIVIC.grow.months} months with every plot built and its buildings at level ${CIVIC.grow.levels} on average.`}`;
  return {
    region, town: t.town, province: r.name, size: t.size, nation: me.name, up, money, net, free: t.free,
    plots: t.plots.map((p) => ({ s: !p.line ? 'free' as const : p.building ? 'going' as const : p.level <= 0 && (p.rubble ?? 0) > 0 ? 'rubble' as const : 'built' as const, line: p.line ?? '', name: p.line ? (p.level > 0 ? p.label : p.name) : 'Free plot', level: p.level, months: p.building ? Math.max(0, p.due - s.turn) : 0, rubble: p.rubble ?? 0 })),
    works, going, cards, towns,
    titles: townTitles(s, region).map((x) => x.title), extras, gangs: gangsAt(s, region),
    grown: gr?.grown ?? 0, grow,
    railWord: rw?.word ?? '', railLine: rw?.line ?? '', raise: raiseWords(s, me.id, r),
  };
}

interface MoneyWay { region: number; town: string; line: string; name: string; cost: number; months: number; gain: number; back: string; when: string; anywhere: boolean; war: boolean }
/**
 * (The MONEY board) The quickest ways to earn more, across all the player's towns: the town buildings that pay (a
 * market, farms, a town hall) where each can go up, and a factory where the arsenal would put one, each priced by what
 * it would add to the month's balance. Quickest to pay for itself first.
 */
function waysToEarn(s: Game, nat: string, money: number, net: number): MoneyWay[] {
  const n = s.nations[nat];
  const out: MoneyWay[] = [];
  const lines = ['market', 'farm', 'hall'];
  const found: Record<string, { r: Region; town: string; o: NonNullable<ReturnType<typeof townBuildings>>['offers'][number]; rough: number }[]> = { market: [], farm: [], hall: [] };
  for (const r of s.regions) {
    if (r.ctrl !== nat) continue;
    const t = townBuildings(s, r.id);
    if (!t || !t.mine) continue;
    for (const o of t.offers) {
      if (!lines.includes(o.line) || !(o.why === null || o.poor)) continue;
      // (a rough order first, the town's own takings with the level added, so that only the likeliest are priced in full)
      const undo = civicTry(s, o.line, r.id)();
      let after = 0;
      try { after = townMoney(s, r, nat); } finally { undo(); }
      found[o.line].push({ r, town: t.town, o, rough: after - townMoney(s, r, nat) });
    }
  }
  for (const line of lines) {
    const all = found[line].sort((a, b) => b.rough - a.rough || a.o.cost - b.o.cost || a.r.id - b.r.id);
    // (farms pay the same anywhere: one card for them, wherever it can go up first)
    for (const f of all.slice(0, line === 'farm' ? 1 : 3)) {
      const gain = netGainBy(s, nat, civicTry(s, line, f.r.id));
      if (gain <= 0) continue;
      const cost = shown(f.o.cost);
      out.push({ region: f.r.id, town: f.town, line, name: f.o.label, cost, months: f.o.months, gain, back: paybackWords(cost, f.o.months, gain), when: savedBy(s, money, net, cost).when, anywhere: line === 'farm' && all.length > 1, war: false });
    }
  }
  // (a factory where the arsenal would put one: the capital first, as the arsenal's own pick needs a province)
  const fac = [n.capital, -1].map((at) => arsenalOffers(s, at).find((o) => o.key === 'work:factory')).find((o) => !!o && o.at >= 0 && (!o.why || o.poor));
  if (fac && fac.at >= 0 && (!fac.why || fac.poor)) {
    const gain = netGainBy(s, nat, factoryTry(s, fac.at));
    const cost = shown(fac.cost);
    if (gain > 0) out.push({ region: fac.at, town: townBuildings(s, fac.at)?.town ?? s.regions[fac.at].name, line: 'factory', name: fac.label, cost, months: fac.months, gain, back: paybackWords(cost, fac.months, gain), when: savedBy(s, money, net, cost).when, anywhere: false, war: !n.atWar.length });
  }
  return out.sort((a, b) => a.cost / a.gain - b.cost / b.gain || a.region - b.region).slice(0, 6);
}

/** (The MONEY board) The treasury month by month if nothing is spent, and the first thing each month could buy: the ways to earn, and the corps. */
function savingsTrack(s: Game, nat: string, money: number, net: number, ways: MoneyWay[]) {
  const buys: { label: string; cost: number; sign: string }[] = ways.map((w) => ({ label: w.name, cost: w.cost, sign: w.line }));
  for (const o of arsenalOffers(s, -1)) {
    if (o.group !== 'army' || !o.key.startsWith('corps:') || (o.why && !o.poor)) continue;
    buys.push({ label: o.label, cost: shown(o.cost), sign: o.key.slice(6) });
  }
  // (the ways to earn first, quickest to pay for itself first, then the corps, cheapest first; each kind once)
  const seen = new Set<string>();
  const list = [...buys.slice(0, ways.length), ...buys.slice(ways.length).sort((a, b) => a.cost - b.cost)].filter((b) => (seen.has(b.label) ? false : (seen.add(b.label), true)));
  const steps = Array.from({ length: 9 }, (_, k) => {
    const d = turnToDate(s.turn + k);
    const month = d.label.split(' ')[0].slice(0, 3);
    return { date: k === 0 || d.month === 0 ? `${month} ${d.year}` : month, money: money + net * k, buy: '', cost: 0, sign: '' };
  });
  for (const b of list) {
    const first = steps.findIndex((st) => st.money >= b.cost);
    if (first < 0) continue;
    const slot = steps.findIndex((st, k) => k >= first && !st.buy);
    if (slot < 0) continue;
    Object.assign(steps[slot], { buy: b.label, cost: b.cost, sign: b.sign });
  }
  return steps;
}

/** The player's trade: agreements in force and how the goods travel, and every country he could sign with. */
function tradePage(s: Game): Page | null {
  const b = tradeLedger(s);
  if (!b) return null;
  const up = humanUp(s) && !onEve(s);
  const free = b.houses - b.used;
  const deals: PageRow[] = b.deals.map((d) => ({
    nat: d.nat, title: `${d.name}  \u00B7  +${moneyWords(d.pays)} a month${d.state === 'raided' ? ` of ${moneyWords(d.full)}` : ''}`,
    lines: [
      `${d.route}. Signed ${turnToDate(d.since).label}.`,
      d.state === 'cut' ? 'CUT: nothing gets through, and it pays nothing until the way is open again.' : d.state === 'raided' ? `RAIDED: ${Math.round(d.lost * 100)}% of the cargoes are being sunk.` : '',
    ].filter(Boolean),
    buttons: [{ label: 'END IT', act: `trade:end:${d.nat}`, ok: up, tip: up ? 'Ends the agreement. The trading house is free for another.' : 'It is not your month.', danger: true }],
  }));
  // (those that could be signed now first, then those wanting only a trading house or political capital, then the rest)
  const rank = (o: { why: string | null; pays: number; poor: boolean; full: boolean; way: string }): number => (o.why === null ? 3e9 : o.poor || o.full ? 2e9 : o.way !== 'none' ? 1e9 : 0) + o.pays;
  const offers: PageRow[] = b.offers.slice().sort((x, y) => rank(y) - rank(x)).slice(0, 16).map((o) => ({
    nat: o.nat, title: `${o.name}  \u00B7  +${moneyWords(o.pays)} a month`,
    lines: [o.route, o.why ?? ''].filter(Boolean),
    buttons: [{ label: 'SIGN', act: `trade:sign:${o.nat}`, ok: up && o.why === null, tip: !up ? 'It is not your month.' : o.why ?? `Costs ${b.cost} political capital and one trading house on each side.` }],
  }));
  return {
    id: 'trade', title: 'TRADE AGREEMENTS',
    headline: `${b.used} of ${b.houses} trading house${b.houses === 1 ? '' : 's'} in use  \u00B7  +${moneyWords(b.income)} a month`,
    note: `An agreement takes one trading house on each side and costs ${b.cost} political capital to sign; you have ${Math.floor(b.pc)}. Goods go overland or by sea, and a sea route can be raided or cut. Commerce buildings in your towns give you more trading houses (${b.most} at most)${b.boost > 0 ? ` and add ${Math.round(b.boost * 100)}% to what every agreement pays` : ''}.`,
    top: [{ label: 'TOWNS TO BUILD UP', act: 'open:towns', ok: true, tip: 'Where commerce buildings could go up.' }],
    sections: [
      { heading: 'AGREEMENTS IN FORCE', text: deals.length ? '' : 'None yet.', rows: deals },
      { heading: 'COUNTRIES YOU COULD SIGN WITH', text: free > 0 ? `${free} trading house${free === 1 ? '' : 's'} free.` : 'Every trading house is in use: end an agreement or build more commerce to sign another.', rows: offers },
    ],
  };
}

/**
 * The government and its war cabinet (Version 57): the cabinet's trust, the directive in hand with its clock, the
 * four offices and who could hold each, the two ladders of decrees, what it all comes to, and the minutes.
 */
function cabinetPage(s: Game): Page | null {
  let v: ReturnType<typeof governmentOf> = null;
  try { v = governmentOf(s); } catch { return null; }
  if (!v || !v.mine) return null;
  const up = humanUp(s) && !onEve(s);
  const notNow = 'It is not your month.';
  const months = (n: number): string => `${n} month${n === 1 ? '' : 's'}`;
  const cap = (t: string): string => (t ? t[0].toUpperCase() + t.slice(1) : t);
  if (cabinetTabTurn !== s.turn) { cabinetTabTurn = s.turn; cabinetTab = 'now'; }
  const d = v.directive;
  // (Version 62) A directive that names no town is carried out in another room: a door to it.
  const doorOf: Record<string, { label: string; act: string; tip: string }> = {
    build: { label: 'OPEN THE BUILDING LIST', act: 'open:towns', tip: 'Your towns and what can be built in them.' },
    agent: { label: 'OPEN THE SECRET SERVICE', act: 'open:spies', tip: 'Your agents, and recruiting more.' },
    trade: { label: 'OPEN TRADE AGREEMENTS', act: 'open:trade', tip: 'Your trade agreements, and who would sign another.' },
  };
  const directive: PageRow[] = d ? [{
    nat: s.nations[d.from] ? d.from : v.nat, title: `${d.title}  \u00B7  ${d.left <= 1 ? 'due this month' : `${months(d.left)} left`}`,
    lines: [d.text, `Set by ${d.by.replace(/^The /, 'the ')}, to be done by the end of ${turnToDate(d.due).label}.`, d.progress, (d as { oddsLine?: string }).oddsLine ?? '', `Reward: ${d.reward}.`.replace(/\.\.$/, '.'),
      // (Version 63) What ignoring it costs: a building or an agent is a small matter, with a flat price that is not counted with the directives ignored.
      (d as { small?: boolean }).small ? `Ignored: a small matter. The cabinet's trust falls by ${d.price} and no further, and it is not counted with the directives you have ignored.`
        : `Ignored: the cabinet's trust falls by ${d.price}, and settles lower until a directive is carried out.`,
      (d as { hard?: boolean }).hard ? 'The cabinet knows the place is strongly held: it has given more time and a larger reward.' : '',
      (d as { again?: boolean }).again ? 'The cabinet has asked for this before.' : ''].filter(Boolean),
    buttons: [
      ...(d.region !== undefined && d.region >= 0 ? [{ label: 'SHOW ON THE MAP', act: `goto:region:${d.region}`, ok: true, tip: `Goes to ${s.regions[d.region]?.name ?? 'the place'}.` }] : []),
      ...(doorOf[d.kind as string] ? [{ ...doorOf[d.kind as string], ok: true }] : []),
      (() => {
        const why = up ? whyNotSetAsideDirective(s) : notNow;
        const aside = (d as { asidePrice?: number }).asidePrice ?? d.price, next = (d as { asideNext?: number }).asideNext;
        return { label: 'SET IT ASIDE', act: 'cabinet:aside', ok: why === null, danger: true,
          tip: why ?? `Tells the cabinet it will not be done. Costs ${aside} of its trust at once${aside < d.price ? `, where letting it lapse would cost ${d.price}` : ''}${next !== undefined ? `. The next directive would then be set in ${turnToDate(next).label}` : ''}.` };
      })(),
    ],
  }] : [];
  const offices: PageRow[] = v.seats.map((seat) => ({
    nat: v!.nat, title: `${seat.name}  \u00B7  ${seat.minister.name}`,
    lines: [cap(seat.minister.plus), cap(seat.minister.minus)].filter(Boolean),
    buttons: seat.options.map((o) => ({
      label: o.name.toUpperCase(), act: `cabinet:appoint:${seat.id}:${o.id}`, ok: up && o.why === null,
      tip: !up ? notNow : o.why ?? `${(o as { wing?: string | null }).wing === 'hawk' ? 'A hawk. ' : (o as { wing?: string | null }).wing === 'dove' ? 'A dove. ' : ''}${cap(o.plus)}. ${cap(o.minus)}. The appointment costs ${v!.appointCost} political capital.`.replace(/\.\./g, '.'),
    })),
  }));
  const decrees: PageRow[] = v.tracks.map((t) => ({
    nat: v!.nat, title: `${t.name}  \u00B7  ${t.steps[t.at]?.name ?? ''}`,
    lines: [t.steps[t.at]?.text ?? ''].filter(Boolean),
    buttons: t.steps.map((st, i) => ({ st, i })).filter((x) => !x.st.on).map(({ st, i }) => ({
      label: st.name.toUpperCase(), act: `cabinet:decree:${t.id}:${i}`, ok: up && st.why === null,
      tip: !up ? notNow : st.why ?? `${st.text}${i > t.at && st.cost > 0 ? ` Costs ${st.cost} political capital.` : i < t.at ? ' Stepping down is free.' : ''}`,
    })),
  }));
  const falling = v.trust <= v.fallsAt;
  // (Version 60: the cabinet talks back.) Everything below is read with care: an older rules bundle has none of it.
  const x = v as typeof v & {
    wings?: { hawks: number; doves: number; lean: number; word: string; text: string; effects: string[] } | null;
    promise?: { town: string; bandName: string; left: number; progress: string; reward: string; back: number; region?: number } | null;
    promiseWhy?: string | null; kept?: number; broken?: number;
    head?: { general: number; name: string; rank: string; command: string; why: string; left: number; gain: number; cost: number; vindicated: number; wrong: number; loved: boolean; fought?: number; won?: number; battles?: { text: string }[] } | null;
    secure?: boolean;
    stoodBy?: { general: number; name: string; left: number } | null;
  };
  const wingOf = (m: { wing?: string | null }): string => (m.wing === 'hawk' ? ' (a hawk)' : m.wing === 'dove' ? ' (a dove)' : '');
  for (const seat of v.seats) {
    const row = offices[v.seats.indexOf(seat)];
    if (row) row.title = `${seat.name}  \u00B7  ${seat.minister.name}${wingOf(seat.minister as { wing?: string | null })}`;
  }
  // Call your shot: the player's word to the cabinet, or the towns he could give it for.
  let word: { heading: string; text: string; rows: PageRow[] } | null = null;
  try {
    if (x.promise) {
      const pw = up ? whyNotTakeBackPromise(s) : notNow;
      word = { heading: 'YOUR WORD TO THE CABINET', text: `Promises kept: ${x.kept ?? 0}. Broken: ${x.broken ?? 0}.`, rows: [{
        nat: v.nat, title: `${x.promise.town}  \u00B7  ${x.promise.left <= 1 ? 'due this month' : `${months(x.promise.left)} left`}`,
        lines: [`${x.promise.bandName}. ${x.promise.progress}`, `Kept: ${x.promise.reward}.`],
        buttons: [
          ...(x.promise.region !== undefined && x.promise.region >= 0 ? [{ label: 'SHOW ON THE MAP', act: `goto:region:${x.promise.region}`, ok: true, tip: 'Goes to the town you promised.' }] : []),
          { label: 'TAKE IT BACK', act: 'cabinet:takeback', ok: pw === null, danger: true, tip: pw ?? `You tell the cabinet it cannot be done. Costs ${x.promise.back} of its trust, half of what breaking your word would.` },
        ],
      }] };
    } else if (x.promiseWhy !== undefined) {
      const targets = x.promiseWhy === null ? promiseTargetsOf(s, 6) : [];
      word = { heading: 'CALL YOUR SHOT', text: x.promiseWhy ?? (targets.length ? `Give the cabinet your word that a town will be in your side's hands by a day you name. Keep it and its trust rises; break it and it remembers. Promises kept: ${x.kept ?? 0}. Broken: ${x.broken ?? 0}. Any other enemy town within reach can be promised from its own province panel.` : 'No enemy town is within reach of your ground or your troops to promise.'),
        rows: targets.map((t) => ({
          nat: t.holder, title: `${t.town}  \u00B7  ${s.nations[t.holder]?.name ?? t.holder}  \u00B7  odds ${t.odds >= 10 ? 'better than 10' : t.odds.toFixed(1)} to 1`,
          lines: [t.depth <= 1 ? 'Beside your ground or your troops.' : `${t.depth} provinces from your ground and your troops.`],
          buttons: t.terms.map((term) => ({ label: `IN ${term.months} MONTHS`, act: `cabinet:promise:${t.region}:${term.months}`, ok: up, tip: !up ? notNow : term.text })),
        })) };
    }
  } catch { word = null; }
  // The cabinet wants a head: a general it asks the player to dismiss.
  let head: { heading: string; text: string; rows: PageRow[] } | null = null;
  if (x.head) {
    const h = x.head;
    const sw = up ? whyNotStandByGeneral(s) : notNow;
    head = { heading: 'THE CABINET WANTS A HEAD', text: '', rows: [{
      nat: v.nat, title: `${h.rank} ${h.name}  \u00B7  ${h.left <= 1 ? 'answer this month' : `${months(h.left)} to answer`}`,
      lines: [h.why, h.command ? `He commands ${h.command}.${h.loved ? ' The army thinks well of him: his corps will take his going badly.' : ''}` : 'He holds no command.',
        // (Version 62) His record, and the battles the cabinet holds against him.
        h.fought !== undefined ? `His record: ${h.fought} battle${h.fought === 1 ? '' : 's'} fought, ${h.won ?? 0} won.` : '',
        ...(h.battles?.length ? ['What the cabinet holds against him:', ...h.battles.map((b) => `  ${b.text}`)] : []),
        'Unanswered, the cabinet takes it as a refusal.'].filter(Boolean),
      buttons: [
        { label: 'DISMISS HIM', act: `cabinet:sack:${h.general}`, ok: up, danger: true, tip: !up ? notNow : `The cabinet has its head: its trust rises ${h.gain}. He leaves the army for good.` },
        { label: 'STAND BY HIM', act: 'cabinet:standby', ok: sw === null, tip: sw ?? `You refuse. The cabinet's trust falls ${h.cost} at once, and his next battle settles it: won, its trust rises ${h.vindicated} and he is vindicated for the rest of the war; lost, it falls ${h.wrong} more.` },
      ],
    }] };
  } else if (x.stoodBy) {
    head = { heading: 'THE CABINET WANTS A HEAD', text: `You stood by ${x.stoodBy.name}. His next battle settles it${x.stoodBy.left > 0 ? `, within ${months(x.stoodBy.left)}` : ''}.`, rows: [] };
  }
  const wings = x.wings ? { heading: 'HAWKS AND DOVES', text: [`${x.wings.hawks} hawk${x.wings.hawks === 1 ? '' : 's'} and ${x.wings.doves} dove${x.wings.doves === 1 ? '' : 's'} at the table: ${x.wings.word.toLowerCase()}. ${x.wings.text}`, ...x.wings.effects].join('\n'), rows: [] as PageRow[] } : null;
  // (Version 62) Four pages, so that the cabinet's business is all on the first: the directive, a question about a
  // general, and the player's own promise; then the ministers, the decrees, and the minutes.
  const filled = v.seats.filter((seat) => seat.minister.id !== 'caretaker').length, inForce = v.tracks.filter((t) => t.at > 0).length;
  const tabs: { id: typeof cabinetTab; label: string; tip: string }[] = [
    { id: 'now', label: `BUSINESS${x.head ? '  \u00B7  A QUESTION' : d && d.left <= 2 ? '  \u00B7  DUE' : ''}`, tip: 'The directive, a general the cabinet asks about, and your own word to it.' },
    { id: 'table', label: `MINISTERS  \u00B7  ${filled} OF ${v.seats.length}`, tip: 'The four offices, who holds them, and the hawks and doves at the table.' },
    { id: 'decrees', label: `DECREES${inForce ? `  \u00B7  ${inForce} IN FORCE` : ''}`, tip: 'The measures your government has decreed, and the next step of each.' },
    { id: 'minutes', label: 'MINUTES', tip: "What moved the cabinet's trust, and what it has minuted." },
  ];
  const comes = { heading: 'WHAT IT ALL COMES TO', text: v.sums.length ? v.sums.join('  \u00B7  ') : 'Nothing either way.', rows: [] as PageRow[] };
  const shown = cabinetTab === 'table' ? [
    { heading: 'THE FOUR OFFICES', text: `A new minister costs ${v.appointCost} political capital. Each brings something and costs something.`, rows: offices },
    ...(wings ? [wings] : []), comes,
  ] : cabinetTab === 'decrees' ? [
    { heading: 'DECREES', text: 'One step up at a time, for political capital. A step down is free.', rows: decrees }, comes,
  ] : cabinetTab === 'minutes' ? [
    { heading: "WHAT MOVED THE CABINET'S TRUST", text: v.moved.length ? v.moved.map((m) => { const x = Math.round(m.amount * 10) / 10; return `${m.label} ${x > 0 ? '+' : x < 0 ? '\u2212' : ''}${Math.abs(x).toFixed(1)}`; }).join('  \u00B7  ') : 'Nothing since it last read the news.', rows: [] as PageRow[] },
    { heading: 'MINUTES', text: v.log.length ? v.log.slice(-12).reverse().map((l) => `${turnToDate(l.turn).label}: ${l.text}`).join('\n') : 'Nothing minuted yet.', rows: [] as PageRow[] },
  ] : [
    { heading: 'THE DIRECTIVE', text: d ? '' : `No directive stands. ${v.nextIn > 0 ? `The cabinet sets the next in ${months(v.nextIn)}.` : 'The cabinet is weighing the next.'}`, rows: directive },
    ...(head ? [head] : []),
    ...(word ? [word] : []),
  ];
  const secure = !!x.secure;
  const standing = secure && falling
    ? `The cabinet has no trust left in you. Your office is secure, so it cannot bring you down, but it still withholds. ${(v as { withheld?: string | null }).withheld ?? ''}`
    : secure ? `With no news the cabinet's trust drifts back toward ${Math.round(v.rest)}. Your office is secure: the cabinet cannot fall.`
      : falling ? `The cabinet's trust is at ${v.fallsAt} or under: if it stays there for ${months(v.crisisMonths)} running the cabinet falls (it has been there for ${months(v.low)}).`
        : `With no news the cabinet's trust drifts back toward ${Math.round(v.rest)}. At ${v.fallsAt} or under for ${months(v.crisisMonths)} running, the cabinet falls.`;
  return {
    id: 'cabinet', title: 'THE CABINET',
    // (the headline is one short line: the screen cuts a long one off. Trust is shown rounded down, as the cabinet reckons it.)
    headline: `Trust ${Math.floor(v.trust)} of 100  \u00B7  ${v.trustWord}`,
    note: `${v.form.name}${(v as { since?: number }).since !== undefined ? `, in office since ${turnToDate((v as { since?: number }).since!).label}` : ''}. Political capital ${Math.floor(v.capital)} of ${v.capitalMost}, +${v.capitalMonth.toFixed(1)} a month. ${(v as { doubts?: boolean }).doubts && !(secure && falling) ? `THE CABINET DOUBTS YOU. ${(v as { withheld?: string | null }).withheld ?? ''} ` : ''}${cabinetTab === 'now' ? `${v.form.blurb} ` : ''}${standing} Directives carried out: ${v.done}. Missed or set aside: ${v.missed}.`,
    top: [
      ...tabs.map((t) => ({ label: t.label, act: `cabinet:tab:${t.id}`, ok: t.id !== cabinetTab, tip: t.id === cabinetTab ? 'This page is open.' : t.tip })),
      secure
        ? { label: 'YOUR OFFICE IS SECURE', act: 'cabinet:office:fall', ok: true, tip: 'The cabinet never falls and you are never turned out of office, though a cabinet that doubts you still holds back money and political capital. Press to let it bring you down again: a cabinet left with no trust in you for months running then falls.' }
        : { label: 'YOU CAN BE BROUGHT DOWN', act: 'cabinet:office:secure', ok: true, tip: `A cabinet left with no trust in you for ${months(v.crisisMonths)} running falls. Press to make your office secure: the cabinet, its ministers, directives and trust all work as they do, and it still withholds when it doubts you, but it never falls.` },
      { label: 'PLAY WITHOUT THE CABINET', act: 'cabinet:switch:off', ok: true, danger: true, tip: 'Switches the war cabinet off: no ministers, decrees, trust or directives, and nothing they moved is moved. What stands open is settled first, each at its usual price, and you are shown the bill before it is done. You can switch it on again in any month, from MENU, OPTIONS.' },
    ],
    sections: shown,
  };
}

/** (Version 62) The reserve of men as a sum, and the player's two orders over the call-up. */
function menPage(s: Game): Page | null {
  let m: ReturnType<typeof manpowerOf> = null;
  try { m = manpowerOf(s); } catch { return null; }
  if (!m || !s.human) return null;
  const up = humanUp(s) && !onEve(s);
  const short = (n: number): string => (Math.abs(n) >= 1e6 ? `${(n / 1e6).toFixed(Math.abs(n) >= 1e7 ? 0 : 1)} million` : Math.round(n).toLocaleString('en'));
  // (The headline and THE COUNT, for a nation with a scale of its own, say its men to the thousand, as line 14 and the
  // class line beside them do: the UI director's read of 26 November 2026, point 1. Every other nation's page is as it was.)
  const count = (n: number): string => (menScale(s.human!) !== null && Math.abs(n) < 1e6 ? men1000(n) : short(n));
  const x = m as typeof m & { came?: number; gap?: number; start: number; drawn: number; classMen: number; men: number; line: string; word: string };
  const start = Math.round(x.men - (x.came ?? 0) + x.drawn);
  const c = callUpOf(s);
  const rows: PageRow[] = [];
  if (c) {
    const e = c.early;
    rows.push({ nat: s.human, title: 'The next class, early', lines: [e.text, e.why ?? ''].filter(Boolean),
      buttons: [{ label: 'CALL THEM UP NOW', act: 'men:early', ok: !e.why, danger: true, tip: e.why ?? `About ${short(e.men)} men join the reserve at once, ${e.months === 1 ? 'a month' : `${e.months} months`} of classes together. No class then comes of age for ${e.gap === 1 ? 'a month' : `${e.gap} months`}. They are the same men, sooner. It cannot be undone, and you are asked twice.` }] });
    if (c.callUp) {
      rows.push({ nat: s.human, title: `The standing call-up${c.callUp.held ? '  \u00B7  held' : ''}`, lines: [c.callUp.text, c.callUp.held && c.callUp.drafts > 0 ? `Going to the corps in the field while it is held: up to ${short(c.callUp.drafts)} men a month.` : ''].filter(Boolean),
        buttons: [{ label: c.callUp.held ? 'LET IT RUN' : 'HOLD IT', act: `men:hold:${c.callUp.held ? 0 : 1}`, ok: up, tip: up ? (c.callUp.held ? 'New corps are raised from the reserve again, from next month.' : 'No new corps are raised from the reserve: the men stay for the corps in the field. It takes hold from next month.') : 'It is not your month.' }] });
    }
  }
  // (Release 2, wider.ts) More of the country's people than the yearly classes bring. No row with that switch off, nor for a great power.
  const w = widerView(s);
  if (w) {
    const t = widerWords(w), why = up ? w.why : 'It is not your month.', could = !w.why || w.wants === 'capital';
    rows.push({ nat: s.human, title: 'A wider call-up', lines: [could ? `${t.brings} ${t.costs}` : '', t.gone ?? '', why ?? ''].filter(Boolean),
      buttons: [{ label: 'CALL UP MORE', act: 'men:wider', ok: !why, danger: true, tip: why ?? `${t.brings} ${t.costs} The next such call can go out ${WIDER.gap} months after. It cannot be undone, and you are asked twice.` }] });
  }
  return {
    id: 'men', title: 'THE RESERVE OF MEN',
    headline: `${count(x.men)} men in reserve  \u00B7  ${x.word}`,
    note: `${x.line}${(x.gap ?? 0) > 0 ? ` A class was called up early: none comes of age for ${x.gap} more month${x.gap === 1 ? '' : 's'}.` : ''}`,
    top: [],
    sections: [
      { heading: 'THE COUNT', text: [`At the start: ${count(start)}`, `Come of age since: +${count(x.came ?? 0)}`, `Called up so far: \u2212${count(x.drawn)}`, `In reserve today: ${count(x.men)}`, `Come of age each month: +${count(x.classMen)}`].join('\n'), rows: [] },
      ...(rows.length ? [{ heading: 'YOUR SAY OVER THE CALL-UP', text: '', rows }] : []),
    ],
  };
}

/**
 * (Version 64) The card that folds two worn corps into one: every pair that can be folded, either way round, and
 * what each makes of them. Nothing is done until one of its buttons is pressed.
 */
function foldPage(s: Game, reg: number): Page | null {
  const r = s.regions[reg];
  if (!r || !s.human) return null;
  let vs: ReturnType<typeof foldChoicesAt> = [];
  try { vs = foldChoicesAt(s, reg); } catch { vs = []; }
  const pct = (x: number): string => `${Math.round(x * 100)}%`;
  // (Each corps' men and the cadre's price at the nation's own scale, from fold.ts as the page says them: the UI director's second read of 26 November 2026, 03:16Z, point 1.)
  const fw = foldCardWords(s.human);
  const corpsOfId = (id: number): Corps | undefined => s.corps.find((c) => c.id === id);
  const pairs = new Map<string, typeof vs>();
  for (const v of vs) { const k = [v.keep, v.gone].sort((a, b) => a - b).join(':'); (pairs.get(k) ?? pairs.set(k, []).get(k)!).push(v); }
  const sections = [...pairs.values()].map((p) => {
    const a = corpsOfId(p[0].keep), b = corpsOfId(p[0].gone);
    return {
      heading: a && b ? `${a.name.toUpperCase()} AND ${b.name.toUpperCase()}` : 'TWO CORPS', text: a && b ? `${a.name}: ${fw.men(a)}, ${pct(fw.share(a.str, a))} of its strength. ${b.name}: ${fw.men(b)}, ${pct(fw.share(b.str, b))}.` : '',
      rows: p.map((v): PageRow => { const w = foldCardLines(s, s.human!, v); return {
        nat: s.human!, title: `Keep ${v.keepName}`,
        lines: [
          // (The men, the kept unit's noun and the men sent back from fold.ts foldCardLines, as the page says them: the UI director's seventh read of 26 November 2026, point 1.)
          `${upFirst(w.men)} ${w.one} at ${pct(fw.share(v.str, corpsOfId(v.keep)))} of its strength, ${grade(v.xp).toLowerCase()}.`,
          v.general ? `${v.general} commands${v.stepsDown ? `; ${v.stepsDown} goes to the list of generals waiting for a corps` : ''}.` : 'No general commands it.',
          // (The men in words from fold.ts foldWords, as the news and the page say them: the UI director's point 4 of 26 November 2026.)
          w.over ?? '',
          v.works !== undefined ? `It takes over the fieldworks ${v.goneName} stands in.` : '',
          `${v.goneName} goes home as a cadre: it can be raised again from the arsenal for ${fw.cadre(v, shown(v.cadreCost).toLocaleString('en'))}, in ${fw.months(v.cadreMonths, `${v.cadreMonths} month${v.cadreMonths === 1 ? '' : 's'}`)}.`,
          v.why ?? '',
        ].filter(Boolean),
        buttons: [{ label: `FOLD INTO ${v.keepName.toUpperCase()}`, act: `fold:${v.keep}:${v.gone}`, ok: !v.why, danger: true, tip: v.why ?? `${v.keepName} takes in the men of ${v.goneName}. It cannot be undone.` }],
      }; }),
    };
  });
  return {
    id: `fold:${reg}`, title: 'FOLD TWO WORN CORPS INTO ONE', headline: `The army at ${r.name}  \u00B7  ${turnToDate(s.turn).label}`,
    note: `Two corps of the same kind, both under ${Math.round(MANPOWER.fold.worn * 100)}% of their strength, can be made into one that can fight. The corps that is kept loses a little of its order while the men shake down together, and has the fewer moves of the two left this month. The other leaves the map with its name, its record and its honours, and waits in the arsenal to be raised again at ${Math.round(MANPOWER.fold.price * 100)}% of the price of a new corps.`,
    top: [],
    sections: sections.length ? sections : [{ heading: 'NOTHING TO FOLD', text: 'No two corps here can be folded together this month.', rows: [] }],
  };
}

/** What kind of picture a raid's target wants: the thing the bombs are meant for. */
function raidSort(s: Game, kind: string, target: number): string {
  if (kind === 'fleet' || kind === 'strike') return 'fleet';
  if (kind === 'harbour') return 'harbour';
  if (kind === 'superiority' || kind === 'airfield') return 'airfield';
  if (kind === 'ground') return 'troops';
  if (kind === 'line') return 'works';
  if (kind === 'town') return 'town';
  return (s.regions[target]?.fac ?? 0) > 0 ? 'factories' : 'rail';
}

/**
 * (Brian's ask of 15 November 2026, ruling 54.) A raid being planned, as a card: the target and the others in reach,
 * every air group as a seat with its aircraft and its readiness, and the forecast as numbers for bars. All of it is
 * the rules' own preview of the raid: nothing is reckoned here. (Morale comes when the rules have it.)
 */
function raidCardOf(s: Game, kind: string, target: number, picked: number[]) {
  try {
    const k = kind as RaidKind;
    const p: RaidPlan = weighRaid(s, k, target, picked);
    const me = s.human ?? '';
    const sea = kind === 'fleet' || kind === 'strike';
    const link = (t: number, list: number[]): string => `open:plan:${kind}:${t}:${list.join('.')}`;
    // (Ruling 107(d), the art director's brief of 16 November.) A bombing raid is weighed by day and by night, side
    // by side: the rules' own two forecasts for the same groups. Fighters asked for go by day and stay at home by
    // night, so every link on the night card carries them still and a change of mind drops nobody.
    const dn = kind === 'bomb' || kind === 'night' ? (() => { try { return weighDayNight(s, k, target, picked); } catch { return null; } })() : null;
    const keep = (list: number[]): number[] => (dn && kind === 'night' ? [...list, ...dn.home.filter((id) => !list.includes(id))] : list);
    const carry = keep(p.picked);
    const picture = (t: number, holder: string): string => `Target:${raidSort(s, kind, t)}:${sea ? -1 : t}:${holder || 'X'}`;
    // (The art director's defences brief: a place's anti-aircraft guns, 0 to 3, which the rules never hide; -1 for a
    // target that is not a place.)
    // (The art director's round 38: the guns round a place take part in the bombing of its industry, its town and its
    // harbour, by day or by night. In any other raid they take none, and the targets carry no pips.)
    // (Fog on raids, airfog.ts with its switch on: a place out of sight shows the guns last seen, and none where never seen.)
    const gunsOf = (t: number): number => (sea || !s.regions[t] || !['bomb', 'night', 'town', 'harbour'].includes(kind) ? -1 : raidFogOn(s) && me ? ((k) => (k.live ? gunsRound(s, t) : k.guns))(skyKnown(s, me, t)) : gunsRound(s, t));
    const stops = raidStopsFor(s, k, -1);
    const here = stops.find((t) => t.id === target);
    const lead = p.seats.find((x) => x.picked && x.kind !== 'ftr') ?? p.seats.find((x) => x.picked);
    // (The art director's round 32: a fleet is titled by its sea, "Western Approaches", and whose ships they are
    // goes on the line below; every other target is titled by its own name.)
    const titled = (t: { name: string; zone?: number } | undefined, fallback: string): { title: string; who: string } => {
      const name = t?.name ?? fallback;
      if (kind !== 'fleet') return { title: name, who: '' };
      const sea = (s.seas[t?.zone ?? -1]?.name ?? '').replace(/^the /i, '');
      // ("Japanese ships in the Coral Sea", "... off the Azores", "... in Hudson Bay": the sea words' where forms.)
      const cut = name.search(/ (?:in|off) /);
      return { title: sea || name, who: cut > 0 ? name.slice(0, cut) : name };
    };
    // (The sky over the target, weather.ts: "Cloud over Hamburg: ...", and after it the forecast's own sentence, where there is one.)
    const overcast = p.sky?.startsWith('Cloud') ? p.sky.match(/(Your (?:good|fair) forecast .+)$/)?.[1] ?? p.sky : '';
    const bomb = (kind === 'bomb' || kind === 'night') && !!s.human && (() => { try { return atomArmedAt(s, s.human!) === target; } catch { return false; } })();
    const card = {
      kind, kindLabel: raidKindRows(s).find((x) => x.key === kind)?.label ?? '', why: p.why ?? '',
      target: { id: target, name: here?.name ?? p.place, km: Math.round(here?.km ?? 0), holder: here?.holder ?? '', sort: raidSort(s, kind, target), act: '', now: true, picture: picture(target, here?.holder ?? ''), ...titled(here, p.place) },
      // (about twenty words of prose on the card at most: the first sentence of what a hit would do; the rest is on the pointer)
      // (Release 2, wxstations.ts: under cloud that line is the sky's, or what the forecast saves; the whole of it is on the pointer.)
      what: here?.what ?? '', effect: p.why ? '' : overcast && !bomb ? overcast : bomb ? p.effects[0] ?? '' : ((t: string): string => { const i = t.indexOf('. '); return i > 0 && t.length > 90 ? t.slice(0, i + 1) : t; })(p.effects[0] ?? ''),
      // (Release 1.5.2: a fight for the sky sent with too few fighters to hold one says so, after what the fight should do.)
      effects: p.why ? '' : [overcast ? p.sky! : '', ...p.effects, p.tooFew ?? ''].filter(Boolean).join(' '),
      // (Release 2, atom.ts; the UI director under ruling 134(f).) A raid that carries the atomic bomb: its one line in
      // full in place of the output, railway and city rows; BACK, the safe answer, is lit and takes Enter and Esc; the
      // raid itself takes a click only.
      bomb, back: bomb ? { label: 'BACK', act: 'atom:back', ok: true, tip: 'The bomb stays in hand, and no raid carries it.' } : null,
      // (The art director's card: up to three boxes, each one number and a few words on what a hit does. The rules
      // give these as sentences today, so the figures are read out of the rules' own words; a sentence that fits
      // none of these gets no box, and the whole of it is on the pointer.)
      hits: p.why ? [] : ((all: string): { n: string; words: string }[] => {
        const out: { n: string; words: string }[] = [];
        const take = (re: RegExp, n: (m: RegExpMatchArray) => string, words: string | ((m: RegExpMatchArray) => string)): void => {
          const m = all.match(re);
          if (m && out.length < 3) out.push({ n: n(m), words: typeof words === 'string' ? words : words(m) });
        };
        take(/stop about (\d+(?:\.\d+)?)% of [^.]*output/, (m) => `\u2212${m[1]}%`, 'output, for a month');
        take(/(\d+)% chance of cutting the railway/, (m) => `${m[1]}%`, 'chance the railway is cut');
        take(/(\d+)% chance of wrecking a factory/, (m) => `${m[1]}%`, 'chance a factory is wrecked');
        take(/lose about (\d+)% of their organisation/, (m) => `\u2212${m[1]}%`, 'of the troops\' organisation');
        take(/break down about (\d+)% of the works/, (m) => `\u2212${m[1]}%`, 'of the town\'s works');
        take(/(\d+)% of the town guard/, (m) => `\u2212${m[1]}%`, 'of the town guard');
        take(/Fighter odds (\d+(?:\.\d+)?) to 1/, (m) => `${m[1]} to 1`, 'fighter odds going in');
        // (1.5.2, the UI director 04:55Z and 05:38Z: the box says what winning a sky takes, both figures, never a bare
        // multiple; figure and words read on as one sentence, and "of yours" keeps the 50 from reading as the defenders'.)
        take(/with (\d+(?:\.\d+)?) times what the defender/, (m) => `${m[1]} to 1`, `against the defenders' fighters wins the sky, with ${AIR.sky.least} of yours still over the target at the end`);
        take(/lose up to (\d+)% of their number/, (m) => `${m[1]}%`, 'of warships caught, at most');
        take(/About (\d+(?:\.\d+)?) bombs and torpedoes should hit/, (m) => m[1], 'bombs and torpedoes should hit');
        take(/chance of (\d+)% for (an? [a-z ]+?)[.,]/, (m) => `${m[1]}%`, (m) => `chance ${m[2]} goes down`);
        take(/takes? about (\d+(?:\.\d+)?) months? off/, (m) => `\u2212${m[1]}`, 'months of fieldworks');
        return out;
      })(p.effects.join(' ')),
      from: lead?.baseName ?? '', holderName: s.nations[here?.holder ?? '']?.name ?? '', inReach: stops.length,
      allAct: `open:raid:${kind}`, otherAct: 'open:raids',
      strip: stops.slice(0, 10).map((t) => {
        // (the same groups against the next target where they can fly it; the rules' own pick where they cannot)
        let q = weighRaid(s, k, t.id, p.picked);
        if (q.why || !q.picked.length) q = weighRaid(s, k, t.id);
        return { id: t.id, name: t.name, km: Math.round(t.km), holder: t.holder, sort: raidSort(s, kind, t.id), act: link(t.id, keep(q.picked)), now: t.id === target, picture: picture(t.id, t.holder), guns: gunsOf(t.id), ...titled(t, t.name) };
      }),
      seats: p.seats.map((x) => {
        // (by night: an escort that was picked stays on the card and stays at home; one that could join by day says so)
        const stays = !!dn && kind === 'night' && dn.home.includes(x.id);
        const dayOnly = !!dn && kind === 'night' && !stays && dn.barred.includes(x.id);
        // (A carrier wing whose fleet's station is out of reach of the target has no distance to fly, which the rules
        // give as Infinity: it has no km, its distance in words is 'Out of reach', and its reason says why. Findings 9
        // and 34 of 1.5.1; the UI director's words of 05:10Z.)
        const out = !Number.isFinite(x.km);
        return {
          id: x.id, name: x.name, kind: x.kind, aircraft: Math.round(x.aircraft), base: x.baseName, afloat: x.ship >= 0, ...(out ? {} : { km: Math.round(x.km) }), ready: x.ready,
          far: out ? 'Out of reach' : `${Math.round(x.km).toLocaleString('en-US')} km`,
          picked: x.picked || stays, locked: x.locked, lead: !!lead && x.id === lead.id, why: stays ? '' : dayOnly ? 'No escort by night' : out && x.why ? 'Its aircraft cannot reach it from the fleet\'s station.' : x.why ?? '', note: x.note, nat: me,
          stays, dayOnly,
          act: stays ? link(target, carry.filter((id) => id !== x.id)) : x.why ? '' : x.picked ? link(target, carry.filter((id) => id !== x.id)) : link(target, [...carry, x.id]),
        };
      }),
      ways: dn ? ((): unknown => {
        // (a line that one column has, the other prints too, dim, with its own figure: the rules' own since 82.2)
        const one = (w: RaidWay) => ({
          label: w.label, night: w.kind === 'night', chosen: w.kind === kind,
          why: w.why ? `Cannot fly ${w.kind === 'night' ? 'by night' : 'by day'}: ${w.why.charAt(0).toLowerCase()}${w.why.slice(1)}` : '',
          success: w.success, verdict: w.verdict, lost: w.lost, lostShare: w.bomberLoss, fightersLost: w.fightersLost, fighterShare: w.fighterLoss,
          hits: w.why ? [] : w.hits.map((h) => ({ n: h.n, words: h.words, dim: !!h.dim })),
          // (the guns' part: the line under the bombers lost, and the note on the WHAT A HIT DOES line; the 3D card's
          // column is narrower than the browser's, so the note stops at the figure)
          toGuns: w.toGuns, gunsWords: w.gunsWords, stopNote: w.stopNote.replace(/ of the bombing$/, ''),
          foot: w.foot, ...(w.band ? { band: w.band } : {}),
          act: w.kind === kind ? '' : `open:plan:${w.kind}:${target}:${carry.join('.')}`,
          tip: w.kind === kind ? `The raid is planned ${w.kind === 'night' ? 'by night' : 'by day'}.` : `Plan it ${w.kind === 'night' ? 'by night' : 'by day'} instead. Nobody you picked is dropped.`,
        });
        const foes = Math.round(dn.foes);
        // (Fog on raids, airfog.ts with its switch on: out of sight the fighters are those known for sure, with more
        // perhaps behind them, and the guns as last seen, or not known.)
        const hid = !!dn.fog && !dn.fog.live;
        // (The guns, her 20:08Z marks, items 7, 8, 11 and 12 as mended at 20:12Z: the tail holds about 25 characters, so
        // the card's sentence goes in the tip, ahead of the tip as it was; a bare target says its guns as none built.)
        const unknown = hid && dn.gunsKnown === false, when = hid && !unknown ? seenAgo(dn.fog!.ago) : '';
        const S = standingGuns().toLocaleString('en-US'), each = 'Each level stops a share of the bombing and brings down more bombers.';
        const gunsTip = hid && !unknown && dn.guns <= 0 ? `${noneSeen(dn.fog!.ago)} ${each}`
          : dn.gunsCount === dn.gunsLabel ? `${dn.gunsLabel} ${each}` : `${dn.gunsCount} ${dn.gunsLabel}. ${each}`;
        return {
          label: 'THE FORECAST  \u00B7  BY DAY OR BY NIGHT', bombers: Math.round(dn.bombers),
          foes: hid && foes <= 0 ? 'Unknown' : foes > 0 ? `${foes.toLocaleString('en-US')}` : 'No', foesWords: hid ? (foes > 0 ? 'enemy fighters known in reach, more may come' : 'fighters in reach: not scouted') : foes > 0 ? 'enemy fighters in reach' : 'fighters in reach',
          // (the guns round the target, common to both ways: the level for the pips, and Brian's own words for them; the
          // tail short, the built guns' count in the tip with the light guns every target has named apart)
          guns: dn.guns, gunsFigure: unknown ? 'Unknown' : dn.guns > 0 ? `Level ${dn.guns}` : 'No', gunsNoun: unknown || dn.guns > 0 ? 'AA guns' : 'AA guns built',
          // (City defences, the switch on, the raid planned by night: the UI director, 26 Nov 2026, 03:34Z, 03:36Z and
          // 03:53Z. No still can read a tip, so where the target has searchlights the tail says their level. In sight
          // they stand in place of the standing guns' words, which the tip already says, on a bare target too: the tail
          // holds about 25 characters. Under fog both stay, since the hedge must stand beside the figure: "seen two
          // months ago" or "not scouted", then the lights, which are read as they truly are in every state of the fog
          // (the design director, 25 Nov 2026 19:44Z) and take no hedge. By day, with no lights and with the switch
          // off, lightsAt reads none and the tail is as it was.)
          gunsTail: ((hedge: string, lights: string): string => (hedge && lights ? `${hedge} ${lights}` : hedge || lights || (dn.guns > 0 ? `\u00B7 and ${S} light` : `\u00B7 only ${S} light`)))(
            unknown ? `\u00B7 ${dn.gunsTail}` : when ? `\u00B7 ${when}` : '',
            kind === 'night' && lightsAt(s, target) > 0 ? `\u00B7 searchlights level ${lightsAt(s, target)}` : ''), gunsTip,
          day: one(dn.day), night: one(dn.night),
          // (new for the 3D card to draw, where it will: what the side knows, a line each, and the band)
          ...(dn.fog ? { fog: { live: dn.fog.live, fighters: dn.fog.fighters, guns: dn.fog.guns, damage: dn.fog.damage, band: dn.fog.band } } : {}),
        };
      })() : null,
      success: p.success, verdict: p.verdict, bombers: Math.round(p.bombers), bomberLoss: Math.round(p.bomberLossN), bomberShare: p.bomberLoss,
      fighters: Math.round(p.fighters), fighterLoss: Math.round(p.fighterLossN), foeLoss: Math.round(p.foeLossN),
      meets: p.meets.map((m) => ({ nat: m.nat, name: m.name, base: m.baseName, ftr: Math.round(m.ftr), able: Math.round(m.able) })),
      massed: p.massed, offPatrol: p.offPatrol,
      // (Fog on raids: the ticket opens with what the side knows of the target and the forecast's band.)
      ticket: [...(p.fog && !p.why ? [p.fog.fighters, p.fog.guns, p.fog.damage, p.fog.band].filter(Boolean) : []), ...p.lines.map((l) => `${l.label}: ${l.value}${l.effect ? ` (${l.effect})` : ''}`)].join('\n'),
      // (new for the 3D card to draw, where it will: the same, as fields, with the band's two ends)
      ...(p.fog && !p.why ? { fog: { live: p.fog.live, scouted: p.fog.scouted, ago: p.fog.ago, fighters: p.fog.fighters, guns: p.fog.guns, damage: p.fog.damage, band: p.fog.band, loss: p.fog.loss, success: p.fog.success } } : {}),
      // (Release 2; the UI director, 24 Nov 2026, on the air thread's words.) The fighters at the raid's height and which side's
      // aircraft are stronger (fighters.ts raidCardLines, under its switch or Units decide), and, under Units decide where
      // both sides' hours are read, the pilots' training. Each '' where the rules give none; the card leaves an empty one out.
      types: p.why ? '' : p.fighterTypes?.types ?? '', typesEdge: p.why ? '' : p.fighterTypes?.edge ?? '',
      pilots: p.why ? '' : (p.fighterTypes as { pilots?: string } | undefined)?.pilots ?? '', typesTip: p.why || !p.fighterTypes ? '' : FIGHTERS.words.tooltip,
      // (any raid: the guns' part of the bombers lost, for the one line under them on the single forecast; a strike on ships
      // names the ships' guns, each share by its own name: airwar.ts gunsOfThem)
      gunsWords: p.why || p.bombers <= 0 ? '' : gunsOfThem(p.guns), toGuns: p.why || p.bombers <= 0 ? '' : `about ${Math.round(p.guns.lossN).toLocaleString('en-US')}`,
      // (Release 2, a raid on troops with the strafers' rule on; the UI director's words of 15:04Z. New for the 3D card to
      // draw, where it will, at the foot of the raid's forces: the heading, the muted line once and the groups a row each,
      // or the line for none in place of both ('' in note). No colour. Absent with the switch off, and on any other raid.)
      ...(p.strafe && !p.why ? { strafe: { heading: p.strafe.heading, note: p.strafe.note, names: [...p.strafe.names], none: p.strafe.none } } : {}),
      fly: { label: dn ? (kind === 'night' ? 'FLY THE RAID BY NIGHT' : 'FLY THE RAID BY DAY') : 'FLY THE RAID', act: `raid:${kind}:${target}:${p.picked.join('.')}`, ok: humanUp(s) && !onEve(s) && !p.why, tip: p.why ?? 'Flown at once. Every group that goes is away for the rest of the month.' },
    };
    // (the same round: the one line of prose is dropped when it only repeats a lone box)
    if (card.hits.length === 1 && card.effect.includes(` ${card.hits[0].n.replace(/[^0-9.]/g, '')}`)) card.effect = '';
    return card;
  } catch { return null; }
}

function page(id: string, region = -1) {
  const s = game();
  const part = id.split(':');
  const p = id === 'repairs' ? repairsPage(s) : id === 'lorries' ? lorriesPage(s) : id === 'atom' ? atomPage(s) : id === 'staff' ? staffPage(s) : id === 'cabinet' ? cabinetPage(s) : id === 'men' ? menPage(s) : id === 'trade' ? tradePage(s) : id === 'towns' ? townsPage(s) : id === 'home' ? homePage(s) : part[0] === 'town' ? townPage(s, Number(part[1]))
    : id === 'spies' ? spiesPage(s, region) : id === 'spyreport' ? spyReportPage(s) : id === 'crossings' ? crossingsPage(s) : id === 'lastact' ? lastActPage(s) : id === 'forces' ? forcesPage(s) : id === 'reports' ? reportsPage(s) : id === 'diary' ? diaryPage(s) : part[0] === 'battle' ? battleReportPage(s, Number(part[1])) : id === 'goals' ? goalsPage(s) : id === 'heroes' ? heroesPage(s) : part[0] === 'fleet' ? fleetPage(s, Number(part[1])) : part[0] === 'fleetattack' ? fleetAttackPage(s, Number(part[1]), Number(part[2])) : part[0] === 'shell' ? shellPage(s, Number(part[1]), Number(part[2]))
    : airPage(s, id, region) ? airPage(s, id, region)
    : id === 'airfield' ? airfieldPage(s, region)
    : part[0] === 'raid' ? raidPage(s, part[1] as AirMission, Number(part[2]))
    : part[0] === 'rebase' ? rebasePage(s, Number(part[1])) : part[0] === 'fold' ? foldPage(s, Number(part[1]))
    : id === 'offers' ? offersPage(s) : id === 'abroad' ? abroadPage(s) : id === 'peace' ? peacePage(s) : id === 'patience' ? patiencePage(s) : id === 'south' ? southPage(s) : id === 'occupied' ? occupiedPage(s, humanUp(s) && !onEve(s)) : id === 'weather' ? weatherPage(s, humanUp(s) && !onEve(s)) : id === 'bread' ? breadPage(s, humanUp(s) && !onEve(s)) : null;
  // (Release 2, atom.ts) THE ATOMIC PROJECT opened with a bomb in hand: the chip under END THE MONTH has done its work.
  if (p && id === 'atom' && s.human) { const a = s.nations[s.human]?.atom; if (a && (a.bombs ?? 0) > 0) a.seen = s.turn; }
  // An air group's row carries a large picture of its own machine, wherever the row is of an air group by name:
  // the fighter, or the bomber where the group is mostly bombers. (The fine model of an aircraft is seen here.)
  if (p) {
    for (const section of p.sections) {
      for (const row of section.rows as PageRow[]) {
        if (row.picture || !row.nat) continue;
        const f = s.airFleets.find((x) => x.name === row.title && x.nat === row.nat);
        if (f) row.picture = `${f.bmr > f.ftr ? 'air:bmr' : 'air:ftr'}:${f.nat}`;
      }
    }
  }
  // (Version 66) A room that belongs to a desk the staff runs says so at its head, with the staff's line for the month
  // and a way to take the desk back; one the player runs offers, at its head, to hand it over.
  const desk = p ? deskOfPage(id) : null;
  if (p && desk) {
    const bar = deskBar(s, desk, id.split(':')[0] === 'fleet' ? s.fleets.find((x) => x.id === Number(id.split(':')[1]))?.name ?? '' : '');
    if (bar) {
      p.note = bar.staff ? `${bar.line}${p.note ? `  ${p.note}` : ''}` : p.note;
      p.top = [...p.top, { label: bar.label, act: bar.act, ok: true, tip: bar.tip }];
    }
  }
  // (Ruling 54.) A raid being planned is set out as a card: the words give way to it, and the whole list of
  // targets stays one button away.
  const card = p && part[0] === 'plan' ? raidCardOf(s, part[1], Number(part[2]), (part[3] ?? '').split('.').filter(Boolean).map(Number).filter((n) => Number.isFinite(n))) : null;
  if (p && card) {
    return { ok: true, ...p, headline: '', note: '', top: [], card };
  }
  // (Rules 84.3.3, trap 1.) The card that opens a war played from its first month has no month of reports behind it:
  // the page is the card alone, for lesson 1 to lie on.
  if (!p && id === 'reports' && lastCard?.opening) {
    try { return { ok: true, id: 'reports', title: `THE MONTH'S REPORT  \u00B7  ${lastCard.date.toUpperCase()}`, headline: '', note: '', top: [], sections: [], month: monthShown(s, lastCard) }; } catch { /* no card, then */ }
  }
  // (Ruling 64.) The month's report is one card: the page's own lists stay behind it for a game with none.
  if (p && id === 'reports' && lastCard) {
    try { return { ok: true, ...p, month: monthShown(s, lastCard) }; } catch { /* the page as it was */ }
  }
  return p ? { ok: true, ...p } : { ok: false };
}

// ---- How deep the player plays (Version 66) ----------------------------------------------------

const lowFirst = (t: string): string => (/^The /.test(t) ? `the ${t.slice(4)}` : t.charAt(0).toLowerCase() + t.slice(1));
/** "Your admirals run the navy and convoys." (and of the secret service, which is its own staff, that it runs itself) */
const runsLine = (lead: string, desk: string): string => (lead.toLowerCase().endsWith(lowFirst(desk).replace(/^the /, ''))
  ? `${lead} runs itself for you.` : `${lead} run${/s$/.test(lead) ? '' : 's'} ${lowFirst(desk)}.`);

/** The desk a room belongs to, or null: the secret service's room, trade and the towns, the airfield's, a fleet's. (The rooms that only ask a question, such as where a raid is to go, carry no bar.) */
function deskOfPage(id: string): DeskId | null {
  const head = id.split(':')[0];
  // (Release 2, the desk split: trade and the towns are towns and trade's; THE HOME FRONT carries both halves on its own strip.)
  return head === 'spies' || head === 'spyreport' ? 'spies' : head === 'trade' || head === 'towns' ? 'towns' : head === 'airfield' ? 'air' : head === 'fleet' ? 'navy' : null;
}

/** (Release 2, the desk split) True where recruitment's staff told towns and trade's month in its own line this month, as the one desk did. */
function bothTold(s: Game): boolean {
  try { return staffRunsDesk(s, 'towns') && deskRan(s, 'towns') && s.flags['dk:ran:towns'] !== s.turn; } catch { return false; }
}

/** For a bar on a desk's own screen: who runs it, a line to read, and the button that changes hands. Null outside the grand campaign. */
function deskBar(s: Game, desk: DeskId, only = ''): { staff: boolean; line: string; label: string; act: string; tip: string } | null {
  let v: ReturnType<typeof commandOf> = null;
  try { v = pictureCommand(s); } catch { v = null; }
  const d = v?.desks.find((x) => x.id === desk), def = deskDef(desk);
  if (!v || !d || !def || !s.human || !s.nations[s.human]?.alive) return null;
  // (Release 2, the desk split: where the two halves worked as one, towns and trade's month is in recruitment's line.)
  const news = d.news ?? (desk === 'towns' && bothTold(s) ? v.desks.find((x) => x.id === 'build')?.news ?? null : null);
  // (The Pacific playtest of 24 December 2026.) `only`: a room of one fleet tells the staff's month where it names that
  // fleet, and not what the admirals did with another: every fleet's page read "Your admirals sent the Asiatic Fleet...".
  const told = only && !(news ?? '').includes(only) ? '' : `${news ?? 'Nothing to report this month.'} `;
  return d.staff
    ? { staff: true, line: `${runsLine(def.lead, d.name)} ${told}What you order here by hand still goes out.`, label: 'TAKE IT BACK', act: `desk:${desk}:own`, tip: `${def.hand} You can hand it back to your staff in any month.` }
    : { staff: false, line: '', label: `LET MY STAFF RUN ${d.name.toUpperCase()}`, act: `desk:${desk}:staff`, tip: `${deskRuns(s, desk)} You can take it back in any month.` };
}

/** The depth and the desks, for the frame: null outside the grand campaign. */
function commandBrief(s: Game): ReturnType<typeof workOutCommandBrief> {
  if (pictureDepth > 0 && pictureBriefKept && pictureBriefKept.s === s) return pictureBriefKept.brief;
  const brief = workOutCommandBrief(s);
  if (pictureDepth > 0) pictureBriefKept = { s, brief };
  return brief;
}
function workOutCommandBrief(s: Game): { name: string; under: string; depth: string; staffed: number; desks: { id: string; name: string; staff: boolean; line: string; label: string; act: string; tip: string }[] } | null {
  try {
    const v = pictureCommand(s);
    if (!v || !s.human || !s.nations[s.human]?.alive) return null;
    return {
      name: v.name, under: v.under, depth: v.depth ?? '', staffed: v.desks.filter((d) => d.staff).length,
      desks: v.desks.map((d) => { const bar = deskBar(s, d.id)!; return { id: d.id, name: d.name, staff: d.staff, line: bar.line, label: bar.label, act: bar.act, tip: bar.tip }; }),
    };
  } catch { return null; }
}

/** The staff's room: the three depths, the six desks with who runs each, and what the staff may spend. */
function staffPage(s: Game): Page | null {
  let v: ReturnType<typeof commandOf> = null;
  try { v = commandOf(s); } catch { v = null; }
  if (!v) return null;
  const list = (names: string[]): string => (names.length ? names.join(', ') : 'nothing');
  return {
    id: 'staff', title: 'YOUR STAFF',
    headline: v.depth ? `You are playing at ${v.name} (${v.under}).` : 'You are playing a mix of your own.',
    note: 'The armies and their battles are always yours, and so are declaring war and landings. Any desk below can be handed to your staff or taken back in any month. How deep you play is separate from how hard the war is: the rival staffs fight the same at every depth.',
    top: [],
    sections: [
      {
        heading: 'HOW DEEP YOU PLAY', text: v.depth ? 'Pick a depth to set every switch at once.' : 'You have made a mix of your own from the desks below. Pick a depth to set them all at once.',
        rows: v.depths.map((d) => ({
          nat: '', title: `${d.name}  \u00B7  ${d.under}${d.on ? '  \u00B7  where you are' : ''}`,
          lines: [d.blurb, `Yours: ${list(d.yours)}.`, `Your staff's: ${list(d.staff)}.`],
          // (The UI director, 10:57 on build 1638: the depth played has no button, which read as a dead one in faint ink.
          // Its title already says where you are.)
          buttons: d.on ? [] : [{ label: `GO TO ${d.name.toUpperCase()}`, act: `depth:${d.id}`, ok: true, tip: `${d.blurb} It can be changed again in any month.` }],
        })),
      },
      ...(() => { const d = dialSection(s); return d ? [d] : []; })(),
      {
        heading: 'THE SIX DESKS', text: '',
        rows: v.desks.map((d) => ({
          nat: '', title: `${d.name}  \u00B7  ${d.staff ? 'your staff runs it' : 'you run it'}`,
          lines: [d.text, d.state, d.staff ? (d.news ? `This month: ${d.news}` : 'This month: nothing to report.') : ''].filter(Boolean),
          buttons: [{ label: d.staff ? 'TAKE IT BACK' : 'LET MY STAFF RUN IT', act: `desk:${d.id}:${d.staff ? 'own' : 'staff'}`, ok: true, tip: d.staff ? `${deskDef(d.id)?.hand ?? ''} What your staff ordered this month stands.` : `${deskRuns(s, d.id)} Handed over in your own month, the staff goes to work at once.` }],
        })),
      },
      {
        heading: 'WHAT YOUR STAFF MAY SPEND',
        text: `Your staff may spend ${v.cap}% of the treasury in a month on what it builds. ${shown(v.left).toLocaleString('en-US')} is left of this month's allowance${v.spent > 0 ? `, and ${shown(v.spent).toLocaleString('en-US')} has been spent` : ''}.${(v as { capNext?: boolean }).capNext ? ' The new share takes hold from next month: this month\'s allowance was already drawn.' : ''}`,
        rows: [{
          nat: '', title: 'The share of the treasury', lines: [],
          buttons: v.caps.map((c) => ({ label: c === v!.cap ? `${c}% (NOW)` : `${c}%`, act: `cap:${c}`, ok: c !== v!.cap, tip: `Let the staff spend up to ${c}% of the treasury in a month.` })),
        }],
      },
    ],
  };
}

/**
 * Something pressed in one of those rooms. Says what came of it; the game then draws the room again. A raid fought out
 * as an air battle (battle-bridge.ts battleEnd) comes with 'fought', what the battle reports, paid in place of the dice,
 * and says its after card ('after').
 */
function act(action: string, region = -1, fought?: FoughtAir) {
  const s = game();
  const h0 = s.headlines.length;
  const part = action.split(':');
  let ok = false, note = '';
  // Aircraft seen leaving for their target when a raid is ordered: where from, where to, whose, and what flies.
  let fly: Flight | null = null;
  let flies: Flight[] = [];
  let open = '';
  const air0 = lastAirReport(s);
  const air = airAct(s, action, fought);
  if (air) {
    // The air war as its own game (the grand campaign): a raid is flown the moment it is ordered, by every group picked.
    ok = air.ok; note = air.note; open = air.ok ? air.open ?? '' : '';
    if (air.ok && air.report !== undefined) {
      const flown = raidsSince(s, air0, [s.turn]);
      flies = flown.flights;
      // What came of it, in the report's own words first, kept short enough to read while the raid is flown.
      const told = flown.notes.filter(Boolean).join(' ') || note;
      note = told.length > 190 ? `${told.slice(0, told.lastIndexOf('.', 190) + 1) || told.slice(0, 190)}` : told;
      // (Release 2, a raid on troops with the strafers' rule on; the UI director's words of 15:04Z: the report then says
      // who went down, to the side that flew it. Added whole after the cut, so the line is never cut. Nothing with the
      // switch off: no report carries the field then. A raid fought out carries the line on its after card, so the note
      // leaves it there and the line is said once: the fourth round's check. The group lines go before the report's own
      // words, which close the note: the UI director, 26 November 2026 05:17Z, round eight, 1, "the result line closes";
      // a note with no report's words of its own keeps the line after it, as before.)
      const strafe = air.after ? '' : s.airReports.filter((r) => r.id > air0).map((r) => strafedLine(r, s.human)).filter(Boolean).join(' ');
      if (strafe) note = !note ? strafe : flown.notes.length ? `${strafe} ${note}` : `${note} ${strafe}`;
      // (Brian, 24 November 2026: a raid "didnt't tell me the results of the battle".) A raid his crews flew: the page
      // that comes next is its report (airpages.ts), which the 3D game opens once the aircraft have been seen to fly
      // it. A raid he flew himself has its after card in the air battle, and keeps the page it had; so does a raid
      // with no aircraft to be seen flying it, which has nothing to wait for (its report is in the month's raids).
      if (!fought && flies.length > 0 && airPage(s, `airreport:${air.report}`)) open = `airreport:${air.report}`;
    }
    // A search of a sea is seen to go out too: a few aircraft from the group's airfield, or from the ships.
    if (air.ok && part[0] === 'search') {
      const grp = s.airFleets.find((x) => x.id === Number(part[1])) as (typeof s.airFleets[number] & { ship?: number }) | undefined;
      const sea = s.seas[Number(part[2])];
      const ship = grp?.ship !== undefined ? s.fleets.find((f) => f.id === grp.ship) : undefined;
      const from = ship ? s.seas[ship.zone] : undefined;
      if (grp && sea) {
        // (a search of the fleet's own waters still flies out and back: a sweep to one side of the ships)
        const own = !!ship && ship.zone === sea.id;
        flies = [{
          from: ship ? -1 : grp.base, ...(ship && from ? { fromX: from.x, fromY: from.y, fleet: ship.id } : {}), x: sea.x + (own ? 46 : 0), y: sea.y - (own ? 30 : 0), nat: grp.nat,
          bombers: false, escort: false, region: -1, aa: 0, meet: '', meetFrom: -1, loss: 0,
        }];
      }
    }
    return { ok, note, fly, flies, open, ...(air.after ? { after: air.after } : {}), view: view() };
  }
  if (part[0] === 'offers') {
    // (Release 2, the whole world) The offers page's buttons (offersPage): an answer to one offer, ACCEPT ALL and
    // DECLINE ALL asked first in place on the head, GO BACK, and the answers to the two questions. What is said after
    // an answer is offers-look.ts's `said`. The page is closed once nothing is left on it.
    const calls = offerCalls(game, view);
    if (part[1] === 'ask') { offersAsked = `${part[2] === 'decline' ? 'decline' : 'take'}:${s.turn}`; return { ok: true, note: '', fly, flies, open, view: view() }; }
    offersAsked = '';
    if (part[1] === 'back') return { ok: true, note: '', fly, flies, open, view: view() };
    const ids = part[1] === 'all' ? 'all' : [Number(part[2])];
    const take = part[1] === 'take' || (part[1] === 'all' && part[2] === 'take');
    const r = take ? calls.offerTake(ids) : calls.offerDecline(ids);
    return { ok: r.ok, note: r.said, fly, flies, open: r.offers.count ? '' : 'close', view: r.view };
  }
  if (part[0] === 'parley') {
    // (Release 2, parley.ts) PEACE TALKS: 'parley:ask:<nat>' asks an enemy for peace and 'parley:accept:<nat>' takes
    // its offer. The answer is the act's note: the peace's own news, or the refusal with what is not yet true. The
    // room stays open while it has anything left to show.
    const up = humanUp(s) && !onEve(s);
    const r = part[1] === 'accept' ? parleyAccept(s, part[2] ?? '', up) : part[1] === 'ask' ? parleyAsk(s, part[2] ?? '', up) : { ok: false, said: '' };
    return { ok: r.ok, note: r.said, fly, flies, open: r.ok && !parleyHas(s) ? 'close' : '', view: view() };
  }
  if (part[0] === 'south') {
    // (Release 2, roads.ts) THE SOUTHERN ARMY: 'south:go' gives the order, 'south:stop' takes it back, and
    // 'south:first:<n>' puts one part's turn first. The room stays open.
    const up = humanUp(s) && !onEve(s), what = part[1] === 'go' || part[1] === 'stop' || part[1] === 'first' ? part[1] : null;
    const r = !up ? { ok: false, said: ROADS.seat.says.notMonth } : what ? seatOrder(s, what, Number(part[2] ?? -1)) : { ok: false, said: '' };
    return { ok: r.ok, note: r.said, fly, flies, open: '', view: view() };
  }
  if (part[0] === 'probe') {
    // (Version 64) One corps feels out the line: the attack card is read again with what it found.
    const who = s.corps.find((c) => c.id === Number(part[1])), target = s.regions[Number(part[2])];
    // (Version 65) The card's chance before the probe, where it was a guess, to set against what it reads after.
    const force = (part[3] ?? '').split('.').map(Number).filter((n) => Number.isFinite(n));
    const chanceOf = (): { words: string; exact: boolean } => {
      try { const look = target && force.length ? attackOutlook(s, attackers(s, force, target.id), target) : null; return look ? { words: chanceWords(look), exact: look.exact && !look.unreported } : { words: '', exact: true }; } catch { return { words: '', exact: true }; }
    };
    const before = chanceOf();
    const told = target ? reportedAt(s, target.id) : '';
    const rep = who && target ? orderProbe(s, who, target) : null;
    ok = !!rep;
    if (rep) {
      const after = chanceOf();
      lastProbe = { turn: s.turn, region: target.id, name: rep.name, found: rep.found, wear: rep.wear, lost: rep.lost, was: before.exact ? '' : before.words, now: after.words, none: told && !reportedAt(s, target.id) ? told : '' };
      note = `${rep.name} has probed the line at ${target.name}: it found ${listOf(rep.found)}${lastProbe.none ? `, and no sign of the ${lastProbe.none} reported there` : ''}${rep.wear > 0 ? ', and wore their fieldworks down' : ''}. It cost ${rep.lost.toLocaleString('en')} men.`;
    } else note = 'The line cannot be probed now.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'fold') {
    // (Version 64) Two worn corps made into one: the corps that is emptied goes home as a cadre.
    const keep = Number(part[1]), gone = Number(part[2]);
    const a = s.corps.find((c) => c.id === keep), b = s.corps.find((c) => c.id === gone);
    const names = a && b ? [a.name, b.name] : null;
    ok = !!names && orderFold(s, keep, gone);
    note = ok && names ? `${names[1]} is folded into ${names[0]}. Its cadre waits in the arsenal.` : 'They cannot be folded together now.';
    return { ok, note, fly, flies, open: ok ? 'close' : open, view: view() };
  }
  if (part[0] === 'repair') {
    // (Damaged cities) One town repaired, or every one the treasury covers.
    if (part[1] === 'all') {
      let done: string[] = [];
      try { done = repairCalls.all?.(s) ?? []; } catch { done = []; }
      ok = done.length > 0;
      note = ok ? `Repaired: ${listNames(done)}.` : 'Nothing could be repaired.';
    } else {
      const at = Number(part[1]);
      const v = repairView(s, at);
      try { ok = !!repairCalls.order?.(s, at); } catch { ok = false; }
      note = ok ? `${v?.town ?? 'The town'} is repaired: it pays in full again from this month.` : v?.why ?? 'It cannot be repaired now.';
    }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'home') {
    // (Release 2, the home front board.) Its presses are the arsenal's own order and cancel, and ORDER AGAIN, which
    // places the player's own orders of the last month he ordered in once more, each through the arsenal's checks at
    // today's price; one that cannot be met is left out and named.
    if (part[1] === 'order') {
      const key = part.slice(2).join(':');
      const offer = arsenalOffers(s, -1).find((o) => o.key === key);
      const b = orderArsenal(s, key, -1);
      ok = !!b;
      if (b) noteOwnOrder(s, b, key, -1, offer?.label ?? b.name);
      note = b ? `${b.name} ordered. Due ${turnToDate(b.eta).label}.` : !humanUp(s) ? 'It is not your month.' : offer?.why ?? 'That cannot be ordered now.';
    } else if (part[1] === 'raise') {
      // ('home:raise:<kind>:<divisions>': the board's smaller corps, boardSize. It forms where the arsenal would form the
      // arm's own, at the size named, by the order a town's TROOPS tab gives: 'Build your own corps'.)
      const kind = part[2] as Kind, divs = Number(part[3]);
      const nat = s.human;
      const offer = arsenalOffers(s, -1).find((o) => o.key === `corps:${kind}`);
      const why = !nat || !humanUp(s) || onEve(s) ? 'It is not your month.' : !offer || offer.at < 0 ? 'That cannot be ordered now.' : offer.why && !offer.poor && !offer.why.startsWith(NO_MEN) ? offer.why : whyNoSize(s, nat, kind, divs, offer.at);
      const b = why || !nat || !offer ? null : orderSizedCorps(s, nat, kind, offer.at, divs);
      ok = !!b;
      note = b ? `${b.name} ordered. Due ${turnToDate(b.eta).label}.` : why ?? 'That cannot be ordered now.';
    } else if (part[1] === 'cancel') {
      // (Release 2, townqueue.ts: what was queued behind a building taken back, and needs it, comes off with it.)
      const was = s.human ? queueOf(s, s.human).slice() : [];
      ok = orderCancelBuild(s, Number(part[2]));
      if (ok) forgetOwnOrder(Number(part[2]));
      const off = s.human ? was.filter((q) => !queueOf(s, s.human!).includes(q)).map((q) => queuedName(s, q)) : [];
      const offWords = off.length > 1 ? `${off.slice(0, -1).join(', ')} and ${off[off.length - 1]}` : off[0] ?? '';
      note = ok ? `The order is taken back and the money returned.${off.length ? ` ${offWords.charAt(0).toUpperCase()}${offWords.slice(1)}, queued behind it, ${off.length === 1 ? 'comes' : 'come'} off the queue too: nothing had been paid.` : ''}` : 'An order can only be taken back in the month it was placed.';
    } else if (part[1] === 'again') {
      const plan = againPlan(s);
      const placed: string[] = [], out = plan ? plan.out.slice() : [];
      for (const it of humanUp(s) && plan ? plan.go : []) {
        const b = orderArsenal(s, it.key, it.region);
        if (b) { placed.push(it.label); noteOwnOrder(s, b, it.key, it.region, it.label); } else out.push({ label: it.label, why: arsenalOffers(s, it.region).find((o) => o.key === it.key)?.why?.replace(/\.$/, '') ?? 'it cannot be ordered now' });
      }
      ok = placed.length > 0;
      note = !humanUp(s) ? 'It is not your month.' : !plan ? 'There is no earlier order of yours to repeat.'
        : `${ok ? `Ordered again: ${ordersInWords(placed)}.` : 'Nothing could be ordered again.'}${out.length ? ` Left out: ${out.map((x) => `${lowFirst(x.label)} (${lowFirst(x.why)})`).join('; ')}.` : ''}`;
    }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'civic' && part[2] === 'yard') {
    // (Release 2, a second builders' yard) Paid once, at one of the player's cities, from the BUILD board.
    const at = Number(part[1]);
    const me = s.human, r = s.regions[at];
    const why = !me ? 'There is no player.' : !humanUp(s) ? 'It is not your month.' : whyNotYard(s, me, at) ?? (s.nations[me].pp < CIVIC.yard.cost ? 'The treasury cannot cover it.' : null);
    ok = !why && !!me && buyYard(s, me, at);
    note = ok ? `${townName(r)} now has two gangs of builders.` : why ?? 'That cannot be built now.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'civic' && part[2] === 'shelter') {
    // (Release 2, air-raid shelters) Dug once, in one of the player's towns, from the BUILD board.
    const at = Number(part[1]);
    const me = s.human, r = s.regions[at];
    const why = !me ? 'There is no player.' : !humanUp(s) ? 'It is not your month.' : whyNotShelter(s, me, at) ?? (s.nations[me].pp < CIVIC.shelters.cost ? 'The treasury cannot cover it.' : null);
    ok = !why && !!me && buyShelter(s, me, at);
    note = ok ? `${townName(r)} has dug its air-raid shelters.` : why ?? 'That cannot be dug now.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'civic' && part[2] === 'evac') {
    // (Release 2, evacuate the works) One of a threatened town's factories by train to the rear, from the BUILD board.
    const at = Number(part[1]);
    const me = s.human, r = s.regions[at];
    const why = !me ? 'There is no player.' : !humanUp(s) ? 'It is not your month.' : whyNotEvacuate(s, me, at);
    const to = !why && me ? evacuateWorks(s, me, at) : null;
    ok = !!to;
    note = to ? `A factory leaves ${townName(r)} by train for ${townName(to)}.` : why ?? 'The works cannot be moved now.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'civic' && part[2] === 'gov') {
    // (Release 2, town governors) A governor named to one of the player's towns, from the BUILD board.
    const at = Number(part[1]), kind = part[3] as GovernorKind;
    const me = s.human, r = s.regions[at];
    const why = !me ? 'There is no player.' : !humanUp(s) ? 'It is not your month.' : whyNotGovernor(s, me, at, kind) ?? (s.nations[me].pp < CIVIC.governors.cost ? 'The treasury cannot cover it.' : null);
    ok = !why && !!me && appointGovernor(s, me, at, kind);
    const name = ok ? governorName(s, r) : '';
    note = ok ? `${name || 'A governor'}, a ${governorWord(kind)}, now governs ${townName(r)}.` : why ?? 'No governor can be named now.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'civic') {
    // A building ordered in one of the player's towns.
    const at = Number(part[1]);
    const before = townBuildings(s, at)?.offers.find((o) => o.line === part[2]);
    const b = orderBuilding(s, at, part[2]);
    ok = !!b;
    note = b ? `${before?.label ?? 'The building'} ordered at ${townBuildings(s, at)?.town ?? s.regions[at]?.name ?? 'the town'}. Due ${turnToDate(b.eta).label}.` : before?.why ?? 'That cannot be built now.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'men') {
    // (Version 62) The player's say over the call-up: the next class early (asked twice), or the standing call-up held or let run.
    if (part[1] === 'early') {
      const c = callUpOf(s);
      const why = c ? c.early.why : 'The reserve of men is counted in the grand campaign.';
      const asking = `${action}:${s.turn}`;
      if (!why && c && cabinetAsked !== asking) {
        cabinetAsked = asking;
        return { ok: false, note: `Call up the next class early? About ${Math.round(c.early.men).toLocaleString('en')} men join the reserve at once, ${c.early.months === 1 ? 'a month' : `${c.early.months} months`} of classes together, and no class then comes of age for ${c.early.gap === 1 ? 'a month' : `${c.early.gap} months`}. They are the same men, sooner, and it cannot be undone. Press it again to call them up.`, fly, flies, open, view: view() };
      }
      cabinetAsked = '';
      ok = !why && orderEarlyClass(s);
      note = ok ? 'The next class is called up early.' : why ?? 'They cannot be called up now.';
    } else if (part[1] === 'wider') {
      // (Release 2, wider.ts) More of the country's people, asked twice.
      const w = widerView(s);
      const why = !w ? 'A wider call-up is not open to your country.' : !humanUp(s) || onEve(s) ? 'It is not your month.' : w.why;
      const asking = `${action}:${s.turn}`;
      if (!why && w && cabinetAsked !== asking) {
        cabinetAsked = asking;
        const t = widerWords(w);
        return { ok: false, note: `${t.brings} ${t.costs} It cannot be undone. Press it again to call them up.`, fly, flies, open, view: view() };
      }
      cabinetAsked = '';
      const came = why ? 0 : callWider(s);
      ok = came > 0;
      note = ok ? `${came.toLocaleString('en')} men leave their work and join the reserve.` : why ?? 'They cannot be called up now.';
    } else if (part[1] === 'hold') {
      const hold = part[2] === '1';
      ok = orderCallUp(s, hold);
      note = ok ? (hold ? 'The standing call-up is held: no new corps are raised from the reserve until you let it run again.' : 'The standing call-up runs again.') : 'That cannot be changed now.';
    }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (action === 'open:crossings') return { ok: true, note: '', fly, flies, open: 'crossings', view: view() };
  if (part[0] === 'crossing') {
    // (Version 72) One crossing named as the plan, or the plan dropped.
    try { ok = !!seaCalls.plan && (part[1] === 'none' ? seaCalls.plan(s, null, null) : seaCalls.plan(s, Number(part[1]), Number(part[2]))); } catch { ok = false; }
    note = ok ? (part[1] === 'none' ? 'The plan is dropped.' : `The crossing to ${s.regions[Number(part[2])]?.name ?? 'that shore'} is your plan. Staffs you have handed the navy or the air war now prepare it.`) : 'It cannot be changed now.';
    return { ok, note, fly, flies, open: 'crossings', view: view() };
  }
  if (part[0] === 'history') {
    // (Version 70) The history dial turned to another stop.
    const stop = Number(part[1]), to = dialStops().find((x) => x.stop === stop);
    let why: string | null = dialStops().length ? 'There is no such stop on the dial.' : 'These rules have no history dial.';
    try { why = dialCalls.whyNot && to ? dialCalls.whyNot(s, stop) : why; } catch { /* as it was */ }
    try { ok = !why && !!dialCalls.order && dialCalls.order(s, stop); } catch { ok = false; }
    note = ok ? `The history dial stands at ${to?.name ?? stop} now. The other countries feel it from next month.` : why ?? 'The dial cannot be turned now.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'posthold' || part[0] === 'postrear' || part[0] === 'postnone') {
    // (Release 2, HOLD THIS LINE, from the FORCES page.) One army told to hold or its order taken back; the whole
    // rear told to hold at one press; every such order taken back. A new order is given only where the game in hand
    // offers it on the army's own card; one given can always be taken back.
    try {
      if (part[0] === 'posthold') {
        const reg = Number(part[1]), on = part[2] === '1';
        ok = Number.isInteger(reg) && !!s.regions[reg] && humanUp(s) && !onEve(s) && (!on || holdOrderOn()) && holdArmy(s, reg, on) > 0;
        note = ok ? holdNote(on, atFront(s, reg)) : on ? 'That army cannot be told to hold now.' : 'That army has no order to hold.';
      } else if (part[0] === 'postrear') {
        const n = holdOrderOn() ? holdRear(s).length : 0;
        ok = n > 0;
        note = !ok ? 'No army in the rear is waiting to be told.'
          : `${n === 1 ? 'One army in the rear holds its line' : `${n} armies in the rear hold their lines`} now. ${n === 1 ? 'It asks' : 'They ask'} for no more orders until you give one, or an enemy comes next door.`;
      } else {
        const n = releaseHolds(s).length;
        ok = n > 0;
        note = !ok ? 'No army has an order to hold.' : `${n === 1 ? 'The order to hold is taken back: one army waits' : `Every order to hold is taken back: ${n} armies wait`} for your orders again.`;
      }
    } catch { ok = false; note = 'That order cannot be given now.'; }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'depth' || part[0] === 'desk' || part[0] === 'cap') {
    // (Version 66) How deep the player plays: a depth, one desk handed over or taken back, or what the staff may spend.
    if (part[0] === 'depth') {
      const to = DEPTH.depths.find((d) => d.id === part[1]);
      // A depth with no cabinet, picked while the cabinet has business open, is asked twice: the bill is shown first.
      let bill: { text: string; trust: number }[] = [];
      try { bill = to && !to.cabinet && !cabinetIsOff(s) ? cabinetBillOf(s) : []; } catch { bill = []; }
      const asking = `${action}:${s.turn}`;
      if (to && bill.length && cabinetAsked !== asking) {
        cabinetAsked = asking;
        const sum = Math.round(bill.reduce((t, b) => t + b.trust, 0) * 10) / 10;
        return { ok: false, note: `${to.name} has no war cabinet. Its open business is settled first: ${bill.map((b) => `${b.text} (trust \u2212${b.trust})`).join('; ')}. In all its trust falls by ${sum}, and it is kept at that should you want it back. Press it again to go to ${to.name}.`, fly, flies, open, view: view() };
      }
      cabinetAsked = '';
      let stands = false;
      try { stands = commandOf(s)?.depth === part[1]; } catch { stands = false; }
      ok = !stands && orderDepth(s, part[1]);
      note = ok ? `You play at ${to?.name ?? 'that depth'} now.${to && to.staff.length ? ` Your staff runs ${to.staff.map((k) => lowFirst(deskDef(k)?.name ?? k)).join(', ')}.` : ' Everything is on your own desk.'}` : 'The campaign stands at that depth already.';
    } else if (part[0] === 'desk' && part[1] === 'build+towns') {
      // (Release 2, the desk split) Taken back from the month card's line that told both halves' month: both come back.
      const both = (['build', 'towns'] as DeskId[]).filter((k) => staffRunsDesk(s, k));
      ok = part[2] === 'own' && both.map((k) => orderDesk(s, k, false)).some(Boolean);
      const named = both.length > 1 ? 'Recruitment, and towns and trade, are' : `${deskDef(both[0] ?? 'build')?.name ?? ''} is`;
      note = ok ? `${named} on your own desk again. What your staff ordered this month stands.` : 'Recruitment, and towns and trade, are on your own desk already.';
    } else if (part[0] === 'desk') {
      const def = deskDef(part[1]), staff = part[2] === 'staff';
      ok = !!def && orderDesk(s, part[1] as DeskId, staff);
      note = !def ? '' : ok ? (staff ? `${runsLine(def.lead, def.name).replace(/\.$/, '')} from now on.` : `${def.name} is on your own desk again. What your staff ordered this month stands.`)
        : (staff ? `Your staff runs ${lowFirst(def.name)} already.` : `${def.name} is on your own desk already.`);
    } else {
      ok = orderStaffCap(s, Number(part[1]));
      note = ok ? `Your staff may spend up to ${Number(part[1])}% of the treasury in a month.` : '';
    }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'marked') {
    // (Release 2, marked.ts) The marked army, switched by the player in any month: a mark is only a mark.
    setMarked(s, part[1] === 'on');
    ok = true;
    note = markedOn(s)
      ? 'The marked army is on: an enemy army that takes one of your towns wears a red tag on the map until you beat it.'
      : 'The marked army is off: no army is marked, and none is shown marked. The marks already given are kept.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'nicknames') {
    // (Release 2, nicknames.ts) Earned nicknames on the flags, switched by the player in any month: a name is only a name.
    setNicknames(s, part[1] === 'on');
    ok = true;
    note = nicknamesOn(s)
      ? 'Earned names are on: a corps that wins three hard fights is given a name by its own army, and the name goes on its flag.'
      : 'Earned names are off: no corps is given a new one, and none is shown on the flags. The names already earned are kept.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'airnames') {
    // (Release 2, airnames.ts) Better air unit names, switched by the player in any month: a name is only a name, and a
    // group keeps the name it was given.
    setAirNames(s, part[1] === 'on');
    ok = true;
    note = airNamesOn(s)
      ? 'Air units\' own names are on: each new air group is named the way its own air force numbered and named its units. The groups you have keep their names.'
      : 'Air units\' own names are off: new air groups are named as before. The groups you have keep their names.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'secretwar') {
    // (Release 2, the spies thread of 24 November 2026) The secret war, all of release 2's spying under one switch, in
    // the campaign's opening month only.
    ok = orderSecretWar(s, part[1] === 'on');
    note = !ok
      ? 'The secret war can be switched only in the campaign\'s first month.'
      : secretWarOn(s)
        ? 'The secret war is on: your service opens the war with agents at work on the map, hunts the enemy\'s agents on your ground, steals orders and can turn enemy agents, and every country at war with you spies on you.'
        : 'The secret war is off: you recruit and send agents as before, and the enemy\'s saboteurs are only a chance each month.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'rearguardrule') {
    // (Release 2, rearguard.ts) Rearguards, switched by the player in any month.
    setRearguard(s, part[1] === 'on');
    ok = true;
    note = rearguardOn(s)
      ? `Rearguards are on: a corps of ${REARGUARD.most} divisions or fewer can be ordered to HOLD AS REARGUARD from its card. It holds where it stands until your next month, and an enemy who attacks it loses time.`
      : 'Rearguards are off: every rearguard stands down.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'rearguard') {
    // (Release 2, rearguard.ts) 'rearguard:<corps>:on|off': hold where it stands until next month, or stand down.
    const id = Number(part[1]);
    const name = s.corps.find((c) => c.id === id)?.name ?? 'The corps';
    if (part[2] === 'off') {
      ok = orderStandDown(s, id);
      note = ok ? `${name} stands down: it is free to march again.` : 'It is not a rearguard.';
    } else {
      const why = whyNotRearguardOf(s, id);
      ok = !why && orderHoldRear(s, id);
      note = ok ? `${name} holds as a rearguard until your next month: it marches no further, and an enemy who attacks it loses time.${rearBridgesOn(s) ? ' Its engineers lay charges on the bridges behind it: if it is driven out, they go up.' : ''}` : why ?? 'It cannot be ordered to hold now.';
    }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'seaminesrule' || part[0] === 'heavyseasrule' || part[0] === 'shadowrelayrule') {
    // (Release 2: mines.ts, heavyseas.ts, shadow.ts) Mines at sea, heavy seas and the shadow relay, each switched in any month.
    const on = part[1] === 'on';
    if (part[0] === 'seaminesrule') setSeaMines(s, on);
    else if (part[0] === 'heavyseasrule') setHeavySeas(s, on);
    else setShadowRelay(s, on);
    ok = true;
    note = part[0] === 'seaminesrule'
      ? (seaMinesOn(s) ? 'Mines at sea are on: a fleet with destroyers, cruisers or submarines can lay a field from its page, across a narrow sea or off an enemy harbour.' : 'Mines at sea are off: every field is gone.')
      : part[0] === 'heavyseasrule'
        ? (heavySeasOn(s) ? 'Heavy seas are on: gales blow under a closed sky at sea, mostly in winter. Ships can sail into a gale but not on through it, and convoys through one are late.' : 'Heavy seas are off: no gale blows at sea.')
        : (shadowRelayOn(s) ? 'The shadow relay is on: a shadow\'s fuel lasts three months on station, and then a fresh cruiser fleet from harbour takes over without losing contact.' : on ? 'The shadow relay will work once shadowing is on.' : 'The shadow relay is off: shadows stay on station as long as they keep contact.');
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'beatreachrule') {
    // (Release 2, navy.ts) A moved fleet's beat in reach, switched by the player in any month.
    setBeatReach(s, part[1] === 'on');
    ok = true;
    note = beatReachOn(s)
      ? 'A moved fleet\'s beat in reach is on: whenever a fleet\'s base moves, it patrols a sea it can reach from its new base.'
      : 'A moved fleet\'s beat in reach is off: a moved fleet keeps the beat it had, wherever its new base is.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'seekoncerule') {
    // (Release 2, navy.ts) One battle sought a month, switched by the player in any month.
    setSeekOnce(s, part[1] === 'on');
    ok = true;
    note = seekOnceOn(s)
      ? 'One battle sought a month is on: a fleet that attacked, by your order or at a month\'s end, seeks no other battle that month. It can still be attacked.'
      : 'One battle sought a month is off: a fleet at sea can seek battle again in its allies\' months.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'rousedrule') {
    // (Release 2, roused.ts; Brian's choice of 15 December 2026) America's patience, switched in any month.
    setRoused(s, part[1] === 'on');
    ok = true;
    note = rousedSet(s)
      ? 'America\'s patience is on: America enters the war when its patience is used up, not on a date. Conquests by the Axis and Japan and American ships sunk wear it away; war made on America by the Axis ends it at once. The foreign office shows how it stands. At the history dial\'s stops By the book and Close to history America still enters in December 1941.'
      : 'America\'s patience is off: America enters the war in December 1941, as it did.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'shorefreerule') {
    // (Release 2, pacific.ts) Pacific landings by a country's own ships, switched in any month. On since Brian chose it on 22 December 2026.
    setShoreFree(s, part[1] === 'on');
    ok = true;
    note = (shoreFreeSet(s) ? PACIFIC_RULES?.says.shoreFreeOn : PACIFIC_RULES?.says.shoreFreeOff) ?? 'Pacific landings by your own ships reads only on the whole-world map.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'takenheldrule') {
    // (Release 2, takenheld.ts) Taken ground must be held, switched in any month. On since Brian chose it on 22 December.
    setTaken(s, part[1] === 'on');
    ok = true;
    note = takenSet(s) ? parleyWords(TAKEN.says.on, { months: numberWord(TAKEN.months) }) : TAKEN.says.off;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'berthsrule') {
    // (Release 2, berths.ts) Ships in harbour, switched in any month. Built switched off, for Brian to choose.
    setBerths(s, part[1] === 'on');
    ok = true;
    note = berthsSet(s) ? BERTHS.says.on : BERTHS.says.off;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'widerrule') {
    // (Release 2, wider.ts) A wider call-up, switched in any month. Built switched off until it has been seen on the Mac.
    setWider(s, part[1] === 'on');
    ok = true;
    note = widerSet(s) ? WIDER.says.on : WIDER.says.off;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'exilerule') {
    // (Release 2, exile.ts) Fight on from the colonies, switched in any month. Built switched off, for Brian to choose.
    setExile(s, part[1] === 'on');
    ok = true;
    note = exileSet(s) ? EXILE.says.on : EXILE.says.off;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'roadsrule') {
    // (Release 2, roads.ts) Japan's war plans, switched in any month. Built switched off, for Brian to choose.
    setRoads(s, part[1] === 'on');
    ok = true;
    note = s.flags.open === 1 ? (roadsSet(s) ? ROADS.says.on : ROADS.says.off) : ROADS.says.nowhere;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'parleyrule') {
    // (Release 2, parley.ts) Peace by asking, switched in any month. On since Brian chose it on 22 December 2026.
    setParley(s, part[1] === 'on');
    ok = true;
    note = parleySet(s) ? parleyWords(PARLEY.says.on, { months: PARLEY.months, truce: PARLEY.truce }) : PARLEY.says.off;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'carrierstrikerule') {
    // (Release 2, harbourstrike.ts) Carrier strikes on harbours from a fleet's page, switched in any month.
    setCarrierStrike(s, part[1] === 'on');
    ok = true;
    note = carrierStrikeOn(s) ? 'Carrier strikes on harbours are on: a carrier fleet\'s page lists the enemy harbours its aircraft reach, and one order sails it there and sends its wings in.' : 'Carrier strikes on harbours are off.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'wingbydaterule') {
    // (Release 2, carriers.ts) Carrier wings by date (the rider to rulings 189 and 202), switched in any month.
    setWingByDate(s, part[1] === 'on');
    ok = true;
    note = wingByDateOn(s) ? 'Carrier wings by date are on: a navy\'s carriers change their mix of aircraft on the dates the record gives (Britain\'s from August 1942). New room fills as losses are made good, in harbour.' : 'Carrier wings by date are off: every navy\'s carriers keep one mix of aircraft for the whole war.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'fleetstrike') {
    // (Release 2, harbourstrike.ts) 'fleetstrike:<fleet>:<harbour>' sails it into reach and sends its wings at the harbour.
    const id = Number(part[1]), r = Number(part[2]);
    const name = s.fleets.find((x) => x.id === id)?.name ?? 'The fleet';
    const done = orderCarrierStrikeFleet(s, id, r);
    ok = !!done;
    note = done
      ? `The ${name} sails ${seaWhere(s.seas[done.zone]?.name ?? 'sea')}, and its aircraft will strike ${s.regions[r]?.name ?? 'the harbour'} with this month's air war.`
      : (strikeHarbours(s, id, () => true).find((h) => h.region === r)?.why ?? whyNotCarrierStrike(s, id, r) ?? 'It cannot strike that harbour now.');
    return { ok, note, fly, flies, open: `fleet:${part[1]}`, view: view() };
  }
  if (part[0] === 'fleetbookbase') {
    // (The far side's dated rows) 'fleetbookbase:<fleet>' moves its base where the staff's plan has it (navy.ts, bookWaits).
    const id = Number(part[1]), f = s.fleets.find((x) => x.id === id);
    const to = f ? bookBaseOf(s, f) : null;
    ok = !!to && orderRebase(s, id, to.region.id);
    note = ok ? `Its new home port is ${to!.region.name}.` : 'It cannot move its base there now.';
    return { ok, note, fly, flies, open: `fleet:${part[1]}`, view: view() };
  }
  if (part[0] === 'fleetscuttle') {
    // (Release 2, the far chart) 'fleetscuttle:<fleet>' scuttles a fleet of his that waits at sea with no harbour it can reach.
    // Asked twice, since it cannot be undone (the design director's ruling of 16:05Z, 25 November 2026, 3b).
    const id = Number(part[1]), fl = s.fleets.find((x) => x.id === id);
    const name = fl?.name ?? 'The fleet';
    const asking = `${s.seed}:${action}:${s.turn}`;
    if (fl && adrift(fl) && fl.nat === s.human && scuttleAsked !== asking) {
      scuttleAsked = asking;
      return { ok: false, note: `Scuttle the ${name}? Its ships go down at sea and are lost for good, and it cannot be undone. Press it again to scuttle it.`, fly, flies, open: `fleet:${part[1]}`, view: view() };
    }
    scuttleAsked = '';
    ok = orderScuttle(s, id);
    note = ok ? `The ${name} is scuttled.` : 'It cannot be scuttled: only a fleet with no harbour it can reach may be.';
    return { ok, note, fly, flies, open: ok ? 'close' : `fleet:${part[1]}`, view: view() };
  }
  if (part[0] === 'fleetstrikebase') {
    // (Release 2, harbourstrike.ts) 'fleetstrikebase:<fleet>:<port>' moves its base forward, to where its aircraft reach the harbour.
    const id = Number(part[1]), r = Number(part[2]);
    ok = orderRebase(s, id, r);
    note = ok ? `Its new home port is ${s.regions[r]?.name ?? 'there'}.` : 'It cannot move its base there now.';
    return { ok, note, fly, flies, open: `fleet:${part[1]}`, view: view() };
  }
  if (part[0] === 'fleetmines') {
    // (Release 2, mines.ts) 'fleetmines:<fleet>:<sea>' sails it there and lays a field.
    const id = Number(part[1]), z = Number(part[2]);
    const name = s.fleets.find((x) => x.id === id)?.name ?? 'The fleet';
    const why = whyNotMinesFleet(s, id, z);
    ok = !why && orderMinesFleet(s, id, z);
    note = ok ? `${name} sails to lay a minefield ${seaWhere(s.seas[z]?.name ?? 'sea')}. Enemy ships there may lose a ship each month until they sweep it.` : why ?? 'It cannot lay mines there now.';
    return { ok, note, fly, flies, open: `fleet:${part[1]}`, view: view() };
  }
  if (part[0] === 'shadowrule' || part[0] === 'voyagelogrule' || part[0] === 'rearbridgesrule') {
    // (Release 2: shadow.ts, voyage.ts, rearguard.ts) Shadowing, the voyage log and the rearguards' bridges, each switched in any month.
    const on = part[1] === 'on';
    if (part[0] === 'shadowrule') setShadow(s, on);
    else if (part[0] === 'voyagelogrule') setVoyageLog(s, on);
    else setRearBridges(s, on);
    ok = true;
    note = part[0] === 'shadowrule'
      ? (shadowOn(s) ? 'Shadowing is on: a fleet of cruisers can be set on an enemy fleet from its page. It follows it, keeps it identified for you and reports where it goes each month.' : 'Shadowing is off: every shadow ends where it stands.')
      : part[0] === 'voyagelogrule'
        ? (voyageOn(s) ? 'The voyage log is on: each fleet writes where it was and what it fought at every month\'s end, on its page.' : 'The voyage log is off: nothing more is written, and the logs are kept for when it is back on.')
        : (rearBridgesOn(s) ? 'Rearguards blow the bridges: a rearguard lays charges on the bridges behind it, and if its province is lost they go up almost every time.' : on ? 'Rearguards will blow the bridges once rearguards are on.' : 'Rearguards no longer lay charges: bridges behind them go up on the usual chance.');
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'sailorsrule') {
    // (Release 2, the sea field's sailor rules: battle/sea/ticket.ts) Men in the water, switched by the player in any month.
    const on = part[1] === 'on';
    setSailors(s, on);
    ok = true;
    note = sailorsOn(s)
      ? 'Sailor rules are on: in fleet actions fought live on the sea field, men go into the water when a ship goes down, and the side left holding the water picks up who it can.'
      : on ? 'Sailor rules work in the grand campaign only.' : 'Sailor rules are off.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'ownwaterrule') {
    // (Release 2, the sea field's own water: battle/sea/ticket.ts) Captains mind their own side's torpedoes, switched by
    // the player in any month.
    const on = part[1] === 'on';
    setOwnWater(s, on);
    ok = true;
    note = ownWaterOn(s)
      ? "Friendly torpedoes are watched: in fleet actions fought live on the sea field, a destroyer holds its torpedoes while one of its own ships is in their way, and ships keep out of the way of their own side's torpedoes."
      : on ? 'Watching for friendly torpedoes works in the grand campaign only.' : 'Friendly torpedoes are no longer watched.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'fleetshadow') {
    // (Release 2, shadow.ts) 'fleetshadow:<fleet>:<enemy fleet>' sets it to shadow that fleet; 'fleetshadow:<fleet>:off' ends it.
    const id = Number(part[1]);
    const name = s.fleets.find((x) => x.id === id)?.name ?? 'The fleet';
    if (part[2] === 'off') {
      ok = stopShadowFleet(s, id);
      note = ok ? `${name} stops shadowing: it stays where it is, under your orders.` : 'It is not shadowing anything.';
    } else {
      const why = whyNotShadowFleet(s, id, Number(part[2]));
      ok = !why && orderShadowFleet(s, id, Number(part[2]));
      const f = s.fleets.find((x) => x.id === id);
      note = ok && f ? `${name}: ${shadowLine(s, f)}` : why ?? 'It cannot shadow that fleet now.';
    }
    return { ok, note, fly, flies, open: `fleet:${part[1]}`, view: view() };
  }
  if (part[0] === 'teamsrule') {
    // (Release 2, teams.ts) Machine-gun and mortar brigades, switched by the player in any month. Off stops new ones being
    // ordered, his and the computer's; brigades already raised stay with their armies.
    setTeams(s, part[1] === 'on');
    ok = true;
    note = teamsOn(s)
      ? 'Machine gun and mortar brigades are on: you and every other power can raise them, the way artillery is raised. They fight beside your corps, never alone: the machine guns stiffen a defence against men on foot, the mortars break up the works an attack goes in against.'
      : 'Machine gun and mortar brigades are off: no new ones can be raised. Brigades already raised stay with their armies.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'fromwaitrule') {
    // (Release 2, arrivalwaits.ts) Arrivals wait while their corps are at the front, switched by the player in any month
    // of a grand campaign. Off, a row waiting this month forms next month wherever its corps stand.
    ok = setFromWait(s, part[1] === 'on');
    // (Its words are arrivalwaits.ts's, FROMWAIT_ROW: the bridge holds none of its own.)
    note = !ok ? FROMWAIT_ROW.refused : fromWaitOn(s) ? FROMWAIT_ROW.on : FROMWAIT_ROW.off;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'fleetwhyrule') {
    // (Release 2, fleetwhy.ts) The admirals' reasons, switched by the player in any month.
    setFleetWhy(s, part[1] === 'on');
    ok = true;
    note = fleetWhyOn(s)
      ? 'The admirals give their reasons: from their next month each fleet they order says on its page why it is where it is.'
      : 'The admirals give no reasons: their month ends in one line of news, as before.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'taskforcerule') {
    // (Release 2, taskforce.ts) Task forces, switched by the player in any month.
    setTaskForce(s, part[1] === 'on');
    ok = true;
    note = taskForceOn(s)
      ? 'Task forces are on: send a fleet out on a job, then MAKE IT A TASK FORCE on its page. It refits when worn and goes back to that job when fit, until you change it.'
      : 'Task forces are off: every fleet does what you last told it, and no more.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'taskforce') {
    // (Release 2, taskforce.ts) 'taskforce:<fleet>:on|off': its job made a standing order, or the order taken down.
    const id = Number(part[1]);
    const name = s.fleets.find((x) => x.id === id)?.name ?? 'The fleet';
    if (part[2] === 'off') {
      ok = releaseTaskForce(s, id);
      note = ok ? `${name} is no longer a task force: it stays where it is, under your orders.` : 'It is not a task force.';
    } else {
      const why = whyNotTaskForce(s, id);
      ok = !why && orderTaskForce(s, id);
      const f = s.fleets.find((x) => x.id === id);
      note = ok && f ? `${name} is a task force: ${taskLine(s, f).replace(/^Task force: /, '')}` : why ?? 'It cannot be made a task force now.';
    }
    return { ok, note, fly, flies, open: `fleet:${part[1]}`, view: view() };
  }
  if (part[0] === 'breakuprule') {
    // (Release 2, breakup.ts) Breaking corps up, switched by the player in any month.
    setBreakUp(s, part[1] === 'on');
    ok = true;
    note = breakUpOn(s)
      ? 'Breaking corps up is on: pick divisions on a corps\' card in the tray and SPLIT OFF makes them a corps of their own; REJOIN puts them back.'
      : 'Breaking corps up is off: a corps moves and fights whole.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'breakup') {
    // (Release 2, breakup.ts; Brian 24 November 2026 18:02Z) 'breakup:<corps>:<slot,slot>': the divisions picked on the
    // corps' card, by their place in it from 0, split off as a corps of their own where it stands.
    const c = s.corps.find((x) => x.id === Number(part[1]) && !x.dead);
    const slots = (part[2] ?? '').split(',').filter((x) => x !== '').map(Number);
    const why = whyNotBreakUp(s, c, slots);
    const made = !why && c ? breakCorps(s, c, slots) : null;
    ok = !!made;
    note = made && c ? `${made.name} ${made.divs === 1 ? 'is' : 'are'} split off from ${c.name}, and stand${made.divs === 1 ? 's' : ''} at ${s.regions[c.reg]?.name ?? 'the same place'} as a corps of ${made.divs === 1 ? 'its' : 'their'} own.` : why ?? 'Those divisions cannot be split off now.';
    return { ok, note, fly, flies: [], open: '', made: made?.id ?? -1, view: view() };
  }
  if (part[0] === 'rejoin') {
    // (Release 2, breakup.ts) 'rejoin:<part>:<into>': a part goes back into the corps it was split from, or another part of it.
    const a = s.corps.find((x) => x.id === Number(part[1]) && !x.dead), b = s.corps.find((x) => x.id === Number(part[2]) && !x.dead);
    const why = whyNotRejoin(s, a, b);
    const name = a?.name ?? '';
    ok = !why && !!a && !!b && rejoinCorps(s, a, b);
    note = ok && b ? `${name} rejoins ${b.name}: ${b.divs} division${b.divs === 1 ? '' : 's'} together again.` : why ?? 'They cannot be put back together now.';
    return { ok, note, fly, flies: [], open: '', joined: ok ? Number(part[2]) : -1, view: view() };
  }
  if (part[0] === 'fleetattackrule') {
    // (Release 2, fleetattack.ts) Fleets sent straight at the enemy, switched by the player in any month.
    setFleetAttack(s, part[1] === 'on');
    ok = true;
    note = fleetAttackOn(s)
      ? 'Fleet attacks are on: drop one of your fleets on an enemy fleet in reach, and the battle is fought at once, at any odds.'
      : 'Fleet attacks are off: fleets meet only at the month\'s end, where an admiral thinks the odds good enough.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'townqueuerule') {
    // (Release 2, townqueue.ts) A queue for a town, switched by the player in any month.
    setTownQueue(s, part[1] === 'on');
    ok = true;
    note = townQueueOn(s)
      ? 'Building queues are on: a town can be given its next buildings in order, and each is ordered for you at the opening of your month, once the builders there are free and the treasury can pay, at that day\'s price.'
      : 'Building queues are off, and every queue is gone. Nothing on them had been paid.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'queue' || part[0] === 'unqueue') {
    // (Release 2, townqueue.ts) A building queued for one of the player's towns, or taken off its queue. Nothing is paid either way.
    const at = Number(part[1]), r = s.regions[at], me = s.human;
    const town = townBuildings(s, at)?.town ?? r?.name ?? 'the town';
    if (!me || !humanUp(s) || onEve(s)) {
      ok = false;
      note = 'It is not your month.';
    } else if (part[0] === 'queue') {
      const why = whyNotQueue(s, me, at, part[2]);
      const q = why ? null : addQueue(s, me, at, part[2]);
      ok = !!q;
      note = q ? `${upFirst(queuedName(s, q))} is queued. It is ordered for you at the opening of a month, once the builders at ${town} are free and the treasury can pay, at that day's price.` : why ?? 'That cannot be queued now.';
    } else {
      const q = queuedAt(s, me, at)[Number(part[2])];
      ok = !!q && dropQueue(s, me, at, Number(part[2]));
      note = ok && q ? `${upFirst(queuedName(s, q))} comes off the queue. Nothing had been paid for it.` : 'That is not on the queue.';
    }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'citydefencesrule') {
    // (Release 2, citydefences.ts) City defences, switched by the player in any month.
    setCityDefences(s, part[1] === 'on');
    ok = true;
    note = cityDefencesOn(s)
      ? 'Searchlights to build beside the anti-aircraft guns. By night the guns fire almost blind unless Fighter control\'s radar lays them; searchlights help the radar-laid guns and the night fighters, and fail under cloud and against very large raids. A garrison digs in to the town it holds, a month at a time for up to three months' + (flakGroundOn(s) ? ', and the town\'s heavy guns fire on attacking tanks: if the town is stormed, one level of them is lost with it.' : '.')
      : 'Off, the guns are as good by night as by day, and a town is only as strong as its walls and forts.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'settledtownsrule') {
    // (Release 2, buildings.ts) Conquered towns settle, switched by the player in any month.
    setSettledTowns(s, part[1] === 'on');
    ok = true;
    note = settledTownsOn(s)
      ? 'Conquered towns settle: a few months after you take a town, every kind of building and works can go up there. Its schools, drill grounds and trade houses then serve you as at home; its pay stays at the conquered share.'
      : 'Conquered towns stay as they were: of the buildings only administration and medicine can go up there, and no factories, shipyards or fortifications.';
    return { ok, note, fly, flies, open, view: view() };
  }
  // (Release 2, buildings.ts; Brian 9 December 2026 18:14Z, "yes to 1 and 2": three ideas for a town's buildings, each switched in any month.)
  if (part[0] === 'secondyardrule') {
    setYards(s, part[1] === 'on');
    ok = true;
    note = yardsOn(s)
      ? `A city or a capital can be given a second builders' yard for ${shown(CIVIC.yard.cost).toLocaleString('en-US')}, paid once: two of its buildings then go up at the same time, never two levels of one line. Press SECOND YARD on its BUILD board.`
      : 'Every town puts up one building at a time. A yard already paid for stays with its town and works again if this is switched back on.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'towntitlesrule') {
    setTitles(s, part[1] === 'on');
    ok = true;
    note = titlesOn(s)
      ? 'A town with all three buildings of one kind (a market hall, a merchant quarter and an exchange) earns a title, such as market town, college town or garrison town, and that kind of building does a fifth more there. The title shows on the BUILD board.'
      : 'Towns carry no titles, and every building does as much in one town as in another of its size.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'bombedbuildingsrule') {
    setBombed(s, part[1] === 'on');
    ok = true;
    note = bombedOn(s)
      ? "A heavy bombing raid can bring one of a town's buildings down a level. What came down lies in rubble and is rebuilt for half its price, in half the time. Farms lie outside the towns and are never hit."
      : "Bombs damage a town's pay until it is repaired, but its buildings stand.";
    return { ok, note, fly, flies, open, view: view() };
  }
  // (Release 2, buildings.ts; Brian 9 December 2026, "yes to add": three more ideas for a town, each switched in any month.)
  // (Release 2, railtowns.ts; Brian 10 December 2026, "yes to all": rail towns, evacuate the works, builders or soldiers, each switched in any month.)
  if (part[0] === 'railtownsrule') {
    setRailTowns(s, part[1] === 'on');
    ok = true;
    note = railTownsOn(s)
      ? 'Towns on a working railway get their materials by train: town buildings cost 10% less there, and at a junction of four lines or more 20% less and a month sooner. Where a town\'s line is cut, its building slows until engineers relay it.'
      : 'A town builds at the same price and speed whatever its railway.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'evacworksrule') {
    setEvacWorks(s, part[1] === 'on');
    ok = true;
    note = evacWorksOn(s)
      ? `With the enemy at a town's door, one of its factories a month can go by train to the safest town your lines reach: ${CIVIC.evac.months} months without its output, and it works again there. Press EVACUATE on the town's BUILD board.`
      : 'Factories stay where they are. Those already on the trains still arrive.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'builderssoldiersrule') {
    setBuildersSoldiers(s, part[1] === 'on');
    ok = true;
    note = buildersSoldiersOn(s)
      ? `Raising ${CIVIC.raise.many} corps or more at one town in a month takes the men off its building sites: what is going up there will be a month later.`
      : 'Raising corps takes no men off the building sites.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'townsgrowrule') {
    setTownsGrow(s, part[1] === 'on');
    ok = true;
    note = townsGrowOn(s)
      ? `A busy town grows: once every plot is built, at level ${CIVIC.grow.levels} on average, it opens a new plot after ${CIVIC.grow.months} months, up to ${CIVIC.grow.most} more. A town in ruins or held by an enemy does not grow.`
      : 'Towns keep the plots they began the war with. Plots already grown are kept and come back if this is switched on again.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'governorsrule') {
    setGovernors(s, part[1] === 'on');
    ok = true;
    note = governorsOn(s)
      ? `A town can be given a governor for ${shown(CIVIC.governors.cost).toLocaleString('en-US')}, paid once: a builder (buildings go up faster), a merchant (the town earns more) or a hard-liner (order when the war goes badly). Name one on a town's BUILD board.`
      : 'Towns run themselves. Governors already named come back if this is switched on again.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'sheltersrule') {
    setShelters(s, part[1] === 'on');
    ok = true;
    note = sheltersOn(s)
      ? `A town can dig air-raid shelters for ${shown(CIVIC.shelters.cost).toLocaleString('en-US')}, paid once: a raid is then half as likely to bring one of its buildings down. Dig them on a town's BUILD board.`
      : 'No town digs shelters. Shelters already dug come back if this is switched on again.';
    return { ok, note, fly, flies, open, view: view() };
  }
  // (The UI director's words for the notes below, 27 Nov 2026 16:03Z: ui-director/units-decide-true-reach-rows-UI-MARKS.md, "True reach as built".)
  if (part[0] === 'truereachrule') {
    // (Release 2, game.ts) True reach, switched only as a September 1939 war opens (trueReachSettable).
    ok = setTrueReach(s, part[1] === 'on');
    note = !ok
      ? 'Whether supply ships need a way through can be set only in the first month of a campaign begun in September 1939.'
      : trueReach(s)
        ? "Supply ships now need a way through: a port is fed only by ships that can sail there by seas open to them, its allies' too, so a port the enemy cuts off by sea lives on its own stores."
        : 'Supply ships no longer need a way through: ports are fed as before.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'columns') {
    // (Release 2, columns.ts) Supply columns, switched in the campaign's opening month only.
    ok = setColumns(s, part[1] === 'on');
    note = !ok
      ? 'Supply columns can be switched only in the campaign\'s first month.'
      : columnsAreOn(s)
        ? 'Supply columns are on: each month lorries carry the supplies from the railhead to the armies beyond it, and enemy aircraft and partisans can catch them on the road.'
        : 'Supply columns are off: the armies beyond the railhead are fed as before.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'logistics') {
    // (Release 2, logistics.ts) The three supply orders, each its own switch, set in the campaign's opening month only.
    const which = part[1] as LogisticsSwitch;
    const label = which === 'lorryShift' ? 'Moving the lorries' : which === 'wagons' ? 'Horse-drawn wagons' : 'Forward dumps';
    ok = (which === 'lorryShift' || which === 'wagons' || which === 'dumps') && setLogistics(s, which, part[2] === 'on');
    note = !ok
      ? `${label} can be switched only in the campaign's first month.`
      : `${label} ${logisticsSet(s, which) ? `${which === 'dumps' ? 'are' : which === 'wagons' ? 'are' : 'is'} on${columnsAreOn(s) ? '' : ' (they work only with the supply columns on)'}.` : `${which === 'lorryShift' ? 'is' : 'are'} off.`}`;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'crewrollrule') {
    // (Release 2, airpages.ts) The bomber crews' page, switched in any month: it shows the records and moves none.
    ok = setCrewRoll(s, part[1] === 'on');
    note = crewRollOn(s)
      ? "Bomber crews by name: a bomber group's page has THE CREWS, its bombers one by one with the missions each has flown and how near each crew is to the end of its tour."
      : "Bomber crews by name are off: the group's page has no list of its crews. Their tours go on as before.";
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'diaryrule') {
    // (Release 2, diary.ts) The war diary, switched in any month: words only.
    ok = setDiary(s, part[1] === 'on');
    note = diaryOn(s)
      ? "The war diary is on: as each of your months opens, one entry for the month gone, its best and its worst, in the news and on THE WAR DIARY (from the month's report)."
      : 'The war diary is off, and what was set down in it is gone.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'heldlinerule') {
    // (Release 2, heldline.ts) The 'held the line' medal, switched in any month.
    ok = setHeld(s, part[1] === 'on');
    note = heldOn(s)
      ? "Held the line is on: a corps that holds its ground when the attack had three chances in four of carrying it, or better, earns the medal, and its morale settles a little higher for the rest of the war. The same for every army."
      : 'Held the line is off: no medal is given, and those given are taken back.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'armisticearmyrule') {
    // (Release 2, armistice.ts) The Armistice Army, switched in any month; it acts on the day France signs.
    ok = setArmisticeArmy(s, part[1] === 'on');
    const signed = !s.nations.FRA?.alive || !!s.nations.VIC?.alive;
    note = armisticeArmyOn(s)
      ? `The Armistice Army is on: if France signs an armistice, the French troops standing in the south stay under arms for the new government at Vichy, up to ${ARMISTICE.army.most} divisions without tanks or heavy guns, and one corps guards its capital.${signed ? ' In this war France has already fallen, so nothing changes.' : ''}`
      : `The Armistice Army is off: an armistice disbands every French corps in France, and Vichy France is left with its troops overseas only.${signed && s.nations.VIC?.alive ? ' The army Vichy France has now stays.' : ''}`;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'wornoutrule') {
    // (Release 2, wornout.ts) Worn out in the line, switched in any month.
    ok = setWorn(s, part[1] === 'on');
    note = wornOn(s)
      // (The design director, 18:51Z: words true by the code. Rest is one fact, read by morale and wear alike.)
      ? `Worn out in the line is on: every month a corps fights, or marches or goes without supply with the enemy next door, it loses a little of its edge, up to ${Math.round(WORN.most * 100)}% weaker. A whole month in supply with no march and no fight brings it all back, even in the line. The same for every army.`
      : 'Worn out in the line is off: every corps has its edge back.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'splitsalerule') {
    // (Release 2, bargains.ts; Brian 8 December 2026 23:03Z) Split the sale, switched in any month.
    ok = setSplitSale(s, part[1] === 'on') === (part[1] === 'on');
    note = splitSaleOn(s)
      ? `Split the sale is on: when bids stand from both sides for a neutral's goods, the seller may sell half to each. Each side's best bidder takes half the goods for half its bid, and neither side's patience with the seller falls for it.${bargainRules(s) ? '' : ' It works only with Neutral war sales on.'}`
      : 'Split the sale is off: a neutral sells each of its goods to one buyer.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'borderwatchrule') {
    // (Release 2, watch.ts; Brian 8 December 2026 23:03Z) The border watch, switched in any month.
    ok = setWatch(s, part[1] === 'on') === (part[1] === 'on');
    note = watchOn(s)
      ? `The border watch is on: a country at peace outside both alliances may pay ${Math.round(WATCH.share * 100)}% of its income a month to man its frontier. While it does, nobody catches it by surprise, and a great power needs ${WATCH.odds === 2 ? 'twice' : `${WATCH.odds} times`} the odds before it presses a claim on its ground.`
      : 'The border watch is off: no country keeps one, and none is paid for.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'weatherrule' || part[0] === 'wxstationsrule' || part[0] === 'squeezerule') {
    // (Release 2; Brian 22 December 2026, "go") The weather, weather stations, squeezing the occupied land, each switched in any month.
    const set = skyLandRule(s, part[0], part[1] === 'on');
    if (set) return { ok: set.ok, note: set.note, fly, flies, open, view: view() };
  }
  if (part[0] === 'stormwaitrule' || part[0] === 'breadrule') {
    // (Release 2; Brian 23 December 2026, "keep going") Attacking under a storm and bread trains, each switched in any month.
    const set = stormBreadRule(s, part[0], part[1] === 'on');
    if (set) return { ok: set.ok, note: set.note, fly, flies, open, view: view() };
  }
  if (part[0] === 'surplusrule') {
    // (Release 2, surplus.ts; Brian 8 December 2026 23:03Z) Surplus arms, switched in any month.
    ok = setSurplus(s, part[1] === 'on') === (part[1] === 'on');
    note = surplusOn(s)
      ? `Surplus arms are on: a smaller country may buy a great power's older fighters or tanks at ${Math.round(SURPLUS.price * 100)}% of their price new, from any great power at war with nobody. They arrive ${SURPLUS.months.ftr} to ${SURPLUS.months.arm} months later, ${Math.round(SURPLUS.worn * 100)}% of them fit to fight. See ARMS AND THE BORDER in the foreign office.`
      : 'Surplus arms are off: nothing new is bought from old stocks. What is on the way still comes.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'vetcadresrule' || part[0] === 'rushrule' || part[0] === 'refillrule') {
    // (Release 2, unitcards.ts; Brian 9 December 2026 17:59Z, yes to all three) The unit cards' ideas, each switched in any month.
    const on = part[1] === 'on';
    if (part[0] === 'vetcadresrule') {
      ok = setVetCadres(s, on) === on;
      note = vetCadresOn(s)
        ? `Veteran cadres are on: a new corps can be raised round men from a corps that is ${grade(CADRE.minXp).toLowerCase()} or better. The new corps starts with some of their experience; the old one gives ${Math.round(CADRE.str * 100)}% of its men and can give again after ${CADRE.every} months. Press VETERANS on a corps' card on the TROOPS board.`
        : 'Veteran cadres are off: new corps are raised from new men. A corps already forming round veterans still forms.';
    } else if (part[0] === 'rushrule') {
      ok = setRush(s, on) === on;
      note = rushOn(s)
        ? `Rush orders are on: a corps that is forming can be brought on a month sooner for ${Math.round(RUSH.price * 100)}% of a new corps' price, at most ${Math.round(RUSH.most * 100)}% of its months, and it starts a little greener. Press RUSH on its card.`
        : 'Rush orders are off: corps form in their own time. Months already cut stay cut.';
    } else {
      ok = setRefill(s, on) === on;
      note = refillOn(s)
        ? `Refill from the card is on: a worn corps can be sent its replacements at once, at ${REFILL.premium === 2 ? 'twice' : `${REFILL.premium} times`} the drafts' price. They reach it whole as your next month opens, if its supply line is open. Press REFILL on its card.`
        : 'Refill from the card is off: worn corps are made good by the month\'s drafts. Replacements already paid for still go out.';
    }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'retrainrule' || part[0] === 'owncorpsrule' || part[0] === 'traitsrule') {
    // (Release 2, unitcards.ts; Brian 9 December 2026 20:49Z "yes to add") The second three, each switched in any month.
    const on = part[1] === 'on';
    if (part[0] === 'retrainrule') {
      ok = setRetrain(s, on) === on;
      note = retrainOn(s)
        ? `Retraining is on: a corps standing quiet at home can be retrained as another arm, infantry as tanks or cavalry as motorised infantry. It keeps its name, its record and its men, and ${Math.round(RETRAIN.keep * 100)}% of its experience, for ${Math.round(RETRAIN.price * 100)}% of a new corps' price. Press RETRAIN on its card.`
        : 'Retraining is off: a corps keeps its arm. One already retraining finishes.';
    } else if (part[0] === 'owncorpsrule') {
      ok = setOwnCorps(s, on) === on;
      note = ownCorpsOn(s)
        ? `Build your own corps is on: pick a new corps' size on its card, ${SIZES.least} to ${SIZES.most} divisions, each at its share of the price. A corps bigger than its arm's usual takes ${SIZES.slower === 1 ? 'a month' : `${SIZES.slower} months`} longer for each extra division.`
        : 'Build your own corps is off: new corps are raised at their arm\'s usual size. Those already ordered form as ordered.';
    } else {
      ok = setTraits(s, on) === on;
      note = traitsOn(s)
        ? `Battle traits are on: a corps that becomes ${grade(TRAITS.minXp).toLowerCase()} learns one specialty, street fighting, river crossing, winter fighting or rough ground, and fights ${Math.round(TRAITS.gain * 100)}% stronger where it applies. Pick yours on its card; every army's veterans learn theirs.`
        : 'Battle traits are off: no specialty counts in battle. Those already learned are kept for when they are on again.';
    }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'habitsrule' || part[0] === 'handdownrule' || part[0] === 'groupsrule') {
    // (Release 2, unitcards.ts; Brian 10 December 2026 13:26Z "yes to all") The third three, each switched in any month.
    const on = part[1] === 'on';
    if (part[0] === 'habitsrule') {
      ok = setOldHabits(s, on) === on;
      note = oldHabitsOn(s)
        ? `Old habits are on: a corps that has just retrained fights its first battle the old way, ${Math.round((1 - HABITS.mul) * 100)}% weaker, unless a general who knows its new arm leads it. One battle and it has learned.`
        : 'Old habits are off: a retrained corps fights as its new arm from the first.';
    } else if (part[0] === 'handdownrule') {
      ok = setHandDown(s, on) === on;
      note = handDownOn(s)
        ? `Hand-me-down guns are on: a corps that retrains leaves its old guns in the depot there, and the next corps of that arm raised there within ${HAND_DOWN.months} months costs ${Math.round(HAND_DOWN.off * 100)}% less.`
        : 'Hand-me-down guns are off: every new corps is paid for in full. The guns already in the depots stay there.';
    } else {
      ok = setBattleGroups(s, on) === on;
      note = battleGroupsOn(s)
        ? 'Battle groups are on: a corps can lend one division to a corps of the other arm beside it, tanks to men on foot or men on foot to tanks. They fight together, stronger where both arms help. Press LEND A DIVISION on its card.'
        : 'Battle groups are off: every lent division has gone back to its own corps.';
    }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'lend') {
    // (Release 2, unitcards.ts 'Battle groups') 'lend:<corps id>:<to corps id>' and 'lend:back:<corps id>' (either half).
    const nat = s.human;
    let why: string | null = !nat || !humanUp(s) || onEve(s) ? 'It is not your month.' : null;
    const back = part[1] === 'back';
    const c = s.corps.find((x) => x.id === Number(back ? part[2] : part[1]));
    const pair = c && back ? groupOf(s, c) : null;
    const lentName = pair?.to.lent?.name ?? 'lent division';
    if (!why) why = back ? orderCallBack(s, Number(part[2])) : orderLend(s, Number(part[1]), Number(part[2]));
    if (!why && c) {
      const to = back ? pair?.to : s.corps.find((x) => x.id === Number(part[2]));
      note = back ? `The ${lentName} is back with ${pair?.from.name ?? 'its own corps'}.` : `${c.name} lends the ${to?.lent?.name ?? 'division'} to ${to?.name ?? 'its battle group'}.`;
    }
    ok = why === null;
    if (why) note = why;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'retrain' || part[0] === 'trait') {
    // (Release 2, unitcards.ts) 'retrain:<corps id>:<arm>', 'retrain:back:<corps id>' and 'trait:<corps id>:<specialty>'.
    const nat = s.human;
    let why: string | null = !nat || !humanUp(s) || onEve(s) ? 'It is not your month.' : null;
    const back = part[1] === 'back';
    const id = Number(back ? part[2] : part[1]);
    const c = s.corps.find((x) => x.id === id);
    if (!why && part[0] === 'retrain') {
      why = back ? cancelRetrain(s, id) : orderRetrain(s, id, part[2] as Kind);
      if (!why && c) note = back ? `${c.name} is back from retraining; the money is returned.` : `${c.name} retrains as ${ARM_WORDS[part[2]] ?? part[2]}, ready by ${turnToDate(c.retrain!.eta).label}.`;
    } else if (!why) {
      why = orderTrait(s, id, part[2]);
      if (!why && c) note = `${c.name} takes up ${TRAITS.list[part[2]].name.toLowerCase()}: ${Math.round(TRAITS.gain * 100)}% stronger there.`;
    }
    ok = why === null;
    if (why) note = why;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'vetraise' || part[0] === 'rush' || part[0] === 'refill') {
    // (Release 2, unitcards.ts) The player's orders from the cards: 'vetraise:<kind>' (with the province as region),
    // 'rush:<order id>', 'refill:<corps id>' and 'refill:back:<corps id>'.
    const nat = s.human;
    let why: string | null = !nat || !humanUp(s) || onEve(s) ? 'It is not your month.' : null;
    if (!why && part[0] === 'vetraise') {
      const t = vetTerms(s, nat!, part[1] as Kind, region);
      why = whyNoVet(s, nat!, part[1] as Kind);
      // ('vetraise:<kind>:<divisions>': at the size picked on the card, release 2's 'Build your own corps'.)
      const sized = part[2] !== undefined && ownCorpsOn(s) ? Number(part[2]) : null;
      if (!why && sized !== null && sized !== PRODUCTION.builds[part[1] as Kind]?.divs) why = whyNoSize(s, nat!, part[1] as Kind, sized, region);
      const b = why ? null : sized !== null ? orderVetSized(s, nat!, part[1] as Kind, region, sized) : orderVetCorps(s, nat!, part[1] as Kind, region);
      if (!why && !b) why = 'That corps cannot be raised here now.';
      // (Short, the Mac's pictures of 9 December: the long note ran under NEXT ARMY. The place, the grade and the men given are on the card.)
      if (b && t) note = `${b.name} forms by ${turnToDate(b.eta).label}, round veterans of ${t.donor.name}.`;
    } else if (!why && part[0] === 'rush') {
      const b = s.nations[nat!].queue.find((x) => x.id === Number(part[1]));
      why = orderRush(s, nat!, Number(part[1]));
      if (!why && b) note = `${b.name} is rushed: it now forms by ${turnToDate(b.eta).label}.`;
    } else if (!why && part[0] === 'refill') {
      const back = part[1] === 'back';
      const id = Number(back ? part[2] : part[1]);
      const c = s.corps.find((x) => x.id === id);
      why = back ? cancelRefill(s, id) : orderRefill(s, id);
      if (!why && c) note = back ? `${c.name}'s replacements are called back, and the money returned.` : `Replacements reach ${c.name} whole as your next month opens.`;
    }
    ok = why === null;
    if (why) note = why;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'watch' && (part[1] === 'on' || part[1] === 'off')) {
    // (Release 2, watch.ts) The player keeps a watch on his frontier, or stands it down.
    const nat = s.human;
    const why = !nat || !humanUp(s) || onEve(s) ? 'It is not your month.' : orderWatch(s, nat, part[1] === 'on');
    ok = why === null;
    note = why ?? (part[1] === 'on' ? `The border watch is kept: men on every road in, at ${moneyWords(watchCost(s, nat!))} a month.` : 'The border watch stands down.');
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'wx' || (part[0] === 'land' && (part[1] === 'take' || part[1] === 'ease'))) {
    // (Release 2; Brian 22 December 2026, "go") Weather stations and the occupied land, from their rooms (sky-land-pages.ts).
    const done = skyLandAct(s, part, humanUp(s) && !onEve(s));
    if (done) return { ok: done.ok, note: done.note, fly, flies, open, view: view() };
  }
  if (part[0] === 'stormwait' || (part[0] === 'bread' && part.length >= 3)) {
    // (Release 2; Brian 23 December 2026, "keep going") An army told to wait for a storm, and bread trains (storm-bread-pages.ts).
    const done = stormBreadAct(s, part, humanUp(s) && !onEve(s));
    if (done) return { ok: done.ok, note: done.note, fly, flies, open, view: view() };
  }
  if (part[0] === 'surplus' && part[1] === 'buy') {
    // (Release 2, surplus.ts) The player buys from a great power's old stocks: 'surplus:buy:<seller>:<ftr|arm>'.
    const nat = s.human;
    const why = !nat || !humanUp(s) || onEve(s) ? 'It is not your month.' : orderSurplus(s, nat, part[2], part[3] as SurplusKind);
    ok = why === null;
    note = why ?? `Ordered from ${theName(s, part[2])}'s old stocks: ${part[3] === 'ftr' ? `${surplusCount()} fighters arrive in ${SURPLUS.months.ftr} months` : `a corps of tanks arrives in ${SURPLUS.months.arm} months`}. If ${theName(s, part[2])} goes to war first, it keeps them and the money comes back.`;
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'bargainsrule') {
    // (Release 2, bargains.ts; Brian 8 December 2026, as Sweden) The neutrals' war sales, switched in any month.
    ok = setBargains(s, part[1] === 'on') === (part[1] === 'on');
    note = bargainRules(s)
      ? 'Neutral war sales are on: a country outside the war sells its goods (Swedish iron ore, Turkish chrome, Spanish wolfram, Argentine beef and the rest) to one country at war for a term, for money every month. When a term ends the countries at war bid and the seller chooses; where you are the seller, you choose.'
      : 'Neutral war sales are off: no neutral sells to the countries at war, and no bids are made.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'gunsbyresearchrule') {
    // (Release 2, support.ts; the land playtest of 15 December 2026, ODDS-4) Anti-tank guns by research, switched in any month.
    const on = part[1] === 'on';
    ok = setGunsByResearch(s, on) === on;
    note = gunsByResearchOn(s)
      ? "Anti-tank guns by research are on: a line's own anti-tank guns are the ones its country has researched (Anti-tank guns, then Submachine guns and mortars), never the year's, and attacking tanks are measured against the tanks those guns were made to stop. The same two armies get the same odds in any year."
      : "Anti-tank guns by research are off: a line's anti-tank guns, and the tanks they are measured against, go by the year.";
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'realluckrule') {
    // (Release 2, realluck.ts; the land playtest of 15 December 2026, ODDS-6 to ODDS-8; Brian, 22 December 2026) Luck like real battles, switched in any month.
    const on = part[1] === 'on';
    ok = setRealLuck(s, on) === on;
    note = realLuckOn(s)
      ? 'Luck like real battles is on: a land attack wins about as often as attacks at the same odds did in 457 real battles. An even fight is won a little more than half the time, three to one about 85 times in 100, and no odds make it sure. Each army has its own breaking point, new in every battle, so the losses differ too. The chance on the card is the chance you get, whether you fight the battle or your staff does.'
      : 'Luck like real battles is off: luck moves a battle by a fifth at most, so a small edge nearly always wins, and a beaten army always loses about the same share.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'tankstandrule') {
    // (Release 2, tankcard.ts; the land playtest of 15 December 2026, ODDS-5) Tanks can hold against tanks, switched in any month.
    const on = part[1] === 'on';
    ok = setTankStand(s, on) === on;
    note = tankStandOn(s)
      ? 'Tanks can hold against tanks: a defending tank corps counts for as much as an attacking one, and a little more for firing from cover, against the part of an attack that is itself tanks. Two equal tank armies meet at about even odds. Against men on foot nothing changes.'
      : 'Tanks can hold against tanks is off: a defending tank corps counts for less than half of an attacking one, whatever it meets.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'tankworthrule') {
    // (Release 2, tankcard.ts; the land playtest of 15 December 2026, ODDS-2) The odds count how good the tanks are, switched in any month.
    const on = part[1] === 'on';
    ok = setTankWorth(s, on) === on;
    note = tankWorthOn(s)
      ? "The odds count how good the tanks are: where tanks meet tanks, whose guns get through whose armour is in the odds before the battle, as it is in the battle itself. Each country's tanks are the ones it has researched."
      : 'The odds do not count how good the tanks are: a tank corps is a tank corps on the card, and the difference shows only in the battle.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'interceptsrule') {
    // (Release 2, intercepts.ts) Radio intercepts, switched in any month. Words only.
    ok = setIntercepts(s, part[1] === 'on');
    note = interceptsOn(s)
      ? "Radio intercepts are on: when an enemy staff orders a main effort against you, and your codebreakers have built more of the Intelligence branch than it has of counter-intelligence, you may overhear the order where your front touches it. An enemy that has turned one of your agents can feed you a false one, and a false one always comes through unusually clear."
      : 'Radio intercepts are off: you learn an enemy\'s plans only from an agent on its books or from an ally.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'hospitalsrule') {
    // (Release 2, fieldhospitals.ts) Field hospitals, switched in any month.
    ok = setHosp(s, part[1] === 'on');
    note = hospOn(s)
      ? `Field hospitals are on: of what a corps loses in battle, about ${Math.round(HOSP.wounded * 100)} in 100 are wounded who can come back. While the corps is in supply about ${Math.round(HOSP.back * 100)} in 100 of them rejoin it each month, free, and more with a Medicine building near; cut off, some are lost. The same for every army.`
      : 'Field hospitals are off: battle losses are gone for good, and only new drafts refill a corps.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'dumpfiresrule') {
    // (Release 2, dumpfires.ts) Supply dumps that burn, switched in any month. They need the forward dumps, which a war
    // takes only as it opens: the setter will not turn them on in a war without them.
    ok = setDumpFires(s, part[1] === 'on');
    note = dumpFiresOn(s)
      ? `Supply dumps that burn are on: a forward dump badly bombed burns on the map, and the corps that draw their supply on it have ${FIRES.slow === 1 ? 'one move' : `${FIRES.slow} moves`} less the month after. The same for every army.`
      : part[1] === 'on' && !dumpsAreOn(s)
        ? 'Supply dumps that burn need the forward dumps, which a war takes only as it opens. This war has none, so they stay off. They reach new wars.'
        : 'Supply dumps that burn are off: a bombed dump loses what burned, and no more.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'pressedtanksrule') {
    // (Release 2, pressed.ts) Captured tanks pressed into service, switched in any month.
    ok = setPressed(s, part[1] === 'on');
    note = pressedOn(s)
      ? 'Captured tanks are pressed into service: after a battle won, the beaten side\'s tanks left on the field that can be got running again join the winner\'s armour that fought, in its colours, and wear out for want of spare parts. The same for every army.'
      : 'Captured tanks are not pressed into service: a win shows a few of them in the winner\'s paint, and no more.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'atomrule') {
    // (Release 2, atom.ts) The atomic project, switched in any month.
    ok = setAtom(s, part[1] === 'on');
    note = !ok ? 'The atomic project is part of the grand campaign only.' : atomOn(s) ? 'The atomic project is on: three steps of the Industry branch, then atomic plants that take a share of your earnings for years. Open THE ATOMIC PROJECT.' : 'The atomic project is off: its research leaves the tree, and no plants draw.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'atom') {
    // (Release 2, atom.ts) The player's orders for his atomic project.
    const nat = s.human;
    const r = Number(part[2]);
    // (The UI director under ruling 134(f): BACK on the raid card of a bomb raid, the safe answer, which Enter and Esc
    // give. The bomb stays in hand and nothing is set aside, so no other raid on that city can carry it by surprise.)
    if (part[1] === 'back') { if (nat) cancelAtomStrike(s); ok = true; note = 'The bomb stays in hand.'; }
    // (THE ATOMIC PROJECT opened by the 3D page, which does not ask for the page by TC.page: the chip has done its work.)
    else if (part[1] === 'seen') { const a = nat ? s.nations[nat]?.atom : undefined; if (a && (a.bombs ?? 0) > 0) a.seen = s.turn; ok = true; note = ''; return { ok, note, fly, flies, open: '', view: view() }; }
    else if (!nat || !humanUp(s) || onEve(s)) { ok = false; note = 'It is not your month.'; }
    else if (part[1] === 'begin') { const why = whyNotAtomPlants(s); ok = !why && orderAtomPlants(s); note = ok ? '' : why ?? 'The plants cannot be started now.'; }
    else if (part[1] === 'site') { ok = orderAtomSite(s, r); note = ok ? `The plants will stand at ${townName(s.regions[r])}.` : 'The plants cannot stand there.'; }
    else if (part[1] === 'pace') { ok = orderAtomPace(s, part[2] as AtomPace); note = ok ? `The plants draw at ${part[2]} pace: ${Math.round((ATOM_DATA.plants.pace[part[2] as AtomPace] ?? 0) * 100)}% of your earnings every month.` : ''; }
    else if (part[1] === 'pause' || part[1] === 'resume') { ok = orderAtomPause(s, part[1] === 'pause'); note = ok ? (part[1] === 'pause' ? 'The plants are stopped: they draw nothing, and their work stands.' : 'The plants draw their share again.') : ''; }
    else if (part[1] === 'making') { ok = orderAtomMaking(s, part[2] === 'on'); note = ok ? (part[2] === 'on' ? 'The plants make more bombs.' : 'The plants make no more bombs.') : ''; }
    else if (part[1] === 'arm') {
      const already = s.nations[nat].atom?.armed?.[0] === s.turn && s.nations[nat].atom?.armed?.[1] === r;
      const why = already ? null : whyNotAtomStrike(s, r);
      ok = already || (!why && orderAtomStrike(s, r));
      note = ok ? `Your next bombing raid on ${townName(s.regions[r])} this month carries the atomic bomb.` : why ?? 'The bomb cannot be carried there now.';
      // (The raid card for that city, with the staff's pick of groups, as a raid on the line is opened.)
      if (ok) open = `plan:bomb:${r}:${(() => { try { return weighRaid(s, 'bomb', r).picked.join('.'); } catch { return ''; } })()}`;
    }
    else if (part[1] === 'disarm') { ok = cancelAtomStrike(s); note = ok ? 'The bomb stays in hand.' : ''; }
    return { ok, note, fly, flies, open: open || (ok ? 'atom' : ''), view: view() };
  }
  if (part[0] === 'lorries') {
    // (Release 2, logistics.ts) The front the player's lorries go to first, or none.
    const nat = s.human;
    if (!nat || !humanUp(s) || onEve(s)) { ok = false; note = 'It is not your month.'; }
    else if (part[1] === 'first') { ok = setLorryFirst(s, nat, part[2] ?? ''); note = ok ? `From next month your lorries go first to the columns facing ${s.nations[part[2]]?.name ?? part[2]}, the biggest concentrations first.` : 'The lorries cannot be sent there.'; }
    else { ok = setLorryFirst(s, nat, ''); note = ok ? 'From next month every front gets the same share of what it needs.' : ''; }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'dump') {
    // (Release 2, logistics.ts) A forward dump ordered, or taken back in the month it was ordered.
    const nat = s.human;
    if (!nat || !humanUp(s) || onEve(s)) { ok = false; note = 'It is not your month.'; }
    else if (part[1] === 'cancel') { ok = cancelDump(s, nat, Number(part[2])); note = ok ? 'The dump is cancelled and the money paid back.' : ''; }
    else {
      const at = Number(part[1]);
      const why = whyNoDump(s, nat, at);
      ok = why === null && orderDump(s, nat, at);
      note = ok ? `A dump at ${s.regions[at].name} is ordered: a column brings it up from the railhead next month.` : why ?? '';
    }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'cabinet') {
    // The government (Version 57): a minister appointed, a decree, or the directive set aside.
    const v = governmentOf(s);
    if (part[1] === 'tab') {
      cabinetTab = part[2] === 'table' || part[2] === 'decrees' || part[2] === 'minutes' ? part[2] : 'now';
      return { ok: true, note: '', fly, flies, open, view: view() };
    }
    if (part[1] === 'office') {
      // (Version 62) Whether the player's government can fall: a setting of its own beside the cabinet's switch.
      const canFall = part[2] === 'fall';
      ok = orderOffice(s, canFall);
      note = ok ? (canFall ? 'Your office is no longer secure: a cabinet left with no trust in you for months running will fall.' : 'Your office is secure: the cabinet still doubts and withholds, but it never falls.') : (canFall ? 'Your office can be brought down already.' : 'Your office is secure already.');
      return { ok, note, fly, flies, open, view: view() };
    }
    if (part[1] === 'switch') {
      // The cabinet switched off or on (Version 59): it takes hold at once, in any month.
      const on = part[2] === 'on';
      if (!on) {
        // (Version 62) What stands open is settled first, each at its usual price: the bill is shown, and it is asked twice.
        let bill: { text: string; trust: number }[] = [];
        try { bill = cabinetIsOff(s) ? [] : cabinetBillOf(s); } catch { bill = []; }
        const asking = `${action}:${s.turn}`;
        if (bill.length && cabinetAsked !== asking) {
          cabinetAsked = asking;
          const sum = Math.round(bill.reduce((t, b) => t + b.trust, 0) * 10) / 10;
          return { ok: false, note: `Switch the war cabinet off? Its open business is settled first: ${bill.map((b) => `${b.text} (trust \u2212${b.trust})`).join('; ')}. In all its trust falls by ${sum}, and it is kept at that should you want it back. Press it again to switch it off.`, fly, flies, open, view: view() };
        }
        cabinetAsked = '';
      }
      ok = orderCabinet(s, on);
      note = ok ? (on ? 'The war cabinet sits again, as it was left. It will set its next directive in a few months.' : 'The war cabinet is switched off. Switch it on again from MENU, OPTIONS.') : (on ? 'The war cabinet is sitting already.' : 'The war cabinet is switched off already.');
      return { ok, note, fly, flies, open, view: view() };
    }
    if (part[1] === 'promise') {
      // Call your shot (Version 60): the player's word that a town will be his side's within so many months. Asked twice.
      const region = Number(part[2]), months = Number(part[3]);
      const why = whyNotOrderPromise(s, region, months);
      const terms = why ? null : promiseTermsOf(s, region, months);
      const asking = `${action}:${s.turn}`;
      if (!why && terms && cabinetAsked !== asking) {
        cabinetAsked = asking;
        return { ok: false, note: `Promise ${terms.town} to the cabinet within ${months} months? ${terms.bandName}: kept, ${terms.reward}; broken, its trust falls ${terms.price}. Press it again to give your word.`, fly, flies, open, view: view() };
      }
      cabinetAsked = '';
      ok = !why && orderPromise(s, region, months);
      note = ok ? `Your word is given: ${terms?.town ?? 'the town'} by the end of ${terms ? turnToDate(terms.due).label : 'the time named'}.` : why ?? 'That promise cannot be made now.';
      return { ok, note, fly, flies, open, view: view() };
    }
    if (part[1] === 'takeback') {
      const why = whyNotTakeBackPromise(s);
      ok = !why && orderTakeBack(s);
      note = ok ? 'You have taken your word back. The cabinet makes a note of it.' : why ?? 'There is no promise to take back.';
      return { ok, note, fly, flies, open, view: view() };
    }
    if (part[1] === 'sack' || part[1] === 'standby') {
      // The cabinet wants a head (Version 60): dismiss the general it names, or stand by him. Dismissal is asked twice.
      const name = (v as { head?: { name: string } | null } | null)?.head?.name ?? 'the general';
      if (part[1] === 'sack') {
        const asking = `${action}:${s.turn}`;
        if (cabinetAsked !== asking) {
          cabinetAsked = asking;
          return { ok: false, note: `Dismiss ${name}? He leaves the army for good. Press it again to do it.`, fly, flies, open, view: view() };
        }
        cabinetAsked = '';
        ok = orderSack(s, Number(part[2]));
        note = ok ? `${name} is dismissed. The cabinet has its head.` : 'He cannot be dismissed now.';
      } else {
        const why = whyNotStandByGeneral(s);
        ok = !why && orderStandBy(s);
        note = ok ? `You stand by ${name}. His next battle settles it.` : why ?? 'The cabinet is asking for nobody.';
      }
      return { ok, note, fly, flies, open, view: view() };
    }
    // (an appointment or a decree that costs political capital is asked twice: the first press says what it spends)
    const spends = part[1] === 'appoint' ? (v?.appointCost ?? 0) : part[1] === 'decree' ? ((): number => { const t = v?.tracks.find((x) => x.id === part[2]); const i = Number(part[3]); return t && i > t.at ? t.steps[i]?.cost ?? 0 : 0; })() : 0;
    const refused = part[1] === 'appoint' ? whyNotAppointMinister(s, part[2], part[3]) : part[1] === 'decree' ? whyNotOrderDecree(s, part[2], Number(part[3])) : 'x';
    const asking = `${action}:${s.turn}`;
    if (spends > 0 && !refused && cabinetAsked !== asking) {
      cabinetAsked = asking;
      return { ok: false, note: `That spends ${spends} political capital of the ${Math.floor(v?.capital ?? 0)} you hold. Press it again to carry it.`, fly, flies, open, view: view() };
    }
    cabinetAsked = '';
    if (part[1] === 'appoint') {
      const why = whyNotAppointMinister(s, part[2], part[3]);
      const seat = v?.seats.find((x) => x.id === part[2]);
      const who = seat?.options.find((o) => o.id === part[3])?.name ?? 'The new minister';
      ok = !why && orderAppoint(s, part[2], part[3]);
      note = ok ? `${who} takes office${seat ? ` as ${seat.name}` : ''}.` : why ?? 'That appointment cannot be made now.';
    } else if (part[1] === 'decree') {
      const step = Number(part[3]);
      const why = whyNotOrderDecree(s, part[2], step);
      const track = v?.tracks.find((x) => x.id === part[2]);
      ok = !why && orderDecree(s, part[2], step);
      note = ok ? `Decreed: ${track?.steps[step]?.name ?? 'the new measure'}${track ? ` (${track.name})` : ''}.` : why ?? 'That cannot be decreed now.';
    } else if (part[1] === 'aside') {
      const why = whyNotSetAsideDirective(s);
      const title = v?.directive?.title ?? 'The directive';
      ok = !why && orderSetAside(s);
      note = ok ? `${title}: set aside. The cabinet takes note.` : why ?? 'There is no directive to set aside.';
    }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'trade') {
    const who = s.nations[part[2]]?.name ?? part[2];
    if (part[1] === 'sign') {
      const why = tradeLedger(s)?.offers.find((o) => o.nat === part[2])?.why ?? null;
      ok = orderTrade(s, part[2]);
      note = ok ? `A trade agreement is signed with ${who}.` : why ?? 'That agreement cannot be signed now.';
    } else if (part[1] === 'end') {
      ok = orderEndTrade(s, part[2]);
      note = ok ? `The trade agreement with ${who} is ended.` : 'That cannot be done now.';
    }
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'preparesrule') {
    // (Release 2, staffcards.ts; Brian 15 December 2026 13:54Z "do all 3": the computer opponent plans like a general) In any month.
    const on = part[1] === 'on';
    ok = setStaffCards(s, on) === on;
    note = staffCardsOn(s)
      ? 'The enemy prepares is on: computer-led countries use the unit cards as you do, by your rules and at your prices. They top up the worn corps of an attack, send an infantry division forward with their tanks, rush new units while an enemy stands near their capital, and raise new corps round veterans.'
      : 'The enemy prepares is off: computer-led countries leave replacements, rush orders, veteran cadres and battle groups to you. A division they have lent comes home when its two corps next stand together.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'spystaffrule') {
    // (Release 2, spystaff.ts; Brian 15 December 2026 13:54Z "do all 3": the computer opponent plans like a general, piece 2) In any month.
    const on = part[1] === 'on';
    ok = setStaffSpies(s, on);
    note = staffSpiesOn(s)
      ? "The enemy's spies serve his general: a staff that means to attack you sends an agent in behind that sector first, a saboteur for the railway on your home ground or rifles for the partisans in ground you occupy, and its watchers go to the province it will strike. An enemy agent uncovered just behind your front is a warning. A country will not shoot a prisoner it could trade."
      : "The enemy's spies work apart from his general again: saboteurs strike anywhere on your home ground by chance, watchers sit where his divisions are thickest, nobody arms partisans against you, and a prisoner at war is in danger whatever you hold.";
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'retoolsrule') {
    // (Release 2, staffretools.ts; Brian 15 December 2026 13:54Z "do all 3": the computer opponent plans like a general, piece 5) In any month.
    const on = part[1] === 'on';
    ok = setStaffRetools(s, on);
    note = staffRetoolsOn(s)
      ? `The enemy retools: between campaigns a great power's staff turns a seasoned infantry corps into tanks while its striking arm is thin, by your Retrain a corps rule and at its price; and a smaller country that is at war, or has an army at war on its border, buys a great power's older tanks or fighters as you can.${retoolsHelp(s)}`
      : 'The enemy retools is off: no computer-led staff retrains a corps, and no computer-led country buys from a great power\'s old stocks.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'stafffogrule') {
    // (Release 2, staffknows.ts; Brian 16 December 2026: "have the other countries go off what they can see or know with
    // spies or intel from their allies", "i dont want them to have an advantage vs the player and have the same type of
    // fog of war impact".) In any month.
    const on = part[1] === 'on';
    ok = setStaffFog(s, on);
    note = staffFogOn(s)
      ? 'The enemy under your fog: computer-led countries now see of your armies only what you could see in their place. An army beside their lines is an estimate, one province behind it a head count, and deeper nothing, unless a battle, an agent or a photograph has identified it. Allies share what they see, and the rest a staff has to reckon. Their admirals know of your fleets what a search of the sea has found. Their air staffs base their fighters by the airfields their side has seen and the groups it has met. Their secret services know of your agents only the ones they have met.'
      : 'The enemy under your fog is off: every computer-led staff reads the true map again, as it did before.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'raidfogrule') {
    // (Release 2, airfog.ts; Brian 24 November 2026: "you should be able to bomb a german city but you dont know what your
    // up against without doing recon. If a squadron does a recon mission it should lift the fog of war for that area for 2
    // turns"; and 16 December 2026: "have the same type of fog of war impact".) In any month.
    const on = part[1] === 'on';
    ok = switchRaidFog(s, on);
    note = raidFogOn(s)
      ? 'Scout before you raid is on: over a place out of your sight the raid card says only what you know of its fighters and guns, and gives your losses as a range. A reconnaissance flight shows the place this month and next, and what it saw is remembered. Computer-led air staffs live by the same rule: they photograph a target before they bomb it, and can be surprised.'
      : 'Scout before you raid is off: the raid card shows the fighters and guns of every target in reach as they are, to you and to every computer-led air staff.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'openingsrule') {
    // (Release 2, opening.ts; Brian 16 December 2026: "i want countries to be oppertunistic. if they see your bogged down
    // in one thearter they might try and take advantage of it else where", "it doesnt always happen the same way",
    // "really work well and try and support your allies".) In any month.
    const on = part[1] === 'on';
    ok = setOpenings(s, on);
    note = openingsOn(s)
      ? 'Countries take their chance: a computer-led staff that sees an army taken up in one theatre strikes it in another. At war with you it attacks your thinner front on shorter odds; at peace, a country of the other side brings its army up to your frontier, you are warned, and it declares war unless you man that frontier or free your army. So does a member of an alliance one of whose members you made war on and conquered, to take that country back, for as long as you hold it. Allies attack to draw an enemy off a hard-pressed friend, and send spare corps to hold a friend\'s line where it is thin: you are told when one comes to yours. A country that loses a province of its own across the water comes back for it by sea, and your coast watch reports its shipping even when one corps is all it sends. A staff with ships that sees your army taken up far from a coast it may land on turns its ships there without its usual wait; the landing must still pass every test a landing passes, and the history dial\'s order of the great landings stands. How sharp each staff\'s eye is and how much it will risk are dealt afresh each war. It works from the History\'s shape setting of the history dial upward.'
      : 'Countries take their chance is off: every computer-led staff decides as it did before, and an army brought up for a chance is stood down.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'foreseenrule') {
    // (Release 2, foreseen.ts; Brian 23 December 2026 02:52Z, "keep going" on the idea: attack three times by the same
    // road and the enemy waits there.) In any month.
    const on = part[1] === 'on';
    ok = setForeseen(s, on);
    note = foreseenHelp(s);
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'capturedrule') {
    // (Release 2, captured.ts; Brian 23 December 2026 02:52Z, "keep going" on the idea: overrun an enemy headquarters
    // and for a month see his real plan; he can capture yours the same way.) In any month.
    const on = part[1] === 'on';
    ok = setCaptured(s, on);
    note = capturedHelp(s);
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'dummycheckrule') {
    // (Release 2, staffchecks.ts; Brian 15 December 2026 13:54Z "do all 3": the computer opponent plans like a general, piece 4) In any month.
    const on = part[1] === 'on';
    ok = setStaffChecks(s, on);
    note = staffChecksOn(s)
      ? `The enemy checks your dummy armies: while a staff believes one, it will not attack that province at odds it would otherwise have taken, and will not walk into it. A staff that wants the ground checks first, with a probe or a patrol, a watcher, a photograph from the air or a battle, and that finds the dummy army out. Once he has seen through one in a province, none is believed there for six months.${dummyOn(s) ? '' : ' It works only while Dummy armies is switched on too.'}`
      : 'The enemy checks your dummy armies is off: a dummy army draws his reserves, but his attacks do not count it, and only chance or a watcher sees through it.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'enemydummyrule') {
    // (Release 2, staffdummy.ts; Brian 15 December 2026 13:54Z "do all 3": the computer opponent plans like a general, piece 3) In any month.
    const on = part[1] === 'on';
    ok = setStaffDummy(s, on);
    note = staffDummyOn(s)
      ? `The enemy's dummy armies are on: a staff at war with you sets out rubber tanks and a radio unit of its own, to hide a weak place you threaten or to hold your reserves far from its real blow. Your forward posts report them as corps not confirmed, and your attack odds count them until an air photograph, a battle, an agent of yours or time finds them out.${dummyOn(s) && liesOn(s) ? '' : ' It works only while Dummy armies and False reports are switched on too.'}`
      : "The enemy's dummy armies are off: only you set out dummy armies, and those of the enemy's still standing leave your map.";
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'liesrule') {
    // (Release 2, spyreport.ts; Brian 10 December 2026: false reports, ghosts on the map and in the odds) In any month.
    ok = setLiesRule(s, part[1] === 'on');
    note = liesOn(s) ? "False reports are on: the enemy's counter-intelligence plants false news on your agents, and what they swallow stands on your map and in your odds until it is checked. The intelligence report grades every line." : 'False reports are off: every report of your agents is true, as before.';
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'prisonersrule' || part[0] === 'patrolsrule' || part[0] === 'papersrule') {
    // (Release 2, spychecks.ts; Brian 22 December 2026 "go": Prisoners talk, Night patrols, Neutral newspapers) Each in any month.
    const on = part[1] === 'on';
    ok = part[0] === 'prisonersrule' ? setPrisonersRule(s, on) : part[0] === 'patrolsrule' ? setPatrolsRule(s, on) : setPapersRule(s, on);
    // (The papers are read in the intelligence report, which is there only while false reports are on.)
    const lone = on && part[0] !== 'prisonersrule' && !liesOn(s);
    note = part[0] === 'prisonersrule'
      ? (prisonersOn(s) ? 'Prisoners talk: after a battle you win, the prisoners name the enemy armies beside it. Real ones are confirmed and false reports are found out.' : 'Prisoners say nothing: a battle tells you only of the army it met, as before.')
      : part[0] === 'patrolsrule'
        ? (patrolsOn(s) ? `Night patrols are on: a corps beside an enemy army can send men across by night, and next month they tell what really stands there.${lone ? ' The intelligence report, where their results are shown, needs False reports switched on.' : ''}` : 'Night patrols are off: those out are called back, and no enemy is on his guard.')
        : (papersOn(s) ? `Neutral newspapers are on: the Stockholm and Lisbon papers can be read in the intelligence report, for a little money each month.${lone ? ' They work only while False reports is switched on too.' : ''}` : 'Neutral newspapers are off: nobody reads them, nothing is paid, and their stories leave your map.');
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'silencerule' || part[0] === 'escaperule') {
    // (Release 2, radiosilence.ts and escapelines.ts; Brian 23 December 2026 "keep going") Each in any month.
    const on = part[1] === 'on';
    ok = part[0] === 'silencerule' ? setSilenceRule(s, on) : setEscapeRule(s, on);
    note = part[0] === 'silencerule'
      ? (silenceOn(s) ? `Radio silence is on: pick up an army of yours near the enemy and press RADIO SILENCE, and the enemy loses track of it.${staffFogOn(s) ? '' : ' It works only while The enemy under your fog is switched on too.'}` : 'Radio silence is off: every army of yours is on the air again.')
      : (escapeOn(s) ? `Escape lines are on: in the secret service, an agent at work in occupied ground can hide your airmen shot down nearby and send them home, for ${lineCost()} a month.` : 'Escape lines are off: the lines close, and the men already on their way still come home.');
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'dummyrule' || part[0] === 'armsrule' || part[0] === 'swaprule') {
    // (Release 2, spyops.ts; Brian 9 December 2026: yes to Dummy armies, Arm the resistance, Prisoner swaps) Each in any month.
    const on = part[1] === 'on';
    ok = part[0] === 'dummyrule' ? setDummyRule(s, on) : part[0] === 'armsrule' ? setArmsRule(s, on) : setSwapRule(s, on);
    note = part[0] === 'dummyrule'
      ? (dummyOn(s) ? `Dummy armies are on: in the secret service, set out rubber tanks and a radio unit on a province of yours on the front, for ${dummyCost().toLocaleString('en-US')}, and the enemy beside it sends its reserves that way.` : 'Dummy armies are off: the enemy weighs only what is really there.')
      : part[0] === 'armsrule'
        ? (armsOn(s) ? `Arming the resistance is on: an agent in occupied ground can call for rifles for the partisans, for ${armsCost().toLocaleString('en-US')}.` : 'Arming the resistance is off: the partisans fight as before.')
        : (swapOn(s) ? 'Prisoner swaps are on: an agent of yours caught abroad is held, and can be traded home for an enemy agent you hold.' : 'Prisoner swaps are off: an agent caught is lost, and one arrested is ended, as before.');
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'spydroprule' || part[0] === 'spycoverrule' || part[0] === 'spyradiorule') {
    // (Release 2, spycraft.ts; Brian 9 December 2026: yes to Night drop, Cover stories and Radio hunters) Each switched in any month.
    const on = part[1] === 'on';
    ok = (part[0] === 'spydroprule' ? setDropRule(s, on) : part[0] === 'spycoverrule' ? setCoverRule(s, on) : setRadioRule(s, on));
    note = part[0] === 'spydroprule'
      ? (dropOn(s) ? `Night drops are on: an agent can be parachuted onto foreign ground within a bomber's reach of one of your airfields, at work the same month, for ${dropCost().toLocaleString('en-US')}; the landing adds ${dropRiskPct()}% to the chance of being caught in the first month.` : 'Night drops are off: agents go by road.')
      : part[0] === 'spycoverrule'
        ? (coverOn(s) ? 'Cover stories are on: each agent can work as a diplomat, a journalist or a businessman, each with its own risks and openings, or plain as before.' : 'Cover stories are off: every agent works plain, as before.')
        : (radioOn(s) ? `Radio hunters are on: an agent abroad reports often, or rarely and safer with last month's news; a country can build radio-detection vans for ${vansCost().toLocaleString('en-US')}.` : 'Radio hunters are off: agents report as before and no vans are on the roads.');
    return { ok, note, fly, flies, open, view: view() };
  }
  if (part[0] === 'air') {
    const f = s.airFleets.find((x) => x.id === Number(part[1]));
    const m = part[2] as AirMission, t = Number(part[3]);
    // (A strike on shipping and a sea patrol against submarines are aimed at a sea; every other mission at a province.)
    const sea = m === 'strike' || m === 'seapatrol';
    // What the raid will meet, as the planner worked it out: guns round the target, fighters rising, likely losses.
    const before = f && t >= 0 ? previewAirOrder(s, f.id, m, t) : null;
    // (A sea patrol's losses are its own (seapatrol.ts patrolLoss): the operational share of the aircraft on patrol and
    // the fighters' part where enemy fighters meet it, never a target's guns, as a share of the group's bombers.)
    const lossOf = (a: NonNullable<typeof before>): number => {
      if (m !== 'seapatrol' || !f) return forecastAir(s, a, m, t).bomberLoss;
      const x = patrolLoss(s, f, t);
      return f.bmr >= 1 ? (x.op + x.fighters) / f.bmr : 0;
    };
    const meets = before && !before.why ? { aa: before.aa, meet: before.def.find((x) => x.f.ftr * x.w >= 1)?.f.nat ?? '', loss: lossOf(before) } : { aa: 0, meet: '', loss: 0 };
    ok = orderAir(s, Number(part[1]), m, t);
    note = ok ? (t >= 0 ? `${f?.name ?? 'The group'} will fly against ${placeName(airPlace(s, m, t))} when the month ends.` : `${f?.name ?? 'The group'}: ${MISSION[m].label.toLowerCase()}.`) : 'That order cannot be given now.';
    if (ok && f && t >= 0) { const p = sea ? s.seas[t] : s.regions[t]; fly = { from: f.base, x: p.x, y: p.y, nat: f.nat, bombers: m !== 'superiority' && f.bmr >= 1, escort: m !== 'night' && f.ftr >= 1, region: sea ? -1 : t, meetFrom: -1, night: m === 'night', ...meets }; }
  } else if (part[0] === 'airbase') {
    ok = orderAirBase(s, Number(part[1]), Number(part[2]));
    note = ok ? `The group moves to ${s.regions[Number(part[2])] ? placeName(s.regions[Number(part[2])].name) : 'its new airfield'}.` : 'It cannot move there now.';
  } else if (part[0] === 'fleet') {
    ok = orderFleet(s, Number(part[1]), Number(part[2]), part[3] as Stance);
    note = ok ? `${fleetView(s, Number(part[1]))?.doing ?? 'The order is given'}.` : fleetWhyId(s, Number(part[1])) || 'That order cannot be given now.';
    return { ok, note, fly, flies: [], open: `fleet:${part[1]}`, view: view() };
  } else if (part[0] === 'fleetstaff') {
    ok = handBackFleet(s, Number(part[1]));
    const fw = s.fleets.find((x) => x.id === Number(part[1])), plan = fw ? bookBaseOf(s, fw) : null;
    note = ok ? `${fleetView(s, Number(part[1]))?.name ?? 'The fleet'} is your admirals' to sail again from next month${plan ? `, and goes to ${plan.region.name} as the staff's plan has it` : ''}.` : 'It cannot be handed back now.';
    return { ok, note, fly, flies: [], open: `fleet:${part[1]}`, view: view() };
  } else if (part[0] === 'fleetescort') {
    ok = orderEscort(s, Number(part[1]), part.slice(2).join(':'));
    note = ok ? `${fleetView(s, Number(part[1]))?.doing ?? 'The fleet is bound to the lane'}.` : fleetWhyId(s, Number(part[1])) || 'It cannot escort that lane now.';
    return { ok, note, fly, flies: [], open: `fleet:${part[1]}`, view: view() };
  } else if (part[0] === 'fleetshell') {
    const rep2 = orderBombard(s, Number(part[1]), Number(part[2]), part[3] as 'troops' | 'city');
    ok = !!rep2;
    note = rep2 ? rep2.result : previewBombard(s, Number(part[1]), Number(part[2]), part[3] as 'troops' | 'city')?.why ?? 'The coast cannot be shelled now.';
    // (the map shows the guns falling on the coast)
    return { ok, note, fly, flies: [], open: '', shell: ok ? Number(part[2]) : -1, view: view() };
  } else if (part[0] === 'fleetattack') {
    // (Release 2, fleetattack.ts) The fleet sent straight at an enemy fleet: fought at once. The map shows the guns over
    // the water and the ships that went down, as it does for the month's fights at sea.
    const sea0 = lastSeaReport(s);
    const out = orderFleetAttackNow(s, Number(part[1]), Number(part[2]));
    ok = !!out;
    note = out ? out.text : previewFleetAttack(s, Number(part[1]), Number(part[2]))?.why ?? 'That fleet cannot be attacked now.';
    const fought = ok ? seaFightsSince(s, sea0) : null;
    const zone = out?.report?.zone ?? (out ? s.fleets.find((f) => f.id === Number(part[1]))?.zone ?? -1 : -1);
    return { ok, note, fly, flies: [], open: '', seaFight: ok ? zone : -1, outcome: out?.outcome ?? '', sunk: fought?.sunk ?? [], view: view() };
  } else if (part[0] === 'fleetsplit') {
    const made = orderSplit(s, Number(part[1]), { [part[2]]: Number(part[3]) } as Record<string, number>);
    ok = made >= 0;
    note = ok ? `${fleetView(s, made)?.name ?? 'A new fleet'} is formed from ${fleetView(s, Number(part[1]))?.name ?? 'the fleet'}.` : whyNotSplit(s, Number(part[1]), { [part[2]]: Number(part[3]) } as Record<string, number>) ?? 'Those ships cannot be split off now.';
    return { ok, note, fly, flies: [], open: `fleet:${part[1]}`, made, view: view() };
  } else if (part[0] === 'fleetsplitmany') {
    // (Release 2: splitting a stack; Brian 23 November 2026 22:23Z.) The ships left behind in the 3D tray, as 'bb.1,ca.2':
    // split off as a squadron of their own, where the fleet is and under its order, so that only the lit ships go.
    const take = shipsLeftBehind(part[2] ?? '');
    const made = orderSplit(s, Number(part[1]), take);
    ok = made >= 0;
    const left = Object.entries(take).map(([c, n]) => `${n} ${SHIP_WORD[c]?.[n === 1 ? 0 : 1] ?? c}`).join(', ');
    note = ok ? `${cap1(left)} stay${Object.values(take).reduce((a, b) => a + b, 0) === 1 ? 's' : ''} behind as ${fleetView(s, made)?.name ?? 'a squadron of their own'}.` : whyNotSplit(s, Number(part[1]), take) ?? 'Those ships cannot be split off now.';
    return { ok, note, fly, flies: [], open: '', made, view: view() };
  } else if (part[0] === 'fleetmerge') {
    ok = orderMerge(s, Number(part[1]), Number(part[2]));
    note = ok ? `The fleets are joined as ${fleetView(s, Number(part[2]))?.name ?? 'one'}.` : 'They cannot be joined now.';
    return { ok, note, fly, flies: [], open: ok ? `fleet:${part[2]}` : `fleet:${part[1]}`, joined: ok ? Number(part[2]) : -1, view: view() };
  } else if (part[0] === 'cash') {
    const award = s.stories.awards[Number(part[1]) - 1];
    const why = award ? whyNotCash(s, award, part[2] as 'bonds' | 'school') : 'There is no such honour.';
    ok = orderCash(s, Number(part[1]), part[2] as 'bonds' | 'school');
    note = ok ? '' : why || 'That cannot be done now.';
  } else if (action === 'spy:recruit') { const a = orderRecruitAgent(s); ok = !!a; note = a ? `${a.name} joins the service.` : 'No agent could be recruited.'; }
  else if (part[0] === 'spy' && part[1] === 'send') { const why = whyNotSendAgent(s, Number(part[2]), region); ok = orderSendAgent(s, Number(part[2]), region); note = ok ? `The agent sets out for ${s.regions[region]?.name ?? 'the province'}.` : why ?? 'The agent cannot go there.'; }
  else if (part[0] === 'spy' && part[1] === 'drop') {
    // (Release 2, spycraft.ts: a night drop, 'spy:drop:<id>' with the province.)
    const why = s.human ? whyNotDrop(s, s.human, Number(part[2]), region) : 'There is nobody at the table.';
    ok = why === null && dropAgent(s, s.human!, Number(part[2]), region);
    note = ok ? `Dropped over ${s.regions[region] ? placeName(s.regions[region].name) : 'the province'} tonight: at work there this month.` : why ?? 'The agent cannot be dropped there.';
  }
  else if (part[0] === 'spy' && part[1] === 'cover') {
    // (Release 2, spycraft.ts: 'spy:cover:<id>:<plain|diplomat|journalist|business>'.)
    const why = s.human ? whyNotCover(s, s.human, Number(part[2]), part[3] as Cover) : 'There is nobody at the table.';
    ok = why === null && takeCover(s, s.human!, Number(part[2]), part[3] as Cover);
    note = ok ? '' : why ?? 'The agent cannot take that cover now.';
  }
  else if (part[0] === 'spy' && part[1] === 'radio') {
    // (Release 2, spycraft.ts: 'spy:radio:<id>:<often|rarely>'.)
    const why = s.human ? whyNotRadio(s, s.human, Number(part[2]), part[3] as Radio) : 'There is nobody at the table.';
    ok = why === null && setRadio(s, s.human!, Number(part[2]), part[3] as Radio);
    note = ok ? '' : why ?? 'The agent cannot change how it reports now.';
  }
  else if (action === 'spy:vans') {
    // (Release 2, spycraft.ts: the player's own radio-detection vans.)
    const why = s.human ? whyNotVans(s, s.human) : 'There is nobody at the table.';
    ok = why === null && buildVans(s, s.human!);
    note = ok ? 'Radio-detection vans are on the roads: your hunters find enemy agents more often.' : why ?? 'The vans cannot be built now.';
  }
  else if (part[0] === 'spyrep' && part[1] === 'photo') {
    // (Release 2, spyreport.ts: 'spyrep:photo:<province>', a reconnaissance flight over a reported army, by the first group that can go.)
    const at = Number(part[2]);
    let said = '';
    for (const f of s.airFleets) {
      if (f.nat !== s.human || !s.regions[at]) continue;
      const flown = sendScout(s, f.id, at);
      if (flown.ok) { said = flown.text; break; }
    }
    ok = !!said;
    note = ok ? said : `No air group of yours can photograph ${s.regions[at] ? placeName(s.regions[at].name) : 'that province'} this month.`;
  }
  else if (part[0] === 'spyrep' && part[1] === 'patrol') {
    // (Release 2, spychecks.ts: 'spyrep:patrol:<province>', a night patrol from the corps beside it.)
    const at = Number(part[2]), why = whyNoPatrol(s, at), sent = why === null ? sendPatrol(s, at) : null;
    ok = !!sent;
    note = sent ? `${s.corps.find((c) => c.id === sent.corps)?.name ?? 'Your corps'} sends a patrol into ${placeName(s.regions[at].name)} tonight. It comes back as next month opens.` : why ?? 'No patrol can go there now.';
  }
  else if (part[0] === 'spyrep' && part[1] === 'paper') {
    // (Release 2, spychecks.ts: 'spyrep:paper:<stockholm|lisbon>:<on|off>', a neutral country's papers read each month.)
    const on = part[3] === 'on', why = on ? whyNoPaper(s, part[2]) : null;
    ok = why === null && readPaper(s, part[2], on);
    note = !ok ? why ?? 'Those papers cannot be read now.' : on ? `Your people read ${paperName(part[2]).replace(/^The/, 'the')} each month from now on.${pressOf(s).some((x) => x.paper === part[2] && x.turn === s.turn) ? " This month's stories are in the intelligence report and on your map." : ' This month they print nothing of enemy armies out of your sight.'}` : `Your people stop reading ${paperName(part[2]).replace(/^The/, 'the')}.`;
  }
  else if (action === 'spy:dummy') {
    // (Release 2, spyops.ts: a dummy army on the province, 'spy:dummy' with the province.)
    const why = s.human ? whyNotDummy(s, s.human, region) : 'There is nobody at the table.';
    ok = why === null && !!buildDummy(s, s.human!, region);
    note = ok ? `A dummy army stands ${s.regions[region] ? inOrAt(s.regions[region]) : 'there'} now.` : why ?? 'No dummy army can be set out there.';
  }
  else if (part[0] === 'silence' && part[1] === 'hush') {
    // (Release 2, radiosilence.ts: 'silence:hush:<province>', the army there goes off the air.)
    const at = Number(part[2]), why = whyNotHush(s, at), q = why === null ? hush(s, at) : null;
    ok = !!q;
    note = q ? `Your army ${inOrAt(s.regions[at])} is off the air: ${q.corps.length === 1 ? 'one corps' : `${inWords(q.corps.length)} corps`}, until ${turnToDate(q.until).label} or its first attack.` : why ?? 'That army cannot go quiet now.';
  }
  else if (part[0] === 'silence' && part[1] === 'speak') {
    // (Release 2, radiosilence.ts: 'silence:speak:<id>', a quiet army back on the air.)
    ok = endSilence(s, Number(part[2]));
    note = ok ? 'That army is back on the air, and on the enemy\'s map.' : 'That army is on the air already.';
  }
  else if (part[0] === 'spy' && part[1] === 'line') {
    // (Release 2, escapelines.ts: 'spy:line:<id>', the agent's escape line opened, or closed where one runs.)
    const id = Number(part[2]), me = s.intel.agents.find((x) => x.id === id && x.nat === s.human);
    if (me && lineOpen(s, me)) {
      ok = closeLine(s, s.human!, id);
      note = `Agent ${me.name}'s escape line is closed. The men already on their way still come home.`;
    } else {
      const why = s.human ? whyNotLine(s, s.human, id) : 'There is nobody at the table.';
      ok = why === null && openLine(s, s.human!, id);
      note = ok ? `Agent ${me!.name} has opened an escape line ${inOrAt(s.regions[me!.reg])}: your airmen shot down near there have friends to knock for.` : why ?? 'No escape line can be opened now.';
    }
  }
  else if (part[0] === 'spy' && part[1] === 'arms') {
    // (Release 2, spyops.ts: 'spy:arms:<id>', rifles for the partisans where the agent stands.)
    const why = s.human ? whyNotArm(s, s.human, Number(part[2])) : 'There is nobody at the table.';
    ok = why === null && armPartisans(s, s.human!, Number(part[2]));
    note = ok ? 'Rifles are dropped to the partisans tonight: they ambush more enemy supply columns for months.' : why ?? 'No rifles can be dropped now.';
  }
  else if (part[0] === 'spy' && part[1] === 'swap') {
    // (Release 2, spyops.ts: 'spy:swap:<id>', one of his agents held abroad traded for an enemy agent he holds.)
    const why = s.human ? whyNotSwap(s, s.human, Number(part[2])) : 'There is nobody at the table.';
    ok = why === null && swapAgent(s, s.human!, Number(part[2]));
    note = ok ? '' : why ?? 'That trade cannot be made now.';
  }
  else if (part[0] === 'spy' && part[1] === 'mission') { ok = orderAgentMission(s, Number(part[2]), part[3] as Parameters<typeof orderAgentMission>[2]); note = ok ? 'The agent has new orders.' : 'The agent cannot take that work now.'; }
  else if (part[0] === 'spy' && part[1] === 'turn') { const why = whyNotTurnAgent(s, Number(part[2])); ok = orderTurn(s, Number(part[2])); note = ok ? '' : why ?? 'The agent cannot be turned now.'; }
  else if (part[0] === 'spy' && part[1] === 'arrest') { const why = whyNotArrestAgent(s, Number(part[2])); ok = orderArrest(s, Number(part[2])); note = ok ? '' : why ?? 'The agent cannot be arrested now.'; }
  else if (part[0] === 'spy' && part[1] === 'retire') { ok = orderRetireAgent(s, Number(part[2])); note = ok ? 'The agent has left the service.' : ''; }
  else if (action === 'fog:off' || action === 'fog:on') { ok = orderFog(s, action === 'fog:on'); note = ok ? (action === 'fog:on' ? 'The fog of war lies on the map again.' : 'The fog of war is lifted: every army is shown.') : ''; }
  else if (action === 'dom:ask') { domAsked = 1; ok = true; }
  else if (action === 'dom:ask2') { domAsked = 2; ok = true; }
  else if (action === 'dom:no') { domAsked = 0; ok = true; }
  else if (action === 'dom:yes') { domAsked = 0; ok = orderDomination(s); note = ok ? 'The last act has begun. Every nation still standing is at war with every other.' : whyNotOrderDomination(s) ?? 'It cannot be chosen now.'; }
  else if (action === 'dom:peace') { domAsked = 0; ok = orderKeepPeace(s); note = ok ? 'You take the victory, and the world stays as it is.' : ''; }
  const news = s.headlines.slice(h0).map((h) => h.text);
  return { ok, note: news.length ? news.join(' ') : note, fly, flies: fly ? [fly] : [], open: '', view: view() };
}

/** The player's oil and supplies, for the two gauges beside the treasury. */
function storesOf(s: Game) {
  const v = s.human ? depots(s) : null;
  if (!v) return null;
  const amount = (x: number): string => (Math.round(x * 10) / 10).toLocaleString('en-US');
  const book = (bk: typeof v.oil, word: string) => {
    const months = Number.isFinite(bk.months) ? Math.max(0, Math.floor(bk.months)) : -1;
    const lines = [
      // (The depots hold some months of the month's use, so their size moves with it: the Japan playtest's finding 14.)
      `${word}: ${amount(bk.stock)} in the depots, which hold ${amount(bk.cap)} at this month's rate of use.`,
      `Comes in each month: ${amount(bk.made)}.`,
      ...bk.income.filter((l) => Math.abs(l.amount) >= 0.05).map((l) => `   ${l.label}: ${amount(l.amount)}${l.note ? ` (${l.note})` : ''}`),
      // (A sea lane whose shipping the game does not count says so, in the stores page's own words: resources.ts NOT_COUNTED.)
      ...v.lanes.flatMap((l) => { const nc = laneNotCounted(s, l); return nc ? [`   ${l.name[0].toUpperCase()}${l.name.slice(1)}: ${nc.value}. ${nc.line}`] : []; }),
      `Goes out each month: ${amount(bk.need)}.`,
      ...bk.spend.filter((l) => Math.abs(l.amount) >= 0.05).map((l) => `   ${l.label}: ${amount(l.amount)}`),
      bk.net >= 0 ? `The stock is ${bk.net > 0.05 ? 'growing' : 'steady'}.` : months <= 0 ? 'The depots are empty.' : `At this rate the depots are empty in ${months} month${months === 1 ? '' : 's'}.`,
      ...bk.effects,
    ];
    return { stock: bk.stock, cap: bk.cap, net: bk.net, months, met: bk.met, short: bk.met < 0.999, tip: lines.join('\n') };
  };
  return { oil: book(v.oil, 'Oil'), sup: book(v.sup, 'Supplies') };
}

/** A nation's abilities and its special formation, each as a line. */
function abilityLines(nat: string, s?: Game): string[] {
  const out = traitsOf(nat).map((t) => `${t.name}. ${traitRule(t, BUDGET.scale)}`);
  const u = eliteOf(nat);
  if (u) out.push(`Special formation, from the arsenal: ${u.label}. ${eliteRule(u)}`);
  // (Rules 84.2.6.) A dominion: how often war on it brings its mother country in, the browser's own words. In the open
  // campaign outside World Domination only, as the roll itself.
  const patron = s && isOpen(s) && !s.flags.dom ? patronOf(nat) : null, odds = patron ? Math.round(answersOf(patron) * 10) : 0;
  const TIMES = ['never', 'once', 'twice', 'three times', 'four times', 'five times', 'six times', 'seven times', 'eight times', 'nine times'];
  if (s && patron && odds > 0 && s.nations[patron]) out.push(`Dominion. War on it brings ${newsName(s.nations[patron])} in ${odds >= 10 ? 'every time' : `${TIMES[odds]} in ten`}, the same month.`);
  return out;
}

/** The abilities of the player's nation, for the page that says how to play. They count in the grand campaign only. */
function abilities() {
  const s = game();
  const me = s.human ? s.nations[s.human] : null;
  return { nation: me?.name ?? '', active: traitRules(s), lines: me ? abilityLines(me.id, s) : [] };
}

/**
 * The foreign office: who is at war and how much fight each has left, and where every country at peace stands
 * between the two blocs, with what the player can do about each: court it, or declare war on it.
 */
function diplomacy() {
  const s = game();
  const me = s.human && s.nations[s.human]?.alive ? s.nations[s.human] : null;
  if (!me) return null;
  const mine = bloc(me);
  const up = humanUp(s) && !onEve(s);
  const can = new Set(up ? declarable(s) : []);
  const partners = new Set(tradePartners(s, me.id).map((n) => n.id));
  const m = momentum(s);
  const wind = Math.abs(m) < 0.15 ? 'Neither side has the upper hand, so neutrals are sitting tight.'
    : `${m > 0 ? 'The Axis is' : 'The Allies are'} winning, and neutrals ${Math.abs(m) > 0.6 ? 'are bending' : 'are starting to bend'} that way.`;
  const all = Object.values(s.nations).filter((n) => !n.dormant);
  // (Release 2, parley.ts) Peace by asking: the talks with each enemy the rule reads and the truces he stands in. Null
  // with its switch off and wherever it does not read. A power's own row carries its card (`parley`), and its note
  // says in a sentence where the talks stand, so the page as it is drawn today already tells him.
  const talks = parleyView(s);
  const talkOf = (id: string) => talks?.cards.find((c) => c.nat === id) ?? null;
  const talkNote = (id: string): string => {
    const c = talkOf(id), t = talks?.truces.find((x) => x.nat === id);
    if (c) return ` ${parleyWords(c.offer ? PARLEY.says.powerOffer : c.signs ? PARLEY.says.powerSign : PARLEY.says.powerWont, { Name: c.name, count: c.months })}`;
    return t ? ` ${parleyWords(PARLEY.says.truceNote, { n: t.left, truce: t.of })}` : '';
  };
  /** A living power at war with an ally of his and at peace with him: "At peace with you: that war is yours to declare, or Japan's to bring." */
  const apartFrom = (n: Nation): string => (n.alive && n.id !== me.id && !atWar(s, me.id, n.id) && !allied(s, me.id, n.id) && n.atWar.some((x) => allied(s, me.id, x) && !!s.nations[x]?.alive)
    ? `At peace with you: that war is ${can.has(n.id) ? 'yours to declare, or ' : ''}${newsName(n)}'s to bring.` : '');
  const powers = all.filter((n) => n.atWar.length || n.fellOn)
    .sort((a, b) => (b.alive ? 1 : 0) - (a.alive ? 1 : 0) || b.armyPeak - a.armyPeak)
    .map((n) => ({
      nat: n.id, name: n.name, alive: n.alive, divs: n.alive ? Math.round(fieldArmy(s, n.id) * 10) / 10 : 0, // (to a tenth: the playtest's finding 15)
      will: n.alive ? Math.max(0, Math.min(1, 1 - collapseScore(s, n.id) / n.resilience)) : 0,
      side: n.id === me.id ? 'own' : atWar(s, me.id, n.id) ? 'enemy' : allied(s, me.id, n.id) ? 'ally' : 'other',
      // (Ruling 201, point 4: a fallen great power's own card closes with the line that the war goes on, while it does.)
      // (24 December 2026, from a war as America: a power at war with his allies and at peace with him is said to be so,
      // with whose that war is to open. Words only.)
      note: n.alive ? `At war with ${listOf(n.atWar.map((x) => theName(s, x)))}${apartFrom(n) ? `. ${apartFrom(n)}`.replace(/\.$/, '') : ''}${talks ? `.${talkNote(n.id)}`.replace(/\.$/, '') : ''}` : `Fell in ${turnToDate(n.fellOn!.turn).label}: asked ${theName(s, n.fellOn!.to)} for terms${((on) => (on ? `. ${on.news}` : ''))(warGoesOn(s, n.id))}`,
      // ('war' is whether war can be declared on it, as the 3D reads it; 'atWar' and 'canDeclare' say each plainly: the
      // Japan playtest's finding 15.)
      war: can.has(n.id), canDeclare: can.has(n.id), atWar: atWar(s, me.id, n.id),
      // (Release 2, parley.ts) The peace talks with it, where the rule reads this war: label, three rows met or not, the months counted, what follows, whether its offer stands.
      parley: talkOf(n.id),
      // (Version 65) Its general staff as the player knows it: its character, what it is doing in a sentence, and
      // whether a main effort of its is aimed at the player or his allies, with the place it is aimed at.
      staff: (() => {
        try {
          const v = rivalStaff(s, n.id);
          if (!v) return null;
          const hot = v.efforts.find((e) => e.atYou && !e.won) ?? null;
          return { label: v.label, line: v.line, says: v.says, threat: !!hot, target: hot ? hot.target : -1, targetName: hot ? hot.targetName : '' };
        } catch { return null; }
      })(),
    }));
  const rows = all.filter((n) => n.alive && !n.atWar.length && !n.league && n.id !== me.id).sort((a, b) => a.opinion - b.opinion).map((n) => {
    const open = (mine === 'axis' || mine === 'allies') && courtable(n);
    const c = open ? canCourt(s, me.id, n.id) : { ok: false, why: '' };
    const k = open ? receptive(n, mine as 'axis' | 'allies') : 0;
    // (Rules 84.2.6: the mother country named first, as the declare card has it.)
    const mother = motherOf(s, n.id);
    const frs = [...(mother ? [newsName(s.nations[mother])] : []), ...friendsOf(n.id).filter((f) => f.nat !== mother && s.nations[f.nat]?.alive).map((f) => theName(s, f.nat))];
    return {
      nat: n.id, name: n.name, label: TRACK_LABEL[n.align], step: step(n), opinion: Math.round(n.opinion),
      divs: fieldArmy(s, n.id),
      court: open && up, canCourt: up && c.ok, why: open && up && !c.ok ? c.why : '',
      word: !open ? '' : k >= 1.3 ? 'Receptive' : k >= 0.8 ? 'Open to offers' : k >= 0.5 ? 'Wary' : 'Very hard to move',
      friends: frs.length ? `Friends: ${listOf(frs)}` : '',
      trades: partners.has(n.id),
      war: can.has(n.id),
    };
  });
  const side = mine === 'axis' ? 'the Axis' : mine === 'allies' ? 'the Allies' : mine === 'league' ? LEAGUE.name : '';
  // The League, once it exists: its members, and who stands with whom.
  const born = s.flags['league:born'];
  const members = leagueMembers(s);
  const league = {
    founded: leagueFounded(s), full: upFirst(LEAGUE.full),
    since: born !== undefined ? turnToDate(born).label : '',
    members: members.map((n) => ({
      nat: n.id, name: n.name, you: n.id === me.id, divs: fieldArmy(s, n.id),
      note: `${n.atWar.length ? `At war with ${listOf(n.atWar.map((x) => theName(s, x)))}` : 'At peace'}, member since ${turnToDate(s.flags[`league:${n.id}`] ?? born ?? s.turn).label}`,
      war: can.has(n.id),
    })),
  };
  // A small country in the player's hands chooses its own path.
  const opts = paths(s);
  const others = members.filter((n) => n.id !== me.id);
  const foes = me.atWar.filter((x) => s.nations[x]?.alive);
  const at = step(me);
  const where = mine === 'league' ? `a member of ${LEAGUE.name}${others.length ? `, with ${listOf(others.map((n) => theName(s, n.id)))}` : ''}`
    : mine ? `a member of ${mine === 'axis' ? 'the Axis' : 'the Allies'}` : TRACK_PHRASE[me.align];
  const shared = commonCause(s); // (a bloc that fights his enemy, commoncause.ts)
  const path = {
    open: opts.length > 0,
    lead: opts.length ? `${upFirst(theName(s, me.id))} is ${where}. ${foes.length ? `You are at war with ${listOf(foes.map((x) => theName(s, x)))}.` : 'You are at peace.'}${shared ? ` ${causeLine(s, shared)}` : ''} A small country chooses its own path, and nobody chooses it for you: no treaty signs your land away, and no courting moves you.` : '',
    options: opts.map((o) => {
      const T = PATH_TEXT[o.id];
      let text = T.text;
      if (o.id === 'alone' && !o.now && o.ok) text = `Step back to strict neutrality: you stop leaning toward ${at > 0 ? 'the Axis' : 'the Allies'}, and answer to nobody.`;
      if (o.id === 'join' && others.length) text += ` Its members today: ${listOf(others.map((n) => theName(s, n.id)))}.`;
      return {
        id: o.id, ok: o.ok && up, now: o.now, why: o.ok && !up ? 'Not in your month.' : o.why,
        title: !o.now ? T.title : o.id === 'join' ? upFirst(LEAGUE.full) : o.id === 'axis' ? 'The Axis' : o.id === 'allies' ? 'The Allies' : T.title,
        text: o.ok || o.now ? text : '',
        final: o.id === 'axis' || o.id === 'allies' || o.id === 'join',
      };
    }),
    partners: opts.some((o) => o.id === 'found' && o.ok) ? leaguePartners(s).map((x) => ({ nat: x.nat, name: s.nations[x.nat].name, ok: x.ok && up, why: x.why })) : [],
    invites: me.league ? leagueInvites(s).map((x) => ({ nat: x.nat, name: s.nations[x.nat].name, ok: x.ok, why: x.ok ? (whyNotLeagueInvite(s, x.nat) ?? x.why) : x.why, can: x.ok && whyNotLeagueInvite(s, x.nat) === null })) : [],
    inviteCost: LEAGUE.invite.cost,
  };
  const worth = shown(DIPLOMACY.tradeIncome).toLocaleString('en-US');
  const patience = rousedView(s);
  return {
    nation: me.name, date: turnToDate(s.turn).label, bloc: side, up,
    capital: Math.floor(me.pc), income: pcIncome(me.id), cap: DIPLOMACY.pcCap, partners: partners.size, cost: DIPLOMACY.court.cost,
    // (Ruling 201, point 4: at the head of the Powers tab, while a great power has fallen and the war is not decided,
    // the line that names the powers still at war. Only on the whole-world chart; `undecided` carries it alone.)
    wind: ((on) => (on ? `${on.line} ${wind}` : wind))(warGoesOn(s)) + (patience ? ` ${patience.short}` : '')
      // (Release 2, parley.ts: an enemy that will sign, or has offered, is said at the head of the page too.)
      + (talks ? talks.cards.filter((c) => c.signs || c.offer).map((c) => ` ${parleyWords(c.offer ? PARLEY.says.powerOffer : PARLEY.says.powerSign, { Name: c.name })}`).join('') : ''),
    // (Release 2, parley.ts) Peace by asking, whole: `cards` (each enemy the rule reads) and `truces`. Null where it does not read.
    parley: talks,
    // (Release 2, roused.ts) America's patience, for every player: how much is used up, how fast it wears and by whose
    // doing, the ships sunk and the marks ahead; `lines` is the whole of it in plain sentences. Null with its switch off,
    // at a stop that keeps the book, and once America stands in an alliance.
    roused: patience,
    undecided: warGoesOn(s)?.line ?? '',
    help: mine === 'league' ? 'The League courts nobody: it wins members by invitation, and only those who feel the danger say yes.' : mine
      ? `Courting a neutral costs ${DIPLOMACY.court.cost} political capital and pulls it toward ${side}. A country that leans your way trades with you${DIPLOMACY.majors.includes(me.id) ? `, worth ${worth} a month to your treasury` : ''}; one that is fully won over joins your side.`
      : 'Your country belongs to neither bloc, so it has nobody to win the neutrals over to.',
    powers, rows, league, path,
    // (Version 70) What one country claims of another's ground, at the dial's two loosest stops: those on the player first.
    claims: claimsPane(s),
  };
}

/** The last month the research strips show, as the browser game draws them. */
const WAR_ENDS = 76;
const PACE = ['Nobody at work: this branch stands still', 'One team: keeps to history\'s schedule', 'Two teams: half as fast again', 'Three teams: nearly twice the pace'];

/**
 * The design offices: every branch of the armed forces with what is in service, what comes next and when, how far
 * ahead of history's clock or behind it the designers are, and the teams at work on it. The other powers' designs
 * in service follow. A country with no design offices of its own gets only those.
 */
function research() {
  const s = game();
  const me = s.human && s.nations[s.human]?.alive ? s.nations[s.human] : null;
  if (!me) return null;
  const up = humanUp(s) && !onEve(s);
  const when = (t: number): string => turnToDate(Math.max(1, t)).label;
  const others = Object.values(s.nations).filter((n) => n.lab && n.alive && n.id !== me.id)
    .sort((a, b) => fieldArmy(s, b.id) - fieldArmy(s, a.id))
    .map((n) => ({
      nat: n.id, name: n.name, doctrine: doctrineOf(n.id),
      lines: FIELDS.map((f) => ({ label: RESEARCH.fields[f].label, name: inService(n.id, n.lab!, f)?.name ?? '' })).filter((l) => l.name),
    }));
  const lab = me.lab;
  if (!lab) {
    return {
      nation: me.name, date: turnToDate(s.turn).label, up, own: false, teams: 0, free: 0, doctrine: '', money: inHand(me.pp),
      note: `${upFirst(theName(s, me.id))} has no design offices of its own and buys its weapons abroad. The weapons of every great power improve as the war goes on, each new design arriving in the month history brought it into service.`,
      bureau: null, fields: [], others,
    };
  }
  const free = teamsFree(lab);
  const cost = bureauCost(me);
  const fields = FIELDS.map((f: Field) => {
    const spec = RESEARCH.fields[f];
    const cur = inService(me.id, lab, f), next = nextStep(me.id, lab, f);
    const ahead = Math.round(monthsAhead(lab, f));
    const eta = arrival(s, me.id, f);
    const k = lead(s, me.id, f);
    const pct = Math.round(spec.per * k * 100);
    const n = lab.teams[f];
    const at = (t: number): number => Math.max(0, Math.min(WAR_ENDS, t)) / WAR_ENDS;
    return {
      id: f, label: f === 'doctrine' ? `${spec.label}: ${doctrineOf(me.id)}` : spec.label,
      ahead, pace: ahead > 0 ? `${ahead} month${ahead === 1 ? '' : 's'} ahead` : ahead < 0 ? `${-ahead} month${ahead === -1 ? '' : 's'} behind` : 'On history\'s schedule',
      now: cur?.name ?? 'nothing yet',
      next: next ? `Next: ${next.name}. History had it in ${when(next.at)}; ${eta === null ? 'at this pace it never comes' : `yours is due ${when(eta)}`}.` : 'The designers have nothing further on the drawing board.',
      effect: k ? `${spec.who}: ${pct > 0 ? '+' : ''}${pct}% while these designs are ${Math.abs(k) === 1 ? 'a generation' : `${Math.abs(k)} generations`} ${k > 0 ? 'ahead of' : 'behind'} history.` : '',
      good: k > 0,
      teams: n, max: MAX_TEAMS, work: PACE[n] ?? '',
      more: up && n < MAX_TEAMS && free > 0, fewer: up && n > 0,
      fill: at(lab.clock[f]), today: at(lab.months),
      marks: stepsOf(me.id, f).filter((st) => st.at > 0).map((st) => ({ at: at(st.at), got: st.at <= lab.clock[f], name: `${st.name}: ${when(st.at)} in history` })),
    };
  });
  return {
    nation: me.name, date: turnToDate(s.turn).label, up, own: true, teams: teamsTotal(lab), free, doctrine: doctrineOf(me.id), money: inHand(me.pp),
    note: 'Every design team keeps one branch of the armed forces on history\'s schedule. Put a second team on a branch and its next designs arrive early; take the team away and the branch falls behind. In battle a design counts for as long as it is ahead of its time.',
    bureau: cost === null ? null : { cost: shown(cost), can: up && me.pp >= cost, why: !up ? 'It is not your month.' : me.pp < cost ? `Needs ${shown(cost).toLocaleString('en-US')}; the treasury has ${inHand(me.pp).toLocaleString('en-US')}.` : '' },
    fields, others,
  };
}

/** The names a player reads for the aircraft the 3D game draws (src/battle/air/doctrine.ts fighterOf, bomberOf). A country's plain machine has none. */
const PLANE_NAME: Record<string, string> = {
  Lancaster: 'Lancaster', Wellington: 'Wellington', B17: 'B-17', He111: 'He 111', SM79: 'SM.79', Pe2: 'Pe-2', LeO451: 'LeO 451', Betty: 'G4M', Nell: 'G3M',
  Bf109: 'Bf 109', Fw190: 'Fw 190', Hurricane: 'Hurricane', Spitfire: 'Spitfire', Warhawk: 'P-40', Mustang: 'Mustang', Yak: 'Yak', D520: 'D.520', C202: 'C.202', Zero: 'Zero',
};

/** The machine a research row brings a country's squadrons, the one it replaces, the year it first flies and whether that year is still ahead; null where the row brings none. */
function planeBrought(s: Game, nat: string, id: string): { who: string; name: string; old: string; y: number; wait: boolean } | null {
  const of = id === 'escorts' ? fighterOf : id === 'heavybombers' ? bomberOf : null;
  if (!of) return null;
  const year = 1939 + Math.floor((Math.max(1, s.turn) + 7) / 12);
  // The first design year the row opens, and the last it leaves open without it (the two bounds of 'designs').
  const from = id === 'escorts' ? 1943 : 1942, was = of(nat, 1941);
  for (let y = from; y <= 1946; y++) {
    const now = of(nat, y);
    if (now === was) continue;
    const name = PLANE_NAME[now];
    if (!name) return null;
    return { who: id === 'escorts' ? 'fighter' : 'bomber', name, old: PLANE_NAME[was] ? ` in place of the ${PLANE_NAME[was]}` : '', y, wait: y > Math.max(from, year) };
  }
  return null;
}
/**
 * The aircraft a research row brings to the player's own squadrons, in a sentence for the research page, or '' where
 * it brings none. Two rows decide which machines a country flies (the 'designs' of view(), doctrine.ts designYear):
 * without Long-range fighters its fighters stay at their 1941 marks, without Four-engined bombers its bombers do. The
 * page said only "Bombers that get through do 8% more damage", so a player leading Britain could not know that his
 * Lancasters wait on that row (22 December 2026, from the air battles' find that almost no war showed a Lancaster).
 * Read from the same two functions the battle's models are picked by, so the sentence cannot name another machine
 * than the one that flies; a machine that also waits for its own year (the Mustang, 1944) says so.
 */
function planeWords(s: Game, nat: string, id: string, done: boolean): string {
  const p = planeBrought(s, nat, id);
  if (!p) return '';
  const { who, name, old, y, wait } = p;
  if (done) return wait ? `From ${y} your ${who} squadrons fly the ${name}${old}.` : `Your ${who} squadrons fly the ${name}${old}.`;
  // (The playtest, 22 December 2026: Canada still on the Wellington beside a Britain that never took the row. A
  // country that cannot research the row itself, rider b542, is not told that it can: a dominion has it once its
  // senior partner has researched it, and the sentence names that partner. Any other country that waits for a
  // great power's plans is told so by the row's own reason, and nothing is promised here.)
  let when = 'once this is researched';
  if (whyNoTechPlans(s, nat, id) !== null) {
    const senior = PLANS.kin[nat];
    if (senior === undefined) return '';
    when = theWords(`once ${s.nations[senior]?.name ?? senior} has researched this`);
  }
  return `Your ${who} squadrons fly the ${name}${old} ${when}${wait ? `, from ${y} at the earliest` : ''}.`;
}
/**
 * A finished research on the month's report: its name, with the aircraft it brings the player's squadrons in brackets
 * ("Research complete: Four-engined bombers (Lancaster)", "… Long-range fighters (Mustang, from 1944)"), and the
 * research page's own sentence as the row's tip. A research that brings no machine reads as it always did.
 */
function researchRow(s: Game, name: string): { text: string; tip: string } {
  const plain = `Research complete: ${name}`;
  try {
    const id = TECH_TREE.techs.find((t) => t.name === name)?.id;
    const p = id && s.human ? planeBrought(s, s.human, id) : null;
    if (!p || !id || !s.human) return { text: plain, tip: '' };
    return { text: `${plain} (${p.name}${p.wait ? `, from ${p.y}` : ''})`, tip: planeWords(s, s.human, id, true) };
  } catch { return { text: plain, tip: '' }; }
}

/**
 * The technology tree of the grand campaign as the player's nation sees it: every technology with its branch and
 * step, what it does, what it needs, where it stands, and why it cannot be started now. ok is false in a
 * historical scenario, where research runs on history's clock and research() is the screen to show.
 */
function tech() {
  const s = game();
  const t = techTree(s);
  const me = s.human ? s.nations[s.human] : null;
  if (!t || !me) return { ok: false };
  const up = humanUp(s) && !onEve(s);
  // (Brian, 8 December 2026, as Sweden: "I wasn't able to pick 2 research options". The browser's tree says which of a
  // smaller country's teams is its secret service's and works the Intelligence branch alone (rider b542); the 3D tree
  // counted it with the others and never said so. spyNote is that line, and which team is the idle one.)
  const spyNote = !t.spyTeams ? ''
    : `${t.spyTeams === 1 ? `One of your ${t.teams} research teams is the secret service's own: it works` : `${t.spyTeams} of your ${t.teams} research teams are the secret service's own: they work`} only on the Intelligence branch.`
      + (t.spyFree > 0 && t.free === 0 ? ` ${t.spyFree === 1 ? 'It is the team standing idle: give it a project' : 'They are the teams standing idle: give them projects'} from the Intelligence branch.` : '');
  return {
    ok: true, nation: me.name, date: turnToDate(s.turn).label, up,
    teams: t.teams, busy: t.busy, idle: Math.max(0, t.teams - t.busy), done: t.done, total: t.total,
    spyTeams: t.spyTeams, spyFree: t.spyFree, free: t.free, spyNote,
    eras: t.eras,
    branches: t.branches,
    nodes: t.nodes.map((n) => ({
      id: n.id, branch: n.branch, tier: n.tier, name: n.name, text: n.text, rule: ((more) => (more ? `${n.rule} ${more}` : n.rule))(planeWords(s, me.id, n.id, n.state === 'done')), state: n.state,
      months: n.months, left: n.left, of: n.of,
      needs: n.needs.filter((x) => !x.done).map((x) => x.name),
      // (The research tree's chart.) Its year and its months in its own time; every need, met or not; and its tag.
      year: n.year, base: n.base,
      all: n.needs.map((x) => ({ id: x.id, name: x.name, done: x.done })),
      tag: ((raw) => (raw?.unlock?.length ? 'NEW UNIT' : raw?.slots ? `+${raw.slots} TEAM${raw.slots === 1 ? '' : 'S'}` : ''))(TECH_TREE.techs.find((x) => x.id === n.id) as { unlock?: string[]; slots?: number } | undefined),
      can: up && n.state === 'ready' && n.why === null,
      why: n.state === 'ready' ? (!up ? 'It is not your month.' : n.why ?? '') : '',
      stop: up && n.state === 'work',
    })),
  };
}

/** Puts one of the player's free research teams to work on a technology. */
function techStart(id: string) {
  const s = game();
  const why = whyNotOrderResearch(s, id);
  return { ok: orderResearch(s, id), why: why ?? '', view: view() };
}

/** Takes the player's team off a technology. The work done on it is lost. */
function techStop(id: string) {
  const s = game();
  return { ok: orderStopResearch(s, id), view: view() };
}

/** Puts this many design teams on a branch of the player's research. */
function teams(field: string, n: number) {
  const s = game();
  return { ok: orderTeams(s, field as Field, n), view: view() };
}

/** Founds one more design team for the player, paid for from the treasury. */
function bureau() {
  const s = game();
  return { ok: orderBureau(s), view: view() };
}

/**
 * The generals of the player's nation: those in command and those waiting for one, each with his rank, skills,
 * traits and record, and the corps that have no general, with the best man waiting for each.
 */
function generals() {
  const s = game();
  const me = s.human && s.nations[s.human]?.alive ? s.nations[s.human] : null;
  if (!me) return null;
  const up = humanUp(s) && !onEve(s);
  const corpsLine = (c: Corps): string => `${c.name} (${KIND[c.kind].label.toLowerCase()}, ${c.divs} division${c.divs === 1 ? '' : 's'}) at ${s.regions[c.reg].name}`;
  const mine = s.generals.filter((x) => x.nat === me.id && (x.status === 'active' || x.status === 'wounded'));
  const list = mine.sort((a, b) => (a.corps >= 0 ? 0 : 1) - (b.corps >= 0 ? 0 : 1) || b.level - a.level || a.id - b.id).map((x) => {
    const c = corpsOf(s, x);
    const next = xpToNext(x);
    return {
      id: x.id, name: x.name, rank: rankOf(x), level: x.level, points: up ? x.points : 0,
      progress: Number.isFinite(next) && next > 0 ? Math.max(0, Math.min(1, x.xp / next)) : 1,
      where: x.status === 'wounded' ? `Wounded: fit again in ${turnToDate(x.backOn).label}` : c ? `Commands ${corpsLine(c)}` : 'Waiting for a command',
      commands: !!c, waiting: x.status === 'active' && !c,
      record: x.rec.battles ? `${x.rec.battles} battle${x.rec.battles === 1 ? '' : 's'}, ${x.rec.won} won${x.rec.wounds ? `, wounded ${x.rec.wounds === 1 ? 'once' : `${x.rec.wounds} times`}` : ''}` : 'No battles yet',
      skills: SKILLS.map((k) => ({ id: k, label: COMMAND.skills[k].label, value: x.skills[k], max: COMMAND.skillMax, blurb: COMMAND.skills[k].blurb, more: up && x.points > 0 && x.skills[k] < COMMAND.skillMax })),
      traits: x.traits.map((t) => COMMAND.traits[t]).filter(Boolean).map((t) => ({ label: t.label, good: t.good, effect: t.effect })),
      relieve: up && x.status === 'active' && !!c,
      // Dismissed for good. A popular general's going is taken badly by the army.
      sack: up && x.status === 'active', popular: popular(x),
    };
  });
  const free = waiting(s, me.id);
  const empty = vacant(s, me.id).filter((c) => !c.dead)
    .sort((a, b) => b.divs - a.divs || a.id - b.id)
    .map((c) => {
      // The man on the list who suits this corps best, if any may take it this month.
      const able = free.filter((x) => !whyNotAssign(s, x, c)).sort((a, b) => fit(s, b, c) - fit(s, a, c) || b.level - a.level);
      const best = able[0];
      const why = whyNotPromote(s, c);
      return {
        corps: c.id, name: c.name, line: `${KIND[c.kind].label}, ${c.divs} division${c.divs === 1 ? '' : 's'}, at ${s.regions[c.reg].name}`,
        best: best && up ? { id: best.id, name: best.name, rank: rankOf(best), level: best.level } : null,
        promote: up && !why && canOrder(s, c), whyPromote: why || (!up ? 'It is not your month.' : canOrder(s, c) ? '' : 'This corps cannot be given orders this month.'),
      };
    });
  return {
    nation: me.name, date: turnToDate(s.turn).label, up, capital: Math.floor(me.pc), promoteCost: COMMAND.promote.pc,
    commanding: list.filter((x) => x.commands).length, waiting: free.length,
    note: `A corps with no general fights by the book. Give it one who is waiting, or promote an unknown officer from its ranks for ${COMMAND.promote.pc} political capital: he starts at level 1 and learns faster than the old guard. Generals gain experience in battle, and each new level gives a skill point to spend.`,
    generals: list, vacant: empty,
  };
}

/** Gives one of the player's waiting generals a corps. */
function assign(general: number, corps: number) {
  const s = game();
  return { ok: humanUp(s) && orderAssign(s, general, corps), view: view() };
}

/** Promotes an unknown officer to command one of the player's corps. */
function promoteIn(corps: number) {
  const s = game();
  const gen = humanUp(s) ? orderPromote(s, corps) : null;
  return { ok: !!gen, name: gen ? `${rankOf(gen)} ${gen.name}` : '', view: view() };
}

/** Takes one of the player's generals off his corps and puts him back on the list. */
function relieveOf(general: number) {
  const s = game();
  return { ok: humanUp(s) && orderRelieve(s, general), view: view() };
}

/** Dismisses a general for good. */
function sackGeneral(general: number) {
  const s = game();
  const h0 = s.headlines.length;
  const ok = humanUp(s) && orderSack(s, general);
  return { ok, note: s.headlines.slice(h0).map((h) => h.text).join(' '), view: view() };
}

/** The picked corps' standing order about drafts: take them as they come, or keep the veterans together and take none. */
function draftsFor(ids: number[], take: boolean) {
  const s = game();
  let n = 0;
  for (const c of corpsById(s, ids)) if (orderDrafts(s, c, take)) n++;
  return { ok: n > 0, note: n ? (take ? 'They take drafts as they come: their ranks fill, and the new men water down their experience.' : 'They keep their veterans together and take no drafts: they stay seasoned, and do not recover their strength.') : 'That order cannot be given to them.', view: view() };
}

/** (Release 2) Sends the picked corps to the battle schools for this month, or calls them back. */
function schoolFor(ids: number[], go: boolean) {
  const s = game();
  const cs = corpsById(s, ids);
  const why = go ? cs.map((c) => whyNoSchool(s, c)).find((w) => !!w) ?? '' : '';
  let n = 0;
  for (const c of cs) if (orderSchool(s, c, go)) n++;
  const note = !n ? (why || 'That order cannot be given to them.')
    : go ? `${n === 1 ? 'The corps goes' : `${n} corps go`} to the battle schools for the month. Left in peace, ${n === 1 ? 'it comes' : 'they come'} back a grade better when your next month opens, and ${n === 1 ? 'takes' : 'take'} no orders till then.`
      : `${n === 1 ? 'The corps is' : `${n} corps are`} called back from the battle schools, and ready for orders. ${n === 1 ? 'It has' : 'They have'} had no term.`;
  return { ok: n > 0, note, view: view() };
}

/** Places the army as the staff advises, on the eve of war. */
function evePlanGo() {
  const s = game();
  const n = orderEvePlan(s);
  return { ok: n > 0, note: n ? `The staff's plan is carried out: ${n} corps ${n === 1 ? 'is' : 'are'} moved by rail to ${n === 1 ? 'its place' : 'their places'}.` : 'The army already stands where the staff would have it, or cannot be moved.', view: view() };
}

/** Spends one of a general's skill points. */
function skillUp(general: number, skill: string) {
  const s = game();
  return { ok: humanUp(s) && orderSkill(s, general, skill as Skill), view: view() };
}

const PATH_TEXT: Record<PathId, { title: string; text: string }> = {
  axis: { title: 'Join the Axis', text: 'Germany\'s side. Axis armies may cross your land and yours theirs, you share their supply lines, and you can go to war beside them. You are at war with nobody until you declare it or the Allies do.' },
  allies: { title: 'Join the Allies', text: 'Britain\'s side. Allied armies may cross your land and yours theirs, you share their supply lines, and you can go to war beside them. You are at war with nobody until you declare it or the Axis does.' },
  alone: { title: 'Stand alone', text: 'You are at nobody\'s side and nobody\'s quarrel is yours. If you are attacked you fight alone, unless you choose a side then.' },
  found: { title: 'Found the League', text: 'A third alliance, of smaller nations, apart from the Axis and the Allies. Its members are allies of one another, and war on one is war on them all. Pick the country that founds it with you; as a member you can invite more.' },
  join: { title: 'Join the League', text: 'The third alliance, of smaller nations, apart from the Axis and the Allies. Its members are allies of one another, and war on one is war on them all.' },
};

/** The player's small country takes a path: joins a bloc, stands alone, founds the League with a partner, or joins it. */
function takePathOf(id: string, partner = '') {
  const s = game();
  const h0 = s.headlines.length;
  const ok = orderPath(s, id as PathId, partner || undefined);
  const news = s.headlines.slice(h0).map((h) => h.text);
  return { ok, note: !ok ? 'That path cannot be taken today.' : news.length ? news.join(' ') : 'It is done.', view: view() };
}

/** The player, a member of the League, invites a willing country into it. */
function inviteNation(nat: string) {
  const s = game();
  const h0 = s.headlines.length;
  const why = whyNotLeagueInvite(s, nat);
  const ok = orderLeagueInvite(s, nat);
  const news = s.headlines.slice(h0).map((h) => h.text);
  return { ok, note: !ok ? why ?? 'They would not join today.' : news.length ? news.join(' ') : `${upFirst(theName(s, nat))} joins ${LEAGUE.name}.`, view: view() };
}

/** Spends the player's political capital to pull a neutral toward his bloc, and says what came of it. */
function courtNation(nat: string) {
  const s = game();
  const h0 = s.headlines.length;
  const before = s.nations[nat]?.opinion ?? 0;
  const ok = orderCourt(s, nat);
  const news = s.headlines.slice(h0).map((h) => h.text);
  const moved = Math.round(Math.abs((s.nations[nat]?.opinion ?? 0) - before));
  const note = !ok ? 'They could not be courted this month.' : news.length ? news.join(' ') : `Your envoys are heard in ${theName(s, nat)}: opinion there moves ${moved} point${moved === 1 ? '' : 's'} your way.`;
  return { ok, note, view: view() };
}

const dateOf = (turn: number): string => turnToDate(turn).label;

/** One corps' service record: what it is, where it came from, the honours it carries and its diary, newest first. */
function record(id: number) {
  const s = game();
  const c = s.corps.find((x) => x.id === id);
  if (!c) return null;
  const n = s.nations[c.nat];
  const gen = generalOf(s, c);
  const mine = c.nat === s.human;
  const notes: string[] = [];
  if (c.home !== undefined && mine && c.kind !== 'fort') {
    const home = s.regions[c.home];
    notes.push(c.rec?.exile
      ? `Home: ${home.name}. It is in enemy hands. The corps attacks ${Math.round(STORIES.home.attack * 100)}% stronger to win it back.`
      : `Home: ${home.name}. The corps defends it ${Math.round(STORIES.home.defence * 100)}% stronger than any other ground.`);
  }
  for (const r of s.stories.rivals.filter((x) => x.mine === c.id).slice(-2)) {
    const adj = s.nations[r.theirsNat]?.adj ?? '';
    notes.push(r.over
      ? `Old enemy: ${adj} ${r.theirsName}. ${r.over === 'won' ? `Destroyed by this corps in ${dateOf(r.ended ?? r.since)}, after ${r.met} meetings.` : r.over === 'lost' ? `It had the better of this corps in the end, ${dateOf(r.ended ?? r.since)}.` : `Lost elsewhere in ${dateOf(r.ended ?? r.since)}.`}`
      : `Old enemy: ${adj} ${r.theirsName}. They first met at ${s.regions[r.first]?.name ?? 'the front'} and have met ${r.met} times.`);
  }
  return {
    id: c.id,
    name: c.name,
    nick: c.nick ?? null,
    what: `${n.adj} ${KIND[c.kind].label.toLowerCase()}${isGuards(s, c) ? ` \u00B7 ${designation(c.nat)}` : ''} \u00B7 ${c.divs} division${c.divs > 1 ? 's' : ''} \u00B7 ${men(c).toLocaleString('en')} men`,
    where: `At ${s.regions[c.reg].name}${gen ? ` \u00B7 ${rankOf(gen)} ${gen.name}` : ''}`,
    raised: `Raised ${c.heir !== undefined ? 'again ' : ''}${dateOf(c.born ?? 1)}${c.home !== undefined ? ` at ${s.regions[c.home].name}` : ''} \u00B7 ${stat(s, c, 'service')} months in service`,
    xp: Math.round(c.xp * 100),
    grade: grade(c.xp),
    notes,
    honours: [...honoursOf(s, c).map((a) => ({
      title: awardTitle(s, a), name: honourDef(a.hon)?.name ?? '', citation: citation(s, a), date: dateOf(a.turn),
      ribbon: honourDef(a.hon)?.ribbon ?? ['#b08d57', '#f2ead6'], old: !!a.old,
    })),
      // (Release 2, heldline.ts, behind its switch) The 'held the line' medal and its citation.
      ...(() => {
        const h = heldRibbon(s, c);
        if (!h || !c.held) return [];
        return [{ title: h.title, name: 'Held the line', citation: `${c.name} held its ground at ${s.regions[c.held.at]?.name ?? 'the line'} with ${heldChanceWords(c.held.chance)} of holding it, and was still in the line when it was over.`, date: dateOf(c.held.turn), ribbon: h.ribbon, old: false }];
      })()],
    diary: (c.log ?? []).slice(-14).reverse().map((line) => ({ date: dateOf(line[0]), text: diaryText(s, c, line) })),
  };
}

/** The roll of honour and the memorial wall: the player's nation's, or everybody's when nobody is being led. */
function roll() {
  const s = game();
  const me = s.human;
  const ours = <T extends { nat: string }>(list: T[]): T[] => (me ? list.filter((x) => x.nat === me) : list);
  return {
    awards: ours(s.stories.awards).filter((a) => !a.old).slice(-40).reverse().map((a) => ({
      id: a.id, title: awardTitle(s, a), name: honourDef(a.hon)?.name ?? '', unit: a.name, nat: a.nat, kind: a.kind,
      citation: citation(s, a), date: dateOf(a.turn), ribbon: honourDef(a.hon)?.ribbon ?? ['#b08d57', '#f2ead6'], fame: fameOf(a),
    })),
    fallen: ours(s.stories.fallen).slice(-40).reverse().map((f) => ({
      name: f.name, nat: f.nat, date: dateOf(f.turn), where: s.regions[f.reg]?.name ?? '', how: f.how,
      by: s.nations[f.by]?.adj ?? f.by, general: f.general ?? null, honours: honoursOf(s, f).map((a) => awardTitle(s, a)),
    })),
  };
}

/** The raids flown in a month as the player may know them, and how many air battles the war has seen (for checking). */
function raidsFlown(turn?: number) {
  const s = game();
  return { sea: s.seaReports.map((r) => [r.id, r.turn, r.zoneName]), battles: s.flags.airBattles ?? 0, reports: s.airReports.length, turns: [...new Set(s.airReports.map((r) => r.turn))], raids: flownRaids(s, turn ?? s.turn) };
}

// ---- FIRST COMMAND: the first hour's ten staff notes (rules 84.3.3) -------------------------------------------
// The lessons, their words and the tests of their deeds are the shared rules' (src/campaign/lessons.ts, read from
// data/campaign/lessons.json): the game keeps nothing of its own but where the note is drawn. The notebook (which
// lessons are done, put away or shown) is the player's, not the campaign's: the game hands it in from its own small
// file beside the options with TC.notebook(kept), and writes it back whenever an answer carries `book`.
//
// Deeds are read across the player's own orders (the handoff, first-hour/HANDOFF-3D.md, section 3): what a march, a
// train, an attack, a storm, a raid or an arsenal order brought about is read off the war as the call returns, as the
// browser reads it off the page between two drawings. Nothing his staff does is read: a desk or a depth handed over
// in the middle of his month (where the staff works at once, trap 4) and the other nations' moves at the month's end
// (trap 2) go through calls that read no deeds. The two deeds only the screen sees, the month card put down ('card')
// and a line of it followed ('line'), the game reports by name with TC.lessonDeed.

/**
 * What only the screen can see: whether the month card is open, the corps of the army in hand, and whether the page a
 * lesson sends the player to is open (the ARSENAL, lesson 10's: its note then says its 'there' words).
 */
type LessonMoment = { card?: boolean; inHand?: number[]; open?: boolean };

let lessonBook: Notebook = readNotebook(null);
/** The notebook changed since the game last wrote it to the player's file. */
let lessonBookChanged = false;
/** Lessons stamped DONE since the game last asked, in order: the note it shows takes the stamp. */
let lessonStamps: string[] = [];
/** The tip on screen, the month it came in, and the orders given since: it goes at the next order or the month's end. */
let lessonTip: { id: string; turn: number; acts: number } | null = null;
/** How many of his lines were cut through no guns when his month was last open (-1: not yet counted in this campaign). */
let lessonCuts = -1;

/** The one of the four notes after the ten that the desk shows, or ''; and the month in which one was last done or put away: the next waits it out. */
let moreShown = '', moreLast = -1;

/** A campaign begun or read in: nothing of the last one's notes stands on the desk. */
function lessonsBegin(first: boolean): void {
  lessonStamps = []; lessonTip = null; lessonCuts = -1;
  moreShown = ''; moreLast = -1;
  if (first) {
    // (As the browser's lessonsBegun: a player who had switched the notes off and comes back through FIRST COMMAND has
    // them in its campaign again, and in no other until he says so.)
    const off = !lessonBook.on;
    if (allDone(lessonBook)) lessonsAgain(lessonBook);
    if (off) lessonBook.set = false;
    lessonBook.on = true;
    lessonBookChanged = true;
  }
}

/** True while it is his own month to give orders in, as the notes read it (no eve of war, nobody else moving). */
const lessonUp = (s: Game): boolean => !!s.human && humanUp(s) && !onEve(s);

/** Stamps the lesson a deed earns, if its turn has come. */
function lessonDid(s: Game, deed: Deed, m: LessonMoment = {}): void {
  const got = lessonDeed(s, lessonBook, deed, m);
  if (!got.length) return;
  lessonBookChanged = true;
  for (const l of got) if (!lessonStamps.includes(l.id)) lessonStamps.push(l.id);
}

/** Stamps the one of the four notes after the ten that a deed earns. */
function moreDid(s: Game, deed: MoreDeed): void {
  const l = lessonUp(s) ? moreDeed(s, lessonBook, deed) : null;
  if (!l) return;
  moreLast = s.turn;
  lessonBookChanged = true;
  if (!lessonStamps.includes(l.id)) lessonStamps.push(l.id);
}

/** An agent of his who can be sent somewhere this month: the one the note on agents points at. */
function freeAgent(s: Game): { id: number; reg: number } | null {
  return s.intel.agents.find((a) => a.nat === s.human && a.ready <= s.turn && s.regions[a.reg].nb.some((to) => whyNotSendAgent(s, a.id, to) === null)) ?? null;
}

/** Whether the report has a line not yet checked, and he can check one this month: from the air, or with a patrol from his front. */
function canCheckReport(s: Game): boolean {
  const open = new Set((liesOn(s) ? reportView(s, photographedNow(s))?.lines ?? [] : []).filter((l) => l.open).map((l) => l.reg));
  return open.size > 0 && (patrolPlaces(s).some((p) => p.ok) || raidStopsFor(s, 'recon', -1).some((t) => !t.sea && open.has(t.id)));
}

/** Whether the moment of one of the four notes after the ten stands before him now, on the pages this game has. */
function moreStands(s: Game, due: Due): boolean {
  const me = s.human;
  if (!me) return false;
  try {
    if (due === 'goals') return GOAL_KEYS.some((k) => goalOf(s, me, k) !== undefined);
    if (due === 'town') return homeFrontOn() && buildDoorOn() && civicReady(s, me) > 0;
    if (due === 'agent') return freeAgent(s) !== null;
    if (due === 'report') return canCheckReport(s);
  } catch { /* (no such page in this campaign: its note does not come) */ }
  return false;
}

/** A tip is shown once, the first time its moment comes; the march's only once the march lesson is done. */
function lessonTipDue(s: Game, id: string): void {
  if (lessonBook.tips.includes(id) || !lessonsOn(s, lessonBook) || !TIPS.some((t) => t.id === id)) return;
  if (id === 'kept' && !isDone(lessonBook, 'march')) return;
  lessonBook.tips.push(id);
  lessonBookChanged = true;
  lessonTip = { id, turn: s.turn, acts: 0 };
}

/** His lines cut by bombers where no guns stood: the moment of the tip that says so. */
const lessonCutCount = (s: Game): number => (s.human ? s.regions.filter((r) => r.ctrl === s.human && cutThroughGuns(s, r.id) === 0).length : 0);

/** The war as an order of his finds it, to read his deeds against once it is carried out. */
interface DeedMark { turn: number; reports: number; air: number; queue: Set<number>; kept: Set<string>; hand: { id: number; reg: number }[] }
const keptMarches = (s: Game): Set<string> => new Set(Object.keys(s.flags).filter((k) => k.startsWith('march:')));
function deedMark(s: Game, ids: number[]): DeedMark | null {
  const me = s.human;
  if (!me || !lessonUp(s) || !lessonsOn(s, lessonBook)) return null;
  return {
    turn: s.turn, reports: s.reports.length, air: s.airReports.length, queue: new Set((s.nations[me]?.queue ?? []).map((b) => b.id)), kept: keptMarches(s),
    hand: ids.map((id) => s.corps.find((c) => c.id === id && !c.dead)).filter((c): c is Corps => !!c).map((c) => ({ id: c.id, reg: c.reg })),
  };
}
/** What his order brought about, read as the browser reads it between two drawings (firsthour.ts, readDeeds). */
function deedsSince(was: DeedMark, how: 'march' | 'rail' | ''): void {
  const s = game();
  const me = s.human;
  if (!me || s.turn !== was.turn || !lessonUp(s)) return;
  const fought = s.reports.slice(was.reports).filter((r) => r.attNat === me);
  if (fought.some((r) => r.town)) lessonDid(s, 'siege');
  if (fought.length) lessonDid(s, 'attack');
  const flew = s.airReports.slice(was.air);
  if (flew.some((r) => r.attNat === me && BOMBING.includes(r.mission))) lessonDid(s, 'raid');
  const queue = s.nations[me]?.queue ?? [];
  const ordered = queue.some((b) => !was.queue.has(b.id));
  if (ordered) lessonDid(s, 'order');
  // (The four after the ten: a building ordered in a town, whichever page it was ordered on.)
  if (queue.some((b) => !was.queue.has(b.id) && (b.what === 'civic' || b.what === 'work'))) moreDid(s, 'town');
  // A march kept from month to month (trap 3: even one whose first leg rides the railway is a march), or the army
  // in hand moved: by a march, or by the train it was ordered onto.
  const kept = [...keptMarches(s)].filter((k) => !was.kept.has(k));
  const moved = was.hand.some((h) => { const c = s.corps.find((x) => x.id === h.id); return !!c && !c.dead && c.reg !== h.reg; });
  // (Any order he gives puts away a tip that came before it.)
  if (lessonTip && (fought.length || moved || kept.length || flew.length || ordered || queue.length !== was.queue.size)) lessonTip.acts++;
  if (fought.length) return;
  if (kept.length) lessonTipDue(s, 'kept');
  if (kept.length || (moved && how === 'march')) lessonDid(s, 'march');
  if (moved && how === 'rail' && !kept.length) lessonDid(s, 'rail');
}

/**
 * One of the player's own orders, with its deeds read. `how` says what moving the army in hand means (a march or a
 * train); `counts` leaves out an order that is not his own doing (a desk or a depth handed to the staff).
 */
function playerOrder<A extends unknown[], R>(fn: (...a: A) => R, how: 'march' | 'rail' | '' = '', counts: (...a: A) => boolean = () => true): (...a: A) => R {
  return (...a: A): R => {
    let was: DeedMark | null = null;
    try { was = g && counts(...a) ? deedMark(g, how && Array.isArray(a[0]) ? (a[0] as number[]) : []) : null; } catch { was = null; }
    const out = fn(...a);
    if (was) { try { deedsSince(was, how); } catch { /* (the notes never stop an order) */ } }
    return out;
  };
}
/** A page he opens, with the deed of the note on goals read: GOALS opened. */
function pageWithNotes(id: string, region = -1) {
  const out = page(id, region);
  if (out && id === 'goals' && g) { try { moreDid(g, 'goals'); } catch { /* (the notes never keep a page shut) */ } }
  return out;
}
/** An act of his, with the deeds of the notes on agents and reports read: an agent sent (by road or by night), a line of the report checked. */
function actWithNotes(...a: Parameters<typeof act>): ReturnType<typeof act> {
  const out = act(...a);
  try {
    if (out.ok && g) {
      if (/^spy:(send|drop):/.test(a[0])) moreDid(g, 'agent');
      else if (/^spyrep:(photo|patrol):/.test(a[0])) moreDid(g, 'check');
    }
  } catch { /* (nor stop an order) */ }
  return out;
}
/** The calls of the page actions that are the staff's work, not his: a depth, a desk or the staff's purse. */
const staffAct = (action: unknown): boolean => typeof action === 'string' && /^(depth|desk|cap):/.test(action);

/** The month handed over: a siege of his standing as he hands it over earns lesson 7, and the month's end lesson 5. */
function endMonthWithLessons() {
  const s = game();
  const up = lessonUp(s) && lessonsOn(s, lessonBook);
  let siegeUp = false;
  try { siegeUp = up && !isDone(lessonBook, 'city') && siegeOf(s) !== null; } catch { siegeUp = false; }
  const t0 = s.turn;
  const out = endMonth();
  const t = game();
  if (up && t.turn > t0) {
    if (siegeUp) lessonDid(t, 'siege');
    lessonDid(t, 'end');
  }
  if (lessonTip && lessonTip.turn < t.turn) lessonTip = null;
  return out;
}

/** The 3D game's own words for a control, where they are not the list's: lessons.json `names.unreal`. */
const LESSON_GAME = 'unreal';
/**
 * (Ruling b425, the design director, 18 November 2026.) The 3D game's swaps, lent here until lessons.json carries
 * them all as names.unreal: YOUR STAFF, opened from the red line under the date, where the browser has a STAFF tab; the
 * raid planned from the aircraft's own airfield; the month card's lines followed by their pins; the GUIDE on the
 * top bar. Each keeps its lesson inside its word limit (lesson 9 stays at 36).
 */
const LESSON_NAMES_3D: [string, string][] = [
  ['Open STAFF and take the air war into your own hands. In the planner choose bombers, a raid and a target.', 'In YOUR STAFF, take the air war yourself. Click your aircraft on the map: choose bombers, a raid and a target.'],
  ['STAFF hands you each desk when you want it', 'YOUR STAFF hands you each desk when you want it'],
  ['Click a line to go to its place', "Click a line's pin to go to its place"],
  ['Click one line of the card.', 'Click the pin on one line of the card.'],
  ['in the Guide', 'in the GUIDE'],
];
// (Where the list already carries names.unreal, only the pairs it lacks are added. The closing note's YOUR STAFF comes
// with the list itself, beside ruling b429's cut that keeps that note at 29: lent here, it would make the older note 31.)
try {
  const have = LESSON_NAMES[LESSON_GAME] ?? (LESSON_NAMES[LESSON_GAME] = []);
  for (const pair of LESSON_NAMES_3D) if (!have.some(([was]) => was === pair[0])) have.push(pair);
  // (Release 2, tc.UI.BuildDoor; the campaign playtest of 22 December 2026.) Behind the one BUILD door lesson 10 sends
  // the player to the door he can see: its sentence is a word shorter, so it keeps inside its limit.
  if (buildDoorOn()) {
    for (const pair of [
      ['Winter is for building: open the ARSENAL and place one order.', 'Winter is for building: open BUILD and place one order.'],
      ['in the ARSENAL', 'in BUILD'],
    ] as [string, string][]) if (!have.some(([was]) => was === pair[0])) have.push(pair);
  }
} catch { /* (the list's own words, then) */ }

/**
 * A lesson as the screen shows it: its number, its words with the campaign's places filled in, and its deed line.
 * `open`: the page it sends the player to is open, and a lesson with words for that says them (lesson 10 in the
 * ARSENAL asks for the artillery corps: a note never asks for what is already done, the UI director, build 1640).
 */
function lessonShown(s: Game, l: Lesson, open = false, of = LESSONS.length) {
  const w = lessonWords(s, l, LESSON_GAME, '', open);
  return { kind: 'lesson', id: l.id, n: l.n, of, head: w.head, text: w.text, deed: w.deed, does: l.does, due: l.due };
}

/** The army lesson 4 points at when none is in hand: one of his with a move left beside the enemy (the browser's flag). */
function lessonFoeFlag(s: Game, inHand: number[]): number {
  const me = s.human;
  if (!me) return -1;
  const beside = s.regions.find((r) => r.units.some((c) => c.nat === me && c.ap > 0 && !c.dead) && r.nb.some((k) => s.regions[k].units.some((u) => s.nations[me].atWar.includes(u.nat))));
  if (beside) return beside.id;
  const held = s.corps.find((c) => inHand.includes(c.id) && !c.dead);
  return held ? held.reg : -1;
}

/**
 * The note on the desk now, for the moment the screen describes: the lesson due, a tip, or the closing note; lesson
 * 1 laid on the month card while it is open; the lessons stamped since last asked; and the notebook when it changed.
 * The army in hand earns lesson 2 (its deed is picking one up). `region` is where the pointer stands on the map for
 * a lesson that points at a flag: the army to pick up, one beside the enemy, the province under siege.
 */
function lessonNow(moment: LessonMoment = {}) {
  const s = game();
  const m: Moment = { card: !!moment.card, inHand: (moment.inHand ?? []).filter((id) => Number.isFinite(id)) };
  const on = lessonsOn(s, lessonBook), up = lessonUp(s);
  let note: Record<string, unknown> | null = null;
  let laid: Record<string, unknown> | null = null;
  moreShown = '';
  if (on && up) {
    if (m.inHand!.length && s.corps.some((c) => m.inHand!.includes(c.id) && !c.dead && c.nat === s.human && canOrder(s, c))) lessonDid(s, 'pick', m);
    if (!lessonBook.tips.includes('cut')) {
      const cuts = lessonCutCount(s);
      if (lessonCuts >= 0 && cuts > lessonCuts) lessonTipDue(s, 'cut');
      lessonCuts = cuts;
    }
    const l = currentLesson(s, lessonBook, m);
    if (lessonTip && !(lessonTip.acts < 1 && lessonTip.turn === s.turn)) lessonTip = null;
    // (A lesson that comes only with the month card goes before a tip, which waits until the card is put down.)
    if (lessonTip && !(l?.due === 'card' && m.card)) {
      const t = TIPS.find((x) => x.id === lessonTip!.id);
      if (t) note = { kind: 'tip', id: t.id, n: 0, of: LESSONS.length, head: '', text: namedWords(t.text, LESSON_GAME), deed: '', does: '', due: t.when };
    } else if (l && l.id === 'month') {
      // (Lesson 1 lies on the month card itself and nowhere else.)
      laid = lessonShown(s, l);
    } else if (l) {
      note = lessonShown(s, l, !!moment.open);
      const at = l.id === 'pickup' ? pickupPlace(s) : l.id === 'attack' ? lessonFoeFlag(s, m.inHand!) : l.id === 'city' ? siegeOf(s)?.region ?? -1 : -1;
      note.region = at;
    } else if (closingOwed(s, lessonBook)) {
      const w = lessonWords(s, { ...LESSONS[0], text: CLOSING.text, deed: '' }, LESSON_GAME);
      note = { kind: 'closing', id: CLOSING.id, n: 0, of: LESSONS.length, head: CLOSING.head, text: w.text, deed: '', does: '', due: '' };
    } else {
      // (After the ten and their closing note: one of the four, a month at a time.)
      const more = currentMore(s, lessonBook, (due) => moreStands(s, due), moreLast);
      if (more) {
        moreShown = more.id;
        note = { ...lessonShown(s, more, false, MORE.length), region: more.due === 'agent' ? freeAgent(s)?.reg ?? -1 : -1 };
      }
    }
  }
  const stamped = lessonStamps;
  lessonStamps = [];
  const out = { on, first: firstCommand(s), note, laid, stamped, waiting: waitingCount(lessonBook), done: doneCount(lessonBook), ...(lessonBookChanged ? { book: lessonBook } : {}) };
  lessonBookChanged = false;
  return out;
}

/** A deed only the screen sees, reported by name: 'card' (the month card lesson 1 lay on, put down) or 'line' (a line of the month card followed). */
function lessonDeedOf(deed: string, moment: LessonMoment = {}) {
  const s = game();
  if ((deed === 'card' || deed === 'line') && lessonUp(s)) lessonDid(s, deed, { card: !!moment.card, inHand: moment.inHand ?? [] });
  return lessonNow(moment);
}

/**
 * What the player does with the notes: 'later' puts the note away (it waits in the Guide), 'back:<id>' brings one
 * back, 'again:<id>' arms a lesson done for its next moment (SHOW ME AGAIN), 'all' the ten from the first, 'on' and
 * 'off' the setting, 'close' the closing note, and 'tip' puts the tip away. Answers as lessonNow does.
 * (The setting is his own once he has pressed it, or asked for a note by name, as the browser has it (firsthour.ts):
 * until 22 December 2026 this file never said so, and in any war but FIRST COMMAND's the Guide's ON brought no note.)
 * 'field' is the practice battle's STAFF NOTES FROM THE FIRST: notes he had switched off are as they come again, in FIRST
 * COMMAND's campaign alone, and his own war is not taught from the first lesson because he practised a battle.
 */
function lessonAct(action: string, moment: LessonMoment = {}) {
  const s = game();
  const [what, id = ''] = action.split(':');
  if (what === 'later') { const l = lessonsOn(s, lessonBook) ? currentLesson(s, lessonBook, { card: !!moment.card, inHand: moment.inHand ?? [] }) : null; if (l && l.id !== 'month') putAway(lessonBook, l.id); else if (!l && moreShown) { putAway(lessonBook, moreShown); moreLast = s.turn; } }
  else if (what === 'back' || what === 'again') {
    if (what === 'back') bringBack(lessonBook, id); else showAgain(lessonBook, id);
    if (MORE.some((l) => l.id === id)) moreLast = -1; // (asked for by name: it does not wait for next month)
    if (!notesWanted(s, lessonBook)) { lessonBook.on = true; lessonBook.set = true; }
  }
  else if (what === 'all') lessonsAgain(lessonBook);
  else if (what === 'on' || what === 'off') { lessonBook.on = what === 'on'; lessonBook.set = true; }
  else if (what === 'field') { if (!lessonBook.on) { lessonBook.on = true; lessonBook.set = false; } }
  else if (what === 'close') { if (!lessonBook.done.includes(CLOSING.id)) lessonBook.done.push(CLOSING.id); moreLast = s.turn; }
  else if (what === 'tip') { lessonTip = null; return lessonNow(moment); }
  else return lessonNow(moment);
  lessonBookChanged = true;
  return lessonNow(moment);
}

/** The notebook from the player's file (any shape: what is missing is a new player's), or as it stands. */
function lessonNotebook(kept?: unknown) {
  if (kept !== undefined) { lessonBook = readNotebook(kept); lessonBookChanged = false; }
  return { book: lessonBook, door: { ...LESSON_DOOR, done: allDone(lessonBook), line: allDone(lessonBook) ? LESSON_DOOR.again : LESSON_DOOR.fresh }, campaign: FIRST_COMMAND, setting: LESSON_SETTING };
}

const WORD_COUNT = ['None', 'One', 'Two', 'Three', 'Four', 'Five', 'Six', 'Seven', 'Eight', 'Nine', 'Ten', 'Eleven', 'Twelve', 'Thirteen', 'Fourteen'];
/** The Guide's first page: the ten lessons, each done, waiting or to come, under its month in FIRST COMMAND, and the four notes after them. */
function lessonGuide(moment: LessonMoment = {}) {
  const s = g;
  const first = !!s && firstCommand(s);
  let cur = '';
  try { cur = s && lessonsOn(s, lessonBook) ? currentLesson(s, lessonBook, { card: !!moment.card, inHand: moment.inHand ?? [] })?.id ?? moreShown : ''; } catch { cur = ''; }
  const all = [...LESSONS, ...MORE];
  const waiting = all.filter((l) => !isDone(lessonBook, l.id) && (lessonBook.later.includes(l.id) || l.id === cur));
  const done = all.filter((l) => isDone(lessonBook, l.id)).length;
  const state = `${done ? `${WORD_COUNT[done]} done.` : 'None done yet.'}${waiting.length ? ` ${waiting.length === 1 ? 'One is' : `${WORD_COUNT[waiting.length]} are`} waiting for you.` : ''}`;
  let lit = false;
  const row = (l: Lesson) => {
    if (isDone(lessonBook, l.id)) return { id: l.id, n: l.n, head: l.head, state: 'done', lit: false };
    if (waiting.includes(l)) { const glow = !lit; lit = true; return { id: l.id, n: l.n, head: l.head, state: 'now', lit: glow }; }
    return { id: l.id, n: l.n, head: l.head, state: 'later', lit: false };
  };
  const groups = [
    ...LESSON_GROUPS.map((gr, k) => ({ label: first ? gr.label : gr.plain, rows: LESSONS.slice(gr.from, LESSON_GROUPS[k + 1]?.from ?? LESSONS.length).map(row) })),
    { label: MORE_LABEL, rows: MORE.map(row) },
  ];
  return { first, label: first ? 'THE GUIDE · FIRST COMMAND' : 'THE GUIDE', head: 'The ten lessons, and four more', state, groups, on: s ? notesWanted(s, lessonBook) : lessonBook.on, setting: LESSON_SETTING, waiting: waitingCount(lessonBook) };
}

/**
 * The card that opens a war played from its first month, for lesson 1 to lie on (trap 1: a war from September 1939
 * has no card until its second month). Kept as the month's card, so that the reports page shows it as it shows any
 * month's; `opening` heads it by the moment, "As September 1939 opens" (ruling 123(b)). False where there is none to open.
 */
function openingCard() {
  const s = game();
  if (!s.human || !s.nations[s.human]) return { ok: false };
  try { lastCard = { ...shownCard(s, cardOfRules(s, markOfRules(s), s.human, { opening: true, whole: true })), opening: true }; } catch { return { ok: false }; }
  return { ok: true };
}

// ---- The playtester's click-through (a development tool: Brian, 17 November 2026, "i want the playtester to really
// click everything to make sure it works in the 3d game too") --------------------------------------------------

/**
 * The digest a step is logged with, before and after: the same fields, worked out the same way, as the browser's
 * runner writes, every one from the rules' Game alone. `stamp` is djb2 over the code units of the saved game, so
 * equal stamps mean both games hold the same game.
 */
function digest(region = -1, ids: number[] = [], fleet = -1) {
  const s = game();
  const me = s.human;
  const text = saveGame(s);
  let h = 5381;
  for (let i = 0; i < text.length; i++) h = ((h << 5) + h + text.charCodeAt(i)) | 0;
  const mine = me ? s.corps.filter((c) => !c.dead && c.nat === me) : [];
  const groups = me ? s.airFleets.filter((f) => f.nat === me && f.ftr + f.bmr > 0) : [];
  const hand: (number | string)[][] = [];
  for (const id of ids) { const c = s.corps.find((x) => x.id === id && !x.dead); if (c) hand.push([c.id, s.regions[c.reg]?.name ?? '', c.ap]); }
  const f = fleet >= 0 ? s.fleets.find((x) => x.id === fleet) : undefined;
  if (f) hand.push([f.id, f.stance === 'port' && f.base >= 0 ? s.regions[f.base]?.name ?? '' : s.seas[f.zone]?.name ?? '']);
  const fields = {
    month: turnToDate(s.turn).label, turn: s.turn,
    holder: region >= 0 && s.regions[region] ? s.regions[region].ctrl : '',
    treasury: me ? Math.round(s.nations[me].pp * 100) / 100 : 0,
    wars: me ? [...s.nations[me].atWar].sort() : [],
    corps: mine.filter((c) => c.kind !== 'fort').length, forts: mine.filter((c) => c.kind === 'fort').length,
    fleets: me ? s.fleets.filter((x) => x.nat === me && x.ships.bb + x.ships.cv + x.ships.ca + x.ships.dd + x.ships.ss > 0).length : 0,
    groups: groups.length, wings: groups.filter((x) => x.ship !== undefined).length,
    onOrder: me ? s.nations[me].queue.length : 0,
    hand, stamp: h,
  };
  // (the line as it is logged, written here so that both games print it the same way)
  return { ...fields, text: JSON.stringify(fields) };
}

/** A unit or a place by its name, for a step that names one: a province, a sea, a corps, a fleet, an air group. Names are matched whole first, then by how they begin, without regard to case. */
function find(name: string) {
  const s = game();
  const want = name.trim().toLowerCase();
  const pick = <T>(list: T[], of: (x: T) => string): T | undefined => list.find((x) => of(x).toLowerCase() === want) ?? list.find((x) => of(x).toLowerCase().startsWith(want));
  const me = s.human;
  const corps = pick(s.corps.filter((c) => !c.dead && (!me || c.nat === me)), (c) => c.name);
  const fleet = pick(s.fleets.filter((f) => !me || f.nat === me), (f) => f.name);
  const group = pick(s.airFleets.filter((f) => (!me || f.nat === me) && f.ftr + f.bmr > 0), (f) => f.name);
  const region = pick(s.regions, (r) => r.name);
  const sea = pick(s.seas, (z) => z.name);
  // (a corps of another country, by the name the player knows it by: for a right-click on its figure)
  let seenId = -1, seenReg = -1, seenFleet = -1;
  if (!corps && !fleet && !group && !region && !sea && me) { // (the whole picture is read only where nothing else answers to the name)
    try {
      const seenAll = view() as unknown as { corps: { id: number; nat: string; name: string; reg: number }[]; fleets: { id: number; nat: string; name: string }[] };
      const seen = pick(seenAll.corps.filter((c) => c.nat !== me), (c) => c.name);
      if (seen) { seenId = seen.id; seenReg = seen.reg; }
      // (Release 2; Brian, 26 November 2026 03:51Z) And a fleet of another country, by the name it is known by on the
      // table ("Battle Fleet", or "German ships reported"): for a right-click on its figure with a fleet in hand.
      const ship = seen ? undefined : pick(seenAll.fleets.filter((f) => f.nat !== me), (f) => f.name);
      if (ship) seenFleet = ship.id;
    } catch { /* (nothing seen of that name) */ }
  }

  return {
    region: region ? region.id : -1, sea: sea ? s.seas.indexOf(sea) : -1,
    corps: corps ? corps.id : seenId, corpsRegion: corps ? corps.reg : seenReg,
    fleet: fleet ? fleet.id : seenFleet, group: group ? group.id : -1, groupShip: group && group.ship !== undefined ? group.ship : -1, groupBase: group ? group.base : -1,
  };
}

// (The 1.5.3 patch; the playtest's finds 14, 16 and 18.) The reach says which corps of a garrison in hand come out with an
// order, and why a garrison goes nowhere (reachHand). The march up and the attack is planned with a garrison in hand as
// if out, as the reach and the odds are. A hand that is all garrison, refused a march, a train or an approach with
// nothing said, is told why in the answer, in the words the pointer gives it (sayWhyInside).
const battleTable = battleCalls({ game, attack: playerOrder(attack), raid: (k, t, ids, f) => playerOrder(act)(`raid:${k}:${t}:${ids.join('.')}`, -1, f) });
(globalThis as Record<string, unknown>).TC = {
  digest, find,
  raidsFlown, fleetInHand, warFleetAttack, briefing, sack: sackGeneral, drafts: draftsFor, school: schoolFor, evePlanGo, towns: townsList, join: joinArmyAt, sendBack, seaAt: (x: number, y: number) => { try { return { sea: seaUnder(x, y, game()) }; } catch { return { sea: seaUnder(x, y) }; } },
  land, work: playerOrder(work), force, forceOrder: playerOrder(forceOrder), seaReach, bySeaWhy, ship, landingPlan, landOn: playerOrder(landOn, 'march'), record, roll, stance, railReach, rail: playerOrder(sayWhyInside(rail, 'said', (r) => !r.moved.length, (s, cs, [ids, to]) => railTip(ids, to).no || stayLine(s, cs)), 'rail'), railShow, railTip, province, raise: playerOrder(raise), fortify: playerOrder(fortify), cancel, declare, warPlan, diplomacy, court: courtNation, path: takePathOf, invite: inviteNation, page: pageWithNotes, act: playerOrder(actWithNotes, '', (action) => !staffAct(action)), abilities, research, tech, techStart, techStop, teams, bureau, generals, assign, promote: promoteIn, relieve: relieveOf, skill: skillUp, ledger, arsenal, order: playerOrder(order), starts, grand, nationsBook, start, save, peek, peekChart, load, view, reach: reachHand, marchPlan: lookOut(marchPlanOf), nextArmy: nextArmyOf, stand: standOf, hold: holdOf, stands: standsOf, stageGuns, stageCut, stageRecon, stageAgent, stageCaught, agentWhy, move: playerOrder(sayWhyInside(goOut(move), 'note', (r) => !r.moved.length, garrisonOrPlace), 'march'), previewAttack: lookOut(preview), attack: playerOrder(goOut(attack)), takeOutlook: lookOut(takeOutlook), take: playerOrder(goOut(take), 'march'), stormLook, storm: playerOrder(storm), gateAsk, gateOrder, gateLeft: gateLeftOf, approach: approachHand, garrisonWhy, sallyLook, sally: playerOrder(sally), endMonth: endMonthWithLessons, lead: lookOut(leadOf),
  // (Rules 84.3.3) FIRST COMMAND's notes, the Guide's list, the notebook, and the card lesson 1 lies on.
  lessonNow, lessonDeed: lessonDeedOf, lessonAct, notebook: lessonNotebook, guide: lessonGuide, openingCard,
  // The played battles (battle-bridge.ts): the field's own sims on the shared clock, each settled through the player's
  // own order, his attack or his raid, with what the field reports in place of the dice. Taken as his own deeds, as the
  // same orders given from the map are.
  ...battleTable,
  // (release 2) A battle of your own (custom-bridge.ts): two sides, a treasury each, fought on a war of their own.
  // (Luck like real battles there too: on, unless the war he has open was given the switch and he has turned it off.)
  ...customCalls({ airStartOn: battleTable.airStartOn, luck: () => !g || g.flags['r2:realluckrule'] !== 1 || realLuckOn(g), rules: () => customRules(g) }),
  // (release 2 and the 1.5.1 patch: the general's battle of a garrison in hand is looked at, and settled, with it out of its town)
  battleLook: lookOut(battleTable.battleLook), battleSettleLand: goOut(battleTable.battleSettleLand),
};
// D1 (ruling 241), the stager's one pass-through: TC.subScene(from?, view?) gives { mark, pick, recording } for the month's
// submarine scene (Rules/sub-scene.ts subSceneOf): `recording` is the staged recording's JSON text for SeaFeed, or null.
// It reads the game (and its record g.subLook) and writes nothing. `from` is the headline mark to count from (the last
// call's `mark`); `view` the viewer's card setting: 'all' (the default), 'mine' (his losses only) or 'never'.
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).subScene = (from?: number, view?: 'all' | 'mine' | 'never') => subSceneOf(game(), NAVY.convoys, from, view);
// D1 (ruling 241), the viewing setting `subScene`: TC.subSceneOn(on) turns the rules' record of each month at sea on or off
// (navy.ts subScene; g.subLook, this month and last, read by no rule). On, the stager above reads the record; off, nothing
// is written and every save is as before, and the stager stands in from its data rows. The setting is the viewer's and
// lives outside the save: the screen sets it at start and again after every load.
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).subSceneOn = (on: boolean) => { subScene.on = !!on; return { on: subScene.on }; };
Object.assign((globalThis as Record<string, unknown>).TC as object, bargainCalls(game, view)); // (release 2: a neutral's bargains and volunteer legions on the map, Rules/bargains-look.ts)
Object.assign((globalThis as Record<string, unknown>).TC as object, scrambleCalls(game, battleTable.airStartOn)); // (release 2: the scramble offer's stand-in, Rules/scramble-demo.ts)
// (Release 2, the whole world; ruling B8 of 25 November 2026) TC.offers(), TC.offerTake(ids | 'all'), TC.offerDecline(ids | 'all'):
// a dated formation that would take corps of the player's off the map is offered to him, never taken (Rules/offers-look.ts).
Object.assign((globalThis as Record<string, unknown>).TC as object, offerCalls(game, view));
// (Release 2, the marked army; Brian 24 November 2026 18:01Z) TC.marked(on) at any time: the corps that takes a town of
// the player's wears a red tag until he beats it (marked.ts). The options page uses act('marked:on') and act('marked:off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).marked = (on: boolean) => { const s = game(); setMarked(s, !!on); return { on: markedOn(s) }; };

// (Release 2) Earned nicknames and supply columns, each its own switch: TC.nicknames(on) at any time (a name is only a
// name), TC.columns(on) only in a campaign's opening month ('set' false otherwise). The options page uses act('nicknames:on'
// and so on) instead, which answers with the view.
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).nicknames = (on: boolean) => { const s = game(); setNicknames(s, !!on); return { on: nicknamesOn(s) }; };
// (Release 2, airnames.ts) Better air unit names: TC.airNames(on) at any time (new groups only); the options page uses act('airnames:on' / ':off').
// Not on the ship list (R2_SHIP) yet: the air thread adds it after the Mac pass.
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).airNames = (on: boolean) => { const s = game(); setAirNames(s, !!on); return { on: airNamesOn(s) }; };
// (Release 2, fleetattack.ts) Fleets sent straight at the enemy: TC.fleetAttack(on) at any time; the options page uses act('fleetattackrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).fleetAttack = (on: boolean) => { const s = game(); setFleetAttack(s, !!on); return { on: fleetAttackOn(s) }; };
// (Release 2, rearguard.ts) Rearguards: TC.rearguard(on) at any time; the options page uses act('rearguardrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).rearguard = (on: boolean) => { const s = game(); setRearguard(s, !!on); return { on: rearguardOn(s) }; };
// (Release 2: shadow.ts, voyage.ts, rearguard.ts) TC.shadow(on), TC.voyageLog(on), TC.rearBridges(on) at any time; the
// options page uses act('shadowrule:on' / 'voyagelogrule:on' / 'rearbridgesrule:on', or ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).shadow = (on: boolean) => { const s = game(); setShadow(s, !!on); return { on: shadowOn(s) }; };
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).voyageLog = (on: boolean) => { const s = game(); setVoyageLog(s, !!on); return { on: voyageOn(s) }; };
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).rearBridges = (on: boolean) => { const s = game(); setRearBridges(s, !!on); return { on: rearBridgesOn(s) }; };
// (Release 2, the sea field's sailor rules: battle/sea/ticket.ts) TC.sailors(on) at any time; the options page uses
// act('sailorsrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).sailors = (on: boolean) => { const s = game(); setSailors(s, !!on); return { on: sailorsOn(s) }; };
// (Release 2, the sea field's own water: battle/sea/ticket.ts) TC.ownWater(on) at any time; the options page uses
// act('ownwaterrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).ownWater = (on: boolean) => { const s = game(); setOwnWater(s, !!on); return { on: ownWaterOn(s) }; };
// (Release 2: mines.ts, heavyseas.ts, shadow.ts) TC.seaMines(on), TC.heavySeas(on), TC.shadowRelay(on) at any time; the
// options page uses act('seaminesrule:on' / 'heavyseasrule:on' / 'shadowrelayrule:on', or ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).seaMines = (on: boolean) => { const s = game(); setSeaMines(s, !!on); return { on: seaMinesOn(s) }; };
// (Release 2, atom.ts) The atomic project: TC.atomBomb(on) at any time; the options page uses act('atomrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).atomBomb = (on: boolean) => { const s = game(); setAtom(s, !!on); return { on: atomOn(s) }; };
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).heavySeas = (on: boolean) => { const s = game(); setHeavySeas(s, !!on); return { on: heavySeasOn(s) }; };
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).shadowRelay = (on: boolean) => { const s = game(); setShadowRelay(s, !!on); return { on: shadowRelayOn(s) }; };
// (Release 2, navy.ts) One battle sought a month: TC.seekOnce(on) at any time; the options page uses act('seekoncerule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).seekOnce = (on: boolean) => { const s = game(); setSeekOnce(s, !!on); return { on: seekOnceOn(s) }; };
// (Release 2, navy.ts) A moved fleet's beat in reach: TC.beatReach(on) at any time; the options page uses act('beatreachrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).beatReach = (on: boolean) => { const s = game(); setBeatReach(s, !!on); return { on: beatReachOn(s) }; };
// (Release 2, carriers.ts) TC.wingByDate(on) at any time; the options page uses act('wingbydaterule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).wingByDate = (on: boolean) => { const s = game(); setWingByDate(s, !!on); return { on: wingByDateOn(s) }; };
// (Release 2, harbourstrike.ts) TC.carrierStrike(on) at any time; the options page uses act('carrierstrikerule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).carrierStrike = (on: boolean) => { const s = game(); setCarrierStrike(s, !!on); return { on: carrierStrikeOn(s) }; };
// (Release 2, fleetwhy.ts) The admirals' reasons: TC.fleetWhy(on) at any time; the options page uses act('fleetwhyrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).fleetWhy = (on: boolean) => { const s = game(); setFleetWhy(s, !!on); return { on: fleetWhyOn(s) }; };
// (Release 2, teams.ts) Machine-gun and mortar brigades: TC.supportTeams(on) at any time; the options page uses act('teamsrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).supportTeams = (on: boolean) => { const s = game(); setTeams(s, !!on); return { on: teamsOn(s) }; };
// (Release 2, teamfire.ts) Every infantry force's own teams on the battle card: TC.teamFire(on). The 3D game tells it as its
// Battle rules card stands (the rows `teams`, `facing` and `stand` all on) when a war opens, when one is read in and when a row is
// clicked (FCampaignSession::SyncBattleRules), so the card prices the teams exactly when the field brings them. Its own key,
// never the brigades' above. Silent: no note and no picture; off deletes the key, so a war played with either row off is
// saved as it always was.
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).teamFire = (on: boolean) => { const s = game(); setTeamFire(s, !!on); return { on: teamFireOn(s) }; };
// (Release 2, arrivalwaits.ts) Arrivals wait while their corps are at the front: TC.fromWait(on) in any month of a grand
// campaign (set: false outside one); the options page uses act('fromwaitrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).fromWait = (on: boolean) => { const s = game(); const set = setFromWait(s, !!on); return { set, on: fromWaitOn(s) }; };
// (Release 2, taskforce.ts) Task forces: TC.taskForce(on) at any time; the options page uses act('taskforcerule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).taskForce = (on: boolean) => { const s = game(); setTaskForce(s, !!on); return { on: taskForceOn(s) }; };
// (Release 2, breakup.ts) Breaking corps up: TC.breakUp(on) at any time; the options page uses act('breakuprule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).breakUp = (on: boolean) => { const s = game(); setBreakUp(s, !!on); return { on: breakUpOn(s) }; };
// (Release 2, buildings.ts) Conquered towns settle: TC.settledTowns(on) at any time; the options page uses act('settledtownsrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).settledTowns = (on: boolean) => { const s = game(); setSettledTowns(s, !!on); return { on: settledTownsOn(s) }; };
// (Release 2, townqueue.ts) A queue for a town: TC.townQueue(on) at any time; the options page uses act('townqueuerule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).townQueue = (on: boolean) => { const s = game(); setTownQueue(s, !!on); return { on: townQueueOn(s) }; };
// (Release 2, citydefences.ts) City defences: TC.cityDefences(on) at any time; the options page uses act('citydefencesrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).cityDefences = (on: boolean) => { const s = game(); setCityDefences(s, !!on); return { on: cityDefencesOn(s) }; };
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).columns = (on: boolean) => { const s = game(); const set = setColumns(s, !!on); return { set, on: columnsAreOn(s) }; };
// (Release 2, logistics.ts) The three supply orders: TC.logistics('lorryShift' | 'wagons' | 'dumps', on), in a campaign's opening month only.
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).logistics = (which: LogisticsSwitch, on: boolean) => { const s = game(); const set = setLogistics(s, which, !!on); return { set, on: logisticsSet(s, which) }; };
// (Release 2, the home front board.) TC.homeFront() answers the board alone, or null where there is none; the room is page('home').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).homeFront = () => homeBoard(game());
// (Release 2, the BUILD board) TC.buildBoard(region): one of the player's towns, what stands and what can go up with what each earns; -1 is the capital.
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).buildBoard = (region: number) => buildBoard(game(), typeof region === 'number' ? region : -1);
// (Release 2, airpages.ts) The bomber crews' page: TC.crewRoll(on) at any time; the options page uses act('crewrollrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).crewRoll = (on: boolean) => { const s = game(); setCrewRoll(s, !!on); return { on: crewRollOn(s) }; };
// (Release 2) The war diary, the 'held the line' medal and supply dumps that burn: TC.<name>(on) at any time; the options page uses act('<id>rule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).warDiary = (on: boolean) => { const s = game(); setDiary(s, !!on); return { on: diaryOn(s) }; };
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).heldLine = (on: boolean) => { const s = game(); setHeld(s, !!on); return { on: heldOn(s) }; };
// (Release 2, armistice.ts) The Armistice Army: TC.armisticeArmy(on) at any time; the options page uses act('armisticearmyrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).armisticeArmy = (on: boolean) => { const s = game(); setArmisticeArmy(s, !!on); return { on: armisticeArmyOn(s) }; };
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).dumpFires = (on: boolean) => { const s = game(); setDumpFires(s, !!on); return { on: dumpFiresOn(s) }; };
// (Release 2, batch 3) Worn out in the line: TC.wornOut(on) at any time; the options page uses act('wornoutrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).wornOut = (on: boolean) => { const s = game(); setWorn(s, !!on); return { on: wornOn(s) }; };
// (Release 2, batch 3) Field hospitals: TC.fieldHospitals(on) at any time; the options page uses act('hospitalsrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).fieldHospitals = (on: boolean) => { const s = game(); setHosp(s, !!on); return { on: hospOn(s) }; };
// (Release 2, batch 3) Radio intercepts: TC.intercepts(on) at any time; the options page uses act('interceptsrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).intercepts = (on: boolean) => { const s = game(); setIntercepts(s, !!on); return { on: interceptsOn(s) }; };
// (Release 2, pressed.ts) Captured tanks pressed into service: TC.pressedTanks(on) at any time; the options page uses
// act('pressedtanksrule:on' / ':off').
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).pressedTanks = (on: boolean) => { const s = game(); setPressed(s, !!on); return { on: pressedOn(s) }; };
// ---- (Release 2 assembly) The ship list's campaign switches (Brian, 25 November 2026 01:10Z: "turn them on automatically") ----
// The 3D's release 2 ship list (Source/TheaterCommand/Release2Ship.h) names the grand campaign's release 2 rule switches
// that ship ON, by the ids OPTIONS presses them with (act('<id>:on')). A grand war takes each one once: as it opens, the
// first time an older war (1.5, 1.5.1) is played in release 2, or the first time a war is played in a build whose list
// has newly gained it. Each is then marked in the war (g.flags['r2:<id>']), so that a switch he turns off afterwards
// stays off, through every save and load. A switch that can be set only in a war's opening month
// (the supply columns and their three orders; true reach, which takes only as a September 1939 war opens) is left as it is in an older war. Fleets sent straight at the enemy and
// breaking corps up are not here: they are already on unless he turned them off. The secret war is not here either: a
// new war reads it from its own setting, and an older war cannot take it. A parent switch comes before the one that
// needs it (rearguards before the bridges blown behind them, shadowing before the relay, the columns before their orders).
// TC.r2Ship(ids) answers the war's picture when it switched anything (the 3D takes it in place of start's or load's), else null.
const R2_SHIP: Record<string, (s: Game) => boolean> = {
  nicknames: (s) => { setNicknames(s, true); return nicknamesOn(s); },
  marked: (s) => { setMarked(s, true); return markedOn(s); },
  taskforcerule: (s) => { setTaskForce(s, true); return taskForceOn(s); },
  rearguardrule: (s) => { setRearguard(s, true); return rearguardOn(s); },
  rearbridgesrule: (s) => { setRearBridges(s, true); return rearBridgesOn(s); },
  shadowrule: (s) => { setShadow(s, true); return shadowOn(s); },
  voyagelogrule: (s) => { setVoyageLog(s, true); return voyageOn(s); },
  seaminesrule: (s) => { setSeaMines(s, true); return seaMinesOn(s); },
  heavyseasrule: (s) => { setHeavySeas(s, true); return heavySeasOn(s); },
  shadowrelayrule: (s) => { setShadowRelay(s, true); return shadowRelayOn(s); },
  seekoncerule: (s) => { setSeekOnce(s, true); return seekOnceOn(s); },
  beatreachrule: (s) => { setBeatReach(s, true); return beatReachOn(s); },
  fleetwhyrule: (s) => { setFleetWhy(s, true); return fleetWhyOn(s); },
  teamsrule: (s) => { setTeams(s, true); return teamsOn(s); },
  settledtownsrule: (s) => { setSettledTowns(s, true); return settledTownsOn(s); },
  // (Release 2, battle/sea/ticket.ts ownWaterOn: the owner's ask of 25 November 2026, friendly ships no longer pass
  // right in front of torpedoes. Fleet actions fought live only, switched in any month, so an older war takes it too;
  // the 3D's list has its row (ownwater).)
  ownwaterrule: (s) => { setOwnWater(s, true); return ownWaterOn(s); },
  // (Release 2, buildings.ts; Brian 9 December 2026: three ideas for a town's buildings, switched in any month, so an older war takes them too.)
  secondyardrule: (s) => { setYards(s, true); return yardsOn(s); },
  towntitlesrule: (s) => { setTitles(s, true); return titlesOn(s); },
  bombedbuildingsrule: (s) => { setBombed(s, true); return bombedOn(s); },
  // (Release 2, buildings.ts; Brian 9 December 2026, "yes to add": towns that grow, town governors, air-raid shelters.)
  townsgrowrule: (s) => { setTownsGrow(s, true); return townsGrowOn(s); },
  // (Release 2, railtowns.ts; Brian 10 December 2026, "yes to all": rail towns, evacuate the works, builders or soldiers.)
  railtownsrule: (s) => { setRailTowns(s, true); return railTownsOn(s); },
  evacworksrule: (s) => { setEvacWorks(s, true); return evacWorksOn(s); },
  builderssoldiersrule: (s) => { setBuildersSoldiers(s, true); return buildersSoldiersOn(s); },
  governorsrule: (s) => { setGovernors(s, true); return governorsOn(s); },
  sheltersrule: (s) => { setShelters(s, true); return sheltersOn(s); },
  // (Release 2, townqueue.ts: a queue for a town, switched in any month, so an older war takes it too.)
  townqueuerule: (s) => { setTownQueue(s, true); return townQueueOn(s); },
  citydefencesrule: (s) => { setCityDefences(s, true); return cityDefencesOn(s); },
  columns: (s) => setColumns(s, true),
  'logistics:lorryShift': (s) => setLogistics(s, 'lorryShift', true),
  'logistics:wagons': (s) => setLogistics(s, 'wagons', true),
  'logistics:dumps': (s) => setLogistics(s, 'dumps', true),
  // (Release 2, atom.ts: the atomic project, switched in any month, so an older war takes it too.)
  atomrule: (s) => setAtom(s, true) && atomOn(s),
  // (Release 2, pressed.ts: captured tanks pressed into service, switched in any month, so an older war takes it too.)
  pressedtanksrule: (s) => setPressed(s, true) && pressedOn(s),
  // (Release 2, airpages.ts: the bomber crews' page, switched in any month; it shows records and moves nothing.)
  crewrollrule: (s) => setCrewRoll(s, true) && crewRollOn(s),
  diaryrule: (s) => setDiary(s, true) && diaryOn(s),
  heldlinerule: (s) => setHeld(s, true) && heldOn(s),
  // (Release 2, armistice.ts: the Armistice Army, switched in any month; it acts on the day France signs, so a war
  // where France has fallen is left as it is.)
  armisticearmyrule: (s) => setArmisticeArmy(s, true) && armisticeArmyOn(s),
  dumpfiresrule: (s) => setDumpFires(s, true) && dumpFiresOn(s),
  // (Release 2, game.ts trueReach: true reach on the old chart, taken only as a September 1939 war opens
  // (trueReachSettable), so an older war and a later start are left as they are. The design director's 480-war fairness
  // gate passed 15:53Z 27 Nov 2026: it ships ON, with its Options row (act('truereachrule:on' / ':off'), turn 1 only).)
  truereachrule: (s) => setTrueReach(s, true) && trueReach(s),
  // (Release 2, batch 3: worn out in the line, switched in any month; OFF on the Play list until the DD's gate passes.)
  wornoutrule: (s) => setWorn(s, true) && wornOn(s),
  // (Release 2, batch 3: field hospitals, switched in any month; OFF on the Play list until the DD's gate passes.)
  hospitalsrule: (s) => setHosp(s, true) && hospOn(s),
  // (Release 2, batch 3: radio intercepts, words only, switched in any month; ON after the Mac check.)
  interceptsrule: (s) => setIntercepts(s, true) && interceptsOn(s),
  // (Release 2, support.ts; the land playtest's ODDS-4: anti-tank guns by research, switched in any month, so an older war takes it too.)
  gunsbyresearchrule: (s) => setGunsByResearch(s, true),
  // (Release 2, realluck.ts; the land playtest's ODDS-6 to ODDS-8, Brian 22 December 2026: luck like real battles, switched in any month, so an older war takes it too.)
  realluckrule: (s) => setRealLuck(s, true),
  // (Release 2, tankcard.ts; the land playtest's ODDS-5 and ODDS-2: tanks hold against tanks, and the odds count how good
  // each side's tanks are; each switched in any month, so an older war takes them too.)
  tankstandrule: (s) => setTankStand(s, true),
  tankworthrule: (s) => setTankWorth(s, true),
  // (Release 2, spycraft.ts: Brian's yes of 9 December 2026 17:59Z to three spy ideas, each switched in any month of a
  // grand campaign: the night drop, cover stories, radio hunters.)
  spydroprule: (s) => setDropRule(s, true),
  spycoverrule: (s) => setCoverRule(s, true),
  spyradiorule: (s) => setRadioRule(s, true),
  // (Release 2, spyops.ts: Brian's yes of 9 December 2026 20:49Z (confirmed 23:02Z) to three more spy ideas, each switched
  // in any month of a grand campaign: dummy armies, arming the resistance, prisoner swaps.)
  // (Release 2, spyreport.ts: Brian's question of 9 December 2026 23:04Z and his pick of 10 December 13:00Z, "Ghosts on
  // map and in odds": reports can be false, switched in any month of a grand campaign.)
  liesrule: (s) => setLiesRule(s, true),
  // (Release 2, spychecks.ts: Brian's "go" of 22 December 2026 02:54Z to three ways to check a spy report, each switched in
  // any month of a grand campaign: prisoners talk, night patrols, neutral newspapers.)
  prisonersrule: (s) => setPrisonersRule(s, true),
  patrolsrule: (s) => setPatrolsRule(s, true),
  papersrule: (s) => setPapersRule(s, true),
  // (Release 2, radiosilence.ts and escapelines.ts: Brian's "keep going" of 23 December 2026 03:45Z to two spy ideas, each
  // switched in any month of a grand campaign.)
  silencerule: (s) => setSilenceRule(s, true),
  escaperule: (s) => setEscapeRule(s, true),
  // (Release 2, staffcards.ts: Brian's "do all 3" of 15 December 2026 13:54Z, the computer opponent plans like a general.
  // 'The staff prepares': computer staffs give four of the unit cards' orders for their own countries, switched in any month.)
  preparesrule: (s) => setStaffCards(s, true),
  // (Release 2, spystaff.ts: the same ask, piece 2. 'His spies serve his general': a staff's main effort against the
  // player gets a saboteur or rifles for the partisans behind its sector and the service's watchers on it; switched in any month.)
  spystaffrule: (s) => setStaffSpies(s, true),
  // (Release 2, staffdummy.ts: the same ask, piece 3. 'The enemy's dummy armies': a staff at war with the player sets out
  // dummy armies of its own by his rule and price, a feint far from its blow or a shield on a weak place; switched in any month.)
  enemydummyrule: (s) => setStaffDummy(s, true),
  // (Release 2, staffchecks.ts: the same ask, piece 4. 'The enemy checks your dummy armies': a staff's attack counts the
  // player's dummy army, and it probes, patrols, watches or photographs it before it believes it; switched in any month.)
  dummycheckrule: (s) => setStaffChecks(s, true),
  retoolsrule: (s) => setStaffRetools(s, true),
  stafffogrule: (s) => setStaffFog(s, true),
  raidfogrule: (s) => switchRaidFog(s, true),
  openingsrule: (s) => setOpenings(s, true),
  // (Release 2, captured.ts: captured orders; switched in any month. An older war gets its first plans to read once
  // each staff has given a month's orders with the rule on.)
  capturedrule: (s) => setCaptured(s, true),
  // (Release 2, foreseen.ts: he has read your book; switched in any month. Battles before the switch are not counted.)
  foreseenrule: (s) => setForeseen(s, true),
  dummyrule: (s) => setDummyRule(s, true),
  armsrule: (s) => setArmsRule(s, true),
  swaprule: (s) => setSwapRule(s, true),
  // (Release 2, roused.ts: America's patience, Brian's choice of 15 December 2026; switched in any month, so an older
  // war takes it too, beginning with the patience its present map would have used up: roused.json 'late'.)
  rousedrule: (s) => setRoused(s, true),
  // (Release 2, parley.ts: Peace by asking, 15 December 2026. Its ship list row ships ON since Brian chose it on 22
  // December. The rule itself is off until this or the options row turns it on.)
  parleyrule: (s) => setParley(s, true),
  // (Release 2, pacific.ts: Pacific landings by a country's own ships, 16 December 2026. Its ship list row ships ON
  // since Brian chose it on 22 December. The rule itself is off until this or the options row turns it on.)
  shorefreerule: (s) => setShoreFree(s, true),
  // (Release 2, berths.ts: Ships in harbour, 22 December 2026. Built switched off: its ship list row ships OFF until
  // Brian has chosen, so this is reached only when that row is turned on or a run asks by name.)
  berthsrule: (s) => setBerths(s, true),
  // (Release 2, takenheld.ts: Taken ground must be held, 22 December 2026. Its ship list row ships ON since Brian chose it that
  // day. The rule itself is off until this or the options row turns it on.)
  takenheldrule: (s) => setTaken(s, true),
  // (Release 2, wider.ts: A wider call-up, 22 December 2026. Built switched off: its ship list row ships OFF until it
  // has been seen on the Mac, so this is reached only when that row is turned on or a run asks by name.)
  widerrule: (s) => setWider(s, true),
  // (Release 2, exile.ts: Fight on from the colonies, 22 December 2026. Built switched off: its ship list row ships OFF
  // until Brian has chosen, so this is reached only when that row is turned on or a run asks by name.)
  exilerule: (s) => setExile(s, true),
  // (Release 2, roads.ts: Japan's war plans, 16 December 2026. Built switched off: its ship list row ships OFF until
  // Brian has chosen, so this is reached only when that row is turned on or a run asks by name.)
  roadsrule: (s) => setRoads(s, true),
  // (Release 2, bargains.ts: a neutral's war sales, Brian's yes of 22 November 2026; switched in any month, so an older
  // war takes it too, from the month it is switched. Brian, 8 December 2026, as Sweden: "couldnt build any units": the
  // ore Sweden sells to the countries at war pays for its army, as it did.)
  bargainsrule: (s) => setBargains(s, true),
  // (Release 2: Brian's "do all 3" of 8 December 2026 23:03Z, each switched in any month: split the sale, the border
  // watch, surplus arms.)
  splitsalerule: (s) => setSplitSale(s, true),
  borderwatchrule: (s) => setWatch(s, true),
  surplusrule: (s) => setSurplus(s, true),
  // (Release 2: Brian's "go" of 22 December 2026 02:54Z, each switched in any month: the weather over the war, his own ask
  // of 16 November, which the stations need; weather stations; squeezing the occupied land.)
  weatherrule: (s) => skyLandRule(s, 'weatherrule', true)?.ok ?? false,
  wxstationsrule: (s) => skyLandRule(s, 'wxstationsrule', true)?.ok ?? false,
  squeezerule: (s) => skyLandRule(s, 'squeezerule', true)?.ok ?? false,
  // (Release 2: Brian's "keep going" of 23 December 2026 03:45Z to these two ideas, each switched in any month: attacking
  // under a storm, which needs the weather; bread trains.)
  stormwaitrule: (s) => stormBreadRule(s, 'stormwaitrule', true)?.ok ?? false,
  breadrule: (s) => stormBreadRule(s, 'breadrule', true)?.ok ?? false,
  // (Release 2: Brian's yes of 9 December 2026 17:59Z to all three unit card ideas, each switched in any month: veteran
  // cadres, rush orders, refill from the card.)
  vetcadresrule: (s) => setVetCadres(s, true),
  rushrule: (s) => setRush(s, true),
  refillrule: (s) => setRefill(s, true),
  // (Release 2: Brian's "yes to add" of 9 December 2026 20:49Z, the second three unit card ideas, each switched in any
  // month: retrain a corps, build your own corps, battle traits.)
  retrainrule: (s) => setRetrain(s, true),
  owncorpsrule: (s) => setOwnCorps(s, true),
  traitsrule: (s) => setTraits(s, true),
  // (Release 2: Brian's "yes to all" of 10 December 2026 13:26Z, the third three unit card ideas, each switched in any
  // month: old habits, hand-me-down guns, battle groups.)
  habitsrule: (s) => setOldHabits(s, true),
  handdownrule: (s) => setHandDown(s, true),
  groupsrule: (s) => setBattleGroups(s, true),
  // (Release 2, arrivalwaits.ts: arrivals wait while their corps are at the front, switched in any month, so an older
  // war takes it too. On the list for the 3D's ship list to name; the rule ships off until the design director's gate.)
  fromwaitrule: (s) => setFromWait(s, true) && fromWaitOn(s),
};
function r2Ship(ids: string[]) {
  const s = game();
  if (s.flags.open !== 1) return null;
  let took = 0;
  for (const id of Array.isArray(ids) ? ids : []) {
    const turnOn = R2_SHIP[id];
    const mark = 'r2:' + id;
    if (!turnOn || s.flags[mark] === 1) continue;
    try { if (turnOn(s)) took++; } catch { /* a switch this war cannot take now is left as it is */ }
    s.flags[mark] = 1;
  }
  return took > 0 ? view() : null;
}
((globalThis as Record<string, unknown>).TC as Record<string, unknown>).r2Ship = r2Ship;

// The supply window (release 2; the map-speed lane's finding of 24 November 2026: a picture could refresh the supply
// picture, so when one was drawn decided when supply was refreshed, and two tables playing the same orders could part).
// Every call into the rules from the table now ends with supply made fresh, the looks as well as the orders. With the
// rules' own step ends (turn.ts stepAI, beginHuman, endHuman; marches.ts advanceMarches) and view() above, supply is
// clean whenever the rules hand control back: the moment it is refreshed is fixed by the rules and the player's
// orders alone. A call that finds it clean pays two tests of a flag.
// KEEP THIS BLOCK LAST IN THE FILE: it wraps the calls TC holds as it runs, so a call added below it is not wrapped
// (tests/supply-window-r2 'every call on the table is wrapped' fails if one is).
{
  const table = (globalThis as Record<string, unknown>).TC as Record<string, unknown>;
  for (const name of Object.keys(table)) {
    const fn = table[name];
    if (typeof fn !== 'function') continue;
    // (game.ts keepSupply: fresh as the call opens and as it hands back, and after a call that fails as well.)
    table[name] = keepSupply(fn as (...x: unknown[]) => unknown, () => g);
  }
}
