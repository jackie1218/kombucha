@ stdcall ConvertAtJobsToTasks()
@ stdcall -private DllCanUnloadNow()
@ stdcall -private DllGetClassObject(ptr ptr ptr)
@ stdcall GetNetScheduleAccountInformation(wstr long wstr)
@ stdcall NetrJobAdd(wstr ptr ptr) NetrJobAdd_wrapper
@ stdcall NetrJobDel(wstr long long) NetrJobDel_wrapper
@ stdcall NetrJobEnum(wstr ptr long ptr ptr) NetrJobEnum_wrapper
@ stdcall NetrJobGetInfo(wstr long ptr) NetrJobGetInfo_wrapper
@ stdcall SAGetAccountInformation(wstr wstr long wstr)
@ stdcall SAGetNSAccountInformation(wstr long wstr)
@ stdcall SASetAccountInformation(wstr wstr wstr wstr long)
@ stdcall SASetNSAccountInformation(wstr wstr wstr)
@ stdcall SetNetScheduleAccountInformation(wstr wstr wstr)
@ stdcall _ConvertAtJobsToTasks@0() ConvertAtJobsToTasks
@ stdcall -private _DllCanUnloadNow@0() DllCanUnloadNow
@ stdcall -private _DllGetClassObject@12(ptr ptr ptr) DllGetClassObject
@ stdcall _GetNetScheduleAccountInformation@12(wstr long wstr) GetNetScheduleAccountInformation
@ stdcall _NetrJobAdd@12(wstr ptr ptr) NetrJobAdd_wrapper
@ stdcall _NetrJobDel@12(wstr long long) NetrJobDel_wrapper
@ stdcall _NetrJobEnum@20(wstr ptr long ptr ptr) NetrJobEnum_wrapper
@ stdcall _NetrJobGetInfo@12(wstr long ptr) NetrJobGetInfo_wrapper
@ stdcall _SAGetAccountInformation@16(wstr wstr long wstr) SAGetAccountInformation
@ stdcall _SAGetNSAccountInformation@12(wstr long wstr) SAGetNSAccountInformation
@ stdcall _SASetAccountInformation@20(wstr wstr wstr wstr long) SASetAccountInformation
@ stdcall _SASetNSAccountInformation@12(wstr wstr wstr) SASetNSAccountInformation
@ stdcall _SetNetScheduleAccountInformation@12(wstr wstr wstr) SetNetScheduleAccountInformation
@ stdcall -private DllRegisterServer()
@ stdcall -private DllUnregisterServer()
