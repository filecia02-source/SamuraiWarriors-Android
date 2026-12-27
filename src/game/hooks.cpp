// Hooks for Samurai Warriors (original Xbox) default.xbe.
// A strong definition replaces the recompiled function at that address, for example:
//
// #include "xdk/hle.h"
//
// X86_EXTERN_FUNC(__imp__sub_00012345);
// X86_FUNC(sub_00012345) {
//     __imp__sub_00012345(ctx, base);  // call original
// }
#include "common/options.h"
#include "core/log.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

// Samurai Warriors specific hooks (ultrawide projection, NV2A idle wait, etc.)
// will be added here after analyzing default.xbe with xbe_symbols.
