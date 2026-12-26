#pragma once
// A stand-in for the Mac's header of this name, for Tools/rules_ahead/run.sh on Linux: where the program's environment
// is kept, and the two words of the Mac's that Linux has not. On the Mac the helper is handed nothing of the game's
// but its two pipes (POSIX_SPAWN_CLOEXEC_DEFAULT); here the stand-in for posix_spawn (spawn.h) sees to the same.
#include <fcntl.h>
#include <unistd.h>
extern char** environ;
inline char*** _NSGetEnviron() { return &environ; }
#ifndef F_SETNOSIGPIPE
#define F_SETNOSIGPIPE F_GETFD // (asks a harmless question instead: the proof's program takes no notice of SIGPIPE at all)
#endif
#ifndef POSIX_SPAWN_CLOEXEC_DEFAULT
#define POSIX_SPAWN_CLOEXEC_DEFAULT 0
#endif
