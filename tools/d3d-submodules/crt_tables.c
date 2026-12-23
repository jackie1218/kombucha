/*
 * CRT initializer/terminator section sentinels and TLS on-demand init glue
 * for building D7VK, DXVK, and VKD3D-Proton PE DLLs with clang-cl + Wine libs.
 */
#include <windows.h>

typedef void (__cdecl *_PVFV)(void);
typedef int  (__cdecl *_PIFV)(void);

#pragma section(".CRT$XIA", read)
#pragma section(".CRT$XIZ", read)
#pragma section(".CRT$XCA", read)
#pragma section(".CRT$XCZ", read)
#pragma section(".CRT$XTA", read)
#pragma section(".CRT$XTZ", read)
#pragma section(".CRT$XDA", read)
#pragma section(".CRT$XDZ", read)

__declspec(allocate(".CRT$XIA")) _PIFV __xi_a[] = { 0 };
__declspec(allocate(".CRT$XIZ")) _PIFV __xi_z[] = { 0 };
__declspec(allocate(".CRT$XCA")) _PVFV __xc_a[] = { 0 };
__declspec(allocate(".CRT$XCZ")) _PVFV __xc_z[] = { 0 };
__declspec(allocate(".CRT$XTA")) _PVFV __xt_a[] = { 0 };
__declspec(allocate(".CRT$XTZ")) _PVFV __xt_z[] = { 0 };
__declspec(allocate(".CRT$XDA")) _PVFV __xd_a[] = { 0 };
__declspec(allocate(".CRT$XDZ")) _PVFV __xd_z[] = { 0 };

__declspec(thread) int __tls_guard = 0;

void __cdecl __dyn_tls_on_demand_init(void)
{
    if (!__tls_guard)
    {
        _PVFV *p;
        __tls_guard = 1;
        for (p = __xd_a; p < __xd_z; p++)
            if (*p) (*p)();
    }
}

extern BOOL WINAPI DllMainCRTStartup(HINSTANCE inst, DWORD reason, void *reserved);

BOOL WINAPI _DllMainCRTStartup(HINSTANCE inst, DWORD reason, void *reserved)
{
    return DllMainCRTStartup(inst, reason, reserved);
}
