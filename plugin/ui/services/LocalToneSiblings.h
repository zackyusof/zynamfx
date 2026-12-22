#pragma once

#include <juce_core/juce_core.h>

#include <algorithm>

namespace t3k::ui {

inline juce::Array<juce::File> localToneSiblings(const juce::File& source) {
  juce::Array<juce::File> files;
  const auto extension = source.getFileExtension().toLowerCase();
  if (extension != ".nam" && extension != ".wav")
    return files;

  for (const auto& entry : juce::RangedDirectoryIterator(source.getParentDirectory(), false,
                                                        "*", juce::File::findFiles)) {
    const auto file = entry.getFile();
    if (file.getFileExtension().equalsIgnoreCase(extension) && !entry.isHidden() &&
        !file.getFileName().startsWith("._"))
      files.add(file);
  }
  std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b) {
    const auto left = a.getFileName();
    const auto right = b.getFileName();
    const auto order = left.compareNatural(right);
    return order == 0 ? left.compare(right) < 0 : order < 0;
  });
  return files;
}

}  // namespace t3k::ui
