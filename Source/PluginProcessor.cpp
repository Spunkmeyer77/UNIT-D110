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
    l.add(std::make_unique<AudioParameterBool>(ParameterID{"revon",1}, "Reverb on", true));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{"volume",1}, "Volume", NormalisableRange<float>(-40.f, 12.f), 0.f));
    return l;
}
UnitProcessor::UnitProcessor() : AudioProcessor(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true)), params(*this, nullptr, "params", layout())
{
    pLow = params.getRawParameterValue("low"); pType = params.getRawParameterValue("revtype"); pTime = params.getRawParameterValue("revtime"); pLevel = params.getRawParameterValue("revlevel"); pVol = params.getRawParameterValue("volume"); pOn = params.getRawParameterValue("revon");
    for (auto f : { appFolder().getChildFile("roms"), appFolder().getSiblingFile("Di-111").getChildFile("roms") }) if (!(engine.romsReady() && engine.patchesReady())) scan(f, 2);
    { MemoryBlock m; const auto f = appFolder().getChildFile("opened.syx"); if (f.loadFileAsData(m)) { engine.setBank(Bank::read(static_cast<const uint8_t*>(m.getData()),m.getSize())); bankName = appFolder().getChildFile("opened.txt").loadFileAsString().trim(); } }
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
    engine.reverbOn = pOn->load() > .5f; engine.low = int(pLow->load()); engine.reverbType = int(pType->load()); engine.reverbTime = int(pTime->load()); engine.reverbLevel = int(pLevel->load());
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
void UnitProcessor::useBank(const Bank& b) { suspendProcessing(true); engine.setBank(b); suspendProcessing(false); }
void UnitProcessor::keepBank() { const auto d = appFolder(), f = d.getChildFile("opened.syx"); const auto b = engine.getBank().write(); if (b.empty()) { f.deleteFile(); d.getChildFile("opened.txt").deleteFile(); } else if (d.createDirectory()) { f.replaceWithData(b.data(),b.size()); d.getChildFile("opened.txt").replaceWithText(bankName); } }
void UnitProcessor::closeBank() { bankName = {}; useBank(Bank()); keepBank(); if (!engine.patchMode() && engine.sound() >= Engine::kSounds) chooseSound(0); }
UnitProcessor::Opened UnitProcessor::openSysex(const void* d, size_t n, const String& name)
{
    auto b = Bank::read(static_cast<const uint8_t*>(d),n); if (b.empty() || !engine.isOpen()) return Nothing;
    if (b.single()) {
        size_t k = 0; while (!b.hasTone[k]) k++; const auto t = b.tone[k]; auto all = engine.getBank(); size_t to = 64; for (size_t i=0;i<64;i++) if (all.hasTone[i] && all.tone[i]==t) { to = i; break; } if (to==64) for (size_t i=0;i<64;i++) if (!all.hasTone[i]) { to = i; break; }
        if (engine.patchMode() || to==64) { remember(); engine.setToneData(engine.part(),t.data()); return OneOnPart; }
        all.tone[to] = t; all.hasTone[to] = true; if (bankName.isEmpty()) bankName = "Your files"; useBank(all); keepBank(); chooseSound(Engine::kSounds+int(to)); return OneSound; }
    bankName = name; useBank(b); keepBank(); if (b.patches()) { int i = 0; while (!b.hasPatch[size_t(i)]) i++; choosePatch(i); } else if (b.tones()) { int i = 0; while (!b.hasTone[size_t(i)]) i++; chooseSound(Engine::kSounds+i); } return ManySounds;
}
std::vector<int> UnitProcessor::soundIds() const { std::vector<int> v; for (int i=0;i<Engine::kAllSounds;i++) if (engine.hasSound(i)) v.push_back(i); for (int i=0;i<userNames.size();i++) v.push_back(Engine::kAllSounds+i); return v; }
void UnitProcessor::step(int d)
{
    if (engine.patchMode()) { int i = engine.patch(); for (int k=0;k<Engine::kPatches;k++) { i = (i+d+Engine::kPatches) % Engine::kPatches; if (engine.hasPatch(i)) break; } choosePatch(i); return; }
    const auto ids = soundIds(); const int n = int(ids.size()), now = userIx >= 0 ? Engine::kAllSounds + userIx : engine.sound(); int at = int(std::find(ids.begin(),ids.end(),now)-ids.begin()); if (at==n) at = 0; const int to = ids[size_t((at+d+n)%n)];
    if (to >= Engine::kAllSounds) chooseUser(to - Engine::kAllSounds); else chooseSound(to);
}
String UnitProcessor::title() const
{
    if (!engine.isOpen()) return "No ROM files"; if (engine.patchMode()) return String(engine.patch()/8+1) + String(engine.patch()%8+1) + ": " + engine.patchTitle();
    return userIx >= 0 ? "U" + String(userIx+1) + ": " + userNames[userIx] : (engine.sound() < Engine::kSounds ? String(engine.sound()+1) : "i" + String(engine.sound()-Engine::kSounds+1).paddedLeft('0',2)) + ": " + engine.soundName(engine.sound());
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
    for (int q=0;q<(engine.patchMode() ? 8 : 1);q++) { auto t = engine.toneData(q); x->setAttribute(q ? "tone" + String(q) : String("tone"), Base64::toBase64(t.data(), t.size())); } if (engine.patchMode()) { const auto pd = engine.patchNow(); x->setAttribute("patchdata",Base64::toBase64(pd.data(),pd.size())); } x->setAttribute("part", engine.part()); x->setAttribute("user", userIx >= 0 ? userNames[userIx] : String());
    for (auto* id : {"low","revtype","revtime","revlevel","revon","volume"}) x->setAttribute(id, double(params.getRawParameterValue(id)->load())); return x;
}
void UnitProcessor::fromXml(const XmlElement& x)
{
    if (!x.hasTagName("UNITD110")) return;
    if (!engine.isOpen()) { pending = std::make_unique<XmlElement>(x); return; }     // applied as soon as the ROMs are there
    MemoryOutputStream pd; const bool own = x.hasAttribute("patchdata") && Base64::convertFromBase64(pd,x.getStringAttribute("patchdata")) && pd.getDataSize()==128;
    if (x.getStringAttribute("mode") == "patch" && own) engine.selectPatchData(jlimit(0,63,x.getIntAttribute("patch")),static_cast<const uint8_t*>(pd.getData())); else if (x.getStringAttribute("mode") == "patch" && engine.patchesReady()) engine.selectPatch(x.getIntAttribute("patch")); else if (!engine.hasSound(jlimit(0,Engine::kAllSounds-1,x.getIntAttribute("sound")))) engine.selectSound(0); else engine.selectSound(x.getIntAttribute("sound"));
    for (int q=0;q<(engine.patchMode() ? 8 : 1);q++) { MemoryOutputStream o; if (Base64::convertFromBase64(o, x.getStringAttribute(q ? "tone" + String(q) : String("tone"))) && o.getDataSize() == size_t(Engine::kTone)) engine.setToneData(q, static_cast<const uint8_t*>(o.getData())); }
    engine.setPart(x.getIntAttribute("part")); undo.clear();
    userIx = userNames.indexOf(x.getStringAttribute("user")); if (x.getStringAttribute("user").isEmpty()) userIx = -1;
    for (auto* id : {"low","revtype","revtime","revlevel","revon","volume"}) if (auto* p = params.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(float(x.getDoubleAttribute(id, p->convertFrom0to1(p->getDefaultValue())))));
}
void UnitProcessor::getStateInformation(MemoryBlock& m) { if (!engine.isOpen() && pending) copyXmlToBinary(*pending, m); else { auto x = toXml(); const auto b = engine.getBank().write(); MemoryOutputStream z; if (!b.empty()) { GZIPCompressorOutputStream g(z); g.write(b.data(),b.size()); } x->setAttribute("bank",Base64::toBase64(z.getData(),z.getDataSize())); x->setAttribute("bankname",bankName); copyXmlToBinary(*x, m); } }
void UnitProcessor::setStateInformation(const void* d, int n) {
    auto x = getXmlFromBinary(d, n); if (!x) return;
    if (x->hasAttribute("bank")) { Bank b; MemoryOutputStream z; if (Base64::convertFromBase64(z,x->getStringAttribute("bank")) && z.getDataSize()) { MemoryInputStream in(z.getData(),z.getDataSize(),false); GZIPDecompressorInputStream g(in); MemoryBlock s; g.readIntoMemoryBlock(s); b = Bank::read(static_cast<const uint8_t*>(s.getData()),s.getSize()); } bankName = x->getStringAttribute("bankname"); useBank(b); }
    fromXml(*x);
}
AudioProcessorEditor* UnitProcessor::createEditor() { return new UnitEditor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new UnitProcessor(); }
