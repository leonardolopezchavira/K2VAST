// A sample, a keymap or an effect cannot play alone, so it gets a program.
#pragma once
#include "krz.h"

namespace kv {
/** a program that plays a keymap, sample or effect by itself, so that the user can hear it. Programs and setups come back unchanged. */
ObjectPtr audition(const ObjectPtr&, Objects& bank);
}
