#ifndef BLOW_SLICE_ELEM_H
#define BLOW_SLICE_ELEM_H

#include <stdbool.h>
#include <stdint.h>

/* Element kind stored in a slice value. The numbers are also the codes used
 * in the generated native table, so their order is part of that ABI. */
typedef enum {
    SLICE_U8 = 0,
    SLICE_I8,
    SLICE_U16,
    SLICE_I16,
    SLICE_U32,
    SLICE_I32,
    SLICE_U64,
    SLICE_I64,
    SLICE_USIZE,
    SLICE_F32,
    SLICE_F64,
    SLICE_BOOL
} SliceElem;

uint32_t slice_elem_width(uint8_t elem);
bool     slice_elem_is_float(uint8_t elem);
bool     slice_elem_is_signed(uint8_t elem);

#endif /* BLOW_SLICE_ELEM_H */
