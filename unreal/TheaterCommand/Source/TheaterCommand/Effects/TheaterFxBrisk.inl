// The ring of a puff worked out a step at a time for all of its points at once (SetBrisk), in place of all steps for one
// point after another as Battle::Lay's own loop does. The speed thread, 25 December 2026: placing and colouring the
// puffs' points is two thirds of the kit's Draw in a busy battle, 2 to 4 ms a frame on the owner's Mac and up to 5.5 on
// a hot one, and in an air battle the game's thread waits for all of it. Same sums, in the same order, on the same
// numbers, so every place and every byte is the one Lay's loop gives (Tools/fx_brisk holds the two to each other, a
// battle at a time): what is saved is only the asking, point by point, what kind of piece it is, and the chip can do two
// or four points in one go. The rare kinds (a tracer's squared outline, a spent case, a round oil column, a piece lit by
// a flash) are left to Lay's loop.
//
// Part of TheaterFxCore.cpp, which takes it in before Battle::Lay; not a file of its own to build.

	void Battle::SetBrisk(bool bOn)
	{
		if (bOn && !bBrisk && !RingCos.empty()) // (told before Setup: Setup does this, with the ring it lays out)
		{
			// (a ring's own numbers, laid out one kind after another; a place past the last point repeats the first, so a
			// loop may run over a whole number of twos)
			auto Fill = [this](BriskTable& T, const int* Of, int Count)
			{
				T = BriskTable();
				T.Count = Count;
				const int Half = Sides / 2;
				for (int J = 0; J < BriskMost; ++J)
				{
					const int K = J < Count ? (Of ? Of[J] : J) : (Of ? Of[0] : 0);
					const size_t I = static_cast<size_t>(K);
					T.Slot[J] = K;
					T.Cos[J] = RingCos[I];
					T.Sin[J] = RingSin[I];
					T.Cos2[J] = Ring2Cos[I];
					T.Sin2[J] = Ring2Sin[I];
					T.Cos3[J] = Ring3Cos[I];
					T.Sin3[J] = Ring3Sin[I];
					T.Cos5[J] = Ring5Cos[I];
					T.Sin5[J] = Ring5Sin[I];
					// (a strip's piece, as in Lay: where along it and on which side of it the point lies)
					const int Kk = K <= Half ? K : Sides - K;
					T.Side[J] = Kk == 0 || Kk == Half ? 0.0 : (K < Half ? 1.0 : -1.0);
					T.Along[J] = Kk <= 1 ? 1.0 : Kk >= Half - 1 ? -1.0 : 1.0 - 2.0 * (Kk - 1) / static_cast<double>(std::max(Half - 2, 1));
					const double U = 0.5 * (1.0 + T.Along[J]);
					T.Far[J] = 1.0 - U;
					T.BowFar[J] = ((U - 2.0) * U + 1.0) * U - 0.125;
					T.BowNear[J] = (U - 1.0) * U * U + 0.125;
					T.FarBy[J] = static_cast<float>(0.5 * (1.0 - T.Along[J]));
					T.Within[J] = std::fabs(T.Along[J]) < 0.999 ? 1.0 : 0.0;
					T.Billow[J] = 0x9E3779B9u * static_cast<uint32_t>(Kk + 1);
					T.BillowOwn[J] = 0x85EBCA6Bu * static_cast<uint32_t>(K + 1);
				}
			};
			Fill(BriskWhole, nullptr, Sides);
			Fill(BriskSix, SixSlot, 6);
			if (WaveCos.empty())
			{
				// (the 1,024 places a rough outline's waves may start at, Lay)
				WaveCos.resize(1024);
				WaveSin.resize(1024);
				for (unsigned K = 0; K < 1024u; ++K)
				{
					const double Place = K * (2.0 * Pi / 1024.0);
					WaveCos[K] = std::cos(Place);
					WaveSin[K] = std::sin(Place);
				}
			}
		}
		bBrisk = bOn;
	}

	template <int Wide>
	void Battle::LayBrisk(Pen& Quill, const BriskAsk& Ask, const BriskTable& Ring) const
	{
		THEATER_FX_PEN(Quill)
		const double* const Cs = Ring.Cos;
		const double* const Sn = Ring.Sin;
		const Vec& AxisA = *Ask.AxisA;
		const Vec& AxisB = *Ask.AxisB;
		const Vec& Middle = *Ask.Middle;
		const double AA = Ask.AA, BB = Ask.BB, AB = Ask.AB, SunA = Ask.SunA, SunB = Ask.SunB;
		const bool bSoftLong = bLayLong && bLayFarCol;

		double DirX[Wide], DirY[Wide], DirZ[Wide], Reach[Wide], ReachRound[Wide];
		for (int K = 0; K < Wide; ++K)
		{
			DirX[K] = AxisA.X * Cs[K] + AxisB.X * Sn[K];
			DirY[K] = AxisA.Y * Cs[K] + AxisB.Y * Sn[K];
			DirZ[K] = AxisA.Z * Cs[K] + AxisB.Z * Sn[K];
			Reach[K] = 1.0;
		}
		Reach[0] += Ask.Point;
		Reach[Ring.Count / 2] += Ask.Tail; // (the point half way round: the fourth of the six too)
		for (int K = 0; K < Wide; ++K)
		{
			ReachRound[K] = Reach[K];
		}
		if (Ask.Rough > 0.0)
		{
			const double Rough = Ask.Rough, C2 = Ask.C2, S2 = Ask.S2, C3 = Ask.C3, S3 = Ask.S3, C5 = Ask.C5, S5 = Ask.S5;
			for (int K = 0; K < Wide; ++K)
			{
				const double Wave2 = Ring.Cos2[K] * C2 - Ring.Sin2[K] * S2;
				const double Wave3 = Ring.Cos3[K] * C3 - Ring.Sin3[K] * S3;
				const double Wave5 = Ring.Cos5[K] * C5 - Ring.Sin5[K] * S5;
				Reach[K] *= std::max(0.35, 1.0 + Rough * (0.5 * Wave2 + 0.35 * Wave3 + 0.25 * Wave5));
			}
		}

		// (the colours: Heart and Rim, red, green, blue, each its own row)
		float HeartC[3][Wide], RimC[3][Wide];
		const float Base[3] = { Ask.Col->R, Ask.Col->G, Ask.Col->B };
		const float Lowest[3] = { Ask.Floor->R, Ask.Floor->G, Ask.Floor->B };
		float FloorC[3][Wide];
		for (int C = 0; C < 3; ++C)
		{
			for (int K = 0; K < Wide; ++K)
			{
				RimC[C][K] = Base[C];
				FloorC[C][K] = Lowest[C];
			}
		}
		if (bSoftLong)
		{
			const float ByCol[3] = { LayFarBy.R, LayFarBy.G, LayFarBy.B }, ByFloor[3] = { LayFarFloor.R, LayFarFloor.G, LayFarFloor.B };
			for (int C = 0; C < 3; ++C)
			{
				for (int K = 0; K < Wide; ++K)
				{
					const float FarBy = Ring.FarBy[K];
					const float To = std::max(0.0f, Base[C] + FarBy * ByCol[C]), Under = std::max(0.0f, Lowest[C] + FarBy * ByFloor[C]);
					RimC[C][K] = FarBy > 0.0f ? To : Base[C];
					FloorC[C][K] = FarBy > 0.0f ? Under : Lowest[C];
				}
			}
		}
		double Len2[Wide], Long[Wide], Toward[Wide];
		if (Ask.Shade > 0.0 || LayShadowK > 0.0 || Ask.bThrough)
		{
			// (a soft strip is lit across it only, by the side of it a point is on: see Lay)
			static constexpr double None[BriskMost] = {};
			const double* const Lc = bSoftLong ? None : Cs;
			const double* const Ls = bSoftLong ? Ring.Side : Sn;
			for (int K = 0; K < Wide; ++K)
			{
				Len2[K] = AA * Lc[K] * Lc[K] + BB * Ls[K] * Ls[K] + 2.0 * AB * Lc[K] * Ls[K];
				Long[K] = std::sqrt(Len2[K]);
				Toward[K] = (SunA * Lc[K] + SunB * Ls[K]) / Long[K];
			}
		}
		const double Flat = bSoftLong ? 0.0 : Ask.SunUp;
		if (Ask.Shade > 0.0)
		{
			const double Shade = Ask.Shade, Lit = ShadeLit, Dark = ShadeDark;
			double Edge[Wide], Heart[Wide];
			for (int K = 0; K < Wide; ++K)
			{
				const double To = Len2[K] > 1e-18 ? Toward[K] : Flat;
				const double F = std::max(0.2, 1.0 + Shade * (Lit * std::max(0.0, To) - Dark * std::max(0.0, -To)));
				Edge[K] = F;
				Heart[K] = 1.0 + 0.5 * (F - 1.0);
			}
			for (int C = 0; C < 3; ++C)
			{
				for (int K = 0; K < Wide; ++K)
				{
					const double Own = RimC[C][K];
					RimC[C][K] = static_cast<float>(Own * Edge[K]);
					HeartC[C][K] = static_cast<float>(Own * Heart[K]);
				}
			}
		}
		else
		{
			for (int C = 0; C < 3; ++C)
			{
				for (int K = 0; K < Wide; ++K)
				{
					HeartC[C][K] = RimC[C][K];
				}
			}
		}
		if (LayShadowK > 0.0)
		{
			const double Most = LayShadowK;
			const float To[3] = { LayShadow.R, LayShadow.G, LayShadow.B };
			float Edge[Wide], Heart[Wide];
			for (int K = 0; K < Wide; ++K)
			{
				const double Away = Most * std::max(0.0, -(Len2[K] > 1e-18 ? Toward[K] : Flat));
				Edge[K] = static_cast<float>(Clamp01(std::min(1.0, Away)));
				Heart[K] = static_cast<float>(Clamp01(std::min(1.0, 0.6 * Away)));
			}
			for (int C = 0; C < 3; ++C)
			{
				for (int K = 0; K < Wide; ++K)
				{
					RimC[C][K] = RimC[C][K] + (To[C] - RimC[C][K]) * Edge[K];
					HeartC[C][K] = HeartC[C][K] + (To[C] - HeartC[C][K]) * Heart[K];
				}
			}
		}
		for (int C = 0; C < 3; ++C)
		{
			for (int K = 0; K < Wide; ++K)
			{
				RimC[C][K] = std::max(RimC[C][K], FloorC[C][K]);
				HeartC[C][K] = std::max(HeartC[C][K], FloorC[C][K]);
			}
		}
		if (EdgeK > 0.0)
		{
			const float To[3] = { EdgeTo.R, EdgeTo.G, EdgeTo.B };
			const float Edge = static_cast<float>(Clamp01(EdgeK)), Heart = static_cast<float>(Clamp01(EdgeIn * EdgeK));
			for (int C = 0; C < 3; ++C)
			{
				for (int K = 0; K < Wide; ++K)
				{
					RimC[C][K] = RimC[C][K] + (To[C] - RimC[C][K]) * Edge;
					HeartC[C][K] = HeartC[C][K] + (To[C] - HeartC[C][K]) * Heart;
				}
			}
		}
		if (Ask.bThrough)
		{
			// (the sun through the thin edge: all round, most on the side toward the sun on the screen)
			const double Over = std::max(Ask.SunAcross, 0.05);
			const float Lit[3] = { Ask.Through->R, Ask.Through->G, Ask.Through->B };
			const Vec& Out_ = *Ask.Outward;
			double Side[Wide];
			for (int K = 0; K < Wide; ++K)
			{
				const double To = Len2[K] > 1e-18 ? Toward[K] : 0.0;
				Side[K] = 0.6 + 0.4 * Clamp01(To / Over);
			}
			if (Out_.Length() > 0.5)
			{
				for (int K = 0; K < Wide; ++K)
				{
					Side[K] *= Clamp01((DirX[K] * Out_.X + DirY[K] * Out_.Y + DirZ[K] * Out_.Z) / std::max(Long[K], 1e-9)); // (a cloud's puff: only its edge facing out of the cloud)
				}
			}
			for (int C = 0; C < 3; ++C)
			{
				for (int K = 0; K < Wide; ++K)
				{
					const float By = static_cast<float>(static_cast<double>(Lit[C]) * Side[K]);
					RimC[C][K] = RimC[C][K] + By;
					HeartC[C][K] = HeartC[C][K] + 0.1f * By;
				}
			}
		}

		// (where they lie)
		double HeartX[Wide], HeartY[Wide], HeartZ[Wide], RimX[Wide], RimY[Wide], RimZ[Wide];
		uint8_t HeartA[Wide], RimA[Wide];
		if (bLayLong)
		{
			// (Lay's own words on a strip's piece stand there)
			double Wob[Wide], Swell[Wide], HeartSeen[Wide], RimSeen[Wide];
			for (int K = 0; K < Wide; ++K)
			{
				const double Waved = 1.0 + (Reach[K] - 1.0) * LayWob;
				Wob[K] = Ring.Within[K] > 0.0 ? (LayWob > 1.0 ? std::max(0.4, Waved) : Waved) : 1.0;
				Swell[K] = 1.0;
			}
			if (LayBillow > 0.0)
			{
				for (int K = 0; K < Wide; ++K)
				{
					const uint32_t H = (LayBillowSeed ^ Ring.Billow[K]) * 2654435761u;
					const uint32_t Hs = (LayBillowSeed ^ Ring.BillowOwn[K]) * 2246822519u;
					const double Wider = std::max(0.3, 1.0 + LayBillow * ((static_cast<double>(static_cast<int32_t>((H >> 12) & 1023u)) / 511.5 - 1.0) + 0.6 * (static_cast<double>(static_cast<int32_t>((Hs >> 12) & 1023u)) / 511.5 - 1.0)));
					Swell[K] = Ring.Within[K] > 0.0 ? Wider : 1.0;
				}
			}
			double Shown[Wide];
			for (int K = 0; K < Wide; ++K)
			{
				Shown[K] = 1.0;
			}
			if (bLayShowEach)
			{
				for (int K = 0; K < Wide; ++K)
				{
					const double T = Ring.Far[K];
					const double S = Clamp01((LayAgeNear + (LayAgeFar - LayAgeNear) * T - (LayShowFrom + LayShowFromBy * T)) / std::max((LayShowBy + LayShowByBy * T) - (LayShowFrom + LayShowFromBy * T), 1e-6));
					Shown[K] = S * S * (3.0 - 2.0 * S);
				}
			}
			const double In = Ask.In, HeartAlpha = Ask.HeartAlpha, RimAlpha = Ask.RimAlpha;
			const Vec Strip = LayLong, Bow = LayBendFar, Bow2 = LayBendNear, Widen = LayFar - AxisB;
			const double Lump = LayLump, LumpFar = LayLumpFar, TailAlpha = LayTailAlpha, InnerBy = LayInnerFarBy, Lean = LayLean, LeanFar = LayLeanFar;
			const bool bLean = bLayLean;
			for (int K = 0; K < Wide; ++K)
			{
				const double Along = Ring.Along[K], Side = Ring.Side[K], T = Ring.Far[K];
				const double LumpAt = Lump + (LumpFar - Lump) * T;
				const double Let = Clamp01(4.0 * LumpAt), Soft = Let * Let * (3.0 - 2.0 * Let);
				const double In_ = Clamp01((LumpAt - 0.1) / 0.5), Draw = In_ * In_ * (3.0 - 2.0 * In_);
				const double Out_ = Side * Wob[K] * Swell[K] * (1.0 - 0.7 * Soft * Along * Along);
				const double EdgeX = (AxisB.X + Widen.X * T) * Out_, EdgeY = (AxisB.Y + Widen.Y * T) * Out_, EdgeZ = (AxisB.Z + Widen.Z * T) * Out_;
				const double OnX = Middle.X + Strip.X * Along + Bow.X * Ring.BowFar[K] + Bow2.X * Ring.BowNear[K];
				const double OnY = Middle.Y + Strip.Y * Along + Bow.Y * Ring.BowFar[K] + Bow2.Y * Ring.BowNear[K];
				const double OnZ = Middle.Z + Strip.Z * Along + Bow.Z * Ring.BowFar[K] + Bow2.Z * Ring.BowNear[K];
				const double Dark = (1.0 + (TailAlpha - 1.0) * T * (1.0 - Draw)) * (1.0 - Soft * std::fabs(Along) * (1.0 - Draw)) * Shown[K];
				const double RimAt = Side == 0.0 ? HeartAlpha + (RimAlpha - HeartAlpha) * Draw : RimAlpha;
				const double InHere = In + InnerBy * T;
				const double InAt = InHere + std::max(0.0, 0.5 - InHere) * Soft;
				const double Leant = std::clamp(1.0 + std::min(0.0, (Lean + (LeanFar - Lean) * T) * Side), 0.3, 1.0);
				const double HeartDark = bLean && Side != 0.0 ? Dark * Leant : Dark;
				HeartSeen[K] = std::min(1.0, HeartAlpha * HeartDark);
				RimSeen[K] = std::min(1.0, RimAt * Dark);
				const double Hx = OnX + EdgeX * InAt, Hy = OnY + EdgeY * InAt, Hz = OnZ + EdgeZ * InAt;
				const double Rx = OnX + EdgeX, Ry = OnY + EdgeY, Rz = OnZ + EdgeZ;
				const double HeartBy = InAt * Reach[K], RimBy = Reach[K];
				HeartX[K] = Draw > 0.0 ? Hx + (Middle.X + DirX[K] * HeartBy - Hx) * Draw : Hx;
				HeartY[K] = Draw > 0.0 ? Hy + (Middle.Y + DirY[K] * HeartBy - Hy) * Draw : Hy;
				HeartZ[K] = Draw > 0.0 ? Hz + (Middle.Z + DirZ[K] * HeartBy - Hz) * Draw : Hz;
				RimX[K] = Draw > 0.0 ? Rx + (Middle.X + DirX[K] * RimBy - Rx) * Draw : Rx;
				RimY[K] = Draw > 0.0 ? Ry + (Middle.Y + DirY[K] * RimBy - Ry) * Draw : Ry;
				RimZ[K] = Draw > 0.0 ? Rz + (Middle.Z + DirZ[K] * RimBy - Rz) * Draw : Rz;
			}
			for (int K = 0; K < Wide; ++K)
			{
				HeartA[K] = static_cast<uint8_t>(Nearest(Clamp01(HeartSeen[K]) * 255.0));
				RimA[K] = static_cast<uint8_t>(Nearest(Clamp01(RimSeen[K]) * 255.0));
			}
		}
		else
		{
			const double In = Ask.In, Round_ = LayHeartRound;
			const Vec From = Ask.bHub ? Middle + LayHub * (1.0 - In) : Middle;
			for (int K = 0; K < Wide; ++K)
			{
				const double HeartReach = Round_ > 0.0 ? Reach[K] + (ReachRound[K] - Reach[K]) * Round_ : Reach[K];
				const double By = In * HeartReach;
				HeartX[K] = From.X + DirX[K] * By;
				HeartY[K] = From.Y + DirY[K] * By;
				HeartZ[K] = From.Z + DirZ[K] * By;
				RimX[K] = Middle.X + DirX[K] * Reach[K];
				RimY[K] = Middle.Y + DirY[K] * Reach[K];
				RimZ[K] = Middle.Z + DirZ[K] * Reach[K];
			}
			const uint8_t HeartAll = Byte(Ask.HeartAlpha), RimAll = Byte(Ask.RimAlpha);
			for (int K = 0; K < Wide; ++K)
			{
				HeartA[K] = HeartAll;
				RimA[K] = RimAll;
			}
		}
		if (LayNear < 1.0)
		{
			const double By = LayNear;
			for (int K = 0; K < Wide; ++K)
			{
				HeartX[K] = LayEye.X + (HeartX[K] - LayEye.X) * By;
				HeartY[K] = LayEye.Y + (HeartY[K] - LayEye.Y) * By;
				HeartZ[K] = LayEye.Z + (HeartZ[K] - LayEye.Z) * By;
				RimX[K] = LayEye.X + (RimX[K] - LayEye.X) * By;
				RimY[K] = LayEye.Y + (RimY[K] - LayEye.Y) * By;
				RimZ[K] = LayEye.Z + (RimZ[K] - LayEye.Z) * By;
			}
		}

		// (the bytes: ByteGamma, its table asked by the whole ring. No light or none that is a number is its first place,
		// white and over its last, as there)
		int32_t HeartAt[3][Wide], RimAt[3][Wide];
		const double Put = PutK;
		for (int C = 0; C < 3; ++C)
		{
			for (int K = 0; K < Wide; ++K)
			{
				const double H = HeartC[C][K] * Put, R = RimC[C][K] * Put;
				HeartAt[C][K] = Nearest((H > 0.0 ? (H < 1.0 ? H : 1.0) : 0.0) * 65535.0);
				RimAt[C][K] = Nearest((R > 0.0 ? (R < 1.0 ? R : 1.0) : 0.0) * 65535.0);
			}
		}
		const uint8_t* const Bytes = GammaBytes().data();
		Vec* const HeartOut = Out.data() + Ask.First + 1;
		Vec* const RimOut = HeartOut + Sides;
		uint8_t* const HeartInk = OutRgba.data() + (Ask.First + 1) * 4;
		uint8_t* const RimInk = HeartInk + static_cast<size_t>(Sides) * 4;
		for (int J = 0; J < Ring.Count; ++J)
		{
			const int K = Ring.Slot[J];
			HeartOut[K] = Vec(HeartX[J], HeartY[J], HeartZ[J]);
			RimOut[K] = Vec(RimX[J], RimY[J], RimZ[J]);
			uint8_t* const H = HeartInk + static_cast<size_t>(K) * 4;
			uint8_t* const R = RimInk + static_cast<size_t>(K) * 4;
			for (int C = 0; C < 3; ++C)
			{
				H[C] = Bytes[HeartAt[C][J]];
				R[C] = Bytes[RimAt[C][J]];
			}
			H[3] = HeartA[J];
			R[3] = RimA[J];
		}
	}
