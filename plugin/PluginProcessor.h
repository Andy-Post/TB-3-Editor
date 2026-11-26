#pragma once

#include "JuceMidiTransport.h"
#include "studio/core/StateStore.h"
#include "studio/diagnostics/Diagnostics.h"
#include "tb3/automation/HostParameterApi.h"
#include "tb3/engine/Tb3Engine.h"
#include "tb3/vst3/Vst3HostAdapter.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <cstddef>
#include <vector>

class Tb3Vst3Parameter final : public juce::AudioProcessorParameterWithID {
public:
    Tb3Vst3Parameter(const tb3::automation::HostParameterInfo& info,
                     tb3::vst3::Vst3HostAdapter& adapter,
                     std::size_t parameterIndex);

    float getValue() const override;
    void setValue(float newValue) override;
    float getDefaultValue() const override;
    juce::String getName(int maximumStringLength) const override;
    juce::String getLabel() const override;
    int getNumSteps() const override;
    bool isDiscrete() const override;
    bool isBoolean() const override;
    bool isAutomatable() const override;
    juce::String getText(float value, int maximumStringLength) const override;
    float getValueForText(const juce::String& text) const override;

private:
    const tb3::automation::HostParameterInfo& info_;
    tb3::vst3::Vst3HostAdapter& adapter_;
    std::size_t parameterIndex_ {};
};

class Tb3Vst3Processor final : public juce::AudioProcessor,
                               private juce::Timer {
public:
    Tb3Vst3Processor();
    ~Tb3Vst3Processor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock(juce::AudioBuffer<double>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;
    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String&) override;
    void getStateInformation(juce::MemoryBlock& destinationData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    [[nodiscard]] tb3::vst3::Vst3HostAdapter& hostAdapter();
    [[nodiscard]] const tb3::vst3::Vst3HostAdapter& hostAdapter() const;
    [[nodiscard]] const std::vector<tb3::automation::HostParameterInfo>& hostParameters() const;
    [[nodiscard]] studio::core::ParameterState parameterState(std::size_t parameterIndex) const;
    [[nodiscard]] std::vector<studio::midi::MidiPort> midiPorts() const;
    bool connectDirectDevice(const std::string& inputId, const std::string& outputId);
    void disconnectDirectDevice();
    [[nodiscard]] bool directDeviceConnected() const;

private:
    void timerCallback() override;

    JuceMidiTransport transport_;
    studio::core::StateStore state_;
    studio::diagnostics::SessionLog log_;
    studio::diagnostics::CapabilityReport capabilities_;
    tb3::engine::Tb3Engine engine_;
    tb3::automation::HostParameterApi hostParameters_;
    tb3::vst3::Vst3HostAdapter hostAdapter_;
    std::vector<Tb3Vst3Parameter*> vst3Parameters_;
};
