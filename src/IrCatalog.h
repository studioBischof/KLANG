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
        "Small Tiled", "Small Wooden", "Studio A", "Studio B", "Studio C"
    };
}

inline constexpr int presetCount = 5;

// Studio B stays the default so existing presets and projects keep their
// sound; old states without the parameter receive this index on load.
// Small Wooden, Studio A and Studio B also keep their old indices.
inline constexpr int defaultPresetIndex = 3;
} // namespace klangir
