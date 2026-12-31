cmake_minimum_required(VERSION 3.20)
project(Tideward VERSION 1.20.0 LANGUAGES CXX)

find_package(SDL2 2.0.18 REQUIRED CONFIG)
add_executable(tideward WIN32
    src/main.cpp
    src/screens.cpp
    src/input.cpp
    src/smoke.cpp
    src/replay.cpp
    src/game.cpp
    src/routes.cpp
    src/save.cpp
    src/game_checks.cpp
    src/strike_checks.cpp
    src/view.cpp
    src/view_canvas.cpp
    src/view_backdrop.cpp
    src/view_scene.cpp
    src/view_scenery.cpp
    src/view_spells.cpp
    src/view_strikes.cpp
    src/view_figures.cpp
    src/view_execution.cpp
    src/view_finisher.cpp
    src/view_fx.cpp
    src/view_hud.cpp
    src/view_map.cpp
    src/view_landmarks.cpp
    src/view_chart.cpp
    src/view_ui.cpp
    src/view_title.cpp
    src/sound.cpp
)
target_compile_features(tideward PRIVATE cxx_std_17)
target_compile_definitions(tideward PRIVATE SDL_MAIN_HANDLED)
if(APPLE)
    if(NOT TARGET SDL2::SDL2-static)
        message(FATAL_ERROR "The macOS app requires an SDL2 package with SDL2::SDL2-static")
    endif()
    target_link_libraries(tideward PRIVATE SDL2::SDL2-static)
    set_target_properties(tideward PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.wiiii653.tideward"
        MACOSX_BUNDLE_BUNDLE_NAME "Tideward"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    )
else()
    target_link_libraries(tideward PRIVATE SDL2::SDL2)
endif()
if(MSVC)
    target_compile_options(tideward PRIVATE /W4 /permissive-)
else()
    target_compile_options(tideward PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(tideward PRIVATE -static -static-libgcc -static-libstdc++)
endif()
set_target_properties(tideward PROPERTIES OUTPUT_NAME Tideward)

include(CTest)
if(BUILD_TESTING)
    add_test(NAME expedition COMMAND tideward --self-test)
    add_test(NAME renderer COMMAND tideward --smoke)
    add_test(NAME renderer-deck COMMAND tideward --smoke-deck)
    set_tests_properties(renderer renderer-deck PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
endif()

install(TARGETS tideward RUNTIME DESTINATION . BUNDLE DESTINATION .)
install(FILES README.md CHANGELOG.md DESTINATION .)
install(DIRECTORY docs/screenshots DESTINATION docs FILES_MATCHING PATTERN "*.png")
if(APPLE)
    install(FILES licenses/SDL2.txt DESTINATION licenses)
elseif(WIN32 AND TARGET SDL2::SDL2)
    get_target_property(sdl_type SDL2::SDL2 TYPE)
    if(sdl_type STREQUAL "SHARED_LIBRARY")
        install(FILES "$<TARGET_FILE:SDL2::SDL2>" DESTINATION .)
        install(FILES licenses/SDL2.txt DESTINATION licenses)
    endif()
endif()

set(CPACK_PACKAGE_FILE_NAME "Tideward-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
include(CPack)
