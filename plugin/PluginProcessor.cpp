#include "PluginProcessor.h"

#include "PluginEditor.h"

Tb3Vst3Parameter::Tb3Vst3Parameter(const tb3::automation::HostParameterInfo& info,
                                   tb3::vst3::Vst3HostAdapter& adapter,
                                   std::size_t parameterIndex)
    : juce::AudioProcessorParameterWithID(juce::ParameterID(info.id, 1), info.name),
      info_(info), adapter_(adapter), parameterIndex_(parameterIndex) {}

float Tb3Vst3Parameter::getValue() const {
    return static_cast<float>(adapter_.currentNormalized(parameterIndex_).value_or(0.0));
}

void Tb3Vst3Parameter::setValue(float newValue) {
    (void) adapter_.submitNormalized(parameterIndex_, static_cast<double>(newValue));
}

float Tb3Vst3Parameter::getDefaultValue() const { return 0.0f; }

juce::String Tb3Vst3Parameter::getName(int maximumStringLength) const {
    return juce::String(info_.name).substring(0, maximumStringLength);
}

juce::String Tb3Vst3Parameter::getLabel() const { return {}; }
int Tb3Vst3Parameter::getNumSteps() const { return info_.stepCount; }
bool Tb3Vst3Parameter::isDiscrete() const { return true; }
bool Tb3Vst3Parameter::isBoolean() const { return info_.stepCount == 2; }
bool Tb3Vst3Parameter::isAutomatable() const { return true; }

juce::String Tb3Vst3Parameter::getText(float value, int maximumStringLength) const {
    const auto raw = adapter_.denormalize(parameterIndex_, static_cast<double>(value));
    return (raw ? juce::String(*raw) : juce::String()).substring(0, maximumStringLength);
}

float Tb3Vst3Parameter::getValueForText(const juce::String& text) const {
    const auto normalized = adapter_.normalize(parameterIndex_, text.getIntValue());
    return static_cast<float>(normalized.value_or(0.0));
}

Tb3Vst3Processor::Tb3Vst3Processor()
    : juce::AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      engine_(transport_, state_, log_, capabilities_),
      hostParameters_(engine_),
      hostAdapter_(hostParameters_, state_, transport_) {
    tb3::engine::applyRecordedTb3HardwareFindings(capabilities_);
    const auto& exposed = hostAdapter_.parameters();
    vst3Parameters_.reserve(exposed.size());
    for (std::size_t i = 0; i < exposed.size(); ++i) {
        auto* parameter = new Tb3Vst3Parameter(exposed[i], hostAdapter_, i);
        addParameter(parameter);
        vst3Parameters_.push_back(parameter);
    }
    startTimerHz(100);
}

Tb3Vst3Processor::~Tb3Vst3Processor() {
    stopTimer();
    transport_.close();
}

void Tb3Vst3Processor::prepareToPlay(double, int) {}
void Tb3Vst3Processor::releaseResources() {}

bool Tb3Vst3Processor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainInputChannelSet() == layouts.getMainOutputChannelSet()
        && (layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono()
            || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo());
}

void Tb3Vst3Processor::processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) {}
void Tb3Vst3Processor::processBlock(juce::AudioBuffer<double>&, juce::MidiBuffer&) {}

juce::AudioProcessorEditor* Tb3Vst3Processor::createEditor() { return new Tb3Vst3Editor(*this); }
bool Tb3Vst3Processor::hasEditor() const { return true; }
const juce::String Tb3Vst3Processor::getName() const { return JucePlugin_Name; }
bool Tb3Vst3Processor::acceptsMidi() const { return false; }
bool Tb3Vst3Processor::producesMidi() const { return false; }
bool Tb3Vst3Processor::isMidiEffect() const { return false; }
double Tb3Vst3Processor::getTailLengthSeconds() const { return 0.0; }
int Tb3Vst3Processor::getNumPrograms() { return 1; }
int Tb3Vst3Processor::getCurrentProgram() { return 0; }
void Tb3Vst3Processor::setCurrentProgram(int) {}
const juce::String Tb3Vst3Processor::getProgramName(int) { return {}; }
void Tb3Vst3Processor::changeProgramName(int, const juce::String&) {}

void Tb3Vst3Processor::getStateInformation(juce::MemoryBlock& destinationData) {
    juce::XmlElement state("TB3VST3State");
    state.setAttribute("version", 1);
    for (std::size_t i = 0; i < hostAdapter_.parameters().size(); ++i) {
        const auto value = hostAdapter_.currentNormalized(i);
        if (!value) continue;
        auto* parameter = state.createNewChildElement("Parameter");
        parameter->setAttribute("id", hostAdapter_.parameters()[i].id);
        parameter->setAttribute("normalized", *value);
    }
    copyXmlToBinary(state, destinationData);
}

void Tb3Vst3Processor::setStateInformation(const void* data, int sizeInBytes) {
    const auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml || !xml->hasTagName("TB3VST3State")) return;
    for (auto* child : xml->getChildIterator()) {
        if (!child->hasTagName("Parameter")) continue;
        const auto id = child->getStringAttribute("id").toStdString();
        const auto normalized = child->getDoubleAttribute("normalized", -1.0);
        const auto& exposed = hostAdapter_.parameters();
        for (std::size_t i = 0; i < exposed.size(); ++i) {
            if (exposed[i].id == id) {
                (void) hostAdapter_.submitNormalized(i, normalized);
                break;
            }
        }
    }
}

tb3::vst3::Vst3HostAdapter& Tb3Vst3Processor::hostAdapter() { return hostAdapter_; }
const tb3::vst3::Vst3HostAdapter& Tb3Vst3Processor::hostAdapter() const { return hostAdapter_; }

const std::vector<tb3::automation::HostParameterInfo>& Tb3Vst3Processor::hostParameters() const {
    return hostAdapter_.parameters();
}

studio::core::ParameterState Tb3Vst3Processor::parameterState(std::size_t parameterIndex) const {
    return state_.get(hostAdapter_.parameters().at(parameterIndex).logicalId);
}

std::vector<studio::midi::MidiPort> Tb3Vst3Processor::midiPorts() const {
    return transport_.enumeratePorts();
}

bool Tb3Vst3Processor::connectDirectDevice(const std::string& inputId, const std::string& outputId) {
    return engine_.connect(inputId, outputId);
}

void Tb3Vst3Processor::disconnectDirectDevice() { engine_.disconnect(); }
bool Tb3Vst3Processor::directDeviceConnected() const { return transport_.isOpen(); }

void Tb3Vst3Processor::timerCallback() {
    const auto now = std::chrono::steady_clock::now();
    (void) hostAdapter_.tick(now);
    engine_.tick(now);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Tb3Vst3Processor(); }
