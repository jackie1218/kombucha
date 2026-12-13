@ thiscall -arch=i386 ??0BUFFER@@QAE@I@Z(ptr long) BUFFER_ctor
@ cdecl -arch=win64 ??0BUFFER@@QEAA@I@Z(ptr long) BUFFER_ctor
@ thiscall -arch=i386 ??0BUFFER_CHAIN@@QAE@XZ(ptr) BUFFER_CHAIN_ctor
@ cdecl -arch=win64 ??0BUFFER_CHAIN@@QEAA@XZ(ptr) BUFFER_CHAIN_ctor
@ thiscall -arch=i386 ??0BUFFER_CHAIN_ITEM@@QAE@I@Z(ptr long) BUFFER_CHAIN_ITEM_ctor
@ cdecl -arch=win64 ??0BUFFER_CHAIN_ITEM@@QEAA@I@Z(ptr long) BUFFER_CHAIN_ITEM_ctor
@ thiscall -arch=i386 ??1BUFFER@@QAE@XZ(ptr) BUFFER_dtor
@ cdecl -arch=win64 ??1BUFFER@@QEAA@XZ(ptr) BUFFER_dtor
@ thiscall -arch=i386 ??1BUFFER_CHAIN@@QAE@XZ(ptr) BUFFER_CHAIN_dtor
@ cdecl -arch=win64 ??1BUFFER_CHAIN@@QEAA@XZ(ptr) BUFFER_CHAIN_dtor
@ thiscall -arch=i386 ??1BUFFER_CHAIN_ITEM@@QAE@XZ(ptr) BUFFER_CHAIN_ITEM_dtor
@ cdecl -arch=win64 ??1BUFFER_CHAIN_ITEM@@QEAA@XZ(ptr) BUFFER_CHAIN_ITEM_dtor
@ thiscall -arch=i386 ??_FBUFFER@@QAEXXZ(ptr) BUFFER_default_ctor
@ cdecl -arch=win64 ??_FBUFFER@@QEAAXXZ(ptr) BUFFER_default_ctor
@ thiscall -arch=i386 ??_FBUFFER_CHAIN_ITEM@@QAEXXZ(ptr) BUFFER_CHAIN_ITEM_default_ctor
@ cdecl -arch=win64 ??_FBUFFER_CHAIN_ITEM@@QEAAXXZ(ptr) BUFFER_CHAIN_ITEM_default_ctor
@ thiscall -arch=i386 ?QueryPtr@BUFFER@@QBEPAXXZ(ptr) BUFFER_QueryPtr
@ cdecl -arch=win64 ?QueryPtr@BUFFER@@QEBAPEAXXZ(ptr) BUFFER_QueryPtr
@ thiscall -arch=i386 ?QuerySize@BUFFER@@QBEIXZ(ptr) BUFFER_QuerySize
@ cdecl -arch=win64 ?QuerySize@BUFFER@@QEBAIXZ(ptr) BUFFER_QuerySize
@ thiscall -arch=i386 ?QueryUsed@BUFFER_CHAIN_ITEM@@QBEKXZ(ptr) BUFFER_CHAIN_ITEM_QueryUsed
@ cdecl -arch=win64 ?QueryUsed@BUFFER_CHAIN_ITEM@@QEBAKXZ(ptr) BUFFER_CHAIN_ITEM_QueryUsed
@ thiscall -arch=i386 ?SetUsed@BUFFER_CHAIN_ITEM@@QAEXK@Z(ptr long) BUFFER_CHAIN_ITEM_SetUsed
@ cdecl -arch=win64 ?SetUsed@BUFFER_CHAIN_ITEM@@QEAAXK@Z(ptr long) BUFFER_CHAIN_ITEM_SetUsed
@ stdcall -private DllCanUnloadNow()
@ stdcall -private DllGetClassObject(ptr ptr ptr)
@ stdcall -private DllRegisterServer()
@ stdcall -private DllUnregisterServer()
@ stdcall -private GetProxyDllInfo(ptr ptr)
@ stdcall MigrateRegisteredSTIAppsForWIAEvents(ptr ptr wstr long)
@ stdcall SelectDeviceDialog2(ptr)
@ stdcall StiCreateInstance(ptr long ptr ptr) StiCreateInstanceW
@ stdcall StiCreateInstanceA(ptr long ptr ptr)
@ stdcall StiCreateInstanceW(ptr long ptr ptr)
