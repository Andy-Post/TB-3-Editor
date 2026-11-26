#include "PluginEditor.h"

#include <cmath>

namespace {
constexpr auto background = 0xff111313;
constexpr auto panel = 0xff1a1d1d;
constexpr auto text = 0xffe5e8e7;
constexpr auto muted = 0xff8f9896;
constexpr auto accent = 0xff55f06f;
constexpr int rowHeight = 54;
}

class Tb3Vst3Editor::ParameterRow final : public juce::Component {
public:
    ParameterRow(Tb3Vst3Processor& processor, std::size_t index)
        : processor_(processor), index_(index), info_(processor.hostParameters().at(index)),
          parameter_(processor.getParameters()[static_cast<int>(index)]) {
        addAndMakeVisible(name_);
        addAndMakeVisible(value_);
        addAndMakeVisible(slider_);
        addAndMakeVisible(automation_);
        name_.setText(info_.name, juce::dontSendNotification);
        name_.setColour(juce::Label::textColourId, juce::Colour(text));
        value_.setColour(juce::Label::textColourId, juce::Colour(muted));
        value_.setJustificationType(juce::Justification::centredRight);
        automation_.setColour(juce::Label::textColourId, juce::Colour(accent));
        automation_.setJustificationType(juce::Justification::centred);
        slider_.setSliderStyle(juce::Slider::LinearHorizontal);
        slider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider_.setRange(info_.minimum, info_.maximum, 1.0);
        slider_.onDragStart = [this] { parameter_->beginChangeGesture(); };
        slider_.onDragEnd = [this] { parameter_->endChangeGesture(); };
        slider_.onValueChange = [this] {
            if (refreshing_) return;
            const auto normalized = processor_.hostAdapter().normalize(index_,
                static_cast<int>(std::llround(slider_.getValue())));
            if (normalized) parameter_->setValueNotifyingHost(static_cast<float>(*normalized));
        };
        refresh();
    }

    void refresh() {
        const auto state = processor_.parameterState(index_);
        refreshing_ = true;
        if (state.workingValue) slider_.setValue(*state.workingValue, juce::dontSendNotification);
        refreshing_ = false;
        juce::String status = state.workingValue ? juce::String(*state.workingValue)
                                                 : juce::String::charToString(0x2013);
        status += "  " + juce::String(studio::core::toString(state.source));
        status += " / " + juce::String(studio::core::toString(state.confidence));
        if (state.pending) status += " / pending";
        value_.setText(status, juce::dontSendNotification);
        automation_.setText(processor_.hostAdapter().isAutomationActive(index_)
                                ? juce::String::fromUTF8("●") : "",
                            juce::dontSendNotification);
    }

    void paint(juce::Graphics& graphics) override {
        graphics.setColour(juce::Colour(panel));
        graphics.fillRoundedRectangle(getLocalBounds().toFloat().reduced(2.0f), 5.0f);
    }

    void resized() override {
        auto area = getLocalBounds().reduced(8, 4);
        automation_.setBounds(area.removeFromRight(20));
        value_.setBounds(area.removeFromRight(230));
        name_.setBounds(area.removeFromLeft(190));
        slider_.setBounds(area.reduced(6, 0));
    }

private:
    Tb3Vst3Processor& processor_;
    std::size_t index_ {};
    const tb3::automation::HostParameterInfo& info_;
    juce::AudioProcessorParameter* parameter_ {};
    juce::Label name_;
    juce::Label value_;
    juce::Slider slider_;
    juce::Label automation_;
    bool refreshing_ {false};
};

Tb3Vst3Editor::Tb3Vst3Editor(Tb3Vst3Processor& processor)
    : juce::AudioProcessorEditor(processor), processor_(processor) {
    setSize(780, 600);
    setResizable(true, true);
    setResizeLimits(620, 420, 1200, 900);

    for (auto* component : std::initializer_list<juce::Component*> {
             &title_, &transportLabel_, &hostCapabilityLabel_, &inputPorts_, &outputPorts_,
             &refreshButton_, &connectButton_, &viewport_})
        addAndMakeVisible(component);

    title_.setText("TB-3 EDITOR / VST3", juce::dontSendNotification);
    title_.setFont(juce::Font(juce::FontOptions(20.0f).withStyle("Bold")));
    title_.setColour(juce::Label::textColourId, juce::Colour(accent));
    transportLabel_.setColour(juce::Label::textColourId, juce::Colour(text));
    hostCapabilityLabel_.setColour(juce::Label::textColourId, juce::Colour(muted));
    const auto exposesHostEventBus = processor_.acceptsMidi() || processor_.producesMidi();
    hostCapabilityLabel_.setText(exposesHostEventBus
            ? "Host MIDI: UNTESTED  ·  Host SysEx: UNTESTED"
            : "Host MIDI: UNAVAILABLE  ·  Host SysEx: UNAVAILABLE",
        juce::dontSendNotification);
    inputPorts_.setTextWhenNothingSelected("Direct Device input");
    outputPorts_.setTextWhenNothingSelected("Direct Device output");
    refreshButton_.onClick = [this] { refreshPorts(); };
    connectButton_.onClick = [this] { connectOrDisconnect(); };

    const auto count = processor_.hostParameters().size();
    rows_.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        auto row = std::make_unique<ParameterRow>(processor_, i);
        parameterContent_.addAndMakeVisible(*row);
        rows_.push_back(std::move(row));
    }
    viewport_.setViewedComponent(&parameterContent_, false);
    viewport_.setScrollBarsShown(true, false);
    refreshPorts();
    refreshTransportStatus();
    resized();
    startTimerHz(10);
}

Tb3Vst3Editor::~Tb3Vst3Editor() { stopTimer(); }

void Tb3Vst3Editor::paint(juce::Graphics& graphics) {
    graphics.fillAll(juce::Colour(background));
    graphics.setColour(juce::Colour(0xff2a2f2e));
    graphics.drawHorizontalLine(58, 0.0f, static_cast<float>(getWidth()));
}

void Tb3Vst3Editor::resized() {
    auto area = getLocalBounds().reduced(10);
    auto heading = area.removeFromTop(42);
    title_.setBounds(heading.removeFromLeft(260));
    transportLabel_.setBounds(heading.removeFromLeft(230));
    hostCapabilityLabel_.setBounds(heading);

    auto connection = area.removeFromTop(48).reduced(0, 6);
    inputPorts_.setBounds(connection.removeFromLeft(210).reduced(2, 0));
    outputPorts_.setBounds(connection.removeFromLeft(210).reduced(2, 0));
    refreshButton_.setBounds(connection.removeFromLeft(120).reduced(2, 0));
    connectButton_.setBounds(connection.removeFromLeft(100).reduced(2, 0));
    viewport_.setBounds(area);

    const int contentWidth = std::max(580, viewport_.getWidth() - 14);
    parameterContent_.setSize(contentWidth, static_cast<int>(rows_.size()) * rowHeight);
    for (std::size_t i = 0; i < rows_.size(); ++i)
        rows_[i]->setBounds(0, static_cast<int>(i) * rowHeight, contentWidth, rowHeight);
}

void Tb3Vst3Editor::timerCallback() {
    for (auto& row : rows_) row->refresh();
    refreshTransportStatus();
}

void Tb3Vst3Editor::refreshPorts() {
    const auto previousInput = inputPorts_.getSelectedItemIndex();
    const auto previousOutput = outputPorts_.getSelectedItemIndex();
    inputPorts_.clear();
    outputPorts_.clear();
    inputIds_.clear();
    outputIds_.clear();
    for (const auto& port : processor_.midiPorts()) {
        if (port.input) {
            inputIds_.push_back(port.identifier);
            inputPorts_.addItem(port.name, static_cast<int>(inputIds_.size()));
        }
        if (port.output) {
            outputIds_.push_back(port.identifier);
            outputPorts_.addItem(port.name, static_cast<int>(outputIds_.size()));
        }
    }
    if (!inputIds_.empty())
        inputPorts_.setSelectedItemIndex(juce::jlimit(0, static_cast<int>(inputIds_.size()) - 1,
                                                      previousInput));
    if (!outputIds_.empty())
        outputPorts_.setSelectedItemIndex(juce::jlimit(0, static_cast<int>(outputIds_.size()) - 1,
                                                       previousOutput));
}

void Tb3Vst3Editor::connectOrDisconnect() {
    if (processor_.directDeviceConnected()) {
        processor_.disconnectDirectDevice();
    } else {
        const auto input = inputPorts_.getSelectedItemIndex();
        const auto output = outputPorts_.getSelectedItemIndex();
        if (input >= 0 && output >= 0)
            processor_.connectDirectDevice(inputIds_[static_cast<std::size_t>(input)],
                                           outputIds_[static_cast<std::size_t>(output)]);
    }
    refreshTransportStatus();
}

void Tb3Vst3Editor::refreshTransportStatus() {
    const auto path = processor_.hostAdapter().transportPath();
    transportLabel_.setText("Transport: "
        + juce::String(tb3::vst3::Vst3HostAdapter::transportPathName(path).data()),
        juce::dontSendNotification);
    connectButton_.setButtonText(processor_.directDeviceConnected() ? "Disconnect" : "Connect");
}
