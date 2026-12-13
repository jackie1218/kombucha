@ stub CreateWaitEvent
@ stub CreateWaitEventBinding
@ stub CreateWaitTimer
@ stub DeRegisterWaitEventBinding
@ stub DeRegisterWaitEventBindingSelf
@ stub DeRegisterWaitEventsTimers
@ stub DeRegisterWaitEventsTimersSelf
@ stub DebugPrintWaitWorkerThreads
@ stdcall LogErrorA(long long ptr long)
@ stdcall LogErrorW(long long ptr long)
@ stdcall LogEventA(long long ptr long)
@ stdcall LogEventW(long long ptr long)
@ stdcall MprSetupProtocolEnum(long ptr ptr)
@ stdcall MprSetupProtocolFree(ptr)
@ stub QueueWorkItem
@ stub RegisterWaitEventBinding
@ stub RegisterWaitEventsTimers
@ stdcall RouterAssert(str str long str)
@ stdcall RouterGetErrorStringA(long ptr)
@ stdcall RouterGetErrorStringW(long ptr)
@ stdcall RouterLogDeregisterA(long)
@ stdcall RouterLogDeregisterW(long)
@ stdcall RouterLogEventA(long long long long ptr long)
@ stdcall RouterLogEventDataA(long long long long ptr long ptr)
@ stdcall RouterLogEventDataW(long long long long ptr long ptr)
@ varargs RouterLogEventExA(long long long long str)
@ varargs RouterLogEventExW(long long long long wstr)
@ stdcall RouterLogEventStringA(long long long long ptr long long)
@ stdcall RouterLogEventStringW(long long long long ptr long long)
@ stdcall RouterLogEventValistExA(long long long long str ptr)
@ stdcall RouterLogEventValistExW(long long long long wstr ptr)
@ stdcall RouterLogEventW(long long long long ptr long)
@ stdcall RouterLogRegisterA(str)
@ stdcall RouterLogRegisterW(wstr)
@ stub SetIoCompletionProc
@ stdcall TraceDeregisterA(long)
@ stdcall TraceDeregisterExA(long long)
@ stdcall TraceDeregisterExW(long long)
@ stdcall TraceDeregisterW(long)
@ stdcall TraceDumpExA(long long ptr long long long str)
@ stdcall TraceDumpExW(long long ptr long long long wstr)
@ stdcall TraceGetConsoleA(long ptr)
@ stdcall TraceGetConsoleW(long ptr)
@ varargs TracePrintfA(long str)
@ varargs TracePrintfExA(long long str)
@ varargs TracePrintfExW(long long wstr)
@ varargs TracePrintfW(long wstr)
@ stdcall TracePutsExA(long long str)
@ stdcall TracePutsExW(long long wstr)
@ stdcall TraceRegisterExA(str long)
@ stdcall TraceRegisterExW(wstr long)
@ stdcall TraceVprintfExA(long long str ptr)
@ stdcall TraceVprintfExW(long long wstr ptr)
@ stub UpdateWaitTimer
@ stub WTFreeEvent
@ stub WTFreeTimer
