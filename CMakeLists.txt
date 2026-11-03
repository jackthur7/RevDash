# Build no PC: testes automatizados da logica (civic_core) e simulador desktop (LVGL + SDL2).
# O firmware ESP32 NAO usa este arquivo: ele e compilado pelo PlatformIO (platformio.ini).
cmake_minimum_required(VERSION 3.20)
project(revdash LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(CIVIC_BUILD_TESTS "Compila os testes unitarios" ON)
option(CIVIC_BUILD_SIM "Compila o simulador desktop (requer SDL2)" ON)

include(FetchContent)
# Dependencias de terceiros (doctest, LVGL) declaram cmake_minimum_required antigo: o aviso de
# depreciacao nao e nosso e so polui a saida. Suprimido apenas durante o download/configuracao delas.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

# ---- Logica independente de hardware -------------------------------------------------
file(GLOB CIVIC_CORE_SRC CONFIGURE_DEPENDS lib/civic_core/src/*.cpp)
FetchContent_Declare(ArduinoJson
  GIT_REPOSITORY https://github.com/bblanchon/ArduinoJson.git
  GIT_TAG v7.4.2
  GIT_SHALLOW TRUE)
set(_civic_warn ${CMAKE_WARN_DEPRECATED})
set(CMAKE_WARN_DEPRECATED FALSE)
FetchContent_MakeAvailable(ArduinoJson)
set(CMAKE_WARN_DEPRECATED ${_civic_warn})
add_library(civic_core STATIC ${CIVIC_CORE_SRC})
target_link_libraries(civic_core PUBLIC ArduinoJson)
target_include_directories(civic_core PUBLIC lib/civic_core/include)
target_compile_options(civic_core PRIVATE -Wall -Wextra)


if(CIVIC_BUILD_TESTS)
  enable_testing()
  FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.4.12
    GIT_SHALLOW TRUE)
  set(_civic_warn ${CMAKE_WARN_DEPRECATED})
  set(CMAKE_WARN_DEPRECATED FALSE)
  FetchContent_MakeAvailable(doctest)
  set(CMAKE_WARN_DEPRECATED ${_civic_warn})
  add_subdirectory(test)
endif()

if(CIVIC_BUILD_SIM)
  add_subdirectory(sim)
endif()
