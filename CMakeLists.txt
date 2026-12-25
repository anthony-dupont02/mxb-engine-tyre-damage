cmake_minimum_required(VERSION 3.21)

# Runtime Visual C++ lié en statique (/MT) : aucune DLL externe nécessaire.
cmake_policy(SET CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(mxb_casse LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "MX Bikes est 64 bits : configurer avec  cmake -A x64")
endif()

# --- Plugin de sortie : calcule les dégâts et affiche le HUD -> mxb_casse.dlo
add_library(mxb_casse SHARED
  src/casse.cpp
  src/rendu_fantomes_gl.cpp
  src/voix.cpp
  src/degats.cpp
  src/degats.h
  src/embrayage.h
  src/freins.h
  src/profil_moteur.h
  src/traductions.h
  src/etat_partage.h
  src/mxb_api.h
  src/usure.h
  # SetupPilot MX (analyse des suspensions), compilé en mode intégré
  src/setuppilot/lab.c
  src/setuppilot/analysis.c
  src/setuppilot/stp.c
)
target_compile_definitions(mxb_casse PRIVATE LAB_EMBEDDED NOMINMAX)
set_target_properties(mxb_casse PROPERTIES OUTPUT_NAME "mxb_engine_damage" SUFFIX ".dlo" PREFIX "")
# casse.cpp est en UTF-8 ; le jeu affiche du CP1252.
if(MSVC)
  set_source_files_properties(src/casse.cpp src/rendu_fantomes_gl.cpp src/voix.cpp PROPERTIES COMPILE_OPTIONS "/execution-charset:windows-1252")
else()
  set_source_files_properties(src/casse.cpp src/rendu_fantomes_gl.cpp src/voix.cpp PROPERTIES COMPILE_OPTIONS "-finput-charset=UTF-8;-fexec-charset=CP1252")
endif()

# --- Plugin d'entrée : manette virtuelle qui applique les dégâts -> mxb_casse.dli
add_library(mxb_casse_manette SHARED
  src/manette.cpp
  src/effets_manette.h
  src/etat_partage.h
  src/input_api.h
)
set_target_properties(mxb_casse_manette PROPERTIES
  OUTPUT_NAME "mxb_engine_damage"
  ARCHIVE_OUTPUT_NAME "mxb_casse_manette"
  SUFFIX ".dli"
  PREFIX ""
)
target_link_libraries(mxb_casse_manette PRIVATE shell32)
target_link_libraries(mxb_casse PRIVATE winmm advapi32 opengl32 gdi32 ole32 sapi)

if(MSVC)
  # SetupPilot utilise les fonctions C standard avec des longueurs bornées.
  set_source_files_properties(src/setuppilot/lab.c PROPERTIES COMPILE_DEFINITIONS _CRT_SECURE_NO_WARNINGS)
  target_compile_options(mxb_casse PRIVATE /source-charset:utf-8 /W4 /permissive- $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
  target_compile_definitions(mxb_casse_manette PRIVATE NOMINMAX)
  target_compile_options(mxb_casse_manette PRIVATE /utf-8 /W4 /permissive- /EHsc)
endif()

# --- Mod de test séparé : MXB Rider Fatigue (fatigue et blessures du pilote) -> mxb_rider_fatigue.dlo
add_library(mxb_rider_fatigue SHARED mods/rider_fatigue/src/rider_fatigue.cpp src/pilote.h mods/rider_fatigue/src/traductions_rider.h)
target_include_directories(mxb_rider_fatigue PRIVATE src mods/rider_fatigue/src)
target_compile_definitions(mxb_rider_fatigue PRIVATE NOMINMAX)
set_target_properties(mxb_rider_fatigue PROPERTIES OUTPUT_NAME "mxb_rider_fatigue" SUFFIX ".dlo" PREFIX "")
if(MSVC)
  target_compile_options(mxb_rider_fatigue PRIVATE /source-charset:utf-8 /execution-charset:windows-1252 /W4 /EHsc)
else()
  target_compile_options(mxb_rider_fatigue PRIVATE -finput-charset=UTF-8 -fexec-charset=CP1252)
endif()

# --- Mod de test séparé : MXB Garage Info (lignes dans le Garage du jeu) -> mxb_garage_info.dlo
add_library(mxb_garage_info SHARED mods/garage_info/src/garage_info.cpp mods/garage_info/src/garage_menus.h)
target_include_directories(mxb_garage_info PRIVATE src mods/garage_info/src mods/rider_fatigue/src)
target_compile_definitions(mxb_garage_info PRIVATE NOMINMAX)
set_target_properties(mxb_garage_info PROPERTIES OUTPUT_NAME "mxb_garage_info" SUFFIX ".dlo" PREFIX "")
if(MSVC)
  target_compile_options(mxb_garage_info PRIVATE /source-charset:utf-8 /execution-charset:windows-1252 /W4 /EHsc)
else()
  target_compile_options(mxb_garage_info PRIVATE -finput-charset=UTF-8 -fexec-charset=CP1252)
endif()

# --- Plugin séparé optionnel : MXB Race Team Menu (panneau championnat dans l'écran SINGLEPLAYER) -> mxb_race_team_menu.dlo
add_library(mxb_race_team_menu SHARED mods/race_team_menu/src/race_team_menu.cpp mods/race_team_menu/src/rtm_menus.h)
target_include_directories(mxb_race_team_menu PRIVATE src mods/race_team_menu/src)
target_compile_definitions(mxb_race_team_menu PRIVATE NOMINMAX)
set_target_properties(mxb_race_team_menu PROPERTIES OUTPUT_NAME "mxb_race_team_menu" SUFFIX ".dlo" PREFIX "")
if(MSVC)
  target_compile_options(mxb_race_team_menu PRIVATE /source-charset:utf-8 /execution-charset:windows-1252 /W4 /EHsc)
else()
  target_compile_options(mxb_race_team_menu PRIVATE -finput-charset=UTF-8 -fexec-charset=CP1252)
endif()

# --- Mod de test séparé : MXB Visual Damage (casse visible ; étape 1 : repérage des pièces) -> mxb_visual_damage.dlo
add_library(mxb_visual_damage SHARED mods/visual_damage/src/visual_damage.cpp mods/visual_damage/src/reperage.h)
target_include_directories(mxb_visual_damage PRIVATE src mods/visual_damage/src)
target_compile_definitions(mxb_visual_damage PRIVATE NOMINMAX)
target_link_libraries(mxb_visual_damage PRIVATE opengl32)
set_target_properties(mxb_visual_damage PROPERTIES OUTPUT_NAME "mxb_visual_damage" SUFFIX ".dlo" PREFIX "")
if(MSVC)
  target_compile_options(mxb_visual_damage PRIVATE /source-charset:utf-8 /execution-charset:windows-1252 /W4 /EHsc)
else()
  target_compile_options(mxb_visual_damage PRIVATE -finput-charset=UTF-8 -fexec-charset=CP1252)
endif()

# --- Tests de la logique (sans le jeu) : cmake -DMXB_TESTS=ON
option(MXB_TESTS "Compiler les tests de la logique" OFF)
if(MXB_TESTS)
  add_executable(tests tests/tests.cpp src/degats.cpp)
  target_include_directories(tests PRIVATE src)
  enable_testing()
  add_test(NAME mecanique COMMAND tests)

  add_executable(test_secours tests/test_secours.cpp)
  target_include_directories(test_secours PRIVATE src)
  add_test(NAME secours COMMAND test_secours)

  add_executable(test_pilote mods/rider_fatigue/tests/test_pilote.cpp)
  target_include_directories(test_pilote PRIVATE src mods/rider_fatigue/src)
  add_test(NAME rider_fatigue COMMAND test_pilote)

  add_executable(test_traductions_rider mods/rider_fatigue/tests/test_traductions_rider.cpp)
  target_include_directories(test_traductions_rider PRIVATE mods/rider_fatigue/src)
  if(NOT MSVC)
    target_compile_options(test_traductions_rider PRIVATE -finput-charset=UTF-8 -fexec-charset=CP1252)
  endif()
  add_test(NAME rider_fatigue_traductions COMMAND test_traductions_rider)

  add_executable(test_rtm mods/race_team_menu/tests/test_rtm.cpp)
  target_include_directories(test_rtm PRIVATE mods/race_team_menu/src)
  add_test(NAME race_team_menu COMMAND test_rtm)

  add_executable(test_garage mods/garage_info/tests/test_garage.cpp)
  target_include_directories(test_garage PRIVATE mods/garage_info/src)
  add_test(NAME garage_info COMMAND test_garage)

  add_executable(test_reperage mods/visual_damage/tests/test_reperage.cpp)
  target_include_directories(test_reperage PRIVATE mods/visual_damage/src)
  add_test(NAME visual_damage COMMAND test_reperage)
  add_executable(test_coach tests/test_coach.cpp)
  add_test(NAME coach COMMAND test_coach)

  add_executable(test_stp tests/setuppilot_t_stp.c src/setuppilot/stp.c)
  target_include_directories(test_stp PRIVATE src/setuppilot)
  if(NOT MSVC)
    target_link_libraries(test_stp PRIVATE m)
  endif()
  add_test(NAME setuppilot_stp COMMAND test_stp)

  add_executable(harnais tests/harnais.cpp)
  target_include_directories(harnais PRIVATE src)
  add_dependencies(harnais mxb_casse mxb_casse_manette)
  add_custom_command(TARGET harnais POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${PROJECT_SOURCE_DIR}/data/mxb_engine_damage_data" "$<TARGET_FILE_DIR:harnais>/mxb_engine_damage_data")
  add_test(NAME plugins_x64 COMMAND harnais)
  set_tests_properties(plugins_x64 PROPERTIES WORKING_DIRECTORY "$<TARGET_FILE_DIR:harnais>")

  foreach(cas alpha2 alpha3 equilibre)   # 3.3 : banc d'équilibrage des crédits
    add_executable(test_${cas} apercu/test_${cas}.cpp src/degats.cpp)
    target_include_directories(test_${cas} PRIVATE apercu/shim)
    if(MSVC)
      target_compile_options(test_${cas} PRIVATE /source-charset:utf-8 /execution-charset:windows-1252)
    else()
      target_compile_options(test_${cas} PRIVATE -finput-charset=UTF-8 -fexec-charset=CP1252)
    endif()
    add_test(NAME apercu_${cas} COMMAND test_${cas})
  endforeach()
endif()
