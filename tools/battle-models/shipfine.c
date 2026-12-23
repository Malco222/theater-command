/* The arithmetic of shipfine.py that is too slow in Python: a ray caster (for the light that cannot reach a corner), a
   search for the nearest face (to carry paint wear and shade from a full mesh to a simpler one), and a mesh simplifier.
   Built by shipfine.py itself with any C compiler: cc -O3 -shared -fPIC shipfine.c -o ... -lm. Nothing here is the game's.
   All arrays belong to the caller. Points are doubles, x y z; faces are three ints. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---- a tree over triangles ------------------------------------------------------------------------------------------ */
typedef struct { float lo[3], hi[3]; int first, count, right; } Node;   /* count > 0: a leaf; else children are self+1 and right */
typedef struct { Node *nodes; int n; int *order; float *tri; int nt; } Tree;

static float tmin3(float a, float b, float c) { float m = a < b ? a : b; return m < c ? m : c; }
static float tmax3(float a, float b, float c) { float m = a > b ? a : b; return m > c ? m : c; }

static int split(Tree *t, float *mid, float *box, int first, int count) {
    int me = t->n++;
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f}, clo[3] = {1e30f, 1e30f, 1e30f}, chi[3] = {-1e30f, -1e30f, -1e30f};
    for (int i = first; i < first + count; i++) {
        int k = t->order[i];
        for (int a = 0; a < 3; a++) {
            if (box[6 * k + a] < lo[a]) lo[a] = box[6 * k + a];
            if (box[6 * k + 3 + a] > hi[a]) hi[a] = box[6 * k + 3 + a];
            if (mid[3 * k + a] < clo[a]) clo[a] = mid[3 * k + a];
            if (mid[3 * k + a] > chi[a]) chi[a] = mid[3 * k + a];
        }
    }
    for (int a = 0; a < 3; a++) { t->nodes[me].lo[a] = lo[a] - 1e-4f; t->nodes[me].hi[a] = hi[a] + 1e-4f; }
    t->nodes[me].first = first; t->nodes[me].count = count; t->nodes[me].right = -1;
    if (count <= 4) return me;
    float best = 1e30f; int bax = -1, bcut = 0;
    for (int a = 0; a < 3; a++) {
        float w = chi[a] - clo[a];
        if (w < 1e-6f) continue;
        int cnt[12] = {0}; float bl[12][3], bh[12][3];
        for (int b = 0; b < 12; b++) for (int c = 0; c < 3; c++) { bl[b][c] = 1e30f; bh[b][c] = -1e30f; }
        for (int i = first; i < first + count; i++) {
            int k = t->order[i], b = (int)((mid[3 * k + a] - clo[a]) / w * 11.999f);
            cnt[b]++;
            for (int c = 0; c < 3; c++) { if (box[6 * k + c] < bl[b][c]) bl[b][c] = box[6 * k + c]; if (box[6 * k + 3 + c] > bh[b][c]) bh[b][c] = box[6 * k + 3 + c]; }
        }
        for (int cut = 1; cut < 12; cut++) {
            float s = 0;
            for (int side = 0; side < 2; side++) {
                float l[3] = {1e30f, 1e30f, 1e30f}, h[3] = {-1e30f, -1e30f, -1e30f}; int n = 0;
                for (int b = side ? cut : 0; b < (side ? 12 : cut); b++) if (cnt[b]) { n += cnt[b]; for (int c = 0; c < 3; c++) { if (bl[b][c] < l[c]) l[c] = bl[b][c]; if (bh[b][c] > h[c]) h[c] = bh[b][c]; } }
                if (!n) { s = 1e30f; break; }
                float x = h[0] - l[0], y = h[1] - l[1], z = h[2] - l[2];
                s += n * (x * y + y * z + z * x);
            }
            if (s < best) { best = s; bax = a; bcut = cut; }
        }
    }
    int i = first, j = first + count - 1;
    if (bax >= 0) {
        float w = chi[bax] - clo[bax];
        while (i <= j) {
            int b = (int)((mid[3 * t->order[i] + bax] - clo[bax]) / w * 11.999f);
            if (b < bcut) i++; else { int s = t->order[i]; t->order[i] = t->order[j]; t->order[j] = s; j--; }
        }
    }
    int nl = i - first;
    if (nl == 0 || nl == count) nl = count / 2;
    t->nodes[me].count = 0;
    split(t, mid, box, first, nl);
    int r = split(t, mid, box, first + nl, count - nl);
    t->nodes[me].right = r;
    return me;
}

void *tree_new(int nt, const double *corners) {
    Tree *t = calloc(1, sizeof(Tree));
    t->nt = nt; t->order = malloc(sizeof(int) * (nt + 1)); t->nodes = malloc(sizeof(Node) * (2 * nt + 2)); t->tri = malloc(sizeof(float) * 9 * (nt + 1));
    float *mid = malloc(sizeof(float) * 3 * (nt + 1)), *box = malloc(sizeof(float) * 6 * (nt + 1)), *c = malloc(sizeof(float) * 9 * (nt + 1));
    for (int k = 0; k < nt; k++) {
        t->order[k] = k;
        for (int i = 0; i < 9; i++) c[9 * k + i] = (float)corners[9 * k + i];
        for (int a = 0; a < 3; a++) {
            float x = c[9 * k + a], y = c[9 * k + 3 + a], z = c[9 * k + 6 + a];
            box[6 * k + a] = tmin3(x, y, z); box[6 * k + 3 + a] = tmax3(x, y, z); mid[3 * k + a] = (box[6 * k + a] + box[6 * k + 3 + a]) * 0.5f;
        }
    }
    if (nt > 0) split(t, mid, box, 0, nt);
    for (int k = 0; k < nt; k++) memcpy(t->tri + 9 * k, c + 9 * t->order[k], sizeof(float) * 9);
    free(mid); free(box); free(c);
    return t;
}

void tree_free(void *p) { Tree *t = p; free(t->order); free(t->nodes); free(t->tri); free(t); }

/* the nearest hit along a ray, or a number past `far` */
static float cast(const Tree *t, const float *o, const float *d, float far) {
    float inv[3]; int stack[96], sp = 0; float best = far;
    if (!t->n) return far + 1.0f;
    for (int a = 0; a < 3; a++) inv[a] = 1.0f / (fabsf(d[a]) < 1e-9f ? (d[a] < 0 ? -1e-9f : 1e-9f) : d[a]);
    stack[sp++] = 0; int hit = 0;
    while (sp) {
        const Node *n = t->nodes + stack[--sp];
        float t0 = 0.0f, t1 = best;
        for (int a = 0; a < 3; a++) { float x = (n->lo[a] - o[a]) * inv[a], y = (n->hi[a] - o[a]) * inv[a]; if (x > y) { float s = x; x = y; y = s; } if (x > t0) t0 = x; if (y < t1) t1 = y; }
        if (t0 > t1) continue;
        if (n->count > 0) {
            for (int i = n->first; i < n->first + n->count; i++) {
                const float *p = t->tri + 9 * i;
                float e1[3] = {p[3] - p[0], p[4] - p[1], p[5] - p[2]}, e2[3] = {p[6] - p[0], p[7] - p[1], p[8] - p[2]};
                float h[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
                float a = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
                if (fabsf(a) < 1e-12f) continue;
                float f = 1.0f / a, s[3] = {o[0] - p[0], o[1] - p[1], o[2] - p[2]}, u = f * (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]);
                if (u < -1e-5f || u > 1.00001f) continue;
                float q[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0]}, v = f * (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]);
                if (v < -1e-5f || u + v > 1.00001f) continue;
                float r = f * (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]);
                if (r > 1e-5f && r < best) { best = r; hit = 1; }
            }
        } else {
            int l = (int)(n - t->nodes) + 1, r = n->right;
            float ld = 0, rd = 0;                                        /* (the nearer child last on the stack, so first seen) */
            for (int a = 0; a < 3; a++) { ld += ((t->nodes[l].lo[a] + t->nodes[l].hi[a])) * d[a]; rd += ((t->nodes[r].lo[a] + t->nodes[r].hi[a])) * d[a]; }
            if (ld < rd) { stack[sp++] = r; stack[sp++] = l; } else { stack[sp++] = l; stack[sp++] = r; }
        }
    }
    return hit ? best : far + 1.0f;
}

/* How shut in each point is: `rays` directions about its facing, more of them toward it; a hit counts by how near it is
   (all of it at the skin, none at `reach`). `shut` is the share of its rays that meet something within `far`: a point
   inside a solid has all of them. */
void occlude(void *tree, int n, const double *P, const double *N, int rays, const double *dirs, double reach, double far, double lift, double *occ, double *shut) {
    const Tree *t = tree;
    for (int i = 0; i < n; i++) {
        double nx = N[3 * i], ny = N[3 * i + 1], nz = N[3 * i + 2], ax = 0, ay = 0, az = 1;
        if (fabs(nz) > 0.9) { ax = 1; az = 0; }
        double t1[3] = {ny * az - nz * ay, nz * ax - nx * az, nx * ay - ny * ax}, l = sqrt(t1[0] * t1[0] + t1[1] * t1[1] + t1[2] * t1[2]);
        if (l < 1e-9) { occ[i] = 0; shut[i] = 0; continue; }
        for (int a = 0; a < 3; a++) t1[a] /= l;
        double t2[3] = {ny * t1[2] - nz * t1[1], nz * t1[0] - nx * t1[2], nx * t1[1] - ny * t1[0]};
        float o[3] = {(float)(P[3 * i] + nx * lift), (float)(P[3 * i + 1] + ny * lift), (float)(P[3 * i + 2] + nz * lift)};
        double h = 0; int in = 0;
        for (int r = 0; r < rays; r++) {
            const double *w = dirs + 3 * r;
            float d[3] = {(float)(w[0] * t1[0] + w[1] * t2[0] + w[2] * nx), (float)(w[0] * t1[1] + w[1] * t2[1] + w[2] * ny), (float)(w[0] * t1[2] + w[1] * t2[2] + w[2] * nz)};
            float dist = cast(t, o, d, (float)far);
            if (dist <= far) in++;
            if (dist < reach) h += 1.0 - dist / reach;
        }
        occ[i] = h / rays; shut[i] = (double)in / rays;
    }
}

/* ---- the nearest face ------------------------------------------------------------------------------------------------ */
static double nearest_on(const float *p, const double *q, double *uv) {     /* (Ericson's region tests; uv: weights of corners 2 and 3) */
    double a[3], ab[3], ac[3], ap[3];
    for (int i = 0; i < 3; i++) { a[i] = p[i]; ab[i] = p[3 + i] - a[i]; ac[i] = p[6 + i] - a[i]; ap[i] = q[i] - a[i]; }
#define DOT(x, y) (x[0] * y[0] + x[1] * y[1] + x[2] * y[2])
    double d1 = DOT(ab, ap), d2 = DOT(ac, ap), v = 0, w = 0;
    double bp[3], cp[3]; for (int i = 0; i < 3; i++) { bp[i] = ap[i] - ab[i]; cp[i] = ap[i] - ac[i]; }
    double d3 = DOT(ab, bp), d4 = DOT(ac, bp), d5 = DOT(ab, cp), d6 = DOT(ac, cp);
    double vc = d1 * d4 - d3 * d2, vb = d5 * d2 - d1 * d6, va = d3 * d6 - d5 * d4;
    if (d1 <= 0 && d2 <= 0) { v = 0; w = 0; }
    else if (d3 >= 0 && d4 <= d3) { v = 1; w = 0; }
    else if (vc <= 0 && d1 >= 0 && d3 <= 0) { v = d1 / (d1 - d3 + 1e-30); w = 0; }
    else if (d6 >= 0 && d5 <= d6) { v = 0; w = 1; }
    else if (vb <= 0 && d2 >= 0 && d6 <= 0) { v = 0; w = d2 / (d2 - d6 + 1e-30); }
    else if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) { w = (d4 - d3) / ((d4 - d3) + (d5 - d6) + 1e-30); v = 1 - w; }
    else { double s = va + vb + vc; if (fabs(s) < 1e-30) { v = w = 1.0 / 3; } else { v = vb / s; w = vc / s; } }
    double dd = 0; for (int i = 0; i < 3; i++) { double e = ap[i] - ab[i] * v - ac[i] * w; dd += e * e; }
    uv[0] = v; uv[1] = w;
    return dd;
}

/* For each point: the nearest face of its own group whose facing is within reach of its own (their dot over `least`). */
void nearest(void *tree, const int *group, const double *facing, int n, const double *P, const double *N, const int *G, double least, double far, int *face, double *uv) {
    const Tree *t = tree;
    for (int i = 0; i < n; i++) {
        const double *q = P + 3 * i; double best = far * far, buv[2] = {0, 0}; int bf = -1, stack[96], sp = 0;
        if (t->n) stack[sp++] = 0;
        while (sp) {
            const Node *nd = t->nodes + stack[--sp];
            double dd = 0; for (int a = 0; a < 3; a++) { double e = q[a] < nd->lo[a] ? nd->lo[a] - q[a] : q[a] > nd->hi[a] ? q[a] - nd->hi[a] : 0; dd += e * e; }
            if (dd >= best) continue;
            if (nd->count > 0) {
                for (int j = nd->first; j < nd->first + nd->count; j++) {
                    int k = t->order[j];
                    if (group[k] != G[i]) continue;
                    if (facing[3 * k] * N[3 * i] + facing[3 * k + 1] * N[3 * i + 1] + facing[3 * k + 2] * N[3 * i + 2] < least) continue;
                    double w[2], e = nearest_on(t->tri + 9 * j, q, w);
                    if (e < best) { best = e; bf = k; buv[0] = w[0]; buv[1] = w[1]; }
                }
            } else {
                int l = (int)(nd - t->nodes) + 1, r = nd->right; double dl = 0, dr = 0;
                for (int a = 0; a < 3; a++) { double e = (t->nodes[l].lo[a] + t->nodes[l].hi[a]) * 0.5 - q[a]; dl += e * e; e = (t->nodes[r].lo[a] + t->nodes[r].hi[a]) * 0.5 - q[a]; dr += e * e; }
                if (dl < dr) { stack[sp++] = r; stack[sp++] = l; } else { stack[sp++] = l; stack[sp++] = r; }
            }
        }
        face[i] = bf; uv[2 * i] = buv[0]; uv[2 * i + 1] = buv[1];
    }
}

/* ---- the simplifier: edges fold up, cheapest first (quadric error, Garland and Heckbert 1997) -------------------------- */
typedef struct { double q[10], w; } Quad;
typedef struct { double cost; int a, b, va, vb; } Edge;

static void plane(Quad *Q, double a, double b, double c, double d, double w) {
    double p[4] = {a, b, c, d}; int k = 0;
    for (int i = 0; i < 4; i++) for (int j = i; j < 4; j++) Q->q[k++] += w * p[i] * p[j];
}
static double err(const Quad *Q, const double *p) {
    const double *q = Q->q; double x = p[0], y = p[1], z = p[2];
    double e = q[0] * x * x + 2 * q[1] * x * y + 2 * q[2] * x * z + 2 * q[3] * x + q[4] * y * y + 2 * q[5] * y * z + 2 * q[6] * y + q[7] * z * z + 2 * q[8] * z + q[9];
    return e < 0 ? 0 : e;
}

typedef struct {
    int nv, nt; double *P; int *T; const int *label; const int *lock; Quad *Q; int *stamp; char *deadf;
    int **ring; int *nr, *cr; double *N0; Edge *heap; int nh, ch; int *mark; int tick;
} Mesh;

static void push(Mesh *m, Edge e) {
    if (m->nh == m->ch) { m->ch = m->ch * 2 + 64; m->heap = realloc(m->heap, sizeof(Edge) * m->ch); }
    int i = m->nh++;
    while (i > 0) { int p = (i - 1) / 2; if (m->heap[p].cost <= e.cost) break; m->heap[i] = m->heap[p]; i = p; }
    m->heap[i] = e;
}
static Edge pop(Mesh *m) {
    Edge top = m->heap[0], e = m->heap[--m->nh]; int i = 0;
    for (;;) { int c = 2 * i + 1; if (c >= m->nh) break; if (c + 1 < m->nh && m->heap[c + 1].cost < m->heap[c].cost) c++; if (m->heap[c].cost >= e.cost) break; m->heap[i] = m->heap[c]; i = c; }
    if (m->nh) m->heap[i] = e;
    return top;
}
static void facing_of(const double *a, const double *b, const double *c, double *n) {
    double u[3], v[3]; for (int i = 0; i < 3; i++) { u[i] = b[i] - a[i]; v[i] = c[i] - a[i]; }
    n[0] = u[1] * v[2] - u[2] * v[1]; n[1] = u[2] * v[0] - u[0] * v[2]; n[2] = u[0] * v[1] - u[1] * v[0];
}
static void add_ring(Mesh *m, int v, int f) {
    if (m->nr[v] == m->cr[v]) { m->cr[v] = m->cr[v] * 2 + 6; m->ring[v] = realloc(m->ring[v], sizeof(int) * m->cr[v]); }
    m->ring[v][m->nr[v]++] = f;
}

/* where the edge a-b would fold to, and what that costs */
static double fold(Mesh *m, int a, int b, double *p) {
    Quad Q; for (int i = 0; i < 10; i++) Q.q[i] = m->Q[a].q[i] + m->Q[b].q[i];
    const double *A = m->P + 3 * a, *B = m->P + 3 * b;
    if (m->lock[a]) { memcpy(p, A, 24); return err(&Q, p); }
    if (m->lock[b]) { memcpy(p, B, 24); return err(&Q, p); }
    double best = 1e300, c[3];
    const double *q = Q.q;
    double M[3][3] = {{q[0], q[1], q[2]}, {q[1], q[4], q[5]}, {q[2], q[5], q[7]}}, r[3] = {-q[3], -q[6], -q[8]};
    double tr = q[0] + q[4] + q[7], len = 0, mid[3];
    for (int i = 0; i < 3; i++) { mid[i] = (A[i] + B[i]) * 0.5; len += (A[i] - B[i]) * (A[i] - B[i]); }
    len = sqrt(len);
    double det = M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1]) - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0]) + M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0]);
    if (fabs(det) > 1e-5 * tr * tr * tr) {
        for (int k = 0; k < 3; k++) {
            double S[3][3]; memcpy(S, M, sizeof S); for (int i = 0; i < 3; i++) S[i][k] = r[i];
            c[k] = (S[0][0] * (S[1][1] * S[2][2] - S[1][2] * S[2][1]) - S[0][1] * (S[1][0] * S[2][2] - S[1][2] * S[2][0]) + S[0][2] * (S[1][0] * S[2][1] - S[1][1] * S[2][0])) / det;
        }
        double off = 0; for (int i = 0; i < 3; i++) off += (c[i] - mid[i]) * (c[i] - mid[i]);
        if (sqrt(off) < len * 1.0) { best = err(&Q, c); memcpy(p, c, 24); }
    }
    const double *t[3] = {A, B, mid};
    for (int k = 0; k < 3; k++) { double e = err(&Q, t[k]); if (e < best - 1e-15) { best = e; memcpy(p, t[k], 24); } }
    return best;
}
static void offer(Mesh *m, int a, int b) {
    if (m->lock[a] && m->lock[b]) return;
    double p[3]; double c = fold(m, a, b, p), l = 0;
    for (int i = 0; i < 3; i++) { double d = m->P[3 * a + i] - m->P[3 * b + i]; l += d * d; }
    Edge e = {c + 1e-9 * l, a, b, m->stamp[a], m->stamp[b]};                       /* (of edges that cost nothing, the shortest first) */
    push(m, e);
}
static int has(const Mesh *m, int f, int v) { return m->T[3 * f] == v || m->T[3 * f + 1] == v || m->T[3 * f + 2] == v; }

/* would any face about v (but those that go) turn over, or go to a sliver, with v at p? */
static int turns(Mesh *m, int v, int other, const double *p) {
    for (int k = 0; k < m->nr[v]; k++) {
        int f = m->ring[v][k]; if (m->deadf[f] || has(m, f, other)) continue;
        const double *c[3]; double was[3], now[3];
        for (int i = 0; i < 3; i++) c[i] = m->P + 3 * m->T[3 * f + i];
        facing_of(c[0], c[1], c[2], was);
        for (int i = 0; i < 3; i++) if (m->T[3 * f + i] == v) c[i] = p;
        facing_of(c[0], c[1], c[2], now);
        double a = sqrt(DOT(was, was)), b = sqrt(DOT(now, now)); const double *n0 = m->N0 + 3 * f;
        if (b < 1e-10) return 1;
        if (a > 1e-10 && DOT(was, now) < 0.35 * a * b) return 1;
        if (DOT(n0, now) < 0.25 * b) return 1;
        double e = 0; for (int i = 0; i < 3; i++) { const double *x = c[i], *y = c[(i + 1) % 3]; double l = 0; for (int j = 0; j < 3; j++) l += (x[j] - y[j]) * (x[j] - y[j]); if (l > e) e = l; }
        if (b < 0.004 * e && b < 0.5 * a) return 1;
    }
    return 0;
}

/* Folds edges until `target` faces are left or the next fold would cost more than `worst` metres (root mean square of the
   distance to the planes it stood in for). `label`: the paint of each face; the line where two paints meet, and an open
   edge, are held by planes of their own across them. Points and faces are changed in place; `alive` says which faces
   are left. Returns how many. */
int simplify(int nv, double *P, int nt, int *T, const int *label, const int *lock_in, int target, double worst, double seam, double border, int *alive) {
    Mesh M, *m = &M; memset(m, 0, sizeof M);
    int *lock = malloc(sizeof(int) * nv); memcpy(lock, lock_in, sizeof(int) * nv);
    m->nv = nv; m->nt = nt; m->P = P; m->T = T; m->label = label; m->lock = lock;
    m->Q = calloc(nv, sizeof(Quad)); m->stamp = calloc(nv, sizeof(int)); m->deadf = calloc(nt, 1);
    m->ring = calloc(nv, sizeof(int *)); m->nr = calloc(nv, sizeof(int)); m->cr = calloc(nv, sizeof(int)); m->N0 = calloc(nt * 3, sizeof(double)); m->mark = calloc(nv, sizeof(int));
    int left = 0;
    for (int f = 0; f < nt; f++) {
        int *t = T + 3 * f; double *n = m->N0 + 3 * f;
        if (t[0] == t[1] || t[1] == t[2] || t[0] == t[2]) { m->deadf[f] = 1; continue; }
        facing_of(P + 3 * t[0], P + 3 * t[1], P + 3 * t[2], n);
        double a = sqrt(DOT(n, n)); left++;
        for (int i = 0; i < 3; i++) add_ring(m, t[i], f);
        if (a < 1e-12) continue;
        for (int i = 0; i < 3; i++) n[i] /= a;
        double d = -DOT(n, (P + 3 * t[0]));
        for (int i = 0; i < 3; i++) { plane(m->Q + t[i], n[0], n[1], n[2], d, a / 6.0); m->Q[t[i]].w += a / 6.0; }
    }
    /* the edges: once each; the open ones and the paint lines hold their place; one shared by three faces does not move */
    for (int v = 0; v < nv; v++) for (int k = 0; k < m->nr[v]; k++) {
        int f = m->ring[v][k];
        for (int i = 0; i < 3; i++) {
            int a = T[3 * f + i], b = T[3 * f + (i + 1) % 3];
            if (a != v && b != v) continue;
            int o = a == v ? b : a; if (o < v) continue;
            int faces[8], n = 0;
            for (int j = 0; j < m->nr[v]; j++) if (has(m, m->ring[v][j], o)) { if (n < 8) faces[n] = m->ring[v][j]; n++; }
            if (faces[0] != f) continue;                                             /* (seen once, from its first face) */
            if (n > 2) { lock[v] = lock[o] = 1; continue; }
            double w = n == 1 ? border : (label[faces[0]] != label[faces[1]] ? seam : 0.0);
            if (w > 0) for (int j = 0; j < n; j++) {
                const double *fn = m->N0 + 3 * faces[j]; double e[3], c[3], l = 0;
                for (int x = 0; x < 3; x++) { e[x] = P[3 * o + x] - P[3 * v + x]; l += e[x] * e[x]; }
                c[0] = e[1] * fn[2] - e[2] * fn[1]; c[1] = e[2] * fn[0] - e[0] * fn[2]; c[2] = e[0] * fn[1] - e[1] * fn[0];
                double cl = sqrt(DOT(c, c)); if (cl < 1e-12) continue;
                for (int x = 0; x < 3; x++) c[x] /= cl;
                double d = -DOT(c, (P + 3 * v));
                plane(m->Q + v, c[0], c[1], c[2], d, w * l); plane(m->Q + o, c[0], c[1], c[2], d, w * l);
            }
        }
    }
    for (int f = 0; f < nt; f++) if (!m->deadf[f]) for (int i = 0; i < 3; i++) {
        int a = T[3 * f + i], b = T[3 * f + (i + 1) % 3];
        if (a < b) offer(m, a, b);
        else { int two = 0; for (int j = 0; j < m->nr[a]; j++) if (has(m, m->ring[a][j], b)) two++; if (two == 1) offer(m, b, a); }
    }
    while (left > target && m->nh) {
        Edge e = pop(m); int a = e.a, b = e.b;
        if (m->stamp[a] != e.va || m->stamp[b] != e.vb || !m->nr[a] || !m->nr[b]) continue;
        double p[3], c = fold(m, a, b, p), w = m->Q[a].w + m->Q[b].w;
        if (sqrt(c / (w + 1e-12)) > worst) continue;
        /* (the two points may share only the points opposite the faces that go: else the skin would pinch) */
        int shared = 0, common = 0; m->tick++;
        for (int k = 0; k < m->nr[a]; k++) { int f = m->ring[a][k]; if (has(m, f, b)) shared++; for (int i = 0; i < 3; i++) m->mark[T[3 * f + i]] = m->tick; }
        for (int k = 0; k < m->nr[b]; k++) { int f = m->ring[b][k]; for (int i = 0; i < 3; i++) { int v = T[3 * f + i]; if (v != a && v != b && m->mark[v] == m->tick) { common++; m->mark[v] = 0; } } }
        if (shared == 0 || common > shared) continue;
        if (m->nr[a] + m->nr[b] - 2 * shared < 2) continue;                          /* (nothing folds away altogether) */
        if (turns(m, a, b, p) || turns(m, b, a, p)) continue;
        memcpy(P + 3 * a, p, 24);
        for (int i = 0; i < 10; i++) m->Q[a].q[i] += m->Q[b].q[i];
        m->Q[a].w = w; if (lock[b]) lock[a] = 1;
        int n = 0;
        for (int k = 0; k < m->nr[a]; k++) { int f = m->ring[a][k]; if (has(m, f, b)) { m->deadf[f] = 1; left--; } else m->ring[a][n++] = f; }
        m->nr[a] = n;
        for (int k = 0; k < m->nr[b]; k++) { int f = m->ring[b][k]; if (m->deadf[f]) continue; for (int i = 0; i < 3; i++) if (T[3 * f + i] == b) T[3 * f + i] = a; add_ring(m, a, f); }
        m->nr[b] = 0; m->stamp[a]++; m->stamp[b]++; m->tick++;
        for (int k = 0; k < m->nr[a]; k++) {
            int f = m->ring[a][k];
            for (int i = 0; i < 3; i++) {
                int v = T[3 * f + i]; if (v == a || m->mark[v] == m->tick) continue;
                m->mark[v] = m->tick; int j = 0;
                for (int q = 0; q < m->nr[v]; q++) if (!m->deadf[m->ring[v][q]]) m->ring[v][j++] = m->ring[v][q];
                m->nr[v] = j; offer(m, a, v);
            }
        }
    }
    for (int f = 0; f < nt; f++) alive[f] = !m->deadf[f];
    for (int v = 0; v < nv; v++) free(m->ring[v]);
    free(m->Q); free(m->stamp); free(m->deadf); free(m->ring); free(m->nr); free(m->cr); free(m->N0); free(m->heap); free(m->mark); free(lock);
    return left;
}
