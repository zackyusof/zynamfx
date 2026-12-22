// Shared metrics for the two browsers in the left column: the plug-in browser
// and the NAM library. They are the same widget with different content, so
// they share one row font, one padding and one gap, and one formula for how
// wide a pane has to be to show its names without clipping.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "MenuRow.h"
#include "core/Fonts.h"

namespace t3k::ui::panes {

inline constexpr int kPad = 12;
inline constexpr int kGap = 8;
inline constexpr int kSearchH = 34;
inline constexpr int kScroll = 8;
inline constexpr int kRowH = MenuRow::kContext.height;

// The pane's width adapts to its names, but not without bounds: below this a
// two-column browser stops being readable, above it the floating panel would
// stop fitting beside the window.
inline constexpr int kMinWidth = 360;
inline constexpr int kMaxWidth = 820;

// Width one row needs for `label`, at the browsers' row font. Neither browser
// puts an icon in a row, so it is the padding plus the text.
inline int rowWidth(const juce::String& label) {
  return MenuRow::kContext.padX * 2 +
         juce::roundToInt(Fonts::width(Fonts::sans(MenuRow::kContext.fontPx), label));
}

inline int clampWidth(int width) { return juce::jlimit(kMinWidth, kMaxWidth, width); }

// The separator the plug-in browser's search results put between two fields.
inline juce::String dot() { return juce::String::fromUTF8("\xc2\xb7"); }

}  // namespace t3k::ui::panes
