/* libFuzzer target: the .nro the PIN gate reads (icon and name for its screen)
 * before the PIN is asked, from a file anyone may have put there. The input is
 * the file: its size is the file size. Whatever is found must lie wholly
 * inside it, and the pure functions must not read past the buffers they get. */
#include <string.h>

#include "fuzz.h"
#include "gate.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const uint64_t base = gate_nro_base(data, size, size);
    if (base == 0) return 0;
    FUZZ_ASSERT(base >= GATE_NRO_HEAD && base + GATE_NRO_ASET <= size);

    GateNroAssets a;
    if (!gate_nro_assets(base, data + base, GATE_NRO_ASET, size, &a)) {
        FUZZ_ASSERT(a.icon_n == 0 && a.nacp_n == 0);
        return 0;
    }
    if (a.icon_n) FUZZ_ASSERT(a.icon_n <= GATE_NRO_ICON_MAX && a.icon_at >= base && a.icon_at + a.icon_n <= size);
    if (a.nacp_n) FUZZ_ASSERT(a.nacp_at >= base && a.nacp_at + GATE_NRO_NACP <= size);
    /* What the gate then reads is in the buffer: touch it all. */
    unsigned char sum = 0;
    for (uint64_t i = 0; i < a.icon_n; i++) sum ^= data[a.icon_at + i];
    for (uint64_t i = 0; a.nacp_n && i < GATE_NRO_NACP; i++) sum ^= data[a.nacp_at + i];
    (void)sum;
    return 0;
}
