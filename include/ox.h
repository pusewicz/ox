#ifndef OX_H
#define OX_H

#include <SDL3/SDL.h>

#include "ox/types.h"
#include "ox/version.h"

typedef struct OxVersion {
  i32 major;
  i32 minor;
  i32 patch;
} OxVersion;

OxVersion ox_version(void);

#endif
