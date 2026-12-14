// PC: repite en el PC el recorrido de la prueba en la Vita para ver los choques de Red. Uso: prueba_choque [datos/port1/Welcome01.bin]
#include "mapa.h"
#include "choque.h"
int main(int c, char** v) {
    mapa = new Mapa; if (!mapa->carga(c > 1 ? v[1] : "datos/port1/Welcome01.bin")) return 1;
    V2 p{23337.7f, 15255.0f}; const float dt = 1 / 60.f;
    struct { float sx, sy; } pasos[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {.72f, .69f}};
    for (int s = 0; s < 5; s++) for (int f = 0; f < 90; f++) {
        float a = atan2f(pasos[s].sy, pasos[s].sx); V2 q = mueve(p, {cosf(a) * 335 * dt, -sinf(a) * 335 * dt});
        int n; V2 e = empuje(q, &n);
        if (f % 15 == 14 || n) printf("paso %d f %2d: (%.1f, %.1f) avanza %.2f; queda dentro de %d (empuje %.1f, %.1f)\n", s, f, q.x, q.y, hypotf(q.x - p.x, q.y - p.y), n, e.x, e.y);
        p = q;
    }
}
