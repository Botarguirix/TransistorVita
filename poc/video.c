// Prueba 3: animaciones de personaje (video con alfa) como imagenes DXT5+LZ4 leidas de la tarjeta.
// Lee ux0:data/transistor_poc/*.vta (hechos con bik2vta.c). Cada personaje avanza una imagen por fotograma (60/s, el peor caso)
// y cambia de direccion cada 20. Un hilo en otro nucleo lee y descomprime; el principal sube texturas y dibuja.
#include <vitaGL.h>
#include <psp2/power.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <stdint.h>

#ifndef ESCENA
int _newlib_heap_size_user = 96 * 1024 * 1024;
#endif
#define DIR "ux0:data/transistor_poc/"
#define T() sceKernelGetProcessTimeWide()
#define MAXI 24
#define MAXF 8

typedef struct { SceUID fd; uint32_t w, h, n, raw, maxb; uint32_t* pos; uint8_t* ram; } Video;
typedef struct { Video* v; int img, cuenta; uint8_t *buf[2], *cache; int c0, c1; GLuint tex; } Inst;
static Video vid[MAXF]; static Inst ins[MAXI];
static int tasa = 1, enRam, vuelta, nins, adelanto, dorso, errores;
static uint64_t usLee, usLz, peorLee; static uint32_t lecturas; static uint64_t leidos;
static SceUID sPide, sListo; static volatile int salir;
static uint32_t rs = 12345;
static uint32_t azar(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }

static void anota(const char* f, ...) {
    FILE* o = fopen(DIR "resultado_video.txt", "a"); if (!o) return;
    va_list a; va_start(a, f); vfprintf(o, f, a); va_end(a); fclose(o);
}

static int lz4(const uint8_t* s, int n, uint8_t* o, int cap) {
    const uint8_t* e = s + n; uint8_t *d = o, *fin = o + cap;
    while (s < e) {
        int t = *s++, l = t >> 4, c;
        if (l == 15) do { if (s >= e) return -1; c = *s++; l += c; } while (c == 255);
        if (l > e - s || l > fin - d) return -1;
        memcpy(d, s, l); d += l; s += l;
        if (s >= e) break;
        if (e - s < 2) return -1;
        int dist = s[0] | s[1] << 8; s += 2; l = t & 15;
        if (l == 15) do { if (s >= e) return -1; c = *s++; l += c; } while (c == 255);
        l += 4;
        if (!dist || dist > d - o || l > fin - d) return -1;
        const uint8_t* m = d - dist;
        if (dist >= l) { memcpy(d, m, l); d += l; }
        else if (dist == 1) { memset(d, *m, l); d += l; }
        else { while (l > dist) { memcpy(d, m, dist); d += dist; l -= dist; dist *= 2; } memcpy(d, m, l); d += l; }
    }
    return (int)(d - o);
}

static int abre(Video* v, const char* f) {
    v->fd = sceIoOpen(f, SCE_O_RDONLY, 0); if (v->fd < 0) { anota("no esta %s\n", f); return 0; }
    uint32_t c[4]; sceIoRead(v->fd, c, 16);
    if (c[0] != 0x31415456) { anota("formato malo %s\n", f); return 0; }
    v->w = c[1]; v->h = c[2]; v->n = c[3]; v->raw = (v->w / 4) * (v->h / 4) * 16;
    v->pos = malloc(4 * (v->n + 1)); sceIoRead(v->fd, v->pos, 4 * (v->n + 1));
    v->maxb = 0; for (uint32_t i = 0; i < v->n; i++) if (v->pos[i + 1] - v->pos[i] > v->maxb) v->maxb = v->pos[i + 1] - v->pos[i];
    anota("%s: %ux%u, %u imagenes, %.1f KB la mayor\n", strrchr(f, '/') + 1, (unsigned)v->w, (unsigned)v->h, (unsigned)v->n, v->maxb / 1024.0);
    return 1;
}

static void siguiente(Inst* i, int b) {
    Video* v = i->v;
    if (++i->cuenta >= 20 && v->n > 200) { i->cuenta = 0; i->img = (azar() % (v->n / 16)) * 16; }
    else i->img = (i->img + 1) % v->n;
    if (enRam && v->ram) {
        uint64_t t = T();
        if (lz4(v->ram + v->pos[i->img] - v->pos[0], v->pos[i->img + 1] - v->pos[i->img], i->buf[b], v->raw) != (int)v->raw) errores++;
        usLz += T() - t; return;
    }
    if (i->img < i->c0 || i->img >= i->c1) {
        int f = i->img + adelanto; if (f > (int)v->n) f = v->n;
        uint32_t tam = v->pos[f] - v->pos[i->img];
        uint64_t t = T();
        if (sceIoPread(v->fd, i->cache, tam, v->pos[i->img]) != (int)tam) errores++;
        t = T() - t; usLee += t; if (t > peorLee) peorLee = t;
        lecturas++; leidos += tam; i->c0 = i->img; i->c1 = f;
    }
    uint64_t t = T();
    if (lz4(i->cache + v->pos[i->img] - v->pos[i->c0], v->pos[i->img + 1] - v->pos[i->img], i->buf[b], v->raw) != (int)v->raw) errores++;
    usLz += T() - t;
}

static int hilo(SceSize a, void* p) {
    for (;;) {
        sceKernelWaitSema(sPide, 1, NULL);
        if (salir) break;
        for (int k = 0; k < nins; k++) if ((k + vuelta) % tasa == 0) siguiente(&ins[k], dorso);
        sceKernelSignalSema(sListo, 1);
    }
    return 0;
}

static void quad(GLuint t, float x, float y, float w, float h) {
    float v[8] = {x, y, x + w, y, x, y + h, x + w, y + h};
    static const float uv[8] = {0, 0, 1, 0, 0, 1, 1, 1};
    glBindTexture(GL_TEXTURE_2D, t);
    glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, uv);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void mide(const char* nombre, const int* cual, int ncual, int cuantos, int ra, int pausa) {
    nins = cuantos; adelanto = ra; errores = 0;
    for (int k = 0; k < cuantos; k++) {
        Inst* i = &ins[k]; memset(i, 0, sizeof *i); i->v = &vid[cual[k % ncual]];
        i->img = (azar() % (i->v->n / 16 ? i->v->n / 16 : 1)) * 16; i->cuenta = k % 20; i->c0 = i->c1 = -1;
        i->buf[0] = malloc(i->v->raw); i->buf[1] = malloc(i->v->raw); i->cache = malloc(i->v->maxb * ra);
        if (!i->buf[0] || !i->buf[1] || !i->cache) { anota("%s: sin memoria\n", nombre); errores = -1; }
        glGenTextures(1, &i->tex); glBindTexture(GL_TEXTURE_2D, i->tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }
    const int F = 600;
    if (errores < 0) goto fin;
    uint64_t usSube = 0, usEspera = 0, t0 = 0, antes = 0, peor = 0; int lentos = 0;
    vuelta = 0; dorso = 0;
    for (int k = 0; k < nins; k++) { siguiente(&ins[k], 0); siguiente(&ins[k], 1); }
    sceKernelSignalSema(sPide, 1); sceKernelWaitSema(sListo, 1, NULL);
    for (int f = 0; f <= F; f++) {
        int frente = dorso, va = vuelta; dorso ^= 1; vuelta++;
        if (f == 1) { usLee = usLz = peorLee = leidos = 0; lecturas = 0; usSube = usEspera = 0; }
        sceKernelSignalSema(sPide, 1);
        uint64_t t = T();
        for (int k = 0; k < nins; k++) if (f == 0 || (k + va) % tasa == 0) {   // a 30 img/s, la mitad cada vez
            Inst* i = &ins[k]; glBindTexture(GL_TEXTURE_2D, i->tex);
            glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, i->v->w, i->v->h, 0, i->v->raw, i->buf[frente]);
        }
        usSube += T() - t;
        glClear(GL_COLOR_BUFFER_BIT);
        for (int k = 0; k < nins; k++) {
            Inst* i = &ins[k];
            if (i->v->w > 900) quad(i->tex, 0, 0, 960, 544);
            else quad(i->tex, (float)(k * 151 % 760), (float)(k * 97 % 260), i->v->w, i->v->h);
        }
        vglSwapBuffers(GL_FALSE);
        t = T(); sceKernelWaitSema(sListo, 1, NULL); uint64_t t2 = T(); usEspera += t2 - t;
        if (f == 0) t0 = t2;
        else { uint64_t d = t2 - antes; if (d > peor) peor = d; if (d > 16667) lentos++; }
        antes = t2;
        if (pausa) sceKernelDelayThread(pausa);
    }
    if (glGetError() != GL_NO_ERROR) anota("error de GL\n");
    double n = F;
    anota("%s x%d, lectura de %d en %d: %.2f ms por fotograma (peor %.1f, %d de %d pasan de 16,7) | hilo: leer %.2f (peor lectura %.1f) + descomprimir %.2f | principal: subir %.2f, esperar al hilo %.2f | %.0f KB y %.1f lecturas por fotograma, %d errores\n",
          nombre, cuantos, ra, ra, (antes - t0) / n / 1000 - pausa / 1000.0, peor / 1000.0, lentos, F, usLee / n / 1000, peorLee / 1000.0, usLz / n / 1000, usSube / n / 1000, usEspera / n / 1000, leidos / n / 1024, lecturas / n, errores);
fin:
    glFinish();
    for (int k = 0; k < cuantos; k++) { glDeleteTextures(1, &ins[k].tex); free(ins[k].buf[0]); free(ins[k].buf[1]); free(ins[k].cache); }
}

#ifdef ESCENA
// para la prueba 6: personajes al 50 % en memoria
static int vfr;
int video_inicia(int n) {
    static const char* nom[] = {"MuseRun", "HaunterWalk", "FlusherAttack", "RoyceAttack"}; static const int per[] = {0, 1, 2, 1, 3, 2, 1, 2};
    for (int k = 0; k < 4; k++) {
        char r[128]; snprintf(r, sizeof r, DIR "%s_50.vta", nom[k]); if (!abre(&vid[k], r)) return 0;
        uint32_t t = vid[k].pos[vid[k].n] - vid[k].pos[0]; vid[k].ram = malloc(t);
        if (!vid[k].ram || sceIoPread(vid[k].fd, vid[k].ram, t, vid[k].pos[0]) != (int)t) return 0;
    }
    enRam = 1; tasa = 1;
    for (int k = 0; k < n; k++) {
        Inst* i = &ins[k]; i->v = &vid[per[k % 8]]; i->cuenta = k % 20; i->buf[0] = malloc(i->v->raw); i->buf[1] = malloc(i->v->raw); if (!i->buf[0] || !i->buf[1]) return 0;
        glGenTextures(1, &i->tex); glBindTexture(GL_TEXTURE_2D, i->tex); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        siguiente(i, 0); siguiente(i, 1);
    }
    nins = n; sPide = sceKernelCreateSema("pide", 0, 0, 1, NULL); sListo = sceKernelCreateSema("listo", 0, 0, 1, NULL);
    sceKernelStartThread(sceKernelCreateThread("video", hilo, 0x10000100, 0x10000, 0, SCE_KERNEL_CPU_MASK_USER_1, NULL), 0, NULL); return 1;
}
void video_paso(void) {
    vfr = dorso; dorso ^= 1; vuelta++; sceKernelSignalSema(sPide, 1);
    for (int k = 0; k < nins; k++) { Inst* i = &ins[k]; glBindTexture(GL_TEXTURE_2D, i->tex); glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, i->v->w, i->v->h, 0, i->v->raw, i->buf[vfr]); }
}
int video_pon(int k, GLuint* t, int* w, int* h) { if (k >= nins) return 0; *t = ins[k].tex; *w = ins[k].v->w; *h = ins[k].v->h; return 1; }
void video_espera(void) { sceKernelWaitSema(sListo, 1, NULL); }
#else
int main(void) {
    anota("--- prueba nueva ---\n");
    vglInitExtended(0, 960, 544, 24 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    vglWaitVblankStart(GL_FALSE);
    scePowerSetArmClockFrequency(444); scePowerSetBusClockFrequency(222); scePowerSetGpuClockFrequency(222); scePowerSetGpuXbarClockFrequency(166);
    anota("relojes: CPU %d MHz, GPU %d MHz\n", scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency());
    glViewport(0, 0, 960, 544); glClearColor(0.35f, 0.2f, 0.4f, 1);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 960, 544, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glEnable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glColor4f(1, 1, 1, 1);
    static const char* nom[] = {"MuseRun", "HaunterWalk", "FlusherAttack", "RoyceAttack", "HandScreenLoop"};
    static const int per[] = {0, 1, 2, 1, 3, 2, 1, 2}, pant[] = {4}, cuantos[] = {1, 4, 8, 12, 16};
    sPide = sceKernelCreateSema("pide", 0, 0, 1, NULL); sListo = sceKernelCreateSema("listo", 0, 0, 1, NULL);
    SceUID h = sceKernelCreateThread("video", hilo, 0x10000100, 0x10000, 0, SCE_KERNEL_CPU_MASK_USER_1, NULL);
    sceKernelStartThread(h, 0, NULL);
    if (abre(&vid[4], DIR "HandScreenLoop.vta")) { tasa = 2; mide("pantalla completa a 30 img/s", pant, 1, 1, 4, 0); }
    for (int pct = 50; pct <= 75; pct += 25) {
        int ok = 1;
        for (int k = 0; k < 4; k++) { char r[128]; snprintf(r, sizeof r, DIR "%s_%d.vta", nom[k], pct); ok &= abre(&vid[k], r); }
        if (!ok) break;
        for (tasa = 2; tasa >= 1; tasa--) for (int c = 0; c < 5; c++) {
            char n[48]; snprintf(n, sizeof n, "TARJETA %d%% %d img/s", pct, 60 / tasa); mide(n, per, 8, cuantos[c], 16, 0);
        }
        double mb = 0;
        for (int k = 0; k < 4; k++) {
            uint32_t tam = vid[k].pos[vid[k].n] - vid[k].pos[0]; vid[k].ram = malloc(tam);
            if (!vid[k].ram || sceIoPread(vid[k].fd, vid[k].ram, tam, vid[k].pos[0]) != (int)tam) { anota("no cabe en RAM el video %d\n", k); free(vid[k].ram); vid[k].ram = NULL; }
            else mb += tam / 1048576.0;
        }
        anota("en RAM: %.1f MB\n", mb); enRam = 1;
        for (tasa = 2; tasa >= 1; tasa--) for (int c = 1; c < 5; c++) {
            char n[48]; snprintf(n, sizeof n, "MEMORIA %d%% %d img/s", pct, 60 / tasa); mide(n, per, 8, cuantos[c], 16, 0);
        }
        enRam = 0;
        for (int k = 0; k < 4; k++) { free(vid[k].ram); vid[k].ram = NULL; free(vid[k].pos); sceIoClose(vid[k].fd); }
    }
    salir = 1; sceKernelSignalSema(sPide, 1); sceKernelWaitThreadEnd(h, NULL, NULL);
    anota("fin\n");
    sceKernelExitProcess(0);
    return 0;
}
#endif
