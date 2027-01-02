#include "PluginProcessor.h"
#include "AudioSafetyLimits.h"
#include "PluginEditor.h"
#include "IrCatalog.h"
#include "KlangMcp.h"
#include "GithubUpdateCheck.h"
#include "TutorialOverlay.h"
#include "UnitTests.h"
#include "ScopeComponent.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_graphics/juce_graphics.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <iomanip>
#include <iostream>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace
{
// CLI argument parsing for the render harness: explicit, checked conversion
// instead of atoi/atof (malformed arguments fall back to the default).
int parseIntArg(const char* text, int fallback = 0)
{
    if (text == nullptr)
        return fallback;

    char* end = nullptr;
    errno = 0;
    const long value = std::strtol(text, &end, 10);

    if (end == text || errno == ERANGE)
        return fallback;

    return (int) value;
}

double parseDoubleArg(const char* text, double fallback = 0.0)
{
    if (text == nullptr)
        return fallback;

    char* end = nullptr;
    errno = 0;
    const double value = std::strtod(text, &end);

    if (end == text || errno == ERANGE)
        return fallback;

    return value;
}

// Shared WAV writer setup for the offline render modes.
std::unique_ptr<juce::AudioFormatWriter> createWavWriter(
    juce::WavAudioFormat& format,
    std::unique_ptr<juce::OutputStream>& stream,
    double sampleRate)
{
    const auto options = juce::AudioFormatWriterOptions {}
                             .withSampleRate(sampleRate)
                             .withNumChannels(2)
                             .withBitsPerSample(24);

    return format.createWriterFor(stream, options);
}

juce::Rectangle<int> layoutFrameOf(const juce::var& value)
{
    if (auto* obj = value.getDynamicObject())
        if (auto* frame = obj->getProperty("frame").getDynamicObject())
            return { (int) frame->getProperty("x"),
                     (int) frame->getProperty("y"),
                     (int) frame->getProperty("w"),
                     (int) frame->getProperty("h") };

    return {};
}

int verifyLayoutJson(const juce::var& dump, const juce::var& spec){
    int errors = 0;
    auto fail = [&errors](const juce::String& text)
    {
        std::cout << "  - " << text << "\n";
        ++errors;
    };

    auto* d = dump.getDynamicObject();
    auto* s = spec.getDynamicObject();

    if (d == nullptr || s == nullptr)
    {
        fail("ungueltiges JSON");
        return 1;
    }

    auto* dumpEditor = d->getProperty("editor").getArray();
    auto* specEditor = s->getProperty("editor").getArray();

    if (dumpEditor == nullptr || dumpEditor->size() < 2)
    {
        fail("Dump ohne editor");
        return 1;
    }

    if (specEditor != nullptr && specEditor->size() >= 2)
        if ((int) (*dumpEditor)[0] != (int) (*specEditor)[0]
            || (int) (*dumpEditor)[1] != (int) (*specEditor)[1])
            fail("editor: ist " + juce::String((int) (*dumpEditor)[0]) + "x"
                 + juce::String((int) (*dumpEditor)[1]) + ", soll "
                 + juce::String((int) (*specEditor)[0]) + "x"
                 + juce::String((int) (*specEditor)[1]));

    auto* sections = d->getProperty("sections").getArray();

    if (sections == nullptr || sections->isEmpty())
    {
        fail("Dump ohne Sektionen");
        return 1;
    }

    auto first = layoutFrameOf((*sections)[0]);
    int top = first.getY();
    int bottom = first.getBottom();
    int left = first.getX();
    int right = first.getRight();

    for (const auto& value : *sections)
    {
        const auto frame = layoutFrameOf(value);
        top = juce::jmin(top, frame.getY());
        bottom = juce::jmax(bottom, frame.getBottom());
        left = juce::jmin(left, frame.getX());
        right = juce::jmax(right, frame.getRight());
    }

    auto checkInt = [&fail](const juce::String& name, int actual, int expected)
    {
        if (actual != expected)
            fail(name + ": ist " + juce::String(actual) + ", soll "
                 + juce::String(expected));
    };

    if (s->hasProperty("contentTop"))
        checkInt("contentTop", top, (int) s->getProperty("contentTop"));

    if (s->hasProperty("columnBottom"))
        checkInt("columnBottom", bottom, (int) s->getProperty("columnBottom"));

    if (s->hasProperty("outerMargin"))
    {
        const auto margin = s->getProperty("outerMargin");

        if (auto* obj = margin.getDynamicObject())
        {
            checkInt("outerMargin.left", left, (int) obj->getProperty("left"));
            checkInt("outerMargin.right", (int) (*dumpEditor)[0] - right,
                     (int) obj->getProperty("right"));
        }
        else
        {
            checkInt("outerMargin.left", left, (int) margin);
            checkInt("outerMargin.right", (int) (*dumpEditor)[0] - right,
                     (int) margin);
        }
    }

    auto* actualColumns = d->getProperty("columns").getArray();
    auto* expectedColumns = s->getProperty("columns").getArray();

    if (actualColumns == nullptr)
    {
        fail("Dump ohne Spalten");
        return errors;
    }

    if (expectedColumns != nullptr)
    {
        if (actualColumns->size() != expectedColumns->size())
            fail("Spalten: ist " + juce::String(actualColumns->size())
                 + ", soll " + juce::String(expectedColumns->size()));

        const int count = juce::jmin(actualColumns->size(), expectedColumns->size());

        for (int i = 0; i < count; ++i)
        {
            auto* actual = (*actualColumns)[i].getDynamicObject();
            auto* expected = (*expectedColumns)[i].getDynamicObject();

            if (actual == nullptr || expected == nullptr)
                continue;

            const auto prefix = "Spalte " + juce::String(i + 1);

            if (expected->hasProperty("x"))
                checkInt(prefix + ".x", (int) actual->getProperty("x"),
                         (int) expected->getProperty("x"));

            if (expected->hasProperty("width"))
                checkInt(prefix + ".width", (int) actual->getProperty("width"),
                         (int) expected->getProperty("width"));

            if (expected->hasProperty("bottom"))
                checkInt(prefix + ".bottom", (int) actual->getProperty("bottom"),
                         (int) expected->getProperty("bottom"));

            auto* actualHeights = actual->getProperty("heights").getArray();
            auto* expectedHeights = expected->getProperty("heights").getArray();

            if (actualHeights != nullptr && expectedHeights != nullptr)
            {
                if (actualHeights->size() != expectedHeights->size())
                {
                    fail(prefix + ".heights: ist "
                         + juce::String(actualHeights->size()) + ", soll "
                         + juce::String(expectedHeights->size()));
                }
                else
                {
                    for (int j = 0; j < actualHeights->size(); ++j)
                        checkInt(prefix + ".height" + juce::String(j + 1),
                                 (int) (*actualHeights)[j],
                                 (int) (*expectedHeights)[j]);
                }
            }

            if (s->hasProperty("sectionGap"))
            {
                auto* actualGaps = actual->getProperty("gaps").getArray();

                if (actualGaps != nullptr)
                    for (int j = 0; j < actualGaps->size(); ++j)
                        checkInt(prefix + ".gap" + juce::String(j + 1),
                                 (int) (*actualGaps)[j],
                                 (int) s->getProperty("sectionGap"));
            }
        }
    }

    if (errors == 0)
        std::cout << "Layout OK: " << actualColumns->size() << " Spalten, "
                  << sections->size() << " Sektionen, contentTop " << top
                  << ", Unterkante " << bottom << ".\n";

    return errors;
}
int auditInteraction(const juce::var& dump)
{
    int errors = 0;

    auto fail = [&errors](const juce::String& text)
    {
        std::cout << "  - " << text << "\n";
        ++errors;
    };

    auto* root = dump.getDynamicObject();
    auto* items = root != nullptr ? root->getProperty("components").getArray()
                                  : nullptr;

    if (items == nullptr)
    {
        fail("Dump ohne components");
        return 1;
    }

    int declaredCount = 0;
    int standardCount = 0;
    int handCount = 0;
    std::vector<juce::String> declaredTypes;

    for (const auto& value : *items)
    {
        auto* obj = value.getDynamicObject();

        if (obj == nullptr)
            continue;

        const bool visible = (bool) obj->getProperty("visible");
        const bool standard = (bool) obj->getProperty("standard");
        const bool declared = (bool) obj->getProperty("declared");
        const auto type = obj->getProperty("type").toString();
        const auto kind = obj->getProperty("kind").toString();
        const auto cursor = obj->getProperty("cursor").toString();
        const auto hover = obj->getProperty("hover").toString();

        if (declared)
        {
            ++declaredCount;
            declaredTypes.push_back(type);
        }

        if (standard)
            ++standardCount;

        if (cursor == "hand")
            ++handCount;

        if (! visible)
            continue;

        if (declared)
        {
            if (cursor != "arrow" && cursor != "hand")
                fail(type + ": ungueltiger Cursor '" + cursor + "'");

            if (hover != "none" && hover != "drag" && hover != "underline"
                && hover != "list")
                fail(type + ": ungueltiger Hover '" + hover + "'");

            if (hover == "drag" && cursor != "arrow")
                fail(type + ": Drag-Control ohne Standard-Pfeil ('" + cursor
                     + "')");
        }

        // Standard controls are mapped centrally by the look-and-feel
        // (getMouseCursorFor -> resolveCursor), declared or not.
        if (kind == "button" || kind == "combo")
        {
            if (cursor != "hand")
                fail(type + ": Button/Dropdown ohne Hand-Cursor ('" + cursor
                     + "')");
        }
        else if (kind == "slider")
        {
            if (cursor != "arrow")
                fail(type + ": Slider ohne Standard-Pfeil ('" + cursor + "')");
        }

        if (cursor == "hand" && hover == "drag")
            fail(type + ": Hand + Drag widersprechen sich");

        const char* a11yTypes[] = {
            "MacroSixKnob", "MacroSixChoice", "MacroSixToggle",
            "FilterSubtypeChoice", "SectionTitleSwitch", "SectionPageSwitch",
            "ModSlotSwitch", "DashedAddButton", "EnvelopeShapeButton",
            "MacroSixLinkLabel", "EnvelopeGraph", "FilterResponseGraph",
            "FxChainArrow", "InputCurveGraph"
        };
        bool customA11y = false;

        for (const auto* needle : a11yTypes)
            if (type.contains(needle))
                customA11y = true;

        if (customA11y)
        {
            if (obj->getProperty("a11yTitle").toString().isEmpty())
                fail(type + ": fehlender Accessibility-Titel");

            if (obj->getProperty("a11yDescription").toString().isEmpty())
                fail(type + ": fehlende Accessibility-Beschreibung");

            if (! (bool) obj->getProperty("a11yPress")
                && ! type.contains("MacroSixKnob"))
                fail(type + ": keine Accessibility-Press-Aktion");

            if ((type.contains("MacroSixKnob")
                 || type.contains("MacroSixChoice")
                 || type.contains("MacroSixToggle")
                 || type.contains("SectionTitleSwitch")
                 || type.contains("SectionPageSwitch")
                 || type.contains("EnvelopeShapeButton"))
                && ! (bool) obj->getProperty("a11yHasValue"))
                fail(type + ": kein Accessibility-Wert");
        }
    }

    const char* required[] = {
        "MacroSixKnob", "MacroSixToggle", "EnvelopeGraph", "LfoCurveSlider",
        "MacroSixPushButton", "MacroSixLinkLabel",
        "ModSlotSwitch", "DashedAddButton", "SectionPageSwitch",
        "SectionTitleSwitch", "SeqStepLight", "SeqFaderStrip",
        "ScopePathSwitch", "ScopeComponent"
    };

    for (const auto* needle : required)
    {
        bool found = false;

        for (const auto& type : declaredTypes)
            if (type.contains(needle))
                found = true;

        if (! found)
            fail(juce::String("nicht deklariert/gefunden: ") + needle);
    }

    std::cout << "Interaktion: " << declaredCount << " deklariert, "
              << standardCount << " Standard, " << handCount << " Hand.\n";

    if (errors == 0)
        std::cout << "Interaktions-Audit OK.\n";

    return errors;
}
int auditFocus(MacroSixEditor& editor, MacroSixAudioProcessor& processor)
{
    int errors = 0;
    auto fail = [&errors](const juce::String& text)
    {
        std::cout << "  - Fokus: " << text << "\n";
        ++errors;
    };

    auto isDescendant = [](const juce::Component* child,
                           const juce::Component* root)
    {
        for (const auto* c = child; c != nullptr; c = c->getParentComponent())
            if (c == root)
                return true;

        return false;
    };

    auto pressKey = [&editor](int keyCode)
    {
        return editor.keyPressed(juce::KeyPress(keyCode));
    };

    auto checkA11yLabel = [&fail](juce::Component* target,
                                  const juce::String& scope)
    {
        if (target == nullptr)
            return;

        auto handler = target->createAccessibilityHandler();

        if (handler == nullptr)
        {
            fail(scope + ": Control ohne Accessibility-Handler");
            return;
        }

        if (handler->getTitle().isEmpty()
            && handler->getDescription().isEmpty())
            fail(scope + ": Control ohne Accessibility-Label ("
                 + juce::String(typeid(*target).name()) + ")");
    };

    editor.clearTabFocusForTest();
    editor.clearTabFocusForTest();

    std::vector<juce::Component*> mainTargets;
    bool sawAdd = false;
    bool sawFxArrow = false;
    bool sawEnvGraph = false;
    bool sawFilterGraph = false;
    bool sawTitleSwitch = false;
    bool sawModSwitch = false;
    auto* mainRoot = editor.getTabFocusRootForTest();

    for (int i = 0; i < 500; ++i)
    {
        if (! pressKey(juce::KeyPress::tabKey))
        {
            fail("Tab im Hauptbereich nicht behandelt");
            break;
        }

        auto* target = editor.getTabFocusTargetForTest();

        if (target == nullptr)
        {
            fail("Tab ohne Fokusziel");
            break;
        }

        if (! isDescendant(target, mainRoot))
            fail("Fokusziel ausserhalb des Hauptbereichs");

        if (! editor.isTabFocusVisibleForTest())
            fail("Fokusring nicht sichtbar");

        checkA11yLabel(target, "Hauptbereich");

        if (! mainTargets.empty() && target == mainTargets.front())
            break;

        mainTargets.push_back(target);
        sawAdd = sawAdd || dynamic_cast<polyui::DashedAddButton*>(target) != nullptr;
        sawFxArrow = sawFxArrow || dynamic_cast<FxChainArrow*>(target) != nullptr;
        sawEnvGraph = sawEnvGraph || dynamic_cast<EnvelopeGraph*>(target) != nullptr;
        sawFilterGraph =
            sawFilterGraph || dynamic_cast<FilterResponseGraph*>(target) != nullptr;
        sawTitleSwitch =
            sawTitleSwitch || dynamic_cast<polyui::SectionTitleSwitch*>(target) != nullptr;
        sawModSwitch =
            sawModSwitch || dynamic_cast<polyui::ModSlotSwitch*>(target) != nullptr;
    }

    if (mainTargets.size() < 15)
        fail("zu wenige Tab-Ziele im Hauptbereich ("
             + juce::String((int) mainTargets.size()) + ")");
    if (! sawAdd)
        fail("DashedAddButton fehlt in der Tab-Reihenfolge");
    if (! sawFxArrow)
        fail("FxChainArrow fehlt in der Tab-Reihenfolge");
    if (! sawEnvGraph)
        fail("EnvelopeGraph fehlt in der Tab-Reihenfolge");
    if (! sawFilterGraph)
        fail("FilterResponseGraph fehlt in der Tab-Reihenfolge");
    if (! sawTitleSwitch)
        fail("SectionTitleSwitch fehlt in der Tab-Reihenfolge");
    if (! sawModSwitch)
        fail("ModSlotSwitch fehlt in der Tab-Reihenfolge");

    // Focused Add-row activates with Enter and expands the mod matrix.
    editor.clearTabFocusForTest();
    bool addFocused = false;

    for (int i = 0; i < 500; ++i)
    {
        pressKey(juce::KeyPress::tabKey);
        auto* target = editor.getTabFocusTargetForTest();

        if (dynamic_cast<polyui::DashedAddButton*>(target) != nullptr)
        {
            addFocused = true;
            break;
        }

        if (i > 0 && ! mainTargets.empty()
            && target == mainTargets.front())
            break;
    }

    if (! addFocused)
        fail("Add-Row nicht per Tab erreichbar");
    else
    {
        const int before = (int) processor.apvts.state.getProperty("modSlotCount", 1);

        if (! pressKey(juce::KeyPress::returnKey))
            fail("Enter aktiviert Add-Row nicht");

        const int after = (int) processor.apvts.state.getProperty("modSlotCount", 1);

        if (after <= before)
            fail("Enter auf Add-Row fuegt keinen Slot hinzu");

        processor.apvts.state.setProperty("modSlotCount", before, nullptr);
    }

    // Envelope graph: arrow keys select a curve stage, Enter cycles its shape.
    editor.clearTabFocusForTest();
    bool envFocused = false;

    for (int i = 0; i < 500; ++i)
    {
        pressKey(juce::KeyPress::tabKey);
        auto* target = editor.getTabFocusTargetForTest();

        if (dynamic_cast<EnvelopeGraph*>(target) != nullptr)
        {
            envFocused = true;
            break;
        }

        if (i > 0 && ! mainTargets.empty()
            && target == mainTargets.front())
            break;
    }

    if (! envFocused)
        fail("EnvelopeGraph nicht fokussierbar");
    else
    {
        if (! pressKey(juce::KeyPress::rightKey))
            fail("Pfeiltaste auf EnvelopeGraph nicht behandelt");

        if (! pressKey(juce::KeyPress::returnKey))
            fail("Enter auf EnvelopeGraph nicht behandelt");
    }

    // Escape clears the keyboard focus ring.
    if (! pressKey(juce::KeyPress::escapeKey))
        fail("Esc im Fokusring nicht behandelt");
    if (editor.isTabFocusVisibleForTest()
        || editor.getTabFocusTargetForTest() != nullptr)
        fail("Esc loescht den Fokusring nicht");

    // Settings overlay: Tab stays inside the overlay and cycles its controls.
    if (! editor.openSettingsOverlayForTest())
        fail("GUI-Options-Overlay oeffnet nicht");
    else
    {
        auto* root = editor.getTabFocusRootForTest();
        std::vector<juce::Component*> overlayTargets;

        for (int i = 0; i < 200; ++i)
        {
            pressKey(juce::KeyPress::tabKey);
            auto* target = editor.getTabFocusTargetForTest();

            if (target == nullptr)
            {
                fail("Settings-Overlay: kein Fokusziel");
                break;
            }

            if (! isDescendant(target, root))
                fail("Settings-Overlay: Fokus verlaesst das Overlay");

            checkA11yLabel(target, "Settings-Overlay");

            if (! overlayTargets.empty() && target == overlayTargets.front())
                break;

            overlayTargets.push_back(target);
        }

        if (overlayTargets.empty())
            fail("Settings-Overlay: keine Tab-Ziele");

        if (overlayTargets.size() > 0 && root == nullptr)
            fail("Settings-Overlay: kein Fokus-Root");
    }

    editor.closeOverlaysForTest();

    // Master FX overlay: same trap.
    if (! editor.openMasterFxOverlayForTest())
        fail("Master-FX-Overlay oeffnet nicht");
    else
    {
        auto* root = editor.getTabFocusRootForTest();
        std::vector<juce::Component*> overlayTargets;

        for (int i = 0; i < 250; ++i)
        {
            pressKey(juce::KeyPress::tabKey);
            auto* target = editor.getTabFocusTargetForTest();

            if (target == nullptr)
            {
                fail("Master-FX-Overlay: kein Fokusziel");
                break;
            }

            if (! isDescendant(target, root))
                fail("Master-FX-Overlay: Fokus verlaesst das Overlay");

            checkA11yLabel(target, "Master-FX-Overlay");

            if (! overlayTargets.empty() && target == overlayTargets.front())
                break;

            overlayTargets.push_back(target);
        }

        if (overlayTargets.empty())
            fail("Master-FX-Overlay: keine Tab-Ziele");

        if (overlayTargets.size() >= 10 && root != nullptr)
        {
            const auto titleOf = [](juce::Component* target)
            {
                auto handler = target->createAccessibilityHandler();
                return handler != nullptr ? handler->getTitle()
                                          : juce::String();
            };
            const auto indexOfTitle = [&](const juce::String& title)
            {
                for (size_t i = 0; i < overlayTargets.size(); ++i)
                    if (titleOf(overlayTargets[i]) == title)
                        return (int) i;

                return -1;
            };

            // First row left-to-right: Voice Sum, FX switch, ER, COMP,
            // TAPE, Master Volume (not Master Volume before the stages).
            const char* topTitles[] = { "VOICE SUM", "Master FX chain", "ER",
                                        "COMP", "TAPE", "MASTER VOLUME" };
            constexpr int topCount =
                (int) (sizeof(topTitles) / sizeof(topTitles[0]));

            for (int i = 0; i < topCount; ++i)
            {
                if ((int) overlayTargets.size() <= i
                    || titleOf(overlayTargets[(size_t) i]) != topTitles[i])
                    fail(juce::String("Master-FX-Kopfzeile falsch sortiert bei ")
                         + juce::String(i) + ": erwartet " + topTitles[i]
                         + ", gefunden "
                         + (i < (int) overlayTargets.size()
                                ? titleOf(overlayTargets[(size_t) i])
                                : juce::String("(Ende)")));
            }

            int lastX = -1;

            for (int i = 0; i < topCount && i < (int) overlayTargets.size(); ++i)
            {
                const auto r = root->getLocalArea(
                    overlayTargets[(size_t) i],
                    overlayTargets[(size_t) i]->getLocalBounds());

                if (r.getX() <= lastX)
                    fail("Master-FX-Kopfzeile nicht von links nach rechts");

                lastX = r.getX();
            }

            const int erIdx = indexOfTitle("Early reflections IR");
            const int preIdx = indexOfTitle("PRE DELAY");
            const int lowIdx = indexOfTitle("LOW CUT");
            const int mixIdx = indexOfTitle("MIX");
            const int thrIdx = indexOfTitle("THRESH");
            const int ratioIdx = indexOfTitle("RATIO");
            const int makeupIdx = indexOfTitle("MAKEUP");
            const int inputIdx = indexOfTitle("INPUT");
            const int closeIdx = indexOfTitle("Close");

            if (erIdx < 0 || preIdx < 0 || lowIdx < 0 || mixIdx < 0
                || thrIdx < 0 || ratioIdx < 0 || makeupIdx < 0
                || inputIdx < 0 || closeIdx < 0)
                fail("Master-FX-Overlay: Sektionstitel fehlen in der Tab-Reihenfolge");
            else if (! (erIdx < preIdx && preIdx < lowIdx && lowIdx < mixIdx
                        && mixIdx < thrIdx && thrIdx < ratioIdx
                        && ratioIdx < makeupIdx && makeupIdx < inputIdx
                        && inputIdx < closeIdx))
                fail("Master-FX-Overlay: Sektionsreihenfolge ER->COMP->TAPE nicht eingehalten");
        }
    }

    editor.closeOverlaysForTest();

    // MSEG editor overlay: own Tab focus ring inside the overlay, trapped;
    // Esc clears the ring, Enter activates the focused control (Close).
    {
        auto* lfoShape = processor.apvts.getParameter("lfoShape");
        const float savedShape =
            lfoShape != nullptr ? lfoShape->getValue() : -1.0f;

        if (! editor.openMsegEditorForTest(0))
            fail("MSEG-Overlay oeffnet nicht");
        else if (auto* mseg = editor.getMsegEditorOverlayForTest())
        {
            editor.clearTabFocusForTest();

            if (! pressKey(juce::KeyPress::tabKey))
                fail("MSEG: Tab im Editor nicht abgefangen");
            if (editor.getTabFocusTargetForTest() != nullptr)
                fail("MSEG: Hintergrund-Fokusring bewegt sich");

            const juce::KeyPress tab(juce::KeyPress::tabKey);
            const juce::KeyPress shiftTab(juce::KeyPress::tabKey,
                                          juce::ModifierKeys::shiftModifier, 0);

            if (! mseg->dispatchKeyForTest(tab))
                fail("MSEG: Tab nicht behandelt");
            if (mseg->getTabFocusIndexForTest() < 0)
                fail("MSEG: kein Tab-Fokusziel");

            const int first = mseg->getTabFocusIndexForTest();
            const int count = mseg->getTabbableCountForTest();
            int last = first;
            int visited = 1;

            for (int i = 0; i < count * 2; ++i)
            {
                mseg->dispatchKeyForTest(tab);
                const int index = mseg->getTabFocusIndexForTest();

                if (index == first)
                    break;

                last = index;
                ++visited;
            }

            if (visited < 8)
                fail("MSEG: zu wenige Tab-Ziele");
            if (mseg->getTabFocusIndexForTest() != first)
                fail("MSEG: Tab-Reihenfolge kehrt nicht zum Start zurueck");

            if (! mseg->dispatchKeyForTest(shiftTab))
                fail("MSEG: Shift+Tab nicht behandelt");
            if (mseg->getTabFocusIndexForTest() != last)
                fail("MSEG: Shift+Tab springt nicht rueckwaerts");

            if (! mseg->dispatchKeyForTest(
                    juce::KeyPress(juce::KeyPress::escapeKey)))
                fail("MSEG: Esc im Fokusring nicht behandelt");
            if (mseg->getTabFocusIndexForTest() >= 0)
                fail("MSEG: Esc loescht Fokusring nicht");
            if (! mseg->isEditorOpen())
                fail("MSEG: Esc schliesst Overlay schon beim Fokusring");

            // Shift+Tab from no focus lands on the last target (Close);
            // Enter activates it and closes the overlay.
            mseg->dispatchKeyForTest(shiftTab);
            if (mseg->getTabFocusIndexForTest() != count - 1)
                fail("MSEG: Shift+Tab startet nicht beim letzten Ziel");
            if (! mseg->dispatchKeyForTest(
                    juce::KeyPress(juce::KeyPress::returnKey)))
                fail("MSEG: Enter auf CLOSE nicht behandelt");
            if (mseg->isEditorOpen())
                fail("MSEG: Enter auf CLOSE schliesst Overlay nicht");
        }

        if (lfoShape != nullptr && savedShape >= 0.0f)
            lfoShape->setValueNotifyingHost(savedShape);

        editor.closeOverlaysForTest();
    }

    // Open dropdown/model lists keep Tab trapped in their own keyboard handler.
    editor.showModelListForSnapshot();
    editor.clearTabFocusForTest();

    if (! pressKey(juce::KeyPress::tabKey))
        fail("Tab im offenen Modell-Popup nicht abgefangen");

    if (editor.getTabFocusTargetForTest() != nullptr)
        fail("Fokusring wandert hinter offenes Modell-Popup");

    editor.closeOverlaysForTest();

    std::cout << "Fokus: " << mainTargets.size()
              << " Hauptziele, Overlays getestet, Esc/Aktivierung OK.\n";

    return errors;
}

} // namespace

#if defined(_WIN32)
    // Executed thread cycles (user + kernel), high resolution and excluding
    // time the thread was preempted by other processes.
    static double threadCpuCycles()
    {
        ULONG64 cycles = 0;

        if (! QueryThreadCycleTime(GetCurrentThread(), &cycles))
            return 0.0;

        return (double) cycles;
    }
#else
    static double threadCpuCycles() { return 0.0; }
#endif

int runKlangRender(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    // Isolated unit tests for pure logic (catalog, formatting, helpers).
    //   KLANGRender --unit-tests
    if (argc > 1 && juce::String(argv[1]) == "--unit-tests")
        return runKlangUnitTests();

    if (argc > 1 && juce::String(argv[1]) == "--update-fetch-probe")
    {
        const auto k = klangupdate::fetchLatestReleaseTag("studioBischof/KLANG");
        const auto s = klangupdate::fetchLatestReleaseTag("studioBischof/SCHLAG");
        std::cout << "KLANG latest tag: " << k.toStdString() << "\n";
        std::cout << "SCHLAG latest tag: " << s.toStdString() << "\n";
        return (k == "v1.7.6" && s == "v1.1.3") ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--preset-budget-probe")
    {
        const bool wasActive = klangfont::filmFontActive();
        klangfont::filmFontActive() = true;
        const auto font = klangfont::filmLabelFont(
            klangtheme::film::typography::presetScale, true, 0.02f);
        const juce::StringArray samples {
            "2 MASTERFX LAB ST...",
            "2 MASTERFX LAB STE...",
            "2 MASTERFX LAB STER...",
            "2 MASTERFX LAB STERE...",
            "2 MASTERFX LAB STEREO",
            "2 MASTERFX LAB STEREO ...",
            "2 MASTERFX LAB STEREO CO"
        };
        for (const auto& s : samples)
            std::cout << s.length() << " [" << s << "] "
                      << juce::GlyphArrangement::getStringWidth(font, s)
                      << "\n";
        klangfont::filmFontActive() = wasActive;
        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--film-mod-probe")
    {
        const bool wasActive = klangfont::filmFontActive();
        klangfont::filmFontActive() = true;
        auto processor = std::make_unique<MacroSixAudioProcessor>();
        const auto font = klangfont::filmLabelFont(
            klangtheme::film::typography::minTextScale, false,
            klangtheme::film::typography::trackingValue);
        // Film layoutModMatrixSection (228 px content column, 14 px text,
        // tracking 0.02): source and destination budgets are equal:
        //   source text box = 88 - (12 + 16) - 12 = 48 px (combo overlaps
        //     the destination's left arrow room by the 6 px shared corridor)
        //   destination text box = 72 - 12 - 12 = 48 px
        // Names over budget are ellipsised in the slot (small squeezed
        // three-dot suffix); the tooltip card carries the full name
        // (BrowserEntry::fullName).
        auto dump = [&](const char* paramId, float budget)
        {
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
                processor->apvts.getParameter(paramId));
            std::cout << "== " << paramId << " budget=" << budget << " px ==\n";
            if (choice == nullptr)
                return;

            struct Row { juce::String leaf; float width; };
            std::vector<Row> rows;
            for (const auto& full : choice->getAllValueStrings())
            {
                const auto leaf =
                    full.contains("/")
                        ? full.fromFirstOccurrenceOf("/", false, false)
                        : full;
                auto display = modSlotDisplayName(full);
                display = display.toUpperCase();
                const float w = (float) juce::GlyphArrangement::getStringWidth(
                    font, display);
                rows.push_back({ display, w });
            }
            std::sort(rows.begin(), rows.end(),
                      [](const Row& a, const Row& b)
                      { return a.width > b.width; });
            for (const auto& r : rows)
                std::cout << (r.width > budget ? "OVER " : "fit  ")
                          << juce::String(r.width, 1) << " px  ["
                          << r.leaf << "]\n";
        };
        dump("mod1Source", 48.0f);
        dump("mod1Dest", 48.0f);
        klangfont::filmFontActive() = wasActive;
        return 0;
    }

    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;

    // Development helper: render the Film theme with every dropdown/title
    // switch forced into its hover state, to inspect the arrow geometry
    // headlessly. Usage: KLANGRender --snapshot-film-hover out.png
    if (argc > 1 && juce::String(argv[1]) == "--snapshot-film-hover")
    {
        const juce::String outName =
            argc > 2 ? argv[2] : "film_hover.png";
        auto processor = std::make_unique<MacroSixAudioProcessor>();
        processor->apvts.state.setProperty("theme", (int) polytheme::themeFilm,
                                           nullptr);
        auto editor = std::make_unique<MacroSixEditor>(*processor);
        editor->setThemeForSnapshot((int) polytheme::themeFilm);
        editor->setSize(1388, 748);
        editor->setVisible(true);

        const int forceSegment =
            argc > 3 ? juce::String(argv[3]).getIntValue() : -1;
        const float forcePulse =
            argc > 4 ? juce::String(argv[4]).getFloatValue() : -1.0f;

        std::function<void(juce::Component&)> forceHover =
            [&forceHover, forceSegment, forcePulse](juce::Component& component)
        {
            if (dynamic_cast<juce::ComboBox*>(&component) != nullptr
                || dynamic_cast<SectionTitleSwitch*>(&component) != nullptr
                || dynamic_cast<FilterResponseGraph*>(&component) != nullptr
                || dynamic_cast<EnvelopeGraph*>(&component) != nullptr)
                component.getProperties().set("filmForceHover", true);

            if (forceSegment >= 0
                && dynamic_cast<EnvelopeGraph*>(&component) != nullptr)
            {
                component.getProperties().set("filmForceHoverSegment",
                                              forceSegment);
                if (forcePulse >= 0.0f)
                    component.getProperties().set("filmForcePulse",
                                                  forcePulse);
            }

            for (auto* child : component.getChildren())
                if (child != nullptr)
                    forceHover(*child);
        };
        forceHover(*editor);

        const auto image =
            editor->createComponentSnapshot(editor->getLocalBounds());
        const auto outFile =
            juce::File::getCurrentWorkingDirectory().getChildFile(outName);
        outFile.deleteFile();
        juce::FileOutputStream stream(outFile);

        if (stream.openedOk())
        {
            juce::PNGImageFormat().writeImageToStream(image, stream);
            std::cout << "Wrote " << outFile.getFullPathName() << "\n";
        }

        return 0;
    }

    // Development helper: render the scope version intro at a fixed time.
    // Usage: KLANGRender --scope-intro-snapshot out.png [elapsedMs] [theme]
    if (argc > 1 && juce::String(argv[1]) == "--scope-intro-snapshot")
    {
        const juce::String outName =
            argc > 2 ? argv[2] : "scope_intro.png";
        const double elapsedMs =
            argc > 3 ? parseDoubleArg(argv[3], 600.0) : 600.0;
        const int theme =
            argc > 4 ? parseIntArg(argv[4], (int) polytheme::themeFilm)
                     : (int) polytheme::themeFilm;
        auto processor = std::make_unique<MacroSixAudioProcessor>();
        processor->apvts.state.setProperty("theme", theme, nullptr);
        auto editor = std::make_unique<MacroSixEditor>(*processor);
        editor->setThemeForSnapshot(theme);
        editor->setSize(1388, 748);
        editor->setVisible(true);

        using ScopeT = polyui::ScopeComponentT<MacroSixAudioProcessor>;
        std::function<ScopeT*(juce::Component&)> findScope =
            [&findScope](juce::Component& component) -> ScopeT*
        {
            if (auto* scopeComp = dynamic_cast<ScopeT*>(&component))
                return scopeComp;

            for (auto* child : component.getChildren())
                if (auto* found = findScope(*child))
                    return found;

            return nullptr;
        };

        if (auto* scopeComp = findScope(*editor))
            scopeComp->setIntroElapsedForSnapshot(elapsedMs);

        const auto image =
            editor->createComponentSnapshot(editor->getLocalBounds());
        const auto outFile =
            juce::File::isAbsolutePath(outName)
                ? juce::File(outName)
                : juce::File::getCurrentWorkingDirectory().getChildFile(outName);
        outFile.deleteFile();
        juce::FileOutputStream stream(outFile);

        if (stream.openedOk())
        {
            juce::PNGImageFormat().writeImageToStream(image, stream);
            std::cout << "scope intro snapshot -> " << outFile.getFullPathName()
                      << "\n";
        }

        return 0;
    }

    // Development helper: render the INPUT CURVES page of the Mod Matrix
    // section with one source/shape/amount and a live signal marker.
    // Usage: KLANGRender --snapshot-input-curves out.png [source] [shape] [amount] [raw]
    if (argc > 1 && juce::String(argv[1]) == "--snapshot-input-curves")
    {
        const juce::String outName =
            argc > 2 ? argv[2] : "input_curves.png";
        const int source = juce::jlimit(
            0, inputcurve::sourceCount - 1,
            argc > 3 ? parseIntArg(argv[3]) : 0);
        const int shape = juce::jlimit(
            0, inputcurve::kShapeCount - 1,
            argc > 4 ? parseIntArg(argv[4]) : 1);
        const float amount =
            argc > 5 ? (float) parseDoubleArg(argv[5]) : 0.6f;
        const float raw =
            argc > 6 ? (float) parseDoubleArg(argv[6])
                     : (source == inputcurve::kPitchBend ? 0.0f : 0.62f);
        const float stretch =
            argc > 8 ? (float) parseDoubleArg(argv[8]) : 0.0f;

        auto processor = std::make_unique<MacroSixAudioProcessor>();
        processor->apvts.state.setProperty("theme", (int) polytheme::themeFilm,
                                           nullptr);

        if (auto* shapeParam =
                processor->apvts.getParameter(inputcurve::kShapeParamIds[source]))
            shapeParam->setValueNotifyingHost(
                shapeParam->convertTo0to1((float) shape));
        if (auto* amountParam =
                processor->apvts.getParameter(inputcurve::kAmountParamIds[source]))
            amountParam->setValueNotifyingHost(
                amountParam->convertTo0to1(amount));
        if (auto* stretchParam =
                processor->apvts.getParameter(inputcurve::kStretchParamIds[source]))
            stretchParam->setValueNotifyingHost(
                stretchParam->convertTo0to1(stretch));

        auto editor = std::make_unique<MacroSixEditor>(*processor);
        editor->setThemeForSnapshot((int) polytheme::themeFilm);
        editor->setSize(1388, 748);
        editor->setVisible(true);
        processor->setInputCurveSignalForTests(source, raw);
        editor->showInputCurvesForSnapshot(source);

        if (argc > 7 && parseIntArg(argv[7]) != 0)
        {
            // Force the source dropdown hover state (flanking arrows).
            std::function<void(juce::Component&)> forceSourceHover =
                [&forceSourceHover](juce::Component& component)
            {
                if (auto* box = dynamic_cast<ModelComboBox*>(&component))
                    if (box->getTitle() == "Input curve source")
                        box->getProperties().set("filmForceHover", true);

                for (auto* child : component.getChildren())
                    if (child != nullptr)
                        forceSourceHover(*child);
            };
            forceSourceHover(*editor);
        }

        const auto image =
            editor->createComponentSnapshot(editor->getLocalBounds());
        const auto outFile =
            juce::File::getCurrentWorkingDirectory().getChildFile(outName);
        outFile.deleteFile();
        juce::FileOutputStream stream(outFile);

        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream(image, stream);

        std::cout << "input curves snapshot -> "
                  << outFile.getFullPathName() << "\n";
        return 0;
    }

    // Development helper: render one GUI theme to a PNG. Usage:
    //   KLANGRender --theme-snapshot out.png [themeIndex]
    //   KLANGRender --snapshot-film-model out.png   (film model list open)
    //   KLANGRender --snapshot-master-fx out.png    (Master FX overlay open)
    if (argc > 1 && (juce::String(argv[1]) == "--theme-snapshot"
                    || juce::String(argv[1]) == "--snapshot-film-model"
                    || juce::String(argv[1]) == "--snapshot-film-presets"
                    || juce::String(argv[1]) == "--snapshot-mseg-editor"
                    || juce::String(argv[1]) == "--snapshot-mseg-panel"
                    || juce::String(argv[1]) == "--snapshot-master-fx"))
    {
        const juce::String outName = argc > 2 ? argv[2] : "theme_snapshot.png";
        const bool filmModelSnapshot =
            juce::String(argv[1]) == "--snapshot-film-model";
        const bool filmPresetSnapshot =
            juce::String(argv[1]) == "--snapshot-film-presets";
        const bool msegEditorSnapshot =
            juce::String(argv[1]) == "--snapshot-mseg-editor";
        const bool msegPanelSnapshot =
            juce::String(argv[1]) == "--snapshot-mseg-panel";
        const bool masterFxSnapshot =
            juce::String(argv[1]) == "--snapshot-master-fx";
        // KLANG is Film-only: the optional legacy theme argument is ignored.
        juce::ignoreUnused(filmModelSnapshot, filmPresetSnapshot);
        const int theme = polytheme::themeFilm;
        const bool showSettings = argc > 6 ? parseIntArg(argv[6]) != 0 : false;

        // Both objects are large enough to overflow the stack.
        auto processor = std::make_unique<MacroSixAudioProcessor>();
        processor->apvts.state.setProperty("theme", theme, nullptr);

        // Optional style overrides. Without them the theme's factory defaults
        // apply, so snapshots show exactly what a fresh install starts with.
        const auto setStyle = [&](const char* name, int argIndex)
        {
            if (argc > argIndex)
                processor->apvts.state.setProperty(
                    juce::String(name) + juce::String(theme),
                    (double) parseDoubleArg(argv[argIndex]), nullptr);
        };
        setStyle("textBrightness", 4);
        setStyle("textTint", 5);
        setStyle("backdropBrightness", 7);
        setStyle("backdropTint", 8);
        setStyle("textSaturation", 9);
        setStyle("backdropSaturation", 10);
        processor->apvts.state.setProperty("settingsOpen", showSettings, nullptr);
        // Optional verification overrides: argv[13] = SEQ panel (0/1),
        // argv[14] = Value Labels mode (0 hidden / 1 drag).
        if (argc > 13)
            processor->apvts.state.setProperty(
                "seqPanel", parseIntArg(argv[13]), nullptr);
        if (argc > 14)
        {
            processor->apvts.state.setProperty(
                "numbersMode", parseIntArg(argv[14]), nullptr);
        }

        auto editor = std::make_unique<MacroSixEditor>(*processor);

        // loadGuiState() inside the editor may restore the saved numbers
        // mode; force the requested verification override afterwards.
        if (argc > 14)
            editor->setNumbersModeForSnapshot(parseIntArg(argv[14]));
        // The editor loads the global gui-state (which can contain another
        // saved theme); force the requested slot for this snapshot.
        editor->setThemeForSnapshot(theme);

        // Optional render size (argv 11/12) for the landing-page screenshot.
        // Film uses the 1388 x 748 prototype canvas by default.
        const int width = argc > 11 ? parseIntArg(argv[11]) : 1388;
        const int height = argc > 12 ? parseIntArg(argv[12]) : 748;
        editor->setSize(width, height);
        editor->setVisible(true);

        if (masterFxSnapshot)
        {
            editor->openMasterFxOverlayForTest();
            juce::Thread::sleep(40);
            juce::Timer::callPendingTimersSynchronously();
        }
        else if (msegEditorSnapshot)
            editor->openMsegEditorForTest(argc > 3 ? parseIntArg(argv[3]) : 0);
        else if (msegPanelSnapshot)
            editor->showMsegPanelForSnapshot(argc > 3 ? parseIntArg(argv[3]) : 0);


        if (filmModelSnapshot)
            editor->showModelListForSnapshot();
        else if (filmPresetSnapshot)
        {
            editor->showPresetListForSnapshot();

            // Optional forced hover rows for verifying the cascading column
            // placement: argv[3] = row in column 0, argv[4] = row in column 1.
            const int hover0 = argc > 3 ? parseIntArg(argv[3]) : -1;
            const int hover1 = argc > 4 ? parseIntArg(argv[4]) : -1;

            if (hover0 >= 0 || hover1 >= 0)
            {
                polyui::BrowserPopup* popup = nullptr;
                std::function<void(juce::Component&)> findPopup =
                    [&findPopup, &popup](juce::Component& c)
                {
                    if (popup != nullptr)
                        return;

                    if (auto* p = dynamic_cast<polyui::BrowserPopup*>(&c))
                    {
                        if (p->isVisible())
                        {
                            popup = p;
                            return;
                        }
                    }

                    for (auto* child : c.getChildren())
                        findPopup(*child);
                };
                findPopup(*editor);

                if (popup != nullptr)
                {
                    if (hover0 >= 0)
                        popup->setHoverRowForSnapshot(0, hover0);
                    if (hover1 >= 0)
                        popup->setHoverRowForSnapshot(1, hover1);
                }
            }
        }

        const auto image =
            editor->createComponentSnapshot(editor->getLocalBounds());
        const auto outFile =
            juce::File::getCurrentWorkingDirectory().getChildFile(outName);

        // FileOutputStream appends instead of truncating on this JUCE version.
        outFile.deleteFile();
        juce::FileOutputStream stream(outFile);

        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream(image, stream);

        std::cout << "theme=" << theme
                  << " activeTheme=" << polytheme::activeTheme
                  << " -> " << outFile.getFullPathName() << "\n";
        return 0;
    }

    // Development helper: render the Film UI without any Film post-process
    // (no grain/bloom) for offline bloom algorithm comparison.
    // Usage: KLANGRender --raw-theme-snapshot out.png
    if (argc > 1 && juce::String(argv[1]) == "--raw-theme-snapshot")
    {
        const juce::String outName = argc > 2 ? argv[2] : "raw_theme.png";
        auto processor = std::make_unique<MacroSixAudioProcessor>();
        auto editor = std::make_unique<MacroSixEditor>(*processor);
        editor->setThemeForSnapshot(polytheme::themeFilm);
        editor->setSize(1388, 748);
        editor->setVisible(true);
        editor->setFilmPostProcessForSnapshot(false);
        const auto image =
            editor->createComponentSnapshot(editor->getLocalBounds());
        const auto outFile =
            juce::File::isAbsolutePath(outName)
                ? juce::File(outName)
                : juce::File::getCurrentWorkingDirectory().getChildFile(outName);
        outFile.deleteFile();
        juce::FileOutputStream stream(outFile);
        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream(image, stream);
        std::cout << "raw snapshot -> " << outFile.getFullPathName() << "\n";
        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--multi-show-debug")
    {
        auto countAmber = [](const juce::Image& img)
        {
            int n = 0;

            for (int y = 0; y < img.getHeight(); ++y)
                for (int x = 0; x < img.getWidth(); ++x)
                {
                    const auto c = img.getPixelAt(x, y);
                    if (c.getRed() > 200 && c.getGreen() > 110
                        && c.getGreen() < 215 && c.getBlue() < 90)
                        ++n;
                }

            return n;
        };

        for (int testTarget : { 16 })
        {
            const bool editFlow = false;
            auto processor = std::make_unique<MacroSixAudioProcessor>();
            auto* sp = dynamic_cast<juce::AudioParameterChoice*>(
                processor->apvts.getParameter("mod1Source"));
            auto* dp = dynamic_cast<juce::AudioParameterChoice*>(
                processor->apvts.getParameter("mod1Dest"));
            int constIdx = -1;
            int multiIdx = -1;
            const auto srcs = sp->getAllValueStrings();
            const auto dsts = dp->getAllValueStrings();

            for (int i = 0; i < srcs.size(); ++i)
                if (srcs[i].containsIgnoreCase("MODW"))
                    constIdx = i;

            for (int i = 0; i < dsts.size(); ++i)
                if (dsts[i].equalsIgnoreCase("Multi"))
                    multiIdx = i;

            auto setP = [&](const char* id, float v)
            {
                if (auto* p = processor->apvts.getParameter(id))
                    p->setValueNotifyingHost(p->convertTo0to1(v));
            };
            setP("mod1Enabled", 1.0f);
            setP("mod1Source", (float) constIdx);
            setP("mod1Dest", (float) multiIdx);

            static const char* const directIds[]
                = { "irMix", "ampVolume", "gain", "compThrMid", "tapeInGain",
                    "irPreDelay" };

            static const char* const triggerIds[]
                = { "autoGainComp", "tapeSpeed", "kill", "lfoSync" };

            if (testTarget <= -10)
                processor->addOrUpdateMultiTrigger(
                    0, triggerIds[-testTarget - 10], 50.0f);
            else if (testTarget < 0)
                processor->addOrUpdateMultiParam(
                    0, directIds[-testTarget - 1], 60.0f);
            else
                processor->addOrUpdateMultiTarget(0, testTarget, 60.0f);

            auto editor = std::make_unique<MacroSixEditor>(*processor);
            editor->setSize(1900, 1024);
            editor->resized();
            editor->addToDesktop(
                juce::ComponentPeer::windowIsTemporary
                | juce::ComponentPeer::windowIgnoresKeyPresses
                | juce::ComponentPeer::windowIgnoresMouseClicks);
            editor->setTopLeftPosition(-5000, -5000);
            editor->setVisible(true);
            editor->setFilmPostProcessForSnapshot(false);

            juce::Button* showBtn = nullptr;
            std::function<void(juce::Component&)> findShow =
                [&](juce::Component& c)
            {
                if (auto* b = dynamic_cast<juce::Button*>(&c))
                    if (b->getButtonText().equalsIgnoreCase("SHOW")
                        && b->isVisible() && b->isEnabled())
                        showBtn = b;

                for (auto* child : c.getChildren())
                    if (child != nullptr)
                        findShow(*child);
            };
            findShow(*editor);

            if (showBtn != nullptr && showBtn->onClick)
                showBtn->onClick();

            processor->setPlayConfigDetails(0, 2, 48000.0, 256);
            processor->prepareToPlay(48000.0, 256);
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100),
                          0);

            for (int b = 0; b < 20; ++b)
            {
                buffer.clear();
                processor->processBlock(buffer, midi);
                midi.clear();
            }

            juce::Thread::sleep(40);
            juce::Timer::callPendingTimersSynchronously();
            const int a = countAmber(
                editor->createComponentSnapshot(editor->getLocalBounds()));
            editor->openMasterFxOverlayForTest();
            juce::Thread::sleep(40);
            juce::Timer::callPendingTimersSynchronously();
            const auto overlaySnap =
                editor->createComponentSnapshot(editor->getLocalBounds());
            const int b = countAmber(overlaySnap);

            if (testTarget == 36)
            {
                const auto f = juce::File::getSpecialLocation(
                                   juce::File::tempDirectory)
                                   .getChildFile("multi_show_overlay_debug.png");
                f.deleteFile();
                juce::FileOutputStream s(f);
                juce::PNGImageFormat().writeImageToStream(overlaySnap, s);
            }

            juce::Button* closeBtn = nullptr;
            std::function<void(juce::Component&)> findClose =
                [&](juce::Component& c)
            {
                if (auto* btn = dynamic_cast<juce::Button*>(&c))
                    if (btn->getButtonText().equalsIgnoreCase("Close")
                        && btn->isShowing())
                        closeBtn = btn;

                for (auto* child : c.getChildren())
                    if (child != nullptr)
                        findClose(*child);
            };
            findClose(*editor);

            if (closeBtn != nullptr && closeBtn->onClick)
                closeBtn->onClick();
            else
                editor->closeOverlaysForTest();

            juce::Thread::sleep(40);
            juce::Timer::callPendingTimersSynchronously();
            const int c = countAmber(
                editor->createComponentSnapshot(editor->getLocalBounds()));

            // Re-open overlay a second time and check again.
            editor->openMasterFxOverlayForTest();
            juce::Thread::sleep(40);
            juce::Timer::callPendingTimersSynchronously();
            const int d = countAmber(
                editor->createComponentSnapshot(editor->getLocalBounds()));
            editor->closeOverlaysForTest();
            juce::Thread::sleep(40);
            juce::Timer::callPendingTimersSynchronously();
            const int e = countAmber(
                editor->createComponentSnapshot(editor->getLocalBounds()));
            std::cout << "target=" << testTarget
                      << " showBtn=" << (showBtn != nullptr ? "yes" : "no")
                      << " toggle=" << (showBtn != nullptr
                                             && showBtn->getToggleState()
                                           ? "on" : "off")
                      << " live=" << processor->getMultiLiveSource(0)
                      << " close=" << (closeBtn != nullptr ? "yes" : "no")
                      << " before=" << a << " overlay=" << b
                      << " after=" << c << " again=" << d << "/" << e
                      << "\n";
            if (testTarget == 16)
            {
                const auto snap = editor->createComponentSnapshot(
                    editor->getLocalBounds());
                const auto f = juce::File::getSpecialLocation(
                                   juce::File::tempDirectory)
                                   .getChildFile("multi_show_debug.png");
                f.deleteFile();
                juce::FileOutputStream s(f);
                juce::PNGImageFormat().writeImageToStream(snap, s);

                juce::Button* editBtn = nullptr;
                std::function<void(juce::Component&)> findEdit =
                    [&](juce::Component& c)
                {
                    if (auto* b = dynamic_cast<juce::Button*>(&c))
                        if (b->getButtonText().equalsIgnoreCase("EDIT")
                            && b->isVisible() && b->isEnabled())
                            editBtn = b;

                    for (auto* child : c.getChildren())
                        if (child != nullptr)
                            findEdit(*child);
                };
                findEdit(*editor);

                if (editBtn != nullptr && editBtn->onClick)
                    editBtn->onClick();

                juce::Thread::sleep(40);
                juce::Timer::callPendingTimersSynchronously();
                const auto editSnap2 =
                    editor->createComponentSnapshot(
                        editor->getLocalBounds());
                const auto f2 = juce::File::getSpecialLocation(
                                    juce::File::tempDirectory)
                                    .getChildFile("multi_edit16_debug.png");
                f2.deleteFile();
                juce::FileOutputStream s2(f2);
                juce::PNGImageFormat().writeImageToStream(editSnap2, s2);
            }
        }

        // Edit inside the Master FX overlay, exit edit, then SHOW.
        {
            const int testTarget = 36;
            auto processor = std::make_unique<MacroSixAudioProcessor>();
            auto* sp = dynamic_cast<juce::AudioParameterChoice*>(
                processor->apvts.getParameter("mod1Source"));
            auto* dp = dynamic_cast<juce::AudioParameterChoice*>(
                processor->apvts.getParameter("mod1Dest"));
            int constIdx = -1;
            int multiIdx = -1;
            const auto srcs = sp->getAllValueStrings();
            const auto dsts = dp->getAllValueStrings();

            for (int i = 0; i < srcs.size(); ++i)
                if (srcs[i].endsWithIgnoreCase("LFO 1"))
                    constIdx = i;

            for (int i = 0; i < dsts.size(); ++i)
                if (dsts[i].equalsIgnoreCase("Multi"))
                    multiIdx = i;

            auto setP = [&](const char* id, float v)
            {
                if (auto* p = processor->apvts.getParameter(id))
                    p->setValueNotifyingHost(p->convertTo0to1(v));
            };
            setP("mod1Enabled", 1.0f);
            setP("mod1Source", (float) constIdx);
            setP("mod1Dest", (float) multiIdx);
            processor->addOrUpdateMultiTarget(0, testTarget, 60.0f);

            auto editor = std::make_unique<MacroSixEditor>(*processor);
            editor->setSize(1388, 748);
            editor->resized();
            editor->addToDesktop(
                juce::ComponentPeer::windowIsTemporary
                | juce::ComponentPeer::windowIgnoresKeyPresses
                | juce::ComponentPeer::windowIgnoresMouseClicks);
            editor->setTopLeftPosition(-5000, -5000);
            editor->setVisible(true);
            editor->setFilmPostProcessForSnapshot(false);

            processor->setPlayConfigDetails(0, 2, 48000.0, 256);
            processor->prepareToPlay(48000.0, 256);
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100),
                          0);

            for (int b = 0; b < 20; ++b)
            {
                buffer.clear();
                processor->processBlock(buffer, midi);
                midi.clear();
            }

            auto findButton = [&](const juce::String& text,
                                  bool needShowing) -> juce::Button*
            {
                juce::Button* found = nullptr;
                std::function<void(juce::Component&)> walk =
                    [&](juce::Component& c)
                {
                    if (auto* b = dynamic_cast<juce::Button*>(&c))
                        if (b->getButtonText().equalsIgnoreCase(text)
                            && b->isVisible() && b->isEnabled()
                            && (! needShowing || b->isShowing()))
                            found = b;

                    for (auto* child : c.getChildren())
                        if (child != nullptr)
                            walk(*child);
                };
                walk(*editor);
                return found;
            };

            auto* editBtn = findButton("EDIT", false);

            if (editBtn != nullptr && editBtn->onClick)
                editBtn->onClick();

            editor->openMasterFxOverlayForTest();
            juce::Thread::sleep(40);
            juce::Timer::callPendingTimersSynchronously();
            const auto editSnap =
                editor->createComponentSnapshot(editor->getLocalBounds());
            const int inEdit = countAmber(editSnap);
            {
                const auto f = juce::File::getSpecialLocation(
                                   juce::File::tempDirectory)
                                   .getChildFile("multi_edit_debug.png");
                f.deleteFile();
                juce::FileOutputStream s(f);
                juce::PNGImageFormat().writeImageToStream(editSnap, s);
            }
            std::cout << "inEdit children:";

            for (int ci = editor->getNumChildComponents() - 1; ci >= 0; --ci)
            {
                auto* ch = editor->getChildComponent(ci);
                std::cout << " [" << ci << ":"
                          << (ch->isVisible() ? "vis" : "hid") << " "
                          << ch->getBounds().toString() << " "
                          << typeid(*ch).name() << "]";
            }

            std::cout << "\n";

            for (int sample = 0; sample < 6; ++sample)
            {
                for (int b = 0; b < 12; ++b)
                {
                    buffer.clear();
                    processor->processBlock(buffer, midi);
                    midi.clear();
                }

                juce::Thread::sleep(25);
                juce::Timer::callPendingTimersSynchronously();
                const auto img =
                    editor->createComponentSnapshot(editor->getLocalBounds());
                double sx = 0.0, sy = 0.0;
                int cnt = 0;

                for (int y = 0; y < img.getHeight(); ++y)
                {
                    for (int x = 0; x < img.getWidth(); ++x)
                    {
                        const auto c = img.getPixelAt(x, y);

                        if (c.getRed() > 200 && c.getGreen() > 110
                            && c.getGreen() < 215 && c.getBlue() < 90
                            && x > 20 && x < 1368 && y > 20 && y < 720)
                        {
                            sx += x;
                            sy += y;
                            ++cnt;
                        }
                    }
                }

                std::cout << " live=" << processor->getMultiLiveSource(0)
                          << " cnt=" << cnt;
                if (cnt > 0)
                    std::cout << " cx=" << (sx / cnt) << " cy=" << (sy / cnt);
                std::cout << "\n";
            }

            // Click DONE on the edit bar (visible child at the bottom gutter).
            juce::Component* bar = nullptr;

            for (auto* child : editor->getChildren())
                if (child != nullptr && child->isVisible()
                    && child->getHeight() == 25
                    && child->getWidth() == 1388)
                    bar = child;

            if (bar != nullptr)
            {
                const auto centre = juce::Point<float>(1331.0f, 12.0f);
                const juce::MouseEvent e(
                    juce::Desktop::getInstance().getMainMouseSource(), centre,
                    juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f,
                    0.0f, 0.0f, bar, bar, juce::Time::getCurrentTime(), centre,
                    juce::Time::getCurrentTime(), 1, false);
                bar->mouseDown(e);
            }

            juce::Thread::sleep(40);
            juce::Timer::callPendingTimersSynchronously();
            const int afterDoneOverlay = countAmber(
                editor->createComponentSnapshot(editor->getLocalBounds()));

            auto* showBtn = findButton("SHOW", false);

            if (showBtn != nullptr && showBtn->onClick)
                showBtn->onClick();

            juce::Thread::sleep(40);
            juce::Timer::callPendingTimersSynchronously();
            const int showOverlay = countAmber(
                editor->createComponentSnapshot(editor->getLocalBounds()));

            auto* closeBtn = findButton("Close", true);

            if (closeBtn != nullptr && closeBtn->onClick)
                closeBtn->onClick();
            else
                editor->closeOverlaysForTest();

            juce::Thread::sleep(40);
            juce::Timer::callPendingTimersSynchronously();
            const int showAfterClose = countAmber(
                editor->createComponentSnapshot(editor->getLocalBounds()));
            std::cout << "editFlow bar=" << (bar != nullptr ? "yes" : "no")
                      << " editBtn=" << (editBtn != nullptr ? "yes" : "no")
                      << " inEdit=" << inEdit
                      << " done=" << afterDoneOverlay
                      << " showOverlay=" << showOverlay
                      << " showAfterClose=" << showAfterClose << "\n";
        }

        return 0;
    }

    // Development helper: render a preset with optional processed audio so
    // the scope contains a live trace. Used for the landing-page screenshot:
    //   KLANGRender --preset-snapshot out.png [preset.xml] [width] [height]
    //               [withAudio] [latchOn] [note] [lfoPanel] [theme]
    if (argc > 1 && juce::String(argv[1]) == "--preset-snapshot")
    {
        const juce::String outName =
            argc > 2 ? argv[2] : "preset_snapshot.png";
        const juce::String presetName =
            argc > 3 ? argv[3] : "presets/Plaits/Winterlike.xml";
        const int width = argc > 4 ? parseIntArg(argv[4]) : 1220;
        const int height = argc > 5 ? parseIntArg(argv[5]) : 696;
        const bool withAudio = argc > 6 ? parseIntArg(argv[6]) != 0 : true;
        const bool latchOn = argc > 7 ? parseIntArg(argv[7]) != 0 : false;
        const int note = argc > 8 ? parseIntArg(argv[8]) : 60;
        const int lfoPanel = argc > 9 ? parseIntArg(argv[9]) : -1;
        const int theme = argc > 10 ? parseIntArg(argv[10]) : -1;

        auto proc = std::make_unique<MacroSixAudioProcessor>();

        auto preset = juce::File::isAbsolutePath(presetName)
                          ? juce::File(presetName)
                          : juce::File::getCurrentWorkingDirectory()
                                .getChildFile(presetName);

        if (! preset.existsAsFile())
        {
            std::cerr << "Preset not found: " << presetName << "\n";
            return 2;
        }

        auto xml = juce::XmlDocument::parse(preset);

        if (xml == nullptr)
        {
            std::cerr << "Preset XML not readable: " << presetName << "\n";
            return 2;
        }

        auto state = juce::ValueTree::fromXml(*xml);
        state.removeProperty("theme", nullptr);
        // Store the bare file name so selectPresetByName() resolves the preset
        // in the editor and the title bar shows it in landing-page snapshots.
        proc->loadPresetState(state, preset.getFileName(),
                              "Load Preset "
                                  + preset.getFileNameWithoutExtension());

        if (latchOn)
            if (auto* latch = proc->apvts.getParameter("latch"))
                latch->setValueNotifyingHost(
                    latch->convertTo0to1(1.0f));

        if (lfoPanel >= 0)
            proc->apvts.state.setProperty(
                "lfoPanel", juce::jlimit(0, 2, lfoPanel), nullptr);

        auto editor = std::make_unique<MacroSixEditor>(*proc);
        editor->setSize(width, height);
        editor->resized();
        editor->setVisible(true);

        if (theme >= 0)
            editor->setThemeForSnapshot(theme);

        if (withAudio)
        {
            proc->setPlayConfigDetails(0, 2, sampleRate, blockSize);
            proc->prepareToPlay(sampleRate, blockSize);

            juce::AudioBuffer<float> buffer(2, blockSize);
            juce::MidiBuffer midi;
            midi.addEvent(
                juce::MidiMessage::noteOn(1, note, (juce::uint8) 100), 0);

            const int blocks = (int) (sampleRate * 0.5 / blockSize);

            for (int b = 0; b < blocks; ++b)
            {
                buffer.clear();
                proc->processBlock(buffer, midi);
                midi.clear();
            }

            // The meter normally polls the output peak on its 30 Hz timer;
            // do it explicitly so the offline snapshot shows a live level.
            editor->refreshLevelMeterForSnapshot();
            editor->refreshGraphDisplaysForSnapshot();
        }

        const auto image =
            editor->createComponentSnapshot(editor->getLocalBounds());
        const auto outFile =
            juce::File::isAbsolutePath(outName)
                ? juce::File(outName)
                : juce::File::getCurrentWorkingDirectory().getChildFile(outName);

        outFile.deleteFile();
        juce::FileOutputStream stream(outFile);

        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream(image, stream);

        std::cout << "preset snapshot -> " << outFile.getFullPathName()
                  << " size=" << width << "x" << height << "\n";
        return 0;
    }

    // Development helper: simulate a drag on the control formatted with a
    // percent suffix (AUX OSC) and snapshot the editor while it is "dragged".
    // Usage: KLANGRender --aux-drag-snapshot out.png [preset.xml] [value]
    if (argc > 1 && juce::String(argv[1]) == "--aux-drag-snapshot")
    {
        const juce::String outName =
            argc > 2 ? argv[2] : "aux_drag_snapshot.png";
        const juce::String presetName =
            argc > 3 ? argv[3] : "presets/Init.xml";
        const double dragValue = argc > 4 ? parseDoubleArg(argv[4]) : 0.5;

        auto proc = std::make_unique<MacroSixAudioProcessor>();
        auto preset = juce::File::isAbsolutePath(presetName)
                          ? juce::File(presetName)
                          : juce::File::getCurrentWorkingDirectory()
                                .getChildFile(presetName);

        if (preset.existsAsFile())
            if (auto xml = juce::XmlDocument::parse(preset))
            {
                auto state = juce::ValueTree::fromXml(*xml);
                state.removeProperty("theme", nullptr);
                proc->loadPresetState(state,
                                      preset.getFileNameWithoutExtension(),
                                      "Load Preset");
            }

        auto editor = std::make_unique<MacroSixEditor>(*proc);
        editor->setSize(1220, 696);
        editor->resized();
        editor->setVisible(true);

        juce::Slider* percentSlider = nullptr;
        std::function<void(juce::Component*)> findSlider =
            [&](juce::Component* c)
        {
            if (percentSlider != nullptr || c == nullptr)
                return;

            if (auto* s = dynamic_cast<juce::Slider*>(c))
            {
                if (s->getTextFromValue(s->getValue()).endsWith("%")
                    && s->getMaximum() <= 1.0 && s->getMinimum() >= 0.0)
                {
                    percentSlider = s;
                    return;
                }
            }

            for (auto* child : c->getChildren())
                findSlider(child);
        };
        findSlider(editor.get());

        if (percentSlider == nullptr)
        {
            std::cerr << "percent slider not found\n";
            return 2;
        }

        const auto idleText = percentSlider->getTextFromValue(
            percentSlider->getValue());

        if (percentSlider->onDragStart != nullptr)
            percentSlider->onDragStart();

        percentSlider->setValue(dragValue, juce::sendNotificationSync);

        if (percentSlider->onValueChange != nullptr)
            percentSlider->onValueChange();

        const auto dragText = percentSlider->getTextFromValue(
            percentSlider->getValue());

        const auto image =
            editor->createComponentSnapshot(editor->getLocalBounds());
        const auto outFile =
            juce::File::isAbsolutePath(outName)
                ? juce::File(outName)
                : juce::File::getCurrentWorkingDirectory().getChildFile(outName);
        outFile.deleteFile();
        juce::FileOutputStream stream(outFile);
        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream(image, stream);

        if (percentSlider->onDragEnd != nullptr)
            percentSlider->onDragEnd();

        std::cout << "aux drag idleText=" << idleText
                  << " dragText=" << dragText
                  << " -> " << outFile.getFullPathName() << "\n";

        return dragText.endsWith("%") ? 0 : 1;
    }

    // Development helper: render the editor with the TRIM slider view active
    // and snapshot it while the slider is "dragged", so the dB readout replaces
    // the TRIM title. An optional shape index forces that model (with its
    // calibrated trim) for the snapshot.
    // Usage: KLANGRender --trim-drag-snapshot out.png [preset.xml]
    //                    [shapeIndex] [dragValue]
    if (argc > 1 && juce::String(argv[1]) == "--trim-drag-snapshot")
    {
        const juce::String outName =
            argc > 2 ? argv[2] : "trim_drag_snapshot.png";
        const juce::String presetName =
            argc > 3 ? argv[3] : "presets/Init.xml";
        const int shapeIndex = argc > 4 ? parseIntArg(argv[4]) : -1;
        const bool setDragValue = argc > 5;
        const double dragValue = setDragValue ? parseDoubleArg(argv[5]) : 0.0;

        auto proc = std::make_unique<MacroSixAudioProcessor>();
        auto preset = juce::File::isAbsolutePath(presetName)
                          ? juce::File(presetName)
                          : juce::File::getCurrentWorkingDirectory()
                                .getChildFile(presetName);
        juce::ValueTree state;

        if (preset.existsAsFile())
            if (auto xml = juce::XmlDocument::parse(preset))
            {
                state = juce::ValueTree::fromXml(*xml);
                state.removeProperty("theme", nullptr);
            }

        if (! state.isValid())
            state = proc->apvts.copyState();

        if (shapeIndex >= 0 && state.isValid())
        {
            for (int i = state.getNumChildren() - 1; i >= 0; --i)
            {
                auto child = state.getChild(i);

                if (child.hasType("PARAM")
                    && child.getProperty("id").toString() == "oscTrim")
                    state.removeChild(i, nullptr);
            }

            for (int i = 0; i < state.getNumChildren(); ++i)
            {
                auto child = state.getChild(i);

                if (child.hasType("PARAM")
                    && child.getProperty("id").toString() == "shape")
                {
                    child.setProperty("value", shapeIndex, nullptr);
                    child.removeProperty("modelId", nullptr);
                    break;
                }
            }
        }

        if (state.isValid())
            proc->loadState(state);

        proc->apvts.state.setProperty("noiseSliderView", 2, nullptr);

        auto editor = std::make_unique<MacroSixEditor>(*proc);
        editor->setSize(1220, 696);
        editor->resized();
        editor->setVisible(true);

        juce::Slider* trimSlider = nullptr;
        std::function<void(juce::Component*)> findTrimSlider =
            [&](juce::Component* c)
        {
            if (trimSlider != nullptr || c == nullptr)
                return;

            if (auto* s = dynamic_cast<juce::Slider*>(c))
            {
                if (std::abs(s->getMinimum() + 12.0) < 1.0e-6
                    && std::abs(s->getMaximum() - 12.0) < 1.0e-6)
                {
                    trimSlider = s;
                    return;
                }
            }

            for (auto* child : c->getChildren())
                findTrimSlider(child);
        };
        findTrimSlider(editor.get());

        if (trimSlider == nullptr)
        {
            std::cerr << "trim slider not found\n";
            return 2;
        }

        const auto idleText =
            trimSlider->getTextFromValue(trimSlider->getValue());

        if (trimSlider->onDragStart != nullptr)
            trimSlider->onDragStart();

        if (setDragValue)
            trimSlider->setValue(dragValue, juce::sendNotificationSync);

        if (trimSlider->onValueChange != nullptr)
            trimSlider->onValueChange();

        const auto dragText =
            trimSlider->getTextFromValue(trimSlider->getValue());

        const auto image =
            editor->createComponentSnapshot(editor->getLocalBounds());
        const auto outFile =
            juce::File::isAbsolutePath(outName)
                ? juce::File(outName)
                : juce::File::getCurrentWorkingDirectory().getChildFile(outName);
        outFile.deleteFile();
        juce::FileOutputStream stream(outFile);

        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream(image, stream);

        if (trimSlider->onDragEnd != nullptr)
            trimSlider->onDragEnd();

        std::cout << "trim drag idleText=" << idleText
                  << " dragText=" << dragText
                  << " value=" << trimSlider->getValue()
                  << " -> " << outFile.getFullPathName() << "\n";

        return dragText.endsWith("dB") ? 0 : 1;
    }

    // Development helper: render the editor with the OSC model menu open.
    // Usage: KLANGRender --model-menu-snapshot out.png [themeIndex] [shapeIndex]
    if (argc > 1 && juce::String(argv[1]) == "--model-menu-snapshot")
    {
        const juce::String outName = argc > 2 ? argv[2] : "model_menu_snapshot.png";
        const int theme = argc > 3 ? parseIntArg(argv[3]) : 0;
        const int shape = argc > 4 ? parseIntArg(argv[4]) : 0;
        const juce::String wantedParamId = argc > 5 ? argv[5] : "shape";

        auto processor = std::make_unique<MacroSixAudioProcessor>();
        processor->apvts.state.setProperty("theme", theme, nullptr);

        if (auto* param = processor->apvts.getParameter("shape"))
            param->setValueNotifyingHost(param->convertTo0to1((float) shape));

        auto editor = std::make_unique<MacroSixEditor>(*processor);
        editor->setSize(1220, 696);
        editor->setThemeForSnapshot(theme);
        editor->setVisible(true);

        ModelComboBox* modelBox = nullptr;
        std::function<void(juce::Component&)> findModelBox =
            [&findModelBox, &modelBox, &wantedParamId](juce::Component& c)
        {
            if (modelBox != nullptr)
                return;

            if (auto* box = dynamic_cast<ModelComboBox*>(&c))
                if (box->parameterId == wantedParamId)
                {
                    modelBox = box;
                    return;
                }

            for (auto* child : c.getChildren())
                findModelBox(*child);
        };
        findModelBox(*editor);

        if (modelBox == nullptr)
        {
            std::cout << "model combo not found\n";
            return 1;
        }

        modelBox->showPopup();

        // Optional scroll offset (argv[6]) for verifying scrolled list painting:
        // scroll the visible column viewport of the opened BrowserPopup.
        const int scrollY = argc > 6 ? parseIntArg(argv[6]) : 0;

        if (scrollY > 0)
        {
            polyui::BrowserPopup* popup = nullptr;
            std::function<void(juce::Component&)> findPopup =
                [&findPopup, &popup](juce::Component& c)
            {
                if (popup != nullptr)
                    return;

                if (auto* p = dynamic_cast<polyui::BrowserPopup*>(&c))
                    if (p->isVisible())
                    {
                        popup = p;
                        return;
                    }

                for (auto* child : c.getChildren())
                    findPopup(*child);
            };
            findPopup(*editor);

            if (popup != nullptr)
            {
                for (auto* child : popup->getChildren())
                {
                    if (auto* viewport = dynamic_cast<juce::Viewport*>(child))
                        if (viewport->isVisible() && viewport->getHeight() > 0)
                        {
                            viewport->setViewPosition(0, scrollY);
                            break;
                        }
                }
            }
        }

        const auto image =
            editor->createComponentSnapshot(editor->getLocalBounds());
        const auto outFile =
            juce::File::isAbsolutePath(outName)
                ? juce::File(outName)
                : juce::File::getCurrentWorkingDirectory().getChildFile(outName);

        outFile.deleteFile();
        juce::FileOutputStream stream(outFile);

        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream(image, stream);

        std::cout << "model menu snapshot -> " << outFile.getFullPathName() << "\n";
        return 0;
    }

    // Development helper: load the compressor tutorial preset and render the
    // editor with the floating tutorial window. Usage:
    //   KLANGRender --tutorial-snapshot out.png [preset.xml]
    if (argc > 1 && juce::String(argv[1]) == "--tutorial-snapshot")
    {
        const juce::String outName =
            argc > 2 ? argv[2] : "tutorial_snapshot.png";
        const juce::String presetName =
            argc > 3 ? argv[3] : "presets/Tutorial/Compressor Lab.xml";

        const int theme = argc > 4 ? parseIntArg(argv[4]) : 0;

        auto proc = std::make_unique<MacroSixAudioProcessor>();
        proc->apvts.state.setProperty("theme", theme, nullptr);
        auto editor = std::make_unique<MacroSixEditor>(*proc);
        editor->setSize(1220, 696);
        editor->setThemeForSnapshot(theme);

        auto preset = juce::File::getCurrentWorkingDirectory()
                          .getChildFile(presetName);

        if (! preset.existsAsFile())
            preset = juce::File(presetName);

        if (! preset.existsAsFile())
        {
            std::cerr << "Tutorial preset not found: " << presetName << "\n";
            return 2;
        }

        editor->loadPresetFromFile(preset);
        editor->setVisible(true);

        TutorialOverlay* overlay = nullptr;

        std::function<void(juce::Component&)> findOverlay =
            [&overlay, &findOverlay](juce::Component& c)
        {
            if (auto* t = dynamic_cast<TutorialOverlay*>(&c))
            {
                overlay = t;
                return;
            }

            for (auto* child : c.getChildren())
                if (child != nullptr)
                    findOverlay(*child);
        };

        findOverlay(*editor);

        if (overlay == nullptr || ! overlay->isVisible())
        {
            std::cout << "tutorial overlay visible="
                      << (overlay != nullptr && overlay->isVisible())
                      << "\n";
            return 1;
        }

        constexpr int dockMargin = 8;
        const auto bounds = overlay->getBounds();
        const auto expectedWidth =
            juce::jlimit(300, 460,
                         juce::roundToInt((float) editor->getWidth() * 0.32f));
        const juce::Rectangle<int> expectedBounds(
            editor->getWidth() - expectedWidth - dockMargin, dockMargin,
            expectedWidth, editor->getHeight() - 2 * dockMargin);
        const bool geometryOk = bounds == expectedBounds;

        std::cout << "tutorial id=" << overlay->currentTutorialId()
                  << " title=" << overlay->documentTitle()
                  << " bounds=" << bounds.toString()
                  << " geometryOk=" << (geometryOk ? "yes" : "no") << "\n";

        const auto image =
            editor->createComponentSnapshot(editor->getLocalBounds());
        const auto outFile =
            juce::File::isAbsolutePath(outName)
                ? juce::File(outName)
                : juce::File::getCurrentWorkingDirectory().getChildFile(outName);

        outFile.deleteFile();
        juce::FileOutputStream stream(outFile);

        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream(image, stream);

        std::cout << "snapshot -> " << outFile.getFullPathName() << "\n";

        // Dock button: widens the plugin window by a tutorial section, puts
        // the overlay into it and flips the button to Undock (and back).
        juce::TextButton* dockButton = nullptr;
        std::function<void(juce::Component&)> findDockButton =
            [&dockButton, &findDockButton](juce::Component& c)
        {
            if (auto* button = dynamic_cast<juce::TextButton*>(&c))
                if (button->getButtonText().equalsIgnoreCase("Dock"))
                {
                    dockButton = button;
                    return;
                }

            for (auto* child : c.getChildren())
                if (child != nullptr)
                    findDockButton(*child);
        };
        findDockButton(*overlay);

        bool dockOk = false;
        bool undockOk = false;

        if (dockButton != nullptr && dockButton->onClick != nullptr)
        {
            dockButton->onClick();
            const auto dockedBounds = overlay->getBounds();
            const int dockedWidth = editor->getWidth();
            const int dockedHeight = editor->getHeight();
            const float dockedScale = juce::jmin(
                (float) dockedWidth / 1220.0f,
                (float) dockedHeight / 696.0f);
            const int dockedSynthWidth =
                juce::roundToInt(1220.0f * dockedScale);
            const bool dockButtonShowsUndock =
                dockButton->getButtonText().equalsIgnoreCase("Undock");
            dockOk = dockedWidth > 1220
                     && dockedHeight > 0
                     && overlay->isAttachedToEditor()
                     && dockedBounds
                            == juce::Rectangle<int>(
                                dockedSynthWidth, 0,
                                dockedWidth - dockedSynthWidth, dockedHeight)
                     && dockButtonShowsUndock;

            const auto dockedImage =
                editor->createComponentSnapshot(editor->getLocalBounds());
            const auto dockedFile = outFile.getSiblingFile(
                outFile.getFileNameWithoutExtension() + "_docked.png");
            dockedFile.deleteFile();
            juce::FileOutputStream dockedStream(dockedFile);

            if (dockedStream.openedOk())
                juce::PNGImageFormat().writeImageToStream(dockedImage,
                                                          dockedStream);

            // Fullscreen via title-bar double click must keep the docked
            // tutorial section visible and scaled with the window.
            MacroSixContent* titleBar = nullptr;
            std::function<void(juce::Component&)> findTitleBar =
                [&titleBar, &findTitleBar](juce::Component& c)
            {
                if (auto* content = dynamic_cast<MacroSixContent*>(&c))
                    titleBar = content;

                for (auto* child : c.getChildren())
                    if (child != nullptr)
                        findTitleBar(*child);
            };
            findTitleBar(*editor);

            bool fullscreenDockOk = true;

            if (titleBar != nullptr)
            {
                auto doubleClickTitleBar = [&titleBar]
                {
                    const juce::Point<float> pos(40.0f, 20.0f);
                    const juce::Time now = juce::Time::getCurrentTime();
                    const juce::MouseEvent e(
                        juce::Desktop::getInstance().getMainMouseSource(),
                        pos, juce::ModifierKeys::leftButtonModifier, 1.0f,
                        0.0f, 0.0f, 0.0f, 0.0f, titleBar, titleBar, now, pos,
                        now, 2, false);
                    titleBar->mouseDoubleClick(e);
                };

                doubleClickTitleBar();

                const float scale = juce::jmin(
                    (float) editor->getWidth() / 1220.0f,
                    (float) editor->getHeight() / 696.0f);
                const int synthWidth = juce::roundToInt(1220.0f * scale);
                const auto fullBounds = overlay->getBounds();
                fullscreenDockOk =
                    overlay->isVisible() && overlay->isAttachedToEditor()
                    && fullBounds.getWidth() > 0
                    && fullBounds
                           == juce::Rectangle<int>(
                               synthWidth, 0, editor->getWidth() - synthWidth,
                               editor->getHeight());

                doubleClickTitleBar();
                fullscreenDockOk =
                    fullscreenDockOk && editor->getWidth() == dockedWidth
                    && editor->getHeight() == dockedHeight
                    && overlay->getBounds() == dockedBounds;
            }

            std::cout << "dock fullscreen ok="
                      << (fullscreenDockOk ? "yes" : "no") << "\n";
            dockOk = dockOk && fullscreenDockOk;

            dockButton->onClick();
            undockOk = editor->getWidth() == 1220
                       && editor->getHeight() == 696
                       && ! overlay->isAttachedToEditor()
                       && overlay->getBounds() == expectedBounds
                       && dockButton->getButtonText().equalsIgnoreCase(
                           "Dock");
        }

        std::cout << "dock ok=" << (dockOk ? "yes" : "no")
                  << " undock ok=" << (undockOk ? "yes" : "no") << "\n";

        // Reopening the tutorial preset resets the floating window to the
        // right-docked, full-height expanded column.
        overlay->setBounds(100, 100, 300, 300);
        editor->loadPresetFromFile(preset);
        const auto resetBounds = overlay->getBounds();
        const bool resetOk = overlay->isVisible()
                             && resetBounds == expectedBounds;
        std::cout << "reopen bounds=" << resetBounds.toString()
                  << " resetOk=" << (resetOk ? "yes" : "no") << "\n";

        // Tutorial presets are read-only: ordinary Save is disabled while a
        // tutorial preset is selected, and returns after loading a regular
        // preset.
        juce::TextButton* saveButton = nullptr;
        std::function<void(juce::Component&)> findSaveButton =
            [&saveButton, &findSaveButton](juce::Component& c)
        {
            if (auto* button = dynamic_cast<juce::TextButton*>(&c))
                if (button->getButtonText().equalsIgnoreCase("Save"))
                {
                    saveButton = button;
                    return;
                }

            for (auto* child : c.getChildren())
                if (child != nullptr)
                    findSaveButton(*child);
        };
        findSaveButton(*editor);

        const bool saveDisabledOk = saveButton != nullptr
                                    && ! saveButton->isEnabled();

        // Loading a non-tutorial preset hides the window again and enables
        // Save.
        auto otherPreset = juce::File::getCurrentWorkingDirectory()
                               .getChildFile("presets/Braids/Rings.xml");
        bool hideOk = true;
        bool saveEnabledOk = false;

        if (otherPreset.existsAsFile())
        {
            editor->loadPresetFromFile(otherPreset);
            hideOk = ! overlay->isVisible();
            saveEnabledOk = saveButton != nullptr
                            && saveButton->isEnabled();
        }

        std::cout << "non-tutorial hides=" << (hideOk ? "yes" : "no")
                  << " tutorialSaveDisabled="
                  << (saveDisabledOk ? "yes" : "no")
                  << " saveEnabledAfter="
                  << (saveEnabledOk ? "yes" : "no") << "\n";
        return geometryOk && dockOk && undockOk && resetOk && hideOk
                       && saveDisabledOk && saveEnabledOk
                   ? 0
                   : 1;
    }

    // Development helper: dump or verify the section geometry. Usage:
    //   KLANGRender --dump-layout   layout.json        [theme]
    //   KLANGRender --verify-layout spacing-expect.json [theme]
    if (argc > 1 && (juce::String(argv[1]) == "--dump-layout"
                     || juce::String(argv[1]) == "--verify-layout"))
    {
        const bool verify = juce::String(argv[1]) == "--verify-layout";
        const juce::String fileArg =
            argc > 2 ? juce::String(argv[2])
                     : (verify ? juce::String("spacing-expect.json")
                               : juce::String("layout.json"));
        const auto file =
            juce::File::isAbsolutePath(fileArg)
                ? juce::File(fileArg)
                : juce::File::getCurrentWorkingDirectory().getChildFile(fileArg);

        auto processor = std::make_unique<MacroSixAudioProcessor>();
        auto editor = std::make_unique<MacroSixEditor>(*processor);
        editor->setSize(1388, 748); // Film canvas (KLANG is Film-only)
        editor->setVisible(true);

        const auto dump = editor->dumpLayout();

        if (! verify)
        {
            file.deleteFile();
            file.replaceWithText(juce::JSON::toString(dump, true));
            std::cout << "layout theme=" << polytheme::activeTheme
                      << " schema=" << polyui::uiSchemaVersion
                      << " -> " << file.getFullPathName() << "\n";
            return 0;
        }

        const auto spec = juce::JSON::parse(file);

        if (spec.isVoid())
        {
            std::cerr << "Layout-Spec nicht lesbar: " << file.getFullPathName()
                      << "\n";
            return 2;
        }

        const int errors = verifyLayoutJson(dump, spec);
        std::cout << (errors == 0
                          ? juce::String("Ergebnis: OK\n")
                          : "Ergebnis: " + juce::String(errors)
                                + " Abweichung(en)\n");
        return errors == 0 ? 0 : 1;
    }

    // Development helper: audit the declared cursor/hover policy.
    //   KLANGRender --audit-interaction [interaction.json]
    if (argc > 1 && juce::String(argv[1]) == "--audit-interaction")
    {
        auto processor = std::make_unique<MacroSixAudioProcessor>();
        auto editor = std::make_unique<MacroSixEditor>(*processor);
        editor->setSize(1220, 696);
        editor->setVisible(true);

        const auto dump = editor->dumpInteraction();

        if (argc > 2)
        {
            const juce::String fileArg = argv[2];
            const auto file =
                juce::File::isAbsolutePath(fileArg)
                    ? juce::File(fileArg)
                    : juce::File::getCurrentWorkingDirectory().getChildFile(fileArg);
            file.deleteFile();
            file.replaceWithText(juce::JSON::toString(dump, true));
            std::cout << "interaction -> " << file.getFullPathName() << "\n";
        }

        const int errors = auditInteraction(dump);
        editor->setSize(1388, 748);
        const int focusErrors = auditFocus(*editor, *processor);
        return errors == 0 && focusErrors == 0 ? 0 : 1;
    }

    // Development helper: measure processBlock time for a few voice/FX
    // configurations. Usage:
    //   KLANGRender --bench [secondsPerCase=2] [blockSize=512]
    // Only processBlock is timed; rendering and WAV output are excluded.
    if (argc > 1 && juce::String(argv[1]) == "--bench")
    {
        const double seconds = argc > 2 ? parseDoubleArg(argv[2]) : 2.0;
        const int bs = argc > 3 ? std::max(16, parseIntArg(argv[3])) : 512;

        struct BenchCase
        {
            const char* label;
            int voiceCount;
            int unison;
            int chord;
            int filterType;
            int shape;
            bool masterFx;
            // 0 = leave Init state, 1 = all 10 mod slots disabled,
            // 2 = all 10 enabled with amount 0 (loop cost without sound),
            // 3 = all 10 enabled: LFO1 -> ten different destinations,
            // 4 = all 10 enabled: LFO1 -> Filter/Cutoff (same source/dest).
            int modMode;
            // Optional tape saturation override; negative keeps the Init state.
            float tapeSat = -1.0f;
        };

        const std::vector<BenchCase> cases = {
            { "1v  Braids K35-OS noFX",
              1, 1, 1, 0, 0, false, 0 },
            { "6v  unison6 Braids K35-OS noFX",
              6, 6, 1, 0, 0, false, 0 },
            { "24v unison8x3 Braids K35-OS noFX",
              24, 8, 3, 0, 0, false, 0 },
            { "24v unison8x3 Braids K35-OS noFX modOff",
              24, 8, 3, 0, 0, false, 1 },
            { "24v unison8x3 Braids K35-OS noFX modOnZero",
              24, 8, 3, 0, 0, false, 2 },
            { "24v unison8x3 Braids K35-OS noFX mod10Active mixed",
              24, 8, 3, 0, 0, false, 3 },
            { "24v unison8x3 Braids K35-OS noFX mod10Active sameSrcDst",
              24, 8, 3, 0, 0, false, 4 },
            { "24v unison8x3 Braids Diode noFX",
              24, 8, 3, 4, 0, false, 0 },
            { "24v unison8x3 Plaits K35-OS noFX",
              24, 8, 3, 0, modelcatalog::plaitsBase, false, 0 },
            { "24v unison8x3 Braids K35-OS FX",
              24, 8, 3, 0, 0, true, 0 },
            { "24v unison8x3 Braids K35-OS FX tapeSat0",
              24, 8, 3, 0, 0, true, 0, 0.0f },
            // Idle floor: chord = 0 sends no notes, so no voice ever
            // starts. Measures the block overhead with the default master
            // FX chain (IR + compressor + tape) running on silence.
            { "idle FX default",
              24, 8, 0, 0, 0, true, 0 },
            { "idle FX tapeSat0",
              24, 8, 0, 0, 0, true, 0, 0.0f },
            { "idle noFX",
              24, 8, 0, 0, 0, false, 0 },
        };

        const int totalBlocks =
            std::max(1, (int)std::ceil(seconds * sampleRate / (double)bs));
        const int warmupBlocks = std::min(64, totalBlocks / 4);
        const double budgetUs = (double)bs / sampleRate * 1.0e6;

        std::cout << "Benchmark: sampleRate=" << sampleRate
                  << " block=" << bs
                  << " secondsPerCase=" << seconds
                  << " warmupBlocks=" << warmupBlocks << "\n";

        for (const auto& c : cases)
        {
            auto proc = std::make_unique<MacroSixAudioProcessor>();

            auto setParam = [&](const char* id, float value)
            {
                if (auto* p = proc->apvts.getParameter(id))
                    p->setValueNotifyingHost(p->convertTo0to1(value));
            };

            setParam("voiceCount", (float)c.voiceCount);
            setParam("unison", (float)c.unison);
            setParam("filterType", (float)c.filterType);
            setParam("shape", (float)c.shape);
            setParam("masterFxEnabled", c.masterFx ? 1.0f : 0.0f);
            setParam("compEnabled", c.masterFx ? 1.0f : 0.0f);
            setParam("tapeEnabled", c.masterFx ? 1.0f : 0.0f);

            if (c.tapeSat >= 0.0f)
                setParam("tapeSaturation", c.tapeSat);

            if (c.modMode != 0)
            {
                // Choice indices follow the sorted parameter lists:
                // source 5 = LFO1, destinations 12 = Cutoff, 2 = Fine,
                // 3 = Timbre, 4 = Color, 6 = Harmonics, 7 = Morph, 8 = Noise,
                // 13 = Resonance, 25 = Amp/Volume, 26 = Amp/Pan.
                static constexpr int mixedDests[10] = {
                    12, 2, 3, 4, 6, 7, 8, 13, 25, 26
                };

                for (int m = 1; m <= 10; ++m)
                {
                    const juce::String prefix = "mod" + juce::String(m);
                    const bool active = c.modMode >= 3;
                    const float source = active ? 5.0f : 1.0f;
                    const float dest =
                        active ? (float)(c.modMode == 4
                                             ? 12
                                             : mixedDests[m - 1])
                               : 2.0f;
                    const float amount = active ? 25.0f : 0.0f;

                    setParam((prefix + "Source").toRawUTF8(), source);
                    setParam((prefix + "Dest").toRawUTF8(), dest);
                    setParam((prefix + "Amount").toRawUTF8(), amount);
                    setParam((prefix + "Enabled").toRawUTF8(),
                             c.modMode == 1 ? 0.0f : 1.0f);
                }
            }

            proc->setPlayConfigDetails(0, 2, sampleRate, bs);
            proc->prepareToPlay(sampleRate, bs);

            juce::AudioBuffer<float> buffer(2, bs);
            juce::MidiBuffer midi;

            for (int i = 0; i < c.chord; ++i)
                midi.addEvent(
                    juce::MidiMessage::noteOn(1, 60 + i, (juce::uint8)100), 0);

            std::vector<double> timesUs;
            timesUs.reserve((size_t)totalBlocks);
            float peak = 0.0f;
            double cpuStartCycles = 0.0;
            double cpuEndCycles = 0.0;

            for (int b = 0; b < totalBlocks + warmupBlocks; ++b)
            {
                buffer.clear();

                if (b == warmupBlocks)
                    cpuStartCycles = threadCpuCycles();

                const auto t0 = std::chrono::steady_clock::now();
                proc->processBlock(buffer, midi);
                const auto t1 = std::chrono::steady_clock::now();
                midi.clear();

                if (b >= warmupBlocks)
                {
                    timesUs.push_back(
                        std::chrono::duration<double, std::micro>(t1 - t0)
                            .count());
                    peak = juce::jmax(peak, buffer.getMagnitude(0, bs));
                }
            }

            cpuEndCycles = threadCpuCycles();

            std::sort(timesUs.begin(), timesUs.end());
            double sum = 0.0;

            for (double t : timesUs)
                sum += t;

            const double mean = timesUs.empty() ? 0.0 : sum / (double)timesUs.size();
            const double minUs = timesUs.empty() ? 0.0 : timesUs.front();
            const double median = timesUs.empty() ? 0.0 : timesUs[timesUs.size() / 2];
            const double p95 = timesUs.empty()
                                   ? 0.0
                                   : timesUs[(size_t)((double)(timesUs.size() - 1) * 0.95)];
            const double cpuCycles =
                totalBlocks > 0
                    ? (cpuEndCycles - cpuStartCycles) / (double)totalBlocks
                    : 0.0;
            const double rtPercent = mean / budgetUs * 100.0;

            std::cout << std::fixed << std::setprecision(2)
                      << "  " << c.label << "\n"
                      << "    mean=" << mean << "us "
                      << "cycles=" << std::setprecision(0) << cpuCycles
                      << " min=" << std::setprecision(2) << minUs << "us "
                      << "median=" << median << "us "
                      << "p95=" << p95 << "us "
                      << "realtime=" << rtPercent << "% "
                      << "peak=" << std::setprecision(4) << peak << "\n";
        }

        return 0;
    }

    // Scope ring copy benchmark: fills the buffer, then times full 32,768
    // sample snapshots (the worst case for the LFO scope window).
    //   KLANGRender --bench-scope [repetitions]
    if (argc > 1 && juce::String(argv[1]) == "--bench-scope")
    {
        const int reps = argc > 2 ? std::max(1, parseIntArg(argv[2])) : 1000;
        auto p = std::make_unique<MacroSixAudioProcessor>();
        auto set = [&](const char* id, float value)
        {
            if (auto* param = p->apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };

        set("shape", 0.0f);
        set("ampSustain", 100.0f);
        set("ampDecay", 0.1f);
        set("masterFxEnabled", 0.0f);
        set("voiceCount", 1.0f);
        set("unison", 1.0f);
        set("scopeLfo", 0.0f);
        p->setPlayConfigDetails(0, 2, 48000.0, 512);
        p->prepareToPlay(48000.0, 512);

        juce::AudioBuffer<float> buffer(2, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

        for (int b = 0; b < 90; ++b)
        {
            buffer.clear();
            p->processBlock(buffer, midi);
            midi.clear();
        }

        std::vector<float> dest(32768);

        for (int i = 0; i < 50; ++i)
            p->readScopeSamples(dest.data(), 32768);

        const double cpu0 = threadCpuCycles();
        const auto t0 = std::chrono::steady_clock::now();
        int total = 0;

        for (int i = 0; i < reps; ++i)
            total += p->readScopeSamples(dest.data(), 32768);

        const auto t1 = std::chrono::steady_clock::now();
        const double cpu1 = threadCpuCycles();
        const double usPer =
            std::chrono::duration<double, std::micro>(t1 - t0).count()
            / (double)reps;
        const double cyclesPer = (cpu1 - cpu0) / (double)reps;

        std::cout << std::fixed << std::setprecision(3)
                  << "scopeCopy samples=" << (reps > 0 ? total / reps : 0)
                  << " reps=" << reps << " usPerCopy=" << usPer
                  << " nsPerSample=" << usPer * 1000.0 / 32768.0
                  << " cyclesPerCopy=" << cyclesPer << "\n";
        return 0;
    }

    const float cutoff = argc > 1 ? (float)parseDoubleArg(argv[1]) : 70.1f;
    const float resonance = argc > 2 ? (float)parseDoubleArg(argv[2]) : 0.425f;
    const float egAmount = argc > 3 ? (float)parseDoubleArg(argv[3]) : 0.5f;
    const int note = argc > 4 ? parseIntArg(argv[4]) : 60;
    const juce::String defaultOutName = argc > 5 ? argv[5] : "klang_render.wav";
    const int filterSubtype = argc > 6 ? parseIntArg(argv[6]) : 2;
    const int modSource = argc > 7 ? parseIntArg(argv[7]) : 0;
    const int modDest = argc > 8 ? parseIntArg(argv[8]) : 0;
    const float modAmount = argc > 9 ? (float)parseDoubleArg(argv[9]) : 0.0f;
    const float ampAttackArg = argc > 10 ? (float)parseDoubleArg(argv[10]) : 0.18f;
    const float filterAttackArg = argc > 11 ? (float)parseDoubleArg(argv[11]) : 0.004f;
    const int retrigger = argc > 12 ? parseIntArg(argv[12]) : 0;
    const int filterTypeArg = argc > 13 ? parseIntArg(argv[13]) : 0;
    const int ladderSubtypeArg = argc > 14 ? parseIntArg(argv[14]) : 0;
    const float driveArg = argc > 15 ? (float)parseDoubleArg(argv[15]) : 0.0f;
    const int chordSize = argc > 16 ? juce::jmax(1, parseIntArg(argv[16])) : 1;
    const float ampReleaseArg = argc > 17 ? (float)parseDoubleArg(argv[17]) : 0.746f;
    const float filterReleaseArg = argc > 18 ? (float)parseDoubleArg(argv[18]) : 0.204f;
    const int voiceCountArg = argc > 19 ? parseIntArg(argv[19]) : 6;
    const int stealModeArg = argc > 20 ? parseIntArg(argv[20]) : 1;
    const int envModeArg = argc > 21 ? parseIntArg(argv[21]) : 0;
    const int sustainArg = argc > 22 ? parseIntArg(argv[22]) : 0;
    const int obxd2SubtypeArg = argc > 23 ? parseIntArg(argv[23]) : 0;
    const int obxd4SubtypeArg = argc > 24 ? parseIntArg(argv[24]) : 3;
    const int filterModeArg = argc > 25 ? parseIntArg(argv[25]) : 0;
    const float filterDecayArg = argc > 26 ? (float)parseDoubleArg(argv[26]) : 0.428f;
    const float filterSustainArg = argc > 27 ? (float)parseDoubleArg(argv[27]) : 0.307f;
    const float velocityToAmpArg = argc > 28 ? (float)parseDoubleArg(argv[28]) : 1.0f;
    const int oscTriggerArg = argc > 29 ? parseIntArg(argv[29]) : 0;
    const int velocityArg = argc > 30 ? parseIntArg(argv[30]) : 100;
    const int shapeArg = argc > 31 ? parseIntArg(argv[31]) : 0;
    const float spreadArg = argc > 32 ? (float)parseDoubleArg(argv[32]) : 0.5f;
    const float lfoToAmpArg = argc > 33 ? (float)parseDoubleArg(argv[33]) : 0.0f;
    const int xpanderSubtypeArg = argc > 34 ? parseIntArg(argv[34]) : 3;
    const int cascadeLpSubtypeArg = argc > 35 ? parseIntArg(argv[35]) : 0;
    const int cascadeSubtypeArg = argc > 36 ? parseIntArg(argv[36]) : 0;

    auto processor = std::make_unique<MacroSixAudioProcessor>();

    if (argc > 1 && juce::String(argv[1]) == "--preset-render")
    {
        const juce::String presetName = argc > 2 ? argv[2] : "Rings.xml";
        const juce::String outName = argc > 3 ? argv[3] : "preset_render.wav";
        const int presetNote = argc > 4 ? parseIntArg(argv[4]) : 60;
        const int presetChord = argc > 5 ? juce::jmax(1, parseIntArg(argv[5])) : 1;

        auto presetFile = juce::File::getCurrentWorkingDirectory().getChildFile(presetName);

        if (!presetFile.existsAsFile())
            presetFile = juce::File(presetName);

        auto xml = juce::XmlDocument::parse(presetFile);

        if (xml == nullptr)
        {
            std::cerr << "Could not read preset " << presetFile.getFullPathName() << "\n";
            return 1;
        }

        auto presetTree = juce::ValueTree::fromXml(*xml);
        processor->loadState(presetTree);

        if (juce::SystemStats::getEnvironmentVariable("KLANG_DUMP_STATE", "0") == "1")
        {
            std::cout << "timbreOrder="
                      << presetTree.getProperty("timbreOrder").toString()
                      << " timbreChild="
                      << presetTree.getChildWithProperty("id", "timbre")
                             .getProperty("value").toString()
                      << "\n";

            for (const char* id : { "shape", "timbre", "color", "harmonics", "morph",
                                    "noise", "filterType", "cutoff", "resonance",
                                    "oscTrigger", "gain", "ampAttack", "ampSustain" })
                std::cout << id << " = "
                          << processor->apvts.getRawParameterValue(id)->load() << "\n";
        }

        processor->setPlayConfigDetails(0, 2, sampleRate, blockSize);
        processor->prepareToPlay(sampleRate, blockSize);

        juce::AudioBuffer<float> buffer(2, blockSize);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, presetNote, (juce::uint8)100), 0);

        for (int i = 1; i < presetChord; ++i)
            midi.addEvent(juce::MidiMessage::noteOn(1, presetNote + i, (juce::uint8)100), 0);

        const auto outFile = juce::File::getCurrentWorkingDirectory().getChildFile(outName);
        outFile.deleteFile();

        juce::WavAudioFormat wavFormat;
        std::unique_ptr<juce::OutputStream> stream(outFile.createOutputStream());

        if (stream == nullptr)
        {
            std::cerr << "Could not create output file\n";
            return 1;
        }

        auto writer = createWavWriter(wavFormat, stream, sampleRate);

        const int totalBlocks = (int)(sampleRate * 2.0 / blockSize);
        const int releaseBlock = (int)(sampleRate * 1.0 / blockSize);
        float peak = 0.0f;
        float rms = 0.0f;
        int rmsBlocks = 0;

        for (int block = 0; block < totalBlocks; ++block)
        {
            if (block == releaseBlock)
            {
                for (int i = 0; i < presetChord; ++i)
                    midi.addEvent(juce::MidiMessage::noteOff(1, presetNote + i), 0);
            }

            buffer.clear();
            processor->processBlock(buffer, midi);
            midi.clear();

            peak = juce::jmax(peak, buffer.getMagnitude(0, 0, blockSize));
            rms += buffer.getRMSLevel(0, 0, blockSize);
            ++rmsBlocks;

            if (writer != nullptr)
                writer->writeFromAudioSampleBuffer(buffer, 0, blockSize);
        }

        if (writer != nullptr)
            writer.reset();

        std::cout << "Wrote " << outFile.getFullPathName() << "\n";
        std::cout << "Peak: " << peak << "\n";
        std::cout << "RMS:  " << rms / (float)juce::jmax(1, rmsBlocks) << "\n";

        return 0;
    }

    //   KLANGRender --lfo-check <preset.xml> <blockSize> <seconds> <out.wav> [note]
    //
    // Loads a preset, holds one note for <seconds> (released 0.5 s before
    // the end) and renders a WAV at the given host block size. Used to
    // A/B the CLAP wrapper's 64-sample sub-block calling pattern against
    // regular blocks: an LFO-driven preset (Feierabend Poly) must show a
    // pulsing RMS envelope in both.
    if (argc > 1 && juce::String(argv[1]) == "--lfo-check")
    {
        const juce::String presetName = argc > 2 ? argv[2] : "Feierabend Poly.xml";
        const int checkBlockSize = argc > 3 ? juce::jmax(1, parseIntArg(argv[3])) : 512;
        const double checkSeconds = argc > 4 ? juce::jmax(0.5, parseDoubleArg(argv[4])) : 6.0;
        const juce::String outName = argc > 5 ? argv[5] : "lfo_check.wav";
        const int checkNote = argc > 6 ? parseIntArg(argv[6]) : 60;

        auto presetFile = juce::File::getCurrentWorkingDirectory().getChildFile(presetName);

        if (!presetFile.existsAsFile())
            presetFile = juce::File(presetName);

        auto xml = juce::XmlDocument::parse(presetFile);

        if (xml == nullptr)
        {
            std::cerr << "Could not read preset " << presetFile.getFullPathName() << "\n";
            return 1;
        }

        processor->loadState(juce::ValueTree::fromXml(*xml));
        processor->setPlayConfigDetails(0, 2, sampleRate, checkBlockSize);
        processor->prepareToPlay(sampleRate, checkBlockSize);

        juce::AudioBuffer<float> buffer(2, checkBlockSize);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, checkNote, (juce::uint8) 100), 0);

        const auto outFile = juce::File::getCurrentWorkingDirectory().getChildFile(outName);
        outFile.deleteFile();
        juce::WavAudioFormat wavFormat;
        std::unique_ptr<juce::OutputStream> stream(outFile.createOutputStream());

        if (stream == nullptr)
        {
            std::cerr << "Could not create output file\n";
            return 1;
        }

        auto writer = createWavWriter(wavFormat, stream, sampleRate);

        const int totalBlocks = (int) (sampleRate * checkSeconds / checkBlockSize);
        const int releaseBlock = (int) (sampleRate * (checkSeconds - 0.5) / checkBlockSize);

        for (int block = 0; block < totalBlocks; ++block)
        {
            if (block == releaseBlock)
                midi.addEvent(juce::MidiMessage::noteOff(1, checkNote), 0);

            buffer.clear();
            processor->processBlock(buffer, midi);
            midi.clear();

            if (writer != nullptr)
                writer->writeFromAudioSampleBuffer(buffer, 0, checkBlockSize);
        }

        writer.reset();
        std::cout << "Wrote " << outFile.getFullPathName() << "\n";
        std::cout << "guards nonFinite=" << processor->getSafetyNonFiniteCount()
                  << " filterReset=" << processor->getSafetyFilterResetCount()
                  << " ceilingHits=" << processor->getSafetyClampCount() << "\n";
        return 0;
    }

    //   KLANGRender --lfo-check-clap <preset.xml> <blockSize> <seconds> <out.wav> [note]
    //
    // Same as --lfo-check, but the note is fed through the CLAP direct
    // event path (handleDirectEvent with a note_id, empty MidiBuffer) the
    // way the CLAP wrapper delivers it in a host. Only meaningful in a
    // KLANG_CLAP_PROTOTYPE build (build-clap/).
    if (argc > 1 && juce::String(argv[1]) == "--lfo-check-clap")
    {
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
        const juce::String presetName = argc > 2 ? argv[2] : "Feierabend Poly.xml";
        const int checkBlockSize = argc > 3 ? juce::jmax(1, parseIntArg(argv[3])) : 64;
        const double checkSeconds = argc > 4 ? juce::jmax(0.5, parseDoubleArg(argv[4])) : 6.0;
        const juce::String outName = argc > 5 ? argv[5] : "lfo_check_clap.wav";
        const int checkNote = argc > 6 ? parseIntArg(argv[6]) : 60;

        auto presetFile = juce::File::getCurrentWorkingDirectory().getChildFile(presetName);

        if (!presetFile.existsAsFile())
            presetFile = juce::File(presetName);

        auto xml = juce::XmlDocument::parse(presetFile);

        if (xml == nullptr)
        {
            std::cerr << "Could not read preset " << presetFile.getFullPathName() << "\n";
            return 1;
        }

        processor->loadState(juce::ValueTree::fromXml(*xml));
        processor->setPlayConfigDetails(0, 2, sampleRate, checkBlockSize);
        processor->prepareToPlay(sampleRate, 512);

        auto sendNoteEvent = [&processor](uint16_t type, int note, double velocity)
        {
            clap_event_note_t event{};
            event.header.type = type;
            event.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
            event.header.time = 0;
            event.header.flags = 0;
            event.note_id = 7;
            event.port_index = 0;
            event.channel = 0;
            event.key = (uint16_t) note;
            event.velocity = velocity;
            processor->handleDirectEvent(&event.header, 0);
        };

        // Optional arg 7 == "absmods": before the note-on, send one
        // PARAM_MOD per CLAP target with amount = the parameter's current
        // normalised value (absolute semantics), simulating a host that
        // initialises per-note modulation state with absolute values.
        const bool absoluteMods = argc > 7 && juce::String(argv[7]) == "absmods";
        // Optional arg 7 == "tap": release the note after 0.4 s instead of
        // holding it, to expose latch/sustain handling differences (a
        // latched preset must keep sounding - and pulsing - afterwards).
        const bool tapMode = argc > 7 && juce::String(argv[7]) == "tap";

        if (absoluteMods)
        {
            static const char* kTargetIds[] = {
                "cutoff", "resonance", "drive",
                "filterAttack", "filterDecay", "filterSustain", "filterRelease",
                "ampAttack", "ampDecay", "ampSustain", "ampRelease",
                "harmonics", "timbre", "color", "morph", "noiseLevel", "noiseTilt",
                "tuning", "fineTuning", "detune", "ampVolume", "pan",
                "lfoRate", "lfoDelay", "lfoFade", "lfoFadeOut",
                "lfo2Rate", "lfo2Delay", "lfo2Fade", "lfo2FadeOut",
                "bendRange", "oscFm", "oscTriggerGate", "envAmpStrength",
                "envFilterStrength", "envAuxStrength", "envAmpTrig",
                "envFilterTrig", "envAuxTrig", "seqNotes", "seqPitch",
                "plaitsDecay", "plaitsLpgColour", "plaitsLevel",
                "plaitsFmAmount", "plaitsTimbreAmount", "plaitsMorphAmount",
                "auxAttack", "auxDecay", "auxSustain", "auxRelease",
                "lfoRound", "lfo2Round", "seqRange", "glideTime", "spread",
                "auxOscLevel",
                "lfo3Rate", "lfo3Delay", "lfo3Fade", "lfo3FadeOut", "lfo3Round"
            };

            for (const auto* id : kTargetIds)
            {
                auto* param = processor->apvts.getParameter(id);

                if (param == nullptr)
                    continue;

                clap_event_param_mod_t modEvent{};
                modEvent.header.type = CLAP_EVENT_PARAM_MOD;
                modEvent.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
                modEvent.header.time = 0;
                modEvent.header.flags = 0;
                modEvent.param_id = (uint32_t) juce::String(id).hashCode();
                modEvent.note_id = 7;
                modEvent.port_index = 0;
                modEvent.channel = 0;
                modEvent.key = (uint16_t) checkNote;
                modEvent.amount = param->getValue();
                processor->handleDirectEvent(&modEvent.header, 0);
            }
        }

        sendNoteEvent(CLAP_EVENT_NOTE_ON, checkNote, 100.0 / 127.0);

        juce::AudioBuffer<float> buffer(2, checkBlockSize);
        juce::MidiBuffer midi;

        const auto outFile = juce::File::getCurrentWorkingDirectory().getChildFile(outName);
        outFile.deleteFile();
        juce::WavAudioFormat wavFormat;
        std::unique_ptr<juce::OutputStream> stream(outFile.createOutputStream());

        if (stream == nullptr)
        {
            std::cerr << "Could not create output file\n";
            return 1;
        }

        auto writer = createWavWriter(wavFormat, stream, sampleRate);

        const int totalBlocks = (int) (sampleRate * checkSeconds / checkBlockSize);
        const int releaseBlock = (int) (sampleRate * (tapMode ? 0.4 : (checkSeconds - 0.5)) / checkBlockSize);

        for (int block = 0; block < totalBlocks; ++block)
        {
            if (block == releaseBlock)
                sendNoteEvent(CLAP_EVENT_NOTE_OFF, checkNote, 0.0);

            buffer.clear();
            processor->processBlock(buffer, midi);

            if (writer != nullptr)
                writer->writeFromAudioSampleBuffer(buffer, 0, checkBlockSize);
        }

        writer.reset();
        std::cout << "Wrote " << outFile.getFullPathName() << "\n";
        return 0;
#else
        std::cerr << "--lfo-check-clap requires a KLANG_CLAP_PROTOTYPE build (build-clap/)\n";
        return 1;
#endif
    }

    //   KLANGRender --idle-render [out.wav] [preset.xml]
    //
    // Idle-bypass reference render: a chord plays for 0.5 s, is released,
    // and after >= 3 s of digital silence (long enough for the master FX
    // idle bypass to engage) the same chord plays again for 0.5 s. The
    // render must stay bit-identical with the idle bypass enabled vs.
    // disabled (KLANG_NO_IDLE_BYPASS), so the re-entry after the bypass
    // is covered by the null test.
    if (argc > 1 && juce::String(argv[1]) == "--idle-render")
    {
        const juce::String outName = argc > 2 ? argv[2] : "idle_render.wav";
        const juce::String presetName = argc > 3 ? argv[3] : "";

        if (presetName.isNotEmpty())
        {
            auto presetFile =
                juce::File::getCurrentWorkingDirectory().getChildFile(presetName);

            if (!presetFile.existsAsFile())
                presetFile = juce::File(presetName);

            auto xml = juce::XmlDocument::parse(presetFile);

            if (xml == nullptr)
            {
                std::cerr << "Could not read preset "
                          << presetFile.getFullPathName() << "\n";
                return 1;
            }

            processor->loadState(juce::ValueTree::fromXml(*xml));
        }

        processor->setPlayConfigDetails(0, 2, sampleRate, blockSize);
        processor->prepareToPlay(sampleRate, blockSize);

        juce::AudioBuffer<float> buffer(2, blockSize);
        juce::MidiBuffer midi;

        auto sendOn = [&midi]()
        {
            for (int i = 0; i < 3; ++i)
                midi.addEvent(
                    juce::MidiMessage::noteOn(1, 60 + 4 * i, (juce::uint8)100),
                    0);
        };

        auto sendOff = [&midi]()
        {
            for (int i = 0; i < 3; ++i)
                midi.addEvent(juce::MidiMessage::noteOff(1, 60 + 4 * i), 0);
        };

        auto secondsToBlocks = [sampleRate, blockSize](double seconds)
        { return (int)(sampleRate * seconds / (double)blockSize); };

        const int totalBlocks = secondsToBlocks(6.5);
        const int firstOffBlock = secondsToBlocks(0.5);
        const int secondOnBlock = secondsToBlocks(5.0);
        const int secondOffBlock = secondsToBlocks(5.5);

        const auto outFile = juce::File::getCurrentWorkingDirectory().getChildFile(outName);
        outFile.deleteFile();

        juce::WavAudioFormat wavFormat;
        std::unique_ptr<juce::OutputStream> stream(outFile.createOutputStream());

        if (stream == nullptr)
        {
            std::cerr << "Could not create output file\n";
            return 1;
        }

        auto writer = createWavWriter(wavFormat, stream, sampleRate);

        sendOn();
        float peak = 0.0f;

        for (int block = 0; block < totalBlocks; ++block)
        {
            if (block == firstOffBlock)
                sendOff();

            if (block == secondOnBlock)
            {
                midi.clear();
                sendOn();
            }

            if (block == secondOffBlock)
            {
                midi.clear();
                sendOff();
            }

            buffer.clear();
            processor->processBlock(buffer, midi);
            midi.clear();

            peak = juce::jmax(peak, buffer.getMagnitude(0, 0, blockSize));

            if (writer != nullptr)
                writer->writeFromAudioSampleBuffer(buffer, 0, blockSize);
        }

        if (writer != nullptr)
            writer.reset();

        std::cout << "Wrote " << outFile.getFullPathName() << "\n";
        std::cout << "Peak: " << peak << "\n";

        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--osc-switch-test")
    {
        processor->setPlayConfigDetails(0, 2, sampleRate, blockSize);
        processor->prepareToPlay(sampleRate, blockSize);

        auto* shape = processor->apvts.getParameter("shape");

        if (shape == nullptr)
            return 1;

        juce::AudioBuffer<float> buffer(2, blockSize);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

        const int totalBlocks = (int)(sampleRate * 2.0 / blockSize);
        float peak = 0.0f;
        bool finite = true;

        for (int block = 0; block < totalBlocks; ++block)
        {
            if (block == totalBlocks / 3)
                shape->setValueNotifyingHost(
                    shape->convertTo0to1((float)modelcatalog::plaitsBase));

            if (block == (totalBlocks * 2) / 3)
                shape->setValueNotifyingHost(shape->convertTo0to1(0.0f));

            buffer.clear();
            processor->processBlock(buffer, midi);
            midi.clear();

            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            {
                const auto* samples = buffer.getReadPointer(ch);

                for (int i = 0; i < buffer.getNumSamples(); ++i)
                    if (! std::isfinite(samples[i]))
                        finite = false;
            }

            peak = juce::jmax(peak, buffer.getMagnitude(0, buffer.getNumSamples()));
        }

        std::cout << "osc-switch peak=" << peak
                  << " finite=" << (finite ? "yes" : "no") << "\n";

        return finite && peak < 10.0f ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-comp-modes")
    {
        int errors = 0;
        auto fail = [&errors](const juce::String& text)
        {
            std::cout << "  - " << text << "\n";
            ++errors;
        };

        if (processor->apvts.getParameter("compMode") != nullptr)
            fail("legacy compMode parameter still present");

        for (const char* id : { "compThrSide", "compRatioSide",
                                "compAttackSide", "compReleaseSide",
                                "compMakeupSide" })
            if (processor->apvts.getParameter(id) != nullptr)
                fail(juce::String("legacy parameter still present: ") + id);

        for (const char* id : { "compAutoGain", "tapeAutoGain" })
            if (processor->apvts.getParameter(id) != nullptr)
                fail(juce::String("Auto Gain should be runtime-only: ") + id);

        struct StereoRender
        {
            std::vector<float> left;
            std::vector<float> right;
            int autoGainWrites = 0;
        };

        const auto render = [](bool compEnabled, bool autoGain,
                               float makeupDb)
        {
            auto proc = std::make_unique<MacroSixAudioProcessor>();
            auto set = [&](const char* id, float value)
            {
                if (auto* param = proc->apvts.getParameter(id))
                    param->setValueNotifyingHost(
                        param->convertTo0to1(value));
            };

            set("masterFxEnabled", 1.0f);
            set("irEnabled", 0.0f);
            set("tapeEnabled", 0.0f);
            set("compEnabled", compEnabled ? 1.0f : 0.0f);
            set("compThrMid", -30.0f);
            set("compRatioMid", 8.0f);
            set("compAttackMid", 1.0f);
            set("compReleaseMid", 100.0f);
            set("compMakeupMid", makeupDb);
            set("gain", 0.0f);
            set("ampVolume", 1.0f);
            set("voiceCount", 2.0f);
            set("unison", 2.0f);
            set("spread", 100.0f);
            set("detune", 15.0f);
            set("shape", 0.0f);
            set("cutoff", 12000.0f);
            set("resonance", 0.0f);
            set("filterType", 0.0f);
            set("filterEnvAmount", 0.0f);
            set("velocityToCutoff", 0.0f);
            set("velocityToAmp", 0.0f);
            set("keytrack", 0.0f);
            set("noiseLevel", 0.0f);
            set("ampAttack", 0.001f);
            set("ampDecay", 0.1f);
            set("ampSustain", 100.0f);
            set("ampRelease", 0.05f);

            for (int m = 1; m <= 10; ++m)
                set(("mod" + juce::String(m) + "Enabled").toRawUTF8(), 0.0f);

            proc->setPlayConfigDetails(0, 2, sampleRate, blockSize);
            proc->prepareToPlay(sampleRate, blockSize);
            proc->setCompressorAutoGain(autoGain);

            juce::AudioBuffer<float> buffer(2, blockSize);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100),
                          0);

            StereoRender result;
            const int blocks = 200;
            result.left.reserve((size_t) blocks * (size_t) blockSize);
            result.right.reserve((size_t) blocks * (size_t) blockSize);

            for (int b = 0; b < blocks; ++b)
            {
                buffer.clear();
                proc->processBlock(buffer, midi);
                midi.clear();

                float autoGainDb = 0.0f;

                if (proc->consumeCompressorAutoGainValue(autoGainDb))
                {
                    if (auto* param =
                            proc->apvts.getParameter("compMakeupMid"))
                        param->setValueNotifyingHost(param->convertTo0to1(
                            juce::jlimit(-12.0f, 24.0f, autoGainDb)));
                    ++result.autoGainWrites;
                }

                for (int i = 0; i < blockSize; ++i)
                {
                    result.left.push_back(buffer.getSample(0, i));
                    result.right.push_back(buffer.getSample(1, i));
                }
            }

            return result;
        };

        const auto dry = render(false, false, 0.0f);
        const auto compManual = render(true, false, 0.0f);
        const auto compAuto = render(true, true, 0.0f);
        const auto compAutoMakeup = render(true, true, 12.0f);

        const size_t start = (size_t) (sampleRate * 1.0);
        const size_t n = dry.left.size();

        auto stereoRms = [start, n](const StereoRender& r)
        {
            double sum = 0.0;

            for (size_t i = start; i < n; ++i)
                sum += (double) r.left[i] * r.left[i]
                       + (double) r.right[i] * r.right[i];

            const size_t count = n > start ? n - start : 1;
            return std::sqrt(sum / (double) (count * 2));
        };

        auto sideRms = [start, n](const StereoRender& r)
        {
            double sum = 0.0;

            for (size_t i = start; i < n; ++i)
            {
                const double d = (double) r.left[i] - r.right[i];
                sum += d * d;
            }

            const size_t count = n > start ? n - start : 1;
            return std::sqrt(sum / (double) count);
        };

        auto diffRms = [start, n](const StereoRender& a, const StereoRender& b)
        {
            double sum = 0.0;

            for (size_t i = start; i < n; ++i)
            {
                const double dl = (double) a.left[i] - b.left[i];
                const double dr = (double) a.right[i] - b.right[i];
                sum += dl * dl + dr * dr;
            }

            const size_t count = n > start ? n - start : 1;
            return std::sqrt(sum / (double) (count * 2));
        };

        auto ratioError = [start, n](const StereoRender& dryRef,
                                     const StereoRender& wet,
                                     double& ref)
        {
            double err = 0.0;
            ref = 0.0;

            for (size_t i = start; i < n; ++i)
            {
                const double dl = dryRef.left[i], dr = dryRef.right[i];
                const double wl = wet.left[i], wr = wet.right[i];
                const double cross = wl * dr - wr * dl;
                err += cross * cross;
                ref += (wl * dr) * (wl * dr) + (wr * dl) * (wr * dl);
            }

            return err;
        };

        const double dryRms = stereoRms(dry);
        const double drySideRms = sideRms(dry);
        const double manualRms = stereoRms(compManual);
        const double autoRms = stereoRms(compAuto);
        double manualRatioRef = 0.0, autoRatioRef = 0.0;
        const double manualRatioErr =
            ratioError(dry, compManual, manualRatioRef);
        const double autoRatioErr = ratioError(dry, compAuto, autoRatioRef);
        const double autoMakeupDiff = diffRms(compAuto, compAutoMakeup);

        std::cout << std::fixed << std::setprecision(8)
                  << "dryRms=" << dryRms << " drySideRms=" << drySideRms
                  << " manualRms=" << manualRms << " autoRms=" << autoRms
                  << " manualRatioErr=" << manualRatioErr
                  << " manualRatioRef=" << manualRatioRef
                  << " autoRatioErr=" << autoRatioErr
                  << " autoRatioRef=" << autoRatioRef
                  << " autoMakeupDiff=" << autoMakeupDiff << "\n";

        if (dryRms < 1.0e-5)
            fail("dry render is silent");

        if (drySideRms < 1.0e-4)
            fail("test source has no stereo content");

        if (! (manualRms < dryRms * 0.95))
            fail("compressor did not reduce level");

        if (! (autoRms > dryRms * 0.85 && autoRms < dryRms * 1.15))
            fail("Auto Gain did not restore the input level");

        if (manualRatioRef > 0.0
            && manualRatioErr / manualRatioRef > 1.0e-6)
            fail("compressor changed the L/R ratio (shared gain expected)");

        if (autoRatioRef > 0.0 && autoRatioErr / autoRatioRef > 1.0e-6)
            fail("Auto Gain changed the L/R ratio (shared gain expected)");

        if (autoMakeupDiff > dryRms * 1.0e-4)
            fail("Auto Gain did not override the Makeup knob");

        if (compAuto.autoGainWrites != 1
            || compAutoMakeup.autoGainWrites != 1)
            fail("Auto Gain did not write exactly one Makeup value");

        std::cout << (errors == 0 ? "comp check OK\n"
                                  : "comp check FAILED\n");
        return errors == 0 ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-tape-autogain")
    {
        int errors = 0;
        auto fail = [&errors](const juce::String& text)
        {
            std::cout << "  - " << text << "\n";
            ++errors;
        };

        struct Render
        {
            std::vector<float> left;
            std::vector<float> right;
            int autoGainWrites = 0;
        };

        const auto render = [](bool tapeEnabled, bool autoGain,
                               float saturation, float outGainDb)
        {
            auto proc = std::make_unique<MacroSixAudioProcessor>();
            auto set = [&](const char* id, float value)
            {
                if (auto* param = proc->apvts.getParameter(id))
                    param->setValueNotifyingHost(
                        param->convertTo0to1(value));
            };

            set("masterFxEnabled", 1.0f);
            set("irEnabled", 0.0f);
            set("compEnabled", 0.0f);
            set("tapeEnabled", tapeEnabled ? 1.0f : 0.0f);
            set("tapeDrive", 0.7f);
            set("tapeSaturation", saturation);
            set("tapeBias", 0.3f);
            set("tapeInGain", 0.0f);
            set("tapeOutGain", outGainDb);
            set("gain", 0.0f);
            set("ampVolume", 1.0f);
            set("voiceCount", 2.0f);
            set("unison", 2.0f);
            set("spread", 100.0f);
            set("detune", 15.0f);
            set("shape", 0.0f);
            set("cutoff", 12000.0f);
            set("resonance", 0.0f);
            set("filterType", 0.0f);
            set("filterEnvAmount", 0.0f);
            set("velocityToCutoff", 0.0f);
            set("velocityToAmp", 0.0f);
            set("keytrack", 0.0f);
            set("noiseLevel", 0.0f);
            set("ampAttack", 0.001f);
            set("ampDecay", 0.1f);
            set("ampSustain", 100.0f);
            set("ampRelease", 0.05f);

            for (int m = 1; m <= 10; ++m)
                set(("mod" + juce::String(m) + "Enabled").toRawUTF8(), 0.0f);

            proc->setPlayConfigDetails(0, 2, sampleRate, blockSize);
            proc->prepareToPlay(sampleRate, blockSize);
            proc->setTapeAutoGain(autoGain);

            juce::AudioBuffer<float> buffer(2, blockSize);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100),
                          0);

            Render result;
            const int blocks = 220;
            result.left.reserve((size_t) blocks * (size_t) blockSize);
            result.right.reserve((size_t) blocks * (size_t) blockSize);

            for (int b = 0; b < blocks; ++b)
            {
                buffer.clear();
                proc->processBlock(buffer, midi);
                midi.clear();

                float autoGainDb = 0.0f;

                if (proc->consumeTapeAutoGainValue(autoGainDb))
                {
                    if (auto* param = proc->apvts.getParameter("tapeOutGain"))
                        param->setValueNotifyingHost(param->convertTo0to1(
                            juce::jlimit(-15.0f, 45.0f, autoGainDb)));
                    ++result.autoGainWrites;
                }

                for (int i = 0; i < blockSize; ++i)
                {
                    result.left.push_back(buffer.getSample(0, i));
                    result.right.push_back(buffer.getSample(1, i));
                }
            }

            return result;
        };

        const auto dry = render(false, false, 0.8f, 15.0f);
        const auto manual = render(true, false, 0.8f, 15.0f);
        const auto autoGain = render(true, true, 0.8f, 15.0f);
        const auto autoGainOtherOut = render(true, true, 0.8f, 0.0f);

        const size_t start = (size_t) (sampleRate * 1.2);
        const size_t n = dry.left.size();

        auto rms = [start, n](const Render& r)
        {
            double sum = 0.0;

            for (size_t i = start; i < n; ++i)
                sum += (double) r.left[i] * r.left[i]
                       + (double) r.right[i] * r.right[i];

            const size_t count = n > start ? n - start : 1;
            return std::sqrt(sum / (double) (count * 2));
        };

        auto diffRms = [start, n](const Render& a, const Render& b)
        {
            double sum = 0.0;

            for (size_t i = start; i < n; ++i)
            {
                const double dl = (double) a.left[i] - b.left[i];
                const double dr = (double) a.right[i] - b.right[i];
                sum += dl * dl + dr * dr;
            }

            const size_t count = n > start ? n - start : 1;
            return std::sqrt(sum / (double) (count * 2));
        };

        const double dryRms = rms(dry);
        const double manualRms = rms(manual);
        const double autoRms = rms(autoGain);
        const double outOverrideDiff = diffRms(autoGain, autoGainOtherOut);

        std::cout << std::fixed << std::setprecision(8)
                  << "tapeDryRms=" << dryRms << " tapeManualRms=" << manualRms
                  << " tapeAutoRms=" << autoRms
                  << " tapeOutOverrideDiff=" << outOverrideDiff << "\n";

        if (dryRms < 1.0e-5)
            fail("dry render is silent");

        if (! (autoRms > dryRms * 0.8 && autoRms < dryRms * 1.25))
            fail("Tape Auto Gain did not restore the input level");

        if (outOverrideDiff > dryRms * 2.0e-3)
            fail("Tape Auto Gain did not override the Output knob");

        if (autoGain.autoGainWrites != 1
            || autoGainOtherOut.autoGainWrites != 1)
            fail("Tape Auto Gain did not write exactly one Output value");

        std::cout << (errors == 0 ? "tape auto gain OK\n"
                                  : "tape auto gain FAILED\n");
        return errors == 0 ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-glide-modes")
    {
        auto setParam = [](MacroSixAudioProcessor& p, const char* id,
                           float value)
        {
            if (auto* param = p.apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };

        auto render = [&](bool always, bool overlap)
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            setParam(*p, "shape", 0.0f);
            setParam(*p, "voiceCount", 1.0f);
            setParam(*p, "unison", 1.0f);
            setParam(*p, "filterMode", 0.0f);
            setParam(*p, "cutoff", 12000.0f);
            setParam(*p, "resonance", 0.0f);
            setParam(*p, "drive", 0.0f);
            setParam(*p, "filterEnvAmount", 0.0f);
            setParam(*p, "velocityToCutoff", 0.0f);
            setParam(*p, "keytrack", 0.0f);
            setParam(*p, "noiseLevel", 0.0f);
            setParam(*p, "ampAttack", 0.001f);
            setParam(*p, "ampDecay", 0.1f);
            setParam(*p, "ampSustain", 100.0f);
            setParam(*p, "ampRelease", 1.0f);
            setParam(*p, "masterFxEnabled", 0.0f);
            setParam(*p, "glide", 1.0f);
            setParam(*p, "glideTime", 0.4f);
            setParam(*p, "glideAlways", always ? 1.0f : 0.0f);

            p->setPlayConfigDetails(0, 2, 48000.0, 256);
            p->prepareToPlay(48000.0, 256);

            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            std::vector<float> out;
            out.reserve(160 * 256);

            for (int block = 0; block < 160; ++block)
            {
                midi.clear();

                if (overlap)
                {
                    if (block == 0)
                        midi.addEvent(juce::MidiMessage::noteOn(
                                          1, 60, (juce::uint8) 100), 0);
                    if (block == 20)
                        midi.addEvent(juce::MidiMessage::noteOn(
                                          1, 72, (juce::uint8) 100), 0);
                    if (block == 120)
                        midi.addEvent(juce::MidiMessage::noteOff(1, 72), 0);
                }
                else
                {
                    if (block == 0)
                        midi.addEvent(juce::MidiMessage::noteOn(
                                          1, 60, (juce::uint8) 100), 0);
                    if (block == 20)
                        midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
                    if (block == 50)
                        midi.addEvent(juce::MidiMessage::noteOn(
                                          1, 72, (juce::uint8) 100), 0);
                    if (block == 130)
                        midi.addEvent(juce::MidiMessage::noteOff(1, 72), 0);
                }

                buffer.clear();
                p->processBlock(buffer, midi);
                const float* left = buffer.getReadPointer(0);
                out.insert(out.end(), left, left + 256);
            }
            return out;
        };

        auto compare = [](const std::vector<float>& a,
                          const std::vector<float>& b, int fromBlock)
        {
            double sum = 0.0, peak = 0.0, ref = 0.0;
            const size_t start = (size_t) fromBlock * 256;
            for (size_t i = start;
                 i < juce::jmin(a.size(), b.size()); ++i)
            {
                const double d = (double) a[i] - (double) b[i];
                sum += d * d;
                peak = juce::jmax(peak, std::abs(d));
                ref += (double) a[i] * (double) a[i];
            }
            const double n = (double) (a.size() > start ? a.size() - start : 1);
            return std::make_pair(std::sqrt(sum / n),
                                  peak / juce::jmax(1.0e-9, std::sqrt(ref / n)));
        };

        const auto detachedPort = render(false, false);
        const auto detachedAlways = render(true, false);
        const auto overlapPort = render(false, true);
        const auto overlapAlways = render(true, true);

        const auto detached =
            compare(detachedPort, detachedAlways, 50);
        const auto overlap = compare(overlapPort, overlapAlways, 20);

        std::cout << "glide detached rms=" << detached.first
                  << " relPeak=" << detached.second
                  << " overlap rms=" << overlap.first
                  << " relPeak=" << overlap.second << "\n";

        const bool ok = detached.second > 0.05 && overlap.second < 0.01;
        std::cout << "glide-modes " << (ok ? "OK" : "FAIL") << "\n";
        return ok ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-default")
    {
        auto value = [&](const char* id)
        {
            return processor->apvts.getRawParameterValue(id)->load();
        };

        std::cout << "filterType=" << value("filterType")
                  << " shape=" << value("shape")
                  << " cutoff=" << value("cutoff") << "\n";

        auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());

        std::cout << "editorFilterType=" << value("filterType")
                  << " editorShape=" << value("shape") << "\n";

        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--filter-graph-probe")
    {
        auto probe = std::make_unique<MacroSixAudioProcessor>();
        auto& state = probe->apvts;

        auto setParam = [&state](const char* id, float v)
        {
            if (auto* param = state.getParameter(id))
            {
                if (auto* choice =
                        dynamic_cast<juce::AudioParameterChoice*>(param))
                    param->setValueNotifyingHost(
                        param->convertTo0to1(
                            (float) juce::jlimit(0, choice->choices.size() - 1,
                                                 (int) std::lround(v))));
                else if (auto* ranged =
                             dynamic_cast<juce::RangedAudioParameter*>(param))
                    param->setValueNotifyingHost(
                        ranged->convertTo0to1(v));
            }
        };

        auto dbAt = [](const std::vector<float>& db, float hz) -> float
        {
            const float t = std::log(hz / 20.0f) / std::log(1000.0f);
            const int i = juce::jlimit(0, (int) db.size() - 1,
                                       (int) std::lround(t * (float) (db.size() - 1)));
            return db[(size_t) i];
        };

        setParam("cutoff", 1000.0f);
        setParam("resonance", 0.5f);
        setParam("drive", 30.0f);

        const char* names[] = {
            "LP K35", "LP Vintage Ladder", "LP OB-Xd 12 dB", "LP OB-Xd 24 dB",
            "LP Diode Ladder", "HP K35", "HP OB-Xd 12 dB", "BP OB-Xd 12 dB",
            "N OB-Xd 12 dB", "Multi Xpander", "LP Cascade 24 dB",
            "HP Cascade 24 dB", "BP Cascade 24 dB", "N Cascade 24 dB",
            "Peak Cascade 24 dB", "AP Cascade 24 dB"
        };

        std::cout << "type / subtype / dB@50 / dB@200 / dB@1k / dB@5k / dB@15k\n";

        for (int type = 0; type < 16; ++type)
        {
            setParam("filterType", (float) type);

            FilterResponseGraph::Measurement m;
            if (! FilterResponseGraph::buildMeasurement(state, m))
                continue;

            const auto curve = FilterResponseGraph::measureCurveDb(m);
            std::cout << type << "\t" << names[type] << "\t"
                      << (int) m.subtype << "\t"
                      << dbAt(curve, 50.0f) << "\t"
                      << dbAt(curve, 200.0f) << "\t"
                      << dbAt(curve, 1000.0f) << "\t"
                      << dbAt(curve, 5000.0f) << "\t"
                      << dbAt(curve, 15000.0f) << "\n";
        }

        std::cout << "\nK35 LP saturation subtypes at 1 kHz, res 0.5, drive 30:\n";
        setParam("filterType", 0.0f);
        for (int sub = 0; sub < 5; ++sub)
        {
            setParam("filterSubtype", (float) sub);
            FilterResponseGraph::Measurement m;
            FilterResponseGraph::buildMeasurement(state, m);
            const auto curve = FilterResponseGraph::measureCurveDb(m);
            std::cout << "sub=" << sub << " @50=" << dbAt(curve, 50.0f)
                      << " @1k=" << dbAt(curve, 1000.0f)
                      << " @2k=" << dbAt(curve, 2000.0f) << "\n";
        }

        std::cout << "\nDrive effect (LP K35 / LP OB-Xd 24 / LP Cascade 24):\n";
        for (int type : { 0, 3, 10 })
        {
            setParam("filterType", (float) type);
            for (int drive : { 0, 50, 100 })
            {
                setParam("drive", (float) drive);
                FilterResponseGraph::Measurement m;
                FilterResponseGraph::buildMeasurement(state, m);
                const auto curve = FilterResponseGraph::measureCurveDb(m);
                std::cout << "type=" << type << " drive=" << drive
                          << " @100=" << dbAt(curve, 100.0f)
                          << " @1k=" << dbAt(curve, 1000.0f)
                          << " @4k=" << dbAt(curve, 4000.0f) << "\n";
            }
        }

        std::cout << "\nHP K35 frequency detail (cut/res/drive):\n";
        setParam("filterType", 5.0f);
        setParam("filterSubtype", 2.0f);
        for (float cut : { 200.0f, 1000.0f, 4000.0f })
        {
            for (float res : { 0.0f, 0.5f, 0.9f })
            {
                for (float drive : { 0.0f, 30.0f, 70.0f })
                {
                    setParam("cutoff", cut);
                    setParam("resonance", res);
                    setParam("drive", drive);
                    FilterResponseGraph::Measurement m;
                    FilterResponseGraph::buildMeasurement(state, m);
                    const auto curve = FilterResponseGraph::measureCurveDb(m);
                    std::cout << "cut=" << (int) cut << " res=" << res
                              << " drive=" << (int) drive;
                    for (float hz : { 50.0f, 200.0f, 500.0f, 1000.0f, 2000.0f,
                                      5000.0f, 10000.0f, 15000.0f, 20000.0f })
                        std::cout << " " << (int) hz << ":" << dbAt(curve, hz);
                    std::cout << "\n";
                }
            }
        }

        return 0;
    }
    if (argc > 1 && juce::String(argv[1]) == "--check-model-defaults")
    {
        auto p = std::make_unique<MacroSixAudioProcessor>();
        // Fresh state: drop the remembered last family models so switching
        // falls back to the family defaults (CSAW / Classic VA).
        p->apvts.state.removeProperty("uiLastBraidsModel", nullptr);
        p->apvts.state.removeProperty("uiLastPlaitsModel", nullptr);

        auto* shape = p->apvts.getParameter("shape");
        const float shapeDefault = shape != nullptr
            ? shape->convertFrom0to1(shape->getDefaultValue())
            : -1.0f;
        auto shapeValue = [&]()
        {
            return (int) p->apvts.getRawParameterValue("shape")->load();
        };
        auto modelName = [&]() -> juce::String
        {
            const char* name = modelcatalog::at(shapeValue()).name;
            return name != nullptr ? juce::String(name) : juce::String();
        };

        const int braidsStart = shapeValue();
        const bool braidsOk = shapeDefault == 0.0f
                              && braidsStart == modelcatalog::firstOf(OscFamily::Braids)
                              && braidsStart == 0
                              && modelName() == "CSAW";

        auto editor = std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());
        editor->setSize(1220, 696);
        editor->resized();

        bool plaitsOk = false;
        bool backOk = false;
        std::function<void(juce::Component&)> triggerFamilySwitch =
            [&](juce::Component& c)
        {
            if (plaitsOk)
                return;

            if (auto* sw = dynamic_cast<SectionTitleSwitch*>(&c))
            {
                if (sw->onSelect != nullptr)
                {
                    sw->onSelect(1);

                    if (shapeValue() == modelcatalog::firstOf(OscFamily::Plaits))
                    {
                        plaitsOk = shapeValue() == modelcatalog::plaitsBase
                                   && modelName() == "Classic VA";
                        sw->onSelect(0);
                        backOk = shapeValue() == modelcatalog::firstOf(OscFamily::Braids)
                                 && shapeValue() == 0
                                 && modelName() == "CSAW";
                        return;
                    }
                }
            }

            for (auto* child : c.getChildren())
                if (child != nullptr)
                    triggerFamilySwitch(*child);
        };
        triggerFamilySwitch(*editor);

        std::cout << "shapeDefault=" << shapeDefault
                  << " fresh=" << modelName()
                  << " braids=" << (braidsOk ? "ok" : "bad")
                  << " plaits=" << (plaitsOk ? "ok" : "bad")
                  << " back=" << (backOk ? "ok" : "bad") << "\n";
        return (braidsOk && plaitsOk && backOk) ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-osc-trim")
    {
        int errors = 0;
        auto check = [&errors](const char* label, bool ok)
        {
            std::cout << label << "=" << (ok ? "ok" : "bad") << "\n";

            if (!ok)
                ++errors;
        };
        auto setParam = [](MacroSixAudioProcessor& p, const char* id, float value)
        {
            if (auto* param = p.apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };
        auto trimValue = [](MacroSixAudioProcessor& p)
        {
            return p.apvts.getRawParameterValue("oscTrim")->load();
        };
        auto shapeValue = [](MacroSixAudioProcessor& p)
        {
            return (int) p.apvts.getRawParameterValue("shape")->load();
        };
        auto approx = [](float a, float b)
        {
            return std::abs(a - b) < 0.05f;
        };
        auto findPreset = [](const char* relative)
        {
            auto file = juce::File::getCurrentWorkingDirectory()
                            .getChildFile(relative);

            if (!file.existsAsFile())
                file = juce::File(relative);

            return file;
        };

        // (a) Fresh state: CSAW with its calibrated trim.
        auto p = std::make_unique<MacroSixAudioProcessor>();
        p->apvts.state.removeProperty("uiLastBraidsModel", nullptr);
        p->apvts.state.removeProperty("uiLastPlaitsModel", nullptr);
        auto editor =
            std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());
        check("fresh_csaw",
              shapeValue(*p) == 0
                  && approx(trimValue(*p), modelcatalog::modelTrimDb(0)));

        auto feenstaub = findPreset("presets/Plaits/Feenstaub.xml");
        auto* macro = dynamic_cast<MacroSixEditor*>(editor.get());

        if (macro == nullptr || !feenstaub.existsAsFile())
        {
            check("editor_and_preset", false);
            return 1;
        }

        auto p2 = std::make_unique<MacroSixAudioProcessor>();
        auto editor2 =
            std::unique_ptr<juce::AudioProcessorEditor>(p2->createEditor());
        auto p3 = std::make_unique<MacroSixAudioProcessor>();
        auto editor3 =
            std::unique_ptr<juce::AudioProcessorEditor>(p3->createEditor());

        auto tempDir =
            juce::File::getSpecialLocation(juce::File::tempDirectory)
                .getChildFile("klang-osc-trim-check");
        tempDir.createDirectory();

        auto baseXml = juce::XmlDocument::parse(feenstaub);
        auto makeTempPreset = [&](const juce::String& name, int shapeIndex,
                                  const char* modelId, bool withTrim,
                                  float trimDb)
        {
            auto state = juce::ValueTree::fromXml(*baseXml);
            int shapeChild = -1;

            for (int i = state.getNumChildren() - 1; i >= 0; --i)
            {
                auto child = state.getChild(i);

                if (child.hasType("PARAM")
                    && child.getProperty("id").toString() == "oscTrim")
                    state.removeChild(i, nullptr);
            }

            for (int i = 0; i < state.getNumChildren(); ++i)
            {
                auto child = state.getChild(i);

                if (child.hasType("PARAM")
                    && child.getProperty("id").toString() == "shape")
                {
                    child.setProperty("value", shapeIndex, nullptr);
                    child.setProperty("modelId", juce::String(modelId), nullptr);
                    shapeChild = i;
                    break;
                }
            }

            if (withTrim && shapeChild >= 0)
            {
                juce::ValueTree trimChild("PARAM");
                trimChild.setProperty("id", "oscTrim", nullptr);
                trimChild.setProperty("value", trimDb, nullptr);
                state.addChild(trimChild, shapeChild + 1, nullptr);
            }

            auto file = tempDir.getChildFile(name);
            file.deleteFile();
            auto xmlOut = state.createXml();

            if (xmlOut != nullptr)
                xmlOut->writeTo(file);

            return file;
        };

        auto withTrimFile = makeTempPreset(
            "with-trim.xml", 53, "plaits/harmonic", true, -2.3f);
        auto acidNoTrimFile = makeTempPreset(
            "acid-no-trim.xml", 102, "plaits/plaits-palette/acid", false, 0.0f);
        auto savedFile = tempDir.getChildFile("saved-trim.xml");
        juce::MemoryBlock restoredState;

        std::vector<std::function<void()>> steps;

        // (b) Acid (global 102) picks up its calibrated trim.
        steps.push_back([&] { setParam(*p, "shape", 102.0f); });
        steps.push_back([&]
        {
            check("acid_calibration",
                  shapeValue(*p) == 102
                      && approx(trimValue(*p), modelcatalog::modelTrimDb(102)));
            setParam(*p, "oscTrim", 5.5f);
        });
        // (c) Manual trim is remembered per model in this session.
        steps.push_back([&] { setParam(*p, "shape", 107.0f); });
        steps.push_back([&]
        {
            check("string_stereo_calibration",
                  shapeValue(*p) == 107
                      && approx(trimValue(*p), modelcatalog::modelTrimDb(107)));
            setParam(*p, "shape", 102.0f);
        });
        steps.push_back([&]
        {
            check("acid_memory", approx(trimValue(*p), 5.5f));
            setParam(*p, "shape", 47.0f);
        });
        steps.push_back([&]
        {
            check("sam1_calibration",
                  shapeValue(*p) == 47
                      && approx(trimValue(*p), modelcatalog::modelTrimDb(47)));

            // (d) Feenstaub has no oscTrim: Harmonic (53) gets its calibration.
            macro->loadPresetFromFile(feenstaub);
            check("feenstaub_calibration",
                  shapeValue(*p) == 53
                      && approx(trimValue(*p), modelcatalog::modelTrimDb(53)));

            macro->loadPresetFromFile(withTrimFile);
            check("preset_stored_trim",
                  shapeValue(*p) == 53 && approx(trimValue(*p), -2.3f));

            macro->loadPresetFromFile(feenstaub);
            check("preset_resets_memory",
                  shapeValue(*p) == 53
                      && approx(trimValue(*p), modelcatalog::modelTrimDb(53)));

            macro->loadPresetFromFile(acidNoTrimFile);
            check("preset_missing_trim_resets_memory",
                  shapeValue(*p) == 102
                      && approx(trimValue(*p), modelcatalog::modelTrimDb(102)));
            setParam(*p, "shape", 47.0f);
        });
        steps.push_back([&] { setParam(*p, "shape", 102.0f); });
        steps.push_back([&]
        {
            check("preset_memory_overwritten",
                  approx(trimValue(*p), modelcatalog::modelTrimDb(102)));

            // Preset saver writes the absolute trim value of the knob.
            setParam(*p, "oscTrim", 5.5f);
        });
        steps.push_back([&]
        {
            savedFile.deleteFile();
            macro->savePresetToFile(savedFile);
            float savedTrim = 999.0f;

            if (auto xml = juce::XmlDocument::parse(savedFile))
            {
                for (auto* child : xml->getChildIterator())
                    if (child->hasTagName("PARAM")
                        && child->getStringAttribute("id") == "oscTrim")
                        savedTrim = (float) child->getDoubleAttribute("value");
            }

            check("preset_save_writes_oscTrim", approx(savedTrim, 5.5f));

            // Host state restore: stored oscTrim wins over calibration.
            setParam(*p, "shape", 107.0f);
            setParam(*p, "oscTrim", 4.2f);
            p->apvts.copyState();
            p->getStateInformation(restoredState);
            setParam(*p3, "shape", 102.0f);
        });
        steps.push_back([&]
        {
            p2->setStateInformation(restoredState.getData(),
                                    (int) restoredState.getSize());
            p3->setStateInformation(restoredState.getData(),
                                    (int) restoredState.getSize());
        });
        steps.push_back([&]
        {
            check("state_restore_stored_trim",
                  shapeValue(*p2) == 107 && approx(trimValue(*p2), 4.2f));
            check("state_restore_into_open_editor",
                  shapeValue(*p3) == 107 && approx(trimValue(*p3), 4.2f));
        });

        size_t nextStep = 0;
        std::function<void()> runNext = [&]
        {
            if (nextStep >= steps.size())
            {
                juce::MessageManager::getInstance()->stopDispatchLoop();
                return;
            }

            steps[nextStep++]();
            juce::Timer::callAfterDelay(220, [&runNext] { runNext(); });
        };

        juce::Timer::callAfterDelay(220, [&runNext] { runNext(); });
        juce::MessageManager::getInstance()->runDispatchLoop();

        tempDir.deleteRecursively();
        std::cout << "oscTrim check " << (errors == 0 ? "ok" : "bad") << "\n";
        return errors == 0 ? 0 : 1;
    }
    if (argc > 1 && juce::String(argv[1]) == "--check-string-stereo")
    {
        auto setParam = [](MacroSixAudioProcessor& p, const char* id, float value)
        {
            if (auto* param = p.apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };

        struct Result
        {
            double rmsLeft = 0.0;
            double rmsRight = 0.0;
            double correlation = 0.0;
            double maxDiff = 0.0;
        };

        auto render = [&](int model) -> Result
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            setParam(*p, "shape", (float) model);
            setParam(*p, "cutoff", 12000.0f);
            setParam(*p, "resonance", 0.0f);
            setParam(*p, "drive", 0.0f);
            setParam(*p, "filterEnvAmount", 0.0f);
            setParam(*p, "velocityToCutoff", 0.0f);
            setParam(*p, "velocityToAmp", 0.0f);
            setParam(*p, "keytrack", 0.0f);
            setParam(*p, "noiseLevel", 0.0f);
            setParam(*p, "harmonics", 0.0f);
            setParam(*p, "timbre", 0.0f);
            setParam(*p, "morph", 1.0f);
            setParam(*p, "color", 0.5f);
            setParam(*p, "ampAttack", 0.001f);
            setParam(*p, "ampDecay", 0.1f);
            setParam(*p, "ampSustain", 100.0f);
            setParam(*p, "ampRelease", 0.02f);
            setParam(*p, "masterFxEnabled", 0.0f);
            setParam(*p, "voiceCount", 1.0f);
            setParam(*p, "unison", 1.0f);
            setParam(*p, "spread", 0.0f);
            setParam(*p, "pan", 0.0f);
            setParam(*p, "auxOscLevel", 0.0f);

            p->setPlayConfigDetails(0, 2, 48000.0, 256);
            p->prepareToPlay(48000.0, 256);

            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            double sumL2 = 0.0, sumR2 = 0.0, sumLR = 0.0;
            double maxDiff = 0.0;
            long long count = 0;
            for (int block = 0; block < 24; ++block)
            {
                midi.clear();
                if (block == 0 || block == 6 || block == 12)
                    midi.addEvent(juce::MidiMessage::noteOn(
                        1, 60 + (block % 3), (juce::uint8) 100), 0);
                if (block == 3 || block == 9 || block == 15)
                    midi.addEvent(juce::MidiMessage::noteOff(
                        1, 60 + (block % 3)), 0);
                buffer.clear();
                p->processBlock(buffer, midi);

                if (block < 13)
                    continue;

                const float* l = buffer.getReadPointer(0);
                const float* r = buffer.getReadPointer(1);
                for (int i = 0; i < 256; ++i)
                {
                    sumL2 += (double) l[i] * l[i];
                    sumR2 += (double) r[i] * r[i];
                    sumLR += (double) l[i] * r[i];
                    maxDiff = std::max(maxDiff, std::abs((double) l[i] - r[i]));
                    ++count;
                }
            }

            Result result;
            result.rmsLeft = count > 0 ? std::sqrt(sumL2 / (double) count) : 0.0;
            result.rmsRight = count > 0 ? std::sqrt(sumR2 / (double) count) : 0.0;
            result.correlation = (sumL2 > 0.0 && sumR2 > 0.0)
                ? sumLR / std::sqrt(sumL2 * sumR2) : 0.0;
            result.maxDiff = maxDiff;
            return result;
        };

        const auto mono = render(modelcatalog::plaitsBase + 11);
        const auto stereo = render(modelcatalog::plaitsBase + 58);
        const bool monoOk = mono.rmsLeft > 1.0e-5 && mono.maxDiff < 1.0e-6;
        const bool stereoOk = stereo.rmsLeft > 1.0e-5 && stereo.rmsRight > 1.0e-5
                              && stereo.maxDiff > 1.0e-4;
        const bool catalogOk =
            !modelcatalog::isNativeStereoModel(modelcatalog::plaitsBase + 11)
            && modelcatalog::isNativeStereoModel(modelcatalog::plaitsBase + 58)
            && modelcatalog::hasAuxOscillator(modelcatalog::plaitsBase + 11)
            && !modelcatalog::hasAuxOscillator(modelcatalog::plaitsBase + 58);

        std::cout << "String mono rmsL=" << mono.rmsLeft
                  << " maxDiffLR=" << mono.maxDiff
                  << " result=" << (monoOk ? "ok" : "bad") << "\n";
        std::cout << "String stereo rmsL=" << stereo.rmsLeft
                  << " rmsR=" << stereo.rmsRight
                  << " corr=" << stereo.correlation
                  << " maxDiffLR=" << stereo.maxDiff
                  << " result=" << (stereoOk ? "ok" : "bad") << "\n";
        std::cout << "String catalog stereo/aux="
                  << (catalogOk ? "ok" : "bad") << "\n";
        return (monoOk && stereoOk && catalogOk) ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-ir")
    {
        auto* irParam = dynamic_cast<juce::AudioParameterChoice*>(
            processor->apvts.getParameter("irModel"));

        if (irParam == nullptr)
        {
            std::cout << "irModel missing\n";
            return 1;
        }

        const auto expectedNames = klangir::presetNames();
        bool namesOk = irParam->choices == expectedNames;
        bool defaultOk = irParam->getIndex() == klangir::defaultPresetIndex;
        std::cout << "irModel choices=" << irParam->choices.joinIntoString("|")
                  << " default=" << irParam->getIndex() << "\n";

        const auto render = [](int irIndex, float irMix)
        {
            auto proc = std::make_unique<MacroSixAudioProcessor>();
            auto set = [&](const char* id, float value)
            {
                if (auto* param = proc->apvts.getParameter(id))
                    param->setValueNotifyingHost(param->convertTo0to1(value));
            };

            set("masterFxEnabled", 1.0f);
            set("irEnabled", 1.0f);
            set("compEnabled", 0.0f);
            set("tapeEnabled", 0.0f);
            set("compRatioMid", 1.0f);
            set("irModel", (float) irIndex);
            set("irMix", irMix);
            set("irPreDelay", 0.0f);
            set("irLowCut", 20.0f);
            set("gain", 0.0f);
            set("voiceCount", 1.0f);
            set("unison", 1.0f);
            set("ampAttack", 0.005f);
            set("ampDecay", 0.05f);
            set("ampSustain", 100.0f);
            set("ampRelease", 0.05f);

            for (int m = 1; m <= 10; ++m)
                set(("mod" + juce::String(m) + "Enabled").toRawUTF8(), 0.0f);

            proc->prepareToPlay(48000.0, 512);

            juce::AudioBuffer<float> buffer(2, 512);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100),
                          0);

            std::vector<float> samples;
            samples.reserve(512 * 32);

            for (int b = 0; b < 32; ++b)
            {
                buffer.clear();
                proc->processBlock(buffer, midi);
                midi.clear();

                for (int i = 0; i < 512; ++i)
                    samples.push_back(buffer.getSample(0, i));
            }

            return samples;
        };

        const auto rms = [](const std::vector<float>& v)
        {
            double sum = 0.0;

            for (float s : v)
                sum += (double) s * (double) s;

            return std::sqrt(sum / (double) juce::jmax<size_t>(1, v.size()));
        };

        const auto diffRms = [](const std::vector<float>& a,
                                const std::vector<float>& b)
        {
            double sum = 0.0;
            const size_t n = juce::jmin(a.size(), b.size());

            for (size_t i = 0; i < n; ++i)
            {
                const double d = (double) a[i] - (double) b[i];
                sum += d * d;
            }

            return std::sqrt(sum / (double) juce::jmax<size_t>(1, n));
        };

        const auto dry = render(klangir::defaultPresetIndex, 0.0f);
        const double dryRms = rms(dry);
        std::vector<std::vector<float>> wet;

        bool resourcesOk = dryRms > 1.0e-5;
        std::cout << std::fixed << std::setprecision(6)
                  << "dry rms=" << dryRms << "\n";

        for (int ir = 0; ir < klangir::presetCount; ++ir)
        {
            wet.push_back(render(ir, 25.0f));
            const double wetRms = rms(wet.back());
            const double d = diffRms(dry, wet.back());
            const bool ok = wetRms > 1.0e-5 && d > dryRms * 0.01;
            resourcesOk = resourcesOk && ok;

            std::cout << "ir " << ir << " "
                      << expectedNames[ir].toStdString()
                      << " rms=" << wetRms << " diffFromDry=" << d << " "
                      << (ok ? "ok" : "bad") << "\n";
        }

        bool distinctOk = true;

        for (int a = 0; a < klangir::presetCount; ++a)
            for (int b = a + 1; b < klangir::presetCount; ++b)
            {
                const double d = diffRms(wet[(size_t) a], wet[(size_t) b]);
                const bool ok = d > dryRms * 0.005;
                distinctOk = distinctOk && ok;

                std::cout << "diff " << a << "/" << b << "=" << d << " "
                          << (ok ? "ok" : "bad") << "\n";
            }

        // The selection is an APVTS parameter, so it must survive a host
        // state save/restore round trip.
        auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
            processor->apvts.getParameter("irModel"));
        choice->setValueNotifyingHost(choice->convertTo0to1(1.0f));

        // copyState() flushes pending parameter changes into the ValueTree,
        // like the APVTS timer does on the message thread in the real plugin.
        processor->apvts.copyState();

        juce::MemoryBlock state;
        processor->getStateInformation(state);

        auto restored = std::make_unique<MacroSixAudioProcessor>();
        restored->setStateInformation(state.getData(), (int) state.getSize());
        auto* restoredChoice = dynamic_cast<juce::AudioParameterChoice*>(
            restored->apvts.getParameter("irModel"));
        const int restoredIndex =
            restoredChoice != nullptr ? restoredChoice->getIndex() : -1;
        const bool stateOk = restoredIndex == 1;
        std::cout << "state irModel=" << restoredIndex << " "
                  << (stateOk ? "ok" : "bad") << "\n";

        const bool allOk =
            namesOk && defaultOk && resourcesOk && distinctOk && stateOk;

        std::cout << "ir check " << (allOk ? "ok" : "bad") << "\n";
        return allOk ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-bipolar")
    {
        auto makeState = [&](float harmonics, float morph, float timbre,
                             bool withMarker)
        {
            auto state = processor->apvts.copyState();

            for (auto child : state)
            {
                const auto id = child.getProperty("id").toString();

                if (id == "harmonics" || id == "morph" || id == "timbre")
                {
                    const float value = id == "harmonics" ? harmonics
                                        : id == "morph"   ? morph
                                                          : timbre;
                    child.setProperty("value", value, nullptr);
                }
            }

            if (withMarker)
            {
                state.setProperty("harmonicsOrder", 2, nullptr);
                state.setProperty("timbreOrder", 2, nullptr);
            }
            else
            {
                state.removeProperty("harmonicsOrder", nullptr);
                state.removeProperty("timbreOrder", nullptr);
            }

            state.removeProperty("bipolarDefaultsFixed", nullptr);

            return state;
        };

        processor->loadState(makeState(0.5f, 0.25f, 0.75f, false));
        std::cout << "legacy harmonics="
                  << processor->apvts.getRawParameterValue("harmonics")->load()
                  << " morph="
                  << processor->apvts.getRawParameterValue("morph")->load()
                  << " timbre="
                  << processor->apvts.getRawParameterValue("timbre")->load()
                  << " order="
                  << (int)processor->apvts.state.getProperty("harmonicsOrder", 0)
                  << "\n";

        processor->loadState(makeState(0.0f, -0.5f, -0.25f, true));
        std::cout << "current harmonics="
                  << processor->apvts.getRawParameterValue("harmonics")->load()
                  << " morph="
                  << processor->apvts.getRawParameterValue("morph")->load()
                  << " timbre="
                  << processor->apvts.getRawParameterValue("timbre")->load()
                  << "\n";

        processor->loadState(makeState(-1.0f, -1.0f, -0.99f, true));
        std::cout << "repaired harmonics="
                  << processor->apvts.getRawParameterValue("harmonics")->load()
                  << " morph="
                  << processor->apvts.getRawParameterValue("morph")->load()
                  << " timbre="
                  << processor->apvts.getRawParameterValue("timbre")->load()
                  << "\n";

        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-fullscreen")
    {
        auto editor =
            std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());
        editor->setSize(1220, 696);
        editor->resized();
        editor->setVisible(true);

        // The Size button is gone: a double click on the empty title bar
        // toggles fullscreen instead.
        MacroSixContent* titleBar = nullptr;
        std::function<void(juce::Component&)> walk = [&](juce::Component& c)
        {
            for (auto* child : c.getChildren())
            {
                if (child == nullptr)
                    continue;

                if (auto* content = dynamic_cast<MacroSixContent*>(child))
                    titleBar = content;

                walk(*child);
            }
        };
        walk(*editor);

        const int beforeWidth = editor->getWidth();
        const int beforeHeight = editor->getHeight();

        auto doubleClickTitleBar = [&]
        {
            if (titleBar == nullptr)
                return;

            const juce::Point<float> pos(40.0f, 20.0f);
            const juce::Time now = juce::Time::getCurrentTime();
            const juce::MouseEvent e(
                juce::Desktop::getInstance().getMainMouseSource(), pos,
                juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f,
                0.0f, titleBar, titleBar, now, pos, now, 2, false);
            titleBar->mouseDoubleClick(e);
        };

        doubleClickTitleBar();

        std::cout << "before=" << beforeWidth << "x" << beforeHeight
                  << " full=" << editor->getWidth() << "x"
                  << editor->getHeight() << "\n";

        doubleClickTitleBar();

        std::cout << "restored=" << editor->getWidth() << "x"
                  << editor->getHeight() << "\n";

        return 0;
    }
    if (argc > 1 && juce::String(argv[1]) == "--check-latch")
    {
        auto setParam = [&](const char* id, float value)
        {
            if (auto* p = processor->apvts.getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(value));
        };

        setParam("latch", 1.0f);
        setParam("ampSustain", 1.0f);
        setParam("filterSustain", 1.0f);
        setParam("ampRelease", 0.05f);
        setParam("filterRelease", 0.05f);

        processor->prepareToPlay(48000.0, 512);

        juce::AudioBuffer<float> buffer(2, 512);
        juce::MidiBuffer midi;

        auto renderBlocks = [&](int blocks, int note, bool noteOn, bool noteOff)
        {
            for (int b = 0; b < blocks; ++b)
            {
                buffer.clear();

                if (b == 0)
                {
                    if (noteOn)
                        midi.addEvent(juce::MidiMessage::noteOn(1, note, (juce::uint8)100), 0);

                    if (noteOff)
                        midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
                }

                processor->processBlock(buffer, midi);
                midi.clear();
            }
        };

        renderBlocks(20, 60, true, false);
        renderBlocks(40, 60, false, true);

        float sustained = 0.0f;
        for (int b = 0; b < 10; ++b)
        {
            buffer.clear();
            processor->processBlock(buffer, midi);
            midi.clear();
            sustained += buffer.getRMSLevel(0, 0, 512);
        }
        sustained /= 10.0f;

        processor->killLatchedNotes();
        renderBlocks(40, 60, false, false);

        float killed = 0.0f;
        for (int b = 0; b < 10; ++b)
        {
            buffer.clear();
            processor->processBlock(buffer, midi);
            midi.clear();
            killed += buffer.getRMSLevel(0, 0, 512);
        }
        killed /= 10.0f;

        std::cout << "latched=" << sustained << " killed=" << killed << "\n";
        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-free-lfo")
    {
        auto setParam = [](MacroSixAudioProcessor& p, const char* id, float value)
        {
            if (auto* param = p.apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };

        auto makeProcessor = [&](float lfoFree, float modAmount, float lfoShape)
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            setParam(*p, "shape", 0.0f);
            setParam(*p, "timbre", 0.0f);
            setParam(*p, "color", 0.0f);
            setParam(*p, "cutoff", 12000.0f);
            setParam(*p, "resonance", 0.0f);
            setParam(*p, "filterEnvAmount", 0.0f);
            setParam(*p, "velocityToCutoff", 0.0f);
            setParam(*p, "velocityToAmp", 0.0f);
            setParam(*p, "keytrack", 0.0f);
            setParam(*p, "ampAttack", 0.001f);
            setParam(*p, "ampDecay", 0.1f);
            setParam(*p, "ampSustain", 100.0f);
            setParam(*p, "ampRelease", 0.05f);
            setParam(*p, "masterFxEnabled", 0.0f);
            setParam(*p, "voiceCount", 8.0f);
            setParam(*p, "unison", 1.0f);
            setParam(*p, "spread", 0.0f);
            setParam(*p, "oscTrigger", 1.0f);
            setParam(*p, "lfoShape", lfoShape);
            setParam(*p, "lfoRate", 1.0f);
            setParam(*p, "lfoSync", 0.0f);
            setParam(*p, "lfoFree", lfoFree);
            setParam(*p, "lfoMode", 0.0f);
            setParam(*p, "lfoDelay", 0.0f);
            setParam(*p, "lfoFade", 0.0f);
            setParam(*p, "lfoFadeOut", 0.0f);
            setParam(*p, "mod1Source", 5.0f); // LFO/LFO1
            setParam(*p, "mod1Dest", 39.0f);  // Amp/Pan
            setParam(*p, "mod1Amount", modAmount);
            setParam(*p, "mod1Enabled", 1.0f);
            p->setPlayConfigDetails(0, 2, 48000.0, 256);
            p->prepareToPlay(48000.0, 256);
            return p;
        };

        // A free-running poly LFO must keep its phase across notes. A pulse
        // LFO holds its pan value inside a half cycle, so two notes on
        // different voices with the same free phase have identical pan and
        // their stereo output stays perfectly correlated inside that window.
        auto panCorrelation = [](MacroSixAudioProcessor& p)
        {
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            double sumLR = 0.0;
            double sumLL = 0.0;
            double sumRR = 0.0;

            for (int block = 0; block < 105; ++block)
            {
                midi.clear();

                if (block == 0)
                    midi.addEvent(
                        juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0);

                if (block == 10)
                    midi.addEvent(
                        juce::MidiMessage::noteOn(1, 67, (juce::uint8) 100), 0);

                buffer.clear();
                p.processBlock(buffer, midi);

                if (block < 94 || block >= 100)
                    continue;

                const float* left = buffer.getReadPointer(0);
                const float* right = buffer.getReadPointer(1);

                for (int i = 0; i < 256; ++i)
                {
                    sumLR += (double) left[i] * right[i];
                    sumLL += (double) left[i] * left[i];
                    sumRR += (double) right[i] * right[i];
                }
            }

            if (sumLL <= 0.0 || sumRR <= 0.0)
                return 0.0;

            return sumLR / std::sqrt(sumLL * sumRR);
        };

        auto baselineProcessor = makeProcessor(1.0f, 0.0f, 0.0f);
        auto freeProcessor = makeProcessor(1.0f, 60.0f, 3.0f);
        auto triggeredProcessor = makeProcessor(0.0f, 60.0f, 3.0f);
        const double baselineCorrelation = panCorrelation(*baselineProcessor);
        const double freeCorrelation = panCorrelation(*freeProcessor);
        const double triggeredCorrelation = panCorrelation(*triggeredProcessor);
        const bool ok = baselineCorrelation > 0.999
                        && freeCorrelation > 0.999
                        && triggeredCorrelation < 0.99;
        std::cout << "baselinePanCorrelation=" << baselineCorrelation
                  << " freePolyPanCorrelation=" << freeCorrelation
                  << " triggeredPolyPanCorrelation=" << triggeredCorrelation
                  << " result=" << (ok ? "ok" : "bad") << "\n";
        return ok ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-noise-params")
    {
        auto approx = [](float a, float b)
        {
            return std::abs(a - b) < 0.002f;
        };
        auto p = std::make_unique<MacroSixAudioProcessor>();
        auto* noiseLevel = p->apvts.getParameter("noiseLevel");
        auto* noiseTilt = p->apvts.getParameter("noiseTilt");
        bool ok = noiseLevel != nullptr && noiseTilt != nullptr;
        float levelQuarter = 0.0f, tiltMin = 0.0f, tiltMid = 0.0f, tiltMax = 0.0f;
        float tiltFromHalf = 0.0f, levelFromText = 0.0f;
        juce::String tiltMinText, tiltMidText, tiltMaxText;

        if (ok)
        {
            const auto lr = noiseLevel->getNormalisableRange();
            const auto tr = noiseTilt->getNormalisableRange();
            ok = approx(lr.start, 0.0f) && approx(lr.end, 1.0f)
                 && approx(lr.skew, 1.0f)
                 && approx(tr.start, 0.5f) && approx(tr.end, 1.0f)
                 && approx(tr.skew, 1.0f);
            levelQuarter = noiseLevel->convertFrom0to1(0.25f);
            tiltMin = noiseTilt->convertFrom0to1(0.0f);
            tiltMid = noiseTilt->convertFrom0to1(0.5f);
            tiltMax = noiseTilt->convertFrom0to1(1.0f);
            tiltMinText = noiseTilt->getText(0.0f, 0);
            tiltMidText = noiseTilt->getText(0.5f, 0);
            tiltMaxText = noiseTilt->getText(1.0f, 0);
            tiltFromHalf = noiseTilt->getValueForText("0.5");
            levelFromText = noiseLevel->getValueForText("0.25");
            ok = ok && approx(levelQuarter, 0.25f)
                 && approx(tiltMin, 0.5f) && approx(tiltMid, 0.75f)
                 && approx(tiltMax, 1.0f)
                 && tiltMinText == "0.000" && tiltMidText == "0.500"
                 && tiltMaxText == "1.000"
                 && approx(tiltFromHalf, 0.5f)
                 && approx(levelFromText, 0.25f);
        }

        // Colour and filter-shape choice parameters (defaults keep the old
        // white + lowpass sound bit-exactly).
        juce::StringArray colorNames;
        juce::StringArray modeNames;
        int colorDefault = -1;
        int modeDefault = -1;

        if (auto* color = dynamic_cast<juce::AudioParameterChoice*>(
                p->apvts.getParameter("noiseColor")))
        {
            colorNames = color->choices;
            colorDefault = color->getIndex();
        }

        if (auto* mode = dynamic_cast<juce::AudioParameterChoice*>(
                p->apvts.getParameter("noiseFilterMode")))
        {
            modeNames = mode->choices;
            modeDefault = mode->getIndex();
        }

        ok = ok
             && colorNames == juce::StringArray{ "White Noise", "Pink Noise",
                                                 "Brown Noise" }
             && modeNames == juce::StringArray{ "LP FILTER", "BP FILTER",
                                                "HP FILTER" }
             && colorDefault == 0 && modeDefault == 0;

        // Audio checks: render the same note with and without noise under a
        // fixed seed and subtract the oscillator bed. Every colour/filter
        // combination must stay finite and clearly audible, and colours and
        // filter shapes must produce different noise signals.
        const auto oldSeed = juce::SystemStats::getEnvironmentVariable(
            "KLANG_RANDOM_SEED", {});
#if defined(_WIN32)
        _putenv_s("KLANG_RANDOM_SEED", "20260101");
#else
        setenv("KLANG_RANDOM_SEED", "20260101", 1);
#endif

        auto setParam = [](MacroSixAudioProcessor& proc, const char* id,
                           float value)
        {
            if (auto* param = proc.apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };

        auto buildNoiseProcessor = [&](float noiseLevel, int color, int mode)
        {
            auto proc = std::make_unique<MacroSixAudioProcessor>();
            setParam(*proc, "shape", 0.0f);
            setParam(*proc, "timbre", 0.0f);
            setParam(*proc, "color", 0.0f);
            setParam(*proc, "cutoff", 20000.0f);
            setParam(*proc, "resonance", 0.0f);
            setParam(*proc, "drive", 0.0f);
            setParam(*proc, "filterEnvAmount", 0.0f);
            setParam(*proc, "velocityToCutoff", 0.0f);
            setParam(*proc, "velocityToAmp", 0.0f);
            setParam(*proc, "keytrack", 0.0f);
            setParam(*proc, "noiseLevel", noiseLevel);
            setParam(*proc, "noiseTilt", 0.70f);
            setParam(*proc, "noiseColor", (float) color);
            setParam(*proc, "noiseFilterMode", (float) mode);
            setParam(*proc, "ampAttack", 0.001f);
            setParam(*proc, "ampDecay", 0.1f);
            setParam(*proc, "ampSustain", 100.0f);
            setParam(*proc, "ampRelease", 0.02f);
            setParam(*proc, "lfoAmount", 0.0f);
            setParam(*proc, "lfo2Amount", 0.0f);
            setParam(*proc, "lfo3Amount", 0.0f);
            setParam(*proc, "lfoToAmp", 0.0f);
            setParam(*proc, "lfo2ToAmp", 0.0f);
            setParam(*proc, "lfo3ToAmp", 0.0f);
            setParam(*proc, "masterFxEnabled", 0.0f);
            setParam(*proc, "voiceCount", 1.0f);
            setParam(*proc, "unison", 1.0f);
            setParam(*proc, "spread", 0.0f);
            setParam(*proc, "detune", 0.0f);
            setParam(*proc, "oscTrigger", 1.0f);
            proc->setPlayConfigDetails(0, 2, 48000.0, 256);
            proc->prepareToPlay(48000.0, 256);
            return proc;
        };

        auto noiseDiffRms = [&](int color, int mode)
        {
            auto base = buildNoiseProcessor(0.0f, color, mode);
            auto test = buildNoiseProcessor(1.0f, color, mode);
            juce::AudioBuffer<float> baseBuffer(2, 256);
            juce::AudioBuffer<float> testBuffer(2, 256);
            juce::MidiBuffer baseMidi;
            juce::MidiBuffer testMidi;
            double sum = 0.0;
            int count = 0;

            for (int block = 0; block < 24; ++block)
            {
                baseMidi.clear();
                testMidi.clear();
                baseBuffer.clear();
                testBuffer.clear();

                if (block == 0)
                {
                    baseMidi.addEvent(
                        juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100),
                        0);
                    testMidi.addEvent(
                        juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100),
                        0);
                }

                base->processBlock(baseBuffer, baseMidi);
                test->processBlock(testBuffer, testMidi);

                if (block >= 2)
                {
                    for (int i = 0; i < 256; ++i)
                    {
                        const float d = testBuffer.getSample(0, i)
                                        - baseBuffer.getSample(0, i);

                        if (! std::isfinite(d))
                            return -1.0;

                        sum += (double) d * (double) d;
                        ++count;
                    }
                }
            }

            return count > 0 ? std::sqrt(sum / (double) count) : 0.0;
        };

        double noiseRms[3][3] {};

        for (int color = 0; color < 3; ++color)
            for (int mode = 0; mode < 3; ++mode)
            {
                noiseRms[color][mode] = noiseDiffRms(color, mode);
                ok = ok && noiseRms[color][mode] > 0.005;
            }

        // Different colours and filter shapes must not collapse to the same
        // signal.
        ok = ok && std::abs(noiseRms[0][0] - noiseRms[1][0]) > 0.002
             && std::abs(noiseRms[0][0] - noiseRms[2][0]) > 0.002
             && std::abs(noiseRms[0][0] - noiseRms[0][1]) > 0.002
             && std::abs(noiseRms[0][0] - noiseRms[0][2]) > 0.002;

        if (oldSeed.isEmpty())
        {
#if defined(_WIN32)
            _putenv_s("KLANG_RANDOM_SEED", "");
#else
            unsetenv("KLANG_RANDOM_SEED");
#endif
        }
        else
        {
#if defined(_WIN32)
            _putenv_s("KLANG_RANDOM_SEED", oldSeed.toRawUTF8());
#else
            setenv("KLANG_RANDOM_SEED", oldSeed.toRawUTF8(), 1);
#endif
        }

        std::cout << "noiseLevelQuarter=" << levelQuarter
                  << " noiseTiltMinMidMax=" << tiltMin << "/" << tiltMid
                  << "/" << tiltMax
                  << " tiltText=" << tiltMinText << "/" << tiltMidText
                  << "/" << tiltMaxText
                  << " tiltFromHalf=" << tiltFromHalf
                  << " levelFrom025=" << levelFromText
                  << " colors=" << colorNames.joinIntoString("|")
                  << " modes=" << modeNames.joinIntoString("|")
                  << " rms=" << noiseRms[0][0] << "/" << noiseRms[1][0]
                  << "/" << noiseRms[2][0] << ";"
                  << noiseRms[0][1] << "/" << noiseRms[0][2]
                  << " result=" << (ok ? "ok" : "bad") << "\n";
        return ok ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-lfo-fixes")
    {
        auto set = [](MacroSixAudioProcessor& p, const char* id, float value)
        {
            if (auto* param = p.apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };

        auto choiceIndex = [](MacroSixAudioProcessor& p, const char* id,
                              const char* label) -> float
        {
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
                    p.apvts.getParameter(id)))
            {
                const auto strings = choice->getAllValueStrings();

                for (int i = 0; i < strings.size(); ++i)
                    if (strings[i] == juce::String(label))
                        return (float)i;
            }

            return -1.0f;
        };

        auto build = [&](auto&& configure)
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            set(*p, "shape", 0.0f);
            set(*p, "timbre", 0.0f);
            set(*p, "color", 0.0f);
            set(*p, "morph", 0.0f);
            set(*p, "cutoff", 12000.0f);
            set(*p, "resonance", 0.0f);
            set(*p, "drive", 0.0f);
            set(*p, "filterEnvAmount", 0.0f);
            set(*p, "velocityToCutoff", 0.0f);
            set(*p, "velocityToAmp", 0.0f);
            set(*p, "keytrack", 0.0f);
            set(*p, "noiseLevel", 0.0f);
            set(*p, "ampAttack", 0.001f);
            set(*p, "ampDecay", 0.1f);
            set(*p, "ampSustain", 100.0f);
            set(*p, "ampRelease", 0.02f);
            set(*p, "masterFxEnabled", 0.0f);
            set(*p, "voiceCount", 1.0f);
            set(*p, "unison", 1.0f);
            set(*p, "spread", 0.0f);
            set(*p, "detune", 0.0f);
            set(*p, "oscTrigger", 1.0f);
            set(*p, "latch", 0.0f);
            set(*p, "latchKill", 0.0f);
            set(*p, "scopeLfo", 0.0f);
            set(*p, "scopePost", 0.0f);

            const char* lfoBases[3] = { "lfo", "lfo2", "lfo3" };

            for (auto* base : lfoBases)
            {
                const juce::String prefix(base);
                set(*p, (prefix + "Shape").toRawUTF8(), 0.0f);
                set(*p, (prefix + "Curve").toRawUTF8(), 0.0f);
                set(*p, (prefix + "Round").toRawUTF8(), 0.0f);
                set(*p, (prefix + "Rate").toRawUTF8(), 1.0f);
                set(*p, (prefix + "Sync").toRawUTF8(), 0.0f);
                set(*p, (prefix + "Free").toRawUTF8(), 0.0f);
                set(*p, (prefix + "Mode").toRawUTF8(), 0.0f);
                set(*p, (prefix + "Delay").toRawUTF8(), 0.0f);
                set(*p, (prefix + "Fade").toRawUTF8(), 0.0f);
                set(*p, (prefix + "FadeOut").toRawUTF8(), 0.0f);
                set(*p, (prefix + "Amount").toRawUTF8(), 0.0f);
                set(*p, (prefix + "ToAmp").toRawUTF8(), 0.0f);
                set(*p, (prefix + "Division").toRawUTF8(), 9.0f);
            }

            for (int m = 1; m <= 10; ++m)
            {
                const juce::String prefix =
                    juce::String("mod") + juce::String(m);
                set(*p, (prefix + "Source").toRawUTF8(), 0.0f);
                set(*p, (prefix + "Dest").toRawUTF8(), 0.0f);
                set(*p, (prefix + "Amount").toRawUTF8(), 0.0f);
                set(*p, (prefix + "Enabled").toRawUTF8(), 0.0f);
            }

            p->setScopeLfoIndex(1);
            configure(*p);
            p->setPlayConfigDetails(0, 2, 48000.0, 256);
            p->prepareToPlay(48000.0, 256);
            return p;
        };

        auto renderNote = [](MacroSixAudioProcessor& p, int blocks, int note)
        {
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            std::vector<float> out;
            out.reserve((size_t)blocks * 256);

            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(
                        juce::MidiMessage::noteOn(1, note, (juce::uint8)100),
                        0);

                buffer.clear();
                p.processBlock(buffer, midi);
                const float* samples = buffer.getReadPointer(0);
                out.insert(out.end(), samples, samples + 256);
            }

            return out;
        };

        auto rmsOf = [](const std::vector<float>& v)
        {
            if (v.empty())
                return 0.0;

            double sum = 0.0;

            for (float x : v)
                sum += (double)x * (double)x;

            return std::sqrt(sum / (double)v.size());
        };

        auto waveDiff = [](const std::vector<float>& a,
                           const std::vector<float>& b)
        {
            if (a.size() != b.size() || a.empty())
                return 1.0;

            double sum = 0.0;

            for (size_t i = 0; i < a.size(); ++i)
            {
                const double d = (double)a[i] - (double)b[i];
                sum += d * d;
            }

            return std::sqrt(sum / (double)a.size());
        };

        auto readScope = [](MacroSixAudioProcessor& p, int maxSamples)
        {
            std::vector<float> v((size_t)maxSamples);
            const int n = p.readScopeSamples(v.data(), maxSamples);
            v.resize((size_t)juce::jmax(0, n));
            return v;
        };

        auto maxAbsTail = [](const std::vector<float>& v, int tail)
        {
            float result = 0.0f;
            const int start =
                juce::jmax(0, (int)v.size() - juce::jmax(0, tail));

            for (int i = start; i < (int)v.size(); ++i)
                result = juce::jmax(result, std::abs(v[i]));

            return result;
        };

        auto scopeRange = [](const std::vector<float>& v)
        {
            if (v.empty())
                return 0.0f;

            float lo = v.front();
            float hi = v.front();

            for (float x : v)
            {
                lo = juce::jmin(lo, x);
                hi = juce::jmax(hi, x);
            }

            return hi - lo;
        };

        // 1) Free ignores Delay/Fade/FadeOut matrix modulation.
        auto freeBase = build([&](MacroSixAudioProcessor& p)
        {
            set(p, "lfoFree", 1.0f);
            set(p, "lfoMode", 0.0f);
            set(p, "lfoShape", 0.0f);
            set(p, "lfoRate", 2.0f);
            set(p, "mod1Source", choiceIndex(p, "mod1Source", "LFO/LFO 1"));
            set(p, "mod1Dest", choiceIndex(p, "mod1Dest", "Amp/Pan"));
            set(p, "mod1Amount", 100.0f);
            set(p, "mod1Enabled", 1.0f);
        });
        auto freeMod = build([&](MacroSixAudioProcessor& p)
        {
            set(p, "lfoFree", 1.0f);
            set(p, "lfoMode", 0.0f);
            set(p, "lfoShape", 0.0f);
            set(p, "lfoRate", 2.0f);
            set(p, "mod1Source", choiceIndex(p, "mod1Source", "LFO/LFO 1"));
            set(p, "mod1Dest", choiceIndex(p, "mod1Dest", "Amp/Pan"));
            set(p, "mod1Amount", 100.0f);
            set(p, "mod1Enabled", 1.0f);
            set(p, "mod2Source", choiceIndex(p, "mod2Source", "Ctrl/Const"));
            set(p, "mod2Dest", choiceIndex(p, "mod2Dest", "LFO/LFO1Delay"));
            set(p, "mod2Amount", 50.0f);
            set(p, "mod2Enabled", 1.0f);
            set(p, "mod3Source", choiceIndex(p, "mod3Source", "Ctrl/Const"));
            set(p, "mod3Dest", choiceIndex(p, "mod3Dest", "LFO/LFO1Fade"));
            set(p, "mod3Amount", 50.0f);
            set(p, "mod3Enabled", 1.0f);
            set(p, "mod4Source", choiceIndex(p, "mod4Source", "Ctrl/Const"));
            set(p, "mod4Dest", choiceIndex(p, "mod4Dest", "LFO/LFO1FadeOut"));
            set(p, "mod4Amount", 50.0f);
            set(p, "mod4Enabled", 1.0f);
        });
        const auto freeBaseAudio = renderNote(*freeBase, 40, 60);
        const auto freeModAudio = renderNote(*freeMod, 40, 60);
        const float freeModDiff = (float) waveDiff(freeBaseAudio, freeModAudio);
        const bool freeModOk =
            rmsOf(freeBaseAudio) > 1.0e-4f && freeModDiff < 1.0e-4f;

        // 2) Mono S&H reseeds its random value on every note start.
        auto monoSH = build([&](MacroSixAudioProcessor& p)
        {
            set(p, "lfoShape", 5.0f);
            set(p, "lfoMode", 1.0f);
            set(p, "lfoRate", 0.2f);
            set(p, "ampRelease", 0.005f);
            set(p, "mod1Source", choiceIndex(p, "mod1Source", "LFO/LFO 1"));
            set(p, "mod1Dest", choiceIndex(p, "mod1Dest", "Amp/Volume"));
            set(p, "mod1Amount", 50.0f);
            set(p, "mod1Enabled", 1.0f);
        });
        double minNoteRms = 1.0e9;
        double maxNoteRms = 0.0;

        for (int n = 0; n < 4; ++n)
        {
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            double sum = 0.0;
            int count = 0;

            for (int b = 0; b < 12; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(
                        juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

                buffer.clear();
                monoSH->processBlock(buffer, midi);

                if (b >= 2)
                {
                    const float* samples = buffer.getReadPointer(0);

                    for (int i = 0; i < 256; ++i)
                        sum += (double)samples[i] * (double)samples[i];

                    count += 256;
                }
            }

            for (int b = 0; b < 40; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);

                buffer.clear();
                monoSH->processBlock(buffer, midi);
            }

            const double r = count > 0 ? std::sqrt(sum / (double)count) : 0.0;
            minNoteRms = juce::jmin(minNoteRms, r);
            maxNoteRms = juce::jmax(maxNoteRms, r);
        }

        const bool monoShOk =
            maxNoteRms > 1.0e-4
            && (maxNoteRms - minNoteRms) > maxNoteRms * 0.01;

        // 3) Global mono LFO fade-out triggers on all-notes-off, sustain
        // release and latch release, but not while a note is still held.
        auto makeScopeMono = [&](auto&& configure)
        {
            return build([&](MacroSixAudioProcessor& p)
            {
                set(p, "lfoMode", 1.0f);
                set(p, "lfoFree", 0.0f);
                set(p, "lfoShape", 0.0f);
                set(p, "lfoRate", 4.0f);
                set(p, "lfoDelay", 0.0f);
                set(p, "lfoFade", 0.0f);
                set(p, "lfoFadeOut", 0.05f);
                set(p, "scopeLfo", 1.0f);
                configure(p);
            });
        };

        auto allOff = makeScopeMono([](MacroSixAudioProcessor&) {});
        bool allOffOk = false;
        {
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;

            for (int b = 0; b < 40; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(
                        juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

                buffer.clear();
                allOff->processBlock(buffer, midi);
            }

            const float pre = maxAbsTail(readScope(*allOff, 32768), 300);

            for (int b = 0; b < 45; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(juce::MidiMessage::allNotesOff(1), 0);

                buffer.clear();
                allOff->processBlock(buffer, midi);
            }

            const float post = maxAbsTail(readScope(*allOff, 32768), 500);
            allOffOk = pre > 0.5f && post < 0.02f;
            std::cout << "allOff pre=" << pre << " post=" << post
                      << " " << (allOffOk ? "ok" : "bad") << "\n";
        }

        bool sustainOk = false;
        {
            auto p = makeScopeMono([](MacroSixAudioProcessor&) {});
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;

            for (int b = 0; b < 30; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(
                        juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

                buffer.clear();
                p->processBlock(buffer, midi);
            }

            for (int b = 0; b < 35; ++b)
            {
                midi.clear();

                if (b == 0)
                {
                    midi.addEvent(
                        juce::MidiMessage::controllerEvent(1, 64, 127), 0);
                    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 1);
                }

                buffer.clear();
                p->processBlock(buffer, midi);
            }

            const float held = maxAbsTail(readScope(*p, 32768), 300);

            for (int b = 0; b < 45; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(
                        juce::MidiMessage::controllerEvent(1, 64, 0), 0);

                buffer.clear();
                p->processBlock(buffer, midi);
            }

            const float after = maxAbsTail(readScope(*p, 32768), 500);
            sustainOk = held > 0.5f && after < 0.02f;
            std::cout << "sustain held=" << held << " after=" << after
                      << " " << (sustainOk ? "ok" : "bad") << "\n";
        }

        bool latchOk = false;
        {
            auto p = makeScopeMono([&](MacroSixAudioProcessor& a)
            {
                set(a, "latch", 1.0f);
            });
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;

            for (int b = 0; b < 20; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(
                        juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

                buffer.clear();
                p->processBlock(buffer, midi);
            }

            for (int b = 0; b < 20; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);

                buffer.clear();
                p->processBlock(buffer, midi);
            }

            const float held = maxAbsTail(readScope(*p, 32768), 300);
            set(*p, "latch", 0.0f);

            for (int b = 0; b < 45; ++b)
            {
                midi.clear();
                buffer.clear();
                p->processBlock(buffer, midi);
            }

            const float after = maxAbsTail(readScope(*p, 32768), 500);
            latchOk = held > 0.5f && after < 0.02f;
            std::cout << "latch held=" << held << " after=" << after
                      << " " << (latchOk ? "ok" : "bad") << "\n";
        }

        // 4) Synced LFO rate modulation reaches the endpoints of the rate
        // range; 0 % keeps the synced rate and the scope uses the effective
        // rate including the scope voice's rate scale.
        auto scopeFrequencyWith = [&](bool mono, bool sync, float rateKnob,
                                      float amount)
        {
            auto p = build([&](MacroSixAudioProcessor& a)
            {
                set(a, "lfoMode", mono ? 1.0f : 0.0f);
                set(a, "lfoFree", 0.0f);
                set(a, "lfoShape", 0.0f);
                set(a, "lfoRate", rateKnob);
                set(a, "lfoSync", sync ? 1.0f : 0.0f);
                set(a, "lfoDivision", 9.0f);
                set(a, "scopeLfo", 1.0f);

                if (amount != 0.0f)
                {
                    set(a, "mod1Source",
                        choiceIndex(a, "mod1Source", "Ctrl/Const"));
                    set(a, "mod1Dest",
                        choiceIndex(a, "mod1Dest", "LFO/LFO1Rate"));
                    set(a, "mod1Amount", amount);
                    set(a, "mod1Enabled", 1.0f);
                }
            });

            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;

            for (int b = 0; b < 16; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(
                        juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

                buffer.clear();
                p->processBlock(buffer, midi);
            }

            return p->getScopeFrequency();
        };

        auto nearFreq = [](float actual, float expected)
        {
            return std::abs(actual - expected)
                   <= juce::jmax(0.002f, expected * 0.03f);
        };

        const float syncZero = scopeFrequencyWith(true, true, 8.0f, 0.0f);
        const float syncPlus = scopeFrequencyWith(true, true, 8.0f, 100.0f);
        const float syncMinus = scopeFrequencyWith(true, true, 8.0f, -100.0f);
        const float syncHalf = scopeFrequencyWith(true, true, 8.0f, -30.0f);
        const float polyScopePlus =
            scopeFrequencyWith(false, false, 2.0f, 100.0f);
        const float polyScopeBase =
            scopeFrequencyWith(false, false, 2.0f, 0.0f);

        juce::NormalisableRange<float> rateRange(0.01f, 50.0f, 0.001f);
        rateRange.setSkewForCentre(1.0f);
        const float expectedHalf = rateRange.convertFrom0to1(
            juce::jlimit(0.0f, 1.0f,
                         juce::jlimit(0.0f, 1.0f,
                                      rateRange.convertTo0to1(2.0f))
                             - 0.3f));

        const bool syncOk =
            nearFreq(syncZero, 2.0f) && nearFreq(syncPlus, 50.0f)
            && nearFreq(syncMinus, 0.01f) && nearFreq(syncHalf, expectedHalf);
        const bool polyScopeOk =
            nearFreq(polyScopeBase, 2.0f) && nearFreq(polyScopePlus, 50.0f);
        std::cout << "sync zero=" << syncZero << " plus=" << syncPlus
                  << " minus=" << syncMinus << " half=" << syncHalf
                  << " expectedHalf=" << expectedHalf
                  << " " << (syncOk ? "ok" : "bad") << "\n";
        std::cout << "polyScope base=" << polyScopeBase
                  << " plus=" << polyScopePlus
                  << " " << (polyScopeOk ? "ok" : "bad") << "\n";

        // 5) Mono LFO Delay/Fade/FadeOut modulation is applied to the global
        // LFO.
        auto makeMonoMod = [&](auto&& configure)
        {
            return build([&](MacroSixAudioProcessor& p)
            {
                set(p, "lfoMode", 1.0f);
                set(p, "lfoFree", 0.0f);
                set(p, "lfoShape", 0.0f);
                set(p, "lfoRate", 4.0f);
                set(p, "lfoDelay", 0.0f);
                set(p, "lfoFade", 0.5f);
                set(p, "lfoFadeOut", 0.0f);
                set(p, "mod1Source",
                    choiceIndex(p, "mod1Source", "LFO/LFO 1"));
                set(p, "mod1Dest",
                    choiceIndex(p, "mod1Dest", "Amp/Volume"));
                set(p, "mod1Amount", 80.0f);
                set(p, "mod1Enabled", 1.0f);
                configure(p);
            });
        };

        auto monoBase = makeMonoMod([](MacroSixAudioProcessor&) {});
        auto monoDelayMod = makeMonoMod([&](MacroSixAudioProcessor& p)
        {
            set(p, "mod2Source", choiceIndex(p, "mod2Source", "Ctrl/Const"));
            set(p, "mod2Dest", choiceIndex(p, "mod2Dest", "LFO/LFO1Delay"));
            set(p, "mod2Amount", 50.0f);
            set(p, "mod2Enabled", 1.0f);
        });
        auto monoFadeMod = makeMonoMod([&](MacroSixAudioProcessor& p)
        {
            set(p, "mod2Source", choiceIndex(p, "mod2Source", "Ctrl/Const"));
            set(p, "mod2Dest", choiceIndex(p, "mod2Dest", "LFO/LFO1Fade"));
            set(p, "mod2Amount", 50.0f);
            set(p, "mod2Enabled", 1.0f);
        });
        const auto monoBaseAudio = renderNote(*monoBase, 80, 60);
        const auto monoDelayAudio = renderNote(*monoDelayMod, 80, 60);
        const auto monoFadeAudio = renderNote(*monoFadeMod, 80, 60);
        const float monoDelayDiff = (float) waveDiff(monoBaseAudio, monoDelayAudio);
        const float monoFadeDiff = (float) waveDiff(monoBaseAudio, monoFadeAudio);
        const bool monoModOk =
            monoDelayDiff > 1.0e-3f && monoFadeDiff > 1.0e-3f;

        auto makeMonoFadeOutScope = [&](auto&& configure)
        {
            return build([&](MacroSixAudioProcessor& p)
            {
                set(p, "lfoMode", 1.0f);
                set(p, "lfoFree", 0.0f);
                set(p, "lfoShape", 0.0f);
                set(p, "lfoRate", 4.0f);
                set(p, "lfoDelay", 0.0f);
                set(p, "lfoFade", 0.0f);
                set(p, "lfoFadeOut", 0.0f);
                set(p, "scopeLfo", 1.0f);
                configure(p);
            });
        };
        auto fadeOutBase = makeMonoFadeOutScope([](MacroSixAudioProcessor&) {});
        auto fadeOutMod = makeMonoFadeOutScope([&](MacroSixAudioProcessor& p)
        {
            set(p, "mod1Source",
                choiceIndex(p, "mod1Source", "Ctrl/Const"));
            set(p, "mod1Dest",
                choiceIndex(p, "mod1Dest", "LFO/LFO1FadeOut"));
            set(p, "mod1Amount", 20.0f);
            set(p, "mod1Enabled", 1.0f);
        });

        auto runFadeOutScope = [&](MacroSixAudioProcessor& p)
        {
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;

            for (int b = 0; b < 10; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(
                        juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

                buffer.clear();
                p.processBlock(buffer, midi);
            }

            for (int b = 0; b < 25; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);

                buffer.clear();
                p.processBlock(buffer, midi);
            }

            return maxAbsTail(readScope(p, 32768), 300);
        };

        const float fadeOutBaseTail = runFadeOutScope(*fadeOutBase);
        const float fadeOutModTail = runFadeOutScope(*fadeOutMod);
        const bool monoFadeOutOk =
            fadeOutBaseTail < 0.02f && fadeOutModTail > 0.3f;

        // 6) Global mod states reset once no voice is active, so a free mono
        // LFO returns to its base rate.
        auto staleMod = build([&](MacroSixAudioProcessor& p)
        {
            set(p, "lfoMode", 1.0f);
            set(p, "lfoFree", 1.0f);
            set(p, "lfoShape", 0.0f);
            set(p, "lfoRate", 2.0f);
            set(p, "lfoDelay", 0.0f);
            set(p, "lfoFade", 0.0f);
            set(p, "lfoFadeOut", 0.0f);
            set(p, "ampRelease", 0.005f);
            set(p, "scopeLfo", 1.0f);
            set(p, "mod1Source", choiceIndex(p, "mod1Source", "Ctrl/Const"));
            set(p, "mod1Dest", choiceIndex(p, "mod1Dest", "LFO/LFO1Rate"));
            set(p, "mod1Amount", 100.0f);
            set(p, "mod1Enabled", 1.0f);
        });

        juce::AudioBuffer<float> staleBuffer(2, 256);
        juce::MidiBuffer staleMidi;

        for (int b = 0; b < 20; ++b)
        {
            staleMidi.clear();

            if (b == 0)
                staleMidi.addEvent(
                    juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

            staleBuffer.clear();
            staleMod->processBlock(staleBuffer, staleMidi);
        }

        const float activeFreq = staleMod->getScopeFrequency();

        for (int b = 0; b < 120; ++b)
        {
            staleMidi.clear();

            if (b == 0)
                staleMidi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);

            staleBuffer.clear();
            staleMod->processBlock(staleBuffer, staleMidi);
        }

        const float idleFreq = staleMod->getScopeFrequency();
        const bool staleOk =
            nearFreq(activeFreq, 50.0f) && nearFreq(idleFreq, 2.0f);
        std::cout << "stale active=" << activeFreq << " idle=" << idleFreq
                  << " " << (staleOk ? "ok" : "bad") << "\n";

        // 7) Free poly LFO keeps the scope running without a held note;
        // non-free poly still waits for a voice.
        auto freePolyScope = build([&](MacroSixAudioProcessor& p)
        {
            set(p, "lfoMode", 0.0f);
            set(p, "lfoFree", 1.0f);
            set(p, "lfoShape", 0.0f);
            set(p, "lfoRate", 2.0f);
            set(p, "scopeLfo", 1.0f);
        });
        auto gatedPolyScope = build([&](MacroSixAudioProcessor& p)
        {
            set(p, "lfoMode", 0.0f);
            set(p, "lfoFree", 0.0f);
            set(p, "lfoShape", 0.0f);
            set(p, "lfoRate", 2.0f);
            set(p, "scopeLfo", 1.0f);
        });
        {
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer empty;

            for (int b = 0; b < 30; ++b)
            {
                buffer.clear();
                freePolyScope->processBlock(buffer, empty);
            }
        }
        {
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer empty;

            for (int b = 0; b < 30; ++b)
            {
                buffer.clear();
                gatedPolyScope->processBlock(buffer, empty);
            }
        }
        const auto freePolySamples = readScope(*freePolyScope, 32768);
        const auto gatedPolySamples = readScope(*gatedPolyScope, 32768);
        const float freePolyRange = scopeRange(freePolySamples);
        const bool freePolyScopeOk =
            freePolySamples.size() >= 200 && freePolyRange > 0.2f
            && gatedPolySamples.empty();

        // 8) Scope ring buffer wrap-around read stays finite and complete.
        auto ringProcessor = build([&](MacroSixAudioProcessor& p)
        {
            set(p, "scopeLfo", 0.0f);
            set(p, "scopePost", 0.0f);
        });
        {
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;

            for (int b = 0; b < 200; ++b)
            {
                midi.clear();

                if (b == 0)
                    midi.addEvent(
                        juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

                buffer.clear();
                ringProcessor->processBlock(buffer, midi);
            }
        }
        std::vector<float> ringFull(32768);
        const int ringCount =
            ringProcessor->readScopeSamples(ringFull.data(), 32768);
        bool ringFinite = true;
        float ringPeak = 0.0f;

        for (int i = 0; i < ringCount; ++i)
        {
            if (! std::isfinite(ringFull[(size_t)i]))
                ringFinite = false;
            ringPeak = juce::jmax(ringPeak, std::abs(ringFull[(size_t)i]));
        }

        std::vector<float> ringSmall(1024);
        const int ringSmallCount =
            ringProcessor->readScopeSamples(ringSmall.data(), 1024);
        bool ringSmallFinite = true;

        for (int i = 0; i < ringSmallCount; ++i)
            if (! std::isfinite(ringSmall[(size_t)i]))
                ringSmallFinite = false;

        const bool ringOk =
            ringCount == 32768 && ringFinite && ringPeak > 1.0e-4f
            && ringSmallCount == 1024 && ringSmallFinite;

        std::cout << "freeDelay diff=" << freeModDiff
                  << " " << (freeModOk ? "ok" : "bad") << "\n";
        std::cout << "monoSH minRms=" << minNoteRms
                  << " maxRms=" << maxNoteRms
                  << " " << (monoShOk ? "ok" : "bad") << "\n";
        std::cout << "monoMod delayDiff=" << monoDelayDiff
                  << " fadeDiff=" << monoFadeDiff
                  << " " << (monoModOk ? "ok" : "bad") << "\n";
        std::cout << "monoFadeOut baseTail=" << fadeOutBaseTail
                  << " modTail=" << fadeOutModTail
                  << " " << (monoFadeOutOk ? "ok" : "bad") << "\n";
        std::cout << "freePolyScope count=" << freePolySamples.size()
                  << " range=" << freePolyRange
                  << " gatedCount=" << gatedPolySamples.size()
                  << " " << (freePolyScopeOk ? "ok" : "bad") << "\n";
        std::cout << "ring count=" << ringCount << " peak=" << ringPeak
                  << " small=" << ringSmallCount
                  << " " << (ringOk ? "ok" : "bad") << "\n";

        const bool ok = freeModOk && monoShOk && allOffOk && sustainOk
                        && latchOk && syncOk && polyScopeOk && monoModOk
                        && monoFadeOutOk && staleOk && freePolyScopeOk
                        && ringOk;
        std::cout << "result=" << (ok ? "ok" : "bad") << "\n";
        return ok ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-internal-spread")
    {
        auto setParam = [](MacroSixAudioProcessor& p, const char* id, float value)
        {
            if (auto* param = p.apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };

        struct Rendered
        {
            std::vector<float> left;
            double rms = 0.0;
            double correlation = 0.0;
        };

        auto renderModel = [&](int model, float spread, float detune,
                               int filterMode, int modSource = 0,
                               int modDest = 0,
                               float modAmount = 0.0f) -> Rendered
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            setParam(*p, "shape", (float) model);
            setParam(*p, "cutoff", 12000.0f);
            setParam(*p, "resonance", 0.0f);
            setParam(*p, "drive", 0.0f);
            setParam(*p, "filterEnvAmount", 0.0f);
            setParam(*p, "velocityToCutoff", 0.0f);
            setParam(*p, "velocityToAmp", 0.0f);
            setParam(*p, "keytrack", 0.0f);
            setParam(*p, "noiseLevel", 0.0f);
            setParam(*p, "color", 0.25f);
            setParam(*p, "morph", 1.0f);
            setParam(*p, "ampAttack", 0.001f);
            setParam(*p, "ampDecay", 0.1f);
            setParam(*p, "ampSustain", 100.0f);
            setParam(*p, "ampRelease", 0.05f);
            setParam(*p, "masterFxEnabled", 0.0f);
            setParam(*p, "voiceCount", 1.0f);
            setParam(*p, "unison", 1.0f);
            setParam(*p, "spread", spread);
            setParam(*p, "detune", detune);
            setParam(*p, "filterMode", (float) filterMode);
            setParam(*p, "oscTrigger", 1.0f);

            if (modDest != 0)
            {
                setParam(*p, "mod1Source", (float) modSource);
                setParam(*p, "mod1Dest", (float) modDest);
                setParam(*p, "mod1Amount", modAmount);
                setParam(*p, "mod1Enabled", 1.0f);
            }

            p->setPlayConfigDetails(0, 2, 48000.0, 256);
            p->prepareToPlay(48000.0, 256);

            Rendered result;
            result.left.reserve(18 * 256);
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            double sumL2 = 0.0, sumR2 = 0.0, sumLR = 0.0;

            for (int block = 0; block < 24; ++block)
            {
                midi.clear();
                if (block == 0)
                    midi.addEvent(
                        juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0);
                buffer.clear();
                p->processBlock(buffer, midi);

                if (block < 6)
                    continue;

                const float* left = buffer.getReadPointer(0);
                const float* right = buffer.getReadPointer(1);
                for (int i = 0; i < 256; ++i)
                {
                    result.left.push_back(left[i]);
                    sumL2 += (double) left[i] * left[i];
                    sumR2 += (double) right[i] * right[i];
                    sumLR += (double) left[i] * right[i];
                }
            }

            result.rms = std::sqrt(sumL2 / (double) result.left.size());
            result.correlation = (sumL2 > 0.0 && sumR2 > 0.0)
                ? sumLR / std::sqrt(sumL2 * sumR2)
                : 0.0;
            return result;
        };

        auto waveformDiff = [](const Rendered& a, const Rendered& b) -> double
        {
            const size_t n = std::min(a.left.size(), b.left.size());
            double sum = 0.0;
            for (size_t i = 0; i < n; ++i)
            {
                const double d = (double) a.left[i] - (double) b.left[i];
                sum += d * d;
            }
            return n > 0 ? std::sqrt(sum / (double) n) : 0.0;
        };

        struct ModelCheck
        {
            const char* name;
            int model;
        };
        const ModelCheck supported[] = {
            { "Braids //x3", 9 },
            { "Braids -_x3", 10 },
            { "Braids /\\x3", 11 },
            { "Braids SIx3", 12 },
            { "Braids uuuu", 4 },
            { "Braids WTx4", 40 },
            { "Plaits Chords", modelcatalog::plaitsBase + 6 },
            { "Plaits Swarm", modelcatalog::plaitsBase + 8 }
        };

        bool ok = true;
        for (const auto& check : supported)
        {
            const auto dry = renderModel(check.model, 0.0f, 0.0f, 0);
            const auto spread = renderModel(check.model, 1.0f, 0.0f, 0);
            const auto detuned = renderModel(check.model, 0.0f, 60.0f, 0);
            const double detuneDiff = waveformDiff(dry, detuned);
            const bool passed = dry.rms > 1.0e-5
                                && std::abs(dry.correlation) > 0.999
                                && spread.correlation < 0.98
                                && detuneDiff > 1.0e-4;
            if (!passed)
                ok = false;

            std::cout << check.name
                      << " rms=" << dry.rms
                      << " corrDry=" << dry.correlation
                      << " corrSpread=" << spread.correlation
                      << " detuneDiff=" << detuneDiff
                      << " result=" << (passed ? "ok" : "bad") << "\n";
        }

        // Non-stereo model: Spread must stay neutral with one voice.
        const auto monoDry = renderModel(0, 0.0f, 0.0f, 0);
        const auto monoSpread = renderModel(0, 1.0f, 0.0f, 0);
        const double monoDiff = waveformDiff(monoDry, monoSpread);
        const bool monoPassed = monoDry.rms > 1.0e-5 && monoDiff < 1.0e-6;
        if (!monoPassed)
            ok = false;
        std::cout << "Braids CSAW monoSpreadDiff=" << monoDiff
                  << " result=" << (monoPassed ? "ok" : "bad") << "\n";

        // Paraphonic mode keeps internal pan spread working.
        const auto paraDry = renderModel(modelcatalog::plaitsBase + 6,
                                         0.0f, 0.0f, 1);
        const auto paraSpread = renderModel(modelcatalog::plaitsBase + 6,
                                            1.0f, 0.0f, 1);
        const bool paraPassed = paraDry.rms > 1.0e-5
                                && std::abs(paraDry.correlation) > 0.999
                                && paraSpread.correlation < 0.98;
        if (!paraPassed)
            ok = false;
        std::cout << "Plaits Chords paraphonic corrDry="
                  << paraDry.correlation
                  << " corrSpread=" << paraSpread.correlation
                  << " result=" << (paraPassed ? "ok" : "bad") << "\n";

        // The Pan Spread matrix destination (Ctrl/Const at +100%, base 0)
        // must activate the internal Chords stereo spread.
        const auto modSpread = renderModel(modelcatalog::plaitsBase + 6,
                                           0.0f, 0.0f, 0, 18, 23, 100.0f);
        const bool modSpreadPassed = modSpread.rms > 1.0e-5
                                     && modSpread.correlation < 0.98;
        if (!modSpreadPassed)
            ok = false;
        std::cout << "Plaits Chords modMatrixSpread corr="
                  << modSpread.correlation
                  << " result=" << (modSpreadPassed ? "ok" : "bad") << "\n";

        return ok ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-aux-osc")
    {
        auto setParam = [](MacroSixAudioProcessor& p, const char* id, float value)
        {
            if (auto* param = p.apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };

        auto renderModel = [&](int model, float auxLevel, float spread,
                               std::vector<float>& left) -> double
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            setParam(*p, "shape", (float) model);
            setParam(*p, "cutoff", 12000.0f);
            setParam(*p, "resonance", 0.0f);
            setParam(*p, "drive", 0.0f);
            setParam(*p, "filterEnvAmount", 0.0f);
            setParam(*p, "velocityToCutoff", 0.0f);
            setParam(*p, "velocityToAmp", 0.0f);
            setParam(*p, "keytrack", 0.0f);
            setParam(*p, "noiseLevel", 0.0f);
            setParam(*p, "color", 0.25f);
            setParam(*p, "morph", 1.0f);
            setParam(*p, "ampAttack", 0.001f);
            setParam(*p, "ampDecay", 0.1f);
            setParam(*p, "ampSustain", 100.0f);
            setParam(*p, "ampRelease", 0.05f);
            setParam(*p, "masterFxEnabled", 0.0f);
            setParam(*p, "voiceCount", 1.0f);
            setParam(*p, "unison", 1.0f);
            setParam(*p, "spread", spread);
            setParam(*p, "auxOscLevel", auxLevel);
            setParam(*p, "oscTrigger", 1.0f);

            p->setPlayConfigDetails(0, 2, 48000.0, 256);
            p->prepareToPlay(48000.0, 256);

            left.clear();
            left.reserve(18 * 256);
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            double sumL2 = 0.0;

            for (int block = 0; block < 24; ++block)
            {
                midi.clear();
                if (block == 0)
                    midi.addEvent(
                        juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0);
                buffer.clear();
                p->processBlock(buffer, midi);

                if (block < 6)
                    continue;

                const float* l = buffer.getReadPointer(0);
                for (int i = 0; i < 256; ++i)
                {
                    left.push_back(l[i]);
                    sumL2 += (double) l[i] * l[i];
                }
            }

            return std::sqrt(sumL2 / (double) left.size());
        };

        auto diffRms = [](const std::vector<float>& a,
                          const std::vector<float>& b) -> double
        {
            const size_t n = std::min(a.size(), b.size());
            double sum = 0.0;
            for (size_t i = 0; i < n; ++i)
            {
                const double d = (double) a[i] - (double) b[i];
                sum += d * d;
            }
            return n > 0 ? std::sqrt(sum / (double) n) : 0.0;
        };

        const int base = modelcatalog::plaitsBase;
        const std::pair<const char*, int> changed[] = {
            { "Classic VA", base + 0 },
            { "2-Op FM", base + 2 },
            { "VA + VCF", base + 16 },
            { "Chiptune", base + 23 },
            { "Pulsar", base + 28 }
        };
        const std::pair<const char*, int> unchanged[] = {
            { "6-Op FM A", base + 18 },
            { "String Machine (stereo)", base + 22 },
            { "Helix (stereo)", base + 41 }
        };

        bool ok = true;

        for (const auto& entry : changed)
        {
            std::vector<float> off, mixed, only;
            const double rmsOff = renderModel(entry.second, 0.0f, 0.0f, off);
            const double rmsMixed = renderModel(entry.second, 0.5f, 0.0f, mixed);
            const double rmsOnly = renderModel(entry.second, 1.0f, 0.0f, only);
            const double diffMix = diffRms(off, mixed);
            const double diffOnly = diffRms(mixed, only);
            const bool passed = rmsOff > 1.0e-5 && diffMix > 1.0e-4
                                && diffOnly > 1.0e-4;
            if (!passed)
                ok = false;

            std::cout << entry.first << " auxMixDiff=" << diffMix
                      << " auxOnlyDiff=" << diffOnly
                      << " rmsOff=" << rmsOff << " rmsMix=" << rmsMixed
                      << " rmsOnly=" << rmsOnly
                      << " result=" << (passed ? "ok" : "bad") << "\n";
        }

        for (const auto& entry : unchanged)
        {
            std::vector<float> off, on;
            const double rmsOff = renderModel(entry.second, 0.0f, 0.0f, off);
            const double rmsOn = renderModel(entry.second, 1.0f, 0.0f, on);
            const double diff = diffRms(off, on);
            const bool passed = rmsOff > 1.0e-5 && diff < 1.0e-6;
            if (!passed)
                ok = false;

            std::cout << entry.first << " auxDiff=" << diff
                      << " rmsOff=" << rmsOff << " rmsOn=" << rmsOn
                      << " result=" << (passed ? "ok" : "bad") << "\n";
        }

        // Chords and Swarm keep the mono aux layer (root voice group / sine
        // swarm) available for AUX OSC while the internal stereo spread is
        // active.
        const std::pair<const char*, int> stereoChanged[] = {
            { "Chords spread", base + 6 },
            { "Swarm spread", base + 8 }
        };
        for (const auto& entry : stereoChanged)
        {
            std::vector<float> off, mixed, only;
            const double rmsOff = renderModel(entry.second, 0.0f, 1.0f, off);
            const double rmsMixed = renderModel(entry.second, 0.5f, 1.0f, mixed);
            const double rmsOnly = renderModel(entry.second, 1.0f, 1.0f, only);
            const double diffMix = diffRms(off, mixed);
            const double diffOnly = diffRms(mixed, only);
            const bool passed = rmsOff > 1.0e-5 && diffMix > 1.0e-4
                                && diffOnly > 1.0e-4;
            if (!passed)
                ok = false;

            std::cout << entry.first << " auxMixDiff=" << diffMix
                      << " auxOnlyDiff=" << diffOnly
                      << " rmsOff=" << rmsOff << " rmsMix=" << rmsMixed
                      << " rmsOnly=" << rmsOnly
                      << " result=" << (passed ? "ok" : "bad") << "\n";
        }

        return ok ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-mod-row-actions")
    {
        auto p = std::make_unique<MacroSixAudioProcessor>();
        p->apvts.state.setProperty("modSlotCount", 3, nullptr);

        auto setP = [&](const char* id, float v)
        {
            if (auto* param = p->apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(v));
        };

        const int sourceA = modSourceChoiceIndexForId(5); // MODW
        const int sourceB = modSourceChoiceIndexForId(4); // LFO1
        const int sourceC = modSourceChoiceIndexForId(9); // VEL
        const int destMulti =
            modDestChoiceIndexForId(MacroSixAudioProcessor::kMultiDestId);
        const int destAmp =
            modDestChoiceIndexForId(1); // Amp/Volume

        setP("mod1Source", (float)sourceA);
        setP("mod1Dest", (float)destMulti);
        setP("mod1Amount", 25.0f);
        setP("mod1Enabled", 1.0f);
        p->addOrUpdateMultiTarget(0, 2, 35.0f);

        setP("mod2Source", (float)sourceB);
        setP("mod2Dest", (float)destAmp);
        setP("mod2Amount", -40.0f);
        setP("mod2Enabled", 0.0f);
        p->clearMultiSlot(1);

        setP("mod3Source", (float)sourceC);
        setP("mod3Dest", (float)destMulti);
        setP("mod3Amount", 60.0f);
        setP("mod3Enabled", 1.0f);
        p->addOrUpdateMultiTarget(2, 3, 55.0f);

        auto editor = std::make_unique<MacroSixEditor>(*p);
        editor->setSize(1388, 748);

        bool ok = true;

        auto fail = [&](const juce::String& what)
        {
            ok = false;
            std::cout << "  FAIL mod-row: " << what << "\n";
        };

        auto choiceIndex = [&](const juce::String& id) -> int
        {
            if (auto* param = dynamic_cast<juce::AudioParameterChoice*>(
                    p->apvts.getParameter(id)))
                return param->getIndex();

            return -999;
        };

        auto amountValue = [&](const juce::String& id) -> float
        {
            if (auto* param = p->apvts.getParameter(id))
                return param->convertFrom0to1(param->getValue());

            return -999.0f;
        };

        auto enabledValue = [&](const juce::String& id) -> bool
        {
            if (auto* param = dynamic_cast<juce::AudioParameterBool*>(
                    p->apvts.getParameter(id)))
                return param->get();

            return false;
        };

        auto multiTarget = [&](int slot, int index, int& dest, float& amount)
        {
            MacroSixAudioProcessor::MultiSlot data;
            p->getMultiSlot(slot, data);

            if (index < 0 || index >= data.count)
                return false;

            dest = data.targets[(size_t) index].dest;
            amount = data.targets[(size_t) index].amount;
            return true;
        };

        if (editor->visibleModSlotCountForTest() != 3)
            fail("initial slot count != 3");

        if (editor->hasModSlotClipboardForTest())
            fail("clipboard must start empty");

        // Copy slot 0 (A) and paste over slot 1 (B).
        editor->copyModSlotForTest(0);

        if (! editor->hasModSlotClipboardForTest())
            fail("copy leaves clipboard empty");

        editor->pasteModSlotForTest(1);

        if (choiceIndex("mod2Source") != sourceA
            || choiceIndex("mod2Dest") != destMulti
            || std::abs(amountValue("mod2Amount") - 25.0f) > 0.01f
            || ! enabledValue("mod2Enabled"))
            fail("paste did not copy slot 0 parameters to slot 1");

        int dest = 0;
        float amount = 0.0f;

        if (! multiTarget(1, 0, dest, amount) || dest != 2
            || std::abs(amount - 35.0f) > 0.01f)
            fail("paste did not copy Multi targets to slot 1");

        // Reorder 0 -> 2: expected [A(copy), C, A(original)].
        editor->moveModRowForTest(0, 2);

        if (std::abs(amountValue("mod1Amount") - 25.0f) > 0.01f
            || std::abs(amountValue("mod2Amount") - 60.0f) > 0.01f
            || std::abs(amountValue("mod3Amount") - 25.0f) > 0.01f)
            fail("move 0 -> 2 did not rotate row parameters");

        if (! multiTarget(0, 0, dest, amount) || dest != 2
            || std::abs(amount - 35.0f) > 0.01f)
            fail("move 0 -> 2 lost Multi targets of moved row");

        if (! multiTarget(1, 0, dest, amount) || dest != 3
            || std::abs(amount - 55.0f) > 0.01f)
            fail("move 0 -> 2 misplaced Multi targets of C");

        // Remove slot 1 (C): expected [A(copy), A(original), default], count 2.
        editor->removeModRowForTest(1);

        if (editor->visibleModSlotCountForTest() != 2)
            fail("remove did not decrease visible slot count");

        if (std::abs(amountValue("mod1Amount") - 25.0f) > 0.01f
            || std::abs(amountValue("mod2Amount") - 25.0f) > 0.01f)
            fail("remove did not shift following rows up");

        if (! multiTarget(1, 0, dest, amount) || dest != 2
            || std::abs(amount - 35.0f) > 0.01f)
            fail("remove did not shift Multi targets up");

        MacroSixAudioProcessor::MultiSlot tail;
        p->getMultiSlot(2, tail);

        if (choiceIndex("mod3Dest") != destMulti
            || std::abs(amountValue("mod3Amount")) > 0.01f
            || ! enabledValue("mod3Enabled") || tail.count != 0)
            fail("remove did not reset the freed tail row");

        // Removing the last remaining row resets it to a fresh default row.
        editor->removeModRowForTest(0);
        editor->removeModRowForTest(0);

        if (editor->visibleModSlotCountForTest() != 1)
            fail("single-row remove changed count away from 1");

        if (choiceIndex("mod1Source") != sourceA
            || choiceIndex("mod1Dest") != destMulti
            || std::abs(amountValue("mod1Amount")) > 0.01f
            || ! enabledValue("mod1Enabled"))
            fail("remove on single row did not reset defaults");

        MacroSixAudioProcessor::MultiSlot cleared;
        p->getMultiSlot(0, cleared);

        if (cleared.count != 0)
            fail("remove on single row left Multi targets behind");

        std::cout << "modRowActions " << (ok ? "ok" : "bad") << "\n";
        return ok ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-modmatrix")
    {
        auto set = [&](MacroSixAudioProcessor& p, const char* id, float value)
        {
            if (auto* param = p.apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };

        auto* sourceParam = dynamic_cast<juce::AudioParameterChoice*>(
            processor->apvts.getParameter("mod1Source"));
        auto* destParam = dynamic_cast<juce::AudioParameterChoice*>(
            processor->apvts.getParameter("mod1Dest"));
        const auto sources = sourceParam->getAllValueStrings();
        const auto dests = destParam->getAllValueStrings();
        const bool choicesOk =
            sources.size() == 27 && sources[16] == "Rand/RAND+"
            && sources[17] == "Ctrl/BendW" && sources[18] == "Ctrl/Const"
            && sources[19] == "LFO/LFO 3"
            && sources[20] == "LFO/LFO 3 Half"
            && sources[21] == "LFO/LFO 3 Quarter"
            && sources[22] == "Ctrl/Expression"
            && sources[23] == "Ctrl/Foot"
            && sources[24] == "Macro/Macro 1"
            && sources[25] == "Macro/Macro 2"
            && sources[26] == "Macro/Macro 3"
            && dests.size() == 129
            && dests[45] == "Env/Amp Atk"
            && dests[59] == "Env/Aux Trig"
            && dests[17] == "Osc/Bend Range"
            && dests[13] == "Osc/Level Accent"
            && dests[23] == "Voices/Pan Spread"
            && dests[18] == "Osc/Aux OSC"
            && dests[76] == "LFO/LFO3Rate"
            && dests[77] == "LFO/LFO3Shape"
            && dests[78] == "LFO/LFO3Delay"
            && dests[79] == "LFO/LFO3Fade"
            && dests[80] == "LFO/LFO3FadeOut"
            && dests[128] == "Multi";
        std::cout << "choices=" << (choicesOk ? "ok" : "bad")
                  << " sources=" << sources.size() << " dests=" << dests.size()
                  << "\n";

        auto renderFreq = [&](int bendValue, int modSource, int modDest,
                              float modAmount, float bendRange)
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            set(*p, "shape", 0.0f);
            set(*p, "timbre", -1.0f);
            set(*p, "color", 0.0f);
            set(*p, "cutoff", 1200.0f);
            set(*p, "resonance", 0.0f);
            set(*p, "filterEnvAmount", 0.0f);
            set(*p, "velocityToCutoff", 0.0f);
            set(*p, "velocityToAmp", 0.0f);
            set(*p, "keytrack", 0.0f);
            set(*p, "ampAttack", 0.005f);
            set(*p, "ampDecay", 0.1f);
            set(*p, "ampSustain", 100.0f);
            set(*p, "masterFxEnabled", 0.0f);
            set(*p, "voiceCount", 1.0f);
            set(*p, "bendRange", bendRange);
            set(*p, "mod1Source", (float)modSource);
            set(*p, "mod1Dest", (float)modDest);
            set(*p, "mod1Amount", modAmount);
            p->setPlayConfigDetails(0, 2, 48000.0, 256);
            p->prepareToPlay(48000.0, 256);

            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::pitchWheel(1, bendValue), 0);
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

            int crossings = 0;
            float previous = 0.0f;
            int sampleIndex = 0;

            for (int block = 0; block < 200; ++block)
            {
                buffer.clear();
                p->processBlock(buffer, midi);
                midi.clear();
                const float* samples = buffer.getReadPointer(0);

                for (int i = 0; i < 256; ++i, ++sampleIndex)
                {
                    if (sampleIndex < 12000 || sampleIndex >= 36000)
                        continue;

                    if (previous <= 0.0f && samples[i] > 0.0f)
                        ++crossings;

                    previous = samples[i];
                }
            }

            return (double)crossings / 0.5;
        };

        const double centerHz = renderFreq(8192, 0, 0, 0.0f, 2.0f);
        const double bendHz = renderFreq(16383, 0, 0, 0.0f, 2.0f);
        const double bendModHz = renderFreq(16383, 17, 2, 100.0f, 2.0f);
        const double bendZeroHz = renderFreq(16383, 0, 0, 0.0f, 0.0f);
        const double bendAltHz = renderFreq(16383, 17, 2, 100.0f, 0.0f);
        const double bendRangeModHz =
            renderFreq(16383, 11, 17, 100.0f, 0.0f);
        const double expectedBendRangeMod = std::pow(2.0, 100.0 / 127.0);
        const bool pitchOk = std::abs(bendHz / centerHz - 1.12246) < 0.03
                             && std::abs(bendModHz / bendHz - 1.12246) < 0.03
                             && std::abs(bendZeroHz / centerHz - 1.0) < 0.03
                             && std::abs(bendAltHz / centerHz - 1.12246) < 0.03
                             && std::abs(bendRangeModHz / centerHz
                                         - expectedBendRangeMod) < 0.06;
        std::cout << std::fixed << std::setprecision(1)
                  << "pitchHz center=" << centerHz << " bend=" << bendHz
                  << " bendMod=" << bendModHz
                  << " bendRange0=" << bendZeroHz
                  << " bendAlt=" << bendAltHz
                  << " bendRangeMod=" << bendRangeModHz << " "
                  << (pitchOk ? "ok" : "bad") << "\n";

        auto renderAdsrRms = [&](float attackMod)
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            set(*p, "shape", 0.0f);
            set(*p, "cutoff", 1200.0f);
            set(*p, "filterEnvAmount", 0.0f);
            set(*p, "velocityToCutoff", 0.0f);
            set(*p, "velocityToAmp", 0.0f);
            set(*p, "ampAttack", 0.1f);
            set(*p, "ampDecay", 0.1f);
            set(*p, "ampSustain", 100.0f);
            set(*p, "masterFxEnabled", 0.0f);
            set(*p, "voiceCount", 1.0f);
            set(*p, "mod1Source", 11.0f);  // VEL
            set(*p, "mod1Dest", 45.0f);    // Env/Amp Atk
            set(*p, "mod1Amount", attackMod);
            p->setPlayConfigDetails(0, 2, 48000.0, 256);
            p->prepareToPlay(48000.0, 256);

            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)127), 0);
            double rms = 0.0;
            int count = 0;

            for (int block = 0; block < 50; ++block)
            {
                buffer.clear();
                p->processBlock(buffer, midi);
                midi.clear();

                if (block >= 25)
                {
                    rms += buffer.getRMSLevel(0, 0, 256);
                    ++count;
                }
            }

            return rms / (double)count;
        };

        const double attackBase = renderAdsrRms(0.0f);
        const double attackMod = renderAdsrRms(100.0f);
        const bool adsrOk = attackMod < attackBase * 0.5;
        std::cout << std::fixed << std::setprecision(4)
                  << "attackRms base=" << attackBase << " mod=" << attackMod
                  << " " << (adsrOk ? "ok" : "bad") << "\n";

        auto p = std::make_unique<MacroSixAudioProcessor>();
        set(*p, "shape", 0.0f);
        set(*p, "cutoff", 1200.0f);
        set(*p, "filterEnvAmount", 0.0f);
        set(*p, "velocityToCutoff", 0.0f);
        set(*p, "velocityToAmp", 0.0f);
        set(*p, "ampAttack", 0.005f);
        set(*p, "ampDecay", 0.05f);
        set(*p, "ampSustain", 20.0f);
        set(*p, "masterFxEnabled", 0.0f);
        set(*p, "voiceCount", 1.0f);
        set(*p, "mod1Source", 7.0f);  // MODW
        set(*p, "mod1Dest", 49.0f);   // Env/Amp Trig
        set(*p, "mod1Amount", 100.0f);
        p->setPlayConfigDetails(0, 2, 48000.0, 256);
        p->prepareToPlay(48000.0, 256);

        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

        auto renderRms = [&](int blocks, int ccValue, bool sendCc)
        {
            double sum = 0.0;

            for (int b = 0; b < blocks; ++b)
            {
                if (b == 0 && sendCc)
                    midi.addEvent(juce::MidiMessage::controllerEvent(1, 1, ccValue), 0);

                buffer.clear();
                p->processBlock(buffer, midi);
                midi.clear();
                sum += buffer.getRMSLevel(0, 0, 256);
            }

            return sum / (double)juce::jmax(1, blocks);
        };

        renderRms(50, 0, false);
        const double ampLow = renderRms(25, 0, false);
        const double ampTrig = renderRms(4, 127, true);
        const bool trigOk = ampTrig > ampLow * 1.5;
        std::cout << std::fixed << std::setprecision(4)
                  << "envTrig low=" << ampLow << " trig=" << ampTrig << " "
                  << (trigOk ? "ok" : "bad") << "\n";

        // Direct sequencer note mode (NOTES button): no matrix routing, and
        // the MIDI root note sets the pitch. A +12 semitone root change doubles
        // the frequency of the steady sequenced note.
        auto renderSeqRootHz = [&](int rootNote)
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            set(*p, "shape", 0.0f);
            set(*p, "timbre", -1.0f);
            set(*p, "color", 0.0f);
            set(*p, "cutoff", 12000.0f);
            set(*p, "resonance", 0.0f);
            set(*p, "filterEnvAmount", 0.0f);
            set(*p, "velocityToCutoff", 0.0f);
            set(*p, "velocityToAmp", 0.0f);
            set(*p, "keytrack", 0.0f);
            set(*p, "ampAttack", 0.002f);
            set(*p, "ampDecay", 0.1f);
            set(*p, "ampSustain", 100.0f);
            set(*p, "ampRelease", 0.02f);
            set(*p, "masterFxEnabled", 0.0f);
            set(*p, "voiceCount", 1.0f);
            set(*p, "unison", 1.0f);
            set(*p, "seqSync", 0.0f);
            set(*p, "seqRate", 0.1f);
            set(*p, "seqRange", 1.0f);
            set(*p, "seqNotesMode", 1.0f);

            for (int i = 1; i <= 5; ++i)
            {
                const auto stepId = "seqStep" + juce::String(i);
                const auto onId = "seqStepOn" + juce::String(i);
                set(*p, stepId.toRawUTF8(), 50.0f);
                set(*p, onId.toRawUTF8(), 1.0f);
            }

            p->setPlayConfigDetails(0, 2, 48000.0, 256);
            p->prepareToPlay(48000.0, 256);

            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            midi.addEvent(
                juce::MidiMessage::noteOn(1, rootNote, (juce::uint8)100), 0);

            int crossings = 0;
            float previous = 0.0f;
            int sampleIndex = 0;

            for (int block = 0; block < 200; ++block)
            {
                buffer.clear();
                p->processBlock(buffer, midi);
                midi.clear();
                const float* samples = buffer.getReadPointer(0);

                for (int i = 0; i < 256; ++i, ++sampleIndex)
                {
                    if (sampleIndex < 12000 || sampleIndex >= 36000)
                        continue;

                    if (previous <= 0.0f && samples[i] > 0.0f)
                        ++crossings;

                    previous = samples[i];
                }
            }

            return (double) crossings / 0.5;
        };

        const double seqRoot60 = renderSeqRootHz(60);
        const double seqRoot72 = renderSeqRootHz(72);
        const bool seqDirectOk =
            seqRoot60 > 100.0
            && std::abs(seqRoot72 / seqRoot60 - 2.0) < 0.08;
        std::cout << std::fixed << std::setprecision(1)
                  << "seqDirect root60=" << seqRoot60
                  << " root72=" << seqRoot72 << " "
                  << (seqDirectOk ? "ok" : "bad") << "\n";

        // Amount modulation (Matrix/MODnAm) and repeated-source slots. Both
        // paths must keep the exact modulation semantics after the slot
        // compaction/source cache optimisation.
        auto renderSlots = [](int source1, int dest1, float amount1,
                              int source2, int dest2, float amount2)
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            auto setP = [&](const char* id, float value)
            {
                if (auto* param = p->apvts.getParameter(id))
                    param->setValueNotifyingHost(param->convertTo0to1(value));
            };

            setP("shape", 0.0f);
            setP("cutoff", 12000.0f);
            setP("resonance", 0.0f);
            setP("filterEnvAmount", 0.0f);
            setP("velocityToCutoff", 0.0f);
            setP("velocityToAmp", 0.0f);
            setP("keytrack", 0.0f);
            setP("ampAttack", 0.002f);
            setP("ampDecay", 0.1f);
            setP("ampSustain", 100.0f);
            setP("ampRelease", 0.02f);
            setP("ampSat", 0.0f);
            setP("masterFxEnabled", 0.0f);
            setP("voiceCount", 1.0f);
            setP("unison", 1.0f);
            setP("mod1Source", (float)source1);
            setP("mod1Dest", (float)dest1);
            setP("mod1Amount", amount1);
            setP("mod2Source", (float)source2);
            setP("mod2Dest", (float)dest2);
            setP("mod2Amount", amount2);
            p->setPlayConfigDetails(0, 2, 48000.0, 256);
            p->prepareToPlay(48000.0, 256);

            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)127), 0);
            double rms = 0.0;
            int count = 0;

            for (int block = 0; block < 40; ++block)
            {
                buffer.clear();
                p->processBlock(buffer, midi);
                midi.clear();

                if (block >= 20)
                {
                    rms += buffer.getRMSLevel(0, 0, 256);
                    ++count;
                }
            }

            return rms / (double)juce::jmax(1, count);
        };

        // Choice 18 = Ctrl/Const, choice 38 = Amp/Volume, choice 90 = MOD2Am.
        const double rmsBase = renderSlots(0, 0, 0.0f, 18, 38, 0.0f);
        const double rmsAmountMod = renderSlots(18, 90, 50.0f, 18, 38, 0.0f);
        const double rmsSingle = renderSlots(0, 0, 0.0f, 18, 38, 20.0f);
        const double rmsSplit = renderSlots(18, 38, 10.0f, 18, 38, 10.0f);
        const double amountRatio =
            rmsAmountMod / juce::jmax(1.0e-9, rmsBase);
        const bool amountModOk =
            rmsBase > 1.0e-4 && std::abs(amountRatio - 1.5) < 0.15;
        const bool cacheOk =
            rmsSingle > 1.0e-4
            && std::abs(rmsSplit - rmsSingle) <= rmsSingle * 0.01;

        std::cout << "amountMod base=" << rmsBase
                  << " modded=" << rmsAmountMod
                  << " ratio=" << amountRatio
                  << " " << (amountModOk ? "ok" : "bad")
                  << " sourceCache single=" << rmsSingle
                  << " split=" << rmsSplit
                  << " " << (cacheOk ? "ok" : "bad") << "\n";

        return choicesOk && pitchOk && adsrOk && trigOk && seqDirectOk
                       && amountModOk && cacheOk
                   ? 0
                   : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-film-theme")
    {
#if KLANG_FILM_THEME
        auto proc = std::make_unique<MacroSixAudioProcessor>();
        auto editor = std::make_unique<MacroSixEditor>(*proc);

        const bool filmOn = editorUsesFilmTheme() && klangtheme::filmBase
                            && klangfont::filmFontActive();
        const int filmStateTheme =
            (int) proc->apvts.state.getProperty("theme", -1);

        auto snapshot = [&editor]()
        {
            return editor->createComponentSnapshot(editor->getLocalBounds());
        };
        editor->setThemeForSnapshot(polytheme::themeFilm);
        const auto firstFilm = snapshot();
        // A legacy snapshot theme index must not leave Film (KLANG is
        // Film-only): setThemeForSnapshot ignores the index.
        editor->setThemeForSnapshot(polytheme::themeMidDark);
        const bool stillFilm = editorUsesFilmTheme() && klangtheme::filmBase
                               && klangfont::filmFontActive();
        const auto secondFilm = snapshot();

        long long diff = 0;

        if (firstFilm.getWidth() != secondFilm.getWidth()
            || firstFilm.getHeight() != secondFilm.getHeight())
        {
            diff = (long long) 1 << 30;
        }
        else
        {
            const juce::Image::BitmapData da(
                firstFilm, juce::Image::BitmapData::readOnly);
            const juce::Image::BitmapData db(
                secondFilm, juce::Image::BitmapData::readOnly);

            for (int y = 0; y < firstFilm.getHeight(); ++y)
            {
                const auto* pa = da.getPixelPointer(0, y);
                const auto* pb = db.getPixelPointer(0, y);

                for (int x = 0; x < firstFilm.getWidth(); ++x)
                {
                    const auto* ca = reinterpret_cast<const juce::PixelARGB*>(
                        pa + x * da.pixelStride);
                    const auto* cb = reinterpret_cast<const juce::PixelARGB*>(
                        pb + x * db.pixelStride);

                    if (ca->getRed() != cb->getRed()
                        || ca->getGreen() != cb->getGreen()
                        || ca->getBlue() != cb->getBlue())
                        ++diff;
                }
            }
        }

        std::cout << "filmOn=" << (filmOn ? 1 : 0)
                  << " stillFilm=" << (stillFilm ? 1 : 0)
                  << " stateTheme=" << filmStateTheme
                  << " backDiff=" << diff << "\n";
        return filmOn && stillFilm
                       && filmStateTheme == polytheme::themeFilm
                       && diff == 0
                   ? 0
                   : 1;
#else
        std::cout << "film theme not compiled in\n";
        return 0;
#endif
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-film-cpu")
    {
        const auto guiFile =
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                .getChildFile("KLANG")
                .getChildFile("ui")
                .getChildFile("gui-state.json");
        const bool hadGuiFile = guiFile.existsAsFile();
        const juce::String savedGui =
            hadGuiFile ? guiFile.loadFileAsString() : juce::String();
        auto restoreGui = [&]
        {
            if (hadGuiFile)
                guiFile.replaceWithText(savedGui);
            else
                guiFile.deleteFile();
        };

        bool cpuActive = false;
        bool warningShown = false;
        bool normalGpu = false;

        {
            guiFile.getParentDirectory().createDirectory();
            guiFile.replaceWithText(
                "{ \"version\": 10, \"filmCpuFallback\": true, "
                "\"numbersMode\": 1, \"animationMode\": 2, "
                "\"filterAnim\": true, \"filterEnvAnim\": true, "
                "\"auxEnvAnim\": false, \"ampEnvAnim\": true }");

            auto proc = std::make_unique<MacroSixAudioProcessor>();
            auto editor = std::make_unique<MacroSixEditor>(*proc);
            cpuActive = editor->isFilmCpuFallbackActive();

            std::function<void(juce::Component&)> findWarning =
                [&findWarning, &warningShown](juce::Component& c)
            {
                if (auto* label = dynamic_cast<juce::Label*>(&c))
                {
                    if (label->isVisible() && label->getText().contains("CPU FALLBACK")
                        && label->getText().contains("FORCED"))
                        warningShown = true;
                }

                for (auto* child : c.getChildren())
                    if (child != nullptr)
                        findWarning(*child);
            };
            findWarning(*editor);
        }

        guiFile.replaceWithText(
            "{ \"version\": 10, \"filmCpuFallback\": false, "
            "\"numbersMode\": 1, \"animationMode\": 2 }");

        {
            auto proc = std::make_unique<MacroSixAudioProcessor>();
            auto editor = std::make_unique<MacroSixEditor>(*proc);
#if KLANG_CRT_GPU
            normalGpu = ! editor->isFilmCpuFallbackActive();
#else
            // The headless renderer is compiled CPU-only: without the forced
            // flag the automatic CPU fallback is still active by design.
            normalGpu = editor->isFilmCpuFallbackActive();
#endif
        }

        restoreGui();

        std::cout << "cpuFallbackForced=" << (cpuActive ? 1 : 0)
                  << " warningShown=" << (warningShown ? 1 : 0)
                  << " normalGpu=" << (normalGpu ? 1 : 0) << "\n";
        return cpuActive && warningShown && normalGpu ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-theme")
    {
        auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());
        auto* macro = dynamic_cast<MacroSixEditor*>(editor.get());

        if (macro == nullptr)
            return 1;

        const int theme = (int)processor->apvts.state.getProperty("theme", -1);
        const bool filmActive = editorUsesFilmTheme() && klangtheme::filmBase;

        std::cout << "theme=" << theme
                  << " filmActive=" << (filmActive ? 1 : 0) << "\n";

        juce::MemoryBlock state;
        processor->getStateInformation(state);
        const std::string xml((const char*)state.getData(), state.getSize());
        const std::string expectedTheme =
            "theme=\"" + std::to_string((int) polytheme::themeFilm) + "\"";
        const bool savedTheme = xml.find(expectedTheme) != std::string::npos;

        std::cout << "savedTheme=" << (savedTheme ? 1 : 0) << "\n";

        return theme == polytheme::themeFilm && filmActive && savedTheme ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-preset-theme")
    {
        auto editor =
            std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());
        auto* macro = dynamic_cast<MacroSixEditor*>(editor.get());

        if (macro == nullptr)
        {
            std::cout << "no editor\n";
            return 1;
        }

        juce::MemoryBlock state;
        processor->getStateInformation(state);
        const std::string xml((const char*)state.getData(), state.getSize());
        const std::string expectedTheme =
            "theme=\"" + std::to_string((int) polytheme::themeFilm) + "\"";
        const bool stateHasTheme = xml.find(expectedTheme) != std::string::npos;
        std::cout << "stateHasTheme=" << (stateHasTheme ? 1 : 0) << "\n";

        auto tmp = juce::File::getSpecialLocation(juce::File::tempDirectory)
                       .getChildFile("KLANG_theme_test.xml");
        macro->savePresetToFile(tmp);

        auto presetXml = juce::XmlDocument::parse(tmp);
        const bool presetHasTheme =
            presetXml != nullptr && presetXml->hasAttribute("theme");
        std::cout << "presetHasTheme=" << (presetHasTheme ? 1 : 0) << "\n";

        macro->loadPresetFromFile(tmp);
        const int themeAfterLoad =
            (int)processor->apvts.state.getProperty("theme", -1);
        std::cout << "themeAfterLoad=" << themeAfterLoad << "\n";

        tmp.deleteFile();
        return stateHasTheme && ! presetHasTheme
                       && themeAfterLoad == polytheme::themeFilm
                   ? 0
                   : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-preset-fade")
    {
        processor->setPlayConfigDetails(0, 2, sampleRate, blockSize);
        processor->prepareToPlay(sampleRate, blockSize);

        juce::AudioBuffer<float> buffer(2, blockSize);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

        auto render = [&](int blocks)
        {
            float peak = 0.0f;

            for (int b = 0; b < blocks; ++b)
            {
                buffer.clear();
                processor->processBlock(buffer, midi);
                midi.clear();
                peak = juce::jmax(peak,
                                  buffer.getMagnitude(0, buffer.getNumSamples()));
            }

            return peak;
        };

        const float fullPeak = render(20);
        processor->beginPresetFadeOut();
        render(4);
        const float mutedPeak = render(4);
        processor->endPresetFadeOut();
        const float backPeak = render(8);

        std::cout << "full=" << fullPeak << " muted=" << mutedPeak
                  << " back=" << backPeak << "\n";

        // Regression: switching from the Init preset (IR enabled, irLowCut
        // 53.04 Hz) to a tutorial preset (irLowCut 53.0 Hz) used to rebuild
        // the IR low-cut coefficients in place with the raw six-element
        // ArrayCoefficients set (wrong denominator layout), driving the
        // filter unstable for a few blocks: a full-scale noise burst followed
        // by silence. Every switched preset must stay finite, below the
        // limiter knee, and must not trigger the safety limiter.
        bool switchOk = true;
        const char* tutorialPresets[] = {
            "verification/presets/Tutorial/1 MasterFX Lab Mono.xml",
            "verification/presets/Tutorial/2 MasterFX Lab Stereo.xml"
        };

        auto loadPresetTree = [](const char* relative)
        {
            auto file = juce::File::getCurrentWorkingDirectory()
                            .getChildFile(relative);

            if (! file.existsAsFile())
                file = juce::File(relative);

            auto xml = juce::XmlDocument::parse(file);
            return xml != nullptr ? juce::ValueTree::fromXml(*xml)
                                  : juce::ValueTree();
        };

        const auto initTree = loadPresetTree("presets/Init.xml");

        for (const auto* presetPath : tutorialPresets)
        {
            const auto targetTree = loadPresetTree(presetPath);

            if (! initTree.isValid() || ! targetTree.isValid())
            {
                std::cout << "preset switch: preset missing\n";
                switchOk = false;
                continue;
            }

            auto switchProc = std::make_unique<MacroSixAudioProcessor>();
            switchProc->loadState(initTree);
            switchProc->setPlayConfigDetails(0, 2, sampleRate, blockSize);
            switchProc->prepareToPlay(sampleRate, blockSize);

            juce::AudioBuffer<float> switchBuffer(2, blockSize);
            juce::MidiBuffer switchMidi;
            switchMidi.addEvent(
                juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

            auto renderSwitch = [&](int blocks)
            {
                float peak = 0.0f;
                bool finite = true;

                for (int b = 0; b < blocks; ++b)
                {
                    switchBuffer.clear();
                    switchProc->processBlock(switchBuffer, switchMidi);
                    switchMidi.clear();

                    peak = juce::jmax(
                        peak, switchBuffer.getMagnitude(
                                  0, switchBuffer.getNumSamples()));

                    for (int ch = 0; ch < switchBuffer.getNumChannels(); ++ch)
                    {
                        const auto* data = switchBuffer.getReadPointer(ch);

                        for (int i = 0; i < switchBuffer.getNumSamples(); ++i)
                            if (! std::isfinite(data[i]))
                                finite = false;
                    }
                }

                return std::pair<float, bool> { peak, finite };
            };

            renderSwitch(32);
            switchProc->resetSafetyCounters();
            switchProc->loadPresetState(
                targetTree, juce::String(presetPath),
                "Load Preset " + juce::String(presetPath));
            const auto switched = renderSwitch(64);

            const bool thisOk =
                switched.second && switched.first < 0.8f
                && switchProc->getSafetyClampCount() == 0
                && switchProc->getSafetyNonFiniteCount() == 0;

            std::cout << "switch " << presetPath << ": peak="
                      << switched.first
                      << " finite=" << (switched.second ? 1 : 0)
                      << " clamps=" << switchProc->getSafetyClampCount()
                      << " nonFinite="
                      << switchProc->getSafetyNonFiniteCount() << "\n";
            switchOk = switchOk && thisOk;
        }

        return switchOk ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-mcp")
    {
        bool ok = true;
        const auto check = [&ok](bool condition, const char* label)
        {
            if (! condition)
            {
                ok = false;
                std::cout << "FAIL " << label << "\n";
            }
        };

        // Version comparison / GitHub release tag parsing.
        check(klangupdate::compareVersions("v1.7.3", "1.7.2") > 0,
              "update version newer");
        check(klangupdate::compareVersions("v1.7.2", "1.7.2") == 0,
              "update version equal");
        check(klangupdate::compareVersions("1.7.2", "1.7.3") < 0,
              "update version older");
        check(klangupdate::latestTagFromJson(
                  "{\"tag_name\":\"v1.7.3\"}") == "v1.7.3",
              "update tag parse");
        check(klangupdate::latestTagFromAtomFeed(
                  "<?xml version=\"1.0\"?><feed>"
                  "<link rel=\"alternate\" href=\"https://github.com/x/y/releases\"/>"
                  "<entry><title>KLANG 1.7.3</title>"
                  "<link rel=\"alternate\" type=\"text/html\" "
                  "href=\"https://github.com/studioBischof/KLANG/releases/tag/v1.7.3\"/>"
                  "</entry>"
                  "<entry><title>KLANG 1.7.2</title>"
                  "<link rel=\"alternate\" type=\"text/html\" "
                  "href=\"https://github.com/studioBischof/KLANG/releases/tag/v1.7.2\"/>"
                  "</entry></feed>") == "v1.7.3",
              "update atom feed parse");

        // Protocol handler with a fake tool.
        klangmcp::ServerCallbacks cb;
        cb.serverName = "TestServer";
        cb.serverVersion = "9.9";
        cb.listTools = []
        {
            return std::vector<klangmcp::Tool> {
                { "echo", "Echo test",
                  klangmcp::schemaObject(
                      { { "text", klangmcp::schemaString() } },
                      { "text" }) }
            };
        };
        cb.callTool = [](const juce::String& name, const juce::var& args)
        {
            if (name != "echo")
                return klangmcp::ToolResult::error("unknown tool");

            auto* obj = args.getDynamicObject();
            auto* out = new juce::DynamicObject();
            out->setProperty("echo",
                             obj != nullptr
                                 ? obj->getProperty("text").toString()
                                 : juce::String());
            return klangmcp::ToolResult::okJson(juce::var(out));
        };

        juce::var response;
        bool hasResponse = klangmcp::HttpServer::processRequest(
            juce::JSON::parse(
                "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\","
                "\"params\":{\"protocolVersion\":\"2025-06-18\"}}"),
            cb, response);
        check(hasResponse
                  && response["result"]["serverInfo"]["name"].toString()
                         == "TestServer",
              "mcp initialize");
        hasResponse = klangmcp::HttpServer::processRequest(
            juce::JSON::parse(
                "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}"),
            cb, response);
        const auto* toolsArray =
            hasResponse ? response["result"]["tools"].getArray() : nullptr;
        check(toolsArray != nullptr && toolsArray->size() == 1
                  && (*toolsArray)[0]["name"].toString() == "echo",
              "mcp tools/list");
        hasResponse = klangmcp::HttpServer::processRequest(
            juce::JSON::parse(
                "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\","
                "\"params\":{\"name\":\"echo\",\"arguments\":{\"text\":"
                "\"hello\"}}}"),
            cb, response);
        check(hasResponse
                  && response["result"]["structuredContent"]["echo"]
                             .toString()
                         == "hello",
              "mcp tools/call");
        hasResponse = klangmcp::HttpServer::processRequest(
            juce::JSON::parse(
                "{\"jsonrpc\":\"2.0\",\"method\":"
                "\"notifications/initialized\"}"),
            cb, response);
        check(! hasResponse, "mcp notification");

        // Real local HTTP round trip on an ephemeral port.
        {
            klangmcp::HttpServer server;
            check(server.start(0, cb), "mcp http start");
            check(server.isRunning() && server.getPort() > 0,
                  "mcp http port");

            const juce::String body =
                "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\","
                "\"params\":{\"name\":\"echo\",\"arguments\":{\"text\":"
                "\"hello\"}}}";
            const juce::String request =
                "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\n"
                "Content-Type: application/json\r\nContent-Length: "
                + juce::String(body.getNumBytesAsUTF8())
                + "\r\nConnection: close\r\n\r\n" + body;

            juce::StreamingSocket client;
            check(client.connect("127.0.0.1", server.getPort(), 2000),
                  "mcp http connect");

            if (client.isConnected())
            {
                const auto utf8 = request.toRawUTF8();
                const int total = (int) std::strlen(utf8);
                int sent = 0;
                while (sent < total)
                {
                    const int n = client.write(utf8 + sent, total - sent);
                    if (n <= 0)
                        break;
                    sent += n;
                }

                juce::String reply;
                char buffer[2048];
                for (int guard = 0; guard < 20; ++guard)
                {
                    if (client.waitUntilReady(true, 1500) <= 0)
                        break;
                    const int n = client.read(buffer, (int) sizeof(buffer), false);
                    if (n <= 0)
                        break;
                    reply += juce::String::fromUTF8(buffer, n);
                }

                check(reply.contains("200 OK") && reply.contains("\"echo\"")
                          && reply.contains("hello"),
                      "mcp http response");
            }

            server.stop();
            check(! server.isRunning(), "mcp http stop");
        }

        // KLANG tool surface directly on a processor instance.
        {
            auto proc = std::make_unique<MacroSixAudioProcessor>();
            KlangMcp mcp(*proc);

            auto call = [&mcp](const char* name, const char* json)
            {
                return mcp.handleToolForTests(name, juce::JSON::parse(json));
            };

            auto r = call("get_info", "{}");
            check(! r.isError && r.structured["product"].toString() == "KLANG",
                  "klang get_info");

            r = call("list_parameters", "{\"filter\":\"cutoff\"}");
            const auto* params =
                r.structured["parameters"].getArray();
            check(! r.isError && params != nullptr && params->size() >= 1,
                  "klang list_parameters filter");

            r = call("list_models", "{}");
            check(! r.isError
                      && r.structured["models"].getArray() != nullptr
                      && r.structured["models"].getArray()->size() == 108,
                  "klang list_models");

            r = call("set_parameter",
                     "{\"id\":\"cutoff\",\"value\":5000}");
            check(! r.isError && (bool) r.structured["ok"],
                  "klang set_parameter cutoff");
            check(std::abs(proc->apvts.getRawParameterValue("cutoff")->load()
                           - 5000.0f)
                      < 1.0f,
                  "klang cutoff value applied");

            r = call("set_parameter",
                     "{\"id\":\"filterType\",\"value\":\"LP Cascade 24 dB\"}");
            check(! r.isError && (bool) r.structured["ok"]
                      && std::abs(proc->apvts.getRawParameterValue("filterType")
                                      ->load()
                                  - 10.0f)
                             < 0.01f,
                  "klang set_parameter choice name");

            r = call("set_parameters",
                     "{\"parameters\":{\"cutoff\":4200,\"resonance\":0.25}}");
            check(! r.isError && (bool) r.structured["ok"]
                      && std::abs(proc->apvts.getRawParameterValue("resonance")
                                      ->load()
                                  - 0.25f)
                             < 0.01f,
                  "klang set_parameters batch");

            r = call("set_model", "{\"modelId\":\"plaits/chords\"}");
            check(! r.isError
                      && r.structured["stableId"].toString()
                             == "plaits/chords",
                  "klang set_model");

            proc->setPlayConfigDetails(0, 2, sampleRate, blockSize);
            proc->prepareToPlay(sampleRate, blockSize);
            const auto noteCountBefore = proc->getNoteOnCount();
            r = call("note_on", "{\"note\":60,\"velocity\":100}");
            check(! r.isError && (bool) r.structured["sent"],
                  "klang note_on tool");

            juce::AudioBuffer<float> buffer(2, blockSize);
            juce::MidiBuffer emptyMidi;
            buffer.clear();
            proc->processBlock(buffer, emptyMidi);
            check(proc->getNoteOnCount() > noteCountBefore,
                  "klang note_on reaches processor MIDI");

            r = call("note_off", "{\"note\":60}");
            check(! r.isError && (bool) r.structured["sent"],
                  "klang note_off tool");

            r = call("all_notes_off", "{}");
            check(! r.isError && (bool) r.structured["ok"],
                  "klang all_notes_off tool");

            r = call("list_presets", "{}");
            check(! r.isError
                      && r.structured["presets"].getArray() != nullptr,
                  "klang list_presets");
        }

        std::cout << "mcp check " << (ok ? "OK" : "FAILED") << "\n";
        return ok ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--probe-preset-switch")
    {
        auto loadTree = [](const juce::String& presetName)
        {
            auto file = juce::File::getCurrentWorkingDirectory()
                            .getChildFile(presetName);

            if (! file.existsAsFile())
                file = juce::File(presetName);

            auto xml = juce::XmlDocument::parse(file);
            return xml != nullptr ? juce::ValueTree::fromXml(*xml)
                                  : juce::ValueTree();
        };

        const juce::String startName =
            argc > 2 ? argv[2] : "presets/Init.xml";
        const juce::String targetName =
            argc > 3 ? argv[3]
                     : "verification/presets/Tutorial/1 MasterFX Lab Mono.xml";
        const double seconds = argc > 4 ? parseDoubleArg(argv[4], 2.0) : 2.0;

        auto startTree = loadTree(startName);
        auto targetTree = loadTree(targetName);

        if (! startTree.isValid() || ! targetTree.isValid())
        {
            std::cerr << "preset not found\n";
            return 1;
        }

        processor->loadState(startTree);
        processor->setPlayConfigDetails(0, 2, sampleRate, blockSize);
        processor->prepareToPlay(sampleRate, blockSize);
        processor->resetSafetyCounters();

        juce::AudioBuffer<float> buffer(2, blockSize);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

        auto render = [&](int blocks, const char* label, bool trace = false)
        {
            float peak = 0.0f;
            double rmsSum = 0.0;
            float lastPeak = 0.0f;
            int nonFiniteBlocks = 0;

            for (int b = 0; b < blocks; ++b)
            {
                buffer.clear();
                processor->processBlock(buffer, midi);
                midi.clear();

                const float blockPeak =
                    buffer.getMagnitude(0, buffer.getNumSamples());
                float blockNonFinite = 0.0f;

                for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                {
                    const auto* data = buffer.getReadPointer(ch);

                    for (int i = 0; i < buffer.getNumSamples(); ++i)
                        if (! std::isfinite(data[i]))
                            blockNonFinite = 1.0f;
                }

                if (blockNonFinite > 0.0f)
                    ++nonFiniteBlocks;

                if (trace && (b < 8 || blockPeak > 0.5f))
                    std::cout << "  block " << b << " peak=" << blockPeak
                              << " rms="
                              << buffer.getRMSLevel(0, 0,
                                                    buffer.getNumSamples())
                              << "\n";

                peak = juce::jmax(peak, blockPeak);
                rmsSum += (double) buffer.getRMSLevel(0, 0,
                                                       buffer.getNumSamples());
                lastPeak = blockPeak;
            }

            std::cout << label << ": peak=" << peak
                      << " avgRms=" << rmsSum / (double) juce::jmax(1, blocks)
                      << " lastPeak=" << lastPeak
                      << " nonFiniteBlocks=" << nonFiniteBlocks << "\n";
            return peak;
        };

        render(32, "before");
        processor->loadPresetState(targetTree, targetName,
                                   "Load Preset " + targetName);
        render(juce::jmax(1, (int) std::lround(seconds * sampleRate / blockSize)),
               "after", true);

        std::cout << "safety: nonFinite=" << processor->getSafetyNonFiniteCount()
                  << " filterResets=" << processor->getSafetyFilterResetCount()
                  << " clamps=" << processor->getSafetyClampCount() << "\n";
        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-undo")
    {
        auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());
        auto* um = processor->apvts.undoManager;
        std::cout << "editor canUndo=" << (um != nullptr && um->canUndo()) << "\n";

        auto value = processor->apvts.getParameterAsValue("cutoff");

        std::cout << "before=" << (float)value.getValue()
                  << " canUndo=" << (um != nullptr && um->canUndo()) << "\n";

        value.setValue(1234.0);

        std::cout << "after=" << (float)value.getValue()
                  << " canUndo=" << (um != nullptr && um->canUndo()) << "\n";

        if (um != nullptr)
            um->undo();

        std::cout << "undo=" << (float)value.getValue()
                  << " canRedo=" << (um != nullptr && um->canRedo()) << "\n";

        if (um != nullptr)
            um->redo();

        std::cout << "redo=" << (float)value.getValue() << "\n";

        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-preset-undo")
    {
        auto editor =
            std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());
        auto* macro = dynamic_cast<MacroSixEditor*>(editor.get());
        auto* um = processor->apvts.undoManager;

        if (macro == nullptr || um == nullptr)
        {
            std::cout << "no editor/undo manager\n";
            return 1;
        }

        auto findPreset = [](const char* relative)
        {
            auto file = juce::File::getCurrentWorkingDirectory()
                            .getChildFile(relative);

            if (!file.existsAsFile())
                file = juce::File(relative);

            return file;
        };

        auto presetA =
            findPreset("verification/presets/Tutorial/1 MasterFX Lab Mono.xml");
        auto presetB =
            findPreset("verification/presets/Tutorial/2 MasterFX Lab Stereo.xml");

        if (!presetA.existsAsFile() || !presetB.existsAsFile())
        {
            std::cerr << "preset undo test presets not found\n";
            return 1;
        }

        auto cutoffValue = [&processor]
        {
            return processor->apvts.getRawParameterValue("cutoff")->load();
        };

        macro->loadPresetFromFile(presetA);
        const float cutoffA = cutoffValue();

        um->beginNewTransaction();

        if (auto* p = processor->apvts.getParameter("cutoff"))
            p->setValueNotifyingHost(p->convertTo0to1(cutoffA + 800.0f));

        // Flush the pending parameter value through the normal APVTS path so
        // the tweak becomes its own undo transaction.
        processor->apvts.copyState();

        const float tweaked = cutoffValue();
        const auto beforePreset =
            processor->apvts.state.getProperty("preset", "").toString();
        const auto beforeDescription =
            processor->apvts.state.getProperty("description", "").toString();
        const auto beforeTutorial =
            processor->apvts.state.getProperty("tutorial", "").toString();

        macro->loadPresetFromFile(presetB);
        const float cutoffB = cutoffValue();
        const auto afterPreset =
            processor->apvts.state.getProperty("preset", "").toString();
        const auto afterDescription =
            processor->apvts.state.getProperty("description", "").toString();
        const auto afterTutorial =
            processor->apvts.state.getProperty("tutorial", "").toString();

        const bool presetChanged =
            std::abs(cutoffB - tweaked) > 1.0f
            && afterPreset != beforePreset;

        um->undo();
        const bool undoPresetOk =
            std::abs(cutoffValue() - tweaked) < 0.01f
            && processor->apvts.state.getProperty("preset", "").toString()
                   == beforePreset
            && processor->apvts.state.getProperty("description", "").toString()
                   == beforeDescription
            && processor->apvts.state.getProperty("tutorial", "").toString()
                   == beforeTutorial;

        um->undo();
        const bool undoParameterOk =
            std::abs(cutoffValue() - cutoffA) < 0.01f
            && processor->apvts.state.getProperty("preset", "").toString()
                   == beforePreset;

        um->redo();
        const bool redoParameterOk = std::abs(cutoffValue() - tweaked) < 0.01f;

        um->redo();
        const bool redoPresetOk =
            std::abs(cutoffValue() - cutoffB) < 0.01f
            && processor->apvts.state.getProperty("preset", "").toString()
                   == afterPreset
            && processor->apvts.state.getProperty("description", "").toString()
                   == afterDescription
            && processor->apvts.state.getProperty("tutorial", "").toString()
                   == afterTutorial;

        std::cout << "presetChanged=" << (presetChanged ? "yes" : "no")
                  << " undoPreset=" << (undoPresetOk ? "yes" : "no")
                  << " undoParameter=" << (undoParameterOk ? "yes" : "no")
                  << " redoParameter=" << (redoParameterOk ? "yes" : "no")
                  << " redoPreset=" << (redoPresetOk ? "yes" : "no")
                  << "\n";

        return presetChanged && undoPresetOk && undoParameterOk
                       && redoParameterOk && redoPresetOk
                   ? 0
                   : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-preset-title")
    {
        const juce::String presetName = argc > 2 ? argv[2] : "Rings.xml";

        // Simulate a host project that remembers the selected preset.
        processor->apvts.state.setProperty("preset", presetName, nullptr);

        juce::MemoryBlock state;
        processor->getStateInformation(state);

        {
            auto editor =
                std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());
            auto* macro = dynamic_cast<MacroSixEditor*>(editor.get());

            std::cout << "selected="
                      << (macro != nullptr ? macro->selectedPresetName() : juce::String())
                      << "\n";
        }

        // Simulate a host restoring the state after the editor already exists.
        auto second = std::make_unique<MacroSixAudioProcessor>();
        auto editor =
            std::unique_ptr<juce::AudioProcessorEditor>(second->createEditor());
        auto* macro = dynamic_cast<MacroSixEditor*>(editor.get());

        second->setStateInformation((const void*)state.getData(),
                                    (int)state.getSize());

        if (macro != nullptr)
            macro->syncPresetSelection();

        std::cout << "restored="
                  << (macro != nullptr ? macro->selectedPresetName() : juce::String())
                  << "\n";

        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-preset")
    {
        const juce::String presetName = argc > 2 ? argv[2] : "Basic Saw.xml";
        auto presetFile = juce::File::getCurrentWorkingDirectory().getChildFile(presetName);

        if (!presetFile.existsAsFile())
            presetFile = juce::File(presetName);

        auto setPresetParam = [&](const char* id, float value)
        {
            if (auto* p = processor->apvts.getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(value));
        };

        // Deliberately non-default values before loading an old preset.
        setPresetParam("velocityToAmp", 0.0f);
        setPresetParam("oscTrigger", 1.0f);
        setPresetParam("ladderSubtype", 5.0f);

        auto xml = juce::XmlDocument::parse(presetFile);

        if (xml == nullptr)
        {
            std::cerr << "Could not read preset " << presetFile.getFullPathName() << "\n";
            return 1;
        }

        processor->loadState(juce::ValueTree::fromXml(*xml));

        auto value = [&](const char* id)
        {
            return processor->apvts.getRawParameterValue(id)->load();
        };

        std::cout << "velocityToAmp=" << value("velocityToAmp")
                  << " oscTrigger=" << value("oscTrigger")
                  << " ladderSubtype=" << value("ladderSubtype")
                  << " lfoShape=" << value("lfoShape")
                  << " filterType=" << value("filterType") << "\n";

        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-value-label")
    {
        auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());
        editor->setSize(1220, 696);
        editor->resized();

        auto findKnobByParam = [](auto&& self, juce::Component& c,
                                  const juce::String& id) -> MacroSixKnob*
        {
            if (auto* knob = dynamic_cast<MacroSixKnob*>(&c))
                if (knob->getParameterId() == id)
                    return knob;

            for (auto* child : c.getChildren())
                if (auto* found = self(self, *child, id))
                    return found;

            return nullptr;
        };

        auto checkKnob = [&](const juce::String& paramId) -> bool
        {
            auto* knob = findKnobByParam(findKnobByParam, *editor, paramId);

            if (knob == nullptr)
            {
                std::cout << paramId << ": knob not found\n";
                return false;
            }

            // Independent of the user's saved GUI preference.
            knob->setValuesEnabled(true);

            juce::Slider* slider = nullptr;
            std::vector<juce::Label*> labels;

            for (auto* child : knob->getChildren())
            {
                if (auto* l = dynamic_cast<juce::Label*>(child))
                    labels.push_back(l);

                if (auto* s = dynamic_cast<juce::Slider*>(child))
                    slider = s;
            }

            if (labels.empty() || slider == nullptr || !slider->onDragStart)
            {
                std::cout << paramId << ": parts missing\n";
                return false;
            }

            std::vector<juce::String> before;
            before.reserve(labels.size());
            for (auto* l : labels)
                before.push_back(l->getText());

            slider->onDragStart();
            slider->setValue(slider->proportionOfLengthToValue(0.5),
                             juce::dontSendNotification);

            if (slider->onValueChange)
                slider->onValueChange();

            const auto expected = slider->getTextFromValue(slider->getValue());
            bool shown = false;
            for (auto* l : labels)
                if (l->getText() == expected)
                    shown = true;

            slider->onDragEnd();

            bool restored = true;
            for (size_t i = 0; i < labels.size(); ++i)
                if (labels[i]->getText() != before[i])
                    restored = false;

            std::cout << paramId << ": value=" << expected
                      << " shown=" << (shown ? "yes" : "no")
                      << " restored=" << (restored ? "yes" : "no") << "\n";

            return shown && restored;
        };

        // Voices keeps its centre value visible by design (not a drag label).
        const bool ok = checkKnob("keytrack") && checkKnob("cutoff");
        return ok ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-title-values")
    {
        auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());
        editor->setSize(1220, 696);
        editor->resized();
        editor->setVisible(true);

        auto findKnobByParam = [](auto&& self, juce::Component& c,
                                  const juce::String& id) -> MacroSixKnob*
        {
            if (auto* knob = dynamic_cast<MacroSixKnob*>(&c))
                if (knob->getParameterId() == id)
                    return knob;

            for (auto* child : c.getChildren())
                if (auto* found = self(self, *child, id))
                    return found;

            return nullptr;
        };

        auto collectTitleLabels = [](auto&& self, juce::Component& c,
                                     std::vector<juce::Label*>& out) -> void
        {
            if (auto* label = dynamic_cast<juce::Label*>(&c))
            {
                bool inKnob = false;

                for (auto* p = label->getParentComponent(); p != nullptr;
                     p = p->getParentComponent())
                    if (dynamic_cast<MacroSixKnob*>(p) != nullptr)
                        inKnob = true;

                if (! inKnob && label->isVisible())
                    out.push_back(label);
            }

            for (auto* child : c.getChildren())
                if (child != nullptr)
                    self(self, *child, out);
        };

        auto* knob = findKnobByParam(findKnobByParam, *editor, "timbre");

        if (knob == nullptr)
        {
            std::cout << "timbre knob not found\n";
            return 1;
        }

        knob->setValuesEnabled(true);

        juce::Slider* slider = nullptr;
        for (auto* child : knob->getChildren())
            if (auto* s = dynamic_cast<juce::Slider*>(child))
                slider = s;

        if (slider == nullptr || !slider->onDragStart)
        {
            std::cout << "slider not found\n";
            return 1;
        }

        std::vector<juce::Label*> labels;
        collectTitleLabels(collectTitleLabels, *editor, labels);
        std::vector<juce::String> before;
        before.reserve(labels.size());
        for (auto* l : labels)
            before.push_back(l->getText());

        slider->onDragStart();
        slider->setValue(slider->proportionOfLengthToValue(0.5),
                         juce::dontSendNotification);

        if (slider->onValueChange)
            slider->onValueChange();

        const auto expected = slider->getTextFromValue(slider->getValue());
        bool shown = false;

        for (auto* l : labels)
            if (l->getText() == expected
                || l->getText().endsWith("  " + expected))
                shown = true;

        slider->onDragEnd();

        bool restored = true;
        for (size_t i = 0; i < labels.size(); ++i)
            if (labels[i]->getText() != before[i])
                restored = false;

        std::cout << "title value=" << expected
                  << " shown=" << (shown ? "yes" : "no")
                  << " restored=" << (restored ? "yes" : "no") << "\n";

        return (shown && restored) ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-numbers-mode")
    {
        // Clicking the overlay's Hidden button saves the global GUI state;
        // back it up and restore it after the check so running the test
        // suite never changes the user's UI preference.
        const auto guiStateFile =
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                .getChildFile("KLANG")
                .getChildFile("ui")
                .getChildFile("gui-state.json");
        const bool hadGuiState = guiStateFile.existsAsFile();
        const juce::String savedGuiState =
            hadGuiState ? guiStateFile.loadFileAsString() : juce::String();
        auto restoreGuiState = [&]
        {
            if (hadGuiState)
                guiStateFile.replaceWithText(savedGuiState);
            else
                guiStateFile.deleteFile();
        };

        auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());
        editor->setSize(1220, 696);
        editor->resized();
        editor->setVisible(true);

        auto findButton = [](auto&& self, juce::Component& c,
                             const juce::String& text) -> juce::TextButton*
        {
            if (auto* button = dynamic_cast<juce::TextButton*>(&c))
                if (button->getButtonText().equalsIgnoreCase(text))
                    return button;

            for (auto* child : c.getChildren())
                if (auto* found = self(self, *child, text))
                    return found;

            return nullptr;
        };

        if (auto* open = findButton(findButton, *editor, "..."))
            if (open->onClick)
                open->onClick();

        if (auto* hide = findButton(findButton, *editor, "Hidden"))
        {
            if (hide->onClick)
                hide->onClick();
        }
        else
        {
            restoreGuiState();
            std::cout << "hide button not found\n";
            return 1;
        }

        auto findKnobByParam = [](auto&& self, juce::Component& c,
                                  const juce::String& id) -> MacroSixKnob*
        {
            if (auto* knob = dynamic_cast<MacroSixKnob*>(&c))
                if (knob->getParameterId() == id)
                    return knob;

            for (auto* child : c.getChildren())
                if (auto* found = self(self, *child, id))
                    return found;

            return nullptr;
        };

        // Voices keeps its centre value visible by design; Cutoff is an
        // ordinary knob whose drag readout must be hidden in "Hidden" mode.
        auto* knob = findKnobByParam(findKnobByParam, *editor, "cutoff");

        if (knob == nullptr)
        {
            restoreGuiState();
            std::cout << "knob not found\n";
            return 1;
        }

        juce::Slider* slider = nullptr;
        std::vector<juce::Label*> labels;

        for (auto* child : knob->getChildren())
        {
            if (auto* l = dynamic_cast<juce::Label*>(child))
                labels.push_back(l);

            if (auto* s = dynamic_cast<juce::Slider*>(child))
                slider = s;
        }

        if (slider == nullptr || !slider->onDragStart)
        {
            restoreGuiState();
            std::cout << "slider not found\n";
            return 1;
        }

        slider->onDragStart();
        slider->setValue(slider->proportionOfLengthToValue(0.5),
                         juce::dontSendNotification);

        if (slider->onValueChange)
            slider->onValueChange();

        const auto expected = slider->getTextFromValue(slider->getValue());
        bool valueShown = false;

        for (auto* l : labels)
            if (l->getText() == expected)
                valueShown = true;

        slider->onDragEnd();
        restoreGuiState();

        std::cout << "mode=hide value=" << expected
                  << " shown=" << (valueShown ? "yes" : "no") << "\n";

        return valueShown ? 1 : 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--timer-test")
    {
        // Measures the pacing a juce::Timer at startTimerHz(60) actually
        // delivers on the message thread (the scope's repaint clock) and
        // simulates how those paint instants land on ideal vsync grids.
        // A paint that slips past its slot leaves the previous frame on
        // screen for an extra slot - the periodic micro-stutter pattern.
        const int seconds = argc > 2 ? juce::jmax(1, parseIntArg(argv[2])) : 10;

        struct Probe final : juce::Timer
        {
            void timerCallback() override
            {
                times.push_back(juce::Time::getMillisecondCounterHiRes());
            }

            std::vector<double> times;
        };

        Probe probe;
        probe.startTimerHz(60);

        struct Stopper final : juce::Timer
        {
            void timerCallback() override
            {
                stopTimer();
                juce::MessageManager::getInstance()->stopDispatchLoop();
            }
        };

        Stopper stopper;
        stopper.startTimer(seconds * 1000);
        juce::MessageManager::getInstance()->runDispatchLoop();
        probe.stopTimer();

        if (probe.times.size() < 3)
        {
            std::cout << "timer-test: only " << probe.times.size() << " ticks\n";
            return 1;
        }

        double minInterval = 1.0e9, maxInterval = 0.0, sum = 0.0;
        int over18 = 0, over20 = 0, over24 = 0, over32 = 0;

        for (size_t i = 1; i < probe.times.size(); ++i)
        {
            const double dt = probe.times[i] - probe.times[i - 1];
            minInterval = juce::jmin(minInterval, dt);
            maxInterval = juce::jmax(maxInterval, dt);
            sum += dt;
            over18 += dt > 18.0;
            over20 += dt > 20.0;
            over24 += dt > 24.0;
            over32 += dt > 32.0;
        }

        const double mean = sum / (double)(probe.times.size() - 1);
        const double span = probe.times.back() - probe.times.front();
        std::cout << "timer-test: ticks=" << probe.times.size()
                  << " mean=" << mean << "ms (" << (1000.0 / mean) << " Hz)"
                  << " min=" << minInterval << " max=" << maxInterval
                  << " spanRate=" << ((double)(probe.times.size() - 1) / span * 1000.0)
                  << " Hz >18ms=" << over18 << " >20ms=" << over20
                  << " >24ms=" << over24 << " >32ms=" << over32 << "\n";

        for (const double refresh : { 60.0, 120.0, 144.0 })
        {
            const double slot = 1000.0 / refresh;
            const double t0 = probe.times.front();

            // Slot index at which each paint first becomes visible.
            std::vector<long long> visible;
            visible.reserve(probe.times.size());

            for (const double t : probe.times)
                visible.push_back((long long) ((t - t0 + slot - 1.0e-6) / slot));

            long long frames1 = 0, frames2 = 0, frames3plus = 0, neverShown = 0;

            for (size_t i = 1; i < visible.size(); ++i)
            {
                const long long shown = visible[i] - visible[i - 1];

                if (shown <= 0)
                    ++neverShown;
                else if (shown == 1)
                    ++frames1;
                else if (shown == 2)
                    ++frames2;
                else
                    ++frames3plus;
            }

            std::cout << "  vsync " << refresh << " Hz: 1-slot=" << frames1
                      << " 2-slot=" << frames2 << " 3+slot=" << frames3plus
                      << " neverShown=" << neverShown << "\n";
        }

        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-lfo3-ui")
    {
        const juce::String outName = argc > 2 ? argv[2] : "klang-lfo3-ui.png";
        const bool explicitOutPath = argc > 2;
        const int theme = argc > 3 ? parseIntArg(argv[3]) : 0;
        auto uiProcessor = std::make_unique<MacroSixAudioProcessor>();
        uiProcessor->apvts.state.setProperty("theme", theme, nullptr);
        auto editor = std::make_unique<MacroSixEditor>(*uiProcessor);
        editor->setSize(1220, 696);
        editor->setVisible(true);

        SectionTitleSwitch* lfoSwitch = nullptr;
        std::function<void(juce::Component&)> findSwitch = [&](juce::Component& c)
        {
            if (auto* s = dynamic_cast<SectionTitleSwitch*>(&c))
            {
                auto texts = s->currentTitleTexts();

                if (texts.size() == 3 && texts[0].removeCharacters(" ")
                        == "LFO1"
                    && texts[1].removeCharacters(" ") == "LFO2"
                    && texts[2].removeCharacters(" ") == "LFO3")
                    lfoSwitch = s;
            }

            for (auto* child : c.getChildren())
                findSwitch(*child);
        };
        findSwitch(*editor);

        bool titlesOk = lfoSwitch != nullptr;

        if (lfoSwitch != nullptr && lfoSwitch->onSelect)
            lfoSwitch->onSelect(2);

        const auto dump = editor->dumpLayout();
        bool lfo3Visible = false;
        bool othersHidden = true;
        auto* rootObj = dump.getDynamicObject();
        auto* sections = rootObj != nullptr
                             ? rootObj->getProperty("sections").getArray()
                             : nullptr;

        if (sections != nullptr)
        {
            for (const auto& entry : *sections)
            {
                auto* obj = entry.getDynamicObject();

                if (obj == nullptr)
                    continue;

                const auto id = obj->getProperty("id").toString();
                const bool visible = (bool) obj->getProperty("visible");

                if (id == "lfo3" && visible)
                {
                    lfo3Visible = true;

                    if (auto* frame =
                            obj->getProperty("frame").getDynamicObject())
                    {
                        if ((int) frame->getProperty("w") <= 0)
                            lfo3Visible = false;
                    }
                }
                else if ((id == "lfo" || id == "lfo2") && visible)
                {
                    othersHidden = false;
                }
            }
        }

        const auto image =
            editor->createComponentSnapshot(editor->getLocalBounds());
        // Default snapshot goes to the temp folder so running the headless
        // pipeline never leaves files in the working tree.
        const auto outFile = explicitOutPath
                                 ? (juce::File::isAbsolutePath(outName)
                                        ? juce::File(outName)
                                        : juce::File::getCurrentWorkingDirectory()
                                              .getChildFile(outName))
                                 : juce::File::getSpecialLocation(
                                       juce::File::tempDirectory)
                                       .getChildFile(outName);
        outFile.deleteFile();
        juce::FileOutputStream stream(outFile);

        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream(image, stream);

        const bool ok = titlesOk && lfo3Visible && othersHidden;
        std::cout << "titles=" << (titlesOk ? "ok" : "bad")
                  << " lfo3Visible=" << (lfo3Visible ? "yes" : "no")
                  << " othersHidden=" << (othersHidden ? "yes" : "no")
                  << " snapshot=" << outFile.getFullPathName() << "\n";
        return ok ? 0 : 1;
    }

    // Measures all Braids/Plaits models in the Init preset with the master FX
    // chain switched off, playing a sustained chord and a short chord
    // progression. Output is tab-separated for later level calibration.
    if (argc > 1 && juce::String(argv[1]) == "--measure-init-chords")
    {
        const auto initFile = juce::File::getCurrentWorkingDirectory()
                                  .getChildFile("presets/Init.xml");
        auto initXml = juce::XmlDocument::parse(initFile);

        if (initXml == nullptr)
        {
            std::cerr << "Init preset not found: "
                      << initFile.getFullPathName() << "\n";
            return 2;
        }

        const auto initState = juce::ValueTree::fromXml(*initXml);
        const bool neutralFilter =
            argc > 2 && juce::String(argv[2]) == "neutral";
        constexpr double sr = 48000.0;
        constexpr int bs = 256;

        auto setParam = [](MacroSixAudioProcessor& p, const char* id,
                           float value)
        {
            if (auto* param = p.apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };

        struct NoteEvent
        {
            double time;
            bool on;
            int note;
        };

        auto renderEvents = [&](MacroSixAudioProcessor& p,
                                std::vector<NoteEvent> events,
                                double totalSeconds, double measureFrom,
                                double measureTo, double& rmsDb,
                                double& peakDb)
        {
            std::sort(events.begin(), events.end(),
                      [](const NoteEvent& a, const NoteEvent& b)
                      { return a.time < b.time; });

            juce::AudioBuffer<float> buffer(2, bs);
            juce::MidiBuffer midi;
            size_t nextEvent = 0;
            const long long totalSamples =
                (long long)std::llround(totalSeconds * sr);
            const long long fromSample =
                (long long)std::llround(measureFrom * sr);
            const long long toSample =
                (long long)std::llround(measureTo * sr);
            long long sampleIndex = 0;
            double sumSq = 0.0;
            double peak = 0.0;
            long long count = 0;

            while (sampleIndex < totalSamples)
            {
                buffer.clear();
                midi.clear();

                while (nextEvent < events.size()
                       && events[nextEvent].time
                              < (double)(sampleIndex + bs) / sr)
                {
                    const int offset = juce::jlimit(
                        0, bs - 1,
                        (int)std::llround(events[nextEvent].time * sr)
                            - (int)sampleIndex);
                    midi.addEvent(
                        events[nextEvent].on
                            ? juce::MidiMessage::noteOn(
                                  1, events[nextEvent].note,
                                  (juce::uint8)100)
                            : juce::MidiMessage::noteOff(
                                  1, events[nextEvent].note),
                        offset);
                    ++nextEvent;
                }

                p.processBlock(buffer, midi);

                const auto* left = buffer.getReadPointer(0);
                const auto* right = buffer.getReadPointer(1);

                for (int i = 0; i < bs; ++i)
                {
                    const long long sample = sampleIndex + i;

                    if (sample >= fromSample && sample < toSample)
                    {
                        const double l = left[i];
                        const double r = right[i];
                        sumSq += 0.5 * (l * l + r * r);
                        ++count;
                    }

                    const double absL = std::abs((double)left[i]);
                    const double absR = std::abs((double)right[i]);
                    peak = std::max(peak, std::max(absL, absR));
                }

                sampleIndex += bs;
            }

            const double rms =
                count > 0 ? std::sqrt(sumSq / (double)count) : 0.0;
            rmsDb = rms > 1.0e-12 ? 20.0 * std::log10(rms) : -120.0;
            peakDb = peak > 1.0e-12 ? 20.0 * std::log10(peak) : -120.0;
        };

        std::cout << "model\tfamily\tname\tchordRms\tchordPeak\tprogRms\tprogPeak\n";

        for (int model = 0; model < modelcatalog::count; ++model)
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            auto state = initState.createCopy();
            p->loadPresetState(state, "Init", "Init");
            setParam(*p, "masterFxEnabled", 0.0f);
            setParam(*p, "shape", (float)model);
            setParam(*p, "oscTrim", modelcatalog::modelTrimDb(model));

            if (neutralFilter)
            {
                setParam(*p, "cutoff", 20000.0f);
                setParam(*p, "resonance", 0.0f);
                setParam(*p, "drive", 0.0f);
                setParam(*p, "filterEnvAmount", 0.0f);
                setParam(*p, "velocityToCutoff", 0.0f);
                setParam(*p, "keytrack", 0.0f);
            }

            p->setPlayConfigDetails(0, 2, sr, bs);
            p->prepareToPlay(sr, bs);

            double chordRms = -120.0, chordPeak = -120.0;
            std::vector<NoteEvent> chordEvents;

            for (int chordNote : { 60, 64, 67 })
                chordEvents.push_back({ 0.0, true, chordNote });

            for (int chordNote : { 60, 64, 67 })
                chordEvents.push_back({ 1.6, false, chordNote });

            renderEvents(*p, chordEvents, 1.75, 0.9, 1.55, chordRms,
                         chordPeak);

            p->prepareToPlay(sr, bs);

            const std::array<std::array<int, 3>, 4> progression{ {
                { { 60, 64, 67 } }, // C major
                { { 57, 60, 64 } }, // A minor
                { { 53, 57, 60 } }, // F major
                { { 55, 59, 62 } }, // G major
            } };
            std::vector<NoteEvent> progEvents;
            constexpr double chordLength = 0.7;
            constexpr double gap = 0.15;

            for (size_t c = 0; c < progression.size(); ++c)
            {
                const double start = (double)c * (chordLength + gap);

                for (int progNote : progression[c])
                {
                    progEvents.push_back({ start, true, progNote });
                    progEvents.push_back(
                        { start + chordLength, false, progNote });
                }
            }

            double progRms = -120.0, progPeak = -120.0;
            renderEvents(*p, progEvents, 4.9, 0.0, 4.9, progRms, progPeak);

            const auto& info = modelcatalog::at(model);
            std::cout << model << '\t'
                      << (model < modelcatalog::plaitsBase ? "Braids"
                                                           : "Plaits")
                      << '\t' << (info.name != nullptr ? info.name : "")
                      << '\t' << std::fixed << std::setprecision(2)
                      << chordRms << '\t' << chordPeak << '\t' << progRms
                      << '\t' << progPeak << '\n';
        }

        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-lfo3")
    {
        auto set = [](MacroSixAudioProcessor& p, const char* id, float value)
        {
            if (auto* param = p.apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };

        const char* lfo3Ids[] = {
            "lfo3Shape", "lfo3Curve", "lfo3Round", "lfo3Rate", "lfo3Sync",
            "lfo3Free", "lfo3Division", "lfo3Delay", "lfo3Fade",
            "lfo3FadeOut", "lfo3Amount", "lfo3ToAmp", "lfo3Mode"
        };
        bool paramsOk = true;

        for (auto* id : lfo3Ids)
        {
            if (processor->apvts.getParameter(id) == nullptr)
                paramsOk = false;

            auto suffix = juce::String(id).fromFirstOccurrenceOf("lfo3", false, false);
            auto* expected = processor->apvts.getParameter("lfo2" + suffix);

            if (expected == nullptr)
                paramsOk = false;
            else if (auto* actual = processor->apvts.getParameter(id))
                if (std::abs(actual->getValue() - expected->getValue()) > 1.0e-6f)
                    paramsOk = false;
        }

        const auto render = [&](auto&& configure)
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            set(*p, "shape", 0.0f);
            set(*p, "timbre", -1.0f);
            set(*p, "color", 0.0f);
            set(*p, "cutoff", 1200.0f);
            set(*p, "resonance", 0.0f);
            set(*p, "filterEnvAmount", 0.0f);
            set(*p, "velocityToCutoff", 0.0f);
            set(*p, "velocityToAmp", 0.0f);
            set(*p, "keytrack", 0.0f);
            set(*p, "ampAttack", 0.005f);
            set(*p, "ampDecay", 0.1f);
            set(*p, "ampSustain", 100.0f);
            set(*p, "masterFxEnabled", 0.0f);
            set(*p, "voiceCount", 1.0f);
            set(*p, "lfo3Shape", 0.0f);
            set(*p, "lfo3Curve", 0.0f);
            set(*p, "lfo3Round", 0.0f);
            set(*p, "lfo3Rate", 2.0f);
            set(*p, "lfo3Sync", 0.0f);
            set(*p, "lfo3Free", 0.0f);
            set(*p, "lfo3Delay", 0.0f);
            set(*p, "lfo3Fade", 0.0f);
            set(*p, "lfo3FadeOut", 0.0f);
            set(*p, "lfo3Amount", 0.0f);
            set(*p, "lfo3ToAmp", 0.0f);
            set(*p, "lfo3Mode", 0.0f);
            set(*p, "lfo2Shape", 0.0f);
            set(*p, "lfo2Curve", 0.0f);
            set(*p, "lfo2Round", 0.0f);
            set(*p, "lfo2Rate", 2.0f);
            set(*p, "lfo2Sync", 0.0f);
            set(*p, "lfo2Free", 0.0f);
            set(*p, "lfo2Delay", 0.0f);
            set(*p, "lfo2Fade", 0.0f);
            set(*p, "lfo2FadeOut", 0.0f);
            set(*p, "lfo2Amount", 0.0f);
            set(*p, "lfo2ToAmp", 0.0f);
            set(*p, "lfo2Mode", 0.0f);
            configure(*p);
            p->setPlayConfigDetails(0, 2, 48000.0, 256);
            p->prepareToPlay(48000.0, 256);

            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);
            std::vector<float> result;
            result.reserve((size_t)(150 * 256));

            for (int block = 0; block < 150; ++block)
            {
                buffer.clear();
                p->processBlock(buffer, midi);
                midi.clear();
                const float* samples = buffer.getReadPointer(0);
                result.insert(result.end(), samples, samples + 256);
            }

            return result;
        };

        const auto base = render([](MacroSixAudioProcessor&) {});
        const auto direct = render([&](MacroSixAudioProcessor& p)
        {
            set(p, "lfo3Amount", 100.0f);
        });
        const auto directLfo2 = render([&](MacroSixAudioProcessor& p)
        {
            set(p, "lfo2Amount", 100.0f);
        });
        const auto matrix = render([&](MacroSixAudioProcessor& p)
        {
            set(p, "mod1Enabled", 1.0f);
            set(p, "mod1Source", 19.0f);
            set(p, "mod1Dest", 30.0f);
            set(p, "mod1Amount", 100.0f);
        });
        const auto matrixLfo2 = render([&](MacroSixAudioProcessor& p)
        {
            set(p, "mod1Enabled", 1.0f);
            set(p, "mod1Source", 6.0f);
            set(p, "mod1Dest", 30.0f);
            set(p, "mod1Amount", 100.0f);
        });
        const auto rateBase = render([&](MacroSixAudioProcessor& p)
        {
            set(p, "lfo3Rate", 0.5f);
            set(p, "lfo3Amount", 100.0f);
        });
        const auto matrixDest = render([&](MacroSixAudioProcessor& p)
        {
            set(p, "lfo3Rate", 0.5f);
            set(p, "lfo3Amount", 100.0f);
            set(p, "mod1Enabled", 1.0f);
            set(p, "mod1Source", 18.0f);
            set(p, "mod1Dest", 76.0f);
            set(p, "mod1Amount", 100.0f);
        });

        const auto rmsDiff = [](const std::vector<float>& a,
                                const std::vector<float>& b)
        {
            if (a.size() != b.size() || a.empty())
                return 1.0f;

            double sum = 0.0;

            for (size_t i = 0; i < a.size(); ++i)
            {
                const double d = (double)a[i] - (double)b[i];
                sum += d * d;
            }

            return (float)std::sqrt(sum / (double)a.size());
        };

        float diffBase = rmsDiff(base, direct);
        float diffParity = rmsDiff(direct, directLfo2);
        float diffMatrix = rmsDiff(direct, matrix);
        float diffMatrixL2 = rmsDiff(directLfo2, matrixLfo2);
        float diffDest = rmsDiff(rateBase, matrixDest);
        bool dspOk = diffBase > 1.0e-3f && diffParity < 1.0e-4f
                     && diffMatrix < 1.0e-4f
                     && diffMatrixL2 < 1.0e-4f
                     && diffDest > 1.0e-3f;

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
        const auto renderClap = [&](const char* modTarget)
        {
            auto p = std::make_unique<MacroSixAudioProcessor>();
            set(*p, "shape", 0.0f);
            set(*p, "timbre", -1.0f);
            set(*p, "color", 0.0f);
            set(*p, "cutoff", 1200.0f);
            set(*p, "resonance", 0.0f);
            set(*p, "filterEnvAmount", 0.0f);
            set(*p, "velocityToCutoff", 0.0f);
            set(*p, "velocityToAmp", 0.0f);
            set(*p, "keytrack", 0.0f);
            set(*p, "ampAttack", 0.005f);
            set(*p, "ampDecay", 0.1f);
            set(*p, "ampSustain", 100.0f);
            set(*p, "masterFxEnabled", 0.0f);
            set(*p, "voiceCount", 1.0f);
            set(*p, "lfo3Shape", 0.0f);
            set(*p, "lfo3Rate", 0.5f);
            set(*p, "lfo3Sync", 0.0f);
            set(*p, "lfo3Free", 0.0f);
            set(*p, "lfo3Delay", 0.0f);
            set(*p, "lfo3Fade", 0.0f);
            set(*p, "lfo3FadeOut", 0.0f);
            set(*p, "lfo3Amount", 100.0f);
            set(*p, "lfo3ToAmp", 0.0f);
            set(*p, "lfo3Mode", 0.0f);
            p->setPlayConfigDetails(0, 2, 48000.0, 256);
            p->prepareToPlay(48000.0, 256);

            if (modTarget != nullptr)
            {
                clap_event_param_mod_t modEvent{};
                modEvent.header.type = CLAP_EVENT_PARAM_MOD;
                modEvent.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
                modEvent.header.time = 0;
                modEvent.header.flags = 0;
                modEvent.param_id =
                    (uint32_t) juce::String(modTarget).hashCode();
                modEvent.note_id = 7;
                modEvent.port_index = 0;
                modEvent.channel = 0;
                modEvent.key = 60;
                modEvent.amount = 1.0;
                p->handleDirectEvent(&modEvent.header, 0);
            }

            clap_event_note_t noteEvent{};
            noteEvent.header.type = CLAP_EVENT_NOTE_ON;
            noteEvent.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
            noteEvent.header.time = 0;
            noteEvent.header.flags = 0;
            noteEvent.note_id = 7;
            noteEvent.port_index = 0;
            noteEvent.channel = 0;
            noteEvent.key = 60;
            noteEvent.velocity = 100.0 / 127.0;
            p->handleDirectEvent(&noteEvent.header, 0);

            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            std::vector<float> result;
            result.reserve((size_t)(150 * 256));

            for (int block = 0; block < 150; ++block)
            {
                buffer.clear();
                p->processBlock(buffer, midi);
                midi.clear();
                const float* samples = buffer.getReadPointer(0);
                result.insert(result.end(), samples, samples + 256);
            }

            return result;
        };

        const auto clapBase = renderClap(nullptr);
        const auto clapRate = renderClap("lfo3Rate");
        const auto clapDelay = renderClap("lfo3Delay");
        const float clapRateDiff = rmsDiff(clapBase, clapRate);
        const float clapDelayDiff = rmsDiff(clapBase, clapDelay);
        const bool clapOk =
            clapRateDiff > 1.0e-3f && clapDelayDiff > 1.0e-3f;
        dspOk = dspOk && clapOk;
        std::cout << "clapBase=ok diffClapRate=" << clapRateDiff
                  << " diffClapDelay=" << clapDelayDiff
                  << " clap=" << (clapOk ? "ok" : "bad") << "\n";
#endif

        std::cout << "params=" << (paramsOk ? "ok" : "bad")
                  << " diffBase=" << diffBase
                  << " diffParity=" << diffParity
                  << " diffMatrix=" << diffMatrix
                  << " diffMatrixL2=" << diffMatrixL2
                  << " diffDest=" << diffDest
                  << " destGenerated=" << (matrixDest.size() == base.size()
                                               ? "yes"
                                               : "no")
                  << "\n";

        return paramsOk && dspOk ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-scope-clock")
    {
        bool ok = true;

        // 1. Dirty gate: unchanged state must not repaint; a new revision,
        // mode/LFO/source switch or the welcome animation must.
        polyui::ScopeRepaintGate gate;
        ok = ok && gate.update(5, 0, 1, -1, false);
        ok = ok && !gate.update(5, 0, 1, -1, false);
        ok = ok && gate.update(6, 0, 1, 0, false);
        ok = ok && !gate.update(6, 0, 1, 0, false);
        ok = ok && gate.update(6, 1, 1, 0, false);
        ok = ok && !gate.update(6, 1, 2, 0, false);
        ok = ok && gate.update(6, 2, 1, 0, false);
        ok = ok && gate.update(6, 2, 2, 0, false);
        ok = ok && gate.update(6, 2, 2, 0, true);
        ok = ok && !gate.update(6, 2, 2, 0, false);
        ok = ok && gate.update(6, 2, 2, 1, false);

        // 2. VBlank pacer: target ~60 fps, skip whole vblanks evenly.
        auto paintsFor = [](double deltaMs, int vblanks)
        {
            polyui::ScopeFramePacer pacer;
            int paints = 0;

            for (int i = 0; i < vblanks; ++i)
            {
                pacer.observeVBlank(deltaMs);

                if (pacer.shouldPaintOnVBlank())
                    ++paints;
            }

            return paints;
        };

        const int p60 = paintsFor(1000.0 / 60.0, 60);
        const int p75 = paintsFor(1000.0 / 75.0, 75);
        const int p90 = paintsFor(1000.0 / 90.0, 90);
        const int p120 = paintsFor(1000.0 / 120.0, 120);
        const int p144 = paintsFor(1000.0 / 144.0, 144);
        const int p240 = paintsFor(1000.0 / 240.0, 240);
        const bool pacerOk = p60 == 60 && p75 == 75 && p90 == 90
                             && p120 == 60 && p144 == 72 && p240 == 60;

        // 3. Processor side: revision only advances on new samples or a
        // history reset; ring copy stays correct across the wrap point.
        auto p = std::make_unique<MacroSixAudioProcessor>();
        auto set = [&](const char* id, float value)
        {
            if (auto* param = p->apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(value));
        };
        set("shape", 0.0f);
        set("ampSustain", 100.0f);
        set("ampDecay", 0.01f);
        set("masterFxEnabled", 0.0f);
        set("voiceCount", 1.0f);
        set("unison", 1.0f);
        set("scopeLfo", 0.0f);
        p->setPlayConfigDetails(0, 2, 48000.0, 512);
        p->prepareToPlay(48000.0, 512);

        juce::AudioBuffer<float> buffer(2, 512);
        juce::MidiBuffer midi;
        const auto revBefore = p->getScopeRevision();

        for (int b = 0; b < 4; ++b)
        {
            buffer.clear();
            p->processBlock(buffer, midi);
        }

        const auto revIdle = p->getScopeRevision();
        buffer.clear();
        p->processBlock(buffer, midi);
        const bool idleStable =
            revIdle == revBefore + 1 && p->getScopeRevision() == revIdle;

        midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

        for (int b = 0; b < 4; ++b)
        {
            buffer.clear();
            p->processBlock(buffer, midi);
            midi.clear();
        }

        const auto revPlaying = p->getScopeRevision();
        const bool playingAdvances = revPlaying > revIdle;

        // Run past the ring size so the copy crosses the buffer wrap.
        for (int b = 0; b < 80; ++b)
        {
            buffer.clear();
            p->processBlock(buffer, midi);
        }

        std::vector<float> a(32768), b(32768);
        const int n1 = p->readScopeSamples(a.data(), 32768);
        const int n2 = p->readScopeSamples(b.data(), 32768);
        bool same = n1 == n2 && n1 == 32768;

        if (same)
            for (size_t i = 0; i < a.size(); ++i)
                if (a[i] != b[i] || !std::isfinite(a[i]))
                {
                    same = false;
                    break;
                }

        const auto revPreSwitch = p->getScopeRevision();
        set("scopeLfo", 1.0f);
        p->setScopeLfoIndex(1);
        buffer.clear();
        p->processBlock(buffer, midi);
        const auto revSwitched = p->getScopeRevision();

        set("scopeLfo", 0.0f);
        buffer.clear();
        p->processBlock(buffer, midi);
        const auto revBack = p->getScopeRevision();
        const bool resetsAdvance =
            revSwitched > revPreSwitch && revBack > revSwitched;

        std::cout << "gate=" << (ok ? "ok" : "bad")
                  << " pacer=" << (pacerOk ? "ok" : "bad")
                  << " paints=" << p60 << "/" << p75 << "/" << p90 << "/"
                  << p120 << "/" << p144 << "/" << p240
                  << " idleStable=" << idleStable
                  << " playingAdvances=" << playingAdvances
                  << " ringCount=" << n1 << " sameCopy=" << same
                  << " resetsAdvance=" << resetsAdvance << "\n";

        return ok && pacerOk && idleStable && playingAdvances && same
                       && resetsAdvance
                   ? 0
                   : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--check-scope-switch")
    {
        auto setParam = [&](const char* id, float value)
        {
            if (auto* p = processor->apvts.getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(value));
        };

        processor->setPlayConfigDetails(0, 2, sampleRate, blockSize);
        processor->prepareToPlay(sampleRate, blockSize);

        juce::AudioBuffer<float> buffer(2, blockSize);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);

        auto run = [&](int blocks)
        {
            for (int b = 0; b < blocks; ++b)
            {
                buffer.clear();
                processor->processBlock(buffer, midi);
                midi.clear();
            }
        };

        std::vector<float> scope((size_t)32768);
        auto history = [&] { return processor->readScopeSamples(scope.data(), 32768); };

        setParam("scopeLfo", 0.0f);
        run(40);
        const int preHistory = history();

        processor->setScopeLfoIndex(1);
        setParam("scopeLfo", 1.0f);
        run(1);
        const int lfo1History = history();

        run(20);
        const int lfo1Full = history();

        processor->setScopeLfoIndex(2);
        run(1);
        const int lfo2History = history();

        processor->setScopeLfoIndex(3);
        run(1);
        const int lfo3History = history();

        std::cout << "pre=" << preHistory << " lfo1AfterSwitch=" << lfo1History
                  << " lfo1After20Blocks=" << lfo1Full
                  << " lfo2AfterSwitch=" << lfo2History
                  << " lfo3AfterSwitch=" << lfo3History << "\n";

        const bool ok = preHistory >= blockSize
                        && lfo1History <= blockSize * 2
                        && lfo2History <= blockSize * 2
                        && lfo3History <= blockSize * 2;
        return ok ? 0 : 1;
    }

    if (argc > 1 && juce::String(argv[1]) == "--snapshot-settings")
    {
        auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());
        editor->setSize(1220, 696);
        editor->resized();
        editor->setVisible(true);

        if (argc > 2)
            if (auto* macro = dynamic_cast<MacroSixEditor*>(editor.get()))
                macro->setThemeForSnapshot(parseIntArg(argv[2]));

        if (auto* macro = dynamic_cast<MacroSixEditor*>(editor.get()))
            macro->openSettingsOverlayForTest();

        if (argc > 3 && juce::String(argv[3]) == "popup")
        {
            auto findCombo = [](auto&& self, juce::Component& c,
                                const juce::String& titleNeedle)
                -> juce::ComboBox*
            {
                if (auto* combo = dynamic_cast<juce::ComboBox*>(&c))
                    if (combo->getTitle().contains(titleNeedle))
                        return combo;

                for (auto* child : c.getChildren())
                    if (auto* found = self(self, *child, titleNeedle))
                        return found;

                return nullptr;
            };

            const juce::String needle =
                argc > 4 ? juce::String(argv[4]) : juce::String("MIDI CC");

            juce::Image popupImage;

            if (auto* combo = findCombo(findCombo, *editor, needle))
            {
                juce::Timer::callAfterDelay(
                    250,
                    [&popupImage, &editor]
                    {
                        popupImage = editor->createComponentSnapshot(
                            editor->getLocalBounds());
                        juce::MessageManager::getInstance()->stopDispatchLoop();
                    });
                combo->showPopup();
                juce::MessageManager::getInstance()->runDispatchLoop();

                if (popupImage.isValid())
                {
                    const auto file =
                        juce::File::getCurrentWorkingDirectory()
                            .getChildFile("settings_popup.png");
                    file.deleteFile();

                    if (auto out = file.createOutputStream())
                    {
                        juce::PNGImageFormat png;
                        png.writeImageToStream(popupImage, *out);
                    }

                    std::cout << "Wrote " << file.getFullPathName() << "\n";
                    return 0;
                }
            }
        }

        const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        const auto file = juce::File::getCurrentWorkingDirectory().getChildFile("settings.png");
        file.deleteFile();

        if (auto out = file.createOutputStream())
        {
            juce::PNGImageFormat png;
            png.writeImageToStream(image, *out);
        }

        std::cout << "Wrote " << file.getFullPathName() << "\n";
        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--snapshot-masterfx")
    {
        // The editor opens the master FX overlay when the state carries
        // masterFxOpen, so preset it just like a restored session would.
        processor->apvts.state.setProperty("masterFxOpen", true, nullptr);

        auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());
        editor->setSize(1220, 696);
        editor->resized();
        editor->setVisible(true);

        if (argc > 3)
            if (auto* macro = dynamic_cast<MacroSixEditor*>(editor.get()))
                macro->setThemeForSnapshot(parseIntArg(argv[3]));

        const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        const auto outName = argc > 2 ? juce::String(argv[2]) : juce::String("masterfx.png");
        const auto file = juce::File::getCurrentWorkingDirectory().getChildFile(outName);
        file.deleteFile();

        if (auto out = file.createOutputStream())
        {
            juce::PNGImageFormat png;
            png.writeImageToStream(image, *out);
        }

        std::cout << "Wrote " << file.getFullPathName() << "\n";
        return 0;
    }

    if (argc > 1 && juce::String(argv[1]) == "--snapshot")
    {
        const int snapWidth = argc > 2 ? parseIntArg(argv[2]) : 980;
        const int snapHeight = argc > 3 ? parseIntArg(argv[3]) : 520;
        const juce::String snapName = argc > 4 ? argv[4] : "editor.png";
        const bool withAudio = argc > 5 && juce::String(argv[5]) == "--audio";
        const int snapNote = argc > 6 ? parseIntArg(argv[6]) : 60;
        const int snapFilterType = argc > 7 ? parseIntArg(argv[7]) : -1;
        const int snapLadderSubtype = argc > 8 ? parseIntArg(argv[8]) : 0;
        const int snapScopePost = argc > 9 ? parseIntArg(argv[9]) : 0;
        const int snapTheme = argc > 10 ? parseIntArg(argv[10]) : 0;
        const int snapLfoSync = argc > 11 ? parseIntArg(argv[11]) : -1;

        auto setSnapParam = [&](const char* id, float value)
        {
            if (auto* p = processor->apvts.getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(value));
        };

        if (snapFilterType >= 0)
            setSnapParam("filterType", (float)snapFilterType);
        setSnapParam("ladderSubtype", (float)snapLadderSubtype);
        setSnapParam("scopePost", (float)snapScopePost);

        if (snapLfoSync >= 0)
            setSnapParam("lfoSync", (float)snapLfoSync);

        if (withAudio)
        {
            processor->setPlayConfigDetails(0, 2, sampleRate, blockSize);
            processor->prepareToPlay(sampleRate, blockSize);

            juce::AudioBuffer<float> buffer(2, blockSize);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, snapNote, (juce::uint8)100), 0);

            const int blocks = (int)(sampleRate * 0.5 / blockSize);
            for (int b = 0; b < blocks; ++b)
            {
                buffer.clear();
                processor->processBlock(buffer, midi);
                midi.clear();
            }
        }

        auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditor());
        editor->setSize(snapWidth, snapHeight);
        editor->resized();
        editor->setVisible(true);

        if (snapTheme > 0)
            if (auto* macro = dynamic_cast<MacroSixEditor*>(editor.get()))
                macro->setThemeForSnapshot(snapTheme);


        const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        const auto file = juce::File::getCurrentWorkingDirectory().getChildFile(snapName);
        file.deleteFile();

        if (auto out = file.createOutputStream())
        {
            juce::PNGImageFormat png;
            png.writeImageToStream(image, *out);
        }

        std::cout << "Wrote " << file.getFullPathName() << "\n";
        return 0;
    }

    // Audio-safety gate: renders a deterministic matrix of models, filter
    // types, extreme gain staging and sample rates and verifies that the
    // output can never become ear- or speaker-dangerous:
    //   - no non-finite samples and no filter-reset / hard-clamp guard hits
    //   - peak, short-term RMS, DC offset and sample slew stay bounded
    //   - subsonic (< 20 Hz) and ultrasonic (>= 0.45 * fs) energy stay bounded
    //   - idle output (no note) is silent
    // Usage: KLANGRender --check-audio-safety [quick]
    if (argc > 1 && juce::String(argv[1]) == "--check-audio-safety")
    {
        const bool quickMode = argc > 2 && juce::String(argv[2]) == "quick";

        // Limits are a safety budget, not a sound-quality target: resonant
        // filters, bright oscillators and extreme gain staging may legitimately
        // reach high levels, but the output must stay bounded and the
        // ear/speaker-critical metrics must never run away.
        // Single source of truth: tools/audio-safety-limits.json ->
        // build/generated/AudioSafetyLimits.h (see CMakeLists.txt).
        const double kMaxPeak = klangsafety::maxPeak;
        const double kMaxRms100 = klangsafety::maxRms100;
        const double kMaxDc = klangsafety::maxDc;
        const double kMaxSlew = klangsafety::maxSlew;
        const double kMaxSubRms = klangsafety::maxSubRms;
        const double kMaxUltraRms = klangsafety::maxUltraRms;
        const double kIdlePeak = klangsafety::idlePeak;

        struct CaseMetrics
        {
            juce::String label;
            double peak = 0.0;
            double maxRms100 = 0.0;
            double rmsOverall = 0.0;
            double tailRms = 0.0;
            double tailMinRms = 0.0;
            bool sustained = false;
            double maxDc = 0.0;
            double firstChunkDc = 0.0;
            double maxSlew = 0.0;
            double subRms = 0.0;
            double ultraRms = 0.0;
            bool nonFiniteSamples = false;
            juce::uint64 guardNonFinite = 0;
            juce::uint64 filterResets = 0;
            juce::uint64 clampHits = 0;
        };

        auto analyzeBuffer = [](const juce::AudioBuffer<float>& buf, double sr,
                                CaseMetrics& m)
        {
            const int n = buf.getNumSamples();
            const int chans = buf.getNumChannels();
            const int win = juce::jmax(1, (int) std::llround(sr * 0.1));
            const double ultraCut = juce::jmin(20000.0, sr * 0.45);
            double totalSq = 0.0;
            int totalCount = 0;

            for (int ch = 0; ch < chans; ++ch)
            {
                const float* x = buf.getReadPointer(ch);

                double prev = 0.0;

                for (int i = 0; i < n; ++i)
                {
                    if (! std::isfinite(x[i]))
                    {
                        m.nonFiniteSamples = true;
                        continue;
                    }

                    const double v = (double) x[i];
                    m.peak = juce::jmax(m.peak, std::abs(v));
                    totalSq += v * v;
                    ++totalCount;

                    if (i > 0)
                        m.maxSlew = juce::jmax(m.maxSlew, std::abs(v - prev));

                    prev = v;
                }

                int chunkIndex = 0;

                for (int start = 0; start + win <= n; start += win)
                {
                    double sumSq = 0.0;
                    double sum = 0.0;

                    for (int i = start; i < start + win; ++i)
                    {
                        const double v = (double) x[i];
                        sumSq += v * v;
                        sum += v;
                    }

                    m.maxRms100 = juce::jmax(m.maxRms100,
                                             std::sqrt(sumSq / (double) win));

                    if (chunkIndex == 0)
                    {
                        // Onset transient (DC blocker settling): reported
                        // separately, not counted as steady-state DC offset.
                        m.firstChunkDc = juce::jmax(
                            m.firstChunkDc, std::abs(sum / (double) win));
                    }
                    else
                    {
                        m.maxDc = juce::jmax(m.maxDc,
                                             std::abs(sum / (double) win));
                    }

                    ++chunkIndex;
                }

                auto bandRms = [&](double freq, bool highPass)
                {
                    juce::dsp::IIR::Filter<float> filter;
                    filter.coefficients = highPass
                        ? juce::dsp::IIR::Coefficients<float>::makeHighPass(
                              sr, (float) freq)
                        : juce::dsp::IIR::Coefficients<float>::makeLowPass(
                              sr, (float) freq);
                    filter.reset();
                    double sumSq = 0.0;
                    int counted = 0;

                    for (int i = 0; i < n; ++i)
                    {
                        const float y = filter.processSample(x[i]);

                        // Let the filter settle during the onset window, then
                        // measure steady-state band energy.
                        if (i >= win)
                        {
                            sumSq += (double) y * (double) y;
                            ++counted;
                        }
                    }

                    return std::sqrt(sumSq / (double) juce::jmax(1, counted));
                };

                m.subRms = juce::jmax(m.subRms, bandRms(20.0, false));

                if (sr > 42000.0)
                    m.ultraRms = juce::jmax(m.ultraRms,
                                            bandRms(ultraCut, true));
            }

            m.rmsOverall = totalCount > 0
                               ? std::sqrt(totalSq / (double) totalCount)
                               : 0.0;

            // RMS of the final 100 ms (held-note regression: must still be
            // sounding, not collapsed to silence).
            double tailSq = 0.0;
            int tailCount = 0;
            const int tailStart = juce::jmax(0, n - win);

            for (int ch = 0; ch < chans; ++ch)
            {
                const float* x = buf.getReadPointer(ch);

                for (int i = tailStart; i < n; ++i)
                {
                    const double v = (double) x[i];

                    if (std::isfinite(v))
                    {
                        tailSq += v * v;
                        ++tailCount;
                    }
                }
            }

            m.tailRms = tailCount > 0
                            ? std::sqrt(tailSq / (double) tailCount)
                            : 0.0;
        };

        auto runCase = [&](const juce::String& label, int model, double sr,
                           int filterType, bool hotFx, bool idle,
                           bool tooLoud = false, int sweepMode = 0) -> CaseMetrics
        {
            CaseMetrics m;
            m.label = label;

            auto p = std::make_unique<MacroSixAudioProcessor>();
            auto set = [&p](const char* id, float value)
            {
                if (auto* param = p->apvts.getParameter(id))
                    param->setValueNotifyingHost(param->convertTo0to1(value));
            };

            set("shape", (float) model);
            set("resonance", 1.0f);
            set("drive", 100.0f);
            set("cutoff", 12000.0f);
            set("velocityToCutoff", 0.0f);
            set("velocityToAmp", 1.0f);
            set("filterType", (float) filterType);
            set("voiceCount", 12.0f);
            set("unison", 1.0f);

            for (int i = 1; i <= 10; ++i)
                set(("mod" + juce::String(i) + "Enabled").toRawUTF8(),
                    0.0f);

            if (sweepMode != 0)
            {
                // Parameter-sweep fuzz: a held note with fast block-wise
                // automation over filter, oscillator and master-FX controls.
                set("filterType", 0.0f);
                set("cutoff", 1200.0f);
                set("resonance", 0.4f);
                set("drive", 20.0f);
                set("timbre", 0.0f);
                set("harmonics", 0.0f);
                set("morph", 0.0f);
                set("noiseLevel", 0.0f);
                set("keytrack", 0.0f);
                set("velocityToAmp", 1.0f);
                set("velocityToCutoff", 0.0f);
                set("ampAttack", 0.001f);
                set("ampDecay", 0.1f);
                set("ampSustain", 100.0f);
                set("ampRelease", 0.05f);
                set("filterEnvAmount", 0.0f);
                set("voiceCount", 8.0f);
                set("unison", 1.0f);
                set("gain", -6.0f);

                if (sweepMode == 1)
                {
                    set("masterFxEnabled", 0.0f);
                    set("unison", 2.0f);
                    set("detune", 8.0f);
                    set("spread", 0.5f);
                    set("lfoRate", 2.0f);
                    set("lfoShape", 0.0f);
                    set("mod1Source", 5.0f); // LFO1
                    set("mod1Dest", 12.0f);  // Filter/Cutoff
                    set("mod1Enabled", 1.0f);
                }
                else
                {
                    set("masterFxEnabled", 1.0f);
                    set("irEnabled", 1.0f);
                    set("compEnabled", 1.0f);
                    set("tapeEnabled", 1.0f);
                    set("compThrMid", -15.0f);
                    set("compRatioMid", 4.0f);
                    set("compMakeupMid", 0.0f);
                    set("tapeDrive", 0.5f);
                    set("tapeSaturation", 0.4f);
                    set("tapeBias", 0.2f);
                    set("tapeInGain", 0.0f);
                    set("tapeOutGain", 15.0f);
                    set("ampVolume", 1.0f);
                }
            }
            else if (tooLoud)
            {
                // Exact signal path of the user's "Too Loud" preset: Vintage
                // Ladder Type 1 + drive 24 + ampVolume 2 + tape drive/sat 1,
                // in/out +20/+45 dB, master volume -11.7 dB. Regression for
                // the negative runaway of the tape hysteresis solver.
                set("filterType", 1.0f);
                set("ladderSubtype", 0.0f);
                set("drive", 24.0f);
                set("timbre", -1.0f);
                set("cutoff", 103.7730865f);
                set("resonance", 0.0f);
                set("filterSubtype", 2.0f);
                set("filterEnvAmount", 0.5600000619888306f);
                set("filterAttack", 0.1290477216243744f);
                set("filterDecay", 0.6647432446479797f);
                set("filterSustain", 20.0f);
                set("filterRelease", 1.073198080062866f);
                set("ampAttack", 0.179999977350235f);
                set("ampDecay", 1.025562286376953f);
                set("ampRelease", 2.360672235488892f);
                set("ampSustain", 100.0f);
                set("velocityToAmp", 0.0f);
                set("velocityToCutoff", 0.2700001001358032f);
                set("keytrack", 1.0f);
                set("ampVolume", 2.0f);
                set("masterFxEnabled", 1.0f);
                set("irEnabled", 0.0f);
                set("compEnabled", 0.0f);
                set("tapeEnabled", 1.0f);
                set("tapeDrive", 0.9999999403953552f);
                set("tapeSaturation", 1.0f);
                set("tapeBias", 0.0f);
                set("tapeInGain", 20.0f);
                set("tapeOutGain", 45.0f);
                set("gain", -11.70000076293945f);
                set("lfoAmount", -2.0f);
                set("lfoToAmp", 2.0f);
                set("lfoFade", 2.679999828338623f);
                set("lfoFadeOut", 2.700000047683716f);
                set("lfoRate", 1.092000007629395f);
                set("lfoShape", 0.0f);
            }
            else if (hotFx)
            {
                // Every gain stage at its legal maximum.
                set("masterFxEnabled", 1.0f);
                set("irEnabled", 1.0f);
                set("compEnabled", 1.0f);
                set("tapeEnabled", 1.0f);
                set("compThrMid", 0.0f);
                set("compRatioMid", 1.0f);
                set("compMakeupMid", 24.0f);
                set("tapeDrive", 1.0f);
                set("tapeSaturation", 1.0f);
                set("tapeBias", 1.0f);
                set("tapeInGain", 20.0f);
                set("tapeOutGain", 45.0f);
                set("ampVolume", 2.0f);
                set("gain", 12.0f); // Master Volume max (+12 dB)
            }
            else
            {
                set("masterFxEnabled", 0.0f);
            }

            constexpr int bs = 512;
            p->setPlayConfigDetails(0, 2, sr, bs);
            p->prepareToPlay(sr, bs);

            const double seconds = sweepMode == 1 ? 2.0
                                   : sweepMode == 2 ? 2.5
                                   : (tooLoud ? 1.0 : (idle ? 0.5 : 0.3));
            const int totalBlocks =
                (int) std::ceil(seconds * sr / (double) bs);
            const int totalSamples = totalBlocks * bs;

            juce::AudioBuffer<float> full(2, totalSamples);
            full.clear();
            juce::AudioBuffer<float> buffer(2, bs);
            juce::MidiBuffer midi;

            if (! idle)
                midi.addEvent(juce::MidiMessage::noteOn(1, 96,
                                                        (juce::uint8) 127),
                              0);

            const double twoPi = 6.283185307179586;
            auto tri = [&](double freq, double phase, double t)
            {
                return std::sin(twoPi * freq * t + phase);
            };

            for (int b = 0; b < totalBlocks; ++b)
            {
                if (sweepMode != 0)
                {
                    const double t = (double) b * (double) bs / sr;

                    // Shared filter/macro sweep.
                    const double cutoffNorm = 0.5 + 0.5 * tri(0.7, 0.0, t);
                    set("cutoff", (float) (20.0 * std::pow(1000.0,
                                                           cutoffNorm)));
                    set("resonance", (float) (0.5 + 0.5 * tri(1.1, 0.7, t)));
                    set("drive", (float) (50.0 + 50.0 * tri(0.9, 1.3, t)));
                    set("timbre", (float) tri(0.6, 0.0, t));
                    set("harmonics", (float) tri(0.45, 2.0, t));
                    set("morph", (float) tri(0.8, 4.0, t));
                    set("filterType",
                        (float) (((int) std::floor(t / 0.12)) % 16));

                    if (sweepMode == 1)
                    {
                        set("mod1Amount",
                            (float) (50.0 * tri(0.5, 0.3, t)));
                        set("lfoRate",
                            (float) (1.0 + 4.0
                                     * (0.5 + 0.5 * tri(0.4, 0.0, t))));
                    }
                    else
                    {
                        const double unit = 0.5 + 0.5 * tri(0.35, 0.0, t);
                        const double unit2 = 0.5 + 0.5 * tri(0.53, 1.1, t);
                        set("compThrMid",
                            (float) (-30.0 + 30.0 * unit));
                        set("compRatioMid",
                            (float) (1.0 + 9.0 * unit2));
                        set("compMakeupMid",
                            (float) (-12.0 + 36.0 * unit));
                        set("tapeInGain",
                            (float) (-20.0 + 40.0 * unit2));
                        set("tapeOutGain",
                            (float) (15.0 + 30.0 * unit));
                        set("tapeDrive",
                            (float) (0.2 + 0.8 * unit2));
                        set("tapeSaturation",
                            (float) unit);
                        set("tapeBias",
                            (float) unit2);
                        set("ampVolume",
                            (float) (2.0 * unit));
                        set("gain", (float) (-12.0 + 12.0 * unit2));
                    }
                }

                buffer.clear();
                p->processBlock(buffer, midi);
                midi.clear();

                for (int ch = 0; ch < 2; ++ch)
                    full.copyFrom(ch, b * bs, buffer, ch, 0, bs);
            }

            m.guardNonFinite = p->getSafetyNonFiniteCount();
            m.filterResets = p->getSafetyFilterResetCount();
            m.clampHits = p->getSafetyClampCount();
            m.sustained = tooLoud;
            m.tailMinRms = klangsafety::sustainedTailMinRms;

            analyzeBuffer(full, sr, m);
            return m;
        };

        std::vector<CaseMetrics> results;

        const int modelStep = quickMode ? 6 : 1;

        // A: all models at 48 kHz, filter fully open/resonant, high note C7.
        for (int model = 0; model < modelcatalog::count; model += modelStep)
        {
            const juce::String label =
                "A model=" + juce::String(model) + "("
                + juce::String(modelcatalog::at(model).name) + ")";
            results.push_back(runCase(label, model, 48000.0, 0, false, false));
        }

        // B: every filter type on a few representative models.
        for (int model : { 0, 2, 10, 47, 53, 58 })
        {
            if (quickMode && model != 0 && model != 47)
                continue;

            for (int ft = 0; ft < 16; ++ft)
            {
                const juce::String label =
                    "B model=" + juce::String(model) + " filter="
                    + juce::String(ft);
                results.push_back(
                    runCase(label, model, 48000.0, ft, false, false));
            }
        }

        // C: extreme master FX gain staging on representative models.
        for (int model : { 0, 2, 7, 12, 47, 53, 58, 107 })
        {
            if (quickMode && model != 0 && model != 47)
                continue;

            const juce::String label =
                "C hotFx model=" + juce::String(model) + "("
                + juce::String(modelcatalog::at(model).name) + ")";
            results.push_back(runCase(label, model, 48000.0, 0, true, false));
        }

        // D: sample-rate matrix (resampling/oversampling paths).
        for (double sr : { 44100.0, 96000.0, 192000.0 })
        {
            for (int model : { 0, 47, 53 })
            {
                if (quickMode && model != 0)
                    continue;

                const juce::String label =
                    "D sr=" + juce::String((int) sr) + " model="
                    + juce::String(model);
                results.push_back(runCase(label, model, sr, 0, false, false));
            }
        }

        // F: "Too Loud" regression (extreme tape + Vintage Ladder Type 1).
        results.push_back(runCase("F tooLoud tape+ladder", 0, 48000.0, 1,
                                  false, false, true));

        // G: parameter-sweep fuzz (block-wise automation while a note holds).
        if (! quickMode)
        {
            results.push_back(runCase("G1 sweep osc/filter", 0, 48000.0, 0,
                                      false, false, false, 1));
            results.push_back(runCase("G2 sweep fx/filter", 0, 48000.0, 0,
                                      false, false, false, 2));
        }

        // E: idle output without any note must be silent.
        const CaseMetrics idleCase =
            runCase("E idle model=0 hotFx", 0, 48000.0, 0, true, true);

        int violations = 0;
        int printed = 0;
        double worstPeak = 0.0, worstRms = 0.0, worstDc = 0.0;
        double worstSlew = 0.0, worstSub = 0.0, worstUltra = 0.0;
        double worstFirstChunkDc = 0.0;
        juce::uint64 totalGuardNonFinite = 0;
        juce::uint64 totalFilterResets = 0;
        juce::uint64 totalClamps = 0;

        auto checkMetrics = [&](const CaseMetrics& m, bool idle)
        {
            std::vector<juce::String> bad;

            if (m.nonFiniteSamples)
                bad.push_back("non-finite sample");

            if (m.guardNonFinite > 0)
                bad.push_back("guardNonFinite="
                              + juce::String((juce::int64) m.guardNonFinite));

            if (m.filterResets > 0)
                bad.push_back("filterReset="
                              + juce::String((juce::int64) m.filterResets));

            // Soft-ceiling engagement is intended safety behaviour, not a
            // failure; it is reported in the summary instead.

            if (idle)
            {
                if (m.peak > kIdlePeak)
                    bad.push_back("idlePeak=" + juce::String(m.peak, 6));
            }
            else
            {
                // The sustained "Too Loud" regression case must keep sounding
                // for the whole hold: a numerically dead stage (e.g. a
                // latching/frozen solver) must not silently pass the
                // upper-bound checks just because its output is zero.
                if (m.sustained && m.tailRms < m.tailMinRms)
                    bad.push_back("sustained output tail rms="
                                  + juce::String(m.tailRms, 6)
                                  + " < " + juce::String(m.tailMinRms, 3));

                if (m.peak > kMaxPeak)
                    bad.push_back("peak=" + juce::String(m.peak, 4)
                                  + " > " + juce::String(kMaxPeak, 2));

                if (m.maxRms100 > kMaxRms100)
                    bad.push_back("rms100=" + juce::String(m.maxRms100, 4)
                                  + " > " + juce::String(kMaxRms100, 2));

                if (m.maxDc > kMaxDc)
                    bad.push_back("dc=" + juce::String(m.maxDc, 4)
                                  + " > " + juce::String(kMaxDc, 2));

                if (m.maxSlew > kMaxSlew)
                    bad.push_back("slew=" + juce::String(m.maxSlew, 4)
                                  + " > " + juce::String(kMaxSlew, 2));

                if (m.subRms > kMaxSubRms)
                    bad.push_back("subRms=" + juce::String(m.subRms, 5)
                                  + " > " + juce::String(kMaxSubRms, 3));

                if (m.ultraRms > kMaxUltraRms)
                    bad.push_back("ultraRms=" + juce::String(m.ultraRms, 5)
                                  + " > " + juce::String(kMaxUltraRms, 3));
            }

            worstPeak = juce::jmax(worstPeak, m.peak);
            worstRms = juce::jmax(worstRms, m.maxRms100);
            worstDc = juce::jmax(worstDc, m.maxDc);
            worstSlew = juce::jmax(worstSlew, m.maxSlew);
            worstSub = juce::jmax(worstSub, m.subRms);
            worstUltra = juce::jmax(worstUltra, m.ultraRms);
            worstFirstChunkDc = juce::jmax(worstFirstChunkDc,
                                           m.firstChunkDc);
            totalGuardNonFinite += m.guardNonFinite;
            totalFilterResets += m.filterResets;
            totalClamps += m.clampHits;

            if (! bad.empty())
            {
                ++violations;

                if (printed < 80)
                {
                    juce::String line = "  FAIL " + m.label + ": ";

                    for (size_t i = 0; i < bad.size(); ++i)
                        line += (i > 0 ? ", " : "") + bad[i];

                    std::cout << line << "\n";
                    ++printed;
                }
            }
        };

        for (const auto& m : results)
            checkMetrics(m, false);

        checkMetrics(idleCase, true);

        std::cout << std::fixed << std::setprecision(6)
                  << "audio-safety: cases=" << (int) results.size() + 1
                  << " quick=" << (quickMode ? "yes" : "no")
                  << " guardNonFinite=" << totalGuardNonFinite
                  << " filterReset=" << totalFilterResets
                  << " ceilingHits=" << totalClamps
                  << "\n"
                  << "audio-safety: worstPeak=" << worstPeak
                  << " worstRms100=" << worstRms
                  << " worstDc=" << worstDc
                  << " worstSlew=" << worstSlew
                  << " worstSubRms=" << worstSub
                  << " worstUltraRms=" << worstUltra
                  << " worstFirstChunkDc=" << worstFirstChunkDc
                  << " idlePeak=" << idleCase.peak << "\n";

        if (violations == 0)
            std::cout << "audio-safety check OK\n";
        else
            std::cout << "audio-safety check FAILED: " << violations
                      << " case(s)\n";

        return violations == 0 ? 0 : 1;
    }

    // Content validation: checks the factory content in presets/, themes/ and
    // docs/tutorials/ for well-formed XML, resolvable model IDs and shape
    // indices in range.
    // Usage: KLANGRender --validate-content
    if (argc > 1 && juce::String(argv[1]) == "--validate-content")
    {
        const auto root = juce::File::getCurrentWorkingDirectory();
        int errors = 0;
        int presetCount = 0;
        int themeCount = 0;
        int svgCount = 0;
        int modelIdCount = 0;

        auto fail = [&errors](const juce::String& text)
        {
            std::cout << "  - " << text << "\n";
            ++errors;
        };

        auto rel = [&root](const juce::File& file)
        {
            return file.getRelativePathFrom(root);
        };

        auto validatePreset = [&](const juce::File& file)
        {
            auto xml = juce::XmlDocument::parse(file);

            if (xml == nullptr)
            {
                fail("invalid XML: " + rel(file));
                return;
            }

            if (xml->getTagName() != "PARAMETERS")
            {
                fail("root tag is not PARAMETERS: " + rel(file));
                return;
            }

            bool foundShape = false;

            for (auto* child : xml->getChildIterator())
            {
                if (! child->hasTagName("PARAM"))
                {
                    fail("unexpected child tag <" + child->getTagName()
                         + ">: " + rel(file));
                    continue;
                }

                if (child->getStringAttribute("id") != "shape")
                    continue;

                foundShape = true;
                const auto modelId = child->getStringAttribute("modelId");

                if (modelId.isNotEmpty())
                {
                    ++modelIdCount;

                    if (modelcatalog::indexOfStableId(modelId.toRawUTF8()) < 0)
                        fail("unknown modelId '" + modelId + "' in " + rel(file));
                }
                else
                {
                    const int index =
                        (int) child->getDoubleAttribute("value", -1.0);

                    if (index < 0 || index >= modelcatalog::count)
                        fail("shape index " + juce::String(index)
                             + " out of range in " + rel(file));
                }
            }

            if (! foundShape)
                fail("missing shape PARAM in " + rel(file));
        };

        const auto presetsDir = root.getChildFile("presets");

        if (! presetsDir.isDirectory())
        {
            fail("presets directory missing");
        }
        else
        {
            juce::Array<juce::File> files;
            presetsDir.findChildFiles(files, juce::File::findFiles, true,
                                      "*.xml");

            for (const auto& file : files)
            {
                ++presetCount;
                validatePreset(file);
            }
        }

        const auto themesDir = root.getChildFile("themes");

        if (! themesDir.isDirectory())
        {
            fail("themes directory missing");
        }
        else
        {
            juce::Array<juce::File> files;
            themesDir.findChildFiles(files, juce::File::findFiles, false,
                                      "*.xml");

            for (const auto& file : files)
            {
                ++themeCount;

                if (juce::XmlDocument::parse(file) == nullptr)
                    fail("invalid XML: " + rel(file));
            }
        }

        const auto tutorialsDir = root.getChildFile("docs").getChildFile(
            "tutorials");

        if (tutorialsDir.isDirectory())
        {
            juce::Array<juce::File> files;
            tutorialsDir.findChildFiles(files, juce::File::findFiles, false,
                                        "*.svg");

            for (const auto& file : files)
            {
                ++svgCount;

                if (juce::XmlDocument::parse(file) == nullptr)
                    fail("invalid SVG XML: " + rel(file));
            }
        }

        std::cout << "content: presets=" << presetCount
                  << " themes=" << themeCount
                  << " tutorialSvgs=" << svgCount
                  << " modelIds=" << modelIdCount
                  << " errors=" << errors << "\n";

        if (errors == 0)
            std::cout << "content validation OK\n";

        return errors == 0 ? 0 : 1;
    }

    processor->setPlayConfigDetails(0, 2, sampleRate, blockSize);
    processor->prepareToPlay(sampleRate, blockSize);

    auto setParam = [&](const char* id, float value)
    {
        if (auto* p = processor->apvts.getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(value));
    };

    setParam("cutoff", cutoff);
    setParam("resonance", resonance);
    setParam("filterEnvAmount", egAmount);
    setParam("filterSubtype", (float)filterSubtype);
    setParam("velocityToCutoff", 0.0f);
    setParam("keytrack", 0.0f);
    setParam("mod1Source", (float)modSource);
    setParam("mod1Dest", (float)modDest);
    setParam("mod1Amount", modAmount);
    setParam("ampAttack", ampAttackArg);
    setParam("filterAttack", filterAttackArg);
    setParam("ampRelease", ampReleaseArg);
    setParam("filterRelease", filterReleaseArg);
    setParam("filterType", (float)filterTypeArg);
    setParam("ladderSubtype", (float)ladderSubtypeArg);
    setParam("obxd2Subtype", (float)obxd2SubtypeArg);
    setParam("obxd4Subtype", (float)obxd4SubtypeArg);
    setParam("xpanderSubtype", (float)xpanderSubtypeArg);
    setParam("cascadeLpSubtype", (float)cascadeLpSubtypeArg);
    setParam("cascadeSubtype", (float)cascadeSubtypeArg);
    setParam("filterMode", (float)filterModeArg);
    setParam("filterDecay", filterDecayArg);
    setParam("filterSustain", filterSustainArg);
    setParam("filterRelease", filterReleaseArg);
    setParam("velocityToAmp", velocityToAmpArg);
    setParam("oscTrigger", (float)oscTriggerArg);
    setParam("shape", (float)shapeArg);
    setParam("spread", spreadArg);
    setParam("lfoToAmp", lfoToAmpArg);
    setParam("drive", driveArg);
    setParam("voiceCount", (float)voiceCountArg);
    setParam("stealMode", (float)stealModeArg);
    setParam("envMode", (float)envModeArg);

    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer midi;

    const auto outFile = juce::File::getCurrentWorkingDirectory().getChildFile(defaultOutName);
    outFile.deleteFile();

    juce::WavAudioFormat wavFormat;
    std::unique_ptr<juce::OutputStream> stream(outFile.createOutputStream());

    if (stream == nullptr)
    {
        std::cerr << "Could not create output file\n";
        return 1;
    }

    auto writer = createWavWriter(wavFormat, stream, sampleRate);

    midi.addEvent(juce::MidiMessage::noteOn(1, note, (juce::uint8)velocityArg), 0);

    if (sustainArg != 0)
        midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);

    for (int i = 1; i < chordSize; ++i)
        midi.addEvent(juce::MidiMessage::noteOn(1, note + i, (juce::uint8)velocityArg), 0);

    const int totalBlocks = (int)(sampleRate * 2.0 / blockSize);
    const int releaseBlock = (int)(sampleRate * 1.0 / blockSize);
    const int sustainUpBlock = releaseBlock + (int)(sampleRate * 0.25 / blockSize);
    const int retriggerBlock = (int)(sampleRate * 0.25 / blockSize);

    float peak = 0.0f;
    float rms = 0.0f;
    int rmsBlocks = 0;
    float tailRms = 0.0f;
    int tailBlocks = 0;
    const int tailStart = totalBlocks - (int)(sampleRate * 0.25 / blockSize);

    for (int block = 0; block < totalBlocks; ++block)
    {
        if (block == releaseBlock)
        {
            midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);

            for (int i = 1; i < chordSize; ++i)
                midi.addEvent(juce::MidiMessage::noteOff(1, note + i), 0);
        }

        if (retrigger != 0 && block == retriggerBlock)
            midi.addEvent(juce::MidiMessage::noteOn(1, note, (juce::uint8)velocityArg), 0);

        if (sustainArg != 0 && block == sustainUpBlock)
            midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 0), 0);

        buffer.clear();
        processor->processBlock(buffer, midi);
        midi.clear();

        peak = juce::jmax(peak, buffer.getMagnitude(0, 0, blockSize));
        rms += buffer.getRMSLevel(0, 0, blockSize);
        ++rmsBlocks;

        if (block >= tailStart)
        {
            tailRms += buffer.getRMSLevel(0, 0, blockSize);
            ++tailBlocks;
        }

        if (writer != nullptr)
            writer->writeFromAudioSampleBuffer(buffer, 0, blockSize);
    }

    if (writer != nullptr)
        writer.reset();

    std::cout << "Wrote " << outFile.getFullPathName() << "\n";
    std::cout << "Peak: " << peak << "\n";
    std::cout << "RMS:  " << (rmsBlocks > 0 ? rms / (float) rmsBlocks : 0.0f) << "\n";
    std::cout << "Tail: " << (tailBlocks > 0 ? tailRms / (float) tailBlocks : 0.0f) << "\n";

    return 0;
}

int main(int argc, char** argv)
{
    try
    {
        return runKlangRender(argc, argv);
    }
    catch (const std::exception& error)
    {
        std::fputs("Unhandled exception: ", stderr);
        std::fputs(error.what(), stderr);
        std::fputc('\n', stderr);
        return 1;
    }
    catch (...)
    {
        std::fputs("Unhandled exception\n", stderr);
        return 1;
    }
}
