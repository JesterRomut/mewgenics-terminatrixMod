#ifndef TURNKIND_PROBE_H
#define TURNKIND_PROBE_H
#include <windows.h>
#include "mewjector.h"

bool InitTurnKindProbe(uintptr_t gameBase, MewjectorAPI* mj, HMODULE self);

#endif
