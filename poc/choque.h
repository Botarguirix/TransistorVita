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
// los ejes separadores de un poligono: las normales de los lados de Red y de los suyos, con los dos intervalos ya hechos
static void haceEjes(Mapa::Poli& B) {
    const V2* P[2] = {forma, B.p.data()}; int N[2] = {8, (int)B.p.size()}; B.ejes.reserve(N[0] + N[1]);
    for (int s = 0; s < 2; s++) for (int i = 0; i < N[s]; i++) {
        V2 u = P[s][i], v = P[s][(i + 1) % N[s]]; V2 e{v.y - u.y, u.x - v.x}; float L = sqrtf(e.x * e.x + e.y * e.y); if (L < 1e-6f) continue;
        Mapa::Eje k; k.e = {e.x / L, e.y / L}; intervalo(forma, 8, k.e, k.a0, k.a1); intervalo(B.p.data(), N[1], k.e, k.b0, k.b1); B.ejes.push_back(k);
    }
}
static bool salida(V2 p, Mapa::Poli& B, V2& out) {
    if (B.ejes.empty()) haceEjes(B);
    float hondo = INFINITY; V2 eje{0, 0};
    for (const Mapa::Eje& k : B.ejes) {
        float q = p.x * k.e.x + p.y * k.e.y, solape = std::min(q + k.a1, k.b1) - std::max(q + k.a0, k.b0); if (solape <= 0) return false;      // eje separador: no se tocan
        if (solape < hondo) { hondo = solape; eje = k.e; }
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
// paredes de la zona de pelea (mundo.cpp): poligono cerrado que nadie cruza (StopsUnits). Vacio = no hay
static std::vector<V2> paredZona;
static V2 empujeZona(V2 antes, V2 p) {
    const float R = 26; V2 t{0, 0}; size_t n = paredZona.size();
    // desde fuera se puede entrar (APROXIMADO): si la pelea empieza mientras Red planea, el guion no la mete en la zona y se quedaba fuera sin poder pelear
    { bool d = false; for (size_t i = 0, j = n - 1; i < n; j = i++) { V2 u = paredZona[i], v = paredZona[j]; if ((u.y > antes.y) != (v.y > antes.y) && antes.x < (v.x - u.x) * (antes.y - u.y) / (v.y - u.y) + u.x) d = !d; } if (!d) return t; }
    for (size_t i = 0; i < n; i++) {
        V2 a = paredZona[i], b = paredZona[(i + 1) % n]; float ex = b.x - a.x, ey = b.y - a.y, L = sqrtf(ex * ex + ey * ey); if (L < 1) continue; ex /= L; ey /= L;
        float s = (p.x - a.x) * ex + (p.y - a.y) * ey; if (s < -R || s > L + R) continue;
        float d = (p.y - a.y) * ex - (p.x - a.x) * ey, d0 = (antes.y - a.y) * ex - (antes.x - a.x) * ey, lado = d0 >= 0 ? 1.f : -1.f, falta = R - d * lado;      // se queda del lado del que venia
        if (falta > 0 && fabsf(d0) < R + 40) { t.x += -ey * lado * falta; t.y += ex * lado * falta; }
    }
    return t;
}
static V2 mueve(V2 p, V2 m) {
    const float PASO = 8, MAX_SALIDA = 12;      // propios: pasos cortos para no atravesar paredes finas; cada vuelta saca como mucho 12
    float L = sqrtf(m.x * m.x + m.y * m.y); int k = std::max(1, (int)ceilf(L / PASO));
    for (int i = 0; i < k; i++) {
        V2 antes = p; p.x += m.x / k; p.y += m.y / k;
        for (int vuelta = 0; vuelta < 3; vuelta++) {
            V2 t = empuje(p); if (!paredZona.empty()) { V2 z = empujeZona(antes, p); t.x += z.x; t.y += z.y; } float lt = sqrtf(t.x * t.x + t.y * t.y); if (lt < .01f) break;
            if (lt > MAX_SALIDA) { t.x *= MAX_SALIDA / lt; t.y *= MAX_SALIDA / lt; }
            p.x += t.x; p.y += t.y;
        }
    }
    return p;
}
