// PC: plano de por donde puede andar Red (los mismos choques que el juego, choque.h) y camino mas corto entre dos puntos.
// Uso: plano <mapa.bin> <ids.bin> x0 y0 x1 y1 <salida.pgm> [ax ay bx by] [-id ...]   (-id: quita los choques de esa cosa, como Delete)
// Paso de 24 unidades; una celda es pisable si el octogono de Red en su centro no toca nada. Escribe los puntos de paso del camino (cada vez que gira).
#include "mapa.h"
#include "choque.h"
#include <queue>
int main(int c, char** v) {
    if (c < 8) { printf("uso: plano mapa.bin ids.bin x0 y0 x1 y1 salida.pgm [ax ay bx by] [-id...]\n"); return 1; }
    mapa = new Mapa; if (!mapa->carga(v[1])) return 1; polMuerto.assign(mapa->polis.size(), 0);
    std::vector<uint32_t> ids;
    { FILE* f = fopen(v[2], "rb"); char m[4]; uint32_t n = 0; if (f && fread(m, 1, 4, f) == 4 && fread(&n, 4, 1, f) == 1) { ids.resize(n); fread(ids.data(), 4, n, f); } if (f) fclose(f); }
    for (size_t i = 0; i < ids.size() && i < polMuerto.size(); i++) if (ids[i] & 0x80000000u) polMuerto[i] = 1;
    int arg = 8; float ax = 0, ay = 0, bx = 0, by = 0; bool camino = false;
    if (c >= 12 && v[8][0] != '-') { ax = atof(v[8]); ay = atof(v[9]); bx = atof(v[10]); by = atof(v[11]); camino = true; arg = 12; }
    for (; arg < c; arg++) if (v[arg][0] == '-') { uint32_t q = atoi(v[arg] + 1); for (size_t i = 0; i < ids.size(); i++) if ((ids[i] & 0x7fffffffu) == q) polMuerto[i] = 1; }
    const float P = 24, X0 = atof(v[3]), Y0 = atof(v[4]), X1 = atof(v[5]), Y1 = atof(v[6]);
    int W = (int)((X1 - X0) / P), H = (int)((Y1 - Y0) / P);
    std::vector<uint8_t> libre(W * H);
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { int n; empuje({X0 + (i + .5f) * P, Y0 + (j + .5f) * P}, &n); libre[j * W + i] = n == 0; }
    std::vector<uint8_t> img(W * H); for (int k = 0; k < W * H; k++) img[k] = libre[k] ? 200 : 40;
    if (camino) {
        auto celda = [&](float x, float y) { int i = (int)((x - X0) / P), j = (int)((y - Y0) / P); return (i < 0 || j < 0 || i >= W || j >= H) ? -1 : j * W + i; };
        int a = celda(ax, ay), b = celda(bx, by);
        // el inicio o la meta pueden estar dentro de algo (un objeto usable): la celda libre mas cercana
        auto cerca = [&](int k) { if (k < 0 || libre[k]) return k; int i0 = k % W, j0 = k / W, mejor = -1; float md = 1e9;
            for (int j = std::max(0, j0 - 12); j < std::min(H, j0 + 13); j++) for (int i = std::max(0, i0 - 12); i < std::min(W, i0 + 13); i++) if (libre[j * W + i]) { float d = hypotf(i - i0, j - j0); if (d < md) { md = d; mejor = j * W + i; } }
            return mejor; };
        a = cerca(a); b = cerca(b);
        if (a < 0 || b < 0) { printf("inicio o meta fuera\n"); }
        else {
            std::vector<int> de(W * H, -1); std::queue<int> q; q.push(a); de[a] = a;
            static const int D[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
            while (!q.empty() && de[b] < 0) { int k = q.front(); q.pop(); int i = k % W, j = k / W;
                for (auto& d : D) { int ni = i + d[0], nj = j + d[1]; if (ni < 0 || nj < 0 || ni >= W || nj >= H) continue; int nk = nj * W + ni;
                    if (!libre[nk] || de[nk] >= 0) continue; if (d[0] && d[1] && (!libre[j * W + ni] || !libre[nj * W + i])) continue; de[nk] = k; q.push(nk); } }
            // PUNTOS=archivo: flood completo desde el inicio y dice que puntos (lineas "tipo id nombre x y") se alcanzan
            if (const char* pf = getenv("PUNTOS")) { while (!q.empty()) { int k = q.front(); q.pop(); int i = k % W, j = k / W;
                    for (auto& d : D) { int ni = i + d[0], nj = j + d[1]; if (ni < 0 || nj < 0 || ni >= W || nj >= H) continue; int nk = nj * W + ni;
                        if (!libre[nk] || de[nk] >= 0) continue; if (d[0] && d[1] && (!libre[j * W + ni] || !libre[nj * W + i])) continue; de[nk] = k; q.push(nk); } }
                FILE* fp = fopen(pf, "r"); char t[32], nm[96]; unsigned id; float x, y;
                while (fp && fscanf(fp, "%31s %u %95s %f %f", t, &id, nm, &x, &y) == 5) { int k = cerca(celda(x, y)); if (k >= 0 && de[k] >= 0) printf("  alcanza %s %u %s (%.0f, %.0f)\n", t, id, nm, x, y); }
                if (fp) fclose(fp);
            }
            if (de[b] < 0) printf("sin camino\n");
            else {
                std::vector<int> r; for (int k = b; k != a; k = de[k]) r.push_back(k); r.push_back(a); std::reverse(r.begin(), r.end());
                for (int k : r) img[k] = 255;
                // puntos de paso: se simplifica con linea de vista sobre la rejilla
                auto vista = [&](int k1, int k2) { float x1 = k1 % W, y1 = k1 / W, x2 = k2 % W, y2 = k2 / W; int n = (int)(hypotf(x2 - x1, y2 - y1) * 3) + 1;
                    for (int s = 0; s <= n; s++) { int i = (int)roundf(x1 + (x2 - x1) * s / n), j = (int)roundf(y1 + (y2 - y1) * s / n); if (!libre[j * W + i]) return false; } return true; };
                size_t k = 0; printf("camino (%zu celdas):", r.size());
                while (k < r.size() - 1) { size_t m = r.size() - 1; while (m > k + 1 && !vista(r[k], r[m])) m--; k = m; printf(" {%.0f, %.0f},", X0 + (r[k] % W + .5f) * P, Y0 + (r[k] / W + .5f) * P); }
                printf("\n");
            }
        }
    }
    FILE* f = fopen(v[7], "wb"); fprintf(f, "P5 %d %d 255\n", W, H); fwrite(img.data(), 1, img.size(), f); fclose(f);
    int nl = 0; for (auto x : libre) nl += x; printf("%dx%d celdas, %d pisables\n", W, H, nl);
}
