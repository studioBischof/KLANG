#pragma once

#include <juce_core/juce_core.h>

// Pure helpers for preset names and preset XML files. Kept header-only so the
// isolated unit tests can exercise them without creating an editor.
namespace klang
{

inline juce::String sanitizePresetFileName(const juce::String& raw)
{
    // Characters allowed in manually entered preset/folder names. Names are
    // kept XML-safe by JUCE's XML writer; '&' is explicitly supported and
    // escaped as XML entity. All other special characters stay rejected by
    // validatePresetNameInput() in the save/rename dialogs.
    const auto isAllowed = [](juce::juce_wchar c)
    {
        return juce::CharacterFunctions::isLetterOrDigit(c)
               || c == ' ' || c == '_' || c == '-' || c == '+'
               || c == '&';
    };

    juce::String name;
    name.preallocateBytes(raw.getNumBytesAsUTF8());

    for (int i = 0; i < raw.length(); ++i)
        if (isAllowed(raw[i]))
            name += raw.substring(i, i + 1);

    name = name.trim().substring(0, 96).trim();
    return name.trimCharactersAtEnd(" .");
}

inline juce::String validatePresetNameInput(const juce::String& raw)
{
    const auto trimmed = raw.trim();

    if (trimmed.isEmpty())
        return "Name cannot be empty.";

    if (trimmed.length() > 96)
        return "Name is too long (maximum 96 characters).";

    for (int i = 0; i < trimmed.length(); ++i)
    {
        const auto c = trimmed[i];

        if (! (juce::CharacterFunctions::isLetterOrDigit(c)
               || c == ' ' || c == '_' || c == '-' || c == '+'
               || c == '&'))
            return "Only letters, numbers, spaces, _ - + and & are allowed.";
    }

    return {};
}

// Preset files store the relative preset key in an XML attribute. JUCE's
// XML writer escapes it correctly, but older preset files (for example
// "High&Saw.xml") can contain a bare '&' that makes the document malformed.
// Windows allows '&' (and other XML-safe punctuation) in file names, so parse
// such legacy presets by escaping bare ampersands that are not already XML
// character/entity references before retrying the parse.
inline std::unique_ptr<juce::XmlElement> parsePresetXmlFile(
    const juce::File& file)
{
    if (! file.existsAsFile())
        return {};

    const auto text = file.loadFileAsString();

    if (text.isEmpty())
        return {};

    juce::String repaired;
    repaired.preallocateBytes(text.getNumBytesAsUTF8() + 64);

    const auto isAsciiDigit = [](juce::juce_wchar c)
    {
        return c >= '0' && c <= '9';
    };
    const auto isAsciiHexDigit = [](juce::juce_wchar c)
    {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')
               || (c >= 'A' && c <= 'F');
    };

    const int len = text.length();

    for (int i = 0; i < len; ++i)
    {
        if (text[i] != '&')
        {
            repaired += text.substring(i, i + 1);
            continue;
        }

        int semi = -1;
        const int limit = juce::jmin(len, i + 16);

        for (int j = i + 1; j < limit; ++j)
        {
            const auto c = text[j];

            if (c == ';')
            {
                semi = j;
                break;
            }

            if (! (isAsciiDigit(c) || (c >= 'a' && c <= 'z')
                   || (c >= 'A' && c <= 'Z') || c == '#'))
                break;
        }

        bool validEntity = false;

        if (semi > i + 1)
        {
            const auto body = text.substring(i + 1, semi);

            if (body == "amp" || body == "lt" || body == "gt"
                || body == "quot" || body == "apos")
            {
                validEntity = true;
            }
            else if (body.startsWith("#x") || body.startsWith("#X"))
            {
                validEntity = body.length() > 2;
                for (int k = 2; k < body.length() && validEntity; ++k)
                    if (! isAsciiHexDigit(body[k]))
                        validEntity = false;
            }
            else if (body.startsWith("#"))
            {
                validEntity = body.length() > 1;
                for (int k = 1; k < body.length() && validEntity; ++k)
                    if (! isAsciiDigit(body[k]))
                        validEntity = false;
            }
        }

        if (validEntity)
        {
            repaired += text.substring(i, semi + 1);
            i = semi;
        }
        else
        {
            repaired += "&amp;";
        }
    }

    // JUCE parses some bare '&' sequences leniently but corrupts the entity
    // that follows, so parse the repaired copy whenever the scan changed
    // anything. Untouched files take the regular file parser path.
    if (repaired == text)
        return juce::XmlDocument::parse(file);

    return juce::XmlDocument::parse(repaired);
}

} // namespace klang
