/*
 * Znám 問題の解の個数 (OEIS A075441) を数える。znam.py の C 版。
 *
 *   k 個の整数 x1<...<xk (>1) で、各 xi が (他の積)+1 の真の約数になるもの。
 *   k <= 58 では  Σ1/xi + 1/∏xi = 1  と同値（素数の逆数和が 2 を超えるのは 59 個目）。
 *   真でない解は  xk = (他の積)+1  のもの（最大の項だけが該当しうる）。
 *
 * 探索：先頭 j 項の積 Q と 1-Σ1/x = m/Q を持って深さ優先。
 *   次の項 x の範囲：  Q/m < x <= jQ/m    （j = 残り項数）
 *   最後の 2 項：(m x - Q)(m y - Q) = Q^2 + m の約数 d <= sqrt を列挙。
 *
 * 先頭部分 (Q, m) は unsigned __int128、Q^2+m の分解は GMP。
 * 使い方:  ./znam k [W w]   … 深さ 3 の枝を W 個に分けて w 番目だけ担当（並列用）
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <gmp.h>

typedef unsigned __int128 u128;

static int K, W = 1, Widx = 0;
static long long branch = 0;
static uint64_t pre[64];
static long long nproper = 0, nimproper = 0, nfact = 0;

/* ---------- 素因数分解（試し割り + Brent の rho） ---------- */
#define MAXF 256
static mpz_t fp[MAXF]; static int fe[MAXF], nf;

static void addf(const mpz_t p) {
    for (int i = 0; i < nf; i++) if (mpz_cmp(fp[i], p) == 0) { fe[i]++; return; }
    mpz_set(fp[nf], p); fe[nf] = 1; nf++;
}

static void rho(mpz_t d, const mpz_t n) {
    mpz_t x, y, ys, q, t; mpz_inits(x, y, ys, q, t, NULL);
    for (unsigned long c = 1;; c++) {
        mpz_set_ui(y, 2); mpz_set_ui(q, 1); mpz_set_ui(d, 1);
        unsigned long r = 1, m = 128;
        while (mpz_cmp_ui(d, 1) == 0) {
            mpz_set(x, y);
            for (unsigned long i = 0; i < r; i++) { mpz_mul(y, y, y); mpz_add_ui(y, y, c); mpz_mod(y, y, n); }
            unsigned long kk = 0;
            while (kk < r && mpz_cmp_ui(d, 1) == 0) {
                mpz_set(ys, y);
                unsigned long lim = (m < r - kk) ? m : r - kk;
                for (unsigned long i = 0; i < lim; i++) {
                    mpz_mul(y, y, y); mpz_add_ui(y, y, c); mpz_mod(y, y, n);
                    mpz_sub(t, x, y); mpz_abs(t, t); mpz_mul(q, q, t); mpz_mod(q, q, n);
                }
                mpz_gcd(d, q, n); kk += m;
            }
            r <<= 1;
        }
        if (mpz_cmp(d, n) == 0) {           /* まとめすぎたら 1 歩ずつやり直す */
            do {
                mpz_mul(ys, ys, ys); mpz_add_ui(ys, ys, c); mpz_mod(ys, ys, n);
                mpz_sub(t, x, ys); mpz_abs(t, t); mpz_gcd(d, t, n);
            } while (mpz_cmp_ui(d, 1) == 0);
        }
        if (mpz_cmp(d, n) != 0) break;     /* 失敗したら c を変える */
    }
    mpz_clears(x, y, ys, q, t, NULL);
}

static void factor_rec(const mpz_t n) {
    if (mpz_cmp_ui(n, 1) == 0) return;
    if (mpz_probab_prime_p(n, 30)) { addf(n); return; }
    mpz_t d, e; mpz_inits(d, e, NULL);
    rho(d, n); mpz_divexact(e, n, d);
    factor_rec(d); factor_rec(e);
    mpz_clears(d, e, NULL);
}

static void factor(const mpz_t N) {
    mpz_t n, p; mpz_init_set(n, N); mpz_init(p);
    nf = 0;
    for (unsigned long q = 2; q < 20000; q += (q == 2 ? 1 : 2)) {
        if (mpz_divisible_ui_p(n, q)) {
            mpz_set_ui(p, q);
            while (mpz_divisible_ui_p(n, q)) { mpz_divexact_ui(n, n, q); addf(p); }
        }
        if (mpz_cmp_ui(n, q * q) < 0) break;
    }
    if (mpz_cmp_ui(n, 1) > 0) factor_rec(n);
    mpz_clears(n, p, NULL);
}

/* ---------- 解の確認と出力 ---------- */
static void mpz_set_u128(mpz_t z, u128 v) {
    mpz_set_ui(z, (unsigned long)(v >> 64)); mpz_mul_2exp(z, z, 64);
    mpz_add_ui(z, z, (unsigned long)(uint64_t)v);
}

static void found(int len, const mpz_t x, const mpz_t y) {
    mpz_t P, t, v; mpz_inits(P, t, v, NULL);
    mpz_set_ui(P, 1);
    for (int i = 0; i < len; i++) mpz_mul_ui(P, P, pre[i]);
    mpz_mul(P, P, x); mpz_mul(P, P, y);
    /* 検算：各項 v が P/v + 1 を割る */
    for (int i = 0; i < len + 2; i++) {
        if (i < len) mpz_set_ui(v, pre[i]); else mpz_set(v, i == len ? x : y);
        mpz_divexact(t, P, v); mpz_add_ui(t, t, 1);
        if (!mpz_divisible_p(t, v)) { fprintf(stderr, "検算エラー\n"); exit(1); }
    }
    mpz_sub_ui(t, y, 1); mpz_mul(t, t, y);            /* y(y-1) == P なら真でない */
    int improper = (mpz_cmp(t, P) == 0);
    if (improper) nimproper++; else nproper++;
    printf("%s [", improper ? "I" : "P");
    for (int i = 0; i < len; i++) printf("%llu, ", (unsigned long long)pre[i]);
    gmp_printf("%Zd, %Zd]\n", x, y);
    fflush(stdout);
    mpz_clears(P, t, v, NULL);
}

/* ---------- 最後の 2 項：Q^2+m の約数を列挙 ---------- */
static mpz_t gN, gQ, gM, gd, ge, gx, gy, gt;

static void divs(int i, int len, uint64_t prev) {
    if (i == nf) {
        mpz_mul(gt, gd, gd);
        if (mpz_cmp(gt, gN) >= 0) return;                  /* d < sqrt(N) */
        mpz_add(gx, gd, gQ);
        if (!mpz_divisible_p(gx, gM)) return;
        mpz_divexact(ge, gN, gd); mpz_add(gy, ge, gQ);
        if (!mpz_divisible_p(gy, gM)) return;
        mpz_divexact(gx, gx, gM); mpz_divexact(gy, gy, gM);
        if (mpz_cmp_ui(gx, prev) <= 0) return;
        found(len, gx, gy);
        return;
    }
    mpz_t save; mpz_init_set(save, gd);
    for (int e = 0; e <= fe[i]; e++) {
        mpz_mul(gt, gd, gd);
        if (mpz_cmp(gt, gN) >= 0) break;                    /* これ以上大きくしても無駄 */
        divs(i + 1, len, prev);
        mpz_mul(gd, gd, fp[i]);
    }
    mpz_set(gd, save); mpz_clear(save);
}

static void last_two(int len, u128 Q, u128 m, uint64_t prev) {
    mpz_set_u128(gQ, Q); mpz_set_u128(gM, m);
    mpz_mul(gN, gQ, gQ); mpz_add(gN, gN, gM);
    factor(gN); nfact++;
    mpz_set_ui(gd, 1);
    divs(0, len, prev);
}

static uint64_t gcd64(uint64_t a, uint64_t b) { while (b) { uint64_t t = a % b; a = b; b = t; } return a; }

static void rec(int len, u128 Q, u128 m, uint64_t prev) {
    int j = K - len;
    if (len == 3) { if ((branch++ % W) != Widx) return; }  /* 並列用の分担 */
    if (j == 2) { last_two(len, Q, m, prev); return; }
    u128 lo = Q / m + 1; if (lo <= prev) lo = prev + 1;
    u128 hi = ((u128)j * Q) / m;
    if (hi >> 63) { fprintf(stderr, "範囲が 64bit を超えた\n"); exit(1); }
    for (uint64_t x = (uint64_t)lo; x <= (uint64_t)hi; x++) {
        if (gcd64(x, (uint64_t)(Q % x)) != 1) continue;
        u128 Q2 = Q * x;
        if (Q2 / x != Q || (Q2 >> 120)) { fprintf(stderr, "Q が大きすぎる\n"); exit(1); }
        pre[len] = x;
        rec(len + 1, Q2, m * x - Q, x);
    }
}

int main(int argc, char **argv) {
    K = atoi(argv[1]);
    if (argc >= 4) { W = atoi(argv[2]); Widx = atoi(argv[3]); }
    for (int i = 0; i < MAXF; i++) mpz_init(fp[i]);
    mpz_inits(gN, gQ, gM, gd, ge, gx, gy, gt, NULL);
    rec(0, 1, 1, 1);
    printf("# k=%d part %d/%d: proper=%lld improper=%lld factorizations=%lld\n",
           K, Widx, W, nproper, nimproper, nfact);
    return 0;
}
