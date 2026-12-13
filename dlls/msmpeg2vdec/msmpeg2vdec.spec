@ stdcall GetH264DecoderFunctionTable(ptr)
@ cdecl -arch=arm ?GetSurface@CVIDEOfilter@@QAAJHPAEJ@Z(ptr long ptr long) CVIDEOfilter_GetSurface
@ thiscall -arch=i386 ?GetSurface@CVIDEOfilter@@QAEJHPAEJ@Z(ptr long ptr long) CVIDEOfilter_GetSurface
@ cdecl -arch=win64 ?GetSurface@CVIDEOfilter@@QEAAJHPEAEJ@Z(ptr long ptr long) CVIDEOfilter_GetSurface
@ cdecl -arch=arm ?GetSurfaceSize@CVIDEOfilter@@QAAJHPAJ@Z(ptr long ptr) CVIDEOfilter_GetSurfaceSize
@ thiscall -arch=i386 ?GetSurfaceSize@CVIDEOfilter@@QAEJHPAJ@Z(ptr long ptr) CVIDEOfilter_GetSurfaceSize
@ cdecl -arch=win64 ?GetSurfaceSize@CVIDEOfilter@@QEAAJHPEAJ@Z(ptr long ptr) CVIDEOfilter_GetSurfaceSize
@ cdecl -arch=arm ?LoadSurface@CVIDEOfilter@@QAAJHPAEK@Z(ptr long ptr long) CVIDEOfilter_LoadSurface
@ thiscall -arch=i386 ?LoadSurface@CVIDEOfilter@@QAEJHPAEK@Z(ptr long ptr long) CVIDEOfilter_LoadSurface
@ cdecl -arch=win64 ?LoadSurface@CVIDEOfilter@@QEAAJHPEAEK@Z(ptr long ptr long) CVIDEOfilter_LoadSurface
@ stdcall -private DllCanUnloadNow()
@ stdcall -private DllGetClassObject(ptr ptr ptr)
@ stdcall -private DllRegisterServer()
@ stdcall -private DllUnregisterServer()
