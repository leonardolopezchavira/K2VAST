// Reads the factory objects of a K2000 from the files of its setup ROM, without the original system.
// The ROM has two halves with the even and the odd bytes. After a header with the text SROM, the objects are there in one
// block, in the form of a .krz file. The first K2000 (1.0C) has the same block inside its system ROM.
#pragma once
#include "krz.h"

namespace kv {
/** the programs, setups, keymaps, effects and samples (without sound), with their own numbers. Throws Error if there are none.
    warnings: objects that could not be read; the others are there */
Objects readSetupRom(const Bytes& high, const Bytes& low, std::vector<std::string>& warnings);
}
