#pragma once
#include "UIKit.h"

namespace ui
{
// Automation timeline: 9 rails (DRY at the bottom .. S8 at the top), nodes, curve segments, markers, playhead.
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
    static constexpr int kToolbarH = 24, kMarkerY = 24, kMarkerH = 14, kRulerY = 38, kRulerH = 14, kCanvasY = 52, kGutter = 32;
    float canvasH() const { return (float) getHeight() - (float) kCanvasY - 4.f; }
    float railH() const { return canvasH() / 9.f; }
    float canvasW() const { return (float) getWidth() - (float) kGutter - 6.f; }
    double barLen() const { return juce::jmax (1.0, proc.beatsPerBar.load()); }
    double visibleBeats() const { return barLen() * proc.zoomBars; }
    float beatToX (double b) const { return (float) kGutter + (float) ((b - viewStart) / visibleBeats()) * canvasW(); }
    double xToBeat (float x) const { return viewStart + (double) (x - (float) kGutter) / canvasW() * visibleBeats(); }
    float slotY (int s) const { return (float) kCanvasY + canvasH() - ((float) s + 0.5f) * railH(); }
    int yToSlot (float y) const { return juce::jlimit (0, 8, (int) std::floor (((float) kCanvasY + canvasH() - y) / railH())); }
    double snapBeat (double b) const { return proc.snapBeats > 0.0 ? std::round (b / proc.snapBeats) * proc.snapBeats : b; }
    void clampView() { viewStart = juce::jmax (0.0, std::floor (viewStart / barLen()) * barLen()); }

    std::vector<juce::Point<float>> segmentPoints (size_t i) const
    {
        const auto& a = proc.nodes[i]; const auto& b = proc.nodes[i + 1];
        const float ax = beatToX (a.beat), bx = beatToX (b.beat), ay = slotY (a.slot), by = slotY (b.slot);
        std::vector<juce::Point<float>> pts;
        if (a.transition == 0) { pts = { { ax, ay }, { bx, ay }, { bx, by } }; }
        else
            for (int k = 0; k <= 28; ++k)
            {
                const float u = (float) k / 28.f;
                pts.push_back ({ ax + (bx - ax) * u, ay + (by - ay) * rm::shapeCurve (u, a.transition) });
            }
        return pts;
    }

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

        // rails
        const float cx = (float) kGutter, cw = canvasW(), rh = railH();
        for (int s = 0; s <= 8; ++s)
        {
            const float y = slotY (s) - rh * 0.5f;
            g.setColour (s % 2 ? col::surface2.brighter (0.03f) : col::surface2);
            g.fillRect (cx, y, cw, rh);
            if (dragging && dragTargetSlot == s) { g.setColour (proc.meta[s].colour.withAlpha (0.22f)); g.fillRect (cx, y, cw, rh); }
            g.setColour (proc.meta[s].colour.withAlpha (0.9f)); g.setFont (mono (8.f, true));
            g.drawText (s == 0 ? "DRY" : "S" + juce::String (s), 2, (int) y, kGutter - 4, (int) rh, juce::Justification::centredRight, false);
        }

        // grid + ruler
        const double bl = barLen(), vis = visibleBeats();
        const int firstBar = (int) std::floor (viewStart / bl);
        g.setFont (mono (8.f));
        for (double beat = std::floor (viewStart); beat <= viewStart + vis; beat += 1.0)
        {
            const float x = beatToX (beat);
            if (x < cx || x > cx + cw) continue;
            const bool isBar = std::fmod (beat, bl) < 1e-6;
            if (! isBar && proc.zoomBars > 8) continue;
            g.setColour (isBar ? col::border.brighter (0.35f) : col::border.withAlpha (0.5f));
            g.drawVerticalLine ((int) x, (float) kRulerY + (isBar ? 0.f : 8.f), (float) kCanvasY + canvasH());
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

        // automation curve
        const auto& nodes = proc.nodes;
        g.saveState();
        g.reduceClipRegion (juce::Rectangle<float> (cx, (float) kCanvasY, cw, canvasH()).toNearestInt());
        auto stroke = [&] (const std::vector<juce::Point<float>>& pts, Colour c)
        {
            juce::Path p;
            for (size_t k = 0; k < pts.size(); ++k) { if (k == 0) p.startNewSubPath (pts[k]); else p.lineTo (pts[k]); }
            g.setColour (c); g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
        };
        if (nodes.empty())
            stroke ({ { cx, slotY (0) }, { cx + cw, slotY (0) } }, col::dim);
        else
        {
            stroke ({ { cx, slotY (0) }, { beatToX (nodes[0].beat), slotY (0) }, { beatToX (nodes[0].beat), slotY (nodes[0].slot) } }, col::dim);
            for (size_t i = 0; i + 1 < nodes.size(); ++i)
                stroke (segmentPoints (i), proc.meta[nodes[i + 1].slot].colour);
            stroke ({ { beatToX (nodes.back().beat), slotY (nodes.back().slot) }, { cx + cw, slotY (nodes.back().slot) } },
                    proc.meta[nodes.back().slot].colour);
        }
        for (auto& n : nodes)
        {
            const float x = beatToX (n.beat), y = slotY (n.slot);
            g.setColour (col::bg); g.fillEllipse (x - 5.5f, y - 5.5f, 11.f, 11.f);
            g.setColour (proc.meta[n.slot].colour); g.fillEllipse (x - 4.f, y - 4.f, 8.f, 8.f);
            if (n.id == dragNode) { g.setColour (col::text); g.drawEllipse (x - 6.f, y - 6.f, 12.f, 12.f, 1.2f); }
        }
        g.restoreState();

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
    int nodeAt (juce::Point<float> p) const
    {
        for (int i = (int) proc.nodes.size() - 1; i >= 0; --i)
        {
            const auto& n = proc.nodes[(size_t) i];
            if (p.getDistanceFrom ({ beatToX (n.beat), slotY (n.slot) }) <= 7.f) return n.id;
        }
        return -1;
    }
    int segmentAt (juce::Point<float> p) const   // returns index of the node the segment starts at
    {
        for (size_t i = 0; i + 1 < proc.nodes.size(); ++i)
        {
            auto pts = segmentPoints (i);
            for (size_t k = 0; k + 1 < pts.size(); ++k)
            {
                juce::Point<float> nearest;
                if (juce::Line<float> (pts[k], pts[k + 1]).getDistanceFromPoint (p, nearest) <= 5.f) return (int) i;
            }
        }
        return -1;
    }
    int markerAt (juce::Point<float> p) const
    {
        for (auto& m : proc.markers) if (markerRect (m).contains (p)) return m.id;
        return -1;
    }
    bool inCanvas (juce::Point<float> p) const { return p.x >= (float) kGutter && p.y >= (float) kCanvasY; }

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
        if (nid >= 0) { dragNode = nid; dragging = true; dragTargetSlot = yToSlot (p.y); repaint(); }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging || dragNode < 0) return;
        const double beat = juce::jmax (0.0, snapBeat (xToBeat (e.position.x)));
        dragTargetSlot = yToSlot (e.position.y);
        proc.moveNode (dragNode, beat, dragTargetSlot);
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
            proc.addNode (snapBeat (xToBeat (p.x)), yToSlot (p.y));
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
    int dragNode = -1, dragTargetSlot = 0, editingMarker = -1;
    bool dragging = false;
};
} // namespace ui
