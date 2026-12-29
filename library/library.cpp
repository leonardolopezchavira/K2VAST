#include "library.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include "core/audio_file.h"
#include "core/keymap_edit.h"
#include "core/program.h"
#include "core/setup_edit.h"
#include "core/sysex.h"

namespace kv::library {
namespace {
constexpr int kIndexVersion = 1; // change this when scan() gives another result
const char* const kIndex = ".index", *const kMarks = ".marks", *const kDeleted = "Deleted";

std::string lower(std::string s) { for (char& c : s) c = char(tolower(uint8_t(c))); return s; }
bool isBankFile(const fs::path& p) { auto e = lower(p.extension().u8string()); return e == ".krz" || e == ".k25" || e == ".k26"; }
bool isAudioFile(const fs::path& p) { auto e = lower(p.extension().u8string()); return e == ".wav" || e == ".aif" || e == ".aiff" || e == ".aifc" || e == ".iff"; }
std::string escape(const std::string& s) { std::string o; for (char c : s) { if (c == '\\') o += "\\\\"; else if (c == '\t') o += "\\t"; else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r"; else o += c; } return o; }
std::vector<std::string> parts(const std::string& line) {
    std::vector<std::string> o(1);
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '\t') o.emplace_back();
        else if (line[i] == '\\' && i + 1 < line.size()) { char c = line[++i]; o.back() += c == 't' ? '\t' : c == 'n' ? '\n' : c == 'r' ? '\r' : c; }
        else o.back() += line[i];
    }
    return o;
}
/** a file name without the characters that a system does not accept */
std::string safeName(std::string s) { for (char& c : s) if (strchr("/\\:*?\"<>|", c) || uint8_t(c) < 32) c = '_'; while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back(); while (!s.empty() && (s[0] == '.' || s[0] == ' ')) s.erase(0, 1); return s.empty() ? "Bank" : s; }
int64_t timeOf(const fs::path& p) { std::error_code e; auto t = fs::last_write_time(p, e); return e ? 0 : std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count(); }
uint64_t digest(uint64_t h, const Bytes& b) { for (uint8_t x : b) h = (h ^ x) * 1099511628211ull; return h; }
bool sameObject(const Object& a, const Object& b) {
    if (a.type() != b.type() || a.name != b.name || a.body() != b.body()) return false;
    auto x = dynamic_cast<const Sample*>(&a), y = dynamic_cast<const Sample*>(&b); if (!x || !y) return true;
    for (size_t i = 0; i < x->headers.size(); ++i) { auto &p = x->headers[i].sound, &q = y->headers[i].sound; if (!p || !q || p.size != q.size || memcmp(p.data(), q.data(), p.size)) return bool(p) == bool(q) && !p; }
    return true;
}
}

Bytes readFileBytes(const fs::path& p, uint64_t from, uint64_t size) {
    std::ifstream f(p, std::ios::binary); if (!f) throw Error("K2VAST cannot read " + p.filename().u8string() + ".");
    f.seekg(0, std::ios::end); auto end = uint64_t(f.tellg()); if (from > end) from = end;
    Bytes b(size_t(std::min(size, end - from))); f.seekg(std::streamoff(from)); f.read(reinterpret_cast<char*>(b.data()), std::streamsize(b.size()));
    if (uint64_t(f.gcount()) != b.size()) throw Error("K2VAST cannot read " + p.filename().u8string() + ".");
    return b;
}
void writeFileBytes(const fs::path& p, const Bytes& b) {
    fs::path t = p; t += ".new";
    { std::ofstream f(t, std::ios::binary); f.write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size())); f.close(); if (!f) { std::error_code e; fs::remove(t, e); throw Error("K2VAST cannot write " + p.filename().u8string() + ". Is the disk full?"); } }
    std::error_code e; fs::rename(t, p, e); if (e) { std::error_code e2; fs::remove(t, e2); throw Error("K2VAST cannot write " + p.filename().u8string() + ": " + e.message()); }
}
std::string Bank::name() const { auto p = fs::u8path(path); return p.stem().u8string(); }

// ---------------------------------------------------------------- reading
std::vector<Entry> scan(const Objects& all, int32_t soundStart, uint64_t size) {
    std::vector<Entry> out;
    struct Sum { std::set<int> samples; bool missing = false, optional = false, other = false; };
    std::map<int, Sum> known;
    std::function<const Sum&(int)> sum = [&](int h) -> const Sum& {
        auto i = known.find(h); if (i != known.end()) return i->second;
        Sum s; auto o = all.find(h);
        if (o == all.end()) { int id = hashID(h); if (hashType(h) == Effect_) { if (prog::romEffectName(h & 255).empty()) (id >= 600 ? s.optional : s.missing) = true; } else { s.missing = id >= 200 && id < 600; s.optional = id >= 600; } }
        else {
            known[h] = s; // a loop cannot happen in a correct file, but it must not stop the program
            if (auto p = as<Program>(o->second)) s.other = p->mode() > 2;
            if (o->second->type() == SetupK25_) s.other = true;
            if (auto x = as<Sample>(o->second)) { s.samples.insert(h); for (auto& e : x->headers) if (e.needsLoad() && int64_t(soundStart) + (int64_t(e.end) + 1) * 2 > int64_t(size)) s.missing = true; }
            std::vector<int> d; if (auto p = as<Program>(o->second); p && prog::whyNotEditable(*p).empty()) for (int l = 0; l < p->layers(); ++l) {
                    if (!prog::usesKeymap(prog::get(*p, l, prog::algorithmField()))) continue;
                    if (int k = prog::get(*p, l, prog::field("keymap", "keymap"))) d.push_back(makeHash(k, Keymap_));
                    if (prog::get(*p, l, prog::field("keymap", "stereo"))) if (int k = prog::get(*p, l, prog::field("keymap", "keymap2"))) d.push_back(makeHash(k, Keymap_));
                } else d = o->second->dependants();
            for (int x : d) { const Sum t = sum(x); s.samples.insert(t.samples.begin(), t.samples.end()); s.missing |= t.missing; s.optional |= t.optional; s.other |= t.other; }
        }
        return known[h] = s;
    };
    std::map<int, int> none;
    for (auto& [h, o] : all) {
        int t = hashType(h); if (t != Program_ && t != Keymap_ && t != Sample_ && t != Setup_ && t != SetupK25_ && t != Effect_ && t != QABank_) continue;
        const Sum s = sum(h); Entry e; e.hash = h; e.name = o->name; e.description = o->description();
        for (int x : s.samples) e.sampleBytes += as<Sample>(all.at(x))->ramSize();
        e.need = s.other ? Need::Other : s.missing ? Need::Incomplete : s.optional ? Need::OptionalRom : s.samples.empty() ? Need::BuiltIn : Need::Samples;
        // the same for programs that are different only in the numbers of their own keymaps and effect
        uint64_t k = 14695981039346656037ull;
        if (auto p = as<Program>(o); p && p->problem.empty()) for (auto x : p->segments) { if (x.tag == 64) for (size_t at : { 7u, 11u }) if ((x.data[at] << 8 | x.data[at + 1]) >= 200) x.data[at] = x.data[at + 1] = 0; if (x.tag == 15) x.data[1] = 0; k = digest(digest(k, Bytes{ uint8_t(x.tag) }), x.data); }
        else k = digest(k, o->body());
        e.key = digest(k, Bytes(e.name.begin(), e.name.end())) ^ uint64_t(e.sampleBytes); out.push_back(std::move(e));
    }
    return out;
}
Bank Library::read(const std::string& path) const {
    Bank b; b.path = path; auto p = file(path); std::error_code e; b.size = fs::file_size(p, e); b.time = timeOf(p);
    try {
        Bytes head = readFileBytes(p, 0, 8); if (head.size() < 8 || memcmp(head.data(), "PRAM", 4)) throw Error("This is not a Kurzweil file.");
        uint32_t n = uint32_t(head[4]) << 24 | uint32_t(head[5]) << 16 | uint32_t(head[6]) << 8 | head[7];
        auto f = readFile(readFileBytes(p, 0, n >= 36 && n <= b.size ? n : b.size), true); b.entries = scan(f.objects, f.soundStart, b.size);
    } catch (const std::exception& x) { b.error = std::string(x.what()) == "Unexpected end of file" ? "The file is damaged or not complete." : x.what(); }
    return b;
}
void Library::open(const fs::path& folder, const std::function<void(int, int)>& progress) {
    std::lock_guard<std::recursive_mutex> l(lock_);
    fs::create_directories(folder); folder_ = folder; banks_.clear(); loaded_.clear(); recent_.clear();
    std::map<std::string, Bank> old;
    if (std::ifstream f(folder_ / kIndex); f) {
        std::string line; std::getline(f, line); Bank* b = nullptr;
        if (line == "K2VAST index " + std::to_string(kIndexVersion)) while (std::getline(f, line)) try {
            auto p = parts(line);
            if (p[0] == "B" && p.size() == 5) { b = &old[p[1]]; b->path = p[1]; b->size = std::stoull(p[2]); b->time = std::stoll(p[3]); b->error = p[4]; }
            else if (p[0] == "O" && p.size() == 7 && b) b->entries.push_back({ std::stoi(p[1]), p[5], p[6], std::stoull(p[2]), std::stoll(p[3]), Need(std::stoi(p[4])) });
        } catch (const std::exception&) { old.clear(); break; }
    }
    std::vector<std::string> files; std::error_code e;
    for (auto i = fs::recursive_directory_iterator(folder_, fs::directory_options::skip_permission_denied, e); !e && i != fs::recursive_directory_iterator(); i.increment(e)) {
        auto n = i->path().filename().u8string(); if (n[0] == '.' || (i.depth() == 0 && n == kDeleted)) { if (i->is_directory()) i.disable_recursion_pending(); continue; }
        if (i->is_regular_file() && isBankFile(i->path())) files.push_back(i->path().lexically_relative(folder_).generic_u8string());
    }
    int done = 0; bool changed = files.size() != old.size();
    for (auto& f : files) {
        auto o = old.find(f); std::error_code x; if (o != old.end() && o->second.size == fs::file_size(file(f), x) && o->second.time == timeOf(file(f))) banks_[f] = std::move(o->second); else { banks_[f] = read(f); changed = true; }
        if (progress) progress(++done, int(files.size()));
    }
    loadMarks(); if (changed) saveIndex(); ++version_;
}
void Library::saveIndex() const {
    std::ostringstream o; o << "K2VAST index " << kIndexVersion << "\n";
    for (auto& [p, b] : banks_) { o << "B\t" << escape(p) << '\t' << b.size << '\t' << b.time << '\t' << escape(b.error) << '\n'; for (auto& e : b.entries) o << "O\t" << e.hash << '\t' << e.key << '\t' << e.sampleBytes << '\t' << int(e.need) << '\t' << escape(e.name) << '\t' << escape(e.description) << '\n'; }
    auto s = o.str(); try { writeFileBytes(folder_ / kIndex, Bytes(s.begin(), s.end())); } catch (const Error&) {} // it is only a copy of what is in the files
}
void Library::loadMarks() {
    marks_.clear(); std::ifstream f(folder_ / kMarks); std::string line;
    while (std::getline(f, line)) { auto p = parts(line); if (p.size() < 4) continue; Mark m; m.favorite = p[2] == "1"; m.note = p[3]; m.tags.assign(p.begin() + 4, p.end()); if (int h = std::atoi(p[1].c_str())) marks_[{ p[0], h }] = m; }
}
void Library::saveMarks() const {
    std::ostringstream o; for (auto& [r, m] : marks_) { o << escape(r.bank) << '\t' << r.hash << '\t' << m.favorite << '\t' << escape(m.note); for (auto& t : m.tags) o << '\t' << escape(t); o << '\n'; }
    auto s = o.str(); writeFileBytes(folder_ / kMarks, Bytes(s.begin(), s.end()));
}

// ---------------------------------------------------------------- finding
std::vector<Bank> Library::banks() const { std::lock_guard<std::recursive_mutex> l(lock_); std::vector<Bank> o; for (auto& b : banks_) o.push_back(b.second); return o; }
std::optional<Bank> Library::bank(const std::string& p) const { std::lock_guard<std::recursive_mutex> l(lock_); auto i = banks_.find(p); return i == banks_.end() ? std::nullopt : std::optional(i->second); }
size_t Library::count() const { std::lock_guard<std::recursive_mutex> l(lock_); size_t n = 0; for (auto& b : banks_) n += b.second.entries.size(); return n; }
std::optional<Entry> Library::entry(const Ref& r) const { std::lock_guard<std::recursive_mutex> l(lock_); auto i = banks_.find(r.bank); if (i != banks_.end()) for (auto& e : i->second.entries) if (e.hash == r.hash) return e; return {}; }
std::vector<Found> Library::find(const Query& q) const {
    std::lock_guard<std::recursive_mutex> l(lock_); std::vector<Found> out; std::map<std::pair<int, uint64_t>, size_t> seen;
    std::vector<std::string> words; { std::istringstream s(lower(q.text)); std::string w; while (s >> w) words.push_back(w); }
    for (auto& [path, b] : banks_) {
        if (!q.bank.empty() && path != q.bank) continue;
        std::string bankName = lower(path);
        for (auto& e : b.entries) {
            int t = e.type() == SetupK25_ ? int(Setup_) : e.type(); if (std::find(q.types.begin(), q.types.end(), t) == q.types.end()) continue;
            auto m = marks_.empty() ? marks_.end() : marks_.find({ path, e.hash });
            if (q.favorites && (m == marks_.end() || !m->second.favorite)) continue;
            if (!q.tag.empty() && (m == marks_.end() || std::find(m->second.tags.begin(), m->second.tags.end(), q.tag) == m->second.tags.end())) continue;
            if (!words.empty()) {
                std::string text = lower(e.name) + "\n" + bankName + "\n" + std::to_string(e.id()); if (m != marks_.end()) { text += "\n" + lower(m->second.note); for (auto& x : m->second.tags) text += "\n" + lower(x); }
                if (!std::all_of(words.begin(), words.end(), [&](auto& w) { return text.find(w) != std::string::npos; })) continue;
            }
            if (!q.repeats) { auto [i, fresh] = seen.insert({ { t, e.key }, out.size() }); if (!fresh) { auto& f = out[i->second]; ++f.copies; if (e.need < f.entry.need) { f.ref = { path, e.hash }; f.entry = e; } continue; } }
            out.push_back({ { path, e.hash }, e, 1 });
        }
    }
    auto plain = [](const std::string& s) { size_t i = 0; while (i < s.size() && !isalnum(uint8_t(s[i]))) ++i; return lower(s.substr(i)); };
    if (q.sort == Query::Name) { std::vector<std::pair<std::string, Found>> k; for (auto& f : out) k.push_back({ plain(f.entry.name), f }); std::stable_sort(k.begin(), k.end(), [](auto& a, auto& b) { return a.first.empty() != b.first.empty() ? b.first.empty() : a.first < b.first; }); for (size_t i = 0; i < out.size(); ++i) out[i] = std::move(k[i].second); }
    if (q.sort == Query::Size) std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.entry.sampleBytes < b.entry.sampleBytes; });
    if (q.descending) std::reverse(out.begin(), out.end());
    return out;
}

// ---------------------------------------------------------------- objects
Library::Loaded& Library::load(const std::string& bank) {
    auto i = loaded_.find(bank); recent_.erase(std::remove(recent_.begin(), recent_.end(), bank), recent_.end()); recent_.push_back(bank); if (i != loaded_.end()) return i->second;
    if (recent_.size() > 12) { loaded_.erase(recent_.front()); recent_.erase(recent_.begin()); }
    auto p = file(bank); uint64_t size = fs::file_size(p); Bytes head = readFileBytes(p, 0, 8);
    if (head.size() < 8) throw Error("The file of this bank is damaged.");
    uint32_t n = uint32_t(head[4]) << 24 | uint32_t(head[5]) << 16 | uint32_t(head[6]) << 8 | head[7];
    auto f = readFile(readFileBytes(p, 0, n >= 36 && n <= size ? n : size), true); return loaded_[bank] = { std::move(f.objects), f.soundStart, size };
}
ObjectPtr Library::withSound(const std::string& bank, const ObjectPtr& o) {
    auto s = as<Sample>(o); if (!s || std::none_of(s->headers.begin(), s->headers.end(), [](auto& h) { return h.needsLoad() && !h.sound; })) return o;
    auto& l = load(bank); auto c = std::make_shared<Sample>(*s);
    for (auto& h : c->headers) { // as readFile() does it
        if (!h.needsLoad()) continue;
        int64_t from = l.soundStart + int64_t(h.start) * 2, size = h.frames() * 2; Bytes b;
        if (from >= 0 && from < int64_t(l.size)) b = readFileBytes(file(bank), uint64_t(from), uint64_t(size));
        if (int64_t(b.size()) != size) { b.resize(std::max<size_t>(2, b.size() & ~size_t(1))); h.end = int32_t(h.start + int64_t(b.size() / 2) - 1); if (h.loop > h.end) h.loop = h.end; }
        h.sound = Sound::of(std::move(b)); int32_t st = h.start; h.end -= st; h.loop -= st; h.alt -= st; h.start = 0; if (h.alt > h.end) h.alt = 0;
    }
    // it stays in memory with the bank, but not if it is large
    if (c->ramSize() < 4 << 20) l.objects[o->hash] = c;
    return c;
}
Objects Library::objects(const std::string& b) { std::lock_guard<std::recursive_mutex> l(lock_); return load(b).objects; }
Objects Library::withNeeds(const Ref& r) {
    std::lock_guard<std::recursive_mutex> l(lock_); const Objects all = load(r.bank).objects; Objects o; auto i = all.find(r.hash); if (i == all.end()) throw Error("This object is not in the library any more.");
    o[r.hash] = withSound(r.bank, i->second); std::vector<int> d = dependantsRecursive(all, r.hash); std::set<int> also;
    // the effects too, which are not links in a file
    d.push_back(r.hash); for (int h : d) { auto& x = all.at(h); if (auto p = as<Program>(x)) { if (p->problem.empty()) also.insert(prog::effectHash(prog::segData(*p, prog::Global, prog::FX)[1])); } if (auto u = as<Setup>(x)) if (u->problem().empty()) also.insert(prog::effectHash(u->data[2])); }
    d.insert(d.end(), also.begin(), also.end()); for (int h : d) if (auto x = all.find(h); x != all.end() && !o.count(h)) o[h] = withSound(r.bank, x->second);
    return o;
}
Objects Library::everything(const std::string& b) { std::lock_guard<std::recursive_mutex> l(lock_); Objects o = load(b).objects; for (auto& x : o) x.second = withSound(b, x.second); return o; }

// ---------------------------------------------------------------- changing
void Library::refresh(const std::string& b) { loaded_.erase(b); banks_[b] = read(b); ++version_; saveIndex(); }
void Library::write(const std::string& b, const Objects& o) { writeFileBytes(file(b), writeFile(o, false)); refresh(b); }
std::string Library::freePath(const std::string& wanted) const {
    auto p = fs::u8path(wanted); std::string stem = (p.parent_path() / p.stem()).generic_u8string(), ext = p.extension().u8string(), r = wanted;
    for (int i = 2; fs::exists(file(r)); ++i) r = stem + " " + std::to_string(i) + ext;
    return r;
}
std::string Library::importFile(const fs::path& from, const std::string& into) {
    std::lock_guard<std::recursive_mutex> l(lock_); Bytes b = readFileBytes(from); std::string stem = safeName(from.stem().u8string()), folder = into.empty() ? "" : into + "/";
    if (audio::isAudio(b)) { auto s = audio::read(b, from.stem().u8string()); b = writeFile({ { s->hash, s } }, false); }
    else readFile(b, true); // it must be a file that K2VAST can read
    // the same file again is not a second bank
    for (auto& [p, x] : banks_) if (x.size == b.size() && fs::u8path(p).stem().u8string() == stem) if (readFileBytes(file(p)) == b) return p;
    auto e = isBankFile(from) ? lower(from.extension().u8string()) : std::string(".krz"); auto p = freePath(folder + stem + e);
    fs::create_directories(file(p).parent_path()); writeFileBytes(file(p), b); refresh(p); return p;
}
std::vector<std::string> Library::importFolder(const fs::path& folder, int& files, const std::function<bool(int, int)>& go) {
    std::vector<fs::path> l; std::vector<std::string> bad; std::error_code e; files = 0; int done = 0; std::string top = safeName(folder.filename().u8string());
    for (auto i = fs::recursive_directory_iterator(folder, fs::directory_options::skip_permission_denied, e); !e && i != fs::recursive_directory_iterator(); i.increment(e))
        if (i->path().filename().u8string()[0] != '.' && i->is_regular_file() && (isBankFile(i->path()) || isAudioFile(i->path()))) l.push_back(i->path());
    std::sort(l.begin(), l.end());
    for (auto& p : l) {
        if (go && !go(done++, int(l.size()))) break;
        auto sub = p.parent_path().lexically_relative(folder).generic_u8string(); try { importFile(p, sub == "." || sub.empty() ? top : top + "/" + sub); ++files; } catch (const std::exception& x) { bad.push_back(p.filename().u8string() + ": " + x.what()); }
    }
    return bad;
}
std::string Library::createBank(const std::string& name) { std::lock_guard<std::recursive_mutex> l(lock_); auto p = freePath(safeName(name) + ".krz"); write(p, {}); return p; }
void Library::renameBank(const std::string& path, const std::string& name) {
    std::lock_guard<std::recursive_mutex> l(lock_); auto p = fs::u8path(path); auto to = (p.parent_path() / fs::u8path(safeName(name) + p.extension().u8string())).generic_u8string(); if (to == path) return;
    if (fs::exists(file(to)) && lower(to) != lower(path)) throw Error("There is already a bank with this name.");
    fs::rename(file(path), file(to)); loaded_.erase(path); auto b = banks_[path]; banks_.erase(path); b.path = to; b.time = timeOf(file(to)); banks_[to] = b;
    std::map<Ref, Mark> m; for (auto& [r, x] : marks_) m[{ r.bank == path ? to : r.bank, r.hash }] = x; marks_ = std::move(m); saveMarks(); saveIndex(); ++version_;
}
void Library::removeBank(const std::string& path) {
    std::lock_guard<std::recursive_mutex> l(lock_); fs::create_directories(folder_ / kDeleted); auto to = freePath(std::string(kDeleted) + "/" + fs::u8path(path).filename().u8string());
    fs::rename(file(path), file(to)); loaded_.erase(path); banks_.erase(path); for (auto i = marks_.begin(); i != marks_.end();) i = i->first.bank == path ? marks_.erase(i) : std::next(i);
    saveMarks(); saveIndex(); ++version_;
}
void Library::put(const std::string& bank, const Objects& o) { std::lock_guard<std::recursive_mutex> l(lock_); Objects all = everything(bank); for (auto& [h, x] : o) all[h] = x; write(bank, all); }
Ref Library::add(const std::string& bank, const ObjectPtr& root, const Objects& from) {
    std::lock_guard<std::recursive_mutex> l(lock_); Objects all = everything(bank), pool = from; pool[root->hash] = root; Links links; std::map<int, int> effects;
    std::vector<int> need = dependantsRecursive(pool, root->hash); need.push_back(root->hash);
    std::set<int> fx; for (int h : need) { if (auto p = as<Program>(pool.at(h)); p && p->problem.empty()) fx.insert(prog::effectHash(prog::segData(*p, prog::Global, prog::FX)[1])); if (auto u = as<Setup>(pool.at(h)); u && u->problem().empty()) fx.insert(prog::effectHash(u->data[2])); }
    std::vector<int> order; for (int t : { int(Sample_), int(Keymap_), int(Effect_), int(Program_), int(Setup_), int(QABank_) }) { if (t == Effect_) { for (int h : fx) if (pool.count(h)) order.push_back(h); } else for (int h : need) if (hashType(h) == t && h != root->hash) order.push_back(h); }
    if (std::find(order.begin(), order.end(), root->hash) == order.end()) order.push_back(root->hash);
    int result = 0;
    for (int h : order) {
        ObjectPtr o = pool.at(h); if (auto n = o->withLinks(links)) o = n;
        if (auto p = as<Program>(o); p && p->problem.empty()) { auto s = p->segments; for (auto& x : s) if (x.tag == prog::FX) if (auto i = effects.find(prog::effectHash(x.data[1])); i != effects.end()) x.data[1] = uint8_t(i->second); if (!(s == p->segments)) o = p->withSegments(s); }
        if (auto u = as<Setup>(o); u && u->problem().empty()) if (auto i = effects.find(prog::effectHash(u->data[2])); i != effects.end()) { Bytes d = u->data; d[2] = uint8_t(i->second); o = u->withData(d); }
        int at = 0; if (h != root->hash) for (auto& [k, x] : all) if (hashType(k) == hashType(h) && sameObject(*x, *o)) { at = k; break; }
        if (!at) {
            int t = hashType(h); at = h;
            if (all.count(at) || (t < 64 && hashID(at) < 200)) { at = 0; if (t == Effect_) { for (int b = 48; b < 118 && !at; ++b) if (!all.count(prog::effectHash(b))) at = prog::effectHash(b); } else for (int id = 200; id < 1000 && !at; ++id) if (!all.count(makeHash(id, t))) at = makeHash(id, t); }
            if (!at) throw Error("This bank has no free number for another " + lower(typeName(h)) + ". Use a new bank.");
            all[at] = o->withHash(at);
        }
        if (at != h) { if (hashType(h) == Effect_) effects[h] = at & 255; else links[h] = at; }
        if (h == root->hash) result = at;
    }
    write(bank, all); return { bank, result };
}
void Library::remove(const std::string& bank, const std::vector<int>& hashes) {
    std::lock_guard<std::recursive_mutex> l(lock_); Objects all = everything(bank); for (int h : hashes) { all.erase(h); marks_.erase({ bank, h }); } write(bank, all); saveMarks();
}
Bytes Library::exportFile(const std::vector<Ref>& refs) {
    std::lock_guard<std::recursive_mutex> l(lock_); std::map<std::string, Objects> by; for (auto& r : refs) for (auto& [h, o] : withNeeds(r)) by[r.bank][h] = o;
    Objects out; for (auto& [b, o] : by) { if (out.empty()) out = o; else importObjects(out, o, Fill::Append); }
    return writeFile(out, true);
}

// ---------------------------------------------------------------- marks
Mark Library::mark(const Ref& r) const { std::lock_guard<std::recursive_mutex> l(lock_); auto i = marks_.find(r); return i == marks_.end() ? Mark{} : i->second; }
void Library::setMark(const Ref& r, const Mark& m) { std::lock_guard<std::recursive_mutex> l(lock_); if (m.empty()) marks_.erase(r); else marks_[r] = m; saveMarks(); ++version_; }
std::vector<std::string> Library::tags() const { std::lock_guard<std::recursive_mutex> l(lock_); std::set<std::string> s; for (auto& m : marks_) s.insert(m.second.tags.begin(), m.second.tags.end()); return { s.begin(), s.end() }; }
}
