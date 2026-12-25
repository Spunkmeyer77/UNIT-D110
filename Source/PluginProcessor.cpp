#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace juce;

static AudioProcessorValueTreeState::ParameterLayout layout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add(std::make_unique<AudioParameterInt>(ParameterID{"low",1}, "Low", 0, 5, 0));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"revtype",1}, "Reverb type", StringArray{"Room","Hall","Plate","Delay"}, 1));
    l.add(std::make_unique<AudioParameterInt>(ParameterID{"revtime",1}, "Reverb time", 0, 7, 4));
    l.add(std::make_unique<AudioParameterInt>(ParameterID{"revlevel",1}, "Reverb level", 0, 7, 4));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{"volume",1}, "Volume", NormalisableRange<float>(-40.f, 12.f), 0.f));
    return l;
}
UnitProcessor::UnitProcessor() : AudioProcessor(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true)), params(*this, nullptr, "params", layout())
{
    pLow = params.getRawParameterValue("low"); pType = params.getRawParameterValue("revtype"); pTime = params.getRawParameterValue("revtime"); pLevel = params.getRawParameterValue("revlevel"); pVol = params.getRawParameterValue("volume");
    for (auto f : { appFolder().getChildFile("roms"), appFolder().getSiblingFile("Di-111").getChildFile("roms") }) if (!(engine.romsReady() && engine.patchesReady())) scan(f, 2);
    openEngine(); refreshUser();
}
File UnitProcessor::appFolder()
{
   #if JUCE_MAC
    return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("Application Support/UNIT D110");
   #else
    return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("UNIT D110");
   #endif
}
void UnitProcessor::openEngine() { if (!engine.isOpen() && engine.open() && pending) { auto x = std::move(pending); fromXml(*x); } }
int UnitProcessor::scanData(const String& name, const MemoryBlock& m, int depth)
{
    if (name.endsWithIgnoreCase(".zip")) {
        if (depth <= 0) return 0; int n = 0; MemoryInputStream in(m, false); ZipFile z(in);
        for (int i=0;i<z.getNumEntries();i++) { auto* e = z.getEntry(i); if (e == nullptr || e->filename.contains("__MACOSX") || e->uncompressedSize > 40000000) continue;
            if (std::unique_ptr<InputStream> s { z.createStreamForEntry(i) }) { MemoryBlock b; s->readIntoMemoryBlock(b); n += scanData(e->filename, b, depth-1); } }
        return n;
    }
    if (m.getSize() < 100 || !engine.addRom(static_cast<const uint8_t*>(m.getData()), m.getSize())) return 0;
    auto dir = appFolder().getChildFile("roms");
    auto f = dir.getChildFile(File::createLegalFileName(name.fromLastOccurrenceOf("/", false, false)));
    if (!f.existsAsFile() && dir.createDirectory()) f.replaceWithData(m.getData(), m.getSize());
    return 1;
}
int UnitProcessor::scan(const File& f, int depth)
{
    int n = 0;
    if (f.isDirectory()) { if (depth > 0) for (auto& c : f.findChildFiles(File::findFilesAndDirectories, false)) n += scan(c, depth-1); return n; }
    if (!f.existsAsFile() || f.getSize() > 40000000) return 0; MemoryBlock m; if (f.loadFileAsData(m)) n = scanData(f.getFileName(), m, 3); return n;
}
bool UnitProcessor::loadRoms(const File& f) { const bool any = scan(f, 3) > 0; openEngine(); return any; }

void UnitProcessor::prepareToPlay(double sr, int) { engine.prepare(sr); setLatencySamples(engine.latency()); gain = Decibels::decibelsToGain(pVol->load()); }
void UnitProcessor::processBlock(AudioBuffer<float>& a, MidiBuffer& midi)
{
    ScopedNoDenormals nd; const int n = a.getNumSamples(); keys.processNextMidiBuffer(midi, 0, n, true);
    engine.low = int(pLow->load()); engine.reverbType = int(pType->load()); engine.reverbTime = int(pTime->load()); engine.reverbLevel = int(pLevel->load());
    for (const auto m : midi) if (m.numBytes >= 2 && m.numBytes <= 3 && m.data[0] < 0xF0) engine.midi(m.samplePosition, m.data[0], m.data[1], m.numBytes > 2 ? m.data[2] : uint8_t(0));
    for (int c=2;c<a.getNumChannels();c++) a.clear(c,0,n);
    engine.render(a.getWritePointer(0), a.getWritePointer(1), n);
    const float g = Decibels::decibelsToGain(pVol->load()); a.applyGainRamp(0, n, gain, g); gain = g;
}
void UnitProcessor::setParam(const char* id, int v) { if (auto* p = params.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(float(v))); }
void UnitProcessor::remember() { undo.push_back({engine.part(), engine.toneData(engine.part())}); if (undo.size() > 50) undo.erase(undo.begin()); }
bool UnitProcessor::undoLast() { if (undo.empty()) return false; auto u = undo.back(); undo.pop_back(); engine.setPart(u.first); engine.setToneData(u.first, u.second.data()); return true; }
void UnitProcessor::chooseSound(int i) { userIx = -1; undo.clear(); engine.selectSound(i); }
void UnitProcessor::choosePatch(int i) { if (!engine.patchesReady()) return; userIx = -1; undo.clear(); engine.selectPatch(i); setParam("revtype",engine.reverbType); setParam("revtime",engine.reverbTime); setParam("revlevel",engine.reverbLevel); }
void UnitProcessor::step(int d)
{
    if (engine.patchMode()) { choosePatch((engine.patch()+d+Engine::kPatches) % Engine::kPatches); return; }
    const int total = Engine::kSounds + userNames.size(), now = userIx >= 0 ? Engine::kSounds + userIx : engine.sound(), to = (now+d+total) % total;
    if (to >= Engine::kSounds) chooseUser(to - Engine::kSounds); else chooseSound(to);
}
String UnitProcessor::title() const
{
    if (!engine.isOpen()) return "No ROM files"; if (engine.patchMode()) return String(engine.patch()/8+1) + String(engine.patch()%8+1) + ": " + engine.patchName(engine.patch());
    return userIx >= 0 ? "U" + String(userIx+1) + ": " + userNames[userIx] : String(engine.sound()+1) + ": " + engine.soundName(engine.sound());
}
void UnitProcessor::refreshUser() { userNames.clear(); for (auto& f : appFolder().getChildFile("presets").findChildFiles(File::findFiles, false, "*.ud110")) userNames.add(f.getFileNameWithoutExtension()); userNames.sortNatural(); }
bool UnitProcessor::saveUser(const String& name)
{
    auto n = File::createLegalFileName(name.trim()).substring(0,20); if (n.isEmpty()) return false; auto d = appFolder().getChildFile("presets"); if (!d.createDirectory()) return false;
    const bool ok = toXml()->writeTo(d.getChildFile(n + ".ud110")); refreshUser(); userIx = engine.patchMode() ? -1 : userNames.indexOf(n); return ok;
}
void UnitProcessor::chooseUser(int i) { if (!isPositiveAndBelow(i, userNames.size())) return; if (auto x = parseXML(appFolder().getChildFile("presets").getChildFile(userNames[i] + ".ud110"))) { fromXml(*x); userIx = i; } }

std::unique_ptr<XmlElement> UnitProcessor::toXml() const
{
    auto x = std::make_unique<XmlElement>("UNITD110"); x->setAttribute("version", UNIT_VERSION); x->setAttribute("mode", engine.patchMode() ? "patch" : "sound"); x->setAttribute("sound", engine.sound()); x->setAttribute("patch", engine.patch());
    for (int q=0;q<(engine.patchMode() ? 8 : 1);q++) { auto t = engine.toneData(q); x->setAttribute(q ? "tone" + String(q) : String("tone"), Base64::toBase64(t.data(), t.size())); } x->setAttribute("part", engine.part()); x->setAttribute("user", userIx >= 0 ? userNames[userIx] : String());
    for (auto* id : {"low","revtype","revtime","revlevel","volume"}) x->setAttribute(id, double(params.getRawParameterValue(id)->load())); return x;
}
void UnitProcessor::fromXml(const XmlElement& x)
{
    if (!x.hasTagName("UNITD110")) return;
    if (!engine.isOpen()) { pending = std::make_unique<XmlElement>(x); return; }     // applied as soon as the ROMs are there
    if (x.getStringAttribute("mode") == "patch" && engine.patchesReady()) engine.selectPatch(x.getIntAttribute("patch")); else engine.selectSound(x.getIntAttribute("sound"));
    for (int q=0;q<(engine.patchMode() ? 8 : 1);q++) { MemoryOutputStream o; if (Base64::convertFromBase64(o, x.getStringAttribute(q ? "tone" + String(q) : String("tone"))) && o.getDataSize() == size_t(Engine::kTone)) engine.setToneData(q, static_cast<const uint8_t*>(o.getData())); }
    engine.setPart(x.getIntAttribute("part")); undo.clear();
    userIx = userNames.indexOf(x.getStringAttribute("user")); if (x.getStringAttribute("user").isEmpty()) userIx = -1;
    for (auto* id : {"low","revtype","revtime","revlevel","volume"}) if (auto* p = params.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(float(x.getDoubleAttribute(id, p->convertFrom0to1(p->getDefaultValue())))));
}
void UnitProcessor::getStateInformation(MemoryBlock& m) { if (!engine.isOpen() && pending) copyXmlToBinary(*pending, m); else copyXmlToBinary(*toXml(), m); }
void UnitProcessor::setStateInformation(const void* d, int n) { if (auto x = getXmlFromBinary(d, n)) fromXml(*x); }
AudioProcessorEditor* UnitProcessor::createEditor() { return new UnitEditor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new UnitProcessor(); }
