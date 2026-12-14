// Prueba 4: descodificar y mezclar el audio original (Vorbis) en la Vita sin FMOD.
// Lee ux0:data/transistor_poc/*.ogg (hechos con sacar_audio.py). Suena por los altavoces unos 80 s.
#include <vorbis/vorbisfile.h>
#include <psp2/power.h>
#include <psp2/audioout.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

#ifndef ESCENA
int _newlib_heap_size_user = 96 * 1024 * 1024;
#endif
#define DIR "ux0:data/transistor_poc/"
#define T() sceKernelGetProcessTimeWide()
#define GR 1024           // muestras por bloque de salida (21,3 ms)
#define AN 8192           // anillo por pista
static void anota(const char* f, ...) {
    FILE* o = fopen(DIR "resultado_audio.txt", "a"); if (!o) return;
    va_list a; va_start(a, f); vfprintf(o, f, a); va_end(a); fclose(o);
}
// archivo entero en memoria o leido de la tarjeta
typedef struct { uint8_t* d; long n, p; SceUID fd; uint8_t c[65536]; long c0, c1; } Fu;
static size_t fle(void* b, size_t s, size_t k, void* x) {
    Fu* f = x; long q = s * k, h = 0; if (q > f->n - f->p) q = f->n - f->p;
    if (f->d) { memcpy(b, f->d + f->p, q); f->p += q; return q / s; }
    while (h < q) {
        if (f->p < f->c0 || f->p >= f->c1) { int r = sceIoPread(f->fd, f->c, sizeof f->c, f->p); if (r <= 0) break; f->c0 = f->p; f->c1 = f->p + r; }
        long m = f->c1 - f->p; if (m > q - h) m = q - h;
        memcpy((uint8_t*)b + h, f->c + f->p - f->c0, m); h += m; f->p += m;
    }
    return h / s;
}
static int fse(void* x, ogg_int64_t o, int w) { Fu* f = x; long p = w == SEEK_SET ? o : w == SEEK_CUR ? f->p + o : f->n + o; if (p < 0 || p > f->n) return -1; f->p = p; return 0; }
static long fte(void* x) { return ((Fu*)x)->p; }
typedef struct { Fu fu; OggVorbis_File vf; int ch, hz; float an[AN][2]; volatile uint32_t esc, lei; volatile int fin; } Pista;
static int abre(Pista* p, const char* nom, int ram) {
    char r[128]; snprintf(r, sizeof r, DIR "%s.ogg", nom); memset(p, 0, sizeof *p);
    p->fu.fd = sceIoOpen(r, SCE_O_RDONLY, 0); if (p->fu.fd < 0) { anota("no esta %s\n", r); return 0; }
    p->fu.n = sceIoLseek(p->fu.fd, 0, SCE_SEEK_END);
    if (ram) { p->fu.d = malloc(p->fu.n); if (!p->fu.d || sceIoPread(p->fu.fd, p->fu.d, p->fu.n, 0) != p->fu.n) { anota("no cabe %s\n", nom); return 0; } }
    ov_callbacks cb = {fle, fse, NULL, fte};
    int e = ov_open_callbacks(&p->fu, &p->vf, NULL, 0, cb); if (e) { anota("%s: ov_open %d\n", nom, e); return 0; }
    p->ch = ov_info(&p->vf, -1)->channels; p->hz = ov_info(&p->vf, -1)->rate; return 1;
}
static void cierra(Pista* p) { ov_clear(&p->vf); free(p->fu.d); sceIoClose(p->fu.fd); }

#define NP 8
static Pista* pi[NP]; static int npi, nvoz, conBiq; static volatile int salir, cargaTarjeta;
static uint64_t usDec, usMez, peorMez; static uint32_t cortes, bloques; static uint64_t leidoCarga;
static int16_t* sfx; static int nsfx;

static int hiloDec(SceSize a, void* x) {
    while (!salir) {
        int hizo = 0;
        for (int k = 0; k < npi; k++) {
            Pista* p = pi[k];
            while (!salir && AN - (p->esc - p->lei) >= 1024) {
                float** pcm; int bs; uint64_t t = T();
                long n = ov_read_float(&p->vf, &pcm, 1024, &bs);
                if (n <= 0) { if (n == 0) ov_pcm_seek(&p->vf, 0); else anota("error vorbis %ld\n", n); usDec += T() - t; if (n < 0) break; continue; }
                for (long i = 0; i < n; i++) { uint32_t q = (p->esc + i) % AN; p->an[q][0] = pcm[0][i]; p->an[q][1] = pcm[p->ch > 1][i]; }
                __sync_synchronize(); p->esc += n; usDec += T() - t; hizo = 1;
                break;   // por turnos
            }
        }
        if (!hizo) sceKernelDelayThread(2000);
    }
    return 0;
}
static int hiloSal(SceSize a, void* x) {
    static float m[GR][2]; static int16_t out[2][GR][2]; static float pos[64]; static float st[NP][2][2]; static double fr[NP]; int b = 0;
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, GR, 48000, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0) { anota("puerto de audio %x\n", port); return 0; }
    for (int k = 0; k < 64; k++) pos[k] = k * 997;
    memset(st, 0, sizeof st); memset(fr, 0, sizeof fr);
    while (!salir) {
        uint64_t t = T(); memset(m, 0, sizeof m);
        for (int k = 0; k < npi; k++) {
            Pista* p = pi[k]; float g = 0.7f / (npi > 2 ? 2 : npi), al = 0.35f; double paso = p->hz / 48000.0;
            uint32_t hay = p->esc - p->lei, nec = (uint32_t)(fr[k] + GR * paso) + 2;
            __sync_synchronize();
            if (hay < nec) { cortes++; continue; }
            float s0 = st[k][0][0], s1 = st[k][1][0]; float u = fr[k]; uint32_t r = p->lei;
            for (int i = 0; i < GR; i++) {
                float l = p->an[r % AN][0], d = p->an[r % AN][1];
                if (p->hz != 48000) { l += (p->an[(r + 1) % AN][0] - l) * u; d += (p->an[(r + 1) % AN][1] - d) * u; u += paso; while (u >= 1) { u -= 1; r++; } }
                else r++;
                if (conBiq) { s0 += al * (l - s0); s1 += al * (d - s1); l = s0; d = s1; }   // filtro paso bajo por pista
                m[i][0] += l * g; m[i][1] += d * g;
            }
            st[k][0][0] = s0; st[k][1][0] = s1; fr[k] = u; p->lei = r;
        }
        for (int k = 0; k < nvoz; k++) {          // efectos: PCM mono 16 bits con tono y posicion
            float q = pos[k], paso = 0.9f + 0.013f * k, gl = 0.02f * (k & 1 ? 0.3f : 1) / 32768, gr = 0.02f * (k & 1 ? 1 : 0.3f) / 32768;
            for (int i = 0; i < GR; i++) { int j = (int)q; float s = sfx[j] + (sfx[j + 1] - sfx[j]) * (q - j); m[i][0] += s * gl; m[i][1] += s * gr; q += paso; if (q >= nsfx - 2) q = 0; }
            pos[k] = q;
        }
        for (int i = 0; i < GR; i++) for (int c = 0; c < 2; c++) { float s = m[i][c] * 32767; out[b][i][c] = s > 32767 ? 32767 : s < -32768 ? -32768 : (int16_t)s; }
        t = T() - t; usMez += t; if (t > peorMez) peorMez = t; bloques++;
        sceAudioOutOutput(port, out[b]); b ^= 1;
    }
    sceAudioOutOutput(port, NULL); sceAudioOutReleasePort(port); return 0;
}
static int hiloCarga(SceSize a, void* x) {   // imita la lectura de animaciones
    static uint8_t buf[131072]; SceUID f = sceIoOpen(DIR "FlusherAttack_75.vta", SCE_O_RDONLY, 0); uint32_t k = 1;
    if (f < 0) { anota("sin archivo para cargar la tarjeta\n"); return 0; }
    while (!salir) { k = k * 1103515245u + 12345; int r = sceIoPread(f, buf, sizeof buf, (k % 200) * 131072); if (r > 0) leidoCarga += r; }
    sceIoClose(f); return 0;
}

static void coste(const char* nom) {
    Pista* p = malloc(sizeof *p); uint64_t t = T();
    if (!abre(p, nom, 1)) { free(p); return; }
    double ab = (T() - t) / 1000.0;
    static int cl = 0; ov_pcm_seek(&p->vf, 0);
    long n = 0; double e = 0; uint64_t t0 = T(), peor = 0;
    while (n < 48000 * 20) { float** pcm; uint64_t u = T(); long k = ov_read_float(&p->vf, &pcm, 1024, &cl); u = T() - u; if (u > peor) peor = u; if (k <= 0) break; e += pcm[0][0] * pcm[0][0]; n += k; }
    double seg = (T() - t0) / 1e6, dur = (double)n / p->hz;
    // abrir otra vez, ya en memoria: coste de arrancar una voz
    Fu g = p->fu; g.p = 0; OggVorbis_File v2; ov_callbacks cb = {fle, fse, NULL, fte}; t = T();
    Fu* gp = malloc(sizeof g); *gp = g; int r = ov_open_callbacks(gp, &v2, NULL, 0, cb); double ab2 = (T() - t) / 1000.0; if (!r) ov_clear(&v2); free(gp);
    t = T(); ov_pcm_seek(&p->vf, n / 2); double sk = (T() - t) / 1000.0;
    anota("%s %d canales %d Hz: %.2f %% de un nucleo (%.1f s de audio), peor bloque %.2f ms, abrir con lectura %.1f ms, abrir ya en memoria %.2f ms, saltar %.2f ms, energia %.4f\n", nom, p->ch, p->hz, 100 * seg / dur, dur, peor / 1000.0, ab, ab2, sk, e);
    cierra(p); free(p);
}
static void suena(const char* titulo, const char** nom, int n, int voces, int filtro, int ram, int carga, int seg) {
    npi = 0; for (int k = 0; k < n; k++) { pi[k] = malloc(sizeof(Pista)); if (!pi[k] || !abre(pi[k], nom[k], ram)) return; npi++; }
    nvoz = voces; conBiq = filtro; salir = 0; usDec = usMez = peorMez = leidoCarga = 0; cortes = bloques = 0;
    SceUID h1 = sceKernelCreateThread("dec", hiloDec, 0x10000100 - 10, 0x20000, 0, SCE_KERNEL_CPU_MASK_USER_2, NULL);
    SceUID h2 = sceKernelCreateThread("sal", hiloSal, 0x10000100 - 20, 0x20000, 0, SCE_KERNEL_CPU_MASK_USER_2, NULL);
    SceUID h3 = carga ? sceKernelCreateThread("carga", hiloCarga, 0x10000100, 0x10000, 0, SCE_KERNEL_CPU_MASK_USER_1, NULL) : -1;
    sceKernelStartThread(h1, 0, NULL); sceKernelDelayThread(800000); sceKernelStartThread(h2, 0, NULL); if (carga) sceKernelStartThread(h3, 0, NULL);
    usDec = 0; uint64_t t0 = T(); sceKernelDelayThread(seg * 1000000); double d = (T() - t0);
    uint64_t dc = usDec, mz = usMez; uint32_t bl = bloques, ct = cortes; uint64_t lc = leidoCarga;
    salir = 1; sceKernelWaitThreadEnd(h1, NULL, NULL); sceKernelWaitThreadEnd(h2, NULL, NULL); if (carga) sceKernelWaitThreadEnd(h3, NULL, NULL);
    anota("%s: %d pistas + %d efectos%s, %s%s: descodificar %.1f %% (incluye esperas), mezclar %.1f %% (peor %.2f ms de 21,3), %u bloques de %.0f esperados, %u cortes%s", titulo, n, voces, filtro ? " con filtro" : "", ram ? "en memoria" : "desde la tarjeta", carga ? " con la tarjeta ocupada" : "", 100 * dc / d, 100 * mz / d, peorMez / 1000.0, (unsigned)bl, d / 1e6 * 48000 / GR, (unsigned)ct, carga ? "" : "\n");
    if (carga) anota(", otra lectura a %.1f MB/s\n", lc / d);
    for (int k = 0; k < npi; k++) { cierra(pi[k]); free(pi[k]); }
}
#ifdef ESCENA
int audio_inicia(void) {   // caso fuerte de la prueba 4: 7 pistas desde la tarjeta + 32 efectos
    static const char* siete[] = {"LoungeDrums", "LoungeKeys", "LoungeGuitars", "LoungeVocals", "LoungeHUMMING", "Ambience1", "Asher_10b"};
    nsfx = 48000; sfx = malloc(nsfx * 2 + 8); for (int i = 0; i < nsfx + 2; i++) sfx[i] = i < nsfx ? (int16_t)(8000 * sinf(i * 6.2831853f * 440 / 48000) * (1 - i / (float)nsfx)) : 0;
    for (int k = 0; k < 7; k++) { pi[k] = malloc(sizeof(Pista)); if (!pi[k] || !abre(pi[k], siete[k], 0)) return 0; npi++; }
    nvoz = 32; conBiq = 1;
    sceKernelStartThread(sceKernelCreateThread("dec", hiloDec, 0x10000100 - 10, 0x20000, 0, SCE_KERNEL_CPU_MASK_USER_2, NULL), 0, NULL); sceKernelDelayThread(800000);
    sceKernelStartThread(sceKernelCreateThread("sal", hiloSal, 0x10000100 - 20, 0x20000, 0, SCE_KERNEL_CPU_MASK_USER_2, NULL), 0, NULL); return 1;
}
void audio_informe(unsigned* c) { *c = cortes; }
#else
int main(void) {
    scePowerSetArmClockFrequency(444); scePowerSetBusClockFrequency(222);
    anota("--- prueba nueva ---\nCPU %d MHz\n", scePowerGetArmClockFrequency());
    nsfx = 48000; sfx = malloc(nsfx * 2 + 8); for (int i = 0; i < nsfx; i++) sfx[i] = (int16_t)(8000 * sinf(i * 6.2831853f * 440 / 48000) * (1 - i / (float)nsfx));
    sfx[nsfx] = sfx[nsfx + 1] = 0;
    coste("LoungeDrums"); coste("LoungeVocals"); coste("FairviewMUSIC"); coste("Ambience1"); coste("Asher_10b");
    static const char* tres[] = {"LoungeDrums", "LoungeKeys", "LoungeVocals"};
    static const char* siete[] = {"LoungeDrums", "LoungeKeys", "LoungeGuitars", "LoungeVocals", "LoungeHUMMING", "Ambience1", "Asher_10b"};
    suena("musica normal", tres, 3, 0, 0, 1, 0, 12);
    suena("caso tipico", tres, 3, 16, 1, 0, 0, 12);
    suena("caso fuerte", siete, 7, 32, 1, 1, 0, 12);
    suena("caso fuerte", siete, 7, 32, 1, 0, 0, 12);
    suena("caso fuerte", siete, 7, 32, 1, 0, 1, 20);
    anota("fin\n"); sceKernelExitProcess(0); return 0;
}
#endif
