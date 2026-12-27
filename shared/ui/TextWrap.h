#pragma once

#include <juce_graphics/juce_graphics.h>

// Line breaking helpers shared by Film text layouts.
namespace polyui
{

// Greedy word wrap for a fixed width, avoiding a single orphan word on the
// last line of a multi-line paragraph: when the natural last line would hold
// only one word, the last word of the previous line is pulled down with it
// (as long as the resulting two-word line still fits). Explicit line breaks
// in the input stay as hard paragraph boundaries.
inline juce::String preventWidowLine(const juce::String& text,
                                     const juce::Font& font,
                                     float maxWidth)
{
    if (maxWidth <= 1.0f || text.isEmpty())
        return text;

    const auto measure = [&font](const juce::String& s)
    {
        return juce::GlyphArrangement::getStringWidth(font, s);
    };

    const auto paragraphs = juce::StringArray::fromLines(text);
    juce::StringArray outLines;

    for (const auto& rawParagraph : paragraphs)
    {
        const auto paragraph = rawParagraph.trim();

        if (paragraph.isEmpty())
        {
            outLines.add({});
            continue;
        }

        auto words = juce::StringArray::fromTokens(paragraph, " ", "\"");
        words.removeEmptyStrings();

        if (words.size() <= 1)
        {
            outLines.add(paragraph);
            continue;
        }

        juce::StringArray lines;
        juce::String current;
        for (const auto& word : words)
        {
            const auto candidate =
                current.isEmpty() ? word : current + " " + word;

            if (current.isNotEmpty() && measure(candidate) > maxWidth)
            {
                lines.add(current);
                current = word;
            }
            else
            {
                current = candidate;
            }
        }
        if (current.isNotEmpty())
            lines.add(current);

        if (lines.size() >= 2)
        {
            auto lastWords =
                juce::StringArray::fromTokens(lines[lines.size() - 1],
                                              " ", "\"");
            lastWords.removeEmptyStrings();
            auto prevWords =
                juce::StringArray::fromTokens(lines[lines.size() - 2],
                                              " ", "\"");
            prevWords.removeEmptyStrings();

            if (lastWords.size() == 1 && prevWords.size() >= 2)
            {
                const auto moved = prevWords[prevWords.size() - 1];
                const auto candidateLast = moved + " " + lastWords[0];

                if (measure(candidateLast) <= maxWidth)
                {
                    prevWords.remove(prevWords.size() - 1);
                    lines.set(lines.size() - 2,
                              prevWords.joinIntoString(" "));
                    lines.set(lines.size() - 1, candidateLast);
                }
            }
        }

        for (const auto& line : lines)
            outLines.add(line);
    }

    return outLines.joinIntoString("\n");
}

} // namespace polyui
