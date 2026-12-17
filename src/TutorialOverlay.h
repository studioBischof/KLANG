#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

class TutorialMarkdownContent;
class TutorialImage;

// Floating, draggable, resizable tutorial window. It has no full-screen
// backdrop: only its own bounds intercept mouse input, so the controls under
// the rest of the editor stay usable. By default it docks to the right edge
// as a full-height column.
class TutorialOverlay : public juce::Component
{
public:
    TutorialOverlay();
    ~TutorialOverlay() override;

    // Loads a tutorial by document id / file name (for example
    // "Compressor-Tutorial.md"). Embedded resources are preferred; external
    // files in Documents/KLANG/Tutorials and relative paths are fallbacks.
    bool loadTutorial(const juce::String& tutorialId);
    bool reloadCurrentTutorial();

    juce::String currentTutorialId() const { return tutorialId; }
    juce::String documentTitle() const;
    void applyTheme();

    // Docks the panel to the right edge of parentBounds, spanning its full
    // height. Parent coordinates are local to the overlay's parent (editor).
    void dockToRight(juce::Rectangle<int> parentBounds);
    void parentBoundsChanged(juce::Rectangle<int> parentBounds);
    bool isDockedRight() const { return dockedRight; }

    // Attaches the tutorial as a fixed section beside the plugin content
    // (the editor widens its window and places the overlay in that section).
    // While attached, dragging, edge/corner resizing and minimize are off.
    void setAttachedToEditor(bool attached);
    bool isAttachedToEditor() const { return attachedToEditor; }

    std::function<void()> onClose;
    std::function<void()> onDockToggle;
    std::function<void(std::shared_ptr<TutorialImage>, const juce::String&)>
        onImageClicked;

    void paint(juce::Graphics& g) override;
    void resized() override;

    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    enum class ResizeEdge
    {
        None,
        Top,
        Bottom,
        Left,
        Right,
        TopLeft,
        TopRight,
        BottomLeft,
        BottomRight
    };

    enum class DragMode
    {
        None,
        Move,
        ResizeTop,
        ResizeBottom,
        ResizeLeft,
        ResizeRight,
        ResizeTopLeft,
        ResizeTopRight,
        ResizeBottomLeft,
        ResizeBottomRight
    };

    static constexpr int headerHeight = 34;
    static constexpr int resizeGrip = 16;
    static constexpr int edgeZone = 6;
    static constexpr int dockMargin = 8;
    static constexpr int minimumWidth = 270;
    static constexpr int minimumHeight = 170;

    juce::Rectangle<int> bottomRightGripBounds() const;
    ResizeEdge hitTestResize(const juce::Point<int>& position) const;
    void updateContentWidth();
    void updateCursorFor(const juce::Point<int>& position);
    void toggleMinimized();
    void setMinimized(bool shouldBeMinimized);
    void updateDockButton();
    juce::Rectangle<int> parentBounds() const;

    std::unique_ptr<TutorialMarkdownContent> content;
    juce::Viewport viewport;
    juce::Label titleLabel;
    juce::TextButton dockButton;
    juce::TextButton closeButton;

    std::unique_ptr<juce::LookAndFeel> scrollLookAndFeel;
    juce::String tutorialId;
    bool dockedRight = true;
    bool attachedToEditor = false;
    bool minimized = false;
    int restoreHeight = 0;
    int dockedColumnWidth = 380;

    DragMode dragMode = DragMode::None;
    juce::Rectangle<int> dragStartBounds;
    juce::Point<int> dragStartScreen;
};

// Full-editor lightbox for tutorial images. Clicking the image in the tutorial
// opens it enlarged; clicking anywhere or pressing Esc closes it again.
class TutorialImageViewer : public juce::Component
{
public:
    TutorialImageViewer();
    ~TutorialImageViewer() override;

    void showImage(std::shared_ptr<TutorialImage> image,
                   const juce::String& description);
    void applyTheme();

    std::function<void()> onClose;

    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void close();

    std::shared_ptr<TutorialImage> image;
    juce::String description;
};
