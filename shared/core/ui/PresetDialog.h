#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <vector>

#include "../UiTheme.h"
#include "../PluginLookAndFeel.h"
#include "../DesignTokens.h"
#include "../UiFont.h"
#include "../PresetTags.h"

namespace polyui
{
using namespace polytheme;

// One entry of the Save-As folder selector. Keys are relative to the preset
// bank root with '/' separators; an empty key is the bank root itself.
struct PresetFolderOption
{
    juce::String key;
    juce::String label;
};

// Themed drop-down field for the folder row. Painted like the header preset
// combo (control fill, outline frame, accent chevron) so the dialog matches the
// rest of the editor.
class PresetFolderBox : public juce::Component
{
public:
    PresetFolderBox()
    {
        setWantsKeyboardFocus(true);
        interaction::declare(*this, interaction::Cursor::Hand,
                             interaction::Hover::None);
    }

    std::function<void()> onClick;

    void setText(const juce::String& value)
    {
        text = value;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const auto full = getLocalBounds();
if (editorUsesNewTheme()) {
        const auto rf = full.toFloat();
        g.setColour(klangtheme::dropdownFill());
        g.fillRoundedRectangle(rf, klangtheme::geometry::radiusControl);
        g.setColour(klangtheme::color::border::hairline);
        g.drawRoundedRectangle(rf.reduced(0.5f), klangtheme::geometry::radiusControl,
                               klangtheme::geometry::strokeHairline);
} else {
        const auto fill = control;

        g.setColour(fill);
        g.fillRect(full);
        g.setColour(outline);
        g.drawRect(full, 1);
}

        g.setFont(juce::Font(klangfont::options(
            designtokens::typography::dialogBody)));
if (editorUsesNewTheme()) {
        g.setColour(klangtheme::color::text::primaryWhite);
} else {
        g.setColour(textColour);
}
        g.drawText(text, full.withTrimmedLeft(8).withTrimmedRight(26),
                   juce::Justification::centredLeft, true);

        const float cx = (float) full.getRight() - 12.0f;
        const float cy = (float) full.getCentreY();
        juce::Path arrow;
        arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
        arrow.lineTo(cx, cy + 2.0f);
        arrow.lineTo(cx + 4.0f, cy - 2.0f);
if (editorUsesNewTheme()) {
        g.setColour(klangtheme::color::text::labelGray);
} else {
        g.setColour(accent);
}
        g.strokePath(arrow, juce::PathStrokeType(1.5f));
    }

    void mouseDown(const juce::MouseEvent&) override
    {
        grabKeyboardFocus();

        if (onClick != nullptr)
            onClick();
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey)
        {
            if (onClick != nullptr)
                onClick();

            return true;
        }

        return false;
    }

    void applyTheme(juce::Colour textIn)
    {
        textColour = textIn;
        repaint();
    }

private:
    juce::String text;
    juce::Colour textColour;
};

// Editable tag chips plus an inline entry field with completion suggestions.
// Used below the tags label in the Save / Save As dialog. Chips carry a close
// zone (X) like the Multi-Edit bar; while typing, matching known tags are
// listed underneath and can be picked by click, Up/Down + Enter or Tab.
class PresetTagEditor : public juce::Component
{
public:
    struct Chip
    {
        juce::Rectangle<float> rect;
        juce::Rectangle<float> closeZone;
        juce::String label;
        int index = -1;
    };

    struct TagInput : public juce::TextEditor
    {
        std::function<bool(const juce::KeyPress&)> keyHandler;

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (keyHandler != nullptr && keyHandler(key))
                return true;

            return juce::TextEditor::keyPressed(key);
        }
    };

    PresetTagEditor()
    {
        input.setMultiLine(false);
        input.setReturnKeyStartsNewLine(false);
        input.setFont(juce::Font(klangfont::options(
            designtokens::typography::dialogBody)));
        input.setIndents(8, 5);
        input.onTextChange = [this] { handleTextChanged(); };
        input.onReturnKey = [this] { handleReturnKey(); };
        input.keyHandler = [this](const juce::KeyPress& key)
        {
            return handleKey(key);
        };
        addAndMakeVisible(input);
    }

    std::function<void()> onLayoutChanged;
    std::function<void()> onAcceptRequested;
    std::function<void()> onCancelRequested;

    void setKnownTags(const std::vector<juce::String>& known)
    {
        knownTags = known;
        updateSuggestions(input.getText());
    }

    void setTags(const juce::StringArray& newTags)
    {
        tags.clear();

        for (const auto& tag : newTags)
            klangtags::addUnique(tags, tag);

        updateSuggestions(input.getText());
        repaint();
    }

    juce::StringArray getTags() const { return tags; }
    juce::String getInputText() const { return input.getText(); }
    int getInputCaret() const { return input.getCaretPosition(); }

    void setInputText(const juce::String& text)
    {
        suppressTextChange = true;
        input.setText(text, false);
        suppressTextChange = false;
        updateSuggestions(text);
    }

    void focusInput()
    {
        input.grabKeyboardFocus();
    }

    bool inputHasFocus() const
    {
        return input.hasKeyboardFocus(true);
    }

    void setInputCaret(int position)
    {
        input.setCaretPosition(juce::jlimit(0, input.getTotalNumChars(), position));
    }

    void commitPendingInput()
    {
        const auto text = input.getText().trim();

        if (text.isEmpty())
            return;

        if (addTag(text))
        {
            clearInput();
            updateSuggestions({});
            repaint();
        }
    }

    void applyTheme(juce::Colour controlIn, juce::Colour textIn,
                    juce::Colour dimTextIn, juce::Colour accentIn,
                    juce::Colour outlineIn)
    {
        controlColour = controlIn;
        textColour = textIn;
        dimTextColour = dimTextIn;
        accentColour = accentIn;
        outlineColour = outlineIn;

        input.setColour(juce::TextEditor::backgroundColourId, controlColour);
        input.applyColourToAllText(textColour, true);
        input.setColour(juce::TextEditor::outlineColourId, outlineColour);
        input.setColour(juce::TextEditor::focusedOutlineColourId, accentColour);
        input.setColour(juce::TextEditor::highlightColourId,
                        polytheme::roles::editorSelection());
        input.setColour(juce::TextEditor::highlightedTextColourId, textColour);
        input.setColour(juce::CaretComponent::caretColourId, accentColour);
        input.setTextToShowWhenEmpty("Add tag and press Enter", dimTextColour);
        repaint();
    }

    int measureHeight(int width) const
    {
        const auto layout = computeLayout(juce::jmax(1, width));
        const int base = layout.inputY + kInputHeight;

        if (layout.visibleSuggestions <= 0)
            return base;

        return layout.suggestionsY + layout.visibleSuggestions * kSuggestionRowH;
    }

    void resized() override
    {
        const auto layout = computeLayout(getWidth());
        input.setBounds(0, layout.inputY, getWidth(), kInputHeight);
    }

    void paint(juce::Graphics& g) override
    {
        const auto layout = computeLayout(getWidth());
        const auto chipFont = chipFontFor();

        for (const auto& chip : layout.chips)
        {
            const bool hovered = chip.index == hoveredChip;
            const auto rf = chip.rect;

            g.setColour(controlColour);
            g.fillRoundedRectangle(rf, 2.0f);
            g.setColour(accentColour);
            g.drawRoundedRectangle(rf.reduced(hovered ? 0.75f : 0.5f), 2.0f,
                                   hovered ? 1.5f : 1.0f);

            g.setFont(chipFont);
            g.setColour(accentColour);
            g.drawText(chip.label,
                       rf.withTrimmedLeft(8.0f)
                           .withTrimmedRight(chip.closeZone.getWidth())
                           .toNearestInt(),
                       juce::Justification::centredLeft, true);

            const auto c = chip.closeZone.getCentre();
            const float r = 3.2f;
            g.setColour(accentColour.withAlpha(hovered ? 1.0f : 0.75f));
            g.drawLine(c.x - r, c.y - r, c.x + r, c.y + r,
                       hovered ? 1.7f : 1.3f);
            g.drawLine(c.x - r, c.y + r, c.x + r, c.y - r,
                       hovered ? 1.7f : 1.3f);
        }

        if (layout.visibleSuggestions > 0)
        {
            const int width = getWidth();
            const auto box = juce::Rectangle<int>(
                0, layout.suggestionsY, width,
                layout.visibleSuggestions * kSuggestionRowH);
            g.setColour(controlColour);
            g.fillRect(box);
            g.setColour(outlineColour);
            g.drawRect(box, 1);

            for (int i = 0; i < layout.visibleSuggestions; ++i)
            {
                const auto row = juce::Rectangle<int>(
                    1, layout.suggestionsY + i * kSuggestionRowH + 1,
                    juce::jmax(1, width - 2), kSuggestionRowH - 2);
                const bool highlighted = i == highlightedSuggestion;
                if (highlighted)
                {
                    g.setColour(polytheme::roles::accentSubtle());
                    g.fillRect(row);
                }

                g.setFont(juce::Font(klangfont::options(
                    designtokens::typography::popupRow)));
                g.setColour(highlighted ? textColour : dimTextColour);
                g.drawText(suggestions[(size_t) i],
                           row.withTrimmedLeft(8).withTrimmedRight(8),
                           juce::Justification::centredLeft, true);
            }
        }
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        updateHover(e.getPosition());
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (hoveredChip != -1 || hoveredSuggestion != -1)
        {
            hoveredChip = -1;
            hoveredSuggestion = -1;
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition().toFloat();
        const auto layout = computeLayout(getWidth());

        for (const auto& chip : layout.chips)
        {
            if (! chip.closeZone.contains(p))
                continue;

            if (juce::isPositiveAndBelow(chip.index, tags.size()))
                tags.remove(chip.index);

            hoveredChip = -1;
            updateSuggestions(input.getText());
            notifyLayoutChanged();
            repaint();
            input.grabKeyboardFocus();
            return;
        }

        const int suggestion = suggestionAt(e.getPosition(), layout);
        if (suggestion >= 0)
        {
            addTag(suggestions[(size_t) suggestion]);
            clearInput();
            updateSuggestions({});
            notifyLayoutChanged();
            repaint();
            input.grabKeyboardFocus();
            return;
        }

        input.grabKeyboardFocus();
    }

private:
    struct Layout
    {
        std::vector<Chip> chips;
        int inputY = 0;
        int suggestionsY = 0;
        int visibleSuggestions = 0;
    };

    static constexpr int kChipH = 22;
    static constexpr int kChipGap = 6;
    static constexpr int kChipRowGap = 6;
    static constexpr int kCloseW = 18;
    static constexpr int kInputHeight = 30;
    static constexpr int kSuggestionRowH = 24;
    static constexpr int kMaxVisibleSuggestions = 5;

    static juce::Font chipFontFor()
    {
        return juce::Font(klangfont::options(
            designtokens::typography::popupRow));
    }

    Layout computeLayout(int width) const
    {
        Layout layout;
        const auto font = chipFontFor();
        int x = 0;
        int y = 0;

        for (int i = 0; i < tags.size(); ++i)
        {
            const auto& label = tags[i];
            const float textW = juce::GlyphArrangement::getStringWidth(
                font, label);
            const int w = juce::jmax(
                46, juce::roundToInt(textW) + 10 + kCloseW + 8);
            if (x > 0 && x + w > width)
            {
                x = 0;
                y += kChipH + kChipRowGap;
            }
            const juce::Rectangle<float> chip(
                (float) x, (float) y, (float) w, (float) kChipH);
            Chip c;
            c.rect = chip;
            c.closeZone = { chip.getRight() - (float) kCloseW, chip.getY(),
                            (float) kCloseW, chip.getHeight() };
            c.label = label;
            c.index = i;
            layout.chips.push_back(c);
            x += w + kChipGap;
        }

        layout.inputY = layout.chips.empty() ? 0 : y + kChipH + kChipRowGap;
        layout.suggestionsY = layout.inputY + kInputHeight + 4;
        layout.visibleSuggestions = juce::jlimit(
            0, kMaxVisibleSuggestions, (int) suggestions.size());
        return layout;
    }

    int suggestionAt(const juce::Point<int>& position,
                     const Layout& layout) const
    {
        if (layout.visibleSuggestions <= 0
            || position.y < layout.suggestionsY)
            return -1;

        const int row =
            (position.y - layout.suggestionsY) / kSuggestionRowH;
        return juce::jlimit(-1, layout.visibleSuggestions - 1, row);
    }

    void updateHover(const juce::Point<int>& position)
    {
        int chipIndex = -1;
        const auto layout = computeLayout(getWidth());
        const auto p = position.toFloat();

        for (const auto& chip : layout.chips)
            if (chip.closeZone.contains(p))
            {
                chipIndex = chip.index;
                break;
            }

        const int suggestion = suggestionAt(position, layout);

        if (chipIndex != hoveredChip || suggestion != hoveredSuggestion)
        {
            hoveredChip = chipIndex;
            hoveredSuggestion = suggestion;
            if (suggestion >= 0)
                highlightedSuggestion = suggestion;
            repaint();
        }
    }

    bool addTag(const juce::String& raw)
    {
        const auto added = klangtags::addUnique(tags, raw);
        if (added.isEmpty())
            return false;

        return true;
    }

    void clearInput()
    {
        suppressTextChange = true;
        input.setText({}, false);
        suppressTextChange = false;
    }

    void handleTextChanged()
    {
        if (suppressTextChange)
            return;

        auto text = input.getText();
        if (text.containsChar(',') || text.containsChar(';'))
        {
            juce::String piece;
            juce::String remainder;

            for (int i = 0; i < text.length(); ++i)
            {
                const auto c = text[i];

                if (c == ',' || c == ';')
                {
                    addTag(piece);
                    piece.clear();
                }
                else
                {
                    piece += c;
                }
            }

            remainder = piece.trimStart();
            suppressTextChange = true;
            input.setText(remainder, false);
            input.setCaretPosition(remainder.length());
            suppressTextChange = false;
            text = remainder;
            notifyLayoutChanged();
        }

        updateSuggestions(text);
        repaint();
    }

    void updateSuggestions(const juce::String& typed)
    {
        auto next = klangtags::suggestionsFor(knownTags, tags, typed);

        if (next == suggestions)
            return;

        suggestions = std::move(next);
        highlightedSuggestion = -1;
        hoveredSuggestion = -1;
        notifyLayoutChanged();
        repaint();
    }

    bool handleKey(const juce::KeyPress& key)
    {
        if (key == juce::KeyPress::escapeKey)
        {
            if (onCancelRequested != nullptr)
                onCancelRequested();

            return true;
        }

        if (key == juce::KeyPress::upKey
            || key == juce::KeyPress::downKey)
        {
            if (suggestions.empty())
                return false;

            const int count = (int) suggestions.size();
            const int delta = key == juce::KeyPress::downKey ? 1 : -1;

            if (highlightedSuggestion < 0)
                highlightedSuggestion = delta > 0 ? 0 : count - 1;
            else
                highlightedSuggestion =
                    ((highlightedSuggestion + delta) % count + count) % count;

            repaint();
            return true;
        }

        if (key == juce::KeyPress::tabKey)
        {
            if (suggestions.empty())
                return false;

            const int index = juce::jlimit(
                0, (int) suggestions.size() - 1,
                highlightedSuggestion >= 0 ? highlightedSuggestion : 0);
            const auto completion = suggestions[(size_t) index];
            suppressTextChange = true;
            input.setText(completion, false);
            input.setCaretPosition(completion.length());
            suppressTextChange = false;
            updateSuggestions(input.getText());
            repaint();
            return true;
        }

        if (key == juce::KeyPress::returnKey)
            return false; // handled by TextEditor::onReturnKey

        return false;
    }

    void handleReturnKey()
    {
        const auto typed = input.getText().trim();

        if (typed.isNotEmpty())
        {
            addTag(typed);
            clearInput();
            updateSuggestions({});
            notifyLayoutChanged();
            repaint();
            return;
        }

        if (! suggestions.empty())
        {
            const int index = juce::jlimit(
                0, (int) suggestions.size() - 1,
                highlightedSuggestion >= 0 ? highlightedSuggestion : 0);
            addTag(suggestions[(size_t) index]);
            clearInput();
            updateSuggestions({});
            notifyLayoutChanged();
            repaint();
            return;
        }

        if (onAcceptRequested != nullptr)
            onAcceptRequested();
    }

    void notifyLayoutChanged()
    {
        if (onLayoutChanged != nullptr)
            onLayoutChanged();
    }

    juce::StringArray tags;
    std::vector<juce::String> knownTags;
    std::vector<juce::String> suggestions;
    int highlightedSuggestion = -1;
    int hoveredChip = -1;
    int hoveredSuggestion = -1;
    bool suppressTextChange = false;
    TagInput input;
    juce::Colour controlColour = polytheme::control;
    juce::Colour textColour = polytheme::text;
    juce::Colour dimTextColour = polytheme::dimText;
    juce::Colour accentColour = polytheme::accent;
    juce::Colour outlineColour = polytheme::outline;
};

// Square, theme-coloured replacement for the system alert window: dimmed
// background, framed panel, optional message and folder rows, optional name
// field and two buttons. Enter accepts, Escape cancels.
class PresetNameDialog : public juce::Component
{
public:
    PresetNameDialog()
    {
        setWantsKeyboardFocus(true);

        title.setJustificationType(juce::Justification::centred);
        title.setFont(juce::Font(klangfont::options(
            designtokens::typography::dialogTitle, juce::Font::bold)));
        addAndMakeVisible(title);

        message.setJustificationType(juce::Justification::centred);
        message.setFont(juce::Font(klangfont::options(
            designtokens::typography::dialogBody)));
        addAndMakeVisible(message);

        for (auto* label : { &folderLabel, &nameLabel, &presetLabel,
                              &descriptionLabel, &tagsLabel })
        {
            label->setJustificationType(juce::Justification::centredLeft);
            label->setFont(juce::Font(klangfont::options(
                designtokens::typography::heading, juce::Font::bold)));
            addChildComponent(*label);
        }

        folderLabel.setText("FOLDER", juce::dontSendNotification);
        nameLabel.setText("NAME", juce::dontSendNotification);
        presetLabel.setText("PRESET", juce::dontSendNotification);
        descriptionLabel.setText("DESCRIPTION", juce::dontSendNotification);
        tagsLabel.setText("TAGS", juce::dontSendNotification);

        tagEditor.onLayoutChanged = [this]
        {
            resized();
            repaint();
        };
        tagEditor.onAcceptRequested = [this] { accept(); };
        tagEditor.onCancelRequested = [this] { cancel(); };
        addChildComponent(tagEditor);

        presetKeyLabel.setJustificationType(juce::Justification::centredLeft);
        presetKeyLabel.setMinimumHorizontalScale(0.78f);
        presetKeyLabel.setBorderSize(juce::BorderSize<int>(0, 8, 0, 8));
        addChildComponent(presetKeyLabel);

        folderBox.onClick = [this] { showFolderMenu(); };
        addChildComponent(folderBox);

        nameEditor.setMultiLine(false);
        nameEditor.setReturnKeyStartsNewLine(false);
        nameEditor.setFont(juce::Font(klangfont::options(
            designtokens::typography::dialogBody)));
        nameEditor.setIndents(8, 5);
        nameEditor.onReturnKey = [this] { accept(); };
        nameEditor.onEscapeKey = [this] { cancel(); };
        addChildComponent(nameEditor);

        newFolderEditor.setMultiLine(false);
        newFolderEditor.setReturnKeyStartsNewLine(false);
        newFolderEditor.setFont(juce::Font(klangfont::options(
            designtokens::typography::dialogBody)));
        newFolderEditor.setIndents(8, 5);
        newFolderEditor.setInputRestrictions(64);
        newFolderEditor.setTextToShowWhenEmpty("Folder name", dimText);
        newFolderEditor.onReturnKey = [this] { createFolder(); };
        newFolderEditor.onEscapeKey = [this] { cancelNewFolder(); };
        addChildComponent(newFolderEditor);

        descriptionEditor.setMultiLine(true, true);
        descriptionEditor.setReturnKeyStartsNewLine(true);
        descriptionEditor.setFont(juce::Font(klangfont::options(
            designtokens::typography::dialogBody)));
        descriptionEditor.setIndents(8, 6);
        descriptionEditor.setTextToShowWhenEmpty(
            "Optional description shown in the preset tooltip", dimText);
        descriptionEditor.onEscapeKey = [this] { cancel(); };
        addChildComponent(descriptionEditor);

        for (auto* button : { &acceptButton, &cancelButton, &newFolderButton,
                              &createFolderButton, &cancelNewFolderButton })
        {
            button->setClickingTogglesState(false);
            button->setLookAndFeel(&editorLookAndFeel());
            addChildComponent(*button);
        }

        addAndMakeVisible(acceptButton);
        addAndMakeVisible(cancelButton);

        acceptButton.onClick = [this] { accept(); };
        cancelButton.onClick = [this] { cancel(); };
        newFolderButton.onClick = [this] { beginNewFolder(); };
        createFolderButton.onClick = [this] { createFolder(); };
        cancelNewFolderButton.onClick = [this] { cancelNewFolder(); };

        newFolderButton.setButtonText("New...");
        createFolderButton.setButtonText("Create");
        cancelNewFolderButton.setButtonText("Cancel");
    }

    // An empty name means confirmation only: the text field is hidden.
    // folderOptions switches the dialog into Save-As mode: a folder selector
    // row appears above the name field.
    void configure(const juce::String& titleText, const juce::String& messageText,
                   const juce::String& initialName, const juce::String& acceptText,
                   const std::vector<PresetFolderOption>* folderOptions = nullptr,
                   const juce::String& initialFolderKey = {},
                   bool showDescription = false,
                   const juce::String& initialDescription = {},
                   const juce::String& presetKeyText = {},
                   bool showTags = false,
                   const juce::StringArray& initialTags = {},
                   const std::vector<juce::String>* tagSuggestions = nullptr)
    {
        title.setText(titleText, juce::dontSendNotification);
        message.setText(messageText, juce::dontSendNotification);
        acceptButton.setButtonText(acceptText);
        cancelButton.setButtonText("Cancel");

        hasName = initialName.isNotEmpty();
        hasMessage = messageText.isNotEmpty();
        hasFolder = folderOptions != nullptr && ! folderOptions->empty();
        hasDescription = showDescription;
        hasTags = showTags;
        showPresetKey = ! hasFolder && ! hasName && presetKeyText.isNotEmpty();
        creatingFolder = false;
        tagEditor.setKnownTags(tagSuggestions != nullptr
                                   ? *tagSuggestions
                                   : std::vector<juce::String>{});
        tagEditor.setTags(hasTags ? initialTags : juce::StringArray());
        tagEditor.setInputText({});

        folderOptionsList = hasFolder ? *folderOptions : std::vector<PresetFolderOption>{};
        selectedFolderKey.clear();

        if (hasFolder)
        {
            selectedFolderKey = folderOptionsList.front().key;

            for (const auto& option : folderOptionsList)
                if (option.key.equalsIgnoreCase(initialFolderKey))
                {
                    selectedFolderKey = option.key;
                    break;
                }

            updateFolderBoxText();
        }

        message.setVisible(hasMessage);
        nameEditor.setVisible(hasName);
        nameEditor.setText(initialName, false);
        // Anchor the selection at the start of the name; focusFirstControl()
        // then extends it to the end, leaving the caret after the last character.
        nameEditor.setCaretPosition(0);

        folderLabel.setVisible(hasFolder);
        folderBox.setVisible(hasFolder);
        newFolderButton.setVisible(hasFolder);
        nameLabel.setVisible(hasFolder && hasName);
        newFolderEditor.setVisible(false);
        createFolderButton.setVisible(false);
        cancelNewFolderButton.setVisible(false);

        descriptionLabel.setVisible(hasDescription);
        descriptionEditor.setVisible(hasDescription);
        descriptionEditor.setText(initialDescription, false);

        tagsLabel.setVisible(hasTags);
        tagEditor.setVisible(hasTags);

        presetLabel.setVisible(showPresetKey);
        presetKeyLabel.setVisible(showPresetKey);
        presetKeyLabel.setText(presetKeyText, juce::dontSendNotification);

        applyTheme();
        resized();
        repaint();
    }

    void applyTheme()
    {
        title.setColour(juce::Label::textColourId, accent);
        message.setColour(juce::Label::textColourId, dimText);
        folderLabel.setColour(juce::Label::textColourId, accent);
        nameLabel.setColour(juce::Label::textColourId, accent);
        presetLabel.setColour(juce::Label::textColourId, accent);
        descriptionLabel.setColour(juce::Label::textColourId, accent);
        tagsLabel.setColour(juce::Label::textColourId, accent);
        presetKeyLabel.setFont(juce::Font(klangfont::options(
            designtokens::typography::dialogBody)));
        presetKeyLabel.setColour(juce::Label::backgroundColourId, control);
        presetKeyLabel.setColour(juce::Label::textColourId, text);
        presetKeyLabel.setColour(juce::Label::outlineColourId, outline);
        folderBox.applyTheme(text);

        nameEditor.setColour(juce::TextEditor::backgroundColourId, control);
        nameEditor.applyColourToAllText(text, true);
        nameEditor.setColour(juce::TextEditor::outlineColourId, outline);
        nameEditor.setColour(juce::TextEditor::focusedOutlineColourId, accent);
        nameEditor.setColour(juce::TextEditor::highlightColourId,
                             polytheme::roles::editorSelection());
        nameEditor.setColour(juce::TextEditor::highlightedTextColourId, text);
        nameEditor.setColour(juce::CaretComponent::caretColourId, accent);

        newFolderEditor.setColour(juce::TextEditor::backgroundColourId, control);
        newFolderEditor.applyColourToAllText(text, true);
        newFolderEditor.setColour(juce::TextEditor::outlineColourId, outline);
        newFolderEditor.setColour(juce::TextEditor::focusedOutlineColourId, accent);
        newFolderEditor.setColour(juce::TextEditor::highlightColourId,
                                  polytheme::roles::editorSelection());
        newFolderEditor.setColour(juce::TextEditor::highlightedTextColourId, text);
        newFolderEditor.setColour(juce::CaretComponent::caretColourId, accent);
        newFolderEditor.setTextToShowWhenEmpty("Folder name", dimText);

        descriptionEditor.setColour(juce::TextEditor::backgroundColourId,
                                    control);
        descriptionEditor.applyColourToAllText(text, true);
        descriptionEditor.setColour(juce::TextEditor::outlineColourId, outline);
        descriptionEditor.setColour(juce::TextEditor::focusedOutlineColourId,
                                    accent);
        descriptionEditor.setColour(juce::TextEditor::highlightColourId,
                                    polytheme::roles::editorSelection());
        descriptionEditor.setColour(juce::TextEditor::highlightedTextColourId,
                                    text);
        descriptionEditor.setColour(juce::CaretComponent::caretColourId,
                                    accent);
        descriptionEditor.setTextToShowWhenEmpty(
            "Optional description shown in the preset tooltip", dimText);

        tagEditor.applyTheme(control, text, dimText, accent, outline);

        for (auto* button : { &acceptButton, &cancelButton, &newFolderButton,
                              &createFolderButton, &cancelNewFolderButton })
        {
            button->setColour(juce::TextButton::buttonColourId, control);
            button->setColour(juce::TextButton::buttonOnColourId, accent);
            button->setColour(juce::TextButton::textColourOffId, accent);
            button->setColour(juce::TextButton::textColourOnId, background);
        }

        auto& lf = squareLookAndFeel();
        lf.setColour(juce::PopupMenu::backgroundColourId,
                     polytheme::roles::menuFill());
        lf.setColour(juce::PopupMenu::textColourId, text);
        lf.setColour(juce::PopupMenu::highlightedBackgroundColourId,
                     polytheme::roles::accentSubtle());
        lf.setColour(juce::PopupMenu::highlightedTextColourId, text);
        lf.setColour(juce::PopupMenu::headerTextColourId, dimText);
    }

    void focusFirstControl()
    {
        if (hasName)
        {
            nameEditor.grabKeyboardFocus();
            nameEditor.moveCaretToEnd(true);
        }
        else if (hasDescription)
        {
            descriptionEditor.grabKeyboardFocus();
            descriptionEditor.moveCaretToEnd(true);
        }
        else if (hasTags)
        {
            tagEditor.focusInput();
        }
        else
        {
            acceptButton.grabKeyboardFocus();
        }
    }

    std::function<void(const juce::String& name,
                       const juce::String& folderKey,
                       const juce::String& description,
                       const juce::StringArray& tags)> onAccept;
    // Returns an empty string when the entered name/folder target is valid,
    // otherwise the error text shown in the dialog (the dialog stays open).
    std::function<juce::String(const juce::String& name,
                               const juce::String& folderKey)> validateName;
    // Validates a folder created via "New..." (Save As). Returns an empty
    // string when the folder key is allowed, otherwise the inline error.
    std::function<juce::String(const juce::String& folderKey)> validateFolderName;
    std::function<void()> onCancel;

    // Full editable state of the dialog, used to restore Save / Save As
    // inputs when the plugin editor is closed and reopened.
    struct State
    {
        juce::String nameText;
        juce::String descriptionText;
        juce::String folderKey;
        juce::String messageText;
        juce::String newFolderText;
        juce::StringArray tags;
        juce::String tagsInput;
        bool creatingFolder = false;
        int focusTarget = 0; // 0 none, 1 name, 2 description, 3 new folder, 4 folder, 5 tags
        int nameCaret = 0;
        int descriptionCaret = 0;
        int newFolderCaret = 0;
        int tagsCaret = 0;
    };

    State getState() const
    {
        State state;
        state.nameText = nameEditor.getText();
        state.descriptionText = descriptionEditor.getText();
        state.folderKey = selectedFolderKey;
        state.messageText = message.getText();
        state.newFolderText = newFolderEditor.getText();
        state.tags = tagEditor.getTags();
        state.tagsInput = tagEditor.getInputText();
        state.creatingFolder = creatingFolder;

        if (hasName && nameEditor.hasKeyboardFocus(true))
        {
            state.focusTarget = 1;
            state.nameCaret = nameEditor.getCaretPosition();
        }
        else if (hasDescription && descriptionEditor.hasKeyboardFocus(true))
        {
            state.focusTarget = 2;
            state.descriptionCaret = descriptionEditor.getCaretPosition();
        }
        else if (creatingFolder && newFolderEditor.hasKeyboardFocus(true))
        {
            state.focusTarget = 3;
            state.newFolderCaret = newFolderEditor.getCaretPosition();
        }
        else if (hasFolder && folderBox.hasKeyboardFocus(true))
        {
            state.focusTarget = 4;
        }
        else if (hasTags && tagEditor.inputHasFocus())
        {
            state.focusTarget = 5;
            state.tagsCaret = tagEditor.getInputCaret();
        }

        return state;
    }

    void restoreState(const State& state)
    {
        if (hasName)
            nameEditor.setText(state.nameText, false);

        if (hasDescription)
            descriptionEditor.setText(state.descriptionText, false);

        if (hasTags)
        {
            tagEditor.setTags(state.tags);
            tagEditor.setInputText(state.tagsInput);
        }

        if (hasFolder)
        {
            selectedFolderKey.clear();

            for (const auto& option : folderOptionsList)
                if (option.key.equalsIgnoreCase(state.folderKey))
                {
                    selectedFolderKey = option.key;
                    break;
                }

            if (selectedFolderKey.isEmpty() && ! folderOptionsList.empty())
                selectedFolderKey = folderOptionsList.front().key;

            updateFolderBoxText();
        }

        if (state.messageText.isNotEmpty())
        {
            message.setText(state.messageText, juce::dontSendNotification);
            hasMessage = true;
            message.setVisible(true);
        }

        creatingFolder = hasFolder && state.creatingFolder;
        if (creatingFolder)
        {
            newFolderEditor.setText(state.newFolderText, false);
            newFolderEditor.setVisible(true);
            createFolderButton.setVisible(true);
            cancelNewFolderButton.setVisible(true);
        }
        else
        {
            newFolderEditor.setVisible(false);
            createFolderButton.setVisible(false);
            cancelNewFolderButton.setVisible(false);
        }

        resized();
        repaint();

        if (state.focusTarget == 1 && hasName)
        {
            nameEditor.grabKeyboardFocus();
            nameEditor.setCaretPosition(juce::jlimit(
                0, nameEditor.getTotalNumChars(), state.nameCaret));
        }
        else if (state.focusTarget == 2 && hasDescription)
        {
            descriptionEditor.grabKeyboardFocus();
            descriptionEditor.setCaretPosition(juce::jlimit(
                0, descriptionEditor.getTotalNumChars(),
                state.descriptionCaret));
        }
        else if (state.focusTarget == 3 && creatingFolder)
        {
            newFolderEditor.grabKeyboardFocus();
            newFolderEditor.setCaretPosition(juce::jlimit(
                0, newFolderEditor.getTotalNumChars(),
                state.newFolderCaret));
        }
        else if (state.focusTarget == 4 && hasFolder)
        {
            folderBox.grabKeyboardFocus();
        }
        else if (state.focusTarget == 5 && hasTags)
        {
            tagEditor.focusInput();
            tagEditor.setInputCaret(state.tagsCaret);
        }
        else
        {
            focusFirstControl();
        }
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(polytheme::roles::scrim());

        auto panel = panelBounds();
if (editorUsesNewTheme()) {
        const auto rf = panel.toFloat();
        g.setColour(klangtheme::color::surface::panel);
        g.fillRoundedRectangle(rf, klangtheme::geometry::radiusPanel);
        g.setColour(klangtheme::color::border::hairline);
        g.drawRoundedRectangle(rf.reduced(0.5f), klangtheme::geometry::radiusPanel,
                               klangtheme::geometry::strokeHairline);
} else {
        g.setColour(background);
        g.fillRect(panel);
        g.setColour(outline);
        g.drawRect(panel, 1);
        g.setColour(accent);
        g.fillRect(panel.getX(), panel.getY(), panel.getWidth(), 2);
}
    }

    void resized() override
    {
        auto panel = panelBounds().reduced(24);
        title.setBounds(panel.removeFromTop(26));

        if (hasMessage)
        {
            panel.removeFromTop(12);

            if (hasDescription)
            {
                message.setBounds(panel.removeFromTop(22));
                panel.removeFromTop(10);
            }
            else
            {
                message.setBounds(panel.removeFromTop(hasName ? 22 : 40));
            }
        }

        if (showPresetKey)
        {
            panel.removeFromTop(hasMessage ? 10 : 14);
            presetLabel.setBounds(panel.removeFromTop(14));
            panel.removeFromTop(4);
            presetKeyLabel.setBounds(panel.removeFromTop(30));
        }

        if (hasFolder)
        {
            panel.removeFromTop(hasMessage ? 10 : 14);
            folderLabel.setBounds(panel.removeFromTop(14));
            panel.removeFromTop(4);

            auto folderRow = panel.removeFromTop(30);
            const int newFolderWidth = 82;
            newFolderButton.setBounds(folderRow.removeFromRight(newFolderWidth));
            folderRow.removeFromRight(8);
            folderBox.setBounds(folderRow);

            if (creatingFolder)
            {
                panel.removeFromTop(8);
                auto createRow = panel.removeFromTop(30);
                constexpr int smallButtonWidth = 76;
                constexpr int smallGap = 6;
                cancelNewFolderButton.setBounds(
                    createRow.removeFromRight(smallButtonWidth));
                createRow.removeFromRight(smallGap);
                createFolderButton.setBounds(
                    createRow.removeFromRight(smallButtonWidth));
                createRow.removeFromRight(smallGap);
                newFolderEditor.setBounds(createRow);
            }
            else
            {
                newFolderEditor.setBounds({});
                createFolderButton.setBounds({});
                cancelNewFolderButton.setBounds({});
            }
        }

        if (hasName)
        {
            if (hasFolder)
            {
                panel.removeFromTop(12);
                nameLabel.setBounds(panel.removeFromTop(14));
                panel.removeFromTop(4);
                nameEditor.setBounds(panel.removeFromTop(30));
            }
            else
            {
                panel.removeFromTop(hasMessage ? 10 : 18);
                nameEditor.setBounds(panel.removeFromTop(30));
            }
        }

        if (hasDescription)
        {
            panel.removeFromTop(12);
            descriptionLabel.setBounds(panel.removeFromTop(14));
            panel.removeFromTop(4);
            descriptionEditor.setBounds(panel.removeFromTop(76));
        }

        if (hasTags)
        {
            panel.removeFromTop(12);
            tagsLabel.setBounds(panel.removeFromTop(14));
            panel.removeFromTop(4);
            const int tagHeight = tagEditor.measureHeight(panel.getWidth());
            tagEditor.setBounds(panel.removeFromTop(tagHeight));
        }

        auto buttonRow = panel.removeFromBottom(30);
        constexpr int gap = 12;
        const int buttonHeight =
            klangtheme::filmBase ? klangtheme::ui::layout::buttonHeight : 30;
        const int buttonWidth = juce::jmin(120, (buttonRow.getWidth() - gap) / 2);
        auto centred = buttonRow.withSizeKeepingCentre(buttonWidth * 2 + gap,
                                                       buttonHeight);
        acceptButton.setBounds(centred.removeFromLeft(buttonWidth));
        centred.removeFromLeft(gap);
        cancelButton.setBounds(centred.removeFromLeft(buttonWidth));
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (! panelBounds().contains(e.getPosition()))
            cancel();
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::returnKey)
        {
            accept();
            return true;
        }

        if (key == juce::KeyPress::escapeKey)
        {
            if (creatingFolder)
                cancelNewFolder();
            else
                cancel();

            return true;
        }

        return false;
    }

private:
    void accept()
    {
        const auto value = nameEditor.getText().trim();

        if (hasName && value.isEmpty())
            return;

        if (hasName && validateName != nullptr)
        {
            const auto error = validateName(
                value, hasFolder ? selectedFolderKey : juce::String());

            if (error.isNotEmpty())
            {
                message.setText(error, juce::dontSendNotification);
                hasMessage = true;
                message.setVisible(true);
                resized();
                repaint();
                return;
            }
        }

        if (hasTags)
            tagEditor.commitPendingInput();

        if (onAccept != nullptr)
            onAccept(value, hasFolder ? selectedFolderKey : juce::String(),
                     hasDescription ? descriptionEditor.getText().trim()
                                    : juce::String(),
                     hasTags ? tagEditor.getTags() : juce::StringArray());
    }

    void cancel()
    {
        if (onCancel != nullptr)
            onCancel();
    }

    juce::String selectedFolderLabel() const
    {
        for (const auto& option : folderOptionsList)
            if (option.key == selectedFolderKey)
                return option.label;

        return folderOptionsList.empty() ? juce::String("Presets")
                                         : folderOptionsList.front().label;
    }

    void updateFolderBoxText()
    {
        folderBox.setText(selectedFolderLabel());
    }

    void showFolderMenu()
    {
        if (folderOptionsList.empty())
            return;

        juce::PopupMenu menu;
        menu.setLookAndFeel(&editorLookAndFeel());

        constexpr int newFolderItemId = 10000;

        for (int i = 0; i < (int) folderOptionsList.size(); ++i)
            menu.addItem(i + 1, folderOptionsList[(size_t) i].label, true,
                         folderOptionsList[(size_t) i].key == selectedFolderKey);

        menu.addSeparator();
        menu.addItem(newFolderItemId, "New Folder...");

        juce::Component::SafePointer<PresetNameDialog> safeThis(this);

        menu.showMenuAsync(
            juce::PopupMenu::Options()
                .withTargetComponent(&folderBox)
                .withMinimumWidth(juce::jmax(folderBox.getWidth(), 220)),
            [safeThis, newFolderItemId](int result)
            {
                if (safeThis == nullptr || result <= 0)
                    return;

                if (result == newFolderItemId)
                {
                    safeThis->beginNewFolder();
                    return;
                }

                const int index = result - 1;

                if (! juce::isPositiveAndBelow(index, (int) safeThis->folderOptionsList.size()))
                    return;

                safeThis->selectedFolderKey =
                    safeThis->folderOptionsList[(size_t) index].key;
                safeThis->updateFolderBoxText();
                safeThis->repaint();
            });
    }

    void beginNewFolder()
    {
        if (! hasFolder)
            return;

        creatingFolder = true;
        newFolderEditor.setText({}, false);
        newFolderEditor.setVisible(true);
        createFolderButton.setVisible(true);
        cancelNewFolderButton.setVisible(true);
        resized();
        repaint();
        newFolderEditor.grabKeyboardFocus();
    }

    void cancelNewFolder()
    {
        if (! creatingFolder)
            return;

        creatingFolder = false;
        newFolderEditor.setVisible(false);
        createFolderButton.setVisible(false);
        cancelNewFolderButton.setVisible(false);
        resized();
        repaint();
    }

    void createFolder()
    {
        auto name = newFolderEditor.getText().trim();

        for (auto c : { '\\', '/', ':', '*', '?', '"', '<', '>', '|' })
            name = name.replaceCharacter(c, '_');

        name = name.trimCharactersAtStart(" .").trim();
        name = name.trimCharactersAtEnd(" .");

        if (name.isEmpty())
            return;

        name = name.substring(0, 64).trimCharactersAtEnd(" .");

        if (name.isEmpty())
            return;

        const auto parentLabel = selectedFolderLabel();
        const auto parentKey = selectedFolderKey;
        const auto newKey = parentKey.isEmpty() ? name
                                                : parentKey + "/" + name;

        if (validateFolderName != nullptr)
        {
            const auto error = validateFolderName(newKey);

            if (error.isNotEmpty())
            {
                message.setText(error, juce::dontSendNotification);
                hasMessage = true;
                message.setVisible(true);
                resized();
                repaint();
                return;
            }
        }

        for (size_t i = 0; i < folderOptionsList.size(); ++i)
        {
            if (folderOptionsList[i].key.equalsIgnoreCase(newKey))
            {
                selectedFolderKey = folderOptionsList[i].key;
                updateFolderBoxText();
                cancelNewFolder();
                nameEditor.grabKeyboardFocus();
                return;
            }
        }

        PresetFolderOption option;
        option.key = newKey;
        option.label = parentLabel + " / " + name;
        folderOptionsList.push_back(option);

        std::sort(folderOptionsList.begin(), folderOptionsList.end(),
                  [](const PresetFolderOption& a, const PresetFolderOption& b)
                  {
                      return a.label.compareIgnoreCase(b.label) < 0;
                  });

        selectedFolderKey = newKey;
        updateFolderBoxText();
        cancelNewFolder();
        nameEditor.grabKeyboardFocus();
    }

    int contentHeight() const
    {
        int height = 26;

        if (hasMessage)
        {
            if (hasDescription)
                height += 12 + 22 + 10;
            else
                height += 12 + (hasName ? 22 : 40);
        }

        if (showPresetKey)
        {
            height += (hasMessage ? 10 : 14) + 14 + 4 + 30;
        }

        if (hasFolder)
        {
            height += (hasMessage ? 10 : 14) + 14 + 4 + 30;

            if (creatingFolder)
                height += 8 + 30;
        }

        if (hasName)
        {
            if (hasFolder)
                height += 12 + 14 + 4 + 30;
            else
                height += (hasMessage ? 10 : 18) + 30;
        }

        if (hasDescription)
            height += 12 + 14 + 4 + 76;

        if (hasTags)
            height += 12 + 14 + 4
                      + tagEditor.measureHeight(
                            juce::jmax(1, dialogPanelWidth() - 48));

        return height;
    }

    int dialogPanelWidth() const
    {
        return juce::jlimit(320,
                            (hasFolder || hasDescription || hasTags) ? 520 : 460,
                            getWidth() - 60);
    }

    juce::Rectangle<int> panelBounds() const
    {
        const int panelHeight = 24 + contentHeight() + 24 + 30 + 24;

        return getLocalBounds().withSizeKeepingCentre(dialogPanelWidth(),
                                                     panelHeight);
    }

    juce::Label title;
    juce::Label message;
    juce::Label folderLabel;
    juce::Label nameLabel;
    juce::Label presetLabel;
    juce::Label descriptionLabel;
    juce::Label tagsLabel;
    juce::Label presetKeyLabel;
    PresetFolderBox folderBox;
    juce::TextEditor newFolderEditor;
    juce::TextEditor nameEditor;
    juce::TextEditor descriptionEditor;
    PresetTagEditor tagEditor;
    FlashTextButton acceptButton;
    FlashTextButton cancelButton;
    FlashTextButton newFolderButton;
    FlashTextButton createFolderButton;
    FlashTextButton cancelNewFolderButton;
    std::vector<PresetFolderOption> folderOptionsList;
    juce::String selectedFolderKey;
    bool hasName = true;
    bool hasMessage = true;
    bool hasFolder = false;
    bool hasDescription = false;
    bool hasTags = false;
    bool showPresetKey = false;
    bool creatingFolder = false;
};

} // namespace polyui
