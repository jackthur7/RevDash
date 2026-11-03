# Build no PC: testes automatizados da logica (civic_core) e simulador desktop (LVGL + SDL2).
# O firmware ESP32 NAO usa este arquivo: ele e compilado pelo PlatformIO (platformio.ini).
cmake_minimum_required(VERSION 3.20)
project(civic_dashboard LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(CIVIC_BUILD_TESTS "Compila os testes unitarios" ON)
option(CIVIC_BUILD_SIM "Compila o simulador desktop (requer SDL2)" ON)

include(FetchContent)

# ---- Logica independente de hardware -------------------------------------------------
file(GLOB CIVIC_CORE_SRC CONFIGURE_DEPENDS lib/civic_core/src/*.cpp)
add_library(civic_core STATIC ${CIVIC_CORE_SRC})
target_include_directories(civic_core PUBLIC lib/civic_core/include)
target_compile_options(civic_core PRIVATE -Wall -Wextra)

if(CIVIC_BUILD_TESTS)
  enable_testing()
  FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.4.12
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(doctest)
  add_subdirectory(test)
endif()

if(CIVIC_BUILD_SIM)
  add_subdirectory(sim)
endif()
