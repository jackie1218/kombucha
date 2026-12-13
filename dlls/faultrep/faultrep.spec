@ stdcall AddERExcludedApplicationA(str)
@ stdcall AddERExcludedApplicationW(wstr)
@ stdcall BasepReportFault(ptr long)
@ stdcall CancelHangReporting(ptr)
@ stdcall CheckForReadOnlyResourceFilter(ptr)
@ stdcall CheckPerUserCrossProcessThrottle(ptr)
@ stub CreateMinidumpA
@ stub CreateMinidumpW
@ stdcall -private DllCanUnloadNow()
@ stdcall -private DllGetClassObject(ptr ptr ptr)
@ stdcall ReportCoreHang(ptr long wstr long)
@ stub ReportEREvent
@ stub ReportEREventDW
@ stdcall ReportFault(ptr long)
@ stub ReportFaultDWM
@ stub ReportFaultFromQueue
@ stub ReportFaultToQueue
@ stdcall ReportHang(ptr long)
@ stub ReportKernelFaultA
@ stub ReportKernelFaultDWW
@ stub ReportKernelFaultW
@ stdcall UpdatePerUserLastCrossProcessCollectionTime()
@ stdcall WerReportHang(ptr wstr)
@ stdcall WerpGetDebugger(ptr ptr)
@ stdcall WerpInitiateCrashReporting(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall WerpLaunchAeDebug(ptr ptr ptr ptr ptr)
