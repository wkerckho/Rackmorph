#pragma once
#include "UIKit.h"

namespace ui
{
// Automation timeline: one lane. Each node is a vertical line with a dot; the area up to the next node has the colour of the node's
// slot. During a transition a curve runs from the top to the bottom: below it the current slot, above it the next one.
class TimelineView : public juce::Component
{
public:
    explicit TimelineView (RackMorphProcessor& p) : proc (p), markerBtn ("+ Marker"), resetBtn ("Reset")
    {
        addAndMakeVisible (snapBox); addAndMakeVisible (zoomBox); addAndMakeVisible (markerBtn); addAndMakeVisible (resetBtn);
        resetBtn.setTooltip ("Clear all nodes and markers (slots are kept). Click twice to confirm.");
        resetBtn.onClick = [this]
        {
            if (resetArmed == 0) { resetArmed = 90; resetBtn.textOff = "Sure?"; resetBtn.textColOff = col::red; resetBtn.repaint(); return; }
            disarmReset(); proc.clearTimeline(); viewStart = 0.0; repaint();
        };
        snapBox.addItem ("Free", 1); snapBox.addItem ("1/4", 2); snapBox.addItem ("1/2", 3); snapBox.addItem ("1B", 4); snapBox.addItem ("4B", 5);
        for (int z : { 4, 8, 16, 32 }) zoomBox.addItem (juce::String (z), z);
        snapBox.onChange = [this]
        {
            static const double v[] = { 0.0, 0.25, 0.5, 1.0, 4.0 };
            proc.snapBeats = v[juce::jlimit (0, 4, snapBox.getSelectedId() - 1)];
        };
        zoomBox.onChange = [this] { proc.zoomBars = zoomBox.getSelectedId(); clampView(); repaint(); };
        markerBtn.onClick = [this] { proc.addMarker (snapBeat (proc.hostPpq.load()), "Section " + juce::String (proc.markers.size() + 1)); };

        addChildComponent (editor);
        editor.setFont (sans (10.f, true));
        editor.setInputRestrictions (24);
        editor.onReturnKey = [this] { commitEditor(); };
        editor.onEscapeKey = [this] { editor.setVisible (false); editingMarker = -1; };
        editor.onFocusLost = [this] { commitEditor(); };
    }

    void refreshFromModel()
    {
        static const double v[] = { 0.0, 0.25, 0.5, 1.0, 4.0 };
        int snapId = 1;
        for (int i = 0; i < 5; ++i) if (std::abs (v[i] - proc.snapBeats) < 1e-6) snapId = i + 1;
        snapBox.setSelectedId (snapId, juce::dontSendNotification);
        zoomBox.setSelectedId (proc.zoomBars, juce::dontSendNotification);
        repaint();
    }

    void disarmReset() { resetArmed = 0; resetBtn.textOff = "Reset"; resetBtn.textColOff = Colour (0xffa1a1aa); resetBtn.repaint(); }

    void tick()
    {
        if (resetArmed > 0 && --resetArmed == 0) disarmReset();   // the confirmation lapses after ~3 s
        // keep the cursor in view: while playing, and whenever the host moves it (e.g. locating while stopped)
        const double ppq = proc.hostPpq.load(), vis = visibleBeats();
        const bool moved = std::abs (ppq - lastPpq) > 1e-6;
        lastPpq = ppq;
        if ((proc.hostPlaying.load() || moved) && (ppq < viewStart || ppq >= viewStart + vis))
            viewStart = std::floor (ppq / vis) * vis;
        repaint();
    }

    void resized() override
    {
        const int w = getWidth();
        markerBtn.setBounds (w - 76, 3, 70, 18);
        resetBtn.setBounds (w - 358, 3, 56, 18);
        zoomBox.setBounds (w - 144, 3, 62, 18);
        snapBox.setBounds (w - 262, 3, 70, 18);
    }

    // ------------------------------------------------------------- geometry ----
    static constexpr int kToolbarH = 24, kMarkerY = 24, kMarkerH = 14, kRulerY = 38, kRulerH = 14, kCanvasY = 52, kGutter = 6;
    float canvasH() const { return (float) getHeight() - (float) kCanvasY - 4.f; }
    float canvasW() const { return (float) getWidth() - (float) kGutter - 6.f; }
    double barLen() const { return juce::jmax (1.0, proc.beatsPerBar.load()); }
    double visibleBeats() const { return barLen() * proc.zoomBars; }
    float beatToX (double b) const { return (float) kGutter + (float) ((b - viewStart) / visibleBeats()) * canvasW(); }
    double xToBeat (float x) const { return viewStart + (double) (x - (float) kGutter) / canvasW() * visibleBeats(); }
    double snapBeat (double b) const { return proc.snapBeats > 0.0 ? std::round (b / proc.snapBeats) * proc.snapBeats : b; }
    void clampView() { viewStart = juce::jmax (0.0, std::floor (viewStart / barLen()) * barLen()); }

    juce::Rectangle<float> lane() const { return { (float) kGutter, (float) kCanvasY, canvasW(), canvasH() }; }
    float dotY() const { return (float) kCanvasY + canvasH() * 0.5f; }
    // ------------------------------------------------------------------ paint ---
    void paint (Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (col::surface); g.fillRoundedRectangle (b, 6.f);
        g.setColour (col::border);  g.drawRoundedRectangle (b.reduced (0.5f), 6.f, 1.f);

        // status
        const int A = proc.morphA.load(), B = proc.morphB.load(); const float t = proc.morphT.load();
        auto nm = [this] (int s) { return s == 0 ? juce::String ("DRY") : "S" + juce::String (s); };
        juce::String status;
        if (A == B || t <= 0.f) status = "Active: " + (A == 0 ? juce::String ("Dry") : "Slot " + juce::String (A).paddedLeft ('0', 2));
        else status = "Morph: " + nm (A) + " -> " + nm (B) + " (" + juce::String (juce::roundToInt (t * 100.f)) + "%)";
        g.setColour (col::text); g.setFont (mono (10.f, true));
        g.drawText ("AUTOMATION TIMELINE", 10, 3, 140, 18, juce::Justification::centredLeft, false);
        g.setColour (proc.meta[juce::jlimit (0, 8, t >= 0.5f ? B : A)].colour);
        g.drawText (status, 156, 3, 240, 18, juce::Justification::centredLeft, false);
        g.setColour (col::dim); g.setFont (sans (8.5f, true));
        g.drawText ("SNAP", getWidth() - 296, 3, 32, 18, juce::Justification::centredRight, false);
        g.drawText ("BARS", getWidth() - 176, 3, 30, 18, juce::Justification::centredRight, false);

        // lane: Dry until the first node, then one block per node in the colour of its slot
        const float cx = (float) kGutter, cw = canvasW(), top = (float) kCanvasY, h = canvasH(), bottom = top + h;
        const auto& nodes = proc.nodes;
        auto fill = [this] (int s) { return proc.meta[s].colour.withAlpha (s == 0 ? 0.30f : 0.50f); };
        auto tint = [this] (int s) { return proc.meta[s].colour.interpolatedWith (juce::Colours::white, 0.55f); };
        auto label = [&] (int s, float x0, float x1)
        {
            x0 = juce::jmax (x0, cx);
            if (juce::jmin (x1, cx + cw) - x0 < 28.f) return;
            g.setColour (col::text); g.setFont (mono (9.f, true));
            g.drawText (s == 0 ? "DRY" : "S" + juce::String (s), (int) x0 + 6, (int) bottom - 18, 30, 14, juce::Justification::centredLeft, false);
        };

        g.saveState();
        g.reduceClipRegion (lane().toNearestInt());
        g.setColour (col::surface2); g.fillRect (lane());
        const float firstX = nodes.empty() ? cx + cw : beatToX (nodes.front().beat);
        if (firstX > cx) { g.setColour (fill (0)); g.fillRect (cx, top, firstX - cx, h); }

        std::vector<juce::Path> curves;
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            const auto& a = nodes[i];
            const bool last = i + 1 == nodes.size();
            const float x0 = beatToX (a.beat), x1 = last ? juce::jmax (x0, cx + cw) : beatToX (nodes[i + 1].beat);
            if (x1 < cx || x0 > cx + cw) continue;
            if (last || a.transition == 0 || nodes[i + 1].slot == a.slot)
            {
                g.setColour (fill (a.slot)); g.fillRect (x0, top, x1 - x0, h);
                continue;
            }
            juce::Path curve, below, above;
            curve.startNewSubPath (x0, top);
            for (int k = 1; k <= 48; ++k)
            {
                const float u = (float) k / 48.f;
                curve.lineTo (x0 + (x1 - x0) * u, top + h * rm::shapeCurve (u, a.transition));
            }
            below = curve; below.lineTo (x0, bottom); below.closeSubPath();
            above = curve; above.lineTo (x1, top);    above.closeSubPath();
            g.setColour (fill (a.slot));            g.fillPath (below);
            g.setColour (fill (nodes[i + 1].slot)); g.fillPath (above);
            curves.push_back (curve);
        }

        // beat and bar lines over the blocks
        const double bl = barLen(), vis = visibleBeats();
        for (double beat = std::floor (viewStart); beat <= viewStart + vis; beat += 1.0)
        {
            const bool isBar = std::fmod (beat, bl) < 1e-6;
            if (! isBar && proc.zoomBars > 8) continue;
            g.setColour (juce::Colours::white.withAlpha (isBar ? 0.16f : 0.06f));
            g.drawVerticalLine ((int) beatToX (beat), top, bottom);
        }
        g.setColour (col::text.withAlpha (0.8f));
        for (auto& c : curves) g.strokePath (c, juce::PathStrokeType (1.5f));

        // labels where the slot changes (and for the block at the left edge of the view)
        if (firstX > cx) label (0, cx, firstX);
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            const float x0 = beatToX (nodes[i].beat), x1 = i + 1 < nodes.size() ? beatToX (nodes[i + 1].beat) : cx + cw;
            const bool changes = i == 0 || nodes[i - 1].slot != nodes[i].slot;
            if (x1 > cx && (changes || x0 <= cx)) label (nodes[i].slot, x0, x1);
        }
        g.restoreState();

        // node lines and dots (clipped a little wider, so that a node on the first beat is not cut in half)
        g.saveState();
        g.reduceClipRegion (lane().withTrimmedLeft (-(float) kGutter).toNearestInt());
        for (auto& n : nodes)
        {
            const float x = beatToX (n.beat), y = dotY();
            if (x < cx - 1.f || x > cx + cw + 1.f) continue;
            g.setColour (tint (n.slot)); g.fillRect (x - 1.f, top, 2.f, h);
            g.setColour (proc.meta[n.slot].colour); g.fillEllipse (x - 5.5f, y - 5.5f, 11.f, 11.f);
            g.setColour (n.id == dragNode ? juce::Colours::white : tint (n.slot)); g.drawEllipse (x - 5.5f, y - 5.5f, 11.f, 11.f, 2.f);
        }
        g.restoreState();

        // ruler
        const int firstBar = (int) std::floor (viewStart / bl);
        g.setFont (mono (8.f));
        for (double beat = std::floor (viewStart); beat <= viewStart + vis; beat += 1.0)
        {
            const float x = beatToX (beat);
            const bool isBar = std::fmod (beat, bl) < 1e-6;
            if (x < cx || x > cx + cw || (! isBar && proc.zoomBars > 8)) continue;
            g.setColour (isBar ? col::border.brighter (0.35f) : col::border.withAlpha (0.5f));
            g.drawVerticalLine ((int) x, (float) kRulerY + (isBar ? 0.f : 8.f), top);
        }
        const int labelEvery = proc.zoomBars >= 32 ? 2 : 1;
        for (int bar = firstBar; bar <= firstBar + proc.zoomBars + 1; ++bar)
        {
            if ((bar % labelEvery) != 0 && labelEvery > 1) continue;
            const float x = beatToX (bar * bl);
            if (x < cx - 1.f || x > cx + cw) continue;
            g.setColour (col::dim);
            g.drawText (juce::String (bar + 1), (int) x + 3, kRulerY, 30, kRulerH, juce::Justification::centredLeft, false);
        }

        // DAW cursor / playhead (drawn outside the canvas clip so its head shows on the ruler)
        {
            const float px = beatToX (proc.hostPpq.load());
            if (px >= cx && px <= cx + cw)
            {
                const auto c = proc.hostPlaying.load() ? Colour (0xfffacc15) : Colour (0xffd4d4d8);
                g.setColour (c);
                g.fillRect (px - 1.f, (float) kMarkerY, 2.f, (float) kCanvasY + canvasH() - (float) kMarkerY);
                juce::Path tri;
                tri.addTriangle (px - 5.f, (float) kRulerY - 1.f, px + 5.f, (float) kRulerY - 1.f, px, (float) kRulerY + 8.f);
                g.fillPath (tri);
            }
        }

        // markers
        g.setFont (sans (8.5f, true));
        for (auto& m : proc.markers)
        {
            const auto r = markerRect (m);
            if (r.getRight() < cx || r.getX() > cx + cw) continue;
            g.setColour (m.colour.withAlpha (0.25f)); g.fillRoundedRectangle (r, 3.f);
            g.setColour (m.colour); g.drawRoundedRectangle (r, 3.f, 1.f);
            g.setColour (col::text);
            if (m.id != editingMarker) g.drawText (m.label, r.toNearestInt(), juce::Justification::centred, false);
        }
    }

    juce::Rectangle<float> markerRect (const RackMorphProcessor::Marker& m) const
    {
        const float w = textWidth (sans (8.5f, true), m.label) + 12.f;
        return { beatToX (m.beat), (float) kMarkerY + 1.f, juce::jmax (30.f, w), (float) kMarkerH - 2.f };
    }

    // ------------------------------------------------------------------- mouse ---
    int nodeAt (juce::Point<float> p) const   // a node is grabbed anywhere along its line or by its dot
    {
        int best = -1; float bestDist = 6.5f;
        for (auto& n : proc.nodes)
        {
            const float d = std::abs (p.x - beatToX (n.beat));
            if (d <= bestDist) { best = n.id; bestDist = d; }
        }
        return best;
    }
    int segmentAt (juce::Point<float> p) const   // index of the node whose block is under the mouse, if another node follows it
    {
        for (size_t i = 0; i + 1 < proc.nodes.size(); ++i)
            if (p.x >= beatToX (proc.nodes[i].beat) && p.x < beatToX (proc.nodes[i + 1].beat)) return (int) i;
        return -1;
    }
    int markerAt (juce::Point<float> p) const
    {
        for (auto& m : proc.markers) if (markerRect (m).contains (p)) return m.id;
        return -1;
    }
    bool inCanvas (juce::Point<float> p) const { return p.y >= (float) kCanvasY; }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        commitEditor();
        if (p.y >= (float) kMarkerY && p.y < (float) kCanvasY)
        {
            const int mid = markerAt (p);
            if (mid >= 0)
            {
                if (e.mods.isPopupMenu()) markerMenu (mid); else showEditor (mid);
            }
            return;
        }
        if (! inCanvas (p)) return;

        const int nid = nodeAt (p);
        if (e.mods.isPopupMenu())
        {
            if (nid >= 0) { nodeMenu (nid); return; }
            const int seg = segmentAt (p);
            if (seg >= 0) segmentMenu (proc.nodes[(size_t) seg].id);
            return;
        }
        if (nid >= 0) { dragNode = nid; dragging = true; repaint(); }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging || dragNode < 0 || e.getDistanceFromDragStart() < 3) return;   // a click must not snap a node elsewhere
        moveKeepSlot (dragNode, juce::jmax (0.0, snapBeat (xToBeat (e.position.x))));
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; dragNode = -1; repaint(); }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        if (p.y >= (float) kMarkerY && p.y < (float) kCanvasY)
        {
            if (markerAt (p) < 0 && p.x >= (float) kGutter)
                proc.addMarker (juce::jmax (0.0, snapBeat (xToBeat (p.x))), "Section " + juce::String (proc.markers.size() + 1));
            return;
        }
        if (inCanvas (p) && nodeAt (p) < 0)
            proc.addNode (snapBeat (xToBeat (p.x)), proc.selectedSlot);
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const float d = w.deltaX != 0.f ? w.deltaX : w.deltaY;
        viewStart -= (double) d * visibleBeats() * 0.5;
        clampView();
        repaint();
    }

private:
    void nodeMenu (int id)
    {
        juce::PopupMenu m;
        m.addItem (1, "Assign: Dry");
        for (int s = 1; s <= 8; ++s) m.addItem (10 + s, "Assign: " + juce::String (s).paddedLeft ('0', 2) + "  " + proc.meta[s].name);
        m.addSeparator();
        m.addItem (2, "Delete Node");
        m.showMenuAsync (juce::PopupMenu::Options(), [this, id] (int r)
        {
            if (r == 1) moveKeepBeat (id, 0);
            else if (r > 10) moveKeepBeat (id, r - 10);
            else if (r == 2) proc.deleteNode (id);
        });
    }
    void moveKeepSlot (int id, double beat)
    {
        for (auto& n : proc.nodes) if (n.id == id) { proc.moveNode (id, beat, n.slot); return; }
    }
    void moveKeepBeat (int id, int slot)
    {
        for (auto& n : proc.nodes) if (n.id == id) { proc.moveNode (id, n.beat, slot); return; }
    }
    void segmentMenu (int id)
    {
        int cur = 1;
        for (auto& n : proc.nodes) if (n.id == id) cur = n.transition;
        static const char* names[] = { "Step (Instant)", "Linear Blend", "Ramp Up", "Ease Out", "S-Curve" };
        juce::PopupMenu m;
        for (int i = 0; i < 5; ++i) m.addItem (i + 1, names[i], true, i == cur);
        m.showMenuAsync (juce::PopupMenu::Options(), [this, id] (int r) { if (r > 0) proc.setNodeTransition (id, r - 1); });
    }
    void markerMenu (int id)
    {
        juce::PopupMenu m; m.addItem (1, "Rename"); m.addItem (2, "Delete");
        m.showMenuAsync (juce::PopupMenu::Options(), [this, id] (int r)
        {
            if (r == 1) showEditor (id); else if (r == 2) proc.deleteMarker (id);
        });
    }
    void showEditor (int id)
    {
        for (auto& m : proc.markers)
            if (m.id == id)
            {
                editingMarker = id;
                auto r = markerRect (m).toNearestInt();
                editor.setBounds (r.withWidth (juce::jmax (96, r.getWidth())).expanded (0, 1));
                editor.setText (m.label, false);
                editor.setVisible (true);
                editor.grabKeyboardFocus();
                editor.selectAll();
                return;
            }
    }
    void commitEditor()
    {
        if (editingMarker < 0) return;
        const int id = editingMarker;
        editingMarker = -1;
        const auto text = editor.getText();
        editor.setVisible (false);
        if (text.isNotEmpty()) proc.setMarkerLabel (id, text);
    }

    RackMorphProcessor& proc;
    juce::ComboBox snapBox, zoomBox;
    FlatButton resetBtn;
    int resetArmed = 0;
    FlatButton markerBtn;
    juce::TextEditor editor;
    double viewStart = 0.0, lastPpq = 0.0;
    int dragNode = -1, editingMarker = -1;
    bool dragging = false;
};
} // namespace ui
