// What is open: one program, setup, keymap or sample with all that it uses. The one that plays (root) and the one that the
// window shows (focus) can be different, so a keymap can be edited while its program plays. Nothing goes to the library
// before save(). No call here is for the audio thread.
#pragma once
#include <mutex>
#include <set>
#include "library.h"

namespace kv::library {
struct Snapshot { int root = 0; std::vector<int> path; Objects objects; // path: from the root to the focus
    int focus() const { return path.empty() ? root : path.back(); }
    ObjectPtr at(int hash) const { auto i = objects.find(hash); return i == objects.end() ? nullptr : i->second; } };
class Session {
public:
    explicit Session(Library& l) : library_(l) {}
    /** called after each change; sound: what plays is different */
    std::function<void(bool sound)> changed;

    void open(const Ref&);
    /** as from a project of a DAW. ref can be empty or gone */
    void open(Objects, int root, const Ref& ref, bool modified);
    /** a new object, not in the library yet */
    void create(int type, const std::string& bank);
    void close();
    bool isOpen() const { return get()->root != 0; }

    std::shared_ptr<const Snapshot> get() const { std::lock_guard<std::mutex> l(lock_); return compare_ && saved_ ? saved_ : now_; }
    ObjectPtr root() const { auto s = get(); return s->at(s->root); }
    ObjectPtr focus() const { auto s = get(); return s->at(s->focus()); }
    Ref ref() const { std::lock_guard<std::mutex> l(lock_); return ref_; }
    /** shows an object that the open one uses. false: it is built in, or not there */
    bool enter(int hash);
    void back();

    /** changes with the same key within a second are one step of undo; an empty key is always its own step */
    void edit(const ObjectPtr&, const std::string& label, const std::string& key = "");
    bool canUndo() const { return !undo_.empty() && !compare_; } bool canRedo() const { return !redo_.empty() && !compare_; }
    std::string undoLabel() const { return undo_.empty() ? "" : undo_.back().label; } std::string redoLabel() const { return redo_.empty() ? "" : redo_.back().label; }
    void undo(); void redo();
    bool modified() const;
    /** shows and plays the sound as it was before the edits */
    void setCompare(bool); bool compare() const { return compare_; }

    /** adds an object of the library with its needs, so that the open one can use it. Returns its number here */
    int bring(const Ref&);
    /** a number that nothing in the bank and nothing that is open has */
    int freeHash(int type) const;
    /** the objects of the same type that the open one can use without a copy */
    std::vector<Entry> choices(int type) const;

    /** writes what changed. Returns other objects of the bank that use something that changed */
    std::vector<std::string> save();
    /** a copy of the open sound in a bank */
    Ref saveAs(const std::string& bank, const std::string& name);

    // ---- layers that are heard, for a program
    void setSolo(int layer) { solo_ = solo_ == layer ? -1 : layer; tell(true); } int solo() const { return solo_; }
    void setMute(int layer) { if (!mute_.erase(layer)) mute_.insert(layer); tell(true); } bool muted(int layer) const { return mute_.count(layer) != 0; }
    /** the entry of a Quick Access bank that plays, 0 to 9 */
    void setEntry(int i) { entry_ = i; tell(true); } int entry() const { return entry_; }
    /** a program or setup of the open bank, or a built-in one from the ROM banks of the library */
    Objects find(int hash) const;
    /** what the engine must play now */
    std::pair<ObjectPtr, Objects> playing() const;

    Library& library() { return library_; }
private:
    struct Step { std::shared_ptr<const Snapshot> state; std::string label, key; int64_t time; };
    void set(Snapshot); void tell(bool sound) { if (changed) changed(sound); }
    Library& library_; mutable std::mutex lock_;
    std::shared_ptr<const Snapshot> now_ = std::make_shared<Snapshot>(), saved_;
    std::vector<Step> undo_, redo_; Ref ref_; std::string bank_; bool compare_ = false, new_ = false; int solo_ = -1, entry_ = 0; std::set<int> mute_;
};
}
