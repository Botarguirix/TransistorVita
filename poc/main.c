// Prueba 2: caben las texturas reales de un mapa en la Vita y cuanto cuesta dibujarlas.
// No lleva nada del juego: lee ux0:data/transistor_poc/pack_*.bin, generados con empaquetar.py.
// No dibuja la disposicion real del mapa: capas a pantalla completa y trozos de esas texturas.
#include <vitaGL.h>
#include <psp2/ctrl.h>
#include <psp2/power.h>
#include <psp2/kernel/processmgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdint.h>

int _newlib_heap_size_user = 48 * 1024 * 1024;
#define DIR "ux0:data/transistor_poc/"
#define MAXT 1024

static GLuint tex[MAXT];
static int tw[MAXT], th[MAXT], ntex;

static void anota(const char* f, ...) {
    FILE* out = fopen(DIR "resultado.txt", "a");
    if (!out) return;
    va_list a; va_start(a, f); vfprintf(out, f, a); va_end(a);
    fclose(out);
}

static void memoria(const char* cuando) {
    anota("memoria libre %s: VRAM %.1f MB, RAM %.1f MB, phycont %.1f MB\n", cuando,
          vglMemFree(VGL_MEM_VRAM) / 1048576.0, vglMemFree(VGL_MEM_RAM) / 1048576.0, vglMemFree(VGL_MEM_PHYCONT) / 1048576.0);
}

static int carga(const char* nombre) {
    FILE* f = fopen(nombre, "rb");
    if (!f) { anota("no esta %s\n", nombre); return 0; }
    uint32_t cab[2];
    if (fread(cab, 4, 2, f) != 2) { fclose(f); return 0; }
    uint8_t* buf = malloc(20 * 1024 * 1024);
    int n = cab[1] > MAXT ? MAXT : (int)cab[1], fallos = 0;
    double bytes = 0;
    uint64_t t0 = sceKernelGetProcessTimeWide();
    ntex = 0;
    for (int i = 0; i < n; i++) {
        uint32_t h[4];
        if (fread(h, 4, 4, f) != 4 || h[3] > 20 * 1024 * 1024 || fread(buf, 1, h[3], f) != h[3]) { anota("lectura cortada en %d\n", i); break; }
        size_t libre = vglMemFree(VGL_MEM_VRAM) + vglMemFree(VGL_MEM_RAM) + vglMemFree(VGL_MEM_PHYCONT);
        if (libre < h[3] + 12 * 1024 * 1024) { anota("sin memoria: paro en la textura %d de %d tras %.1f MB\n", i, n, bytes / 1048576.0); break; }
        glGenTextures(1, &tex[ntex]);
        glBindTexture(GL_TEXTURE_2D, tex[ntex]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        if (h[2] == 6) glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, h[0], h[1], 0, h[3], buf);
        else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, h[0], h[1], 0, GL_RGBA, GL_UNSIGNED_BYTE, buf);
        if (glGetError() != GL_NO_ERROR) fallos++;
        tw[ntex] = h[0]; th[ntex] = h[1]; ntex++;
        bytes += h[3];
    }
    free(buf); fclose(f);
    anota("%s: %d de %d texturas, %.1f MB, %d con error, %.1f s de carga\n", nombre, ntex, n, bytes / 1048576.0, fallos,
          (sceKernelGetProcessTimeWide() - t0) / 1e6);
    return ntex;
}

static void quad(GLuint t, float x, float y, float w, float h) {
    float v[8] = {x, y, x + w, y, x, y + h, x + w, y + h};
    static const float uv[8] = {0, 0, 1, 0, 0, 1, 1, 1};
    glBindTexture(GL_TEXTURE_2D, t);
    glVertexPointer(2, GL_FLOAT, 0, v);
    glTexCoordPointer(2, GL_FLOAT, 0, uv);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void mide(int capas, int sprites) {
    // las capas usan las texturas mas grandes
    int grande[16], ng = 0;
    for (int i = 0; i < ntex && ng < 16; i++) if (tw[i] >= 512 && th[i] >= 512) grande[ng++] = i;
    if (!ng) return;
    const int frames = 300;
    uint64_t t0 = 0, peor = 0, antes = 0;
    for (int f = 0; f < frames + 10; f++) {
        glClear(GL_COLOR_BUFFER_BIT);
        for (int c = 0; c < capas; c++) quad(tex[grande[c % ng]], (float)((f + c * 7) % 8), 0, 960, 544);
        for (int s = 0; s < sprites; s++) {
            int i = (s * 37) % ntex;
            quad(tex[i], (float)((s * 83 + f * 2) % 900), (float)((s * 59) % 480), 96, 96);
        }
        vglSwapBuffers(GL_FALSE);
        uint64_t t = sceKernelGetProcessTimeWide();
        if (f == 10) t0 = t;
        else if (f > 10 && t - antes > peor) peor = t - antes;
        antes = t;
    }
    double ms = (antes - t0) / 1000.0 / (frames - 1);
    anota("  %d capas + %d sprites: %.1f ms por imagen (%.0f fps), peor %.1f ms\n", capas, sprites, ms, 1000.0 / ms, peor / 1000.0);
}

int main(void) {
    anota("--- prueba nueva ---\n");
    vglInitExtended(0, 960, 544, 24 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    vglWaitVblankStart(GL_FALSE);
    scePowerSetArmClockFrequency(444); scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222); scePowerSetGpuXbarClockFrequency(166);
    anota("relojes: CPU %d MHz, GPU %d MHz\n", scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency());
    glViewport(0, 0, 960, 544);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 960, 544, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glEnable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glColor4f(1, 1, 1, 1);
    static const char* packs[2] = {DIR "pack_B.bin", DIR "pack_A.bin"};
    // un paquete por arranque: si existe usa_A, el original; si no, el reducido
    FILE* m = fopen(DIR "usa_A", "rb"); int cual = m != NULL; if (m) fclose(m);
    for (int p = cual; p == cual; p++) {
        memoria("antes");
        if (carga(packs[p])) {
            memoria("con las texturas");
            mide(1, 100); mide(4, 200); mide(8, 400);
            glClear(GL_COLOR_BUFFER_BIT);
            for (int i = 0; i < 60 && i < ntex; i++) quad(tex[(i * 11) % ntex], (float)(i % 10) * 96, (float)(i / 10) * 90, 96, 90);
            vglSwapBuffers(GL_FALSE);
            sceKernelDelayThread(8 * 1000 * 1000);   // para capturar la pantalla
            glDeleteTextures(ntex, tex);
            for (int i = 0; i < 4; i++) { glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_FALSE); }
        }
    }
    anota("fin\n");
    sceKernelExitProcess(0);
    return 0;
}
