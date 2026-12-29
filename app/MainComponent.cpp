#include "MainComponent.h"
#include "ParameterEdit.h"
#include "ReadAllFeedback.h"
#include "StandardView.h"
#include "DeviceChip.h"
#include "SendFeedback.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <cstdlib>
#include <ctime>

namespace {
constexpr auto background = 0xff111313;
constexpr auto panel = 0xff1a1d1d;
constexpr auto panelRaised = 0xff232727;
constexpr auto text = 0xffe5e8e7;
constexpr auto textMuted = 0xff8f9896;
constexpr auto productAccent = 0xff55f06f;
constexpr auto observed = 0xff67d9e8;
constexpr auto written = 0xffd6dcda;
constexpr auto assumed = 0xff747c7a;
constexpr auto unknown = 0xff454b49;
constexpr auto conflict = 0xffffb454;
constexpr auto hardError = 0xffff6262;
constexpr auto extendedViolet = 0xffa970ff;
constexpr auto extendedPanel = 0xff241b31;

juce::Colour statusColour(const studio::core::Confidence confidence, bool hasConflict) {
    if (hasConflict) return juce::Colour(conflict);
    switch (confidence) {
        case studio::core::Confidence::Observed: return juce::Colour(observed);
        case studio::core::Confidence::Written: return juce::Colour(written);
        case studio::core::Confidence::Assumed: return juce::Colour(assumed);
        case studio::core::Confidence::Unknown: return juce::Colour(unknown);
    }
    return juce::Colour(unknown);
}

bool dashed(studio::core::Confidence confidence) {
    return confidence == studio::core::Confidence::Assumed || confidence == studio::core::Confidence::Unknown;
}

#ifndef TB3_SOURCE_COMMIT
#define TB3_SOURCE_COMMIT "unknown"
#endif

// R2 F13/F14: version plus the source commit seen at configure time.
std::string tb3SourceBuildId() {
    return std::string("TB-3 Standalone Editor ") + JUCE_APPLICATION_VERSION_STRING + " @ " + TB3_SOURCE_COMMIT
#ifdef NDEBUG
           + " (Release)";
#else
           + " (Debug)";
#endif
}
}

void TrustLine::setState(studio::core::Confidence confidence, bool conflictState) {
    confidence_ = confidence;
    conflict_ = conflictState;
    repaint();
}

void TrustLine::startBlink(double nowMs) {
    blinkStartMs_ = nowMs;
    startTimerHz(30);
    repaint();
}

bool TrustLine::blinking(double nowMs) const {
    return blinkStartMs_ >= 0.0 && nowMs >= blinkStartMs_ && nowMs - blinkStartMs_ < blinkDurationMs;
}

juce::Colour TrustLine::displayedColour(double nowMs) const {
    if (blinking(nowMs)) {
        const auto phase = static_cast<int>((nowMs - blinkStartMs_) / blinkPhaseMs);
        return juce::Colour(conflict).withAlpha(phase % 2 == 0 ? 1.0f : 0.15f);
    }
    return statusColour(confidence_, conflict_);
}

void TrustLine::timerCallback() {
    repaint();
    if (!blinking(juce::Time::getMillisecondCounterHiRes())) stopTimer();
}

void ConflictBlink::update(TrustLine& line, const studio::core::ParameterState& state, double nowMs) {
    // AC04: each device-wins replacement (a new conflict change) blinks once.
    if (state.conflict && state.lastChangedAt != seen) {
        seen = state.lastChangedAt;
        line.startBlink(nowMs);
    }
}

void TrustLine::paint(juce::Graphics& graphics) {
    const auto nowMs = juce::Time::getMillisecondCounterHiRes();
    graphics.setColour(displayedColour(nowMs));
    const juce::Line<float> line(1.0f, getHeight() * 0.5f, static_cast<float>(getWidth() - 1), getHeight() * 0.5f);
    if (blinking(nowMs)) {
        graphics.drawLine(line, 3.0f);
    } else if (dashed(confidence_)) {
        const float dash[] {4.0f, 3.0f};
        graphics.drawDashedLine(line, dash, 2, 2.0f);
    } else {
        graphics.drawLine(line, 2.0f);
    }
}

ParameterControl::ParameterControl(const tb3::protocol::ParameterDefinition& definition,
                                   tb3::engine::Tb3Engine& engine,
                                   tb3::automation::HostParameterApi& hostParameters,
                                   studio::core::StateStore& state,
                                   SelectionCallback selection,
                                   EditGate editGate,
                                   tb3::protocol::ControlType controlType,
                                   const tb3::protocol::ParameterDefinition* pairedSwitch)
    : definition_(definition), pairedSwitch_(pairedSwitch), controlType_(controlType), engine_(engine), hostParameters_(hostParameters),
      state_(state), selection_(std::move(selection)), editGate_(std::move(editGate)) {
    displayName_ = definition_.technicalName;
    currentMin_ = definition_.liveEndpoint ? definition_.liveEndpoint->minimum : definition_.rawMin;
    currentMax_ = definition_.liveEndpoint ? definition_.liveEndpoint->maximum : definition_.rawMax;
    addAndMakeVisible(trustLine_);
    if (pairedSwitch_ != nullptr) addAndMakeVisible(pairedTrustLine_);
    setTooltip(definition_.technicalName + ": Kein Wert bekannt");
}

void ParameterControl::refresh() { refresh(juce::Time::getMillisecondCounterHiRes()); }

void ParameterControl::refresh(double nowMs) {
    const auto current = state_.get(definition_.id);
    blink_.update(trustLine_, current, nowMs);
    outsideReference_ = current.outsideReference;
    value_ = current.workingValue;
    confidence_ = current.confidence;
    conflict_ = current.conflict;
    automationActive_ = hostParameters_.isLogicalParameterAutomated(definition_.id);
    const auto view = tb3::ui::slotView(engine_, state_, definition_);
    displayName_ = view.name;
    displayedValue_ = value_ ? std::to_string(*value_) : "\xE2\x80\x93";
    currentMin_ = view.minimum;
    currentMax_ = view.maximum;
    usable_ = view.usable;
    valueVisible_ = !view.unused;
    trustLine_.setState(confidence_, conflict_);

    if (definition_.id == "efx1-type" || definition_.id == "efx2-type") {
        const auto block = definition_.id == "efx1-type" ? tb3::protocol::BlockId::Efx1 : tb3::protocol::BlockId::Efx2;
        if (value_) {
            const auto* name = engine_.registry().effectTypeName(block, *value_);
            displayedValue_ = name != nullptr ? *name : "Unknown type";
        }
    }

    const auto statusFor = [](studio::core::Confidence value) -> std::string {
        switch (value) {
            case studio::core::Confidence::Observed: return "Vom Gerät gelesen";
            case studio::core::Confidence::Written: return "Von der Software gesetzt";
            case studio::core::Confidence::Assumed: return "Noch nicht verifiziert";
            case studio::core::Confidence::Unknown: return "Kein Wert bekannt";
        }
        return "Kein Wert bekannt";
    };
    std::string status = statusFor(confidence_);
    if (current.conflict && current.intendedValue && current.observedDeviceValue) {
        status += " — Änderung nicht bestätigt (gewünscht " + std::to_string(*current.intendedValue)
            + ", Gerät meldet " + std::to_string(*current.observedDeviceValue) + ")";
    }
    const bool outboundEnabled = engine_.canUserSet(definition_.id);
    if (!outboundEnabled) status += " — nur Gerätebeobachtung; Output nicht bestätigt";
    if (automationActive_) status += " — Host-Automation aktiv";
    if (outsideReference_) status += " — nicht im geladenen Patch (keine Referenz)";
    if (definition_.id == "extended-vcf-cutoff" || definition_.id == "extended-vcf-resonance")
        status += " — im Patch gespeicherter Wert, nicht der Live-Regler aus Performance";
    if (!lastRejection_.empty()) status += " — " + lastRejection_;
    const bool live = editGate_ && editGate_();
    if (!live) status += " — Betrachten: Klick wählt nur aus (zum Ändern Live-Edit einschalten)";

    if (pairedSwitch_ != nullptr) {
        const auto paired = state_.get(pairedSwitch_->id);
        pairedBlink_.update(pairedTrustLine_, paired, nowMs);
        pairedValue_ = paired.workingValue;
        pairedConfidence_ = paired.confidence;
        pairedConflict_ = paired.conflict;
        pairedTrustLine_.setState(pairedConfidence_, pairedConflict_);
        displayName_ = pairedSwitch_->technicalName;
        if (displayName_.ends_with(" Switch")) displayName_.resize(displayName_.size() - 7);
        status += "\n" + pairedSwitch_->technicalName + ": "
            + (pairedValue_ ? (*pairedValue_ != 0 ? "ON" : "OFF") : "–") + ", " + statusFor(pairedConfidence_);
        setEnabled((usable_ && outboundEnabled) || engine_.canUserSet(pairedSwitch_->id));
    } else {
        setEnabled(usable_ && outboundEnabled);
    }
    setTooltip(displayName_ + ": " + status);
    setMouseCursor(!live ? juce::MouseCursor::NormalCursor
                         : controlType_ == tb3::protocol::ControlType::Knob ? juce::MouseCursor::DraggingHandCursor
                                                                            : juce::MouseCursor::PointingHandCursor);
    repaint();
}

void ParameterControl::paint(juce::Graphics& graphics) {
    auto area = getLocalBounds().toFloat().reduced(3.0f);
    const bool extended = definition_.protocol != studio::core::ProtocolClass::Official;
    graphics.setColour(juce::Colour(extended ? extendedPanel : panelRaised));
    graphics.fillRoundedRectangle(area, 7.0f);
    graphics.setColour(juce::Colour(extended ? extendedViolet : 0xff313736));
    graphics.drawRoundedRectangle(area, 7.0f, 1.0f);

    if (extended) {
        // G2 6.6: the Extended mark sits in the free bottom-left corner. As a chip in the
        // top row it pushed the name down onto the knob.
        graphics.setColour(juce::Colour(extendedViolet));
        graphics.fillRoundedRectangle(8.0f, 83.0f, 26.0f, 13.0f, 4.0f);
        graphics.setColour(juce::Colour(0xff160e20));
        graphics.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
        graphics.drawText("EXT", 8, 83, 26, 13, juce::Justification::centred);
    }

    // G2 6.2: the name keeps its own band above the control (knob arc starts at y = 31),
    // on up to two lines instead of one squeezed or cut line.
    graphics.setColour(juce::Colour(textMuted));
    graphics.setFont(nameFontHeight);
    graphics.drawFittedText(displayName_, nameInset, 2, getWidth() - 2 * nameInset, 28,
                            juce::Justification::centred, 2, nameMinimumScale);
    if (automationActive_) {
        graphics.setColour(juce::Colour(productAccent));
        graphics.fillEllipse(static_cast<float>(getWidth() - 14), 10.0f, 6.0f, 6.0f);
    }
    if (outsideReference_) {
        // AC5/R08: not part of the loaded patch: hollow marker, no dirty dot.
        graphics.setColour(juce::Colour(textMuted));
        graphics.drawEllipse(8.0f, 10.0f, 6.0f, 6.0f, 1.0f);
    }
    switch (controlType_) {
        case tb3::protocol::ControlType::Toggle: paintToggle(graphics); break;
        case tb3::protocol::ControlType::Segments: paintSegments(graphics); break;
        case tb3::protocol::ControlType::Knob:
        case tb3::protocol::ControlType::XYAxis:
            paintKnob(graphics);
            if (pairedSwitch_ != nullptr) paintPairedSwitch(graphics);
            break;
    }
}

void ParameterControl::paintToggle(juce::Graphics& graphics) {
    const bool known = value_.has_value();
    const bool on = known && *value_ > (currentMin_ + currentMax_) / 2;
    const auto pill = juce::Rectangle<float>(getWidth() * 0.5f - 22.0f, 42.0f, 44.0f, 22.0f);
    graphics.setColour(juce::Colour(on ? productAccent : 0xff39403e).withAlpha(known ? 1.0f : 0.5f));
    graphics.fillRoundedRectangle(pill, 11.0f);
    if (known) {
        graphics.setColour(juce::Colour(text));
        graphics.fillEllipse(on ? pill.getRight() - 20.0f : pill.getX() + 2.0f, pill.getY() + 2.0f, 18.0f, 18.0f);
    }
    graphics.setFont(juce::Font(juce::FontOptions(14.0f).withName("Consolas")));
    graphics.setColour(known ? juce::Colour(text) : juce::Colour(textMuted));
    graphics.drawText(known ? juce::String(on ? "ON" : "OFF") : juce::String::charToString(0x2013),
                      8, 80, getWidth() - 16, 18, juce::Justification::centred);
}

juce::Rectangle<int> ParameterControl::segmentStrip() const { return {10, 38, getWidth() - 20, 30}; }

void ParameterControl::paintSegments(juce::Graphics& graphics) {
    const auto strip = segmentStrip();
    graphics.setColour(juce::Colour(0xff303634));
    graphics.fillRoundedRectangle(strip.toFloat(), 4.0f);
    graphics.setColour(juce::Colour(textMuted));
    graphics.setFont(14.0f);
    graphics.drawText(juce::String::charToString(0x25C0), strip.withWidth(18), juce::Justification::centred);
    graphics.drawText(juce::String::charToString(0x25B6), strip.withTrimmedLeft(strip.getWidth() - 18),
                      juce::Justification::centred);
    const bool effectType = definition_.id == "efx1-type" || definition_.id == "efx2-type";
    graphics.setFont(juce::Font(juce::FontOptions(effectType ? 12.0f : 14.0f).withName("Consolas")));
    graphics.setColour(value_ ? juce::Colour(text) : juce::Colour(textMuted));
    auto textArea = strip.reduced(18, 0);
    graphics.drawFittedText(juce::String::fromUTF8(displayedValue_.c_str()),
                            effectType ? textArea.withHeight(18) : textArea,
                            juce::Justification::centred, 1, 0.75f);
    if (effectType && value_) {
        graphics.setFont(juce::Font(juce::FontOptions(9.0f).withName("Consolas")));
        graphics.setColour(juce::Colour(textMuted));
        graphics.drawText(juce::String(*value_) + " / " + juce::String(currentMax_),
                          textArea.withTrimmedTop(17), juce::Justification::centred);
    }
    const int count = currentMax_ - currentMin_ + 1;
    if (count > 1 && count <= 16) {
        const float cell = static_cast<float>(strip.getWidth()) / static_cast<float>(count);
        for (int i = 0; i < count; ++i) {
            const bool current = value_ && *value_ - currentMin_ == i;
            graphics.setColour(juce::Colour(current ? productAccent : 0xff39403e));
            graphics.fillRect(static_cast<float>(strip.getX()) + static_cast<float>(i) * cell + 1.0f, 76.0f,
                              cell - 2.0f, 5.0f);
        }
    }
}

void ParameterControl::paintKnob(juce::Graphics& graphics) {
    const auto centre = juce::Point<float>(getWidth() * 0.5f, 55.0f);
    const float radius = 25.0f;
    const float start = juce::MathConstants<float>::pi * 0.75f;
    const float end = juce::MathConstants<float>::pi * 2.25f;
    juce::Path arc;
    arc.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, start, end, true);
    graphics.setColour(juce::Colour(0xff39403e));
    graphics.strokePath(arc, juce::PathStrokeType(4.0f));

    if (value_) {
        const float normalized = juce::jlimit(0.0f, 1.0f, static_cast<float>(*value_ - currentMin_) /
                                 static_cast<float>(std::max(1, currentMax_ - currentMin_)));
        juce::Path valueArc;
        valueArc.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, start, start + normalized * (end - start), true);
        graphics.setColour(juce::Colour(productAccent));
        graphics.strokePath(valueArc, juce::PathStrokeType(4.0f));
        if (pairedSwitch_ == nullptr) {
            const float angle = start + normalized * (end - start);
            const auto direction = juce::Point<float>(std::sin(angle), -std::cos(angle));
            graphics.setColour(juce::Colour(text));
            graphics.drawLine(juce::Line<float>(centre + direction * 14.5f, centre + direction * 18.5f), 2.0f);
        }
    }

    juce::ColourGradient metal {juce::Colour(0xffc5cdcb), centre.x - 15.0f, centre.y - 18.0f,
                                juce::Colour(0xff4c5654), centre.x + 16.0f, centre.y + 19.0f, false};
    metal.addColour(0.42, juce::Colour(0xff697371));
    metal.addColour(0.72, juce::Colour(0xffa6afad));
    graphics.setGradientFill(metal);
    graphics.fillEllipse(centre.x - 20.5f, centre.y - 20.5f, 41.0f, 41.0f);
    graphics.setColour(juce::Colour(0xff101414));
    graphics.drawEllipse(centre.x - 20.5f, centre.y - 20.5f, 41.0f, 41.0f, 1.0f);

    juce::ColourGradient plastic {juce::Colour(0xff3d4749), centre.x - 11.0f, centre.y - 13.0f,
                                  juce::Colour(0xff101516), centre.x + 12.0f, centre.y + 14.0f, false};
    plastic.addColour(0.55, juce::Colour(0xff20292b));
    graphics.setGradientFill(plastic);
    graphics.fillEllipse(centre.x - 17.0f, centre.y - 17.0f, 34.0f, 34.0f);
    graphics.setColour(juce::Colour(0xff596361).withAlpha(0.45f));
    graphics.drawEllipse(centre.x - 16.0f, centre.y - 16.0f, 32.0f, 32.0f, 0.7f);

    graphics.setFont(juce::Font(juce::FontOptions(14.0f).withName("Consolas").withStyle("Bold")));
    graphics.setColour(value_ ? juce::Colour(text).withAlpha(confidence_ == studio::core::Confidence::Assumed ? 0.8f : 1.0f)
                              : juce::Colour(textMuted));
    if (pairedSwitch_ == nullptr) {
        graphics.drawFittedText(juce::String::fromUTF8(displayedValue_.c_str()),
                                juce::Rectangle<int>(juce::roundToInt(centre.x) - 16, 47, 32, 17),
                                juce::Justification::centred, 1, 0.8f);
    } else {
        graphics.drawText(juce::String::fromUTF8(displayedValue_.c_str()),
                          8, 80, getWidth() - 16, 18, juce::Justification::centredRight);
        graphics.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
        graphics.setColour(juce::Colour(textMuted));
        graphics.drawText("LEVEL", 10, 82, 38, 14, juce::Justification::centredLeft);
    }
}

bool ParameterControl::pairedSwitchContains(juce::Point<int> point) const {
    return pairedSwitch_ != nullptr
        && point.toFloat().getDistanceFrom({getWidth() * 0.5f, 55.0f}) <= 14.0f;
}

void ParameterControl::paintPairedSwitch(juce::Graphics& graphics) {
    const auto centre = juce::Point<float>(getWidth() * 0.5f, 55.0f);
    const bool known = pairedValue_.has_value();
    const bool on = known && *pairedValue_ != 0;
    graphics.setColour(juce::Colour(on ? productAccent : 0xff26302f).withAlpha(known ? 1.0f : 0.65f));
    graphics.fillEllipse(centre.x - 13.0f, centre.y - 13.0f, 26.0f, 26.0f);
    graphics.setColour(juce::Colour(on ? 0xff9bf7a8 : 0xff687370));
    graphics.drawEllipse(centre.x - 13.0f, centre.y - 13.0f, 26.0f, 26.0f, 1.0f);
    graphics.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
    graphics.setColour(juce::Colour(on ? 0xff102014 : text));
    graphics.drawText(known ? (on ? "ON" : "OFF") : juce::String::charToString(0x2013),
                      juce::roundToInt(centre.x) - 13, 48, 26, 14, juce::Justification::centred);
}

void ParameterControl::resized() {
    if (pairedSwitch_ == nullptr) {
        trustLine_.setBounds(8, getHeight() - 9, getWidth() - 16, 4);
        return;
    }
    auto lines = juce::Rectangle<int>(8, getHeight() - 9, getWidth() - 16, 4);
    trustLine_.setBounds(lines.removeFromLeft(lines.getWidth() / 2).withTrimmedRight(2));
    pairedTrustLine_.setBounds(lines.withTrimmedLeft(2));
}

bool ParameterControl::nameFits(const std::string& name, int controlWidth) {
    const juce::Font font {juce::FontOptions(nameFontHeight)};
    const auto width = [&](const juce::String& part) { return juce::GlyphArrangement::getStringWidth(font, part); };
    const float room = static_cast<float>(controlWidth - 2 * nameInset) / nameMinimumScale;
    const auto text = juce::String::fromUTF8(name.c_str());
    if (width(text) <= room) return true;
    for (int space = text.indexOfChar(' '); space >= 0; space = text.indexOfChar(space + 1, ' '))
        if (width(text.substring(0, space)) <= room && width(text.substring(space + 1)) <= room) return true;
    return false;
}

void ParameterControl::mouseDown(const juce::MouseEvent& event) {
    dragArmed_ = false;
    dragPastThreshold_ = false;
    dragStepRemainder_ = 0.0;
    if (pairedSwitchContains(event.getPosition())) {
        selection_(pairedSwitch_->id);
        if (editGate_ && editGate_()) {
            const bool on = pairedValue_ && *pairedValue_ != 0;
            const auto outcome = tb3::ui::applyUserEdit(engine_, pairedSwitch_->id, on ? 0 : 1);
            lastRejection_ = outcome.rejected ? tb3::ui::rejectionText(outcome) : std::string {};
            refresh();
        }
        return;
    }

    selection_(definition_.id);
    // A1-D1: selecting or inspecting a value never writes. Only Live-Edit changes it.
    if (!editGate_ || !editGate_()) return;
    if (controlType_ == tb3::protocol::ControlType::Toggle) {
        const bool on = value_ && *value_ > (currentMin_ + currentMax_) / 2;
        sendValue(on ? currentMin_ : currentMax_);
        return;
    }
    if (controlType_ == tb3::protocol::ControlType::Segments) {
        const int x = event.getPosition().x;
        const int step = x < getWidth() / 3 ? -1 : (x >= getWidth() * 2 / 3 ? 1 : 0);
        if (step != 0)
            sendValue(value_ ? juce::jlimit(currentMin_, currentMax_, *value_ + step)
                             : (step > 0 ? currentMin_ : currentMax_));
        return;
    }
    if (!engine_.canUserSet(definition_.id)) return;
    dragArmed_ = true;
    dragStartY_ = dragLastY_ = event.getPosition().y;
    dragValue_ = value_.value_or((currentMin_ + currentMax_) / 2);
}

void ParameterControl::mouseDrag(const juce::MouseEvent& event) {
    if (controlType_ != tb3::protocol::ControlType::Knob || !dragArmed_) return;
    if (!editGate_ || !editGate_()) { dragArmed_ = false; return; }
    const int y = event.getPosition().y;
    if (!dragPastThreshold_) {
        const int total = dragStartY_ - y;
        if (std::abs(total) < dragThreshold) return;
        dragPastThreshold_ = true;
        dragLastY_ = dragStartY_ - (total > 0 ? dragThreshold : -dragThreshold);
    }

    const int moved = dragLastY_ - y;
    dragLastY_ = y;
    if (moved == 0) return;
    const int range = std::max(1, currentMax_ - currentMin_);
    const float standardPixels = juce::jlimit(1.75f, 4.0f, 240.0f / static_cast<float>(range));
    const float pixelsPerStep = event.mods.isShiftDown() ? std::max(12.0f, standardPixels * 6.0f) : standardPixels;
    dragStepRemainder_ += static_cast<double>(moved) / pixelsPerStep;
    const int steps = dragStepRemainder_ >= 0.0 ? static_cast<int>(std::floor(dragStepRemainder_))
                                                : static_cast<int>(std::ceil(dragStepRemainder_));
    if (steps == 0) {
        if ((dragValue_ == currentMax_ && dragStepRemainder_ > 0.0)
            || (dragValue_ == currentMin_ && dragStepRemainder_ < 0.0))
            dragStepRemainder_ = 0.0;
        return;
    }

    const int candidate = juce::jlimit(currentMin_, currentMax_, dragValue_ + steps);
    dragValue_ = candidate;
    sendValue(candidate);
    if ((candidate == currentMax_ && steps > 0) || (candidate == currentMin_ && steps < 0))
        dragStepRemainder_ = 0.0;
    else
        dragStepRemainder_ -= steps;
}

void ParameterControl::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) {
    // A1-D1: before, every wheel step over a control changed and sent its value, also while
    // the user only scrolled the page. The wheel now goes to the enclosing view (scrolling).
    juce::Component::mouseWheelMove(event, wheel);
}

const std::string& ParameterControl::parameterId() const { return definition_.id; }

const std::string& ParameterControl::pairedParameterId() const {
    static const std::string empty;
    return pairedSwitch_ != nullptr ? pairedSwitch_->id : empty;
}

void ParameterControl::sendValue(int value) {
    if (value_ == value) return;
    const auto outcome = tb3::ui::applyUserEdit(engine_, definition_.id, value);
    lastRejection_ = outcome.rejected ? tb3::ui::rejectionText(outcome) : std::string {};
    refresh();
}

XYPad::XYPad(tb3::engine::Tb3Engine& engine, studio::core::StateStore& state,
             ParameterControl::SelectionCallback selection, ParameterControl::EditGate editGate)
    : engine_(engine), state_(state), selection_(std::move(selection)), editGate_(std::move(editGate)) {
    addAndMakeVisible(xTrust_);
    addAndMakeVisible(yTrust_);
    setTooltip("Envelope X/Y — beide Achsen besitzen einen eigenen Trust-Status");
    setMouseCursor(juce::MouseCursor::CrosshairCursor);
    setEnabled(engine_.canUserSet("env-mod-x") || engine_.canUserSet("env-mod-y"));
}

void XYPad::refresh() { refresh(juce::Time::getMillisecondCounterHiRes()); }

void XYPad::refresh(double nowMs) {
    const auto sx = state_.get("env-mod-x");
    const auto sy = state_.get("env-mod-y");
    xBlink_.update(xTrust_, sx, nowMs);
    yBlink_.update(yTrust_, sy, nowMs);
    x_ = sx.workingValue;
    y_ = sy.workingValue;
    xTrust_.setState(sx.confidence, sx.conflict);
    yTrust_.setState(sy.confidence, sy.conflict);
    repaint();
}

void XYPad::paint(juce::Graphics& graphics) {
    auto bounds = getLocalBounds().toFloat().reduced(3.0f);
    graphics.setColour(juce::Colour(panelRaised));
    graphics.fillRoundedRectangle(bounds, 7.0f);
    graphics.setColour(juce::Colour(textMuted));
    graphics.setFont(12.0f);
    graphics.drawText("ENVELOPE X / Y", 8, 5, getWidth() - 16, 16, juce::Justification::centred);
    auto pad = juce::Rectangle<float>(12.0f, 25.0f, static_cast<float>(getWidth() - 24), 60.0f);
    graphics.setColour(juce::Colour(0xff303634));
    graphics.fillRoundedRectangle(pad, 4.0f);
    graphics.setColour(juce::Colour(0xff4a5350));
    graphics.drawRoundedRectangle(pad, 4.0f, 1.0f);
    if (x_ && y_) {
        const float px = pad.getX() + pad.getWidth() * static_cast<float>(*x_) / 127.0f;
        const float py = pad.getBottom() - pad.getHeight() * static_cast<float>(*y_) / 127.0f;
        graphics.setColour(juce::Colour(productAccent));
        graphics.drawEllipse(px - 5.0f, py - 5.0f, 10.0f, 10.0f, 2.0f);
    } else {
        graphics.setColour(juce::Colour(textMuted));
        graphics.setFont(16.0f);
        graphics.drawText(juce::String::charToString(0x2013), pad.toNearestInt(), juce::Justification::centred);
    }
    graphics.setColour(juce::Colour(textMuted));
    graphics.setFont(juce::Font(juce::FontOptions(10.0f).withName("Consolas")));
    const auto xText = juce::String("X ") + (x_ ? juce::String(*x_) : juce::String::charToString(0x2013));
    const auto yText = juce::String("Y ") + (y_ ? juce::String(*y_) : juce::String::charToString(0x2013));
    graphics.drawText(xText, 8, 87, getWidth() / 2 - 10, 14, juce::Justification::centredLeft);
    graphics.drawText(yText, getWidth() / 2 + 2, 87, getWidth() / 2 - 10, 14,
                      juce::Justification::centredLeft);
}

void XYPad::resized() {
    xTrust_.setBounds(22, getHeight() - 9, getWidth() / 2 - 28, 4);
    yTrust_.setBounds(getWidth() / 2 + 16, getHeight() - 9, getWidth() / 2 - 22, 4);
}

void XYPad::mouseDown(const juce::MouseEvent& event) { updateFromPoint(event.getPosition()); }
void XYPad::mouseDrag(const juce::MouseEvent& event) { updateFromPoint(event.getPosition()); }

void XYPad::updateFromPoint(juce::Point<int> point) {
    // A1-D1: in View mode a click on the pad only selects it.
    if (!editGate_ || !editGate_()) { selection_("env-mod-x"); return; }
    if (!engine_.canUserSet("env-mod-x") && !engine_.canUserSet("env-mod-y")) return;
    const auto pad = juce::Rectangle<int>(12, 25, getWidth() - 24, 60);
    const int x = juce::jlimit(0, 127, juce::roundToInt((point.x - pad.getX()) * 127.0f / pad.getWidth()));
    const int y = juce::jlimit(0, 127, juce::roundToInt((pad.getBottom() - point.y) * 127.0f / pad.getHeight()));
    selection_("env-mod-x");
    const auto outX = tb3::ui::applyUserEdit(engine_, "env-mod-x", x);
    const auto outY = tb3::ui::applyUserEdit(engine_, "env-mod-y", y);
    const auto* rejected = outX.rejected ? &outX : (outY.rejected ? &outY : nullptr);
    setTooltip(rejected ? tb3::ui::rejectionText(*rejected)
                        : "Envelope X/Y — beide Achsen besitzen einen eigenen Trust-Status");
    refresh();
}

ParameterGrid::ParameterGrid(tb3::protocol::PresentationSection section,
                             tb3::engine::Tb3Engine& engine,
                             tb3::automation::HostParameterApi& hostParameters,
                             studio::core::StateStore& state,
                             ParameterControl::SelectionCallback selection,
                             ParameterControl::EditGate editGate)
    : engine_(engine), editGate_(editGate), groupedEffects_(section == tb3::protocol::PresentationSection::Effects) {
    const auto pairedSwitchFor = [](const std::string& id) -> const char* {
        if (id == "patch-mixer-saw") return "patch-sw-saw";
        if (id == "patch-mixer-sqr") return "patch-sw-sqr";
        if (id == "patch-mixer-white-noise") return "patch-sw-white-noise";
        if (id == "patch-mixer-pink-noise") return "patch-sw-pink-noise";
        return nullptr;
    };
    for (const auto& item : engine.presentation().section(section)) {
        if (section == tb3::protocol::PresentationSection::Performance &&
            (item.parameter == "env-mod-x" || item.parameter == "env-mod-y")) continue;
        if (section == tb3::protocol::PresentationSection::Sound
            && (item.parameter == "patch-sw-saw" || item.parameter == "patch-sw-sqr"
                || item.parameter == "patch-sw-white-noise" || item.parameter == "patch-sw-pink-noise"))
            continue;
        if (groupedEffects_ && (effectGroups_.empty() || effectGroups_.back().name != item.group)) {
            auto heading = std::make_unique<juce::Label>();
            heading->setText(item.group, juce::dontSendNotification);
            heading->setFont(juce::Font(juce::FontOptions(13.0f).withStyle("Bold")));
            heading->setColour(juce::Label::textColourId, juce::Colour(productAccent));
            addAndMakeVisible(*heading);
            effectGroups_.push_back({item.group, std::move(heading)});
        }
        const auto* pairedId = section == tb3::protocol::PresentationSection::Sound ? pairedSwitchFor(item.parameter) : nullptr;
        const auto* paired = pairedId != nullptr ? &engine.registry().byId(pairedId) : nullptr;
        auto control = std::make_unique<ParameterControl>(engine.registry().byId(item.parameter), engine,
                                                          hostParameters, state, selection, editGate, item.control, paired);
        addAndMakeVisible(*control);
        controls_.push_back(std::move(control));
        controlGroups_.push_back(item.group);
    }
    if (section == tb3::protocol::PresentationSection::Performance) {
        xyPad_ = std::make_unique<XYPad>(engine, state, selection, editGate);
        addAndMakeVisible(*xyPad_);
        effectAssignmentLabel_.setComponentID("effect-assignment-status");
        effectAssignmentHint_.setColour(juce::Label::textColourId, juce::Colour(textMuted));
        effectAssignmentRead_.setComponentID("effect-assignment-read");
        effectAssignmentRead_.setTooltip("Liest das Ziel des physischen EFFECT-Reglers für den aktiven Sound. CC17 steuert den Reglerwert.");
        effectAssignmentRead_.onClick = [this] {
            engine_.requestEffectAssignment();
            refreshEffectAssignment();
        };
        effectAssignmentTargets_.setComponentID("effect-assignment-targets");
        effectAssignmentTargets_.setTextWhenNothingSelected("Zielparameter wählen");
        for (int id = 0; id < 256; ++id)
            if (const auto* name = tb3::protocol::effectAssignmentTargetName(static_cast<std::uint8_t>(id)))
                effectAssignmentTargets_.addItem(name, id + 1);
        effectAssignmentTargets_.onChange = [this] { refreshEffectAssignment(); };
        effectAssignmentApply_.setComponentID("effect-assignment-apply");
        effectAssignmentApply_.setTooltip("Ändert das Ziel im aktiven Sound-Puffer und liest es zur Prüfung zurück.");
        effectAssignmentApply_.onClick = [this] {
            const auto selected = effectAssignmentTargets_.getSelectedId();
            if (editGate_() && selected > 0)
                engine_.requestEffectAssignmentWrite(static_cast<std::uint8_t>(selected - 1));
            refreshEffectAssignment();
        };
        addAndMakeVisible(effectAssignmentLabel_);
        addAndMakeVisible(effectAssignmentHint_);
        addAndMakeVisible(effectAssignmentRead_);
        addAndMakeVisible(effectAssignmentTargets_);
        addAndMakeVisible(effectAssignmentApply_);
        refreshEffectAssignment();
    }
}

void ParameterGrid::refreshEffectAssignment() {
    using tb3::engine::EffectAssignmentStatus;
    const auto assignment = engine_.effectAssignment();
    const auto* name = tb3::protocol::effectAssignmentTargetName(assignment.parameterId);
    if (assignment != displayedEffectAssignment_) {
        if (assignment.status == EffectAssignmentStatus::Observed)
            effectAssignmentTargets_.setSelectedId(name ? assignment.parameterId + 1 : 0, juce::dontSendNotification);
        else if (assignment.status == EffectAssignmentStatus::NotRead || assignment.status == EffectAssignmentStatus::Mismatch)
            effectAssignmentTargets_.setSelectedId(0, juce::dontSendNotification);
        displayedEffectAssignment_ = assignment;
    }
    const auto id = "0x" + juce::String::toHexString(static_cast<int>(assignment.parameterId)).toUpperCase().paddedLeft('0', 2);
    juce::String status;
    switch (assignment.status) {
        case EffectAssignmentStatus::NotRead: status = "EFFECT-Ziel noch nicht gelesen"; break;
        case EffectAssignmentStatus::Reading: status = "Lese EFFECT-Ziel …"; break;
        case EffectAssignmentStatus::Checking: status = "Prüfe aktuelles EFFECT-Ziel …"; break;
        case EffectAssignmentStatus::Verifying: status = "Prüfe neues EFFECT-Ziel …"; break;
        case EffectAssignmentStatus::Mismatch: status = "EFFECT-Ziel weicht ab (ID " + id + "). Bitte neu lesen."; break;
        case EffectAssignmentStatus::Failed: status = "EFFECT-Ziel unbestätigt. Bitte neu lesen."; break;
        case EffectAssignmentStatus::TimedOut: status = "EFFECT-Ziel unbestätigt. Bitte neu verbinden."; break;
        case EffectAssignmentStatus::Observed:
            status = "EFFECT-Ziel beim letzten Lesen · "
                + (name ? juce::String(name) + " (" + id + ", laut Dope Robot)" : "unbekannt (ID " + id + ")");
            break;
    }
    effectAssignmentLabel_.setText(status, juce::dontSendNotification);
    effectAssignmentLabel_.setTooltip(status);
    effectAssignmentRead_.setEnabled(engine_.canReadEffectAssignment());
    const bool editing = editGate_() && engine_.canWriteEffectAssignment();
    effectAssignmentTargets_.setEnabled(editing);
    const auto selected = effectAssignmentTargets_.getSelectedId();
    effectAssignmentApply_.setEnabled(editing && selected > 0 && selected != assignment.parameterId + 1);
    effectAssignmentHint_.setText(assignment.status == EffectAssignmentStatus::Observed && !name
        ? "Unbekanntes Originalziel. Zuweisung gesperrt."
        : "Nach Soundwechsel neu lesen. Zuweisung mit Live-Edit.", juce::dontSendNotification);
}

void ParameterGrid::refresh(double nowMs) {
    for (auto& control : controls_) {
        control->refresh(nowMs);
        control->setVisible(control->valueVisible());
    }
    if (xyPad_) {
        xyPad_->refresh(nowMs);
        refreshEffectAssignment();
    }
    if (getWidth() > 0) {
        const int height = layoutForWidth(getWidth());
        if (getHeight() != height) setSize(getWidth(), height);
        else resized();
    }
}

int ParameterGrid::layoutEffects(int width, bool applyBounds) {
    int y = 4;
    for (const auto& group : effectGroups_) {
        if (applyBounds) group.heading->setBounds(12, y, std::max(40, width - 24), 22);
        y += 26;
        int slot = 0;
        for (std::size_t i = 0; i < controls_.size(); ++i) {
            if (controlGroups_[i] != group.name) continue;
            auto& control = controls_[i];
            if (!control->valueVisible()) {
                if (applyBounds) control->setBounds({});
                continue;
            }
            if (applyBounds) {
                const int cell = std::max(cellWidth, width / columns_);
                const int row = slot / columns_;
                const int column = slot % columns_;
                control->setBounds(column * cell + cellGap / 2, y + row * 118, cell - cellGap, 108);
            }
            ++slot;
        }
        const int rows = (slot + columns_ - 1) / columns_;
        y += rows * 118 + 10;
    }
    return y + 2;
}

int ParameterGrid::layoutForWidth(int width) {
    columns_ = std::max(1, width / cellWidth);
    if (groupedEffects_) return layoutEffects(width, false);
    const auto slots = controls_.size() + (xyPad_ ? 2u : 0u);
    const int rows = static_cast<int>((slots + columns_ - 1) / columns_);
    return rows * 118 + 16 + (xyPad_ ? 88 : 0);
}

void ParameterGrid::resized() {
    if (groupedEffects_) {
        (void)layoutEffects(getWidth(), true);
        return;
    }
    const int cell = std::max(cellWidth, getWidth() / columns_);
    const int controlsTop = xyPad_ ? 96 : 8;
    for (std::size_t i = 0; i < controls_.size(); ++i) {
        const int row = static_cast<int>(i) / columns_;
        const int column = static_cast<int>(i) % columns_;
        controls_[i]->setBounds(column * cell + cellGap / 2, row * 118 + controlsTop, cell - cellGap, 108);
    }
    if (xyPad_) {
        auto header = getLocalBounds().removeFromTop(88).reduced(8, 4);
        auto rowBounds = header.removeFromTop(28);
        effectAssignmentRead_.setBounds(rowBounds.removeFromRight(126));
        effectAssignmentLabel_.setBounds(rowBounds);
        auto selectionBounds = header.removeFromTop(28).reduced(0, 2);
        effectAssignmentApply_.setBounds(selectionBounds.removeFromRight(126));
        selectionBounds.removeFromRight(6);
        effectAssignmentTargets_.setBounds(selectionBounds);
        effectAssignmentHint_.setBounds(header);
        const auto slot = controls_.size();
        const int row = static_cast<int>(slot) / columns_;
        const int column = static_cast<int>(slot) % columns_;
        const int span = std::min(2, columns_ - column);
        xyPad_->setBounds(column * cell + cellGap / 2, row * 118 + controlsTop, span * cell - cellGap, 108);
    }
}

namespace tb3::app {
bool configureOfflineDataDirectory(const juce::StringArray& parameters, juce::String& error) {
    const auto index = parameters.indexOf("--offline-data-dir");
    if (index < 0) return true;
    if (parameters.indexOf("--offline-data-dir", false, index + 1) >= 0 || index + 1 >= parameters.size()) {
        error = "--offline-data-dir verlangt genau einen absoluten Ordnerpfad";
        return false;
    }
    juce::File directory(parameters[index + 1]);
    const auto defaultData = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("TB3Editor");
    if (!juce::File::isAbsolutePath(parameters[index + 1]) || directory == directory.getParentDirectory() || directory.getFullPathName() == defaultData.getFullPathName()) {
        error = "Offline-Datenordner muss ein isolierter absoluter Pfad außerhalb des produktiven TB3Editor-Datenordners sein";
        return false;
    }
    if (directory.existsAsFile()) {
        error = "Offline-Datenordner ist eine Datei, kein Ordner";
        return false;
    }
    const auto created = directory.createDirectory();
    if (created.failed()) {
        error = "Offline-Datenordner kann nicht erzeugt werden: " + created.getErrorMessage();
        return false;
    }
#ifdef _WIN32
    _putenv_s("TB3EDITOR_DATA_DIR", directory.getFullPathName().toStdString().c_str());
    _putenv_s("TB3EDITOR_OFFLINE", "1");
#else
    setenv("TB3EDITOR_DATA_DIR", directory.getFullPathName().toStdString().c_str(), 1);
    setenv("TB3EDITOR_OFFLINE", "1", 1);
#endif
    return true;
}
} // namespace tb3::app

std::filesystem::path MainComponent::dataRoot() {
    // Native test runs use an isolated data folder so that a user's library,
    // recovery file, patterns and exports are never touched (G2 test plan).
    if (const auto isolated = juce::SystemStats::getEnvironmentVariable("TB3EDITOR_DATA_DIR", {}); isolated.isNotEmpty())
        return std::filesystem::path(juce::File(isolated).getFullPathName().toWideCharPointer());
    return std::filesystem::path(juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                                     .getChildFile("TB3Editor").getFullPathName().toWideCharPointer());
}

std::filesystem::path MainComponent::libraryPath() { return dataRoot() / "Library"; }

// I1: the Pattern Lab store lives next to, never inside, the patch library.
std::filesystem::path MainComponent::patternLabPath() { return dataRoot() / "PatternLab"; }

namespace {
// TB-3 MIDI channel as recorded for its live endpoints (T2: channel 2).
std::uint8_t tb3PatternChannel(const tb3::engine::Tb3Engine& engine) {
    for (const auto& parameter : engine.registry().all())
        if (parameter.liveEndpoint) return parameter.liveEndpoint->channel;
    return 2;
}
}

MainComponent::MainComponent(bool diagnosticsMode)
    : engine_(transport_, state_, log_, capabilities_),
      hostParameters_(engine_),
      library_(libraryPath()),
      patternLab_(engine_, transport_, patternLabPath(), tb3PatternChannel(engine_), diagnosticsMode),
      performanceGrid_(tb3::protocol::PresentationSection::Performance, engine_, hostParameters_, state_, [this](const auto& id) { selectParameter(id); }, [this] { return liveEdit_; }),
      soundGrid_(tb3::protocol::PresentationSection::Sound, engine_, hostParameters_, state_, [this](const auto& id) { selectParameter(id); }, [this] { return liveEdit_; }),
      effectsGrid_(tb3::protocol::PresentationSection::Effects, engine_, hostParameters_, state_, [this](const auto& id) { selectParameter(id); }, [this] { return liveEdit_; }),
      extendedGrid_(tb3::protocol::PresentationSection::Extended, engine_, hostParameters_, state_, [this](const auto& id) { selectParameter(id); }, [this] { return liveEdit_; }),
      extendedLayerPanel_([this](bool enabled) {
          engine_.setExtendedLayerEnabled(enabled);
          extendedGrid_.setVisible(enabled);
          extendedHeading_.setVisible(enabled);
          extendedGrid_.refresh(juce::Time::getMillisecondCounterHiRes());
          resized();
      }, [this] {
          engine_.readBlock(tb3::protocol::BlockId::ExtendedLfo);
          engine_.readBlock(tb3::protocol::BlockId::ExtendedVcf);
      }),
      patternLabView_(patternLab_),
      diagnosticsMode_(diagnosticsMode) {
    tb3::engine::applyRecordedTb3HardwareFindings(capabilities_);
    // UX-001 user acceptance 12.12.2026 (build 06d613b) passed: the whole-patch transfer (Load ->
    // transfer, Send) is released in the product. The engine stays locked until released here.
    engine_.setPatchSendReleased(true);
    extendedLayerPanel_.setCapabilityStatus(
        capabilities_.status("T4.extended.lfo.read"),
        capabilities_.status("T4.extended.vcf.read"),
        capabilities_.status("T4.extended.lfo-retrigger.write-roundtrip-restore"));
    extendedLayerPanel_.setDiagnosticsMode(diagnosticsMode_);
    setSize(1280, 760);
    setOpaque(true);

    const std::array<juce::Component*, 31> rootComponents {&logo_, &deviceChip_, &syncPill_, &patchName_, &dirtyIndicator_,
        &saveButton_, &saveAsButton_, &sendButton_, &receiveButton_, &settingsButton_, &liveEditButton_, &performanceButton_, &soundButton_, &effectsButton_,
        &libraryButton_, &deviceButton_, &patternLabButton_, &playbackSource_, &stopButton_, &playbackStatus_, &panicButton_, &viewport_, &libraryPanel_, &deviceViewport_, &patternLabView_,
        &inspector_, &monitor_, &monitorToggle_, &testHost_, &reconnectSheet_, &transferStatus_};
    for (auto* component : rootComponents) addAndMakeVisible(component);
    inspectorVisible_ = diagnosticsMode_;
    inspector_.setVisible(diagnosticsMode_);

    logo_.setText("TB-3 EDITOR", juce::dontSendNotification);
    logo_.setFont(juce::Font(juce::FontOptions(18.0f).withStyle("Bold")));
    logo_.setColour(juce::Label::textColourId, juce::Colour(productAccent));
    deviceChip_.setText("● No device", juce::dontSendNotification);
    syncPill_.setText("Nicht verbunden", juce::dontSendNotification);
    patchName_.setText("Untitled", false);
    patchName_.setJustification(juce::Justification::centred);
    dirtyIndicator_.setText("", juce::dontSendNotification);
    dirtyIndicator_.setColour(juce::Label::textColourId, juce::Colour(productAccent));

    performanceButton_.onClick = [this] { showView(View::Performance); };
    soundButton_.onClick = [this] { showView(View::Sound); };
    effectsButton_.onClick = [this] { showView(View::Effects); };
    libraryButton_.onClick = [this] { showView(View::Library); };
    deviceButton_.onClick = [this] { showView(View::Device); };
    patternLabButton_.onClick = [this] { showView(View::PatternLab); };
    patternLabButton_.setTooltip("Pattern Lab V5: Software-Pattern-Editor (schreibt nie in den Pattern-Speicher der TB-3)");
    playbackSource_.addItem(juce::String::fromUTF8("TB-3 · interner Sequencer"), 1);
    playbackSource_.addItem(juce::String::fromUTF8("Pattern Lab · Quelle A"), 2);
    playbackSource_.addItem(juce::String::fromUTF8("Pattern Lab · Kandidat B"), 3);
    playbackSource_.onChange = [this] {
        const auto source = playbackSource_.getSelectedId() == 1 ? "TB3" : playbackSource_.getSelectedId() == 3 ? "B" : "A";
        patternLab_.setPlaybackSource(source);
        refreshTransportControls();
    };
    stopButton_.onClick = [this] { patternLab_.togglePlay(); refreshTransportControls(); };
    panicButton_.onClick = [this] { patternLab_.panic(); refreshTransportControls(); };
    stopButton_.setTooltip(diagnosticsMode_ ? "Startet/stoppt die gewählte Quelle über den gemeinsamen MIDI-Transport"
                                            : "Start/Stop der gewählten Wiedergabequelle in jedem Editor-Tab");
    panicButton_.setTooltip(diagnosticsMode_ ? "Sofort aus jedem Editor-Tab: Note Off + All Notes Off + All Sound Off"
                                             : "Alle Noten sofort stoppen – in jedem Editor-Tab");
    saveButton_.onClick = [this] { savePatch(); };
    saveAsButton_.onClick = [this] { savePatchAs(); };
    confirmReplace_ = [this](const juce::String& message) {
        return juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, "Replace library patch?", message, "Replace", "Cancel", this, nullptr);
    };
    confirmTrash_ = [this](const juce::String& message) {
        return juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, "Move patch to Trash?", message, "Move to Trash", "Cancel", this, nullptr);
    };
    confirmRestoreKeepBoth_ = [this](const juce::String& message) {
        return juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, "Restore conflict", message, "Keep both", "Abort", this, nullptr);
    };
    confirmDuplicateName_ = [this](const juce::String& message) {
        return juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, juce::String::fromUTF8("Name schon vorhanden"),
                                                  message, juce::String::fromUTF8("Trotzdem speichern"), "Abbrechen", this, nullptr);
    };
    confirmReceiveReplaces_ = [this](const juce::String& message) {
        return juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, "Receive",
                                                  message, juce::String::fromUTF8("Sound übernehmen"), "Abbrechen", this, nullptr);
    };
    confirmLoadTransfer_ = [this](const juce::String& message) {
        return juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, juce::String::fromUTF8("Auf die TB-3 übertragen?"),
                                                  message, juce::String::fromUTF8("Übertragen"), "Nur lokal laden", this, nullptr);
    };
    confirmLoadReplaces_ = [this](const juce::String& message) {
        return juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, juce::String::fromUTF8("Ungespeicherte Änderungen"),
                                                  message, juce::String::fromUTF8("Verwerfen und laden"), "Abbrechen", this, nullptr);
    };
    showExportResult_ = [this](bool ok, const juce::File& folder, const juce::String& message) {
        showExportDialog(ok, folder, message);
    };
    showReceiveResult_ = [this](bool saved, const juce::String& detail) {
        juce::AlertWindow::showMessageBoxAsync(
            saved ? juce::MessageBoxIconType::InfoIcon : juce::MessageBoxIconType::WarningIcon,
            saved ? "Receive abgeschlossen" : "Receive fehlgeschlagen", detail, "OK", this);
    };
    sendButton_.onClick = [this] { sendPatch(); };
    receiveButton_.onClick = [this] { receivePatch(); };
    settingsButton_.onClick = [this] { showView(View::Device); };
    // A1-D1: one switch separates looking from editing. Off at every start.
    liveEditButton_.setClickingTogglesState(false);
    liveEditButton_.setColour(juce::TextButton::buttonOnColourId, juce::Colour(productAccent));
    liveEditButton_.setColour(juce::TextButton::textColourOnId, juce::Colour(background));
    liveEditButton_.onClick = [this] { setLiveEdit(!liveEdit_); };
    monitorToggle_.onClick = [this] {
        if (!diagnosticsMode_) return;
        monitorVisible_ = !monitorVisible_;
        resized();
    };
    testHost_.setTooltip("Test Host: Cutoff - development test host drives Cutoff through the host-neutral Core API");
    testHost_.onClick = [this] {
        if (!diagnosticsMode_) return;
        constexpr std::string_view cutoff {"tb3.cutoff"};
        if (testHost_.getToggleState()) {
            hostParameters_.beginAutomation(cutoff);
            hostParameters_.setNormalized(cutoff, 0.0);
        } else {
            hostParameters_.endAutomation(cutoff);
        }
    };

    viewport_.setViewedComponent(&performanceGrid_, false);
    viewport_.setScrollBarsShown(true, false);
    deviceViewport_.setViewedComponent(&devicePanel_, false);
    deviceViewport_.setScrollBarsShown(true, false);

    libraryPanel_.addAndMakeVisible(libraryViewport_);
    libraryViewport_.setViewedComponent(&libraryContent_, false);
    libraryViewport_.setScrollBarsShown(true, false);
    for (auto* component : {static_cast<juce::Component*>(&libraryTitle_), static_cast<juce::Component*>(&search_),
                            static_cast<juce::Component*>(&patchList_), static_cast<juce::Component*>(&completeness_),
                            static_cast<juce::Component*>(&libraryProblems_), static_cast<juce::Component*>(&selectedName_),
                            static_cast<juce::Component*>(&tags_), static_cast<juce::Component*>(&category_),
                            static_cast<juce::Component*>(&notes_), static_cast<juce::Component*>(&favorite_),
                            static_cast<juce::Component*>(&favoritesOnly_), static_cast<juce::Component*>(&loadButton_),
                            static_cast<juce::Component*>(&renameButton_), static_cast<juce::Component*>(&duplicateButton_),
                            static_cast<juce::Component*>(&trashButton_), static_cast<juce::Component*>(&restoreButton_),
                            static_cast<juce::Component*>(&metadataButton_), static_cast<juce::Component*>(&trashList_),
                            static_cast<juce::Component*>(&compareText_)})
        libraryContent_.addAndMakeVisible(*component);
    libraryProblems_.setColour(juce::Label::textColourId, juce::Colour(hardError));
    libraryProblems_.setMinimumHorizontalScale(0.7f);
    libraryTitle_.setText("Library", juce::dontSendNotification);
    libraryTitle_.setFont(juce::Font(juce::FontOptions(24.0f).withStyle("Bold")));
    search_.setTextToShowWhenEmpty("Search patches", juce::Colour(textMuted));
    selectedName_.setTextToShowWhenEmpty("Selected patch name", juce::Colour(textMuted));
    tags_.setTextToShowWhenEmpty("Tags, comma separated", juce::Colour(textMuted));
    category_.setTextToShowWhenEmpty("Category", juce::Colour(textMuted));
    notes_.setTextToShowWhenEmpty("Notes", juce::Colour(textMuted));
    trashList_.setTextWhenNothingSelected("Trash is empty");
    compareText_.setMultiLine(true);
    compareText_.setReadOnly(true);
    compareText_.setText("Selection only compares. Load explicitly to change the working state.", false);
    search_.onTextChange = [this] { refreshLibrary(); };
    favoritesOnly_.onClick = [this] { refreshLibrary(); };
    search_.setTooltip("Searches name, category, notes and tags; selecting never loads");
    patchList_.onChange = [this] {
        const int index = patchList_.getSelectedItemIndex();
        selectedEntry_.reset();
        currentPatch_.reset();
        if (index >= 0 && index < static_cast<int>(searchEntries_.size())) {
            selectedEntry_ = searchEntries_[static_cast<std::size_t>(index)];
            currentPatch_ = selectedEntry_->patch;
            completeness_.setText(currentPatch_->completeness == tb3::library::Completeness::Complete ? "Complete" : "Partial",
                                  juce::dontSendNotification);
            selectedName_.setText(juce::String::fromUTF8(currentPatch_->metadata.name.c_str()), false);
            category_.setText(juce::String::fromUTF8(currentPatch_->metadata.category.c_str()), false);
            notes_.setText(juce::String::fromUTF8(currentPatch_->metadata.notes.c_str()), false);
            juce::StringArray tagList;
            for (const auto& tag : currentPatch_->metadata.tags) tagList.add(juce::String::fromUTF8(tag.c_str()));
            tags_.setText(tagList.joinIntoString(", "), false);
            favorite_.setToggleState(currentPatch_->metadata.favorite, juce::dontSendNotification);
        }
        for (auto* button : {&loadButton_, &renameButton_, &duplicateButton_, &trashButton_, &metadataButton_})
            button->setEnabled(selectedEntry_.has_value());
        refreshLibraryComparison();
    };
    loadButton_.onClick = [this] { loadPatch(); };
    loadButton_.setTooltip(juce::String::fromUTF8("Load: macht das gespeicherte Preset zum Arbeitsstand und überträgt es nach Rückfrage "
                                                  "auf die TB-3, sobald der Gesamtpatch-Transfer freigegeben ist. Bis dahin bleibt die TB-3 unverändert."));
    renameButton_.onClick = [this] { renamePatch(); };
    duplicateButton_.onClick = [this] { duplicatePatch(); };
    trashButton_.onClick = [this] { trashPatch(); };
    restoreButton_.onClick = [this] { restorePatch(); };
    metadataButton_.onClick = [this] { saveMetadata(); };
    patchList_.onChange();

    const std::array<juce::Component*, 18> deviceComponents {&connectionTitle_, &inputPorts_, &outputPorts_,
        &refreshPortsButton_, &connectButton_, &autoReconnect_, &expertMode_, &timeoutLabel_, &timeoutSlider_,
        &readButton_, &readStatus_, &exportButton_, &exportStatus_, &capabilityText_,
        &clockTitle_, &clockSourceBox_, &clockPorts_, &clockStatus_};
    for (auto* component : deviceComponents) devicePanel_.addAndMakeVisible(component);
    connectionTitle_.setText(diagnosticsMode_ ? "Device / Connection / Diagnostics" : "Device / Connection",
                             juce::dontSendNotification);
    connectionTitle_.setFont(juce::Font(juce::FontOptions(24.0f).withStyle("Bold")));
    refreshPortsButton_.onClick = [this] { refreshPorts(); };
    inputPorts_.onChange = [this] { tb3::ui::rememberPortChoice(inputSelection_, inputPorts_); };
    outputPorts_.onChange = [this] { tb3::ui::rememberPortChoice(outputSelection_, outputPorts_); };
    connectButton_.onClick = [this] { connectOrDisconnect(); };
    clockTitle_.setText(juce::String::fromUTF8("Clock-Quelle (Pattern Lab A/B)"),
                        juce::dontSendNotification);
    clockTitle_.setFont(juce::Font(juce::FontOptions(15.0f).withStyle("Bold")));
    clockSourceBox_.addItem(juce::String::fromUTF8("Clock-Quelle: Intern (eigene Zeitbasis)"), 1);
    clockSourceBox_.addItem(juce::String::fromUTF8("Clock-Quelle: Extern (MIDI Clock empfangen)"), 2);
    clockSourceBox_.setSelectedId(1, juce::dontSendNotification);
    clockSourceBox_.onChange = [this] {
        applyClockSource();
        saveClockSettings();
    };
    clockPorts_.onChange = [this] {
        tb3::ui::rememberPortChoice(clockSelection_, clockPorts_);
        clockPortChosenByUser_ = true;
        if (clockSourceBox_.getSelectedId() == 2) openClockPort();
        saveClockSettings();
    };
    clockPorts_.setTooltip(juce::String::fromUTF8("Nur Eingang: der Editor sendet nie auf diesem Port und leitet keine Clock weiter"));
    clockStatus_.setColour(juce::Label::textColourId, juce::Colour(textMuted));
    clockStatus_.setMinimumHorizontalScale(0.8f);
    autoReconnect_.setToggleState(true, juce::dontSendNotification);
    expertMode_.onClick = [this] { refreshStatus(); };
    timeoutLabel_.setText("Read timeout", juce::dontSendNotification);
    timeoutSlider_.setRange(100.0, 5000.0, 50.0);
    timeoutSlider_.setValue(static_cast<double>(engine_.timingPolicy().requestTimeout.count()));
    timeoutSlider_.setTextValueSuffix(" ms");
    timeoutSlider_.onValueChange = [this] {
        auto policy = engine_.timingPolicy();
        policy.requestTimeout = std::chrono::milliseconds(static_cast<int>(timeoutSlider_.getValue()));
        engine_.setTimingPolicy(policy);
    };
    readButton_.onClick = [this] { startReadAll(); };
    exportButton_.onClick = [this] { exportDiagnostics(); };
    for (auto* status : {&readStatus_, &exportStatus_}) {
        status->setColour(juce::Label::textColourId, juce::Colour(textMuted));
        status->setMinimumHorizontalScale(0.8f);
    }
    capabilityText_.setMultiLine(true);
    capabilityText_.setReadOnly(true);
    capabilityText_.setScrollbarsShown(true);
    soundPanel_.addAndMakeVisible(soundGrid_);
    soundPanel_.addAndMakeVisible(extendedLayerPanel_);
    soundPanel_.addChildComponent(extendedHeading_);
    soundPanel_.addChildComponent(extendedGrid_);
    extendedHeading_.setText(juce::String::fromUTF8("Extended Layer \xC2\xB7 experimentell, nicht von Roland dokumentiert"),
                             juce::dontSendNotification);
    extendedHeading_.setColour(juce::Label::textColourId, juce::Colour(extendedViolet));
    extendedHeading_.setMinimumHorizontalScale(0.8f);

    inspector_.addAndMakeVisible(inspectorTitle_);
    inspector_.addAndMakeVisible(inspectorText_);
    inspector_.addAndMakeVisible(resendButton_);
    for (auto* component : {static_cast<juce::Component*>(&inspectorTitle_), static_cast<juce::Component*>(&inspectorText_),
                            static_cast<juce::Component*>(&resendButton_)})
        component->setVisible(diagnosticsMode_);
    inspectorTitle_.setText("Inspector", juce::dontSendNotification);
    inspectorTitle_.setFont(juce::Font(juce::FontOptions(18.0f).withStyle("Bold")));
    inspectorText_.setMultiLine(true);
    inspectorText_.setReadOnly(true);
    resendButton_.onClick = [this] {
        try {
            engine_.resendIntended(selectedParameter_);
        } catch (const std::exception& error) { // R2 F12: never escape into the message loop
            transferStatus_.setColour(juce::Label::textColourId, juce::Colour(hardError));
            transferStatus_.setText("Resend rejected \xC2\xB7 nothing sent", juce::dontSendNotification);
            transferStatus_.setTooltip(juce::String::fromUTF8(error.what()));
        }
    };

    monitor_.setMultiLine(true);
    monitor_.setReadOnly(true);
    monitor_.setScrollbarsShown(true);
    monitor_.setFont(juce::Font(juce::FontOptions(12.0f).withName("Consolas")));
    reconnectSheet_.setText("Connection lost — changes remain local. Reconnect will read, never resend.", juce::dontSendNotification);
    reconnectSheet_.setColour(juce::Label::backgroundColourId, juce::Colour(0xff522f2f));
    reconnectSheet_.setColour(juce::Label::textColourId, juce::Colour(text));
    reconnectSheet_.setJustificationType(juce::Justification::centred);
    reconnectSheet_.addMouseListener(this, false);
    transferStatus_.setColour(juce::Label::textColourId, juce::Colour(textMuted));
    transferStatus_.setJustificationType(juce::Justification::centredLeft);
    transferStatus_.setMinimumHorizontalScale(0.8f);

    for (auto* component : {static_cast<juce::Component*>(&monitor_), static_cast<juce::Component*>(&monitorToggle_),
                            static_cast<juce::Component*>(&testHost_), static_cast<juce::Component*>(&expertMode_),
                            static_cast<juce::Component*>(&timeoutLabel_), static_cast<juce::Component*>(&timeoutSlider_),
                            static_cast<juce::Component*>(&exportButton_), static_cast<juce::Component*>(&exportStatus_),
                            static_cast<juce::Component*>(&capabilityText_)})
        component->setVisible(diagnosticsMode_);
    monitor_.setVisible(false);

    refreshPorts();
    restoreClockSettings();
    refreshLibrary();
    restoreRecoveryAtStartup();
    setLiveEdit(false);
    showView(View::Performance);
    refreshTransportControls();
    // I1 native evidence is available only in the explicit diagnostics process.
    if (const auto selfTest = juce::SystemStats::getEnvironmentVariable("TB3EDITOR_PATTERNLAB_SELFTEST", {});
        diagnosticsMode_ && selfTest.isNotEmpty()) {
        patternLabView_.startSelfTest(juce::File(selfTest));
        showView(View::PatternLab);
    }
    resized();
    startTimerHz(10);
}

MainComponent::~MainComponent() {
    stopTimer();
    autosave(); // regular shutdown: the last state is written (failure is logged)
    // I1: end a running pattern with Note Offs and let them reach the device
    // before the port closes (close() would discard what is still queued).
    patternLabView_.shutdown();
    patternLab_.stop(tb3::pattern::StopReason::Shutdown);
    if (transport_.isOpen()) (void)transport_.flush();
    if (diagnosticsMode_) (void)writeSessionLogAutomatically();
    transport_.close();
}

void MainComponent::paint(juce::Graphics& graphics) {
    graphics.fillAll(juce::Colour(background));
    graphics.setColour(juce::Colour(0xff2a2f2e));
    graphics.drawHorizontalLine(59, 0.0f, static_cast<float>(getWidth()));
    graphics.drawHorizontalLine(103, 0.0f, static_cast<float>(getWidth()));
    graphics.drawVerticalLine(navWidth_ - 1, 104.0f, static_cast<float>(getHeight() - statusStripHeight));
    graphics.drawHorizontalLine(getHeight() - statusStripHeight, 0.0f, static_cast<float>(getWidth()));
}

void MainComponent::resized() {
    layout_ = getWidth() >= 1280 ? Layout::Full : (getWidth() >= 900 ? Layout::Compact : Layout::Mini);
    const int top = 104;
    // G2 6.2: the Mini rail is wide enough for its two-letter button ("PL") unsqueezed.
    const int navWidth = navWidth_ = layout_ == Layout::Mini ? 60 : 150;
    const bool mini = layout_ == Layout::Mini;
    {
        // G2 6.2: the breakpoints are logical pixels. On a scaled display (e.g. 125 %) the
        // window is wider in screen pixels than the layout width; the logo tooltip says which
        // layout is active and at which width, so the three classes can be checked by hand.
        double scale = 1.0;
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds()))
            scale = display->scale;
        logo_.setTooltip(diagnosticsMode_
            ? juce::String("Layout: ") + (mini ? "Mini" : layout_ == Layout::Compact ? "Compact" : "Full")
                + juce::String::fromUTF8(" \xC2\xB7 Breite ") + juce::String(getWidth())
                + " px (logisch) = " + juce::String(juce::roundToInt(getWidth() * scale))
                + " Bildschirm-px bei " + juce::String(juce::roundToInt(scale * 100.0))
                + juce::String::fromUTF8(" % Skalierung \xC2\xB7 Full ab 1280, Compact ab 900, darunter Mini")
            : juce::String());
    }
    const int inspectorWidth = diagnosticsMode_ && layout_ == Layout::Full && inspectorVisible_ ? 280 : 0;
    // AC13: Mini shows exactly one view; the monitor is a second one and stays hidden there.
    const int monitorHeight = diagnosticsMode_ && monitorVisible_ && layout_ != Layout::Mini ? 180 : 0;
    const bool compact = layout_ == Layout::Compact;

    auto topBar = getLocalBounds().removeFromTop(60).reduced(10, 8);
    // AC13: the Compact budget (880 px inside at 900) leaves the patch name >= 80 px;
    // Settings duplicates the Device view button and is dropped there.
    logo_.setBounds(topBar.removeFromLeft(layout_ == Layout::Mini ? 90 : compact ? 110 : 140));
    deviceChip_.setBounds(topBar.removeFromLeft(layout_ == Layout::Mini ? 95 : compact ? 120 : 180));
    // A1-D1: the View / Live-Edit switch is visible in every layout, next to the device.
    liveEditButton_.setButtonText(mini ? "Live" : "Live-Edit");
    liveEditButton_.setBounds(topBar.removeFromLeft(mini ? 56 : 92).reduced(3, 1));
    // G2 6.2: 36 px showed "S..." in Mini; Settings duplicates the Device button there too.
    settingsButton_.setBounds(topBar.removeFromRight(layout_ == Layout::Full ? 86 : 0));
    syncPill_.setBounds(topBar.removeFromRight(layout_ == Layout::Mini ? 36 : compact ? 140 : 210).reduced(4, 2));
    receiveButton_.setBounds(topBar.removeFromRight(75).reduced(3, 1));
    sendButton_.setBounds(topBar.removeFromRight(64).reduced(3, 1));
    saveAsButton_.setButtonText(mini ? "As" : "Save As");
    saveAsButton_.setBounds(topBar.removeFromRight(mini ? 64 : 86).reduced(3, 1));
    saveAsButton_.setTooltip("Save As: always creates a new patch id from the current working state");
    saveButton_.setBounds(topBar.removeFromRight(60).reduced(3, 1));
    dirtyIndicator_.setBounds(topBar.removeFromRight(18));
    patchName_.setBounds(topBar.reduced(8, 1));

    auto transportBar = getLocalBounds().removeFromTop(top).withTop(60).reduced(10, 6);
    stopButton_.setButtonText(patternLab_.playing() ? (mini ? "ST" : "Stop") : (mini ? "GO" : "Start"));
    stopButton_.setBounds(transportBar.removeFromLeft(mini ? 64 : 90).reduced(3, 1));
    playbackSource_.setBounds(transportBar.removeFromLeft(mini ? 170 : 230).reduced(3, 1));
    playbackStatus_.setBounds(transportBar.reduced(8, 1));
    playbackStatus_.setMinimumHorizontalScale(0.65f);

    auto body = getLocalBounds().withTrimmedTop(top);
    // G2 6.2: save/load/send/recovery messages had 220 px (Full), 110 px (Compact) or no
    // room at all (Mini) in the top bar and were cut or invisible. They now have a strip
    // of their own across the window in every layout.
    transferStatus_.setBounds(body.removeFromBottom(statusStripHeight).reduced(10, 2));
    if (reconnectSheet_.isVisible()) reconnectSheet_.setBounds(body.removeFromTop(34).reduced(6, 3));
    else reconnectSheet_.setBounds({});
    auto nav = body.removeFromLeft(navWidth).reduced(6, 10);
    const int buttonHeight = 38;
    for (auto* button : {&performanceButton_, &soundButton_, &effectsButton_, &libraryButton_, &deviceButton_, &patternLabButton_}) {
        button->setBounds(nav.removeFromTop(buttonHeight).reduced(2));
        button->setButtonText(layout_ == Layout::Mini
            ? (button == &performanceButton_ ? "P" : button == &soundButton_ ? "S" : button == &effectsButton_ ? "E" : button == &libraryButton_ ? "L" : button == &deviceButton_ ? "D" : "PL")
            : (button == &performanceButton_ ? "Performance" : button == &soundButton_ ? "Sound" : button == &effectsButton_ ? "Effects" : button == &libraryButton_ ? "Library" : button == &deviceButton_ ? "Device" : "Pattern Lab"));
    }
    // E3/U2: global Start/Stop and source live in the header; Panic stays separate.
    panicButton_.setButtonText(mini ? "PN" : "Panic");
    panicButton_.setBounds(nav.removeFromTop(buttonHeight).reduced(2));
    // G2 6.2: Mini has no monitor button; diagnostics alone owns monitor and test host.
    if (diagnosticsMode_ && !mini) monitorToggle_.setBounds(nav.removeFromBottom(36).reduced(2));
    else monitorToggle_.setBounds({});
    testHost_.setButtonText(mini ? "" : "Test Host: Cutoff");
    if (diagnosticsMode_) testHost_.setBounds(nav.removeFromBottom(36).reduced(2));
    else testHost_.setBounds({});

    if (monitorHeight > 0) monitor_.setBounds(body.removeFromBottom(monitorHeight).reduced(8));
    else monitor_.setBounds({});
    monitor_.setVisible(monitorHeight > 0);
    if (inspectorWidth > 0) {
        inspector_.setBounds(body.removeFromRight(inspectorWidth).reduced(8));
    } else if (diagnosticsMode_ && compact && inspectorVisible_) {
        // AC13: a side column next to the content, not an overlay on top of it.
        inspector_.setBounds(body.removeFromRight(276).reduced(8));
    } else {
        inspector_.setBounds({});
    }
    const auto contentBounds = body.reduced(10);
    viewport_.setBounds(contentBounds);
    libraryPanel_.setBounds(contentBounds);
    deviceViewport_.setBounds(contentBounds);
    patternLabView_.setBounds(contentBounds);
    {
        // AC13: diagnostics reserves capability rows; normal mode omits them before scrolling.
        const int required = diagnosticsMode_ ? 28 + 370 + 176 + 150 : 28 + 216 + 150;
        const bool scroll = required > contentBounds.getHeight();
        devicePanel_.setBounds(0, 0, contentBounds.getWidth() - (scroll ? deviceViewport_.getScrollBarThickness() : 0),
                               std::max(contentBounds.getHeight(), required));
    }

    libraryViewport_.setBounds(libraryPanel_.getLocalBounds());
    const int libraryContentHeight = 630;
    const bool libraryScroll = libraryContentHeight > libraryViewport_.getHeight();
    libraryContent_.setSize(std::max(100, libraryViewport_.getWidth() - (libraryScroll ? libraryViewport_.getScrollBarThickness() : 0)),
                            libraryContentHeight);
    auto lib = libraryContent_.getLocalBounds().reduced(14);
    libraryTitle_.setBounds(lib.removeFromTop(42));
    auto searchRow = lib.removeFromTop(38);
    favoritesOnly_.setBounds(searchRow.removeFromRight(140).reduced(6, 3));
    search_.setBounds(searchRow.reduced(0, 3));
    if (libraryProblems_.getText().isNotEmpty()) libraryProblems_.setBounds(lib.removeFromTop(24));
    else libraryProblems_.setBounds({});
    patchList_.setBounds(lib.removeFromTop(42).reduced(0, 3));
    completeness_.setBounds(lib.removeFromTop(32));
    selectedName_.setBounds(lib.removeFromTop(38).reduced(0, 3));
    tags_.setBounds(lib.removeFromTop(38).reduced(0, 3));
    category_.setBounds(lib.removeFromTop(38).reduced(0, 3));
    notes_.setBounds(lib.removeFromTop(38).reduced(0, 3));
    favorite_.setBounds(lib.removeFromTop(30));
    auto actionRow = lib.removeFromTop(38);
    loadButton_.setBounds(actionRow.removeFromLeft(120).reduced(2));
    renameButton_.setBounds(actionRow.removeFromLeft(90).reduced(2));
    duplicateButton_.setBounds(actionRow.removeFromLeft(95).reduced(2));
    trashButton_.setBounds(actionRow.removeFromLeft(85).reduced(2));
    auto trashRow = lib.removeFromTop(38);
    metadataButton_.setBounds(trashRow.removeFromLeft(100).reduced(2));
    restoreButton_.setBounds(trashRow.removeFromLeft(100).reduced(2));
    trashList_.setBounds(trashRow.reduced(2));
    compareText_.setBounds(lib.withHeight(145).reduced(0, 6));

    auto device = devicePanel_.getLocalBounds().reduced(14);
    connectionTitle_.setBounds(device.removeFromTop(44));
    inputPorts_.setBounds(device.removeFromTop(38).reduced(0, 3));
    outputPorts_.setBounds(device.removeFromTop(38).reduced(0, 3));
    auto deviceButtons = device.removeFromTop(42);
    refreshPortsButton_.setBounds(deviceButtons.removeFromLeft(130).reduced(2));
    connectButton_.setBounds(deviceButtons.removeFromLeft(100).reduced(2));
    readButton_.setBounds(deviceButtons.removeFromLeft(150).reduced(2));
    // G2 6.2: the read result had only what the button row left over (74 px at 900); own row.
    readStatus_.setBounds(device.removeFromTop(24).reduced(2, 1));
    autoReconnect_.setBounds(device.removeFromTop(30));
    clockTitle_.setBounds(device.removeFromTop(30).reduced(0, 2));
    clockSourceBox_.setBounds(device.removeFromTop(38).reduced(0, 3));
    clockPorts_.setBounds(device.removeFromTop(38).reduced(0, 3));
    clockStatus_.setBounds(device.removeFromTop(44).reduced(2, 1));
    if (diagnosticsMode_) {
        expertMode_.setBounds(device.removeFromTop(30));
        auto timeout = device.removeFromTop(46);
        timeoutLabel_.setBounds(timeout.removeFromLeft(100));
        timeoutSlider_.setBounds(timeout.removeFromLeft(280));
        auto exportRow = device.removeFromTop(38);
        exportButton_.setBounds(exportRow.removeFromLeft(160).reduced(2));
        exportStatus_.setBounds(device.removeFromTop(40).reduced(2, 1)); // two lines: it carries a folder path
    } else {
        for (auto* component : {static_cast<juce::Component*>(&expertMode_), static_cast<juce::Component*>(&timeoutLabel_),
                                static_cast<juce::Component*>(&timeoutSlider_), static_cast<juce::Component*>(&exportButton_),
                                static_cast<juce::Component*>(&exportStatus_)})
            component->setBounds({});
    }
    if (diagnosticsMode_) capabilityText_.setBounds(device.reduced(0, 8));
    else capabilityText_.setBounds({});

    auto inspect = inspector_.getLocalBounds().reduced(8);
    inspectorTitle_.setBounds(inspect.removeFromTop(36));
    resendButton_.setBounds(inspect.removeFromBottom(38).reduced(2));
    inspectorText_.setBounds(inspect.reduced(0, 4));
    updateViewport();
}

void MainComponent::timerCallback() {
    tickAt(std::chrono::steady_clock::now(), juce::Time::getMillisecondCounterHiRes());
}

void MainComponent::tickAt(std::chrono::steady_clock::time_point now, double nowMs) {
    hostParameters_.tick(now);
    engine_.tick(now);
    if (diagnosticsMode_ && testHost_.getToggleState()) {
        testHostPhase_ += 0.16;
        if (testHostPhase_ >= juce::MathConstants<double>::twoPi)
            testHostPhase_ -= juce::MathConstants<double>::twoPi;
        hostParameters_.setNormalized("tb3.cutoff", 0.5 + std::sin(testHostPhase_) * 0.5, now);
    }
    // R2 F10-UI: only a lost connection is restored, only to the earlier session's ports.
    if (reconnectPolicy_.shouldAttempt(autoReconnect_.getToggleState(), transport_.isOpen(), selectionMatchesSession(),
                                       juce::Time::getMillisecondCounterHiRes(),
                                       static_cast<double>(engine_.timingPolicy().reconnectInterval.count())))
        engine_.reconnect();
    if (nowMs - clockSupervisedAtMs_ >= 500.0) { // same interval as the TB-3 connection check
        clockSupervisedAtMs_ = nowMs;
        superviseClockInput(transport_.enumeratePorts(), now, nowMs);
    }
    performanceGrid_.refresh(nowMs);
    soundGrid_.refresh(nowMs);
    effectsGrid_.refresh(nowMs);
    if (engine_.extendedLayerEnabled()) extendedGrid_.refresh(nowMs);
    refreshInspector();
    refreshStatus();
    refreshTransportControls();
    // Timer runs at 10 Hz; the interval is the documented autosave loss boundary.
    if (++autosaveTicks_ >= static_cast<int>(tb3::library::autosaveInterval.count()) * 10) {
        autosaveTicks_ = 0;
        autosave();
    }
    if (diagnosticsMode_ && !engine_.patternPlaybackActive() && !patternLab_.player().playing()
        && !engine_.largeTransferActive()) {
        if (++diagnosticLogTicks_ >= 10) {
            diagnosticLogTicks_ = 0;
            (void)writeSessionLogAutomatically();
        }
    } else {
        diagnosticLogTicks_ = 0;
    }
}

void MainComponent::refreshTransportControls() {
    const bool playing = patternLab_.playing();
    const auto source = patternLab_.playbackSource();
    const bool available = source == "TB3" || (source == "A" ? patternLab_.hasPattern() : patternLab_.hasCandidate());
    const bool released = !diagnosticsMode_ || patternLab_.player().hardwarePlaybackReleased();
    stopButton_.setEnabled(playing || (patternLab_.identityConfirmed() && available && released));
    stopButton_.setButtonText(playing ? (layout_ == Layout::Mini ? "ST" : "Stop") : (layout_ == Layout::Mini ? "GO" : "Start"));
    stopButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(playing ? 0xff63332f : 0xff244b3d));
    playbackSource_.setSelectedId(source == "TB3" ? 1 : source == "B" ? 3 : 2, juce::dontSendNotification);
    playbackSource_.setItemEnabled(3, patternLab_.hasCandidate());
    const auto label = source == "TB3" ? juce::String::fromUTF8("TB-3 · interner Sequencer") : juce::String::fromUTF8("Pattern Lab · ") + source;
    const bool external = patternLab_.clockSource() == tb3::patternlab::Controller::ClockSource::External;
    auto state = playing && source == "TB3" ? " · START GESENDET · UNBESTÄTIGT"
                     : playing && external && !patternLab_.externalFollowing() ? " · BEREIT · wartet auf externen Start"
                     : playing ? (external ? " · LÄUFT (extern)" : " · LÄUFT") : " · bereit/gestoppt";
    // The TB-3 transport under external sync is a relay: armed, nothing is confirmed by the device.
    if (external && playing && source == "TB3") state = " · CLOCK-WEITERLEITUNG · UNBESTÄTIGT";
    playbackStatus_.setText(label + juce::String::fromUTF8(state) + (external ? juce::String::fromUTF8(" · ") + patternLab_.externalStatus().text : juce::String()),
                            juce::dontSendNotification);
    refreshClockStatus();
    playbackStatus_.setColour(juce::Label::textColourId, juce::Colour(playing ? productAccent : textMuted));
}

void MainComponent::showView(View view) {
    view_ = view;
    libraryPanel_.setVisible(view == View::Library);
    deviceViewport_.setVisible(view == View::Device);
    patternLabView_.setVisible(view == View::PatternLab); // E3: playback continues while hidden
    viewport_.setVisible(view == View::Performance || view == View::Sound || view == View::Effects);
    if (view == View::Performance) viewport_.setViewedComponent(&performanceGrid_, false);
    if (view == View::Sound) viewport_.setViewedComponent(&soundPanel_, false);
    if (view == View::Effects) viewport_.setViewedComponent(&effectsGrid_, false);
    performanceButton_.setToggleState(view == View::Performance, juce::dontSendNotification);
    soundButton_.setToggleState(view == View::Sound, juce::dontSendNotification);
    effectsButton_.setToggleState(view == View::Effects, juce::dontSendNotification);
    libraryButton_.setToggleState(view == View::Library, juce::dontSendNotification);
    deviceButton_.setToggleState(view == View::Device, juce::dontSendNotification);
    patternLabButton_.setToggleState(view == View::PatternLab, juce::dontSendNotification);
    updateViewport();
}

void MainComponent::selectParameter(const std::string& id) {
    selectedParameter_ = id;
    refreshInspector();
}

void MainComponent::setLiveEdit(bool on) {
    liveEdit_ = on;
    liveEditButton_.setToggleState(on, juce::dontSendNotification);
    liveEditButton_.setTooltip(on
        ? juce::String::fromUTF8("Live-Edit AN: Klick auf Schalter/Typwähler und Ziehen an Reglern ändern den Wert "
                                 "und senden ihn sofort an die TB-3. Klicken schaltet zurück auf Betrachten.")
        : diagnosticsMode_
            ? juce::String::fromUTF8("Betrachten: Klicks wählen nur aus und zeigen den Wert im Inspector; es wird "
                                     "nichts gesendet. Klicken schaltet Live-Edit ein. Das Mausrad ändert nie Werte.")
            : juce::String::fromUTF8("Betrachten: Klicks wählen nur aus; es wird nichts gesendet. Klicken schaltet "
                                     "Live-Edit ein. Das Mausrad ändert nie Werte."));
    // The development test host and "send my value again" also write; they follow the same switch.
    testHost_.setEnabled(diagnosticsMode_ && on);
    if (!on && testHost_.getToggleState()) {
        testHost_.setToggleState(false, juce::dontSendNotification);
        hostParameters_.endAutomation("tb3.cutoff");
    }
    for (auto* grid : {&performanceGrid_, &soundGrid_, &effectsGrid_, &extendedGrid_})
        grid->refresh(juce::Time::getMillisecondCounterHiRes());
    refreshInspector();
}

void MainComponent::refreshPorts() {
    // Re-enumerates the lists only; the open transport and the chosen ports stay as they are.
    const auto ports = transport_.enumeratePorts();
    tb3::ui::refreshPortSelection(inputSelection_, inputPorts_, ports);
    tb3::ui::refreshPortSelection(outputSelection_, outputPorts_, ports);
    tb3::ui::refreshPortSelection(clockSelection_, clockPorts_, ports);
    if (!clockPortChosenByUser_) {
        // No port is guessed for the clock: it stays unselected until the user picks one.
        clockSelection_.chosenId.reset();
        clockSelection_.chosenName.clear();
        clockPorts_.setSelectedId(0, juce::dontSendNotification);
        clockPorts_.setTextWhenNothingSelected(juce::String::fromUTF8("Clock-Eingang: (bitte w\xC3\xA4hlen)"));
    }
    if (clockSourceBox_.getSelectedId() == 2) {
        // Re-open while idle so that a replugged device is picked up; never disturb playback.
        if (!patternLab_.playing()) clockPort_.close();
        openClockPort();
    }
}

void MainComponent::saveClockSettings() const {
    auto* settings = new juce::DynamicObject();
    settings->setProperty("source", clockSourceBox_.getSelectedId() == 2 ? "external" : "internal");
    if (clockPortChosenByUser_ && clockSelection_.chosenId) {
        settings->setProperty("portId", juce::String::fromUTF8(clockSelection_.chosenId->c_str()));
        settings->setProperty("portName", juce::String::fromUTF8(clockSelection_.chosenName.c_str()));
    }
    const juce::File file(juce::String((dataRoot() / "clock-source.json").wstring().c_str()));
    (void)file.getParentDirectory().createDirectory();
    (void)file.replaceWithText(juce::JSON::toString(juce::var(settings)));
}

void MainComponent::restoreClockSettings() {
    const juce::File file(juce::String((dataRoot() / "clock-source.json").wstring().c_str()));
    const auto settings = juce::JSON::parse(file.loadFileAsString()); // void when absent or damaged
    const auto name = settings.getProperty("portName", "").toString();
    auto id = settings.getProperty("portId", "").toString().toStdString();
    if (!id.empty() && name.isNotEmpty()) {
        // Identifiers can change between systems or reinstalls: a unique name is the fallback.
        std::vector<std::string> byName;
        bool present = false;
        for (const auto& port : transport_.enumeratePorts()) {
            if (!port.input) continue;
            present = present || port.identifier == id;
            if (juce::String::fromUTF8(port.name.c_str()) == name) byName.push_back(port.identifier);
        }
        if (!present && byName.size() == 1) id = byName.front();
        clockPortChosenByUser_ = true;
        clockSelection_.chosenId = id;
        clockSelection_.chosenName = name.toStdString();
        tb3::ui::refreshPortSelection(clockSelection_, clockPorts_, transport_.enumeratePorts());
    }
    if (settings.getProperty("source", "").toString() != "external") return;
    clockSourceBox_.setSelectedId(2, juce::dontSendNotification);
    applyClockSource();
}

void MainComponent::applyClockSource() {
    if (clockSourceBox_.getSelectedId() == 2) {
        patternLab_.setClockSource(tb3::patternlab::Controller::ClockSource::External);
        openClockPort();
    } else {
        patternLab_.setClockSource(tb3::patternlab::Controller::ClockSource::Internal);
        clockPort_.close(); // frees the port for other applications
        patternLab_.setClockPortOpen(false);
        clockNote_.clear();
    }
}

void MainComponent::openClockPort() {
    const auto id = tb3::ui::selectedPortId(clockSelection_, clockPorts_);
    patternLab_.setClockPortOpen(false);
    if (!id) {
        clockPort_.close();
        clockNote_ = clockSelection_.chosenName.empty()
            ? juce::String::fromUTF8("Kein Clock-Eingang gew\xC3\xA4hlt")
            : juce::String::fromUTF8("Clock-Eingang nicht verf\xC3\xBCgbar: ") + juce::String::fromUTF8(clockSelection_.chosenName.c_str());
        return;
    }
    if (!clockPort_.isOpen() || clockPort_.identifier() != *id) {
        if (!clockPort_.open(*id)) {
            clockNote_ = juce::String::fromUTF8("Port nicht ge\xC3\xB6" "ffnet \xE2\x80\x93 vermutlich von einer anderen Anwendung belegt");
            return;
        }
    }
    clockNote_.clear();
    // Following the TB-3's own clock is allowed for A/B; relaying it back to the TB-3 would loop.
    patternLab_.setClockPortOpen(true, juce::String::fromUTF8(clockSelection_.chosenName.c_str()).startsWithIgnoreCase("TB-3"));
}

void MainComponent::superviseClockInput(const std::vector<studio::midi::MidiPort>& ports,
                                        std::chrono::steady_clock::time_point now, double nowMs) {
    using Action = tb3::ui::ClockInputRecovery::Action;
    if (clockSourceBox_.getSelectedId() != 2 || !clockPortChosenByUser_ || !clockSelection_.chosenId) {
        clockRecovery_.reset();
        return;
    }
    const std::string id = *clockSelection_.chosenId;
    // When the TB-3's own port is the clock input, its connection comes first: taking the port
    // while the session is still down could block the reconnect.
    if (id == engine_.sessionInputId() && !transport_.isOpen() && !clockPort_.isOpen()) return;
    std::vector<std::string> inputs;
    for (const auto& port : ports)
        if (port.input) inputs.push_back(port.identifier);
    const bool listed = std::find(inputs.begin(), inputs.end(), id) != inputs.end();
    const auto action = clockRecovery_.observe(inputs, listed, clockPort_.isOpen(),
                                               patternLab_.externalClock().snapshot(now).signal, nowMs);
    if (action == Action::None) return;
    const auto name = clockSelection_.chosenName;
    clockPort_.close();
    tb3::ui::refreshPortSelection(clockSelection_, clockPorts_, ports);
    openClockPort(); // closed port: opens it when listed, otherwise names it as unavailable
    const bool open = clockPort_.isOpen();
    const std::string event = action == Action::Close ? "Clock input lost: " + name + "; closed, waiting for its return"
        : open ? "Clock input reopened: " + name + "; reception only, nothing armed, started or sent"
        : action == Action::Reopen ? "Clock input could not be reopened: " + name + "; retrying" : std::string();
    if (!event.empty()) log_.add({studio::core::Clock::now(), studio::diagnostics::Direction::System, {}, event, std::nullopt});
}

void MainComponent::refreshClockStatus() {
    const auto status = patternLab_.externalStatus();
    clockStatus_.setText(clockNote_.isNotEmpty() ? clockNote_ : status.text, juce::dontSendNotification);
    clockStatus_.setColour(juce::Label::textColourId,
                           juce::Colour(clockNote_.isNotEmpty() ? hardError : status.signal ? productAccent : textMuted));
}

void MainComponent::connectOrDisconnect() {
    if (transport_.isOpen()) {
        reconnectPolicy_.noteUserDisconnect();
        // A user disconnect ends software notes or hardware FA/F8 with the normal
        // stop path first and flushes those messages before the engine closes.
        if (patternLab_.playing()) {
            patternLab_.stop(tb3::pattern::StopReason::User);
            (void)transport_.flush();
        }
        engine_.disconnect();
        return;
    }
    const auto in = tb3::ui::selectedPortId(inputSelection_, inputPorts_);
    const auto out = tb3::ui::selectedPortId(outputSelection_, outputPorts_);
    if (in && out) {
        reconnectPolicy_.noteUserConnect();
        if (!engine_.connect(*in, *out) && clockPort_.isOpen() && clockPort_.identifier() == *in)
            clockNote_ = juce::String::fromUTF8("Verbinden fehlgeschlagen: der TB-3-Eingang ist als Clock-Eingang ge\xC3\xB6" "ffnet \xE2\x80\x93 anderen Clock-Port w\xC3\xA4hlen");
    }
}

void MainComponent::mouseUp(const juce::MouseEvent& event) {
    // The reconnect diff is information only; dismissing it changes no value.
    if (event.eventComponent == &reconnectSheet_ && transport_.isOpen()) engine_.dismissReconnectDiff();
}

bool MainComponent::selectionMatchesSession() const {
    const auto in = tb3::ui::selectedPortId(inputSelection_, inputPorts_);
    const auto out = tb3::ui::selectedPortId(outputSelection_, outputPorts_);
    return in && out && !engine_.sessionInputId().empty() && *in == engine_.sessionInputId()
        && *out == engine_.sessionOutputId();
}

void MainComponent::refreshLibrary() {
    const auto previousPath = selectedEntry_ ? selectedEntry_->sourcePath : std::filesystem::path {};
    auto report = library_.searchReport(search_.getText().toStdString(), std::nullopt, favoritesOnly_.getToggleState());
    searchResults_ = std::move(report.patches);
    searchEntries_ = std::move(report.entries);
    juce::String problems, problemDetail;
    if (!report.unreadable.empty()) {
        problems = juce::String(static_cast<int>(report.unreadable.size()))
            + (report.unreadable.size() == 1 ? " Patchdatei nicht lesbar: " : " Patchdateien nicht lesbar: ");
        for (std::size_t i = 0; i < report.unreadable.size(); ++i) {
            const auto utf8 = report.unreadable[i].path.filename().u8string();
            const auto name = juce::String::fromUTF8(reinterpret_cast<const char*>(utf8.c_str()));
            problems += (i ? ", " : "") + name;
            problemDetail += name + ": " + juce::String::fromUTF8(report.unreadable[i].error.c_str()) + "\n";
        }
    }
    if (problems != libraryProblems_.getText()) {
        libraryProblems_.setText(problems, juce::dontSendNotification);
        libraryProblems_.setTooltip(problemDetail.trim());
        for (const auto& file : report.unreadable)
            log_.add({studio::core::Clock::now(), studio::diagnostics::Direction::System, {},
                      "Library file not readable, not listed: " + juce::File(file.path.wstring().c_str()).getFileName().toStdString() + " (" + file.error + ")",
                      std::nullopt});
        resized();
    }
    patchList_.clear(juce::dontSendNotification);
    int id = 1;
    int selectedIndex = -1;
    const auto displayNames = tb3::ui::libraryDisplayNames(searchEntries_); // UX-002: equal names stay distinguishable
    for (std::size_t index = 0; index < searchEntries_.size(); ++index) {
        patchList_.addItem(juce::String::fromUTF8(displayNames[index].c_str()), id++);
        if (!previousPath.empty() && searchEntries_[index].sourcePath == previousPath) selectedIndex = static_cast<int>(index);
    }
    if (selectedIndex >= 0) patchList_.setSelectedItemIndex(selectedIndex, juce::dontSendNotification);
    patchList_.onChange();
    refreshTrash();
}

void MainComponent::refreshTrash() {
    trashEntries_ = library_.trash();
    trashList_.clear(juce::dontSendNotification);
    int id = 1;
    for (const auto& entry : trashEntries_)
        trashList_.addItem(juce::String::fromUTF8(entry.originalName.c_str()), id++);
    trashList_.setTextWhenNothingSelected(trashEntries_.empty() ? "Trash is empty" : juce::String(static_cast<int>(trashEntries_.size())) + " item(s) in Trash");
    if (!trashEntries_.empty()) trashList_.setSelectedItemIndex(0, juce::dontSendNotification);
    restoreButton_.setEnabled(!trashEntries_.empty());
}

void MainComponent::refreshLibraryComparison() {
    if (!currentPatch_) {
        compareText_.setText("Selection only compares. Load explicitly to change the working state.", false);
        return;
    }
    const auto differences = tb3::library::compare(*currentPatch_, state_, engine_.extendedLayerEnabled());
    std::ostringstream out;
    out << "Compare: patch / working / trust\n";
    if (differences.empty()) out << "No differences.";
    for (const auto& difference : differences) {
        out << difference.parameter << ": "
            << (difference.patchValue ? std::to_string(*difference.patchValue) : "–") << " / "
            << (difference.currentValue ? std::to_string(*difference.currentValue) : "–") << " / "
            << studio::core::toString(difference.currentConfidence) << '\n';
    }
    compareText_.setText(out.str(), false);
}

void MainComponent::showLibraryStatus(const juce::String& message, const juce::String& detail, bool error) {
    transferStatus_.setColour(juce::Label::textColourId, juce::Colour(error ? hardError : observed));
    transferStatus_.setText(message, juce::dontSendNotification);
    transferStatus_.setTooltip(detail);
}

void MainComponent::clearPatchReference() {
    referencePatchId_.clear();
    referencePatchName_.clear();
    referencePatchPath_.clear();
    referencePatchDigest_.clear();
}

void MainComponent::adoptPatchReference(const tb3::library::LibraryEntry& entry) {
    referencePatchId_ = entry.patch.metadata.id;
    referencePatchName_ = entry.patch.metadata.name;
    referencePatchPath_ = entry.sourcePath;
    referencePatchDigest_ = entry.digest;
    workingMetadata_ = entry.patch.metadata;
}

bool MainComponent::workingStateUnsaved() const {
    if (receivedUnsaved_) return true;
    // Hardware acceptance 12.12.2026: the running TB-3 sequencer reports Pattern Slide/Accent on every
    // step. Such device output is no sound setting and never an unsaved change.
    for (const auto& [id, value] : state_.snapshot())
        if (value.dirty && !tb3::protocol::deviceOutputOnly(engine_.registry().byId(id))) return true;
    return false;
}

bool MainComponent::localChangesUnsaved() const {
    if (receivedUnsaved_) return true;
    // A value the TB-3 reported itself (knob turned on the device) is taken over again by Receive.
    for (const auto& [id, value] : state_.snapshot())
        if (value.dirty && value.confidence != studio::core::Confidence::Observed
            && !tb3::protocol::deviceOutputOnly(engine_.registry().byId(id)))
            return true;
    return false;
}

void MainComponent::logWorkflow(const std::string& text) {
    // Hardware acceptance 12.12.2026: Receive, Load and Save decisions belong in the session log,
    // otherwise a later Save target cannot be traced back to the action that set it.
    log_.add({studio::core::Clock::now(), studio::diagnostics::Direction::System, {}, "Workflow: " + text, std::nullopt});
}

tb3::library::PatchMetadata MainComponent::metadataFromEditors() const {
    auto metadata = selectedEntry_ ? selectedEntry_->patch.metadata : tb3::library::PatchMetadata {};
    metadata.name = selectedName_.getText().toStdString();
    metadata.category = category_.getText().toStdString();
    metadata.notes = notes_.getText().toStdString();
    metadata.tags.clear();
    auto rawTags = juce::StringArray::fromTokens(tags_.getText(), ",", "\"");
    for (auto tag : rawTags) {
        tag = tag.trim();
        if (tag.isNotEmpty()) metadata.tags.insert(tag.toStdString());
    }
    metadata.favorite = favorite_.getToggleState();
    return metadata;
}

void MainComponent::savePatch() {
    if (referencePatchId_.empty() || referencePatchPath_.empty()
        || patchName_.getText() != juce::String::fromUTF8(referencePatchName_.c_str())) {
        savePatchAs();
        return;
    }
    std::optional<tb3::library::LibraryEntry> expected;
    try {
        expected = library_.verify(referencePatchPath_, referencePatchDigest_);
    } catch (const std::exception&) {
        clearPatchReference();
        savePatchAs();
        return;
    }
    const auto name = patchName_.getText().isEmpty() ? juce::String("Untitled") : patchName_.getText();
    const auto target = juce::String::fromUTF8(expected->patch.metadata.name.c_str());
    if (!confirmReplace_ || !confirmReplace_("Replace '" + target + "' with the current working state?\n\n"
            "The previous file version will be kept in Trash. Selecting another library entry does not change this target.")) {
        showLibraryStatus("Save abgebrochen · Arbeitsstand und Datei unverändert", {}, true);
        logWorkflow("Save cancelled at the replace question for '" + expected->patch.metadata.name + "'; nothing written");
        return;
    }
    auto patch = engine_.captureCurrentPatch(expected->patch.metadata.id, name.toStdString());
    patch.metadata = workingMetadata_;
    patch.metadata.id = expected->patch.metadata.id;
    patch.metadata.name = name.toStdString();
    const auto outcome = tb3::ui::replacePatchAndAdoptReference(engine_, library_, *expected, patch);
    if (!outcome.saved) {
        showLibraryStatus("Save failed · previous file and working state unchanged", juce::String::fromUTF8(outcome.error.c_str()), true);
        log_.add({studio::core::Clock::now(), studio::diagnostics::Direction::System, {},
                  "Library replace failed: " + outcome.error, std::nullopt});
        return;
    }
    adoptPatchReference(*outcome.entry);
    receivedUnsaved_ = false;
    selectedEntry_ = *outcome.entry;
    currentPatch_ = outcome.entry->patch;
    logWorkflow("Save replaced '" + expected->patch.metadata.name + "' (reference set by an earlier Load or Save) -> "
                + outcome.entry->sourcePath.filename().string());
    showLibraryStatus("Saved · " + target, juce::File(outcome.entry->sourcePath.wstring().c_str()).getFullPathName());
    refreshLibrary();
}

void MainComponent::savePatchAs() {
    const auto name = patchName_.getText().isEmpty() ? juce::String("Untitled") : patchName_.getText();
    // UX-002: a second preset under an existing name only on purpose.
    try {
        if (tb3::ui::patchNameTaken(name.toStdString(), library_.searchReport("").entries)
            && (!confirmDuplicateName_
                || !confirmDuplicateName_(juce::String::fromUTF8(tb3::ui::duplicateNameQuestion(name.toStdString()).c_str())))) {
            logWorkflow("Save As cancelled: name '" + name.toStdString() + "' already exists; nothing written");
            showLibraryStatus(juce::String::fromUTF8("Save abgebrochen · Name schon vorhanden, nichts gespeichert"),
                              juce::String::fromUTF8("Gib dem Preset einen anderen Namen oder bestätige das gleichnamige Speichern."), true);
            return;
        }
    } catch (const std::exception&) {
        // An unreadable library listing never blocks saving a new, independent file.
    }
    auto patch = engine_.captureCurrentPatch({}, name.toStdString());
    patch.metadata = workingMetadata_;
    patch.metadata.id.clear();
    patch.metadata.name = name.toStdString();
    patch.metadata.createdAt.clear(); // a new file gets its own creation time
    patch.metadata.modifiedAt.clear();
    const auto outcome = tb3::ui::createPatchAndAdoptReference(engine_, library_, patch);
    if (!outcome.saved) {
        showLibraryStatus("Save As failed · no file changed", juce::String::fromUTF8(outcome.error.c_str()), true);
        log_.add({studio::core::Clock::now(), studio::diagnostics::Direction::System, {},
                  "Library Save As failed: " + outcome.error, std::nullopt});
        return;
    }
    adoptPatchReference(*outcome.entry);
    receivedUnsaved_ = false;
    selectedEntry_ = *outcome.entry;
    currentPatch_ = outcome.entry->patch;
    logWorkflow("Save created the new preset '" + name.toStdString() + "' -> " + outcome.entry->sourcePath.filename().string());
    showLibraryStatus("Saved as new · " + name,
                      juce::String::fromUTF8(outcome.entry->patch.metadata.id.c_str()) + " · "
                          + juce::File(outcome.entry->sourcePath.wstring().c_str()).getFullPathName());
    refreshLibrary();
}

void MainComponent::duplicatePatch() {
    if (!selectedEntry_) return;
    try {
        const auto verified = library_.verify(selectedEntry_->sourcePath, selectedEntry_->digest);
        auto copy = library_.duplicate(verified, verified.patch.metadata.name + " Copy");
        selectedEntry_ = copy;
        currentPatch_ = copy.patch;
        showLibraryStatus("Duplicated saved patch · working state unchanged",
                          juce::File(copy.sourcePath.wstring().c_str()).getFullPathName());
        refreshLibrary();
    } catch (const std::exception& error) {
        showLibraryStatus("Duplicate failed · source unchanged", juce::String::fromUTF8(error.what()), true);
    }
}

void MainComponent::trashPatch() {
    if (!selectedEntry_) return;
    const auto name = juce::String::fromUTF8(selectedEntry_->patch.metadata.name.c_str());
    if (!confirmTrash_ || !confirmTrash_("Move '" + name + "' to Trash?\n\nThe working state is kept and no MIDI is sent.")) return;
    try {
        const auto sourcePath = selectedEntry_->sourcePath;
        const auto trashed = library_.moveToTrash(*selectedEntry_);
        if (referencePatchPath_ == sourcePath) clearPatchReference();
        selectedEntry_.reset();
        currentPatch_.reset();
        showLibraryStatus("Moved to Trash · " + name, juce::File(trashed.path.wstring().c_str()).getFullPathName());
        refreshLibrary();
    } catch (const std::exception& error) {
        showLibraryStatus("Move to Trash failed · original unchanged", juce::String::fromUTF8(error.what()), true);
    }
}

void MainComponent::restorePatch() {
    const int index = trashList_.getSelectedItemIndex();
    if (index < 0 || index >= static_cast<int>(trashEntries_.size())) return;
    auto conflict = tb3::library::RestoreConflict::Abort;
    const auto& entry = trashEntries_[static_cast<std::size_t>(index)];
    if (std::filesystem::exists(entry.originalPath)) {
        if (!confirmRestoreKeepBoth_ || !confirmRestoreKeepBoth_(juce::String::fromUTF8(entry.originalName.c_str())
                + " already exists. Keep both by restoring under a new filename? Abort leaves both files untouched.")) {
            showLibraryStatus("Restore abgebrochen · beide Dateien bleiben erhalten");
            return;
        }
        conflict = tb3::library::RestoreConflict::KeepBoth;
    }
    try {
        auto restored = library_.restore(entry, conflict);
        selectedEntry_ = restored;
        currentPatch_ = restored.patch;
        showLibraryStatus("Restored · working state unchanged", juce::File(restored.sourcePath.wstring().c_str()).getFullPathName());
        refreshLibrary();
    } catch (const std::exception& error) {
        showLibraryStatus("Restore failed · both files kept", juce::String::fromUTF8(error.what()), true);
    }
}

void MainComponent::renamePatch() {
    if (!selectedEntry_) return;
    try {
        auto metadata = selectedEntry_->patch.metadata;
        metadata.name = selectedName_.getText().toStdString();
        if (metadata.name.empty()) throw std::invalid_argument("Patch name is empty");
        const auto oldPath = selectedEntry_->sourcePath;
        auto renamed = library_.updateMetadata(*selectedEntry_, metadata);
        if (referencePatchPath_ == oldPath) {
            referencePatchPath_ = renamed.sourcePath;
            referencePatchDigest_ = renamed.digest;
            referencePatchId_ = renamed.patch.metadata.id;
            referencePatchName_ = renamed.patch.metadata.name;
        }
        selectedEntry_ = renamed;
        currentPatch_ = renamed.patch;
        showLibraryStatus("Renamed saved patch · id and working state unchanged");
        refreshLibrary();
    } catch (const std::exception& error) {
        showLibraryStatus("Rename failed · original unchanged", juce::String::fromUTF8(error.what()), true);
    }
}

void MainComponent::saveMetadata() {
    if (!selectedEntry_) return;
    try {
        const auto oldPath = selectedEntry_->sourcePath;
        auto updated = library_.updateMetadata(*selectedEntry_, metadataFromEditors());
        if (referencePatchPath_ == oldPath) {
            referencePatchPath_ = updated.sourcePath;
            referencePatchDigest_ = updated.digest;
            referencePatchId_ = updated.patch.metadata.id;
            referencePatchName_ = updated.patch.metadata.name;
        }
        selectedEntry_ = updated;
        currentPatch_ = updated.patch;
        showLibraryStatus("Metadata saved · device data and working state unchanged");
        refreshLibrary();
    } catch (const std::exception& error) {
        showLibraryStatus("Metadata save failed · original unchanged", juce::String::fromUTF8(error.what()), true);
    }
}

// R2 F08: restore the working state from the recovery file, locally and
// unconfirmed. A defective file is moved aside and the app starts without it;
// the app never connects or writes as part of this.
void MainComponent::restoreRecoveryAtStartup() {
    const auto recovery = library_.loadRecovery();
    const auto report = [this](bool problem, const std::string& message, const std::string& detail) {
        transferStatus_.setColour(juce::Label::textColourId, juce::Colour(problem ? hardError : textMuted));
        transferStatus_.setText(juce::String::fromUTF8(message.c_str()), juce::dontSendNotification);
        transferStatus_.setTooltip(juce::String::fromUTF8(detail.c_str()));
        log_.add({studio::core::Clock::now(), studio::diagnostics::Direction::System, {}, message + " " + detail, std::nullopt});
    };
    if (recovery.status == tb3::library::RecoveryStatus::None) return;
    if (recovery.status == tb3::library::RecoveryStatus::Corrupt) {
        report(true, "Recovery-Datei defekt \xC2\xB7 Start ohne Wiederherstellung",
               recovery.error + (recovery.quarantinedAs.empty() ? std::string(" (could not be moved aside)")
                                                                : " -> " + recovery.quarantinedAs.filename().string()));
        return;
    }
    try {
        const auto restored = engine_.restoreRecovery(*recovery.snapshot);
        referencePatchId_ = recovery.snapshot->referenceId;
        referencePatchName_ = recovery.snapshot->referenceName;
        referencePatchDigest_ = recovery.snapshot->referenceDigest;
        referencePatchPath_ = recovery.snapshot->referenceFile.empty() ? std::filesystem::path {}
            : library_.root() / std::filesystem::path(juce::String::fromUTF8(recovery.snapshot->referenceFile.c_str()).toWideCharPointer());
        if (!referencePatchName_.empty()) patchName_.setText(juce::String::fromUTF8(referencePatchName_.c_str()), false);
        report(false, "Arbeitsstand wiederhergestellt \xC2\xB7 " + std::to_string(restored) + " Werte unbest\xC3\xA4tigt",
               recovery.legacy ? "legacy autosave (no pending context)" : "");
    } catch (const std::exception& error) {
        const auto aside = library_.quarantineRecovery();
        report(true, "Recovery verworfen \xC2\xB7 Start ohne Wiederherstellung",
               std::string(error.what()) + (aside.empty() ? std::string() : " -> " + aside.filename().string()));
    }
}

void MainComponent::autosave() {
    try {
        library_.saveRecovery(tb3::library::captureRecovery(state_, engine_.registry(), engine_.extendedLayerEnabled(),
            referencePatchId_, referencePatchName_,
            referencePatchPath_.empty() ? std::string() : juce::File(referencePatchPath_.wstring().c_str()).getFileName().toStdString(),
            referencePatchDigest_));
        autosaveFailing_ = false;
    } catch (const std::exception& error) {
        // Never silent (R2 F08): logged every time, shown once per failure streak.
        log_.add({studio::core::Clock::now(), studio::diagnostics::Direction::System, {},
                  std::string("Autosave failed; previous recovery file kept: ") + error.what(), std::nullopt});
        if (!autosaveFailing_ && isTimerRunning()) {
            transferStatus_.setColour(juce::Label::textColourId, juce::Colour(hardError));
            transferStatus_.setText("Autosave fehlgeschlagen \xC2\xB7 letzter g\xC3\xBCltiger Stand bleibt",
                                    juce::dontSendNotification);
            transferStatus_.setTooltip(juce::String::fromUTF8(error.what()));
        }
        autosaveFailing_ = true;
    }
}

void MainComponent::loadPatch() {
    // UX-001 Load: the saved preset becomes the working state (target) and, where the whole-patch
    // transfer is released, it is transferred to the TB-3 after one confirmation.
    if (!currentPatch_) return;
    // Review fix: Load replaces the working state, so unsaved changes (or a received sound not yet
    // stored) are only discarded after an explicit confirmation. Cancel changes nothing.
    if (workingStateUnsaved()
        && (!confirmLoadReplaces_
            || !confirmLoadReplaces_(juce::String::fromUTF8(tb3::ui::loadReplacesWorkingQuestion(
                   patchName_.getText().toStdString(), currentPatch_->metadata.name).c_str())))) {
        showLibraryStatus(juce::String::fromUTF8("Load abgebrochen · Arbeitsstand unverändert"),
                          juce::String::fromUTF8("Ungespeicherte Änderungen vorher mit Save oder Save As sichern."));
        logWorkflow("Load of '" + currentPatch_->metadata.name + "' cancelled at the unsaved-changes question; working state '"
                    + patchName_.getText().toStdString() + "' kept");
        return;
    }
    const auto replacedName = patchName_.getText().toStdString();
    const bool replacedUnsaved = workingStateUnsaved();
    try {
        std::optional<tb3::library::LibraryEntry> verified;
        if (selectedEntry_) verified = library_.verify(selectedEntry_->sourcePath, selectedEntry_->digest);
        engine_.loadPreset(verified ? verified->patch : *currentPatch_);
        if (verified) {
            selectedEntry_ = *verified;
            currentPatch_ = verified->patch;
            adoptPatchReference(*verified);
        } else {
            clearPatchReference();
            referencePatchId_ = currentPatch_->metadata.id;
            referencePatchName_ = currentPatch_->metadata.name;
            workingMetadata_ = currentPatch_->metadata;
        }
        receivedUnsaved_ = false;
        logWorkflow("Load '" + currentPatch_->metadata.name + "' replaced the working state '" + replacedName + "'"
                    + (replacedUnsaved ? " (unsaved changes discarded after confirmation)" : "")
                    + "; Save now targets this preset");
    } catch (const std::exception& error) {
        transferStatus_.setColour(juce::Label::textColourId, juce::Colour(hardError));
        transferStatus_.setText("Load rejected \xC2\xB7 nothing changed", juce::dontSendNotification);
        transferStatus_.setTooltip(juce::String::fromUTF8(error.what()));
        return;
    }
    patchName_.setText(juce::String::fromUTF8(currentPatch_->metadata.name.c_str()), false);
    const auto loaded = *currentPatch_;
    const auto mode = tb3::ui::loadTransfer(engine_, transport_.isOpen());
    if (mode == tb3::ui::LoadTransfer::Transfer && confirmLoadTransfer_
        && confirmLoadTransfer_(juce::String::fromUTF8(tb3::ui::loadConfirmText(loaded).c_str()))) {
        loadTransferPatch_ = loaded;
        transferPatch(loaded, juce::String::fromUTF8(("Load \xE2\x80\x9E" + loaded.metadata.name + "\xE2\x80\x9C").c_str()));
        return;
    }
    // Local only: say plainly that the TB-3 still plays its previous sound.
    receiveFeedbackShown_ = true; // an older Send result must not overwrite this status
    transferStatus_.setColour(juce::Label::textColourId, juce::Colour(textMuted));
    transferStatus_.setText(juce::String::fromUTF8(
        (tb3::ui::loadLocalStatusText(mode, loaded.metadata.name) + tb3::ui::partialNote(loaded)).c_str()), juce::dontSendNotification);
    transferStatus_.setTooltip(juce::String::fromUTF8(tb3::ui::loadLocalDetailText(mode, loaded).c_str()));
}

void MainComponent::sendPatch() {
    if (!engine_.patchSendReleased()) {
        // G2 closing decision: no whole-patch send from this build (the engine refuses too).
        transferStatus_.setColour(juce::Label::textColourId, juce::Colour(hardError));
        transferStatus_.setText(juce::String::fromUTF8("Send gesperrt \xC2\xB7 nichts gesendet"), juce::dontSendNotification);
        transferStatus_.setTooltip(sendLockedTooltip());
        return;
    }
    // R2 F03: the global Send always transmits a fresh snapshot of the visible
    // working state. A library selection (currentPatch_) is only a browse/compare
    // target and is never sent implicitly; it reaches the device only after an
    // explicit Load made it the working state.
    loadTransferPatch_.reset();
    transferPatch(engine_.captureCurrentPatch("working", patchName_.getText().toStdString()), "Send");
}

void MainComponent::transferPatch(const tb3::library::Patch& patch, const juce::String& label) {
    receiveFeedbackShown_ = false;
    transferLabel_ = label;
    transferStatus_.setColour(juce::Label::textColourId, juce::Colour(textMuted));
    transferStatus_.setTooltip({});
    lastSendUnreadable_ = tb3::ui::unreadableSendValues(engine_.registry(), patch);
    sendFeedbackLogged_ = false;
    sendVerifyAborted_ = false;
    engine_.sendToDevice(patch);
    refreshSendFeedback();
}

juce::String MainComponent::sendLockedTooltip() {
    return juce::String::fromUTF8("Gesperrt: Das Senden eines ganzen Patches ist in diesem Stand nicht freigegeben. "
                                  "Einzelne Regler schreiben nur bei eingeschaltetem Live-Edit.");
}

void MainComponent::refreshSendFeedback() {
    // AC06: verified blocks and values that cannot be read back are named separately.
    const auto progress = engine_.sendProgress();
    if (progress.totalMessages == 0 || receiveFeedbackShown_) return;
    // H4 review: a disconnect while sent blocks still wait for their read-back ends those reads
    // for good (also after a reconnect). From then on they are unconfirmed, until the next Send.
    if (!transport_.isOpen() && !progress.incomplete) {
        for (const auto block : progress.sentBlocks)
            if (!progress.verifiedBlocks.contains(block) && !progress.verifyFailedBlocks.contains(block))
                sendVerifyAborted_ = true;
    }
    auto feedback = tb3::ui::sendFeedback(progress, engine_.registry(), state_, lastSendUnreadable_,
                                          sendVerifyAborted_);
    if (loadTransferPatch_) {
        // UX-001: Load names the preset and reports its EFFECT target separately (or that it is not part of it).
        const auto effect = tb3::ui::loadEffectTargetText(*loadTransferPatch_, engine_, feedback.finished);
        feedback.status += " \xC2\xB7 " + effect;
        feedback.detail += "\n" + effect;
        if (loadTransferPatch_->deviceData.effectAssignment && effect.find("NICHT") != std::string::npos)
            feedback.unconfirmed = true;
    }
    const auto label = transferLabel_.isEmpty() ? juce::String() : transferLabel_ + juce::String::fromUTF8(" · ");
    transferStatus_.setColour(juce::Label::textColourId,
                              juce::Colour(feedback.unconfirmed ? hardError : feedback.finished ? observed : textMuted));
    transferStatus_.setText(label + juce::String::fromUTF8(feedback.status.c_str()), juce::dontSendNotification);
    transferStatus_.setTooltip(juce::String::fromUTF8(feedback.detail.c_str()));
    if ((feedback.finished || progress.incomplete) && !sendFeedbackLogged_) {
        sendFeedbackLogged_ = true;
        log_.add({studio::core::Clock::now(), studio::diagnostics::Direction::System, {},
                  "Send finished: " + feedback.status + "\n" + feedback.detail, std::nullopt});
    }
}

void MainComponent::receivePatch() {
    // Receive = the existing "Read all readable" path; the result is the working state, not a file.
    if (receiveFlow_.active() || !tb3::ui::ReceiveFlow::canStart(engine_, transport_.isOpen())) return;
    // UX-001: Receive replaces the working state; ask only when unsaved edits would be lost.
    if (localChangesUnsaved() && (!confirmReceiveReplaces_
                  || !confirmReceiveReplaces_(juce::String::fromUTF8(
                      tb3::ui::receiveReplacesWorkingQuestion(patchName_.getText().toStdString()).c_str())))) {
        showLibraryStatus(juce::String::fromUTF8("Receive abgebrochen · Arbeitsstand unverändert"));
        logWorkflow("Receive cancelled at the unsaved-changes question");
        return;
    }
    if (!receiveFlow_.start(engine_, transport_.isOpen())) return;
    receiveFeedbackShown_ = true;
    transferStatus_.setColour(juce::Label::textColourId, juce::Colour(textMuted));
    transferStatus_.setText(juce::String::fromUTF8(
        tb3::ui::receiveRunningText(tb3::ui::officialBlockCount(engine_.registry())).c_str()),
        juce::dontSendNotification);
    transferStatus_.setTooltip({});
    refreshReceiveStatus(true);
}

void MainComponent::refreshReceiveStatus(bool connected) {
    // UX-002: a received sound is named after the device and the time, never after the working state.
    const auto baseName = receiveFlow_.active() ? tb3::ui::receiveBaseName(std::time(nullptr)) : std::string();
    if (const auto outcome = receiveFlow_.poll(engine_, state_, library_, connected, baseName)) {
        const bool saved = outcome->result == tb3::ui::ReceiveResult::Received;
        const auto detail = juce::String::fromUTF8(tb3::ui::receiveDetailText(*outcome).c_str());
        transferStatus_.setColour(juce::Label::textColourId, juce::Colour(saved ? observed : hardError));
        transferStatus_.setText(juce::String::fromUTF8(tb3::ui::receiveStatusText(*outcome).c_str()),
                                juce::dontSendNotification);
        transferStatus_.setTooltip(detail);
        if (saved) {
            // Review fix: Receive writes no file. The working state has no saved reference any more,
            // so Save creates a new preset and never replaces the preset loaded before.
            clearPatchReference();
            workingMetadata_ = outcome->patch->metadata;
            workingMetadata_.id.clear();
            receivedUnsaved_ = true;
            patchName_.setText(juce::String::fromUTF8(outcome->patch->metadata.name.c_str()), false);
            logWorkflow("Receive took the TB-3 sound into the editor as '" + outcome->patch->metadata.name
                        + "' (not saved; no Save target until Save creates a new preset)");
        } else {
            logWorkflow(tb3::ui::receiveStatusText(*outcome));
        }
        if (showReceiveResult_) showReceiveResult_(saved, detail);
    }
    receiveButton_.setEnabled(!receiveFlow_.active() && tb3::ui::ReceiveFlow::canStart(engine_, connected));
    // I1: large transfers are locked while a software pattern plays.
    const bool patternRunning = engine_.patternPlaybackActive();
    const bool sendReleased = engine_.patchSendReleased();
    sendButton_.setEnabled(sendReleased && !patternRunning);
    sendButton_.setTooltip(!sendReleased ? sendLockedTooltip()
                           : patternRunning ? juce::String("Gesperrt: Pattern Lab spielt (erst Stop)") : juce::String());
    if (patternRunning) receiveButton_.setTooltip("Gesperrt: Pattern Lab spielt (erst Stop)");
    else receiveButton_.setTooltip({});
}

void MainComponent::startReadAll() {
    if (!transport_.isOpen() || readAllActive_) return;
    readAllStartedAt_ = studio::core::Clock::now();
    readAbortShown_ = false;
    engine_.startInitialRead();
    readAllActive_ = engine_.connectionState() == studio::core::ConnectionState::Reading;
    readStatus_.setColour(juce::Label::textColourId, juce::Colour(textMuted));
    readStatus_.setText(juce::String::fromUTF8(
        tb3::ui::readAllRunningText(tb3::ui::officialBlockCount(engine_.registry())).c_str()),
        juce::dontSendNotification);
    refreshReadAllStatus(true);
}

void MainComponent::refreshReadAllStatus(bool connected) {
    if (readAllActive_) {
        if (!connected) {
            readAllActive_ = false;
            readAbortShown_ = true;
            readAbortedAt_ = studio::core::Clock::now();
            readStatus_.setColour(juce::Label::textColourId, juce::Colour(hardError));
            readStatus_.setText(juce::String::fromUTF8(tb3::ui::readAllAbortedText().c_str()), juce::dontSendNotification);
        } else if (engine_.connectionState() != studio::core::ConnectionState::Reading) {
            readAllActive_ = false;
            const auto summary = tb3::ui::summarizeReadAll(engine_.registry(), state_,
                                                           engine_.extendedLayerEnabled(), readAllStartedAt_);
            const bool complete = summary.blocksRead == summary.blocksTotal && summary.unknownRq1Readable == 0;
            readStatus_.setColour(juce::Label::textColourId, juce::Colour(complete ? observed : conflict));
            readStatus_.setText(juce::String::fromUTF8(tb3::ui::readAllResultText(summary).c_str()),
                                juce::dontSendNotification);
        }
    } else if (readAbortShown_ && connected && engine_.connectionState() != studio::core::ConnectionState::Reading) {
        // G2 5.3: the abort is history once a later connection has read blocks again (the
        // reconnect reads on its own, not through this button). Until then the notice stays.
        const auto summary = tb3::ui::summarizeReadAll(engine_.registry(), state_,
                                                       engine_.extendedLayerEnabled(), readAbortedAt_);
        if (summary.blocksRead > 0) {
            readAbortShown_ = false;
            const bool complete = summary.blocksRead == summary.blocksTotal && summary.unknownRq1Readable == 0;
            readStatus_.setColour(juce::Label::textColourId, juce::Colour(complete ? observed : conflict));
            readStatus_.setText(juce::String::fromUTF8(tb3::ui::readAllAfterReconnectText(summary).c_str()),
                                juce::dontSendNotification);
        }
    }
    readButton_.setEnabled(connected && !readAllActive_ && !engine_.patternPlaybackActive()
                           && engine_.connectionState() != studio::core::ConnectionState::Reading);
}

bool MainComponent::writeSessionLogAutomatically() {
    if (!diagnosticsMode_) return false;
    const auto revision = log_.revision();
    if (lastAutomaticallyWrittenLogRevision_ && revision == *lastAutomaticallyWrittenLogRevision_) return true;
    const auto text = log_.exportText(true);
    const auto root = juce::File(library_.root().string()).getParentDirectory();
    if (!root.getChildFile("session-log.txt").replaceWithText(text)) {
        exportStatus_.setColour(juce::Label::textColourId, juce::Colour(hardError));
        exportStatus_.setText("Automatische Log-Sicherung fehlgeschlagen: " + root.getFullPathName(),
                              juce::dontSendNotification);
        return false;
    }
    lastAutomaticallyWrittenLogRevision_ = revision;
    return true;
}

void MainComponent::exportDiagnostics() {
    if (!diagnosticsMode_) return;
    capabilities_.setSessionContext({tb3SourceBuildId(), juce::SystemStats::getOperatingSystemName().toStdString(),
                                     engine_.sessionInputId(), engine_.sessionOutputId(),
                                     tb3::engine::toString(engine_.identityStatus())});
    const auto root = juce::File(library_.root().string()).getParentDirectory();
    juce::StringArray failed;
    if (!root.getChildFile("capability-report.txt").replaceWithText(capabilities_.exportText()))
        failed.add("capability-report.txt");
    if (!root.getChildFile("session-log.txt").replaceWithText(log_.exportText(expertMode_.getToggleState())))
        failed.add("session-log.txt");
    const auto time = juce::Time::getCurrentTime().toString(false, true, true, true);
    if (failed.isEmpty()) {
        exportStatus_.setColour(juce::Label::textColourId, juce::Colour(observed));
        exportStatus_.setText(juce::String("Exportiert ") + time + ": " + root.getFullPathName(),
                              juce::dontSendNotification);
        exportStatus_.setTooltip(root.getFullPathName());
        if (showExportResult_) showExportResult_(true, root, "capability-report.txt\nsession-log.txt\n\nGespeichert in:");
    } else {
        exportStatus_.setColour(juce::Label::textColourId, juce::Colour(hardError));
        exportStatus_.setText(juce::String("Export fehlgeschlagen ") + time + ": " + failed.joinIntoString(", "),
                              juce::dontSendNotification);
        exportStatus_.setTooltip(root.getFullPathName());
        if (showExportResult_) showExportResult_(false, root, "Nicht geschrieben: " + failed.joinIntoString(", ") + "\n\nZielordner:");
    }
}

// Hardware acceptance 12.12.2026: the folder path was cut off in a plain message box. It now sits in a
// read-only text field (select and copy) next to "Pfad kopieren" and "Ordner öffnen".
void MainComponent::showExportDialog(bool ok, const juce::File& folder, const juce::String& message) {
    auto* window = new juce::AlertWindow(ok ? juce::String("Diagnose exportiert") : juce::String("Diagnose-Export fehlgeschlagen"),
                                         message, ok ? juce::MessageBoxIconType::InfoIcon : juce::MessageBoxIconType::WarningIcon, this);
    window->addTextEditor("path", folder.getFullPathName());
    if (auto* path = window->getTextEditor("path")) {
        path->setReadOnly(true);
        path->setCaretVisible(true);
        path->setSelectAllWhenFocused(true);
    }
    window->addButton(juce::String::fromUTF8("Ordner öffnen"), 1);
    window->addButton("Pfad kopieren", 2);
    window->addButton("OK", 0, juce::KeyPress(juce::KeyPress::returnKey), juce::KeyPress(juce::KeyPress::escapeKey));
    window->enterModalState(true, juce::ModalCallbackFunction::create([folder](int choice) {
        exportDialogAction(choice, folder);
    }), true);
}

void MainComponent::exportDialogAction(int choice, const juce::File& folder) {
    if (choice == 1) {
        const auto log = folder.getChildFile("session-log.txt");
        if (log.existsAsFile()) log.revealToUser(); // Explorer opens the folder with the log selected
        else folder.startAsProcess();
    } else if (choice == 2) {
        juce::SystemClipboard::copyTextToClipboard(folder.getFullPathName());
    }
}

void MainComponent::refreshInspector() {
    if (!state_.contains(selectedParameter_)) return;
    const auto& definition = engine_.registry().byId(selectedParameter_);
    const auto current = state_.get(selectedParameter_);
    std::ostringstream out;
    out << definition.technicalName << "\n\nValue: "
        << (current.workingValue ? std::to_string(*current.workingValue) : std::string("–"))
        << "\nTrust: " << studio::core::toString(current.confidence)
        << "\nSource: " << studio::core::toString(current.source)
        << "\nPending: " << (current.pending ? "yes" : "no")
        << "\nDirty: " << (current.dirty ? "yes" : "no")
        // AC5/R08: a value outside the loaded patch has no reference.
        << "\nReference: " << (current.outsideReference ? std::string("not in loaded patch")
                                : current.presetReferenceValue ? std::to_string(*current.presetReferenceValue)
                                                               : std::string("\xE2\x80\x93"))
        // AC03: when the value last changed.
        << "\nChanged: " << studio::diagnostics::formatTimestamp(current.lastChangedAt);
    if (diagnosticsMode_ && definition.liveEndpoint)
        out << "\nEditor → Device: " << studio::core::toString(definition.liveEndpoint->hostToDevice);
    if (current.conflict) {
        out << "\n\nConflict\nIntended: " << *current.intendedValue
            << "\nObserved device: " << *current.observedDeviceValue;
    }
    if (diagnosticsMode_ && expertMode_.getToggleState()) {
        out << "\n\nOfficial protocol";
        if (definition.cc) out << "\nCC: " << static_cast<int>(*definition.cc);
        if (definition.address) out << "\nAddress: " << definition.address->hex();
    }
    out << "\n\nHistory";
    for (const auto& entry : current.history)
        out << "\n• " << studio::diagnostics::formatTimestamp(entry.timestamp) << " "
            << studio::core::toString(entry.source) << " / " << studio::core::toString(entry.confidence)
            << ": " << (entry.value ? std::to_string(*entry.value) : "–") << " — " << entry.detail;
    if (!liveEdit_) out << "\n\nBetrachten: nichts wird gesendet. Zum Ändern Live-Edit einschalten.";
    inspectorText_.setText(out.str(), false);
    resendButton_.setEnabled(liveEdit_ && current.intendedValue.has_value() && engine_.canUserSet(selectedParameter_));
}

void MainComponent::refreshStatus() {
    const bool connected = transport_.isOpen();
    const auto syncSummary = engine_.syncSummary();
    if (connected) { everConnected_ = true; reconnectPolicy_.noteConnected(); }
    // R2 F10/R16: lost/manual connection notice, or the read-only reconnect diff.
    const auto diffText = tb3::ui::reconnectDiffText(engine_.reconnectDiff(), engine_.registry());
    const bool showSheet = (!connected && everConnected_) || (connected && !diffText.empty());
    if (!connected && everConnected_) {
        reconnectSheet_.setText(juce::String::fromUTF8(tb3::ui::connectionSheetText(
                                    reconnectPolicy_, autoReconnect_.getToggleState(), selectionMatchesSession()).c_str()),
                                juce::dontSendNotification);
        reconnectSheet_.setTooltip({});
    } else if (showSheet) {
        const auto firstLine = diffText.substr(0, diffText.find('\n'));
        reconnectSheet_.setText(juce::String::fromUTF8(firstLine.c_str()), juce::dontSendNotification);
        reconnectSheet_.setTooltip(juce::String::fromUTF8(diffText.c_str()) + "\n\nClick to dismiss");
    }
    reconnectSheet_.setVisible(showSheet);
    if (showSheet != sheetVisible_) {
        sheetVisible_ = showSheet;
        resized(); // R2 F12: visibility alone did not lay the sheet out
    }
    // R2 F11/AC02: green only for a TB-3 identity confirmed in this session.
    const auto chip = tb3::ui::deviceChip(connected, engine_.identityStatus());
    deviceChip_.setText(juce::String::fromUTF8(chip.text.c_str()), juce::dontSendNotification);
    deviceChip_.setTooltip(juce::String::fromUTF8(chip.tooltip.c_str()));
    deviceChip_.setColour(juce::Label::textColourId,
                          juce::Colour(chip.tone == tb3::ui::ChipTone::Confirmed ? productAccent
                                       : chip.tone == tb3::ui::ChipTone::Pending ? conflict
                                       : chip.tone == tb3::ui::ChipTone::Error   ? hardError
                                                                                 : textMuted));
    syncPill_.setText(layout_ == Layout::Mini ? (connected ? "●" : "○") : syncSummary, juce::dontSendNotification);
    syncPill_.setTooltip(juce::String::fromUTF8(syncSummary.c_str())); // AC13: the Mini dot explains itself
    syncPill_.setColour(juce::Label::textColourId,
                        juce::Colour(!connected ? hardError : syncSummary == "Abweichung erkannt" ? conflict : observed));
    extendedLayerPanel_.setReadAvailable(connected && !engine_.patternPlaybackActive());
    refreshReadAllStatus(connected);
    connectButton_.setButtonText(connected ? "Disconnect" : "Connect");
    refreshReceiveStatus(connected);
    refreshTransportControls();
    refreshSendFeedback();
    const bool dirty = workingStateUnsaved();
    dirtyIndicator_.setText(dirty ? "●" : "", juce::dontSendNotification);
    dirtyIndicator_.setTooltip(dirty ? "Ungespeicherte Änderungen" : juce::String());
    // Inbound MIDI (e.g. idle Clock) grows the log without bound; re-laying out the whole log
    // in the TextEditor on every tick starved the message thread until Windows marked it hung.
    // The monitor renders only the bounded tail, only when the log changed, pinned to the newest line.
    // AC11: the standard view never shows CC numbers, addresses or RQ1/DT1.
    if (diagnosticsMode_ && monitorVisible_
        && tb3::ui::refreshMidiMonitor(monitor_, log_, expertMode_.getToggleState(), monitorFeed_)
        && !expertMode_.getToggleState()) {
        monitor_.setText(juce::String::fromUTF8(tb3::ui::redactProtocolTerms(monitor_.getText().toStdString()).c_str()), false);
        monitor_.moveCaretToEnd();
    }
    if (diagnosticsMode_) {
        // R2 F13: the capability export names the build, platform, ports and identity it came from.
        capabilities_.setSessionContext({tb3SourceBuildId(), juce::SystemStats::getOperatingSystemName().toStdString(),
                                         engine_.sessionInputId(), engine_.sessionOutputId(),
                                         tb3::engine::toString(engine_.identityStatus())});
        capabilityText_.setText(expertMode_.getToggleState() ? juce::String(capabilities_.exportText())
                                                             : juce::String::fromUTF8(tb3::ui::capabilitySummaryText(capabilities_).c_str()),
                                false);
    }
    if (view_ == View::Library) refreshLibraryComparison();
}

void MainComponent::updateViewport() {
    if (!viewport_.isVisible()) return;
    const int width = std::max(100, viewport_.getWidth() - 14);
    if (view_ == View::Sound) {
        const int soundHeight = soundGrid_.layoutForWidth(width);
        soundGrid_.setBounds(0, 0, width, soundHeight);
        int total = soundHeight;
        const int panelHeight = extendedLayerPanel_.heightForWidth(width - 32) + 10;
        extendedLayerPanel_.setBounds(8, total, width - 16, panelHeight);
        total += panelHeight;
        if (engine_.extendedLayerEnabled()) {
            const int headingHeight = juce::GlyphArrangement::getStringWidth(extendedHeading_.getFont(), extendedHeading_.getText())
                                          > 0.8f * static_cast<float>(width - 26) ? 44 : 26;
            extendedHeading_.setBounds(8, total, width - 16, headingHeight);
            total += headingHeight;
            const int extendedHeight = extendedGrid_.layoutForWidth(width);
            extendedGrid_.setBounds(0, total, width, extendedHeight);
            total += extendedHeight;
        } else {
            extendedHeading_.setBounds({});
            extendedGrid_.setBounds({});
        }
        soundPanel_.setSize(width, total);
        return;
    }
    ParameterGrid* grid = view_ == View::Effects ? &effectsGrid_ : &performanceGrid_;
    grid->setSize(width, grid->layoutForWidth(width));
}
