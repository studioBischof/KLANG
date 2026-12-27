#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <vector>

#include "../UiTheme.h"
#include "../PluginLookAndFeel.h"
#include "../DesignTokens.h"
#include "../UiFont.h"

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
                              &descriptionLabel })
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
                   const juce::String& presetKeyText = {})
    {
        title.setText(titleText, juce::dontSendNotification);
        message.setText(messageText, juce::dontSendNotification);
        acceptButton.setButtonText(acceptText);
        cancelButton.setButtonText("Cancel");

        hasName = initialName.isNotEmpty();
        hasMessage = messageText.isNotEmpty();
        hasFolder = folderOptions != nullptr && ! folderOptions->empty();
        hasDescription = showDescription;
        showPresetKey = ! hasFolder && ! hasName && presetKeyText.isNotEmpty();
        creatingFolder = false;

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
        else
        {
            acceptButton.grabKeyboardFocus();
        }
    }

    std::function<void(const juce::String& name,
                       const juce::String& folderKey,
                       const juce::String& description)> onAccept;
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
        bool creatingFolder = false;
        int focusTarget = 0; // 0 none, 1 name, 2 description, 3 new folder, 4 folder
        int nameCaret = 0;
        int descriptionCaret = 0;
        int newFolderCaret = 0;
    };

    State getState() const
    {
        State state;
        state.nameText = nameEditor.getText();
        state.descriptionText = descriptionEditor.getText();
        state.folderKey = selectedFolderKey;
        state.messageText = message.getText();
        state.newFolderText = newFolderEditor.getText();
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

        return state;
    }

    void restoreState(const State& state)
    {
        if (hasName)
            nameEditor.setText(state.nameText, false);

        if (hasDescription)
            descriptionEditor.setText(state.descriptionText, false);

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

        auto buttonRow = panel.removeFromBottom(30);
        constexpr int gap = 12;
        const int buttonHeight =
            klangtheme::filmBase ? klangtheme::film::layout::buttonHeight : 30;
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

        if (onAccept != nullptr)
            onAccept(value, hasFolder ? selectedFolderKey : juce::String(),
                     hasDescription ? descriptionEditor.getText().trim()
                                    : juce::String());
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

        return height;
    }

    juce::Rectangle<int> panelBounds() const
    {
        const int panelHeight = 24 + contentHeight() + 24 + 30 + 24;

        return getLocalBounds().withSizeKeepingCentre(
            juce::jlimit(320, (hasFolder || hasDescription) ? 520 : 460,
                         getWidth() - 60),
            panelHeight);
    }

    juce::Label title;
    juce::Label message;
    juce::Label folderLabel;
    juce::Label nameLabel;
    juce::Label presetLabel;
    juce::Label descriptionLabel;
    juce::Label presetKeyLabel;
    PresetFolderBox folderBox;
    juce::TextEditor newFolderEditor;
    juce::TextEditor nameEditor;
    juce::TextEditor descriptionEditor;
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
    bool showPresetKey = false;
    bool creatingFolder = false;
};

} // namespace polyui
