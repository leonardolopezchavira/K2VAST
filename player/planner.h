// Finds what a program, setup, keymap or sample needs, and decides what to send to an engine that already has other objects.
// The same object is never sent twice, also when it comes from another file. Objects get free numbers in the engine, so
// objects of different files never collide.
#pragma once
#include <unordered_map>
#include "core/krz.h"

namespace kv::player {
constexpr int Slot = 599;                      // the program or setup that plays. No setup ROM has this number.
constexpr int64_t SampleRam = 0x2000000;       // the first word of the sample memory, and also its size in words (64 MB)

struct Piece { int64_t at; Sound sound; };     // sound for the sample memory
struct Item { int hash; std::string name; Bytes data; };
struct Plan {
    bool reset = false;
    std::vector<Piece> sounds;
    std::vector<Item> items;                   // in this order; the last one is the program or setup that plays
    std::vector<std::pair<int, std::string>> check; // objects that must be built in: { hash, text for the user if not }
    std::vector<std::string> problems;
    int64_t bytes() const { int64_t n = 0; for (auto& s : sounds) n += int64_t(s.sound.size); return n; }
    bool isSetup() const { return !items.empty() && hashType(items.back().hash) == Setup_; }
};

/** what an object uses: only what it plays, not each number in it */
std::vector<int> uses(const Object&);
/** a program that plays a keymap, sample or effect by itself, so that the user can hear it. Programs and setups come back unchanged. */
ObjectPtr audition(const ObjectPtr&, Objects& bank);

class Planner {
public:
    /** what to send so that the engine plays root. bank: the objects that it uses. fresh: start with an empty engine */
    Plan plan(const ObjectPtr& root, const Objects& bank, bool fresh = false);
    /** the engine is empty again */
    void clear() { slots_.clear(); taken_.clear(); next_ = 0; }
    size_t size() const { return slots_.size(); }
private:
    using Key = uint64_t;
    Key key(const ObjectPtr&, const Objects& bank);
    std::map<std::pair<int, Key>, int> slots_;    // { type, content } -> hash in the engine
    std::map<int, bool> taken_;                   // hashes in the engine
    int64_t next_ = 0;                            // the first free word of the sample memory
    struct Seen { std::weak_ptr<const Object> object; Key own; };
    std::unordered_map<const Object*, Seen> seen_; // the content of objects that do not change
};
}
