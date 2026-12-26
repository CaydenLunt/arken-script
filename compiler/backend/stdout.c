#include <stdint.h>
#include <stdio.h>

/* Private demo ABI. Borrow the bytes only until the flush completes. */
int32_t ark_write_stdout(const unsigned char *bytes, size_t length)
{
    size_t written = fwrite(bytes, 1, length, stdout);
    int flushed = fflush(stdout);
    return written != length || flushed != 0 || ferror(stdout);
}
