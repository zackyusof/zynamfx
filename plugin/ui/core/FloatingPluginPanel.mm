#include "FloatingPluginPanel.h"

#if JUCE_MAC
#include <algorithm>
#include <vector>

#import <AppKit/AppKit.h>
namespace t3k::ui {
namespace {

constexpr CGFloat kWindowGap = 12;
constexpr CGFloat kScreenInset = 8;
constexpr CGFloat kMinHeight = 290;
constexpr CGFloat kMaxHeight = 550;

NSRect panelBounds(NSWindow* parent, int preferredWidth, int preferredHeight,
                   FloatingPluginPanel::Placement placement) {
  const auto area = NSInsetRect(parent.screen.visibleFrame, kScreenInset, kScreenInset);
  const auto anchor = parent.frame;
  const CGFloat width = std::min(static_cast<CGFloat>(preferredWidth), NSWidth(area));
  const CGFloat height =
      preferredHeight > 0
          ? std::min(static_cast<CGFloat>(preferredHeight), NSHeight(area))
          : std::min(std::clamp(NSHeight(anchor), kMinHeight, kMaxHeight), NSHeight(area));

  if (placement == FloatingPluginPanel::Placement::bottom) {
    // Centred under the editor's bottom edge, outside the window. When there is
    // no room below (the window sits on the dock), it overlaps the window's
    // bottom band instead of leaving the screen.
    CGFloat x = anchor.origin.x + NSWidth(anchor) / 2 - width / 2;
    x = std::clamp(x, NSMinX(area), NSMaxX(area) - width);
    CGFloat y = NSMinY(anchor) - kWindowGap - height;
    if (y < NSMinY(area)) y = NSMinY(anchor) + kWindowGap;
    y = std::clamp(y, NSMinY(area), NSMaxY(area) - height);
    return NSMakeRect(x, y, width, height);
  }

  CGFloat x = NSMaxX(anchor) + kWindowGap;
  const CGFloat left = NSMinX(anchor) - width - kWindowGap;
  if (x + width > NSMaxX(area) && left >= NSMinX(area)) x = left;
  x = std::clamp(x, NSMinX(area), NSMaxX(area) - width);
  const CGFloat y = std::clamp(NSMaxY(anchor) - height, NSMinY(area), NSMaxY(area) - height);
  return NSMakeRect(x, y, width, height);
}

}  // namespace

struct FloatingPluginPanel::Native {
  Native(juce::Component& component, int width, int height, Placement where)
      : content(component), preferredWidth(width), preferredHeight(height), placement(where) {}

  ~Native() {
    for (id observer : observers) [NSNotificationCenter.defaultCenter removeObserver:observer];
    if (panel == nil) return;
    auto* parent = panel.parentWindow;
    const bool restoreFocus = panel.keyWindow && NSApp.active;
    [parent removeChildWindow:panel];
    // JUCE owns the window and releases it with the peer.
    content.removeFromDesktop();
    if (restoreFocus) [parent makeKeyWindow];
  }

  void updatePosition() {
    auto* parent = panel.parentWindow;
    if (parent.screen == nil) return;
    const auto frame = panelBounds(parent, preferredWidth, preferredHeight, placement);
    [panel setFrame:frame display:YES];
    content.setSize(juce::roundToInt(frame.size.width), juce::roundToInt(frame.size.height));
  }

  juce::Component& content;
  int preferredWidth;
  int preferredHeight;
  Placement placement;
  NSWindow* panel = nil;
  std::vector<id> observers;
};

std::unique_ptr<FloatingPluginPanel> FloatingPluginPanel::show(juce::Component& content,
                                                               juce::Component& anchor,
                                                               int preferredWidth,
                                                               int preferredHeight,
                                                               Placement placement) {
  if (!anchor.isShowing() || anchor.getPeer() == nullptr) return {};
  auto* view = static_cast<NSView*>(anchor.getPeer()->getNativeHandle());
  auto* parent = view.window;
  if (!parent.visible || parent.screen == nil) return {};

  auto native = std::make_unique<Native>(content, preferredWidth, preferredHeight, placement);
  const auto frame = panelBounds(parent, preferredWidth, preferredHeight, placement);
  // Let JUCE create and own the native window and its rendering view. Embedding
  // a peer inside an AppKit material view can leave the entire pane undrawn.
  if (content.getPeer() != nullptr || content.getParentComponent() != nullptr) return {};
  content.setBounds(0, 0, juce::roundToInt(frame.size.width), juce::roundToInt(frame.size.height));
  content.addToDesktop(juce::ComponentPeer::windowIsTemporary |
                       juce::ComponentPeer::windowHasDropShadow |
                       juce::ComponentPeer::windowRequiresSynchronousCoreGraphicsRendering);
  auto* peer = content.getPeer();
  auto* peerView = peer != nullptr ? static_cast<NSView*>(peer->getNativeHandle()) : nil;
  auto* panel = peerView.window;
  if (panel == nil || panel == parent) {
    content.removeFromDesktop();
    return {};
  }
  native->panel = panel;
  panel.title = @"Plug-ins";
  panel.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
  panel.hidesOnDeactivate = YES;
  panel.collectionBehavior = NSWindowCollectionBehaviorFullScreenAuxiliary;
  [panel setFrame:frame display:NO];
  content.setVisible(true);
  [parent addChildWindow:panel ordered:NSWindowAbove];

  // Native window moves can move the editor peer without changing the JUCE
  // component bounds. Recompute the side and screen clamp for those events.
  for (NSString* event in @[NSWindowDidMoveNotification, NSWindowDidResizeNotification,
                             NSWindowDidChangeScreenNotification]) {
    auto* state = native.get();
    id observer = [NSNotificationCenter.defaultCenter addObserverForName:event
                                                                  object:parent
                                                                   queue:nil
                                                              usingBlock:^(NSNotification*) {
                                                                state->updatePosition();
                                                              }];
    native->observers.push_back(observer);
  }
  return std::unique_ptr<FloatingPluginPanel>(new FloatingPluginPanel(std::move(native)));
}

FloatingPluginPanel::FloatingPluginPanel(std::unique_ptr<Native> native)
    : native_(std::move(native)) {}
FloatingPluginPanel::~FloatingPluginPanel() = default;
void FloatingPluginPanel::updatePosition() { native_->updatePosition(); }
bool FloatingPluginPanel::canFocus() const { return NSApp.active; }

}  // namespace t3k::ui
#endif
