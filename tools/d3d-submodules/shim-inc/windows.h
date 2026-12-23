#pragma once
#include_next <windows.h>
#ifdef __cplusplus
#ifndef KOMBUCHA_RECT_OPS_DEFINED
#define KOMBUCHA_RECT_OPS_DEFINED
inline bool operator==(const RECT& a, const RECT& b) {
    return a.left == b.left && a.right == b.right && a.top == b.top && a.bottom == b.bottom;
}
inline bool operator!=(const RECT& a, const RECT& b) {
    return !(a == b);
}
#endif
#endif
