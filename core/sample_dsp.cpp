#include "sample_dsp.h"
#include <algorithm>
#include <cmath>

namespace kv::sample {
namespace {
using Wave = std::vector<float>; using Waves = std::vector<Wave>;
constexpr double Pi = 3.14159265358979323846;
enum { LIN, EXP, COS, EQL, MIX };
double gain(double db) { return db <= -96 ? 0 : std::pow(10., db / 20); }
/** 0 to 1 while t goes from 0 to 1 */
double rise(int curve, double t) {
    t = std::clamp(t, 0., 1.);
    switch (curve) { case EXP: return (std::exp(4 * t) - 1) / (std::exp(4.) - 1); case COS: return .5 - .5 * std::cos(Pi * t); case EQL: return std::sin(Pi / 2 * t); case MIX: return t * t; default: return t; }
}
double fadeIn(int curve, int i, int n) { return n <= 0 ? 1 : rise(curve, (i + .5) / n); }
double fadeOut(int curve, int i, int n) { return n <= 0 ? 0 : rise(curve, 1 - (i + .5) / n); }
float at(const Wave& w, int i) { return i < 0 || i >= int(w.size()) ? 0.f : w[size_t(i)]; }

/** a windowed sinc. The result has n frames, and frame i is the input at start + i * step */
Wave interpolate(const Wave& in, double start, double step, int n) {
    double cut = step > 1 ? 1 / step : 1; int half = int(std::ceil(24 / cut)); Wave out(static_cast<size_t>(n));
    constexpr int Fine = 512; static const std::vector<double> kernel = [] { std::vector<double> k(24 * Fine + 2); for (size_t i = 0; i < k.size(); ++i) { double x = double(i) / Fine, w = x >= 24 ? 0 : .42 + .5 * std::cos(Pi * x / 24) + .08 * std::cos(2 * Pi * x / 24); k[i] = i ? std::sin(Pi * x) / (Pi * x) * w : 1; } return k; }();
    for (int i = 0; i < n; ++i) {
        double x = start + i * step, sum = 0; int c = int(std::floor(x));
        for (int j = std::max(0, c - half + 1); j <= std::min(int(in.size()) - 1, c + half); ++j) { double d = std::abs(j - x) * cut * Fine; size_t k = size_t(d); if (k + 1 < kernel.size()) sum += double(in[size_t(j)]) * (kernel[k] + (kernel[k + 1] - kernel[k]) * (d - double(k))); }
        out[size_t(i)] = float(sum * cut);
    }
    return out;
}
/** another length with the same pitch: short pieces that overlap, each from the place near its own that fits best to the one before (WSOLA) */
Waves stretch(const Waves& in, int length, double rate) {
    int n = int(in[0].size()); if (length < 1) length = 1; if (length == n || n < 64) { Waves o; for (auto& w : in) o.push_back(interpolate(w, 0, double(n) / length, length)); return length == n ? in : o; }
    int win = std::clamp(int(rate * .04), 32, std::max(32, n / 2)) & ~1, hop = win / 2, search = std::min(int(rate * .012), n / 4), coarse = std::max(1, win / 128); double ratio = double(n) / length;
    Waves out(in.size(), Wave(static_cast<size_t>(length) + size_t(win))); int last = 0;
    auto mono = [&](int i) { float s = 0; for (auto& w : in) s += at(w, i); return s; }; Wave sum(static_cast<size_t>(n)); for (int i = 0; i < n; ++i) sum[size_t(i)] = mono(i);
    for (int pos = 0, k = 0; pos < length; pos += hop, ++k) {
        int most = std::max(0, n - std::min(win, length - pos)), from = std::min(int(std::lround(pos * ratio)), most); // the last pieces must not go past the end
        if (k) {
            int want = last + hop, best = from; double top = -1e30; // what would come next in the original
            auto score = [&](int c, int step) { double xy = 0, yy = 1e-9; for (int i = 0; i < win; i += step) { double y = at(sum, c + i); xy += double(at(sum, want + i)) * y; yy += y * y; } return xy / std::sqrt(yy); };
            for (int c = std::max(0, from - search); c <= std::min(most, from + search); c += coarse) { double s = score(c, coarse); if (s > top) { top = s; best = c; } }
            int mid = best; top = -1e30; for (int c = std::max(0, mid - coarse); c <= std::min(most, mid + coarse); ++c) { double s = score(c, std::max(1, coarse / 2)); if (s > top) { top = s; best = c; } }
            from = best;
        }
        for (size_t w = 0; w < in.size(); ++w) for (int i = 0; i < win && pos + i < int(out[w].size()); ++i) {
            double g = i < hop ? (k ? rise(COS, (i + .5) / hop) : 1) : (pos + hop >= length ? 1 : rise(COS, 1 - (i - hop + .5) / hop)); out[w][size_t(pos + i)] += float(g) * at(in[w], from + i);
        }
        last = from;
    }
    for (auto& w : out) w.resize(size_t(length));
    return out;
}
Wave read(const Sound& s) { Wave w(size_t(s.frames())); for (int i = 0; i < s.frames(); ++i) w[size_t(i)] = float(s.at(i)); return w; }
Sound write(const Wave& w) { Bytes b(w.size() * 2); for (size_t i = 0; i < w.size(); ++i) { int v = std::clamp(int(std::lround(w[i])), -32768, 32767); b[2 * i] = uint8_t(v >> 8); b[2 * i + 1] = uint8_t(v); } return Sound::of(std::move(b)); }
const DspParam Fade{ "xfade", "Crossfade", Unit::Seconds, 0, 20000, 5 }, CurveP{ "curve", "Curve", Unit::Curve, 0, 4, LIN }, Volume{ "volume", "Volume", Unit::Decibel, -96, 96, 0 }, Tempo{ "tempo", "Tempo", Unit::Tempo, 1, 9999, 120 }, Beat{ "beat", "Beat", Unit::Number, -9999, 9999, 1 }, Of{ "of", "Of", Unit::Number, 0, 9999, 1 };
}
const char* curveName(int c) { static const char* n[] = { "LIN", "EXP", "COS", "EQL", "MIX" }; return n[std::clamp(c, 0, 4)]; }
const DspInfo& dspInfo(Dsp f) {
    static const std::vector<DspInfo> all{
        { "Normalize", "Makes the range as loud as possible without clipping.", {} },
        { "Truncate", "Moves the start and the end inward to the first sound that is louder than the threshold.", { { "threshold", "Threshold", Unit::Decibel, -96, 0, -45 } } },
        { "Volume Adjust", "Makes the range louder or softer. Too much clips it.", { Volume } },
        { "Clear", "Makes the range silent. The length stays.", {} },
        { "Delete", "Takes the range out and joins the two ends.", { Fade, CurveP } },
        { "Reverse", "Plays the range backward.", { Fade, CurveP } },
        { "Invert", "Turns the wave of the range over.", {} },
        { "Insert Zero", "Puts silence at the start of the range.", { { "length", "Length", Unit::Seconds, 1, 60000, 500 } }, false },
        { "Mix", "Mixes the second sound in, from the start of the range.", { { "in", "Fade in", Unit::Seconds, 0, 20000, 0 }, { "out", "Fade out", Unit::Seconds, 0, 20000, 0 }, Volume, CurveP }, true },
        { "Insert", "Puts the second sound between, at the start of the range.", { Fade, CurveP, Volume }, true },
        { "Volume Ramp", "Changes the volume from one level to another in the range.", { CurveP, { "startLevel", "Start level", Unit::Decibel, -96, 96, 0 }, { "endLevel", "End level", Unit::Decibel, -96, 96, 0 } } },
        { "Crescendo", "Changes the volume in the range, and what follows keeps the last level. To get louder, the part before gets softer.", { CurveP, { "endLevel", "End level", Unit::Decibel, -96, 96, 12 } } },
        { "Resample", "Another sample rate. For a part of the sample, only its pitch changes.", { { "rate", "New rate", Unit::Hertz, 2000, 96000, 22050 } } },
        { "Time Warp", "Another length with the same pitch.", { { "length", "New length", Unit::Seconds, 1, 120000, 1000 } } },
        { "Pitch Shift", "Another pitch with the same length.", { { "shift", "Shift", Unit::Cents, -4800, 4800, 100 } } },
        { "Mix Beat", "Mixes the second sound in on each beat that you choose.", { Tempo, Beat, Of, Volume }, true },
        { "Replicate", "Replaces the sound on each beat with the second sound.", { Tempo, Beat, Of, Fade }, true },
        { "Mix Echo", "Mixes the second sound in on some beats, one after the other. Volume is the level of the last one.", { Tempo, { "first", "First beat", Unit::Number, 0, 9999, 0 }, { "count", "Repeats", Unit::Number, -999, 999, 4 }, Volume }, true },
        { "Beat Volume", "Makes a part of each beat louder or softer.", { Tempo, Beat, Of, { "length", "Length", Unit::Seconds, 1, 60000, 250 }, Volume } },
        { "Crossfade Loop", "Mixes the sound before the loop into the end of the loop, so that the joint is smooth.", { { "xfade", "Crossfade", Unit::Seconds, 1, 20000, 100 }, { "curve", "Curve", Unit::Curve, 0, 4, EQL } }, false, false } };
    return all[size_t(f)];
}
Second soundOf(const Sample& s, int sound) { auto v = view(s, sound); Second o; for (auto& c : v.channels) o.channels.push_back(read(c)); o.rate = v.rate; o.first = v.start; o.last = v.end; return o; }

Ptr process(const Ptr& s, int sound, Dsp f, int from, int to, const std::map<std::string, int>& values, const Second* two) {
    if (auto why = whyNotEditable(*s, sound); !why.empty()) throw Error(why);
    auto& info = dspInfo(f); auto v = view(*s, sound); Points p = v; double rate = v.rate; bool looped = v.looped; int n = p.frames; double newRate = 0;
    from = std::clamp(from, 0, n - 1); to = std::clamp(to, 0, n - 1); if (from > to) std::swap(from, to); int len = to - from + 1;
    auto val = [&](const char* id) { for (auto& x : info.params) if (std::string(x.id) == id) { auto i = values.find(id); return i == values.end() ? x.start : std::clamp(i->second, x.min, x.max); } return 0; };
    auto frames = [&](const char* id) { return int(std::lround(val(id) * rate / 1000)); }; int curve = val("curve");
    if (f == Dsp::Truncate) {
        double limit = std::max(1., 32768 * std::pow(10., val("threshold") / 20.)); int a = from, b = to; auto loud = [&](int i) { for (auto& c : v.channels) if (std::abs(c.at(i)) >= limit) return true; return false; };
        while (a <= to && !loud(a)) ++a; if (a > to) throw Error("Nothing in this range is louder than the threshold."); while (!loud(b)) --b;
        // the end first, so that the start can go anywhere before it
        auto o = move(move(move(s, sound, Point::Start, 0), sound, Point::End, b), sound, Point::Start, a); if (looped && p.end > b) o = setLooped(o, sound, false); else if (p.loop >= a && p.loop <= b) o = move(o, sound, Point::Loop, p.loop); if (p.alt >= a && p.alt <= b) o = move(o, sound, Point::Alt, p.alt); return o;
    }
    Waves w; for (auto& c : v.channels) w.push_back(read(c));
    Waves in; if (info.second) { // the second sound at the rate and with the channels of this one
        if (!two || two->channels.empty() || two->channels[0].empty()) throw Error("Choose the second sound first.");
        int a = std::clamp(two->first, 0, int(two->channels[0].size()) - 1), b = std::clamp(two->last, a, int(two->channels[0].size()) - 1);
        for (size_t c = 0; c < w.size(); ++c) {
            Wave x; if (w.size() == 1 && two->channels.size() > 1) { x = two->channels[0]; for (size_t i = 0; i < x.size(); ++i) x[i] = (x[i] + at(two->channels[1], int(i))) / 2; } else x = two->channels[std::min(c, two->channels.size() - 1)];
            x.resize(size_t(b) + 1); if (std::abs(two->rate / rate - 1) > .0005) { double st = two->rate / rate; a = int(two->first / st); x = interpolate(x, 0, st, std::max(1, int(std::lround(double(x.size()) / st)))); }
            in.push_back(std::move(x));
        }
        in.push_back({ float(std::clamp(a, 0, int(in[0].size()) - 1)) }); // its first frame
    }
    int first = info.second ? int(in.back()[0]) : 0; if (info.second) in.pop_back(); int m = info.second ? int(in[0].size()) - first : 0;
    auto each = [&](auto fn) { for (auto& c : w) for (int i = from; i <= to; ++i) c[size_t(i)] = float(fn(double(c[size_t(i)]), i - from)); };
    // when the range [a, a + gone) becomes [a, a + now): where the points go
    auto shift = [&](int a, int gone, int now) { bool toEnd = p.end == p.frames - 1; auto go = [&](int x) { return x < a ? x : x >= a + gone ? x + now - gone : gone ? a + int(std::min(double(std::max(0, now - 1)), double(x - a) * now / gone)) : x + now; }; p.start = p.start == a && !gone ? p.start : go(p.start); p.alt = go(p.alt); p.loop = go(p.loop); p.end = go(p.end); p.frames = int(w[0].size()); if (toEnd) p.end = p.frames - 1; };
    /** puts new sound in place of the range */
    auto replace = [&](Waves x) { int now = int(x[0].size()); for (size_t c = 0; c < w.size(); ++c) { w[c].erase(w[c].begin() + from, w[c].begin() + to + 1); w[c].insert(w[c].begin() + from, x[c].begin(), x[c].end()); } shift(from, len, now); };
    auto part = [&] { Waves x; for (auto& c : w) x.emplace_back(c.begin() + from, c.begin() + to + 1); return x; };
    double beat = 60. * rate / std::max(1, val("tempo"));
    /** calls fn(frame of this sound, which one) for each beat that plays */
    auto beats = [&](auto fn) { int of = val("of"), which = std::abs(val("beat")), count = 0; for (int k = 0; k < 1000000; ++k) { int x = from + int(std::lround(k * beat)); if (x > to) break; if (!of || k % of + 1 == std::max(1, which)) fn(x, count++, k); } };
    auto offset = [&](int count, int k) { return first + (val("beat") < 0 ? int(std::lround(k * beat)) : count * (two ? two->step : 0)); };

    switch (f) {
        case Dsp::Normalize: { float top = 0; for (auto& c : w) for (int i = from; i <= to; ++i) top = std::max(top, std::abs(c[size_t(i)])); if (top < 1) throw Error("This range is silent."); each([&](double x, int) { return x * 32767 / double(top); }); break; }
        case Dsp::VolumeAdjust: { double g = gain(val("volume")); each([&](double x, int) { return x * g; }); break; }
        case Dsp::Clear: each([](double, int) { return 0.; }); break;
        case Dsp::Invert: each([](double x, int) { return -x; }); break;
        case Dsp::Reverse: { int x = std::min(frames("xfade"), len / 2); auto o = part(); for (size_t c = 0; c < w.size(); ++c) for (int i = 0; i < len; ++i) { double r = double(o[c][size_t(len - 1 - i)]), k = double(o[c][size_t(i)]); int j = len - 1 - i; if (i < x) r = r * fadeIn(curve, i, x) + k * fadeOut(curve, i, x); else if (j < x) r = r * fadeIn(curve, j, x) + k * fadeOut(curve, j, x); w[c][size_t(from + i)] = float(r); } break; }
        case Dsp::Delete: {
            if (len >= n - 1) throw Error("This would delete the whole sample. Choose a smaller range."); // the end of what is before the range continues into the range while what follows comes in
            int x = std::min({ frames("xfade"), len, from ? 1 << 30 : 0, to + 1 < n ? 1 << 30 : 0 }), half = std::min({ x / 2, from, n - 1 - to }); x = 2 * half;
            for (auto& c : w) { Wave j(static_cast<size_t>(x)); for (int i = 0; i < x; ++i) j[size_t(i)] = float(at(c, from - half + i) * fadeOut(curve, i, x) + at(c, to + 1 - half + i) * fadeIn(curve, i, x)); c.erase(c.begin() + from, c.begin() + to + 1); for (int i = 0; i < x; ++i) c[size_t(from - half + i)] = j[size_t(i)]; }
            shift(from, len, 0); break;
        }
        case Dsp::InsertZero: { int x = std::max(1, frames("length")); for (auto& c : w) c.insert(c.begin() + from, size_t(x), 0.f); shift(from, 0, x); break; }
        case Dsp::Mix: {
            double g = gain(val("volume")); int a = std::min(frames("in"), m), b = std::min(frames("out"), m); if (from + m > n) { for (auto& c : w) c.resize(size_t(from + m)); shift(n, 0, 0); }
            for (size_t c = 0; c < w.size(); ++c) for (int i = 0; i < m; ++i) w[c][size_t(from + i)] += float(double(in[c][size_t(first + i)]) * g * (i < a ? fadeIn(curve, i, a) : 1) * (i >= m - b ? fadeOut(curve, i - (m - b), b) : 1)); break;
        }
        case Dsp::Insert: {
            double g = gain(val("volume")); int x = std::min(frames("xfade"), m / 2);
            for (size_t c = 0; c < w.size(); ++c) { Wave o(static_cast<size_t>(m)); for (int i = 0; i < m; ++i) { double y = double(in[c][size_t(first + i)]) * g; int j = m - 1 - i; if (i < x && from) y = y * fadeIn(curve, i, x) + at(w[c], from + i) * fadeOut(curve, i, x); else if (j < x) y = y * fadeIn(curve, j, x) + at(w[c], from - 1 - j) * fadeOut(curve, j, x); o[size_t(i)] = float(y); } w[c].insert(w[c].begin() + from, o.begin(), o.end()); }
            shift(from, 0, m); break;
        }
        case Dsp::VolumeRamp: { double a = gain(val("startLevel")), b = gain(val("endLevel")); each([&](double x, int i) { double t = len > 1 ? double(i) / (len - 1) : 1; return x * (b >= a ? a + (b - a) * rise(curve, t) : b + (a - b) * rise(curve, 1 - t)); }); break; }
        case Dsp::Crescendo: {
            int db = val("endLevel"); double a = db > 0 ? gain(-db) : 1, b = db > 0 ? 1 : gain(db); // to get louder, what is before gets softer
            for (auto& c : w) for (int i = 0; i < n; ++i) { double t = len > 1 ? double(i - from) / (len - 1) : 1; c[size_t(i)] *= float(i < from ? a : i > to ? b : b >= a ? a + (b - a) * rise(curve, t) : b + (a - b) * rise(curve, 1 - t)); }
            break;
        }
        case Dsp::Resample: {
            double r = val("rate"); int now = std::max(1, int(std::lround(len * r / rate))); bool all = len == n; double step = rate / r;
            if (all && looped && p.end > p.loop) { int loop = p.end - p.loop + 1, whole = std::max(1, int(std::lround(loop * r / rate))); step = double(loop) / whole; r = rate / step; now = std::max(1, int(std::lround(len / step))); } // the loop has a whole number of frames
            Points old = p; Waves x; for (auto& c : part()) x.push_back(interpolate(c, 0, step, now)); replace(std::move(x));
            if (all) { newRate = r; if (looped) { p.end = std::min(p.frames - 1, int(std::lround((old.end + 1) / step)) - 1); p.loop = std::max(0, p.end + 1 - int(std::lround((old.end - old.loop + 1) / step))); } } break;
        }
        case Dsp::TimeWarp: replace(stretch(part(), std::max(1, frames("length")), rate)); break;
        case Dsp::PitchShift: { double r = std::pow(2., val("shift") / 1200.); auto x = stretch(part(), std::max(1, int(std::lround(len * r))), rate); for (auto& c : x) c = interpolate(c, 0, r, len); replace(std::move(x)); break; }
        case Dsp::MixBeat: { double g = gain(val("volume")); beats([&](int x, int count, int k) { int o = offset(count, k); for (size_t c = 0; c < w.size(); ++c) for (int i = 0; i < m && x + i < n; ++i) w[c][size_t(x + i)] += float(g) * at(in[c], o + i); }); break; }
        case Dsp::Replicate: { int x2 = std::min(frames("xfade"), m / 2); beats([&](int x, int count, int k) { int o = offset(count, k); for (size_t c = 0; c < w.size(); ++c) for (int i = 0; i < m && x + i <= to; ++i) { int j = m - 1 - i; double g = i < x2 ? fadeIn(LIN, i, x2) : j < x2 ? fadeIn(LIN, j, x2) : 1; auto& y = w[c][size_t(x + i)]; y = float(double(y) * (1 - g) + double(at(in[c], o + i)) * g); } }); break; }
        case Dsp::MixEcho: {
            int count = val("count"), k = std::abs(count); double db = val("volume"); if (!k) throw Error("Repeats must not be 0.");
            for (int e = 0; e < k; ++e) { int x = from + int(std::lround((val("first") + e) * beat)); if (x >= n) break; double part2 = count < 0 ? double(e + 1) / k : k > 1 ? double(e) / (k - 1) : 0, g = std::pow(10., db * part2 / 20); for (size_t c = 0; c < w.size(); ++c) for (int i = 0; i < m && x + i < n; ++i) w[c][size_t(x + i)] += float(g) * in[c][size_t(first + i)]; }
            break;
        }
        case Dsp::BeatVolume: { double g = gain(val("volume")); int l = std::max(1, frames("length")); beats([&](int x, int, int) { for (auto& c : w) for (int i = x; i < x + l && i <= to; ++i) c[size_t(i)] *= float(g); }); break; }
        case Dsp::CrossfadeLoop: {
            if (!looped) throw Error("This sample has no loop. Turn Loop on first."); int x = std::min({ frames("xfade"), p.loop, p.end - p.loop + 1 }); if (x < 2) throw Error("There is no sound before the loop. Move the start of the loop to the right.");
            for (auto& c : w) { Wave o = c; for (int i = 0; i < x; ++i) c[size_t(p.end - x + 1 + i)] = float(o[size_t(p.end - x + 1 + i)] * fadeOut(curve, i, x) + o[size_t(p.loop - x + i)] * fadeIn(curve, i, x)); }
            break;
        }
        case Dsp::Truncate: break;
    }
    auto o = std::make_shared<Sample>(*s); size_t many = s->stereo() ? 2 : 1, h0 = size_t(sound) * many; p.frames = int(w[0].size()); p.end = std::clamp(p.end, 0, p.frames - 1); p.start = std::clamp(p.start, 0, p.end); p.loop = std::clamp(p.loop, p.start, p.end); p.alt = std::clamp(p.alt, p.start, p.end);
    for (size_t c = 0; c < w.size(); ++c) { auto& h = o->headers[h0 + c]; Sound all = write(w[c]); h.sound = all; h.sound.from = size_t(2 * p.start); h.sound.size = size_t(2 * (p.end - p.start + 1)); h.start = 0; h.alt = p.alt - p.start; h.loop = p.loop - p.start; h.end = p.end - p.start; if (newRate > 0) { h.period = int32_t(std::lround(1e9 / newRate)); h.setRootKey(h.rootKey); } }
    return o;
}
}
