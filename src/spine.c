#include "spine.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#define D2R 0.017453292519943295f
#define R2D 57.29577951308232f
#define MAXB 256
#define MAXS 256
#define MAXA 1024
#define MAXIK 32
#define MAXANIM 32

typedef struct { short parent; unsigned char mode; float x, y, rot, sx, sy, shx, shy, len;
                 float ax, ay, arot, asx, asy, ashx, ashy, a, b, c, d, wx, wy; short ikn; } Bone;
typedef struct { short bone, att; unsigned char blend; float col[4], cur[4]; short catt; } Slot;
typedef struct { short slot; float x, y, rot, sx, sy, w, h, col[4]; unsigned short ux, uy, uw, uh; } Att;
typedef struct { unsigned char n; short b0, b1, target; float mix; signed char bend; unsigned char flags; } Ik;
typedef struct { float t, v0, v1, c[4]; unsigned char ct; } BF;
typedef struct { short bone; unsigned char type; unsigned short n; BF *f; } BTl;
typedef struct { float t, col[4], c[4]; short att; unsigned char ct; } SF;
typedef struct { short slot; unsigned char type; unsigned short n; SF *f; } STl;
typedef struct { char name[24]; float dur; unsigned short nb, ns; BTl *bt; STl *st; } Anim;

static Bone B[MAXB]; static Slot S[MAXS]; static Att A[MAXA]; static Ik K[MAXIK]; static Anim AN[MAXANIM];
static int nB, nS, nA, nK, nAn;

static const unsigned char *rp;
static int r8(void) { return *rp++; }
static int r16(void) { short v; memcpy(&v, rp, 2); rp += 2; return v; }
static float rf(void) { float v; memcpy(&v, rp, 4); rp += 4; return v; }

int sp_load(const unsigned char *buf, int len) {
    (void)len; rp = buf;
    if (memcmp(rp, "SPB1", 4)) return -1;
    rp += 4; nB = r16(); nS = r16(); nA = r16(); nK = r16(); nAn = r16();
    if (nB > MAXB || nS > MAXS || nA > MAXA || nK > MAXIK || nAn > MAXANIM) return -2;
    for (int i = 0; i < nB; i++) { Bone *b = &B[i]; b->parent = r16(); b->mode = r8(); r8();
        b->x = rf(); b->y = rf(); b->rot = rf(); b->sx = rf(); b->sy = rf(); b->shx = rf(); b->shy = rf(); b->len = rf(); b->ikn = 0; }
    for (int i = 0; i < nS; i++) { Slot *s = &S[i]; s->bone = r16(); s->att = r16(); s->blend = r8(); rp += 3;
        for (int k = 0; k < 4; k++) s->col[k] = rf(); }
    for (int i = 0; i < nA; i++) { Att *a = &A[i]; a->slot = r16(); r16();
        a->x = rf(); a->y = rf(); a->rot = rf(); a->sx = rf(); a->sy = rf(); a->w = rf(); a->h = rf();
        for (int k = 0; k < 4; k++) a->col[k] = rf();
        a->ux = r16(); a->uy = r16(); a->uw = r16(); a->uh = r16(); }
    for (int i = 0; i < nK; i++) { Ik *k = &K[i]; k->n = r8(); r8(); k->b0 = r16(); k->b1 = r16(); k->target = r16();
        k->mix = rf(); k->bend = (signed char)r8(); k->flags = r8();
        B[k->b0].ikn = i + 1; if (k->n > 1) B[k->b1].ikn = i + 1; }
    for (int i = 0; i < nAn; i++) { Anim *an = &AN[i]; memcpy(an->name, rp, 24); rp += 24; an->dur = rf();
        an->nb = r16(); an->ns = r16();
        an->bt = calloc(an->nb ? an->nb : 1, sizeof(BTl)); an->st = calloc(an->ns ? an->ns : 1, sizeof(STl));
        for (int j = 0; j < an->nb; j++) { BTl *t = &an->bt[j]; t->bone = r16(); t->type = r8(); r8(); t->n = r16();
            t->f = malloc(sizeof(BF) * (t->n ? t->n : 1));
            for (int f = 0; f < t->n; f++) { BF *q = &t->f[f]; q->t = rf(); q->v0 = rf(); q->v1 = rf(); q->ct = r8(); rp += 3;
                for (int k = 0; k < 4; k++) q->c[k] = rf(); } }
        for (int j = 0; j < an->ns; j++) { STl *t = &an->st[j]; t->slot = r16(); t->type = r8(); r8(); t->n = r16();
            t->f = malloc(sizeof(SF) * (t->n ? t->n : 1));
            for (int f = 0; f < t->n; f++) { SF *q = &t->f[f]; q->t = rf(); q->att = r16(); q->ct = r8(); r8();
                for (int k = 0; k < 4; k++) q->col[k] = rf();
                for (int k = 0; k < 4; k++) q->c[k] = rf(); } } }
    return 0;
}
int sp_anim_count(void) { return nAn; }
const char *sp_anim_name(int i) { return AN[i].name; }
float sp_anim_duration(int i) { return AN[i].dur; }

static float curve(unsigned char ct, const float *c, float p) {
    if (ct == 0) return p; if (ct == 1) return 0;
    float lo = 0, hi = 1, t = p;
    for (int i = 0; i < 20; i++) { t = (lo + hi) * 0.5f; float u = 1 - t;
        float x = 3 * u * u * t * c[0] + 3 * u * t * t * c[2] + t * t * t;
        if (x < p) lo = t; else hi = t; }
    float u = 1 - t; return 3 * u * u * t * c[1] + 3 * u * t * t * c[3] + t * t * t;
}
static float wrap(float d) { return d - 360.0f * floorf(d / 360.0f + 0.5f); }

static void bsample(const BTl *tl, float t, float *o0, float *o1) {
    const BF *f = tl->f; int n = tl->n, i = 0;
    if (t <= f[0].t || n == 1) { *o0 = f[0].v0; *o1 = f[0].v1; return; }
    if (t >= f[n - 1].t) { *o0 = f[n - 1].v0; *o1 = f[n - 1].v1; return; }
    while (i < n - 2 && f[i + 1].t <= t) i++;
    float p = (t - f[i].t) / (f[i + 1].t - f[i].t); p = curve(f[i].ct, f[i].c, p);
    if (tl->type == 0) { *o0 = f[i].v0 + wrap(f[i + 1].v0 - f[i].v0) * p; *o1 = 0; return; }
    *o0 = f[i].v0 + (f[i + 1].v0 - f[i].v0) * p; *o1 = f[i].v1 + (f[i + 1].v1 - f[i].v1) * p;
}

static void bone_world(Bone *b, float x, float y, float rot, float sx, float sy, float shx, float shy) {
    b->ax = x; b->ay = y; b->arot = rot; b->asx = sx; b->asy = sy; b->ashx = shx; b->ashy = shy;
    float la, lb, lc, ld;
    if (b->parent < 0) {
        b->a = cosf((rot + shx) * D2R) * sx; b->b = cosf((rot + 90 + shy) * D2R) * sy;
        b->c = sinf((rot + shx) * D2R) * sx; b->d = sinf((rot + 90 + shy) * D2R) * sy; b->wx = x; b->wy = y; return;
    }
    const Bone *p = &B[b->parent]; float pa = p->a, pb = p->b, pc = p->c, pd = p->d;
    b->wx = pa * x + pb * y + p->wx; b->wy = pc * x + pd * y + p->wy;
    switch (b->mode) {
    case 1: /* onlyTranslation */
        b->a = cosf((rot + shx) * D2R) * sx; b->b = cosf((rot + 90 + shy) * D2R) * sy;
        b->c = sinf((rot + shx) * D2R) * sx; b->d = sinf((rot + 90 + shy) * D2R) * sy; break;
    case 2: { /* noRotationOrReflection */
        float s = pa * pa + pc * pc, prx;
        if (s > 1e-4f) { s = fabsf(pa * pd - pb * pc) / s; pb = pc * s; pd = pa * s; prx = atan2f(pc, pa) * R2D; }
        else { pa = pc = 0; prx = 90 - atan2f(pd, pb) * R2D; }
        float rx = rot + shx - prx, ry = rot + shy - prx + 90;
        la = cosf(rx * D2R) * sx; lb = cosf(ry * D2R) * sy; lc = sinf(rx * D2R) * sx; ld = sinf(ry * D2R) * sy;
        b->a = pa * la + pb * lc; b->b = pa * lb + pb * ld; b->c = pc * la + pd * lc; b->d = pc * lb + pd * ld; break; }
    case 3: case 4: { /* noScale, noScaleOrReflection */
        float co = cosf(rot * D2R), si = sinf(rot * D2R);
        float za = pa * co + pb * si, zc = pc * co + pd * si, s = sqrtf(za * za + zc * zc);
        if (s > 1e-5f) s = 1 / s; za *= s; zc *= s; s = sqrtf(za * za + zc * zc);
        if ((b->mode == 3 && ((pa * pd - pb * pc < 0) != ((sx < 0) != (sy < 0)))) ||
            (b->mode == 4 && 0)) s = -s;
        float r = 1.5707963267948966f + atan2f(zc, za), zb = cosf(r) * s, zd = sinf(r) * s;
        la = cosf(shx * D2R) * sx; lb = cosf((90 + shy) * D2R) * sy; lc = sinf(shx * D2R) * sx; ld = sinf((90 + shy) * D2R) * sy;
        b->a = za * la + zb * lc; b->b = za * lb + zb * ld; b->c = zc * la + zd * lc; b->d = zc * lb + zd * ld; break; }
    default:
        la = cosf((rot + shx) * D2R) * sx; lb = cosf((rot + 90 + shy) * D2R) * sy;
        lc = sinf((rot + shx) * D2R) * sx; ld = sinf((rot + 90 + shy) * D2R) * sy;
        b->a = pa * la + pb * lc; b->b = pa * lb + pb * ld; b->c = pc * la + pd * lc; b->d = pc * lb + pd * ld;
    }
}
static void bone_local(Bone *b) { bone_world(b, b->ax, b->ay, b->arot, b->asx, b->asy, b->ashx, b->ashy); }

static void ik1(const Ik *k) {
    Bone *b = &B[k->b0], *t = &B[k->target]; if (b->parent < 0 || k->mix == 0) { bone_local(b); return; }
    const Bone *p = &B[b->parent]; float tx, ty, id = 1 / (p->a * p->d - p->b * p->c);
    if (b->mode == 1) { tx = t->wx - b->wx; ty = t->wy - b->wy; }
    else { float x = t->wx - p->wx, y = t->wy - p->wy; tx = (x * p->d - y * p->b) * id - b->ax; ty = (y * p->a - x * p->c) * id - b->ay; }
    float r = atan2f(ty, tx) * R2D - b->ashx - b->arot; if (b->asx < 0) r += 180; r = wrap(r);
    float sx = b->asx, sy = b->asy;
    if (k->flags & 3) {
        if (b->mode == 3 || b->mode == 4) { tx = t->wx - b->wx; ty = t->wy - b->wy; }
        float len = b->len * sx, dd = sqrtf(tx * tx + ty * ty);
        if ((((k->flags & 1) && dd < len) || ((k->flags & 2) && dd > len)) && len > 1e-4f) {
            float s = (dd / len - 1) * k->mix + 1; sx *= s; if (k->flags & 4) sy *= s; }
    }
    bone_world(b, b->ax, b->ay, b->arot + r * k->mix, sx, sy, b->ashx, b->ashy);
}

static void ik2(const Ik *k) { /* two-bone; uniform-scale solution */
    Bone *P = &B[k->b0], *C = &B[k->b1], *T = &B[k->target];
    if (k->mix == 0 || P->parent < 0) { bone_local(P); bone_local(C); return; }
    const Bone *pp = &B[P->parent]; int stretch = k->flags & 2;
    float px = P->ax, py = P->ay, psx = P->asx, psy = P->asy, csx = C->asx, os1, os2; int s2;
    if (psx < 0) { psx = -psx; os1 = 180; s2 = -1; } else { os1 = 0; s2 = 1; }
    if (psy < 0) { psy = -psy; s2 = -s2; }
    if (csx < 0) { csx = -csx; os2 = 180; } else os2 = 0;
    float cx = C->ax, cy, cwx, cwy; int u = fabsf(psx - psy) <= 1e-4f;
    if (!u || stretch) { cy = 0; cwx = P->a * cx + P->wx; cwy = P->c * cx + P->wy; }
    else { cy = C->ay; cwx = P->a * cx + P->b * cy + P->wx; cwy = P->c * cx + P->d * cy + P->wy; }
    float id = 1 / (pp->a * pp->d - pp->b * pp->c), x = T->wx - pp->wx, y = T->wy - pp->wy;
    float tx = (x * pp->d - y * pp->b) * id - px, ty = (y * pp->a - x * pp->c) * id - py, dd = tx * tx + ty * ty;
    x = cwx - pp->wx; y = cwy - pp->wy;
    float dx = (x * pp->d - y * pp->b) * id - px, dy = (y * pp->a - x * pp->c) * id - py;
    float l1 = sqrtf(dx * dx + dy * dy), l2 = C->len * csx * psx, sxm = 1;
    if (l1 < 1e-4f || l2 < 1e-4f) { bone_local(P); bone_local(C); return; }
    float cs = (dd - l1 * l1 - l2 * l2) / (2 * l1 * l2);
    if (cs < -1) cs = -1; else if (cs > 1) { cs = 1; if (stretch) sxm = (sqrtf(dd) / (l1 + l2) - 1) * k->mix + 1; }
    float a2 = acosf(cs) * k->bend, a = l1 + l2 * cs, b = l2 * sinf(a2), a1 = atan2f(ty * a - tx * b, tx * a + ty * b);
    float os = atan2f(cy, cx);
    a1 = wrap((a1 - os) * R2D + os1 - P->arot);
    bone_world(P, px, py, P->arot + a1 * k->mix, P->asx * sxm, P->asy, 0, 0);
    float rot = C->arot;
    a2 = wrap(((a2 + os) * R2D - C->ashx) * s2 + os2 - rot);
    bone_world(C, cx, C->ay, rot + a2 * k->mix, C->asx, C->asy, C->ashx, C->ashy);
}

static int descends(int i, int anc) { for (i = B[i].parent; i >= 0; i = B[i].parent) if (i == anc) return 1; return 0; }

void sp_pose(int ai, float t) {
    Anim *an = &AN[ai]; if (an->dur > 0) t = fmodf(t, an->dur);
    for (int i = 0; i < nB; i++) { Bone *b = &B[i]; b->ax = b->x; b->ay = b->y; b->arot = b->rot; b->asx = b->sx; b->asy = b->sy; b->ashx = b->shx; b->ashy = b->shy; }
    for (int i = 0; i < nS; i++) { memcpy(S[i].cur, S[i].col, 16); S[i].catt = S[i].att; }
    for (int j = 0; j < an->nb; j++) { BTl *tl = &an->bt[j]; Bone *b = &B[tl->bone]; float v0, v1; bsample(tl, t, &v0, &v1);
        switch (tl->type) { case 0: b->arot = b->rot + v0; break; case 1: b->ax = b->x + v0; b->ay = b->y + v1; break;
                            case 2: b->asx = b->sx * v0; b->asy = b->sy * v1; break; case 3: b->ashx = b->shx + v0; b->ashy = b->shy + v1; } }
    for (int j = 0; j < an->ns; j++) { STl *tl = &an->st[j]; Slot *s = &S[tl->slot]; const SF *f = tl->f; int n = tl->n, i = -1;
        if (!n || t < f[0].t) continue; while (i < n - 1 && f[i + 1].t <= t) i++;
        if (tl->type == 0) s->catt = f[i].att;
        else if (i == n - 1) memcpy(s->cur, f[i].col, 16);
        else { float p = curve(f[i].ct, f[i].c, (t - f[i].t) / (f[i + 1].t - f[i].t));
               for (int k = 0; k < 4; k++) s->cur[k] = f[i].col[k] + (f[i + 1].col[k] - f[i].col[k]) * p; } }
    for (int i = 0; i < nB; i++) bone_local(&B[i]);
    for (int k = 0; k < nK; k++) {
        int c0 = K[k].b0, c1 = K[k].n > 1 ? K[k].b1 : -1;
        if (K[k].n > 1) ik2(&K[k]); else ik1(&K[k]);
        for (int i = 0; i < nB; i++)          /* refresh everything below the constrained bones */
            if (i != c0 && i != c1 && (descends(i, c0) || (c1 >= 0 && descends(i, c1))) && (B[i].ikn == 0 || B[i].ikn - 1 > k))
                bone_local(&B[i]);
    }
}

int sp_quads(SpQuad *out, int max) {
    int n = 0;
    for (int i = 0; i < nS && n < max; i++) {
        Slot *s = &S[i]; if (s->catt < 0 || s->cur[3] <= 0) continue; Att *a = &A[s->catt]; Bone *b = &B[s->bone];
        float hw = a->w * a->sx * 0.5f, hh = a->h * a->sy * 0.5f, cr = cosf(a->rot * D2R), sr = sinf(a->rot * D2R);
        static const float cxs[4] = { -1, 1, -1, 1 }, cys[4] = { 1, 1, -1, -1 };
        SpQuad *q = &out[n++];
        for (int k = 0; k < 4; k++) {
            float vx = cxs[k] * hw, vy = cys[k] * hh, lx = vx * cr - vy * sr + a->x, ly = vx * sr + vy * cr + a->y;
            q->x[k] = b->a * lx + b->b * ly + b->wx; q->y[k] = b->c * lx + b->d * ly + b->wy;
            q->u[k] = a->ux + (cxs[k] > 0 ? a->uw : 0); q->v[k] = a->uy + (cys[k] < 0 ? a->uh : 0);
        }
        for (int k = 0; k < 4; k++) q->col[k] = s->cur[k] * a->col[k];
        q->blend = s->blend;
    }
    return n;
}
int sp_bone_count(void) { return nB; }
void sp_bone_line(int i, float *x0, float *y0, float *x1, float *y1) {
    Bone *b = &B[i]; *x0 = b->wx; *y0 = b->wy; *x1 = b->wx + b->a * b->len; *y1 = b->wy + b->c * b->len;
}
