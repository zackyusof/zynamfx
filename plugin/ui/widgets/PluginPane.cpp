#include "PluginPane.h"

#include "IconButton.h"
#include "core/FloatingPluginPanel.h"
#include "core/Fonts.h"
#include "core/Help.h"
#include "core/Paint.h"
#include "core/Theme.h"

namespace t3k::ui {

PluginPane::PluginPane(Services& services, std::string blockId)
    : services_(services), blockId_(std::move(blockId)) {
  setOpaque(true);
  setFocusContainerType(FocusContainerType::keyboardFocusContainer);

  // The bundle list is a directory scan: fast, and no plug-in is instantiated.
  auto entries = std::vector<EffectEntry>();
  if (auto listed = services_.backend.listHostedEffectBundles(); listed.isArray()) {
    if (const auto* array = listed.getArray()) {
      entries.reserve(static_cast<size_t>(array->size()));
      for (const auto& effect : *array)
        entries.push_back({effect["vendor"].toString(), effect["name"].toString(),
                           effect["format"].toString(), effect["path"].toString()});
    }
  }
  int vst3 = 0;
  int au = 0;
  for (const auto& entry : entries)
    (entry.format.equalsIgnoreCase("VST3") ? vst3 : au) += 1;
  const int registeredAUs = services_.backend.registeredHostedPlugins("AudioUnit");

  // 0 registered AudioUnits drops the AU entries: a merged list must not offer
  // plug-ins that cannot load on this machine.
  browser_.setEntries(std::move(entries), registeredAUs);
  browser_.onChoose = [this](const juce::String& path, const juce::String& name) {
    if (onChoose) onChoose(path, name);
  };
  browser_.onEscape = [this] {
    if (onClose) onClose();
  };
  addAndMakeVisible(browser_);

  // One line per open: what the pane was built from, so a support log can
  // answer "the pane is empty" without a debugger. Counts come from the
  // directory listing, so this costs nothing.
  juce::Logger::writeToLog("[PluginPane] slot " + juce::String(blockId_) + ": VST3 " +
                           juce::String(vst3) + " / AU " + juce::String(au) +
                           ", third-party AudioUnits registered: " +
                           juce::String(registeredAUs));

  close_ = std::make_unique<IconButton>(Icon::X, 22);
  close_->setActive(false);
  close_->setHelpText(help::text(help::Key::pluginClose));
  close_->onClick = [this] {
    if (onClose) onClose();
  };
  addAndMakeVisible(*close_);
}

PluginPane::~PluginPane() = default;

int PluginPane::preferredWidth() const { return browser_.preferredWidth(); }

bool PluginPane::showFloating(juce::Component& anchor) {
#if JUCE_MAC
  // User override for the issue-#10 regression: the floating panel's JUCE
  // content never draws on some macOS builds (the glass material host draws,
  // the view attached to it does not). In-window is the old, always-working
  // drawing path, so the setting routes around the native panel entirely.
  if (services_.prefs.getBool(UiPrefs::kPluginChooserInWindow, false)) return false;
  if (floating_ == nullptr) floating_ = FloatingPluginPanel::show(*this, anchor, preferredWidth());
  repaint();
  return isFloating();
#else
  juce::ignoreUnused(anchor);
  return false;
#endif
}

void PluginPane::updateFloatingPosition() {
#if JUCE_MAC
  if (floating_ != nullptr) floating_->updatePosition();
#endif
}

bool PluginPane::isFloating() const {
#if JUCE_MAC
  return floating_ != nullptr;
#else
  return false;
#endif
}

void PluginPane::focusContent() {
#if JUCE_MAC
  if (floating_ != nullptr && !floating_->canFocus()) return;
#endif
  browser_.focusSearch();
}

bool PluginPane::keyPressed(const juce::KeyPress& key) {
  if (key != juce::KeyPress::escapeKey || !onClose) return false;
  onClose();
  return true;
}

void PluginPane::paint(juce::Graphics& g) {
  const auto box = getLocalBounds().toFloat();
  const bool floating = isFloating();
  // Paint the entire peer, including when it is a separate native window.
  g.fillAll(theme::kPanelBg);
  if (!floating) {
    g.setColour(theme::kBorder);
    g.fillRect(box.withWidth(1.0f).withRightX(box.getRight()));
  }
  const float inset = floating ? static_cast<float>(kPad) : 0.0f;
  paint::hairlineH(g, box.getX() + inset, box.getRight() - inset,
                   box.getY() + kHeaderH - 1.0f, theme::kBorder);

  paint::capText(g, "PLUG-INS", juce::Rectangle<float>(static_cast<float>(kPad), 0.0f,
                                                      static_cast<float>(getWidth() - 60),
                                                      static_cast<float>(kHeaderH)),
                 Fonts::mono(11.0f), 11.0f, theme::kWhite, juce::Justification::left);
}

void PluginPane::resized() {
  auto r = getLocalBounds();
  auto header = r.removeFromTop(kHeaderH);
  header.removeFromLeft(kPad);
  close_->setBounds(header.removeFromRight(kHeaderH).withSizeKeepingCentre(22, 22));
  browser_.setBounds(r);
}

}  // namespace t3k::ui
