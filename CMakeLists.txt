cmake_minimum_required(VERSION 3.16)
project(NEON85_X55 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)
pkg_check_modules(SDL2_MIXER REQUIRED SDL2_mixer)

set(NANOVG_SOURCES
  third_party/nanovg/nanovg.c
)

set(APP_SOURCES
  src/main.cpp
  src/theme.cpp
  src/storage.cpp
  src/lunar_calendar.cpp
  src/weather_client.cpp
  src/audio_engine.cpp
  src/gl_effects.cpp
  src/icons.cpp
  src/backdrop_renderer.cpp
  src/clock_faces.cpp
  src/ui_common.cpp
  src/ui_modes_core.cpp
  src/ui_modes_world_weather.cpp
  src/ui_settings_guide.cpp
)

add_executable(neon85
  ${NANOVG_SOURCES}
  ${APP_SOURCES}
)

target_include_directories(neon85 PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party/nanovg
  ${SDL2_INCLUDE_DIRS}
  ${SDL2_MIXER_INCLUDE_DIRS}
)

target_compile_definitions(neon85 PRIVATE
  NANOVG_GLES2=1
  NANOVG_GL_USE_STATE_FILTER=0
  NVG_NO_STB=1
)

target_compile_options(neon85 PRIVATE
  -O2
  -ffast-math
  $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wno-unused-parameter>
  $<$<COMPILE_LANGUAGE:C>:-w>
)

target_link_libraries(neon85 PRIVATE
  ${SDL2_LIBRARIES}
  ${SDL2_MIXER_LIBRARIES}
  GLESv2
  pthread
  dl
  m
)
