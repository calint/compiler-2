// the memory routines of 'roome.cpp', as simple as a small libc has them:
// 'rep' on x86_64 as baz uses, words when aligned on rv32i
#include <stddef.h>
#include <stdint.h>
extern "C" {
#ifdef __x86_64__
void* memcpy(void* __restrict d, const void* __restrict s, size_t n) {
    void* r = d;
    asm volatile("rep movsb" : "+D"(d), "+S"(s), "+c"(n)::"memory");
    return r;
}
void* memset(void* d, int c, size_t n) {
    void* r = d;
    asm volatile("rep stosb" : "+D"(d), "+c"(n) : "a"(c) : "memory");
    return r;
}
#else
typedef uint32_t __attribute__((may_alias)) word;
void* memcpy(void* __restrict d, const void* __restrict s, size_t n) {
    char* p = (char*)d;
    const char* q = (const char*)s;
    if (((uintptr_t(p) | uintptr_t(q)) & 3) == 0)
        for (; n >= 4; n -= 4, p += 4, q += 4)
            *(word*)p = *(const word*)q;
    while (n--)
        *p++ = *q++;
    return d;
}
void* memset(void* d, int c, size_t n) {
    char* p = (char*)d;
    uint32_t v = (unsigned char)c * 0x01010101u;
    for (; n && (uintptr_t(p) & 3); --n)
        *p++ = char(c);
    for (; n >= 4; n -= 4, p += 4)
        *(word*)p = v;
    while (n--)
        *p++ = char(c);
    return d;
}
#endif
void* memmove(void* d, const void* s, size_t n) {
    if (d <= s)
        return memcpy(d, s, n);
    char* p = (char*)d + n;
    const char* q = (const char*)s + n;
    while (n--)
        *--p = *--q;
    return d;
}
int memcmp(const void* a, const void* b, size_t n) {
    const unsigned char *p = (const unsigned char*)a,
                        *q = (const unsigned char*)b;
    for (; n--; ++p, ++q)
        if (*p != *q)
            return *p - *q;
    return 0;
}
}
