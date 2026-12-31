/*
 * MinimalAppleSEPProbe.cpp — Deferred boot probe for MinimalAppleSEP.
 *
 * Gated behind boot-arg `sep`:
 *   0 (default) : disabled, zero IORegistry footprint (classes not registered)
 *   1           : register isolated node "MinimalAppleSEP" (bring-up)
 *   2           : audit-only mode (records MinimalSEPAudit, Fail-Closed)
 *   3           : active local keybag/vault mode (Fail-Closed on wrong secret)
 *
 * Class registration uses the sheng/standard OSMetaClass preModLoad/postModLoad
 * path (the UniXNU-uke class-ordering hook does not exist on this kernel).
 */
#include <IOKit/IOService.h>
#include <libkern/OSKextLib.h>
#include <libkern/c++/OSMetaClass.h>
#include <mach/kmod.h>
#include <pexpert/pexpert.h>

#include "MinimalAppleSEP.h"

extern kmod_info_t g_kernel_kmod_info;
extern "C" void minimal_applesep_static_init(void) __asm__("__GLOBAL__sub_I_MinimalAppleSEP.cpp");
extern "C" void minimal_applesep_start(unsigned mode);

extern "C" {
volatile int32_t minimal_applesep_stats[8] = {0};
}

extern "C" void minimal_applesep_probe(void) {
    unsigned mode = 0;
    if (!PE_parse_boot_argn("sep", &mode, sizeof(mode)) ||
        mode == 0 || minimal_applesep_stats[0] != 0) {
        return;
    }

    minimal_applesep_stats[1] = static_cast<int32_t>(mode);

    void *handle = OSMetaClass::preModLoad(g_kernel_kmod_info.name);
    if (!handle) {
        minimal_applesep_stats[0] = -10;
        printf("MinimalSEP: preModLoad failed\n");
        return;
    }
    minimal_applesep_static_init();
    const OSReturn status = OSMetaClass::postModLoad(handle);
    if (status != kOSReturnSuccess) {
        minimal_applesep_stats[0] = -11;
        printf("MinimalSEP: postModLoad failed (%d)\n", static_cast<int>(status));
        return;
    }

    minimal_applesep_start(mode);
}
