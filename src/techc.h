#ifndef TECHC_H
#define TECHC_H

/*
 * techc.h  —  minimal runtime shim for [C] blocks compiled to wasm32.
 *
 * Include this instead of <stdio.h> / <stdlib.h>.
 * All output functions route through js_print(), which is provided by
 * the JavaScript host embedded in the compiled HTML page.
 *
 * Supported:
 *   print(str)          — print a string
 *   println(str)        — print a string + newline
 *   print_int(n)        — print a signed integer
 *   print_float(f, d)   — print a float with d decimal places
 *   printf(fmt, ...)    — tiny subset: %s %d %i %f %c %%
 *   set_text(id, str)   — set an element's textContent
 *   set_text_int(id, n) — set an element's textContent to an integer
 */

/* ── host import ─────────────────────────────────────────────────── */
__attribute__((import_module("env"), import_name("js_print")))
extern void js_print(const char *str, int len);

__attribute__((import_module("env"), import_name("js_set_text")))
extern void js_set_text(const char *id, int id_len, const char *text, int text_len);

/* ── string helpers ──────────────────────────────────────────────── */
static inline int _mh_strlen(const char *s) {
    int n = 0; while (s[n]) n++; return n;
}

static inline void print(const char *s) {
    js_print(s, _mh_strlen(s));
}

static inline void println(const char *s) {
    print(s);
    js_print("\n", 1);
}

static inline void set_text(const char *id, const char *text) {
    js_set_text(id, _mh_strlen(id), text, _mh_strlen(text));
}

static inline int _techc_int_to_string(int n, char *buf) {
    char tmp[22];
    int i = 21;
    int out = 0;
    tmp[i] = '\0';
    int neg = (n < 0);
    unsigned int u = neg ? (unsigned int)(-(n + 1)) + 1u : (unsigned int)n;
    if (u == 0) {
        buf[out++] = '0';
        buf[out] = '\0';
        return out;
    }
    while (u > 0) { tmp[--i] = '0' + (u % 10); u /= 10; }
    if (neg) tmp[--i] = '-';
    while (tmp[i]) buf[out++] = tmp[i++];
    buf[out] = '\0';
    return out;
}

static inline void set_text_int(const char *id, int value) {
    char buf[22];
    int len = _techc_int_to_string(value, buf);
    js_set_text(id, _mh_strlen(id), buf, len);
}

/* ── integer printer ─────────────────────────────────────────────── */
static inline void print_int(int n) {
    char buf[22];
    int i = 21;
    buf[i] = '\0';
    int neg = (n < 0);
    unsigned int u = neg ? (unsigned int)(-(n + 1)) + 1u : (unsigned int)n;
    if (u == 0) { js_print("0", 1); return; }
    while (u > 0) { buf[--i] = '0' + (u % 10); u /= 10; }
    if (neg) buf[--i] = '-';
    js_print(buf + i, 21 - i);
}

/* ── float printer ───────────────────────────────────────────────── */
static inline void print_float(double v, int decimals) {
    if (v < 0) { js_print("-", 1); v = -v; }
    int whole = (int)v;
    print_int(whole);
    if (decimals <= 0) return;
    js_print(".", 1);
    double frac = v - whole;
    for (int d = 0; d < decimals; d++) {
        frac *= 10;
        int digit = (int)frac;
        char c = '0' + digit;
        js_print(&c, 1);
        frac -= digit;
    }
}

/* ── tiny printf (%s %d %i %f %c %%) ────────────────────────────── */
static inline void printf(const char *fmt, ...) {
    /* manual va_list using wasm32 calling convention */
    /* We use __builtin_va_list since we have no stdarg.h */
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    const char *p = fmt;
    while (*p) {
        if (*p != '%') {
            const char *start = p;
            while (*p && *p != '%') p++;
            js_print(start, (int)(p - start));
            continue;
        }
        p++; /* skip '%' */
        switch (*p) {
            case 's': {
                const char *s = __builtin_va_arg(ap, const char *);
                if (s) js_print(s, _mh_strlen(s));
                break;
            }
            case 'd': case 'i':
                print_int(__builtin_va_arg(ap, int));
                break;
            case 'f': {
                double f = __builtin_va_arg(ap, double);
                print_float(f, 6);
                break;
            }
            case 'c': {
                char c = (char)__builtin_va_arg(ap, int);
                js_print(&c, 1);
                break;
            }
            case '%':
                js_print("%", 1);
                break;
            default:
                js_print("%", 1);
                js_print(p, 1);
                break;
        }
        p++;
    }
    __builtin_va_end(ap);
}

/* map <stdio.h> names people naturally use */
#define puts(s)    println(s)
#define signal

#endif /* TECHC_H */
