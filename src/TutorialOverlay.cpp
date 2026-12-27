#include "TutorialOverlay.h"

#include "KlangTutorialsData.h"
#include "PluginLookAndFeel.h"
#include "ui/PolyWidgets.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace polytheme;

namespace
{
// Closed dropdowns use the LookAndFeel combo font (16 pt at 28 px height).
// Tutorial text never goes below that size.
constexpr float tutorialBodySize = 16.0f;

// --- Embedded / external tutorial resources -------------------------------

bool findEmbeddedResource(const juce::String& requested, const char*& data,
                          int& size)
{
    const auto wanted = juce::File(requested).getFileName();

    for (int i = 0; i < KlangTutorials::namedResourceListSize; ++i)
    {
        const auto* original = KlangTutorials::originalFilenames[i];

        if (original == nullptr)
            continue;

        const juce::String originalName = juce::String::fromUTF8(original);
        const bool matchesFull = originalName.equalsIgnoreCase(requested);
        const bool matchesBase =
            juce::File(originalName).getFileName().equalsIgnoreCase(wanted)
            || originalName.equalsIgnoreCase(wanted);

        if (! matchesFull && ! matchesBase)
            continue;

        const auto* resourceName = KlangTutorials::namedResourceList[i];

        if (resourceName == nullptr)
            continue;

        data = KlangTutorials::getNamedResource(resourceName, size);

        if (data != nullptr && size > 0)
            return true;
    }

    return false;
}

juce::File tutorialUserDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("KLANG")
        .getChildFile("Tutorials");
}

bool loadTutorialText(const juce::String& requested, juce::String& text,
                      juce::File& baseDir)
{
    const auto tryFile = [&text, &baseDir](const juce::File& file)
    {
        if (! file.existsAsFile())
            return false;

        auto loaded = file.loadFileAsString();

        if (loaded.isEmpty())
            return false;

        text = loaded;
        baseDir = file.getParentDirectory();
        return true;
    };

    const auto userDir = tutorialUserDirectory();
    const auto cwd = juce::File::getCurrentWorkingDirectory();

    // Live copy first: editing Documents/KLANG/Tutorials/<name> (or the
    // relative dev path) is picked up without rebuilding the plugin.
    if (tryFile(userDir.getChildFile(requested)))
        return true;

    const juce::File direct(requested);

    if (juce::File::isAbsolutePath(requested) && tryFile(direct))
        return true;

    if (tryFile(cwd.getChildFile(requested)))
        return true;

    if (tryFile(cwd.getChildFile("docs").getChildFile(requested)))
        return true;

    const char* data = nullptr;
    int size = 0;

    if (findEmbeddedResource(requested, data, size))
    {
        text = juce::String::fromUTF8(data, size);
        baseDir = userDir;
        return text.isNotEmpty();
    }

    return false;
}

struct TutorialAsset
{
    juce::MemoryBlock data;
    bool ok = false;
};

TutorialAsset loadTutorialAsset(const juce::String& path,
                                const juce::File& baseDir)
{
    TutorialAsset asset;
    const juce::File direct(path);

    if (juce::File::isAbsolutePath(path))
    {
        if (direct.existsAsFile())
            asset.ok = direct.loadFileAsData(asset.data);

        return asset;
    }

    const auto userDir = tutorialUserDirectory();
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const std::array<juce::File, 4> candidates{
        baseDir.getChildFile(path),
        userDir.getChildFile(path),
        cwd.getChildFile(path),
        cwd.getChildFile("docs").getChildFile(path)
    };

    for (const auto& candidate : candidates)
    {
        if (candidate.existsAsFile())
        {
            asset.ok = candidate.loadFileAsData(asset.data);
            return asset;
        }
    }

    const char* data = nullptr;
    int size = 0;

    if (findEmbeddedResource(path, data, size))
    {
        asset.data.replaceAll(data, (size_t) size);
        asset.ok = true;
    }

    return asset;
}

bool looksLikeSvg(const juce::String& path, const juce::MemoryBlock& data)
{
    if (path.endsWithIgnoreCase(".svg"))
        return true;

    const auto limit =
        juce::jmin((size_t) data.getSize(), (size_t) 512);
    const juce::String head(
        static_cast<const char*>(data.getData()), (int) limit);
    return head.containsIgnoreCase("<svg");
}

juce::String themeColourToken(juce::Colour colour)
{
    return "#" + colour.toDisplayString(false);
}

double parseSvgLength(const juce::String& text)
{
    juce::String number;

    for (int i = 0; i < text.length(); ++i)
        if ((text[i] >= '0' && text[i] <= '9') || text[i] == '.'
            || text[i] == '-')
            number += juce::String::charToString(text[i]);

    return number.getDoubleValue();
}

// --- Inline Markdown -------------------------------------------------------

juce::FontOptions inlineOptions(float size, bool bold, bool italic,
                                bool code)
{
    if (code)
        return juce::FontOptions(size).withName(
            juce::Font::getDefaultMonospacedFontName());

    int style = juce::Font::plain;

    if (bold)
        style |= juce::Font::bold;

    if (italic)
        style |= juce::Font::italic;

    return klangfont::options(size, style);
}

juce::Font inlineFont(float size, bool bold, bool italic, bool code)
{
    return juce::Font(inlineOptions(size, bold, italic, code));
}

void appendInlineRuns(juce::AttributedString& out, const juce::String& s,
                      float size, juce::Colour colour, bool bold, bool italic,
                      bool link)
{
    juce::String buffer;

    const auto flush = [&]
    {
        if (buffer.isEmpty())
            return;

        auto options = inlineOptions(size, bold, italic, false);

        if (link)
            options = options.withUnderline(true);

        out.append(buffer, juce::Font(options),
                   link ? polytheme::accent : colour);
        buffer.clear();
    };

    const int n = s.length();

    for (int i = 0; i < n;)
    {
        const juce::juce_wchar c = s[i];

        if (c == '\\' && i + 1 < n)
        {
            buffer += juce::String::charToString(s[i + 1]);
            i += 2;
            continue;
        }

        if (c == '`')
        {
            const int end = s.indexOfChar(i + 1, '`');

            if (end > i + 1)
            {
                flush();
                out.append(s.substring(i + 1, end),
                           inlineFont(size, false, false, true),
                           polytheme::accent);
                i = end + 1;
                continue;
            }
        }

        if (c == '*' && i + 1 < n && s[i + 1] == '*')
        {
            flush();
            bold = ! bold;
            i += 2;
            continue;
        }

        if (c == '_' && i + 1 < n && s[i + 1] == '_')
        {
            flush();
            bold = ! bold;
            i += 2;
            continue;
        }

        if (c == '*')
        {
            flush();
            italic = ! italic;
            ++i;
            continue;
        }

        if (c == '_')
        {
            const bool prevAlnum =
                i > 0 && juce::CharacterFunctions::isLetterOrDigit(s[i - 1]);
            const bool nextAlnum =
                i + 1 < n
                && juce::CharacterFunctions::isLetterOrDigit(s[i + 1]);

            if (! prevAlnum && ! nextAlnum)
            {
                flush();
                italic = ! italic;
                ++i;
                continue;
            }
        }

        if (c == '[')
        {
            const int close = s.indexOfChar(i + 1, ']');

            if (close > i && close + 1 < n && s[close + 1] == '(')
            {
                const int pclose = s.indexOfChar(close + 2, ')');

                if (pclose > close + 1)
                {
                    flush();
                    appendInlineRuns(out, s.substring(i + 1, close),
                                     size, colour, bold, italic, true);
                    i = pclose + 1;
                    continue;
                }
            }
        }

        buffer += juce::String::charToString(c);
        ++i;
    }

    flush();
}

juce::AttributedString makeInlineAttributed(const juce::String& text,
                                            float size, juce::Colour colour,
                                            bool bold = false,
                                            bool italic = false,
                                            float lineSpacing = 2.0f)
{
    juce::AttributedString out;
    out.setWordWrap(juce::AttributedString::byWord);
    out.setJustification(juce::Justification::topLeft);
    out.setLineSpacing(lineSpacing);
    appendInlineRuns(out, text, size, colour, bold, italic, false);
    return out;
}

juce::String plainTextOfMarkdown(const juce::String& s)
{
    juce::String out;
    bool code = false;
    const int n = s.length();

    for (int i = 0; i < n;)
    {
        const juce::juce_wchar c = s[i];

        if (c == '`')
        {
            code = ! code;
            ++i;
            continue;
        }

        if (! code && c == '\\' && i + 1 < n)
        {
            out += juce::String::charToString(s[i + 1]);
            i += 2;
            continue;
        }

        if (! code && ((c == '*' && i + 1 < n && s[i + 1] == '*')
                       || (c == '_' && i + 1 < n && s[i + 1] == '_')))
        {
            i += 2;
            continue;
        }

        if (! code && (c == '*' || c == '_'))
        {
            ++i;
            continue;
        }

        if (! code && c == '[')
        {
            const int close = s.indexOfChar(i + 1, ']');

            if (close > i)
            {
                out += s.substring(i + 1, close);
                int next = close + 1;

                if (next < n && s[next] == '(')
                {
                    const int pclose = s.indexOfChar(next + 1, ')');

                    if (pclose > next)
                        next = pclose + 1;
                }

                i = next;
                continue;
            }
        }

        out += juce::String::charToString(c);
        ++i;
    }

    return out;
}

// --- Block parsing helpers -------------------------------------------------

int leadingSpaces(const juce::String& line)
{
    int count = 0;

    while (count < line.length()
           && (line[count] == ' ' || line[count] == '\t'))
    {
        count += line[count] == '\t' ? 4 : 1;
    }

    return count;
}

struct ListMarker
{
    bool ok = false;
    bool ordered = false;
    int number = 1;
    int indent = 0;
    juce::String text;
};

ListMarker parseListMarker(const juce::String& line)
{
    ListMarker info;
    const int pos = leadingSpaces(line);

    if (pos >= line.length())
        return info;

    // leadingSpaces counts tab expansion; find the actual character index.
    int actualPos = 0;
    int columns = 0;

    while (actualPos < line.length() && columns < pos)
    {
        if (line[actualPos] == '\t')
            columns += 4;
        else if (line[actualPos] == ' ')
            ++columns;
        else
            break;

        ++actualPos;
    }

    info.indent = columns;
    const juce::String rest = line.substring(actualPos);

    if (rest.startsWith("- ") || rest.startsWith("* ")
        || rest.startsWith("+ "))
    {
        info.ok = true;
        info.ordered = false;
        info.text = rest.substring(2).trim();
        return info;
    }

    int digits = 0;

    while (digits < rest.length() && rest[digits] >= '0'
           && rest[digits] <= '9')
        ++digits;

    if (digits > 0 && digits + 1 < rest.length() && rest[digits] == '.'
        && rest[digits + 1] == ' ')
    {
        info.ok = true;
        info.ordered = true;
        info.number = rest.substring(0, digits).getIntValue();
        info.text = rest.substring(digits + 2).trim();
    }

    return info;
}

bool isHorizontalRule(const juce::String& text)
{
    const juce::String t = text.trim();

    if (t.length() < 3)
        return false;

    juce::juce_wchar marker = 0;
    int count = 0;

    for (int i = 0; i < t.length(); ++i)
    {
        const juce::juce_wchar c = t[i];

        if (c == ' ' || c == '\t')
            continue;

        if (c != '-' && c != '*' && c != '_')
            return false;

        if (marker == 0)
            marker = c;
        else if (c != marker)
            return false;

        ++count;
    }

    return count >= 3;
}

bool isTableSeparator(const juce::String& text)
{
    const juce::String t = text.trim();
    bool sawDash = false;

    for (int i = 0; i < t.length(); ++i)
    {
        const juce::juce_wchar c = t[i];

        if (c == ' ' || c == '\t' || c == '|' || c == ':')
            continue;

        if (c == '-')
        {
            sawDash = true;
            continue;
        }

        return false;
    }

    return sawDash;
}

bool isTableLine(const juce::String& line)
{
    return line.trim().startsWith("|");
}

bool parseImageLine(const juce::String& line, juce::String& alt,
                    juce::String& path)
{
    const juce::String t = line.trim();

    if (! t.startsWith("!["))
        return false;

    const int close = t.indexOfChar(2, ']');

    if (close < 2 || close + 1 >= t.length() || t[close + 1] != '(')
        return false;

    const int end = t.lastIndexOfChar(')');

    if (end <= close + 1)
        return false;

    if (! t.substring(end + 1).trim().isEmpty())
        return false;

    alt = t.substring(2, close).trim();
    path = t.substring(close + 2, end).trim();

    if (path.startsWith("<") && path.endsWith(">"))
        path = path.substring(1, path.length() - 1);

    // Drop an optional markdown title after the path: ![alt](path "title").
    const int quote = path.indexOfAnyOf("\"'", 0, false);

    if (quote > 0 && path[quote - 1] == ' ')
        path = path.substring(0, quote - 1).trim();

    return path.isNotEmpty();
}

std::vector<juce::String> splitTableRow(const juce::String& line)
{
    juce::String t = line.trim();

    if (t.startsWith("|"))
        t = t.substring(1);

    if (t.endsWith("|"))
        t = t.dropLastCharacters(1);

    std::vector<juce::String> cells;
    juce::String current;

    for (int i = 0; i < t.length(); ++i)
    {
        const juce::juce_wchar c = t[i];

        if (c == '\\' && i + 1 < t.length() && t[i + 1] == '|')
        {
            current += "|";
            ++i;
            continue;
        }

        if (c == '|')
        {
            cells.push_back(current.trim());
            current.clear();
            continue;
        }

        current += juce::String::charToString(c);
    }

    cells.push_back(current.trim());
    return cells;
}

bool isHeadingLine(const juce::String& line, int& level,
                   juce::String& headingText)
{
    const juce::String t = line.trimStart();

    if (! t.startsWith("#"))
        return false;

    int count = 0;

    while (count < t.length() && count < 6 && t[count] == '#')
        ++count;

    if (count == 0
        || (count < t.length() && t[count] != ' ' && t[count] != '\t'))
        return false;

    level = count;
    headingText = t.substring(count).trim();

    while (headingText.endsWithChar('#'))
        headingText = headingText.dropLastCharacters(1);

    headingText = headingText.trim();
    return true;
}

bool isFenceLine(const juce::String& line, juce::String& fence)
{
    const juce::String t = line.trimStart();

    if (t.startsWith("```"))
    {
        fence = "```";
        return true;
    }

    if (t.startsWith("~~~"))
    {
        fence = "~~~";
        return true;
    }

    return false;
}

bool isBlockStartLine(const juce::String& line)
{
    const juce::String trimmed = line.trim();

    if (trimmed.isEmpty())
        return true;

    int level = 0;
    juce::String heading;
    juce::String fence;
    juce::String alt;
    juce::String path;

    if (isHeadingLine(line, level, heading))
        return true;

    if (isHorizontalRule(trimmed))
        return true;

    if (isFenceLine(line, fence))
        return true;

    if (parseListMarker(line).ok)
        return true;

    if (trimmed.startsWith(">"))
        return true;

    if (isTableLine(line))
        return true;

    if (parseImageLine(trimmed, alt, path))
        return true;

    return false;
}

std::vector<juce::String> splitLines(const juce::String& text)
{
    std::vector<juce::String> lines;
    int start = 0;

    for (int i = 0; i <= text.length(); ++i)
    {
        if (i == text.length() || text[i] == '\n')
        {
            auto line = text.substring(start, i);

            if (line.endsWithChar('\r'))
                line = line.dropLastCharacters(1);

            lines.push_back(line);
            start = i + 1;
        }
    }

    return lines;
}

juce::String joinLines(const std::vector<juce::String>& lines)
{
    juce::String out;

    for (size_t i = 0; i < lines.size(); ++i)
    {
        if (i > 0)
            out += "\n";

        out += lines[i];
    }

    return out;
}
} // namespace

//==============================================================================
// Tutorial image (bitmap or theme-coloured SVG vector)
//==============================================================================

class TutorialImage
{
public:
    TutorialImage() = default;

    bool load(const juce::String& path, const juce::File& baseDir)
    {
        kind = Kind::None;
        bitmap = {};
        svgTemplate.clear();
        svgDrawable.reset();
        intrinsicWidth = 0;
        intrinsicHeight = 0;

        const auto asset = loadTutorialAsset(path, baseDir);

        if (! asset.ok || asset.data.getSize() == 0)
            return false;

        if (looksLikeSvg(path, asset.data))
        {
            svgTemplate = juce::String::fromUTF8(
                static_cast<const char*>(asset.data.getData()),
                (int) asset.data.getSize());

            const auto xml =
                juce::XmlDocument::parse(svgTemplate);

            if (xml != nullptr)
            {
                intrinsicWidth = juce::roundToInt(
                    parseSvgLength(xml->getStringAttribute("width")));
                intrinsicHeight = juce::roundToInt(
                    parseSvgLength(xml->getStringAttribute("height")));

                if ((intrinsicWidth <= 0 || intrinsicHeight <= 0)
                    && xml->hasAttribute("viewBox"))
                {
                    const auto parts = juce::StringArray::fromTokens(
                        xml->getStringAttribute("viewBox"), " ,", "");
                    juce::StringArray clean;

                    for (const auto& part : parts)
                        if (part.isNotEmpty())
                            clean.add(part);

                    if (clean.size() == 4)
                    {
                        intrinsicWidth = juce::roundToInt(
                            clean[2].getDoubleValue());
                        intrinsicHeight = juce::roundToInt(
                            clean[3].getDoubleValue());
                    }
                }
            }

            if (intrinsicWidth <= 0)
                intrinsicWidth = 760;

            if (intrinsicHeight <= 0)
                intrinsicHeight = 330;

            kind = Kind::Svg;

            if (! rebuildSvg())
            {
                kind = Kind::None;
                return false;
            }

            return true;
        }

        bitmap = juce::ImageFileFormat::loadFrom(
            asset.data.getData(), asset.data.getSize());

        if (! bitmap.isValid())
            return false;

        intrinsicWidth = bitmap.getWidth();
        intrinsicHeight = bitmap.getHeight();
        kind = Kind::Bitmap;
        return true;
    }

    void applyTheme()
    {
        if (kind == Kind::Svg)
            rebuildSvg();
    }

    bool isValid() const { return kind != Kind::None; }
    int width() const { return intrinsicWidth; }
    int height() const { return intrinsicHeight; }

    void draw(juce::Graphics& g, juce::Rectangle<float> area) const
    {
        if (kind == Kind::Bitmap && bitmap.isValid())
        {
            g.drawImageWithin(
                bitmap, juce::roundToInt(area.getX()),
                juce::roundToInt(area.getY()),
                juce::roundToInt(area.getWidth()),
                juce::roundToInt(area.getHeight()),
                juce::RectanglePlacement::centred, false);
        }
        else if (kind == Kind::Svg && svgDrawable != nullptr)
        {
            svgDrawable->drawWithin(g, area, juce::RectanglePlacement::centred,
                                    1.0f);
        }
    }

private:
    enum class Kind : uint8_t
    {
        None,
        Bitmap,
        Svg
    };

    bool rebuildSvg()
    {
        if (svgTemplate.isEmpty())
            return false;

        // SVGs stay valid standalone files with a neutral grey default
        // palette; these sentinel colours are remapped to the active theme
        // roles here, so previews and external viewers never see placeholders.
        auto coloured = svgTemplate;
        coloured = coloured.replace("#1C1C1C", "{{panel}}");
        coloured = coloured.replace("#2A2A2A", "{{control}}");
        coloured = coloured.replace("#F2F2F2", "{{text}}");
        coloured = coloured.replace("#A6A6A6", "{{muted}}");
        coloured = coloured.replace("#C8C8C8", "{{accent}}");
        coloured = coloured.replace("#505050", "{{stroke}}");
        coloured = coloured.replace("{{panel}}", themeColourToken(roles::panelFill()));
        coloured = coloured.replace("{{control}}", themeColourToken(roles::controlFill()));
        coloured = coloured.replace("{{text}}", themeColourToken(roles::textPrimary()));
        coloured = coloured.replace("{{muted}}", themeColourToken(roles::textMuted()));
        coloured = coloured.replace("{{accent}}", themeColourToken(roles::accentInk()));
        coloured = coloured.replace("{{stroke}}", themeColourToken(roles::stroke()));

        auto xml = juce::XmlDocument::parse(coloured);

        if (xml == nullptr)
            return false;

        svgDrawable = juce::Drawable::createFromSVG(*xml);
        return svgDrawable != nullptr;
    }

    Kind kind = Kind::None;
    juce::Image bitmap;
    juce::String svgTemplate;
    std::unique_ptr<juce::Drawable> svgDrawable;
    int intrinsicWidth = 0;
    int intrinsicHeight = 0;
};

//==============================================================================
// Markdown document view
//==============================================================================

class TutorialMarkdownContent : public juce::Component
{
public:
    struct TocEntry
    {
        int level = 2;
        juce::String text;
        int targetBlockIndex = -1;
    };

    struct Block
    {
        enum class Kind : uint8_t
        {
            Heading,
            Paragraph,
            ListItem,
            CodeBlock,
            Table,
            Image,
            Rule,
            TableOfContents
        };

        Kind kind = Kind::Paragraph;
        int level = 0;
        int quoteLevel = 0;
        bool ordered = false;
        int orderNumber = 1;

        juce::String text;
        juce::String raw;
        juce::String imagePath;
        juce::String imageAlt;

        std::vector<std::vector<juce::String>> table;
        std::vector<float> colWidths;
        std::vector<float> rowHeights;
        std::vector<std::vector<std::unique_ptr<juce::TextLayout>>>
            cellLayouts;

        std::vector<TocEntry> tocEntries;
        std::vector<std::unique_ptr<juce::TextLayout>> tocLayouts;
        std::vector<juce::Rectangle<float>> tocBounds;
        int tocTitleY = 0;

        std::unique_ptr<juce::TextLayout> layout;
        std::unique_ptr<juce::TextLayout> markerLayout;

        std::shared_ptr<TutorialImage> image;
        bool imageTried = false;
        bool hasImage = false;
        juce::Rectangle<float> imageBounds;

        float y = 0.0f;
        float height = 0.0f;
        float textX = 0.0f;
        float textWidth = 0.0f;
        float markerX = 0.0f;
    };

    void loadMarkdown(const juce::String& markdown,
                      const juce::String& documentId,
                      const juce::File& baseDir)
    {
        documentTitle = juce::File(documentId).getFileNameWithoutExtension();
        documentBaseDir = baseDir;
        blocks.clear();
        parseLines(splitLines(markdown), 0);

        for (const auto& block : blocks)
        {
            if (block.kind == Block::Kind::Heading)
            {
                const auto title = plainTextOfMarkdown(block.text);

                if (title.isNotEmpty())
                {
                    documentTitle = title;
                    break;
                }
            }
        }

        // The floating window header already shows the document title; do
        // not repeat an opening H1 as a second large heading in the body.
        if (! blocks.empty() && blocks.front().kind == Block::Kind::Heading
            && blocks.front().level == 1)
            blocks.erase(blocks.begin());

        // Longer tutorials get a clickable table of contents at the top,
        // built automatically from their section headings. A document needs
        // at least three sections before it is worth the space.
        std::vector<TocEntry> entries;

        for (size_t index = 0; index < blocks.size(); ++index)
        {
            const auto& block = blocks[index];

            if (block.kind == Block::Kind::Heading && block.quoteLevel == 0
                && block.level >= 2 && block.level <= 3)
            {
                const auto heading = plainTextOfMarkdown(block.text).trim();

                if (heading.isNotEmpty())
                    entries.push_back(
                        { block.level, heading, (int) index + 1 });
            }
        }

        if (entries.size() >= 3)
        {
            Block toc;
            toc.kind = Block::Kind::TableOfContents;
            toc.tocEntries = std::move(entries);
            blocks.insert(blocks.begin(), std::move(toc));
        }

        hoveredTocBlock = -1;
        hoveredTocEntry = -1;

        if (contentWidth > 0)
            layoutBlocks();
        else
            setSize(1, 1);
    }

    juce::String title() const { return documentTitle; }
    int requiredHeight() const { return contentHeight; }

    void applyTheme()
    {
        for (auto& block : blocks)
            if (block.image != nullptr)
                block.image->applyTheme();

        if (contentWidth > 0)
            layoutBlocks();

        repaint();
    }

    void setContentWidth(int width)
    {
        width = juce::jmax(1, width);

        if (width == contentWidth)
            return;

        contentWidth = width;
        layoutBlocks();
    }

    std::function<void(std::shared_ptr<TutorialImage>, const juce::String&)>
        onImageClicked;
    std::function<void(int)> onScrollRequested;

    void mouseMove(const juce::MouseEvent& e) override
    {
        int tocBlock = -1;
        int tocEntry = -1;
        const auto* toc = tocAt(e.getPosition(), tocBlock, tocEntry);

        if (tocBlock != hoveredTocBlock || tocEntry != hoveredTocEntry)
        {
            hoveredTocBlock = tocBlock;
            hoveredTocEntry = tocEntry;
            repaint();
        }

        setMouseCursor(toc != nullptr || imageAt(e.getPosition()) != nullptr
                           ? juce::MouseCursor::PointingHandCursor
                           : juce::MouseCursor::NormalCursor);
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (hoveredTocBlock >= 0 || hoveredTocEntry >= 0)
        {
            hoveredTocBlock = -1;
            hoveredTocEntry = -1;
            repaint();
        }

        setMouseCursor(juce::MouseCursor::NormalCursor);
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;

        int tocBlockIndex = -1;
        int tocEntryIndex = -1;

        if (const auto* toc =
                tocAt(e.getPosition(), tocBlockIndex, tocEntryIndex);
            toc != nullptr && tocEntryIndex >= 0
            && tocEntryIndex < (int) toc->tocEntries.size())
        {
            const int target =
                toc->tocEntries[(size_t) tocEntryIndex].targetBlockIndex;

            if (target >= 0 && target < (int) blocks.size()
                && onScrollRequested != nullptr)
                onScrollRequested(
                    juce::roundToInt(blocks[(size_t) target].y));

            return;
        }

        const auto* block = imageAt(e.getPosition());

        if (block != nullptr && block->hasImage && block->image != nullptr
            && onImageClicked != nullptr)
            onImageClicked(block->image, block->imageAlt);
    }

    void paint(juce::Graphics& g) override
    {
        for (size_t blockIndex = 0; blockIndex < blocks.size(); ++blockIndex)
        {
            const auto& block = blocks[blockIndex];
            const float left = (float) block.quoteLevel * 10.0f;

            if (block.quoteLevel > 0)
            {
                for (int q = 0; q < block.quoteLevel; ++q)
                {
                    const float barX = (float) q * 10.0f + 2.0f;
                    g.setColour(roles::accentInk().withAlpha(0.55f));
                    g.fillRect(barX, block.y, 2.0f,
                               juce::jmax(1.0f, block.height));
                }
            }

            switch (block.kind)
            {
                case Block::Kind::Heading:
                case Block::Kind::Paragraph:
                    if (block.layout != nullptr)
                        block.layout->draw(
                            g, { block.textX, block.y, block.textWidth,
                                 block.height });
                    break;

                case Block::Kind::ListItem:
                    if (block.markerLayout != nullptr)
                        block.markerLayout->draw(
                            g, { block.markerX, block.y, 20.0f, block.height });

                    if (block.layout != nullptr)
                        block.layout->draw(
                            g, { block.textX, block.y, block.textWidth,
                                 block.height });
                    break;

                case Block::Kind::CodeBlock:
                {
                    const juce::Rectangle<float> box(
                        left, block.y,
                        (float) contentWidth - left,
                        juce::jmax(1.0f, block.height));

                    g.setColour(roles::controlFill().withAlpha(0.55f));
                    g.fillRect(box);
                    g.setColour(outline);
                    g.drawRect(box, 1.0f);

                    if (block.layout != nullptr)
                        block.layout->draw(
                            g, { block.textX, block.y + 8.0f,
                                 block.textWidth,
                                 juce::jmax(1.0f, block.height - 16.0f) });
                    break;
                }

                case Block::Kind::Table:
                {
                    float rowY = block.y;
                    const int rows = (int) block.rowHeights.size();
                    const int cols = (int) block.colWidths.size();

                    for (int r = 0; r < rows; ++r)
                    {
                        const float rowH = block.rowHeights[(size_t) r];

                        if (r == 0)
                            g.setColour(roles::accentWash());
                        else if ((r % 2) == 0)
                            g.setColour(roles::rowStripe());
                        else
                            g.setColour(juce::Colours::transparentBlack);

                        if (r == 0 || (r % 2) == 0)
                            g.fillRect(left, rowY,
                                       (float) contentWidth - left, rowH);

                        float cellX = left;

                        for (int c = 0; c < cols; ++c)
                        {
                            const float cellW = block.colWidths[(size_t) c];

                            if (c < (int) block.cellLayouts[(size_t) r].size()
                                && block.cellLayouts[(size_t) r][(size_t) c]
                                       != nullptr)
                            {
                                block.cellLayouts[(size_t) r][(size_t) c]->draw(
                                    g, { cellX + 5.0f, rowY + 4.0f,
                                         juce::jmax(1.0f, cellW - 10.0f),
                                         juce::jmax(1.0f, rowH - 8.0f) });
                            }

                            cellX += cellW;
                        }

                        rowY += rowH;
                    }

                    // Horizontal separators and outer border. Skipping inner
                    // vertical rules keeps narrow tables readable.
                    g.setColour(outline.withAlpha(0.75f));
                    float lineY = block.y;

                    for (int r = 0; r <= rows; ++r)
                    {
                        g.drawHorizontalLine(
                            juce::roundToInt(lineY), left,
                            (float) contentWidth);

                        if (r < rows)
                            lineY += block.rowHeights[(size_t) r];
                    }

                    g.drawRect(juce::Rectangle<float>(
                                   left, block.y,
                                   juce::jmax(1.0f,
                                              (float) contentWidth - left),
                                   juce::jmax(1.0f, block.height)),
                               1.0f);

                    break;
                }

                case Block::Kind::Image:
                    if (block.hasImage && block.image != nullptr)
                    {
                        block.image->draw(g, block.imageBounds);
                        g.setColour(outline);
                        g.drawRect(block.imageBounds, 1.0f);
                    }
                    else if (block.layout != nullptr)
                    {
                        block.layout->draw(
                            g, { block.textX, block.y, block.textWidth,
                                 block.height });
                    }
                    break;

                case Block::Kind::TableOfContents:
                {
                    const juce::Rectangle<float> box(
                        left, block.y,
                        juce::jmax(1.0f, (float) contentWidth - left),
                        juce::jmax(1.0f, block.height));

                    g.setColour(roles::controlFill().withAlpha(0.45f));
                    g.fillRect(box);
                    g.setColour(outline.withAlpha(0.85f));
                    g.drawRect(box, 1.0f);

                    if (block.layout != nullptr)
                    {
                        block.layout->draw(
                            g, { block.textX, (float) block.tocTitleY,
                                 block.textWidth,
                                 juce::jmax(1.0f,
                                            block.layout->getHeight()) });
                        g.setColour(outline.withAlpha(0.6f));
                        g.drawHorizontalLine(
                            juce::roundToInt((float) block.tocTitleY
                                             + block.layout->getHeight()
                                             + 2.0f),
                            block.textX, block.textX + block.textWidth);
                    }

                    for (size_t i = 0; i < block.tocBounds.size(); ++i)
                    {
                        if ((int) blockIndex == hoveredTocBlock
                            && (int) i == hoveredTocEntry)
                        {
                            const auto& row = block.tocBounds[i];
                            g.setColour(roles::accentWash());
                            g.fillRect(juce::Rectangle<float>(
                                block.textX - 4.0f, row.getY() - 1.0f,
                                block.textWidth + 8.0f,
                                row.getHeight() + 2.0f));
                        }

                        if (i < block.tocLayouts.size()
                            && block.tocLayouts[i] != nullptr)
                            block.tocLayouts[i]->draw(
                                g, { block.tocBounds[i].getX(),
                                     block.tocBounds[i].getY(),
                                     block.tocBounds[i].getWidth(),
                                     block.tocBounds[i].getHeight() });
                    }

                    break;
                }

                case Block::Kind::Rule:
                    g.setColour(outline);
                    g.fillRect(left, block.y,
                               juce::jmax(1.0f, (float) contentWidth - left),
                               1.0f);
                    break;
            }
        }
    }

private:
    const Block* tocAt(const juce::Point<int>& position, int& blockIndex,
                       int& entryIndex) const
    {
        for (size_t bi = 0; bi < blocks.size(); ++bi)
        {
            const auto& block = blocks[bi];

            if (block.kind != Block::Kind::TableOfContents)
                continue;

            for (size_t i = 0; i < block.tocBounds.size(); ++i)
            {
                if (block.tocBounds[i].expanded(4.0f, 1.0f)
                        .contains(position.toFloat()))
                {
                    blockIndex = (int) bi;
                    entryIndex = (int) i;
                    return &block;
                }
            }
        }

        return nullptr;
    }

    const Block* imageAt(const juce::Point<int>& position) const
    {
        for (const auto& block : blocks)
            if (block.kind == Block::Kind::Image && block.hasImage
                && block.imageBounds.contains(position.toFloat()))
                return &block;

        return nullptr;
    }

    void parseLines(const std::vector<juce::String>& lines, int quoteLevel)
    {
        size_t i = 0;

        while (i < lines.size())
        {
            const auto& line = lines[i];
            const juce::String trimmed = line.trim();

            if (trimmed.isEmpty())
            {
                ++i;
                continue;
            }

            juce::String fence;

            if (isFenceLine(line, fence))
            {
                const juce::String t = line.trimStart();
                std::vector<juce::String> code;
                ++i;

                while (i < lines.size()
                       && ! lines[i].trimStart().startsWith(fence))
                {
                    code.push_back(lines[i]);
                    ++i;
                }

                if (i < lines.size())
                    ++i;

                Block b;
                b.kind = Block::Kind::CodeBlock;
                b.quoteLevel = quoteLevel;
                b.raw = joinLines(code);
                blocks.push_back(std::move(b));
                continue;
            }

            if (trimmed.startsWith(">"))
            {
                std::vector<juce::String> inner;

                while (i < lines.size())
                {
                    const juce::String t = lines[i].trimStart();

                    if (! t.startsWith(">"))
                        break;

                    juce::String stripped = t.substring(1);

                    if (stripped.startsWith(" "))
                        stripped = stripped.substring(1);

                    inner.push_back(stripped);
                    ++i;
                }

                if (! inner.empty())
                    parseLines(inner, quoteLevel + 1);

                continue;
            }

            int headingLevel = 0;
            juce::String headingText;

            if (isHeadingLine(line, headingLevel, headingText))
            {
                Block b;
                b.kind = Block::Kind::Heading;
                b.level = headingLevel;
                b.quoteLevel = quoteLevel;
                b.text = headingText;
                blocks.push_back(std::move(b));
                ++i;
                continue;
            }

            if (isHorizontalRule(trimmed))
            {
                Block b;
                b.kind = Block::Kind::Rule;
                b.quoteLevel = quoteLevel;
                blocks.push_back(std::move(b));
                ++i;
                continue;
            }

            if (isTableLine(line) && i + 1 < lines.size()
                && isTableSeparator(lines[i + 1].trim()))
            {
                Block b;
                b.kind = Block::Kind::Table;
                b.quoteLevel = quoteLevel;

                while (i < lines.size() && isTableLine(lines[i]))
                {
                    if (! isTableSeparator(lines[i].trim()))
                        b.table.push_back(splitTableRow(lines[i]));

                    ++i;
                }

                if (! b.table.empty())
                    blocks.push_back(std::move(b));

                continue;
            }

            juce::String imageAlt;
            juce::String imagePath;

            if (parseImageLine(trimmed, imageAlt, imagePath))
            {
                Block b;
                b.kind = Block::Kind::Image;
                b.quoteLevel = quoteLevel;
                b.imageAlt = imageAlt;
                b.imagePath = imagePath;
                blocks.push_back(std::move(b));
                ++i;
                continue;
            }

            const ListMarker marker = parseListMarker(line);

            if (marker.ok)
            {
                juce::String itemText = marker.text;
                ++i;

                while (i < lines.size() && ! lines[i].trim().isEmpty()
                       && ! isBlockStartLine(lines[i]))
                {
                    itemText += " " + lines[i].trim();
                    ++i;
                }

                Block b;
                b.kind = Block::Kind::ListItem;
                b.level = marker.indent / 2;
                b.quoteLevel = quoteLevel;
                b.ordered = marker.ordered;
                b.orderNumber = marker.number;
                b.text = itemText;
                blocks.push_back(std::move(b));
                continue;
            }

            // Paragraph: collect continuation lines until a blank line or a
            // block-starting construct.
            juce::String paragraph;

            while (i < lines.size())
            {
                if (lines[i].trim().isEmpty())
                    break;

                if (! paragraph.isEmpty() && isBlockStartLine(lines[i]))
                    break;

                if (! paragraph.isEmpty())
                    paragraph += " ";

                paragraph += lines[i].trim();
                ++i;
            }

            if (! paragraph.isEmpty())
            {
                Block b;
                b.kind = Block::Kind::Paragraph;
                b.quoteLevel = quoteLevel;
                b.text = paragraph;
                blocks.push_back(std::move(b));
            }
            else
            {
                ++i;
            }
        }
    }

    void layoutBlocks()
    {
        if (contentWidth <= 0)
            return;

        float y = 0.0f;
        bool first = true;

        const auto makeLayout =
            [](const juce::AttributedString& attributed, float maxWidth)
        {
            auto layout = std::make_unique<juce::TextLayout>();
            layout->createLayout(attributed, juce::jmax(10.0f, maxWidth));
            return layout;
        };

        for (auto& block : blocks)
        {
            if (! first && block.kind == Block::Kind::Heading
                && block.level <= 2)
                y += 6.0f;

            const float left = (float) block.quoteLevel * 10.0f;
            const float avail =
                juce::jmax(40.0f, (float) contentWidth - left);

            block.layout.reset();
            block.markerLayout.reset();
            block.cellLayouts.clear();
            block.colWidths.clear();
            block.rowHeights.clear();
            block.tocLayouts.clear();
            block.tocBounds.clear();
            block.imageBounds = {};
            block.textX = left;
            block.textWidth = avail;
            block.markerX = left;
            block.y = y;

            float after = 8.0f;

            switch (block.kind)
            {
                case Block::Kind::Heading:
                {
                    const float size = block.level <= 2 ? tutorialBodySize + 2.0f
                                                          : tutorialBodySize;
                    const auto colour = block.level <= 3 ? accent : text;
                    const auto attributed = makeInlineAttributed(
                        block.text, size, colour, true, false, 1.5f);
                    block.layout = makeLayout(attributed, avail);
                    block.height = block.layout->getHeight();
                    after = block.level <= 2 ? 5.0f : 4.0f;
                    break;
                }

                case Block::Kind::Paragraph:
                {
                    // Match the closed dropdown text size (16 pt), never smaller.
                    const auto attributed = makeInlineAttributed(
                        block.text, tutorialBodySize, text, false, false, 2.0f);
                    block.layout = makeLayout(attributed, avail);
                    block.height = block.layout->getHeight();
                    after = 8.0f;
                    break;
                }

                case Block::Kind::ListItem:
                {
                    const float baseX =
                        left + (float) block.level * 14.0f;
                    const float markerWidth = 26.0f;
                    const auto markerText =
                        block.ordered
                            ? juce::String(block.orderNumber) + "."
                            : juce::String::charToString((juce::juce_wchar) 0x2022);
                    const auto markerAttributed = makeInlineAttributed(
                        markerText, tutorialBodySize, accent, true, false, 1.0f);
                    block.markerLayout =
                        makeLayout(markerAttributed, markerWidth - 3.0f);
                    block.markerX = baseX;
                    block.textX = baseX + markerWidth;
                    block.textWidth =
                        juce::jmax(30.0f, (float) contentWidth - block.textX);

                    const auto attributed = makeInlineAttributed(
                        block.text, tutorialBodySize, text, false, false, 2.0f);
                    block.layout = makeLayout(attributed, block.textWidth);
                    block.height = juce::jmax(block.layout->getHeight(),
                                              block.markerLayout->getHeight());
                    after = 4.0f;
                    break;
                }

                case Block::Kind::CodeBlock:
                {
                    const float width = juce::jmax(20.0f, avail - 16.0f);
                    juce::AttributedString attributed;
                    attributed.setWordWrap(juce::AttributedString::byChar);
                    attributed.setJustification(juce::Justification::topLeft);
                    attributed.setLineSpacing(1.5f);
                    attributed.append(block.raw,
                                      inlineFont(tutorialBodySize, false, false,
                                                 true),
                                      text);
                    block.layout = makeLayout(attributed, width);
                    block.textX = left + 8.0f;
                    block.textWidth = width;
                    block.height = block.layout->getHeight() + 16.0f;
                    after = 8.0f;
                    break;
                }

                case Block::Kind::Table:
                {
                    const int rows = (int) block.table.size();
                    int cols = 0;

                    for (const auto& row : block.table)
                        cols = juce::jmax(cols, (int) row.size());

                    if (rows == 0 || cols == 0)
                    {
                        block.height = 0.0f;
                        after = 0.0f;
                        break;
                    }

                    // Measure columns from the actual cell text instead of
                    // character counts: every column must be at least wide
                    // enough for its longest single word (so inline-code
                    // tokens such as "(Threshold)" are never clipped), and
                    // the remaining width is shared by how much extra room
                    // each column would like.
                    constexpr float cellPadding = 10.0f;
                    constexpr float cellSafety = 4.0f;
                    constexpr float tableTextSize = tutorialBodySize;
                    const auto bodyFont =
                        inlineFont(tableTextSize, false, false, false);
                    const auto boldFont =
                        inlineFont(tableTextSize, true, false, false);
                    const auto monoFont =
                        inlineFont(tableTextSize, false, false, true);
                    std::vector<float> minWidths((size_t) cols, 44.0f);
                    std::vector<float> desiredWidths((size_t) cols, 44.0f);

                    for (int r = 0; r < rows; ++r)
                    {
                        const auto& row = block.table[(size_t) r];

                        for (int c = 0; c < cols; ++c)
                        {
                            const juce::String cell =
                                c < (int) row.size() ? row[(size_t) c]
                                                     : juce::String();
                            const auto plain = plainTextOfMarkdown(cell).trim();
                            const bool bold = r == 0 || c == 0;
                            const auto& font = bold ? boldFont : bodyFont;
                            const float spaceWidth =
                                juce::GlyphArrangement::getStringWidth(font, " ");
                            juce::StringArray tokens;
                            tokens.addTokens(plain, " \t\r\n", "");
                            float maxToken = 0.0f;
                            float fullWidth = 0.0f;

                            for (const auto& token : tokens)
                            {
                                const float tokenWidth = juce::jmax(
                                    juce::GlyphArrangement::getStringWidth(
                                        font, token),
                                    juce::GlyphArrangement::getStringWidth(
                                        monoFont, token));
                                maxToken = juce::jmax(maxToken, tokenWidth);
                                fullWidth += tokenWidth + spaceWidth;
                            }

                            const float withPadding =
                                cellPadding + cellSafety;
                            minWidths[(size_t) c] =
                                juce::jmax(minWidths[(size_t) c],
                                           maxToken + withPadding);
                            desiredWidths[(size_t) c] =
                                juce::jmax(desiredWidths[(size_t) c],
                                           fullWidth + withPadding);
                        }
                    }

                    const float usable =
                        juce::jmax(30.0f, avail - (float) (cols - 1));
                    block.colWidths.resize((size_t) cols);

                    float minSum = 0.0f;
                    float extraSum = 0.0f;

                    for (int c = 0; c < cols; ++c)
                    {
                        minSum += minWidths[(size_t) c];
                        extraSum += juce::jmax(
                            0.0f, desiredWidths[(size_t) c]
                                      - minWidths[(size_t) c]);
                    }

                    if (minSum >= usable)
                    {
                        const float scale = usable / juce::jmax(1.0f, minSum);

                        for (int c = 0; c < cols; ++c)
                            block.colWidths[(size_t) c] =
                                minWidths[(size_t) c] * scale;
                    }
                    else
                    {
                        const float remaining = usable - minSum;

                        for (int c = 0; c < cols; ++c)
                        {
                            const float extra = juce::jmax(
                                0.0f, desiredWidths[(size_t) c]
                                          - minWidths[(size_t) c]);
                            block.colWidths[(size_t) c] =
                                minWidths[(size_t) c]
                                + (extraSum > 0.001f
                                       ? remaining * extra / extraSum
                                       : remaining / (float) cols);
                        }
                    }

                    block.cellLayouts.resize((size_t) rows);
                    block.rowHeights.resize((size_t) rows);
                    block.height = 0.0f;

                    for (int r = 0; r < rows; ++r)
                    {
                        block.cellLayouts[(size_t) r].resize((size_t) cols);
                        const auto& row = block.table[(size_t) r];
                        float rowHeight = 12.0f;

                        for (int c = 0; c < cols; ++c)
                        {
                            const juce::String cell =
                                c < (int) row.size() ? row[(size_t) c]
                                                     : juce::String();
                            const bool header = r == 0;
                            auto attributed = makeInlineAttributed(
                                cell, tutorialBodySize,
                                header ? accent : text, header, false, 1.5f);

                            if (block.colWidths[(size_t) c]
                                < minWidths[(size_t) c] - 0.5f)
                                attributed.setWordWrap(
                                    juce::AttributedString::byChar);

                            auto layout = makeLayout(
                                attributed,
                                juce::jmax(10.0f,
                                           block.colWidths[(size_t) c] - 10.0f));
                            rowHeight = juce::jmax(rowHeight,
                                                   layout->getHeight() + 8.0f);
                            block.cellLayouts[(size_t) r][(size_t) c] =
                                std::move(layout);
                        }

                        block.rowHeights[(size_t) r] = rowHeight;
                        block.height += rowHeight;
                    }

                    after = 10.0f;
                    break;
                }

                case Block::Kind::Image:
                {
                    if (! block.imageTried)
                    {
                        block.image = std::make_shared<TutorialImage>();

                        if (! block.image->load(block.imagePath,
                                                documentBaseDir))
                            block.image.reset();

                        block.hasImage = block.image != nullptr
                                         && block.image->isValid();
                        block.imageTried = true;
                    }

                    if (block.hasImage && block.image != nullptr)
                    {
                        const float imageWidth =
                            (float) juce::jmax(1, block.image->width());
                        const float imageHeight =
                            (float) juce::jmax(1, block.image->height());
                        const float scale =
                            juce::jmin(1.0f, avail / imageWidth);
                        const float width = imageWidth * scale;
                        const float height = imageHeight * scale;
                        block.imageBounds = { left + (avail - width) * 0.5f,
                                              y, width, height };
                        block.height = juce::jmax(1.0f, height);
                        after = 10.0f;
                    }
                    else
                    {
                        const auto attributed = makeInlineAttributed(
                            "[Bild: " + block.imageAlt + "]", tutorialBodySize,
                            dimText, false, true, 1.5f);
                        block.layout = makeLayout(attributed, avail);
                        block.height = block.layout->getHeight();
                        after = 6.0f;
                    }

                    break;
                }

                case Block::Kind::TableOfContents:
                {
                    constexpr float pad = 10.0f;
                    const float boxWidth = avail;
                    block.textX = left + pad;
                    block.textWidth =
                        juce::jmax(40.0f, boxWidth - 2.0f * pad);

                    const auto titleAttributed = makeInlineAttributed(
                        "Contents", tutorialBodySize, accent, true, false, 1.0f);
                    block.layout =
                        makeLayout(titleAttributed, block.textWidth);
                    block.tocTitleY = juce::roundToInt(y + pad);

                    float cursor =
                        (float) block.tocTitleY
                        + block.layout->getHeight() + 5.0f;
                    block.tocLayouts.reserve(block.tocEntries.size());
                    block.tocBounds.reserve(block.tocEntries.size());
                    int previousLevel = -1;

                    for (const auto& entry : block.tocEntries)
                    {
                        // A gap marks the end of a section, i.e. just before
                        // the next top-level chapter. Sub-entries stay flush
                        // under their chapter title with no extra indent.
                        if (previousLevel >= 0 && entry.level <= 2)
                            cursor += 10.0f;

                        const float entryX = block.textX;
                        const float entryWidth = block.textWidth;
                        const bool topLevel = entry.level <= 2;
                        const auto attributed = makeInlineAttributed(
                            entry.text, tutorialBodySize, text, topLevel,
                            false, 1.5f);
                        auto entryLayout =
                            makeLayout(attributed, entryWidth);
                        const float entryHeight =
                            entryLayout->getHeight();
                        block.tocBounds.push_back(
                            { entryX, cursor, entryWidth, entryHeight });
                        block.tocLayouts.push_back(
                            std::move(entryLayout));
                        cursor += entryHeight + 4.0f;
                        previousLevel = entry.level;
                    }

                    block.height =
                        juce::jmax(1.0f, cursor - 4.0f + pad - y);
                    after = 12.0f;
                    break;
                }

                case Block::Kind::Rule:
                    block.height = 1.0f;
                    after = 10.0f;
                    break;
            }

            y += block.height + after;
            first = false;
        }

        contentHeight = juce::jmax(1, juce::roundToInt(std::ceil(y)) + 2);
        setSize(contentWidth, contentHeight);
    }

    std::vector<Block> blocks;
    juce::String documentTitle;
    juce::File documentBaseDir;
    int hoveredTocBlock = -1;
    int hoveredTocEntry = -1;
    int contentWidth = 0;
    int contentHeight = 1;
};

//==============================================================================
// TutorialOverlay
//==============================================================================

namespace
{
class TutorialScrollLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y,
                       int width, int height, bool isScrollbarVertical,
                       int thumbStartPosition, int thumbSize, bool isMouseOver,
                       bool isMouseDown) override
    {
        g.setColour(roles::scrollTrack());
        g.fillRect(x, y, width, height);

        auto thumb = isScrollbarVertical
                         ? juce::Rectangle<int>(x + 2, y + thumbStartPosition,
                                                juce::jmax(2, width - 4),
                                                thumbSize)
                         : juce::Rectangle<int>(x + thumbStartPosition, y + 2,
                                                thumbSize,
                                                juce::jmax(2, height - 4));

        g.setColour(roles::scrollThumb(isMouseOver, isMouseDown));
        g.fillRect(thumb);
    }
};
} // namespace

TutorialOverlay::TutorialOverlay()
{
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setName("TutorialOverlay");

    content = std::make_unique<TutorialMarkdownContent>();
    viewport.setViewedComponent(content.get(), false);
    viewport.setScrollBarsShown(true, false, true, false);
    viewport.setScrollBarThickness(10);
    viewport.setOpaque(false);

    scrollLookAndFeel = std::make_unique<TutorialScrollLookAndFeel>();
    viewport.setLookAndFeel(scrollLookAndFeel.get());
    viewport.getVerticalScrollBar().setLookAndFeel(scrollLookAndFeel.get());

    content->onImageClicked =
        [this](std::shared_ptr<TutorialImage> image,
               const juce::String& description)
    {
        if (onImageClicked != nullptr)
            onImageClicked(std::move(image), description);
    };

    content->onScrollRequested = [this](int targetY)
    {
        const int maxScroll =
            content != nullptr
                ? juce::jmax(0, content->getHeight() - viewport.getHeight())
                : 0;
        viewport.setViewPosition(0, juce::jlimit(0, maxScroll, targetY - 6));
        grabKeyboardFocus();
    };

    titleLabel.setInterceptsMouseClicks(false, false);
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setMinimumHorizontalScale(0.65f);
    addAndMakeVisible(titleLabel);

    dockButton.setClickingTogglesState(false);
    dockButton.setLookAndFeel(&editorLookAndFeel());
    dockButton.onClick = [this]
    {
        if (onDockToggle != nullptr)
            onDockToggle();
    };
    addAndMakeVisible(dockButton);
    updateDockButton();

    closeButton.setButtonText("X");
    closeButton.setClickingTogglesState(false);
    closeButton.setTooltip("Close the tutorial window");
    closeButton.setLookAndFeel(&editorLookAndFeel());
    closeButton.onClick = [this]
    {
        setVisible(false);

        if (onClose != nullptr)
            onClose();
    };
    addAndMakeVisible(closeButton);
    addAndMakeVisible(viewport);

    applyTheme();
}

TutorialOverlay::~TutorialOverlay()
{
    viewport.setViewedComponent(nullptr, false);
    viewport.getVerticalScrollBar().setLookAndFeel(nullptr);
    viewport.setLookAndFeel(nullptr);
    closeButton.setLookAndFeel(nullptr);
    dockButton.setLookAndFeel(nullptr);
}

bool TutorialOverlay::loadTutorial(const juce::String& id)
{
    if (id.isEmpty())
        return false;

    juce::String markdown;
    juce::File baseDir;

    if (! loadTutorialText(id, markdown, baseDir))
        return false;

    tutorialId = id;
    content->loadMarkdown(markdown, id, baseDir);
    titleLabel.setText(content->title(), juce::dontSendNotification);
    viewport.setViewPosition(0, 0);
    updateContentWidth();
    repaint();
    return true;
}

bool TutorialOverlay::reloadCurrentTutorial()
{
    if (tutorialId.isEmpty())
        return false;

    const int scrollY = viewport.getViewPositionY();
    const bool ok = loadTutorial(tutorialId);

    if (ok)
        viewport.setViewPosition(0, scrollY);

    return ok;
}

juce::String TutorialOverlay::documentTitle() const
{
    return content != nullptr ? content->title() : juce::String();
}

void TutorialOverlay::applyTheme()
{
    titleLabel.setFont(juce::Font(
        klangfont::options(tutorialBodySize, juce::Font::bold)));
    titleLabel.setColour(juce::Label::textColourId, text);

    closeButton.setColour(juce::TextButton::buttonColourId, control);
    closeButton.setColour(juce::TextButton::buttonOnColourId, accent);
    closeButton.setColour(juce::TextButton::textColourOffId, text);
    closeButton.setColour(juce::TextButton::textColourOnId, background);
    dockButton.setColour(juce::TextButton::buttonColourId, control);
    dockButton.setColour(juce::TextButton::buttonOnColourId, accent);
    dockButton.setColour(juce::TextButton::textColourOffId, text);
    dockButton.setColour(juce::TextButton::textColourOnId, background);

    if (content != nullptr)
        content->applyTheme();

    updateContentWidth();
    repaint();
}

juce::Rectangle<int> TutorialOverlay::parentBounds() const
{
    if (const auto* parent = getParentComponent())
        return parent->getLocalBounds();

    return getBounds().withPosition(0, 0);
}

void TutorialOverlay::dockToRight(juce::Rectangle<int> bounds)
{
    if (bounds.isEmpty())
        bounds = parentBounds();

    const int width = juce::jlimit(300, 460,
                                   juce::roundToInt((float) bounds.getWidth()
                                                    * 0.32f));
    dockedColumnWidth = width;
    attachedToEditor = false;
    dockedRight = true;
    minimized = false;
    restoreHeight = 0;
    viewport.setVisible(true);
    updateDockButton();
    setBounds(bounds.getWidth() - width - dockMargin, dockMargin, width,
              juce::jmax(headerHeight,
                         bounds.getHeight() - 2 * dockMargin));
    resized();
    repaint();
}

void TutorialOverlay::setAttachedToEditor(bool attached)
{
    attachedToEditor = attached;

    if (attached)
    {
        dockedRight = false;
        minimized = false;
        restoreHeight = 0;
        viewport.setVisible(true);
    }

    updateDockButton();
    resized();
    repaint();
}

void TutorialOverlay::updateDockButton()
{
    dockButton.setButtonText(attachedToEditor ? "Undock" : "Dock");
    dockButton.setTooltip(attachedToEditor
                              ? "Undock the tutorial and restore the plugin window"
                              : "Dock the tutorial to the right of the plugin");
}

void TutorialOverlay::parentBoundsChanged(juce::Rectangle<int> bounds)
{
    if (bounds.isEmpty() || attachedToEditor)
        return;

    if (dockedRight)
    {
        const int width = juce::jlimit(300, 460,
                                       juce::roundToInt((float) bounds.getWidth()
                                                        * 0.32f));
        dockedColumnWidth = width;
        const int x = bounds.getWidth() - width - dockMargin;

        if (minimized)
        {
            const int y = juce::jlimit(
                dockMargin,
                juce::jmax(dockMargin, bounds.getHeight() - dockMargin
                                           - headerHeight),
                getY());
            setBounds(x, y, width, headerHeight);
        }
        else
        {
            setBounds(x, dockMargin, width,
                      juce::jmax(headerHeight,
                                 bounds.getHeight() - 2 * dockMargin));
        }

        return;
    }

    auto b = getBounds();
    const int maxW = juce::jmax(80, bounds.getWidth());
    const int maxH = juce::jmax(minimized ? headerHeight : 60,
                               bounds.getHeight());
    b.setWidth(juce::jmin(b.getWidth(), maxW));
    b.setHeight(juce::jmin(b.getHeight(), maxH));
    b.setX(juce::jlimit(0, juce::jmax(0, bounds.getWidth() - b.getWidth()),
                        b.getX()));
    b.setY(juce::jlimit(0, juce::jmax(0, bounds.getHeight() - b.getHeight()),
                        b.getY()));
    setBounds(b);
}

void TutorialOverlay::updateContentWidth()
{
    if (content == nullptr)
        return;

    const int bodyWidth = viewport.getWidth();
    const int reserve = viewport.getScrollBarThickness() + 6;
    content->setContentWidth(juce::jmax(80, bodyWidth - reserve));
}

juce::Rectangle<int> TutorialOverlay::bottomRightGripBounds() const
{
    return { juce::jmax(0, getWidth() - resizeGrip),
             juce::jmax(0, getHeight() - resizeGrip), resizeGrip,
             resizeGrip };
}

TutorialOverlay::ResizeEdge TutorialOverlay::hitTestResize(
    const juce::Point<int>& position) const
{
    const int w = getWidth();
    const int h = getHeight();

    if (attachedToEditor || w <= 0 || h <= 0)
        return ResizeEdge::None;

    const bool nearLeft = position.x >= 0 && position.x < edgeZone;
    const bool nearRight = position.x < w && position.x >= w - edgeZone;
    const bool nearTop = position.y >= 0 && position.y < edgeZone;
    const bool nearBottom = position.y < h && position.y >= h - edgeZone;

    const bool cornerLeft = position.x >= 0 && position.x < resizeGrip;
    const bool cornerRight = position.x < w
                             && position.x >= w - resizeGrip;
    const bool cornerTop = position.y >= 0 && position.y < resizeGrip;
    const bool cornerBottom = position.y < h
                              && position.y >= h - resizeGrip;

    if (minimized)
    {
        if (nearLeft)
            return ResizeEdge::Left;

        if (nearRight)
            return ResizeEdge::Right;

        return ResizeEdge::None;
    }

    if (cornerTop && cornerLeft)
        return ResizeEdge::TopLeft;

    if (cornerTop && cornerRight)
        return ResizeEdge::TopRight;

    if (cornerBottom && cornerLeft)
        return ResizeEdge::BottomLeft;

    if (cornerBottom && cornerRight)
        return ResizeEdge::BottomRight;

    if (nearTop)
        return ResizeEdge::Top;

    if (nearBottom)
        return ResizeEdge::Bottom;

    if (nearLeft)
        return ResizeEdge::Left;

    if (nearRight)
        return ResizeEdge::Right;

    return ResizeEdge::None;
}

void TutorialOverlay::updateCursorFor(const juce::Point<int>& position)
{
    if (attachedToEditor)
    {
        setMouseCursor(juce::MouseCursor::NormalCursor);
        return;
    }

    switch (hitTestResize(position))
    {
        case ResizeEdge::Top:
        case ResizeEdge::Bottom:
            setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
            return;

        case ResizeEdge::Left:
        case ResizeEdge::Right:
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
            return;

        case ResizeEdge::TopLeft:
            setMouseCursor(juce::MouseCursor::TopLeftCornerResizeCursor);
            return;

        case ResizeEdge::TopRight:
            setMouseCursor(juce::MouseCursor::TopRightCornerResizeCursor);
            return;

        case ResizeEdge::BottomLeft:
            setMouseCursor(juce::MouseCursor::BottomLeftCornerResizeCursor);
            return;

        case ResizeEdge::BottomRight:
            setMouseCursor(juce::MouseCursor::BottomRightCornerResizeCursor);
            return;

        case ResizeEdge::None:
            break;
    }

    if (position.y < headerHeight)
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    else
        setMouseCursor(juce::MouseCursor::NormalCursor);
}

void TutorialOverlay::paint(juce::Graphics& g)
{
if (editorUsesNewTheme()) {
    // V05: rounded window card, topbar header and hairline frame; no accent
    // strip. Content is clipped to the rounded outline.
    const auto bounds = getLocalBounds().toFloat();
    {
        juce::Graphics::ScopedSaveState clipState(g);
        juce::Path clip;
        clip.addRoundedRectangle(bounds, klangtheme::geometry::radiusPanel);
        g.reduceClipRegion(clip);

        g.setColour(klangtheme::color::bg::saturnBlack);
        g.fillRect(getLocalBounds());

        g.setColour(klangtheme::color::surface::topbar);
        g.fillRect(0, 0, getWidth(), headerHeight);

        // Title-bar grip dots on the left.
        g.setColour(klangtheme::color::text::mutedGray);

        for (int row = 0; row < 2; ++row)
            for (int col = 0; col < 3; ++col)
                g.fillRect(11 + col * 3, headerHeight / 2 - 4 + row * 4, 2, 2);

        if (! minimized)
        {
            g.setColour(klangtheme::color::border::hairline);
            g.drawHorizontalLine(headerHeight - 1, 0.0f, (float) getWidth());
        }
    }

    g.setColour(klangtheme::color::border::hairline);
    g.drawRoundedRectangle(bounds.reduced(0.5f), klangtheme::geometry::radiusPanel,
                           klangtheme::geometry::strokeHairline);

    // Visible resize hint: only the bottom-right corner (all edges and the
    // other corners are still interactive).
    if (! minimized && ! attachedToEditor)
    {
        g.setColour(klangtheme::color::text::mutedGray);

        const auto rightGrip = bottomRightGripBounds();

        for (int i = 0; i < 3; ++i)
        {
            const int offset = 3 + i * 4;
            g.drawLine((float) (rightGrip.getRight() - 2 - offset),
                       (float) (rightGrip.getBottom() - 3),
                       (float) (rightGrip.getRight() - 2),
                       (float) (rightGrip.getBottom() - 1 - offset));
        }
    }
} else {
    // Atari uses the maximum-contrast white ground instead of the grey modal
    // floor colour used by dark themes.
    g.fillAll(atariLook ? juce::Colours::white : overlayFloorColour());

    // Header strip.
    g.setColour(atariLook ? juce::Colours::white : roles::panelFill());
    g.fillRect(0, 0, getWidth(), headerHeight);

    // Title-bar grip dots on the left.
    g.setColour(roles::textMuted());

    for (int row = 0; row < 2; ++row)
        for (int col = 0; col < 3; ++col)
            g.fillRect(11 + col * 3, headerHeight / 2 - 4 + row * 4, 2, 2);

    // Accent top strip, outline and header divider.
    g.setColour(accent);
    g.fillRect(0, 0, getWidth(), 2);
    g.setColour(outline);
    g.drawRect(getLocalBounds(), 1);

    if (! minimized)
        g.drawHorizontalLine(headerHeight - 1, 0.0f, (float) getWidth());

    // Visible resize hint: only the bottom-right corner (all edges and the
    // other corners are still interactive).
    if (! minimized && ! attachedToEditor)
    {
        g.setColour(roles::textMuted());

        const auto rightGrip = bottomRightGripBounds();

        for (int i = 0; i < 3; ++i)
        {
            const int offset = 3 + i * 4;
            g.drawLine((float) (rightGrip.getRight() - 2 - offset),
                       (float) (rightGrip.getBottom() - 3),
                       (float) (rightGrip.getRight() - 2),
                       (float) (rightGrip.getBottom() - 1 - offset));
        }
    }
}
}

void TutorialOverlay::resized()
{
    auto bounds = getLocalBounds();
    auto header = bounds.removeFromTop(headerHeight);

    constexpr int closeWidth = 28;
    constexpr int dockWidth = 62;
    const int overlayButtonH =
        klangtheme::filmBase ? klangtheme::film::layout::buttonHeight : 22;
    closeButton.setBounds(header.removeFromRight(closeWidth + 10)
                              .withSizeKeepingCentre(closeWidth,
                                                     overlayButtonH));
    dockButton.setBounds(header.removeFromRight(dockWidth + 6)
                             .withSizeKeepingCentre(dockWidth,
                                                    overlayButtonH));
    titleLabel.setBounds(32, 0, juce::jmax(20, header.getWidth() - 40),
                         headerHeight);

    viewport.setVisible(! minimized);

    if (minimized)
        return;

    // The scrollbar sits close to the window's right border, like the menus;
    // the text keeps a small gap to the scrollbar and gets the extra width.
    auto body = bounds;
    body.removeFromLeft(16);
    body.removeFromRight(1);
    body.removeFromTop(12);
    body.removeFromBottom(14);
    viewport.setBounds(body);
    updateContentWidth();
}

void TutorialOverlay::mouseDown(const juce::MouseEvent& e)
{
    if (attachedToEditor || e.mods.isPopupMenu())
        return;

    const auto position = e.getPosition();
    DragMode mode = DragMode::None;

    switch (hitTestResize(position))
    {
        case ResizeEdge::Top:         mode = DragMode::ResizeTop; break;
        case ResizeEdge::Bottom:      mode = DragMode::ResizeBottom; break;
        case ResizeEdge::Left:        mode = DragMode::ResizeLeft; break;
        case ResizeEdge::Right:       mode = DragMode::ResizeRight; break;
        case ResizeEdge::TopLeft:     mode = DragMode::ResizeTopLeft; break;
        case ResizeEdge::TopRight:    mode = DragMode::ResizeTopRight; break;
        case ResizeEdge::BottomLeft:  mode = DragMode::ResizeBottomLeft; break;
        case ResizeEdge::BottomRight: mode = DragMode::ResizeBottomRight; break;
        case ResizeEdge::None: break;
    }

    if (mode == DragMode::None)
    {
        if (position.y >= headerHeight)
            return;

        mode = DragMode::Move;
    }

    dragMode = mode;
    dragStartBounds = getBounds();
    dragStartScreen = e.getScreenPosition();
    toFront(true);
}

void TutorialOverlay::mouseDrag(const juce::MouseEvent& e)
{
    if (dragMode == DragMode::None)
        return;

    const auto parent = parentBounds();
    const auto delta = e.getScreenPosition() - dragStartScreen;
    auto b = dragStartBounds;

    if (dragMode == DragMode::Move)
    {
        if (delta.x != 0 || delta.y != 0)
            dockedRight = false;

        const int maxX = juce::jmax(0, parent.getWidth() - b.getWidth());
        const int maxY = juce::jmax(0, parent.getHeight() - b.getHeight());
        b.setX(juce::jlimit(0, maxX, b.getX() + delta.x));
        b.setY(juce::jlimit(0, maxY, b.getY() + delta.y));
        setBounds(b);
        return;
    }

    dockedRight = false;

    const bool resizeLeft =
        dragMode == DragMode::ResizeLeft
        || dragMode == DragMode::ResizeTopLeft
        || dragMode == DragMode::ResizeBottomLeft;
    const bool resizeRight =
        dragMode == DragMode::ResizeRight
        || dragMode == DragMode::ResizeTopRight
        || dragMode == DragMode::ResizeBottomRight;
    const bool resizeTop =
        dragMode == DragMode::ResizeTop
        || dragMode == DragMode::ResizeTopLeft
        || dragMode == DragMode::ResizeTopRight;
    const bool resizeBottom =
        dragMode == DragMode::ResizeBottom
        || dragMode == DragMode::ResizeBottomLeft
        || dragMode == DragMode::ResizeBottomRight;

    int newLeft = dragStartBounds.getX();
    int newRight = dragStartBounds.getRight();
    int newTop = dragStartBounds.getY();
    int newBottom = dragStartBounds.getBottom();

    if (resizeLeft)
        newLeft = juce::jlimit(
            0, juce::jmax(0, dragStartBounds.getRight() - minimumWidth),
            dragStartBounds.getX() + delta.x);

    if (resizeRight)
        newRight = juce::jlimit(
            juce::jmin(parent.getWidth(),
                       dragStartBounds.getX() + minimumWidth),
            juce::jmax(dragStartBounds.getX() + 40, parent.getWidth()),
            dragStartBounds.getRight() + delta.x);

    if (resizeTop)
        newTop = juce::jlimit(
            0, juce::jmax(0, dragStartBounds.getBottom() - minimumHeight),
            dragStartBounds.getY() + delta.y);

    if (resizeBottom)
        newBottom = juce::jlimit(
            juce::jmin(parent.getHeight(),
                       dragStartBounds.getY() + minimumHeight),
            juce::jmax(dragStartBounds.getY() + 40, parent.getHeight()),
            dragStartBounds.getBottom() + delta.y);

    setBounds(newLeft, newTop,
              juce::jmax(1, newRight - newLeft),
              juce::jmax(1, newBottom - newTop));
}

void TutorialOverlay::setMinimized(bool shouldBeMinimized)
{
    if (attachedToEditor || minimized == shouldBeMinimized)
        return;

    const auto parent = parentBounds();

    if (shouldBeMinimized)
    {
        restoreHeight = getHeight();
        minimized = true;
        viewport.setVisible(false);
        setBounds(getX(), getY(), getWidth(), headerHeight);
        resized();
        return;
    }

    int height = restoreHeight > 0 ? restoreHeight : parent.getHeight();
    height = juce::jlimit(
        juce::jmin(minimumHeight, juce::jmax(headerHeight, parent.getHeight())),
        juce::jmax(headerHeight, parent.getHeight()), height);
    const int y = juce::jlimit(
        0, juce::jmax(0, parent.getHeight() - height), getY());
    minimized = false;
    viewport.setVisible(true);
    setBounds(getX(), y, getWidth(), height);
    resized();
}

void TutorialOverlay::toggleMinimized()
{
    setMinimized(! minimized);
}

void TutorialOverlay::mouseUp(const juce::MouseEvent&)
{
    dragMode = DragMode::None;
    updateCursorFor(getMouseXYRelative());
}

void TutorialOverlay::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (attachedToEditor)
        return;

    const auto position = e.getPosition();

    if (position.y < headerHeight
        && hitTestResize(position) == ResizeEdge::None)
        toggleMinimized();
}

void TutorialOverlay::mouseMove(const juce::MouseEvent& e)
{
    updateCursorFor(e.getPosition());
}

void TutorialOverlay::mouseExit(const juce::MouseEvent&)
{
    setMouseCursor(juce::MouseCursor::NormalCursor);
}

bool TutorialOverlay::keyPressed(const juce::KeyPress& key)
{
    const int step = 48;

    if (key == juce::KeyPress::pageDownKey)
    {
        viewport.setViewPosition(
            viewport.getViewPositionX(),
            viewport.getViewPositionY() + viewport.getHeight() - step);
        return true;
    }

    if (key == juce::KeyPress::pageUpKey)
    {
        viewport.setViewPosition(
            viewport.getViewPositionX(),
            juce::jmax(0, viewport.getViewPositionY()
                              - (viewport.getHeight() - step)));
        return true;
    }

    if (key == juce::KeyPress::downKey)
    {
        viewport.setViewPosition(viewport.getViewPositionX(),
                                 viewport.getViewPositionY() + step);
        return true;
    }

    if (key == juce::KeyPress::upKey)
    {
        viewport.setViewPosition(viewport.getViewPositionX(),
                                 juce::jmax(0, viewport.getViewPositionY()
                                                   - step));
        return true;
    }

    if (key == juce::KeyPress::homeKey)
    {
        viewport.setViewPosition(0, 0);
        return true;
    }

    if (key == juce::KeyPress::endKey)
    {
        if (content != nullptr)
            viewport.setViewPosition(
                0, juce::jmax(0, content->getHeight() - viewport.getHeight()));
        return true;
    }

    if (key == juce::KeyPress::escapeKey)
    {
        setVisible(false);

        if (onClose != nullptr)
            onClose();

        return true;
    }

    return false;
}

//==============================================================================
// TutorialImageViewer
//==============================================================================

TutorialImageViewer::TutorialImageViewer()
{
    setWantsKeyboardFocus(true);
    setName("TutorialImageViewer");
}

TutorialImageViewer::~TutorialImageViewer() = default;

void TutorialImageViewer::showImage(std::shared_ptr<TutorialImage> newImage,
                                    const juce::String& newDescription)
{
    if (newImage == nullptr || ! newImage->isValid())
        return;

    image = std::move(newImage);
    description = newDescription.trim();
    setVisible(true);
    toFront(true);
    grabKeyboardFocus();
    repaint();
}

void TutorialImageViewer::applyTheme()
{
    if (image != nullptr)
        image->applyTheme();

    repaint();
}

void TutorialImageViewer::close()
{
    setVisible(false);

    if (onClose != nullptr)
        onClose();
}

void TutorialImageViewer::paint(juce::Graphics& g)
{
    g.fillAll(roles::scrim());

    const auto bounds = getLocalBounds();
    const auto captionFont =
        juce::Font(klangfont::options(tutorialBodySize));
    const auto hintFont =
        juce::Font(klangfont::options(tutorialBodySize));
    const float maxCaptionHeight = bounds.getHeight() < 520 ? 44.0f : 66.0f;

    auto makeCaptionLayout = [this, &captionFont](float width)
    {
        juce::AttributedString attributed;
        attributed.setWordWrap(juce::AttributedString::byWord);
        attributed.setJustification(juce::Justification::centred);
        attributed.setLineSpacing(2.0f);
if (editorUsesNewTheme()) {
        attributed.append(description, captionFont,
                          klangtheme::color::text::labelGray);
} else {
        attributed.append(description, captionFont, roles::textPrimary());
}

        auto layout = std::make_unique<juce::TextLayout>();
        layout->createLayout(attributed, juce::jmax(10.0f, width));
        return layout;
    };

    auto captionTextHeight = [&](float figureWidth)
    {
        if (description.isEmpty() || figureWidth <= 0.0f)
            return 0.0f;

        auto layout = makeCaptionLayout(figureWidth - 24.0f);
        return juce::jmin(layout->getHeight(), maxCaptionHeight);
    };

    auto captionPlateHeight = [&](float figureWidth)
    {
        const float textHeight = captionTextHeight(figureWidth);
        return textHeight > 0.0f ? 3.0f + 10.0f + textHeight + 10.0f : 0.0f;
    };

    // Hint plate sits fixed at the bottom; the figure area keeps a 12 px gap
    // above it and 12 px to the window top. Left/right margins are 40 px.
    const juce::String hintText = "Click / Esc to close";
    const int hintHeight = 38;
    const int hintBottomMargin = 12;
    const int figureHintGap = 12;
    const int sideMargin = 40;
    const int topMargin = 12;
    const float hintTextWidth = juce::GlyphArrangement::getStringWidth(
        hintFont, hintText);
    const int hintWidth = juce::jlimit(
        80, juce::jmax(80, bounds.getWidth() - 2 * sideMargin),
        juce::roundToInt(hintTextWidth) + 32 + 2);
    const auto hintPlate = juce::Rectangle<int>(
        bounds.getCentreX() - hintWidth / 2,
        bounds.getBottom() - hintBottomMargin - hintHeight, hintWidth,
        hintHeight);

    const float availableX = (float) sideMargin;
    const float availableW =
        (float) juce::jmax(10, bounds.getWidth() - 2 * sideMargin);
    const float availableTop = (float) topMargin;
    const float availableBottom =
        (float) (bounds.getHeight() - hintBottomMargin - hintHeight
                 - figureHintGap);
    const float availableH =
        juce::jmax(10.0f, availableBottom - availableTop);

    if (image != nullptr && image->isValid() && availableW > 0.0f
        && availableH > 0.0f)
    {
        const float imageWidth = (float) juce::jmax(1, image->width());
        const float imageHeight = (float) juce::jmax(1, image->height());
        float captionHeight = captionPlateHeight(availableW);
        float targetWidth = 0.0f;
        float targetHeight = 0.0f;

        // Two-pass fit: the caption height depends on the displayed image
        // width, and the caption plate is part of the figure height.
        for (int pass = 0; pass < 3; ++pass)
        {
            const float imageAvailH =
                juce::jmax(10.0f, availableH - captionHeight);
            const float scale =
                juce::jmin(availableW / imageWidth, imageAvailH / imageHeight);
            targetWidth = imageWidth * scale;
            targetHeight = imageHeight * scale;
            const float nextCaptionHeight = captionPlateHeight(targetWidth);

            if (std::abs(nextCaptionHeight - captionHeight) < 0.5f)
            {
                captionHeight = nextCaptionHeight;
                break;
            }

            captionHeight = nextCaptionHeight;
        }

        const float figureHeight = targetHeight + captionHeight;
        const float figureTop =
            availableTop + juce::jmax(0.0f, (availableH - figureHeight) * 0.5f);
        const float imageX = availableX + (availableW - targetWidth) * 0.5f;
        const auto imageRect = juce::Rectangle<float>(
            imageX, figureTop, targetWidth, targetHeight);
        const auto captionRect = juce::Rectangle<float>(
            imageX, imageRect.getBottom(), targetWidth, captionHeight);
        const auto figureRect = imageRect.getUnion(captionRect);

if (editorUsesNewTheme()) {
        // V05 rounded figure card with tight contact shadow and hairline.
        g.setColour(klangtheme::fader::contactShadow);
        g.fillRoundedRectangle(figureRect.translated(0.0f, 2.0f),
                               klangtheme::geometry::radiusControl);
        {
            juce::Graphics::ScopedSaveState clipState(g);
            juce::Path clip;
            clip.addRoundedRectangle(figureRect,
                                     klangtheme::geometry::radiusControl);
            g.reduceClipRegion(clip);

            g.setColour(klangtheme::color::surface::panel);
            g.fillRect(figureRect);

            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            image->draw(g, imageRect);
        }

        if (captionHeight > 0.0f)
        {
            g.setColour(klangtheme::color::border::hairline);
            g.fillRect(captionRect.getX() + 1.0f, captionRect.getY(),
                       juce::jmax(0.0f, captionRect.getWidth() - 2.0f),
                       1.0f);

            auto layout = makeCaptionLayout(captionRect.getWidth() - 24.0f);
            const float textHeight = captionTextHeight(captionRect.getWidth());
            const juce::Rectangle<float> textArea(
                captionRect.getX() + 12.0f, captionRect.getY() + 13.0f,
                juce::jmax(10.0f, captionRect.getWidth() - 24.0f),
                textHeight);
            juce::Graphics::ScopedSaveState clipState(g);
            g.reduceClipRegion(textArea.getSmallestIntegerContainer());
            layout->draw(g, textArea);
        }

        g.setColour(klangtheme::color::border::hairline);
        g.drawRoundedRectangle(figureRect.reduced(0.5f),
                               klangtheme::geometry::radiusControl,
                               klangtheme::geometry::strokeHairline);
} else {
        // Hard retro shadow behind the whole figure.
        g.setColour(roles::shadow());
        g.fillRect(figureRect.translated(5.0f, 5.0f));

        // Opaque panel backing catches transparent image edges and keeps
        // the caption readable against the dimmed editor.
        g.setColour(roles::panelFill());
        g.fillRect(figureRect);

        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        image->draw(g, imageRect);

        if (captionHeight > 0.0f)
        {
            // 3 px accent strip along the seam between image and caption.
            g.setColour(roles::accentInk());
            g.fillRect(captionRect.getX() + 1.0f, captionRect.getY(),
                       juce::jmax(0.0f, captionRect.getWidth() - 2.0f),
                       3.0f);

            auto layout = makeCaptionLayout(captionRect.getWidth() - 24.0f);
            const float textHeight = captionTextHeight(captionRect.getWidth());
            const juce::Rectangle<float> textArea(
                captionRect.getX() + 12.0f, captionRect.getY() + 13.0f,
                juce::jmax(10.0f, captionRect.getWidth() - 24.0f),
                textHeight);
            juce::Graphics::ScopedSaveState clipState(g);
            g.reduceClipRegion(textArea.getSmallestIntegerContainer());
            layout->draw(g, textArea);
        }

        g.setColour(roles::stroke());
        g.drawRect(figureRect, 1.0f);
}
    }

    // Hint plate: opaque control fill, muted body text, always readable.
if (editorUsesNewTheme()) {
    {
        const auto hp = hintPlate.toFloat();
        g.setColour(klangtheme::color::surface::controlWell);
        g.fillRoundedRectangle(hp, klangtheme::geometry::radiusControl);
        g.setColour(klangtheme::color::border::hairline);
        g.drawRoundedRectangle(hp.reduced(0.5f), klangtheme::geometry::radiusControl,
                               klangtheme::geometry::strokeHairline);
        g.setColour(klangtheme::color::text::labelGray);
    }
} else {
    g.setColour(roles::controlFill());
    g.fillRect(hintPlate);
    g.setColour(roles::stroke());
    g.drawRect(hintPlate, 1);
    g.setColour(roles::textMuted());
}
    g.setFont(hintFont);
    g.drawFittedText(hintText, hintPlate.reduced(16, 0),
                     juce::Justification::centred, 1, 0.85f);
}

void TutorialImageViewer::mouseUp(const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        close();
}

bool TutorialImageViewer::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey
        || key == juce::KeyPress::returnKey
        || key == juce::KeyPress::spaceKey)
    {
        close();
        return true;
    }

    return false;
}
