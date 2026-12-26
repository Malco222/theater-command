#pragma once
// For Tools/rules_ahead/run.sh: the system's own <spawn.h>, with posix_spawn going through a stand-in that starts
// $RULES_PROOF_JSC (Tools/rules_ahead/jsc_stand_in.cjs) where the game asks for the Mac's JavaScript shell, and that
// hands the child nothing of the parent's but what the game's file actions give it, as the Mac does for the game.
#include_next <spawn.h>
int RulesProofSpawn(pid_t* Child, const char* Path, const posix_spawn_file_actions_t* Actions, const posix_spawnattr_t* Attributes, char* const Arguments[], char* const Environment[]);
#define posix_spawn RulesProofSpawn
