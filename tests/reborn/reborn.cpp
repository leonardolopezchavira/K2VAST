// Plays programs and setups in K2000 Reborn itself, chosen with its buttons.
// play_reborn <ROM folder> <version, such as 3.87C-VX> <memory file> <list> <output folder> <takes> [file.krz to load from a disk to 200...299]
#include <filesystem>
#include <fstream>
#include <iterator>
#include "app/engine.h"
#include "app/image.h"
#include "app/rom_id.h"
#include "k2/buttons.h"
#include "notes.h"
using namespace k2; using Bytes = std::vector<uint8_t>;
static Bytes read(const std::filesystem::path& p) { std::ifstream f(p, std::ios::binary); return Bytes(std::istreambuf_iterator<char>(f), {}); }
int main(int argc, char** v) {
    if (argc < 7) { printf("play_reborn <ROM folder> <version> <memory file> <list> <output folder> <takes> [file.krz]\n"); return 1; }
    std::string version = v[2], err; Roms roms;
    for (auto& e : std::filesystem::directory_iterator(v[1])) {
        if (!e.is_regular_file() || e.file_size() < 1024 || e.file_size() > 0x200000 || (e.file_size() & (e.file_size() - 1))) continue;
        auto d = read(e.path()); auto n = app::romName(d); while (!n && app::halveDump(d)) n = app::romName(d); if (n) if (auto* slot = app::romSlot(roms, n, version)) *slot = d;
    }
    if (version == "1.0C") app::emptySockets(roms);
    Bytes ram = read(v[3]); if (ram.empty()) { ram = app::Engine::factoryRam(roms, err); std::ofstream(v[3], std::ios::binary).write(reinterpret_cast<const char*>(ram.data()), std::streamsize(ram.size())); }
    auto e = app::Engine::create(roms, ram, {}, err); if (!e) { printf("K2000 Reborn did not start: %s\n", err.c_str()); return 1; }
    e->prepare(48000); e->setVolume(.8f, 1); auto& m = e->machine(); bool setup = false; Bytes image; Medium medium;
    auto render = [&](float* const* p, int n) {
        SectorPort::Request q; auto& port = m.port(Drive::Scsi1);
        if (!image.empty() && port.pending(q)) { int k = q.sector < medium.sectors ? int(std::min<uint32_t>(SectorPort::kRun, medium.sectors - q.sector)) : 0; port.reply(k > 0, k ? &image[size_t(q.sector) * 512] : nullptr, k); }
        e->render(p, n); e->midiOut([](int, const uint8_t*, int) {});
    };
    // a setup plays only from the keyboard of the K2000
    auto midi = [&](int a, int b, int c) {
        if (!setup) { uint8_t d[] = { uint8_t(a), uint8_t(b), uint8_t(c) }; e->midi(d, 3); }
        else if (a == 0x90 || a == 0x80) e->post({ app::PanelEvent::Key, uint8_t(b), int16_t(a == 0x90 ? c : 0) });
        else if (a == 0xb0) e->set(Control::ModWheel, c); else e->set(Control::PitchWheel, c << 7 | b);
    };
    auto press = [&](Button b) { for (int down : { 1, 0 }) { e->post({ app::PanelEvent::Button, uint8_t(b), int16_t(down) }); notes::wait(render, .05); } };
    auto until = [&](const char* text, double seconds) { for (int i = 0; i < seconds * 10; ++i) { if (m.screen().find(text) != std::string::npos) return true; notes::wait(render, .1); } printf("the display does not show \"%s\":\n%s\n", text, m.screen().c_str()); return false; };
    if (argc > 7) {
        image = app::dosDisk({ { "BANK.KRZ", read(v[7]) } }, 0, err); if (image.empty()) { printf("%s\n", err.c_str()); return 1; } medium = { 1, uint32_t(image.size() / 512), true, false }; m.insert(Drive::Scsi1, medium);
        press(Button::Disk); notes::wait(render, .5); e->post({ app::PanelEvent::Wheel, 0, 2 }); if (!until("CurrentDisk:SCSI 1", 3)) return 1; notes::wait(render, 1.5);
        press(Button::Soft2); for (auto [text, seconds] : { std::pair{ "BANK", 20 }, { "Load this file as:200...299", 20 }, { "Append", 40 } }) { if (!until(text, seconds)) return 1; press(Button::Soft5); }
        notes::wait(render, 1); if (!until("DiskMode", 600)) return 1; notes::wait(render, 1.5);
    }
    std::ifstream list(v[4]); char t; int id; std::string rest;
    while (list >> t >> id) {
        std::getline(list, rest); setup = t == 's'; bool there = false; auto number = std::to_string(id);
        for (int i = 0; i < 4 && !there; ++i) {
            press(setup ? Button::Setup : Button::Program); notes::wait(render, .15 + .2 * i); for (char c : number) press(Button(c - '0')); press(Button::Enter); notes::wait(render, .2);
            auto s = m.screen(); if (s.find(setup ? "SetupMode" : "ProgramMode") == std::string::npos) continue;
            for (size_t at = 0; at < s.size();) { size_t end = std::min(s.find('\n', at), s.size()); auto line = s.substr(at, end - at); for (auto x : { " " + number + " ", " " + number + "*" }) if (size_t q = line.find(x, 14); q != std::string::npos) there = true; at = end + 1; }
        }
        if (!there) printf("%c%d is not on the display\n", t, id);
        notes::takes(render, midi, atoi(v[6]), std::string(v[5]) + "/" + t + number);
    }
}
