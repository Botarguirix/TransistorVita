// Hito 1 del port: Red se mueve con el stick por Welcome01, con colisiones, camara y orden de dibujo.
// Reutiliza el dibujo de la prueba 6 (escena.cpp). Datos: escena/Welcome01.bin (escena.py), port1/Welcome01.bin (mapas.py)
// y port1/Muse{Idle,Run,Stop}.vta (bik2vta al 67 %).
// Mandos: stick izquierdo o cruceta = andar; START = menu MODS (fuente, subtitulos, vista, salir).
#define JUEGO
#include <queue>
#include "escena.cpp"
#ifdef __vita__
#include <psp2/ctrl.h>
#include <psp2/io/fcntl.h>
#endif
#include <exception>
#include <string>
#include <map>
// ---- mapa en curso ---- (partida.cpp lo elige). Sus datos van en mapas/<mapa>/; los de Welcome01 pueden estar aun con sus nombres de antes
static std::string mapaActual = "Welcome01"; static uint32_t idVehiculo = 0; static float redAng = 0;
static std::string rutaMapa(const char* f, const char* antes) {
    std::string r = DIR "mapas/" + mapaActual + "/" + f; if (mapaActual != "Welcome01") return r;
    FILE* q = fopen(r.c_str(), "rb"); if (q) { fclose(q); return r; } return std::string(DIR) + antes;
}
static bool esVehiculo(int c) { return c >= 0 && idVehiculo && cosas[c].id == idVehiculo; }

extern "C" int video_pon(int, GLuint*, int*, int*) { return 0; }     // escena.cpp lo pide; aqui no hay videos de prueba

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

// ---- animaciones de Red (MuseAnimations.xml) ----
struct Anim { const char* nom; int dirs, imgs; float fps; bool bucle; uint32_t w, h, n; std::vector<uint32_t> pos; std::vector<uint8_t> datos; const char* dir = "port1"; bool disco = false; int fd = -1; };      // disco: cada imagen se lee de la tarjeta al dibujarla
static std::vector<Anim> anims = {{"MuseIdle", 32, 60, 30, true}, {"MuseRun", 64, 38, 60, true}, {"MuseStop", 32, 15, 30, false}, {"MuseFidget", 16, 60, 30, false}};
enum { IDLE, RUN, STOP, FIDGET, ESPECIAL };
// animaciones de guion (anims.py): imagen y duracion en 1/60 s de cada paso, bucle y la que sigue (ChainTo)
struct AnimG { std::string nom, cadena; int vta; bool bucle, bloquea; std::vector<std::pair<int, int>> pasos; };
static std::vector<AnimG> animsG;
static int buscaAnimG(const std::string& n) { for (size_t i = 0; i < animsG.size(); i++) if (animsG[i].nom == n) return i; return -1; }
static const float ESCALA_VTA = .67f;
static bool cargaAnim(Anim& a) {
    char r[128]; snprintf(r, sizeof r, DIR "%s/%s.vta", a.dir, a.nom); FILE* f = fopen(r, "rb"); if (!f) { nota("no esta %s\n", r); return false; }
    uint32_t c[4]; if (fread(c, 4, 4, f) != 4 || c[0] != 0x31415456) { fclose(f); return false; }
    a.w = c[1]; a.h = c[2]; a.n = c[3]; a.pos.resize(a.n + 1); if (fread(a.pos.data(), 4, a.n + 1, f) != a.n + 1) { fclose(f); return false; }
    if (a.disco) {      // en memoria solo el indice
        fclose(f); a.fd = sceIoOpen(r, SCE_O_RDONLY, 0); if (a.fd < 0) return false; if (a.dirs == 1) a.imgs = a.n;
        nota("%s: %ux%u, %u imagenes, desde la tarjeta\n", a.nom, a.w, a.h, a.n); return a.n >= (uint32_t)(a.dirs * a.imgs);
    }
    a.datos.resize(a.pos[a.n] - a.pos[0]); size_t k = fread(a.datos.data(), 1, a.datos.size(), f); fclose(f);
    nota("%s: %ux%u, %u imagenes (%d x %d esperadas), %.1f MB\n", a.nom, a.w, a.h, a.n, a.dirs, a.imgs, a.datos.size() / 1048576.);
    if (a.dirs == 1) a.imgs = a.n;
    return k == a.datos.size() && a.n >= (uint32_t)(a.dirs * a.imgs);
}
// los datos comprimidos de una imagen: en memoria o leidos ahora
static const uint8_t* bytesDe(Anim& A, int i) {
    if (!A.disco) return &A.datos[A.pos[i] - A.pos[0]];
    static std::vector<uint8_t> b; int n = A.pos[i + 1] - A.pos[i]; b.assign(n, 0); sceIoPread(A.fd, b.data(), n, 16 + 4 * (A.n + 1) + (A.pos[i] - A.pos[0])); return b.data();
}
static GLuint texRed[3]; static int texSig, ultA = -1, ultI = -1; static uint64_t tsLz, tsGl; static std::vector<uint8_t> dxt;
static GLuint subeImagen(int a, int i) {           // descomprime una imagen y la sube (solo si cambia)
    if (a == ultA && i == ultI) return red.tex;
    Anim& A = anims[a]; int raw = (A.w / 4) * (A.h / 4) * 16; dxt.resize(raw);
    uint64_t q0 = us(); tsLz = tsGl = 0;
    if (lz4(bytesDe(A, i), A.pos[i + 1] - A.pos[i], dxt.data(), raw) != raw) { nota("imagen %d de %s mal\n", i, A.nom); return red.tex; }
    uint64_t q1 = us(); tsLz = q1 - q0;
    GLuint t = texRed[texSig]; texSig = (texSig + 1) % 3;
    glBindTexture(GL_TEXTURE_2D, t); glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, A.w, A.h, 0, raw, dxt.data());
    tsGl = us() - q1; ultA = a; ultI = i; return t;
}
static GLuint texFija;
static GLuint copiaImagen() {                       // la imagen que lleva Red ahora, en una textura que no se reutiliza (la Red que se queda al planear)
    if (ultA < 0) return red.tex; Anim& A = anims[ultA]; int raw = (A.w / 4) * (A.h / 4) * 16; dxt.resize(raw);
    if (lz4(bytesDe(A, ultI), A.pos[ultI + 1] - A.pos[ultI], dxt.data(), raw) != raw) return red.tex;
    if (!texFija) { glGenTextures(1, &texFija); glBindTexture(GL_TEXTURE_2D, texFija); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); }
    glBindTexture(GL_TEXTURE_2D, texFija); glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, A.w, A.h, 0, raw, dxt.data()); return texFija;
}

// ---- Red ----
static const float VEL = 335, GIRO = 1340 * 3.14159265f / 180, ZONA = .425f, SIN_ISO = sinf(.4636476f), COS_ISO = cosf(.4636476f);
// reparto del tiempo de cada fotograma: "reparto:" en el registro, cada 600 fotogramas (ms de media y el peor)
struct Crono { const char* n; uint64_t s, m; }; static std::vector<Crono> cronos;
static void cronoSuma(const char* n, uint64_t t) { for (auto& c : cronos) if (c.n == n || !strcmp(c.n, n)) { c.s += t; c.m = std::max(c.m, t); return; } cronos.push_back({n, t, t}); }
static std::string cronoInforme(int f) { std::string r = "reparto:"; char b[80]; for (auto& c : cronos) { if (c.s / (float)f >= 20 || c.m > 3000) { snprintf(b, sizeof b, " %s %.2f/%.1f", c.n, c.s / (1000.f * f), c.m / 1000.f); r += b; } c.s = c.m = 0; } return r + "\n"; }
#define CRONO(n, ...) { uint64_t q_ = us(); __VA_ARGS__; cronoSuma(n, us() - q_); }
#include "choque.h"
#include "texto.cpp"
#include "fx.cpp"
#include "sonido.cpp"
#include "guiones.cpp"
#include "combate.cpp"
#include "turn.cpp"
#include "poderes.cpp"
#include "funciones.cpp"
#ifdef __vita__
static double relojPiloto() { return 0; }
#else
static double relojPiloto() { return pcReloj; }      // PC: para saber que captura (pNNN) es cada momento
#endif
// piloto: andar hacia 'meta'; con una pared en medio, por el camino de la rejilla (iaCamino, rehecho cada 0,5 s)
static void pilotoHacia(V2 p, V2 meta, float dt, float& sx, float& sy) {
    static float tCam = 0; static std::vector<V2> cm; static V2 metaAnt{-1, -1};
    if (meta.x != metaAnt.x || meta.y != metaAnt.y) { metaAnt = meta; tCam = 0; cm.clear(); }
    float a = atan2f(-(meta.y - p.y), meta.x - p.x);
    if (!lineaLibre(p, meta)) { if ((tCam -= dt) <= 0) { tCam = .5f; cm = iaCamino(p, meta); }
        for (size_t k = std::min<size_t>(cm.size(), 12); k-- > 0;) if (lineaLibre(p, cm[k])) { a = atan2f(-(cm[k].y - p.y), cm[k].x - p.x); break; } }
    // empujando contra una esquina sin avanzar (visto en la Vita): 0,8 s a un lado, cada vez a uno distinto
    static V2 ant; static float parado = 0, desvio = 0; static int lado = 0; if (hypotf(p.x - ant.x, p.y - ant.y) > 25) { ant = p; parado = 0; } else if ((parado += dt) > 2) { parado = 0; desvio = .8f; lado++; }
    if (desvio > 0) { desvio -= dt; a += lado % 3 == 0 ? 3.14f : lado % 3 == 1 ? 1.57f : -1.57f; }
    sx = cosf(a); sy = sinf(a);
}
#include "hud.cpp"
#include "royce.cpp"
#include "terminal.cpp"
static void relanza(const std::string& m);
#include "mejora.cpp"
#include "limites.cpp"
#include "mejoras.cpp"
#include "mundo.cpp"
#include "mods.cpp"
#include "escenario.cpp"
#include "partida.cpp"
#include "recorrido.cpp"
static int numDir(float a, int dirs) {             // con el angulo isometrico inverso
    // imagen 0 = hacia la derecha y en sentido antihorario (comprobado sacando las imagenes de MuseRun.bik)
    float iso = angulo(atan2f(sinf(a) * COS_ISO, cosf(a) * SIN_ISO)), paso = 6.2831853f / dirs;
    return (int)((iso + paso / 2) / paso) % dirs;
}

// vita-elf-create (VitaSDK) se cae (corrupcion de memoria, codigo 0xC0000374) si el codigo acaba a menos de una pagina (4 KB) del inicio de los datos,
// que el enlazador pone en el siguiente multiplo de 64 KB. Este relleno empuja los datos al bloque siguiente. Si vuelve a pasar: comparar con
// arm-vita-eabi-readelf -l trjuego (fin del primer LOAD frente al inicio del segundo) y cambiar el tamano.
#ifdef __vita__
__attribute__((used, section(".text.rellenoVelf"))) static const unsigned char rellenoVelf[8192] = {1};
#endif
static void abortoAviso() { nota("ABORTO: excepcion sin capturar; monton usado %.1f de 112 MB\n", mallinfo().uordblks / 1048576.); notaVuelca(); abort(); }      // casi siempre, memoria agotada
int main() {
    std::set_terminate(abortoAviso);
    nota("--- prueba nueva --- (juego: hito 4, combate)\n");
    vglSetupRenderTargetScenesNum(1, 4);
    vglInitExtended(0, 960, 544, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE); vglWaitVblankStart(GL_TRUE);
    scePowerSetArmClockFrequency(444); scePowerSetBusClockFrequency(222); scePowerSetGpuClockFrequency(222); scePowerSetGpuXbarClockFrequency(166);
    pS = programa(vsS, fsS); pW = programa(vsS, fsW); pB = programa(vsB, fsB); uD = glGetUniformLocation(pB, "uD"); uU = glGetUniformLocation(pB, "uU"); pC = programa(vsC, fsC); pT = programa(vsC, fsT); preparaRadial(); nota("programas hechos\n");
    static const float q[20] = {-1, 1, 0, 0, 1, 1, 1, 0, 1, 1, -1, -1, 0, 0, 0, 1, -1, 0, 1, 0};
    glGenBuffers(1, &bufV); glGenBuffers(1, &bufI); glGenBuffers(1, &bufP); glGenBuffers(1, &bufF); glBindBuffer(GL_ARRAY_BUFFER, bufF); glBufferData(GL_ARRAY_BUFFER, sizeof q, q, GL_STATIC_DRAW);
    for (int i = 0; i < 3; i++) glEnableVertexAttribArray(i);
    glDisable(GL_CULL_FACE); nota("memorias hechas\n"); resolucion(960, 544); nota("resolucion hecha\n"); vista(1440);
    glGenTextures(3, texRed);
    for (GLuint t : texRed) { glBindTexture(GL_TEXTURE_2D, t); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); }
    nota("sombreadores listos\n"); eligeMapa(); if (mapaActual == "Showdown01") resolucion(720, 408);      // el duelo final no llega a 60 a 960x544 (la grafica; escenario e interfaz aparte: la interfaz sigue a 960)
    mapa = new Mapa; std::string carp = "mapas/" + mapaActual; bool nuevoSitio = rutaMapa("escena.bin", "").find("mapas/") != std::string::npos; carpetaEscena = nuevoSitio ? carp.c_str() : "port2";
    bool ok = carga(nuevoSitio ? "escena" : "Welcome01") && mapa->carga(rutaMapa("choques.bin", "port3/Welcome01_choques2.bin").c_str());
    anims.push_back({"MuseAttack", 32, 66, 60, false}); anims.back().dir = "port3";
    anims.push_back({"MuseBlink", 32, 130, 60, false}); anims.back().dir = "port3";        // Blink (MuseBlinkFireFast, MuseBlinkReturnToIdle)
    bool conCanto = false; if (mapaActual.compare(0, 5, "Stage") == 0 || mapaActual == "Farewell01") if (FILE* fc = fopen(DIR "port3/MuseSinging.vta", "rb")) { fclose(fc); conCanto = true; anims.push_back({"MuseSinging", 32, 110, 60, false}); anims.back().dir = "port3"; anims.back().disco = true; }      // 16 MB: solo donde se canta, y sin cargarla (en memoria, Stage01 pasaba de los 112 MB)
    const bool sinChaq = mapaActual == "Flashback01"; if (sinChaq) for (auto& k : {std::pair<const char*, int>{"MuseIdleNoJacket", 20}, {"MuseWalkNoJacket", 24}}) { anims.push_back({k.first, 32, k.second, 30, true}); anims.back().dir = "port3"; }
    // los videos de Red que tienen direcciones y se leen de la tarjeta al dibujarlos (VideosRed.txt: nombre, direcciones, imagenes por direccion)
    if (FILE* fv = fopen(DIR "port3/VideosRed.txt", "r")) { char v[64]; int di, im; while (fscanf(fv, "%63s %d %d", v, &di, &im) == 3) { if (mapaActual == "Monster01" && !strcmp(v, "MuseUppercut")) continue; anims.push_back({strdup(v), di, im, 60, false}); anims.back().dir = "port3"; anims.back().disco = true; } fclose(fv); } else nota("no esta VideosRed.txt\n");
    for (const char* fichero : {DIR "port3/AnimsFunciones.txt", DIR "port3/AnimsGuion.txt", DIR "port3/AnimsRed2.txt", DIR "port3/AnimsAtaque.txt", DIR "port3/AnimsPoderes.txt", DIR "port3/AnimsCanto.txt", DIR "port3/AnimsSinChaqueta.txt", DIR "port3/AnimsEspina.txt", DIR "port3/AnimsCuna.txt", DIR "port3/AnimsDuelo.txt", DIR "port3/AnimsFinal.txt"})
    if ((!conCanto && strstr(fichero, "AnimsCanto")) || (!sinChaq && strstr(fichero, "SinChaqueta")) || (mapaActual != "Monster01" && strstr(fichero, "Espina")) || (mapaActual != "Fairview01" && strstr(fichero, "Cuna")) || (mapaActual != "Showdown01" && strstr(fichero, "Duelo")) || (mapaActual != "Farewell01" && strstr(fichero, "AnimsFinal"))) continue; else if (FILE* fa = fopen(fichero, "r")) {      // las de guion, con su video (un solo angulo), y las de Crash() (MuseAttack, con direcciones)
        char nom[64], vid[64], cad[64]; int bu, bl, n;
        while (fscanf(fa, "%63s %63s %d %d %63s %d", nom, vid, &bu, &bl, cad, &n) == 6) {
            AnimG a; a.nom = nom; a.cadena = cad; a.bucle = bu; a.bloquea = bl; a.pasos.resize(n); for (auto& s : a.pasos) if (fscanf(fa, "%d %d", &s.first, &s.second) != 2) break;
            a.vta = -1; for (size_t k = 0; k < anims.size(); k++) if (vid == std::string(anims[k].nom)) a.vta = k;
            if (a.vta < 0) { anims.push_back({strdup(vid), 1, 1, 60, false}); anims.back().dir = "port3"; anims.back().disco = mapaActual != "Welcome01" && !sinChaq; a.vta = anims.size() - 1; }
            animsG.push_back(a);
        }
        fclose(fa);
    } else nota("no esta %s\n", fichero);
    for (auto& a : anims) ok = cargaAnim(a) && ok;
    nota("%d animaciones de guion\n", (int)animsG.size());
    if (!ok) { nota("faltan datos\n"); sceKernelExitProcess(0); }
    memoria("con todo");

    V2 p{23337.7f, 15255.0f}; int n0; std::string vehiculo;
    for (auto& k : cosas) if (k.tipo == 1 && k.activa && (k.nombre == "_PlayerUnit" || k.nombre.compare(0, 6, "Player") == 0)) { if (mapaActual != "Welcome01") p = {k.x, k.y}; if (k.nombre != "_PlayerUnit") { idVehiculo = k.id; vehiculo = k.nombre; } break; } V2 e0 = empuje(p, &n0);
    sonidoInicia(); iniciaUI(); capaUI = enviaUI; capaMundo = enviaMundo; cargaFuente(fuenteChica, "RalewaySemiBold22"); cargaFuente(fuenteGrande, "RalewaySemiBold32"); modsInicia(); cargaTextos("es"); cargaFx(); cargaHud(); cargaSubtitulos("es"); cargaUsables(); cargaIA();
    G.red = &p; uint64_t tg = us(); bool okG = guionesInicia(mapaActual.c_str()); limitesCarga(); fxUnidades(); aplicaMejoras(); if (idVehiculo) { int t = uniTipoDe(vehiculo); if (t >= 0) fxPon(uniTipos[t].gr, -1, uniTipos[t].esc); nota("vehiculo: %s\n", vehiculo.c_str()); } preparaIA(); preparaPoderes(); preparaFunciones(); nota("guiones %s en %.1f s; Red en (%.0f, %.0f)\n", okG ? "listos" : "SIN guiones", (us() - tg) / 1e6, p.x, p.y);
    nota("Red empieza en (%.1f, %.1f); toca %d obstaculos, empuje (%.1f, %.1f)\n", p.x, p.y, n0, e0.x, e0.y);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    float ang = 4.712389f, cosm = ang, tA = 0; int est = IDLE; uint32_t antes = 0; bool cerca = true;
    Tiempos r; uint64_t t0 = us(), tf = t0; double peor = 0, suma = 0, cpu = 0, tGui = 0; int f = 0, lentos = 0;
    static std::string lentosD; static uint64_t tsIni, tsRed, tsLog, tsUI;      // desglose de los fotogramas lentos (> 20 ms)
    notaDiferida = true;
    for (;;) {
        tsIni = us();
        SceCtrlData c; sceCtrlPeekBufferPositive(0, &c, 1); pruebaPaso(c); alCapturar = pruebaCaptura; uint32_t nuevo = c.buttons & ~antes; antes = c.buttons;
#ifndef __vita__
        if (pcSalir) modsSalir = true;          // PC: ventana cerrada o fin de DURACION
#endif
        if (modsNueva) { modsNueva = false; borraPartida(); relanza(""); }
        if (modsSalir) { notaDiferida = false; notaVuelca(); break; }
        // menu MODS: mientras esta abierto el juego no recibe mando ni avanza el tiempo
        static float dtMods = 0; { uint64_t tm = us(); static uint64_t tmA = tm; dtMods = std::min(.1f, (tm - tmA) / 1e6f); tmA = tm; }
        { static bool intentada = false; if (!mapaSiguiente.empty() && !intentada) { intentada = true; guardaPartida(mapaSiguiente); } partidaPaso(getenv("RECORRIDO") ? 1 / 60.f : dtMods); }      // en las pruebas del PC el tiempo del juego no es el del reloj
        bool enMods = modsPaso(nuevo, dtMods); cerca = modVista == 0;
        if (enMods) { nuevo = 0; c.buttons = 0; c.lx = c.ly = c.rx = c.ry = 128; }
        uint64_t ahora = us(); float dt = std::min(1 / 30.f, (ahora - tf) / 1e6f); tf = ahora;
#ifndef __vita__
        if (pcRapido) { dt = 1 / 60.f; for (int k = 0; k < 400 && pcSonReloj >= 0 && pcSonReloj < pcReloj - .1; k++) sceKernelDelayThread(100); } pcReloj = pcReloj + dt;          // PC: paso fijo, tan rapido como se pueda
#endif
        if (enMods) dt = 0; else dt = simulacion(dt);
        if (pausaImpacto > 0) { pausaImpacto -= dt; if (fase != F_EJECUTA) dt = 0; }          // ImpactPauseFrames: todo se para un momento al acertar
        const float dtR = royceTurno == 1 ? 0 : royceTurno == 2 ? dt * MUNDO_EJ : dt;      // el tiempo de Red: Royce, en su Turn(), la para o la frena
        // GamePadHandler: zona muerta 0,425 y despues siempre a toda velocidad; la cruceta tambien vale
        float sx = (c.lx - 128) / 127.5f, sy = (128 - c.ly) / 127.5f;
        if (sx * sx + sy * sy < ZONA * ZONA) {
            sx = sy = 0;
            if (c.buttons & SCE_CTRL_RIGHT) sx += 1; if (c.buttons & SCE_CTRL_LEFT) sx -= 1;
            if (c.buttons & SCE_CTRL_UP) sy += 1; if (c.buttons & SCE_CTRL_DOWN) sy -= 1;
        }
        // DisableInput de los guiones; L+R+SELECT lo salta (ayuda de pruebas)
        if (G.sinMando && !((c.buttons & SCE_CTRL_LTRIGGER) && (c.buttons & SCE_CTRL_RTRIGGER) && (c.buttons & SCE_CTRL_SELECT))) sx = sy = 0;
        // TRIANGULO: recorrido de prueba fijo (derecha, arriba, izquierda, abajo, diagonal), para capturas sin inyectar el stick
        static float demo = -1; const float TRAMO = 3; static const float ruta[5][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {.72f, .69f}};
        if (false && (nuevo & SCE_CTRL_TRIANGLE)) { demo = 0; nota("recorrido de prueba: empieza en %llu (hora del sistema), tramos de %.0f s\n", (unsigned long long)sceKernelGetSystemTimeWide(), TRAMO); }
        if (demo >= 0) { int k = (int)(demo / TRAMO); if (k < 5) { sx = ruta[k][0]; sy = ruta[k][1]; } else demo = -2; demo += dt; }
        // animacion de guion en marcha: Red no se mueve (DisableOwnerInput) hasta que acaba
        static int ag = -1; static size_t paso = 0; static float tPaso = 0;
        if (!G.animPedida.empty()) { std::string n = G.animPedida; G.animPedida.clear(); int k = buscaAnimG(n);
            if (k >= 0) { ag = k; paso = 0; tPaso = 0; } else { ag = -1; if (n != "MuseIdle" && n != "MuseRun") nota("  animacion sin datos: %s\n", n.c_str()); } }
        if (G.animParar) { G.animParar = false; ag = -1; }
        if (G.mirar >= 0) { ang = cosm = G.mirar; G.mirar = -1; }
        if (ag >= 0 && animsG[ag].bloquea) sx = sy = 0; else if (ag >= 0 && (sx || sy)) ag = -1;   // DisableOwnerInput; si no, moverse la corta
        if (G.redVa) {                  // Move de guion sobre Red: anda sola, sin choques, hasta el punto
            float dx = G.redMeta.x - p.x, dy = G.redMeta.y - p.y, dd = sqrtf(dx * dx + dy * dy), st = (G.redVaVel > 0 ? G.redVaVel : G.vel) * dt;      // sin Speed manda la velocidad del momento (al salir del apartamento de Elevators01 aun vale 0 cuando se pide el Move)
            if (dd <= st) { p = G.redMeta; G.redVa = false; } else { sx = dx / dd; sy = -dy / dd; p.x += dx / dd * st; p.y += dy / dd * st; }
            ag = -1;
        }
        // TRIANGULO: piloto de pruebas (el agente no envia CUADRADO; sustituye al recorrido fijo). Pulsa X cada 1,2 s mientras la intro tiene a Red sin mando; cuando la suelta,
        // la lleva hacia la primera pelea (Suppressor_Tutorial, 25987, 14217) y, si se atasca, prueba a rodear la pared
        static int piloto = -1; static float pT = 0, pX = 0, pLibre = 0, pAt = 0, pGiro = 0, pTGiro = 0; static bool pVio = false; static V2 pAnt; static int pIntentos = 0;
        static bool pVisto13 = false;     // ya se ha visto al grupo de la pelea de turno (fases 13 y 14)
        static bool pVuelta16 = false;     // fase 16: vuelto al candado 50827 tras resolver el artefacto
        static int pNot10 = 0;            // 0: primero la de noticias (40281); 1: luego la del tiempo (40280), que permite la emboscada
        static bool pPruebaN = false;      // CUADRADO: prueba de la pelea final (EnemyN, el Demolisher) sin el tramo de en medio
        static bool pilotoUsado = false;      // una vez por partida: despues TRIANGULO es Spark()
        if ((nuevo & (SCE_CTRL_TRIANGLE | SCE_CTRL_SQUARE)) && piloto < 0 && !pilotoUsado && pruebaPiloto && mapaActual == "Welcome01" && !cartas.count("ClusterbombGP")) { pilotoUsado = true; pPruebaN = (nuevo & SCE_CTRL_SQUARE) != 0; piloto = 0; pT = pX = pLibre = 0; pVio = false; nota("piloto: empieza%s\n", pPruebaN ? " (prueba: pelea final)" : ""); nuevo &= ~(SCE_CTRL_TRIANGLE | SCE_CTRL_SQUARE); }
        if (piloto >= 0) {
            pT += dt; bool bloq = G.sinMando || (ag >= 0 && animsG[ag].bloquea) || G.redVa; pVio |= bloq;
            if (piloto == 0) {
                pLibre = (!bloq && banderas["PlayerArmed"]) ? pLibre + dt : 0;      // con la espada (StartVideoGame) y sin escena que la bloquee
                // PlayerArmed llega antes del tiron final: seguir pulsando mientras este bloqueada
                if ((pX += dt) >= 1.2f && (!banderas["PlayerArmed"] || bloq)) { pX = 0; nuevo |= SCE_CTRL_CROSS; }
                if (pLibre > 1.5f && pPruebaN) {      // la pelea final tal cual la lanza el guion tras la puerta 974 (EndFightRevealPan: coloca a Red, los cubos y CommenceEndFight)
                    // el guion lleva a Red con Move (invisible y sin chocar); aqui se la coloca con Teleport en el mismo punto (40608)
                    if (luaL_dostring(L, "thread(EndFightRevealPan) Teleport({ Name = \"Player\", DestinationId = 40608 })")) { nota("piloto: EndFightRevealPan: %s\n", lua_tostring(L, -1)); lua_pop(L, 1); }
                    piloto = 14; pT = pX = 0; nota("piloto: prueba: EndFightRevealPan; pelea de EnemyN\n");
#ifndef __vita__
                    nota("piloto: reloj del PC %.1f s\n", pcReloj);
#endif
                }
                else if (pLibre > 1.5f) { piloto = 1; pT = 0; pAnt = p; pAt = 0; nota("piloto: Red libre en (%.0f, %.0f); va a la primera pelea\n", p.x, p.y); }
                if (pT > 60) { piloto = -1; nota("piloto: la intro no suelta a Red en 60 s\n"); }
            } else if (piloto == 2 || piloto == 3) {      // 2: la pelea del grupo EnemyI (X cada 0,9 s cerca; a por los huevos). 3: romper un cubo de VirusExpandB
                const char* grupo = piloto == 2 ? "EnemyI" : "VirusExpandB"; int e = -1; float mejor = 1e9f; bool hayGrupo = false;
                for (int k : porNombre[grupo]) if (sigueViva(k)) { hayGrupo = true; if (piloto == 3 && !obsViva(k)) continue; if (vivas[k].huevo >= 0 && vivas[k].aire) continue;
                    float d2 = (cosas[k].x - p.x) * (cosas[k].x - p.x) + (cosas[k].y - p.y) * (cosas[k].y - p.y); if (d2 < mejor) { mejor = d2; e = k; } }
                static int rotosAntes = 0;
                { static float pD = 0; if ((pD += dt) > 3) { pD = 0; nota("piloto: fase %d, Red (%.0f, %.0f), objetivo %d (%s) a %.0f, bloq %d (sinMando %d, anim %s, redVa %d), fase %s\n", piloto, p.x, p.y, e >= 0 ? cosas[e].id : -1, e >= 0 ? cosas[e].nombre.c_str() : "-", e >= 0 ? sqrtf(mejor) : -1.f, (int)bloq, (int)G.sinMando, ag >= 0 ? animsG[ag].nom.c_str() : "-", (int)G.redVa, NOM_FASE[fase]); } }
                if (piloto == 2 && !hayGrupo) { nota("piloto: grupo EnemyI acabado en %.1f s; %d golpes, %d huevos recogidos, Red %.0f\n", pT, golpesG, huevosCogidos, redVida); lua_getglobal(L, "newGamePlus"); bool plus = lua_toboolean(L, -1); lua_pop(L, 1); piloto = plus ? 4 : 3; pT = pX = 0; rotosAntes = muertesG; }      // en Recursion el guion no saca los cubos del tutorial
                else if (piloto == 3 && muertesG > rotosAntes) { nota("piloto: cubo roto en %.1f s; va a usar 40161 (empieza la pelea de Turn())\n", pT); piloto = 4; pT = pX = 0; }
                else if (pT > (piloto == 2 ? 90 : 25)) { nota("piloto: %s no acaba en %.0f s; %d golpes, Red %.0f\n", grupo, pT, golpesG, redVida); piloto = -1; }
                else if (!bloq && e >= 0) {
                    float dx = cosas[e].x - p.x, dy = cosas[e].y - p.y, dd = sqrtf(dx * dx + dy * dy), cerca = vivas[e].huevo >= 0 ? 10 : vivas[e].obs >= 0 ? 150 : 180;
                    if (dd > cerca) { float a = atan2f(-dy, dx); sx = cosf(a); sy = sinf(a); }
                    else if (vivas[e].huevo < 0 && (pX += dt) >= .9f) { pX = 0; nuevo |= SCE_CTRL_CROSS; ang = cosm = angulo(atan2f(-dy, dx)); }      // se gira hacia el, como con la palanca
                }
            } else if (piloto == 4 || piloto == 5) {
                // 4: ir a 40161 y usarlo (OnUsed 40161 enciende EnemyL y el guion pone Turn() solo). 5: el tutorial de Turn() y la pelea con EnemyL
                auto hacia = [&](V2 q, float cerca) { float dx = q.x - p.x, dy = q.y - p.y, dd = sqrtf(dx * dx + dy * dy); if (dd > cerca) { float a = atan2f(-dy, dx); sx = cosf(a); sy = sinf(a); } return dd; };
                auto masCerca = [&](const char* g, bool vivo) { int e = -1; float mejor = 1e18f; for (int k : porNombre[g]) { if (vivo ? !sigueViva(k) : !cosas[k].activa) continue;
                    float d2 = (cosas[k].x - p.x) * (cosas[k].x - p.x) + (cosas[k].y - p.y) * (cosas[k].y - p.y); if (d2 < mejor) { mejor = d2; e = k; } } return e; };
                static float pR = 0; pR += dt;
                if (piloto == 4) {
                    auto it = porId.find(40161);
                    if (it == porId.end()) { nota("piloto: no hay 40161\n"); piloto = -1; }
                    else if (banderas["BeginFirstCombat"] || fase != F_NADA) { nota("piloto: empieza la pelea de Turn() en %.1f s (fase %s)\n", pT, NOM_FASE[fase]); piloto = 5; pT = pX = 0; }
                    else if (pT > 40) { nota("piloto: no llega a usar 40161 en 40 s; Red (%.0f, %.0f)\n", p.x, p.y); piloto = -1; }
                    else if (!bloq && p.x < 26280) hacia({26333, 14152}, 20);      // en Recursion no ha ido a por el cubo: primero rodea la fachada
                    else if (!bloq) { float dd = hacia(lugar(it->second), 60); if (dd <= 200 && (pX += dt) >= 1) { pX = 0; nuevo |= SCE_CTRL_CROSS; } }
                } else {
                    bool queda = false; for (int k : porNombre["EnemyL"]) if (sigueViva(k)) queda = true;
                    static int ataquesTurno = 0; static float pDiag = 0;
                    // objetivo: lo vivo de EnemyL mas cercano; con huevos = true, un huevo en el suelo a menos de 700 va antes (si nace, otro Suppressor)
                    auto objetivo = [&](bool huevos) { int e = -1, h = -1; float me = 1e18f, mh = 700 * 700;
                        for (int k : porNombre["EnemyL"]) { if (!sigueViva(k)) continue; float d2 = (cosas[k].x - p.x) * (cosas[k].x - p.x) + (cosas[k].y - p.y) * (cosas[k].y - p.y);
                            if (vivas[k].huevo >= 0) { if (huevos && !vivas[k].aire && d2 < mh) { mh = d2; h = k; } } else if (uniViva(k) && d2 < me) { me = d2; e = k; } }
                        return h >= 0 ? h : e; };
                    // avanzar hacia q; si en 0,5 s apenas se mueve, se desvia 1,2 s hacia un lado y luego hacia el otro, cada vez mas (como la fase 1)
                    static float aT = 0, aGiro = 0, aTGiro = 0; static V2 aAnt; static int aIntentos = 0;
                    auto avanza = [&](V2 q, float cerca) { float dx = q.x - p.x, dy = q.y - p.y, dd = sqrtf(dx * dx + dy * dy);
                        if (dd <= cerca) { aT = 0; aAnt = p; return dd; }
                        float a = atan2f(-dy, dx) + (aTGiro > 0 ? aGiro : 0); sx = cosf(a); sy = sinf(a); aTGiro -= dt;
                        if ((aT += dt) >= .5f) { float av = sqrtf((p.x - aAnt.x) * (p.x - aAnt.x) + (p.y - aAnt.y) * (p.y - aAnt.y));
                            if (av < G.vel * .5f * .25f && !(fase == F_PLANEA && barra <= 0)) { aIntentos++; aGiro = (aIntentos & 1 ? 1 : -1) * (0.8f + 0.4f * (aIntentos / 2 % 3)); aTGiro = 1.2f; }
                            aT = 0; aAnt = p; }
                        return dd; };
                    if ((pDiag += dt) > 3) { pDiag = 0; std::string no; for (auto& x : controlNo) no += x + " ";
                        nota("piloto: fase %s, Red (%.0f, %.0f), vel %.0f, sinMando %d, bloq %d, banderas Tut %d Mov %d Ata %d, puntos %d, apagados: %s\n", NOM_FASE[fase], p.x, p.y, G.vel, (int)G.sinMando, (int)bloq,
                             (int)banderas["FocusTutorial"], (int)banderas["FocusTutorialLookingForMove"], (int)banderas["FocusTutorialLookingForAttack"], (int)porNombre["FocusMovePoints"].size(), no.c_str());
                        std::string v; int n = 0; for (int k : porNombre["EnemyL"]) if (sigueViva(k) && n++ < 8) { char b[96]; snprintf(b, sizeof b, " %s%u(%.0f,%.0f)%s", vivas[k].huevo >= 0 ? "huevo" : "", cosas[k].id, cosas[k].x, cosas[k].y, vivas[k].huevo >= 0 && vivas[k].aire ? "aire" : ""); v += b; }
                        nota("piloto: quedan en EnemyL %d:%s | Red %.0f, barra %.0f\n", n, v.c_str(), redVida, barra); }
                    if (!queda && pT > 3) { nota("piloto: EnemyL acabado en %.1f s; %s; Red %.0f\n", pT, turnoInforme().c_str() + 2, redVida); piloto = 6; pT = 0; }
                    else if (pT > 150) { nota("piloto: EnemyL no acaba en 150 s; %s; Red %.0f\n", turnoInforme().c_str() + 2, redVida); piloto = -1; }
                    else if (fase == F_PLANEA) {
                        if (G.sinMando || bloq) pR = 0;
                        else if (banderas["FocusTutorialLookingForMove"]) { int e = masCerca("FocusMovePoints", false); if (e >= 0) hacia(lugar(e), 5); pR = 0; }
                        else if (banderas["FocusTutorialLookingForAttack"]) { int e = masCerca("EnemyL", true); if (e >= 0) { V2 q = lugar(e); float a = atan2f(-(q.y - p.y), q.x - p.x); sx = cosf(a) * .01f; sy = sinf(a) * .01f; }
                            if ((pX += dt) >= 1) { pX = 0; nuevo |= (controlSi("Attack2") && !controlSi("Attack1")) ? SCE_CTRL_SQUARE : SCE_CTRL_CROSS; } pR = 0; }
                        else if (banderas["FocusTutorial"]) { if (pR > 3) { pR = 0; nuevo |= SCE_CTRL_RTRIGGER; nota("piloto: R para ejecutar (tutorial)\n"); } }
                        else {          // fuera del tutorial: acercarse al enemigo mas cercano, Crash, Breach si llega la barra, y ejecutar
                            int e = objetivo(false);
                            float dd = e >= 0 ? avanza(lugar(e), 140) : 1e9f;
                            static bool probado = false; static float pU = 0; pU = ataquesTurno == 1 ? pU + dt : 0;      // pU: su propio reloj (con pX, el Breach llegaba antes)
                            if (!probado && ataquesTurno == 1 && pU >= .3f) { pX = 0; probado = true; ataquesTurno = 0; nuevo |= SCE_CTRL_LTRIGGER; nota("piloto: prueba Deshacer (barra %.0f, %d ataques)\n", barra, (int)std::count_if(plan.begin(), plan.end(), [](const PasoPlan& q) { return q.arma >= 0; })); }
                            else if (e >= 0 && dd <= 150 && ataquesTurno == 0 && barra >= COSTE_CRASH && (pX += dt) >= .3f) { pX = 0; nuevo |= SCE_CTRL_CROSS; ataquesTurno++; }
                            else if (e >= 0 && dd <= 150 && ataquesTurno == 1 && barra >= BREACH_COSTE && (pX += dt) >= .3f) { pX = 0; nuevo |= SCE_CTRL_SQUARE; ataquesTurno++; }
                            else if (ataquesTurno >= 2 || (ataquesTurno == 1 && barra < BREACH_COSTE) || barra < COSTE_CRASH || e < 0 || pR > 4) { if (pR > .4f) { pR = 0; nuevo |= SCE_CTRL_RTRIGGER; } }
                        }
                    } else if (!bloq) {
                        ataquesTurno = 0;
                        int e = objetivo(true); bool huevo = e >= 0 && vivas[e].huevo >= 0;
                        float dd = e >= 0 ? avanza(lugar(e), huevo ? 5 : 160) : 1e9f;
                        if (!huevo && e >= 0 && puedeTurn() && dd < 450 && pR > 1) { pR = 0; nuevo |= SCE_CTRL_RTRIGGER; }
                        else if (!huevo && e >= 0 && dd <= 175 && fase == F_NADA && (pX += dt) >= .9f) { pX = 0; nuevo |= SCE_CTRL_CROSS; }
                        else if (e >= 0 && dd > 175 && aTGiro > 0 && fase == F_NADA && (pX += dt) >= .9f) { pX = 0; V2 q = lugar(e); float a = atan2f(-(q.y - p.y), q.x - p.x); sx = cosf(a) * .5f; sy = sinf(a) * .5f; nuevo |= SCE_CTRL_CROSS; }      // parada por columnas: las rompe
                    }
                }
            } else if (piloto == 6) {      // prueba del ultimo aliento: con Turn() listo, un golpe que dejaria a Red a 0
                static int paso6 = 0;
                if (paso6 == 0 && fase == F_NADA && pT > 1) { if (puedeTurn() || pT > 20) { float v = redVida; danaRed(redVida + 5); paso6 = 1; pT = 0;
                    nota("piloto: ultimo aliento: golpe de %.0f con vida %.0f -> vida %.1f, fase %s, pide Turn %d\n", v + 5, v, redVida, NOM_FASE[fase], (int)pideTurn); } }
                else if (paso6 == 1 && pT > 1) { nota("piloto: tras el ultimo aliento: fase %s, vida %.1f\n", NOM_FASE[fase], redVida); if (fase == F_PLANEA) nuevo |= SCE_CTRL_RTRIGGER; paso6 = 2; piloto = 7; pT = pX = 0; redVida = 100; nota("piloto: Red vuelve a 100 de vida (la prueba la dejo a 1)\n"); }
            } else if (piloto == 17) {
                // tras la pelea final: la subida de nivel abre CardBuyScreen (X toma la carta marcada) y, si sale, HandScreen (CIRCULO la cierra)
                static float pD17 = 0; if ((pD17 += dt) > 3) { pD17 = 0; nota("piloto: fase 17 a los %.0f s: menu %d, tienda %d, guardadas %d, sinMando %d\n", pT, menuMejora, (int)tienda.size(), (int)guardadas.size(), (int)G.sinMando); }
                // en HandScreen, con Bounce() (Jumper) y Mask() (Hide) guardadas: DERECHA DERECHA ABAJO X (Jumper a TRIANGULO), IZQUIERDA X (Hide a CUADRADO), CIRCULO
                static int pMano = 0; static const uint32_t SEQ_MANO[] = {SCE_CTRL_RIGHT, SCE_CTRL_RIGHT, SCE_CTRL_DOWN, SCE_CTRL_CROSS, SCE_CTRL_LEFT, SCE_CTRL_CROSS, SCE_CTRL_CIRCLE};
                bool conBM = std::count(guardadas.begin(), guardadas.end(), "Jumper") + std::count(guardadas.begin(), guardadas.end(), "Hide") == 2 || (pMano > 0 && pMano < 7);
                if (menuMejora == 2 && conBM && (pX += dt) >= .6f) { pX = 0; nuevo |= SEQ_MANO[pMano]; nota("piloto: HandScreen: boton %d de 7\n", pMano + 1); if (++pMano >= 7) nota("piloto: mano tras HandScreen:%s", mejoraInforme().c_str()); }
                else if (menuMejora && !(menuMejora == 2 && conBM) && (pX += dt) >= 1.5f) { pX = 0; nuevo |= menuMejora == 1 ? SCE_CTRL_CROSS : SCE_CTRL_CIRCLE; nota("piloto: mejora: %s\n", menuMejora == 1 ? "X" : "CIRCULO"); }
                // luego: el punto de acceso 40247 (TransistorUpgraded; abre HandScreen) y el candado 40496, que lanza la pelea EnemyP
                static int paso17 = 0; bool libre17 = !menuMejora && !bloq && fase == F_NADA && !G.sinMando;
                V2 meta17 = paso17 == 0 ? V2{36867, 12184} : V2{35720, 12035}; float d17 = hypotf(meta17.x - p.x, meta17.y - p.y);
                bool hayP = false; for (int k : porNombre["EnemyP"]) if (sigueViva(k) && cosas[k].activa) hayP = true;
                if (hayP) { nota("piloto: EnemyP activo; %s", mejoraInforme().c_str()); piloto = 18; pT = pX = 0; pVisto13 = false; }
                else if (pT > 120) { nota("piloto: fase 17 sin avanzar; paso %d; %s", paso17, mejoraInforme().c_str()); piloto = -1; }
                else if (guardadas.size() >= 2 && libre17) {
                    if (paso17 == 0 && banderas["TransistorUpgraded"]) { paso17 = 1; nota("piloto: TransistorUpgraded; va al candado 40496\n"); }
                    else { if (d17 > 120) pilotoHacia(p, meta17, dt, sx, sy); if (d17 < 170 && (pX += dt) >= 1) { pX = 0; nuevo |= SCE_CTRL_CROSS; nota("piloto: X junto a %d (a %.0f)\n", paso17 ? 40496 : 40247, d17); } } }
            } else if (piloto == 19) {
                // salida: el boton 40559 (zSceneChanger a la sala de la moto, 40615) y la moto 40547 (MapLoader("Cycle01") -> LoadMap)
                static int paso19 = 0; bool libre19 = !bloq && fase == F_NADA && !G.sinMando;
                V2 meta = paso19 == 0 ? V2{35666, 11965} : V2{15363, 6594}; float dd = hypotf(meta.x - p.x, meta.y - p.y);
                { static float pD19 = 0; if ((pD19 += dt) > 3) { pD19 = 0; nota("piloto: fase 19, paso %d, Red (%.0f, %.0f) a %.0f, sinMando %d, mapa siguiente '%s'\n", paso19, p.x, p.y, dd, (int)G.sinMando, mapaSiguiente.c_str()); } }
                if (!mapaSiguiente.empty()) { nota("piloto: LoadMap %s en %.1f s: fin de Welcome01\n", mapaSiguiente.c_str(), pT); piloto = -1; }
                else if (pT > 90) { nota("piloto: fase 19 sin avanzar; paso %d\n", paso19); piloto = -1; }
                else if (paso19 == 0 && hypotf(16344 - p.x, 6508 - p.y) < 600) { paso19 = 1; nota("piloto: en la sala de la moto en %.1f s\n", pT); }
                else if (libre19) { if (dd > 120) pilotoHacia(p, meta, dt, sx, sy); if (dd < 170 && (pX += dt) >= 1) { pX = 0; nuevo |= SCE_CTRL_CROSS; nota("piloto: X junto a %d (a %.0f)\n", paso19 ? 40547 : 40559, dd); } }
            } else if (piloto == 16) {
                // tras el Popper: candado 40162 (abre 40168 y el iman 40486 lleva al pasillo, 925), el artefacto del virus (candado 50827 hasta ContraptionLineOK),
                // el cuerpo 50776 (Blink), dos Blink de prueba y la puerta 974 (pelea final)
                static int paso16 = 0; static float tB16 = 0; static int nB16 = 0;
                static const V2 metas16[] = {{34186, 10532}, {31934, 4599}, {32720, 4285}, {32900, 4250}, {33303, 4136}};
                V2 meta = metas16[std::min(paso16, 4)]; float dx = meta.x - p.x, dy = meta.y - p.y, dd = sqrtf(dx * dx + dy * dy);
                bool listo = !bloq && fase == F_NADA && !G.sinMando;
                { static float pD16 = 0; if ((pD16 += dt) > 3) { pD16 = 0; nota("piloto: fase 16, paso %d, Red (%.0f, %.0f) a %.0f, bloq %d, sinMando %d, Blink %d\n", paso16, p.x, p.y, dd, (int)bloq, (int)G.sinMando, (int)cartas.count("Blink")); } }
                if (pT > 90) { nota("piloto: fase 16 sin avanzar; Red (%.0f, %.0f), paso %d\n", p.x, p.y, paso16); piloto = -1; }
                else if (paso16 == 0) { float d925 = hypotf(30830 - p.x, 5419 - p.y);
                    if (d925 < 600) { nota("piloto: en el pasillo (925) en %.1f s\n", pT); paso16 = 1; pT = 0; }
                    else if (listo) { if (dd > 120) pilotoHacia(p, meta, dt, sx, sy); if (dd < 170 && (pX += dt) >= 1) { pX = 0; nuevo |= SCE_CTRL_CROSS; nota("piloto: X junto al candado 40162 (a %.0f)\n", dd); } } }
                else if (paso16 == 1) { static int pU16 = 0; static float pR16 = 0; pR16 += dt;
                    auto ia = porId.find(50827), ib = porId.find(50826); bool hay = ia != porId.end() && ib != porId.end();
                    if (banderas["ContraptionLineOK"]) { nota("piloto: artefacto del virus resuelto en %.1f s (%s)\n", pT, pU16 >= 2 ? "con Turn()" : "candado a candado"); paso16 = 2; pT = 0; }
                    else if (hay && pT < 40 && fase == F_PLANEA && !G.sinMando) {        // planear: 50827, 50826 y ejecutar
                        V2 q = lugar(pU16 == 0 ? ia->second : ib->second); float dq = hypotf(q.x - p.x, q.y - p.y);
                        if (pU16 < 2 && dq > 70) { float a = atan2f(-(q.y - p.y), q.x - p.x); sx = cosf(a); sy = sinf(a); }
                        else if (pU16 < 2 && pR16 > .4f) { pR16 = 0; nuevo |= SCE_CTRL_CROSS; nota("piloto: Turn(): usar %d planeado (barra %.0f)\n", pU16 ? 50826 : 50827, barra); pU16++; }
                        else if (pU16 >= 2 && pR16 > .6f) { pR16 = 0; nuevo |= SCE_CTRL_RTRIGGER; nota("piloto: Turn(): ejecuta los dos candados\n"); pU16 = 3; }
                        if (barra <= 5 && pU16 < 2 && pR16 > .6f) { pR16 = 0; nuevo |= SCE_CTRL_RTRIGGER; pU16 = 0; } }
                    else if (hay && pT < 40 && listo && dd <= 200 && puedeTurn() && pR16 > 1.5f) { pR16 = 0; pU16 = 0; nuevo |= SCE_CTRL_RTRIGGER; nota("piloto: R junto al artefacto\n"); }
                    else if (listo && (pT >= 40 || !hay || dd > 200)) { if (dd > 90) pilotoHacia(p, meta, dt, sx, sy); else if ((pX += dt) >= 2) { pX = 0; nuevo |= SCE_CTRL_CROSS; nota("piloto: X en el candado 50827\n"); } } }
                else if (paso16 == 2 && !pVuelta16 && porId.count(50827)) {      // tras el Turn() Red queda junto a 50826: vuelve al 50827, desde donde sigue el camino
                    V2 q = lugar(porId[50827]); if (hypotf(q.x - p.x, q.y - p.y) < 90 || pT > 15) { pVuelta16 = true; nota("piloto: de vuelta en el candado 50827 (%.1f s)\n", pT); } else if (listo) pilotoHacia(p, q, dt, sx, sy); }
                else if (paso16 == 2) { if (cartas.count("Blink") && listo) { nota("piloto: Blink conseguido en %.1f s\n", pT); paso16 = 3; pT = 0; }
                    else if (listo) { if (dd > 90) pilotoHacia(p, meta, dt, sx, sy); else if ((pX += dt) >= 1) { pX = 0; nuevo |= SCE_CTRL_CROSS; nota("piloto: X junto al cuerpo 50776 (a %.0f)\n", dd); } } }
                else if (paso16 == 3) { if (listo && (tB16 += dt) > 1.5f) { tB16 = 0; float a = nB16 % 2 ? 3.1416f : 0; sx = cosf(a); sy = sinf(a); nuevo |= SCE_CTRL_CIRCLE;
                        nota("piloto: Blink %d desde (%.0f, %.0f); reloj %.1f s\n", nB16 + 1, p.x, p.y, relojPiloto()); if (++nB16 >= 2) paso16 = 4; } }
                else if (paso16 == 4) { if (tB16 < 2) { tB16 += dt; if (tB16 >= 2) nota("piloto: tras los Blink, Red en (%.0f, %.0f); %d saltos\n", p.x, p.y, blinksG); }
                    else if (hypotf(33303 - p.x, 4136 - p.y) > 1500 && pT > 5) { nota("piloto: puerta 974 cruzada en %.1f s; Red (%.0f, %.0f); pelea final\n", pT, p.x, p.y); piloto = 14; pT = pX = 0; pVisto13 = false; }
                    else if (listo) { if (dd > 90) pilotoHacia(p, meta, dt, sx, sy); else if ((pX += dt) >= 1) { pX = 0; nuevo |= SCE_CTRL_CROSS; nota("piloto: X junto a la puerta 974 (a %.0f)\n", dd); } } }
            } else if (piloto == 15) {
                // tras EnemyO: el cubo de la carta sube del cuerpo 50775; usarlo (X) da Spark() (UnlockPower); luego, de vuelta al principio del camino a la terminal
                static int paso15 = 0; static float pCam15 = 0; static std::vector<V2> cm15;
                V2 meta = paso15 < 2 ? V2{31602, 12215} : V2{30748, 12340}; float dx = meta.x - p.x, dy = meta.y - p.y, dd = sqrtf(dx * dx + dy * dy);
                auto anda15 = [&]() { float a = atan2f(-dy, dx);
                    if (!lineaLibre(p, meta)) { if ((pCam15 -= dt) <= 0) { pCam15 = .5f; cm15 = iaCamino(p, meta); }
                        for (size_t k = std::min<size_t>(cm15.size(), 12); k-- > 0;) if (lineaLibre(p, cm15[k])) { a = atan2f(-(cm15[k].y - p.y), cm15[k].x - p.x); break; } }
                    sx = cosf(a); sy = sinf(a); };
                { static float pD15 = 0; if ((pD15 += dt) > 3) { pD15 = 0; nota("piloto: fase 15, paso %d, Red (%.0f, %.0f) a %.0f, bloq %d, sinMando %d, Spark %d\n", paso15, p.x, p.y, dd, (int)bloq, (int)G.sinMando, (int)cartas.count("ClusterbombGP")); } }
                if (pT > 60) { nota("piloto: fase 15 sin avanzar; Red (%.0f, %.0f), paso %d\n", p.x, p.y, paso15); piloto = -1; }
                else if (paso15 == 0) { if (!bloq && fase == F_NADA) { if (dd > 90) anda15(); else paso15 = 1; } }
                else if (paso15 == 1) { if (cartas.count("ClusterbombGP") && !G.sinMando && !bloq) { nota("piloto: Spark() conseguido en %.1f s; reloj %.1f s\n", pT, relojPiloto()); paso15 = 2; }
                    else if (!bloq && !G.sinMando && (pX += dt) >= 1) { pX = 0; nuevo |= SCE_CTRL_CROSS; nota("piloto: X junto al cuerpo 50775 (a %.0f)\n", dd); } }
                else if (paso15 == 2) { if (!bloq && fase == F_NADA) { if (dd > 60) anda15(); else { piloto = 10; pT = pX = 0; nota("piloto: de vuelta; va a la terminal 40280\n"); } } }
            } else if ((piloto >= 7 && piloto <= 14) || piloto == 18) {
                // hito 7: 7 volver a la cerradura 40161 y usarla (VirusLockCheckAdvanced: enemyLDestroyed; el iman 40260 sube a la azotea), 8 andar por la azotea
                // hasta el boton 40272 y usarlo (baja junto a las terminales; CheckCameraSpecial(50162) pone el modo combate), 9 la pelea de EnemyO (hasta acabarla
                // las terminales siguen apagadas: CombatModeOn las apaga), 10 ir a la terminal del tiempo 40280 y usarla
                static int pPaso = 0; static float pVisto = 0; static V2 pIni;
                static const V2 ruta7[] = {{27359, 12989}}, ruta8[] = {{29588, 10244}, {29614, 10166}}, ruta9[] = {{30748, 12340}, {30508, 12052}, {30220, 11596}, {30185, 11524}};      // camino del plano (plano.cpp) desde la pelea de EnemyO
                const V2* ruta = piloto == 7 ? ruta7 : piloto == 8 ? ruta8 : ruta9; int nr = piloto == 7 ? 1 : piloto == 8 ? 2 : 4;      // la 10 usa ruta9; la 9 no anda por ruta
                bool quedaO = false; int eO = -1; float mO = 1e18f; const char* grupoP = piloto == 18 ? "EnemyP" : piloto == 14 ? "EnemyN" : piloto == 13 ? "EnemyM" : piloto == 11 ? "EnemyG" : "EnemyO";      // 11: la emboscada de Speeder (EnemyG)
                static bool pCerca11 = false; if (piloto == 11 && !pCerca11) { float dx = 30283 - p.x, dy = 12130 - p.y; if (dx * dx + dy * dy < 150 * 150) { pCerca11 = true; pT = 0; nota("piloto: junto a 40309 (la emboscada); empieza la pelea de EnemyG\n"); } }
                for (int k : porNombre[grupoP]) if (sigueViva(k)) { quedaO = true; if (vivas[k].huevo >= 0 && vivas[k].aire) continue; float d2 = (cosas[k].x - p.x) * (cosas[k].x - p.x) + (cosas[k].y - p.y) * (cosas[k].y - p.y); if (d2 < mO) { mO = d2; eO = k; } }
                if ((piloto == 13 || piloto == 14 || piloto == 18) && quedaO) pVisto13 = true;
                static int pEnt = -1; if (pEnt != piloto) { pEnt = piloto; pPaso = 0; pVisto = 0; pIni = p; }
                bool salto = fabsf(p.x - pIni.x) + fabsf(p.y - pIni.y) > 500; pIni = p;     // el ascensor teletransporta a Red de un fotograma a otro
                static float pDiag7 = 0; if ((pDiag7 += dt) > 2) { pDiag7 = 0; nota("piloto: fase %d, Red (%.0f, %.0f), paso %d, sinMando %d, va %d a (%.0f, %.0f), vel %.0f\n", piloto, p.x, p.y, pPaso, (int)G.sinMando, (int)G.redVa, G.redMeta.x, G.redMeta.y, G.vel);
                    if (piloto == 10) { auto it = porId.find(40280); int c = it == porId.end() ? -1 : it->second; auto al = c >= 0 ? alcances.find(cosas[c].nombre) : alcances.end();
                        int u = usableCerca(p, false); nota("piloto: 40280: indice %d, activa %d, apagada %d, nombre %s, alcance %.0f, en la lista %d; usable cerca: %d (%u)\n", c, c >= 0 ? cosas[c].activa : -1, c >= 0 ? (int)noUsables.count(c) : -1,
                            c >= 0 ? cosas[c].nombre.c_str() : "-", al != alcances.end() ? al->second.dist : -1.f, c >= 0 ? (int)(std::find(conOnUsed.begin(), conOnUsed.end(), c) != conOnUsed.end()) : -1, u, u >= 0 ? cosas[u].id : 0); } }
                if (salto && piloto < 9) { nota("piloto: %s en %.1f s; Red en (%.0f, %.0f)\n", piloto == 7 ? "sube a la azotea" : "baja a las terminales", pT, p.x, p.y); piloto++; pT = pX = 0; }
                else if (pT > (piloto >= 10 ? 120 : 60)) { nota("piloto: fase %d sin avanzar; Red (%.0f, %.0f), paso %d, sinMando %d, fase %s\n", piloto, p.x, p.y, pPaso, (int)G.sinMando, NOM_FASE[fase]); piloto = -1; }
                else if (piloto == 9 && !quedaO) { nota("piloto: EnemyO acabado en %.1f s; Red %.0f; va al cuerpo 50775 (Spark)\n", pT, redVida); piloto = 15; pT = pX = 0; }
                else if (piloto == 11 && pCerca11 && !quedaO && pT > 3) { nota("piloto: EnemyG acabado en %.1f s; Red %.0f; va al poster (1252)\n", pT, redVida); piloto = 12; pT = pX = 0;
                    { std::map<std::string, int> fv; for (auto& v : fxVivas) if (v.fijo) fv[fxAnims[v.a].nom + (fxLargo(fxAnims[v.a]) <= 0 ? "(bucle)" : "")]++; for (auto& q : fv) nota("piloto: efecto fijo vivo: %s x%d\n", q.first.c_str(), q.second); }
                    for (size_t k = 0; k < cosas.size(); k++) { float ex = cosas[k].x - p.x, ey = cosas[k].y - p.y; if (cosas[k].activa && k < vivas.size() && (vivas[k].tipo >= 0 || vivas[k].huevo >= 0) && ex * ex + ey * ey < 900 * 900)
                        nota("piloto: cerca: %u %s en (%.0f, %.0f): tipo %d, huevo %d, vida %.0f, fin %.2f\n", cosas[k].id, cosas[k].nombre.c_str(), cosas[k].x, cosas[k].y, vivas[k].tipo, vivas[k].huevo, vivas[k].vida, vivas[k].fin); } }
                else if (piloto == 11 && !pCerca11) { if (!bloq && fase == F_NADA) pilotoHacia(p, {30283, 12130}, dt, sx, sy); }
                else if (piloto == 14 && pVisto13 && !quedaO && pT > 3) { nota("piloto: EnemyN (Demolisher) acabado en %.1f s; Red %.0f; espera la mejora\n", pT, redVida); piloto = 17; pT = pX = 0; }
                else if (piloto == 13 && pVisto13 && !quedaO && pT > 3) { nota("piloto: EnemyM (Popper) acabado en %.1f s; Red %.0f; va al candado 40162\n", pT, redVida); piloto = 16; pT = pX = 0; }
                else if (piloto == 12) {         // al poster: ruta del plano, X en 1252 y quieta mientras dura la escena (InteractiveScene "linger") hasta PosterGazed
                    static const float ruta12[][2] = {{30904, 12344}, {31912, 12296}, {32512, 11984}, {32920, 11552}, {32944, 11432}, {32988, 10760}}; static int paso12 = 0; static bool usado12 = false;
                    { static float pF12 = 0; if ((pF12 += dt) > 3) { pF12 = 0; nota("piloto: fase 12: paso %d, usado %d, bloq %d (anim %s, redVa %d), Red (%.0f, %.0f)\n", paso12, (int)usado12, (int)bloq, ag >= 0 ? animsG[ag].nom.c_str() : "-", (int)G.redVa, p.x, p.y); } }
                    if (banderas["PosterGazed"]) { nota("piloto: PosterGazed en %.1f s; empieza la pelea de EnemyM\n", pT);
#ifndef __vita__
                        nota("piloto: reloj del PC %.1f s\n", pcReloj);
#endif
 piloto = 13; pT = pX = 0; }
                    else if (!usado12 && !bloq) { float dx = ruta12[paso12][0] - p.x, dy = ruta12[paso12][1] - p.y, dd = sqrtf(dx * dx + dy * dy);
                        { static float pE12 = 0; if ((pE12 += dt) > 3) { pE12 = 0; nota("piloto: fase 12, paso %d, Red (%.0f, %.0f) a %.0f, bloq %d, anda %d\n", paso12, p.x, p.y, dd, (int)bloq, (int)(sx || sy)); } }
                        if (dd > (paso12 == 5 ? 60 : 90)) pilotoHacia(p, {ruta12[paso12][0], ruta12[paso12][1]}, dt, sx, sy);
                        else if (paso12 < 5) paso12++;
                        else if ((pX += dt) >= 1) { pX = 0; nuevo |= SCE_CTRL_CROSS; usado12 = true; nota("piloto: X junto al poster (Red en %.0f, %.0f)\n", p.x, p.y); } }
                    else if (usado12) { static float pD12 = 0; if ((pD12 += dt) > 3) { pD12 = 0; nota("piloto: escena del poster: %.1f s, sinMando %d\n", pT, (int)G.sinMando); } }
                }
                else if (piloto == 18 && pVisto13 && !quedaO && pT > 3) { nota("piloto: EnemyP acabado en %.1f s; Red %.0f; va al boton 40559\n", pT, redVida); piloto = 19; pT = pX = 0; }
                else if ((piloto == 9 || piloto == 11 || piloto == 13 || piloto == 14 || piloto == 18) && fase == F_PLANEA) {        // Turn() abierto (el ultimo aliento o R): acercarse, un Crash y ejecutar
                    // con Blink, si queda lejos, un salto planeado hacia el; luego andar, un Crash y, con Spark(), un Spark() en el mismo punto
                    static float pP = 0; static int pE = 0; pP += dt;      // pE: 1 Blink planeado, 2 Crash planeado, 3 Spark() planeado
                    // el poder de TRIANGULO (o donde este): Spark() o, tras HandScreen, Bounce(); con Mask() equipada, un Mask() planeado antes del Crash
                    uint32_t bPod = botonDe("ClusterbombGP") ? botonDe("ClusterbombGP") : botonDe("Jumper"); float cPod = botonDe("ClusterbombGP") ? pSpark.coste : pBounce.coste;
                    bool conBlink = cartas.count("Blink") && pBlink.ok, conSpark = bPod != 0;
                    if (!G.sinMando && eO >= 0) { float dx = cosas[eO].x - p.x, dy = cosas[eO].y - p.y, dd = sqrtf(dx * dx + dy * dy), a = atan2f(-dy, dx);
                        static bool blinkProbado = false;      // el primero, aunque este cerca, para probarlo
                        if (pE == 0 && conBlink && (dd > 300 || (!blinkProbado && dd > 120)) && barra >= pBlink.coste + COSTE_CRASH && (pX += dt) >= .3f) { pX = 0; pE = 1; blinkProbado = true; sx = cosf(a) * .01f; sy = sinf(a) * .01f; nuevo |= SCE_CTRL_CIRCLE; nota("piloto: Turn(): Blink planeado hacia %u (a %.0f)\n", cosas[eO].id, dd); }
                        else if (dd > 140 && pE < 2 && barra > COSTE_CRASH + 10) { sx = cosf(a); sy = sinf(a); }
                        else if (pE < 2 && barra >= COSTE_CRASH && (pX += dt) >= .3f) { pX = 0; pE = 2; sx = cosf(a) * .01f; sy = sinf(a) * .01f; nuevo |= botonDe("Slam");
                            if (botonDe("Hide") && barra >= COSTE_CRASH + pMask.coste) { nuevo |= botonDe("Hide"); nota("piloto: Turn(): Mask() planeado\n"); } }
                        else if (pE == 2 && conSpark && barra >= cPod && (pX += dt) >= .3f) { pX = 0; pE = 3; sx = cosf(a) * .01f; sy = sinf(a) * .01f; nuevo |= bPod; nota("piloto: Turn(): %s planeado (barra %.0f)\n", botonDe("ClusterbombGP") ? "Spark()" : "Bounce()", barra); } }
                    bool hecho = pE == 3 || (pE == 2 && !(conSpark && barra >= cPod));
                    if (!G.sinMando && (hecho || pP > 4 || barra <= COSTE_CRASH) && pP > .6f) { pP = 0; pE = 0; nuevo |= SCE_CTRL_RTRIGGER; }
                }
                else if (piloto == 9 || piloto == 11 || piloto == 13 || piloto == 14 || piloto == 18) { { static float pTu = 0;      // con Spark(): un Turn() cada 6 s en las peleas del Popper y del Demolisher
                    if ((piloto == 13 || piloto == 14 || piloto == 18) && (cartas.count("ClusterbombGP") || cartas.count("Jumper")) && eO >= 0 && puedeTurn() && !bloq && !G.sinMando && (pTu += dt) > 6) { pTu = 0; nuevo |= SCE_CTRL_RTRIGGER; nota("piloto: R: Turn() con Spark()%s\n", cartas.count("Blink") ? " y Blink" : ""); } }
                  { static float pD9 = 0; if ((pD9 += dt) > 2) { pD9 = 0; nota("piloto: objetivo %d (%s) en (%.0f, %.0f), activa %d, bloq %d, fase %s\n", eO >= 0 ? (int)cosas[eO].id : -1, eO >= 0 ? cosas[eO].nombre.c_str() : "-", eO >= 0 ? cosas[eO].x : 0.f, eO >= 0 ? cosas[eO].y : 0.f, eO >= 0 ? (int)cosas[eO].activa : 0, (int)bloq, NOM_FASE[fase]); } }
                  if (!bloq && fase == F_NADA && eO >= 0) { float dx = cosas[eO].x - p.x, dy = cosas[eO].y - p.y, dd = sqrtf(dx * dx + dy * dy), cerca = vivas[eO].huevo >= 0 ? 10 : 170;
                        if (dd > cerca) { float a = atan2f(-dy, dx);
                            if (botonDe("Hide") && dd < 600 && enfMask <= 0 && redOculta <= 0 && vivas[eO].huevo < 0) { nuevo |= botonDe("Hide"); nota("piloto: Mask() a %.0f de %u\n", dd, cosas[eO].id); }      // Mask() al acercarse: el Crash sera critico
                            // con una pared en medio, por el camino de la rejilla (iaCamino, rehecho cada 0,5 s)
                            static float pCam = 0; static std::vector<V2> pCm; V2 o{cosas[eO].x, cosas[eO].y};
                            if (!lineaLibre(p, o)) { if ((pCam -= dt) <= 0) { pCam = .5f; pCm = iaCamino(p, o); }
                                for (size_t k = std::min<size_t>(pCm.size(), 12); k-- > 0;) if (lineaLibre(p, pCm[k])) { a = atan2f(-(pCm[k].y - p.y), pCm[k].x - p.x); break; } }
                            sx = cosf(a); sy = sinf(a); } else if (vivas[eO].huevo < 0 && (pX += dt) >= .9f) { pX = 0; static float pSp = 0; uint32_t bP = botonDe("ClusterbombGP") ? botonDe("ClusterbombGP") : botonDe("Jumper"); bool sp = bP && (pSp -= .9f) <= 0; if (sp) pSp = 3; nuevo |= sp ? bP : botonDe("Slam");      // con Spark() o Bounce(): uno cada 3 s
                         float a = atan2f(-dy, dx); sx = cosf(a) * .5f; sy = sinf(a) * .5f; } } }     // apunta con el stick al pulsar X (sin pasar de la zona muerta no anda)
                else if (piloto == 10 && pVisto > 0) {      // terminal: X para avanzar y votar (A), CIRCULO para salir de los resultados
                    pVisto += dt; static float pB = 0;
                    if (termAbierta) { if ((pB += dt) > 1.5f) { pB = 0; int q = termPide(); if (q) nuevo |= q == 2 ? SCE_CTRL_CIRCLE : SCE_CTRL_CROSS; if (q) nota("piloto: terminal: %s\n", q == 2 ? "CIRCULO" : "X"); } }
                    else { static float pCerr = 0; if ((pCerr += dt) > 2) { pCerr = 0;
                        if (pNot10 == 0) { pNot10 = 1; pVisto = 0; pX = 0; nota("piloto: terminal de noticias acabada (reloj %.1f s); va a la del tiempo 40280\n", relojPiloto()); }
                        else { nota("piloto: terminal acabada: Red (%.0f, %.0f), sinMando %d, AllowAmbush %d; va a 40309\n", p.x, p.y, (int)G.sinMando, (int)banderas["AllowAmbush"]); piloto = 11; pT = pX = 0; } } }
                }
                else if (piloto == 10 && pVisto == 0 && pNot10 == 0 && porId.count(40281) && !bloq && fase == F_NADA) {      // a la de noticias
                    V2 q = lugar(porId[40281]); float dd = hypotf(q.x - p.x, q.y - p.y);
                    if (dd > 90) pilotoHacia(p, q, dt, sx, sy); else if ((pX += dt) >= 1) { pX = 0; nuevo |= SCE_CTRL_CROSS; pVisto = dt; int c1 = porId[40281]; nota("piloto: X junto a 40281 (a %.0f, reloj %.1f s): activa %d, apagada %d, en la lista %d, usable cerca %d\n", dd, relojPiloto(), (int)cosas[c1].activa, (int)noUsables.count(c1), (int)(std::find(conOnUsed.begin(), conOnUsed.end(), c1) != conOnUsed.end()), usableCerca(p, false)); } }
                else if (!bloq && fase == F_NADA && pVisto == 0) {
                    V2 q = ruta[pPaso]; float dx = q.x - p.x, dy = q.y - p.y, dd = sqrtf(dx * dx + dy * dy);
                    if (pPaso < nr - 1 && dd < 40) pPaso++;
                    else if (pPaso == nr - 1 && dd < 90) { if ((pX += dt) >= 1) { pX = 0; nuevo |= SCE_CTRL_CROSS; nota("piloto: X junto a %s (a %.0f)\n", piloto == 7 ? "40161" : piloto == 8 ? "40272" : "40280", dd); if (piloto == 10) pVisto = dt; } }
                    else { float a = atan2f(-dy, dx); sx = cosf(a); sy = sinf(a); }
                }
            } else if (!bloq) {
                const V2 meta = {25987, 14217}; float dx = meta.x - p.x, dy = meta.y - p.y, dd = sqrtf(dx * dx + dy * dy);
                if (dd < 350 || pT > 45) { nota("piloto: %s en (%.0f, %.0f), a %.0f de la meta, en %.1f s\n", dd < 350 ? "llega" : "no llega", p.x, p.y, dd, pT); piloto = dd < 350 ? 2 : -1; pT = pX = 0; }
                else {
                    float a = atan2f(-dy, dx) + (pTGiro > 0 ? pGiro : 0); sx = cosf(a); sy = sinf(a); pTGiro -= dt;
                    if ((pAt += dt) >= .5f) { float av = sqrtf((p.x - pAnt.x) * (p.x - pAnt.x) + (p.y - pAnt.y) * (p.y - pAnt.y));
                        if (av < G.vel * .5f * .25f) { pIntentos++; pGiro = (pIntentos & 1 ? 1 : -1) * (0.8f + 0.4f * (pIntentos / 2 % 3)); pTGiro = 1.2f; }
                        pAt = 0; pAnt = p; }
                    static float pNota = 0; if ((pNota += dt) > 2) { pNota = 0; nota("piloto: Red (%.0f, %.0f), a %.0f de la meta\n", p.x, p.y, dd); }
                }
            }
        }
        CRONO("piloto", recorridoPaso(p, dt, G.sinMando || (ag >= 0 && animsG[ag].bloquea) || G.redVa, nuevo, sx, sy));      // piloto de pruebas
        { static uint32_t rA = 0; nuevo |= recMantiene & ~rA; rA = recMantiene; c.buttons |= recMantiene; } redAnim = ag >= 0 ? animsG[ag].nom : G.movido ? "MuseRun" : "MuseIdle";
        nuevo = termMando(nuevo);          // terminal abierta: sus botones (Red no hace nada)
        nuevo = mejoraMando(nuevo); if (mejoraPausa()) sx = sy = 0; if (royceTurno == 1) { sx = sy = 0; nuevo &= SCE_CTRL_START | SCE_CTRL_SELECT; }      // CardBuyScreen / HandScreen: sus botones; el juego parado
        if (tQuieta > 0 && !mejoraPausa()) { tQuieta -= dtR; sx = sy = 0; if (fase == F_NADA) nuevo &= ~(SCE_CTRL_CROSS | SCE_CTRL_SQUARE | SCE_CTRL_TRIANGLE | SCE_CTRL_CIRCLE); }      // Bounce(): DisableOwnerForDuration
        const uint32_t bCrash = botonDe("Slam"), bBreach = botonDe("Snipe"), bSpark = botonDe("ClusterbombGP"), bBlink = botonDe("Blink"), bBounce = botonDe("Jumper"), bMask = botonDe("Hide");      // la mano (HandScreen)
        static int crash = 0; static float tCrash = 0; static bool balaHecha = false;
        static const int aCarga = buscaAnimG("MuseCharge"), aFuego = buscaAnimG("MuseFire"), aVuelta = buscaAnimG("MuseReturnToIdle");
        if (crash && (ag != aCarga && ag != aFuego)) crash = 0;          // otra animacion (de guion) la ha cortado
        // Mask() planeado (CanFireWhilePlanning, SingleFireInPlanning): uno por turno; sale al ejecutar, en su punto
        if ((nuevo & bMask) && fase == F_PLANEA && !G.sinMando && pMask.ok && armasSi) { bool ya = turnoTiene(5);
            if (!ya) turnoAtaca(p, ang, 5, pMask.coste); nuevo &= ~bMask; }
        if ((nuevo & SCE_CTRL_CROSS) && fase == F_PLANEA && !G.sinMando && turnoUsa(p, usableCerca(p, true))) nuevo &= ~SCE_CTRL_CROSS;      // usar, planeado
        if ((nuevo & bCrash) && fase == F_PLANEA && !G.sinMando && puedeCrash() && !(bCrash == SCE_CTRL_CROSS && hayUsable(p))) { if (sx || sy) ang = angulo(atan2f(sy, sx)); apuntaCrash(p, ang); cosm = ang; turnoAtaca(p, ang, 0); nuevo &= ~bCrash; }
        if ((nuevo & bBounce) && fase == F_PLANEA && !G.sinMando && pBounce.ok && armasSi) {
            if (sx || sy) ang = angulo(atan2f(sy, sx)); apuntaArma(p, ang, pBounce.alcanceFijar, pBounce.arcoFijar); cosm = ang; turnoAtaca(p, ang, 4, pBounce.coste); nuevo &= ~bBounce; }
        // Turn(): Spark() y Blink planeados (TRIANGULO, CIRCULO); Blink mueve al fantasma ya (CanFireWhilePlanning) y salen al ejecutar, en su punto
        if ((nuevo & bSpark) && fase == F_PLANEA && !G.sinMando && pSpark.ok && armasSi) {
            if (sx || sy) ang = angulo(atan2f(sy, sx)); apuntaArma(p, ang, pSpark.alcanceFijar, pSpark.arcoFijar); cosm = ang; turnoAtaca(p, ang, 2, pSpark.coste); nuevo &= ~bSpark; }
        if ((nuevo & bBlink) && fase == F_PLANEA && !G.sinMando && pBlink.ok && armasSi) {
            if (sx || sy) ang = angulo(atan2f(sy, sx)); cosm = ang;
            if (turnoAtaca(p, ang, 3, pBlink.coste)) { p = destinoBlink(p, ang); turnoSalta(p); } nuevo &= ~bBlink; }
        if ((nuevo & bBreach) && fase == F_PLANEA && !G.sinMando && puedeBreach()) { if (sx || sy) ang = angulo(atan2f(sy, sx)); apuntaBreach(p, ang, true); cosm = ang; turnoAtaca(p, ang, 1); nuevo &= ~bBreach; }
        static int armaR = 0; static float tCarga = 0;
        if ((nuevo & bBreach) && (fase == F_NADA || (fase == F_RECUPERA && mejDe("Snipe", "Blink"))) && !crash && aCarga >= 0 && aFuego >= 0 && banderas["PlayerArmed"] && puedeBreach() && controlSi("Attack2") && !G.sinMando && !G.redVa && !(ag >= 0 && animsG[ag].bloquea)) {
            if (sx || sy) ang = angulo(atan2f(sy, sx)); apuntaBreach(p, ang); cosm = ang; crash = 1; armaR = 1; tCarga = 0; ag = aCarga; paso = 0; tPaso = 0; quitaMascara("Breach()"); fxPon("ChargeSword", -1);      // ChargeFx de Snipe
            sonidoToca("SFX/Player Sounds/Weapon_Snipe_Charge", C_EFECTO, false);
        }
        if ((nuevo & bCrash) && (fase != F_RECUPERA || mejDe("Slam", "Blink")) && fase != F_EJECUTA && !crash && aCarga >= 0 && aFuego >= 0 && banderas["PlayerArmed"] && puedeCrash() && !G.sinMando && !G.redVa && !(ag >= 0 && animsG[ag].bloquea) && !(bCrash == SCE_CTRL_CROSS && hayUsable(p))) {
            if (sx || sy) ang = angulo(atan2f(sy, sx));
            apuntaCrash(p, ang); cosm = ang; crash = 1; armaR = 0; tCarga = 0; ag = aCarga; paso = 0; tPaso = 0; quitaMascara("Crash()");
            sonidoToca("SFX/Player Sounds/Weapon_Slam_Charge", C_EFECTO, false); if (rand() % 10 < 3) sonidoToca("SFX/Player Sounds/Vocalizations/Muse_Attack_Pull", C_EFECTO, false, 1.33f);
        }
        // ---- Spark() (TRIANGULO, ClusterbombGP) y Blink (CIRCULO), en tiempo real (poderes.cpp) ----
        auto objetivoDe = [&](V2 o, float& a, float alc, float arco) { int obj = -1; if (apuntaArma(o, a, alc, arco)) { float mejor = 1e9f;      // el fijado: el mas cercano en esa direccion
                PARA_VIVOS(size_t, c) if (blanco((int)c) || obsViva((int)c)) { V2 z = dondeDa((int)c); float dx = z.x - o.x, dy = z.y - o.y, dd = sqrtf(dx * dx + dy * dy);
                    if (dd < alc + 50 && fabsf(angulo(atan2f(-dy, dx)) - a) < .02f && dd < mejor) { mejor = dd; obj = (int)c; } } }
            return obj; };
        auto objetivoSpark = [&](V2 o, float& a) { return objetivoDe(o, a, pSpark.alcanceFijar, pSpark.arcoFijar); };
        enfSpark -= dtR; enfBlink -= dtR;
        static const int aSpark = buscaAnimG("MuseQuickCast"), aBlinkSale = buscaAnimG("MuseBlinkFireFast"), aBlinkVuelve = buscaAnimG("MuseBlinkReturnToIdle"), aBounce = buscaAnimG("MusePostAttackDisable"), aPierde = buscaAnimG("MusePowerLost");
        if (reinicia > 0 && aPierde >= 0 && ag != aPierde) { ag = aPierde; paso = 0; tPaso = 0; }      // sin funciones: se queda sin fuerzas
        auto fLibre = [&](const char* arma) { return fase == F_NADA || (fase == F_RECUPERA && mejDe(arma, "Blink")); };
        bool poderLibre = !crash && banderas["PlayerArmed"] && armasSi && !G.sinMando && !G.redVa && !(ag >= 0 && animsG[ag].bloquea) && !blinkE.activo;
        if ((nuevo & bSpark) && fLibre("ClusterbombGP") && poderLibre && pSpark.ok && enfSpark <= 0 && aSpark >= 0) {
            if (sx || sy) ang = angulo(atan2f(sy, sx));
            int obj = objetivoSpark(p, ang);
            cosm = ang; ag = aSpark; paso = 0; tPaso = 0; disparaSpark(p, ang, obj); abanico("ClusterbombGP", p, ang, pSpark.dano, pSpark.alcance); enfSpark = pSpark.enfria; nuevo &= ~bSpark;
        }
        // Bounce() y Mask()
        if ((nuevo & bBounce) && fLibre("Jumper") && poderLibre && pBounce.ok && enfBounce <= 0 && aSpark >= 0) {
            if (sx || sy) ang = angulo(atan2f(sy, sx));
            int obj = objetivoDe(p, ang, pBounce.alcanceFijar, pBounce.arcoFijar);
            cosm = ang; ag = aBounce >= 0 ? aBounce : aSpark; paso = 0; tPaso = 0; disparaBounce(p, ang, obj); abanico("Jumper", p, ang, pBounce.dano, pBounce.alcance); enfBounce = pBounce.enfria; tQuieta = pBounce.quieta; nuevo &= ~bBounce;
        }
        if ((nuevo & bMask) && fLibre("Hide") && banderas["PlayerArmed"] && armasSi && !G.sinMando && pMask.ok && enfMask <= 0 && redOculta <= 0) { ponMascara(p); nuevo &= ~bMask; }
        if ((nuevo & bBlink) && fLibre("Blink") && poderLibre && pBlink.ok && enfBlink <= 0 && aBlinkSale >= 0) {
            if (sx || sy) ang = angulo(atan2f(sy, sx));
            cosm = ang; ag = aBlinkSale; paso = 0; tPaso = 0; empiezaBlink(p, ang); enfBlink = pBlink.enfria; nuevo &= ~bBlink;
        }
        // ---- el resto de las funciones (funciones.cpp): cargar, soltar y quedarse quieta; al planear, se anotan. cada una con sus animaciones (ChargeGraphic, Graphic) ----
        auto funAnima = [&](int f, bool ej) { bool ca = (ej ? funs[f].cargaEj : funs[f].carga) > .05f; ag = ca && funs[f].aCar >= 0 ? funs[f].aCar : funs[f].aFue >= 0 ? funs[f].aFue : ca && aCarga >= 0 ? aCarga : aSpark; paso = 0; tPaso = 0; };
        if (funAct.f >= 0 && ag != aCarga && ag != aSpark && ag >= 0 && ag != funs[funAct.f].aCar && ag != funs[funAct.f].aFue) funCorta();      // otra animacion (de guion) la ha cortado
        for (int f = 0; f < FN_N; f++) { uint32_t b = botonDe(funs[f].arma); if (!b || !(nuevo & b) || !funs[f].d.ok || !armasSi || G.sinMando) continue;
            if (fase == F_PLANEA) { if (f == FN_HELP) { sonidoToca("SFX/Player Sounds/CannotFocus", C_EFECTO, false); nuevo &= ~b; continue; }
                if (sx || sy) ang = angulo(atan2f(sy, sx)); apuntaArma(p, ang, funs[f].d.alcanceFijar, funs[f].arcoPlan); cosm = ang; turnoAtaca(p, ang, FN_ARMA0 + f, funs[f].d.coste); nuevo &= ~b; }
            else if (fLibre(funs[f].arma) && poderLibre && tQuieta <= 0 && funLibre(f) && !(b == SCE_CTRL_CROSS && hayUsable(p))) { if (sx || sy) ang = angulo(atan2f(sy, sx));
                int obj = objetivoDe(p, ang, funs[f].d.alcanceFijar, funs[f].d.arcoFijar); cosm = ang; funAnima(f, false); tQuieta = funEmpieza(f, ang, obj, false); nuevo &= ~b; } }
#ifndef __vita__
        { static const bool prueba = getenv("FUNS"); static float tF = 0; static int cual = 0; int e = -1; float mejor = 420;      // PC: una funcion detras de otra contra el enemigo mas cercano
          tF += dt; if (prueba && fase == F_NADA && !crash && tQuieta <= 0 && banderas["PlayerArmed"] && !G.sinMando && funAct.f < 0 && tF > 2) { PARA_VIVOS(size_t, c) if (blanco((int)c)) { float d = hypotf(cosas[c].x - p.x, cosas[c].y - p.y); if (d < mejor) { mejor = d; e = (int)c; } }
            if (e >= 0) { tF = 0; int f = cual++ % FN_N; ang = cosm = angulo(atan2f(-(cosas[e].y - p.y), cosas[e].x - p.x)); if (funLibre(f)) { funAnima(f, false); tQuieta = funEmpieza(f, ang, e, false); if (!pcRafaga) pcRafaga = getenv("FOTOSF") ? atoi(getenv("FOTOSF")) : 0; } } } }
#endif
        // ---- Turn() ----
        if (!G.sinMando) { if (nuevo & SCE_CTRL_RTRIGGER) disparaArg("OnControlPressed", "Focus"); if (nuevo & SCE_CTRL_LTRIGGER) disparaArg("OnControlPressed", "Undo");
            if (nuevo & SCE_CTRL_CROSS) disparaArg("OnControlPressed", "Attack1"); if (nuevo & SCE_CTRL_SQUARE) disparaArg("OnControlPressed", "Attack2"); }
        bool pideR = ((nuevo & SCE_CTRL_RTRIGGER) && !(c.buttons & SCE_CTRL_SELECT) && !G.sinMando) || pideTurn; bool delGuion = pideTurn; pideTurn = false;
        if (pideR && fase == F_NADA && (puedeTurn() || (delGuion && fase == F_NADA))) {
            turnoEmpieza(p, ang); crash = 0; if (ag == aCarga || ag == aFuego) ag = -1;
            fantasma = red; fantasma.tex = copiaImagen(); fantasma.on = true;      // la Red de verdad se queda; lo que se mueve es el fantasma
        } else if (pideR && fase == F_PLANEA && (controlSi("Focus") || delGuion)) { p = redFija; ang = cosm = angFija; fantasma.on = false; turnoEjecuta(); }
        if ((nuevo & SCE_CTRL_LTRIGGER) && fase == F_PLANEA && !G.sinMando) turnoDeshace(p);
        float angAt = -1; int armaAt = 0;
        if (fase == F_EJECUTA) { angAt = turnoPasoEj(p, dt, G.vel, sx, sy, armaAt); if (angAt >= 0) sx = sy = 0; }
        if (ag >= 0 && animsG[ag].bloquea) sx = sy = 0;
        if (G.conEje) { float k = sx * cosf(G.eje) + sy * sinf(G.eje); if (fabsf(k) < .2f) k = 0; sx = cosf(G.eje) * k; sy = sinf(G.eje) * k; if (fabsf(sy) < .001f) sy = 0; }      // LockMovement
        bool anda = sx || sy;
        if ((redEmpuje.x != 0 || redEmpuje.y != 0) && fase != F_PLANEA && fase != F_EJECUTA && !G.redVa) {      // empuje de un impacto (iadatos.cpp)
            p = mueve(p, {redEmpuje.x * dtR, redEmpuje.y * dtR}); float k = expf(-redAgarre * dtR); redEmpuje.x *= k; redEmpuje.y *= k;
            if (redEmpuje.x * redEmpuje.x + redEmpuje.y * redEmpuje.y < 100) redEmpuje = {0, 0}; }
        { V2 p0 = p;
          if (idVehiculo) { p = vehiculoPaso(p, dt, anda || (c.buttons & (SCE_CTRL_CROSS | SCE_CTRL_SQUARE | SCE_CTRL_TRIANGLE | SCE_CTRL_CIRCLE | SCE_CTRL_RTRIGGER))); anda = false; }
          if (anda) { ang = angulo(atan2f(sy, sx)); float v = G.vel * redLento * pasVel() * dtR; if (fase == F_PLANEA) v = std::min(v, turnoLimite()); if (!G.redVa && fase != F_EJECUTA && v > 0) p = mueve(p, {cosf(ang) * v, -sinf(ang) * v}); }
          if (fase == F_PLANEA) turnoAnda(p0, p);
          G.movido = (p.x != p0.x || p.y != p0.y) && !G.redVa; }
        if (blinkE.activo) { p = pasoBlink(p, dtR); if (!blinkE.activo && ag == aBlinkSale && aBlinkVuelve >= 0) { ag = aBlinkVuelve; paso = 0; tPaso = 0; } }
        if (angAt >= 0 && armaAt == 2) { ang = cosm = angAt; if (aSpark >= 0) { ag = aSpark; paso = 0; tPaso = 0; } disparaSpark(p, ang, objetivoSpark(p, ang)); abanico("ClusterbombGP", p, ang, pSpark.dano, pSpark.alcance); angAt = -1; }      // Spark() planeado
        if (angAt >= 0 && armaAt == 4) { ang = cosm = angAt; if (aSpark >= 0) { ag = aSpark; paso = 0; tPaso = 0; } disparaBounce(p, ang, objetivoDe(p, ang, pBounce.alcanceFijar, pBounce.arcoFijar)); abanico("Jumper", p, ang, pBounce.dano, pBounce.alcance); angAt = -1; }      // Bounce() planeado
        if (angAt >= 0 && armaAt == 5) { ponMascara(p); angAt = -1; }      // Mask() planeado
        if (angAt >= 0 && armaAt >= FN_ARMA0) { int f = armaAt - FN_ARMA0; ang = cosm = angAt; funAnima(f, true); funEmpieza(f, ang, objetivoDe(p, ang, funs[f].d.alcanceFijar, funs[f].arcoPlan), true); angAt = -1; }      // las demas, planeadas
        if (angAt >= 0 && armaAt == 3) { ang = cosm = angAt; if (aBlinkSale >= 0) { ag = aBlinkSale; paso = 0; tPaso = 0; } empiezaBlink(p, ang); angAt = -1; }       // Blink planeado: pasoBlink lleva a Red
        if (angAt >= 0) {               // un ataque planeado: empieza su carga en su punto; el resto (fuego y vuelta) lo hace la maquina de siempre, a 6x
            ang = cosm = angAt; crash = 1; armaR = armaAt; tCarga = 0; ag = aCarga; paso = 0; tPaso = 0; quitaMascara(armaAt ? "Breach()" : "Crash()"); if (armaAt) fxPon("ChargeSword", -1);
            sonidoToca(armaAt ? "SFX/Player Sounds/Weapon_Snipe_Charge" : "SFX/Player Sounds/Weapon_Slam_Charge", C_EFECTO, false);
        }
        // el angulo dibujado sigue al real a 1340 grados/s por el camino corto
        float d = angulo(ang - cosm); if (d > 3.14159265f) d -= 6.2831853f; float g = GIRO * dtR;
        cosm = angulo(fabsf(d) <= g ? ang : cosm + (d > 0 ? g : -g));
        // Unit: correr al moverse; al parar, la frenada; al acabarla, reposo
        // PlayerUnit: en reposo, pasados 7-9 s y con la direccion de reposo par, la animacion de espera; moverse la corta
        static float reloj = 0, proxEspera = 8; static int esperas; reloj += dt;
        if (anda) proxEspera = reloj + 7 + (rand() % 2001) / 1000.f;
        int ant = est;
        if (anda) est = RUN; else if (est == RUN) est = STOP;
        else if (est == IDLE && reloj >= proxEspera && numDir(ang, 32) % 2 == 0) { est = FIDGET; esperas++; proxEspera = reloj + 7 + (rand() % 2001) / 1000.f; }
        if (est != ant) tA = 0; else tA += dtR;
        Anim& A = anims[est]; int img = (int)(tA * A.fps);
        if (img >= A.imgs) { if (A.bucle) img %= A.imgs; else { est = IDLE; tA = 0; img = 0; } }
        ejAtaca = fase == F_EJECUTA && atacandoEj && !blinkE.activo && ag != aBlinkSale; const float kEj = fase == F_EJECUTA ? ejRitmo() : 1;      // al ejecutar, Red anda a 6x y ataca a 1,2x
        { const int fa = funAct.f; if (funCarga(dtR * kEj, p) && (ag == aCarga || ag == funs[fa].aCar) && (funs[fa].aFue >= 0 || aFuego >= 0) && ag != funs[fa].aFue) { ag = funs[fa].aFue >= 0 ? funs[fa].aFue : aFuego; paso = 0; tPaso = 0; } }
        if (crash == 1) tCarga += dtR * kEj;
        if (crash == 1 && ag == aCarga && animsG[ag].pasos[paso].second > 100000 && (armaR == 0 || tCarga >= BREACH_CARGA)) { if (fase == F_EJECUTA && armaR == 0) apuntaCrash(p, ang); crash = 2; ag = aFuego; paso = 0; tPaso = 0; tCrash = 0; balaHecha = false; fxPon("SlamFlash", -1);
            if (armaR == 0) sonidoToca("SFX/Player Sounds/Weapon_Slam_Fire2", C_EFECTO, false); sonidoToca("SFX/Player Sounds/Vocalizations/Muse_Attack_Light", C_EFECTO, false, 1.33f); }
        if (crash == 2 && !balaHecha && (tCrash += dtR * kEj) >= (armaR ? BREACH_RETRASO : CRASH_RETRASO)) { balaHecha = true; if (fase == F_EJECUTA) apunta("  Turn(): sale %s [%.2f]\n", armaR ? "Breach()" : "Crash()", relojG); if (armaR) disparaBreach(p, ang); else disparaCrash(p, ang); }
        if (atacandoEj && !blinkE.activo && funAct.f < 0 && ag != aSpark && ag != aBlinkSale && (crash == 0 || (crash == 2 && balaHecha))) atacandoEj = false;       // ExecuteCooldown 0: en cuanto sale el disparo, la siguiente
        if (ag >= 0) {                  // SlideAnimation: cada paso dura n/60 s; al acabar, bucle, la siguiente o vuelta al reposo
            tPaso += dtR * kEj;
            while (ag >= 0 && tPaso >= animsG[ag].pasos[paso].second / 60.f) {
                tPaso -= animsG[ag].pasos[paso].second / 60.f;
                if (++paso >= animsG[ag].pasos.size()) { paso = 0; if (!animsG[ag].bucle) { bool fue = crash == 2 && ag == aFuego; ag = fue ? aVuelta : buscaAnimG(animsG[ag].cadena); if (fue) crash = 0; est = IDLE; tA = 0; } }
            }
        }
        // otro aspecto puesto por el guion (MoveGraphic, Graphic): el reposo y el andar salen de su animacion, sin frenada ni espera
        int agE = -1, imgE = 0; if (ag < 0) { agE = buscaAnimG(est == RUN ? G.grafMove : G.grafIdle); if (agE >= 0) { int tot = 0; for (auto& s : animsG[agE].pasos) tot += s.second; int t60 = tot ? (int)(tA * 60) % tot : 0; for (auto& s : animsG[agE].pasos) { imgE = s.first; if ((t60 -= s.second) < 0) break; } } }
        int ea = ag >= 0 ? animsG[ag].vta : agE >= 0 ? animsG[agE].vta : est; Anim& B = anims[ea];
        { uint64_t a0 = us(); tsRed = a0; }
        red.tex = ag >= 0 ? subeImagen(ea, (B.dirs > 1 ? numDir(cosm, B.dirs) * B.imgs : 0) + animsG[ag].pasos[paso].first) : subeImagen(ea, (B.dirs > 1 ? numDir(cosm, B.dirs) * B.imgs : 0) + (agE >= 0 ? imgE : img));
        red.on = true; red.x = p.x; red.y = p.y; red.alto = p.y + 4; red.w = B.w / ESCALA_VTA; red.h = B.h / ESCALA_VTA; red.oy = -100;
        Ob o; memset(&o, 0, sizeof o); o.x = p.x; o.y = p.y; o.par = 1; o.mat[0] = o.mat[1] = o.mat[2] = .5f; for (auto& k : o.col) k = 1;
        for (int k = 0; k < 4; k++) red.c[k] = ilumina(o, (k & 1 ? .5f : -.5f) * red.w, red.oy + (k & 2 ? .5f : -.5f) * red.h);
        static int traza; static std::string diario;     // el registro se guarda al acabar: escribir en la tarjeta a cada rato corta fotogramas
        if (anda || traza) if (++traza % 20 == 0) {
            char t[128]; snprintf(t, sizeof t, "  stick %d,%d -> Red (%.0f, %.0f) %s dir %d\n", c.lx, c.ly, p.x, p.y, est == RUN ? "corre" : est == STOP ? "frena" : est == FIDGET ? "espera" : "quieta", numDir(cosm, B.dirs)); diario += t;
            if (!anda) { nota("%s", diario.c_str()); diario.clear(); traza = 0; }
        }
        { static bool movia; bool mueve = (c.lx - 128) * (c.lx - 128) + (c.ly - 128) * (c.ly - 128) > 54 * 54; G.entrada = (nuevo & ~(SCE_CTRL_TRIANGLE | SCE_CTRL_SELECT)) || (mueve && !movia); movia = mueve; }
        CRONO("reilumina", reilumina()); G.usar = nuevo & SCE_CTRL_CROSS; G.planea = fase == F_PLANEA; uint64_t tg2 = us(); uint64_t tsSube = tg2 - tsRed; float dtJ = mejoraPausa() ? 0 : dt; if (okG) CRONO("guiones", guionesPaso(dtJ)); CRONO("mundo", mundoPaso(dtJ)); CRONO("escenario", escenarioPaso(dtJ)); if (idVehiculo) armasSi = false; CRONO("controles", controlesPaso(nuevo, c.buttons, sx || sy)); { float dm = turnoDtMundo(dtJ); CRONO("royce", roycePaso(dm, dtJ, fase == F_PLANEA ? redFija : p)); CRONO("combate", combatePaso(dm, fase == F_PLANEA ? redFija : p)); CRONO("poderes", poderesPaso(dtDeRed, dm)); CRONO("funciones", funcionesPaso(dtDeRed, dm)); CRONO("mejoras", mejorasPaso(dm, p)); CRONO("fx", fxPaso(dm)); } CRONO("turno", turnoPaso(mejoraPausa() ? 0 : dtR)); tGui += us() - tg2; tsLog = us() - tg2; uint64_t tsUI0 = us();
        for (auto& k : red.c) k = (k & 0xffffff) | (uint32_t)((k >> 24) * G.redOpac) << 24;
        if (G.redTinte[0] != 1 || G.redTinte[1] != 1 || G.redTinte[2] != 1) for (auto& k : red.c) k = (k & 0xff000000) | (uint32_t)((k & 255) * G.redTinte[0]) | (uint32_t)(((k >> 8) & 255) * G.redTinte[1]) << 8 | (uint32_t)(((k >> 16) & 255) * G.redTinte[2]) << 16;
        if (redGolpe > 0) for (auto& k : red.c) k = (k & 0xff0000ff) | 0x0000ff | ((uint32_t)(((k >> 8) & 255) * .4f) << 8) | ((uint32_t)(((k >> 16) & 255) * .4f) << 16);
        if (redOculta > 0) for (auto& k : red.c) k = (k & 0xffffff) | (uint32_t)((k >> 24) * (1 - maskOpac)) << 24;      // Mask(): STEALTH Modifier
        red.on = G.redOpac > 0 && !idVehiculo; red.x += redTemblor.x; red.y += redTemblor.y; redAng = ang;
        red.silueta = fase == F_PLANEA; if (fase == F_PLANEA) for (auto& k : fantasma.c) k = (k & 0xffffff) | (uint32_t)(255 * .4f) << 24;      // FocusOpacity 0,4: la Red que se queda; la que se mueve, entera
        // vista cercana (1440) pensada para la pantalla de la Vita; con la camara clavada por un guion y Red con el mando se abre a la del original (1920) para que quepa la zona entera (ascensor de Elevators01)
        static float abre = 0; { float q = G.camFija && !G.sinMando ? 1.f : 0.f; if (mapaActual == "Farewell01" && G.camFija && !G.camObj.empty() && G.camObj[0] >= 0) { int id = cosas[G.camObj[0]].id; if (id == 40034 || id == 40035 || id == 40002) q = 1; }      // los cuadros del final, enteros
          abre += std::max(-dt, std::min(dt, q - abre)); }
        // DynamicZoom: la vista se abre lo que haga falta para que quepan todos los que sigue la camara
        static float dinV = 1; { float q = 1; if (G.camFija && G.camDin && G.camObj.size() > 1) { float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; for (int c : G.camObj) { V2 u = c < 0 ? p : lugar(c); x0 = std::min(x0, u.x); x1 = std::max(x1, u.x); y0 = std::min(y0, u.y); y1 = std::max(y1, u.y); }
                q = std::max(1.f, std::min(1.35f, std::max((x1 - x0 + 500) / 1920, (y1 - y0 + 420) / 1088))); } dinV += (q - dinV) * std::min(1.f, dt * 3); }
        vista(dinV * (cerca ? 1440 + 480 * abre * abre * (3 - 2 * abre) : 1920) / G.zoom);
        static V2 cam = p, camDe = p; static int ordenV = 0; static bool viaja = false;
        if (ordenV != G.camOrden) { ordenV = G.camOrden; camDe = cam; viaja = G.camDur > 0 || G.camVel > 0; if (!viaja) cam = camDe; }
        V2 obj = p; if (G.camFija) { obj = {0, 0}; for (int c : G.camObj) { V2 q = c < 0 ? p : lugar(c); obj.x += q.x / G.camObj.size(); obj.y += q.y / G.camObj.size(); } } obj.y += G.camFija ? G.camOY : 0; G.cam = obj;
        V2 meta = camaraTope(camaraCarril(obj), dt);
        { static V2 pA = p; if (viaja && G.camVel > 0) { G.camVel += G.camAcel * dt; if (!G.camFija && hypotf(p.x - pA.x, p.y - pA.y) < 100) { cam.x += p.x - pA.x; cam.y += p.y - pA.y; } } pA = p; }      // hacia Red: va con ella y ademas se acerca a esa velocidad (APROXIMADO), para no perderla
        if (viaja && G.camVel > 0) { float dx = meta.x - cam.x, dy = meta.y - cam.y, d = hypotf(dx, dy), q = G.camVel * dt; if (d <= q) { cam = meta; viaja = false; } else { cam.x += dx / d * q; cam.y += dy / d * q; } }
        else if (viaja) { float k = std::min(1.f, float(relojG - G.camT) / G.camDur); if (k >= 1) viaja = false; k = k * k * (3 - 2 * k); cam = {camDe.x + (meta.x - camDe.x) * k, camDe.y + (meta.y - camDe.y) * k}; }      // arranque y frenada suaves: APROXIMADO
        else cam = meta;
        V2 camQ = cam; { V2 s = sacudePaso(dt); cam.x += s.x; cam.y += s.y; }
        CRONO("d.fly", flyPaso(dt, cam.x, cam.y, VW, VH); flyDibuja(cam.x, cam.y, 960 / VW));
        auto aPant = [&](float x, float y, float& sx, float& sy) { sx = 480 + (x - cam.x) * 960 / VW; sy = 272 + (y - cam.y) * 544 / VH; };
        CRONO("d.fx", fxDibuja(lugar, aPant, 960 / VW, p)); CRONO("d.combate", combateDibuja(aPant, 960 / VW)); poderesDibuja(aPant, 960 / VW); funcionesDibuja(aPant, 960 / VW); royceDibuja(aPant, 960 / VW, dt); zonaDibuja(aPant, dt); turnoDibuja(aPant, 960 / VW, dt);
        marcoDibuja(dt); if (!termAbierta && !mejoraPausa()) relojDibuja(), usoDibuja(aPant, 960 / VW, dt, !G.sinMando && (fase == F_NADA || fase == F_PLANEA) && banderas["PlayerArmed"]); CRONO("d.hud", hudDibujaTodo(dt));
        CRONO("d.video", vidDibuja(1, dt)); fxEnPantalla = true; CRONO("d.fxpant", fxDibuja(lugar, aPant, 960 / VW, p)); fxEnPantalla = false; textosDibuja(aPant, 960 / VW, dt); termDibuja(dt); mejoraDibuja(dt); subtitulosDibuja(dt); finDibuja(dtMods); modsDibuja();      // d.*: lo que tarda cada parte de "preparar dibujo"
        // ficha de la cosa con CustomInfo mas cercana a Red (PlayerUI.SetupThing: nombre y lineas en SmallLetters); aspecto aproximado
        { int mejor = -1; float md = 260 * 260;
          for (auto& e : infoCosas) { if (e.second.empty() || e.first < 0 || !cosas[e.first].activa || infoApagada.count(e.first)) continue; V2 q = lugar(e.first); float d2 = (q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y); if (d2 < md) { md = d2; mejor = e.first; } }
          static float fichaA = 0; static int fichaC = -1; if (mejor >= 0) fichaC = mejor; fichaA = std::max(0.f, std::min(1.f, fichaA + (mejor >= 0 ? dt : -dt) * 4)) * 1; float fichaV = fichaA * infoUI;
          if (fichaV > 0 && fichaC >= 0 && infoCosas.count(fichaC)) {
            V2 q = lugar(fichaC); float sx2 = 480 + (q.x - cam.x) * 960 / VW, sy2 = 272 + (q.y - cam.y) * 544 / VH - 150;
            auto rot = rotulos.find(fichaC); std::string nom = textoDe(rot != rotulos.end() ? rot->second : cosas[fichaC].nombre); float esc = .8f, w = anchoTexto(fuenteChica, nom, esc);
            std::vector<std::string> ls; for (auto& e : infoCosas[fichaC]) { std::string t = textoDe(e.first); if (e.second != -999) t += " " + std::to_string(e.second); ls.push_back(t); w = std::max(w, anchoTexto(fuenteChica, t, esc)); }
            // sin nombre visible (marcadores como InvisibleTarget: texto vacio o sin traducir) no hay fila de nombre
            auto tn = textosJuego.find(cosas[fichaC].nombre); bool conNom = tn != textosJuego.end() && !tn->second.empty(); if (!conNom) w = 0;
            for (auto& t : ls) w = std::max(w, anchoTexto(fuenteChica, t, esc));
            float fila = fuenteChica.inter * esc, h = fila * ((conNom ? 1 : 0) + ls.size()) + (conNom ? 10 : 2), x0 = sx2 + 20, y0 = sy2 - h;
            if (sx2 > 0 && sx2 < 960 && w < 900) x0 = std::max(16.f, std::min(944 - w, x0)); if (sy2 > 0 && y0 < 92) y0 = 92;      // entera en pantalla y por debajo de los subtitulos
            rectUI(x0 - 8, y0 - 6, x0 + w + 8, y0 + h, 0xc0000000, fichaV);
            if (conNom) { rectUI(x0 - 8, y0 + fila + 2, x0 + w + 8, y0 + fila + 3, 0xffffffff, fichaV); escribe(fuenteChica, nom, x0, y0, 0xffffffff, esc, fichaV); }
            rectUI(sx2, sy2, x0 - 8, sy2 + 1, 0xffffffff, fichaV * .8f);
            for (size_t i = 0; i < ls.size(); i++) escribe(fuenteChica, ls[i], x0, y0 + fila * (i + (conNom ? 1 : 0)) + (conNom ? 8 : 0), 0xffd8c8a0, esc, fichaV);
          } }
        uint64_t tc = us(); tsUI = tc - tsUI0; dibuja(cam.x, cam.y, OCULTA | BLOOM, r); cam = camQ; cpu += us() - tc;      // camara centrada en Red, como el original
        uint64_t t = us(); double ms = (t - t0) / 1000.; t0 = t;
        if (f > 5) { suma += ms; peor = std::max(peor, ms); if (ms > 17.5) lentos++; }
        if (ms > 20 && lentosD.size() < 1500) { char b[200]; snprintf(b, sizeof b, "    lento %.1f ms: antes de Red %.1f, Red+imagen %.1f (lz4 %.1f, subir %.1f), guiones/combate/fx %.1f, preparar dibujo %.1f, dibujar %.1f; %d efectos, %d rayos\n",
            ms, (tsRed - tsIni) / 1000., tsSube / 1000., tsLz / 1000., tsGl / 1000., tsLog / 1000., tsUI / 1000., (t - tc) / 1000., (int)fxVivas.size(), (int)rayos.size()); lentosD += b; }
        if (++f % 600 == 0) {
            nota("monton usado %.1f de 112 MB\n", mallinfo().uordblks / 1048576.);
            nota("%s", cronoInforme(f).c_str());
            nota("esperas %d | f %d: Red (%.0f, %.0f) %s dir %d | %.2f ms de media, peor %.1f, %d lentos | dibuja (CPU hasta el swap) %.2f ms\n", esperas, f, p.x, p.y,
                 est == RUN ? "corre" : est == STOP ? "frena" : est == FIDGET ? "espera" : "quieta", numDir(cosm, B.dirs), suma / 594, peor, lentos, cpu / 600000.);
            if (okG) guionesInforme(); combateInforme(); funcionesInforme(); royceInforme(); nota("%s", turnoInforme().c_str()); nota("%s", hudInforme().c_str()); nota("%s", limitesInforme().c_str()); nota("%s", mejorasInforme().c_str()); nota("%s", termInforme().c_str()); nota("%s", mejoraInforme().c_str()); nota("%s", mundoInforme().c_str()); if (!lentosD.empty()) { nota("%s", lentosD.c_str()); lentosD.clear(); } notaVuelca(); nota("  guiones %.2f ms por fotograma\n", tGui / 600000.); tGui = 0;
            suma = peor = cpu = 0; lentos = 0; f = 0;
        }
    }
    nota("fin\n"); sceKernelExitProcess(0); return 0;
}
