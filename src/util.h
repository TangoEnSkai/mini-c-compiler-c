/* Memory helpers. Running out of memory ends the process. */
#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>

/* Allocates or resizes memory, like realloc. */
void *xrealloc(void *ptr, size_t size);

/* Makes room for at least one more item in a growable array. */
#define GROW(items, count, capacity)                                                        \
    do {                                                                                    \
        if ((count) == (capacity)) {                                                        \
            (capacity) = (capacity) ? 2 * (capacity) : 16;                                  \
            (items) = xrealloc((items), (size_t)(capacity) * sizeof *(items));              \
        }                                                                                   \
    } while (0)

/* An arena hands out memory that is released all at once. */
typedef struct Arena {
    struct ArenaBlock *blocks;
} Arena;

/* Returns zeroed memory that is suitably aligned for any type. */
void *arena_alloc(Arena *arena, size_t size);

/* Returns a NUL-terminated copy of the first length bytes of text. */
char *arena_string(Arena *arena, const char *text, size_t length);

void arena_free(Arena *arena);

#endif
