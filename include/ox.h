#ifndef OX_H
#define OX_H

#include "ox/memory.h"
#include "ox/version.h"

typedef struct OxVersion {
  int major;
  int minor;
  int patch;
} OxVersion;

OxVersion ox_version(void);

#endif
