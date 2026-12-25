#include "Sysex.h"
#include <algorithm>
static constexpr uint32_t at(int a, int b, int c) { return uint32_t(a<<14 | b<<7 | c); }
static constexpr uint32_t RHYTHM = at(3,1,16), TEMP = at(4,0,0), PATCH = at(6,0,0), TONE = at(8,0,0);
static void add(std::vector<uint8_t>& o, uint32_t a, const uint8_t* d, int n)
{
    const uint8_t h[8] = {0xF0,0x41,0x10,0x16,0x12,uint8_t(a>>14&127),uint8_t(a>>7&127),uint8_t(a&127)}; o.insert(o.end(),h,h+8); int s = h[5]+h[6]+h[7]; for (int i=0;i<n;i++) { o.push_back(d[i]&127); s += d[i]&127; } o.push_back(uint8_t((128-(s&127))&127)); o.push_back(0xF7);
}
Bank Bank::read(const uint8_t* d, size_t n)
{
    struct Raw { std::vector<uint8_t> v, has; explicit Raw(size_t k) : v(k), has(k) {} void put(uint32_t base, uint32_t a, const uint8_t* p, size_t c) { for (size_t i=0;i<c;i++) { const uint32_t x = a+uint32_t(i); if (x>=base && x-base<v.size()) { v[x-base] = p[i]; has[x-base] = 1; } } } bool all(size_t a, size_t k) const { return std::all_of(has.begin()+long(a),has.begin()+long(a+k),[](uint8_t b){ return b!=0; }); } };
    Raw t(64*256), p(8192), r(kRhythm); std::vector<std::array<uint8_t,kTone>> singles; Bank b;
    for (size_t i=0;i<n;) {
        if (d[i]!=0xF0) { i++; continue; } size_t j = i+1; while (j<n && !(d[j]&128)) j++; const uint8_t* m = d+i; const size_t len = j-i+1;
        if (j<n && d[j]==0xF7 && len>10 && m[1]==0x41 && m[3]==0x16 && (m[4]==0x12 || m[4]==0x42)) { int s = 0; for (size_t q=5;q<len-1;q++) s += m[q];
            if (!(s&127)) { const uint32_t a = at(m[5],m[6],m[7]); const size_t c = len-10; t.put(TONE,a,m+8,c); p.put(PATCH,a,m+8,c); r.put(RHYTHM,a,m+8,c);
                if ((a==at(2,0,0) || (a>=TEMP && a<TEMP+8*kTone && (a-TEMP)%kTone==0)) && c>=size_t(kTone)) { std::array<uint8_t,kTone> x; std::copy_n(m+8,kTone,x.begin()); singles.push_back(x); } } }
        i = j; }
    for (size_t k=0;k<64;k++) { if (t.all(k*256,kTone)) { std::copy_n(t.v.begin()+long(k*256),kTone,b.tone[k].begin()); b.hasTone[k] = true; } if (p.all(k*128,128)) { std::copy_n(p.v.begin()+long(k*128),128,b.patch[k].begin()); b.hasPatch[k] = true; } }
    if (r.all(0,kRhythm)) { std::copy_n(r.v.begin(),kRhythm,b.rhythm.begin()); b.hasRhythm = true; } for (auto& x : singles) for (size_t k=0;k<64;k++) if (!b.hasTone[k]) { b.tone[k] = x; b.hasTone[k] = true; break; } return b;
}
std::vector<uint8_t> Bank::write() const
{
    std::vector<uint8_t> o; for (size_t k=0;k<64;k++) if (hasPatch[k]) add(o,PATCH+uint32_t(k*128),patch[k].data(),128); for (size_t k=0;k<64;k++) if (hasTone[k]) add(o,TONE+uint32_t(k*256),tone[k].data(),kTone); if (hasRhythm) { add(o,RHYTHM,rhythm.data(),256); add(o,RHYTHM+256,rhythm.data()+256,kRhythm-256); } return o;
}
std::vector<uint8_t> Bank::writeTone(const uint8_t* d) { std::vector<uint8_t> o; add(o,TEMP,d,kTone); return o; }
