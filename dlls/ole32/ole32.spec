@ stdcall BindMoniker(ptr long ptr ptr)
@ stdcall CLIPFORMAT_UserFree(ptr ptr) combase.CLIPFORMAT_UserFree
@ stdcall CLIPFORMAT_UserMarshal(ptr ptr ptr) combase.CLIPFORMAT_UserMarshal
@ stdcall CLIPFORMAT_UserSize(ptr long ptr) combase.CLIPFORMAT_UserSize
@ stdcall CLIPFORMAT_UserUnmarshal(ptr ptr ptr) combase.CLIPFORMAT_UserUnmarshal
@ stdcall CLSIDFromProgID(wstr ptr) combase.CLSIDFromProgID
@ stdcall CLSIDFromProgIDEx(wstr ptr) combase.CLSIDFromProgIDEx
@ stdcall CLSIDFromString(wstr ptr) combase.CLSIDFromString
@ stdcall CoAddRefServerProcess() combase.CoAddRefServerProcess
@ stdcall CoAllowSetForegroundWindow(ptr ptr)
@ stdcall CoBuildVersion()
@ stdcall CoCopyProxy(ptr ptr) combase.CoCopyProxy
@ stdcall CoCreateFreeThreadedMarshaler(ptr ptr) combase.CoCreateFreeThreadedMarshaler
@ stdcall CoCreateGuid(ptr) combase.CoCreateGuid
@ stdcall CoCreateInstance(ptr ptr long ptr ptr) combase.CoCreateInstance
@ stdcall CoCreateInstanceEx(ptr ptr long ptr long ptr) combase.CoCreateInstanceEx
@ stdcall CoCreateInstanceFromApp(ptr ptr long ptr long ptr) combase.CoCreateInstanceFromApp
@ stdcall CoDecrementMTAUsage(ptr) combase.CoDecrementMTAUsage
@ stdcall CoDisableCallCancellation(ptr) combase.CoDisableCallCancellation
@ stdcall CoDisconnectObject(ptr long) combase.CoDisconnectObject
@ stdcall CoDosDateTimeToFileTime(long long ptr) kernel32.DosDateTimeToFileTime
@ stdcall CoEnableCallCancellation(ptr) combase.CoEnableCallCancellation
@ stdcall CoFileTimeNow(ptr) combase.CoFileTimeNow
@ stdcall CoFileTimeToDosDateTime(ptr ptr ptr) kernel32.FileTimeToDosDateTime
@ stdcall CoFreeAllLibraries()
@ stdcall CoFreeLibrary(long)
@ stdcall CoFreeUnusedLibraries() combase.CoFreeUnusedLibraries
@ stdcall CoFreeUnusedLibrariesEx(long long) combase.CoFreeUnusedLibrariesEx
@ stdcall CoGetActivationState(int128 long ptr) combase.CoGetActivationState
@ stdcall CoGetApartmentType(ptr ptr) combase.CoGetApartmentType
@ stdcall CoGetCallContext(ptr ptr) combase.CoGetCallContext
@ stdcall CoGetCallState(long ptr) combase.CoGetCallState
@ stdcall CoGetCallerTID(ptr) combase.CoGetCallerTID
@ stdcall CoGetClassObject(ptr long ptr ptr ptr) combase.CoGetClassObject
@ stdcall CoGetContextToken(ptr) combase.CoGetContextToken
@ stdcall CoGetCurrentLogicalThreadId(ptr) combase.CoGetCurrentLogicalThreadId
@ stdcall CoGetCurrentProcess() combase.CoGetCurrentProcess
@ stdcall CoGetDefaultContext(long ptr ptr) combase.CoGetDefaultContext
@ stdcall CoGetInstanceFromFile(ptr ptr ptr long long wstr long ptr) combase.CoGetInstanceFromFile
@ stdcall CoGetInstanceFromIStorage(ptr ptr ptr long ptr long ptr) combase.CoGetInstanceFromIStorage
@ stdcall CoGetInterfaceAndReleaseStream(ptr ptr ptr) combase.CoGetInterfaceAndReleaseStream
@ stdcall CoGetMalloc(long ptr) combase.CoGetMalloc
@ stdcall CoGetMarshalSizeMax(ptr ptr ptr long ptr long) combase.CoGetMarshalSizeMax
@ stdcall CoGetObject(wstr ptr ptr ptr)
@ stdcall CoGetObjectContext(ptr ptr) combase.CoGetObjectContext
@ stdcall CoGetPSClsid(ptr ptr) combase.CoGetPSClsid
@ stdcall CoGetStandardMarshal(ptr ptr long ptr long ptr) combase.CoGetStandardMarshal
@ stdcall CoGetState(ptr)
@ stub CoGetTIDFromIPID
@ stdcall CoGetTreatAsClass(ptr ptr) combase.CoGetTreatAsClass
@ stdcall CoImpersonateClient() combase.CoImpersonateClient
@ stdcall CoIncrementMTAUsage(ptr) combase.CoIncrementMTAUsage
@ stdcall CoInitialize(ptr)
@ stdcall CoInitializeEx(ptr long) combase.CoInitializeEx
@ stdcall CoInitializeSecurity(ptr long ptr ptr long long ptr long ptr) combase.CoInitializeSecurity
@ stdcall CoInitializeWOW(long long) combase.CoInitializeWOW
@ stdcall CoIsHandlerConnected(ptr) combase.CoIsHandlerConnected
@ stdcall CoIsOle1Class(ptr) combase.CoIsOle1Class
@ stdcall CoLoadLibrary(wstr long)
@ stdcall CoLockObjectExternal(ptr long long) combase.CoLockObjectExternal
@ stdcall CoMarshalHresult(ptr long) combase.CoMarshalHresult
@ stdcall CoMarshalInterThreadInterfaceInStream(ptr ptr ptr) combase.CoMarshalInterThreadInterfaceInStream
@ stdcall CoMarshalInterface(ptr ptr ptr long ptr long) combase.CoMarshalInterface
@ stdcall CoQueryAuthenticationServices(ptr ptr) combase.CoQueryAuthenticationServices
@ stdcall CoQueryClientBlanket(ptr ptr ptr ptr ptr ptr ptr) combase.CoQueryClientBlanket
@ stdcall CoQueryProxyBlanket(ptr ptr ptr ptr ptr ptr ptr ptr) combase.CoQueryProxyBlanket
@ stdcall CoQueryReleaseObject(ptr)
@ stdcall CoRegisterActivationFilter(ptr) combase.CoRegisterActivationFilter
@ stdcall CoRegisterChannelHook(ptr ptr) combase.CoRegisterChannelHook
@ stdcall CoRegisterClassObject(ptr ptr long long ptr) combase.CoRegisterClassObject
@ stdcall CoRegisterInitializeSpy(ptr ptr) combase.CoRegisterInitializeSpy
@ stdcall CoRegisterMallocSpy(ptr) combase.CoRegisterMallocSpy
@ stdcall CoRegisterMessageFilter(ptr ptr) combase.CoRegisterMessageFilter
@ stdcall CoRegisterPSClsid(ptr ptr) combase.CoRegisterPSClsid
@ stdcall CoRegisterSurrogate(ptr) combase.CoRegisterSurrogate
@ stdcall CoRegisterSurrogateEx(ptr ptr) combase.CoRegisterSurrogateEx
@ stdcall CoReleaseMarshalData(ptr) combase.CoReleaseMarshalData
@ stdcall CoReleaseServerProcess() combase.CoReleaseServerProcess
@ stdcall CoResumeClassObjects() combase.CoResumeClassObjects
@ stdcall CoRevertToSelf() combase.CoRevertToSelf
@ stdcall CoRevokeClassObject(long) combase.CoRevokeClassObject
@ stdcall CoRevokeInitializeSpy(int64) combase.CoRevokeInitializeSpy
@ stdcall CoRevokeMallocSpy() combase.CoRevokeMallocSpy
@ stdcall CoSetProxyBlanket(ptr long long ptr long long ptr long) combase.CoSetProxyBlanket
@ stdcall CoSetState(ptr)
@ stdcall CoSuspendClassObjects() combase.CoSuspendClassObjects
@ stdcall CoSwitchCallContext(ptr ptr) combase.CoSwitchCallContext
@ stdcall CoTaskMemAlloc(long) combase.CoTaskMemAlloc
@ stdcall CoTaskMemFree(ptr) combase.CoTaskMemFree
@ stdcall CoTaskMemRealloc(ptr long) combase.CoTaskMemRealloc
@ stdcall CoTreatAsClass(ptr ptr) combase.CoTreatAsClass
@ stdcall CoUninitialize() combase.CoUninitialize
@ stdcall CoUnloadingWOW(long) combase.CoUnloadingWOW
@ stdcall CoUnmarshalHresult(ptr ptr) combase.CoUnmarshalHresult
@ stdcall CoUnmarshalInterface(ptr ptr ptr) combase.CoUnmarshalInterface
@ stdcall CoWaitForMultipleHandles(long long long ptr ptr) combase.CoWaitForMultipleHandles
@ stdcall CreateAntiMoniker(ptr)
@ stdcall CreateBindCtx(long ptr)
@ stdcall CreateClassMoniker(ptr ptr)
@ stdcall CreateDataAdviseHolder(ptr)
@ stdcall CreateDataCache(ptr ptr ptr ptr)
@ stdcall CreateErrorInfo(ptr) combase.CreateErrorInfo
@ stdcall CreateFileMoniker(wstr ptr)
@ stdcall CreateGenericComposite(ptr ptr ptr)
@ stdcall CreateILockBytesOnHGlobal(ptr long ptr)
@ stdcall CreateItemMoniker(wstr wstr ptr)
@ stdcall CreateObjrefMoniker(ptr ptr)
@ stdcall CreateOleAdviseHolder(ptr)
@ stdcall CreatePointerMoniker(ptr ptr)
@ stdcall CreateStreamOnHGlobal(ptr long ptr) combase.CreateStreamOnHGlobal
@ stdcall DestroyRunningObjectTable()
@ stdcall DllDebugObjectRPCHook(long ptr) combase.DllDebugObjectRPCHook
@ stdcall -private DllGetClassObject (ptr ptr ptr)
@ stdcall DllGetClassObjectWOW(ptr ptr ptr)
@ stdcall -private DllRegisterServer()
@ stdcall -private DllUnregisterServer()
@ stdcall DoDragDrop(ptr ptr long ptr)
@ stdcall EnableHookObject(long ptr) combase.EnableHookObject
@ stdcall FmtIdToPropStgName(ptr wstr)
@ stdcall FreePropVariantArray(long ptr) combase.FreePropVariantArray
@ stdcall GetClassFile(wstr ptr)
@ stdcall GetConvertStg(ptr)
@ stdcall GetDocumentBitStg(ptr)
@ stdcall GetErrorInfo(long ptr) combase.GetErrorInfo
@ stdcall GetHGlobalFromILockBytes(ptr ptr)
@ stdcall GetHGlobalFromStream(ptr ptr) combase.GetHGlobalFromStream
@ stdcall GetHookInterface(ptr) combase.GetHookInterface
@ stdcall GetRunningObjectTable(long ptr)
@ stdcall HACCEL_UserFree(ptr ptr) combase.HACCEL_UserFree
@ stdcall HACCEL_UserMarshal(ptr ptr ptr) combase.HACCEL_UserMarshal
@ stdcall HACCEL_UserSize(ptr long ptr) combase.HACCEL_UserSize
@ stdcall HACCEL_UserUnmarshal(ptr ptr ptr) combase.HACCEL_UserUnmarshal
@ stdcall HBITMAP_UserFree(ptr ptr) combase.HBITMAP_UserFree
@ stdcall HBITMAP_UserMarshal(ptr ptr ptr) combase.HBITMAP_UserMarshal
@ stdcall HBITMAP_UserSize(ptr long ptr) combase.HBITMAP_UserSize
@ stdcall HBITMAP_UserUnmarshal(ptr ptr ptr) combase.HBITMAP_UserUnmarshal
@ stdcall HBRUSH_UserFree(ptr ptr) combase.HBRUSH_UserFree
@ stdcall HBRUSH_UserMarshal(ptr ptr ptr) combase.HBRUSH_UserMarshal
@ stdcall HBRUSH_UserSize(ptr long ptr) combase.HBRUSH_UserSize
@ stdcall HBRUSH_UserUnmarshal(ptr ptr ptr) combase.HBRUSH_UserUnmarshal
@ stdcall HDC_UserFree(ptr ptr) combase.HDC_UserFree
@ stdcall HDC_UserMarshal(ptr ptr ptr) combase.HDC_UserMarshal
@ stdcall HDC_UserSize(ptr long ptr) combase.HDC_UserSize
@ stdcall HDC_UserUnmarshal(ptr ptr ptr) combase.HDC_UserUnmarshal
@ stdcall HENHMETAFILE_UserFree(ptr ptr)
@ stdcall HENHMETAFILE_UserMarshal(ptr ptr ptr)
@ stdcall HENHMETAFILE_UserSize(ptr long ptr)
@ stdcall HENHMETAFILE_UserUnmarshal(ptr ptr ptr)
@ stdcall HGLOBAL_UserFree(ptr ptr) combase.HGLOBAL_UserFree
@ stdcall HGLOBAL_UserMarshal(ptr ptr ptr) combase.HGLOBAL_UserMarshal
@ stdcall HGLOBAL_UserSize(ptr long ptr) combase.HGLOBAL_UserSize
@ stdcall HGLOBAL_UserUnmarshal(ptr ptr ptr) combase.HGLOBAL_UserUnmarshal
@ stdcall HICON_UserFree(ptr ptr) combase.HICON_UserFree
@ stdcall HICON_UserMarshal(ptr ptr ptr) combase.HICON_UserMarshal
@ stdcall HICON_UserSize(ptr long ptr) combase.HICON_UserSize
@ stdcall HICON_UserUnmarshal(ptr ptr ptr) combase.HICON_UserUnmarshal
@ stdcall HMENU_UserFree(ptr ptr) combase.HMENU_UserFree
@ stdcall HMENU_UserMarshal(ptr ptr ptr) combase.HMENU_UserMarshal
@ stdcall HMENU_UserSize(ptr long ptr) combase.HMENU_UserSize
@ stdcall HMENU_UserUnmarshal(ptr ptr ptr) combase.HMENU_UserUnmarshal
@ stdcall HMETAFILEPICT_UserFree(ptr ptr)
@ stdcall HMETAFILEPICT_UserMarshal(ptr ptr ptr)
@ stdcall HMETAFILEPICT_UserSize(ptr long ptr)
@ stdcall HMETAFILEPICT_UserUnmarshal(ptr ptr ptr)
@ stdcall HMETAFILE_UserFree(ptr ptr)
@ stdcall HMETAFILE_UserMarshal(ptr ptr ptr)
@ stdcall HMETAFILE_UserSize(ptr long ptr)
@ stdcall HMETAFILE_UserUnmarshal(ptr ptr ptr)
@ stdcall HPALETTE_UserFree(ptr ptr) combase.HPALETTE_UserFree
@ stdcall HPALETTE_UserMarshal(ptr ptr ptr) combase.HPALETTE_UserMarshal
@ stdcall HPALETTE_UserSize(ptr long ptr) combase.HPALETTE_UserSize
@ stdcall HPALETTE_UserUnmarshal(ptr ptr ptr) combase.HPALETTE_UserUnmarshal
@ stdcall HWND_UserFree(ptr ptr) combase.HWND_UserFree
@ stdcall HWND_UserMarshal(ptr ptr ptr) combase.HWND_UserMarshal
@ stdcall HWND_UserSize(ptr long ptr) combase.HWND_UserSize
@ stdcall HWND_UserUnmarshal(ptr ptr ptr) combase.HWND_UserUnmarshal
@ stdcall IIDFromString(wstr ptr) combase.IIDFromString
@ stub I_RemoteMain
@ stdcall IsAccelerator(long long ptr ptr)
@ stdcall IsEqualGUID(ptr ptr)
@ stdcall IsValidIid(ptr)
@ stdcall IsValidInterface(ptr)
@ stdcall IsValidPtrIn(ptr long)
@ stdcall IsValidPtrOut(ptr long)
@ stdcall MkParseDisplayName(ptr wstr ptr ptr)
@ stdcall MonikerCommonPrefixWith(ptr ptr ptr)
@ stdcall MonikerRelativePathTo(ptr ptr ptr long)
@ stdcall Ole32DllGetClassObject(ptr ptr ptr)
@ stdcall OleBuildVersion()
@ stdcall OleConvertIStorageToOLESTREAM(ptr ptr)
@ stdcall OleConvertIStorageToOLESTREAMEx(ptr long long long long ptr ptr)
@ stdcall OleConvertOLESTREAMToIStorage(ptr ptr ptr)
@ stdcall OleConvertOLESTREAMToIStorageEx(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall OleCreate(ptr ptr long ptr ptr ptr ptr)
@ stdcall OleCreateDefaultHandler(ptr ptr ptr ptr)
@ stdcall OleCreateEmbeddingHelper(ptr ptr long ptr ptr ptr)
@ stdcall OleCreateEx(ptr ptr long long long ptr ptr ptr ptr ptr ptr ptr)
@ stdcall OleCreateFromData(ptr ptr long ptr ptr ptr ptr)
@ stdcall OleCreateFromDataEx(ptr ptr long long long ptr ptr ptr ptr ptr ptr ptr)
@ stdcall OleCreateFromFile(ptr wstr ptr long ptr ptr ptr ptr)
@ stdcall OleCreateFromFileEx(ptr wstr ptr long long long ptr ptr ptr ptr ptr ptr ptr)
@ stdcall OleCreateLink(ptr ptr long ptr ptr ptr ptr)
@ stdcall OleCreateLinkEx(ptr ptr long long long ptr ptr ptr ptr ptr ptr ptr)
@ stdcall OleCreateLinkFromData(ptr ptr long ptr ptr ptr ptr)
@ stdcall OleCreateLinkFromDataEx(ptr ptr long long long ptr ptr ptr ptr ptr ptr ptr)
@ stdcall OleCreateLinkToFile(ptr ptr long ptr ptr ptr ptr)
@ stdcall OleCreateLinkToFileEx(wstr ptr long long long ptr ptr ptr ptr ptr ptr ptr)
@ stdcall OleCreateMenuDescriptor(long ptr)
@ stdcall OleCreateStaticFromData(ptr ptr long ptr ptr ptr ptr)
@ stdcall OleDestroyMenuDescriptor(long)
@ stdcall OleDoAutoConvert(ptr ptr)
@ stdcall OleDraw(ptr long long ptr)
@ stdcall OleDuplicateData(long long long)
@ stdcall OleFlushClipboard()
@ stdcall OleGetAutoConvert(ptr ptr)
@ stdcall OleGetClipboard(ptr)
@ stdcall OleGetIconOfClass(ptr ptr long)
@ stdcall OleGetIconOfFile(wstr long)
@ stdcall OleInitialize(ptr)
@ stdcall OleInitializeWOW(long long)
@ stdcall OleIsCurrentClipboard(ptr)
@ stdcall OleIsRunning(ptr)
@ stdcall OleLoad(ptr ptr ptr ptr)
@ stdcall OleLoadFromStream(ptr ptr ptr)
@ stdcall OleLockRunning(ptr long long)
@ stdcall OleMetafilePictFromIconAndLabel(long ptr ptr long)
@ stdcall OleNoteObjectVisible(ptr long)
@ stdcall OleQueryCreateFromData(ptr)
@ stdcall OleQueryLinkFromData(ptr)
@ stdcall OleRegEnumFormatEtc(ptr long ptr)
@ stdcall OleRegEnumVerbs(ptr ptr)
@ stdcall OleRegGetMiscStatus(ptr long ptr)
@ stdcall OleRegGetUserType(ptr long ptr)
@ stdcall OleRun(ptr)
@ stdcall OleSave(ptr ptr long)
@ stdcall OleSaveToStream(ptr ptr)
@ stdcall OleSetAutoConvert(ptr ptr)
@ stdcall OleSetClipboard(ptr)
@ stdcall OleSetContainedObject(ptr long)
@ stdcall OleSetMenuDescriptor(long long long ptr ptr)
@ stdcall OleTranslateAccelerator(ptr ptr ptr)
@ stdcall OleUninitialize()
@ stdcall OpenOrCreateStream(ptr wstr ptr)
@ stdcall ProgIDFromCLSID(ptr ptr) combase.ProgIDFromCLSID
@ stdcall PropStgNameToFmtId(wstr ptr)
@ stdcall PropSysAllocString(wstr)
@ stdcall PropSysFreeString(wstr)
@ stdcall PropVariantClear(ptr) combase.PropVariantClear
@ stdcall PropVariantCopy(ptr ptr) combase.PropVariantCopy
@ stdcall ReadClassStg(ptr ptr)
@ stdcall ReadClassStm(ptr ptr)
@ stdcall ReadFmtUserTypeStg(ptr ptr ptr)
@ stdcall ReadOleStg(ptr ptr ptr ptr ptr ptr)
@ stdcall ReadStringStream(ptr ptr)
@ stdcall RegisterDragDrop(long ptr)
@ stdcall ReleaseStgMedium(ptr)
@ stdcall RevokeDragDrop(long)
@ stdcall RoGetAgileReference(long ptr ptr ptr) combase.RoGetAgileReference
@ stdcall SNB_UserFree(ptr ptr)
@ stdcall SNB_UserMarshal(ptr ptr ptr)
@ stdcall SNB_UserSize(ptr long ptr)
@ stdcall SNB_UserUnmarshal(ptr ptr ptr)
@ stdcall STGMEDIUM_UserFree(ptr ptr)
@ stdcall STGMEDIUM_UserMarshal(ptr ptr ptr)
@ stdcall STGMEDIUM_UserSize(ptr long ptr)
@ stdcall STGMEDIUM_UserUnmarshal(ptr ptr ptr)
@ stdcall SetConvertStg(ptr long)
@ stdcall SetDocumentBitStg(ptr long)
@ stdcall SetErrorInfo(long ptr) combase.SetErrorInfo
@ stdcall StgConvertPropertyToVariant(ptr long ptr ptr)
@ stdcall StgConvertVariantToProperty(ptr long ptr ptr long long ptr)
@ stdcall StgCreateDocfile(wstr long long ptr)
@ stdcall StgCreateDocfileOnILockBytes(ptr long long ptr)
@ stdcall StgCreatePropSetStg(ptr long ptr)
@ stdcall StgCreatePropStg(ptr ptr ptr long long ptr)
@ stdcall StgCreateStorageEx(wstr long long long ptr ptr ptr ptr)
@ stdcall StgGetIFillLockBytesOnFile(wstr ptr)
@ stdcall StgGetIFillLockBytesOnILockBytes(ptr ptr)
@ stdcall StgIsStorageFile(wstr)
@ stdcall StgIsStorageILockBytes(ptr)
@ stdcall StgOpenAsyncDocfileOnIFillLockBytes(ptr long long ptr)
@ stdcall StgOpenPropStg(ptr ptr long long ptr)
@ stdcall StgOpenStorage(wstr ptr long ptr long ptr)
@ stdcall StgOpenStorageEx(wstr long long long ptr ptr ptr ptr)
@ stdcall StgOpenStorageOnILockBytes(ptr ptr long ptr long ptr)
@ stdcall StgSetTimes(wstr ptr ptr ptr )
@ stdcall StringFromCLSID(ptr ptr) combase.StringFromCLSID
@ stdcall StringFromGUID2(ptr ptr long) combase.StringFromGUID2
@ stdcall StringFromIID(ptr ptr) combase.StringFromIID
@ stdcall UpdateDCOMSettings() combase.UpdateDCOMSettings
@ stdcall UtConvertDvtd16toDvtd32(ptr ptr ptr)
@ stdcall UtConvertDvtd32toDvtd16(ptr ptr ptr)
@ stdcall UtGetDvtd16Info(ptr ptr)
@ stdcall UtGetDvtd32Info(ptr ptr)
@ stdcall WdtpInterfacePointer_UserFree(ptr) combase.WdtpInterfacePointer_UserFree
@ stdcall WdtpInterfacePointer_UserMarshal(ptr long ptr ptr ptr) combase.WdtpInterfacePointer_UserMarshal
@ stdcall WdtpInterfacePointer_UserSize(ptr long long ptr ptr) combase.WdtpInterfacePointer_UserSize
@ stdcall WdtpInterfacePointer_UserUnmarshal(ptr ptr ptr ptr) combase.WdtpInterfacePointer_UserUnmarshal
@ stdcall WriteClassStg(ptr ptr)
@ stdcall WriteClassStm(ptr ptr)
@ stdcall WriteFmtUserTypeStg(ptr long ptr)
@ stdcall WriteOleStg(ptr ptr long ptr)
@ stdcall WriteStringStream(ptr wstr)
@ stdcall CoAllowUnmarshalerCLSID(ptr) combase.CoAllowUnmarshalerCLSID
@ stdcall CoCancelCall(long long) combase.CoCancelCall
@ stdcall CoCheckElevationEnabled(ptr)
@ stdcall CoDecodeProxy(long int64 ptr) combase.CoDecodeProxy
@ stdcall CoDisconnectContext(long) combase.CoDisconnectContext
@ stdcall CoGetCancelObject(long ptr ptr) combase.CoGetCancelObject
@ stdcall CoGetStdMarshalEx(ptr long ptr) combase.CoGetStdMarshalEx
@ stdcall CoGetSystemWow64DirectoryW(wstr long) kernel32.GetSystemWow64DirectoryW
@ stdcall CoInvalidateRemoteMachineBindings(wstr) combase.CoInvalidateRemoteMachineBindings
@ stdcall CoSetCancelObject(ptr) combase.CoSetCancelObject
@ stdcall CoTestCancel() combase.CoTestCancel
@ stdcall CoWaitForMultipleObjects(long long long ptr ptr) combase.CoWaitForMultipleObjects
@ stdcall HMONITOR_UserFree(ptr ptr)
@ stdcall HMONITOR_UserMarshal(ptr ptr ptr)
@ stdcall HMONITOR_UserSize(ptr long ptr)
@ stdcall HMONITOR_UserUnmarshal(ptr ptr ptr)
@ stdcall HRGN_UserFree(ptr ptr)
@ stdcall HRGN_UserMarshal(ptr ptr ptr)
@ stdcall HRGN_UserSize(ptr long ptr)
@ stdcall HRGN_UserUnmarshal(ptr ptr ptr)
@ stdcall IsRoInitializeASTAAllowedInDesktop(ptr)
@ stdcall OleReleaseEnumVerbCache()
@ stdcall PropVariantChangeType(ptr ptr long long) propsys.PropVariantChangeType
@ stdcall StgOpenStorageOnHandle(ptr long ptr ptr ptr ptr)
@ stdcall -arch=win64 CLIPFORMAT_UserFree64(ptr ptr)
@ stdcall -arch=win64 CLIPFORMAT_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 CLIPFORMAT_UserSize64(ptr long ptr)
@ stdcall -arch=win64 CLIPFORMAT_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HACCEL_UserFree64(ptr ptr)
@ stdcall -arch=win64 HACCEL_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HACCEL_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HACCEL_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HBITMAP_UserFree64(ptr ptr)
@ stdcall -arch=win64 HBITMAP_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HBITMAP_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HBITMAP_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HBRUSH_UserFree64(ptr ptr)
@ stdcall -arch=win64 HBRUSH_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HBRUSH_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HBRUSH_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HDC_UserFree64(ptr ptr)
@ stdcall -arch=win64 HDC_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HDC_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HDC_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HENHMETAFILE_UserFree64(ptr ptr)
@ stdcall -arch=win64 HENHMETAFILE_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HENHMETAFILE_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HENHMETAFILE_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HGLOBAL_UserFree64(ptr ptr)
@ stdcall -arch=win64 HGLOBAL_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HGLOBAL_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HGLOBAL_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HICON_UserFree64(ptr ptr)
@ stdcall -arch=win64 HICON_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HICON_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HICON_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HMENU_UserFree64(ptr ptr)
@ stdcall -arch=win64 HMENU_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HMENU_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HMENU_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HMETAFILE_UserFree64(ptr ptr)
@ stdcall -arch=win64 HMETAFILE_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HMETAFILE_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HMETAFILE_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HMETAFILEPICT_UserFree64(ptr ptr)
@ stdcall -arch=win64 HMETAFILEPICT_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HMETAFILEPICT_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HMETAFILEPICT_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HMONITOR_UserFree64(ptr ptr)
@ stdcall -arch=win64 HMONITOR_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HMONITOR_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HMONITOR_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HPALETTE_UserFree64(ptr ptr)
@ stdcall -arch=win64 HPALETTE_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HPALETTE_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HPALETTE_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HWND_UserFree64(ptr ptr)
@ stdcall -arch=win64 HWND_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 HWND_UserSize64(ptr long ptr)
@ stdcall -arch=win64 HWND_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 SNB_UserFree64(ptr ptr)
@ stdcall -arch=win64 SNB_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 SNB_UserSize64(ptr long ptr)
@ stdcall -arch=win64 SNB_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 STGMEDIUM_UserFree64(ptr ptr)
@ stdcall -arch=win64 STGMEDIUM_UserMarshal64(ptr ptr ptr)
@ stdcall -arch=win64 STGMEDIUM_UserSize64(ptr long ptr)
@ stdcall -arch=win64 STGMEDIUM_UserUnmarshal64(ptr ptr ptr)
@ stdcall -arch=win64 WdtpInterfacePointer_UserFree64(ptr) combase.WdtpInterfacePointer_UserFree64
@ stdcall -arch=win64 WdtpInterfacePointer_UserMarshal64(ptr long ptr ptr ptr) combase.WdtpInterfacePointer_UserMarshal64
@ stdcall -arch=win64 WdtpInterfacePointer_UserSize64(ptr long long ptr ptr) combase.WdtpInterfacePointer_UserSize64
@ stdcall -arch=win64 WdtpInterfacePointer_UserUnmarshal64(ptr ptr ptr ptr) combase.WdtpInterfacePointer_UserUnmarshal64
@ stdcall CLIPFORMAT_UserFreeExt(ptr ptr) combase.CLIPFORMAT_UserFree
@ stdcall CLIPFORMAT_UserMarshalExt(ptr ptr ptr) combase.CLIPFORMAT_UserMarshal
@ stdcall CLIPFORMAT_UserSizeExt(ptr long ptr) combase.CLIPFORMAT_UserSize
@ stdcall CLIPFORMAT_UserUnmarshalExt(ptr ptr ptr) combase.CLIPFORMAT_UserUnmarshal
@ stdcall CLSIDFromOle1Class(wstr ptr long) combase.CLSIDFromOle1Class
@ stdcall CStdAsyncStubBuffer2_Connect(ptr ptr) combase.CStdAsyncStubBuffer2_Connect
@ stdcall CStdAsyncStubBuffer2_Disconnect(ptr) combase.CStdAsyncStubBuffer2_Disconnect
@ stdcall CStdAsyncStubBuffer2_Release(ptr) combase.CStdAsyncStubBuffer2_Release
@ stdcall CStdAsyncStubBuffer_AddRef(ptr) combase.CStdAsyncStubBuffer_AddRef
@ stdcall CStdAsyncStubBuffer_Connect(ptr ptr) combase.CStdAsyncStubBuffer_Connect
@ stdcall CStdAsyncStubBuffer_Disconnect(ptr) combase.CStdAsyncStubBuffer_Disconnect
@ stdcall CStdAsyncStubBuffer_Invoke(ptr ptr ptr) combase.CStdAsyncStubBuffer_Invoke
@ stdcall CStdAsyncStubBuffer_QueryInterface(ptr ptr ptr) combase.CStdAsyncStubBuffer_QueryInterface
@ stdcall CStdAsyncStubBuffer_Release(ptr) combase.CStdAsyncStubBuffer_Release
@ stdcall CStdStubBuffer2_Connect(ptr ptr) combase.CStdStubBuffer2_Connect
@ stdcall CStdStubBuffer2_CountRefs(ptr) combase.CStdStubBuffer2_CountRefs
@ stdcall CStdStubBuffer2_Disconnect(ptr) combase.CStdStubBuffer2_Disconnect
@ stdcall CStdStubBuffer2_QueryInterface(ptr ptr ptr) combase.CStdStubBuffer2_QueryInterface
@ stdcall CheckInitDde(long)
@ stdcall CleanROTForApartment()
@ stdcall ClipboardProcessUninitialize()
@ stdcall CoAicGetTokenForCOM(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall CoCreateObjectInContext(ptr ptr ptr ptr) combase.CoCreateObjectInContext
@ stdcall CoDeactivateObject(ptr ptr) combase.CoDeactivateObject
@ stdcall CoGetApartmentID(long ptr) combase.CoGetApartmentID
@ stdcall CoGetClassVersion(ptr ptr ptr) combase.CoGetClassVersion
@ stdcall CoGetComCatalog(ptr ptr) combase.GetCatalogHelper
@ stdcall CoGetInterceptor(ptr ptr ptr ptr)
@ stdcall CoGetInterceptorForOle32(ptr ptr ptr ptr)
@ stdcall CoGetInterceptorFromTypeInfo(ptr ptr ptr ptr ptr)
@ stdcall CoGetModuleType(wstr ptr) combase.CoGetModuleType
@ stdcall CoGetProcessIdentifier(ptr) combase.CoGetProcessIdentifier
@ stdcall CoGetSystemSecurityPermissions(long ptr) combase.CoGetSystemSecurityPermissions
@ stdcall CoHandlePriorityEventsFromMessagePump()
@ stdcall CoInstall(ptr long ptr ptr wstr)
@ stdcall CoPopServiceDomain(ptr) combase.CoPopServiceDomain
@ stdcall CoPushServiceDomain(ptr) combase.CoPushServiceDomain
@ stdcall CoReactivateObject(ptr ptr) combase.CoReactivateObject
@ stdcall CoRetireServer(ptr) combase.CoRetireServer
@ stdcall CoSetMessageDispatcher(ptr)
@ stdcall CoTryGetInterceptorForAppModelVirtualization(ptr ptr ptr ptr)
@ stdcall CoVrfCheckThreadState(ptr) combase.CoVrfCheckThreadState
@ stdcall CoVrfGetThreadState(ptr) combase.CoVrfGetThreadState
@ stdcall CoVrfReleaseThreadState(ptr) combase.CoVrfReleaseThreadState
@ stdcall ComPs_NdrDllCanUnloadNow(ptr) rpcrt4.NdrDllCanUnloadNow
@ stdcall ComPs_NdrDllGetClassObject(ptr ptr ptr ptr ptr ptr) rpcrt4.NdrDllGetClassObject
@ stdcall ComPs_NdrDllRegisterProxy(ptr ptr ptr ptr ptr)
@ stdcall ComPs_NdrDllUnregisterProxy(ptr ptr ptr ptr ptr)
@ stdcall CreateStdProgressIndicator(ptr wstr ptr ptr)
@ stdcall DcomChannelSetHResult(ptr ptr long) combase.DcomChannelSetHResult
@ stdcall DdeBindToObject(wstr ptr long ptr ptr)
@ stdcall DeletePatternAndExtensionTables()
@ stdcall DragDropSetFDT(ptr)
@ stdcall FindExt(wstr)
@ stdcall GetActiveObjectExt(ptr ptr ptr) oleaut32.GetActiveObject
@ stdcall GetObjectFromRotByPath(wstr ptr)
@ stdcall HPALETTE_UserFreeExt(ptr ptr) combase.HPALETTE_UserFree
@ stdcall HPALETTE_UserMarshalExt(ptr ptr ptr) combase.HPALETTE_UserMarshal
@ stdcall HPALETTE_UserSizeExt(ptr long ptr) combase.HPALETTE_UserSize
@ stdcall HPALETTE_UserUnmarshalExt(ptr ptr ptr) combase.HPALETTE_UserUnmarshal
@ stdcall -arch=win64 HWND_UserFree64Ext(ptr ptr) combase.HWND_UserFree64
@ stdcall HWND_UserFreeExt(ptr ptr) combase.HWND_UserFree
@ stdcall -arch=win64 HWND_UserMarshal64Ext(ptr ptr ptr) combase.HWND_UserMarshal64
@ stdcall HWND_UserMarshalExt(ptr ptr ptr) combase.HWND_UserMarshal
@ stdcall -arch=win64 HWND_UserSize64Ext(ptr long ptr) combase.HWND_UserSize64
@ stdcall HWND_UserSizeExt(ptr long ptr) combase.HWND_UserSize
@ stdcall -arch=win64 HWND_UserUnmarshal64Ext(ptr ptr ptr) combase.HWND_UserUnmarshal64
@ stdcall HWND_UserUnmarshalExt(ptr ptr ptr) combase.HWND_UserUnmarshal
@ stdcall HkOleRegisterObject(ptr ptr ptr long) combase.HkOleRegisterObject
@ stdcall MonikerLoadTypeLib(wstr ptr)
@ stdcall NdrOleInitializeExtension(str ptr) combase.NdrOleInitializeExtension
@ cdecl NdrProxyForwardingFunction3() combase.NdrProxyForwardingFunction3
@ cdecl NdrProxyForwardingFunction4() combase.NdrProxyForwardingFunction4
@ cdecl NdrProxyForwardingFunction5() combase.NdrProxyForwardingFunction5
@ cdecl NdrProxyForwardingFunction6() combase.NdrProxyForwardingFunction6
@ cdecl NdrProxyForwardingFunction7() combase.NdrProxyForwardingFunction7
@ cdecl NdrProxyForwardingFunction8() combase.NdrProxyForwardingFunction8
@ cdecl NdrProxyForwardingFunction9() combase.NdrProxyForwardingFunction9
@ cdecl NdrProxyForwardingFunction10() combase.NdrProxyForwardingFunction10
@ cdecl NdrProxyForwardingFunction11() combase.NdrProxyForwardingFunction11
@ cdecl NdrProxyForwardingFunction12() combase.NdrProxyForwardingFunction12
@ cdecl NdrProxyForwardingFunction13() combase.NdrProxyForwardingFunction13
@ cdecl NdrProxyForwardingFunction14() combase.NdrProxyForwardingFunction14
@ cdecl NdrProxyForwardingFunction15() combase.NdrProxyForwardingFunction15
@ cdecl NdrProxyForwardingFunction16() combase.NdrProxyForwardingFunction16
@ cdecl NdrProxyForwardingFunction17() combase.NdrProxyForwardingFunction17
@ cdecl NdrProxyForwardingFunction18() combase.NdrProxyForwardingFunction18
@ cdecl NdrProxyForwardingFunction19() combase.NdrProxyForwardingFunction19
@ cdecl NdrProxyForwardingFunction20() combase.NdrProxyForwardingFunction20
@ cdecl NdrProxyForwardingFunction21() combase.NdrProxyForwardingFunction21
@ cdecl NdrProxyForwardingFunction22() combase.NdrProxyForwardingFunction22
@ cdecl NdrProxyForwardingFunction23() combase.NdrProxyForwardingFunction23
@ cdecl NdrProxyForwardingFunction24() combase.NdrProxyForwardingFunction24
@ cdecl NdrProxyForwardingFunction25() combase.NdrProxyForwardingFunction25
@ cdecl NdrProxyForwardingFunction26() combase.NdrProxyForwardingFunction26
@ cdecl NdrProxyForwardingFunction27() combase.NdrProxyForwardingFunction27
@ cdecl NdrProxyForwardingFunction28() combase.NdrProxyForwardingFunction28
@ cdecl NdrProxyForwardingFunction29() combase.NdrProxyForwardingFunction29
@ cdecl NdrProxyForwardingFunction30() combase.NdrProxyForwardingFunction30
@ cdecl NdrProxyForwardingFunction31() combase.NdrProxyForwardingFunction31
@ cdecl NdrProxyForwardingFunction32() combase.NdrProxyForwardingFunction32
@ cdecl ObjectStublessClient3() combase.ObjectStublessClient3
@ cdecl ObjectStublessClient4() combase.ObjectStublessClient4
@ cdecl ObjectStublessClient5() combase.ObjectStublessClient5
@ cdecl ObjectStublessClient6() combase.ObjectStublessClient6
@ cdecl ObjectStublessClient7() combase.ObjectStublessClient7
@ cdecl ObjectStublessClient8() combase.ObjectStublessClient8
@ cdecl ObjectStublessClient9() combase.ObjectStublessClient9
@ cdecl ObjectStublessClient10() combase.ObjectStublessClient10
@ cdecl ObjectStublessClient11() combase.ObjectStublessClient11
@ cdecl ObjectStublessClient12() combase.ObjectStublessClient12
@ cdecl ObjectStublessClient13() combase.ObjectStublessClient13
@ cdecl ObjectStublessClient14() combase.ObjectStublessClient14
@ cdecl ObjectStublessClient15() combase.ObjectStublessClient15
@ cdecl ObjectStublessClient16() combase.ObjectStublessClient16
@ cdecl ObjectStublessClient17() combase.ObjectStublessClient17
@ cdecl ObjectStublessClient18() combase.ObjectStublessClient18
@ cdecl ObjectStublessClient19() combase.ObjectStublessClient19
@ cdecl ObjectStublessClient20() combase.ObjectStublessClient20
@ cdecl ObjectStublessClient21() combase.ObjectStublessClient21
@ cdecl ObjectStublessClient22() combase.ObjectStublessClient22
@ cdecl ObjectStublessClient23() combase.ObjectStublessClient23
@ cdecl ObjectStublessClient24() combase.ObjectStublessClient24
@ cdecl ObjectStublessClient25() combase.ObjectStublessClient25
@ cdecl ObjectStublessClient26() combase.ObjectStublessClient26
@ cdecl ObjectStublessClient27() combase.ObjectStublessClient27
@ cdecl ObjectStublessClient28() combase.ObjectStublessClient28
@ cdecl ObjectStublessClient29() combase.ObjectStublessClient29
@ cdecl ObjectStublessClient30() combase.ObjectStublessClient30
@ cdecl ObjectStublessClient31() combase.ObjectStublessClient31
@ cdecl ObjectStublessClient32() combase.ObjectStublessClient32
@ stdcall OleConvertOLESTREAMToIStorage2(ptr ptr ptr long ptr ptr)
@ stdcall OleConvertOLESTREAMToIStorageEx2(ptr ptr ptr ptr ptr ptr ptr long ptr ptr)
@ stdcall OleCreateFontIndirectExt(ptr ptr ptr) oleaut32.OleCreateFontIndirect
@ stdcall OleCreatePictureIndirectExt(ptr ptr long ptr) oleaut32.OleCreatePictureIndirect
@ stdcall OleCreatePropertyFrameIndirectExt(ptr) oleaut32.OleCreatePropertyFrameIndirect
@ stdcall OleGetClipboardWithEnterpriseInfo(ptr ptr ptr ptr ptr)
@ stdcall OleGetPackageClipboardOwner(ptr)
@ stdcall OleIconToCursorExt(long long) oleaut32.OleIconToCursor
@ stdcall OleLoadPictureExt(ptr long long ptr long long long ptr) oleaut32.OleLoadPictureEx
@ stdcall OleLoadPictureFileExt(int128 long long long ptr) oleaut32.OleLoadPictureFileEx
@ stdcall OleLoadPicturePathExt(wstr ptr long long ptr ptr) oleaut32.OleLoadPicturePath
@ stdcall OleSavePictureFileExt(ptr wstr) oleaut32.OleSavePictureFile
@ stdcall OleTranslateColorExt(long long ptr) oleaut32.OleTranslateColor
@ stdcall ReadStorageProperties(ptr ptr long ptr)
@ stdcall RegisterActiveObjectExt(ptr ptr long ptr) oleaut32.RegisterActiveObject
@ stdcall RevokeActiveObjectExt(long ptr) oleaut32.RevokeActiveObject
@ stdcall STGMEDIUM_UserFreeExt(ptr ptr) STGMEDIUM_UserFree
@ stdcall STGMEDIUM_UserMarshalExt(ptr ptr ptr) STGMEDIUM_UserMarshal
@ stdcall STGMEDIUM_UserSizeExt(ptr long ptr) STGMEDIUM_UserSize
@ stdcall STGMEDIUM_UserUnmarshalExt(ptr ptr ptr) STGMEDIUM_UserUnmarshal
@ stdcall SetOleautModule(ptr)
@ stdcall SetWOWThunkGlobalPtr(ptr)
@ stdcall StdTypesGetClassObject(ptr ptr ptr)
@ stdcall StdTypesRegisterServer()
@ stdcall StgPropertyLengthAsVariant(ptr long long long)
@ stdcall UpdateProcessTracing(ptr long) combase.UpdateProcessTracing
@ stdcall WriteStorageProperties(ptr ptr long ptr)
