// A stand-in for Unreal's Async/Future.h, for the cloud's drawing of the land battle's screen (run.sh): Battle/LandBattleState.h
// keeps a TFuture for ground worked out on another core (tc.Speed.SettleAhead), and no screen asks it anything.
#pragma once

template <typename T>
class TFuture
{
public:
	bool IsValid() const { return false; }
	bool IsReady() const { return true; }
	void Wait() const {}
	void Reset() {}
};
