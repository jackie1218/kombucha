#pragma once
#include_next <d3d9.h>
#ifdef __cplusplus
#ifndef KOMBUCHA_RECT_OPS_DEFINED
#define KOMBUCHA_RECT_OPS_DEFINED
inline bool operator==(const ::tagRECT& a, const ::tagRECT& b) {
    return a.left == b.left && a.right == b.right && a.top == b.top && a.bottom == b.bottom;
}
inline bool operator!=(const ::tagRECT& a, const ::tagRECT& b) {
    return !(a == b);
}
#endif
#endif
