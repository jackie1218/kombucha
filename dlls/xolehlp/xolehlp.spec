@ stdcall GetDtcLocaleResourceHandle()
@ cdecl DtcGetTransactionManager(str str ptr long long ptr ptr)
@ cdecl DtcGetTransactionManagerEx(str str ptr long ptr ptr) DtcGetTransactionManagerExA
@ cdecl DtcGetTransactionManagerC(str str ptr long long ptr ptr) DtcGetTransactionManager
@ cdecl DtcGetTransactionManagerExA(str str ptr long ptr ptr)
@ cdecl DtcGetTransactionManagerExW(wstr wstr ptr long ptr ptr)
@ stdcall FreezeLocalTransactionManagers(long ptr)
@ stdcall ThawLocalTransactionManagers()
