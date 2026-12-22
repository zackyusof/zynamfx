// Vendor -> plug-in browser for the installed AU/VST3 bundles.
//
// Two columns and a search field: the vendors on the left, that vendor's
// plug-ins on the right. Formats are merged — an AudioUnit and a VST3 build of
// the same plug-in are separate bundles, so when a vendor has both under one
// name the row says which is which. Everything works on the directory listing
// the backend already returns: no scanning, no instantiation, so opening the
// pane is instant even with a few hundred bundles installed.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "EffectSearch.h"
#include "MenuRow.h"
#include "PaneMetrics.h"
#include "TextField.h"

namespace t3k::ui {

class PluginBrowser : public juce::Component {
public:
  PluginBrowser();
  ~PluginBrowser() override;

  // The installed bundles (identity = path). `registeredAudioUnits` is how many
  // third-party AudioUnits this host can instantiate; 0 drops the AU entries,
  // because a merged list must not offer plug-ins that cannot load.
  void setEntries(std::vector<EffectEntry> entries, int registeredAudioUnits);

  // A plug-in row was chosen: its bundle path + display name.
  std::function<void(const juce::String& path, const juce::String& name)> onChoose;
  // Escape asked for the browser to go away (the pane closes).
  std::function<void()> onEscape;

  void focusSearch();
  // The width this list needs to show its vendor and plug-in names in full,
  // clamped to the panes' readable range. The pane asks for it when it opens,
  // so the browser is as wide as its content and no wider.
  int preferredWidth() const;

  void paint(juce::Graphics& g) override;
  void resized() override;
  void mouseDown(const juce::MouseEvent& e) override;
  // Arrows / PageUp / PageDown / Home / End walk the vendor column when a row
  // has focus (the wheel and the scrollbar do the same with the pointer).
  bool keyPressed(const juce::KeyPress& key) override;

private:
  void buildVendors();
  void buildPlugins();
  void buildResults();
  void applyQuery(const juce::String& text);
  bool searchActive() const { return query_.trim().isNotEmpty(); }

  std::vector<const EffectEntry*> all() const;
  std::vector<const EffectEntry*> ofVendor(const juce::String& vendor) const;
  std::vector<juce::String> vendors() const;
  void choose(const EffectEntry& entry);
  void pickVendor(const juce::String& vendor);
  void layoutColumn(juce::Viewport& view, const std::vector<MenuRow*>& rows);
  int vendorIndexOf(const juce::String& vendor) const;
  // Scroll `view` so row `index` sits in the middle of the visible band.
  static void scrollRowInto(juce::Viewport& view, int index);

  std::vector<EffectEntry> entries_;
  TextField search_;
  juce::Viewport vendorView_, pluginView_;
  juce::Component vendorColumn_, pluginColumn_;
  std::vector<MenuRow*> pluginRows_;
  std::vector<std::pair<juce::String, MenuRow*>> vendorRows_;
  juce::String vendor_;  // current vendor in the plug-in column
  juce::String query_;
  juce::Rectangle<int> columns_;  // vendor | plug-in area

  // One set of metrics for both browsers (see PaneMetrics.h).
  static constexpr int kPad = panes::kPad;
  static constexpr int kSearchH = panes::kSearchH;
  static constexpr int kGap = panes::kGap;
  static constexpr int kVendorMinW = 132;
  static constexpr int kScrollW = panes::kScroll;
  static constexpr int kRowH = panes::kRowH;

  // Widest vendor row, and widest plug-in row (search results included).
  int widestVendorRow() const;
  int widestPluginRow() const;
};

}  // namespace t3k::ui
