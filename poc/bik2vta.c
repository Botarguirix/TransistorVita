// Prueba 3 (PC): convierte un .bik de TU copia a imagenes DXT5+LZ4 sueltas. Usa el binkw.dll del propio juego.
// Uso: bik2vta <binkw.dll> <entrada.bik> <salida.vta | -> <ancho%> [captura.raw numero]
// Salida: 'VTA1', ancho, alto, n; n+1 posiciones (desde el principio); bloques LZ4.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef uint32_t u32; typedef uint8_t u8;
typedef struct { u32 w, h, n, act; } *BK;

static u32 c565(int r, int g, int b) { return ((r * 31 + 127) / 255) << 11 | ((g * 63 + 127) / 255) << 5 | ((b * 31 + 127) / 255); }
static void exp565(u32 c, int* o) { o[0] = (c >> 11) * 255 / 31; o[1] = ((c >> 5) & 63) * 255 / 63; o[2] = (c & 31) * 255 / 31; }
static void dxt5(const u8 p[16][4], u8* o) {
    memset(o, 0, 16);
    int a0 = 0, a1 = 255, lo[3] = {255, 255, 255}, hi[3] = {0, 0, 0}, vis = 0;
    for (int i = 0; i < 16; i++) {
        if (p[i][3] > a0) a0 = p[i][3];
        if (p[i][3] < a1) a1 = p[i][3];
        if (p[i][3] > 2) { vis = 1; for (int k = 0; k < 3; k++) { if (p[i][k] < lo[k]) lo[k] = p[i][k]; if (p[i][k] > hi[k]) hi[k] = p[i][k]; } }
    }
    if (!vis) return;
    o[0] = a0; o[1] = a1;
    if (a0 > a1) {
        uint64_t bits = 0;
        for (int i = 0; i < 16; i++) {
            int q = ((p[i][3] - a1) * 7 + (a0 - a1) / 2) / (a0 - a1);      // 7 = a0, 0 = a1
            bits |= (uint64_t)(q == 7 ? 0 : q == 0 ? 1 : 8 - q) << (3 * i);
        }
        memcpy(o + 2, &bits, 6);
    }
    // diagonal segun la covarianza con el verde
    int cr = 0, cb = 0, mr = (lo[0] + hi[0]) / 2, mg = (lo[1] + hi[1]) / 2, mb = (lo[2] + hi[2]) / 2;
    for (int i = 0; i < 16; i++) if (p[i][3] > 2) { cr += (p[i][0] - mr) * (p[i][1] - mg); cb += (p[i][2] - mb) * (p[i][1] - mg); }
    if (cr < 0) { int t = lo[0]; lo[0] = hi[0]; hi[0] = t; }
    if (cb < 0) { int t = lo[2]; lo[2] = hi[2]; hi[2] = t; }
    u32 c0 = c565(hi[0], hi[1], hi[2]), c1 = c565(lo[0], lo[1], lo[2]);
    if (c0 < c1) { u32 t = c0; c0 = c1; c1 = t; }
    int e[4][3]; exp565(c0, e[0]); exp565(c1, e[1]);
    for (int k = 0; k < 3; k++) { e[2][k] = (2 * e[0][k] + e[1][k]) / 3; e[3][k] = (e[0][k] + 2 * e[1][k]) / 3; }
    u32 idx = 0;
    if (c0 != c1) for (int i = 0; i < 16; i++) {
        int mejor = 1 << 30, m = 0;
        if (p[i][3] > 2) for (int j = 0; j < 4; j++) {
            int d = 0; for (int k = 0; k < 3; k++) d += (p[i][k] - e[j][k]) * (p[i][k] - e[j][k]);
            if (d < mejor) { mejor = d; m = j; }
        }
        idx |= (u32)m << (2 * i);
    }
    o[8] = c0; o[9] = c0 >> 8; o[10] = c1; o[11] = c1 >> 8; memcpy(o + 12, &idx, 4);
}

static int cab[65536], cad[1 << 22];
static u8* largo(u8* o, int n) { while (n >= 255) { *o++ = 255; n -= 255; } *o++ = n; return o; }
static int lz4(const u8* s, int n, u8* o0) {
    u8* o = o0; int i = 0, anc = 0; memset(cab, -1, sizeof cab);
#define HH(q) ((u32)(*(const u32*)(s + (q)) * 2654435761u) >> 16)
    while (i < n - 12) {
        int ml = 0, mp = 0, v = 24;
        for (int c = cab[HH(i)]; c >= 0 && i - c < 65536 && v--; c = cad[c]) {
            int l = 0; while (i + l < n - 5 && s[c + l] == s[i + l]) l++;
            if (l > ml) { ml = l; mp = c; }
        }
        int paso = ml >= 4 ? ml : 1;
        if (ml >= 4) {
            int lit = i - anc; u8* tk = o++;
            *tk = (lit < 15 ? lit : 15) << 4; if (lit >= 15) o = largo(o, lit - 15);
            memcpy(o, s + anc, lit); o += lit;
            int d = i - mp; *o++ = d; *o++ = d >> 8;
            *tk |= ml - 4 < 15 ? ml - 4 : 15; if (ml - 4 >= 15) o = largo(o, ml - 19);
        }
        for (int k = 0; k < paso; k++, i++) if (i < n - 4) { u32 h = HH(i); cad[i] = cab[h]; cab[h] = i; }
        if (ml >= 4) anc = i;
    }
    int lit = n - anc; *o++ = (lit < 15 ? lit : 15) << 4; if (lit >= 15) o = largo(o, lit - 15);
    memcpy(o, s + anc, lit); return (int)(o + lit - o0);
}

int main(int c, char** v) {
    if (c < 5) return 2;
    HMODULE m = LoadLibraryA(v[1]); if (!m) { printf("dll %lu\n", GetLastError()); return 1; }
    BK (WINAPI *abre)(const char*, u32) = (void*)GetProcAddress(m, "BinkOpen");
    int (WINAPI *haz)(BK) = (void*)GetProcAddress(m, "BinkDoFrame");
    int (WINAPI *copia)(BK, void*, int, u32, u32, u32, u32) = (void*)GetProcAddress(m, "BinkCopyToBuffer");
    void (WINAPI *sig)(BK) = (void*)GetProcAddress(m, "BinkNextFrame");
    BK b = abre(v[2], 0x100000 | 0x80000); if (!b) { printf("no abre %s\n", v[2]); return 1; }
    int W = b->w, H = b->h, N = b->n, pct = atoi(v[4]);
    int w = (W * pct / 100 + 3) & ~3, h = (H * pct / 100 + 3) & ~3, raw = (w / 4) * (h / 4) * 16;
    u8 *rgba = malloc(W * H * 4), *red = malloc(w * h * 4), *dx = malloc(raw), *lz = malloc(raw * 2 + 1024);
    u32* pos = calloc(N + 1, 4); pos[0] = 16 + 4 * (N + 1);
    FILE* f = strcmp(v[3], "-") ? fopen(v[3], "wb") : NULL;
    if (f) fseek(f, pos[0], SEEK_SET);
    u32 marcas = 0; FILE* fb = fopen(v[2], "rb"); fseek(fb, 36, SEEK_SET); fread(&marcas, 4, 1, fb); fclose(fb);
    int maxb = 0;
    for (int n = 0; n < N; n++) {
        haz(b); copia(b, rgba, W * 4, H, 0, 0, 6);
        if (!(marcas & 0x100000)) for (int i = 0; i < W * H; i++) rgba[i * 4 + 3] = 255;   // sin canal alfa
        if (c > 6 && n == atoi(v[6])) { FILE* q = fopen(v[5], "wb"); fwrite(rgba, 4, W * H, q); fclose(q); }
        // reduccion por area, color ponderado por alfa
        if (w == W && h == H) memcpy(red, rgba, w * h * 4);
        else for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int x0 = x * W / w, x1 = ((x + 1) * W + w - 1) / w, y0 = y * H / h, y1 = ((y + 1) * H + h - 1) / h;
            u32 s[4] = {0}, k = 0;
            for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) {
                u8* q = rgba + (yy * W + xx) * 4; for (int j = 0; j < 3; j++) s[j] += q[j] * q[3]; s[3] += q[3]; k++; }
            u8* o = red + (y * w + x) * 4; for (int j = 0; j < 3; j++) o[j] = s[3] ? s[j] / s[3] : 0; o[3] = s[3] / k;
        }
        u8* d = dx;
        for (int y = 0; y < h; y += 4) for (int x = 0; x < w; x += 4, d += 16) {
            u8 p[16][4]; for (int j = 0; j < 4; j++) memcpy(p[j * 4], red + ((y + j) * w + x) * 4, 16);
            dxt5((const u8(*)[4])p, d);
        }
        int t = lz4(dx, raw, lz); if (t > maxb) maxb = t;
        if (f) fwrite(lz, 1, t, f);
        pos[n + 1] = pos[n] + t;
        if (n + 1 < N) sig(b);
    }
    if (f) { u32 cb[4] = {0x31415456, w, h, N}; rewind(f); fwrite(cb, 4, 4, f); fwrite(pos, 4, N + 1, f); fclose(f); }
    printf("%s\t%dx%d\t%d\t%.1f MB\t%.1f KB/img\tmax %.1f KB\tDXT5 %.1f KB\n", strrchr(v[2], '/') ? strrchr(v[2], '/') + 1 : v[2], w, h, N, pos[N] / 1048576.0, (pos[N] - pos[0]) / 1024.0 / N, maxb / 1024.0, raw / 1024.0);
    return 0;
}
