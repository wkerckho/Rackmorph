// Renders the editor with a demo project to PNG files, without a host:
//     RackMorphSnapshot [output folder]
// The images are the screenshots of the manual (docs/manual/images).
#include "../Source/PluginEditor.h"
#include <cstdio>

namespace
{
constexpr double kSr = 48000.0;
constexpr int kBlock = 480;

struct DemoHead : juce::AudioPlayHead
{
    double ppq = 0.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setPpqPosition (ppq); i.setBpm (120.0); i.setIsPlaying (true);
        i.setTimeSignature (TimeSignature { 4, 4 });
        return i;
    }
};

void demoProject (RackMorphProcessor& p)
{
    auto set = [&p] (int slot, std::initializer_list<std::pair<int, float>> values)
    {
        for (const auto& v : values) p.setSlotParam (slot, v.first, v.second);
    };

    p.setSlotName (1, "Warm Verse");
    set (1, { { rm::HpfFreq, 45.f }, { rm::LpfFreq, 15500.f }, { rm::EqLowGain, 2.5f }, { rm::EqLmGain, -2.f }, { rm::EqHighGain, 2.f },
              { rm::Drive, 32.f }, { rm::DriveType, 1.f }, { rm::Width, 110.f }, { rm::SendReverb, 18.f }, { rm::SendComp, 24.f },
              { rm::CompThresh, -24.f }, { rm::CompScHp, 90.f }, { rm::EqHighBell, 1.f }, { rm::MonoBass, 120.f } });

    p.setSlotName (2, "Lo-Fi Radio");
    set (2, { { rm::FilterMode, 1.f }, { rm::BpFreq, 1100.f }, { rm::BpQ, 1.4f }, { rm::BpSlope, 1.f }, { rm::EqLmGain, 4.f },
              { rm::Drive, 54.f }, { rm::Width, 55.f }, { rm::SendSat, 35.f }, { rm::SendMod, 22.f } });

    p.setSlotName (3, "Air Lift");
    set (3, { { rm::HpfFreq, 120.f }, { rm::EqHmGain, 2.5f }, { rm::EqHmFreq, 4500.f }, { rm::EqHighGain, 5.5f },
              { rm::Width, 140.f }, { rm::SendReverb, 34.f }, { rm::SendDelayB, 20.f } });

    p.setSlotName (4, "Sub Punch");
    set (4, { { rm::LpfFreq, 11000.f }, { rm::EqLowGain, 5.f }, { rm::EqLowFreq, 65.f }, { rm::Drive, 38.f }, { rm::DriveLoKeep, 1.f },
              { rm::SendComp, 55.f }, { rm::Width, 85.f } });

    p.setSlotName (5, "Dub Echo");
    set (5, { { rm::HpfFreq, 180.f }, { rm::LpfFreq, 6800.f }, { rm::LpfRes, 1.5f }, { rm::Drive, 28.f }, { rm::SendDelay, 65.f },
              { rm::SendReverb, 32.f }, { rm::TapDelay, 2.f } });

    const std::pair<double, int> nodes[] = { { 0.0, 1 }, { 8.0, 1 }, { 12.0, 2 }, { 16.0, 3 }, { 22.0, 4 }, { 26.0, 5 }, { 30.0, 1 } };
    const int curves[] = { 0, 4, 0, 1, 2, 3, 0 };
    for (int i = 0; i < 7; ++i)
    {
        const int id = p.addNode (nodes[i].first, nodes[i].second);
        p.setNodeTransition (id, curves[i]);
    }
    p.addMarker (0.0, "Verse");
    p.addMarker (12.0, "Break");
    p.addMarker (16.0, "Chorus");
}

// Plays the demo up to `beat` so the meters, the morph state and the playhead show something.
void playTo (RackMorphProcessor& p, DemoHead& head, double beat)
{
    juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi;
    juce::Random rnd (1);
    const double perBlock = kBlock / kSr * 2.0;   // 120 BPM
    for (head.ppq = beat - 200 * perBlock; head.ppq < beat; head.ppq += perBlock)
    {
        for (int i = 0; i < kBlock; ++i)
        {
            const float s = 0.5f * (rnd.nextFloat() - 0.5f);
            buf.setSample (0, i, s); buf.setSample (1, i, s);
        }
        p.processBlock (buf, midi);
    }
}

juce::Button* findButton (juce::Component& c, const juce::String& name)
{
    if (auto* b = dynamic_cast<juce::Button*> (&c))
        if (b->getName() == name && b->isVisible()) return b;
    for (auto* child : c.getChildren())
        if (auto* b = findButton (*child, name)) return b;
    return nullptr;
}

bool click (juce::Component& editor, const juce::String& name)
{
    auto* b = findButton (editor, name);
    if (b == nullptr || b->onClick == nullptr) { std::printf ("button not found: %s\n", name.toRawUTF8()); return false; }
    b->onClick();
    return true;
}

bool save (juce::Component& editor, juce::Rectangle<int> area, const juce::File& file)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (150);   // let the editor's timer refresh the live read-outs
    // area is in the design coordinates; render at twice the size for sharp print
    const float zoom = (float) editor.getWidth() / (float) RackMorphProcessor::kDesignW;
    const auto image = editor.createComponentSnapshot ((area.toFloat() * zoom).toNearestInt(), true, 2.0f);
    file.deleteFile();
    juce::FileOutputStream out (file);
    const bool ok = out.openedOk() && juce::PNGImageFormat().writeImageToStream (image, out);
    std::printf ("%s %s\n", ok ? "wrote" : "FAILED", file.getFullPathName().toRawUTF8());
    return ok;
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? juce::String (argv[1]) : juce::String ("."));
    dir.createDirectory();

    RackMorphProcessor p;
    DemoHead head;
    p.setPlayHead (&head);
    p.prepareToPlay (kSr, kBlock);
    demoProject (p);
    p.selectedSlot = 1;
    p.editorWidth = 1133;   // 1.2 x the design width
    juce::AudioProcessor::TrackProperties track;
    track.name = "Drum Bus";
    p.updateTrackProperties (track);

    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
    editor->setVisible (true);
    playTo (p, head, 10.0);   // halfway through the S-curve morph from Warm Verse to Lo-Fi Radio
    p.sendChangeMessage();

    constexpr int w = RackMorphProcessor::kDesignW;
    const juce::Rectangle<int> all (0, 0, w, RackMorphProcessor::kDesignH);
    bool ok = save (*editor, all, dir.getChildFile ("01-overview.png"));
    ok = save (*editor, { 0, 0, w, 48 }, dir.getChildFile ("03-header.png")) && ok;
    ok = save (*editor, { 0, 48, w, 138 }, dir.getChildFile ("04-slot-cards.png")) && ok;
    ok = save (*editor, { 0, 188, w, 208 }, dir.getChildFile ("05-inspector.png")) && ok;
    ok = save (*editor, { 0, 400, w, 196 }, dir.getChildFile ("07-timeline.png")) && ok;

    ok = click (*editor, "Edit") && ok;
    ok = click (*editor, "Delay A") && ok;
    ok = save (*editor, all, dir.getChildFile ("06-fx-delay.png")) && ok;
    ok = click (*editor, "Crush Comp") && ok;
    ok = save (*editor, all, dir.getChildFile ("06-fx-comp.png")) && ok;

    editor.reset();
    p.setPlayHead (nullptr);
    return ok ? 0 : 1;
}
