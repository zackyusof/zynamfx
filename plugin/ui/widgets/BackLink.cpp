#include "BackLink.h"

#include <cmath>

#include "core/Fonts.h"
#include "core/Icons.h"
#include "core/Paint.h"
#include "core/Theme.h"

namespace t3k::ui {

BackLink::BackLink(const juce::String& label, help::Key help, bool compact)
    : Clickable("Back"), label_(label.toUpperCase()) {
  if (compact) {
    icon_ = kIconCompact;
    gap_ = kGapCompact;
    px_ = kPxCompact;
    height_ = kHeightCompact;
  }
  setHelpText(help::text(help));
  setMouseCursor(juce::MouseCursor::PointingHandCursor);
  if (label_.isEmpty()) {
    setSize(icon_, height_);
    return;
  }
  // drawText ellipsises at the measured width; a hair of slack keeps it whole.
  const int textW = static_cast<int>(std::ceil(Fonts::width(Fonts::mono(px_), label_))) + 2;
  setSize(icon_ + gap_ + textW, height_);
}

void BackLink::paintButton(juce::Graphics& g, bool, bool) {
  const auto box = getLocalBounds().toFloat();
  Icons::draw(g, Icon::ArrowLeft, juce::Rectangle<float>(static_cast<float>(icon_), icon_)
                                  .withCentre({icon_ / 2.0f, box.getCentreY()}),
              theme::kWhite);
  if (label_.isNotEmpty())
    paint::text(g, label_, getLocalBounds().withTrimmedLeft(icon_ + gap_), Fonts::mono(px_), theme::kWhite);
}

}  // namespace t3k::ui
