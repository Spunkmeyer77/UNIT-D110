#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

class UnitProcessor : public juce::AudioProcessor
{
public:
    UnitProcessor();
    const juce::String getName() const override { return "UNIT D110"; }
    void prepareToPlay(double, int) override; void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return true; } bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; } void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override; void setStateInformation(const void*, int) override;

    static juce::File appFolder();
    bool loadRoms(const juce::File& fileOrFolder);           // files, folders and zips (also zips inside zips)
    void chooseSound(int); void choosePatch(int); void chooseUser(int);
    void step(int direction);  std::vector<int> soundIds() const;                      // sounds that exist: presets, opened file (128+), your presets (192+)
    enum Opened { Nothing, OneSound, OneOnPart, ManySounds }; Opened openSysex(const void*, size_t, const juce::String& name); void closeBank(); juce::String bankName; std::vector<uint8_t> toneSysex() const { auto t = engine.toneData(engine.part()); return Bank::writeTone(t.data()); }
    bool saveUser(const juce::String& name); void refreshUser(); juce::StringArray userNames; int userIx = -1;
    juce::String title() const;
    void remember(); bool undoLast(); bool canUndo() const { return !undo.empty(); }     // for RANDOM, PASTE and structure changes

    Engine engine; juce::MidiKeyboardState keys; juce::AudioProcessorValueTreeState params;
private:
    void useBank(const Bank&); void keepBank(); std::vector<std::pair<int,std::array<uint8_t,Engine::kTone>>> undo;
    int scan(const juce::File&, int depth); int scanData(const juce::String& name, const juce::MemoryBlock&, int depth); void openEngine();
    std::unique_ptr<juce::XmlElement> toXml() const; void fromXml(const juce::XmlElement&); void setParam(const char*, int);
    std::atomic<float> *pLow, *pType, *pTime, *pLevel, *pVol, *pOn; std::unique_ptr<juce::XmlElement> pending; float gain = 1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UnitProcessor)
};
