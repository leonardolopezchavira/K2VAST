// The ROM files of a K2000: which ones are there, and which ones an engine needs.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "core/krz.h"

namespace kv::player {
/** Original: the K2000's own operating system in an emulated K2000. New: the engine of stage 2 (synth/) */
enum class EngineKind { Original, New };

/** the files of the ROMs of a K2000, whatever their names are */
struct RomSet {
    RomSet(); ~RomSet(); RomSet(RomSet&&) noexcept; RomSet& operator=(RomSet&&) noexcept;
    /** true if it is one of the ROMs */
    bool add(std::vector<uint8_t> file);
    /** what the user must still find so that this engine starts; empty: all is there. The new engine starts without any file */
    std::vector<std::string> missing(EngineKind = EngineKind::Original) const;
    /** names the setup ROM in use; each has its own factory memory */
    std::string version() const;
    /** the versions of the setup ROM that are there, the best one first. Each has its own programs and setups */
    std::vector<std::string> versions() const;
    /** takes this one of versions() */
    void use(const std::string& version);
    /** the files by the names of the parts, as "pcm1h" */
    const std::map<std::string, Bytes>& files() const;
    struct Impl; std::unique_ptr<Impl> impl;
};
/** the programs, setups, keymaps, effects and samples (without sound) of the setup ROM in use, with their own numbers.
    Reads the files only, so it is quick and needs no other ROM. Throws Error if the setup ROM is not there */
Objects setupObjects(const RomSet&);
}
