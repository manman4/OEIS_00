/*
 * 075441_01.c  —  OEIS A075441: a(n) = n 項の Znám 問題の解の個数（n >= 2）
 *
 *   Znám 問題：整数 x1 < x2 < ... < xn（すべて > 1）で、各 xi が
 *   (他の xj の積) + 1 の「真の」約数（= 割り切り、かつ等しくない）になるもの。
 *
 * ビルド:
 *   gcc -O2 -std=c17 -Wall -Wextra -Wpedantic -Werror -pthread -o 075441_01 075441_01.c -lgmp
 * 実行:
 *   ./075441_01 N [-t スレッド数] [--list]
 *     a(2)..a(N) を計算し、新しい項が出るたびに b075441_01.txt（「n a(n)」）へ安全に書く。
 *     --list を付けると、見つけた解を標準出力に「S n [x1, ..., xn]」で出す。
 *
 * ------------------------------------------------------------------------
 * 使っている数学（すべて証明つき）
 *
 * (1) 解は「どの 2 つも互いに素」。
 *     素数 p が xi と xj（i≠j）を割ると、xi | (xj を含む積)+1 から p | 1 となり矛盾。
 *
 * (2) P = ∏xi とおくと、解であることと  Σ 1/xi + 1/P = 1  （かつ真であること）は同値（n <= 58）。
 *     [→] xi | P/xi + 1。j≠i なら xi | P/xj なので xi | Σ_j P/xj + 1。
 *         (1) より xi は互いに素だから P | Σ P/xj + 1、つまり Σ1/xj + 1/P = N（正の整数）。
 *         xi を小さい順に並べ、i 番目の最小素因数を q_i とすると、(1) より q_i は相異なるので
 *         Σ1/xi <= Σ1/p_i（p_i は i 番目の素数）。素数の逆数和が 2 を超えるのは 59 個目からで、
 *         1/P <= 1/2^n も小さいので、n <= 58 では N < 2、よって N = 1。
 *         （n の上限はこのプログラムでは 12 にしてあるので十分）
 *     [←] 両辺に P を掛けると Σ P/xj + 1 = P。xi は P と、j≠i の P/xj を割るので
 *         xi | P/xi + 1。
 *
 * (3) 真でない解：xi = P/xi + 1 となる i があるもの。i ≠ n なら P/xi は xn を因数に含むので
 *     P/xi + 1 > xn > xi となり等号は起きない。よって該当しうるのは最大の xn だけ。
 *     実装では念のため全部の i について P/xi + 1 == xi を調べる。
 *
 * (4) 探索：先頭 j 項 x1<...<xj を決め、Q = ∏ その積、1 - Σ1/x = m/Q（m は正の整数）とする。
 *     残り r 項 y1 < ... < yr について  m/Q = Σ1/yi + 1/(Q∏y)。
 *     次の項 x = y1 の範囲：
 *       下限 m/Q > 1/x（他の項が正）より x > Q/m。また x > 直前の項。
 *       上限 他の項はすべて 1/x 未満なので m/Q < r/x + 1/(Qx)、よって m x <= rQ。
 *     また (1) より gcd(x, Q) = 1 が必要。新しい m は m' = m x - Q。
 *
 * (5) 最後の 2 項 x < y：m/Q = 1/x + 1/y + 1/(Qxy) に Q m x y を掛けて整理すると
 *       (m x - Q)(m y - Q) = Q^2 + m =: M。
 *     m x - Q > 0（(4) の下限）なので d = m x - Q は M の約数で、x < y ⇔ d < M/d ⇔ d^2 < M
 *     （d^2 = M なら x = y で (1) に反する）。逆にそのような d で (d+Q), (M/d+Q) が m で割り切れれば解。
 *     d を列挙する方法は 2 通り（結果は同じ）：
 *       (a) M を素因数分解して約数を全部たどる。
 *       (b) d ≡ -Q (mod m)、d > m·prev - Q、d^2 < M を満たす候補が少なければ、M mod d を直接調べる。
 *
 * 素数判定はすべて証明つき（is_prime_proven：試し割り / Sorenson–Webster の決定的 Miller-Rabin /
 * Pocklington の判定）。証明できなければ停止するので、約数の取りこぼしは起きない。
 * 素因数分解は積が M に戻ることも確かめる。
 * 見つけた解は必ず定義どおり（各 xi が P/xi + 1 を割り、等しくない）GMP で検算する。
 *
 * ------------------------------------------------------------------------
 * 並列化：各スレッドが同じ探索木をたどり、「最後の 2 項を求める葉」に通し番号を振って、
 * 番号 % スレッド数 == 自分の番号 の葉だけを処理する（重い枝も均等に分かれる）。
 *
 * 保存・再開：
 *   - b075441_01.txt.lock を flock で排他ロック（二重起動を防ぐ）。
 *   - 既存の b075441_01.txt は O_NOFOLLOW・通常ファイル・リンク数 1 を確認して読み、
 *     「n a(n)」が n=2 から連続しているかなどを検査。不正ならファイルを変えずに停止。
 *   - 保存済みの項も n=2 から計算し直して照合する（安全のため。再開しても時間は節約されない）。
 *     食い違えばファイルを変えずに停止。
 *   - 新しい項は mkstemp の一時ファイルに全体を書き、fflush・fsync・fclose を確認して rename。
 *   - N を小さく指定しても、N より後ろの保存行は残す。
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <gmp.h>
#include <limits.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

__extension__ typedef unsigned __int128 u128;
typedef uint64_t u64;

#define AFILE    "b075441_01.txt"
#define LOCKFILE "b075441_01.txt.lock"
#define NMIN 2
#define NMAX 12                  /* (2) の同値性は n <= 58 で成立。計算量の都合で 12 まで */
#define TMAX 256
#define MAXF 512                 /* 相異なる素因数の個数の上限（M < 2^512 なら十分） */
#define TRIAL 2000               /* 試し割りの上限 */
#ifndef DIRECT_MAX
#define DIRECT_MAX 256           /* (5)(b) を使う候補数の上限（-DDIRECT_MAX=… で変更可） */
#endif
#define VMAX 1000000000000000LL  /* 保存値の妥当な範囲 0 <= a(n) <= 10^15 */
#define U128_MAX (~(u128)0)
#ifndef NATIVE_BITS
#define NATIVE_BITS 126
#endif
#define NATIVE_LIM ((u128)1 << NATIVE_BITS)   /* Montgomery 演算は n < 2^127 で安全。余裕をみて 2^126 */

static int small_primes[400], n_small;

/* ======================== 128 bit 演算 ======================== */
static inline void mul128(u128 a, u128 b, u128 *hi, u128 *lo) {
    u64 a0 = (u64)a, a1 = (u64)(a >> 64), b0 = (u64)b, b1 = (u64)(b >> 64);
    u128 p00 = (u128)a0 * b0, p01 = (u128)a0 * b1, p10 = (u128)a1 * b0, p11 = (u128)a1 * b1;
    u128 mid = (p00 >> 64) + (u64)p01 + (u64)p10;
    *lo = (u64)p00 | (mid << 64);
    *hi = p11 + (p01 >> 64) + (p10 >> 64) + (mid >> 64);
}

typedef struct { u128 n, ninv; } mont;   /* ninv = -n^{-1} mod 2^128（n は奇数） */

static mont mont_init(u128 n) {
    u128 inv = n;                            /* n*n ≡ 1 (mod 8)：3 bit 正しい */
    for (int i = 0; i < 7; i++) inv *= 2 - n * inv;   /* Newton 法で 3·2^7 bit */
    mont M = { n, (u128)0 - inv };
    return M;
}

/* REDC：a, b < n < 2^126 なら hi < n、結果 < 2n < 2^127 であふれない */
static inline u128 mont_mul(const mont *M, u128 a, u128 b) {
    u128 hi, lo, h2, l2;
    mul128(a, b, &hi, &lo);
    u128 mm = lo * M->ninv;
    mul128(mm, M->n, &h2, &l2);
    u128 s = lo + l2;
    u128 r = hi + h2 + (s < lo);
    return r >= M->n ? r - M->n : r;
}

static u128 gcd128(u128 a, u128 b) {
    while (b) { u128 t = a % b; a = b; b = t; }
    return a;
}

static void mpz_set_u128(mpz_t z, u128 v) {
    mpz_set_ui(z, (unsigned long)(u64)(v >> 64));
    mpz_mul_2exp(z, z, 64);
    mpz_add_ui(z, z, (unsigned long)(u64)v);
}

static int mpz_get_u128(const mpz_t z, u128 *out) {     /* 0 <= z < 2^128 なら 1 */
    if (mpz_sgn(z) < 0 || mpz_sizeinbase(z, 2) > 128) return 0;
    mpz_t t; mpz_init(t);
    mpz_tdiv_q_2exp(t, z, 64);
    u128 v = (u128)mpz_get_ui(t) << 64;
    mpz_tdiv_r_2exp(t, z, 64);
    v |= (u128)mpz_get_ui(t);
    mpz_clear(t);
    *out = v;
    return 1;
}

static void die(const char *msg) {
    fprintf(stderr, "075441_01: %s\n", msg);
    exit(2);
}

/* ======================== 素因数分解の結果 ======================== */
typedef struct { mpz_t p[MAXF]; int e[MAXF]; int n; } flist;

static void fl_init(flist *L) { for (int i = 0; i < MAXF; i++) mpz_init(L->p[i]); L->n = 0; }
static void fl_clear(flist *L) { for (int i = 0; i < MAXF; i++) mpz_clear(L->p[i]); }

static void fl_add(flist *L, const mpz_t p, int e) {
    for (int i = 0; i < L->n; i++)
        if (mpz_cmp(L->p[i], p) == 0) { L->e[i] += e; return; }
    if (L->n >= MAXF) die("素因数の個数が MAXF を超えた");
    mpz_set(L->p[L->n], p); L->e[L->n] = e; L->n++;
}

/* ======================== 証明つきの素数判定 ========================
 *
 * is_prime_proven(n) は n が素数なら 1、合成数なら 0 を返し、どちらも証明つき。
 * 証明できない場合は推測で進まず die() で停止する。
 *
 *  (i)  n < 2000^2：2000 未満の素数で試し割り（定義どおり）。
 *  (ii) n < ψ13 = 3317044064679887385961981：底 2,3,5,...,41（最初の 13 素数）の
 *       強い擬素数判定（Miller-Rabin）。この範囲では全底に合格する合成数がないことが
 *       証明されている（J. Sorenson, J. Webster, Math. Comp. 86 (2017) 985–1003）。
 *  (iii) それ以上：まず mpz_probab_prime_p が 0（合成数と確定）なら合成数。
 *       そうでなければ Pocklington の判定で素数であることを証明する：
 *       n-1 を素因数分解し（各素因数も is_prime_proven で証明）、n-1 の各素因数 q について
 *         a^(n-1) ≡ 1 (mod n)  かつ  gcd(a^((n-1)/q) - 1, n) = 1
 *       となる a を探す。全部の q で見つかれば n は素数。
 *       証明：p を n の素因数とし、a = a_q の mod p での位数を r とする。r | n-1 かつ
 *       r ∤ (n-1)/q（gcd の条件より a^((n-1)/q) ≢ 1 mod p）なので v_q(r) = v_q(n-1)。
 *       r | p-1 だから q^{v_q(n-1)} | p-1。全部の q で成り立つので n-1 | p-1、p >= n、p = n。
 *       途中で a^(n-1) ≢ 1 なら Fermat の小定理より n は合成数、
 *       1 < gcd < n なら n の真の約数が見つかったので合成数。
 */
static const unsigned long SW_BASES[13] = { 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41 };
static mpz_t SW_LIMIT;                 /* main で設定（以後読むだけ） */

static void factor_into(flist *L, const mpz_t M);

static int mr_det(const mpz_t n) {     /* n は奇数で 41 より大きい */
    mpz_t nm1, d, a, x; mpz_inits(nm1, d, a, x, NULL);
    mpz_sub_ui(nm1, n, 1);
    mp_bitcnt_t s = mpz_scan1(nm1, 0);
    mpz_tdiv_q_2exp(d, nm1, s);
    int prime = 1;
    for (int i = 0; i < 13 && prime; i++) {
        mpz_set_ui(a, SW_BASES[i]);
        mpz_powm(x, a, d, n);
        if (mpz_cmp_ui(x, 1) == 0 || mpz_cmp(x, nm1) == 0) continue;
        int ok = 0;
        for (mp_bitcnt_t r = 1; r < s; r++) {
            mpz_powm_ui(x, x, 2, n);
            if (mpz_cmp(x, nm1) == 0) { ok = 1; break; }
        }
        if (!ok) prime = 0;
    }
    mpz_clears(nm1, d, a, x, NULL);
    return prime;
}

static int pocklington(const mpz_t n) {
    flist *L = malloc(sizeof(flist));
    if (!L) die("メモリ不足");
    fl_init(L);
    mpz_t nm1, e, a, x; mpz_inits(nm1, e, a, x, NULL);
    mpz_sub_ui(nm1, n, 1);
    factor_into(L, nm1);                      /* n-1 の素因数はすべて証明済み */
    int res = 1;
    for (int i = 0; i < L->n && res; i++) {
        mpz_divexact(e, nm1, L->p[i]);
        int ok = 0;
        for (unsigned long b = 2; b < 100000 && !ok && res; b++) {
            mpz_set_ui(a, b);
            mpz_powm(x, a, nm1, n);
            if (mpz_cmp_ui(x, 1) != 0) { res = 0; break; }      /* Fermat：合成数 */
            mpz_powm(x, a, e, n);
            if (mpz_sgn(x) == 0) { res = 0; break; }             /* gcd(a,n) > 1：合成数 */
            mpz_sub_ui(x, x, 1);
            mpz_gcd(x, x, n);
            if (mpz_cmp_ui(x, 1) == 0) ok = 1;
            else if (mpz_cmp(x, n) != 0) { res = 0; break; }     /* 真の約数：合成数 */
        }
        if (res && !ok) die("Pocklington の証明に使う底が見つからない（停止）");
    }
    mpz_clears(nm1, e, a, x, NULL);
    fl_clear(L); free(L);
    return res;
}

static int is_prime_proven(const mpz_t n) {
    if (mpz_cmp_ui(n, 2) < 0) return 0;
    for (int i = 0; i < n_small; i++) {
        unsigned long p = (unsigned long)small_primes[i];
        if (mpz_cmp_ui(n, p) == 0) return 1;
        if (mpz_divisible_ui_p(n, p)) return 0;
        if (mpz_cmp_ui(n, p * p) < 0) return 1;                  /* (i) */
    }
#ifdef FORCE_POCKLINGTON
    (void)mr_det;                                                /* 試験用：(ii) を使わない */
#else
    if (mpz_cmp(n, SW_LIMIT) < 0) return mr_det(n);              /* (ii) */
#endif
    if (mpz_probab_prime_p(n, 25) == 0) return 0;                /* 合成数と確定 */
    return pocklington(n);                                       /* (iii) */
}

/* n が完全べき r^e（e >= 2）なら r を返して e を設定（mpz_perfect_power_p, mpz_root は厳密） */
static int perfect_power(const mpz_t n, mpz_t r, int *e) {
    if (!mpz_perfect_power_p(n)) return 0;
    size_t bits = mpz_sizeinbase(n, 2);
    for (int k = (int)bits; k >= 2; k--)
        if (mpz_root(r, n, (unsigned long)k)) { *e = k; return 1; }
    return 0;
}

/* ---------- 128 bit の Brent rho（n は奇数の合成数、n < 2^126、完全べきでない） ---------- */
static u128 rho128(u128 n) {
    mont M = mont_init(n);
    for (u128 c = 1; c < 200; c++) {
        u128 y = 2, x = 2, ys = 2, q = 1, g = 1;
        u64 r = 1;
        const u64 m = 128;
        while (g == 1) {
            x = y;
            for (u64 i = 0; i < r; i++) { y = mont_mul(&M, y, y) + c; if (y >= n) y -= n; }
            for (u64 k = 0; k < r && g == 1; k += m) {
                ys = y;
                u64 lim = (m < r - k) ? m : r - k;
                for (u64 i = 0; i < lim; i++) {
                    y = mont_mul(&M, y, y) + c; if (y >= n) y -= n;
                    q = mont_mul(&M, q, x > y ? x - y : y - x);
                }
                g = gcd128(q, n);
            }
            r <<= 1;
            if (r > ((u64)1 << 40)) break;            /* 異常に長い場合は c を変える */
        }
        if (g == n || g == 0) {                        /* まとめすぎ：1 歩ずつやり直す */
            g = 1;
            for (u64 it = 0; g == 1 && it < ((u64)1 << 40); it++) {
                ys = mont_mul(&M, ys, ys) + c; if (ys >= n) ys -= n;
                g = gcd128(x > ys ? x - ys : ys - x, n);
            }
        }
        if (g != 1 && g != n && g != 0) return g;
    }
    die("rho128 が因数を見つけられなかった");
    return 0;
}

/* ---------- GMP の Brent rho（大きい数用） ---------- */
static void rho_mpz(mpz_t d, const mpz_t n) {
    mpz_t x, y, ys, q, t; mpz_inits(x, y, ys, q, t, NULL);
    for (unsigned long c = 1; c < 200; c++) {
        mpz_set_ui(y, 2); mpz_set_ui(q, 1); mpz_set_ui(d, 1);
        unsigned long r = 1, m = 128;
        while (mpz_cmp_ui(d, 1) == 0) {
            mpz_set(x, y);
            for (unsigned long i = 0; i < r; i++) { mpz_mul(y, y, y); mpz_add_ui(y, y, c); mpz_mod(y, y, n); }
            for (unsigned long k = 0; k < r && mpz_cmp_ui(d, 1) == 0; k += m) {
                mpz_set(ys, y);
                unsigned long lim = (m < r - k) ? m : r - k;
                for (unsigned long i = 0; i < lim; i++) {
                    mpz_mul(y, y, y); mpz_add_ui(y, y, c); mpz_mod(y, y, n);
                    mpz_sub(t, x, y); mpz_abs(t, t); mpz_mul(q, q, t); mpz_mod(q, q, n);
                }
                mpz_gcd(d, q, n);
            }
            r <<= 1;
        }
        if (mpz_cmp(d, n) == 0) {
            do {
                mpz_mul(ys, ys, ys); mpz_add_ui(ys, ys, c); mpz_mod(ys, ys, n);
                mpz_sub(t, x, ys); mpz_abs(t, t); mpz_gcd(d, t, n);
            } while (mpz_cmp_ui(d, 1) == 0);
        }
        if (mpz_cmp(d, n) != 0) { mpz_clears(x, y, ys, q, t, NULL); return; }
    }
    die("rho_mpz が因数を見つけられなかった");
}

/* n（2000 未満の素因数を持たない）を分解して L に加える */
static void factor_native_rec(flist *L, u128 n);

static void factor_mpz_rec(flist *L, const mpz_t n) {
    if (mpz_cmp_ui(n, 1) == 0) return;
    u128 v;
    if (mpz_get_u128(n, &v) && v < NATIVE_LIM && (v & 1)) { factor_native_rec(L, v); return; }
    if (is_prime_proven(n)) { fl_add(L, n, 1); return; }
    mpz_t d, e2; mpz_inits(d, e2, NULL);
    int e;
    if (perfect_power(n, d, &e)) {
        for (int i = 0; i < e; i++) factor_mpz_rec(L, d);
    } else {
        rho_mpz(d, n);
        mpz_divexact(e2, n, d);
        factor_mpz_rec(L, d);
        factor_mpz_rec(L, e2);
    }
    mpz_clears(d, e2, NULL);
}

static void factor_native_rec(flist *L, u128 n) {
    if (n == 1) return;
    mpz_t t, r; mpz_inits(t, r, NULL);
    mpz_set_u128(t, n);
    int e;
    if (is_prime_proven(t)) {
        fl_add(L, t, 1);
    } else if (perfect_power(t, r, &e)) {
        u128 rv; if (!mpz_get_u128(r, &rv)) die("内部エラー（べき根）");
        for (int i = 0; i < e; i++) factor_native_rec(L, rv);   /* n = r^e */
    } else {
        u128 d = rho128(n);
        factor_native_rec(L, d);
        factor_native_rec(L, n / d);
    }
    mpz_clears(t, r, NULL);
}

/* M (>= 1) を素因数分解して L に入れ、積が M に戻ることを確かめる。素因数はすべて証明済み */
static void factor_into(flist *L, const mpz_t M) {
    L->n = 0;
    mpz_t n, p; mpz_init_set(n, M); mpz_init(p);
    for (int i = 0; i < n_small; i++) {
        unsigned long q = (unsigned long)small_primes[i];
        if (mpz_divisible_ui_p(n, q)) {
            int e = 0;
            while (mpz_divisible_ui_p(n, q)) { mpz_divexact_ui(n, n, q); e++; }
            mpz_set_ui(p, q); fl_add(L, p, e);
        }
    }
    factor_mpz_rec(L, n);
    mpz_set_ui(n, 1);
    for (int i = 0; i < L->n; i++) { mpz_pow_ui(p, L->p[i], (unsigned long)L->e[i]); mpz_mul(n, n, p); }
    if (mpz_cmp(n, M) != 0) die("素因数分解の検算に失敗");
    mpz_clears(n, p, NULL);
}

/* ======================== スレッドごとの作業領域 ======================== */
typedef struct {
    int tid, T, n, list;
    u64 pre[NMAX + 2];
    long long leaf, nproper, nimproper, nfact, ndirect;
    flist F;                                         /* Q^2+m の素因数分解 */
    mpz_t t1, t3, t4, P, Mz, Qz, mz, dz, ez, xz, yz;
    time_t last;
} ctx;

static pthread_mutex_t out_mu = PTHREAD_MUTEX_INITIALIZER;

/* ======================== 解の検算と記録 ======================== */
static void found(ctx *c, const mpz_t x, const mpz_t y) {
    int len = c->n - 2;
    mpz_set_ui(c->P, 1);
    for (int i = 0; i < len; i++) mpz_mul_ui(c->P, c->P, (unsigned long)c->pre[i]);
    mpz_mul(c->P, c->P, x); mpz_mul(c->P, c->P, y);
    int improper = 0;
    for (int i = 0; i < c->n; i++) {
        if (i < len) mpz_set_ui(c->t3, (unsigned long)c->pre[i]);
        else mpz_set(c->t3, i == len ? x : y);
        mpz_divexact(c->t4, c->P, c->t3);               /* P / xi */
        mpz_add_ui(c->t4, c->t4, 1);                     /* P / xi + 1 */
        if (!mpz_divisible_p(c->t4, c->t3)) die("検算エラー：割り切れない");
        if (mpz_cmp(c->t4, c->t3) == 0) improper = 1;    /* 真の約数でない */
    }
    if (improper) c->nimproper++; else c->nproper++;
    if (c->list && !improper) {
        pthread_mutex_lock(&out_mu);
        printf("S %d [", c->n);
        for (int i = 0; i < len; i++) printf("%llu, ", (unsigned long long)c->pre[i]);
        gmp_printf("%Zd, %Zd]\n", x, y);
        if (fflush(stdout) != 0) die("標準出力への書き込みに失敗");
        pthread_mutex_unlock(&out_mu);
    }
}

/* ---------- 約数の列挙（(5)(a)） ---------- */
static void divs(ctx *c, int i, u64 prev) {
    if (i == c->F.n) {
        mpz_mul(c->t1, c->dz, c->dz);
        if (mpz_cmp(c->t1, c->Mz) >= 0) return;               /* d^2 < M */
        mpz_add(c->xz, c->dz, c->Qz);
        if (!mpz_divisible_p(c->xz, c->mz)) return;
        mpz_divexact(c->ez, c->Mz, c->dz);
        mpz_add(c->yz, c->ez, c->Qz);
        if (!mpz_divisible_p(c->yz, c->mz)) return;
        mpz_divexact(c->xz, c->xz, c->mz);
        mpz_divexact(c->yz, c->yz, c->mz);
        if (mpz_cmp_ui(c->xz, (unsigned long)prev) <= 0) return;
        found(c, c->xz, c->yz);
        return;
    }
    mpz_t save; mpz_init_set(save, c->dz);
    for (int e = 0; e <= c->F.e[i]; e++) {
        mpz_mul(c->t1, c->dz, c->dz);
        if (mpz_cmp(c->t1, c->Mz) >= 0) break;     /* d がすでに sqrt(M) 以上なら掛けても無駄 */
        divs(c, i + 1, prev);
        mpz_mul(c->dz, c->dz, c->F.p[i]);
    }
    mpz_set(c->dz, save); mpz_clear(save);
}

/* ---------- 最後の 2 項 ---------- */
static void last_two(ctx *c, u128 Q, u128 m, u64 prev) {
    mpz_set_u128(c->Qz, Q); mpz_set_u128(c->mz, m);
    mpz_mul(c->Mz, c->Qz, c->Qz); mpz_add(c->Mz, c->Mz, c->mz);

    /* (5)(b)：候補が少なければ直接調べる（Q < 2^62 のときだけ。m < Q なので m·prev < 2^126） */
    if ((Q >> 62) == 0) {
        u128 M = Q * Q + m;                                 /* < 2^124 + 2^62 */
        mpz_sub_ui(c->t1, c->Mz, 1); mpz_sqrt(c->t1, c->t1);  /* d <= isqrt(M-1) ⇔ d^2 < M */
        u128 dmax; if (!mpz_get_u128(c->t1, &dmax)) die("内部エラー（sqrt）");
        u128 mp = m * (u128)prev;
        u128 dmin = (mp >= Q) ? mp - Q + 1 : 1;             /* d > m·prev - Q かつ d >= 1 */
        u128 r0 = (m - Q % m) % m;                          /* d ≡ -Q (mod m) */
        u128 d0 = dmin + (r0 + m - dmin % m) % m;
        u128 cnt = (d0 > dmax) ? 0 : (dmax - d0) / m + 1;
        if (cnt <= DIRECT_MAX) {
            c->ndirect++;
            for (u128 d = d0; cnt > 0; cnt--, d += m) {
                if (M % d) continue;
                u128 e = M / d;
                if ((e + Q) % m) continue;
                mpz_set_u128(c->xz, (d + Q) / m);
                mpz_set_u128(c->yz, (e + Q) / m);
                found(c, c->xz, c->yz);
            }
            return;
        }
    }
    factor_into(&c->F, c->Mz); c->nfact++;
    mpz_set_ui(c->dz, 1);
    divs(c, 0, prev);
}

static u64 gcd64(u64 a, u64 b) { while (b) { u64 t = a % b; a = b; b = t; } return a; }

static void rec(ctx *c, int len, u128 Q, u128 m, u64 prev) {
    int r = c->n - len;                                     /* 残りの項数 */
    if (r == 2) {
        long long id = c->leaf++;
        if (id % c->T != c->tid) return;
        last_two(c, Q, m, prev);
        if (c->tid == 0 && (id & 0xfff) == 0) {
            time_t now = time(NULL);
            if (now - c->last >= 60) {
                c->last = now;
                pthread_mutex_lock(&out_mu);
                fprintf(stderr, "[n=%d] 進行中 葉 %lld 番目 先頭 [", c->n, id);
                for (int i = 0; i < len; i++) fprintf(stderr, "%s%llu", i ? "," : "", (unsigned long long)c->pre[i]);
                fprintf(stderr, "] 解(スレッド0) %lld\n", c->nproper);
                pthread_mutex_unlock(&out_mu);
            }
        }
        return;
    }
    if ((Q >> 120) != 0) die("Q が 2^120 を超えた（この n は対象外）");
    u128 lo = Q / m + 1; if (lo <= prev) lo = (u128)prev + 1;
    u128 hi = ((u128)r * Q) / m;
    if ((hi >> 63) != 0) die("次の項の範囲が 2^63 を超えた（この n は対象外）");
    if (lo > hi) return;
    for (u64 x = (u64)lo; x <= (u64)hi; x++) {
        if (gcd64(x, (u64)(Q % x)) != 1) continue;          /* (1) */
        if (Q > U128_MAX / 256 / x) die("Q の掛け算があふれる");
        c->pre[len] = x;
        rec(c, len + 1, Q * x, m * x - Q, x);               /* m x > Q は lo の取り方から */
    }
}

static void *worker(void *arg) {
    ctx *c = arg;
    rec(c, 0, 1, 1, 1);
    return NULL;
}

/* a(n) を T スレッドで計算 */
static long long compute(int n, int T, int list) {
    ctx *cs = calloc((size_t)T, sizeof(ctx));
    pthread_t *th = calloc((size_t)T, sizeof(pthread_t));
    if (!cs || !th) die("メモリ不足");
    for (int t = 0; t < T; t++) {
        ctx *c = &cs[t];
        c->tid = t; c->T = T; c->n = n; c->list = list; c->last = time(NULL);
        fl_init(&c->F);
        mpz_inits(c->t1, c->t3, c->t4, c->P, c->Mz, c->Qz, c->mz, c->dz, c->ez, c->xz, c->yz, NULL);
        if (pthread_create(&th[t], NULL, worker, c) != 0) die("スレッドを作れない");
    }
    long long tot = 0, imp = 0, fa = 0, di = 0, leaves = -1;
    for (int t = 0; t < T; t++) {
        if (pthread_join(th[t], NULL) != 0) die("pthread_join に失敗");
        ctx *c = &cs[t];
        tot += c->nproper; imp += c->nimproper; fa += c->nfact; di += c->ndirect;
        if (leaves < 0) leaves = c->leaf;
        else if (leaves != c->leaf) die("スレッド間で葉の数が食い違う");
        fl_clear(&c->F);
        mpz_clears(c->t1, c->t3, c->t4, c->P, c->Mz, c->Qz, c->mz, c->dz, c->ez, c->xz, c->yz, NULL);
    }
    if (fa + di != leaves) die("処理した葉の数が合わない");
    fprintf(stderr, "[n=%d] 真の解 %lld, 真でない解 %lld, 葉 %lld (分解 %lld, 直接 %lld)\n",
            n, tot, imp, leaves, fa, di);
    free(cs); free(th);
    return tot;
}

/* ======================== 引数・ファイル ======================== */
static int parse_int(const char *s, long lo, long hi, long *out) {
    if (!s || !*s) return 0;
    for (const char *p = s; *p; p++) if (*p < '0' || *p > '9') return 0;
    errno = 0;
    char *end;
    long v = strtol(s, &end, 10);
    if (errno || *end || v < lo || v > hi) return 0;
    *out = v;
    return 1;
}

static void usage(FILE *f) {
    fprintf(f,
        "使い方: ./075441_01 N [-t スレッド数] [--list]\n"
        "  a(2)..a(N) を計算し " AFILE " に「n a(n)」で保存する（%d <= N <= %d）。\n"
        "  -t T     スレッド数（1..%d、既定 1）\n"
        "  --list   見つけた真の解を標準出力に「S n [...]」で出す\n"
        "  保存済みの項も n=2 から計算し直して照合する（不一致ならファイルを変えずに停止）。\n",
        NMIN, NMAX, TMAX);
}

static long long saved[NMAX + 1000];
static int saved_max = NMIN - 1;          /* 保存済みの最大の n（なければ NMIN-1） */
#define SAVED_CAP (NMAX + 1000)

static void read_saved(void) {
    int fd = open(AFILE, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) {
        if (errno == ENOENT) return;
        die(AFILE " を開けない（シンボリックリンク等は拒否）");
    }
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_nlink != 1)
        die(AFILE " が通常ファイルでない、またはリンク数が 1 でない");
    if (st.st_size > 1 << 20) die(AFILE " が大きすぎる");
    char *buf = malloc((size_t)st.st_size + 1);
    if (!buf) die("メモリ不足");
    size_t got = 0;
    while (got < (size_t)st.st_size) {
        ssize_t k = read(fd, buf + got, (size_t)st.st_size - got);
        if (k < 0) { if (errno == EINTR) continue; die(AFILE " の読み込みに失敗"); }
        if (k == 0) break;
        got += (size_t)k;
    }
    close(fd);
    buf[got] = 0;
    char *p = buf;
    int expect = NMIN;
    while (*p) {
        char *nl = strchr(p, '\n');
        if (!nl) { fprintf(stderr, "警告: 改行で終わらない最後の行を無視した\n"); break; }
        *nl = 0;
        char *sp = strchr(p, ' ');
        if (!sp) die(AFILE " の形式が不正（空白がない行）");
        *sp = 0;
        long nn, vv;
        if (!parse_int(p, NMIN, SAVED_CAP - 1, &nn)) die(AFILE " の形式が不正（n）");
        if (!parse_int(sp + 1, 0, LONG_MAX, &vv) || vv > VMAX) die(AFILE " の形式が不正（a(n)）");
        if (nn != expect) die(AFILE " の n が 2 から連続していない");
        saved[nn] = vv; saved_max = (int)nn; expect++;
        p = nl + 1;
    }
    free(buf);
}

static void write_saved(void) {
    struct stat st;
    if (lstat(AFILE, &st) == 0) {
        if (!S_ISREG(st.st_mode) || st.st_nlink != 1) die(AFILE " が通常ファイルでないので置き換えない");
    } else if (errno != ENOENT) die(AFILE " を調べられない");
    char tmp[] = AFILE ".tmpXXXXXX";
    int fd = mkstemp(tmp);
    if (fd < 0) die("一時ファイルを作れない");
    FILE *f = fdopen(fd, "w");
    if (!f) { close(fd); unlink(tmp); die("fdopen に失敗"); }
    int ok = 1;
    for (int nn = NMIN; nn <= saved_max; nn++)
        if (fprintf(f, "%d %lld\n", nn, saved[nn]) < 0) ok = 0;
    if (fflush(f) != 0) ok = 0;
    if (fsync(fileno(f)) != 0) ok = 0;
    if (fclose(f) != 0) ok = 0;
    if (!ok) { unlink(tmp); die("一時ファイルへの書き込みに失敗（元のファイルはそのまま）"); }
    if (rename(tmp, AFILE) != 0) { unlink(tmp); die("rename に失敗（元のファイルはそのまま）"); }
}

static void take_lock(void) {
    int fd = open(LOCKFILE, O_RDWR | O_CREAT | O_NOFOLLOW, 0644);
    if (fd < 0) die(LOCKFILE " を開けない");
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_nlink != 1) die(LOCKFILE " が不正");
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) die("別の 075441_01 が実行中（ロックを取れない）");
    /* fd は開いたまま（終了時に解放） */
}

int main(int argc, char **argv) {
    long N = -1, T = 1;
    int list = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) { usage(stdout); return 0; }
        else if (!strcmp(argv[i], "--list")) list = 1;
        else if (!strcmp(argv[i], "-t")) {
            if (i + 1 >= argc || !parse_int(argv[++i], 1, TMAX, &T)) { usage(stderr); return 2; }
        } else if (N < 0) {
            if (!parse_int(argv[i], NMIN, NMAX, &N)) { usage(stderr); return 2; }
        } else { usage(stderr); return 2; }
    }
    if (N < 0) { usage(stderr); return 2; }

    /* 試し割り用の素数 */
    char comp[TRIAL] = {0};
    for (int i = 2; i < TRIAL; i++) {
        if (comp[i]) continue;
        small_primes[n_small++] = i;
        for (int j = i * i; j < TRIAL; j += i) comp[j] = 1;
    }

    mpz_init_set_str(SW_LIMIT, "3317044064679887385961981", 10);
    take_lock();
    read_saved();
    for (int n = NMIN; n <= N; n++) {
        long long v = compute(n, (int)T, list);
        if (n <= saved_max) {
            if (saved[n] != v) {
                fprintf(stderr, "075441_01: 保存値 a(%d)=%lld と計算値 %lld が食い違う。ファイルは変更しない\n",
                        n, saved[n], v);
                return 3;
            }
            if (printf("%d %lld (保存値と一致)\n", n, v) < 0 || fflush(stdout) != 0) die("標準出力に失敗");
        } else {
            saved[n] = v; saved_max = n;
            write_saved();
            if (printf("%d %lld\n", n, v) < 0 || fflush(stdout) != 0) die("標準出力に失敗");
        }
    }
    return 0;
}
