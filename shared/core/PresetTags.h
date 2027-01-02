#pragma once

#include <juce_core/juce_core.h>

#include <algorithm>
#include <vector>

// Preset tag metadata helpers. Tags are stored as a comma separated attribute
// ("tags") on the preset XML root and edited as chips in the save dialogs and
// filtered in the preset browser. Kept header-only so the editor, the save
// dialog and isolated unit tests can share one normalisation rule set.
namespace klangtags
{

inline constexpr int kMaxTagLength = 24;

// Trims, collapses whitespace and rejects reserved/invalid values.
// Returns an empty string for a tag that must not be stored.
inline juce::String normalizeTag(const juce::String& raw)
{
    juce::String cleaned;

    for (int i = 0; i < raw.length(); ++i)
    {
        const auto c = raw[i];

        if (c == ',' || c == ';')
            cleaned += ' ';
        else if (c >= ' ' || c == '\t')
            cleaned += c;
    }

    cleaned = cleaned.trim();

    juce::String collapsed;
    bool lastWasSpace = false;

    for (int i = 0; i < cleaned.length(); ++i)
    {
        const auto c = cleaned[i];
        const bool isSpace = c == ' ' || c == '\t';

        if (isSpace)
        {
            if (! lastWasSpace && collapsed.isNotEmpty())
                collapsed += ' ';

            lastWasSpace = true;
        }
        else
        {
            collapsed += c;
            lastWasSpace = false;
        }
    }

    collapsed = collapsed.trim().substring(0, kMaxTagLength).trim();

    if (collapsed.isEmpty() || collapsed.equalsIgnoreCase("ALL")
        || collapsed.equalsIgnoreCase("All Tags"))
        return {};

    return collapsed;
}

inline bool isValidTag(const juce::String& tag)
{
    return tag.isNotEmpty() && ! tag.equalsIgnoreCase("ALL")
           && ! tag.equalsIgnoreCase("All Tags");
}

// Adds a tag to the list if it is valid and not already present
// (case-insensitive). Returns the stored spelling or an empty string.
inline juce::String addUnique(juce::StringArray& tags, const juce::String& raw)
{
    const auto tag = normalizeTag(raw);

    if (tag.isEmpty())
        return {};

    for (const auto& existing : tags)
        if (existing.equalsIgnoreCase(tag))
            return {};

    tags.add(tag);
    return tag;
}

inline juce::StringArray parse(const juce::String& serialized)
{
    juce::StringArray result;
    auto parts = juce::StringArray::fromTokens(serialized, ",", "");
    parts.removeEmptyStrings();

    for (const auto& part : parts)
        addUnique(result, part);

    return result;
}

inline juce::String serialize(const juce::StringArray& tags)
{
    juce::StringArray normalized;

    for (const auto& tag : tags)
        addUnique(normalized, tag);

    return normalized.joinIntoString(", ");
}

// Sorted completion candidates from the known tags that match the typed
// prefix/substring and are not already applied. Prefix matches come first.
inline std::vector<juce::String> suggestionsFor(
    const std::vector<juce::String>& knownTags,
    const juce::StringArray& appliedTags,
    const juce::String& typed)
{
    const auto needle = typed.trim();
    std::vector<juce::String> prefixMatches;
    std::vector<juce::String> containsMatches;

    if (needle.isEmpty())
        return {};

    for (const auto& candidate : knownTags)
    {
        if (! isValidTag(candidate)
            || appliedTags.contains(candidate, true)
            || candidate.equalsIgnoreCase(needle))
            continue;

        if (candidate.startsWithIgnoreCase(needle))
            prefixMatches.push_back(candidate);
        else if (candidate.containsIgnoreCase(needle))
            containsMatches.push_back(candidate);
    }

    auto byName = [](const juce::String& a, const juce::String& b)
    {
        return a.compareIgnoreCase(b) < 0;
    };

    std::sort(prefixMatches.begin(), prefixMatches.end(), byName);
    std::sort(containsMatches.begin(), containsMatches.end(), byName);
    prefixMatches.insert(prefixMatches.end(), containsMatches.begin(),
                         containsMatches.end());
    return prefixMatches;
}

} // namespace klangtags
