// The library: a folder with banks. Each bank is a normal .krz file, so KurzFiler and a K2000 can read it, and nothing is
// lost if the index is. Only the objects are read at first; the sound of a sample is read when something needs it.
#pragma once
#include <cstdint>
#include <atomic>
#include <filesystem>
#include <functional>
#include <mutex>
#include "core/krz.h"

namespace kv::library {
namespace fs = std::filesystem;
/** the folder of the banks with the sounds of the user's ROMs. They stay as they are: a changed sound is saved in another bank. */
inline const std::string RomFolder = "K2000 ROMs", RomKeymaps = RomFolder + "/K2000 Keymaps.krz", RomEffects = RomFolder + "/K2000 Effects.krz";
inline bool isRomBank(const std::string& path) { return path.rfind(RomFolder + "/", 0) == 0; }
/** what an object needs: only built-in sounds, its own samples, an optional sound ROM, or something that is not in its bank.
    Other: it is for a K2500 or K2600 */
enum class Need : uint8_t { BuiltIn, Samples, OptionalRom, Incomplete, Other };
struct Entry { int hash = 0; std::string name, description; uint64_t key = 0; int64_t sampleBytes = 0; Need need = Need::BuiltIn; int type() const { return hashType(hash); } int id() const { return hashID(hash); } };
struct Bank { std::string path; uint64_t size = 0; int64_t time = 0; std::string error; std::vector<Entry> entries; std::string name() const; }; // path: in the library folder, with /
struct Ref { std::string bank; int hash = 0; bool operator==(const Ref& o) const { return bank == o.bank && hash == o.hash; } bool operator<(const Ref& o) const { return bank != o.bank ? bank < o.bank : hash < o.hash; } explicit operator bool() const { return hash != 0; } };
struct Mark { bool favorite = false; std::vector<std::string> tags; std::string note; bool empty() const { return !favorite && tags.empty() && note.empty(); } };

struct Query {
    std::string text;                       // each word must be in the name, the bank, a tag or the note
    std::vector<int> types{ Program_, Setup_, Keymap_ };
    bool favorites = false, repeats = true; // repeats false: the same sound only once
    std::string tag, bank;                  // empty: all
    enum Sort { Name, BankOrder, Size } sort = BankOrder; bool descending = false;
};
struct Found { Ref ref; Entry entry; int copies = 1; };

class Library {
public:
    /** reads the folder, and makes it if it is not there. progress: files done, all */
    void open(const fs::path& folder, const std::function<void(int, int)>& progress = {});
    const fs::path& folder() const { return folder_; }
    std::vector<Bank> banks() const;
    std::optional<Bank> bank(const std::string& path) const;
    std::vector<Found> find(const Query&) const;
    size_t count() const;
    std::optional<Entry> entry(const Ref&) const;

    /** copies a .krz, .k25 or .k26 file, or an audio file as a bank with one sample, into the library. Returns the path of the bank */
    std::string importFile(const fs::path& file, const std::string& intoFolder = "");
    /** all files in a folder and its subfolders; returns what could not be read */
    std::vector<std::string> importFolder(const fs::path& folder, int& files, const std::function<bool(int, int)>& go = {});
    std::string createBank(const std::string& name);
    void renameBank(const std::string& path, const std::string& name);
    /** moves the file of a bank to the folder "Deleted" in the library */
    void removeBank(const std::string& path);

    /** the objects of a bank. The samples have no sound. */
    Objects objects(const std::string& bank);
    /** an object and all that it needs from its bank, with the sound of its samples */
    Objects withNeeds(const Ref&);
    /** all objects of a bank with their sound, for a file */
    Objects everything(const std::string& bank);

    /** puts objects into a bank at their own numbers, and replaces what was there */
    void put(const std::string& bank, const Objects&);
    /** copies an object and what it needs into a bank with free numbers. The same samples and keymaps are not copied twice. Returns the new object */
    Ref add(const std::string& bank, const ObjectPtr&, const Objects& from);
    void remove(const std::string& bank, const std::vector<int>& hashes);
    /** a file for a K2000 with these objects and all that they need */
    Bytes exportFile(const std::vector<Ref>&);

    Mark mark(const Ref&) const;
    void setMark(const Ref&, const Mark&);
    std::vector<std::string> tags() const;
    /** changes with each change of the content */
    int version() const { return version_; }

private:
    struct Loaded { Objects objects; int32_t soundStart = 0; uint64_t size = 0; };
    fs::path file(const std::string& bank) const { return folder_ / fs::u8path(bank); }
    Bank read(const std::string& path) const;
    Loaded& load(const std::string& bank);
    ObjectPtr withSound(const std::string& bank, const ObjectPtr&);
    void write(const std::string& bank, const Objects&);
    void refresh(const std::string& bank);
    std::string freePath(const std::string& wanted) const;
    void saveIndex() const; void saveMarks() const; void loadMarks();
    mutable std::recursive_mutex lock_;
    fs::path folder_;
    std::map<std::string, Bank> banks_;
    std::map<Ref, Mark> marks_;
    std::map<std::string, Loaded> loaded_; std::vector<std::string> recent_;
    std::atomic<int> version_{ 0 };
};
/** the programs, setups, keymaps, samples and effects in the first part of a file */
std::vector<Entry> scan(const Objects&, int32_t soundStart, uint64_t fileSize);
Bytes readFileBytes(const fs::path&, uint64_t from = 0, uint64_t size = UINT64_MAX);
/** the whole file is there, or nothing changes */
void writeFileBytes(const fs::path&, const Bytes&);
}
