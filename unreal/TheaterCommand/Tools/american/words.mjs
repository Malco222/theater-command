// The one word table: British spelling to American, what keeps its British spelling and why, and the places a machine
// cannot judge by itself. Read by speller.mjs (the words), sources.mjs (the places) and through them by the bundles'
// build, by `american.mjs apply` and by `american.mjs check`. Add a word here and nowhere else.

/**
 * Whole words. Each row is a stem in British and in American spelling and the endings it takes ('' is the bare stem);
 * where the endings differ too, the row gives the pairs. Capitals are followed: harbour, Harbour, HARBOUR.
 * No plain -our or -ise rule is used: "four", "hour", "tour", "rise", "promise" and "exercise" are spelt alike.
 */
export const SPELL_STEMS = [
  // -our
  ['harbour', 'harbor', ['', 's', 'ed', 'ing', 'side', 'less', 'master', 'masters']],
  ['armour', 'armor', ['', 's', 'ed', 'er', 'ers', 'less', 'y', 'ies']],
  ['unarmour', 'unarmor', ['ed']],
  ['colour', 'color', ['', 's', 'ed', 'ing', 'ful', 'less', 'fully']],
  ['recolour', 'recolor', ['', 's', 'ed', 'ing']],
  ['discolour', 'discolor', ['', 'ed']],
  ['honour', 'honor', ['', 's', 'ed', 'ing', 'able', 'ably']],
  ['dishonour', 'dishonor', ['', 'ed', 'able']],
  ['neighbour', 'neighbor', ['', 's', 'ing', 'ly', 'hood', 'hoods']],
  ['favour', 'favor', ['', 's', 'ed', 'ing', 'able', 'ably', 'ite', 'ites']],
  ['favouritism', 'favoritism', ['']],
  ['labour', 'labor', ['', 's', 'ed', 'er', 'ers', 'ing']],
  ['valour', 'valor', ['']],
  ['vapour', 'vapor', ['', 's']],
  ['rumour', 'rumor', ['', 's', 'ed']],
  ['endeavour', 'endeavor', ['', 's', 'ed', 'ing']],
  ['parlour', 'parlor', ['', 's']],
  ['behaviour', 'behavior', ['', 's']],
  ['humour', 'humor', ['', 's']],
  ['vigour', 'vigor', ['']],
  ['rigour', 'rigor', ['', 's']],
  ['splendour', 'splendor', ['', 's']],
  ['clamour', 'clamor', ['', 's', 'ed', 'ing']],
  ['odour', 'odor', ['', 's']],
  ['tumour', 'tumor', ['', 's']],
  ['saviour', 'savior', ['', 's']],
  ['mould', 'mold', ['', 's', 'ed', 'ing', 'y']],
  ['smoulder', 'smolder', ['', 's', 'ed', 'ing']],
  // -ence, and the c and s of the noun and the verb
  ['defence', 'defense', ['', 's', 'less']],
  ['offence', 'offense', ['', 's']],
  ['pretence', 'pretense', ['', 's']],
  ['licence', 'license', ['', 's', 'd']],
  ['practise', 'practice', ['', 's', 'd']],
  ['practising', 'practicing', ['']],
  // -re
  ['centre', 'center', ['', 's', 'd', 'line', 'lines', 'piece']],
  ['centring', 'centering', ['']],
  ['theatre', 'theater', ['', 's']],
  ['metre', 'meter', ['', 's']],
  ['kilometre', 'kilometer', ['', 's']],
  ['centimetre', 'centimeter', ['', 's']],
  ['millimetre', 'millimeter', ['', 's']],
  ['litre', 'liter', ['', 's']],
  ['calibre', 'caliber', ['', 's']],
  ['fibre', 'fiber', ['', 's']],
  ['sabre', 'saber', ['', 's']],
  ['sombre', 'somber', ['', 'ly']],
  ['spectre', 'specter', ['', 's']],
  ['meagre', 'meager', ['', 'ly']],
  ['ochre', 'ocher', ['', 's']],
  ['manoeuvre', 'maneuver', ['', 's', 'd', 'r']],
  ['manoeuvring', 'maneuvering', ['']],
  ['manoeuvrable', 'maneuverable', ['']],
  ['manoeuvrability', 'maneuverability', ['']],
  // -ise, -isation, -yse
  ['motorise', 'motorize', ['', 's', 'd']], ['motorising', 'motorizing', ['']], ['motorisation', 'motorization', ['']],
  ['mechanise', 'mechanize', ['', 's', 'd']], ['mechanising', 'mechanizing', ['']], ['mechanisation', 'mechanization', ['']],
  ['mobilise', 'mobilize', ['', 's', 'd']], ['mobilising', 'mobilizing', ['']], ['mobilisation', 'mobilization', ['', 's']],
  ['demobilise', 'demobilize', ['', 's', 'd']], ['demobilising', 'demobilizing', ['']], ['demobilisation', 'demobilization', ['']],
  ['organise', 'organize', ['', 's', 'd', 'r', 'rs']], ['organising', 'organizing', ['']], ['organisation', 'organization', ['', 's', 'al']],
  ['reorganise', 'reorganize', ['', 's', 'd']], ['reorganising', 'reorganizing', ['']], ['reorganisation', 'reorganization', ['', 's']],
  ['disorganise', 'disorganize', ['', 's', 'd']], ['disorganisation', 'disorganization', ['']],
  ['nationalise', 'nationalize', ['', 's', 'd']], ['nationalisation', 'nationalization', ['', 's']],
  ['industrialise', 'industrialize', ['', 's', 'd']], ['industrialisation', 'industrialization', ['']],
  ['recognise', 'recognize', ['', 's', 'd']], ['recognising', 'recognizing', ['']], ['unrecognised', 'unrecognized', ['']],
  ['realise', 'realize', ['', 's', 'd']], ['realising', 'realizing', ['']], ['realisation', 'realization', ['']],
  ['authorise', 'authorize', ['', 's', 'd']], ['authorising', 'authorizing', ['']], ['authorisation', 'authorization', ['', 's']],
  ['specialise', 'specialize', ['', 's', 'd']], ['specialising', 'specializing', ['']], ['specialisation', 'specialization', ['', 's']],
  ['apologise', 'apologize', ['', 's', 'd']], ['civilise', 'civilize', ['', 'd']], ['civilisation', 'civilization', ['', 's']],
  ['colonise', 'colonize', ['', 's', 'd']], ['colonisation', 'colonization', ['']],
  ['criticise', 'criticize', ['', 's', 'd']], ['emphasise', 'emphasize', ['', 's', 'd']],
  ['equalise', 'equalize', ['', 's', 'd']], ['finalise', 'finalize', ['', 's', 'd']],
  ['memorise', 'memorize', ['', 's', 'd']], ['minimise', 'minimize', ['', 's', 'd']], ['maximise', 'maximize', ['', 's', 'd']],
  ['modernise', 'modernize', ['', 's', 'd']], ['modernising', 'modernizing', ['']], ['modernisation', 'modernization', ['']],
  ['neutralise', 'neutralize', ['', 's', 'd']], ['neutralising', 'neutralizing', ['']], ['neutralisation', 'neutralization', ['']],
  ['normalise', 'normalize', ['', 's', 'd']], ['paralyse', 'paralyze', ['', 's', 'd']], ['paralysing', 'paralyzing', ['']],
  ['analyse', 'analyze', ['', 'd', 'r']], ['analysing', 'analyzing', ['']],
  ['prioritise', 'prioritize', ['', 's', 'd']], ['stabilise', 'stabilize', ['', 's', 'd', 'r', 'rs']], ['stabilising', 'stabilizing', ['']],
  ['standardise', 'standardize', ['', 's', 'd']], ['standardisation', 'standardization', ['']],
  ['summarise', 'summarize', ['', 's', 'd']], ['symbolise', 'symbolize', ['', 's', 'd']], ['sympathise', 'sympathize', ['', 's', 'd', 'r', 'rs']],
  ['terrorise', 'terrorize', ['', 's', 'd']], ['utilise', 'utilize', ['', 's', 'd']], ['vaporise', 'vaporize', ['', 's', 'd']],
  ['visualise', 'visualize', ['', 's', 'd']], ['capitalise', 'capitalize', ['', 's', 'd']], ['centralise', 'centralize', ['', 's', 'd']],
  ['demoralise', 'demoralize', ['', 's', 'd']], ['demoralising', 'demoralizing', ['']], ['immobilise', 'immobilize', ['', 's', 'd']],
  ['militarise', 'militarize', ['', 'd']], ['demilitarise', 'demilitarize', ['', 'd']], ['demilitarisation', 'demilitarization', ['']],
  ['optimise', 'optimize', ['', 's', 'd']], ['randomise', 'randomize', ['', 's', 'd']], ['localise', 'localize', ['', 'd']],
  ['pressurise', 'pressurize', ['', 'd']], ['subsidise', 'subsidize', ['', 's', 'd']], ['customise', 'customize', ['', 'd']],
  ['categorise', 'categorize', ['', 'd']], ['legalise', 'legalize', ['', 'd']], ['synchronise', 'synchronize', ['', 's', 'd']],
  ['jeopardise', 'jeopardize', ['', 's', 'd']], ['penalise', 'penalize', ['', 's', 'd']], ['revolutionise', 'revolutionize', ['', 's', 'd']],
  // one l and two
  ['travell', 'travel', ['ed', 'ing', 'er', 'ers']], ['cancell', 'cancel', ['ed', 'ing']], ['duell', 'duel', ['ed', 'ing', 'ist']],
  ['modell', 'model', ['ed', 'ing', 'er', 'ers']], ['signall', 'signal', ['ed', 'ing', 'er', 'ers']], ['levell', 'level', ['ed', 'ing']],
  ['labell', 'label', ['ed', 'ing']], ['fuell', 'fuel', ['ed', 'ing']], ['refuell', 'refuel', ['ed', 'ing']], ['marshall', 'marshal', ['ed', 'ing']],
  ['channell', 'channel', ['ed', 'ing']], ['tunnell', 'tunnel', ['ed', 'ing', 'er', 'ers']], ['shovell', 'shovel', ['ed', 'ing']],
  ['shrivell', 'shrivel', ['ed', 'ing']], ['quarrell', 'quarrel', ['ed', 'ing']], ['rivall', 'rival', ['ed', 'ing']], ['unrivall', 'unrival', ['ed']],
  ['equall', 'equal', ['ed', 'ing']], ['pedall', 'pedal', ['ed', 'ing']], ['totall', 'total', ['ed', 'ing']], ['diall', 'dial', ['ed', 'ing']],
  ['swivell', 'swivel', ['ed', 'ing']], ['panell', 'panel', ['ed', 'ing']], ['pummell', 'pummel', ['ed', 'ing']], ['unravell', 'unravel', ['ed', 'ing']],
  ['marvell', 'marvel', ['ed', 'ing', 'ous']], ['jewell', 'jewel', ['ed', 'er', 'ers']], ['councillor', 'councilor', ['', 's']], ['counsell', 'counsel', ['ed', 'ing', 'or', 'ors']],
  ['jewellery', 'jewelry', ['']], ['woollen', 'woolen', ['', 's']],
  ['skilful', 'skillful', ['', 'ly']], ['fulfil', 'fulfill', ['', 's', 'ment']], ['instal', 'install', ['', 's', 'ment', 'ments']], ['enrol', 'enroll', ['', 's', 'ment']],
  ['wilful', 'willful', ['', 'ly']], ['distil', 'distill', ['', 's']], ['instil', 'instill', ['', 's']],
  // one word at a time
  ['grey', 'gray', ['', 's', 'er', 'est', 'ing', 'ish', 'ed', 'ness']], ['greybeard', 'graybeard', ['', 's']],
  ['plough', 'plow', ['', 's', 'ed', 'ing', 'man', 'men', 'share', 'shares']],
  ['draught', 'draft', ['', 's', 'y']],
  ['storey', 'story', ['']], ['storeys', 'stories', ['']], ['storeyed', 'storied', ['']],
  ['tyre', 'tire', ['', 's']], ['kerb', 'curb', ['', 's', 'side', 'stone', 'stones']],
  ['programme', 'program', ['', 's']], ['cheque', 'check', ['', 's', 'book']], ['chequer', 'checker', ['', 's', 'ed', 'board', 'boards']],
  ['sceptic', 'skeptic', ['', 's', 'al', 'ally', 'ism']], ['judgement', 'judgment', ['', 's']],
  ['aluminium', 'aluminum', ['']], ['moustache', 'mustache', ['', 's', 'd']], ['pyjama', 'pajama', ['s']],
  ['gaol', 'jail', ['', 's', 'ed']], ['cosy', 'cozy', ['']], ['matt', 'matte', ['']],
  ['nought', 'zero', ['']], ['learnt', 'learned', ['']], ['spoilt', 'spoiled', ['']],
  ['artefact', 'artifact', ['', 's']], ['despatch', 'dispatch', ['', 'es', 'ed', 'ing']], ['enquir', 'inquir', ['e', 'es', 'ed', 'ies', 'y', 'ing']],
  // the words that differ, not only the letters
  ['lorry', 'truck', ['']], ['lorries', 'trucks', ['']], ['lorried', 'motorized', ['']], ['lorryload', 'truckload', ['', 's']],
  ['wireless', 'radio', ['']], ['wirelesses', 'radios', ['']],
  ['towards', 'toward', ['']], ['whilst', 'while', ['']], ['amongst', 'among', ['']],
  ['aeroplane', 'airplane', ['', 's']], ['aerodrome', 'airfield', ['', 's']],
  ['petrol', 'gasoline', ['']], ['wolfram', 'tungsten', ['']],
  ['airscrew', 'propeller', ['', 's']], ['tinned', 'canned', ['']],
];

/** More than one word at a time, before the single words: [what is written, what is said instead, why]. Capitals are followed by the first letter, or where all are capitals. */
export const SPELL_PHRASES = [
  ['an airscrew', 'a propeller', 'the article goes with the word'],
  ['wireless operator', 'radio operator', 'the man, on any crew'],
  ['petrol stations?', 'gas station', 'the everyday word'],
  ['high streets?', 'main street', 'the everyday word'],
  ['goods trains?', 'freight train', 'the everyday word'],
  ['anti-clockwise', 'counterclockwise', 'the everyday word'],
];

/**
 * How a British word looks, for the ones this table has never met: `check` says any small word of a text read by a
 * player that looks so and stands neither above nor here, so that it is put in one of the two.
 */
export const LOOKS_BRITISH = /^(?:[a-z]+our(?:s|ed|ing|able|ful|less|ite)?|[a-z]+(?:is|ys)(?:e|es|ed|er|ers|ing|ation|ations)|[a-z]+(?:[^aeiou]re|tres)|[a-z]+ll(?:ed|ing|er|ers)|[a-z]+ogues?|[a-z]+ence|[a-z]*grey[a-z]*|[a-z]*plough[a-z]*)$/;
export const ALIKE = `
yours battlecruiser battlecruisers killers
our four hour hours your tour tours toured touring pour pours poured pouring sour flour devour devours scour scours scoured scouring contour contours detour detours glamour
troubadour velour paramour
wise likewise otherwise clockwise lengthwise edgewise rise rises rising arise arises arising sunrise uprise uprising uprisings riser risers praise praises praised raise raises raised raising raiser
noise noises poise poised turquoise tortoise promise promises promised promising compromise compromises compromised premise premises demise
exercise exercises exercised exercising surprise surprises surprised surprising advise advised advises adviser advisers advising revise revised revising supervise supervised
precise concise cruise cruises cruiser cruisers cruising cruised disguise disguised enterprise enterprises expertise franchise improvise improvised comprise comprised devise devised
despise despised excise merchandise paradise treatise bruise bruised guise anise chise mortise televise bise vise raising miser misery wiser nowise
these those please phrase else house horse close
baptise disease dise chaise braise liaise
are there where here were more before fire store shore shares score core bore wore tore sore ignore explore restore adore share spare square square rare care bare stare dare scare fare hare ware aware
hire wire wires empire empires entire tire tires desire acquire require spire inspire umpire mire dire sire shire retire figure
sure pure cure measure treasure pressure secure capture future nature picture feature mixture obscure lure endure failure figure procure insure
acre acres genre massacre massacres ogre timbre cadre cadres lucre mediocre
called calling caller filled filling fill filler killed killing killer pulled pulling rolled rolling roller rollers shelled shelling drilled drilling controlled controlling controller controllers
patrolled patrolling polled polling stalled stalling installed installing walled skilled unskilled thrilled thrilling billed billing spilled spilling spelled spelling smelled smelling swelled swelling
dwelling dwellings yelled yelling told telling teller selling seller sellers willing unwilling willed chilled chilling falling fallen compelled compelling expelled expelling propelled propelling propeller
propellers repelled repelling rebelled rebelling excelled excelling enrolled enrolling fulfilled fulfilling milled miller milling miller millers grilled tilled tilling smaller taller fuller duller
holler collar dollar dollars recalled recalling balled bulled culled galled gulled hauled lulled mulled nulled stilled stiller trawler tolled tolling trolled undrilled uncontrolled distilled distilling
pillar tiller stroller scroller scrolled scrolling chiller cellars ruffled galling enthralled appalled appalling befalling forestalled overfilled refilled refilling
dialogue dialogues catalogue catalogues monologue prologue epilogue rogue rogues vogue synagogue
fence fences hence thence whence pence silence sentence sentences presence absence evidence difference differences influence intelligence confidence independence conference conferences science sciences
experience patience violence existence reference preference consequence sequence audience essence obedience residence resilience persistence insistence competence negligence diligence prudence occurrence
correspondence interference excellence convenience incidence eminence licence commence recommence convergence coincidence deterrence emergence influence providence subsistence
`;

/**
 * Accepted in America too, or worth a second look before they go in the table: `check` leaves these alone.
 */
export const FINE = ['burnt', 'afterwards', 'backwards', 'forwards', 'upwards', 'downwards', 'railway'];

/** The countries whose own units spell Armoured, Motorised and Defence the British way, by the game's codes. */
export const BRITISH_SPELLERS = ['UK', 'CAN', 'AUS', 'NZL', 'NZ', 'SAF', 'IND', 'IRL'];

/** In a text the game files under one of those countries, the name of a unit: left as it is written. */
export const THEIR_UNITS = [
  String.raw`(?:\d+(?:st|nd|rd|th)|Guards|Royal|British|Canadian|Polish|Australian|Indian|(?:South|New) [A-Z][a-z]+|[IVXL]+) (?:Armoured|Motorised)`,
  String.raw`(?:Armoured|Motorised) (?:Division|Brigade|Corps|Regiment|Group|Battalion)s?`,
  String.raw`Defence (?:Force|Corps|Regiment|Battalion|Brigade)s?`,
];

/**
 * What keeps its British spelling wherever it stands, each with the reason. The first is an expression (whole words are
 * looked for, capitals count), the second the reason. An optional third limits it to files whose path holds that word.
 */
export const KEEP_BRITISH = [
  [String.raw`(?:Sudan|Union|Ceylon|Malta|Somaliland|Burma|Hong Kong|Fiji|Citizens?|Transjordan) Defence Force`, 'the force\'s own name: British and South African'],
  [String.raw`Volunteer Defence Corps`, 'the corps\' own name: Australian'],
  [String.raw`Royal Armoured Corps`, 'the corps\' own name: British'],
  [String.raw`Royal Observer Corps|Women's Voluntary Service|Civil Defence Service`, 'British services by name'],
  [String.raw`Guards Armoured(?: Division)?`, 'a British division\'s name'],
  [String.raw`(?:British|Polish|Canadian|South African|New Zealand|Australian|Indian) (?:\d+(?:st|nd|rd|th),? (?:and )?)+Armoured(?: Divisions?| Brigades?)?`, 'a British or Commonwealth unit\'s name, said with its country'],
  [String.raw`\d+(?:st|nd|rd|th) (?:Canadian|Polish|South African|New Zealand|Australian|Indian) Armoured(?: Divisions?| Brigades?)?`, 'a Commonwealth or Polish unit\'s name (the Poles fought in Britain\'s army list)'],
  [String.raw`X Corps \(British 46th, 56th and 7th Armoured Divisions\)`, 'the British corps in America\'s Fifth Army'],
  [String.raw`W Force(?: \(New Zealand Division and 1st Armoured Brigade\))?`, 'the British force in Greece'],
  [String.raw`1st Armoured Brigade`, 'the British brigade sent to Greece'],
  [String.raw`(?:Sydney|Grand|Valletta|Darwin|Victoria|Simpson|Poole|Portland|Scapa|Tolo|Port|Mulberry|Marsamxett|Trincomalee|Fremantle|Auckland) Harbour`, 'a real place\'s name'],
  [String.raw`HMS [A-Z]\w+`, 'a ship\'s name'],
  [String.raw`(?:Ministry|Minister) of (?:Labour|Defence)`, 'British offices by name'],
  [String.raw`Labour (?:Party|Government)`, 'the British party\'s name'],
  [String.raw`(?:Napier )?Sabre II?[AB]?\b(?: / II[AB])?`, 'an aircraft engine\'s name'],
  [String.raw`metre-gauge`, 'the railway\'s term'],
];

/**
 * Single words in small letters stand for keys everywhere (orders such as harbour:12, kinds, flags in saved games), so
 * they are left alone. These are the ones a player reads all the same: the file, the word, a piece of the line it stands
 * in, and why. (One chosen straight inside a sentence, `${port ? 'harbour' : 'sea'}`, is seen without a row. `check`
 * names a row whose place is gone.)
 */
export const SHOWN = [
  ['src/campaign/game.ts', 'defence', "fx(heartD, 'defence')", 'the second half of an effect line: "Attack up 4%, defense up 3%"'],
  ['src/campaign/game.ts', 'defence', 'onCall(close.def.strikes', '"2 air strikes on call for the defense"'],
  ['src/campaign/game.ts', 'armour', "'lorried troops'", 'who can cross a wrecked bridge, in a sentence'],
  ['src/campaign/towns.ts', 'harbour', "['land', y.land]", 'what a town\'s money comes from: "(land 3, harbor 2)"'],
  ['src/campaign/traits.ts', 'motorised', 'DIV_WORD', 'the words of a trait\'s sentence'],
  ['src/campaign/traits.ts', 'armoured', 'DIV_WORD', 'the words of a trait\'s sentence'],
  ['src/campaign/unitcards.ts', 'motorised', 'DIV_WORDS', 'the words on a unit\'s card'],
  ['src/campaign/columns.ts', 'lorries', "'lorries and wagons'", 'a sentence on the supply columns'],
  ['src/campaign/monthcard.ts', 'harbour', "'harbour' : on[1]", '"a raid on Kiel\'s harbor" on the month\'s card'],
  ['src/battle/land/sim.ts', 'armoured', 'KIND: Record<string, string>', 'the arm\'s word in the general\'s reports'],
  ['src/battle/land/sim.ts', 'defence', "sideOf('def', 'defence')", '"the German defense" in the battle\'s report'],
  ['src/battle/land/sim.ts', 'defence', "'attack' : 'defence')", '"the German defense" in the battle\'s report'],
  ['src/battle/air/sim.ts', 'lorries', "lorry: 'lorries'", '"Bombs burst among the trucks"'],
  ['unreal/TheaterCommand/Rules/offers-look.ts', 'armoured', 'DIV_WORD', 'a division\'s kind on the offers page'],
  ['unreal/TheaterCommand/Rules/campaign-bridge.ts', 'lorry', "'lorry', 'lorries'", 'a count in a sentence'],
  ['unreal/TheaterCommand/Rules/campaign-bridge.ts', 'lorries', "'lorry', 'lorries'", 'a count in a sentence'],
  ['data/campaign/divisions.json', 'motorised', 'kinds.mot.word', 'the kind\'s word in a sentence'],
  ['data/campaign/divisions.json', 'armoured', 'kinds.arm.word', 'the kind\'s word in a sentence'],
  ['unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignMapData.cpp', 'armoured', 'TEXT("arm")', 'the kind\'s word beside a corps on the map'],
  ['unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignMapActor.cpp', 'harbour', 'Worth.Add(', 'what a place is worth, in a list under the pointer'],
  ['unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp', 'harbour', 'Worth.Add(', 'the same'],
  ['unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp', 'harbour', 'Parts.Add(', 'what a place holds, in a list'],
  ['unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignHUD.cpp', 'harbour', 'Part(TEXT("harbour")', 'what a province\'s money comes from'],
  ['unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignSession.cpp', 'harbour', 'Part(TEXT("harbour")', 'the same'],
];

/**
 * Single words with a capital are read by the player, so they are respelt. These are not: each with its file, a piece
 * of the line, and why.
 */
export const KEYS = [
  ['.cpp', 'Colour', '"Colour"', 'the name of a material\'s setting, or the end of a painted sheet\'s name ("..._Colour"): made by Tools/ and asked for by name'],
  ['.inl', 'Colour', '"Colour"', 'the same'],
  ['.h', 'Colour', '"Colour"', 'the same'],
  ['Campaign/CampaignMapActor.cpp', 'Grey', 'SeaScalar(TEXT("Grey")', 'the same: the sea\'s material'],
  ['Battle/AirBattle.cpp', 'far airscrews a faint blur', 'const TCHAR* Row =', 'a feature\'s name for the log'],
  ['Battle/AirBattle.cpp', 'turning airscrews', 'const TCHAR* Row =', 'the same'],
  ['Battle/LandBattleScreen.cpp', 'ARMOURED', 'TEXT("ARMD.")', 'a table that shortens names finds the word in either spelling: the British units\' and the others\''],
  ['Battle/LandBattleScreen.cpp', 'MOTORISED', 'TEXT("MOT.")', 'the same table'],
];

/** C++ files whose sentences go to the log alone, though they are put together far from the line that logs them. */
export const LOGGED = ['Battle/AirUnitColours.cpp', 'Battle/AirBombs.h', 'Battle/SeaDayCore.cpp', 'Campaign/TheaterSpeed.cpp', 'Effects/BattleEffects.cpp'];

/**
 * Where a name depends on the country, the American spelling is not enough: what the rules are given besides, as they
 * are bundled. A piece of a source file and what stands there instead (`check` and the build say when the piece is gone),
 * or a value put into a data file.
 */
export const RULES_BESIDES = [
  { file: 'src/battle/land/units.ts', find: "nat === 'JAP' ? 'Tank' : 'Armoured';", put: "nat === 'JAP' ? 'Tank' : BRIGADES.includes(nat) ? 'Armoured' : 'Armored';", why: 'the land battle names a division by its country: Britain\'s and the Commonwealth\'s armies keep "Armoured"' },
  { file: 'src/battle/land/units.ts', find: '`${o} Armoured Brigade`', put: '`${o} Armoured Brigade`', why: 'said only of those same armies: it stays as it is' },
  { file: 'data/campaign/divisions.json', at: ['names'], each: BRITISH_SPELLERS, give: { mot: ['Motorised Division', 'Motorised'], arm: ['Armoured Division', 'Armoured'] }, why: 'the campaign\'s names of divisions by country' },
  { file: 'data/campaign/production.json', at: ['armourName'], each: BRITISH_SPELLERS, give: 'Armoured', why: 'a corps raised in the war: "XIV Armoured Corps" in Britain, "XIV Armored Corps" in Italy' },
];

/**
 * The game's own data files whose texts the C++ shows (Content/Data), and the paths in them a player reads. `apply`
 * respells these. The other files there hold no such text; the ones that seem to:
 *   Radio/crew-radio.json: the words of the crews' recorded voices ("Wireless op to skipper"), for the log. The voice says them so.
 *   LandBattles, AirBattles, SeaBattles: battles recorded for the film camera and tests, played only from the command line.
 *     (The practice battle of the menu is fought live from the rules' bundle.) Recorded again, they get the bundle's words.
 *   Air/unit-colours.json, Battle/fates.json, Campaign/unit-table.json, Stages, Tally, Sound: names of paints and models, for the log and the makers.
 */
export const DATA = [
  ['Battle/field-notes.json', [/(?:^|\.)(?:text|heading|deed|label|closing|off)$/, /(?:^|\.)(?:shows|tips|closing|off)\.\d+(?:$|\.(?:text|heading)$)/]],
];
