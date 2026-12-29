// E1: tests against the real MainComponent (R2: tb3_ui_tests never linked it).
// Runs in-process with an isolated data folder (TB3EDITOR_DATA_DIR); it never
// opens MIDI ports and never touches the user's library.
#include "MainComponent.h"
#include "StandardView.h"
#include "ReadAllFeedback.h"
#include "SendFeedback.h"

#include <juce_events/juce_events.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <thread>
#include <vector>

struct MainComponentProbe {
    static juce::ComboBox& clockSource(MainComponent& c) { return c.clockSourceBox_; }
    static ClockInputPort& clockPort(MainComponent& c) { return c.clockPort_; }
    static void superviseClock(MainComponent& c, const std::vector<studio::midi::MidiPort>& ports,
                               std::chrono::steady_clock::time_point now, double nowMs) { c.superviseClockInput(ports, now, nowMs); }
    static juce::Label& clockStatus(MainComponent& c) { c.refreshClockStatus(); return c.clockStatus_; }
    static studio::core::StateStore& state(MainComponent& c) { return c.state_; }
    static tb3::engine::Tb3Engine& engine(MainComponent& c) { return c.engine_; }
    static studio::diagnostics::SessionLog& log(MainComponent& c) { return c.log_; }
    static void tick(MainComponent& c) { c.timerCallback(); }
    static void tickAt(MainComponent& c, double nowMs) { c.tickAt(std::chrono::steady_clock::now(), nowMs); }
    // Older flows load deliberately over local edits; the Load question is accepted for them.
    static void acceptLoadOverUnsaved(MainComponent& c) { c.confirmLoadReplaces_ = [](const juce::String&) { return true; }; }
    static void load(MainComponent& c, const tb3::library::Patch& patch) {
        acceptLoadOverUnsaved(c);
        c.currentPatch_ = patch;
        c.loadPatch();
    }
    static void refreshLibrary(MainComponent& c) { c.refreshLibrary(); }
    static juce::Label& libraryProblems(MainComponent& c) { return c.libraryProblems_; }
    static ExtendedLayerPanel& extendedPanel(MainComponent& c) { return c.extendedLayerPanel_; }
    static void select(MainComponent& c, const std::string& id) { c.selectParameter(id); }
    static void showLibrary(MainComponent& c) { c.showView(MainComponent::View::Library); }
    static void showDevice(MainComponent& c) { c.showView(MainComponent::View::Device); }
    static void showPerformance(MainComponent& c) { c.showView(MainComponent::View::Performance); }
    static void showSound(MainComponent& c) { c.showView(MainComponent::View::Sound); }
    static void showEffects(MainComponent& c) { c.showView(MainComponent::View::Effects); }
    static void setMonitor(MainComponent& c, bool on) { c.monitorVisible_ = on; c.resized(); }
    static void setExpert(MainComponent& c, bool on) { c.expertMode_.setToggleState(on, juce::dontSendNotification); }
    static void setEverConnected(MainComponent& c) { c.everConnected_ = true; c.reconnectPolicy_.noteConnected(); }
    static bool mini(MainComponent& c) { return c.layout_ == MainComponent::Layout::Mini; }
    static juce::Label& syncPill(MainComponent& c) { return c.syncPill_; }
    static juce::Label& dirty(MainComponent& c) { return c.dirtyIndicator_; }
    static juce::Label& sheet(MainComponent& c) { return c.reconnectSheet_; }
    static juce::Label& transferStatus(MainComponent& c) { return c.transferStatus_; }
    static juce::TextEditor& inspector(MainComponent& c) { return c.inspectorText_; }
    static juce::TextEditor& capability(MainComponent& c) { return c.capabilityText_; }
    static juce::TextEditor& monitor(MainComponent& c) { return c.monitor_; }
    static juce::Component& monitorToggle(MainComponent& c) { return c.monitorToggle_; }
    static juce::Component& expertMode(MainComponent& c) { return c.expertMode_; }
    static juce::Component& timeoutLabel(MainComponent& c) { return c.timeoutLabel_; }
    static juce::Component& timeoutSlider(MainComponent& c) { return c.timeoutSlider_; }
    static juce::Component& exportButton(MainComponent& c) { return c.exportButton_; }
    static juce::Component& exportStatusComponent(MainComponent& c) { return c.exportStatus_; }
    static juce::Label& connectionTitle(MainComponent& c) { return c.connectionTitle_; }
    static void exportDiagnostics(MainComponent& c) { c.exportDiagnostics(); }
    static void setExportResult(MainComponent& c, std::function<void(bool, const juce::File&, const juce::String&)> show) {
        c.showExportResult_ = std::move(show);
    }
    static void exportDialogAction(int choice, const juce::File& folder) { MainComponent::exportDialogAction(choice, folder); }
    static bool diagnostics(MainComponent& c) { return c.diagnosticsMode_; }
    static juce::TextEditor& patchName(MainComponent& c) { return c.patchName_; }
    static juce::Component& inspectorPanel(MainComponent& c) { return c.inspector_; }
    static juce::Component& devicePanel(MainComponent& c) { return c.devicePanel_; }
    static juce::Component& libraryPanel(MainComponent& c) { return c.libraryPanel_; }
    static juce::Viewport& viewport(MainComponent& c) { return c.viewport_; }
    static juce::Viewport& deviceViewport(MainComponent& c) { return c.deviceViewport_; }
    static bool tooltipWindowPresent(MainComponent& c) { return c.tooltipWindow_.getParentComponent() == &c; }
    // I1
    static tb3::patternlab::Controller& patternLab(MainComponent& c) { return c.patternLab_; }
    static PatternLabComponent& patternLabView(MainComponent& c) { return c.patternLabView_; }
    static void showPatternLab(MainComponent& c) { c.showView(MainComponent::View::PatternLab); }
    static JuceMidiTransport& transport(MainComponent& c) { return c.transport_; }
    static juce::TextButton& patternLabButton(MainComponent& c) { return c.patternLabButton_; }
    static juce::TextButton& sendButton(MainComponent& c) { return c.sendButton_; }
    static juce::TextButton& saveButton(MainComponent& c) { return c.saveButton_; }
    static juce::TextButton& receiveButton(MainComponent& c) { return c.receiveButton_; }
    static juce::TextButton& stopButton(MainComponent& c) { return c.stopButton_; }
    static juce::ComboBox& playbackSource(MainComponent& c) { return c.playbackSource_; }
    static juce::Label& playbackStatus(MainComponent& c) { return c.playbackStatus_; }
    static juce::TextButton& panicButton(MainComponent& c) { return c.panicButton_; }
    static void clickStop(MainComponent& c) { c.stopButton_.onClick(); }
    static void clickPanic(MainComponent& c) { c.panicButton_.onClick(); }
    static void refreshTransfer(MainComponent& c, bool connected) { c.refreshReceiveStatus(connected); }
    // A1-D1
    static juce::TextButton& liveEditButton(MainComponent& c) { return c.liveEditButton_; }
    static bool liveEdit(MainComponent& c) { return c.liveEdit_; }
    static void clickLiveEdit(MainComponent& c) { c.liveEditButton_.onClick(); }
    static juce::ToggleButton& testHost(MainComponent& c) { return c.testHost_; }
    static juce::TextButton& resendButton(MainComponent& c) { return c.resendButton_; }
    static const std::string& selected(MainComponent& c) { return c.selectedParameter_; }
    // G2
    static juce::Label& logo(MainComponent& c) { return c.logo_; }
    static juce::Label& readStatus(MainComponent& c) { return c.readStatus_; }
    static juce::Label& exportStatus(MainComponent& c) { return c.exportStatus_; }
    // A user-started read is running and the connection drops / the status is refreshed.
    static void readAllLosesConnection(MainComponent& c) { c.readAllActive_ = true; c.refreshReadAllStatus(false); }
    static void refreshReadStatus(MainComponent& c, bool connected) { c.refreshReadAllStatus(connected); }
    static juce::TextButton& readButton(MainComponent& c) { return c.readButton_; }
    static void clickLoad(MainComponent& c) { acceptLoadOverUnsaved(c); c.loadButton_.onClick(); }
    // UX-001 review: Load with the test's own answer to the unsaved-changes question.
    static void clickLoadAsking(MainComponent& c, std::function<bool(const juce::String&)> answer) {
        c.confirmLoadReplaces_ = std::move(answer);
        c.loadButton_.onClick();
    }
    static bool receivedUnsaved(MainComponent& c) { return c.receivedUnsaved_; }
    static void clickSave(MainComponent& c) { c.saveButton_.onClick(); }
    static void clickReadAll(MainComponent& c) { c.readButton_.onClick(); }
    // UX-001/UX-002
    static void clickSaveAs(MainComponent& c) { c.saveAsButton_.onClick(); }
    static bool receiveActive(MainComponent& c) { return c.receiveFlow_.active(); }
    static const std::filesystem::path& referencePath(MainComponent& c) { return c.referencePatchPath_; }
    static void setConfirms(MainComponent& c, std::function<bool(const juce::String&)> replace,
                            std::function<bool(const juce::String&)> duplicate, std::function<bool(const juce::String&)> receive,
                            std::function<bool(const juce::String&)> transfer) {
        c.confirmReplace_ = std::move(replace);
        c.confirmDuplicateName_ = std::move(duplicate);
        c.confirmReceiveReplaces_ = std::move(receive);
        c.confirmLoadTransfer_ = std::move(transfer);
        c.showReceiveResult_ = [](bool, const juce::String&) {}; // the native dialog needs a message loop
    }
    static juce::StringArray libraryItems(MainComponent& c) {
        juce::StringArray items;
        for (int i = 0; i < c.patchList_.getNumItems(); ++i) items.add(c.patchList_.getItemText(i));
        return items;
    }
    static bool selectLibraryPath(MainComponent& c, const std::filesystem::path& path) {
        for (std::size_t i = 0; i < c.searchEntries_.size(); ++i)
            if (std::filesystem::equivalent(c.searchEntries_[i].sourcePath, path)) {
                c.patchList_.setSelectedItemIndex(static_cast<int>(i), juce::dontSendNotification);
                c.patchList_.onChange();
                return c.selectedEntry_.has_value();
            }
        return false;
    }
    static bool selectLibraryPatch(MainComponent& c, const juce::String& name) {
        for (int i = 0; i < c.patchList_.getNumItems(); ++i)
            if (c.patchList_.getItemText(i) == name) {
                // No message loop here: select, then run the list's own change handler.
                c.patchList_.setSelectedItemIndex(i, juce::dontSendNotification);
                c.patchList_.onChange();
                return c.currentPatch_ && c.currentPatch_->metadata.name == name.toStdString();
            }
        return false;
    }
};

struct PatternLabProbe {
    static juce::Component& release(PatternLabComponent& c) { return c.releaseToggle_; }
    static juce::Component& reload(PatternLabComponent& c) { return c.reloadButton_; }
    static juce::TextButton& play(PatternLabComponent& c) { return c.playButton_; }
    static juce::TextButton& stop(PatternLabComponent& c) { return c.stopButton_; }
    static juce::ComboBox& patternSlot(PatternLabComponent& c) { return c.patternSlot_; }
    static juce::TextButton& patternSave(PatternLabComponent& c) { return c.savePatternButton_; }
    static juce::TextButton& patternSaveAs(PatternLabComponent& c) { return c.savePatternAsButton_; }
    static juce::TextButton& patternLoad(PatternLabComponent& c) { return c.loadPatternButton_; }
    static void completePatternSaveAs(PatternLabComponent& c, const juce::String& slot, const juce::File& file) {
        c.completePatternSaveAs(slot, file);
    }
    static void setAlertHandler(PatternLabComponent& c, PatternLabComponent::AlertFunction handler) {
        c.showAlert_ = std::move(handler);
    }
    static juce::Component& directTransfer(PatternLabComponent& c) { return c.directTransferButton_; }
    static juce::Component& probeRead(PatternLabComponent& c) { return c.probeReadButton_; }
    static juce::Component& probeWrite(PatternLabComponent& c) { return c.probeWriteButton_; }
    static void refresh(PatternLabComponent& c) { c.refreshControls(); }
};

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

std::filesystem::path isolatedDataDir() {
    const auto dir = std::filesystem::temp_directory_path() / ("tb3-main-component-tests-" + std::to_string(std::rand()));
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / "Library");
#ifdef _WIN32
    _putenv_s("TB3EDITOR_DATA_DIR", dir.string().c_str());
#else
    setenv("TB3EDITOR_DATA_DIR", dir.string().c_str(), 1);
#endif
    return dir;
}

template <typename T>
void collect(juce::Component& root, std::vector<T*>& out) {
    for (auto* child : root.getChildren()) {
        if (auto* typed = dynamic_cast<T*>(child)) out.push_back(typed);
        collect(*child, out);
    }
}

// Visible siblings with a non-empty area must neither overlap nor leave their parent.
void requireNoOverlap(juce::Component& parent, const std::string& where) {
    std::vector<juce::Component*> shown;
    for (auto* child : parent.getChildren())
        if (child->isVisible() && !child->getBounds().isEmpty()
            && dynamic_cast<juce::TooltipWindow*>(child) == nullptr)
            shown.push_back(child);
    for (std::size_t i = 0; i < shown.size(); ++i) {
        const auto bounds = shown[i]->getBounds();
        require(parent.getLocalBounds().contains(bounds),
                where + ": component outside its parent: " + shown[i]->getName().toStdString() + " "
                    + bounds.toString().toStdString());
        for (std::size_t j = i + 1; j < shown.size(); ++j)
            require(!bounds.intersects(shown[j]->getBounds()),
                    where + ": overlap " + bounds.toString().toStdString() + " / "
                        + shown[j]->getBounds().toString().toStdString());
    }
}

// G2 6.2: bounds that do not overlap say nothing about the text inside them. A label or
// button whose text needs more room than it has is drawn squeezed or cut ("S...",
// "MID I it..."). Every visible label, button and parameter name must fit its component.
void collectTextProblems(juce::Component& root, const std::string& where, std::vector<std::string>& problems) {
    constexpr float squeeze = 0.85f; // horizontal squeezing below this is no longer readable text
    for (auto* child : root.getChildren()) {
        if (!child->isVisible() || child->getBounds().isEmpty()) continue;
        if (dynamic_cast<juce::TooltipWindow*>(child) || dynamic_cast<juce::ComboBox*>(child)
            || dynamic_cast<juce::Slider*>(child) || dynamic_cast<juce::TextEditor*>(child))
            continue; // widgets that scroll or elide by design
        const auto report = [&](const juce::String& text, float natural, float room) {
            if (natural * squeeze > room)
                problems.push_back(where + ": text does not fit: \"" + text.substring(0, 60).toStdString() + "\" needs "
                                   + std::to_string(static_cast<int>(natural)) + " px, has "
                                   + std::to_string(static_cast<int>(room)) + " px");
        };
        if (auto* label = dynamic_cast<juce::Label*>(child)) {
            const auto font = label->getFont();
            const auto area = label->getBorderSize().subtractedFrom(label->getLocalBounds());
            const int lines = std::max(1, static_cast<int>(static_cast<float>(area.getHeight()) / font.getHeight()));
            // Word wrapping wastes room at each line end: count 85 % for every further line.
            report(label->getText(), juce::GlyphArrangement::getStringWidth(font, label->getText()),
                   static_cast<float>(area.getWidth()) * (1.0f + 0.85f * static_cast<float>(lines - 1)));
        } else if (auto* button = dynamic_cast<juce::TextButton*>(child)) {
            const auto font = button->getLookAndFeel().getTextButtonFont(*button, button->getHeight());
            const float indent = std::min(font.getHeight(),
                                          2.0f + static_cast<float>(std::min(button->getWidth(), button->getHeight())) * 0.25f);
            report(button->getButtonText(), juce::GlyphArrangement::getStringWidth(font, button->getButtonText()),
                   static_cast<float>(button->getWidth()) - 2.0f * indent);
        } else if (auto* toggle = dynamic_cast<juce::ToggleButton*>(child)) {
            const float fontSize = std::min(15.0f, static_cast<float>(toggle->getHeight()) * 0.75f);
            const juce::Font font {juce::FontOptions(fontSize)};
            report(toggle->getButtonText(), juce::GlyphArrangement::getStringWidth(font, toggle->getButtonText()),
                   static_cast<float>(toggle->getWidth()) - fontSize * 1.1f - 12.0f);
        } else if (auto* control = dynamic_cast<ParameterControl*>(child)) {
            if (!ParameterControl::nameFits(control->displayName(), control->getWidth()))
                problems.push_back(where + ": parameter name does not fit its control: " + control->displayName()
                                   + " (" + std::to_string(control->getWidth()) + " px)");
        }
        collectTextProblems(*child, where, problems);
    }
}

ParameterControl& controlFor(MainComponent& c, const std::string& id) {
    std::vector<ParameterControl*> controls;
    collect(c, controls);
    for (auto* control : controls)
        if (control->parameterId() == id) return *control;
    throw std::runtime_error("control not shown: " + id);
}

enum class Gesture { Click, Press, Drag, Wheel };

// Delivers one synthetic mouse gesture at (x, y). Drag positions are relative to a press at downY.
void gesture(juce::Component& target, Gesture kind, float x, float y, float downY = 0.0f, float wheelY = 0.0f,
             bool shift = false) {
    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    const juce::Point<float> position {x, y};
    const juce::Point<float> down {x, kind == Gesture::Drag ? downY : y};
    const juce::MouseEvent event(source, position, juce::ModifierKeys(shift ? juce::ModifierKeys::shiftModifier : 0),
                                 juce::MouseInputSource::defaultPressure,
                                 juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                                 juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY,
                                 &target, &target, now, down, now, 1, false);
    switch (kind) {
        case Gesture::Click: target.mouseDown(event); target.mouseUp(event); break;
        case Gesture::Press: target.mouseDown(event); break;
        case Gesture::Drag: target.mouseDrag(event); break;
        case Gesture::Wheel: {
            juce::MouseWheelDetails wheel {};
            wheel.deltaY = wheelY;
            target.mouseWheelMove(event, wheel);
            break;
        }
    }
}

void click(juce::Component& target, float x, float y) { gesture(target, Gesture::Click, x, y); }

// AC12: "violet" = hue 250..300 degrees with visible saturation and brightness.
int violetPixels(juce::Component& component) {
    const auto image = component.createComponentSnapshot(component.getLocalBounds(), true, 1.0f);
    const juce::Image::BitmapData data(image, juce::Image::BitmapData::readOnly);
    int count = 0;
    for (int y = 0; y < data.height; ++y)
        for (int x = 0; x < data.width; ++x) {
            const auto colour = data.getPixelColour(x, y);
            float hue {}, saturation {}, brightness {};
            colour.getHSB(hue, saturation, brightness);
            if (hue >= 0.69f && hue <= 0.84f && saturation >= 0.3f && brightness >= 0.15f) ++count;
        }
    return count;
}

bool containsAny(const juce::String& text, std::initializer_list<const char*> needles) {
    for (const auto* needle : needles)
        if (text.containsIgnoreCase(needle)) return true;
    return false;
}

void ac01StartWithoutDevice(MainComponent& c) {
    MainComponentProbe::tick(c);
    require(MainComponentProbe::syncPill(c).getText() == "Nicht verbunden", "AC01: sync pill is not 'Nicht verbunden'");
    for (const auto& [id, value] : MainComponentProbe::state(c).snapshot())
        require(value.confidence == studio::core::Confidence::Unknown, "AC01: value not UNKNOWN at first start: " + id);
    require(!MainComponentProbe::sheet(c).isVisible(), "AC01: reconnect notice shown without any earlier connection");
    require(MainComponentProbe::transferStatus(c).getText().isEmpty(), "AC01: error/status text at first start");
    require(MainComponentProbe::engine(c).connectionState() == studio::core::ConnectionState::Disconnected,
            "AC01: app connected on its own");
    std::cout << "PASS AC01 start without device (UNKNOWN, Nicht verbunden, no message)\n";
}

void ac15EveryValueControlHasTrustLine(MainComponent& c) {
    // The content viewport holds one grid at a time: visit every view.
    std::vector<ParameterControl*> controls;
    std::vector<XYPad*> pads;
    std::set<std::string> seen;
    for (int view = 0; view < 3; ++view) {
        if (view == 0) MainComponentProbe::showPerformance(c);
        if (view == 1) MainComponentProbe::showSound(c);
        if (view == 2) MainComponentProbe::showEffects(c);
        std::vector<ParameterControl*> found;
        collect(c, found);
        for (auto* control : found)
            if (seen.insert(control->parameterId()).second) controls.push_back(control);
        if (pads.empty()) collect(c, pads);
    }
    MainComponentProbe::showPerformance(c);
    require(!controls.empty() && pads.size() == 1, "AC15: parameter controls not found");
    int paired = 0;
    for (auto* control : controls) {
        std::vector<TrustLine*> lines;
        collect(*control, lines);
        const std::size_t expectedLines = control->pairedParameterId().empty() ? 1u : 2u;
        require(lines.size() == expectedLines, "AC15: wrong TrustLine count: " + control->parameterId());
        if (!control->pairedParameterId().empty()) ++paired;
    }
    std::vector<TrustLine*> padLines;
    collect(*pads.front(), padLines);
    require(padLines.size() == 2, "AC15: XY pad needs one TrustLine per axis");
    const auto& engine = MainComponentProbe::engine(c);
    std::size_t expected = 0;
    for (const auto& item : engine.presentation().all())
        if (item.parameter != "env-mod-x" && item.parameter != "env-mod-y") ++expected;
    expected -= 4; // four Sound switch/level pairs share one control with two TrustLines
    require(paired == 4, "AC15: expected four combined Sound controls");
    require(controls.size() == expected, "AC15: rendered controls (" + std::to_string(controls.size())
                                            + ") differ from presented parameters (" + std::to_string(expected) + ")");
    std::cout << "PASS AC15 every rendered value carries a TrustLine (" << controls.size()
              << " controls, four switch/level pairs + XY)\n";
}

void ac13LayoutsWithoutOverlap(MainComponent& c) {
    struct Size { int w; int h; const char* name; };
    for (const auto size : {Size {1280, 760, "Full"}, Size {900, 600, "Compact"}, Size {720, 480, "Mini"}}) {
        for (const bool monitor : {false, true}) {
            for (int view = 0; view < 3; ++view) {
                c.setSize(size.w, size.h);
                if (view == 0) MainComponentProbe::showPerformance(c);
                if (view == 1) MainComponentProbe::showLibrary(c);
                if (view == 2) MainComponentProbe::showDevice(c);
                MainComponentProbe::setMonitor(c, monitor);
                const std::string where = std::string(size.name) + (monitor ? "+monitor" : "") + " view " + std::to_string(view);
                requireNoOverlap(c, where);
                requireNoOverlap(MainComponentProbe::libraryPanel(c), where + " library");
                requireNoOverlap(MainComponentProbe::devicePanel(c), where + " device");
                requireNoOverlap(MainComponentProbe::inspectorPanel(c), where + " inspector");
                require(MainComponentProbe::patchName(c).getWidth() >= 80, where + ": patch name squeezed below 80 px");
                if (view == 2)
                    require(MainComponentProbe::capability(c).getHeight() >= 100, where + ": capability text below 100 px");
                int shownViews = 0;
                for (juce::Component* v : {static_cast<juce::Component*>(&MainComponentProbe::viewport(c)),
                                           static_cast<juce::Component*>(&MainComponentProbe::libraryPanel(c)),
                                           static_cast<juce::Component*>(&MainComponentProbe::deviceViewport(c))})
                    if (v->isVisible()) ++shownViews;
                require(shownViews == 1, where + ": not exactly one view visible");
            }
        }
        if (std::string(size.name) == "Mini") {
            require(MainComponentProbe::mini(c), "Mini layout not selected at 720 px");
            require(MainComponentProbe::inspectorPanel(c).getBounds().isEmpty(), "Mini shows the inspector");
            MainComponentProbe::tick(c);
            require(MainComponentProbe::syncPill(c).getText().length() == 1, "Mini sync pill is not a dot");
            require(MainComponentProbe::syncPill(c).getTooltip() == "Nicht verbunden", "Mini sync dot has no tooltip");
        }
    }
    require(MainComponentProbe::tooltipWindowPresent(c), "no TooltipWindow: tooltips are never shown");
    c.setSize(1280, 760);
    MainComponentProbe::setMonitor(c, false);
    MainComponentProbe::showPerformance(c);
    std::cout << "PASS AC13 Full/Compact/Mini without overlap; Mini one view, dot with tooltip\n";
}

void ac03Ac04InspectorTimeSourceAndReplacement(MainComponent& c) {
    auto& state = MainComponentProbe::state(c);
    MainComponentProbe::setExpert(c, false);
    state.setIntended("distortion-drive", 50, studio::core::ValueSource::Application, true,
                      studio::core::ValueProvenance::EditorDt1);
    MainComponentProbe::select(c, "distortion-drive");
    auto text = MainComponentProbe::inspector(c).getText();
    require(text.contains("Source: APPLICATION") && text.contains("Trust: WRITTEN"), "AC03: source/trust missing");
    require(text.contains("Changed: 20"), "AC03: inspector shows no change time");
    state.observe("distortion-drive", 40, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
    MainComponentProbe::select(c, "distortion-drive");
    text = MainComponentProbe::inspector(c).getText();
    require(text.contains(juce::String::fromUTF8("Gerät hat 50 durch 40 ersetzt")), "AC04: no 'Gerät hat A durch B ersetzt' history");
    std::cout << "PASS AC03/AC04 inspector shows time, source and the replacement history\n";
}

void ux009EffectAssignmentOnPerformance() {
    using Bytes = std::vector<std::uint8_t>;
    std::vector<Bytes> sent;
    MainComponent c;
    c.setSize(940, 680);
    MainComponentProbe::showPerformance(c);
    auto& grid = *MainComponentProbe::viewport(c).getViewedComponent();
    auto* label = dynamic_cast<juce::Label*>(grid.findChildWithID("effect-assignment-status"));
    auto* read = dynamic_cast<juce::TextButton*>(grid.findChildWithID("effect-assignment-read"));
    require(label && read && !label->getBounds().isEmpty() && !read->getBounds().isEmpty(),
            "UX-009 status or button is missing from Performance");
    requireNoOverlap(grid, "UX-009 Performance");
    auto* targets = dynamic_cast<juce::ComboBox*>(grid.findChildWithID("effect-assignment-targets"));
    auto* apply = dynamic_cast<juce::TextButton*>(grid.findChildWithID("effect-assignment-apply"));
    require(targets && apply && !targets->isEnabled() && !apply->isEnabled() && targets->getNumItems() > 0,
            "UX-009 offline target selection is missing or enabled");
    require(label->getText().contains("noch nicht gelesen") && !read->isEnabled(),
            "UX-009 offline control shows a known target or permits reading");

    auto& transport = MainComponentProbe::transport(c);
    require(transport.openWithSendFunctionForTesting([&](const Bytes& message) { sent.push_back(message); }),
            "UX-009 fake transport did not open");
    auto& engine = MainComponentProbe::engine(c);
    transport.injectForTesting(Bytes{0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00,
                                    0x00, 0x03, 0x01, 0x00, 0xf7});
    engine.startInitialRead();
    while (const auto pending = engine.pendingRequest())
        transport.injectForTesting(tb3::protocol::encodeDt1(0x10, pending->address, Bytes(pending->size, 0)));
    require(transport.flush(), "UX-009 initial reads did not drain");
    sent.clear();
    MainComponentProbe::tick(c);
    require(read->isEnabled() && !MainComponentProbe::liveEdit(c), "UX-009 reading requires Live-Edit");
    read->onClick();
    require(!read->isEnabled() && label->getText().contains("Lese EFFECT-Ziel"), "UX-009 missing pending status");
    require(transport.flush() && sent == std::vector<Bytes>{{0xf0, 0x41, 0x10, 0x00, 0x00, 0x7b, 0x11, 0x10,
                                                              0x00, 0x14, 0x06, 0x00, 0x00, 0x00, 0x02, 0x54, 0xf7}},
            "UX-009 button did not send exactly one read");
    constexpr tb3::protocol::Address address {{0x10, 0x00, 0x14, 0x06}};
    transport.injectForTesting(tb3::protocol::encodeDt1(0x10, address, Bytes{4, 5}));
    MainComponentProbe::tick(c);
    require(label->getText().contains("Distortion Drive") && label->getText().contains("0x45")
                && label->getText().contains("Dope Robot"), "UX-009 source name or ID missing");
    transport.injectForTesting(Bytes{0xc1, 2});
    MainComponentProbe::tick(c);
    require(!label->getText().contains("0x45"), "UX-009 kept the previous sound target after Program Change");
    read->onClick();
    transport.injectForTesting(tb3::protocol::encodeDt1(0x10, address, Bytes{15, 15}));
    MainComponentProbe::tick(c);
    require(label->getText().contains("unbekannt (ID 0xFF)"), "UX-009 unknown ID is not identified as unknown");
    engine.disconnect();
    MainComponentProbe::tick(c);
    require(!read->isEnabled() && !label->getText().contains("0xFF"), "UX-009 kept a disconnected device target");
    std::cout << "PASS UX-009 read-only EFFECT assignment in Performance\n";
}

void bug001TremoloLevelExplainsReadbackMismatch(MainComponent& c) {
    using namespace studio::core;
    auto& state = MainComponentProbe::state(c);
    constexpr auto levelId = "efx1-parameter-9";
    state.observe("efx1-type", 4, ValueProvenance::DeviceDt1, ObservationScope::Stored);
    state.markWriteSent(levelId, 80, ValueSource::Application, ValueProvenance::EditorDt1);
    state.observe(levelId, 0, ValueProvenance::DeviceDt1, ObservationScope::Stored);
    auto& level = controlFor(c, levelId);
    level.refresh();
    const auto feedback = level.getTooltip();
    require(feedback.contains("Tremolo Level") && feedback.contains("gewünscht 80")
                && feedback.contains("Gerät meldet 0") && feedback.contains("nicht bestätigt")
                && level.displayedValue() == "0",
            "BUG-001: Level does not explain the read-back mismatch");
    state.observe(levelId, 80, ValueProvenance::DeviceDt1, ObservationScope::Stored);
    level.refresh();
    require(level.displayedValue() == "80" && !level.getTooltip().contains("nicht bestätigt"),
            "BUG-001: matching read-back did not clear the conflict message");
    std::cout << "PASS BUG-001: Tremolo Level explains a read-back mismatch at the control\n";
}

void ac11StandardModeHidesProtocolTerms(MainComponent& c) {
    auto& log = MainComponentProbe::log(c);
    log.add({studio::core::Clock::now(), studio::diagnostics::Direction::Output, {0xf0, 0x41, 0xf7},
             "RQ1 Distortion attempt=0", 7});
    log.add({studio::core::Clock::now(), studio::diagnostics::Direction::Input, {0xf0, 0x41, 0xf7},
             "DT1 response address=00 20 10 00 length=7", 7});
    log.add({studio::core::Clock::now(), studio::diagnostics::Direction::Output, {0xb1, 0x4a, 0x10},
             "CC channel=2 cc=74 value=16", std::nullopt});
    MainComponentProbe::setMonitor(c, true);
    MainComponentProbe::showDevice(c);
    MainComponentProbe::select(c, "cutoff");
    MainComponentProbe::setExpert(c, false);
    MainComponentProbe::tick(c);
    const std::initializer_list<const char*> terms {"RQ1", "DT1", "CC:", "cc=", "address", "SysEx", "rq1", "dt1"};
    for (auto* editor : {&MainComponentProbe::monitor(c), &MainComponentProbe::inspector(c), &MainComponentProbe::capability(c)})
        require(!containsAny(editor->getText(), terms),
                "AC11: protocol term visible in standard mode: " + editor->getText().substring(0, 300).toStdString());
    require(MainComponentProbe::monitor(c).getText().contains("read request"), "AC11: monitor lost the event itself");
    MainComponentProbe::setExpert(c, true);
    MainComponentProbe::tick(c);
    MainComponentProbe::select(c, "cutoff");
    require(MainComponentProbe::monitor(c).getText().contains("RQ1"), "AC11: expert monitor hides RQ1");
    require(MainComponentProbe::inspector(c).getText().contains("CC: 74"), "AC11: expert inspector hides the CC");
    require(MainComponentProbe::capability(c).getText().contains("origin: HISTORICAL_RECORD"),
            "AC14/F13: expert capability view lacks the origin");
    MainComponentProbe::setExpert(c, false);
    MainComponentProbe::setMonitor(c, false);
    std::cout << "PASS AC11 standard mode hides protocol terms; expert mode shows them\n";
}

void f10ReconnectSheetIsLaidOutWhenShown(MainComponent& c) {
    MainComponentProbe::showPerformance(c);
    MainComponentProbe::setEverConnected(c);
    MainComponentProbe::tick(c);
    auto& sheet = MainComponentProbe::sheet(c);
    require(sheet.isVisible() && !sheet.getBounds().isEmpty(), "F10/F12: reconnect notice visible without layout");
    require(sheet.getText().contains("Connection lost"), "F10: lost-connection text missing");
    requireNoOverlap(c, "with reconnect notice");
    std::cout << "PASS F10 reconnect notice is laid out as soon as it is shown\n";
}

void ac04ReplacementBlinksAmberFor600ms(MainComponent& c) {
    auto& state = MainComponentProbe::state(c);
    MainComponentProbe::showEffects(c);
    auto& line = controlFor(c, "distortion-drive").trustLine();
    // Far from any earlier (real-time) blink of this control.
    const double t0 = juce::Time::getMillisecondCounterHiRes() + 100000.0;
    const auto at = studio::core::Clock::now() + std::chrono::seconds(5);
    state.setIntended("distortion-drive", 60, studio::core::ValueSource::Application, true,
                      studio::core::ValueProvenance::EditorDt1, at);
    MainComponentProbe::tickAt(c, t0);
    require(!line.blinking(t0), "AC04: blink without a replacement");
    state.observe("distortion-drive", 61, studio::core::ValueProvenance::DeviceDt1,
                  studio::core::ObservationScope::Stored, at + std::chrono::milliseconds(250));
    MainComponentProbe::tickAt(c, t0 + 10.0);
    const auto amber = juce::Colour(0xffffb454);
    require(line.blinking(t0 + 10.0) && line.displayedColour(t0 + 10.0) == amber, "AC04: replacement does not blink amber");
    require(line.displayedColour(t0 + 10.0 + TrustLine::blinkPhaseMs).getAlpha() < 100, "AC04: amber does not blink (no off phase)");
    require(line.blinking(t0 + 10.0 + 599.0), "AC04: blink shorter than 600 ms");
    require(!line.blinking(t0 + 10.0 + 601.0), "AC04: blink longer than 600 ms");
    require(line.displayedColour(t0 + 10.0 + 700.0) == amber, "AC04: conflict colour does not stay after the blink");
    MainComponentProbe::tickAt(c, t0 + 800.0);
    require(!line.blinking(t0 + 800.0), "AC04: the same replacement blinked twice");
    state.observe("distortion-drive", 62, studio::core::ValueProvenance::DeviceDt1,
                  studio::core::ObservationScope::Stored, at + std::chrono::seconds(1));
    MainComponentProbe::tickAt(c, t0 + 900.0);
    require(line.blinking(t0 + 900.0), "AC04: a second replacement did not blink");
    // Negative: an observation without a competing intent is no replacement.
    auto& tone = controlFor(c, "distortion-tone").trustLine();
    state.observe("distortion-tone", 3, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored, at);
    MainComponentProbe::tickAt(c, t0 + 1000.0);
    require(!tone.blinking(t0 + 1000.0), "AC04: plain observation blinked");
    std::cout << "PASS AC04 device-wins replacement blinks amber for 600 ms, once per replacement\n";
}

void f12ControlTypesFollowThePresentation(MainComponent& c) {
    c.setSize(1280, 760);
    const auto& engine = MainComponentProbe::engine(c);
    std::map<std::string, tb3::protocol::ControlType> expected;
    for (const auto& item : engine.presentation().all()) expected[item.parameter] = item.control;
    int toggles = 0, segments = 0;
    std::set<std::string> seen; // the (hidden) Extended grid is in the tree in every view
    for (int view = 0; view < 3; ++view) {
        if (view == 0) MainComponentProbe::showPerformance(c);
        if (view == 1) MainComponentProbe::showSound(c);
        if (view == 2) MainComponentProbe::showEffects(c);
        std::vector<ParameterControl*> controls;
        collect(c, controls);
        for (auto* control : controls) {
            if (!seen.insert(control->parameterId()).second) continue;
            require(control->controlType() == expected.at(control->parameterId()),
                    "F12: control type differs from the presentation: " + control->parameterId());
            if (control->controlType() == tb3::protocol::ControlType::Toggle) ++toggles;
            if (control->controlType() == tb3::protocol::ControlType::Segments) ++segments;
        }
    }
    // Two Pattern switches, Distortion and two Extended switches remain standalone; four Sound
    // switches are inside the combined level controls. All three type selectors stay segmented.
    require(toggles == 5 && segments == 3, "F12: expected 5 switches and 3 type selectors, got "
                                               + std::to_string(toggles) + "/" + std::to_string(segments));
    auto& state = MainComponentProbe::state(c);
    MainComponentProbe::showEffects(c);
    // A1-D1: operating a control is Live-Edit; the default View mode is checked separately.
    if (!MainComponentProbe::liveEdit(c)) MainComponentProbe::clickLiveEdit(c);
    auto& toggle = controlFor(c, "distortion-switch");
    click(toggle, 20.0f, 50.0f);
    require(state.get("distortion-switch").workingValue == std::optional(1), "F12: switch click did not switch on");
    click(toggle, 20.0f, 50.0f);
    require(state.get("distortion-switch").workingValue == std::optional(0), "F12: second switch click did not switch off");
    auto& selector = controlFor(c, "efx1-type");
    const auto width = static_cast<float>(selector.getWidth());
    const auto before = state.get("efx1-type").workingValue;
    click(selector, width * 0.5f, 50.0f);
    require(state.get("efx1-type").workingValue == before, "F12: middle of a type selector changed the value");
    click(selector, width - 5.0f, 50.0f);
    const auto first = state.get("efx1-type").workingValue;
    require(first.has_value(), "F12: selector step right set no value");
    click(selector, width - 5.0f, 50.0f);
    require(state.get("efx1-type").workingValue == std::optional(*first + 1), "F12: selector did not step up");
    click(selector, 5.0f, 50.0f);
    require(state.get("efx1-type").workingValue == first, "F12: selector did not step down");
    MainComponentProbe::clickLiveEdit(c);
    require(!MainComponentProbe::liveEdit(c), "F12: Live-Edit did not switch back to View");
    MainComponentProbe::showPerformance(c);
    std::cout << "PASS F12 standalone switches and type selectors (5 + 3), Sound switches combined\n";
}

// Working value, intent and history length of every parameter: a change of any of them is a write.
std::map<std::string, std::string> valueFingerprint(MainComponent& c) {
    std::map<std::string, std::string> out;
    for (const auto& [id, value] : MainComponentProbe::state(c).snapshot())
        out[id] = (value.workingValue ? std::to_string(*value.workingValue) : "-") + "/"
                + (value.intendedValue ? std::to_string(*value.intendedValue) : "-") + "/"
                + std::to_string(value.history.size()) + (value.pending ? "/p" : "");
    return out;
}

std::string firstDifference(const std::map<std::string, std::string>& a, const std::map<std::string, std::string>& b) {
    for (const auto& [id, value] : a)
        if (!b.count(id) || b.at(id) != value) return id + " " + value + " -> " + (b.count(id) ? b.at(id) : "?");
    return a.size() == b.size() ? std::string {} : "parameter set changed";
}

// A1-D1 (Andy, 17 Nov 2026): selecting/inspecting writes nothing, the wheel never changes a
// value, deliberate Live-Edit still writes at once, and the switch is off at every start.
void a1d1ViewAndLiveEditAreSeparate(MainComponent& c) {
    require(!MainComponentProbe::liveEdit(c), "A1-D1: Live-Edit is on although nobody switched it on");
    require(!MainComponentProbe::liveEditButton(c).getToggleState(), "A1-D1: Live-Edit button shows on");
    require(!MainComponentProbe::testHost(c).isEnabled(), "A1-D1: the writing test host is usable in View mode");
    c.setSize(1280, 760);
    MainComponentProbe::tick(c);
    const auto before = valueFingerprint(c);

    // 1. View mode: every gesture on every kind of control only selects.
    int checked = 0;
    for (int view = 0; view < 3; ++view) {
        if (view == 0) MainComponentProbe::showPerformance(c);
        if (view == 1) MainComponentProbe::showSound(c);
        if (view == 2) MainComponentProbe::showEffects(c);
        std::vector<ParameterControl*> controls;
        collect(MainComponentProbe::viewport(c), controls);
        for (auto* control : controls) {
            if (!control->isShowing() && !control->isVisible()) continue;
            const auto w = static_cast<float>(control->getWidth());
            for (const float x : {5.0f, w * 0.5f, w - 5.0f}) {
                click(*control, x, 50.0f);
                const bool pairedHit = !control->pairedParameterId().empty() && std::abs(x - w * 0.5f) <= 14.0f;
                require(MainComponentProbe::selected(c) == (pairedHit ? control->pairedParameterId() : control->parameterId()),
                        "A1-D1: click in View mode selected the wrong parameter for " + control->parameterId());
            }
            const float gestureX = control->pairedParameterId().empty() ? w * 0.5f : w - 5.0f;
            gesture(*control, Gesture::Press, gestureX, 60.0f);
            gesture(*control, Gesture::Drag, gestureX, 10.0f, 60.0f);
            for (const float dy : {0.5f, -0.5f}) gesture(*control, Gesture::Wheel, gestureX, 50.0f, 0.0f, dy);
            require(MainComponentProbe::selected(c) == control->parameterId(),
                    "A1-D1: drag in View mode did not select " + control->parameterId());
            require(control->getMouseCursor() == juce::MouseCursor::NormalCursor,
                    "A1-D1: View mode shows an edit cursor on " + control->parameterId());
            ++checked;
        }
    }
    std::vector<XYPad*> pads;
    MainComponentProbe::showPerformance(c);
    collect(MainComponentProbe::viewport(c), pads);
    require(pads.size() == 1, "A1-D1: XY pad not found");
    click(*pads.front(), 40.0f, 40.0f);
    gesture(*pads.front(), Gesture::Drag, 80.0f, 30.0f, 40.0f);
    require(MainComponentProbe::selected(c) == "env-mod-x", "A1-D1: XY pad click did not select");
    MainComponentProbe::tick(c);
    const auto afterView = valueFingerprint(c);
    require(afterView == before, "A1-D1: View mode changed a value: " + firstDifference(before, afterView));
    require(MainComponentProbe::inspector(c).getText().contains("Betrachten"), "A1-D1: inspector does not say View mode");
    require(!MainComponentProbe::resendButton(c).isEnabled(), "A1-D1: 'send my value again' usable in View mode");

    // 2. The wheel scrolls the view instead of a value: smallest window, every view that is
    //    taller than the window (at least one must be).
    c.setSize(720, 480);
    auto& viewport = MainComponentProbe::viewport(c);
    int scrolled = 0;
    for (int view = 0; view < 3; ++view) {
        if (view == 0) MainComponentProbe::showPerformance(c);
        if (view == 1) MainComponentProbe::showSound(c);
        if (view == 2) MainComponentProbe::showEffects(c);
        if (!viewport.canScrollVertically()) continue;
        viewport.setViewPosition(0, 0);
        std::vector<ParameterControl*> shown;
        collect(viewport, shown);
        require(!shown.empty(), "A1-D1: no controls in a scrolling view");
        gesture(*shown.front(), Gesture::Wheel, 30.0f, 50.0f, 0.0f, -1.0f);
        require(viewport.getViewPositionY() > 0, "A1-D1: the wheel over a control did not scroll view "
                                                     + std::to_string(view));
        ++scrolled;
    }
    require(scrolled > 0, "A1-D1: no view scrolls at 720x480 (test premise)");
    require(valueFingerprint(c) == before, "A1-D1: the wheel changed a value");

    // 3. Live-Edit: deliberate edits are written at once; the wheel still changes nothing.
    c.setSize(1280, 760);
    MainComponentProbe::clickLiveEdit(c);
    require(MainComponentProbe::liveEdit(c) && MainComponentProbe::liveEditButton(c).getToggleState(),
            "A1-D1: Live-Edit did not switch on");
    require(MainComponentProbe::testHost(c).isEnabled(), "A1-D1: test host not usable in Live-Edit");
    auto& state = MainComponentProbe::state(c);
    MainComponentProbe::showEffects(c);
    auto& toggle = controlFor(c, "distortion-switch");
    const auto toggleBefore = state.get("distortion-switch").workingValue;
    for (const float dy : {1.0f, -1.0f}) gesture(toggle, Gesture::Wheel, 20.0f, 50.0f, 0.0f, dy);
    require(state.get("distortion-switch").workingValue == toggleBefore, "A1-D1: wheel changed a switch in Live-Edit");
    click(toggle, 20.0f, 50.0f);
    require(state.get("distortion-switch").workingValue != toggleBefore, "A1-D1: switch click in Live-Edit wrote nothing");
    MainComponentProbe::showPerformance(c);
    auto& knob = controlFor(c, "resonance");
    const auto knobBefore = state.get("resonance").workingValue;
    const auto kx = static_cast<float>(knob.getWidth()) * 0.5f;
    gesture(knob, Gesture::Press, kx, 60.0f);
    gesture(knob, Gesture::Drag, kx, 60.0f - (ParameterControl::dragThreshold - 1), 60.0f);
    require(state.get("resonance").workingValue == knobBefore, "A1-D1: a shaky knob click wrote a value");
    gesture(knob, Gesture::Drag, kx, 20.0f, 60.0f);
    require(state.get("resonance").workingValue != knobBefore, "A1-D1: knob drag in Live-Edit wrote nothing");

    // 4. Back to View: the test host is ended and disabled, edits stop again.
    MainComponentProbe::testHost(c).setToggleState(true, juce::dontSendNotification);
    MainComponentProbe::clickLiveEdit(c);
    require(!MainComponentProbe::liveEdit(c) && !MainComponentProbe::testHost(c).getToggleState()
                && !MainComponentProbe::testHost(c).isEnabled(),
            "A1-D1: switching to View left the test host running or usable");
    const auto knobLive = state.get("resonance").workingValue;
    gesture(knob, Gesture::Press, kx, 60.0f);
    gesture(knob, Gesture::Drag, kx, 10.0f, 60.0f);
    require(state.get("resonance").workingValue == knobLive, "A1-D1: knob wrote after switching back to View");
    std::cout << "PASS A1-D1 View mode writes nothing (" << checked
              << " controls + XY, click/drag/wheel), wheel scrolls, Live-Edit writes, off at start\n";
}

void u1KnobPrecisionHasNoThresholdOrFineModeJumps(MainComponent& c) {
    c.setSize(1280, 760);
    MainComponentProbe::showPerformance(c);
    if (!MainComponentProbe::liveEdit(c)) MainComponentProbe::clickLiveEdit(c);
    auto& state = MainComponentProbe::state(c);
    auto& knob = controlFor(c, "resonance");
    const auto x = static_cast<float>(knob.getWidth()) * 0.5f;
    const auto setValue = [&](int value) {
        state.setIntended("resonance", value, studio::core::ValueSource::Application, false);
        MainComponentProbe::tick(c);
    };
    const auto drag = [&](float y, bool shift = false) {
        gesture(knob, Gesture::Drag, x, y, 60.0f, 0.0f, shift);
    };
    const auto value = [&] { return state.get("resonance").workingValue; };

    setValue(127);
    gesture(knob, Gesture::Press, x, 60.0f);
    drag(63.0f);
    require(value() == std::optional(127), "knob moved before the click threshold");
    drag(64.0f);
    require(value() == std::optional(127), "crossing the click threshold jumped to another value");
    drag(66.0f);
    require(value() == std::optional(126), "127 -> 126 did not take one small, reliable step: "
            + (value() ? std::to_string(*value()) : std::string("unknown")));
    drag(63.0f);
    require(value() == std::optional(127), "126 -> 127 did not reverse with a small movement");

    gesture(knob, Gesture::Press, x, 60.0f);
    drag(64.0f);
    drag(66.0f);
    require(value() == std::optional(126), "fine-mode precondition was not reached");
    drag(66.0f, true);
    require(value() == std::optional(126), "enabling Shift at the same position changed the value");
    drag(68.0f, true);
    require(value() == std::optional(126), "Shift fine-adjust was not finer than standard dragging");
    drag(78.0f, true);
    require(value() == std::optional(125), "Shift fine-adjust did not accumulate exactly one step");
    drag(78.0f, false);
    require(value() == std::optional(125), "releasing Shift at the same position changed the value");

    setValue(126);
    gesture(knob, Gesture::Press, x, 60.0f);
    drag(56.0f);
    drag(50.0f);
    require(value() == std::optional(127), "upward drag did not clamp at the maximum");
    drag(30.0f);
    require(value() == std::optional(127), "drag beyond the maximum changed the value");
    drag(32.0f);
    require(value() == std::optional(126), "reverse after clamping consumed accumulated out-of-range travel");
    const auto beforeWheel = value();
    gesture(knob, Gesture::Wheel, x, 55.0f, 0.0f, 1.0f);
    require(value() == beforeWheel, "mouse wheel changed a knob value");

    MainComponentProbe::clickLiveEdit(c);
    std::cout << "PASS knob precision: 127-126-127, no threshold/Shift jumps, fine steps, clamp, wheel unchanged\n";
}

void u1SoundPairsKeepSwitchAndLevelIndependent(MainComponent& c) {
    c.setSize(1280, 760);
    MainComponentProbe::showSound(c);
    if (!MainComponentProbe::liveEdit(c)) MainComponentProbe::clickLiveEdit(c);
    auto& state = MainComponentProbe::state(c);
    auto& combined = controlFor(c, "patch-mixer-saw");
    require(combined.pairedParameterId() == "patch-sw-saw", "Saw switch/level pair was not combined");
    require(combined.trustLine().getWidth() > 0 && combined.pairedTrustLine().getWidth() > 0
                && combined.trustLine().getX() != combined.pairedTrustLine().getX(),
            "combined Sound control does not expose both TrustLines");
    state.setIntended("patch-sw-saw", 0, studio::core::ValueSource::Application, false);
    state.setIntended("patch-mixer-saw", 100, studio::core::ValueSource::Application, false);
    MainComponentProbe::tick(c);
    const auto x = static_cast<float>(combined.getWidth()) * 0.5f;
    click(combined, x, 55.0f);
    require(state.get("patch-sw-saw").workingValue == std::optional(1)
                && state.get("patch-mixer-saw").workingValue == std::optional(100)
                && MainComponentProbe::selected(c) == "patch-sw-saw",
            "inner On/Off changed the level or selected the wrong parameter");

    const float outerX = static_cast<float>(combined.getWidth()) - 5.0f;
    gesture(combined, Gesture::Press, outerX, 60.0f);
    gesture(combined, Gesture::Drag, outerX, 64.0f, 60.0f);
    require(state.get("patch-mixer-saw").workingValue == std::optional(100),
            "outer level jumped at the click threshold");
    gesture(combined, Gesture::Drag, outerX, 66.0f, 60.0f);
    require(state.get("patch-mixer-saw").workingValue == std::optional(99)
                && state.get("patch-sw-saw").workingValue == std::optional(1)
                && MainComponentProbe::selected(c) == "patch-mixer-saw",
            "outer level changed the switch or selected the wrong parameter");
    MainComponentProbe::clickLiveEdit(c);
    std::cout << "PASS Sound Saw pair: inner On/Off and outer Level stay independent with two TrustLines\n";
}

void u1EffectsStayGroupedAndHideOnlyUnusedSlots(MainComponent& c) {
    c.setSize(1280, 760);
    MainComponentProbe::showEffects(c);
    auto& state = MainComponentProbe::state(c);
    for (int slot = 1; slot <= 12; ++slot)
        state.observe("efx1-parameter-" + std::to_string(slot), 40 + slot,
                      studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
    state.observe("efx1-type", 1, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
    state.observe("efx2-type", 9, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
    const auto before = valueFingerprint(c);
    std::map<std::string, std::optional<int>> rawSlotValues;
    for (int slot = 1; slot <= 12; ++slot) {
        const auto id = "efx1-parameter-" + std::to_string(slot);
        rawSlotValues[id] = state.get(id).workingValue;
    }
    const auto rawSlotsUnchanged = [&] {
        for (const auto& [id, value] : rawSlotValues)
            if (state.get(id).workingValue != value) return false;
        return true;
    };
    MainComponentProbe::tick(c);
    require(controlFor(c, "efx1-type").displayedValue() == "Compressor"
                && controlFor(c, "efx2-type").displayedValue() == "Reverb",
            "EFX selectors do not show documented effect names");

    for (const auto size : {std::pair {1280, 760}, std::pair {900, 600}, std::pair {720, 480}}) {
        c.setSize(size.first, size.second);
        MainComponentProbe::showEffects(c);
        MainComponentProbe::tick(c);
        auto& distortion = controlFor(c, "distortion-switch");
        auto& efx1 = controlFor(c, "efx1-type");
        auto& efx2 = controlFor(c, "efx2-type");
        require(distortion.getX() == ParameterGrid::cellGap / 2
                && efx1.getX() == ParameterGrid::cellGap / 2
                && efx2.getX() == ParameterGrid::cellGap / 2
                && distortion.getY() < efx1.getY() && efx1.getY() < efx2.getY(),
                "Effects groups share a row at width " + std::to_string(size.first));
        requireNoOverlap(*MainComponentProbe::viewport(c).getViewedComponent(),
                         "grouped Effects " + std::to_string(size.first));
    }
    for (int slot = 9; slot <= 12; ++slot) {
        auto& unused = controlFor(c, "efx1-parameter-" + std::to_string(slot));
        require(!unused.isVisible() && unused.getBounds().isEmpty(),
                "unused Compressor slot remains visible or reserves a placeholder");
    }
    require(controlFor(c, "efx1-parameter-8").isVisible(), "used Compressor slot was hidden");
    require(valueFingerprint(c) == before, "hiding unused EFX slots changed raw values or history");

    state.observe("efx1-type", 11, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
    MainComponentProbe::tick(c);
    require(controlFor(c, "efx1-type").displayedValue() == "Unknown type", "unknown EFX type is not identified");
    for (int slot = 1; slot <= 12; ++slot) {
        auto& unknown = controlFor(c, "efx1-parameter-" + std::to_string(slot));
        require(unknown.isVisible() && !unknown.isEnabled(), "unknown EFX type was treated as unused slots");
    }
    require(rawSlotsUnchanged(), "unknown EFX type changed raw slot values");

    state.observe("efx1-type", 0, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
    MainComponentProbe::tick(c);
    for (int slot = 1; slot <= 12; ++slot)
        require(!controlFor(c, "efx1-parameter-" + std::to_string(slot)).isVisible(),
                "Bypass left a parameter slot visible");
    require(rawSlotsUnchanged(), "Bypass relayout changed raw slot values");
    state.observe("efx1-type", 1, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
    MainComponentProbe::tick(c);
    c.setSize(1280, 760);
    std::cout << "PASS Effects: separate groups at 1280/900/720, names, dynamic unused hiding, raw values retained\n";
}

void ac12ExtendedOffHasNoViolet(MainComponent& c) {
    c.setSize(1280, 760);
    MainComponentProbe::showSound(c);
    auto& sound = *MainComponentProbe::viewport(c).getViewedComponent();
    require(!MainComponentProbe::engine(c).extendedLayerEnabled(), "AC12: Extended Layer not OFF by default");
    require(MainComponentProbe::extendedPanel(c).getParentComponent() == &sound,
            "AC12: Extended safety panel is not in Sound");
    const int off = violetPixels(sound);
    require(off == 0, "AC12: violet pixels with the Extended Layer OFF: " + std::to_string(off));
    auto* toggle = dynamic_cast<juce::ToggleButton*>(
        MainComponentProbe::extendedPanel(c).findChildWithID("extended-layer-toggle"));
    require(toggle != nullptr, "AC12: Extended toggle not found");
    toggle->setToggleState(true, juce::dontSendNotification);
    toggle->onClick();
    const int on = violetPixels(sound);
    require(on > 500, "AC12: Extended Layer ON shows no violet frame/chip (" + std::to_string(on) + ")");
    toggle->setToggleState(false, juce::dontSendNotification);
    toggle->onClick();
    require(violetPixels(sound) == 0, "AC12: violet stays after switching the Extended Layer OFF again");
    MainComponentProbe::showPerformance(c);
    std::cout << "PASS AC12 Extended safety in Sound, OFF neutral, ON violet (" << on << " px)\n";
}

void r08PartialLoadLeavesNoDirtyDot(MainComponent& c) {
    auto& state = MainComponentProbe::state(c);
    state.setIntended("resonance", 77, studio::core::ValueSource::Application, false);
    MainComponentProbe::tick(c);
    require(MainComponentProbe::dirty(c).getText().isNotEmpty(), "R08: precondition, edit shows no dirty dot");
    tb3::library::Patch partial;
    partial.metadata.id = "partial";
    partial.metadata.name = "Partial";
    partial.deviceData.performanceSnapshot["cutoff"] = 10;
    MainComponentProbe::load(c, partial);
    MainComponentProbe::tick(c);
    require(MainComponentProbe::dirty(c).getText().isEmpty(), "AC05/R08: dirty dot after a partial load");
    require(state.get("resonance").workingValue == std::optional(77), "R08: value outside the patch was changed");
    MainComponentProbe::showPerformance(c);
    require(controlFor(c, "resonance").getTooltip().contains("nicht im geladenen Patch"),
            "R08: value outside the patch is not marked");
    MainComponentProbe::select(c, "resonance");
    require(MainComponentProbe::inspector(c).getText().contains("Reference: not in loaded patch"),
            "R08: inspector does not say the value is outside the patch");
    state.setIntended("resonance", 78, studio::core::ValueSource::Application, false);
    MainComponentProbe::tick(c);
    require(MainComponentProbe::dirty(c).getText().isNotEmpty(), "R08: local edit after the load shows no dirty dot");
    std::cout << "PASS AC05/R08 partial load: no dirty dot, outside values kept and marked\n";
}

void s3DefectivePatchFileIsReported(MainComponent& c, const std::filesystem::path& dir) {
    { std::ofstream broken(dir / "Library" / "broken.tb3patch", std::ios::binary); broken << "{\"schema\":"; }
    MainComponentProbe::refreshLibrary(c);
    auto& label = MainComponentProbe::libraryProblems(c);
    require(label.getText().contains("broken.tb3patch") && label.getText().contains("nicht lesbar"),
            "S3: defective patch file not reported: " + label.getText().toStdString());
    for (const auto size : {std::pair {1280, 760}, std::pair {900, 600}, std::pair {720, 480}}) {
        c.setSize(size.first, size.second);
        MainComponentProbe::showLibrary(c);
        require(!label.getBounds().isEmpty(), "S3: problem line not laid out");
        requireNoOverlap(MainComponentProbe::libraryPanel(c), "S3 library " + std::to_string(size.first));
    }
    std::filesystem::remove(dir / "Library" / "broken.tb3patch");
    MainComponentProbe::refreshLibrary(c);
    require(label.getText().isEmpty(), "S3: problem line stays after the file is gone");
    c.setSize(1280, 760);
    MainComponentProbe::showPerformance(c);
    std::cout << "PASS S3 a defective library file is named in the Library view\n";
}

// G2 6.2 (FAIL on 9a18101): width classes x every view, with and without monitor and
// Extended Layer. Breakpoints are logical pixels: on a 125 % display the 900 px
// breakpoint is 1125 screen pixels, which is why the logo tooltip names the layout.
void g2LayoutsShowReadableTextInEveryView(MainComponent& c) {
    struct Size { int w; int h; const char* name; bool mini; };
    std::vector<std::string> problems;
    auto* extendedToggle = dynamic_cast<juce::ToggleButton*>(
        MainComponentProbe::extendedPanel(c).findChildWithID("extended-layer-toggle"));
    require(extendedToggle != nullptr, "6.2: Extended toggle not found");
    // Status lines carry their longest regular texts while the layouts are checked.
    const auto keptTransfer = MainComponentProbe::transferStatus(c).getText();
    MainComponentProbe::transferStatus(c).setText(
        juce::String::fromUTF8("Arbeitsstand wiederhergestellt \xC2\xB7 73 Werte unbest\xC3\xA4tigt"), juce::dontSendNotification);
    MainComponentProbe::readStatus(c).setText(juce::String::fromUTF8(
        tb3::ui::readAllResultText({4, 4, 12, 0}).c_str()), juce::dontSendNotification);
    MainComponentProbe::exportStatus(c).setText(
        "Exportiert 16 Nov 2026 12:20:11: C:\\Users\\someone\\AppData\\Local\\Temp\\tb3-g2-20261116-write",
        juce::dontSendNotification);
    for (const auto size : {Size {1600, 900, "Full 1600", false}, Size {1280, 760, "Full 1280", false},
                            Size {1279, 700, "Compact 1279", false}, Size {1010, 652, "Compact 1010", false},
                            Size {900, 600, "Compact 900", false}, Size {899, 600, "Mini 899", true},
                            Size {786, 652, "Mini 786", true}, Size {720, 480, "Mini 720", true},
                            Size {706, 452, "Mini 706", true}}) {
        for (const bool extended : {false, true}) {
            extendedToggle->setToggleState(extended, juce::dontSendNotification);
            extendedToggle->onClick();
            for (const bool monitor : {false, true}) {
                for (int view = 0; view < 6; ++view) {
                    c.setSize(size.w, size.h);
                    if (view == 0) MainComponentProbe::showPerformance(c);
                    if (view == 1) MainComponentProbe::showSound(c);
                    if (view == 2) MainComponentProbe::showEffects(c);
                    if (view == 3) MainComponentProbe::showLibrary(c);
                    if (view == 4) MainComponentProbe::showDevice(c);
                    if (view == 5) MainComponentProbe::showPatternLab(c);
                    MainComponentProbe::setMonitor(c, monitor);
                    MainComponentProbe::tick(c);
                    const std::string where = std::string(size.name) + (extended ? "+ext" : "") + (monitor ? "+monitor" : "")
                        + " view " + std::to_string(view);
                    require(MainComponentProbe::mini(c) == size.mini, where + ": wrong layout class");
                    // O6: Save, Send and Receive are reachable in every layout, Mini included.
                    // A1-D1: the View / Live-Edit switch as well.
                    for (auto* button : {&MainComponentProbe::saveButton(c), &MainComponentProbe::sendButton(c),
                                         &MainComponentProbe::receiveButton(c), &MainComponentProbe::liveEditButton(c)})
                        require(button->isVisible() && button->getWidth() >= 50 && button->getHeight() >= 20,
                                where + ": transfer button not reachable: " + button->getButtonText().toStdString()
                                    + " " + button->getBounds().toString().toStdString());
                    for (auto* button : {&MainComponentProbe::stopButton(c), &MainComponentProbe::panicButton(c)})
                        require(button->isVisible() && button->getWidth() >= 40 && button->getHeight() >= 20,
                                where + ": global transport not reachable: " + button->getButtonText().toStdString()
                                    + " " + button->getBounds().toString().toStdString());
                    require(MainComponentProbe::playbackSource(c).getNumItems() == 3
                                && MainComponentProbe::playbackSource(c).getWidth() >= 150
                                && MainComponentProbe::playbackStatus(c).getText().contains("bereit/gestoppt"),
                            where + ": global source or unambiguous status missing");
                    requireNoOverlap(c, where);
                    requireNoOverlap(MainComponentProbe::libraryPanel(c), where + " library");
                    requireNoOverlap(MainComponentProbe::devicePanel(c), where + " device");
                    requireNoOverlap(MainComponentProbe::inspectorPanel(c), where + " inspector");
                    collectTextProblems(c, where, problems);
                    int shownViews = 0;
                    for (juce::Component* v : {static_cast<juce::Component*>(&MainComponentProbe::viewport(c)),
                                               static_cast<juce::Component*>(&MainComponentProbe::libraryPanel(c)),
                                               static_cast<juce::Component*>(&MainComponentProbe::deviceViewport(c)),
                                               static_cast<juce::Component*>(&MainComponentProbe::patternLabView(c))})
                        if (v->isVisible() && !v->getBounds().isEmpty()) ++shownViews;
                    require(shownViews == 1, where + ": not exactly one view visible");
                    if (size.mini) {
                        // Mini: exactly one view plus the sync dot with tooltip; no second column or panel.
                        require(MainComponentProbe::inspectorPanel(c).getBounds().isEmpty(), where + ": Mini shows the inspector");
                        require(MainComponentProbe::monitor(c).getBounds().isEmpty(), where + ": Mini shows the monitor");
                        require(MainComponentProbe::syncPill(c).getText().length() == 1, where + ": Mini sync pill is not a dot");
                        require(MainComponentProbe::syncPill(c).getTooltip().isNotEmpty(), where + ": Mini sync dot has no tooltip");
                        require(!MainComponentProbe::syncPill(c).getBounds().isEmpty(), where + ": Mini sync dot not laid out");
                    } else {
                        require(!MainComponentProbe::inspectorPanel(c).getBounds().isEmpty(), where + ": inspector missing");
                    }
                    const auto layoutTip = MainComponentProbe::logo(c).getTooltip();
                    require(layoutTip.contains(size.mini ? "Mini" : size.w >= 1280 ? "Full" : "Compact")
                                && layoutTip.contains(juce::String(size.w)),
                            where + ": logo tooltip does not name the layout and width: " + layoutTip.toStdString());
                }
            }
        }
    }
    extendedToggle->setToggleState(false, juce::dontSendNotification);
    extendedToggle->onClick();
    MainComponentProbe::transferStatus(c).setText(keptTransfer, juce::dontSendNotification);
    MainComponentProbe::readStatus(c).setText({}, juce::dontSendNotification);
    MainComponentProbe::exportStatus(c).setText({}, juce::dontSendNotification);
    c.setSize(1280, 760);
    MainComponentProbe::setMonitor(c, false);
    MainComponentProbe::showPerformance(c);
    if (!problems.empty()) {
        const std::set<std::string> unique(problems.begin(), problems.end());
        std::string all;
        for (const auto& problem : unique) all += "\n  " + problem;
        throw std::runtime_error("6.2: " + std::to_string(unique.size()) + " text problem(s):" + all);
    }
    std::cout << "PASS G2 6.2 Full/Compact/Mini x 6 views x monitor x Extended: no overlap, every text fits, "
                 "Mini = one view + sync dot\n";
}

// Extended parameters and their complete safety/enable panel live in Sound; Device keeps
// only connection and diagnostics functionality.
void g2ExtendedParametersLiveInTheSoundView(MainComponent& c) {
    c.setSize(1280, 760);
    auto* toggle = dynamic_cast<juce::ToggleButton*>(
        MainComponentProbe::extendedPanel(c).findChildWithID("extended-layer-toggle"));
    require(toggle != nullptr, "6.6: Extended toggle not found");
    const auto extendedShownIn = [&](juce::Component& root) {
        std::vector<ParameterControl*> controls;
        collect(root, controls);
        int shown = 0;
        for (auto* control : controls)
            if (control->parameterId().rfind("extended-", 0) == 0 && control->isShowing()) ++shown;
        return shown;
    };
    const auto shownAnywhere = [&] {
        std::vector<ParameterControl*> controls;
        collect(c, controls);
        int shown = 0;
        for (auto* control : controls)
            if (control->parameterId().rfind("extended-", 0) == 0 && control->isVisible()
                && control->getParentComponent()->isVisible())
                ++shown;
        return shown;
    };
    // OFF: no Extended control and no violet anywhere in Sound or Device.
    MainComponentProbe::showSound(c);
    require(shownAnywhere() == 0, "6.6: Extended controls visible with the layer OFF");
    require(violetPixels(MainComponentProbe::viewport(c)) == 0, "6.6: violet in Sound with the layer OFF");
    toggle->setToggleState(true, juce::dontSendNotification);
    toggle->onClick();
    // Device contains neither Extended controls nor the relocated safety panel.
    MainComponentProbe::showDevice(c);
    std::vector<ParameterControl*> inDevice;
    collect(MainComponentProbe::devicePanel(c), inDevice);
    require(inDevice.empty(), "Extended: Device still holds parameter controls: " + std::to_string(inDevice.size()));
    require(MainComponentProbe::extendedPanel(c).getParentComponent() != &MainComponentProbe::devicePanel(c)
                && !MainComponentProbe::capability(c).getBounds().isEmpty(),
            "Extended: Device still holds the safety panel or lost its capability text");
    // Sound: safety panel followed by all 21 Extended controls below the official ones.
    MainComponentProbe::showSound(c);
    MainComponentProbe::tick(c);
    std::vector<ParameterControl*> inSound;
    collect(MainComponentProbe::viewport(c), inSound);
    int extended = 0, official = 0, lowestOfficial = 0, highestExtended = 1 << 30;
    auto* content = MainComponentProbe::viewport(c).getViewedComponent();
    for (auto* control : inSound) {
        if (!control->isVisible() || !control->getParentComponent()->isVisible()) continue;
        const int y = content->getLocalArea(control, control->getLocalBounds()).getY();
        const int bottom = content->getLocalArea(control, control->getLocalBounds()).getBottom();
        require(content->getLocalBounds().contains(content->getLocalArea(control, control->getLocalBounds())),
                "6.6: control outside the Sound content: " + control->parameterId());
        if (control->parameterId().rfind("extended-", 0) == 0) { ++extended; highestExtended = std::min(highestExtended, y); }
        else { ++official; lowestOfficial = std::max(lowestOfficial, bottom); }
    }
    require(extended == 21, "Extended: Sound shows " + std::to_string(extended) + " Extended controls, expected 21");
    require(official == 6, "Extended: Sound shows " + std::to_string(official) + " official controls, expected six");
    const auto panelArea = content->getLocalArea(&MainComponentProbe::extendedPanel(c),
                                                 MainComponentProbe::extendedPanel(c).getLocalBounds());
    require(panelArea.getY() >= lowestOfficial && highestExtended >= panelArea.getBottom(),
            "Extended: safety panel is not between official and Extended controls");
    requireNoOverlap(*content, "Extended sound content");
    require(violetPixels(MainComponentProbe::viewport(c)) > 500, "6.6: Extended controls in Sound are not marked violet");
    require(controlFor(c, "extended-vcf-cutoff").getTooltip().contains("gespeicherter Wert"),
            "6.6: stored VCF cutoff is not told apart from the live controller");
    // Effects and Performance never show an Extended control.
    for (int view = 0; view < 2; ++view) {
        if (view == 0) MainComponentProbe::showEffects(c); else MainComponentProbe::showPerformance(c);
        require(extendedShownIn(MainComponentProbe::viewport(c)) == 0 && shownAnywhere() == 0,
                "6.6: Extended control shown outside Sound");
    }
    toggle->setToggleState(false, juce::dontSendNotification);
    toggle->onClick();
    MainComponentProbe::showSound(c);
    require(shownAnywhere() == 0 && violetPixels(MainComponentProbe::viewport(c)) == 0,
            "6.6: Extended controls or violet stay in Sound after switching the layer OFF");
    MainComponentProbe::showPerformance(c);
    std::cout << "PASS Extended safety + 21 parameters in Sound, six combined official controls, none in Device\n";
}

// A locked engine keeps the whole-patch Send locked (the product releases it since the UX-001
// acceptance; the lock remains as the engine's safety net).
void g2SendIsLocked(MainComponent& c) {
    require(MainComponentProbe::engine(c).patchSendReleased(), "Send: the product did not release the whole-patch send");
    MainComponentProbe::engine(c).setPatchSendReleased(false);
    MainComponentProbe::tick(c);
    auto& button = MainComponentProbe::sendButton(c);
    require(!button.isEnabled(), "Send: button enabled although the whole-patch send is not released");
    require(button.getTooltip().contains("nicht freigegeben") && button.getTooltip().contains("Gesperrt"),
            "Send: locked button does not say why: " + button.getTooltip().toStdString());
    // Even if the click handler runs, nothing leaves the editor.
    std::atomic<int> bytes {0};
    require(MainComponentProbe::transport(c).openWithSendFunctionForTesting(
                [&](const std::vector<std::uint8_t>& m) { bytes += static_cast<int>(m.size()); }),
            "Send: test transport did not open");
    MainComponentProbe::state(c).setIntended("patch-decay", 70, studio::core::ValueSource::Application, false);
    button.onClick();
    for (int i = 0; i < 10; ++i) MainComponentProbe::tick(c);
    (void)MainComponentProbe::transport(c).flush();
    require(bytes == 0, "Send: bytes left the editor: " + std::to_string(bytes.load()));
    require(MainComponentProbe::transferStatus(c).getText().contains("Send gesperrt"),
            "Send: no status message for the refused send: " + MainComponentProbe::transferStatus(c).getText().toStdString());
    require(!button.isEnabled(), "Send: button enabled after a tick with open ports");
    MainComponentProbe::transport(c).close();
    MainComponentProbe::transferStatus(c).setText({}, juce::dontSendNotification);
    MainComponentProbe::engine(c).setPatchSendReleased(true);
    MainComponentProbe::tick(c);
    require(MainComponentProbe::sendButton(c).isEnabled(), "Send: button stays disabled after the release");
    std::cout << "PASS Send released in the product; a locked engine disables Send with reason and sends 0 bytes\n";
}

// G2 6.2: every name the registry can show fits the narrowest control of the grid.
void g2EveryParameterNameFitsTheNarrowestControl(MainComponent& c) {
    const auto& registry = MainComponentProbe::engine(c).registry();
    const int narrowest = ParameterGrid::minimumControlWidth;
    std::string failed;
    for (const auto& parameter : registry.all())
        if (!ParameterControl::nameFits(parameter.technicalName, narrowest)) failed += " [" + parameter.technicalName + "]";
    for (const auto block : {tb3::protocol::BlockId::Efx1, tb3::protocol::BlockId::Efx2})
        for (int type = 0; type <= 127; ++type)
            for (int slot = 1; slot <= 12; ++slot)
                if (const auto* meaning = registry.effectMeaning(block, type, slot))
                    if (!ParameterControl::nameFits(meaning->name, narrowest)) failed += " [" + std::string(meaning->name) + "]";
    require(failed.empty(), "6.2: names that do not fit a " + std::to_string(narrowest) + " px control:" + failed);
    require(!ParameterControl::nameFits("Bit Crusher Sample Rate Extraordinarily Long", narrowest),
            "6.2: the name-fit check accepts anything");
    std::cout << "PASS G2 6.2 every parameter and effect-slot name fits the narrowest control (" << narrowest << " px)\n";
}

// G2 5.3 (observation on 9a18101): the red "Lesen abgebrochen" notice stayed after the
// automatic reconnect had read the device again.
void g2ReadAbortNoticeEndsWhenTheReconnectHasRead(MainComponent& c) {
    auto& state = MainComponentProbe::state(c);
    auto& label = MainComponentProbe::readStatus(c);
    const auto aborted = juce::String::fromUTF8(tb3::ui::readAllAbortedText().c_str());
    MainComponentProbe::readAllLosesConnection(c);
    require(label.getText() == aborted, "5.3: no abort notice when the connection drops during a read");
    // Still disconnected, or connected again without any block read yet: the notice stays.
    MainComponentProbe::refreshReadStatus(c, false);
    require(label.getText() == aborted, "5.3: abort notice vanished while disconnected");
    MainComponentProbe::refreshReadStatus(c, true);
    require(label.getText() == aborted, "5.3: abort notice vanished although nothing was read again");
    // A CC is no block read.
    state.observe("cutoff", 64, studio::core::ValueProvenance::DeviceCc, studio::core::ObservationScope::Live);
    MainComponentProbe::refreshReadStatus(c, true);
    require(label.getText() == aborted, "5.3: a CC observation ended the abort notice");
    // The reconnect read answers one block: the notice gives way to what was read.
    state.observe("patch-decay", 62, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
    MainComponentProbe::refreshReadStatus(c, true);
    require(label.getText().startsWith("Nach Reconnect: 1/4") && label.getText().contains(juce::String::fromUTF8("unvollst\xC3\xA4ndig")),
            "5.3: stale abort notice after a reconnect read: " + label.getText().toStdString());
    require(!label.getText().contains("abgebrochen"), "5.3: abort text still shown");
    label.setText({}, juce::dontSendNotification);
    std::cout << "PASS G2 5.3 read-abort notice stays until a later connection has read, then names what was read\n";
}

// O6 (17 Nov 2026): Save and Receive are reachable and work in the Mini layout. Until
// 6e34ea7 both buttons had width 0 below 900 px (G2 closing, restriction 5).
// S1 H2 (Andy, 17 Nov 2026): the H2 send file changes only EFX1 and carries no controller value,
// so a Send after "Load locally" cannot change a controller that cannot be read back or restored.
void h2FileChangesOnlyEfx1AndNoController(const std::filesystem::path& dir) {
    std::filesystem::copy_file(std::filesystem::path(TB3_TEST_FIXTURE_DIR) / "h2-efx1-compressor.tb3patch",
                               dir / "Library" / "h2-efx1-compressor.tb3patch",
                               std::filesystem::copy_options::overwrite_existing);
    std::filesystem::remove(dir / "Library" / "working-state.tb3recovery"); // fresh data folder, as in H
    {
        MainComponent c;
        auto& state = MainComponentProbe::state(c);
        const auto& registry = MainComponentProbe::engine(c).registry();
        // Device state after "Read all readable": every RQ1-readable value observed (EFX1 not
        // Compressor), every controller without read-back unknown.
        for (const auto& parameter : registry.all()) {
            if (parameter.protocol != studio::core::ProtocolClass::Official || !tb3::ui::readableViaRq1(registry, parameter))
                continue;
            const int value = parameter.id == "efx1-type" ? 0 : parameter.rawMin;
            state.observe(parameter.id, value, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
        }
        std::map<std::string, std::optional<int>> before;
        for (const auto& [id, value] : state.snapshot()) before[id] = value.workingValue;
        MainComponentProbe::refreshLibrary(c);
        require(MainComponentProbe::selectLibraryPatch(c, "H2 EFX1 Compressor"), "H2: file not in the library");
        MainComponentProbe::clickLoad(c);
        std::vector<std::string> changed;
        for (const auto& [id, value] : state.snapshot())
            if (before.at(id) != value.workingValue) changed.push_back(id);
        require(!changed.empty() && state.get("efx1-type").workingValue == std::optional(1), "H2: EFX1 not loaded");
        for (const auto& id : changed)
            require(id.rfind("efx1-", 0) == 0, "H2: the file changed a value outside EFX1: " + id);
        const auto snapshot = MainComponentProbe::engine(c).captureCurrentPatch("working", "H2");
        require(snapshot.deviceData.performanceSnapshot.empty(),
                "H2: Send would carry controller values (" + std::to_string(snapshot.deviceData.performanceSnapshot.size()) + ")");
        require(tb3::ui::unreadableSendValues(registry, snapshot).empty(), "H2: Send would carry values without read-back");
        std::cout << "PASS S1 H2 file: " << changed.size()
                  << " EFX1 value(s) change, nothing else; no controller and no unreadable value in the Send\n";
    }
    std::filesystem::remove(dir / "Library" / "h2-efx1-compressor.tb3patch");
}

void o6MiniLayoutSavesAndOffersReceive(const std::filesystem::path& dir) {
    MainComponent c;
    c.setSize(720, 480);
    MainComponentProbe::showPerformance(c);
    MainComponentProbe::tick(c);
    require(MainComponentProbe::mini(c), "O6: Mini layout not selected at 720 px");
    auto& save = MainComponentProbe::saveButton(c);
    auto& receive = MainComponentProbe::receiveButton(c);
    require(save.isVisible() && save.isEnabled() && save.getWidth() >= 50, "O6: Save not usable in Mini");
    require(receive.isVisible() && receive.getWidth() >= 50, "O6: Receive not laid out in Mini");
    // Save through the button in Mini: one library file, the same path as in Full.
    MainComponentProbe::patchName(c).setText("Mini Save", false);
    save.onClick();
    require(MainComponentProbe::transferStatus(c).getText().contains("Saved"),
            "O6: Save in Mini failed: " + MainComponentProbe::transferStatus(c).getText().toStdString());
    const auto savedFiles = std::count_if(std::filesystem::directory_iterator(dir / "Library"), {},
        [](const auto& entry) { return entry.path().extension() == ".tb3patch"; });
    require(savedFiles == 1 && !std::filesystem::exists(dir / "Library" / "minisave.tb3patch"),
            "O6/R1: Save in Mini did not create exactly one independent patch id");
    // Receive without a device: the button is laid out but disabled, a click starts nothing.
    MainComponentProbe::refreshTransfer(c, false);
    require(!receive.isEnabled(), "O6: Receive enabled in Mini without a connection");
    const auto before = MainComponentProbe::engine(c).connectionState();
    receive.onClick();
    require(MainComponentProbe::engine(c).connectionState() == before
                && before == studio::core::ConnectionState::Disconnected,
            "O6: Receive click without a device changed the connection state");
    std::filesystem::remove(dir / "Library" / "minisave.tb3patch");
    std::cout << "PASS O6 Mini layout: Save writes the library file, Receive is laid out (disabled without device)\n";
}

// G2 2.3 (no hand result): values read from the device (DT1, stored scope) show the
// solid turquoise trust line in Performance, Sound and Effects; values the TB-3 cannot
// return by RQ1 never turn turquoise without an observation of their own.
void g23ReadValuesShowTurquoiseTrustLine(const std::filesystem::path& dir) {
    std::filesystem::remove(dir / "Library" / "working-state.tb3recovery"); // start without recovered values
    MainComponent c;
    c.setSize(1280, 760);
    auto& state = MainComponentProbe::state(c);
    const auto& registry = MainComponentProbe::engine(c).registry();
    const auto turquoise = juce::Colour(0xff67d9e8);
    // The device read: every RQ1-readable official parameter answers with its current (or minimum) value.
    std::vector<std::string> readable;
    for (const auto& parameter : registry.all()) {
        if (parameter.protocol != studio::core::ProtocolClass::Official || !parameter.storedEndpoint) continue;
        if (!state.contains(parameter.id)) continue;
        const auto value = state.get(parameter.id).workingValue.value_or(parameter.rawMin);
        state.observe(parameter.id, value, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
        readable.push_back(parameter.id);
    }
    require(!readable.empty(), "2.3: no RQ1-readable parameter found");
    int turquoiseSeen = 0, unreadableSeen = 0;
    const double nowMs = juce::Time::getMillisecondCounterHiRes() + 100000.0;
    for (int view = 0; view < 3; ++view) {
        if (view == 0) MainComponentProbe::showPerformance(c);
        if (view == 1) MainComponentProbe::showSound(c);
        if (view == 2) MainComponentProbe::showEffects(c);
        MainComponentProbe::tickAt(c, nowMs);
        std::vector<ParameterControl*> controls;
        collect(c, controls);
        for (auto* control : controls) {
            bool shown = true; // the test component is not on the desktop: walk the visibility chain
            for (juce::Component* p = control; p != nullptr && p != &c; p = p->getParentComponent())
                shown = shown && p->isVisible() && !p->getBounds().isEmpty();
            if (!shown) continue;
            const auto& parameter = registry.byId(control->parameterId());
            if (parameter.protocol != studio::core::ProtocolClass::Official) continue;
            const auto colour = control->trustLine().displayedColour(nowMs);
            if (parameter.storedEndpoint) {
                require(colour == turquoise, "2.3: read value not turquoise in view " + std::to_string(view) + ": "
                                                 + parameter.id + " " + colour.toDisplayString(true).toStdString());
                ++turquoiseSeen;
            } else {
                require(colour != turquoise, "2.3: value without read-back shown as read: " + parameter.id);
                ++unreadableSeen;
            }
        }
    }
    require(turquoiseSeen > 0, "2.3: no read value was shown");
    std::cout << "PASS G2 2.3 read values show the turquoise trust line (" << turquoiseSeen
              << " controls), " << unreadableSeen << " controller value(s) without read-back stay non-turquoise\n";
}

// G2 3.4/3.5 through the real MainComponent: Load locally, Save -> edit -> Load, restart.
void g2SaveThenLoadLocallyThroughTheUi(const std::filesystem::path& dir) {
    {
        MainComponent c;
        auto& state = MainComponentProbe::state(c);
        // The file from the G2 run (EFX1 compressor, leftover bytes in slots 9..12) is in the library.
        std::filesystem::copy_file(std::filesystem::path(TB3_TEST_FIXTURE_DIR) / "g2test.tb3patch",
                                   dir / "Library" / "g2test.tb3patch", std::filesystem::copy_options::overwrite_existing);
        MainComponentProbe::refreshLibrary(c);
        require(MainComponentProbe::libraryProblems(c).getText().isEmpty(), "3.4: fixture not readable");
        require(MainComponentProbe::selectLibraryPatch(c, "G2 Test"), "3.4: fixture patch not listed");
        MainComponentProbe::clickLoad(c);
        MainComponentProbe::tick(c);
        require(!MainComponentProbe::transferStatus(c).getText().contains("rejected"),
                "3.4: Load locally rejected the patch the app saved: "
                    + MainComponentProbe::transferStatus(c).getTooltip().toStdString());
        require(state.get("patch-decay").workingValue == std::optional(62), "3.4: patch value not loaded");
        require(state.get("patch-decay").confidence == studio::core::Confidence::Assumed, "3.4: loaded value not ASSUMED");
        require(MainComponentProbe::dirty(c).getText().isEmpty(), "3.4: dirty dot after Load locally");
        require(MainComponentProbe::patchName(c).getText() == "G2 Test", "3.4: patch name not taken over");
        // Save the working state under a new name, change a value, load the saved patch again.
        MainComponentProbe::patchName(c).setText("G2 Roundtrip", false);
        MainComponentProbe::clickSave(c);
        require(MainComponentProbe::transferStatus(c).getText().contains("Saved"),
                "3.4: save failed: " + MainComponentProbe::transferStatus(c).getText().toStdString());
        state.setIntended("patch-decay", 99, studio::core::ValueSource::Application, false);
        MainComponentProbe::tick(c);
        require(MainComponentProbe::dirty(c).getText().isNotEmpty(), "3.4: edit after save shows no dirty dot");
        require(MainComponentProbe::selectLibraryPatch(c, "G2 Roundtrip"), "3.4: saved patch not listed");
        MainComponentProbe::clickLoad(c);
        MainComponentProbe::tick(c);
        require(!MainComponentProbe::transferStatus(c).getText().contains("rejected"), "3.4: Save->Load rejected");
        require(state.get("patch-decay").workingValue == std::optional(62), "3.4: Save->Load did not restore the saved value");
        require(MainComponentProbe::dirty(c).getText().isEmpty(), "3.4: dirty dot after Save->Load");
        require(MainComponentProbe::engine(c).connectionState() == studio::core::ConnectionState::Disconnected
                    && !MainComponentProbe::transport(c).isOpen(), "3.4: load touched the connection");
    } // app closed (3.5)
    {
        MainComponent restarted;
        auto& state = MainComponentProbe::state(restarted);
        require(MainComponentProbe::transferStatus(restarted).getText().contains("Arbeitsstand wiederhergestellt"),
                "3.5: no recovery notice after restart: " + MainComponentProbe::transferStatus(restarted).getText().toStdString());
        require(state.get("patch-decay").workingValue == std::optional(62)
                    && state.get("patch-decay").confidence == studio::core::Confidence::Assumed,
                "3.5: recovered value differs or is not ASSUMED");
        require(state.get("efx1-parameter-8").workingValue == std::optional(50), "3.5: recovered EFX slot differs");
        require(MainComponentProbe::patchName(restarted).getText() == "G2 Roundtrip", "3.5: patch name not recovered");
    }
    std::filesystem::remove(dir / "Library" / "g2test.tb3patch");
    std::filesystem::remove(dir / "Library" / "g2roundtrip.tb3patch");
    std::cout << "PASS G2 3.4/3.5 real MainComponent: the G2 file loads, Save->Load restores, restart recovers\n";
}

// ------------------------------------------------------------------ UX-001 / UX-002

using Bytes = std::vector<std::uint8_t>;

// Minimal TB-3 memory behind the fake transport: DT1 writes change it, RQ1 reads answer from it.
struct FakeTb3Memory {
    std::map<std::uint32_t, std::uint8_t> bytes;
    std::size_t consumed {0};
    std::vector<Bytes> dt1;
    void write(const tb3::protocol::Address& address, const Bytes& data) {
        for (std::size_t i = 0; i < data.size(); ++i) bytes[address.linear() + static_cast<std::uint32_t>(i)] = data[i];
    }
    void absorb(const std::vector<Bytes>& sent) {
        for (; consumed < sent.size(); ++consumed) {
            const auto& m = sent[consumed];
            // UX-001 CC probe 12.12.2026 on the TB-3: CC 13 (Env Mod Y) sets PATCH Decay, CC 17 (Effect)
            // the parameter the EFFECT knob is assigned to (Distortion Drive 0..120 for 0x45).
            if (m.size() == 3 && m[0] == 0xb1 && m[1] == 13) write({{0x00, 0x20, 0x00, 0x10}}, {m[2]});
            if (m.size() == 3 && m[0] == 0xb1 && m[1] == 17 && read({{0x10, 0x00, 0x14, 0x06}}, 2) == Bytes({4, 5}))
                write({{0x00, 0x20, 0x10, 0x02}}, {static_cast<std::uint8_t>(m[2] * 120 / 127)});
            if (m.size() < 14 || m[0] != 0xf0 || m[1] != 0x41 || m[5] != 0x7b || m[6] != 0x12) continue;
            write({{m[7], m[8], m[9], m[10]}}, Bytes(m.begin() + 11, m.end() - 2));
            dt1.push_back(m);
        }
    }
    Bytes read(const tb3::protocol::Address& address, std::uint32_t size) const {
        Bytes data(size, 0);
        for (std::uint32_t i = 0; i < size; ++i)
            if (const auto it = bytes.find(address.linear() + i); it != bytes.end()) data[i] = it->second;
        return data;
    }
    [[nodiscard]] std::size_t writesTo(std::uint8_t a2) const {
        return static_cast<std::size_t>(std::count_if(dt1.begin(), dt1.end(), [&](const Bytes& m) {
            return m[7] == 0x10 && m[8] == 0x00 && m[9] == a2; }));
    }
};

std::string fileBytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// UX-002 + UX-001 combined, through the real MainComponent: local Load, Receive (editor only),
// protected Load, Save of the received sound, deliberate duplicate, then (acceptance release) Load
// with transfer, verify and EFFECT target restore.
void ux001ux002PresetWorkflow(const std::filesystem::path& dir) {
    std::vector<Bytes> sent;
    FakeTb3Memory device;
    device.write({{0x10, 0x00, 0x14, 0x06}}, {4, 5}); // EFFECT knob -> Distortion Drive (known original)
    MainComponent c;
    c.setSize(1280, 760);
    auto& transport = MainComponentProbe::transport(c);
    auto& engine = MainComponentProbe::engine(c);
    const auto pump = [&](int rounds, const std::function<bool()>& done) {
        for (int round = 0; round < rounds; ++round) {
            require(transport.flush(), "UX-001 fake transport did not flush");
            device.absorb(sent);
            for (int guard = 0; guard < 64; ++guard) {
                const auto pending = engine.pendingRequest();
                if (!pending) break;
                transport.injectForTesting(tb3::protocol::encodeDt1(0x10, pending->address, device.read(pending->address, pending->size)));
                require(transport.flush(), "UX-001 fake transport did not flush");
                device.absorb(sent);
            }
            MainComponentProbe::tick(c);
            if (done && done()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return false;
    };
    require(transport.openWithSendFunctionForTesting([&](const Bytes& message) { sent.push_back(message); }),
            "UX-001 fake transport did not open");
    transport.injectForTesting(Bytes{0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x03, 0x01, 0x00, 0xf7});
    engine.startInitialRead();
    pump(5, {});
    require(engine.writesAllowed() && engine.connectionState() == studio::core::ConnectionState::Connected,
            "UX-001 fake TB-3 not ready");

    // Library: the G2 file (no EFFECT target) and a preset that carries one (VCF Cutoff 0x36).
    const auto library = dir / "Library";
    std::filesystem::copy_file(std::filesystem::path(TB3_TEST_FIXTURE_DIR) / "g2test.tb3patch", library / "g2test.tb3patch",
                               std::filesystem::copy_options::overwrite_existing);
    tb3::library::PatchLibrary files {library};
    const auto plain = files.verify(library / "g2test.tb3patch", {});
    auto withTarget = plain.patch;
    withTarget.metadata.name = "G2 Effect";
    withTarget.deviceData.effectAssignment = 0x36;
    const auto effect = files.create(withTarget);
    const auto plainBytes = fileBytes(plain.sourcePath);
    int replaceAsked = 0, duplicateAsked = 0, receiveAsked = 0, transferAsked = 0;
    bool allowDuplicate = false, allowTransfer = false;
    juce::String replaceQuestion;
    MainComponentProbe::setConfirms(c,
        [&](const juce::String& q) { ++replaceAsked; replaceQuestion = q; return true; },
        [&](const juce::String&) { ++duplicateAsked; return allowDuplicate; },
        [&](const juce::String&) { ++receiveAsked; return true; },
        [&](const juce::String&) { ++transferAsked; return allowTransfer; });
    MainComponentProbe::refreshLibrary(c);

    // 1. Locked engine (the product releases it; the lock stays the engine's safety net): Load is
    //    local only, says so, and sends nothing although a TB-3 is ready.
    require(engine.patchSendReleased(), "UX-001: the product did not release the whole-patch transfer");
    engine.setPatchSendReleased(false);
    require(MainComponentProbe::selectLibraryPath(c, plain.sourcePath), "UX-001 G2 preset not listed");
    pump(1, {});
    const auto sentBeforeLoad = sent.size();
    MainComponentProbe::clickLoad(c);
    pump(3, {});
    const auto loadStatus = MainComponentProbe::transferStatus(c).getText();
    require(sent.size() == sentBeforeLoad && transferAsked == 0, "UX-001 locked Load sent MIDI or asked to transfer");
    require(loadStatus.contains(juce::String::fromUTF8("TB-3 unverändert")) && loadStatus.contains("Hardware-Abnahme"),
            "UX-001 locked Load status unclear: " + loadStatus.toStdString());
    require(MainComponentProbe::state(c).get("patch-decay").workingValue == std::optional(62), "UX-001 Load did not set the target");

    // 2. Receive after the local Load: the device sound becomes the working state; no file is written.
    const auto baseline = files.searchReport("").entries.size(); // earlier tests share this data folder
    auto& receive = MainComponentProbe::receiveButton(c);
    require(receive.isEnabled(), "UX-001 Receive disabled with a ready TB-3");
    receive.onClick();
    require(MainComponentProbe::receiveActive(c), "UX-001 Receive did not start");
    pump(40, [&] { return !MainComponentProbe::receiveActive(c); });
    require(!MainComponentProbe::receiveActive(c), "UX-001 Receive did not finish");
    require(files.searchReport("").entries.size() == baseline, "UX-001 Receive wrote a library file");
    require(fileBytes(plain.sourcePath) == plainBytes, "UX-002 Receive changed the loaded preset file");
    const auto receivedName = MainComponentProbe::patchName(c).getText();
    require(receivedName.startsWith("TB-3 Receive ") && MainComponentProbe::referencePath(c).empty()
                && MainComponentProbe::receivedUnsaved(c)
                && engine.workingEffectAssignment() == std::optional<std::uint8_t>(0x45),
            "UX-002 received sound kept the loaded preset as reference (or lost the EFFECT target)");
    require(MainComponentProbe::state(c).get("patch-decay").workingValue != std::optional(62),
            "UX-001 Receive did not take the device sound into the editor");
    require(MainComponentProbe::transferStatus(c).getText().contains("noch nicht gespeichert"),
            "UX-001 Receive result does not say that nothing was saved: " + MainComponentProbe::transferStatus(c).getText().toStdString());
    require(MainComponentProbe::dirty(c).getText().isNotEmpty(), "UX-001 received but unsaved sound shows no dirty dot");

    // 3. Load over the unsaved received sound asks first; Cancel changes nothing and sends nothing.
    int loadAsked = 0;
    juce::String loadQuestion;
    const auto workingBefore = MainComponentProbe::state(c).get("patch-decay").workingValue;
    require(MainComponentProbe::selectLibraryPath(c, plain.sourcePath), "UX-001 G2 preset not listed");
    const auto sentBeforeCancel = sent.size();
    MainComponentProbe::clickLoadAsking(c, [&](const juce::String& q) { ++loadAsked; loadQuestion = q; return false; });
    pump(2, {});
    require(loadAsked == 1 && loadQuestion.contains("G2 Test") && loadQuestion.contains(receivedName),
            "UX-001 Load did not protect unsaved changes: " + loadQuestion.toStdString());
    require(MainComponentProbe::state(c).get("patch-decay").workingValue == workingBefore
                && MainComponentProbe::patchName(c).getText() == receivedName && MainComponentProbe::receivedUnsaved(c)
                && sent.size() == sentBeforeCancel
                && MainComponentProbe::transferStatus(c).getText().contains("Load abgebrochen"),
            "UX-001 cancelled Load changed the working state or sent MIDI");

    // 4. Save stores the received sound as a new preset; it never replaces the preset loaded before.
    MainComponentProbe::clickSave(c);
    pump(1, {}); // the dirty dot follows on the next UI tick
    auto entries = files.searchReport("").entries;
    const auto received = std::find_if(entries.begin(), entries.end(),
        [&](const auto& e) { return e.patch.metadata.name == receivedName.toStdString(); });
    require(replaceAsked == 0 && entries.size() == baseline + 1 && received != entries.end()
                && received->patch.deviceData.effectAssignment == std::optional<std::uint8_t>(0x45),
            "UX-001 Save after Receive did not create exactly one new preset with the received EFFECT target");
    require(fileBytes(plain.sourcePath) == plainBytes, "UX-002 Save after Receive touched the loaded preset");
    require(std::filesystem::equivalent(MainComponentProbe::referencePath(c), received->sourcePath)
                && !MainComponentProbe::receivedUnsaved(c) && MainComponentProbe::dirty(c).getText().isEmpty(),
            "UX-001 saved received preset is not the working reference");
    // A second Save updates that new preset (after confirmation), still never the loaded one.
    MainComponentProbe::clickSave(c);
    require(replaceAsked == 1 && replaceQuestion.contains("TB-3 Receive") && !replaceQuestion.contains("G2 Test")
                && files.searchReport("").entries.size() == baseline + 1 && fileBytes(plain.sourcePath) == plainBytes,
            "UX-002 Save targeted the wrong preset: " + replaceQuestion.toStdString());

    // 5. Nothing unsaved: Load does not ask. A local edit: Load asks, and confirming replaces it.
    require(MainComponentProbe::selectLibraryPath(c, plain.sourcePath), "UX-001 G2 preset not listed");
    MainComponentProbe::clickLoadAsking(c, [&](const juce::String&) { ++loadAsked; return true; });
    require(loadAsked == 1 && MainComponentProbe::state(c).get("patch-decay").workingValue == std::optional(62),
            "UX-001 Load asked although nothing was unsaved");
    MainComponentProbe::state(c).setIntended("patch-decay", 10, studio::core::ValueSource::Application, false);
    MainComponentProbe::clickLoadAsking(c, [&](const juce::String&) { ++loadAsked; return true; });
    require(loadAsked == 2 && MainComponentProbe::state(c).get("patch-decay").workingValue == std::optional(62),
            "UX-001 confirmed Load over a local edit did not load");

    // 6. Save As under an existing name: refused unless confirmed; then both stay distinguishable.
    MainComponentProbe::patchName(c).setText("G2 Test", false);
    MainComponentProbe::clickSaveAs(c);
    require(duplicateAsked == 1 && files.searchReport("").entries.size() == baseline + 1
                && MainComponentProbe::transferStatus(c).getText().contains("abgebrochen"),
            "UX-002 unconfirmed duplicate name was saved");
    allowDuplicate = true;
    MainComponentProbe::clickSaveAs(c);
    require(duplicateAsked == 2 && files.searchReport("").entries.size() == baseline + 2, "UX-002 confirmed duplicate not saved");
    const auto items = MainComponentProbe::libraryItems(c);
    int g2 = 0;
    for (const auto& item : items) if (item.startsWith(juce::String::fromUTF8("G2 Test · "))) ++g2;
    std::set<juce::String> unique(items.begin(), items.end());
    require(g2 == 2 && unique.size() == static_cast<std::size_t>(items.size()),
            "UX-002 equally named presets are not distinguishable: " + items.joinIntoString(" | ").toStdString());
    require(fileBytes(plain.sourcePath) == plainBytes, "UX-002 duplicate save changed the original");

    // 7. Released transfer (product since the UX-001 acceptance): Load asks once, transfers, verifies
    //    every block and restores the EFFECT target.
    engine.setPatchSendReleased(true);
    allowTransfer = true;
    require(MainComponentProbe::selectLibraryPath(c, effect.sourcePath), "UX-001 EFFECT preset not listed");
    MainComponentProbe::clickLoad(c);
    const auto confirmed = [&] { return MainComponentProbe::transferStatus(c).getText().contains(juce::String::fromUTF8("EFFECT-Ziel bestätigt")); };
    pump(200, confirmed);
    auto status = MainComponentProbe::transferStatus(c).getText();
    require(transferAsked == 1 && confirmed() && status.contains(juce::String::fromUTF8("Load „G2 Effect“"))
                && status.contains("blocks verified identical") && !status.contains("DIFFERENT"),
            "UX-001 Load transfer not verified: " + status.toStdString() + " / " + MainComponentProbe::transferStatus(c).getTooltip().toStdString());
    require(device.read({{0x10, 0x00, 0x14, 0x06}}, 2) == Bytes({3, 6}) && device.writesTo(0x14) == 1,
            "UX-001 EFFECT target not restored with exactly one assignment write");

    // 8. Older preset without EFFECT target: transferred, the device assignment stays untouched.
    require(MainComponentProbe::selectLibraryPath(c, plain.sourcePath), "UX-001 G2 preset not listed again");
    MainComponentProbe::clickLoad(c);
    pump(200, [&] { return MainComponentProbe::transferStatus(c).getText().contains(juce::String::fromUTF8("EFFECT-Ziel unverändert"))
                           && MainComponentProbe::transferStatus(c).getText().contains("verified identical")
                           && !MainComponentProbe::transferStatus(c).getText().contains("verifying"); });
    status = MainComponentProbe::transferStatus(c).getText();
    require(transferAsked == 2 && status.contains(juce::String::fromUTF8("EFFECT-Ziel unverändert")) && !status.contains("verifying"),
            "UX-001 older preset transfer: " + status.toStdString());
    require(device.writesTo(0x14) == 1 && device.read({{0x10, 0x00, 0x14, 0x06}}, 2) == Bytes({3, 6}),
            "UX-001 older preset changed the EFFECT assignment");

    // 9. Declining the transfer keeps Load local and sends nothing.
    allowTransfer = false;
    pump(2, {});
    const auto sentBeforeDecline = sent.size();
    MainComponentProbe::clickLoad(c);
    pump(3, {});
    require(transferAsked == 3 && sent.size() == sentBeforeDecline
                && MainComponentProbe::transferStatus(c).getText().contains(juce::String::fromUTF8("Übertragung abgebrochen")),
            "UX-001 declined transfer sent MIDI or reported a transfer");
    require(receiveAsked == 0, "UX-001 Receive asked although nothing unsaved was at stake");

    engine.setPatchSendReleased(false);
    transport.close();
    for (const auto& entry : files.searchReport("").entries) std::filesystem::remove(entry.sourcePath);
    std::filesystem::remove_all(library / "Trash");
    std::cout << "PASS UX-001/UX-002 combined preset workflow (local Load, Receive without file, protected Load, Save, duplicate, Load transfer, EFFECT restore)\n";
}

// Hardware acceptance 12.12.2026 (build ebcb303), replayed with the preset saved in that session
// (unchanged file) and the MIDI the TB-3 sent while its sequencer ran. Before the fix the transfer
// stopped at 9/15 on Pattern Accent, no block was verified, "EFFECT-Ziel bestätigt" came from an old
// read, and the sequencer's Pattern Slide/Accent CCs made the working state "unsaved".
void ux001HardwareAcceptanceReplay(const std::filesystem::path& dir) {
    std::vector<Bytes> sent;
    FakeTb3Memory device;
    device.write({{0x10, 0x00, 0x14, 0x06}}, {3, 6}); // EFFECT knob -> VCF Cutoff, differs from the preset (0x45)
    MainComponent c;
    c.setSize(1280, 760);
    auto& transport = MainComponentProbe::transport(c);
    auto& engine = MainComponentProbe::engine(c);
    auto& log = MainComponentProbe::log(c);
    const auto pump = [&](int rounds, const std::function<bool()>& done) {
        for (int round = 0; round < rounds; ++round) {
            require(transport.flush(), "UX-001 replay: fake transport did not flush");
            device.absorb(sent);
            for (int guard = 0; guard < 64; ++guard) {
                const auto pending = engine.pendingRequest();
                if (!pending) break;
                transport.injectForTesting(tb3::protocol::encodeDt1(0x10, pending->address, device.read(pending->address, pending->size)));
                require(transport.flush(), "UX-001 replay: fake transport did not flush");
                device.absorb(sent);
            }
            MainComponentProbe::tick(c);
            if (done && done()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return false;
    };
    // The running TB-3 sequencer: Pattern Accent/Slide on (CC 103/102 = 127), as logged at 20:53:00.
    const auto sequencerStep = [&](std::uint8_t value) {
        transport.injectForTesting(Bytes{0xb1, 0x67, value});
        transport.injectForTesting(Bytes{0xb1, 0x66, value});
        pump(1, {});
    };
    const auto logText = [&] { return log.exportText(true); };
    require(transport.openWithSendFunctionForTesting([&](const Bytes& message) { sent.push_back(message); }),
            "UX-001 replay: fake transport did not open");
    transport.injectForTesting(Bytes{0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x03, 0x01, 0x00, 0xf7});
    engine.startInitialRead();
    pump(5, {});
    require(engine.writesAllowed(), "UX-001 replay: fake TB-3 not ready");

    const auto library = dir / "Library";
    const auto presetPath = library / "ux001-acceptance-20261212.tb3patch";
    std::filesystem::copy_file(std::filesystem::path(TB3_TEST_FIXTURE_DIR) / "ux001-acceptance-20261212.tb3patch", presetPath,
                               std::filesystem::copy_options::overwrite_existing);
    tb3::library::PatchLibrary files {library};
    const auto preset = files.verify(presetPath, {});
    require(preset.patch.deviceData.performanceSnapshot.contains("pattern-accent")
                && preset.patch.deviceData.effectAssignment == std::optional<std::uint8_t>(0x45),
            "UX-001 replay: fixture is not the preset from the acceptance session");
    int receiveAsked = 0, loadAsked = 0, replaceAsked = 0;
    juce::String replaceQuestion;
    MainComponentProbe::setConfirms(c,
        [&](const juce::String& q) { ++replaceAsked; replaceQuestion = q; return true; },
        [&](const juce::String&) { return true; },
        [&](const juce::String&) { ++receiveAsked; return true; },
        [&](const juce::String&) { return true; });
    require(engine.patchSendReleased(), "UX-001: the product did not release the whole-patch transfer");
    MainComponentProbe::refreshLibrary(c);
    sequencerStep(127);

    // 1. Load -> transfer: every sendable value goes out, all four blocks verify, and the differing
    //    EFFECT target 0x36 is restored to 0x45 with exactly one assignment write.
    require(MainComponentProbe::selectLibraryPath(c, presetPath), "UX-001 replay: preset not listed");
    const auto firstSent = sent.size();
    MainComponentProbe::clickLoadAsking(c, [&](const juce::String&) { ++loadAsked; return true; });
    const auto settled = [&] {
        const auto text = MainComponentProbe::transferStatus(c).getText();
        return text.contains(juce::String::fromUTF8("EFFECT-Ziel bestätigt")) || text.contains("NICHT");
    };
    pump(300, settled);
    auto progress = engine.sendProgress();
    auto status = MainComponentProbe::transferStatus(c).getText();
    const int askedAfterFirstLoad = loadAsked; // the connect read before had no saved reference
    require(!progress.incomplete && progress.complete && progress.sentMessages == 8 && progress.totalMessages == 8,
            "UX-001 replay: transfer not complete (" + std::to_string(progress.sentMessages) + "/"
                + std::to_string(progress.totalMessages) + "): " + status.toStdString());
    require(progress.verifiedBlocks.size() == 4 && status.contains("4/4 blocks verified identical") && !status.contains("DIFFERENT"),
            "UX-001 replay: blocks not verified: " + status.toStdString());
    require(status.contains(juce::String::fromUTF8("EFFECT-Ziel bestätigt"))
                && device.read({{0x10, 0x00, 0x14, 0x06}}, 2) == Bytes({4, 5}) && device.writesTo(0x14) == 1,
            "UX-001 replay: differing EFFECT target not restored: " + status.toStdString());
    for (std::size_t i = firstSent; i < sent.size(); ++i)
        require(!(sent[i].size() == 3 && sent[i][0] == 0xb1 && (sent[i][1] == 0x66 || sent[i][1] == 0x67)),
                "UX-001 replay: a sequencer output value was sent to the TB-3");
    require(logText().find("pattern-accent is TB-3 sequencer output") != std::string::npos
                && logText().find("Workflow: Load 'TB-3 Receive 2026-12-12 20:47'") != std::string::npos,
            "UX-001 replay: skipped sequencer values or the Load are missing from the session log");

    // 2. Another sound chosen on the device changes the target behind the editor's back. The next
    //    transfer reads it again instead of trusting the earlier observation, and restores it.
    device.write({{0x10, 0x00, 0x14, 0x06}}, {3, 6});
    sequencerStep(0);
    MainComponentProbe::clickLoadAsking(c, [&](const juce::String&) { ++loadAsked; return true; });
    pump(300, settled);
    status = MainComponentProbe::transferStatus(c).getText();
    require(loadAsked == askedAfterFirstLoad && status.contains(juce::String::fromUTF8("EFFECT-Ziel bestätigt"))
                && device.read({{0x10, 0x00, 0x14, 0x06}}, 2) == Bytes({4, 5}) && device.writesTo(0x14) == 2,
            "UX-001 replay: stale EFFECT observation hid a changed assignment: " + status.toStdString());

    // 3. Sequencer output is no unsaved change: no dirty dot, Receive does not ask.
    sequencerStep(127);
    require(MainComponentProbe::dirty(c).getText().isEmpty(), "UX-001 replay: sequencer CCs show a dirty dot");
    // A knob turned on the TB-3 is a real difference to the preset (dirty dot), but Receive takes it over.
    transport.injectForTesting(Bytes{0xb1, 0x11, 0x40}); // EFFECT knob CC 17 = 64
    pump(1, {});
    require(MainComponentProbe::dirty(c).getText().isNotEmpty(), "UX-001 replay: device knob change shows no dirty dot");
    MainComponentProbe::receiveButton(c).onClick();
    pump(60, [&] { return !MainComponentProbe::receiveActive(c); });
    const auto receivedName = MainComponentProbe::patchName(c).getText();
    require(receiveAsked == 0 && MainComponentProbe::receivedUnsaved(c) && receivedName != "TB-3 Receive 2026-12-12 20:47",
            "UX-001 replay: Receive asked about device-side changes or kept the loaded name");
    require(logText().find("Workflow: Receive took the TB-3 sound into the editor") != std::string::npos,
            "UX-001 replay: Receive result missing from the session log");

    // 4. Load over the received sound asks; Cancel keeps it. Save then creates a new preset without
    //    sequencer values and never asks to replace the preset loaded before.
    MainComponentProbe::clickLoadAsking(c, [&](const juce::String&) { ++loadAsked; return false; });
    require(loadAsked == askedAfterFirstLoad + 1 && MainComponentProbe::patchName(c).getText() == receivedName,
            "UX-001 replay: Load over the received sound did not ask or did not keep it");
    const auto before = files.searchReport("").entries.size();
    MainComponentProbe::clickSave(c);
    auto entries = files.searchReport("").entries;
    const auto saved = std::find_if(entries.begin(), entries.end(),
        [&](const auto& e) { return e.patch.metadata.name == receivedName.toStdString(); });
    require(replaceAsked == 0 && entries.size() == before + 1 && saved != entries.end()
                && !saved->patch.deviceData.performanceSnapshot.contains("pattern-accent")
                && !saved->patch.deviceData.performanceSnapshot.contains("pattern-slide")
                && !saved->patch.deviceData.performanceSnapshot.contains("effect")
                && saved->patch.deviceData.performanceSnapshot.contains("cutoff"),
            "UX-001 replay: Save after Receive did not create a clean new preset");
    require(logText().find("cancelled at the unsaved-changes question") != std::string::npos
                && logText().find("Workflow: Save created the new preset") != std::string::npos,
            "UX-001 replay: Load cancel or Save missing from the session log");

    // 5. A confirmed Load of the old preset makes it the Save target again; the log names that Load.
    require(MainComponentProbe::selectLibraryPath(c, presetPath), "UX-001 replay: preset not listed again");
    MainComponentProbe::clickLoadAsking(c, [&](const juce::String&) { ++loadAsked; return true; });
    pump(300, settled);
    MainComponentProbe::clickSave(c);
    require(replaceAsked == 1 && replaceQuestion.contains("TB-3 Receive 2026-12-12 20:47")
                && logText().find("Workflow: Save replaced 'TB-3 Receive 2026-12-12 20:47'") != std::string::npos,
            "UX-001 replay: Save after Load did not target the loaded preset: " + replaceQuestion.toStdString());

    engine.setPatchSendReleased(false);
    transport.close();
    for (const auto& entry : files.searchReport("").entries) std::filesystem::remove(entry.sourcePath);
    std::filesystem::remove_all(library / "Trash");
    std::cout << "PASS UX-001 hardware acceptance replay (8/8 sent with sequencer and block-overwriting controller values skipped, 4/4 verified, differing and stale "
                 "EFFECT target restored, no unsaved state from sequencer CCs, Receive keeps device changes, workflow logged)\n";
}

// ------------------------------------------------------------------ I1 Pattern Lab

juce::var i1Object(std::initializer_list<std::pair<const char*, juce::var>> properties) {
    auto* o = new juce::DynamicObject();
    for (const auto& [k, v] : properties) o->setProperty(k, v);
    return juce::var(o);
}

juce::var i1Dto(int seed) {
    juce::Array<juce::var> steps;
    for (int i = 0; i < 16; ++i)
        steps.add(i1Object({{"e", i % 3 == 2 ? "r" : "n"}, {"p", 36 + (i * seed) % 12}}));
    return i1Object({{"format", "apl-pattern"}, {"version", 1}, {"id", "mc-" + juce::String(seed)}, {"length", 16},
                     {"stepsPerBeat", 4}, {"tempo", 126},
                     {"context", i1Object({{"root", 36}, {"scale", juce::var(juce::Array<juce::var>({0, 2, 3, 5, 7, 8, 10}))}})},
                     {"steps", juce::var(steps)}, {"generator", i1Object({{"seed", seed}, {"params", i1Object({{"fraction", 0.42}})}})}});
}

// Scripted page attached to the real MainComponent's controller (the test build has no WebView).
struct I1Page {
    tb3::patternlab::Controller& controller;
    std::uint64_t id {};
    std::vector<juce::var> received;
    explicit I1Page(tb3::patternlab::Controller& c) : controller(c) {
        controller.setPostFunction({}); // pump synchronously (no message loop in this test)
        id = controller.attachView([this](const juce::String& text) {
            juce::var v;
            juce::JSON::parse(text, v);
            received.push_back(v);
            if (v.hasProperty("type")) {
                auto* o = new juce::DynamicObject();
                o->setProperty("v", 1);
                o->setProperty("id", v["id"]);
                o->setProperty("ok", true);
                o->setProperty("result", i1Object({{"applied", true}}));
                controller.receiveFromView(id, juce::JSON::toString(juce::var(o), true), [](const juce::String&) {});
            }
            return true;
        });
    }
    juce::var send(const juce::String& type, const juce::var& payload) {
        auto* o = new juce::DynamicObject();
        o->setProperty("v", 1);
        o->setProperty("id", "w-" + juce::String(static_cast<int>(received.size())) + type);
        o->setProperty("type", type);
        o->setProperty("payload", payload);
        juce::var response;
        controller.receiveFromView(id, juce::JSON::toString(juce::var(o), true), [&](const juce::String& t) { juce::JSON::parse(t, response); });
        return response;
    }
};

void i1PatternLabTabLayoutAndFallback(MainComponent& c) {
    MainComponentProbe::showPatternLab(c);
    auto& view = MainComponentProbe::patternLabView(c);
    require(view.isVisible() && !view.getBounds().isEmpty(), "I1: Pattern Lab view not shown");
    require(MainComponentProbe::patternLabButton(c).getToggleState(), "I1: Pattern Lab nav button not active");
    require(!PatternLabComponent::webViewCompiledIn() && view.unavailableReason().contains("WebView2"),
            "I1: test build must explain the missing WebView: " + view.unavailableReason().toStdString());
    for (auto* button : {&PatternLabProbe::patternSave(view), &PatternLabProbe::patternSaveAs(view), &PatternLabProbe::patternLoad(view)})
        require(button->isVisible() && !button->getBounds().isEmpty(), "UX-006: named pattern action is not visible and laid out");
    require(PatternLabProbe::patternSlot(view).isVisible() && !PatternLabProbe::patternSlot(view).getBounds().isEmpty()
                && PatternLabProbe::patternSave(view).getButtonText() == "Pattern Save"
                && PatternLabProbe::patternSaveAs(view).getButtonText() == juce::String::fromUTF8("Pattern Save As\xE2\x80\xA6")
                && PatternLabProbe::patternLoad(view).getButtonText() == juce::String::fromUTF8("Pattern Load\xE2\x80\xA6"),
            "UX-006: Pattern A/B, Save, Save As and Load are not explicit");
    const auto playbackBefore = MainComponentProbe::patternLab(c).playbackSource();
    PatternLabProbe::patternSlot(view).setSelectedId(2);
    require(MainComponentProbe::patternLab(c).playbackSource() == playbackBefore,
            "UX-006: file target selector changed playback selection");
    PatternLabProbe::patternSlot(view).setSelectedId(1);
    require(PatternLabProbe::directTransfer(view).isVisible() && !PatternLabProbe::directTransfer(view).getBounds().isEmpty(),
            "released full pattern SysEx transfer is not visible and laid out");
    require(PatternLabProbe::probeRead(view).isVisible() == MainComponentProbe::patternLab(c).diagnosticsMode()
                && PatternLabProbe::probeWrite(view).isVisible() == MainComponentProbe::patternLab(c).diagnosticsMode(),
            "slot-34 probe controls do not follow diagnostics mode");
    for (const auto size : {std::pair {1280, 760}, std::pair {900, 600}, std::pair {720, 480}}) {
        c.setSize(size.first, size.second);
        MainComponentProbe::showPatternLab(c);
        require(!view.getBounds().isEmpty(), "I1: Pattern Lab not laid out at " + std::to_string(size.first));
        requireNoOverlap(c, "I1 main " + std::to_string(size.first));
        requireNoOverlap(view, "I1 pattern lab " + std::to_string(size.first));
    }
    c.setSize(1280, 760);
    MainComponentProbe::showPerformance(c);
    require(!view.isVisible(), "I1: Pattern Lab still visible on another view");
    std::cout << "PASS I1 Pattern Lab tab is laid out at 1280/900/720 and explains a missing WebView\n";
}

void ux006SaveAsConfirmsFinalNormalizedPath(MainComponent& c) {
    auto& lab = MainComponentProbe::patternLab(c);
    auto& view = MainComponentProbe::patternLabView(c);
    I1Page page(lab);
    page.send("hello", i1Object({{"side", "web"}, {"maxVersion", 1}}));
    require(page.send("savePattern", i1Object({{"pattern", i1Dto(71)}}))["ok"].equals(true), "UX-006 review setup failed");
    const auto root = lab.store().directory().parent_path() / "save-as-final-path";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    const auto finalPath = root / "existing.tb3pattern";
    const auto otherPath = root / "other.tb3pattern";
    require(lab.saveNamedPattern("A", finalPath, false) && lab.saveNamedPattern("A", otherPath, false),
            "UX-006 review could not create initial files");
    require(page.send("savePattern", i1Object({{"pattern", i1Dto(72)}}))["ok"].equals(true), "UX-006 review edit failed");
    const auto finalFile = juce::File(juce::String(finalPath.wstring().c_str()));
    const auto before = finalFile.loadFileAsString();
    int prompts = 0;
    juce::String promptText;
    std::function<void(int)> answer;
    PatternLabProbe::setAlertHandler(view, [&](const juce::MessageBoxOptions& options, std::function<void(int)> callback) {
        ++prompts;
        promptText = options.getMessage();
        answer = std::move(callback);
    });

    PatternLabProbe::completePatternSaveAs(view, "A", juce::File(juce::String((root / "existing").wstring().c_str())));
    require(prompts == 1 && promptText.contains(finalFile.getFullPathName()) && answer,
            "UX-006 review: confirmation does not name the normalized final path");
    require(finalFile.loadFileAsString() == before && lab.namedPatternPath("A") == otherPath,
            "UX-006 review: Save As wrote before final-path confirmation");
    answer(0);
    require(finalFile.loadFileAsString() == before && lab.namedPatternPath("A") == otherPath,
            "UX-006 review: cancelled final-path confirmation changed the file or association");

    PatternLabProbe::completePatternSaveAs(view, "A", juce::File(juce::String((root / "existing").wstring().c_str())));
    require(prompts == 2 && answer, "UX-006 review: second confirmation missing");
    answer(1);
    require(lab.store().loadNamed(finalPath).dto["generator"]["seed"].equals(72)
                && lab.namedPatternPath("A") == finalPath,
            "UX-006 review: confirmed final path did not receive the current pattern");
    PatternLabProbe::completePatternSaveAs(view, "A", juce::File(juce::String((root / "fresh").wstring().c_str())));
    require(prompts == 2 && lab.store().loadNamed(root / "fresh.tb3pattern").dto["generator"]["seed"].equals(72),
            "UX-006 review: a new normalized path was not written without an overwrite prompt");

    PatternLabProbe::setAlertHandler(view, {});
    lab.detachView(page.id);
    std::filesystem::remove_all(root);
    std::cout << "PASS UX-006 Save As confirms the final normalized path, cancel and replace\n";
}

void i1PlaybackLockedIsZeroBytes(MainComponent& c) {
    auto& lab = MainComponentProbe::patternLab(c);
    std::atomic<int> bytes {0};
    // Ports "open" through the test seam, but no TB-3 identity in this session.
    require(MainComponentProbe::transport(c).openWithSendFunctionForTesting(
                [&](const std::vector<std::uint8_t>& m) { bytes += static_cast<int>(m.size()); }),
            "I1: test transport did not open");
    I1Page page(lab);
    page.send("hello", i1Object({{"side", "web"}, {"maxVersion", 1}}));
    require(page.send("savePattern", i1Object({{"pattern", i1Dto(5)}}))["ok"].equals(true), "I1: save failed");
    auto r = page.send("play", i1Object({}));
    require(r["ok"].equals(false) && r["error"]["message"].toString().contains("gesperrt"), "I1: locked play not refused");
    lab.setHardwarePlaybackReleased(true);
    r = page.send("play", i1Object({}));
    require(r["ok"].equals(false) && r["error"]["message"].toString().contains("Identity"), "I1: unconfirmed play not refused");
    lab.panic();
    for (int i = 0; i < 20; ++i) MainComponentProbe::tick(c);
    (void)MainComponentProbe::transport(c).flush();
    require(bytes == 0, "I1: bytes left without identity/release: " + std::to_string(bytes.load()));
    // Released whole-patch Send: without Pattern Lab playback it is available and shows no pattern lock.
    MainComponentProbe::tick(c);
    require(MainComponentProbe::sendButton(c).isEnabled()
                && !MainComponentProbe::sendButton(c).getTooltip().contains("Pattern Lab"),
            "I1: Send shows the pattern lock although no pattern plays");
    lab.setHardwarePlaybackReleased(false);
    lab.detachView(page.id);
    MainComponentProbe::transport(c).close();
    std::cout << "PASS I1 real MainComponent: playback without identity/release sends 0 bytes\n";
}

void i1TabSwitchKeepsOneListener(MainComponent& c) {
    auto& lab = MainComponentProbe::patternLab(c);
    c.addToDesktop(0);
    c.setVisible(true);
    for (int round = 0; round < 5; ++round) {
        I1Page page(lab);
        MainComponentProbe::showPatternLab(c);
        MainComponentProbe::tick(c);
        require(lab.viewVisible(), "I1: showing Pattern Lab not reported to the controller");
        page.send("hello", i1Object({{"side", "web"}, {"maxVersion", 1}}));
        require(lab.bridge().listenerCount() == 1, "I1: more than one listener after a tab switch");
        MainComponentProbe::showSound(c);
        require(!lab.viewVisible(), "I1: leaving the tab not reported (E3 visibility)");
        lab.detachView(page.id);
    }
    c.removeFromDesktop();
    MainComponentProbe::showPerformance(c);
    std::cout << "PASS I1 tab switch x5: visibility reaches the controller without owning playback, one listener\n";
}

void s1GlobalTransportAndDiagnosticsDuringPlayback(MainComponent& c) {
    auto& lab = MainComponentProbe::patternLab(c);
    auto& transport = MainComponentProbe::transport(c);
    std::vector<std::vector<std::uint8_t>> output;
    require(transport.openWithSendFunctionForTesting([&](const std::vector<std::uint8_t>& message) { output.push_back(message); }),
            "S1: fake output did not open");
    const std::vector<std::uint8_t> identity {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xf7};
    transport.injectForTesting(identity);
    require(MainComponentProbe::engine(c).writesAllowed(), "S1: fake TB-3 identity not confirmed");

    I1Page page(lab);
    page.send("hello", i1Object({{"side", "web"}, {"maxVersion", 1}}));
    require(page.send("savePattern", i1Object({{"pattern", i1Dto(15)}}))["ok"].equals(true), "S1: save failed");
    lab.setHardwarePlaybackReleased(true);
    const auto t0 = std::chrono::steady_clock::now();
    lab.play(t0);
    require(lab.player().playing(), "S1: playback did not start");

    const auto checkTab = [&](int step) {
        lab.tick(t0 + std::chrono::milliseconds(step * 40));
        MainComponentProbe::tick(c);
        require(lab.player().playing(), "S1: tab switch stopped playback");
        require(MainComponentProbe::stopButton(c).isVisible() && MainComponentProbe::stopButton(c).isEnabled()
                    && MainComponentProbe::panicButton(c).isVisible() && MainComponentProbe::panicButton(c).isEnabled(),
                "S1: global Stop/Panic not reachable outside Pattern Lab");
        require(!MainComponentProbe::receiveButton(c).isEnabled() && !MainComponentProbe::readButton(c).isEnabled()
                    && !MainComponentProbe::sendButton(c).isEnabled(),
                "S1: Receive/Read-all/Send not locked during playback");
    };
    MainComponentProbe::showSound(c); checkTab(1);
    MainComponentProbe::showEffects(c); checkTab(2);
    MainComponentProbe::showDevice(c); checkTab(3);
    MainComponentProbe::showLibrary(c); checkTab(4);
    MainComponentProbe::showPerformance(c); checkTab(5);
    MainComponentProbe::showPatternLab(c); checkTab(6);
    require(lab.player().playing(), "S1: returning to Pattern Lab lost the running state");

    MainComponentProbe::showSound(c);
    MainComponentProbe::log(c).add({studio::core::Clock::now(), studio::diagnostics::Direction::System, {},
                                   "S1 playback logging marker", std::nullopt});
    for (int i = 0; i < 12; ++i) MainComponentProbe::tick(c);
    const auto logPath = std::filesystem::path(juce::SystemStats::getEnvironmentVariable("TB3EDITOR_DATA_DIR", {}).toStdString())
        / "session-log.txt";
    const auto logText = [&] {
        std::ifstream input(logPath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    };
    require(logText().find("S1 playback logging marker") == std::string::npos,
            "S1: diagnostics wrote the session log during playback");
    MainComponentProbe::clickStop(c);
    require(!lab.player().playing() && MainComponentProbe::stopButton(c).getButtonText() == (MainComponentProbe::mini(c) ? "GO" : "Start"), "S1: global Stop did not stop");
    require(transport.flush(), "S1: Stop messages did not flush");
    for (int i = 0; i < 12; ++i) MainComponentProbe::tick(c);
    require(logText().find("S1 playback logging marker") != std::string::npos,
            "S1: diagnostics did not resume automatic logging after Stop");

    lab.play(t0 + std::chrono::seconds(2));
    MainComponentProbe::showEffects(c);
    MainComponentProbe::tick(c);
    MainComponentProbe::clickPanic(c);
    require(!lab.player().playing(), "S1: global Panic did not stop on Effects tab");
    require(transport.flush(), "S1: Panic messages did not flush");
    require(std::any_of(output.begin(), output.end(), [](const auto& message) {
                return message.size() == 3 && message[0] == 0xb1 && message[1] == 120 && message[2] == 0; }),
            "S1: global Panic did not send All Sound Off");
    lab.setHardwarePlaybackReleased(false);
    lab.detachView(page.id);
    transport.close();
    std::cout << "PASS S1 global Stop/Panic across tabs, transfer locks, live return state and deferred diagnostics log\n";
}

void u2FixHardwareStartIsNotReportedAsConfirmed(MainComponent& c) {
    auto& lab = MainComponentProbe::patternLab(c);
    auto& transport = MainComponentProbe::transport(c);
    std::vector<std::vector<std::uint8_t>> output;
    require(transport.openWithSendFunctionForTesting([&](const std::vector<std::uint8_t>& message) { output.push_back(message); }),
            "U2-FIX: fake output did not open");
    const std::vector<std::uint8_t> identity {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xf7};
    transport.injectForTesting(identity);
    require(MainComponentProbe::engine(c).writesAllowed(), "U2-FIX: fake TB-3 identity not confirmed");
    lab.setHardwarePlaybackReleased(true);
    lab.setPlaybackSource("TB3");
    output.clear();
    lab.play();
    MainComponentProbe::tick(c);
    require(lab.playing() && lab.hardwareClockRunning(),
            "U2-FIX2: TB-3 Start did not activate the hardware clock");
    const auto status = MainComponentProbe::playbackStatus(c).getText();
    require(status.contains("START GESENDET") && status.contains("UNBEST") && !status.contains("LÄUFT"),
            "U2-FIX: global transport confirmed hardware playback without feedback: " + status.toStdString());
    std::this_thread::sleep_for(std::chrono::milliseconds(80));
    lab.stop();
    require(transport.flush(), "U2-FIX: TB-3 Stop did not flush");
    require(!output.empty() && output.front() == std::vector<std::uint8_t> {0xfa},
            "U2-FIX2: TB-3 Start FA missing or not first");
    const auto stop = std::find(output.begin(), output.end(), std::vector<std::uint8_t> {0xfc});
    require(stop != output.end(), "U2-FIX2: TB-3 Stop FC missing");
    require(std::any_of(output.begin(), stop, [](const auto& message) { return message == std::vector<std::uint8_t> {0xf8}; }),
            "U2-FIX2: hardware transport emitted no MIDI Clock");
    require(std::none_of(stop, output.end(), [](const auto& message) { return message == std::vector<std::uint8_t> {0xf8}; }),
            "U2-FIX2: MIDI Clock continued after FC");
    lab.setHardwarePlaybackReleased(false);
    transport.close();
    std::cout << "PASS U2-FIX2 TB-3 Start stays unconfirmed; FA, independent F8 clock, FC, no clock after stop\n";
}

void u2FixGlobalSelectionFollowsCandidateRemoval(MainComponent& c) {
    auto& lab = MainComponentProbe::patternLab(c);
    I1Page page(lab);
    page.send("hello", i1Object({{"side", "web"}, {"maxVersion", 1}}));
    const auto a = i1Dto(51);
    const auto b = i1Dto(52);
    const auto kept = i1Dto(53);
    const auto save = [&](const juce::var& source, const juce::var& candidate, const juce::String& slot) {
        return page.send("savePattern", i1Object({{"pattern", source}, {"candidatePattern", candidate},
                                                 {"playbackPattern", slot == "B" ? candidate : source}, {"slot", slot}}));
    };
    require(save(a, b, "B")["ok"].equals(true), "U2-FIX: candidate setup failed");
    lab.setPlaybackSource("B");
    MainComponentProbe::tick(c);
    require(MainComponentProbe::playbackSource(c).getSelectedId() == 3, "U2-FIX: global selector did not select B");
    require(save(kept, juce::var(), "A")["ok"].equals(true), "U2-FIX: KEEP failed at the bridge");
    MainComponentProbe::tick(c);
    require(lab.playbackSource() == "A" && MainComponentProbe::playbackSource(c).getSelectedId() == 2
                && !MainComponentProbe::playbackSource(c).isItemEnabled(3)
                && MainComponentProbe::playbackStatus(c).getText().contains("Pattern Lab"),
            "U2-FIX: native controller, global selector and status did not fall back to A after KEEP");
    require(save(kept, b, "B")["ok"].equals(true) && save(kept, juce::var(), "A")["ok"].equals(true),
            "U2-FIX: discard failed at the bridge");
    MainComponentProbe::tick(c);
    require(lab.playbackSource() == "A" && MainComponentProbe::playbackSource(c).getSelectedId() == 2
                && !MainComponentProbe::playbackSource(c).isItemEnabled(3),
            "U2-FIX: global selector did not fall back to A after discard");
    lab.detachView(page.id);
    std::cout << "PASS U2-FIX global source/status follow KEEP and discard to A\n";
}

void i1CloseAndReopenRestoresPattern(const std::filesystem::path& dir) {
    const auto pattern = i1Dto(9);
    {
        MainComponent first;
        I1Page page(MainComponentProbe::patternLab(first));
        page.send("hello", i1Object({{"side", "web"}, {"maxVersion", 1}}));
        require(page.send("savePattern", i1Object({{"pattern", pattern}}))["ok"].equals(true), "I1: save failed");
        MainComponentProbe::patternLab(first).detachView(page.id);
    } // app closed
    require(std::filesystem::exists(dir / "PatternLab" / "current.tb3pattern"), "I1: pattern not in <data>/PatternLab");
    require(!std::filesystem::exists(dir / "Library" / "current.tb3pattern"), "I1: pattern written into the Library");
    {
        MainComponent second; // app reopened
        auto& lab = MainComponentProbe::patternLab(second);
        require(juce::JSON::toString(lab.patternDto(), true) == juce::JSON::toString(pattern, true),
                "I1: reopened app did not restore the same pattern/parameters");
        I1Page page(lab);
        page.send("hello", i1Object({{"side", "web"}, {"maxVersion", 1}}));
        juce::var load;
        for (const auto& m : page.received) if (m["type"] == "loadPattern") load = m;
        require(load["payload"]["pattern"]["generator"]["params"]["fraction"].equals(0.42), "I1: page did not get the stored parameters");
        lab.detachView(page.id);
    }
    std::cout << "PASS I1 close -> reopen restores the same pattern and generator parameters\n";
}

// Second hardware acceptance 12.12.2026 (build 5c8f4f0), replayed with the preset saved in that session
// (unchanged file). Receive and Save had stored nine controller values that only the recovery file
// carried; Load sent them after the four blocks, and CC 13 = 93 overwrote PATCH Decay 127 (read back
// 93, "3/4 blocks verified"). The fake TB-3 applies CC 13 and CC 17 as measured by ux001_cc_probe.py.
void ux001ControllerOverwriteReplay(const std::filesystem::path& dir) {
    std::vector<Bytes> sent;
    FakeTb3Memory device;
    device.write({{0x10, 0x00, 0x14, 0x06}}, {4, 5}); // EFFECT knob -> Distortion Drive, as in the session
    MainComponent c;
    c.setSize(1280, 760);
    auto& transport = MainComponentProbe::transport(c);
    auto& engine = MainComponentProbe::engine(c);
    auto& state = MainComponentProbe::state(c);
    auto& log = MainComponentProbe::log(c);
    const auto pump = [&](int rounds, const std::function<bool()>& done) {
        for (int round = 0; round < rounds; ++round) {
            require(transport.flush(), "UX-001 CC replay: fake transport did not flush");
            device.absorb(sent);
            for (int guard = 0; guard < 64; ++guard) {
                const auto pending = engine.pendingRequest();
                if (!pending) break;
                transport.injectForTesting(tb3::protocol::encodeDt1(0x10, pending->address, device.read(pending->address, pending->size)));
                require(transport.flush(), "UX-001 CC replay: fake transport did not flush");
                device.absorb(sent);
            }
            MainComponentProbe::tick(c);
            if (done && done()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return false;
    };
    require(transport.openWithSendFunctionForTesting([&](const Bytes& message) { sent.push_back(message); }),
            "UX-001 CC replay: fake transport did not open");
    transport.injectForTesting(Bytes{0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x03, 0x01, 0x00, 0xf7});
    engine.startInitialRead();
    pump(5, {});
    require(engine.writesAllowed(), "UX-001 CC replay: fake TB-3 not ready");

    const auto library = dir / "Library";
    const auto presetPath = library / "ux001-acceptance-5c8f4f0.tb3patch";
    std::filesystem::copy_file(std::filesystem::path(TB3_TEST_FIXTURE_DIR) / "ux001-acceptance-5c8f4f0.tb3patch", presetPath,
                               std::filesystem::copy_options::overwrite_existing);
    tb3::library::PatchLibrary files {library};
    const auto preset = files.verify(presetPath, {});
    require(preset.patch.deviceData.performanceSnapshot.size() == 9
                && preset.patch.deviceData.performanceSnapshot.at("env-mod-y") == 93
                && preset.patch.deviceData.officialValues.at("patch-decay") == 127,
            "UX-001 CC replay: fixture is not the preset from the second acceptance session");
    MainComponentProbe::setConfirms(c, [](const juce::String&) { return true; }, [](const juce::String&) { return true; },
                                    [](const juce::String&) { return true; }, [](const juce::String&) { return true; });
    require(engine.patchSendReleased(), "UX-001: the product did not release the whole-patch transfer");
    MainComponentProbe::refreshLibrary(c);

    // 1. Load -> transfer: the four blocks and only Cutoff, Resonance, Env Mod X and Accent go out.
    require(MainComponentProbe::selectLibraryPath(c, presetPath), "UX-001 CC replay: preset not listed");
    const auto firstSent = sent.size();
    MainComponentProbe::clickLoadAsking(c, [](const juce::String&) { return true; });
    pump(300, [&] {
        const auto text = MainComponentProbe::transferStatus(c).getText();
        return text.contains(juce::String::fromUTF8("EFFECT-Ziel bestätigt")) || text.contains("NICHT");
    });
    const auto progress = engine.sendProgress();
    const auto status = MainComponentProbe::transferStatus(c).getText();
    require(progress.complete && progress.sentMessages == 8 && progress.totalMessages == 8,
            "UX-001 CC replay: transfer not 8/8 (" + std::to_string(progress.sentMessages) + "/"
                + std::to_string(progress.totalMessages) + "): " + status.toStdString());
    require(progress.verifiedBlocks.size() == 4 && status.contains("4/4 blocks verified identical") && !status.contains("DIFFERENT"),
            "UX-001 CC replay: blocks not verified: " + status.toStdString());
    require(device.read({{0x00, 0x20, 0x00, 0x10}}, 1) == Bytes({127}) && device.read({{0x00, 0x20, 0x10, 0x02}}, 1) == Bytes({93}),
            "UX-001 CC replay: Decay or Distortion Drive on the TB-3 differs from the preset");
    std::set<std::uint8_t> controllers;
    for (std::size_t i = firstSent; i < sent.size(); ++i)
        if (sent[i].size() == 3 && sent[i][0] == 0xb1) controllers.insert(sent[i][1]);
    require(controllers == std::set<std::uint8_t>({12, 16, 71, 74}),
            "UX-001 CC replay: the transfer sent other controllers than Env Mod X, Accent, Resonance and Cutoff");
    require(log.exportText(true).find("Preset send: env-mod-y not sent as CC") != std::string::npos,
            "UX-001 CC replay: skipped controller values missing from the session log");

    // 2. After Receive, values that only the recovery file carries are no part of the received sound
    //    or of its Save; a value the TB-3 itself reported in this connection is. A pending local edit
    //    restored after a restart stays part of a Save without Receive.
    const auto at = studio::core::Clock::now();
    for (const auto* id : {"cutoff", "scatter-depth", "scatter-type", "env-mod-y", "tuning"})
        state.restoreRecovered(id, 42, 42, 42, true, at);
    require(engine.captureCurrentPatch({}, "no receive").deviceData.performanceSnapshot.at("scatter-depth") == 42,
            "UX-001 CC replay: Save without Receive lost a restored local value");
    engine.adoptReceivedControllers();
    transport.injectForTesting(Bytes{0xb1, 74, 30}); // Cutoff turned on the TB-3
    pump(1, {});
    require(engine.receiveAsPatch("received").deviceData.performanceSnapshot.count("scatter-type") == 0,
            "UX-001 CC replay: Receive took a recovery-only controller value");
    const auto captured = engine.captureCurrentPatch({}, "captured");
    require(captured.deviceData.performanceSnapshot.count("cutoff") == 1 && captured.deviceData.performanceSnapshot.at("cutoff") == 30
                && !captured.deviceData.performanceSnapshot.contains("scatter-depth")
                && !captured.deviceData.performanceSnapshot.contains("scatter-type")
                && !captured.deviceData.performanceSnapshot.contains("env-mod-y")
                && !captured.deviceData.performanceSnapshot.contains("tuning")
                && captured.completeness == tb3::library::Completeness::Partial,
            "UX-001 CC replay: recovery-only controller values were captured into a preset");

    // 3. Same connection, other sound: the TB-3 sends no CC when a sound is selected. Values of the
    //    earlier sound (a knob turned there, a value the Load wrote) must not reach the received
    //    preset; Receive reads Cutoff, Resonance, Env Mod X and Accent from the active buffer.
    device.write({{0x10, 0x00, 0x0a, 0x00}}, {0x03, 0x00, 0x04, 0x02, 0x00, 0x06}); // sound A: 24, 33, 3
    device.write({{0x10, 0x00, 0x14, 0x0e}}, {0x04, 0x08});                         // Accent 36
    transport.injectForTesting(Bytes{0xb1, 74, 100}); // Cutoff turned on sound A
    transport.injectForTesting(Bytes{0xb1, 13, 50});  // ENV MOD pad Y on sound A
    transport.injectForTesting(Bytes{0xb1, 17, 60});  // EFFECT knob on sound A
    pump(1, {});
    device.write({{0x10, 0x00, 0x0a, 0x00}}, {0x01, 0x04, 0x07, 0x0b, 0x00, 0x00}); // sound B: 10, 61 (raw 123), 0
    device.write({{0x10, 0x00, 0x14, 0x0e}}, {0x0a, 0x00});                         // Accent 80
    MainComponentProbe::receiveButton(c).onClick();
    require(MainComponentProbe::receiveActive(c), "UX-001 CC replay: Receive did not start");
    pump(80, [&] { return !MainComponentProbe::receiveActive(c); });
    require(!MainComponentProbe::receiveActive(c) && MainComponentProbe::receivedUnsaved(c),
            "UX-001 CC replay: Receive did not finish");
    const auto before = files.searchReport("").entries.size();
    MainComponentProbe::clickSave(c);
    auto entries = files.searchReport("").entries;
    const auto received = std::find_if(entries.begin(), entries.end(), [&](const auto& e) {
        return e.patch.metadata.name == MainComponentProbe::patchName(c).getText().toStdString(); });
    require(entries.size() == before + 1 && received != entries.end(), "UX-001 CC replay: Save after Receive created no preset");
    const auto& performance = received->patch.deviceData.performanceSnapshot;
    require(performance == std::map<studio::core::ParameterId, int>({{"accent", 80}, {"cutoff", 10}, {"env-mod-x", 0}, {"resonance", 61}}),
            "UX-001 CC replay: the received preset carries controller values of the earlier sound:" + [&] {
                std::string text;
                for (const auto& [id, value] : performance) text += " " + id + "=" + std::to_string(value);
                return text;
            }());
    require(log.exportText(true).find("Receive controllers read from the active sound: accent=80 cutoff=10 env-mod-x=0 resonance=61")
                != std::string::npos,
            "UX-001 CC replay: controller read missing from the session log");

    engine.setPatchSendReleased(false);
    transport.close();
    for (const auto& entry : files.searchReport("").entries) std::filesystem::remove(entry.sourcePath);
    std::filesystem::remove_all(library / "Trash");
    std::cout << "PASS UX-001 controller overwrite replay (8/8 sent, 4/4 verified, Decay 127 kept, only CC 12/16/71/74, "
                 "recovery-only controller values not captured, Receive after a sound change reads the active controllers)\n";
}

void productAndDiagnosticsModes(const std::filesystem::path& dir) {
    const auto useDataDir = [](const std::filesystem::path& path) {
        std::filesystem::create_directories(path / "Library");
#ifdef _WIN32
        _putenv_s("TB3EDITOR_DATA_DIR", path.string().c_str());
#else
        setenv("TB3EDITOR_DATA_DIR", path.string().c_str(), 1);
#endif
    };
    const auto readText = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    };
    const auto normalDir = dir / "normal-mode";
    useDataDir(normalDir);
    {
        MainComponent c;
        require(!MainComponentProbe::diagnostics(c), "normal start enables diagnostics");
        MainComponentProbe::showDevice(c);
        for (const auto size : {juce::Rectangle<int>(0, 0, 1280, 760), juce::Rectangle<int>(0, 0, 900, 600),
                                juce::Rectangle<int>(0, 0, 720, 480)}) {
            c.setSize(size.getWidth(), size.getHeight());
            MainComponentProbe::setMonitor(c, true);
            MainComponentProbe::setExpert(c, true);
            MainComponentProbe::select(c, "cutoff");
            MainComponentProbe::tick(c);
            for (auto* component : std::vector<juce::Component*> {&MainComponentProbe::monitor(c), &MainComponentProbe::monitorToggle(c),
                                    &MainComponentProbe::expertMode(c), &MainComponentProbe::timeoutLabel(c),
                                    &MainComponentProbe::timeoutSlider(c), &MainComponentProbe::exportButton(c),
                                    &MainComponentProbe::exportStatusComponent(c), &MainComponentProbe::capability(c),
                                    &MainComponentProbe::testHost(c)}) {
                require(!component->isVisible() && component->getBounds().isEmpty(),
                        "normal mode leaves a diagnostic component visible or laid out");
            }
            for (const auto& [component, name] : {
                     std::pair {static_cast<juce::Component*>(&MainComponentProbe::inspectorPanel(c)), "Inspector"},
                     std::pair {static_cast<juce::Component*>(&MainComponentProbe::resendButton(c)), "Resend"},
                     std::pair {static_cast<juce::Component*>(&PatternLabProbe::release(MainComponentProbe::patternLabView(c))), "Release"},
                     std::pair {static_cast<juce::Component*>(&PatternLabProbe::reload(MainComponentProbe::patternLabView(c))), "Reload"},
                     std::pair {static_cast<juce::Component*>(&PatternLabProbe::probeRead(MainComponentProbe::patternLabView(c))), "Probe RQ1"},
                     std::pair {static_cast<juce::Component*>(&PatternLabProbe::probeWrite(MainComponentProbe::patternLabView(c))), "Probe DT1"}})
                require(!component->isVisible() && component->getBounds().isEmpty(),
                        "S2: normal mode leaves " + std::string(name) + " visible or reserves space: visible="
                            + std::to_string(component->isVisible()) + " bounds=" + component->getBounds().toString().toStdString());
            require(!MainComponentProbe::inspector(c).getText().contains("CC: 74"),
                    "normal mode exposes raw expert protocol details");
            require(!MainComponentProbe::inspector(c).getText().contains("Editor → Device:"),
                    "normal mode exposes endpoint capability diagnostics");
            require(MainComponentProbe::logo(c).getTooltip().isEmpty(),
                    "normal mode exposes the technical layout tooltip");
            require(MainComponentProbe::connectionTitle(c).getText() == "Device / Connection",
                    "normal Device title still advertises diagnostics");
            require(!MainComponentProbe::extendedPanel(c).showsDiagnosticStatus(),
                    "normal Extended Layer exposes capability diagnostics");
            for (auto* component : {static_cast<juce::Component*>(&MainComponentProbe::saveButton(c)),
                                    static_cast<juce::Component*>(&MainComponentProbe::receiveButton(c)),
                                    static_cast<juce::Component*>(&MainComponentProbe::liveEditButton(c)),
                                    static_cast<juce::Component*>(&MainComponentProbe::patternLabButton(c)),
                                    static_cast<juce::Component*>(&MainComponentProbe::readButton(c)),
                                    static_cast<juce::Component*>(&MainComponentProbe::stopButton(c)),
                                    static_cast<juce::Component*>(&MainComponentProbe::panicButton(c))})
                require(component->isVisible() && !component->getBounds().isEmpty(),
                        "normal mode removed a regular user function");
            require(MainComponentProbe::sendButton(c).isEnabled() == MainComponentProbe::engine(c).patchSendReleased(),
                    "normal mode does not follow the whole-patch send release");
            requireNoOverlap(c, "normal mode");
            requireNoOverlap(MainComponentProbe::devicePanel(c), "normal mode device");
        }
        for (const auto size : {std::pair {1280, 760}, std::pair {900, 600}, std::pair {720, 480}}) {
            for (int view = 0; view < 6; ++view) {
                c.setSize(size.first, size.second);
                if (view == 0) MainComponentProbe::showPerformance(c);
                if (view == 1) MainComponentProbe::showSound(c);
                if (view == 2) MainComponentProbe::showEffects(c);
                if (view == 3) MainComponentProbe::showLibrary(c);
                if (view == 4) MainComponentProbe::showDevice(c);
                if (view == 5) MainComponentProbe::showPatternLab(c);
                MainComponentProbe::tick(c);
                juce::Component* content = view == 3 ? static_cast<juce::Component*>(&MainComponentProbe::libraryPanel(c))
                    : view == 4 ? static_cast<juce::Component*>(&MainComponentProbe::deviceViewport(c))
                    : view == 5 ? static_cast<juce::Component*>(&MainComponentProbe::patternLabView(c))
                                : static_cast<juce::Component*>(&MainComponentProbe::viewport(c));
                require(content->isVisible() && content->getRight() == c.getWidth() - 10,
                        "S2: normal content does not use the released Inspector width");
                if (view == 1)
                    require(MainComponentProbe::extendedPanel(c).isVisible()
                                && !MainComponentProbe::extendedPanel(c).getBounds().isEmpty(),
                            "normal Sound view lost the Extended enable/safety panel");
                require(!MainComponentProbe::inspectorPanel(c).isVisible()
                            && MainComponentProbe::inspectorPanel(c).getBounds().isEmpty(),
                        "S2: normal Inspector is visible or laid out");
                requireNoOverlap(c, "S2 normal all views");
                if (view == 5) {
                    requireNoOverlap(MainComponentProbe::patternLabView(c), "S2 normal Pattern Lab");
                    std::vector<juce::TextButton*> buttons;
                    collect(MainComponentProbe::patternLabView(c), buttons);
                    require(std::none_of(buttons.begin(), buttons.end(), [](const auto* button) {
                                return button->isVisible() && button->getButtonText().containsIgnoreCase("Panic"); }),
                            "S2: Pattern Lab still has a local Panic button");
                    require(PatternLabProbe::directTransfer(MainComponentProbe::patternLabView(c)).isVisible()
                                && !PatternLabProbe::directTransfer(MainComponentProbe::patternLabView(c)).getBounds().isEmpty(),
                            "normal mode does not expose the released guided pattern transfer");
                }
            }
        }
        MainComponentProbe::showDevice(c);
        MainComponentProbe::clickLiveEdit(c);
        require(MainComponentProbe::liveEdit(c) && !MainComponentProbe::testHost(c).isEnabled(),
                "normal Live-Edit enables the development test host");
        MainComponentProbe::clickLiveEdit(c);
        auto& lab = MainComponentProbe::patternLab(c);
        auto& labView = MainComponentProbe::patternLabView(c);
        require(!lab.player().playing() && !lab.player().hardwarePlaybackReleased(),
                "S2: normal startup released or started playback automatically");
        I1Page page(lab);
        page.send("hello", i1Object({{"side", "web"}, {"maxVersion", 1}}));
        require(page.send("savePattern", i1Object({{"pattern", i1Dto(23)}}))["ok"].equals(true), "S2: normal save failed");
        MainComponentProbe::showPatternLab(c);
        std::atomic<int> bytes {0};
        require(MainComponentProbe::transport(c).openWithSendFunctionForTesting(
                    [&](const std::vector<std::uint8_t>& message) { bytes += static_cast<int>(message.size()); }),
                "S2: normal fake transport did not open");
        PatternLabProbe::refresh(labView);
        require(!PatternLabProbe::play(labView).isEnabled(), "S2: normal Play enabled without confirmed TB-3");
        PatternLabProbe::play(labView).onClick();
        require(!lab.player().playing() && !lab.player().hardwarePlaybackReleased() && bytes == 0,
                "S2: normal Play without identity started playback or sent bytes");
        const std::vector<std::uint8_t> identity {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xf7};
        MainComponentProbe::transport(c).injectForTesting(identity);
        MainComponentProbe::tick(c);
        PatternLabProbe::refresh(labView);
        require(PatternLabProbe::play(labView).isEnabled(), "S2: normal Play still needs a separate release");
        PatternLabProbe::play(labView).onClick();
        require(lab.player().playing() && lab.player().hardwarePlaybackReleased(),
                "S2: conscious normal Play did not start action-scoped playback");
        MainComponentProbe::showSound(c);
        MainComponentProbe::tick(c);
        MainComponentProbe::clickStop(c);
        require(!lab.player().playing() && !lab.player().hardwarePlaybackReleased()
                    && MainComponentProbe::stopButton(c).getButtonText() == (MainComponentProbe::mini(c) ? "GO" : "Start"),
                "S2: global Stop did not synchronise normal transport and revoke its action release");
        MainComponentProbe::showPatternLab(c);
        PatternLabProbe::refresh(labView);
        PatternLabProbe::play(labView).onClick();
        require(lab.player().playing(), "S2: second conscious normal Play did not start playback");
        PatternLabProbe::stop(labView).onClick();
        MainComponentProbe::tick(c);
        require(!lab.player().playing() && MainComponentProbe::stopButton(c).getButtonText() == (MainComponentProbe::mini(c) ? "GO" : "Start"),
                "S2: local and global transport state are not synchronised");
        (void)MainComponentProbe::transport(c).flush();
        lab.detachView(page.id);
        MainComponentProbe::transport(c).close();
        MainComponentProbe::showDevice(c);
        MainComponentProbe::log(c).add({studio::core::Clock::now(), studio::diagnostics::Direction::System, {},
                                       "normal mode must not write this log", std::nullopt});
        MainComponentProbe::exportDiagnostics(c);
        for (int i = 0; i < 12; ++i) MainComponentProbe::tick(c);
        require(!std::filesystem::exists(normalDir / "session-log.txt"), "normal mode wrote a session log");
    }
    require(!std::filesystem::exists(normalDir / "session-log.txt"), "normal shutdown wrote a session log");
    std::cout << "PASS normal mode hides development/diagnostics UI, keeps user functions and send lock, writes no log\n";

    const auto diagnosticsDir = dir / "diagnostics-mode";
    useDataDir(diagnosticsDir);
    {
        MainComponent c(true);
        require(MainComponentProbe::diagnostics(c), "diagnostics constructor flag ignored");
        c.setSize(1280, 760);
        MainComponentProbe::showDevice(c);
        MainComponentProbe::setMonitor(c, true);
        MainComponentProbe::tick(c);
        for (auto* component : std::vector<juce::Component*> {&MainComponentProbe::monitor(c), &MainComponentProbe::monitorToggle(c),
                                &MainComponentProbe::expertMode(c), &MainComponentProbe::timeoutLabel(c),
                                &MainComponentProbe::timeoutSlider(c), &MainComponentProbe::exportButton(c),
                                &MainComponentProbe::exportStatusComponent(c), &MainComponentProbe::capability(c),
                                &MainComponentProbe::testHost(c)})
            require(component->isVisible() && !component->getBounds().isEmpty(),
                    "diagnostics mode lost an existing diagnostic component");
        for (auto* component : {static_cast<juce::Component*>(&MainComponentProbe::inspectorPanel(c)),
                                static_cast<juce::Component*>(&MainComponentProbe::inspector(c)),
                                static_cast<juce::Component*>(&MainComponentProbe::resendButton(c))})
            require(component->isVisible() && !component->getBounds().isEmpty(),
                    "S2: diagnostics mode lost the complete Inspector");
        MainComponentProbe::showPatternLab(c);
        require(PatternLabProbe::release(MainComponentProbe::patternLabView(c)).isVisible()
                    && !PatternLabProbe::release(MainComponentProbe::patternLabView(c)).getBounds().isEmpty()
                    && PatternLabProbe::reload(MainComponentProbe::patternLabView(c)).isVisible()
                    && !PatternLabProbe::reload(MainComponentProbe::patternLabView(c)).getBounds().isEmpty(),
                "S2: diagnostics mode lost explicit playback release or view reload");
        PatternLabProbe::refresh(MainComponentProbe::patternLabView(c));
        require(!PatternLabProbe::play(MainComponentProbe::patternLabView(c)).isEnabled(),
                "S2: diagnostics Play no longer requires explicit release and identity");
        MainComponentProbe::showDevice(c);
        require(MainComponentProbe::logo(c).getTooltip().contains("Layout:"),
                "diagnostics mode lost the layout tooltip");
        require(MainComponentProbe::extendedPanel(c).showsDiagnosticStatus(),
                "diagnostics mode lost the Extended capability status");
        MainComponentProbe::select(c, "cutoff");
        require(MainComponentProbe::inspector(c).getText().contains("Editor → Device:"),
                "diagnostics mode lost endpoint capability details");
        MainComponentProbe::clickLiveEdit(c);
        require(MainComponentProbe::testHost(c).isEnabled(), "diagnostics Live-Edit does not enable the test host");
        MainComponentProbe::clickLiveEdit(c);
        require(MainComponentProbe::sendButton(c).isEnabled() == MainComponentProbe::engine(c).patchSendReleased(),
                "diagnostics mode does not follow the whole-patch send release");
        requireNoOverlap(c, "diagnostics mode");
        requireNoOverlap(MainComponentProbe::devicePanel(c), "diagnostics mode device");

        MainComponentProbe::log(c).add({studio::core::Clock::now(), studio::diagnostics::Direction::Output,
                                       {0x91, 36, 64}, "automatic idle log marker", std::nullopt});
        for (int i = 0; i < 10; ++i) MainComponentProbe::tick(c);
        const auto idle = readText(diagnosticsDir / "session-log.txt");
        require(idle.find("automatic idle log marker") != std::string::npos
                    && idle.find("raw=[91 24 40]") != std::string::npos,
                "diagnostics idle logging did not write the full raw event");
        // Hardware acceptance 12.12.2026: the export dialog cut the folder path off. It now hands over the
        // complete folder (shown in a read-only, copyable field) and offers to copy it or open the folder.
        bool exportOk = false;
        juce::File exportFolder;
        MainComponentProbe::setExportResult(c, [&](bool ok, const juce::File& folder, const juce::String&) {
            exportOk = ok;
            exportFolder = folder;
        });
        MainComponentProbe::exportDiagnostics(c);
        require(exportOk && exportFolder == juce::File(diagnosticsDir.wstring().c_str())
                    && exportFolder.getChildFile("session-log.txt").existsAsFile()
                    && MainComponentProbe::exportStatus(c).getTooltip() == exportFolder.getFullPathName(),
                "export dialog did not receive the complete export folder: " + exportFolder.getFullPathName().toStdString());
        MainComponentProbe::exportDialogAction(2, exportFolder);
        require(juce::SystemClipboard::getTextFromClipboard() == exportFolder.getFullPathName(),
                "\"Pfad kopieren\" did not copy the complete export folder");
        std::cout << "PASS diagnostics export names the complete folder, copyable to the clipboard\n";
        MainComponentProbe::log(c).add({studio::core::Clock::now(), studio::diagnostics::Direction::Output,
                                       {0x81, 36, 0}, "shutdown MIDI log marker", std::nullopt});
    }
    const auto shutdown = readText(diagnosticsDir / "session-log.txt");
    require(shutdown.find("automatic idle log marker") != std::string::npos
                && shutdown.find("shutdown MIDI log marker") != std::string::npos
                && shutdown.find("raw=[81 24 00]") != std::string::npos,
            "regular shutdown lost the final MIDI log event");
    std::cout << "PASS diagnostics mode restores tools, writes raw logs while idle and flushes on shutdown\n";

    useDataDir(normalDir);
    MainComponent restarted;
    require(!MainComponentProbe::diagnostics(restarted), "diagnostics mode persisted into a later process/component");
    useDataDir(dir);
}

// UX-007: clock source and port survive a restart; a missing port is named, nothing starts.
void ux007ClockSettingsRestoreWithoutStart(const std::filesystem::path& dir) {
    using ClockSource = tb3::patternlab::Controller::ClockSource;
    const juce::File file(juce::String((dir / "clock-source.json").wstring().c_str()));
    require(file.replaceWithText("{\"source\":\"external\",\"portId\":\"ux007-missing\",\"portName\":\"UX007 Missing Port\"}"),
            "settings not written");
    {
        MainComponent c(false);
        auto& lab = MainComponentProbe::patternLab(c);
        require(MainComponentProbe::clockSource(c).getSelectedId() == 2 && lab.clockSource() == ClockSource::External,
                "external clock source not restored");
        require(!lab.playing() && !lab.externalArmed() && !lab.externalRelaying(), "restore started or armed playback");
        require(MainComponentProbe::clockStatus(c).getText().contains("UX007 Missing Port"), "missing port not named");
        MainComponentProbe::clockSource(c).setSelectedId(1, juce::sendNotificationSync);
        require(lab.clockSource() == ClockSource::Internal, "source not switched back");
    }
    const auto saved = juce::JSON::parse(file.loadFileAsString());
    require(saved.getProperty("source", "").toString() == "internal"
                && saved.getProperty("portName", "").toString() == "UX007 Missing Port",
            "choice not saved");
    file.deleteFile();
    std::cout << "PASS UX-007 clock source and port are restored without any start" << std::endl;
}

// F-01: Windows re-enumerates the clock device (or the TB-3) under an unchanged identifier. The old
// handle stays "open" but is dead. Reception must return without a new port choice, and without
// arming, starting or sending anything.
void ux007F01ClockInputRecovers(const std::filesystem::path& dir) {
    using namespace std::chrono_literals;
    using Ports = std::vector<studio::midi::MidiPort>;
    const juce::File file(juce::String((dir / "clock-source.json").wstring().c_str()));
    require(file.replaceWithText("{\"source\":\"external\",\"portId\":\"f01-mx1\",\"portName\":\"F01 MX-1\"}"), "settings not written");
    {
        MainComponent c(true);
        auto& lab = MainComponentProbe::patternLab(c);
        auto& port = MainComponentProbe::clockPort(c);
        auto& transport = MainComponentProbe::transport(c);
        std::vector<std::vector<std::uint8_t>> output;
        require(transport.openWithSendFunctionForTesting([&](const std::vector<std::uint8_t>& message) { output.push_back(message); }),
                "F-01: fake output did not open");
        const std::vector<std::uint8_t> identity {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xf7};
        transport.injectForTesting(identity);
        require(transport.flush(), "F-01: setup did not flush");
        output.clear();

        int opens = 0;
        bool alive = false; // whether the current handle delivers; a re-enumeration kills it
        bool openable = true;
        port.setOpenForTesting([&](const std::string& id) {
            require(id == "f01-mx1", "F-01: wrong port opened");
            ++opens;
            alive = openable;
            return openable;
        });
        const Ports both {{"f01-tb3", "F01 TB-3", true, false}, {"f01-mx1", "F01 MX-1", true, false}};
        const Ports onlyTb3 {both[0]};
        const Ports onlyMx1 {both[1]};
        const auto t0 = std::chrono::steady_clock::now();
        int ms = 0;
        // Runs the 500 ms supervision; the master sends F8 every 20 ms when clocking.
        const auto run = [&](const Ports& ports, int duration, bool clocking) {
            const std::vector<std::uint8_t> f8 {0xf8};
            for (const int end = ms + duration; ms < end; ms += 20) {
                if (clocking && alive) port.injectForTesting(f8, t0 + std::chrono::milliseconds(ms));
                if (ms % 500 == 0) MainComponentProbe::superviseClock(c, ports, t0 + std::chrono::milliseconds(ms), ms);
            }
        };
        const auto receiving = [&] {
            return port.isOpen() && lab.externalClock().snapshot(t0 + std::chrono::milliseconds(ms)).signal;
        };

        run(both, 3000, true);
        require(opens == 1 && receiving(), "F-01: chosen clock input not opened or disturbed while delivering: " + std::to_string(opens));

        // TB-3 unplugged for 5 s and back while the clock keeps arriving: the healthy input stays untouched.
        run(onlyMx1, 5000, true);
        run(both, 5000, true);
        require(opens == 1 && receiving(), "F-01: healthy clock input was reopened by the TB-3 reconnect");

        // Same, but the clock handle dies with it although its port never left the list.
        alive = false;
        run(onlyMx1, 5000, true);
        run(both, 3000, true);
        require(receiving(), "F-01: clock input stayed dead after the TB-3 reconnect");

        // The clock device itself disappears and returns under the same identifier.
        alive = false;
        run(onlyTb3, 5000, true);
        require(!port.isOpen() && MainComponentProbe::clockStatus(c).getText().contains("F01 MX-1"), "F-01: lost port not closed or not named");
        openable = false; // still settling: the first attempts fail
        run(both, 3000, true);
        require(!port.isOpen(), "F-01: failed open reported as open");
        openable = true;
        run(both, 3000, true);
        require(receiving(), "F-01: clock input not restored after its device returned");
        require(!MainComponentProbe::clockStatus(c).getText().contains("nicht"), "F-01: stale error note after recovery");

        // An idle master is checked once, not reopened again and again (that could swallow its Start).
        const int before = opens;
        run(both, 20000, false);
        require(opens == before + 1, "F-01: idle input reopened " + std::to_string(opens - before) + " times");

        require(!lab.playing() && !lab.externalArmed() && !lab.externalRelaying(), "F-01: recovery armed or started playback");
        require(transport.flush() && output.empty(), "F-01: recovery sent MIDI to the TB-3");

        MainComponentProbe::clockSource(c).setSelectedId(1, juce::sendNotificationSync);
        const int internal = opens;
        run(both, 5000, true);
        require(opens == internal && !port.isOpen(), "F-01: input opened although the source is internal");
        transport.close();
    }
    file.deleteFile();
    std::cout << "PASS UX-007 F-01 clock input recovers after re-enumeration; nothing armed, started or sent" << std::endl;
}

} // namespace

// UX-007 real-port check (manual, not part of the test run): receives on a real Windows MIDI
// input through the production ClockInputPort/ExternalClock for some seconds. Input only.
int clockPortCheck(const juce::String& name, int seconds) {
    juce::ScopedJuceInitialiser_GUI juce;
    tb3::pattern::ExternalClock clock;
    std::mutex mutex;
    std::vector<tb3::pattern::ExternalClock::Clock::time_point> stamps;
    ClockInputPort port(
        [&](std::span<const std::uint8_t> message, tb3::pattern::ExternalClock::Clock::time_point at) {
            clock.onMessage(message, at);
            if (message.size() == 1 && message[0] == 0xf8) {
                std::lock_guard lock(mutex);
                stamps.push_back(at);
            }
        },
        [] {});
    for (const auto& device : juce::MidiInput::getAvailableDevices()) {
        if (device.name != name) continue;
        if (!port.open(device.identifier.toStdString())) {
            std::cerr << "FAIL port busy: " << name << std::endl;
            return 1;
        }
        std::this_thread::sleep_for(std::chrono::seconds(seconds));
        const auto snap = clock.snapshot(tb3::pattern::ExternalClock::Clock::now());
        port.close();
        // F-01: the recovery path on a real port, close and open again under the same identifier.
        const bool reopened = port.open(device.identifier.toStdString());
        std::this_thread::sleep_for(std::chrono::seconds(1));
        const auto again = clock.snapshot(tb3::pattern::ExternalClock::Clock::now());
        port.close();
        std::cout << "reopened=" << reopened << " F8 after reopening=" << again.clocks - snap.clocks << std::endl;
        std::lock_guard lock(mutex);
        double low = 1e9, high = 0.0;
        for (std::size_t i = 1; i < stamps.size(); ++i) {
            const double ms = std::chrono::duration<double, std::milli>(stamps[i] - stamps[i - 1]).count();
            low = std::min(low, ms);
            high = std::max(high, ms);
        }
        std::cout << "port " << name << ": F8=" << snap.clocks << " start=" << snap.startCount << " stop=" << snap.stopCount
                  << " signal=" << snap.signal << " bpm=" << snap.bpm << " interval ms min=" << (stamps.size() > 1 ? low : 0.0)
                  << " max=" << high << std::endl;
        return snap.clocks > 0 && again.clocks > snap.clocks ? 0 : 1;
    }
    std::cerr << "FAIL port not present: " << name << std::endl;
    return 1;
}

int main(int argc, char** argv) {
    std::cout.setf(std::ios::unitbuf);
    if (argc == 4 && juce::String(argv[1]) == "--clock-port")
        return clockPortCheck(juce::String::fromUTF8(argv[2]), juce::String(argv[3]).getIntValue());
    std::filesystem::path dir;
    try {
        dir = isolatedDataDir();
        juce::ScopedJuceInitialiser_GUI juce;
        {
            MainComponent component(true);
            ac01StartWithoutDevice(component);
            ac15EveryValueControlHasTrustLine(component);
            ac13LayoutsWithoutOverlap(component);
            g2LayoutsShowReadableTextInEveryView(component);
            g2EveryParameterNameFitsTheNarrowestControl(component);
            g2ReadAbortNoticeEndsWhenTheReconnectHasRead(component);
            g2ExtendedParametersLiveInTheSoundView(component);
            g2SendIsLocked(component);
            ac03Ac04InspectorTimeSourceAndReplacement(component);
            ac11StandardModeHidesProtocolTerms(component);
            f10ReconnectSheetIsLaidOutWhenShown(component);
            ac04ReplacementBlinksAmberFor600ms(component);
            ac12ExtendedOffHasNoViolet(component);
            s3DefectivePatchFileIsReported(component, dir);
            r08PartialLoadLeavesNoDirtyDot(component);
            f12ControlTypesFollowThePresentation(component);
            i1PatternLabTabLayoutAndFallback(component);
            ux006SaveAsConfirmsFinalNormalizedPath(component);
            i1PlaybackLockedIsZeroBytes(component);
            i1TabSwitchKeepsOneListener(component);
            s1GlobalTransportAndDiagnosticsDuringPlayback(component);
            u2FixHardwareStartIsNotReportedAsConfirmed(component);
            u2FixGlobalSelectionFollowsCandidateRemoval(component);
        }
        {
            MainComponent fresh(true); // A1-D1: a new start is in View mode, whatever the last session did
            a1d1ViewAndLiveEditAreSeparate(fresh);
            u1KnobPrecisionHasNoThresholdOrFineModeJumps(fresh);
            u1SoundPairsKeepSwitchAndLevelIndependent(fresh);
            u1EffectsStayGroupedAndHideOnlyUnusedSlots(fresh);
            bug001TremoloLevelExplainsReadbackMismatch(fresh);
        }
        ux009EffectAssignmentOnPerformance();
        ux007ClockSettingsRestoreWithoutStart(dir);
        ux007F01ClockInputRecovers(dir);
        g23ReadValuesShowTurquoiseTrustLine(dir);
        h2FileChangesOnlyEfx1AndNoController(dir);
        o6MiniLayoutSavesAndOffersReceive(dir);
        i1CloseAndReopenRestoresPattern(dir);
        g2SaveThenLoadLocallyThroughTheUi(dir);
        ux001ux002PresetWorkflow(dir);
        ux001HardwareAcceptanceReplay(dir);
        ux001ControllerOverwriteReplay(dir);
        productAndDiagnosticsModes(dir);
        require(std::filesystem::exists(dir / "Library" / "working-state.tb3recovery"),
                "shutdown autosave did not go to the isolated data folder");
        std::filesystem::remove_all(dir);
        std::cout << "PASS MainComponent tests\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        if (!dir.empty()) std::filesystem::remove_all(dir);
        return 1;
    }
}
