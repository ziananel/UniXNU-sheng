/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/*
 * MinimalBridgeProbe.cpp — sheng bring-up orchestration for MinimalAppleACM /
 * MinimalAppleSEP.
 *
 * Step 1 (this slice): register the two opt-in drivers through their own
 * deferred probes (each gated by its own boot-arg `acm=0..3` / `sep=0..3`,
 * default 0 = zero IORegistry footprint), then wire the runtime ACM bridge
 * into the SEP. No AKS routing and no user-space verifier pusher are in this
 * slice; those follow later.
 *
 * Zero compile/link-time coupling is preserved: every Minimal symbol is
 * weak-imported, so a missing driver unit degrades to standalone/no-op
 * instead of failing the kernel link.
 */
#include <stddef.h>
#include <stdint.h>

#include "MinimalAppleSEPBackend.h"

/* ---- MinimalAppleACM kernel exports (weak) ---- */
extern "C" int32_t minimal_acm_is_ready_kernel(void) __attribute__((weak_import));
extern "C" int32_t minimal_acm_copy_passphrase_kernel(const uint8_t handle[16],
                                                      uint8_t *outPass,
                                                      size_t outCap,
                                                      size_t *outLen)
    __attribute__((weak_import));
extern "C" int32_t minimal_acm_attach_verified_passphrase_kernel(const uint8_t handle[16],
                                                                const uint8_t *pass,
                                                                size_t passLen)
    __attribute__((weak_import));

/* ---- MinimalAppleSEP probe + bridge registration (weak) ---- */
extern "C" void minimal_appleacm_probe(void) __attribute__((weak_import));
extern "C" void minimal_applesep_probe(void) __attribute__((weak_import));
extern "C" void minimal_sep_register_acm_bridge_kernel(const MinimalSepAcmBridgeOps *ops,
                                                       void *ctx)
    __attribute__((weak_import));

/* ---- Bridge glue: SEP -> ACM. ctx is unused; ACM keeps its own singleton. ---- */
static int32_t minimal_bridge_is_ready(void *ctx) {
    (void)ctx;
    return &minimal_acm_is_ready_kernel ? minimal_acm_is_ready_kernel() : 0;
}

static int32_t minimal_bridge_copy_passphrase(void *ctx,
                                              const uint8_t handle[16],
                                              uint8_t *outPass,
                                              size_t outCap,
                                              size_t *outLen) {
    (void)ctx;
    if (outLen) *outLen = 0;
    if (!&minimal_acm_copy_passphrase_kernel) return kMinimalSepStatusUnsupported;
    return minimal_acm_copy_passphrase_kernel(handle, outPass, outCap, outLen);
}

static int32_t minimal_bridge_attach(void *ctx,
                                     const uint8_t handle[16],
                                     const uint8_t *pass,
                                     size_t passLen) {
    (void)ctx;
    if (!&minimal_acm_attach_verified_passphrase_kernel) return kMinimalSepStatusUnsupported;
    return minimal_acm_attach_verified_passphrase_kernel(handle, pass, passLen);
}

static const MinimalSepAcmBridgeOps kMinimalAcmBridgeOps = {
    .isReady = minimal_bridge_is_ready,
    .copyPassphrase = minimal_bridge_copy_passphrase,
    .attachVerifiedPassphrase = minimal_bridge_attach,
};

/*
 * Late bring-up entry. Called from the display late probe chain. Each probe
 * self-gates on its boot-arg; absent weak symbols are skipped silently.
 */
extern "C" void native_minimal_probe(void) {
    if (&minimal_appleacm_probe) minimal_appleacm_probe();
    if (&minimal_applesep_probe) minimal_applesep_probe();
    if (&minimal_sep_register_acm_bridge_kernel) {
        minimal_sep_register_acm_bridge_kernel(&kMinimalAcmBridgeOps, nullptr);
    }
}
