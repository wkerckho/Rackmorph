#include "PluginEditor.h"

RackMorphEditor::RackMorphEditor (RackMorphProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), header (p), inspector (p), timeline (p), adv (p)
{
    const int savedWidth = proc.editorWidth;   // read first: the calls below trigger resized(), which overwrites it
    setLookAndFeel (&lnf);

    addAndMakeVisible (content);
    content.addAndMakeVisible (header);
    for (int i = 0; i < 8; ++i)
    {
        cards[(size_t) i] = std::make_unique<ui::SlotCard> (proc, i + 1);
        content.addAndMakeVisible (*cards[(size_t) i]);
    }
    content.addAndMakeVisible (inspector);
    content.addAndMakeVisible (timeline);
    content.addChildComponent (adv);
    inspector.onAdvFx = [this] { adv.setVisible (true); adv.toFront (false); };
    setResizable (true, true);                       // adds the drag-to-resize corner
    setResizeLimits (640, 480, 1920, 1440);
    getConstrainer()->setFixedAspectRatio (800.0 / 600.0);
    const int w = juce::jlimit (640, 1920, savedWidth);   // remembered between editor openings / plug-in switches
    setSize (w, juce::roundToInt (w * 0.75));   // after all children exist: triggers resized()

    sizeTracking = true;
    proc.editorWidth = w;
    proc.addChangeListener (this);
    refreshAll();
    startTimerHz (30);
}

RackMorphEditor::~RackMorphEditor()
{
    stopTimer();
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void RackMorphEditor::paint (juce::Graphics& g)
{
    g.fillAll (ui::col::bg);
}

void RackMorphEditor::resized()
{
    if (getWidth() < 64 || getHeight() < 48) return;   // hosts may collapse the view while closing it; never build a degenerate transform

    header.setBounds (4, 2, 792, 44);
    const int cw = 95, gap = 4, x0 = 6;
    for (int i = 0; i < 8; ++i)
        cards[(size_t) i]->setBounds (x0 + i * (cw + gap), 50, cw, 134);
    inspector.setBounds (0, 188, 800, 208);
    timeline.setBounds (4, 402, 792, 192);
    adv.setBounds (0, 0, 800, 600);

    content.setBounds (0, 0, 800, 600);
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / 800.0f));
    if (sizeTracking) proc.editorWidth = juce::jlimit (640, 1920, getWidth());
}

void RackMorphEditor::changeListenerCallback (juce::ChangeBroadcaster*) { refreshAll(); }

void RackMorphEditor::refreshAll()
{
    for (auto& c : cards) { c->refresh(); c->repaint(); }
    inspector.refresh();
    timeline.refreshFromModel();
}

void RackMorphEditor::timerCallback()
{
    header.tick();
    inspector.tick();
    timeline.tick();
    adv.tick();

    const int a = proc.morphA.load(), b = proc.morphB.load();
    const float t = proc.morphT.load();
    const bool follow = proc.apvts.getRawParameterValue ("FollowTimeline")->load() > 0.5f;
    const int active = (int) proc.apvts.getRawParameterValue ("ActiveSlot")->load();
    for (int i = 0; i < 8; ++i)
    {
        const int s = i + 1;
        const float w = (a == s ? 1.f - t : 0.f) + (b == s ? t : 0.f);
        cards[(size_t) i]->tick (w, ! follow && active == s);
    }
}
