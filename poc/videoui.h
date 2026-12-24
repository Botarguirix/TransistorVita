// Videos de la interfaz (VidUI.bin, de videoui.py): cada uno en DXT5 con LZ4, entero en memoria; como mucho uno por hueco (0 terminal, 1 resumen de pelea). Codigo propio.
struct VidUI { std::string nom; int w, h, n; std::vector<uint32_t> pos; std::vector<uint8_t> d; };
struct VidToca { int v = -1, img = -1, tx = 0; float t = 0, dura = 1, cx = 0, cy = 0; bool queda = true; GLuint tex[2] = {0, 0}; };
static std::vector<VidUI> vidUIs; static VidToca vidHueco[3];      // 2: fondo de la pantalla de fin
 static int vidG = 0;
static void cargaVidUI(const char* ruta = DIR "port3/hud/VidUI.bin") {
    size_t de0 = vidUIs.size(); FILE* f = fopen(ruta, "rb"); if (!f) { nota("no esta VidUI.bin: terminal y resumen sin su fondo\n"); return; }
    char m[4]; uint32_t n = 0; if (fread(m, 1, 4, f) != 4 || memcmp(m, "VUI1", 4) || fread(&n, 4, 1, f) != 1) { fclose(f); return; }
    std::vector<uint32_t> tam; size_t tot = 0;
    for (uint32_t i = 0; i < n; i++) { char nm[48]; uint32_t c[4]; if (fread(nm, 1, 48, f) != 48 || fread(c, 4, 4, f) != 4) break; nm[47] = 0; VidUI v; v.nom = nm; v.w = c[0]; v.h = c[1]; v.n = c[2]; tam.push_back(c[3]); vidUIs.push_back(v); tot += c[3]; }
    for (size_t i = de0; i < vidUIs.size(); i++) { VidUI& v = vidUIs[i]; v.pos.resize(v.n + 1); v.d.resize(tam[i - de0] - 4 * (v.n + 1));
        if (fread(v.pos.data(), 4, v.n + 1, f) != (size_t)v.n + 1 || fread(v.d.data(), 1, v.d.size(), f) != v.d.size()) { nota("VidUI.bin cortado\n"); vidUIs.clear(); break; } }
    fclose(f); nota("%d videos de interfaz, %.1f MB\n", (int)vidUIs.size(), tot / 1048576.);
}
// cx, cy: centro en 1920x1080; dura: lo que tarda en pasar todas sus imagenes; queda: la ultima se queda fija
static bool vidPon(int h, const std::string& nom, float dura, float cx, float cy, bool queda = true) {
    for (size_t i = 0; i < vidUIs.size(); i++) if (vidUIs[i].nom == nom) { VidToca& q = vidHueco[h]; q.v = (int)i; q.img = -1; q.t = 0; q.dura = dura; q.cx = cx; q.cy = cy; q.queda = queda; vidG++; return true; }
    return false;
}
static void vidQuita(int h) { vidHueco[h].v = -1; }
static bool vidAcabado(int h) { return vidHueco[h].v < 0 || vidHueco[h].t >= vidHueco[h].dura; }
static bool vidEs(int h, const char* n) { return vidHueco[h].v >= 0 && vidUIs[vidHueco[h].v].nom == n; }
static void vidDibuja(int h, float dt, float a = 1) {
    VidToca& q = vidHueco[h]; if (q.v < 0) return; VidUI& v = vidUIs[q.v]; int i = std::min(v.n - 1, (int)(q.t / q.dura * v.n)); q.t += dt;
    if (i != q.img) {
        int raw = (v.w / 4) * (v.h / 4) * 16; dxt.resize(raw);
        if (lz4(&v.d[v.pos[i] - v.pos[0]], v.pos[i + 1] - v.pos[i], dxt.data(), raw) == raw) {
            q.tx ^= 1;
            if (!q.tex[q.tx]) { glGenTextures(1, &q.tex[q.tx]); glBindTexture(GL_TEXTURE_2D, q.tex[q.tx]); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); }
            glBindTexture(GL_TEXTURE_2D, q.tex[q.tx]); glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, v.w, v.h, 0, raw, dxt.data());
        }
        q.img = i;
    }
    float x = q.cx * .5f, y = q.cy * 544 / 1080.f; cuadroUI(q.tex[q.tx], x - v.w / 2.f, y - v.h / 2.f, x + v.w / 2.f, y + v.h / 2.f, 0, 0, 1, 1, premult(0xffffffff, a));
    if (!q.queda && q.t >= q.dura) q.v = -1;
}
