cmake_minimum_required(VERSION 3.24)
project(Riverfold LANGUAGES C CXX)

option(RIVERFOLD_APP "Build the 3D game. Needs Windows and tools/setup.ps1" ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# The simulation has no graphics dependency, so tests run without a GPU.
add_library(riverfold_sim STATIC
    src/sim/aircraft.cpp
    src/sim/aircraft.h
    src/sim/aircraft_models.cpp
    src/sim/airport.cpp
    src/sim/airport.h
    src/sim/airport_layouts.cpp
    src/sim/alignment.cpp
    src/sim/alignment.h
    src/sim/bridge.cpp
    src/sim/bridge.h
    src/sim/calendar.h
    src/sim/cargo.cpp
    src/sim/cargo.h
    src/sim/cargo_income.cpp
    src/sim/cargo_income.h
    src/sim/dice.h
    src/sim/disaster.cpp
    src/sim/disaster.h
    src/sim/economy.cpp
    src/sim/economy.h
    src/sim/estate.cpp
    src/sim/finance.cpp
    src/sim/finance.h
    src/sim/fields.cpp
    src/sim/fleet.cpp
    src/sim/industry.cpp
    src/sim/industry.h
    src/sim/industry_sites.cpp
    src/sim/industry_sites.h
    src/sim/industry_types.h
    src/sim/land.cpp
    src/sim/land.h
    src/sim/movement.cpp
    src/sim/network.cpp
    src/sim/network.h
    src/sim/map_places.cpp
    src/sim/height_picture.cpp
    src/sim/height_picture.h
    src/sim/map_plan.cpp
    src/sim/map_plan.h
    src/sim/map_settings.h
    src/sim/news.cpp
    src/sim/news.h
    src/sim/orders.cpp
    src/sim/orders.h
    src/sim/operations.cpp
    src/sim/parallel.h
    src/sim/planner.cpp
    src/sim/planner.h
    src/sim/road.cpp
    src/sim/road.h
    src/sim/road_models.cpp
    src/sim/road_stop.cpp
    src/sim/road_vehicle.cpp
    src/sim/road_vehicle.h
    src/sim/save.cpp
    src/sim/save.h
    src/sim/save_mechanics.h
    src/sim/settings.cpp
    src/sim/ship.cpp
    src/sim/ship.h
    src/sim/ship_models.cpp
    src/sim/settings.h
    src/sim/subsidy.cpp
    src/sim/subsidy.h
    src/sim/terrain.cpp
    src/sim/terrain.h
    src/sim/town.cpp
    src/sim/town.h
    src/sim/town_builder.cpp
    src/sim/town_builder.h
    src/sim/town_commands.cpp
    src/sim/town_list.cpp
    src/sim/town_list.h
    src/sim/town_names.cpp
    src/sim/town_names.h
    src/sim/train.cpp
    src/sim/train.h
    src/sim/canal.cpp
    src/sim/dock.cpp
    src/sim/vehicle_life.cpp
    src/sim/vehicle_life.h
    src/sim/water.cpp
    src/sim/water.h
    src/sim/vehicle_models.cpp
    src/sim/vehicle_models.h
    src/sim/vec.cpp
    src/sim/vec.h
    src/sim/world.cpp
    src/sim/world.h
)
target_include_directories(riverfold_sim PUBLIC src)
# The library for JSON files that OpenTTD has too, under the MIT licence.
target_include_directories(riverfold_sim SYSTEM PRIVATE ../src/3rdparty)
find_package(Threads REQUIRED)
target_link_libraries(riverfold_sim PUBLIC Threads::Threads)
target_compile_features(riverfold_sim PUBLIC cxx_std_20)
if(MSVC)
    # /fp:precise keeps the simulation repeatable; /EHsc- matches the engine build.
    target_compile_options(riverfold_sim PRIVATE /W4 /wd4458 /fp:precise /utf-8)
else()
    target_compile_options(riverfold_sim PRIVATE -Wall -Wextra -ffp-contract=off)
endif()

# Games with several players. This has no graphics either.
add_library(riverfold_net STATIC
    src/net/bytes.h
    src/net/client.cpp
    src/net/client.h
    src/net/crypto.cpp
    src/net/crypto.h
    src/net/link.cpp
    src/net/link.h
    src/net/protocol.h
    src/net/server.cpp
    src/net/server.h
    src/net/tcp.cpp
    ../src/3rdparty/monocypher/monocypher.cpp
)
target_link_libraries(riverfold_net PUBLIC riverfold_sim)
if(MSVC)
    target_compile_options(riverfold_net PRIVATE /W4 /wd4458 /utf-8)
else()
    target_compile_options(riverfold_net PRIVATE -Wall -Wextra)
endif()
if(WIN32)
    target_link_libraries(riverfold_net PUBLIC ws2_32)
endif()

# A server without a screen: riverfold_server port=3969 width=8 password=secret
add_executable(riverfold_server tools/server.cpp)
target_link_libraries(riverfold_server PRIVATE riverfold_net)

# Prints a fingerprint of some games. tools/compare-compilers.sh compares two compilers with it.
add_executable(riverfold_fingerprints tools/fingerprints.cpp)
target_link_libraries(riverfold_fingerprints PRIVATE riverfold_net)

# Models of the game, made by rules. They need no engine either.
add_library(riverfold_art STATIC
    src/art/buildings.cpp
    src/art/homes.cpp
    src/art/houses.h
    src/art/industries.cpp
    src/art/industries.h
    src/art/parts.cpp
    src/art/parts.h
    src/art/trees.cpp
    src/art/trees.h
)
target_link_libraries(riverfold_art PUBLIC riverfold_sim)
if(MSVC)
    target_compile_options(riverfold_art PRIVATE /W4 /wd4458 /utf-8)
else()
    target_compile_options(riverfold_art PRIVATE -Wall -Wextra)
endif()

# Writes models for art/preview.py: riverfold_models FILE detail type:seed ...
add_executable(riverfold_models tools/export_models.cpp)
target_link_libraries(riverfold_models PRIVATE riverfold_art)

# Draws new maps as pictures: riverfold_map FILE.ppm seed=5 width=8
add_executable(riverfold_map tools/map_picture.cpp)
target_link_libraries(riverfold_map PRIVATE riverfold_sim)

enable_testing()
add_executable(riverfold_tests tests/art_tests.cpp tests/main.cpp tests/test.h tests/geometry_tests.cpp tests/map_tests.cpp tests/generation_tests.cpp tests/world_tests.cpp tests/income_tests.cpp tests/economy_tests.cpp tests/mechanics_tests.cpp tests/town_tests.cpp tests/traffic_tests.cpp tests/ship_tests.cpp tests/rail_tests.cpp tests/net_tests.cpp tests/aircraft_tests.cpp)
target_link_libraries(riverfold_tests PRIVATE riverfold_art riverfold_net)
target_compile_definitions(riverfold_tests PRIVATE TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/")

# The income test runs the original function, taken from the OpenTTD source in this repository.
set(economy_source "${CMAKE_CURRENT_SOURCE_DIR}/../src/economy.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${economy_source}")
file(READ "${economy_source}" economy_text)
string(REPLACE "\r\n" "\n" economy_text "${economy_text}")
string(FIND "${economy_text}" "\nMoney GetTransportedGoodsIncome(" income_start)
if(income_start EQUAL -1)
    message(FATAL_ERROR "GetTransportedGoodsIncome() was not found in ${economy_source}")
endif()
string(SUBSTRING "${economy_text}" ${income_start} -1 economy_text)
string(FIND "${economy_text}" "\n}\n" income_end)
math(EXPR income_end "${income_end} + 3")
string(SUBSTRING "${economy_text}" 0 ${income_end} economy_text)
file(CONFIGURE OUTPUT generated/openttd_income.inc CONTENT "${economy_text}" @ONLY)
target_include_directories(riverfold_tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
foreach(suite art geometry map generation world income economy level mechanics road town rail traffic net ship aircraft)
    add_test(NAME riverfold_${suite} COMMAND riverfold_tests ${suite})
endforeach()

if(RIVERFOLD_APP AND WIN32)
    set(engine_dir "${CMAKE_CURRENT_SOURCE_DIR}/external/WickedEngine")
    if(NOT EXISTS "${engine_dir}/WickedEngine/WickedEngine.h")
        message(FATAL_ERROR "Run tools/setup.ps1 first to fetch Wicked Engine, or configure with -DRIVERFOLD_APP=OFF.")
    endif()
    foreach(part EDITOR TESTS IMGUI_EXAMPLE WINDOWS_TEMPLATE)
        set(WICKED_${part} OFF CACHE BOOL "" FORCE)
    endforeach()
    add_subdirectory(external/WickedEngine EXCLUDE_FROM_ALL)

    add_executable(riverfold WIN32
        src/app/main.cpp
        src/app/playthrough.cpp
        src/app/game.cpp
        src/app/icons.cpp
        src/app/icons.h
        src/app/game.h
        src/app/meshes.cpp
        src/app/meshes.h
        src/app/mesh_tools.h
        src/app/town_meshes.cpp
        src/app/vehicle_meshes.cpp
        src/app/land_meshes.cpp
        src/app/windows.cpp
        src/app/online.cpp
        src/app/ui.h
        src/app/scenery.cpp
        src/app/tiles.cpp
        src/app/tiles.h
        src/app/scenery.h
    )
    target_link_libraries(riverfold PRIVATE riverfold_art riverfold_net WickedEngine dbghelp)
    target_compile_definitions(riverfold PRIVATE WIN32=1 _HAS_EXCEPTIONS=0 NOMINMAX
        RIVERFOLD_SHADER_SOURCE="${engine_dir}/WickedEngine/shaders/")
    target_compile_options(riverfold PRIVATE /W3 /utf-8 /bigobj)
    add_custom_command(TARGET riverfold POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${engine_dir}/WickedEngine/dxcompiler.dll" $<TARGET_FILE_DIR:riverfold>
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/textures" "$<TARGET_FILE_DIR:riverfold>/assets/textures")
endif()
