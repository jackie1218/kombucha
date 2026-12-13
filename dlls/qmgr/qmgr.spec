@ cdecl -arch=win64 ??4CPerfMon@@QEAAAEAV0@AEBV0@@Z(ptr ptr) CPerfMon_assign
@ cdecl -arch=win64 ?CounterIdToPerfItem@CPerfMon@@AEBAPEAU_PERF_ITEM@1@PEAU__COUNTER_ID@1@@Z(ptr ptr) CPerfMon_CounterIdToPerfItem
@ cdecl -arch=win64 ?GetCounter32@CPerfMon@@QEAAPEAJPEAU__COUNTER_ID@1@PEAU__INSTANCE_ID@1@@Z(ptr ptr ptr) CPerfMon_GetCounter32
@ cdecl -arch=win64 ?GetCounter64@CPerfMon@@QEAAPEA_JPEAU__COUNTER_ID@1@PEAU__INSTANCE_ID@1@@Z(ptr ptr ptr) CPerfMon_GetCounter64
@ cdecl -arch=win64 ?IsValidInstId@CPerfMon@@AEBAHPEAU__OBJECT_ORD@1@PEAU__INSTANCE_ID@1@@Z(ptr ptr ptr) CPerfMon_IsValidInstId
@ cdecl -arch=win64 ?IsValidObjOrd@CPerfMon@@AEBAHPEAU__OBJECT_ORD@1@@Z(ptr ptr) CPerfMon_IsValidObjOrd
@ cdecl -arch=win64 ?ObjectIdToPerfItem@CPerfMon@@AEBAPEAU_PERF_ITEM@1@PEAU__OBJECT_ID@1@@Z(ptr ptr) CPerfMon_ObjectIdToPerfItem
@ cdecl -arch=win64 ?ObjectIdToPerfItemIndex@CPerfMon@@AEBAHPEAU__OBJECT_ID@1@@Z(ptr ptr) CPerfMon_ObjectIdToPerfItemIndex
@ stdcall BITSServiceMain(long ptr)
@ stdcall -private DllRegisterServer()
@ stdcall -private DllUnregisterServer()
@ stdcall -private ServiceMain(long ptr)
