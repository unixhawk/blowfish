#include "slice_elem.h"

uint32_t slice_elem_width(uint8_t elem) {
    switch (elem) {
    case SLICE_U8:
    case SLICE_I8:
    case SLICE_BOOL:
        return 1;
    case SLICE_U16:
    case SLICE_I16:
        return 2;
    case SLICE_U32:
    case SLICE_I32:
    case SLICE_F32:
        return 4;
    default:
        return 8;
    }
}

bool slice_elem_is_float(uint8_t elem) {
    return elem == SLICE_F32 || elem == SLICE_F64;
}

bool slice_elem_is_signed(uint8_t elem) {
    return elem == SLICE_I8 || elem == SLICE_I16 || elem == SLICE_I32 ||
           elem == SLICE_I64;
}
