/* Roteador em grade (2 camadas) para as placas do controlador.
 *
 * Chamado pelo Python (ctypes). Duas funções:
 *   distancia(): mapa de distância euclidiana (em células) até o cobre de outra rede;
 *   astar():     menor caminho com custo de curva, de via e de camada, de um conjunto de
 *                células de origem até qualquer célula marcada como alvo.
 * Estados: (camada, célula, direção de chegada 0..7, 8 = parado/depois de via).
 */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------ EDT (Felzenszwalb) */
static void edt1d(const double* f, int n, double* d, int* v, double* z) {
    int k = 0;
    v[0] = 0;
    z[0] = -1e30;
    z[1] = 1e30;
    for (int q = 1; q < n; q++) {
        double s = ((f[q] + (double)q * q) - (f[v[k]] + (double)v[k] * v[k])) / (2.0 * q - 2.0 * v[k]);
        while (s <= z[k]) {
            k--;
            s = ((f[q] + (double)q * q) - (f[v[k]] + (double)v[k] * v[k])) / (2.0 * q - 2.0 * v[k]);
        }
        k++;
        v[k] = q;
        z[k] = s;
        z[k + 1] = 1e30;
    }
    k = 0;
    for (int q = 0; q < n; q++) {
        while (z[k + 1] < q) k++;
        double dq = (double)(q - v[k]);
        d[q] = dq * dq + f[v[k]];
    }
}

/* out[i] = distância (células) até a célula estranha mais próxima.
 * Estranha: occ != 0 e occ != rede, ou reg != reg_req. */
void distancia(const int32_t* occ, const int8_t* reg, int nx, int ny, int rede, int reg_req, float* out) {
    const double INF = 1e20;
    int n = nx > ny ? nx : ny;
    double* f = (double*)malloc(sizeof(double) * n);
    double* d = (double*)malloc(sizeof(double) * n);
    double* z = (double*)malloc(sizeof(double) * (n + 2));
    int* v = (int*)malloc(sizeof(int) * n);
    double* tmp = (double*)malloc(sizeof(double) * (long)nx * ny);
    for (int i = 0; i < nx * ny; i++) {
        int o = occ[i];
        int estranha = (o != 0 && o != rede) || (reg && reg[i] != reg_req);
        tmp[i] = estranha ? 0.0 : INF;
    }
    for (int x = 0; x < nx; x++) {
        for (int y = 0; y < ny; y++) f[y] = tmp[(long)y * nx + x];
        edt1d(f, ny, d, v, z);
        for (int y = 0; y < ny; y++) tmp[(long)y * nx + x] = d[y];
    }
    for (int y = 0; y < ny; y++) {
        for (int x = 0; x < nx; x++) f[x] = tmp[(long)y * nx + x];
        edt1d(f, nx, d, v, z);
        for (int x = 0; x < nx; x++) out[(long)y * nx + x] = (float)sqrt(d[x] > 1e18 ? 1e18 : d[x]);
    }
    free(f); free(d); free(z); free(v); free(tmp);
}

/* ------------------------------------------------------------ A* */
typedef struct { float f; int32_t s; } No;

static No* heap = 0;
static int heap_n = 0, heap_cap = 0;
static void hpush(float f, int32_t s) {
    if (heap_n == heap_cap) {
        heap_cap = heap_cap ? heap_cap * 2 : 1 << 16;
        heap = (No*)realloc(heap, sizeof(No) * heap_cap);
    }
    int i = heap_n++;
    while (i > 0) {
        int p = (i - 1) / 2;
        if (heap[p].f <= f) break;
        heap[i] = heap[p];
        i = p;
    }
    heap[i].f = f;
    heap[i].s = s;
}
static No hpop(void) {
    No top = heap[0];
    No last = heap[--heap_n];
    int i = 0;
    for (;;) {
        int a = 2 * i + 1, b = a + 1, m = i;
        float fm = last.f;
        if (a < heap_n && heap[a].f < fm) { m = a; fm = heap[a].f; }
        if (b < heap_n && heap[b].f < fm) { m = b; }
        if (m == i) break;
        heap[i] = heap[m];
        i = m;
    }
    if (heap_n > 0) heap[i] = last;
    return top;
}

static float* gcost = 0;
static int32_t* pai = 0;
static uint8_t* fech = 0;
static int32_t* tocados = 0;
static long n_estados = 0, n_toc = 0, cap_toc = 0;

static const int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
static const int DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

/* passa[L*N + c]: 1 se a trilha cabe; via_ok[c]: 1 se a via cabe; alvo[L*N + c]: 1 se é alvo.
 * fontes: pares (L, c). alvos_xy: centros dos alvos para a heurística (pares x,y).
 * Saída: caminho em (L, c) do alvo até a fonte; retorna o comprimento ou -1. */
int astar(int nx, int ny, const uint8_t* passa, const uint8_t* via_ok, const uint8_t* alvo,
          const int32_t* fontes, int n_fontes, const float* alvos_xy, int n_alvos,
          float custo_b, float custo_via, float custo_45, float custo_90, long max_exp,
          int so_camada, int32_t* saida, int max_saida, float* custo_total,
          const float* pen, const float* pen_via) {
    long N = (long)nx * ny;
    long S = 2 * N * 9;
    if (S != n_estados) {
        free(gcost); free(pai); free(fech);
        gcost = (float*)malloc(sizeof(float) * S);
        pai = (int32_t*)malloc(sizeof(int32_t) * S);
        fech = (uint8_t*)calloc(S, 1);
        for (long i = 0; i < S; i++) gcost[i] = 1e30f;
        n_estados = S;
    }
    /* limpa o que a busca anterior tocou */
    for (long i = 0; i < n_toc; i++) { gcost[tocados[i]] = 1e30f; fech[tocados[i]] = 0; }
    n_toc = 0;
    heap_n = 0;
#define TOCA(s) do { if (n_toc == cap_toc) { cap_toc = cap_toc ? cap_toc * 2 : 1 << 16; \
        tocados = (int32_t*)realloc(tocados, sizeof(int32_t) * cap_toc); } tocados[n_toc++] = (s); } while (0)

    const float R2 = 1.41421356f;
    float lcost[2] = {1.0f, custo_b};
#define HEUR(L, c) ({ int _x = (int)((c) % nx), _y = (int)((c) / nx); float _h = n_alvos ? 1e30f : 0.0f; \
        for (int _k = 0; _k < n_alvos; _k++) { float _dx = fabsf(_x - alvos_xy[2*_k]), _dy = fabsf(_y - alvos_xy[2*_k+1]); \
            float _o = (_dx > _dy) ? (_dx - _dy) + R2 * _dy : (_dy - _dx) + R2 * _dx; if (_o < _h) _h = _o; } _h; })

    for (int i = 0; i < n_fontes; i++) {
        int L = fontes[2 * i];
        int32_t c = fontes[2 * i + 1];
        if (so_camada >= 0 && L != so_camada) continue;
        int32_t s = (int32_t)(((long)L * N + c) * 9 + 8);
        if (gcost[s] > 0.0f) {
            gcost[s] = 0.0f;
            pai[s] = -1;
            TOCA(s);
            hpush(HEUR(L, c), s);
        }
    }
    long exp = 0;
    int32_t fim = -1;
    while (heap_n > 0) {
        No no = hpop();
        int32_t s = no.s;
        if (fech[s]) continue;
        fech[s] = 1;
        int d = s % 9;
        long lc = s / 9;
        int L = (int)(lc / N);
        long c = lc % N;
        if (alvo[L * N + c] && pai[s] != -1) { fim = s; break; }
        if (++exp > max_exp) break;
        float g = gcost[s];
        int x = (int)(c % nx), y = (int)(c / nx);
        for (int nd = 0; nd < 8; nd++) {
            float turn = 0.0f;
            if (d < 8) {
                int t = (nd - d + 8) % 8;
                if (t > 4) t = 8 - t;
                if (t == 1) turn = custo_45;
                else if (t == 2) turn = custo_90;
                else if (t > 2) continue;
            }
            int x2 = x + DX[nd], y2 = y + DY[nd];
            if (x2 < 0 || y2 < 0 || x2 >= nx || y2 >= ny) continue;
            long c2 = (long)y2 * nx + x2;
            if (!passa[L * N + c2] && !alvo[L * N + c2]) continue;
            /* diagonal: não corta quina de célula bloqueada */
            if (nd & 1) {
                if (!passa[L * N + (long)y * nx + x2] && !alvo[L * N + (long)y * nx + x2]) continue;
                if (!passa[L * N + (long)y2 * nx + x] && !alvo[L * N + (long)y2 * nx + x]) continue;
            }
            float ng = g + ((nd & 1) ? R2 : 1.0f) * lcost[L] + turn + (pen ? pen[L * N + c2] : 0.0f);
            int32_t s2 = (int32_t)(((long)L * N + c2) * 9 + nd);
            if (ng < gcost[s2]) {
                if (gcost[s2] >= 1e29f) TOCA(s2);
                gcost[s2] = ng;
                pai[s2] = s;
                hpush(ng + HEUR(L, c2), s2);
            }
        }
        /* via */
        if (so_camada < 0 && via_ok[c]) {
            int L2 = 1 - L;
            if (passa[L2 * N + c] || alvo[L2 * N + c]) {
                float ng = g + custo_via + (pen_via ? pen_via[c] : 0.0f);
                int32_t s2 = (int32_t)(((long)L2 * N + c) * 9 + 8);
                if (ng < gcost[s2]) {
                    if (gcost[s2] >= 1e29f) TOCA(s2);
                    gcost[s2] = ng;
                    pai[s2] = s;
                    hpush(ng + HEUR(L2, c), s2);
                }
            }
        }
    }
    if (fim < 0) return -1;
    *custo_total = gcost[fim];
    int n = 0;
    for (int32_t s = fim; s != -1; s = pai[s]) {
        if (n >= max_saida) return -2;
        long lc = s / 9;
        saida[2 * n] = (int32_t)(lc / N);
        saida[2 * n + 1] = (int32_t)(lc % N);
        n++;
    }
    return n;
}

/* Fanout: da origem (pad de GND) até a célula mais barata onde cabe uma via. */
int fanout(int nx, int ny, const uint8_t* passa, const uint8_t* via_ok, const int32_t* fontes, int n_fontes,
           float custo_45, float custo_90, float max_custo, int32_t* saida, int max_saida) {
    long orcamento = (long)(max_custo * max_custo * 60) + (long)n_fontes * 12;
    long N = (long)nx * ny;
    uint8_t* alvo = (uint8_t*)calloc(2 * N, 1);
    /* alvo = qualquer célula da camada de cima com via possível, fora do próprio pad de origem */
    for (long c = 0; c < N; c++) alvo[c] = via_ok[c];
    for (int i = 0; i < n_fontes; i++) alvo[fontes[2 * i + 1]] = 0;
    float alvos_xy[2] = {0, 0};
    float total = 0;
    /* heurística zero: busca uniforme (o alvo está perto) */
    int r = astar(nx, ny, passa, via_ok, alvo, fontes, n_fontes, alvos_xy, 0, 1e9f, 1e9f, custo_45, custo_90,
                  orcamento, 0, saida, max_saida, &total, 0, 0);
    free(alvo);
    if (r > 0 && total > max_custo) return -1;
    return r;
}
