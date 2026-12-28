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
