#include "Engine.h"
#include <mt32emu/mt32emu.h>
#include <algorithm>
#include <cmath>
#include <cstring>
using namespace MT32Emu;

// ---------------------------------------------------------------- output board
// Constants fitted to the ngspice run of spice/d110.cir (error 0.016 dB, 20 Hz - 20 kHz).
static constexpr double kPi = 3.14159265358979323846;
static constexpr double kGain=1.058, kF1=16163, kQ1=1.105, kF2=15093, kQ2=1.275, kHP=0.430, kLP=25271;

void AnalogBoard::prepare(double hostRate)
{
    host = hostRate; const double fs = 32000.0 * OS, k = 2 * fs;
    auto lp2 = [&](double f, double q) { Biquad b; double w = k * std::tan(kPi*f/fs), a0 = k*k + k*w/q + w*w;
        b.b0 = w*w/a0; b.b1 = 2*b.b0; b.b2 = b.b0; b.a1 = (2*w*w - 2*k*k)/a0; b.a2 = (k*k - k*w/q + w*w)/a0; return b; };
    auto one = [&](double f, bool high) { Biquad b; double w = k * std::tan(kPi*f/fs), a0 = k + w;
        b.b0 = (high ? k : w)/a0; b.b1 = (high ? -k : w)/a0; b.b2 = 0; b.a1 = (w - k)/a0; b.a2 = 0; return b; };
    bq = { lp2(kF1,kQ1), lp2(kF2,kQ2), one(kHP,true), one(kLP,false) };
    // windowed-sinc resampler from 192 kHz to the host rate
    const double fc = std::min(20500.0, host * 0.4535) / fs;
    table.assign(size_t((PHASES+1)*TAPS), 0.f);
    auto i0 = [](double x) { double s=1,t=1; for (int i=1;i<30;i++) { t *= (x/(2*i))*(x/(2*i)); s += t; } return s; };
    for (int p = 0; p <= PHASES; p++) { double sum = 0; std::array<double,TAPS> h{};
        for (int i = 0; i < TAPS; i++) { double t = i - (TAPS/2 - 1) - double(p)/PHASES, r = t/(TAPS/2);
            double s = std::abs(t) < 1e-9 ? 2*fc : std::sin(2*kPi*fc*t)/(kPi*t); h[size_t(i)] = std::abs(r) >= 1 ? 0 : s * i0(7.5*std::sqrt(1-r*r))/i0(7.5); sum += h[size_t(i)]; }
        for (int i = 0; i < TAPS; i++) table[size_t(p*TAPS+i)] = float(h[size_t(i)]/sum); }
    step = fs / host; reset();
}
void AnalogBoard::reset() { for (auto& b : bq) for (int c=0;c<2;c++) b.z1[c]=b.z2[c]=0; for (auto& r : ring) r.fill(0); written = TAPS; readPos = 0; }
int AnalogBoard::latencyHostSamples() const { return int(std::lround((TAPS/2) / step)); }
void AnalogBoard::push(float l, float r)
{
    const double in[2] = { l*kGain, r*kGain };
    for (int o = 0; o < OS; o++, written++) for (int c = 0; c < 2; c++) { double y = in[c]; for (auto& b : bq) y = b.run(y, c); ring[size_t(c)][size_t(written & (RING-1))] = float(y); }
}
bool AnalogBoard::ready() const { return int64_t(readPos) + TAPS < written; }
void AnalogBoard::pull(float& l, float& r)
{
    const int64_t i = int64_t(readPos); const double fr = (readPos - double(i)) * PHASES; const int p = int(fr); const float m = float(fr - p);
    const float *a = &table[size_t(p*TAPS)], *b = a + TAPS; float o[2] = {0,0};
    for (int t = 0; t < TAPS; t++) { const float w = a[t] + m*(b[t]-a[t]); const size_t x = size_t((i+t) & (RING-1)); o[0] += w*ring[0][x]; o[1] += w*ring[1][x]; }
    l = o[0]; r = o[1]; readPos += step;
}

// ---------------------------------------------------------------- ROMs
static uint64_t fnv(const uint8_t* d, size_t n) { uint64_t h = 1469598103934665603ull; for (size_t i=0;i<n;i++) { h ^= d[i]; h *= 1099511628211ull; } return h; }
#include "RomIds.h"

Engine::Engine() = default;
Engine::~Engine() { if (synth) synth->close(); if (iCtl) ROMImage::freeROMImage(iCtl); if (iPcm) ROMImage::freeROMImage(iPcm); }

bool Engine::addRom(const uint8_t* d, size_t n)
{
    bool known = true;
    if (n == 131072 && fnv(d,n) == kTone97) { if (!opened) tone.assign(d,d+n); }
    else if (n == 524288 && fnv(d,n) == kPcmA) { if (!opened) pcmA.assign(d,d+n); }
    else if (n == 524288 && fnv(d,n) == kPcmB) { if (!opened) pcmB.assign(d,d+n); }
    else if (n > 11 && n < 65536 && d[0] == 0xF0) {              // D-110 patch dump (SysEx, address 06 xx xx)
        std::vector<uint8_t> p(8192, 0); size_t got = 0;
        for (size_t i = 0; i < n; ) { size_t j = i; while (j < n && d[j] != 0xF7) j++; if (j >= n) break;
            const uint8_t* m = d+i; const size_t len = j-i+1;
            if (len > 11 && m[0]==0xF0 && m[1]==0x41 && m[3]==0x16 && m[4]==0x12 && m[5]==6) { size_t a = size_t(m[6])<<7 | m[7], c = len-10; int sum=0; for (size_t q=5;q<len-1;q++) sum += m[q];
                if ((sum & 127) == 0 && a + c <= p.size()) { std::copy(m+8, m+8+c, p.begin()+long(a)); got += c; } }
            i = j+1; }
        known = got == p.size(); if (known && patches.empty()) patches = p;
    }
    else known = false;
    return known;
}
std::string Engine::missing() const
{
    std::string s; auto add = [&](bool have, const char* n) { if (!have) s += (s.empty() ? "" : ", ") + std::string(n); };
    add(!tone.empty(),"IC15 tone ROM"); add(!pcmA.empty(),"IC7 wave ROM"); add(!pcmB.empty(),"IC8 wave ROM"); return s;
}

bool Engine::open()
{
    if (opened) return true; if (!romsReady()) return false;
    // Control image in the layout the core expects: ROM data + tables of parameter limits
    auto& c = ctlImage; c.assign(65536, 0); std::copy(tone.begin(), tone.begin()+0x9800, c.begin());
    for (size_t i=0;i<64;i++) { int a = (tone[0xd00+2*i] | tone[0xd01+2*i]<<8) & 0x7fff; c[0xE000+2*i]=uint8_t(a); c[0xE001+2*i]=uint8_t(a>>8); }
    auto put = [&](size_t a, std::vector<int> v) { for (int x : v) c[a++] = uint8_t(x); };
    put(0xE100,{127,127,127,127,127,127,127,127,127,127,12,12,15,1, 96,100,16,1,3,127,100,14, 10,100,4,100,100,100,100,100,100,100,100,100, 100,100,100,
        100,30,14,127,14,100,100,4,4,100,100,100,100,100,100,100,100,100, 100,100,127,12,127,12,4,4,100,100,100,100,100,100,100,100,100});
    put(0xE180,{3,63,48,100,24,3,1,127,100,14,127,127,127,127,127,127}); put(0xE1A0,{127,100,14,1});
    put(0xE1B0,{127,3,7,7,32,32,32,32,32,32,32,32,32,16,16,16,16,16,16,16,16,16,100});
    put(0xE200,{3,10,6,4,3,0,0,0,6}); put(0xE210,{7,7,7,7,7,7,7,7,7}); put(0xE220,{0,68,48,95,78,41,3,110,122});
    for (size_t i=0;i<19;i++) put(0xE340+14*i,{0,0,0,32,32,32,32,32,32,32,32,32,0,0});
    { const char* t = "D-110 bench         "; for (size_t i=0;i<21;i++) c[0xE500+i] = uint8_t(t[i]); }
    pcmImage = pcmB; pcmImage.insert(pcmImage.end(), pcmA.begin(), pcmA.end());

    fCtl = std::make_unique<ArrayFile>(ctlImage.data(), ctlImage.size()); fPcm = std::make_unique<ArrayFile>(pcmImage.data(), pcmImage.size());
    iCtl = ROMImage::makeROMImage(fCtl.get()); iPcm = ROMImage::makeROMImage(fPcm.get());
    if (!iCtl->getROMInfo() || !iPcm->getROMInfo()) return false;
    synth = std::make_unique<Synth>();
    if (!synth->open(*iCtl, *iPcm, 32, AnalogOutputMode_DIGITAL_ONLY)) { synth.reset(); return false; }
    synth->setDACInputMode(DACInputMode_PURE); synth->setOutputGain(1); synth->setReverbOutputGain(10.f/32.f);   // R143+R154 against R109

    // Linear copy of the waves, for the display only
    static const int order[16] = {0,9,1,2,3,4,5,6,7,10,11,12,13,14,15,8};
    pcmFloat.resize(pcmImage.size()/2);
    for (size_t i=0;i<pcmFloat.size();i++) { int s=pcmImage[2*i], h=pcmImage[2*i+1], v=0; for (int u=0;u<16;u++) { int o=order[u], b = o<8 ? (s>>(7-o))&1 : (h>>(15-o))&1; v |= b<<(15-u); }
        pcmFloat[i] = float((v & 0x8000 ? -1 : 1) * std::exp2(((v & 0x7fff) - 32767)/2048.0)); }
    opened = true; loadLive(romTone(0,0)); selection++; return true;
}
void Engine::prepare(double r) { host = r; board.prepare(r); buf.resize(2*4096); }

// ---------------------------------------------------------------- names and data
static std::string trim(std::string s) { while (!s.empty() && (s.back()==' ' || s.back()==0)) s.pop_back(); return s; }
std::string Engine::soundName(int i) const { if (tone.empty()) return {}; size_t a = size_t(tone[size_t(2*i)] | tone[size_t(2*i+1)]<<8); return trim(std::string(tone.begin()+long(a), tone.begin()+long(a)+10)); }
std::string Engine::waveName(int w) const { if (w==SAW) return "Sawtooth"; if (w==SQUARE) return "Square"; if (tone.empty() || w<0 || w>=kWaves) return {}; auto b = tone.begin()+0x100+8*w; return trim(std::string(b,b+8)); }
void Engine::waveRange(int w, int& st, int& len, bool& loop) const { const uint8_t* p = &tone[size_t(0x900+4*w)]; st = p[0]*0x800; len = 0x800 << ((p[1]>>4)&7); loop = (p[1]&0x80) != 0; }
std::string Engine::patchName(int i) const
{
    if (patches.empty()) return {}; const uint8_t* p = &patches[size_t(i*128)];
    std::string s = trim(std::string(p,p+10)); if (s.rfind("Patch  ",0) != 0) return s;     // factory names are only numbers: describe the parts instead
    auto nm = [&](int q) { const uint8_t* z = p+31+12*q; auto t = romTone(z[0],z[1]); return trim(std::string(t.begin(),t.begin()+10)); };
    bool same = true; for (int q=1;q<8;q++) same &= nm(q)==nm(0); if (same) return nm(0) + (p[31+11] < 127 ? " wide" : " x8");
    int first=-1, second=-1; for (int q=0;q<8 && second<0;q++) if (p[22+q] < 16) { if (first<0) first=q; else if (nm(q)!=nm(first)) second=q; }
    return first<0 ? s : second<0 ? nm(first) : nm(first) + "+" + nm(second);
}
std::array<uint8_t,Engine::kTone> Engine::romTone(int g, int n) const
{
    std::array<uint8_t,kTone> t{}; size_t a;
    if (g==0 || g==1) a = size_t(tone[size_t(2*(g*64+n))] | tone[size_t(2*(g*64+n)+1)]<<8);
    else if (g==3 && n<63) a = size_t((tone[size_t(0xd00+2*n)] | tone[size_t(0xd01+2*n)]<<8) & 0x7fff);
    else a = size_t(tone[0] | tone[1]<<8);
    std::copy_n(tone.begin()+long(a), kCommon, t.begin()); size_t src = a + kCommon;       // muted layers are not stored: the previous one is repeated
    for (int l=0;l<4;l++) { if (l && !((t[12]>>l)&1)) src -= kPartial; std::copy_n(tone.begin()+long(src), kPartial, t.begin()+partialBase(l)); src += kPartial; }
    return t;
}
void Engine::loadLive(const std::array<uint8_t,kTone>& t) { for (size_t i=0;i<kTone;i++) live[i].store(t[i]); }
std::array<uint8_t,Engine::kTone> Engine::toneData() const { std::array<uint8_t,kTone> t; for (size_t i=0;i<kTone;i++) t[i]=live[i].load(); return t; }
void Engine::setToneData(const uint8_t* d) { for (size_t i=0;i<kTone;i++) live[i].store(d[i] & 127); }

void Engine::selectSound(int i) { if (!opened) return; i = std::clamp(i,0,kSounds-1); soundIx = i; mode = 0; loadLive(romTone(i/64,i%64)); selection++; }
void Engine::selectPatch(int i)
{
    if (!opened || !patchesReady()) return; i = std::clamp(i,0,kPatches-1); const uint8_t* p = &patches[size_t(i*128)];
    patchIx = i; mode = 1; loadLive(romTone(p[31],p[32]));
    static const int map[8] = {0,0,1,1,2,3,3,3}; reverbType = map[p[10]&7]; reverbTime = p[11]&7; reverbLevel = p[12]&7; selection++;
}

// ---------------------------------------------------------------- layers
static const uint8_t kPcmPair[13] = {0,0,2,2,1,3,3,0,3,0,2,1,3}, kMix[13] = {0,1,0,1,1,0,1,3,3,2,2,2,2};
bool Engine::layerOn(int l) const { return (live[12].load()>>l)&1; }
void Engine::setLayerOn(int l, bool on) { uint8_t m = live[12].load(); live[12] = uint8_t(on ? m | (1<<l) : m & ~(1<<l)); }
int Engine::layerWave(int l) const
{
    const int s = std::min<int>(live[size_t(l<2 ? 10 : 11)].load(),12); const bool pcm = (kPcmPair[s] >> (l&1 ? 0 : 1)) & 1; const size_t b = size_t(partialBase(l));
    const int wf = live[b+4].load(); return pcm ? live[b+5].load() + (wf>1 ? 128 : 0) : (wf&1 ? SAW : SQUARE);
}
void Engine::setLayerWave(int l, int w)
{
    const size_t sb = size_t(l<2 ? 10 : 11), b = size_t(partialBase(l)); const int s = std::min<int>(live[sb].load(),12), bit = l&1 ? 1 : 2;
    int want = kPcmPair[s]; want = w>=0 ? want|bit : want&~bit;
    if (want != kPcmPair[s]) { int pick=-1; for (int i=0;i<13;i++) if (kPcmPair[i]==want && kMix[i]==kMix[s]) { pick=i; break; }
        if (pick<0) for (int i=0;i<13;i++) if (kPcmPair[i]==want && kMix[i]==0) { pick=i; break; }
        if (pick<0) for (int i=0;i<13;i++) if (kPcmPair[i]==want) { pick=i; break; }
        live[sb] = uint8_t(pick); }
    if (w>=0) { live[b+5] = uint8_t(w&127); live[b+4] = uint8_t(w>127 ? 2 : 0); } else live[b+4] = uint8_t(w==SAW ? 1 : 0);
    setLayerOn(l,true);
}
// TVF starts at +23, TVA at +41. Sampled layers have no filter, as in the original.
int Engine::get(int l, Field f) const
{
    const size_t b = size_t(partialBase(l)); auto v = [&](size_t o) { return int(live[b+o].load()); };
    switch (f) { case Cutoff: return v(23); case Reso: return v(24)*100/30; case EnvDepth: return v(28); case Attack: return v(49);
        case Decay: return (v(50)+v(51)+v(52)+1)/3; case Sustain: return v(57); case Release: return v(53); default: return 0; }
}
void Engine::set(int l, Field f, int x)
{
    x = std::clamp(x,0,100); const size_t b = size_t(partialBase(l)); auto put = [&](size_t o, int v) { live[b+o] = uint8_t(std::clamp(v,0,100)); };
    switch (f) { case Cutoff: put(23,x); break; case Reso: put(24,(x*30+50)/100); break; case EnvDepth: put(28,x); break; case Attack: put(49,x); break;
        case Decay: for (int pass=0;pass<4;pass++) { const int d = x - get(l,Decay); if (!d) break; for (size_t o=50;o<53;o++) put(o, live[b+o].load()+d); } break;
        case Sustain: put(57,x); break; case Release: put(53,x); break; default: break; }
}

// ---------------------------------------------------------------- audio thread
void Engine::sysex(uint32_t a, const uint8_t* d, int n)
{
    uint8_t m[300] = {0xF0,0x41,0x10,0x16,0x12,uint8_t(a>>14&127),uint8_t(a>>7&127),uint8_t(a&127)}; int s = m[5]+m[6]+m[7];
    for (int i=0;i<n;i++) { m[8+i] = d[i]&127; s += m[8+i]; }
    m[8+n] = uint8_t((128-(s&127))&127); m[9+n] = 0xF7; synth->playSysex(m, Bit32u(10+n), synth->getInternalRenderedSampleCount());
}
void Engine::applyState()
{
    constexpr uint32_t PART = 3u<<14, TONE = 4u<<14, SYS = 16u<<14; const uint32_t sel = selection.load();
    if (sel != appliedSelection) {
        appliedSelection = sel;
        for (int q=0;q<8;q++) send(q,0xB0,123,0,synth->getInternalRenderedSampleCount());
        for (auto& c : noteParts) c.fill(0);
        uint8_t res[9] = {32,0,0,0,0,0,0,0,0};
        if (mode.load()==1) { const uint8_t* p = &patches[size_t(patchIx.load()*128)]; std::copy_n(p+13,9,res);
            for (int q=0;q<8;q++) { const uint8_t* z = p+31+12*q; const uint8_t w[10] = {z[0],z[1],z[2],z[3],z[4],z[5],1,0,z[8],z[9]}; sysex(PART+uint32_t(q*16),w,10); }
            sent = romTone(p[31],p[32]); }
        else { const int i = soundIx.load(); const uint8_t w[10] = {uint8_t(i/64),uint8_t(i%64),24,50,12,0,1,0,100,7}; sysex(PART,w,10); sent = romTone(i/64,i%64); }
        const uint8_t zero[9] = {}; sysex(SYS+4,zero,9); sysex(SYS+4,res,9);
    }
    for (int i=0;i<kTone;) { if (live[size_t(i)].load()==sent[size_t(i)]) { i++; continue; } uint8_t r[kTone]; int n=0; while (i+n<kTone && live[size_t(i+n)].load()!=sent[size_t(i+n)]) { r[n]=live[size_t(i+n)].load(); sent[size_t(i+n)]=r[n]; n++; } sysex(TONE+uint32_t(i),r,n); i+=n; }
    const int rv[3] = {reverbType.load(),reverbTime.load(),reverbLevel.load()};
    if (rv[0]!=sentRev[0] || rv[1]!=sentRev[1] || rv[2]!=sentRev[2]) { const uint8_t b[3]={uint8_t(rv[0]),uint8_t(rv[1]),uint8_t(rv[2])}; sysex(SYS+1,b,3); std::copy_n(rv,3,sentRev); }
    synth->unitD110LowOctaves = std::clamp(low.load(),0,5);
}
uint32_t Engine::stamp(int offset) const { return synth->getInternalRenderedSampleCount() + uint32_t(offset*32000.0/host); }
void Engine::send(int part, uint8_t st, uint8_t d1, uint8_t d2, uint32_t ts) { synth->playMsg(Bit32u((st&0xF0)|(part+1)) | Bit32u(d1)<<8 | Bit32u(d2)<<16, ts); }
void Engine::midi(int off, uint8_t st, uint8_t d1, uint8_t d2)
{
    if (!opened) return; applyState(); const int ch = st&15, k = st&0xF0; const uint32_t ts = stamp(off);
    if (k==0xF0 || k==0xC0 || k==0xD0 || k==0xA0) return;
    if (ch==9) { send(8,st,d1,d2,ts); return; }                                       // channel 10 is always the rhythm part
    if (mode.load()==0) { send(0,st,d1,d2,ts); return; }                              // single sound: any channel plays it
    const uint8_t* p = &patches[size_t(patchIx.load()*128)];
    int c = ch; bool any=false; for (int q=0;q<8;q++) any |= p[22+q]==c; if (!any) c = p[22] < 16 ? p[22] : 0;   // nothing on this channel: use part 1's
    if (k==0x90 && d2) { uint8_t m=0; for (int q=0;q<8;q++) if (p[22+q]==c && d1>=p[31+12*q+10] && d1<=p[31+12*q+11]) { m |= uint8_t(1<<q); send(q,st,d1,d2,ts); } noteParts[size_t(ch)][d1] |= m; return; }
    if (k==0x80 || k==0x90) { const uint8_t m = noteParts[size_t(ch)][d1]; noteParts[size_t(ch)][d1]=0; for (int q=0;q<8;q++) if (m>>q&1) send(q,0x80,d1,64,ts); return; }
    for (int q=0;q<8;q++) if (p[22+q]==c) send(q,st,d1,d2,ts);
}
void Engine::render(float* l, float* r, int n)
{
    if (!opened) { std::fill_n(l,n,0.f); std::fill_n(r,n,0.f); return; }
    applyState(); int done = 0;
    while (done < n) {
        while (done < n && board.ready()) { board.pull(l[done], r[done]); done++; }
        if (done >= n) break;
        const int want = std::clamp(int((n-done)*32000.0/host), 1, 512);
        synth->render(buf.data(), Bit32u(want)); for (int i=0;i<want;i++) board.push(buf[size_t(2*i)]/16384.f, buf[size_t(2*i+1)]/16384.f);
    }
}
