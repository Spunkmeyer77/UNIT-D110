#pragma once
#include <array>
#include <cstdint>
#include <vector>
// Sounds from D-110 SysEx files: tones, patches and the rhythm setup (owner's manual, MIDI implementation).
struct Bank {
    static constexpr int kTone = 246, kRhythm = 340;
    std::array<std::array<uint8_t,kTone>,64> tone{}; std::array<std::array<uint8_t,128>,64> patch{}; std::array<uint8_t,kRhythm> rhythm{}; std::array<bool,64> hasTone{}, hasPatch{}; bool hasRhythm = false;
    int tones() const { int n = 0; for (bool b : hasTone) n += b; return n; } int patches() const { int n = 0; for (bool b : hasPatch) n += b; return n; } bool empty() const { return !tones() && !patches() && !hasRhythm; }
    bool single() const { return tones()==1 && !patches() && !hasRhythm; }
    static Bank read(const uint8_t*, size_t);  std::vector<uint8_t> write() const;  static std::vector<uint8_t> writeTone(const uint8_t*);
};
