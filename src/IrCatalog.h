#pragma once

#include <juce_core/juce_core.h>

// Factory early-reflection IR presets embedded in the plugin. The order is the
// choice-parameter / dropdown order and must match MasterFx.cpp's resource
// table.
namespace klangir
{
inline juce::StringArray presetNames()
{
    return juce::StringArray{
        "Medium Tiled", "Small Wooden", "Studio A", "Studio B"
    };
}

inline constexpr int presetCount = 4;

// Studio B stays the default so existing presets and projects keep their
// sound; old states without the parameter receive this index on load.
inline constexpr int defaultPresetIndex = 3;
} // namespace klangir
