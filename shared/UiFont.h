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

namespace klangfont
{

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

inline juce::Font font(float height, int styleFlags = juce::Font::plain)
{
    return juce::Font(options(height, styleFlags));
}

} // namespace klangfont
