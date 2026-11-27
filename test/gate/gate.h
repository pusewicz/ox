#ifndef OX_TEST_GATE_H
#define OX_TEST_GATE_H

#include <stddef.h>

void *ox_gate_allowed(size_t size);
void *ox_gate_forbidden(size_t size);

#endif
