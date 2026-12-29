#include "setup_rom.h"
#include <algorithm>
#include <cstring>
#include "keymap_edit.h"
#include "sysex.h"

namespace kv {
namespace {
constexpr size_t Header = 0x20;
uint32_t word(const Bytes& d, size_t p, int n) { uint32_t v = 0; for (int i = 0; i < n; ++i) v = v << 8 | d[p + size_t(i)]; return v; }

/** the place after the block that starts at p, or 0 if there is no block */
size_t blockEnd(const Bytes& d, size_t p) {
    if (p + 4 > d.size()) return 0;
    int64_t size = -int64_t(int32_t(word(d, p, 4))); // the size of a block of objects is negative, as in a file
    return size > 16 && size <= int64_t(d.size() - p) ? p + size_t(size) : 0;
}
ObjectPtr objectOf(int hash, const std::string& name, const Bytes& d, size_t from, size_t to, std::vector<std::string>& warnings) {
    Bytes body(d.begin() + long(from), d.begin() + long(to)); int type = hashType(hash);
    if (type == Program_) { // in the same form as the K2000 sends it: without the parts that are empty
        auto s = sysex::fileSegments(sysex::programBytes(Program(hash, name, body), true));
        if (!s) throw Error("the data is not known");
        return std::make_shared<Program>(hash, name, *s);
    }
    if (type != Keymap_) return makeObject(hash, name, body, warnings);
    if (body.size() < 28) throw Error("the data is too short");
    int last = int(word(body, 8, 2)); // the last entry of a level
    if (last > 127) throw Error("the data is not known");
    // One keymap (English Horn, setup ROM 1.0) is a byte too short. The K2000 then reads on in the next object, so do the same.
    if (last < 127) body.insert(body.end(), d.begin() + long(to), d.begin() + long(std::min(to + 6, d.size())));
    auto k = Keymap::parse(hash, name, body);
    if ((k->method & 3) == 2) { // the sample and the sound in it, in one word. Only the first K2000 has this
        for (auto& l : k->maps) for (auto& e : l) { e.ss = e.sid & 255; e.sid = (e.sid >> 8) & 255; }
        k->method = 0x17;
    }
    if (last < 127 || k->centsPerEntry != 100 || k->basePitch || (k->method & 0x18) == 0x18) { // a short form, or with the pitch of the sound itself: the K2000 shows it with an entry for each key
        auto all = keymap::entries(*k); for (size_t l = 0; l < 8; ++l) k->maps[size_t(k->velocity[l])] = all[l];
        k->method = 0x17; k->basePitch = 0; k->centsPerEntry = 100; k->entriesPerVel = 127;
    }
    if (k->method == 0x17) keymap::pack(*k);
    return k;
}
}
Objects readSetupRom(const Bytes& high, const Bytes& low, std::vector<std::string>& warnings) {
    if (high.empty() || high.size() != low.size()) throw Error("The two halves of the setup ROM do not belong together.");
    Bytes d(high.size() * 2); for (size_t i = 0; i < high.size(); ++i) { d[2 * i] = high[i]; d[2 * i + 1] = low[i]; }
    size_t p = 0, end = 0;
    for (size_t i = 0; i + Header < d.size() && !end; i += 2) if (!std::memcmp(&d[i], "SROM", 4)) { p = i + Header; end = blockEnd(d, p); }
    if (!end) throw Error("There are no objects in the setup ROM.");
    Objects out;
    for (p += 4; p + 6 <= end;) {
        // hash, size of all, and the distance from here to the data, with the name between them
        int hash = int(word(d, p, 2)); size_t size = word(d, p + 2, 2), to = word(d, p + 4, 2);
        if (!hash) break;
        if (size < 6 || p + size > end || to < 2 || 4 + to > size) throw Error("The objects in the setup ROM cannot be read.");
        std::string name; for (size_t i = p + 6; i < p + 4 + to && d[i]; ++i) name += char(d[i]);
        while (!name.empty() && name.back() == ' ') name.pop_back();
        int type = hashType(hash);
        if (type == Program_ || type == Setup_ || type == Keymap_ || type == Sample_ || type == Effect_) try {
            out[hash] = objectOf(hash, name, d, p + 4 + to, p + size, warnings);
        } catch (const std::exception& e) { warnings.push_back(std::string(typeName(hash)) + " " + std::to_string(hashID(hash)) + " \"" + name + "\": " + e.what()); }
        p += (size + 1) & ~size_t(1);
    }
    return out;
}
}
