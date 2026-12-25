#pragma once
// UNIT D110 engine: LA synthesis core (patched mt32emu) + SPICE-fitted D-110 output board.
// All public setters are safe to call from the UI thread while the audio thread renders.
#include "Sysex.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace MT32Emu { class Synth; class ArrayFile; class ROMImage; }

class AnalogBoard {            // sample-and-hold, two resonant low-pass stages, output network
public:
    void prepare(double hostRate);
    void reset();
    void push(float l, float r);               // one 32 kHz frame
    bool ready() const;                        // enough input for the next host sample
    void pull(float& l, float& r);
    int latencyHostSamples() const;
private:
    struct Biquad { double b0=1,b1=0,b2=0,a1=0,a2=0, z1[2]{}, z2[2]{}; double run(double x,int c){double y=b0*x+z1[c];z1[c]=b1*x-a1*y+z2[c];z2[c]=b2*x-a2*y;return y;} };
    static constexpr int OS = 6, TAPS = 192, PHASES = 256, RING = 8192;
    std::array<Biquad,4> bq;
    std::vector<float> table;                  // (PHASES+1) x TAPS
    std::array<std::array<float,RING>,2> ring{};
    int64_t written = 0; double readPos = 0, step = 4, host = 48000;
};

class Engine {
public:
    static constexpr int kTone = 246, kCommon = 14, kPartial = 58;
    static constexpr int kSounds = 128, kAllSounds = 192, kPatches = 64,      // 128 presets, then the 64 tones of an opened file
                          kWaves = 256;
    static constexpr int SAW = -1, SQUARE = -2;
    enum Field { Cutoff, Reso, EnvDepth, Attack, Decay, Sustain, Release, numFields };

    Engine(); ~Engine();
    // Give it any files; the ones it knows are recognised by content. Returns true for a known file.
    bool addRom(const uint8_t* data, size_t size);
    bool romsReady() const { return !tone.empty() && !pcmA.empty() && !pcmB.empty(); }
    bool patchesReady() const { return !patches.empty() || bank.patches() > 0; }  bool hasPatch(int i) const { return !patches.empty() || bank.hasPatch[size_t(i)]; }  bool hasSound(int i) const { return i < kSounds || bank.hasTone[size_t(i-kSounds)]; }
    void setBank(const Bank&);  const Bank& getBank() const { return bank; }      // with the audio stopped
    std::array<uint8_t,128> patchNow() const;  void selectPatchData(int i, const uint8_t*);  std::string patchTitle() const { auto p = patchNow(); return describe(p.data()); }
    std::string missing() const;
    bool open();                               // call off the audio thread, before prepare
    bool isOpen() const { return opened; }
    void prepare(double hostRate);

    std::string soundName(int) const, patchName(int) const, waveName(int) const;
    const std::vector<float>& waveData() const { return pcmFloat; }
    void waveRange(int w, int& start, int& length, bool& loop) const;

    void selectSound(int);  void selectPatch(int);
    bool patchMode() const { return mode.load() == 1; }
    int  sound() const { return soundIx.load(); }  int patch() const { return patchIx.load(); }

    // Layers = the four partials of the sound being shown
    bool layerOn(int l) const;  void setLayerOn(int l, bool);
    int  layerWave(int l) const; void setLayerWave(int l, int w);
    bool layerSampled(int l) const { return layerWave(l) >= 0; }
    int  get(int l, Field) const;  void set(int l, Field, int v);
    std::array<uint8_t,kTone> toneData(int part) const;  void setToneData(int part, const uint8_t*);

    // Every setting of the tone being edited, in the original's own units. o = 0-57 within a partial.
    int  raw(int l, int o) const { return cur()[size_t(partialBase(l)+o)].load(); }
    void setRaw(int l, int o, int v) { const int i = partialBase(l)+o; cur()[size_t(i)] = uint8_t(v<0 ? 0 : v>maxOf(i) ? maxOf(i) : v); }
    static int maxRaw(int o) { return maxOf(kCommon+o); }
    int  structure(int pair) const;  void setStructure(int pair, int s);          // 0-12
    static bool structureSampled(int s, int which);  static int structureMix(int s);   // mix: 0 mix, 1 mix+ring, 2 ring, 3 stereo
    bool sustains() const { return cur()[13].load()==0; }  void setSustains(bool b) { cur()[13] = b ? 0 : 1; }
    std::string toneName(int part) const;  void setToneName(const std::string&);
    int  part() const { return editPart.load(); }  void setPart(int q) { if (patchMode() && q>=0 && q<8) editPart = q; }
    enum RandomMode { RandomAll, RandomWaves, RandomEnvelopes, RandomSmall, RandomPartialA, RandomPartialB, RandomPartialC, RandomPartialD };
    void randomise(RandomMode, uint32_t seed);

    std::atomic<bool> reverbOn{true}; std::atomic<int> low{0}, reverbType{2}, reverbTime{5}, reverbLevel{3};
    void midi(int offset, uint8_t st, uint8_t d1, uint8_t d2);   // audio thread, before render
    void render(float* l, float* r, int n);                      // audio thread
    int latency() const { return board.latencyHostSamples(); }
private:
    std::vector<uint8_t> tone, pcmA, pcmB, patches, ctlImage, pcmImage; Bank bank; std::atomic<uint32_t> bankRev{0}; uint32_t appliedBank = 0; float wet = 1; std::array<std::atomic<uint8_t>,128> livePatch{};
    const uint8_t* patchData(int i) const { return bank.hasPatch[size_t(i)] ? bank.patch[size_t(i)].data() : &patches[size_t(i*128)]; }  std::string describe(const uint8_t*) const;  void memory(uint32_t addr, const uint8_t* d, int n);
    std::vector<float> pcmFloat;
    std::unique_ptr<MT32Emu::ArrayFile> fCtl, fPcm;
    std::unique_ptr<MT32Emu::Synth> synth;
    const MT32Emu::ROMImage *iCtl = nullptr, *iPcm = nullptr;
    std::atomic<bool> opened{false}; double host = 48000;
    AnalogBoard board;
    std::atomic<int> mode{0}, soundIx{0}, patchIx{0}; std::atomic<uint32_t> selection{1};
    using Tone = std::array<std::atomic<uint8_t>,kTone>; std::array<Tone,8> live{}; std::atomic<int> editPart{0};
    Tone& cur() { return live[size_t(editPart.load())]; }  const Tone& cur() const { return live[size_t(editPart.load())]; }
    std::array<std::array<uint8_t,kTone>,8> sent{}; uint32_t appliedSelection = 0; int sentRev[3]{-1,-1,-1};
    // which parts each note went to, as bit masks
    std::array<std::array<uint8_t,128>,16> noteParts{};
    std::vector<short> buf;
    std::array<uint8_t,kTone> romTone(int group, int num) const;
    void loadLive(int part, const std::array<uint8_t,kTone>&);
    void sysex(uint32_t addr, const uint8_t* d, int n);
    void applyState(); void send(int part, uint8_t st, uint8_t d1, uint8_t d2, uint32_t ts); uint32_t stamp(int offset) const;
    static int maxOf(int i);
    static constexpr int partialBase(int l) { return kCommon + l * kPartial; }
};
