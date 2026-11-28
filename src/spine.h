/* Tiny Spine 3.8 runtime (regions + bones + IK + bone/attachment/color timelines).
   Pure C99, no PS2 dependencies, so it also builds on a PC for testing. */
#ifndef SPINE_H
#define SPINE_H
typedef struct { float x[4], y[4], u[4], v[4], col[4]; int blend; } SpQuad; /* order: TL,TR,BL,BR (strip) */
int         sp_load(const unsigned char *buf, int len);   /* 0 = ok */
int         sp_anim_count(void);
const char *sp_anim_name(int i);
float       sp_anim_duration(int i);
void        sp_pose(int anim, float time);                 /* sample + solve IK + world transforms */
int         sp_quads(SpQuad *out, int max);                /* visible quads in draw order, world space (y up), UV in atlas pixels */
int         sp_bone_count(void);
void        sp_bone_line(int i, float *x0, float *y0, float *x1, float *y1);
#endif
