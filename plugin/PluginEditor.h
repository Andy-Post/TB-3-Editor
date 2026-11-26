#pragma once

#include "PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <memory>
#include <vector>

class Tb3Vst3Editor final : public juce::AudioProcessorEditor,
                            private juce::Timer {
public:
    explicit Tb3Vst3Editor(Tb3Vst3Processor& processor);
    ~Tb3Vst3Editor() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    class ParameterRow;

    void timerCallback() override;
    void refreshPorts();
    void connectOrDisconnect();
    void refreshTransportStatus();

    Tb3Vst3Processor& processor_;
    juce::Label title_;
    juce::Label transportLabel_;
    juce::Label hostCapabilityLabel_;
    juce::ComboBox inputPorts_;
    juce::ComboBox outputPorts_;
    juce::TextButton refreshButton_ {"Refresh ports"};
    juce::TextButton connectButton_ {"Connect"};
    juce::Viewport viewport_;
    juce::Component parameterContent_;
    std::vector<std::unique_ptr<ParameterRow>> rows_;
    std::vector<std::string> inputIds_;
    std::vector<std::string> outputIds_;
};
