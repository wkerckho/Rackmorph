#pragma once
#include "Components.h"
#include "TimelineView.h"
#include <array>

class RackMorphEditor : public juce::AudioProcessorEditor,
                        private juce::Timer,
                        private juce::ChangeListener
{
public:
    explicit RackMorphEditor (RackMorphProcessor&);
    ~RackMorphEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void refreshAll();

    RackMorphProcessor& proc;
    bool sizeTracking = false;   // only remember sizes once construction has finished
    ui::RMLookAndFeel lnf;
    juce::Component content;   // fixed 800x600 layout, scaled to the editor size
    ui::HeaderBar header;
    std::array<std::unique_ptr<ui::SlotCard>, 8> cards;
    ui::Inspector inspector;
    ui::TimelineView timeline;
    ui::FxBusEditor adv;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackMorphEditor)
};
