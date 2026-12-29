// The parameters of a K2000 setup: three zones, each with a program, and one effect for all. Port of KurzFiler's k2-setup.js (GPL v3 or later).
#pragma once
#include "krz.h"

namespace kv::setup {
using Ptr = std::shared_ptr<const Setup>;
enum class Kind { Program, Note, Number, Control, Effect, List, Flag };
/** how a value is stored, if not as it is. Volume: 0 is full volume, and 127 is off */
enum class Code { Plain, Signed, Volume, Bit };
struct Field { std::string id, label; int at; Kind kind; int min, max; int mask = 0; Code code = Code::Plain; int bit = 0; bool all = false; std::string unit{}, zero{}; int big = 1; };
const std::vector<Field>& fields();
const Field& field(const char* id);
enum Mode { Both, Midi, Local, Off };

std::string controlName(int v);     // controllers have the values 0 to 127, and 128 is off
std::string romProgramName(int id); // empty if there is none
std::string whyNotEditable(const Object&);
int get(const Setup&, int zone, const Field&);
Ptr set(const Ptr&, int zone, const Field&, int value);
Ptr setKeys(const Ptr&, int zone, int a, int b);
/** sets the program of a zone, and turns the zone on */
Ptr setProgram(const Ptr&, int zone, int id);
std::string text(const Field&, int v);
std::optional<int> parse(const Field&, const std::string&);
/** true if the zone plays a program of the synth itself */
bool isLocal(const Setup&, int zone);
Ptr newSetup(int id, const std::string& name, const std::vector<int>& programs = { 1 });
/** zones that have different programs on one channel, so one of them is not heard */
std::vector<std::pair<int, int>> conflicts(const Setup&);
int freeChannel(const Setup&, int zone);
}
