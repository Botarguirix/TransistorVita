// Choques de Red con los obstaculos del mapa. Codigo propio. Lo usan juego.cpp, plano.cpp y prueba_choque.cpp.
// Red es un octogono convexo (los puntos de la forma de _PlayerUnit en PlayerUnits.xml) y cada obstaculo un poligono convexo (mapas.py).
// - salida(): si el octogono en p se mete en un poligono, el vector mas corto que lo saca (ejes separadores: las normales de los lados de los dos).
// - empuje(): la suma de las salidas de todos los obstaculos que toca.
// - mueve(): avanza en pasos cortos; tras cada paso, saca a Red de lo que pise (unas pocas vueltas, cada una con un empuje acotado).
static const V2 forma[8] = {{8, 20}, {24, 4}, {24, -4}, {8, -20}, {-8, -20}, {-24, -4}, {-24, 4}, {-8, 20}};   // _PlayerUnit
static Mapa* mapa;
static std::vector<uint8_t> polMuerto;      // 1 = el guion borro o desactivo la cosa de ese poligono (Delete/Destroy)
static float angulo(float a) { a = fmodf(a, 6.2831853f); return a < 0 ? a + 6.2831853f : a; }

// intervalo de unos puntos proyectados sobre el eje e
static void intervalo(const V2* q, int n, V2 e, float& lo, float& hi) {
    lo = hi = q[0].x * e.x + q[0].y * e.y;
    for (int i = 1; i < n; i++) { float d = q[i].x * e.x + q[i].y * e.y; lo = std::min(lo, d); hi = std::max(hi, d); }
}
static bool salida(V2 p, const Mapa::Poli& B, V2& out) {
    V2 A[8]; for (int i = 0; i < 8; i++) A[i] = {p.x + forma[i].x, p.y + forma[i].y};
    const V2* P[2] = {A, B.p.data()}; int N[2] = {8, (int)B.p.size()};
    float hondo = INFINITY; V2 eje{0, 0};
    for (int s = 0; s < 2; s++) for (int i = 0; i < N[s]; i++) {
        V2 u = P[s][i], v = P[s][(i + 1) % N[s]]; V2 e{v.y - u.y, u.x - v.x}; float L = sqrtf(e.x * e.x + e.y * e.y); if (L < 1e-6f) continue;
        e.x /= L; e.y /= L;
        float a0, a1, b0, b1; intervalo(A, 8, e, a0, a1); intervalo(B.p.data(), N[1], e, b0, b1);
        float solape = std::min(a1, b1) - std::max(a0, b0); if (solape <= 0) return false;      // eje separador: no se tocan
        if (solape < hondo) { hondo = solape; eje = e; }
    }
    if ((p.x - B.c.x) * eje.x + (p.y - B.c.y) * eje.y < 0) { eje.x = -eje.x; eje.y = -eje.y; }     // hacia fuera del obstaculo
    out = {eje.x * hondo, eje.y * hondo}; return true;
}
static V2 empuje(V2 p, int* cuantos = nullptr) {
    V2 t{0, 0}; int n = 0; Rect r{(int)p.x - 25, (int)p.y - 21, 50, 42};
    mapa->cerca(r, [&](int id) {
        if (id < (int)polMuerto.size() && polMuerto[id]) return;
        V2 m; if (salida(p, mapa->polis[id], m)) { t.x += m.x; t.y += m.y; n++; }
    });
    if (cuantos) *cuantos = n; return t;
}
static V2 mueve(V2 p, V2 m) {
    const float PASO = 8, MAX_SALIDA = 12;      // propios: pasos cortos para no atravesar paredes finas; cada vuelta saca como mucho 12
    float L = sqrtf(m.x * m.x + m.y * m.y); int k = std::max(1, (int)ceilf(L / PASO));
    for (int i = 0; i < k; i++) {
        p.x += m.x / k; p.y += m.y / k;
        for (int vuelta = 0; vuelta < 3; vuelta++) {
            V2 t = empuje(p); float lt = sqrtf(t.x * t.x + t.y * t.y); if (lt < .01f) break;
            if (lt > MAX_SALIDA) { t.x *= MAX_SALIDA / lt; t.y *= MAX_SALIDA / lt; }
            p.x += t.x; p.y += t.y;
        }
    }
    return p;
}
