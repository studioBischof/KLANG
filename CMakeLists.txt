cmake_minimum_required(VERSION 3.22)

project(KLANG VERSION 1.6.13 LANGUAGES C CXX)

# Experimental looping video background ("Video" theme). Off by default:
# see docs/video-theme.md. Enabling it requires the packed frame blob from
# tools/pack-theme-video.ps1.
option(KLANG_VIDEO_THEME "Build the experimental video background theme" OFF)

# Film theme (2D film grain / matte panel look). Runs in white-ink mode with
# baked prototype defaults. Off by default so the normal KLANG build stays
# untouched; the KLANG-Film test VST enables it.
option(KLANG_FILM_THEME "Build the Film theme slot" OFF)
option(KLANG_FILM_TEST "Build the separate KLANG-Film test VST3" OFF)

if (KLANG_FILM_THEME AND NOT KLANG_NEW_THEME)
    message(FATAL_ERROR "KLANG_FILM_THEME requires KLANG_NEW_THEME=ON")
endif()

# Optional theme customization UI in GUI OPTIONS (style columns, highlight
# picker, load/save/reset theme). Internal option, off by default like the
# video background theme.
option(KLANG_THEME_CUSTOMIZATION "Show theme style controls and theme file actions in GUI OPTIONS" OFF)

# Optional custom UI font (JetBrains Mono). Off by default; when OFF the UI is
# pixel-identical to the previous default font. See docs/font-option.md.
option(KLANG_CUSTOM_FONT "Use a custom UI font (JetBrains Mono)" OFF)

# New LookAndFeel switch (shared/KlangLookAndFeel.h, klangtheme). Off by
# default; when OFF the UI keeps using polytheme/squareLookAndFeel unchanged.
option(KLANG_NEW_THEME "Use the new klangtheme LookAndFeel for the Dark theme" ON)

# GPU CRT post-process path for the editor (MONITOR). It uses a small hook
# in the vendored juce_opengl component renderer (see
# vendor/JUCE/modules/juce_opengl/opengl/juce_OpenGLContext.*). When OFF, the
# editor falls back to the CPU image effect only.
option(KLANG_CRT_GPU "Enable the GPU CRT postprocess path" ON)

# Optional AVX2 code generation for Windows/MSVC x64 Release builds. Off by
# default because the resulting binary then requires an AVX2-capable CPU.
option(KLANG_AVX2 "Build Release with /arch:AVX2 on MSVC x64" OFF)

# CLAP build with per-voice polyphonic modulation. Off by default; the
# release CLAP artefact is built with this ON in a separate build directory.
# The default VST3/Standalone build is unchanged.
option(KLANG_CLAP_PROTOTYPE "Build the CLAP (polyphonic modulation)" OFF)

# Run the headless verification pipeline (tools/run-checks.ps1) automatically
# after every VST3/CLAP build. Off by default so local iteration builds stay
# fast; enable explicitly with -DKLANG_RUN_CHECKS_AFTER_BUILD=ON or run
# tools/run-checks.ps1 in CI / before a release. Windows only; needs
# PowerShell 7 (pwsh). The KLANGRender target is then built as a dependency of
# KLANG_VST3 / KLANG_CLAP so the checks test the freshly built code.
option(KLANG_RUN_CHECKS_AFTER_BUILD "Run tools/run-checks.ps1 after VST3/CLAP builds" OFF)

# Optional static-analysis / sanitizer builds (separate build directories,
# off by default). See tools/run-static-analysis.ps1 and docs/static-analysis.md.
option(KLANG_MSVC_ANALYZE "Run MSVC /analyze on the KLANG source files" OFF)
option(KLANG_SANITIZE_ADDRESS "Enable AddressSanitizer (MSVC /fsanitize=address or Clang -fsanitize=address)" OFF)
option(KLANG_SANITIZE_UNDEFINED "Enable UndefinedBehaviorSanitizer (Clang/GCC only)" OFF)
option(KLANG_SANITIZE_IGNORELIST "Use tools/ubsan-ignorelist.txt to silence known vendor UBSan findings" ON)

if (KLANG_SANITIZE_ADDRESS OR KLANG_SANITIZE_UNDEFINED)
    set(_klang_san_flags "")

    if (KLANG_SANITIZE_ADDRESS)
        list(APPEND _klang_san_flags "address")
    endif()

    if (KLANG_SANITIZE_UNDEFINED)
        if (MSVC AND NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            message(WARNING
                "KLANG_SANITIZE_UNDEFINED requires Clang/clang-cl; ignored for MSVC")
        else()
            list(APPEND _klang_san_flags "undefined")
        endif()
    endif()

    if (_klang_san_flags)
        # Known third-party UBSan findings (vendored JUCE alignment cast in
        # juce_Files_windows.cpp, Braids fixed-point signed overflows) are
        # filtered by check category and file name. Directory-level so the
        # vendored static libraries compiled in this directory get the list
        # too. See docs/static-analysis.md.
        set(_klang_ubsan_ignorelist
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/ubsan-ignorelist.txt")
        if (CMAKE_CXX_COMPILER_ID MATCHES "Clang"
            AND KLANG_SANITIZE_UNDEFINED AND KLANG_SANITIZE_IGNORELIST
            AND EXISTS "${_klang_ubsan_ignorelist}")
            add_compile_options("-fsanitize-ignorelist=${_klang_ubsan_ignorelist}")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
                         "${_klang_ubsan_ignorelist}")
        endif()

        if (MSVC AND NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            foreach(_san IN LISTS _klang_san_flags)
                # MSVC: /fsanitize=address is a cl.exe option and injects the
                # ASan runtime dependency; link.exe does not understand it.
                add_compile_options(/fsanitize=${_san})
            endforeach()

            if (KLANG_SANITIZE_ADDRESS)
                # Better ASan stack traces in Release (LNK4302 hint).
                add_link_options(/DEBUG)
            endif()
        elseif (CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND MSVC)
            # clang-cl with the Visual Studio generator links through
            # lld-link.exe, which does not understand -fsanitize=...; link the
            # matching Clang runtime libraries explicitly.
            string(REPLACE ";" "," _klang_san_csv "${_klang_san_flags}")
            add_compile_options(-fsanitize=${_klang_san_csv})
            execute_process(
                COMMAND "${CMAKE_CXX_COMPILER}" --print-resource-dir
                OUTPUT_VARIABLE _klang_clang_resource_dir
                OUTPUT_STRIP_TRAILING_WHITESPACE
                RESULT_VARIABLE _klang_clang_resource_result)
            if (_klang_clang_resource_result EQUAL 0
                AND EXISTS "${_klang_clang_resource_dir}/lib/windows")
                file(TO_NATIVE_PATH
                     "${_klang_clang_resource_dir}/lib/windows"
                     _klang_clang_rt_dir)
                add_link_options("-libpath:${_klang_clang_rt_dir}")
                if (KLANG_SANITIZE_ADDRESS)
                    add_link_options(
                        "${_klang_clang_rt_dir}/clang_rt.asan_dynamic-x86_64.lib"
                        "-include:__asan_seh_interceptor"
                        "-wholearchive:${_klang_clang_rt_dir}/clang_rt.asan_dynamic_runtime_thunk-x86_64.lib")
                endif()
                if (KLANG_SANITIZE_UNDEFINED)
                    # -fsanitize=undefined does not include vptr checks, so the
                    # standalone runtime suffices (the C++ runtime library is
                    # built against the static CRT and conflicts with /MD).
                    add_link_options(
                        "${_klang_clang_rt_dir}/clang_rt.ubsan_standalone-x86_64.lib")
                endif()
            else()
                message(WARNING
                    "clang-cl sanitizer runtime directory not found (--print-resource-dir failed)")
            endif()
        else()
            # Clang/GCC (non-MSVC driver): -fsanitize=... at compile and link.
            string(REPLACE ";" "," _klang_san_csv "${_klang_san_flags}")
            add_compile_options(-fsanitize=${_klang_san_csv} -fno-omit-frame-pointer)
            add_link_options(-fsanitize=${_klang_san_csv})
        endif()
    endif()
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Single source of truth for the audio-safety limits and protection-stage
# constants. tools/audio-safety-limits.json is read here, generated into
# build/generated/AudioSafetyLimits.h, and also checked against the docs table
# by tools/sync-safety-docs.ps1.
set(KLANG_SAFETY_LIMITS_FILE
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/audio-safety-limits.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${KLANG_SAFETY_LIMITS_FILE}")
file(READ "${KLANG_SAFETY_LIMITS_FILE}" KLANG_SAFETY_JSON)
string(JSON KLANG_SAFETY_HPF_HZ GET "${KLANG_SAFETY_JSON}" outputStage hpfHz)
string(JSON KLANG_SAFETY_POST_LP_HZ GET "${KLANG_SAFETY_JSON}" outputStage postLpHz)
string(JSON KLANG_SAFETY_KNEE_START GET "${KLANG_SAFETY_JSON}" outputStage kneeStart)
string(JSON KLANG_SAFETY_CEILING_LINEAR GET "${KLANG_SAFETY_JSON}" outputStage ceilingLinear)
string(JSON KLANG_SAFETY_DC_GUARD_THRESHOLD GET "${KLANG_SAFETY_JSON}" outputStage dcGuardThreshold)
string(JSON KLANG_SAFETY_DC_GUARD_RELEASE GET "${KLANG_SAFETY_JSON}" outputStage dcGuardRelease)
string(JSON KLANG_SAFETY_MAX_PEAK GET "${KLANG_SAFETY_JSON}" checks maxPeak)
string(JSON KLANG_SAFETY_MAX_RMS100 GET "${KLANG_SAFETY_JSON}" checks maxRms100)
string(JSON KLANG_SAFETY_MAX_DC GET "${KLANG_SAFETY_JSON}" checks maxDc)
string(JSON KLANG_SAFETY_MAX_SLEW GET "${KLANG_SAFETY_JSON}" checks maxSlew)
string(JSON KLANG_SAFETY_MAX_SUB_RMS GET "${KLANG_SAFETY_JSON}" checks maxSubRms)
string(JSON KLANG_SAFETY_MAX_ULTRA_RMS GET "${KLANG_SAFETY_JSON}" checks maxUltraRms)
string(JSON KLANG_SAFETY_IDLE_PEAK GET "${KLANG_SAFETY_JSON}" checks idlePeak)
string(JSON KLANG_SAFETY_SUSTAINED_TAIL_MIN_RMS GET "${KLANG_SAFETY_JSON}" checks sustainedTailMinRms)
set(KLANG_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${KLANG_GENERATED_DIR}")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/AudioSafetyLimits.h.in"
    "${KLANG_GENERATED_DIR}/AudioSafetyLimits.h"
    @ONLY)

if (MSVC)
    add_compile_options(/Zc:__cplusplus)
    # Function-level linking enables incremental LTCG for Release builds.
    add_compile_options($<$<CONFIG:Release>:/Gy>)
    if (KLANG_AVX2)
        add_compile_options($<$<CONFIG:Release>:/arch:AVX2>)
    endif()
    add_compile_definitions(_USE_MATH_DEFINES)
endif()

add_subdirectory(vendor/JUCE)

# Shared V05 design system / UI kit (canonical source: this directory).
# Products choose their theme family explicitly: klang_ui_legacy (SCHLAG /
# old theme family) or klang_ui_film (KLANG / future Film products). The
# neutral klang_ui target is the common base and carries no theme defaults.
# Transitional until Phase A: the Film target is selected when
# KLANG_FILM_THEME is configured ON; the normal KLANG build still links the
# legacy family until Film becomes the KLANG default.
add_subdirectory(shared)

if (KLANG_FILM_THEME)
    set(KLANG_UI_TARGET klang_ui_film)
else()
    set(KLANG_UI_TARGET klang_ui_legacy)
endif()
message(STATUS "KLANG UI kit API ${KLANG_UI_API_VERSION}, theme family target: ${KLANG_UI_TARGET}")

if (KLANG_CLAP_PROTOTYPE)
    add_subdirectory(vendor/clap-juce-extensions EXCLUDE_FROM_ALL)
endif()


# Plaits DSP, compiled at its native 47.872 kHz / 24-sample block size.
file(GLOB_RECURSE PLAITS_DSP_SOURCES CONFIGURE_DEPENDS
    vendor/eurorack/plaits/dsp/*.cc
)

add_library(plaits_dsp STATIC
    ${PLAITS_DSP_SOURCES}
    vendor/eurorack/plaits/resources.cc
    vendor/eurorack/stmlib/dsp/units.cc
    vendor/eurorack/stmlib/utils/random.cc
)

target_include_directories(plaits_dsp PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor/eurorack
)

target_compile_definitions(plaits_dsp PUBLIC TEST)

if (MSVC)
    target_compile_options(plaits_dsp PRIVATE /W0 /bigobj)
endif()

# Ports (macOS / Linux): the DSP currently requires an x86_64/SSE2 target.
# sst-basic-blocks maps SIMD_M128 to __m128 when SIMDE_UNAVAILABLE is defined,
# and src/PluginProcessor.cpp uses raw SSE intrinsics in the packed 4-voice
# filter path. On ARM (Apple Silicon, Linux aarch64) this fails with a wall of
# template errors, so stop early with a readable hint. See docs/ports.md.
if (NOT (MSVC OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|X86|x86|i[3-6]86)$"))
    message(FATAL_ERROR
        "KLANG currently builds only for x86_64 (SSE2). "
        "For an ARM64 port see docs/ports.md: vendor SIMDe (or port the SSE "
        "packed-filter path in src/PluginProcessor.cpp), remove "
        "SIMDE_UNAVAILABLE, and replace <immintrin.h>. "
        "On Apple Silicon an x86_64 build via Rosetta is the quick path.")
endif()
set(KLANG_SIMDE_UNAVAILABLE 1)

# Braids DSP, compiled at its native 96 kHz / 24-sample block size.
add_library(braids_dsp STATIC
    vendor/eurorack/braids/analog_oscillator.cc
    vendor/eurorack/braids/digital_oscillator.cc
    vendor/eurorack/braids/macro_oscillator.cc
    vendor/eurorack/braids/resources.cc
    vendor/eurorack/braids/dsp/rendertabs.cc
    vendor/eurorack/braids/dsp/sam.cc
    vendor/eurorack/braids/dsp/vocalist.cc
    vendor/eurorack/braids/dsp/wordlist.cc
    vendor/eurorack/stmlib/utils/random.cc
)

target_include_directories(braids_dsp PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor/eurorack
)

target_compile_definitions(braids_dsp PRIVATE TEST)

if (MSVC)
    target_compile_options(braids_dsp PRIVATE /W0 /bigobj)
endif()

# Offline level measurement for the oscillator models (Braids vs. Plaits).
add_executable(OscLevelCheck tools/osc_level_check.cpp src/core/ModelCatalog.cpp)
target_include_directories(OscLevelCheck PRIVATE
    src
)
target_include_directories(OscLevelCheck SYSTEM PRIVATE
    vendor/eurorack
)
target_link_libraries(OscLevelCheck PRIVATE
    plaits_dsp
    braids_dsp
)

file(GLOB_RECURSE KLANG_PRESET_FILES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/presets/*.xml")
if (KLANG_PRESET_FILES)
    # Embed the factory preset bank as one zip so subfolders (and duplicate
    # file names in different folders) survive the factory install. The
    # packaging script filters the factory content (Init.xml + subfolders
    # except Tutorial); see cmake/package-factory-presets.cmake.
    set(KLANG_PRESET_ZIP "${CMAKE_CURRENT_BINARY_DIR}/KlangPresets.zip")
    add_custom_command(
        OUTPUT ${KLANG_PRESET_ZIP}
        COMMAND ${CMAKE_COMMAND}
            "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/presets"
            "-DSTAGING_DIR=${CMAKE_CURRENT_BINARY_DIR}/KlangPresetsStaging"
            "-DOUTPUT_FILE=${KLANG_PRESET_ZIP}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/package-factory-presets.cmake"
        DEPENDS ${KLANG_PRESET_FILES}
                "${CMAKE_CURRENT_SOURCE_DIR}/cmake/package-factory-presets.cmake"
        VERBATIM)
    add_custom_target(KlangPresetZip DEPENDS ${KLANG_PRESET_ZIP})
    juce_add_binary_data(KlangPresets SOURCES ${KLANG_PRESET_ZIP})
    add_dependencies(KlangPresets KlangPresetZip)
endif()

file(GLOB KLANG_THEME_FILES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/themes/*.xml")
if (KLANG_THEME_FILES)
    set(KLANG_THEME_ZIP "${CMAKE_CURRENT_BINARY_DIR}/KlangThemes.zip")
    add_custom_command(
        OUTPUT ${KLANG_THEME_ZIP}
        COMMAND ${CMAKE_COMMAND} -E tar cf ${KLANG_THEME_ZIP} --format=zip .
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/themes"
        DEPENDS ${KLANG_THEME_FILES}
        VERBATIM)
    add_custom_target(KlangThemeZip DEPENDS ${KLANG_THEME_ZIP})
    juce_add_binary_data(KlangThemes
        NAMESPACE KlangThemes
        HEADER_NAME KlangThemesData.h
        SOURCES ${KLANG_THEME_ZIP})
    add_dependencies(KlangThemes KlangThemeZip)
endif()

# Factory early-reflection impulse responses. The WAVs in resources/irs/ are
# trimmed to the 565 ms IR window, tail-faded to zero and normalised to unit
# energy per channel, then embedded in the plugin binary.
set(KLANG_IR_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/irs/small_tiled.wav"
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/irs/small_wooden.wav"
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/irs/studio_a.wav"
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/irs/studio_b_close.wav"
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/irs/studio_c.wav")
juce_add_binary_data(KlangIRs
    NAMESPACE KlangIRs
    HEADER_NAME KlangIRsData.h
    SOURCES ${KLANG_IR_FILES})

# Tutorial documents and their images, embedded so the floating tutorial
# overlay works without external files. External copies in
# Documents/KLANG/Tutorials can override/add tutorials at runtime.
set(KLANG_TUTORIAL_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/Compressor-Tutorial.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/Master-FX-Chain-Tutorial.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/Master-FX-Chain-Tutorial-Stereo.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/tutorials/compressor-transfer.svg")
juce_add_binary_data(KlangTutorials
    NAMESPACE KlangTutorials
    HEADER_NAME KlangTutorialsData.h
    SOURCES ${KLANG_TUTORIAL_FILES})

# Film theme typography (IBM Plex Sans + Chakra Petch, OFL). Embedded so the
# plugin works without any external design folder.
set(KLANG_FILM_FONT_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts/IBMPlexSans-Regular.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts/IBMPlexSans-Medium.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts/IBMPlexSans-SemiBold.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts/ChakraPetch-SemiBold.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts/ChakraPetch-Bold.ttf")
juce_add_binary_data(KlangFilmFonts
    NAMESPACE KlangFilmFonts
    HEADER_NAME KlangFilmFontsData.h
    SOURCES ${KLANG_FILM_FONT_FILES})

# Ping-pong frame blob for the experimental "Video" GUI theme. The theme is
# disabled by default; regenerate the blob with tools/pack-theme-video.ps1 and
# configure with -DKLANG_VIDEO_THEME=ON to build it in.
if (KLANG_VIDEO_THEME)
    if (NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources/theme/forest_960.bin")
        message(FATAL_ERROR
            "KLANG_VIDEO_THEME=ON requires resources/theme/forest_960.bin. "
            "Run tools/pack-theme-video.ps1 first (see docs/video-theme.md).")
    endif()

    juce_add_binary_data(PlaitsThemeFrames
        NAMESPACE PlaitsTheme
        HEADER_NAME PlaitsThemeData.h
        SOURCES resources/theme/forest_960.bin
    )
endif()

juce_add_plugin(KLANG
    COMPANY_NAME "studioBischof"
    PRODUCT_NAME "KLANG"
    VERSION ${PROJECT_VERSION}
    BUNDLE_ID "com.studiobischof.klang"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Bjrn
    PLUGIN_CODE Klng
    FORMATS VST3 Standalone
    VST3_CATEGORIES "Instrument"
)

target_sources(KLANG PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/MasterFx.cpp
    src/TutorialOverlay.cpp
    src/core/ModelCatalog.cpp
)

target_include_directories(KLANG PRIVATE
    src
    ${KLANG_GENERATED_DIR}
)
target_include_directories(KLANG SYSTEM PRIVATE
    vendor/eurorack
    vendor/sst-filters/include
    vendor/sst-basic-blocks/include
)

target_compile_definitions(KLANG PRIVATE
    POLY_VERSION_STRING="${PROJECT_VERSION}"
    KLANG_CRT_GPU=$<BOOL:${KLANG_CRT_GPU}>
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_REPORT_APP_USAGE=0
    SIMDE_UNAVAILABLE=${KLANG_SIMDE_UNAVAILABLE}
)

target_link_libraries(KLANG PRIVATE
    ${KLANG_UI_TARGET}
    KlangPresets
    KlangThemes
    KlangIRs
    KlangTutorials
    plaits_dsp
    braids_dsp
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_audio_formats
    juce::juce_gui_extra
    juce::juce_opengl
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)

if (KLANG_FILM_THEME)
    target_link_libraries(KLANG PRIVATE KlangFilmFonts)
endif()

if (KLANG_VIDEO_THEME)
    target_link_libraries(KLANG PRIVATE PlaitsThemeFrames)
endif()

if (KLANG_CLAP_PROTOTYPE)
    target_compile_definitions(KLANG PRIVATE KLANG_CLAP_PROTOTYPE=1)
    clap_juce_extensions_plugin(TARGET KLANG
        CLAP_ID "com.studiobischof.klang"
        CLAP_FEATURES instrument synthesizer
        CLAP_PROCESS_EVENTS_RESOLUTION_SAMPLES 64
    )
endif()

# Deploy the built VST3 bundle to the shared Bitwig scan folder after every build.
# The helper script renames a locked bundle aside (Windows keeps a loaded DLL
# usable via its renamed path), so a build still deploys while the DAW is open.
# Windows-only: ports (macOS / Linux) skip the PowerShell deploy step so a fork
# builds without touching ../VST3. See docs/ports.md.
if (WIN32)
    set(POLY_DEPLOY_VST3_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../VST3")
    add_custom_command(TARGET KLANG_VST3 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${POLY_DEPLOY_VST3_DIR}"
        COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
                "${CMAKE_CURRENT_SOURCE_DIR}/cmake/deploy-vst3.ps1"
                "${CMAKE_CURRENT_BINARY_DIR}/KLANG_artefacts/$<CONFIG>/VST3/KLANG.vst3"
                "${POLY_DEPLOY_VST3_DIR}/KLANG.vst3"
        COMMENT "Deploying KLANG.vst3 -> ${POLY_DEPLOY_VST3_DIR}"
        VERBATIM)
endif()

# Ship the manual and the modulation-matrix reference with release artefacts.
add_custom_command(TARGET KLANG_VST3 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/docs/Clap+Mod-Matrix-Desitinations.md"
            "${CMAKE_CURRENT_BINARY_DIR}/KLANG_artefacts/$<CONFIG>/Clap+Mod-Matrix-Desitinations.md"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/docs/KLANG-Manual.md"
            "${CMAKE_CURRENT_BINARY_DIR}/KLANG_artefacts/$<CONFIG>/KLANG-Manual.md"
    COMMENT "Staging Clap+Mod-Matrix-Desitinations.md and KLANG-Manual.md with release artefacts"
    VERBATIM)

# Deploy the built CLAP bundle to ../Clap after every CLAP build, mirroring
# the VST3 deploy above. ../VST3 and ../Clap are shared Bitwig scan folders
# and hold plugin bundles only - no manuals or other files (the manual and
# matrix reference stay staged in the build artefacts dir above).
if (WIN32 AND KLANG_CLAP_PROTOTYPE)
    set(POLY_DEPLOY_CLAP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../Clap")
    add_custom_command(TARGET KLANG_CLAP POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${POLY_DEPLOY_CLAP_DIR}"
        COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
                "${CMAKE_CURRENT_SOURCE_DIR}/cmake/deploy-vst3.ps1"
                "${CMAKE_CURRENT_BINARY_DIR}/KLANG_artefacts/$<CONFIG>/CLAP/KLANG.clap"
                "${POLY_DEPLOY_CLAP_DIR}/KLANG.clap"
        COMMENT "Deploying KLANG.clap -> ${POLY_DEPLOY_CLAP_DIR}"
        VERBATIM)
endif()

# Offline render harness: plays a note through the processor and writes a WAV.
juce_add_console_app(KLANGRender
    PRODUCT_NAME "KLANGRender"
)

target_sources(KLANGRender PRIVATE
    src/RenderTest.cpp
    src/UnitTests.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/MasterFx.cpp
    src/TutorialOverlay.cpp
    src/core/ModelCatalog.cpp
)

target_include_directories(KLANGRender PRIVATE
    src
    ${KLANG_GENERATED_DIR}
)
target_include_directories(KLANGRender SYSTEM PRIVATE
    vendor/eurorack
    vendor/sst-filters/include
    vendor/sst-basic-blocks/include
)

target_compile_definitions(KLANGRender PRIVATE
    POLY_VERSION_STRING="${PROJECT_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_REPORT_APP_USAGE=0
    SIMDE_UNAVAILABLE=${KLANG_SIMDE_UNAVAILABLE}
)

target_link_libraries(KLANGRender PRIVATE
    ${KLANG_UI_TARGET}
    KlangPresets
    KlangThemes
    KlangIRs
    KlangTutorials
    plaits_dsp
    braids_dsp
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_audio_formats
    juce::juce_gui_extra
    juce::juce_opengl
    juce::juce_recommended_config_flags
)

if (KLANG_FILM_THEME)
    target_link_libraries(KLANGRender PRIVATE KlangFilmFonts)
endif()

if (KLANG_VIDEO_THEME)
    target_link_libraries(KLANGRender PRIVATE PlaitsThemeFrames)
endif()

# In a CLAP-prototype build the harness compiles the same processor code
# path as the plugin (KLANG_CLAP_PROTOTYPE), so offline renders reproduce
# CLAP-only behaviour instead of the VST3 path.
if (KLANG_CLAP_PROTOTYPE)
    target_compile_definitions(KLANGRender PRIVATE KLANG_CLAP_PROTOTYPE=1)
    if (TARGET clap_juce_extensions)
        target_link_libraries(KLANGRender PRIVATE clap_juce_extensions)
    endif()
endif()

# MSVC static analysis (/analyze) on the project's own translation units only,
# so JUCE/vendor sources are not analyzed. Enable with -DKLANG_MSVC_ANALYZE=ON
# in a separate build directory (see tools/run-static-analysis.ps1).
if (MSVC AND KLANG_MSVC_ANALYZE)
    set(KLANG_ANALYZED_SOURCES
        src/PluginProcessor.cpp
        src/PluginEditor.cpp
        src/MasterFx.cpp
        src/TutorialOverlay.cpp
        src/core/ModelCatalog.cpp
        src/RenderTest.cpp
        src/UnitTests.cpp)

    # Treat vendored headers as external so their diagnostics stay quiet; the
    # project's own findings are triaged separately. See docs/static-analysis.md.
    set(KLANG_ANALYZE_FLAGS
        "/analyze"
        "/analyze:external-"
        "/external:templates-"
        "/external:W0"
        "/external:anglebrackets"
        # Reviewed stack budget: processBlock keeps ~28 KB of scratch arrays
        # (well inside the 1 MB default stack); runKlangRender uses ~18 KB.
        "/analyze:stacksize" "32768"
        # C6326: intentional constant comparisons in self-checks and defensive
        # Resource/BinaryData guards (see docs/static-analysis.md).
        "/wd6326")

    foreach(_klang_src IN LISTS KLANG_ANALYZED_SOURCES)
        if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_klang_src}")
            set_source_files_properties("${_klang_src}"
                TARGET_DIRECTORY KLANG KLANGRender
                PROPERTIES COMPILE_OPTIONS "${KLANG_ANALYZE_FLAGS}")
        endif()
    endforeach()
endif()

# Post-build verification coupling: after a successful KLANG_VST3 or
# KLANG_CLAP build, run the headless check suite (33 checks + nulltest) against
# the KLANGRender binary built alongside. KLANGRender is a dependency of both
# targets, so it is always up to date without a nested CMake call.
if (WIN32 AND KLANG_RUN_CHECKS_AFTER_BUILD)
    find_program(KLANG_PWSH_EXECUTABLE NAMES pwsh pwsh.exe)

    if (KLANG_PWSH_EXECUTABLE)
        set(KLANG_RUN_CHECKS_SCRIPT
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/run-checks.ps1")

        if (TARGET KLANG_VST3)
            add_dependencies(KLANG_VST3 KLANGRender)
            add_custom_command(TARGET KLANG_VST3 POST_BUILD
                COMMAND "${KLANG_PWSH_EXECUTABLE}" -NoProfile
                        -ExecutionPolicy Bypass
                        -File "${KLANG_RUN_CHECKS_SCRIPT}"
                        -SkipBuild -BuildDir "${CMAKE_BINARY_DIR}"
                COMMENT "Running KLANG verification pipeline (run-checks.ps1)"
                VERBATIM)
        endif()

        if (TARGET KLANG_CLAP)
            add_dependencies(KLANG_CLAP KLANGRender)
            add_custom_command(TARGET KLANG_CLAP POST_BUILD
                COMMAND "${KLANG_PWSH_EXECUTABLE}" -NoProfile
                        -ExecutionPolicy Bypass
                        -File "${KLANG_RUN_CHECKS_SCRIPT}"
                        -SkipBuild -BuildDir "${CMAKE_BINARY_DIR}"
                COMMENT "Running KLANG verification pipeline (run-checks.ps1, CLAP)"
                VERBATIM)
        endif()
    else()
        message(STATUS
            "KLANG_RUN_CHECKS_AFTER_BUILD: pwsh not found - post-build checks disabled")
    endif()
endif()

# Isolated preview app for the DESIGN_TOKENS_V05 theme slots
# (shared/KlangTheme.h + shared/KlangLookAndFeel.h). Standalone GUI app: it
# does not include the synth plugin, UiTheme.h or polytheme, and does not
# affect the KLANG_VST3 / KLANGRender targets. Build it explicitly with
#   cmake --build build --config Release --target KLANGThemePreview
juce_add_gui_app(KLANGThemePreview
    PRODUCT_NAME "KLANGThemePreview"
)

target_sources(KLANGThemePreview PRIVATE
    preview/KlangThemePreview.cpp
)

target_link_libraries(KLANGThemePreview PRIVATE
    ${KLANG_UI_TARGET}
    juce::juce_gui_basics
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)

if (KLANG_FILM_THEME)
    target_link_libraries(KLANGThemePreview PRIVATE KlangFilmFonts)
endif()

# Separate KLANG-Film test VST3 (same synth, Film theme present and selected
# by default). Does not replace or touch ../VST3/KLANG.vst3.
if (WIN32 AND KLANG_FILM_TEST)
    if (NOT KLANG_FILM_THEME)
        message(FATAL_ERROR "KLANG_FILM_TEST requires KLANG_FILM_THEME=ON")
    endif()

    juce_add_plugin(KLANG_FILM
        COMPANY_NAME "studioBischof"
        PRODUCT_NAME "KLANG-Film"
        VERSION ${PROJECT_VERSION}
        BUNDLE_ID "com.studiobischof.klang-film"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE
        PLUGIN_MANUFACTURER_CODE Bjrn
        PLUGIN_CODE KlFm
        FORMATS VST3
        VST3_CATEGORIES "Instrument"
    )

    target_sources(KLANG_FILM PRIVATE
        src/PluginProcessor.cpp
        src/PluginEditor.cpp
        src/MasterFx.cpp
        src/TutorialOverlay.cpp
        src/core/ModelCatalog.cpp
    )

    target_include_directories(KLANG_FILM PRIVATE
        src
        ${KLANG_GENERATED_DIR}
    )
    target_include_directories(KLANG_FILM SYSTEM PRIVATE
        vendor/eurorack
        vendor/sst-filters/include
        vendor/sst-basic-blocks/include
    )

    target_compile_definitions(KLANG_FILM PRIVATE
        POLY_VERSION_STRING="${PROJECT_VERSION}"
        KLANG_CRT_GPU=$<BOOL:${KLANG_CRT_GPU}>
        KLANG_FILM_TEST=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_REPORT_APP_USAGE=0
        SIMDE_UNAVAILABLE=${KLANG_SIMDE_UNAVAILABLE}
    )

    target_link_libraries(KLANG_FILM PRIVATE
        klang_ui_film
        KlangPresets
        KlangThemes
        KlangIRs
        KlangTutorials
        KlangFilmFonts
        plaits_dsp
        braids_dsp
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_audio_formats
        juce::juce_gui_extra
        juce::juce_opengl
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
    )

    set(KLANG_FILM_DEPLOY_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../VST3")
    add_custom_command(TARGET KLANG_FILM_VST3 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${KLANG_FILM_DEPLOY_DIR}"
        COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
                "${CMAKE_CURRENT_SOURCE_DIR}/cmake/deploy-vst3.ps1"
                "${CMAKE_CURRENT_BINARY_DIR}/KLANG_FILM_artefacts/$<CONFIG>/VST3/KLANG-Film.vst3"
                "${KLANG_FILM_DEPLOY_DIR}/KLANG-Film.vst3"
        COMMENT "Deploying KLANG-Film.vst3 -> ${KLANG_FILM_DEPLOY_DIR}"
        VERBATIM)
endif()

# Link-time code generation (/GL + /LTCG) was tested and measured slower for
# the large processBlock/filter loops in this project (~10 % on the 24-voice
# benchmark with MSVC 19.52), especially together with the LFO sharing pass.
# Keep per-translation-unit Release codegen so the optimizer does not
# over-inline the hot chunk/sample paths.
if (MSVC)
    foreach(_klang_target KLANG KLANGRender KLANGThemePreview plaits_dsp braids_dsp)
        if (TARGET ${_klang_target})
            set_property(TARGET ${_klang_target}
                         PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE FALSE)
        endif()
    endforeach()
endif()
