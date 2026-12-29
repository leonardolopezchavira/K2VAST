// Writes the samples of the sound ROMs in a folder as WAV files, as .krz files with their sound, and as a list.
// They come from your own ROM files: keep them for yourself.
//   rom_samples <folder with ROM files> <output folder>
// The K2000 can play a part of the ROM backwards, there and back, or from inside its loop. A WAV file and a sample in the RAM
// have here the words in the order in which the sound chip reads them, so that a normal loop gives the same sound.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include "app/rom_id.h"
#include "library/library.h"
#include "player/host.h"
using namespace kv; namespace fs = std::filesystem;
namespace {
constexpr int32_t Slot = 0x400000; // words of the base ROM and of each expansion board
const struct { int slot; const char *name, *bank; } kBoards[] = { { 0, "1 Base", "K2000 Base Samples" }, { 4, "2 Orchestral", "K2000 Orchestral Samples" }, { 5, "3 Contemporary", "K2000 Contemporary Samples" } };
const std::map<std::string, std::string> kVersions{ { "3.87C-VX", "K2VX 5.00" }, { "3.87C-6.0", "Setup 6.0" }, { "3.87C-1.2TS", "Setup 1.2" }, { "3.87C-1.0", "Setup 1.0 Orchestral" }, { "1.0C", "First K2000 1.0C" } };
enum { Reverse = 1, Bidirectional = 2, PlainIfReversed = 4, FromAlt = 8, NeedsLoad = 0x40, NoLoop = 0x80 };

std::vector<int16_t> soundRom(const fs::path& folder) {
    k2::Roms r; auto add = [&](const fs::path& p) { auto n = fs::file_size(p); if (n < 1024 || n > 0x200000 || (n & (n - 1))) return; auto d = library::readFileBytes(p); const char* name = k2::app::romName(d); while (!name && k2::app::halveDump(d)) name = k2::app::romName(d); if (name) if (auto* s = k2::app::romSlot(r, name, "3.87C-VX")) *s = d; };
    for (auto& e : fs::directory_iterator(folder)) if (e.is_regular_file()) add(e.path()); else if (e.is_directory()) for (auto& f : fs::directory_iterator(e.path())) if (f.is_regular_file()) add(f.path());
    std::vector<int16_t> v(size_t(6 * Slot)); for (size_t i = 0; i < 8; i += 2) for (size_t k = 0; k < r.pcm[i].size() && k < r.pcm[i + 1].size(); ++k) v[i / 2 * 0x100000 + k] = int16_t(r.pcm[i][k] << 8 | r.pcm[i + 1][k]);
    for (auto [chips, slot] : { std::pair{ &r.rm1, 4 }, std::pair{ &r.rm2, 5 } }) { size_t w = size_t(slot) * Slot; for (auto& c : *chips) for (size_t k = 0; k + 1 < c.size(); k += 2) v[w++] = int16_t(c[k + 1] << 8 | c[k]); }
    return v;
}
/** what the sound chip plays: all words once, then again from loop to the end. No loop: loop is the last word */
struct Played { std::vector<int16_t> words; int loop = 0, alt = -1; const char* how = ""; bool loops() const { return loop + 1 < int(words.size()); } };
Played played(const SoundHeader& h, const std::vector<int16_t>& rom) {
    Played p; auto put = [&](int64_t from, int64_t to) { for (int64_t i = from; from <= to ? i <= to : i >= to; from <= to ? ++i : --i) p.words.push_back(rom.at(size_t(i))); };
    bool once = h.flags & NoLoop;
    if (h.flags & Reverse) { put(h.end, h.start); p.loop = int(p.words.size()) - 1 - (once ? 0 : h.loop - h.start); p.how = "reversed"; return p; }
    int64_t s = h.flags & FromAlt ? h.alt : h.start, l = once ? h.end : h.loop, e = h.end; put(s, e);
    if (h.flags & Bidirectional && l < e) { if (l < s) throw Error("A sample goes back to a place before its start."); p.loop = int(l - s); if (e - l > 1) put(e - 1, l + 1); p.how = "there and back"; }
    else if (l < s) { put(l, s - 1); p.how = "starts inside its loop"; }
    else p.loop = int(l - s);
    int64_t a = h.flags & FromAlt ? h.start : h.alt; // the other start, if it is a part of these words
    if (a >= s && a <= e) p.alt = int(a - s); else if (a < s && a >= l && !(h.flags & Bidirectional)) p.alt = int(e - s + 1 + a - l);
    return p;
}
/** the key at which the K2000 plays the sound at its own rate. The highest pitch in the header decides this, not the root key */
double unity(const SoundHeader& h) { return (h.maxPitch + 1200 - 1200 * std::log2(96000e-9 * h.period)) / 100; }
Bytes wav(const Played& p, const SoundHeader& h) {
    Bytes b; auto str = [&](const char* t) { b.insert(b.end(), t, t + 4); }; auto u16 = [&](uint32_t v) { b.push_back(uint8_t(v)); b.push_back(uint8_t(v >> 8)); }; auto u32 = [&](uint32_t v) { u16(v & 0xffff); u16(v >> 16); };
    uint32_t n = uint32_t(p.words.size()), rate = uint32_t(std::lround(1e9 / h.period)), smpl = p.loops() ? 60 : 36; double key = std::clamp(unity(h), 0., 127.99); auto whole = uint32_t(key);
    str("RIFF"); u32(4 + 24 + 8 + 2 * n + 8 + smpl); str("WAVE"); str("fmt "); u32(16); u16(1); u16(1); u32(rate); u32(2 * rate); u16(2); u16(16); str("data"); u32(2 * n); for (int16_t w : p.words) u16(uint16_t(w));
    str("smpl"); u32(smpl); u32(0); u32(0); u32(uint32_t(h.period)); u32(whole); u32(uint32_t((key - whole) * 4294967296.)); u32(0); u32(0); u32(p.loops()); u32(0); if (p.loops()) { u32(0); u32(0); u32(uint32_t(p.loop)); u32(n - 1); u32(0); u32(0); }
    return b;
}
/** the same sample with its sound in the RAM */
std::shared_ptr<Sample> inRam(const Sample& s, const std::vector<int16_t>& rom) {
    auto o = std::make_shared<Sample>(s);
    // The K2000 does not use the natural envelope and the volume adjust of a sample in the ROM that has both flags. Only samples with one root have them.
    if (s.headers.size() == 1 && (s.headers[0].flags & (Reverse | PlainIfReversed)) == (Reverse | PlainIfReversed)) { o->tail.clear(); for (int v : { 0, 16000, 0, 0, -560, 0 }) { o->tail.push_back(uint8_t(v >> 8)); o->tail.push_back(uint8_t(v)); } o->headers[0].envelope = 8; o->headers[0].altEnvelope = 6; o->headers[0].volumeAdjust = o->headers[0].altVolumeAdjust = 0; }
    for (auto& h : o->headers) {
        auto p = played(h, rom); Bytes d; for (int16_t w : p.words) { d.push_back(uint8_t(uint16_t(w) >> 8)); d.push_back(uint8_t(w)); }
        if (h.flags & FromAlt) { std::swap(h.volumeAdjust, h.altVolumeAdjust); std::swap(h.envelope, h.altEnvelope); h.envelope = int16_t(h.envelope + 2); h.altEnvelope = int16_t(h.altEnvelope - 2); } // the offsets count from their own place
        h.flags = (h.flags & ~(Reverse | Bidirectional | FromAlt | NoLoop)) | 0x70 | (p.loops() ? 0 : NoLoop); h.start = 0; h.alt = std::max(0, p.alt); h.loop = p.loop; h.end = int32_t(p.words.size()) - 1; h.sound = Sound::of(std::move(d));
    }
    return o;
}
/** the name of one root, or empty. It is in the data after the headers */
std::string rootName(const Sample& s, size_t i) {
    auto body = s.body(); size_t at = 12 + 32 * i + 6 + size_t(s.headers[i].offsetToName); std::string n; if (!s.headers[i].offsetToName) return n;
    for (; at < body.size() && body[at]; ++at) n += char(body[at]);
    while (!n.empty() && n.back() == ' ') n.pop_back();
    return n;
}
std::string fileName(std::string n) { for (char& c : n) if (uint8_t(c) < 32 || strchr("/\\:*?\"<>|", c)) c = '-'; while (!n.empty() && (n.back() == ' ' || n.back() == '.')) n.pop_back(); return n; }
std::string csvText(const std::string& t) { std::string o = "\""; for (char c : t) { if (c == '"') o += c; o += c; } return o + "\""; }
bool same(const Object& a, const Object& b) { return a.name == b.name && a.body() == b.body(); }
}
int main(int argc, char** argv) {
    if (argc < 3) { printf("rom_samples <folder with ROM files> <output folder>\n"); return 1; }
    try {
        fs::path out = argv[2]; auto rom = soundRom(argv[1]); auto roms = player::findRoms(argv[1]);
        struct Found { std::shared_ptr<const Sample> sample; std::vector<std::string> versions; }; std::map<int, std::vector<Found>> all; // first the one of the newest setup ROM
        for (auto& v : roms.versions()) { roms.use(v); int n = 0; for (auto& [h, o] : player::builtInObjects(roms, player::factoryMemory(roms))) if (auto s = as<Sample>(o)) { ++n; auto& l = all[h]; auto i = std::find_if(l.begin(), l.end(), [&](auto& f) { return same(*f.sample, *s); }); if (i == l.end()) i = l.insert(l.end(), { s, {} }); i->versions.push_back(kVersions.at(v)); } printf("%s: %d samples\n", v.c_str(), n); fflush(stdout); }
        std::string list = "Board,Number,Sample,Root,Root name,File,Setup ROMs,Root key,Root key (MIDI),Key of the WAV pitch,Rate (Hz),Frames,Seconds,Loop start,Loop end,Plays,Alternate start,Volume adjust (0.5 dB),ROM start,ROM alternate start,ROM loop,ROM end\n";
        std::map<int, Objects> banks; int files = 0;
        for (auto& [hash, l] : all) for (size_t k = 0; k < l.size(); ++k) {
            auto& s = *l[k].sample; auto board = std::begin(kBoards); for (auto& b : kBoards) if (s.headers.at(0).start / Slot == b.slot) board = &b;
            std::string versions; for (auto& v : l[k].versions) versions += (versions.empty() ? "" : "; ") + v;
            if (k == 0) banks[board->slot][hash] = inRam(s, rom);
            char num[16]; snprintf(num, sizeof num, "%03d ", s.id()); auto folder = fs::path(board->name) / (num + fileName(s.name) + (k ? " (" + l[k].versions[0] + ")" : ""));
            for (size_t i = 0; i < s.headers.size(); ++i) {
                auto& h = s.headers[i]; if (h.start / Slot != board->slot || h.end / Slot != board->slot) throw Error(s.name + " uses more than one board.");
                auto p = played(h, rom); if (k) { auto& first = l[0].sample->headers; if (i < first.size() && first[i].maxPitch == h.maxPitch && first[i].period == h.period && played(first[i], rom).words == p.words) continue; } // only what is different
                std::string name = rootName(s, i); char n[16]; snprintf(n, sizeof n, "%02d ", int(i) + 1); auto file = folder / (n + fileName((name.empty() ? s.name : name) + " " + noteName(h.rootKey)) + ".wav");
                fs::create_directories(out / "WAV" / folder); library::writeFileBytes(out / "WAV" / file, wav(p, h)); ++files;
                char t[256]; snprintf(t, sizeof t, ",%s,%d,%.2f,%ld,%zu,%.3f,", noteName(h.rootKey).c_str(), h.rootKey, unity(h), std::lround(1e9 / h.period), p.words.size(), double(p.words.size()) * h.period / 1e9);
                list += std::string(board->name + 2) + "," + std::to_string(s.id()) + "," + csvText(s.name) + "," + std::to_string(i + 1) + "," + csvText(name) + "," + csvText(file.generic_string()) + "," + csvText(versions) + t + (p.loops() ? std::to_string(p.loop) + "," + std::to_string(p.words.size() - 1) : ",") + "," + p.how + "," + (p.alt >= 0 ? std::to_string(p.alt) : "") + "," + std::to_string(h.flags & FromAlt ? h.altVolumeAdjust : h.volumeAdjust);
                for (int32_t v : { h.start, h.alt, h.loop, h.end }) list += "," + std::to_string(v);
                list += "\n";
            }
        }
        for (auto& b : kBoards) if (auto i = banks.find(b.slot); i != banks.end()) { library::writeFileBytes(out / (std::string(b.bank) + ".krz"), writeFile(i->second, false)); printf("%s: %zu samples\n", b.bank, i->second.size()); }
        library::writeFileBytes(out / "Sample list.csv", Bytes(list.begin(), list.end())); printf("%d WAV files\n", files);
    } catch (const std::exception& e) { printf("%s\n", e.what()); return 1; }
}
