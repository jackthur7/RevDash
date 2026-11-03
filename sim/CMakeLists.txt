# Simulador desktop: LVGL 9.2.2 (mesma versao do firmware) + SDL2, usando a MESMA interface (lib/civic_ui),
# os MESMOS ativos (lib/civic_assets) e a MESMA logica (lib/civic_core) do firmware.
find_package(SDL2 REQUIRED)

set(LV_CONF_PATH ${CMAKE_SOURCE_DIR}/include/lv_conf.h CACHE STRING "" FORCE)
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_DEMOS ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_THORVG_INTERNAL ON CACHE BOOL "" FORCE)
FetchContent_Declare(lvgl
  GIT_REPOSITORY https://github.com/lvgl/lvgl.git
  GIT_TAG v9.2.2
  GIT_SHALLOW TRUE)
set(_civic_warn ${CMAKE_WARN_DEPRECATED})
set(CMAKE_WARN_DEPRECATED FALSE)
FetchContent_MakeAvailable(lvgl)
set(CMAKE_WARN_DEPRECATED ${_civic_warn})
target_compile_definitions(lvgl PUBLIC CIVIC_SIM=1)
target_link_libraries(lvgl PUBLIC SDL2::SDL2 m)

file(GLOB UI_SRC CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/lib/civic_ui/src/*.cpp)
file(GLOB_RECURSE ASSET_SRC CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/lib/civic_assets/src/*.c)
add_library(civic_ui_lib STATIC ${UI_SRC} ${ASSET_SRC})
target_include_directories(civic_ui_lib PUBLIC
  ${CMAKE_SOURCE_DIR}/lib/civic_ui/include
  ${CMAKE_SOURCE_DIR}/lib/civic_assets/include)
file(GLOB WEB_SRC CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/lib/civic_web/src/*.cpp)
add_library(civic_web STATIC ${WEB_SRC})
target_include_directories(civic_web PUBLIC ${CMAKE_SOURCE_DIR}/lib/civic_web/include)
target_link_libraries(civic_web PUBLIC civic_core)
target_link_libraries(civic_ui_lib PUBLIC lvgl civic_core civic_web)

add_library(revdash_sim_lib STATIC sim_core.cpp headless.cpp http_server.cpp)
find_package(Threads REQUIRED)
target_link_libraries(revdash_sim_lib PUBLIC Threads::Threads)
target_include_directories(revdash_sim_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(revdash_sim_lib PUBLIC civic_ui_lib)
target_compile_options(revdash_sim_lib PRIVATE -Wall -Wextra)

add_executable(revdash_sim main.cpp shots.cpp)
target_link_libraries(revdash_sim PRIVATE revdash_sim_lib)

if(CIVIC_BUILD_TESTS)
  file(GLOB UI_TEST_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/ui_tests/*.cpp)
  add_executable(civic_ui_tests ${UI_TEST_SRC})
  target_link_libraries(civic_ui_tests PRIVATE revdash_sim_lib doctest::doctest)
  add_test(NAME civic_ui_tests COMMAND civic_ui_tests)
endif()
