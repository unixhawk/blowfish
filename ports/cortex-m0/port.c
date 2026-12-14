#include <stddef.h>
#include <stdint.h>

#ifndef BLOW_MCU_HEAP_SIZE
#define BLOW_MCU_HEAP_SIZE (128u * 1024u)
#endif
#define HEAP_SIZE BLOW_MCU_HEAP_SIZE

typedef struct Block {
    size_t        size;
    struct Block *next;
    int           free;
    int           pad;
    uint64_t      pad2;
} Block;

static unsigned char heap[HEAP_SIZE] __attribute__((aligned(16)));
static Block *head;

void *memcpy(void *dst, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    for (size_t i = 0; i < n; i++) d[i] = s[i];
    return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    if (d < s) {
        for (size_t i = 0; i < n; i++) d[i] = s[i];
    } else {
        for (size_t i = n; i > 0; i--) d[i - 1] = s[i - 1];
    }
    return dst;
}

void *memset(void *dst, int c, size_t n) {
    unsigned char *d = (unsigned char *)dst;
    for (size_t i = 0; i < n; i++) d[i] = (unsigned char)c;
    return dst;
}

int memcmp(const void *a, const void *b, size_t n) {
    const unsigned char *x = (const unsigned char *)a;
    const unsigned char *y = (const unsigned char *)b;
    for (size_t i = 0; i < n; i++) {
        if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
    }
    return 0;
}

size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

static void heap_init(void) {
    head = (Block *)heap;
    head->size = sizeof(heap) - sizeof(Block);
    head->next = NULL;
    head->free = 1;
}

static void split(Block *b, size_t size) {
    if (size > b->size || b->size - size < sizeof(Block) + 16) return;
    Block *n = (Block *)((unsigned char *)(b + 1) + size);
    n->size = b->size - size - sizeof(Block);
    n->next = b->next;
    n->free = 1;
    b->size = size;
    b->next = n;
}

void *malloc(size_t size) {
    if (!head) heap_init();
    if (size == 0) size = 1;
    if (size > (size_t)-1 - 15) return NULL;
    size = (size + 15) & ~(size_t)15;
    for (Block *b = head; b; b = b->next) {
        if (b->free && b->size >= size) {
            split(b, size);
            b->free = 0;
            return (void *)(b + 1);
        }
    }
    return NULL;
}

void free(void *p) {
    if (!p) return;
    Block *b = (Block *)p - 1;
    b->free = 1;
    while (b->next && b->next->free) {
        b->size += sizeof(Block) + b->next->size;
        b->next = b->next->next;
    }
    Block *prev = NULL;
    for (Block *it = head; it && it != b; it = it->next) prev = it;
    if (prev && prev->free) {
        prev->size += sizeof(Block) + b->size;
        prev->next = b->next;
    }
}

void *calloc(size_t count, size_t size) {
    if (count && size > (size_t)-1 / count) return NULL;
    size_t n = count * size;
    void *p = malloc(n);
    if (p) memset(p, 0, n);
    return p;
}

void *realloc(void *p, size_t size) {
    if (!p) return malloc(size);
    if (size == 0) {
        free(p);
        return NULL;
    }
    if (size > (size_t)-1 - 15) return NULL;
    Block *b = (Block *)p - 1;
    size_t want = (size + 15) & ~(size_t)15;
    if (b->size >= want) {
        split(b, want);
        return p;
    }
    void *n = malloc(size);
    if (!n) return NULL;
    size_t old = b->size < size ? b->size : size;
    memcpy(n, p, old);
    free(p);
    return n;
}

void abort(void) {
    for (;;) {
    }
}
