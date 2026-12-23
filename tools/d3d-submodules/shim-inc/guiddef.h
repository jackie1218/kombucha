#pragma once
#include_next <guiddef.h>
#ifdef _MSC_VER
#undef __CRT_UUID_DECL
#endif
#ifdef INITGUID
#undef DEFINE_GUID
#ifdef __cplusplus
#define DEFINE_GUID(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
    EXTERN_C const GUID __declspec(selectany) name = \
    { l, w1, w2, { b1, b2, b3, b4, b5, b6, b7, b8 } }
#else
#define DEFINE_GUID(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
    const GUID __declspec(selectany) name = \
    { l, w1, w2, { b1, b2, b3, b4, b5, b6, b7, b8 } }
#endif
#endif
