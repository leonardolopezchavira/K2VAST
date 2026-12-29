// Plays the programs and setups of a .krz file in K2VAST. play_k2vast <ROM folder> <factory memory> <file.krz> <list> <output folder> <takes>
// Without a list file ("-") it prints the list. A line is "p <number>" or "s <number>".
#include <fstream>
#include "library/library.h"
#include "notes.h"
#include "player/host.h"
using namespace kv;
int main(int argc, char** v) {
    if (argc < 7) { printf("play_k2vast <ROM folder> <factory memory> <file.krz> <list> <output folder> <takes>\n"); return 1; }
    auto o = readFile(library::readFileBytes(v[3])).objects;
    if (std::string(v[4]) == "-") { for (auto& [h, x] : o) if (hashType(h) == Program_ || hashType(h) == Setup_) printf("%c %d %s\n", hashType(h) == Setup_ ? 's' : 'p', hashID(h), x->name.c_str()); return 0; }
    auto roms = player::findRoms(v[1]); auto e = player::makeK2000Engine(roms, library::readFileBytes(v[2])); e->prepare(48000); e->setVolume(.8f, 1); std::ifstream list(v[4]); char t; int id; std::string rest;
    while (list >> t >> id) {
        std::getline(list, rest); auto x = o.at(makeHash(id, t == 's' ? Setup_ : Program_)); auto r = e->load(x, o); for (auto& p : r.problems) printf("%c%d: %s\n", t, id, p.c_str());
        notes::takes([&](float* const* p, int n) { e->render(p, n); }, [&](int a, int b, int c) { uint8_t d[] = { uint8_t(a), uint8_t(b), uint8_t(c) }; e->midi(d, 3); }, atoi(v[6]), std::string(v[5]) + "/" + t + std::to_string(id));
    }
}
