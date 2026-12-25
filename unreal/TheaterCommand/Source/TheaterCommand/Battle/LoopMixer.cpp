#include "Battle/LoopMixer.h"

#include "Battle/BattleScoreOgg.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr int MixStep = 64;

	struct MixedLoop
	{
		BattleScore::Recording Of;
		/** Each loop starts elsewhere in itself, so that the same second of two of them never meets twice. */
		int64_t At = 0;
		float Level = 0.0f;
		std::atomic<float> Want{ 0.0f }, Shown{ 0.0f };
	};
}

struct LoopMixer::State
{
	State(int InLoops, float InRide) : Loop(std::make_unique<MixedLoop[]>(static_cast<size_t>(InLoops))), Loops(InLoops), RideSeconds(InRide) {}

	std::unique_ptr<MixedLoop[]> Loop;
	int Loops;
	float RideSeconds;
	float Whole = -1.0f;
	float Piece[MixStep * 2], Made[MixStep * 2];
	int Left = 0;
};

LoopMixer::LoopMixer(int Loops, float RideSeconds) : S(std::make_unique<State>(Loops, RideSeconds)) {}
LoopMixer::~LoopMixer() = default;

bool LoopMixer::SetLoop(int Which, std::vector<uint8_t> Ogg, std::string& OutError)
{
	MixedLoop& L = S->Loop[Which];
	if (!L.Of.Open(std::make_shared<const std::vector<uint8_t>>(std::move(Ogg)), OutError)) return false;
	L.At = L.Of.Length() / S->Loops * Which / MixStep * MixStep;
	return true;
}

void LoopMixer::Want(int Which, float Gain)
{
	S->Loop[Which].Want.store(std::max(0.0f, Gain), std::memory_order_relaxed);
}

float LoopMixer::LevelOf(int Which) const
{
	return S->Loop[Which].Shown.load(std::memory_order_relaxed);
}

void LoopMixer::SetLevel(float Gain, float Seconds)
{
	LevelSeconds.store(Seconds, std::memory_order_relaxed);
	WantLevel.store(std::max(0.0f, Gain), std::memory_order_relaxed);
}

void LoopMixer::Render(float* Out, int Frames)
{
	State& T = *S;
	for (int Done = 0; Done < Frames;)
	{
		if (T.Left == 0)
		{
			Step(T.Made);
			T.Left = MixStep;
		}
		const int Now = std::min(T.Left, Frames - Done);
		std::copy_n(T.Made + (MixStep - T.Left) * 2, Now * 2, Out + Done * 2);
		T.Left -= Now;
		Done += Now;
	}
}

void LoopMixer::Step(float* To)
{
	State& T = *S;
	std::fill(To, To + MixStep * 2, 0.0f);
	constexpr float StepSeconds = static_cast<float>(MixStep) / 48000.0f;
	const float WholeWant = WantLevel.load(std::memory_order_relaxed);
	if (T.Whole == 0.0f && WholeWant == 0.0f) return; // (put to silence: nothing is read until it is wanted again)
	const float Ride = 1.0f - std::exp(-StepSeconds / (T.RideSeconds / 3.0f));
	for (int K = 0; K < T.Loops; ++K)
	{
		MixedLoop& L = T.Loop[K];
		if (!L.Of.IsOpen()) continue;
		const float Was = L.Level, Aim = L.Want.load(std::memory_order_relaxed);
		float Is = Was + (Aim - Was) * Ride;
		if (Aim == 0.0f && Is < 0.0003f) Is = 0.0f;
		L.Level = Is;
		L.Shown.store(Is, std::memory_order_relaxed);
		if (Was > 0.0f || Is > 0.0f)
		{
			// (a loop's length need not be a whole number of steps: its end and its beginning in one step)
			const int First = static_cast<int>(std::min<int64_t>(MixStep, L.Of.Length() - L.At));
			L.Of.Read(L.At, T.Piece, First);
			if (First < MixStep) L.Of.Read(0, T.Piece + First * 2, MixStep - First);
			const float Slope = (Is - Was) / MixStep;
			for (int F = 0; F < MixStep; ++F)
			{
				const float G = Was + Slope * static_cast<float>(F + 1);
				To[F * 2] += T.Piece[F * 2] * G;
				To[F * 2 + 1] += T.Piece[F * 2 + 1] * G;
			}
		}
		L.At = (L.At + MixStep) % L.Of.Length();
	}
	if (T.Whole < 0.0f) T.Whole = WholeWant;
	const float Was = T.Whole, Move = std::min(1.0f, StepSeconds / std::max(0.001f, LevelSeconds.load(std::memory_order_relaxed) / 3.0f));
	T.Whole += (WholeWant - T.Whole) * Move;
	if (WholeWant == 0.0f && T.Whole < 0.0001f) T.Whole = 0.0f;
	const float Slope = (T.Whole - Was) / MixStep;
	for (int F = 0; F < MixStep; ++F)
	{
		const float G = Was + Slope * static_cast<float>(F + 1);
		To[F * 2] *= G;
		To[F * 2 + 1] *= G;
	}
}
