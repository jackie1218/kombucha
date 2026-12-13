1017 stdcall DCompositionAttachMouseDragToHwnd(ptr ptr long)
1019 stdcall -noname NtCreateCompositionInputSink(ptr ptr) win32u.NtCreateCompositionInputSink
1028 stdcall -noname NtDesktopCaptureBits(ptr long long long long long long ptr) win32u.NtDesktopCaptureBits
1031 stdcall -noname dcomp_ordinal_1031(ptr ptr ptr)
1033 stub @
1038 stdcall -noname dcomp_ordinal_1038(ptr ptr)
1039 stdcall -noname dcomp_ordinal_1039(ptr ptr ptr)
1040 stdcall DCompositionCreateSharedVisualHandle(ptr)
1041 stdcall -noname dcomp_ordinal_1041(ptr ptr ptr)
1042 stdcall -noname dcomp_ordinal_1042(long)
1043 stdcall -noname NtCompositionSetDropTarget(ptr ptr ptr) win32u.NtCompositionSetDropTarget
1044 stdcall -noname NtCreateImplicitCompositionInputSink(ptr ptr) win32u.NtCreateImplicitCompositionInputSink
1045 stdcall -noname NtDCompositionCommitSynchronizationObject(ptr) win32u.NtDCompositionCommitSynchronizationObject
1046 stdcall -noname NtDCompositionGetFrameStatistics(ptr ptr) win32u.NtDCompositionGetFrameStatistics
1100 stdcall DCompositionGetFrameId(long ptr)
1101 stdcall DCompositionGetStatistics(int64 ptr long ptr ptr)
1102 stdcall DCompositionGetTargetStatistics(int64 ptr ptr)
1103 stdcall DCompositionBoostCompositorClock(long)
1104 stdcall DCompositionWaitForCompositorClock(long ptr long)
2005 stdcall CreatePresentationFactory(ptr ptr ptr)

@ stdcall CompileEffectDescription(ptr ptr)
@ stdcall CreateEffectDescription(ptr ptr ptr)
@ stdcall DCompositionAttachMouseWheelToHwnd(ptr ptr long)
@ stdcall DCompositionCreateDevice2(ptr ptr ptr)
@ stdcall DCompositionCreateDevice3(ptr ptr ptr)
@ stdcall DCompositionCreateDevice(ptr ptr ptr)
@ stdcall DCompositionCreateSurfaceHandle(long ptr ptr)
@ stdcall DeserializeEffectDescription(ptr long ptr)
@ stdcall -private DllCanUnloadNow()
@ stdcall -private DllGetActivationFactory(ptr ptr)
@ stdcall -private DllGetClassObject(ptr ptr ptr)
@ stdcall DwmEnableMMCSS(long)
@ stdcall DwmFlush()
@ stdcall DwmpEnableDDASupport()
@ stdcall SerializeEffectDescription(ptr ptr)
