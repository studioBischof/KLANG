# KLANG UI kit: canonical V05 design system (theme engine, tokens, fonts,
# LookAndFeel and reusable widgets) plus shared browser/popup components.
#
# KLANG is the reference; SCHLAG and future VSTs consume this INTERFACE target
# instead of adding include paths or copying headers. Keep this directory free
# of plugin-specific code (logos, parameter IDs, synth/drum pages, presets).
#
# API version: bump when a consumer change is required; consumers can require a
# minimum by checking KLANG_UI_API_VERSION after add_subdirectory().

if (NOT DEFINED KLANG_NEW_THEME)
    set(KLANG_NEW_THEME ON)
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

set(KLANG_UI_API_VERSION 1)
set(KLANG_UI_API_VERSION 1 PARENT_SCOPE)

add_library(klang_ui INTERFACE)

target_include_directories(klang_ui INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/ui"
)

target_compile_definitions(klang_ui INTERFACE
    KLANG_NEW_THEME=$<BOOL:${KLANG_NEW_THEME}>
    KLANG_VIDEO_THEME=$<BOOL:${KLANG_VIDEO_THEME}>
    KLANG_FILM_THEME=$<BOOL:${KLANG_FILM_THEME}>
    KLANG_THEME_CUSTOMIZATION=$<BOOL:${KLANG_THEME_CUSTOMIZATION}>
    KLANG_CUSTOM_FONT=$<BOOL:${KLANG_CUSTOM_FONT}>
)

# Header-only headers include juce_audio_processors and juce_gui_basics.
# MonitorEffectGL.h additionally needs juce::juce_opengl, linked by consumers
# that compile the GPU monitor path.
target_link_libraries(klang_ui INTERFACE
    juce::juce_audio_processors
    juce::juce_gui_basics
)
