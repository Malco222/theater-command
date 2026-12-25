		// ---- The country as it lies (AIR-SCENE.md item 174; the switch Place::bCountry) -------------------------------
		//
		// (Part of AirLand::Painter::Impl, included by AirLand.cpp alone, as Battle/AirLandTown.inl is and for the same reason.)
		// The country round the town was a clean quilt: every field one flat colour, every wood a flat sheet of mauve with dark
		// blots on it, a farm a ring with a red spot in it, and a small river's meadows the teeth of a zip, all of one length.
		// The fields' lines stay where they were (Farmland); what fills them is painted here, as an airman's photograph has it:
		// - a wood is cut into stands by its rides and by lines between them, each of one kind and one age: old oak and beech
		//   with the brown floor showing between bare crowns, poles, thickets, spruce and pine, a felling with a few trees left;
		// - one soil runs on under many fields, lighter and darker, with damp hollows and dry backs; a field shows how it was
		//   worked, along its length, and here and there the plough has only done half of it;
		// - a hedge is a low bank with trees in it, some places thick and some places gone; lone trees stand in the pastures;
		// - a farm is a yard with a house, barns and sheds round it, trees on its weather side and an orchard on the other;
		// - a river's meadows are as wide as the river has made them, here broad, there none.

		/** How much of what a wood stands on is seen, and by whom it is held: one stand of trees. */
		struct Timbered
		{
			uint64_t H = 0;
			double Pine = 0.0;   // the share of it that keeps its needles
			double High = 20.0;  // its height in leaf, metres
			double Crown = 9.0;  // a crown across, metres
			bool bFelled = false;
		};
		Timbered StandOf(double X, double Y, bool bPlanted, uint64_t BlockHash, const Stand& In, Memo* Kept) const
		{
			Timbered S;
			if (bPlanted)
			{
				// (a plantation: one kind, one age)
				S.H = BlockHash;
				S.Pine = Unit(S.H, 31) < 0.75 ? 1.0 : 0.0;
			}
			else
			{
				// (between two rides most stands are cut once more, or twice, by a line nobody measured)
				const double StrayU = 13.0 * Noise(X / 60.0, Y / 60.0, Seed ^ 0x3C1, Kept), StrayV = 13.0 * Noise(X / 60.0, Y / 60.0, Seed ^ 0x3C2, Kept);
				int Part = 0;
				if (Unit(In.H, 42) < 0.7 && In.U + StrayU > 410.0 * (0.28 + 0.44 * Unit(In.H, 40)))
				{
					Part += 1;
				}
				if (Unit(In.H, 43) < 0.6 && In.V + StrayV > 470.0 * (0.28 + 0.44 * Unit(In.H, 41)))
				{
					Part += 2;
				}
				S.H = Hash(static_cast<int64_t>(In.H & 0x7FFFFFFF), Part, Seed ^ 0x3C3);
				S.Pine = Unit(S.H, 31) < 0.2 + 0.45 * In.Needles ? 1.0 : 0.0;
				S.bFelled = Unit(S.H, 34) < 0.045;
			}
			const double Age = Unit(S.H, 32);
			S.High = Age < 0.16 ? 6.0 : Age < 0.45 ? 13.0 : 19.0 + 5.0 * Unit(S.H, 33);
			S.Crown = Age < 0.16 ? 5.0 : Age < 0.45 ? 7.0 : S.Pine > 0.5 ? 8.0 : 12.0;
			return S;
		}

		/** The crowns of a wood, or what a felling left. */
		Ink Timber(double X, double Y, double T, bool bPlanted, uint64_t BlockHash, const Stand& In, Memo* Kept) const
		{
			const Timbered S = StandOf(X, Y, bPlanted, BlockHash, In, Kept);
			const double One = Shows(S.Crown, T), Few = Shows(20.0, T), Many = Shows(48.0, T);
			const double N1 = One > 0.0 ? One * Noise(X / (0.8 * S.Crown), Y / (0.8 * S.Crown), Seed ^ 0x3C4, Kept) : 0.0;
			const double N2 = Few > 0.0 ? Few * Noise(X / 19.0, Y / 19.0, Seed ^ 0x3C5, Kept) : 0.0;
			const double N3 = Many > 0.0 ? Many * Noise(X / 47.0, Y / 47.0, Seed ^ 0x3C6, Kept) : 0.0;
			const double N4 = Noise(X / 170.0, Y / 170.0, Seed ^ 0x3C7, Kept);
			// (the other kind grows in among them, in clumps of a few trees; a stand is never quite pure)
			const double Other = SmoothStep(0.42, 0.7, 0.5 * N1 + 0.62 * N2 + 0.55 * N3 + 0.4 * N4 + 0.22 * (Unit(S.H, 35) - 0.5));
			const double Pine = Lerp(S.Pine, 1.0 - S.Pine, S.Pine > 0.5 ? 0.7 * Other : Other);

			// the needles: spruce nearly black, pine and young wood greener
			const Ink Needles = Vary(Bright(Over(Sea4.Conifer, Sea4.Broadleaf, S.High < 10.0 ? 0.24 : 0.1 * Unit(S.H, 36)), S.High < 10.0 ? 1.12 : 1.04), S.H, 0.1, 0.03);
			// the bare wood: grey-brown, the floor's old leaves showing where the crowns stand apart, some oaks and young beech
			// still holding theirs, rust brown
			Ink Leaves = Sea4.Broadleaf;
			if (Leaves.R > Leaves.G)
			{
				// (autumn: every stand turns in its own week)
				Leaves = Over(Leaves, Over(Sea4.Conifer, Sea4.Pasture, 0.45), (1.0 - Sea4.Bare) * 0.75 * Unit(S.H, 38));
			}
			if (Sea4.Bare > 0.0)
			{
				const Ink Rust = Rgb(108, 86, 64), Twigs = Rgb(91, 82, 72), Floor = Rgb(104, 90, 70);
				Leaves = Over(Leaves, Twigs, 0.75 * Sea4.Bare);
				Leaves = Over(Leaves, Rust, Sea4.Bare * (Unit(S.H, 37) < 0.22 ? 0.55 : 0.08));
				Leaves = Over(Leaves, Floor, Sea4.Bare * 0.5 * Clamp01(0.3 - 0.7 * N1 - 0.6 * N2 - 0.3 * N3));
			}
			Leaves = Vary(Leaves, S.H, 0.1, 0.035);
			Ink W = Over(Leaves, Needles, Pine);
			// (in a coarse picture no crown shades its neighbour and no wood the ride beside it, and a wood came out up to a third
			// lighter than in the sharp one round the raid, most under a low sun: measured, both painted over the same ground)
			const double Sunny = SmoothStep(0.25, 1.4, TanSun);
			const double Closed = Lerp(0.1, 0.03, Sunny) * SmoothStep(3.0, 9.0, T) + Lerp(0.13, 0.045, Sunny) * SmoothStep(9.0, 24.0, T) + Lerp(0.09, 0.03, Sunny) * SmoothStep(24.0, 90.0, T);
			W = Bright(W, (1.0 + (0.2 * N1 + 0.13 * N2) * Lerp(1.0, 1.25, Pine) + 0.09 * N3 + 0.07 * N4) * (1.0 - Closed));
			const double High = Lerp(Lerp(S.High, 0.42 * S.High, Sea4.Bare), S.High, Pine);
			W = Tall(W, std::max(1.0, High + (1.6 * N1 + 1.4 * N2) * (S.High / 20.0)));
			if (S.bFelled)
			{
				// (cut over: rough grass, brushwood and stumps, a tree left here and there)
				Ink Bare = Bright(Over(Over(Sea4.Fallow, Sea4.Grass, 0.4), Sea4.Broadleaf, 0.3 + 0.25 * N2), 1.0 + 0.1 * N3 + 0.08 * N2);
				W = Over(Tall(Bare, 0.0), W, SmoothStep(0.45, 0.62, 0.7 * N1 + 0.5 * N2));
			}
			return W;
		}

		/** How the ground lies under the fields, the same for all of them. */
		struct Soil
		{
			double Light = 0.0, Damp = 0.0, Dry = 0.0; // paler or darker (-1 to 1); a wet hollow, a dry back (0 to 1)
		};
		Soil SoilAt(double X, double Y, Memo* Kept) const
		{
			Soil S;
			S.Light = Fbm(X / 1700.0, Y / 1700.0, Seed ^ 0x3D0, 3, Kept);
			const double Lies = Fbm(X / 380.0, Y / 380.0, Seed ^ 0x3D1, 3, Kept);
			S.Damp = SmoothStep(0.1, 0.52, Lies);
			S.Dry = SmoothStep(0.12, 0.55, -Lies);
			return S;
		}

		/** The mean of the country's fields: what the haze and the one soil draw them all toward. */
		Ink FieldsMean() const
		{
			const Ink Crops[7] = { Sea4.Pasture, Sea4.Cereal, Sea4.Plough, Sea4.Stubble, Sea4.Fallow, Sea4.Bright, Bright(Sea4.Cereal, 0.82) };
			Ink M;
			double Sum = 0.0;
			for (int Q = 0; Q < 7; ++Q)
			{
				const double Part = Q < 6 ? Sea4.Share[Q] : std::max(0.0, 1.0 - Sum);
				M = Ink{ static_cast<float>(M.R + Crops[Q].R * Part), static_cast<float>(M.G + Crops[Q].G * Part), static_cast<float>(M.B + Crops[Q].B * Part), 0.0f };
				Sum += Part;
			}
			return M;
		}
		Ink AllFields; // (FieldsMean, worked out once)

		/** A field's crop on its soil: Which of Farmland's seven it is, Across and Along the point's place in it (metres from its
		 * near edges), Wide and Long the field. */
		Ink Worked(const Ink& Crop, int Which, double X, double Y, double T, double Across, double Wide, double Along, double Long, uint64_t HF, Memo* Kept) const
		{
			Ink F = Crop;
			// the plough at work: part of the field still as the harvest left it, the edge along the furrows
			if (Which == 2 && Unit(HF, 52) < 0.24)
			{
				const double Done = Wide * (0.2 + 0.6 * Unit(HF, 53)) - Across;
				F = Over(F, Vary(Unit(HF, 54) < 0.6 ? Sea4.Stubble : Sea4.Fallow, HF, 0.07, 0.03), Clamp01(0.5 - Done / std::max(1.0, T)) * 0.9);
			}
			const bool bEarth = Which == 2 || Which == 3 || Which == 4;
			// how it was worked: the lands along its length, each a little other than its neighbour, and the headland where the
			// team turned
			if (Which != 0)
			{
				const double Land = 11.0 + 15.0 * Unit(HF, 50), Clear = Shows(0.6 * Land, T);
				if (Clear > 0.0)
				{
					const double Amount = (bEarth ? 0.075 : 0.045) * Unit(HF, 51) * Clear;
					F = Bright(F, 1.0 + Amount * std::sin(Across * 2.0 * Pi / Land + 0.9 * Noise(Along / 140.0, static_cast<double>(HF & 1023), Seed ^ 0x3D4)));
				}
				if (Which == 2)
				{
					F = Bright(F, 1.0 + 0.05 * Shows(5.0, T) * std::sin(Across * 2.0 * Pi / 4.5));
				}
				F = Over(F, Bright(F, bEarth ? 0.9 : 0.93), Cover(std::min(Along, Long - Along), 9.0, T) * (Unit(HF, 55) < 0.6 ? 1.0 : 0.0));
			}
			// one soil under all of them
			F = Over(F, AllFields, 0.16);
			const Soil S = SoilAt(X, Y, Kept);
			const double Light = 1.0 + (bEarth ? 0.2 : 0.12) * S.Light, Warm = (bEarth ? 0.05 : 0.03) * S.Light;
			F = Ink{ static_cast<float>(F.R * Light * (1.0 + Warm)), static_cast<float>(F.G * Light), static_cast<float>(F.B * Light * (1.0 - Warm)), F.H };
			F = bEarth ? Over(F, Bright(F, 0.78), 0.9 * S.Damp) : Over(F, Bright(Sea4.WetPasture, 0.97), 0.42 * S.Damp);
			F = bEarth ? Over(F, Bright(F, 1.13), 0.8 * S.Dry) : Over(F, Sea4.Fallow, 0.26 * S.Dry);
			// and its own small patches
			const double Few = Shows(24.0, T), Many = Shows(62.0, T);
			return Bright(F, 1.0 + (Many > 0.0 ? 0.07 * Many * Noise(X / 61.0, Y / 61.0, Seed ^ 0x3D2, Kept) : 0.0) + (Few > 0.0 ? 0.055 * Few * Noise(X / 23.0, Y / 23.0, Seed ^ 0x3D3, Kept) : 0.0));
		}

		/** Trees that stand alone, Share of the squares Every metres wide having one: an oak in a pasture, a willow by a ditch. */
		Ink Lone(const Ink& Under, double X, double Y, double T, double Every, double Share, uint64_t Salt) const
		{
			const double Seen = Shows(11.0, T);
			if (Seen <= 0.0)
			{
				return Under;
			}
			const double CX = std::floor(X / Every), CY = std::floor(Y / Every);
			const uint64_t H = Hash(static_cast<int64_t>(CX), static_cast<int64_t>(CY), Seed ^ Salt);
			if (Unit(H, 1) >= Share)
			{
				return Under;
			}
			const double R = 3.2 + 3.4 * Unit(H, 2), Room = 0.5 * Every - R - 1.0;
			const double DX = X - (CX + 0.5) * Every - Room * (2.0 * Unit(H, 3) - 1.0), DY = Y - (CY + 0.5) * Every - Room * (2.0 * Unit(H, 4) - 1.0);
			const double D = std::sqrt(DX * DX + DY * DY);
			if (D > R + 0.5 * std::max(1.0, T))
			{
				return Under;
			}
			const double Toward = (DX * SunDX + DY * SunDY) / R;
			return Over(Under, Tall(Bright(Vary(Sea4.Hedge, H, 0.12, 0.03), 1.04 + 0.2 * Toward), TreeHigh(8.0 + 1.4 * R)), Clamp01((R - D) / std::max(1.0, T) + 0.5) * Seen);
		}

		/** A field's boundary with a hedge on it, Border from its middle: a low bank, and the trees that grew up in it. */
		Ink HedgeAt(const Ink& Under, double X, double Y, double Border, double T, uint64_t HE, Memo* Kept) const
		{
			const double Thick = Noise(X / 13.0, Y / 13.0, Seed ^ 0x3D6, Kept), Gone = Noise(X / 85.0, Y / 85.0, Seed ^ 0x3D7, Kept);
			const double Fine = Shows(13.0, T);
			const double Half = Lerp(2.3, std::max(0.0, 1.3 + 4.4 * SmoothStep(-0.05, 0.6, Thick + 0.35 * Gone)), Fine) * (1.0 - 0.9 * SmoothStep(0.28, 0.5, -Gone - 0.25 * Thick));
			const double High = Lerp(6.0, 2.5 + 11.0 * SmoothStep(0.0, 0.5, Thick), Fine);
			return Over(Under, Tall(Bright(Vary(Sea4.Hedge, HE, 0.08, 0.02), 1.0 + 0.14 * Fine * Thick), Lerp(High, 0.55 * High, Sea4.Bare)), Cover(Border, Half, T) * 0.92 * Clamp01(Half));
		}

		/** A farm: DU, DV its own frame (its long way), from its middle. */
		Ink Farm(const Ink& Under, double DU, double DV, double T, uint64_t H, Memo* Kept) const
		{
			Ink Out = Under;
			const double TT = std::max(1.0, T);
			// (which way it looks, so no two are the same way round)
			const double A = Unit(H, 41) < 0.5 ? DU : -DU, B = Unit(H, 42) < 0.5 ? DV : -DV;
			auto Box = [](double PA, double PB, double HalfA, double HalfB) { return std::max(std::fabs(PA) - HalfA, std::fabs(PB) - HalfB); };
			const double Rough = Noise(DU / 17.0 + 40.0 * Unit(H, 45), DV / 17.0, Seed ^ 0x3E0, Kept), Rougher = Noise(DU / 7.0, DV / 7.0 + 60.0 * Unit(H, 46), Seed ^ 0x3E1, Kept);
			// the ground round it: trodden and muddy, a garden behind the house
			Out = Over(Out, Over(InkOf(Ly.Yard), Sea4.Grass, 0.45), 0.7 * SmoothStep(34.0, 20.0, std::hypot(A, B * 1.15) + 8.0 * Rough));
			Out = Over(Out, Sea4.Garden, 0.6 * Clamp01(0.5 - Box(A + 26.0, B + 9.0, 10.0, 13.0) / TT));
			// the way to it
			Out = Over(Out, InkOf(Ly.Track), 0.75 * Cover(std::fabs(B - 1.5 * Rough), 1.9, T) * (A > 0.0 && A < 74.0 ? 1.0 : 0.0));
			// the trees on its weather side, thick, and the orchard on the other, in rows
			const double Shelter = SmoothStep(0.08, 0.34, 0.75 * Rough + 0.35 * Rougher + 0.95 - std::fabs(std::hypot(A + 6.0, B + 4.0) - 38.0) / 13.0 - (A > 4.0 ? (A - 4.0) / 22.0 : 0.0));
			const Ink Crowns = Bright(Over(Lerp(0.0, 1.0, Sea4.Bare) > 0.5 ? Over(Sea4.Broadleaf, Rgb(91, 82, 72), 0.6) : Sea4.Broadleaf, Sea4.Conifer, Unit(H, 47) < 0.4 ? 0.45 : 0.08), 1.0 + 0.2 * Rougher * Shows(7.0, T));
			Out = Over(Out, Tall(Crowns, TreeHigh(15.0) * (1.0 + 0.3 * Rougher)), 0.92 * Shelter);
			const double Orchard = Box(A - 8.0, B - 38.0, 24.0, 15.0);
			if (Orchard < 0.0 && Unit(H, 48) < 0.7)
			{
				const double Rows = std::hypot(A - 9.0 * std::floor(A / 9.0) - 4.5, B - 9.0 * std::floor(B / 9.0) - 4.5);
				Out = Over(Out, Tall(Bright(Sea4.Hedge, 1.05), TreeHigh(5.0)), Lerp(0.3, Clamp01(0.5 - (Rows - 2.7) / TT), Shows(9.0, T)));
			}
			// the house, the great barn across the yard, one or two sheds: a roof's sunny side lighter
			const Ink Roof = Unit(H, 44) < Ly.FarmTile ? InkOf(Ly.Tile) : InkOf(Ly.Thatch);
			const auto Built = [&](double MA, double MB, double HalfA, double HalfB, const Ink& Cover_, double High)
			{
				const double PA = A - MA, PB = B - MB, Off = Box(PA, PB, HalfA, HalfB);
				if (Off < 0.5 * TT)
				{
					const double Side = (HalfA > HalfB ? PB : PA) > 0.0 ? 1.0 : -1.0;
					Out = Over(Out, Tall(Bright(Cover_, 1.0 + 0.13 * Side * Shows(6.0, T)), High), Clamp01(0.5 - Off / TT));
				}
			};
			const Ink Old = Over(Roof, Rgb(92, 86, 80), 0.55);
			Built(-13.0, -8.0, 6.5, 11.0 + 4.0 * Unit(H, 49), Vary(Roof, H, 0.1, 0.03), 9.0);
			Built(5.0, 17.0, 15.0 + 6.0 * Unit(H, 50), 6.5, Vary(Old, Mix(H), 0.12, 0.03), 10.0);
			if (Unit(H, 51) < 0.7)
			{
				Built(8.0, -16.0, 9.0 + 5.0 * Unit(H, 52), 4.2, Vary(Rgb(98, 92, 86), H, 0.12, 0.02), 5.0);
			}
			if (Unit(H, 53) < 0.35)
			{
				Built(27.0, -7.0, 4.0, 8.0, Vary(Old, Mix(H ^ 5), 0.12, 0.02), 5.0);
			}
			return Out;
		}

		std::vector<std::vector<int>> RiversBy; // for each of the lines' cells, the rivers whose meadows may reach into it
		static constexpr double MeadowMost = 620.0;

		/** What the country's painting asks of the whole land, once. */
		void LayCountry()
		{
			AllFields = FieldsMean();
			RiversBy.assign(static_cast<size_t>(L.NX) * L.NY, {});
			for (const int K : L.RiverSegs)
			{
				const Seg& S = L.Segs[K];
				const double Pad = std::max(S.HalfA, S.HalfB) + MeadowMost;
				const int I0 = std::max(0, static_cast<int>(std::floor((std::min(S.AX, S.BX) - Pad - L.X0) / L.Cell))), I1 = std::min(L.NX - 1, static_cast<int>(std::floor((std::max(S.AX, S.BX) + Pad - L.X0) / L.Cell)));
				const int J0 = std::max(0, static_cast<int>(std::floor((std::min(S.AY, S.BY) - Pad - L.Y0) / L.Cell))), J1 = std::min(L.NY - 1, static_cast<int>(std::floor((std::max(S.AY, S.BY) + Pad - L.Y0) / L.Cell)));
				for (int J = J0; J <= J1; ++J)
				{
					for (int I = I0; I <= I1; ++I)
					{
						RiversBy[static_cast<size_t>(J) * L.NX + I].push_back(K);
					}
				}
			}
		}

		/** How far into a river's low ground a point lies: 1 at the bank, 0 where the dry fields begin; Nr gets the river itself
		 * where the lines' own look round missed it (it reaches 40 m past the water, and stopped the meadows on a straight
		 * line across the country). */
		double LowGround(double X, double Y, Near& Nr, Memo* Kept) const
		{
			const int I = static_cast<int>(std::floor((X - L.X0) / L.Cell)), J = static_cast<int>(std::floor((Y - L.Y0) / L.Cell));
			if (I < 0 || J < 0 || I >= L.NX || J >= L.NY)
			{
				return 0.0;
			}
			const std::vector<int>& Look = RiversBy[static_cast<size_t>(J) * L.NX + I];
			if (Look.empty())
			{
				return 0.0;
			}
			L.Consider(Look, X, Y, Nr);
			if (!Nr.S[0])
			{
				return 0.0;
			}
			const double Off = std::max(0.0, Nr.D[0] - Nr.Half[0]);
			if (Off >= MeadowMost)
			{
				return 0.0;
			}
			const double Broad = 0.62 + 0.85 * Fbm(X / 1300.0, Y / 1300.0, Seed ^ 0x3E4, 2, Kept) + 0.22 * Noise(X / 210.0, Y / 210.0, Seed ^ 0x3E5, Kept);
			const double Reach = std::min(MeadowMost, std::max(270.0, Nr.Half[0] * 7.0) * std::max(0.02, Broad));
			return Clamp01(1.0 - Off / Reach);
		}

		/** A river's meadow: wet grass in strips between ditches, some of them dry and grown over, pools and old arms in its hollows. */
		Ink MeadowNow(double X, double Y, double T, double DU, double DV, uint64_t HF, uint64_t HB, Memo* Kept) const
		{
			const double Lies = Fbm(X / 260.0, Y / 260.0, Seed ^ 0x3E6, 3, Kept);
			Ink F = Vary(Over(Sea4.WetPasture, Sea4.Pasture, 0.3 + 0.35 * Unit(HF, 1) - 0.5 * Lies), HF, 0.05, 0.03);
			F = Over(F, Vary(Sea4.Pasture, HB, 0.05, 0.03), 0.25);
			F = Bright(F, 1.0 + 0.08 * Noise(X / 70.0, Y / 70.0, Seed ^ 0x3E7, Kept) + 0.06 * Shows(24.0, T) * Noise(X / 23.0, Y / 23.0, Seed ^ 0x3D3, Kept));
			const double Ditch = std::max(LineCover(DU, 1.1, T) * (0.25 + 0.75 * Unit(HF, 6)), LineCover(DV, 0.9, T) * 0.7);
			F = Over(F, InkOf(Ly.MeadowWater), 0.55 * Ditch);
			// (standing water, a dull light in the grass)
			F = Over(F, Bright(InkOf(Ly.MeadowWater), 0.92), 0.7 * SmoothStep(0.4, 0.5, Lies + 0.1 * Noise(X / 40.0, Y / 40.0, Seed ^ 0x3E8, Kept)));
			return Lone(F, X, Y, T, 58.0, 0.13, 0x3E9);
		}
