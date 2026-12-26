# What the tools here are built from (sourced by run.sh and bake.sh): Build <main.cpp> <program>. Only what has changed since the
# last time is compiled again (make knows by the headers each file read).
UNITS=(SeaAboard SeaDamage SeaDirector SeaPlunge SeaSoak FleetSpray SeaShow SeaLiveEye SeaDeckEye ShipGuns SeaFeed AirFeed FreeEye SeaFreeEyeGlue ConvoyLooksCore Fates SeaAdmiral SeaAdmiralPaint LandTags SeaLive
  ShipDecks ShipGunMounts ShipFineCore ShipPaintCore LandJson ShipCrewCore ShipCrewStations ShipCrewMen ShipCrewFleet SeaRush SeaOpening SeaSailors LandMen LandHands LandTeamGun LandKit LandFeed)
STRICT="-Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"
Build()
{
  local O="$OUT/o" ONE MAIN
  mkdir -p "$O"
  MAIN="$O/$(basename "$1" .cpp).main.o"
  {
    printf 'FLAGS := -std=c++20 -O2 -MMD -MP -ffunction-sections -I%s -I%s\n%s: %s $(patsubst %%,%s/%%.o,%s TheaterFxCore)\n\tg++ $^ -lz -Wl,--gc-sections -o $@\n' \
      "$SRC" "$HERE" "$2" "$MAIN" "$O" "${UNITS[*]}"
    printf '%s: %s\n\tnice -n 10 g++ $(FLAGS) %s -c $< -o $@\n' "$MAIN" "$1" "$STRICT"
    printf '%s/TheaterFxCore.o: %s/Effects/TheaterFxCore.cpp\n\tnice -n 10 g++ $(FLAGS) -c $< -o $@\n' "$O" "$SRC"
    printf '%s/SeaAboard.o %s/SeaDamage.o %s/SeaDirector.o %s/SeaPlunge.o %s/SeaSoak.o %s/SeaRush.o %s/SeaOpening.o: FLAGS += %s\n' "$O" "$O" "$O" "$O" "$O" "$O" "$O" "$STRICT"
    printf '%s/%%.o: %s/Battle/%%.cpp\n\tnice -n 10 g++ $(FLAGS) -c $< -o $@\n' "$O" "$SRC"
    printf -- '-include %s/*.d\n' "$O"
  } > "$OUT/$(basename "$1" .cpp).mk"
  make -s -j "$(nproc)" -f "$OUT/$(basename "$1" .cpp).mk" "$2"
}
