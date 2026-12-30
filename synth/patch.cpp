#include "patch.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <mutex>
#include <optional>
#include "core/keymap_edit.h"
#include "core/program.h"

namespace kv::synth {
// ---------------------------------------------------------------- the memory of the samples
namespace {
/** what is in the memory already, for another program or another copy of the plug-in */
std::shared_ptr<const Words> shared(uint64_t key, const std::function<Words()>& make) {
    static std::mutex lock; static std::map<uint64_t, std::weak_ptr<const Words>> all; std::lock_guard<std::mutex> l(lock);
    for (auto i = all.begin(); i != all.end();) i = i->second.expired() ? all.erase(i) : std::next(i);
    if (auto w = all[key].lock()) return w;
    auto w = std::make_shared<const Words>(make()); all[key] = w; return w;
}
uint64_t mix(uint64_t h, uint64_t v) { h = (h ^ v) * 0xff51afd7ed558ccdull; return h ^ h >> 32; }
uint64_t hash(uint64_t h, const uint8_t* p, size_t n) { h = mix(h, n); for (size_t i = 0; i + 8 <= n; i += 8) { uint64_t v; std::memcpy(&v, p + i, 8); h = mix(h, v); } for (size_t i = n & ~size_t(7); i < n; ++i) h = mix(h, p[i]); return h; }
std::shared_ptr<const Words> soundWords(const uint8_t* d, size_t frames) {
    return shared(hash(7, d, 2 * frames), [&] { Words w(frames); for (size_t i = 0; i < frames; ++i) w[i] = int16_t(d[2 * i] << 8 | d[2 * i + 1]); return w; });
}
}
SampleRom sampleRom(const std::map<std::string, Bytes>& files) {
    SampleRom out; auto get = [&](std::vector<const char*> names) { std::vector<const Bytes*> v; for (auto* n : names) { auto i = files.find(n); if (i == files.end() || i->second.empty()) return std::vector<const Bytes*>{}; v.push_back(&i->second); } return v; };
    auto key = [](uint64_t h, const std::vector<const Bytes*>& v) { for (auto* b : v) h = hash(h, b->data(), b->size()); return h; };
    if (auto v = get({ "pcm1h", "pcm1l", "pcm2h", "pcm2l", "pcm3h", "pcm3l", "pcm4h", "pcm4l" }); !v.empty()) // the high and the low bytes are in chips of their own
        out.push_back({ 0, shared(key(1, v), [&] { Words w; for (size_t c = 0; c < v.size(); c += 2) for (size_t i = 0; i < std::min(v[c]->size(), v[c + 1]->size()); ++i) w.push_back(int16_t((*v[c])[i] << 8 | (*v[c + 1])[i])); return w; }) });
    int64_t at = 0x1000000;
    for (auto& board : { std::vector<const char*>{ "rm1_1", "rm1_2", "rm1_3", "rm1_4" }, { "rm2_1", "rm2_2", "rm2_3", "rm2_4" } }) { // low byte first
        if (auto v = get(board); !v.empty()) out.push_back({ at, shared(key(2, v), [&] { Words w; for (auto* c : v) for (size_t i = 0; i + 1 < c->size(); i += 2) w.push_back(int16_t((*c)[i + 1] << 8 | (*c)[i])); return w; }) });
        at += 0x400000;
    }
    return out;
}

// ---------------------------------------------------------------- the program
namespace {
constexpr int Warp4 = 38;
NaturalEnvelope natural(const Bytes& tail, int at) {
    NaturalEnvelope e; bool held = false;
    for (size_t i = size_t(std::max(at, 0)); at >= 0 && i + 4 <= tail.size() && e.parts.size() < 64; i += 4) {
        int slope = int16_t(tail[i] << 8 | tail[i + 1]); NaturalEnvelope::Part p{ slope < 0 ? slope + 1 : slope, tail[i + 2] << 8 | tail[i + 3] }; e.parts.push_back(p); if (held) return e; // the part after the held one is the release
        held = !p.words;
    }
    return { { { 0, 0 }, { -1599, 0 } } };
}
struct Maker {
    Patch& patch; const Objects &bank, &builtIn; const SampleRom& rom; std::vector<std::string>& problems; std::map<int, std::vector<int32_t>> done; // sample number -> its zones, by header
    void say(const std::string& t) { if (std::find(problems.begin(), problems.end(), t) == problems.end()) problems.push_back(t); }
    ObjectPtr find(int hash, const std::string& user) {
        for (auto* o : { &bank, &builtIn }) if (auto i = o->find(hash); i != o->end()) return i->second;
        say(std::string(typeName(hash)) + " " + std::to_string(hashID(hash)) + ", which \"" + user + "\" uses, is not there."); return nullptr;
    }
    const std::vector<int32_t>& sample(int id, const std::string& user) {
        if (auto i = done.find(id); i != done.end()) return i->second;
        auto& out = done[id]; auto s = as<Sample>(find(makeHash(id, Sample_), user)); if (!s) return out;
        int H = int(s->headers.size());
        for (int n = 0; n < H; ++n) {
            auto& h = s->headers[size_t(n)]; Zone z; int64_t base = 0; out.push_back(-1);
            if (h.needsLoad()) {
                if (!h.sound || h.sound.size < size_t(2 * h.frames())) { say("The sound of sample \"" + s->name + "\" is not there."); continue; }
                auto w = soundWords(h.sound.data(), size_t(h.frames())); patch.words.push_back(w); patch.sampleBytes += int64_t(2 * w->size()); z.data = w->data(); z.size = int64_t(w->size()); base = h.start;
            } else {
                for (auto& p : rom) if (h.start >= p.at && h.end < p.at + int64_t(p.words->size())) { patch.words.push_back(p.words); z.data = p.words->data(); z.size = int64_t(p.words->size()); base = p.at; }
                if (!z.data) { if (h.end > h.start) say("The ROM with sample \"" + s->name + "\" is not there."); continue; }
            }
            z.start = h.start - base; z.end = h.end - base; auto inside = [&](int64_t x, int64_t otherwise) { return x >= 0 && x <= z.end ? x : otherwise; };
            z.alt = inside(h.alt - base, z.start); z.loop = h.looped() ? inside(h.loop - base, z.start) : z.end; z.back = inside(h.loop - base, z.start);
            z.volume = 100 * h.volumeAdjust; z.altVolume = 100 * h.altVolumeAdjust; z.maxPitch = h.maxPitch; z.rings = h.flags & 4; z.looped = h.looped(); z.bothWays = h.flags & 2; z.backward = !z.bothWays && h.flags & 1; z.startsAtAlt = h.flags & 8;
            int places = H * 32 - 32 - 32 * n; // from the field of this header to the first envelope
            z.envelope = natural(s->tail, s->recalcEnvelopes ? 0 : h.envelope - places - 8); z.altEnvelope = natural(s->tail, s->recalcEnvelopes ? 0 : h.altEnvelope - places - 6);
            out.back() = int32_t(patch.zones.size()); patch.zones.push_back(std::move(z));
        }
        return out;
    }
    std::shared_ptr<const KeyTable> keys(int id, const std::string& user) {
        if (!id) return nullptr;
        auto k = as<Keymap>(find(makeHash(id, Keymap_), user)); if (!k) return nullptr;
        auto all = keymap::entries(*k); auto t = std::make_shared<KeyTable>();
        for (size_t l = 0; l < 8; ++l) for (size_t i = 0; i < 128; ++i) {
            auto& e = all[l][i]; auto& to = (*t)[l][i]; to.tuning = int16_t(e.tuning); to.volume = int16_t(e.vol); int sid = e.sid & 1023; if (!sid || sid == keymap::Silence) continue;
            auto& z = sample(sid, k->name); int header = (k->method & 1 ? e.ss : 1) - 1; if (header < 0 || header >= int(z.size())) continue;
            auto s = as<Sample>(find(makeHash(sid, Sample_), k->name)); int right = s && s->stereo() && header + 1 < int(z.size()) ? header + 1 : header;
            to.zone[0] = z[size_t(header)]; to.zone[1] = z[size_t(right)];
        }
        return t;
    }
    static int ticks(double seconds) { return seconds > 0 ? std::max(1, int(std::lround(seconds / TickSeconds))) : 0; }
    static EnvelopeSettings envelope(const Program& p, int n, int which) {
        EnvelopeSettings s; auto& e = prog::envelope(which); bool amp = which == prog::AMPENV;
        for (size_t i = 0; i < 7; ++i) {
            int level = e.points[i].level ? prog::get(p, n, *e.points[i].level) : 0;
            s.points[i] = { !amp ? std::min(level / 100., 32767. / 32768) : e.points[i].level ? percentUnits(level) : Silence, ticks(prog::scale(e.points[i].time.scale).num(prog::get(p, n, e.points[i].time)).value_or(0)) };
        }
        int loop = prog::get(p, n, e.loop); s.loopTo = loop & 3; s.bothWays = loop & 4; s.repeats = prog::get(p, n, e.count); return s;
    }
    /** layer: prog::Global for those that all layers share */
    static ModSettings mods(const Program& p, int layer) {
        ModSettings s;
        for (auto& m : prog::modulators(layer == prog::Global)) {
            auto get = [&](const char* id) { for (auto& f : m.fields) if (f.id == id) return prog::get(p, layer, f); return 0; }; auto shown = [&](const char* id, const char* scale) { return prog::scale(scale).num(get(id)).value_or(0); }; int i = m.tag & 3;
            if (m.tag < 20) s.asr[i] = { get("trigger"), get("mode"), ticks(shown("delay", "time")), ticks(shown("attack", "time")), ticks(shown("release", "time")) };
            else if (m.tag < 24) s.lfo[i] = { get("shape"), shown("minRate", "lfoRate"), shown("maxRate", "lfoRate"), get("rateCtl"), get("phase") / 4. };
            else s.fun[i] = { get("fun"), get("a"), get("b") };
        }
        return s;
    }
    /** Some factory programs have numbers past the end of a scale. The K2000 goes on in the same steps, except for a width, which stays at 5 octaves, and the range of a slow oscillator, which stays at 1000 Hz */
    static double numberOf(const prog::Scale& s, int raw) {
        if (auto x = s.num(raw)) return *x; if (s.max <= s.min) return 0; if (raw > s.max && (&s == &prog::scale("octWidth") || &s == &prog::scale("hzRange"))) return *s.num(s.max);
        int end = raw > s.max ? s.max : s.min, next = raw > s.max ? end - 1 : end + 1; double x = *s.num(end); return x + (x - *s.num(next)) * std::abs(raw - end);
    }
    /** an input page. scale: from what the page shows to the unit of its law */
    static Layer::Page page(const Program& p, int n, int block, const std::string& name) {
        Layer::Page to; auto fields = prog::inputFields(block, name); double by = name == "PWM" || name == "POS" || name == "XFD" ? 100 : name == "WID" || name == "AMT" ? 1000 : name == "FRQ" || name == "SEP" || name == "PCH" ? 1 : 200; bool slow = name == "LF";
        auto raw = [&](const char* id) { for (auto& f : fields) if (f.id == id) return prog::get(p, n, f); return 0; };
        auto shown = [&](const char* id) { for (auto& f : fields) if (f.id == id) return f.scale.empty() ? double(prog::get(p, n, f)) : numberOf(prog::scale(f.scale), prog::get(p, n, f)); return 0.; };
        auto value = [&](const char* id) { double x = shown(id); return slow ? 1200 * std::log2(std::max(x, .001)) : x * by; };
        if (name == "FRQ" || name == "PCH") to.adjust = 100 * raw("coarse") + raw("fine"); else if (name == "SEP") to.adjust = shown("coarse") + raw("fine"); else if (slow) to.adjust = value("coarse") + value("fine"); else to.adjust = value("adjust");
        if (name == "PWM") to.adjust = by * int8_t(raw("adjust")); // three factory layers have more than 127, which the K2000 reads as less than 0
        to.key = value("keyTrack") / (slow ? 12 : 1); to.velocity = value("velTrack"); to.falls = by == 200 && !slow && name != "RES"; to.both = slow || name == "PCH" || name == "PWM" || name == "POS" || name == "XFD";
        if (slow) to.key = std::round(to.key); // whole cents, as the K2000 has it
        if (name == "PCH") to.hz = raw("fineHz") / 10.;
        for (auto& f : fields) if (f.id == "keyStart") { to.startsAtKey = true; to.keyStart = prog::get(p, n, f); }
        to.moves = { raw("src1"), raw("src2"), raw("depthCtl"), value("depth"), value("minDepth"), value("maxDepth") };
        if (name == "XFD") for (double* x : { &to.key, &to.velocity, &to.moves.depth, &to.moves.min, &to.moves.max }) *x *= 2;
        return to;
    }
    /** the functions of a layer: what they do to the signal, and what sets their control numbers */
    void functions(const Program& p, int n, int algorithm, Layer& l) {
        std::array<int, 5> codes{}; using Law = Layer::Law; auto& c = l.controls; c[3].law = Law::Volume; c[3].page = page(p, n, 4, "AMP"); // also if block 4 has no function
        auto blocks = prog::blocks(p, n); for (auto& b : blocks) codes[size_t(b.block)] = b.code;
        if (!makeChain(algorithm, codes, l.chain)) say("\"" + p.name + "\" uses a function that the new engine does not have, and plays without it.");
        if (l.chain.two) c[2].law = Law::Volume;
        for (auto& b : blocks) for (auto& x : b.pages) {
            size_t k = size_t(x.block - 1); auto g = page(p, n, x.block, x.page); int pad = 0; for (auto& f : prog::inputFields(x.block, x.page)) if (f.id == "pad") pad = prog::get(p, n, f);
            bool oscillator = b.code == 66 || b.code == 67 || b.code == 68 || b.code == 72; if (oscillator) k = x.page == "PCH" ? 2 : 1; // the depth comes first there
            auto& to = c[k]; l.chain.stages[k].pad = uint8_t(pad);
            if (x.page == "POS") { l.position = g; l.panned = true; continue; }
            if (x.page == "ODD") g.keyStart = c[k - 1].page.keyStart; // the original takes that of the even harmonics
            if (b.code == 57 && x.page == "FRQ") l.gates = g.falls = true;
            if (b.code >= 12 && b.code <= 14) g.falls = false;
            to.page = g; if (to.law == Law::Volume) continue;
            to.law = x.page == "FRQ" ? (b.pages.size() > 1 && (b.pages[1].page == "RES" || b.pages[1].page == "WID") ? Law::Pair : b.code == 73 ? Law::Resonant : Law::Pole) : x.page == "RES" ? Law::Resonance : x.page == "WID" ? Law::Width : x.page == "SEP" ? Law::Pole
                : x.page == "AMT" ? Law::Amount : x.page == "PWM" ? Law::Percent : x.page == "PCH" ? Law::Pitch : x.page == "LF" ? Law::Slow : x.page == "XFD" ? Law::Fade : Law::Level;
            if (x.page == "RES" || x.page == "WID" || x.page == "SEP") to.first = int8_t(b.block - 1);
        }
        if (l.panned) c[2].page = c[3].page;
    }
    std::optional<Layer> layer(const Program& p, int n) {
        auto get = [&](const char* group, const char* id) { return prog::get(p, n, prog::field(group, id)); };
        auto shown = [&](const char* group, const char* id) { auto& f = prog::field(group, id); int v = prog::get(p, n, f); return f.scale.empty() ? double(v) : prog::scale(f.scale).num(v).value_or(0); };
        auto not_ = [&](const std::string& what) { say("The new engine does not have " + what + " yet, so \"" + p.name + "\" plays without it."); };
        int algorithm = prog::get(p, n, prog::algorithmField());
        Layer l; l.sampled = prog::usesKeymap(algorithm); l.loKey = get("range", "loKey"); l.hiKey = get("range", "hiKey");
        l.stereo = get("keymap", "stereo"); l.keys[0] = keys(get("keymap", "keymap"), p.name); if (l.stereo) l.keys[1] = keys(get("keymap", "keymap2"), p.name);
        l.transpose = get("keymap", "transpose"); l.timbre = get("keymap", "timbre"); l.keymapKeyTrack = int(shown("keymap", "kmKeyTrack")); l.keymapVelTrack = int(shown("keymap", "kmVelTrack"));
        l.playback = Playback(get("keymap", "playback") & 3); l.altSource = get("keymap", "altSwitch");
        l.coarse = get("pitch", "coarse"); l.fine = get("pitch", "fine"); l.fineHz = get("pitch", "fineHz") / 10.; l.keyTrack = int(shown("pitch", "keyTrack")); l.velTrack = int(shown("pitch", "velTrack"));

        functions(p, n, algorithm, l);
        auto output = [&](int block, Layer::Output& to) { auto f = prog::outputFields(block); auto o = [&](size_t i) { return prog::get(p, n, f[i]); }; to.pair = o(0) & 3; to.pan[0] = o(1); to.pan[1] = o(2); to.panMode = o(3); to.gain = o(4); };
        output(4, l.out); output(3, l.second);

        l.natural = prog::get(p, n, prog::ampModeField()) != 0; l.envelope = envelope(p, n, prog::AMPENV); l.env2 = envelope(p, n, prog::ENV2); l.env3 = envelope(p, n, prog::ENV3); l.mods = mods(p, n);
        size_t k = 0; for (const char* part : { "attack", "decay", "release" }) {
            auto& s = l.speed[k]; auto value = [&](const char* name) { for (auto& f : prog::envctlGroups()[k].fields) if (f.id == std::string(part) + name) return f.kind == prog::Kind::Source ? prog::get(p, n, f) : prog::scale(f.scale).num(prog::get(p, n, f)).value_or(1); return 1.; };
            s.adjust = value("Adjust"); s.key = value("Key"); s.velocity = value("Vel"); s.source = int(value("Src")); s.depth = value("Depth"); ++k;
        }
        l.pitch = { get("pitch", "src1"), get("pitch", "src2"), get("pitch", "depthCtl"), shown("pitch", "depth"), shown("pitch", "minDepth"), shown("pitch", "maxDepth") };
        l.fade = get("crossfade", "xfade"); l.fadeReverse = get("crossfade", "xfadeSense");
        l.loVel = get("range", "loVel"); l.hiVel = 7 - get("range", "hiVel"); l.enable = get("enable", "enable"); l.enableReverse = !get("enable", "enableSense"); l.enableMin = get("enable", "enableMin"); l.enableMax = get("enable", "enableMax");
        l.atKeyUp = get("playing", "trigger"); l.opaque = get("playing", "opaque"); l.delaySource = get("playing", "delaySrc"); l.minDelay = shown("playing", "minDelay"); l.maxDelay = shown("playing", "maxDelay"); l.bend = decltype(l.bend)(get("playing", "bendMode"));
        l.obeysSustain = !get("pedals", "susPedal"); l.obeysSostenuto = !get("pedals", "sosPedal"); l.obeysFreeze = !get("pedals", "frzPedal"); l.ignoresRelease = get("pedals", "ignRelease"); l.throughAttack = get("pedals", "throughAttack"); l.untilDecay = get("pedals", "untilDecay");
        for (int i : { 0, 1 }) { auto s = std::to_string(i + 1); l.trigLevel[i] = get("vtrig", ("vtrig" + s).c_str()); l.trigReverse[i] = get("vtrig", ("vtrigSense" + s).c_str()); }
        for (int shared : { n, int(prog::Global) }) for (auto& x : (shared == n ? l.mods : mods(p, prog::Global)).fun) if (x.function == Warp4) not_("the FUN equation warp4(a,b)");
        return l;
    }
};
}
std::shared_ptr<Patch> makePatch(const Program& p, const Objects& bank, const Objects& builtIn, const SampleRom& rom, std::vector<std::string>& problems) {
    if (auto why = prog::whyNotEditable(p); !why.empty()) { problems.push_back(why); return nullptr; }
    auto patch = std::make_shared<Patch>(); Maker m{ *patch, bank, builtIn, rom, problems, {} };
    auto fx = [&](const char* group, const char* id) { return prog::get(p, prog::Global, prog::field(group, id)); }; auto& e = patch->effect; e.wet = fx("effect", "wetDry"); e.wetSource = fx("effect", "wetSrc"); e.wetDepth = fx("effect", "wetDepth");
    e.moves[0] = { fx("fxmodA", "fxParam1"), fx("fxmodA", "fxAdjust1"), fx("fxmodA", "fxSrc1"), fx("fxmodA", "fxDepth1") }; e.moves[1] = { fx("fxmodB", "fxParam2"), fx("fxmodB", "fxAdjust2"), fx("fxmodB", "fxSrc2"), fx("fxmodB", "fxDepth2") };
    if (auto o = e.wet || (e.wetDepth && e.wetSource) ? std::dynamic_pointer_cast<const Plain>(m.find(prog::effectHash(fx("effect", "effect")), p.name)) : nullptr) e.values = effectValues(*o);
    for (int n = 0; n < p.layers(); ++n) if (auto l = m.layer(p, n)) patch->layers.push_back(std::move(*l));
    auto common = [&](const char* id) { return prog::get(p, prog::Global, prog::field("common", id)); }; auto shown = [&](const char* id) { return prog::scale(prog::field("common", id).scale).num(common(id)).value_or(0); };
    patch->bend = shown("bendRange"); patch->glideRate = shown("portaRate"); patch->mono = common("mono"); patch->legato = !common("legato"); patch->glides = common("porta"); patch->glidesAtStart = !common("attackPorta"); patch->shares = common("globals");
    if (patch->shares) patch->shared = Maker::mods(p, prog::Global);
    if (patch->layers.empty()) return nullptr;
    return patch;
}

// ---------------------------------------------------------------- a note
namespace {
const Zone nothing;
const EnvelopeSettings gate; // full level, no times
/** so many Hz are not the same number of cents at each pitch (0 cents: C4). The K2000 allows up to 19 cents */
int centsOfHz(double hz, double cents) { return hz == 0 ? 0 : int(std::clamp(1200 * std::log2(std::max(.01, 1 + hz / (523.2511 * std::exp2(cents / 1200)))), -19., 19.)); }
int byVelocity(int cents, int velocity) { return int(std::floor(cents * (2. * velocity / 127 - 1))); }
}
const Key& Patch::entry(const Layer& l, int side, double key, int velocity) const {
    // The tracking of the keymap moves the key that finds the sample. The pitch goes on in cents
    double moved = 6000 + l.keymapKeyTrack * (key - 60) + byVelocity(l.keymapVelTrack, velocity); int place = int(std::floor(moved / 100)) + l.transpose - l.timbre;
    return (*l.keys[side])[size_t(velocity >> 4)][size_t(std::clamp(place - keymap::FirstNote, 0, 127))];
}
Start Patch::start(const Layer& l, int side, int key, int velocity, bool atAlt) const {
    Start s; s.side = side; int fromKey = int(std::floor((key - 60) / 16.)), other = int(std::floor((60 - key) / 16.));
    auto turned = [&](const Layer::Output& o) { return std::clamp(o.pan[side] + (o.panMode == 2 ? fromKey : o.panMode == 3 ? other : 0), -7, 7); }; s.pan = turned(l.out); s.pan2 = turned(l.second);
    if (side && (!l.stereo || !l.sampled)) return s;
    // A key without a sample has a voice too: a function can make the sound
    auto* found = l.sampled && l.keys[side] ? &entry(l, side, key, velocity) : nullptr; if (!found || found->zone[side] < 0) { s.zone = &nothing; s.own = l.natural ? &gate : &l.envelope; return s; }
    auto& k = *found;
    auto& z = zones[size_t(k.zone[side])]; atAlt = atAlt != z.startsAtAlt; bool ahead = l.playback == Playback::Normal || l.playback == Playback::Noise, alt = atAlt && z.alt != z.start && ahead;
    s.zone = &z; auto& r = s.range; r.data = z.data; r.size = z.size; r.mode = l.playback; r.start = atAlt ? z.alt : z.start; r.end = z.end; r.loop = z.loop;
    if (l.playback == Playback::Reverse) { r.loop = r.start; r.start = z.end; } else if (l.playback == Playback::BothWays) r.loop = r.start;
    else if (l.playback == Playback::Normal && z.backward) { r.mode = Playback::Reverse; r.loop = r.start; r.start = z.end; r.end = z.looped ? z.loop : r.loop; }
    else if (l.playback == Playback::Normal && z.bothWays) r.mode = Playback::BothWays;
    s.tuning = k.tuning; s.volume = 100 * k.volume + (alt && l.natural ? z.altVolume : ahead ? z.volume : 0); // backward, the K2000 leaves the volume of the sample out
    // Backward, the K2000 cannot follow the envelope of the sample either: the sound is there while the key is down
    if (!l.natural) s.own = &l.envelope; else if (!ahead) s.own = &gate; else { s.natural = &(alt ? z.altEnvelope : z.envelope); s.rings = z.rings; }
    return s;
}
// The new sample goes on in its loop, or at its end if it plays backward, also if its header has no loop. The volume in the header
// counts only for the sample at the start of the note. The envelope, the playback mode and the pan stay
bool Patch::follow(const Layer& l, Start& s, double key, int velocity) const {
    if (!l.sampled || !l.keys[s.side]) return false;
    auto& k = entry(l, s.side, key, velocity); auto* z = k.zone[s.side] < 0 ? &nothing : &zones[size_t(k.zone[s.side])]; if (z == s.zone) return false;
    s.zone = z; s.tuning = k.tuning; s.volume = 100 * k.volume; auto& r = s.range; if (r.mode == Playback::Noise) return true;
    r.data = z->data; r.size = z->size; r.loop = z->back; r.end = z->end; r.start = r.mode == Playback::Reverse ? r.end : r.loop; return true;
}
int centsOf(const Layer& l, const Start& s, double key, int velocity) {
    int cents = 6000 + int(std::floor((l.keymapKeyTrack + l.keyTrack) * (key - 60) + 1e-6)) + byVelocity(l.keymapVelTrack, velocity) + byVelocity(l.velTrack, velocity) + 100 * (l.transpose + l.coarse) + l.fine + s.tuning;
    return cents + centsOfHz(l.fineHz, cents - 6000) - s.zone->maxPitch;
}
double unitsOf(const Layer::Page& p, const Start& s, double key, int velocity) { return p.adjust + std::trunc(p.velocity * (velocity - 127) / 127) + p.key * (key - 60) + s.volume; }
double valueOf(const Layer::Page& p, double key, int velocity) {
    // The key tracking begins at a key: above it, or from it to the key that is as far on the other side of C4
    double keys = key - 60; if (p.startsAtKey) { if (p.keyStart >= 0) keys = std::max(key - p.keyStart, 0.); else if (double from = 120 + p.keyStart; from > 60) keys = std::min(keys, from - 60); else if (from < 60) keys = std::max(keys, from - 60); }
    double v = p.adjust + p.key * keys + (p.both ? p.velocity * (2. * velocity / 127 - 1) : p.falls ? p.velocity * (velocity / 127. - 1) : p.velocity * velocity / 127);
    return v + centsOfHz(p.hz, v);
}
double sourceAtStart(const Layer& l, const SourceValues& channel, int source, int key, int velocity) {
    double v = velocity / 127.;
    switch (source) {
        case src::KeyNum: return key / 128.;
        case src::BiKeyNum: return (key - 60) / 128.;
        case src::AttVel: return v;
        case src::InvAttVel: return 1 - v;
        case src::BiAttVel: return 2 * v - 1;
        case src::VTrig1: case src::VTrig2: { int i = source - src::VTrig1; return (velocity >> 4 >= l.trigLevel[i]) != l.trigReverse[i]; }
        case src::NoteState: case src::KeyState: case src::AttackState: return 1;
        default: return channel[size_t(source)];
    }
}
}
