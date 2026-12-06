#ifndef ARKEN_SOURCE_H
#define ARKEN_SOURCE_H

#include <stddef.h>
#include <stdint.h>

/* Positions describe byte boundaries in an immutable source snapshot.
 * Offsets are zero-based; line and column are one-based byte coordinates.
 * The initial position is {0, 1, 1}. LF advances line and resets column to 1;
 * every other byte (including CR and tab) advances column by one.
 * A caller resuming at an offset supplies coordinates consistent with it. */
struct source_position
{
    size_t offset;
    size_t line;
    size_t column;
};

/* Inclusive start, exclusive end, both in the same source snapshot:
 * 0 <= start.offset <= end.offset <= source length. Coordinates correspond
 * to those offsets. Empty spans have identical positions; EOF is [length,
 * length). Multi-line spans are valid; end.column may be below start.column.
 * Byte length is end.offset - start.offset, never a column subtraction.
 *
 * Identity is caller-assigned within a compilation/analysis context. All
 * uint32_t values, including 0, are valid (0 suffices for one source). Distinct
 * snapshots/files in one context receive distinct IDs, even for equal text.
 * Keep an ID's association unchanged while any spans referring to it exist;
 * do not wrap/reuse IDs on exhaustion. IDs are not globally persistent paths.
 *
 * These values own no storage and contain no pointers. The caller owns source
 * bytes and the ID-to-source association. Retain immutable bytes for lexing or
 * text lookup, and the association for interpreting spans. Copying a span does
 * not extend either lifetime. No registry, allocation or validation is provided. */
struct source_span
{
    uint32_t source_id;
    struct source_position start;
    struct source_position end;
};

#endif
