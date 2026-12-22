// The rack-owned browser for installed AU and VST3 plug-ins.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <string>

#include "PluginBrowser.h"
#include "services/Services.h"

namespace t3k::ui {

class IconButton;
class FloatingPluginPanel;

class PluginPane : public juce::Component {
public:
  // Fallback width for the docked presentation; the floating panel asks the
  // browser how wide it needs to be (preferredWidth), so names are never
  // clipped and the pane is never needlessly wide.
  static constexpr int kWidth = 372;
  static constexpr int kHeaderH = 40;

  PluginPane(Services& services, std::string blockId);
  ~PluginPane() override;

  const std::string& blockId() const { return blockId_; }

  // A bundle was chosen for this slot.
  std::function<void(const juce::String& path, const juce::String& name)> onChoose;
  // The pane asked to go away (Escape, the close button).
  std::function<void()> onClose;

  // The width this pane wants: the browser's measured width (clamped).
  int preferredWidth() const;

  bool showFloating(juce::Component& anchor);
  void updateFloatingPosition();
  bool isFloating() const;
  void focusContent();

  void paint(juce::Graphics& g) override;
  void resized() override;
  bool keyPressed(const juce::KeyPress& key) override;

private:
  Services& services_;
  std::string blockId_;
  PluginBrowser browser_;
  std::unique_ptr<IconButton> close_;
#if JUCE_MAC
  std::unique_ptr<FloatingPluginPanel> floating_;
#endif

  static constexpr int kPad = 12;
};

}  // namespace t3k::ui
