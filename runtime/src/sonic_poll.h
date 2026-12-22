// JobSystem workers spin without calling functions. Let higher priority
// threads run on the same virtual core during those loops.
#define PPC_GQR_STATIC_FLOAT 0x03
#include "ppc.h"
#undef PPC_LOOP
#define PPC_LOOP() do { if (__builtin_expect(g_core_preempt[c->core], 0)) ppc_preempt(c); __asm__ __volatile__("" ::: "memory"); } while (0)
