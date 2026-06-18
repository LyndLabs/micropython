// Define so there's no dependency on extmod/virtpin.h
#define mp_hal_pin_obj_t

// Appended by tools/mp_regen.sh: the REPL (pyexec.c) calls
// mp_hal_set_interrupt_char, declared here. Full ports' mphalport.h includes
// this; the minimal embed port's does not.
#include "shared/runtime/interrupt_char.h"
