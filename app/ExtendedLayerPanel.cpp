#include "ExtendedLayerPanel.h"

namespace {
constexpr auto violet = 0xffa970ff;
constexpr auto violetPanel = 0xff241b31;
constexpr auto violetBorder = 0xff67428d;
constexpr auto text = 0xffe9e3f1;
constexpr auto muted = 0xffb8a9c8;
// AC12 (decision 14.11.): with the Extended Layer OFF the panel is neutral, never violet.
constexpr auto neutralPanel = 0xff232727;
constexpr auto neutralBorder = 0xff313736;
constexpr auto neutralChip = 0xff454b49;
constexpr auto neutralText = 0xffe5e8e7;
constexpr auto neutralMuted = 0xff8f9896;
}

ExtendedLayerPanel::ExtendedLayerPanel(ChangeCallback onChange, ReadCallback onRead)
    : onChange_(std::move(onChange)), onRead_(std::move(onRead)) {
    setComponentID("extended-layer-safety-panel");
    addAndMakeVisible(chip_);
    addAndMakeVisible(enabled_);
    addAndMakeVisible(read_);
    addAndMakeVisible(warning_);
    addAndMakeVisible(status_);

    chip_.setComponentID("extended-layer-chip");
    chip_.setText("Extended", juce::dontSendNotification);
    chip_.setJustificationType(juce::Justification::centred);
    chip_.setFont(juce::Font(juce::FontOptions(12.0f).withStyle("Bold")));

    enabled_.setComponentID("extended-layer-toggle");
    enabled_.setToggleState(false, juce::dontSendNotification);
    enabled_.onClick = [this] {
        refreshStatus();
        refreshReadState();
        if (onChange_) onChange_(enabled_.getToggleState());
    };

    read_.setComponentID("extended-layer-read");
    read_.setTooltip("LFO- und VCF-Extended-Blöcke manuell lesen");
    read_.onClick = [this] {
        if (enabled_.getToggleState() && readAvailable_ && onRead_) onRead_();
    };

    warning_.setComponentID("extended-layer-warning");
    warning_.setText(juce::String::fromUTF8("Nicht von Roland dokumentierte, experimentelle Funktionen. Vor Tests ein vollst\xC3\xA4ndiges Backup erstellen."),
                     juce::dontSendNotification);
    warning_.setJustificationType(juce::Justification::centredLeft);
    warning_.setMinimumHorizontalScale(0.8f);

    status_.setComponentID("extended-layer-status");
    status_.setJustificationType(juce::Justification::centredLeft);
    status_.setMinimumHorizontalScale(0.8f);
    refreshStatus();
    refreshReadState();
}

void ExtendedLayerPanel::setCapabilityStatus(studio::core::CapabilityStatus lfoReadStatus,
                                             studio::core::CapabilityStatus vcfReadStatus,
                                             studio::core::CapabilityStatus writeStatus) {
    lfoReadStatus_ = lfoReadStatus;
    vcfReadStatus_ = vcfReadStatus;
    writeStatus_ = writeStatus;
    refreshStatus();
}

void ExtendedLayerPanel::setReadAvailable(bool available) {
    readAvailable_ = available;
    refreshReadState();
}

void ExtendedLayerPanel::setDiagnosticsMode(bool enabled) {
    diagnosticsMode_ = enabled;
    status_.setVisible(enabled);
    resized();
}

bool ExtendedLayerPanel::extendedLayerEnabled() const { return enabled_.getToggleState(); }

void ExtendedLayerPanel::paint(juce::Graphics& graphics) {
    const bool on = enabled_.getToggleState();
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    graphics.setColour(juce::Colour(on ? violetPanel : neutralPanel));
    graphics.fillRoundedRectangle(bounds, 7.0f);
    graphics.setColour(juce::Colour(on ? violetBorder : neutralBorder));
    graphics.drawRoundedRectangle(bounds, 7.0f, 1.0f);
}

void ExtendedLayerPanel::applyTone() {
    // AC12: violet frame and chip only while the layer is ON; OFF is neutral.
    const bool on = enabled_.getToggleState();
    chip_.setColour(juce::Label::backgroundColourId, juce::Colour(on ? violet : neutralChip));
    chip_.setColour(juce::Label::textColourId, juce::Colour(on ? 0xff160e20 : neutralText));
    enabled_.setColour(juce::ToggleButton::textColourId, juce::Colour(on ? text : neutralText));
    enabled_.setColour(juce::ToggleButton::tickColourId, juce::Colour(on ? violet : neutralText));
    warning_.setColour(juce::Label::textColourId, juce::Colour(on ? text : neutralText));
    status_.setColour(juce::Label::textColourId, juce::Colour(on ? muted : neutralMuted));
    repaint();
}

namespace {
constexpr int lineHeight = 18;
constexpr int linePadding = 8;
}

// Lines a label needs so that its text is not squeezed below 80 %.
int ExtendedLayerPanel::linesFor(const juce::Label& label, int labelWidth) {
    const float room = 0.8f * static_cast<float>(std::max(40, labelWidth - 10)); // label border 5 + 5
    const float natural = juce::GlyphArrangement::getStringWidth(label.getFont(), label.getText());
    return juce::jlimit(1, 6, static_cast<int>(std::ceil(natural / room)));
}

int ExtendedLayerPanel::heightForWidth(int width) const {
    const int inner = width - 20;
    return 14 + 26 + linesFor(warning_, inner) * lineHeight + linePadding
        + (diagnosticsMode_ ? linesFor(status_, inner) * lineHeight + linePadding : 0);
}

void ExtendedLayerPanel::resized() {
    auto area = getLocalBounds().reduced(10, 7);
    auto top = area.removeFromTop(26);
    chip_.setBounds(top.removeFromLeft(76).reduced(1, 2));
    read_.setBounds(top.removeFromRight(126).reduced(3, 0));
    enabled_.setBounds(top.reduced(8, 0));
    warning_.setBounds(area.removeFromTop(linesFor(warning_, area.getWidth()) * lineHeight + linePadding));
    if (diagnosticsMode_) status_.setBounds(area.removeFromTop(linesFor(status_, area.getWidth()) * lineHeight + linePadding));
    else status_.setBounds({});
}

void ExtendedLayerPanel::refreshReadState() {
    const bool enabled = enabled_.getToggleState();
    read_.setVisible(enabled);
    read_.setEnabled(enabled && readAvailable_);
}

void ExtendedLayerPanel::refreshStatus() {
    applyTone();
    const auto state = enabled_.getToggleState() ? "Enabled" : "Disabled";
    status_.setText(juce::String(state) + " · LFO read: "
                        + studio::core::toString(lfoReadStatus_) + " · VCF read: "
                        + studio::core::toString(vcfReadStatus_) + " · reversible write: "
                        + studio::core::toString(writeStatus_),
                    juce::dontSendNotification);
}
