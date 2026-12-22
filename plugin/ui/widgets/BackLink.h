// "← LABEL" takeover header link (ChainBlock.tsx's ← BLOCK, ToneBrowser.tsx's
// ← SELECT TONE): a 16px arrow, a 16px gap and the label in 16px mono
// upper-case on a 1.4 line box. Sizes itself from the label; with no label
// (the browser's signed-out sign-in page) it is the arrow alone.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/Help.h"
#include "widgets/Clickable.h"

namespace t3k::ui {

class BackLink : public Clickable {
public:
  static constexpr int kIcon = 16;
  static constexpr int kGap = 16;
  static constexpr float kPx = 16;
  static constexpr int kHeight = 22;  // 16px mono, line-height 1.4
  // Compact variant (the block detail's ← BLOCK): smaller glyph, gap and type
  // so the link costs less of the column the card needs.
  static constexpr int kIconCompact = 14;
  static constexpr int kGapCompact = 10;
  static constexpr float kPxCompact = 13;
  static constexpr int kHeightCompact = 18;  // 13px mono, line-height ~1.4

  BackLink(const juce::String& label, help::Key help, bool compact = false);

  void paintButton(juce::Graphics& g, bool highlighted, bool down) override;

private:
  juce::String label_;
  int icon_ = kIcon, gap_ = kGap, height_ = kHeight;
  float px_ = kPx;
};

}  // namespace t3k::ui
