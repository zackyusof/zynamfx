#include "PluginBrowser.h"

#include <algorithm>

#include "core/Fonts.h"
#include "core/Help.h"
#include "core/Icons.h"
#include "core/Paint.h"
#include "core/Theme.h"

namespace t3k::ui {

namespace {

// A Viewport owns its content component but a Component does not own its
// children, so the rows go with the list when it is replaced.
class RowList final : public juce::Component {
public:
  ~RowList() override { deleteAllChildren(); }
};

bool isVst3(const EffectEntry& entry) { return entry.format.equalsIgnoreCase("VST3"); }

juce::String shortFormat(const EffectEntry& entry) { return isVst3(entry) ? "VST3" : "AU"; }

}  // namespace

PluginBrowser::PluginBrowser() {
  setOpaque(false);

  search_.setPlaceholder("Search plug-ins or vendors");
  search_.setLeadingIcon(Icon::Search, 14.0f, 10, theme::kGray);
  search_.setClearButton(14, 8);
  search_.setCornerRadius(6.0f);
  // A 13px line in a 34px box: 8px of air above and below the text, and room
  // for the magnifier on the left / the clear button on the right.
  search_.setPadding(8, 32, 24);
  search_.setFontSize(13.0f);
  search_.onChange = [this](const juce::String& text) { applyQuery(text); };
  search_.onEscape = [this] {
    if (searchActive()) {
      search_.setText({}, /*notify=*/true);
      return;
    }
    if (onEscape) onEscape();
  };
  search_.onEnter = [this] {
    // The list under the query is the browser's order: Enter takes the top one.
    if (!pluginRows_.empty())
      pluginRows_.front()->onClick();
  };
  search_.setHelpText(help::text(help::Key::pluginSearch));
  addAndMakeVisible(search_);

  vendorColumn_.addAndMakeVisible(vendorView_);
  pluginColumn_.addAndMakeVisible(pluginView_);
  addAndMakeVisible(vendorColumn_);
  addAndMakeVisible(pluginColumn_);
  for (auto* view : {&vendorView_, &pluginView_}) {
    view->setScrollBarsShown(true, false);
    view->setScrollBarThickness(kScrollW);
    view->setViewPosition(0, 0);
  }
}

PluginBrowser::~PluginBrowser() = default;

void PluginBrowser::setEntries(std::vector<EffectEntry> entries, int registeredAudioUnits) {
  entries_ = std::move(entries);
  if (registeredAudioUnits == 0) {
    // No AudioUnit on this machine can load, so the merged list does not offer
    // any: an empty slot is better than a slot that always fails.
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                  [](const EffectEntry& e) { return !isVst3(e); }),
                   entries_.end());
  }
  buildVendors();
}

std::vector<const EffectEntry*> PluginBrowser::all() const {
  std::vector<const EffectEntry*> items;
  items.reserve(entries_.size());
  for (const auto& entry : entries_)
    items.push_back(&entry);
  std::sort(items.begin(), items.end(), [](const EffectEntry* a, const EffectEntry* b) {
    const int byVendor = a->vendor.compareIgnoreCase(b->vendor);
    return byVendor != 0 ? byVendor < 0 : a->name.compareIgnoreCase(b->name) < 0;
  });
  return items;
}

std::vector<const EffectEntry*> PluginBrowser::ofVendor(const juce::String& vendor) const {
  std::vector<const EffectEntry*> items;
  for (const auto& entry : entries_)
    if (entry.vendor == vendor)
      items.push_back(&entry);
  std::sort(items.begin(), items.end(), [](const EffectEntry* a, const EffectEntry* b) {
    const int byName = a->name.compareIgnoreCase(b->name);
    return byName != 0 ? byName < 0 : shortFormat(*a) < shortFormat(*b);
  });
  return items;
}

int PluginBrowser::widestVendorRow() const {
  int width = kVendorMinW;
  for (const auto& vendor : vendors()) width = juce::jmax(width, panes::rowWidth(vendor));
  return width;
}

int PluginBrowser::widestPluginRow() const {
  int width = 160;
  for (const auto& entry : entries_) {
    width = juce::jmax(width, panes::rowWidth(entry.name));
    // A name the vendor ships twice says which build it is.
    width = juce::jmax(width, panes::rowWidth(entry.name + " (VST3)"));
    // Search results put name and vendor on one row.
    width = juce::jmax(
        width, panes::rowWidth(entry.name + "  " + panes::dot() + "  " + entry.vendor));
  }
  return width;
}

int PluginBrowser::preferredWidth() const {
  // Both columns scroll, so both need their scrollbar's width; the pane adds
  // its own padding around them.
  return panes::clampWidth(2 * kPad + widestVendorRow() + kGap + widestPluginRow() +
                          2 * kScrollW);
}

std::vector<juce::String> PluginBrowser::vendors() const {
  std::vector<juce::String> names;
  for (const auto& entry : entries_)
    names.push_back(entry.vendor);
  std::sort(names.begin(), names.end(),
            [](const juce::String& a, const juce::String& b) { return a.compareIgnoreCase(b) < 0; });
  names.erase(std::unique(names.begin(), names.end()), names.end());
  return names;
}

void PluginBrowser::buildVendors() {
  auto* content = new RowList();
  vendorRows_.clear();
  const auto names = vendors();
  const int w = juce::jmax(kVendorMinW - kScrollW, vendorColumn_.getWidth() - kScrollW);
  content->setSize(w, juce::jmax(kRowH, static_cast<int>(names.size()) * kRowH));

  int y = 0;
  for (const auto& vendor : names) {
    auto* row = new MenuRow(vendor, std::nullopt, MenuRow::kContext);
    row->setLabelColour(theme::kWhite);
    row->setBounds(0, y, w, kRowH);
    row->onClick = [this, vendor] { pickVendor(vendor); };
    row->onFocus = [this, vendor] {
      scrollRowInto(vendorView_, vendorIndexOf(vendor));
    };
    row->setHelpText(help::text(help::Key::pluginVendor));
    content->addAndMakeVisible(row);
    vendorRows_.emplace_back(vendor, row);
    y += kRowH;
  }
  vendorView_.setViewedComponent(content, /*deleteComponentWhenNoLongerNeeded=*/true);
  vendorView_.setViewPosition(0, 0);

  // Keep the current vendor when it still exists, else take the first one, so
  // the plug-in column is never an empty dead end.
  if (!vendor_.isEmpty() && std::find(names.begin(), names.end(), vendor_) == names.end())
    vendor_.clear();
  if (vendor_.isEmpty() && !names.empty())
    vendor_ = names.front();
  buildPlugins();
}

void PluginBrowser::buildPlugins() {
  auto* content = new RowList();
  pluginRows_.clear();
  const auto items = vendor_.isEmpty() ? std::vector<const EffectEntry*>{} : ofVendor(vendor_);
  const int w = juce::jmax(kVendorMinW, pluginColumn_.getWidth() - kScrollW);
  content->setSize(w, juce::jmax(kRowH, static_cast<int>(items.size()) * kRowH));

  int y = 0;
  for (size_t i = 0; i < items.size(); ++i) {
    const EffectEntry* entry = items[i];
    // Same name twice means the vendor ships both an AU and a VST3: say which.
    juce::String label = entry->name;
    for (size_t j = 0; j < items.size(); ++j)
      if (j != i && items[j]->name.equalsIgnoreCase(entry->name)) {
        label << " (" << shortFormat(*entry) << ")";
        break;
      }
    auto* row = new MenuRow(label, std::nullopt, MenuRow::kContext);
    row->setLabelColour(theme::kWhite);
    row->setBounds(0, y, w, kRowH);
    const EffectEntry chosen = *entry;
    const int rowIndex = static_cast<int>(i);
    row->onClick = [this, chosen] { choose(chosen); };
    row->onFocus = [this, rowIndex] { scrollRowInto(pluginView_, rowIndex); };
    row->setHelpText(help::text(help::Key::pluginItem));
    content->addAndMakeVisible(row);
    pluginRows_.push_back(row);
    y += kRowH;
  }
  pluginView_.setViewedComponent(content, /*deleteComponentWhenNoLongerNeeded=*/true);
  pluginView_.setViewPosition(0, 0);

  for (auto& [vendor, row] : vendorRows_)
    row->setSelected(vendor == vendor_);
}

void PluginBrowser::pickVendor(const juce::String& vendor) {
  vendor_ = vendor;
  buildPlugins();
}

void PluginBrowser::choose(const EffectEntry& entry) {
  if (onChoose)
    onChoose(entry.path, entry.name);
}

void PluginBrowser::focusSearch() {
  if (isShowing())
    search_.focus();
}

void PluginBrowser::mouseDown(const juce::MouseEvent& e) {
  // The field's own padding is not its text editor, so a press in the box's
  // margin would otherwise do nothing at all.
  if (search_.getBounds().contains(e.getPosition()))
    search_.focus();
}

// --- Search ---------------------------------------------------------------

void PluginBrowser::applyQuery(const juce::String& text) {
  query_ = text;
  // Clearing the query restores the two-column list; the results replaced it.
  if (searchActive())
    buildResults();
  else
    buildPlugins();
  resized();
}

void PluginBrowser::buildResults() {
  auto* content = new RowList();
  pluginRows_.clear();
  const auto matches = searchEffectEntries(entries_, query_);
  const int w = juce::jmax(kVendorMinW, getWidth() - 2 * kPad - kScrollW);
  content->setSize(w, juce::jmax(kRowH, static_cast<int>(matches.size()) * kRowH));

  const auto dot = juce::String::fromUTF8("\xc2\xb7");
  int y = 0;
  if (matches.empty()) {
    auto* label = new juce::Label({}, "No matching plug-ins");
    label->setColour(juce::Label::textColourId, theme::kMuted);
    label->setFont(Fonts::sans(13.0f));
    label->setBorderSize({0, MenuRow::kContext.padX, 0, MenuRow::kContext.padX});
    label->setBounds(0, 0, w, kRowH);
    label->setInterceptsMouseClicks(false, false);
    content->addAndMakeVisible(label);
  } else {
    for (size_t i = 0; i < matches.size(); ++i) {
      const auto& entry = entries_[matches[i]];
      auto* row = new MenuRow(entry.name + "  " + dot + "  " + entry.vendor, std::nullopt,
                              MenuRow::kContext);
      row->setLabelColour(theme::kWhite);
      row->setBounds(0, y, w, kRowH);
      const EffectEntry chosen = entry;
      row->onClick = [this, chosen] { choose(chosen); };
      row->setHelpText(help::text(help::Key::pluginItem));
      content->addAndMakeVisible(row);
      pluginRows_.push_back(row);
      y += kRowH;
    }
  }
  pluginView_.setViewedComponent(content, /*deleteComponentWhenNoLongerNeeded=*/true);
  pluginView_.setViewPosition(0, 0);
}

// --- Layout ---------------------------------------------------------------

void PluginBrowser::layoutColumn(juce::Viewport& view, const std::vector<MenuRow*>& rows) {
  auto* content = view.getViewedComponent();
  if (content == nullptr)
    return;
  const int w = juce::jmax(kVendorMinW - kScrollW, view.getWidth() - kScrollW);
  content->setSize(w, juce::jmax(kRowH, static_cast<int>(rows.size()) * kRowH));
  int y = 0;
  for (auto* row : rows) {
    row->setBounds(0, y, w, kRowH);
    y += kRowH;
  }
}

int PluginBrowser::vendorIndexOf(const juce::String& vendor) const {
  for (size_t i = 0; i < vendorRows_.size(); ++i)
    if (vendorRows_[i].first == vendor) return static_cast<int>(i);
  return 0;
}

void PluginBrowser::scrollRowInto(juce::Viewport& view, int index) {
  auto* content = view.getViewedComponent();
  if (content == nullptr) return;
  const int maxY = juce::jmax(0, content->getHeight() - view.getHeight());
  const int want = index * kRowH - (view.getHeight() - kRowH) / 2;
  view.setViewPosition(view.getViewPositionX(), juce::jlimit(0, maxY, want));
}

bool PluginBrowser::keyPressed(const juce::KeyPress& key) {
  // Searching shows one flat results list, so the vendor walk is off there.
  if (searchActive() || vendorRows_.empty()) return false;
  const int count = static_cast<int>(vendorRows_.size());
  int current = vendorIndexOf(vendor_);
  int next = current;
  if (key == juce::KeyPress::upKey)
    --next;
  else if (key == juce::KeyPress::downKey)
    ++next;
  else if (key == juce::KeyPress::pageUpKey)
    next -= 8;
  else if (key == juce::KeyPress::pageDownKey)
    next += 8;
  else if (key == juce::KeyPress::homeKey)
    next = 0;
  else if (key == juce::KeyPress::endKey)
    next = count - 1;
  else
    return false;
  next = juce::jlimit(0, count - 1, next);
  if (next == current) return true;
  const auto vendor = vendorRows_[static_cast<size_t>(next)].first;
  pickVendor(vendor);
  if (auto* row = vendorRows_[static_cast<size_t>(next)].second) {
    if (row->isShowing())
      row->grabKeyboardFocus();  // the row's onFocus does the scrolling
    else
      scrollRowInto(vendorView_, next);
  }
  return true;
}

void PluginBrowser::resized() {
  auto r = getLocalBounds().reduced(kPad, 0);
  r.removeFromTop(kGap + 2);
  search_.setBounds(r.removeFromTop(kSearchH));
  r.removeFromTop(kGap);
  columns_ = r;

  if (searchActive()) {
    // The results list spans both columns. The viewport's parent is the plug-in
    // column, so the column has to take the whole area first: positioning the
    // viewport straight into browser coordinates offset it by the column's own
    // place (down and to the right).
    vendorColumn_.setVisible(false);
    pluginColumn_.setBounds(columns_);
    pluginView_.setBounds(pluginColumn_.getLocalBounds());
    layoutColumn(pluginView_, pluginRows_);
    return;
  }
  vendorColumn_.setVisible(true);
  // Content-sized: the pane was sized (see preferredWidth) to fit both
  // columns, so a fixed share would waste one and clip the other.
  const int vendorW = juce::jlimit(kVendorMinW, juce::jmax(kVendorMinW, columns_.getWidth() / 2),
                                   widestVendorRow());
  vendorColumn_.setBounds(columns_.getX(), columns_.getY(), vendorW, columns_.getHeight());
  pluginColumn_.setBounds(columns_.getX() + vendorW + kGap, columns_.getY(),
                          columns_.getWidth() - vendorW - kGap, columns_.getHeight());
  vendorView_.setBounds(vendorColumn_.getLocalBounds());
  pluginView_.setBounds(pluginColumn_.getLocalBounds());

  std::vector<MenuRow*> vendorList;
  vendorList.reserve(vendorRows_.size());
  for (auto& [vendor, row] : vendorRows_)
    vendorList.push_back(row);
  layoutColumn(vendorView_, vendorList);
  layoutColumn(pluginView_, pluginRows_);
}

// --- Painting -------------------------------------------------------------

void PluginBrowser::paint(juce::Graphics& g) {
  // Focus ring around the search box, so it is obvious where typing lands.
  if (search_.hasFocus())
    paint::border(g, search_.getBounds().toFloat(), 6.0f, theme::kAccent);
}

}  // namespace t3k::ui
