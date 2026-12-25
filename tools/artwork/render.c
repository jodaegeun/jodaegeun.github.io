/* Small ray marcher for the three research illustrations.
   gcc -O3 -march=native -ffast-math -fopenmp render.c -o render -lm
   ./render scene width height samples > out.ppm   (altermagnet crystal: ./render 2 1320 1100 3 sheet) */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
typedef struct { float x, y, z; } V;
static inline V v(float x, float y, float z) { return (V){x, y, z}; }
static inline V add(V a, V b) { return v(a.x+b.x, a.y+b.y, a.z+b.z); }
static inline V sub(V a, V b) { return v(a.x-b.x, a.y-b.y, a.z-b.z); }
static inline V mul(V a, float s) { return v(a.x*s, a.y*s, a.z*s); }
static inline V had(V a, V b) { return v(a.x*b.x, a.y*b.y, a.z*b.z); }
static inline float dot(V a, V b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static inline float len(V a) { return sqrtf(dot(a, a)); }
static inline V norm(V a) { return mul(a, 1/len(a)); }
static inline V cross(V a, V b) { return v(a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x); }
static inline float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline V mix(V a, V b, float t) { return add(mul(a, 1-t), mul(b, t)); }

enum { FLOOR, RED, BLUE, PALE, SLAB, DARKRED, DARKBLUE, WHITE, GOLD, NMAT };
static V ALB[NMAT];
static int scene, sheet;
static _Thread_local int exact;   /* set while tracing shadows: no bounding-volume shortcuts */

static float roundcone(V p, V a, V b, float r1, float r2) {
  V ba = sub(b, a); float l2 = dot(ba, ba), rr = r1-r2, a2 = l2-rr*rr, il2 = 1/l2;
  V pa = sub(p, a); float y = dot(pa, ba), z = y-l2;
  V q = sub(mul(pa, l2), mul(ba, y)); float x2 = dot(q, q), y2 = y*y*l2, z2 = z*z*l2;
  float k = (rr > 0 ? 1 : -1)*rr*rr*x2;
  if ((z > 0 ? 1 : -1)*a2*z2 > k) return sqrtf(x2+z2)*il2-r2;
  if ((y > 0 ? 1 : -1)*a2*y2 < k) return sqrtf(x2+y2)*il2-r1;
  return (sqrtf(x2*a2*il2)+y*rr)*il2-r1;
}
static float capsule(V p, V a, V b, float r) {
  V pa = sub(p, a), ba = sub(b, a); float h = cl(dot(pa, ba)/dot(ba, ba), 0, 1);
  return len(sub(pa, mul(ba, h)))-r;
}
static float rbox(V p, V b, float r) {
  float x = fabsf(p.x)-b.x+r, y = fabsf(p.y)-b.y+r, z = fabsf(p.z)-b.z+r;
  float ox = fmaxf(x, 0), oy = fmaxf(y, 0), oz = fmaxf(z, 0);
  return sqrtf(ox*ox+oy*oy+oz*oz)+fminf(fmaxf(x, fmaxf(y, z)), 0)-r;
}
static float torus(V p, float R, float r) { float q = sqrtf(p.x*p.x+p.z*p.z)-R; return sqrtf(q*q+p.y*p.y)-r; }
static float ellipsoid(V p, V r) {
  float k0 = len(v(p.x/r.x, p.y/r.y, p.z/r.z)), k1 = len(v(p.x/(r.x*r.x), p.y/(r.y*r.y), p.z/(r.z*r.z)));
  return k1 < 1e-6f ? -fminf(r.x, r.z) : k0*(k0-1)/k1;
}
#define U(dd, mm) do { float _d = (dd); if (_d < d) { d = _d; *m = (mm); } } while (0)

/* circulating arrow around a ring-shaped orbital, sense s = +1 or -1 */
static float arc(V p, float R, float s, float turn) {
  p.z *= s;
  float c = cosf(turn), n = sinf(turn); p = v(c*p.x+n*p.z, p.y, -n*p.x+c*p.z);
  const float A = 2.35f; float a = atan2f(p.z, p.x), d;
  if (fabsf(a) < A) d = torus(p, R, .035f);
  else { float e = a > 0 ? A : -A; d = len(sub(p, v(R*cosf(e), 0, R*sinf(e))))-.035f; }
  V t = v(R*cosf(A), 0, R*sinf(A)), dir = norm(v(-sinf(A)-.28f*cosf(A), 0, cosf(A)-.28f*sinf(A)));
  return fminf(d, roundcone(p, t, add(t, mul(dir, .26f)), .105f, .012f));
}

typedef struct { int kind; V c; float s, a, b; } Obj;   /* 0 = dumbbell, 1/2 = ring red/blue */
static Obj obj[64]; static int nobj;

/* rutile octahedra, scaled by a = 2.55: ligands 0-1 are apical, 2-5 equatorial */
#define AA 2.55f
static V CEN[16], LIG[2][6];
static int TYPE[16], nocta;
static int OPP(int i, int j) { return (i == 0 && j == 1) || (i == 2 && j == 5) || (i == 3 && j == 4); }
static void rutile(void) {
  const float ap = .431f*AA, eq = .276f*AA, c2 = .346f*AA;
  const float g = .7071f*AA;
  if (!sheet) { nocta = 2; TYPE[1] = 1; CEN[0] = v(-.276f*AA, 0, .5f*c2); CEN[1] = v((.707f-.276f)*AA, 0, -.5f*c2); }
  else for (int m = -1; m <= 1; m++) for (int n = -1; n <= 1; n++) {
    int k = (m+n) & 1; TYPE[nocta] = k; CEN[nocta++] = v(m*g, n*g, k ? -.5f*c2 : .5f*c2);
  }
  V l0[6] = {{ap,0,0},{-ap,0,0},{0,eq,c2},{0,eq,-c2},{0,-eq,c2},{0,-eq,-c2}};
  V l1[6] = {{0,ap,0},{0,-ap,0},{eq,0,c2},{eq,0,-c2},{-eq,0,c2},{-eq,0,-c2}};
  for (int i = 0; i < 6; i++) { LIG[0][i] = l0[i]; LIG[1][i] = l1[i]; }
}
static float map(V p, int *m) {
  float d = 1e9; *m = FLOOR;
  if (scene == 1) {                        /* orbital Hall effect in a metal film */
    U(p.y+.62f, FLOOR);
    U(rbox(sub(p, v(0, -.31f, 0)), v(3.05f, .31f, 40), .07f), SLAB);
    if (p.y > .35f && !exact) { if (p.y-.1f < d) d = p.y-.1f; }
    else {
      /* current along the film */
      U(rbox(sub(p, v(0, .02f, 2.6f)), v(.2f, .05f, 5.1f), .03f), GOLD);
      float hz = p.z+2.5f, hx = fabsf(p.x);           /* flat arrowhead, tip at z = -3.7 */
      U(fmaxf(fmaxf(hz, (hx*1.2f-(hz+1.2f)*.56f)/1.324f), fabsf(p.y-.02f)-.05f), GOLD);
      /* electrons bending off to the two edges */
      for (int k = 0; k < 3; k++) {
        float z0 = 3.9f-2.6f*k; if (!exact && fabsf(p.z-z0+1.0f) > 1.9f) { float g = fabsf(p.z-z0+1.0f)-1.5f; if (g < d) d = g; continue; }
        V q = v(hx, (p.y-.03f)*1.6f, p.z-z0), c0 = v(.42f, 0, .35f);
        float e = 1e9; V pr = c0, la = c0;
        for (int i = 1; i <= 9; i++) { float s = i/9.f; V c1 = v(.42f+.92f*s*s, 0, .35f-1.75f*s+.35f*s*s); e = fminf(e, capsule(q, pr, c1, .045f)); la = pr; pr = c1; }
        V dir = norm(sub(pr, la)); e = fminf(e, roundcone(q, pr, add(pr, mul(dir, .3f)), .13f, .015f));
        U(e*.62f, p.x < 0 ? RED : BLUE);
      }
    }
    for (int i = 0; i < nobj; i++) {
      Obj *o = &obj[i]; V q = sub(p, o->c); float b = len(q)-.95f*o->s;
      if (b > .25f && !exact) { if (b < d) d = b; continue; }        /* bounding sphere */
      U(torus(q, .33f, .215f), o->kind == 1 ? RED : BLUE);
      U(arc(q, .76f, o->kind == 1 ? -1 : 1, o->a), o->kind == 1 ? DARKRED : DARKBLUE);
    }
  } else if (scene == 2) {
    /* Rutile structure (a = 1, c = 0.69, u = 0.305) seen along c, with x = [110], y = [1-10], z = c.
       Corner-sharing octahedra; those with opposite spins are turned by 90 degrees about c. */
    if (nocta == 2) U(p.y+1.62f, FLOOR);
    for (int n = 0; n < nocta; n++) {
      const int s = TYPE[n]; V q = sub(p, CEN[n]); float bound = len(q)-1.75f;
      if (bound > .3f && !exact) { if (bound < d) d = bound; continue; }
      U(len(q)-.27f, s ? BLUE : RED);
      for (int i = 0; i < 6; i++) {
        U(len(sub(q, LIG[s][i]))-.185f, WHITE);
        U(capsule(q, v(0,0,0), LIG[s][i], .04f), PALE);
      }
      for (int i = 0; i < 6; i++) for (int j = i+1; j < 6; j++)
        if (!OPP(i, j)) U(capsule(q, LIG[s][i], LIG[s][j], .009f), GOLD);
      V sp = s ? v(q.x, -q.y, q.z) : q;                      /* spin */
      U(capsule(sp, v(0, -.8f, 0), v(0, .5f, 0), .085f), s ? DARKBLUE : DARKRED);
      U(roundcone(sp, v(0, .5f, 0), v(0, .92f, 0), .2f, .018f), s ? DARKBLUE : DARKRED);
    }
  } else {
    /* Ferro-rotational order after arXiv:2505.04363: four atoms around each site turn by the same
       angle phi, which induces an electric hexadecapole xy(x^2-y^2), i.e. sin(4 theta), on the site. */
    U(p.y+.42f, FLOOR);
    const float L = 3.35f, Q = 1.5707963f, PHI = .3926991f;
    V c = v(p.x-L*roundf(p.x/L), p.y, p.z-L*roundf(p.z/L));
    U(fmaxf(fminf(fabsf(c.x), fabsf(c.z))-.022f, fabsf(c.y+.41f)-.012f), GOLD);          /* unrotated axes */
    if (!exact && fabsf(p.y) < .35f) { float bd = L/2-fmaxf(fabsf(c.x), fabsf(c.z))+.05f; if (bd < d) d = bd; }   /* do not step over the next cell */
    float th = atan2f(-c.z, c.x), rr = sqrtf(c.x*c.x+c.z*c.z);
    float e = th-PHI, n8 = roundf(e/(Q/2)), f = e-n8*Q/2;                                  /* eight lobes */
    V q = v(rr*cosf(f), c.y, rr*sinf(f));
    U(roundcone(q, v(.1f, 0, 0), v(.68f, 0, 0), .035f, .19f), ((int)n8 & 1) ? BLUE : RED);
    f = e-Q*roundf(e/Q); q = v(rr*cosf(f), c.y, rr*sinf(f));                               /* four atoms */
    U(len(sub(q, v(1.13f, 0, 0)))-.2f, WHITE);
    U(capsule(q, v(0, 0, 0), v(1.13f, 0, 0), .028f), PALE);
    const float RA = 1.46f, E1 = .27f;                                                     /* turn by phi */
    float g = th-Q*floorf((th+.45f)/Q); q = v(rr*cosf(g), c.y, rr*sinf(g));
    float k = cl(g, -.02f, E1); U(len(sub(q, v(RA*cosf(k), 0, RA*sinf(k))))-.034f, DARKBLUE);
    V tip = v(RA*cosf(E1), 0, RA*sinf(E1)); U(roundcone(q, tip, add(tip, mul(v(-sinf(E1)-.1f, 0, cosf(E1)), .28f)), .092f, .01f), DARKBLUE);
  }
  return d;
}
static float mapd(V p) { int m; return map(p, &m); }
static V normal(V p) {
  const float e = .0012f; V a = v(1,-1,-1), b = v(-1,-1,1), c = v(-1,1,-1), d = v(1,1,1);
  return norm(add(add(mul(a, mapd(add(p, mul(a, e)))), mul(b, mapd(add(p, mul(b, e))))), add(mul(c, mapd(add(p, mul(c, e)))), mul(d, mapd(add(p, mul(d, e)))))));
}
static float shadow(V o, V l, float k) {
  float r = 1, t = .02f; exact = 1;
  for (int i = 0; i < 70 && t < 9; i++) { float h = mapd(add(o, mul(l, t))); r = fminf(r, .5f+.5f*k*h/t); if (r < 0) break; t += cl(h, .015f, .4f); }
  exact = 0; r = cl(r, 0, 1); return r*r*(3-2*r);
}
static float ao(V p, V n) {
  float o = 0, s = 1; exact = 1; for (int i = 1; i <= 6; i++) { float h = .06f*i*1.35f; o += (h-mapd(add(p, mul(n, h))))*s; s *= .78f; }
  exact = 0; return cl(1-1.05f*o, 0, 1);
}
static V BG;
static V sky(V d) {                       /* studio: soft box overhead, tinted room */
  float up = .5f+.5f*d.y; V c = mix(v(.50f,.57f,.62f), v(1.02f,1.04f,1.05f), up);
  float b = cl((d.y-.55f)*4, 0, 1)*cl(1.2f-fabsf(d.x+.25f)*1.6f, 0, 1); return add(c, mul(v(1,1,1), 1.6f*b));
}
/* glassy octahedron faces in front of distance t0, blended back to front */
static V glass(V o, V d, float t0, V c, V tint[2]) {
  float ts[64]; V cs[64]; float al[64]; int n = 0; V l = norm(v(-.55f, 1.15f, .35f));
  for (int o8 = 0; o8 < nocta; o8++) for (int i = 0, s = TYPE[o8]; i < 6; i++) for (int j = i+1; j < 6; j++) for (int k = j+1; k < 6; k++) {
    if (OPP(i, j) || OPP(j, k) || OPP(i, k)) continue;
    V A = add(CEN[o8], LIG[s][i]), e1 = sub(LIG[s][j], LIG[s][i]), e2 = sub(LIG[s][k], LIG[s][i]);
    V h = cross(d, e2); float a = dot(e1, h); if (fabsf(a) < 1e-6f) continue;
    V w = sub(o, A); float u = dot(w, h)/a; if (u < 0 || u > 1) continue;
    V q = cross(w, e1); float vv = dot(d, q)/a; if (vv < 0 || u+vv > 1) continue;
    float t = dot(e2, q)/a; if (t < 0 || t > t0) continue;
    V N = norm(cross(e1, e2)); if (dot(N, sub(A, CEN[o8])) < 0) N = mul(N, -1);
    float g = 1-fabsf(dot(N, d)); if (n > 63) continue; int m = n++;
    while (m > 0 && ts[m-1] < t) { ts[m] = ts[m-1]; cs[m] = cs[m-1]; al[m] = al[m-1]; m--; }
    ts[m] = t; cs[m] = mul(tint[s], .62f+.45f*cl(.5f+.5f*dot(N, l), 0, 1)); al[m] = .11f+.22f*g*g*g;
  }
  for (int i = 0; i < n; i++) c = mix(c, cs[i], al[i]);
  return c;
}
static V trace1(V o, V d, int depth, float *hitT) {
  float t = 0; int m = 0, hit = 0;
  for (int i = 0; i < 260 && t < 40; i++) { float h = map(add(o, mul(d, t)), &m); if (h < .0006f*(1+t*.3f)) { hit = 1; break; } t += h*.92f; }
  *hitT = hit ? t : 1e9f;
  if (!hit) return depth ? sky(d) : BG;
  V p = add(o, mul(d, t)), n = normal(p), l = norm(v(-.55f, 1.15f, .35f)), a = ALB[m];
  float df = cl(dot(n, l), 0, 1), sh = df > 0 ? shadow(add(p, mul(n, .004f)), l, 5) : 0, oc = ao(p, n);
  float wrap = cl((dot(n, l)+.35f)/1.35f, 0, 1);
  V amb = mix(v(.33f,.37f,.41f), v(.62f,.63f,.65f), .5f+.5f*n.y);
  V light = add(mul(amb, oc), mul(v(1.02f,.98f,.95f), .62f*(.8f*df*sh+.2f*wrap*oc)));
  if (m == FLOOR) {                       /* floor takes shadows only and melts into the background */
    float f = cl(.36f+.64f*(.45f*oc+.55f*(df > 0 ? sh : 0)), 0, 1); f = .25f+.75f*f; 
    float fade = expf(-t*t*(scene == 3 ? .014f : .0012f)); return mix(BG, mul(BG, f), fade);
  }
  V c = had(a, light);
  V r = sub(d, mul(n, 2*dot(d, n))); float fr = powf(1-cl(-dot(d, n), 0, 1), 5);
  float gl = m == SLAB ? .05f : m == WHITE ? .05f : .045f;
  float ks = .35f*gl+(m == SLAB ? .22f : .5f)*fr;
  if (!depth) { float tt; V rc = trace1(add(p, mul(n, .01f)), r, 1, &tt); c = add(mul(c, 1-ks*.6f), mul(rc, ks*(.4f+.6f*oc))); }
  float sp = .35f*powf(cl(dot(r, l), 0, 1), 28)*sh; c = add(c, mul(v(1,1,1), .32f*sp*(m == SLAB ? .2f : 1)));
  if (!depth) { float s = scene == 2 ? 99 : scene == 1 ? 12.0f : 8.7f, f = 1-expf(-powf(fmaxf(0, t-s*.62f)/(s*.55f), 2)); c = mix(c, BG, f); }
  return c;
}
static V trace(V o, V d, int depth) {
  float t; V c = trace1(o, d, depth, &t);
  if (scene == 2 && !depth) { V tint[2] = {v(.86f, .68f, .40f), v(.42f, .62f, .76f)}; c = glass(o, d, t, c, tint); }
  return c;
}
static float lin(int c) { float x = c/255.f; return x < .04045f ? x/12.92f : powf((x+.055f)/1.055f, 2.4f); }
static V hex(int h) { return v(lin(h>>16), lin(h>>8&255), lin(h&255)); }
int main(int ac, char **av) {
  scene = atoi(av[1]); sheet = ac > 5; int W = atoi(av[2]), H = atoi(av[3]), S = atoi(av[4]);
  BG = hex(0xffffff);
  ALB[RED] = hex(0xdba047); ALB[BLUE] = hex(0x3a779f); ALB[PALE] = hex(0xd9dcde); ALB[SLAB] = hex(0xe9edef);
  ALB[DARKRED] = hex(0x8a5c1f); ALB[DARKBLUE] = hex(0x234a63); rutile(); ALB[WHITE] = hex(0xf4f6f7); ALB[GOLD] = hex(0x8c989f);
  if (getenv("DARK")) {                   /* colours for the dark version of the site */
    BG = hex(0x1c2227); ALB[RED] = hex(0xc8924a); ALB[BLUE] = hex(0x4685ab); ALB[PALE] = hex(0x7f8c94); ALB[SLAB] = hex(0x46535c);
    ALB[DARKRED] = hex(0xe9cb99); ALB[DARKBLUE] = hex(0xa9cde2); ALB[WHITE] = hex(0xb9c2c7); ALB[GOLD] = hex(0x93a1aa);
  }
  V eye, at; float fov;
  if (scene == 1) {
    eye = v(1.5f, 6.6f, 8.6f); at = v(-.36f, -.2f, .42f); fov = 2.0f;
    srand(4);
#define R01 (rand()/(float)RAND_MAX)
    for (int i = -4; i < 3; i++) {
      float z = i*1.75f+.6f;
      obj[nobj++] = (Obj){1, v(-2.18f, .5f+.15f*R01, z), 1, R01*6.28f, 0};
      obj[nobj++] = (Obj){2, v(2.18f, .5f+.15f*R01, z), 1, R01*6.28f, 0};
    }
  } else if (scene == 2) { if (sheet) { eye = v(3.4f, 2.6f, 13.5f); at = v(0, 0, 0); fov = 4.05f; } else { eye = v(1.5f, 2.0f, 7.6f); at = v(.05f, -.12f, 0); fov = 3.6f; } }
  else { eye = v(.75f, 5.4f, 4.7f); at = v(.02f, 0, -.12f); fov = 2.75f; }
  V f = norm(sub(at, eye)), r = norm(cross(f, v(0,1,0))), u = cross(r, f);
  unsigned char *im = malloc(W*H*3);
  #pragma omp parallel for schedule(dynamic, 4)
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    V c = v(0,0,0);
    for (int i = 0; i < S; i++) for (int j = 0; j < S; j++) {
      float px = (2*(x+(i+.5f)/S)-W)/H, py = -(2*(y+(j+.5f)/S)-H)/H;
      V q = trace(eye, norm(add(mul(f, fov), add(mul(r, px), mul(u, py)))), 0);
      c = add(c, v(fminf(q.x, 1), fminf(q.y, 1), fminf(q.z, 1)));
    }
    c = mul(c, 1.f/(S*S)); float k[3] = {c.x, c.y, c.z};
    for (int i = 0; i < 3; i++) { float e = k[i] <= .0031308f ? 12.92f*k[i] : 1.055f*powf(k[i], 1/2.4f)-.055f; im[(y*W+x)*3+i] = (unsigned char)(cl(e, 0, 1)*255+.5f); }
  }
  printf("P6\n%d %d\n255\n", W, H); fwrite(im, 1, W*H*3, stdout); return 0;
}
