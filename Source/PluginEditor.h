#pragma once
#include "PluginProcessor.h"
#include "EditPage.h"

struct Look : juce::LookAndFeel_V4 {
    Look(); juce::Typeface::Ptr wide, sans, bold;
    juce::Font wideFont(float h) const { return juce::Font(juce::FontOptions(wide).withHeight(h)); }
    juce::Font text(float h, bool b = false) const { return juce::Font(juce::FontOptions(b ? bold : sans).withHeight(h)); }
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return text(15.f); }
    juce::Font getPopupMenuFont() override { return text(16.f); }
    void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
    static void well(juce::Graphics&, juce::Rectangle<float>);
    static void lcd(juce::Graphics&, juce::Rectangle<float> outer, float padX, float padY);
    static void dots(juce::RectangleList<float>&, const juce::String&, int col, int row, juce::Point<float> origin, float scale);
};

class Panel : public juce::Component, public juce::FileDragAndDropTarget, private juce::ListBoxModel, private juce::Timer, private juce::KeyListener
{
public:
    explicit Panel(UnitProcessor&); ~Panel() override;
    void paint(juce::Graphics&) override; void paintOverChildren(juce::Graphics&) override; void resized() override;
    void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override { return true; } void filesDropped(const juce::StringArray&, int, int) override;
    void fileMenu(); void openFile(); void saveTone(); bool open(const juce::File&); juce::PopupMenu soundList(); void choose(int id); void soundMenu(); void setTab(int); void setLayer(int l) { layer = l; refresh(); } void showAbout(bool b) { about = b; refresh(); } void setEditing(bool b) { editing = b; refresh(); } EditPage& editPage() { return edit; }
private:
    Look look; UnitProcessor& p; Engine& e; juce::Image metal;
    EditPage edit{p, look}; juce::TextButton editB{"EDIT"}, partB[8]; bool editing = false, renaming = false; std::vector<juce::Component*> mainOnly;
    juce::TextButton prev, next, save{"FILE"}, aboutB{"ABOUT"}, wPrev{"PREVIOUS WAVE"}, wNext{"NEXT WAVE"}, wList{"WAVE LIST"}, revOn{"ON"}, logo, lcdB, tabs[3]; juce::TextEditor search, nameBox; juce::ListBox list;
    juce::Slider low, knobs[7], revTime, revLevel; juce::ComboBox revType;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aOn; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> aLow, aTime, aLevel; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> aType;
    int tab = 0, layer = 0, lastKey = 48, mouseKey = -1; juce::Array<int> rows; bool about = false, naming = false, listening = false; juce::String lastSig, message; int messageTicks = 0; std::unique_ptr<juce::FileChooser> chooser;
    int getNumRows() override { return rows.size(); } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked(int, const juce::MouseEvent&) override; void returnKeyPressed(int r) override { pick(r); }
    void timerCallback() override; bool keyPressed(const juce::KeyPress&, juce::Component*) override { return false; }
    void pick(int row); void rebuildRows(); void refresh(); void stepWave(int); void openName(bool tone); void finishNaming(bool); void chooseRoms(); int selectedId() const; juce::String rowName(int id) const, rowNo(int id) const;
    juce::Rectangle<float> layerBox(int) const, keyBox(int note) const; int keyAt(juce::Point<float>) const; void say(const juce::String& s) { message = s; messageTicks = 90; repaint(); }
    void drawWave(juce::Graphics&); juce::Colour blue{0xff4db4f0}, white{0xfff2f4f5};
};

class UnitEditor : public juce::AudioProcessorEditor
{
public:
    explicit UnitEditor(UnitProcessor&); void resized() override; void paint(juce::Graphics& g) override { g.fillAll(juce::Colours::black); } Panel panel;
};
