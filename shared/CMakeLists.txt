# KLANG UI kit: canonical V05 design system (theme engine, tokens, fonts,
# LookAndFeel and reusable widgets) plus shared browser/popup components.
#
# Shared kit targets (API version 2):
#   klang_ui         neutral core: include paths + JUCE UI dependencies
#   klang_ui_legacy  legacy theme library (Dark / Mid-Dark / Cream, V05) for
#                    SCHLAG and other products with the old design language
#   klang_ui_film    Film theme library for KLANG and future Film products
#
# Products choose one family explicitly by linking the matching target; the
# core target carries no theme feature defaults. Keep this directory free of
# plugin-specific code (logos, parameter IDs, synth/drum pages, presets).
#
# API version: bump when a consumer change is required; consumers can require a
# minimum by checking KLANG_UI_API_VERSION after add_subdirectory().
#   2 - split neutral core from explicit legacy/film family targets; all
#       feature options default OFF in the shared kit.

# Neutral defaults: nothing is enabled unless the product root sets it
# explicitly before add_subdirectory(shared).
if (NOT DEFINED KLANG_NEW_THEME)
    set(KLANG_NEW_THEME OFF)
endif()
if (NOT DEFINED KLANG_VIDEO_THEME)
    set(KLANG_VIDEO_THEME OFF)
endif()
if (NOT DEFINED KLANG_FILM_THEME)
    set(KLANG_FILM_THEME OFF)
endif()
if (NOT DEFINED KLANG_THEME_CUSTOMIZATION)
    set(KLANG_THEME_CUSTOMIZATION OFF)
endif()
if (NOT DEFINED KLANG_CUSTOM_FONT)
    set(KLANG_CUSTOM_FONT OFF)
endif()

if (KLANG_FILM_THEME AND NOT KLANG_NEW_THEME)
    message(FATAL_ERROR
        "KLANG_FILM_THEME=ON requires KLANG_NEW_THEME=ON in the product root")
endif()

set(KLANG_UI_API_VERSION 2)
set(KLANG_UI_API_VERSION 2 PARENT_SCOPE)

# ---------------------------------------------------------------------------
# Core: headers + JUCE UI dependencies only. No theme feature definitions.
# ---------------------------------------------------------------------------
add_library(klang_ui INTERFACE)
add_library(klang_ui::core ALIAS klang_ui)

target_include_directories(klang_ui INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/ui"
)

# Header-only headers include juce_audio_processors and juce_gui_basics.
# MonitorEffectGL.h additionally needs juce::juce_opengl, linked by consumers
# that compile the GPU monitor path.
target_link_libraries(klang_ui INTERFACE
    juce::juce_audio_processors
    juce::juce_gui_basics
)

# Common compile definitions for the product-selected feature options. These
# are passed by the family targets below, never by the neutral core.
set(KLANG_UI_FEATURE_DEFINITIONS
    KLANG_VIDEO_THEME=$<BOOL:${KLANG_VIDEO_THEME}>
    KLANG_THEME_CUSTOMIZATION=$<BOOL:${KLANG_THEME_CUSTOMIZATION}>
    KLANG_CUSTOM_FONT=$<BOOL:${KLANG_CUSTOM_FONT}>
)

# ---------------------------------------------------------------------------
# Legacy theme library: V05 Dark / Mid-Dark / Cream, no Film slot.
# ---------------------------------------------------------------------------
add_library(klang_ui_legacy INTERFACE)
add_library(klang_ui::legacy ALIAS klang_ui_legacy)

target_link_libraries(klang_ui_legacy INTERFACE klang_ui)
target_compile_definitions(klang_ui_legacy INTERFACE
    KLANG_UI_THEME_FAMILY_LEGACY=1
    KLANG_UI_THEME_FAMILY_FILM=0
    KLANG_NEW_THEME=1
    KLANG_FILM_THEME=0
    ${KLANG_UI_FEATURE_DEFINITIONS}
)

# ---------------------------------------------------------------------------
# Film theme library: Film theme enabled. During the transition it still
# compiles the shared V05 fallback branches until KLANG becomes Film-only.
# ---------------------------------------------------------------------------
add_library(klang_ui_film INTERFACE)
add_library(klang_ui::film ALIAS klang_ui_film)

target_link_libraries(klang_ui_film INTERFACE klang_ui)
target_compile_definitions(klang_ui_film INTERFACE
    KLANG_UI_THEME_FAMILY_LEGACY=0
    KLANG_UI_THEME_FAMILY_FILM=1
    KLANG_NEW_THEME=1
    KLANG_FILM_THEME=1
    ${KLANG_UI_FEATURE_DEFINITIONS}
)
