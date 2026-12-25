// Animaciones de efectos y objetos (las de Game/Animations que piden los guiones, salvo las de Red): datos de fx.py ('TFX1').
// Se dibujan encima de la escena en la capa de interfaz (sin orden de profundidad ni bloom: aproximado).
static void apunta(const char* f, ...);   // en guiones.cpp
struct FxImg { int pag; float u0, v0, u1, v1, x0, y0, x1, y1; };
struct FxAnim { std::string nom, cadena, hija; int tipo, bucle, angulos; float esc, ox, oy, dur, op0, op1, es0, es1, r, g, b, vel; std::vector<FxImg> imgs; std::vector<int> pasos; int vid = -1, nv = 0; float vz = 0; bool atras = false, aguanta = false; };      // vid: su cuerpo es un video (.vta) de nv imagenes por direccion, a la altura vz; atras: PlayBackwards; aguanta: HoldLastFrame (se queda en la ultima)
static int fxNf(const FxAnim& a) { return a.vid >= 0 ? a.nv : (int)a.imgs.size() / std::max(1, a.angulos); }
// videos de los cuerpos (Sybil): el indice en memoria y cada imagen, de la tarjeta al dibujarla; tres texturas por video, por si la GPU aun usa la anterior
struct FxVideo { Anim an; GLuint tex[6] = {0}; int sig = 0, ult = -1; std::vector<std::array<int16_t, 2>> cuello; };      // cuello: donde va la cabeza en cada imagen, en diezmilesimas de CUELLO (Haunter)
static const float CUELLO = 200; static const int VID_TEX = 6;
static std::vector<FxVideo> fxVideos; static const float ESCALA_VID = .5f;
static bool vidDeRed(const char* n) { return !strncmp(n, "Muse", 4); }      // los de Red ya estan convertidos a .67: la copia oscura (SandboxShowdown01) usa esos mismos
static float escVid(const Anim& a) { return vidDeRed(a.nom) ? ESCALA_VTA : ESCALA_VID; }
static int fxVideo(const char* n) {
    for (size_t i = 0; i < fxVideos.size(); i++) if (!strcmp(fxVideos[i].an.nom, n)) return (int)i;
    FxVideo v; v.an = Anim{strdup(n), 1, 1, 60, false}; v.an.dir = !strcmp(n, "MuseIdle") || !strcmp(n, "MuseRun") || !strcmp(n, "MuseStop") || !strcmp(n, "MuseFidget") ? "port1" : "port3"; v.an.disco = true; if (!cargaAnim(v.an)) return -1;
    glGenTextures(VID_TEX, v.tex); for (GLuint t : v.tex) { glBindTexture(GL_TEXTURE_2D, t); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); }
    fxVideos.push_back(std::move(v)); return (int)fxVideos.size() - 1;
}
static GLuint fxVideoTex(int k, int i) {
    FxVideo& v = fxVideos[k]; Anim& A = v.an; if (i < 0 || i >= (int)A.n) return 0; if (i == v.ult) return v.tex[(v.sig + VID_TEX - 1) % VID_TEX];
    int raw = (A.w / 4) * (A.h / 4) * 16; dxt.resize(raw); if (lz4(bytesDe(A, i), A.pos[i + 1] - A.pos[i], dxt.data(), raw) != raw) return 0;
    GLuint t = v.tex[v.sig]; v.sig = (v.sig + 1) % VID_TEX; v.ult = i; glBindTexture(GL_TEXTURE_2D, t); glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, A.w, A.h, 0, raw, dxt.data()); return t;
}
struct FxInst { int a, cosa; float t; bool parar; float esc = 1, oz = 0; bool quieto = false, fijo = false; float fx = 0, fy = 0, vida = -1, dx = 0, dy = 0, ang = 99; };   // vida: s que le quedan a un efecto en bucle con fin (efecto de muerte); -1 = sin fin   // fijo: en un punto (efectos de muerte, golpes)   // esc y oz: escala y altura de la unidad; quieto: patas paradas
// tipos de unidad del mapa (fx.py, UNI1): grafico, patas, escala (MinScale), altura (OffsetZ), vida y velocidad
struct UniTipo { std::string nom, gr, pa, ataque, golpe, muerte, nace, bala, fogonazo, huevo; bool inmune = false; float esc, oz, hp, vel, carga, cargador, enfria, recarga, alcance, dano, alcBala, nBalas, para, vision, giro; };
static std::vector<UniTipo> uniTipos;
// huevos (fx.py, HUE1) y obstaculos que se rompen (OBS1)
struct HuevoT { std::string nom, gr, grSale, nace, fxCoge, fxNace; float tNace, dist; };
struct ObsT { std::string nom, golpe, muerte; float hp, regen, r0, r1, radio; };
static std::vector<HuevoT> huevoTipos; static std::vector<ObsT> obsTipos;
// estado de combate de cada cosa (combate.cpp): tipo de unidad, de obstaculo o de huevo; vida, destello, muerte, aturdido, direccion, IA, fase del arma...
struct Viva { int tipo = -1, obs = -1, huevo = -1, fase = 0, tiros = 0; float vida = 0, golpe = 0, rojo = 0, fallo = 0, fin = -1, aturde = 0, ang = 0, t = 0, renace = -1, nace = -1, z = 0, vz = 0, opac = 1, sig = 1;
              bool iaMira = false, iaAnda = false, iaAtaca = false, anda = false, aire = false; };
static std::vector<Viva> vivas;
// las cosas que son unidad, obstaculo que se rompe o huevo: unos cientos de las miles del mapa. Los bucles de combate van por aqui: repasarlas todas por cada enemigo de apoyo era lo mas caro del fotograma
static std::vector<int> vivos; static std::vector<uint8_t> enVivos;
static void anotaVivo(int c) { if (c >= (int)enVivos.size()) enVivos.resize(c + 512, 0); if (!enVivos[c]) { enVivos[c] = 1; vivos.push_back(c); } }      // solo crece y por el final: se puede anotar dentro de un bucle
#define PARA_VIVOS(T, c) for (size_t n_##c = 0; n_##c < vivos.size(); n_##c++) if (T c = (T)vivos[n_##c]; true)
#define PARA_VIVOS_SI(T, c, cond) for (size_t n_##c = 0; n_##c < vivos.size() && (cond); n_##c++) if (T c = (T)vivos[n_##c]; true)
static std::unordered_map<uint32_t, uint32_t> iaInicial;
// por cosa: vida, destello del golpe (s) y tiempo desde que murio (-1 = viva); los usa combate.cpp
static const float UNI_DESVANECE = .4f;
// Flyers (FlyerSettings.xml; RainComponent + Flyer del original): particulas de ambiente que nacen al azar, vuelan en linea recta, giran y se desvanecen
struct FlyTex { FxImg m; float r, g, b; };
struct FlyDef { std::string nom; int maxN; float entre, vel, vMin, vMax, aMin, aMax, rMin, rMax, vidaMin, vidaMax, fIn, fOut; bool mundo, envuelve, bordes, luz, volteaH, volteaV; std::vector<std::array<float, 3>> capas; std::vector<FlyTex> tex; };
struct Fly { float x, y, dx, dy, vel, op, fade, fv, ang, rv, vida, esc; int tex; bool fh, fv2; };
struct FlyGrupo { int def; bool activo = true, nace = true, desv = false; float prox = 0; std::vector<Fly> v; };
static std::vector<FlyDef> flyDefs; static std::vector<FlyGrupo> flyGrupos;
static std::vector<FxAnim> fxAnims; static std::unordered_map<std::string, int> fxPorNombre; static std::vector<GLuint> fxPags; static std::vector<FxInst> fxVivas;
static void cargaFxDe(const std::string& ruta, bool comun) {
    const uint32_t pag0 = (uint32_t)fxPags.size();
    FILE* f = fopen(ruta.c_str(), "rb"); if (!f) { apunta("fx: no esta %s\n", ruta.c_str()); return; }
    char mg[4]; uint32_t np, na; fread(mg, 1, 4, f); fread(&np, 4, 1, f); fread(&na, 4, 1, f); double mb = 0;
    for (uint32_t i = 0; i < np; i++) {
        uint32_t h[3]; fread(h, 4, 3, f); void* b = malloc(h[2]); fread(b, 1, h[2], f); GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
        glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, h[0], h[1], 0, h[2], b); free(b);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); fxPags.push_back(t); mb += h[2] / 1048576.;
    }
    for (uint32_t i = 0; i < na; i++) {
        char n[3][64]; uint8_t by[4]; float fl[12]; uint32_t ni, ns; fread(n, 64, 3, f); fread(by, 1, 4, f); fread(fl, 4, 12, f); fread(&ni, 4, 1, f); fread(&ns, 4, 1, f);
        FxAnim a; a.nom = n[0]; a.cadena = n[1]; a.hija = n[2]; a.tipo = by[0]; a.bucle = by[1]; a.angulos = by[2]; a.atras = by[3];
        a.esc = fl[0]; a.ox = fl[1]; a.oy = fl[2]; a.dur = fl[3]; a.op0 = fl[4]; a.op1 = fl[5]; a.es0 = fl[6]; a.es1 = fl[7]; a.r = fl[8]; a.g = fl[9]; a.b = fl[10]; a.vel = fl[11] > 0 ? fl[11] : 1; if (a.tipo == 0 && a.vel > 1) a.vel /= 60;      // PlaySpeed de un BOOK: imagenes por segundo
        a.aguanta = by[1] == 2; if (a.aguanta) a.bucle = 0;
        for (uint32_t k = 0; k < ns; k++) { uint16_t p; fread(&p, 2, 1, f); a.pasos.push_back(p); }
        for (uint32_t k = 0; k < ni; k++) { FxImg m; fread(&m, 4, 9, f); m.pag += pag0; a.imgs.push_back(m); }
        if (comun && fxPorNombre.count(a.nom)) continue;      // manda la del mapa
        fxPorNombre[a.nom] = (int)fxAnims.size(); fxAnims.push_back(a);
    }
    if (comun) { fclose(f); apunta("fx comunes: %u animaciones, %u paginas (%.1f MB de VRAM)\n", na, np, mb); return; }
    char m4[4]; uint32_t nf = 0;
    while (fread(m4, 1, 4, f) == 4) {
    if (!memcmp(m4, "UNI2", 4)) {
        uint32_t nu = 0; fread(&nu, 4, 1, f);
        for (uint32_t i = 0; i < nu; i++) {
            char n[3][64], ex[6][64], hv[64]; float fl[4], nm[11]; fread(n, 64, 3, f); fread(fl, 4, 4, f); fread(ex, 64, 6, f); fread(nm, 4, 11, f); fread(hv, 1, 64, f);
            UniTipo u; u.nom = n[0]; u.gr = n[1]; u.pa = n[2]; u.esc = fl[0]; u.oz = fl[1]; u.hp = fl[2]; u.vel = fl[3];
            u.ataque = ex[0]; u.golpe = ex[1]; u.muerte = ex[2]; u.nace = ex[3]; u.bala = ex[4]; u.fogonazo = ex[5];
            u.carga = nm[0]; u.cargador = nm[1]; u.enfria = nm[2]; u.recarga = nm[3]; u.alcance = nm[4]; u.dano = nm[5]; u.alcBala = nm[6]; u.nBalas = nm[7]; u.para = nm[8]; u.vision = nm[9]; u.giro = nm[10];
            u.huevo = hv; uniTipos.push_back(u);
        }
        continue;
    }
    if (!memcmp(m4, "HUE1", 4)) {
        uint32_t n = 0; fread(&n, 4, 1, f);
        for (uint32_t i = 0; i < n; i++) { char a[64], b[64], c[64], d[64], e[64], g[64]; float t, di; fread(a, 1, 64, f); fread(b, 1, 64, f); fread(c, 1, 64, f); fread(&t, 4, 1, f); fread(d, 1, 64, f); fread(&di, 4, 1, f); fread(e, 1, 64, f); fread(g, 1, 64, f);
            HuevoT h; h.nom = a; h.gr = b; h.grSale = c; h.tNace = t; h.nace = d; h.dist = di; h.fxCoge = e; h.fxNace = g; huevoTipos.push_back(h); }
        continue;
    }
    if (!memcmp(m4, "IAU1", 4)) {      // IA con la que empieza cada unidad (bits: 1 mira, 2 anda, 4 ataca)
        uint32_t n = 0; fread(&n, 4, 1, f); for (uint32_t i = 0; i < n; i++) { uint32_t v[2]; fread(v, 4, 2, f); iaInicial[v[0]] = v[1]; }
        continue;
    }
    if (!memcmp(m4, "VID1", 4)) {
        uint32_t n = 0; fread(&n, 4, 1, f); for (uint32_t i = 0; i < n; i++) { char a[64], v[64]; uint32_t k; float z; fread(a, 1, 64, f); fread(v, 1, 64, f); fread(&k, 4, 1, f); fread(&z, 4, 1, f);
            auto it = fxPorNombre.find(a); if (it != fxPorNombre.end()) { FxAnim& q = fxAnims[it->second]; q.vid = fxVideo(v); q.nv = (int)k; q.vz = z; } }
        continue;
    }
    if (!memcmp(m4, "CUE1", 4)) {      // cuello de cada imagen de un video
        uint32_t n = 0; fread(&n, 4, 1, f); for (uint32_t i = 0; i < n; i++) { char v[64]; uint32_t k = 0; fread(v, 1, 64, f); fread(&k, 4, 1, f); std::vector<std::array<int16_t, 2>> q(k); fread(q.data(), 4, k, f); int d = fxVideo(v); if (d >= 0) fxVideos[d].cuello.swap(q); }
        continue;
    }
    if (!memcmp(m4, "OBS1", 4)) {
        uint32_t n = 0; fread(&n, 4, 1, f);
        for (uint32_t i = 0; i < n; i++) { char a[64], b[64], c[64]; float v[5]; fread(a, 1, 64, f); fread(v, 4, 5, f); fread(b, 1, 64, f); fread(c, 1, 64, f);
            ObsT o; o.nom = a; o.hp = v[0]; o.regen = v[1]; o.r0 = v[2]; o.r1 = v[3]; o.radio = v[4]; o.golpe = b; o.muerte = c; obsTipos.push_back(o); }
        continue;
    }
    if (!memcmp(m4, "FLY1", 4) && fread(&nf, 4, 1, f) == 1)
        for (uint32_t i = 0; i < nf; i++) {
            char n[64]; uint32_t mx, nc, nt; float fl[12]; uint8_t b[8]; fread(n, 1, 64, f); fread(&mx, 4, 1, f); fread(fl, 4, 12, f); fread(b, 1, 8, f); fread(&nc, 4, 1, f); fread(&nt, 4, 1, f);
            FlyDef d; d.nom = n; d.maxN = (int)mx; d.entre = fl[0]; d.vel = fl[1]; d.vMin = fl[2]; d.vMax = fl[3]; d.aMin = fl[4]; d.aMax = fl[5]; d.rMin = fl[6]; d.rMax = fl[7];
            d.vidaMin = fl[8]; d.vidaMax = fl[9]; d.fIn = fl[10]; d.fOut = fl[11]; d.mundo = b[0]; d.envuelve = b[1]; d.bordes = b[2]; d.luz = b[3]; d.volteaH = b[4]; d.volteaV = b[5];
            for (uint32_t k = 0; k < nc; k++) { std::array<float, 3> c; fread(c.data(), 4, 3, f); d.capas.push_back(c); }
            for (uint32_t k = 0; k < nt; k++) { FlyTex t; fread(&t.m, 4, 9, f); fread(&t.r, 4, 3, f); d.tex.push_back(t); }
            flyDefs.push_back(d);
        }
    break;
    }
    fclose(f); apunta("fx: %u animaciones, %d tipos de unidad, %d huevos, %d obstaculos con vida, %u flyers, %u paginas (%.1f MB de VRAM)\n", na, (int)uniTipos.size(), (int)huevoTipos.size(), (int)obsTipos.size(), nf, np, mb);
}
static void cargaFx() { cargaFxDe(rutaMapa("fx.bin", "port3/fx/Fx_Welcome01l.bin"), false); cargaFxDe(DIR "port3/fx/FxGolpes.bin", true); }
static std::unordered_map<int, V2> fijoCosa;      // cosas sin dibujo fijas a la pantalla (Teleport con Offset): su sitio en 1920x1080
static V2 fxDesp{0, 0};                            // desplazamiento de lo que se ponga ahora (OffsetX/OffsetY de PlayOverheadAnimation)
static float fxAng = 99;                          // hacia donde mira lo que se ponga ahora (99: a Red)
static FxInst* fxPon(const std::string& n, int cosa, float esc = 1, float oz = 0) {
    auto it = fxPorNombre.find(n); if (it == fxPorNombre.end()) return nullptr;
    if (cosa == -2) { FxInst q; q.ang = fxAng; q.a = it->second; q.cosa = -2; q.t = 0; q.parar = false; q.esc = esc; q.oz = oz; fxVivas.push_back(q); return &fxVivas.back(); }
    for (auto& v : fxVivas) if (v.a == it->second && v.cosa == cosa && v.dx == fxDesp.x && v.dy == fxDesp.y) { v.t = 0; v.parar = false; return &v; }     // otra vez la misma: vuelve a empezar
    FxInst q; q.a = it->second; q.cosa = cosa; q.t = 0; q.parar = false; q.esc = esc; q.oz = oz; q.dx = fxDesp.x; q.dy = fxDesp.y; fxVivas.push_back(q); size_t k = fxVivas.size() - 1;
    const FxAnim& a = fxAnims[it->second]; if (!a.hija.empty()) fxPon(a.hija, cosa, esc, oz);
    return &fxVivas[k];
}
static float fxLargo(const FxAnim& a);
// efecto suelto en un punto del mundo (no sigue a nadie)
static void fxPonEn(const std::string& n, float x, float y, float esc = 1, float oz = 0, float dura = -1) {
    FxInst* p = fxPon(n, -2, esc, oz); if (!p) return; p->fijo = true; p->fx = x; p->fy = y;
    const FxAnim& a = fxAnims[p->a]; if (a.bucle && dura > 0) p->vida = dura;
    if (!a.bucle && dura <= 0) dura = fxLargo(a);      // la hija en bucle dura lo que su padre (SummonerOnHit -> SummonerIdleEggs)
    if (!a.hija.empty()) fxPonEn(a.hija, x, y, esc, oz, dura);
}
static int uniTipoDe(const std::string& n) { for (size_t i = 0; i < uniTipos.size(); i++) if (uniTipos[i].nom == n) return (int)i; return -1; }
// pone el grafico de una unidad (patas quietas debajo y ojo/cuerpo encima) y su vida
static void ponUnidad(int c, int t) {
    const UniTipo& u = uniTipos[t]; anotaVivo(c); vivas[c].tipo = t; vivas[c].vida = u.hp > 0 ? u.hp : 1;      // sin vida en los datos (la cola de la espina): invulnerable
    if (!u.pa.empty()) { FxInst* p = fxPon(u.pa, c, u.esc, u.oz); if (p) p->quieto = true; }
    fxPon(u.gr, c, u.esc, u.oz);
}
// unidades del mapa: su grafico (ojo o cuerpo, mirando a Red) y, debajo, las patas paradas. Solo se ven si estan activas
static int fxUnidades() {
    int n = 0, no = 0; cosas.reserve(cosas.size() + 512); vivas.assign(cosas.size(), Viva()); vivos.clear(); enVivos.assign(cosas.size() + 512, 0);     // reserva: los huevos y lo que nace se anaden sin mover el vector
    for (size_t c = 0; c < cosas.size(); c++) {
        if (cosas[c].tipo == 1 && cosas[c].nombre != "_PlayerUnit" && !esVehiculo((int)c)) { int t = uniTipoDe(cosas[c].nombre); if (t >= 0) { ponUnidad((int)c, t); n++;
            auto it = iaInicial.find(cosas[c].id); uint32_t b = it == iaInicial.end() ? 0 : it->second; vivas[c].iaMira = b & 1; vivas[c].iaAnda = b & 2; vivas[c].iaAtaca = b & 4; } }
        else for (size_t o = 0; o < obsTipos.size(); o++) if (obsTipos[o].nom == cosas[c].nombre) { anotaVivo((int)c); vivas[c].obs = (int)o; vivas[c].vida = obsTipos[o].hp; no++; break; }
    }
    apunta("unidades: %d dibujadas; %d obstaculos que se rompen\n", n, no); return n;
}
// lo que crean los guiones con SpawnObstacle no tiene dibujo propio: solo la animacion que le ponen, con la opacidad, el tamano y la altura de la cosa (el cubo de datos de TraceReady)
struct Rampa { float v, de, a, t = 0, dur = 0; Rampa(float x) : v(x), de(x), a(x) {} void va(float x, float d) { de = v; a = x; t = 0; dur = d; if (d <= 0) v = x; } void paso(float dt) { if (dur <= 0) return; t += dt; v = de + (a - de) * std::min(1.f, t / dur); if (t >= dur) dur = 0; } };
struct Suelta { Rampa opac{1}, esc{1}, z{0}; }; static std::map<int, Suelta> sueltas;
static bool fxEnPantalla = false;      // fxDibuja: solo lo fijo a la pantalla (encima de la interfaz) o solo lo del mundo
static bool fxTiene(const std::string& n) { return fxPorNombre.count(n) > 0; }
// StopAnimation: las que hacen bucle pasan a su ChainTo (p. ej. DebuffBack -> DebuffDissipateBack); el resto se quita
static void fxQuita(const std::string& n, int cosa) {
    for (auto& v : fxVivas) if (v.cosa == cosa && (n.empty() || fxAnims[v.a].nom == n)) v.parar = true;
}
// quita ya de una cosa las animaciones cuyo nombre empieza asi (para cambiarle el cuerpo)
static void fxQuitaCuerpo(int cosa, const char* prefijo) {
    size_t L = strlen(prefijo); for (size_t i = 0; i < fxVivas.size(); i++) if (fxVivas[i].cosa == cosa && fxAnims[fxVivas[i].a].nom.compare(0, L, prefijo) == 0) { fxVivas.erase(fxVivas.begin() + i); i--; }
}
static float fxLargo(const FxAnim& a) {      // duracion de una pasada (s); 0 = indefinida
    if (a.tipo == 2) return a.dur;
    if (a.tipo == 1 && !a.pasos.empty()) { int s = 0; for (int p : a.pasos) s += p; return s / 60.f / a.vel; }
    int nf = fxNf(a); return a.dur > 0 ? a.dur : nf / 60.f / a.vel;
}
static int fxImagen(const FxAnim& a, float t) {
    int nf = fxNf(a); if (nf <= 1) return 0;
    if (a.atras && !a.pasos.empty()) { int fr = (int)(t * 60 * a.vel), k = (int)a.pasos.size() - 1; for (; k > 0; k--) { fr -= a.pasos[k]; if (fr < 0) break; } return std::min(k, nf - 1); }
    if (t < 0) return 0;
    if (a.tipo == 1 && !a.pasos.empty()) { int fr = (int)(t * 60 * a.vel), k = 0; for (; k < (int)a.pasos.size() - 1; k++) { fr -= a.pasos[k]; if (fr < 0) break; } return std::min(k, nf - 1); }
    float L = fxLargo(a); return std::min(nf - 1, (int)(t / std::max(L, 1e-3f) * nf));
}
static float dtDeRed = 0;            // lo que avanzan los proyectiles y efectos de Red: al ejecutar Turn, a su ritmo y no al del mundo (turn.cpp)
static void fxPaso(float dt) {
    PARA_VIVOS(size_t, c) {
        Viva& w = vivas[c]; if (w.golpe > 0) w.golpe -= dt; if (w.rojo > 0) w.rojo -= dt; if (w.fallo > 0) w.fallo -= dt;
        if (w.fin >= 0 && w.fin < UNI_DESVANECE && (w.fin += dt) >= UNI_DESVANECE) { cosas[c].activa = false; fxQuita("", (int)c); }
    }
    for (auto& s : sueltas) { s.second.opac.paso(dt); s.second.esc.paso(dt); s.second.z.paso(dt); }
    // las patas solo se mueven mientras la unidad anda
    for (auto& v : fxVivas) if (v.cosa >= 0 && v.cosa < (int)vivas.size() && vivas[v.cosa].tipo >= 0 && fxAnims[v.a].nom == uniTipos[vivas[v.cosa].tipo].pa) v.quieto = !vivas[v.cosa].anda;
    struct Sigue { std::string n; int c; V2 d; float e, z; }; std::vector<Sigue> siguen; struct Fijo { std::string n; float x, y, e; }; std::vector<Fijo> fijos;
    for (size_t i = 0; i < fxVivas.size(); i++) {
        FxInst& v = fxVivas[i]; const FxAnim& a = fxAnims[v.a]; if (!v.quieto) v.t += v.cosa == -1 || a.nom.compare(0, 5, "Snipe") == 0 ? dtDeRed : dt; float L = fxLargo(a);
        bool fin = v.parar || (!a.bucle && !a.aguanta && L > 0 && v.t >= L) || (v.vida >= 0 && (v.vida -= dt) <= 0);
        if (a.bucle && L > 0 && v.t >= L) v.t = fmodf(v.t, L);
        if (fin) { if (!a.cadena.empty() && (a.bucle || !v.parar)) { if (v.fijo) fijos.push_back({a.cadena, v.fx, v.fy, v.esc}); else siguen.push_back({a.cadena, v.cosa, {v.dx, v.dy}, v.esc, v.oz}); } fxVivas.erase(fxVivas.begin() + i); i--; }
    }
    for (auto& s : siguen) { fxDesp = s.d; fxPon(s.n, s.c, s.e, s.z); } fxDesp = {0, 0};
    for (auto& s : fijos) fxPonEn(s.n, s.x, s.y, s.e);
}
// pos(cosa) da el lugar en el mundo; aPant pasa del mundo a la pantalla de 960x544 con su escala
// las de varias direcciones (ojos de las unidades) miran a Red: imagen = direccion * NumFrames + n
template <class P, class S> static void fxDibuja(P pos, S aPant, float escPant, V2 red) {
    static int ataques = -1; (void)ataques;
    for (auto& v : fxVivas) {
        auto fj = v.fijo ? fijoCosa.end() : fijoCosa.find(v.cosa); if ((fj != fijoCosa.end()) != fxEnPantalla) continue;
        const FxAnim* pa = &fxAnims[v.a]; if (pa->imgs.empty() && pa->vid < 0) continue;
        if (v.cosa >= 0 && v.cosa < (int)cosas.size() && !cosas[v.cosa].activa) continue;
        V2 q = v.fijo ? V2{v.fx, v.fy} : pos(v.cosa); float an = v.ang < 90 ? v.ang : atan2f(-(red.y - q.y), red.x - q.x);
        const Viva* w = (v.cosa >= 0 && v.cosa < (int)vivas.size()) ? &vivas[v.cosa] : nullptr;
        if (w && w->tipo >= 0) {
            const UniTipo& u = uniTipos[w->tipo]; an = w->ang; if (w->fallo > 0 && (pa->nom == u.gr || pa->nom == u.pa)) continue;       // el HitGraphic ocupa el sitio del cuerpo
            // disparando: el ojo de ataque en lugar del de reposo 
            if (w->fase == 2 && pa->nom == u.gr && !u.ataque.empty()) { auto it = fxPorNombre.find(u.ataque); if (it != fxPorNombre.end() && !fxAnims[it->second].imgs.empty()) pa = &fxAnims[it->second]; }
        }
        const FxAnim& a = *pa; int nf = fxNf(a), dir = 0;
        if (a.angulos > 1) { an = fmodf(an, 6.2831853f); if (an < 0) an += 6.2831853f; float paso = 6.2831853f / a.angulos; dir = (int)((an + paso / 2) / paso) % a.angulos; }
        if (a.vid < 0) { size_t ix = (size_t)(dir * nf + fxImagen(a, v.t)); if (ix >= a.imgs.size()) { static int avisos; if (avisos++ < 5) apunta("  fx: imagen fuera (%s, dir %d, nf %d, %d imagenes, angulo %f, cosa %d)\n", a.nom.c_str(), dir, nf, (int)a.imgs.size(), an, v.cosa); continue; } }
        FxImg vm{0, 0, 0, 1, 1, 0, 0, 0, 0}; if (a.vid >= 0) { const Anim& A = fxVideos[a.vid].an; vm.x1 = A.w / escVid(A) / 2; vm.y1 = A.h / escVid(A) / 2; vm.x0 = -vm.x1; vm.y0 = -vm.y1; }
        const FxImg& m = a.vid >= 0 ? vm : a.imgs[dir * nf + fxImagen(a, v.t)]; float L = fxLargo(a), k = L > 0 ? std::min(1.f, v.t / L) : 0;
        float op = a.op0 + (a.op1 - a.op0) * k, es = a.esc * v.esc * (a.es0 + (a.es1 - a.es0) * k) * escPant, brillo = 0;
        if (w) { op *= w->opac * w->sig; if (w->fin >= 0) op *= std::max(0.f, 1 - w->fin / UNI_DESVANECE); brillo = std::max(0.f, w->golpe / .15f); }
        float zS = 0; if (v.cosa >= 0 && !sueltas.empty()) { auto s = sueltas.find(v.cosa); if (s != sueltas.end()) { op *= s->second.opac.v; es *= s->second.esc.v; zS = s->second.z.v; } }
        if (v.vida >= 0) op *= std::min(1.f, v.vida / .25f);        // efecto de muerte en bucle: se apaga al final
        bool enEsc = !fxEnPantalla && w && w->tipo >= 0 && cosas[v.cosa].nombre.compare(0, 7, "Monster") != 0;      // las unidades van dentro de la escena: las tapan las fachadas (el jefe grande, no)
        auto pon = [&](GLuint t, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, uint32_t col) { if (enEsc) enMundo(q.x, q.y, [&] { cuadroUI(t, x0, y0, x1, y1, u0, v0, u1, v1, col); }); else cuadroUI(t, x0, y0, x1, y1, u0, v0, u1, v1, col); };
        if (!fxEnPantalla && !enEsc) op *= 1 - velo[3];          // el fundido tambien los tapa
        if (op <= 0) continue;
        float sx, sy; if (fxEnPantalla) { es *= .5f / escPant; sx = (fj->second.x + v.dx + a.ox) * .5f; sy = (fj->second.y + v.dy + a.oy) * 544 / 1080.f; } else aPant(q.x + v.dx + a.ox * v.esc, q.y + v.dy + a.oy * v.esc, sx, sy); sy -= (v.oz + zS + (w ? w->z : 0)) * .866f * escPant;
        uint32_t c = 0xff000000 | (uint32_t)(std::min(1.f, a.b) * 255) << 16 | (uint32_t)(std::min(1.f, a.g) * 255) << 8 | (uint32_t)(std::min(1.f, a.r) * 255);
        if (cosaRoja >= 0 && v.cosa == cosaRoja) c = (c & 0xff0000ff) | ((c >> 8 & 255) * 80 >> 8) << 8 | ((c >> 16 & 255) * 80 >> 8) << 16;
        if (w && w->tipo >= 0 && w->rojo > 0 && w->golpe <= 0 && (a.nom == uniTipos[w->tipo].gr || a.nom == uniTipos[w->tipo].pa || a.nom == uniTipos[w->tipo].golpe)) c = 0xff3030ff;       // tras el destello, la unidad queda roja (medido en el juego: hasta 0,3 s despues del golpe)
        if (a.vid >= 0 && w && a.nom.compare(0, 7, "Haunter") == 0 && a.nom.size() > 4 && a.nom.compare(a.nom.size() - 4, 4, "Head") == 0)      // la cabeza, sobre el cuello del cuerpo
            for (auto& b : fxVivas) if (b.cosa == v.cosa && fxAnims[b.a].vid >= 0 && !fxVideos[fxAnims[b.a].vid].cuello.empty()) {
                const FxAnim& B = fxAnims[b.a]; auto& cu = fxVideos[B.vid].cuello; int db = 0; if (B.angulos > 1) { float ab = fmodf(w->ang, 6.2831853f); if (ab < 0) ab += 6.2831853f; float p = 6.2831853f / B.angulos; db = (int)((ab + p / 2) / p) % B.angulos; }
                size_t ix = db * fxNf(B) + fxImagen(B, b.t); if (ix < cu.size()) { float k = 1e-4f * CUELLO * B.esc * b.esc * escPant; sx += cu[ix][0] * k; sy += B.oy * b.esc * escPant - cu[ix][1] * k; } break; }
        if (a.vid >= 0) { float vy = sy - a.vz * v.esc * escPant; if (sx + m.x1 * es < 0 || sx + m.x0 * es > 960 || vy + m.y1 * es < 0 || vy + m.y0 * es > 544) continue;      // fuera de la pantalla: ni se lee de la tarjeta
            GLuint t = fxVideoTex(a.vid, dir * nf + fxImagen(a, v.t)); if (!t) continue; sy -= a.vz * v.esc * escPant; sinPremult.insert(t);
            pon(t, sx + m.x0 * es, sy + m.y0 * es, sx + m.x1 * es, sy + m.y1 * es, 0, 0, 1, 1, (c & 0xffffff) | (uint32_t)(std::min(1.f, op) * 255) << 24); continue; }
        pon(fxPags[m.pag], sx + m.x0 * es, sy + m.y0 * es, sx + m.x1 * es, sy + m.y1 * es, m.u0, m.v0, m.u1, m.v1, premult(c, op));
        if (brillo > 0) { uint32_t w = (uint32_t)(std::min(1.f, brillo * op) * 255); pon(fxPags[m.pag], sx + m.x0 * es, sy + m.y0 * es, sx + m.x1 * es, sy + m.y1 * es, m.u0, m.v0, m.u1, m.v1, w | w << 8 | w << 16); }   // destello del golpe (suma: alfa 0)
    }
}

// ---- flyers ----
static float azar(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }
static void flyStart(const std::string& n) {
    for (size_t i = 0; i < flyDefs.size(); i++) if (flyDefs[i].nom == n) {
        for (auto& g : flyGrupos) if (g.def == (int)i && g.activo && !g.desv) { g.nace = true; return; }
        FlyGrupo g; g.def = (int)i; flyGrupos.push_back(g); return;
    }
}
static bool flyTiene(const std::string& n) { for (auto& d : flyDefs) if (d.nom == n) return true; return false; }
static void flyStop(const std::string& n) { for (auto& g : flyGrupos) if (flyDefs[g.def].nom == n) g.activo = false; }
static void flyCorta(const std::string& n) { for (auto& g : flyGrupos) if (flyDefs[g.def].nom == n) g.nace = false; }      // StopSpawningFlyers: no nacen mas; los que hay acaban su vida
static void flyFade(const std::string& n, float dur) {     // cada flyer se apaga en dur y no nacen mas
    for (auto& g : flyGrupos) if (g.activo && !g.desv && flyDefs[g.def].nom == n) {
        g.desv = true; g.nace = false; for (auto& q : g.v) { q.vida = 0; if (dur <= 0) q.fade = 0; else q.fv = -1 / dur; }
    }
}
// vista: esquina superior izquierda (x0, y0) y tamano (w, h) en unidades del mundo, o 960x544 para los de pantalla
static void flyPaso(float dt, float cx, float cy, float vw, float vh) {
    for (size_t gi = 0; gi < flyGrupos.size(); gi++) {
        FlyGrupo& g = flyGrupos[gi]; const FlyDef& d = flyDefs[g.def];
        if (!g.activo) { flyGrupos.erase(flyGrupos.begin() + gi); gi--; continue; }
        float ax = d.mundo ? cx - vw / 2 : 0, ay = d.mundo ? cy - vh / 2 : 0, aw = d.mundo ? vw : 1920, ah = d.mundo ? vh : 1088;
        for (size_t i = 0; i < g.v.size(); i++) {      // y 
            Fly& q = g.v[i]; q.x += q.dx * q.vel * dt; q.y += q.dy * q.vel * dt;
            if (d.envuelve) { const FxImg& m = d.tex[q.tex].m; float r = std::max(m.x1 - m.x0, m.y1 - m.y0) * q.esc / 2;
                if (q.x - r > ax + aw) q.x = ax - r; else if (q.x + r < ax) q.x = ax + aw + r;
                if (q.y + r < ay) q.y = ay + ah + r; else if (q.y - r > ay + ah) q.y = ay - r; }
            q.fade = std::max(0.f, std::min(1.f, q.fade + q.fv * dt)); q.ang += q.rv * dt; q.vida -= dt;
            if (q.vida <= 0) { if (q.fv >= 0) q.fv = d.fOut > 0 ? -1 / d.fOut : -1e6f; if (q.fade <= 0) { g.v.erase(g.v.begin() + i); i--; } }
        }
        if (!g.nace) { if (g.v.empty()) g.activo = false; continue; }
        while ((int)g.v.size() < d.maxN && g.prox <= 0) {        // (el nacimiento en los bordes se simplifica: nacen dentro de la vista)
            Fly q; q.tex = rand() % d.tex.size(); int c = rand() % d.capas.size(); q.esc = d.capas[c][1];
            float a = azar(d.aMin, d.aMax); q.dx = cosf(a); q.dy = -sinf(a); q.ang = 0; q.rv = azar(d.rMin, d.rMax);
            q.x = ax + azar(0, aw); q.y = ay + azar(0, ah);
            q.vel = (d.vMax > d.vMin ? azar(d.vMin, d.vMax) : d.vel) * d.capas[c][2];
            q.vida = azar(d.vidaMin, d.vidaMax); if (q.vida <= 0) q.vida = 1e9f;
            q.op = d.capas[c][0]; if (d.fIn == 0) { q.fade = 1; q.fv = 0; } else { q.fade = 0; q.fv = 1 / d.fIn; }
            q.fh = d.volteaH && (rand() & 1); q.fv2 = d.volteaV && (rand() & 1);
            g.v.push_back(q); g.prox = d.entre;
        }
        g.prox -= dt;
    }
}
static void cuadroGiro(GLuint t, float cx, float cy, const FxImg& m, float esc, float ang, bool fh, bool fv, uint32_t c) {
    if (lotesUI.empty() || lotesUI.back().first != t) lotesUI.push_back({t, 0});
    float co = cosf(ang), si = sinf(ang), u0 = fh ? m.u1 : m.u0, u1 = fh ? m.u0 : m.u1, v0 = fv ? m.v1 : m.v0, v1 = fv ? m.v0 : m.v1;
    auto P = [&](float x, float y, float u, float v) { x *= esc; y *= esc; return VUI{cx + x * co - y * si, cy + x * si + y * co, u, v, c}; };
    VUI a = P(m.x0, m.y0, u0, v0), b = P(m.x1, m.y0, u1, v0), d = P(m.x0, m.y1, u0, v1), e = P(m.x1, m.y1, u1, v1);
    VUI q[6] = {a, b, d, b, e, d}; vui.insert(vui.end(), q, q + 6); lotesUI.back().second += 6;
}
// mundo: x de pantalla = 480 + (x - cx) * k; los de pantalla viven en 1920x1088 y se escalan a 960x544
static void flyDibuja(float cx, float cy, float k) {
    for (auto& g : flyGrupos) { const FlyDef& d = flyDefs[g.def];
        for (auto& q : g.v) {
            const FlyTex& t = d.tex[q.tex]; float op = q.op * q.fade; if (op <= 0) continue;
            float sx = d.mundo ? 480 + (q.x - cx) * k : q.x / 2, sy = d.mundo ? 272 + (q.y - cy) * k : q.y / 2, es = q.esc * (d.mundo ? k : .5f);
            uint32_t c = premult(0xff000000 | (uint32_t)(std::min(1.f, t.b) * 255) << 16 | (uint32_t)(std::min(1.f, t.g) * 255) << 8 | (uint32_t)(std::min(1.f, t.r) * 255), op);
            if (d.luz) c &= 0x00ffffff;      // UseLightEffect: suma de luz (alfa 0 con alfa premultiplicada = mezcla aditiva)
            cuadroGiro(fxPags[t.m.pag], sx, sy, t.m, es, q.ang, q.fh, q.fv2, c);
        }
    }
}
static std::string flyInforme() {
    std::string r; char b[96];
    for (auto& g : flyGrupos) { snprintf(b, sizeof b, " %s(%d%s)", flyDefs[g.def].nom.c_str(), (int)g.v.size(), g.desv ? ", apagandose" : ""); r += b; }
    snprintf(b, sizeof b, "  fx: %d efectos vivos; flyers:", (int)fxVivas.size()); return b + (r.empty() ? std::string(" ninguno") : r) + "\n";
}
