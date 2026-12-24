// Sonido del juego (se incluye en juego.cpp): Vorbis de TU copia (sonidos.py) en <DIR>port3/son/, sin FMOD.
// Hilo de descodificacion (abre, lee y cierra; nunca el hilo principal, que abrir desde la tarjeta cuesta cientos de ms)
// y hilo de salida que mezcla a 48 kHz en bloques de 1024 muestras (lo de la prueba 4: 3 pistas + 16 efectos < 10 % de un nucleo).
// Estados de una voz: LIBRE -principal-> PEDIDA -desc-> SUENA -desc, al acabar sin bucle-> ACABA -salida, vacia-> CERRAR -desc-> LIBRE
#include <vorbis/vorbisfile.h>
#ifdef __vita__
#include <psp2/audioout.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>
#endif
#include <map>

enum { S_LIBRE, S_PEDIDA, S_SUENA, S_ACABA, S_CERRAR };
enum { C_MUSICA, C_AMBIENTE, C_VOZ, C_EFECTO };
static const int SNV = 24, SMAXEF = 14, SAN = 32768, SGR = 1024;   // anillo de ~1,4 s: abrir un archivo de la tarjeta para al hilo de descodificacion
struct SFich { uint8_t* d; long n, p, base; SceUID fd; uint8_t c[32768]; long c0, c1; };
static size_t sLee(void* b, size_t s, size_t k, void* x) {
    SFich* f = (SFich*)x; long q = s * k, h = 0; if (q > f->n - f->p) q = f->n - f->p;
    while (h < q) {
        if (f->p < f->c0 || f->p >= f->c1) { int r = sceIoPread(f->fd, f->c, sizeof f->c, f->base + f->p); if (r <= 0) break; f->c0 = f->p; f->c1 = f->p + r; }
        long m = f->c1 - f->p; if (m > q - h) m = q - h;
        memcpy((uint8_t*)b + h, f->c + f->p - f->c0, m); h += m; f->p += m;
    }
    return h / s;
}
static int sSalta(void* x, ogg_int64_t o, int w) { SFich* f = (SFich*)x; long p = w == SEEK_SET ? o : w == SEEK_CUR ? f->p + o : f->n + o; if (p < 0 || p > f->n) return -1; f->p = p; return 0; }
static long sDonde(void* x) { return ((SFich*)x)->p; }
struct Voz {
    volatile int estado; int canal, bucle, grupo, empezada, capa; char nom[64];   // grupo: las capas de un mismo evento empiezan juntas
    float vol, volA, volPaso; volatile int quitar;      // volumen actual, objetivo y cambio por bloque; quitar: al llegar a 0, cerrar
    SFich f; OggVorbis_File vf; int ch, hz; float an[SAN][2]; volatile uint32_t esc, lei; double fr;
};
static Voz* voces; static volatile int sSalir; static int sCortes, sBloques; static float sPico; static float volCanal[4] = {.45f, .5f, .8f, .6f}; static int sGrupo;
static void sNota(const char* m, const char* n);
static std::map<std::string, std::pair<long, long>> sPaquete;      // sonidos dentro de son/Paquete11.pak (paquete_son.py): posicion y bytes. Solo se escribe al cargar
static volatile bool sPausaVoz = false, sFiltro = false;            // PauseSpeech; SetAudioFocusEffect (musica y ambiente apagados de agudos al planear)
static float sMusVol = 1;                                           // SetSoundCueValue Pause: la musica baja con la terminal abierta
// capas de una musica que los guiones suben y bajan por su nombre (SetSoundCueValue): MainThemeDRUMS -> Drums, ...VOCALS -> Vocals, ...HUMMING -> VocalsFocus
// APROXIMADO: voces y tarareo empiezan apagados (los guiones los suben al empezar Turn() y los bajan al ejecutar); lo demas, encendido
enum { K_TODO, K_BATERIA, K_VOCES, K_TARAREO, K_GUITARRA, K_TECLAS, K_N };
static float capaVol[K_N] = {1, 1, 0, 0, 1, 1}, capaMeta[K_N] = {1, 1, 0, 0, 1, 1}, capaPaso[K_N];      // capaPaso: cambio por bloque
static int sCapaDe(const std::string& n) {
    static const std::pair<const char*, int> c[] = {{"DRUMS", K_BATERIA}, {"VOCALS", K_VOCES}, {"HUMMING", K_TARAREO}, {"HUMMINGforMC", K_TARAREO}, {"GUITARS", K_GUITARRA}, {"KEYS", K_TECLAS}, {"GUITAR", K_GUITARRA}, {"VOX", K_VOCES}, {"VOXONLY", K_VOCES}, {"Drums", K_BATERIA}, {"Vocals", K_VOCES}, {"Guitars", K_GUITARRA}, {"Keys", K_TECLAS}};
    for (auto& k : c) { size_t l = strlen(k.first); if (n.size() > l && n.compare(n.size() - l, l, k.first) == 0) return k.second; } return K_TODO;
}
static bool sAbre(Voz& v) {
    char r[128]; memset(&v.f, 0, sizeof v.f); auto ip = sPaquete.find(v.nom); bool pq = ip != sPaquete.end();
    if (pq) snprintf(r, sizeof r, DIR "port3/son/Paquete11.pak"); else snprintf(r, sizeof r, DIR "port3/son/%s.ogg", v.nom);
    v.f.fd = sceIoOpen(r, SCE_O_RDONLY, 0); if (v.f.fd < 0) { sNota("no esta el sonido", v.nom); return false; }
    if (pq) { v.f.base = ip->second.first; v.f.n = ip->second.second; } else v.f.n = sceIoLseek(v.f.fd, 0, SCE_SEEK_END); v.f.c0 = v.f.c1 = -1;
    ov_callbacks cb = {sLee, sSalta, NULL, sDonde};
    if (ov_open_callbacks(&v.f, &v.vf, NULL, 0, cb)) { sceIoClose(v.f.fd); sNota("no abre", v.nom); return false; }
    v.ch = ov_info(&v.vf, -1)->channels; v.hz = ov_info(&v.vf, -1)->rate; v.esc = v.lei = 0; v.fr = 0; return true;
}
static int sHiloDec(SceSize, void*) {
    while (!sSalir) {
        int hizo = 0;
        // abrir un archivo para este hilo mucho rato: antes, llenar las voces que suenan y van cortas de datos (si no, se cortan; prueba 41: 39 cortes en la pelea)
        bool corta = false; for (int k = 0; k < SNV; k++) if (voces[k].estado == S_SUENA && voces[k].esc - voces[k].lei < 16384) corta = true;
        for (int k = 0; k < SNV; k++) {
            Voz& v = voces[k];
            if (v.estado == S_PEDIDA) { if (corta) continue; if (sAbre(v)) v.estado = S_SUENA; else v.estado = S_LIBRE; hizo = 1; continue; }
            if (v.estado == S_CERRAR) { ov_clear(&v.vf); sceIoClose(v.f.fd); __sync_synchronize(); v.estado = S_LIBRE; continue; }
            if (v.estado != S_SUENA || SAN - (v.esc - v.lei) < 2048) continue;
            float** pcm; int bs; long n = ov_read_float(&v.vf, &pcm, 2048, &bs);
            if (n <= 0) { if (n == 0 && v.bucle) ov_pcm_seek(&v.vf, 0); else v.estado = S_ACABA; continue; }
            for (long i = 0; i < n; i++) { uint32_t q = (v.esc + i) % SAN; v.an[q][0] = pcm[0][i]; v.an[q][1] = pcm[v.ch > 1][i]; }
            __sync_synchronize(); v.esc += n; hizo = 1;
        }
        if (!hizo) sceKernelDelayThread(3000);
    }
    return 0;
}
static int sHiloSal(SceSize, void*) {
    static float m[SGR][2], mu[SGR][2], lp[2][2], fil = 0; static int16_t out[2][SGR][2]; int b = 0;
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, SGR, 48000, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0) { sNota("sin puerto de audio", ""); return 0; }
    while (!sSalir) {
        memset(m, 0, sizeof m); memset(mu, 0, sizeof mu); float cap0[K_N], cap1[K_N];
        for (int k = 0; k < K_N; k++) { cap0[k] = capaVol[k]; float d = capaMeta[k] - capaVol[k], s = capaPaso[k]; capaVol[k] = s <= 0 || fabsf(d) <= s ? capaMeta[k] : capaVol[k] + (d > 0 ? s : -s); cap1[k] = capaVol[k]; }
        for (int k = 0; k < SNV; k++) {
            Voz& v = voces[k]; int e = v.estado; if (e != S_SUENA && e != S_ACABA) continue; if (sPausaVoz && v.canal == C_VOZ && !v.quitar) continue;
            float (*sal)[2] = v.canal == C_MUSICA || v.canal == C_AMBIENTE ? mu : m;
            __sync_synchronize();
            uint32_t hay = v.esc - v.lei; double paso = v.hz / 48000.0; uint32_t nec = (uint32_t)(v.fr + SGR * paso) + 2;
            if (!v.empezada) {            // arranque: espera a tener datos en esta y en las demas capas de su grupo
                bool listo = hay >= nec && (hay >= 8192 || e == S_ACABA);      // con colchon: el hilo de descodificacion puede pararse abriendo otro archivo
                for (int j = 0; j < SNV && listo; j++) { Voz& w = voces[j]; if (j != k && w.grupo == v.grupo && !w.empezada && w.estado != S_LIBRE && (w.estado == S_PEDIDA || (w.esc - w.lei < 8192 && w.estado != S_ACABA))) listo = false; }
                if (!listo) { if (e == S_ACABA) v.estado = S_CERRAR; continue; }
                for (int j = 0; j < SNV; j++) if (voces[j].grupo == v.grupo && voces[j].estado != S_LIBRE) voces[j].empezada = 1;
            }
            if (hay < nec) { if (e == S_ACABA) v.estado = S_CERRAR; else sCortes++; continue; }
            float g0 = v.vol * volCanal[v.canal], g1; v.vol += v.volPaso; if ((v.volPaso > 0 && v.vol >= v.volA) || (v.volPaso < 0 && v.vol <= v.volA)) { v.vol = v.volA; v.volPaso = 0; }
            g1 = v.vol * volCanal[v.canal]; if (v.canal == C_MUSICA) { g0 *= cap0[v.capa] * sMusVol; g1 *= cap1[v.capa] * sMusVol; } double u = v.fr; uint32_t r = v.lei;
            for (int i = 0; i < SGR; i++) {
                float l = v.an[r % SAN][0], d = v.an[r % SAN][1], fu = (float)u;
                l += (v.an[(r + 1) % SAN][0] - l) * fu; d += (v.an[(r + 1) % SAN][1] - d) * fu;
                u += paso; while (u >= 1) { u -= 1; r++; }
                float g = g0 + (g1 - g0) * i / SGR; sal[i][0] += l * g; sal[i][1] += d * g;
            }
            v.fr = u; v.lei = r;
            if (v.quitar && v.vol <= 0) v.estado = S_CERRAR;
        }
        // musica y ambiente: paso bajo de dos polos (unos 700 Hz) mientras se planea, con entrada y salida suaves
        { float fm = sFiltro ? 1 : 0; const float A = .088f; for (int i = 0; i < SGR; i++) { fil += (fm - fil) * .0002f;
            for (int c = 0; c < 2; c++) { lp[0][c] += (mu[i][c] - lp[0][c]) * A; lp[1][c] += (lp[0][c] - lp[1][c]) * A; m[i][c] += mu[i][c] + (lp[1][c] * 1.3f - mu[i][c]) * fil; } } }
        for (int i = 0; i < SGR; i++) for (int c = 0; c < 2; c++) { if (fabsf(m[i][c]) > sPico) sPico = fabsf(m[i][c]); float x = m[i][c], ax = fabsf(x);
            if (ax > .8f) x = (x > 0 ? 1 : -1) * (.8f + .2f * tanhf((ax - .8f) / .2f));   // limitador suave: por encima de 0,8 se curva hacia 1, sin recortar
            float s = x * 32767; out[b][i][c] = s > 32767 ? 32767 : s < -32768 ? -32768 : (int16_t)s; }
        sceAudioOutOutput(port, out[b]); b ^= 1; sBloques++;
    }
    sceAudioOutOutput(port, NULL); sceAudioOutReleasePort(port); return 0;
}
// ---- desde el hilo principal ----
static std::map<std::string, std::vector<std::string>> eventosSon;
static std::string avisosSon;
static void sNota(const char* m, const char* n) { if (avisosSon.size() < 2000) { avisosSon += "  sonido: "; avisosSon += m; avisosSon += " "; avisosSon += n; avisosSon += "\n"; } }
static bool sonidoInicia() {
    FILE* f = fopen(rutaMapa("sonidos.txt", "port3/son/Sonidos11.txt").c_str(), "r"); if (!f) { nota("no esta la lista de sonidos de %s\n", mapaActual.c_str()); return false; }
    char lin[512]; while (fgets(lin, sizeof lin, f)) { char* t = strtok(lin, " \r\n"); if (!t) continue; std::string ev = t; while ((t = strtok(NULL, " \r\n"))) eventosSon[ev].push_back(t); }
    fclose(f);
    if (FILE* q = fopen(DIR "port3/son/Paquete11.pak", "rb")) {
        char mg[4]; uint32_t n = 0; if (fread(mg, 1, 4, q) == 4 && !memcmp(mg, "PAK1", 4) && fread(&n, 4, 1, q) == 1)
            for (uint32_t i = 0; i < n; i++) { char nm[48]; uint32_t v[2]; if (fread(nm, 1, 48, q) != 48 || fread(v, 4, 2, q) != 2) break; nm[47] = 0; sPaquete[nm] = {(long)v[0], (long)v[1]}; }
        fclose(q); nota("paquete de sonidos: %d\n", (int)sPaquete.size());
    } else nota("no esta port3/son/Paquete11.pak\n");
    voces = (Voz*)memalign(64, sizeof(Voz) * SNV); memset(voces, 0, sizeof(Voz) * SNV);
    SceUID a = sceKernelCreateThread("son_dec", sHiloDec, 0x10000100, 0x10000, 0, 0, NULL), b = sceKernelCreateThread("son_sal", sHiloSal, 0x10000100 - 10, 0x8000, 0, 0, NULL);
    sceKernelStartThread(a, 0, NULL); sceKernelStartThread(b, 0, NULL);
    nota("sonido: %d eventos\n", (int)eventosSon.size()); return true;
}
static std::string sLimpia(const std::string& n) { size_t i = 0; while (i < n.size() && n[i] == '/') i++; std::string r = n.substr(i); for (auto& c : r) if (c == ' ') c = '_'; return r; }
// funde y quita lo que suena en un canal (dur en s)
static void sonidoFunde(int canal, float dur) {
    if (!voces) return;
    for (int k = 0; k < SNV; k++) { Voz& v = voces[k]; if ((v.estado == S_SUENA || v.estado == S_PEDIDA) && v.canal == canal) { v.volA = 0; v.volPaso = -std::max(v.vol, .01f) / std::max(1.f, dur * 48000 / SGR); v.quitar = 1; } }
}
// los efectos no pasan de SMAXEF voces a la vez: asi la musica, el ambiente y las voces siempre tienen sitio. Lo que aun asi no quepa (no efectos), se reintenta
struct SPend { std::string n; int canal, bucle, grupo; float vol, entrada; }; static std::vector<SPend> sPend; static int sSinSitio = 0;
static bool sPonVoz(const SPend& s) {
    int k = -1, ef = 0; for (int j = 0; j < SNV; j++) { if (voces[j].estado == S_LIBRE) { if (k < 0) k = j; } else if (voces[j].canal == C_EFECTO) ef++; }
    if (k < 0 || (s.canal == C_EFECTO && ef >= SMAXEF)) return false;
    Voz& v = voces[k]; snprintf(v.nom, sizeof v.nom, "%s", s.n.c_str()); v.canal = s.canal; v.bucle = s.bucle; v.quitar = 0; v.grupo = s.grupo; v.empezada = 0; v.capa = s.canal == C_MUSICA ? sCapaDe(s.n) : K_TODO;
    if (s.entrada > 0) { v.vol = 0; v.volA = s.vol; v.volPaso = s.vol / (s.entrada * 48000 / SGR); } else { v.vol = v.volA = s.vol; v.volPaso = 0; }
    __sync_synchronize(); v.estado = S_PEDIDA; return true;
}
static void sonidoPaso() { for (size_t i = 0; i < sPend.size();) if (sPonVoz(sPend[i])) sPend.erase(sPend.begin() + i); else i++; }
static bool sonidoGrupo(int g) { if (!voces) return false; for (auto& s : sPend) if (s.grupo == g) return true; for (int k = 0; k < SNV; k++) if (voces[k].estado != S_LIBRE && voces[k].grupo == g && !voces[k].quitar) return true; return false; }
static void sonidoGrupoQuita(int g, float dur) {
    if (!voces) return; for (size_t i = 0; i < sPend.size();) if (sPend[i].grupo == g) sPend.erase(sPend.begin() + i); else i++;
    for (int k = 0; k < SNV; k++) { Voz& v = voces[k]; if (v.grupo == g && (v.estado == S_SUENA || v.estado == S_PEDIDA)) { v.volA = 0; v.volPaso = -std::max(v.vol, .01f) / std::max(1.f, dur * 48000 / SGR); v.quitar = 1; } }
}
// SetSoundCueValue: sube o baja una capa de la musica en dur s
static int sCapaNombre(const std::string& n) { return n == "Drums" ? K_BATERIA : n == "Vocals" ? K_VOCES : n == "VocalsFocus" ? K_TARAREO : n == "Guitars" ? K_GUITARRA : n == "Keys" ? K_TECLAS : -1; }
static void sonidoCapa(int k, float v, float dur) { capaMeta[k] = v; capaPaso[k] = dur > 0 ? std::max(1e-5f, fabsf(v - capaVol[k]) / (dur * 48000 / SGR)) : 0; }
static std::map<std::string, int> sUltGrupo;      // el ultimo grupo de cada evento (StopSound)
static std::map<std::string, std::string> sCambia;      // SwapSound: un sonido en lugar de otro (pasos en la arena)
static bool sonidoToca(const std::string& ev0, int canal, bool bucle, float vol = 1, float entrada = 0) {
    if (!voces) return false;
    std::string ev = sLimpia(ev0); if (!sCambia.empty()) { auto c = sCambia.find(ev); if (c != sCambia.end()) ev = c->second; } auto it = eventosSon.find(ev); if (it == eventosSon.end()) { sNota("sin datos:", ev.c_str()); return false; }
    sUltGrupo[ev] = ++sGrupo;
    std::vector<std::string> lista = it->second;
    if (!lista.empty() && lista[0] == "?") lista = {lista[1 + rand() % (lista.size() - 1)]};   // variantes: una al azar, como FMOD
    for (auto& n : lista) {
        SPend s{n, canal, bucle, sGrupo, vol, entrada}; if (sPonVoz(s)) continue;
        if (canal == C_EFECTO) { sSinSitio++; return false; } sPend.push_back(s); sNota("espera voz libre:", n.c_str());
    }
    return true;
}
static void sonidoOlvida(int canal) { for (size_t i = 0; i < sPend.size();) if (sPend[i].canal == canal) sPend.erase(sPend.begin() + i); else i++; }
static bool sonidoSuena(int canal) { if (!voces) return false; for (int k = 0; k < SNV; k++) if (voces[k].estado != S_LIBRE && voces[k].canal == canal && !voces[k].quitar) return true; return false; }
// para el registro: que suena ahora, pico de la mezcla y cortes (el agente no graba el audio: esto es lo que se puede medir)
static std::string sonidoInforme() {
    if (!voces) return "";
    std::string r = "  sonido: "; char t[96];
    for (int k = 0; k < SNV; k++) if (voces[k].estado == S_SUENA || voces[k].estado == S_ACABA) { snprintf(t, sizeof t, "%s(%d) ", voces[k].nom, voces[k].canal); r += t; }
    snprintf(t, sizeof t, "| %d bloques, pico %.2f, %d cortes, %d efectos sin sitio\n", sBloques, sPico, sCortes, sSinSitio); r += t; sPico = 0; return r;
}
