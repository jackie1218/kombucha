1 stdcall SysprepCleanup()
2 stdcall SysprepGeneralize()
@ stdcall DisableSR(wstr)
@ stdcall DisableSRInternal(wstr long)
@ stdcall EnableSR(wstr)
@ stdcall EnableSREx(wstr long)
@ stdcall EnableSRInternal(wstr long)
@ stdcall SRNewSystemId()
@ stdcall SRRemoveRestorePoint(long)
@ stdcall SRSetRestorePointA(ptr ptr) sfc_os.SRSetRestorePointA
@ stdcall SRSetRestorePointInternal(ptr ptr long)
@ stdcall SRSetRestorePointW(ptr ptr) sfc_os.SRSetRestorePointW
@ stdcall SetSRStateAfterSetup()
