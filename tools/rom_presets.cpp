// Writes the programs and setups of each setup ROM in a folder into .krz files, with the effects and keymaps that only this
// version has, and a list of the names. They come from your own ROM files: keep them for yourself.
//   rom_presets <folder with ROM files> <output folder>
#include <cstdio>
#include "library/library.h"
#include "player/host.h"
using namespace kv;
int main(int argc, char** argv) {
    if (argc < 3) { printf("rom_presets <folder with ROM files> <output folder>\n"); return 1; }
    try {
        std::filesystem::path out = argv[2]; std::filesystem::create_directories(out); std::string list = "Bank\tType\tNumber\tName\n";
        player::romBanks(argv[1], out, [&](const std::string& name, const Objects& o) {
            std::map<std::string, int> n; for (auto& [h, x] : o) { ++n[typeName(h)]; list += name + "\t" + typeName(h) + "\t" + std::to_string(hashID(h)) + "\t" + x->name + "\n"; }
            library::writeFileBytes(out / (name + ".krz"), writeFile(o, false)); printf("%s:", name.c_str()); for (auto& [t, k] : n) printf(" %d %s", k, t.c_str()); printf("\n"); fflush(stdout); });
        library::writeFileBytes(out / "Presets.txt", Bytes(list.begin(), list.end()));
    } catch (const std::exception& e) { printf("%s\n", e.what()); return 1; }
}
