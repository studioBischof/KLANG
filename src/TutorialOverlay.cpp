#include "TutorialOverlay.h"

#include "KlangTutorialsData.h"
#include "ui/PolyWidgets.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

using namespace polytheme;

namespace
{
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

juce::Image loadTutorialImage(const juce::String& path,
                              const juce::File& baseDir)
{
    const juce::File direct(path);

    if (juce::File::isAbsolutePath(path))
        return direct.existsAsFile() ? juce::ImageFileFormat::loadFrom(direct)
                                     : juce::Image();

    const auto userDir = tutorialUserDirectory();
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const std::array<juce::File, 4> candidates{
        baseDir.getChildFile(path),
        userDir.getChildFile(path),
        cwd.getChildFile(path),
        cwd.getChildFile("docs").getChildFile(path)
    };

    for (const auto& candidate : candidates)
        if (candidate.existsAsFile())
            return juce::ImageFileFormat::loadFrom(candidate);

    const char* data = nullptr;
    int size = 0;

    if (findEmbeddedResource(path, data, size))
        return juce::ImageFileFormat::loadFrom(data, (size_t) size);

    return {};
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
                           inlineFont(size - 0.5f, false, false, true),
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
// Markdown document view
//==============================================================================

class TutorialMarkdownContent : public juce::Component
{
public:
    struct Block
    {
        enum class Kind
        {
            Heading,
            Paragraph,
            ListItem,
            CodeBlock,
            Table,
            Image,
            Rule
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

        std::unique_ptr<juce::TextLayout> layout;
        std::unique_ptr<juce::TextLayout> markerLayout;

        juce::Image image;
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

        if (contentWidth > 0)
            layoutBlocks();
        else
            setSize(1, 1);
    }

    juce::String title() const { return documentTitle; }
    int requiredHeight() const { return contentHeight; }

    void applyTheme()
    {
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

    std::function<void(const juce::Image&, const juce::String&)>
        onImageClicked;

    void mouseMove(const juce::MouseEvent& e) override
    {
        setMouseCursor(imageAt(e.getPosition()) != nullptr
                           ? juce::MouseCursor::PointingHandCursor
                           : juce::MouseCursor::NormalCursor);
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        setMouseCursor(juce::MouseCursor::NormalCursor);
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;

        const auto* block = imageAt(e.getPosition());

        if (block != nullptr && block->hasImage && onImageClicked != nullptr)
            onImageClicked(block->image, block->imageAlt);
    }

    void paint(juce::Graphics& g) override
    {
        for (const auto& block : blocks)
        {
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
                    if (block.hasImage)
                    {
                        g.drawImageWithin(block.image,
                                          juce::roundToInt(block.imageBounds.getX()),
                                          juce::roundToInt(block.imageBounds.getY()),
                                          juce::roundToInt(block.imageBounds.getWidth()),
                                          juce::roundToInt(block.imageBounds.getHeight()),
                                          juce::RectanglePlacement::centred,
                                          false);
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
            const juce::String line = lines[i];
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
                    const float size = block.level <= 2 ? 15.0f
                                       : block.level == 3 ? 13.0f
                                                          : 12.0f;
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
                    const auto attributed = makeInlineAttributed(
                        block.text, 12.5f, text, false, false, 2.0f);
                    block.layout = makeLayout(attributed, avail);
                    block.height = block.layout->getHeight();
                    after = 8.0f;
                    break;
                }

                case Block::Kind::ListItem:
                {
                    const float baseX =
                        left + (float) block.level * 14.0f;
                    const float markerWidth = 22.0f;
                    const auto markerText =
                        block.ordered
                            ? juce::String(block.orderNumber) + "."
                            : juce::String::charToString((juce::juce_wchar) 0x2022);
                    const auto markerAttributed = makeInlineAttributed(
                        markerText, 12.5f, accent, true, false, 1.0f);
                    block.markerLayout =
                        makeLayout(markerAttributed, markerWidth - 3.0f);
                    block.markerX = baseX;
                    block.textX = baseX + markerWidth;
                    block.textWidth =
                        juce::jmax(30.0f, (float) contentWidth - block.textX);

                    const auto attributed = makeInlineAttributed(
                        block.text, 12.5f, text, false, false, 2.0f);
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
                                      inlineFont(11.0f, false, false, true),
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

                    std::vector<float> weights((size_t) cols, 1.0f);

                    for (const auto& row : block.table)
                        for (int c = 0; c < (int) row.size(); ++c)
                            weights[(size_t) c] =
                                juce::jmax(weights[(size_t) c],
                                           (float) plainTextOfMarkdown(
                                               row[(size_t) c])
                                               .length());

                    float totalWeight = 0.0f;

                    for (float weight : weights)
                        totalWeight += weight;

                    if (totalWeight <= 0.0f)
                        totalWeight = 1.0f;

                    const float usable =
                        juce::jmax(30.0f, avail - (float) (cols - 1));
                    block.colWidths.resize((size_t) cols);
                    float widthSum = 0.0f;

                    for (int c = 0; c < cols; ++c)
                    {
                        block.colWidths[(size_t) c] =
                            juce::jmax(54.0f, usable * weights[(size_t) c]
                                                  / totalWeight);
                        widthSum += block.colWidths[(size_t) c];
                    }

                    if (widthSum > usable)
                    {
                        const float scale = usable / widthSum;

                        for (float& columnWidth : block.colWidths)
                            columnWidth *= scale;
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
                            const auto attributed = makeInlineAttributed(
                                cell, 11.5f, header ? accent : text, header,
                                false, 1.5f);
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
                        block.image = loadTutorialImage(block.imagePath,
                                                       documentBaseDir);
                        block.hasImage = block.image.isValid();
                        block.imageTried = true;
                    }

                    if (block.hasImage)
                    {
                        const float imageWidth =
                            (float) juce::jmax(1, block.image.getWidth());
                        const float imageHeight =
                            (float) juce::jmax(1, block.image.getHeight());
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
                            "[Bild: " + block.imageAlt + "]", 11.0f,
                            dimText, false, true, 1.5f);
                        block.layout = makeLayout(attributed, avail);
                        block.height = block.layout->getHeight();
                        after = 6.0f;
                    }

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

    content->onImageClicked = [this](const juce::Image& image,
                                     const juce::String& description)
    {
        if (onImageClicked != nullptr)
            onImageClicked(image, description);
    };

    titleLabel.setInterceptsMouseClicks(false, false);
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setMinimumHorizontalScale(0.65f);
    addAndMakeVisible(titleLabel);

    closeButton.setButtonText("X");
    closeButton.setClickingTogglesState(false);
    closeButton.setTooltip("Close the tutorial window");
    closeButton.setLookAndFeel(&squareLookAndFeel());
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
    titleLabel.setFont(juce::Font(klangfont::options(
        designtokens::typography::overlayTitle - 1.0f, juce::Font::bold)));
    titleLabel.setColour(juce::Label::textColourId, text);

    closeButton.setColour(juce::TextButton::buttonColourId, control);
    closeButton.setColour(juce::TextButton::buttonOnColourId, accent);
    closeButton.setColour(juce::TextButton::textColourOffId, text);
    closeButton.setColour(juce::TextButton::textColourOnId, background);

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
    dockedRight = true;
    minimized = false;
    restoreHeight = 0;
    viewport.setVisible(true);
    setBounds(bounds.getWidth() - width - dockMargin, dockMargin, width,
              juce::jmax(headerHeight,
                         bounds.getHeight() - 2 * dockMargin));
    resized();
    repaint();
}

void TutorialOverlay::parentBoundsChanged(juce::Rectangle<int> bounds)
{
    if (bounds.isEmpty())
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

    if (w <= 0 || h <= 0)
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
    if (! minimized)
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

void TutorialOverlay::resized()
{
    auto bounds = getLocalBounds();
    auto header = bounds.removeFromTop(headerHeight);

    constexpr int closeWidth = 28;
    closeButton.setBounds(header.removeFromRight(closeWidth + 10)
                              .withSizeKeepingCentre(closeWidth, 22));
    titleLabel.setBounds(32, 0, juce::jmax(20, header.getWidth() - 42),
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
    if (e.mods.isPopupMenu())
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
    if (minimized == shouldBeMinimized)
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

void TutorialImageViewer::showImage(const juce::Image& newImage,
                                    const juce::String& newDescription)
{
    if (! newImage.isValid())
        return;

    image = newImage;
    description = newDescription.trim();
    setVisible(true);
    toFront(true);
    grabKeyboardFocus();
    repaint();
}

void TutorialImageViewer::applyTheme()
{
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

    auto bounds = getLocalBounds();
    auto hintArea = bounds.removeFromBottom(30);
    auto titleArea =
        description.isNotEmpty() ? bounds.removeFromTop(40) : juce::Rectangle<int>();
    auto imageArea = bounds.reduced(40, 8);

    if (image.isValid() && imageArea.getWidth() > 0
        && imageArea.getHeight() > 0)
    {
        const float imageWidth = (float) juce::jmax(1, image.getWidth());
        const float imageHeight = (float) juce::jmax(1, image.getHeight());
        const float scale =
            juce::jmin((float) imageArea.getWidth() / imageWidth,
                       (float) imageArea.getHeight() / imageHeight);
        const float width = imageWidth * scale;
        const float height = imageHeight * scale;
        const auto target = juce::Rectangle<float>(
            (float) imageArea.getX()
                + ((float) imageArea.getWidth() - width) * 0.5f,
            (float) imageArea.getY()
                + ((float) imageArea.getHeight() - height) * 0.5f,
            width, height);

        g.setImageResamplingQuality(
            juce::Graphics::highResamplingQuality);
        g.drawImage(image, target);
        g.setColour(outline);
        g.drawRect(target, 1.0f);
    }

    if (description.isNotEmpty())
    {
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(
            klangfont::options(designtokens::typography::body,
                               juce::Font::bold)));
        g.drawFittedText(description, titleArea.reduced(48, 4),
                         juce::Justification::centred, 2);
    }

    g.setColour(juce::Colours::white.withAlpha(0.72f));
    g.setFont(juce::Font(
        klangfont::options(designtokens::typography::description)));
    g.drawFittedText("Click anywhere or press Esc to close", hintArea,
                     juce::Justification::centred, 1);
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
