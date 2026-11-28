#ifndef OX_TEST_GATE_H
#define OX_TEST_GATE_H

#include "ox/types.h"

void *ox_gate_allowed(usize size);
void *ox_gate_forbidden(usize size);

#endif
