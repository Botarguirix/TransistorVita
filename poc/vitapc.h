// Version de PC del port: imita con SDL2 + OpenGL (perfil de compatibilidad) las ~30 funciones de la Vita que usa el juego.
// La logica (guiones, combate, IA, Turn(), interfaz) es el mismo codigo que en la consola: aqui solo cambia la plataforma.
// Sirve para depurar rapido y comparar; "funciona" sigue queriendo decir visto en la Vita.
// Teclado: flechas = stick izquierdo; Z = X, X = CIRCULO, A = CUADRADO, S = TRIANGULO, Q = L, W = R, Intro = START, Retroceso = SELECT.
// Variables de entorno: SINVENTANA=1 (ventana oculta), PILOTO=1 (pulsa TRIANGULO al arrancar), CAPTURAS=N (una captura cada N s en capturas/),
// RAPIDO=1 (sin esperar al refresco: el tiempo de juego sigue siendo el real de cada fotograma).
#pragma once
#ifndef __vita__
#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <chrono>
#include <thread>
#include <malloc.h>

// ---- OpenGL: lo que no exporta opengl32.dll (todo lo posterior a 1.1) se carga al crear el contexto ----
#define TRGL_FUNCS(X) \
    X(PFNGLGENBUFFERSPROC, glGenBuffers) X(PFNGLBINDBUFFERPROC, glBindBuffer) X(PFNGLBUFFERDATAPROC, glBufferData) \
    X(PFNGLCOMPRESSEDTEXIMAGE2DPROC, glCompressedTexImage2D) X(PFNGLACTIVETEXTUREPROC, glActiveTexture) \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
    X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, glDisableVertexAttribArray) X(PFNGLUSEPROGRAMPROC, glUseProgram) \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) X(PFNGLUNIFORM4FVPROC, glUniform4fv) X(PFNGLUNIFORM2FPROC, glUniform2f) \
    X(PFNGLUNIFORM1IPROC, glUniform1i) X(PFNGLUNIFORM1FPROC, glUniform1f) X(PFNGLSHADERSOURCEPROC, glShaderSource) \
    X(PFNGLCREATESHADERPROC, glCreateShader) X(PFNGLCOMPILESHADERPROC, glCompileShader) X(PFNGLGETSHADERIVPROC, glGetShaderiv) \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) X(PFNGLCREATEPROGRAMPROC, glCreateProgram) X(PFNGLATTACHSHADERPROC, glAttachShader) \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram) X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) X(PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation) \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer) \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) X(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers) \
    X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer) X(PFNGLRENDERBUFFERSTORAGEPROC, glRenderbufferStorage) \
    X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate) X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)
#define TRGL_DECL(t, n) static t pc_##n;
TRGL_FUNCS(TRGL_DECL)
#define glGenBuffers pc_glGenBuffers
#define glBindBuffer pc_glBindBuffer
#define glBufferData pc_glBufferData
#define glCompressedTexImage2D pc_glCompressedTexImage2D
#define glActiveTexture pc_glActiveTexture
#define glVertexAttribPointer pc_glVertexAttribPointer
#define glEnableVertexAttribArray pc_glEnableVertexAttribArray
#define glDisableVertexAttribArray pc_glDisableVertexAttribArray
#define glUseProgram pc_glUseProgram
#define glGetUniformLocation pc_glGetUniformLocation
#define glUniform4fv pc_glUniform4fv
#define glUniform2f pc_glUniform2f
#define glUniform1i pc_glUniform1i
#define glUniform1f pc_glUniform1f
#define glCreateShader pc_glCreateShader
#define glCompileShader pc_glCompileShader
#define glGetShaderiv pc_glGetShaderiv
#define glGetShaderInfoLog pc_glGetShaderInfoLog
#define glCreateProgram pc_glCreateProgram
#define glAttachShader pc_glAttachShader
#define glLinkProgram pc_glLinkProgram
#define glGetProgramiv pc_glGetProgramiv
#define glGetProgramInfoLog pc_glGetProgramInfoLog
#define glBindAttribLocation pc_glBindAttribLocation
#define glBindFramebuffer pc_glBindFramebuffer
#define glGenFramebuffers pc_glGenFramebuffers
#define glFramebufferTexture2D pc_glFramebufferTexture2D
#define glFramebufferRenderbuffer pc_glFramebufferRenderbuffer
#define glCheckFramebufferStatus pc_glCheckFramebufferStatus
#define glGenRenderbuffers pc_glGenRenderbuffers
#define glBindRenderbuffer pc_glBindRenderbuffer
#define glRenderbufferStorage pc_glRenderbufferStorage
#define glBlendFuncSeparate pc_glBlendFuncSeparate
// Los sombreadores estan escritos para vitaGL (GLSL ES): en el PC se quitan las lineas "precision ... ;" y se compila como GLSL 1.20
static void pcShaderSource(GLuint s, GLsizei n, const GLchar* const* src, const GLint* len) {
    std::string t = "#version 120\n";
    for (GLsizei i = 0; i < n; i++) t += len && len[i] >= 0 ? std::string(src[i], len[i]) : std::string(src[i]);
    for (size_t p; (p = t.find("precision ")) != std::string::npos;) { size_t q = t.find(';', p); t.erase(p, q == std::string::npos ? std::string::npos : q - p + 1); }
    const GLchar* c = t.c_str(); pc_glShaderSource(s, 1, &c, nullptr);
}
#define glShaderSource pcShaderSource

// ---- fallos: escribe la direccion (para addr2line -e trjuego_pc.exe) y la pila cercana ----
#include <windows.h>
static LONG WINAPI pcFallo(EXCEPTION_POINTERS* e) {
    void* pila[32]; USHORT n = CaptureStackBackTrace(0, 32, pila, nullptr); HMODULE m = GetModuleHandleA(nullptr);
    fprintf(stderr, "FALLO 0x%lx en %p (base %p)\n", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress, (void*)m);
    fprintf(stderr, "dir: 0x%llx\n", (unsigned long long)((char*)e->ExceptionRecord->ExceptionAddress - (char*)m + 0x140000000ull));
    for (USHORT i = 0; i < n; i++) fprintf(stderr, "pila: 0x%llx\n", (unsigned long long)((char*)pila[i] - (char*)m + 0x140000000ull));
    fflush(nullptr); return EXCEPTION_EXECUTE_HANDLER;
}
static struct PcFalloIni { PcFalloIni() { SetUnhandledExceptionFilter(pcFallo); } } pcFalloIni;
// ---- vitaGL ----
#define SCE_GXM_MULTISAMPLE_NONE 0
enum { VGL_MEM_VRAM, VGL_MEM_RAM, VGL_MEM_PHYCONT };
static SDL_Window* pcVentana; static bool pcRapido;
static void vglSetupRenderTargetScenesNum(int, int) {}
static void vglInitExtended(int, int w, int h, int, int) {
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24); SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8); SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    Uint32 fl = SDL_WINDOW_OPENGL | (getenv("SINVENTANA") ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN);
    pcVentana = SDL_CreateWindow("Transistor Vita (PC)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, fl);
    if (!pcVentana || !SDL_GL_CreateContext(pcVentana)) { fprintf(stderr, "sin ventana OpenGL: %s\n", SDL_GetError()); exit(1); }
#define TRGL_LOAD(t, n) pc_##n = (t)SDL_GL_GetProcAddress(#n); if (!pc_##n) { fprintf(stderr, "falta %s\n", #n); exit(1); }
    TRGL_FUNCS(TRGL_LOAD)
    pcRapido = getenv("RAPIDO") != nullptr;
    SDL_GL_SetSwapInterval(pcRapido ? 0 : 1);
    for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_IsGameController(i)) { SDL_GameControllerOpen(i); break; }
}
static void vglWaitVblankStart(GLboolean) {}
static size_t vglMemFree(int) { return 0; }
static void pcEventos();
static void pcCaptura();
// reloj del juego en s: con RAPIDO avanza 1/60 por fotograma (el juego corre todo lo rapido que pueda, con el mismo resultado); si no, el real
static volatile double pcReloj;
static void vglSwapBuffers(GLboolean) { pcCaptura(); static int n; if (!pcRapido || ++n % 30 == 0) SDL_GL_SwapWindow(pcVentana); else glFlush(); pcEventos(); }   // RAPIDO: el refresco frenaba; se presenta 1 de cada 30

// ---- sistema ----
typedef int SceUID; typedef unsigned int SceSize; typedef int64_t SceOff;
static uint64_t pcUs() { return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static uint64_t sceKernelGetProcessTimeWide() { return pcUs(); }
static uint64_t sceKernelGetSystemTimeWide() { return pcUs(); }
static void sceKernelExitProcess(int r) { fflush(nullptr); exit(r); }
static int sceKernelDelayThread(unsigned us) { std::this_thread::sleep_for(std::chrono::microseconds(us)); return 0; }
static int scePowerSetArmClockFrequency(int) { return 0; } static int scePowerSetBusClockFrequency(int) { return 0; }
static int scePowerSetGpuClockFrequency(int) { return 0; } static int scePowerSetGpuXbarClockFrequency(int) { return 0; }
static int scePowerGetArmClockFrequency() { return 0; } static int scePowerGetGpuClockFrequency() { return 0; }
struct SceKernelFreeMemorySizeInfo { int size, size_user, size_cdram, size_phycont; };
static int sceKernelGetFreeMemorySize(SceKernelFreeMemorySizeInfo* i) { i->size_user = i->size_cdram = i->size_phycont = 0; return 0; }
struct mallinfo { size_t uordblks; };
static struct mallinfo mallinfo() { struct mallinfo m{0}; return m; }
typedef int (*SceKernelThreadEntry)(SceSize, void*);
struct PcHilo { SceKernelThreadEntry f; };
static PcHilo pcHilos[16]; static int pcNHilos;
static SceUID sceKernelCreateThread(const char*, SceKernelThreadEntry f, int, int, int, int, void*) { pcHilos[pcNHilos].f = f; return pcNHilos++; }
static int sceKernelStartThread(SceUID id, SceSize, void*) { std::thread([f = pcHilos[id].f] { f(0, nullptr); }).detach(); return 0; }

static void* memalign(size_t al, size_t n) { return _aligned_malloc(n, al); }
// ---- archivos ----
#define SCE_O_RDONLY 1
#define SCE_SEEK_SET 0
#define SCE_SEEK_END 2
static SceUID sceIoOpen(const char* r, int, int) { FILE* f = fopen(r, "rb"); if (!f) return -1; static FILE* tab[256]; extern FILE** pcFich; pcFich = tab; int n = 1; while (n < 255 && tab[n]) n++; tab[n] = f; return n; }
FILE** pcFich;
static int sceIoPread(SceUID fd, void* b, SceSize n, SceOff off) { FILE* f = pcFich[fd]; fseek(f, (long)off, SEEK_SET); return (int)fread(b, 1, n, f); }
static SceOff sceIoLseek(SceUID fd, SceOff off, int w) { FILE* f = pcFich[fd]; fseek(f, (long)off, w == SCE_SEEK_END ? SEEK_END : SEEK_SET); return ftell(f); }
static int sceIoClose(SceUID fd) { if (fd > 0 && pcFich[fd]) { fclose(pcFich[fd]); pcFich[fd] = nullptr; } return 0; }

// ---- sonido: el hilo de salida entrega bloques y espera como en la consola (sceAudioOutOutput bloquea) ----
#define SCE_AUDIO_OUT_PORT_TYPE_BGM 1
#define SCE_AUDIO_OUT_MODE_STEREO 1
static SDL_AudioDeviceID pcAudio; static int pcAudioLen; static volatile double pcSonReloj = -1; static bool pcSalir;
static int sceAudioOutOpenPort(int, int len, int freq, int) {
    SDL_AudioSpec q{}, o{}; q.freq = freq; q.format = AUDIO_S16SYS; q.channels = 2; q.samples = 1024;
    pcAudio = SDL_OpenAudioDevice(nullptr, 0, &q, &o, 0); pcAudioLen = len; if (pcAudio) SDL_PauseAudioDevice(pcAudio, 0); return 1;
}
static int sceAudioOutOutput(int, const void* b) {
    if (!b) return 0;
    static double pcSonado = 0; pcSonado += pcAudioLen / 48000.;
    if (pcRapido) { pcSonReloj = pcSonado; while (pcSonado > pcReloj + .02 && !pcSalir) sceKernelDelayThread(200); pcSonado = std::max(pcSonado, pcReloj - .5); return 0; }      // RAPIDO: el sonido va con el reloj del juego
    if (!pcAudio || getenv("SINSONIDO")) { sceKernelDelayThread((unsigned)(pcAudioLen * 1000000ull / 48000)); return 0; }
    while (SDL_GetQueuedAudioSize(pcAudio) > (Uint32)pcAudioLen * 4 * 3) sceKernelDelayThread(1000);
    SDL_QueueAudio(pcAudio, b, pcAudioLen * 4); return 0;
}
static int sceAudioOutReleasePort(int) { if (pcAudio) SDL_CloseAudioDevice(pcAudio); return 0; }

// ---- mando ----
enum { SCE_CTRL_SELECT = 1, SCE_CTRL_START = 8, SCE_CTRL_UP = 0x10, SCE_CTRL_RIGHT = 0x20, SCE_CTRL_DOWN = 0x40, SCE_CTRL_LEFT = 0x80,
       SCE_CTRL_LTRIGGER = 0x100, SCE_CTRL_RTRIGGER = 0x200, SCE_CTRL_TRIANGLE = 0x1000, SCE_CTRL_CIRCLE = 0x2000, SCE_CTRL_CROSS = 0x4000, SCE_CTRL_SQUARE = 0x8000 };
#define SCE_CTRL_MODE_ANALOG_WIDE 1
struct SceCtrlData { uint64_t timeStamp; unsigned int buttons; unsigned char lx, ly, rx, ry; };
static uint64_t pcInicio = pcUs();
static void pcEventos() { SDL_Event e; while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) pcSalir = true; }
static int sceCtrlSetSamplingMode(int) { return 0; }
static int sceCtrlPeekBufferPositive(int, SceCtrlData* c, int) {
    const Uint8* k = SDL_GetKeyboardState(nullptr); unsigned b = 0; int lx = 128, ly = 128;
    if (k[SDL_SCANCODE_LEFT]) lx = 0; if (k[SDL_SCANCODE_RIGHT]) lx = 255; if (k[SDL_SCANCODE_UP]) ly = 0; if (k[SDL_SCANCODE_DOWN]) ly = 255;
    if (k[SDL_SCANCODE_Z]) b |= SCE_CTRL_CROSS; if (k[SDL_SCANCODE_X]) b |= SCE_CTRL_CIRCLE; if (k[SDL_SCANCODE_A]) b |= SCE_CTRL_SQUARE;
    if (k[SDL_SCANCODE_S]) b |= SCE_CTRL_TRIANGLE; if (k[SDL_SCANCODE_Q]) b |= SCE_CTRL_LTRIGGER; if (k[SDL_SCANCODE_W]) b |= SCE_CTRL_RTRIGGER;
    if (k[SDL_SCANCODE_RETURN]) b |= SCE_CTRL_START;            // START abre el menu MODS; cerrar la ventana sale (pcSalir) if (k[SDL_SCANCODE_BACKSPACE]) b |= SCE_CTRL_SELECT;
    for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_GameController* g = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i))) {
        static const struct { SDL_GameControllerButton s; unsigned v; } m[] = {{SDL_CONTROLLER_BUTTON_A, SCE_CTRL_CROSS}, {SDL_CONTROLLER_BUTTON_B, SCE_CTRL_CIRCLE},
            {SDL_CONTROLLER_BUTTON_X, SCE_CTRL_SQUARE}, {SDL_CONTROLLER_BUTTON_Y, SCE_CTRL_TRIANGLE}, {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SCE_CTRL_LTRIGGER},
            {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SCE_CTRL_RTRIGGER}, {SDL_CONTROLLER_BUTTON_START, SCE_CTRL_START}, {SDL_CONTROLLER_BUTTON_BACK, SCE_CTRL_SELECT},
            {SDL_CONTROLLER_BUTTON_DPAD_UP, SCE_CTRL_UP}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, SCE_CTRL_DOWN}, {SDL_CONTROLLER_BUTTON_DPAD_LEFT, SCE_CTRL_LEFT},
            {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SCE_CTRL_RIGHT}};
        for (auto& q : m) if (SDL_GameControllerGetButton(g, q.s)) b |= q.v;
        int ax = SDL_GameControllerGetAxis(g, SDL_CONTROLLER_AXIS_LEFTX), ay = SDL_GameControllerGetAxis(g, SDL_CONTROLLER_AXIS_LEFTY);
        if (abs(ax) > 4000 || abs(ay) > 4000) { lx = (ax + 32768) >> 8; ly = (ay + 32768) >> 8; }
        break;
    }
    // PILOTO=1: el piloto arranca solo (en la consola lo pulsa juego.sh con el agente), una vez, a los 2 s
    static bool piloto = getenv("PILOTO") != nullptr; if (piloto && pcReloj > 2) { piloto = false; b |= strcmp(getenv("PILOTO"), "demolisher") == 0 ? SCE_CTRL_SQUARE : SCE_CTRL_TRIANGLE; }      // PILOTO=demolisher: CUADRADO (prueba de la pelea final)
    // DURACION=s: al acabar se sale del juego (pruebas sin mano)
    static double dur = getenv("DURACION") ? atof(getenv("DURACION")) : 0; if (dur > 0 && pcReloj > dur) pcSalir = true;
    c->buttons = b; c->lx = lx; c->ly = ly; c->rx = c->ry = 128; c->timeStamp = pcUs(); return 1;
}

// ---- capturas: CAPTURAS=N guarda la pantalla cada N segundos en capturas/pNNN.bmp ----
static int pcRafaga = 0;      // RAFAGA=N: N fotos seguidas desde el primer golpe de Red
static void pcCaptura() {
    static double cada = getenv("CAPTURAS") ? atof(getenv("CAPTURAS")) : 0; if (cada <= 0 && !pcRafaga) return;
    static double sig = 0; static int n = 0; if (pcRafaga > 0) pcRafaga--; else if (cada <= 0 || pcReloj < sig) return; else sig += cada;
    static uint8_t px[960 * 544 * 4]; glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, px);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 960, 544, 32, SDL_PIXELFORMAT_ABGR8888);
    for (int y = 0; y < 544; y++) memcpy((uint8_t*)s->pixels + y * s->pitch, px + (543 - y) * 960 * 4, 960 * 4);
    char r[96]; snprintf(r, sizeof r, "capturas/%s_p%03d.bmp", getenv("MAPA") ? getenv("MAPA") : "p", n++); SDL_SaveBMP(s, r); SDL_FreeSurface(s);
}
#endif
