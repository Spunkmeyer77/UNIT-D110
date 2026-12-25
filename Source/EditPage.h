#pragma once
#include "PluginProcessor.h"
struct Look;

// All 58 settings of a partial plus structures, as on the approved EDIT drawing. Sits at y = 110 of the 1280 x 800 panel.
class EditPage : public juce::Component
{
public:
    EditPage(UnitProcessor&, Look&); ~EditPage() override;
    void refresh(int layer); void paint(juce::Graphics&) override; void resized() override;
    std::function<void(int)> onPartial; std::function<void(const juce::String&)> say; std::function<void()> changed;
    void waveMenu(int layer, juce::Component* target); void chooseWave(int layer, int wave); juce::PopupMenu waveList(int layer) const; void paintOverChildren(juce::Graphics&) override;
    void runRandom(); static const char* randomNames[8];
    juce::TextButton random{"RANDOM"}, randomMode, undo{"UNDO"};
private:
    struct Knob { int col, row, slot, slots, offset; const char* name; int format; bool synthOnly; std::unique_ptr<juce::Slider> s; };
    struct Num : juce::Label { int col=0, slot=0, offset=0, zero=0; const char* cap=""; std::function<void(int)> put; std::function<int()> get; int start=0; bool moved=false;
        void mouseDown(const juce::MouseEvent&) override { start = get(); moved = false; } void mouseDrag(const juce::MouseEvent& m) override { if (!isEnabled()) return; if (std::abs(m.getDistanceFromDragStartY()) > 3) moved = true; if (moved) put(start - m.getDistanceFromDragStartY()/2); } void mouseUp(const juce::MouseEvent&) override { if (!moved && isEnabled()) showEditor(); } };
    struct Env : juce::Component { EditPage& o; int col; int grab=-1; Env(EditPage& e, int c) : o(e), col(c) {} struct Pt { float x, y, x0; int t, l; }; std::vector<Pt> points(juce::Path*) const; void paint(juce::Graphics&) override; void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override { grab=-1; } };
    UnitProcessor& p; Engine& e; Look& look; int layer = 0, mode = 0; std::vector<Knob> knobs; juce::OwnedArray<Num> nums; juce::OwnedArray<Env> envs;
    juce::TextButton parts[4], power[4], wPrev, wNext, waveB, nameB[4], copy{"COPY"}, paste{"PASTE"}, sustain, sPrev[2], sNext[2]; std::array<int,58> clip{}; int clipFrom = -1; juce::Random rng;
    juce::Rectangle<float> column(int c) const { return {20.f + 418.f*float(c), 164.f, 404.f, 506.f}; } juce::Rectangle<float> structBox(int i) const { return {594.f + 340.f*float(i), 0.f, 326.f, 150.f}; }
    bool dim(int col) const { return !e.isOpen() || (col == 1 && e.layerSampled(layer)); } juce::String show(int format, int v) const; void edited() { refresh(layer); if (changed) changed(); }
    void stepWave(int); void stepStructure(int pair, int d); void drawStructure(juce::Graphics&, int pair) const;
};
