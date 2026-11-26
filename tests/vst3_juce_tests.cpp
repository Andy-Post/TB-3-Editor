#include "PluginProcessor.h"

#include <juce_events/juce_events.h>

#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>

namespace {

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

std::size_t indexOf(const Tb3Vst3Processor& processor, const std::string& id) {
    const auto& exposed = processor.hostParameters();
    for (std::size_t i = 0; i < exposed.size(); ++i) {
        if (exposed[i].id == id) return i;
    }
    throw std::runtime_error("missing VST3 parameter: " + id);
}

std::size_t laidOutSliderCount(const juce::Component& component) {
    std::size_t count = 0;
    for (int i = 0; i < component.getNumChildComponents(); ++i) {
        const auto* child = component.getChildComponent(i);
        if (dynamic_cast<const juce::Slider*>(child) != nullptr && !child->getBounds().isEmpty()) ++count;
        count += laidOutSliderCount(*child);
    }
    return count;
}

bool hasLabelText(const juce::Component& component, const juce::String& expected) {
    for (int i = 0; i < component.getNumChildComponents(); ++i) {
        const auto* child = component.getChildComponent(i);
        if (const auto* label = dynamic_cast<const juce::Label*>(child);
            label != nullptr && label->getText() == expected)
            return true;
        if (hasLabelText(*child, expected)) return true;
    }
    return false;
}

} // namespace

int main() {
    try {
        juce::ScopedJuceInitialiser_GUI juce;
        Tb3Vst3Processor processor;

        const auto& exposed = processor.hostParameters();
        const auto& juceParameters = processor.getParameters();
        require(!exposed.empty(), "plugin exposes no parameters");
        require(static_cast<std::size_t>(juceParameters.size()) == exposed.size(),
                "JUCE parameter count differs from Slice-10 host API");

        std::set<std::string> ids;
        for (std::size_t i = 0; i < exposed.size(); ++i) {
            const auto* parameter = dynamic_cast<const juce::AudioProcessorParameterWithID*>(
                juceParameters[static_cast<int>(i)]);
            require(parameter != nullptr, "plugin parameter has no stable JUCE ID");
            require(parameter->paramID.toStdString() == exposed[i].id,
                    "JUCE parameter ID differs from canonical host ID");
            require(parameter->getName(1024).toStdString() == exposed[i].name,
                    "JUCE parameter name differs from host metadata");
            require(parameter->getNumSteps() == exposed[i].stepCount,
                    "JUCE parameter steps differ from host metadata");
            require(ids.insert(exposed[i].id).second, "plugin parameter ID is duplicated");
        }
        require(!ids.contains("tb3.modulation") && !ids.contains("tb3.expression"),
                "plugin exposes unapproved parameters");
        require(!processor.acceptsMidi() && !processor.producesMidi(),
                "plugin claims an unverified host MIDI route");

        const auto cutoff = indexOf(processor, "tb3.cutoff");
        juceParameters[static_cast<int>(cutoff)]->setValue(0.75f);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        juce::Timer::callPendingTimersSynchronously();
        const auto state = processor.parameterState(cutoff);
        require(state.workingValue == std::optional(95),
                "JUCE parameter set did not reach canonical Core state");
        require(state.source == studio::core::ValueSource::Host,
                "JUCE parameter set lost HOST source");
        require(state.confidence == studio::core::Confidence::Assumed && state.pending,
                "offline JUCE parameter set did not preserve ASSUMED/pending semantics");

        std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
        require(editor != nullptr && editor->getWidth() >= 620 && editor->getHeight() >= 420,
                "plugin mini editor could not be created");
        require(laidOutSliderCount(*editor) == exposed.size(),
                "plugin mini editor did not lay out every exposed host parameter");
        require(hasLabelText(*editor,
                    "Host MIDI: UNAVAILABLE  ·  Host SysEx: UNAVAILABLE"),
                "plugin editor does not reflect its absent host event bus");

        std::cout << "PASS JUCE/VST3 parameter metadata, delegation and mini editor\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
