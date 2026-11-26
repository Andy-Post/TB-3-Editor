#pragma once

#include "studio/core/Types.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>

class ExtendedLayerPanel final : public juce::Component {
public:
    using ChangeCallback = std::function<void(bool)>;
    using ReadCallback = std::function<void()>;

    explicit ExtendedLayerPanel(ChangeCallback onChange, ReadCallback onRead = {});

    void setCapabilityStatus(studio::core::CapabilityStatus lfoReadStatus,
                             studio::core::CapabilityStatus vcfReadStatus,
                             studio::core::CapabilityStatus writeStatus);
    void setReadAvailable(bool available);
    void setDiagnosticsMode(bool enabled);
    [[nodiscard]] bool showsDiagnosticStatus() const { return status_.isVisible(); }
    [[nodiscard]] bool extendedLayerEnabled() const;

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    // Warning and optional diagnostic status wrap in a narrow Sound view.
    [[nodiscard]] int heightForWidth(int width) const;

private:
    [[nodiscard]] static int linesFor(const juce::Label& label, int labelWidth);
    void refreshStatus();
    void refreshReadState();
    void applyTone();

    ChangeCallback onChange_;
    ReadCallback onRead_;
    juce::Label chip_;
    juce::ToggleButton enabled_ {"Enable Extended Layer"};
    juce::TextButton read_ {"Extended lesen"};
    juce::Label warning_;
    juce::Label status_;
    bool readAvailable_ {false};
    bool diagnosticsMode_ {true};
    studio::core::CapabilityStatus lfoReadStatus_ {studio::core::CapabilityStatus::Untested};
    studio::core::CapabilityStatus vcfReadStatus_ {studio::core::CapabilityStatus::Untested};
    studio::core::CapabilityStatus writeStatus_ {studio::core::CapabilityStatus::Untested};
};
