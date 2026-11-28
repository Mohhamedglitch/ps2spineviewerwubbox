/* PS2 Spine viewer: gsKit + libpad. Loads SKEL.SPB / ATLAS.TEX from the disc (or host:/mass:/mc0:). */
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <libpad.h>
#include "spine.h"

static char padBuf[256] __attribute__((aligned(64)));
static const char *ROOTS[] = { "cdrom0:\\DATA\\%s;1", "host:data/%s", "mass:/SPINE/%s", "mc0:/SPINE/%s", "host:%s" };

static void *load_file(const char *name, int *size, int align) {
    char path[128];
    for (unsigned i = 0; i < sizeof ROOTS / sizeof *ROOTS; i++) {
        snprintf(path, sizeof path, ROOTS[i], name);
        FILE *f = fopen(path, "rb"); if (!f) continue;
        fseek(f, 0, SEEK_END); int n = ftell(f); fseek(f, 0, SEEK_SET);
        void *b = memalign(align, (n + 63) & ~63); fread(b, 1, n, f); fclose(f);
        if (size) *size = n; return b;
    }
    return NULL;
}
static void die(GSGLOBAL *g, const char *m) {   /* red screen; nothing else to show without a font */
    printf("ERROR: %s\n", m);
    for (;;) { gsKit_clear(g, GS_SETREG_RGBAQ(0x80, 0, 0, 0, 0)); gsKit_queue_exec(g); gsKit_sync_flip(g); }
}

int main(void) {
    SifInitRpc(0);
    SifLoadModule("rom0:SIO2MAN", 0, NULL); SifLoadModule("rom0:PADMAN", 0, NULL);
    padInit(0); padPortOpen(0, 0, padBuf); while (padGetState(0, 0) != PAD_STATE_STABLE) ;
    padSetMainMode(0, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK); while (padGetState(0, 0) != PAD_STATE_STABLE) ;

    GSGLOBAL *g = gsKit_init_global();
    g->PSM = GS_PSM_CT16; g->PSMZ = GS_PSMZ_16S; g->ZBuffering = GS_SETTING_OFF;
    g->DoubleBuffering = GS_SETTING_ON; g->PrimAlphaEnable = GS_SETTING_ON;
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC, D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gsKit_init_screen(g); gsKit_mode_switch(g, GS_ONESHOT);
    gsKit_set_primalpha(g, GS_BLEND_BACK2FRONT, 1);
    g->PrimAlphaEnable = GS_SETTING_ON;

    int n; unsigned char *skel = load_file("SKEL.SPB", &n, 16);
    if (!skel || sp_load(skel, n)) die(g, "SKEL.SPB missing/bad");
    unsigned char *tf = load_file("ATLAS.TEX", &n, 128); if (!tf) die(g, "ATLAS.TEX missing");
    GSTEXTURE tex; memset(&tex, 0, sizeof tex);
    tex.Width = ((unsigned *)tf)[0]; tex.Height = ((unsigned *)tf)[1];
    tex.PSM = GS_PSM_T8; tex.Clut = (u32 *)(tf + 8); tex.Mem = (u32 *)(tf + 8 + 1024); tex.ClutPSM = GS_PSM_CT32;
    tex.Filter = GS_FILTER_LINEAR;
    tex.Vram = gsKit_vram_alloc(g, gsKit_texture_size(tex.Width, tex.Height, GS_PSM_T8), GSKIT_ALLOC_USERBUFFER);
    tex.VramClut = gsKit_vram_alloc(g, gsKit_texture_size(16, 16, GS_PSM_CT32), GSKIT_ALLOC_USERBUFFER);
    gsKit_texture_upload(g, &tex);

    static SpQuad q[512];
    int anim = 0, paused = 0, bones = 0, oldpad = 0;
    float time = 0, speed = 1, zoom = 0.5f, panx = 0, pany = 0;
    for (;;) {
        struct padButtonStatus pad; int btn = 0, ok = 0;
        if (padGetState(0, 0) == PAD_STATE_STABLE && padRead(0, 0, &pad)) { ok = 1; btn = 0xffff ^ pad.btns; }
        int hit = btn & ~oldpad; oldpad = btn;
        if (hit & PAD_CROSS)    paused ^= 1;
        if (hit & PAD_SQUARE)   bones ^= 1;
        if (hit & PAD_TRIANGLE) { zoom = 0.5f; panx = pany = 0; speed = 1; }
        if (hit & PAD_R1) { anim = (anim + 1) % sp_anim_count(); time = 0; }
        if (hit & PAD_L1) { anim = (anim + sp_anim_count() - 1) % sp_anim_count(); time = 0; }
        if (btn & PAD_CIRCLE) {   /* hold Circle + D-pad to pan */
            if (btn & PAD_LEFT) panx -= 4; if (btn & PAD_RIGHT) panx += 4;
            if (btn & PAD_UP) pany -= 4;   if (btn & PAD_DOWN) pany += 4;
        } else {
            if (btn & PAD_UP) zoom *= 1.02f;
            if (btn & PAD_DOWN) zoom /= 1.02f;
            if (hit & PAD_RIGHT) speed += 0.25f;
            if (hit & PAD_LEFT) { speed -= 0.25f; if (speed < 0.25f) speed = 0.25f; }
        }
        if (!paused) time += speed / 60.0f;
        sp_pose(anim, time);

        float cx = g->Width / 2 + panx, cy = g->Height / 2 + pany - 30 * zoom;   /* world origin on screen */
        gsKit_clear(g, GS_SETREG_RGBAQ(0x20, 0x20, 0x28, 0, 0));
        int m = sp_quads(q, 512);
        for (int i = 0; i < m; i++) {
            SpQuad *s = &q[i];
            gsKit_prim_quad_texture(g, &tex,
                cx + s->x[0] * zoom, cy - s->y[0] * zoom, s->u[0], s->v[0],
                cx + s->x[1] * zoom, cy - s->y[1] * zoom, s->u[1], s->v[1],
                cx + s->x[2] * zoom, cy - s->y[2] * zoom, s->u[2], s->v[2],
                cx + s->x[3] * zoom, cy - s->y[3] * zoom, s->u[3], s->v[3], 0,
                GS_SETREG_RGBAQ((int)(s->col[0] * 128), (int)(s->col[1] * 128), (int)(s->col[2] * 128), (int)(s->col[3] * 128), 0));
        }
        if (bones) for (int i = 0; i < sp_bone_count(); i++) {
            float x0, y0, x1, y1; sp_bone_line(i, &x0, &y0, &x1, &y1);
            gsKit_prim_line(g, cx + x0 * zoom, cy - y0 * zoom, cx + x1 * zoom, cy - y1 * zoom, 1, GS_SETREG_RGBAQ(0x80, 0x20, 0x20, 0x80, 0));
        }
        gsKit_queue_exec(g); gsKit_sync_flip(g);
    }
    return 0;
}
