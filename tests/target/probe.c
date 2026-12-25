/* Compile twice so the target ABI is exercised across object files. */
#include <stdint.h>
#include <stdio.h>

int64_t probe(int64_t a, int64_t b, int64_t c, int64_t d, int64_t e, int64_t f, int64_t g);

#ifdef PROBE_CALLEE
int64_t probe(int64_t a, int64_t b, int64_t c, int64_t d, int64_t e, int64_t f, int64_t g)
{
    return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g;
}
#else
int main(void)
{
    static const char message[] = "Hello, World!\n";
    if (probe(-1, 2, 3, 4, 5, 6, 7) != 138)
        return 2;
    if (fwrite(message, 1, sizeof message - 1, stdout) != sizeof message - 1)
        return 1;
    return fflush(stdout) == 0 ? 0 : 1;
}
#endif
