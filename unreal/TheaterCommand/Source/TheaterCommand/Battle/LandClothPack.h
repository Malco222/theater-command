#pragma once

#include "Battle/LandMen.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

/**
 * What the chip is handed for the men dressed in cloth (Battle/LandCloth), in plain C++ so the cloud test
 * (Tools/land_show/land_cloth_test.cpp) checks it: his bones in a picture, which level he is drawn at, and his own
 * numbers.
 *
 * The bones' picture: a line a man, two halves of BonesWide texels, a pose each: the one he goes from and the one he
 * goes to. A thrifty man is posed every few frames (LandMen::Crowd::HeldFor); each new pose is written over the half he
 * is done with, and his instance's own number moves him from the one to the other a frame at a time, so he moves every
 * frame though he is posed every fourth. He is that much behind his place: 30 to 60 thousandths of a second, far off.
 */
namespace LandClothPack
{
	/** The most bones a man has: 30, two more where his pouches swing, four more in the radio man's whip. */
	constexpr int MostBones = 36;
	constexpr int BonesWide = MostBones * 3;
	constexpr int Wide = BonesWide * 2;
	/** An instance's own numbers: his line and half, how far he has gone now and a frame before, his kit, his fading, his
	 * dirt, his cloth's tone and his skin's. */
	constexpr int Numbers = 8;

	/** The line of man Man: men posed in the same frame (LandMen: frame + man, every 1, 2, 3, 4 or 5) side by side, so
	 * one frame's lines go to the card in a few runs. */
	inline int LineOf(int Man)
	{
		constexpr int Block = 480, Turn = 60;
		const int In = Man % Block;
		return Man - In + (In % Turn) * (Block / Turn) + In / Turn;
	}
	/** Lines enough for that many men. */
	inline int LinesFor(int Men) { return ((std::max(1, Men) + 479) / 480) * 480; }

	/** Three shares of 0 to 2 in one whole number (LandClothChip.inl, Tone). */
	inline float PackTone(const float* T)
	{
		const auto Part = [](float V) { return static_cast<float>(std::lround(std::clamp(V, 0.f, 2.f) * 127.f)); };
		return Part(T[0]) * 65536.f + Part(T[1]) * 256.f + Part(T[2]);
	}

	/** Which level a man that many pixels tall is drawn at (0 near to 3 far), with some give about where he is now.
	 * (Speed, tc.Speed.PictureSizes: Fine is the share of those pixels the picture is really drawn in, 1 in a window
	 * drawn pixel for pixel and a half in a fine window filled from a picture of half its lines. The two finer sizes
	 * are counted in the picture's pixels, so they begin where they do in a plain window; the farthest keeps the
	 * window's measure, where a change would show. At 1 the answer is what it was.) */
	inline int LevelOf(double Pixels, int Now, double Fine = 1.0)
	{
		static constexpr double From[3] = { 460.0, 150.0, 50.0 };
		const double Drawn = Pixels * (Fine > 0.0 && Fine < 1.0 ? Fine : 1.0);
		int L = 0;
		while (L < 3)
		{
			const double Mark = From[L] * (Now >= 0 && Now <= L ? 0.95 : Now > L ? 1.05 : 1.0);
			if ((L < 2 ? Drawn : Pixels) > Mark) break;
			++L;
		}
		return L;
	}

	/** Where a man is between his two poses. */
	struct Gone
	{
		uint32_t PoseNo = 0;
		int Half = 0;               // the half he goes to
		int Of = 1, Since = 0;      // frames from one to the other, and how many he has gone
		float W = 1.f, Before = 1.f;
		bool bLive = false;         // shown the frame before
	};

	inline void WritePose(const LandMen::Xform* Model, int Bones, float* Half)
	{
		for (int B = 0; B < Bones; ++B)
		{
			float* T = Half + B * 12;
			for (int R = 0; R < 3; ++R)
			{
				T[R * 4] = Model[B].R[R * 3];
				T[R * 4 + 1] = Model[B].R[R * 3 + 1];
				T[R * 4 + 2] = Model[B].R[R * 3 + 2];
				T[R * 4 + 3] = Model[B].T[R];
			}
		}
	}

	/** A man's frame: his line (Wide texels, four floats each) and where he is in it. True where the line changed. */
	inline bool Step(Gone& G, const LandMen::Xform* Model, int Bones, uint32_t PoseNo, int HeldFor, float* Line)
	{
		constexpr size_t HalfFloats = static_cast<size_t>(BonesWide) * 4;
		const int NB = std::min(Bones, MostBones);
		if (!G.bLive)
		{
			// (new here, or out of sight a while: no move from a pose nobody saw)
			WritePose(Model, NB, Line);
			std::memcpy(Line + HalfFloats, Line, HalfFloats * sizeof(float));
			G.bLive = true;
			G.PoseNo = PoseNo;
			G.Half = 0;
			G.Of = 1;
			G.Since = 1;
			G.W = G.Before = 1.f;
			return true;
		}
		if (G.PoseNo == PoseNo)
		{
			G.Before = G.W;
			G.Since = std::min(G.Since + 1, G.Of);
			G.W = static_cast<float>(G.Since) / static_cast<float>(G.Of);
			return false;
		}
		float* To = Line + (G.Half ? HalfFloats : 0);
		float* From = Line + (G.Half ? 0 : HalfFloats);
		if (G.W < 1.f)
		{
			// (posed again before he was there: he goes on from where he was seen)
			for (size_t K = 0; K < static_cast<size_t>(NB) * 12; ++K) To[K] = From[K] + (To[K] - From[K]) * G.W;
		}
		WritePose(Model, NB, From);
		G.Half = 1 - G.Half;
		G.PoseNo = PoseNo;
		G.Of = std::clamp(HeldFor, 1, 8);
		G.Since = 1;
		G.Before = 0.f;
		G.W = 1.f / static_cast<float>(G.Of);
		return true;
	}

	/** A bone's frame as he is drawn now (his head's, for a helmet of its own). */
	inline LandMen::Xform Shown(const Gone& G, const float* Line, int Bone)
	{
		constexpr size_t HalfFloats = static_cast<size_t>(BonesWide) * 4;
		const float* To = Line + (G.Half ? HalfFloats : 0) + Bone * 12;
		const float* From = Line + (G.Half ? 0 : HalfFloats) + Bone * 12;
		LandMen::Xform X;
		for (int R = 0; R < 3; ++R)
		{
			for (int C = 0; C < 3; ++C) X.R[R * 3 + C] = From[R * 4 + C] + (To[R * 4 + C] - From[R * 4 + C]) * G.W;
			X.T[R] = From[R * 4 + 3] + (To[R * 4 + 3] - From[R * 4 + 3]) * G.W;
		}
		return X;
	}

	/** Lines to send, from the marks of a frame: runs [first, count], a gap of up to Bridge unmarked lines sent with
	 * them rather than begin another. The marks are cleared. */
	inline void Runs(std::vector<uint8_t>& Marked, std::vector<std::pair<int, int>>& Out, int Bridge = 8)
	{
		Out.clear();
		const int N = static_cast<int>(Marked.size());
		for (int L = 0; L < N; ++L)
		{
			if (!Marked[static_cast<size_t>(L)]) continue;
			Marked[static_cast<size_t>(L)] = 0;
			if (!Out.empty() && L - (Out.back().first + Out.back().second) <= Bridge) Out.back().second = L + 1 - Out.back().first;
			else Out.push_back({ L, 1 });
		}
	}
}
