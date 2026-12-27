#pragma once

// Optional UI font (default: OFF).
//
// Build with -DKLANG_CUSTOM_FONT=ON to use JetBrains Mono for all UI text.
// The font files are loaded at runtime from KLANG_FONT_DIR (or the default
// Downloads path). If they are missing, the previous default font is used.
//
// When the option is OFF, options() returns exactly the old FontOptions, so
// the UI stays pixel-identical.

#include <juce_graphics/juce_graphics.h>

#ifndef KLANG_CUSTOM_FONT
 #define KLANG_CUSTOM_FONT 0
#endif

#if __has_include("KlangFilmFontsData.h")
 #include "KlangFilmFontsData.h"
 #define KLANG_HAS_FILM_FONTS 1
#else
 #define KLANG_HAS_FILM_FONTS 0
#endif

namespace klangfont
{

// Film theme typography is active while the Film theme slot is selected.
// Set by applyEditorPalette() (shared/PluginLookAndFeel.h).
inline bool& filmFontActive()
{
    static bool active = false;
    return active;
}

inline juce::Typeface::Ptr filmTypeface(const char* resourceName)
{
#if KLANG_HAS_FILM_FONTS
    int size = 0;
    const char* fontData =
        KlangFilmFonts::getNamedResource(resourceName, size);

    if (fontData != nullptr && size > 0)
    {
        // The binary data pointer outlives the process; JUCE keeps the
        // MemoryBlock alive internally for these embedded system typefaces.
        return juce::Typeface::createSystemTypefaceFor(
            (const void*) fontData, (size_t) size);
    }
#else
    juce::ignoreUnused(resourceName);
#endif
    return {};
}

inline juce::Typeface::Ptr filmRegularTypeface()
{
    static juce::Typeface::Ptr typeface =
        filmTypeface("IBMPlexSansRegular_ttf");
    return typeface;
}

inline juce::Typeface::Ptr filmMediumTypeface()
{
    static juce::Typeface::Ptr typeface =
        filmTypeface("IBMPlexSansMedium_ttf");
    return typeface;
}

inline juce::Typeface::Ptr filmSemiBoldTypeface()
{
    static juce::Typeface::Ptr typeface =
        filmTypeface("IBMPlexSansSemiBold_ttf");
    return typeface;
}

inline juce::Typeface::Ptr filmChakraSemiBoldTypeface()
{
    static juce::Typeface::Ptr typeface =
        filmTypeface("ChakraPetchSemiBold_ttf");
    return typeface;
}

inline juce::Typeface::Ptr filmChakraBoldTypeface()
{
    static juce::Typeface::Ptr typeface =
        filmTypeface("ChakraPetchBold_ttf");
    return typeface;
}

#if KLANG_CUSTOM_FONT

inline juce::String fontDirectory()
{
    return juce::SystemStats::getEnvironmentVariable(
        "KLANG_FONT_DIR",
        "C:/Users/bjoern/Downloads/JetBrainsMono-2.304/fonts/ttf");
}

inline juce::MemoryBlock& regularBlock()
{
    static juce::MemoryBlock block;
    return block;
}

inline juce::MemoryBlock& boldBlock()
{
    static juce::MemoryBlock block;
    return block;
}

inline juce::Typeface::Ptr loadTypeface(const juce::String& fileName,
                                        juce::MemoryBlock& storage)
{
    const auto file = juce::File(fontDirectory()).getChildFile(fileName);

    if (! file.existsAsFile())
        return {};

    if (! file.loadFileAsData(storage) || storage.getSize() == 0)
        return {};

    return juce::Typeface::createSystemTypefaceFor(storage.getData(),
                                                   storage.getSize());
}

inline juce::Typeface::Ptr regularTypeface()
{
    static juce::Typeface::Ptr typeface;
    static bool tried = false;

    if (! tried)
    {
        tried = true;
        typeface = loadTypeface("JetBrainsMono-Regular.ttf", regularBlock());
    }

    return typeface;
}

inline juce::Typeface::Ptr boldTypeface()
{
    static juce::Typeface::Ptr typeface;
    static bool tried = false;

    if (! tried)
    {
        tried = true;
        typeface = loadTypeface("JetBrainsMono-Bold.ttf", boldBlock());
    }

    return typeface;
}

#endif // KLANG_CUSTOM_FONT

inline juce::FontOptions options(float height,
                                 int styleFlags = juce::Font::plain)
{
    if (filmFontActive())
    {
        const auto typeface = (styleFlags & juce::Font::bold) != 0
                                  ? filmSemiBoldTypeface()
                                  : filmRegularTypeface();

        if (typeface != nullptr)
            return juce::FontOptions(height)
                .withName({})
                .withStyle({})
                .withTypeface(typeface);
    }

#if KLANG_CUSTOM_FONT
    const auto typeface = (styleFlags & juce::Font::bold) != 0
                              ? boldTypeface()
                              : regularTypeface();

    if (typeface != nullptr)
        return juce::FontOptions(height, styleFlags)
            .withName({})
            .withStyle({})
            .withTypeface(typeface);
#endif

    return juce::FontOptions(height, styleFlags);
}

// Chakra Petch value numerals for the Film theme (fallback: regular options).
inline juce::Font filmNumeralFont(float height, bool bold = false)
{
    const auto typeface = bold ? filmChakraBoldTypeface()
                               : filmChakraSemiBoldTypeface();

    if (typeface != nullptr)
        return juce::Font(juce::FontOptions(height)
                              .withName({})
                              .withStyle({})
                              .withTypeface(typeface));

    return juce::Font(options(height, bold ? juce::Font::bold
                                           : juce::Font::plain));
}

// IBM Plex Sans label/title font for the Film theme.
inline juce::Font filmLabelFont(float height, bool semiBold = false,
                                float tracking = 0.0f)
{
    const auto typeface = semiBold ? filmSemiBoldTypeface()
                                   : filmRegularTypeface();

    if (typeface != nullptr)
    {
        auto opts = juce::FontOptions(height)
                        .withName({})
                        .withStyle({})
                        .withTypeface(typeface);
        if (tracking != 0.0f)
            opts = opts.withKerningFactor(tracking);
        return juce::Font(opts);
    }

    return juce::Font(options(height, semiBold ? juce::Font::bold
                                               : juce::Font::plain));
}

// IBM Plex Sans Medium for Film labels/captions.
inline juce::Font filmLabelMediumFont(float height, float tracking = 0.0f)
{
    const auto typeface = filmMediumTypeface();

    if (typeface != nullptr)
    {
        auto opts = juce::FontOptions(height)
                        .withName({})
                        .withStyle({})
                        .withTypeface(typeface);
        if (tracking != 0.0f)
            opts = opts.withKerningFactor(tracking);
        return juce::Font(opts);
    }

    return juce::Font(options(height, juce::Font::plain));
}

inline juce::Font font(float height, int styleFlags = juce::Font::plain)
{
    return juce::Font(options(height, styleFlags));
}

} // namespace klangfont
