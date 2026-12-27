#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace t3k::ui {

// Presents a JUCE plug-in browser in a JUCE-owned window attached to the
// editor's window. The JUCE component must outlive this presentation.
class FloatingPluginPanel {
public:
  enum class Placement {
    beside,  // the plug-in / NAM panes: right of the editor, else left, bottom-aligned
    bottom,  // the routing sheet: centred under the editor's bottom edge
  };

  // `preferredHeight` 0 = the panes' window-derived height (clamped); any
  // other value is used as written, so a compact panel stays compact.
  static std::unique_ptr<FloatingPluginPanel> show(juce::Component& content,
                                                   juce::Component& anchor,
                                                   int preferredWidth,
                                                   int preferredHeight = 0,
                                                   Placement placement = Placement::beside);
  ~FloatingPluginPanel();

  void updatePosition();
  bool canFocus() const;

private:
  struct Native;
  explicit FloatingPluginPanel(std::unique_ptr<Native> native);
  std::unique_ptr<Native> native_;
};

}  // namespace t3k::ui
