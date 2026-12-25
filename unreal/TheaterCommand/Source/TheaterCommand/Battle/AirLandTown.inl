		// ---- A town on its own streets (AIR-SCENE.md item 172; the switch Place::bStreets) ---------------------------
		//
		// (Part of AirLand::Painter::Impl, included by AirLand.cpp alone; it is no file of its own because many tests build that
		// one by name.) Battle/AirTownPlan.h lays the streets and says what stands on each block between them; here each block is
		// painted: its houses along the streets round it, each on its own plot, its yards and gardens, the trees along the wide
		// streets, and what breaks the houses' rows in a real town: squares with their churches, schools, small parks, sports
		// grounds, allotments, works, plots nobody has built on. A main road, the river, a railway and the edge of a park are
		// streets as well: houses stand along them and none is cut through by them.

		using Use = AirTownPlan::Use;

		AirTownPlan::Net Streets;                 // the first town's
		std::vector<std::vector<int>> StreetsBy;  // for each block, the plan's zones whose edge runs near it

		/** One side a house may front on: how far in from the street's edge a point lies (below nought: on the street), how far
		 * along it, and the way into the block. */
		struct Frontage
		{
			double In = Far, Along = 0.0, IntoE = 1.0, IntoN = 0.0, Half = 5.0;
			uint64_t Id = 0;
			bool bHouses = true;
		};
		/** The houses of a kind of block. */
		struct RowKind
		{
			double Wide = 16.0, Odd = 0.3;  // a plot along the street, and how far its edges stray, as a share
			double Deep = 12.0, Set = 0.0;  // the house from front to back, and how far it stands back from the street
			double Gap = 0.0, High = 12.0;  // the way to the next house; up to the eaves
			double Rise = 4.0;              // from the eaves to the ridge
			double Missing = 0.03;          // the share of plots with no house at the street
			double Gable = 0.1;             // the share of houses whose gable looks at the street
			bool bHipped = false;           // (a roof that falls away to all four sides)
		};
		static RowKind RowOf(Use What)
		{
			switch (What)
			{
			case Use::Old: return { 9.0, 0.5, 13.0, 0.0, 0.0, 11.0, 6.0, 0.05, 0.6, false };
			case Use::Terrace: return { 7.4, 0.12, 9.5, 3.2, 0.0, 7.0, 4.0, 0.02, 0.04, false };
			case Use::Villa: return { 23.0, 0.25, 11.5, 7.0, 9.0, 7.0, 4.5, 0.07, 0.25, true };
			default: return { 18.0, 0.3, 12.5, 0.0, 0.0, 15.0, 4.0, 0.04, 0.06, false };
			}
		}

		/** The town's streets are laid out by rule and then lie on real ground: bent, now and then, by a few degrees. */
		void Bend(double E, double N, double& WE, double& WN, Memo* Kept) const
		{
			WE = E + 34.0 * Noise(E / 460.0, N / 460.0, Seed ^ 0x1D0, Kept) + 5.0 * Noise(E / 105.0, N / 105.0, Seed ^ 0x1D2, Kept);
			WN = N + 34.0 * Noise(E / 460.0, N / 460.0, Seed ^ 0x1D1, Kept) + 5.0 * Noise(E / 105.0, N / 105.0, Seed ^ 0x1D3, Kept);
		}

		/** How far out a place is, 0 in the town's middle and 1 at its edge: ragged, and lifted along the main roads. */
		double OutOf(const Town& Tn, double E, double N) const
		{
			const double DE = E - Tn.E, DN = N - Tn.N;
			const double UA = DE * std::sin(Tn.Axis) + DN * std::cos(Tn.Axis), VA = DE * std::cos(Tn.Axis) - DN * std::sin(Tn.Axis);
			double R = std::hypot(UA / Tn.Along, VA / Tn.Across);
			R += 0.22 * Fbm(E / 1400.0, N / 1400.0, Seed ^ 0xF2, 3) + 0.06 * Noise(E / 250.0, N / 250.0, Seed ^ 0xF3);
			const Pt B = ToBoard(E, N);
			Near Nr;
			L.Query(B.first, B.second, Nr);
			if (Nr.S[1] && Nr.S[1]->Kind == LineKind::MainRoad)
			{
				R -= 0.18 * Clamp01(1.0 - Nr.D[1] / 450.0);
			}
			return R;
		}

		/** What stands on a block. (The plan's own quarters first; then by how far out it lies; then its own luck.) */
		Use Stands(const Town& Tn, double WE, double WN, uint64_t H, double Long, double Deep) const
		{
			// (back from the bent ground to the true one, near enough)
			double BE = 0.0, BN = 0.0;
			Bend(WE, WN, BE, BN, nullptr);
			const double E = 2.0 * WE - BE, N = 2.0 * WN - BN;
			for (const Zone& Z : Tn.Zones)
			{
				if (!Z.Holds(E, N))
				{
					continue;
				}
				switch (Z.Kind)
				{
				case Ground::Works:
				case Ground::Shipyard: return Use::Works;
				case Ground::Allot: return Use::Allot;
				case Ground::Old: return Use::Old;
				case Ground::Block: return Use::Dense;
				case Ground::Terrace: return H && AirTownPlan::Throw(H, 1) < 0.12 ? Use::Green : Use::Terrace;
				case Ground::Villa: return H && AirTownPlan::Throw(H, 1) < 0.12 ? Use::Green : Use::Villa;
				default: break; // (a yard, a basin, a park: painted by its own rule, and the streets go on round it)
				}
			}
			const double Luck = H ? AirTownPlan::Throw(H, 2) : 1.0;
			if (Tn.CoreReach(E, N) * (1.0 + 0.06 * Noise(E / 260.0, N / 260.0, Seed ^ 0xF5)) < Tn.CoreR)
			{
				return Luck < 0.045 ? Use::Square : Luck < 0.075 ? Use::School : Use::Old;
			}
			const double R = OutOf(Tn, E, N);
			// Works stand where the railway is; whole quarters of allotments and playing fields lie between the later ones.
			{
				const Pt B = ToBoard(E, N);
				Near Nr;
				L.Query(B.first, B.second, Nr);
				const double Patch = Fbm(E / 700.0, N / 700.0, Seed ^ 0x1D4, 2);
				if (R < 1.0 && R > 0.2 && Nr.S[2] && Nr.D[2] < 260.0 && Patch > 0.08)
				{
					return Use::Works;
				}
				if (R < 1.04 && R > 0.55 && Patch < -0.36)
				{
					return Luck < 0.12 && Long > 130.0 && Deep > 85.0 ? Use::Sports : Luck < 0.24 ? Use::Green : Use::Allot;
				}
			}
			const double Lean = R + 0.09 * Noise(E / 620.0, N / 620.0, Seed ^ 0x1D5);
			if (Lean < 0.4)
			{
				return Luck < 0.035 ? Use::Square : Luck < 0.075 ? Use::School : Luck < 0.15 ? Use::Works : Luck < 0.18 ? Use::Green : Luck < 0.195 ? Use::Empty : Use::Dense;
			}
			if (Lean < 0.68)
			{
				return Luck < 0.02 ? Use::Square : Luck < 0.055 ? Use::School : Luck < 0.095 ? Use::Works : Luck < 0.14 ? Use::Green : Luck < 0.18 ? Use::Allot
					: Luck < 0.2 ? Use::Empty : Luck < 0.36 ? Use::Dense : Use::Terrace;
			}
			if (Lean < 0.9)
			{
				return Luck < 0.015 ? Use::Square : Luck < 0.035 ? Use::School : Luck < 0.075 && Long > 130.0 && Deep > 85.0 ? Use::Sports : Luck < 0.13 ? Use::Green : Luck < 0.2 ? Use::Allot
					: Luck < 0.25 ? Use::Empty : Luck < 0.38 ? Use::Terrace : Use::Villa;
			}
			if (R > 1.0)
			{
				return Use::Out;
			}
			// (the edge: houses thinning into the fields)
			return Luck < 0.34 ? Use::Out : Luck < 0.5 ? Use::Allot : Luck < 0.6 ? Use::Empty : Luck < 0.65 ? Use::Works : Luck < 0.69 ? Use::Green : Use::Villa;
		}

		/** The way a quarter's streets lie: along the river, main road or railway it stands by, else out from the town's middle or
		 * round it (as SuperAt has it). */
		double LieOf(const Town& Tn, int I, int J, double SE, double SN, uint64_t H) const
		{
			const float Along = Tn.SuperAngle[static_cast<size_t>(J - Tn.SuperJ0) * static_cast<size_t>(Tn.SuperNI) + static_cast<size_t>(I - Tn.SuperI0)];
			if (!std::isnan(Along))
			{
				return Along + (Unit(H, 2) - 0.5) * 0.06;
			}
			const Cell D = Voronoi(SE / 1700.0, SN / 1700.0, Seed ^ 0xD4, 0.8);
			const uint64_t HD = Hash(D.IX, D.IY, Seed ^ 0xD8);
			return std::atan2(D.SY * 1700.0 - Tn.CoreN, D.SX * 1700.0 - Tn.CoreE) + (Unit(HD, 2) - 0.5) * 0.3 + (Unit(H, 2) - 0.5) * 0.16;
		}

		static constexpr double QuarterSize = 640.0;

		/** Lays the first town's streets, and its parish churches on some of its squares. */
		void LayStreets(const Town& Tn)
		{
			Streets.Begin(Tn.SuperI0, Tn.SuperJ0, Tn.SuperNI, Tn.SuperNJ);
			const auto Pick = [this, &Tn](double E, double N, uint64_t H, double Long, double Deep) { return Stands(Tn, E, N, H, Long, Deep); };
			const auto Seat = [this](int I, int J)
			{
				const uint64_t H = Hash(I, J, Seed ^ 0xD2); // (as Voronoi places it)
				return Pt{ (I + 0.5 + 0.7 * (Unit(H, 1) - 0.5)) * QuarterSize, (J + 0.5 + 0.7 * (Unit(H, 2) - 0.5)) * QuarterSize };
			};
			std::vector<AirTownPlan::Side> Round;
			for (int J = Tn.SuperJ0; J < Tn.SuperJ0 + Tn.SuperNJ; ++J)
			{
				for (int I = Tn.SuperI0; I < Tn.SuperI0 + Tn.SuperNI; ++I)
				{
					const Pt Mine = Seat(I, J);
					bool bNear = OutOf(Tn, Mine.first, Mine.second) < 1.35 || Tn.CoreReach(Mine.first, Mine.second) < Tn.CoreR + 700.0;
					for (size_t K = 0; K < Tn.Zones.size() && !bNear; ++K)
					{
						const Zone& Z = Tn.Zones[K];
						bNear = Mine.first > Z.MinE - 700.0 && Mine.first < Z.MaxE + 700.0 && Mine.second > Z.MinN - 700.0 && Mine.second < Z.MaxN + 700.0;
					}
					if (!bNear)
					{
						continue;
					}
					Round.clear();
					for (int DJ = -2; DJ <= 2; ++DJ)
					{
						for (int DI = -2; DI <= 2; ++DI)
						{
							if (DI == 0 && DJ == 0)
							{
								continue;
							}
							const Pt Next = Seat(I + DI, J + DJ);
							AirTownPlan::Side S;
							const double DE = Mine.first - Next.first, DN = Mine.second - Next.second, Way = std::hypot(DE, DN);
							S.NE = DE / Way;
							S.NN = DN / Way;
							const double ME = 0.5 * (Mine.first + Next.first), MN = 0.5 * (Mine.second + Next.second);
							S.C = S.NE * ME + S.NN * MN;
							// (the street between two quarters: some of them the town's avenues; inside the old walls none is wide)
							const int64_t A = I * 7919ll + J, B = (I + DI) * 7919ll + J + DJ;
							const double Rank = Unit(Hash(std::min(A, B), std::max(A, B), Seed ^ 0xF6), 1);
							S.Half = Tn.CoreReach(ME, MN) < Tn.CoreR ? 4.6f : Rank < 0.28 ? 13.0f : Rank < 0.6 ? 9.0f : 6.6f;
							Round.push_back(S);
						}
					}
					const uint64_t H = Hash(I, J, Seed ^ 0xD3);
					Streets.Quarter(I, J, Round, Mine.first, Mine.second, 1.6 * QuarterSize, LieOf(Tn, I, J, Mine.first, Mine.second, H), H, Pick);
				}
			}
			// The plan's churches each on a square of its own, and a parish church on some of the squares there are.
			std::vector<Pt> Churches;
			for (const Spire& S : Spires)
			{
				double E = 0.0, N = 0.0;
				ToCompass(S.X, S.Y, E, N);
				if (S.bChurch && OutOf(Tn, E, N) < 1.0)
				{
					if (const AirTownPlan::Block* B = BlockAt(E, N, nullptr))
					{
						AirTownPlan::Block& Mine = Streets.Blocks[static_cast<size_t>(B - Streets.Blocks.data())];
						Mine.What = Mine.What == Use::Out ? Use::Out : Use::Square;
						Churches.push_back({ E, N });
					}
				}
			}
			StreetsBy.assign(Streets.Blocks.size(), {});
			for (size_t K = 0; K < Streets.Blocks.size(); ++K)
			{
				const AirTownPlan::Block& B = Streets.Blocks[K];
				Count.Blocks += B.What == Use::Out ? 0 : 1;
				Count.Squares += B.What == Use::Square ? 1 : 0;
				Count.Schools += B.What == Use::School ? 1 : 0;
				Count.Factories += B.What == Use::Works ? 1 : 0;
				double BE = 0.0, BN = 0.0;
				Bend(B.E, B.N, BE, BN, nullptr);
				const double E = 2.0 * B.E - BE, N = 2.0 * B.N - BN, Reach = 0.6 * std::hypot(B.Long, B.Deep) + 25.0;
				for (size_t Z = 0; Z < Tn.Zones.size(); ++Z)
				{
					const Zone& Of = Tn.Zones[Z];
					const bool bOwn = Of.Kind == Ground::Old || Of.Kind == Ground::Block || Of.Kind == Ground::Terrace || Of.Kind == Ground::Villa || Of.Kind == Ground::Basin;
					if (!bOwn && E > Of.MinE - Reach && E < Of.MaxE + Reach && N > Of.MinN - Reach && N < Of.MaxN + Reach)
					{
						StreetsBy[K].push_back(static_cast<int>(Z));
					}
				}
				if (B.What != Use::Square || B.Room < 19.0 || Unit(B.H, 5) > 0.75)
				{
					continue;
				}
				bool bAlone = OutOf(Tn, E, N) < 1.0;
				for (const Zone& Z : Tn.Zones)
				{
					bAlone = bAlone && !Z.Holds(E, N);
				}
				for (const Pt& C : Churches)
				{
					bAlone = bAlone && std::hypot(C.first - E, C.second - N) > 420.0;
				}
				// (nothing of her in the river, on the rails or on a main road: her tower stands 24 m west of the middle)
				for (double Off = -36.0; bAlone && Off <= 24.0; Off += 12.0)
				{
					const Pt On = ToBoard(E + Off, N);
					Near Nr;
					L.Query(On.first, On.second, Nr);
					bAlone = Shore.At(On.first, On.second) > 14.0;
					for (size_t C = 0; C < std::size(Nr.S); ++C)
					{
						bAlone = bAlone && !(Nr.S[C] && Nr.D[C] < Nr.Half[C] + 14.0);
					}
				}
				if (bAlone)
				{
					Churches.push_back({ E, N });
					const Pt At = ToBoard(E - 24.0, N); // (its nave runs 42 m east from its tower)
					Spires.push_back({ At.first, At.second, 45.0 + 30.0 * Unit(B.H, 6), true });
				}
			}
		}

		const AirTownPlan::Block* BlockAt(double E, double N, Memo* Kept) const
		{
			double WE = 0.0, WN = 0.0;
			Bend(E, N, WE, WN, Kept);
			const Cell C = Voronoi(WE / QuarterSize, WN / QuarterSize, Seed ^ 0xD2, 0.7, Kept);
			return Streets.At(C.IX, C.IY, WE, WN);
		}

		// ---- What the blocks are painted with

		/** Trees over what lies there: Share of the places they could stand at have one, Every metres apart. Each its own crown, its
		 * sunny side lighter; where a texel holds many, their mean. */
		Ink Trees(const Ink& Under, double E, double N, double T, double Share, double Every, double High, uint64_t Salt) const
		{
			const double Seen = Shows(Every, T);
			// (nobody planted them in rows: the ground they are counted on is pulled this way and that)
			const double PullE = Seen > 0.0 ? 0.55 * Every * Noise(E / (2.6 * Every), N / (2.6 * Every), Seed ^ 0x201A) : 0.0;
			const double PullN = Seen > 0.0 ? 0.55 * Every * Noise(E / (2.6 * Every), N / (2.6 * Every), Seed ^ 0x201B) : 0.0;
			const double TE = E + PullE, TN = N + PullN;
			const double CE = (TE * 0.8660254 - TN * 0.5) / Every, CN = (TE * 0.5 + TN * 0.8660254) / Every;
			const double FE = std::floor(CE), FN = std::floor(CN);
			Ink Out = Under;
			if (Seen > 0.0)
			{
				const uint64_t H = Hash(static_cast<int64_t>(FE), static_cast<int64_t>(FN), Seed ^ Salt ^ 0x7EE);
				if (Unit(H, 3) < Share)
				{
					const double R = 0.29 + 0.23 * std::sqrt(Unit(H, 4));
					const double DE = CE - FE - 0.5 - std::max(0.0, 0.5 - R) * (2.0 * Unit(H, 5) - 1.0), DN = CN - FN - 0.5 - std::max(0.0, 0.5 - R) * (2.0 * Unit(H, 6) - 1.0);
					const double D = std::sqrt(DE * DE + DN * DN);
					if (D < R + 0.5 * T / Every)
					{
						// (turned back from the trees' own rows to the compass, then to the board)
						const double OE = DE * 0.8660254 + DN * 0.5, ON = -DE * 0.5 + DN * 0.8660254;
						const double Toward = ((OE * EX + ON * NX) * SunDX + (OE * EY + ON * NY) * SunDY) / R;
						const Ink Crown = Vary(Unit(H, 7) < 0.1 ? Sea4.Conifer : Sea4.Broadleaf, H, 0.14, 0.04);
						const double Up = TreeHigh(High * (0.75 + 0.5 * Unit(H, 8))) * (0.55 + 0.45 * Clamp01(1.0 - D / R));
						Out = Over(Out, Tall(Bright(Crown, 0.94 + 0.24 * Toward), Up), Clamp01((R - D) * Every / std::max(1.0, T) + 0.5) * Seen);
					}
				}
			}
			if (Seen < 1.0)
			{
				// (their shade lies between them: no shadow as fine as that is cast in so coarse a picture)
				Out = Over(Out, Tall(InShade(Bright(Over(Sea4.Broadleaf, Sea4.Conifer, 0.1), 0.92), Share), TreeHigh(High) * 0.7), std::min(1.0, Lerp(1.2, 0.9, SmoothStep(0.25, 1.4, TanSun)) * Share) * (1.0 - Seen));
			}
			return Out;
		}

		/** What a roof is covered with: red and brown tile for the most part, dark with soot, and slate, Grey its share of the quarter. */
		bool bAbroad = false; // the country is not northern Europe's (AirLandClimate)
		Ink RoofStuff(uint64_t H, double Grey) const
		{
			const double Pick = Unit(H, 1);
			if (bAbroad)
			{
				// (under another sky the town wears what that country's villages wear: grey tile in Japan, iron and palm in the south)
				return Vary(InkOf(Ly.Roofs[Pick < 0.55 ? 0 : Pick < 0.85 ? 1 : 2]), H, 0.13, 0.03);
			}
			const double Red = Pick < Grey ? 0.0 : (Pick - Grey) / std::max(0.01, 1.0 - Grey);
			const Ink Tile = Pick < Grey ? Rgb(80, 82, 86) : Red < 0.3 ? Rgb(108, 78, 64) : Red < 0.55 ? Rgb(94, 71, 61) : Red < 0.75 ? Rgb(116, 86, 70) : Red < 0.94 ? Rgb(88, 76, 68) : Rgb(108, 97, 85);
			return Vary(Tile, H, 0.13, 0.03);
		}

		/** A way on the compass turned to the board, and how squarely it looks at the sun (-1 to 1, along the ground). */
		double Sunward(double E, double N) const { return (E * EX + N * NX) * SunDX + (E * EY + N * NY) * SunDY; }

		/** A plot along a street: its own number, its street's, how far a point lies from its middle, and how wide it is. */
		struct PlotAt
		{
			uint64_t H = 0, HE = 0;
			double K = 0.0, FromMiddle = 0.0, Wide = 10.0, Mean = 10.0;
		};
		PlotAt PlotOf(const Frontage& Fr, uint64_t HBlock, const RowKind& Rw) const
		{
			PlotAt P_;
			P_.HE = Hash(static_cast<int64_t>(HBlock), static_cast<int64_t>(Fr.Id), Seed ^ 0x1E0);
			P_.Mean = Rw.Wide * (0.85 + 0.35 * Unit(P_.HE, 1));
			const double At = Fr.Along + P_.Mean * Unit(P_.HE, 2);
			auto Edge = [&](double K) { return (K + Rw.Odd * (Unit(Hash(static_cast<int64_t>(P_.HE), static_cast<int64_t>(K), 0x1E1)) - 0.5)) * P_.Mean; };
			double K = std::floor(At / P_.Mean), Lo = Edge(K), Hi = Edge(K + 1.0);
			if (At < Lo)
			{
				K -= 1.0;
				Hi = Lo;
				Lo = Edge(K);
			}
			else if (At >= Hi)
			{
				K += 1.0;
				Lo = Hi;
				Hi = Edge(K + 1.0);
			}
			P_.K = K;
			P_.H = Hash(static_cast<int64_t>(P_.HE), static_cast<int64_t>(K), 0x1E2);
			P_.FromMiddle = At - 0.5 * (Lo + Hi);
			P_.Wide = Hi - Lo;
			return P_;
		}

		/** The houses along a street: each on its plot, built in groups of one builder's, its roof lit by the way it falls. Grey: the
		 * share of slate in the quarter. */
		Ink HousesOn(const Ink& Under, const Frontage& Fr, const PlotAt& On, const RowKind& Rw, double T, double Tone, double Grey) const
		{
			const uint64_t Plot = On.H, HE = On.HE;
			const double K = On.K, FromMiddle = On.FromMiddle, Wide = On.Wide, W = On.Mean;
			if (Fr.In > Rw.Set * 1.4 + Rw.Deep * 1.35 + T || !Fr.bHouses)
			{
				return Under;
			}
			// (a builder's group: some four to nine houses of one height, one depth, one roof)
			const uint64_t HG = Hash(static_cast<int64_t>(HE), static_cast<int64_t>(std::floor(K / (4.0 + std::floor(5.0 * Unit(HE, 3))))), 0x1E3);
			if (Unit(Plot, 1) < Rw.Missing)
			{
				return Under;
			}
			const double Deep = Rw.Deep * (0.82 + 0.4 * Unit(HG, 1)), Set = Rw.Set * (0.7 + 0.6 * Unit(HG, 2));
			// (from far off a row of narrow houses is one band of roofs: none of its own width can be told)
			const double Told = Shows(W, T);
			const double HalfW = 0.5 * (Wide - Rw.Gap) + (Told < 0.35 && Rw.Gap <= 0.0 ? W : 0.0);
			const double Back = Fr.In - Set - 0.5 * Deep; // (behind the ridge, + toward the yard)
			const double BoxW = std::fabs(FromMiddle) - HalfW, BoxD = std::fabs(Back) - 0.5 * Deep;
			const double Box = std::max(BoxW, BoxD);
			const double Share = Clamp01(0.5 - Box / std::max(1.0, T));
			if (Share <= 0.0)
			{
				return Under;
			}
			// The roof: its ridge along the street, or its gable to it, or falling away on all sides, or flat.
			const double AlongE = -Fr.IntoN, AlongN = Fr.IntoE;
			const double Shape = Unit(HG, 3);
			double DownE = 0.0, DownN = 0.0, FromRidge = 1.0;
			const bool bFlat = Shape > 0.93 && Rw.Gap <= 0.0 && Rw.Wide > 12.0;
			const bool bGable = Unit(Plot, 2) < Rw.Gable;
			const double RW = std::fabs(FromMiddle) / std::max(1.0, HalfW), RD = std::fabs(Back) / (0.5 * Deep);
			if (!bFlat)
			{
				const bool bSide = Rw.bHipped ? RW * HalfW - HalfW > RD * 0.5 * Deep - 0.5 * Deep : bGable;
				const double Sign = bSide ? (FromMiddle > 0.0 ? 1.0 : -1.0) : (Back > 0.0 ? 1.0 : -1.0);
				DownE = Sign * (bSide ? AlongE : Fr.IntoE);
				DownN = Sign * (bSide ? AlongN : Fr.IntoN);
				FromRidge = std::min(1.0, bSide ? RW : RD);
			}
			const Ink Own = RoofStuff(Unit(Plot, 3) < 0.7 ? HG : Plot, Grey);
			const Ink Tile = bFlat ? Vary(Rgb(92, 90, 86), HG, 0.12, 0.03) : Over(RoofStuff(HG, Grey), Own, Told);
			const double Lit = 1.0 + 0.27 * Sunward(DownE, DownN) * Shows(0.5 * Deep, T);
			const double Up = Rw.High * (0.8 + 0.45 * Unit(HG, 4)) * (0.95 + 0.1 * Unit(Plot, 4)) + (bFlat ? 0.0 : Rw.Rise * (1.0 - FromRidge));
			return Over(Under, Tall(Bright(Tile, Lit * Tone * (1.0 + 0.16 * Told * (Unit(Plot, 5) - 0.5))), Up), Share);
		}

		/** The ground behind a house: a strip of its own as wide as its plot, dug, grown over or paved. */
		Ink GardenOf(uint64_t Plot, double FromMiddle, double Wide, double T, double Tone, double Paved) const
		{
			const double Pick = Unit(Plot, 11), Told = Shows(Wide, T);
			const Ink Mean = Over(Over(Sea4.Garden, Rgb(86, 80, 68), 0.4), Rgb(92, 89, 83), Paved);
			const Ink Own = Pick < Paved ? Rgb(94, 90, 84) : Pick < Paved + (1.0 - Paved) * 0.36 ? Sea4.Garden : Pick < Paved + (1.0 - Paved) * 0.62 ? Bright(Sea4.Grass, 0.84)
				: Pick < Paved + (1.0 - Paved) * 0.86 ? Over(Sea4.Garden, Sea4.Plough, 0.65) : Bright(Sea4.Hedge, 1.05);
			Ink Out = Over(Mean, Vary(Own, Plot, 0.09, 0.03), 0.75 * Told);
			// (the fence or hedge between two)
			Out = Over(Out, Tall(Bright(Sea4.Hedge, 1.1), 1.5), 0.5 * Told * Cover(0.5 * Wide - std::fabs(FromMiddle), 0.5, T));
			return Bright(Out, Tone);
		}

		/** A street: the carriageway, its paved footways, and on a wide one a row of trees down each side. */
		Ink StreetAt(const Frontage& By, double T, double Tone) const
		{
			const uint64_t H = Mix(By.Id ^ 0x57BEEull);
			Ink Out = Vary(By.Half > 7.0 ? Rgb(97, 95, 92) : Rgb(88, 85, 80), H, 0.08, 0.02);
			Out = Over(Out, Rgb(122, 118, 110), 0.75 * LineCover(std::fabs(By.In + 1.3), 1.3, T) * (By.Half > 3.4 ? 1.0 : 0.0));
			if (By.Half > 7.0 && Unit(H, 3) < 0.8)
			{
				const double Every = 9.5, K = std::floor(By.Along / Every);
				const uint64_t HT = Hash(static_cast<int64_t>(H), static_cast<int64_t>(K), 0x1E4);
				const double R = 2.6 + 1.3 * Unit(HT, 1), DA = By.Along - (K + 0.5) * Every - 1.2 * (Unit(HT, 2) - 0.5), DI = By.In + 3.6;
				const double Seen = Shows(Every, T);
				if (Unit(HT, 3) < 0.9)
				{
					const double D = std::hypot(DA, DI);
					const double Toward = (DI * Sunward(By.IntoE, By.IntoN) + DA * Sunward(-By.IntoN, By.IntoE)) / R;
					Out = Over(Out, Tall(Bright(Vary(Sea4.Broadleaf, HT, 0.12, 0.03), 0.94 + 0.2 * Toward), TreeHigh(12.0) * (0.6 + 0.4 * Clamp01(1.0 - D / R))), Seen * Clamp01((R - D) / std::max(1.0, T) + 0.5));
				}
				Out = Over(Out, Tall(Bright(Sea4.Broadleaf, 0.92), TreeHigh(9.0)), (1.0 - Seen) * 0.8 * LineCover(std::fabs(DI), 3.0, T));
			}
			return Bright(Out, Lerp(1.0, Tone, 0.5));
		}

		/** Works: halls of every size side by side in their yard, coal, sidings, a chimney or two. X along the block and Y across it
		 * from its middle, In from the nearest street's edge. */
		Ink WorksOn(const AirTownPlan::Block& B, double X, double Y, double In, double E, double N, double T, double Tone) const
		{
			const double NXs = std::max(1.0, std::round(B.Long / (48.0 + 60.0 * Unit(B.H, 21)))), NYs = std::max(1.0, std::round(B.Deep / (40.0 + 34.0 * Unit(B.H, 22))));
			const double A = B.Long / NXs, D = B.Deep / NYs;
			const double IX = std::floor(X / A + 0.5 * NXs), IY = std::floor(Y / D + 0.5 * NYs);
			const double FX = X + 0.5 * B.Long - (IX + 0.5) * A, FY = Y + 0.5 * B.Deep - (IY + 0.5) * D;
			const uint64_t H = Hash3(static_cast<int64_t>(B.H), static_cast<int64_t>(IX), static_cast<int64_t>(IY), Seed ^ 0x1E5);
			Ink Out = Vary(Rgb(102, 96, 88), B.H, 0.08, 0.03);
			Out = Over(Out, Rgb(74, 70, 66), 0.5 * SmoothStep(-0.1, 0.5, Noise(E / 24.0, N / 24.0, B.H)));
			const double Pick = Unit(H, 1), Reach = std::max(1.0, T);
			const double Wx = 0.5 * A * (0.62 + 0.33 * Unit(H, 2)), Wy = 0.5 * D * (0.6 + 0.34 * Unit(H, 3));
			const double Ox = (0.5 * A - Wx) * (2.0 * Unit(H, 4) - 1.0) * 0.9, Oy = (0.5 * D - Wy) * (2.0 * Unit(H, 5) - 1.0) * 0.9;
			const double Box = std::max({ std::fabs(FX - Ox) - Wx, std::fabs(FY - Oy) - Wy, 3.0 - In });
			if (Pick < 0.76)
			{
				const double Kind = Unit(H, 6);
				Ink Hall = Kind < 0.3 ? Rgb(74, 74, 76) : Kind < 0.55 ? Rgb(92, 91, 90) : Kind < 0.72 ? Rgb(106, 84, 72) : Kind < 0.88 ? Rgb(122, 119, 112) : Rgb(88, 74, 66);
				Hall = Vary(Hall, H, 0.1, 0.03);
				double Up = 8.0 + 9.0 * Unit(H, 7);
				if (Kind >= 0.3 && Kind < 0.55)
				{
					// (saw-tooth: the glass faces one way, so stripes of light and dark across the hall)
					Hall = Bright(Hall, 1.0 + 0.24 * Shows(8.0, T) * (std::fmod(FX + 800.0, 8.0) < 2.8 ? 1.0 : -0.35));
				}
				else if (Kind >= 0.55)
				{
					// (bays side by side, each with its own ridge)
					const double Bay = 13.0 + 7.0 * Unit(H, 8), FB = std::fmod(FY + 40.0 * Bay, Bay) - 0.5 * Bay;
					const double Sign = FB > 0.0 ? 1.0 : -1.0;
					Hall = Bright(Hall, 1.0 + 0.22 * Shows(0.5 * Bay, T) * Sunward(-B.AlongN * Sign, B.AlongE * Sign));
					Up += 2.5 * (1.0 - std::fabs(FB) / (0.5 * Bay));
				}
				Out = Over(Out, Tall(Hall, Up), Clamp01(0.5 - Box / Reach));
			}
			else if (Pick < 0.86)
			{
				Out = Over(Out, Tall(Rgb(48, 46, 46), 5.0), SmoothStep(-0.1, 0.25, Noise(E / 20.0, N / 20.0, H)) * Clamp01(-Box / 5.0));
			}
			// (a siding between two rows of halls)
			if (Unit(B.H, 23) < 0.6)
			{
				Out = Over(Out, Tall(Rgb(66, 62, 59), 0.0), 0.7 * Cover(0.5 * D - std::fabs(FY), 1.6, T) * (In > 1.0 ? 1.0 : 0.0));
			}
			// (chimneys: one to three, each by a corner of a hall)
			const int Many = 1 + static_cast<int>(2.4 * Unit(B.H, 24));
			for (int K = 0; K < Many && T < 6.0; ++K)
			{
				const double CX = (Unit(B.H, 30 + K) - 0.5) * 0.7 * B.Long, CY = (Unit(B.H, 40 + K) - 0.5) * 0.6 * B.Deep;
				const double R = std::hypot(X - CX, Y - CY) - 2.6;
				if (R < 0.5 * T && In > 4.0)
				{
					Out = Over(Out, Rgb(112, 84, 72), Clamp01(0.5 - R / Reach));
					Out.H = static_cast<float>(34.0 + 26.0 * Unit(B.H, 50 + K));
				}
			}
			return Bright(Out, Tone);
		}

		/** A park of the town: lawns, paths, old trees standing close here and far apart there. */
		Ink GardensAt(double E, double N, double T, bool bGraves) const
		{
			Ink Out = Bright(Vary(bGraves ? Rgb(84, 88, 72) : Sea4.Grass, 7, 0.0, 0.0), 1.0 + 0.07 * Noise(E / 55.0, N / 55.0, Seed ^ 0xEF));
			const double Open = Fbm(E / 300.0, N / 300.0, Seed ^ 0xE9, 3) + 0.35 * Noise(E / 60.0, N / 60.0, Seed ^ 0xED);
			const double Path = std::fabs(Fbm(E / 260.0, N / 260.0, Seed ^ 0xEB, 2)) * 260.0;
			Out = Over(Out, Rgb(128, 121, 106), Cover(Path, 2.0, T) * 0.75);
			if (bGraves)
			{
				const double G = std::min(std::fabs(std::fmod(std::fabs(E), 45.0) - 22.5), std::fabs(std::fmod(std::fabs(N), 45.0) - 22.5));
				Out = Over(Out, Rgb(118, 114, 102), Cover(22.5 - G, 1.3, T) * 0.7);
			}
			const double Share = Lerp(0.93, 0.05, SmoothStep(-0.2, 0.34, Open)) * (bGraves ? 0.7 : 1.0) * (Path < 3.0 ? 0.35 : 1.0);
			return Trees(Out, E, N, T, Share, 10.5, 17.0, 0x1E6);
		}

		/** Open meadows by the river inside the town: wet grass between ditches, willows along them. */
		Ink MeadowAt(double E, double N, double T) const
		{
			const double Damp = Fbm(E / 260.0, N / 260.0, Seed ^ 0x1F0, 3);
			Ink Out = Bright(Over(Sea4.Grass, Sea4.WetPasture, 0.5 + 0.5 * SmoothStep(-0.3, 0.3, Damp)), 1.0 + 0.09 * Noise(E / 75.0, N / 75.0, Seed ^ 0x1F1));
			// (ditches, a little bent, some 70 m apart; every third or fourth with a row of willows)
			const double V = N * 0.92 - E * 0.39 + 14.0 * Noise(E / 210.0, N / 210.0, Seed ^ 0x1F2), Every = 68.0;
			const double K = std::floor(V / Every), Off = std::fabs(V - (K + 0.5) * Every);
			Out = Over(Out, Vary(Sea4.WetPasture, Hash(static_cast<int64_t>(K), 3, Seed ^ 0x1F3), 0.1, 0.03), 0.35);
			Out = Over(Out, Rgb(58, 64, 60), 0.75 * LineCover(0.5 * Every - Off, 1.1, T));
			const double Path = std::fabs(Noise(E / 330.0, N / 330.0, Seed ^ 0x1F4)) * 330.0 * 0.6;
			Out = Over(Out, Rgb(118, 109, 92), 0.6 * LineCover(Path, 1.6, T));
			const bool bRow = Unit(Hash(static_cast<int64_t>(std::floor(V / Every + 0.5)), 5, Seed ^ 0x1F5)) < 0.3;
			return Trees(Out, E, N, T, bRow && 0.5 * Every - Off < 6.0 ? 0.6 : 0.5 * SmoothStep(0.3, 0.55, Fbm(E / 150.0, N / 150.0, Seed ^ 0x1F6, 2)), 8.0, 9.0, 0x1F7);
		}

		/** The way from a point inside a zone to its nearest edge, metres. */
		static double FromEdge(const Zone& Z, double E, double N)
		{
			double Best = Far;
			for (size_t K = 0, Many = Z.Poly.size(); K < Many; ++K)
			{
				const Pt& A = Z.Poly[K];
				const Pt& B = Z.Poly[(K + 1) % Many];
				const double DE = B.first - A.first, DN = B.second - A.second, Len2 = std::max(0.01, DE * DE + DN * DN);
				const double S = Clamp01(((E - A.first) * DE + (N - A.second) * DN) / Len2);
				Best = std::min(Best, std::hypot(E - A.first - DE * S, N - A.second - DN * S));
			}
			return Best;
		}

		/** An airfield: worn grass in patches, a runway of pale concrete, the track round it, its hangars side by side at one end. */
		Ink LandingGround(const Zone& Z, double E, double N, double T) const
		{
			const double CE = 0.5 * (Z.MinE + Z.MaxE), CN = 0.5 * (Z.MinN + Z.MaxN), Reach = std::max(1.0, T);
			const double Lie = std::atan2(Z.MaxN - Z.MinN, Z.MaxE - Z.MinE), CA = std::cos(Lie), SA = std::sin(Lie);
			const double U = (E - CE) * CA + (N - CN) * SA, V = -(E - CE) * SA + (N - CN) * CA;
			const double In = FromEdge(Z, E, N);
			const double Patch = Fbm(E / 190.0, N / 190.0, Seed ^ 0x200, 3);
			Ink Out = Bright(Over(Sea4.Grass, Sea4.WetPasture, 0.45 * SmoothStep(-0.25, 0.25, Patch)), 1.0 + 0.06 * Noise(E / 38.0, N / 38.0, Seed ^ 0x201));
			// (worn to bare earth where the aircraft turn and stand)
			Out = Over(Out, Rgb(112, 104, 86), 0.55 * SmoothStep(0.16, 0.42, Fbm(E / 120.0, N / 120.0, Seed ^ 0x202, 3)) + 0.3 * SmoothStep(150.0, 60.0, In));
			const Ink Concrete = Vary(Rgb(134, 131, 123), Hash(static_cast<int64_t>(std::floor(U / 28.0)), 1, Seed ^ 0x203), 0.05, 0.01);
			const double Runway = std::max(std::fabs(V) - 24.0, 60.0 - In);
			Out = Over(Out, Concrete, 0.9 * Clamp01(0.5 - Runway / Reach));
			Out = Over(Out, Rgb(120, 116, 106), 0.85 * Cover(std::fabs(In - 48.0), 7.0, T));
			// (the hangars along the track on the long side, a paved apron before them)
			const double Row_ = std::remainder(U, 74.0), Off = In - 16.0;
			if (std::fabs(U) < 260.0 && V < 0.0)
			{
				Out = Over(Out, Rgb(124, 121, 113), 0.8 * Clamp01(0.5 - (std::fabs(In - 38.0) - 14.0) / Reach));
				Out = Roof(Out, std::max(std::fabs(Row_) - 25.0, std::fabs(Off) - 14.0), Row_, CA, SA, Vary(Rgb(84, 88, 80), Hash(static_cast<int64_t>(std::floor(U / 74.0 + 0.5)), 2, Seed ^ 0x204), 0.12, 0.04), 12.0, T);
			}
			return Out;
		}

		/** The railway station: tracks between platforms from end to end, their roofs, and the great shed over the middle. */
		Ink StationAt(const Zone& Z, double E, double N, double T) const
		{
			const double U = (E - Z.AE) * Z.AxisE + (N - Z.AN) * Z.AxisN, V = -(E - Z.AE) * Z.AxisN + (N - Z.AN) * Z.AxisE;
			const double Full = std::hypot(Z.BE - Z.AE, Z.BN - Z.AN), Mid = U - 0.5 * Full, Reach = std::max(1.0, T);
			Ink Out = Yard(Z, E, N, T);
			const double Every = 24.0, FV = std::fabs(std::remainder(V, Every)); // (a platform every 24 m, two tracks between)
			const double Platform = std::max(FV - 5.0, std::fabs(Mid) - 0.44 * Full);
			Out = Over(Out, Tall(Rgb(126, 122, 114), 1.0), Clamp01(0.5 - Platform / Reach));
			const double Roof_ = std::max(FV - 4.2, std::fabs(Mid) - 0.33 * Full);
			Out = Over(Out, Tall(Bright(Rgb(86, 84, 82), 1.0 + 0.1 * Shows(4.0, T) * (std::remainder(V, Every) > 0.0 ? 1.0 : -1.0)), 5.0), Clamp01(0.5 - Roof_ / Reach));
			// (the shed: two arches of iron and sooty glass side by side, a rib every 9 m)
			const double Shed = std::max(std::fabs(Mid) - std::min(85.0, 0.16 * Full), std::fabs(V) - 0.9 * Z.Half);
			if (Shed < 0.5 * Reach)
			{
				const double Arch = 0.9 * Z.Half, FA = std::fabs(V) - 0.5 * Arch, Bow = Clamp01(1.0 - 4.0 * FA * FA / (Arch * Arch));
				const double Sign = FA * (V > 0.0 ? 1.0 : -1.0) > 0.0 ? 1.0 : -1.0;
				const double Lit = 1.0 + 0.24 * (1.0 - Bow) * Sunward(-Z.AxisN * Sign, Z.AxisE * Sign);
				Ink Glass = Over(Rgb(92, 97, 99), Rgb(66, 66, 67), Shows(9.0, T) * Cover(std::fabs(std::remainder(Mid, 9.0)), 0.8, T));
				Glass = Over(Glass, Rgb(74, 74, 74), Cover(std::fabs(FA), 2.2, T) * 0.7);
				Out = Over(Out, Tall(Bright(Glass, Lit), 11.0 + 13.0 * std::sqrt(Bow)), Clamp01(0.5 - Shed / Reach));
			}
			return Out;
		}

		// ---- A point of the town

		/** The nearer of the zones' edges a block has by it: a park, a works, a railway yard has a street along it. */
		bool EdgeOfZones(const Town& Tn, const std::vector<int>& By, double E, double N, Frontage& Out) const
		{
			bool bAny = false;
			for (const int Which : By)
			{
				const Zone& Z = Tn.Zones[static_cast<size_t>(Which)];
				if (E < Z.MinE - 45.0 || E > Z.MaxE + 45.0 || N < Z.MinN - 45.0 || N > Z.MaxN + 45.0)
				{
					continue;
				}
				double Along = 0.0;
				for (size_t K = 0, Many = Z.Poly.size(); K < Many; ++K)
				{
					const Pt& A = Z.Poly[K];
					const Pt& B = Z.Poly[(K + 1) % Many];
					const double DE = B.first - A.first, DN = B.second - A.second, Len = std::max(0.01, std::hypot(DE, DN));
					const double S = std::clamp(((E - A.first) * DE + (N - A.second) * DN) / Len, 0.0, Len);
					const double PE = E - A.first - DE / Len * S, PN = N - A.second - DN / Len * S, D = std::hypot(PE, PN);
					const double Half = 5.5;
					if (D - 2.0 * Half < Out.In)
					{
						Out.In = D - 2.0 * Half;
						Out.Half = Half;
						Out.Along = Along + S;
						Out.IntoE = PE / std::max(0.01, D);
						Out.IntoN = PN / std::max(0.01, D);
						Out.Id = 0x20000ull + static_cast<uint64_t>(Which) * 64u + K;
						Out.bHouses = Z.Kind != Ground::Yard && Z.Kind != Ground::Works;
						bAny = true;
					}
					Along += Len;
				}
			}
			return bAny;
		}

		/** The town at a point on its own streets. bForced: a zone of the plan says What stands here, whatever the block says.
		 * False: the country. */
		bool OnStreets(const Town& Tn, double E, double N, double T, const Near& Nr, Ink& Out, Memo* Kept, bool bForced = false, Use Forced = Use::Works) const
		{
			double WE = 0.0, WN = 0.0;
			Bend(E, N, WE, WN, Kept);
			const Cell C = Voronoi(WE / QuarterSize, WN / QuarterSize, Seed ^ 0xD2, 0.7, Kept);
			const AirTownPlan::Block* Here = Streets.At(C.IX, C.IY, WE, WN);
			if (!Here)
			{
				return false;
			}
			const AirTownPlan::Block& B = *Here;
			const Use What = bForced ? Forced : B.What;
			const RowKind Rw = RowOf(What);
			const double Take = Rw.Set + Rw.Deep * 1.1;

			// The streets round it. Close: the nearest one's edge; Fronts: the one the house here looks at (at a corner, the wider).
			Frontage Close, Fronts;
			bool bFronts = false;
			const auto Look = [&](const Frontage& F)
			{
				if (F.In < Close.In)
				{
					Close = F;
				}
				if (!bFronts && F.In < Take)
				{
					Fronts = F;
					bFronts = true;
				}
			};
			if (T < 40.0 && !bForced)
			{
				if (Nr.S[1] && Nr.D[1] < Nr.Half[1] + 60.0 && Tn.CoreReach(E, N) > Tn.CoreR - 25.0) // (inside the walls the old lanes go on)
				{
					Frontage F;
					const double Sign = Nr.Side[1] > 0.0 ? 1.0 : -1.0, BX = -Nr.DirY[1] * Sign, BY = Nr.DirX[1] * Sign;
					F.In = Nr.D[1] - Nr.Half[1] - 4.4;
					F.Half = Nr.Half[1] + 4.4;
					F.Along = Nr.Along[1];
					F.IntoE = BX * EX + BY * EY;
					F.IntoN = BX * NX + BY * NY;
					F.Id = 0x10000ull + static_cast<uint64_t>(Nr.S[1]->Line) * 2u + (Sign > 0.0 ? 1u : 0u);
					Look(F);
				}
				if (Nr.S[0] && Nr.D[0] < Nr.Half[0] + 80.0)
				{
					Frontage F;
					const double Sign = Nr.Side[0] > 0.0 ? 1.0 : -1.0, BX = -Nr.DirY[0] * Sign, BY = Nr.DirX[0] * Sign;
					F.In = Nr.D[0] - Nr.Half[0] - 24.0;
					F.Half = 8.0;
					F.Along = Nr.Along[0];
					F.IntoE = BX * EX + BY * EY;
					F.IntoN = BX * NX + BY * NY;
					F.Id = 0x11000ull + static_cast<uint64_t>(Nr.S[0]->Line) * 2u + (Sign > 0.0 ? 1u : 0u);
					Look(F);
				}
				const std::vector<int>& By = StreetsBy[static_cast<size_t>(Here - Streets.Blocks.data())];
				Frontage F;
				if (!By.empty() && EdgeOfZones(Tn, By, E, N, F))
				{
					Look(F);
				}
				if (Tn.bRampart)
				{
					// (the walk along the moat's far bank, and the lane inside the walls)
					const double R = Tn.CoreReach(E, N);
					if (R > Tn.RampartR - 200.0 && R < Tn.RampartR + 300.0 && (Tn.CoreSide == 0 || !Nr.S[0] || Nr.D[0] > 2500.0 || ((Nr.Side[0] > 0.0 ? 1 : -1) == Tn.CoreSide && Nr.S[0]->Line == Tn.CoreLine)))
					{
						const double DE = E - Tn.CoreE, DN = N - Tn.CoreN, D = std::max(1.0, std::hypot(DE, DN));
						const double U = DE * std::sin(Tn.CoreAxis) + DN * std::cos(Tn.CoreAxis), V = DE * std::cos(Tn.CoreAxis) - DN * std::sin(Tn.CoreAxis);
						const double Ang = std::atan2(V * Tn.CoreLong, U / Tn.CoreLong);
						const double Saw = std::fabs(std::fmod(Ang / (2.0 * Pi) * Tn.Bastions + 100.25, 1.0) - 0.5) * 2.0;
						const double Moat = Tn.RampartR + 35.0 + 120.0 * (1.0 - Saw);
						if (R > Tn.RampartR - 140.0 && R < Moat)
						{
							// (between the walls and the river, where no moat is dug: the walls' own park)
							Out = GardensAt(E, N, T, false);
							return true;
						}
						const bool bIn = R < Moat;
						Frontage M;
						M.In = bIn ? Tn.RampartR - 148.0 - R : (R - Moat - 26.0) * 0.8 - 15.0;
						M.Half = bIn ? 4.0 : 7.5;
						M.Along = Ang * Tn.RampartR;
						M.IntoE = (bIn ? -1.0 : 1.0) * DE / D;
						M.IntoN = (bIn ? -1.0 : 1.0) * DN / D;
						M.Id = bIn ? 0x12000ull : 0x12001ull;
						Look(M);
					}
				}
			}
			const AirTownPlan::Side* Nearest = nullptr;
			for (int K = 0; K < B.Sides; ++K)
			{
				const AirTownPlan::Side& S = Streets.AllSides[static_cast<size_t>(B.First + K)];
				Frontage F;
				F.Half = static_cast<double>(S.Half);
				F.In = S.NE * WE + S.NN * WN - S.C - F.Half;
				F.Along = -S.NN * WE + S.NE * WN;
				F.IntoE = S.NE;
				F.IntoN = S.NN;
				F.Id = Mix(static_cast<uint64_t>(std::llround(std::fabs(S.C) * 16.0)));
				if (F.In < Close.In)
				{
					Nearest = &S;
				}
				Look(F);
			}
			double Clear = Far; // (the railway: nothing stands on its bank)
			if (Nr.S[2])
			{
				Clear = Nr.D[2] - Nr.Half[2] - 9.0;
			}
			if (What == Use::Out)
			{
				// (the street along the last houses: its far half too, and nothing past it)
				if (Close.In >= 0.0 || !Nearest || T > 40.0)
				{
					return false;
				}
				const double Over_ = 2.0 * (Close.In + Close.Half) + 1.0;
				const double AE = WE - Nearest->NE * Over_, AN = WN - Nearest->NN * Over_;
				const Cell Across = Voronoi(AE / QuarterSize, AN / QuarterSize, Seed ^ 0xD2, 0.7, Kept);
				const AirTownPlan::Block* There = Streets.At(Across.IX, Across.IY, AE, AN);
				if (!There || There->What == Use::Out)
				{
					return false;
				}
				Out = StreetAt(Close, T, 1.0);
				return true;
			}

			// The quarter's own tone, and the block's: its age, its soot, its roofs' stuff.
			const uint64_t HQ = Hash(C.IX, C.IY, Seed ^ 0xD9);
			const double Tone = (0.86 + 0.2 * Unit(HQ, 1)) * (0.86 + 0.26 * Unit(B.H, 7));
			const double Grey = 0.04 + 0.42 * Unit(HQ, 2) * Unit(HQ, 2) + 0.16 * Unit(B.H, 8);
			const double X = (WE - B.E) * B.AlongE + (WN - B.N) * B.AlongN, Y = -(WE - B.E) * B.AlongN + (WN - B.N) * B.AlongE;
			const double Reach = std::max(1.0, T);
			// (a coarse picture casts no shadow as fine as a house's own on its garden, so it came out a little too light beside the
			// sharp one: measured, both painted over the same ground)
			// (a high sun lights the streets and yards that a coarse point counts as in the shade)
			const double Fine = 1.0 - 0.05 * SmoothStep(3.0, 8.0, T) + 0.085 * SmoothStep(3.0, 20.0, T) * SmoothStep(0.25, 1.4, TanSun);

			// A texel that holds much of a block sees its mean.
			const double Many = 1.0 - Shows(34.0, T);
			Ink Mean;
			if (Many > 0.0)
			{
				const double Built = What == Use::Old ? 0.72 : What == Use::Dense ? 0.52 : What == Use::Terrace ? 0.27 : What == Use::Villa ? 0.13 : What == Use::Works ? 0.5 : What == Use::School ? 0.2 : 0.0;
				const double Wood = What == Use::Green ? 0.55 : What == Use::Villa ? 0.3 : What == Use::Square ? 0.25 : What == Use::Allot ? 0.12 : 0.05;
				const Ink Ground = What == Use::Works || What == Use::Square || What == Use::School ? Rgb(108, 103, 95) : What == Use::Old ? Rgb(80, 76, 70)
					: What == Use::Green || What == Use::Sports || What == Use::Empty ? Sea4.Grass : What == Use::Allot ? Over(Sea4.Garden, Sea4.Plough, 0.5) : Over(Sea4.Garden, Rgb(86, 80, 68), 0.5);
				const double High = Rw.High * (What == Use::Works ? 0.7 : 1.0);
				Mean = Over(Over(Ground, Bright(Over(Sea4.Broadleaf, Sea4.Conifer, 0.15), 0.94), Wood), What == Use::Works ? Rgb(88, 84, 80) : Over(Rgb(100, 80, 69), Rgb(82, 84, 88), Grey), Built);
				Mean = Over(Mean, Rgb(92, 89, 85), What == Use::Old ? 0.1 : 0.16);
				Mean = Tall(InShade(Bright(Mean, 0.93 * Tone), Built > 0.0 ? 1.35 * Built * std::min(1.0, 0.4 * High / TanSun / 14.0) : 0.0), High * Built);
				if (Many >= 1.0)
				{
					Out = Mean;
					return true;
				}
			}

			if (Close.In < -0.5 * Reach)
			{
				Out = Bright(StreetAt(Close, T, Tone), Fine);
				Out = Many > 0.0 ? Over(Out, Mean, Many) : Out;
				return true;
			}
			switch (What)
			{
			case Use::Works:
				Out = WorksOn(B, X, Y, std::min(Close.In, Clear), E, N, T, Tone);
				break;
			case Use::Allot:
			{
				Out = Allotments(X + 4000.0 * Unit(B.H, 12), Y + 4000.0 * Unit(B.H, 13), T);
				Out = Over(Out, Tall(Over(Sea4.Garden, Sea4.Plough, 0.45), 1.0), 0.4);
				Out = Over(Out, Tall(Bright(Sea4.Hedge, 0.95), 3.0), 0.7 * Cover(Close.In - 1.0, 1.0, T));
				break;
			}
			case Use::Green:
				Out = Trees(GardensAt(E, N, T, false), E, N, T, 0.9 * SmoothStep(14.0, 6.0, Close.In), 9.5, 16.0, 0x1E7);
				break;
			case Use::Square:
			{
				// setts, a lawn in the middle of some, trees round its edge (the church, if it has one, is laid with the spires)
				Out = Vary(Rgb(128, 124, 115), B.H, 0.07, 0.02);
				if (Unit(B.H, 14) < 0.5)
				{
					Out = Over(Out, Sea4.Grass, 0.85 * Clamp01((Close.In - 11.0) / Reach + 0.5));
				}
				Out = Trees(Out, E, N, T, 0.8 * SmoothStep(1.5, 3.0, Close.In) * SmoothStep(13.0, 10.0, Close.In), 8.5, 13.0, 0x1E8);
				break;
			}
			case Use::School:
			{
				Out = Vary(Rgb(126, 118, 105), B.H, 0.06, 0.03);
				Out = Trees(Out, E, N, T, Close.In < 9.0 ? 0.55 : 0.06, 9.0, 13.0, 0x1E9);
				const double Half = std::min(0.34 * B.Long, 46.0), Wing = std::min(0.26 * B.Deep, 24.0), Thick = 6.6;
				const double Y0 = -0.5 * Wing;
				const double Main = std::max(std::fabs(X) - Half, std::fabs(Y - Y0) - Thick);
				const double Ends = std::max(std::fabs(std::fabs(X) - Half + Thick) - Thick, std::fabs(Y - Y0 - Wing) - Wing);
				const bool bMain = Main < Ends;
				const double Box = std::max(std::min(Main, Ends), 2.0 - std::min(Close.In, Clear));
				const double Side_ = bMain ? Y - Y0 : (std::fabs(X) - Half + Thick) * (X > 0.0 ? 1.0 : -1.0);
				Out = Roof(Out, Box, Side_, bMain ? -B.AlongN : B.AlongE, bMain ? B.AlongE : B.AlongN, Bright(RoofStuff(B.H, 0.4), Tone), 16.0, T);
				break;
			}
			case Use::Sports:
			{
				Out = Bright(Sea4.Grass, 0.96 + 0.06 * Noise(E / 30.0, N / 30.0, Seed ^ 0x1EA));
				const double Turn = std::min(0.5 * B.Deep - 15.0, 37.0), Straight = std::min(0.5 * B.Long - Turn - 13.0, 44.0);
				if (Turn > 20.0 && Straight > 10.0)
				{
					const double D = std::hypot(std::max(0.0, std::fabs(X) - Straight), Y) - Turn;
					Out = Over(Out, Bright(Over(Sea4.Grass, Sea4.WetPasture, 0.4), 1.08), Clamp01(0.5 - (D + 6.5) / Reach));
					Out = Over(Out, Rgb(126, 106, 92), Cover(std::fabs(D + 3.2), 3.2, T));
				}
				Out = Trees(Out, E, N, T, 0.75 * SmoothStep(11.0, 7.0, Close.In), 9.0, 14.0, 0x1EB);
				break;
			}
			case Use::Empty:
			{
				const double Worn = Fbm(E / 45.0, N / 45.0, Seed ^ 0x1EC, 2);
				Out = Over(Bright(Sea4.Grass, 0.94), Rgb(112, 101, 84), 0.8 * SmoothStep(0.0, 0.35, Worn));
				Out = Trees(Out, E, N, T, 0.08 + 0.2 * SmoothStep(8.0, 3.0, Close.In), 9.0, 9.0, 0x1ED);
				break;
			}
			default:
			{
				// Houses along the streets round it, and what lies behind them.
				const Frontage& Fr = bFronts ? Fronts : Close;
				const PlotAt On = PlotOf(Fr, B.H, Rw);
				const uint64_t Plot = On.H;
				const double FromMiddle = On.FromMiddle, Wide = On.Wide;
				const double Paved = What == Use::Old ? 0.85 : What == Use::Dense ? 0.3 + 0.55 * Unit(B.H, 9) : 0.07;
				const double Free = std::min(Close.In, Clear);
				Ink Behind = GardenOf(Plot, FromMiddle, Wide, T, Tone, Paved);
				const double Past = Fr.In - Rw.Set - Rw.Deep; // metres behind the houses
				if (What == Use::Dense || What == Use::Old)
				{
					// (the wings that run back from the front houses into the yard, and the sheds and workshops behind them)
					const double Run = (What == Use::Old ? 7.0 : 9.0) + 13.0 * Unit(Plot, 12);
					const double Side_ = (Unit(Plot, 13) < 0.5 ? -1.0 : 1.0) * (0.5 * Wide - 3.4);
					if (Past > -2.0 && Past < Run + T && Unit(Plot, 14) < (What == Use::Old ? 0.7 : 0.6) * Clamp01(Free / 4.0))
					{
						Behind = Roof(Behind, std::max(std::fabs(FromMiddle - Side_) - 3.4, Past - Run), FromMiddle - Side_, -Fr.IntoN, Fr.IntoE, Bright(RoofStuff(Plot ^ 3, Grey + 0.1), 0.93 * Tone), Rw.High * (0.55 + 0.3 * Unit(Plot, 15)), T);
					}
					const double SX = std::floor(X / 13.0), SY = std::floor(Y / 10.0);
					const uint64_t HS = Hash3(static_cast<int64_t>(B.H), static_cast<int64_t>(SX), static_cast<int64_t>(SY), Seed ^ 0x1EE);
					if (Past > 14.0 && Unit(HS, 1) < 0.5 * Unit(B.H, 10))
					{
						const double Shed = std::max(std::fabs(X - (SX + 0.5) * 13.0) - 4.0 - 2.5 * Unit(HS, 2), std::fabs(Y - (SY + 0.5) * 10.0) - 3.0 - 2.0 * Unit(HS, 3));
						Behind = Over(Behind, Tall(Bright(Vary(Unit(HS, 4) < 0.6 ? Rgb(78, 77, 77) : Rgb(98, 82, 72), HS, 0.12, 0.03), Tone), 3.5 + 5.0 * Unit(HS, 5)), Clamp01(0.5 - Shed / Reach));
					}
				}
				else if (What == Use::Terrace && Past > 12.0 + 4.0 * Unit(Plot, 12) && Past < 16.0 + 4.0 * Unit(Plot, 12) && std::fabs(FromMiddle) < 1.8)
				{
					Behind = Over(Behind, Tall(Rgb(76, 71, 66), 2.6), Shows(5.0, T)); // (a shed at the garden's end)
				}
				const double Leaf = What == Use::Old ? 0.05 : What == Use::Dense ? 0.3 * (1.0 - Paved) : What == Use::Terrace ? 0.2 : 0.5;
				if (Past > 1.5 || What == Use::Villa)
				{
					Behind = Trees(Behind, E, N, T, Leaf, What == Use::Villa ? 9.5 : 6.5, What == Use::Villa ? 14.0 : 7.0, 0x1EF);
				}
				Out = HousesOn(Behind, Fr, On, Rw, T, Tone, Grey);
				if (Clear < 2.0)
				{
					Out = Over(Out, Tall(Bright(Over(Sea4.Grass, Rgb(96, 88, 76), 0.6), Tone), 0.0), Clamp01((2.0 - Clear) / Reach));
				}
				break;
			}
			}
			// (the street's edge, softened over a texel)
			if (Close.In < 0.5 * Reach)
			{
				const Ink Way = StreetAt(Close, T, Tone);
				const double Share = Clamp01(0.5 - Close.In / Reach);
				const float Up = Share > 0.5 ? Way.H : Out.H;
				Out = Over(Out, Way, Share);
				Out.H = Up;
			}
			Out = Bright(Out, What == Use::Allot ? Fine * Fine : Fine);
			Out = Many > 0.0 ? Over(Out, Mean, Many) : Out;
			return true;
		}

		/** TownAt on the town's own streets. */
		bool TownOnStreets(double X, double Y, double T, const Near& Nr, Ink& Out, Memo* Kept) const
		{
			const Town& Tn = Towns.front();
			double E = 0.0, N = 0.0;
			ToCompass(X, Y, E, N);
			for (const Zone& Z : Tn.Zones)
			{
				if (Z.Inside(E, N) <= 0.0)
				{
					continue;
				}
				switch (Z.Kind)
				{
				case Ground::Yard: Out = Bright(Yard(Z, E, N, T), 1.0 - 0.1 * SmoothStep(3.0, 8.0, T)); return true;
				case Ground::Basin: Out = Basin(Z, E, N, T); return true;
				case Ground::Docks: Out = Docks(Tn, E, N, T); return true;
				case Ground::Works:
				case Ground::Shipyard:
					if (!OnStreets(Tn, E, N, T, Nr, Out, Kept, true, Use::Works))
					{
						Out = Works(SuperAt(Tn, E, N, Kept), E, N, T);
					}
					return true;
				case Ground::Allot:
					if (!OnStreets(Tn, E, N, T, Nr, Out, Kept, true, Use::Allot))
					{
						Out = Allotments(E, N, T);
					}
					return true;
				case Ground::Park: Out = GardensAt(E, N, T, false); return true;
				case Ground::Cemetery: Out = GardensAt(E, N, T, true); return true;
				case Ground::Airfield: Out = LandingGround(Z, E, N, T); return true;
				case Ground::Station: Out = StationAt(Z, E, N, T); return true;
				case Ground::Meadow:
					if ((Z.MaxE - Z.MinE) * (Z.MaxN - Z.MinN) > 8.0e6)
					{
						return false; // (the open country beside the town, with its fields)
					}
					Out = MeadowAt(E, N, T);
					return true;
				default: break; // (a quarter of houses: its blocks know)
				}
				break;
			}
			return OnStreets(Tn, E, N, T, Nr, Out, Kept);
		}
