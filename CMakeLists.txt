# The Beelzebub Pack as a CMake project (docs/modding.md): open this folder in Rider, CLion or VS Code, or build it with
#   cmake --preset default && cmake --build --preset default
# (or, without CMake: HellForge.Cli build-mod --mod <this folder>, or BUILD on the launcher's Mods page).
cmake_minimum_required(VERSION 3.25)
project(beelzebub_pack C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(beelzebub_pack src/beelzebub.c src/incendiary_gatling_barrage.c src/belt_fed_flak_cannon.c src/flak_sentry.c
    src/gas_sentry.c src/flame_mortar_sentry.c src/airburst_mortar_sentry.c src/sanitiser.c src/orbital_arc_barrage.c
    src/orbital_plasma_barrage.c src/pylon_launcher.c src/incinerator.c src/explosion_request.c
    src/flak_options.c src/flame_colour.c src/prism_exosuit.c src/rail_tank.c src/laser_tank.c src/hyperion_owner.c src/private_rows.c src/pickup_diag.c)
