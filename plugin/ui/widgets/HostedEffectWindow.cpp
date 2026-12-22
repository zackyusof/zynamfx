#include "HostedEffectWindow.h"

#include <map>

#include "backend/Backend.h"
#include "core/WindowCapture.h"

namespace t3k::ui {

namespace {

juce::ChangeBroadcaster& graphicBroadcaster() {
  static juce::ChangeBroadcaster broadcaster;
  return broadcaster;
}

juce::CriticalSection& graphicLock() {
  static juce::CriticalSection lock;
  return lock;
}

std::map<std::string, juce::Image>& graphicMap() {
  static std::map<std::string, juce::Image> images;
  return images;
}

class HostedEffectWindow;
std::map<std::string, HostedEffectWindow*>& windowMap();

// A top-level window hosting the plugin's own editor. Closing it deletes the
// window; the plugin instance is shared-owned, so the effect stays in the chain.
// After it has painted once it snapshots the editor as the slot's static graphic.
class HostedEffectWindow : public juce::DocumentWindow, private juce::Timer {
public:
  HostedEffectWindow(std::shared_ptr<juce::AudioPluginInstance> instance,
                     const juce::String& name, std::string blockId)
      : juce::DocumentWindow(name, juce::Colours::darkgrey,
                             juce::DocumentWindow::closeButton),
        instance_(std::move(instance)),
        blockId_(std::move(blockId)) {
    // Finalise the native peer before attaching a third-party NSView. Changing
    // the title bar afterwards recreates the peer and reparents the AU view;
    // some iPlug editors (including ATTRACTOR) crash on that second attachment.
    setUsingNativeTitleBar(true);
    auto* editor = instance_->createEditorAndMakeActive();
    if (editor == nullptr)
      editor = new juce::GenericAudioProcessorEditor(*instance_);
    setContentOwned(editor, true);
    centreWithSize(juce::jmax(400, editor->getWidth()),
                   juce::jmax(300, editor->getHeight()));
    setVisible(true);
    toFront(true);
    startTimer(400);  // capture after it has painted on screen
    windowMap()[blockId_] = this;
  }
  ~HostedEffectWindow() override {
    stopTimer();
    const auto it = windowMap().find(blockId_);
    if (it != windowMap().end() && it->second == this) windowMap().erase(it);
    clearContentComponent();
  }
  void closeButtonPressed() override { delete this; }

private:
  void timerCallback() override {
    stopTimer();
    // Real on-screen pixels: a JUCE component snapshot is blank for native views.
    auto image = captureComponentWindow(*this);
    if (!image.isValid()) return;
    {
      const juce::ScopedLock sl(graphicLock());
      graphicMap()[blockId_] = image;
    }
    graphicBroadcaster().sendChangeMessage();
  }

  std::shared_ptr<juce::AudioPluginInstance> instance_;
  std::string blockId_;
};

// The editor window currently open for each block (at most one). Clicking an
// occupied effect slot again closes it: a second window would find the active
// editor already taken and fall back to generic parameter faders.
std::map<std::string, HostedEffectWindow*>& windowMap() {
  static std::map<std::string, HostedEffectWindow*> windows;
  return windows;
}

}  // namespace

juce::Image hostedEffectGraphic(const std::string& blockId) {
  const juce::ScopedLock sl(graphicLock());
  auto it = graphicMap().find(blockId);
  return it != graphicMap().end() ? it->second : juce::Image();
}

juce::ChangeBroadcaster& hostedEffectGraphics() { return graphicBroadcaster(); }

bool openHostedEffectEditor(Services& services, const std::string& blockId,
                            const juce::String& name) {
  // Second click on the slot: close the open editor instead of opening another
  // window (the plugin's active editor is taken, so a second window would show
  // generic parameter faders).
  const auto open = windowMap().find(blockId);
  if (open != windowMap().end()) {
    delete open->second;
    return true;
  }
  auto instance = services.backend.hostedEffectInstance(blockId);
  if (instance == nullptr)
    return false;
  new HostedEffectWindow(std::move(instance), name, blockId);
  return true;
}

}  // namespace t3k::ui
