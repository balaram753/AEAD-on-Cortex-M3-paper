/*
 * AEAD benchmark firmware for the QEMU lm3s6965evb (ARM Cortex-M3).
 * Build-time selection:
 *   ALG  : 0 none, 1 Ascon-AEAD128 (ref C), 2 Ascon-AEAD128 (armv7m opt),
 *          3 AES-128-GCM (Mbed TLS), 4 ChaCha20-Poly1305 (Mbed TLS)
 *   MODE : 0 size probe, 1 KAT, 2 perf, 3 stack, 4 tamper
 *   OP   : (perf) 0 encrypt, 1 decrypt, 2 key setup
 */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "ascon_kat.h"
#include "ref_kat.h"

void uart_puts(const char *s);
void uart_putu(uint32_t v);

#ifndef ALG
#define ALG 0
#endif
#ifndef MODE
#define MODE 0
#endif
#ifndef OP
#define OP 0
#endif
#ifndef PTLEN
#define PTLEN 64
#endif
#ifndef ITER
#define ITER 0
#endif
#define ADLEN 16
#define TAGLEN 16

static const uint8_t key[32] = {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,
                                16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31};
static uint8_t nonce[16] = {0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,
                            0x18,0x19,0x1a,0x1b,0x1c,0x1d,0x1e,0x1f};

#if ALG == 1 || ALG == 2
#include "api.h"
int crypto_aead_encrypt(unsigned char *c, unsigned long long *clen, const unsigned char *m,
                        unsigned long long mlen, const unsigned char *ad, unsigned long long adlen,
                        const unsigned char *nsec, const unsigned char *npub, const unsigned char *k);
int crypto_aead_decrypt(unsigned char *m, unsigned long long *mlen, unsigned char *nsec,
                        const unsigned char *c, unsigned long long clen, const unsigned char *ad,
                        unsigned long long adlen, const unsigned char *npub, const unsigned char *k);
#define NONCELEN 16
static void aead_setkey(void) {}
static int aead_enc(uint8_t *c, const uint8_t *m, size_t ml, const uint8_t *ad, size_t al) {
    unsigned long long cl;
    return crypto_aead_encrypt(c, &cl, m, ml, ad, al, 0, nonce, key);
}
static int aead_dec(uint8_t *m, const uint8_t *c, size_t cl, const uint8_t *ad, size_t al) {
    unsigned long long ml;
    return crypto_aead_decrypt(m, &ml, 0, c, cl, ad, al, nonce, key) == 0 ? 0 : -1;
}
#elif ALG == 3
#include "mbedtls/gcm.h"
#define NONCELEN 12
static mbedtls_gcm_context ctx;
static void aead_setkey(void) { mbedtls_gcm_init(&ctx); mbedtls_gcm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES, key, 128); }
static int aead_enc(uint8_t *c, const uint8_t *m, size_t ml, const uint8_t *ad, size_t al) {
    return mbedtls_gcm_crypt_and_tag(&ctx, MBEDTLS_GCM_ENCRYPT, ml, nonce, NONCELEN, ad, al, m, c, TAGLEN, c + ml);
}
static int aead_dec(uint8_t *m, const uint8_t *c, size_t cl, const uint8_t *ad, size_t al) {
    size_t ml = cl - TAGLEN;
    return mbedtls_gcm_auth_decrypt(&ctx, ml, nonce, NONCELEN, ad, al, c + ml, TAGLEN, c, m) == 0 ? 0 : -1;
}
#elif ALG == 4
#include "mbedtls/chachapoly.h"
#define NONCELEN 12
static mbedtls_chachapoly_context ctx;
static void aead_setkey(void) { mbedtls_chachapoly_init(&ctx); mbedtls_chachapoly_setkey(&ctx, key); }
static int aead_enc(uint8_t *c, const uint8_t *m, size_t ml, const uint8_t *ad, size_t al) {
    return mbedtls_chachapoly_encrypt_and_tag(&ctx, ml, nonce, ad, al, m, c, c + ml);
}
static int aead_dec(uint8_t *m, const uint8_t *c, size_t cl, const uint8_t *ad, size_t al) {
    size_t ml = cl - TAGLEN;
    return mbedtls_chachapoly_auth_decrypt(&ctx, ml, nonce, ad, al, c + ml, c, m) == 0 ? 0 : -1;
}
#else
#define NONCELEN 0
static void aead_setkey(void) {}
/* baseline: touches the same buffers so that only library code and state differ in the size probe */
static int aead_enc(uint8_t *c, const uint8_t *m, size_t ml, const uint8_t *ad, size_t al) { memcpy(c, m, ml); c[ml] = ad[al - 1] ^ key[0] ^ nonce[0]; return 0; }
static int aead_dec(uint8_t *m, const uint8_t *c, size_t cl, const uint8_t *ad, size_t al) { memcpy(m, c, cl - 16); return ad[al - 1] == c[cl - 16] ? 0 : -1; }
#endif

static uint8_t pt[1024], ct[1024 + TAGLEN], out[1024], ad[ADLEN];

static void fill_inputs(size_t p, size_t a) {
    for (size_t i = 0; i < p; i++) pt[i] = (uint8_t)(i * 7 + 1);
    for (size_t i = 0; i < a; i++) ad[i] = (uint8_t)(i * 13 + 5);
}

static int eq(const uint8_t *a, const uint8_t *b, size_t n) {
    uint8_t d = 0;
    for (size_t i = 0; i < n; i++) d |= a[i] ^ b[i];
    return d == 0;
}

#if MODE == 1
static uint8_t katad[32], katpt[136];
static int run_kat(void) {
    int fails = 0, total = 0;
#if ALG == 1 || ALG == 2
    for (unsigned i = 0; i < sizeof ascon_kats / sizeof ascon_kats[0]; i++) {
        const ascon_kat_t *t = &ascon_kats[i];
        int ok = aead_enc(ct, t->pt, t->ptlen, t->ad, t->adlen) == 0 && eq(ct, t->ct, t->ctlen);
        ok = ok && aead_dec(out, ct, t->ctlen, t->ad, t->adlen) == 0 && eq(out, t->pt, t->ptlen);
        total++; fails += !ok;
        uart_puts("KAT count="); uart_putu(t->count); uart_puts(ok ? " PASS\n" : " FAIL\n");
    }
#elif ALG == 3 || ALG == 4
#if ALG == 3
    const ref_kat_t *k = gcm_kats; unsigned nk = sizeof gcm_kats / sizeof gcm_kats[0];
    int st = mbedtls_gcm_self_test(0);
#else
    const ref_kat_t *k = ccp_kats; unsigned nk = sizeof ccp_kats / sizeof ccp_kats[0];
    int st = mbedtls_chachapoly_self_test(0);
#endif
    uart_puts(st == 0 ? "mbedtls self-test PASS\n" : "mbedtls self-test FAIL\n");
    total++; fails += st != 0;
    for (unsigned i = 0; i < nk; i++) {
        size_t p = k[i].ptlen, a = k[i].adlen;
        for (size_t j = 0; j < p; j++) katpt[j] = (uint8_t)(j * 7 + 1);
        for (size_t j = 0; j < a; j++) katad[j] = (uint8_t)(j * 13 + 5);
        int ok = aead_enc(ct, katpt, p, katad, a) == 0 && eq(ct, k[i].ct, p + TAGLEN);
        ok = ok && aead_dec(out, ct, p + TAGLEN, katad, a) == 0 && eq(out, katpt, p);
        total++; fails += !ok;
        uart_puts("KAT pt="); uart_putu(p); uart_puts(" ad="); uart_putu(a); uart_puts(ok ? " PASS\n" : " FAIL\n");
    }
#endif
    uart_puts("KAT total="); uart_putu(total); uart_puts(" fail="); uart_putu(fails); uart_puts("\n");
    return fails;
}
#endif

int main(void) {
    fill_inputs(PTLEN, ADLEN);
    aead_setkey();
#if MODE == 0
    /* size probe: one encrypt and one decrypt so that both paths are linked */
    aead_enc(ct, pt, PTLEN, ad, ADLEN);
    return aead_dec(out, ct, PTLEN + TAGLEN, ad, ADLEN);
#elif MODE == 1
    return run_kat();
#elif MODE == 2
#if OP == 1
    aead_enc(ct, pt, PTLEN, ad, ADLEN);   /* also in the ITER=0 baseline */
#endif
    for (volatile int i = 0; i < ITER; i++) {
#if OP == 0
        aead_enc(ct, pt, PTLEN, ad, ADLEN);
#elif OP == 1
        if (aead_dec(out, ct, PTLEN + TAGLEN, ad, ADLEN) != 0) return 2;
#else
        aead_setkey();
#endif
    }
    return 0;
#elif MODE == 3
    /* stack painting: fill the area below the current SP, run one operation, find the high-water mark */
    extern uint32_t _ebss;
    uint32_t sp;
    int r = 0;
    for (int op = 0; op < 2; op++) {
        __asm__ volatile ("mov %0, sp" : "=r"(sp));
        uint32_t *lo = &_ebss + 4, *top = (uint32_t *)(sp - 64);
        for (uint32_t *p = lo; p < top; p++) *p = 0xA5A5A5A5u;
        if (op == 0) r |= aead_enc(ct, pt, PTLEN, ad, ADLEN);
        else r |= aead_dec(out, ct, PTLEN + TAGLEN, ad, ADLEN);
        uint32_t *p = lo;
        while (p < top && *p == 0xA5A5A5A5u) p++;
        uart_puts(op == 0 ? "STACK enc=" : "STACK dec=");
        uart_putu(sp - (uint32_t)p); uart_puts("\n");
    }
    return r;
#elif MODE == 4
    /* tamper test: flip every bit of ciphertext, tag, AD and nonce, one at a time */
    aead_enc(ct, pt, PTLEN, ad, ADLEN);
    const size_t cl = PTLEN + TAGLEN;
    uint32_t trials[4] = {0}, rejected[4] = {0}, leaked[4] = {0};
    for (int region = 0; region < 4; region++) {
        uint8_t *buf; size_t bits;
        if (region == 0) { buf = ct; bits = PTLEN * 8; }                 /* ciphertext body */
        else if (region == 1) { buf = ct + PTLEN; bits = TAGLEN * 8; }   /* tag */
        else if (region == 2) { buf = ad; bits = ADLEN * 8; }            /* associated data */
        else { buf = nonce; bits = NONCELEN * 8; }                       /* nonce */
        for (size_t b = 0; b < bits; b++) {
            buf[b / 8] ^= (uint8_t)(1u << (b % 8));
            memset(out, 0, PTLEN);
            int r = aead_dec(out, ct, cl, ad, ADLEN);
            trials[region]++;
            if (r != 0) rejected[region]++;
            if (r != 0 && eq(out, pt, PTLEN)) leaked[region]++;   /* correct plaintext left in output after a failure */
            buf[b / 8] ^= (uint8_t)(1u << (b % 8));
        }
    }
    int ok = aead_dec(out, ct, cl, ad, ADLEN) == 0 && eq(out, pt, PTLEN);
    static const char *names[4] = {"ciphertext", "tag", "ad", "nonce"};
    for (int i = 0; i < 4; i++) {
        uart_puts("TAMPER "); uart_puts(names[i]); uart_puts(" trials="); uart_putu(trials[i]);
        uart_puts(" rejected="); uart_putu(rejected[i]);
        uart_puts(" plaintext_left="); uart_putu(leaked[i]); uart_puts("\n");
    }
    uart_puts(ok ? "TAMPER untampered_accepted=1\n" : "TAMPER untampered_accepted=0\n");
    return 0;
#endif
}
