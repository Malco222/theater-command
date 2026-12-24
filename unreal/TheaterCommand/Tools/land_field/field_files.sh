# The ground's own files: Battle/LandField and every look it lays (the houses, the steppe, each region, the city), for a
# cloud test's build. One list, so a look's new file reaches every test that lays the field at once (the playtest's
# TESTS-4, 15 December: Tools/land_live/setup.sh had not linked since LandField came to need LandScape and LandHouse).
# Usage: SRC=<Source/TheaterCommand>; . "$ROOT/Tools/land_field/field_files.sh"; then $LAND_FIELD_FILES in the build.
LAND_FIELD_FILES="$SRC/Battle/LandField.cpp $SRC/Battle/LandHouse.cpp $SRC/Battle/LandTree.cpp $SRC/Battle/LandGrass.cpp $SRC/Battle/LandTrench.cpp $SRC/Battle/LandRiver.cpp $SRC/Battle/LandSteppe.cpp $SRC/Battle/LandScape.cpp $SRC/Battle/LandDesert.cpp $SRC/Battle/LandMed.cpp $SRC/Battle/LandTropic.cpp $SRC/Battle/LandFarm.cpp $SRC/Battle/LandSnow.cpp $SRC/Battle/LandDry.cpp $SRC/Battle/LandAsia.cpp $SRC/Battle/LandAmerica.cpp $SRC/Battle/LandPlain.cpp $SRC/Battle/LandCity.cpp"
