/*
 * What this port replaces or adds around the recompiled game.
 *
 * Unlike the 2K ports there is no Direct3D replacement: the game's own XDK 5849
 * Direct3D runs recompiled, and the toolkit's NV2A executor plays the GPU.
 *
 * A guest function defined here as `void sub_XXXXXXXX(void)` replaces the
 * generated one (analysis/regen.sh passes this file as --exclude-manual).
 */
#include <stdint.h>
#include <stdlib.h>
#include <windows.h>
#include "recomp/gen/recomp_types.h"

extern void xbox_SetDeferredIoApc(int on);
extern void nv2a_pb_set_semaphore_device(uint32_t device_va, uint32_t offset);

#define D3D_G_PDEVICE   0x0046B178u   /* D3D_g_pDevice */
#define DEV_SEMAPHORE   0x30u         /* CDevice: address of the word the GPU writes fences to */

/* After the guest's memory is mapped, before its entry point. */
void hle_start(void)
{
    /* D3D waits for fences the GPU reports: the executor writes each one when
     * it has really consumed the commands before it. */
    nv2a_pb_set_semaphore_device(D3D_G_PDEVICE, DEV_SEMAPHORE);
    /* ReadFileEx completions run at the reader's next alertable wait, as on the
     * console: the file thread (0x2CC50) clears its done flag after the call. */
    xbox_SetDeferredIoApc(1);
}

/* The game and the GPU side by side.
 *
 * Every kickoff sets PFB bit 16 (0x100410) and spins until it clears. On the
 * console that is at once: the bit only says that the CPU's writes have left
 * its write-combining buffers. The executor's thread clears it between passes,
 * so the spin lasted until everything handed over so far was drawn, and the
 * whole vblank wait after a flip (KickOff was 62% of the game's thread). Game
 * and drawing took turns, and in a stadium's biggest scenes the two together
 * passed 16.7 ms: every other frame came 10 ms late.
 *
 * Writes here are in memory as they are made (x86 keeps their order), so there
 * is nothing to wait for. What the game really waits on stays as it was: the
 * fences (written when the commands before them have run), DMA_GET, and Swap,
 * which lets the game be one frame ahead.
 * NCAA_FLUSH_WAIT=1: the old way. */
#define USER_PUT 0x40u
#define USER_GET 0x44u

static int flush_wait(void)
{
    static int on = -1;
    if (on < 0) {
        const char *e = getenv("NCAA_FLUSH_WAIT");
        on = e && *e == '1';
    }
    return on;
}

extern void sub_0045AD20_gen(void);
extern void sub_0045FD30_gen(void);
extern void sub_0045FD60_gen(void);

/* D3DDevice_IsBusy: from the PFIFO and PGRAPH status words, which the toolkit
 * keeps at "idle". Busy is: handed over and not yet run. */
void sub_0045AD20(void)
{
    uint32_t dev, user;
    if (flush_wait()) { sub_0045AD20_gen(); return; }
    dev = MEM32(D3D_G_PDEVICE);
    user = MEM32(dev + 0x1C20);
    g_eax = ((MEM32(user + USER_PUT) ^ MEM32(user + USER_GET)) & 0x0FFFFFFFu) != 0;
    g_esp += 4;
}

/* The flush on its own. */
void sub_0045FD30(void)
{
    if (flush_wait()) { sub_0045FD30_gen(); return; }
    MemoryBarrier();
    g_esp += 4;
}

/* CDevice::KickOff (ecx = the device): flush, then DMA_PUT. */
void sub_0045FD60(void)
{
    uint32_t dev = g_ecx, flags = MEM32(dev + 8);
    if (flush_wait() || (flags & 0x2000u) || MEM32(0x0046ACD0u)) { sub_0045FD60_gen(); return; }
    MemoryBarrier();
    g_edx = ((flags & 4u) ? MEM32(dev + 0x770) : MEM32(dev)) & 0x0FFFFFFFu;
    g_ecx = MEM32(dev + 0x1C20);
    MEM32(g_ecx + USER_PUT) = g_edx;
    g_eax = 0;
    g_esp += 4;
}
