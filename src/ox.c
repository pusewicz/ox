#include "ox.h"

OxVersion ox_version(void) {
  return (OxVersion){
      .major = OX_VERSION_MAJOR,
      .minor = OX_VERSION_MINOR,
      .patch = OX_VERSION_PATCH,
  };
}
