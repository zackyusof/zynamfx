#include "FloatingPluginPanel.h"

#if JUCE_MAC
#include <algorithm>
#include <vector>

#import <AppKit/AppKit.h>
#if __has_include(<AppKit/NSGlassEffectView.h>)
#import <AppKit/NSGlassEffectView.h>
#endif

@interface ZygigPluginPanel : NSPanel
@end

@implementation ZygigPluginPanel
- (BOOL)canBecomeKeyWindow { return YES; }
- (BOOL)canBecomeMainWindow { return NO; }
@end

namespace t3k::ui {
namespace {

constexpr CGFloat kCornerRadius = 18;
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

NSView* installMaterial(NSPanel* panel, NSSize size) {
  const NSRect bounds = NSMakeRect(0, 0, size.width, size.height);
  auto* host = [[NSView alloc] initWithFrame:bounds];
  host.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;

#if __has_include(<AppKit/NSGlassEffectView.h>)
  if (@available(macOS 26.0, *)) {
    auto* glass = [[NSGlassEffectView alloc] initWithFrame:bounds];
    glass.cornerRadius = kCornerRadius;
    glass.style = NSGlassEffectViewStyleRegular;
    glass.contentView = host;
    panel.contentView = glass;
    [glass release];
    return [host autorelease];
  }
#endif

  auto* material = [[NSVisualEffectView alloc] initWithFrame:bounds];
  material.material = NSVisualEffectMaterialHUDWindow;
  material.blendingMode = NSVisualEffectBlendingModeBehindWindow;
  material.state = NSVisualEffectStateActive;
  material.wantsLayer = YES;
  material.layer.cornerRadius = kCornerRadius;
  material.layer.masksToBounds = YES;
  [material addSubview:host];
  panel.contentView = material;
  [material release];
  return [host autorelease];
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
    content.removeFromDesktop();
    [parent removeChildWindow:panel];
    [panel orderOut:nil];
    [panel close];
    [panel release];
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
  ZygigPluginPanel* panel = nil;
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
  auto* panel = [[ZygigPluginPanel alloc] initWithContentRect:frame
                                                  styleMask:NSWindowStyleMaskBorderless
                                                    backing:NSBackingStoreBuffered
                                                      defer:NO];
  if (panel == nil) return {};
  native->panel = panel;
  panel.releasedWhenClosed = NO;
  panel.title = @"Plug-ins";
  panel.opaque = NO;
  panel.backgroundColor = NSColor.clearColor;
  panel.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
  panel.hasShadow = YES;
  panel.hidesOnDeactivate = YES;
  panel.collectionBehavior = NSWindowCollectionBehaviorFullScreenAuxiliary;

  auto* host = installMaterial(panel, frame.size);
  content.setBounds(0, 0, juce::roundToInt(frame.size.width), juce::roundToInt(frame.size.height));
  content.addToDesktop(juce::ComponentPeer::windowRequiresSynchronousCoreGraphicsRendering, host);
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
